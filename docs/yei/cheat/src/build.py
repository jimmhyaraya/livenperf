#!/usr/bin/env python3
"""Builds docs/yei/cheat/index.html: one landscape control sheet per Yei synth, EN + ES in one file.
Sources: yei/firmware/src/yei_panels_*.c and yei/README.md on origin/yei (39c44ef6), docs/yei/manual/index.html.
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
    ('KNOBS', None, f'knob page: {pages}', f'página de perillas: {pages}'),
    ('RANGE', None, rng_en, rng_es),
    ('GROUP', None, 'same bank and number in the next group', 'mismo banco y número en el grupo siguiente'),
]
HOLD = ('HOLD', None, 'arpeggiator hold', 'hold del arpegiador')
ARP = ('ARP', None, 'arpeggiator on / off', 'arpegiador sí / no')
MAN = ('MANUAL', None, 'ADSR from where the faders stand', 'ADSR desde donde están los faders')
R4 = ("32' → 16' → 8' → 4'", "32' → 16' → 8' → 4'")

SYN = [
    dict(
        id='j106', name='J-106', col='#4fa3d9', img='../img/j106_vcf.png',
        tag_en="An 80s six-voice poly with its chorus", tag_es="Un polifónico de seis voces de los 80, con su chorus",
        groups_en='Groups <b>A, B</b>: the factory sounds of a 1984 six-voice poly · <b>C, D</b>: its 1982 sibling\'s, then INIT sounds',
        groups_es='Grupos <b>A, B</b>: los sonidos de fábrica de un polifónico de seis voces de 1984 · <b>C, D</b>: los de su hermano de 1982, y sonidos INIT',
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
            HOLD, ARP, MAN],
        sys='#9646ff', first3=['#2878ff', '#2878ff', '#9646ff'], hapr=['#9646ff'] * 3,
        seq_en='chorus OFF → I → II → I+II · hold: OFF', seq_es='chorus OFF → I → II → I+II · mantener: OFF',
        play_en='next arpeggio mode · hold: ARP OFF', play_es='siguiente modo del arpegio · mantener: ARP OFF',
    ),
    dict(
        id='jmono', name='J-MONO', col='#c98a4b', img='../img/jmono.png',
        tag_en='A classic three-oscillator mono synth, 24 dB ladder filter', tag_es='Un monofónico clásico de tres osciladores, filtro escalera de 24 dB',
        groups_en='Group <b>M</b>: 24 presets, banks 1–3 · always mono: legato or retriggered',
        groups_es='Grupo <b>M</b>: 24 presets, bancos 1–3 · siempre mono: legato o redisparado',
        pages=[('OSC', '#f4c27a', ['OSC 1 WAVE', 'OSC 2 WAVE', 'PULSE WIDTH', 'DETUNE', 'OSC 2 LEVEL', 'OSC 3 LEVEL', 'GLIDE', 'MIXER DRIVE']),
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
            HOLD, ARP, MAN],
        first3=['#ff8c3a', '#c98a4b', '#7a4a2a'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: glide the other way (a portamento pedal)', seq_es='mantener: glide al revés (como un pedal de portamento)',
        play_en='hold: vibrato', play_es='mantener: vibrato',
    ),
    dict(
        id='jfive', name='J-FIVE', col='#d9b13f', img='../img/jfive.png',
        tag_en='A classic five-voice poly with two oscillators and POLY MOD', tag_es='Un polifónico clásico de cinco voces, dos osciladores y POLY MOD',
        groups_en='Group <b>P</b>: 24 presets, banks 1–3', groups_es='Grupo <b>P</b>: 24 presets, bancos 1–3',
        pages=[('OSC', '#f2c94c', ['OSC A WAVE', 'OSC B WAVE', 'OSC B TUNE', 'OSC B LEVEL', 'PULSE WIDTH', 'GLIDE', 'TUNE*', 'LEVEL']),
               ('MOD+FLT', '#ff9a52', ['CUTOFF', 'RESONANCE', 'FILTER ENV ±', 'POLY MOD', 'PM DEST', 'LFO RATE', 'LFO > PITCH', 'LFO > FILTER']), FX],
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
            HOLD, ARP, MAN],
        first3=['#ff9a52', '#b8902f', '#b8902f'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: vibrato', seq_es='mantener: vibrato',
        play_en='UNISON on / off', play_es='UNISON sí / no',
    ),
    dict(
        id='j80', name='J-80', col='#c0504d', img='../img/j80_layers.png',
        tag_en='A dual-layer poly: two layers per voice, BRILLIANCE and touch', tag_es='Un polifónico de dos capas: dos capas por voz, BRILLIANCE y presión',
        groups_en='Group <b>E</b>: 24 presets, banks 1–3 · each layer: high-pass + resonant low-pass',
        groups_es='Grupo <b>E</b>: 24 presets, bancos 1–3 · cada capa: pasa-altos + pasa-bajos resonante',
        pages=[('LAYERS', '#c8486a', ['LAYER I WAVE', 'LAYER II WAV', 'DETUNE II ±', 'BALANCE', 'PULSE WIDTH', 'PWM', 'TREMOLO', 'GLIDE']),
               ('FILTER', '#f08a5d', ['BRILLIANCE', 'RESONANCE', 'HPF', 'INITIAL LVL ±', 'ATTACK LVL ±', 'LFO RATE', 'LFO > PITCH', 'LFO > FILTER']), FX],
        pads=COMMON3('LAYERS → FILTER → FX', *R4) + [
            ('I SAW', '#c8486a', 'layer I: saw on / off', 'capa I: sierra sí / no'),
            ('I PULSE', '#c8486a', 'layer I: pulse on / off', 'capa I: pulso sí / no'),
            ('I SINE', '#c8486a', 'layer I: sine on / off (one wave always stays on)', 'capa I: seno sí / no (siempre queda una onda)'),
            ('II SAW', '#c8486a', 'layer II: saw on / off', 'capa II: sierra sí / no'),
            ('II PULSE', '#c8486a', 'layer II: pulse on / off', 'capa II: pulso sí / no'),
            ('II SINE', '#c8486a', 'layer II: sine on / off', 'capa II: seno sí / no'),
            ('LAYER I', '#e0526e', 'hear layer I only', 'suena solo la capa I'),
            ('LAYER II', '#e0526e', 'hear layer II only', 'suena solo la capa II'),
            ('I+II', '#e0526e', 'hear both layers', 'suenan las dos capas'),
            ('LFO WAVE', '#f08a5d', 'SINE → SAW → SQUARE → S&amp;H', 'SINE → SAW → SQUARE → S&amp;H'),
            HOLD, ARP, MAN],
        first3=['#f08a5d', '#8b1e3f', '#8b1e3f'], hapr=['#8c5ad8'] * 3,
        seq_en='hold: TOUCH, full pressure (filter opens, vibrato)', seq_es='mantener: TOUCH, presión máxima (abre el filtro, vibrato)',
        play_en='swap the balance, I ↔ II', play_es='invierte el balance, I ↔ II',
    ),
    dict(
        id='jcombo', name='J-COMBO', col='#5fae7a', img='../img/jcombo.png',
        tag_en='A 60s transistor combo organ', tag_es='Un órgano combo a transistores de los 60',
        groups_en='Group <b>O</b>: 24 presets, banks 1–3 · registrations MELLOW and SOLO: on K1 only',
        groups_es='Grupo <b>O</b>: 24 presets, bancos 1–3 · registros MELLOW y SOLO: solo en K1',
        pages=[('VOICES', '#ff6b5a', ['REGISTRATION', "SUB 16' ±", "BODY 8' 4' ±", 'TOP ±', 'PERCUSSION', 'KEY CLICK', 'DRIVE', 'LEVEL']),
               ('VIBRATO', '#ffd34d', ['VIB DEPTH', 'VIB RATE', 'ROTARY', 'VIB DELAY', 'CHORUS', 'REVERB', 'TREMOLO', 'GLIDE']), FX],
        pads=COMMON3('VOICES → VIBRATO → FX', *R4) + [
            ('VIB ON', '#ffd34d', 'vibrato on / off (the depth is kept)', 'vibrato sí / no (la profundidad se guarda)'),
            ('VIB FAST', '#ffd34d', 'vibrato slow / fast', 'vibrato lento / rápido'),
            ('PERC', '#ff6b5a', 'percussion on / off', 'percusión sí / no'),
            ('ROTARY', '#ff6b5a', 'OFF → SLOW → FAST', 'OFF → SLOW → FAST'),
            ('BASS', '#ff6b5a', 'bass manual: an octave down, mono legato · again: back', 'manual de bajos: una octava abajo, mono legato · de nuevo: vuelve'),
            ('GARAGE', '#e8d9b5', 'registration GARAGE', 'registro GARAGE'),
            ('SKA', '#e8d9b5', 'registration SKA', 'registro SKA'),
            ('SURF', '#e8d9b5', 'registration SURF', 'registro SURF'),
            ('PSYCH', '#e8d9b5', 'registration PSYCH', 'registro PSYCH'),
            ('BRIGHT', '#e8d9b5', 'registration BRIGHT', 'registro BRIGHT'),
            ('HOLD', '#8c5ad8', 'arpeggiator hold', 'hold del arpegiador'),
            ('ARP', '#8c5ad8', 'arpeggiator on / off', 'arpegiador sí / no'),
            ('DEEP', '#e8d9b5', "registration DEEP (16' and 8')", "registro DEEP (16' y 8')")],
        first3=['#ff6b5a', '#d62828', '#d62828'], hapr=None,
        note_en='A registration pad puts SUB, BODY and TOP back to 0. No LFO TRIG and no MANUAL pad.',
        note_es='Un pad de registro deja SUB, BODY y TOP en 0. No hay pad LFO TRIG ni MANUAL.',
        seq_en='hold: ROTARY FAST while held', seq_es='mantener: ROTARY FAST mientras se mantiene',
        play_en='ROTARY SLOW ↔ FAST', play_es='ROTARY SLOW ↔ FAST',
    ),
]


def pad_colours(s):
    cols = []
    for i, p in enumerate(s['pads']):
        c = p[1]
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


HOT = {'PATCH', 'BT', 'SEQ', 'SEQ PLAY', 'SEQ REC', 'ARP', 'FX'}
RIGHT = [['ARP', 'NOTE REP.', 'SCALE', 'CHORD', 'GLOBE', 'BT'], ['PATCH', 'PARA', 'FX', 'SEQ', 'SEQ PLAY', 'SEQ REC']]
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
    if s['id'] == 'jcombo':
        note += ('<!-- PENDING: the manual draft (docs/yei/manual) lists J-COMBO pads 9-14 as registrations, 15 HOLD, 16 ARP; '
                 'this sheet follows the firmware (yei/README.md, yei_panels_combo.c @39c44ef6): 9-13 GARAGE..BRIGHT, 14 HOLD, 15 ARP, 16 DEEP -->')
    return f'''
<section class="sheet" id="{s["id"]}" style="--c:{s["col"]}">
  <header class="sh">
    <div class="ttl"><h1>{s["name"]}</h1><p class="tagl">{L(s["tag_en"], s["tag_es"])}</p></div>
    <div class="meta"><b>LIVEnPERF</b> Yei Edition<br>{L("Control sheet", "Hoja de controles")} · {n}/5 · <span class="beta">{L("beta v0.1", "beta v0.1")}</span><!-- PENDING: version label for the sheets (README says beta v0.1) --></div>
  </header>
  <div class="row1">
    <figure class="drw">{drawing(s)}
      <figcaption><b>M-VAVE SMK-37 Pro / Elite</b> · {L("schematic; the screen shows this synth", "esquema; la pantalla muestra este sinte")} · {L("amber outline: buttons with a Yei function", "borde ámbar: botones con función en Yei")}</figcaption>
    </figure>
    <aside class="box presets">
      <h2>{L("Presets", "Presets")}</h2>
      <p class="grp">{L(s["groups_en"], s["groups_es"])}</p>
      <dl>
        <dt>&lt; / &gt;</dt><dd>{L("previous / next preset, through every group", "preset anterior / siguiente, por todos los grupos")}</dd>
        <dt>PATCH</dt><dd>{L("tap: the pads pick a preset. Top row = <b>bank</b> 1–8, bottom row = <b>number</b> 1–8; OCT− / OCT+ = <b>group</b>. Tap PATCH again for the switches", "toca: los pads eligen un preset. Fila de arriba = <b>banco</b> 1–8, fila de abajo = <b>número</b> 1–8; OCT− / OCT+ = <b>grupo</b>. Toca PATCH de nuevo para volver a los interruptores")}</dd>
        <dt>{L("pad 3", "pad 3")}</dt><dd>{L("GROUP: same bank and number, next group (A B C D M P O E U)", "GROUP: mismo banco y número, grupo siguiente (A B C D M P O E U)")}</dd>
      </dl>
      <h2>{L("Save", "Guardar")}</h2>
      <dl>
        <dt>BT</dt><dd>{L("tap: save over this preset (SAVED, then the EDITED tag). <b>*</b> after the name = changed, not saved", "toca: guarda sobre este preset (SAVED, luego la etiqueta EDITED). <b>*</b> tras el nombre = cambiado, sin guardar")}</dd>
        <dt>{L("BT hold 2 s", "BT 2 s")}</dt><dd>{L("WRITE as a new sound: top pads 1–4 = U bank, bottom = number. USED: tap again to replace. BT or PATCH cancels", "WRITE como sonido nuevo: pads de arriba 1–4 = banco U, abajo = número. USED: toca otra vez para reemplazar. BT o PATCH cancela")}</dd>
        <dt>{L("SEQ REC hold 2 s", "SEQ REC 2 s")}</dt><dd>{L("this preset back to factory", "este preset vuelve a fábrica")}</dd>
        <dt>{L("PATCH hold", "PATCH mantener")}</dt><dd>{L("menu → SYSTEM → RESTORE ALL (OCT+ yes, OCT− no)", "menú → SYSTEM → RESTORE ALL (OCT+ sí, OCT− no)")}</dd>
      </dl>
    </aside>
  </div>
  <div class="row2">
    <h2>{L("Knobs · 3 pages", "Perillas · 3 páginas")} <small>{L("pad 1 KNOBS or KNOB BANK changes the page · values 0.0–10.0 · ± = centre is 0 · <span class=gk>G</span> = global: belongs to the keyboard, not saved with the preset", "pad 1 KNOBS o KNOB BANK cambia la página · valores 0.0–10.0 · ± = el centro es 0 · <span class=gk>G</span> = global: es del teclado, no se guarda en el preset")}</small></h2>
    {knobs(s)}
  </div>
  <div class="row3">
    <div class="padbox">
      <h2>{L("Pads", "Pads")} <small>{L("lit = on, dim = off · top row 1–8, bottom row 9–16", "encendido = sí, tenue = no · fila de arriba 1–8, de abajo 9–16")}</small></h2>
      <div class="padcols">{pads(s)}</div>
      {note}
    </div>
    <aside class="box btns">
      <h2>{L("Buttons", "Botones")}</h2>
      <dl>
        <dt>SEQ</dt><dd>{L(s["seq_en"], s["seq_es"])}</dd>
        <dt>SEQ PLAY</dt><dd>{L(s["play_en"], s["play_es"])}</dd>
        <dt>F1–F4</dt><dd>{L("ATTACK, DECAY, SUSTAIN, RELEASE. A fader takes over once it reaches the preset's value (▲ ▼ on screen)", "ATTACK, DECAY, SUSTAIN, RELEASE. Un fader toma el control al llegar al valor del preset (▲ ▼ en pantalla)")}</dd>
        <dt>FADER BANK</dt><dd>{L("faders: ENV → LEVEL → PAN → REV → DLY", "faders: ENV → LEVEL → PAN → REV → DLY")}</dd>
        <dt>ARP · FX</dt><dd>{L("open the arpeggiator / effect settings; PATCH comes back", "abren los ajustes del arpegiador / efectos; PATCH vuelve")}</dd>
        <dt>OCT− / OCT+</dt><dd>{L("octave (in the PATCH layer: the group)", "octava (en la capa PATCH: el grupo)")}</dd>
        <dt>{L("Wheels", "Ruedas")}</dt><dd>{L("PITCH: bend · MOD: vibrato", "PITCH: bend · MOD: vibrato")}<!-- PENDING: MOD = vibrato is from jr106.c (J-106); confirm on the other four synths --></dd>
      </dl>
      <!-- PENDING: what NOTE REPEAT, SCALE, CHORD, GLOBE and PARA do in the Yei Edition (Felucca's pages?); left unlabelled on purpose -->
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
<meta name="description" content="One printable control sheet per synth of LIVEnPERF Yei Edition for the M-VAVE SMK-37 Pro and Elite: J-106, J-MONO, J-FIVE, J-80 and J-COMBO. Beta.">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=Big+Shoulders+Display:wght@700;900&family=IBM+Plex+Sans:wght@400;500;600;700&family=VT323&display=swap" rel="stylesheet">
<!-- DRAFT (18-dic): not published. Built from origin/yei 39c44ef6 (yei/README.md, yei/firmware/src/yei_panels_*.c) and docs/yei/manual. Print: A4 landscape, background graphics on. -->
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
