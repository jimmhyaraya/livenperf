/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: GLIDE (voice.c gl_rate, glide_from, mono_play). JJ could not make it work: at the pads' value an octave took
 * 10 ms, the knob stopped at 140, LEGATO / UNISON glided only between joined keys and POLY took the voice nearest in pitch,
 * often the note itself. Every synth that has it, the pitch of its voices (v->pitch_cur) block by block:
 *   LAW      the knob: an octave's time, 10 ms x 300 ^ ((GLIDE - 1) / 126), rising at every step up to 3 s
 *   FINE     the oscillator itself (J-MINI's phase): steps under a cent at 3 s, a straight line, the note exactly at the end
 *   MODES    POLY MONO LEGATO UNISON, joined and detached: each note starts at the one before, goes one way and arrives in the
 *            law's time; the first after a load starts on its note
 *   CHORD    POLY: the keys within 40 ms all from the last note before them; the tails ring on, the same note's too
 *   TIME     GLMOD TIME: 2 semitones and 24 in the same time, the octave's
 *   KEYUP    J-MINI as the Minimoog: the glide goes on after the key-up, the next note starts where it has got to
 *   ON       GLIDE switched on: the next note already comes from the last one; POLY to MONO too
 *   FILTER   the filter that follows the keys follows the glide, not the key: right after a key 4 octaves down, at 3 s an octave,
 *            the sound is as bright as before it
 *   SLIDE    the sequencer's slide with GLIDE off: as before (an octave in 5 blocks), LEGATO only between joined notes
 *   PADS     the GLIDE pad's own time 150 .. 200 ms an octave; J-8's FAST MID SLOW
 *   PRESETS  each factory preset with GLIDE: basses 20 .. 70 ms an octave, leads 38 .. 160, the Glide Leads 200 .. 350
 *   CLICKS   a stolen voice and a note into the tail of the last one: no more of a step than with GLIDE off
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_glide_test tests/yei_glide_test.c -lm
 * VERBOSE=1: every case */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

static int fails, verbose;
#define CHK(ok, ...) do { printf("yei glide: "); printf(__VA_ARGS__); printf("  %s\n", (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)
static track_t *const T = &trk[0];
#define BMS (CTL * 1000.0 / FS)                         /* a block, ms */
static const struct { uint8_t e; const char *n; } SYN[] = {
    {ENGI_JUNO, "J-106"}, {ENGI_LADDER, "J-MINI"}, {ENGI_POLYMOD, "J-PRO"}, {ENGI_WHEEL, "J-FISA"}, {ENGI_DUAL, "J-C80"},
    {ENGI_PHASE, "J-CZ1"}, {ENGI_TONE, "J-B3"}, {ENGI_JU8, "J-8"}, {ENGI_FM6, "J-DX7"}, {ENGI_OBX, "J-OBX"}};
static const char *const MN[] = {"POLY", "MONO", "LEGATO", "UNISON"};

static int32_t o[2 * CTL], lastx[2];
static int32_t run(uint32_t nb)                         /* the largest step of the output */
{
    int32_t m = 0;
    uint32_t i;
    while (nb--) {
        mix_block(o, CTL);
        for (i = 0; i < 2 * CTL; i++) {
            int32_t d = abs(o[i] - lastx[i & 1u]);
            m = d > m ? d : m;
            lastx[i & 1u] = o[i];
        }
    }
    return m;
}
static void on(uint32_t n) { trk_note_on(T, n, 100); }
static void off(uint32_t n) { trk_note_off(T, n); }
static void load(uint32_t e, uint32_t pi, int mode, int g)   /* as the panel loads; then the mode and GLIDE */
{
    uint32_t i;
    for (i = 0; i < 128u; i++)
        off(i);
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i) || i == P_LEVEL)
            T->p[i] = TP[i].def;
    host_preset_req(T, e, pi);
    yei_preset_x(T->p, e, pi);
    load_req |= 1u;
    run(16);
    if (mode >= 0)
        T->p[P_VOICE] = (int16_t)mode;
    if (g >= 0)
        T->p[P_GLIDE] = (int16_t)g;
    T->p[P_GLMODE] = 0;
    T->p[P_REL] = 40;
}
static voice_t *newest(uint32_t note)
{
    voice_t *v = 0;
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (T->v[i].active && T->v[i].gate && T->v[i].note == note && (!v || T->v[i].age > v->age))
            v = &T->v[i];
    return v;
}
static double law(int g) { return 10.0 * pow(300.0, (g - 1) / 126.0); }   /* ms an octave */

