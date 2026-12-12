/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* CHIP (LIVEnPERF 1.1, Jim 2026-12-11: LOFI + TRIO, one engine for the chip sounds): the game consoles' chips
 * (LOFI, eng_lofi.c) and the home computer's three-voice SID-style chip (TRIO, eng_trio.c) behind one EDIT. Its first
 * value, CHIP, picks the chip: 4BIT, 4B/2, 8BIT, 1BIT and STEP are LOFI's (and the rest of EDIT is LOFI's, value for
 * value: a LOFI sound is a CHIP sound as it was); SID LP, SID BP, SID HP and SID NOT are TRIO with that filter, the rest
 * of EDIT TRIO's in its order without its MODE (WAVE, INT2, INT3, DTN, CUT, RES, PW).
 * CHIP takes LOFI's engine number (3); TRIO's (6) is retired: its sounds come in as CHIP (engines.c eng_retired).
 * TRIO reads its values through chip_trio_p (its TRIO_P): the part's view in TRIO's order, made before each render. */
static const char *const N_CHIPK[] = {"4BIT", "4B/2", "8BIT", "1BIT", "STEP", "SIDLP", "SIDBP", "SIDHP", "SIDNT"};
#define CHIP_SID 5
#define CHIP_TRIO0 (sizeof LOFI_PRESETS / sizeof LOFI_PRESETS[0])   /* TRIO's presets: CHIP's from here on */
static int16_t chip_view[NPART][P_E7 + 1];
static uint8_t chip_in[NPART];                               /* TRIO is rendering for CHIP on that part */

static inline int chip_sid(const track_t *t) { return t->p[P_E0] >= CHIP_SID; }

static const int16_t *chip_trio_p(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk);
    return k < NPART && chip_in[k] ? chip_view[k] : t->p;
}
static void chip_view_fill(const track_t *t)
{
    uint32_t k = (uint32_t)(t - trk);
    int16_t *q;
    if (k >= NPART)
        return;
    q = chip_view[k];
    q[P_E0] = t->p[P_E1];                                  /* WAVE */
    q[P_E1] = t->p[P_E2];                                  /* INT2 */
    q[P_E2] = t->p[P_E3];                                  /* INT3 */
    q[P_E3] = t->p[P_E4];                                  /* DTN */
    q[P_E4] = (int16_t)(t->p[P_E0] - CHIP_SID);            /* MODE: the filter */
    q[P_E5] = t->p[P_E5];
    q[P_E6] = t->p[P_E6];
    q[P_E7] = t->p[P_E7];
}

/* in SID mode: TRIO's descriptors (their ranges), one place later */
static const param_desc_t CHIP_SID_D[8] = {
    {"CHIP", F_ENUM, 0, 8, 0, N_CHIPK, 0},
    {"WAVE", F_ENUM, 0, 15, 0, N_TRIO_WAVE, 0},
    {"INT2", F_SEMI, -24, 24, 0, 0, 0},
    {"INT3", F_SEMI, -24, 24, -12, 0, 0},
    {"DTN", F_INT, 0, 50, 6, 0, "ct"},
    {"CUT", F_CUTOFF, 0, 127, 80, 0, 0},
    {"RES", F_PCT, 0, 127, 40, 0, 0},
    {"PW", F_PCT, 0, 127, 64, 0, 0},
};
static const param_desc_t *chip_desc(const track_t *t, uint32_t k)
{
    const param_desc_t *d;
    if (!k)
        return 0;                                            /* (CHIP: edit[0], every chip) */
    if (chip_sid(t))
        return &CHIP_SID_D[k & 7u];
    d = lofi_desc(t, k);
    return d ? d : &ENG_LOFI.edit[k & 7u];                    /* (LOFI's ranges: EDIT's hold both chips' values) */
}

static void chip_note_on(track_t *t, voice_t *v)
{
    if (chip_sid(t))
        trio_note_on(t, v);
    else
        lofi_note_on(t, v);
}
static void chip_render(track_t *t, voice_t *v, int32_t *out, uint32_t n, const vmod_t *m)
{
    if (chip_sid(t)) {
        uint32_t k = (uint32_t)(t - trk) % NPART;
        chip_view_fill(t);
        chip_in[k] = 1;
        trio_render(t, v, out, n, m);
        chip_in[k] = 0;
    } else {
        lofi_render(t, v, out, n, m);
    }
}
static int32_t chip_amp(track_t *t, voice_t *v, int32_t adsr) { return chip_sid(t) ? adsr : lofi_amp(t, v, adsr); }
static void chip_spread(track_t *t, voice_t *v, uint32_t r)
{
    const int16_t *p = t->p;
    if (!chip_sid(t)) {
        lofi_spread(t, v, r);
        return;
    }
    v->ph[0] += r;                                           /* (as trio_spread, its values one place later) */
    v->ph[1] += uni_turns(r, v->pitch16, p[P_E2] * 16 + p[P_E4] * 16 / 100);
    v->ph[2] += uni_turns(r, v->pitch16, p[P_E3] * 16 - p[P_E4] * 16 / 100);
}

