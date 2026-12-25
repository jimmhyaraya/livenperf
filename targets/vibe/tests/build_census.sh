#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# The census build (census_main.c: livenperf.c + lnp_census_state) and the compiled PAGES[] as JSON, then the walk.
#   VIBE_SDK=... ZIG=... sh targets/vibe/tests/build_census.sh [outdir] [depth]
set -e
cd "$(dirname "$0")/../../.."
SDK="${VIBE_SDK:?set VIBE_SDK}"; ZIG="${ZIG:-zig}"; OUT="${1:-build/vibe/census}"; DEPTH="${2:-12}"
T=build/vibe/census-obj; rm -rf "$T"; mkdir -p "$T" "$OUT"
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src"
INC="-Itargets/vibe/livenperf/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal"
"$ZIG" cc $CF -w $INC -c -o "$T/census.o" targets/vibe/tests/census_main.c
"$ZIG" cc $CF -w -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
"$ZIG" cc $CF -w -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
"$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "$T/census.wasm" "$T"/census.o "$T"/vibe_sdk.o "$T"/vibe_font.o
"$ZIG" cc $CF -w $INC -E -o "$T/pp.c" targets/vibe/livenperf/livenperf.c
python3 -c "
import re, json, sys
s = open('$T/pp.c').read(); i = s.index('page_t PAGES[] ='); j = s.index('};', i)
json.dump(re.findall(r'\{\s*\"([^\"]*)\"\s*,\s*(FAM_\w+)\s*,\s*(SC_\w+)\s*,\s*(GR_\w+)\s*,', s[i:j]), open('$T/pages.json', 'w'))"
node targets/vibe/tests/screen_census.mjs "$T/census.wasm" "$T/pages.json" "$OUT" "$DEPTH"
