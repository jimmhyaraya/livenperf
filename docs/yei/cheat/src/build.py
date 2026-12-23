#!/usr/bin/env python3
"""Builds docs/yei/cheat/index.html: one landscape control sheet per Yei synth, EN + ES in one file.
Version 0.6.7. The synth data (knob pages, pads, SEQ) is syn_data.py, written from the 0.6.7 README
("The knobs and pads of each synth"); the manual and the quick start use the same data.
Screens: docs/yei/manual/img (captures of the final build, v066-cebc1f7f): each synth's first knob page.
The SMK-37 drawing is the one in docs/quick-start/index.html (its base geometry is read from there).
run: python3 docs/yei/cheat/src/build.py && node docs/yei/cheat/src/render.js   (render.js: the two PDFs)"""
import html, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
OUT = os.path.join(DOCS, 'yei', 'cheat', 'index.html')
sys.path.insert(0, HERE)
from syn_data import SYN as DATA, FX_V

VERSION = '0.6.7'
qs = open(os.path.join(DOCS, 'quick-start', 'index.html'), encoding='utf-8').read()
svgs = re.findall(r'<svg[^>]*viewBox="-12 -12 1064 408".*?</svg>', qs, re.S)
base = svgs[0]
base = base[base.index('>') + 1: base.index('<rect x="250" y="84"')]   # the body, wheels, screen, knobs, faders, buttons, keys
base = re.sub(r'<text[^>]*>(REH|STAGE)</text>', '', base)
assert base.count('ece8e2') == 22

E = html.escape
U = html.unescape
TAPRED = '#ff3b30'


def L(en, es):
    return f'<span lang="en">{en}</span><span lang="es">{es}</span>'


# per synth: the sheet's colour (the knob page's, as on screen), the pads' colour, the screen capture (None: none that is valid).
# J-106 .. J-B3: the colours of the 0.4 sheets. J-BEAT, J-8, J-OBX: read off the 0.6 captures. J-DX7: read off the final captures.
LOOK = {
    'j106': ('#6e9be0', '#0065ff', 'j106_vcf.png'),
    'jmono': ('#6cbe8c', '#00ff64', 'page_jmini_1.png'),
    'jfive': ('#e3cf5c', '#ffd900', 'page_jpro_1.png'),
    'jcombo': ('#e0664a', '#ff3000', 'page_jfisa_1.png'),
    'j80': ('#b77fc4', '#cf00ff', 'page_jc80_1.png'),
    'jcz1': ('#6cbebe', '#00d2d2', 'page_jcz1_1.png'),
    'jb3': ('#be926c', '#ff8c1e', 'page_jb3_1.png'),
    'jbeat': ('#c66994', '#e0287f', 'jbeat_kit.png'),
    'j8': ('#de6163', '#d13a3a', 'j8_vco.png'),
    'jdx7': ('#62d6a9', '#00ffa5', 'page_jdx7_1.png'),
    'jobx': ('#8584e0', '#4245ff', 'page_jobx_1.png'),
}
PRESETS = {'j106': '1–256', 'j8': '1–64', 'jdx7': '1–64', 'jobx': '1–48'}
EXTRA = {
    'j106': ('1–128: its 128 factory sounds (106 in the footer) · 129–256: 128 sounds of its earlier sibling (60) · MIDI 129–256: CC 0 = 1 first',
             '1–128: sus 128 sonidos de fábrica (106 en el pie) · 129–256: 128 sonidos de su hermano anterior (60) · MIDI 129–256: CC 0 = 1 primero'),
    'jbeat': ('each preset is a kit · the keys play the General MIDI drum map', 'cada preset es un kit · las teclas tocan el mapa de batería General MIDI'),
    'jdx7': ('written for this edition', 'escritos para esta edición'),
}


def mix(c, to, k):
    a = [int(c[i:i + 2], 16) for i in (1, 3, 5)]
    b = [int(to[i:i + 2], 16) for i in (1, 3, 5)]
    return '#%02x%02x%02x' % tuple(round(x + (y - x) * k) for x, y in zip(a, b))


