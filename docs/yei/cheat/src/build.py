#!/usr/bin/env python3
"""Builds docs/yei/cheat/index.html: one landscape control sheet per Yei synth, EN + ES in one file.
Sources: firmware 0.3 (85179ed): yei/firmware/src/yei_panels_*.c, jr106.c, menu_items.c, yei/README.md and yei/CHANGELOG.md.
Screens: docs/yei/img (the 0.3 captures).
The SMK-37 drawing is the one in docs/quick-start/index.html (its base geometry is read from there)."""
import html, re, sys

REPO = '/home/user/lnp'
OUT = REPO + '/docs/yei/cheat/index.html'
# run: python3 docs/yei/cheat/src/build.py && node docs/yei/cheat/src/render.js  (render.js: the PDFs and /tmp/cs PNGs)

qs = open(REPO + '/docs/quick-start/index.html').read()
svgs = re.findall(r'<svg[^>]*viewBox="-12 -12 1064 408".*?</svg>', qs, re.S)
base = svgs[0]
base = base[base.index('>') + 1: base.index('<rect x="250" y="84"')]   # the body, wheels, screen, knobs, faders, buttons, keys
base = re.sub(r'<text[^>]*>(REH|STAGE)</text>', '', base)
assert base.count('ece8e2') == 22

E = html.escape


def L(en, es):
    return f'<span lang="en">{en}</span><span lang="es">{es}</span>'


G = 'G'   # marks a global knob
FX = ('FX', '#5696ff', ['VOLUME*', 'REV TYPE*', 'REV LEVEL', 'DLY TYPE*', 'DLY TIME*', 'DLY LEVEL', 'DRIVE', 'INSERT'])

# pad: (name, colour, en, es). Names and colours: yei_panels_*.c .pad; texts: the manual / the panels' comments.
COMMON3 = lambda pages, rng_en, rng_es: [
    ('KNOBS', None, f'pages: {pages} → PADS', f'páginas: {pages} → PADS'),
    ('RANGE', None, rng_en, rng_es),
    ('MANUAL', None, 'ADSR from where the faders stand', 'ADSR desde donde están los faders'),
]
SYNTH = ('SYNTH', 'SYNTH', 'next synth (J-106 → … → J-C80 → USER)', 'sinte siguiente (J-106 → … → J-C80 → USER)')
GLIDE = lambda c, k: ('GLIDE', c, f'glide on / off (the time on {k} is kept)', f'glide sí / no (el tiempo en {k} se guarda)')
LWAVE = lambda c: ('LFO WAVE', c, 'SINE → SAW → SQUARE → S&amp;H', 'SINE → SAW → SQUARE → S&amp;H')
R4 = ("32' → 16' → 8' → 4'", "32' → 16' → 8' → 4'")

