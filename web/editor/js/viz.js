// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor: the sound panel's pictures and knobs (0.19, Jim 2026-12-13: "faltan pantallitas de gráficos").
// Nothing here talks to the unit: the pictures are drawn from the values the panel holds, by the labels the unit gives
// each parameter (DESC), so they follow any engine that names them the same (ATK DEC SUS REL, RATE WAVE PHS, CUT RES,
// WAVE PW). They show the shape of a setting, not a measurement of the sound.

const NS = "http://www.w3.org/2000/svg";
const svg = (w, hgt, cls) => { const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", `0 0 ${w} ${hgt}`); s.setAttribute("class", cls || "vz"); s.setAttribute("aria-hidden", "true"); return s; };
const f1 = (x) => Math.round(x * 10) / 10;
const pts = (a) => a.map(([x, y], i) => (i ? "L" : "M") + f1(x) + " " + f1(y)).join(" ");
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));

// the value cell (editor 2.0): label, big value, a bar; drag up/down (Shift: fine), the wheel, the arrow keys; double click = back to the value the sound had when it was opened (q.orig; else the unit's default)
// (2.6, params.c F_PW) a pulse's width as it sounds: 50 % at 0, the unit's one character the per cent at the top
const pwText = (q, v) => { const d = v * ((q.unit || "\x05").charCodeAt(0) - 50); return clamp(50 + Math.trunc((d * 2 + (d < 0 ? -q.max : q.max)) / (q.max * 2)), 4, 96) + " %"; };
export function knob(q, v, onChange) {
  const range = q.max - q.min, mid = q.mid || 0, bip = q.min < mid;                 // (mid: the value that is 0 in the middle, J-DX7's 64; q.text: its own words)
  const el = document.createElement("div");
  el.className = "vc" + (q.text ? " vc-txt" : ""); el.tabIndex = 0; el.setAttribute("role", "slider");
  el.setAttribute("aria-label", q.label); el.setAttribute("aria-valuemin", q.min); el.setAttribute("aria-valuemax", q.max);
  const lab = document.createElement("div"), val = document.createElement("div"), bar = document.createElement("div"), fill = document.createElement("i");
  lab.className = "vclab"; val.className = "vcval"; bar.className = "vcbar"; lab.textContent = q.label;
  bar.append(fill); el.append(lab, val, bar);
  let cur = v;
  const text = () => (q.text ? q.text(cur) : mid ? (cur > mid ? "+" : "") + (cur - mid) : q.names && q.names.length && q.names[cur - q.min] != null ? q.names[cur - q.min] : q.fmt === 16 ? pwText(q, cur) : cur + (q.unit ? " " + q.unit : ""));
  const draw = () => {
    const n = range ? clamp((cur - q.min) / range, 0, 1) : 0;
    if (bip) { const z = clamp((mid - q.min) / range, 0, 1); fill.style.left = Math.min(n, z) * 100 + "%"; fill.style.width = Math.abs(n - z) * 100 + "%"; }
    else { fill.style.left = "0"; fill.style.width = n * 100 + "%"; }
    val.textContent = text(); if (q.onDraw) q.onDraw(n);      // (js/panel.js: a knob drawn over the cell)
    el.setAttribute("aria-valuenow", cur); el.setAttribute("aria-valuetext", text());
  };
  const set = (x) => { x = clamp(Math.round(x), q.min, q.max); if (x === cur) return; cur = x; draw(); onChange(x); };
  // a finger takes the control after 8 px up or down: before that it may be going sideways, to the next section, or only resting
  let drag = null;
  const take = (e) => { drag.on = true; drag.y = e.clientY; el.setPointerCapture(e.pointerId); el.classList.add("on"); el.focus({ preventScroll: true }); };
  el.addEventListener("pointerdown", (e) => { if (e.button) return; drag = { y: e.clientY, v: cur, on: false }; if (e.pointerType !== "touch") take(e); e.preventDefault(); });
  el.addEventListener("pointermove", (e) => { if (!drag) return; if (!drag.on) { if (Math.abs(e.clientY - drag.y) < 8) return; take(e); } const k = e.shiftKey ? 600 : 160; set(drag.v + ((drag.y - e.clientY) * Math.max(range, 1)) / k); });
  const up = () => { drag = null; el.classList.remove("on"); };
  el.addEventListener("pointerup", up); el.addEventListener("pointercancel", up);
  el.addEventListener("wheel", (e) => { if (document.activeElement !== el && !e.ctrlKey) return; e.preventDefault(); set(cur + (e.deltaY < 0 ? 1 : -1) * (e.shiftKey ? 1 : Math.max(1, Math.round(range / 64)))); }, { passive: false });
  el.addEventListener("keydown", (e) => {
    if (el.getAttribute("aria-disabled") === "true") return;   // (a cell the engine does not use: no change by keyboard)
    const st = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: Math.max(1, range / 10), PageDown: -Math.max(1, range / 10) }[e.key];
    if (st) { e.preventDefault(); set(cur + st); } else if (e.key === "Home") set(q.min); else if (e.key === "End") set(q.max);
  });
  el.addEventListener("dblclick", () => { if (el.getAttribute("aria-disabled") === "true") return; set(q.orig != null ? q.orig : q.def != null ? q.def : bip ? mid : q.min); });
  draw();
  return el;
}

