"""Build verified HTTPS feeds into TCI1 and optionally upload to a provisioned Hub."""
import argparse
import hashlib
import ipaddress
import json
import re
import ssl
import time
import unicodedata
import urllib.request
from collections import Counter
from datetime import datetime, timezone
from pathlib import Path
from urllib.error import URLError
from urllib.parse import urlsplit

from scripts import build_blocklist as tci
from scripts.hardware_smoke import Api, NoRedirect, PRIVATE, prompt_password
from simulator.dns import normalize

MAX_SOURCE_BYTES = 8 * 1024 * 1024
MAX_SOURCES = 8
ROOT = Path(__file__).resolve().parents[1]
PROTECTED = ROOT / "filters/custom/protected.txt"
PRESETS = ROOT / "docs/blocklist-presets.json"
DOMAIN_FILTER = re.compile(r"\|\|([^\s/|^$:#*?@]+)\^")
COSMETIC = re.compile(r"#(?:@)?(?:#|\$\??#|\?#|%#)")
RESOURCE_TYPES = {"script", "image", "stylesheet", "font", "media", "object", "xhr", "xmlhttprequest",
                  "subdocument", "document", "ping", "popup", "websocket", "other"}


def source_url(url):
    parts = urlsplit(url)
    if parts.scheme != "https" or not parts.hostname or parts.username is not None or parts.fragment:
        raise ValueError("source needs an HTTPS URL without credentials or fragment")
    return url


def read_source(stream, digest, limit=MAX_SOURCE_BYTES, deadline=float("inf")):
    raw = bytearray()
    read = getattr(stream, "read1", stream.read)
    while True:
        if time.monotonic() >= deadline:
            raise TimeoutError("source download deadline expired")
        chunk = read(min(65536, limit + 1 - len(raw)))
        if not chunk:
            break
        raw.extend(chunk)
        if len(raw) > limit:
            raise ValueError("source exceeds size limit")
    if hashlib.sha256(raw).hexdigest() != digest:
        raise ValueError("source SHA-256 mismatch")
    raw.decode("utf-8-sig")
    return bytes(raw)


def fetch(source, snapshots=None):
    url = source_url(source["url"])
    source_url(source["license_url"])
    digest = source["sha256"]
    if not re.fullmatch(r"[a-f0-9]{64}", digest) or not source["license"] or not source["name"]:
        raise ValueError("source metadata needs name, license, and pinned SHA-256")
    if snapshots is not None:
        with (snapshots / (digest + ".txt")).open("rb") as stream:
            return read_source(stream, digest)
    request = urllib.request.Request(url, headers={"Accept-Encoding": "identity"})
    opener = urllib.request.build_opener(NoRedirect(), urllib.request.HTTPSHandler(context=ssl.create_default_context()))
    deadline = time.monotonic() + 30
    with opener.open(request, timeout=5) as response:
        if response.getheader("Content-Encoding", "identity").lower() != "identity":
            raise ValueError("source server returned an unsupported encoding")
        return read_source(response, digest, deadline=deadline)


def rule_candidates(content):
    words = content.split()
    if words[0] in tci.HOSTS_PREFIX and len(words) > 1:
        return [(word, 1) for word in words[1:]]
    match = DOMAIN_FILTER.fullmatch(content)
    if match:
        return [(match[1], 2)]
    if content.startswith("*."):
        return [(content[2:], 2)]
    return [(content, 1)]


def eligible_domain(value):
    if not value.isascii():
        original = unicodedata.normalize("NFC", value.strip()).lower()
        encoded = original.encode("idna")
        if encoded.decode("idna") != original:
            raise ValueError("ambiguous IDNA mapping, supply the exact punycode hostname")
        value = encoded.decode("ascii")
    domain = normalize(value)
    if "." not in domain or domain.endswith(".localhost") or domain == "localhost.localdomain":
        raise ValueError("local or single-label value")
    try:
        ipaddress.ip_address(domain)
    except ValueError:
        return domain
    raise ValueError("IP literal")


def browser_class(content):
    if COSMETIC.search(content):
        return "cosmetic"
    pattern, marker, modifiers = content.partition("$")
    if any(character in pattern for character in "/:?#"):
        return "url"
    if marker:
        if modifiers.lower() == "badfilter" and DOMAIN_FILTER.fullmatch(pattern):
            return "badfilter"
        options = {word.split("=", 1)[0].lstrip("~").lower() for word in modifiers.split(",")}
        if options & {"domain", "from", "to", "denyallow"}:
            return "domain_scoped"
        if options & {"third-party", "3p", "first-party", "1p", "strict-third-party", "strict-first-party"}:
            return "third_party"
        return "resource_type" if options & RESOURCE_TYPES else "unsupported_modifier"
    return None


