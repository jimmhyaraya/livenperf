/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: the effects' switches and tails (fx.c, je_106_chorus.h), measured on the real mix (the Yei build):
 *   4 the J-106 chorus rings out after the last voice, nothing of it is left for the next note; a synth change, the
 *     FLANGER's feedback too;  8 DRIVE 0 <-> 1 and any jump of it;  9 the delay's line holds a loud chord;
 *   10 INSERT CHORUS / FLANGER coming in over a sounding note, their DEPTH turned under it;  11 REV TYPE fades the old reverb out;
 *   12 DLY TYPE fades the echoes out, no block clears the 64 K line;  13 SPEAKER EQ changed;  and the overflows (B): with UBSan.
 * A click: the largest second difference |x[n] - 2 x[n-1] + x[n-2]| of the output around the change against the sound's
 * own (the larger of the settled stretches before and after it). VERBOSE=1: every case; BENCH=1: host ns a block.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_fx_test tests/yei_fx_test.c -lm */
#define JR_HOST 1                 /* (the Yei build: core.h YEI) */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdarg.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails, verbose;
static void chk(int ok, const char *f, ...)
{
    char m[256];
    va_list a;
    va_start(a, f);
    vsnprintf(m, sizeof m, f, a);
    va_end(a);
    printf("yei fx: %-118s %s\n", m, ok ? "ok" : "FAIL");
    fails += !ok;
}

/* ---- the output, recorded ---- */
#define RMAX (6u * FS)
static int32_t rl[RMAX], rr[RMAX];
static uint32_t rn;
static void run(uint32_t nb)
{
    int32_t o[2 * CTL];
    uint32_t i;
    while (nb--) {
        mix_block(o, CTL);
        for (i = 0; i < CTL && rn < RMAX; i++, rn++)
            rl[rn] = o[2 * i], rr[rn] = o[2 * i + 1];
    }
}
#define MS(m) ((uint32_t)((m) * (FS / 1000.0) / CTL) + 1u)          /* ms -> blocks */
static int32_t d2(uint32_t a, uint32_t b)                          /* the largest second difference in [a, b) */
{
    int32_t m = 0, v;
    uint32_t i;
    for (i = a < 2u ? 2u : a; i < b && i < rn; i++) {
        v = abs(rl[i] - 2 * rl[i - 1] + rl[i - 2]);
        m = v > m ? v : m;
        v = abs(rr[i] - 2 * rr[i - 1] + rr[i - 2]);
        m = v > m ? v : m;
    }
    return m;
}
static double rms(uint32_t a, uint32_t b)
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b && i < rn; i++)
        s += (double)rl[i] * rl[i] + (double)rr[i] * rr[i];
    return sqrt(s / (2.0 * (b - a)));
}
static double db(double x) { return 20 * log10(x < 1e-3 ? 1e-3 : x); }

static int busy(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[0].v[i].active)
            return 1;
    return 0;
}
static void quiet(uint32_t nb)                                     /* every key up, the voices out, nb blocks more */
{
    uint32_t i;
    for (i = 0; i < 128u; i++)
        trk_note_off(&trk[0], i);
    for (i = 0; i < 40000u && busy(); i++)
        rn = 0, run(1);
    while (nb--)
        rn = 0, run(1);
}
/* part 1 on engine e's preset pi, the sends and DRIVE off, everything silent */
static void fresh(uint32_t e, uint32_t pi)
{
    uint32_t i;
    track_t *t = &trk[0];
    trk[0].p[P_REL] = 0;
    quiet(0);
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);                                  /* (as voice.c engine_block: another engine's slots) */
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = 0;
    if (e != ENGI_JUNO)
        t->p[P_CHOR] = 0;
    for (i = 0; i < 200u; i++)
        rn = 0, run(1);
    rn = 0;
}
static const struct { const char *n; uint32_t e; uint8_t pi[3], note; } SY[] = {
    {"J-106", ENGI_JUNO, {0, 3, 40}, 45}, {"J-MINI", ENGI_LADDER, {0, 12, 5}, 45}, {"J-PRO", ENGI_POLYMOD, {0, 7, 23}, 45},
    {"J-FISA", ENGI_WHEEL, {5, 8, 12}, 57}, {"J-C80", ENGI_DUAL, {0, 5, 8}, 57}, {"J-CZ1", ENGI_PHASE, {0, 6, 14}, 57},
    {"J-B3", ENGI_TONE, {3, 7, 23}, 57}, {"J-8", ENGI_JU8, {0, 9, 33}, 45}, {"J-DX7", ENGI_FM6, {0, 10, 20}, 57},
    {"J-OBX", ENGI_OBX, {0, 7, 12}, 45},
};
#define NSY (sizeof SY / sizeof SY[0])

