/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Effects: per-track DIST and INSERT (1.5), then sends into three
 * shared buses (chorus, tempo delay, reverb). Mono sends, stereo dry mix and wet. */
#define DLY_LEN 65536u           /* 1.49 s: 1/4 fits from 41 BPM, 1/4D from 61, 1/2 from 81 */
#define CHO_LEN 2048u
#ifndef YEI_TAPE
#define YEI_TAPE YEI                    /* the Yei's delay is a tape echo, after Roland's RE-201 (jr_delay); 0: 0.8's four types */
#endif
#define DLY_N (DLY_LEN >> YEI_TAPE)     /* (the tape: every other sample, the same time in half the memory) */
static int16_t dly_buf[DLY_N] __attribute__((section(".pool")));
static int16_t cho_buf[CHO_LEN] __attribute__((section(".pool")));
static const uint16_t REV_COMB[4] = {1116, 1188, 1277, 1356};
static const uint16_t REV_AP[2] = {556, 441};
/* the reverbs' samples: int16 in Felucca; the Jr-106 keeps them in 32 bits and runs them at RV_G x its send (24 dB):
 * a Juno patch's send is quiet (its voices leave room for six), and in 16 bits the tail came out a few bits deep,
 * as much noise as reverb. RV_MUL / RV_TZ: a product shifted (rounded down / towards zero) that fits either way */
#if FELUCCA_JUNO
typedef int32_t rv_t;
#ifndef RV_G
#define RV_G 16
#endif
#define RV_LIM 8388607
#define RV_MUL(a, b, sh) ((int32_t)(((int64_t)(a) * (b)) >> (sh)))
#define RV_RND(a, b, sh) ((int32_t)(((int64_t)(a) * (b) + (1 << ((sh) - 1))) >> (sh)))
/* a floor, one up when below zero (Yei 0.6: a loop of floors holds an offset for ever: ROOM left -1 on the bus) */
static inline int32_t RV_UP(int32_t m) { return m - (m >> 31); }
static inline int32_t RV_TZ(int32_t a, int32_t b, uint32_t sh)
{
    int64_t m = (int64_t)a * b;
    return (int32_t)((m + ((m >> 63) & ((1 << sh) - 1))) >> sh);
}
#else
typedef int16_t rv_t;
#define RV_G 1
#define RV_LIM 32767
#define RV_MUL(a, b, sh) (((a) * (b)) >> (sh))
#define RV_RND(a, b, sh) (((a) * (b) + (1 << ((sh) - 1))) >> (sh))
#define RV_UP(m) (m)                    /* (as Felucca: bit for bit) */
static inline int32_t RV_TZ(int32_t a, int32_t b, uint32_t sh)
{
    int32_t m = a * b;
    return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh;
}
#endif
#define RV_CLAMP(v) clamp((v), -RV_LIM - 1, RV_LIM)
#if YEI
/* (0.8.0) an effect at rest: nothing came in and nothing but zeros was written for its longest line: every sample and
 * state it holds is 0, so its output is, and it is not computed until something comes in (only its LFOs and its time
 * go on). Bit for bit as computed: tests/yei_rest_test.c (FX_NOREST 1: always computed) */
#ifndef FX_NOREST
#define FX_NOREST 0
#endif
static int fx_rests(uint32_t rest, uint32_t need, const int32_t *in, uint32_t n)
{
    int32_t x = 0;
    if (FX_NOREST || rest < need)
        return 0;
    while (n--)
        x |= in[n];
    return !x;
}
#endif
#if YEI
#define PL_N 16002u                     /* PLATE's tank, int16 samples (PL_LEN's sum + the two swaying allpasses' room) */
#endif
static union {                          /* ROOM's combs; HALL's lines; PLATE's tank (int16) */
    rv_t comb[1116 + 1188 + 1277 + 1356];
#if YEI
    int16_t pl[PL_N];
#endif
} rev_cu __attribute__((section(".pool")));
#define rev_comb (rev_cu.comb)
static union {                          /* ROOM's allpasses; SPRING's allpass chain (int32: no clamps) */
    rv_t ap[556 + 441];
    int32_t sp[(556 + 441) / 2];
    int16_t pl[107 + 79 + 281 + 211];    /* PLATE's input diffusers */
} rev_u __attribute__((section(".pool")));
#define rev_ap (rev_u.ap)
static struct {
    uint32_t dly_w, cho_w, cho_ph;
    int32_t dly_lp;
    uint16_t comb_i[4], ap_i[2];
    int32_t comb_lp[4];
    uint8_t rtype;                       /* the reverb model running (G_RTYPE: 0 ROOM, 1 SPRING, 2 HALL) */
    uint8_t rs_i;                        /* ROOM's side: its allpass's index (RS_AP) */
    uint16_t sp_w;                       /* SPRING: the loop's write index (SP_MASK) */
    int32_t sp_lp, sp_hp, sp_he, sp_size;   /* .. its loop low-pass, low cut (and its remainder), the loop
                                             * length (Q8, glides) */
    uint32_t sp_ph;                      /* .. the output tap's wobble */
    /* a change of the model (rev_bus): */
    int32_t rv_a, rv_in;                 /* what is off the old one's output, off the new one's send (Q16; 0: nothing) */
    uint16_t rv_clr;                     /* the buffers being cleared: the samples done + 1 (0: not) */
    int16_t rv_p[2];                     /* the SIZE and DAMP it ran with, kept while it fades out (rv_out) */
    uint8_t rv_out;
} fx;
_Static_assert(G_RDAMP == G_RSIZE + 1, "rv_par");
/* the reverb's and the delay's parameters: song's; two cores in the Yei, a copy taken with the sends (c1fx_take): the
 * second core may render them a block later */
#ifdef YEI_C1FX
enum { FXG_RTYPE, FXG_RSIZE, FXG_RDAMP, FXG_JDTYPE, FXG_JDTIME, FXG_JDINT, FXG_JDSND, FXG_N };
static struct {
    int32_t g[FXG_N];
    int32_t d[CTL], v[CTL];              /* the delay's send, the reverb's */
    int32_t w[CTL], t[CTL];              /* their wet (the sides: rev_side, jdly_side); rev_bus's fade */
    uint32_t n;
    /* the first core's: */
    int32_t last[2], dl[2];              /* what they left on the left and the right: the last sample, its step from
                                          * the one before */
    int32_t f[2], df[2];                 /* .. as they fade out (the second core stopped) */
    uint32_t rest;                       /* .. samples of it to go */
    uint8_t st;                          /* C1FX_* */
} c1fx;
#define FXG(k, i) (c1fx.g[FXG_##k + (i)])
#else
#define FXG(k, i) (song.g[G_##k + (i)])
#endif
static __attribute__((noinline)) int32_t rv_par(uint32_t i) { return fx.rv_out ? fx.rv_p[i] : FXG(RSIZE, i); }
#define RV_SIZE rv_par(0)
#define RV_DAMP rv_par(1)

/* SPRING (G_RTYPE 1): one spring of a spring tank (its side: RS_AP, below), in the ROOM's own buffers (no
 * RAM of its own): the input and the loop's return -> a low cut (~110 Hz: a spring carries little bass) ->
 * SP_N stretched first-order allpasses, (a + z^-4) / (1 + a z^-4) (after Valimaki, Parker and Abel: below
 * fs / 8 = 5.5 kHz the group delay rises with frequency, the chirp; each pass round the loop adds more of
 * it: the "boing", the drips) -> the loop's delay line (rev_comb, SP_LEN) -> back through a one-pole
 * low-pass (DAMP) and the decay gain (SIZE). The output: the spring's far end, half way along the loop
 * (the first sound 15 .. 30 ms after the send: the tank's own pre-delay; a slow wobble of a sample or two
 * on it), plus a second, quieter pickup at three quarters (a shorter spring beside it: denser). SIZE sets
 * the loop's length (30 .. 60 ms) and its decay; DAMP the loop's low-pass. The allpasses' states: 4
 * samples each (int32), in rev_ap's memory. Changing the model fades the old one out, then clears both buffers
 * (rev_bus). */
#define SP_LEN 4096u                     /* the loop's line in rev_comb (4937 samples) */
#define SP_MASK (SP_LEN - 1u)
#define SP_N 10u                         /* allpass stages */
#define SP_A 2867                        /* their coefficient, Q12 (0.7: Q12 keeps (x - o) * a in 32 bits up to
                                          * |x - o| < 749000, far past any peak the chain reaches) */
_Static_assert(sizeof rev_comb / sizeof rev_comb[0] >= SP_LEN && sizeof rev_u.sp / 4u >= 4u * (SP_N + 1u), "SPRING in ROOM's buffers");

/* HALL (G_RTYPE 2, 1.2): a smooth, dense, stereo reverb, again in ROOM's buffers (its few states and one block
 * of work in the pool, no .bss). ROOM's 4 combs each ring on their own (the metallic tone); here every echo
 * goes round 8 lines that all feed each other, and they run at half the rate (22.05 kHz: the same memory holds
 * twice the time, so twice the resonances, at half the work; the tail stops near 10 kHz, as a hall's air
 * does). The send (every other sample of it, low-passed 1 2 1; ROOM's level) -> a low cut (~110 Hz: no boom
 * in a long tail) -> 2 allpass diffusers (rev_ap: a drum's click smeared into a burst) -> into the 8 lines
 * (rev_comb, mutually prime lengths, 21 .. 34 ms). Lines 1, 2, 4, 7 are read through slow sines (+-HL_MOD
 * samples, between samples; 0.37 or 0.74 Hz, each in its own phase): the resonances drift instead of ringing.
 * Lines 0, 3, 5, 6, read at their ends, go through a one-pole low-pass (DAMP: the mixing takes every echo
 * through them); every
 * line through its gain (from its length: all decay alike; RT60 below the damping 0.5 s at SIZE 0, 4 s at
 * 90, 9 s at 127; ~2.4 s heard at 90 with DAMP 60); then the 8 x 8 mixing: a conference matrix (Paley,
 * order 8: every line feeds the 7 others, +-1 each, none itself: no flutter at a line's own length), with
 * the send added. Stereo: left lines 0 3 4 -7, right 1 2 5 6 (sums spread over the matrix's rows); the wet
 * bus (mono) gets left + right, rev_side left - right, which mix_block adds to the left and takes from the
 * right (rev_side_mix). Back to 44.1 kHz between samples. Rounding: a loud line's gain rounds to the nearest
 * (the tail decays as it should), a quiet one's towards zero (it ends in exact silence: no limit cycle), and
 * the low-passes keep their steps' remainders (no offset). */
#define HL_NL 8u                         /* lines */
#define HL_NAP 2u                        /* diffusers */
#define HL_NC (CTL / 2u)                 /* a block at half the rate */
#define HL_MOD 8                         /* the taps' swing, samples (read 2 .. 18 samples short of the end) */
#define HL_LPM 0x69u                     /* the lines with a low-pass */
#define HL_KD(d) (32767 - (d) * 180)     /* its coefficient (Q15) for DAMP d: none at 0 .. ~1 kHz at 127 */
#define HL_LOUD (32 * RV_G)              /* a line this loud (two samples' sum) rounds its gain to the nearest */
#define HL_OUT 4                         /* the outputs' gain: the level of ROOM's tail */
static const uint16_t HL_LEN[HL_NL] = {467, 509, 547, 593, 631, 673, 709, 743};   /* (+1 each: the mirror) */
static const uint16_t HL_AP[HL_NAP] = {131, 307};
static const int16_t HL_APG[HL_NAP] = {11469, 10240};               /* Q14: 0.7, 0.625 */
_Static_assert(467 + 509 + 547 + 593 + 631 + 673 + 709 + 743 + HL_NL <= sizeof rev_comb / sizeof rev_comb[0] &&
               131 + 307 <= sizeof rev_u.ap / sizeof rev_u.ap[0], "HALL in ROOM's buffers");
_Static_assert(CTL % 2u == 0u && HL_NC + 2u * HL_MOD + 2u < 467u && HL_NC <= 131u, "HALL: one wrap a block at most");
static struct {                          /* HALL's state (in the pool: no .bss) */
    uint16_t i[HL_NL], d[HL_NAP];        /* the lines' write indices, the diffusers' */
    int32_t lp[HL_NL], le[HL_NL];        /* the low-passes and their steps' remainders */
    int32_t x, m, s, hp, he;             /* the send's last sample, its low cut and that step's remainder; the
                                          * last mid and side out (half rate) */
    int16_t g[HL_NL], sz;                /* the lines' gains / sqrt(7) (Q14), for SIZE sz - 1 (0: none yet) */
    uint32_t ph;                         /* the taps' drift */
    uint8_t side;                        /* sd holds this block's stereo difference (0: the buffers being cleared) */
    int32_t sd[CTL];                     /* the block's left minus right (mix_block: rev_side_mix) */
    int32_t bx[HL_NC], l[HL_NC], r[HL_NC];   /* the block at half the rate: the diffused send, left, right */
    rv_t y[HL_NL][HL_NC];                /* the lines' ends, then what goes back into them */
} hl __attribute__((section(".pool")));
#define rev_side (hl.sd)

/* Yei 0.6: ROOM (AMBIENCE, STUDIO) and SPRING in stereo too, as HALL: the wet bus stays the mid it was (in mono nothing
 * changes) and rev_side gets a second mix of the same echoes, so that each resonance and each frequency leans its own
 * way: left / right correlation ~0.4. ROOM: the combs + + - - through a short allpass (RS_AP) of the
 * side's own. SPRING: the loop's line at two more pickups (a second, slightly different spring): just past the far end,
 * less just before three quarters. No RAM: the allpass lives in HALL's block of work (hl.y, which HALL writes before it
 * reads), SPRING's side has no state */
#define RS_AP 103u
#define RS_K 26                          /* ROOM's side, 1/16 (the mid's allpasses, Freeverb's, give it 7 dB) */
#define SP_W0 64u                        /* SPRING's pickups, samples past the far end / before three quarters */
#define SP_W1 60u
_Static_assert(RS_AP <= sizeof hl.y / sizeof hl.y[0][0] && RS_AP < 256u, "ROOM's side in HALL's work");

/* DIST: low cut -> drive (1x..8x, exponential) -> asymmetric soft clip
 * (a little bias = even harmonics) -> tone low-pass that closes with drive ->
 * make-up gain (straight into tanh over the full band, it would sound like a
 * broken digital fuzz). State per part (track_t dist_*).
 * Yei 0.6 (audit: DRIVE 0 <-> 1 clicked x16 .. x90): dry and driven cross over in 5.8 ms when DRIVE leaves or reaches
 * 0, its filters starting on the sound; any other jump of DRIVE (a CC, a preset) moves the drive, the tone and the
 * make-up as LEVEL (tr_begin: a quarter of the way a block, sample by sample). While nothing moves: the loop as it was,
 * bit for bit. After a silence (tr_on 0) the knob's value at once */
#define DIST_SLOPE 128                                  /* Q15 a sample */
static uint8_t tr_on[NTRK];                             /* 0: the part was silent (power-on): start at the targets
                                                         * (tr_begin) */
static struct { int32_t w, d; } dist_x[NTRK];           /* the driven share now (Q15), the DRIVE now (Q8) */
static inline int32_t dist_g(int32_t d)                 /* DRIVE (Q8) -> the drive, Q20: 1x .. ~9x, gentle at first */
{
    return (4096 + ((d * d) >> 15)) * 256;
}
static __attribute__((noinline)) void track_dist(track_t *t, int32_t *b, uint32_t n)
{
    uint32_t j = (uint32_t)(t - trk) % NTRK, i;
    int32_t d = t->p[P_DIST] * 256, tw = d ? 32768 : 0, w = dist_x[j].w, d0 = dist_x[j].d, d1, mv;
    int32_t g, k, mk, dg = 0, dd = 0, bias = 2400, b0;
    if (!tr_on[j])
        w = tw, d0 = d;
    if (!(w | tw)) {
        dist_x[j].w = 0;
        return;
    }
    if (!w) {                                           /* coming in: from the sound as it is */
        t->dist_hp = 0;
        t->dist_lp1 = t->dist_lp2 = clamp(b[0], -30000, 30000);
        d0 = d;
    }
    if (!d)
        d = d0;                                         /* going out: at the DRIVE it had */
    d1 = d - d0 > -1024 && d - d0 < 1024 ? d : d0 + (d - d0) / 4;   /* the DRIVE at the block's end */
    mv = w != tw || d1 != d0;
    g = dist_g(d0);
    k = 32000 * 256 - d0 * 95;                          /* tone: transparent at low drive .. ~3 kHz, Q23 */
    mk = 30000 * 256 - d0 * 120;                        /* make-up, Q23 */
    if (d1 != d0) {
        dg = (dist_g(d1) - g) / (int32_t)n;             /* (n = 32: exact) */
        dd = (d1 - d0) / (int32_t)n;                    /* (a rest under 32 / 256: made up by the next block's start) */
    }
    b0 = softclip(bias);
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y;
        t->dist_hp += (x - t->dist_hp + 64) >> 7;           /* ~55 Hz low cut: keep the bass out of the clipper */
        y = clamp(x - t->dist_hp, -230000, 230000);         /* (y >> 2) * g fits 32 bits; the clip is flat out there */
        y = softclip((((y >> 2) * (g >> 8)) >> 10) + bias) - b0;   /* >> 2 first: no overflow for loud poly */
        t->dist_lp1 += mulq15(y - t->dist_lp1, k >> 8);    /* two poles: tames the fizz */
        t->dist_lp2 += mulq15(t->dist_lp1 - t->dist_lp2, k >> 8);
        y = mulq15(t->dist_lp2, mk >> 8);
        if (mv) {
            g += dg;
            k -= dd * 95;
            mk -= dd * 120;
            w += clamp(tw - w, -DIST_SLOPE, DIST_SLOPE);
            y = x + mulq16(y - x, (uint32_t)w << 1);
        }
        b[i] = y;
    }
    dist_x[j].w = w;
    dist_x[j].d = d1;
}

/* master: peak limiter in front of the soft clipper. Fast attack (~0.1 ms),
 * ~150 ms release, threshold where tanh is still nearly linear, so chords
 * get quieter instead of crushed. */
#define LIM_T 18000
static int32_t lim_env = LIM_T;
#if YEI
/* (JJ: loud J-106 chords, a little saturated) the gain stays where the peaks put it until none has come near them for
 * 30 ms, and only then goes back: it went back between two peaks of a low note, up and down with each, and bent it
 * (-25 dB of distortion in a chord, now -31, as one note's). Under the limiter: not a sample changed */
#ifndef LIM_HOLD
#define LIM_HOLD 1323
#endif
static int32_t lim_hold;
#endif
#if FELUCCA_JUNO
static volatile int32_t lim_top;        /* Yei 0.6: the highest lim_env has risen to since the screen last took it (its LIM
                                         * readout, jr106.c jr_lim_poll): the limiter's lowest gain, LIM_T / lim_top */
#endif
/* MENU > USB LEVEL FIXED (for #42: record over USB with the speaker turned down): the mix goes to master_out at the
 * full MASTER level, USB audio takes that (audio.c uac_tap), and only then does MASTER scale what the DAC gets
 * (usb_fixed_dac). MASTER (0, the default): MASTER before master_out, as always (USB follows the knob) */
