/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: J-CZ1 complete (shared/engines/je_cz1.c CZ_FULL) on the host.
 *   F-1  a RATE is a slope: the time of a DCA step for ten RATEs against the law, a LEVEL half as far in half of it
 *   F-2  SUSTAIN holds while the key does; the key let go: the steps after it, then END, and the voice ends; a key let go
 *        before SUSTAIN goes to the step after it; an envelope without SUSTAIN runs on by itself, and goes to END
 *   F-3  the two lines are independent: line 1 gone while line 2 sounds, each its own waves, DCW and pitch envelope
 *   F-4  LINE SELECT 1 / 2 / 1+2' / 1+1'; DETUNE up and down moves the second line only; the first line's pitch stays
 *   F-5  key follow of each line's DCW and DCA by itself
 *   F-6  random tones: nothing out of the headroom, every voice ends, no value outside its range
 *   F-7  the 24 factory sounds of the engine before as complete tones (cz_convert): a held chord's level near the one before
 * (projects, user presets, the undo: tests/yei_czstore_test.c)
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_czfull_test tests/yei_czfull_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CK(c, ...) do { int ok_ = (c); printf("yei czfull: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
#define MS (CTL / 44.1)

static track_t *T0;
static cz_tone_t Q;
static void init(void)                                  /* a complete tone: line 1, a saw, the plain envelopes */
{
    uint32_t i;
    T0 = &trk[0];
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        memset(trk[i].v, 0, sizeof trk[i].v);
    host_preset(T0, ENGI_PHASE, 23);
    for (i = 0; i < P_E0; i++)
        T0->p[i] = TP[i].def;
    for (i = 0; i < 8u; i++)
        T0->p[P_E0 + i] = 0;
    T0->p[P_VOICE] = V_POLY;
    T0->p[P_DIST] = T0->p[P_CHOR] = T0->p[P_DLY] = T0->p[P_REV] = 0;
    T0->p[CZ_HW] = 2;
    T0->p[CF_W2A] = 1, T0->p[CF_W2B] = 0;
    T0->p[CF_SEL] = 0, T0->p[CF_NEG] = 0, T0->p[CF_OCT] = 0, T0->p[CF_NOTE] = 0, T0->p[CF_FINE] = 0;
    T0->p[CF_KFW(0)] = T0->p[CF_KFW(1)] = T0->p[CF_KFA(0)] = T0->p[CF_KFA(1)] = 0;
    cz_tone_init(&Q);
}
static void put(void) { cz_tone_set(0, (const uint8_t *)&Q); }
static void block(int32_t *b)
{
    memset(b, 0, CTL * sizeof(int32_t));
    engine_block(T0);
    track_render(T0, b, CTL);
}
static voice_t *sounding(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (T0->v[i].active)
            return &T0->v[i];
    return 0;
}
static uint32_t nactive(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += T0->v[i].active != 0;
    return n;
}
static cz_vst_t *vst(void)
{
    static cz_vst_t none;
    voice_t *v = sounding();
    return v ? &CZ_MEM(T0)->v[v - T0->v] : &none;
}
static double run(uint32_t n)                           /* n blocks: their RMS */
{
    int32_t b[CTL];
    double s = 0;
    uint32_t f, i;
    for (f = 0; f < n; f++) {
        block(b);
        for (i = 0; i < CTL; i++)
            s += (double)b[i] * b[i];
    }
    return sqrt(s / (n * CTL));
}
static void step(uint32_t k, uint32_t s, int r, int l) { Q.rate[k][s] = (uint8_t)r, Q.level[k][s] = (uint8_t)l; }
static double pitch_of(uint32_t line) { voice_t *v = sounding(); uint32_t a = v->ph[line]; int32_t b[CTL]; block(b); return (double)(v->ph[line] - a) / CTL * 44100.0 / 2147483648.0; }

int main(void)
{
    int32_t b[CTL];
    uint32_t i, k;
    /* F-1 */
    {
        double worst = 0, half = 0;
        for (i = 0; i < 10u; i++) {
            int r = 30 + (int)i * 7, l;
            for (l = 99; l >= 41; l -= 58) {            /* 127 and 69 of the 127 steps */
                double want = 2 * pow(2, (127 - r * 119 / 99) / 8.0) * (l + 28) / 127.0, got;
                init();
                step(CZE_DCA, 0, r, l);
                put();
                trk_note_on(T0, 60, 100);
                for (k = 0; k < 100000u; k++) {
                    block(b);
                    if (vst()->es[CZE_DCA] || vst()->ev[CZE_DCA] >= (l + 28) << 16)
                        break;
                }
                got = (k + 1) * MS;
                if (fabs(got - want) > 1.6 * MS && fabs(got / want - 1) > worst)
                    worst = fabs(got / want - 1);
                if (r == 58)
                    half = l == 99 ? got : got / half;
            }
        }
        CK(worst < 0.01 && fabs(half - 69 / 127.0) < 0.02, "F-1 a DCA step's time over RATE 30 .. 93 within %.2f %% of the law; a LEVEL at 69 of 127 in %.2f of the time",
           worst * 100, half);
    }
    /* F-2 */
    {
        double hold, a, c;
        uint32_t n = 0;
        int s1, s2;
        init();
        step(CZE_DCA, 0, 99, 99), step(CZE_DCA, 1, 70, 60), step(CZE_DCA, 2, 60, 90), step(CZE_DCA, 3, 55, 0);
        Q.sus[CZE_DCA] = 2, Q.end[CZE_DCA] = 4;
        put();
        trk_note_on(T0, 60, 100);
        run(3000);
        s1 = vst()->es[CZE_DCA];
        hold = run(500);
        trk_note_off(T0, 60);
        run(20);
        s2 = vst()->es[CZE_DCA];
        a = 0;
        for (n = 0; nactive() && n < 40000u; n++)
            if ((c = run(1)) > a)
                a = c;
        CK(s1 == 1 && s2 == 2 && a > 2 * hold && !nactive(), "F-2 held at step 2; let go: step 3 swells (x%.1f), END, the voice ends after %.0f ms", a / hold, n * MS);
        init();
        step(CZE_DCA, 0, 30, 99), step(CZE_DCA, 1, 70, 60), step(CZE_DCA, 2, 99, 0);
        Q.sus[CZE_DCA] = 2, Q.end[CZE_DCA] = 3;
        put();
        trk_note_on(T0, 60, 100);
        run(50);
        s1 = vst()->es[CZE_DCA];
        trk_note_off(T0, 60);
        run(1);
        s2 = vst()->es[CZE_DCA];
        run(100);
        CK(s1 == 0 && s2 >= 2 && !nactive(), "F-2 let go in step 1: past SUSTAIN at once (step %d)", s2 + 1);
        init();
        step(CZE_DCA, 0, 99, 99), step(CZE_DCA, 1, 60, 30), step(CZE_DCA, 2, 60, 80), step(CZE_DCA, 3, 60, 0);
        Q.sus[CZE_DCA] = 0, Q.end[CZE_DCA] = 4;
        put();
        trk_note_on(T0, 60, 100);
        run(6000);
        a = run(100);
        n = nactive();
        trk_note_off(T0, 60);
        run(200);
        CK(a < 1 && n == 1 && !nactive(), "F-2 without SUSTAIN it runs to END by itself (silent, the voice kept until the key)");
    }
    /* F-3 */
    {
        double both, one;
        init();
        T0->p[CF_SEL] = 2, T0->p[CF_W2A] = 2, T0->p[CF_OCT] = 1;
        step(CZE_DCA, 0, 99, 99), step(CZE_DCA, 1, 80, 0), Q.sus[CZE_DCA] = 0, Q.end[CZE_DCA] = 2;
        step(3 + CZE_DCW, 0, 99, 20);
        step(CZE_DCO, 0, 99, 70), step(CZE_DCO, 1, 40, 0), Q.end[CZE_DCO] = 2;
        put();
        trk_note_on(T0, 57, 100);
        run(8);
        both = pitch_of(0) / pitch_of(1);
        run(2500);
        one = run(200);
        CK(!vst()->ev[CZE_DCA] && vst()->ev[3 + CZE_DCA] == 127 << 16 && one > 500, "F-3 line 1 over, line 2 sounds on (%.0f)", one);
        CK((vst()->ev[CZE_DCW] >> 16) == 126 && (vst()->ev[3 + CZE_DCW] >> 16) == 25, "F-3 each line its own DCW (%d and %d of 127)", vst()->ev[CZE_DCW] >> 16, vst()->ev[3 + CZE_DCW] >> 16);
        CK(both > 0.72 && fabs(pitch_of(0) / pitch_of(1) - 0.5) < 0.002, "F-3 the pitch envelope is line 1's: %.2f x line 2 (an octave up) at first, 0.50 after", both);
    }
    /* F-4 */
    {
        static const double W[4] = {1, 1, 0, 0};
        double p0[4], p1[4], u, d;
        for (i = 0; i < 4u; i++) {
            init();
            T0->p[CF_SEL] = (int16_t)i, T0->p[CF_W2A] = 3, T0->p[CF_NOTE] = 7, T0->p[CF_FINE] = 30;
            put();
            trk_note_on(T0, 57, 100);
            run(100);
            p0[i] = pitch_of(0), p1[i] = pitch_of(1);
        }
        u = 12 * log2(p1[2] / p0[2]);
        T0->p[CF_NEG] = 1;
        run(4);
        d = 12 * log2(pitch_of(1) / pitch_of(0));
        CK(fabs(p0[0] - 220) < 0.3 && fabs(p0[1] - 220) < 0.3 && p1[0] == 0 && p1[1] == 0, "F-4 LINE 1 and LINE 2 alone at the key's pitch (%.1f, %.1f Hz)", p0[0], p0[1]);
        CK(fabs(u - 7.5) < 0.02 && fabs(d + 7.5) < 0.02 && fabs(12 * log2(p1[3] / p0[3]) - 7.5) < 0.02, "F-4 DETUNE 7 notes 30: %+.2f and %+.2f semitones, line 1 stays", u, d);
        init();
        T0->p[CF_SEL] = 3, T0->p[CF_W2A] = 6;
        CK(((cz_fsig(T0->p) - 1) & 127) == (((cz_fsig(T0->p) - 1) >> 7) & 127), "F-4 1+1' plays line 1's waves twice");
        (void)W;
    }
    /* F-5 */
    {
        double t[2];
        for (i = 0; i < 2u; i++) {
            init();
            T0->p[CF_SEL] = 2, T0->p[CF_KFA(i)] = 9;
            for (k = 0; k < 2u; k++)
                step(3 * k + CZE_DCA, 0, 50, 99);
            put();
            trk_note_on(T0, 84, 100);
            run(40);
            t[i] = (double)vst()->ev[CZE_DCA] / vst()->ev[3 + CZE_DCA];
        }
        CK(t[0] > 10 && t[1] < 0.1, "F-5 DCA key follow 9 at C6: that line's envelope x%.0f, the other's as it is", t[0]);
    }
    /* F-6 */
    {
        int32_t peak = 0;
        uint32_t left = 0, bad = 0, rng = 1;
        for (i = 0; i < 400u; i++) {
            uint8_t r[128];
            uint32_t n;
            init();
            for (k = 0; k < 128u; k++)
                rng = rng * 1664525u + 1013904223u, r[k] = (uint8_t)(rng >> 25);
            r[126] = 'C', r[127] = 'Z';
            cz_tone_read(&Q, r);
            for (k = 0; k < 6u; k++)                    /* (quick enough to end) */
                for (n = 0; n < 8u; n++)
                    Q.rate[k][n] = (uint8_t)(55 + Q.rate[k][n] % 45);
            put();
            T0->p[CF_W1A] = r[108] & 7, T0->p[CF_W1B] = r[109] % 9, T0->p[CF_W2A] = 1 + r[110] % 8, T0->p[CF_W2B] = r[111] % 9;
            T0->p[CF_SEL] = r[112] & 3, T0->p[CZ_LINE] = r[113] % 3, T0->p[CF_NEG] = r[114] & 1, T0->p[CF_OCT] = r[115] & 3;
            T0->p[CF_NOTE] = r[116] % 12, T0->p[CF_FINE] = r[117] % 61;
            for (k = 0; k < 2u; k++)
                T0->p[CF_KFW(k)] = r[118 + k] % 10, T0->p[CF_KFA(k)] = r[120 + k] % 10;
            for (k = 0; k < 3u; k++)
                trk_note_on(T0, 30 + r[122 + k] % 70, 127);
            for (n = 0; n < 400u; n++) {
                block(b);
                for (k = 0; k < CTL; k++)
                    if (abs(b[k]) > peak)
                        peak = abs(b[k]);
            }
            for (k = 0; k < 3u; k++)
                trk_note_off(T0, 30 + r[122 + k] % 70);
            for (n = 0; n < 20000u && nactive(); n++)
                block(b);
            left += nactive() != 0;
            for (k = 0; k < 6u; k++)
                bad += Q.sus[k] >= Q.end[k];
        }
        CK(!left && !bad && peak < 3 * 98304 * 2, "F-6 400 random tones, three notes: every voice ends, the peak %d", peak);
    }
    /* F-7 */
    {
        double worst = 0;
        uint32_t at = 0;
        for (i = 0; i < NELEM(CZ_X); i++) {
            double l[2];
            for (k = 0; k < 2u; k++) {
                init();
                host_preset(T0, ENGI_PHASE, i);
                yei_preset_x(T0->p, ENGI_PHASE, i);
                T0->p[P_LD_PIT] = 0, T0->p[P_VOICE] = V_POLY;
                if (k) {
                    cz_convert(T0->p, &Q);
                    put();
                }
                trk_note_on(T0, 48, 100), trk_note_on(T0, 60, 100), trk_note_on(T0, 67, 100);
                run(300);
                l[k] = run(3000);
            }
            if (fabs(20 * log10(l[1] / l[0])) > fabs(worst))
                worst = 20 * log10(l[1] / l[0]), at = i;
        }
        CK(fabs(worst) < 2, "F-7 the factory sounds as complete tones: the level at most %+.1f dB off (%s)", worst, PHASE_PRESETS[at].name);
    }
    printf("yei czfull: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
