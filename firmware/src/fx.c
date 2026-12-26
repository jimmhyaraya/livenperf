/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST insert, then sends into three shared buses (chorus, tempo delay, reverb).
 * Stereo dry mix; the chorus and the reverb come back in stereo, the delay in the middle. */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 down to 41 BPM, 1/8 dotted down to 31, 1/4 dotted down to 61 (clamped below) */
#define CHO_LEN 2048u
static int16_t dly_buf[DLY_LEN] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
/* the reverb: two input diffusers, then four delay lines mixed by a Hadamard matrix (a feedback delay
 * network: every echo feeds all four, so it thickens instead of ringing like a comb), damped in the
 * loop, one line slowly modulated (no metallic tone on long tails); left and right take different lines */
#define REV_MOD 12               /* samples the modulated line moves (+-) */
static const uint16_t REV_LINE[4] = {1559, 1931, 2389, 2791};   /* 35..63 ms, coprime */
static const uint16_t REV_AP[2] = {556, 441};
static int16_t rev_line[1559 + 1931 + 2389 + 2791 + REV_MOD + 2] __attribute__((section(".lowram")));   /* (the pool is
                                                                      * full; .lowram: the SRAM below the RAM region, app.ld) */
static int16_t rev_ap[556 + 441] __attribute__((section(".pool")));
static struct {
    uint32_t dly_w, cho_w, cho_ph, rev_ph;
    int32_t dly_lp;
    uint16_t line_i[4], ap_i[2];
    int32_t line_lp[4];
} fx;
static volatile uint8_t rev_frz;         /* punch-in FREEZE (punch.c): the reverb holds, no loss, no damping */
static int32_t rev_l[CTL], rev_r[CTL];   /* the reverb's own return of this block (FREEZE plays it) */

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain. State per part (track_t dist_*). */
/* LIVEnPERF 2.2 (Jim: no click from a value turned live): DRIVE's gain, tone and make-up were each held for the block
 * and DRIVE from 0 or to 0 switched the dry sound for the driven one at once (up to 12 times the signal's slope,
 * tests/lnp_ramp_test.c). In the block it moves they go from the last block's DRIVE (dist_was) to this one's sample by
 * sample, and from 0 or to 0 the block fades from the one sound to the other. At rest: the same samples */
static int16_t dist_was[NTRK] = {-1, -1, -1, -1};      /* (-1: none yet) */
_Static_assert(NTRK == 4u, "dist_was: a -1 a track");
static void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    int32_t d = t->p[P_DIST], i, g, k, mk, bias = 2400, b0, d0 = dist_was[(uint32_t)(t - trk) % NTRK], xf;
    pe_rmp_t rg, rk, rm;
    dist_was[(uint32_t)(t - trk) % NTRK] = (int16_t)d;
    d0 = d0 < 0 ? d : d0;
    if (!d && !d0) {
        t->dist_on = 0;
        return;
    }
    if (!t->dist_on) {                                  /* coming on: no stale high-pass state (a thump) */
        t->dist_on = 1;
        t->dist_hp = b[0];
        t->dist_lp1 = t->dist_lp2 = 0;
    }
    xf = !d0 ? 1 : !d ? -1 : 0;                         /* (LIVEnPERF 2.2) in from the dry sound, out to it, or neither */
    d = d ? d : d0, d0 = d0 ? d0 : d;
    g = 4096 + d * d * 2;                                /* Q12: 1x .. ~9x, gentle at first */
    k = 32000 - d * 95;                                  /* tone: transparent at low drive .. ~3 kHz, Q15 */
    mk = 30000 - d * 120;                                /* make-up */
    pe_rmp(&rg, 4096 + d0 * d0 * 2, g), pe_rmp(&rk, 32000 - d0 * 95, k), pe_rmp(&rm, 30000 - d0 * 120, mk);
    b0 = softclip(bias);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
        x = clamp(x - t->dist_hp, -230000, 230000);         /* (x >> 2) * g fits 32 bits; the clip is flat out there */
        g = pe_rmp_next(&rg);                               /* (LIVEnPERF 2.4, QA: out of MULQ12R, which takes g twice:
                                                             * the ramp ran at double and past its end, clicks) */
        y = softclip(MULQ12R(x, g, 2) + bias) - b0;         /* (as (x >> 2) * g >> 10 in 32 bits: no overflow
                                                             * for loud poly; #4: rounded, no step of 4 x the drive) */
        k = pe_rmp_next(&rk);
        t->dist_lp1 += mulq15(y - t->dist_lp1, k);         /* two poles: tames the fizz */
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k);
        y = mulq15(t->dist_lp2, pe_rmp_next(&rm));
        if (xf)                                             /* (LIVEnPERF 2.2) the block DRIVE left or reached 0: a fade */
            y = b[i] + (((y - b[i]) * (xf > 0 ? i + 1 : (int32_t)CTL - 1 - i)) >> CTL_LOG2);
        b[i] = y;
    }
    if (xf < 0)
        t->dist_on = 0;
}

/* master: peak limiter in front of the soft clipper, a 35 ms hold then ~46 ms release (2.6), threshold where tanh is still nearly linear,
 * so chords get quieter instead of crushed. SLOOP 2.6: it looks one block ahead (lim_block): the output is the mix
 * CTL samples late (0.73 ms) and the gain glides over each block to what the loudest sample of it and of the next one
 * needs, so a hot kick or bass is already turned down when it comes. Before, the gain caught up in ~4 samples and the
 * first ones went through the tanh knee at up to 4x: a crackle on the beats with the MASTER up (in headphones most) */
#define LIM_T 18000
typedef struct {
    int32_t dl[CTL], dr[CTL];           /* the mix of the last block (the delay) */
    uint32_t w;                         /* its oldest sample (the next out) */
    int32_t env;                        /* the peak the gain fits under LIM_T (LIM_T: none) */
    int32_t g;                          /* the gain at the end of the last block, Q15 (32768: 1) */
    uint32_t hold;                      /* blocks before the release starts (LIM_HOLD after a peak near env) */
} lim_t;
/* (2.6, a whistle on loud basses) the release waits LIM_HOLD blocks after the last peak near the envelope: a held bass
 * (down to ~29 Hz, a period under 35 ms) keeps one gain, instead of the gain dipping and creeping back at every cycle
 * (a sawtooth at the bass's pitch with a corner at every block: tones around 1.4 kHz and up) */
#define LIM_HOLD 48u
#define LIM_REL 11                      /* the release after the hold: ~46 ms (12 before the hold: ~93 ms; the same loudness) */
static lim_t lim_dac = {.env = LIM_T, .g = 32768}, lim_usb = {.env = LIM_T, .g = 32768};
/* l, r: n (<= CTL) samples in; out: the n samples of CTL before, limited (before the knee) */
static void lim_block(lim_t *s, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, w = s->w;
    int32_t pk = 0, a, g0 = s->g, g1, dg, e = s->env;
    for (i = 0; i < CTL; i++) {                         /* the samples going out now and the ones after them (the
                                                         * rest of the delay, then this block): CTL ahead */
        a = s->dl[i] < 0 ? -s->dl[i] : s->dl[i], pk = a > pk ? a : pk;
        a = s->dr[i] < 0 ? -s->dr[i] : s->dr[i], pk = a > pk ? a : pk;
    }
    for (i = 0; i < n; i++) {
        a = l[i] < 0 ? -l[i] : l[i], pk = a > pk ? a : pk;
        a = r[i] < 0 ? -r[i] : r[i], pk = a > pk ? a : pk;
    }
    if ((int64_t)pk * 17 >= (int64_t)e * 16)           /* a peak within ~0.5 dB of the envelope: the hold again */
        s->hold = LIM_HOLD;
    if (s->hold)
        s->hold--;
    else if (e > LIM_T)                                 /* the release (after the hold), a block at a time */
        e -= (int32_t)((((int64_t)(e - LIM_T) * (int32_t)n) >> LIM_REL) + 1);
    if (e < LIM_T)
        e = LIM_T;
    if (pk > e)
        e = pk, s->hold = LIM_HOLD;
    s->env = e;
    g1 = e > LIM_T ? (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)e) : 32768;
    s->g = g1;
    dg = (g1 - g0) / (int32_t)(n ? n : 1u);             /* (towards 0: the gain never above both ends' bound) */
    for (i = 0; i < n; i++) {
        int32_t xl = s->dl[w], xr = s->dr[w], g = g0 + dg * (int32_t)(i + 1u);
        s->dl[w] = l[i], s->dr[w] = r[i];
        w = (w + 1u) & (CTL - 1u);
        if (i + 1u == n)
            g = g1;
        if (g < 32768) {                                /* (64-bit: |x| may be far above Q15. 2.6 fix: x >> 4 first cut
                                                         * the limited signal to 12 bits, a whistle on loud basses) */
            xl = (int32_t)(((int64_t)xl * g) >> 15);
            xr = (int32_t)(((int64_t)xr * g) >> 15);
        }
        l[i] = xl, r[i] = xr;
    }
    s->w = w;
}
static volatile uint8_t fx_lowcut;     /* settings: 12 dB/oct ~110 Hz for the small speaker */
static uint8_t flt_reso;               /* (2.7.2) menu AUDIO > FILTER RESO: 0..10, the track filter's resonance (fx.c
                                        * tflt_reso); 0 = the clean filter as before. One setting for every track's filter */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (It was rounded, and a rounded step of (x - dc) / 4096 stops moving at |x - dc| < 2048: a
 * constant offset of up to +-31 stayed at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = x * 64 - *dc + *err, d = e >> 12;   /* (Felucca #265: no shift of a negative) */
    *err = e - d * 4096;
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> 6;
    *err = e - d * 64;                              /* (Felucca #265) */
    *lc += d;
    return x - *lc;
}

/* the output stage: linear up to KNEE (a clean low end: no tanh harmonics on a loud sine), above it
 * a tanh knee with the same slope at the joint, to full scale */
#define KNEE 16384
static inline int32_t knee(int32_t x)
{
    int32_t a = x < 0 ? -x : x;
    if (a <= KNEE)
        return x;
    a = KNEE + (softclip((a - KNEE) * 2) >> 1);
    return x < 0 ? -a : a;
}

/* the USB audio input at full level (menu USB AUDIO = FULL): the same output stage with its own state,
 * fed as if MASTER were all the way up, so the recording level does not follow the knob. The DAC path
 * (master_pre, lim_dac) is untouched. audio.c sets usb_full_now for a render while the computer records. */
static uint8_t usb_full;                 /* menu USB AUDIO: 0 MASTER (follows the knob), 1 FULL (panel.c lights_word) */
static uint8_t usb_full_now;             /* this render fills usb_out (audio.c) */
static int32_t usb_out[2u * CTL];
/* the visualiser's input (audio.c fills the scope with it): the mix as if MASTER were all the way up, so the
 * picture does not follow the volume knob, even at 0 (2.4). The same soft knee as the output, no limiter state */
static int16_t vis_tap[2u * CTL];
static struct { int32_t dc[2], dce[2], lc[4], lce[4]; } uo;
/* LIVEnPERF 2.5 (Auditor): LOWCUT and OUTPUT MONO switched at once were a step of the output (LOWCUT let go: up to the
 * lows' whole peak). Now each fades over OUT_XF samples (~12 ms): out_w, its share at the block's end (0 off .. OUT_XF
 * on; -1: none yet), the same for the DAC and USB FULL. At rest: the same samples */
#define OUT_XF_LOG2 9u
#define OUT_XF (1 << OUT_XF_LOG2)
static int16_t out_w[2] = {-1, -1};      /* LOWCUT, MONO */
static inline int32_t out_mix(int32_t a, int32_t b, int32_t w) { return a + (int32_t)(((int64_t)(b - a) * w) >> OUT_XF_LOG2); }
static int32_t out_fade(uint32_t k, uint32_t on, uint32_t n, int32_t *d)   /* the share before the block, its step in *d */
{
    int32_t to = on ? OUT_XF : 0, w = out_w[k] < 0 ? to : out_w[k];
    *d = (to > w) - (to < w);
    out_w[k] = (int16_t)clamp(w + *d * (int32_t)n, 0, OUT_XF);
    return w;
}
static void master_pre_usb(int32_t *l, int32_t *r, int32_t w)   /* (USB AUDIO = FULL: its own state; w: LOWCUT's) */
{
    *l = dc_block(*l, &uo.dc[0], &uo.dce[0]);
    *r = dc_block(*r, &uo.dc[1], &uo.dce[1]);
    if (w) {
        int32_t x = *l, y = *r;
        *l = lowcut1(*l, &uo.lc[0], &uo.lce[0]);
        *l = lowcut1(*l, &uo.lc[1], &uo.lce[1]);
        *r = lowcut1(*r, &uo.lc[2], &uo.lce[2]);
        *r = lowcut1(*r, &uo.lc[3], &uo.lce[3]);
        if (w < OUT_XF)
            *l = out_mix(x, *l, w), *r = out_mix(y, *r, w);
    }
}

/* the output stage before the limiter: the DC blocker, the low cut (w: its share, out_w) */
static inline void master_pre(int32_t *l, int32_t *r, int32_t w)
{
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    if (w) {                          /* two one-pole high-passes, error feedback as dc_block (the */
        int32_t x = *l, y = *r;
        *l = lowcut1(*l, &lc_l1, &lce[0]);          /* rounded step stopped at |x - lc| < 32: an offset) */
        *l = lowcut1(*l, &lc_l2, &lce[1]);
        *r = lowcut1(*r, &lc_r1, &lce[2]);
        *r = lowcut1(*r, &lc_r2, &lce[3]);
        if (w < OUT_XF)                 /* (LIVEnPERF 2.5: fading in or out) */
            *l = out_mix(x, *l, w), *r = out_mix(y, *r, w);
    }
}



static uint32_t delay_samples(void)
{
    uint32_t s = dly_samples((uint32_t)song.g[G_DTIME]);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}
/* LIVEnPERF 2.0 (Jim on the FM-1 and the Pro, 2026-12-16: the BPM moved, the echoes glitched; DevOps measured it on
 * the delay's LEVEL alone): a new delay time (the BPM, TIME, a song loaded) jumped the read point from one sample to
 * the next. Now the old read fades out and the new one in over DLY_XF samples (~12 ms, no pitch glide); a time asked
 * for during a fade waits for its end. Nothing changes while the time stays: the same samples, bit for bit */
#define DLY_XF_LOG2 9u
static uint32_t dly_cur, dly_old, dly_xf;               /* the read point, the one it leaves, samples of fade left */
/* LIVEnPERF 2.2 (the Yei Edition's VOLUME click, 6c177684): the delay's REPEAT (and ECHO THROW / SPACE raising it) and
 * LEVEL were held for the block, a move a step at its edge (tests/lnp_ramp_test.c: 35 and 18 times the slope). Now
 * each goes from the last block's value (here; -1: none yet) to this one's, sample by sample. At rest: the same */
static int32_t dly_fb_last = -1, dly_mix_last;
/* LIVEnPERF 2.2: the reverb's SIZE (its lines' loop gain) and DAMP (their low-pass) and the chorus' DEPTH (where its
 * reads are) were held for the block: a move stepped what the lines take in (tests/lnp_ramp_test.c, a line as written:
 * SIZE up to 6 times the signal's slope, DAMP 4.5) and jumped the chorus' read points (a step of its output: 108
 * times). Now each goes from the last block's to this one's
 * over the block (rev_g_last, rev_k_last, cho_d_last; -1: none yet). At rest: the same */
static int32_t rev_g_last = -1, rev_k_last, cho_d_last;

