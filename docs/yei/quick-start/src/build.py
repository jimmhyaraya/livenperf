#!/usr/bin/env python3
"""Yei Edition 0.6.7 quick start: writes ../index.html (EN) and ../es/index.html (ES).

The SMK-37 drawing is LIVEnPERF's own quick-start drawing (docs/quick-start, smk-body.svgpart: body, wheels, screen,
knobs, faders, buttons, keys) with the Yei splash on the screen and Yei's numbered markers.
Content from the 0.6.7 README, release notes and CHANGELOG. Each synth's pages, pads and SEQ come from
../../cheat/src/syn_data.py (shared with the control sheets).
Run: python3 build.py ; then the PDFs: node build-pdf.cjs (see that file).
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
BODY = open(os.path.join(HERE, 'smk-body.svgpart'), encoding='utf-8').read()
sys.path.insert(0, os.path.join(HERE, '..', '..', 'cheat', 'src'))
from syn_data import SYN  # noqa: E402


def mk(x, y, n, r=13):
    fs = r * 1.1 if len(str(n)) < 2 else r * 1.0
    return (f'<circle cx="{x}" cy="{y}" r="{r}" fill="#111" stroke="#fff" stroke-width="2.5"/>'
            f'<text x="{x}" y="{y + fs * 0.36:.1f}" text-anchor="middle" font-family="Arial,Helvetica,sans-serif" '
            f'font-weight="700" font-size="{fs:.1f}" fill="#fff">{n}</text>')


def txt(x, y, s, fs=10, fill='#eee', w='700', anchor='middle'):
    return (f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-family="Arial,sans-serif" font-weight="{w}" '
            f'font-size="{fs}" fill="{fill}">{s}</text>')


def drawing(img):
    s = '<svg viewBox="-12 -12 1064 432" class="dev" role="img" aria-label="SMK-37 Pro / Elite with numbered controls">'
    s += BODY
    # the Yei splash on the screen (118,22 116x116)
    s += (f'<clipPath id="scr"><rect x="122" y="26" width="108" height="108" rx="8"/></clipPath>'
          f'<image x="122" y="26" width="108" height="108" href="{img}" clip-path="url(#scr)" preserveAspectRatio="xMidYMid slice"/>')
    # knob names over the knobs
    for i in range(8):
        s += txt(276 + i * 58, 15, f'K{i + 1}', 10, '#ccc')
    # small buttons (left): KNOB BANK FADER BANK / < > / OCT- OCT+
    lab = [('KNOB BANK', 'FADER BANK'), ('&lt;', '&gt;'), ('OCT−', 'OCT+')]
    for r, (a, b) in enumerate(lab):
        y = 152 + r * 18 + 10
        s += txt(149, y, a, 7 if r == 0 else 9, '#eee') + txt(203, y, b, 7 if r == 0 else 9, '#eee')
    # pads: 2 rows of 8
    names = {2: 'RANGE', 16: 'TAP'}
    for p in range(16):
        x = 250 + (p % 8) * 58
        y = 84 if p < 8 else 140
        n = p + 1
        s += f'<rect x="{x}" y="{y}" width="52" height="50" rx="6" fill="#2b2b2e" stroke="#888" stroke-width="1.6"/>'
        s += txt(x + 26, y + 15, names.get(n, str(n)), (9 if len(names[n]) > 5 else 10) if n in names else 12, '#eee')
        m = 4 if n in (2, 16) else 5 if n in (1, 3) else 6
        s += mk(x + 26, y + 34, m, 11)
    # fader names
    for i, x in enumerate((772, 832, 892, 952)):
        s += txt(x, 118, f'F{i + 1}', 10, '#ccc')
    # right buttons, 6 x 2: ARP NOTE REP. SCALE CHORD GLOBE BT / PATCH PARA FX SEQ SEQ PLAY SEQ REC
    top = [('ARP', 16), ('HOLD', 17), ('SCALE', 18), ('CHORD', 18), ('GLOBE', 22), ('BT', 13)]
    bot = [('PATCH', 12), ('PARA', 20), ('FX', 19), ('SEQ', 15), ('PLAY', 14), ('REC', 14)]
    for row, (yb, items) in enumerate(((140, top), (176, bot))):
        for i, (name, n) in enumerate(items):
            x = 740 + i * 46
            s += txt(x + 20, yb - 2.5 if row == 0 else yb + 35.5, name, 7.5, '#ddd', '700')
            s += mk(x + 20, yb + 13, n, 11)
    # markers: wheels, screen, knobs, faders, small buttons, keys
    s += mk(38, 40, 1) + mk(83, 40, 1)
    s += mk(236, 26, 2, 12)
    for i in range(8):
        s += mk(276 + i * 58, 48, 3, 14)
    s += mk(728, 58, 7)
    s += mk(112, 158, 8, 10) + mk(238, 158, 9, 10) + mk(112, 176, 10, 10) + mk(112, 194, 11, 10)
    s += mk(30, 300, 21, 15)
    s += txt(520, 412, 'SMK-37 PRO · ELITE', 19, '#111', '700')
    return s + '</svg>'


CSS = r'''
@page { size: A4 landscape; margin: 9mm 10mm; }
* { box-sizing: border-box; }
body { margin: 0; font-family: Arial, Helvetica, sans-serif; color: #111; background: #fff; font-size: 9pt; }
.page { width: 277mm; height: 190mm; overflow: hidden; page-break-after: always; position: relative; }
.page:last-child { page-break-after: auto; }
h1 { font-size: 22pt; margin: 0; letter-spacing: .5px; }
h2 { font-size: 12pt; margin: 0 0 4px; text-transform: uppercase; border-bottom: 2px solid #111; padding-bottom: 2px; }
.sub { font-size: 10pt; margin: 2px 0 7px; }
.cols { display: flex; gap: 9mm; }
.cols > div { flex: 1; }
p { margin: 3px 0; line-height: 1.3; }
ol { margin: 4px 0 0 16px; padding: 0; } li { margin: 2.5px 0; line-height: 1.28; }
ul { margin: 4px 0 0 14px; padding: 0; } ul li { margin: 2.5px 0; }
.dev-head { display: flex; justify-content: space-between; align-items: baseline; border-bottom: 2px solid #111; margin-bottom: 3px; }
.dev-head h2 { border: 0; margin: 0; }
.note { font-size: 7.5pt; margin: 3px 0 4px; }
table { border-collapse: collapse; width: 100%; font-size: 7.4pt; }
th, td { border: 1px solid #555; padding: 1.5px 4px; vertical-align: top; text-align: left; line-height: 1.2; }
th { background: #e4e4e4; }
td.n { width: 6mm; text-align: center; font-weight: 700; }
td.c { width: 25mm; font-weight: 700; }
.legend { display: flex; gap: 4mm; }
.legend > table { flex: 1; }
.syn td.g { font-weight: 700; width: 14mm; }
.syn td.all { background: #f1f1f1; }
.foot { position: absolute; bottom: 0; left: 0; right: 0; font-size: 7pt; color: #333; }
.draw { text-align: center; }
svg.dev { width: 172mm; height: auto; max-height: 72mm; }
.p2 table { font-size: 6.9pt; } .p2 th, .p2 td { padding: 1px 3px; line-height: 1.14; }
.boxes { display: flex; gap: 6mm; margin-top: 2mm; }
.box { flex: 1; border: 2px solid #111; padding: 2.5mm 3.5mm; }
.box h3 { margin: 0 0 2px; font-size: 10.5pt; text-transform: uppercase; }
.box.key { background: #f1f1f1; }
.syn-t { font-size: 9.2pt; margin-top: 3mm; }
.syn-t td, .syn-t th { padding: 3.5px 5px; line-height: 1.25; }
.shots { display: flex; flex-wrap: wrap; gap: 1mm; align-items: center; }
.shots span { flex: 1; font-size: 11pt; }
.shots img { width: 12mm; height: 12mm; display: block; border: 1px solid #111; }
.mini th, .mini td { font-size: 8.3pt; }
.p1 { font-size: 8.7pt; } .p1 .box { font-size: 8.5pt; } .p1 li { margin: 2px 0; } .p1 .cols > div:first-child { flex: 1.3; }
.p1 .mini th, .p1 .mini td { font-size: 7.7pt; padding: 1px 4px; } .p1 .boxes { margin-top: 1.5mm; } .p1 .box { padding: 2mm 3.5mm; }
@media screen { body { background: #e9e9e9; } .page { background: #fff; margin: 14px auto; padding: 8mm 10mm; box-shadow: 0 1px 6px rgba(0,0,0,.25); height: auto; min-height: 190mm; overflow: visible; }
 .topbar { max-width: 297mm; margin: 10px auto 0; display: flex; gap: 14px; justify-content: flex-end; font: 600 13px Arial,sans-serif; padding: 0 10mm; }
 .topbar a { color: #111; } .topbar .on { text-decoration: none; border-bottom: 2px solid #111; } }
@media print { .topbar { display: none; } }
@media screen and (max-width: 1120px) { .page { width: auto; min-height: 0; margin: 8px; padding: 5mm 4mm; } .cols, .boxes, .legend { flex-direction: column; gap: 4mm; }
 svg.dev { width: 100%; } .dev-head { flex-direction: column; } .topbar { flex-wrap: wrap; justify-content: flex-start; padding: 0 8px; }
 .foot { position: static; margin-top: 4mm; } table.syn { display: block; overflow-x: auto; } table.syn td, table.syn th { min-width: 34mm; } table.syn td.g, table.syn th:first-child { min-width: 18mm; }
 td.c { width: auto; } .p1, .p1 .box, .syn-t { font-size: 10pt; } table, .p2 table, .mini th, .mini td, .p1 .mini th, .p1 .mini td { font-size: 9pt; } }
'''

L = {}
L['en'] = dict(
    lang='en', title='LIVEnPERF Yei Edition · Quick start',
    top=('<a class="on" href="./">English</a><a href="es/">Español</a><a href="quick-start-yei-en.pdf">PDF (B/W print)</a>'
         '<a href="../manual/">Manual</a><a href="../cheat/">Control sheets</a><a href="../">Yei Edition</a>'),
    img='img/', h1='LIVEnPERF Yei Edition · Quick start',
    sub='Eleven synths in one firmware for the M-VAVE SMK-37 Pro and Elite (only these two keyboards). Version 0.6.7, a beta. 0.6.6 was measured on a real SMK-37 Elite (every preset with eight-note chords, no note lost, at most 73 % of the processor); not yet tried on an SMK-37 Pro. <b>Coming from 0.3?</b> Before you update, set SCREEN OFF to NEVER (MENU → DISPLAY in 0.3) and LEDS as you like them: this version keeps both and cannot change them.',
    what='What it is',
    what_p='The Yei Edition turns the keyboard into eleven synths. Switch it on and play: there is nothing to program first. '
           'Each synth has its own list of presets, 600 in all.',
    syn_th=('Synth', 'What it is', 'Presets'),
    syn=[('J-106', '80s six-voice poly with its chorus', '1–256'),
         ('J-MINI', 'three oscillators and a 24 dB filter: bass, leads, chords', '1–24'),
         ('J-PRO', 'five-voice poly with modulation between its oscillators', '1–24'),
         ('J-FISA', '60s combo organ', '1–24'),
         ('J-C80', 'eight voices with two layers per note: brass, strings, pads', '1–24'),
         ('J-CZ1', '80s phase distortion: eight waves, two lines', '1–24'),
         ('J-B3', 'tonewheel organ with registrations, percussion and rotary', '1–24'),
         ('J-BEAT', 'electronic drums, every hit synthesized', '1–24'),
         ('J-8', 'early-80s eight-voice poly, 12 / 24 dB filter, two envelopes', '1–64'),
         ('J-DX7', '80s six-operator FM, 32 algorithms', '1–64'),
         ('J-OBX', 'eight-voice poly with a 12 dB filter or 4 POLE', '1–48'),
         ('J-FAV', 'your favourites, from any of the eleven', '1–32')],
    same='The same on all eleven',
    same_l=['<b>8 knobs, 3 pages.</b> KNOB BANK turns the pages: 1, 2, FX, then PADS (the 16 pads drawn on screen). <b>PARA</b> lists every knob with its value.',
            '<b>16 pads</b> are the synth\'s switches: full light is on, dark is off, steps in between for pads with more options. On every synth: 2 RANGE, 16 TAP (tempo, red). Pads 1 and 3: one function of each synth.',
            '<b>4 faders:</b> ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK switches them to FX: VOLUME, REV LEVEL, DLY LEVEL, CHORUS (J-BEAT: DRIVE).',
            '<b>&lt; / &gt;:</b> previous / next preset. <b>SEQ PLAY / SEQ REC:</b> the synth before / the next synth; both together: J-FAV.',
            '<b>PATCH:</b> pick a preset on the pads. Held about 1 s: MENU. <b>BT</b> twice: save. <b>ARP:</b> arpeggiator; <b>HOLD</b> (NOTE REPEAT) keeps it going.'],
    first='Your first ten minutes',
    first_l=['<b>Switch on.</b> The LIVEnPERF picture with “Yei Edition”, then the synth screen on the sound you played last: the synth and the battery at the top, the preset\'s name large, eight bars, and at the bottom the knob page (KNOBS), the preset\'s number and FADERS.',
             '<b>Play the keys.</b> Volume on J-106: press FX, turn K1 (VOLUME), then KNOB BANK twice (PADS, then page 1). On the other synths: FADER BANK, fader 1.',
             '<b>Change preset.</b> Tap &gt; for the next one, &lt; to go back. After the last preset comes the first again.',
             '<b>Change synth.</b> Tap SEQ REC: J-106 → J-MINI → J-PRO → J-FISA → J-C80 → J-CZ1 → J-B3 → J-BEAT → J-8 → J-DX7 → J-OBX → J-FAV. SEQ PLAY goes back.',
             '<b>Turn K1.</b> Its bar moves; the name and value show above. An asterisk (*) after the preset\'s name means changed, not saved.',
             '<b>Move F1 (ATTACK).</b> The screen shows the envelope for a moment. The fader starts to act when it reaches the preset\'s own value (its arrow goes).',
             '<b>Save.</b> Tap BT: SAVE? BT AGAIN. Tap it again within 3 s: SAVED (SAVE: WHEN QUIET while a note sounds). The asterisk goes and EDITED appears.',
             '<b>Open MENU.</b> Hold PATCH about 1 s. K3 changes the tab, K4 or &lt; / &gt; the row, OCT− / OCT+ the value. Tap PATCH to leave.',
             '<b>Undo the save</b> (only if you want the factory sound back): hold SEQ REC 2 s, BACK TO FACTORY. A short tap changes synth.'],
    three='Three things to remember',
    three_l=['<b>MENU:</b> hold PATCH about one second, until the screen says MENU. A short tap opens the PATCH browser (purple pads) instead.',
             '<b>Save:</b> tap BT twice. Unsaved changes are lost when you switch off or use &lt; / &gt;, SEQ PLAY or SEQ REC. Only the PATCH pads warn first: NOT SAVED: AGAIN TO GO.',
             '<b>Lost?</b> Let go of every button, then tap PATCH until you see the eight bars again.'],
    lost='If you get lost',
    lost_l=['A list of numbers instead of the bars: that is PARA, tap PARA again.',
            'The 16 pads instead of the bars: the PADS page, press KNOB BANK once.',
            'A question on the screen (it ends with ?): OCT− is NO, OCT+ is YES.',
            'Tap PATCH: it closes MENU and every other page. Purple or red pads: tap PATCH again.',
            'Another synth by mistake: SEQ PLAY goes back to the one before.',
            'No sound: VOLUME (FADER BANK, fader 1). An arpeggio that does not stop: press HOLD (NOTE REPEAT) or ARP.'],
    p2='The panel · SMK-37 Pro / Elite',
    p2note='Our own schematic drawing. Numbers match the table. What each control does on the synth screen.',
    th=('No.', 'Control', 'Tap or turn', 'Hold · other screens'),
    rows=[
        ('1', 'PITCH · MOD wheels', 'Pitch: bend, ±2 semitones (MENU → VELO → BEND: 1–12, per synth). Mod: vibrato, on every synth but J-BEAT.', '-'),
        ('2', 'Screen', 'Top line: synth, messages, battery (%). Preset name (* = changed, not saved), the eight knob bars; footer: KNOBS page and LIM, number, FADERS ENV / FX.', 'LIM: how many dB the limiter takes off. Green 0 is fine; yellow or red: lower VOLUME or LEVEL.'),
        ('3', 'K1–K8', 'The eight settings of the knob page shown (its name at the bottom left, under KNOBS).', 'MENU: K3 tab, K4 row, K5–K8 value. ARP settings: K5–K8 set the values shown.'),
        ('4', 'Pads 2 · 16', '2 RANGE: the synth\'s octave (saved). 16 TAP: tap in time to set the tempo of the arpeggiator and the delay (from the third tap).', 'The same on every synth. TAP is red and always lit.'),
        ('5', 'Pads 1 · 3', 'One function of each synth (HPF, DRIVE, POLY MOD, VOICE, CHORUS…): pages 3 to 5.', 'Their light shows the state, as on every pad.'),
        ('6', 'Pads 4–15', 'The synth\'s switches: full = on, dark = off, steps for more options. Each synth has its own (pages 3 to 5).', 'PATCH (purple): top row a page of 8, bottom row the preset. Saving a favourite (red): the same for J-FAV.'),
        ('7', 'Faders F1–F4', 'ATTACK, DECAY, SUSTAIN, RELEASE. A fader acts once it reaches the preset\'s value (▲ ▼ on screen).', 'FADER BANK on FX: VOLUME, REV LEVEL, DLY LEVEL, CHORUS (J-BEAT: DRIVE).'),
        ('8', 'KNOB BANK', 'Next knob page: 1 → 2 → FX → PADS → 1. Lit when you are not on page 1.', 'In MENU: closes it. On the ARP settings: back to the synth screen.'),
        ('9', 'FADER BANK', 'What the faders set: ENV ↔ FX. Lit on FX; the footer shows which.', 'No jump: a fader takes over once it reaches the value.'),
        ('10', '&lt; · &gt;', 'Previous / next preset of this synth; after the last, the first. MENU: row. ARP settings: page.', 'Held 0.6 s: previous / next synth.'),
        ('11', 'OCT− · OCT+', 'Octave down / up. PATCH: 64 presets back / on, then the next synth. MENU: value.', 'Both held at power-on: HARDWARE CALIBRATION. Both 5 s: update mode (only when an installer asks).'),
        ('12', 'PATCH', 'PATCH browser on / off. From any other page or MENU: back to the synth screen.', 'About 1 s: MENU, from any screen.'),
        ('13', 'BT', 'Save over this preset: SAVE? BT AGAIN, a second tap within 3 s saves (SAVED, EDITED tag).', '2 s: save the sound as a favourite (J-FAV): top pads the page, bottom pads the slot.'),
        ('14', 'SEQ PLAY · SEQ REC', 'PLAY: the synth before. REC: the next synth. Both together: J-FAV. They load at once.', 'SEQ REC 2 s: this preset back to factory.'),
        ('15', 'SEQ', 'One function of each synth, on / off (pages 3 to 5; the PADS page names it). Lit while on.', 'Played, not saved. Another preset turns it off.'),
        ('16', 'ARP (button)', 'Arpeggiator on / off (lit while on). Not saved with the preset.', '0.6 s: its settings: type, rate, octaves, gate… PATCH goes back.'),
        ('17', 'NOTE REP. = HOLD', 'HOLD: keeps the arpeggio going after you let go. Only with the arpeggiator on.', 'With ARP off: HOLD: ARP IS OFF.'),
        ('18', 'SCALE · CHORD', 'SCALE: the arpeggio\'s type (from off, it starts it). CHORD: its rate, 1/4 to 1/32.', '-'),
        ('19', 'FX', 'Straight to the FX page (knob page 3).', '-'),
        ('20', 'PARA', 'Every knob of the three pages with its value, at once. Again, or PATCH: the bars.', 'Stays open while KNOB BANK changes page.'),
        ('21', 'Keys (37)', 'Play the synth. Velocity is set per synth: MENU → VELO (CURVE, MIN, MAX, BEND).', 'MIDI in: MENU → MIDI → MIDI CHANNEL, 1–16 or OMNI (factory: 1).'),
        ('22', 'GLOBE', 'MIDI LEARN: tap it, turn a knob, send a CC from your controller.', 'GLOBE again, or PATCH: done.'),
    ],
    p3='The eleven synths',
    p3note='Pad numbers: 1–8 top row, 9–16 bottom row. Grey rows are the same on all eleven. Screens: knob page 1 and the PADS page.',
    shot_alt=('knob page 1', 'PADS page'),
    lab=dict(pv='Presets', k1='Knob page 1', k2='Knob page 2', fx='Page 3: FX', p13='Pads 1 · 3', p216='Pads 2 · 16', pa='Pads 4–9', pb='Pads 10–15',
             seq='SEQ', syn='Change synth', mod='Wheels', velo='Velocity', fad='Faders'),
    fx_v='VOLUME first', fx_i='INSERT first',
    fx_all='<b>FX:</b> VOLUME or INSERT, REV TYPE, REV LEVEL, DLY TYPE, DLY TIME, DLY LEVEL, DRIVE, LEVEL (the sound\'s own). With INSERT first, VOLUME is fader 1 of the FX bank. VOLUME, REV TYPE, DLY TYPE, DLY TIME and TUNE are keyboard settings (teal on screen): they stay when you change preset. <b>PADS</b> (fourth page): the 16 pads with their names and state, and what SEQ does. <b>PARA:</b> all the knobs with their values.',
    p216='2 RANGE: the synth\'s octave, saved with the preset · 16 TAP: tap in time to set the tempo of the arpeggiator and the delay (from the third tap); red, always lit.',
    syn_all='SEQ REC: the next synth, J-106 → J-MINI → J-PRO → J-FISA → J-C80 → J-CZ1 → J-B3 → J-BEAT → J-8 → J-DX7 → J-OBX → J-FAV, on the preset you played last there. SEQ PLAY: the one before. Both together: J-FAV.',
    mod_all='Mod wheel: vibrato on every synth but J-BEAT. Pitch wheel: MENU → VELO → BEND, 1–12 semitones per synth (J-BEAT does not bend).',
    velo_off='factory: OFF (same level); pad 3 TOUCH turns it on', velo_hard='factory: HARD, MIN %d',
    fad_all='F1–F4: ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK: ENV ↔ FX (VOLUME, REV LEVEL, DLY LEVEL, CHORUS; J-BEAT: DRIVE). Velocity per synth: MENU → VELO: CURVE (OFF, EXTRA SOFT, SOFT, LINEAR, S, HARD, EXTRA HARD), MIN, MAX.',
    foot='LIVEnPERF Yei Edition is unofficial firmware, free (GPL-3.0-only) and without warranty. Beta 0.6.7. M-VAVE and SMK-37 are trademarks of their owners. Built on Jr-106 (FLM Firmware Lab), on Felucca (Leo Kuroshita) and its SMK-37 port (genkigenki).',
)

L['es'] = dict(
    lang='es', title='LIVEnPERF Yei Edition · Guía rápida',
    top=('<a href="../">English</a><a class="on" href="./">Español</a><a href="../quick-start-yei-es.pdf">PDF (impresión B/N)</a>'
         '<a href="../../manual/es/">Manual</a><a href="../../cheat/">Láminas de controles</a><a href="../../?lang=es">Yei Edition</a>'),
    img='../img/', h1='LIVEnPERF Yei Edition · Guía rápida',
    sub='Once sintetizadores para el M-VAVE SMK-37 Pro y Elite. Versión 0.6.7, beta. La 0.6.6 se midió en un SMK-37 Elite real (acordes de 8 notas, ninguna perdida, máx. 73 % del procesador); sin probar en un Pro. <b>¿Vienes de la 0.3?</b> Antes de actualizar, pon SCREEN OFF en NEVER y ajusta LEDS: después no se pueden cambiar.',
    what='Qué es',
    what_p='La Yei Edition convierte el teclado en once sintetizadores. Lo enciendes y tocas: no hay nada que programar antes. '
           'Cada sinte tiene su propia lista de presets, 600 en total.',
    syn_th=('Sinte', 'Qué es', 'Presets'),
    syn=[('J-106', 'polifónico de seis voces de los 80, con su chorus', '1–256'),
         ('J-MINI', 'tres osciladores y filtro de 24 dB: bajos, leads, acordes', '1–24'),
         ('J-PRO', 'polifónico de cinco voces con modulación entre sus osciladores', '1–24'),
         ('J-FISA', 'órgano combo de los 60', '1–24'),
         ('J-C80', 'ocho voces con dos capas por nota: bronces, cuerdas, pads', '1–24'),
         ('J-CZ1', 'distorsión de fase de los 80: ocho ondas, dos líneas', '1–24'),
         ('J-B3', 'órgano de ruedas fónicas con registros, percusión y rotary', '1–24'),
         ('J-BEAT', 'batería electrónica, cada golpe sintetizado', '1–24'),
         ('J-8', 'polifónico de ocho voces de principios de los 80, filtro de 12 / 24 dB', '1–64'),
         ('J-DX7', 'FM de seis operadores de los 80, 32 algoritmos', '1–64'),
         ('J-OBX', 'polifónico de ocho voces con filtro de 12 dB o 4 POLE', '1–48'),
         ('J-FAV', 'tus favoritos, de cualquiera de los once', '1–32')],
    same='Igual en los once',
    same_l=['<b>8 perillas, 3 páginas.</b> KNOB BANK pasa las páginas: 1, 2, FX y luego PADS (los 16 pads dibujados en pantalla). <b>PARA</b> muestra todas las perillas con su valor.',
            '<b>16 pads:</b> los interruptores del sinte: luz completa es activo, sin luz es apagado, pasos intermedios si hay más opciones. En todos los sintes: 2 RANGE, 16 TAP (tempo, rojo). Pads 1 y 3: una función propia de cada sinte.',
            '<b>4 faders:</b> ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK los pasa a FX: VOLUME, REV LEVEL, DLY LEVEL, CHORUS (J-BEAT: DRIVE).',
            '<b>&lt; / &gt;:</b> preset anterior / siguiente. <b>SEQ PLAY / SEQ REC:</b> el sinte anterior / el siguiente; los dos juntos: J-FAV.',
            '<b>PATCH:</b> elige un preset en los pads. Mantenido 1 s aprox.: MENU. <b>BT</b> dos veces: guarda. <b>ARP:</b> arpegiador; <b>HOLD</b> (NOTE REPEAT) lo mantiene.'],
    first='Tus primeros diez minutos',
    first_l=['<b>Enciende.</b> La imagen de LIVEnPERF con “Yei Edition” y luego la pantalla del sinte en el último sonido que tocaste: arriba el sinte y la batería, el nombre del preset en grande, ocho barras, y abajo la página de perillas (KNOBS), el número del preset y FADERS.',
             '<b>Toca las teclas.</b> Volumen en J-106: presiona FX, gira K1 (VOLUME) y luego KNOB BANK dos veces (PADS y la página 1). En los otros sintes: FADER BANK, fader 1.',
             '<b>Cambia de preset.</b> Toca &gt; para el siguiente y &lt; para volver. Después del último preset viene otra vez el primero.',
             '<b>Cambia de sinte.</b> Toca SEQ REC: J-106 → J-MINI → J-PRO → J-FISA → J-C80 → J-CZ1 → J-B3 → J-BEAT → J-8 → J-DX7 → J-OBX → J-FAV. SEQ PLAY vuelve atrás.',
             '<b>Gira K1.</b> Su barra se mueve; arriba se ven el nombre y el valor. Un asterisco (*) después del nombre del preset: cambiado, sin guardar.',
             '<b>Mueve F1 (ATTACK).</b> La pantalla muestra la envolvente un momento. El fader empieza a actuar cuando llega al valor del preset (su flecha se va).',
             '<b>Guarda.</b> Toca BT: SAVE? BT AGAIN. Tócalo otra vez antes de 3 s: SAVED (SAVE: WHEN QUIET mientras suena una nota). El asterisco se va y aparece EDITED.',
             '<b>Abre MENU.</b> Mantén PATCH 1 s aprox. K3 cambia la pestaña, K4 o &lt; / &gt; la fila, OCT− / OCT+ el valor. Toca PATCH para salir.',
             '<b>Deshaz lo guardado</b> (solo si quieres el sonido de fábrica): mantén SEQ REC 2 s, BACK TO FACTORY. Un toque corto cambia de sinte.'],
    three='Tres cosas para recordar',
    three_l=['<b>MENU:</b> mantén PATCH un segundo aprox., hasta que la pantalla diga MENU. Un toque corto abre el navegador PATCH (pads morados).',
             '<b>Guardar:</b> toca BT dos veces. Lo que no guardas se pierde al apagar o con &lt; / &gt;, SEQ PLAY o SEQ REC. Solo los pads de PATCH avisan antes: NOT SAVED: AGAIN TO GO.',
             '<b>¿Te perdiste?</b> Suelta todos los botones y toca PATCH hasta ver otra vez las ocho barras.'],
    lost='Si te pierdes',
    lost_l=['Una lista de números en vez de las barras: es PARA, toca PARA otra vez.',
            'Los 16 pads en vez de las barras: la página PADS, presiona KNOB BANK una vez.',
            'Una pregunta en la pantalla (termina en ?): OCT− es NO, OCT+ es SÍ.',
            'Toca PATCH: cierra MENU y las demás páginas. Pads morados o rojos: toca PATCH otra vez.',
            'Otro sinte por error: SEQ PLAY vuelve al anterior.',
            'Sin sonido: VOLUME (FADER BANK, fader 1). Un arpegio que no para: presiona HOLD (NOTE REPEAT) o ARP.'],
    p2='El panel · SMK-37 Pro / Elite',
    p2note='Dibujo esquemático propio. Los números corresponden a la tabla. Lo que hace cada control en la pantalla del sinte.',
    th=('N.º', 'Control', 'Toque o giro', 'Mantener · otras pantallas'),
    rows=[
        ('1', 'Ruedas PITCH · MOD', 'Pitch: pitch bend, ±2 semitonos (MENU → VELO → BEND: 1–12, por sinte). Mod: vibrato, en todos los sintes menos J-BEAT.', '-'),
        ('2', 'Pantalla', 'Línea de arriba: sinte, mensajes, batería (%). Nombre del preset (* = cambiado, sin guardar), las ocho barras; pie: página KNOBS y LIM, número, FADERS ENV / FX.', 'LIM: cuántos dB quita el limitador. 0 verde está bien; amarillo o rojo: baja VOLUME o LEVEL.'),
        ('3', 'K1–K8', 'Los ocho ajustes de la página de perillas que se ve (su nombre abajo a la izquierda, bajo KNOBS).', 'MENU: K3 pestaña, K4 fila, K5–K8 valor. Ajustes del ARP: K5–K8 ajustan los valores que se ven.'),
        ('4', 'Pads 2 · 16', '2 RANGE: la octava del sinte (se guarda). 16 TAP: tócalo a tiempo para fijar el tempo del arpegiador y del delay (desde el tercer toque).', 'Iguales en todos los sintes. TAP es rojo y está siempre encendido.'),
        ('5', 'Pads 1 · 3', 'Una función propia de cada sinte (HPF, DRIVE, POLY MOD, VOICE, CHORUS…): páginas 3 a 5.', 'Su luz muestra el estado, como en todos los pads.'),
        ('6', 'Pads 4–15', 'Los interruptores del sinte: luz completa = activo, sin luz = apagado, pasos para más opciones. Cada sinte tiene los suyos (páginas 3 a 5).', 'PATCH (morado): arriba una página de 8, abajo el preset. Guardar un favorito (rojo): lo mismo para J-FAV.'),
        ('7', 'Faders F1–F4', 'ATTACK, DECAY, SUSTAIN, RELEASE. Un fader actúa cuando llega al valor del preset (▲ ▼ en pantalla).', 'FADER BANK en FX: VOLUME, REV LEVEL, DLY LEVEL, CHORUS (J-BEAT: DRIVE).'),
        ('8', 'KNOB BANK', 'Siguiente página de perillas: 1 → 2 → FX → PADS → 1. Encendido si no estás en la página 1.', 'En MENU: lo cierra. En los ajustes del ARP: vuelve a la pantalla del sinte.'),
        ('9', 'FADER BANK', 'Qué ajustan los faders: ENV ↔ FX. Encendido en FX; el pie de pantalla dice cuál.', 'Sin saltos: un fader toma el control cuando llega al valor.'),
        ('10', '&lt; · &gt;', 'Preset anterior / siguiente de este sinte; después del último, el primero. MENU: fila. Ajustes del ARP: página.', 'Mantenido 0,6 s: sinte anterior / siguiente.'),
        ('11', 'OCT− · OCT+', 'Octava abajo / arriba. PATCH: 64 presets atrás / adelante, luego el sinte siguiente. MENU: valor.', 'Los dos al encender: HARDWARE CALIBRATION. Los dos 5 s: modo de actualización (solo si un instalador lo pide).'),
        ('12', 'PATCH', 'Navegador PATCH sí / no. Desde cualquier otra página o MENU: vuelve a la pantalla del sinte.', '1 s aprox.: MENU, desde cualquier pantalla.'),
        ('13', 'BT', 'Guarda sobre este preset: SAVE? BT AGAIN, un segundo toque antes de 3 s guarda (SAVED, etiqueta EDITED).', '2 s: guarda el sonido como favorito (J-FAV): pads de arriba la página, de abajo el lugar.'),
        ('14', 'SEQ PLAY · SEQ REC', 'PLAY: el sinte anterior. REC: el sinte siguiente. Los dos juntos: J-FAV. Cargan de inmediato.', 'SEQ REC 2 s: este preset vuelve a fábrica.'),
        ('15', 'SEQ', 'Una función propia de cada sinte, sí / no (páginas 3 a 5; la página PADS la nombra). Encendido mientras está activa.', 'Se toca, no se guarda. Otro preset la apaga.'),
        ('16', 'ARP (botón)', 'Arpegiador sí / no (encendido mientras está activo). No se guarda en el preset.', '0,6 s: sus ajustes: tipo, velocidad, octavas, duración… PATCH vuelve.'),
        ('17', 'NOTE REP. = HOLD', 'HOLD: mantiene el arpegio cuando sueltas las teclas. Solo con el arpegiador activo.', 'Con ARP apagado: HOLD: ARP IS OFF.'),
        ('18', 'SCALE · CHORD', 'SCALE: el tipo de arpegio (apagado, lo enciende). CHORD: su velocidad, de 1/4 a 1/32.', '-'),
        ('19', 'FX', 'Directo a la página FX (página 3 de perillas).', '-'),
        ('20', 'PARA', 'Todas las perillas de las tres páginas con su valor, a la vez. Otra vez, o PATCH: las barras.', 'Se queda abierta mientras KNOB BANK cambia de página.'),
        ('21', 'Teclas (37)', 'Tocan el sinte. La velocity se ajusta por sinte: MENU → VELO (CURVE, MIN, MAX, BEND).', 'Entrada MIDI: MENU → MIDI → MIDI CHANNEL, 1–16 u OMNI (de fábrica: 1).'),
        ('22', 'GLOBE', 'MIDI LEARN: tócalo, gira una perilla, envía un CC desde tu controlador.', 'GLOBE otra vez, o PATCH: listo.'),
    ],
    p3='Los once sintetizadores',
    p3note='Números de pad: 1–8 fila de arriba, 9–16 fila de abajo. Las filas grises son iguales en los once. Pantallas: página 1 de perillas y página PADS.',
    shot_alt=('página 1 de perillas', 'página PADS'),
    lab=dict(pv='Presets', k1='Perillas, página 1', k2='Perillas, página 2', fx='Página 3: FX', p13='Pads 1 · 3', p216='Pads 2 · 16', pa='Pads 4–9', pb='Pads 10–15',
             seq='SEQ', syn='Cambiar de sinte', mod='Ruedas', velo='Velocity', fad='Faders'),
    fx_v='VOLUME primero', fx_i='INSERT primero',
    fx_all='<b>FX:</b> VOLUME o INSERT, REV TYPE, REV LEVEL, DLY TYPE, DLY TIME, DLY LEVEL, DRIVE, LEVEL (el propio del sonido). Con INSERT primero, VOLUME es el fader 1 del banco FX. VOLUME, REV TYPE, DLY TYPE, DLY TIME y TUNE son ajustes del teclado (verde azulado en pantalla): se mantienen al cambiar de preset. <b>PADS</b> (cuarta página): los 16 pads con sus nombres y su estado, y lo que hace SEQ. <b>PARA:</b> todas las perillas con sus valores.',
    p216='2 RANGE: la octava del sinte, se guarda con el preset · 16 TAP: tócalo a tiempo para fijar el tempo del arpegiador y del delay (desde el tercer toque); rojo, siempre encendido.',
    syn_all='SEQ REC: el sinte siguiente, J-106 → J-MINI → J-PRO → J-FISA → J-C80 → J-CZ1 → J-B3 → J-BEAT → J-8 → J-DX7 → J-OBX → J-FAV, en el preset que tocaste por última vez ahí. SEQ PLAY: el anterior. Los dos juntos: J-FAV.',
    mod_all='Rueda de modulación: vibrato en todos los sintes menos J-BEAT. Rueda de pitch: MENU → VELO → BEND, 1–12 semitonos por sinte (J-BEAT no se dobla).',
    velo_off='de fábrica: OFF (mismo nivel); el pad 3 TOUCH la activa', velo_hard='de fábrica: HARD, MIN %d',
    fad_all='F1–F4: ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK: ENV ↔ FX (VOLUME, REV LEVEL, DLY LEVEL, CHORUS; J-BEAT: DRIVE). Velocity por sinte: MENU → VELO: CURVE (OFF, EXTRA SOFT, SOFT, LINEAR, S, HARD, EXTRA HARD), MIN, MAX.',
    foot='LIVEnPERF Yei Edition es un firmware no oficial, gratuito (GPL-3.0-only) y sin garantía. Beta 0.6.7. M-VAVE y SMK-37 son marcas de sus dueños. Hecho sobre Jr-106 (FLM Firmware Lab) y Felucca (Leo Kuroshita; port al SMK-37 de genkigenki).',
)

PRESETS = {'J-106': '1–256', 'J-8': '1–64', 'J-DX7': '1–64', 'J-OBX': '1–48'}
VMIN = {'J-MINI': 63, 'J-PRO': 57, 'J-FISA': 55, 'J-C80': 55, 'J-CZ1': 55, 'J-B3': 55, 'J-BEAT': 40, 'J-8': 57, 'J-DX7': 55, 'J-OBX': 57}
# Screens of the final build (captures v066-cebc1f7f): page 1 and the PADS page of each synth, in img/.
SHOTS = {'J-106': ('page_j106_1.png', 'pads_j106.png'), 'J-MINI': ('page_jmini_1.png', 'pads_jmono.png'),
         'J-PRO': ('page_jpro_1.png', 'pads_jfive.png'), 'J-FISA': ('page_jfisa_1.png', 'pads_jcombo.png'),
         'J-C80': ('page_jc80_1.png', 'pads_j80.png'), 'J-CZ1': ('page_jcz1_1.png', 'pads_jcz1.png'),
         'J-B3': ('page_jb3_1.png', 'pads_jb3.png'), 'J-BEAT': ('page_jbeat_1.png', 'pads_jbeat.png'),
         'J-8': ('page_j8_1.png', 'pads_j8.png'), 'J-DX7': ('page_jdx7_1.png', 'pads_jdx7.png'),
         'J-OBX': ('page_jobx_1.png', 'pads_jobx.png')}
GROUPS = [(0, 4), (4, 8), (8, 11)]   # pages 3 to 5: J-106 .. J-FISA; J-C80 .. J-BEAT; J-8, J-DX7, J-OBX


def kn(k):
    n = k[0] if isinstance(k, tuple) else k
    return '(K8 empty)' if n == '-' else n.rstrip('*')


def syn_rows(t):
    es = t['lang'] == 'es'
    lab = t['lab']

    def pads(s, a, b):
        return ' · '.join('%d %s' % (i + 1, s['pads'][i][0]) for i in range(a, b))
    rows = [
        (lab['pv'], [PRESETS.get(s['name'], '1–24') for s in SYN]),
        (lab['k1'], [('<b>%s:</b> %s' % (s['p'][0][0], ', '.join(kn(k) for k in s['p'][0][1]))).replace('(K8 empty)', '(K8 vacía)' if es else '(K8 empty)') for s in SYN]),
        (lab['k2'], [('<b>%s:</b> %s' % (s['p'][1][0], ', '.join(kn(k) for k in s['p'][1][1]))).replace('(K8 empty)', '(K8 vacía)' if es else '(K8 empty)') for s in SYN]),
        (lab['fx'], [t['fx_v'] if s['fx'][0].startswith('VOLUME') else t['fx_i'] for s in SYN]),
        ('FX · PADS · PARA', t['fx_all']),
        (lab['p13'], ['<b>1 %s:</b> %s<br><b>3 %s:</b> %s' % (s['pads'][0][0], s['pads'][0][2 if es else 1], s['pads'][2][0], s['pads'][2][2 if es else 1]) for s in SYN]),
        (lab['p216'], t['p216']),
        (lab['pa'], [pads(s, 3, 9) for s in SYN]),
        (lab['pb'], [pads(s, 9, 15) for s in SYN]),
        (lab['seq'], ['<b>%s:</b> %s' % (s['seq'][0], s['seq'][2 if es else 1]) for s in SYN]),
        (lab['syn'], t['syn_all']),
        (lab['mod'], t['mod_all']),
        (lab['velo'], [t['velo_off'] if s['name'] == 'J-106' else t['velo_hard'] % VMIN[s['name']] for s in SYN]),
        (lab['fad'], t['fad_all']),
    ]
    return rows


def page(t):
    rows_syn = syn_rows(t)
    h = [f'<!DOCTYPE html>\n<html lang="{t["lang"]}"><head><meta charset="utf-8">'
         f'<meta name="viewport" content="width=device-width, initial-scale=1"><title>{t["title"]}</title>'
         '\n<!-- Yei Edition 0.6.6 (beta). Built by src/build.py from the 0.6.6 README, release notes and CHANGELOG. '
         'The screens on pages 3 to 5 are captures of the final build: page 1 and the PADS page of each synth. -->\n'
         f'<style>{CSS}</style></head><body>\n<div class="topbar">{t["top"]}</div>\n']
    # page 1
    h.append('<section class="page p1">\n')
    h.append(f'<h1>{t["h1"]}</h1>\n<p class="sub">{t["sub"]}</p>\n<div class="cols"><div>')
    h.append(f'<h2>{t["what"]}</h2><p>{t["what_p"]}</p>')
    th = t['syn_th']
    h.append(f'<table class="mini" style="margin-top:4px"><tr><th>{th[0]}</th><th>{th[1]}</th><th>{th[2]}</th></tr>')
    for a, b, c in t['syn']:
        h.append(f'<tr><td class="c" style="width:15mm">{a}</td><td>{b}</td><td style="width:17mm">{c}</td></tr>')
    h.append('</table>')
    h.append(f'<h2 style="margin-top:8px">{t["same"]}</h2><ul>' + ''.join(f'<li>{x}</li>' for x in t['same_l']) + '</ul>')
    h.append(f'</div><div><h2>{t["first"]}</h2><ol>' + ''.join(f'<li>{x}</li>' for x in t['first_l']) + '</ol></div></div>\n')
    h.append(f'<div class="boxes"><div class="box key"><h3>{t["three"]}</h3><ol>'
             + ''.join(f'<li>{x}</li>' for x in t['three_l']) + '</ol></div>'
             f'<div class="box"><h3>{t["lost"]}</h3><ul>' + ''.join(f'<li>{x}</li>' for x in t['lost_l']) + '</ul></div></div>\n')
    h.append(f'<div class="foot">{t["foot"]}</div>\n</section>\n')
    # page 2
    h.append('<section class="page p2">\n')
    h.append(f'<div class="dev-head"><h2>{t["p2"]}</h2><span class="note">{t["p2note"]}</span></div>\n')
    h.append(f'<div class="draw">{drawing(t["img"] + "splash.png")}</div>\n')
    rows = t['rows']
    half = 11
    hd = '<tr>' + ''.join(f'<th>{x}</th>' for x in t['th']) + '</tr>'
    h.append('<div class="legend">')
    for part in (rows[:half], rows[half:]):
        h.append('<table>' + hd + ''.join(
            f'<tr><td class="n">{n}</td><td class="c">{c}</td><td>{a}</td><td>{b}</td></tr>' for n, c, a, b in part) + '</table>')
    h.append('</div>\n')
    h.append(f'<div class="foot">{t["foot"]}</div>\n</section>\n')
    # pages 3 to 5: the eleven synths, four, four and three
    names = [s['name'] for s in SYN]
    for gi, (a, b) in enumerate(GROUPS):
        n = b - a
        h.append('<section class="page">\n')
        h.append(f'<div class="dev-head"><h2>{t["p3"]} · {gi + 1}/{len(GROUPS)}</h2><span class="note">{t["p3note"]}</span></div>\n')
        def head(s):   # the synth's name with its first knob page and its PADS page (captures of the final build)
            if s not in SHOTS:
                return f'<th>{s}<!-- YEI-CAPTURE: page 1 and the PADS page of {s} (final build) --></th>'
            p1, pd = t['shot_alt']
            return (f'<th><div class="shots"><span>{s}</span><img src="{t["img"]}{SHOTS[s][0]}" alt="{s}: {p1}" width="480" height="480">'
                    f'<img src="{t["img"]}{SHOTS[s][1]}" alt="{s}: {pd}" width="480" height="480"></div></th>')
        h.append('<table class="syn syn-t"><tr><th style="width:18mm"></th>' + ''.join(head(s) for s in names[a:b]) + '</tr>')
        for lab, cells in rows_syn:
            if isinstance(cells, str):
                h.append(f'<tr><td class="g">{lab}</td><td class="all" colspan="{n}">{cells}</td></tr>')
            else:
                h.append(f'<tr><td class="g">{lab}</td>' + ''.join(f'<td>{c}</td>' for c in cells[a:b]) + '</tr>')
        h.append('</table>\n')
        h.append(f'<div class="foot">{t["foot"]}</div>\n</section>\n')
    h.append('</body></html>\n')
    return ''.join(h)


if __name__ == '__main__':
    assert all(len(c) == len(SYN) for t_ in L.values() for _, c in syn_rows(t_) if not isinstance(c, str))
    open(os.path.join(OUT, 'index.html'), 'w', encoding='utf-8').write(page(L['en']))
    open(os.path.join(OUT, 'es', 'index.html'), 'w', encoding='utf-8').write(page(L['es']))
    print('ok')
