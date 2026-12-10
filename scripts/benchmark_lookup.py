"""Compare exact membership strategies using synthetic domains on the host."""
import argparse
import bisect
import json
import statistics
import time
import tracemalloc
import zlib
from pathlib import Path


class BloomIndex:
    def __init__(self, names):
        self.index = sorted(names)
        self.bits = len(self.index) * 12 + 1
        self.bitmap = bytearray((self.bits + 7) // 8)
        for name in self.index:
            for bit in self.positions(name):
                self.bitmap[bit // 8] |= 1 << (bit % 8)

    def positions(self, name):
        data = name.encode("ascii")
        first = zlib.crc32(data)
        step = zlib.adler32(data) | 1
        for index in range(5):
            yield (first + index * step) % self.bits

    def contains(self, name):
        return all(self.bitmap[bit // 8] & (1 << (bit % 8)) for bit in self.positions(name)) and sorted_contains(self.index, name)


def sorted_contains(index, name):
    position = bisect.bisect_left(index, name)
    return position < len(index) and index[position] == name


def benchmark(size, query_count):
    names = [f"ads-{index:07d}.example.test" for index in range(size)]
    queries = [f"ads-{(index * 7919) % (size * 2):07d}.example.test" for index in range(query_count)]
    expected = sum((index * 7919) % (size * 2) < size for index in range(query_count))
    results = []
    strategies = {
        "hash_set": (set, lambda index, name: name in index),
        "sorted_index": (sorted, sorted_contains),
        "bloom_with_sorted_exact": (BloomIndex, lambda index, name: index.contains(name)),
    }
    for label, (build, contains) in strategies.items():
        tracemalloc.start()
        index = build(names)
        _, peak = tracemalloc.get_traced_memory()
        tracemalloc.stop()
        samples = []
        for _ in range(5):
            start = time.perf_counter_ns()
            hits = sum(contains(index, name) for name in queries)
            samples.append((time.perf_counter_ns() - start) / query_count)
            assert hits == expected
        results.append({"strategy": label, "median_ns_per_query": round(statistics.median(samples)),
                        "index_build_peak_bytes": peak, "expected_hits": expected})
    return {"domains": size, "queries_per_sample": query_count, "runs": 5, "results": results}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    data = {"environment": "host CPython, strings excluded from measured index memory",
            "measurements": [benchmark(size, 50000) for size in (10000, 100000)]}
    result = json.dumps(data, indent=2) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(result, encoding="utf-8")
    print(result, end="")