/* a held note on synth s, param id a -> b: the worst ratio of the event's d2 to the sound's own over the presets */
static int jump_eq = -1, eq_a;                                      /* SPEAKER EQ eq_a -> jump_eq instead of a parameter */
static int jump_ty;                                                 /* the INSERT under a turn of its own knobs */
static double jump(uint32_t s, uint32_t id, int a, int b, int32_t *ev, int32_t *own, uint32_t *wp)
{
    double w = 0;
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        uint32_t t0;
        int32_t o, x, e;
        fresh(SY[s].e, SY[s].pi[k]);
        trk[0].p[P_SUS] = 127;
        if (id != P_DIST) {
            trk[0].p[P_IA] = 40, trk[0].p[P_IB] = 96, trk[0].p[P_IC] = 64, trk[0].p[P_IMIX] = 127;
            trk[0].p[P_ITYPE] = (int16_t)jump_ty;
        }
        trk[0].p[id] = (int16_t)a;
        if (jump_eq >= 0)
            fx_lowcut = (uint8_t)eq_a;
        trk_note_on(&trk[0], SY[s].note, 110);
        run(MS(400));
        rn = 0;
        run(MS(100));
        t0 = rn;
        trk[0].p[id] = (int16_t)b;
        if (jump_eq >= 0)
            fx_lowcut = (uint8_t)jump_eq;
        run(MS(150));
        o = d2(0, t0);
        x = d2(t0 + FS * 3 / 100, rn);                              /* (settled again: 30 ms on) */
        o = x > o ? x : o;
        o = o < 48 ? 48 : o;                                        /* (-57 dBFS: under it nothing is a click) */
        e = d2(t0, t0 + FS * 3 / 100);
        if (verbose)
            printf("   %-6s preset %2u param %u %d -> %d: d2 %d, own %d (x%.2f)\n", SY[s].n, SY[s].pi[k], id, a, b, e, o,
                   (double)e / o);
        if ((double)e / o > w)
            w = (double)e / o, *ev = e, *own = o, *wp = SY[s].pi[k];
    }
    return w;
}
static void jumps(const char *what, uint32_t id, int a, int b, double max)
{
    double w = 0, r;
    int32_t ev = 0, own = 0, e, o;
    uint32_t s, ws = 0, wp = 0, p;
    for (s = 0; s < NSY; s++) {
        r = jump(s, id, a, b, &e, &o, &p);
        if (r > w)
            w = r, ws = s, wp = p, ev = e, own = o;
    }
    chk(w <= max, "%s: worst d2 %d against the sound's own %d (x%.2f), %s %u", what, ev, own, w, SY[ws].n, wp);
}

/* a preset change under a sounding note: DRIVE, the INSERT and its values, J-106's chorus, all at once between two blocks */
static void set_fx(int dist, int ty, int a, int b, int c, int cho)
{
    int16_t *p = trk[0].p;
    p[P_DIST] = (int16_t)dist, p[P_ITYPE] = (int16_t)ty, p[P_IA] = (int16_t)a, p[P_IB] = (int16_t)b, p[P_IC] = (int16_t)c;
    p[P_IMIX] = 127;
    if (trk[0].engine == ENGI_JUNO)
        p[P_CHOR] = (int16_t)cho;
}
static void t_all(void)
{
    static const int16_t FXS[5][6] = {{0, 0, 40, 96, 64, 0}, {90, IT_CHORUS, 40, 96, 40, 2}, {0, IT_FLANGER, 30, 100, 90, 1},
                                      {40, IT_PHASER, 50, 90, 80, 3}, {127, IT_SOFT, 20, 100, 104, 0}};
    uint32_t s, a, b, n = 0, ws = 0, wa = 0, wb = 0;
    double w = 0;
    int32_t we = 0, wo = 0, dry[5];
    for (s = 0; s < NSY; s++) {
        for (a = 0; a < 5u; a++) {                                  /* (between two INSERTs the sound is dry a moment: its own) */
            fresh(SY[s].e, SY[s].pi[0]);
            trk[0].p[P_SUS] = 127;
            set_fx(FXS[a][0], 0, 0, 0, 0, FXS[a][5]);
            trk_note_on(&trk[0], SY[s].note, 110);
            run(MS(400));
            rn = 0;
            run(MS(100));
            dry[a] = d2(0, rn);
        }
        for (a = 0; a < 5u; a++)
            for (b = 0; b < 5u; b++) {
                uint32_t t0;
                int32_t o, x, e;
                if (a == b)
                    continue;
                fresh(SY[s].e, SY[s].pi[0]);
                trk[0].p[P_SUS] = 127;
                set_fx(FXS[a][0], FXS[a][1], FXS[a][2], FXS[a][3], FXS[a][4], FXS[a][5]);
                trk_note_on(&trk[0], SY[s].note, 110);
                run(MS(400));
                rn = 0;
                run(MS(100));
                t0 = rn;
                set_fx(FXS[b][0], FXS[b][1], FXS[b][2], FXS[b][3], FXS[b][4], FXS[b][5]);
                run(MS(150));
                o = d2(0, t0);
                x = d2(t0 + FS * 3 / 100, rn);
                o = x > o ? x : o;
                o = dry[a] > o ? dry[a] : o;
                o = dry[b] > o ? dry[b] : o;
                o = o < 48 ? 48 : o;
                e = d2(t0, t0 + FS * 3 / 100);
                n++;
                if (verbose)
                    printf("   %-6s FX %u -> %u: d2 %d, own %d (x%.2f)\n", SY[s].n, a, b, e, o, (double)e / o);
                if ((double)e / o > w)
                    w = (double)e / o, we = e, wo = o, ws = s, wa = a, wb = b;
            }
    }
    chk(w <= 1.75, "8 10 DRIVE, INSERT, its values and the chorus at once (%u changes): worst d2 %d against %d (x%.2f), %s %u -> %u", n, we, wo, w,
        SY[ws].n, wa, wb);
}

