/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF, the J Edition) */
/* J-DX7, the shared six-operator FM engine: the J Edition's (its macros, envelopes, operator switches, vibrato and
 * restarts) with what LIVEnPERF's FM6 had (the buses in the part's memory for two cores, the velocity's minimum, UNISON's
 * spread). From Felucca's FM6 (Leo Kuroshita); the synthesis is msfa, Dexed's core (je_dx7_core.c, Apache-2.0).
 *
 * The patch is the sound: every part has one (fm6_patch, the generic 155-byte single-voice layout: six operators with
 * their 4-rate / 4-level envelopes, keyboard level and rate scaling, velocity, ratio or fixed frequency, detune; 32
 * algorithms, feedback, LFO, pitch envelope, transpose). Where patches come from (a slot, a bank in flash, an editor) is
 * the host's: it calls fm6_set_patch. The values are macros on top of it:
 *   DX7_ALG   1..32 the algorithm (0: the patch's)
 *   DX7_FB    0..7 the feedback
 *   DX7_MLVL  the output level of every operator that is not a carrier (-36 .. +36 dB): the brightness
 *   DX7_MRAT  added to the coarse ratio of the modulators (ratio mode only)
 *   DX7_MEG   the modulators' envelope times: + slower (rates down to 40 steps), - faster
 *   DX7_VMOD  added to the velocity sensitivity of every operator (carriers: the level, modulators: the brightness)
 *   DX7_DTUN  spreads the carriers apart in pitch (up to about +-36 cents between the outer ones)
 *   DX7_OFF   bit n - 1: operator n switched off
 *   P_ATK P_DEC P_SUS P_REL  the carriers' envelopes, from the patch's own: ATK 0 the patch's, up to slower; DEC and REL
 *             64 the patch's, below faster, above slower; SUS 64 the patch's, below towards silence, above towards a held note
 *   P_LD_SHP  the track's LFO as vibrato, smooth and in cents: +-(v * v / 4 + v)
 * The operators' envelopes are the voice's amplitude and end it (fm6_done). FLT moves MLVL (m->cutoff), PIT the pitch.
 * OSC KEY SYNC (the patch's): on, every key starts the six phases again; off, a voice still sounding keeps them.
 *
 * The host defines: the ten values above (P_* ids), and
 *   DX7_NT          parts with a patch          DX7_POLY        voices a part
 *   DX7_MEM(t)      the part's fm6_part_t (0: none)
 *   DX7_VEL(t, v)   the key's velocity 0..127, UNISON's share of it taken back
 *   DX7_UNI_K       a voice's level in UNISON (DX7_POLY of them ~ one)
 * and, if it wants them:
 *   DX7_KVS_MIN     a carrier's least velocity sensitivity, before VMOD: every voice gets louder played harder (0)
 *   DX7_DECLICK     1: a restart's step is let go of in ~4 ms here (0: the host's voices do it)
 *   DX7_HOLD(t)     1: a sound is being loaded, the old patch goes on (0)
 *   DX7_MW(t)       the mod wheel 0..127, a vibrato of its own (0)
 *   DX7_AT_SHP(m)   the part of m->shape that is not the LFO's: it moves the feedback (0)
 *   DX7_BUS(t, out) the two modulator buses to render through into out (the part's; its voices on two cores: the core's)
 *   DX7_SPREAD      1: fm6_spread, UNISON's start phases (0) */
#ifndef DX7_KVS_MIN
#define DX7_KVS_MIN 0
#endif
#ifndef DX7_BUS
#define DX7_BUS(t, out) ((fm6_part_t *)DX7_MEM(t))->bus
#endif
#ifndef DX7_DECLICK
#define DX7_DECLICK 0
#endif
#ifndef DX7_HOLD
#define DX7_HOLD(t) 0
#endif
#ifndef DX7_MW
#define DX7_MW(t) 0
#endif
#ifndef DX7_AT_SHP
#define DX7_AT_SHP(m) 0
#endif
#ifndef DX7_SPREAD
#define DX7_SPREAD 0
#endif
#include "je_dx7_core.c"