def kname(k):
    return U(k if isinstance(k, str) else k[0])


NOTES = {'jfive': 1}   # how many of the synth's notes fit under its pads (default: all, 3 at most)
SYN = []
for d in DATA:
    col, pa, img = LOOK[d['id']]
    fx = d['fx']
    SYN.append(dict(
        id=d['id'], name=d['name'], col=col, pa=pa, img=img,
        tag_en=d['t_en'][0].upper() + d['t_en'][1:], tag_es=d['t_es'][0].upper() + d['t_es'][1:],
        presets=PRESETS.get(d['id'], '1–24'), extra=EXTRA.get(d['id']),
        pages=[(d['p'][0][0], col, [kname(k) for k in d['p'][0][1]]),
               (d['p'][1][0], mix(col, '#ffffff', .3), [kname(k) for k in d['p'][1][1]]),
               ('FX', mix(col, '#000000', .18), [kname(k) for k in fx])],
        pads=[(U(p[0]), p[1], p[2]) for p in d['pads']],
        seq=d['seq'], volfirst=(fx is FX_V), note=(' '.join(d['n_en'][:NOTES.get(d['id'], 3)]), ' '.join(d['n_es'][:NOTES.get(d['id'], 3)])),
    ))
assert [s['name'] for s in SYN] == ['J-106', 'J-MINI', 'J-PRO', 'J-FISA', 'J-C80', 'J-CZ1', 'J-B3', 'J-BEAT', 'J-8', 'J-DX7', 'J-OBX']
assert all(len(x['pads']) == 16 and x['pads'][15][0] == 'TAP' and x['pads'][1][0] == 'RANGE' for x in SYN)


def pad_colours(s):
    return [s['pa']] * 15 + [TAPRED]   # a synth's pads are its one colour; only TAP is red


def wrap(name):
    """two lines at most, for a pad"""
    if len(name) <= 7 or ' ' not in name:
        return [name]
    parts = name.split(' ')
    best = None
    for k in range(1, len(parts)):
        a, b = ' '.join(parts[:k]), ' '.join(parts[k:])
        m = max(len(a), len(b))
        if best is None or m < best[0]:
            best = (m, [a, b])
    return best[1]


def t(x, y, s, size, fill='#fff', weight=700, anchor='middle', fam='IBM Plex Sans,Arial,sans-serif', extra=''):
    return (f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-family="{fam}" font-weight="{weight}" '
            f'font-size="{size}" fill="{fill}"{extra}>{s}</text>')


HOT = {'PATCH', 'BT', 'SEQ', 'SEQ PLAY', 'SEQ REC', 'ARP', 'HOLD', 'FX', 'PARA', 'SCALE', 'CHORD', 'GLOBE'}
RIGHT = [['ARP', 'HOLD', 'SCALE', 'CHORD', 'GLOBE', 'BT'], ['PATCH', 'PARA', 'FX', 'SEQ', 'SEQ PLAY', 'SEQ REC']]
LEFT = [['KNOB BANK', 'FADER BANK'], ['&lt;', '&gt;'], ['OCT−', 'OCT+']]


