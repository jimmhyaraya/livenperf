#!/bin/sh
# The image's service with another firmware in LIVEnPERF's place (firmware.sh and S90livenperf's own loop, a stand-in for
# each program): copied from the card, run once, and LIVEnPERF after it however it ends.
#   sh targets/linux/tests/fw_service.sh     (SH="busybox sh": the image's shell)
set -e
O="$(mktemp -d)"; trap 'rm -rf "$O"' EXIT
B="$(cd "$(dirname "$0")/../buildroot/board/opi-zero2w/rootfs-overlay" && pwd)"
mkdir -p "$O/bin" "$O/log/firmwares" "$O/data" "$O/run" "$O/sys"
for n in sleep poweroff lnp-power lnp-latency; do printf '#!/bin/sh\necho "%s" >> "%s/calls"\n' "$n" "$O" > "$O/bin/$n"; done
printf '#!/bin/sh\necho "lnp-host" >> "%s/calls"\n[ "$(grep -c "^lnp-host" "%s/calls")" -lt 3 ] || exit 76\nexit 0\n' "$O" "$O" > "$O/bin/lnp-host"
printf '#!/bin/sh\necho "fw-host $* $LNP_MASTER" >> "%s/calls"\nread c < "%s/code"\nexit $c\n' "$O" "$O" > "$O/bin/fw-host"
cat > "$O/bin/fw-menu" <<X
#!/bin/sh
echo "fw-menu \$LNP_FW_DIR" >> "$O/calls"
[ -f "\$LNP_FW_SAY" ] && cat "\$LNP_FW_SAY" >> "$O/said" && rm "\$LNP_FW_SAY"
read c < "$O/mcode"; [ "\$(grep -c "^fw-menu" "$O/calls")" -lt 2 ] || exit 0          # (the second time: back)
[ "\$c" != 0 ] || cat "$O/pick" > "\$LNP_FW_RUN" 2> /dev/null
exit \$c
X
chmod +x "$O/bin/"*
sed -e "s#^LOG=.*#LOG=$O/log#; s#^DATA=.*#DATA=$O/data/livenperf#; s#^PIDS=.*#PIDS=$O/run/pids#; s#/usr/lib/livenperf#$B/usr/lib/livenperf#; s#/tmp/lnp-host.log#$O/host.log#g; s#/sys/#$O/sys/#g" \
	"$B/etc/init.d/S90livenperf" | sed '/^case "\$1" in/,$d' > "$O/s90"
printf 'find_card() { echo 0; }\nreport() { :; }\nsleep() { "%s/bin/sleep"; }\npoweroff() { "%s/bin/poweroff"; }\nrun\n' "$O" "$O" >> "$O/s90"   # (busybox has its own)
W='\0asm\1\0\0\0'
printf "$W" > "$O/log/firmwares/good.wasm"; printf "$W" > "$O/log/firmwares/Bad Name.wasm"; echo text > "$O/log/firmwares/text.wasm"
printf "$W" > "$O/log/firmwares/._good.wasm"; { printf "$W"; head -c 16777216 /dev/zero; } > "$O/log/firmwares/big.wasm"
mkdir -p "$O/media/STICK/Firmwares" "$O/z"; printf "${W}z" > "$O/z/zipped.wasm"; echo '{}' > "$O/z/zipped.json"; echo no > "$O/z/readme.txt"
(cd "$O/z" && python3 -m zipfile -c "$O/media/STICK/Firmwares/A Synth.ZIP" zipped.json zipped.wasm && python3 -m zipfile -c "$O/media/STICK/Firmwares/none.zip" readme.txt)
one() {                                       # one WHAT CODE CONF WANT: the programs run, in order
	rm -f "$O/calls" "$O/host.log" "$O/run/fw" "$O/run/say" "$O/said"; echo "$2" > "$O/code"; printf '%s\r\n' "$3" > "$O/log/livenperf.conf"
	PATH="$O/bin:$PATH" FW_DIR="$O/data/firmwares" FW_DATA="$O/data/vibe" FW_RUN="$O/run/fw" FW_SAY="$O/run/say" FW_MEDIA="$O/media" FW_TMP="$O/run" ${SH:-sh} "$O/s90" > "$O/out" 2>&1 || :
	got="$(grep -v '^sleep' "$O/calls" | cut -d' ' -f1 | tr '\n' ' ')"
	[ "$got" = "$4 " ] || { cat "$O/calls" "$O/out" "$O/host.log"; echo "fw_service: FAIL $1: $got"; exit 1; }
}
L="lnp-host lnp-host lnp-host poweroff"
one "none asked" 0 "" "$L"
one "ends by itself" 0 "LNP_FW=good" "fw-host $L"
one "broken" 70 "LNP_FW=good" "fw-host $L"
one "killed" 137 "LNP_FW=good" "fw-host $L"
one "menu" 77 "LNP_FW=good" "fw-host $L"
one "restarts without end" 75 "LNP_FW=good" "fw-host fw-host fw-host fw-host $L"
one "the power button" 76 "LNP_FW=good" "fw-host poweroff"
one "not there" 0 "LNP_FW=other" "$L"
one "a name of tricks" 0 "LNP_FW=../good" "$L"
[ "$(ls "$O/data/firmwares")" = good.wasm ] && grep -q "name not taken: bad name" "$O/host.log" && grep -q "too big: big" "$O/host.log" &&
	grep -q "not a .wasm: text" "$O/host.log" || { echo "fw_service: FAIL what was copied"; exit 1; }
