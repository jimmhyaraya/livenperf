/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* TONE (Yei Edition, ENGI_TONE): J-B3, the organ of eng_wheel.c (shared/engines/je_organ.c) under its own number, so its
 * sounds have their own panel (jr106.c yei_panel_for: one panel an engine) while J-FISA keeps WHEEL with the COMBO
 * registrations. The same render, note-on and block, and the part's same state, whichever of the two plays it; its sounds
 * marked TONE_LAW play the original's one generator. REG here is the 16 tonewheel registrations only (0..15). Its sounds:
 * Felucca's five tonewheel presets (WHEEL_PRESETS[0..4]) and 19 more, INIT last. */
static const preset_t TONE_PRESETS[] = {
    /* name, {REG, SUB, BODY, TOP, PERC, CLICK, DRIVE, ROTR}, {A D S R}, fenv, mono, FX(DIST, CHORUS, DELAY, REVERB) */
    {"Full Organ", {15, 0, 0, 0, 0, 30, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 10, 35)},
    {"Jazz Perc", {4, 0, 0, 0, 2, 50, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 25)},
    {"Gospel", {6, 0, 0, 0, 1, 60, 25, 2}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 40)},
    {"Soft Flute", {1, 0, -2, 0, 0, 10, 0, 1}, {0, 64, 127, 55}, 0, 0, FX(0, 20, 15, 55)},
    {"Rock Drive", {7, 0, 0, 0, 0, 70, 100, 2}, {0, 64, 127, 40}, 0, 0, FX(35, 0, 10, 25)},
    {"Blues", {5, 0, 0, 0, 0, 40, 25, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Three Bars", {4, 0, 0, 0, 0, 40, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Chapel", {12, 0, 0, 0, 0, 10, 0, 0}, {6, 64, 127, 70}, 0, 0, FX(0, 0, 0, 80)},
    {"Smooth", {3, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Hollow", {2, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Tops", {8, 0, 0, 0, 0, 50, 0, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Clarinet", {9, 0, 0, 0, 0, 20, 0, 0}, {4, 64, 127, 45}, 0, 0, FX(0, 0, 10, 40)},
    {"Reed", {10, 0, 0, 0, 0, 20, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"String Bars", {11, 0, 0, 0, 0, 10, 0, 1}, {8, 64, 127, 60}, 0, 0, FX(0, 0, 10, 50)},
    {"Bright", {13, 0, 0, 0, 0, 40, 0, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Organ Bass", {1, 0, 4, 0, 0, 30, 0, 0}, {0, 64, 127, 16}, 0, 1, FX(0, 0, 0, 8)},
    {"Soft Perc", {5, 0, 0, 0, 3, 30, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Slow Perc", {3, 0, 0, 0, 6, 30, 0, 1}, {0, 64, 127, 45}, 0, 0, FX(0, 0, 0, 35)},
    {"Ballad", {3, 0, -1, 0, 0, 10, 0, 1}, {6, 64, 127, 70}, 0, 0, FX(0, 0, 10, 60)},
    {"Rotor Fast", {4, 0, 0, 0, 0, 40, 0, 2}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 30)},
    {"Grit", {7, 1, 0, 1, 0, 70, 110, 2}, {0, 64, 127, 35}, 0, 0, FX(40, 0, 0, 20)},
    {"Whisper", {0, 0, 0, 0, 0, 5, 0, 1}, {10, 64, 127, 60}, 0, 0, FX(0, 0, 10, 50)},
    {"Church", {15, 0, 0, 0, 0, 0, 0, 0}, {12, 64, 127, 90}, 0, 0, FX(0, 0, 0, 90)},
    {"Init", {4, 0, 0, 0, 0, 40, 0, 1}, {0, 64, 127, 40}, 0, 0, FX(0, 0, 0, 0)},
};
/* a sound of before to the console's own controls (TONE_LAW 2), when one of them is first moved: its registration bar by
 * bar, its percussion, its vibrato as the scanner's nearest. It sounds as the new organ does from there on; what it does
 * not move (its DRIVE, its click, its octave, a tremolo, a chorus) stays */
static void b3_up(int16_t *p)
{
    static const uint8_t PC[7] = {0, 1 | 4, 1 | 4 | 8, 1 | 2 | 4, 1 | 2 | 4 | 8, 1, 1 | 8};
    int16_t b[DRW_NP];
    uint32_t k, d = (uint32_t)clamp(p[P_LD_PIT], 0, 3);
    if (p[TONE_LAW] == 2)
        return;
    for (k = 0; k < DRW_NP; k++)
        b[k] = (int16_t)drw_level(p, k);
    for (k = 0; k < DRW_NP; k++)
        p[B3_BAR(k)] = b[k];
    p[B3_PERC] = PC[(uint32_t)p[P_E4] % 7u];
    p[B3_VON] = d != 0;
    p[B3_VSEL] = (int16_t)(d ? (d - 1u) * 2u : 5u);     /* V1 V2 V3; none: C3, off */
    p[P_LD_PIT] = 0;
    /* its LEVEL, so that it stays about as loud: there the bars shared one sum, here each adds its own (0.5 dB a step; a chord
     * with three bars 3.6 dB softer, tests/yei_b3real_test.c) */
    for (d = 0, k = 0; k < DRW_NP; k++)
        d += (uint32_t)(DRW_LV[b[k]] >> 5) * (uint32_t)(DRW_LV[b[k]] >> 5) >> 8;
    if ((p[B3_PERC] & 3) == 1)
        d /= 2u;
    for (k = 0; k < 24u && d < 27648u; k++)             /* 3 bars, and the 3.6 dB: 6.75 of them */
        d += d / 8u;
    for (; k == 0 && d > 30976u && p[P_LEVEL] > 1; d -= d / 9u)
        p[P_LEVEL]--;
    p[P_LEVEL] = (int16_t)clamp(p[P_LEVEL] + (int32_t)k, 0, 127);
    p[TONE_LAW] = 2;
}
static void tone_note_on(track_t *t, voice_t *v) { ORG_B3(t) ? b3_note_on(t, v) : organ_note_on(t, v); }
static void tone_block(track_t *t) { ORG_B3(t) ? b3_block(t) : organ_block(t); }
static void tone_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    ORG_B3(t) ? b3_render(t, v, out, n, m) : organ_render(t, v, out, n, m);
}
static const engine_t ENG_TONE = {
    .name = "TONE",
    .page_title = {"BARS", "TONE"},
    .edit = {
        {"REG", F_ENUM, 0, DRW_COMBO - 1u, 4, N_YEI_REG, 0},   /* (the 16 tonewheel registrations) */
        {"SUB", F_INT, -8, 8, 0, 0, 0},
        {"BODY", F_INT, -8, 8, 0, 0, 0},
        {"TOP", F_INT, -8, 8, 0, 0, 0},
        {"PERC", F_ENUM, 0, 6, 0, N_YEI_PERC, 0},
        {"CLICK", F_PCT, 0, 127, 40, 0, 0},
        {"DRV", F_PCT, 0, 127, 0, 0, 0},
        {"ROTR", F_ENUM, 0, 2, 1, N_DRW_ROTR, 0},
    },
    .presets = TONE_PRESETS,
    .npresets = NELEM(TONE_PRESETS),
    .note_on = tone_note_on,
    .render = tone_render,
    .knob = {P_E0, P_E4, P_E6, P_E7},
    .block = tone_block,
    .mem = sizeof(b3_part_t),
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
