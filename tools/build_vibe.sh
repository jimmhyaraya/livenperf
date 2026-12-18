#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF on VIBE: builds targets/vibe/livenperf into build/vibe/livenperf.{wasm,zip} with the VIBE FM SDK's flags
# (its tools/build.sh, which takes no include paths of a firmware's own).
#   VIBE_SDK=/path/to/vibe-fm-sdk  ZIG=zig (0.13.0)  sh tools/build_vibe.sh
# Run ./build.sh once first, or the generators (build/gen), as for the emulator.
set -e
cd "$(dirname "$0")/.."
SDK="${VIBE_SDK:?set VIBE_SDK to a checkout of github.com/Vibe-FM-SDK/vibe-fm-sdk}"
ZIG="${ZIG:-zig}"
[ -f build/gen/felucca_tables.h ] || { echo "vibe: run the generators first (build/gen)"; exit 1; }
DIR=targets/vibe/livenperf; T=build/vibe/obj; OUT=build/vibe
rm -rf "$T" build/vibe/zig-cache; mkdir -p "$T"
# (zig's cache does not record __has_include: a port's new v_io.c / v_media.c came out missing. A fresh cache each time.)
export ZIG_LOCAL_CACHE_DIR="$PWD/build/vibe/zig-cache" ZIG_GLOBAL_CACHE_DIR="$PWD/build/vibe/zig-cache"
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src ${VIBE_CFLAGS:-}"   # (VIBE_CFLAGS: e.g. -DLNP_V21=1)
"$ZIG" cc $CF -w -I$DIR/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/livenperf.o" "$DIR/livenperf.c"
"$ZIG" cc $CF -w -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
"$ZIG" cc $CF -w -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
"$ZIG" wasm-ld --strip-debug --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "$OUT/livenperf.wasm" "$T"/*.o
cp "$DIR/firmware.json" "$OUT/livenperf.json"
[ -f "$DIR/icon.png" ] && cp "$DIR/icon.png" "$OUT/livenperf.png"
(cd "$OUT" && rm -f livenperf.zip && python3 -c "
import zipfile, os
z = zipfile.ZipFile('livenperf.zip', 'w', zipfile.ZIP_DEFLATED)
for f in ('livenperf.wasm', 'livenperf.json', 'livenperf.png'):
    os.path.exists(f) and z.write(f)")
echo "vibe: $OUT/livenperf.wasm ($(( $(wc -c < "$OUT/livenperf.wasm") / 1024 )) KB) + livenperf.zip"
