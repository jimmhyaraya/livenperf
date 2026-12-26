/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6: what the Auditor found in the four new engines (J-8, J-OBX, J-CZ1, J-DX7), each held to a number. The
 * engine alone (voice.c track_render, before the FX), but for the last two (the panel, MIDI and the mix):
 *   EQUAL    the same key played again from silence is as loud: J-8's and J-OBX's two oscillators start apart by rule, not by
 *            chance (J-8 Square Lead: 28 dB between equal notes)
 *   CUT      a J-CZ1 voice cut while it sounds ends at nothing (its DC blocker came after the fade: a thump)
 *   REPEAT   J-CZ1: line 2's own fade starting over goes up as a ramp, inside the engine too (no step for voice.c to hide)
 *   AMS      J-DX7: an operator with tremolo sounds, as deep as the formula says, and a held note does not end in its trough
 *   ENDS     J-DX7: a voice that ends leaves no DC step; one with L4 > 0 or R4 = 0 ends too, by its key and by ALL NOTES OFF
 *   ALG      J-DX7: ALGORITHM turned under a held note: no step
 *   LFO      J-8: the VCF's LFO MOD jumping (its pad): the cutoff goes there in milliseconds, not in a block
 *   ACCENT   a key's level grows evenly from velocity 100 to 127 (it jumped past 110: J-8 Warm Pad 12 dB)
 *   CC       CC 74 / 71 move the cutoff / resonance of J-8 and J-OBX; CC 74 J-DX7's brightness, 64 = the voice as it is
 *   FIRST    J-8: the first note after another preset, keys held through the load: its own cutoff at once
 *   SAVE     J-DX7: a voice sent over a preset and saved with BT comes back whole
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_eng_test tests/yei_eng_test.c -lm
 * STEP=n: every n-th preset (the sanitizers' run); VERBOSE=1: each preset over its limit */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"

static int fails, verbose;
static uint32_t step = 1;
#define CHK(ok, ...) do { printf("yei eng: "); printf(__VA_ARGS__); printf("  %s\n", (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)

/* ---- the engine alone ---- */
static track_t *const T = &trk[0];
#define MAXW (FS * 40)
static int32_t W[MAXW];
static uint32_t nw;
#define BMS(x) ((uint32_t)((x) * 44.1 / CTL))
static void put(uint32_t e, uint32_t pi)                /* preset pi of engine e as a load leaves it, silence, no history */
{
    uint32_t i;
    host_tracks_init();
    for (i = 0; i < NVOICE; i++)
        memset(&T->v[i], 0, sizeof T->v[i]);
    memset(vdc, 0, sizeof vdc);
    memset(vdc_r, 0, sizeof vdc_r);
    memset(eng_mem, 0, sizeof eng_mem);                 /* (the drifts and the LFO as at power-on: twice the same) */
    memset(eng_mem_owner, 0, sizeof eng_mem_owner);
    T->lfo_ph = T->lfo_rnd = 0;
    T->xf_on = 0;
    T->mw = 0;
    for (i = 0; i < P_E0; i++)
        if (!param_kept(i) || i == P_LEVEL)
            T->p[i] = TP[i].def;
    host_preset(T, e, pi);
    yei_preset_x(T->p, e, pi);
    nw = 0;
}
static void rb(uint32_t n)
{
    static int32_t b[CTL];
    uint32_t i;
    while (n--) {
        engine_block(T);
        track_render(T, b, CTL);
        for (i = 0; i < CTL; i++)
            if (nw < MAXW)
                W[nw++] = b[i];
    }
}
static uint32_t nact(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += T->v[i].active;
    return n;
}
static double lv(uint32_t a, uint32_t b)                /* dB of W[a .. b) */
{
    double s = 0;
    uint32_t i;
    for (i = a; i < b; i++)
        s += (double)W[i] * W[i];
    return b > a ? 20 * log10(sqrt(s / (b - a)) + 1) : 0;
}
static double d1(uint32_t a, uint32_t b)                /* the largest step between two samples */
{
    double m = 0;
    uint32_t i;
    for (i = a ? a : 1; i < b; i++) {
        double d = fabs((double)W[i] - W[i - 1]);
        m = d > m ? d : m;
    }
    return m;
}
static const char *pname(uint32_t e, uint32_t pi) { return ENGINES[e]->presets[pi].name; }

static void equal(uint32_t e, const char *syn, uint32_t n24, double lim)
{
    static const uint8_t KEY[3] = {36, 48, 60};
    uint32_t k, pi, j, bad = 0, n = 0;
    double w = 0;
    char wn[32] = "";
    for (k = 0; k < 3; k++)
        for (pi = 0; pi < ENGINES[e]->npresets; pi += step) {
            double mn = 1e9, mx = -1e9;
            put(e, pi);
            if (T->p[P_LWAVE] == 4)
                continue;                               /* (S&H: each note another by design) */
            if (T->p[P_REL] > 50)
                T->p[P_REL] = 50;
            if (e == ENGI_OBX && T->p[OBX_FREL] > 50)
                T->p[OBX_FREL] = 50;
            for (j = 0; j < n24; j++) {
                double r;
                uint32_t b;
                for (b = 0; b < 3000u && nact(); b++) {
                    nw = 0;
                    rb(1);
                }
                rb(5 + j % 7u * 9u);
                nw = 0;
                trk_note_on(T, KEY[k], 100);
                rb(BMS(300));
                r = lv(0, nw);
                trk_note_off(T, KEY[k]);
                rb(BMS(60));
                mn = r < mn ? r : mn;
                mx = r > mx ? r : mx;
            }
            n++;
            if (mx - mn > lim) {
                bad++;
                if (verbose)
                    printf("   %s %s key %u: %.1f dB\n", syn, pname(e, pi), KEY[k], mx - mn);
            }
            if (mx - mn > w) {
                w = mx - mn;
                snprintf(wn, sizeof wn, "%s", pname(e, pi));
            }
        }
    CHK(!bad, "EQUAL %s: %u notes of one key, the first 300 ms: %u of %u (presets x 3 keys) over %.1f dB, the widest %.1f (%s)", syn,
        n24, bad, n, lim, w, wn);
}

static void cut(void)
{
    uint32_t pi, q, bad = 0, n = 0;
    double w = 0;
    char wn[32] = "";
    for (pi = 0; pi < ENG_PHASE.npresets; pi += step, n++) {
        double st = 0, own = 0;
        for (q = 0; q < 6; q++) {
            uint32_t i;
            put(ENGI_PHASE, pi);
            rb(4);
            trk_note_on(T, 36, 100);
            rb(BMS(300) + q);
            own = d1(nw - 2205, nw);
            for (i = 0; i < NVOICE; i++)
                if (T->v[i].active)
                    voice_kill(&T->v[i]);
            for (i = 0; i < 20u && nact(); i++)
                rb(1);
            rb(1);
            i = nw - CTL;                               /* what was left when it stopped */
            st = fmax(st, fabs((double)W[i] - W[i - 1]));
        }
        bad += st > own * 0.25 + 100;
        if (st > w) {
            w = st;
            snprintf(wn, sizeof wn, "%s", pname(ENGI_PHASE, pi));
        }
    }
    CHK(!bad, "CUT J-CZ1: %u of %u presets end a cut voice with a step, the largest %.0f (%s)", bad, n, w, wn);
}

static void repeat(void)
{
    uint32_t pi, bad = 0, n = 0, q;
    double w = 0;
    char wn[32] = "";
    for (pi = 0; pi < ENG_PHASE.npresets; pi++) {
        double r = 0;
        put(ENGI_PHASE, pi);
        if (T->p[CZ_L2T] >= 127)
            continue;                                   /* (line 2 has no fade of its own) */
        n++;
        for (q = 0; q < 8; q++) {
            double own;
            uint32_t e, i;
            put(ENGI_PHASE, pi);
            T->p[P_VOICE] = V_POLY;
            rb(4);
            trk_note_on(T, 48, 100);
            rb(BMS(300) + q);
            own = d1(nw - 2205, nw);
            e = nw;
            trk_note_on(T, 48, 100);
            for (i = 0; i < NVOICE; i++)
                vdc[0][i].re = 0;                       /* (the engine's own output, without voice.c's joint) */
            rb(1);
            r = fmax(r, fabs((double)W[e] - W[e - 1]) / (own + 1));
        }
        bad += r > 1.5;
        if (r > w) {
            w = r;
            snprintf(wn, sizeof wn, "%s", pname(ENGI_PHASE, pi));
        }
    }
    CHK(!bad && n, "REPEAT J-CZ1: a held note played again: %u of %u presets with a line 2 fade step in the engine, the worst x%.1f its "
        "own (%s)", bad, n, w, wn);
}

/* ---- J-DX7: a voice of one's own (an init voice: one carrier) ---- */
static void own_voice(void (*f)(uint8_t *op, uint8_t *v))
{
    uint8_t v[FP_SIZE + 1u];
    put(ENGI_FM6, 0);
    fm6_unpack(FM6_INIT, v);
    f(v + 5 * FP_OP, v);
    fm6_set_patch(0, v);
    fm6_adopt(0);
    fm6_yei_own(0);
    T->p[P_ATK] = 0;
    T->p[P_DEC] = T->p[P_SUS] = T->p[P_REL] = 64;
    rb(4);
}
static int o_ams, o_lamd, o_l4, o_r4;
static void f_ams(uint8_t *op, uint8_t *v) { op[FP_AMS] = (uint8_t)o_ams; v[FP_LAMD] = (uint8_t)o_lamd; v[FP_LFS] = 35; v[FP_LFD] = 0; v[FP_LFW] = 0; }
static void f_eg(uint8_t *op, uint8_t *v) { (void)v; op[FP_L1 + 3] = (uint8_t)o_l4; op[FP_R1 + 3] = (uint8_t)o_r4; }
static void ams(void)
{
    double l[4], lo = 0, a, b;
    uint32_t held, i, on = 0, end;
    o_lamd = 0;
    for (o_ams = 0; o_ams < 4; o_ams++) {
        own_voice(f_ams);
        nw = 0;
        trk_note_on(T, 60, 100);
        rb(BMS(500));
        l[o_ams] = lv(2205, nw);
        if (o_ams)
            lo = fmin(lo, l[o_ams] - l[0]);
    }
    CHK(lo > -1.6 && lo < -0.5, "AMS J-DX7: AMS 1 2 3 with LAMD 0: %+.1f %+.1f %+.1f dB against AMS 0 (the formula's -1.1)", l[1] - l[0],
        l[2] - l[0], l[3] - l[0]);
    o_ams = 3;
    o_lamd = 60;
    own_voice(f_ams);
    nw = 0;
    trk_note_on(T, 60, 100);
    rb(BMS(1500));
    for (a = -1e9, b = 1e9, i = 4410; i + 441u < nw; i += 441u) {
        a = fmax(a, lv(i, i + 441u));
        b = fmin(b, lv(i, i + 441u));
    }
    CHK(a - b > 8 && a - b < 24, "AMS J-DX7: AMS 3 LAMD 60: the level swings %.1f dB", a - b);
    o_lamd = 99;
    own_voice(f_ams);
    trk_note_on(T, 60, 100);
    for (held = 0; held < BMS(3000) && nact(); held++)
        rb(1);
    nw = 0;
    rb(BMS(400));
    a = lv(0, nw);
    trk_note_off(T, 60);
    for (end = 0; end < BMS(3000) && nact(); end++)
        rb(1);
    CHK(held >= BMS(3000) && a > 40 && end < BMS(3000), "AMS J-DX7: AMS 3 LAMD 99, the key held: sounding after %.0f ms (%.0f dB), and it "
        "ends %.0f ms after its key", held * CTL / 44.1, a, end * CTL / 44.1);
}

static void ends(void)
{
    static const uint8_t KEY[3] = {36, 48, 60}, LR[][2] = {{0, 0}, {33, 33}, {33, 99}, {66, 0}, {99, 66}, {99, 0}};
    uint32_t pi, k, bad = 0, n = 0, i, all;
    double w = 0, t = 0;
    char wn[32] = "";
    for (pi = 0; pi < ENG_FM6.npresets; pi += step)
        for (k = 0; k < 3; k++, n++) {
            double s;
            put(ENGI_FM6, pi);
            rb(4);
            trk_note_on(T, KEY[k], 110);
            rb(BMS(250));
            trk_note_off(T, KEY[k]);
            for (i = 0; i < BMS(20000) && nact(); i++) {
                if (nw > MAXW / 2)
                    nw = 0;
                rb(1);
            }
            s = fabs((double)W[nw - CTL - 1]);          /* (its last block was silent: the sample before it) */
            bad += s > 64;
            if (s > w) {
                w = s;
                snprintf(wn, sizeof wn, "%s", pname(ENGI_FM6, pi));
            }
        }
    CHK(!bad, "ENDS J-DX7: %u of %u notes end on a DC step (over 64), the largest %.0f (%s)", bad, n, w, wn);
    for (all = 0; all < 2; all++) {
        uint32_t left = 0;
        for (k = 0, t = 0; k < sizeof LR / sizeof LR[0]; k++) {
            o_l4 = LR[k][0];
            o_r4 = LR[k][1];
            own_voice(f_eg);
            trk_note_on(T, 60, 100);
            rb(BMS(300));
            if (all)
                trk_all_off(T);
            else
                trk_note_off(T, 60);
            for (i = 0; i < BMS(20000) && nact(); i++) {
                nw = 0;
                rb(1);
            }
            left += nact();
            t = fmax(t, i * CTL / 44100.0);
        }
        CHK(!left, "ENDS J-DX7: L4 / R4 of a sent voice 0/0 33/33 33/99 66/0 99/66 99/0, %s: %u still sound after 20 s, the longest %.1f s",
            all ? "ALL NOTES OFF" : "the key up", left, t);
    }
}

static void alg(void)
{
    uint32_t pi, dir, bad = 0, n = 0;
    double w = 0;
    char wn[32] = "";
    for (pi = 0; pi < ENG_FM6.npresets; pi += step)
        for (dir = 0; dir < 4; dir++) {                 /* one up, one down, to 1, to 32 */
            static const int8_t D[4] = {1, -1, -32, 32};
            uint32_t e, b;
            double own, st = 0;
            int32_t a;
            put(ENGI_FM6, pi);
            T->p[P_SUS] = 100;
            rb(4);
            trk_note_on(T, 48, 100);
            rb(BMS(400));
            a = clamp(T->p[P_E0] + D[dir], 1, 32);
            if (a == T->p[P_E0] || lv(nw - 4410, nw) < 50)
                continue;
            e = nw;
            own = d1(e - 4410, e);
            T->p[P_E0] = (int16_t)a;
            rb(BMS(160));
            own = fmax(own, d1(e + 2205, nw));          /* (the sound after it, too) */
            for (b = 0; b < 3; b++)
                st = fmax(st, fabs((double)W[e + b * CTL] - W[e + b * CTL - 1]));
            n++;
            bad += st > 400 && st > own * 1.3;
            if (st > 400 && st / own > w) {
                w = st / own;
                snprintf(wn, sizeof wn, "%s", pname(ENGI_FM6, pi));
            }
        }
    CHK(!bad, "ALG J-DX7: ALGORITHM turned under a held note: %u of %u with a step over the sound's own, the worst x%.1f (%s)", bad, n, w,
        wn);
}

/* what is over 4 kHz in W: the loudest 32 samples of a .. b */
static double hf(uint32_t a, uint32_t b)
{
    static double f[MAXW / 8];
    const double w = tan(3.14159265358979 * 4000 / FS), n = 1 / (1 + sqrt(2) * w + w * w), a1 = 2 * (w * w - 1) * n,
                 a2 = (1 - sqrt(2) * w + w * w) * n;
    double z1 = 0, z2 = 0, m = 0;
    uint32_t i, k, c = a > 2000u ? a - 2000u : 0u;      /* (the filter's start before a) */
    for (i = c; i < b; i++) {
        double x = W[i], y = n * x + z1;
        z1 = -2 * n * x - a1 * y + z2;
        z2 = n * x - a2 * y;
        f[i - c] = y;
    }
    for (i = a; i + 32u <= b; i += 8u) {
        double s = 0;
        for (k = 0; k < 32u; k++)
            s += f[i + k - c] * f[i + k - c];
        m = fmax(m, s);
    }
    return sqrt(m / 32);
}
static void lfo(void)
{
    uint32_t pi, n = 0, bad = 0, ph;
    double w = -99;
    char wn[32] = "";
    for (pi = 0; pi < ENG_JU8.npresets; pi += step)
        for (ph = 0; ph < 8; ph++) {                    /* (eight moments of a 2 Hz triangle) */
            uint32_t e;
            double own, r;
            put(ENGI_JU8, pi);
            T->p[J8_FLFO] = 0;
            T->p[P_SUS] = 127;
            T->p[P_LFADE] = 0;
            T->p[P_LSYNC] = 0;
            T->p[P_LWAVE] = 1;
            T->p[P_LRATE] = 64;
            rb(4);
            trk_note_on(T, 48, 100);
            rb(BMS(300) + ph * BMS(60));
            if (lv(nw - 4410, nw) < 50)
                continue;
            e = nw;
            T->p[J8_FLFO] = 127;
            rb(BMS(300));
            own = fmax(hf(e - 4410, e), hf(e + 1000, e + 3000));   /* (before it, and just after) */
            r = 20 * log10(hf(e - 8, e + 200) / (own + 1) + 1e-6);
            n++;
            bad += r > 6;
            if (verbose && r > 6)
                printf("   LFO %s %u: %+.1f dB\n", pname(ENGI_JU8, pi), ph, r);
            if (r > w) {
                w = r;
                snprintf(wn, sizeof wn, "%s", pname(ENGI_JU8, pi));
            }
        }
    CHK(!bad && n, "LFO J-8: LFO MOD 0 -> 127 under a held note: %u of %u with a burst 6 dB over the sound's own, the worst %+.1f dB (%s)",
        bad, n, w, wn);
}

static void accent(void)
{
    static const struct { uint32_t e; const char *n, *syn; } P[] = {
        {ENGI_JU8, "Warm Pad", "J-8"}, {ENGI_JU8, "Dark Pad", "J-8"}, {ENGI_JU8, "Sync Bass", "J-8"},
        {ENGI_DUAL, "Brass 16+8", "J-C80"}, {ENGI_DUAL, "Night String", "J-C80"}, {ENGI_LADDER, "Whistle Ld", "J-MINI"},
        {ENGI_POLYMOD, "Poly Pad", "J-PRO"}, {ENGI_OBX, "Uni Bass", "J-OBX"}};
    uint32_t i, pi, vl;
    char s[400] = "";
    double w = 0;
    for (i = 0; i < sizeof P / sizeof P[0]; i++) {
        double l0 = 0, m = 0;
        for (pi = 0; pi + 1u < ENGINES[P[i].e]->npresets && strcmp(pname(P[i].e, pi), P[i].n); pi++)
            ;
        if (strcmp(pname(P[i].e, pi), P[i].n))
            continue;
        for (vl = 98; vl <= 127; vl++) {
            double l;
            put(P[i].e, pi);
            rb(20);
            nw = 0;
            trk_note_on(T, P[i].e == ENGI_JU8 && pi == 13u ? 60 : 48, vl);   /* (Dark Pad: 16') */
            rb(BMS(700));
            l = lv(0, nw);
            if (vl > 98)
                m = fmax(m, fabs(l - l0));
            l0 = l;
        }
        w = fmax(w, m);
        snprintf(s + strlen(s), sizeof s - strlen(s), " %s %s %.1f", P[i].syn, P[i].n, m);
    }
    CHK(w <= 2.2, "ACCENT the largest difference between two neighbour velocities, 98 .. 127, dB:%s", s);
}

/* ---- through the panel, MIDI and the mix ---- */
static int32_t o[2 * CTL];
static void run(uint32_t n)
{
    static uint32_t nb;
    uint32_t i;
    while (n--) {
        mix_block(o, CTL);
        host_ticks += CTL * 1000000u / FS;
        if (nb++ % 2u == 0u)
            fm1_ms += 1u;
        for (i = 0; i < CTL; i++)
            if (nw < MAXW)
                W[nw++] = o[2 * i];
    }
}
static void md(uint32_t st, uint32_t a, uint32_t b) { midi_in_q[mi_w++ % MQ] = (st >> 4) | st << 8 | a << 16 | b << 24; }
static uint32_t find(uint32_t g)                        /* the first preset of group g */
{
    return g * YEI_GSIZE;
}
static void quiet(void)
{
    uint32_t i;
    midi_silence_track(0);
    for (i = 0; i < 3000u && nact(); i++) {
        nw = 0;
        run(1);
    }
    run(BMS(60));
}
static double bright(int cc, int v, uint32_t *peak)     /* a note with that CC at v: HF against all of it, dB */
{
    if (cc)
        md(0xB0, (uint32_t)cc, (uint32_t)v);
    run(BMS(120));
    nw = 0;
    md(0x90, 48, 100);
    run(BMS(300));
    md(0x80, 48, 0);
    *peak = (uint32_t)lv(2205, nw);
    {
        double h = hf(2205, nw);
        quiet();
        return 20 * log10(h + 1);
    }
}
static void cc(void)
{
    static const struct { uint32_t g; const char *n; } G[] = {{YEI_GJ, "J-8"}, {YEI_GX, "J-OBX"}, {YEI_GQ, "J-DX7"}};
    uint32_t i, pk;
    for (i = 0; i < 3; i++) {
        double lo, hi;
        uint32_t e;
        jr_load_q(find(G[i].g), 1);
        quiet();
        e = trk[0].eng_req;
        lo = bright(74, 0, &pk);
        hi = bright(74, 127, &pk);
        CHK(hi - lo > 10, "CC 74 on %s: from 0 to 127 the highs +%.1f dB", G[i].n, hi - lo);
        if (e == ENGI_FM6) {
            uint8_t p0;
            int32_t was;
            jr_load_q(find(G[i].g), 1);
            quiet();
            was = trk[0].p[P_E2];
            md(0xB0, 74, 64);
            run(4);
            CHK(was == 0 && trk[0].p[P_E2] == 0, "CC 74 on %s: 64 is the preset as it is (TIMBRE %d)", G[i].n, (int)trk[0].p[P_E2]);
            (void)p0;
        } else {
            md(0xB0, 74, 60);
            md(0xB0, 71, 0);
            run(4);
            lo = trk[0].p[P_E5];
            md(0xB0, 71, 127);
            run(4);
            CHK(lo == 0 && trk[0].p[P_E5] == 127, "CC 71 on %s: RES %d .. %d", G[i].n, (int)lo, (int)trk[0].p[P_E5]);
        }
    }
}

static void first(void)
{
    uint32_t i, bad = 0, n = 0, k;
    double w = 0;
    char wn[40] = "";
    for (i = 0; i < 64u; i += step)
        for (k = 1; k < 4u; k++) {
            uint32_t a = YEI_GJ * YEI_GSIZE + i, b = YEI_GJ * YEI_GSIZE + (i + k * 13u) % 64u, j;
            double x[2], r;
            for (j = 0; j < 2; j++) {                   /* b after itself, b after a: keys held through the load */
                uint32_t q;
                jr_load_q(j ? a : b, 1);
                quiet();
                for (q = 0; q < 3u; q++)
                    md(0x90, 48 + q * 4u, 100);
                run(BMS(250));
                jr_load_q(b, 1);
                trk[0].p[P_REV] = trk[0].p[P_DLY] = trk[0].p[P_CHOR] = 0;
                for (q = 0; q < 3u; q++)
                    md(0x80, 48 + q * 4u, 0);
                run(BMS(700));
                for (q = 0; q < 3000u && nact(); q++) {
                    nw = 0;
                    run(1);
                }
                run(BMS(60));
                nw = 0;
                trk[0].lfo_ph = trk[0].lfo_rnd = 0;     /* (the LFO at the same place both times, the same voice) */
                trk[0].rr = 0;
                md(0x90, 60, 100);
                run(BMS(12));
                {
                    double h = 0;
                    uint32_t m;
                    for (m = 1; m < nw; m++)
                        h += ((double)W[m] - W[m - 1]) * ((double)W[m] - W[m - 1]);
                    x[j] = 10 * log10(h / nw + 1);
                }
                quiet();
            }
            n++;
            r = x[0] > 25 || x[1] > 25 ? fabs(x[1] - x[0]) : 0;   /* (a slow attack: nothing to hear yet) */
            bad += r > 6;
            if (r > w) {
                w = r;
                snprintf(wn, sizeof wn, "%s", pname(ENGI_JU8, b % 64u));
            }
        }
    CHK(!bad, "FIRST J-8: the first note after another preset, its first 12 ms against the same after itself: %u of %u over 6 dB, the "
        "widest %.1f (%s)", bad, n, w, wn);
}

static void save(void)
{
    uint32_t q = find(YEI_GQ), i, d = 0, k;
    uint8_t v[FP_SIZE + 1u];
    int rc, alg_v;
    jr_load_q(q, 1);
    run(BMS(20));
    fm6_poll();
    memcpy(v, fm6_patch[0], FP_SIZE);
    v[5 * FP_OP + FP_FC] = 7;
    v[FP_ALG] = 20;
    fm6_set_patch(0, v);                                /* (as editor_fm6.c's FM6_PUT to the track) */
    fm6_adopt(0);
    fm6_yei_own(0);
    fm6_poll();
    memcpy(v, fm6_patch[0], FP_SIZE);
    alg_v = trk[0].p[P_E0];
    rc = yei_store_save((uint16_t)q);
    for (k = 0; k < 2; k++) {                           /* by another J-DX7 preset, by another synth */
        jr_load_q(k ? 5 : q + 5u, 1);
        run(BMS(20));
        fm6_poll();
        jr_load_q(q, 1);
        run(BMS(20));
        fm6_poll();
        for (i = 0; i < FP_SIZE - 10u; i++)
            d += v[i] != fm6_patch[0][i];
    }
    CHK(rc == 0 && !d && trk[0].p[P_E7] == FM6_OWN && trk[0].p[P_E0] == alg_v, "SAVE J-DX7: a voice sent over preset 1, saved with BT, "
        "another preset, another synth, back: %u bytes of its voice lost, ALGORITHM %d (%d)", d, (int)trk[0].p[P_E0], alg_v);
    (void)yei_store_reset((uint16_t)q);
    jr_load_q(q, 1);
    run(BMS(20));
    fm6_poll();
    {
        uint8_t f[FP_SIZE + 1u];
        fm6_unpack(FM6_FACTORY[0], f);
        CHK(!memcmp(f, fm6_patch[0], FP_SIZE) && trk[0].p[P_E7] == 0, "SAVE J-DX7: BACK TO FACTORY: the factory voice");
    }
}

int main(void)
{
    if (getenv("STEP"))
        step = (uint32_t)atoi(getenv("STEP"));
    verbose = getenv("VERBOSE") != 0;
    if (!step)
        step = 1;
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.master_q12 = 1400;                             /* (under the limiter) */
    run(100);
    cc();
    first();
    save();
    equal(ENGI_JU8, "J-8", step > 1 ? 10 : 24, 4.5);
    equal(ENGI_OBX, "J-OBX", step > 1 ? 10 : 24, 6.5);
    cut();
    repeat();
    ams();
    ends();
    alg();
    lfo();
    accent();
    printf("yei eng: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
