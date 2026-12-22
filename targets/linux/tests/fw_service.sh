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
printf '#!/bin/sh\necho "fw-host $*" >> "%s/calls"\nread c < "%s/code"\nexit $c\n' "$O" "$O" > "$O/bin/fw-host"
chmod +x "$O/bin/"*
sed -e "s#^LOG=.*#LOG=$O/log#; s#^DATA=.*#DATA=$O/data/livenperf#; s#^PIDS=.*#PIDS=$O/run/pids#; s#/usr/lib/livenperf#$B/usr/lib/livenperf#; s#/tmp/lnp-host.log#$O/host.log#g; s#/sys/#$O/sys/#g" \
	"$B/etc/init.d/S90livenperf" | sed '/^case "\$1" in/,$d' > "$O/s90"
printf 'find_card() { echo 0; }\nreport() { :; }\nrun\n' >> "$O/s90"
echo one > "$O/log/firmwares/good.wasm"; echo two > "$O/log/firmwares/Bad Name.wasm"
one() {                                       # one WHAT CODE CONF WANT: the programs run, in order
	rm -f "$O/calls" "$O/host.log" "$O/run/fw"; echo "$2" > "$O/code"; printf '%s\r\n' "$3" > "$O/log/livenperf.conf"
	PATH="$O/bin:$PATH" FW_DIR="$O/data/firmwares" FW_DATA="$O/data/vibe" FW_RUN="$O/run/fw" ${SH:-sh} "$O/s90" > "$O/out" 2>&1 || :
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
[ "$(ls "$O/data/firmwares")" = good.wasm ] && grep -q "name not taken: Bad Name" "$O/host.log" || { echo "fw_service: FAIL what was copied"; exit 1; }
one "touch turned" 77 "LNP_FW=good
LNP_HOST_ARGS=--touch-swap --ctlr-opt 1" "fw-host $L"
grep -q -- "--data $O/data/vibe .*--touch-swap" "$O/calls" && ! grep "^fw-host" "$O/calls" | grep -q -- "--ctlr-opt" || { cat "$O/calls"; echo "fw_service: FAIL its options"; exit 1; }
echo "fw_service: PASSED"
