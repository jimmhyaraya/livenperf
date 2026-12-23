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
  MLVL: "MOD LEVEL", MRAT: "MOD RATIO", MEG: "MOD SPEED", VMOD: "VELOCITY MOD", DTUN: "DETUNE", PTCH: "PATCH", VIB: "VIBRATO",
};
// (RD-27) the same words in Spanish (the English word is the key); what is not here stays as it is (the unit's own short labels)
const ES = {
  LEVEL: "NIVEL", ATTACK: "ATAQUE", DECAY: "CAÍDA", SUSTAIN: "SOSTÉN", RELEASE: "SUELTA", "TO PITCH": "A TONO", "TO SHAPE": "A FORMA", "TO AMP": "A AMP",
  "TO FILTER": "A FILTRO", "TO DCW": "A DCW", RATE: "VELOC.", WAVE: "ONDA", "WAVE A": "ONDA A", PHASE: "FASE", "FADE IN": "ENTRADA", MODE: "MODO", OCTAVES: "OCTAVAS",
  SWING: "SWING", ORDER: "ORDEN", SCALE: "ESCALA", QUANTIZE: "CUANTIZ", TRANSPOSE: "TRANSP", LENGTH: "LARGO", DIVISION: "DIVISIÓN", DISTORT: "DISTORS.",
  CHORUS: "CORO", DELAY: "ECO", REVERB: "REVERB", VOICE: "VOZ", GLIDE: "GLIDE", "GL MODE": "MODO GL", PRIORITY: "PRIOR.", DETUNE: "DESAF.",
  SLICER: "SLICER", PATTERN: "PATRÓN", DEPTH: "PROFUND.", CHORD: "ACORDE", FILTER: "FILTRO", INSERT: "INSERTO", TYPE: "TIPO", "ENV SYNC": "SYNC ENV",
  TRIGGER: "DISPARO", POLARITY: "POLARIDAD", AFTERTOUCH: "AFTERTOUCH", SHAPE: "FORMA", CUTOFF: "CORTE", RESONANCE: "RESONANCIA", "ENV AMOUNT": "CANT ENV",
  OSCILLATOR: "OSCILADOR", ALGORITHM: "ALGORITMO", FREQUENCY: "FRECUENCIA", FEEDBACK: "REALIM", MODULATION: "MODULACIÓN", SPEED: "VELOCIDAD", WIDTH: "ANCHO",
  "MOD LEVEL": "NIVEL MOD", "MOD RATIO": "RATIO MOD", "MOD SPEED": "VELOC MOD", "VELOCITY MOD": "MOD VELOC", PATCH: "PARCHE", HOLD: "SOSTENER", MUTE: "MUTE",
};
// (RD-27) the graph tabs (an engine's picture titles) in Spanish; the rest keeps its English name
const TABES = { FILTER: "FILTRO", "KEY TRACK": "SEGUIM.", DRIVE: "SATURAC.", BEAT: "BATIDO", SPECTRUM: "ESPECTRO", TONE: "TONO", KEYS: "TECLAS", HARMONICS: "ARMÓNICOS", WAVE: "ONDA",
  SWELL: "CRESCENDO", STRIKE: "GOLPE", OUT: "SALIDA", MODES: "MODOS", EXCITE: "EXCITAR", ALGORITHM: "ALGORITMO", WAVETABLE: "TABLA ONDA", VOWEL: "VOCAL", VECTOR: "VECTOR",
  TREMOLO: "TREMOLO", TOUCH: "TOQUE", SUSTAIN: "SOSTÉN", STRUCTURE: "ESTRUCT.", SOURCE: "FUENTE", SECTIONS: "SECCIONES", SAMPLE: "MUESTRA", REGISTER: "REGISTRO",
  PLAY: "TOQUE", NOTE: "NOTA", OPERATORS: "OPERADORES", MOTION: "MOVIMIENTO", MIX: "MEZCLA", LINES: "LÍNEAS", LAYERS: "CAPAS", FEEDBACK: "REALIM.", DETUNE: "DESAF.",
  CHORUS: "CORO", CABINET: "GABINETE", BRIGHTNESS: "BRILLO", BEND: "BEND", INDEX: "ÍNDICE", GRAIN: "GRANO", FORMANTS: "FORMANTES", FOLD: "PLIEGUE", DRIFT: "DERIVA", HIT: "GOLPE", "ACCENT RUN": "ACENTO" };
export const tabLabel = (t, lang) => { const u = String(t).toUpperCase(); return lang === "es" && TABES[u] ? TABES[u] : u; };
// group: the picture class of the group ("sc-env", "sc-lfo": there FLT is the amount sent to the filter); elsewhere FLT is the filter itself
export function fullLabel(short, group, lang) {
  const w = fullLabel0(short, group);
  if (lang === "es" && w === "DELAY" && group === "sc-lfo") return "RETARDO";   // (the J-106 LFO's, not the echo)
  return lang === "es" && ES[w] ? ES[w] : w;
}
function fullLabel0(short, group) {
  const k = String(short == null ? "" : short).trim().toUpperCase();
  if (k === "FLT") return group === "sc-env" || group === "sc-lfo" ? "TO FILTER" : "FILTER";
  if (k === "DCW" && (group === "sc-env" || group === "sc-lfo")) return "TO DCW";   // (J-CZ1)
  return FULL[k] || String(short == null ? "" : short);
}
// category colours (the lists, the song's places, the chips)
export const KCOL = { BASS: "#E0664A", KEYS: "#E3CF5C", ORGN: "#D05470", PAD: "#6E9BE0", LEAD: "#6CBE8C", PLCK: "#6FC2C9", STAB: "#B77FC4", FX: "#D8D0C4" };