/* ------------------------------------------------------------------ 4 --- */
static void t_chorus(void)
{
    uint32_t pi, n = 0, bad = 0, wp = 0, k, i;
    double w = 0;
    int32_t we = 0, wo = 0, pk, g;
    /* the last key up on every J-106 preset with its chorus: the end of the voice and the chorus's last 6 ms */
    for (pi = 0; pi < ENGINES[ENGI_JUNO]->npresets; pi++) {
        uint32_t t0;
        int32_t e, o;
        fresh(ENGI_JUNO, pi);
        if (!trk[0].p[P_CHOR])
            trk[0].p[P_CHOR] = 2;
        trk[0].p[P_REL] = 12;                                       /* (short: the voice ends soon after the key) */
        trk_note_on(&trk[0], 60, 110);
        run(MS(250));
        rn = 0;
        run(MS(40));
        t0 = rn;
        trk_note_off(&trk[0], 60);
        for (i = 0; i < 2000u && busy(); i++) {
            rn = rn > RMAX - 100u ? t0 : rn;
            run(1);
        }
        k = rn;                                                     /* the voice is over here */
        run(MS(30));
        o = d2(k > CTL * 12u ? k - CTL * 12u : 0, k - 4);           /* the release itself: the 8 ms before */
        o = o < 48 ? 48 : o;
        e = d2(k - 4, rn);
        n++;
        bad += e > 2 * o;
        if ((double)e / o > w)
            w = (double)e / o, we = e, wo = o, wp = pi;
    }
    chk(!bad, "4 J-106 chorus, the voice ends (%u presets): %u cut the tail, worst d2 %d against %d before (x%.1f), preset %u", n,
        bad, we, wo, w, wp);
    /* the line after it: a note whose attack is very slow: what sounds in its first 8 ms is the old sound */
    pk = 0;
    for (k = 0; k < 2u; k++) {
        fresh(ENGI_JUNO, 0);
        trk[0].p[P_CHOR] = 2;
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], 48 + 5 * i, 110);
        run(MS(300));
        if (k) {                                                    /* to J-MINI and back, the keys down: the switch's fade */
            host_preset_req(&trk[0], ENGI_LADDER, 0);
            run(MS(20));
            quiet(400);
            host_preset_req(&trk[0], ENGI_JUNO, 0);
            trk[0].p[P_CHOR] = 2;
            run(MS(20));
        } else {
            panic_req |= 1u;                                        /* CC 120 */
            load_req |= 1u;
            run(MS(20));
        }
        trk[0].p[P_REL] = 0;
        quiet(1400);
        trk[0].p[P_DLY] = trk[0].p[P_REV] = 0;
        trk[0].p[P_ATK] = 127;
        trk[0].p[P_E3] = 0;
        rn = 0;
        trk_note_on(&trk[0], 60, 20);
        run(MS(7));
        for (i = 0; i < rn; i++) {
            g = abs(rl[i]) > abs(rr[i]) ? abs(rl[i]) : abs(rr[i]);
            pk = g > pk ? g : pk;
        }
    }
    chk(pk <= 40, "4 nothing of the old sound in the next note's first 7 ms (1 s later; also by J-MINI and back): peak %d", pk);
    /* the synth changes under a held chord: the chorus's sound goes with the voices' fade, no step after it */
    w = 0;
    for (k = 0; k < 12u; k++) {                                     /* (6 on: DRIVE, the FLANGER and SPREAD too) */
        int32_t e, o;
        fresh(ENGI_JUNO, k % 6u * 11u);
        if (k >= 6u)
            set_fx(k & 1u ? 60 : 0, IT_FLANGER, 30, 90, 110, 0), trk[0].p[P_SPRD] = (int16_t)(k & 1u ? 0 : 64);
        trk[0].p[P_CHOR] = (int16_t)(k < 6u || k & 1u ? 2 : 0);
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], 48 + 5 * i, 110);
        run(MS(300));
        rn = 0;
        run(MS(60));
        o = d2(0, rn);
        i = rn;
        trk[0].eng_req = ENGI_LADDER;                               /* (the values as they are: the switch alone) */
        run(MS(20));
        e = d2(i, rn);
        o = o < 48 ? 48 : o;
        if ((double)e / o > w)
            w = (double)e / o, we = e, wo = o, wp = k;
    }
    chk(w <= 2.0, "4 J-106 with chorus -> another synth, a chord held: worst d2 %d against its own %d (x%.1f), case %u", we, wo, w, wp);
    /* the INSERT's FLANGER, FDBK 127: its feedback rings out too (it was cut 46 ms after the last voice) */
    {
        double before, after;
        uint32_t t0;
        fresh(ENGI_LADDER, 0);
        trk[0].p[P_ITYPE] = IT_FLANGER, trk[0].p[P_IA] = 0, trk[0].p[P_IB] = 127, trk[0].p[P_IC] = 127, trk[0].p[P_IMIX] = 127;
        trk[0].p[P_REL] = 0;
        trk[0].p[P_SUS] = 127;
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], 48 + 5 * i, 110);
        ins[0].ph = 0x80000000u;
        run(MS(500));
        ins[0].ph = 0x7F000000u;                                    /* (the sweep at its longest delay: the longest ring) */
        run(MS(10));
        for (i = 0; i < 4u; i++)
            trk_note_off(&trk[0], 48 + 5 * i);
        while (busy())
            run(1);
        rn = 0;
        run(MS(200));
        t0 = 62u * CTL;                                             /* just before the old end, just after it */
        before = rms(t0 - 8u * CTL, t0);
        after = rms(t0 + 2u * CTL, t0 + 10u * CTL);
        chk(db(after) > db(before) - 9 || before < 6, "4 INSERT FLANGER, FDBK 127: its ring 45 ms after the last voice %.1f dB, 8 ms later %.1f dB, d2 %d",
            db(before), db(after), d2(t0, t0 + 10u * CTL));
    }
}

