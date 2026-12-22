#!/bin/sh
# lnp-host: LIVEnPERF as a native Linux program (targets/linux/LNP-HOST.txt). The firmware's C is the VIBE target's,
# unchanged (targets/vibe/livenperf/livenperf.c), with the VIBE FM SDK's glue (Apache-2.0).
#   VIBE_SDK=<checkout of github.com/Vibe-FM-SDK/vibe-fm-sdk> sh tools/build_linux.sh
# Variables: CC (cc; "zig cc -target aarch64-linux-musl" for the Orange Pi without its libraries), ALSA=1|0, SDL=1|0,
#   OUT (build/linux), SAN=thread|address (a sanitizer build, for the tests), CFLAGS_EXTRA.
set -e
cd "$(dirname "$0")/.."
SDK="${VIBE_SDK:?set VIBE_SDK to a checkout of github.com/Vibe-FM-SDK/vibe-fm-sdk}"
CC="${CC:-cc}"; OUT="${OUT:-build/linux}"
ALSA="${ALSA:-$(${PKG_CONFIG:-pkg-config} --exists alsa 2>/dev/null && echo 1 || echo 0)}"
SDL="${SDL:-$(${PKG_CONFIG:-pkg-config} --exists sdl2 2>/dev/null && echo 1 || echo 0)}"
[ -f build/gen/felucca_tables.h ] || { echo "linux: run the generators first (build/gen, as in .github/workflows/vibe.yml)"; exit 1; }
CF="-O2 -ffast-math -g -w -I$SDK/sdk/include -I$SDK/sdk/src $CFLAGS_EXTRA"
LIBS="-lm -lpthread"
[ -n "$SAN" ] && CF="$CF -fsanitize=$SAN -fno-omit-frame-pointer -O1" && LIBS="$LIBS -fsanitize=$SAN"
HF="-DLNP_ALSA=$ALSA -DLNP_SDL=$SDL"
[ "$ALSA" = 1 ] && HF="$HF $(${PKG_CONFIG:-pkg-config} --cflags alsa)" && LIBS="$LIBS $(${PKG_CONFIG:-pkg-config} --libs alsa)"
[ "$SDL" = 1 ] && HF="$HF $(${PKG_CONFIG:-pkg-config} --cflags sdl2)" && LIBS="$LIBS $(${PKG_CONFIG:-pkg-config} --libs sdl2)"
T="$OUT/obj"; rm -rf "$T"; mkdir -p "$T"
# (the HQ sound: lib/stagedsp on its own, strict floating point: the same bits as the .wasm; lnp_hq.h)
$CC $(echo "$CF" | sed 's/-ffast-math//') -O3 -fno-math-errno -ffp-contract=off -c -o "$T/stagedsp.o" lib/stagedsp/stagedsp.c
$CC $CF -DLNP_HQ=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/livenperf.o" targets/vibe/livenperf/livenperf.c
$CC $CF -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
$CC $CF -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
$CC $CF -Wall $HF -c -o "$T/lnp_linux.o" targets/linux/lnp_linux.c
$CC -o "$OUT/lnp-host" "$T"/*.o $LIBS
echo "linux: $OUT/lnp-host (ALSA=$ALSA SDL=$SDL $CC)"
