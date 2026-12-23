/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI in HQ (lnp_hq.h): the shared engine (je_mini.c) works out a block's values (pitch, cutoff, EMPH, levels, DRV) as
 * always and hands them here (MINI_FINE); after the last voice they run together at 8 times the rate (stagedsp's ladder,
 * SDS_LANES side by side) into one buffer, brought down once. The same law: the feedback solved with no delay, tanh. The
 * phases stay the voice's own (v->ph) and the filter's state goes back into it (v->s) after every block, so the original
 * goes on from where HQ was, and HQ from where the original was.
 * Two choices of the blind listening (2026-12-22, on the ladder of before 2.6):
 * - a slow pad (ATK from HQ_LAD_PAD) keeps the original filter, preferred there; by ATK, not by the preset's number, so
 *   that a USER sound made from the pad does the same;
 * - the notes heard above C5 ease off, to -3 dB at C7: a lead up there has over half its energy at 1 to 3 kHz (its fundamental
 *   and first harmonics), where the ear is keenest, and tired it. The level only: each note's tone is the same. */
#if LNP_HQ
typedef struct { sds_ladder f; float ks; uint8_t on; } hq_lad_v;   /* (ks: the note's ease, now) */
static struct {
    hq_lad_v v[NVOICE];
    sds_ladder_par p[NVOICE];                           /* this block's voices: values, whose they are */
    voice_t *vv[NVOICE];
    uint32_t nv;
    sds_dec dec;
    float acc[CTL * SDS_OS], z[2];                      /* z: the top's trim */
    uint8_t w, w0, tail, hist;                          /* HQ's share (0 .. HQ_XF) at this block's end and start; blocks
                                                         * left after the last voice; the decimator holds something */
} hq_lad[NPART];
#define HQ_LAD_TOP 0.177f
#define HQ_LAD_PAD 40                                   /* ATK */
#define HQ_LAD_EASE 0.29f                               /* C7: 1 - this */
#define HQ_LAD_OF(t) (&hq_lad[(uint32_t)((t) - trk) % NPART])

static void hq_lad_pre(track_t *t, uint32_t n)
{
    uint32_t i, to = t->engine == ENGI_LADDER && hq_want(HQB_LADDER) && t->p[P_ATK] < HQ_LAD_PAD ? HQ_XF : 0u;
    HQ_LAD_OF(t)->nv = 0;
    if (!to && !HQ_LAD_OF(t)->w && !HQ_LAD_OF(t)->hist)
        return;
    HQ_LAD_OF(t)->w0 = HQ_LAD_OF(t)->w;
    if (!HQ_LAD_OF(t)->w)
        for (i = 0; i < NVOICE; i++)
            HQ_LAD_OF(t)->v[i].on = 0;                  /* (from the original's states) */
    if (HQ_LAD_OF(t)->w != to)
        HQ_LAD_OF(t)->w = (uint8_t)(HQ_LAD_OF(t)->w + (to ? 1 : -1));
    for (i = 0; i < n * SDS_OS; i++)
        HQ_LAD_OF(t)->acc[i] = 0;
}

static float hq_lad_g(int32_t c)                        /* a cutoff (q8): tan(pi fc / FS), from je_mini.c's G = g / (1 + g) */
{
    int32_t ci = c >> 8;
    float g = (float)MINI_G[ci];
    if (ci < 127)
        g += (float)(MINI_G[ci + 1] - MINI_G[ci]) * (float)(c & 255) / 256.0f;
    return g / (65536.0f - g);
}

