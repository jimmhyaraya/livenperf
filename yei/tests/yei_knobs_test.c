/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.3: the knobs and pads that came in for the selectors a pad already had (QA D1, ux-pads-0.3 section 3)
 * and the new pads (UNISON, LFO WAVE, CHORUS, MONO, GLIDE ..) do something to the SOUND on their synth's engine: the
 * same chord rendered through the real mix (mix_block), the FX sends off, with the parameter at a and at b; the two
 * renders must differ (the relative RMS of the difference over 1.5 s, L and R apart: SPREAD is stereo). A render
 * done twice is the same (nothing random between them), so a difference is the parameter's.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o build/host/yei_knobs_test tests/yei_knobs_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>

static int fails;
#define NS (FS * 3 / 2)
static float bl[NS], br[NS], al[NS], ar[NS];
static int32_t o[2 * CTL];

typedef struct { int16_t id, v; } pset_t;
/* synth engine e, preset pi, the parameters set (up to 4, id -1 = none), keys k (up to 3; a 4th note at 0.5 s,
 * legato: GLIDE) */
static void yrender(uint32_t e, uint32_t pi, const pset_t *ps, float *l, float *r)
{
    static const uint8_t K[3] = {57, 61, 64};
    track_t *t = &trk[0];
    uint32_t i, b, k;
    for (k = 0; k < 128u; k++)
        trk_note_off(t, k);
    for (i = 0; i < 40000u; i++)
        mix_block(o, CTL);
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    mg_q8 = -1;
    memset(organ_mem, 0, sizeof organ_mem);   /* (WHEEL's free-running wheels: the same start) */
    memset(B3_MEM(t), 0, sizeof(b3_part_t));            /* (.. and J-B3's cabinet: its rotors wander) */
    memset(C8_MEM(t), 0, sizeof(c8_part_t));            /* (.. J-C80's ensemble) */
    rng_state = 0x1234567u;
    vage = 0;                                           /* (J-MINI's free-running phases go by it) */
    memset(t->v, 0, sizeof t->v);
    if (e == ENGI_DUAL)
        t->lfo_ph = 0;                                   /* (J-C80's SUB OSCILLATOR runs free) */
    t->rr = 0;                                          /* (the same voices each time) */
    memset(gl_p, 0, sizeof gl_p);                       /* (GLIDE: no note before, as after a load) */
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = t->p[P_CHOR] = 0;
    t->p[P_PAN] = 0;
    for (k = 0; k < 4u && ps[k].id >= 0; k++)
        t->p[ps[k].id] = ps[k].v;
    for (k = 0; k < 3u; k++)
        trk_note_on(t, K[k] - (e == ENGI_WHEEL ? 24u : 0u), 100);   /* (J-FISA: the grey keys too) */
    for (b = 0; b < NS / CTL; b++) {
        if (b == NS / CTL / 3u) {                       /* (a new note, legato over the first: the glide) */
            trk_note_on(t, 69, 100);
            trk_note_off(t, 57);
        }
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            l[b * CTL + i] = (float)o[2 * i];
            r[b * CTL + i] = (float)o[2 * i + 1];
        }
    }
}
static double ydiff(void)
{
    double d = 0, e = 1e-9;
    uint32_t i;
    for (i = 0; i < NS; i++) {
        d += (double)(al[i] - bl[i]) * (al[i] - bl[i]) + (double)(ar[i] - br[i]) * (ar[i] - br[i]);
        e += (double)al[i] * al[i] + (double)ar[i] * ar[i];
    }
    return e < 1.0 ? -1 : sqrt(d / e);
}
/* (where the voices start at random phases, run to run: UNISON's) the stereo side's share of x, and the variation
 * of its 20 ms loudness after 0.3 s (detuned voices beat) */
static double yside(const float *l, const float *r)
{
    double s = 0, m = 1e-9;
    uint32_t i;
    for (i = 0; i < NS; i++) {
        s += (double)(l[i] - r[i]) * (l[i] - r[i]);
        m += (double)(l[i] + r[i]) * (l[i] + r[i]);
    }
    return sqrt(s / m);
}
static double ybeat(const float *l, const float *r)
{
    double e[80], m = 0, v = 0;
    uint32_t w = FS / 50u, n = 0, i, k;
    for (k = FS * 3u / 10u; k + w <= NS && n < 80u; k += w, n++) {
        e[n] = 0;
        for (i = k; i < k + w; i++)
            e[n] += (double)(l[i] + r[i]) * (l[i] + r[i]);
        e[n] = sqrt(e[n] / w);
        m += e[n];
    }
    m /= n;
    for (i = 0; i < n; i++)
        v += (e[i] - m) * (e[i] - m);
    return sqrt(v / n) / (m + 1e-9);
}
static uint32_t preset_of(uint32_t e, const char *name)
{
    uint32_t i;
    for (i = 0; *name && i < ENGINES[e]->npresets; i++)
        if (!strcmp(ENGINES[e]->presets[i].name, name))
            return i;
    return 0;
}