/* note n was played this instant: follow its voice up to it. from: where it should start (1/16 st); ms: 0 unknown */
typedef struct { int first; int back, over; double ms; } fol_t;
static fol_t chase(uint32_t n, int from)
{
    fol_t r = {99999, 0, 0, -1};
    voice_t *v = newest(n);
    int to = (int)n * 16, up = to > from, p, q;
    uint32_t b;
    if (!v)
        return r;
    r.first = v->pitch_cur;                             /* (before its first block) */
    for (b = 0, p = r.first; b < 12000u && p != to; b++, p = q) {
        run(1);
        q = v->pitch_cur;
        r.back += up ? q < p : q > p;
        r.over += up ? q > to : q < to;
    }
    r.ms = p == to ? b * BMS : -1;
    return r;
}
static double octave(int g, int mode, int glmode, int st)   /* ms from 48 to 48 + st, detached (J-MINI) */
{
    load(ENGI_LADDER, 3, mode, g);
    T->p[P_GLMODE] = (int16_t)glmode;
    on(48);
    run(10);
    off(48);
    run(60);
    on(48 + st);
    return chase(48 + st, 48 * 16).ms;
}

static void t_law(void)
{
    static const int A[5][2] = {{1, 10}, {53, 100}, {70, 250}, {90, 600}, {127, 3000}};
    double ms[128], w = 0, wa = 0;
    int g, wg = 0, flat = 0;
    char b[160] = "";
    for (g = 1; g < 128; g++) {
        double r;
        ms[g] = octave(g, V_MONO, 0, 12);
        r = fabs(ms[g] - law(g)) - BMS;                 /* (it is whole blocks) */
        r = r > 0 ? r / law(g) : 0;
        if (r > w)
            w = r, wg = g;
        flat += g > 2 && ms[g] <= ms[g - 2];
    }
    for (g = 0; g < 5; g++) {
        double r = fabs(ms[A[g][0]] / A[g][1] - 1);
        snprintf(b + strlen(b), sizeof b - strlen(b), "%s%d: %.0f", g ? ", " : "", A[g][0], ms[A[g][0]]);
        wa = r > wa ? r : wa;
    }
    CHK(w < 0.1 && wa < 0.15, "LAW an octave, ms: %s; the farthest from 10 x 300 ^ ((g - 1) / 126): %.0f %% (GLIDE %d)", b, 100 * w, wg);
    CHK(!flat, "LAW rising all the way: %d of 125 places where two steps of the knob change nothing", flat);
}

static double cents(uint32_t inc) { return 1200 * log2(inc * (double)FS / 4294967296.0 / 440.0) + 6900; }
static void t_fine(void)
{
    double big = 0, dev = 0, c0 = 0, c = 0, a, z;
    uint32_t b, n = 0, ph;
    load(ENGI_LADDER, 3, V_MONO, 127);
    T->p[P_PRIO] = 0;                                  /* (INIT's: the lowest key) */
    T->p[P_LD_PIT] = T->p[P_ED_PIT] = 0;
    on(60);
    run(200);
    ph = T->v[0].ph[0];
    run(1);
    a = cents((T->v[0].ph[0] - ph) / CTL);
    on(61);                                             /* a semitone: 260 ms */
    for (b = 0; b < 400u; b++) {
        ph = T->v[0].ph[0];
        run(1);
        c = cents((T->v[0].ph[0] - ph) / CTL);
        if (b && fabs(c - c0) > big)
            big = fabs(c - c0);
        z = a + (b + 1) * 1200.0 * BMS / 3121.0;
        z = z > a + 100 ? a + 100 : z;
        if (fabs(c - z) > dev)
            dev = fabs(c - z);
        c0 = c;
        n += T->v[0].pitch_cur != 61 * 16;
    }
    on(72), run(5000), off(72), off(61), off(60);
    z = 0;
    {
        load(ENGI_LADDER, 3, V_MONO, 0);
        on(61), run(200);
        ph = T->v[0].ph[0], run(1);
        z = cents((T->v[0].ph[0] - ph) / CTL);
    }
    CHK(big < 1.0 && dev < 1.5 && fabs(c - z) < 0.01, "FINE GLIDE 127, a semitone up: the oscillator's largest step %.2f cents, off the "
        "straight line %.2f at most, at the end %.3f from the note", big, dev, fabs(c - z));
}