// g(label) -> {v, n (0..1), b (-1..1 for a bipolar one, else n), name (a list's choice)} | null, from the panel's values
const W = 260, H = 96;
const frame = (s, inner, legend = "") => { s.innerHTML = `<rect class="vbg" x="0" y="0" width="${W}" height="${H}" rx="10"/>` + inner + legend; };
const txt = (x, y, t, cls = "vt", anchor = "start") => `<text class="${cls}" x="${x}" y="${y}" text-anchor="${anchor}">${t}</text>`;
const grid = (n) => Array.from({ length: n - 1 }, (_, i) => `<path class="vg" d="M${f1(((i + 1) * W) / n)} 6 V${H - 6}"/>`).join("");

// ---- pure helpers (unit-tested in test/viz.mjs) ------------------------------------------------------------------
const reduced = () => typeof matchMedia === "function" && matchMedia("(prefers-reduced-motion: reduce)").matches;
// the magnitude in dB of a 2-pole (12 dB/oct) filter at each of freqs (Hz): type "LP" | "HP" | "BP"; q the resonance (0.707 = flat)
export function filterResponse(type, cutoffHz, q, freqs) {
  const t = /HP|HIGH/i.test(type || "") ? "HP" : /BP|BAND/i.test(type || "") ? "BP" : "LP", Q = Math.max(0.05, q);
  return freqs.map((f) => {
    const x = f / cutoffHz, den = Math.sqrt((1 - x * x) ** 2 + (x / Q) ** 2);
    const m = t === "HP" ? (x * x) / den : t === "BP" ? (x / Q) / den : 1 / den;
    return 20 * Math.log10(Math.max(m, 1e-5));
  });
}
// one sample of an oscillator picture: a named wave, or a SHAPE knob's 0..1 morph sine -> triangle -> saw -> square
export function oscSample(name, u, pw = 0.5, shape = null) {
  if (shape == null) return waveAt(name, u, pw, 3);
  const n = clamp(shape, 0, 1) * 3, i = Math.min(2, Math.floor(n)), k = n - i, A = ["SIN", "TRI", "SAW", "SQR"];
  return waveAt(A[i], u, pw, 3) * (1 - k) + waveAt(A[i + 1], u, pw, 3) * k;
}

// the amp envelope: attack, decay to sustain, held, release; SHP bends the curves; FLT and PIT drawn as what they send
export function envViz(g) {
  const s = svg(W, H);
  const draw = () => {
    const A = g("ATK"), D = g("DEC"), S = g("SUS"), R = g("REL"), sh = g("SHP");
    if (!A || !D || !R) { s.style.display = "none"; return; }
    s.style.display = "";
    const k = sh ? sh.b : 0, ex = Math.pow(2, -k * 1.6);          // (SHP: <0 slower start, >0 snappier)
    const ta = 0.03 + A.n * 1.1, td = 0.03 + D.n * 1.1, th = 0.55, tr = 0.03 + R.n * 1.3, sus = S ? S.n : 1;
    const tot = ta + td + th + tr, X = (t) => 8 + (t / tot) * (W - 16), top = 10, bot = H - 14, Y = (a) => bot - a * (bot - top);
    const p = [];
    for (let i = 0; i <= 24; i++) { const u = i / 24; p.push([X(u * ta), Y(Math.pow(u, ex))]); }
    for (let i = 1; i <= 24; i++) { const u = i / 24; p.push([X(ta + u * td), Y(sus + (1 - sus) * Math.pow(1 - u, 1 / ex))]); }
    p.push([X(ta + td + th), Y(sus)]);
    for (let i = 1; i <= 24; i++) { const u = i / 24; p.push([X(ta + td + th + u * tr), Y(sus * Math.pow(1 - u, 1 / ex))]); }
    const fill = pts(p) + ` L${f1(X(tot))} ${bot} L${f1(X(0))} ${bot} Z`;
    let alt = "", leg = "";
    const sends = [["FLT", "va", "→ FILTER"], ["PIT", "vb", "→ PITCH"]];
    let ly = 12;
    for (const [lb, cls, name] of sends) {
      const x = g(lb);
      if (!x || !x.b) continue;
      const mid = (top + bot) / 2, amp = x.b * (bot - top) / 2;
      alt += `<path class="${cls}" d="${pts(p.map(([px, py]) => [px, mid - ((bot - py) / (bot - top)) * amp]))}"/>`;
      leg += txt(W - 8, ly, `${name} ${x.v > 0 ? "+" : ""}${x.v}`, "vt " + cls + "t", "end"); ly += 12;
    }
    const segs = [[0, ta, "A", A], [ta, ta + td, "D", D], [ta + td, ta + td + th, "S", S], [ta + td + th, tot, "R", R]];
    const marks = segs.map(([t0, t1, l, x]) => txt(X((t0 + t1) / 2), H - 3, l + (x ? " " + x.v : ""), "vt dim", "middle")).join("") +
      segs.slice(1).map(([t0]) => `<path class="vg" d="M${f1(X(t0))} ${top} V${bot}"/>`).join("") +
      `<circle class="vdot" cx="${f1(X(ta))}" cy="${top}" r="3"/><circle class="vdot" cx="${f1(X(ta + td + th))}" cy="${f1(Y(sus))}" r="3"/>`;
    frame(s, grid(4) + `<path class="vf" d="${fill}"/><path class="vl" d="${pts(p)}"/>` + alt, marks + leg);
  };
  return { el: s, draw };
}