/* the end of a sound through DRIVE and the INSERT: nothing steps after the last voice, whatever they still hold */
static void t_tails(void)
{
    static const int16_t FXS[6][5] = {{127, 0, 0, 0, 0}, {40, 0, 0, 0, 0}, {127, IT_CHORUS, 40, 96, 40}, {0, IT_FLANGER, 10, 120, 127},
                                      {60, IT_PHASER, 50, 90, 127}, {90, IT_FUZZ, 90, 60, 112}};
    uint32_t s, a, i, k, n = 0, ws = 0, wa = 0;
    double w = 0;
    int32_t we = 0, wo = 0, e, o;
    for (s = 0; s < NSY; s++)
        for (a = 0; a < 6u; a++) {
            fresh(SY[s].e, SY[s].pi[a % 3u]);
            set_fx(FXS[a][0], FXS[a][1], FXS[a][2], FXS[a][3], FXS[a][4], 0);
            trk[0].p[P_SPRD] = (int16_t)(a & 1u ? 60 : 0);
            trk[0].p[P_REL] = 20;
            trk_note_on(&trk[0], SY[s].note, 110);
            run(MS(400));
            trk_note_off(&trk[0], SY[s].note);
            for (i = 0; i < 3000u && busy(); i++) {
                rn = rn > RMAX / 2u ? 0 : rn;
                run(1);
            }
            k = rn;
            run(MS(400));
            o = d2(k > 400u ? k - 400u : 0, k + 400u);              /* (8 ms each side of the last voice's end) */
            o = o < 48 ? 48 : o;
            e = d2(k + 400u, rn);
            n++;
            if ((double)e / o > w)
                w = (double)e / o, we = e, wo = o, ws = s, wa = a;
        }
    chk(w <= 1.2, "4 DRIVE and INSERT, the last 400 ms after the voice (%u): worst d2 %d against %d around its end (x%.2f), %s FX %u", n, we,
        wo, w, SY[ws].n, wa);
}
/* the first note after a preset change: the same whatever LEVEL and PAN the sound before had (LIVEnPERF 2.4's bug: it
 * began at the old LEVEL and slid to the new one). The preset asked for GAP blocks after the last voice's end. Each run
 * in a process of its own: the noise and the free phases as they were. What the part gives the mix (the master's limiter
 * may still be letting go of the old sound), from the block where the new sound has landed */
