#!/usr/bin/env python3
"""A Launchkey's left knobs have one use each on every screen (livenperf.c v_left; Jim, 2026-12-21): the third moves the
preset's volume and the fourth the drums', nothing else; the second chooses only on STAGE, in SHOW and on the lists.
On each screen: the knob up, what is said, the knob back, and the picture is the one before, pixel for pixel.
  python3 targets/linux/tests/ctlr_knobs.py [build/linux/lnp-host]"""
import os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from launchkey_sim import play

BIN = sys.argv[1] if len(sys.argv) > 1 else 'build/linux/lnp-host'
B = dict(HOME=0x33, SAVE=0x34, EDIT=0x6A, GLO=0x6B, SEQ=0x76, ARP=0x68, FX=0x4A, SEL=0x4D, ENV=0x4B, LFO=0x4C, NEXT=0x66)
CHOOSES = {'stage', 'show', 'BANK PRESETS', 'BANKS', 'ALL PRESETS', 'BANK ORDER'}
SCREENS = [('stage', []), ('show', ['SHOW']), ("show's list", ['SHOW', 'HOME']), ('BANK PRESETS', ['SAVE']), ('BANKS', ['SAVE', 'NEXT']),
           ('ALL PRESETS', ['SAVE'] + ['NEXT'] * 2), ('BANK ORDER', ['SAVE'] + ['NEXT'] * 3), ('NAME', ['SAVE', 'NEXT', (120, 300)])]
for k, n in (('EDIT', 4), ('SEQ', 4), ('FX', 4), ('ARP', 4), ('ENV', 2), ('LFO', 3), ('SEL', 2), ('GLO', 11)):
    SCREENS += [('%s %d' % (k, i), [k] * i) for i in range(1, n + 1)]

def run(a):
    name, seq = a
    fail, t, l, at = [], 3000, [], {}
    with tempfile.TemporaryDirectory() as d:
        for b in seq:
            if isinstance(b, tuple):
                l.append('%d touch %d %d' % (t, *b))
            else:
                hold = 3500 if b == 'SHOW' else 80
                cc = B['HOME' if b == 'SHOW' else b]
                l += ['%d dev 1 b0 %02x 7f' % (t, cc), '%d dev 1 b0 %02x 00' % (t + hold, cc)]
                t += hold
            t += 850
        t += 2500
        def shot(k):
            l.append('%d shot %s/%s.ppm' % (t, d, k)); at[k] = t
        shot('0')
        for k, cc in ((3, 0x57), (4, 0x58), (2, 0x56)):
            l.append('%d dev 1 bf %02x 45' % (t + 100, cc)); t += 500; shot('%d said' % k)
            t += 2600; shot('%d up' % k)
            l.append('%d dev 1 bf %02x 3b' % (t + 100, cc)); t += 3000; shot('%d back' % k)
        open(d + '/s.txt', 'w').write('\n'.join(l).replace(' said.ppm', '_said.ppm').replace(' up.ppm', '_up.ppm').replace(' back.ppm', '_back.ppm') + '\n')
        r = subprocess.run([BIN, '--data', d + '/data', '--audio', 'none', '--fast', '--seconds', str(t // 1000 + 2), '--script', d + '/s.txt',
                            '--no-rt', '--ctlr', 'launchkey-mk4', '--ctlr-log', d + '/dev.txt'], capture_output=True, text=True)
        if r.returncode:
            return name, ['lnp-host: ' + r.stderr[-300:]]
        pic = {k: open(d + '/' + k.replace(' ', '_') + '.ppm', 'rb').read() for k in at}
        for k, w in ((3, 'PRESET VOL'), (4, 'DRUMS VOL')):
            s = play(d + '/dev.txt', False, at['%d said' % k]).screen()
            if s[0] != w or not s[1].endswith('%'):
                fail.append('knob %d says %s' % (k, s))
            if pic['%d said' % k] == pic['0']:
                fail.append('knob %d: nothing on the screen' % k)
            if pic['%d back' % k] != pic['0' if k == 3 else '3 back']:
                fail.append('knob %d and back: the screen is another' % k)
        if (pic['2 up'] != pic['4 back']) != (name in CHOOSES):
            fail.append('knob 2 ' + ('chooses nothing' if name in CHOOSES else 'does something'))
        if pic['2 back'] != pic['4 back']:
            fail.append('knob 2 and back: the screen is another')
    return name, fail

bad = 0
with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as x:
    for name, fail in x.map(run, SCREENS):
        for f in fail:
            bad += 1
            print('ctlr_knobs: FAIL %s: %s' % (name, f))
print('ctlr_knobs: %d screens, %s' % (len(SCREENS), '%d FAILED' % bad if bad else 'PASSED'))
sys.exit(1 if bad else 0)