#define END {-1, 0}
static const struct {
    const char *what;
    uint32_t e;
    const char *preset;
    pset_t base[4];                                     /* the context it needs (a depth for an LFO's delay ..) */
    int16_t id, a, b;
    uint8_t how;                                        /* 0 the renders differ, 1 the stereo side grows, 2 it beats */
} CASE[] = {
    /* the knobs (D1) */
    {"J-MINI  FLT K5  F-ATTACK", ENGI_LADDER, "INIT", {{P_ED_FLT, 30}, {P_E5, 40}, END}, MINI_FATK, 0, 100},
    {"J-MINI  FLT K6  F-DECAY", ENGI_LADDER, "INIT", {{P_ED_FLT, 30}, {P_E5, 40}, END}, MINI_FDEC, 60, 100},
    {"J-MINI  FLT K7  F-SUSTAIN", ENGI_LADDER, "INIT", {{P_ED_FLT, 30}, {P_E5, 40}, END}, MINI_FSUS, 0, 100},
    {"J-PRO   OSC K5  UNISON DETUNE", ENGI_POLYMOD, "Init", {{P_VOICE, V_UNISON}, END}, P_DETUNE, 0, 100, 2},
    {"J-PRO   MOD K5  F-ATTACK", ENGI_POLYMOD, "Init", {{P_ED_FLT, 30}, END}, PM_FATK, 0, 90},
    {"J-PRO   MOD K6  F-DECAY", ENGI_POLYMOD, "Init", {{P_ED_FLT, 30}, END}, PM_FDEC, 60, 110},
    {"J-PRO   MOD K7  F-SUSTAIN", ENGI_POLYMOD, "Init", {{P_ED_FLT, 30}, END}, PM_FSUS, 0, 120},
    {"J-PRO   MOD K8  F-RELEASE", ENGI_POLYMOD, "Init", {{P_ED_FLT, 30}, {P_REL, 100}, END}, PM_FREL, 0, 110},
    {"J-PRO   pad 5   KEY TRACK", ENGI_POLYMOD, "Init", {{P_E6, 50}, END}, PM_TRK, 1, 2},
    {"J-FISA  ORG K1  BASS VOLUME", ENGI_WHEEL, "", {{FS_BAS, 1}, END}, FS_BVOL, 20, 100},
    {"J-C80   VCF K6  SINE LEVEL", ENGI_DUAL, "", {END}, P_FM2_DEC, 20, 100},
    {"J-C80   VCF K3  F-ATTACK", ENGI_DUAL, "", {END}, P_FM1_DEC, 20, 100},
    {"J-C80   VCF K4  F-DECAY", ENGI_DUAL, "", {END}, P_FM1_SUS, 20, 100},
    {"J-C80   MOD K5  RING MOD", ENGI_DUAL, "", {{C8_RS, 100}, END}, C8_RM, 0, 100},
    /* the pads */
    {"J-106   pad 15  UNISON", ENGI_JUNO, "", {END}, P_VOICE, V_POLY, V_UNISON},
    {"J-106   pad 14  GLIDE", ENGI_JUNO, "", {{P_VOICE, V_MONO}, END}, P_GLIDE, 0, 60},
    {"J-MINI  pad 15  LFO WAVE", ENGI_LADDER, "INIT", {{P_LD_PIT, 40}, END}, P_LWAVE, 0, 3},
    {"J-MINI  OSC K6  OSC 3 LEVEL", ENGI_LADDER, "INIT", {{P_E4, 100}, END}, P_E4, 100, 0},
    {"J-MINI  pad 10  OSC 3 INT", ENGI_LADDER, "INIT", {{P_E4, 100}, END}, MINI_S3, 14 + 2, 28 + 2},
    {"J-MINI  pad 11  OSC3 WAVE", ENGI_LADDER, "INIT", {{P_E4, 100}, END}, MINI_S3, 14 + 2, 14 + 0},
    {"J-MINI  pad 14  TRACK", ENGI_LADDER, "INIT", {END}, MINI_TRK, 1, 4},
    {"J-PRO   pad 15  LFO WAVE", ENGI_POLYMOD, "Init", {{P_LD_PIT, 40}, END}, P_LWAVE, 0, 3},
    {"J-PRO   pad 14  GLIDE", ENGI_POLYMOD, "Init", {{P_VOICE, V_MONO}, END}, P_GLIDE, 0, 60},
    {"J-C80   MAIN K1 MIX", ENGI_DUAL, "", {END}, C8_MIX, 0, 127},
    {"J-C80   MAIN K4 PITCH BEND", ENGI_DUAL, "", {END}, C8_IPB, 0, 100},
    {"J-C80   MOD K6  DETUNE II", ENGI_DUAL, "", {END}, C8_DET, 0, 30},
    {"J-C80   FEET", ENGI_DUAL, "", {END}, C8_FEET, 7, 9},
    {"J-C80   CHORUS", ENGI_DUAL, "", {END}, C8_CHO, 0, 1, 1},
    {"J-C80   TREMOLO", ENGI_DUAL, "", {END}, C8_CHO, 0, 2, 1},
    {"J-C80   pad 12  VOICE UNISON", ENGI_DUAL, "", {END}, P_VOICE, V_POLY, V_UNISON},
    {"J-C80   pad 12  VOICE MONO", ENGI_DUAL, "", {END}, P_VOICE, V_POLY, V_LEGATO},
    {"J-C80   MAIN K6 SUB > VCO", ENGI_DUAL, "", {{P_LRATE, 60}, END}, P_LD_PIT, 0, 3},
    {"J-PRO   pad 1   POLY MOD", ENGI_POLYMOD, "Init", {END}, P_E4, 0, 40},
    {"J-CZ1   DCO K8  GLIDE", ENGI_PHASE, "", {{P_VOICE, V_MONO}, END}, P_GLIDE, 0, 60},
    {"J-DX7   LFO K1  TREMOLO", ENGI_FM6, "", {END}, P_LD_AMP, 0, 64},
    {"J-DX7   LFO K2  UNISON DETUNE", ENGI_FM6, "", {{P_VOICE, V_UNISON}, END}, P_DETUNE, 0, 100, 2},
    {"J-DX7   LFO K8  SPREAD", ENGI_FM6, "", {END}, P_SPRD, 0, 100, 1},
    {"J-DX7   pad 11  LFO TRIG", ENGI_FM6, "", {{P_LD_SHP, 40}, {P_LRATE, 40}, END}, P_LTRIG, 0, 1},
    {"J-FISA  ORG K2  VIB SPEED", ENGI_WHEEL, "", {{FS_VIB, 4}, END}, FS_VSPD, 0, 100},
    {"J-FISA  ORG K3  PERC LEVEL", ENGI_WHEEL, "", {{FS_PER, 2}, END}, FS_PLEV, 0, 100},
    {"J-B3    VIB K1  LFO WAVE", ENGI_TONE, "", {{P_LD_PIT, 40}, END}, P_LWAVE, 0, 3},
    {"J-B3    VIB K4  VIB DELAY", ENGI_TONE, "", {{P_LD_PIT, 40}, END}, P_LFADE, 0, 100},
    {"J-B3    VIB K5  GLIDE", ENGI_TONE, "", {{P_VOICE, V_MONO}, END}, P_GLIDE, 0, 60},
    {"J-C80   pad 11  SUB OSC WAVE", ENGI_DUAL, "", {{P_LD_PIT, 40}, END}, P_LWAVE, 0, 3},
    {"J-C80   MOD K7  PORTAMENTO", ENGI_DUAL, "", {{P_VOICE, V_MONO}, END}, P_GLIDE, 0, 60},
};