/* the phrase: 7 notes, joined (the key before let go after) or detached; the mono modes and POLY alike */
static void t_modes(void)
{
    static const uint8_t NU[7] = {48, 60, 55, 72, 65, 64, 40}, ND[7] = {72, 65, 64, 60, 55, 48, 40};   /* (J-8's SOLO: the lowest key held wins) */
    uint32_t s, m, j, i;
    for (s = 0; s < NELEM(SYN); s++) {
        uint32_t bad = 0, n = 0, nz = 0;
        double w = 0;
        char wh[80] = "";
        for (m = 0; m < 4u; m++)
            for (j = 0; j < 2u; j++) {
                const uint8_t *N = SYN[s].e == ENGI_JU8 && j ? ND : NU;
                load(SYN[s].e, 2, (int)m, 64);
                for (i = 0; i < 7u; i++) {
                    int from = (i ? N[i - 1u] : N[0]) * 16, want = N[i] * 16 - from;
                    double ms = law(64) * abs(want) / 192.0, e;
                    fol_t f;
                    if (!j && m != V_POLY && SYN[s].e == ENGI_PHASE)   /* (0.9.6) J-CZ1, one note: from a held key alone */
                        from = N[i] * 16, want = 0, ms = 0;
                    on(N[i]);
                    f = chase(N[i], from);
                    e = ms > 0 ? fabs(f.ms - ms) / ms : f.ms != 0;
                    e = fabs(f.ms - ms) < 2 * BMS ? 0 : e;
                    n++;
                    nz += want && f.ms > 0;
                    if (f.first != from || f.back || f.over || f.ms < 0 || e > 0.1) {
                        if (!bad++ || verbose)
                            snprintf(wh, sizeof wh, ": %s %s %d -> %d starts at %.1f, %.0f ms", MN[m], j ? "joined" : "detached",
                                     from / 16, N[i], f.first / 16.0, f.ms);
                        if (verbose)
                            printf("  %s%s\n", SYN[s].n, wh);
                    }
                    w = e > w ? e : w;
                    run(20);
                    if (!j)
                        off(N[i]);
                    else if (i)
                        off(N[i - 1u]);
                    run(j ? 60 : 200);
                }
                off(N[6]);
            }
        CHK(!bad && nz == (SYN[s].e == ENGI_PHASE ? 30u : 48u), "MODES %-6s 4 modes, joined and detached, 56 notes: %u of 48 glide, %u wrong%s; the time %.0f %% off at most", SYN[s].n, nz,
            bad, wh, 100 * w);
    }
}

