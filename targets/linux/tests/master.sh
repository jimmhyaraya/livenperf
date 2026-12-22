#!/bin/sh
# MASTER from a controller's endless knob (contract CC 89): it is heard, and the next start finds it where it was left; under
# 10 % it is not kept (a silent start with nothing to see why), and under 25 % it is 25 %.
#   sh targets/linux/tests/master.sh [build/linux/lnp-host] [runner]
set -e
BIN="${1:-build/linux/lnp-host}"; RUN="$2"; OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
play() {                                              # play NAME TURN(hex, 40 still) TIMES: a note, the knob, the same note
    {
        echo "3000 dev 0 90 3c 64"; echo "5000 dev 0 80 3c 00"
        i=0; while [ $i -lt "$3" ]; do echo "$((7000 + i * 20)) dev 1 bf 55 $2"; i=$((i + 1)); done
        echo "8500 dev 0 90 3c 64"; echo "10500 dev 0 80 3c 00"
    } > "$OUT/s.txt"
    $RUN "$BIN" --data "$OUT/data" --audio none --fast --seconds 13 --script "$OUT/s.txt" --no-rt --ctlr launchkey-mk4 \
        --wav "$OUT/$1.wav" > "$OUT/log" 2>&1 || { cat "$OUT/log"; echo "master: FAIL lnp-host"; exit 1; }
}
play first 3c 5                                       # 20 steps down
play again 40 0                                       # as it was left
play zero 38 20                                       # to 0
play after 40 0                                       # the last that sounded
play low 3f 22                                        # to 17 % or so, a step at a time
play quarter 40 0
{ echo "150 dev 0 90 3c 64"; echo "650 dev 0 80 3c 00"; echo "3000 dev 0 90 3c 64"; echo "3500 dev 0 80 3c 00"; } > "$OUT/s.txt"   # from the first note
$RUN "$BIN" --data "$OUT/data" --audio none --fast --seconds 5 --script "$OUT/s.txt" --no-rt --ctlr launchkey-mk4 --wav "$OUT/early.wav" > "$OUT/log" 2>&1
python3 - "$OUT" <<'PY'
import array, sys, wave
def lev(n, s, t=1):
    w = wave.open(sys.argv[1] + '/' + n + '.wav'); a = array.array('h', w.readframes(w.getnframes())); r = 2 * w.getframerate()
    b = a[int(s * r):int((s + t) * r)]
    return (sum(x * x for x in b) / len(b)) ** .5
v = {(n, s): lev(n, s) for n in ('first', 'again', 'zero', 'after', 'low', 'quarter') for s in (3.5, 9.0)}
print('master: ' + ', '.join('%s %.0f' % (k[0], x) for k, x in v.items()))
a, b = v['first', 3.5], v['first', 9.0]
ok = a > 500 and .2 * a < b < .8 * a and abs(v['again', 3.5] - b) < .15 * b and v['zero', 9.0] < 3 and abs(v['after', 3.5] - b) < .15 * b
ok = ok and 3 < v['low', 9.0] < .7 * v['quarter', 3.5] and v['quarter', 3.5] < .6 * b
e = lev('early', .2, .4), lev('early', 3.05, .4); print('master: early %.0f, later %.0f' % e); ok = ok and e[1] > 30 and abs(e[0] - e[1]) < .3 * e[1]
print('master: ' + ('PASSED' if ok else 'FAIL')); sys.exit(not ok)
PY
