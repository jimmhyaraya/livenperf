#!/bin/sh
# (2.5) Switched on in rehearsal, the bank played last (4 s on it), ended while a note is held or in rest; one passed by is
# not; in SHOW the set's first, and what bank SHOW was on is not kept.
#   sh targets/linux/tests/last_bank.sh [build/linux/lnp-host]
set -e
BIN="${1:-build/linux/lnp-host}"
O="${KEEP:-$(mktemp -d)}"; [ -n "$KEEP" ] || trap 'rm -rf "$O"' EXIT
F=0
say() { if [ "$1" = 0 ]; then echo "ok   $2"; else echo "FAIL $2"; F=$((F + 1)); fi; }
host() { D="$1"; S="$2"; "$BIN" --data "$O/$D" --audio none --no-rt --seconds "$S" --script "$O/s" --fast > "$O/log" 2>&1; }
b() { echo "$1 btn $2 1"; echo "$(($1 + 50)) btn $2 0"; }
same() { python3 - "$O/$1.ppm" "$O/$2.ppm" <<'P'
import sys
def rd(f):
    b = open(f, 'rb').read(); return b[len(b) - 480 * 320 * 3:][480 * 3 * 38:480 * 3 * 140]     # the bank's name and its preset
sys.exit(0 if rd(sys.argv[1]) == rd(sys.argv[2]) else 1)
P
}
b 2500 RETURN > "$O/s"; host base 60
{ echo "3000 shot $O/b1.ppm"; b 3500 F6; echo "7000 shot $O/b2.ppm"; b 7500 F6; echo "11000 shot $O/b3.ppm"; } > "$O/s"
rm -rf "$O/d"; cp -r "$O/base" "$O/d"; host d 12
r=0; same b1 b2 && r=1; same b2 b3 && r=1; say $r "three banks to tell apart"
# back WHAT SECONDS BANK "lines": ended after SECONDS, started again: BANK's picture
back() {
    rm -rf "$O/d"; cp -r "$O/base" "$O/d"; echo "$4" | sort -n > "$O/s"; host d "$2"
    echo "7000 shot $O/now.ppm" > "$O/s"; host d 8
    r=0; same now "$3" || r=1; say $r "$1"
}
back "BANK> and 5 s on it, ended in a rest: that bank" 9 b2 "$(b 3500 F6)"
back "BANK> twice, a note held on: the third" 13 b3 "$(b 3500 F6; b 4500 F6; echo 6000 midi 90 3c 64)"
back "BANK> twice, ended 2 s after the last: the first yet" 6 b1 "$(b 3500 F6; b 3900 F6)"
back "BANK> twice and back to the first: the first" 16 b1 "$(b 3500 F6; b 4200 F6; b 9500 F5; b 10200 F5)"
SHOW="$(echo 9500 btn RETURN 1; echo 12800 btn RETURN 0)"
back "the second, then SHOW: SHOW starts on the set's first" 18 b1 "$(b 3500 F6; echo "$SHOW")"
[ $F = 0 ] && echo "last_bank: PASSED" || { echo "last_bank: $F FAILED"; exit 1; }