def drawing(s):
    o = ['<svg class="dev" viewBox="-12 -12 1064 408" role="img" xmlns="http://www.w3.org/2000/svg" '
         'xmlns:xlink="http://www.w3.org/1999/xlink">']
    o.append(f'<title>M-VAVE SMK-37 Pro / Elite: {s["name"]}</title>')
    o.append(base)
    # the screen: the synth's own capture
    if s['img']:
        o.append(f'<image href="../manual/img/{s["img"]}" x="121" y="25" width="110" height="110" preserveAspectRatio="xMidYMid slice"/>')
    else:   # no valid capture of this synth yet: its name only
        o.append(f'<rect x="121" y="25" width="110" height="110" fill="#000400"/>')
        o.append(t(176, 86, s['name'], 17, s['col'], 700))
    # wheels
    o.append(t(38, 64, 'PITCH', 9, '#bfa78a', 600))
    o.append(t(83, 64, 'MOD', 9, '#bfa78a', 600))
    # knobs K1..K8
    for i in range(8):
        x = 276 + 58 * i
        o.append(f'<circle cx="{x}" cy="48" r="14" fill="#111" stroke="{s["col"]}" stroke-width="2.5"/>')
        o.append(t(x, 53, f'K{i + 1}', 12.5, '#fff', 700))
    # pads
    cols = pad_colours(s)
    for i, p in enumerate(s['pads']):
        r, c = divmod(i, 8)
        x, y = 250 + 58 * c, 84 + 56 * r
        col = cols[i]
        o.append(f'<rect x="{x}" y="{y}" width="52" height="50" rx="6" fill="#221a13" stroke="{col}" stroke-width="2.2"/>')
        o.append(f'<rect x="{x + 6}" y="{y + 3}" width="40" height="4" rx="2" fill="{col}"/>')
        o.append(t(x + 5, y + 18, str(i + 1), 9, '#bfa78a', 600, 'start'))
        lines = [E(l) for l in wrap(p[0])]
        fs = 10.5 if max(len(l) for l in lines) <= 7 else 9 if max(len(l) for l in lines) <= 9 else 8
        if len(lines) == 1:
            o.append(t(x + 26, y + 36, lines[0], fs))
        else:
            o.append(t(x + 26, y + 31, lines[0], fs))
            o.append(t(x + 26, y + 43, lines[1], fs))
    # faders: A D S R
    for i, n in enumerate('ADSR'):
        x = 772 + 60 * i
        o.append(t(x, 122, f'F{i + 1}', 10, '#bfa78a', 600, 'end', extra=' dx="-3"'))
        o.append(t(x, 122, n, 12, '#ffb54a', 700, 'start', extra=' dx="1"'))
    # right-hand buttons
    for r, row in enumerate(RIGHT):
        for c, name in enumerate(row):
            x, y = 740 + 46 * c, 140 + 36 * r
            hot = name in HOT
            o.append(f'<rect x="{x}" y="{y}" width="40" height="26" rx="5" fill="{"#3a2812" if hot else "#2b2b2e"}" '
                     f'stroke="{"#ffb54a" if hot else "#666"}" stroke-width="2"/>')
            parts = name.split(' ') if ' ' in name else [name]
            if len(parts) == 1:
                o.append(t(x + 20, y + 16.5, name, 8, '#fff' if hot else '#aaa'))
            else:
                o.append(t(x + 20, y + 12, parts[0], 7.5, '#fff' if hot else '#aaa'))
                o.append(t(x + 20, y + 21, parts[1], 7.5, '#fff' if hot else '#aaa'))
    # left-hand buttons
    for r, row in enumerate(LEFT):
        for c, name in enumerate(row):
            x, y = 126 + 54 * c, 152 + 18 * r
            o.append(f'<rect x="{x}" y="{y}" width="46" height="13" rx="4" fill="#3a2812" stroke="#ffb54a" stroke-width="1.2"/>')
            o.append(t(x + 23, y + 9.6, name, 7.2 if len(name) > 6 else 8.5, '#fff'))
    o.append('</svg>')
    return ''.join(o)


def knob_cell(n):
    g = n.endswith('*')
    n = n.rstrip('*')
    if g:
        return f'<td class="g">{E(n)}<sup>G</sup></td>'
    if n in ('—', '-'):
        return '<td class="none">-</td>'
    return f'<td>{E(n)}</td>'


def knobs(s):
    o = ['<table class="knobs"><thead><tr><th>' + L('Page', 'Página') + '</th>']
    o += [f'<th>K{i}</th>' for i in range(1, 9)]
    o.append('</tr></thead><tbody>')
    for i, (pn, pc, ks) in enumerate(s['pages']):
        o.append(f'<tr><th style="color:{pc}"><i style="background:{pc}"></i>{i + 1} · {pn}</th>' + ''.join(knob_cell(k) for k in ks) + '</tr>')
    o.append('</tbody></table>')
    return ''.join(o)


