/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-MINI, the engine shared with the J Edition (shared/engines/je_mini.c), in LIVEnPERF's host:
 *   a. the same values, the same samples as the J Edition's own source: 72 voices of values all over their ranges, played
 *      block by block (the note, a retrigger, CUT and EMPH moved, let go), a hash each. The table is that source's:
 *        in yei/:  gcc -O2 -w -DSHARED_REF -Ibuild/gen -Ifirmware/src -Itests -o ref <here>/tests/shared_mini_test.c -lm
 *   b. any values: bounded, no click from a retrigger nor from a value moved under a held note
 *   c. each factory sound of 2.5's LADDER, converted (engine_t.from25): in range, audible, the level it had within 3 dB
 *   d. a USER sound stored and loaded: the same values; one stored before 2.6: converted once
 *   e. by its original's service manual (from the J Edition's tests/yei_mini_test.c): sings on CUT, CONTOUR's octaves,
 *      TRK's, each factory sound in range and audible
 * Exit status: the failed checks */
#ifdef SHARED_REF
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#define SETO3(p, x) ((p)[MINI_O3] = (int16_t)((x) + 1))
#define SETTRK(p, x) ((p)[MINI_TRK] = (int16_t)((x) + 1), (p)[MINI_LAW] = 1)
#define MINI_PW P_ED_FX
#define MINI_CUT P_E5
#define MINI_EMPH P_E6
#define mini_note_on ladder_note_on
#else
#include "editor_host.c"
#define SETO3(p, x) ((p)[MINI_O3] = (int16_t)(x))
#define SETTRK(p, x) ((p)[MINI_TRK] = (int16_t)(x))
#endif
#include <math.h>
#define NCASE 72u
static uint32_t rs;
static int32_t rnd(int32_t lo, int32_t hi)               /* lo .. hi */
{
    rs = rs * 1664525u + 1013904223u;
    return lo + (int32_t)((rs >> 8) % (uint32_t)(hi - lo + 1));
}
static uint32_t voice_hash(uint32_t k)
{
    static track_t tt;
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    int32_t o[CTL], env = 0;
    uint32_t b, i, h = 2166136261u;
    rs = k * 7919u + 12345u;
    *t = tt;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = (int16_t)rnd(0, i == 0u ? 3 : i == 1u ? 23 : 127);
    SETO3(t->p, rnd(0, 15));
    SETTRK(t->p, rnd(0, 3));
    t->p[MINI_PW] = (int16_t)rnd(0, 63);
    t->p[MINI_FATK] = (int16_t)(rnd(0, 1) ? rnd(0, 90) : 0), t->p[MINI_FDEC] = (int16_t)rnd(0, 110);
    t->p[MINI_FSUS] = (int16_t)rnd(0, 127), t->p[P_ED_FLT] = (int16_t)rnd(-64, 63);
    t->p[P_GLIDE] = (int16_t)(k & 1u ? 40 : 0);
    if (k == 0u)
        for (i = 2; i < 8u; i++)
            t->p[P_E0 + i] = 127;                         /* everything at its top */
    v->age = k + 1u, v->vel = 100, v->gate = 1, v->active = 1, v->pitch16 = rnd(28, 96) * 16;
    v->pitch_cur = v->pitch16 - (int32_t)(k & 1u) * 100;
    mini_note_on(t, v);
    memset(&m, 0, sizeof m);
    for (b = 0; b < 400u; b++) {
        if (b == 120u)
            mini_note_on(t, v);
        if (b == 160u)
            t->p[MINI_CUT] = (int16_t)rnd(0, 127), t->p[MINI_EMPH] = (int16_t)rnd(0, 127);
        if (b == 300u)
            v->gate = 0;
        env += v->gate ? (32767 - env) >> 4 : -(env >> 5);
        v->env = env << 9;
        m.envq15 = env;
        m.pitch16 = v->pitch16 + (int32_t)(b & 7u);
        m.inc = pitch_inc((uint32_t)m.pitch16);
        m.fine = (int32_t)(b % 13u) - 6;
        m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        m.cutoff = ((env * t->p[P_ED_FLT]) >> 7) + (int32_t)(b % 50u) * 16;
        m.shape = (64 << 8) + (int32_t)(b % 40u) * 100;
        m.amp0 = m.amp1, m.amp1 = env, v->env_out = env;
#ifndef SHARED_REF
        m.cut0 = m.cutoff, m.shp0 = m.shape;
        for (i = 0; i < 8u; i++)
            pe_last[0][i] = t->p[P_E0 + i];               /* (as voice.c leaves them, no ramp: the J Edition has none) */
#endif
        memset(o, 0, sizeof o);
        (*ENGINES[ENGI_LADDER]).render(t, v, o, CTL, &m);
        for (i = 0; i < CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 16777619u;
    }
    return h;
}
#ifdef SHARED_REF
int main(void)
{
    uint32_t k;
    for (k = 0; k < NCASE; k++)
        printf("0x%08xu,%s", (unsigned)voice_hash(k), k % 6u == 5u ? "\n" : " ");
    return 0;
}
#else
static const uint32_t REF[NCASE] = {
    0x89fdff41u, 0xf0048d55u, 0x600b546du, 0xae7736d7u, 0x722fb1dfu, 0xec5b446bu,
    0xa1c41cf9u, 0xa3e9802bu, 0xb05245c3u, 0x84411ab5u, 0x760c8c13u, 0xefade8efu,
    0x42c27d8fu, 0xf76ae7d7u, 0xd9f2528du, 0x327eac49u, 0x4cba6ba9u, 0x4c74abd3u,
    0x56adfe37u, 0x5eb953e3u, 0xb616016du, 0x88ed3ee7u, 0x881f2e37u, 0xa81ff885u,
    0xb9f70f59u, 0x1cdd2375u, 0xd4b0b159u, 0xf2180d15u, 0x40fc0783u, 0x08997eadu,
    0xcebb4953u, 0x48114eebu, 0x53eec327u, 0x076e9b0fu, 0x3f12c4dfu, 0xb6aaadc5u,
    0xd0b48057u, 0x548b7943u, 0x9e4d5fcdu, 0x02c1e81fu, 0x90f691b7u, 0x0a9aa9edu,
    0xe3527323u, 0xc73f796bu, 0x9629720du, 0xd34f23d3u, 0x695b9fadu, 0x1ae7284bu,
    0x993d97a3u, 0x47089865u, 0x9bc3fb41u, 0xe95d5dbdu, 0x7b39c9bdu, 0xa6c48053u,
    0x86d612cfu, 0x0480f229u, 0xbe22532du, 0x5606c531u, 0x6b584a3bu, 0x668a5563u,
    0x77b8097bu, 0x9ed2c883u, 0x03422f9fu, 0xffbbb9c1u, 0x5f011cdbu, 0x80dcc60fu,
    0x333c6bc3u, 0x70d9ed7fu, 0xd41e3e49u, 0xd2bd0535u, 0x0d68d3dbu, 0x61ac1159u,
};
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("shared_mini: FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define T (&trk[0])
static double y[NVOICE * 44100u];
static uint32_t ny;
static double run(uint32_t nb)                            /* nb blocks onto y; the largest step sample to sample */
{
    static int32_t last;
    double m = 0;
    uint32_t b, i;
    if (!ny)
        last = 0;
    for (b = 0; b < nb; b++) {
        int32_t o[CTL] = {0};
        track_render(T, o, CTL);
        for (i = 0; i < CTL; i++) {
            double d = abs(o[i] - last);
            m = d > m ? d : m, last = o[i];
            if (ny < NELEM(y))
                y[ny++] = o[i];
        }
    }
    return m;
}
static double rms(uint32_t a, uint32_t n)
{
    double e = 0;
    uint32_t i;
    for (i = a; i < a + n; i++)
        e += y[i] * y[i];
    return sqrt(e / n);
}
static double peak(void)
{
    double p = 0;
    uint32_t i;
    for (i = 0; i < ny; i++)
        p = fabs(y[i]) > p ? fabs(y[i]) : p;
    return p;
}
static void fresh(uint32_t pi)
{
    trk_all_off(T);
    memset(T->v, 0, sizeof T->v);
    host_tracks_init();
    host_preset(T, ENGI_LADDER, pi);
    T->p[P_AMODE] = 0;
    ny = 0;
}
static uint32_t range_bad(const int16_t *p)
{
    uint32_t i, bad = 0;
    for (i = 0; i < P_NALL; i++)
        bad += p[i] < up_desc(ENGI_LADDER, i)->min || p[i] > up_desc(ENGI_LADDER, i)->max;
    return bad;
}
static void t_any(void)
{
    uint32_t k, i, w = 0;
    double pk = 0;
    for (k = 0; k < 400u; k++) {
        fresh(3);
        rs = k * 31337u + 7u;
        for (i = 0; i < 8u; i++)
            T->p[P_E0 + i] = (int16_t)rnd(ENG_LADDER.edit[i].min, ENG_LADDER.edit[i].max);
        for (i = 0; i < NPX; i++)
            if (MINI_X[i].label)
                T->p[P_X0 + i] = (int16_t)rnd(MINI_X[i].min, MINI_X[i].max);
        T->p[P_ED_FLT] = (int16_t)rnd(-64, 63), T->p[P_ED_SHP] = (int16_t)rnd(-64, 63), T->p[P_LD_SHP] = (int16_t)rnd(-64, 63);
        T->p[P_LD_FLT] = (int16_t)rnd(-64, 63), T->p[P_LRATE] = (int16_t)rnd(0, 127);
        T->p[P_ATK] = 0, T->p[P_SUS] = 127, T->p[P_VOICE] = (int16_t)rnd(0, 3);
        i = (uint32_t)rnd(12, 120);
        trk_note_on(T, i, 127), run(60), trk_note_on(T, i, (uint32_t)rnd(1, 127)), run(60), trk_note_off(T, i), run(60);
        if (peak() > pk)
            pk = peak(), w = k;
    }
    CHECK(pk < 8 * 40000.0, "any values: a peak of %.0f (case %u)", pk, (unsigned)w);
    printf("shared_mini: any values: the largest peak %.0f\n", pk);
}
/* a change under a held note (or the note again): its largest step against the sound's own before and after */
static double moved(uint32_t pi, int id, int32_t a, int32_t b, int turn)
{
    double own, ev = 0, x;
    int32_t k;
    fresh(pi);
    T->p[P_LD_PIT] = 0;
    if (id >= 0)
        T->p[id] = (int16_t)a;
    else
        T->p[P_VOICE] = V_MONO;
    trk_note_on(T, 48, 100), run(600);
    own = run(150);
    if (id < 0)
        trk_note_on(T, 48, 100);
    for (k = 1; turn && k < 8; k++)                       /* a fast turn: its range in 8 of the UI's frames */
        T->p[id] = (int16_t)(a + (b - a) * k / 8), x = run(22), ev = x > ev ? x : ev;
    if (id >= 0)
        T->p[id] = (int16_t)b;                            /* else all of it in one block: a CC's worst */
    x = run(4), ev = x > ev ? x : ev;                                          /* (what is steeper later is the new sound's own) */
    run(300);
    x = run(150);
    if (id < 0)                                           /* (a retrigger: the attack's own brightness too) */
        fresh(pi), T->p[P_LD_PIT] = 0, trk_note_on(T, 48, 100), run(8), own = run(100);
    return ev / fmax(fmax(own, x), 200);
}
static void t_click(void)
{
    static const struct { int id; int16_t a, b; const char *n; } M[] = {
        {MINI_CUT, 30, 100, "CUT"}, {MINI_CUT, 100, 30, "CUT down"}, {MINI_EMPH, 0, 127, "EMPH"}, {MINI_EMPH, 127, 0, "EMPH down"},
        {MINI_OSC2, 0, 127, "OSC2"}, {MINI_OSC3, 0, 127, "OSC3"}, {MINI_OSC3, 127, 0, "OSC3 down"}, {MINI_DRV, 0, 127, "DRV"},
        {MINI_DRV, 127, 0, "DRV down"}, {MINI_PW, 0, 63, "PW"}, {MINI_FSUS, 0, 127, "F SUS"}, {MINI_FDEC, 0, 127, "F DEC"},
        {MINI_TRK, 0, 3, "TRK"}, {MINI_O3, 0, 2, "WAV3 SQR"}, {MINI_O3, 4, 6, "WAV3 SAW SQR"}, {MINI_O3, 1, 14, "WAV3 +12"},
        {MINI_WAV1, 0, 2, "WAVE"}, {MINI_WAV2, 0, 6, "WAV2"}};
    uint32_t i, k;
    double w = 0, q, x;
    for (i = 0; i < NELEM(M); i++) {
        static const uint8_t P[4] = {0, 3, 8, 10};       /* MINI BASS, INIT, TRI LEAD, SWEEP PAD */
        for (k = 0, w = 0; k < 4u; k++)
            x = moved(P[k], M[i].id, M[i].a, M[i].b, 0), w = x > w ? x : w;
        for (k = 0, q = 0; k < 4u; k++)
            x = moved(P[k], M[i].id, M[i].a, M[i].b, 1), q = x > q ? x : q;
        printf("shared_mini: %-12s moved at once: a step %.2f x the sound's own; turned %.2f\n", M[i].n, w, q);
        CHECK(w < 1.6 && (q < 1.5 || M[i].id == MINI_WAV2), "%s moved: a step %.2f x the sound's own, turned %.2f", M[i].n, w, q);
    }
    for (k = 0, w = 0; k < ENG_LADDER.npresets; k++) {
        x = moved(k, -1, 0, 0, 0), w = x > w ? x : w;
        CHECK(x < 1.6, "%s retriggered: a step %.2f x the sound's own", ENG_LADDER.presets[k].name, x);
    }
    printf("shared_mini: the notes again: a step %.2f x the sound's own at the most\n", w);
}
/* 2.5's factory sounds: {E0..7} {A D S R} ENV>FLT, their TRIM, TRANS, and what the old engine gave: C3 (a bass: C1) held for
 * 0.5 s, its level with the TRIM, dB */
static const struct { const char *n; int8_t e[8]; uint8_t env[4]; int8_t f, trim, trans; float db; } OLD[] = {
    {"MINI BASS", {0, 0, 6, 100, 90, 40, 50, 40}, {0, 64, 70, 20}, 50, 10, -24, 82.7f},
    {"MINI LEAD", {0, 2, 8, 110, 0, 62, 70, 50}, {2, 70, 110, 30}, 40, -3, 0, 79.2f},
    {"FAT BRASS", {0, 0, 12, 127, 60, 46, 30, 30}, {14, 80, 100, 34}, 44, -8, 0, 77.0f},
    {"INIT", {0, 0, 8, 100, 0, 70, 30, 20}, {0, 64, 127, 16}, 0, -14, 0, 74.1f},
    {"PEDAL BASS", {0, 2, 0, 100, 80, 30, 20, 30}, {0, 90, 90, 30}, 30, 1, -24, 82.4f},
    {"RUBBER BAS", {2, 2, 4, 90, 0, 50, 40, 30}, {0, 50, 40, 16}, 60, 18, -24, 81.9f},
    {"BOUNCE BAS", {2, 0, 5, 100, 60, 44, 60, 40}, {0, 50, 50, 12}, 60, 14, -24, 81.5f},
    {"PROG LEAD", {0, 0, 10, 120, 0, 70, 60, 60}, {4, 80, 110, 40}, 30, -5, 0, 78.9f},
    {"TRI LEAD", {1, 1, 3, 100, 0, 80, 40, 10}, {6, 80, 110, 40}, 10, 2, 0, 81.2f},
    {"SOFT LEAD", {1, 2, 6, 80, 0, 56, 20, 10}, {10, 80, 110, 50}, 20, 2, 0, 82.2f},
    {"SWEEP PAD", {0, 0, 14, 127, 0, 30, 60, 20}, {80, 100, 110, 90}, 50, -11, 0, 71.3f},
    {"FAT STAB", {0, 0, 12, 127, 80, 56, 30, 40}, {0, 70, 30, 20}, 60, 15, 0, 81.5f},
};
static double old_level(uint32_t k, int conv)
{
    uint32_t i;
    fresh(3);
    for (i = 0; i < 8u; i++)
        T->p[P_E0 + i] = OLD[k].e[i];
    for (i = 0; i < 4u; i++)
        T->p[P_ATK + i] = OLD[k].env[i];
    T->p[P_ED_FLT] = OLD[k].f, T->p[P_ED_FX] = OLD[k].trim, T->p[P_TRANS] = OLD[k].trans, T->p[P_GLIDE] = 20;
    for (i = 0; i < NPX; i++)
        T->p[P_X0 + i] = MINI_X[i].def;
    if (conv)
        ladder_from25(T->p);
    CHECK(!range_bad(T->p), "%s converted: in range", OLD[k].n);
    trk_note_on(T, 48, 100), run(700);
    return 20 * log10(rms(0, ny) + 1e-9) + T->p[P_ED_FX] / 2.0 - (LNP_VEL_SMK ? 20 * log10(100 / 127.0) : 0);   /* (squared there) */
}
static void t_from25(void)
{
    uint32_t k, i;
    for (k = 0; k < NELEM(OLD); k++) {
        double d = old_level(k, 1) - OLD[k].db;
        printf("shared_mini: %-10s converted: %+.1f dB\n", OLD[k].n, d);
        CHECK(fabs(d) < 3, "%s converted: %+.1f dB from 2.5's", OLD[k].n, d);
    }
    for (k = 0; k < 3000u; k++) {                         /* any stored values */
        int16_t p[P_NALL];
        rs = k;
        for (i = 0; i < P_NALL; i++)
            p[i] = i >= P_X0 ? up_desc(ENGI_LADDER, i)->def : (int16_t)rnd(up_desc(ENGI_LADDER, i)->min, up_desc(ENGI_LADDER, i)->max);
        ladder_from25(p);
        CHECK(!range_bad(p), "any 2.5 sound converted: in range (%u)", (unsigned)k);
    }
}
static void t_user(void)
{
    uint32_t i, k, bad = 0;
    int16_t was[P_NALL];
    up_rec_t r;
    track_select(0);
    for (k = 0; k < 24u; k++) {
        set_engine(ENGI_LADDER);
        rs = k + 99u;
        for (i = 0; i < 8u; i++)
            TSEL->p[P_E0 + i] = (int16_t)rnd(ENG_LADDER.edit[i].min, ENG_LADDER.edit[i].max);
        for (i = 0; i < NPX; i++)
            if (MINI_X[i].label)
                TSEL->p[P_X0 + i] = (int16_t)rnd(MINI_X[i].min, MINI_X[i].max);
        TSEL->p[P_ED_FLT] = (int16_t)rnd(-64, 63);
        memcpy(was, TSEL->p, sizeof was);
        CHECK(up_store(k, "MINI T") == 0, "stored");
        apply_preset(1);
        CHECK(up_load(k) == 0, "loaded");
        for (i = P_E0; i < P_NALL; i++)
            bad += TSEL->p[i] != was[i];
        bad += TSEL->p[P_ED_FLT] != was[P_ED_FLT];
    }
    CHECK(!bad, "USER sounds stored, loaded: %u values changed", (unsigned)bad);
    memset(&r, 0, sizeof r);                             /* a record of 2.5's: no mark, no values of its own */
    r.used = UP_USED, r.ver = UP_VER, r.engine = ENGI_LADDER, r.np = P_COUNT, memcpy(r.name, "OLD", 4);
    for (i = 0; i < P_COUNT; i++)
        r.p[i] = i < P_E0 ? TP[i].def : OLD[0].e[i - P_E0];
    for (i = 0; i < 4u; i++)
        r.p[P_ATK + i] = OLD[0].env[i];
    r.p[P_ED_FLT] = OLD[0].f;
    {
        up_crec_t c;
        int16_t v[P_NALL];
        up_pack(&c, ENGI_LADDER, "OLD", r.p, 1);
        c.kind &= (uint8_t)~UP_KIND_X;
        for (i = 0; i < 12u; i++)
            c.p[UP_XAT[i]] = (int8_t)TP[UP_XAT[i]].def;
        CHECK(up_putc(40, &c) == 0 && up_load(40) == 0, "2.5's record loaded");
        CHECK(TSEL->p[MINI_FDEC] == 64 && TSEL->p[MINI_FSUS] == 70 && TSEL->p[P_ED_FLT] == 27 && TSEL->p[MINI_TRK] == 1 &&
                  TSEL->p[MINI_O3] == 0, "2.5's record converted: DEC %d SUS %d FLT %d", TSEL->p[MINI_FDEC], TSEL->p[MINI_FSUS],
              TSEL->p[P_ED_FLT]);
        memcpy(was, TSEL->p, sizeof was);
        CHECK(up_store(40, "OLD") == 0 && up_load(40) == 0, "stored again");
        up_cvalues(up_crec(40), v);
        for (i = P_E0, bad = 0; i < P_NALL; i++)
            bad += TSEL->p[i] != was[i] || v[i] != was[i];
        CHECK(!bad && (up_crec(40)->kind & UP_KIND_X), "stored in 2.6, not converted twice (%u)", (unsigned)bad);
    }
}
static double sing(int cut)                              /* the filter alone, EMPH 127: the frequency it sings at */
{
    voice_t *v = &T->v[0];
    vmod_t m;
    uint32_t b, i, n = 0;
    double first = -1, last = 0, p = 0;
    fresh(3);
    T->p[MINI_WAV1] = 1, T->p[MINI_OSC2] = T->p[MINI_OSC3] = T->p[P_ED_FLT] = 0;
    T->p[MINI_TRK] = 0, T->p[MINI_CUT] = (int16_t)cut, T->p[MINI_EMPH] = 127;
    v->env = v->env_out = 0, v->gate = 1, v->vel = 100, v->pitch16 = v->pitch_cur = 960;
    mini_note_on(T, v);
    memset(&m, 0, sizeof m);
    m.shape = 64 << 8, m.amp0 = m.amp1 = 32767, m.pitch16 = 960;
    v->s[0] = 1 << 20;
    for (i = 0; i < 8u; i++)
        pe_last[0][i] = T->p[P_E0 + i];
    for (b = 0; b < 3000u; b++) {
        int32_t o[CTL] = {0};
        v->ph[0] = 0x40000000u;                          /* (the triangle at its zero crossing, standing still) */
        mini_render(T, v, o, CTL, &m);
        for (i = 0; i < CTL; i++) {
            if (b > 2000u && p < 0 && o[i] >= 0) {
                last = b * CTL + i - o[i] / (o[i] - p), n++;
                if (first < 0)
                    first = last;
            }
            p = o[i];
        }
    }
    return n > 1u ? (n - 1u) * (double)FS / (last - first) : 0;
}
static const voice_t *playing(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE - 1u && !T->v[i].active; i++)
        ;
    return &T->v[i];
}
static double cut_now(void) { return (playing()->s[7] - 1) / 256.0; }
static void t_manual(void)
{
    double w = 0, c0, c1;
    int c, k;
    uint32_t pi;
    for (c = 20; c <= 120; c += 20) {
        double d = 1200 * log2(sing(c) / (30.0 * pow(16000 / 30.0, c / 127.0)));
        w = fabs(d) > fabs(w) ? d : w;
    }
    CHECK(fabs(w) < 8, "EMPH 127 sings %.1f cents off CUT", w);
    fresh(3);
    T->p[MINI_CUT] = 5, T->p[P_ED_FLT] = 63, T->p[MINI_FATK] = 0, T->p[MINI_FDEC] = 90, T->p[MINI_FSUS] = 0, T->p[MINI_TRK] = 0;
    trk_note_on(T, 48, 60), run(3), c1 = cut_now(), run(2700), c0 = cut_now();
    CHECK(fabs((c1 - c0) / 14.02 - 8.3) < 0.25 && playing()->env_out > 5000, "CONTOUR 63: %.1f octaves, the volume held", (c1 - c0) / 14.02);
    for (k = 0; k < 4; k++) {
        fresh(3);
        T->p[MINI_CUT] = 40, T->p[MINI_TRK] = (int16_t)k, T->p[P_ED_FLT] = 0;
        trk_note_on(T, 84, 60), run(4);
        CHECK(fabs((cut_now() - 40) / 28.04 - k / 3.0) < .01, "TRK %d: %.2f octaves an octave", k, (cut_now() - 40) / 28.04);
    }
    for (pi = 0; pi < ENG_LADDER.npresets; pi++) {
        fresh(pi);
        CHECK(!range_bad(T->p), "%s: in range", ENG_LADDER.presets[pi].name);
        trk_note_on(T, 60, 100), run(1000);
        CHECK(rms(0, ny) > 200 && peak() < 40000, "%s: level %.0f, peak %.0f", ENG_LADDER.presets[pi].name, rms(0, ny), peak());
    }
}
int main(void)
{
    uint32_t k, bad = 0;
    for (k = 0; k < NCASE; k++)
        bad += voice_hash(k) != REF[k];
    CHECK(!bad, "%u of %u voices differ from the J Edition's source", (unsigned)bad, NCASE);
    host_tracks_init();
    t_any();
    t_click();
    t_from25();
    t_manual();
    harness_init();
    t_user();
    printf("shared_mini: %s (%d failures)\n", fails ? "FAIL" : "ok", fails);
    return fails != 0;
}
#endif