def cancelled_anchors(feeds):
    disabled = set()
    for raw in feeds:
        for line in raw.decode("utf-8-sig").splitlines():
            pattern, marker, modifier = line.strip().partition("$")
            if marker and modifier.lower() == "badfilter" and (match := DOMAIN_FILTER.fullmatch(pattern)):
                try:
                    disabled.add(eligible_domain(match[1]))
                except ValueError:
                    continue
    return disabled


def compile_rules(feeds, profile, allow, *, prefer_consensus=False, local=None):
    feeds = ((local,) if local is not None else ()) + tuple(feeds)
    disabled = cancelled_anchors(feeds)
    protected = {eligible_domain(value) for value in allow}
    protected.update(eligible_domain(value) for value in PROTECTED.read_text(encoding="utf-8").splitlines() if value)
    protected_trees = set()
    combined, priority, consensus = {}, {}, {}
    rejected = duplicates = exclusions = 0
    classes = Counter()
    for tier, raw in enumerate(feeds):
        present = set()
        for line in raw.decode("utf-8-sig").splitlines():
            content = line.strip()
            if not content or content.startswith(("!", "[", "# ")):
                continue
            # A whitespace-delimited comment belongs only to hosts and plain rule lines.
            if not content.startswith(("||", "@@")):
                content = tci.strip_inline_comment(content)
            first, *rest = content.split(maxsplit=1)
            category = browser_class(rest[0] if first in tci.HOSTS_PREFIX and rest else content)
            if content.startswith("#") and category != "cosmetic":
                continue
            if category:
                classes[category] += 1
                rejected += 1
                continue
            if content.startswith("@@"):
                match = DOMAIN_FILTER.fullmatch(content[2:])
                try:
                    if not match:
                        raise ValueError("unsupported exception")
                    protected_trees.add(eligible_domain(match[1]))
                    classes["exception"] += 1
                except ValueError:
                    classes["unsupported"] += 1
                    rejected += 1
                continue
            for candidate, flag in rule_candidates(content):
                try:
                    domain = eligible_domain(candidate)
                except ValueError:
                    classes["unsupported"] += 1
                    rejected += 1
                    continue
                if domain in disabled and flag == 2 and content.startswith("||"):
                    classes["disabled"] += 1
                    continue
                classes["exact" if flag == 1 else "suffix"] += 1
                duplicates += bool(combined.get(domain, 0) & flag)
                combined[domain] = combined.get(domain, 0) | flag
                priority.setdefault(domain, tier)
                present.add(domain)
        for domain in present:
            consensus[domain] = consensus.get(domain, 0) + 1
    protected_ancestors = {ancestor for domain in protected | protected_trees for ancestor in parents(domain)}
    for domain, mask in list(combined.items()):
        if domain in protected or domain in protected_trees or any(parent in protected_trees for parent in parents(domain)):
            del combined[domain]
        elif mask & 2 and domain in protected_ancestors:
            if mask == 2:
                del combined[domain]
            else:
                combined[domain] = 1
        else:
            continue
        exclusions += 1
    def priority_key(domain):
        tier = priority[domain]
        votes = consensus[domain]
        ranks = (-votes, tier) if prefer_consensus else (tier, -votes)
        return (local is not None and tier != 0, *ranks, combined[domain] & 2 != 0, len(domain), domain)

    order = sorted(combined, key=priority_key)
    chosen, blob = tci.select({domain: combined[domain] for domain in order}, tci.LIMITS[profile])
    if tci.decode(blob) != chosen:
        raise ValueError("TCI1 verification failed")
    return chosen, blob, {"eligible": len(combined), "duplicates": duplicates, "rejected": rejected,
                          "allow_exclusions": exclusions, "classes": dict(classes),
                          "selected_by_first_source": dict(Counter(priority[domain] for domain in chosen))}


def parents(domain):
    labels = domain.split(".")
    return (".".join(labels[i:]) for i in range(1, len(labels) - 1))


def select_preset(registry, preset):
    record = json.loads(PRESETS.read_text(encoding="utf-8"))[preset]
    by_name = {source["name"]: source for source in registry}
    if len(by_name) != len(registry):
        raise ValueError("source names must be unique")
    local = PROTECTED.parent / record["local"] if "local" in record else None
    return [by_name[name] for name in record["sources"]], local, record["consensus"]


def lan_ip(value):
    ip = ipaddress.IPv4Address(value)
    if not any(ip in network for network in PRIVATE):
        raise ValueError("Hub needs a literal RFC1918 IPv4 address")
    return ip