static void t_first(void)
{
    static const uint16_t GAP[] = {0, 1, 3, 8, 30, 400};
    uint32_t a, b, g, d, q, i, n = 0, bad = 0, wa = 0, wb = 0, wg = 0;
    double w = 0;
    int32_t (*o)[2u * 60u * CTL] = mmap(0, 2u * sizeof *o, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    fflush(stdout);
    for (a = 0; a < NSY; a++)
        for (b = 0; b < NSY; b++)
            for (g = 0; g < 6u; g++) {
                int32_t mx = 1, e = 0;
                d = (a + b + g) & 1u ? 60 : 0;                      /* (DRIVE in the old sound, or none) */
                for (q = 0; q < 2u; q++) {
                    track_t *t = &trk[0];
                    pid_t c = fork();
                    if (c) {
                        waitpid(c, 0, 0);
                        continue;
                    }
                    fresh(SY[a].e, SY[a].pi[0]);
                    t->p[P_REL] = 10;
                    t->p[P_DIST] = (int16_t)d;
                    t->p[P_LEVEL] = q ? 30 : 110;
                    t->p[P_PAN] = q ? -60 : 40;
                    run(20);
                    trk_note_on(t, 48, 110);
                    run(MS(60));
                    quiet(GAP[g]);
                    host_preset_req(t, SY[b].e, SY[b].pi[1]);
                    yei_preset_x(t->p, SY[b].e, SY[b].pi[1]);
                    t->p[P_DLY] = t->p[P_REV] = t->p[P_CHOR] = t->p[P_PAN] = 0;
                    t->p[P_LEVEL] = 80;
                    load_req |= 1u;
                    run(1);
                    trk_note_on(t, 52, 110);
                    do
                        rn = 0, run(1);
                    while (t->xf_on);
                    for (i = 0; i < 60u; i++) {
                        memcpy(&o[q][2u * i * CTL], mix_l, CTL * 4u);
                        memcpy(&o[q][(2u * i + 1u) * CTL], mix_r, CTL * 4u);
                        run(1);
                    }
                    _exit(0);
                }
                for (i = 0; i < 2u * 60u * CTL; i++) {
                    int32_t x = abs(o[0][i]), y = abs(o[0][i] - o[1][i]);
                    mx = x > mx ? x : mx;
                    e = y > e ? y : e;
                }
                n++;
                bad += e * 50 > mx;
                if ((double)e / mx > w)
                    w = (double)e / mx, wa = a, wb = b, wg = g;
            }
    munmap(o, 2u * sizeof *o);
    chk(!bad && n, "LEVEL / PAN before a preset change in its first note (%u pairs, %u off): at most %.1f%% of it, %s -> %s, %u blocks", n, bad,
        100 * w, SY[wa].n, SY[wb].n, GAP[wg]);
}

/* ------------------------------------------------------------------ 9 --- */
#define NSIN (4u * FS)
static int32_t s_in[NSIN], s_out[NSIN], s_ref[NSIN];
static void dly_reset(uint32_t ty, int tm)
{
    int32_t z[CTL] = {0}, w[CTL];
    uint32_t i;
    song.g[G_JDTYPE] = (int16_t)ty;
    song.g[G_JDTIME] = (int16_t)tm;
    for (i = 0; i < 40u * FS / CTL; i++) {                          /* (the type and time reached, the lines empty) */
        memset(w, 0, sizeof w);
        jr_delay(z, w, CTL);
    }
    memset(dly_buf, 0, sizeof dly_buf);
#if YEI_TAPE
    memset(jd.ph, 0, sizeof jd.ph);
    jd.in = jd.in1 = jd.lp = jd.hp = jd.y = jd.slp = jd.shp = jd.sy = 0;
#else
    memset(jd.lp, 0, sizeof jd.lp);
    jd.ph = 0;
#endif
}
static void dly_render(uint32_t ty, double a, int32_t *out)
{
    uint32_t i, j;
    dly_reset(ty, 30);
    for (i = 0; i < NSIN; i++) {
        double t = i / (double)FS, e = t < 0.5 ? 1 : 0;
        s_in[i] = (int32_t)(a * e * (sin(2 * M_PI * 220 * t) + sin(2 * M_PI * 277.2 * t) + sin(2 * M_PI * 329.6 * t) + sin(2 * M_PI * 440 * t)) / 4);
        out[i] = 0;
    }
    for (i = 0; i + CTL <= NSIN; i += CTL) {
        int32_t w[CTL] = {0};
        jr_delay(s_in + i, w, CTL);
        for (j = 0; j < CTL; j++)
            out[i + j] = w[j];
    }
}
#define DLY_SIDE(i) (jdly_on && (jdly_side[i] < -2 || jdly_side[i] > 2))
#if YEI_TAPE
/* ST: the middle is the mono type's sample for sample (left and right summed: nothing cancels), and there is a side */
static void tape_stereo(uint32_t ty)
{
    uint32_t i, j, bad = 0, sided = 0;
    double l = 0, r = 0, m = 0;
    dly_render(ty, 8000, s_ref);
    dly_reset(ty + 4u, 30);
    for (i = 0; i + CTL <= NSIN; i += CTL) {
        int32_t w[CTL] = {0};
        jr_delay(s_in + i, w, CTL);
        for (j = 0; j < CTL; j++) {
            int32_t z = jdly_on ? jdly_side[j] : 0;
            bad += w[j] != s_ref[i + j];
            sided += z != 0;
            l += (double)(w[j] + z) * (w[j] + z), r += (double)(w[j] - z) * (w[j] - z), m += (double)w[j] * w[j];
        }
    }
    chk(!bad && sided, "9   %s: its middle is the mono's (%u samples off); left %+.1f dB, right %+.1f dB of it", N_JDTYPE[ty + 4u], bad,
        10 * log10(l / m), 10 * log10(r / m));
}
/* INTENSITY: 0 each head once, the factory's dies away, 127 goes on alone and its level holds */
static void tape_intensity(void)
{
    static const uint8_t I[3] = {0, 60, 127};
    uint32_t ty, k, b, i;
    chk(GP[G_JDINT].def == 60 && GP[G_JDINT].max == 127, "9 INTENSITY: 60 of 127 from the factory");
    for (ty = 0; ty < 8u; ty++) {
        double e[3][2] = {{0}};
        int32_t pk = 0;
        for (k = 0; k < 3u; k++) {
            dly_reset(ty, 30);
            song.g[G_JDINT] = I[k];
            trk[0].p[P_DLY] = 100;
            for (b = 0; b < 60u * FS / CTL; b++) {
                int32_t w[CTL] = {0}, in[CTL];
                double t = b * (double)CTL / FS;
                for (i = 0; i < CTL; i++)
                    in[i] = t > 1 && t < 1.05 ? (int32_t)((rand() & 65535) - 32768) : 0;
                jr_delay(in, w, CTL);
                for (i = 0; i < CTL; i++) {
                    int32_t z = abs(w[i]) + abs(jdly_on ? jdly_side[i] : 0);
                    pk = z > pk ? z : pk;
                    if (t > 1.25 && t < 2)
                        e[k][0] += (double)z * z;
                    if (t > 50)
                        e[k][1] += (double)z * z;
                }
            }
        }
        chk(e[0][1] == 0 && e[1][1] == 0 && e[0][0] < e[1][0] && e[1][0] < e[2][0] && e[2][1] > 0 && pk < 60000,
            "9   %s: 0 and 60 end in silence, 127 goes on: %.0f rms after 50 s, its peak %d", N_JDTYPE[ty], sqrt(e[2][1] / (10 * FS)), pk);
    }
    /* it goes on by itself: LEVEL to 0 silences it at once and for good, with no click */
    for (ty = 0; ty < 8u; ty++) {
        int32_t late = 0, back = 0, d1 = 0, d0 = 0, l = 0, before = 0;
        dly_reset(ty, 30);
        song.g[G_JDINT] = 127, trk[0].p[P_DLY] = 100;
        for (b = 0; b < 40u * FS / CTL; b++) {
            int32_t w[CTL] = {0}, in[CTL];
            double t = b * (double)CTL / FS;
            if (t > 10)
                trk[0].p[P_DLY] = t < 30 ? 0 : 100;
            for (i = 0; i < CTL; i++)
                in[i] = t < 0.05 ? (int32_t)((rand() & 65535) - 32768) : 0;
            jr_delay(in, w, CTL);
            for (i = 0; i < CTL; i++) {
                int32_t z = w[i] + (jdly_on ? jdly_side[i] : 0), e = abs(z - l);
                l = z;
                if (t > 8 && t < 10)
                    before = abs(z) > before ? abs(z) : before, d0 = e > d0 ? e : d0;
                if (t >= 10 && t < 10.1)
                    d1 = e > d1 ? e : d1;
                if (t > 10.1 && t < 30)
                    late = abs(z) > late ? abs(z) : late;
                if (t > 30)
                    back = abs(z) > back ? abs(z) : back;
            }
        }
        chk(before > 300 && late == 0 && back == 0 && d1 <= d0 * 3 / 2, "9   %s going on by itself (peak %d), LEVEL to 0: %d after 0.1 s, %d once up again; the largest step %d (its own %d)",
            N_JDTYPE[ty], before, late, back, d1, d0);
    }
    trk[0].p[P_DLY] = 0;
    song.g[G_JDINT] = 60;
}
#endif
static void t_delay(void)
{
    const char *const *NM = N_JDTYPE;
    uint32_t ty, i, pi, clip = 0, pres = 0, h;
#if YEI_TAPE                                            /* the tape bends on purpose: a little, and more the louder */
    for (ty = 0; ty < 4u; ty++) {
        static const double A[3] = {1000, 8000, 48000};
        double r[3], e, p;
        uint32_t k;
        dly_render(ty, 250, s_ref);
        for (k = 0; k < 3u; k++) {
            dly_render(ty, A[k], s_out);
            for (i = 0, e = p = 0; i < NSIN; i++) {
                double q = s_ref[i] * A[k] / 250;
                e += (s_out[i] - q) * (s_out[i] - q), p += q * q;
            }
            r[k] = 10 * log10(e / p);
        }
        chk(r[0] < -30 && r[1] < -25 && r[1] > -60 && r[2] > r[1], "9 tape echo, heads %s: a 4-note chord's, off the quiet one's scaled: send 1000 %.1f dB, 8000 %.1f, 48000 %.1f",
            NM[ty], r[0], r[1], r[2]);
        tape_stereo(ty);
        for (i = 0, e = 0; i < NSIN; i++)
            e = fabs((double)s_out[i]) > e ? fabs((double)s_out[i]) : e;
        chk(e < 40000, "9   its peak at the loudest send: %.0f", e);
    }
    (void)h;
    tape_intensity();
#else
    /* the same chord 18 dB apart: the loud one's echo against the quiet one's, scaled: what is left is distortion */
    for (ty = 0; ty < 3u; ty++) {                                   /* (ANALOG saturates on purpose, in its loop) */
        double e = 0, p = 0;
        dly_render(ty, 6000, s_ref);
        dly_render(ty, 48000, s_out);
        for (i = 0; i < NSIN; i++) {
            double r = s_ref[i] * 8.0;
            e += (s_out[i] - r) * (s_out[i] - r);
            p += r * r;
        }
        chk(10 * log10(e / p) < -45, "9 delay %s: a 4-note chord's echo (send peak 48000): distortion %.1f dB", NM[ty], 10 * log10(e / p));
    }
    /* at the level up to where it was clean: the same echo, sample for sample (the hash of 0.6's) */
    for (ty = 0, h = 2166136261u; ty < 4u; ty++) {
        dly_render(ty, 8000, s_out);
        for (i = 0; i < NSIN; i++)
            h = (h ^ (uint32_t)s_out[i]) * 16777619u;
    }
    chk(h == 0xF3C32DA2u || getenv("HASH") != 0, "9 delay, sends up to 8000, the four types: bit for bit as before (hash %08x)", h);
#endif
    for (pi = 0; pi < 256u; pi += 2u) {                             /* J-106's presets, a chord of 4, their own delay */
        uint32_t c = 0;
        fresh(ENGI_JUNO, pi);
        song.g[G_JDTYPE] = 0, song.g[G_JDTIME] = 127;
        trk[0].p[P_DLY] = ENGINES[ENGI_JUNO]->presets[pi].fx[2] > 1 ? ENGINES[ENGI_JUNO]->presets[pi].fx[2] - 1 : 60;
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], (uint32_t)(48 + 4 * i), 110);
        run(MS(700));
        for (i = 0; i < DLY_N; i++)
            c += dly_buf[i] >= (YEI_TAPE ? 32768 : 32767) || dly_buf[i] <= (YEI_TAPE ? -32769 : -32767);
        clip += c;
        pres += c != 0;
    }
    chk(!clip, "9 J-106, 128 presets, a 4-note chord into the delay: %u of them clip its line (%u samples)", pres, clip);
}