#define FM6_PACKED 128u
#define FM6_NK 11u               /* what fm6_sync makes the patch from: ALG .. DTUN, ATK DEC SUS REL */
#define FM6_DC_END 16384         /* a silent voice ends once its DC blocker holds less: -60 dB (Q24) */
typedef struct {                 /* a part's state: the host's memory for it */
    fm6_note_t note[DX7_POLY];
    int32_t bus[2][FM6_N];       /* fm6_core_render's modulator buses: the part's own, so parts render on both cores */
} fm6_part_t;

static uint8_t fm6_patch[DX7_NT][FP_SIZE + 1u];   /* the parts' patches (main loop writes, then fm6_pgen) */
static volatile uint32_t fm6_pgen[DX7_NT];        /* +1 after each write of fm6_patch[t] (32 bits: no wrap to a stale one) */
static struct {                                   /* the patch through the macros: the audio ISR's copy */
    uint8_t p[FP_SIZE + 1u];
    uint32_t gen;
    uint8_t alg, fb, ok;
    int16_t e[FM6_NK];                            /* the values it was made with */
    int32_t dt[6];                                /* DTUN: per operator, Q24 log2 */
} fm6_eff[DX7_NT];
static fm6_lfo_t fm6_lfo[DX7_NT];
static int32_t fm6_lfo_v[DX7_NT], fm6_lfo_d[DX7_NT];   /* this block's LFO value and delay (Q24) */
static uint32_t fm6_vib_ph[DX7_NT];               /* the mod wheel's vibrato: its phase, this block's pitch (Q24 log2) */
static int32_t fm6_vib[DX7_NT];
static uint8_t fm6_off[DX7_NT];                   /* this block's operators off, bit k as the patch counts (the sixth first) */
static uint8_t fm6_off_t[DX7_NT];                 /* blocks since they changed, counted down from 2 (fm6_done) */
static uint8_t fm6_alg_new[DX7_NT];               /* another algorithm: what sounds jumps (a host may smooth it) */

/* ------------------------------------------------------- patch formats --- */
/* the highest value of each byte of the 155-byte voice */
static uint32_t fm6_max(uint32_t i)
{
    static const uint8_t OPMAX[21] = {99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 3, 3, 7, 3, 7, 99, 1, 31, 99, 14};
    static const uint8_t VMAX[19] = {99, 99, 99, 99, 99, 99, 99, 99, 31, 7, 1, 99, 99, 99, 99, 1, 5, 7, 48};
    if (i < 126u)
        return OPMAX[i % 21u];
    if (i < FP_NAME)
        return VMAX[i - 126u];
    return 126u;
}

/* every value inside its range (a name byte outside 32..126 becomes a space) */
static void fm6_sanitize(uint8_t *v)
{
    uint32_t i;
    for (i = 0; i < FP_SIZE; i++) {
        if (i >= FP_NAME)
            v[i] = v[i] < 32u || v[i] > 126u ? ' ' : v[i];
        else if (v[i] > fm6_max(i))
            v[i] = (uint8_t)fm6_max(i);
    }
    v[FP_SIZE] = 0;
}

/* 128-byte packed record (the 32-voice bank's) -> 155-byte voice; bits a record does not use are ignored */
static void fm6_unpack(const uint8_t *b, uint8_t *v)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = b + k * 17u;
        uint8_t *d = v + k * FP_OP;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[FP_LC] = o[11] & 3u;
        d[FP_RC] = (o[11] >> 2) & 3u;
        d[FP_RS] = o[12] & 7u;
        d[FP_DET] = (o[12] >> 3) & 15u;
        d[FP_AMS] = o[13] & 3u;
        d[FP_KVS] = (o[13] >> 2) & 7u;
        d[FP_OL] = o[14] & 0x7Fu;
        d[FP_MODE] = o[15] & 1u;
        d[FP_FC] = (o[15] >> 1) & 31u;
        d[FP_FF] = o[16] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        v[FP_PR1 + i] = b[102 + i] & 0x7Fu;              /* pitch EG, algorithm */
    v[FP_ALG] &= 31u;
    v[FP_FB] = b[111] & 7u;
    v[FP_OKS] = (b[111] >> 3) & 1u;
    for (i = 0; i < 4u; i++)
        v[FP_LFS + i] = b[112 + i] & 0x7Fu;
    v[FP_LKS] = b[116] & 1u;
    v[FP_LFW] = (b[116] >> 1) & 7u;
    v[FP_LPMS] = (b[116] >> 4) & 7u;
    v[FP_TRNSP] = b[117] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        v[FP_NAME + i] = b[118 + i] & 0x7Fu;
    fm6_sanitize(v);
}

