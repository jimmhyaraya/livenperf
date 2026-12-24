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
# the version on the splash and in INFO: LNP_VERSION, or the core's own (lnp_ver.h, "2.4-DEV": 2.4)
VER="${LNP_VERSION:-$(sed -n 's/^#define LNP_DEV_VERSION "\([0-9.]*\).*/\1/p' firmware/src/lnp_ver.h)}"
case "$VER" in ''|*[!0-9.]*) echo "linux: LNP_VERSION '$VER' is not X.Y.Z"; exit 1 ;; esac
REL=; case "${LNP_VERSION:-}" in [0-9].[0-9]|[0-9].[0-9].*) R="${VER#*.}"; REL="-DLNP_REL=${VER%%.*}${R%%.*}u" ;; esac   # (a release: what the web editor is told, lnp_ver.h)
CF="-O2 -ffast-math -g -w -DLNP_VERSION=\"$VER\" $REL -I$SDK/sdk/include -I$SDK/sdk/src $CFLAGS_EXTRA"
LIBS="-lm -lpthread"
[ -n "$SAN" ] && CF="$CF -fsanitize=$SAN -fno-omit-frame-pointer -O1" && LIBS="$LIBS -fsanitize=$SAN"
HF="-DLNP_ALSA=$ALSA -DLNP_SDL=$SDL"
[ "$ALSA" = 1 ] && HF="$HF $(${PKG_CONFIG:-pkg-config} --cflags alsa)" && LIBS="$LIBS $(${PKG_CONFIG:-pkg-config} --libs alsa)"
[ "$SDL" = 1 ] && HF="$HF $(${PKG_CONFIG:-pkg-config} --cflags sdl2)" && LIBS="$LIBS $(${PKG_CONFIG:-pkg-config} --libs sdl2)"
T="$OUT/obj"; rm -rf "$T"; mkdir -p "$T"
$CC $CF -Ibuild/gen -Ifirmware/src -Ifirmware/hal -c -o "$T/livenperf.o" targets/vibe/livenperf/livenperf.c
$CC $CF -c -o "$T/vibe_sdk.o" "$SDK/sdk/src/vibe_sdk.c"
$CC $CF -c -o "$T/vibe_font.o" "$SDK/sdk/src/vibe_font.c"
$CC $CF -Wall $HF -c -o "$T/lnp_linux.o" targets/linux/lnp_linux.c
$CC -o "$OUT/lnp-host" "$T"/*.o $LIBS
# fw-menu: the list of the other firmwares (LNP-HOST.txt); the host as for one of them, without Wasmtime
mkdir -p "$T/fw"
$CC $CF -Wall $HF -DLNP_WASM=1 -c -o "$T/fw/linux.o" targets/linux/lnp_linux.c
$CC $CF -Wall -Wextra -c -o "$T/fw/menu.o" targets/linux/fw_menu.c
$CC -o "$OUT/fw-menu" "$T/fw/linux.o" "$T/fw/menu.o" "$T/vibe_sdk.o" "$T/vibe_font.o" $LIBS
# fw-host: other firmwares, their .wasm run by Wasmtime (its C API: WASMTIME=<folder with include/ and lib/>); without it: not built
if [ -n "$WASMTIME" ]; then
  $CC $CF -Wall -Wextra -Wno-missing-field-initializers -I"$WASMTIME/include" -c -o "$T/fw/wasm.o" targets/linux/lnp_wasm.c
  $CC -o "$OUT/fw-host" "$T/fw/linux.o" "$T/fw/wasm.o" $LIBS -L"$WASMTIME/lib" -lwasmtime -Wl,-rpath,"${WASMTIME_RPATH:-$WASMTIME/lib}"
fi
$CC $CF -Wall $HF -o "$OUT/lnp-ping" targets/linux/lnp_ping.c $LIBS
# lnp-web: the editor on the box (LNP-HOST.txt); nothing but libc
$CC -O2 -g -Wall -Wextra $CFLAGS_EXTRA ${SAN:+-fsanitize=$SAN} -o "$OUT/lnp-web" targets/linux/lnp_web.c
echo "linux: $OUT/lnp-host (version $VER, ALSA=$ALSA SDL=$SDL $CC)"