SYN = [
    dict(
        id='j106', name='J-106', col='#4fa3d9', img='../img/j106_vcf.png',
        tag_en="An 80s six-voice poly with its chorus", tag_es="Un polifónico de seis voces de los 80, con su chorus",
        groups_en='Presets <b>1–256</b>: a 1984 six-voice poly\'s factory sounds, its 1982 sibling\'s, then INIT · MIDI 129–256: CC 0 = 1 first',
        groups_es='Presets <b>1–256</b>: los de fábrica de un polifónico de seis voces de 1984, de su hermano de 1982 e INIT · MIDI 129–256: CC 0 = 1',
        pages=[('VCF', '#ff7a45', ['FREQ', 'RES', 'ENV', 'KYBD', 'VCF LFO', 'HPF', 'LFO RATE', 'LFO DELAY']),
               ('DCO', '#ff4848', ['DCO LFO', 'PWM', 'SUB', 'NOISE', 'VCA LEVEL', 'PORTA', 'TUNE*', '—']), FX],
        pads=COMMON3('VCF → DCO → FX', "16' → 8' → 4'", "16' → 8' → 4'") + [
            ('PULSE', '#2878ff', 'pulse wave on / off', 'onda pulso sí / no'),
            ('SAW', '#2878ff', 'sawtooth on / off', 'diente de sierra sí / no'),
            ('PWM', '#2878ff', 'LFO (lit) / MAN: K2 of DCO sets the width', 'LFO (encendido) / MAN: K2 de DCO fija el ancho'),
            ('ENV +/-', '#ff500a', 'filter envelope polarity: + lit, − dim', 'polaridad de la envolvente del filtro: + encendido, − tenue'),
            ('VCA', '#3cdc3c', 'ENV (lit) / GATE (dim)', 'ENV (encendido) / GATE (tenue)'),
            ('CHORUS OFF', '#00c8aa', 'chorus off', 'chorus apagado'),
            ('CHORUS I', '#00c8aa', 'chorus I', 'chorus I'),
            ('CHORUS II', '#00c8aa', 'chorus II', 'chorus II'),
            ('CHORUS I+II', '#00c8aa', 'chorus I+II', 'chorus I+II'),
            ('LFO TRIG', '#ffa000', 'LFO: NOTE (dim) / FREE (lit)', 'LFO: NOTE (tenue) / FREE (encendido)'),
            GLIDE('#2878ff', 'PORTA'),
            ('UNISON', '#2878ff', 'POLY ↔ UNISON', 'POLY ↔ UNISON'),
            SYNTH],
        sys='#9646ff', first3=['#2878ff', '#2878ff', '#9646ff'], hapr=['#9646ff'] * 3,
        seq_en='chorus OFF → I → II → I+II · hold: OFF', seq_es='chorus OFF → I → II → I+II · mantener: OFF',
        play_en='next arpeggio mode · hold: ARP OFF', play_es='siguiente modo del arpegio · mantener: ARP OFF',
    ),
    dict(
        id='jmono', name='J-MINI', col='#4fae7c', img='../img/jmono.png',
        tag_en='A classic three-oscillator mono synth, 24 dB ladder filter', tag_es='Un monofónico clásico de tres osciladores, filtro escalera de 24 dB',
        groups_en='Presets <b>1–24</b> · always mono: legato or retriggered',
        groups_es='Presets <b>1–24</b> · siempre mono: legato o redisparado',
        pages=[('OSC', '#f4c27a', ['OSC 2 WAVE', 'LFO DELAY', 'PULSE WIDTH', 'DETUNE', 'OSC 2 LEVEL', 'OSC 3 LEVEL', 'GLIDE', 'MIXER DRIVE']),
               ('FILTER', '#ff8c3a', ['CUTOFF', 'EMPHASIS', 'CONTOUR ±', 'LFO > FILTER', 'LFO RATE', 'LFO > PITCH', 'TUNE*', 'LEVEL']), FX],
        pads=COMMON3('OSC → FILTER → FX', *R4) + [
            ('SAW', '#f4c27a', 'OSC 1 wave: saw', 'onda de OSC 1: sierra'),
            ('TRI', '#f4c27a', 'OSC 1 wave: triangle', 'onda de OSC 1: triángulo'),
            ('SQR', '#f4c27a', 'OSC 1 wave: square', 'onda de OSC 1: cuadrada'),
            ('PULSE', '#f4c27a', 'OSC 1 wave: pulse', 'onda de OSC 1: pulso'),
            ('GLIDE', '#c98a4b', 'glide on / off (the time is kept)', 'glide sí / no (el tiempo se guarda)'),
            ('OSC 2 +7', '#c98a4b', 'OSC 2 a fifth up · tap the lit one again: unison', 'OSC 2 una quinta arriba · toca de nuevo el encendido: unísono'),
            ('OSC 2 +12', '#c98a4b', 'OSC 2 an octave up (again: unison)', 'OSC 2 una octava arriba (de nuevo: unísono)'),
            ('OSC 2 -12', '#c98a4b', 'OSC 2 an octave down (again: unison)', 'OSC 2 una octava abajo (de nuevo: unísono)'),
            ('LEGATO', '#c98a4b', 'on: legato · off: every note retriggers', 'sí: legato · no: cada nota redispara'),
            ('LFO TRIG', '#ffb020', 'LFO: NOTE (dim) / FREE (lit)', 'LFO: NOTE (tenue) / FREE (encendido)'),
            ('OSC 3', '#c98a4b', 'OSC 3 on / off (its level on K6 is kept)', 'OSC 3 sí / no (su nivel en K6 se guarda)'),
            LWAVE('#ffb020'),
            SYNTH],
        first3=['#ff8c3a', '#c98a4b', '#7a4a2a'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: glide the other way (a portamento pedal)', seq_es='mantener: glide al revés (como un pedal de portamento)',
        play_en='hold: vibrato', play_es='mantener: vibrato',
    ),
    dict(
        id='jfive', name='J-PRO', col='#d9b13f', img='../img/jfive.png',
        tag_en='A classic five-voice poly with two oscillators and POLY MOD', tag_es='Un polifónico clásico de cinco voces, dos osciladores y POLY MOD',
        groups_en='Presets <b>1–24</b> · UNISON: SEQ PLAY, its spread: UNI DETUNE', groups_es='Presets <b>1–24</b> · UNISON: SEQ PLAY, su apertura: UNI DETUNE',
        pages=[('OSC', '#f2c94c', ['LFO DELAY', 'UNI DETUNE', 'OSC B TUNE', 'OSC B LEVEL', 'PULSE WIDTH', 'GLIDE', 'TUNE*', 'LEVEL']),
               ('MOD+FLT', '#ff9a52', ['CUTOFF', 'RESONANCE', 'FILTER ENV ±', 'POLY MOD', 'LFO > AMP', 'LFO RATE', 'LFO > PITCH', 'LFO > FILTER']), FX],
        pads=COMMON3('OSC → MOD+FLT → FX', *R4) + [
            ('A SAW', '#f2c94c', 'OSC A wave: saw', 'onda de OSC A: sierra'),
            ('A PULSE', '#f2c94c', 'OSC A wave: pulse', 'onda de OSC A: pulso'),
            ('SYNC', '#f2c94c', 'A synced to B', 'A sincronizado a B'),
            ('B SAW', '#e0b24a', 'OSC B wave: saw', 'onda de OSC B: sierra'),
            ('B TRI', '#e0b24a', 'OSC B wave: triangle', 'onda de OSC B: triángulo'),
            ('B PULSE', '#e0b24a', 'OSC B wave: pulse', 'onda de OSC B: pulso'),
            ('B LO FREQ', '#e0b24a', 'B becomes a slow LFO for POLY MOD (not heard)', 'B pasa a ser un LFO lento para POLY MOD (no suena)'),
            ('PM>FREQ', '#ff9a52', "POLY MOD to A's pitch · again: source ENV ↔ B", 'POLY MOD a la afinación de A · de nuevo: fuente ENV ↔ B'),
            ('PM>PW', '#ff9a52', "POLY MOD to A's pulse width · again: ENV ↔ B", 'POLY MOD al ancho de pulso de A · de nuevo: ENV ↔ B'),
            ('PM>FILT', '#ff9a52', 'B to the filter · again: ALL', 'B al filtro · de nuevo: ALL'),
            GLIDE('#f2c94c', 'K6'),
            LWAVE('#ff9a52'),
            SYNTH],
        first3=['#ff9a52', '#b8902f', '#b8902f'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: vibrato', seq_es='mantener: vibrato',
        play_en='UNISON on / off', play_es='UNISON sí / no',
    ),
    dict(
        id='j80', name='J-C80', col='#a96bbb', img='../img/j80_layers.png',
        tag_en='A dual-layer poly: two layers per voice, BRILLIANCE and touch', tag_es='Un polifónico de dos capas: dos capas por voz, BRILLIANCE y presión',
        groups_en='Presets <b>1–24</b> · each layer: high-pass + resonant low-pass',
        groups_es='Presets <b>1–24</b> · cada capa: pasa-altos + pasa-bajos resonante',
        pages=[('LAYERS', '#c8486a', ['CHORUS', 'LFO DELAY', 'DETUNE II ±', 'BALANCE', 'PULSE WIDTH', 'PWM', 'TREMOLO', 'GLIDE']),
               ('FILTER', '#f08a5d', ['BRILLIANCE', 'RESONANCE', 'HPF', 'INITIAL LVL ±', 'ATTACK LVL ±', 'LFO RATE', 'LFO > PITCH', 'LFO > FILTER']), FX],
        pads=COMMON3('LAYERS → FILTER → FX', *R4) + [
            ('I SAW', '#c8486a', 'layer I: saw on / off', 'capa I: sierra sí / no'),
            ('I PULSE', '#c8486a', 'layer I: pulse on / off', 'capa I: pulso sí / no'),
            ('I SINE', '#c8486a', 'layer I: sine on / off (one wave always stays on)', 'capa I: seno sí / no (siempre queda una onda)'),
            ('II SAW', '#c8486a', 'layer II: saw on / off', 'capa II: sierra sí / no'),
            ('II PULSE', '#c8486a', 'layer II: pulse on / off', 'capa II: pulso sí / no'),
            ('II SINE', '#c8486a', 'layer II: sine on / off', 'capa II: seno sí / no'),
            ('UNISON', '#e0526e', 'POLY ↔ UNISON', 'POLY ↔ UNISON'),
            ('CHORUS', '#e0526e', 'chorus on / off (the amount on K1 is kept)', 'chorus sí / no (la cantidad en K1 se guarda)'),
            ('MONO', '#e0526e', 'POLY ↔ LEGATO', 'POLY ↔ LEGATO'),
            ('LFO TRIG', '#f08a5d', 'LFO: NOTE (dim) / FREE (lit)', 'LFO: NOTE (tenue) / FREE (encendido)'),
            GLIDE('#c8486a', 'K8'),
            LWAVE('#f08a5d'),
            SYNTH],
        first3=['#f08a5d', '#8b1e3f', '#8b1e3f'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: TOUCH, full pressure (filter opens, vibrato)', seq_es='mantener: TOUCH, presión máxima (abre el filtro, vibrato)',
        play_en='swap the balance, I ↔ II', play_es='invierte el balance, I ↔ II',
    ),
    dict(
        id='jcombo', name='J-FISA', col='#de5a3a', img='../img/jcombo.png',
        tag_en='A 60s transistor combo organ', tag_es='Un órgano combo a transistores de los 60',
        groups_en='Presets <b>1–24</b> · the eight registrations: pads 8–15',
        groups_es='Presets <b>1–24</b> · los ocho registros: pads 8–15',
        pages=[('VOICES', '#ff6b5a', ['SPREAD', "SUB 16' ±", "BODY 8' 4' ±", 'TOP ±', 'PERCUSSION', 'KEY CLICK', 'DRIVE', 'LEVEL']),
               ('VIBRATO', '#ffd34d', ['VIB DEPTH', 'VIB RATE', '—', 'VIB DELAY', 'CHORUS', 'REVERB', 'TREMOLO', 'GLIDE']), FX],
        pads=COMMON3('VOICES → VIBRATO → FX', *R4) + [
            ('VIB ON', '#ffd34d', 'vibrato on / off (depth kept; rate: VIBRATO K2)', 'vibrato sí / no (profundidad guardada; velocidad: VIBRATO K2)'),
            ('PERC', '#ff6b5a', 'percussion on / off', 'percusión sí / no'),
            ('ROTARY', '#ff6b5a', 'OFF → SLOW → FAST', 'OFF → SLOW → FAST'),
            ('BASS', '#ff6b5a', 'bass manual: an octave down, mono legato · again: back', 'manual de bajos: una octava abajo, mono legato · de nuevo: vuelve'),
            ('SOLO', '#e8d9b5', 'registration SOLO', 'registro SOLO'),
            ('GARAGE', '#e8d9b5', 'registration GARAGE', 'registro GARAGE'),
            ('SKA', '#e8d9b5', 'registration SKA', 'registro SKA'),
            ('SURF', '#e8d9b5', 'registration SURF', 'registro SURF'),
            ('PSYCH', '#e8d9b5', 'registration PSYCH', 'registro PSYCH'),
            ('BRIGHT', '#e8d9b5', 'registration BRIGHT', 'registro BRIGHT'),
            ('DEEP', '#e8d9b5', "registration DEEP (16' and 8')", "registro DEEP (16' y 8')"),
            ('MELLOW', '#e8d9b5', 'registration MELLOW', 'registro MELLOW'),
            SYNTH],
        first3=['#ff6b5a', '#d62828', '#d62828'], hapr=None,
        note_en='A registration pad puts SUB, BODY and TOP back to 0. No LFO TRIG pad.',
        note_es='Un pad de registro deja SUB, BODY y TOP en 0. No hay pad LFO TRIG.',
        seq_en='hold: ROTARY FAST while held', seq_es='mantener: ROTARY FAST mientras se mantiene',
        play_en='ROTARY SLOW ↔ FAST', play_es='ROTARY SLOW ↔ FAST',
    ),
]
SYN = [SYN[i] for i in (0, 1, 2, 4, 3)]
assert all(len(x['pads']) == 16 for x in SYN)   # the unit's synth order: J-106 J-MINI J-PRO J-FISA J-C80


def pad_colours(s):
    cols = []
    for i, p in enumerate(s['pads']):
        c = s['col'] if p[1] == 'SYNTH' else p[1]
        if i < 3:
            c = s['first3'][i]
        elif c is None:
            c = s.get('sys') or '#8c5ad8'
        cols.append(c)
    return cols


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


HOT = {'PATCH', 'BT', 'SEQ', 'SEQ PLAY', 'SEQ REC', 'ARP', 'HOLD', 'FX', 'SCALE', 'GLOBE'}
RIGHT = [['ARP', 'HOLD', 'SCALE', 'CHORD', 'GLOBE', 'BT'], ['PATCH', 'PARA', 'FX', 'SEQ', 'SEQ PLAY', 'SEQ REC']]
LEFT = [['KNOB BANK', 'FADER BANK'], ['&lt;', '&gt;'], ['OCT−', 'OCT+']]


def drawing(s):
    o = ['<svg class="dev" viewBox="-12 -12 1064 408" role="img" xmlns="http://www.w3.org/2000/svg" '
         'xmlns:xlink="http://www.w3.org/1999/xlink">']
    o.append(f'<title>M-VAVE SMK-37 Pro / Elite: {s["name"]}</title>')
    o.append(base)
    # the screen: the synth's own capture
    o.append(f'<image href="{s["img"]}" x="121" y="25" width="110" height="110" preserveAspectRatio="xMidYMid slice"/>')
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
    if n == '—':
        return '<td class="none">—</td>'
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
                    f'<td>{L(p[2], p[3])}</td></tr>')
    a = '<table class="pads">' + ''.join(rows[:8]) + '</table>'
    b = '<table class="pads">' + ''.join(rows[8:]) + '</table>'
    return a + b


def sheet(s, n):
    note = ''
    if s.get('note_en'):
        note = f'<p class="pnote">{L(s["note_en"], s["note_es"])}</p>'
    return f'''
<section class="sheet" id="{s["id"]}" style="--c:{s["col"]}">
  <header class="sh">
    <div class="ttl"><h1>{s["name"]}</h1><p class="tagl">{L(s["tag_en"], s["tag_es"])}</p></div>
    <div class="meta"><b>LIVEnPERF</b> Yei Edition<br>{L("Control sheet", "Hoja de controles")} · {n}/5 · <span class="beta">{L("beta v0.3", "beta v0.3")}</span></div>
  </header>
  <div class="row1">
    <figure class="drw">{drawing(s)}
      <figcaption><b>M-VAVE SMK-37 Pro / Elite</b> · {L("schematic; the screen shows this synth", "esquema; la pantalla muestra este sinte")} · {L("amber outline: buttons with a Yei function", "borde ámbar: botones con función en Yei")}</figcaption>
    </figure>
    <aside class="box presets">
      <h2>{L("Presets", "Presets")}</h2>
      <p class="grp">{L(s["groups_en"], s["groups_es"])}</p>
      <dl>
        <dt>&lt; / &gt;</dt><dd>{L("previous / next preset of this synth · held: previous / next synth", "preset anterior / siguiente de este sinte · mantener: otro sinte")}</dd>
        <dt>PATCH</dt><dd>{L("tap: top row a <b>page</b> of 8, bottom row the <b>preset</b>; OCT− / OCT+: 64 back / on", "toca: arriba una <b>página</b> de 8, abajo el <b>preset</b>; OCT− / OCT+: 64 atrás / adelante")}</dd>
        <dt>{L("pad 16", "pad 16")}</dt><dd>{L("SYNTH: next synth · not saved: tap twice", "SYNTH: sinte siguiente · sin guardar: toca dos veces")}</dd>
      </dl>
      <h2>{L("Save", "Guardar")}</h2>
      <dl>
        <dt>BT</dt><dd>{L("tap: save over this preset (SAVED, then the EDITED tag). <b>*</b> after the name = changed, not saved", "toca: guarda sobre este preset (SAVED, luego la etiqueta EDITED). <b>*</b> tras el nombre = cambiado, sin guardar")}</dd>
        <dt>{L("BT hold 2 s", "BT 2 s")}</dt><dd>{L("WRITE as a USER sound: top = page, bottom = slot. USED: tap again. BT or PATCH cancels", "WRITE como sonido USER: arriba página, abajo lugar. USED: toca otra vez. BT o PATCH cancela")}</dd>
        <dt>{L("SEQ REC hold 2 s", "SEQ REC 2 s")}</dt><dd>{L("this preset back to factory", "este preset vuelve a fábrica")}</dd>
        <dt>MENU</dt><dd>{L("(hold PATCH) SYSTEM → RESTORE ALL: all to factory (OCT+ yes, OCT− no)", "(mantén PATCH) SYSTEM → RESTORE ALL: todo a fábrica (OCT+ sí, OCT− no)")}</dd>
      </dl>
    </aside>
  </div>
  <div class="row2">
    <h2>{L("Knobs · 3 pages", "Perillas · 3 páginas")} <small>{L("pad 1 KNOBS or KNOB BANK changes the page; a 4th page, PADS, shows the pads · values 0.0–10.0 · ± = centre is 0 · <span class=gk>G</span> = global: belongs to the keyboard, not saved with the preset", "pad 1 KNOBS o KNOB BANK cambia la página; una 4.ª página, PADS, muestra los pads · valores 0.0–10.0 · ± = el centro es 0 · <span class=gk>G</span> = global: es del teclado, no se guarda en el preset")}</small></h2>
    {knobs(s)}
  </div>
  <div class="row3">
    <div class="padbox">
      <h2>{L("Pads", "Pads")} <small>{L("lit = on, dim = off · top row 1–8, bottom row 9–16 · 1–3 and 16 the same on every synth", "encendido = sí, tenue = no · fila de arriba 1–8, de abajo 9–16 · 1–3 y 16 iguales en todos los sintes")}</small></h2>
      <div class="padcols">{pads(s)}</div>
      {note}
    </div>
    <aside class="box btns">
      <h2>{L("Buttons", "Botones")}</h2>
      <dl>
        <dt>SEQ</dt><dd>{L(s["seq_en"], s["seq_es"])}</dd>
        <dt>SEQ PLAY</dt><dd>{L(s["play_en"], s["play_es"])}</dd>
        <dt>F1–F4</dt><dd>{L("A D S R; acts once it reaches the value (▲ ▼)", "A D S R; actúa al llegar al valor (▲ ▼)")}</dd>
        <dt>FADER BANK</dt><dd>{L("ENV ↔ FX (VOLUME, REV, DLY, DRIVE)", "ENV ↔ FX (VOLUME, REV, DLY, DRIVE)")}</dd>
        <dt>ARP</dt><dd>{L("on / off · held 0.6 s: settings", "sí / no · mantener 0,6 s: ajustes")}</dd>
        <dt>HOLD</dt><dd>{L("(NOTE REPEAT) holds the notes", "(NOTE REPEAT) sostiene las notas")}</dd>
        <dt>OCT− / OCT+</dt><dd>{L("octave · HOLD on: the held chord", "octava · con HOLD: el acorde")}</dd>
        <dt>FX · SCALE</dt><dd>{L("settings; PATCH back · GLOBE + D4: MIDI LEARN", "ajustes; PATCH vuelve · GLOBE + D4: MIDI LEARN")}</dd>
        <dt>{L("Wheels", "Ruedas")}</dt><dd>{L("PITCH: bend · MOD: vibrato", "PITCH: bend · MOD: vibrato")}</dd>
        <dt>VELO</dt><dd>{L("MENU → VELO: CURVE, MIN, MAX", "MENU → VELO: CURVE, MIN, MAX")}</dd>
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
.row1{display:grid;grid-template-columns:186mm 1fr;gap:4mm;align-items:start}
figure{margin:0}
svg.dev{display:block;width:186mm;height:auto}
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
.row3{display:grid;grid-template-columns:1fr 84mm;gap:4mm;min-height:0}
.padcols{display:grid;grid-template-columns:1fr 1fr;gap:3mm}
.pads{font-size:7.9pt;line-height:1.22}
.pads td{border-bottom:1px solid var(--line);padding:.95mm 1mm;vertical-align:top}
.pads td.n{width:5mm;color:var(--mute);text-align:right;font-weight:600}
.pads td.pn{width:24mm;font-weight:700;white-space:nowrap}
.pads i{display:inline-block;width:1.8mm;height:1.8mm;border-radius:.4mm;margin-right:1.2mm}
.pnote{font-size:7.6pt;color:var(--mute);margin:1.2mm 0 0}
.btns dl{font-size:7.9pt;gap:1mm 2.2mm}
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
<meta name="description" content="One printable control sheet per synth of LIVEnPERF Yei Edition for the M-VAVE SMK-37 Pro and Elite: J-106, J-MINI, J-PRO, J-FISA and J-C80. Beta.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=Big+Shoulders+Display:wght@700;900&family=IBM+Plex+Sans:wght@400;500;600;700&family=VT323&display=swap" rel="stylesheet">
<!-- Version 0.3 (beta). Built from firmware 0.3, 85179ed (yei/README.md, yei/CHANGELOG.md, yei/firmware/src/yei_panels_*.c, jr106.c). Print: A4 landscape, background graphics on. -->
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