/* 155-byte voice -> 128-byte packed record (7-bit bytes: it travels in SysEx as it is) */
static void fm6_pack(const uint8_t *v, uint8_t *b)
{
    uint32_t k, i;
    for (k = 0; k < 6u; k++) {
        const uint8_t *o = v + k * FP_OP;
        uint8_t *d = b + k * 17u;
        for (i = 0; i < 11u; i++)
            d[i] = o[i] & 0x7Fu;
        d[11] = (uint8_t)((o[FP_LC] & 3u) | (o[FP_RC] & 3u) << 2);
        d[12] = (uint8_t)((o[FP_RS] & 7u) | (o[FP_DET] & 15u) << 3);
        d[13] = (uint8_t)((o[FP_AMS] & 3u) | (o[FP_KVS] & 7u) << 2);
        d[14] = o[FP_OL] & 0x7Fu;
        d[15] = (uint8_t)((o[FP_MODE] & 1u) | (o[FP_FC] & 31u) << 1);
        d[16] = o[FP_FF] & 0x7Fu;
    }
    for (i = 0; i < 9u; i++)
        b[102 + i] = v[FP_PR1 + i] & 0x7Fu;
    b[110] &= 31u;
    b[111] = (uint8_t)((v[FP_FB] & 7u) | (v[FP_OKS] & 1u) << 3);
    for (i = 0; i < 4u; i++)
        b[112 + i] = v[FP_LFS + i] & 0x7Fu;
    b[116] = (uint8_t)((v[FP_LKS] & 1u) | (v[FP_LFW] & 7u) << 1 | (v[FP_LPMS] & 7u) << 4);
    b[117] = v[FP_TRNSP] & 0x7Fu;
    for (i = 0; i < 10u; i++)
        b[118 + i] = v[FP_NAME + i] & 0x7Fu;
}

/* ---------------------------------------------------- the part's patch --- */
/* part tr's patch = v (155 bytes, sanitized). Main loop: the ISR takes it at its next block */
static void fm6_set_patch(uint32_t tr, const uint8_t *v)
{
    uint8_t s[FP_SIZE + 1u];
    if (tr >= DX7_NT)
        return;
    memcpy(s, v, FP_SIZE);
    fm6_sanitize(s);                                /* not in place: fm6_sync must never copy an unsanitized byte */
    memcpy(fm6_patch[tr], s, FP_SIZE + 1u);
    RING_PUBLISH();
    fm6_pgen[tr]++;
}

/* the part plays something else: its copy no longer trusted, made again when it comes back */
static void fm6_eff_drop(const track_t *t)
{
    uint32_t tr = (uint32_t)(t - trk);
    if (tr < DX7_NT)
        fm6_eff[tr].ok = 0;
}

/* -------------------------------------------------------------- macros --- */
/* a carrier's envelope through a = ATK DEC SUS REL (0..127; 0 64 64 64 leave op as the patch has it). ATK: R1 down to
 * 72 steps slower (never under 16, a few seconds); DEC: R2 and R3 up to 40 steps faster or slower; SUS: L3 from the
 * patch's down (0.75 dB a step of the level, 42 dB over the lower half, silence at the bottom) or up to 99, L2 never
 * under it (at the top the note holds at full level); REL: R4 up to 40 steps faster or slower (never under 28, about ten
 * seconds to silence: a voice must end). For the same reason a patch's own R4 under 28 counts as 28 and its L4 as 0: on
 * the instrument such a note sounds on for good once its key is up, here it would keep the voice */
