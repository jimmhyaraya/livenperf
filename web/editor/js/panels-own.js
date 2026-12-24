// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// The panels of LIVEnPERF's own engines (js/panel.js draws them, as the ten J- ones). Each follows the instrument its engine learned from, in
// the order the player's hands know: the bass box's one row of knobs, the string machine's sections, the stage piano's preamp, the clavinet's
// rocker tabs and its mute slider, the accordion's registers, the wavetable's two tables, the two partials. The ones with no such
// instrument (ANALOG, PHYS, VOICE, NOISE, SAMPLE, SLICE) follow the sound's way: what makes it, what shapes it, how it moves.
// A cell without a label takes the name the unit gives it, which changes with the engine's own mode (PHYS, NOISE, ANALOG).
const S = (title, w, ...rows) => ({ title, w, rows: rows.map((cells) => ({ cells })) });
const ADSR = [["ATTACK", 1], ["DECAY", 2], ["SUSTAIN", 3], ["RELEASE", 4]], WV = { pick: 10, label: "WAVE", n: ["SIN", "TRI", "SAW", "SQR", "S&H"] };
const LFO = (w, ...to) => S("LFO", w, [WV, ["RATE", 9], ["FADE IN", 12], ...to]), ENV = (w = 5, title = "ENVELOPE") => S(title, w, ADSR);
const PITCH = ["PITCH", 13], FILT = ["FILTER", 14], SHAPE = ["SHAPE", 15], AMP = ["AMP", 16], GLIDE = S("GLIDE", 1.8, [["TIME", 38]]);
export const OWN_PANELS = {
  ANALOG: { rows: [
    [S("OSCILLATORS", 9, [{ pick: 64, label: "WAVE", n: ["SAW", "SQR", "TRI", "SIN", "PWM", "SYNC", "SUB"] }, ["", 65], ["", 66], ["NOISE", 67]])],
    [S("FILTER", 10, [{ pick: 58, label: "TYPE", n: ["LP", "BP", "HP"] }, ["CUTOFF", 68], ["RESONANCE", 69], ["ENV", 5], ["KEYBOARD", 71], ["DRIVE", 70]]), ENV()],
    [LFO(9, PITCH, FILT, SHAPE, AMP), S("ENV TO", 4, [["PITCH", 6], ["SHAPE", 7]]), GLIDE]] },
  SUPERSAW: { skin: "f", rows: [
    [S("SUPER SAW", 8, [{ pick: 66, label: "SAWS", n: ["3", "5", "7"] }, ["DETUNE", 64], ["MIX", 65], ["SUB", 67]]), S("FILTER", 8, [["HPF", 68], ["CUTOFF", 69], ["RESONANCE", 70], ["ENV", 5], ["DRIVE", 71]])],
    [ENV(), LFO(9, PITCH, FILT, AMP), GLIDE]] },
  ACID: { rows: [
    [S("BASS LINE", 12, [["TUNING", 71], ["CUTOFF", 65], ["RESONANCE", 66], ["ENV MOD", 67], ["DECAY", 68], ["ACCENT", 69]])],
    [S("WAVEFORM", 4, [{ pick: 64, n: ["SAW", "SQUARE"], ic: ["saw", "sqr"] }]), S("OUTPUT", 3, [["DRIVE", 70]]), S("SLIDE", 3, [["TIME", 38]]), ENV(5, "VOLUME")]] },
  STRINGS: { skin: "f", rows: [
    [S("SECTIONS", 7, [["VIOLIN", 64], ["VIOLA", 65], ["CELLO", 66], ["BASS", 67]]), S("CRESCENDO", 2.4, [["TIME", 70]]), S("ENSEMBLE", 4, [["DEPTH", 69], ["SPEED", 71]]), S("TONE", 2, [["BRIGHT", 68]])],
    [ENV(6), LFO(9, PITCH, AMP)]] },
  TINE: { rows: [
    [S("PIANO", 4, [{ pick: 64, n: ["TINE", "REED"] }]), S("PREAMP", 3, [["TONE", 70]]), S("VIBRATO", 5, [["INTENSITY", 68], ["SPEED", 69]])],
    [S("STRIKE", 5, [["BELL", 65], ["DECAY", 67]]), S("PICKUP", 5, [["BARK", 66], ["POSITION", 71]]), ENV(7)]] },
  CLAV: { rows: [
    [S("PICKUPS", 6, [{ pick: 64, n: ["NECK", "BRIDGE", "BOTH", "B - N"], tab: true }]), S("TONE", 6, [{ pick: 65, n: ["BRILL", "TREBLE", "MEDIUM", "SOFT"], tab: true }]), S("MUTE", 1.8, [["DAMPER", 71, "f"]])],
    [S("STRIKE", 8, [["BRIGHT", 66], ["DECAY", 67], ["SNAP", 68], ["VELOCITY", 70]]), S("AMP", 2, [["DRIVE", 69]]), ENV(6)]] },
  REED: { skin: "f", rows: [
    [S("REGISTERS", 12, [{ pick: 64, n: ["8'", "16'", "16+8", "MUSETTE", "MASTER", "BANDO", "HARM"], tab: true }]), S("REEDS", 5, [["DETUNE", 65], ["BRIGHT", 66], ["AIR", 67]])],
    [S("BELLOWS", 4, [["PRESSURE", 68], ["SHAKE", 69]]), S("CABINET", 4, [["CUTOFF", 70], ["RESONANCE", 71]]), ENV(5)]] },
  WAVE: { rows: [
    [S("WAVETABLE A", 9, [{ pick: 64, n: ["BASIC", "RESO", "PWM", "SYNC", "VOCAL", "ORGAN", "BELL", "DIGI"], tab: true }]), S("SCAN", 5, [["POSITION", 65], ["ENV", 66], ["LFO", 15]])],
    [S("WAVETABLE B", 9, [{ pick: 67, n: ["BASIC", "RESO", "PWM", "SYNC", "VOCAL", "ORGAN", "BELL", "DIGI"], tab: true }]), S("VECTOR", 5, [["A - B", 68], ["MOTION", 69]])],
    [S("FILTER", 5, [["CUTOFF", 70], ["RESONANCE", 71], ["ENV", 5]]), ENV(), LFO(8, PITCH, FILT)]] },
  LA: { rows: [
    [S("ATTACK PARTIAL", 10, [{ pick: 64, n: ["BREATH", "MALLET", "BELL", "PLUCK", "HAMMER", "SLAP", "BOW", "VOX"], tab: true }, ["LEVEL", 65], ["LENGTH", 66]])],
    [S("SUSTAIN PARTIAL", 8, [{ pick: 67, label: "WAVE", n: ["SAW", "SQR", "SINE", "TRI"] }, ["DETUNE", 68], ["SWELL", 69]]), S("FILTER", 5, [["CUTOFF", 70], ["RESONANCE", 71], ["ENV", 5]])],
    [ENV(6), LFO(8, PITCH, FILT, AMP)]] },
  PHYS: { rows: [
    [S("BODY", 11, [{ pick: 64, label: "MODEL", n: ["BARS", "STRING", "DRUM", "SYMP"] }, ["", 65], ["BRIGHT", 66], ["DAMPING", 67]])],
    [S("EXCITER", 8, [["", 68], ["ACCENT", 69], ["", 70], ["MALLET", 71]]), ENV(6)], [LFO(9, PITCH, FILT, AMP), GLIDE]] },
  VOICE: { rows: [
    [S("MOUTH", 8, [["VOWEL 1", 64], ["TALK TIME", 66], ["VOWEL 2", 65]]), S("THROAT", 5, [["SIZE", 67], ["FOCUS", 70]])],
    [S("VOICE SOURCE", 5, [["BUZZ", 68], ["BREATH", 69]]), S("CHOIR", 2.4, [["SPREAD", 71]]), ENV(6)], [LFO(9, PITCH, SHAPE, AMP), GLIDE]] },
  NOISE: { rows: [
    [S("SOURCE", 10, [{ pick: 64, label: "MODE", n: ["ANALOG", "DUST", "LFSR", "METAL"] }, ["COLOR", 65], ["", 69], ["", 71]])],
    [S("FILTER", 7, [["CUTOFF", 66], ["RESONANCE", 67], ["ENV", 5], ["KEYBOARD", 68]]), S("MOTION", 2, [["DRIFT", 70]]), ENV()], [LFO(9, PITCH, FILT, AMP)]] },
  SAMPLE: { rows: [
    [S("SAMPLE", 7, [["SET", 64], ["TUNE", 65], { pick1: 67, n: ["LOOP"] }]), S("TONE", 6, [["CUTOFF", 68], ["BITS", 66], ["DRIVE", 70]])], [ENV(6), LFO(9, PITCH, FILT, AMP)]] },
  SLICE: { rows: [
    [S("LOOP", 7, [{ pick: 64, label: "SOURCE", n: ["BREAK", "USR1", "USR2", "USR3"] }, ["PITCH", 67]]), S("CUT IN", 8, [{ pick: 65, label: "SLICES", n: ["4", "8", "16", "32", "AUTO"] }, ["START", 66]])],
    [S("KEYS", 7, [{ pick: 68, label: "PLAY", n: ["ONE", "GATE", "LOOP"] }, { pick1: 69, n: ["REVERSE"] }]), S("SLICE", 4, [["DECAY", 70], ["TONE", 71]]), ENV()]] },
};
// the unit's short names of the cells that take them, in words
const WORDS = { DTN: "DETUNE", STRC: "STRUCTURE", HARM: "HARMONICS", CHRD: "CHORD", POS: "POSITION", SYMP: "SYMPATHY", DENS: "DENSITY", LEN: "LENGTH", CRSH: "CRUSH", CLK: "CLOCK" };
export const ownWord = (l) => WORDS[String(l).trim().toUpperCase()] || null;
