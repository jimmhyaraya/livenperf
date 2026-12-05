import sys, subprocess, os, shutil
import pathlib

import re as _re
def _nowrap(s):   # keep FM-1, M-VAVE and the like on one line (Jim: "FM-" / "1" split across lines)
    pat=_re.compile(r'M-VAVE FM-1|FM-1-transporter|M-VAVE|FM-1|GPL-3\.0|RP2040')
    out,pos=[],0
    for m in _re.finditer(r'<(title|script|style|svg)\b.*?</\1>|<[^>]+>',s,_re.S):
        out.append(pat.sub(lambda k:'<span class="nw">'+k.group(0)+'</span>',s[pos:m.start()])); out.append(m.group(0)); pos=m.end()
    out.append(pat.sub(lambda k:'<span class="nw">'+k.group(0)+'</span>',s[pos:]))
    return ''.join(out).replace('</style>','.nw{white-space:nowrap}\n</style>',1)
D=str(pathlib.Path(__file__).resolve().parents[2]/'docs/manual/nav')+'/'
os.makedirs(D+'img',exist_ok=True)
CSS='''
:root { --bg:#f4f4f1; --paper:#fff; --fg:#1b1b1d; --dim:#5d5d63; --rule:#dcdcd6; --accent:#2f6fdf; --cl:#f2f2ee; --clb:#c9c9c2;
        --lbtext:#123a80; --back:#fff3e0; --backb:#c27700; --hub:#e8f0ff; color-scheme: light; }
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) { --bg:#141416; --paper:#1c1c1f; --fg:#ececee; --dim:#a1a1a8;
  --rule:#33333a; --accent:#6ea1ff; --cl:#202024; --clb:#3a3a42; --lbtext:#cfe0ff; --back:#2b2214; --backb:#ffb547; --hub:#18233a; color-scheme: dark; } }
:root[data-theme="dark"] { --bg:#141416; --paper:#1c1c1f; --fg:#ececee; --dim:#a1a1a8; --rule:#33333a; --accent:#6ea1ff; --cl:#202024;
  --clb:#3a3a42; --lbtext:#cfe0ff; --back:#2b2214; --backb:#ffb547; --hub:#18233a; color-scheme: dark; }
* { box-sizing: border-box; }
body { margin:0; background:var(--bg); color:var(--fg); font:16px/1.6 -apple-system, BlinkMacSystemFont, "Segoe UI", Arial, sans-serif; }
header, .txt, footer { max-width: 860px; margin: 0 auto; padding: 0 16px; }
header { padding-top: 32px; }
header h1 { margin: 0; font-size: 1.9rem; }
header p { margin: 4px 0 0; color: var(--dim); }
a { color: var(--accent); }
h2 { font-size: 1.35rem; margin: 30px 0 10px; padding-bottom: 6px; border-bottom: 1px solid var(--rule); }
.btn { display:inline-block; padding:0 6px; border-radius:5px; background:var(--paper); border:1px solid var(--rule);
       font:600 .82em/1.6 ui-monospace, Menlo, Consolas, monospace; white-space:nowrap; }
.tools { position: sticky; top: 0; z-index: 2; display:flex; gap:8px; align-items:center; padding:8px 16px; background:var(--bg);
         border-bottom:1px solid var(--rule); font-size:.9rem; }
.tools button { font:inherit; padding:4px 12px; border-radius:8px; border:1px solid var(--rule); background:var(--paper); color:var(--fg); cursor:pointer; }
.tools button.on { border-color: var(--accent); color: var(--accent); font-weight: 600; }
.map { overflow: auto; padding: 12px 16px; }
.map svg { display:block; height:auto; }
.navmap { font-family: -apple-system, "Segoe UI", Arial, sans-serif; }
.navmap .cl rect { fill: var(--cl); stroke: var(--clb); stroke-width: 1.5; }
.navmap .cl text { font-size: 17px; font-weight: 700; fill: var(--fg); }
.navmap .nd rect { fill: var(--paper); stroke: #8a8a90; }
.navmap .nd text { font: 700 13px ui-monospace, Menlo, Consolas, monospace; text-anchor: middle; fill: var(--fg); }
.navmap .nd image { image-rendering: pixelated; }
.navmap .note rect { fill: var(--hub); stroke: var(--accent); stroke-width: 2; }
.navmap .note.back rect { fill: var(--back); stroke: var(--backb); }
.navmap .note text { font-size: 16px; font-weight: 700; text-anchor: middle; fill: var(--fg); }
.navmap .note text.sm { font-size: 13px; font-weight: 400; }
.navmap .ed { fill: none; stroke: var(--accent); stroke-width: 1.6; }
.navmap .ah { fill: var(--accent); }
.navmap .lb rect { fill: var(--paper); stroke: var(--accent); stroke-width: .8; }
.navmap .lb text { font: 600 12px ui-monospace, Menlo, Consolas, monospace; text-anchor: middle; fill: var(--lbtext); }
.navmap .rownote { font-size: 13px; fill: var(--dim); }
ul.g { padding-left: 1.2em; } ul.g li { margin: 2px 0; }
footer { padding: 24px 16px 48px; color: var(--dim); font-size: .88rem; border-top: 1px solid var(--rule); margin-top: 40px; }
@media (max-width: 600px) { header h1 { font-size: 1.5rem; } }
'''
JS='''<script>
(function () {
  var maps = document.querySelectorAll('.map svg');
  function zoom(z) {
    maps.forEach(function (s) {
      var w = +s.getAttribute('width');
      s.style.width = (z === 'fit' ? Math.min(w, s.parentNode.clientWidth - 32) : w * z) + 'px';
    });
    document.querySelectorAll('.tools button').forEach(function (b) { b.classList.toggle('on', b.dataset.z === String(z)); });
  }
  document.querySelectorAll('.tools button').forEach(function (b) {
    b.addEventListener('click', function () { zoom(b.dataset.z === 'fit' ? 'fit' : +b.dataset.z); });
  });
  zoom('fit');
})();
</script>'''
TXT={'en':dict(lang='en',title='LIVEnPERF Navigation Map',h1='Annex: navigation map',
  sub='Every screen of LIVEnPERF 0.4 and the button that leads from one to the next · <a href="../">Back to the manual</a> · <a href="es.html">Español</a>',
  read='''<h2>How to read it</h2>
<p>Each box is a real screen, captured from the firmware itself (REH mode, a song with two parts and a setlist of three). Each arrow is a button: <span class="btn">HOME</span> is a tap, <b>HOME hold</b> is pressing it about one second, <b>HOME hold 3 s</b> three seconds. The arrows were found by running the firmware and pressing every button on every screen.</p>
<ul class="g">
<li><b>Any screen in REH</b> (blue oval): from every screen except STAGE, the buttons EDIT, ENV, LFO, FX, SEL, ARP and GLO open their pages; SEQ opens GROOVES; HOME held 3 s goes to SHOW.</li>
<li><b>The tree.</b> Every screen has one place above it, whatever the way in: STAGE &gt; SETLIST (and SONGS) &gt; SONG (and NAME) &gt; PARTS &gt; SOUNDS (and LIBRARY, USER, GROOVES) &gt; the sound pages. A small pick of five bars at the right of the footer, the LIVEnPERF mark, shows the level you are on. <span class="btn">SAVE</span> goes one level down, into what is on the screen; <span class="btn">HOME</span> goes one level up. In REH, turning <b>PRESETS</b> also moves one level a click (clockwise down, counterclockwise up) through STAGE, SETLIST, SONG, PARTS, SOUNDS and EDIT (not drawn as arrows). The GLO pages go up to STAGE. STAGE is the top.</li>
<li><b>Menu</b>: the unit's settings open from GLO &gt; SETUP with <span class="btn">SAVE</span>; <span class="btn">HOME</span> closes them, back on SETUP. Holding HOME opens no menu.</li>
<li>A box with a title groups pages that <span class="btn">SELECT</span> moves between: SELECT + is the next page, SELECT − the previous one.</li>
<li>Buttons that act without changing the screen are not drawn. On STAGE: <span class="btn">ENV</span> / <span class="btn">LFO</span> previous / next part, <span class="btn">EDIT</span> / <span class="btn">GLO</span> previous / next song, <span class="btn">REC</span> tap tempo, <span class="btn">PLAY</span>. Anywhere: <span class="btn">SAVE</span> held 1 s saves the song; <b>ALGORITHM</b> picks the track (T1, T2, T3, DR).</li>
</ul>''',
  p1='<h2>1. Songs, stage and Show</h2>', p2='<h2>2. Sound pages and GLO pages</h2><p>Each row is opened by its button from any screen in REH. EDIT also opens from SOUNDS (SAVE). HOME on any of them goes up to SOUNDS (with no song loaded: SETLIST); on the GLO pages, up to STAGE.</p>',
  tools='Zoom', fit='Fit'),
 'es':dict(lang='es',title='LIVEnPERF Mapa de navegación',h1='Anexo: mapa de navegación',
  sub='Todas las pantallas de LIVEnPERF 0.4 y el botón que lleva de una a otra · <a href="../es/">Volver al manual</a> · <a href="index.html">English</a>',
  read='''<h2>Cómo leerlo</h2>
<p>Cada cuadro es una pantalla real, capturada del propio firmware (modo REH, una canción con dos partes y un setlist de tres). Cada flecha es un botón: <span class="btn">HOME</span> es un toque, <b>HOME hold</b> es mantenerlo cerca de un segundo, <b>HOME hold 3 s</b> tres segundos. Las flechas se obtuvieron ejecutando el firmware y probando cada botón en cada pantalla.</p>
<ul class="g">
<li><b>Cualquier pantalla en REH</b> (óvalo azul): desde cualquier pantalla salvo ESCENARIO (STAGE), los botones EDIT, ENV, LFO, FX, SEL, ARP y GLO abren sus páginas; SEQ abre GROOVES; mantener HOME 3 s pasa a SHOW.</li>
<li><b>El árbol.</b> Cada pantalla tiene un solo lugar arriba, sin importar cómo se llegó: ESCENARIO &gt; SETLIST (y SONGS) &gt; SONG (y NAME) &gt; PARTS &gt; SOUNDS (y LIBRARY, USER, GROOVES) &gt; las páginas del sonido. Una pequeña púa de cinco barras a la derecha del pie, la marca de LIVEnPERF, muestra el nivel en que se está. <span class="btn">SAVE</span> baja un nivel, entra en lo que está en pantalla; <span class="btn">HOME</span> sube un nivel. En REH, girar <b>PRESETS</b> también mueve un nivel por clic (horario baja, antihorario sube) por ESCENARIO, SETLIST, SONG, PARTS, SOUNDS y EDIT (no se dibuja con flechas). Las páginas GLO suben a ESCENARIO. ESCENARIO es la cima.</li>
<li><b>Menú</b>: los ajustes del equipo se abren desde GLO &gt; SETUP con <span class="btn">SAVE</span>; <span class="btn">HOME</span> los cierra y vuelve a SETUP. Mantener HOME ya no abre ningún menú.</li>
<li>Un recuadro con título agrupa páginas que se recorren con <span class="btn">SELECT</span>: SELECT + es la página siguiente y SELECT − la anterior.</li>
<li>No se dibujan los botones que actúan sin cambiar de pantalla. En ESCENARIO: <span class="btn">ENV</span> / <span class="btn">LFO</span> parte anterior / siguiente, <span class="btn">EDIT</span> / <span class="btn">GLO</span> canción anterior / siguiente, <span class="btn">REC</span> tap tempo, <span class="btn">PLAY</span>. En cualquier lugar: mantener <span class="btn">SAVE</span> 1 s guarda la canción; <b>ALGORITHM</b> elige la pista (T1, T2, T3, DR).</li>
</ul>''',
  p1='<h2>1. Canciones, escenario y Show</h2>', p2='<h2>2. Páginas del sonido y páginas GLO</h2><p>Cada fila se abre con su botón desde cualquier pantalla en REH. EDIT también se abre desde SOUNDS (SAVE). HOME en cualquiera de ellas sube a SOUNDS (sin canción cargada: SETLIST); en las páginas GLO, sube a ESCENARIO.</p>',
  tools='Zoom', fit='Ajustar')}