/* ----------------------------------------------------------------- 11 --- */
static void t_reverb(void)
{
    static const char *const NM[7] = {"ROOM", "HALL", "SPRING", "PLATE", "CATHEDRAL", "AMBIENCE", "STUDIO"};
    static const uint8_t TG[7] = {0, 2, 1, 2, 2, 0, 0}, SZ[7] = {60, 85, 70, 50, 127, 28, 42}, DP[7] = {70, 60, 45, 20, 40, 85, 55};
    uint32_t a, k, i, held, m;
#define RT(r) (song.g[G_RTYPE] = TG[r], song.g[G_RSIZE] = SZ[r], song.g[G_RDAMP] = DP[r])
    for (held = 0; held < 2u; held++) {
        double w = held ? 0 : 1e9, w2 = 0;
        char wn[40] = "";
        for (k = 0; k < 12u; k++) {
            uint32_t from = k % 6u, to = from + 1u, t0;
            double x, y, r;
            if (k >= 6u)
                i = from, from = to, to = i;
            for (a = 0; a < 2u; a++) {                              /* 0: as it is; 1: the type turned at t0 */
                RT(from);
                fresh(ENGI_JUNO, 0);
                RT(from);
                trk[0].p[P_REV] = 110;
                trk[0].p[P_REL] = held ? 40 : 0;
                run(MS(80));
                for (i = 0; i < 4u; i++)
                    trk_note_on(&trk[0], 48 + 5 * i, 110);
                run(MS(700));
                if (!held) {
                    for (i = 0; i < 4u; i++)
                        trk_note_off(&trk[0], 48 + 5 * i);
                    run(MS(60));
                }
                rn = 0;
                run(MS(100));
                t0 = rn;
                if (a)
                    RT(to);
                run(MS(260));
                if (!a)
                    y = rms(t0 + FS / 200, t0 + FS / 66), x = 0;
            }
            if (TG[from] != TG[to] && !held) {                      /* the tail 5 .. 15 ms on, against the one untouched */
                r = db(rms(t0 + FS / 200, t0 + FS / 66)) - db(y);
                if (verbose)
                    printf("   %s -> %s: the tail 5..15 ms on %.1f dB, 100 ms on %.1f\n", NM[from], NM[to], r, db(rms(t0 + FS / 10, t0 + FS / 8)));
                if (r < w)
                    w = r, sprintf(wn, "%s -> %s", NM[from], NM[to]);
            } else if (held) {
                int32_t o = d2(0, t0), o2 = d2(t0 + FS / 5, rn), e = d2(t0, t0 + FS / 5);
                o = o2 > o ? o2 : o;
                r = (double)e / o;
                if (verbose)
                    printf("   %s -> %s held: d2 %d, own %d (x%.2f)\n", NM[from], NM[to], e, o, r);
                if (r > w)
                    w = r, sprintf(wn, "%s -> %s", NM[from], NM[to]);
            }
        }
        if (held)
            chk(w <= 1.5, "11 REV TYPE turned under a held chord, every step of the knob: worst d2 x%.2f its own (%s)", w, wn);
        else
            chk(w > -6, "11 REV TYPE to another model while the tail rings: 5 .. 15 ms on, %.1f dB at worst (%s)", w, wn);
    }
    /* the old tail is gone and the new model runs, whatever it held: from a line full of noise; the work per block */
    for (m = 0; m < 3u; m++) {
        int32_t z[CTL] = {0}, w[CTL], worst = 0;
        uint32_t b, was, left;
        song.g[G_RTYPE] = (int16_t)m, song.g[G_RSIZE] = 0, song.g[G_RDAMP] = 127;
        for (b = 0; b < 3000u; b++)
            fx_buses(z, z, z, w, CTL);
        song.g[G_RTYPE] = (int16_t)((m + 1u) % 3u);
        for (b = 0; b < 200u; b++) {
            was = left = 0;
            for (i = 0; i < sizeof rev_comb / sizeof rev_comb[0]; i++)
                rev_comb[i] = 40, was++;                            /* (a tail that never ends) */
            fx_buses(z, z, z, w, CTL);
            for (i = 0; i < sizeof rev_comb / sizeof rev_comb[0]; i++)
                left += rev_comb[i] == 0;
            worst = (int32_t)left > worst ? (int32_t)left : worst;
            if (fx.rtype != m)
                break;
        }
        chk(fx.rtype == (m + 1u) % 3u && worst <= 1200, "11 REV TYPE %u -> %u: done after %.0f ms, at most %d samples cleared in a block", m,
            (m + 1u) % 3u, (b + 1) * CTL * 1000.0 / FS, worst);
        song.g[G_RTYPE] = 0;
        for (b = 0; b < 3000u; b++)
            fx_buses(z, z, z, w, CTL);
    }
}

