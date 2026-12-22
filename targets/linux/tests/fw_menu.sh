#!/bin/sh
# The other firmwares' list (fw-menu) and LIVEnPERF's way to it (GLO > INFO, F6): only where the host has the list, and
# only stopped; LIVEnPERF saves and ends with 77.
#   sh targets/linux/tests/fw_menu.sh [build/linux]
set -e
B="${1:-build/linux}"; O="${KEEP:-$(mktemp -d)}"; [ -n "$KEEP" ] || trap 'rm -rf "$O"' EXIT
fail() { echo "fw_menu: FAIL $*"; tail -5 "$O/log"; exit 1; }
export LNP_FW_DIR="$O/fw" LNP_FW_RUN="$O/run"; mkdir -p "$O/fw"
for i in obervave beta alpha c1 c2 c3 c4 c5 c6; do head -c 4000 /dev/zero > "$O/fw/$i.wasm"; done; : > "$O/fw/No.wasm"; mkdir -p "$O/fw/dir.wasm"
menu() { rm -f "$O/run"; printf '%s\n' "$@" > "$O/s"; rc=0; "$B/fw-menu" --fw menu.wasm --data "$O/d" --audio none --fast --no-rt --seconds 3 --ctlr launchkey-mk4 --ctlr-log "$O/dev" --script "$O/s" > "$O/log" 2>&1 || rc=$?; }
menu "500 shot $O/m.ppm" "600 enc DATA 1" "700 btn DATA_PUSH 1"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "DATA: $rc"
menu "500 touch 200 90" ; [ "$rc $(cat "$O/run")" = "0 alpha" ] || fail "a tap on the one chosen: $rc"
menu "500 touch 200 120" "600 touch 440 300"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "a tap, RUN: $rc"
menu "500 enc DATA 50" "600 shot $O/e.ppm" "700 btn F6 1"; [ "$rc $(cat "$O/run")" = "0 obervave" ] || fail "the last: $rc"
for k in "btn RETURN 1" "btn F1 1" "touch 40 300" "dev 1 b0 33 7f"; do menu "500 $k"; [ $rc = 0 ] && [ ! -e "$O/run" ] && ! grep -q "^lnp-host: 3.0 s" "$O/log" || fail "$k: $rc"; done
menu "500 btn F5 1"; [ $rc = 75 ] || fail "READ USB: $rc"
menu "500 dev 1 bf 56 41" "700 dev 1 b0 34 7f"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "a Launchkey: $rc"    # (its second knob, its SAVE)
grep -q "41 4c 50 48 41" "$O/dev" || fail "the name is not on its screen"
rm -rf "$O/fw"; menu "500 shot $O/n.ppm" "600 btn F6 1"; [ $rc = 0 ] && [ ! -e "$O/run" ] || fail "none: $rc"

lnp() { printf '%s\n' "2500 btn RETURN 1" "2560 btn RETURN 0" "4000 btn F1 1" "4060 btn F1 0" "4300 btn LEFT 1" "4360 btn LEFT 0" \
  "4500 btn F4 1" "4560 btn F4 0" "4700 enc E1 30" "4800 enc E1 -1" "4900 btn DATA_PUSH 1" "4960 btn DATA_PUSH 0" "$@" > "$O/s"
  rc=0; "$B/lnp-host" --data "$O/l" --audio none --fast --no-rt --seconds 8 --script "$O/s" > "$O/log" 2>&1 || rc=$?; }
LNP_FW_MENU=1; export LNP_FW_MENU
lnp "5500 shot $O/i1.ppm" "5600 btn F6 1"; [ $rc = 77 ] || fail "LIVEnPERF's key: $rc"
lnp "5200 btn PLAY 1" "5260 btn PLAY 0" "5500 shot $O/i2.ppm" "5600 btn F6 1"; [ $rc = 0 ] || fail "while it plays: $rc"
unset LNP_FW_MENU
lnp "5500 shot $O/i3.ppm" "5600 btn F6 1"; [ $rc = 0 ] || fail "no list: $rc"; cmp -s "$O/i1.ppm" "$O/i3.ppm" && fail "the key is shown without a list"
echo "fw_menu: PASSED"