static void t_chord(void)
{
    static const uint8_t C[2][4] = {{60, 64, 67, 71}, {53, 57, 60, 64}};
    uint32_t s, k, i, h;
    for (s = 0; s < NELEM(SYN); s++) {
        int bad = 0, from = 48 * 16, tail = 0, tn = 0, first = 0;
        load(SYN[s].e, 2, V_POLY, 80);
        for (k = 0; k < 3u; k++)                        /* the first chord after a load: every key on its note */
            on(48 + 4 * k), first += newest(48 + 4 * k)->pitch_cur != (48 + 4 * (int)k) * 16, run(12);
        for (k = 0; k < 3u; k++)
            off(48 + 4 * k);
        run(400);
        on(48), run(700), off(48), run(100);
        for (h = 0; h < 2u; h++) {                      /* two chords, their keys 0 .. 27 ms apart */
            for (i = 0; i < 4u; i++) {
                on(C[h][i]);
                bad += !newest(C[h][i]) || newest(C[h][i])->pitch_cur != from;
                run(12);
            }
            run(1200);
            for (i = 0; i < 4u; i++)
                bad += !newest(C[h][i]) || newest(C[h][i])->pitch_cur != C[h][i] * 16, off(C[h][i]);
            from = C[h][3] * 16;
            run(100);
        }
        /* the tails: 60 let go (a long release), 67, then 60 again */
        load(SYN[s].e, 2, V_POLY, 80);
        T->p[P_REL] = 100;
        T->p[P_SUS] = 127;
        on(60), run(400), off(60), run(10);
        for (i = 0; i < NVOICE && !(T->v[i].active && T->v[i].note == 60); i++)
            ;
        if (i < NVOICE) {                               /* (an engine's own release may be over at once) */
            uint32_t a = T->v[i].age;
            on(67), run(3), off(67);
            tn++;
            on(60);
            run(3);
            tail = T->v[i].age == a && T->v[i].pitch_cur == 60 * 16 && T->v[i].note == 60 && newest(60) != &T->v[i];
        }
        CHK(!bad && !first && tail == tn, "CHORD %-6s two chords of 4, keys 9 ms apart, each key from the last note before: %d wrong; after a load %d "
            "glide; 60, 67, 60: the first 60's tail %s", SYN[s].n, bad, first, !tn ? "over already" : tail ? "rings on" : "CUT");
    }
}

static void t_time(void)
{
    double a = octave(64, V_MONO, 1, 2), b = octave(64, V_MONO, 1, 24), c = octave(64, V_POLY, 1, 12), d = octave(64, V_MONO, 0, 12);
    CHK(fabs(a - d) < 0.05 * d && fabs(b - d) < 0.05 * d && fabs(c - d) < 0.05 * d,
        "TIME GLMOD TIME, GLIDE 64: 2 semitones %.0f ms, 24 %.0f, 12 in POLY %.0f; RATE's octave %.0f", a, b, c, d);
}

static void t_keyup(void)
{
    uint32_t m;
    for (m = V_MONO; m <= V_UNISON; m++) {
        double at, to = 48 + 12 * 300 / law(100);
        uint32_t b;
        load(ENGI_LADDER, 3, (int)m, 100);
        T->p[P_REL] = 0;
        on(48), run(100), off(48), run(60);
        on(60), run(138);                               /* 100 ms of a glide of 0.9 s */
        off(60);
        for (b = 0; b < 276u; b++)                      /* .. 200 more, the voice ended */
            run(1);
        on(55);
        at = T->v[0].pitch_cur / 16.0;
        CHK(fabs(at - to) < 0.5, "KEYUP J-MINI %-6s 48 -> 60 at 0.9 s an octave let go after 100 ms, 55 200 ms later: it "
            "starts at %.1f (the glide by then: %.1f)", MN[m], at, to);
        run(10);
    }
}

static void t_on(void)
{
    int a, b;
    load(ENGI_JUNO, 2, V_POLY, 0);
    on(48), run(100), off(48), run(100);
    T->p[P_GLIDE] = 64;
    on(60);
    a = newest(60)->pitch_cur;
    run(500), off(60), run(100);
    T->p[P_VOICE] = V_MONO;
    on(50);
    b = newest(50)->pitch_cur;
    CHK(a == 48 * 16 && b == 60 * 16, "ON GLIDE switched on after a note: the next starts at %.1f (48); POLY to MONO: at %.1f (60)", a / 16.0, b / 16.0);
}

