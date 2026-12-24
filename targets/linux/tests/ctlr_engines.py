#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The ten classic synths with a Launchkey: each page of EDIT, ENV and LFO by its button, knobs 5 to 8 turned: the page and the value's name
and value on the keys' screen are UX's (ENV, LFO: paginas-y-perillas-2.6-es.xlsx; EDIT, 2.7: the synth's panel, read from
shared/engines/je_*_panel.h, a row a page), a place without a value says and moves nothing.
  python3 targets/linux/tests/ctlr_engines.py mem25-build.wasm [build/linux/lnp-host] [outdir: pictures, values.tsv]"""
import os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from launchkey_sim import play

WASM, BIN, OUT = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else 'build/linux/lnp-host', sys.argv[3] if len(sys.argv) > 3 else None
ENV, TO, LFO, LTO = 'ATK DEC SUS REL', 'FLT PIT SHP ESYNC', 'RATE WAVE PHS FADE', 'PIT FLT SHP AMP'
E = {  # engine: (name, EDIT's pages (panel()), ENV FLT's, ENV TO's, LFO RATE's, LFO TO's); '-': nothing there
    12: ('J-MINI', None, 'ENV FLT: ATK DEC SUS -', TO, LFO, LTO),
    13: ('J-PRO', None, 'ENV FLT: ' + ENV, TO, LFO, LTO),
    28: ('J-OBX', None, 'ENV FLT: ' + ENV, 'FLT PIT - ESYNC', LFO, LTO),
    27: ('J-8', None, 'ENV FLT: ' + ENV, 'FLT PIT - ESYNC', LFO, 'PIT FLT VCO AMP'),
    14: ('J-106', None, None, TO, 'RATE WAVE PHS DELAY', LTO),
    25: ('J-C80', None, 'ENV FLT: ATK DEC START REL', TO, LFO, LTO),
    7: ('J-B3', None, None, '- PIT - ESYNC', LFO, 'PIT - - AMP'),
    29: ('J-FISA', None, None, '- PIT - ESYNC', LFO, 'PIT - - AMP'),
    9: ('J-DX7', None, None, '- PIT - -', LFO, 'PIT FLT VIB AMP'),
    2: ('J-CZ1', None, 'ENV DCW: ' + ENV, 'DCW PIT - ESYNC', LFO, 'PIT DCW - AMP')}

FILE = {12: 'mini', 13: 'pro', 28: 'obx', 27: 'j8', 14: '106', 25: 'c80', 7: 'b3', 29: 'fisa', 9: 'dx7', 2: 'cz1'}
def panel(e):
    """the rows of a synth's panel that have a knob: [(the page's name on the keys, [a knob's name there, None: no knob])]"""
    d = HERE + '/../../../shared/engines/'
    word = dict(re.findall(r'^JE_NAME(?:_K)?\((\w+), "([^"]*)"\)', open(d + 'je_panel_names.h').read(), re.M))
    t = open(d + 'je_%s_panel.h' % FILE[e]).read()
    t = re.sub(r'#ifndef JE_NO_WHEEL\n.*?#else\n(.*?)#endif', r'\1', t, flags=re.S)   # (no wheel; J-PRO's RELEASE: not in 2.7) 
    t = re.sub(r'#ifndef PRO_NO_REL\n.*?#else\n(.*?)#endif', r'\1', t, flags=re.S)
    k = [(word[a], word[b]) if a else None for a, b in re.findall(r'^(?:JE_KNOB_NONE|JE_(?:KNOB|SW)\(.*JE_DIAL\((\w+), (\w+)\))', t, re.M)]
    out = []
    for r in range(0, len(k), 4):
        sec = []
        for x in k[r:r + 4]:
            if x and (not sec or sec[-1] != x[0]):
                sec.append(x[0])
        if not sec:
            continue
        o = sec[0]
        for s in sec[1:]:
            if len(o) + 1 + len(s) > 16:
                break
            o += ' ' + s
        out.append((o, k[r:r + 4]))
    return out
def named(x, says):                                        # its section with it where there is room for both
    return x and says in (x[1], x[0] + ' ' + x[1])

def run(e):
    name, _, eflt, eto, lrate, lto = E[e]
    edit = panel(e)
    pages = [('EDIT', i, p) for i, p in enumerate(edit, 1)]
    ev = ['ENV ADSR: ' + ENV] + ([eflt] if eflt else []) + ['ENV TO: ' + eto, 'LFO RATE: ' + lrate, None, 'LFO TO: ' + lto]
    pages += [('ENV', i, p) for i, p in enumerate(ev, 1) if p]
    bad, vals = [], []
    with tempfile.TemporaryDirectory() as d:
        shutil.copytree(DATA + '/%d' % e, d + '/data/store/livenperf')
        l, t, at, pic = ['2500 dev 1 b0 4a 7f', '2600 dev 1 b0 4a 00'], 3600, [], []
        for btn, i, p in pages:
            for _ in range(3):
                l += ['%d dev 1 b0 4a 7f' % t, '%d dev 1 b0 4a 00' % (t + 60)]; t += 250
            cc = {'EDIT': 0x68, 'ENV': 0x4C}[btn]
            for _ in range(i):
                l += ['%d dev 1 b0 %02x 7f' % (t, cc), '%d dev 1 b0 %02x 00' % (t + 60, cc)]; t += 300
            t += 2200
            title, ks = p if btn == 'EDIT' else (p.split(': ')[0], p.split(': ')[1].split())
            page = title; title = '%s %d' % (title, i) if btn == 'EDIT' else title      # (two rows may have one name)
            at.append((t, page, title, None)); shot = '%s/%s.ppm' % (d, title.replace(' ', '_'))
            l.append('%d shot %s' % (t, shot)); pic.append((shot, title)); t += 100
            for k, w in enumerate(ks):                        # both ways: a value at its end moves one of them
                for v in (0x44, 0x44, 0x3C, 0x3C, 0x3F):
                    l.append('%d dev 1 bf %02x %02x' % (t, 0x59 + k, v)); t += 350
                    at.append((t - 60, w or '-', title, k))
                t += 2600
        l.append('%d shot %s/end.ppm' % (t, d))
        open(d + '/s', 'w').write('\n'.join(l) + '\n')
        r = subprocess.run([BIN, '--data', d + '/data', '--audio', 'none', '--fast', '--seconds', str(t // 1000 + 1), '--script', d + '/s', '--no-rt',
                            '--ctlr', 'launchkey-mk4', '--ctlr-log', d + '/dev'], capture_output=True, text=True)
        if r.returncode:
            return name, ['lnp-host: ' + r.stderr[-300:]], []
        seen = {}
        for tt, w, title, k in at:
            s = play(d + '/dev', False, tt).screen()
            if k is None:
                vals.append((name, title, 'page', *s))
                said = w
                if s[0] != said:
                    bad.append('%s: the keys say %s, not %s' % (title, s[0], said))
                continue
            seen.setdefault((title, k, w), []).append(s)
        for (title, k, w), ss in seen.items():
            vals.append((name, title, 'K%d' % (k + 5), ss[0][0], ' '.join(s[1] for s in ss), ''))
            if w == '-':
                if any(s[0] != base_of(vals, name, title) for s in ss):
                    bad.append('%s, K%d: nothing there, but it says %s' % (title, k + 5, ss[0]))
            elif any(not named(w, s[0]) if type(w) is tuple else s[0] != w for s in ss):
                bad.append('%s, K%d: %s, not %s' % (title, k + 5, ss[0], w))
            elif len({s[1] for s in ss}) < 2:
                bad.append('%s, K%d %s: turned, the value stays %s' % (title, k + 5, w, ss[0][1]))
            if any(len(s[0]) > 16 or len(s[1]) > 13 or len(s[2]) > 13 for s in ss):
                bad.append('%s, K%d: cut: %s' % (title, k + 5, ss))
        if OUT:
            from PIL import Image
            for f, title in pic:
                Image.open(f).save('%s/%s-%s.png' % (OUT, name, title.replace(' ', '_').replace('/', '')))
    return name, bad, vals

def base_of(vals, name, title):
    return next(v[3] for v in vals if v[:3] == (name, title, 'page'))

if OUT:
    os.makedirs(OUT, exist_ok=True)
with tempfile.TemporaryDirectory() as DATA:
    subprocess.run(['node', HERE + '/mk_engine_data.mjs', WASM, DATA] + [str(e) for e in E], check=True)
    n, out = 0, []
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as x:
        for name, bad, vals in x.map(run, E):
            out += vals
            for b in bad:
                n += 1
                print('ctlr_engines: FAIL %s, %s' % (name, b))
if OUT:
    open(OUT + '/values.tsv', 'w').write('\n'.join('\t'.join(v) for v in out) + '\n')
print('ctlr_engines: %d engines, %d knobs, %s' % (len(E), sum(v[2] != 'page' for v in out), 'PASSED' if not n else '%d FAILED' % n))
sys.exit(n > 0)