/* LIVEnPERF 2.7 (the notes shed with the drums on): what comes after the mix (the three buses, then DUST, the PUNCH-IN,
 * the master's filter, level and limiter: post_fx, post_out) on the second core. It needs every unit mixed, so a block's
 * job does it for the block BEFORE: at a block's end this core leaves the dry mix, the sends and what the rest reads of
 * the song (fxq, pst: post_take), the next block's job takes them and its output is that block's. All of the sound is one
 * block (0.7 ms) later, the same samples (tests/lnp_fxlate_test.c). It is so whichever core does it (2ND CORE off, core 1
 * lost, core 1 with more to do), so the sound does not depend on that. While the job runs, all these write (fx, the
 * lines, wet_l, wet_r, rev_l, rev_r, dust, punch, djf, the limiters, fxq, pst) is that core's: this one touches it after
 * cpu1_wait only. (The first step, the Yei Edition's c1fx, had the buses alone there, their wet a block late.)
 * LNP_FXLATE=0: each block's in its own block, on this core, as 2.6 */
#ifndef LNP_FXLATE
#define LNP_FXLATE 1
#endif
static struct {
    int32_t sc[CTL], sd[CTL], sr[CTL];                  /* the sends: chorus, delay, reverb */
    uint32_t n, dl;                                     /* samples (0: nothing to render), the delay's time */
    int16_t dfdbk, dcolor, dmix, rsize, rdamp, crate, cdepth;   /* song.g's */
    int32_t thr;                                        /* ECHO THROW's glide (thr_dly) */
    uint8_t frz;                                        /* FREEZE (rev_frz) */
} fxq;
static struct {                                         /* what post_out reads: the block's dry mix and, as they were then, */
    int32_t l[CTL], r[CTL];
    int32_t *out;                                       /* (where this block's samples go) */
    uint32_t n, beat, clk;                              /* samples (0: nothing due); a beat, the place in it (PUNCH) */
    int32_t master;                                     /* song.master_q12 */
    int16_t dust, filt, fade;                           /* song.g's */
    uint8_t play, mute, pwet, lowcut, mono;             /* song.playing, lnp_mute, lnp_pwet, fx_lowcut, fx_mono */
    int8_t req;                                         /* punch.req */
} pst;
static void fx_take(uint32_t n)                         /* what the buses read of the song, with the block's sends */
{
    fxq.dl = delay_samples();
    fxq.dfdbk = (int16_t)song.g[G_DFDBK], fxq.dcolor = (int16_t)song.g[G_DCOLOR], fxq.dmix = (int16_t)song.g[G_DMIX];
    fxq.rsize = (int16_t)song.g[G_RSIZE], fxq.rdamp = (int16_t)song.g[G_RDAMP];
    fxq.crate = (int16_t)(song.g[G_CRATE] & 127), fxq.cdepth = (int16_t)song.g[G_CDEPTH];
    fxq.thr = thr_dly;
    fxq.n = n;
}

/* process the three buses for one block; the sends in (with fxq's values), wet out (stereo). The LFOs (chorus, reverb
 * line) are computed per block and ramped: no sine per sample */
#define HALF0(v) ((v) >= 0 ? (v) >> 1 : -(-(v) >> 1))   /* v / 2 towards zero */
static __attribute__((noinline)) void fx_render(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in,
                                                int32_t *wet_l, int32_t *wet_r, uint32_t n)
{
    uint32_t i, k, dl = fxq.dl;
    if (dl != dly_cur && !dly_xf) {                     /* (LIVEnPERF 2.0: the read point fades to the new time) */
        if (dly_cur)
            dly_old = dly_cur, dly_xf = 1u << DLY_XF_LOG2;
        dly_cur = dl;
    }
    dl = dly_cur;
    int32_t fb = fxq.dfdbk * 230, col = 2000 + fxq.dcolor * 240;
    if (fxq.thr && fb < 89 * 230)                       /* ECHO THROW: FDBK at least 70 %, gliding with it (2.6) */
        fb += ((89 * 230 - fb) * fxq.thr) >> 15;
    int32_t dmix = fxq.dmix * 258, fbr, dfb, dmr, ddm;   /* (LIVEnPERF 2.2: fbr, dmr ramped, << CTL_LOG2) */
    if (dly_fb_last < 0)
        dly_fb_last = fb, dly_mix_last = dmix;
    fbr = dly_fb_last << CTL_LOG2, dfb = fb - dly_fb_last, dmr = dly_mix_last << CTL_LOG2, ddm = dmix - dly_mix_last;
    dly_fb_last = fb, dly_mix_last = dmix;
    int32_t g = 17000 + fxq.rsize * 104, lpk = 32767 - fxq.rdamp * 200;   /* loop gain (RT60 ~0.4..4 s), damping */
    static uint8_t frz_on;                              /* the last block was held */
    uint32_t frz_in = fxq.frz && !frz_on;               /* (LIVEnPERF 2.6, SV26-01) FREEZE's first block: the loop goes up to the hold from its
                                                         * gain and damping (at once: a step in the lines, a tick a
                                                         * line later, and round for as long as it held) */
    int32_t frnd = fxq.frz && !frz_in ? 128 : 0;   /* FREEZE: what is in the lines stays there (below: no
                                                         * loss, rounded to nearest; 0: as always, bit for bit) */
    int32_t cdepth = fxq.cdepth * 6, gq, dgq, kq, dkq;
    int32_t ca0, ca1, cb0, cb1, ma, mb, dca, dcb;
    if (frz_in)
        g = lpk = 32767;
    frz_on = fxq.frz;
    if (rev_g_last < 0)
        rev_g_last = g, rev_k_last = lpk, cho_d_last = cdepth;
    cdepth = clamp(cdepth, cho_d_last - 6, cho_d_last + 6);   /* (LIVEnPERF 2.6, QA R26-01: a detent a block; the whole
                                                         * travel in one was the reads at 24 times their speed, a click) */
    gq = rev_g_last << CTL_LOG2, dgq = g - rev_g_last, kq = rev_k_last << CTL_LOG2, dkq = lpk - rev_k_last;
    rev_g_last = g, rev_k_last = lpk;
    if (fxq.frz)                                        /* (LIVEnPERF 2.6, QA FRZ-01: let go, the loop comes down from */
        rev_g_last = rev_k_last = 32767;                /* the hold to its gain over a block: was a step, a tick) */
    const uint32_t L0 = REV_LINE[0] + REV_MOD + 2u, B1 = L0, B2 = B1 + REV_LINE[1], B3 = B2 + REV_LINE[2];
    {   /* the chorus' two read points (Q8 samples back) and line 0's extra length, at both ends of the block */
        int32_t s0 = osc_sine(fx.cho_ph), s1, m0 = osc_sine(fx.rev_ph), m1;
        fx.cho_ph += LFO_INC[fxq.crate];
        fx.rev_ph += LFO_INC[30];
        s1 = osc_sine(fx.cho_ph);
        m1 = osc_sine(fx.rev_ph);
        ca0 = (400 << 8) + ((s0 + 32768) * cho_d_last >> 8), ca1 = (400 << 8) + ((s1 + 32768) * cdepth >> 8);
        cb0 = (400 << 8) + ((32767 - s0) * cho_d_last >> 8), cb1 = (400 << 8) + ((32767 - s1) * cdepth >> 8);
        cho_d_last = cdepth;                            /* (LIVEnPERF 2.2: from the last block's DEPTH) */
        ma = (REV_MOD << 8) + ((m0 * REV_MOD) >> 7), mb = (REV_MOD << 8) + ((m1 * REV_MOD) >> 7);
        dca = (ca1 - ca0) >> CTL_LOG2, dcb = (cb1 - cb0) >> CTL_LOG2;
    }
    for (i = 0; i < n; i++) {
        int32_t yl, yr, x, a, o0, o1, o2, o3;
        /* chorus: two modulated short delays, 5..15 ms, the LFO half a turn apart: left and right move apart */
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
        {
            int32_t r0 = ca0 + dca * (int32_t)i, r1 = cb0 + dcb * (int32_t)i;
            uint32_t i0 = (uint32_t)r0 >> 8, i1 = (uint32_t)r1 >> 8;
            int32_t c0 = cho_buf[(fx.cho_w - i0) & (CHO_LEN - 1u)], c1 = cho_buf[(fx.cho_w - i0 - 1u) & (CHO_LEN - 1u)];
            int32_t d0 = cho_buf[(fx.cho_w - i1) & (CHO_LEN - 1u)], d1 = cho_buf[(fx.cho_w - i1 - 1u) & (CHO_LEN - 1u)];
            yl = (c0 + (((c1 - c0) * (r0 & 255)) >> 8)) << 1;
            yr = (d0 + (((d1 - d0) * (r1 & 255)) >> 8)) << 1;
        }
        fx.cho_w++;
        /* delay with a low-passed feedback (in the middle) */
        x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)];
        if (dly_xf) {                                   /* (LIVEnPERF 2.0: the old read fading out) */
            int32_t xo = dly_buf[(fx.dly_w - dly_old) & (DLY_LEN - 1u)];
            dly_xf--;
            x += ((xo - x) * (int32_t)dly_xf) >> DLY_XF_LOG2;
        }
        fx.dly_lp += mulq15(x - fx.dly_lp, col);
        dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
            (int16_t)clamp((dly_in[i] >> 1) + mulq15(fx.dly_lp, fbr >> CTL_LOG2), -32768, 32767);
        fx.dly_w++;
        x = mulq15(x << 1, dmr >> CTL_LOG2);
        fbr += dfb, dmr += ddm;
        yl += x;
        yr += x;
        /* reverb: two diffusers, then the four lines */
        a = mulq15(clamp(rev_in[i], -165000, 165000), 13000);   /* (LIVEnPERF 2.4: 32 bits; past it the sign turned) */
        {
            int16_t *c = rev_ap;
            for (k = 0; k < 2u; k++) {
                int32_t b = c[fx.ap_i[k]], v = a + (b >> 1);
                c[fx.ap_i[k]] = (int16_t)clamp(v, -32768, 32767);
                a = b - (v >> 1);
                if (++fx.ap_i[k] >= REV_AP[k])
                    fx.ap_i[k] = 0;
                c += REV_AP[k];
            }
        }
        {
            int16_t *c = rev_line;
            int32_t s0, s1, d0, d1, r = ma + (((mb - ma) * (int32_t)i) >> CTL_LOG2);   /* (between the two: never below 0) */
            uint32_t ri = fx.line_i[0] + ((uint32_t)r >> 8), rj;
            if (ri >= L0)                                   /* (the oldest sample is at line_i: reading */
                ri -= L0;                                   /* past it shortens line 0 by 0..2 REV_MOD) */
            rj = ri + 1u >= L0 ? 0u : ri + 1u;
            o0 = c[ri] + (((c[rj] - c[ri]) * (r & 255) + frnd) >> 8);
            o1 = c[B1 + fx.line_i[1]];
            o2 = c[B2 + fx.line_i[2]];
            o3 = c[B3 + fx.line_i[3]];
            s0 = o0 + o1, d0 = o0 - o1, s1 = o2 + o3, d1 = o2 - o3;   /* Hadamard / 2: each feeds all four */
            if (!frnd) {
                lpk = kq >> CTL_LOG2, g = gq >> CTL_LOG2;   /* (LIVEnPERF 2.2: SIZE and DAMP ramped) */
                                                        /* (LIVEnPERF 2.4: clamped, 32 bits: full lines turned the sign) */
                fx.line_lp[0] += mulq15(clamp(((s0 + s1) >> 1) - fx.line_lp[0], -65535, 65535), lpk);
                fx.line_lp[1] += mulq15(clamp(((d0 + d1) >> 1) - fx.line_lp[1], -65535, 65535), lpk);
                fx.line_lp[2] += mulq15(clamp(((s0 - s1) >> 1) - fx.line_lp[2], -65535, 65535), lpk);
                fx.line_lp[3] += mulq15(clamp(((d0 - d1) >> 1) - fx.line_lp[3], -65535, 65535), lpk);
                c[fx.line_i[0]] = (int16_t)clamp(mulq15(fx.line_lp[0], g) + a, -32768, 32767);
                c[B1 + fx.line_i[1]] = (int16_t)clamp(mulq15(fx.line_lp[1], g) - a, -32768, 32767);
                c[B2 + fx.line_i[2]] = (int16_t)clamp(mulq15(fx.line_lp[2], g) + a, -32768, 32767);
                c[B3 + fx.line_i[3]] = (int16_t)clamp(mulq15(fx.line_lp[3], g) - a, -32768, 32767);
            } else {                                    /* FREEZE: a loop gain of exactly 1, so no rounding that
                                                         * leans one way (a DC that would grow while held): the
                                                         * halves towards zero, no damping or gain multiply */
                fx.line_lp[0] = HALF0(s0 + s1), fx.line_lp[1] = HALF0(d0 + d1);
                fx.line_lp[2] = HALF0(s0 - s1), fx.line_lp[3] = HALF0(d0 - d1);
                c[fx.line_i[0]] = (int16_t)clamp(fx.line_lp[0] + a, -32768, 32767);
                c[B1 + fx.line_i[1]] = (int16_t)clamp(fx.line_lp[1] - a, -32768, 32767);
                c[B2 + fx.line_i[2]] = (int16_t)clamp(fx.line_lp[2] + a, -32768, 32767);
                c[B3 + fx.line_i[3]] = (int16_t)clamp(fx.line_lp[3] - a, -32768, 32767);
            }
            gq += dgq, kq += dkq;
            if (++fx.line_i[0] >= L0) fx.line_i[0] = 0;
            if (++fx.line_i[1] >= REV_LINE[1]) fx.line_i[1] = 0;
            if (++fx.line_i[2] >= REV_LINE[2]) fx.line_i[2] = 0;
            if (++fx.line_i[3] >= REV_LINE[3]) fx.line_i[3] = 0;
        }
        wet_l[i] = yl + o0 + o2;
        wet_r[i] = yr + o1 - o3;
        rev_l[i] = o0 + o2;
        rev_r[i] = o1 - o3;
    }
}

/* one block of the whole mix (shared with tests/hostsim.c): events -> each part
 * -> dist -> SLICER -> level / pan / sends -> drums (-> SLICER) -> buses -> master; out: stereo Q15.
 * The parts and the drums are render units (mix_units below), each adding into an accumulator set: the dry
 * mix and the three sends. Core 0 renders its units into acc[0] and core 1 (cpu1.h) its share into acc[1],
 * added before the buses: integer sums commute, so the output is the same, bit for bit, whatever the split
 * (tests/regress.c gives the golden hashes under every mode of the host double: tests/cpu1_modes.sh). */
static void events_block(uint32_t n);                    /* seq.c */
typedef struct { int32_t l[CTL], r[CTL], sc[CTL], sd[CTL], sr[CTL]; } mixacc_t;   /* dry L, R; chorus, delay, reverb sends */
static mixacc_t acc[2] __attribute__((section(".lowram")));          /* core 0's, core 1's (.lowram: app.ld, main.c) */
static int32_t wet_l[CTL], wet_r[CTL];
static int32_t part_buf[2][CTL] __attribute__((section(".lowram")));   /* a part's scratch, one per core */
static int32_t drum_buf[4][CTL] __attribute__((section(".lowram")));   /* the drums through the drum track's FILTER: L, R,
                                                                        * reverb, delay */

/* ---- mute / solo: a track that goes silent fades out over ~6 ms (and back in) */
#define MUTE_STEP 4096                                  /* Q15 per block: 8 blocks */
static int32_t gain_next(track_t *t)                    /* the track's mute gain at the end of this block */
{
    int32_t to = trk_silent(t) ? 32767 : 0, a = t->att;
    t->att = a < to ? (to - a > MUTE_STEP ? a + MUTE_STEP : to) : (a - to > MUTE_STEP ? a - MUTE_STEP : to);
    return 32767 - t->att;
}

/* ---- DUCK: every kick (the drum track's KICK / KICK 2) dips the synth parts, which come back over an
 * eighth note: depth G_DUCK, the curve (1 - t / T)^2. drum_on sets drums.kick. */
