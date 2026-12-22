#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Copyright (C) 2026 ARAMAR SpA
# stagedsp: the same bits from every compiler at hand. ZIG (default: zig) and node add WebAssembly; absent, they are skipped.
# CC_A64 (a static AArch64 compiler) with qemu-aarch64 (or an AArch64 machine) adds AArch64: asked for, it must run.
set -e
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
F="-fno-math-errno -ffp-contract=off"
: > "$T/r"
for c in gcc clang; do
  command -v $c > /dev/null || { echo "$c: not here, skipped"; continue; }
  for o in -O0 -O3; do $c $o $F -o "$T/a" bits.c ../stagedsp.c -lm; echo "$("$T/a") $c $o" | tee -a "$T/r"; done
done
if command -v "${ZIG:-zig}" > /dev/null && command -v node > /dev/null; then
  "${ZIG:-zig}" cc -target wasm32-freestanding -O3 $F -nostdlib -Wl,--no-entry -Wl,--export=run -o "$T/a.wasm" bits.c ../stagedsp.c
  node -e 'WebAssembly.instantiate(require("fs").readFileSync(process.argv[1])).then(m=>console.log((m.instance.exports.run(6000)>>>0)+" wasm32"))' "$T/a.wasm" | tee -a "$T/r"
else echo "wasm32: no zig or node, skipped"; fi
if [ -n "$CC_A64" ]; then
  Q=; [ "$(uname -m)" = aarch64 ] || Q=qemu-aarch64
  for o in -O0 -O3; do $CC_A64 $o $F -static -o "$T/a64" bits.c ../stagedsp.c -lm; echo "$($Q "$T/a64") aarch64 $o" | tee -a "$T/r"; done
fi
[ "$(cut -d' ' -f1 "$T/r" | sort -u | wc -l)" = 1 ] && echo "stagedsp: the same bits" || { echo "stagedsp: DIFFERENT BITS"; exit 1; }
