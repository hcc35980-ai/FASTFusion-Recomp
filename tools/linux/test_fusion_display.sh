#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."
unset LARECOMP_SCALE LARECOMP_WIDE_TEST
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
"${CC:-clang}" -O2 -ffunction-sections -fdata-sections -Iruntime -Iruntime/nvn \
    tools/linux/test_fusion_display.c runtime/nvn/output_scale.c -Wl,--gc-sections -lm -o "$bin"
"$bin"
"${CXX:-clang++}" -std=c++17 -Iruntime tools/linux/test_fusion_menu.cpp -o "$bin"
"$bin"
echo "Fusion menu round-trip checks passed"
