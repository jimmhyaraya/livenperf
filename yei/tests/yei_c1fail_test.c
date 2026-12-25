/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF) */
/* Yei Edition, two cores: the second core stops answering in the middle of a phrase (voice.c track_render: C1_WAIT not
 * 0). Every engine whose voices are shared plays a chord of eight, struck again while it sounds, released, another
 * chord, released, and once all is silent a last one; the job of block K is lost, for many K, and from then on there is
 * one core. A sound three ways (POLY, POLY with SPREAD, UNISON), three sounds an engine, and each K four ways:
 *   whole     the job was finished (by the thread, tests/c1_host.h) and still counted as late
 *   half      it stopped half way: its first voices rendered, one half written (each word it writes, its voice's and its
 *             engine's, old or new at random), the others not reached
 *   unread    a wrong job read (fm1_cpu1.h mb.bad): it rendered nothing, its buffers hold noise from before
 *   noise     what it wrote of its voices is random words (a core 1 that reads wrong data)
 * Checked against the same phrase on one core: the second core is not asked again; its voices are free at once; every
 * voice is free after each release as on one core, and the output silent; no sample over full scale; the last chord
 * sounds with as many voices. The peaks and the last chord's level against one core's where the load rule gave up the
 * same voices (voice_kill), at 24 other blocks: the phases a voice starts with depend on what sounded before it, so
 * UNISON's level moves by some dB on one core too. And the click: the largest step between two samples from the block
 * lost on, less the sound's own, against the step of a block of silence there (the least a late block does). The FX
 * sends are off: they would smear it. (Until the step was smoothed, voice.c c1v_step: up to 5015 where a silent block
 * steps 698, J-MINI)
 *   cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_c1fail_test tests/yei_c1fail_test.c -lm
 *   (FELUCCA_JUNO=1)   env ENG=name: one engine; VERBOSE=1: every case that fails, and each sound's numbers */
#define YEI_POLY2() 1                   /* (voice.c: as many voices with one core as with two, to compare) */
#include "c1_host.h"
static int c1f_run(void (*fn)(uint32_t), uint32_t arg);
static int c1f_wait(void);
#undef C1_RUN
#undef C1_WAIT
#undef C1_SPLIT
#define C1_RUN(fn, arg) c1f_run(fn, arg)
#define C1_WAIT() c1f_wait()
#define C1_SPLIT() 0u                               /* (no parts to the thread: it takes voices) */
#define JR_HOST 1
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#define main hostsim_main
#include "hostsim.c"
#undef main

enum { WHOLE, HALF, UNREAD, NOISE, MODES };
static const char *const MODE[MODES] = {"whole", "half", "unread", "noise"};
static uint32_t f_kill = ~0u;                           /* one core: the block after which voices are given up */
static uint32_t f_mode, f_at = ~0u, f_blk, f_lost, f_left, f_arg, f_seed;
static int f_taken;
static uint32_t rnd(void) { return (f_seed = f_seed * 1664525u + 1013904223u) >> 7 ^ f_seed << 13; }

static int c1f_run(void (*fn)(uint32_t), uint32_t arg)
{
    if (f_lost) {                                   /* (C1_ON() is 0: nobody should ask) */
        f_left++;
        return 0;
    }
    f_arg = arg;
    f_taken = f_blk >= f_at && f_mode != WHOLE;     /* the block lost: rendered in c1f_wait, as far as it got */
    return f_taken ? 1 : c1h_run(fn, arg);
}

/* render the lent voice k as the second core, then leave the words it changed half written, or random */
static void f_voice(uint32_t k, int noise)
{
    static union { uint32_t w[1]; uint8_t b[sizeof eng_mem[0]]; } m0;
    static juno_part_t j0;
    voice_t v0 = *c1v_q[k].v;
    uint32_t *a[3] = {(uint32_t *)c1v_q[k].v->ph, (uint32_t *)&eng_mem[0], (uint32_t *)&juno_part[0]};
    uint32_t *b[3] = {(uint32_t *)v0.ph, m0.w, (uint32_t *)&j0}, i, s;
    uint32_t n[3] = {(sizeof v0.ph + sizeof v0.s) / 4u, sizeof eng_mem[0] / 4u, sizeof j0 / 4u};
    memcpy(&m0, &eng_mem[0], sizeof m0);
    j0 = juno_part[0];
    c1v_do(1, k, k + 1u, c1v_buf[0], c1v_buf[1]);
    for (s = 0; s < 3u; s++)
        for (i = 0; i < n[s]; i++)
            if (a[s][i] != b[s][i])
                a[s][i] = noise ? rnd() : rnd() & 64u ? a[s][i] : b[s][i];
}

