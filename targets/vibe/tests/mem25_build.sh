#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# mem25_main.c with one tree's firmware: VIBE_SDK=... ZIG=... sh targets/vibe/tests/mem25_build.sh TREE OUT.wasm
set -e
M="$(cd "$(dirname "$0")" && pwd)/mem25_main.c"; OUT="$(realpath -m "$2")"
cd "$1"
SDK="${VIBE_SDK:?set VIBE_SDK}"; ZIG="${ZIG:-zig}"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src"
sed 's#"\.\./livenperf/#"targets/vibe/livenperf/#' "$M" > "$T/m.c"
"$ZIG" cc $CF -w -I. -Itargets/vibe/livenperf/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/m.o" "$T/m.c"
for f in vibe_sdk vibe_font; do "$ZIG" cc $CF -w -c -o "$T/$f.o" "$SDK/sdk/src/$f.c"; done
mkdir -p "$(dirname "$OUT")"
"$ZIG" wasm-ld --no-entry --export-dynamic --export=__heap_base --export=__data_end --shared-memory --max-memory=67108864 \
  -z stack-size=262144 -o "$OUT" "$T"/*.o