def pads(s):
    cols = pad_colours(s)
    rows = []
    for i, p in enumerate(s['pads']):
        rows.append(f'<tr><td class="n">{i + 1}</td><td class="pn"><i style="background:{cols[i]}"></i>{E(p[0])}</td>'
                    f'<td>{L(p[1], p[2])}</td></tr>')
    a = '<table class="pads">' + ''.join(rows[:8]) + '</table>'
    b = '<table class="pads">' + ''.join(rows[8:]) + '</table>'
    return a + b


ORDER = 'J-106 → J-MINI → J-PRO → J-FISA → J-C80 → J-CZ1 → J-B3 → J-BEAT → J-8 → J-DX7 → J-OBX → J-FAV'


def sheet(s, n):
    beat = s['id'] == 'jbeat'
    note = f'<p class="pnote">{L(*s["note"])}</p>'
    grp_en = f'Presets <b>{s["presets"]}</b>' + (' · ' + s['extra'][0] if s['extra'] else '')
    grp_es = f'Presets <b>{s["presets"]}</b>' + (' · ' + s['extra'][1] if s['extra'] else '')
    if s['img']:
        cap = L('schematic; the screen shows this synth', 'esquema; la pantalla muestra este sinte')
        capc = ''
    else:
        cap = L('schematic', 'esquema')
        capc = f'<!-- YEI-CAPTURE: {s["name"]}: first knob page of the final build, for the screen of the drawing (file ../manual/img/, 480x480) -->'
    vol_en = 'K1 of the FX page' if s['volfirst'] else 'fader 1 of the FX bank'
    vol_es = 'K1 de la página FX' if s['volfirst'] else 'fader 1 del banco FX'
    f4 = 'DRIVE' if beat else 'CHORUS'
    whe_en = 'do nothing on J-BEAT' if beat else 'PITCH: bend · MOD: vibrato'
    whe_es = 'no hacen nada en J-BEAT' if beat else 'PITCH: bend · MOD: vibrato'
    velo_en = 'MENU → VELO: CURVE, MIN, MAX' + ('' if beat else ', BEND (1–12 semitones)') + ', per synth'
    velo_es = 'MENU → VELO: CURVE, MIN, MAX' + ('' if beat else ', BEND (1–12 semitonos)') + ', por sinte'
    return f'''
<section class="sheet" id="{s["id"]}" style="--c:{s["col"]}">
  <header class="sh">
    <div class="ttl"><h1>{s["name"]}</h1><p class="tagl">{L(s["tag_en"], s["tag_es"])}</p></div>
    <div class="meta"><b>LIVEnPERF</b> Yei Edition<br>{L("Control sheet", "Hoja de controles")} · {n}/{len(SYN)} · <span class="beta">beta v{VERSION}</span></div>
  </header>
  <div class="row1">
    <figure class="drw">{drawing(s)}{capc}
      <figcaption><b>M-VAVE SMK-37 Pro / Elite</b> · {cap} · {L("pads in the synth's colour, TAP red", "pads en el color del sinte, TAP rojo")}</figcaption>
    </figure>
    <aside class="box presets">
      <h2>{L("Presets and synths", "Presets y sintes")}</h2>
      <p class="grp">{L(grp_en, grp_es)}</p>
      <dl>
        <dt>&lt; / &gt;</dt><dd>{L("previous / next preset of this synth; after the last, the first", "preset anterior / siguiente de este sinte; tras el último, el primero")}</dd>
        <dt>PATCH</dt><dd>{L("tap: top row a <b>page</b> of 8, bottom row the <b>preset</b>; OCT− / OCT+: 64 back / on · held about 1 s: MENU", "toca: arriba una <b>página</b> de 8, abajo el <b>preset</b>; OCT− / OCT+: 64 atrás / adelante · mantener cerca de 1 s: MENU")}</dd>
        <dt>SEQ REC</dt><dd>{L("the next synth", "el sinte siguiente")}: {ORDER}</dd>
        <dt>SEQ PLAY</dt><dd>{L("the synth before · with SEQ REC, both together: J-FAV, your favourites", "el sinte anterior · con SEQ REC, los dos juntos: J-FAV, tus favoritos")}</dd>
      </dl>
      <h2>{L("Save", "Guardar")}</h2>
      <dl>
        <dt>BT</dt><dd>{L("tap twice (SAVE? BT AGAIN, then within 3 s): save over this preset (SAVED, EDITED tag). <b>*</b> after the name = changed, not saved", "toca dos veces (SAVE? BT AGAIN, luego antes de 3 s): guarda sobre este preset (SAVED, etiqueta EDITED). <b>*</b> tras el nombre = cambiado, sin guardar")}</dd>
        <dt>{L("BT held 2 s", "BT 2 s")}</dt><dd>{L("save as a favourite (J-FAV, 1–32): red pads, top row the page, bottom row the slot", "guarda como favorito (J-FAV, 1–32): pads rojos, arriba la página, abajo el lugar")}</dd>
        <dt>{L("SEQ REC 2 s", "SEQ REC 2 s")}</dt><dd>{L("this preset back to factory", "este preset vuelve a fábrica")}</dd>
        <dt>MENU</dt><dd>{L("SYSTEM → RESTORE ALL: every edited preset back to factory (OCT+ yes, OCT− no)", "SYSTEM → RESTORE ALL: todos los presets editados vuelven a fábrica (OCT+ sí, OCT− no)")}</dd>
      </dl>
    </aside>
  </div>
  <div class="row2">
    <h2>{L("Knobs · 3 pages", "Perillas · 3 páginas")} <small>{L("KNOB BANK turns the pages: 1 → 2 → FX → PADS (the 16 pads on screen) · FX button: straight to FX · PARA: every knob with its value · <span class=gk>G</span> = a keyboard setting: it stays when you change preset", "KNOB BANK pasa las páginas: 1 → 2 → FX → PADS (los 16 pads en pantalla) · botón FX: directo a FX · PARA: todas las perillas con su valor · <span class=gk>G</span> = ajuste del teclado: se mantiene al cambiar de preset")}</small></h2>
    {knobs(s)}
  </div>
  <div class="row3">
    <div class="padbox">
      <h2>{L("Pads", "Pads")} <small>{L("full light = on, dark = off, steps in between for more options · top row 1–8, bottom row 9–16 · 2 RANGE and 16 TAP on every synth", "luz completa = sí, apagado = no, pasos intermedios para más opciones · fila de arriba 1–8, de abajo 9–16 · 2 RANGE y 16 TAP en todos los sintes")}</small></h2>
      <div class="padcols">{pads(s)}</div>
      {note}
    </div>
    <aside class="box btns">
      <h2>{L("Buttons", "Botones")}</h2>
      <dl>
        <dt>SEQ</dt><dd><b>{U(s["seq"][0])}</b>: {L(s["seq"][1], s["seq"][2])} · {L("on / off; played, not saved", "sí / no; se toca, no se guarda")}</dd>
        <dt>F1–F4</dt><dd>{L("ATTACK, DECAY, SUSTAIN, RELEASE; a fader acts once it reaches the value (▲ ▼)", "ATTACK, DECAY, SUSTAIN, RELEASE; un fader actúa al llegar al valor (▲ ▼)")}</dd>
        <dt>FADER BANK</dt><dd>ENV ↔ FX: VOLUME, REV LEVEL, DLY LEVEL, {f4}</dd>
        <dt>{L("Volume", "Volumen")}</dt><dd>{L(vol_en, vol_es)}</dd>
        <dt>ARP</dt><dd>{L("arpeggiator on / off · held 0.6 s: its settings", "arpegiador sí / no · mantener 0,6 s: sus ajustes")}</dd>
        <dt>HOLD</dt><dd>{L("(NOTE REPEAT) keeps the arpeggio going; only with ARP on", "(NOTE REPEAT) mantiene el arpegio; solo con ARP activo")}</dd>
        <dt>SCALE · CHORD</dt><dd>{L("the arpeggio's type · its rate", "el tipo de arpegio · su velocidad")}</dd>
        <dt>{L("Wheels", "Ruedas")}</dt><dd>{L(whe_en, whe_es)}</dd>
        <dt>{L("Velocity", "Velocity")}</dt><dd>{L(velo_en, velo_es)}</dd>
      </dl>
    </aside>
  </div>
</section>'''