static void fm6_yei_eg(uint8_t *op, const int16_t *a)
{
    int32_t atk = clamp(a[0], 0, 127) * 72 / 127, dec = (clamp(a[1], 0, 127) - 64) * 40 / 64,
            sus = clamp(a[2], 0, 127) - 64, rel = (clamp(a[3], 0, 127) - 64) * 40 / 64, l3 = op[FP_L1 + 2];
    if (atk && op[FP_R1] > 16)
        op[FP_R1] = (uint8_t)clamp(op[FP_R1] - atk, 16, 99);
    op[FP_L1 + 3] = 0;
    if (op[FP_R1 + 3] < 28)
        op[FP_R1 + 3] = 28;
    op[FP_R1 + 1] = (uint8_t)clamp(op[FP_R1 + 1] - dec, 0, 99);
    op[FP_R1 + 2] = (uint8_t)clamp(op[FP_R1 + 2] - dec, 0, 99);
    if (rel < 0 || op[FP_R1 + 3] > 28)
        op[FP_R1 + 3] = (uint8_t)clamp(op[FP_R1 + 3] - rel, rel < 0 ? 0 : 28, 99);
    l3 = sus >= 0 ? l3 + (99 - l3) * sus / 63 : sus <= -64 ? 0 : clamp(l3 + sus * 56 / 64, 0, 99);
    op[FP_L1 + 2] = (uint8_t)l3;
    if (sus > 0 && op[FP_L1 + 1] < l3)                      /* (raised over the decay's first level: that one too) */
        op[FP_L1 + 1] = (uint8_t)l3;
}

/* the patch through the macros (audio ISR; cheap when nothing changed) */
static void fm6_sync(const track_t *t)
{
    static const uint8_t ID[FM6_NK] = {DX7_ALG, DX7_FB, DX7_MLVL, DX7_MRAT, DX7_MEG, DX7_VMOD, DX7_DTUN,
                                       P_ATK, P_DEC, P_SUS, P_REL};
    uint32_t tr = (uint32_t)(t - trk), k, j, car, n = 0, same;
    int16_t *e;
    int32_t meg, step;
    if (tr >= DX7_NT || DX7_HOLD(t))
        return;
    e = fm6_eff[tr].e;
    same = fm6_eff[tr].ok && fm6_eff[tr].gen == fm6_pgen[tr];
    for (k = 0; k < FM6_NK; k++)
        if (e[k] != t->p[ID[k]])
            e[k] = t->p[ID[k]], same = 0;
    if (same)
        return;
    fm6_eff[tr].gen = fm6_pgen[tr];
    RING_PUBLISH();                                 /* (the gen read before the patch) */
    memcpy(fm6_eff[tr].p, fm6_patch[tr], FP_SIZE);
    {
        uint8_t *p = fm6_eff[tr].p;
        uint32_t alg = e[0] >= 1 && e[0] <= 32 ? (uint32_t)e[0] - 1u : p[FP_ALG] & 31u;
        fm6_alg_new[tr] |= fm6_eff[tr].ok && alg != fm6_eff[tr].alg;
        fm6_eff[tr].alg = (uint8_t)alg;
#if JE_OLD_LAW                                          /* (the J Edition: another feedback at once, smoothed by the host) */
        fm6_alg_new[tr] |= fm6_eff[tr].ok && (uint32_t)clamp(e[1], 0, 7) != fm6_eff[tr].fb;
#endif
        fm6_eff[tr].fb = (uint8_t)clamp(e[1], 0, 7);
        car = fm6_carriers(alg);
        meg = clamp(e[4], -64, 63) * 40 / 64;               /* MEG: rate steps (+ slower) */
        step = clamp(e[6], 0, 127) * (12 * 13981) / 127;    /* DTUN: up to 12 cents a step (1 cent = 13981) */
        for (k = 0; k < 6u; k++) {
            uint8_t *op = p + (5u - k) * FP_OP;              /* OP1 first: carriers in their order */
            uint32_t ki = 5u - k, cr = (car >> ki) & 1u;
            fm6_eff[tr].dt[ki] = 0;
            if (DX7_KVS_MIN && cr && op[FP_KVS] < DX7_KVS_MIN)
                op[FP_KVS] = DX7_KVS_MIN;
            op[FP_KVS] = (uint8_t)clamp(op[FP_KVS] + e[5], 0, 7);   /* VMOD: every operator */
            if (cr) {                                        /* carriers 0, +1, -1, +2, -2, +3 steps apart */
                static const int8_t SPREAD[6] = {0, 1, -1, 2, -2, 3};
                fm6_eff[tr].dt[ki] = SPREAD[n++] * step;
                fm6_yei_eg(op, &e[7]);
                continue;
            }
            if (!op[FP_MODE])
                op[FP_FC] = (uint8_t)clamp(op[FP_FC] + e[3], 0, 31);
            for (j = 0; j < 4u; j++)
                op[FP_R1 + j] = (uint8_t)clamp(op[FP_R1 + j] - meg, 0, 99);
        }
        fm6_lfo_reset(&fm6_lfo[tr], p);
    }
    fm6_eff[tr].ok = 1;
}