// an LFO: its wave over a few cycles as RATE sets them, PHS where it starts, FADE fading it in, POL uni or bipolar;
// the bars right of it: how much goes to PIT, FLT, SHP and AMP
const waveAt = (name, x, pw = 0.5, seed = 1) => {          // x in cycles -> -1..1
  const ph = x - Math.floor(x), nm = ({ DSIN: "SIN", SINE: "SIN", SPLS: "PLS", RTRI: "TRI", RSAW: "SAW", SAWS: "SAW", PLSS: "PLS", LOW: "TRI", PWM: "PLS" }[(name || "").toUpperCase()]) || (name || "SIN").toUpperCase();
  if (nm === "RTRP") return clamp((ph < 0.5 ? -1 + 4 * ph : 3 - 4 * ph) * 1.8, -1, 1);
  if (/SQ|PUL|PLS/.test(nm)) return ph < pw ? 1 : -1;
  if (/TRI/.test(nm)) return ph < 0.5 ? -1 + 4 * ph : 3 - 4 * ph;
  if (/RSAW|DN|DOWN|RAMP ?D/.test(nm)) return 1 - 2 * ph;
  if (/SAW|RAMP|UP/.test(nm)) return -1 + 2 * ph;
  if (/S&H|S.H|SH|RND|RAND|SMP|STEP/.test(nm)) { const c = Math.floor(x) + seed * 97; return (((Math.sin(c * 12.9898) * 43758.5453) % 1) + 1) % 1 * 2 - 1; }
  if (/NOI/.test(nm)) { return (((Math.sin(x * 7919.3 + seed) * 43758.5453) % 1) + 1) % 1 * 2 - 1; }
  if (/EXP/.test(nm)) return Math.pow(ph, 3) * 2 - 1;
  return Math.sin(2 * Math.PI * ph);
};
export function lfoViz(g) {
  const s = svg(W, H);
  let wave = null, dot = null, raf = 0, seen = false, waited = 0, t0 = 0;
  const stop = () => { if (raf) cancelAnimationFrame(raf); raf = 0; };
  const tick = (t) => {                                    // (the playhead rides the wave; stops for good once the picture left the page)
    raf = 0;
    if (s.isConnected) seen = true; else if (seen || ++waited > 600) return;
    if (wave && dot && s.isConnected && s.style.display !== "none") {
      if (!t0) t0 = t;
      const u = (((t - t0) / 1000) * wave.hz / wave.cyc) % 1, y = wave.at(u);
      dot.setAttribute("cx", f1(y[0])); dot.setAttribute("cy", f1(y[1]));
    }
    raf = requestAnimationFrame(tick);
  };
  const draw = () => {
    const rate = g("RATE"), wv = g("WAVE");
    if (!rate) { s.style.display = "none"; stop(); return; }
    s.style.display = "";
    const cyc = 0.75 + rate.n * 7.25, phs = g("PHS"), fade = g("FADE"), pol = g("POL"), uni = pol && /UNI/i.test(pol.name || "");
    const x0 = 8, x1 = W - 58, top = 10, bot = H - 14, mid = uni ? bot : (top + bot) / 2, amp = uni ? bot - top : (bot - top) / 2;
    const yAt = (u) => {
      const fd = fade ? clamp(u / Math.max(0.02, fade.n * 0.9), 0, 1) : 1;
      let y = waveAt(wv && wv.name, u * cyc + (phs ? phs.n : 0));
      if (uni) y = (y + 1) / 2;
      return [x0 + u * (x1 - x0), mid - y * amp * (fade && fade.n ? fd : 1)];
    };
    const p = [], N = 160;
    for (let i = 0; i <= N; i++) p.push(yAt(i / N));
    const bars = ["PIT", "FLT", "SHP", "AMP"].map((lb, i) => {
      const x = g(lb), bx = x1 + 10 + i * 12, c = (top + bot) / 2;
      if (!x) return "";
      const v = x.min < 0 ? x.b : x.n, hh = v * (bot - top) / (x.min < 0 ? 2 : 1), y0 = x.min < 0 ? c : bot;
      return `<rect class="vbar0" x="${bx}" y="${top}" width="8" height="${bot - top}" rx="2"/>` +
        (v ? `<rect class="vbar" x="${bx}" y="${f1(Math.min(y0, y0 - hh))}" width="8" height="${f1(Math.abs(hh))}" rx="2"/>` : "") + txt(bx + 4, H - 3, lb[0], "vt dim", "middle");
    }).join("");
    const st = yAt(0);
    frame(s, `<path class="vg" d="M${x0} ${f1((top + bot) / 2)} H${x1}"/><path class="vf" d="${pts(p)} L${f1(x1)} ${f1(mid)} L${x0} ${f1(mid)} Z"/><path class="vl" d="${pts(p)}"/>` + bars +
      `<circle class="vdot" cx="${f1(st[0])}" cy="${f1(st[1])}" r="3.5"/>`,
      txt(x0 + 2, 12, `${(wv && wv.name) || ""} · ${f1(cyc)}×`, "vt dim"));
    dot = s.querySelector(".vdot");
    wave = { cyc, hz: 0.5 + rate.n * 2.5, at: yAt };       // (an easy-to-see sweep, not the real rate in Hz)
    if (!raf && !reduced() && typeof requestAnimationFrame === "function") raf = requestAnimationFrame(tick);
  };
  return { el: s, draw };
}