one "its options" 77 "LNP_FW=good
LNP_HOST_ARGS=--touch-swap --ctlr-opt 1" "fw-host $L"
grep -q -- "--data $O/data/vibe .*--touch-swap" "$O/calls" && grep "^fw-host" "$O/calls" | grep -q -- "--ctlr-opt 1" || { cat "$O/calls"; echo "fw_service: FAIL its options"; exit 1; }
# the list: LIVEnPERF asks for it (77) with the menu there; one of a stick, inside a .zip
printf '#!/bin/sh\necho "lnp-host $LNP_FW_MENU" >> "%s/calls"\n[ "$(grep -c "^lnp-host" "%s/calls")" = 1 ] && exit 77\nexit 76\n' "$O" "$O" > "$O/bin/lnp-host"
echo 0 > "$O/mcode"; echo zipped > "$O/pick"
one "one chosen" 77 "" "lnp-host fw-menu fw-host lnp-host poweroff"
grep -q "fw-host --fw $O/data/firmwares/zipped.wasm" "$O/calls" && grep -q "^lnp-host 1" "$O/calls" && cmp -s "$O/z/zipped.wasm" "$O/data/firmwares/zipped.wasm" &&
	grep -q "no firmware in none.zip" "$O/host.log" || { cat "$O/calls" "$O/host.log"; echo "fw_service: FAIL the one chosen"; exit 1; }
said() { [ "$(cat "$O/said" 2> /dev/null)" = "$1" ] || { cat "$O/said" "$O/host.log"; echo "fw_service: FAIL not said: $1"; exit 1; }; }
said "!1 COPIED. NOT COPIED: NO FIRMWARE IN A .ZIP"; rm "$O/media/STICK/Firmwares/none.zip"
one "one that fails" 70 "" "lnp-host fw-menu fw-host fw-menu lnp-host poweroff"; said "!ZIPPED STOPPED: IT DOES NOT RUN HERE"
one "one killed" 137 "" "lnp-host fw-menu fw-host fw-menu lnp-host poweroff"
one "restarts without end, chosen" 75 "" "lnp-host fw-menu fw-host fw-host fw-host fw-host fw-menu lnp-host poweroff"
one "HOME held in it" 77 "" "lnp-host fw-menu fw-host lnp-host poweroff"; said ""
grep -q "$O/data/livenperf/store/livenperf/master.cfg" "$O/calls" || { echo "fw_service: FAIL no MASTER told"; exit 1; }
: > "$O/pick"; one "back" 0 "" "lnp-host fw-menu lnp-host poweroff"
echo 75 > "$O/mcode"; one "the sticks again" 0 "" "lnp-host fw-menu fw-menu lnp-host poweroff"; said "NOTHING NEW ON THE STICK"
rm -r "$O/media/STICK/Firmwares"; one "no folder" 0 "" "lnp-host fw-menu fw-menu lnp-host poweroff"; said '!NO FOLDER "FIRMWARES" ON THE STICK'
rmdir "$O/media/STICK"; one "no stick" 0 "" "lnp-host fw-menu fw-menu lnp-host poweroff"; said "!NO USB STICK"
echo 139 > "$O/mcode"; one "the list broken" 0 "" "lnp-host fw-menu lnp-host poweroff"
echo 76 > "$O/mcode"; one "the button in the list" 0 "" "lnp-host fw-menu poweroff"
rm "$O/bin/fw-menu"; one "no list" 0 "" "lnp-host lnp-host poweroff"; grep -q "^lnp-host 1" "$O/calls" && { echo "fw_service: FAIL a key for no list"; exit 1; }
echo "fw_service: PASSED"
