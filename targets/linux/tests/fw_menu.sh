#!/bin/sh
# The other firmwares' list (fw-menu) and LIVEnPERF's way to it (GLO > INFO, F6): only where the host has the list, and
# only stopped; LIVEnPERF saves and ends with 77.
#   sh targets/linux/tests/fw_menu.sh [build/linux]
set -e
B="${1:-build/linux}"; O="${KEEP:-$(mktemp -d)}"; [ -n "$KEEP" ] || trap 'rm -rf "$O"' EXIT
fail() { echo "fw_menu: FAIL $*"; tail -5 "$O/log"; exit 1; }
export LNP_FW_DIR="$O/fw" LNP_FW_RUN="$O/run" LNP_FW_SAY="$O/say"; mkdir -p "$O/fw"
for i in obervave beta alpha c1 c2 c3 c4 c5 c6; do head -c 4000 /dev/zero > "$O/fw/$i.wasm"; done; : > "$O/fw/No.wasm"; mkdir -p "$O/fw/dir.wasm"
menu() { rm -f "$O/run"; printf '%s\n' "$@" > "$O/s"; rc=0; "$B/fw-menu" --fw menu.wasm --data "$O/d" --audio none --fast --no-rt --seconds 3 --ctlr launchkey-mk4 --ctlr-log "$O/dev" --script "$O/s" > "$O/log" 2>&1 || rc=$?; }
menu "500 shot $O/m.ppm" "600 enc DATA 1" "700 btn DATA_PUSH 1"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "DATA: $rc"
menu "500 touch 200 90" ; [ "$rc $(cat "$O/run")" = "0 alpha" ] || fail "a tap on the one chosen: $rc"
menu "500 touch 200 120" "600 touch 440 300"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "a tap, RUN: $rc"
menu "500 enc DATA 50" "600 shot $O/e.ppm" "700 btn F6 1"; [ "$rc $(cat "$O/run")" = "0 obervave" ] || fail "the last: $rc"
for k in "btn RETURN 1" "btn F1 1" "touch 40 300" "dev 1 b0 4d 7f"; do menu "500 $k"; [ $rc = 0 ] && [ ! -e "$O/run" ] && ! grep -q "^lnp-host: 3.0 s" "$O/log" || fail "$k: $rc"; done
menu "500 btn PLAY 1"; [ $rc = 0 ] && [ ! -e "$O/run" ] && grep -q "^lnp-host: 3.0 s" "$O/log" || fail "PLAY runs it: $rc"
echo "!ALPHA STOPPED: IT DOES NOT RUN HERE" > "$O/say"; menu "500 shot $O/s1.ppm"; cmp -s "$O/s1.ppm" "$O/m.ppm" && fail "nothing said"; [ ! -e "$O/say" ] || fail "said twice"
menu "500 btn F3 1" "560 btn F3 0" "600 enc DATA 1" "700 btn F3 1" "900 shot $O/del.ppm"; [ -e "$O/fw/alpha.wasm" ] && [ -e "$O/fw/beta.wasm" ] || fail "erased without a second press"
menu "500 enc DATA 2" "600 btn F3 1" "660 btn F3 0" "700 touch 200 300" "900 shot $O/del2.ppm" "1000 btn F6 1"; [ ! -e "$O/fw/c1.wasm" ] && [ "$(ls "$O/fw" | wc -l)" = 10 ] && [ "$(cat "$O/run")" = c2 ] || fail "not erased, or another one"
menu "500 btn F5 1"; [ $rc = 75 ] || fail "READ USB: $rc"
menu "500 dev 1 bf 56 41" "700 dev 1 b0 4a 7f"; [ "$rc $(cat "$O/run")" = "0 beta" ] || fail "a Launchkey: $rc"    # (its second knob, its SAVE)
grep -q "41 4c 50 48 41" "$O/dev" || fail "the name is not on its screen"
i=100; while [ $i -lt 200 ]; do echo > "$O/fw/m$i.wasm"; i=$((i + 1)); done   # (more than 63: none left out)
menu "500 enc DATA 200" "700 btn F6 1"; [ "$rc $(cat "$O/run")" = "0 obervave" ] || fail "the last of many: $rc"
rm -rf "$O/fw"; menu "500 shot $O/n.ppm" "600 btn F6 1"; [ $rc = 0 ] && [ ! -e "$O/run" ] || fail "none: $rc"