CSS = r'''
:root{color-scheme:dark;--bg:#0d0a08;--bg2:#1a120b;--ink:#f6ead8;--mute:#bfa78a;--amb:#ffb54a;--pale:#ffe2b0;--line:#3a2b1e;--teal:#3fc1b0}
*{box-sizing:border-box}
html,body{margin:0;background:#050403;color:var(--ink)}
body{font:9pt/1.3 "IBM Plex Sans",system-ui,sans-serif;-webkit-print-color-adjust:exact;print-color-adjust:exact}
[data-lang=en] [lang=es],html[data-lang=es] [lang=en]{display:none!important}
.bar{display:flex;justify-content:space-between;align-items:center;gap:12px;padding:12px max(3vw,14px);border-bottom:1px solid #2a1d12;font-size:14px}
.bar a{color:var(--pale);text-decoration:none;font-family:"Big Shoulders Display",Impact,sans-serif;font-weight:900;font-size:20px}
.bar .pdf a{font:600 14px "IBM Plex Sans",sans-serif;margin-left:12px;color:var(--mute)}
.lang button{background:none;border:1px solid #4a3a2a;color:var(--mute);font:600 14px "IBM Plex Sans",sans-serif;padding:4px 10px;border-radius:6px;cursor:pointer}
.lang button[aria-pressed=true]{color:var(--bg);background:var(--amb);border-color:var(--amb)}
.stack{overflow-x:auto;padding:16px 0}
.sheet{width:297mm;height:210mm;margin:0 auto 16px;background:var(--bg);padding:9mm 11mm 8mm;display:grid;grid-template-rows:auto auto auto 1fr;gap:2.6mm;overflow:hidden;position:relative;border-top:2.2mm solid var(--c)}
h1,h2{font-family:"Big Shoulders Display",Impact,sans-serif;text-transform:uppercase;margin:0;line-height:1}
h1{font-size:34pt;font-weight:900;color:var(--c);letter-spacing:.01em}
h2{font-size:11.5pt;font-weight:700;color:var(--amb);margin:0 0 1.2mm;letter-spacing:.02em}
h2 small{font:400 7pt "IBM Plex Sans",sans-serif;color:var(--mute);text-transform:none;letter-spacing:0;margin-left:2mm}
.sh{display:flex;justify-content:space-between;align-items:flex-end;border-bottom:1px solid var(--line);padding-bottom:1.6mm}
.ttl{display:flex;align-items:baseline;gap:4mm}
.tagl{margin:0;font-size:10.5pt;color:var(--pale)}
.meta{text-align:right;font-size:8pt;color:var(--mute);line-height:1.35}
.meta b{font-family:"Big Shoulders Display",sans-serif;font-weight:900;font-size:11pt;color:var(--ink)}
.beta{font-family:VT323,monospace;font-size:10.5pt;color:var(--amb)}
.row1{display:grid;grid-template-columns:150mm 1fr;gap:4mm;align-items:start}
figure{margin:0}
svg.dev{display:block;width:150mm;height:auto}
figcaption{font-size:7pt;color:var(--mute);margin-top:.6mm}
figcaption b{color:var(--ink);font-size:8pt}
.box{background:var(--bg2);border:1px solid var(--line);border-radius:2mm;padding:2.2mm 2.8mm}
dl{display:grid;grid-template-columns:auto 1fr;gap:.7mm 2.2mm;margin:0 0 1.6mm;font-size:7.6pt;line-height:1.25}
dt{font-weight:600;color:var(--pale);white-space:nowrap}
dd{margin:0}
.grp{font-size:7.6pt;margin:0 0 1.4mm;line-height:1.3;color:var(--ink)}
.grp b,dd b{color:var(--c)}
table{border-collapse:collapse;width:100%}
.knobs{table-layout:fixed;font-size:7.8pt}
.knobs th,.knobs td{border:1px solid var(--line);padding:.9mm 1.2mm;text-align:center;font-weight:600}
.knobs thead th{background:#211810;color:var(--amb);font-size:7.6pt}
.knobs thead th:first-child{width:26mm}
.knobs tbody th{text-align:left;background:#171009;font-family:"Big Shoulders Display",sans-serif;font-size:10pt;letter-spacing:.02em;white-space:nowrap}
.knobs i{display:inline-block;width:2mm;height:2mm;border-radius:50%;margin-right:1.4mm;vertical-align:.2mm}
.knobs td.g{color:var(--teal)}
sup{font-size:5.5pt;color:var(--teal);margin-left:.4mm;font-weight:700}
.gk{color:var(--teal);font-weight:700}
.knobs td.none{color:#5a4d40}
.row3{display:grid;grid-template-columns:1fr 86mm;gap:4mm;min-height:0}
.padcols{display:grid;grid-template-columns:1fr 1fr;gap:3mm}
.pads{font-size:7.5pt;line-height:1.2}
.pads td{border-bottom:1px solid var(--line);padding:.7mm 1mm;vertical-align:top}
.pads td.n{width:5mm;color:var(--mute);text-align:right;font-weight:600}
.pads td.pn{width:24mm;font-weight:700;white-space:nowrap}
.pads i{display:inline-block;width:1.8mm;height:1.8mm;border-radius:.4mm;margin-right:1.2mm}
.pnote{font-size:7.6pt;color:var(--mute);margin:1.2mm 0 0}
.btns dl{font-size:7.5pt;gap:.8mm 2.2mm}
@page{size:A4 landscape;margin:0}
@media print{
  html,body{background:var(--bg)}
  .bar{display:none}
  .stack{padding:0;overflow:visible}
  .sheet{margin:0;break-after:page;page-break-after:always}
  .sheet:last-child{break-after:auto;page-break-after:auto}
}
'''