static struct {
    uint32_t t;                                         /* units since the kick */
    int32_t g0, g1;                                     /* the parts' gain at the block start, end (Q15) */
} duck = {0xFFFFFFFFu, 32767, 32767};

static void duck_block(uint32_t adv)
{
    int32_t depth = song.g[G_DUCK] * 258, x;
    uint32_t len = BEAT_U / 2u;
    duck.g0 = duck.g1;
    if (drums.kick) {
        drums.kick = 0;
        duck.t = 0;
    }
    if (!depth || duck.t >= len) {
        duck.g1 = 32767;
        return;
    }
    x = 32767 - (int32_t)((duck.t << 10) / (len >> 5));      /* 1 - t / T, Q15 (t < len < 2^21) */
    if (x < 0)
        x = 0;
    duck.g1 = 32767 - mulq15(depth, mulq15(x, x));
    duck.t = duck.t + adv < duck.t ? 0xFFFFFFFFu : duck.t + adv;
}

/* ---- the DJ filter: v < 0 a low-pass closing, > 0 a high-pass opening, 0 off. The cutoff glides
 * to the knob (no zipper); at 0 it opens fully, then the filter is bypassed. On the master (G_FILT)
 * and, SLOOP 2.4, on each track (P_TFLT: a synth part's mono signal, the drum track's left, right,
 * reverb send and, 2.5, delay send) */
typedef struct {
    int32_t cut;                                        /* now, 0..127 << 8 (CUTOFF_HZ index) */
    int8_t mode;                                        /* -1 LP, 1 HP, 0 off */
    uint8_t seed;                                       /* (2.6) bit per channel: the LP's state from its next sample */
    uint8_t xo;                                         /* LIVEnPERF 2.2: blocks left of the fade to off (DJF_XO) */
    uint8_t xi;                                         /* blocks left of the fade into the low-pass (DJF_XO) */
    int32_t z[4][2];                                    /* the SVF states, per channel */
    uint8_t up[4];                                      /* (LIVEnPERF 2.6) per channel: its states 64 times finer (djf_fine) */
    int32_t e[4][2];                                    /* (LIVEnPERF 2.6) djf_lp's: under a step, what its shifts left */
} djf_t;
static djf_t djf, tflt[NTRK];

/* (2.7.2) the track filter's SVF resonance (tsvf_coef's reso) for the FILTER RESO setting: 40 (clean, as the filter
 * always was) at 0, up to 110 at 10 (a strong but still stable peak; tflt_run leaves 4x headroom for it). The master
 * DJ filter (G_FILT) and the tape TONE keep the fixed 40. */
static int32_t tflt_reso(void) { return 40 + (int32_t)(flt_reso > 10u ? 10u : flt_reso) * 7; }
/* LIVEnPERF 2.2 (Jim: no click from any control): the filter went off at once when it reached open (back to the
 * centre), and a move across the centre switched it to the other side at once: a step of the output (the high-pass,
 * open at its lowest cutoff, still takes the lows away: up to 67 times the signal's slope on the 808 kick through
 * the drum track's FILTER, tests/lnp_ramp_test.c). Now at open it fades to the signal over DJF_XO blocks (5.8 ms), and
 * across the centre it first opens, fades out, then starts on the other side (from off: as from the centre) */
#define DJF_XO 8u
#define DJF_XO_LOG2 (3u + CTL_LOG2)                     /* (log2 of DJF_XO * CTL: change them together) */
_Static_assert(1u << DJF_XO_LOG2 == DJF_XO * CTL, "DJF_XO_LOG2 is log2(DJF_XO * CTL)");
#define DJF_ACROSS 1536                                 /* LIVEnPERF 2.2 (the audit's L2): the glide to open when the knob
                                                         * is on the other side, 4 x 384: from the end ~15 blocks, 11 ms
                                                         * (was ~59, 43 ms), then the fade's 8 */
/* the knob v -> this block's coefficients in *c; 0 = bypassed (nothing to do). reso: tsvf_coef's resonance */
static int djf_block(djf_t *f, int32_t v, tsvf_t *c, int32_t reso)
{
    int32_t to, st;
    if (f->xo && !--f->xo)                              /* (LIVEnPERF 2.2) faded to the signal: off */
        f->mode = 0;
    if (f->xi)
        f->xi--;
    if (v < 0 && !f->mode) {                            /* (switching side: from off, 2.2) */
        f->mode = -1;
        f->cut = 127 << 8;
        memset(f->z, 0, sizeof f->z), memset(f->e, 0, sizeof f->e);
        f->xi = DJF_XO;                                 /* (its lag, about a sample, came at once: a tick on a bass) */
        f->seed = 15;                                   /* (2.6) the low-pass starts where the signal is: from rest
                                                         * its output began at 0 under a sounding note (a click) */
    } else if (v > 0 && !f->mode) {
        f->mode = 1;
        f->cut = 0;
        memset(f->z, 0, sizeof f->z), memset(f->e, 0, sizeof f->e);
    }
    if (!f->mode)
        return 0;
    to = f->mode < 0 ? (v < 0 ? (127 << 8) + v * 90 * 4 : 127 << 8) : (v > 0 ? v * 90 * 4 : 0);
    st = (f->mode < 0 ? v > 0 : v < 0) ? DJF_ACROSS : 384;   /* ~1.5 index a block; LIVEnPERF 2.2: across the centre
                                                         * 4 times that, to open (then the fade, then the other side) */
    f->cut += clamp(to - f->cut, -st, st);
    if (!f->xo && (f->mode < 0 ? v >= 0 : v <= 0) && f->cut == to)
        f->xo = (uint8_t)(DJF_XO - f->xi), f->xi = 0;   /* fully open again: off, after the fade (LIVEnPERF 2.2;
                                                         * from the share the fade in had reached) */
    tsvf_coef(c, f->cut, reso);
    return 1;
}
/* the knob v taken at once, the filter from rest: for a part that starts to sound again */
static void tflt_snap(djf_t *f, int32_t v)
{
    if ((f->mode < 0 ? -1 : f->mode > 0) == (v < 0 ? -1 : v > 0) && (!v || f->cut == (v < 0 ? (127 << 8) + v * 90 * 4 : v * 90 * 4)))
        return;                                         /* already there: the same samples */
    memset(f, 0, sizeof *f);
    f->mode = (int8_t)(v < 0 ? -1 : v > 0);
    f->cut = v < 0 ? (127 << 8) + v * 90 * 4 : v * 90 * 4;
}
/* LIVEnPERF 2.6 (QA, RUIDO-03): tsvf_lp with what its two shifts cut off kept for the next sample (e), so the mean is exact.
 * tsvf_lp cut the states to whole steps: to the left a value stayed in the low-pass after a note, cut at once by the track's
 * last block (a tick, up to -36 dB under full scale at TONE -63), and on both sides the floor rose (-70 dB). In 32 bits, as
 * tsvf_lp: the 64-bit one (states 6 bits finer) took a note away on the FM-1 where there had been room (DevOps, 386db657);
 * against the exact filter this one's error is 0.5 of a step rms, that one's 0.3, tsvf_lp's up to 130 */
static inline int32_t djf_lp(const tsvf_t *c, int32_t in, int32_t *ic1, int32_t *ic2, int32_t *e)
{
    int32_t v3 = in - *ic2;
    int32_t t1 = c->a1 * *ic1 + c->a2 * v3 + e[0], t2 = c->a2 * *ic1 + c->a3 * v3 + e[1];
    int32_t v1 = t1 >> 13, v2 = *ic2 + (t2 >> 13);
    e[0] = t1 & 8191, e[1] = t2 & 8191;
    *ic1 = clamp(2 * v1 - *ic1, -150000, 150000);
    *ic2 = clamp(2 * v2 - *ic2, -150000, 150000);
    return v2;
}
/* n samples of channel ch through the filter (x within +-140000) */
static void djf_run(djf_t *f, const tsvf_t *c, int32_t *b, uint32_t n, uint32_t ch)
{
    uint32_t i;
    int32_t *z = f->z[ch];
    int32_t s[2], e[2];                                 /* (LIVEnPERF 2.6: the states in registers for the block) */
    if ((f->seed >> ch) & 1u) {
        f->seed &= (uint8_t)~(1u << ch);
        if (f->mode < 0 && n) {
            z[0] = 0;                                   /* at rest on this input: the output is it (DC: exact) */
            z[1] = clamp(b[0], -140000, 140000);
        }
    }
    s[0] = z[0], s[1] = z[1], e[0] = f->e[ch][0], e[1] = f->e[ch][1];
    for (i = 0; i < n; i++) {
        int32_t x = clamp(b[i], -140000, 140000), y = djf_lp(c, x, &s[0], &s[1], e);
        y = f->mode < 0 ? y : x - y;
        if (f->xo)                                      /* (LIVEnPERF 2.2) to the signal, sample by sample (w: 1023 ..
                                                         * 0, DJF_XO_LOG2 bits); blended with the clamped x, b[i] - x
                                                         * added back: no 32-bit overflow however loud b[i] is */
            y = x + (((y - x) * (int32_t)((f->xo - 1u) * CTL + CTL - 1u - i)) >> DJF_XO_LOG2) + (b[i] - x);
        else if (f->xi)                                 /* from the signal into the low-pass (w: 0 .. 255) */
            y = b[i] + (((y - b[i]) * (int32_t)((DJF_XO - f->xi) * CTL + i)) >> DJF_XO_LOG2);   /* (|y - b[i]| < 2^23) */
        b[i] = y;
    }
    z[0] = s[0], z[1] = s[1], f->e[ch][0] = e[0], f->e[ch][1] = e[1];
}
/* LIVEnPERF 2.6 (QA, Jim on the FM-1: a whistle as DRY PLUCK ends, TONE -40): in whole steps the states never came to rest
 * under a quiet signal and rang at the cutoff, +-1 step. A quiet block is filtered 64 times finer. pk: the block's peak in
 * the filter's range; 1: finer (in << 6, out >> 6), the states taken there and back with it */
static int djf_fine(djf_t *f, uint32_t ch, int32_t pk)
{
    int32_t *z = f->z[ch], a = z[0] < 0 ? -z[0] : z[0], k = z[1] < 0 ? -z[1] : z[1];
    a = k > a ? k : a;
    if (f->up[ch] && (pk > 500 || a > 100000))          /* louder: whole steps again (a: well inside djf_lp's +-150000) */
        z[0] = (z[0] + 32) >> 6, z[1] = (z[1] + 32) >> 6, f->up[ch] = 0;
    else if (!f->up[ch] && pk < 250 && a < 1000)
        z[0] = z[0] * 64 + (f->e[ch][0] >> 7), z[1] = z[1] * 64 + (f->e[ch][1] >> 7), f->up[ch] = 1;
    return f->up[ch];
}
/* a track's filter on a signal at 4x its level (b >> 2 into the filter's range, back << 2) */
static void tflt_run(djf_t *f, const tsvf_t *c, int32_t *b, uint32_t n, uint32_t ch)
{
    uint32_t i;
    int32_t pk = 0, a;
    for (i = 0; i < n; i++)
        a = b[i] < 0 ? -b[i] : b[i], pk = a > pk ? a : pk;
    if (djf_fine(f, ch, pk >> 2)) {
        for (i = 0; i < n; i++)
            b[i] *= 16;
        djf_run(f, c, b, n, ch);
        for (i = 0; i < n; i++)
            b[i] = (b[i] + 8) >> 4;
        return;
    }
    for (i = 0; i < n; i++)
        b[i] >>= 2;
    djf_run(f, c, b, n, ch);
    for (i = 0; i < n; i++)
        b[i] <<= 2;
}

/* INSERT (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, Discussions #78 and #177): one effect per track, after DIST
 * and before the SLICER, with a dry / wet MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C
 * (P_IA .. P_IC, what they mean: params.c ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing as the old samplers), LPF (two one-pole low-passes at F_CUTOFF after them);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): four all-pass stages, mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (a squared
 *                        triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH 127), feedback
 *                        0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter).
 * The drum track (SLOOP): its left, right, reverb send and delay send each through their own state, the same settings
 * (fx.c mix_block). State in RAM (.bss): 580 B a channel; noinline, its own loops */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_N };
_Static_assert(IT_N == sizeof N_ITYPE / sizeof N_ITYPE[0], "the INSERT's types as params.c names them");
#define IL_LEN 256u                     /* FLANG / CHOR: the line, samples (a power of 2: masked) */
#define PH_ST 4u                        /* PHASR: all-pass stages (two notches, the classic pedal's) */
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
/* PHASR: the stages' coefficient over the sweep (Q14), 33 points */
static const int16_t PH_A[33] = {
    -16038, -15998, -15955, -15906, -15853, -15793, -15727, -15653, -15572, -15481, -15381, -15270, -15147, -15012,
    -14862, -14696, -14514, -14313, -14092, -13849, -13582, -13290, -12970, -12621, -12240, -11825, -11375, -10886,
    -10356, -9784, -9166, -8500, -7783,
};
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint32_t ph;                        /* the sweep's phase */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    int32_t px[PH_ST], py[PH_ST], fb;   /* PHASR: each stage's last input and output, the fed back */
                                        /* (LIVEnPERF 2.5: SOFT .. FUZZ keep LEVEL in fb, PHASR .. CHOR FDBK in lp2 and
                                         * DEPTH in lp1, each as the last block left it: ins_run, ins_swept) */
    int32_t ax;                         /* (LIVEnPERF 1.1) SOFT .. FUZZ: the shape's last input (ADAA) */
    int16_t line[IL_LEN];               /* FLANG / CHOR, at a quarter (headroom) */
} ins_t;
/* (in .bss, not the pool: tools/build.py keeps 8 KiB of the pool spare; RAM has room) */
static ins_t ins[NPART + 4u];                    /* the parts; the drum track's L, R, REV, DLY */

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }   /* MIX -> Q15 */
static inline int32_t ins_mix(int32_t x, int32_t y, int32_t w) { return w == 32768 ? y : x + mulq16(y - x, (uint32_t)w << 1); }
static inline uint32_t ins_tri(uint32_t q) { uint32_t t = q >> 16; return t < 32768u ? t << 1 : (65535u - t) << 1; }
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)];
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE) */
static inline int32_t ins_shape(uint32_t ty, int32_t v, uint32_t sh)
{
    switch (ty) {
    case IT_SOFT:
        return softclip(v);
    case IT_HARD:
        return clamp(v, -24000, 24000);
    case IT_FOLD: {
        int32_t u = (int32_t)((uint32_t)(v + 16384) & 0xFFFFu) - 32768;   /* a triangle of period 65536: +-16384 */
        u = 16384 - (u < 0 ? -u : u);
        return u + (u >> 1);                            /* x 1.5 (no divide) */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000 : v) : softclip(v) >> 1;
    case IT_CRUSH:                                      /* sh: 16 - BITS; to the nearest step */
        return sh ? ((v + (1 << (sh - 1u))) >> sh) << sh : v;
    default:
        return v;
    }
}
/* (LIVEnPERF 1.1, Jim 2026-12-11: antialiasing) SOFT .. FUZZ with first-order antiderivative antialiasing (ADAA):
 * the shape's mean between the last input and this one, (F(x1) - F(x0)) / (x1 - x0), F the shape's integral; inputs
 * closer than 32: the shape at their middle. Half a sample later than before; the harmonics past Nyquist that folded
 * back as inharmonic tones mostly gone. TANH_LC (tools/gen_tables.py): the integral of TANH_Q15 (SOFT, FUZZ's lower half) */