FOOT='''<footer>LIVEnPERF by Jimmhy Araya, based on SLOOP (isod89) and Felucca (Leo Kuroshita, Hügelton Instruments) · <a href="https://www.gnu.org/licenses/gpl-3.0.html">GPL-3.0</a> · <a href="https://github.com/jimmhyaraya/livenperf">Source code</a><br>M-VAVE and FM-1 are trademarks of their respective owners. LIVEnPERF is not affiliated with or endorsed by them.</footer>'''
for L,fn in [('en','index.html'),('es','es.html')]:
    t=TXT[L]
    subprocess.run(['python3','render.py',L,f'nav_{L}.svg','img/'],check=True)
    subprocess.run(['python3','render2.py',L,f'fam_{L}.svg','img/'],check=True)
    h=f'''<!doctype html>
<!-- SPDX-License-Identifier: GPL-3.0-only -->
<html lang="{L}"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{t["title"]}</title><style>{CSS}</style></head><body>
<header><h1>{t["h1"]}</h1><p>{t["sub"]}</p></header>
<div class="txt">{t["read"]}</div>
<div class="tools">{t["tools"]}: <button data-z="fit">{t["fit"]}</button><button data-z="0.5">50 %</button><button data-z="1">100 %</button></div>
<div class="txt">{t["p1"]}</div>
<div class="map">{open(f"nav_{L}.svg").read()}</div>
<div class="txt">{t["p2"]}</div>
<div class="map">{open(f"fam_{L}.svg").read()}</div>
{FOOT}
{JS}
</body></html>'''
    open(D+fn,'w').write(_nowrap(h))
for f in os.listdir('pub/img'): shutil.copy('pub/img/'+f, D+'img/'+f)
print('ok')
