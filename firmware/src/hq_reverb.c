/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The reverb in HQ (lnp_hq.h): stagedsp's 16 lines instead of fx.c's four, with fx.c's SIZE and DARK turned into the
 * seconds they give there, so a sound keeps the length of its reverb. The switch moves what goes IN, over a block: the
 * tail already in the air dies in the reverb it was born in. */
#if LNP_HQ
#define HQ_REV_LREF 2167.0f                             /* fx.c's lines' mean length, samples */
#define HQ_REV_F 4000.0f                                /* DARK is matched here */
#ifndef HQ_REV_DARK
#define HQ_REV_DARK 0.9f                                /* the highs' time against the original's */
#endif
#ifndef HQ_REV_LVL
#define HQ_REV_LVL 0.54f
#endif
static sds_reverb hq_rev;
static uint8_t hq_rev_up, hq_rev_w;                     /* made ready; 1: the input goes to HQ */
static uint32_t hq_rev_q;                               /* samples the original's lines have been quiet */
static int32_t hq_rev_none[CTL];

/* before fx_buses: what the original's reverb gets of rev_in (all of it, or none) */
static const int32_t *hq_rev_in(const int32_t *in, float *hq, uint32_t n)
{
    static int32_t part[CTL];
    uint32_t to = hq_want(HQB_REVERB) ? 1u : 0u, i;
    if (!to && !hq_rev_w) {                             /* the original, at rest: nothing to split */
        for (i = 0; hq_rev_up && i < n; i++)
            hq[i] = 0.0f;                               /* (HQ's tail rings out) */
        return in;
    }
    for (i = 0; i < n; i++) {
        float x = (float)clamp(in[i], -165000, 165000);   /* (hq: +-1 a full mix, as stagedsp has it) */
        hq[i] = to == hq_rev_w ? (to ? x : 0.0f) : x * (float)(to ? i + 1u : n - 1u - i) / (float)n;
        part[i] = (int32_t)(x - hq[i]), hq[i] *= 1.0f / 32768.0f;
    }
    i = to == hq_rev_w;
    hq_rev_w = (uint8_t)to;
    return !i ? part : to ? hq_rev_none : in;
}

static void hq_rev_out(const float *hq, int32_t *wl, int32_t *wr, uint32_t n)
{
    float l[CTL], r[CTL];
    uint32_t i;
    int32_t pk = 0;
    if (!hq_rev_up) {
        if (!hq_rev_w)
            return;
        hq_rev_up = 1;
        sds_reverb_reset(&hq_rev);
    }
    if (hq_rev_w && hq_rev_q < FS) {                    /* the original's tail: gone, its lines cleared (they stop at a
                                                         * remainder of a few LSB, never at 0) */
        for (i = 0; i < n; i++) {
            int32_t a = rev_l[i] < 0 ? -rev_l[i] : rev_l[i], b = rev_r[i] < 0 ? -rev_r[i] : rev_r[i];
            pk = a > pk ? a : pk, pk = b > pk ? b : pk;
        }
        hq_rev_q = pk > 24 ? 0u : hq_rev_q + n;
        if (hq_rev_q >= FS && !rev_frz) {
            memset(rev_line, 0, sizeof rev_line), memset(rev_ap, 0, sizeof rev_ap);
            memset(fx.line_lp, 0, sizeof fx.line_lp);
        }
    } else if (!hq_rev_w)
        hq_rev_q = 0;
    {
        static int32_t sz = -1, dk = -1;
        static sds_reverb_par p;
        if (sz != song.g[G_RSIZE] || dk != song.g[G_RDAMP]) {   /* a pass of a line there: gain g, low-pass k */
            float g, k, q, m, c = 0.8419f;              /* cos(2 pi HQ_REV_F / FS) */
            sz = song.g[G_RSIZE], dk = song.g[G_RDAMP];
            g = (float)(17000 + sz * 104) / 32768.0f, k = (float)(32767 - dk * 200) / 32768.0f, q = 1.0f - k;
            m = g * g * k * k / (1.0f + q * q - 2.0f * q * c);   /* squared */
            p.fs = (float)FS, p.f_hi = HQ_REV_F;
            p.t_lo = -9.96578428f * HQ_REV_LREF / (float)FS / sds_log2(g);
            p.t_hi = -2.0f * 9.96578428f * HQ_REV_LREF / (float)FS / sds_log2(m) * HQ_REV_DARK;
        }
        if (rev_frz && !p.hold)                         /* (punch_freeze_feed: the lines at half, the mix has the rest) */
            sds_reverb_scale(&hq_rev, 0.5f);
        p.hold = rev_frz;
        sds_reverb_run(&hq_rev, &p, hq, l, r, n);
    }
    for (i = 0; i < n; i++) {
        int32_t a = (int32_t)(l[i] * (32768.0f * HQ_REV_LVL)), b = (int32_t)(r[i] * (32768.0f * HQ_REV_LVL));
        wl[i] += a, wr[i] += b;
        rev_l[i] += a, rev_r[i] += b;                   /* (FREEZE plays these) */
    }
}
#endif