static int64_t ins_lnc(int32_t x)                       /* the integral of softclip from 0 to x (even) */
{
    uint32_t a = (uint32_t)(x < 0 ? -x : x), i = a >> 8, r = a & 255u;
    if (i >= 256u)
        return (int64_t)TANH_LC[256] + (int64_t)TANH_Q15[256] * (a - 65536u);
    return (int64_t)TANH_LC[i] + (int32_t)(TANH_Q15[i] * r) + (int32_t)(((TANH_Q15[i + 1u] - TANH_Q15[i]) * (int32_t)(r * r)) >> 9);
}
static int64_t ins_aint(uint32_t ty, int32_t v)         /* the integral of ins_shape(ty, .) from 0 to v */
{
    int64_t q = (int64_t)v * v >> 1;
    switch (ty) {
    case IT_SOFT:
        return ins_lnc(v);
    case IT_HARD:
        return v > 24000 || v < -24000 ? 24000LL * (v < 0 ? -v : v) - 288000000LL : q;
    case IT_FOLD: {                                     /* the triangle's integral: one period's is 0 */
        int64_t pp = (int64_t)((uint32_t)(v + 16384) & 0xFFFFu), g;
        g = pp < 32768 ? (pp * pp >> 1) - 16384 * pp : 49152 * (pp - 32768) - ((pp * pp - 1073741824LL) >> 1);
        return g + (g >> 1);                            /* x 1.5 as the shape */
    }
    case IT_FUZZ:
        return v > 0 ? (v > 20000 ? 20000LL * v - 200000000LL : q) : ins_lnc(v) >> 1;
    default:
        return q;
    }
}
static inline int32_t ins_adaa(uint32_t ty, int32_t x0, int32_t x1)
{
    int32_t d = x1 - x0;
    int64_t num;
    uint32_t k = 0;
    if (d < 32 && d > -32)
        return ins_shape(ty, x0 + (d >> 1), 0);
    num = ins_aint(ty, x1) - ins_aint(ty, x0);          /* |num| <= 36864 |d|: a mean within the shape's range */
    while (d > 65535 || d < -65535)                     /* (32-bit divide: both scaled down together) */
        d >>= 1, k++;
    return (int32_t)(num >> k) / d;
}

static inline uint32_t ins_bits_sh(int32_t a) { return 15u - (uint32_t)(clamp(a, 0, 127) >> 3); }   /* BITS 1..16 */

/* LIVEnPERF 2.5 (Auditor): LEVEL, FDBK and FLANG's and CHOR's DEPTH were held for the block, a knob turned a step at its
 * edge. Now LEVEL and FDBK glide as the track's LEVEL (mix_glide), ramped in the block, DEPTH at INS_DSTEP a block (all
 * of it in 46 ms: the read points never jump). At rest: the same samples */
#define INS_DSTEP 1024                  /* DEPTH, Q9 */
static inline void ins_rmp(pe_rmp_t *r, int32_t *was, int32_t v)
{
    int32_t a = *was < 0 ? v : *was;    /* (-1: just started) */
    pe_rmp(r, a, *was = mix_glide(a, v));
}
/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF. The state
 * in locals for the block (b may alias it as far as the compiler knows: no load / store a sample), written back */
static __attribute__((noinline)) void ins_drive(ins_t *s, const int16_t *p, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, ty = s->type, sh = ins_bits_sh(p[P_IA]);
    uint32_t hold = INS_HOLD[clamp(p[P_IB], 0, 127) >> 3];
    int32_t a = clamp(p[P_IA], 0, 127), g = 4096 + a * a * 3;   /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t w = s->w, lp1 = s->lp1, lp2 = s->lp2, x, y, v;
    if (ty == IT_CRUSH) {
        uint32_t k = (uint32_t)ins_lpk(p[P_IC]), cnt = s->cnt;
        int32_t hd = s->hold;
        for (i = 0; i < n; i++) {
            x = b[i];
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            if (!cnt) {
                hd = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                cnt = hold;
            }
            cnt--;
            y = hd << 4;                                /* (x16: the low cutoffs' rounding leaves no offset) */
            v = mulq16(y - lp1, k);                     /* LPF: two one-pole low-passes */
            y = v + lp1;
            lp1 = y + v;
            v = mulq16(y - lp2, k);
            y = v + lp2;
            lp2 = y + v;
            b[i] = ins_mix(x, (y + 8) >> 4, w);
        }
        s->cnt = (uint8_t)cnt;
        s->hold = hd;
    } else {
        uint32_t k = (uint32_t)ins_lpk(p[P_IB]);
        int32_t hp = s->hp, dc = s->dc, ax = s->ax;
        pe_rmp_t rl;
        ins_rmp(&rl, &s->fb, LEVEL_Q12[p[P_IC] & 127]);
        for (i = 0; i < n; i++) {
            x = b[i];
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            hp += ((x << 8) - hp) >> 8;                 /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (hp >> 8), -230000, 230000);
            v = ((v >> 3) * g) >> 9;                    /* (>> 3 first: 32 bits) */
            y = ins_adaa(ty, ax, v) << 4;               /* (x16 as CRUSH) */
            ax = v;
            v = mulq16(y - lp1, k);                     /* TONE: two one-pole low-passes */
            y = v + lp1;
            lp1 = y + v;
            v = mulq16(y - lp2, k);
            y = v + lp2;
            lp2 = y + v;
            y = (((y + 8) >> 4) * pe_rmp_next(&rl)) >> 12;   /* LEVEL */
            dc += ((y << 8) - dc) >> 9;                 /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            b[i] = ins_mix(x, y - (dc >> 8), w);
        }
        s->hp = hp;
        s->dc = dc;
        s->ax = ax;
    }
    s->w = w;
    s->lp1 = lp1;
    s->lp2 = lp2;
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per state), DEPTH, FDBK; the state in locals for the block */
static __attribute__((noinline)) void ins_swept(ins_t *s, const int16_t *p, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[clamp(p[P_IA], 0, 127)] / CTL, dep = (uint32_t)clamp(p[P_IB], 0, 127);
    int32_t c = clamp(p[P_IC], 0, 127), w = s->w, dc = s->dc;
    pe_rmp_t rf, rd;                                    /* (LIVEnPERF 2.5) FDBK, DEPTH */
    int32_t d1 = (int32_t)dep << 9, d0 = s->lp2 < 0 ? d1 : s->lp1;
    s->lp1 = d0 + clamp(d1 - d0, -INS_DSTEP, INS_DSTEP);
    pe_rmp(&rd, d0, s->lp1);
    ins_rmp(&rf, &s->lp2, c * (s->type == IT_PHASER ? 180 : s->type == IT_CHORUS ? 103 : 219));   /* 0 .. 0.7, 0.4, 0.85, Q15 */
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = ins_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fb = s->fb;
        int32_t x0 = s->px[0], x1 = s->px[1], x2 = s->px[2], x3 = s->px[3];
        int32_t y0 = s->py[0], y1 = s->py[1], y2 = s->py[2], y3 = s->py[3];
        _Static_assert(PH_ST == 4u, "ins_swept: four all-pass stages");
        for (i = 0; i < n; i++) {
            int32_t x = b[i], u = clamp((x + 4) >> 3, -16383, 16383) + ((fb * pe_rmp_next(&rf) + 16384) >> 15), y;
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            /* y = a (u - y1) + u1, four times */
            y = clamp(x0 + ((a * (u - y0) + 8192) >> 14), -65535, 65535), x0 = u, y0 = y, u = y;
            y = clamp(x1 + ((a * (u - y1) + 8192) >> 14), -65535, 65535), x1 = u, y1 = y, u = y;
            y = clamp(x2 + ((a * (u - y2) + 8192) >> 14), -65535, 65535), x2 = u, y2 = y, u = y;
            y = clamp(x3 + ((a * (u - y3) + 8192) >> 14), -65535, 65535), x3 = u, y3 = y;
            fb = clamp(y, -32767, 32767);
            y <<= 2;                                    /* (y: at an eighth) */
            dc += ((y << 8) - dc) >> 9;                 /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
            b[i] = ins_mix(x, (x >> 1) + y - (dc >> 8), w);   /* (dry + all-passed) / 2 */
        }
        s->px[0] = x0, s->px[1] = x1, s->px[2] = x2, s->px[3] = x3;
        s->py[0] = y0, s->py[1] = y1, s->py[2] = y2, s->py[3] = y3;
        s->fb = fb;
        s->ph += n * inc;
    } else {
        int32_t chorus = s->type == IT_CHORUS;
        uint32_t ph = s->ph, wp = s->wp;
        int32_t lr = s->hold;                           /* LIVEnPERF 2.4 (Auditor): into the empty line over 256 samples
                                                         * (at once, the first echo was a step) */
        int16_t *line = s->line;
        for (i = 0; i < n; i++, ph += inc) {
            int32_t x = b[i], r0, r1, v, fr, dp = pe_rmp_next(&rd);   /* (dp: DEPTH, Q9) */
            uint32_t d;                                 /* the delay, Q16 samples */
            w += clamp(tw - w, -SL_SLOPE, SL_SLOPE);
            if (chorus) {
                d = (uint32_t)((140 << 16) + (int32_t)(((int64_t)(osc_sine(ph) * 50) * dp) >> 14));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t tr = ins_tri(ph), sw = (tr * tr) >> 16;   /* longer near the short end */
                d = (11u << 16) + 209u * (((sw >> 1) * ((uint32_t)dp * 129u >> 7)) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = line[r0] + (((line[r1] - line[r0]) * fr) >> 15);
            x >>= 2;
            if (lr < 256)
                x = (int32_t)((int64_t)x * lr++ >> 8);
            line[wp] = (int16_t)clamp(x + softclip(mulq15(v, pe_rmp_next(&rf))), -32767, 32767);
            wp = (wp + 1u) & (IL_LEN - 1u);
            v <<= 1;                                    /* (v: at a quarter) */
            dc += ((v << 8) - dc) >> 9;                 /* DC blocker (the line's clip on a loud lopsided wave) */
            x = b[i];
            b[i] = ins_mix(x, (x >> 1) + v - (dc >> 8), w);   /* (dry + delayed) / 2 */
        }
        s->hold = lr;
        s->ph = ph;
        s->wp = (uint16_t)wp;
    }
    s->w = w;
    s->dc = dc;
}

/* the INSERT of the settings p on one channel b through state s: 1 while it runs (or fades out); 0: dry, bit for bit */
static __attribute__((noinline)) int ins_run(ins_t *s, const int16_t *p, int32_t *b, uint32_t n)
{
    int32_t ty = clamp(p[P_ITYPE], 0, IT_N - 1), tw;
    if (s->type != ty && !s->w)                         /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
    tw = s->type == ty && ty ? ins_mixq(p[P_IMIX]) : 0;
    if (!s->w) {
        if (!tw)
            return 0;                                   /* dry: bit for bit */
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
        s->type = (uint8_t)ty;
        *(ty >= IT_PHASER ? &s->lp2 : &s->fb) = -1;     /* (LIVEnPERF 2.5: ins_rmp starts at the knobs) */
    }
    if (s->type >= IT_PHASER)
        ins_swept(s, p, b, n, tw);
    else
        ins_drive(s, p, b, n, tw);
    return s->w != 0;
}
/* a part's INSERT on its block b (mix_part): nothing while TYPE is OFF or MIX is 0 and faded */
static void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    t->ins_run = (uint8_t)ins_run(&ins[(uint32_t)(t - trk) % NPART], t->p, b, n);
}
/* the INSERT at rest at once (mix_part: TYPE turned OFF while the part was silent, its fade never ran) */
static __attribute__((noinline)) void ins_rest(track_t *t)
{
    memset(&ins[(uint32_t)(t - trk) % NPART], 0, sizeof(ins_t));
    t->ins_run = 0;
}

/* LIVEnPERF 2.2 (the Yei Edition's VOLUME click, 6c177684): a part's sends to the chorus, delay and reverb (its CHO, DLY,
 * REV, the THROWs and STAGE SPACE through send_thr) as mixed in its last block. A move was a step of the send at the
 * block's edge (tests/lnp_ramp_test.c: up to 63 times the signal's slope); now a ramp from these over the block. At
 * rest the same values: the same samples */
static int16_t snd_last[NPART][3];
static uint8_t snd_rest[NPART];   /* LIVEnPERF 2.2 (the audit's L5): the part silent or muted last block: its sends
                                   * start from this block's values (snd_last not kept while it returns early). One
                                   * byte per part: the two cores never write the same one */
/* one synth part into the dry mix and the sends; a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
#ifdef LNP_MIX_OUT                      /* (tools/build.py: a build that pins the mixing: a symbol of its own) */
#define LNP_MIX_FN __attribute__((noinline))
#else
#define LNP_MIX_FN
#endif
static LNP_MIX_FN void mix_part_run(track_t *t, uint32_t n, mixacc_t *mx, int32_t *b);
/* (2.6) a preset's fade (voice.c sound_change): the whole part rendered with the sound it had, then the new one back.
 * The sound set aside per core, as part_buf is (a part may fade on each core at once) */
static void mix_part(track_t *t, uint32_t n, mixacc_t *mx, int32_t *b)   /* into the set mx, through the scratch b */
{
    static int16_t pnew[2][P_NALL] __attribute__((section(".lowram")));
    int16_t *pn = pnew[mx != &acc[0]];
    if (!(t->pold && XF_OLD(t))) {                       /* (LIVEnPERF 2.4: its tail too, voice.c xf_hold) */
        mix_part_run(t, n, mx, b);
        return;
    }
    memcpy(pn, t->p, sizeof pnew[0]);
    memcpy(t->p, t->p_old, sizeof t->p);
    mix_part_run(t, n, mx, b);
    memcpy(t->p, pn, sizeof pnew[0]);
}
/* LIVEnPERF 2.6 (QA, TONE-01): TONE to the right, a high-pass: at its low cutoffs its few bits kept a fixed value for ever
 * after a sound, cut to 0 with the track's last block (a tick). Faded out over the tail's last TONE_OUT blocks (93 ms) */
#define TONE_OUT_LOG2 7u
#define TONE_OUT (1u << TONE_OUT_LOG2)
static uint8_t tone_left[NTRK];                         /* the fade's blocks left as the last one was (1: over), 0 not fading */
/* (2.7, SV26-08) a part silent by MUTE or SOLO: TONE to the left, the DRIVE and the organ's rotary are not run there
 * and kept that instant's state: a thump under the first note after MUTE. A part not muted: the same samples. Not
 * inline: mix_part_run stays the size the 2.6.2's is (what a block costs goes with where its code lies) */
/* LIVEnPERF 2.7 (tools/build.py LNP_PIN): LNP_PAD1 instructions that do nothing, in the branch of a muted part: with them
 * mix_part_run is as long as the measured build's, and all of it lies where it did (without, its first lines lay 8 bytes
 * further on the SMK-37). csync, the HAL's (fm1_cpu1.h); the firmware's builds only, a measuring one */
#if defined(LNP_PAD1) && LNP_PAD1 > 0
#define LNP_FILL_I(k) if (LNP_PAD1 > (k)) fm1_c1_sync()
#define LNP_FILL1() do { LNP_FILL_I(0); LNP_FILL_I(1); LNP_FILL_I(2); LNP_FILL_I(3); LNP_FILL_I(4); LNP_FILL_I(5); \
                         LNP_FILL_I(6); LNP_FILL_I(7); LNP_FILL_I(8); LNP_FILL_I(9); LNP_FILL_I(10); LNP_FILL_I(11); \
                         LNP_FILL_I(12); LNP_FILL_I(13); LNP_FILL_I(14); LNP_FILL_I(15); } while (0)
