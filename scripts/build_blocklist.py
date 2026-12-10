"""Build a bounded compact TOTET blocklist on the laptop without network writes."""
import argparse
import hashlib
import ipaddress
import json
import re
import struct
import zlib
from datetime import datetime, timezone
from pathlib import Path

from simulator.dns import normalize

MAGIC = b"TCI1"
BLOCK = 16
LIMITS = {"base": 32768, "psram": 65536}
HOSTS_PREFIX = {"0.0.0.0", "127.0.0.1", "::", "::1"}


def strip_inline_comment(content):
    return re.split(r"[ \t]+#(?![#@?$%^])", content, maxsplit=1)[0].rstrip()


def parse(text):
    rules = {}
    duplicates = rejected = 0
    for line in text.splitlines():
        content = strip_inline_comment(line.strip())
        if not content or content.startswith(("!", "[", "#")):
            continue
        words = content.split()
        is_hosts = len(words) >= 2 and words[0] in HOSTS_PREFIX
        value = words[1] if is_hosts else content
        suffix = value.startswith("*.")
        try:
            domain = normalize(value[2:] if suffix else value)
            if "." not in domain or domain == "localhost.localdomain" or domain.endswith(".localhost"):
                raise ValueError("local/single label")
            try:
                ipaddress.ip_address(domain)
            except ValueError:
                pass
            else:
                raise ValueError("IP literal")
        except ValueError:
            rejected += 1
            continue
        flag = 2 if suffix or is_hosts else 1
        duplicates += bool(rules.get(domain, 0) & flag)
        rules[domain] = rules.get(domain, 0) | flag
    return rules, duplicates, rejected


def encode(rules):
    if not rules or len(rules) > 100000:
        raise ValueError("compact index needs 1 to 100000 domains")
    order = sorted((domain[::-1].encode("ascii"), mask) for domain, mask in rules.items())
    directory, stream = [], bytearray()
    previous = b""
    first_record = 16 + 4 * ((len(order) + BLOCK - 1) // BLOCK)
    for pos, (key, mask) in enumerate(order):
        if pos % BLOCK == 0:
            directory.append(first_record + len(stream))
            previous = b""
        prefix = 0
        while prefix < min(len(key), len(previous)) and key[prefix] == previous[prefix]:
            prefix += 1
        tail = key[prefix:]
        stream.extend((prefix, len(tail), mask))
        stream.extend(tail)
        previous = key
    payload = struct.pack(">" + "I" * len(directory), *directory) + stream
    return struct.pack(">4sIII", MAGIC, len(order), zlib.crc32(payload), len(payload)) + payload


def decode(raw):
    if len(raw) < 16:
        raise ValueError("short compact header")
    magic, count, crc, length = struct.unpack_from(">4sIII", raw)
    blocks = (count + BLOCK - 1) // BLOCK
    if (magic != MAGIC or not 0 < count <= 100000 or length != len(raw) - 16 or
            blocks * 4 > length or zlib.crc32(raw[16:]) != crc):
        raise ValueError("invalid compact header")
    cursor = 16 + blocks * 4
    last = previous = b""
    rules = {}
    for row in range(count):
        if row % BLOCK == 0:
            if struct.unpack_from(">I", raw, 16 + 4 * (row // BLOCK))[0] != cursor:
                raise ValueError("invalid compact directory")
            previous = b""
        if len(raw) - cursor < 3:
            raise ValueError("truncated compact record")
        prefix, length, flags = raw[cursor:cursor + 3]
        cursor += 3
        if prefix > len(previous) or not 0 < length <= len(raw) - cursor or not 1 <= flags <= 3:
            raise ValueError("invalid compact record")
        key = previous[:prefix] + raw[cursor:cursor + length]
        cursor += length
        domain = key[::-1].decode("ascii")
        if last >= key or normalize(domain) != domain:
            raise ValueError("invalid sorted compact domain")
        rules[domain] = flags
        previous = last = key
    if cursor != len(raw):
        raise ValueError("trailing compact data")
    return rules


def select(rules, budget):
    """Select a source-order prefix bounded by the byte budget."""
    if not rules:
        raise ValueError("source has no eligible domains")
    items = list(rules.items())[:100000]
    low, high = 1, len(items)
    chosen = {}
    artifact = b""
    while low <= high:
        middle = (low + high) // 2
        subset = dict(items[:middle])
        raw = encode(subset)
        if len(raw) <= budget:
            chosen, artifact = subset, raw
            low = middle + 1
        else:
            high = middle - 1
    if not chosen:
        raise ValueError("no domain fits")
    return chosen, artifact


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--profile", choices=LIMITS, required=True)
    cli.add_argument("--source-url", help="Optional provenance field. This tool reads the source file only.")
    args = cli.parse_args()
    raw = args.source.read_bytes()
    rules, duplicates, rejected = parse(raw.decode("utf-8-sig"))
    selected, artifact = select(rules, LIMITS[args.profile])
    if args.source.resolve() == args.output.resolve():
        cli.error("output must be different from source")
    args.output.write_bytes(artifact)
    meta = {"format": "TCI1", "profile": args.profile, "source": args.source_url or args.source.name,
            "built_at": datetime.now(timezone.utc).isoformat(), "source_sha256": hashlib.sha256(raw).hexdigest(),
            "sha256": hashlib.sha256(artifact).hexdigest(), "bytes": len(artifact), "capacity_bytes": LIMITS[args.profile],
            "eligible_domains": len(rules), "domains": len(selected), "duplicates": duplicates, "rejected": rejected,
            "omitted_for_capacity": len(rules) - len(selected), "preview": list(selected)[:10]}
    args.output.with_suffix(args.output.suffix + ".json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(meta, indent=2))


if __name__ == "__main__":
    main()