static double bright(uint32_t nb)                       /* the slope's energy over the signal's, dB */
{
    double a = 1, d = 1;
    uint32_t i;
    while (nb--) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            double x = o[2 * i], y = x - lastx[0];
            a += x * x, d += y * y;
            lastx[0] = o[2 * i];
        }
    }
    return 10 * log10(d / a);
}
static void t_filter(void)
{
    static const struct { uint8_t e, cut, trk; } F[6] = {{ENGI_JUNO, P_E4, P_E7}, {ENGI_LADDER, P_E5, 0}, {ENGI_POLYMOD, P_E6, 0},
        {ENGI_DUAL, P_LN5, 0}, {ENGI_JU8, P_E4, J8_FKEY}, {ENGI_OBX, P_E4, OBX_TRK}};
    uint32_t i;
    double w = 0;
    char b[120] = "";
    for (i = 0; i < 6u; i++) {
        double x, y;
        load(F[i].e, 3, V_LEGATO, 127);
        T->p[P_LD_PIT] = T->p[P_LD_FLT] = T->p[P_LD_SHP] = T->p[P_LD_AMP] = T->p[P_DLY] = T->p[P_REV] = T->p[P_CHOR] = 0;
        T->p[P_ATK] = 0, T->p[P_SUS] = 127;
        T->p[F[i].cut] = 60;
        if (F[i].trk)
            T->p[F[i].trk] = 127;
        if (F[i].e == ENGI_LADDER)
            T->p[MINI_SW] = 1;                          /* (.. one oscillator: none either) */
        if (F[i].e == ENGI_DUAL)
            c8_tone(T->p, 0, 7), T->p[C8_MIX] = 0, T->p[C8_V(0, C8_LPF)] = 60;    /* (one channel, its filter still) */
        if (F[i].e == ENGI_OBX)
            T->p[P_E3] = T->p[OBX_DRIFT] = 0;           /* (no beating) */
        on(84), run(3000);
        x = bright(60);
        on(36);
        y = bright(60);
        snprintf(b + strlen(b), sizeof b - strlen(b), "%s%.1f", i ? ", " : "", y - x);
        w = fabs(y - x) > w ? fabs(y - x) : w;
        off(84), off(36), run(400);
    }
    CHK(w < 1, "FILTER J-106 J-MINI J-PRO J-C80 J-8 J-OBX, C6 to C2 at 3 s an octave: the first 40 ms brighter by %s dB (1)", b);
}

static void t_slide(void)
{
    int k, bad = 0, x[3];
    load(ENGI_LADDER, 3, V_LEGATO, 0);
    T->p[P_PRIO] = 0;                                  /* (INIT's: the lowest key) */
    on(48), run(100);
    T->slide_glide = 1;                                 /* (seq.c seq_step: a step slides into this one) */
    on(60);
    for (k = 1; k <= 6; k++) {
        run(1);
        bad += T->v[0].pitch_cur != (48 * 16 + 40 * k > 60 * 16 ? 60 * 16 : 48 * 16 + 40 * k);
    }
    off(48), off(60), run(100);
    on(50);
    x[0] = T->v[0].pitch_cur;                           /* (detached: LEGATO does not slide) */
    T->slide_glide = 0;
    on(55);
    x[1] = T->v[0].pitch_cur;
    CHK(!bad && x[0] == 50 * 16 && x[1] == 55 * 16, "SLIDE GLIDE off: the sequencer's slide an octave in 5 blocks as before (%d off), none "
        "detached nor without it", bad);
}

static void t_pads(void)
{
    uint32_t s, i, n = 0, bad = 0;
    int g0 = 0;
    double f, m, l;
    for (s = 0; s < NELEM(SYN); s++) {
        const yei_panel_t *pn = yei_panel_for(SYN[s].e);
        if (!pn || SYN[s].e == ENGI_JU8)
            continue;
        for (i = 0; i < 16u; i++)
            if (pn->pad[i].name && !strcmp(pn->pad[i].name, "GLIDE")) {
                load(SYN[s].e, 2, -1, 0);
                pn->pad_press((int)i);
                n++;
                bad += T->p[P_GLIDE] != YPN_GLIDE_DEF;
                g0 = T->p[P_GLIDE];
            }
    }
    m = octave(YPN_GLIDE_DEF, V_MONO, 0, 12);
    CHK(n >= 2u && !bad && m >= 150 && m <= 200, "PADS GLIDE on %u synths: %d, an octave in %.0f ms (150 .. 200)", n, g0, m);
    f = octave(YJ8_GLI[1], V_MONO, 0, 12), m = octave(YJ8_GLI[2], V_MONO, 0, 12), l = octave(YJ8_GLI[3], V_MONO, 0, 12);
    CHK(f >= 60 && f <= 110 && m >= 150 && m <= 220 && l >= 400 && l <= 700, "PADS J-8's FAST MID SLOW: an octave in %.0f, %.0f, %.0f ms", f, m, l);
}