#else
#define LNP_FILL1() do { } while (0)
#endif
static __attribute__((noinline)) void lnp_mute_rest(track_t *t, int hold)
{
    if (t->p[P_TFLT] < 0 && !hold)
        memset(tflt[(uint32_t)(t - trk) % NTRK].z, 0, sizeof tflt[0].z);
    t->dist_hp = t->dist_lp1 = t->dist_lp2 = 0;
    lnp_side_rest(t);
}
static void mix_part_run(track_t *t, uint32_t n, mixacc_t *mx, int32_t *b)
{
    uint32_t i;
    int32_t g0 = 32767 - t->att, g1 = gain_next(t);
    uint32_t hold = t->xf_on && !t->xf ? xf_hold[(uint32_t)(t - trk) % NTRK] : 0u;   /* LIVEnPERF 2.4 (voice.c xf_hold) */
    uint8_t *quiet = &xf_quiet[(uint32_t)(t - trk) % NTRK];
    if (hold == XF_HOLD_OUT)
        g1 = 0;                                         /* the old sound's tail, its last block: out */
    uint8_t *tl = &tone_left[(uint32_t)(t - trk) % NTRK];
    int tone = 0;
    if (track_render(t, b, n)) {
        for (i = 0; *tl && i < 2u; i++) {               /* (LIVEnPERF 2.6) a note while it fades out: on from there; after: from 0 */
            int32_t *z = &tflt[(uint32_t)(t - trk) % NTRK].z[0][i];
            *z = *z * (int32_t)(*tl - 1u) / (int32_t)TONE_OUT;
        }
        *tl = 0;
        t->tail = t->p[P_TFLT] > 0 ? TONE_OUT + 32u : t->p[P_ITYPE] ? 64 : t->p[P_TFLT] | t->p[P_DIST] ? 40 : 16, t->ins_xt = 0;              /* blocks of DIST / INSERT state to run out after the last
                                                         * voice (the INSERT's: 46 ms, a flanger's feedback; LIVEnPERF 2.4: the DRIVE's and the FILTER's 29) */
    } else if (!hold && (!t->tail || !(t->p[P_DIST] | t->p[P_ITYPE] | t->p[P_TFLT] | *tl) || !--t->tail) && !slicer_busy(t) &&
             !(t->ins_run && t->ins_res > 16u && t->ins_xt < 255u && ++t->ins_xt)) {   /* (2.6: the INSERT's DC
                                                         * blocker run out first, up to 255 blocks more: no step) */
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (t->ins_run && !t->p[P_ITYPE])
            ins_rest(t);                                /* TYPE OFF while silent: no fade-out left for the next note */
        if (t->p[P_TFLT] > 0 || *tl)                    /* (LIVEnPERF 2.6: faded out, below: the next note from rest) */
            memset(tflt[(uint32_t)(t - trk) % NTRK].z, 0, sizeof tflt[0].z);
        *tl = 0;
        snd_rest[(uint32_t)(t - trk) % NPART] = 1;
        return;
    } else {
        tone = t->p[P_TFLT] > 0 || *tl;                 /* (LIVEnPERF 2.6) its tail: TONE to the right, or it was as the fade began */
        if (tone && !*tl && !hold && t->tail < TONE_OUT)
            t->tail = TONE_OUT;                         /* (SV26-06: TONE turned there only now) */
    }
    if (!g0 && !g1) {                                   /* silent (MUTE / SOLO): the voices run, nothing is heard */
        slicer_track(t, 0, n);
        if (t->ins_run)
            ins_rest(t);                                /* (LIVEnPERF 2.4: back from MUTE without what it held before) */
        if (tone && !hold) {                            /* (LIVEnPERF 2.6, SV26-07: TONE's tail runs out unheard too) */
            memset(tflt[(uint32_t)(t - trk) % NTRK].z, 0, sizeof tflt[0].z);
            *tl = t->tail ? t->tail : 1u;
        }
        lnp_mute_rest(t, hold);                         /* (2.7, SV26-08; out of this function: its size the 2.6.2's) */
        LNP_FILL1();                                    /* (a measuring build: bytes that bring it to that size) */
        snd_rest[(uint32_t)(t - trk) % NPART] = 1;
        *quiet = hold ? 2u : *quiet;
        return;
    }
    {
        int32_t lvl = expr_gain(LEVEL_Q12[t->p[P_LEVEL] ? clamp(t->p[P_LEVEL] + t->p[P_ED_FX], 1, 127) : 0], (uint32_t)(t - trk)), pan = t->p[P_PAN];   /* (+ the sound's trim: 1/2 dB steps, as LEVEL's) */
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t c = t->p[P_CHOR] * 258, d = send_thr(t->p[P_DLY] * 258, thr_dly), r = send_thr(t->p[P_REV] * 258, thr_rev);
        int32_t pk = t->peak;
        int16_t *sl = snd_last[(uint32_t)(t - trk) % NPART];   /* LIVEnPERF 2.2: the sends ramped (snd_last) */
        int32_t xmax, sc0, sd0, sr0, dc, dd, dr;
        int32_t ga = mulq15(g0, duck.g0), gb = mulq15(g1, duck.g1);   /* mute x duck, ramped over the block */
        uint8_t *rest = &snd_rest[(uint32_t)(t - trk) % NPART];
        if (!t->mix_on || *rest)                        /* (LIVEnPERF 2.2: after silence or MUTE, as it is now) */
            sl[0] = (int16_t)c, sl[1] = (int16_t)d, sl[2] = (int16_t)r;
        if (*rest)
            tflt_snap(&tflt[(uint32_t)(t - trk) % NTRK], t->p[P_TFLT]);   /* (TONE turned while silent: as it is now, not
                                                         * gliding there under the next note's attack, ~43 ms) */
        if (*rest)
            t->mix_on = 0;                              /* (LIVEnPERF 2.4, QA: LEVEL and PAN too: a preset's first note
                                                         * began at the level of the one before, up to 14 dB off) */
        *rest = 0;
        sc0 = sl[0], sd0 = sl[1], sr0 = sl[2];
        xmax = c > d ? c : d, xmax = xmax > r ? xmax : r;
        xmax = xmax > sc0 ? xmax : sc0, xmax = xmax > sd0 ? xmax : sd0, xmax = xmax > sr0 ? xmax : sr0;
        xmax = 0x7FFFFFFF / (xmax | 1);                 /* sends: loud chords at a high LEVEL */
        dc = c - sc0, dd = d - sd0, dr = r - sr0;
        sl[0] = (int16_t)c, sl[1] = (int16_t)d, sl[2] = (int16_t)r;
        sc0 <<= CTL_LOG2, sd0 <<= CTL_LOG2, sr0 <<= CTL_LOG2;
        track_dist(t, b, n);
        if (t->p[P_ITYPE] | t->ins_run) {
            track_insert(t, b, n);                      /* the INSERT (2.6): off, nothing */
            t->ins_res = (uint16_t)(b[n - 1u] < 0 ? (-b[n - 1u] > 65535 ? 65535 : -b[n - 1u])
                                                  : (b[n - 1u] > 65535 ? 65535 : b[n - 1u]));   /* (its tail's end) */
        }
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        {
            tsvf_t fc;                                  /* the track's FILTER (P_TFLT), after the SLICER */
            djf_t *f = &tflt[(uint32_t)(t - trk) % NTRK];
            if (djf_block(f, t->p[P_TFLT], &fc, tflt_reso()))
                tflt_run(f, &fc, b, n, 0);
            if (tone && (hold ? *tl : t->tail <= TONE_OUT)) {   /* faded: (tail x CTL - i) / (TONE_OUT x CTL); a held tail stays */
                int32_t g = (int32_t)((hold ? *tl - 1u : t->tail) * CTL), dg = hold ? 0 : 1;   /* where it was; 0: the INSERT */
                for (i = 0; i < n; i++, g -= g > 0 ? dg : 0)                              /* runs out unheard (SV26-05) */
                    b[i] = (b[i] >> (TONE_OUT_LOG2 + CTL_LOG2)) * g +
                           (((b[i] & (int32_t)(TONE_OUT * CTL - 1u)) * g) >> (TONE_OUT_LOG2 + CTL_LOG2));
                if (!hold)
                    *tl = t->tail ? t->tail : 1u;
            }
        }
        if (hold && hold != XF_HOLD_OUT) {              /* (LIVEnPERF 2.4) the tail quiet: two blocks under -60 dB */
            for (i = 0; i < n && b[i] < 24 && b[i] > -24; i++)
                ;
            *quiet = (uint8_t)(i < n ? 0u : *quiet + 1u);
        }
        const int32_t *sd = lnp_side_of(t, b);            /* LIVEnPERF (after 1.2.3): the part's side (eng_bbd.c: DCO's chorus, WHEEL's rotary) */
        int32_t lvl0, dl, gl0, dgl, gr0, dgr;          /* (2.7) LEVEL (and a new sound's trim) and PAN glide (drums.c
                                                         * mix_glide), ramped sample by sample inside the block */
        if (!t->mix_on)
            t->lvl = lvl, t->gpl = gl, t->gpr = gr, t->mix_on = 1;
        lvl0 = t->lvl, gl0 = t->gpl, gr0 = t->gpr;
        t->lvl = mix_glide(lvl0, lvl), t->gpl = mix_glide(gl0, gl), t->gpr = mix_glide(gr0, gr);
        dl = (t->lvl - lvl0) >> CTL_LOG2, dgl = t->gpl - gl0, dgr = t->gpr - gr0;
        for (i = 0; i < n; i++) {
            int32_t lv = lvl0 + dl * (int32_t)i, bi = b[i], x = MULQ12R(bi, lv, 2), a;   /* (#4) rounded, all of b: 8 loud
                                                         * voices in 32 bits as ((b >> 2) * lv) >> 10 was */
            int32_t xs, g = ga + (((gb - ga) * (int32_t)i) >> CTL_LOG2);
            if (g < 32767) {                            /* (always, at rest: mulq15(32767, 32767) is 32766) */
                g >>= 3;                                /* (Q12: no 32-bit overflow) */
                x = MULQ12R(x, g, 4);
            }
            a = x < 0 ? -x : x;
            xs = clamp(x, -xmax, xmax);                 /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c | dc)                                 /* (LIVEnPERF 2.2: from the last block's send to this one's) */
                mx->sc[i] += mulq15(xs, sc0 >> CTL_LOG2), sc0 += dc;
            if (d | dd)
                mx->sd[i] += mulq15(xs, sd0 >> CTL_LOG2), sd0 += dd;
            if (r | dr)
                mx->sr[i] += mulq15(xs, sr0 >> CTL_LOG2), sr0 += dr;
            gl = gl0 + ((dgl * (int32_t)i) >> CTL_LOG2), gr = gr0 + ((dgr * (int32_t)i) >> CTL_LOG2);   /* (2.7) */
            mx->l[i] += (x * (gl >> 4) + 128) >> 8;     /* (x may pass 2^19: PAN's Q12 to Q8, exact at rest: 64 a step;
                                                         * #4: x >> 4 floored the part to 16 LSB) */
            mx->r[i] += (x * (gr >> 4) + 128) >> 8;
            if (sd)                                     /* LIVEnPERF: + left, - right, as the part's level and pan */
                lnp_side_mix(&mx->l[i], &mx->r[i], sd[i], lv, g, gl, gr);
        }
        t->peak = pk;
    }
    if (hold == XF_HOLD_OUT) {                          /* (LIVEnPERF 2.4) faded out: nothing of it in the next sound */
        ins_rest(t);
        t->dist_hp = t->dist_lp1 = t->dist_lp2 = 0;
        memset(tflt[(uint32_t)(t - trk) % NTRK].z, 0, sizeof tflt[0].z);
    }
}

/* ---- DUST: the master through an old sampler and a record. G_DUST 0..127 turns up together: drive
 * into a soft clip, a lower sample rate (held samples, 44.1 -> 11 kHz), fewer bits (15 -> 8), a
 * one-pole low-pass (open -> ~3 kHz), a little hiss and crackle. The hiss and the crackle are the
 * record turning: they fade in with PLAY and out (~0.1 s) at STOP, so a stopped SLOOP is silent.
 * Stereo, ~25 ops a sample. */
static struct {
    int32_t hl, hr, hn;                                 /* held samples, samples left to hold */
    int32_t ll, lr;                                     /* low-pass states */
    int32_t rnd, click;                                 /* noise state, a crackle decaying */
    int32_t bed;                                        /* hiss / crackle level, Q15: 0 stopped, 32767 playing */
    int32_t d;                                          /* LIVEnPERF 2.2: G_DUST as the last block ran it */
} dust = {0, 0, 0, 0, 0, 0x2545F491, 0, 0, 0};

static int32_t crush_bits(int32_t v, int32_t shift)    /* fewer bits, rounded toward 0: no DC from tails */
{
    return v >= 0 ? (v >> shift) << shift : -((-v >> shift) << shift);
}

/* LIVEnPERF 2.2 (the Yei Edition's VOLUME click, 6c177684): DUST's drive was held for the block (a step at its edge
 * when DUST moved), and DUST from 0 or to 0 switched the dry mix for the dusty one at once (up to 2.3 times the
 * signal's slope: tests/lnp_ramp_test.c). Now the drive goes from the last block's to this one's sample by sample, and
 * the block where DUST leaves or reaches 0 fades from the one to the other. At rest: the same samples */
static void dust_process(int32_t *l, int32_t *r, uint32_t n)
{
    int32_t d = pst.dust, hold, shift, a, drive, hiss, i, bed0, bed1, d0 = dust.d, drv0, xf;
    uint32_t pc;
    dust.d = d;
    if (!d && !d0) {
        dust.bed = 0;
        return;
    }
    xf = !d0 ? 1 : !d ? -1 : 0;                         /* (LIVEnPERF 2.2) in from the dry mix, out to it, or neither */
    d = d ? d : d0, d0 = d0 ? d0 : d;
    drv0 = 4096 + d0 * 24;
    hold = 1 + d * 3 / 127;
    shift = d / 18;
    a = 32767 - d * 165;                                /* one-pole coefficient, Q15 */
    drive = 4096 + d * 24;                              /* Q12: 1x .. 1.75x */
    hiss = d * 2;
    pc = (uint32_t)d * 7u;                              /* crackle: chance per sample, x 2^-22 */
    bed0 = dust.bed;                                    /* ~0.1 s from 0 to full (238 a block of 32) */
    bed1 = dust.bed = clamp(dust.bed + (pst.play ? 238 : -238), 0, 32767);
    for (i = 0; i < (int32_t)n; i++) {
        int32_t x = l[i], y = r[i];
        int32_t bed = bed0 + (((bed1 - bed0) * i) >> CTL_LOG2);
        uint32_t nz = noise32(&dust.rnd);
        if (--dust.hn <= 0) {                           /* sample and hold, then the bits */
            int32_t dv = drv0 + (((drive - drv0) * i) >> CTL_LOG2);   /* (LIVEnPERF 2.2) */
            dust.hn = hold;
            dust.hl = softclip(((x >> 2) * dv) >> 10);
            dust.hr = softclip(((y >> 2) * dv) >> 10);
            if (shift) {
                dust.hl = crush_bits(dust.hl, shift);
                dust.hr = crush_bits(dust.hr, shift);
            }
        }
        dust.ll += mulq15(dust.hl - dust.ll, a);
        dust.lr += mulq15(dust.hr - dust.lr, a);
        if ((nz >> 10) < pc)                            /* a speck of dust */
            dust.click = mulq15(((int32_t)(nz & 0x3FFu) - 512) * d / 8, bed);
        x = dust.ll + dust.click + mulq15(((int32_t)(nz >> 16) - 32768) * hiss >> 15, bed);
        y = dust.lr + dust.click + mulq15(((int32_t)(nz & 0xFFFFu) - 32768) * hiss >> 15, bed);
        dust.click -= dust.click >> 2;
        if (xf) {                                       /* (LIVEnPERF 2.2) the block DUST left or reached 0: a fade */
            int32_t w = xf > 0 ? i + 1 : (int32_t)CTL - 1 - i;
            x = l[i] + (((x - l[i]) * w) >> CTL_LOG2);
            y = r[i] + (((y - r[i]) * w) >> CTL_LOG2);
        }
        l[i] = x;
        r[i] = y;
    }
}

