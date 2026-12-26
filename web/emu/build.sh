#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF in the browser: the firmware's sources as the host tests build them (web/emu/livenperf_web.c), compiled
# to WebAssembly with Emscripten, plus the page. After Felucca's and X0X's web/emu/build.sh (GPL-3.0).
#   sh web/emu/build.sh   ->  build/emu/{index.html, worklet.js, livenperf.wasm, fonts/}   (OUT=dir to change it)
# Published copy: OUT=docs/emu sh web/emu/build.sh (GitHub Pages: /emu/). Run after one ./build.sh (build/gen: the tables, the fonts, the samples).
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/felucca_tables.h ] || { echo "emu: run ./build.sh once first (build/gen)"; exit 1; }
command -v emcc >/dev/null 2>&1 || { echo "emu: no emcc (Emscripten)"; exit 1; }
OUT=${OUT:-build/emu}
# the version: the latest release tag (v1.4.2 -> 1.4.2), passed to the firmware too (its splash and GLO > INFO);
# the firmware's development version (firmware/src/lnp_ver.h, 2.2) only without git tags (the page said v0.9 on
# 1.4.2: QA 2026-12-16)
VERSION=${EMU_VERSION:-$(git describe --tags --abbrev=0 --match 'v[0-9]*' 2>/dev/null | sed 's/^v//')}
VERSION=${VERSION:-$(sed -n 's/^#define LNP_DEV_VERSION "\([^"]*\)".*/\1/p' firmware/src/lnp_ver.h | head -n 1)}
case "${EMU_CFLAGS:-}" in *LNP_VERSION*) ;; *) EMU_CFLAGS="${EMU_CFLAGS:-} -DLNP_VERSION=\"$VERSION\"" ;; esac
# (a preview of what is not released yet: EMU_VERSION=2.0-dev EMU_CFLAGS='-DLNP_VERSION="2.0-dev"' OUT=docs/emu-2.0)
mkdir -p "$OUT/fonts"
# shellcheck disable=SC2086
emcc ${EMU_OPT:--O2} -ffp-contract=off -std=gnu99 -w ${EMU_CFLAGS:-} \
    -Ibuild/gen -Ifirmware/src -Ifirmware/hal \
    --no-entry -sSTANDALONE_WASM -sSTACK_SIZE=1048576 -sINITIAL_MEMORY=67108864 -sFILESYSTEM=0 \
    -o "$OUT/livenperf.wasm" web/emu/livenperf_web.c
# the build: a hash of what the page loads; its files are fetched with ?v=BUILD, so a publish is seen on a plain reload
# (GitHub Pages caches 10 min); the published copy also stamps the manual's links to the emulator
BUILD=$(cat "$OUT/livenperf.wasm" web/emu/worklet.js web/emu/index.html web/emu/fonts/* | sha256sum | cut -c1-8)
sed -e "s/@VERSION@/$VERSION/g" -e "s/@BUILD@/$BUILD/g" web/emu/index.html > "$OUT/index.html"
if [ "$OUT" = docs/emu ]; then
    for m in docs/manual/index.html docs/manual/es/index.html; do
        sed -i -e "s#href=\"\(\(\.\./\)\{1,2\}\)emu/\(?v=[0-9a-f]*\)\{0,1\}\"#href=\"\1emu/?v=$BUILD\"#g" "$m"
    done
fi
cp web/emu/worklet.js "$OUT/"
cp web/emu/fonts/* "$OUT/fonts/"
echo "emu: $OUT ($(wc -c < "$OUT/livenperf.wasm" | tr -d ' ') B wasm, LIVEnPERF $VERSION, build $BUILD)"
