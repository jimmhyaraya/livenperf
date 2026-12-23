/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.6: J-BEAT (shared/engines/je_beat.c, the J Edition's drums) as the sound of the factory kits it models: 808
 * (its kit 80) and VINTAGE (its 66, an early rhythm box). Its other kits are machines no kit of ours imitates (909, 606 and
 * 80S are not among them). A lane it lacks keeps its dsnd_t (drum_synth.c); so do every other kit and SYN1..4. A user kit's
 * drum taken FROM 808 or VINTAGE plays as there. The lanes' dsnd_t it replaces stay in DS_KITS: SYN1's default and the
 * editor's copies of a factory kit are made of them. TUNE, DECAY, LEVEL as every kit's */
#ifndef LNP_NO_BEAT              /* 1: a build without it (its ~6 KB), 808 and VINTAGE as in 2.5 */
#define LNP_NO_BEAT 0
#endif
#ifndef BEAT_OWN                 /* (tests/shared_beat_test.c takes them all) */
#define BEAT_OWN 0
#define BEAT_K10 0
#define BEAT_K55 0
#define BEAT_K77 0
#define BEAT_KMIX 0
#define BEAT_SPAN 320            /* (a lane's own pitch, its GM notes and TUNE: 20 semitones) */
#endif
#include "../../shared/engines/je_beat.c"

typedef struct {
    uint8_t type;                /* DV_KTYPE, 0: the lane keeps its dsnd_t */
    int8_t tune;                 /* 1/16 semitone from the model's pitch */
    uint8_t decay, tone, extra, drv;   /* J-BEAT's DECY TONE SNAP (64: as designed) and DRV */
    uint8_t level;               /* as dsnd_t's */
} dbt_lane_t;
#define B80(l) DV_KTYPE(DV_K80 + 1, l)
#define B66(l) DV_KTYPE(DV_K66 + 1, l)
/* the kicks' DRV: heard on a small speaker (tools/gen_drumkits.py punch). The level: each lane as loud as the sound it
 * replaces (the loudest 100 ms, BS.1770), up to 3 dB more where that one's peaks held it under its place in the mix */
static const dbt_lane_t DBT_MAP[2][DS_LANES] = {
    {   /* 808 */
        {B80(DV_KICK), 0, 72, 100, 127, 110, 143},           /* KICK */
        {B80(DV_SNARE), 0, 64, 64, 64, 0, 115},              /* SNARE */
        {B80(DV_CLAP), 0, 64, 64, 64, 40, 139},              /* CLAP */
        {B80(DV_HATC), 0, 64, 64, 64, 0, 104},               /* CHH */
        {B80(DV_HATO), 0, 64, 64, 64, 0, 102},               /* OHH */
        {B80(DV_TOM), -97, 76, 64, 64, 0, 115},              /* TOMLO 98 Hz */
        {B80(DV_TOM), 16, 70, 64, 64, 0, 112},               /* TOMHI 147 Hz */
        [11] = {B80(DV_RIM), 0, 64, 64, 64, 0, 116},                /* RIM */
        [12] = {B80(DV_BELL), 0, 64, 64, 64, 0, 128},               /* COWBELL */
        [14] = {B80(DV_KICK), -45, 112, 100, 127, 127, 143},        /* KICK2 the long boom, 42 Hz */
        [15] = {B80(DV_SNARE), 64, 40, 84, 64, 0, 119},             /* SNARE2 higher, tighter, brighter */
    },
    {   /* VINTAGE */
        {B66(DV_KICK), 0, 52, 100, 127, 127, 142},
        {B66(DV_SNARE), 0, 64, 64, 64, 0, 104},
        [3] = {B66(DV_HATC), 0, 16, 64, 64, 0, 115},               /* CHH (its two hats are near alike: this one shorter) */
        [4] = {B66(DV_HATO), 0, 64, 64, 64, 0, 101},
        [10] = {B66(DV_TOM), 80, 64, 64, 64, 0, 109},               /* CONGA: its low conga on GM's (64) */
        [11] = {B66(DV_RIM), 0, 64, 64, 64, 0, 127},
        [12] = {B66(DV_BELL), 0, 64, 64, 64, 0, 127},
        [14] = {B66(DV_KICK), -27, 72, 100, 127, 127, 138},         /* KICK2 lower, longer */
        [15] = {B66(DV_SNARE), 64, 40, 64, 64, 0, 103},
    },
};
/* the drum of lane l (DS_*) of the factory kit from (DS_KITS' place), 0: its dsnd_t */
static const dbt_lane_t *dbt_of(uint32_t from, uint32_t l)
{
    const dbt_lane_t *m = LNP_NO_BEAT ? 0 : from == 0u ? DBT_MAP[0] : from == 4u ? DBT_MAP[1] : 0;
    return m && m[l & 15u].type ? &m[l & 15u] : 0;
}

typedef struct {
    beat_t b;
    dv_param_t k;
    int32_t gain, lg;            /* as dsv_t's */
    uint16_t len;                /* DECAY, Q8 */
    uint8_t drv;
} dbv_t;

/* note on, as ds_on; on: the voice plays this drum already (a re-strike: what it cuts fades out) */
static __attribute__((noinline)) void dbt_on(dbv_t *s, const dbt_lane_t *m, int on, int32_t semi, uint32_t vel, int32_t tune16, uint32_t dsel)
{
    if (!on)
        memset(s, 0, sizeof *s);
    s->b.key.type = 0xFF;                                /* (dv_setup in the first block) */
    s->k.type = m->type;
    s->k.decay = m->decay, s->k.tone = m->tone, s->k.extra = m->extra;
    s->k.level = 100;
    s->k.accent = (uint8_t)(vel * 100u >> 7);            /* (its ACC at 100) */
    s->k.tune = (int16_t)(m->tune + semi * 16 + tune16);
    s->len = DK_SCALE[dsel & 7u];
    s->drv = m->drv;
    s->gain = (int32_t)vel * 258;
    s->lg = ds_lg((int32_t)m->level);
    dv_trigger(&s->b.v);
}
/* n (<= CTL) samples into out[], as ds_render; 0 when it ended */
static __attribute__((noinline)) int dbt_render(dbv_t *s, int32_t *out, uint32_t n)
{
    uint32_t i;
    beat_run(&s->b, &s->k, s->len, s->drv, out, n);
    for (i = 0; i < n; i++)
        out[i] = ((mulq15(out[i], s->gain) >> 2) * s->lg) >> 8;
    beat_tail(&s->b, out, n);
    return s->b.v.live;
}
