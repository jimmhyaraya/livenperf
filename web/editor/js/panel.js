// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// An engine's panel drawn as the original instrument's: its sections where the player's hands know them, knobs with their marks and
// switches with their lamp. No maker's name nor logo. The values are the ones of the cells (soundEditor): here only how they are shown.
import * as VZ from "./viz.js";
import { OWN_PANELS } from "./panels-own.js";
export { ownWord } from "./panels-own.js";

const NS = "http://www.w3.org/2000/svg", R = 270, polar = (a, r) => { const t = ((a - 90) * Math.PI) / 180; return `${(32 + r * Math.cos(t)).toFixed(1)} ${(32 + r * Math.sin(t)).toFixed(1)}`; };
const MARKS = Array.from({ length: 11 }, (_, i) => { const a = -R / 2 + (R * i) / 10; return `<path d="M${polar(a, 24)} L${polar(a, i % 5 ? 27 : 30)}"/>`; }).join("");
// the value cell of js/viz.js (drag, wheel, keys, double click) with a knob over it
export function knob(q, v, onChange) {
  const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", "0 0 64 60"); s.setAttribute("aria-hidden", "true"); s.classList.add("pk");
  s.innerHTML = `<g class="pkm">${MARKS}</g><circle class="pks" cx="32" cy="32" r="20"/><g class="pkt"><circle class="pkc" cx="32" cy="32" r="13"/><path class="pkp" d="M32 13 V25"/></g>`;
  const t = s.querySelector(".pkt"), el = VZ.knob({ ...q, onDraw: (n) => t.setAttribute("transform", `rotate(${(n * R - R / 2).toFixed(1)} 32 32)`) }, v, onChange);
  el.classList.add("pcell"); el.querySelector(".vclab").after(s); return el;
}
// the same with a slider's travel (the instruments that have them); bar: a drawbar, pulled down for more
export const fader = (q, v, onChange, bar = false) => {
  const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", "0 0 40 92"); s.setAttribute("aria-hidden", "true"); s.classList.add("pf");
  s.innerHTML = `<g class="pkm">${Array.from({ length: 11 }, (_, i) => `<path d="M${i % 5 ? 9 : 5} ${8 + i * 7.6} H35"/>`).join("")}</g><rect class="pfs" x="17" y="4" width="6" height="84" rx="2"/><g class="pkt"><rect class="pfc" x="9" y="-6" width="22" height="12" rx="2"/><path class="pfl" d="M9 0 H31"/></g>`;
  const t = s.querySelector(".pkt"), el = VZ.knob({ ...q, onDraw: (n) => t.setAttribute("transform", `translate(0 ${(8 + (bar ? n : 1 - n) * 76).toFixed(1)})`) }, v, onChange);
  el.classList.add("pcell", "pfad"); el.querySelector(".vclab").after(s); return el;
};
export const drawbar = (q, v, f) => { const el = fader(q, v, f, true); el.classList.add("pbar"); return el; };
// a switch: its lamp and its key; the word under it
export function lamp(h, label, on, onclick, name = label) {
  return h("button", { class: "psw" + (on ? " on" : ""), type: "button", "aria-pressed": on ? "true" : "false", "aria-label": name, title: name, onclick }, h("i", { class: "pled" }), h("i", { class: "pkey" }), h("span", {}, label));
}