static void t_presets(void)
{
    static double ms[128];
    uint32_t s, pi, n = 0, bad = 0;
    char b[400] = "";
    for (s = 0; s < NELEM(SYN); s++)
        for (pi = 0; pi < ENGINES[SYN[s].e]->npresets; pi++) {
            const char *nm = ENGINES[SYN[s].e]->presets[pi].name;
            int g, lo, hi;
            load(SYN[s].e, pi, -1, -1);
            g = T->p[P_GLIDE];
            if (!g)
                continue;
            if (!ms[g])
                ms[g] = octave(g, V_MONO, 0, 12);
            n++;
            lo = 38, hi = 160;
            if (strstr(nm, "Bass") || strstr(nm, "Acid") || strstr(nm, "Fretless"))
                lo = 20, hi = 70;
            if (!strcmp(nm, "Glide Lead"))
                lo = 200, hi = 350;
            if (verbose)
                printf("  %-6s %-12s GLIDE %3d %4.0f ms\n", SYN[s].n, nm, g, ms[g]);
            if (ms[g] < lo || ms[g] > hi) {
                bad++;
                if (strlen(b) < 100u)
                    snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s %s %.1f", b[0] ? ", " : ": ", SYN[s].n, nm, ms[g]);
            }
        }
    CHK(n > 20u && !bad, "PRESETS %u with GLIDE, ms an octave (basses 20 .. 70, leads 38 .. 160, Glide Lead 200 .. 350): %u off%s", n, bad, b);
}

static int32_t event(uint32_t e, int g, int steal, int32_t *own)   /* the largest step in the 40 ms after the note; the sound's own */
{
    static const uint8_t N[8] = {79, 76, 72, 67, 64, 60, 55, 48};   /* (the last one low: what comes from it is no steeper) */
    uint32_t i, np;
    int32_t a, b, ev;
    load(e, 2, steal ? V_POLY : V_MONO, g);
    T->p[P_LD_PIT] = T->p[P_LD_AMP] = T->p[P_DLY] = T->p[P_REV] = T->p[P_CHOR] = 0;
    T->p[P_REL] = 70;
    np = trk_nvoice(T);
    if (steal) {
        for (i = 0; i < np; i++)
            on(N[8u - np + i]);
        run(400);
    } else {
        on(48), run(400);
        off(48);
    }
    b = run(steal ? 100 : 5);
    on(steal ? 52 : 50);
    ev = run(55);
    run(900);
    a = run(100);
    *own = a > b ? a : b;
    for (i = 0; i < 8u; i++)
        off(N[i]);
    off(50), off(52);
    run(600);
    return ev;
}
static void t_clicks(void)
{
    uint32_t s, k;
    for (s = 0; s < NELEM(SYN); s++)
        for (k = 0; k < 2u; k++) {
            int32_t o0, o1, e0 = event(SYN[s].e, 0, k == 0, &o0), e1 = event(SYN[s].e, 64, k == 0, &o1), lim = o1;
            lim = o0 > lim ? o0 : lim;
            lim = e0 > lim ? e0 : lim;
            CHK(e1 <= lim + lim / 2 + 8, "CLICKS %-6s %s: jump %d with GLIDE, %d without; the sound's own %d", SYN[s].n,
                k ? "MONO, into the tail" : "POLY, a voice taken ", (int)e1, (int)e0, (int)(o0 > o1 ? o0 : o1));
        }
}

int main(void)
{
    verbose = getenv("VERBOSE") != 0;
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    song.master_q12 = 1400;
    run(100);
    t_law();
    t_fine();
    t_modes();
    t_chord();
    t_time();
    t_keyup();
    t_on();
    t_filter();
    t_slide();
    t_pads();
    t_presets();
    t_clicks();
    printf("yei glide: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
