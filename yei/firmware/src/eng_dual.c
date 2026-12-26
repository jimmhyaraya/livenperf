/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* DUAL (J-C80, engine 16: core.h ENGI_DUAL): inspired by a classic 1977 eight-voice polysynth, its two channels whole.
 * The engine is shared with LIVEnPERF: shared/engines/je_c80b.c (its description there). Here: where its values are, the
 * tones of its TONE SELECTOR, the factory sounds.
 * No value of voice.c's own touches it (the engine's envelopes are its own: engine_t.ownenv), so the places of those, of
 * the matrix (mod.c: none on this engine), of the retired engines', of the INSERT and the SLICER (neither here: c8_up, c8_new)
 * and of settings this synth has no control for (their readers ask OWN_PAR, voice.c) hold its 68: every store keeps them. */
#define C8_LAW P_FM2_ATK               /* 4: these values; 3: 0.9.5 to 0.9.7's; else a sound of before (c8_up) */
static const uint8_t C8_ID[2][25] = {  /* je_c80b.c C8_PSPD .. C8_AB, channel I (its volume's envelope the track's: the faders) and II */
    {P_LN0, P_LN1, P_ED_FX, P_LN2, P_LN3, P_LN4, P_LN5, P_LN6, P_LN7, P_FM1_ATK, P_FM1_DEC, P_FM1_SUS, P_FM1_REL, P_FM1_LEVEL,
     P_FM2_DEC, P_ATK, P_DEC, P_SUS, P_REL, P_FM2_SUS, P_FM2_REL, P_FM2_LEVEL, P_SLCR, P_SLPAT, P_SLRATE},
    {P_M1SRC, P_M1DST, P_M1AMT, P_M2SRC, P_M2DST, P_M2AMT, P_M3SRC, P_M3DST, P_M3AMT, P_M4SRC, P_M4DST, P_M4AMT, P_FM3_ATK, P_FM3_DEC,
     P_FM3_SUS, P_FM3_REL, P_FM3_LEVEL, P_FM4_ATK, P_FM4_DEC, P_FM4_SUS, P_FM4_REL, P_FM4_LEVEL, P_SLDEPTH, P_IA, P_IB}};
#define C8_V(k, x) C8_ID[k][x]
#define C8_MIX P_E0
#define C8_DET P_E1
#define C8_BRI P_E2
#define C8_RES P_E3
#define C8_FEET P_E4
#define C8_IPB P_E5
#define C8_CSP P_E6
#define C8_CDP P_E7
#define C8_RM P_FTYPE
#define C8_RS P_ED_FLT
#define C8_RD P_ED_PIT
#define C8_RA P_ED_SHP
#define C8_RE P_LD_SHP
#define C8_CHO P_CHOR
#define C8_ST P_IC
#define C8_TS P_IMIX
#define C8_TV P_LPHASE
#define C8_TF P_LFADE
#define C8_KBL P_GLMODE
#define C8_KBH P_ESYNC
#define C8_KLL P_LTRIG
#define C8_KLH P_ALLOC
#define C8_MEM(t) ENG_MEM((t) >= &trk[0] && (t) < &trk[NPART] ? (t) - trk : 0)
#define C8_TOUCH(t) ((t)->at)
/* the velocity played (UNISON's voices hold 36 % of it) */
#define C8_VEL(t, v) ((t)->p[P_VOICE] == V_UNISON ? clamp((v)->vel * 100 / 36, 1, 127) : (int32_t)(v)->vel)
static uint32_t uni_turns(uint32_t r, int32_t p16, int32_t d16);   /* (engines.c) */
#include JE_SRC(je_c80b.c)
ENG_MEM_FITS("DUAL", sizeof(c8_part_t));

