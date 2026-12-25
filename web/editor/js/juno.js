// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF editor: Juno patches from the Jr-106 project's firmware/src/juno_patches.h (GPL-3.0, github.com/fabiolopesmusic/Jr-106),
// a file the person downloads there and opens here, into USER sounds on the DCO engine. LIVEnPERF does not ship
// those patches: this only reads the file the person picked, in the browser.
// The file: JUNO_PRESETS[] rows {"name", {WAVE PWM SUB NOIS CUT RES HPF KYBD}, {ATK DEC SUS REL}, ENV, mono,
// FX(dist, CHORUS 0-3, delay, reverb)} and JUNO_X[] rows {LFO RATE, DELAY, DCO LFO, VCF LFO, PWM LFO, PWM ENV,
// LEVEL, RANGE, GATE}, the same order. The mapping is Core's (2026-12-13, lote A):
//   WAVE 0 SAW: SAW 127 PLS 0; 1 PLS: SAW 0, PLS = min(127, PWM + 1); 2 S+P: SAW 127, PLS as 1; 3 OFF: both 0
//   SUB NOIS CUT RES HPF as they are; KYBD none; CHOR (e7) = their chorus mode, the FX chorus send 0
//   ADSR as they are; ENV (half the slider): P_ED_FLT = clamp(2 x ENV, -64, 63)
//   LFO RATE -> P_LRATE, DELAY -> P_LFADE, DCO LFO -> P_LD_PIT, VCF LFO / 4 -> P_LD_FLT, PWM LFO -> P_LD_SHP,
//   LEVEL -> P_LEVEL, RANGE -> P_TRANS; PWM ENV and GATE (the Juno-60's) none
const ints = (s) => s.split(",").map((x) => parseInt(x.trim(), 10)).filter((x) => Number.isFinite(x));
const unC = (s) => s.replace(/\\(.)/g, "$1");

export function parseJuno(text) {
  const t = String(text || "").replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/[^\n]*/g, "");
  const a = t.indexOf("JUNO_PRESETS"), x = t.indexOf("JUNO_X");
  if (a < 0) return null;
  const pre = t.slice(a, x > a ? x : undefined), out = [];
  const re = /\{\s*"((?:[^"\\]|\\.)*)"\s*,\s*\{([^}]*)\}\s*,\s*\{([^}]*)\}\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*FX\(([^)]*)\)/g;
  for (let m; (m = re.exec(pre)); ) {
    const e = ints(m[2]), adsr = ints(m[3]), fx = ints(m[6]);
    if (e.length !== 8 || adsr.length !== 4 || fx.length !== 4) continue;
    out.push({ name: unC(m[1]), e, adsr, env: +m[4], mono: +m[5], fx, x: null });
  }
  if (x > a) {
    const body = t.slice(x), rows = [...body.matchAll(/\{([-\d,\s]+)\}/g)].map((m) => ints(m[1])).filter((r) => r.length >= 8);
    rows.forEach((r, i) => { if (out[i]) out[i].x = r; });
  }
  return out.length ? out : null;
}
// the bank and number the Jr-106 shows a patch under (64 a bank: A, B the Juno-106's; C, D the Juno-60's)
export const junoLabel = (i) => "ABCDEFGH"[Math.floor(i / 64)] + String((i % 64) + 1).padStart(2, "0");

const P = { ED_PIT: 6, ED_SHP: 7, LWAVE: 10, LD_AMP: 16, GLIDE: 38, LEVEL: 0, ATK: 1, DEC: 2, SUS: 3, REL: 4, ED_FLT: 5, LRATE: 9, LFADE: 12, LD_PIT: 13, LD_FLT: 14, LD_SHP: 15, TRANS: 28, DIST: 33, CHOR: 34, DLY: 35, REV: 36, VOICE: 37 };
const c127 = (v) => Math.max(0, Math.min(127, v | 0));
// a patch on top of def (DCO's INIT values on this unit, np of them; the engine's 8 last): its p[]
export function junoParams(j, def, np) {
  const p = def.slice(0, np), e0 = np - 8, [wave, pwm, sub, nois, cut, res, hpf] = j.e;
  const pls = wave === 1 || wave === 2 ? Math.min(127, pwm + 1) : 0, saw = wave === 0 || wave === 2 ? 127 : 0;
  p[e0] = pls; p[e0 + 1] = saw; p[e0 + 2] = c127(sub); p[e0 + 3] = c127(nois);
  p[e0 + 4] = Math.max(0, Math.min(3, hpf)); p[e0 + 5] = c127(cut); p[e0 + 6] = c127(res); p[e0 + 7] = Math.max(0, Math.min(3, j.fx[1]));
  [P.ATK, P.DEC, P.SUS, P.REL].forEach((id, i) => { p[id] = c127(j.adsr[i]); });
  p[P.ED_FLT] = Math.max(-64, Math.min(63, 2 * j.env));
  p[P.DIST] = 0; p[P.CHOR] = 0; p[P.DLY] = 0; p[P.REV] = 0;   // (dry, as the Juno: its chorus is CHOR, e7)
  p[P.ED_PIT] = 0; p[P.ED_SHP] = 0; p[P.LD_AMP] = 0; p[P.GLIDE] = 0; p[P.LWAVE] = 1;   // (the preset's own: none; the Juno's LFO a triangle)
  p[P.VOICE] = j.mono ? 1 : 0;
  if (j.x) {
    const [rate, delay, ldpit, ldflt, ldshp, , level, trans] = j.x;
    p[P.LRATE] = c127(rate); p[P.LFADE] = c127(delay); p[P.LD_PIT] = Math.max(-64, Math.min(63, ldpit));
    p[P.LD_FLT] = Math.max(-64, Math.min(63, Math.round(ldflt / 4))); p[P.LD_SHP] = Math.max(-64, Math.min(63, ldshp));
    p[P.LEVEL] = c127(level); p[P.TRANS] = Math.max(-24, Math.min(24, trans));
  }
  return p;
}
