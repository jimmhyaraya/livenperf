#!/bin/sh
# Wasmtime's C API for fw-host (targets/linux/LNP-HOST.txt "Other firmwares"), from its crate on crates.io: OUT/include and
# OUT/lib/libwasmtime.so. The image builds the same in targets/linux/buildroot/package/wasmtime-c-api-impl.
#   sh tools/build_wasmtime.sh OUT      (cargo 1.95 or newer, curl; about 2 minutes)
set -e
OUT="${1:?where to}"; V=48.0.12; SUM=abc1daba12a9d2f7315d2b6c6e072fced2bf72cbb5a80baaed27c573e2aef3fb
mkdir -p "$OUT"; OUT="$(cd "$OUT" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
curl -fsSL -o "$T/c.tar.gz" "https://static.crates.io/crates/wasmtime-c-api-impl/$V/download"
echo "$SUM  $T/c.tar.gz" | sha256sum -c - > /dev/null
tar xzf "$T/c.tar.gz" -C "$T"; cd "$T/wasmtime-c-api-impl-$V"
CARGO_PROFILE_RELEASE_LTO=thin CARGO_PROFILE_RELEASE_STRIP=debuginfo CARGO_PROFILE_RELEASE_PANIC=abort CARGO_TARGET_DIR="$T/t" \
  cargo rustc --locked --release --lib --crate-type cdylib --no-default-features --features cranelift,threads,parallel-compilation,disable-logging
rm -rf "$OUT/include" "$OUT/lib"; mkdir -p "$OUT/lib"
cp -r include "$OUT/include"
C="$(find "$T/t" -name conf.h -path "*/include/wasmtime/conf.h" | head -n 1)"; cp "${C:?no conf.h}" "$OUT/include/wasmtime/conf.h"   # (its place changes with cargo)
cp "$T/t/release/libwasmtime_c_api.so" "$OUT/lib/libwasmtime.so"
echo "wasmtime: $OUT ($V)"
