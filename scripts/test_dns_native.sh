#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
binary=$(mktemp /tmp/totet-dns.XXXXXXXX)
fixture=$(mktemp /tmp/totet-compact.XXXXXXXX)
wire=$(mktemp /tmp/totet-iot.XXXXXXXX)
trap 'unlink "$binary"; unlink "$fixture"; unlink "$wire"' EXIT
include=(-I components/dns_core/include)
options=(-std=c11 -Wall -Wextra -Werror)
core=components/dns_core/dns_core.c
engine=components/dns_core/dns_engine.c
transport=components/dns_core/dns_transport.c

gcc "${options[@]}" "${include[@]}" -O1 -g -fsanitize=address,undefined -no-pie \
    tests/dns_perf_test.c components/dns_core/dns_perf.c -o "$binary"
"$binary"

gcc "${options[@]}" "${include[@]}" -O2 tests/dns_core_test.c "$core" -o "$binary"
"$binary"
printf 'PASS DNS C V0.1 parser tests\n'
gcc "${options[@]}" "${include[@]}" -O1 -g -fsanitize=address,undefined -no-pie \
    tests/dns_v02_test.c "$core" "$engine" -o "$binary"
"$binary"
gcc "${options[@]}" "${include[@]}" -O2 -pthread \
    tests/dns_transport_test.c "$core" "$engine" "$transport" -o "$binary"
timeout 10 "$binary"
python3 -c 'import sys; from scripts.build_blocklist import encode; open(sys.argv[1], "wb").write(encode({"example.test":2,"exact.test":1,"long.sub.example.test":2,"a.test":1}))' "$fixture"
gcc "${options[@]}" "${include[@]}" -O1 -g -fsanitize=address,undefined -no-pie \
    tests/dns_compact_test.c "$core" components/dns_core/dns_compact.c -o "$binary"
"$binary" "$fixture"
gcc "${options[@]}" "${include[@]}" -O2 tests/dns_route_test.c components/dns_core/dns_route.c -o "$binary"
"$binary"
gcc "${options[@]}" -I components/web_server/include -O2 tests/http_authority_test.c -o "$binary"
"$binary"
gcc "${options[@]}" -I components/wifi_manager/include -O2 tests/wifi_recovery_test.c \
    components/wifi_manager/wifi_recovery.c -o "$binary"
"$binary"
gcc "${options[@]}" -I components/wifi_manager/include -O2 tests/clock_sync_test.c \
    components/wifi_manager/clock_sync_retry.c -o "$binary"
"$binary"
gcc "${options[@]}" -I components/security/include -O2 -shared -fPIC components/security/password_kdf.c -o "$binary"
python3 tests/password_kdf_vector.py "$binary"
gcc "${options[@]}" -I shared/uart -O1 -g -fsanitize=address,undefined -no-pie \
    tests/uart_wire_test.c shared/uart/totet_uart.c -o "$binary"
"$binary"
gcc "${options[@]}" -I shared/uart -O1 -g -fsanitize=address,undefined -no-pie \
    tests/display_runtime_test.c shared/uart/display_link.c -o "$binary"
"$binary"
g++ -std=c++11 -Wall -Wextra -Werror -Islave/src -O1 -g -fsanitize=address,undefined -no-pie \
    tests/display_model_test.cpp slave/src/display_model.cpp slave/src/display_font.cpp -o "$binary"
"$binary"
g++ -std=c++11 -Wall -Wextra -Werror -Itests/stubs -Islave/src -Ishared/uart \
    -O1 -g -fsanitize=address,undefined -no-pie \
    tests/display_spi_test.cpp slave/src/screen.cpp slave/src/display_model.cpp -o "$binary"
"$binary"
gcc "${options[@]}" -Ishared/uart -O1 -g -fsanitize=address,undefined -c slave/src/display_wire.c -o "$wire"
g++ -std=c++11 -Wall -Wextra -Werror -Ishared/uart -Islave/src -O1 -g -fsanitize=address,undefined -no-pie \
    tests/peripheral_model_test.cpp slave/src/peripheral_model.cpp "$wire" -o "$binary"
"$binary"
gcc "${options[@]}" -Icomponents/rgb_light/include -O1 -g -fsanitize=address,undefined -no-pie \
    tests/rgb_model_test.c components/rgb_light/rgb_model.c -o "$binary"
"$binary"
g++ -std=c++11 -Wall -Wextra -Werror -Islave/src -O1 -g -fsanitize=address,undefined -no-pie \
    tests/game_engine_test.cpp slave/src/game_engine.cpp slave/src/arcade_games.cpp slave/src/display_model.cpp -o "$binary"
"$binary"
g++ -std=c++11 -Wall -Wextra -Werror -Islave/src -O1 -g -fsanitize=address,undefined -no-pie \
    tests/local_control_test.cpp slave/src/local_command.cpp -o "$binary"
"$binary"
gcc "${options[@]}" -Icomponents/rgb_light/include -O1 -g -fsanitize=address,undefined -no-pie \
    tests/automation_model_test.c components/rgb_light/automation_model.c -o "$binary"
"$binary"
gcc "${options[@]}" -Icomponents/vision -O1 -g -fsanitize=address,undefined -no-pie tests/vision_test.c components/vision/cv.c -o "$binary"
"$binary"