JS = r'''
{
  const root = document.documentElement;
  const set = (l) => {
    root.dataset.lang = l; root.lang = l;
    document.getElementById("l-en").setAttribute("aria-pressed", l === "en");
    document.getElementById("l-es").setAttribute("aria-pressed", l === "es");
    try { localStorage.setItem("lnp-lang", l); } catch (e) {}
  };
  let start = "en";
  try { start = new URLSearchParams(location.search).get("lang") || localStorage.getItem("lnp-lang") || "en"; } catch (e) {}
  set(start === "es" ? "es" : "en");
  document.getElementById("l-en").addEventListener("click", () => set("en"));
  document.getElementById("l-es").addEventListener("click", () => set("es"));
}
'''

page = f'''<!DOCTYPE html>
<html lang="en" data-lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>LIVEnPERF Yei Edition · control sheets</title>
<meta name="description" content="One printable control sheet per synth of LIVEnPERF Yei Edition for the M-VAVE SMK-37 Pro and Elite: J-106, J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT, J-8, J-DX7 and J-OBX. Beta 0.6.7.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=Big+Shoulders+Display:wght@700;900&family=IBM+Plex+Sans:wght@400;500;600;700&family=VT323&display=swap" rel="stylesheet">
<!-- Version 0.6.6 (beta). Built from the 0.6.6 README (the knobs and pads of each synth) by cheat/src/build.py. Print: A4 landscape, background graphics on. -->
<style>{CSS}</style>
</head>
<body>
<div class="bar">
  <a href="../">LIVEnPERF Yei Edition</a>
  <div><span class="lang" role="group" aria-label="Language"><button id="l-en" type="button" aria-pressed="true">EN</button> <button id="l-es" type="button" aria-pressed="false">ES</button></span>
  <span class="pdf"><a href="yei-cheat-en.pdf" lang="en">PDF</a><a href="yei-cheat-es.pdf" lang="es">PDF</a></span></div>
</div>
<main class="stack">
{''.join(sheet(s, i + 1) for i, s in enumerate(SYN))}
</main>
<script>{JS}</script>
</body>
</html>
'''
open(OUT, 'w').write(page)
print('wrote', OUT, len(page))
