#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
binary=$(mktemp /tmp/totet-index.XXXXXXXX)
trap 'unlink "$binary"' EXIT
gcc -O2 -Wall -Wextra -Werror -I components/dns_core/include tests/dns_compact_benchmark.c \
    components/dns_core/dns_core.c components/dns_core/dns_engine.c components/dns_core/dns_compact.c -o "$binary"
"$binary" "$@"