static volatile uint8_t fx_usb_fixed;
#define MASTER_FULL 4096                /* main.c: the MASTER knob's top, Q12 */
/* the MASTER pot (ADC 0..1023, smoothed in main.c) to its level, square law: 0 .. 4088 (Q12) */
static inline uint32_t master_of_pot(uint32_t k10) { return (k10 * k10) >> 8; }
static __attribute__((noinline)) void usb_fixed_dac(int32_t *out, uint32_t n)   /* audio ISR, after uac_tap */
{
    uint32_t i;
    int32_t m = (int32_t)song.master_q12;
    for (i = 0; i < 2u * n; i++)
        out[i] = (out[i] * m) >> 12;                /* (|out| <= 32767 after the soft clip: fits) */
}
static volatile uint8_t fx_lowcut;     /* settings: 1 LOWCUT 12 dB/oct ~110 Hz, 2 BASS+ (the small speaker):
                                        * 12 dB/oct ~220 Hz plus the harmonics of the bass (spk_bass) */
static int32_t lc_l1, lc_l2, lc_r1, lc_r2, dc_l, dc_r, dce_l, dce_r;

/* DC blocker (~2 Hz), always on: a leaky integrator of the input (Q6 state) subtracted from it.
 * The >> 12 step keeps its remainder (error feedback, 0..4095) and adds it to the next one, so no
 * part of the step is lost: the state follows the input exactly, down to 0 after the sound stops.
 * (A rounded step of (x - dc) / 4096 would stop moving at |x - dc| < 2048 and leave an offset of up
 * to +-31 at the output after silence.) */
static inline int32_t dc_block(int32_t x, int32_t *dc, int32_t *err)
{
    int32_t e = (x << 6) - *dc + *err, d = e >> 12;
    *err = e - (d << 12);
    *dc += d;
    return x - ((*dc + 32) >> 6);
}

static int32_t lce[4];
static inline int32_t lowcut1(int32_t x, int32_t *lc, int32_t *err, uint32_t sh)   /* x minus its one-pole low-pass */
{
    int32_t e = x - *lc + *err, d = e >> sh;
    *err = e - (d << sh);
    *lc += d;
    return x - *lc;
}

/* BASS+: what the speaker cannot play, heard through its harmonics. The bass below ~150 Hz is clipped at its
 * own envelope (a level-following trapezoid: odd harmonics), then band-passed ~220 Hz..1 kHz and added.
 * The low-pass has 4 poles (#42: with 2, the trapezoid rebuilt the 300 .. 600 Hz of the mix itself, late,
 * and cancelled up to 6 dB of it; now under 0.5 dB) */
static int32_t sb_lp1, sb_lp2, sb_lp3, sb_lp4, sb_env, sb_h1, sb_h2, sb_hl;
static inline int32_t spk_bass(int32_t m)
{
    int32_t a, t, u;
    sb_lp1 += ((m - sb_lp1) * 692) >> 15;
    sb_lp2 += ((sb_lp1 - sb_lp2) * 692) >> 15;
    sb_lp3 += ((sb_lp2 - sb_lp3) * 692) >> 15;
    sb_lp4 += ((sb_lp3 - sb_lp4) * 692) >> 15;
    a = sb_lp4 < 0 ? -sb_lp4 : sb_lp4;
    if (a > sb_env)
        sb_env += (a - sb_env) >> 2;
    else if (sb_env > 0)
        sb_env -= (sb_env >> 11) + 1;
    t = clamp(sb_lp4 * 8, -sb_env, sb_env);
    sb_h1 += (t - sb_h1) >> 5;
    u = t - sb_h1;
    sb_h2 += (u - sb_h2) >> 5;
    u -= sb_h2;
    sb_hl += (u - sb_hl) >> 3;
    return sb_hl + (sb_hl >> 1);      /* x1.5 (#180: x3 peaked at 1.5 .. 3.5 x a full-scale kick, the limiter */
}                                     /* pulled the mix down up to 16 dB on each hit and the buzz took over) */

/* SPEAKER EQ changed while it sounds (0.6.6; LIVEnPERF 2.5's out_fade): at once it was a step of the output, up to the
 * lows' whole peak. Each EQ fades in and out over LC_XF samples (~12 ms), LOWCUT <-> BASS+ through FLAT, and starts from
 * rest. lc_on the one running, lc_w its share (-1: power-on, there at once); at rest the same samples */
#define LC_XF_LOG2 9u
#define LC_XF (1 << LC_XF_LOG2)
static uint8_t lc_on;
static int32_t lc_w = -1;
static __attribute__((noinline)) void lc_fade(uint32_t want)     /* a sample of it */
{
    if (lc_w < 0) {
        lc_on = (uint8_t)want;
        lc_w = want ? LC_XF : 0;
    } else if (lc_on == want) {
        lc_w += want ? 1 : -lc_w;
    } else if (lc_w > 0) {
        lc_w--;
    } else {
        lc_on = (uint8_t)want;
        lc_l1 = lc_l2 = lc_r1 = lc_r2 = 0;
        lce[0] = lce[1] = lce[2] = lce[3] = 0;
        sb_lp1 = sb_lp2 = sb_lp3 = sb_lp4 = sb_env = sb_h1 = sb_h2 = sb_hl = 0;
    }
}
static __attribute__((noinline)) int32_t lc_mix(int32_t dry, int32_t x)
{
    return dry + (int32_t)(((int64_t)(x - dry) * lc_w) >> LC_XF_LOG2);
}

static inline void master_out(int32_t *l, int32_t *r)
{
    int32_t al, ar, a;
    *l = dc_block(*l, &dc_l, &dce_l);
    *r = dc_block(*r, &dc_r, &dce_r);
    a = fx_lowcut;
    if (lc_on != a || lc_w != (a ? LC_XF : 0))
        lc_fade((uint32_t)a);
    if (lc_on) {                      /* two one-pole high-passes, error feedback as dc_block (the */
        uint32_t sh = lc_on == 2u ? 5u : 6u;        /* rounded step stopped at |x - lc| < 32: an offset) */
        int32_t b = lc_on == 2u ? spk_bass((*l + *r) >> 1) : 0, dl = *l, dr = *r;
        *l = lowcut1(*l, &lc_l1, &lce[0], sh);
        *l = lowcut1(*l, &lc_l2, &lce[1], sh) + b;
        *r = lowcut1(*r, &lc_r1, &lce[2], sh);
        *r = lowcut1(*r, &lc_r2, &lce[3], sh) + b;
        if (lc_w < LC_XF)
            *l = lc_mix(dl, *l), *r = lc_mix(dr, *r);
    }
    al = *l < 0 ? -*l : *l;
    ar = *r < 0 ? -*r : *r;
    a = al > ar ? al : ar;
    if (a > lim_env) {
        lim_env += (a - lim_env) >> 2;
#if YEI
        lim_hold = LIM_HOLD;
#endif
#if FELUCCA_JUNO
        if (lim_env > lim_top)            /* (only while it rises: nothing on the other samples) */
            lim_top = lim_env;
#endif
    }
#if YEI
    else if (a > lim_env - (lim_env >> 4))
        lim_hold = LIM_HOLD;
    else if (lim_hold)
        lim_hold--;
#endif
    else if (lim_env > LIM_T)
        lim_env -= ((lim_env - LIM_T) >> 12) + 1;
    if (lim_env > LIM_T) {
        int32_t g = (int32_t)(((uint32_t)LIM_T << 15) / (uint32_t)lim_env);   /* < 32768 */
        *l = ((*l >> 4) * g) >> 11;                      /* >> 4 first: |l| may be far above Q15 */
        *r = ((*r >> 4) * g) >> 11;
    }
    *l = softclip(*l);
    *r = softclip(*r);
}

/* length of one division (N_DIV order) in samples at the song tempo */
static const uint8_t DIV_DEN[6] = {1, 2, 4, 8, 3, 6};    /* original IDs stay fixed; slow rates append */
static uint32_t midi_beat_samples;                    /* zero until an external clock has a measured tempo */
static uint32_t beat_samples(void)
{
    return song.g[G_CLOCK] && midi_beat_samples ? midi_beat_samples : (uint32_t)FS * 60u / (uint32_t)song.g[G_BPM];
}
static uint32_t div_samples(uint32_t div)
{
    uint32_t quarter = beat_samples();
    return div < 6u ? quarter / DIV_DEN[div] : div < 10u ? quarter << (div - 5u) : quarter / DIV_DEN[div % 6u];
}

#include "perform.c"                                 /* the FX hold layer's effects (the master) */
#include "click.c"                                   /* the metronome's click (after the master: audio.c) */

/* the delay's TIME (params.c N_DTIME): N_DIV's ten (div_samples), then 1.5.1's dotted 1/8D 1/16D 1/4D (10, 11, 12: 3/4,
 * 3/8, 3/2 of a quarter); at most DLY_LEN - 1 samples (1.486 s): 1/4D clamps at 60 BPM and below (1/2 below 81) */
static const uint8_t DIV_DOT[3] = {2, 3, 1};           /* 3 quarters >> this */
static uint32_t delay_samples(void)
{
    uint32_t d = (uint32_t)song.g[G_DTIME];
    uint32_t s = d - 10u < 3u ? (beat_samples() * 3u) >> DIV_DOT[d - 10u] : div_samples(d);
    return s < 16u ? 16u : s >= DLY_LEN ? DLY_LEN - 1u : s;
}

/* ROOM (G_RTYPE 0): 4 damped combs + 2 allpasses (Freeverb-like), added to out; the side in rev_side (RS_AP) */
static __attribute__((noinline)) void rev_room(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, j = fx.rs_i;
    int32_t size = 25000 + RV_SIZE * 50, damp = 32767 - RV_DAMP * 200;
    rv_t *q = hl.y[0];
    hl.side = 1;
    for (i = 0; i < n; i++) {
        int32_t a = 0, d = 0;
        rv_t *c = rev_comb;
        int32_t in = mulq15(rev_in[i], 2580) * RV_G;    /* 1/8 at -4 dB: level as before the allpass fix */
        for (k = 0; k < 4u; k++) {
            int32_t o = c[fx.comb_i[k]];
            fx.comb_lp[k] = o + RV_UP(RV_MUL(fx.comb_lp[k] - o, 32767 - damp, 15));
            c[fx.comb_i[k]] = (rv_t)RV_CLAMP(in + RV_UP(RV_MUL(fx.comb_lp[k], size, 15)));
            if (++fx.comb_i[k] >= REV_COMB[k])
                fx.comb_i[k] = 0;
            a += o;
            if (k == 1u)
                d = 2 * a;
            c += REV_COMB[k];
        }
        {                                               /* the side: d - a = the combs + + - - */
            int32_t o = q[j], v = d - a + (o >> 1);
            q[j] = (rv_t)(RV_G > 1 ? v : RV_CLAMP(v));   /* (32 bits: it fits) */
            rev_side[i] = (o - (v >> 1)) * RS_K / (16 * RV_G);
            j = j + 1u < RS_AP ? j + 1u : 0u;
        }
        c = rev_ap;
        for (k = 0; k < 2u; k++) {
            int32_t o = c[fx.ap_i[k]];
            int32_t v = a + (o >> 1);
            c[fx.ap_i[k]] = (rv_t)RV_CLAMP(v);
            a = o - a;                                  /* Freeverb: out = buf - in (o - v is a notch comb) */
            if (++fx.ap_i[k] >= REV_AP[k])
                fx.ap_i[k] = 0;
            c += REV_AP[k];
        }
        out[i] += a / RV_G;
    }
    fx.rs_i = (uint8_t)j;
}

/* SPRING (see the top), added to out */
static __attribute__((noinline)) void rev_spring(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    uint32_t i, k, s = (uint32_t)RV_SIZE;
    int32_t g = 19661 + (int32_t)s * 85;                /* the loop's gain: 0.6 .. 0.93 */
    int32_t kl = 26000 - RV_DAMP * 160;                 /* its low-pass: ~9 kHz .. ~1.3 kHz */
    int32_t len = (int32_t)(1323u + ((s * 1323u) >> 7)) << 8, L, L2, L3, f, w;
    rv_t *ln = rev_comb;
    int32_t *ap = rev_u.sp;
    if (!fx.sp_size)
        fx.sp_size = len;
    fx.sp_size += clamp(len - fx.sp_size, -256, 256);   /* SIZE glides (a sample a block at most) */
    L = fx.sp_size >> 8;
    fx.sp_ph += 2u * LFO_INC[24];                       /* the wobble: a slow sine, 1.5 samples deep */
    w = (fx.sp_size >> 1) + ((osc_sine(fx.sp_ph) * 3) >> 8);   /* the far end, Q8 */
    L2 = w >> 8;
    f = w & 255;
    L3 = (L * 3) >> 2;
    hl.side = 1;
    for (i = 0; i < n; i++) {
        uint32_t wp = fx.sp_w, j = (wp & 3u) * (SP_N + 1u);
        int32_t x = mulq15(rev_in[i], 2580) * RV_G, r = ln[(wp - (uint32_t)L) & SP_MASK], p, o;
        int32_t t0 = ln[(wp - (uint32_t)L2) & SP_MASK], t1 = ln[(wp - (uint32_t)L2 - 1u) & SP_MASK];
        fx.sp_lp += RV_MUL(r - fx.sp_lp, kl, 15);
        x += RV_TZ(fx.sp_lp, g, 15);                    /* towards 0: a loop of floors would hold an offset */
        o = x - fx.sp_hp + fx.sp_he;                    /* the low cut, its step's remainder kept (as */
        fx.sp_he = o & 63;                              /* dc_block): no dead band to hold an offset in the loop */
        fx.sp_hp += o >> 6;
        x -= fx.sp_hp;
        p = ap[j];                                      /* the chain: ap[j + k], stage k's output 4 samples ago */
        ap[j] = x;
        for (k = 1; k <= SP_N; k++) {                   /* (lossless: bounded by the loop's input, no clamp) */
            int32_t v = RV_TZ(x - ap[j + k], SP_A, 12); /* towards 0, as the loop's gain: floors would feed */
            o = ap[j + k];                              /* the loop a little offset and noise for ever */
            x = v + p;
            p = o;
            ap[j + k] = x;
        }
        ln[wp & SP_MASK] = (rv_t)RV_CLAMP(x);
        fx.sp_w = (uint16_t)(wp + 1u);
        rev_side[i] = (ln[(wp - (uint32_t)(L >> 1) - SP_W0) & SP_MASK] - ln[(wp - (uint32_t)L3 + SP_W1) & SP_MASK]) * 2 / RV_G;
        out[i] += ((t0 + RV_MUL(t1 - t0, f, 8)) * 4 + ln[(wp - (uint32_t)L3) & SP_MASK] * 2) / RV_G;
    }
}

/* HALL's helpers: m / 2^sh rounded towards zero (a product that feeds back must not floor: a loop of floors
 * holds an offset and a little noise for ever) */
static inline int32_t sh_tz(int32_t m, uint32_t sh) { return (m + ((m >> 31) & ((1 << sh) - 1))) >> sh; }
/* 2^-x, x Q16 (0 .. 16): Q15 (32768 at x = 0). 2^-x = 2^u / 2^(i + 1), u = 1 - frac(x); 2^u by a cubic (1e-4) */
static uint32_t exp2_neg(uint32_t x)
{
    uint32_t i = x >> 16, u = 32768u - ((x & 0xFFFFu) >> 1), p = 2579u;
    p = ((p * u) >> 15) + 7409u;
    p = ((p * u) >> 15) + 22780u;
    p = ((p * u) >> 15) + 32768u;
    return i < 15u ? p >> (i + 1u) : 0u;
}
/* the lines' gains for SIZE s: RT60 = 0.5 s * 2^(s / 30); a line of D samples (22.05 kHz) loses 60 dB in
 * RT60 * 22050 / D passes: g = 2^(-D * 3 log2(10) / (22050 * RT60)) = 2^(-D * 59.2 / 65536 * 2^(-s / 30)),
 * at most 0.99, over sqrt(7) (the matrix's rows have 7 entries of +-1: / sqrt(7) makes it orthogonal) */
static __attribute__((noinline)) void hall_gains(int32_t s)
{
    uint32_t q = exp2_neg((uint32_t)s * 65536u / 30u), k, g;
    for (k = 0; k < HL_NL; k++) {
        g = exp2_neg((HL_LEN[k] * 59u * q) >> 15);
        hl.g[k] = (int16_t)(((g > 32440u ? 32440u : g) * 6193u) >> 15);
    }
    hl.sz = (int16_t)(s + 1);
}

/* an allpass diffuser over x[0 .. n) from q (its next samples, no wrap): its state rounded towards zero */
static inline void hall_ap(rv_t *q, int32_t g, int32_t *x, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t y = q[i], v = x[i] + RV_TZ(y, g, 14);
        q[i] = (rv_t)RV_CLAMP(v);
        x[i] = y - RV_RND(v, g, 14);
    }
}
/* a line's end over y[0 .. n) from b (no wrap; b[n] is still the line's: its mirror at the end): between b[i]
 * and b[i + 1], f / 256 of the way (rounded to the nearest: it stays between the two), times its gain g (Q14).
 * The gain's product: rounded to the nearest while the line is loud (lo 0: the tail decays as it should; a
 * truncation would make it die early, the sooner the quieter), towards zero once it is quiet (lo 1: the last
 * steps of the tail, which then ends in exact silence) */
static inline void hall_end(const rv_t *b, int32_t f, rv_t *y, uint32_t n, int32_t g, int lo)
{
    uint32_t i;
    if (lo)
        for (i = 0; i < n; i++)
            y[i] = (rv_t)RV_TZ(b[i] + RV_RND(b[i + 1u] - b[i], f, 8), g, 14);
    else
        for (i = 0; i < n; i++)
            y[i] = (rv_t)RV_RND(b[i] + RV_RND(b[i + 1u] - b[i], f, 8), g, 14);
}
/* a line's end over y[0 .. n) from b (no wrap), through the low-pass (kd, Q15; the state *lp and its step's
 * remainder *le), times its gain g (rounded as hall_end's) */
static inline void hall_end_lp(const rv_t *b, rv_t *y, uint32_t n, int32_t g, int lo, int32_t *lp, int32_t *le,
                               int32_t kd)
{
    uint32_t i;
    int32_t l = *lp, r = *le;
#if FELUCCA_JUNO
    int64_t e;
#define HL_LPSTEP() (e = (int64_t)(b[i] - l) * kd + r, r = (int32_t)(e & 32767), l += (int32_t)(e >> 15))
#else
    int32_t e;
#define HL_LPSTEP() (e = (b[i] - l) * kd + r, r = e & 32767, l += e >> 15)
#endif
    if (lo)
        for (i = 0; i < n; i++) {
            HL_LPSTEP();
            y[i] = (rv_t)RV_TZ(l, g, 14);
        }
    else
        for (i = 0; i < n; i++) {
            HL_LPSTEP();
            y[i] = (rv_t)RV_RND(l, g, 14);
        }
#undef HL_LPSTEP
    *lp = l;
    *le = r;
}
/* the block's HL_NC samples of a circular buffer of len from index d in at most two runs, no wrap inside them:
 * body with s (the run's start in the block) and k (its length); d moves on */
#define HL_RUNS(d, len, k, s, body)                                                         \
    for (s = 0; s < HL_NC; s += k) {                                                        \
        k = (len) - (d) < HL_NC - s ? (len) - (d) : HL_NC - s;                              \
        body;                                                                               \
        d = (d) + k >= (len) ? 0u : (d) + k;                                                \
    }