/* ----------------------------------------------------------------- 12 --- */
static void t_dlytype(void)
{
    const char *const *NM = N_JDTYPE;
    enum { DT = sizeof N_JDTYPE / sizeof N_JDTYPE[0] - 1u };
    uint32_t k, i, t0, stale = 0;
    double w = 0, wt = 1e9;
    int32_t we = 0, wo = 0, worst = 0;
    char wn[40] = "", wtn[40] = "";
    for (k = 0; k < 2u * DT; k++) {
        uint32_t from = k < DT ? k : 2u * DT - k, to = k < DT ? k + 1u : 2u * DT - 1u - k;
        double y = 0, r;
        int32_t e, o, o2;
        uint32_t a;
        for (a = 0; a < 2u; a++) {
            fresh(ENGI_JUNO, 0);
            song.g[G_JDTYPE] = (int16_t)from, song.g[G_JDTIME] = 30;
            for (i = 0; i < 1500u; i++)
                rn = 0, run(1);
            trk[0].p[P_DLY] = 110, trk[0].p[P_REL] = 0;
            for (i = 0; i < 3u; i++)
                trk_note_on(&trk[0], 45 + 7 * i, 110);
            run(MS(400));
            for (i = 0; i < 3u; i++)
                trk_note_off(&trk[0], 45 + 7 * i);
            run(MS(15));
            rn = 0;
            run(MS(30));                                            /* (the echo of the chord sounds) */
            t0 = rn;
            if (a)
                song.g[G_JDTYPE] = (int16_t)to;
            run(MS(300));
            if (!a)
                y = rms(t0 + FS / 500, t0 + FS / 125);
        }
        r = db(rms(t0 + FS / 500, t0 + FS / 125)) - db(y);
        o = d2(0, t0);
        e = d2(t0, rn);
        o = o < 48 ? 48 : o;
        if (verbose)
            printf("   %s -> %s: d2 %d, own %d (x%.2f), the echo 2..8 ms on %.1f dB, 60..100 ms on %.1f dB\n", NM[from], NM[to], e, o,
                   (double)e / o, r, db(rms(t0 + FS * 6 / 100, t0 + FS / 10)));
        if ((double)e / o > w)
            w = (double)e / o, we = e, wo = o, sprintf(wn, "%s -> %s", NM[from], NM[to]);
        if (r < wt)
            wt = r, sprintf(wtn, "%s -> %s", NM[from], NM[to]);
    }
    chk(w <= 1.5, "12 DLY TYPE while the echo sounds: worst d2 %d against its own %d (x%.2f), %s", we, wo, w, wn);
    chk(wt > (YEI_TAPE ? -10 : -4), "12   and the echo ducks, it is not cut: 2 .. 8 ms on %.1f dB at worst (%s)", wt, wtn);
    /* the lines hold garbage: none of it is heard after the change, and no block writes more than a few K */
    for (k = 0; k < 4u; k++) {
        int32_t z[CTL] = {0}, wt_[CTL];
        uint32_t b, c, to = (k + 1u) % 4u;
        static int16_t was[DLY_N];
        dly_reset(k, 127);
        for (i = 0; i < DLY_N; i++)
            dly_buf[i] = (int16_t)(i & 1u ? 9000 : -9000 + (int)(i % 777u));
        song.g[G_JDTYPE] = (int16_t)to;
        for (b = 0; b < 4000u; b++) {
            if (b < 200u)
                memcpy(was, dly_buf, sizeof was);
            memset(wt_, 0, sizeof wt_);
            jr_delay(z, wt_, CTL);
            if (b < 200u) {
                for (i = c = 0; i < DLY_N; i++)
                    c += was[i] != dly_buf[i];
                worst = (int32_t)c > worst ? (int32_t)c : worst;
            }
            if (b > MS(50))
                for (i = 0; i < CTL; i++)
                    stale += wt_[i] < -2 || wt_[i] > 2 || DLY_SIDE(i);
        }
    }
    chk(worst <= 4096, "12 DLY TYPE: at most %d samples of the line written in one block", worst);
    if (!YEI_TAPE)                                      /* (one tape: its echoes go on under the other heads) */
        chk(!stale, "12   nothing of the old lines heard in the new type (3 s): %u samples", stale);
}