static int c1f_wait(void)
{
    uint32_t i, k, a = f_arg & 255u, b = f_arg >> 8;
    if (!f_taken) {
        c1h_wait();
        if (f_blk < f_at)
            return 0;
    } else {
        for (i = 0; i < CTL; i++)
            c1v_buf[0][i] = (int32_t)rnd(), c1v_buf[1][i] = (int32_t)rnd();
        c1v_r[1][0] = (int32_t)rnd(), c1v_r[1][1] = (int32_t)rnd();
        for (k = a; k < b && f_mode != UNREAD; k++) {
            if (f_mode == HALF && k > (a + b) / 2u)
                break;
            if (f_mode == HALF && k < (a + b) / 2u)
                c1v_do(1, k, k + 1u, c1v_buf[0], c1v_buf[1]);
            else
                f_voice(k, f_mode == NOISE);
        }
    }
    f_lost = 1;
    c1h_off = 1;                                    /* (fm1_cpu1_wait: held, C1_ON() 0) */
    return -1;
}

#define B_CHORD 40u                                     /* the phrase, in blocks (1378 a second) */
#define B_AGAIN 160u
#define B_OFF 300u
#define B_NEW 350u
#define B_OFF2 500u
#define B_MAX 60000u                                    /* silent by then (43 s), or a voice is stuck */
#define B_LAST 400u                                     /* the last chord's length */
#define REC (B_OFF2 + 60u)                              /* blocks recorded */
typedef struct {
    int32_t pk, pk_last, quiet, click, gap, own;
    double rms;
    uint32_t free1, free2, busy, lent, lent_on, on, asked, lost, over, done;
    int16_t x[2u * CTL * REC];
} res_t;
static res_t *R0, *R1;
#define CONTROLS 24u

static uint32_t busy(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[0].v[i].active != 0;
    return n;
}
static void chord(int base, int on)
{
    static const uint8_t CH[8] = {0, 7, 12, 16, 19, 24, 28, 31};
    uint32_t i;
    for (i = 0; i < 8u; i++)
        if (on)
            trk_note_on(&trk[0], (uint32_t)(base + CH[i]), 110);
        else
            trk_note_off(&trk[0], (uint32_t)(base + CH[i]));
}
static void block(res_t *r, int32_t *pk)
{
    static int32_t o[2 * CTL];
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < 2u * CTL; i++) {
        int32_t a = abs(o[i]);
        r->over += o[i] > 32767 || o[i] < -32768;
        if (a > *pk)
            *pk = a;
        if (f_blk < REC)
            r->x[f_blk * 2u * CTL + i] = (int16_t)clamp(o[i], -32768, 32767);
    }
    f_blk++;
}

static void phrase(uint32_t e, uint32_t pi, uint32_t var, res_t *r)
{
    track_t *t = &trk[0];
    uint32_t b, i, was = 0;
    voice_t *lent[NVOICE];
    double s = 0;
    int32_t q;
    host_tracks_init();
    host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = t->p[P_CHOR] = 0;
    t->p[P_VOICE] = var == 2u ? V_UNISON : V_POLY;
    t->p[P_SPRD] = var == 1u ? 100 : 0;
    c1h_off = f_at == ~0u;
    for (b = 0; b < B_MAX; b++) {
        if (b == B_CHORD || b == B_AGAIN)
            chord(41, 1);
        if (b == B_OFF)
            chord(41, 0);
        if (b == B_NEW)
            chord(43, 1);
        if (b == B_OFF2)
            chord(43, 0);
        if (b == f_kill)                            /* (the last five of eight, as the second core's share) */
            for (i = 3; i < NVOICE; i++)
                if (t->v[i].active)
                    voice_kill(&t->v[i]);
        was = f_lost;
        block(r, &r->pk);
        if (f_lost && !was) {                       /* the block it was lost in */
            for (i = f_arg & 255u; i < f_arg >> 8; i++, r->lent++)
                r->lent_on += c1v_q[i].v->active || c1v_q[i].v->gate || c1v_q[i].v->env_out;
            r->lost = b;
        }
        if (b > B_OFF2 && !busy())
            break;
    }
    r->free1 = b;
    for (i = 0; i < 4000u; i++)                     /* (3 s: the DC filters' tail) */
        block(r, &r->pk);
    q = 0;
    for (i = 0; i < 100u; i++)
        block(r, &q);
    r->quiet = q;
    chord(48, 1);                                   /* the last one: on one core for sure */
    for (i = 0; i < B_LAST; i++) {
        static int32_t o[2 * CTL];
        uint32_t k;
        mix_block(o, CTL);
        for (k = 0; k < 2u * CTL; k++) {
            s += (double)o[k] * o[k];
            r->over += o[k] > 32767 || o[k] < -32768;
            if (abs(o[k]) > r->pk_last)
                r->pk_last = abs(o[k]);
        }
        if (i == 20u)
            r->busy = busy();
    }
    r->rms = sqrt(s / (2.0 * CTL * B_LAST));
    chord(48, 0);
    for (b = 0; b < B_MAX && busy(); b++)
        block(r, &q);
    r->free2 = b;
    r->on = C1_ON();
    r->asked = f_left;
    r->done = 1;
}

