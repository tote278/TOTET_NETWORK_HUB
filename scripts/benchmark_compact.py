"""Compare the native baseline and compact indexes with the same real-domain samples."""
import argparse
import hashlib
import json
import random
import subprocess
from pathlib import Path

from scripts.build_blocklist import LIMITS, encode, parse, select

ROOT = Path(__file__).resolve().parents[1]


def run(source, distribution):
    raw = source.read_bytes()
    rules, duplicates, rejected = parse(raw.decode("utf-8-sig"))
    directory = ROOT / ".local" / "benchmark" / "compact-comparison"
    directory.mkdir(parents=True, exist_ok=True)
    results = []
    for profile, budget in LIMITS.items():
        chosen, image = select(rules, budget)
        hits = list(chosen)
        misses = [name for name in rules if name not in chosen and
                  not any(name.split(".", i)[-1] in chosen for i in range(1, name.count(".") + 1))]
        rng = random.Random(20261209)
        queries = [(f"hit {rng.choice(hits)}" if i % 2 else f"miss {rng.choice(misses)}") + "\n"
                   for i in range(20000)]
        prefix = directory / profile
        paths = [prefix.with_suffix(extension) for extension in (".txt", ".tci", ".queries")]
        paths[0].write_text("".join(("*." if mask & 2 else "") + domain + "\n" for domain, mask in chosen.items()),
                            encoding="ascii", newline="\n")
        paths[1].write_bytes(image)
        paths[2].write_text("".join(queries), encoding="ascii", newline="\n")
        output = subprocess.check_output(["wsl", "-d", distribution, "--", "bash", "scripts/run_compact_benchmark.sh",
                                          *(path.relative_to(ROOT).as_posix() for path in paths)],
                                         cwd=ROOT, encoding="utf-8")
        results.append({"profile": profile, "limit_bytes": budget, "baseline_profile_domain_limit": 256 if profile == "base" else 2048,
                        **json.loads(output)})
    estimate = {str(count): len(encode(dict(list(rules.items())[:count])))
                for count in (5000, 20000, 50000, 100000) if count <= len(rules)}
    return {"environment": "WSL Linux native C, GCC -O2; per-query clock calls included",
            "source_sha256": hashlib.sha256(raw).hexdigest(), "unique_domains": len(rules),
            "duplicate_rules": duplicates, "rejected": rejected, "larger_index_bytes": estimate, "results": results}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--distribution", default="Ubuntu-24.04")
    parser.add_argument("--output", type=Path, required=True)
    options = parser.parse_args()
    data = json.dumps(run(options.source, options.distribution), indent=2) + "\n"
    options.output.write_text(data, encoding="utf-8")
    print(data, end="")

