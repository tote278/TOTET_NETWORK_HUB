"""Run the portable C blocklist engine against local real-domain samples."""
import argparse
import hashlib
import json
import random
import subprocess
from pathlib import Path

from simulator.dns import normalize

ROOT = Path(__file__).resolve().parents[1]


def load_hosts(source):
    unique = {}
    for line in source.read_text(encoding="utf-8-sig").splitlines():
        words = line.partition("#")[0].split()
        if len(words) < 2 or words[0] not in ("0.0.0.0", "127.0.0.1"):
            continue
        try:
            domain = normalize(words[1])
        except ValueError:
            continue
        if "." in domain:
            unique.setdefault(domain, None)
    return list(unique)


def measure(hosts, directory, profile, capacity, byte_limit, distribution):
    included, used = [], 0
    for domain in hosts:
        line = "*." + domain + "\n"
        if len(included) == capacity or used + len(line) > byte_limit:
            break
        included.append(domain)
        used += len(line)
    assert included and len(hosts) > len(included) + 500
    base = directory / profile
    path_rules, path_queries = base.with_suffix(".rules"), base.with_suffix(".queries")
    path_rules.write_text("".join("*." + item + "\n" for item in included), encoding="ascii", newline="\n")
    rng = random.Random(20261208)
    misses = hosts[len(included):]
    query_names = [rng.choice(included if i % 2 == 0 else misses) for i in range(50000)]
    path_queries.write_text("\n".join(query_names) + "\n", encoding="ascii", newline="\n")
    command = ["wsl", "-d", distribution, "--", "bash", "scripts/run_native_benchmark.sh",
               path_rules.relative_to(ROOT).as_posix(), path_queries.relative_to(ROOT).as_posix()]
    output = subprocess.check_output(command, cwd=ROOT, text=True, encoding="utf-8")
    return {"profile": profile, "capacity": capacity, "upload_limit_bytes": byte_limit, "input_bytes": used,
            **json.loads(output)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--origin", required=True)
    parser.add_argument("--distribution", default="Ubuntu-24.04")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    hosts = load_hosts(args.source)
    samples = ROOT / ".local" / "benchmark"
    samples.mkdir(parents=True, exist_ok=True)
    report = {"source": args.origin, "sha256": hashlib.sha256(args.source.read_bytes()).hexdigest(),
              "unique_hostnames": len(hosts), "environment": "WSL Ubuntu 24.04, GCC host C engine",
              "results": [measure(hosts, samples, profile, rules, size, args.distribution)
                          for profile, rules, size in (("base", 256, 8192), ("n16r8", 2048, 65536))]}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()