/* the values above as a knob, a load and a store see them (params.c track_desc): their places' own ranges are others */
static const param_desc_t C8_PD = {"CH", F_PCT, 0, 127, 0, 0, 0}, C8_PDW = {"WAV", F_INT, 0, 7, 1, 0, 0}, C8_PDK = {"KBD", F_INT, 0, 127, 64, 0, 0};
static const param_desc_t C8_PDC = {"CHO", F_INT, 0, 14, 0, 0, 0};
static const param_desc_t *c8_desc(uint32_t id)        /* 0: the common one */
{
    if (id == P_CHOR)
        return &C8_PDC;
    if (id == C8_V(0, C8_WAV) || id == C8_V(1, C8_WAV))
        return &C8_PDW;
    if (id == C8_KBL || id == C8_KBH || id == C8_KLL || id == C8_KLH)
        return &C8_PDK;
    return id == P_ED_FLT || id == P_ED_PIT || id == P_ED_SHP || id == P_ED_FX || id == P_LD_SHP || id == P_FTYPE ||
           (id >= P_SLCR && id <= P_SLDEPTH) || (id >= P_IA && id <= P_IMIX) || id == C8_TV || id == C8_TF ||
           (id >= P_M1SRC && id <= P_M4AMT) || (id >= P_FM1_ATK && id <= P_FM4_LEVEL && id != C8_LAW) ||
           (id >= P_LN0 && id <= P_LN7) ? &C8_PD : 0;
}

/* the TONE SELECTOR: its 22 tones by the original's boards, a resistor R to each control: the share 10K / (10K + R) of it
 * (its loading not counted), a wire full, nothing 0; the times and the resonances the other way round (more voltage is
 * faster, and Q 0.5). By ear against recordings, not the boards (JJ): the soft breath of STRING 3 and 4, BRASS 1 and 2
 * and FLUTE (NOI), FLUTE's attack, FUNKY 2 (its filter open at once and shut sooner, a pulse and a noise with the saw: less
 * hollow, dirtier), FUNKY 1 (more sine, its high-pass a little lower), FUNKY 4's low peak (RH), BASS's high-pass, ELECTRIC
 * PIANO's level and sine (its low octave) */
#define C8_NT 11u
static const char *const C8_TN[2][C8_NT] = {{"STRING 1", "STRING 3", "BRASS 1", "FLUTE", "E.PIANO", "CLAVI 1", "HARPSI 1", "ORGAN 1", "GUITAR 1", "FUNKY 1", "FUNKY 3"},
                                          {"STRING 2", "STRING 4", "BRASS 2", "BRASS 3", "BASS", "CLAVI 2", "HARPSI 2", "ORGAN 2", "GUITAR 2", "FUNKY 2", "FUNKY 4"}};