// a filter: low pass with its peak (CUT, RES), log frequency; HP or BP when a choice beside it says so
export function filterViz(g) {
  const s = svg(W, H);
  const draw = () => {
    const cut = g("CUT") || g("CUTOFF") || g("FREQ"), res = g("RES") || g("RESO") || g("EMPH") || g("Q");
    if (!cut) { s.style.display = "none"; return; }
    s.style.display = "";
    const type = (g("TYPE") || g("FILTER") || g("FTYP") || g("MODE") || {}).name || "", kind = /HP|HIGH/i.test(type) ? "HP" : /BP|BAND/i.test(type) ? "BP" : "LP";
    const fc = 20 * Math.pow(1000, cut.n), Q = 0.707 + (res ? res.n : 0) * 9, top = 8, bot = H - 14, N = 120;
    const db2y = (db) => top + ((18 - clamp(db, -36, 18)) / 54) * (bot - top);
    const fr = Array.from({ length: N + 1 }, (_, i) => 20 * Math.pow(1000, i / N)), db = filterResponse(kind, fc, Q, fr);
    const p = db.map((d, i) => [8 + (i / N) * (W - 16), db2y(d)]);
    const fx = 8 + cut.n * (W - 16), pk = Math.max(...db); 
    const fy = db2y(db[Math.round(cut.n * N)]);
    frame(s, [100, 1000, 10000].map((f) => { const x = 8 + (Math.log10(f / 20) / 3) * (W - 16); return `<path class="vg" d="M${f1(x)} 6 V${H - 14}"/>` + txt(x, H - 3, f >= 1000 ? f / 1000 + "k" : f, "vt dim", "middle"); }).join("") +
      `<path class="vg" d="M8 ${f1(db2y(0))} H${W - 8}"/><path class="vf" d="${pts(p)} L${W - 8} ${bot} L8 ${bot} Z"/><path class="vl" d="${pts(p)}"/><path class="va" d="M${f1(fx)} 6 V${bot}"/><circle class="vdot" cx="${f1(fx)}" cy="${f1(fy)}" r="3.5"/>`,
      txt(W - 8, 14, `${kind} 12 dB · CUT ${cut.v}` + (res ? ` · RES ${res.v}` : "") + (pk > 1 ? ` · +${f1(pk)} dB` : ""), "vt dim", "end"));
  };
  return { el: s, draw };
}