/* HALL (see the top): a block of the send (n = CTL samples: audio.c) -> the mid added to out, the side into
 * rev_side. At half the rate (HL_NC samples) in passes over the block, each with few states (every line is
 * longer than a block: what the lines give in this block was written before it): the send, every other
 * sample, low cut, diffusers (hl.bx); the lines' ends at their drifting taps, low-passed, scaled (hl.y); the
 * outputs and the matrix; back into the lines; the outputs back to 44.1 kHz. */
#define HL_LFO ((uint32_t)(0.37 * CTL / FS * 4294967296.0))   /* the drift: 0.37 Hz (even lines), 0.74 Hz (odd) */
static __attribute__((noinline)) void rev_hall(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    rv_t *b = rev_comb, *a = rev_ap;
    uint32_t i, k, s, m, d;
    int32_t kd = HL_KD(RV_DAMP), sz = RV_SIZE;
    int32_t xp = hl.x, hp = hl.hp, he = hl.he, mp = hl.m, sp = hl.s;
    (void)n;
    if (hl.sz != sz + 1)                                /* (Yei 0.6: SIZE glides, PLATE <-> CATHEDRAL; from
                                                         * silence at once) */
        hall_gains(hl.sz ? hl.sz - 1 + clamp(sz + 1 - hl.sz, -1, 1) : sz);
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, v;   /* every other sample, 1 2 1 */
        xp = rev_in[2u * i + 1u];
        x = mulq15(clamp(x, -262143, 262143), 2580) * RV_G;   /* (ROOM's level) */
        v = x - hp + he;                                /* the low cut, its step's remainder kept */
        he = v & 31;
        hp += v >> 5;
        hl.bx[i] = x - hp;
    }
    hl.x = xp, hl.hp = hp, hl.he = he;
    for (k = 0; k < HL_NAP; k++) {                      /* the diffusers */
        d = hl.d[k];
        HL_RUNS(d, HL_AP[k], m, s, hall_ap(a + d, HL_APG[k], hl.bx + s, m));
        hl.d[k] = (uint16_t)d;
        a += HL_AP[k];
    }
    hl.ph += HL_LFO;
    for (k = 0; k < HL_NL; k++) {                       /* the lines' ends */
        int32_t g = hl.g[k], f = 0, lo;
        if ((HL_LPM >> k) & 1u)
            d = hl.i[k];                                /* (low-passed: the line's end) */
        else {                                          /* (drifting: HL_MOD + 2 +- HL_MOD samples short of it) */
            uint32_t r = (uint32_t)(((HL_MOD + 2) << 8) +
                                    ((osc_sine(hl.ph * (1u + (k & 1u)) + k * 0x2C000000u) * HL_MOD) >> 7));
            f = (int32_t)(r & 255u);
            d = hl.i[k] + (r >> 8);
            d = d >= HL_LEN[k] ? d - HL_LEN[k] : d;
        }
        s = d + HL_LEN[k] / 2u;                         /* quiet? (two samples half a line apart) */
        s = s >= HL_LEN[k] ? s - HL_LEN[k] : s;
        lo = (b[d] < 0 ? -b[d] : b[d]) + (b[s] < 0 ? -b[s] : b[s]) < HL_LOUD;
        if ((HL_LPM >> k) & 1u) {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end_lp(b + d, hl.y[k] + s, m, g, lo, &hl.lp[k], &hl.le[k], kd));
        } else {
            HL_RUNS(d, HL_LEN[k], m, s, hall_end(b + d, f, hl.y[k] + s, m, g, lo));
        }
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t y0 = hl.y[0][i], y1 = hl.y[1][i], y2 = hl.y[2][i], y3 = hl.y[3][i];
        int32_t y4 = hl.y[4][i], y5 = hl.y[5][i], y6 = hl.y[6][i], y7 = hl.y[7][i], x = hl.bx[i];
        int32_t t, p0, p1, p2, p3, p4, p5, p6;
        hl.l[i] = y0 + y3 + y4 - y7;                    /* the outputs */
        hl.r[i] = y1 + y2 + y5 + y6;
        /* the matrix: C = [0 1; -1 Q], Q (7 x 7) = chi(j - i), the quadratic character mod 7 (+1 at distances
         * 1 2 4, -1 at 3 5 6): row 1 + i of Q y = 2 (the three at +1) - (the sum of the 7) + y_1+i */
        t = y1 + y2 + y3 + y4 + y5 + y6 + y7;
        p0 = y2 + y3 + y5, p1 = y3 + y4 + y6, p2 = y4 + y5 + y7, p3 = y5 + y6 + y1;
        p4 = y6 + y7 + y2, p5 = y7 + y1 + y3, p6 = y1 + y2 + y4;
        y0 += t;
        hl.y[0][i] = (rv_t)RV_CLAMP(t + x);   /* (+ the send: signs spread over the rows) */
        hl.y[1][i] = (rv_t)RV_CLAMP(2 * p0 + y1 - y0 + x);
        hl.y[2][i] = (rv_t)RV_CLAMP(2 * p1 + y2 - y0 + x);
        hl.y[3][i] = (rv_t)RV_CLAMP(2 * p2 + y3 - y0 + x);
        hl.y[4][i] = (rv_t)RV_CLAMP(2 * p3 + y4 - y0 + x);
        hl.y[5][i] = (rv_t)RV_CLAMP(2 * p4 + y5 - y0 + x);
        hl.y[6][i] = (rv_t)RV_CLAMP(2 * p5 + y6 - y0 + x);
        hl.y[7][i] = (rv_t)RV_CLAMP(2 * p6 + y7 - y0 - x);
    }
    b = rev_comb;
    for (k = 0; k < HL_NL; k++) {                       /* back into the lines (and the mirror after a wrap) */
        d = hl.i[k];
        HL_RUNS(d, HL_LEN[k], m, s, for (i = 0; i < m; i++) b[d + i] = hl.y[k][s + i]; if (!d) b[HL_LEN[k]] = b[0]);
        hl.i[k] = (uint16_t)d;
        b += HL_LEN[k] + 1u;
    }
    for (i = 0; i < HL_NC; i++) {                       /* back to 44.1 kHz, between samples */
        int32_t mm = (hl.l[i] + hl.r[i]) * HL_OUT / RV_G, ss = (hl.l[i] - hl.r[i]) * HL_OUT / RV_G;
        out[2u * i] += (mp + mm) >> 1;
        out[2u * i + 1u] += mm;
        rev_side[2u * i] = (sp + ss) >> 1;
        rev_side[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    hl.m = mp, hl.s = sp;
    hl.side = 1;
}


#if YEI
/* PLATE (G_RTYPE 3; Yei 0.7.8, JJ: one reverb that sounds better, as a studio plate): the plate reverberator of
 * Jon Dattorro, "Effect Design, Part 1: Reverberator and Other Filters", J. Audio Eng. Soc. 45 (9), 1997, figure 1,
 * written here from the paper: the send through four allpass diffusers into a tank of two halves that feed each
 * other (a figure of eight), each half an allpass whose length sways slowly, a delay, a low-pass (DAMP), the decay
 * gain (SIZE), a second allpass and a second delay; the outputs are sums of seven taps of the tank each, left and
 * right from different places. At half the rate, as HALL (22.05 kHz: the paper's lengths, given at 29.761 kHz,
 * x 0.741, then to primes), sample by sample (the tank's shortest way round is longer than a block). Its lines are
 * int16 in ROOM's buffers (rev_cu.pl: 16 002 samples, 12.3 KB more than the combs; the diffusers in rev_u.pl); the
 * arithmetic int32, every gain's product rounded towards zero (the tail ends in exact silence). */
enum { PL_A1, PL_D1, PL_A2, PL_D2, PL_B1, PL_D3, PL_B2, PL_D4, PL_NLN };
static const uint16_t PL_LEN[PL_NLN] = {499 + 8, 3299, 1327, 2753, 673 + 8, 3121, 1973, 2341};
static const uint16_t PL_IN[4] = {107, 79, 281, 211};
_Static_assert(499 + 8 + 3299 + 1327 + 2753 + 673 + 8 + 3121 + 1973 + 2341 == PL_N, "PLATE's tank");
#define PL_GI1 24576                    /* the input diffusers' gains (Q15): 0.75, 0.75, 0.625, 0.625 */
#define PL_GI2 20480
#define PL_GD1 22938                    /* the tank's swaying allpasses: 0.70 */
#define PL_GD2 16384                    /* .. its second ones: 0.50 */
#define PL_SWAY 6                       /* samples each way */
#define PL_G 6                          /* the tank's level over ROOM's: its lines are int16, and at ROOM's level their
                                         * rounding was heard as a hiss over the tail (Jim, the first listening page: 12 dB
                                         * over HALL's at 8 .. 11 kHz; at 8 times: HALL's). Eight notes held with the send
                                         * all the way reach 3 300 at 1: 19 800 of 32 767 at 6 */
#define PL_OUT 10                       /* the outputs' gain (/ 4): the level of HALL's tail */
_Static_assert(262143LL * (2580 * PL_G / 2) < 0x7FFFFFFFLL && PL_G % 2 == 0, "PLATE: the send's product in 32 bits");
static struct {
    uint16_t w[PL_NLN], iw[4];
    int32_t lp[2];
    uint32_t ph, ph2;                   /* the two sways' phases (each its own: 1 Hz, 0.7 Hz) */
    uint32_t rest;                      /* blocks in a row with nothing in and only zeros written (fx_rests) */
} pl __attribute__((section(".pool")));
static void pl_reset(void)
{
    uint32_t i;
    for (i = 0; i < PL_NLN; i++)
        pl.w[i] = 0;
    for (i = 0; i < 4u; i++)
        pl.iw[i] = 0;
    pl.lp[0] = pl.lp[1] = 0;
    pl.rest = 0;
}
/* a gain's product (Q15): rounded to the nearest while the sample is loud (the tail decays as it should), towards
 * zero once it is quiet (it ends in exact silence: no limit cycle), as HALL's */
static inline int32_t PL_TZ(int32_t a, int32_t g)
{
    return a > 24 || a < -24 ? (a * g + 16384) >> 15 : RV_TZ(a, g, 15);
}
#ifdef PLDBG
static int32_t pl_max, pl_clip;
static inline int16_t PL_S16(int32_t v) { int32_t a = v < 0 ? -v : v; if (a > pl_max) pl_max = a; if (a > 32767) pl_clip++; return (int16_t)clamp(v, -32768, 32767); }
#else
#define PL_S16(v) ((int16_t)clamp((v), -32768, 32767))
#endif
/* line k's sample d back (1 .. its length) */
#define PL_TAP(k, d) (B[k][pl.w[k] >= (d) ? pl.w[k] - (d) : pl.w[k] + PL_LEN[k] - (d)])
#define PL_PUT(k, v) (nz |= (v), B[k][pl.w[k]] = PL_S16(v), pl.w[k] = pl.w[k] + 1u >= PL_LEN[k] ? 0u : pl.w[k] + 1u)
#define PL_REST (3299u / HL_NC + 2u)    /* blocks: its longest line written over */
_Static_assert(499 + 8 <= 3299 && 3121 <= 3299, "PLATE's longest line");
static __attribute__((noinline)) void rev_plate(const int32_t *rev_in, int32_t *out, uint32_t n)
{
    int16_t *B[PL_NLN], *a;
    uint32_t i, k;
    int32_t sz = RV_SIZE, kd = 32767 - RV_DAMP * 150;   /* DAMP: none at 0 .. ~1.5 kHz at 127 */
    int32_t g = 12124 + sz * 130;                       /* SIZE: the decay gain, 0.37 .. 0.87 (the paper's goes to 0.96:
                                                         * 26 s at 127; this way ~8 s, as HALL's longest) */
    int32_t xp = hl.x, hp = hl.hp, he = hl.he, mp = hl.m, sp = hl.s, sw[2], nz = 0;
    pl.ph += (uint32_t)(1.0 * CTL / FS * 4294967296.0); /* the sway: 1 Hz and 0.7 Hz triangles, Q8 samples */
    pl.ph2 += (uint32_t)(0.7 * CTL / FS * 4294967296.0);
    hl.side = 1;
    if (fx_rests(pl.rest, PL_REST, rev_in, n)) {
        for (i = 0; i < n; i++)
            rev_side[i] = 0;
        return;
    }
    for (k = 0, a = rev_cu.pl; k < PL_NLN; a += PL_LEN[k++])
        B[k] = a;
    for (k = 0; k < 2u; k++) {
        uint32_t p = k ? pl.ph2 + 0x40000000u : pl.ph;
        int32_t t = (int32_t)(p >> 15) & 0x1FFFF;       /* 0 .. 131071 */
        t = t > 65535 ? 131071 - t : t;                 /* 0 .. 65535 */
        sw[k] = ((8 + PL_SWAY) << 8) - ((t * (2 * PL_SWAY)) >> 8);   /* 2 .. 14 samples short of its end */
    }
    for (i = 0; i < HL_NC; i++) {
        int32_t x = (xp + 2 * rev_in[2u * i] + rev_in[2u * i + 1u]) >> 2, v, y, ea, eb, l, r, mm, ss;
        nz |= rev_in[2u * i] | rev_in[2u * i + 1u];
        xp = rev_in[2u * i + 1u];
        x = mulq15(clamp(x, -262143, 262143), 2580 * PL_G / 2) * 2;   /* (ROOM's level, PL_G times; the product in 32 bits) */
        v = x - hp + he;                                /* the low cut, its step's remainder kept */
        he = v & 31;
        hp += v >> 5;
        x -= hp;
        for (k = 0, a = rev_u.pl; k < 4u; a += PL_IN[k++]) {   /* the input diffusers */
            int32_t gi = k < 2u ? PL_GI1 : PL_GI2;
            y = a[pl.iw[k]];
            v = x - PL_TZ(y, gi);
            a[pl.iw[k]] = PL_S16(v);
            nz |= v;
            pl.iw[k] = pl.iw[k] + 1u >= PL_IN[k] ? 0u : pl.iw[k] + 1u;
            x = y + PL_TZ(PL_S16(v), gi);       /* (QA Y79-1: v as the line took it; 32 bits) */
        }
        ea = PL_TAP(PL_D4, PL_LEN[PL_D4]);              /* the halves' ends, into each other */
        eb = PL_TAP(PL_D2, PL_LEN[PL_D2]);
        for (k = 0; k < 2u; k++) {                      /* half k: lines 4 k .. 4 k + 3 */
            uint32_t q = 4u * k, d = PL_LEN[q] - (uint32_t)(sw[k] >> 8);
            int32_t f = sw[k] & 255, y0, y1;
            v = x + PL_TZ(k ? eb : ea, g);
            y0 = PL_TAP(q, d), y1 = PL_TAP(q, d - 1u);  /* the swaying allpass: between two samples */
            y = y0 + (((y1 - y0) * f) >> 8);
            v += PL_TZ(y, PL_GD1);
            PL_PUT(q, v);
            v = y - PL_TZ(PL_S16(v), PL_GD1);
            y = PL_TAP(q + 1u, PL_LEN[q + 1u]);         /* the first delay, its low-pass, the decay */
            PL_PUT(q + 1u, v);
            pl.lp[k] += PL_TZ(y - pl.lp[k], kd);
            v = PL_TZ(pl.lp[k], g);
            y = PL_TAP(q + 2u, PL_LEN[q + 2u]);         /* the second allpass */
            v -= PL_TZ(y, PL_GD2);
            PL_PUT(q + 2u, v);
            v = y + PL_TZ(PL_S16(v), PL_GD2);
            PL_PUT(q + 3u, v);                          /* the second delay */
        }
        l = PL_TAP(PL_D3, 197u) + PL_TAP(PL_D3, 2203u) - PL_TAP(PL_B2, 1417u) + PL_TAP(PL_D4, 1479u)
            - PL_TAP(PL_D1, 1474u) - PL_TAP(PL_A2, 139u) - PL_TAP(PL_D2, 790u);
        r = PL_TAP(PL_D1, 262u) + PL_TAP(PL_D1, 2687u) - PL_TAP(PL_A2, 910u) + PL_TAP(PL_D2, 1980u)
            - PL_TAP(PL_D3, 1564u) - PL_TAP(PL_B2, 248u) - PL_TAP(PL_D4, 90u);
        mm = ((l + r) * PL_OUT / PL_G) >> 2, ss = ((l - r) * PL_OUT / PL_G) >> 2;
        out[2u * i] += (mp + mm) >> 1;                  /* back to 44.1 kHz, between samples */
        out[2u * i + 1u] += mm;
        rev_side[2u * i] = (sp + ss) >> 1;
        rev_side[2u * i + 1u] = ss;
        mp = mm;
        sp = ss;
    }
    hl.x = xp, hl.hp = hp, hl.he = he;
    hl.m = mp, hl.s = sp;
    /* (a low-pass left at +-1 stays there, and gives 0 whatever SIZE and DAMP are: every gain's below 1) */
    pl.rest = nz | hp | mp | sp || (uint32_t)(pl.lp[0] + 1) > 2u || (uint32_t)(pl.lp[1] + 1) > 2u ? 0u : pl.rest + 1u;
}
#endif

/* the reverb's buffers and states to silence (the model changed), RV_CLR samples a call: 0 once it is all done */
#define RV_CLR 1024u
#define RV_NCOMB (sizeof rev_comb / sizeof rev_comb[0])
#define RV_NBUF (RV_NCOMB + sizeof rev_u.ap / sizeof rev_u.ap[0])
#define RV_NCU (sizeof rev_cu / sizeof(int32_t))   /* (rev_ap: odd, the int32 view misses one) */
static __attribute__((noinline)) uint32_t rev_clear_part(uint32_t p)
{
    uint32_t e = p + RV_CLR < RV_NBUF ? p + RV_CLR : RV_NBUF, i;
    rv_t *q = hl.y[0];
    for (; p < e; p++)
        if (p < RV_NCOMB)
            rev_comb[p] = 0;
        else
            rev_ap[p - RV_NCOMB] = 0;
    if (p < RV_NBUF)
        return p;
#if YEI
    for (i = RV_NCOMB * sizeof(rv_t) / sizeof(int32_t); i < RV_NCU; i++)   /* (PLATE's lines past the combs: 3 K words) */
        ((int32_t *)(void *)&rev_cu)[i] = 0;
    pl_reset();
#endif
    for (i = 0; i < 4u; i++)
        fx.comb_lp[i] = 0;
    for (i = 0; i < HL_NL; i++)
        hl.lp[i] = hl.le[i] = 0;
    fx.sp_lp = fx.sp_hp = fx.sp_he = 0;
    hl.x = hl.m = hl.s = hl.hp = hl.he = hl.sz = 0;
    for (i = 0; i < RS_AP; i++)
        q[i] = 0;                                       /* (ROOM's side) */
    return 0;
}
static __attribute__((unused)) void rev_clear(void)     /* all at once (the tests) */
{
    uint32_t p = 0;
    while ((p = rev_clear_part(p)) != 0)
        ;
}

#if FELUCCA_CPU2
/* the dry mix and the sends, as each core adds its parts into them (after Jangada: mx[1] is the second core's,
 * mix_block), and a part's own block (b; mx[0].b also the fade of a reverb model change, after the parts) */
typedef struct { int32_t l[CTL], r[CTL], c[CTL], d[CTL], v[CTL], b[CTL]; } mixsum_t;
static mixsum_t mx[2];
#define mix_l (mx[0].l)
#define mix_r (mx[0].r)
#define send_c (mx[0].c)
#define send_d (mx[0].d)
#define send_r (mx[0].v)
#define part_buf (mx[0].b)
#define SM_DECL , mixsum_t *sm                          /* mix_part / mix_spread: the sums they add into */
#define SM_ARG(x) , (x)
#define SM(f) (sm->f)
#else
/* one core: the arrays of 1.6, the same code (SM(l) = mix_l, ...; send_c .. mix_r are declared below) */
static int32_t part_buf[CTL];                            /* a part's block (mix_part); the fade of a model change */
#define SM_DECL
#define SM_ARG(x)
#define SM(f) SM1_##f
#define SM1_l mix_l
#define SM1_r mix_r
#define SM1_c send_c
#define SM1_d send_d
#define SM1_v send_r
#define SM1_b part_buf
#endif

/* the reverb bus: the model running, added to wet. Yei 0.6 (audit: REV TYPE cut the old tail in 0.7 ms and cleared
 * 6 K samples in one block): when the model changes, the old one goes on, its send and its SIZE / DAMP too, and fades
 * out over 60 ms (turned back to it meanwhile: it comes back up); then the buffers, which they share, are cleared a
 * part a block (4.4 ms), and the new one starts from silence, its send coming in over 12 ms (a chord held does not hit
 * it as a step). in: this block's send (a copy: scaled here) */
#define RV_FADE 24                                      /* Q16 a sample: 62 ms */
#define RV_IN 128                                       /* 11.6 ms */
static void rev_run(const int32_t *in, int32_t *out, uint32_t n)
{
#if YEI
    if (fx.rtype == 3u)
        rev_plate(in, out, n);
    else
#endif
    if (fx.rtype == 2u)
        rev_hall(in, out, n);
    else if (fx.rtype)
        rev_spring(in, out, n);
    else
        rev_room(in, out, n);
}
static __attribute__((noinline)) void rev_bus(int32_t *in, int32_t *wet, uint32_t n)
{
#ifdef YEI_C1FX
    int32_t *t = c1fx.t;                                /* (part_buf is the first core's meanwhile) */
#else
    int32_t *t = part_buf;
#endif
    int32_t rt = FXG(RTYPE, 0), a = fx.rv_a, sig = 0;
    uint32_t i;
    rt = rt == 1 || rt == 2 || (YEI && rt == 3) ? rt : 0;
    hl.side = 0;
    if (fx.rv_clr) {                                    /* the old one is out: its buffers */
        fx.rv_clr = (uint16_t)rev_clear_part(fx.rv_clr - 1u);
        if (fx.rv_clr) {
            fx.rv_clr++;
            return;
        }
        fx.rtype = (uint8_t)rt;
        fx.rv_out = 0;
        fx.rv_a = 0;
        fx.rv_in = 65536;
        return;
    }
    fx.rv_out = rt != fx.rtype;
    if (!fx.rv_out) {
        fx.rv_p[0] = FXG(RSIZE, 0);
        fx.rv_p[1] = FXG(RDAMP, 0);
    }
    if (fx.rv_in)
        for (i = 0; i < n; i++) {
            fx.rv_in -= fx.rv_in > RV_IN ? RV_IN : fx.rv_in;
            in[i] -= mulq16(in[i], (uint32_t)fx.rv_in);
        }
    if (!(fx.rv_out | a)) {
        rev_run(in, wet, n);
        return;
    }
    for (i = 0; i < n; i++) {
        t[i] = 0;
        sig |= in[i];
    }
    rev_run(in, t, n);
    for (i = 0; i < n; i++) {
        a = clamp(a + (fx.rv_out ? RV_FADE : -RV_FADE), 0, 65536);
        sig |= t[i];
        wet[i] += t[i] - mulq16(t[i], (uint32_t)a);
        sig |= rev_side[i];
        rev_side[i] -= mulq16(rev_side[i], (uint32_t)a);
    }
    fx.rv_a = a;
    if (fx.rv_out && (a == 65536 || !sig))              /* (or nothing sounding: no need to wait) */
        fx.rv_clr = 1;
}

/* process the three buses for one block; sends in, wet stereo-equal out */
#if FELUCCA_JUNO
static uint32_t jd_samples(int32_t v)                   /* TIME 0..127 -> samples: 882 x 70^(v / 127) */
{
    static const uint16_t T8[9] = {882, 1499, 2548, 4331, 7362, 12512, 21265, 36143, 61428};   /* 882 x 70^(k / 8) */
    int32_t x = clamp(v, 0, 127) * 8, i = x / 127, f = ((x % 127) << 8) / 127;
    return i >= 8 ? 61428u : (uint32_t)(T8[i] + (((T8[i + 1] - T8[i]) * f) >> 8));
}
/* Jr-106's delay (the FX page: DLY TYPE, DLY TIME, the part's DLY send as its LEVEL), in place of the tempo delay.
 * G_JDTYPE / G_JDTIME (params.c: the inert ids of the old GM drum part, kept by projects and the autosave).
 *   MONO       one line, up to 1.49 s, its feedback low-passed (as Felucca's)
 *   PING-PONG  two lines crossed: the echoes go left, right, left .. (each line up to 0.74 s: half the memory each)
 *   STEREO     two lines, the right one at 3/4 of the left's time, each its own feedback: a wide double echo
 *   ANALOG     one line as a bucket brigade: darker each pass, a slow wobble on its time, a soft clip in the loop
 * Each type has its feedback fixed (as the System-8: TYPE, TIME, LEVEL). TIME 0..127: 20 ms .. 1.4 s (exponential);
 * it glides to a new value (a tape's pitch bend, no click). The lines in 16 bits hold the send x 2 (12 dB over
 * Felucca's: the Juno's sends are quiet); above 24000 at 1/16 (jd_pack: Yei 0.6, audit: a 4-note chord
 * went flat at +-32767; now there is room for +-122000, 14 dB over it, then a soft limit). jdly_side: the left minus
 * right half, which mix_block adds to the left and takes from the right (as HALL's rev_side).
 * Another TYPE (Yei 0.6, audit: it cut the echoes in a sample and cleared 64 K samples in the audio block): the old
 * one goes on, its input too, and fades out over 31 ms (turned back meanwhile: it comes back up), then the new one
 * starts: nothing is cleared, what was written before the change reads as silence (jd.old), its input coming in over
 * 12 ms */
static const int16_t JD_FB[4] = {13107, 14746, 13107, 17039};   /* 0.40, 0.45, 0.40, 0.52 */
static const int16_t JD_LP[4] = {20000, 18000, 20000, 7000};    /* the feedback's low-pass, Q15 (~6 kHz .. ~1.2 kHz) */
static int32_t jdly_side[CTL];
static uint8_t jdly_on;                                 /* jdly_side holds this block's (a stereo type ran) */
#if !YEI_TAPE
static struct {
    int32_t t, lp[2];                                   /* the time (Q8 samples, gliding), the feedback's low-passes */
    uint32_t ph;                                        /* ANALOG's wobble */
    uint32_t old;                                       /* DLY_LEN less the samples written since the type started: a
                                                         * read further back is the line before it (0: none) */
    uint32_t rest;                                      /* blocks in a row with only zeros in and written (fx_rests) */
    int32_t a, in;                                      /* what is off the output (a change), off the input (Q16) */
    uint8_t type;
} jd;
#define JD_FADE 48                                      /* Q16 a sample: 31 ms */
#define JD_IN 128                                       /* 11.6 ms */
/* above 24000 (rare: a loud chord), 1/16 of it into the line, and back; at most 24000 + (98304 + 15794) / 16 */
static __attribute__((noinline)) int32_t jd_pack(int32_t x)
{
    int32_t a = 24000 + (soft_knee((x < 0 ? -x : x) - 24000, 98304) >> 4);
    return x < 0 ? -a : a;
}
static __attribute__((noinline)) int32_t jd_unpack(int32_t y)
{
    return y > 0 ? 24000 + (y - 24000) * 16 : -24000 + (y + 24000) * 16;
}
static inline int32_t jd_load(int32_t y) { return (uint32_t)(y + 24000) <= 48000u ? y : jd_unpack(y); }
static inline int16_t jd_store(int32_t x) { return (int16_t)((uint32_t)(x + 24000) <= 48000u ? x : jd_pack(x)); }
/* a line, t (Q8) behind w */
static inline int32_t jd_read(const int16_t *l, uint32_t mask, uint32_t w, int32_t t, uint32_t old)
{
    uint32_t d = (uint32_t)t >> 8;
    int32_t f = t & 255, a, b;
    if (d + old >= DLY_LEN)
        return 0;                                       /* (written before the type started) */
    a = jd_load(l[(w - d) & mask]);
    b = jd_load(l[(w - d - 1u) & mask]);
    return a + (((b - a) * f) >> 8);
}
/* (0.8.0, QA YR-01) the tail's last steps, up to 24 either way, to 0: a low-pass goes all the way to its input and the
 * feedback rounds towards zero. Both rounded down, and the line stayed at -1 or -2 for good: never at rest */
#define JD_SMALL(a) ((uint32_t)((a) + 24) <= 48u)
static inline int32_t jd_lp(int32_t lp, int32_t a, int32_t k)
{
    int32_t s = mulq16(a - lp, (uint32_t)k);
    return lp + (YEI && !s && a > lp && JD_SMALL(a) ? 1 : s);
}
static inline int32_t jd_fb(int32_t v, int32_t fb)
{
    return YEI && v < 0 && JD_SMALL(v) ? -mulq16(-v, (uint32_t)fb) : mulq16(v, (uint32_t)fb);
}
static __attribute__((noinline)) void jr_delay(const int32_t *dly_in, int32_t *wet, uint32_t n)
{
    uint32_t i, nt = (uint32_t)clamp(FXG(JDTYPE, 0), 0, 3), ty, two, mask, w = fx.dly_w, old, chg;
    int32_t target, fb, kl, lp0, lp1, sig = 0, nz = 0;
    if (nt != jd.type && jd.a >= 65536) {               /* another type, the old one faded out: from silence */
        jd.lp[0] = jd.lp[1] = jd.t = jd.a = 0;
        jd.old = DLY_LEN;
        jd.in = 65536;
        jd.rest = 0;
        jd.type = (uint8_t)nt;
    }
    ty = jd.type;
    chg = nt != ty;
    two = ty == 1u || ty == 2u;
    mask = two ? 32767u : 65535u;
    target = (int32_t)jd_samples(FXG(JDTIME, 0)) << 8, fb = JD_FB[ty] * 2, kl = JD_LP[ty] * 2;
    if (two && target > (32700 << 8))
        target = 32700 << 8;
    if (!jd.t)
        jd.t = target;
    jdly_on = (uint8_t)two;
#if YEI
    if (!(chg | (uint32_t)jd.a | (uint32_t)jd.in) && fx_rests(jd.rest, DLY_LEN / CTL + 1u, dly_in, n)) {
        for (i = 0; two && i < n; i++)
            jdly_side[i] = 0;
        jd.t += clamp(target - jd.t, -64 * (int32_t)n, 64 * (int32_t)n);   /* (n samples' glide) */
        if (ty == 3u)
            jd.ph += 58434u * n;
        fx.dly_w = w + n;
        jd.old -= jd.old < n ? jd.old : n;
        return;
    }
#endif
    old = jd.old, lp0 = jd.lp[0], lp1 = jd.lp[1];
    for (i = 0; i < n; i++, w++) {                      /* (mulq16 by 2 k: mulq15's product, loud lines fit it) */
        int32_t x = dly_in[i] * 2, a, b, t, y, z = 0;
        if (jd.in) {
            jd.in -= JD_IN;
            x -= mulq16(x, (uint32_t)jd.in);
        }
        jd.t += clamp(target - jd.t, -64, 64);          /* the glide: at most 1/4 sample a sample */
        t = jd.t;
        if (ty == 3u) {                                 /* ANALOG: the wobble, +-0.6 ms at 0.6 Hz */
            jd.ph += 58434u;
            t += (osc_sine(jd.ph) * 27) >> 7;
        }
        t = clamp(t, 16 << 8, (int32_t)(mask - 2u) << 8);
        a = jd_read(dly_buf, mask, w, t, old);          /* the line's end (the left's) */
        lp0 = jd_lp(lp0, a, kl);
        if (two) {
            b = jd_read(dly_buf + 32768, mask, w, ty == 2u ? (t * 3) >> 2 : t, old);   /* the right's; STEREO: at 3/4 */
            lp1 = jd_lp(lp1, b, kl);
            y = mulq15(a + b, 6963);                    /* the mid: (l + r) / 2 x 0.85 / 2 */
            z = mulq15(a - b, 6963);                    /* the side */
            /* PING-PONG: the input into the left; each into the other */
            dly_buf[32768u + (w & mask)] = jd_store((ty == 1u ? 0 : x) + jd_fb(ty == 1u ? lp0 : lp1, fb));
        } else
            y = mulq15(ty == 3u ? lp0 : a, 13926);      /* x 0.85 (the line holds x 2) */
        b = jd_fb(ty == 1u ? lp1 : lp0, fb);
        if (ty == 3u)
            b = softclip(b);                            /* the BBD's loop: it saturates softly */
        dly_buf[w & mask] = jd_store(x + b);
        nz |= x | b | lp0 | (two ? lp1 : 0);
        old -= old != 0u;
        if (chg | (uint32_t)jd.a) {                     /* a change of type: the old one fading (or coming back up) */
            sig |= x | y | z;
            jd.a = clamp(jd.a + (chg ? JD_FADE : -JD_FADE), 0, 65536);
            y -= mulq16(y, (uint32_t)jd.a);
            z -= mulq16(z, (uint32_t)jd.a);
        }
        wet[i] += y;
        if (two)
            jdly_side[i] = z;
    }
    fx.dly_w = w;
    jd.old = old, jd.lp[0] = lp0, jd.lp[1] = lp1;
    jd.rest = nz ? 0u : jd.rest + 1u;
    if (chg && !sig)
        jd.a = 65536;                                   /* (nothing sounds: no need to wait) */
}
#else
/* (Yei, JJ 2026-12-25) the tape echo, after Roland's RE-201 Space Echo, in place of the four types above. One loop of
 * tape, three playback heads: what the heads read is the echo and goes back on the tape with the new sound, so every
 * repeat loses highs and a little bass once more and leans on the tape's soft saturation.
 *   DLY TYPE: the heads, as its MODE SELECTOR: 3 | 1+2 | 2+3 | 1+2+3. Their distances are the original's (head 1 69..177,
 *   head 2 131..337, head 3 189..489 ms over REPEAT RATE, Universal Audio's manual of its model): 0.363 : 0.691 : 1.
 *   S ..: stereo, the same heads to the sides (JJ; the original is mono): the first to the left, the last to the right, the one
 *   between them in the middle. Head 3 alone: a fourth head, 13 ms further back, that only the side hears (added to the
 *   left, taken from the right). The middle and what goes back on the tape are the mono type's, sample for sample: left
 *   and right summed give the mono echo, nothing cancels.
 *   DLY TIME: head 3's echo, 20 ms .. 1.4 s as before (the original ends at 489 ms).
 *   INTENSITY (G_JDINT, 0..127, the factory's 60): how much goes back on the tape. 0: each head once. From about 120 the
 *   echo feeds itself and does not end, as the original's, until the knob comes down. Its level holds at about a
 *   played note's (TP_HOLD): from 100 up what goes back is turned down while the heads read more than that.
 *   There the echo's LEVEL at 0 on every part silences it, as ECHO VOLUME, and nothing goes round any more (LEVEL is a
 *   send: alone it only stops feeding the echo, that ends by itself below 100).
 * The motor: a new time comes in slowly, bending the pitch; the time sways a little (wow at 0.3 and 0.7 Hz, flutter at
 * 6 Hz), more the longer the way from the recording head. The amounts of all this, the band and the curve were set by
 * ear and by measure, not read from a circuit.
 * It runs at half the rate (22 kHz: the tape's band ends well below): less to compute and half the memory. n is even */
#define TP_N DLY_N
#define TP_IN 2475                      /* Q12: the recording amplifier's low-pass at 44.1 kHz, 6.5 kHz */
#define TP_LP 2250                      /* Q12: the playback head's at 22 kHz, 2.8 kHz */
#define TP_HOLD 3000                    /* (the heads' peak; the tape's curve alone let it grow 15 dB over the music) */
#define TP_ST 19500                     /* Q15: the sides' levels: 0.7 of LEV (a head 15 dB louder on its side) */
#define TP_ST123 18900                  /* 0.8 of LEV */
#define TP_ST3 17000                    /* ST 3's second head, against the middle's 32767 */
#define TP_HP 6                         /* its low cut, 2^-6 at 22 kHz: 55 Hz */
static struct {
    int32_t t;                                          /* the last head's time, Q8 samples of the tape (22 kHz) */
    int32_t h[4], g[4], s[4];                           /* each head's time, level and level in the side (Q15) at the end
                                                         * of the last block; [3]: ST 3's second */
    int32_t in, in1, lp, hp, y;                         /* the low-passes, the low cut (Q8), the last echo (for the sample
                                                         * between two) */
    int32_t mute;                                       /* LEVEL 0 and INTENSITY past 100: the heads off, Q15 */
    int32_t fb, env;                                    /* what goes back on the tape now, Q16; the heads' level (TP_HOLD) */
    int32_t slp, shp, sy;                               /* the side's lp, hp and y */
    uint32_t ph[3];                                     /* wow, wow, flutter */
    uint32_t old;                                       /* TP_N less the samples recorded since it was blank: a head
                                                         * further back than those reads nothing */
    uint32_t rest;                                      /* blocks in a row with only zeros in and written (fx_rests) */
} jd;
static void jd_blank(void)
{
    uint32_t i;
    jd.t = jd.in = jd.in1 = jd.lp = jd.hp = jd.y = jd.env = jd.slp = jd.shp = jd.sy = 0;
    for (i = 0; i < 4u; i++)
        jd.g[i] = jd.s[i] = 0;
    jdly_on = 0;
    jd.old = TP_N;
    jd.mute = 0;
    jd.rest = 0;
}
/* a head reads m samples of the tape from w on (all recorded before this block: the shortest echo is 7 ms, a block 0.7):
 * t its time, g its level, s its level in the side, each with its step a sample; added to a and b */
static __attribute__((noinline)) void tp_head(int32_t *a, int32_t *b, uint32_t w, uint32_t m, int32_t t, int32_t dt, int32_t g, int32_t dg,
                                              int32_t s, int32_t ds)
{
    uint32_t i;
    for (i = 0; i < m; i++, w++) {
        uint32_t r = w - ((uint32_t)t >> 8);
        int32_t x = dly_buf[r & (TP_N - 1u)];
        x += ((dly_buf[(r - 1u) & (TP_N - 1u)] - x) * (t & 255)) >> 8;
        a[i] += mulq15(x, g);
        t += dt, g += dg;
        if (b) {
            b[i] += mulq15(x, s);
            s += ds;
        }
    }
}
/* the parts' most echo LEVEL (0: none sends) */
static int32_t jd_snd(void)
{
    uint32_t i;
    int32_t m = 0;
    for (i = 0; i < NTRK; i++)
        m = trk[i].p[P_DLY] > m ? trk[i].p[P_DLY] : m;
    return m;
}
#ifdef YEI_C1FX
#define JD_SND() (c1fx.g[FXG_JDSND])
#else
#define JD_SND() jd_snd()
#endif
/* the tape's curve: x - 4/27 x^3 / 32767^2, flat from 49150 up */
static inline int32_t tp_sat(int32_t x)
{
    int32_t a;
    x = clamp(x, -49150, 49150);
    a = (int32_t)(((uint32_t)(x < 0 ? -x : x) * (uint32_t)(x < 0 ? -x : x)) >> 16);
    return x - (((x * a) >> 15) * 9709 >> 15);
}
static inline int32_t tp_lp(int32_t lp, int32_t a, int32_t k)   /* (all the way to 0: as jd_lp above) */
{
    int32_t s = ((a - lp) * k) >> 12;                   /* (a and lp up to +-430000: it fits) */
    return lp + (!s && a > lp ? 1 : s);
}
static __attribute__((noinline)) void jr_delay(const int32_t *dly_in, int32_t *wet, uint32_t n)
{
    static const uint16_t POS[3] = {93, 177, 256};      /* Q8 of TIME */
    static const uint8_t HEADS[4] = {4, 3, 6, 7};       /* which play, bits */
    static const int16_t LEV[4] = {32767, 27853, 27853, 23593};
    static const int32_t FB[2][4] = {{40500, 26500, 26500, 21800}, {74700, 42000, 42000, 34300}};
                                                        /* what goes back of the heads' sum, Q16, at INTENSITY 60 and 127 */
    static const int16_t SIDE[4][4] = {{0, 0, 0, TP_ST3}, {TP_ST, -TP_ST, 0, 0}, {0, TP_ST, -TP_ST, 0}, {TP_ST123, 0, -TP_ST123, 0}};
    static const uint32_t PH[3] = {935080u, 2142900u, 17922000u};   /* 0.3, 0.7, 5.8 Hz a block of 32 */
    uint32_t i, m = n >> 1, w = fx.dly_w, st = (uint32_t)clamp(FXG(JDTYPE, 0), 0, 7), ty = st & 3u;
    int32_t target = (int32_t)jd_samples(FXG(JDTIME, 0)) << 7, sway = 0, nz = 0, in = jd.in, in1 = jd.in1, lp = jd.lp,
            hp = jd.hp, y0 = jd.y, fb, mute, k, d, slp = jd.slp, shp = jd.shp, z0 = jd.sy;
    uint32_t side = (uint32_t)(slp | shp | z0), rests;
    int32_t ha[CTL / 2], hb[CTL / 2];                   /* the heads' sum; the side's */
    d = clamp(FXG(JDINT, 0), 0, 127);
    fb = d <= 60 ? FB[0][ty] * d / 60 : FB[0][ty] + (FB[1][ty] - FB[0][ty]) * (d - 60) / 67;
    mute = d > 100 && !JD_SND();
    if (d > 100 && jd.env > TP_HOLD) {                  /* (never below 100's: more INTENSITY, never fewer repeats) */
        k = (int32_t)(((uint32_t)fb >> 2) * TP_HOLD / (uint32_t)jd.env) << 2;
        fb = FB[0][ty] + (FB[1][ty] - FB[0][ty]) * 40 / 67;
        fb = k > fb ? k : fb;
    }
    fb = jd.fb = jd.t ? jd.fb + clamp(fb - jd.fb, -256, 256) : fb;   /* (0.2 s end to end) */
    d = target - jd.t;
    if (!jd.t)
        jd.t = target;
    else {                                              /* the motor: 0.37 s to 2/3 of the way, at most 1/4 faster */
        int32_t s = d >> 9;
        jd.t += clamp(s ? s : (d > 0), -64 * (int32_t)m, 64 * (int32_t)m);
    }
    for (i = 0; i < 3u; i++)
        jd.ph[i] += PH[i];
    sway = osc_sine(jd.ph[0]) * 3 + osc_sine(jd.ph[1]) * 3 + (osc_sine(jd.ph[2]) >> 1);   /* 0.15 %, 0.15 %, 0.025 %: Q15 x 2^-11 */
    rests = fx_rests(jd.rest, DLY_LEN / CTL + 1u, dly_in, n);
    for (i = 0; i < m; i++)
        ha[i] = hb[i] = 0;
    for (i = 0; i < 4u; i++) {
        int32_t t = i < 3u ? (jd.t >> 8) * (int32_t)POS[i] : jd.t + (287 << 8), g = (HEADS[ty] >> i) & 1u ? LEV[ty] : 0,
                sd = st > 3u ? SIDE[ty][i] : 0;
        t += (int32_t)(((int64_t)t * sway) >> 26);
        t = clamp(t, 40 << 8, (int32_t)(TP_N - 40u) << 8);
        if (((uint32_t)t >> 8) + jd.old + 2u >= TP_N)
            g = sd = 0;                                 /* (nothing recorded there yet) */
        if (!(g | jd.g[i] | sd | jd.s[i])) {
            jd.h[i] = t;
            continue;
        }
        g = jd.g[i] + clamp(g - jd.g[i], -1024, 1024);  /* a head on or off: 23 ms */
        sd = jd.s[i] + clamp(sd - jd.s[i], -1024, 1024);
        if (!(jd.g[i] | jd.s[i]))
            jd.h[i] = t;
        if (!rests)
            tp_head(ha, sd | jd.s[i] ? hb : 0, w, m, jd.h[i], (t - jd.h[i]) / (int32_t)m, jd.g[i], (g - jd.g[i]) / (int32_t)m, jd.s[i],
                    (sd - jd.s[i]) / (int32_t)m);
        side |= (uint32_t)(sd | jd.s[i]);
        jd.h[i] = t, jd.g[i] = g, jd.s[i] = sd;
    }
    jdly_on = 0;
    if (mute | jd.mute) {                               /* (24 ms down or up) */
        d = mute ? 32 : -32;
        k = jd.mute;
        for (i = 0; i < m; i++) {
            k = clamp(k + d, 0, 32768);
            ha[i] = (ha[i] * ((32768 - k) >> 4)) >> 11, hb[i] = (hb[i] * ((32768 - k) >> 4)) >> 11;
        }
        jd.mute = k;
    }
    for (i = 0, d = jd.env - (jd.env >> 5); i < m; i += 4u)
        d = ha[i] > d ? ha[i] : d;
    jd.env = d;
    if (rests) {      /* (the motor goes on) */
        fx.dly_w = w + m;
        jd.old -= jd.old < m ? jd.old : m;
        return;
    }
    for (i = 0; i < m; i++, w++) {
        int32_t x, y, v;
        in = tp_lp(in, dly_in[2u * i], TP_IN);          /* two samples into one: (1 2 1) / 4 */
        x = in1 + 2 * in;
        in1 = tp_lp(in, dly_in[2u * i + 1u], TP_IN);
        x = (x + in1) / 2;                              /* (the tape holds the send x 2, as before) */
        in = in1;
        lp = tp_lp(lp, ha[i], TP_LP);
        hp += lp * 4 - (hp >> TP_HP);                   /* (hp / 2^14 .. of lp: the lows) */
        y = lp - (hp >> (TP_HP + 2));
        v = tp_sat(x + (y < 0 ? -mulq16(-y, (uint32_t)fb) : mulq16(y, (uint32_t)fb)));
        dly_buf[w & (TP_N - 1u)] = (int16_t)v;
        nz |= x | v | lp | y;
        y = mulq15(y, 13926);                           /* x 0.85, as before */
        wet[2u * i] += (y0 + y) >> 1;
        wet[2u * i + 1u] += y;
        y0 = y;
        if (side) {                                     /* the side, through the same band (it never goes back on the tape) */
            slp = tp_lp(slp, hb[i], TP_LP);
            shp += slp * 4 - (shp >> TP_HP);
            y = mulq15(slp - (shp >> (TP_HP + 2)), 13926);
            nz |= slp | y;
            jdly_side[2u * i] = (z0 + y) >> 1;
            jdly_side[2u * i + 1u] = z0 = y;
        }
    }
    if (side) {
        jdly_on = 1;
        if (st < 4u && !nz)
            shp = 0;                                    /* (its last few units: a mono type stops paying for it) */
        jd.slp = slp, jd.shp = shp, jd.sy = z0;
    }
    fx.dly_w = w;
    jd.old -= jd.old < m ? jd.old : m;
    jd.in = in, jd.in1 = in1, jd.lp = lp, jd.hp = hp, jd.y = y0;
    jd.rest = nz ? 0u : jd.rest + 1u;
}
#endif
#endif

/* the chorus line read r (Q8 samples) behind its next write, between two samples */
static inline int32_t cho_tap(int32_t r)
{
    uint32_t ri = (uint32_t)r >> 8;
    int32_t f = r & 255, c0 = cho_buf[(fx.cho_w - ri) & (CHO_LEN - 1u)];
    int32_t c1 = cho_buf[(fx.cho_w - ri - 1u) & (CHO_LEN - 1u)];
    return c0 + (((c1 - c0) * f) >> 8);
}
#if FELUCCA_JUNO && !defined(YEI_CHO_MONO)   /* (YEI_CHO_MONO: tests/yei_velo_test.c, the chorus as 0.1.1) */
static int32_t cho_side[CTL];                           /* (Yei) the chorus bus's left minus right half */
#endif

#ifdef YEI_C1FX
/* (Yei, two cores) the reverb and the delay on the second core, "c1fx 1". Their sends are known only once the part is
 * mixed, so what the second core renders during a block is the block before's: this core takes a copy of the sends and
 * of the parameters at the end of a block (c1fx_take), the next block's job (voice.c c1v_job) has the voices lent and
 * then these, and their wet goes into that block's mix: one block (0.7 ms) late, else the same samples. The dry signal
 * and the chorus are this core's and on time. While the job runs, all that jr_delay and rev_bus write (fx's dly_ and rv_
 * part and the models' states, jd, hl, pl, their lines, jdly_side, c1fx.v w t) is the second core's; this core reads
 * it after C1_WAIT only.
 * Switched while it sounds: the wet dips for two blocks at most (a block repeated or left out would click).
 * The second core stopped: what it had half done is not used and not done again. The wet goes on from its last sample
 * to 0 in 2.9 ms, both effects start again from silence as after a change of type (rv_clr, jd.old), here */
enum { C1FX_HERE, C1FX_LATE, C1FX_HELD };               /* each block here; a block late; w not heard yet (switched on) */
#define C1FX_REST 128u
static void c1fx_take(const int32_t *dly_in, const int32_t *rev_in, uint32_t n)
{
    uint32_t i;
    c1fx.g[FXG_RTYPE] = song.g[G_RTYPE];
    c1fx.g[FXG_RSIZE] = song.g[G_RSIZE];
    c1fx.g[FXG_RDAMP] = song.g[G_RDAMP];
    c1fx.g[FXG_JDTYPE] = song.g[G_JDTYPE];
    c1fx.g[FXG_JDTIME] = song.g[G_JDTIME];
    c1fx.g[FXG_JDINT] = song.g[G_JDINT];
#if YEI_TAPE
    c1fx.g[FXG_JDSND] = jd_snd();
#endif
    for (i = 0; i < n; i++)
        c1fx.d[i] = dly_in[i], c1fx.v[i] = rev_in[i];
    c1fx.n = n;
}
#define JDLY_SIDE(i) (jdly_on ? jdly_side[i] : 0)
static void c1fx_render(void)                           /* on either core */
{
    uint32_t i;
    for (i = 0; i < c1fx.n; i++)
        c1fx.w[i] = 0;
    jr_delay(c1fx.d, c1fx.w, c1fx.n);
    rev_bus(c1fx.v, c1fx.w, c1fx.n);
}
/* the block rendered into the mix, its gain g .. g1 (Q16) */
static __attribute__((noinline)) void c1fx_out(int32_t *wet, uint32_t n, int32_t g, int32_t g1)
{
    uint32_t i;
    int32_t dg = (g1 - g) / (int32_t)n, w = 0, s = 0, w1 = 0, s1 = 0;
    for (i = 0; i < n; i++) {
        w1 = w, s1 = s;
        w = c1fx.w[i];
        s = (hl.side ? rev_side[i] : 0) + JDLY_SIDE(i);
        if (g != 65536 || dg) {
            g += dg;
            w = mulq16(w, (uint32_t)g);
            s = mulq16(s, (uint32_t)g);
        }
        wet[i] += w;
        mix_l[i] += s;
        mix_r[i] -= s;
    }
    c1fx.last[0] = w + s;
    c1fx.last[1] = w - s;
    c1fx.dl[0] = c1fx.last[0] - (w1 + s1);
    c1fx.dl[1] = c1fx.last[1] - (w1 - s1);
}
static __attribute__((noinline)) void c1fx_stopped(void)
{
    uint32_t i;
    fx.rv_clr = 1;                                      /* the reverb: its buffers cleared, then in from silence */
    for (i = 0; i < 4u; i++)
        fx.comb_i[i] = 0;
    fx.ap_i[0] = fx.ap_i[1] = fx.rs_i = fx.sp_w = 0;
    fx.sp_size = 0;
    for (i = 0; i < HL_NL; i++)
        hl.i[i] = 0;
    for (i = 0; i < HL_NAP; i++)
        hl.d[i] = 0;
    hl.side = 0;
#if YEI_TAPE
    jd_blank();                                         /* the delay: what its tape holds reads as silence */
#else
    jdly_on = 0;
    jd.lp[0] = jd.lp[1] = jd.t = jd.a = 0;              /* the delay: what its line holds reads as silence */
    jd.old = DLY_LEN;
    jd.in = 65536;
    jd.rest = 0;
    jd.type = (uint8_t)clamp(song.g[G_JDTYPE], 0, 3);
#endif
    for (i = 0; i < 2u; i++)
        c1fx.f[i] = c1fx.last[i], c1fx.df[i] = c1fx.dl[i];
    c1fx.rest = C1FX_REST;
    c1fx_fail = 0;
    c1fx_lost++;
}
static void c1fx_bus(const int32_t *dly_in, const int32_t *rev_in, int32_t *wet, uint32_t n)
{
    uint32_t i, st = c1fx.st, want = c1fx_on && C1_ON();
    if (c1fx_busy) {
        uint32_t w0 = C1V_TICKS();
        c1fx_busy = 0;
        c1fx_fail = C1_WAIT() != 0;
        w0 = C1V_TICKS() - w0;
        c1b_wait += w0;
        if (!c1fx_fail)
            c1b_to(&c1b_fx, (int32_t)c1b_tf);
        if (w0 > c1v_wait_max)
            c1v_wait_max = w0;
    } else if (c1fx_due && !c1fx_fail) {                /* (nobody took it) */
        c1fx_render();
    }
    c1fx_due = 0;
    if (c1fx_fail) {                                    /* (this block's sends are lost too) */
        c1fx_stopped();
        c1fx.st = C1FX_HERE;
    } else if (st == C1FX_LATE && want) {
        c1fx_out(wet, n, 65536, 65536);
        c1fx_take(dly_in, rev_in, n);
        c1fx_due = 1;
    } else if (st == C1FX_HELD && want) {
        c1fx_out(wet, n, 0, 65536);
        c1fx_take(dly_in, rev_in, n);
        c1fx_due = 1;
        c1fx.st = C1FX_LATE;
    } else {
        if (st == C1FX_LATE)                            /* switched off: the block before's out, this one's in */
            c1fx_out(wet, n, 65536, 0);
        c1fx_take(dly_in, rev_in, n);
        c1fx_render();
        c1fx_out(wet, n, st == C1FX_HERE ? 65536 : 0, want ? 0 : 65536);
        c1fx.st = want ? C1FX_HELD : C1FX_HERE;
    }
    if (c1fx.rest)
        for (i = 0; i < n && c1fx.rest; i++) {
            c1fx.rest--;
            c1fx.f[0] += c1fx.df[0] = c1fx.df[0] * 3 / 4;   /* (it was moving: it slows down, no corner) */
            c1fx.f[1] += c1fx.df[1] = c1fx.df[1] * 3 / 4;
            mix_l[i] += c1fx.f[0] / (int32_t)C1FX_REST * (int32_t)c1fx.rest;
            mix_r[i] += c1fx.f[1] / (int32_t)C1FX_REST * (int32_t)c1fx.rest;
        }
}
#endif

/* the most the reverb takes (audit: the parts' sends summed, REV THROW, went past what its 32-bit products hold): over
 * three parts' full sends; one part's (65540 at most) never reaches it */
#define RV_INMAX 165000
static void fx_buses(const int32_t *cho_in, const int32_t *dly_in, const int32_t *rev_in, int32_t *wet,
                     uint32_t n)
{
    uint32_t i, dl = delay_samples();
    int32_t fb = song.g[G_DFDBK] * 230, col = 2000 + song.g[G_DCOLOR] * 240;
    int32_t dmix = song.g[G_DMIX] * 258;
    int32_t cdepth = song.g[G_CDEPTH] * 6;
    static int32_t rin[CTL];                            /* the reverb's send, clamped (rev_bus) */
    uint32_t cinc = LFO_INC[song.g[G_CRATE] & 127] / CTL;
    if (!YEI && pf.ew1 && fb < THR_FB)
        fb += mulq16(THR_FB - fb, (uint32_t)pf.ew1 << 1);   /* ECHO THROW (perform.c): more feedback while held, 0.7
                                                             * at most (the loop's gain below 1: it never runs away) */
#if FELUCCA_JUNO
    (void)dl, (void)fb, (void)col, (void)dmix;         /* (Jr-106: jr_delay) */
#endif
    for (i = 0; i < n; i++) {
        int32_t y = 0, r;
        rin[i] = clamp(rev_in[i], -RV_INMAX, RV_INMAX);
#if !FELUCCA_JUNO
        int32_t x;
#endif
        /* chorus: modulated short delay, 5..15 ms */
        cho_buf[fx.cho_w & (CHO_LEN - 1u)] = (int16_t)clamp(cho_in[i] >> 1, -32768, 32767);
        fx.cho_ph += cinc;
        r = (400 << 8) + ((osc_sine(fx.cho_ph) + 32768) * cdepth >> 8);   /* Q8 delay: read between samples */
#if FELUCCA_JUNO && !defined(YEI_CHO_MONO)
        {                                               /* (Yei 0.3.1, JJ) stereo: the left tap and a right one with */
            int32_t a = cho_tap(r), b = cho_tap((400 << 8) + ((osc_sine(fx.cho_ph + 0x80000000u) + 32768) * cdepth >> 8));
            y += a + b;                                 /* its LFO opposite: their mean to both, half their */
            cho_side[i] = a - b;                        /* difference to the left and from the right (mix_block) */
        }
#else
        y += cho_tap(r) << 1;
#endif
        fx.cho_w++;
#if !FELUCCA_JUNO
        /* delay with a low-passed feedback */
        x = dly_buf[(fx.dly_w - dl) & (DLY_LEN - 1u)];
        fx.dly_lp += mulq15(x - fx.dly_lp, col);
        dly_buf[fx.dly_w & (DLY_LEN - 1u)] =
            (int16_t)clamp((dly_in[i] >> 1) + mulq15(fx.dly_lp, fb), -32768, 32767);
        fx.dly_w++;
        y += mulq15(x << 1, dmix);
#endif
        wet[i] = y;
    }
#ifdef YEI_C1FX
    c1fx_bus(dly_in, rin, wet, n);                      /* (both, and their sides, on either core) */
#else
#if FELUCCA_JUNO
    jr_delay(dly_in, wet, n);                           /* Jr-106: its own delay (above) */
#endif
    rev_bus(rin, wet, n);
#endif
}

/* after the buses: the reverb's stereo difference to the left and from the right of the dry mix (the wet bus adds the
 * same to both) */
static __attribute__((noinline)) void rev_side_mix(int32_t *l, int32_t *r, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        l[i] += rev_side[i];
        r[i] -= rev_side[i];
    }
}

