#!/usr/bin/env python3
"""Yei Edition 0.3 quick start: writes ../index.html (EN) and ../es/index.html (ES).

The SMK-37 drawing is LIVEnPERF's own quick-start drawing (docs/quick-start, smk-body.svgpart: body, wheels, screen,
knobs, faders, buttons, keys) with the Yei splash on the screen and Yei's numbered markers.
Content checked against yei/README.md, yei/CHANGELOG.md 0.3 and yei/firmware/src (yei_panels_*.c, jr106.c, menu_items.c)
at firmware 0.3 (85179ed). Screens: the 0.3 captures (img/, pads_*.png: the PADS page).
Run: python3 build.py ; then the PDFs: node build-pdf.cjs (see that file).
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
BODY = open(os.path.join(HERE, 'smk-body.svgpart'), encoding='utf-8').read()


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
    names = {1: 'KNOBS', 2: 'RANGE', 3: 'MANUAL', 16: 'SYNTH'}
    for p in range(16):
        x = 250 + (p % 8) * 58
        y = 84 if p < 8 else 140
        n = p + 1
        s += f'<rect x="{x}" y="{y}" width="52" height="50" rx="6" fill="#2b2b2e" stroke="#888" stroke-width="1.6"/>'
        s += txt(x + 26, y + 15, names.get(n, str(n)), (9 if len(names[n]) > 5 else 10) if n in names else 12, '#eee')
        m = 4 if n <= 3 else 6 if n == 16 else 5
        s += mk(x + 26, y + 34, m, 11)
    # fader names
    for i, x in enumerate((772, 832, 892, 952)):
        s += txt(x, 118, f'F{i + 1}', 10, '#ccc')
    # right buttons, 6 x 2: ARP NOTE REP. SCALE CHORD GLOBE BT / PATCH PARA FX SEQ SEQ PLAY SEQ REC
    top = [('ARP', 16), ('HOLD', 17), ('SCALE', 18), ('CHORD', 21), ('GLOBE', 20), ('BT', 13)]
    bot = [('PATCH', 12), ('PARA', 21), ('FX', 19), ('SEQ', 15), ('PLAY', 15), ('REC', 14)]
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
    s += mk(30, 300, 22, 15)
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
.p2 table { font-size: 7.1pt; } .p2 th, .p2 td { padding: 1px 3px; line-height: 1.15; }
.boxes { display: flex; gap: 6mm; margin-top: 2mm; }
.box { flex: 1; border: 2px solid #111; padding: 2.5mm 3.5mm; }
.box h3 { margin: 0 0 2px; font-size: 10.5pt; text-transform: uppercase; }
.box.key { background: #f1f1f1; }
.syn-t { font-size: 7.9pt; margin-top: 3mm; }
.syn-t td, .syn-t th { padding: 2px 4px; }
.shots { display: flex; gap: 3mm; margin: 2mm 0 0 18mm; }
.shots figure { flex: 1; margin: 0; text-align: center; font-size: 8pt; font-weight: 700; }
.shots figure span { display: flex; gap: 1mm; justify-content: center; margin-bottom: 1mm; }
.shots img { width: 24mm; height: 24mm; display: block; border: 1px solid #111; }
.mini th, .mini td { font-size: 8.3pt; }
.p1 { font-size: 9.8pt; } .p1 .box { font-size: 9.6pt; } .p1 li { margin: 3.2px 0; }
@media screen { body { background: #e9e9e9; } .page { background: #fff; margin: 14px auto; padding: 8mm 10mm; box-shadow: 0 1px 6px rgba(0,0,0,.25); height: auto; min-height: 190mm; overflow: visible; }
 .topbar { max-width: 297mm; margin: 10px auto 0; display: flex; gap: 14px; justify-content: flex-end; font: 600 13px Arial,sans-serif; padding: 0 10mm; }
 .topbar a { color: #111; } .topbar .on { text-decoration: none; border-bottom: 2px solid #111; } }
@media print { .topbar { display: none; } }
'''

L = {}
L['en'] = dict(
    lang='en', title='LIVEnPERF Yei Edition · Quick start',
    top=('<a class="on" href="./">English</a><a href="es/">Español</a><a href="quick-start-yei-en.pdf">PDF (B/W print)</a>'
         '<a href="../manual/">Manual</a><a href="../cheat/">Control sheets</a><a href="../">Yei Edition</a>'),
    img='img/', h1='LIVEnPERF Yei Edition · Quick start',
    sub='Five synths in one firmware for the M-VAVE SMK-37 Pro and Elite (only these two keyboards). Version 0.3, a beta (test build).',
    what='What it is',
    what_p='The Yei Edition turns the keyboard into five synths. Switch it on and play: there is nothing to program first. '
           'Each synth has its own list of presets.',
    syn_th=('Synth', 'What it is', 'Presets'),
    syn=[('J-106', '80s six-voice poly with its chorus', '1–256'),
         ('J-MINI', 'three-oscillator mono with a 24 dB filter, for bass and leads', '1–24'),
         ('J-PRO', 'five-voice poly with modulation between its oscillators', '1–24'),
         ('J-FISA', '60s combo organ', '1–24'),
         ('J-C80', 'eight voices with two layers per note: brass, strings, pads', '1–24'),
         ('USER', 'your own sounds, of any of the five', '1–32')],
    same='The same on all five',
    same_l=['<b>8 knobs, 3 pages.</b> Pad 1 or KNOB BANK changes the page. The third page is always FX (K1 = VOLUME); a fourth, PADS, shows the 16 pads.',
            '<b>16 pads</b> are the synth\'s switches: bright is on, dim is off. On every synth: 1 KNOBS, 2 RANGE, 3 MANUAL, 16 SYNTH (next synth).',
            '<b>4 faders:</b> ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK switches them to FX: VOLUME, REV LEVEL, DLY LEVEL, DRIVE.',
            '<b>&lt; / &gt;:</b> previous / next preset of the synth you play. Held 0.6 s: previous / next synth.',
            '<b>PATCH:</b> pick a preset on the pads. Held about 1 s: MENU. <b>BT:</b> save. <b>ARP</b> and <b>HOLD</b> (NOTE REPEAT): arpeggiator and held notes.'],
    first='Your first ten minutes',
    first_l=['<b>Switch on.</b> The LIVEnPERF picture with “Yei Edition”, then the synth screen: the synth\'s name at the top left, the preset\'s name large, eight bars, and at the bottom the synth, PRESET and its number.',
             '<b>Play the keys.</b> Volume: press KNOB BANK twice (page FX), turn K1 (VOLUME), then press KNOB BANK twice more (PADS, then page 1).',
             '<b>Change preset.</b> Tap &gt; for the next one, &lt; to go back. After the last preset comes the first again.',
             '<b>Change synth.</b> Tap pad 16 (SYNTH): J-106 → J-MINI → J-PRO → J-FISA → J-C80, then USER once you have saved a sound there. Or hold &gt; / &lt;.',
             '<b>Turn K1.</b> Its bar moves; the name and value (0.0–10.0) show above. An asterisk (*) after the preset\'s name means changed, not saved.',
             '<b>Move F1 (ATTACK).</b> The screen shows the envelope for a moment. The fader starts to act when it passes the preset\'s own value (its arrow goes).',
             '<b>Save.</b> Tap BT: SAVED. The asterisk goes and a white EDITED tag appears.',
             '<b>Open MENU.</b> Hold PATCH about 1 s. K3 changes the tab, K4 or &lt; / &gt; the row, OCT− / OCT+ the value. Tap PATCH to leave.',
             '<b>Undo the save</b> (only if you want the factory sound back): hold SEQ REC 2 s, BACK TO FACTORY.'],
    three='Three things to remember',
    three_l=['<b>MENU:</b> hold PATCH about one second, until the screen says MENU. A short tap opens the PATCH browser (purple pads) instead.',
             '<b>Save:</b> tap BT. Unsaved changes are lost when you switch off or use &lt; / &gt;. Pad 16 and the PATCH pads warn first: NOT SAVED: AGAIN TO GO.',
             '<b>Lost?</b> Let go of every button, then tap PATCH until you see the eight bars again.'],
    lost='If you get lost',
    lost_l=['Let go of every button: FX, SCALE and GLOBE show a page only while you hold them.',
            'A question on the screen (it ends with ?): OCT− is NO, OCT+ is YES.',
            'Tap PATCH: it closes MENU and every other page. Purple pads (PATCH) or red pads (WRITE): tap PATCH again.',
            'Dark screen: touch any control. The first touch only wakes it.',
            'No sound: VOLUME (page FX, K1), the synth\'s level. Notes that do not stop: HOLD is on, press HOLD (NOTE REPEAT).',
            'Nothing is lost: MENU settings stay and a changed sound keeps its asterisk until you save it or load another preset.'],
    p2='The panel · SMK-37 Pro / Elite',
    p2note='Our own schematic drawing. Numbers match the table. What each control does on the synth screen.',
    th=('No.', 'Control', 'Tap or turn', 'Hold · other screens'),
    rows=[
        ('1', 'PITCH · MOD wheels', 'Pitch: bend, ±2 semitones. Mod: vibrato, on all five synths.', '—'),
        ('2', 'Screen', 'Synth, preset name (large; * = changed, not saved), the eight knob bars, PRESET and number, FADERS ENV / FX.', 'Dark after a while without use: the first touch only wakes it.'),
        ('3', 'K1–K8', 'The eight settings of the knob page shown (its name at the top right).', 'MENU: K3 tab, K4 row, K5–K8 value. FX, ARP, SCALE pages: K5–K8 set the values shown.'),
        ('4', 'Pads 1–3', '1 KNOBS: next knob page. 2 RANGE: the synth\'s octave (saved). 3 MANUAL: the envelope from where the faders stand.', 'The same on every synth.'),
        ('5', 'Pads 4–15', 'The synth\'s switches: bright = on, dim = off. Each synth has its own (page 3).', 'PATCH (purple): top row a page of 8, bottom row the preset. WRITE (red): the same for USER.'),
        ('6', 'Pad 16 SYNTH', 'Next synth (J-106 → … → J-C80 → USER), on the preset you played last there.', 'Unsaved edit: NOT SAVED: AGAIN TO GO; tap again within 2 s.'),
        ('7', 'Faders F1–F4', 'ATTACK, DECAY, SUSTAIN, RELEASE. A fader acts once it reaches the preset\'s value (▲ ▼ on screen).', 'FADER BANK on FX: VOLUME, REV LEVEL, DLY LEVEL, DRIVE.'),
        ('8', 'KNOB BANK', 'Next knob page (as pad 1): 1 → 2 → FX → PADS. Lit when you are not on page 1.', 'On the FX, ARP and SCALE pages and in MENU: opens / closes MENU.'),
        ('9', 'FADER BANK', 'What the faders set: ENV ↔ FX. Lit on FX; the footer shows which.', 'No jump: a fader takes over at its own position.'),
        ('10', '&lt; · &gt;', 'Previous / next preset of this synth; after the last, the first. MENU: row. FX, ARP, SCALE: page.', 'Held 0.6 s: previous / next synth.'),
        ('11', 'OCT− · OCT+', 'Octave down / up (HOLD on: the held chord). PATCH: 64 presets back / on, then the next synth. MENU: value.', 'Both held at power-on: HARDWARE CALIBRATION. Both 5 s: update mode (only when an installer asks).'),
        ('12', 'PATCH', 'PATCH browser on / off. From any other page or MENU: back to the synth screen.', 'About 1 s: MENU, from any screen.'),
        ('13', 'BT', 'Save over this preset: SAVED, EDITED tag.', '2 s: WRITE, save as a USER sound.'),
        ('14', 'SEQ REC', 'Nothing.', '2 s: back to factory (this preset).'),
        ('15', 'SEQ · SEQ PLAY', 'The synth\'s own functions (page 3).', 'Some work while held (page 3).'),
        ('16', 'ARP (button)', 'Arpeggiator on / off (lit while on). Not saved with the preset.', '0.6 s: its settings: mode, rate, octaves, gate… K2 = tempo. PATCH goes back.'),
        ('17', 'NOTE REP. = HOLD', 'HOLD: notes keep sounding after you let go, until you press it again. With ARP on, it keeps the arpeggio going.', 'Not saved with the preset.'),
        ('18', 'SCALE', 'Scale and chord keys. PATCH goes back.', 'Held + a key: that key becomes the root.'),
        ('19', 'FX', 'Effect pages (7): &lt; / &gt; page, K5–K8 values. PATCH goes back.', 'Held: the keys trigger performance effects.'),
        ('20', 'GLOBE', 'A page you do not need: tap PATCH.', 'Held: F4 key = TAP tempo, D4 = MIDI LEARN, F#3 mute, C4 unmute.'),
        ('21', 'CHORD · PARA', 'Not used: the screen says ON THE PANEL.', '—'),
        ('22', 'Keys (37)', 'Play the synth. Velocity is set per synth: MENU → VELO (CURVE, MIN, MAX).', '—'),
    ],
    p3='The five synths',
    p3note='Pad numbers: 1–8 top row, 9–16 bottom row. Grey rows are the same on all five. Small screens: the PADS page.',
    foot='LIVEnPERF Yei Edition is unofficial firmware, free (GPL-3.0-only) and without warranty. Beta: test your sounds before you play live. M-VAVE and SMK-37 are trademarks of their owners. Built on Jr-106 (FLM Firmware Lab), on Felucca (Leo Kuroshita) and its SMK-37 port (genkigenki).',
)

L['es'] = dict(
    lang='es', title='LIVEnPERF Yei Edition · Guía rápida',
    top=('<a href="../">English</a><a class="on" href="./">Español</a><a href="../quick-start-yei-es.pdf">PDF (impresión B/N)</a>'
         '<a href="../../manual/es/">Manual</a><a href="../../cheat/">Láminas de controles</a><a href="../../?lang=es">Yei Edition</a>'),
    img='../img/', h1='LIVEnPERF Yei Edition · Guía rápida',
    sub='Cinco sintetizadores en un solo firmware para el M-VAVE SMK-37 Pro y Elite (solo estos dos teclados). Versión 0.3, una beta (versión de prueba).',
    what='Qué es',
    what_p='La Yei Edition convierte el teclado en cinco sintetizadores. Lo enciendes y tocas: no hay nada que programar antes. '
           'Cada sinte tiene su propia lista de presets.',
    syn_th=('Sinte', 'Qué es', 'Presets'),
    syn=[('J-106', 'polifónico de seis voces de los 80, con su chorus', '1–256'),
         ('J-MINI', 'monofónico de tres osciladores con filtro de 24 dB, para bajos y leads', '1–24'),
         ('J-PRO', 'polifónico de cinco voces con modulación entre sus osciladores', '1–24'),
         ('J-FISA', 'órgano combo de los 60', '1–24'),
         ('J-C80', 'ocho voces con dos capas por nota: bronces, cuerdas, pads', '1–24'),
         ('USER', 'tus propios sonidos, de cualquiera de los cinco', '1–32')],
    same='Igual en los cinco',
    same_l=['<b>8 perillas, 3 páginas.</b> El pad 1 o KNOB BANK cambia la página. La tercera página siempre es FX (K1 = VOLUME); una cuarta, PADS, muestra los 16 pads.',
            '<b>16 pads:</b> son los interruptores del sinte: brillante es encendido, tenue es apagado. En todos los sintes: 1 KNOBS, 2 RANGE, 3 MANUAL, 16 SYNTH (sinte siguiente).',
            '<b>4 faders:</b> ATTACK, DECAY, SUSTAIN, RELEASE. FADER BANK los pasa a FX: VOLUME, REV LEVEL, DLY LEVEL, DRIVE.',
            '<b>&lt; / &gt;:</b> preset anterior / siguiente del sinte que tocas. Mantenido 0,6 s: sinte anterior / siguiente.',
            '<b>PATCH:</b> elige un preset en los pads. Mantenido 1 s aprox.: MENU. <b>BT:</b> guarda. <b>ARP</b> y <b>HOLD</b> (NOTE REPEAT): arpegiador y notas sostenidas.'],
    first='Tus primeros diez minutos',
    first_l=['<b>Enciende.</b> La imagen de LIVEnPERF con “Yei Edition” y luego la pantalla del sinte: el nombre del sinte arriba a la izquierda, el nombre del preset en grande, ocho barras, y abajo el sinte, PRESET y su número.',
             '<b>Toca las teclas.</b> Volumen: presiona KNOB BANK dos veces (página FX), gira K1 (VOLUME) y presiona KNOB BANK dos veces más (PADS y luego la página 1).',
             '<b>Cambia de preset.</b> Toca &gt; para el siguiente y &lt; para volver. Después del último preset viene otra vez el primero.',
             '<b>Cambia de sinte.</b> Toca el pad 16 (SYNTH): J-106 → J-MINI → J-PRO → J-FISA → J-C80, y USER si ya guardaste un sonido ahí. O mantén &gt; / &lt;.',
             '<b>Gira K1.</b> Su barra se mueve; arriba se ven el nombre y el valor (0.0–10.0). Un asterisco (*) después del nombre del preset quiere decir que cambiaste el sonido y no lo guardaste.',
             '<b>Mueve F1 (ATTACK).</b> La pantalla muestra la envolvente un momento. El fader empieza a actuar cuando pasa por el valor del preset (su flecha se va).',
             '<b>Guarda.</b> Toca BT: SAVED. El asterisco se va y aparece la etiqueta blanca EDITED.',
             '<b>Abre MENU.</b> Mantén PATCH 1 s aprox. K3 cambia la pestaña, K4 o &lt; / &gt; la fila, OCT− / OCT+ el valor. Toca PATCH para salir.',
             '<b>Deshaz lo guardado</b> (solo si quieres el sonido de fábrica): mantén SEQ REC 2 s, BACK TO FACTORY.'],
    three='Tres cosas para recordar',
    three_l=['<b>MENU:</b> mantén PATCH un segundo aprox., hasta que la pantalla diga MENU. Un toque corto abre el navegador PATCH (pads morados).',
             '<b>Guardar:</b> toca BT. Lo que no guardas se pierde al apagar o con &lt; / &gt;. El pad 16 y los pads de PATCH avisan antes: NOT SAVED: AGAIN TO GO.',
             '<b>¿Te perdiste?</b> Suelta todos los botones y toca PATCH hasta ver otra vez las ocho barras.'],
    lost='Si te pierdes',
    lost_l=['Suelta todos los botones: FX, SCALE y GLOBE muestran una página solo mientras los mantienes.',
            'Una pregunta en la pantalla (termina en ?): OCT− es NO, OCT+ es SÍ.',
            'Toca PATCH: cierra MENU y las demás páginas. Pads morados (PATCH) o rojos (WRITE): toca PATCH otra vez.',
            'Pantalla oscura: toca cualquier control. El primer toque solo la despierta.',
            'Sin sonido: VOLUME (página FX, K1), el nivel del sinte. Notas que no paran: HOLD está activo, presiona HOLD (NOTE REPEAT).',
            'No pierdes nada: los ajustes de MENU quedan y un sonido cambiado conserva su asterisco hasta que lo guardes o cargues otro preset.'],
    p2='El panel · SMK-37 Pro / Elite',
    p2note='Dibujo esquemático propio. Los números corresponden a la tabla. Lo que hace cada control en la pantalla del sinte.',
    th=('N.º', 'Control', 'Toque o giro', 'Mantener · otras pantallas'),
    rows=[
        ('1', 'Ruedas PITCH · MOD', 'Pitch: pitch bend, ±2 semitonos. Mod: vibrato, en los cinco sintes.', '—'),
        ('2', 'Pantalla', 'Sinte, nombre del preset (grande; * = cambiado, sin guardar), las ocho barras, PRESET y número, FADERS ENV / FX.', 'Se oscurece tras un rato sin uso: el primer toque solo la despierta.'),
        ('3', 'K1–K8', 'Los ocho ajustes de la página de perillas que se ve (su nombre arriba a la derecha).', 'MENU: K3 pestaña, K4 fila, K5–K8 valor. Páginas FX, ARP, SCALE: K5–K8 ajustan los valores que se ven.'),
        ('4', 'Pads 1–3', '1 KNOBS: siguiente página de perillas. 2 RANGE: la octava del sinte (se guarda). 3 MANUAL: la envolvente desde donde están los faders.', 'Iguales en todos los sintes.'),
        ('5', 'Pads 4–15', 'Los interruptores del sinte: brillante = encendido, tenue = apagado. Cada sinte tiene los suyos (página 3).', 'PATCH (morado): arriba una página de 8, abajo el preset. WRITE (rojo): lo mismo para USER.'),
        ('6', 'Pad 16 SYNTH', 'Sinte siguiente (J-106 → … → J-C80 → USER), en el preset que tocaste por última vez ahí.', 'Cambio sin guardar: NOT SAVED: AGAIN TO GO; toca otra vez antes de 2 s.'),
        ('7', 'Faders F1–F4', 'ATTACK, DECAY, SUSTAIN, RELEASE. Un fader actúa cuando llega al valor del preset (▲ ▼ en pantalla).', 'FADER BANK en FX: VOLUME, REV LEVEL, DLY LEVEL, DRIVE.'),
        ('8', 'KNOB BANK', 'Siguiente página de perillas (como el pad 1): 1 → 2 → FX → PADS. Encendido si no estás en la página 1.', 'En las páginas FX, ARP y SCALE y en MENU: abre / cierra MENU.'),
        ('9', 'FADER BANK', 'Qué ajustan los faders: ENV ↔ FX. Encendido en FX; el pie de pantalla dice cuál.', 'Un fader toma el control desde su propia posición: sin saltos.'),
        ('10', '&lt; · &gt;', 'Preset anterior / siguiente de este sinte; después del último, el primero. MENU: fila. FX, ARP, SCALE: página.', 'Mantenido 0,6 s: sinte anterior / siguiente.'),
        ('11', 'OCT− · OCT+', 'Octava abajo / arriba (HOLD activo: el acorde sostenido). PATCH: 64 presets atrás / adelante, luego el sinte siguiente. MENU: valor.', 'Los dos al encender: HARDWARE CALIBRATION. Los dos 5 s: modo de actualización (solo si un instalador lo pide).'),
        ('12', 'PATCH', 'Navegador PATCH sí / no. Desde cualquier otra página o MENU: vuelve a la pantalla del sinte.', '1 s aprox.: MENU, desde cualquier pantalla.'),
        ('13', 'BT', 'Guarda sobre este preset: SAVED, etiqueta EDITED.', '2 s: WRITE, guardar como sonido USER.'),
        ('14', 'SEQ REC', 'Nada.', '2 s: volver a fábrica (este preset).'),
        ('15', 'SEQ · SEQ PLAY', 'Las funciones propias del sinte (página 3).', 'Algunas actúan mientras lo mantienes (página 3).'),
        ('16', 'ARP (botón)', 'Arpegiador sí / no (encendido mientras está activo). No se guarda en el preset.', '0,6 s: sus ajustes: modo, velocidad, octavas, duración… K2 = tempo. PATCH vuelve.'),
        ('17', 'NOTE REP. = HOLD', 'HOLD: las notas siguen sonando al soltar, hasta que lo presionas otra vez. Con ARP activo, mantiene el arpegio.', 'No se guarda en el preset.'),
        ('18', 'SCALE', 'Escala y teclas de acorde. PATCH vuelve.', 'Mantenido + una tecla: esa tecla pasa a ser la tónica.'),
        ('19', 'FX', 'Páginas de efectos (7): &lt; / &gt; página, K5–K8 valores. PATCH vuelve.', 'Mantenido: las teclas disparan efectos de interpretación.'),
        ('20', 'GLOBE', 'Una página que no necesitas: toca PATCH.', 'Mantenido: tecla F4 = TAP tempo, D4 = MIDI LEARN, F#3 silencia, C4 quita el silencio.'),
        ('21', 'CHORD · PARA', 'No se usan: la pantalla dice ON THE PANEL.', '—'),
        ('22', 'Teclas (37)', 'Tocan el sinte. La velocidad se ajusta por sinte: MENU → VELO (CURVE, MIN, MAX).', '—'),
    ],
    p3='Los cinco sintetizadores',
    p3note='Números de pad: 1–8 fila de arriba, 9–16 fila de abajo. Las filas grises son iguales en los cinco. Pantallas pequeñas: la página PADS.',
    foot='LIVEnPERF Yei Edition es un firmware no oficial, gratuito (GPL-3.0-only) y sin garantía. Beta: prueba tus sonidos antes de tocar en vivo. M-VAVE y SMK-37 son marcas de sus dueños. Hecho sobre Jr-106 (FLM Firmware Lab), sobre Felucca (Leo Kuroshita) y su port al SMK-37 (genkigenki).',
)

SYN = ['J-106', 'J-MINI', 'J-PRO', 'J-FISA', 'J-C80']
SHOTS = ['j106_vcf.png', 'jmono.png', 'jfive.png', 'jcombo.png', 'j80_layers.png']
PADSHOTS = ['pads_j106.png', 'pads_jmono.png', 'pads_jfive.png', 'pads_jcombo.png', 'pads_j80.png']

# (label, [5 cells] or a single string for a grey row that spans all five)
S_EN = [
    ('Presets · voices', ['1–256 · 6 voices', '1–24 · 1 voice (mono)', '1–24 · 5 voices', '1–24 · organ', '1–24 · 8 voices, 2 layers']),
    ('Knob page 1', ['<b>VCF:</b> FREQ, RES, ENV, KYBD, VCF LFO, HPF, LFO RATE, LFO DELAY',
                     '<b>OSC:</b> OSC 2 WAVE, LFO DELAY, PULSE WIDTH, DETUNE, OSC 2 LEVEL, OSC 3 LEVEL, GLIDE, MIXER DRIVE',
                     '<b>OSC:</b> LFO DELAY, UNI DETUNE, OSC B TUNE, OSC B LEVEL, PULSE WIDTH, GLIDE, TUNE, LEVEL',
                     '<b>VOICES:</b> SPREAD, SUB 16\', BODY 8\' 4\', TOP, PERCUSSION, KEY CLICK, DRIVE, LEVEL',
                     '<b>LAYERS:</b> CHORUS, LFO DELAY, DETUNE II, BALANCE, PULSE WIDTH, PWM, TREMOLO, GLIDE']),
    ('Knob page 2', ['<b>DCO:</b> DCO LFO, PWM, SUB, NOISE, VCA LEVEL, PORTA, TUNE, (K8 empty)',
                     '<b>FILTER:</b> CUTOFF, EMPHASIS, CONTOUR, LFO &gt; FILTER, LFO RATE, LFO &gt; PITCH, TUNE, LEVEL',
                     '<b>MOD+FLT:</b> CUTOFF, RESONANCE, FILTER ENV, POLY MOD, LFO &gt; AMP, LFO RATE, LFO &gt; PITCH, LFO &gt; FILTER',
                     '<b>VIBRATO:</b> VIB DEPTH, VIB RATE, (K3 empty), VIB DELAY, CHORUS, REVERB, TREMOLO, GLIDE',
                     '<b>FILTER:</b> BRILLIANCE, RESONANCE, HPF, INITIAL LVL, ATTACK LVL, LFO RATE, LFO &gt; PITCH, LFO &gt; FILTER']),
    ('Pages 3 · 4', '<b>FX</b> (all five): VOLUME, REV TYPE, REV LEVEL, DLY TYPE, DLY TIME, DLY LEVEL, DRIVE, INSERT. VOLUME, REV TYPE, DLY TYPE, DLY TIME and TUNE are keyboard settings (teal on screen): they stay when you change preset. <b>PADS:</b> the 16 pads with their names and state; the knobs still set FX.'),
    ('Pads 1–3', '1 KNOBS: next knob page · 2 RANGE: the synth\'s octave, saved with the preset · 3 MANUAL: the envelope from where the faders stand.'),
    ('Pads 4–8', ['4 PULSE · 5 SAW · 6 PWM: LFO / MAN · 7 ENV + / − · 8 VCA: ENV / GATE',
                  '4–7 OSC 1 wave: SAW, TRI, SQR, PULSE · 8 GLIDE',
                  '4 A SAW · 5 A PULSE · 6 SYNC · 7 B SAW · 8 B TRI',
                  '4 VIB ON · 5 PERC · 6 ROTARY (OFF, SLOW, FAST) · 7 BASS · 8 SOLO (registration)',
                  '4–6 layer I: SAW, PULSE, SINE · 7–8 layer II: SAW, PULSE']),
    ('Pads 9–13', ['9–12 CHORUS OFF, I, II, I+II · 13 LFO TRIG',
                   '9 OSC 2 +7 · 10 OSC 2 +12 · 11 OSC 2 −12 (again: unison) · 12 LEGATO · 13 LFO TRIG',
                   '9 B PULSE · 10 B LO FREQ · 11 PM&gt;FREQ · 12 PM&gt;PW · 13 PM&gt;FILT',
                   '9–13 registrations: GARAGE, SKA, SURF, PSYCH, BRIGHT',
                   '9 layer II SINE · 10 UNISON · 11 CHORUS · 12 MONO · 13 LFO TRIG']),
    ('Pads 14 · 15', ['14 GLIDE · 15 UNISON', '14 OSC 3 · 15 LFO WAVE', '14 GLIDE · 15 LFO WAVE',
                      '14 DEEP · 15 MELLOW (registrations)', '14 GLIDE · 15 LFO WAVE']),
    ('Pad 16', 'SYNTH: the next synth, J-106 → J-MINI → J-PRO → J-FISA → J-C80 → USER, on the preset you played last there.'),
    ('SEQ', ['tap: chorus OFF → I → II → I+II; hold 0.7 s: chorus OFF',
             'hold: glide the other way while held',
             'hold: vibrato',
             'hold: ROTARY FAST',
             'hold: TOUCH (filter opens, vibrato)']),
    ('SEQ PLAY', ['tap: next arpeggio mode; hold 0.7 s: ARP OFF',
                  'hold: vibrato',
                  'tap: UNISON on / off',
                  'tap: ROTARY SLOW ↔ FAST',
                  'tap: swaps the balance I ↔ II']),
    ('Mod wheel', 'Vibrato on all five.'),
    ('Velocity', ['factory: OFF (same level)', 'factory: HARD', 'factory: HARD', 'factory: HARD', 'factory: HARD']),
    ('Faders', 'F1–F4: ATTACK, DECAY, SUSTAIN, RELEASE on all five. FADER BANK: ENV ↔ FX (VOLUME, REV LEVEL, DLY LEVEL, DRIVE). MANUAL (pad 3) makes all four act at once. Velocity per synth: MENU → VELO: CURVE (LINEAR, SOFT, HARD, S, OFF), MIN, MAX.'),
]
S_ES = [
    ('Presets · voces', ['1–256 · 6 voces', '1–24 · 1 voz (mono)', '1–24 · 5 voces', '1–24 · órgano', '1–24 · 8 voces, 2 capas']),
    ('Perillas, página 1', S_EN[1][1]),
    ('Perillas, página 2', [S_EN[2][1][0].replace('(K8 empty)', '(K8 vacía)')] + S_EN[2][1][1:3]
     + [S_EN[2][1][3].replace('(K3 empty)', '(K3 vacía)')] + S_EN[2][1][4:]),
    ('Páginas 3 · 4', '<b>FX</b> (los cinco): VOLUME, REV TYPE, REV LEVEL, DLY TYPE, DLY TIME, DLY LEVEL, DRIVE, INSERT. VOLUME, REV TYPE, DLY TYPE, DLY TIME y TUNE son ajustes del teclado (turquesa en pantalla): quedan igual al cambiar de preset. <b>PADS:</b> los 16 pads con su nombre y estado; las perillas siguen ajustando FX.'),
    ('Pads 1–3', '1 KNOBS: siguiente página de perillas · 2 RANGE: la octava del sinte, se guarda en el preset · 3 MANUAL: la envolvente desde donde están los faders.'),
    ('Pads 4–8', ['4 PULSE · 5 SAW · 6 PWM: LFO / MAN · 7 ENV + / − · 8 VCA: ENV / GATE',
                  '4–7 onda del OSC 1: SAW, TRI, SQR, PULSE · 8 GLIDE',
                  '4 A SAW · 5 A PULSE · 6 SYNC · 7 B SAW · 8 B TRI',
                  '4 VIB ON · 5 PERC · 6 ROTARY (OFF, SLOW, FAST) · 7 BASS · 8 SOLO (registro)',
                  '4–6 capa I: SAW, PULSE, SINE · 7–8 capa II: SAW, PULSE']),
    ('Pads 9–13', ['9–12 CHORUS OFF, I, II, I+II · 13 LFO TRIG',
                   '9 OSC 2 +7 · 10 OSC 2 +12 · 11 OSC 2 −12 (otra vez: unísono) · 12 LEGATO · 13 LFO TRIG',
                   '9 B PULSE · 10 B LO FREQ · 11 PM&gt;FREQ · 12 PM&gt;PW · 13 PM&gt;FILT',
                   '9–13 registros: GARAGE, SKA, SURF, PSYCH, BRIGHT',
                   '9 capa II SINE · 10 UNISON · 11 CHORUS · 12 MONO · 13 LFO TRIG']),
    ('Pads 14 · 15', ['14 GLIDE · 15 UNISON', '14 OSC 3 · 15 LFO WAVE', '14 GLIDE · 15 LFO WAVE',
                      '14 DEEP · 15 MELLOW (registros)', '14 GLIDE · 15 LFO WAVE']),
    ('Pad 16', 'SYNTH: el sinte siguiente, J-106 → J-MINI → J-PRO → J-FISA → J-C80 → USER, en el preset que tocaste por última vez ahí.'),
    ('SEQ', ['toque: chorus OFF → I → II → I+II; mantener 0,7 s: chorus OFF',
             'mantener: el glide al revés mientras lo mantienes',
             'mantener: vibrato',
             'mantener: ROTARY FAST',
             'mantener: TOUCH (abre el filtro, vibrato)']),
    ('SEQ PLAY', ['toque: siguiente modo de arpegio; mantener 0,7 s: ARP OFF',
                  'mantener: vibrato',
                  'toque: UNISON sí / no',
                  'toque: ROTARY SLOW ↔ FAST',
                  'toque: invierte el balance I ↔ II']),
    ('Rueda MOD', 'Vibrato en los cinco.'),
    ('Velocidad', ['de fábrica: OFF (mismo nivel)', 'de fábrica: HARD', 'de fábrica: HARD', 'de fábrica: HARD', 'de fábrica: HARD']),
    ('Faders', 'F1–F4: ATTACK, DECAY, SUSTAIN, RELEASE en los cinco. FADER BANK: ENV ↔ FX (VOLUME, REV LEVEL, DLY LEVEL, DRIVE). MANUAL (pad 3) hace que los cuatro actúen de inmediato. Velocidad por sinte: MENU → VELO: CURVE (LINEAR, SOFT, HARD, S, OFF), MIN, MAX.'),
]

def page(t):
    syn_rows = S_EN if t['lang'] == 'en' else S_ES
    h = [f'<!DOCTYPE html>\n<html lang="{t["lang"]}"><head><meta charset="utf-8">'
         f'<meta name="viewport" content="width=device-width, initial-scale=1"><title>{t["title"]}</title>'
         '\n<!-- Yei Edition 0.3 (beta). Built by src/build.py; content checked against firmware 0.3 (85179ed): '
         'yei/README.md, yei/CHANGELOG.md and yei/firmware/src (yei_panels_*.c; jr106.c: pad 3 MANUAL, pad 16 SYNTH, '
         'HOLD on NOTE REPEAT, ARP button held 600 ms, < > held 600 ms, BT / SEQ REC held 2 s; menu_items.c: MENU > VELO). -->\n'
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
    half = 10
    hd = '<tr>' + ''.join(f'<th>{x}</th>' for x in t['th']) + '</tr>'
    h.append('<div class="legend">')
    for part in (rows[:half], rows[half:]):
        h.append('<table>' + hd + ''.join(
            f'<tr><td class="n">{n}</td><td class="c">{c}</td><td>{a}</td><td>{b}</td></tr>' for n, c, a, b in part) + '</table>')
    h.append('</div>\n')
    h.append(f'<div class="foot">{t["foot"]}</div>\n</section>\n')
    # page 3
    h.append('<section class="page">\n')
    h.append(f'<div class="dev-head"><h2>{t["p3"]}</h2><span class="note">{t["p3note"]}</span></div>\n')
    h.append('<div class="shots">' + ''.join(
        f'<figure><span><img src="{t["img"]}{f}" alt="{s}"><img src="{t["img"]}{g}" alt="{s} PADS"></span>{s}</figure>'
        for s, f, g in zip(SYN, SHOTS, PADSHOTS)) + '</div>\n')
    h.append('<table class="syn syn-t"><tr><th style="width:18mm"></th>' + ''.join(f'<th>{s}</th>' for s in SYN) + '</tr>')
    for lab, cells in syn_rows:
        if isinstance(cells, str):
            h.append(f'<tr><td class="g">{lab}</td><td class="all" colspan="5">{cells}</td></tr>')
        else:
            h.append(f'<tr><td class="g">{lab}</td>' + ''.join(f'<td>{c}</td>' for c in cells) + '</tr>')
    h.append('</table>\n')
    h.append(f'<div class="foot">{t["foot"]}</div>\n</section>\n')
    h.append('</body></html>\n')
    return ''.join(h)


if __name__ == '__main__':
    open(os.path.join(OUT, 'index.html'), 'w', encoding='utf-8').write(page(L['en']))
    open(os.path.join(OUT, 'es', 'index.html'), 'w', encoding='utf-8').write(page(L['es']))
    print('ok')