// an oscillator: two cycles of its WAVE (PW for a pulse; SYNC as a hard synced saw)
const OSC = /SAW|SQ|PUL|PLS|TRI|SIN|NOI|SYNC|RAMP|PWM|SUB|RTRP|LOW/i;
export function oscViz(g) {
  const s = svg(W, H);
  const draw = () => {
    const wv = g("WAVE") || g("WAV") || g("WAVA") || g("OSC") || g("SHAPE");
    const morph = wv && !OSC.test(wv.name || "") && /SHAPE/i.test(wv.label || "");   // (a SHAPE knob without a wave's name: sine -> tri -> saw -> square)
    if (!wv || (!morph && !OSC.test(wv.name || ""))) { s.style.display = "none"; return; }
    s.style.display = "";
    const w2 = g("WAVE2") || g("WAV2") || g("WAVB"), n2 = w2 && w2.name && OSC.test(w2.name) ? w2.name.toUpperCase() : null;
    const pw = g("PW") || g("DUTY") || g("PWM") || g("PLS"), nm = morph ? "SHAPE" : wv.name.toUpperCase(), top = 12, bot = H - 12, mid = (top + bot) / 2, amp = (bot - top) / 2;
    const line = (name, k) => { const p = []; for (let i = 0; i <= 240; i++) {
      const u = (i / 240) * 2 * k;
      const y = /SYNC/.test(name) ? waveAt("SAW", (u % 1) * 2.6) : /^SUB$/.test(name) ? 0.6 * waveAt("SAW", u) + 0.4 * waveAt("SQR", u / 2) : oscSample(name, u, pw ? 0.05 + pw.n * 0.9 : 0.5, morph && k === 1 ? wv.n : null);
      p.push([8 + (i / 240) * (W - 16), mid - y * amp * (n2 ? 0.92 : 1)]); } return pts(p); };
    const tb = g("TUNB"), k2 = tb ? Math.pow(2, tb.v / 12) : 1;
    const mainP = line(nm, 1);
    frame(s, `<path class="vg" d="M8 ${mid} H${W - 8}"/><path class="vf" d="${mainP} L${W - 8} ${mid} L8 ${mid} Z"/>` + (n2 ? `<path class="va" d="${line(n2, k2)}"/>` : "") + `<path class="vl" d="${mainP}"/>`,
      txt(W - 8, 12, nm + (n2 ? " + " + n2 : "") + (pw && /SQ|PUL|PLS|PWM/.test(nm) ? ` · PW ${pw.v}` : ""), "vt dim", "end"));
  };
  return { el: s, draw };
}

