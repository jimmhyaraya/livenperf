/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The INSERT's SOFT in HQ (lnp_hq.h): stagedsp's amplifier and loudspeaker instead of one tanh, at SOFT's loudness. DRIVE,
 * TONE, LEVEL and MIX as SOFT's; the dry share comes as late as the amplifier (24 samples), so MIX does not comb. SOFT
 * itself goes on running beside it (it is cheap): the switch, or another TYPE, fades from the one to the other. */
#if LNP_HQ
#define HQ_AMP_LATE 24u
#define HQ_AMP_UP 4u
typedef struct {
    sds_amp a;
    float lp1, lp2, dry[HQ_AMP_LATE], lv;               /* TONE; the dry sound waiting; LEVEL now */
    uint32_t dp;
    uint8_t w, up;                                      /* its share, 0 .. HQ_XF; blocks since it started (to HQ_AMP_UP:
                                                         * its filters full before any of it is heard) */
} hq_amp_t;
#ifndef HQ_AMP_LVL
#define HQ_AMP_LVL(g) (0.80f + 0.66f / (g))              /* the riff as loud as through SOFT at every DRIVE, +-0.5 dB (BS.1770) */
#endif
static hq_amp_t hq_amp[NPART];
static float hq_amp_in[NPART][CTL];                     /* the part's block before the INSERT */
static int32_t hq_amp_w0[NPART];                        /* the INSERT's MIX ramp before it (ins_t.w) */

static int hq_amp_on(const track_t *t)
{
    const ins_t *s = &ins[(uint32_t)(t - trk) % NPART];
    return hq_want(HQB_AMP) && t->p[P_ITYPE] == IT_SOFT && (s->type == IT_SOFT || !s->w);
}
static void hq_amp_pre(const track_t *t, const int32_t *b, uint32_t n)
{
    uint32_t k = (uint32_t)(t - trk) % NPART, i;
    hq_amp_w0[k] = ins[k].w;
    if (hq_amp[k].w || (hq_want(HQB_AMP) && t->p[P_ITYPE] == IT_SOFT))   /* (another TYPE's fade may end in this block) */
        for (i = 0; i < n; i++)
            hq_amp_in[k][i] = (float)b[i] / 32768.0f;
}
static void hq_amp_post(const track_t *t, int32_t *b, uint32_t n)
{
    uint32_t k = (uint32_t)(t - trk) % NPART, i;
    hq_amp_t *h = &hq_amp[k];
    const int16_t *p = t->p;
    float x[CTL], g, lk, lv, f, df, m, dm;
    int32_t a = clamp(p[P_IA], 0, 127), to = hq_amp_on(t) ? (int32_t)HQ_XF : 0;
    if (!to && !h->w) {
        h->up = 0;
        return;
    }
    if (!h->up) {                                        /* starting: from rest */
        uint8_t *z = (uint8_t *)h;
        for (i = 0; i < sizeof *h; i++)
            z[i] = 0;
        sds_amp_reset(&h->a);
        h->lv = -1.0f;
    }
    f = (float)h->w / HQ_XF;
    if (h->up < HQ_AMP_UP)
        h->up++;
    else
        h->w = (uint8_t)(h->w + (h->w < to) - (h->w > to));
    df = ((float)h->w / HQ_XF - f) / (float)n;
    m = (float)(hq_amp_w0[k] > 32768 ? 32768 : hq_amp_w0[k]) / 32768.0f;
    dm = ((float)(ins[k].w > 32768 ? 32768 : ins[k].w) / 32768.0f - m) / (float)n;
    g = 1.0f + (float)(a * a) * (3.0f / 4096.0f);       /* DRIVE as SOFT's: 1x .. 12.8x */
    for (i = 0; i < n; i++)
        x[i] = hq_amp_in[k][i];
    sds_amp_run(&h->a, 0.6f * g, 1.0f + 0.48f * (g - 1.0f), (float)FS, x, n);
    lk = (float)ins_lpk(p[P_IB]) / 65536.0f;
    lv = (float)LEVEL_Q12[p[P_IC] & 127] / 4096.0f * HQ_AMP_LVL(g) * 32768.0f;
    if (h->lv < 0.0f)
        h->lv = lv;
    lv = (lv - h->lv) * (1.0f / 8.0f) / (float)n;       /* (an eighth of the way a block: a knob thrown is no step) */
    for (i = 0; i < n; i++) {
        float y = x[i], v, d = h->dry[h->dp];
        h->dry[h->dp] = hq_amp_in[k][i];
        h->dp = h->dp + 1u == HQ_AMP_LATE ? 0u : h->dp + 1u;
        v = (y - h->lp1) * lk, y = v + h->lp1, h->lp1 = y + v;
        v = (y - h->lp2) * lk, y = v + h->lp2, h->lp2 = y + v;
        f += df, m += dm, h->lv += lv;
        y = d * 32768.0f * (1.0f - m) + y * h->lv * m;
        y = (float)b[i] + (y - (float)b[i]) * f;
        b[i] = (int32_t)(y + (y < 0.0f ? -0.5f : 0.5f));
    }
}
#define HQ_AMP_REST(t) (hq_amp[(uint32_t)((t) - trk) % NPART].w = 0, hq_amp[(uint32_t)((t) - trk) % NPART].up = 0)
#define HQ_AMP_PRE(t, b, n) hq_amp_pre((t), (b), (n))
#define HQ_AMP_POST(t, b, n) hq_amp_post((t), (b), (n))
/* TYPE turned OFF: its fade is longer than MIX's, so the INSERT is called on until it has ended (QA: a click) */
#define HQ_AMP_KEEP(t) ((t)->ins_run |= hq_amp[(uint32_t)((t) - trk) % NPART].w != 0)
#else
#define HQ_AMP_REST(t) ((void)0)
#define HQ_AMP_PRE(t, b, n) ((void)0)
#define HQ_AMP_POST(t, b, n) ((void)0)
#define HQ_AMP_KEEP(t) ((void)0)
#endif
