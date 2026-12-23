/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* J-MINI in HQ (lnp_hq.h, hq_ladder.c): what its shared engine and voice.c call. Before je_mini.c; LNP_HQ 0: nothing */
#if LNP_HQ
static int hq_lad_voice(track_t *t, voice_t *v, uint32_t n, vmod_t *m, const uint32_t w[3], const uint32_t inc[3],
                        uint32_t pw, const int32_t c[2], const int32_t k[2], const int32_t l2[2], const int32_t l3[2],
                        int32_t drv);
/* mini_render's block, its values ready: the finer loop in its place, or both in a fade (m: the original's share) */
#define MINI_FINE(t, v, n, m, w1, w2, w3, i1, i2, i3, pw, c0, c1, k0, k1, l20, l21, l30, l31, drv) \
    vmod_t hq_m = *(m); \
    { \
        const uint32_t hq_w[3] = {(w1), (w2), (w3)}, hq_i[3] = {(i1), (i2), (i3)}; \
        const int32_t hq_c[2] = {(c0), (c1)}, hq_k[2] = {(k0), (k1)}, hq_l2[2] = {(l20), (l21)}, hq_l3[2] = {(l30), (l31)}; \
        if (hq_lad_voice((t), (v), (n), &hq_m, hq_w, hq_i, (pw), hq_c, hq_k, hq_l2, hq_l3, (drv))) \
            return; \
    } \
    (m) = &hq_m
#define HQ_LAD_PRE(t, n) hq_lad_pre((t), (n))
#define HQ_LAD_POST(t, out, n, nr) ((nr) = hq_lad_post((t), (out), (n), (nr)))
#else
#define HQ_LAD_PRE(t, n) ((void)0)
#define HQ_LAD_POST(t, out, n, nr) ((void)0)
#endif