/* --------------------------------------------------------------- voice --- */
static fm6_note_t *fm6_note_of(track_t *t, voice_t *v)
{
    fm6_part_t *P = t < &trk[0] || t >= &trk[NPART] ? 0 : DX7_MEM(t);
    uint32_t i;
    if (!P)
        return 0;
    i = (uint32_t)(v - t->v);
    return i < DX7_POLY ? &P->note[i] : 0;
}

static void fm6_note_on(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    const uint8_t *p;
    int silent;
    if (!n)
        return;
    fm6_sync(t);
    p = fm6_eff[tr].p;
    silent = (!v->env && !v->env_out) || !n->live;
    n->kt = t->p[P_VOICE] == V_UNISON ? DX7_UNI_K : VOICE_FS;   /* the note's own while it lasts: UNISON switched on it */
    if (!v->env_out || !n->k)                       /* steps nothing; struck again while it sounds: there in ~7 ms */
        n->k = n->kt;
    if (DX7_DECLICK) {
        n->re = !silent;                          /* (what steps, below, is smoothed: fm6_render) */
        if (silent)
            n->ck = n->next = 0;
    }
    /* KEY SYNC: a key played again over its own tail sounds as the first time (the percussive patches: their carriers
     * start together and drift apart by their detune); off: a voice still sounding keeps its phases, and its levels go
     * on from where they are (no cut: the slow attacks) */
    fm6_note_init(n, p, (int32_t)v->note + p[FP_TRNSP] - 24, (int32_t)DX7_VEL(t, v), silent || p[FP_OKS]);
    fm6_lfo_key(&fm6_lfo[tr]);
}

static void fm6_block(track_t *t)       /* once a block and part: the macros, the LFO */
{
    uint32_t tr = (uint32_t)(t - trk), off, k, r = 0;
    if (tr >= DX7_NT)
        return;
    fm6_sync(t);
    fm6_lfo_v[tr] = fm6_lfo_sample(&fm6_lfo[tr]);
    fm6_lfo_d[tr] = fm6_lfo_delay(&fm6_lfo[tr]);
    off = (uint32_t)t->p[DX7_OFF] & 63u;
    for (k = 0; k < 6u; k++)                        /* operator k + 1 is the patch's 5 - k */
        r |= ((off >> k) & 1u) << (5u - k);
    if (r != fm6_off[tr])
        fm6_off_t[tr] = 2;
    else if (fm6_off_t[tr])
        fm6_off_t[tr]--;
    fm6_off[tr] = (uint8_t)r;
    fm6_vib[tr] = 0;
    if (DX7_MW(t)) {                                /* 5.5 Hz, +-50 cents at 127, in 1 / 256 semitone steps */
        fm6_vib_ph[tr] += (uint32_t)(5.5 * 4294967296.0 / FS) * CTL;
        fm6_vib[tr] = ((osc_sine(fm6_vib_ph[tr]) * (int32_t)DX7_MW(t)) >> 15) * ((1 << 24) / (12 * 256));
    }
}

/* every carrier has gone silent for good: the voice ends (engine_t.done) */
static int fm6_done(track_t *t, voice_t *v)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk);
    if (!n || !n->live)
        return 1;
    /* (a carrier switched off under a held key is silent, not over: its switch brings it back, and the block after it has
     * its gain again) */
    if (v->gate && ((fm6_off[tr] & fm6_carriers(fm6_eff[tr].alg)) || fm6_off_t[tr]))
        return 0;
    if (!fm6_note_done(n, fm6_eff[tr].p, fm6_eff[tr].alg, fm6_off[tr]))
        return 0;
    if (n->dc > FM6_DC_END || n->dc < -FM6_DC_END)  /* (~80 ms at most: cut there, it was a step) */
        return 0;
    n->live = 0;
    return 1;
}

