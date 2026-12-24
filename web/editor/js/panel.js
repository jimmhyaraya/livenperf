// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// An engine's panel drawn as the original instrument's: its sections where the player's hands know them, knobs with their marks and
// switches with their lamp. No maker's name nor logo. The values are the ones of the cells (soundEditor): here only how they are shown.
import * as VZ from "./viz.js";

const NS = "http://www.w3.org/2000/svg", R = 270, polar = (a, r) => { const t = ((a - 90) * Math.PI) / 180; return `${(32 + r * Math.cos(t)).toFixed(1)} ${(32 + r * Math.sin(t)).toFixed(1)}`; };
const MARKS = Array.from({ length: 11 }, (_, i) => { const a = -R / 2 + (R * i) / 10; return `<path d="M${polar(a, 24)} L${polar(a, i % 5 ? 27 : 30)}"/>`; }).join("");
// the value cell of js/viz.js (drag, wheel, keys, double click) with a knob over it
export function knob(q, v, onChange) {
  const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", "0 0 64 60"); s.setAttribute("aria-hidden", "true"); s.classList.add("pk");
  s.innerHTML = `<g class="pkm">${MARKS}</g><circle class="pks" cx="32" cy="32" r="20"/><g class="pkt"><circle class="pkc" cx="32" cy="32" r="13"/><path class="pkp" d="M32 13 V25"/></g>`;
  const t = s.querySelector(".pkt"), el = VZ.knob({ ...q, onDraw: (n) => t.setAttribute("transform", `rotate(${(n * R - R / 2).toFixed(1)} 32 32)`) }, v, onChange);
  el.classList.add("pcell"); el.querySelector(".vclab").after(s); return el;
}
// a switch: its lamp and its key; the word under it
export function lamp(h, label, on, onclick, name = label) {
  return h("button", { class: "psw" + (on ? " on" : ""), type: "button", "aria-pressed": on ? "true" : "false", "aria-label": name, title: name, onclick }, h("i", { class: "pled" }), h("i", { class: "pkey" }), h("span", {}, label));
}

// the sections of each panel. area: its place in the grid (css/panel.css); rows of cells: [label, value's id | a dial's key], or {sw: a group of
// switches, label, n: the words on it, pick: the ones shown}; wheel: only where there is one
export const PANELS = {
  "J-PRO": [
    { area: "pm", title: "POLY-MOD", rows: [{ cap: "SOURCES", cells: [["FILT ENV", 68], ["OSC B", 78]] }, { cap: "DESTINATIONS", cells: [{ sw: "dst", n: ["FREQ A", "PW A", "FILTER"] }] }] },
    { area: "lfo", title: "LFO", rows: [{ cells: [["FREQUENCY", 9], { sw: "shape", label: "SHAPE", n: ["SAW", "TRI", "SQR"], ic: ["saw", "tri", "sqr"] }] }] },
    { area: "wm", title: "WHEEL-MOD", wheel: true, rows: [{ cells: [["SOURCE MIX", 87], { sw: "wmF", n: ["FREQ A", "FREQ B"] }, { sw: "wmR", n: ["PW A", "PW B", "FILTER"] }] }] },
    { area: "a", title: "OSCILLATOR A", rows: [{ cells: [["FREQUENCY", "frqa"], { sw: "wa", label: "SHAPE", n: ["SAW", "PULSE"], ic: ["saw", "sqr"] }, ["PULSE WIDTH", "pwa"], { sw: "sync", n: ["SYNC"] }] }] },
    { area: "b", title: "OSCILLATOR B", rows: [{ cells: [["FREQUENCY", 66], ["FINE", 79], { sw: "wb", label: "SHAPE", n: ["SAW", "TRI", "PULSE"], ic: ["saw", "tri", "sqr"] }, ["PULSE WIDTH", "pwb"], { sw: "mode", n: ["LO FRQ", "KEYBD"] }] }] },
    { area: "mix", title: "MIXER", rows: [{ cells: [["OSC A", "mixa"], ["OSC B", 67], ["NOISE", 74]] }] },
    { area: "gl", title: "GLIDE", rows: [{ cells: [["GLIDE", 38], { voice: "UNISON" }] }] },
    { area: "flt", title: "FILTER", rows: [{ cells: [["CUTOFF", "cut"], ["RESONANCE", 71], ["ENV AMOUNT", 5], { sw: "kbd", n: ["KEYBD"] }] }, { cells: [["ATTACK", "fatk"], ["DECAY", 81], ["SUSTAIN", 82], ["RELEASE", 83]] }] },
    { area: "amp", title: "AMPLIFIER", rows: [{ cells: [["ATTACK", 1], ["DECAY", 2], ["SUSTAIN", 3], ["RELEASE", 4]] }] },
  ],
};
// the values (ids) a panel already shows, for what is left below it; dials: js/jpro27.js's, SHAPE is LFO > WAVE's too
export const shown = (e) => new Set(PANELS[e].flatMap((s) => s.rows.flatMap((r) => r.cells.flatMap((c) => (Array.isArray(c) ? (typeof c[1] === "number" ? [c[1]] : []) : c.voice ? [37] : c.sw === "shape" ? [10] : [])))));
const WAVE = { saw: "M2 12 L14 3 V12", tri: "M2 12 L8 3 L14 12", sqr: "M2 12 V3 H8 V12 H14 V3" };
// c: {h, cell(label, key) -> a knob, sw(key) -> {mask, flip(i), old}, voice() -> {on, flip, word}, wheel}
export function draw(e, c) {
  const { h } = c, ico = (k) => { const s = document.createElementNS(NS, "svg"); s.setAttribute("viewBox", "0 0 16 14"); s.classList.add("pwv"); s.innerHTML = `<path d="${WAVE[k]}"/>`; s.setAttribute("aria-hidden", "true"); return s; };
  const cell = (t, x) => {
    if (Array.isArray(x)) return c.cell(x[0], x[1]);
    if (x.voice) { const v = c.voice(); return h("div", { class: "pgrp" }, h("span", { class: "pcap" }, v.word || ""), h("div", { class: "psws" }, lamp(h, x.voice, v.on, v.flip))); }
    const g = c.sw(x.sw), b = x.n.map((n, i) => { const l = lamp(h, n, !!(g.mask >> i & 1), () => g.flip(i), `${t}${x.label ? " " + x.label : ""}: ${n}`); if (x.ic) l.querySelector("span").prepend(ico(x.ic[i])); return l; });
    return h("div", { class: "pgrp", role: "group", "aria-label": `${t} ${x.label || ""}`.trim() }, h("span", { class: "pcap" }, (x.label || "") + (g.old ? " " + g.old : "")), h("div", { class: "psws" }, b));
  };
  return h("div", { class: `panel p-${e.toLowerCase()}` + (c.wheel ? "" : " nowheel") }, h("div", { class: "pface" }, PANELS[e].filter((s) => !s.wheel || c.wheel).map((s) => h("section", { class: "psec", style: `grid-area:${s.area}`, "aria-label": s.title }, h("h4", {}, s.title), h("div", { class: "prows" }, 
    s.rows.map((r) => h("div", { class: "prow" }, r.cap ? h("span", { class: "prcap" }, r.cap) : null, r.cells.map((x) => cell(s.title, x)))))))));
}
