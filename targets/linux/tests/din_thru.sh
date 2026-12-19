#!/bin/sh
# DIN OUT (GLO > MIDI OPTIONS, F5): the key shows where the host has a DIN port (LNP_TEST_DIN stands in for it),
# cycles OUT -> OUT+THRU -> THRU -> OUT, and lnp-host takes each mode from midi-thru.cfg (and finds it at the next start).
#   sh targets/linux/tests/din_thru.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
{ echo "3700 btn HOME 1"; echo "3760 btn HOME 0"; echo "4000 btn F1 1"; echo "4060 btn F1 0"
  for t in 4300 4400 4500 4600; do echo "$t enc B 1"; done
  for t in 4900 5300; do echo "$t btn F5 1"; echo "$((t + 60)) btn F5 0"; done; } > "$OUT/s.txt"
LNP_TEST_DIN=1 "$BIN" --data "$OUT/data" --audio none --fast --seconds 6 --script "$OUT/s.txt" --no-rt > "$OUT/log" 2>&1
grep "DIN OUT" "$OUT/log" || true
grep -q "DIN OUT: OUT+THRU" "$OUT/log" && grep -q "DIN OUT: THRU" "$OUT/log" || { echo "din_thru: FAIL the key did not cycle"; exit 1; }
"$BIN" --data "$OUT/data" --audio none --fast --seconds 1 --no-rt > "$OUT/log2" 2>&1
grep -q "DIN OUT: THRU" "$OUT/log2" || { echo "din_thru: FAIL the mode not taken at the next start"; exit 1; }
echo "din_thru: PASSED"
