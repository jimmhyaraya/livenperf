#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# LIVEnPERF Yei Edition in the browser: the firmware's sources for the SMK-37 (web/emu-yei/yei_web.c: BOARD_SMK37,
# FELUCCA_JUNO, FELUCCA_SLICE=0) compiled to WebAssembly, plus the page. No Emscripten: Zig's clang and its WASI
# C library (pip install ziglang==0.13.0, as LIVEnPERF's VIBE build), a reactor module whose only import is WASI's
# random_get (the worklet gives it). After Felucca's web/emu/build.sh (GPL-3.0).
#   sh web/emu-yei/build.sh   ->  build/emu-yei/{index.html, worklet.js, yei.wasm}   (OUT=dir to change it)
# Needs build/gen (the tables, the fonts, the Yei logos and files list): tests/yei_render.sh makes it on a fresh
# checkout, or ./build.sh. ZIG='python3 -m ziglang' (the default) or ZIG=zig (0.13).
set -e
cd "$(dirname "$0")/../.."
[ -f build/gen/felucca_tables.h ] && [ -f build/gen/yei_files.h ] && [ -f build/gen/yei_logos.h ] ||
    { echo "emu-yei: run tests/yei_render.sh (or ./build.sh) once first (build/gen)"; exit 1; }
ZIG=${ZIG:-python3 -m ziglang}
$ZIG version >/dev/null 2>&1 || { echo "emu-yei: no Zig (pip install ziglang==0.13.0, or ZIG=/path/to/zig)"; exit 1; }
OUT=${OUT:-build/emu-yei}
YEI_VERSION=${YEI_VERSION:-v0.1.1}   # the version the splash and ABOUT show (the packages': CI's --release)
mkdir -p "$OUT"
# shellcheck disable=SC2086
$ZIG cc --target=wasm32-wasi -mexec-model=reactor ${EMU_OPT:--O2} -ffp-contract=off -std=gnu99 -w ${EMU_CFLAGS:-} \
    "-DFELUCCA_VERSION=\"$YEI_VERSION\"" -Ibuild/gen -Ifirmware/src -s -Wl,-z,stack-size=1048576 \
    -o "$OUT/yei.wasm" web/emu-yei/yei_web.c
# the build: a hash of what the page loads; its files are fetched with ?v=BUILD, so a publish is seen on a reload
BUILD=$(cat "$OUT/yei.wasm" web/emu-yei/worklet.js web/emu-yei/index.html | sha256sum | cut -c1-8)
sed -e "s/@BUILD@/$BUILD/g" web/emu-yei/index.html > "$OUT/index.html"
cp web/emu-yei/worklet.js "$OUT/"
echo "emu-yei: $OUT ($(wc -c < "$OUT/yei.wasm" | tr -d ' ') B wasm, build $BUILD)"
