"""Prototype A/B installation using bounded TCI1 shards and a host mmap reader."""
import argparse
import bisect
import hashlib
import json
import mmap
import os
import random
import struct
import time
import tracemalloc
from datetime import datetime, timezone
from pathlib import Path

from scripts.build_blocklist import BLOCK, decode, encode, parse

SHARD_DOMAINS = 50000
SLOT_CAPACITY = 4 << 20
HEADER = struct.Struct(">4sII")
U32 = struct.Struct(">I")


def bundle(rules):
    names = sorted(rules, key=lambda name: name[::-1])
    shards = [
        encode({name: rules[name] for name in names[start:start + SHARD_DOMAINS]})
        for start in range(0, len(names), SHARD_DOMAINS)
    ]
    return (HEADER.pack(b"TAB1", len(names), len(shards)) +
            b"".join(U32.pack(len(shard)) for shard in shards) + b"".join(shards))


def shard_ranges(raw):
    magic, domains, shards = HEADER.unpack_from(raw)
    if magic != b"TAB1" or not 0 < domains <= 200000 or shards != (domains + SHARD_DOMAINS - 1) // SHARD_DOMAINS:
        raise ValueError("bundle header")
    offset = HEADER.size + shards * U32.size
    for i in range(shards):
        size, = U32.unpack_from(raw, HEADER.size + i * U32.size)
        if size < 20 or offset + size > len(raw):
            raise ValueError("shard length")
        yield offset, offset + size
        offset += size
    if offset != len(raw):
        raise ValueError("trailing bundle data")


def read_word(raw, offset):
    return U32.unpack_from(raw, offset)[0]


def first_key(raw, offset, block):
    start = offset + read_word(raw, offset + 16 + block * 4)
    return raw[start + 3:start + 3 + raw[start + 1]]


class ExactIndex:
    def __init__(self, raw):
        self.raw = raw
        self.starts = [start for start, _ in shard_ranges(raw)]
        self.first = [first_key(raw, start, 0) for start in self.starts]

    def mask(self, name):
        raw, key = self.raw, name[::-1].encode("ascii")
        shard = bisect.bisect_right(self.first, key) - 1
        if shard < 0:
            return 0
        start = self.starts[shard]
        count = read_word(raw, start + 4)
        lo, hi = 0, (count + BLOCK - 1) // BLOCK
        while lo < hi:
            middle = (lo + hi) // 2
            if first_key(raw, start, middle) <= key:
                lo = middle + 1
            else:
                hi = middle
        block = lo - 1
        cursor = start + read_word(raw, start + 16 + block * 4)
        previous = b""
        for _ in range(min(BLOCK, count - block * BLOCK)):
            prefix, size, flags = raw[cursor:cursor + 3]
            cursor += 3
            previous = previous[:prefix] + raw[cursor:cursor + size]
            cursor += size
            if previous == key:
                return flags
            if previous > key:
                break
        return 0

    def blocks(self, name):
        if self.mask(name):
            return True
        labels = name.split(".")
        return any(self.mask(".".join(labels[i:])) & 2 for i in range(1, len(labels) - 1))


def persisted(path, data):
    with path.open("wb") as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


