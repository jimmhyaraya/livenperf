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
mv "$O/log/firmwares" "$O/card"; mkdir -p "$O/log/firmwares"; cp "$O/card/good.wasm" "$O/log/firmwares/"
one "the card, no list" 0 "" "$L"; [ ! -e "$O/data/firmwares/good.wasm" ] || { echo "fw_service: FAIL the card read at the start"; exit 1; }
cp "$O/card/"* "$O/card/._good.wasm" "$O/log/firmwares/"
one "none asked" 0 "" "$L"
one "ends by itself" 0 "LNP_FW=good" "fw-host $L"; cp "$O/host.log" "$O/first.log"
one "broken" 70 "LNP_FW=good" "fw-host $L"
one "killed" 137 "LNP_FW=good" "fw-host $L"
one "menu" 77 "LNP_FW=good" "fw-host $L"
one "restarts without end" 75 "LNP_FW=good" "fw-host fw-host fw-host fw-host $L"
one "the power button" 76 "LNP_FW=good" "fw-host poweroff"
one "not there" 0 "LNP_FW=other" "$L"
one "a name of tricks" 0 "LNP_FW=../good" "$L"
[ "$(ls "$O/data/firmwares")" = good.wasm ] && grep -q "name not taken: bad name" "$O/first.log" && grep -q "big.wasm NOT copied: OVER 16 MB" "$O/first.log" &&
	grep -q "not a .wasm: text" "$O/first.log" && ! grep -q "not taken\|NOT copied\|not a .wasm" "$O/host.log" &&   # (said once)
	[ -f "$O/log/firmwares/not-copied/text.wasm" ] && [ ! -e "$O/log/firmwares/not-copied/2-text.wasm" ] && [ -f "$O/log/firmwares/not-copied/big.wasm" ] || { echo "fw_service: FAIL what was copied"; exit 1; }
echo other > "$O/log/firmwares/text.wasm"; one "a second of its name" 0 "LNP_FW=good" "fw-host $L"
[ "$(cat "$O/log/firmwares/not-copied/2-text.wasm")" = other ] && ! cmp -s "$O/log/firmwares/not-copied/text.wasm" "$O/log/firmwares/not-copied/2-text.wasm" || { echo "fw_service: FAIL one over another in not-copied"; exit 1; }
one "its options" 77 "LNP_FW=good
LNP_HOST_ARGS=--touch-swap --ctlr-opt 1" "fw-host $L"
grep -q -- "--data $O/data/vibe .*--touch-swap" "$O/calls" && grep "^fw-host" "$O/calls" | grep -q -- "--ctlr-opt 1" || { cat "$O/calls"; echo "fw_service: FAIL its options"; exit 1; }
# the list: LIVEnPERF asks for it (77) with the menu there; one of a stick, inside a .zip
printf '#!/bin/sh\necho "lnp-host $LNP_FW_MENU" >> "%s/calls"\n[ "$(grep -c "^lnp-host" "%s/calls")" = 1 ] && exit 77\nexit 76\n' "$O" "$O" > "$O/bin/lnp-host"
echo 0 > "$O/mcode"; echo zipped > "$O/pick"; rm -f "$O/log/firmwares/"*.wasm "$O/log/firmwares/._good.wasm"
one "one chosen" 77 "" "lnp-host fw-menu fw-host lnp-host poweroff"
grep -q "fw-host --fw $O/data/firmwares/zipped.wasm" "$O/calls" && grep -q "^lnp-host 1" "$O/calls" && cmp -s "$O/z/zipped.wasm" "$O/data/firmwares/zipped.wasm" &&
	grep -q "none.zip NOT copied: NO FIRMWARE" "$O/host.log" || { cat "$O/calls" "$O/host.log"; echo "fw_service: FAIL the one chosen"; exit 1; }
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
[ -f "$O/log/firmwares/copied/good.wasm" ] && [ ! -e "$O/log/firmwares/good.wasm" ] || { echo "fw_service: FAIL the card's own copied each time"; exit 1; }

