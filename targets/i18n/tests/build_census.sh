#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The languages' census build: VIBE_SDK=... ZIG=... sh targets/i18n/tests/build_census.sh [out.wasm]
set -e
cd "$(dirname "$0")/../../.."
SDK="${VIBE_SDK:?set VIBE_SDK}"; ZIG="${ZIG:-zig}"; OUT="${1:-build/i18n/census.wasm}"
T=build/i18n/obj; mkdir -p "$T" "$(dirname "$OUT")"
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src"
"$ZIG" cc $CF -w -Itargets/vibe/livenperf/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/census.o" targets/i18n/tests/census_i18n.c
for f in vibe_sdk vibe_font; do [ -f "$T/$f.o" ] || "$ZIG" cc $CF -w -c -o "$T/$f.o" "$SDK/sdk/src/$f.c"; done
"$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end --shared-memory --max-memory=67108864 \
  -z stack-size=262144 -o "$OUT" "$T"/*.o
