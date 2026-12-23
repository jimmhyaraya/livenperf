#!/bin/sh
# A Launchkey MK4 as the controller (lnp_ctlr.h, ctlr/launchkey_mk4.h) with the real firmware and no hardware: a script
# plays its two ports, launchkey_sim.py takes what lnp-host sends it back and says what the unit would show.
#   sh targets/linux/tests/ctlr_launchkey.sh [build/linux/lnp-host] [runner, e.g. qemu-aarch64]
set -e
BIN="${1:-build/linux/lnp-host}"; RUN="$2"; D="$(dirname "$0")"
OUT="$(mktemp -d)"; trap 'rm -rf "$OUT"' EXIT
for m in launchkey-mk4 launchkey-mini-mk4 launchkey-mk4:2; do
    opt="${m#*:}"; [ "$opt" = "$m" ] && opt=0; m="${m%:*}"        # (2: the lights by the palette)
    python3 - "$D/ctlr_launchkey.script" "$OUT" $m > "$OUT/s.txt" <<'PY'
import sys
mini = 'mini' in sys.argv[3]
# the pads' mode: a button on the 37, two together on the Mini
K = {'PADS': [0x6A, 0x6B] if mini else [0x6B]}
N = dict(HOME=0x33, SAVE=0x34, EDIT=0x6A, SEQ=0x76) if mini else dict(HOME=0x4A, SAVE=0x4D, EDIT=0x68, SEQ=0x76)
for l in open(sys.argv[1]):
    if l[0] == '@':
        t, k = l[1:].split()
        for i, cc in enumerate(K[k]):
            print(int(t) + 30 * i, 'dev 1 b0 %02x 7f' % cc)
        for i, cc in enumerate(K[k]):
            print(int(t) + 200 + 30 * i, 'dev 1 b0 %02x 00' % cc)
    else:
        l = l.replace('@OUT@', sys.argv[2])
        print(' '.join('%02x' % N[w] if w in N and l[0] != '#' else w for w in l.split()))
PY
    rm -rf "$OUT/data"
    $RUN "$BIN" --data "$OUT/data" --audio none --fast --seconds 30 --script "$OUT/s.txt" --no-rt --ctlr $m --ctlr-opt $opt --ctlr-light $((opt * 20)) \
        --ctlr-log "$OUT/dev.txt" --midi-log "$OUT/m.txt" > "$OUT/log" 2>&1 || { cat "$OUT/log"; echo "ctlr_launchkey: FAIL lnp-host"; exit 1; }
    PYTHONPATH="$D" python3 - "$OUT" $m <<'PY'
import sys
from launchkey_sim import play, BUTTONS, MINI
out, mini = sys.argv[1], 'mini' in sys.argv[2]
fail = []
def ok(c, what):
    if not c: fail.append(what)
at = lambda ms: play(out + '/dev.txt', mini, ms)
d = at(2900)
ok(d.daw and d.feature.get(0x1D) == 1 and d.feature.get(0x45) == 127 and d.feature.get(0x49) == 0, 'the modes at the start')
ok(d.feature.get(0x6F) in (None, 50), 'the lights at most as bright as asked')
ok(d.screen() and d.screen()[1] and d.screen()[0] != 'LIVEnPERF', 'STAGE on the screen: %s' % d.screen())
stage = d.screen()
ok(sum(1 for p in d.pads if p) >= 6, 'the pads lit on STAGE: %s' % d.pads)
HOME, SAVE = (0x33, 0x34) if mini else (0x4A, 0x4D)
ok(d.leds.get(HOME) and d.leds.get(SAVE), 'HOME and SAVE lit: %s' % d.leds)
ok(mini or not (d.leds.get(0x33) or d.leds.get(0x34)), 'STAGE has no pages, their arrows are dark: %s' % d.leds)
seen = set()
play(out + '/dev.txt', mini, 4800, lambda ms, d: ms > 3200 and seen.add(d.leds.get(0x73)))
ok(len(seen) >= 2, 'PLAY blinks while playing: %s' % seen)
# the names are read by their lights: never dark, but SAVE in SHOW and the pages' arrows of the 37 on STAGE
dark = set()
play(out + '/dev.txt', mini, 24000, lambda ms, d: ms > 2900 and dark.update(k for k in (MINI if mini else BUTTONS) if (mini or k not in (0x33, 0x34)) and not d.leds.get(k)))
ok(not dark, 'dark buttons: %s' % ['%02x' % k for k in dark])
s = at(6500).screen()
ok(s[0] == 'FILTER' and any(c.isdigit() for c in s[1]), 'knob 5: FILTER and its value: %s' % s)
s = at(9900).screen()
ok(s[1].startswith('PADS: '), "the pads' mode said: %s" % s)
s = at(12980).screen()
ok(s[0] == 'FILTER', 'knob 5 is FILTER whatever was pressed: %s' % s)
pc = lambda s: int(s[1][:-1]) if s[1].endswith('%') else -1
s = at(13400).screen()
ok(s[0] == 'PRESET VOL' and 0 < pc(s) < 100 and '=' in s[2], "K3 on STAGE: the preset's volume and a bar: %s" % s)
dr = at(13900).screen()
ok(dr[0] == 'DRUMS VOL' and pc(dr) > 0, "K4 on STAGE: the drums' volume: %s" % dr)
s = at(15650).screen()
ok('VOL' not in s[0] and s != at(15150).screen(), 'K2 in a list moves its row: %s' % s)
s = at(16000).screen()
ok(s[0] == 'DRUMS VOL', "K4 in a list: the drums' volume there too: %s" % s)
s = at(16850).screen()
ok(s[0] == 'DRUMS VOL' and 3 <= pc(s) - pc(dr) <= 9, "back on STAGE, the drums' volume goes on from there: %s, %s" % (dr, s))
s = at(19150).screen()
ok(mini or s[0] == 'BPM', "GROOVE: knob 7 is the tempo: %s" % s)
d = at(18100)
ok(mini or (d.leds.get(0x33) and d.leds.get(0x34)), 'a page: the arrows of the pages lit: %s' % d.leds)
ok(d.screen()[0] != stage[0], 'a page after EDIT: %s' % d.screen())
s = at(26900).screen()
ok(s[0].startswith('SHOW '), 'SHOW after HOME held and SAVE: %s' % s)
l = at(26900).leds
DARK = {0x34} if mini else {0x4D, 0x33, 0x34, 0x68}
ok({k for k in (MINI if mini else BUTTONS) if not l.get(k)} == DARK, 'SHOW: what does nothing dark, the others lit: %s' % l)
d = at(29000)
ok(d.feature.get(0x1E) == 2 and d.feature.get(0x45) == 127, "the knobs' mode put back")
d = play(out + '/dev.txt', mini)
ok(not d.daw, 'let go at the end')
for e in d.errors[:5]: fail.append('the unit would not take ' + e)
ok(d.n < 4000, '%d messages in 30 s' % d.n)
for f in fail: print('ctlr_launchkey: FAIL %s: %s' % (sys.argv[2], f))
print('ctlr_launchkey: %s, %d messages to the unit in 30 s' % (sys.argv[2], d.n))
sys.exit(1 if fail else 0)
PY
done
echo "ctlr_launchkey: PASSED"