/* LIVEnPERF 2.5 (Auditor): with the FILTER on, a mix past +-140000 (layers, the drums over them) was clipped here; the
 * limiter alone brings it down clean. Now such a block runs scaled down by 1 << djf_sh (its states too), up to
 * +-1120000, back up once they fit twice over. Not always at half as tflt_run: 6 dB more noise, up to 18 dB on a quiet
 * high-passed mix. A mix within the room: the same samples */
#define DJF_ROOM 140000
static uint8_t djf_sh;
static void djf_process(int32_t *l, int32_t *r, uint32_t n)
{
    tsvf_t c;
    uint32_t i, sh = djf_sh;
    int32_t pk = 0, zk = 0, a;
    if (!djf_block(&djf, pst.filt, &c, 40)) {
        djf_sh = 0;
        return;
    }
    for (i = 0; i < n; i++) {
        a = l[i] < 0 ? -l[i] : l[i], pk = a > pk ? a : pk;
        a = r[i] < 0 ? -r[i] : r[i], pk = a > pk ? a : pk;
    }
    if (!djf_sh) {                                      /* (both channels together: the louder one's peak) */
        uint32_t up = (uint32_t)djf_fine(&djf, 0, pk) | (uint32_t)djf_fine(&djf, 1, pk) << 1;
        if (up == 3u) {
            for (i = 0; i < n; i++)
                l[i] *= 64, r[i] *= 64;
            djf_run(&djf, &c, l, n, 0);
            djf_run(&djf, &c, r, n, 1);
            for (i = 0; i < n; i++)
                l[i] = (l[i] + 32) >> 6, r[i] = (r[i] + 32) >> 6;
            return;
        }
        for (i = 0; i < 2u; i++)                        /* (one of the two not yet: neither) */
            if (up >> i & 1u)
                djf.z[i][0] = (djf.z[i][0] + 32) >> 6, djf.z[i][1] = (djf.z[i][1] + 32) >> 6, djf.up[i] = 0;
    }
    for (i = 0; i < 4u; i++)
        a = djf.z[i >> 1][i & 1u], a = a < 0 ? -a : a, zk = a > zk ? a : zk;
    while (sh < 3u && (pk >> sh) > DJF_ROOM)
        sh++;
    if (sh == djf_sh && sh && (pk >> sh) < DJF_ROOM / 4 && zk < DJF_ROOM / 4)
        sh--;
    if (sh != djf_sh)                                   /* (the states with it) */
        for (i = 0; i < 4u; i++) {
            int32_t *z = &djf.z[i >> 1][i & 1u];
            *z = sh < djf_sh ? *z * 2 : *z >> (sh - djf_sh);
        }
    djf_sh = (uint8_t)sh;
    if (sh)
        for (i = 0; i < n; i++)
            l[i] >>= sh, r[i] >>= sh;
    djf_run(&djf, &c, l, n, 0);
    djf_run(&djf, &c, r, n, 1);
    if (sh)
        for (i = 0; i < n; i++)
            l[i] *= 1 << sh, r[i] *= 1 << sh;
}

#include "punch.c"            /* PUNCH-IN FX on the whole mix (FX held + a white key) */
/* ---- the render units and the second core. A unit is a synth part (mix_part) or the drum track with the
 * metronome (mix_drums); unit k is bit k of a mask, the drums bit NPART. What a unit on core 1 may not share
 * with one on core 0: part_buf (one per core); FM6's operator buses (per part, in its arena); the formant
 * engine's breath noise, one xorshift for all its voices (two FORMANT parts stay together, on core 0); and
 * rng() (libc.c): a part whose LFO wraps this block (track_lfo_tick draws) or whose PHYS model changed under
 * a note (phys_render resets with a draw) stays on core 0, where the draws keep their order (units_split).
 * SLOOP 2.6 added two things a part keeps for its block, now per part or per core: the ENV SYNC steps (voice.c
 * esync_k) and the preset fade's sound set aside (mix_part pnew); its INSERT state is per part (ins[]), the drum
 * track's its own; TEXTURE, the THROWs' glide, FREEZE and the look-ahead limiter run on core 0 outside the units. */
#define U_DRUMS (1u << NPART)
#define U_ALL ((2u << NPART) - 1u)

/* the drum track's INSERT (2.6): its left, right and the two sends, each through its own state, the same settings */
static void drum_insert(int32_t *l, int32_t *r, int32_t *v, int32_t *d, uint32_t n)
{
    track_t *t = TDRUM;
    int run;
    if (!(t->p[P_ITYPE] | t->ins_run))
        return;
    run = ins_run(&ins[NPART], t->p, l, n);
    run |= ins_run(&ins[NPART + 1u], t->p, r, n);
    run |= ins_run(&ins[NPART + 2u], t->p, v, n);
    run |= ins_run(&ins[NPART + 3u], t->p, d, n);
    t->ins_run = (uint8_t)run;
}
/* the drum track with the metronome: drums_render, through the SLICER when it is on (slicer.c), then through its
 * INSERT (2.6) and the track's FILTER when they are on (into drum_buf, left, right and the two sends apart, then added) */
static void mix_drums(uint32_t n, mixacc_t *mx)
{
    uint32_t i;
    tsvf_t fc;
    djf_t *f = &tflt[TRK_DRUM];
    int flt;
    drums.a0 = TDRUM->att;                              /* the drum track's mute / solo fade */
    drums.a1 = 32767 - gain_next(TDRUM);
    flt = n <= CTL && djf_block(f, TDRUM->p[P_TFLT], &fc, tflt_reso());   /* the drum track's FILTER */
    if (flt || (n <= CTL && (TDRUM->p[P_ITYPE] | TDRUM->ins_run))) {   /* .. or its INSERT: left, right, the sends */
        int32_t *dl = drum_buf[0], *dr = drum_buf[1], *dv = drum_buf[2], *dd = drum_buf[3];
        for (i = 0; i < n; i++)
            dl[i] = dr[i] = dv[i] = dd[i] = 0;
        slicer_drums(dl, dr, dv, dd, n);
        drum_insert(dl, dr, dv, dd, n);                 /* (2.6: off, nothing) */
        if (flt) {
            tflt_run(f, &fc, dl, n, 0);
            tflt_run(f, &fc, dr, n, 1);
            tflt_run(f, &fc, dv, n, 2);
            tflt_run(f, &fc, dd, n, 3);
        }
        for (i = 0; i < n; i++) {
            mx->l[i] += dl[i];
            mx->r[i] += dr[i];
            mx->sr[i] += dv[i];
            mx->sd[i] += dd[i];
        }
    } else {
        slicer_drums(mx->l, mx->r, mx->sr, mx->sd, n);   /* drums_render, through the SLICER when on */
    }
    {
        PF_T(pf_c);
        click_render(mx->l, mx->r, n);                    /* the metronome: its own voice (drums.c), any kit, any mute */
        PF_ADD(PF_CLICK, pf_c);
    }
}

/* the units of mask into the set mx, in their order. LIVEnPERF 2.3 (audit of 2.2's ramps, L2): while a part renders,
 * its t->p may hold its last block's values (voice.c track_render: an engine's fade, PE_DIP's blocks out; eng_phase.c
 * phase_move), put back after it. Only that part's own render reads them; never read another part's t->p here */
static void mix_units(uint32_t mask, uint32_t n, mixacc_t *mx, int32_t *scratch)
{
    uint32_t k;
    for (k = 0; k < NPART; k++)
        if (mask & (1u << k))
            mix_part(&trk[k], n, mx, scratch);
    if (mask & U_DRUMS) {
        PF_T(pf_d);                                     /* (with the metronome's; on whichever core has the drums) */
        mix_drums(n, mx);
        PF_ADD(PF_DRUMS, pf_d);
    }
}

/* the load figures: core 1's time in its job and core 0's time waiting for it, in ticks over a half (cpu1.h
 * cpu1_ticks; the job's are written by core 1, read and cleared by core 0 while core 1 is idle), then as 1/256
 * of the half, smoothed as song.cpu_q8 is (audio.c calls cpu1_load_half after each half; console.c shows them) */
static uint32_t cpu1_job_ticks, cpu1_wait_ticks, cpu1_busy_q8, cpu1_wait_q8;
static void cpu1_load_half(uint32_t half_us)
{
    uint32_t per = half_us * CPU1_TICKS_PER_US / 256u;  /* ticks per 1/256 of the half */
    if (!per)
        per = 1;
    cpu1_busy_q8 = (cpu1_busy_q8 * 15u + cpu1_job_ticks / per) / 16u;
    cpu1_wait_q8 = (cpu1_wait_q8 * 15u + cpu1_wait_ticks / per) / 16u;
    cpu1_job_ticks = cpu1_wait_ticks = 0;
}

/* the block before's (LNP_FXLATE, above fxq), once each: on core 1 in its job, or here. fxq.n, pst.n back to 0 last: a job
 * core 1 did not finish is done again */
#define U_BUSES 0x80u                                   /* (in the job's arg, over the units' mask: post_fx) */
#define U_TAIL (1u << 17)                               /* (.. post_out) */
static void post_fx(void);
static void post_out(void);
/* LIVEnPERF 2.7 (CPU): they are core 1's, unless it is full with more to do than this one (three parts and the drums):
 * then this core's, BEFORE the wait, in the time it stood idle. Told by the units' time in the blocks before, smoothed
 * over 8: core 1's (fx_w1) past FX_FULL and past core 0's. Under FX_FULL never: with a part alone the drums are core 1's
 * all, and a chord struck from silence found the buses here for its first blocks (6f70cbe2, J-8 on the FM-1). The same
 * sound on either. fx_side (cpu1.h): the tests' own choice */
#define FX_FULL (24u * 290u)                            /* ticks: 40 % of a block */
static uint32_t fx_t1;                                  /* core 1's units, ticks (written in its job, read after the wait) */
static uint32_t fx_w0, fx_w1;
static uint32_t fx_here(void)
{
    if (fx_side >= 0)
        return (fx_side & 2 ? fx_side ^= 1 : fx_side) & 1 ? 0u : 1u;
    return fx_w1 > FX_FULL && fx_w1 > fx_w0 && !(lnp_pf_sw & LNP_PF_SW_LEAN);
}
static void cpu1_units_job(uint32_t arg)                /* core 1's job: the voices lent (U_LENT, voice.c), the units of */
{                                                       /* arg & U_ALL, n = arg >> 8 & 255, then U_BUSES, U_TAIL */
    uint32_t t0 = cpu1_ticks();
    if (LNP_VSPLIT && (arg & U_LENT)) {
        cv_lent();
        cpu1_mark();
    }
    mix_units(arg & U_ALL, (arg >> 8) & 255u, &acc[1], part_buf[1]);
    fx_t1 = cpu1_ticks() - t0;
    if (arg & U_BUSES)
        post_fx();
    if (arg & U_TAIL)
        post_out();
    cpu1_job_ticks += cpu1_ticks() - t0;
}

/* (LIVEnPERF, QA DN-01: below.) After the rest of the code in the device's image (app.ld takes .text*, in the object's
 * order), so the mix, the drums and the interrupts keep the places 2.6.1 measured well with */
#if defined(__linux__) || defined(__APPLE__) || defined(__wasm__)
#define LNP_FAR __attribute__((noinline))
#else
#define LNP_FAR __attribute__((noinline, section(".text.lnpfar")))
#endif
LNP_FAR static int pend_any(void)
{
    uint32_t k, i;
    for (k = 0; k < NPART; k++)
        for (i = 0; i < NVOICE; i++)
            if ((trk[k].v[i].pend & VP_ON) && !trk[k].v[i].active)
                return 1;
    return 0;
}
/* the units core 1 renders this block: the last part and the drums (cpu1_units when set: the menu, the tests),
 * less the parts that must stay here (above) */
static uint32_t units_split(void)
{
    uint32_t mask = cpu1_units < 0 ? (1u << (NPART - 1u)) | U_DRUMS : (uint32_t)cpu1_units & U_ALL, k, nform = 0;
    if (!mask)
        return 0;
    /* LIVEnPERF (QA DN-01): a note waiting for its part's fade (voice.c track_render, VP_ON) starts inside the render and
     * may take a voice of ANOTHER part (voice_room) while the other core renders it. On the block one starts, every part
     * here (a block of one core's work, once a note of a sample that cut another) */
    if (pend_any())
        mask &= U_DRUMS;
    if (!mask)
        return 0;
    for (k = 0; k < NPART; k++)
        nform += ENGINES[trk[k].engine] == &ENG_FORMANT;
    for (k = 0; k < NPART; k++) {
        const track_t *t = &trk[k];
        const engine_t *e = ENGINES[t->engine];
        uint32_t fade = XF_OLD(t), inc;
        const int16_t *p = fade && t->pold ? t->p_old : t->p;   /* the values this block renders with (mix_part: a
                                                         * preset fading out keeps its old sound; voice.c track_render:
                                                         * an engine fading out its old engine values, pe_old) */
        if (!(mask & (1u << k)))
            continue;
        inc = p[P_LSYNC] ? lfo_sync_inc(p) : LFO_INC[p[P_LRATE] & 127];   /* (2.6: LFO 2 SYNC, as track_lfo_tick) */
        if (t->lfo_ph + inc < t->lfo_ph || (e == &ENG_PHYS && phys_render_draws(t, fade ? t->pe_old[0] : p[P_E0])) ||
            (e == &ENG_FORMANT && nform > 1u))
            mask &= ~(1u << k);
    }
    return mask;
}

/* LIVEnPERF 2.7 (CPU): the block shared out by what sounds, in eighths of a voice (as measured on the SMK-37 Pro: a J-106
 * voice about 7 % of a block, the drums about 6 a voice, the buses 12, DUST, PUNCH and the master 12, 24 with an effect keyed, and CV_CORE0
 * what this core has besides: the events, the interrupts). What comes after the mix goes where there is less; then the part with the most
 * voices on this core lends the last ones to the other (voice.c cv_go) until both have about the same. The last part
 * comes back here to be shared as any other when core 1 would have more with it. The same sound, bit for bit, whatever this says */
#define CV_CORE0 14u
#define CV_DRUM 6u
#define CV_BUSES 12u
#define CV_TAIL (punch.cur >= 0 || pst.req >= 0 ? 24u : 12u)
CV_FAR static uint32_t cv_plan(uint32_t c1, uint32_t bus)   /* core 1's units, U_BUSES with them; cv: the part and its voices.
                                                         * bus: what comes after the mix: 0 none due, 1 to choose, 2 core 1's, 3 here */
{
    uint32_t v[NPART], k, i, tail = CV_TAIL, w0 = CV_CORE0, w1 = 0, best = NPART, last = NPART - 1u, q;
    for (k = 0; k < NPART; k++) {
        for (v[k] = i = 0; i < NVOICE; i++)
            v[k] += trk[k].v[i].active != 0;
        if (c1 & (1u << k))
            w1 += 8u * v[k];
        else
            w0 += 8u * v[k];
    }
    for (i = 0, k = 0; i < NDRUM; i++)
        k += drums.v[i].active != 0;
    if (c1 & U_DRUMS)
        w1 += CV_DRUM * k;
    else
        w0 += CV_DRUM * k;
    if (cpu1_units < 0 && (c1 >> last & 1u) && v[last] > 2u && (CV_ENGINES >> (trk[last].engine & 31u) & 1u) &&
        w1 > w0)                                        /* (core 1 would be the fuller one: shared out from here) */
        c1 &= ~(1u << last), w0 += 8u * v[last], w1 -= 8u * v[last];
    if (lnp_pf_sw & LNP_PF_SW_TAIL)
        w0 += tail, tail = 0;
    if (bus) {
        if (bus == 1u ? w1 <= w0 : bus == 2u)
            c1 |= U_BUSES, w1 += CV_BUSES + tail;
        else
            w0 += CV_BUSES + tail;
    }
    for (k = 0; k < NPART; k++)
        if (!(c1 & (1u << k)) && v[k] > 1u && (CV_ENGINES >> (trk[k].engine & 31u) & 1u) && (best == NPART || v[k] > v[best]))
            best = k;
    q = cv_set >= 0 ? (uint32_t)cv_set : w0 > w1 ? (w0 - w1) / 16u : 0u;
    if (best < NPART && ENGINES[trk[best].engine] == &ENG_PHYS) {   /* (MODEL changed under its notes: each draws from */
        const track_t *t = &trk[best];                  /* rng() inside the render, in order: as in units_split) */
        uint32_t fade = XF_OLD(t);
        if (phys_render_draws(t, fade ? t->pe_old[0] : t->p[P_E0]))
            q = 0;
    }
    if (best < NPART && q && !pend_any()) {             /* (pend_any: a note may start inside the render, units_split) */
        cv.t = &trk[best];
        cv.q = q;
        cv.st = CV_DUE;
        CV_ON(cv.t) = 1;
    }
    return c1;
}