/* INSERT (1.5, Discussions #78 and #177): one effect per track, after DIST and before the SLICER, with a dry / wet
 * MIX. TYPE (P_ITYPE, N_ITYPE; stored, append-only) and its three values A B C (P_IA .. P_IC, what they mean: params.c
 * ins_desc):
 *   SOFT HARD FOLD FUZZ  DRIVE (1x .. ~13x, squared), TONE (two one-pole low-passes at F_CUTOFF), LEVEL (F_DB, as the
 *                        track's LEVEL: 112 is 0 dB). A slow low cut in front (~27 Hz), a DC blocker after (FUZZ is
 *                        lopsided). SOFT tanh, HARD a flat clip at a voice's level, FOLD a triangle folder (the wave
 *                        reflected at +-16384: every fold more harmonics), FUZZ a hard top and a soft, halved bottom;
 *   CRUSH                BITS (1 .. 16, of a voice's full scale), RATE (a held sample, 689 Hz .. 44.1 kHz, INS_HOLD:
 *                        aliasing as the old samplers), LPF (two one-pole low-passes at F_CUTOFF after them, #177);
 *   PHASR                RATE (F_LFOHZ), DEPTH (the sweep around ~850 Hz: 0 still .. the whole 150 Hz .. 4.8 kHz),
 *                        FDBK (0 .. 0.7): the FX layer's four all-pass stages (perform.c PH_A), mono, per track;
 *   FLANG CHOR           RATE, DEPTH, FDBK: a 256-sample line per track (5.8 ms); FLANG swept 0.25 .. 5 ms (the FX
 *                        layer's squared triangle), feedback 0 .. 0.85; CHOR a sine around 3.2 ms (+-2.3 ms at DEPTH
 *                        127), feedback 0 .. 0.4. A DC blocker on the swept copy (a clipped loud input is lopsided).
 * The swept ones are the pedals': their wet is (dry + swept) / 2, the notches need both, so MIX 100 % is the whole
 * effect and less a lighter one. MIX (P_IMIX) blends dry and wet linearly; MIX 0 or TYPE OFF: the track bit for bit
 * as before (nothing runs). MIX glides (2.9 ms, SL_SLOPE); a TYPE change fades the old one out, clears the state,
 * fades the new one in; so does a start from MIX 0 (no stale line or filter). FLANG and CHOR coming in over a sound
 * first fill their line, dry (5.8 ms, the input ramped into it): the swept copy came in as a step (Yei 0.6). With
 * SPREAD (mix_spread) the insert takes the mono sum b, as DIST does; the side passes it by.
 * Order: DIST -> INSERT -> SLICER: the insert colours the sound as DIST does; the SLICER's gate (and its STUT
 * recordings) comes after, so its edges stay sharp (no flanger feedback or phaser ringing smears them) and a STUT
 * repeats the processed sound. State in the pool, per track (ins[], 588 B each); noinline, its own loops: the audio
 * ISR's inlined path gains one test per part (track_t ins_run) */