# copies: in halves, damaged, too many (firmware.sh by itself)
cat > "$O/t.sh" <<X
set -e
FW_DIR="$O/k"; FW_DATA="$O/v"; FW_RUN="$O/r"; FW_SAY="$O/y"; FW_MEDIA="$O/m"; FW_TMP="$O"; . "$B/usr/lib/livenperf/firmware.sh"
no() { echo "fw_service: FAIL \$*"; exit 1; }
mkdir -p "$O/m/S/firmwares" "$O/k" "$O/v/fw-cache"; cd "$O/m/S/firmwares"
printf '\0asm\1\0\0\0old' > "$O/k/a.wasm"; cp "$O/k/a.wasm" "$O/old"
{ printf '\0asm\1\0\0\0'; head -c 3000000 /dev/zero; } > a.wasm
head() { command head "\$@" | command head -c 500000; }     # (the stick pulled out)
fw_sticks 1; unset -f head; cmp "$O/k/a.wasm" "$O/old" || no "half a file kept"; [ "\$(cat "$O/y")" = "!NOT COPIED: NOT READ WHOLE" ] || no "half: \$(cat "$O/y")"
rm "$O/y"; fw_sticks 1; cmp a.wasm "$O/k/a.wasm" && [ "\$(cat "$O/y")" = "1 COPIED" ] || no "not copied"; rm "$O/y" a.wasm
cp "$O/zip" b.zip; fw_sticks 1; [ ! -e "$O/k/b.wasm" ] || no "a damaged .zip"; rm b.zip "$O/y"
cp "$O/sub.zip" c.zip; fw_sticks 1; [ -e "$O/k/inside.wasm" ] || no "a folder in a .zip: \$(cat "$O/y")"; rm c.zip "$O/y"
{ printf '\0asm\1\0\0\0'; head -c 16000000 /dev/zero; } > d1.wasm; for i in 2 3 4 5; do cp d1.wasm d\$i.wasm; done
fw_sticks 1; [ ! -e "$O/k/d5.wasm" ] && [ -e "$O/k/d4.wasm" ] && [ "\$(cat "$O/y")" = "!4 COPIED. NOT COPIED: 64 MB IS THE MOST" ] || no "all of them: \$(cat "$O/y")"
for i in 1 2 3 4 5 6; do head -c 15000000 /dev/zero > "$O/v/fw-cache/\$i"; touch -d "2026-01-0\$i 00:00" "$O/v/fw-cache/\$i"; done
fw_tidy; [ "\$(ls "$O/v/fw-cache" | tr -d '\n')" = 3456 ] || no "the cache: \$(ls "$O/v/fw-cache")"
X
python3 - "$O" <<'P'
import sys, zipfile, os
o = sys.argv[1]; w = b'\0asm\1\0\0\0' + os.urandom(20000)
for n, f in (('zip', 'b.wasm'), ('sub.zip', 'My Synth 1.0/Inside.wasm')):
    with zipfile.ZipFile(o + '/' + n, 'w', zipfile.ZIP_DEFLATED) as z: z.writestr(f, w)
b = bytearray(open(o + '/zip', 'rb').read()); b[9000] ^= 255; open(o + '/zip', 'wb').write(b)
P
${SH:-sh} "$O/t.sh" > "$O/t.out" 2>&1 || { cat "$O/t.out"; echo "fw_service: FAIL the copies"; exit 1; }

# stop: whichever of the three runs is waited for till it has saved
sed -n '/^stop)/,/^	;;/p' "$B/etc/init.d/S90livenperf" | sed '1d; $d' | sed "s#killall#$O/bin/killall#g" > "$O/stop"
cat > "$O/bin/killall" <<X
#!/bin/sh
[ "\$1" = -0 ] || exit 0
shift; [ "\$*" = "\$LIVE" ] || exit 1             # (more names than one: some are not found)
read n < "$O/n"; [ "\$n" -gt 0 ] || exit 1; echo \$((n - 1)) > "$O/n"
X
chmod +x "$O/bin/killall"
for LIVE in lnp-host fw-host fw-menu; do
	export LIVE; echo 3 > "$O/n"; { echo "PIDS=$O/nopids; sleep() { echo s >> $O/slept; }"; cat "$O/stop"; } > "$O/stop.sh"; : > "$O/slept"
	${SH:-sh} "$O/stop.sh"; [ "$(wc -l < "$O/slept")" = 4 ] || { echo "fw_service: FAIL stop does not wait for $LIVE"; exit 1; }
done
echo "fw_service: PASSED"
