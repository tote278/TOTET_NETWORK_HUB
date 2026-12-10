#!/usr/bin/env bash
set -euo pipefail
binary=$(mktemp /tmp/totet-bench.XXXXXXXX)
trap 'unlink "$binary"' EXIT
gcc -O2 -Wall -Wextra -Werror -I components/dns_core/include \
    tests/dns_index_benchmark.c components/dns_core/dns_core.c components/dns_core/dns_engine.c -o "$binary"
"$binary" "$@"