enum { IT_OFF, IT_SOFT, IT_HARD, IT_FOLD, IT_FUZZ, IT_CRUSH, IT_PHASER, IT_FLANGER, IT_CHORUS, IT_N };
#define IL_LEN 256u                     /* FLANG / CHOR: the line, samples (a power of 2: masked) */
static const uint8_t INS_HOLD[16] = {64, 48, 40, 32, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1};   /* CRUSH RATE */
typedef struct {
    int32_t w;                          /* the wet share now, Q15 */
    uint8_t type;                       /* the type running */
    uint8_t cnt;                        /* CRUSH: samples left of the held one */
    uint16_t wp;                        /* FLANG / CHOR: the line's next write */
    uint16_t fill;                      /* .. samples to write before it is heard (a start on a sounding part) */
    int16_t v[3];                       /* A B C as it plays them: a type fading out keeps its own (Yei 0.6) */
    uint32_t ph;                        /* the sweep's phase */
    int32_t dep;                        /* FLANG / CHOR: DEPTH now, Q12: it glides to v[1] */
    /* from here on: the sound it holds (part_rest) */
    int32_t hp, lp1, lp2, dc, hold;     /* low cut (Q8), the two low-passes, DC blocker (Q8), CRUSH's held sample */
    int32_t px[PH_ST], py[PH_ST], fb;   /* PHASR: each stage's last input and output, the fed back */
    int16_t line[IL_LEN];               /* FLANG / CHOR, at a quarter (headroom) */
} ins_t;
static ins_t ins[NTRK] __attribute__((section(".pool")));

