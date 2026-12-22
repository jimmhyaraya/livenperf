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
    fail, t, l, at = [], 3000, ['2500 dev 1 b0 33 7f', '2600 dev 1 b0 33 00'], {}       # (the quick start closed)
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
        t += 1700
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

def over():
    """The VIBE's own screens take the controller: the quick start, GLO's INDEX (its KNOB 1 is not the page's under it), HELP, FILES"""
    steps = [('start', []), ('stage', ['b0 34 7f', 'b0 34 00']), ('glo', ['b0 6b 7f', 'b0 6b 00']), ('index', ['touch 280 300']),
             ('index help', ['bf 59 50']), ('help', ['b0 34 7f', 'b0 34 00']), ('help knob', ['bf 59 42']), ('help back', ['b0 33 7f', 'b0 33 00']),
             ('glo back', ['b0 33 7f', 'b0 33 00']), ('index 2', ['touch 280 300']), ('index files', ['bf 59 4a']), ('files', ['b0 34 7f', 'b0 34 00']),
             ('files next', ['b0 66 7f', 'b0 66 00']), ('files again', ['b0 67 7f', 'b0 67 00']), ('edit', ['b0 6a 7f', 'b0 6a 00'])]
    with tempfile.TemporaryDirectory() as d:
        t, l = 2500, []
        for n, s in steps:
            for i, m in enumerate(s):
                l.append('%d %s' % (t + 80 * i, m if m[0] == 't' else 'dev 1 ' + m))
            l.append('%d shot %s/%s.ppm' % (t + 700, d, n.replace(' ', '_')))
            t += 900
        open(d + '/s.txt', 'w').write('\n'.join(l) + '\n')
        subprocess.run([BIN, '--data', d + '/data', '--audio', 'none', '--fast', '--seconds', str(t // 1000 + 1), '--script', d + '/s.txt', '--no-rt',
                        '--ctlr', 'launchkey-mk4', '--ctlr-log', d + '/dev.txt'], capture_output=True, check=True)
        p = {n: open(d + '/' + n.replace(' ', '_') + '.ppm', 'rb').read() for n, _ in steps}
        fail = [w for c, w in ((p['start'] != p['stage'], 'the quick start stays until a button'), (p['index help'] != p['index'], 'KNOB 1 walks the INDEX'),
                               (p['help'] != p['index help'], 'SAVE opens HELP'), (p['help knob'] == p['help'], 'a knob does nothing under HELP'),
                               (p['help back'] == p['index help'], 'HOME closes HELP'), (p['glo back'] == p['glo'], 'HOME closes the INDEX, the page as it was'),
                               (p['files'] != p['index files'] and p['files'] != p['glo'], 'SAVE opens FILES'), (p['files next'] != p['files'], '> leaves FILES'),
                               (p['files again'] == p['files'], '< comes back to it'), (p['edit'] != p['files'], 'EDIT leaves GLO')) if not c]
    return fail

bad = 0
for f in over():
    bad += 1
    print('ctlr_knobs: FAIL not so: ' + f)
with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as x:
    for name, fail in x.map(run, SCREENS):
        for f in fail:
            bad += 1
            print('ctlr_knobs: FAIL %s: %s' % (name, f))
print('ctlr_knobs: %d screens, %s' % (len(SCREENS), '%d FAILED' % bad if bad else 'PASSED'))
sys.exit(1 if bad else 0)
