// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// The short labels the firmware gives an engine's 8 values (E1..E8; eng_*.c), by engine name: what a unit's DESC answers
// and so what the EDIT cells read. The demo's mock answers DESC from it (the pictures of gr-e-*.js are made for these
// same values). Same table as test/graphs-labels.json.
export const ENGINE_LABELS = {
  TINE: ["MODE", "BELL", "BARK", "DEC", "TREM", "RATE", "TONE", "PICK"],
  BLADE: ["BAL", "WAV1", "WAV2", "DTUN", "SLOW", "TCH", "CUT", "RES"],
  OPS4: ["ALG", "R2", "R3", "R4", "IDX", "MDEC", "FB", "-"],
  CHIP: ["CHIP", "WAVE", "DUTY", "CRSH", "SWP", "VIB", "ARP", "TONE"],
  NOISE: ["MODE", "COLR", "FREQ", "RES", "TRK", "DENS", "DRFT", "CRSH"],
  LADDER: ["WAVE", "WAV2", "DTN", "OSC2", "OSC3", "CUT", "EMPH", "DRV"],
  WHEEL: ["REG", "SUB", "BODY", "TOP", "PERC", "CLICK", "DRV", "ROTR"],
  ANALOG: ["WAVE", "DTN", "MIX", "NOIS", "CUT", "RES", "DRV", "KTR"],
  ACID: ["WAVE", "CUT", "RES", "ENVM", "DEC", "ACC", "DRV", "TUNE"],
  PHASE: ["WAVE", "WAVE2", "DCW", "ENV", "DTN", "LINE", "SUB", "FOLD"],
  LA: ["ATK", "ALVL", "ALEN", "WAVE", "DTUN", "SWEL", "CUT", "RES"],
  POLYMOD: ["WAVA", "WAVB", "TUNB", "MIXB", "PMOD", "ROUT", "CUT", "RES"],
  SAMPLE: ["SET", "TUNE", "BITS", "LOOP", "CUT", "-", "DRV", "-"],
  WAVE: ["TABL", "POS", "ENV", "TAB2", "VECT", "MOVE", "CUT", "RES"],
  REZO: ["SRC", "BODY", "SIZE", "DAMP", "BRIT", "POS", "TOUCH", "AIR"],
  SUPERSAW: ["DTUN", "MIX", "SAWS", "SUB", "HPF", "CUT", "RES", "DRV"],
  TRIO: ["WAVE", "INT2", "INT3", "DTN", "MODE", "CUT", "RES", "PW"],
  DCO: ["PLS", "SAW", "SUB", "NOIS", "HPF", "CUT", "RES", "CHOR"],
  SLICE: ["SRC", "DIV", "START", "PTCH", "MODE", "REV", "DCAY", "TONE"],
  PHYS: ["MODEL", "STRC", "BRIT", "DAMP", "POS", "ACC", "BOW", "EXC"],
  REED: ["REG", "DTUN", "BRIG", "AIR", "BELW", "SHKE", "CUT", "RES"],
  LOFI: ["CHIP", "WAVE", "DUTY", "CRSH", "SWP", "VIB", "ARP", "TONE"],
  VOICE: ["VOWL", "VOWL2", "TALK", "SHIFT", "BUZZ", "BRTH", "Q", "RAND"],
  FM6: ["ALG", "FB", "MLVL", "MRAT", "MEG", "VMOD", "DTUN", "PTCH"],
  CLAV: ["PICK", "FILT", "TONE", "DEC", "SNAP", "DRV", "VELS", "MUTE"],
  STRINGS: ["VLN", "VLA", "CEL", "BASS", "TONE", "ENS", "CRSC", "SPD"],
};
// the engine numbers of the editor protocol (params.c N_ENGNAME; "-" a retired place)
export const ENGINE_NAMES = ["ANALOG", "-", "PHASE", "CHIP", "SAMPLE", "VOICE", "-", "WHEEL", "-", "FM6", "PHYS", "NOISE",
  "LADDER", "POLYMOD", "DCO", "ACID", "STRINGS", "TINE", "CLAV", "OPS4", "SLICE", "WAVE", "SUPERSAW", "LA", "REED", "BLADE", "REZO"];