class Slots:
    def __init__(self, directory):
        self.slots = [directory / f"slot-{i}.tab" for i in range(2)]

    def recover(self):
        good = []
        for slot, artifact in enumerate(self.slots):
            try:
                meta = json.loads(artifact.with_suffix(".json").read_text(encoding="utf-8"))
                size = artifact.stat().st_size
                generation = meta["generation"]
                if (type(generation) is int and generation > 0 and size == meta["bytes"] and
                        0 < size <= SLOT_CAPACITY and digest(artifact) == meta["sha256"]):
                    good.append((generation, slot))
            except (OSError, KeyError, TypeError, ValueError):
                continue
        return max(good, default=(0, 1))

    def install(self, data, cut=None):
        if len(data) > SLOT_CAPACITY:
            raise ValueError("candidate exceeds one slot")
        generation, active = self.recover()
        target = self.slots[1 - active]
        if cut == "data":
            persisted(target, memoryview(data)[:len(data) // 2])
            return
        persisted(target, data)
        expected = hashlib.sha256(data).hexdigest()
        if digest(target) != expected:
            raise ValueError("slot readback mismatch")
        metadata = json.dumps({"generation": generation + 1, "sha256": expected, "bytes": len(data)}).encode()
        commit = target.with_suffix(".tmp")
        persisted(commit, metadata[:len(metadata) // 2] if cut == "metadata" else metadata)
        if cut != "metadata":
            commit.replace(target.with_suffix(".json"))


def bench(rules, directory):
    known = directory / "slot-0.tab"
    if known.exists():
        raise ValueError("use a new benchmark directory")
    directory.mkdir()
    tracemalloc.start()
    start = time.perf_counter()
    image = bundle(rules)
    build_ms = (time.perf_counter() - start) * 1000
    _, build_peak = tracemalloc.get_traced_memory()
    tracemalloc.stop()
    actual = {}
    for first, last in shard_ranges(image):
        actual.update(decode(image[first:last]))
    if actual != rules:
        raise ValueError("full decode differs from the original rules")
    del actual

    slots = Slots(directory)
    older = bundle(dict(list(rules.items())[: min(10000, len(rules) // 2)]))
    slots.install(older)
    if slots.recover() != (1, 0):
        raise ValueError("initial activation failed")
    for cut in ("data", "metadata"):
        slots.install(image, cut)
        if slots.recover() != (1, 0):
            raise ValueError(f"failed recovery after torn {cut}")
    with known.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as mapped:
        old = ExactIndex(mapped)
        start = time.perf_counter()
        slots.install(image)
        install_ms = (time.perf_counter() - start) * 1000
        if not old.mask(next(iter(rules))) or slots.recover() != (2, 1):
            raise ValueError("old reader or activation failed")
    fresh = slots.slots[1]
    durations = []
    rng = random.Random(20261209)
    picks = rng.sample(list(rules.items()), 5000)
    with fresh.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as mapped:
        index = ExactIndex(mapped)
        for rule in rules:
            if index.mask(rule) != rules[rule]:
                raise ValueError("mapped rule mismatch")
        for name, mask in picks:
            for query, expected in ((name, True), (f"{name}.invalid", False),
                                    (f"totetfixture.{name}", bool(mask & 2 or rules.get(f"totetfixture.{name}")))):
                if query.startswith("totetfixture."):
                    labels = name.split(".")
                    expected = expected or any(rules.get(".".join(labels[i:]), 0) & 2 for i in range(1, len(labels) - 1))
                start = time.perf_counter_ns()
                matched = index.blocks(query)
                durations.append(time.perf_counter_ns() - start)
                if matched != expected:
                    raise ValueError("exact/suffix lookup mismatch")
    with fresh.open("r+b") as stream:
        stream.seek(-1, os.SEEK_END)
        byte = stream.read(1)
        stream.seek(-1, os.SEEK_END)
        stream.write(bytes([byte[0] ^ 1]))
        stream.flush()
        os.fsync(stream.fileno())
    if slots.recover() != (1, 0):
        raise ValueError("corrupt active slot did not fall back")
    durations.sort()
    return {"domains": len(rules), "bundle_bytes": len(image), "slot_spare_bytes": SLOT_CAPACITY - len(image),
            "build_ms": round(build_ms, 3), "build_peak_python_bytes": build_peak,
            "install_with_validation_ms": round(install_ms, 3), "exact_checks": len(rules),
            "lookup_sample_size": len(durations), "lookup_p50_us": durations[len(durations)//2 - 1] / 1000,
            "lookup_p95_us": durations[len(durations)*95//100 - 1] / 1000,
            "lookup_p99_us": durations[len(durations)*99//100 - 1] / 1000,
            "recovery": {"torn_data": "PASS", "torn_metadata": "PASS", "corrupt_active": "PASS"}}


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("output", type=Path, help="New directory for host fixtures and JSON")
    cli.add_argument("--suffix-source", action="store_true", help="The source declares all domains as suffix rules")
    args = cli.parse_args()
    raw = args.source.read_bytes()
    rules, _, rejected = parse(raw.decode("utf-8-sig"))
    if args.suffix_source:
        rules = dict.fromkeys(rules, 2)
    args.output.mkdir()
    report = {"timestamp": datetime.now(timezone.utc).astimezone().isoformat(), "environment": "Python host mmap and fsync",
              "source": args.source.name, "source_sha256": hashlib.sha256(raw).hexdigest(),
              "source_domains": len(rules), "rejected": rejected, "results": []}
    names = sorted(rules)
    for count in (20000, 50000, 100000, 200000):
        if count <= len(rules):
            picked = random.Random(20261209).sample(names, count)
            result = bench({name: rules[name] for name in picked}, args.output / str(count))
        else:
            result = {"domains": count, "status": "UNKNOWN", "reason": "source has fewer unique domains"}
        report["results"].append(result)
        (args.output / "summary.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()

