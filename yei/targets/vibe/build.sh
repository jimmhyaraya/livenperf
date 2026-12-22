#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF Yei Edition for the VIBE FM SDK: targets/vibe/livenperf-yei -> build/vibe/livenperf-yei.{wasm,json,png,zip}
#   VIBE_SDK=/path/to/vibe-fm-sdk  ZIG="zig" (0.13.0)  [YEI_VERSION=0.6.4]  sh targets/vibe/build.sh
# Run ./build.sh or tests/yei_render.sh once first (the generators: build/gen).
set -e
cd "$(dirname "$0")/../.."
SDK="${VIBE_SDK:?set VIBE_SDK to a checkout of github.com/Vibe-FM-SDK/vibe-fm-sdk}"
ZIG="${ZIG:-zig}"
[ -f build/gen/felucca_tables.h ] || { echo "vibe: run tests/yei_render.sh (or ./build.sh) once first (build/gen)"; exit 1; }
ID=livenperf-yei; DIR=targets/vibe/$ID; OUT=build/vibe; T=$OUT/obj
VER="${YEI_VERSION:-$(python3 -c "import json; print(json.load(open('$DIR/firmware.json'))['version'])")}"
case "$VER" in *[!0-9.]*) echo "vibe: version '$VER' is not X.Y.Z"; exit 1 ;; esac
rm -rf "$T" "$OUT/zig-cache"; mkdir -p "$T"
export ZIG_LOCAL_CACHE_DIR="$PWD/$OUT/zig-cache" ZIG_GLOBAL_CACHE_DIR="$PWD/$OUT/zig-cache"
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src"
$ZIG cc $CF -w -DFELUCCA_VERSION="\"v$VER\"" -I$DIR/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/$ID.o" "$DIR/$ID.c"
$ZIG cc $CF -w -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
$ZIG cc $CF -w -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
$ZIG wasm-ld --strip-debug --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "$OUT/$ID.wasm" "$T"/*.o
python3 - "$DIR" "$OUT" "$ID" "$VER" <<'PY'
import json, os, shutil, sys, zipfile
d, out, i, ver = sys.argv[1:]
m = json.load(open(f"{d}/firmware.json"))
m["version"] = ver
open(f"{out}/{i}.json", "w").write(json.dumps(m, ensure_ascii=False) + "\n")
if os.path.exists(f"{d}/icon.png"):
    shutil.copy(f"{d}/icon.png", f"{out}/{i}.png")
with zipfile.ZipFile(f"{out}/{i}.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for e in ("wasm", "json", "png"):
        if os.path.exists(f"{out}/{i}.{e}"):
            z.write(f"{out}/{i}.{e}", f"{i}.{e}")
PY
echo "vibe: $OUT/$ID.wasm ($(( $(wc -c < "$OUT/$ID.wasm") / 1024 )) KB) + $ID.zip, version $VER"
