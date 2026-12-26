/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: J-PRO's new controls (eng_polymod.c P_X2 .. 7, 12 .. 17; shared/engines/je_pro.c PRO_MORE; voice.c),
 * through the whole voice (track_render). A sound of 2.6 the same: tests/regress.c and shared_pro_test.c.
 *   the same sound twice: the same samples (what the checks below stand on);
 *   the mixer: A's level, NOISE; A's FREQUENCY; CUTOFF past 10; B's KEYBOARD;
 *   the LFO's SHAPE switches: none lit is no LFO, one lit another wave;
 *   WHEEL-MOD: on, the LFO goes only where it is lit and only by the wheel (a keyboard without one, or a part not
 *   selected: none); with the wheel up, what the LFO alone does; SOURCE MIX: noise in it; the wheel no vibrato then;
 *   the vibrato kept off A;
 *   300 sounds with every new value at random: bounded, and under UBSan nothing past its range (B's waves summed with
 *   POLY MOD deep went past 32 bits until the Yei Edition's 2b2d250c).
 *   gcc -O2 -w [-DBOARD_SMK37=1] -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/lnp_pro27_test.c -lm */
#include "editor_host.c"
#include <math.h>
static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("pro27: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
enum { N = 16384 };
static int32_t A[N], B[N], C[N], D27[N];
static int32_t wheel;                                   /* the mod wheel for the next render (own: the SMK-37's) */
static int own, other;                                  /* (other: the part played is not the one selected) */
static uint8_t mid_id; static int16_t mid_v;            /* a value set in the middle of the next render (N / 2), 0: none */
static void (*after)(int16_t *p);                       /* run on the sound once its settings are in, for the next render */
typedef struct { uint8_t id; int16_t v; } set_t;
#define END {0xFF, 0}
/* INIT, one saw, the filter half open; the settings; a note; N samples */
static void play(int32_t *x, const set_t *s)
{
    track_t *t = &trk[0];
    int32_t o[CTL];
    uint32_t f, i;
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    host_preset(t, ENGI_POLYMOD, 4);
    song.sel = 0;
    t->p[P_AMODE] = 0, t->p[P_E3] = 0, t->p[P_E4] = 0, t->p[P_E6] = 70, t->p[P_E7] = 0, t->p[P_ED_FLT] = 0;
    t->p[P_LD_PIT] = t->p[P_LD_FLT] = t->p[P_LD_SHP] = t->p[P_LD_AMP] = 0, t->p[P_LRATE] = 90, t->p[P_LFADE] = 0, t->p[P_LWAVE] = 0;
    for (; s && s->id != 0xFF; s++)
        t->p[s->id] = s->v;
    if (after)
        after(t->p);
    after = 0;
#if BOARD_SMK37
    perf_modw = own ? wheel : 0;                        /* (the keyboard's own; else the part's CC 1, every board) */
#endif
#if !BOARD_SMK37
    memset(at_vph, 0, sizeof at_vph);                   /* (the vibrato's phase, a track's: the same sound twice) */
#endif
    lnp_modw[trk_index(t) % NTRK] = (uint8_t)(own ? 0 : wheel);
    if (other)
        song.sel = trk_index(t) ? 0u : 1u;
    trk_note_on(t, 57 - t->p[P_TRANS], 100);
    for (f = 0; f < N; f += CTL) {
        if (mid_id && f == N / 2)
            t->p[mid_id] = mid_v;
        track_render(t, o, CTL);
        for (i = 0; i < CTL; i++)
            x[f + i] = o[i];
    }
    wheel = 0;
    mid_id = 0;
}
static double difat(const int32_t *x, const int32_t *y, uint32_t at, uint32_t len)   /* as dif, over a stretch */
{
    double d = 0, s = 0;
    uint32_t i;
    for (i = at; i < at + len; i++)
        d += ((double)x[i] - y[i]) * ((double)x[i] - y[i]), s += (double)x[i] * x[i];
    return sqrt(d / (s + 1));
}
static double rms(const int32_t *x)
{
    double q = 0;
    uint32_t i;
    for (i = N / 4; i < N; i++)
        q += (double)x[i] * x[i];
    return sqrt(q / (N - N / 4));
}
static double dif(const int32_t *x, const int32_t *y)   /* how far apart, against the first's level */
{
    double q = 0;
    uint32_t i;
    for (i = N / 4; i < N; i++)
        q += ((double)x[i] - y[i]) * ((double)x[i] - y[i]);
    return sqrt(q / (N - N / 4)) / (rms(x) + 1.0);
}
static uint32_t ups(const int32_t *x)                   /* upward crossings of 0 */
{
    uint32_t i, n = 0;
    for (i = N / 4 + 1; i < N; i++)
        n += x[i - 1] < 0 && x[i] >= 0;
    return n;
}
static int same(const int32_t *x, const int32_t *y) { return !memcmp(x, y, sizeof A); }

static void mixer(void)
{
    static const set_t S0[] = {END}, A127[] = {{P_X12, 0}, END}, A0[] = {{P_X12, 127}, END}, A60[] = {{P_X12, 67}, END};   /* (kept as 127 - level) */
    static const set_t NZ[] = {{P_X12, 127}, {P_X2, 100}, END}, F12[] = {{P_X13, 12}, END};
    static const set_t CP[] = {{P_E6, 127}, {P_ED_FLT, -40}, {P_X10, 127}, {P_E7, 100}, END}, CP40[] = {{P_E6, 127}, {P_ED_FLT, -40}, {P_X10, 127}, {P_E7, 100}, {P_X17, 40}, END};
    static const set_t C0[] = {{P_E6, 0}, {P_ED_FLT, 40}, {P_X10, 127}, END}, C0D[] = {{P_E6, 0}, {P_ED_FLT, 40}, {P_X10, 127}, {P_X17, 80}, END};
    static const set_t CM[] = {{P_E6, 60}, END}, CMX[] = {{P_E6, 60}, {P_X17, 30}, END}, CMY[] = {{P_E6, 60}, {P_X17, 70}, END};
    double r0, r;
    play(A, S0), play(B, S0);
    r0 = rms(A);
    CHK(same(A, B) && r0 > 500, "the same sound twice: the same samples (rms %.0f)", r0);
    play(B, A127);
    CHK(same(A, B), "A's level 127: the sound of 2.6");
    { static const set_t Z[] = {{P_X2, 0}, {P_X3, 0}, {P_X4, 0}, {P_X5, 0}, {P_X6, 0}, {P_X7, 0}, {P_X12, 0}, {P_X13, 0}, {P_X14, 0},
                                {P_X15, 0}, {P_X16, 0}, {P_X17, 0}, {P_X18, 0}, {P_X19, 0}, {P_X20, 0}, {P_X21, 0}, {P_X22, 0}, {P_X23, 0}, END};
      play(B, Z);
      CHK(same(A, B), "every place 2.6 had not at 0 (a 2.6 editor's 96 values, a file of before): the sound of 2.6, A full"); }
    play(B, A0), r = rms(B);
    CHK(r < 2.0, "A's level 0, B and NOISE at 0: silence (rms %.2f)", r);
    play(B, A60), r = rms(B);
    CHK(r > r0 * 0.1 && r < r0 * 0.8, "A's level 60: lower (rms %.0f of %.0f)", r, r0);
    play(B, NZ), r = rms(B);
    CHK(r > 200, "NOISE 100 with A at 0: noise (rms %.0f)", r);
    play(B, F12);
    CHK(ups(B) > ups(A) * 19 / 10 && ups(B) < ups(A) * 21 / 10, "A's FREQUENCY 12: an octave up (%u crossings, %u)", (unsigned)ups(B), (unsigned)ups(A));
    play(A, CP), play(B, CP40);
    CHK(!same(A, B) && dif(A, B) > 0.002, "CUTOFF's 40 steps over its 127: another sound (%.4f apart)", dif(A, B));
    play(A, C0), play(B, C0D);
    CHK(!same(A, B) && rms(B) < rms(A), "its 40 steps under its 0 (the Yei Edition's 0.7.4): darker (rms %.0f, %.0f)", rms(A), rms(B));
    play(A, CM), play(B, CMX), play(C, CMY);
    CHK(same(A, B) && same(A, C), "the steps away from the knob's ends: nothing");
}
static void lfo(void)
{
    static const set_t PLAIN[] = {{P_LD_FLT, 40}, END}, NOLFO[] = {END}, NONE[] = {{P_LD_FLT, 40}, {P_X14, 0x30}, END};
    static const set_t SQ[] = {{P_LD_FLT, 40}, {P_X14, 0x34}, END}, TRI[] = {{P_LD_FLT, 40}, {P_X14, 0x32}, END};
    static const set_t LTRI[] = {{P_LD_FLT, 40}, {P_LWAVE, 1}, END};
    play(A, NOLFO), play(B, PLAIN);
    CHK(dif(A, B) > 0.05, "LFO > FILTER 40: heard (%.3f apart from none)", dif(A, B));
    play(C, NONE);
    CHK(same(A, C), "SHAPE with no switch lit: no LFO");
    play(C, SQ);
    CHK(dif(B, C) > 0.05 && dif(A, C) > 0.05, "SHAPE's SQUARE: another wave than the sound's own (%.3f apart)", dif(B, C));
    play(B, TRI), play(C, LTRI);
    CHK(same(B, C), "SHAPE's TRI alone: the LFO's triangle");
}
static void wheelmod(void)
{
    static const set_t NOLFO[] = {END}, PLAIN[] = {{P_LD_FLT, 40}, END}, WF[] = {{P_LD_FLT, 40}, {P_X16, 8 | 4}, END};
    static const set_t WP[] = {{P_LD_FLT, 40}, {P_X16, 8 | 1}, END}, WN[] = {{P_LD_FLT, 40}, {P_X16, 8 | 4}, {P_X15, 100}, END};
    static const set_t W0[] = {{P_LD_FLT, 40}, {P_X16, 8}, END};
    static const set_t OFFMIX[] = {{P_LD_FLT, 40}, {P_X15, 100}, END};
    static const set_t AM0[] = {{P_LD_AMP, 60}, {P_X16, 8 | 4}, END}, AM100[] = {{P_LD_AMP, 60}, {P_X16, 8 | 4}, {P_X15, 100}, END};
    play(A, NOLFO), play(B, PLAIN);
    play(C, WF);
    CHK(same(A, C), "WHEEL-MOD on, the wheel down: no LFO to the filter");
    play(C, OFFMIX);
    CHK(same(B, C), "SOURCE MIX with WHEEL-MOD off: nothing");
    for (own = 0; own <= BOARD_SMK37; own++) {
    wheel = 127, play(C, WF);
    CHK(same(B, C), "WHEEL-MOD's FILTER lit, the wheel up: the LFO to the filter as without WHEEL-MOD, and no vibrato");
    wheel = 127, play(C, NOLFO);
    CHK(!same(A, C), "(without WHEEL-MOD the wheel is the vibrato)");
    wheel = 127, play(D27, W0);
    CHK(same(D27, C), "its last destination turned off: the wheel is the vibrato again, the LFO none");
    wheel = 64, play(C, WF);
    CHK(dif(A, C) > 0.02 && dif(B, C) > 0.02, "the wheel half up: between the two (%.3f, %.3f)", dif(A, C), dif(B, C));
    wheel = 127, play(C, WP);
    CHK(same(A, C), "FILTER not lit: the wheel brings nothing to it");
    wheel = 127, play(C, WN);
    CHK(dif(B, C) > 0.05 && dif(A, C) > 0.05, "SOURCE MIX 100: noise moves the filter (%.3f from the LFO's)", dif(B, C));
    }
    own = 0, other = 1, wheel = 127, play(C, WF);
    CHK(same(B, C), "the part's CC 1, a part not selected: heard too");
#if BOARD_SMK37
    own = 1, wheel = 127, play(C, WF);
    CHK(same(A, C), "the keyboard's own wheel: the part selected only");
#endif
    own = other = 0, song.sel = 0;
    play(A, AM0), play(B, AM100);                       /* (QA S27-07) the wheel at 0 */
    CHK(same(A, B), "WHEEL-MOD on, the wheel at 0, LFO > AMP: SOURCE MIX's noise is not in the volume (%.4f apart)", dif(A, B));
}
static void vib(void)
{
    static const set_t NOLFO[] = {{P_E3, 100}, {P_E2, 0}, END}, V[] = {{P_E3, 100}, {P_E2, 0}, {P_LD_PIT, 30}, END};
    static const set_t VA[] = {{P_E3, 100}, {P_E2, 0}, {P_LD_PIT, 30}, {P_X3, 32}, END};
    static const set_t VAB[] = {{P_E3, 100}, {P_E2, 0}, {P_LD_PIT, 30}, {P_X3, 96}, END};
    static const set_t KB[] = {{P_E3, 100}, {P_E2, 0}, {P_X12, 127}, END}, KB1[] = {{P_E3, 100}, {P_E2, 0}, {P_X12, 127}, {P_X13, 64}, END};
    play(A, NOLFO), play(B, V), play(C, VA);
    CHK(dif(A, B) > 0.05 && dif(A, C) > 0.05 && dif(B, C) > 0.05, "the vibrato kept off A: on B alone (%.3f from none, %.3f from both)",
        dif(A, C), dif(B, C));
    play(C, VAB);
    CHK(dif(A, C) < 0.001, "off A and off B: none (%.4f)", dif(A, C));
    play(A, KB), play(B, KB1);
    CHK(ups(A) > 30 && ups(B) > ups(A) * 113 / 100 && ups(B) < ups(A) * 125 / 100,
        "B's KEYBOARD the other way: B at middle C whatever the key (%u crossings, %u by the key)", (unsigned)ups(B), (unsigned)ups(A));
}
/* the switches as groups (shared/engines/je_pro_sw.h): a sound of before made the original's kind by its first switch
 * plays as it did (the route ALL apart: the original has no such thing); a group set to what it shows changes nothing; the cutoff as one dial */
static void sw_new(int16_t *p) { pro_sw_new(p); }
static void sw_same(int16_t *p)
{
    const char *old;
    uint32_t g;
    for (g = 0; g < PRO_SW_N; g++)
        if (g != PRO_SW_WMFREQ && g != PRO_SW_WMREST && g != PRO_SW_REL && (g != PRO_SW_FKBD || p[P_X1] != 1) &&
            (g != PRO_SW_LFO || p[P_LWAVE] == 1))          /* (the triangle: the lamps' SAW and SQUARE go one way, yei074()) */
            polymod_swv(p, g, polymod_swv(p, g, -1, &old), &old);
}
static void sw_cut(int16_t *p) { const char *o; polymod_swv(p, PRO_CUTALL - P_SW0, polymod_swv(p, PRO_CUTALL - P_SW0, -1, &o), &o); }
static void sw_lo(int16_t *p)
{
    const char *o;
    uint32_t m = (uint32_t)polymod_swv(p, PRO_SW_BMODE, -1, &o);
    polymod_swv(p, PRO_SW_BMODE, (int32_t)(m ^ 1u), &o);
    polymod_swv(p, PRO_SW_BMODE, (int32_t)m, &o);
}
/* (after 2.7) no part holds a sound of the kind of before: the factory ones are the original's kind as they are, and
 * one that a song or the web app brings is made it where the part takes it (engines.c) */
static void loaded(void)
{
    uint32_t i, bad = 0;
    track_t *t = &trk[0];
    host_tracks_init();
    for (i = 0; i < ENG_POLYMOD.npresets; i++) {
        host_preset(t, ENGI_POLYMOD, i);
        bad += !(t->p[P_X5] & 8) || ((t->p[P_E1] & 3) == 3 && t->p[P_E3]);
    }
    CHK(!bad, "every factory sound: the original's kind (%u not)", bad);
    host_preset(t, ENGI_POLYMOD, 4);
    t->p[P_X5] = 0, t->p[P_X6] = 0, t->p[P_E4] = 44, t->p[P_E5] = 3, t->p[P_E1] = 3, t->p[P_E3] = 60;
    fm6_track_loaded(t);
    CHK(t->p[P_X5] == 10 && t->p[P_X6] == 44 && !t->p[P_E4] && !t->p[P_E3], "one of before into a part: the original's kind (%d %d %d %d)",
        t->p[P_X5], t->p[P_X6], t->p[P_E4], t->p[P_E3]);
}
/* (2.8, QA S28-01) an oscillator with none of its waves lit is not heard: with POLY MOD's old kind gone (PRO_NO_ROUT) the
 * engine read the kind as a constant and lost the two marks beside it (PRO_PMDST's bits 4 and 5) */
static void unlit(void)
{
    static const set_t on[] = {{P_X5, 8}, END}, offa[] = {{P_X5, 8 | 16}, END}, off[] = {{P_X5, 8 | 16 | 32}, END};
    uint32_t i, n0 = 0, n1 = 0, n2 = 0;
    play(A, on), play(B, offa), play(C, off);
    for (i = 0; i < N; i++)
        n0 += A[i] != 0, n1 += B[i] != A[i], n2 += C[i] != 0;
    CHK(n0 > N / 2 && n1 > N / 2 && !n2, "no wave lit: A's alone changes the sound (%u of %u samples), A's and B's is silence (%u samples not 0; lit: %u)", n1, (unsigned)N, n2, n0);
}
static void switches(void)
{
    uint32_t rt, wb, bad = 0, bad2 = 0, bad3 = 0;
    for (rt = 0; rt < 5u; rt++)                         /* (ALL apart: je_pro_sw.h) */
        for (wb = 0; wb < 4u; wb++) {
            const set_t s[] = {{P_E5, (int16_t)rt}, {P_E4, 70}, {P_E3, 60}, {P_E1, (int16_t)wb}, {P_E0, (int16_t)(rt & 3u)}, {P_E2, 7},
                               {P_LD_FLT, 30}, {P_LWAVE, (int16_t)(1 + rt % 3u)}, {P_X5, 0}, END};
            /* (after 2.7: this build plays no sound of before, PRO_NO_ROUT; that the one made from it has the same
             * samples: tests/shared_pro_test.c, with the engine whole. Here the made one against itself) */
            after = sw_new, play(A, s);
            bad += !trk[0].p[P_X5] || (rt != 2u && wb == 3u && trk[0].p[P_E3]);
            after = sw_same, play(B, s);
            bad2 += !same(A, B);
            after = sw_lo, play(B, s);
            bad3 += !same(A, B);
        }
    CHK(!bad, "a sound of before made the original's kind: marked, LO FREQ's B out of the mixer (%u of 20 not)", bad);
    CHK(!bad2, "every group set to what it shows: the same samples (%u of 20 differ)", bad2);
    CHK(!bad3, "LO FREQ on and off again: the same samples (%u of 20 differ)", bad3);
    { const set_t s[] = {{P_E6, 127}, {P_X17, 10}, END}, s0[] = {{P_E6, 0}, {P_X17, 50}, END};
      int16_t p[P_NALL];
      const char *o;
      play(A, s); after = sw_cut, play(B, s);
      play(C, s0); after = sw_cut, play(D27, s0);
      CHK(same(A, B) && same(C, D27), "the cutoff's dial set to what it shows, over 127 and under 0: the same samples");
      memset(p, 0, sizeof p);
      polymod_swv(p, PRO_CUTALL - P_SW0, 0, &o);
      CHK(p[P_E6] == 0 && p[P_X17] == 80 && polymod_swv(p, PRO_CUTALL - P_SW0, -1, &o) == 0, "the dial at 0: CUTOFF 0 and 40 steps under (%d, %d)", p[P_E6], p[P_X17]);
      polymod_swv(p, PRO_CUTALL - P_SW0, 40, &o);
      CHK(p[P_E6] == 0 && p[P_X17] == 0, "at 40: the value's 0, no steps (%d, %d)", p[P_E6], p[P_X17]);
      polymod_swv(p, PRO_CUTALL - P_SW0, 207, &o);
      CHK(p[P_E6] == 127 && p[P_X17] == 40 && polymod_swv(p, PRO_CUTALL - P_SW0, -1, &o) == 207, "at 207: 127 and 40 over (%d, %d)", p[P_E6], p[P_X17]); }
}
/* (the Yei Edition's 0.7.3) ENV AMOUNT and CUTOFF past 10 turned while a note sounds: a glide, not a step. The block
 * after the turn is still nearly the sound it was; later it is the other sound; a silent part takes the knob at once */
static void glides(void)
{
    static const set_t S[] = {{P_E6, 60}, {P_E7, 90}, {P_X10, 127}, {P_ED_FLT, 0}, END};
    static const set_t S2[] = {{P_E6, 127}, {P_ED_FLT, -40}, {P_X10, 127}, {P_E7, 100}, END};
    int32_t g, last = 0, n, mono = 1, most = 0;
    int16_t p[P_NALL];
    double d0, d1;
    play(A, S);
    mid_id = P_ED_FLT, mid_v = 127, play(B, S);
    d0 = difat(A, B, N / 2, CTL), d1 = difat(A, B, N - 4 * CTL, 4 * CTL);
    CHK(same(A, B) == 0 && d1 > 0.2 && d0 < d1 / 3, "ENV AMOUNT 0 to 10 in a note: the next block near what it was (%.4f), the end another sound (%.2f)", d0, d1);
    play(A, S2);
    mid_id = P_X17, mid_v = 40, play(B, S2);
    d0 = difat(A, B, N / 2, CTL), d1 = difat(A, B, N - 4 * CTL, 4 * CTL);
    CHK(d1 > 0.05 && d0 < d1 / 3, "CUTOFF past 10 in a note: the same (%.4f, %.2f)", d0, d1);
    memset(p, 0, sizeof p);
    lnp_pro_block(1, p, 0);
    p[P_ED_FLT] = 127, p[P_E6] = 127, p[P_X17] = 40;
    lnp_pro_block(1, p, 0);
    CHK(lnp_pro_g[1][0] == 127 << 8 && lnp_pro_g[1][1] == 40 << 8, "a silent part: at the knobs at once (%d, %d)", lnp_pro_g[1][0], lnp_pro_g[1][1]);
    lnp_pro_block(1, p, 1);                             /* (its first block sounding: still as loaded) */
    p[P_ED_FLT] = 0;
    for (n = 0, last = 127 << 8; n < 400 && lnp_pro_g[1][0]; n++) {
        lnp_pro_block(1, p, 1);
        g = last - lnp_pro_g[1][0], mono &= g > 0, most = g > most ? g : most, last = lnp_pro_g[1][0];
    }
    CHK(mono && most <= (127 << 8) / 32 + 1 && n > 40 && n < 400, "sounding, 10 to 0: down every block, a 32nd of what is left at most, there in %d blocks (most %d)", n, most);
    p[P_ED_FLT] = 1;
    for (n = 0; n < 400 && lnp_pro_g[1][0] != 256; n++)
        lnp_pro_block(1, p, 1);
    CHK(n > 40 && n < 56, "one step of the knob: a ramp of about 50 blocks (%d)", n);
}
/* (the Yei Edition's 0.7.4 and 0.7.5) the filter's ATTACK past 127 on its knob, and the LFO's lamps SAW and SQUARE up
 * from the note only */
static void yei074(void)
{
    static const set_t S0[] = {{P_E6, 30}, {P_E7, 40}, {P_ED_FLT, 63}, {P_X8, 127}, {P_X10, 127}, END};
    static const set_t S1[] = {{P_E6, 30}, {P_E7, 40}, {P_ED_FLT, 63}, {P_X8, 127}, {P_X10, 127}, {P_X18, 27}, END};
    static const set_t S2[] = {{P_E6, 30}, {P_E7, 40}, {P_ED_FLT, 63}, {P_X8, 100}, {P_X10, 127}, {P_X18, 27}, END};
    static const set_t S3[] = {{P_E6, 30}, {P_E7, 40}, {P_ED_FLT, 63}, {P_X8, 100}, {P_X10, 127}, END};
    int16_t p[P_NALL];
    const char *o;
    int32_t lo[3], hi[3], w, x, k0, k1, n0, n1, f;
    uint32_t ph, i;
    double e0, e1;
    track_t *t = &trk[0];
    memset(p, 0, sizeof p);
    polymod_swv(p, PRO_FATKD - P_SW0, 140, &o);
    x = polymod_swv(p, PRO_FATKD - P_SW0, -1, &o);
    CHK(p[P_X8] == 127 && p[P_X18] == 13 && x == 140, "the ATTACK knob at 140: the value at 127 and 13 steps more (%d, %d; shown %d)", p[P_X8], p[P_X18], x);
    polymod_swv(p, PRO_FATKD - P_SW0, 100, &o);
    CHK(p[P_X8] == 100 && p[P_X18] == 0 && polymod_swv(p, PRO_FATKD - P_SW0, -1, &o) == 100, "back to 100: no steps kept (%d, %d)", p[P_X8], p[P_X18]);
    play(A, S0), play(B, S1);
    for (e0 = e1 = 0, i = 0; i < N; i++)
        e0 += (double)A[i] * A[i], e1 += (double)B[i] * B[i];
    CHK(!same(A, B) && e1 < e0, "27 steps past 127: a slower attack, the filter opens less in the same time (%.0f, %.0f)", sqrt(e0 / N), sqrt(e1 / N));
    play(A, S3), play(B, S2);
    CHK(same(A, B), "the steps under an ATTACK that is not at 127: nothing");
    p[P_X8] = 127, p[P_X18] = 0;                        /* the rise a block: 16 times slower over 16 blocks, the table 39 back */
    for (k0 = 0, i = 0; i < 16u; i++)
        lnp_pro_block(2, p, 0), k0 += (int32_t)lnp_pro_fak(p, 2);
    p[P_X18] = 27;
    for (k1 = 0, n1 = 0, i = 0; i < 16u; i++)
        lnp_pro_block(2, p, 0), f = (int32_t)lnp_pro_fak(p, 2), k1 += f, n1 += f != 0;
    n0 = (int32_t)(1u + ((ENV_EXP[115] * 21u) >> 6));
    CHK(n1 == 1 && k1 == n0 && k1 < k0 / 4, "at 154: one block in 16 moves, by the table's 115 (%d of 16, %d against %d; 127's sum %d)", n1, k1, n0, k0);
    {   /* (the Yei's reading of its own count: one for all the parts, a second J-PRO part stopped the first's attack)
         * two parts a block each, in turn: each has its one block in 16 */
        int32_t m[2] = {0, 0};
        for (i = 0; i < 64u; i++)
            lnp_pro_block(i & 1u, p, 0), m[i & 1u] += lnp_pro_fak(p, i & 1u) != 0;
        CHK(m[0] == 2 && m[1] == 2, "two J-PRO parts, the attack past 127: each moves one block in 16 (%d and %d of 32)", m[0], m[1]);
    }
    {   /* (2.7: eight voices, the Yei Edition five) POLY holds eight notes, UNISON stacks eight */
        track_t *tt = &trk[0];
        int32_t o[CTL];
        uint32_t j, na, md;
        for (md = 0; md < 2u; md++) {
            host_tracks_init();
            memset(tt->v, 0, sizeof tt->v);
            host_preset(tt, ENGI_POLYMOD, 4);
            song.sel = 0;
            tt->p[P_VOICE] = (int16_t)(md ? V_UNISON : V_POLY);
            for (j = 0; j < (md ? 1u : 8u); j++)
                trk_note_on(tt, 48 + j * 3, 100);
            track_render(tt, o, CTL);
            for (na = 0, j = 0; j < NVOICE; j++)
                na += tt->v[j].active && tt->v[j].gate;
            CHK(na == NVOICE, "%s: every voice held (%u)", md ? "UNISON, a note" : "POLY, eight notes", na);
        }
    }
    {   /* (after 2.7) the original's laws, a sound's own mark (P_X19's bit 0): one code with the Yei Edition
         * (shared/engines/je_pro_laws.h). Without the mark every time is the table's own, as in 2.7 */
        int16_t q[sizeof t->p / sizeof t->p[0]];
        uint32_t d, bad = 0, mv = 0;
        int32_t fe0, fe1;
        memset(q, 0, sizeof q);
        for (d = 0; d < 128u; d++) {
            q[P_DEC] = q[P_REL] = (int16_t)d;
            bad += lnp_pro_envk(q, P_DEC, 2, 0) != ENV_EXP[d] || lnp_pro_envk(q, P_REL, 2, 1) != ENV_EXP[d];
        }
        CHK(!bad, "no mark: DECAY and RELEASE by the table, every value (%u differ)", bad);
        q[P_X19] = 1;
        for (bad = 0, d = 0; d < 128u; d++) {
            uint32_t ix = d * 165u / 127u, k;
            q[P_DEC] = (int16_t)d;
            for (mv = 0, i = 0; i < 16u; i++)
                lnp_pro_block(2, q, 0), k = lnp_pro_envk(q, P_DEC, 2, 0), mv += k != 0,
                bad += k != 0 && k != (ix <= 127u ? ENV_EXP[ix] : ENV_EXP[ix - 38u]);
            bad += mv != (ix <= 127u ? 16u : 1u);
        }
        CHK(!bad, "the mark: the original's times, the knob's top a third 16 times slower, one block in 16 (%u differ)", bad);
        q[P_DEC] = 127;
        {
            uint32_t m[2] = {0, 0};
            for (i = 0; i < 64u; i++)
                lnp_pro_block(i & 1u, q, 0), m[i & 1u] += lnp_pro_envk(q, P_DEC, i & 1u, 0) != 0;
            CHK(m[0] == 2 && m[1] == 2, "the mark, two J-PRO parts: each has its one block in 16 (%u and %u of 32)", m[0], m[1]);
        }
        fe0 = (int32_t)(((int64_t)32767 * 1280) >> 15), fe1 = JE_PRO_FENV(32767, 1280);
        CHK(fe1 > fe0 && PRO_BPW(q) == ((q[P_E1] & 3) == 0 || (q[P_X3] & 2) ? JE_PRO_BPW_SAW : JE_PRO_BPW) && PRO_WFULL(q) && PRO_BFILT(q) == JE_PRO_BFILT_AUDIO,
            "the mark: the filter envelope reaches further (%d over %d), the pulse goes all the way, B's own reach", fe1, fe0);
        /* the RELEASE switch off: RELEASE never past the table's 40, DECAY untouched; with the laws, by their scale */
        q[P_X19] = 2;
        for (bad = 0, d = 0; d < 128u; d++) {
            q[P_DEC] = q[P_REL] = (int16_t)d;
            bad += lnp_pro_envk(q, P_REL, 2, 1) != ENV_EXP[d < 40u ? d : 40u] || lnp_pro_envk(q, P_DEC, 2, 0) != ENV_EXP[d];
        }
        CHK(!bad, "RELEASE off: the short one, the table's 40 at the most; DECAY as it was (%u differ)", bad);
        q[P_X19] = 3;
        for (bad = 0, d = 0; d < 128u; d++) {
            uint32_t ix = d * 165u / 127u;
            q[P_REL] = (int16_t)d;
            bad += lnp_pro_envk(q, P_REL, 2, 1) != ENV_EXP[ix < 40u ? ix : 40u];
        }
        CHK(!bad, "RELEASE off with the original's laws: the short one on their scale (%u differ)", bad);
        {   /* heard: a note let go, the tail a second later */
            static const set_t SR[] = {{P_REL, 110}, {P_X11, 110}, {P_SUS, 127}, END};
            double e[2];
            uint32_t z;
            for (z = 0; z < 2u; z++) {
                track_t *tt = &trk[0];
                int32_t o[CTL];
                uint32_t ff, j;
                play(A, SR);
                tt->p[P_X19] = (int16_t)(z ? 2 : 0);
                trk_note_off(tt, 57 - tt->p[P_TRANS]);
                for (e[z] = 0, ff = 0; ff < 48000u; ff += CTL) {
                    track_render(tt, o, CTL);
                    if (ff >= 24000u)
                        for (j = 0; j < CTL; j++)
                            e[z] += (double)o[j] * o[j];
                }
            }
            CHK(e[0] > 1e6 && e[1] < e[0] / 100, "RELEASE at 110: the tail rings half a second on; the switch off, gone (%.0f, %.0f)", e[0], e[1]);
        }
        q[P_X19] = 0;
        CHK(!PRO_WFULL(q) && PRO_BPW(q) == 142 && PRO_BFILT(q) == 99 && PRO_LORATE(q, 40) == (uint32_t)(40 * 40 / 4 + 1) * 24348u,
            "no mark: the pulse, B's reach and LO FREQ's rate of 2.7");
    }
    memset(t->p, 0, sizeof t->p);
    t->engine = ENGI_POLYMOD;
    for (w = 0; w < 3; w++) {
        t->p[P_X14] = (int16_t)(0x30 | 1 << w);
        for (lo[w] = 1 << 30, hi[w] = -(1 << 30), ph = 0, i = 0; i < 4096u; i++, ph += 1u << 20)
            x = lfo_wave(t, ph), lo[w] = x < lo[w] ? x : lo[w], hi[w] = x > hi[w] ? x : hi[w];
    }
    CHK(lo[0] == 0 && hi[0] > 65000 && lo[2] == 0 && hi[2] == 65534, "the lamps' SAW and SQUARE: from the note up only (%d .. %d, %d .. %d)", lo[0], hi[0], lo[2], hi[2]);
    CHK(lo[1] < -32000 && hi[1] > 32000 && lo[1] + hi[1] < 300 && lo[1] + hi[1] > -300, "the TRIANGLE: about the centre (%d .. %d)", lo[1], hi[1]);
    t->p[P_X14] = 0, t->p[P_LWAVE] = 2;
    for (x = 0, ph = 0, i = 0; i < 4096u; i++, ph += 1u << 20)
        w = lfo_wave(t, ph), x = w < x ? w : x;
    CHK(x < -32000, "a sound of before, LFO > WAVE's saw: both ways, as it was (%d)", x);
}
/* (QA S27-06) a noise generator a part: part 2's noise is the same whether part 1 plays noise beside it or not, and
 * part 1's is the sequence it always was (seed 22222, a draw a sample) */
static void noises(void)
{
    static int32_t X[2][N];
    int32_t o[CTL];
    uint32_t r, k, f, i, s = 22222u;
    for (r = 0; r < 2u; r++) {
        host_tracks_init();
        memset(pro_rngs, 0, sizeof pro_rngs);
        for (k = 0; k < 2u; k++) {
            track_t *t = &trk[k];
            memset(t->v, 0, sizeof t->v);
            host_preset(t, ENGI_POLYMOD, 4);
            t->p[P_AMODE] = 0, t->p[P_X5] = 8, t->p[P_X2] = 100, t->p[P_X12] = 127, t->p[P_E6] = 127;
            if (k >= r)
                trk_note_on(t, 57 - t->p[P_TRANS], 100);
        }
        for (f = 0; f < N; f += CTL) {
            for (k = 0; k < 2u; k++) {
                track_render(&trk[k], o, CTL);
                for (i = 0; i < CTL && k; i++)
                    X[r][f + i] = o[i];
            }
        }
        if (!r)
            for (i = 0; i < N; i++)
                s = s * 1664525u + 1013904223u;
        if (!r)
            CHK((pro_rngs[0] ^ 22222u) == s && pro_rngs[1] && rms(X[0]) > 200, "part 1's noise: seed 22222, a draw a sample, as it was (rms %.0f)", rms(X[0]));
    }
    CHK(same(X[0], X[1]), "part 2's noise with and without part 1's beside it: the same samples (%.4f apart)", dif(X[0], X[1]));
}
static uint32_t rs = 2727u;
static uint32_t rnd(uint32_t n) { return ((rs = rs * 1664525u + 1013904223u) >> 12) % n; }
static void bounded(void)
{
    uint32_t i, j, k, bad = 0;
    int32_t pk = 0;
    for (i = 0; i < 300u; i++) {
        set_t s[40];
        for (j = 0, k = 0; j < NPX; j++) {
            const param_desc_t *d = eng_x(ENGINES[ENGI_POLYMOD], j);
            if (d->label[0] != '-')
                s[k].id = (uint8_t)(P_X0 + j), s[k++].v = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
        }
        for (j = 0; j < 8u; j++) {
            const param_desc_t *d = &ENGINES[ENGI_POLYMOD]->edit[j];
            s[k].id = (uint8_t)(P_E0 + j), s[k++].v = (int16_t)(d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
        }
        s[k].id = P_LD_PIT, s[k++].v = (int16_t)rnd(64);
        s[k].id = P_LD_FLT, s[k++].v = (int16_t)rnd(64);
        s[k].id = P_LD_SHP, s[k++].v = (int16_t)rnd(64);
        s[k].id = 0xFF;
        wheel = (int32_t)rnd(128);
        play(A, s);
        for (j = 0; j < N; j++) {
            int32_t a = A[j] < 0 ? -A[j] : A[j];
            pk = a > pk ? a : pk;
        }
        bad += pk > 400000;
    }
    CHK(!bad && pk > 1000, "300 sounds, every new value at random: bounded (peak %d)", pk);
}
int main(void)
{
    mixer();
    lfo();
    wheelmod();
    vib();
    switches();
    unlit();
    glides();
    yei074();
    noises();
    bounded();
    loaded();
    printf(fails ? "pro27: %d FAILED\n" : "pro27: passed\n", fails);
    return fails != 0;
}
