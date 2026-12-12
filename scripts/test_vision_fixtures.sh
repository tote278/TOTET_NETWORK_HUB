#!/usr/bin/env bash
set -eu
export UBSAN_OPTIONS=halt_on_error=1
lib=managed_components/espressif__quirc/quirc/lib
bin=$(mktemp /tmp/totet-vision.XXXXXXXX)
trap 'unlink "$bin"' EXIT
cc -std=c11 -O1 -g -Wall -Wextra -fsanitize=address,undefined -no-pie -Icomponents/vision -I"$lib" \
   -DQUIRC_FLOAT_TYPE=float -DQUIRC_USE_TGMATH tests/vision_fixture_test.c components/vision/cv.c components/vision/qr_safe.c "$lib"/*.c -lm -o "$bin"
"$bin"