lnp() { printf '%s\n' "2500 btn RETURN 1" "2560 btn RETURN 0" "$@" "4000 btn F1 1" "4060 btn F1 0" "4300 btn LEFT 1" "4360 btn LEFT 0" \
  "4500 btn F4 1" "4560 btn F4 0" "4700 enc E1 30" "4800 enc E1 -1" "4900 btn DATA_PUSH 1" "4960 btn DATA_PUSH 0" | sort -n > "$O/s"
  rc=0; "$B/lnp-host" --data "$O/l" --audio none --fast --no-rt --seconds ${SEC:-8} --script "$O/s" > "$O/log" 2>&1 || rc=$?; }
LNP_FW_MENU=1; export LNP_FW_MENU
lnp "5500 shot $O/i1.ppm" "5600 btn F6 1"; [ $rc = 77 ] || fail "LIVEnPERF's key: $rc"
lnp "5200 btn PLAY 1" "5260 btn PLAY 0" "5500 shot $O/i2.ppm" "5600 btn F6 1"; [ $rc = 0 ] || fail "while it plays: $rc"
# a sound edited (ENV, its first knob): NOT SAVED, the second press goes
ed() { lnp "2700 btn K2 1" "2760 btn K2 0" "3000 enc E1 9" "3300 btn RETURN 1" "3360 btn RETURN 0" "$@"; }
ed "5600 btn F6 1" "5660 btn F6 0" "5800 shot $O/i4.ppm"; [ $rc = 0 ] || fail "it left with an edit, unasked: $rc"
ed "5600 btn F6 1" "5660 btn F6 0" "6300 btn F6 1"; [ $rc = 77 ] || fail "NOT SAVED, again: $rc"
SEC=11 ed "5300 btn F6 1" "5360 btn F6 0" "9900 btn F6 1" "9960 btn F6 0"; [ $rc = 0 ] || fail "NOT SAVED answered late: $rc"
# a kit of the user's (2.5): K1 made and saved; then edited and left by GLO: the same question; not edited, none
kit() { t=2500; : > "$O/s"; for i in "$@"; do k=${i%%:*}; h=60; case $i in E[1-4]:*) echo "$t enc $k ${i#*:}" >> "$O/s"; t=$((t + 200)); continue;; *:*) h=${i#*:};; esac
  printf '%s\n' "$t btn $k 1" "$((t + h)) btn $k 0" >> "$O/s"; t=$((t + h + 250)); done
  rc=0; "$B/lnp-host" --data "$O/k" --audio none --fast --no-rt --seconds 14 --script "$O/s" > "$O/log" 2>&1 || rc=$?; }
GO="F1 LEFT F4 E1:30 E1:-1 DATA_PUSH F6"
kit RETURN K6 K6 K6 ENTER ENTER DATA_PUSH:1200 RETURN RETURN; [ $rc = 0 ] || fail "K1 made: $rc"
kit RETURN K6 K6 K6 ENTER $GO; [ $rc = 77 ] || fail "K1 as saved: $rc"
kit RETURN K6 K6 K6 ENTER E3:2 $GO; [ $rc = 0 ] || fail "it left with a kit edited, unasked: $rc"
kit RETURN K6 K6 K6 ENTER E3:2 $GO F6; [ $rc = 77 ] || fail "a kit edited, again: $rc"
unset LNP_FW_MENU
lnp "5500 shot $O/i3.ppm" "5600 btn F6 1"; [ $rc = 0 ] || fail "no list: $rc"; cmp -s "$O/i1.ppm" "$O/i3.ppm" && fail "the key is shown without a list"
echo "fw_menu: PASSED"
