#!/bin/sh
# lnp-host smoke test, no hardware: a note, SHOW and back (RETURN held), a tap on SONG>, SAVE.
# Checks: it sounds, the pictures differ where they should, the flash image is written.
#   sh targets/linux/tests/smoke.sh [build/linux/lnp-host] [runner, e.g. qemu-aarch64-static]
set -e
BIN="${1:-build/linux/lnp-host}"; RUN="$2"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
sed "s#@OUT@#$OUT#g" "$(dirname "$0")/smoke.script" > "$OUT/s.txt"
$RUN "$BIN" --data "$OUT/data" --audio none --fast --seconds 9 --script "$OUT/s.txt" --no-rt > "$OUT/log" 2>&1
cat "$OUT/log" | grep -v XDG_RUNTIME
grep -q "peak 0\.[1-9]" "$OUT/log" || { echo "smoke: FAIL silent"; exit 1; }
for f in a show b; do [ -s "$OUT/$f.ppm" ] || { echo "smoke: FAIL no picture $f"; exit 1; }; done
cmp -s "$OUT/a.ppm" "$OUT/show.ppm" && { echo "smoke: FAIL RETURN held did not reach SHOW"; exit 1; }
cmp -s "$OUT/a.ppm" "$OUT/b.ppm" && { echo "smoke: FAIL the tap on SONG> changed nothing"; exit 1; }
[ "$(wc -c < "$OUT/data/store/livenperf/flash.bin")" -eq 1048576 ] || { echo "smoke: FAIL flash.bin"; exit 1; }
echo "smoke: PASSED"
