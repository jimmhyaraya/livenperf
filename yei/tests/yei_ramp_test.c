/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.2: no zipper clicks when a part's LEVEL, PAN or sends, or MASTER, move (fx.c tr_begin / mix_stereo_ramp
 * / mix_spread_ramp, master_ramp; Jim: moving the volume on the Juno clicked). Through the real mix (mix_block), one
 * part holding a sine (J-C80's SINE LEAD, its vibrato off, a low note): a knob jumps between two blocks (the worst a
 * fader or a CC can do) and the largest sample-to-sample jump of the output (and of the send it moved) in the blocks
 * after is measured, ramped (as the firmware) and with a step per block (tramp_off, as before 0.2). Ramped it has to
 * stay near the sine's own slope at the louder end (the signal's steepest sample-to-sample change), and well under the
 * stepped one. Cases: LEVEL 0 -> 127 and 127 -> 40, PAN -64 -> 63, REV and DLY 0 -> 127 (their sends), the same LEVEL
 * jump on a SPREAD part (mix_spread) and on Jr-106 with its chorus (the stereo branch), MASTER 0 -> top and back.
 * Steady state (nothing moving) is the old loops' output bit for bit (tests/yei_arp_test.c A-10's hash, sound14_test).
 * BENCH=1 prints the host ns per block of a ramping block against a steady one.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o build/host/yei_ramp_test tests/yei_ramp_test.c -lm */
#define main hostsim_main
#define C8_TEST 1
#include "hostsim.c"
#undef main
#include <stdarg.h>

static int fails;
#define CHK(ok, ...) do { printf("yei ramp: %-100s %s\n", msg_(__VA_ARGS__), (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)
static char mbuf[256];
static const char *msg_(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vsnprintf(mbuf, sizeof mbuf, f, a);
    va_end(a);
    return mbuf;
}

enum { W_OUT, W_SEND_R, W_SEND_D };
static int32_t o[2 * CTL], last_l, last_r, last_s;
static int have_last;
/* nb blocks; the largest |x[i] - x[i-1]| of what w watches (both channels for W_OUT), across block edges too */
static int32_t run(uint32_t nb, int w)
{
    int32_t m = 0;
    uint32_t b, i;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t l = o[2 * i], r = o[2 * i + 1], s = w == W_SEND_R ? send_r[i] : w == W_SEND_D ? send_d[i] : 0;
            if (have_last) {
                int32_t a = abs(l - last_l), c = abs(r - last_r), e = abs(s - last_s);
                if (w == W_OUT)
                    m = a > m ? a : m, m = c > m ? c : m;
                else
                    m = e > m ? e : m;
            }
            last_l = l, last_r = r, last_s = s, have_last = 1;
        }
    }
    return m;
}

static uint32_t sine_preset(void)
{
    uint32_t i;
    for (i = 0; i < ENGINES[ENGI_DUAL]->npresets; i++)
        if (!strcmp(ENGINES[ENGI_DUAL]->presets[i].name, "Sine Lead"))
            return i;
    return 0;
}

/* a fresh mix, part 0 holding note 40 on engine e (J-C80's SINE LEAD, or Jr-106's first patch), FX quiet */
static void setup(uint32_t e, int spread)
{
    track_t *t = &trk[0];
    uint32_t i;
    trk_note_off(t, 40);                          /* (the last case's notes let go, and silent) */
    trk_note_off(t, 47);
    for (i = 0; i < 40000u && busy_now(); i++)
        mix_block(o, CTL);
    host_tracks_init();
    host_preset(t, e, e == ENGI_DUAL ? sine_preset() : 0);
    if (e == ENGI_DUAL)
        yei_preset_x(t->p, e, sine_preset());
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    mg_q8 = -1;
    t->p[P_CHOR] = e == ENGI_JUNO ? 1 : 0;        /* (Jr-106: chorus I, its stereo branch) */
    t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_DIST] = 0;
    t->p[P_LEVEL] = 100;
    t->p[P_PAN] = 0;
    t->p[P_LD_PIT] = 0;                           /* (SINE LEAD's vibrato off: a steady sine) */
    if (spread) {
        t->p[P_VOICE] = V_POLY;
        t->p[P_SPRD] = 127;
    }
    have_last = 0;
    trk_note_on(t, 40, 110);
    if (spread)
        trk_note_on(t, 47, 110);
    run(300, W_OUT);                              /* (the attack over) */
}

typedef struct { int32_t ramp, step, slope; } res_t;
/* knob P_x from a to b between two blocks; watch w */
static res_t jump(uint32_t e, int spread, int px, int a, int b, int w)
{
    res_t r;
    int pass;
    for (pass = 0; pass < 2; pass++) {
        int32_t m;
        tramp_off = (uint8_t)pass;
        setup(e, spread);
        if (px < 0)
            song.master_q12 = (uint16_t)a;
        else
            trk[0].p[px] = (int16_t)a;
        run(100, w);
        m = run(100, w);                          /* settled at a: the sine's own steepest step there */
        if (!pass)
            r.slope = m;
        if (px < 0)
            song.master_q12 = (uint16_t)b;
        else
            trk[0].p[px] = (int16_t)b;
        m = run(60, w);                           /* the move (ramped: ~30 blocks) */
        if (!pass) {
            r.ramp = m;
            m = run(100, w);                      /* and at b: the louder end's counts */
            r.slope = m > r.slope ? m : r.slope;
        } else
            r.step = m;
    }
    tramp_off = 0;
    return r;
}