static int32_t step_max(const int16_t *x, uint32_t b0, uint32_t b1)   /* the largest step in blocks b0 .. b1 - 1 */
{
    int32_t m = 0;
    uint32_t i;
    for (i = (b0 ? b0 : 1u) * 2u * CTL; i < b1 * 2u * CTL; i++)
        m = abs(x[i] - x[i - 2u]) > m ? abs(x[i] - x[i - 2u]) : m;
    return m;
}

static void fork_phrase(uint32_t e, uint32_t pi, uint32_t var, res_t *r)
{
    pid_t pid;
    memset(r, 0, sizeof *r);
    fflush(stdout);
    pid = fork();
    if (!pid) {
        phrase(e, pi, var, r);
        _exit(0);
    }
    waitpid(pid, 0, 0);
}

int main(void)
{
    static const uint32_t KEY[] = {B_CHORD, B_CHORD + 1u, B_CHORD + 2u, B_CHORD + 5u, B_AGAIN - 1u, B_AGAIN, B_AGAIN + 1u,
                                   B_AGAIN + 2u, B_OFF - 1u, B_OFF, B_OFF + 1u, B_OFF + 3u, B_NEW - 1u, B_NEW, B_NEW + 1u,
                                   B_NEW + 2u, B_OFF2 - 1u, B_OFF2, B_OFF2 + 1u, B_OFF2 + 4u};
    static const char *const VAR[3] = {"POLY", "SPREAD", "UNISON"};
    const char *only = getenv("ENG");
    int verbose = getenv("VERBOSE") != 0;
    uint32_t e, s, var, k, mode, fails = 0, cases = 0;
    c1fx_on = 0;                                        /* (the voices alone: with the effects in the job, yei_c1fx_test.c) */
    R0 = mmap(0, sizeof *R0, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    R1 = mmap(0, sizeof *R1, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    for (e = 0; e < NENGINES; e++) {
        uint32_t n = 0, bad = 0, never = 0, worse = 0, clicks = 0, nk = 0, w_mode = 0, w_k = 0;
        double w = 0, sum = 0, gsum = 0, db_lo = 0, db_hi = 0;
        double c_lo, c_hi;
        int32_t c_pk, c_last, w_click = 0, w_gap = 0;
        if (!eng_ok(e) || !(C1V_ENGINES >> e & 1u) || (only && strcmp(only, ENGINES[e]->name)))
            continue;
        for (s = 0; s < 3u; s++)
          for (var = 0; var < 3u; var++) {
            uint32_t np = ENGINES[e]->npresets, pi = s == 0u ? 0u : s == 1u ? np / 2u : np - 1u;
            f_at = ~0u;
            fork_phrase(e, pi, var, R0);
            if (!R0->done || R0->free1 >= B_MAX || R0->free2 >= B_MAX) {
                printf("yei c1fail: %s %u %s: one core's phrase did not end\n", ENGINES[e]->name, pi, VAR[var]);
                fails++;
                continue;
            }
            {
                double lo = R0->rms, hi = R0->rms;
                int32_t p0 = R0->pk, p1 = R0->pk_last;
                for (k = 0; k < CONTROLS; k++) {
                    f_kill = B_CHORD + 3u + k * 19u;
                    fork_phrase(e, pi, var, R1);
                    lo = R1->rms < lo ? R1->rms : lo, hi = R1->rms > hi ? R1->rms : hi;
                    p0 = R1->pk > p0 ? R1->pk : p0, p1 = R1->pk_last > p1 ? R1->pk_last : p1;
                }
                f_kill = ~0u;
                c_lo = lo, c_hi = hi, c_pk = p0, c_last = p1;
            }
            for (k = 0; k < 20u + 16u; k++)
              for (mode = 0; mode < MODES; mode++) {
                uint32_t K = k < 20u ? KEY[k] : B_CHORD + 9u + (k - 20u) * 29u, L, i;
                const char *why = 0;
                double db;
                f_at = K, f_mode = mode, f_seed = K * 7919u + pi * 31u + var;
                fork_phrase(e, pi, var, R1);
                n++;
                L = R1->lost;
                if (!R1->done) {
                    why = "it crashed";
                } else if (!L) {                    /* no block shared from K on (fewer than two voices sounding) */
                    never++;
                    continue;
                } else {
                    db = R1->rms < c_lo ? 20.0 * log10((R1->rms + 1.0) / (c_lo + 1.0))
                         : R1->rms > c_hi ? 20.0 * log10((R1->rms + 1.0) / (c_hi + 1.0)) : 0;
                    db_lo = db < db_lo ? db : db_lo, db_hi = db > db_hi ? db : db_hi;
                    why = R1->on ? "C1_ON() is not 0" : R1->asked ? "the second core was asked again"
                          : R1->lent_on ? "a lent voice still sounds" : R1->free1 >= B_MAX ? "a voice is stuck"
                          : R1->free1 > R0->free1 + 4u ? "a voice ends later than on one core"
                          : R1->free2 >= B_MAX ? "a voice is stuck after the last chord"
                          : R1->over ? "a sample over full scale" : R1->quiet > R0->quiet + 2 ? "not silent after the release"
                          : R1->pk > c_pk + c_pk / (var == 2u ? 2 : 4) + 200 ? "a peak over one core's"
                          : R1->pk_last > c_last + c_last / (var == 2u ? 2 : 4) + 200 ? "a peak over one core's in the last chord"
                          : R1->busy != R0->busy ? "the last chord has not its voices"
                          : db < -2.0 || db > 2.0 ? "the last chord is not as loud" : 0;
                    if (memcmp(R0->x, R1->x, L * 2u * CTL * 2u))
                        why = "not one core's sound before it";
                    /* the click: past the sound's own steepest step (the 100 blocks around, one core), and what a block of
                     * silence there steps: down from the last sample, up to the first one after it */
                    if (L + 5u < REC) {
                        int32_t own = step_max(R0->x, L > 100u ? L - 100u : 0u, L + 100u < REC ? L + 100u : REC);
                        uint32_t end = L < B_AGAIN && L + 5u > B_AGAIN ? B_AGAIN : L < B_NEW && L + 5u > B_NEW ? B_NEW : L + 5u;
                        int32_t c = step_max(R1->x, L, end), g = 0;   /* (to the next chord: its attack is no click) */
                        for (i = 0; i < 2u; i++) {
                            int32_t g0 = abs(R0->x[L * 2u * CTL - 2u + i]), g1 = abs(R0->x[(L + 1u) * 2u * CTL + i]);
                            g = g0 > g ? g0 : g, g = g1 > g ? g1 : g;
                        }
                        nk++;
                        c -= own;
                        c = c < 0 ? 0 : c, g = g > own ? g - own : 0;
                        clicks += c > 0, worse += c > g + 64;
                        if (c > g + 512 && !why)    /* (1.6 % of full scale over the silent block's) */
                            why = "a click";
                        sum += c, gsum += g;
                        if (c > w_click)
                            w_click = c, w_gap = g, w_mode = mode, w_k = L;
                    }
                }
                if (why) {
                    if (verbose || !bad)
                        printf("yei c1fail: %s %u %s, %s at block %u: %s (free %u %u, one core %u %u; peak %d %d; quiet %d; "
                               "rms %.0f, one core %.0f .. %.0f; voices %u %u)\n", ENGINES[e]->name, pi, VAR[var], MODE[mode], K, why, R1->free1,
                               R1->free2, R0->free1, R0->free2, R1->pk, c_pk, R1->quiet, R1->rms, c_lo, c_hi, R1->busy, R0->busy);
                    bad++;
                }
              }
          }
        printf("yei c1fail: %-8s %4u cases (%u with nothing to lose), %u failed; last chord %+.1f .. %+.1f dB past one core's range; "
               "clicks over the sound's own: %u of %u, mean %.0f, worst %d (%s, block %u, where a silent block steps %d; "
               "mean %.0f), %u over a silent block's: %s\n", ENGINES[e]->name, n, never, bad, db_lo, db_hi, clicks, nk,
               nk ? sum / nk : 0.0, w_click, MODE[w_mode], w_k, w_gap, nk ? gsum / nk : 0.0, worse, bad ? "FAILED" : "ok");
        fails += bad, cases += n;
    }
    printf("yei c1fail: %u cases, %u failed: %s\n", cases, fails, fails || !cases ? "FAILED" : "ok");
    return fails || !cases;
}