static inline int32_t ins_mixq(int32_t m) { return m >= 127 ? 32768 : m <= 0 ? 0 : m * 258; }   /* MIX -> Q15 */
/* the one-pole low-pass (topology-preserving) coefficient of cutoff index c, Q16: G = g / (1 + g), g = tan(pi fc / FS) */
static int32_t ins_lpk(int32_t c)
{
    uint32_t g = SVF_G[clamp(c, 0, 127)];
    return (int32_t)((g << 16) / (4096u + g));
}
/* the drives' and CRUSH's shape of v (a voice's full scale 32768; v already through DRIVE): the curve the INSERT
 * graph draws too */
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
static inline uint32_t ins_bits_sh(int32_t a) { return 15u - (uint32_t)(clamp(a, 0, 127) >> 3); }   /* BITS 1..16 */

/* SOFT .. FUZZ: low cut -> DRIVE -> shape -> TONE -> LEVEL -> DC blocker; CRUSH: held sample -> bits -> LPF */
static __attribute__((noinline)) void ins_drive(ins_t *s, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, ty = s->type, crush = ty == IT_CRUSH, sh = ins_bits_sh(s->v[0]);
    uint32_t hold = INS_HOLD[clamp(s->v[1], 0, 127) >> 3];
    int32_t a = s->v[0], g = 4096 + a * a * 3;          /* DRIVE, Q12: 1x .. 12.8x, gentle at first */
    int32_t k = ins_lpk(crush ? s->v[2] : s->v[1]), lvl = crush ? 4096 : LEVEL_Q12[s->v[2] & 127];
    for (i = 0; i < n; i++) {
        int32_t x = b[i], y, v;
        s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
        if (crush) {
            if (!s->cnt) {
                s->hold = ins_shape(IT_CRUSH, clamp(x, -262144, 262143), sh);
                s->cnt = (uint8_t)hold;
            }
            s->cnt--;
            y = s->hold;
        } else {
            s->hp += ((x << 8) - s->hp) >> 8;            /* ~27 Hz low cut (Q8: no offset left by the rounding) */
            v = clamp(x - (s->hp >> 8), -230000, 230000);
            y = ins_shape(ty, ((v >> 3) * g) >> 9, 0);    /* (>> 3 first: 32 bits) */
        }
        y <<= 4;                                        /* (x16: the low cutoffs' rounding leaves no offset) */
        v = mulq16(y - s->lp1, (uint32_t)k);             /* TONE / LPF: two one-pole low-passes */
        y = v + s->lp1;
        s->lp1 = y + v;
        v = mulq16(y - s->lp2, (uint32_t)k);
        y = v + s->lp2;
        s->lp2 = y + v;
        y = (y + 8) >> 4;
        if (!crush) {
            y = (y * lvl) >> 12;                        /* LEVEL */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (FUZZ's lopsided halves) */
            y -= s->dc >> 8;
        }
        b[i] = pf_mix(x, y, s->w);
    }
}

/* PHASR, FLANG, CHOR: the sweep at RATE (one LFO per track), DEPTH, FDBK */
static __attribute__((noinline)) void ins_swept(ins_t *s, int32_t *b, uint32_t n, int32_t tw)
{
    uint32_t i, inc = LFO_INC[clamp(s->v[0], 0, 127)] / CTL, dep = (uint32_t)clamp(s->v[1], 0, 127);
    int32_t c = clamp(s->v[2], 0, 127);
    if (s->type == IT_PHASER) {                         /* the coefficients a block at a time (at its middle) */
        uint32_t tr = pf_tri(s->ph + (n >> 1) * inc), q = 32768u + (uint32_t)(((int32_t)tr - 32768) * (int32_t)dep / 127);
        int32_t a = PH_A[q >> 11] + (((PH_A[(q >> 11) + 1u] - PH_A[q >> 11]) * (int32_t)(q & 2047u)) >> 11);
        int32_t fbk = c * 180;                          /* 0 .. 0.7, Q15 */
        for (i = 0; i < n; i++) {
            int32_t x = b[i], xs = clamp((x + 4) >> 3, -16383, 16383), u = xs + ((s->fb * fbk + 16384) >> 15), y = u;
            uint32_t st;
            s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            for (st = 0; st < PH_ST; st++) {            /* y = a (u - y1) + u1 */
                y = clamp(s->px[st] + ((a * (u - s->py[st]) + 8192) >> 14), -65535, 65535);
                s->px[st] = u;
                s->py[st] = y;
                u = y;
            }
            s->fb = clamp(y, -32767, 32767);
            y <<= 2;                                    /* (y: at an eighth) */
            s->dc += ((y << 8) - s->dc) >> 9;           /* DC blocker, ~14 Hz (a clipped loud input is lopsided) */
            b[i] = pf_mix(x, (x >> 1) + y - (s->dc >> 8), s->w);   /* (dry + all-passed) / 2 */
        }
        s->ph += n * inc;
        return;
    }
    {
        int32_t chorus = s->type == IT_CHORUS, fbk = c * (chorus ? 103 : 219);   /* 0 .. 0.4 / 0 .. 0.85, Q15 */
        int32_t dt = (int32_t)(dep << 12);
        for (i = 0; i < n; i++, s->ph += inc) {
            int32_t x = b[i], r0, r1, v, fr;
            uint32_t d;                                 /* the delay, Q16 samples */
            int32_t xl = x >> 2;
            if (s->dep != dt) {                         /* DEPTH turned under a note (0.6.6): ~12 ms, a step of it moved the */
                int32_t e = dt - s->dep;                /* read point at once, up to 209 samples: a click per detent */
                s->dep += (e >> 9) + (e > 0 ? (e & 511) != 0 : 0);   /* (at least 1, so it arrives) */
            }
            if (s->fill) {                              /* filling the line: 128 samples of ramp, still dry */
                s->fill--;
                fr = (int32_t)(IL_LEN - s->fill);
                xl = fr < 128 ? (xl * fr) >> 7 : xl;
            } else {
                s->w += clamp(tw - s->w, -SL_SLOPE, SL_SLOPE);
            }
            if (chorus) {
                d = (uint32_t)((140 << 16) + ((osc_sine(s->ph) * (s->dep >> 8) * 25) >> 8));   /* 3.2 +- 2.3 ms */
            } else {
                uint32_t dq = ((uint32_t)s->dep * 516u) >> 12;   /* DEPTH, Q16 */
                uint32_t tr = pf_tri(s->ph), sw = (tr * tr) >> 16;   /* longer near the short end (perform.c) */
                d = (11u << 16) + 209u * (((sw >> 1) * dq) >> 15);  /* 0.25 .. 5 ms */
            }
            r0 = (int32_t)(s->wp - (d >> 16)) & (int32_t)(IL_LEN - 1u);
            r1 = (r0 - 1) & (int32_t)(IL_LEN - 1u);
            fr = (int32_t)((d >> 1) & 0x7FFFu);
            v = s->line[r0] + (((s->line[r1] - s->line[r0]) * fr) >> 15);
            s->line[s->wp] = (int16_t)clamp(xl + softclip(mulq15(v, fbk)), -32767, 32767);
            s->wp = (uint16_t)((s->wp + 1u) & (IL_LEN - 1u));
            v <<= 1;                                    /* (v: at a quarter) */
            s->dc += ((v << 8) - s->dc) >> 9;           /* DC blocker (the line's clip on a loud lopsided wave) */
            b[i] = pf_mix(x, (x >> 1) + v - (s->dc >> 8), s->w);   /* (dry + delayed) / 2 */
        }
    }
}

/* the INSERT at rest at once (mix_part: its TYPE changed while the part was silent, its fade never ran) */
static __attribute__((noinline)) void ins_rest(track_t *t)
{
    memset(&ins[(uint32_t)(t - trk) % NTRK], 0, sizeof(ins_t));
    t->ins_run = 0;
}

/* the track's INSERT on its block b (mix_part, mix_spread): nothing while TYPE is OFF or MIX is 0 and faded */
static __attribute__((noinline)) void track_insert(track_t *t, int32_t *b, uint32_t n)
{
    ins_t *s = &ins[(uint32_t)(t - trk) % NTRK];
    int32_t ty = clamp(t->p[P_ITYPE], 0, IT_N - 1), tw;
    if (s->type != ty && !s->w) {                       /* faded out: the new type from rest */
        s->type = (uint8_t)ty;
        s->fill = 0;
    }
    tw = s->type == ty && ty ? ins_mixq(t->p[P_IMIX]) : 0;
    if (!s->w && !s->fill) {
        if (!tw) {
            t->ins_run = 0;
            return;                                     /* dry: bit for bit */
        }
        memset(s, 0, sizeof *s);                        /* starting: no stale line or filter */
        s->type = (uint8_t)ty;
        if (ty >= IT_FLANGER && tr_on[(uint32_t)(t - trk) % NTRK])
            s->fill = IL_LEN;                           /* (on a silent part the empty line is the sound: at once) */
    }
    if (s->type == ty) {
        s->v[0] = t->p[P_IA];
        s->v[1] = t->p[P_IB];
        s->v[2] = t->p[P_IC];
    }
    if (!s->w || !tr_on[(uint32_t)(t - trk) % NTRK])
        s->dep = clamp(s->v[1], 0, 127) << 12;          /* not heard yet: no glide */
    if (s->type >= IT_PHASER)
        ins_swept(s, b, n, tw);
    else
        ins_drive(s, b, n, tw);
    t->ins_run = s->w != 0;                             /* (mix_part calls again while it fades) */
}

/* one block of the whole mix (shared with hostsim.c): events -> each part (with its modulation matrix)
 * -> dist -> INSERT -> SLICER -> level / pan / sends -> buses -> master; out: stereo Q15 */
static void events_block(uint32_t n);                    /* seq.c */
#if FELUCCA_CPU2
static int32_t wet[CTL];                                 /* (the dry mix and the sends: mx[0], above) */
#else
static int32_t send_c[CTL], send_d[CTL], send_r[CTL], wet[CTL], mix_l[CTL], mix_r[CTL];
#endif

/* SPREAD (#148): a POLY or UNISON part whose SPRD is above 0. Its voices start left and right of PAN in turn (voice.c
 * voice_start; UNISON's detuned voices alternate), at PAN -/+ SPRD / 2 (SPRD 127: hard left and right), with the pan
 * law PAN has (the far side down, the near one as it is). track_render gives every voice (b, as always) and the left
 * ones (spread_buf); here d = left - right, the side signal, so for a pair of pans L = b (gla + glb) / 2 + d (gla - glb)
 * / 2 (R alike): the mono sum is b's, the level of a centre pan less by SPRD / 256 at most. b goes through DIST, the
 * SLICER and the FX layer's mute key as always; d gets the SLICER's gate and the mute's ramp (slicer_track_sd,
 * perf_mute_sd) and passes DIST by (the spread of a distorted chord is its voices' clean difference). The sends
 * take b, mono, as before. SPRD 0, MONO or LEGATO: mix_part's own loop, bit for bit as before. The cost: a block's
 * clear and sum of spread_buf, the side and a wider mix loop, per part; per voice none (it picks its buffer) */
/* x * g (then >> 10 or >> 12) without a signed overflow (audit Y-M1: J-106 at a high LEVEL with loud voices reached
 * x * gl = 4096 * -640954). mlim(g) gives the x range in which x * g fits int32 exactly, so clamping x to it changes
 * nothing where the product fitted (bit for bit as before: tests/yei_arp_test.c A-10's hash) and turns what used to wrap
 * into a full-scale click into the largest product that fits. Per block: one division per gain; per sample: compares */
typedef struct { int32_t lo, hi; } mlim_t;
static inline mlim_t mlim(int32_t g)
{
    mlim_t m;
    uint32_t a = g < 0 ? 0u - (uint32_t)g : (uint32_t)g, big = a ? 0x80000000u / a : 0x80000000u;
    int32_t small = a ? (int32_t)(0x7FFFFFFFu / a) : 0x7FFFFFFF;
    if (big > 0x7FFFFFFFu)
        big = 0x7FFFFFFFu;                              /* (|g| 1: INT32_MIN itself left out, b >> 2 never is) */
    if (g < 0) {
        m.lo = -small;
        m.hi = (int32_t)big;
    } else {
        m.lo = -(int32_t)big;
        m.hi = small;
    }
    return m;
}
static inline int32_t mlx(int32_t x, mlim_t m) { return x < m.lo ? m.lo : x > m.hi ? m.hi : x; }

/* Yei Edition 0.2 (Jim: moving LEVEL clicked, as VOLUME did before 6c17768): a part's LEVEL, pan gains and sends
 * ramped sample by sample, as MASTER (master_ramp). Felucca / Jr-106 applied them as a step at each block: a fader, a
 * knob, a CC or the matrix moving them zippered. Per part the gains as they reach the mix (Q8): each block they move a
 * quarter of the way to the knob's (about 3 ms; within 4 units: there at the block's end), linearly per sample. A part
 * that falls silent (mix_part's early return) forgets them: the next note starts at the knob's values, no ramp from
 * where they were (nor from 0 at power-on or a preset load while silent). While nothing moves (every gain at its
 * target) mix_part's loops run as before, bit for bit; only a block that ramps takes the ramped loops */
enum { TR_LVL, TR_GL, TR_GR, TR_C, TR_D, TR_R, TR_GLD, TR_GRD, TR_N };
static int32_t tr_q8[NTRK][TR_N];                       /* the gains at the end of the last block, Q8 */
static uint8_t tramp_off;                               /* the host tests (tests/yei_ramp_test.c): 1 = a step per block, as before */
/* the gains g (integer targets in, the block's start out, Q8) and their steps per sample d (Q8) of part k's next n
 * samples; 0: none moves (g the targets, d unset) */
static __attribute__((noinline)) int tr_begin(uint32_t k, int32_t *g, int32_t *d, uint32_t n)
{
    int32_t *s = tr_q8[k % NTRK];
    uint32_t i, mv = 0, xf = trk[k % NTRK].xf_on;       /* a sound load (voice.c): the old sound fades to 0, exactly */
    if (xf)
        g[TR_LVL] = (g[TR_LVL] * xf_gain(&trk[k % NTRK])) >> 8;
    if (tramp_off)
        tr_on[k % NTRK] = 0;
    if (!tr_on[k % NTRK] || !n) {
        tr_on[k % NTRK] = 1;
        for (i = 0; i < TR_N; i++)
            s[i] = g[i] * 256;
        return 0;
    }
    for (i = 0; i < TR_N; i++)
        mv |= (uint32_t)(s[i] != g[i] * 256);
    if (!mv)
        return 0;
    for (i = 0; i < TR_N; i++) {
        int32_t t = g[i] * 256, g0 = s[i], e = t - g0;
        if ((e > -1024 && e < 1024) || (xf && i == TR_LVL)) {   /* (the last stretch: the target at the block's end; the
                                                         * division's rest, under one unit, a step at the next) */
            d[i] = e / (int32_t)n;
            s[i] = t;
        } else {
            d[i] = (e / 4) / (int32_t)n;
            s[i] = g0 + d[i] * (int32_t)n;
        }
        g[i] = g0;
    }
    return 1;
}
/* mlim for a gain anywhere between a and b (Q0): the narrower of the two (a ramp stays between them) */
static inline mlim_t mlim2(int32_t a, int32_t b)
{
    mlim_t x = mlim(a), y = mlim(b);
    if (y.lo > x.lo)
        x.lo = y.lo;
    if (y.hi < x.hi)
        x.hi = y.hi;
    return x;
}
static inline int32_t tr_max(int32_t a, int32_t b) { return a > b ? a : b; }

/* mix_spread's loop while a gain moves: g the gains at the block's start (Q8), gd their steps; the guards (mlim, xmax)
 * for the larger of each gain's start and target, so they hold all through the block */
static __attribute__((noinline)) void mix_spread_ramp(track_t *t, const int32_t *b, const int32_t *d, uint32_t n,
                                                      const int32_t *g, const int32_t *gd SM_DECL)
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK;
    const int32_t *e = tr_q8[k];                        /* (where the block ends) */
    int32_t lv = g[TR_LVL], ll = g[TR_GL], rr = g[TR_GR], cc = g[TR_C], dd = g[TR_D], vv = g[TR_R], lx = g[TR_GLD],
            rx = g[TR_GRD], pk = t->peak, xmax;
    int32_t on_c = g[TR_C] | e[TR_C], on_d = g[TR_D] | e[TR_D], on_r = g[TR_R] | e[TR_R];
    mlim_t ml = mlim2(lv >> 8, e[TR_LVL] >> 8), mlm = mlim2(ll >> 8, e[TR_GL] >> 8), mrm = mlim2(rr >> 8, e[TR_GR] >> 8);
    mlim_t mld = mlim2(lx >> 8, e[TR_GLD] >> 8), mrd = mlim2(rx >> 8, e[TR_GRD] >> 8);
    xmax = tr_max(tr_max(cc, e[TR_C]), tr_max(tr_max(dd, e[TR_D]), tr_max(vv, e[TR_R]))) >> 8;
    xmax = 0x7FFFFFFF / (xmax | 1);
    for (i = 0; i < n; i++) {
        int32_t L, x, y, a, xs;
        lv += gd[TR_LVL];
        ll += gd[TR_GL];
        rr += gd[TR_GR];
        lx += gd[TR_GLD];
        rx += gd[TR_GRD];
        L = lv >> 8;
        x = (mlx(b[i] >> 2, ml) * L) >> 10;
        y = (mlx(d[i] >> 2, ml) * L) >> 10;
        a = x < 0 ? -x : x;
        xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (on_c)
            SM(c)[i] += mulq15(xs, (cc += gd[TR_C]) >> 8);
        if (on_d)
            SM(d)[i] += mulq15(xs, (dd += gd[TR_D]) >> 8);
        if (on_r)
            SM(v)[i] += mulq15(xs, (vv += gd[TR_R]) >> 8);
        SM(l)[i] += ((mlx(x, mlm) * (ll >> 8)) >> 12) + ((mlx(y, mld) * (lx >> 8)) >> 12);
        SM(r)[i] += ((mlx(x, mrm) * (rr >> 8)) >> 12) + ((mlx(y, mrd) * (rx >> 8)) >> 12);
    }
    t->peak = pk;
}

