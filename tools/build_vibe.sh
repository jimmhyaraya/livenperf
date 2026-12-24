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
# (2.3.3, Jim: the hub showed the VIBE as 2.0) the version, one for the splash, INFO and livenperf.json: LNP_VERSION, or
# the CI's ref (release/vX.Y.Z or the tag vibe-vX.Y.Z); none (a dev build): the splash's own default, the json as it is
VER="${LNP_VERSION:-}"
case "${VER:-${GITHUB_REF_NAME:-}}" in
  release/v*) VER="${GITHUB_REF_NAME#release/v}" ;;
  vibe-v*) VER="${GITHUB_REF_NAME#vibe-v}" ;;
esac
case "$VER" in *[!0-9.]*) echo "vibe: LNP_VERSION '$VER' is not X.Y.Z"; exit 1 ;; esac
VDEF=; [ -n "$VER" ] && VDEF="-DLNP_VERSION=\"$VER\""
case "$VER" in [0-9].[0-9]|[0-9].[0-9].*) R="${VER#*.}"; VDEF="$VDEF -DLNP_REL=${VER%%.*}${R%%.*}u" ;; esac   # (what the web editor is told: lnp_ver.h)
CF="-target wasm32-freestanding -O2 -ffast-math -fno-builtin-memset -matomics -mbulk-memory -I$SDK/sdk/include -I$SDK/sdk/src $VDEF ${VIBE_CFLAGS:-}"   # (VIBE_CFLAGS: e.g. -DLNP_V21=1)
"$ZIG" cc $CF -w -I$DIR/freestanding -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/livenperf.o" "$DIR/livenperf.c"
"$ZIG" cc $CF -w -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
"$ZIG" cc $CF -w -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
"$ZIG" wasm-ld --strip-debug --no-entry --export-dynamic --export=__heap_base --export=__data_end \
  --shared-memory --max-memory=67108864 -z stack-size=262144 -o "$OUT/livenperf.wasm" "$T"/*.o
python3 - "$DIR/firmware.json" "$OUT/livenperf.json" "$VER" <<'PY'
import json, sys
m = json.load(open(sys.argv[1]))
if sys.argv[3]:
    m["version"] = sys.argv[3]                    # (2.3.3) the release's own: VIBE hosts show it
open(sys.argv[2], "w").write(json.dumps(m, ensure_ascii=False) + "\n")
PY
[ -f "$DIR/icon.png" ] && cp "$DIR/icon.png" "$OUT/livenperf.png"
# (SDK 16) our Editor page, shown by VIBE FM VST and the emulator, never by a VIBE: VIBE_EDITOR=<its folder>; none: no page
rm -rf "$OUT/livenperf.editor"
if [ -n "$VIBE_EDITOR" ]; then
  [ -f "$VIBE_EDITOR/index.html" ] || { echo "vibe: $VIBE_EDITOR has no index.html"; exit 1; }
  cp -r "$VIBE_EDITOR" "$OUT/livenperf.editor"
  KB=$(du -sk --apparent-size "$OUT/livenperf.editor" | cut -f1); [ "$KB" -le 2048 ] || { echo "vibe: the Editor page is $KB KB, 2048 at most"; exit 1; }
fi
(cd "$OUT" && rm -f livenperf.zip && python3 -c "
import zipfile, os
z = zipfile.ZipFile('livenperf.zip', 'w', zipfile.ZIP_DEFLATED)
for f in ('livenperf.wasm', 'livenperf.json', 'livenperf.png'):
    os.path.exists(f) and z.write(f)
for d, _, fs in sorted(os.walk('livenperf.editor')):
    for f in sorted(fs): z.write(os.path.join(d, f))")
echo "vibe: $OUT/livenperf.wasm ($(( $(wc -c < "$OUT/livenperf.wasm") / 1024 )) KB) + livenperf.zip, version ${VER:-dev (json as is)}"
