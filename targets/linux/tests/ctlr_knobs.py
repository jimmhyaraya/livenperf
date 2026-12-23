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
B = dict(HOME=0x4D, SAVE=0x4A, EDIT=0x68, SEQ=0x76, FX=0x69, ARP=0x4B, ENV=0x4C, NEXT=0x34)   # (ARP: ARP's pages and SEL's; ENV: and LFO's)
CHOOSES = {'stage', 'show', 'BANK PRESETS', 'BANKS', 'ALL PRESETS', 'BANK ORDER'}
SCREENS = [('stage', []), ('show', ['SHOW']), ("show's list", ['SHOW', 'HOME']), ('BANK PRESETS', ['SAVE']), ('BANKS', ['SAVE', 'NEXT']),
           ('ALL PRESETS', ['SAVE'] + ['NEXT'] * 2), ('BANK ORDER', ['SAVE'] + ['NEXT'] * 3), ('NAME', ['SAVE', 'NEXT', (120, 300)])]
for k, n in (('EDIT', 4), ('SEQ', 4), ('FX', 4), ('ARP', 6), ('ENV', 5)):
    SCREENS += [('%s %d' % (k, i), [k] * i) for i in range(1, n + 1)]
SCREENS += [('GLO %d' % i, ['GLO'] + ['NEXT'] * (i - 1)) for i in range(1, 12)]

def run(a):
    name, seq = a
    fail, t, l, at = [], 3000, ['2500 dev 1 b0 4d 7f', '2600 dev 1 b0 4d 00'], {}       # (the quick start closed)
    with tempfile.TemporaryDirectory() as d:
        for b in seq:
            if isinstance(b, tuple):
                l.append('%d touch %d %d' % (t, *b))
            elif b == 'GLO':                              # (EDIT held + FX)
                l += ['%d dev 1 b0 %s' % (t + 60 * i, m) for i, m in enumerate(('68 7f', '69 7f', '69 00', '68 00'))]
                t += 240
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
    steps = [('start', []), ('stage', ['b0 4a 7f', 'b0 4a 00']), ('glo', ['b0 68 7f', 'b0 69 7f', 'b0 69 00', 'b0 68 00']), ('index', ['touch 280 300']),
             ('index help', ['bf 59 50']), ('help', ['b0 4a 7f', 'b0 4a 00']), ('help knob', ['bf 59 42']), ('help back', ['b0 4d 7f', 'b0 4d 00']),
             ('glo back', ['b0 4d 7f', 'b0 4d 00']), ('index 2', ['touch 280 300']), ('index files', ['bf 59 4a']), ('files', ['b0 4a 7f', 'b0 4a 00']),
             ('files next', ['b0 34 7f', 'b0 34 00']), ('files again', ['b0 33 7f', 'b0 33 00']), ('edit', ['b0 68 7f', 'b0 68 00'])]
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