static void ck(const char *what, uint32_t e, int spread, int px, int a, int b, int w)
{
    res_t r = jump(e, spread, px, a, b, w);
    int32_t lo = r.slope < 64 ? 64 : r.slope;
    /* ramped: within 1.5x the sine's own slope at the louder end (+ a few LSB); stepped: what Jim heard */
    int ok = r.ramp <= lo + lo / 2 + 8 && r.step > 2 * r.ramp;
    CHK(ok, "%-34s max jump ramped %6d, stepped per block %6d (sine's own slope %5d)", what, (int)r.ramp, (int)r.step,
        (int)r.slope);
}

int main(void)
{
    uint32_t i;
    c8_apart = 0;                                       /* (J-C80 in tune: a beat is no jump) */
    printf("yei ramp: J-C80 SINE LEAD = preset %u, note 40, CTL %u\n", (unsigned)sine_preset(), (unsigned)CTL);
    ck("LEVEL 0 -> 127", ENGI_DUAL, 0, P_LEVEL, 0, 127, W_OUT);
    ck("LEVEL 127 -> 40", ENGI_DUAL, 0, P_LEVEL, 127, 40, W_OUT);
    ck("PAN -64 -> 63", ENGI_DUAL, 0, P_PAN, -64, 63, W_OUT);
    ck("REV 0 -> 127 (the reverb send)", ENGI_DUAL, 0, P_REV, 0, 127, W_SEND_R);
    ck("DLY 0 -> 127 (the delay send)", ENGI_DUAL, 0, P_DLY, 0, 127, W_SEND_D);
    ck("SPREAD part: LEVEL 0 -> 127", ENGI_DUAL, 1, P_LEVEL, 0, 127, W_OUT);
    ck("SPREAD part: PAN -64 -> 63", ENGI_DUAL, 1, P_PAN, -64, 63, W_OUT);
    ck("Jr-106 chorus I: LEVEL 20 -> 127", ENGI_JUNO, 0, P_LEVEL, 20, 127, W_OUT);
    ck("Jr-106 chorus I: PAN 63 -> -64", ENGI_JUNO, 0, P_PAN, 63, -64, W_OUT);
    ck("Jr-106 chorus I: REV 0 -> 127", ENGI_JUNO, 0, P_REV, 0, 127, W_SEND_R);
    ck("MASTER 0 -> top", ENGI_DUAL, 0, -1, 0, MASTER_FULL, W_OUT);
    ck("MASTER top -> 300", ENGI_DUAL, 0, -1, MASTER_FULL, 300, W_OUT);

    /* the ramp ends exactly at the target (then the old loop, bit for bit) */
    setup(ENGI_DUAL, 0);
    trk[0].p[P_LEVEL] = 0;
    song.master_q12 = 300;
    run(5, W_OUT);
    trk[0].p[P_LEVEL] = 127;
    trk[0].p[P_REV] = 127;
    trk[0].p[P_PAN] = -37;
    song.master_q12 = MASTER_FULL;
    run(200, W_OUT);
    {
        int32_t *s = tr_q8[0];
        int ok = s[TR_LVL] == LEVEL_Q12[127] * 256 && s[TR_R] == 127 * 258 * 256 && s[TR_GL] == 4096 * 256 &&
                 s[TR_GR] == (4096 - 37 * 64) * 256 && mg_q8 == MASTER_FULL * 256;
        CHK(ok, "after the move: every gain (and MASTER) exactly at its target (the steady, unramped loop again)");
    }
    /* a part that went silent starts its next note at the knobs (no ramp from the old values) */
    trk_note_off(&trk[0], 40);
    for (i = 0; i < 40000u && busy_now(); i++)
        run(1, W_OUT);
    run(40, W_OUT);
    CHK(!busy_now(), "the note let go: silent");
    trk[0].p[P_LEVEL] = 30;
    run(2, W_OUT);
    trk_note_on(&trk[0], 40, 110);
    run(1, W_OUT);
    CHK(tr_q8[0][TR_LVL] == LEVEL_Q12[30] * 256, "silent part: the next note at the new LEVEL at once (state %d, target %d)",
        (int)(tr_q8[0][TR_LVL] >> 8), (int)LEVEL_Q12[30]);

    if (getenv("BENCH")) {                        /* host ns per block of mix_part: the fastest of 30 stretches */
        double best[3] = {1e30, 1e30, 1e30};
        uint32_t k, m, nb = 2000;
        setup(ENGI_DUAL, 0);
        trk[0].p[P_REV] = 60;
        trk[0].p[P_DLY] = 40;
        run(100, W_OUT);
        for (k = 0; k < 30u; k++)
            for (m = 0; m < 3u; m++) {            /* 0 steady, 1 LEVEL moving every block ramped, 2 the same stepped */
                double t0;
                tramp_off = m == 2u;
                t0 = (double)now_ns();
                for (i = 0; i < nb; i++) {
                    if (m)
                        trk[0].p[P_LEVEL] = (int16_t)(i & 1u ? 90 : 127);   /* (never settles) */
                    mix_part(&trk[0], CTL SM_ARG(&mx[0]));
                }
                t0 = ((double)now_ns() - t0) / nb;
                best[m] = t0 < best[m] ? t0 : best[m];
                trk[0].p[P_LEVEL] = 100;
                tramp_off = 0;
            }
        printf("yei ramp: BENCH mix_part ns/block (one voice rendered, CTL %u): steady %.0f, ramping %.0f, stepped "
               "(as before) %.0f\n", (unsigned)CTL, best[0], best[1], best[2]);
    }
    printf("yei ramp: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