static const uint8_t C8_TONE[2][C8_NT][22] = {
    {   /* PSPD PWM PW WAV NOI | HPF RH LPF RL | IL AL A D R | SIN | A D S R LEV | IB AB */
        {0, 0, 0, 5, 0, 76, 46, 115, 0, 49, 93, 95, 69, 14, 6, 109, 113, 113, 15, 127, 58, 0},             /* STRING 1 */
        {0, 0, 0, 5, 3, 0, 0, 127, 0, 0, 84, 112, 101, 67, 0, 119, 127, 73, 61, 127, 45, 0},                /* STRING 3 */
        {0, 0, 0, 5, 4, 0, 0, 84, 51, 24, 55, 109, 106, 0, 6, 57, 101, 78, 0, 127, 45, 64},                 /* BRASS 1 */
        {0, 0, 0, 5, 1, 21, 76, 73, 95, 66, 9, 82, 106, 34, 0, 101, 127, 66, 36, 127, 18, 18},              /* FLUTE */
        {0, 8, 42, 2, 0, 22, 41, 30, 69, 0, 70, 0, 82, 0, 127, 32, 99, 7, 46, 118, 51, 0},                  /* ELECTRIC PIANO */
        {0, 0, 89, 3, 0, 78, 49, 89, 63, 0, 64, 0, 97, 32, 0, 0, 85, 16, 0, 58, 14, 0},                    /* CLAVICHORD 1 */
        {0, 0, 73, 2, 0, 93, 0, 108, 17, 0, 0, 0, 0, 0, 0, 0, 99, 0, 34, 127, 0, 0},                       /* HARPSICHORD 1 */
        {0, 0, 0, 5, 0, 0, 0, 64, 127, 0, 0, 0, 0, 0, 0, 0, 127, 100, 0, 127, 0, 0},                       /* ORGAN 1 */
        {0, 0, 55, 6, 0, 60, 51, 89, 93, 6, 42, 0, 63, 0, 0, 32, 78, 21, 46, 58, 40, 0},                   /* GUITAR 1 */
        {45, 11, 78, 7, 0, 68, 72, 32, 67, 127, 109, 6, 29, 72, 120, 0, 67, 64, 29, 127, 76, 122},          /* FUNKY 1 */
        {73, 10, 70, 6, 0, 73, 127, 0, 127, 127, 127, 127, 127, 127, 93, 0, 127, 113, 41, 127, 127, 49},   /* FUNKY 3 */
    }, {
        {0, 0, 0, 5, 0, 78, 0, 118, 0, 0, 0, 0, 0, 0, 0, 23, 105, 113, 41, 127, 40, 0},                    /* STRING 2 */
        {0, 0, 0, 5, 3, 34, 0, 109, 0, 86, 32, 57, 112, 36, 0, 72, 0, 113, 27, 108, 40, 55},                /* STRING 4 */
        {0, 0, 0, 5, 4, 0, 0, 89, 34, 66, 42, 117, 72, 0, 0, 61, 99, 113, 0, 127, 40, 64},                  /* BRASS 2 */
        {0, 0, 0, 5, 0, 34, 82, 55, 76, 40, 109, 76, 69, 36, 0, 57, 72, 60, 43, 108, 40, 64},              /* BRASS 3 */
        {0, 0, 73, 2, 0, 34, 0, 58, 127, 9, 95, 0, 57, 18, 0, 38, 97, 0, 0, 127, 40, 0},                    /* BASS */
        {0, 11, 127, 3, 0, 0, 0, 0, 0, 0, 127, 0, 87, 0, 0, 0, 67, 24, 21, 58, 49, 0},                     /* CLAVICHORD 2 */
        {0, 0, 73, 2, 0, 100, 0, 108, 0, 0, 0, 0, 0, 0, 0, 0, 78, 0, 0, 127, 0, 0},                        /* HARPSICHORD 2 */
        {0, 0, 0, 6, 0, 0, 0, 78, 127, 0, 0, 0, 0, 0, 0, 0, 46, 26, 0, 127, 0, 0},                         /* ORGAN 2 */
        {0, 0, 0, 1, 0, 40, 127, 45, 127, 0, 102, 0, 99, 36, 76, 0, 113, 4, 27, 58, 40, 0},                /* GUITAR 2 */
        {0, 0, 44, 7, 60, 73, 46, 89, 30, 91, 86, 0, 46, 0, 0, 34, 72, 30, 0, 86, 70, 0},                   /* FUNKY 2 */
        {0, 0, 0, 5, 0, 76, 20, 78, 106, 0, 127, 67, 76, 0, 127, 0, 67, 58, 0, 127, 58, 81},                /* FUNKY 4 */
    }};
/* .. value i of channel k's tone n: every one has VCF LEVEL and INITIAL LEVEL full, AFTER LEVEL full or none (WAV's 4) */
static int16_t c8_tval(uint32_t k, uint32_t n, uint32_t i)
{
    const uint8_t *T = C8_TONE[k][n % C8_NT];
    return i == C8_WAV ? T[i] & 3 : i == C8_TA ? (T[C8_WAV] & 4 ? 127 : 0) : i >= C8_VL ? 127 : T[i];
}
static void c8_tone(int16_t *p, uint32_t k, uint32_t n)      /* tone n on channel k */
{
    uint32_t i;
    for (i = 0; i < C8_NV; i++)
        p[C8_V(k, i)] = c8_tval(k, n, i);
}
static int32_t c8_tone_of(const int16_t *p, uint32_t k)      /* the tone channel k has as it is, -1: none (PANEL); its */
{                                                            /* RELEASE is SUSTAIN's: not looked at */
    uint32_t n, i;
    for (n = 0; n < C8_NT; n++) {
        for (i = 0; i < C8_NV && (i == C8_R || p[C8_V(k, i)] == c8_tval(k, n, i)); i++)
            ;
        if (i == C8_NV)
            return (int32_t)n;
    }
    return -1;
}

