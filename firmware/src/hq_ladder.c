/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LADDER in HQ (lnp_hq.h): eng_ladder.c works out a block's values (pitch, cutoff, EMPH, DRV) as always and hands them
 * here; the voice runs at 8 times the rate (stagedsp's ladder), all of a part's voices into one buffer, brought down
 * once. The phases stay the voice's own (v->ph) and the filter's state goes back into it (v->s) after every block, so
 * the original goes on from where HQ was, and HQ from where the original was.
 * Two choices of the blind listening (2026-12-22):
 * - a slow pad (ATK from HQ_LAD_PAD) keeps the original ladder, preferred there; by ATK, not by the preset's number, so
 *   that a USER sound made from the pad does the same;
 * - the notes above C5 ease off, to -3 dB at C7: a lead up there has over half its energy at 1 to 3 kHz (its fundamental
 *   and first harmonics), where the ear is keenest, and tired it. The level only: each note's tone is the same. */
#if LNP_HQ
typedef struct { sds_ladder f; float ks; uint8_t on; } hq_lad_v;   /* (ks: the note's ease, now) */
static struct {
    hq_lad_v v[NVOICE];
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

/* 1: rendered, nothing left for the original; 0: the original too (*m scaled to its share in a fade) */
static int hq_lad_render(track_t *t, voice_t *v, uint32_t n, vmod_t *m, const uint32_t inc[3], uint32_t pw, int32_t cut,
                         int32_t k, int32_t comp, int32_t drv)
{
    hq_lad_v *h = &HQ_LAD_OF(t)->v[(uint32_t)(v - t->v) % NVOICE];
    uint32_t w0 = HQ_LAD_OF(t)->w0, w1 = HQ_LAD_OF(t)->w, ph[3], i;
    int32_t ci;
    float ks;
    sds_ladder_par p;
    if (!w0 && !w1)
        return 0;
    ks = 1.0f - HQ_LAD_EASE * (float)clamp(v->pitch16 - 72 * 16, 0, 24 * 16) / (24.0f * 16.0f);
    if (!h->on) {
        h->on = 1;
        h->ks = ks;
        sds_ladder_reset(&h->f, (float)v->s[4] / 32768.0f);
        for (i = 0; i < 4u; i++)
            h->f.s[i] = (float)v->s[i] / 32768.0f;
    }
    ks = h->ks + (ks - h->ks) * 0.125f;                 /* (a legato leap: over some blocks, no step) */
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    p.g = (float)SVF_G[ci];
    if (ci < 127)
        p.g += (float)(SVF_G[ci + 1] - SVF_G[ci]) * (float)(cut & 255) / 256.0f;
    p.g /= 4096.0f;
    p.wave1 = (uint32_t)t->p[P_E0] & 3u, p.wave23 = (uint32_t)t->p[P_E1] & 3u;   /* (SAW TRI SQR PLS: SDS_SAW ..) */
    p.inc[0] = inc[0], p.inc[1] = inc[1], p.inc[2] = inc[2];
    p.width = pw;
    p.level[0] = 0.5f, p.level[1] = (float)t->p[P_E3] * (0.5f * 258.0f / 32768.0f);
    p.level[2] = (float)t->p[P_E4] * (0.5f * 258.0f / 32768.0f);
    p.drive = (float)drv / 4096.0f, p.makeup = (float)comp / 4096.0f, p.k = (float)k / 4096.0f;
    p.amp0 = h->ks * (float)m->amp0 * (float)w0 * (VOICE_FS / 16384.0f / HQ_XF);
    p.amp1 = ks * (float)m->amp1 * (float)w1 * (VOICE_FS / 16384.0f / HQ_XF);
    h->ks = ks;
    ph[0] = v->ph[0], ph[1] = v->ph[1], ph[2] = v->ph[2];
    sds_ladder_run(&h->f, &p, ph, HQ_LAD_OF(t)->acc, n);
    if (w0 < HQ_XF || w1 < HQ_XF) {                     /* (a fade: the original moves the phases and its own states) */
        m->amp0 = m->amp0 * (int32_t)(HQ_XF - w0) >> HQ_XF_LOG2;
        m->amp1 = m->amp1 * (int32_t)(HQ_XF - w1) >> HQ_XF_LOG2;
        return 0;
    }
    v->ph[0] = ph[0], v->ph[1] = ph[1], v->ph[2] = ph[2];
    for (i = 0; i < 4u; i++)
        v->s[i] = (int32_t)(h->f.s[i] * 32768.0f);
    v->s[4] = (int32_t)(h->f.y[SDS_OS - 1u] * 32768.0f);
    return 1;
}

static uint32_t hq_lad_post(track_t *t, int32_t *out, uint32_t n, uint32_t nr)   /* the voices sounding, or 1: a tail */
{
    float y[CTL];
    uint32_t i;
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
    sds_dec_run(&HQ_LAD_OF(t)->dec, HQ_LAD_OF(t)->acc, y, n);
    for (i = 0; i < n; i++) {                           /* the original's top: its oscillators and stages at 44.1 kHz fall
                                                         * by 1 dB at 5.6 kHz, 2 at 8, 4 to 6 at 11 against these */
        float x = HQ_LAD_TOP * (y[i] + HQ_LAD_OF(t)->z[1]) + (1.0f - 2.0f * HQ_LAD_TOP) * HQ_LAD_OF(t)->z[0];
        HQ_LAD_OF(t)->z[1] = HQ_LAD_OF(t)->z[0], HQ_LAD_OF(t)->z[0] = y[i];
        out[i] += (int32_t)(x + (x < 0.0f ? -0.5f : 0.5f));
    }
    return nr;
}
#define HQ_LAD_FRESH(t, v) do { if (!(v)->env && !(v)->env_out) HQ_LAD_OF(t)->v[(uint32_t)((v) - (t)->v) % NVOICE].on = 0; } while (0)
#define HQ_LAD_RENDER(t, v, n, m, i1, i2, i3, pw, cut, k, comp, drv) \
    vmod_t hq_m = *(m); \
    const uint32_t hq_inc[3] = {(i1), (i2), (i3)}; \
    if (hq_lad_render((t), (v), (n), &hq_m, hq_inc, (pw), (cut), (k), (comp), (drv))) \
        return; \
    (m) = &hq_m
#define HQ_LAD_PRE(t, n) hq_lad_pre((t), (n))
#define HQ_LAD_POST(t, out, n, nr) ((nr) = hq_lad_post((t), (out), (n), (nr)))
#else
#define HQ_LAD_FRESH(t, v) ((void)0)
#define HQ_LAD_RENDER(t, v, n, m, i1, i2, i3, pw, cut, k, comp, drv) ((void)0)
#define HQ_LAD_PRE(t, n) ((void)0)
#define HQ_LAD_POST(t, out, n, nr) ((void)0)
#endif
