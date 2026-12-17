// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// LIVEnPERF editor 2.0: the unit's short labels (4-5 letters on its screen) as plain words for the web.
const FULL = {
  LVL: "LEVEL", ATK: "ATTACK", DEC: "DECAY", SUS: "SUSTAIN", REL: "RELEASE", PIT: "TO PITCH", SHP: "TO SHAPE", TRIM: "TRIM",
  RATE: "RATE", WAVE: "WAVE", WAV: "WAVE", WAVA: "WAVE A", PHS: "PHASE", FADE: "FADE IN", AMP: "TO AMP", MODE: "MODE", OCT: "OCTAVES",
  GATE: "GATE", SWG: "SWING", PROB: "PROB", HOLD: "HOLD", ORD: "ORDER", ROOT: "ROOT", SCL: "SCALE", QNT: "QUANTIZE", TRN: "TRANSPOSE",
  LEN: "LENGTH", DIV: "DIVISION", DST: "DISTORT", CHO: "CHORUS", DLY: "DELAY", REV: "REVERB", VCE: "VOICE", GLD: "GLIDE", PAN: "PAN",
  MUTE: "MUTE", GLMOD: "GL MODE", PRIO: "PRIORITY", ALLOC: "ALLOC", DTUNE: "DETUNE", SLCR: "SLICER", PAT: "PATTERN", DEPTH: "DEPTH",
  CHORD: "CHORD", FILT: "FILTER", STRUM: "STRUM", VLEAD: "VOICE LEAD", INSRT: "INSERT", INS: "INSERT", MIX: "MIX", TYPE: "TYPE",
  ESYNC: "ENV SYNC", SYNC: "SYNC", TRIG: "TRIGGER", POL: "POLARITY", AT: "AFTERTOUCH",
  SHAPE: "SHAPE", DETUNE: "DETUNE", SUB: "SUB", CUT: "CUTOFF", CUTOFF: "CUTOFF", RES: "RESONANCE", RESO: "RESONANCE", "ENV AMT": "ENV AMOUNT",
  DRIVE: "DRIVE", OSC: "OSCILLATOR", ALG: "ALGORITHM", FREQ: "FREQUENCY", FB: "FEEDBACK", MOD: "MODULATION", SPD: "SPEED", DET: "DETUNE", WID: "WIDTH",
  MLVL: "MOD LEVEL", MRAT: "MOD RATIO", MEG: "MOD SPEED", VMOD: "VELOCITY MOD", DTUN: "DETUNE", PTCH: "PATCH",
};
// (RD-27) the same words in Spanish (the English word is the key); what is not here stays as it is (the unit's own short labels)
const ES = {
  LEVEL: "NIVEL", ATTACK: "ATAQUE", DECAY: "CAÍDA", SUSTAIN: "SOSTÉN", RELEASE: "SUELTA", "TO PITCH": "A TONO", "TO SHAPE": "A FORMA", "TO AMP": "A AMP",
  "TO FILTER": "A FILTRO", RATE: "VELOC", WAVE: "ONDA", "WAVE A": "ONDA A", PHASE: "FASE", "FADE IN": "ENTRADA", MODE: "MODO", OCTAVES: "OCTAVAS",
  SWING: "SWING", ORDER: "ORDEN", SCALE: "ESCALA", QUANTIZE: "CUANTIZ", TRANSPOSE: "TRANSP", LENGTH: "LARGO", DIVISION: "DIVISIÓN", DISTORT: "DISTORSIÓN",
  CHORUS: "CORO", DELAY: "ECO", REVERB: "REVERB", VOICE: "VOZ", GLIDE: "GLIDE", "GL MODE": "MODO GL", PRIORITY: "PRIORIDAD", DETUNE: "DESAFINE",
  SLICER: "SLICER", PATTERN: "PATRÓN", DEPTH: "PROFUNDIDAD", CHORD: "ACORDE", FILTER: "FILTRO", INSERT: "INSERTO", TYPE: "TIPO", "ENV SYNC": "SYNC ENV",
  TRIGGER: "DISPARO", POLARITY: "POLARIDAD", AFTERTOUCH: "AFTERTOUCH", SHAPE: "FORMA", CUTOFF: "CORTE", RESONANCE: "RESONANCIA", "ENV AMOUNT": "CANT ENV",
  OSCILLATOR: "OSCILADOR", ALGORITHM: "ALGORITMO", FREQUENCY: "FRECUENCIA", FEEDBACK: "REALIM", MODULATION: "MODULACIÓN", SPEED: "VELOCIDAD", WIDTH: "ANCHO",
  "MOD LEVEL": "NIVEL MOD", "MOD RATIO": "RATIO MOD", "MOD SPEED": "VELOC MOD", "VELOCITY MOD": "MOD VELOC", PATCH: "PARCHE", HOLD: "SOSTENER", MUTE: "MUTE",
};
// group: the picture class of the group ("sc-env", "sc-lfo": there FLT is the amount sent to the filter); elsewhere FLT is the filter itself
export function fullLabel(short, group, lang) {
  const w = fullLabel0(short, group);
  return lang === "es" && ES[w] ? ES[w] : w;
}
function fullLabel0(short, group) {
  const k = String(short == null ? "" : short).trim().toUpperCase();
  if (k === "FLT") return group === "sc-env" || group === "sc-lfo" ? "TO FILTER" : "FILTER";
  return FULL[k] || String(short == null ? "" : short);
}
// category colours (the lists, the song's places, the chips)
export const KCOL = { BASS: "#E0664A", KEYS: "#E3CF5C", ORGN: "#D05470", PAD: "#6E9BE0", LEAD: "#6CBE8C", PLCK: "#6FC2C9", STAB: "#B77FC4", FX: "#D8D0C4" };