// the sections of each panel. area: its place in the grid (css/panel.css); rows of cells: [label, value's id | a dial's key], or {sw: a group of
// switches (js/jpro27.js), label, n: the words on it}; {pick: id, n}: one of a list; {bits: id, n, map: each value's lamps}; {at: id, n, v: the value of
// each}; {part: id, of: values in a turn, hi: the turns in order, words}: one of the two things a value says; {ops: id}: J-DX7's six operators.
// wheel: only where there is one. skin: "f" sliders, "b" drawbars (a cell's own in its third place). J-PRO's is a grid (area); the others, rows of sections, w wide
const WV = ["SIN", "TRI", "SAW", "SQR", "S&H"], ADSR = (a) => ["ATTACK", "DECAY", "SUSTAIN", "RELEASE"].map((n, i) => [n, a + i]), S = (title, w, ...rows) => ({ title, w, rows: rows.map((cells) => ({ cells })) });
const MW = ["SAW", "TRI", "SQR", "PLS"], wave = (label, id) => ({ part: id, label, of: 4, words: MW }), pitch = (label, id, hi, words) => ({ part: id, label, of: 4, hi, words });
export const PANELS = {
  "J-PRO": [
    { area: "pm", title: "POLY-MOD", rows: [{ cap: "SOURCES", cells: [["FILT ENV", 68], ["OSC B", 78]] }, { cap: "DESTINATIONS", cells: [{ sw: "dst", n: ["FREQ A", "PW A", "FILTER"] }] }] },
    { area: "lfo", title: "LFO", rows: [{ cells: [["FREQUENCY", 9], { sw: "shape", label: "SHAPE", n: ["SAW", "TRI", "SQR"], ic: ["saw", "tri", "sqr"] }] }] },
    { area: "wm", title: "WHEEL-MOD", wheel: true, rows: [{ cells: [["SOURCE MIX", 87], { sw: "wmF", n: ["FREQ A", "FREQ B"] }, { sw: "wmR", n: ["PW A", "PW B", "FILTER"] }] }] },
    { area: "a", title: "OSCILLATOR A", rows: [{ cells: [["FREQUENCY", "frqa"], { sw: "wa", label: "SHAPE", n: ["SAW", "PULSE"], ic: ["saw", "sqr"] }, ["PULSE WIDTH", "pwa"], { sw: "sync", n: ["SYNC"] }] }] },
    { area: "b", title: "OSCILLATOR B", rows: [{ cells: [["FREQUENCY", 66], ["FINE", 79], { sw: "wb", label: "SHAPE", n: ["SAW", "TRI", "PULSE"], ic: ["saw", "tri", "sqr"] }, ["PULSE WIDTH", "pwb"], { sw: "mode", n: ["LO FRQ", "KEYBD"] }] }] },
    { area: "mix", title: "MIXER", rows: [{ cells: [["OSC A", "mixa"], ["OSC B", 67], ["NOISE", 74]] }] },
    { area: "gl", title: "GLIDE", rows: [{ cells: [["GLIDE", 38], { voice: "UNISON" }, { sw: "rel", n: ["RELEASE"], since: 28 }] }] },
    { area: "flt", title: "FILTER", rows: [{ cells: [["CUTOFF", "cut"], ["RESONANCE", 71], ["ENV AMOUNT", 5], { sw: "kbd", n: ["KEYBD"] }] }, { cells: [["ATTACK", "fatk"], ["DECAY", 81], ["SUSTAIN", 82], ["RELEASE", 83]] }] },
    { area: "amp", title: "AMPLIFIER", rows: [{ cells: [["ATTACK", 1], ["DECAY", 2], ["SUSTAIN", 3], ["RELEASE", 4]] }] },
  ],
  "J-106": { skin: "f", rows: [
    [S("PORTA", 1.2, [["TIME", 38]]), S("LFO", 2, [["RATE", 9], ["DELAY", 12]]), S("DCO", 8, [{ at: 28, label: "RANGE", n: ["16'", "8'", "4'"], v: [-12, 0, 12] }, ["LFO", 13], ["PWM", 65], ["PWM LFO", 15], { bits: 64, label: "WAVE", n: ["PULSE", "SAW"], ic: ["sqr", "saw"], map: [2, 1, 3, 0] }, ["SUB", 66], ["NOISE", 67]]), S("HPF", 1.2, [["FREQ", 68]])],
    [S("VCF", 5, [["FREQ", 69], ["RES", 70], ["ENV", 5], ["LFO", 14], ["KYBD", 72]]), S("VCA", 2, [{ pick: 73, n: ["ENV", "GATE"] }, ["LEVEL", 0]]), S("ENV", 4, ADSR(1)), S("CHORUS", 2.4, [{ pick: 71, n: ["OFF", "I", "II", "I+II"] }])]] },
  "J-MINI": { rows: [
    [S("CONTROLLERS", 3, [["GLIDE", 38], ["LFO RATE", 9]], [["OSC MOD", 13], ["FILTER MOD", 14]], [{ voice: "UNISON" }]),
      { title: "OSCILLATOR BANK", w: 5, rows: [{ cap: "OSCILLATOR 1", cells: [{ gap: 1 }, ["WIDTH", 73], wave("WAVE 1", 64)] }, { cap: "OSCILLATOR 2", cells: [pitch("RANGE 2", 65, [3, 0, 1, 2, 4, 5], ["-12", "0", "+7", "+12", "+19", "+24"]), ["FREQ 2", 66], wave("WAVE 2", 65)] }, { cap: "OSCILLATOR 3", cells: [pitch("RANGE 3", 72, [0, 1, 2, 3], ["-12", "0", "+7", "+12"]), { gap: 1 }, wave("WAVE 3", 72)] }] },
      { title: "MIXER", w: 3, rows: [{ cap: "\u00a0", cells: [{ gap: 1 }, ["DRIVE", 71]] }, { cap: "\u00a0", cells: [["OSC 2", 67], { gap: 1 }] }, { cap: "\u00a0", cells: [["OSC 3", 68], { gap: 1 }] }] },
      { title: "MODIFIERS", w: 6, rows: [{ cap: "FILTER", cells: [{ bits: 74, label: "KEYBOARD", n: ["1", "2"], map: [0, 1, 2, 3] }, ["CUTOFF", 69], ["EMPHASIS", 70], ["CONTOUR", 5]] }, { cap: "\u00a0", cells: [{ gap: 1 }, ["ATTACK", 80], ["DECAY", 81], ["SUSTAIN", 82]] }, { cap: "LOUDNESS CONTOUR", cells: ADSR(1) }] }]] },
  "J-8": { skin: "f", rows: [
    [S("LFO", 5, [["RATE", 9], ["DELAY", 12], { pick: 10, n: WV }]), S("VCO MODULATOR", 7, [["LFO", 13], ["ENV", 6], { at: 15, label: "FREQ MOD", n: ["VCO-1", "BOTH", "VCO-2"], v: [1, 0, 2] }, ["PWM", 74], { pick: 76, label: "PWM", n: ["LFO", "MAN", "ENV"] }])],
    [S("VCO-1", 5, [["CROSS MOD", 72], { pick: 68, label: "WAVE", n: ["TRI", "SAW", "PULSE", "SQR"], ic: ["tri", "saw", "sqr", "sqr"] }]), S("VCO-2", 9, [{ pick: 73, label: "SYNC", n: ["OFF", "ON", "LO FRQ"] }, ["RANGE", 70], ["FINE", 71], { pick: 69, label: "WAVE", n: ["SINE", "SAW", "PULSE", "NOISE"] }])],
    [S("MIX", 1.4, [["1 - 2", 67]]), S("HPF", 1.4, [["CUTOFF", 75]]), S("VCF", 11, [["CUTOFF", 64], ["RES", 65], { pick: 77, label: "SLOPE", n: ["12 DB", "24 DB"] }, ["ENV", 66], { pick: 79, label: "ENV FROM", n: ["ENV-2", "ENV-1", "INV", "BOTH"] }, ["LFO", 14], ["KEYBD", 78]]), S("VCA", 2.4, [["LEVEL", 0], ["LFO", 16]])], [S("PORTA", 1.8, [["TIME", 38]]), S("ENV-1", 5, ADSR(80)), S("ENV-2", 5, ADSR(1))]] },
  "J-OBX": { rows: [
    [S("CONTROL", 4, [["PORTAMENTO", 38], { voice: "UNISON" }, ["DETUNE", 71]]), S("MODULATION", 11, [["RATE", 9], { pick: 10, label: "WAVE", n: WV }, ["FREQUENCY", 13], { bits: 76, label: "TO", n: ["OSC 1", "OSC 2"], map: [3, 1, 2] }, ["PULSE W", 15], ["FILTER", 14]])],
    [S("OSCILLATORS", 12, [{ bits: 68, label: "OSC 1", n: ["SAW", "PULSE"], ic: ["saw", "sqr"], map: [0, 1, 2, 3] }, ["WIDTH", 74], { pick1: 73, n: ["SYNC"] }, ["F-ENV", 72], ["FREQ 2", 70], { bits: 69, label: "OSC 2", n: ["SAW", "PULSE"], ic: ["saw", "sqr"], map: [0, 1, 2, 3] }, ["DRIFT", 79]])],
    [S("FILTER", 11, [["FREQUENCY", 64], ["RESONANCE", 65], ["MODULATION", 66], ["OSC 1 - 2", 67], ["NOISE", 75], { pick1: 77, n: ["4 POLE"] }, ["TRACK", 78]])], [S("FILTER ENVELOPE", 5, ADSR(80)), S("LOUDNESS ENVELOPE", 5, ADSR(1))]] },
  "J-C80": { skin: "f", rows: [
    [S("PORTA", 1.2, [["TIME", 38]]), S("PULSE", 2.4, [["PWM", 15], ["WIDTH", 73]]), S("VCO I", 3, [{ bits: 65, n: ["PULSE", "SAW", "SINE"], map: [2, 1, 3, 4, 6, 5, 7] }]), S("VCO II", 3, [{ bits: 66, n: ["PULSE", "SAW", "SINE"], map: [2, 1, 3, 4, 6, 5, 7] }]), S("VCF", 6, [["HPF", 72], ["RES H", 78], ["LPF", 70], ["RES L", 71], ["SLOW", 68]])],
    [S("VCF ENVELOPE", 6, [["INITIAL", 82], ["ATT LVL", 5], ["ATTACK", 80], ["DECAY", 81], ["RELEASE", 83]]), S("VCA", 6, [["SINE", 74], ...ADSR(1)]), S("TOUCH", 1.2, [["BRILL", 69]])],
    [S("DETUNE", 1.4, [["CH II", 67]]), S("RING MODULATOR", 5, [["ATTACK", 84], ["DECAY", 85], ["DEPTH", 77], ["SPEED", 76], ["MODUL", 75]]), S("SUB OSCILLATOR", 6, [{ pick: 10, n: WV }, ["SPEED", 9], ["VCO", 13], ["VCF", 14]]), S("MIX", 1.2, [["I - II", 64]])]] },
  "J-CZ1": { skin: "f", rows: [
    [S("PORTA", 1.4, [["TIME", 38]]), S("VIBRATO", 7, [{ pick: 10, n: WV }, ["DELAY", 12], ["RATE", 9], ["DEPTH", 13]]), S("DCO 1", 3, [["FIRST", 64, "k"], ["SECOND", 65, "k"]]), S("DCO 2", 1.6, [["FIRST", 72, "k"]]), S("DETUNE", 2.4, [["PITCH", 73], ["FINE", 68]]), S("LINE SELECT", 2.4, [{ pick: 69, n: ["1+2", "RING", "NOISE"] }])],
    [S("DCW", 7, [["KEY", 75], ["DEPTH", 66], ["ENV", 67], ...ADSR(80)]), S("DCA", 5, [...ADSR(1), ["LINE 2", 74]]), S("COLOR", 2.6, [["SUB", 70], ["FOLD", 71]])]] },
  "J-B3": { skin: "b", rows: [
    [S("DRAWBARS", 7, [["PRESET", 64, "k"], ["SUB", 65], ["BODY", 66], ["TOP", 67]]), S("PERCUSSION", 4, [["TYPE", 68, "k"], ["CLICK", 69, "k"]]), S("ROTOR", 4, [{ pick: 71, label: "SPEED", n: ["OFF", "SLOW", "FAST"] }])],
    [S("VIBRATO", 6, [["RATE", 9, "k"], ["DELAY", 12, "k"], ["DEPTH", 13, "k"]]), S("AMPLIFIER", 2, [["DRIVE", 70, "k"]]), S("KEYS", 7, ADSR(1).map((x) => [...x, "k"]))]] },
  "J-FISA": { skin: "b", rows: [
    [S("PERCUSSION", 4, [["TYPE", 68, "k"], ["CLICK", 69, "k"]]), S("VIBRATO", 6, [["RATE", 9, "k"], ["DEPTH", 13, "k"], ["DELAY", 12, "k"]]), S("ROTOR", 4, [{ pick: 71, n: ["OFF", "SLOW", "FAST"] }]), S("AMP", 2, [["DRIVE", 70, "k"]])],
    [S("VOICES", 12, [["BASS", 65], ["MIDDLE", 66], ["TREBLE", 67], { pick: 64, n: ["FLUTE", "8 4 2", "STRING", "REED", "FULL", "BASS", "MIX", "SOFT"], tab: true }])]] },
  "J-DX7": { skin: "f", rows: [
    [S("ALGORITHM", 4, [["SELECT", 64, "k"], ["FEEDBACK", 65, "k"]]), S("OPERATOR ON / OFF", 7, [{ ops: 84 }]), S("LFO", 9, [{ pick: 10, n: WV }, ["SPEED", 9], ["DELAY", 12], ["PITCH", 13], ["AMP", 16]])],
    [S("MODULATORS", 7, [["LEVEL", 66], ["TIME", 68], ["VELOCITY", 69], ["TIMBRE", 14]]), S("OSCILLATOR", 4, [["RATIO", 67], ["DETUNE", 70], ["PITCH EG", 15]]), S("ENVELOPE", 6, ADSR(1)), S("PORTA", 1.8, [["TIME", 38]])]] },
  ...OWN_PANELS,
};
const sections = (e) => (Array.isArray(PANELS[e]) ? PANELS[e] : PANELS[e].rows.flat());
// the values (ids) a panel already shows, for what is left below it; dials: js/jpro27.js's, SHAPE is LFO > WAVE's too. (TRANS stays in the header)
const idOf = (c) => (Array.isArray(c) ? (typeof c[1] === "number" ? c[1] : -1) : c.voice ? 37 : c.sw === "shape" ? 10 : c.pick ?? c.pick1 ?? c.bits ?? c.part ?? c.ops ?? c.at ?? -1);
export const shown = (e) => new Set(sections(e).flatMap((s) => s.rows.flatMap((r) => r.cells.map(idOf))));
const WAVE = { saw: "M2 12 L14 3 V12", tri: "M2 12 L8 3 L14 12", sqr: "M2 12 V3 H8 V12 H14 V3" };
// c: {h, cell(label, key, skin) -> a knob or null, desc(id) -> its description or null, get(id), put(id, value), sw(key) -> {mask, flip(i), old},
// voice() -> {on, flip, word}, turn(label, words, i, set) -> a knob over a list, wheel, rel: the unit's release (27)}
export function draw(e, c) {
  const { h } = c, P = PANELS[e], skin = P.skin || "k", ico = (k) => { const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", "0 0 16 14"); s.classList.add("pwv"); s.innerHTML = `<path d="${WAVE[k]}"/>`; s.setAttribute("aria-hidden", "true"); return s; };
  // lamps: words, the ones on, what each does
  const lamps = (t, x, mask, go, old = "") => {
    const b = x.n.map((n, i) => { const l = lamp(h, n, !!(mask >> i & 1), () => go(i), `${t}${x.label ? " " + x.label : ""}: ${n}`); if (x.ic) l.querySelector("span").prepend(ico(x.ic[i])); return l; });
    return h("div", { class: "pgrp" + (x.tab ? " ptabs" : ""), role: "group", "aria-label": `${t} ${x.label || ""}`.trim() }, h("span", { class: "pcap" }, (x.label || "") + (old ? " " + old : "")), h("div", { class: "psws" }, b));
  };
  const cell = (t, x) => {
    if (x.gap) return h("div", { class: "pgap" });
    if (Array.isArray(x)) return c.cell(x[0], x[1], x[2] || skin);
    if (x.voice) { const v = c.voice(); return h("div", { class: "pgrp" }, h("span", { class: "pcap" }, v.word || ""), h("div", { class: "psws" }, lamp(h, x.voice, v.on, v.flip))); }
    if (x.since > (c.rel || 27)) return null;
    if (x.sw) { const g = c.sw(x.sw); return lamps(t, x, g.mask, g.flip, g.old); }
    const id = idOf(x), q = c.desc(id); if (!q) return null; const v = c.get(id) - q.min;
    if (x.pick !== undefined) return lamps(t, { ...x, n: x.n.slice(0, q.max - q.min + 1) }, 1 << v, (i) => c.put(id, q.min + i));
    if (x.pick1 !== undefined) return lamps(t, x, v, () => c.put(id, q.min + (v ? 0 : 1)));
    if (x.bits !== undefined) return lamps(t, x, x.map[v], (i) => { const k = x.map.indexOf(x.map[v] ^ (1 << i)); if (k >= 0) c.put(id, q.min + k); });
    if (x.at !== undefined) return lamps(t, x, x.v.reduce((m, y, i) => (y === c.get(id) ? m | 1 << i : m), 0), (i) => c.put(id, x.v[i]), x.v.includes(c.get(id)) ? "" : String(c.get(id)));
    if (x.ops !== undefined) return lamps(t, { n: ["1", "2", "3", "4", "5", "6"] }, ~c.get(id) & 63, (i) => c.put(id, c.get(id) ^ (1 << i)));
    const hi = Math.floor(v / x.of), lo = v % x.of;
    return x.hi ? c.turn(x.label, x.words, x.hi.indexOf(hi), (k) => { const w = c.get(id) - q.min; c.put(id, q.min + x.hi[k] * x.of + (w % x.of), true); }) : c.turn(x.label, x.words, lo, (k) => { const w = c.get(id) - q.min; c.put(id, q.min + w - (w % x.of) + k, true); });
  };
  const sec = (s) => h("section", { class: "psec", style: s.area ? `grid-area:${s.area}` : `flex:${s.w} 1 auto`, "aria-label": s.title }, h("h4", {}, s.title), h("div", { class: "prows" },
    s.rows.map((r) => h("div", { class: "prow" }, r.cap ? h("span", { class: "prcap" + (/^\u00a0$|^OSCILLATOR/.test(r.cap) ? " pdup" : "") }, r.cap) : null, r.cells.map((x) => cell(s.title, x))))));
  const body = P.rows ? P.rows.map((r) => h("div", { class: "pline" }, r.map(sec))) : P.filter((s) => !s.wheel || c.wheel).map(sec);
  return h("div", { class: `panel p-${e.toLowerCase()}` + (c.wheel ? "" : " nowheel") }, h("div", { class: "pface" + (P.rows ? " plines" : "") }, body));
}