/* b times g .. g1 (Q16) */
static __attribute__((noinline)) void part_fade(int32_t *b, uint32_t n, uint32_t g, uint32_t g1)
{
    uint32_t i;
    int32_t d = ((int32_t)g1 - (int32_t)g) / (int32_t)n;
    for (i = 0; i < n; i++)
        b[i] = mulq16(b[i], g += (uint32_t)d);
}

#ifdef JU8_SVC
#define PART_LVL(t) ju8_bal(t, LEVEL_Q12[(t)->p[P_LEVEL] & 127])   /* (J-8's BALANCE) */
#else
#define PART_LVL(t) LEVEL_Q12[(t)->p[P_LEVEL] & 127]
#endif
/* the part's send to the chorus: J-C80 has its own instead (P_CHOR says which: eng_dual.c C8_CHO) */
#if YEI
#define PART_CHO(t) ((t)->engine == ENGI_DUAL ? 0 : (t)->p[P_CHOR])
#else
#define PART_CHO(t) ((t)->p[P_CHOR])
#endif
#if YEI
#define SPR_WN 32u                                      /* blocks: ~23 ms */
static uint8_t spr_w[NTRK], rot_w[NTRK], spr_v[NTRK];
#endif
static __attribute__((noinline)) void mix_spread(track_t *t, int32_t *b, uint32_t n, uint32_t g0, uint32_t g1 SM_DECL)
{
    int32_t *d = SPREAD_BUF(t);
    uint32_t i;
    int32_t lvl = PART_LVL(t), pan = t->p[P_PAN], s = (t->p[P_SPRD] + 1) >> 1;
#if YEI
    s = ((spr_v[(uint32_t)(t - trk) % NTRK] + 1) * spr_w[(uint32_t)(t - trk) % NTRK]) / (int32_t)(2u * SPR_WN);
#endif
    int32_t pa = clamp(pan - s, -64, 63), pb = clamp(pan + s, -64, 63);
    int32_t gla = 4096 - (pa > 0 ? pa * 64 : 0), gra = 4096 + (pa < 0 ? pa * 64 : 0);
    int32_t glb = 4096 - (pb > 0 ? pb * 64 : 0), grb = 4096 + (pb < 0 ? pb * 64 : 0);
    int32_t glm = (gla + glb) >> 1, grm = (gra + grb) >> 1, gld = (gla - glb) >> 1, grd = (gra - grb) >> 1;
    int32_t c = PART_CHO(t) * 258, dl = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
    int32_t xmax = c > dl ? c : dl;
    xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);
    for (i = 0; i < n; i++)
        d[i] = (d[i] << 1) - b[i];                      /* left - right */
    track_dist(t, b, n);
    if (t->p[P_ITYPE] | t->ins_run)
        track_insert(t, b, n);                          /* (the mono sum, as DIST) */
    slicer_track_sd(t, b, d, n);
    if (!YEI && (pf.mute >> (t - trk)) & 1u)
        perf_mute_sd((uint32_t)(t - trk), b, d, n);
    if (g1 < 65536u)
        part_fade(b, n, g0, g1);
    int32_t g[TR_N] = {lvl, glm, grm, c, dl, r, gld, grd}, gd[TR_N];
    if (tr_begin((uint32_t)(t - trk), g, gd, n)) {      /* a gain moving: the ramped loop (tr_begin) */
        mix_spread_ramp(t, b, d, n, g, gd SM_ARG(sm));
        return;
    }
    mlim_t ml = mlim(lvl), mlm = mlim(glm), mld = mlim(gld), mrm = mlim(grm), mrd = mlim(grd);
    for (i = 0; i < n; i++) {
        int32_t x = (mlx(b[i] >> 2, ml) * lvl) >> 10, a = x < 0 ? -x : x, y = (mlx(d[i] >> 2, ml) * lvl) >> 10;
        int32_t xs = clamp(x, -xmax, xmax);
        if (a > pk)
            pk = a;
        if (c)
            SM(c)[i] += mulq15(xs, c);
        if (dl)
            SM(d)[i] += mulq15(xs, dl);
        if (r)
            SM(v)[i] += mulq15(xs, r);
        SM(l)[i] += ((mlx(x, mlm) * glm) >> 12) + ((mlx(y, mld) * gld) >> 12);
        SM(r)[i] += ((mlx(x, mrm) * grm) >> 12) + ((mlx(y, mrd) * grd) >> 12);
    }
    t->peak = pk;
}

/* a part's cost for the second core's split (mix_split, after Jangada's): its voices x its engine's cost per
 * voice (ENG_VCOST: the host's instructions per sample, tests/regress.c CPU at 8 notes held less the idle mix, over the
 * engine's voices), and the DIST, INSERT and sends while it sounds or its tail runs. ENGINES[] order; DIGITAL as FM6
 * when built, nothing when retired. An estimate: it only steers the split, the sound does not depend on it */
#if FELUCCA_CPU2
static uint16_t part_cost[NTRK];                        /* the last block's, per part */
static const uint16_t ENG_VCOST[NENGINES] = {163, FELUCCA_FM4 ? 181 : 0, 162, 67, 70, 174, 144, 143, 189, 309, 113, 134,
                                             181,
#if FELUCCA_SLICE
                                             129,
#endif
#if FELUCCA_JUNO
                                             550,   /* JUNO: an estimate (3.4x ANALOG on the host) */
                                             380, 500,  /* Yei Edition: LADDER, POLYMOD (0.6.4: 1.3 x 0.6.3's): ~0.7, 0.9 x JUNO per voice (tests/yei_engines_test.c) */
                                             420,   /* Yei Edition: DUAL (J-C80): ~0.75 x JUNO per voice (the same test) */
                                             143,   /* Yei Edition 0.4: TONE (J-B3), as WHEEL */
#endif
};
#endif

#if FELUCCA_JUNO
static int32_t jch_out[NTRK][2][CTL] __attribute__((section(".pool")));   /* J-106's chorus: its block, left and right */
static inline uint32_t juno_cho_mode(int32_t c) { return c <= 0 ? 0u : c <= 3 ? (uint32_t)c : 2u; }   /* (a send from another engine: II) */
#endif

/* Yei 0.6 (audit: the J-106's chorus stopped with its last voice: a click, and its last 5 ms at the start of the next
 * note, seconds later): what a part's own effects still hold goes on sounding after the voices, block by block
 * (t->tail), the last block faded to 0; then their states are cleared (part_rest). The tail: DIST 16 blocks, the
 * INSERT 64, longer while its feedback rings (part_rings), J-106's chorus JCH_TAIL more (its longest delay is 240
 * samples).
 * A preset or synth change fades the voices in XF_BLOCKS (voice.c): the effects' output fades with them, so that the new
 * sound starts from silence and nothing of the old one takes its LEVEL, its chorus or its INSERT */
#define JCH_TAIL 10u
#define RING_MAX (2u * FS / CTL)                        /* (2 s at most) */
static uint16_t ring_n[NTRK];                           /* blocks the INSERT rang past its 64 */
static uint32_t part_jch(const track_t *t)              /* J-106's chorus runs (or fades out) */
{
#if FELUCCA_JUNO
    return t->engine == ENGI_JUNO ? juno_cho_mode(t->p[P_CHOR]) | juno_part[(uint32_t)(t - trk) % NTRK].ch.pm : 0u;
#else
    (void)t;
    return 0;
#endif
}
static uint32_t part_tail(const track_t *t, uint32_t jc)
{
    uint32_t n = t->p[P_ITYPE] | t->ins_run ? 64u : t->p[P_DIST] | dist_x[(uint32_t)(t - trk) % NTRK].w ? 16u : 0u;
#if YEI
    if (ORG_B3(t))
        n += 6u;                                        /* J-B3's lines (je_b3.c): 2.9 ms, and its filters */
    if (t->engine == ENGI_WHEEL)
        n += 8u;                                        /* J-FISA's filters */
    if (t->engine == ENGI_DUAL && c8_ens_on(t))
        n += 14u;                                       /* J-C80's ensemble: 8.5 ms */
#endif
    return jc ? n + JCH_TAIL : n;
}
/* the INSERT's output b still moves (its swing in the block: about -57 dB of a voice), and not for too long */
static __attribute__((noinline)) int part_rings(const track_t *t, const int32_t *b, uint32_t n)
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK;
    int32_t lo = b[0], hi = b[0];
    for (i = 1; i < n; i++) {
        lo = b[i] < lo ? b[i] : lo;
        hi = b[i] > hi ? b[i] : hi;
    }
    return hi - lo > 32 && ring_n[k] < RING_MAX && ++ring_n[k];
}
static __attribute__((noinline)) void part_rest(track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    t->dist_hp = t->dist_lp1 = t->dist_lp2 = 0;
#if FELUCCA_JUNO
    memset(juno_part[k].ch.buf, 0, sizeof juno_part[k].ch.buf);
    memset(juno_part[k].ch.lp, 0, sizeof juno_part[k].ch.lp);
#endif
    if (t->ins_run)                                     /* the INSERT's sound (its share, TYPE and sweep go on with the
                                                         * next note) */
        memset(&ins[k].hp, 0, sizeof ins[k] - (uint32_t)((uint8_t *)&ins[k].hp - (uint8_t *)&ins[k]));
    tr_on[k] = 0;                                       /* silent: the next note at the knobs' gains (tr_begin) */
}

/* mix_part's loop while a gain moves (the plain part: l = r = b; Jr-106's chorus: its l and r, the sends their mean):
 * g the gains at the block's start (Q8), gd their steps (tr_begin); the guards for the larger of start and target */
static __attribute__((noinline)) void mix_stereo_ramp(track_t *t, const int32_t *bl, const int32_t *br, uint32_t n,
                                                      const int32_t *g, const int32_t *gd SM_DECL)
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK;
    const int32_t *e = tr_q8[k];
    int32_t lv = g[TR_LVL], ll = g[TR_GL], rr = g[TR_GR], cc = g[TR_C], dd = g[TR_D], vv = g[TR_R], pk = t->peak, xmax;
    int32_t on_c = g[TR_C] | e[TR_C], on_d = g[TR_D] | e[TR_D], on_r = g[TR_R] | e[TR_R];
    mlim_t ml = mlim2(lv >> 8, e[TR_LVL] >> 8), mll = mlim2(ll >> 8, e[TR_GL] >> 8), mlr = mlim2(rr >> 8, e[TR_GR] >> 8);
    xmax = tr_max(tr_max(cc, e[TR_C]), tr_max(tr_max(dd, e[TR_D]), tr_max(vv, e[TR_R]))) >> 8;
    xmax = 0x7FFFFFFF / (xmax | 1);
    for (i = 0; i < n; i++) {
        int32_t L, xl, xr, a, ar, xs;
        lv += gd[TR_LVL];
        ll += gd[TR_GL];
        rr += gd[TR_GR];
        L = lv >> 8;
        xl = (mlx(bl[i] >> 2, ml) * L) >> 10;
        xr = bl == br ? xl : (mlx(br[i] >> 2, ml) * L) >> 10;
        xs = clamp(bl == br ? xl : (xl + xr) >> 1, -xmax, xmax);
        a = xl < 0 ? -xl : xl;
        ar = xr < 0 ? -xr : xr;
        if (ar > a)
            a = ar;
        if (a > pk)
            pk = a;
        if (on_c)
            SM(c)[i] += mulq15(xs, (cc += gd[TR_C]) >> 8);
        if (on_d)
            SM(d)[i] += mulq15(xs, (dd += gd[TR_D]) >> 8);
        if (on_r)
            SM(v)[i] += mulq15(xs, (vv += gd[TR_R]) >> 8);
        SM(l)[i] += (mlx(xl, mll) * (ll >> 8)) >> 12;
        SM(r)[i] += (mlx(xr, mlr) * (rr >> 8)) >> 12;
    }
    t->peak = pk;
}

/* one synth part into the dry mix and the sends of sm (mx[0]; mx[1] on the second core); a part with no voice sounding costs
 * the LFO tick and a cleared buffer only (after the DIST tail has run out) */
static void mix_part(track_t *t, uint32_t n SM_DECL)
{
    int32_t *b = SM(b);
    uint32_t i, k = (uint32_t)(t - trk) % NTRK, g0 = 65536u, g1 = 65536u;   /* g0 .. g1: this block's fade (Q16) */
    uint32_t xf = t->xf_on ? t->xf : 0u, tl = t->tail, end = 0, jc;
#if YEI
    int32_t rp0, rp1;                                   /* (0.5: the rotary's pan, wheel_rot_pan) */
#endif
#if FELUCCA_CPU2
    uint32_t nr;
#endif
    mod_begin(t);                                       /* the matrix's per-block values into t->p (mod.c) */
    if (t->ins_run && !tr_on[k] && ins[k].type != t->p[P_ITYPE])
        ins_rest(t);                                    /* another TYPE while silent: no fade-out left for the next
                                                         * note */
    T_SPREAD(t) = t->p[P_SPRD] > 0 && (trk_vmode(t) == V_POLY || trk_vmode(t) == V_UNISON);   /* (SPREAD, mix_spread) */
#if YEI
    /* SPREAD comes and goes with a ramp (spr_w) whatever switched it (the knob from 0, VOICE / BASS to MONO), and
     * the rotary's pan, which it excludes, is turned down before it and up again after it (rot_w) */
    {
        int want = T_SPREAD(t);
        if (!tr_on[k]) {                                     /* nothing sounds: there at once, no ramp under the next note */
            spr_w[k] = want ? SPR_WN : 0u;
            rot_w[k] = want ? SPR_WN : 0u;
        }
        if (want ? rot_w[k] < SPR_WN : spr_w[k] == 0u && rot_w[k] > 0u)
            rot_w[k] = (uint8_t)(want ? rot_w[k] + 1u : rot_w[k] - 1u);
        if (!((t->engine == ENGI_WHEEL || t->engine == ENGI_TONE) && t->p[P_E7] > 0))
            rot_w[k] = want ? SPR_WN : 0u;               /* (no rotary: nothing to turn down) */
        if (want && rot_w[k] == SPR_WN && spr_w[k] < SPR_WN)
            spr_w[k]++;
        else if (!want && spr_w[k])
            spr_w[k]--;
        T_SPREAD(t) = spr_w[k] > 0u || (tr_on[k] && (tr_q8[k][TR_GLD] | tr_q8[k][TR_GRD]));   /* (.. and until the sides'
                                                         * own gains, a quarter of the way a block, are at 0: QA Y65-01) */
        if (t->p[P_SPRD] > 0)
            spr_v[k] = (uint8_t)t->p[P_SPRD];            /* (the knob at 0: from where it was) */
    }
#endif
    jc = part_jch(t);
    if (jc)
        T_SPREAD(t) = 0;                                /* Jr-106: the chorus is the stereo already (and its fade out) */
#if YEI
    if (ORG_B3(t) || t->engine == ENGI_DUAL)
        T_SPREAD(t) = 0;                                /* (J-B3's cabinet too, and J-C80's ensemble) */
#endif
#if FELUCCA_CPU2
    nr = track_render(t, b, n);
    part_cost[(uint32_t)(t - trk) % NTRK] = (uint16_t)(nr * ENG_VCOST[t->engine % NENGINES] + (nr || t->tail ? 60u : 0u));
    if (nr)
#else
    if (track_render(t, b, n))
#endif
        tl = 0;                                         /* (sounding) */
    else if (!tl && !slicer_busy(t)) {
        slicer_track(t, 0, n);                          /* (the SLICER's step clock runs on) */
        if (MOD(t).on)
            mod_end(t);
        if (tr_on[k])
            part_rest(t);
        return;
    }
    if (!tl || slicer_busy(t)) {
        t->tail = (uint8_t)part_tail(t, jc);            /* blocks of the effects' states to run out after the last
                                                         * voice */
        ring_n[k] = 0;
        end = xf == 1u;
        if (xf && t->tail) {                            /* a change of sound: they fade with the voices */
            g0 = 65536u * xf / XF_BLOCKS;
            g1 = 65536u * (xf - 1u) / XF_BLOCKS;
        }
#if YEI
    } else if (t->tail == 1u && !xf && ORG_B3(t) && b3_airs(t)) {
        ;                                               /* (J-B3: the horn's breath dies away by itself) */
#endif
    } else if (!--t->tail) {                            /* the last one */
        g1 = 0;
        end = 1;
    }
#if YEI
    if (ORG_B3(t))
        b3_amp(t, b, n);                                /* the scanner, the percussion and the amplifier, on the whole organ */
    if (t->engine == ENGI_WHEEL)
        fisa_amp(t, b, n);                              /* J-FISA's whole organ: its voices only say where they are */
    if (t->engine == ENGI_OBX && OBX_MAN(t->p)) {       /* J-OBX's output: two poles, on the voices' sum and its left part */
        int32_t *l = obx_side(t);
        obx_out(obx_part(t)->oz[0], b, n);
        if (l)
            obx_out(obx_part(t)->oz[1], l, n);
    }
#endif
    if (T_SPREAD(t))
        mix_spread(t, b, n, g0, g1 SM_ARG(sm));
    else {
        track_dist(t, b, n);
        if (t->p[P_ITYPE] | t->ins_run)
            track_insert(t, b, n);                      /* the INSERT (1.5): off, nothing */
        slicer_track(t, b, n);                          /* slicer.c: before the level, pan and sends */
        if (!YEI && (pf.mute >> (t - trk)) & 1u)
            perf_mute((uint32_t)(t - trk), b, n);       /* perform.c: a black key in the FX layer */
        if (g1 < 65536u && !jc && (T_SPREAD(t) || !(YEI && ORG_B3(t))))
            part_fade(b, n, g0, g1);
    }
    if (tl && t->ins_run && t->tail && t->tail <= 10u + JCH_TAIL && part_rings(t, b, n))
        t->tail++;                                      /* (the FLANGER's feedback: until it is down) */
#if FELUCCA_JUNO
    if (t->engine == ENGI_JUNO && !jc)
        jch_feed(&juno_part[k].ch, b, n);               /* chorus OFF: its line still written (Yei 0.2) */
    if (jc) {                                           /* Jr-106: the 106's chorus, stereo (and the block it fades out:
                                                         * Yei 0.2) */
        int32_t *jl = jch_out[k][0], *jr = jch_out[k][1];
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127], pan = t->p[P_PAN];
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
        int32_t xmax = 0x7FFFFFFF / ((d > r ? d : r) | 1);
        int32_t g[TR_N] = {lvl, gl, gr, 0, d, r, 0, 0}, gd[TR_N];
        mlim_t ml = mlim(lvl), mll = mlim(gl), mlr = mlim(gr);
        juno_chorus(&juno_part[k].ch, juno_cho_mode(t->p[P_CHOR]), (uint32_t)t->p[P_ED_FX] & 2u, b, jl, jr, n);
        if (g1 < 65536u) {
            part_fade(jl, n, g0, g1);
            part_fade(jr, n, g0, g1);
        }
        if (tr_begin((uint32_t)(t - trk), g, gd, n))   /* a gain moving: the ramped loop (tr_begin) */
            mix_stereo_ramp(t, jl, jr, n, g, gd SM_ARG(sm));
        else
        for (i = 0; i < n; i++) {
            int32_t xl = (mlx(jl[i] >> 2, ml) * lvl) >> 10, xr = (mlx(jr[i] >> 2, ml) * lvl) >> 10;
            int32_t xs = clamp((xl + xr) >> 1, -xmax, xmax), a = xl < 0 ? -xl : xl, ar = xr < 0 ? -xr : xr;
            if (ar > a)
                a = ar;
            if (a > pk)
                pk = a;
            if (d)
                SM(d)[i] += mulq15(xs, d);
            if (r)
                SM(v)[i] += mulq15(xs, r);
            SM(l)[i] += (mlx(xl, mll) * gl) >> 12;     /* (Y-M1: no int32 overflow at a high LEVEL) */
            SM(r)[i] += (mlx(xr, mlr) * gr) >> 12;
        }
        if (pk > t->peak)
            t->peak = pk;
    } else