static int32_t master_cur = -1;                        /* the volume knob, ramped per sample (no zipper) */
/* ---- TEXTURE (SLOOP 2.6, GLO > TEXTURE): a looping bed under the mix, the glue of lo-fi and ambient tracks, without
 * taking a track. SRC: a generated noise (no memory, nothing to load) or a user sample slot looped (USR1..4, its first
 * zone at its own pitch; a looped zone from its loop, else whole), LEVEL, TONE (the DJ filter: left a low-pass, right a
 * high-pass), MOVE: how much it breathes over RATE (1 .. 16 bars of the tempo; its level and brightness, a sine from the
 * transport's start), WHEN: PLAY (fades in and out with the transport) or ALWAYS, DUCK: the kick pumps it as the
 * parts (GLO > MASTER > DUCK). Into the dry mix (no sends), before DUST, the punch-ins and the master filter.
 *   VINYL  hiss, rumble, crackle and the odd pop, each crackle somewhere left to right
 *   TAPE   hiss tilted dark, its level drifting slowly (flutter)
 *   RAIN   a soft bed and droplets, left and right apart
 *   WIND   noise through two resonant low-passes wandering slowly, gusts
 *   RADIO  a band of static (500 Hz .. 3 kHz), coarse, in bursts that come and go
 *   ROOM   room tone: a low rumble and a little air
 * Its level: x * LEVEL^2 / 16384 into the mix (the sources at about 8000 rms: LEVEL 64 about -30 dBFS rms out, 127
 * about -18). Off (and faded out): nothing runs, the mix bit for bit as without */
enum { TX_OFF, TX_VINYL, TX_TAPE, TX_RAIN, TX_WIND, TX_RADIO, TX_ROOM, TX_USR1, TX_N = TX_USR1 + 4 };
static struct {
    int32_t rnd;                                        /* noise state (never 0) */
    int32_t g;                                          /* gain now (Q15 of the LEVEL target), ramped a block */
    uint8_t src, play;                                  /* the source running; the transport as last seen */
    uint32_t ph;                                        /* MOVE's phase (a turn per RATE) */
    int32_t a[2], b[2], c[2], d[2], e[2];               /* per side: the sources' states (see texture_gen) */
    int32_t lpm[2];                                     /* MOVE's brightness (one-pole) */
    int32_t t0, t1, t2;                                 /* slow random walks / timers */
    tsvf_t wc[2];                                       /* WIND: this block's filters */
    int32_t wz[2][2];
    uint32_t upos, ufrac;                               /* USR: the read position, Q16 fraction */
    int32_t up, ui, us0, us1;                           /* USR: ADPCM predictor, step index, the two samples interpolated */
    uint32_t ugen;                                      /* USR: the slots' scan count (an upload restarts it) */
    int32_t ulast, uoff;                                /* USR: the last value out; the step at a wrap, gliding to 0
                                                         * (a sample that does not end where it starts: no click) */
    uint8_t uwrap;                                      /* USR: tx_usr_next went round */
    djf_t f;                                            /* TONE */
} tx = {.rnd = 0x2545F491};
static inline int32_t tx_n16(void) { return (int32_t)(noise32(&tx.rnd) >> 16) - 32768; }   /* -32768 .. 32767 */
static void texture_reset(uint32_t src)
{
    int32_t rnd = tx.rnd, g = tx.g;
    uint32_t ph = tx.ph;
    uint8_t play = tx.play;
    memset(&tx, 0, sizeof tx);
    tx.rnd = rnd ? rnd : 0x2545F491;
    tx.g = g, tx.ph = ph, tx.play = play;
    tx.src = (uint8_t)src;
    tx.t0 = 50 << 8, tx.t1 = 60 << 8;                  /* (WIND: the two cutoffs, RADIO / TAPE: the level) */
    tx.ugen = smp_user_gen - 1u;                        /* (USR: the zone looked up on the first block) */
}
/* USR k: the next sample of its first zone, looped (sample_next's decoder, its own state) */
static inline int32_t tx_usr_next(const smp_zone_t *z)
{
    uint32_t pos = tx.upos, b = smp_mem[z->off + (pos >> 1)];
    uint32_t code = (pos & 1u) ? (b >> 4) : (b & 15u);
    int32_t step = IMA_STEP[(uint32_t)tx.ui <= 88u ? tx.ui : 88], vd = step >> 3;
    if (code & 4u) vd += step;
    if (code & 2u) vd += step >> 1;
    if (code & 1u) vd += step >> 2;
    tx.up = clamp(tx.up + ((code & 8u) ? -vd : vd), -32768, 32767);
    tx.ui = clamp(tx.ui + IMA_IDX[code & 7u], 0, 88);
    if (++pos > (z->looped ? z->le : z->n - 1u)) {      /* round again: from the loop (its state), or the top */
        pos = z->looped ? z->ls : 0u;
        tx.up = z->looped ? z->pred : 0;
        tx.ui = z->looped ? z->idx : 0;
        tx.uwrap = 1;
    }
    tx.upos = pos;
    return tx.up;
}
/* n samples of source src (both sides) into l, r, at about 8000 rms */
static void texture_gen(uint32_t src, int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i, k;
    if (src >= TX_USR1) {
        uint32_t s = src - TX_USR1;
        const smp_zone_t *z = usr_nz[s] ? &usr_zone[s][0] : 0;
        if (!z || !z->n) {
            for (i = 0; i < n; i++)
                l[i] = r[i] = 0;
            return;
        }
        if (tx.ugen != smp_user_gen) {                  /* a new upload (or the first block): from the top */
            tx.ugen = smp_user_gen;
            tx.upos = 0, tx.ufrac = 0, tx.up = tx.ui = 0;
            tx.us0 = 0, tx.us1 = tx_usr_next(z);
            tx.uwrap = 1;                               /* (from where the old one was: no click) */
        }
        for (i = 0; i < n; i++) {
            int32_t v;
            tx.ufrac += z->rate;                        /* (its own rate: Q16 of 44.1 kHz) */
            while (tx.ufrac >= 65536u) {
                tx.ufrac -= 65536u;
                tx.us0 = tx.us1;
                tx.us1 = tx_usr_next(z);
            }
            v = (tx.us0 + (((tx.us1 - tx.us0) * (int32_t)(tx.ufrac >> 1)) >> 15)) >> 1;
            if (tx.uwrap) {                             /* (2.6) round again: from the value it was at */
                tx.uwrap = 0;
                tx.uoff = tx.ulast - v;
            }
            tx.uoff -= (tx.uoff >> 6) + (tx.uoff > 0) - (tx.uoff < 0);   /* (~1.5 ms) */
            l[i] = r[i] = tx.ulast = v + tx.uoff;
        }
        return;
    }
    switch (src) {
    case TX_VINYL:                                      /* a: rumble, b: crackle, c: its decay, d: hiss tilt */
        for (i = 0; i < n; i++) {
            uint32_t z = noise32(&tx.rnd);
            int32_t w = (int32_t)(z >> 16) - 32768, h;
            tx.a[0] += (w >> 5) - (tx.a[0] >> 7);       /* rumble: integrated, leaky */
            if ((z & 0xFFFFu) < 60u) {                  /* crackle, ~40 a second, anywhere left to right */
                int32_t amp = 6000 + (int32_t)((z >> 8) & 0x3FFFu) + ((z & 1u) ? 0 : 12000 * ((z & 0x30u) == 0u));
                int32_t pan = (int32_t)((z >> 20) & 0xFFu);
                amp = (z & 0x100u) ? -amp : amp;
                tx.b[0] = (amp * (256 - pan)) >> 8;
                tx.b[1] = (amp * pan) >> 8;
            }
            for (k = 0; k < 2u; k++) {
                h = (k ? (int32_t)(noise32(&tx.rnd) >> 16) - 32768 : w);
                tx.d[k] += (h - tx.d[k]) >> 2;          /* the hiss: dark, low (the crackle on top) */
                (k ? r : l)[i] = (tx.d[k] >> 4) + (tx.a[0] >> 2) + tx.b[k];
                tx.b[k] -= tx.b[k] >> 2;                /* (a click: a few samples) */
            }
        }
        break;
    case TX_TAPE:                                       /* t0: the level drifting (Q8), t2: its next target */
        if (!(tx.t1++ & 31))
            tx.t2 = (24 << 8) + (int32_t)((noise32(&tx.rnd) >> 20) & 0x7FFu) * 4;
        tx.t0 += (tx.t2 - tx.t0) >> 6;
        for (i = 0; i < n; i++)
            for (k = 0; k < 2u; k++) {
                int32_t w = tx_n16();
                tx.a[k] += (w - tx.a[k]) >> 2;          /* tilted dark: mostly the low-passed part */
                (k ? r : l)[i] = (((tx.a[k] >> 1) + (w >> 3)) * (tx.t0 >> 8)) >> 5;
            }
        break;
    case TX_RAIN:                                       /* a: the bed's low-pass, b: a droplet's level, c: its noise */
        for (i = 0; i < n; i++)
            for (k = 0; k < 2u; k++) {
                uint32_t z = noise32(&tx.rnd);
                int32_t w = (int32_t)(z >> 16) - 32768;
                tx.a[k] += (w - tx.a[k]) >> 4;          /* the bed: ~450 Hz */
                if ((z & 0xFFFFu) < 420u)               /* a droplet: ~280 a second a side */
                    tx.b[k] = 4000 + (int32_t)((z >> 4) & 0x3FFFu);
                tx.c[k] += (w - tx.c[k]) >> 1;
                (k ? r : l)[i] = (tx.a[k] >> 1) + (((w - tx.c[k]) * tx.b[k]) >> 14);
                tx.b[k] -= tx.b[k] >> 5;
            }
        break;
    case TX_WIND: {                                     /* t0, t1: the cutoffs wandering (Q8 index), t2: their targets */
        if (!(noise32(&tx.rnd) & 31u))
            tx.t2 = (int32_t)(noise32(&tx.rnd) & 0xFFFFu);   /* new targets now and then: 34 .. 78 */
        tx.t0 += (((34 << 8) + (tx.t2 & 0xFF) * 44) - tx.t0) >> 7;
        tx.t1 += (((34 << 8) + (tx.t2 >> 8) * 44) - tx.t1) >> 7;
        tsvf_coef(&tx.wc[0], tx.t0, 95);
        tsvf_coef(&tx.wc[1], tx.t1, 95);
        for (i = 0; i < n; i++)
            for (k = 0; k < 2u; k++) {
                int32_t y = tsvf_lp(&tx.wc[k], tx_n16() >> 2, &tx.wz[k][0], &tx.wz[k][1]);
                (k ? r : l)[i] = clamp(y, -32767, 32767);
            }
        break;
    }
    case TX_RADIO:                                      /* a, b: the band's two low-passes, t0: the burst level (Q8),
                                                         * t1: samples left of the burst, c: the held sample */
        if ((tx.t1 -= (int32_t)n) <= 0) {
            uint32_t z = noise32(&tx.rnd);
            tx.t1 = 1500 + (int32_t)((z >> 8) & 0x3FFFu);   /* 35 .. 400 ms */
            tx.t2 = (z & 3u) == 0u ? 40 << 8 : (110 + (int32_t)((z >> 24) & 0x7Fu)) << 8;   /* (a gap now and then) */
        }
        tx.t0 += (tx.t2 - tx.t0) >> 2;
        for (i = 0; i < n; i++) {
            int32_t w = tx_n16(), y;
            if (!(i & 3u))
                tx.c[0] = w;                            /* coarse: held four samples */
            tx.a[0] += (tx.c[0] - tx.a[0]) >> 1;        /* < ~3 kHz */
            tx.b[0] += (tx.a[0] - tx.b[0]) >> 4;        /* the lows taken out: > ~500 Hz */
            y = (((tx.a[0] - tx.b[0]) >> 1) * (tx.t0 >> 8)) >> 6;
            l[i] = y;
            r[i] = y - (y >> 2);
        }
        break;
    case TX_ROOM:                                       /* a: the rumble, b: its low-pass, c: air */
        for (i = 0; i < n; i++)
            for (k = 0; k < 2u; k++) {
                int32_t w = tx_n16();
                tx.a[k] += (w >> 4) - (tx.a[k] >> 8);
                tx.b[k] += (tx.a[k] - tx.b[k]) >> 5;
                (k ? r : l)[i] = (tx.b[k] >> 1) + (w >> 6);
            }
        break;
    default:
        for (i = 0; i < n; i++)
            l[i] = r[i] = 0;
        break;
    }
}
static void texture_mix(int32_t *l, int32_t *r, uint32_t n)
{
    static int32_t tl[CTL], tr[CTL];
    static const uint8_t BARS[5] = {1, 2, 4, 8, 16};
    uint32_t src = (uint32_t)clamp(song.g[G_TXSRC], 0, TX_N - 1), i, bar;
    /* the sources to about 8000 rms (VINYL ~5000: its crackle peaks), Q8; the user slots as they are (/ 2) */
    static const int16_t TX_SCALE[TX_USR1 + 1] = {0, 800, 301, 693, 1918, 149, 343, 256};
    int32_t lvl = clamp(song.g[G_TXLVL], 0, 127), on, g0, g1, mv, depth, u, lfo, k0, k1, sc;
    tsvf_t fc;
    if (song.playing && !tx.play)
        tx.ph = 0;                                      /* MOVE from the transport's start */
    tx.play = (uint8_t)song.playing;
    on = src && src == tx.src && (song.playing || song.g[G_TXWHEN]) && lvl;
    if (!tx.g && !on) {                                 /* silent: nothing runs (and a new source starts from rest) */
        if (src != tx.src)
            texture_reset(src);
        return;
    }
    if (n > CTL)
        return;
    g0 = tx.g;                                          /* fades over ~0.1 s (238 a block), as DUST's bed */
    g1 = tx.g = clamp(tx.g + (on ? 238 : -238), 0, 32767);
    bar = (uint32_t)FS * 240u / (uint32_t)clamp(song.g[G_BPM], 20, 300);   /* a bar of 4/4, samples */
    tx.ph += (uint32_t)((0xFFFFFFFFu / (bar * BARS[clamp(song.g[G_TXRATE], 0, 4)])) * n);
    lfo = sine_i(tx.ph - 0x40000000u);                  /* (from its top: a start at full) */
    depth = clamp(song.g[G_TXMOVE], 0, 127) * 258;
    u = mulq15(depth, (32767 - lfo) >> 1);              /* 0 .. depth, the dip */
    mv = 32767 - mulq15(u, 21000);                      /* the level breathing: down to ~36 % */
    k0 = 32767 - mulq15(u, 28000);                      /* the brightness: a one-pole closing */
    texture_gen(tx.src, tl, tr, n);
    sc = TX_SCALE[tx.src < TX_USR1 ? tx.src : TX_USR1];
    for (i = 0; i < n; i++) {                           /* each source to its level, MOVE's colour (Q13: no overflow */
        tx.lpm[0] += ((((tl[i] * sc) >> 8) - tx.lpm[0]) >> 2) * (k0 >> 2) >> 11;   /* up to +-260000) */
        tx.lpm[1] += ((((tr[i] * sc) >> 8) - tx.lpm[1]) >> 2) * (k0 >> 2) >> 11;
        tl[i] = tx.lpm[0], tr[i] = tx.lpm[1];
    }
    if (djf_block(&tx.f, clamp(song.g[G_TXTONE], -64, 63), &fc, 40)) {
        djf_run(&tx.f, &fc, tl, n, 0);
        djf_run(&tx.f, &fc, tr, n, 1);
    }
    k1 = mulq15(lvl * lvl * 2, mv);                     /* LEVEL^2 (x 2: Q15 of 4096 at 127 .. ) x MOVE */
    for (i = 0; i < n; i++) {
        int32_t g = g0 + (((g1 - g0) * (int32_t)i) >> CTL_LOG2), gk = mulq15(g, k1);
        if (song.g[G_TXDUCK])
            gk = mulq15(gk, duck.g0 + (((duck.g1 - duck.g0) * (int32_t)i) >> CTL_LOG2));
        l[i] += (tl[i] * (gk >> 4)) >> 11;              /* x LEVEL^2 / 16384: (x * gk / 32768) at full */
        r[i] += (tr[i] * (gk >> 4)) >> 11;
    }
    if (!g1 && src != tx.src)
        texture_reset(src);                             /* faded out: the new source from rest */
}