/* the factory sounds: two tones each, the pairs of the ones who made it known first */
static const preset_t DUAL_PRESETS[] = {
    /* name, {MIX, DETUNE II, BRILLIANCE, RESONANCE, FEET, PITCH BEND, the ensemble's SPEED, DEPTH}, -, -, mono, FX */
    {"Brass 16+8", {64, 2, 64, 64, 6, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 44)},
    {"Night Brass", {64, 2, 64, 64, 0, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 16, 60)},
    {"Night String", {64, 2, 64, 64, 6, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 16, 60)},
    {"Soft Guitar", {64, 2, 64, 64, 0, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 20, 44)},
    {"Guitar Bass", {64, 2, 64, 64, 1, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 30)},
    {"Two Guitars", {64, 2, 64, 64, 6, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 24, 50)},
    {"Air Flute", {30, 2, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 24, 60)},
    {"Strings 1+2", {64, 2, 64, 64, 7, 0, 36, 70}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 12, 54)},
    {"E.Piano", {46, 2, 64, 64, 7, 0, 72, 80}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 8, 36)},
    {"Clavi 1+2", {64, 2, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 6, 24)},
    {"Harpsi 1+2", {64, 2, 64, 64, 19, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 6, 40)},
    {"Organ 1+2", {64, 2, 64, 64, 19, 0, 72, 80}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 6, 36)},
    {"Funky 1+2", {64, 2, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 30)},
    {"Funky 3+4", {64, 2, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 30)},
    {"Brass 1+3", {64, 2, 64, 64, 7, 20, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 40)},
    {"Brass+String", {64, 2, 64, 64, 6, 0, 36, 70}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 12, 54)},
    {"Flute+String", {60, 2, 64, 64, 9, 0, 36, 70}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 16, 60)},
    {"Bass", {127, 0, 64, 64, 0, 0, 40, 64}, {0, 0, 0, 0}, 0, 1, FX(0, 0, 0, 8)},
    {"Sine Lead", {0, 0, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 1, FX(0, 0, 34, 44)},
    {"Flute+Guitar", {60, 2, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 24, 56)},
    {"Ring Bells", {64, 2, 64, 64, 19, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 20, 60)},
    {"Trem. Piano", {56, 2, 64, 64, 7, 0, 72, 80}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 10, 40)},
    {"Slow Dawn", {58, 9, 58, 64, 1, 0, 36, 70}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 20, 72)},
    {"Init", {0, 0, 64, 64, 7, 0, 40, 64}, {0, 0, 0, 0}, 0, 0, FX(0, 0, 0, 0)},
};
typedef struct { uint8_t t1, t2, rel, cho, x; } c8_y_t;   /* the tones; both RELEASEs (the original's SUSTAIN lever); 1 the ring
                                                                  * modulator, 2 channel I its sine alone */