int main(void)
{
    uint32_t c, k;
    host_tracks_init();
    for (c = 0; c < NELEM(CASE); c++) {
        pset_t ps[5];
        uint32_t pi = preset_of(CASE[c].e, CASE[c].preset);
        double d, z, zm = CASE[c].e == ENGI_WHEEL || CASE[c].e == ENGI_TONE ? 0.05 : 0.002;   /* (the organs: the wheels turn on) */
        for (k = 0; k < 4u && CASE[c].base[k].id >= 0; k++)
            ps[k] = CASE[c].base[k];
        ps[k].id = CASE[c].id;
        ps[k].v = CASE[c].a;
        ps[k + 1u].id = -1;
        yrender(CASE[c].e, pi, ps, bl, br);
        yrender(CASE[c].e, pi, ps, al, ar);
        z = ydiff();                                    /* (the same twice: nothing random) */
        ps[k].v = CASE[c].b;
        yrender(CASE[c].e, pi, ps, al, ar);
        d = ydiff();
        if (CASE[c].how) {                              /* (b's measure over a's, b: al ar, a: bl br) */
            double ma = CASE[c].how == 1 ? yside(bl, br) : ybeat(bl, br);
            double mb = CASE[c].how == 1 ? yside(al, ar) : ybeat(al, ar);
            d = mb - ma;
            z = 0;
            printf("yei knobs: %-32s %s %.4f -> %.4f\n", CASE[c].what, CASE[c].how == 1 ? "stereo side" : "beating", ma, mb);
        }
        printf("yei knobs: %-32s %d -> %d: the sound differs %.4f (same twice: %.4f) %s\n", CASE[c].what, CASE[c].a,
               CASE[c].b, d, z, d > 0.02 && z < zm ? "ok" : "FAIL");
        fails += !(d > 0.02 && z < zm);
    }
    printf("yei knobs: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