#endif
#if YEI
    if (!T_SPREAD(t) && (ORG_B3(t) || (t->engine == ENGI_DUAL && c8_ens_on(t)) || (t->engine == ENGI_WHEEL && wheel_rot_pan(t, &rp0, &rp1)))) {
        /* Yei 0.5 (JJ): J-FISA / J-B3's rotary, stereo: the mono render turned between left and right sample by sample
         * (wheel_rot_pan), then mixed as the J-106's stereo chorus (the sends from the mid) */
        int32_t lvl = LEVEL_Q12[t->p[P_LEVEL] & 127], pan = t->p[P_PAN], k, pm, dp;
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t g[TR_N] = {lvl, gl, gr, PART_CHO(t) * 258, t->p[P_DLY] * 258, t->p[P_REV] * 258, 0, 0}, gd[TR_N];
        static int32_t bl[CTL], br[CTL];                /* (one part at a time: no second core in the Yei) */
        if (t->engine == ENGI_DUAL) {                   /* J-C80's CHORUS and TREMOLO (b has its fade already) */
            c8_ens(t, b, bl, br, n);
        } else if (ORG_B3(t)) {
            b3_cab(t, b, bl, br, n);
            if (g1 < 65536u) {                          /* (its lines still hold what was before the fade) */
                part_fade(bl, n, g0, g1);
                part_fade(br, n, g0, g1);
            }
        } else {   /* (from the last block's share of it to this one's) */
            static uint8_t was[NTRK];
            uint32_t q = (uint32_t)(t - trk) % NTRK;
            rp0 = rp0 * (int32_t)(SPR_WN - was[q]) / (int32_t)SPR_WN;
            rp1 = rp1 * (int32_t)(SPR_WN - rot_w[q]) / (int32_t)SPR_WN;
            was[q] = rot_w[q];
            pm = rp0 << 8;
            dp = n ? ((rp1 - rp0) << 8) / (int32_t)n : 0;
            for (i = 0; i < n; i++) {
                pm += dp;
                k = pm >> 8;
                int32_t s = ((b[i] >> 4) * k) >> 11;    /* (>> 4 first: 8 loud notes wrapped mulq15, a step in the wave) */
                bl[i] = b[i] + s;
                br[i] = b[i] - s;
            }
        }
        if (!tr_begin((uint32_t)(t - trk), g, gd, n))
            for (i = 0; i < TR_N; i++) {
                g[i] *= 256;
                gd[i] = 0;
            }
        mix_stereo_ramp(t, bl, br, n, g, gd SM_ARG(sm));
    } else
#endif
    if (!T_SPREAD(t)) {
                                                       /* (the mix's values read after the calls: none is held over
                                                         * them, no spill in the loop: the ISR's cost as before 1.5) */
        int32_t lvl = PART_LVL(t), pan = t->p[P_PAN];
        int32_t gl = 4096 - (pan > 0 ? pan * 64 : 0), gr = 4096 + (pan < 0 ? pan * 64 : 0);
        int32_t c = PART_CHO(t) * 258, d = t->p[P_DLY] * 258, r = t->p[P_REV] * 258, pk = t->peak;
        int32_t xmax = c > d ? c : d;
        xmax = 0x7FFFFFFF / ((xmax > r ? xmax : r) | 1);   /* sends: loud chords at a high LEVEL */
        int32_t g[TR_N] = {lvl, gl, gr, c, d, r, 0, 0}, gd[TR_N];
        mlim_t ml = mlim(lvl), mll = mlim(gl), mlr = mlim(gr);
        if (tr_begin((uint32_t)(t - trk), g, gd, n))   /* a gain moving: the ramped loop (tr_begin) */
            mix_stereo_ramp(t, b, b, n, g, gd SM_ARG(sm));
        else
        for (i = 0; i < n; i++) {
            int32_t x = (mlx(b[i] >> 2, ml) * lvl) >> 10, a = x < 0 ? -x : x;   /* pre-shift: 8 loud voices */
            int32_t xs = clamp(x, -xmax, xmax);         /* sends: mulq15 would overflow */
            if (a > pk)
                pk = a;
            if (c)
                SM(c)[i] += mulq15(xs, c);
            if (d)
                SM(d)[i] += mulq15(xs, d);
            if (r)
                SM(v)[i] += mulq15(xs, r);
            SM(l)[i] += (mlx(x, mll) * gl) >> 12;      /* (Y-M1: no int32 overflow at a high LEVEL) */
            SM(r)[i] += (mlx(x, mlr) * gr) >> 12;
        }
        if (pk > t->peak)
            t->peak = pk;
    }
    if (!YEI && pf.thr)
        perf_throw(t, b, SM(d), SM(v), n);              /* perform.c: REV / ECHO THROW (1.5.1), the sends towards full */
    if (MOD(t).on)
        mod_end(t);                                     /* the stored values back */
    if (end) {                                          /* the tail is over, or the old sound */
        part_rest(t);
        t->tail = 0;
    }
}

/* a part's block. While a sound load waits (voice.c snd_pend) it plays the old sound's parameters; one that is silent
 * plays nothing (the old engine must not see the new one's values): the SLICER's clock only */
static void part_block(track_t *t, uint32_t n SM_DECL)
{
    int old = snd_pend(t);
    if (old && !snd_snap[(uint32_t)(t - trk) % NTRK]) {
        slicer_track(t, 0, n);
        t->xf = 0;
        return;
    }
    if (old)
        snd_swap(t);
    mix_part(t, n SM_ARG(sm));
    if (old)
        snd_swap(t);
    else
        snd_keep(t);
    t->xf -= t->xf != 0;
}
/* the old sound is gone (voice.c engine_block): what its effects still hold must not sound on the new one */
static void part_fx_rest(track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    t->dist_hp = t->dist_lp1 = t->dist_lp2 = 0;
    t->tail = 0;
    if (t->ins_run)
        ins_rest(t);
    tr_on[k] = 0;
#if YEI
    if (t->engine == ENGI_TONE)
        memset(B3_MEM(t), 0, sizeof(b3_part_t));        /* (its lines: QA YB3-1) */
    if (t->engine == ENGI_WHEEL)
        memset(FS_MEM(t), 0, sizeof(fisa_part_t));
    if (t->engine == ENGI_DUAL)
        memset(c8_part(t)->ln, 0, sizeof c8_part(t)->ln);
#endif
#if FELUCCA_JUNO
    if (t->engine == ENGI_JUNO) {
        uint32_t i;
        for (i = 0; i < JCH_LEN; i++)
            juno_part[k].ch.buf[i] = 0;
        for (i = 0; i < 6u; i++)
            juno_part[k].ch.lp[i] = 0;
        juno_part[k].ch.pm = 0;
    }
#endif
}

/* the HOME oscilloscope (ui_graph.c graph_scope): every other sample of the left channel. MENU > DISPLAY > SCOPE (1.2,
 * Discussion #165): OUT (0, the default) what goes out, after MASTER (audio.c audio_block, before the click); MIX the
 * mix before MASTER (and before the FX layer, SPEAKER EQ and the limiter), at the level MASTER at its top gives, so its
 * size does not follow the volume. The click is in neither */
#define SCOPE_N 512u
static int16_t scope_buf[SCOPE_N];
static uint32_t scope_w;
static volatile uint8_t scope_mix;
static __attribute__((noinline)) void scope_take_mix(uint32_t n)
{
    uint32_t i;
    for (i = 1; i < n; i += 2u)                         /* (((x >> 2) * MASTER_FULL) >> 10 is x) */
        scope_buf[scope_w++ & (SCOPE_N - 1u)] = (int16_t)clamp(mix_l[i] + wet[i], -32767, 32767);
}

/* the master with the FX layer's effects between its level and master_out (perform.c) */
static int32_t mg_q8 = -1;               /* Yei Edition 0.1.1 (Jim: VOLUME clicked): MASTER as it reaches the mix, Q8 */
/* MASTER's gain for this block, ramped sample by sample (Felucca / Jr-106 applied the knob's level as a step at each
 * block: turning VOLUME clicked). Returns the gain at the block's start (Q8) and in *d the step per sample; the level
 * moves a quarter of the way to the knob's each block (about 3 ms), so a step of the knob is never a step of the gain */
static int32_t master_ramp(uint32_t n, int32_t *d)
{
    int32_t tgt = (fx_usb_fixed ? MASTER_FULL : (int32_t)song.master_q12) << 8, g0, e, nx;
    if (mg_q8 < 0 || tramp_off)
        mg_q8 = tgt;
    g0 = mg_q8;
    e = tgt - g0;
    nx = e > -1024 && e < 1024 ? tgt : g0 + e / 4;
    *d = n ? (nx - g0) / (int32_t)n : 0;
    mg_q8 = nx == tgt ? tgt : g0 + *d * (int32_t)n;   /* (0.2: the last stretch ends at the knob's level; the
                                                         * division's rest had left it a unit under for good) */
    return g0;
}
static __attribute__((noinline)) void perf_master(int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t md, mg = master_ramp(n, &md);
    for (i = 0; i < n; i++) {
        mg += md;
        mix_l[i] = (((mix_l[i] + wet[i]) >> 2) * (mg >> 8)) >> 10;
        mix_r[i] = (((mix_r[i] + wet[i]) >> 2) * (mg >> 8)) >> 10;
    }
    perf_block(mix_l, mix_r, n);
    for (i = 0; i < n; i++) {
        int32_t l = mix_l[i], r = mix_r[i];
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
}

/* ---- the second core (hal/fm1_cpu1.h; after Jangada's, github.com/zednaked/jangada, GPL-3.0) renders some of
 * the parts of each block into its own sums (mx[1]) while this core renders the others; then this core adds them in
 * and goes on (the LFOs' blocks, the FX layer, the buses, the master) as with one core. The sums are integers, so the
 * order they add up in changes nothing: the output is bit for bit one core's. A part's render touches its own state
 * only (its track_t with its SPREAD, ENV SYNC and LFO phase, its voices, its matrix: mod.c MOD, its SPREAD buffer,
 * its engine's memory) and what nobody writes meanwhile (song, the tables); what parts share is done before the
 * split (events_block: the notes, voice stealing; the FX layer's perf_begin) or after it (the LFOs' S&H draw from the
 * shared generator, part by part: voice.c track_lfo_end). tests/dualcore_test.c checks it, under ThreadSanitizer too.
 * Without a second core (the host, the browser, MENU > 2ND CORE OFF, one that did not answer or stopped) C1_RUN takes
 * nothing and this core renders them all */
#if FELUCCA_CPU2
#ifndef C1_RUN
#define C1_ON() 0                                       /* a second core is answering */
#define C1_RUN(fn, arg) 0                               /* hand it fn(arg): 1 = taken */
#define C1_WAIT() 0                                     /* wait for it: 0 = done */
#endif
#ifndef C1_SPLIT
#if YEI
#define C1_SPLIT() 0u                                    /* the Yei: the second core takes voices of the part played (voice.c c1v_job), not parts */
#else
#define C1_SPLIT() mix_split()
#endif
#endif
static uint32_t c1_blocks;                              /* blocks the second core took parts of (console) */

static void c1_parts(uint32_t arg)                      /* arg: the parts (bit k = part k) | n << 8 */
{
    uint32_t i, n = arg >> 8;
    mixsum_t *sm = &mx[1];
    for (i = 0; i < n; i++)
        sm->l[i] = sm->r[i] = sm->c[i] = sm->d[i] = sm->v[i] = 0;
    for (i = 0; i < NPART; i++)
        if (arg >> i & 1u)
            part_block(&trk[i], n, sm);
}

/* which parts go to the second core: the split of the last block's costs that leaves the busier core the least; none
 * when that saves less than handing them over costs (C1_HAND) */
#define C1_HAND 40u
static uint32_t mix_split(void)
{
    uint32_t m, i, best = 0, all = 0, lo;
    for (i = 0; i < NPART; i++)
        all += part_cost[i];
    lo = all;
    for (m = 1; m < (1u << NPART) - 1u; m++) {
        uint32_t a = 0, w;
        for (i = 0; i < NPART; i++)
            if (m >> i & 1u)
                a += part_cost[i];
        w = (a > all - a ? a : all - a) + C1_HAND;
        if (w < lo) {
            lo = w;
            best = m;
        }
    }
    return best;
}
#endif

static void mix_block(int32_t *out, uint32_t n)
{
    uint32_t i;
    int perf;
    for (i = 0; i < n; i++)
        send_c[i] = send_d[i] = send_r[i] = mix_l[i] = mix_r[i] = 0;
    events_block(n);
#ifdef YEI_C1V
    c1b_end = 0;                                        /* (voice.c c1b_share: this block's times) */
#endif
    perf = !YEI && perf_begin(n);                       /* the FX hold layer at work (perform.c) */
#if FELUCCA_CPU2
    uint32_t m = C1_ON() ? C1_SPLIT() & ((1u << NPART) - 1u) : 0u;
    if (m && !C1_RUN(c1_parts, m | n << 8))
        m = 0;
    c1_blocks += m != 0;
    for (i = 0; i < NPART; i++)
        if (!(m >> i & 1u))
            part_block(&trk[i], n, &mx[0]);
    if (m) {
        const mixsum_t *sm = &mx[1];
        if (C1_WAIT())                                  /* it stopped answering (held from now on): its parts here */
            c1_parts(m | n << 8);
        for (i = 0; i < n; i++) {
            mix_l[i] += sm->l[i];
            mix_r[i] += sm->r[i];
            send_c[i] += sm->c[i];
            send_d[i] += sm->d[i];
            send_r[i] += sm->v[i];
        }
    }
#if !YEI                                                /* (the Yei: in track_render, voice.c) */
    for (i = 0; i < NPART; i++)                         /* the LFOs' blocks, part by part (voice.c) */
        track_lfo_end(&trk[i]);
#endif
#else
    for (i = 0; i < NPART; i++)                         /* (one core: as 1.6) */
        part_block(&trk[i], n);
#endif
#ifdef YEI_C1FX
    if (c1fx_due && C1_ON() && C1_RUN(c1v_job, 1u << 16))   /* (no voice sounds: the effects alone) */
        c1fx_busy = 1, c1fx_due = 0;
#endif
    if (perf)
        perf_pre(mix_l, mix_r, send_d, send_r, n);
    fx_buses(send_c, send_d, send_r, wet, n);
#ifndef YEI_C1FX                                        /* (there: c1fx_out) */
    if (hl.side)
        rev_side_mix(mix_l, mix_r, n);                  /* the reverb: stereo */
#endif
#if FELUCCA_JUNO
#if !defined(YEI_C1FX)
    if (jdly_on) {                                      /* Jr-106's delay, a stereo type: its side */
        for (i = 0; i < n; i++) {
            mix_l[i] += jdly_side[i];
            mix_r[i] -= jdly_side[i];
        }
    }
#endif
#ifndef YEI_CHO_MONO
    for (i = 0; i < n; i++) {                           /* (Yei 0.3.1) the chorus bus, stereo: its side */
        mix_l[i] += cho_side[i];
        mix_r[i] -= cho_side[i];
    }
#endif
#endif
    if (scope_mix)
        scope_take_mix(n);
    if (perf) {
        perf_master(out, n);
        return;
    }
    int32_t md, mg = master_ramp(n, &md);
    for (i = 0; i < n; i++) {
        int32_t l, r;
        mg += md;                                       /* (MASTER ramped: master_ramp) */
        l = (((mix_l[i] + wet[i]) >> 2) * (mg >> 8)) >> 10;
        r = (((mix_r[i] + wet[i]) >> 2) * (mg >> 8)) >> 10;
        master_out(&l, &r);
        out[2u * i] = l;
        out[2u * i + 1u] = r;
    }
#ifdef YEI_C1V
    if (c1b_end)
        c1b_to(&c1b_post, (int32_t)(C1V_TICKS() - c1b_end - c1b_wait));
#endif
}
