/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.4 (JJ, Jim 2026-12-19): TONE, J-B3's engine: the WHEEL engine (eng_wheel.c, Felucca-Engines' tonewheel
 * organ: nine drawbar partials, PERC, CLICK, DRIVE, the rotary speaker) under its own number (ENGI_TONE), so the panel
 * framework gives its sounds their own panel (jr106.c yei_panel_for: one panel an engine) while J-FISA keeps WHEEL with
 * the COMBO registrations. The same render, note-on and block as WHEEL (its per-part state is the part's, whichever of
 * the two plays it); (0.6.5: its sounds marked TONE_LAW play the
 * original's one generator, eng_wheel.c.) REG here is the 16 tonewheel registrations only (DRW_REG 0..15, not the COMBO ones). Its sounds:
 * Felucca's five tonewheel presets (WHEEL_PRESETS[0..4]) and 18 more, INIT last. */
static const preset_t TONE_PRESETS[] = {
    /* name, {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono, FX(DIST, CHORUS, DELAY, REVERB) */
    {"Full Organ", {15, 0, 0, 0, 0, 30, 20, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35)},
    {"Jazz Perc", {4, 0, 0, 0, 2, 50, 8, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25)},
    {"Gospel", {6, 0, 0, 0, 1, 60, 40, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40)},
    {"Soft Flute", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55)},
    {"Rock Drive", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25)},
    {"Blues", {5, 0, 0, 0, 0, 40, 30, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Three Bars", {4, 0, 0, 0, 0, 40, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Chapel", {12, 0, 0, 0, 0, 10, 0, 0}, {6, 64, 127, 70}, 0, 0, FX(0, 0, 0, 80)},
    {"Smooth", {3, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Hollow", {2, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Tops", {8, 0, 0, 0, 0, 50, 20, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Clarinet", {9, 0, 0, 0, 0, 20, 0, 0}, {4, 64, 127, 45}, 0, 0, FX(0, 0, 10, 40)},
    {"Reed", {10, 0, 0, 0, 0, 20, 10, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"String Bars", {11, 0, 0, 0, 0, 10, 0, 1}, {8, 64, 127, 60}, 0, 0, FX(0, 0, 10, 50)},
    {"Bright", {13, 0, 0, 0, 0, 40, 10, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Organ Bass", {1, 0, 4, 0, 0, 30, 0, 0}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 8)},
    {"Soft Perc", {5, 0, 0, 0, 3, 30, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Slow Perc", {3, 0, 0, 0, 6, 30, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Ballad", {3, 0, -1, 0, 0, 10, 0, 1}, {6, 64, 127, 70}, 0, 0, FX(0, 0, 10, 60)},
    {"Rotor Fast", {4, 0, 0, 0, 0, 40, 20, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Grit", {7, 1, 0, 1, 0, 70, 110, 2}, {0, 64, 127, 35}, 0, 0, FX(40, 0, 0, 20)},
    {"Whisper", {0, 0, 0, 0, 0, 5, 0, 1}, {10, 64, 127, 60}, 0, 0, FX(0, 0, 10, 50)},
    {"Church", {15, 0, 0, 0, 0, 0, 0, 0}, {12, 64, 127, 90}, 0, 0, FX(0, 0, 0, 90)},
    {"Init", {4, 0, 0, 0, 0, 40, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 0)},
};
static const engine_t ENG_TONE = {
    .name = "TONE",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, DRW_COMBO - 1u, 4, N_DRW_REG, 0},   /* (the 16 tonewheel registrations) */
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_DRW_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = TONE_PRESETS,
    .npresets = NELEM(TONE_PRESETS),
    .note_on = wheel_note_on,
    .render = wheel_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = wheel_block,
};
/* the rest of preset pi (engines.c yei_preset_x). 0.6.5: the original's laws (eng_wheel.c TONE_LAW); the LFO at the
 * vibrato scanner's speed (6.87 Hz: 7.0), for VIB ON and TREMOLO */
static void tone_preset_x(int16_t *p, uint32_t pi)
{
    p[TONE_LAW] = 1;
    p[P_LRATE] = 94;
    if (pi == 15u)                                      /* Organ Bass: the pedals, an octave under the keys (8' 4' there: */
        p[P_TRANS] = -12;                               /* what 16' 8' were), its lowest octave the complex tones */
}