static void fm6_render(track_t *t, voice_t *v, int32_t *out, uint32_t len, const vmod_t *m)
{
    fm6_note_t *n = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk), i;
    const uint8_t *p;
    int32_t bus[FM6_N], lf, fb, lvl, k, k1, a, da, sh, sa, vb, dc;
    if (!n || !n->live || len != FM6_N)
        return;
    p = fm6_eff[tr].p;
    if (!v->gate && n->down)
        fm6_note_key(n, p, 0);
    sh = m->shape - (64 << 8);                      /* the LFO x P_LD_SHP x 256, through its DELAY .. */
    sa = DX7_AT_SHP(m);                             /* .. and what is not the LFO's */
    fb = clamp(fm6_eff[tr].fb + (sa >> 11), 0, 7);
    vb = t->p[P_LD_SHP];
    lf = fm6_note_logfreq(m->pitch16 + (p[FP_TRNSP] - 24) * 16, m->fine) + fm6_vib[tr] +
         (int32_t)(((int64_t)(sh - sa) * ((vb < 0 ? -vb : vb) + 4) * 13981) >> 10);
    lvl = clamp(t->p[DX7_MLVL], -64, 63) * 24 + clamp(m->cutoff >> 8, -150, 150) * 16;   /* microsteps */
    if (!fm6_note_compute(n, p, bus, DX7_BUS(t, out), fm6_lfo_v[tr], fm6_lfo_d[tr], lf, fm6_eff[tr].alg,
                          fb, fm6_eff[tr].dt, lvl * 65536, fm6_off[tr]))
        for (i = 0; i < FM6_N; i++)                 /* every carrier below the threshold: the DC blocker rings out */
            bus[i] = 0;
    /* the voice's amplitude ramp x its level (one carrier at full: VOICE_FS / 2) */
    k = n->k;
    k1 = n->k = k + clamp(n->kt - k, -(VOICE_FS / 16), VOICE_FS / 16);
    a = mulq15(m->amp0, k);
    da = (mulq15(m->amp1, k1) - a) >> FM6_LG_N;
    dc = n->dc;
    if (DX7_DECLICK) {
        int32_t y0 = 0, y1 = 0, ck;
        /* started again in the middle of its sound: it goes on from where it was, the step let go of in ~4 ms (the J
         * Edition's voice_smooth) */
        if (n->re)
            n->ck = n->next - (int32_t)(((int64_t)(bus[0] - dc) * (a + da)) >> 26);
        n->re = 0;
        ck = n->ck;
        for (i = 0; i < FM6_N; i++) {
            int32_t x = bus[i] - dc;
            dc += x >> 10;                          /* a one-pole high-pass, ~7 Hz: FM puts sidebands at 0 Hz */
            a += da;
            y0 = y1;
            y1 = (int32_t)(((int64_t)x * a) >> 26) + ck;
            ck -= (ck + (ck > 0 ? 63 : 0)) >> 6;
            out[i] += y1;
        }
        n->ck = ck;
        n->next = 2 * y1 - y0;
    } else {
        for (i = 0; i < FM6_N; i++) {
            int32_t x = bus[i] - dc;
            dc += x >> 10;
            a += da;
            out[i] += (int32_t)(((int64_t)x * a) >> 26);
        }
    }
    n->dc = dc;
}

#if DX7_SPREAD
/* (after Clipper 1.2) UNISON: the six operators moved together by r (Q32) of a turn of the note, each by its own
 * frequency's share (fixed ones too): the relative phases, the timbre, kept (phases 0 from silence: every voice in phase) */
static void fm6_spread(track_t *t, voice_t *v, uint32_t r)
{
    fm6_note_t *nt = fm6_note_of(t, v);
    uint32_t tr = (uint32_t)(t - trk), k;
    int32_t lf, f0;
    if (!nt || tr >= DX7_NT)
        return;
    lf = fm6_note_logfreq(v->pitch16 + (fm6_eff[tr].p[FP_TRNSP] - 24) * 16, v->fine);
    f0 = fm6_freq(lf);
    if (f0 <= 0)
        return;
    for (k = 0; k < 6u; k++) {
        int32_t fk = fm6_freq((nt->fixed >> k) & 1u ? nt->base[k] : lf + nt->base[k]);   /* Q24 cycles a sample */
        nt->op[k].phase = (int32_t)((uint32_t)nt->op[k].phase + (uint32_t)(((uint64_t)(r >> 8) * (uint32_t)fk) / (uint32_t)f0));
    }
}
#endif
