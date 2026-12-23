#!/bin/sh
# A Launchkey's pedal (it says CC 64): GLO > MIDI OPTIONS, F6. NEXT BANK (as it comes): a press goes to the next bank, as the
# SMK-37's pedal does; SUSTAIN: the notes held, the bank as it was. The choice is there at the next start.
#   sh targets/linux/tests/pedal.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"
OUT="${KEEP:-$(mktemp -d)}"; [ -n "$KEEP" ] || trap 'rm -rf "$OUT"' EXIT
run() { "$BIN" --data "$OUT/data" --audio none --fast --no-rt --ctlr launchkey-mk4 --ctlr-log "$OUT/$1.txt" --seconds "$2" --script "$OUT/s.txt" > "$OUT/$1.log" 2>&1; }
{ echo "2500 dev 1 b0 4a 7f"; echo "2600 dev 1 b0 4a 00"; } > "$OUT/first"          # (the quick start closed)
foot() { echo "$1 dev 0 b0 40 7f"; echo "$(($1 + 100)) dev 0 b0 40 00"; }
{ cat "$OUT/first"; echo "3900 shot $OUT/a.ppm"; foot 4000; echo "7000 shot $OUT/b.ppm"; } > "$OUT/s.txt"; run one 8
cmp -s "$OUT/a.ppm" "$OUT/b.ppm" && { echo "pedal: FAIL a press changed nothing"; exit 1; }
{ echo "4000 btn F1 1"; echo "4060 btn F1 0"
  for t in 4300 4400 4500 4600; do echo "$t enc B 1"; done
  echo "4800 shot $OUT/g.ppm"; echo "4900 btn F6 1"; echo "4960 btn F6 0"; echo "5300 shot $OUT/h.ppm"; } > "$OUT/s.txt"; run two 6
grep -q "PEDAL: SUSTAIN" "$OUT/two.log" || { echo "pedal: FAIL F6 did not change it"; exit 1; }
{ echo "3900 shot $OUT/a.ppm"; foot 4000; echo "7000 shot $OUT/b.ppm"; } > "$OUT/s.txt"; run three 8
grep -q "PEDAL: SUSTAIN" "$OUT/three.log" || { echo "pedal: FAIL not kept"; exit 1; }
cmp -s "$OUT/a.ppm" "$OUT/b.ppm" || { echo "pedal: FAIL the sustain changed the screen"; exit 1; }

echo "pedal: PASSED"