/* ------------------------------------------------------------------ B --- */
static void t_overflow(void)                                        /* (what counts here: UBSan, the san build) */
{
    static int32_t big[CTL], z[CTL], w[CTL];
    uint32_t b, i, m;
    int32_t pk = 0, a = 0;
    dly_reset(3, 60);
    for (b = 0; b < 3000u; b++)                                     /* ANALOG's wobble: its phase wraps every 1.7 s */
        jr_delay(z, w, CTL);
    for (m = 0; m < 3u; m++) {
        song.g[G_RTYPE] = (int16_t)m, song.g[G_RSIZE] = 127, song.g[G_RDAMP] = 0;
        for (b = 0; b < 3000u; b++) {
            for (i = 0; i < CTL; i++)                               /* every part's REV send and REV THROW at the most */
                big[i] = (b * CTL + i) / 50u & 1u ? 2100000 : -2100000;
            fx_buses(z, z, b < 2000u ? big : z, w, CTL);
            for (i = 0; i < CTL; i++)
                pk = abs(w[i]) > pk ? abs(w[i]) : pk;
        }
        for (b = 0; b < 40000u; b++)
            fx_buses(z, z, z, w, CTL);
        for (i = 0; i < CTL; i++)
            a = abs(w[i]) > a ? abs(w[i]) : a;
    }
    chk(pk < 700000 && a <= 16, "B the reverb fed far past its range (every model): peak %d, %d left 29 s after", pk, a);
}

static double bench(void)                                           /* the median block, host ns */
{
    int32_t o[2 * CTL];
    double best = 1e30;
    uint32_t k, i;
    for (k = 0; k < 30u; k++) {
        double t0 = (double)now_ns();
        for (i = 0; i < 400u; i++)
            mix_block(o, CTL);
        t0 = ((double)now_ns() - t0) / 400;
        best = t0 < best ? t0 : best;
    }
    return best;
}

int main(void)
{
    verbose = getenv("VERBOSE") != 0;
    c8_apart = 0;                                       /* (J-C80 in tune: a beat is no jump) */
    host_tracks_init();
    fresh(ENGI_JUNO, 0);
    t_chorus();
    t_tails();
    t_first();
    jumps("8 DRIVE 0 -> 1", P_DIST, 0, 1, 1.5);
    jumps("8 DRIVE 1 -> 0", P_DIST, 1, 0, 1.5);
    jumps("8 DRIVE 0 -> 64", P_DIST, 0, 64, 1.5);
    jumps("8 DRIVE 64 -> 0", P_DIST, 64, 0, 1.5);
    jumps("8 DRIVE 0 -> 127", P_DIST, 0, 127, 1.5);
    jumps("8 DRIVE 127 -> 0", P_DIST, 127, 0, 1.5);
    jumps("8 DRIVE 10 -> 110", P_DIST, 10, 110, 1.5);
    jumps("8 DRIVE 110 -> 10", P_DIST, 110, 10, 1.5);
    t_delay();
    jumps("10 INSERT OFF -> CHOR", P_ITYPE, 0, IT_CHORUS, 1.75);
    jumps("10 INSERT OFF -> FLANG", P_ITYPE, 0, IT_FLANGER, 1.75);
    jumps("10 INSERT FLANG -> CHOR", P_ITYPE, IT_FLANGER, IT_CHORUS, 1.75);
    jumps("10 INSERT PHASR -> FLANG", P_ITYPE, IT_PHASER, IT_FLANGER, 1.75);
    jumps("10 INSERT CHOR -> OFF", P_ITYPE, IT_CHORUS, 0, 1.75);
    for (jump_ty = IT_FLANGER; jump_ty <= IT_CHORUS; jump_ty++) {   /* (the read point moved at once: a click a detent) */
        jumps(jump_ty == IT_FLANGER ? "10 FLANG DEPTH 96 -> 93" : "10 CHOR DEPTH 96 -> 93", P_IB, 96, 93, 1.75);
        jumps(jump_ty == IT_FLANGER ? "10 FLANG DEPTH 20 -> 120" : "10 CHOR DEPTH 20 -> 120", P_IB, 20, 120, 1.75);
    }
    jump_ty = 0;
    t_all();
    t_reverb();
    t_dlytype();
    for (eq_a = 0; eq_a < 3; eq_a++)
        for (jump_eq = 0; jump_eq < 3; jump_eq++)
            if (jump_eq != eq_a) {
                char m[40];
                snprintf(m, sizeof m, "13 SPEAKER EQ %d -> %d", eq_a, jump_eq);
                jumps(m, P_DIST, 0, 0, 1.75);
            }
    jump_eq = -1;
    fx_lowcut = 0;
    t_overflow();
    if (getenv("BENCH")) {
        uint32_t i;
        fresh(ENGI_LADDER, 0);
        printf("yei fx: BENCH ns a block: silent %.0f", bench());
        for (i = 0; i < 6u; i++)
            trk_note_on(&trk[0], 40 + 5 * i, 110);
        trk[0].p[P_SUS] = 127;
        printf(", 6 voices %.0f", bench());
        trk[0].p[P_DIST] = 60;
        printf(", + DRIVE %.0f", bench());
        trk[0].p[P_ITYPE] = IT_CHORUS;
        printf(", + CHOR %.0f", bench());
        trk[0].p[P_DLY] = trk[0].p[P_REV] = 80;
        printf(", + sends %.0f\n", bench());
    }
    printf("yei fx: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