def map37():
    """UX's map of its buttons (ctlr/launchkey_mk4.h lk37_map), each thing it does seen on the screens"""
    B2 = dict(BP=0x67, BN=0x66, PP=0x33, PN=0x34, MP=0x6A, MN=0x6B, FN=0x69, STOP=0x74, PLAY=0x73, REC=0x75, **B)
    tap = lambda k: [(0, '%02x 7f' % B2[k]), (80, '%02x 00' % B2[k])]
    down, up = (lambda k: [(0, '%02x 7f' % B2[k])]), (lambda k: [(0, '%02x 00' % B2[k])])
    hold = lambda k: [(0, '%02x 7f' % B2[k]), (3500, '%02x 00' % B2[k])]
    S = [('start', tap('HOME')), ('stage', []), ('pn on stage', tap('PN')), ('pads+', tap('MN')), ('pads-', tap('MP')), ('pads--', tap('MP')), ('pads-+', tap('MN')),
         ('stop', tap('STOP')), ('play', tap('PLAY')), ('stopped', tap('STOP')), ('stop again', tap('STOP')),
         ('arp1', tap('ARP')), ('arp1 <', tap('PP'))] + [('a%d' % i, tap('ARP')) for i in range(2, 7)] + [('arp round', tap('ARP'))] + \
        [('r%d' % i, tap('PN')) for i in range(2, 7)] + [('r end', tap('PN')), ('l5', tap('PP')), ('l4', tap('PP')), ('l3', tap('PP'))] + \
        [('e%d' % i, tap('ENV')) for i in range(1, 6)] + [('env round', tap('ENV'))] + \
        [('edit', tap('EDIT')), ('bank', tap('BN')), ('bank back', tap('BP')),
         ('glo', [(0, '68 7f'), (60, '69 7f'), (120, '69 00'), (180, '68 00')]), ('glo home', tap('HOME')),
         ('moved', [(0, 'K 41'), (100, 'K 41')]), ('edit 2', tap('EDIT')), ('asked', tap('BN')), ('stays', []), ('as saved', [(0, '68 7f'), (60, '4d 7f'), (120, '4d 00'), (180, '68 00')]),
         ('home', tap('HOME')), ('home 2', tap('HOME')), ('show', hold('HOME')), ('show save', tap('SAVE')), ('show edit', tap('EDIT')), ('show pn', tap('PN')), ('show pp', tap('PP')),
         ('punch', down('FN')), ('punch off', up('FN')), ('drop', down('ENV')), ('drop off', up('ENV')), ('show bank', tap('BN')),
         ('fx held', down('FN')), ('out', hold('HOME')), ('fx off', up('FN')), ('fx', tap('FN'))]
    with tempfile.TemporaryDirectory() as d:
        t, l, at = 2500, [], {}
        for n, s in S:
            for dt, m in s:
                l.append('%d dev 1 %s' % (t + dt, 'bf 57 3e' if m[0] == 'K' else 'b0 ' + m))
            t += s[-1][0] if s else 0
            at[n] = t + 600
            l.append('%d shot %s/%s.ppm' % (at[n], d, n.replace(' ', '_')))
            t += 2600 if n in ('stage', 'pn on stage', 'stays') else 800
        open(d + '/s.txt', 'w').write('\n'.join(l) + '\n')
        subprocess.run([BIN, '--data', d + '/data', '--audio', 'none', '--fast', '--seconds', str(t // 1000 + 1), '--script', d + '/s.txt', '--no-rt',
                        '--ctlr', 'launchkey-mk4', '--ctlr-log', d + '/dev.txt'], capture_output=True, check=True)
        if os.environ.get('KEEP'):
            subprocess.run(['cp', '-r', d, os.environ['KEEP']])
        p = {n: open(d + '/' + n.replace(' ', '_') + '.ppm', 'rb').read() for n, _ in S}
        w = {n: play(d + '/dev.txt', False, at[n]).screen() for n in at}
        led = {n: play(d + '/dev.txt', False, at[n]).leds for n in at}
    name = lambda n: w[n][0]
    c = [(name('stage') == name('pn on stage'), 'STAGE: a page arrow does nothing'),
         (w['pads+'][1].startswith('PADS: ') and w['pads-'][1].startswith('PADS: '), 'the pads arrows say the mode'),
         (w['pads+'][1] != w['pads-'][1] and w['pads--'][1] not in (w['pads+'][1], w['pads-'][1]) and w['pads-+'][1] == w['pads-'][1], 'the pads arrows go both ways: %s' % [w[n][1] for n in ('pads+', 'pads-', 'pads--', 'pads-+')]),
         (len({name('a%d' % i) for i in range(2, 7)} | {name('arp1')}) >= 2, 'ARP walks its pages and SEL'),
         (p['arp1 <'] == p['arp1'], 'the first page of ARP: < stays'), (p['arp round'] == p['arp1'], 'after the last of SEL, ARP again'),
         (all(p['r%d' % i] == p['a%d' % i] for i in range(2, 7)), 'the arrows walk the same row: %s' % [p['r%d' % i] == p['a%d' % i] for i in range(2, 7)]),
         (p['r end'] == p['r6'], 'its end is the end'), (p['l5'] == p['a5'] and p['l4'] == p['a4'] and p['l3'] == p['a3'], 'and back'),
         (len({p['e%d' % i] for i in range(1, 6)}) == 5 and p['env round'] == p['e1'], 'ENV and LFO, five pages and round'),
         (w['bank'][:2] == ['STAGE', 'BANK MYATUN'] and w['bank back'][0] == 'STAGE' and w['bank'] != w['bank back'], 'a bank from a page: STAGE with it: %s %s' % (w['bank'], w['bank back'])),
         (name('glo') not in (name('edit'), name('stage')), 'EDIT held + FX: GLO: %s' % w['glo']), (name('glo home') == name('stage'), 'and HOME out'),
         (p['stays'][:370000] == p['edit 2'][:370000] and p['edit 2'][:370000] != p['stage'][:370000], 'NOT SAVED: asked, the screen stays: %s' % w['stays']),
         (w['asked'][1:] == ['NOT SAVED:', 'AGAIN TO GO'], 'NOT SAVED is said: %s' % w['asked']),
         (name('show').startswith('SHOW'), 'HOME held: SHOW: %s' % w['show']),
         (p['show save'] == p['show edit'] == p['show pn'] == p['show pp'], 'SHOW: SAVE, EDIT and the pages do nothing'),
         (p['punch'] != p['show pp'] and p['punch off'] == p['show pp'], 'SHOW: Function is PUNCH while held'),
         (p['drop'] != p['show pp'] and p['drop off'] == p['show pp'], 'SHOW: Metronome is DROP while held'),
         (w['show bank'] != w['show'], 'SHOW: Track changes the bank'),
         (name('out') == name('fx off') and name('fx') == 'FX', 'FX pressed in SHOW and let go in rehearsal opens nothing: %s' % [w[n] for n in ('out', 'fx off', 'fx')]),
         (all(led['home 2'].get(k) == 1 for k in (0x4A, 0x4D, 0x4B, 0x4C, 0x68, 0x69, 0x76)), 'STAGE: no page is open, no button is full: %s' % led['home 2'])]
    return [x for ok, x in c if not ok]

bad = 0
for f in over() + map37():
    bad += 1
    print('ctlr_knobs: FAIL not so: ' + f)
with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as x:
    for name, fail in x.map(run, SCREENS):
        for f in fail:
            bad += 1
            print('ctlr_knobs: FAIL %s: %s' % (name, f))
print('ctlr_knobs: %d screens, %s' % (len(SCREENS), '%d FAILED' % bad if bad else 'PASSED'))
sys.exit(1 if bad else 0)