/* 1: HQ alone, nothing left for the original; 0: the original too (*m scaled to its share in a fade) */
static int hq_lad_voice(track_t *t, voice_t *v, uint32_t n, vmod_t *m, const uint32_t w[3], const uint32_t inc[3],
                        uint32_t pw, const int32_t c[2], const int32_t k[2], const int32_t l2[2], const int32_t l3[2],
                        int32_t drv)
{
    hq_lad_v *h = &HQ_LAD_OF(t)->v[(uint32_t)(v - t->v) % NVOICE];
    uint32_t w0 = HQ_LAD_OF(t)->w0, w1 = HQ_LAD_OF(t)->w, i;
    float ks, hi[3];
    sds_ladder_par *p;
    if ((!w0 && !w1) || HQ_LAD_OF(t)->nv >= NVOICE)
        return 0;
    ks = 1.0f - HQ_LAD_EASE * (float)clamp(m->pitch16 - 72 * 16, 0, 24 * 16) / (24.0f * 16.0f);
    if (!h->on || !v->s[7]) {                           /* (s[7] 0: a fresh note) */
        h->on = 1;
        h->ks = ks;
        for (i = 0; i < 4u; i++)
            h->f.s[i] = (float)v->s[i] / 4194304.0f;    /* Q22 */
    }
    ks = h->ks + (ks - h->ks) * 0.125f;                 /* (a legato leap: over some blocks, no step) */
    p = &HQ_LAD_OF(t)->p[HQ_LAD_OF(t)->nv];
    HQ_LAD_OF(t)->vv[HQ_LAD_OF(t)->nv++] = v;
    for (i = 0; i < 3u; i++) {
        h->f.ph[i] = v->ph[i];
        p->wave[i] = w[i], p->inc[i] = inc[i];          /* (SAW TRI SQR PLS: SDS_SAW ..) */
        hi[i] = w[i] >= 2u ? 1.0f : 0.5f;               /* (all four as high) */
    }
    p->width = pw;
    p->level0[0] = p->level1[0] = hi[0];
    p->level0[1] = hi[1] * (float)l2[0] / 32768.0f, p->level1[1] = hi[1] * (float)l2[1] / 32768.0f;
    p->level0[2] = hi[2] * (float)l3[0] / 32768.0f, p->level1[2] = hi[2] * (float)l3[1] / 32768.0f;
    p->drive = (float)drv / 4096.0f;
    p->g0 = hq_lad_g(c[0]), p->g1 = hq_lad_g(c[1]);
    p->k0 = (float)k[0] / 8192.0f, p->k1 = (float)k[1] / 8192.0f;
    p->amp0 = h->ks * (float)m->amp0 * (float)w0 * (VOICE_FS / 16384.0f / HQ_XF);
    p->amp1 = ks * (float)m->amp1 * (float)w1 * (VOICE_FS / 16384.0f / HQ_XF);
    h->ks = ks;
    if (w0 < HQ_XF || w1 < HQ_XF) {                     /* (a fade: the original moves the phases and its own states) */
        m->amp0 = m->amp0 * (int32_t)(HQ_XF - w0) >> HQ_XF_LOG2;
        m->amp1 = m->amp1 * (int32_t)(HQ_XF - w1) >> HQ_XF_LOG2;
        return 0;
    }
    for (i = 0; i < 3u; i++)
        v->ph[i] += inc[i] * n;
    v->s[4] = k[1];
    v->s[7] = c[1] + 1;
    return 1;
}

static uint32_t hq_lad_post(track_t *t, int32_t *out, uint32_t n, uint32_t nr)   /* the voices sounding, or 1: a tail */
{
    sds_ladder *f[NVOICE];
    float y[CTL];
    uint32_t i, j;
    if (!HQ_LAD_OF(t)->w && !HQ_LAD_OF(t)->w0 && !HQ_LAD_OF(t)->hist)
        return nr;
    if (nr && (HQ_LAD_OF(t)->w || HQ_LAD_OF(t)->w0))
        HQ_LAD_OF(t)->tail = 1, HQ_LAD_OF(t)->hist = 1;                          /* (one block holds the decimator's 24 samples) */
    else if (HQ_LAD_OF(t)->tail)
        HQ_LAD_OF(t)->tail--, nr = 1;
    else {
        if (HQ_LAD_OF(t)->hist)
            sds_dec_reset(&HQ_LAD_OF(t)->dec), HQ_LAD_OF(t)->z[0] = HQ_LAD_OF(t)->z[1] = 0, HQ_LAD_OF(t)->hist = 0;
        return nr;
    }
    for (i = 0; i < HQ_LAD_OF(t)->nv; i++)
        f[i] = &HQ_LAD_OF(t)->v[(uint32_t)(HQ_LAD_OF(t)->vv[i] - t->v) % NVOICE].f;
    sds_ladder_run(f, HQ_LAD_OF(t)->p, HQ_LAD_OF(t)->nv, HQ_LAD_OF(t)->acc, n);
    if (HQ_LAD_OF(t)->w == HQ_XF && HQ_LAD_OF(t)->w0 == HQ_XF)
        for (i = 0; i < HQ_LAD_OF(t)->nv; i++)
            for (j = 0; j < 4u; j++)
                HQ_LAD_OF(t)->vv[i]->s[j] = (int32_t)(f[i]->s[j] * 4194304.0f);
    sds_dec_run(&HQ_LAD_OF(t)->dec, HQ_LAD_OF(t)->acc, y, n);
    for (i = 0; i < n; i++) {                           /* the original's top, which falls at 44.1 kHz: with this, within
                                                         * 2 dB of it up to 11 kHz, whatever CUT and EMPH */
        float x = HQ_LAD_TOP * (y[i] + HQ_LAD_OF(t)->z[1]) + (1.0f - 2.0f * HQ_LAD_TOP) * HQ_LAD_OF(t)->z[0];
        HQ_LAD_OF(t)->z[1] = HQ_LAD_OF(t)->z[0], HQ_LAD_OF(t)->z[0] = y[i];
        out[i] += (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    }
    return nr;
}
#endif