def upload(ip, path):
    meta = json.loads(path.with_suffix(path.suffix + ".json").read_text(encoding="utf-8"))
    if path.stat().st_size > max(tci.LIMITS.values()):
        raise ValueError("artifact exceeds firmware limit")
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != meta["sha256"] or len(tci.decode(raw)) != meta["domains"]:
        raise ValueError("artifact differs from verified metadata")
    host = str(lan_ip(ip))
    api = Api(host, time.monotonic() + 6)
    session = api.json("auth/session")
    if session.get("mode") != "firmware" or session.get("setup_required"):
        raise ValueError("target needs to be a provisioned TOTET firmware instance")
    print(f"Target {host} uses local HTTP. Continue only on a trusted network.")
    password = prompt_password()
    api.deadline = time.monotonic() + 15
    try:
        login = api.json("auth/login", {"password": password})
    finally:
        del password
    if not login.get("authenticated") or not login.get("csrf"):
        raise ValueError("Hub authentication failed")
    api.deadline = time.monotonic() + 5
    status = api.json("dns/blocklist")
    if len(raw) > status.get("compact_bytes_limit", 0):
        raise ValueError("artifact exceeds the reported Hub profile limit")
    request = urllib.request.Request(api.url + "dns/blocklist/compact", data=raw, headers={
        "Content-Type": "application/octet-stream", "X-CSRF-Token": login["csrf"], "Origin": f"http://{host}",
    })
    with api.opener.open(request, timeout=8) as response:
        if response.status != 200:
            raise ValueError("unexpected upload status")
    api.deadline = time.monotonic() + 5
    active = api.json("dns/blocklist")
    if not active.get("compact_active") or active.get("imported_count") != meta["domains"]:
        raise ValueError("Hub did not report the expected compact blocklist state")
    print(json.dumps({"mode": "firmware", "hub": host, "artifact_sha256": meta["sha256"],
                      "uploaded_bytes": len(raw), "compact_active": True}))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    commands = cli.add_subparsers(dest="command", required=True)
    build = commands.add_parser("build")
    build.add_argument("sources", type=Path, help="Priority-ordered JSON list of source metadata")
    build.add_argument("output", type=Path)
    build.add_argument("--profile", choices=tci.LIMITS, required=True)
    build.add_argument("--allow", type=Path, help="One protected domain per line")
    build.add_argument("--snapshot-dir", type=Path, help="Use existing SHA256.txt files and verify each digest")
    build.add_argument("--preset", choices=("light", "balanced", "aggressive", "vietnam-reading"))
    push = commands.add_parser("upload")
    push.add_argument("ip")
    push.add_argument("artifact", type=Path)
    args = cli.parse_args()
    try:
        if args.command == "upload":
            upload(args.ip, args.artifact)
            return
        sources = json.loads(args.sources.read_text(encoding="utf-8-sig"))
        if not isinstance(sources, list) or not 1 <= len(sources) <= MAX_SOURCES:
            raise ValueError("provide 1 to 8 source records")
        local_path, consensus = None, False
        if args.preset:
            sources, local_path, consensus = select_preset(sources, args.preset)
        local = local_path.read_bytes() if local_path else None
        allow = () if args.allow is None else (
            line for line in args.allow.read_text(encoding="utf-8-sig").splitlines()
            if line.strip() and not line.lstrip().startswith("#")
        )
        chosen, raw, stats = compile_rules((fetch(source, args.snapshot_dir) for source in sources), args.profile, allow,
                                           prefer_consensus=consensus, local=local)
        metadata_sources = sources if local is None else [
            {"name": local_path.name, "sha256": hashlib.sha256(local).hexdigest()}
        ] + sources
        meta = {"format": "TCI1", "compiler_version": (ROOT / "VERSION").read_text(encoding="utf-8").strip(),
                "profile": args.profile, "bytes": len(raw), "domains": len(chosen),
                "preset": args.preset, "omitted_for_capacity": stats["eligible"] - len(chosen),
                "sources": metadata_sources, "stats": stats,
                "sha256": hashlib.sha256(raw).hexdigest(), "built_at": datetime.now(timezone.utc).isoformat(),
                "preview": list(chosen)[:10]}
        metadata_path = args.output.with_suffix(args.output.suffix + ".json")
        inputs = {args.sources.resolve()}
        if args.snapshot_dir is not None:
            inputs.update((args.snapshot_dir / (source["sha256"] + ".txt")).resolve() for source in sources)
        if args.allow is not None:
            inputs.add(args.allow.resolve())
        if local_path:
            inputs.add(local_path.resolve())
        if inputs & {args.output.resolve(), metadata_path.resolve()}:
            raise ValueError("output paths must differ from input paths")
        args.output.write_bytes(raw)
        metadata_path.write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
        print(json.dumps(meta, indent=2))
    except (KeyError, TypeError, OSError, ValueError, URLError) as exc:
        cli.error(str(exc))


if __name__ == "__main__":
    main()

