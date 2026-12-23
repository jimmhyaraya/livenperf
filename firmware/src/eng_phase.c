/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* PHASE, on screen J-CZ1 (LIVEnPERF 2.6): phase distortion, the engine shared with the J Edition
 * (shared/engines/je_cz1.c). Here: where its values are, its pages, its factory sounds, and what a USER sound of the
 * engine before it (a port of CrispyZebra's oscillator, Leo Kuroshita, up to 2.5.1) becomes. The EDIT pages are
 * that engine's */
static const char *const N_PD_WAVE[] = {"SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static const char *const N_PD_WAVE2[] = {"OFF", "SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
static int32_t pd_x[NPART][2][CTL];   /* a scratch pair a part (eng_bbd.c; the parts render on both cores at once) */

#define CZ_W1 P_E0                    /* EDIT 1 */
#define CZ_W2 P_E1
#define CZ_DCW P_E2
#define CZ_ENV P_E3
#define CZ_DTN P_E4                   /* EDIT 2 */
#define CZ_LINE P_E5
#define CZ_SUB P_E6
#define CZ_FOLD P_E7
#define CZ_L2W P_X0                   /* EDIT 3, LINE 2 */
#define CZ_L2P P_X1
#define CZ_L2L P_X2
#define CZ_KFW P_X3
#define CZ_DA P_X8                    /* ENV DCW */
#define CZ_DD P_X9
#define CZ_DS P_X10
#define CZ_DR P_X11
#define CZ_DLINK P_X12                /* on no page */
#define CZ_L1D P_X13
#define CZ_L1L P_X14
#define CZ_L2D P_X15
#define CZ_L2T P_X16
#define CZ_KFA P_X17
#define CZ_PT P_X18
#define CZ_PA P_X19
static uint32_t esync_k[NTRK][3];     /* (voice.c's: the volume's steps this block, ENV SYNC's too; the blocks of PE_DIP) */
static uint8_t pe_dip[NTRK];
#define CZ_MEM(t) ((cz_part_t *)eng_arena_of(t, ENGI_PHASE))
#define CZ_ENVK(t) (esync_k[(uint32_t)((t) - trk) % NTRK])
#define CZ_SYNCED(t) ((t)->p[P_ESYNC] != 0)
#define CZ_FADING(t) (((t)->xf_on && (t)->xf) || pe_dip[(uint32_t)((t) - trk) % NTRK])
#define CZ_SOFT_REL 1
#define CZ_POLY 0                     /* as many as the part has (8), as the engine before */
#include "../../shared/engines/je_cz1.c"

static const preset_t PHASE_PRESETS[] = {
    /* name, {WAVE, WAVE2, DCW, ENV, DTN, LINE, SUB, FOLD}, {A D S R}, fenv, mono; the rest: PHASE_X, in this order */
    /* the J Edition's (its 0.6.5), dry but the chorus. 0 .. 9: a song may name them by number, so the sound of the same job
     * as 2.5's there; 10 INIT, as it was; the others after it */
    {"DIGI BASS", {5, 0, 14, 110, 0, 0, 0, 0}, {0, 94, 80, 30}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"PHASE EP", {0, 0, 16, 84, 2, 0, 0, 0}, {0, 106, 0, 64}, 0, 0, FX(0, 30, 0, 0)},
    {"WIRE PAD", {4, 7, 80, 36, 7, 0, 0, 0}, {56, 96, 105, 84}, 0, 0, FX(0, 30, 0, 0), XP(P_TRANS + 1, 12)},
    {"DIGI HARP", {2, 5, 60, 67, 0, 0, 0, 0}, {0, 102, 0, 88}, 0, 0, FX(0, 0, 0, 0), XP(P_TRANS + 1, 12)},
    {"DIGI BRASS", {0, 0, 49, 78, 12, 0, 0, 0}, {38, 96, 118, 72}, 0, 0, FX(0, 0, 0, 0)},
    {"HOLLOW LD", {1, 0, 100, 20, 6, 0, 0, 0}, {6, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 91, P_LFADE + 1, 98)},
    {"PHASE PAD", {0, 4, 70, 20, 9, 0, 0, 0}, {80, 100, 118, 88}, 0, 0, FX(0, 60, 0, 0), XP(P_TRANS + 1, 12, P_LD_PIT + 1, 1, P_LRATE + 1, 88, P_LFADE + 1, 100)},
    {"ICE BELL", {0, 0, 10, 50, 0, 1, 0, 0}, {0, 110, 0, 100}, 0, 0, FX(0, 0, 0, 0)},
    {"FOLD BASS", {0, 0, 0, 40, 0, 0, 40, 50}, {0, 80, 80, 46}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},   /* (not listed: ui.c) */
    {"RESO LEAD", {5, 0, 36, 70, 5, 0, 0, 0}, {14, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 92, P_LFADE + 1, 98)},
    {"INIT", {0, 0, 60, 64, 0, 0, 0, 0}, {0, 64, 127, 16}, 0, 0, FX(0, 0, 0, 0)},
    {"DIGI ORGAN", {3, 0, 64, 0, 0, 0, 0, 0}, {0, 127, 127, 24}, 0, 0, FX(0, 45, 0, 0)},
    {"RESO PAD", {5, 0, 16, 100, 7, 0, 0, 0}, {70, 110, 110, 92}, 0, 0, FX(0, 40, 0, 0)},
    {"PHASE LEAD", {4, 0, 96, 26, 8, 0, 0, 0}, {8, 90, 115, 50}, 0, 1, FX(0, 0, 0, 0), XP(P_LD_PIT + 1, 1, P_LRATE + 1, 92, P_LFADE + 1, 96)},
    {"RESO SWEEP", {7, 0, 10, 117, 4, 0, 0, 0}, {0, 112, 70, 84}, 0, 0, FX(0, 0, 0, 0)},
    {"DIGI SUB", {0, 0, 30, 90, 0, 0, 0, 0}, {0, 96, 100, 36}, 0, 1, FX(0, 0, 0, 0), XP(P_TRANS + 1, -12)},
    {"WIRE KEYS", {2, 0, 70, 57, 0, 0, 0, 0}, {0, 88, 0, 30}, 0, 0, FX(0, 0, 0, 0)},
    {"BRITE KEYS", {1, 0, 40, 80, 5, 0, 0, 0}, {0, 100, 50, 60}, 0, 0, FX(0, 30, 0, 0)},
};
#define PX(w, p, l, k, own, a, d, s, r, l1d, l2d, l2t, kfa, pt, pa) \
    {w, p, l, k, 0, 0, 0, 0, a, d, s, r, (own) ? 0 : 127, l1d, 127, l2d, l2t, kfa, pt, pa}
enum { PHASE_NX = 20 };                 /* how many P_X it has */
static const int8_t PHASE_X[NELEM(PHASE_PRESETS)][PHASE_NX] = {
    /* LINE 2 WAVE PITCH LEVEL KEY; the DCW envelope: its own (1), A D S R; DCW's share of line 1, of line 2; line 2's
     * fade; the DCA's key follow; the pitch envelope: time, height */
    PX(1, 0, 110, 0, 1, 0, 72, 10, 40, 127, 70, 127, 0, 0, 0),        /* DIGI BASS */
    PX(4, 12, 70, 4, 1, 0, 86, 0, 60, 127, 20, 74, 5, 0, 0),          /* PHASE EP */
    PX(0, 0, 127, 3, 1, 66, 100, 60, 84, 127, 127, 127, 0, 0, 0),     /* WIRE PAD */
    PX(0, 12, 60, 4, 1, 0, 80, 0, 70, 127, 127, 90, 5, 0, 0),         /* DIGI HARP */
    PX(0, 0, 127, 1, 1, 60, 100, 28, 80, 127, 127, 127, 0, 0, 0),     /* DIGI BRASS */
    PX(0, 0, 127, 3, 1, 10, 88, 70, 60, 127, 127, 127, 0, 0, 0),      /* HOLLOW LD */
    PX(0, 0, 127, 3, 1, 92, 100, 80, 90, 127, 127, 127, 0, 0, 0),     /* PHASE PAD */
    PX(1, 22, 127, 3, 1, 0, 96, 0, 90, 127, 40, 127, 4, 0, 0),        /* ICE BELL */
    PX(0, 0, 127, 0, 0, 0, 0, 127, 0, 127, 127, 127, 0, 0, 0),        /* FOLD BASS */
    PX(1, 0, 70, 3, 1, 24, 88, 40, 60, 127, 80, 127, 0, 0, 0),        /* RESO LEAD */
    PX(0, 0, 127, 0, 0, 0, 0, 127, 0, 127, 127, 127, 0, 0, 0),        /* INIT */
    PX(4, 7, 60, 0, 0, 0, 0, 127, 0, 127, 20, 127, 0, 0, 0),          /* DIGI ORGAN */
    PX(1, 0, 100, 2, 1, 104, 110, 35, 96, 127, 90, 127, 0, 0, 0),     /* RESO PAD */
    PX(0, 0, 127, 3, 1, 16, 90, 60, 60, 127, 127, 127, 0, 0, 0),      /* PHASE LEAD */
    PX(0, 0, 127, 2, 1, 0, 108, 0, 84, 127, 127, 127, 0, 0, 0),       /* RESO SWEEP */
    PX(0, 12, 100, 0, 1, 0, 72, 30, 40, 20, 127, 127, 0, 0, 0),       /* DIGI SUB */
    PX(5, 0, 100, 3, 1, 0, 70, 30, 30, 127, 127, 127, 4, 0, 0),       /* WIRE KEYS */
    PX(0, 0, 127, 4, 1, 0, 78, 30, 60, 127, 127, 127, 4, 0, 0),       /* BRITE KEYS */
};
#undef PX

#define DP(l, f, a, b, d) {l, f, a, b, d, 0, 0}
static const param_desc_t PHASE_XEDIT[PHASE_NX] = {
    {"WAVE", F_ENUM, 0, 8, 0, N_CZ_L2W, 0}, DP("PITCH", F_SEMI, 0, 48, 0), DP("LEVEL", F_PCT, 0, 127, 127), DP("TRK", F_INT, 0, 9, 0),
    {0}, {0}, {0}, {0},
    DP("ATK", F_TIME, 0, 127, 0), DP("DEC", F_TIME, 0, 127, 0), DP("SUS", F_PCT, 0, 127, 127), DP("REL", F_TIME, 0, 127, 0),
    DP("ENV=VOL", F_PCT, 0, 127, 127), DP("L1 DCW", F_PCT, 0, 127, 127), DP("L1 LVL", F_PCT, 0, 127, 127),
    DP("L2 DCW", F_PCT, 0, 127, 127), DP("L2 FADE", F_TIME, 0, 127, 127), DP("VOL KEY", F_INT, 0, 9, 0),
    DP("PIT TIM", F_TIME, 0, 127, 0), DP("PIT ENV", F_INT, 0, 127, 0),
};
#undef DP
/* P_X12 .. 19's places in a USER record: P_X4 .. 7's (this engine has none), the level and the pan (a sound never brings
 * them, param_kept), ANALOG's TYPE, LFO > SHP (one with LFO > FLT here); 20 .. 23 (none) ENV > SHP's, the same */
static const uint8_t PHASE_XAT[12] = {P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_LEVEL, P_PAN, P_FTYPE, P_LD_SHP,
                                      P_ED_SHP, P_ED_SHP, P_ED_SHP, P_ED_SHP};
/* the ENV's and the LFO's two ways to DCW (FLT, SHP) are one */
static const param_desc_t *phase_cdesc(const track_t *t, uint32_t id)
{
    static const param_desc_t DCW = {"DCW", F_BIPCT, -64, 63, 0, 0, 0}, NO = {"--", F_INT, 0, 0, 0, 0, 0};
    (void)t;
    return id == P_ED_FLT || id == P_LD_FLT ? &DCW : id == P_ED_SHP || id == P_LD_SHP ? &NO : 0;
}
/* the ENV DCW page: the volume's values while it follows it (shown); a turn of one makes it its own, from there */
static uint32_t phase_xshow(const track_t *t, uint32_t id)
{
    return id >= CZ_DA && id <= CZ_DR && t->p[CZ_DLINK] >= 64 ? P_ATK + (id - CZ_DA) : id;
}
static const char *phase_touch(track_t *t, uint32_t id)
{
    uint32_t i;
    if (phase_xshow(t, id) == id)
        return 0;
    for (i = 0; i < 4u; i++)
        t->p[CZ_DA + i] = t->p[P_ATK + i];
    t->p[CZ_DLINK] = 0;                                  /* (last: the audio never sees half of it) */
    return "DCW ENV: OWN";
}

/* a USER sound of the engine before (up to 2.5.1): the same waves, bent by as much. That engine's DCW went to 85 % of
 * the bend (SQR PLS 81 %; the resonance to 5 times the note, here 17); DSIN's went the other way, from a sine through
 * two equal ones; both ways to DCW now one; a volume's attack was a line in level, here in dB (it swells late: shorter);
 * a resonant wave was 4 dB under the others */
UI_SMALL static void phase_from25(int16_t *p)
{
    static const uint8_t K[8] = {109, 104, 106, 0, 109, 32, 32, 32};   /* / 128 */
    int32_t w1 = clamp(p[CZ_W1], 0, 7), w2 = clamp(p[CZ_W2], 0, 8), k = K[w1], d = p[CZ_DCW], e = p[CZ_ENV], i;
    if (w2)
        k = !k ? K[w2 - 1] : !K[w2 - 1] ? k : (k + K[w2 - 1]) / 2;
    if (k) {
        d = (d * k + 64) >> 7;
        e = (e * k + 64) >> 7;
    } else {                                             /* DSIN: |1 - 1.28 of it| as held and as struck */
        int32_t hi = clamp(d + e, 0, 127), lo = clamp(d + e * p[P_SUS] / 127, 0, 127);
        hi = 127 - hi * 164 / 128, lo = 127 - lo * 164 / 128;
        hi = hi < 0 ? -hi : hi, lo = lo < 0 ? -lo : lo;
        d = lo, e = hi > lo ? hi - lo : 0;
        k = 109;
    }
    p[CZ_DCW] = (int16_t)clamp(d, 0, 127), p[CZ_ENV] = (int16_t)clamp(e, 0, 127);
    for (i = 0; i < 2; i++) {
        uint32_t f = i ? P_LD_FLT : P_ED_FLT, s = i ? P_LD_SHP : P_ED_SHP;
        p[f] = (int16_t)clamp((p[f] + p[s]) * k / 128, -64, 63), p[s] = 0;
    }
    if (!p[P_ESYNC])
        p[P_ATK] = (int16_t)(p[P_ATK] > 24 ? p[P_ATK] - 12 : p[P_ATK] / 2);
    if (w1 >= 5 || w2 >= 6)
        p[P_ED_FX] = (int16_t)clamp(p[P_ED_FX] - 8, -64, 63);
}

/* (after Clipper 1.2) UNISON (voice.c unison_spread): line 1, line 2 (its interval and DTN above) and SUB (an octave
 * down) moved by r (Q32) of a turn of the note; a line's cycle is half the phase */
static void phase_spread(track_t *t, voice_t *v, uint32_t r)
{
    v->ph[0] += r >> 1;
    v->ph[1] += uni_turns(r, v->pitch16, t->p[CZ_L2P] * 16 + t->p[CZ_DTN] * 16 / 100) >> 1;
    v->ph[2] += r >> 1;
}

static const engine_t ENG_PHASE = {
    "J-CZ1", {"PHS", "LINE"},
    {
        {"WAVE", F_ENUM, 0, 7, 0, N_PD_WAVE, 0},
        {"WAVE2", F_ENUM, 0, 8, 0, N_PD_WAVE2, 0},
        {"DCW", F_PCT, 0, 127, 60, 0, 0},
        {"ENV", F_PCT, 0, 127, 64, 0, 0},
        {"DTN", F_INT, 0, 127, 0, 0, "ct"},
        {"LINE", F_ENUM, 0, 2, 0, N_CZ_LINE, 0},
        {"SUB", F_PCT, 0, 127, 0, 0, 0},
        {"FOLD", F_PCT, 0, 127, 0, 0, 0},
    },
    PHASE_PRESETS, NELEM(PHASE_PRESETS), 0, cz_note_on, cz_render,
    0x05DF, {P_E2, P_E3, P_E4, P_REL},
    .poly = CZ_POLY, .amp = cz_amp, .spread = phase_spread,
    .xedit = PHASE_XEDIT, .xn = PHASE_NX, .xpre = PHASE_X[0], .from25 = phase_from25, .xtitle = {"LINE 2", 0, "ENV DCW"}, .cdesc = phase_cdesc,
    .xat = PHASE_XAT, .xshow = phase_xshow, .touch = phase_touch,
};
