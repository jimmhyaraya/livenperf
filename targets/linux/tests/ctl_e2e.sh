#!/bin/sh
# The SMK-37 controller (lnp_ctl.c's SysEx and channel 16) against lnp-host, no hardware: what the receiver
# (lnp_ctlh.c) sends back, read from --midi-log. Checks: channel 16 does nothing until a HELLO; HELLO answered once,
# then BUTTONS, STATE, TEXT, PADS; HOME held 3 s on channel 16 reaches SHOW (picture and TEXT 2); the editor's INFO
# answered while the controller's frames go out (one SysEx at a time in the SDK: livenperf.c v_sx_q); nothing more
# for the controller 5 s after its last HELLO; the editor's WATCH (replies, PING, CHANGED pushes) the same with the
# controller hosted as without it.
#   sh targets/linux/tests/ctl_e2e.sh [build/linux/lnp-host] [runner, e.g. qemu-aarch64]
set -e
BIN="${1:-build/linux/lnp-host}"; RUN="$2"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
sed "s#@OUT@#$OUT#g" "$(dirname "$0")/ctl_e2e.script" > "$OUT/s.txt"
$RUN "$BIN" --data "$OUT/data" --audio none --fast --seconds 20 --script "$OUT/s.txt" --no-rt --midi-log "$OUT/m.txt" \
    > "$OUT/log" 2>&1 || { cat "$OUT/log"; echo "ctl_e2e: FAIL lnp-host"; exit 1; }
cmp -s "$OUT/a.ppm" "$OUT/nohello.ppm" || { echo "ctl_e2e: FAIL channel 16 acted without a HELLO"; exit 1; }
cmp -s "$OUT/nohello.ppm" "$OUT/show.ppm" && { echo "ctl_e2e: FAIL HOME held on channel 16 did not reach SHOW"; exit 1; }
python3 - "$OUT/m.txt" <<'PY'
import sys
hello = ctl = ed = 0; cmds = set(); text2 = []; last = 0
for line in open(sys.argv[1]):
    t, *h = line.split(); t = float(t); b = bytes(int(x, 16) for x in h)
    if b[:4] == b'\xf0\x7d\x4c\x50':
        cmds.add(b[4]); last = t
        hello += b[4] == 7
        ctl += t < 7000
        if b[4] == 5 and b[5] == 2:
            text2.append(b[6:-1].decode('latin1'))
    elif b[:5] == b'\xf0\x7d\x46\x4c\x01' and t >= 7100:
        ed += 1
fail = []
if ctl: fail.append('controller frames before any HELLO')
if hello != 1: fail.append('HELLO answered %d times (once wanted)' % hello)
if not {2, 4, 5, 6} <= cmds: fail.append('missing frames: %s' % sorted({2, 4, 5, 6} - cmds))
if not text2 or text2[0] != 'STAGE' or text2[-1] != 'SHOW STAGE': fail.append('TEXT 2 %s' % text2)
if ed != 1: fail.append('editor INFO answered %d times while hosted (once wanted)' % ed)
if last >= 16000: fail.append('controller frames at %.0f ms, after the 5 s without HELLO' % last)
for f in fail: print('ctl_e2e: FAIL ' + f)
sys.exit(1 if fail else 0)
PY
# the editor's WATCH while hosted: every reply and push as without the controller (the SDK's one-SysEx slot)
for h in on off; do
    [ $h = on ] && w="sysex f0 7d 4c 50 07 01 01 f7" || w="# no HELLO"
    sed "s|@HELLO@|$w|" "$(dirname "$0")/ctl_watch.script" > "$OUT/w.txt"
    $RUN "$BIN" --data "$OUT/w$h" --audio none --fast --seconds 6 --script "$OUT/w.txt" --no-rt --midi-log "$OUT/w$h.txt" \
        > "$OUT/log" 2>&1 || { cat "$OUT/log"; echo "ctl_e2e: FAIL lnp-host (WATCH)"; exit 1; }
    grep " f0 7d 46 4c " "$OUT/w$h.txt" | cut -d' ' -f2- > "$OUT/e$h.txt"
done
[ "$(grep -c ' 4c 17 ' "$OUT/eoff.txt")" -ge 2 ] || { echo "ctl_e2e: FAIL WATCH pushed nothing (no controller)"; exit 1; }
cmp -s "$OUT/eon.txt" "$OUT/eoff.txt" || { echo "ctl_e2e: FAIL the editor's frames differ with the controller hosted:";
    diff "$OUT/eoff.txt" "$OUT/eon.txt"; exit 1; }
echo "ctl_e2e: PASSED"