static const c8_y_t C8_Y[NELEM(DUAL_PRESETS)] = {
    {2, 2, 60, 0, 0}, /* Brass 16+8 */
    {2, 2, 66, 0, 0}, /* Night Brass */
    {1, 1, 76, 0, 0}, /* Night String */
    {8, 8, 50, 0, 0}, /* Soft Guitar */
    {8, 4, 44, 0, 0}, /* Guitar Bass */
    {8, 8, 56, 0, 0}, /* Two Guitars */
    {3, 9, 56, 0, 0}, /* Air Flute */
    {0, 0, 70, 1, 0}, /* Strings 1+2 */
    {4, 5, 46, 2, 0}, /* E.Piano */
    {5, 5, 24, 0, 0}, /* Clavi 1+2 */
    {6, 6, 34, 0, 0}, /* Harpsi 1+2 */
    {7, 7, 20, 2, 0}, /* Organ 1+2 */
    {9, 9, 36, 0, 0}, /* Funky 1+2 */
    {10, 10, 30, 0, 0}, /* Funky 3+4 */
    {2, 3, 50, 0, 0}, /* Brass 1+3 */
    {2, 0, 66, 1, 0}, /* Brass+String */
    {3, 1, 70, 1, 0}, /* Flute+String */
    {8, 4, 24, 0, 0}, /* Bass */
    {3, 3, 34, 0, 2}, /* Sine Lead */
    {3, 8, 60, 0, 0}, /* Flute+Guitar */
    {4, 6, 76, 0, 1}, /* Ring Bells */
    {4, 8, 50, 2, 0}, /* Trem. Piano */
    {1, 2, 90, 1, 0}, /* Slow Dawn */
    {1, 1, 30, 0, 0}, /* Init */
};
#define DUAL_LV(trim) (104 + (trim))
static const uint8_t DUAL_LVL[NELEM(DUAL_PRESETS)] = {   /* (tools/yei_levels.py) */
    DUAL_LV(-35),   /* Brass 16+8 */
    DUAL_LV(-33),   /* Night Brass */
    DUAL_LV(-31),   /* Night String */
    DUAL_LV(-17),   /* Soft Guitar */
    DUAL_LV(-25),   /* Guitar Bass */
    DUAL_LV(-18),   /* Two Guitars */
    DUAL_LV(-32),   /* Air Flute */
    DUAL_LV(-30),   /* Strings 1+2 */
    DUAL_LV(-24),   /* E.Piano */
    DUAL_LV(-17),   /* Clavi 1+2 */
    DUAL_LV(-10),   /* Harpsi 1+2 */
    DUAL_LV(-35),   /* Organ 1+2 */
    DUAL_LV(-35),   /* Funky 1+2 */
    DUAL_LV(-35),   /* Funky 3+4 */
    DUAL_LV(-33),   /* Brass 1+3 */
    DUAL_LV(-30),   /* Brass+String */
    DUAL_LV(-38),   /* Flute+String */
    DUAL_LV(-17),   /* Bass */
    DUAL_LV(-25),   /* Sine Lead */
    DUAL_LV(-31),   /* Flute+Guitar */
    DUAL_LV(-19),   /* Ring Bells */
    DUAL_LV(-24),   /* Trem. Piano */
    DUAL_LV(-30),   /* Slow Dawn */
    DUAL_LV(-27),   /* Init */
};
/* the player's levers of 0.9.8 where they do nothing; the touch to the VCO as it has always been here, a quarter tone */
static void c8_new(int16_t *p)
{
    p[C8_ST] = p[C8_TS] = p[C8_TF] = 0, p[C8_TV] = 16;
    p[C8_KBL] = p[C8_KBH] = p[C8_KLL] = p[C8_KLH] = 64;
    p[P_ITYPE] = 0;
    p[C8_LAW] = 4;
}
static void dual_preset_x(int16_t *p, uint32_t pi)     /* engines.c yei_preset_x */
{
    const c8_y_t *y = &C8_Y[pi % NELEM(C8_Y)];
    uint32_t i;
    c8_new(p);
    c8_tone(p, 0, y->t1), c8_tone(p, 1, y->t2);
    p[C8_V(0, C8_R)] = p[C8_V(1, C8_R)] = y->rel;
    p[C8_CHO] = y->cho;
    if (y->x == 2u) {
        for (i = 0; i < C8_NV; i++)
            p[C8_V(0, i)] = i == C8_SIN || i == C8_S || i == C8_LEV || i >= C8_VL ? 127 : i == C8_LPF ? 90 : i == C8_A ? 4 : i == C8_R ? 44 : 0;
        p[P_LD_PIT] = 8;                               /* (a little vibrato) */
    }
    p[C8_RM] = y->x == 1u ? 90 : 0, p[C8_RS] = 104, p[C8_RD] = 20, p[C8_RA] = 0, p[C8_RE] = 90;
    p[P_LEVEL] = DUAL_LVL[pi % NELEM(DUAL_LVL)];
    p[P_LRATE] = 76;                                   /* (the SUB OSCILLATOR, its depths at 0) */
}
/* a sound of before 0.9.5 (je_c80.c: one pair of filters, one of envelopes for the two layers) on both channels */
static void c8_up(int16_t *p)
{
    static const uint8_t W[7] = {1, 2, 3, 0, 1, 2, 3}, S[7] = {0, 0, 0, 1, 1, 1, 1};
    int16_t o[P_COUNT];
    uint32_t k, i;
    if (p[C8_LAW] == 3) {                              /* 0.9.5 to 0.9.7: the same values, fewer */
        for (k = 0; k < 2u; k++) {
            p[C8_V(k, C8_VL)] = p[C8_V(k, C8_TI)] = 127, p[C8_V(k, C8_TA)] = p[C8_V(k, C8_WAV)] & 4 ? 127 : 0;
            p[C8_V(k, C8_WAV)] &= 3;
        }
        p[C8_CHO] = (int16_t)clamp(p[C8_CHO], 0, 2);
        c8_new(p);
        return;
    }
    memcpy(o, p, sizeof o);
    for (k = 0; k < 2u; k++) {
        uint32_t w = (uint32_t)o[k ? P_E1 : P_E0] % 7u;
        int32_t rl = o[P_E5] * 127 / 127;
        const int16_t x[25] = {60, (int16_t)clamp(o[P_LD_SHP] / 2, 0, 127), (int16_t)clamp(o[P_ED_FX] ? (o[P_ED_FX] > 64 ? o[P_ED_FX] - 64 : 64 - o[P_ED_FX]) / 2 : 0, 0, 127),
                               W[w], 0, o[P_E6], (int16_t)clamp(o[P_E5] + o[P_FM1_SUS] - 64, 0, 127), o[P_E4], (int16_t)rl,
                               (int16_t)clamp(-o[P_E7] * 2, 0, 127), (int16_t)clamp(o[P_ED_FLT] * 2, 0, 127), o[P_FM1_ATK], o[P_FM1_DEC], o[P_FM1_REL],
                               (int16_t)(S[w] ? o[P_FM1_LEVEL] : 0), o[P_ATK], o[P_DEC], o[P_SUS], o[P_REL], 127, o[P_FM2_DEC], 40, 127, 127, 127};
        for (i = 0; i < C8_NV; i++)
            p[C8_V(k, i)] = x[i];
    }
    p[C8_MIX] = o[P_E3], p[C8_DET] = o[P_E2], p[C8_BRI] = p[C8_RES] = 64, p[C8_FEET] = 7, p[C8_IPB] = 0, p[C8_CSP] = 40, p[C8_CDP] = 64;
    p[C8_RM] = o[P_FM2_REL], p[C8_RS] = o[P_FM3_ATK], p[C8_RD] = o[P_FM3_DEC], p[C8_RA] = o[P_FM3_REL], p[C8_RE] = o[P_FM4_ATK];
    p[C8_CHO] = o[P_CHOR] > 0;
    c8_new(p);
}

static const engine_t ENG_DUAL = {
    .name = "DUAL",
    .page_title = {"BOTH", "BOTH"},
    .edit = {
        {"MIX", F_PCT, 0, 127, 64, 0, 0},
        {"DET", F_INT, -50, 50, 2, 0, "ct"},
        {"BRI", F_PCT, 0, 127, 64, 0, 0},
        {"RES", F_PCT, 0, 127, 64, 0, 0},
        {"FEET", F_INT, 0, 35, 7, 0, 0},
        {"BEND", F_PCT, 0, 127, 0, 0, 0},
        {"SPD", F_PCT, 0, 127, 40, 0, 0},
        {"DEP", F_PCT, 0, 127, 64, 0, 0},
    },
    .presets = DUAL_PRESETS,
    .npresets = NELEM(DUAL_PRESETS),
    .knob = {P_E2, P_E3, P_E0, P_E1},
    .poly = 8,                     /* eight voices */
    .mem = sizeof(c8_part_t),
    .block = c8_block,
    .note_on = c8_note_on,
    .render = c8_render,
    .ownenv = 1,
    .done = c8_done,
};
