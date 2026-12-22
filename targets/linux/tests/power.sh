#!/bin/sh
# The power test (lnp-host --load and the image's lnp-power) with a made-up board: a cut, a USB drop, heat, a run that ends
# without the power button and one that ends with it, each said once; and --load sounds without a hole and lights it all.
#   sh targets/linux/tests/power.sh [build/linux/lnp-host]     (SH="busybox sh": the image's shell)
set -e
BIN="${1:-build/linux/lnp-host}"; O="$(mktemp -d)"; P=""
trap 'kill $P 2>/dev/null || :; rm -rf "$O"' EXIT
S="$(dirname "$0")/../buildroot/board/opi-zero2w/rootfs-overlay/usr/bin/lnp-power"
"$BIN" --data "$O/d" --audio none --fast --no-rt --seconds 20 --load --ctlr launchkey-mk4 --ctlr-log "$O/dev" --wav "$O/w.wav" > "$O/log" 2>&1
python3 - "$O/w.wav" "$O/dev" <<'P'
import struct, sys
b = open(sys.argv[1], 'rb').read()[44:]
s = struct.unpack('<%dh' % (len(b) // 2), b)
q = [max(map(abs, s[i:i + 9600])) for i in range(9600 * 20, len(s) - 9600, 9600)]      # 0.1 s each, from the 2nd second
assert q and min(q) > 200, 'load: FAIL a hole in the sound: %d' % min(q)
d = open(sys.argv[2]).read().lower().replace(' ', '')
assert d.count('992403') > 10 and d.count('b07603') > 5, 'load: FAIL the lights are not full'
P
mkdir -p "$O/sys/class/thermal/thermal_zone0" "$O/sys/devices/system/cpu/cpu0/cpufreq"
echo 61000 > "$O/sys/class/thermal/thermal_zone0/temp"
echo 1512000 | tee "$O/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq" > "$O/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq"
export LNP_POWER_DATA="$O/p" LNP_POWER_OUT="$O/power.txt" LNP_POWER_HOST="$O/host" LNP_POWER_SYS="$O/sys" LNP_POWER_UP="$O/up" \
	LNP_POWER_KMSG="cat $O/k" LNP_POWER_STEP=0.2 LNP_POWER_NOBURN=1
echo "[    2.000100] usb 1-1: USB disconnect, device number 1" > "$O/k"
echo "12.00 1" > "$O/up"; echo "lnp-host: blocks 1, xruns 2, x" > "$O/host"
${SH:-sh} "$S" run & P=$!
sleep 1
[ -s "$O/power.txt" ] || { echo "power: FAIL nothing written"; exit 1; }
echo "125.00 1" > "$O/up"; sleep 0.6                      # (a pass has the new time before anything happens in it)
echo "lnp-host: blocks 9, xruns 5, x" >> "$O/host"
echo "[  124.000001] usb 1-1.2: USB disconnect, device number 4" >> "$O/k"
echo 1200000 > "$O/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq"
sleep 1; kill -9 $P; P=""
grep -q "RUN 1  running .*lasted 02:05  audio cuts 5  USB drops 1  slowed 1  hottest 61 C" "$O/power.txt" || { cat "$O/power.txt"; echo "power: FAIL what it counts"; exit 1; }
echo "20.00 1" > "$O/up"; : > "$O/k"; : > "$O/host"; echo 1512000 > "$O/sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq"
${SH:-sh} "$S" run & P=$!
sleep 1
grep -q "RUN 2  running .*audio cuts 0" "$O/power.txt" || { echo "power: FAIL a run without a fault is not shown"; exit 1; }
kill $P; wait $P 2>/dev/null || true; P=""
${SH:-sh} "$S" end
cat "$O/power.txt"
grep -q "RUN 1  LOST POWER .*lasted 02:05" "$O/power.txt" && grep -q "02:05  USB drop: usb 1-1.2: USB disconnect" "$O/power.txt" && \
	grep -q "RUN 2  SWITCHED OFF  lasted 00:20  audio cuts 0  USB drops 0  slowed 0" "$O/power.txt" || { echo "power: FAIL how a run ended"; exit 1; }
[ "$(grep -c '^RUN' "$O/power.txt")" = 2 ] || { echo "power: FAIL runs counted"; exit 1; }
echo "power: PASSED"