/* the block's reverb, delay and chorus: fxq's sends into wet_l, wet_r (LNP_FXLATE: the block before's) */
static __attribute__((noinline)) void post_fx(void)
{
    PF_T(pf_x);                                         /* (LNP_PROF: the buses, on whichever core) */
    punch_freeze_feed(fxq.sr, pst.l, pst.r, fxq.n);     /* punch-in FREEZE: the whole dry mix into the held reverb */
    fxq.frz = rev_frz;
    fx_render(fxq.sc, fxq.sd, fxq.sr, wet_l, wet_r, fxq.n);
    PF_ADD(PF_BUSES, pf_x);
    fxq.n = 0;
}
/* the mix with its wet, through DUST, the PUNCH-IN and the master, to pst.out */
static __attribute__((noinline)) void post_out(void)
{
    uint32_t i, n = pst.n;
    int32_t m0, m1, u0, u1, *mix_l = pst.l, *mix_r = pst.r, *out = pst.out;
    uint8_t mute;                                       /* (LIVEnPERF 2.2) lnp_mute, read once */
    static int16_t mute_g = 4096;                       /* LIVEnPERF 2.5: the MUTE's gain at the block's end */
    for (i = 0; i < n; i++) {
        /* LIVEnPERF 2.6 (QA, OVF-01): 36 times full scale at most: DUST's drive (x 7144 / 4) and the MASTER's gain stay in
         * 32 bits (J-CZ1's WIRE KEYS, 8 notes at 127 on 2 or 3 parts at LEVEL 127, went to 52); the output clips long before */
        mix_l[i] = clamp(pst.l[i] + wet_l[i], -1190000, 1190000);
        mix_r[i] = clamp(pst.r[i] + wet_r[i], -1190000, 1190000);
    }
    {
        PF_T(pf_d);
        dust_process(mix_l, mix_r, n);
        PF_ADD(PF_DUST, pf_d);
    }
    {
        PF_T(pf_p);
        punch_process(mix_l, mix_r, n);
        PF_ADD(PF_PUNCH, pf_p);
    }
    PF_T(pf_t);                                         /* (the rest: the master's filter, level, limiter, the output) */
    djf_process(mix_l, mix_r, n);
    for (i = 0; i < n; i++)                             /* (LIVEnPERF 2.6, Auditor: the MASTER's x 4096 in 32 bits) */
        mix_l[i] = clamp(mix_l[i], -2000000, 2000000), mix_r[i] = clamp(mix_r[i], -2000000, 2000000);
    mute = pst.mute;                                    /* (LIVEnPERF 2.2: read once, for MASTER and USB alike) */
    m1 = pst.master;
    m0 = master_cur < 0 ? m1 : master_cur;
    master_cur = m1;
    u0 = mute_g;                                        /* LIVEnPERF 2.2: USB AUDIO = FULL's MUTE ramped as the MASTER's */
    u1 = mute_g = (int16_t)clamp(u0 + (mute ? -512 : 512), 0, 4096);   /* LIVEnPERF 2.5 (Auditor): over 8 blocks, as a
                                                         * track's MUTE (one block was a tick on a bass) */
    m0 = (m0 * u0) >> 12, m1 = (m1 * u1) >> 12;         /* (at rest: x 1, or 0) */
    if (n > CTL)
        n = CTL;                                        /* (the buffers' size) */
    {
        static int32_t ol[CTL], orr[CTL], ul[CTL], ur[CTL];
        static uint8_t usb_was;
        int32_t dcw, dmw, cw = out_fade(0, pst.lowcut, n, &dcw), mw = out_fade(1, pst.mono, n, &dmw);   /* (LIVEnPERF 2.5) */
        if (!cw && dcw) {                               /* LOWCUT coming on: from rest, not where it stopped */
            lc_l1 = lc_l2 = lc_r1 = lc_r2 = 0;
            memset(lce, 0, sizeof lce), memset(uo.lc, 0, sizeof uo.lc), memset(uo.lce, 0, sizeof uo.lce);
        }
        for (i = 0; i < n; i++) {
            int32_t m = m0 + (((m1 - m0) * (int32_t)i) >> CTL_LOG2);
            ol[i] = MULQ12R(mix_l[i], m, 2);           /* (#4: rounded; (x >> 2) * m >> 10 floored to 4 LSB) */
            orr[i] = MULQ12R(mix_r[i], m, 2);
            cw += dcw, mw += dmw;
            master_pre(&ol[i], &orr[i], cw);
            if (mw) {
                int32_t mid = (ol[i] + orr[i]) >> 1;
                ol[i] = out_mix(ol[i], mid, mw), orr[i] = out_mix(orr[i], mid, mw);
            }
            if ((i & 1u)) {                             /* the visualiser: every other sample, as audio.c reads it */
                vis_tap[2u * i] = (int16_t)knee(mix_l[i]);
                vis_tap[2u * i + 1u] = (int16_t)knee(mix_r[i]);
            }
            if (usb_full_now) {                         /* USB AUDIO = FULL: MASTER all the way up (4096) */
                ul[i] = mix_l[i], ur[i] = mix_r[i];     /* (#4: x 4096 / 4096, every bit; it was floored to 4 LSB) */
                if (u0 + u1 < 8192) {                   /* (LIVEnPERF 2.2: muted, or the MUTE's ramp) */
                    int32_t u = u0 + (((u1 - u0) * (int32_t)i) >> CTL_LOG2);
                    ul[i] = MULQ12R(ul[i], u, 2), ur[i] = MULQ12R(ur[i], u, 2);
                }
                master_pre_usb(&ul[i], &ur[i], cw);
                if (mw) {
                    int32_t mid = (ul[i] + ur[i]) >> 1;
                    ul[i] = out_mix(ul[i], mid, mw), ur[i] = out_mix(ur[i], mid, mw);
                }
            }
        }
        lim_block(&lim_dac, ol, orr, n);
        for (i = 0; i < n; i++) {
            out[2u * i] = knee(ol[i]);
            out[2u * i + 1u] = knee(orr[i]);
        }
        if (usb_full_now && !usb_was) {                 /* (a new recording: no old block in its delay) */
            memset(&lim_usb, 0, sizeof lim_usb);
            lim_usb.env = LIM_T, lim_usb.g = 32768, lim_usb.hold = 0;
        }
        usb_was = usb_full_now;
        if (usb_full_now) {
            lim_block(&lim_usb, ul, ur, n);
            for (i = 0; i < n; i++) {
                usb_out[2u * i] = knee(ul[i]);
                usb_out[2u * i + 1u] = knee(ur[i]);
            }
        }
    }
    PF_ADD(PF_TAIL, pf_t);
    pst.n = 0;
}
/* what they read, at the end of a block's mix: the song's values, the dry mix, the sends */
static void post_vals(void)
{
    pst.req = punch.req;
    if (pst.req >= 0 || punch.cur >= 0)                 /* (two divides, for the PUNCH-INs alone) */
        pst.beat = beat_samples(), pst.clk = clk_samples();
    pst.master = (int32_t)song.master_q12;
    pst.dust = (int16_t)song.g[G_DUST], pst.filt = (int16_t)song.g[G_FILT], pst.fade = (int16_t)song.g[G_FXFADE];
    pst.play = (uint8_t)(song.playing != 0), pst.mute = lnp_mute, pst.pwet = lnp_pwet;
    pst.lowcut = fx_lowcut, pst.mono = fx_mono;
}
static void post_take(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        pst.l[i] = acc[0].l[i], pst.r[i] = acc[0].r[i];
        fxq.sc[i] = acc[0].sc[i], fxq.sd[i] = acc[0].sd[i], fxq.sr[i] = acc[0].sr[i];
    }
    fx_take(n);
    post_vals();
    pst.n = n;
}

/* (LIVEnPERF 2.7) the compiler takes it into the interrupt, measured the best (c8f43d56, on both keyboards 2026-12-26);
 * LNP_MIX_OUT: apart, by its symbol, for a build that tools/build.py pins */
static LNP_MIX_FN void mix_block(int32_t *out, uint32_t n)
{
    uint32_t i, c1, b0 = 0, b1 = 0, u0t;                             /* core 1's units; U_BUSES: it has the buses too */
    int32_t *mix_l = acc[0].l, *mix_r = acc[0].r;
    for (i = 0; i < n; i++)
        acc[0].l[i] = acc[0].r[i] = acc[0].sc[i] = acc[0].sd[i] = acc[0].sr[i] = 0;
    {   /* REV / ECHO THROW (2.6): the sends glide to full and back over ~12 ms (17 blocks); set before the hand-off:
         * the units on both cores read them (send_thr) */
        uint32_t q = thr_req | thr_ed;                  /* (2.7: the editor's LIVE page too) */
        thr_rev = lnp_thr(thr_rev, q & 1u);             /* (LIVEnPERF: to SPACE's floor when let go; lnp_core.h) */
        thr_dly = lnp_thr(thr_dly, q & 2u);
    }
    PF_T(pf_b);                                         /* (LIVEnPERF, LNP_PROF: cpu1.h) */
    pst.out = out;
    if (LNP_FXLATE && !pst.n)                           /* (the first block: nothing due) */
        for (i = 0; i < 2u * n; i++)
            out[i] = 0;
    PF_T(pf_e);
    events_block(n);
    PF_ADD(PF_EVENTS, pf_e);
    duck_block(n * (uint32_t)song.g[G_BPM]);
    c1 = cpu1_on() ? units_split() : 0;                 /* core 1's units this block */
    if (LNP_FXLATE && fxq.n && !(lnp_pf_sw & LNP_PF_SW_FX0) && cpu1_units && cpu1_on())   /* (cpu1_units 0: 2ND CORE OFF) */
        b1 = !fx_here() ? U_BUSES | (lnp_pf_sw & LNP_PF_SW_TAIL ? 0u : U_TAIL) : 0u, b0 = !b1;
#if LNP_VSPLIT
    cv.st = CV_OFF;
    for (i = 0; i < NTRK; i++)
        CV_ON(&trk[i]) = 0;
    if (cpu1_units && !(lnp_pf_sw & LNP_PF_SW_CV) && cpu1_on()) {
        c1 = cv_plan(c1, !(b0 | b1) ? 0u : fx_side < 0 && !(lnp_pf_sw & LNP_PF_SW_LEAN) ? 1u : b1 ? 2u : 3u);
        b0 |= b1 != 0;                                  /* (sharing voices: cv_plan's own choice) */
        b1 = c1 & U_BUSES ? U_BUSES | (lnp_pf_sw & LNP_PF_SW_TAIL ? 0u : U_TAIL) : 0u;
        b0 = b0 && !b1;
        c1 &= U_ALL;
        cv.arg = c1 | b1 | n << 8;
    }
#endif
    if (c1)
        for (i = 0; i < n; i++)
            acc[1].l[i] = acc[1].r[i] = acc[1].sc[i] = acc[1].sd[i] = acc[1].sr[i] = 0;
    fx_t1 = 0;
    if ((c1 | b1) && !(LNP_VSPLIT && cv.st == CV_DUE) && !cpu1_run(cpu1_units_job, c1 | b1 | n << 8))   /* (CV_DUE: */
        c1 = b1 = 0;                                    /* track_render hands it over, once the part's voices are ready) */
    {
        PF_T(pf_u);
        u0t = cpu1_ticks();
        mix_units(U_ALL & ~c1, n, &acc[0], part_buf[0]);    /* this core's units, meanwhile */
        u0t = cpu1_ticks() - u0t;
        PF_ADD(PF_UNITS0, pf_u);
        if (LNP_FXLATE && b0) {                         /* (and what comes after the mix, when core 1 has more to do) */
#if LNP_SWITCH
            fx_here_n++;
#endif
            post_fx();
            post_out();
        }
    }
    if (LNP_VSPLIT && cv.st == CV_DUE)                  /* (the part did not get there: the rest of the job, now) */
        cv.st = !(c1 | b1) ? CV_OFF : cpu1_run(cpu1_units_job, cv.arg) ? CV_RUN : CV_LATE;
    if ((c1 | b1) || (LNP_VSPLIT && cv.st != CV_OFF)) {
        uint32_t w0 = cpu1_ticks();
        int late = LNP_VSPLIT && cv.st == CV_LATE ? 1 : cpu1_wait();
        cpu1_wait_ticks += cpu1_ticks() - w0;
        PF_VAL(PF_WAIT, cpu1_ticks() - w0);
        fx_w0 = (fx_w0 * 7u + u0t) / 8u, fx_w1 = (fx_w1 * 7u + fx_t1) / 8u;
        if (late) {                                     /* core 1 did not finish in time: held from now on (cpu1.h);
                                                         * its units here, once (what it half did is this block's glitch) */
            for (i = 0; i < n; i++)
                acc[1].l[i] = acc[1].r[i] = acc[1].sc[i] = acc[1].sd[i] = acc[1].sr[i] = 0;
            cpu1_units_job(c1 | (fxq.n ? b1 & U_BUSES : 0u) | (pst.n ? b1 & U_TAIL : 0u) | n << 8);   /* (the voices lent: voice.c cv_go did them) */
        }
    }
    if (c1) {
        for (i = 0; i < n; i++) {
            acc[0].l[i] += acc[1].l[i];
            acc[0].r[i] += acc[1].r[i];
            acc[0].sc[i] += acc[1].sc[i];
            acc[0].sd[i] += acc[1].sd[i];
            acc[0].sr[i] += acc[1].sr[i];
        }
    }
    if (LNP_TEXTURE)                                    /* (LIVEnPERF: off, not for the stage; its host tests set it) */
        texture_mix(mix_l, mix_r, n);                   /* GLO > TEXTURE (2.6): the bed, dry; after both cores' units
                                                         * (what it adds does not depend on them: the same sum) */
    if (LNP_FXLATE && fxq.n)                            /* (core 1 did not have them: here) */
        post_fx();
    if (LNP_FXLATE && pst.n)
        post_out();
    post_take(n);                                       /* this block's, heard in the next */
#if !LNP_FXLATE
    post_fx();
    post_out();
#endif
    PF_ADD(PF_BLOCK, pf_b);
}