static const preset_t CHIP_PRESETS[] = {
    /* LOFI's, as they were: {CHIP, WAVE, DUTY, CRSH, SWP, VIB, ARP, TONE} */
    {"GAME LEAD", {0, 0, 32, 0, 0, 20, 0, 127}, {0, 60, 90, 30}, 0, 1, FX(0, 0, 36, 18)},
    {"PULSE BASS", {1, 1, 0, 0, 0, 0, 0, 90}, {0, 50, 70, 20}, 0, 1, FX(0, 0, 6, 0), XP(P_TRANS + 1, -12)},
    {"8BIT ARP", {2, 0, 96, 0, 0, 0, 2, 110}, {0, 60, 80, 40}, 0, 0, FX(0, 0, 30, 20), ARP(1, 2, 2, 40)},
    {"TRI BASS", {2, 1, 64, 0, 0, 0, 0, 127}, {0, 50, 80, 20}, 0, 1, FX(0, 0, 0, 4), XP(P_TRANS + 1, -12)},
    {"CHIP CHORD", {2, 0, 32, 0, 0, 0, 2, 110}, {0, 60, 80, 40}, 0, 0, FX(0, 0, 30, 20)},
    {"1BIT BEEP", {3, 0, 64, 0, 0, 0, 0, 100}, {0, 40, 60, 20}, 0, 0, FX(0, 0, 25, 15)},
    {"WAVE LEAD", {0, 4, 40, 0, 0, 40, 0, 120}, {2, 60, 100, 30}, 0, 1, FX(0, 0, 30, 20), XP(P_GLIDE + 1, 30)},
    {"CHIP NOISE", {2, 3, 64, 0, 90, 0, 0, 127}, {0, 55, 0, 24}, 0, 0, FX(0, 0, 10, 10)},
    /* TRIO's: {CHIP = SID + its MODE, WAVE, INT2, INT3, DTN, CUT, RES, PW} */
    {"FAT BASS", {5, 0, 0, -12, 9, 72, 45, 64}, {0, 64, 80, 25}, 40, 1, FX(22, 0, 0, 6), XP(P_TRANS + 1, -24)},
    {"MIN STAB", {5, 0, 3, 7, 6, 82, 20, 64}, {0, 66, 26, 36}, 30, 0, FX(0, 20, 20, 30)},
    {"MIN7 STAB", {5, 3, 3, 10, 5, 75, 15, 64}, {0, 66, 28, 40}, 20, 0, FX(0, 25, 18, 30)},
    {"RAVE STAB", {5, 0, 3, 7, 14, 98, 30, 64}, {0, 66, 30, 34}, 40, 0, FX(16, 20, 24, 30)},
    {"DUB CHORD", {5, 3, 3, 10, 6, 68, 40, 64}, {0, 66, 22, 46}, 28, 0, FX(0, 10, 72, 40)},
    {"SAW PAD", {5, 0, 0, 12, 30, 72, 10, 64}, {52, 90, 115, 86}, 6, 0, FX(0, 40, 20, 60)},
    {"SYNC LEAD", {5, 9, 9, 0, 0, 82, 30, 64}, {2, 70, 100, 40}, 18, 1, FX(0, 10, 30, 22), XP(P_GLIDE + 1, 56)},
    {"HOOVER", {5, 0, 0, -12, 40, 70, 20, 64}, {10, 70, 110, 40}, 10, 1, FX(10, 40, 10, 24), XP(P_GLIDE + 1, 70)},
    {"ACCORDION", {5, 1, 0, 12, 14, 92, 10, 40}, {6, 70, 118, 24}, 0, 0, FX(0, 20, 0, 22)},
    {"ENSEMBLE", {5, 0, 12, 0, 10, 85, 0, 64}, {50, 90, 118, 80}, 0, 0, FX(0, 90, 10, 55)},
    {"80S POLY", {5, 0, 0, 12, 12, 70, 30, 64}, {2, 72, 70, 50}, 34, 0, FX(0, 50, 22, 34)},
    {"SQR LEAD", {5, 1, 0, 12, 4, 90, 20, 50}, {2, 70, 110, 30}, 10, 1, FX(0, 10, 28, 22), XP(P_GLIDE + 1, 40)},
    {"POWER STAB", {5, 0, 7, 12, 8, 85, 25, 64}, {0, 70, 50, 36}, 30, 0, FX(16, 10, 20, 25)},
    {"PULSE PAD", {5, 1, 0, 12, 20, 70, 10, 30}, {60, 90, 115, 85}, 0, 0, FX(0, 50, 20, 60), XP(P_LD_SHP + 1, 25, P_LRATE + 1, 30)},
    {"INIT", {0, 0, 64, 0, 0, 0, 0, 127}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
};

static const engine_t ENG_CHIP = {
    "CHIP", {"CHIP", "MOTN"},
    {
        {"CHIP", F_ENUM, 0, 8, 0, N_CHIPK, 0},
        /* (the stores clamp to these: both chips' ranges; the screens show chip_desc's) */
        {"WAVE", F_ENUM, 0, 15, 0, N_TRIO_WAVE, 0},
        {"DUTY", F_INT, -24, 127, 64, 0, 0},
        {"CRSH", F_INT, -24, 127, 0, 0, 0},
        {"SWP", F_PCT, 0, 127, 0, 0, 0},
        {"VIB", F_PCT, 0, 127, 0, 0, 0},
        {"ARP", F_PCT, 0, 127, 0, 0, 0},
        {"TONE", F_PCT, 0, 127, 127, 0, 0},
    },
    CHIP_PRESETS, sizeof(CHIP_PRESETS) / sizeof(CHIP_PRESETS[0]), 1, chip_note_on, chip_render,
    0x3F2C, {P_E1, P_E2, P_E5, P_E7}, 0, chip_amp, chip_desc, 0, 0, 0, chip_spread, 0,
};