// the arpeggiator: the order it plays a C major chord in, over 16 steps (two octaves when OCT or RANGE asks for them)
const ARP_CHORD = [0, 4, 7];
function arpSeq(mode, oct) {
  const up = []; for (let o = 0; o < oct; o++) for (const n of ARP_CHORD) up.push(n + 12 * o);
  const dn = up.slice().reverse(), lo = up[0], hi = up[up.length - 1];
  let rnd = 7; const r = () => (rnd = (rnd * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff;
  const cyc = (a) => Array.from({ length: 16 }, (_, i) => a[i % a.length]);
  switch (mode) {
    case "UP": return cyc(up); case "DN": return cyc(dn);
    case "UPDN": return cyc([...up, ...dn.slice(1, -1)]); case "DNUP": return cyc([...dn, ...up.slice(1, -1)]);
    case "RND": return Array.from({ length: 16 }, () => up[Math.floor(r() * up.length)]);
    case "ORD": return cyc([4, 0, 7].flatMap((n) => Array.from({ length: oct }, (_, o) => n + 12 * o)));
    case "REPEAT": return cyc(up.flatMap((n) => [n, n]));
    case "UP+8": return cyc(up.flatMap((n) => [n, n + 12]));
    case "CONV": { const a = []; for (let i = 0, j = up.length - 1; i <= j; i++, j--) { a.push(up[i]); if (i !== j) a.push(up[j]); } return cyc(a); }
    case "DIVG": { const a = [], m = Math.floor((up.length - 1) / 2); for (let d = 0; a.length < up.length; d++) { if (up[m - d] != null) a.push(up[m - d]); if (d && up[m + d] != null) a.push(up[m + d]); } return cyc(a); }
    case "PINKY": return cyc(up.slice(0, -1).flatMap((n) => [n, hi]));
    case "THUMB": return cyc(up.slice(1).flatMap((n) => [lo, n]));
    case "WALK": { let i = 0; return Array.from({ length: 16 }, () => { const n = up[i]; i = clamp(i + (r() < 0.6 ? 1 : -1), 0, up.length - 1); return n; }); }
    case "CHORD": return Array.from({ length: 16 }, (_, i) => (i % 2 ? null : "all"));
    default: return null;
  }
}
export function arpViz(g, modeName) {
  const s = svg(W * 1.6, 70, "vz wide");
  const draw = () => {
    const mode = modeName(), o = g("OCT") || g("RANGE") || g("RNG"), oct = o ? clamp(Math.round(o.v) || 1, 1, 3) : 1;
    const seq = arpSeq(mode, oct);
    const w = W * 1.6;
    if (!seq) { s.style.display = "none"; return; }
    s.style.display = "";
    const notes = []; for (let k = 0; k < oct; k++) for (const n of ARP_CHORD) notes.push(n + 12 * k);
    const top = 8, bot = 62, cw = (w - 16) / 16, rows = notes.length, rh = (bot - top) / rows;
    const yOf = (n) => bot - (notes.indexOf(n) + 0.5) * rh;
    let cells = "";
    for (let i = 0; i < 16; i++) {
      const x = 8 + i * cw, n = seq[i];
      cells += `<rect class="${i % 4 ? "vbar0" : "vbar0 beat"}" x="${f1(x + 1)}" y="${top}" width="${f1(cw - 2)}" height="${bot - top}" rx="2"/>`;
      const list = n === "all" ? notes : n == null ? [] : [n];
      for (const m of list) cells += `<rect class="vbar" x="${f1(x + 2)}" y="${f1(yOf(m) - rh / 2 + 1.5)}" width="${f1(cw - 4)}" height="${f1(rh - 3)}" rx="2"/>`;
    }
    s.innerHTML = `<rect class="vbg" x="0" y="0" width="${w}" height="70" rx="10"/>` + cells;
  };
  return { el: s, draw };
}

// a mixer: the levels of an engine's sources side by side (DCO PLS SAW SUB NOIS, STRINGS VLN VLA CEL BASS, the organ's
// SUB BODY TOP), bipolar ones from the middle
export const MIXES = [["PLS", "SAW", "SUB", "NOIS"], ["VLN", "VLA", "CEL", "BASS"], ["SUB", "BODY", "TOP"], ["BAL", "WAV1", "WAV2"]];
export function mixViz(g, labels) {
  const s = svg(W, H);
  const draw = () => {
    const xs = labels.map((l) => [l, g(l)]).filter(([, x]) => x);
    if (xs.length < 2) { s.style.display = "none"; return; }
    s.style.display = "";
    const top = 10, bot = H - 16, bw = Math.min(40, (W - 24) / xs.length - 10);
    const bars = xs.map(([l, x], i) => {
      const cx = 12 + ((i + 0.5) * (W - 24)) / xs.length, bip = x.min < 0, mid = (top + bot) / 2;
      const hh = bip ? (x.b * (bot - top)) / 2 : x.n * (bot - top), y0 = bip ? mid : bot;
      return `<rect class="vbar0" x="${f1(cx - bw / 2)}" y="${top}" width="${f1(bw)}" height="${bot - top}" rx="3"/>` +
        (hh ? `<rect class="vbar" x="${f1(cx - bw / 2)}" y="${f1(Math.min(y0, y0 - hh))}" width="${f1(bw)}" height="${f1(Math.abs(hh))}" rx="3"/>` : "") +
        (bip ? `<path class="vg" d="M${f1(cx - bw / 2 - 3)} ${mid} H${f1(cx + bw / 2 + 3)}"/>` : "") + txt(cx, H - 4, l, "vt dim", "middle");
    }).join("");
    frame(s, bars);
  };
  return { el: s, draw };
}
// SUPERSAW: its saws fanned out by DTUN (how far apart), MIX (how loud the side ones are)
export function sawsViz(g) {
  const s = svg(W, H);
  const draw = () => {
    const n = g("SAWS"), dt = g("DTUN"), mx = g("MIX");
    if (!n || !dt) { s.style.display = "none"; return; }
    s.style.display = "";
    const N = parseInt(n.name, 10) || 3, top = 12, bot = H - 12, mid = (top + bot) / 2, amp = (bot - top) / 2.4;
    let paths = "";
    for (let j = 0; j < N; j++) {
      const off = N > 1 ? (j / (N - 1)) * 2 - 1 : 0, k = 1 + off * dt.n * 0.12, side = off !== 0, p = [];
      for (let i = 0; i <= 200; i++) { const u = (i / 200) * 2.5; p.push([8 + (i / 200) * (W - 16), mid - waveAt("SAW", u * k + j * 0.13) * amp]); }
      paths += `<path class="${side ? "va" : "vl"}" style="opacity:${side ? f1(0.25 + 0.75 * (mx ? mx.n : 0.5)) : 1}" d="${pts(p)}"/>`;
    }
    frame(s, `<path class="vg" d="M8 ${mid} H${W - 8}"/>` + paths, txt(W - 8, 12, `${N} SAWS · DTUN ${dt.v}`, "vt dim", "end"));
  };
  return { el: s, draw };
}

// ---- FM algorithms (Jim 2026-12-13: "dale"): which operator modulates which, the carriers at the bottom ----------------
// FM6: the firmware's table (fm6_core.c FM6_ALG, msfa's): per operator, the sixth first: in bus (bits 4-5), out bus (0-1,
// 0 = the output: a carrier), 4 add into the bus, 0x40 / 0x80 the feedback's ends. Walked in that order, a bus holds the
// operators written into it since the last one that did not add: those modulate the next one that reads it
const FM6_ALG = [[0xc1, 0x11, 0x11, 0x14, 0x01, 0x14], [0x01, 0x11, 0x11, 0x14, 0xc1, 0x14], [0xc1, 0x11, 0x14, 0x01, 0x11, 0x14],
  [0xc1, 0x11, 0x94, 0x01, 0x11, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x01, 0x14], [0xc1, 0x94, 0x01, 0x14, 0x01, 0x14],
  [0xc1, 0x11, 0x05, 0x14, 0x01, 0x14], [0x01, 0x11, 0xc5, 0x14, 0x01, 0x14], [0x01, 0x11, 0x05, 0x14, 0xc1, 0x14],
  [0x01, 0x05, 0x14, 0xc1, 0x11, 0x14], [0xc1, 0x05, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x05, 0x14, 0xc1, 0x14],
  [0xc1, 0x05, 0x05, 0x14, 0x01, 0x14], [0xc1, 0x05, 0x11, 0x14, 0x01, 0x14], [0x01, 0x05, 0x11, 0x14, 0xc1, 0x14],
  [0xc1, 0x11, 0x02, 0x25, 0x05, 0x14], [0x01, 0x11, 0x02, 0x25, 0xc5, 0x14], [0x01, 0x11, 0x11, 0xc5, 0x05, 0x14],
  [0xc1, 0x14, 0x14, 0x01, 0x11, 0x14], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x14], [0x01, 0x14, 0x14, 0xc1, 0x14, 0x14],
  [0xc1, 0x14, 0x14, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x14, 0x01, 0x14, 0x04], [0xc1, 0x14, 0x14, 0x14, 0x04, 0x04],
  [0xc1, 0x14, 0x14, 0x04, 0x04, 0x04], [0xc1, 0x05, 0x14, 0x01, 0x14, 0x04], [0x01, 0x05, 0x14, 0xc1, 0x14, 0x04],
  [0x04, 0xc1, 0x11, 0x14, 0x01, 0x14], [0xc1, 0x14, 0x01, 0x14, 0x04, 0x04], [0x04, 0xc1, 0x11, 0x14, 0x04, 0x04],
  [0xc1, 0x14, 0x04, 0x04, 0x04, 0x04], [0xc4, 0x04, 0x04, 0x04, 0x04, 0x04]];
export function fm6Graph(a) {                                   // a: 0..31 -> {n, mods: {op: [ops]}, car: [ops], fb: [from, to]}
  const t = FM6_ALG[a & 31], bus = [[], [], []], mods = {}, car = [];
  let fbOut = null, fbIn = null;
  t.forEach((f, k) => {
    const op = 6 - k, inb = (f >> 4) & 3, outb = f & 3, add = !!(f & 4);
    mods[op] = inb ? bus[inb].slice() : [];
    if (f & 0x80) fbOut = op;
    if (f & 0x40) fbIn = op;
    if (!outb) car.push(op);
    else bus[outb] = add ? [...bus[outb], op] : [op];
  });
  return { n: 6, mods, car, fb: fbOut && fbIn ? [fbOut, fbIn] : null };
}
// OPS4 (eng_ops4.c): its eight, op 4 with feedback
const OPS4_ALG = [
  { mods: { 1: [2], 2: [3], 3: [4] }, car: [1] }, { mods: { 1: [2], 2: [3, 4] }, car: [1] }, { mods: { 1: [2, 4], 2: [3] }, car: [1] },
  { mods: { 1: [2, 3], 3: [4] }, car: [1] }, { mods: { 1: [2], 3: [4] }, car: [1, 3] }, { mods: { 1: [4], 2: [4], 3: [4] }, car: [1, 2, 3] },
  { mods: { 3: [4] }, car: [1, 2, 3] }, { mods: {}, car: [1, 2, 3, 4] }];
export const ops4Graph = (a) => ({ n: 4, ...OPS4_ALG[a & 7], fb: [4, 4] });
// the boxes: carriers on the bottom row, each modulator above what it modulates (a shared one between its targets)
function layout(gr) {
  const pos = {}, seen = new Set();
  let col = 0;
  const place = (op, depth) => {
    seen.add(op);
    const ms = (gr.mods[op] || []).filter((m) => !seen.has(m));
    ms.forEach((m) => place(m, depth + 1));
    const xs = ms.map((m) => pos[m].x);
    pos[op] = { x: xs.length ? xs.reduce((a, b) => a + b, 0) / xs.length : col++, y: depth };
  };
  gr.car.slice().sort((a, b) => a - b).forEach((c) => place(c, 0));
  for (let op = 1; op <= gr.n; op++) if (!pos[op]) pos[op] = { x: col++, y: 0 };
  return { pos, cols: Math.max(1, col), rows: Math.max(...Object.values(pos).map((p) => p.y)) + 1 };
}
export function algViz(g, which) {
  const s = svg(W, H + 40, "vz alg");
  const draw = () => {
    const a = g("ALG");
    if (!a) { s.style.display = "none"; return; }
    s.style.display = "";
    const HH = H + 40;
    if (which === "FM6" && (a.v === 0 || /PAT/i.test(a.name))) {
      s.innerHTML = `<rect class="vbg" x="0" y="0" width="${W}" height="${HH}" rx="10"/>` + txt(W / 2, HH / 2 - 4, "ALG PAT", "vt", "middle") + txt(W / 2, HH / 2 + 12, "the voice's own algorithm", "vt dim", "middle");
      return;
    }
    const gr = which === "FM6" ? fm6Graph(a.v - 1) : ops4Graph(a.v);
    const L = layout(gr), bw = 26, bh = 18, top = 26, bot = HH - 26;
    const cx = (p) => 14 + bw / 2 + (L.cols > 1 ? (p.x / (L.cols - 1)) * (W - 28 - bw) : (W - 28 - bw) / 2);
    const cy = (p) => bot - bh / 2 - (L.rows > 1 ? (p.y / (L.rows - 1)) * (bot - top - bh) : 0);
    let lines = "", boxes = "";
    for (const [t, ms] of Object.entries(gr.mods)) for (const m of ms) {
      const A = L.pos[m], B = L.pos[t];
      lines += `<path class="vw" d="M${f1(cx(A))} ${f1(cy(A) + bh / 2)} L${f1(cx(B))} ${f1(cy(B) - bh / 2)}"/>`;
    }
    const outY = bot + 12, cars = gr.car.map((c) => cx(L.pos[c]));
    lines += `<path class="vw" d="M${f1(Math.min(...cars))} ${outY} H${f1(Math.max(...cars))}"/>`;
    for (const c of gr.car) lines += `<path class="vw" d="M${f1(cx(L.pos[c]))} ${f1(cy(L.pos[c]) + bh / 2)} V${outY}"/>`;
    if (gr.fb) {                                               // (the feedback: out of one, back into the other, round the right)
      const A = L.pos[gr.fb[0]], B = L.pos[gr.fb[1]], x = Math.max(cx(A), cx(B)) + bw / 2 + 7;
      lines += `<path class="vfb" d="M${f1(cx(A) + bw / 2)} ${f1(cy(A))} H${f1(x)} V${f1(cy(B) - bh / 2 - 5)} H${f1(cx(B))} V${f1(cy(B) - bh / 2)}"/>`;
    }
    for (let op = 1; op <= gr.n; op++) {
      const p = L.pos[op], c = gr.car.includes(op);
      boxes += `<rect class="${c ? "vcar" : "vmod"}" x="${f1(cx(p) - bw / 2)}" y="${f1(cy(p) - bh / 2)}" width="${bw}" height="${bh}" rx="3"/>` + txt(cx(p), cy(p) + 4, op, c ? "vt vcart" : "vt", "middle");
    }
    s.innerHTML = `<rect class="vbg" x="0" y="0" width="${W}" height="${HH}" rx="10"/>` + lines + boxes + txt(8, 12, `ALG ${a.name || a.v}`, "vt dim");
  };
  return { el: s, draw };
}
