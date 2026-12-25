/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* The 4-pole ladder of the engines that are LIVEnPERF's own (ACID, LA, SUPERSAW, WAVE), its feedback a sample late, held
 * under where it sings (lad_k). LADDER and POLYMOD came from here; since 2.6 theirs is the shared engines' (shared/engines). */
static inline int32_t ladder_osc(uint32_t w, uint32_t ph, uint32_t inc, uint32_t pw)
{
    switch (w) {
    case 1:
        return osc_tri(ph);
    case 2:
        return osc_pulse(ph, inc, 0x80000000u);
    case 3:
        return osc_pulse(ph, inc, pw);
    default:
        return osc_saw(ph, inc);
    }
}

/* (1.1) the ladder for the other classic engines (POLYMOD, DCO, ACID), LADDER too: a stage's coefficient for a cutoff
 * (0..127 << 8: g / (1 + g), Q16, from SVF_G's tan) and one TPT one-pole stage of it */
static inline int32_t lad_gk(int32_t cut)
{
    int32_t ci, g;
    cut = clamp(cut, 0, 127 << 8);
    ci = cut >> 8;
    g = SVF_G[ci];
    if (ci < 127)
        g += ((SVF_G[ci + 1] - g) * (cut & 255)) >> 8;
    return (int32_t)(((uint32_t)g << 16) / (uint32_t)(4096 + g));
}
/* the feedback (Q12) the ladder bears before it sings: its loop is a sample late, so less and less as the cutoff opens (gk
 * in steps of 1/16; 4.0 closed, 1.0 open), 5 % under (2.4, ACID's; 2.5, QA: LADDER's and the other four's: MINI LEAD from
 * CUT 86, PROG LEAD 94, SWEEP PAD 102 whistled at 11 kHz at full level). k, held under it, once a block */
static const int16_t LAD_KM[17] = {
    15565, 13775, 12296, 11051, 9961, 9028, 8249, 7549, 6926,
    6382, 5876, 5448, 5097, 4747, 4436, 4164, 3891};
static inline int32_t lad_k(int32_t k, int32_t gk)
{
    int32_t a = gk >> 12, km = LAD_KM[a] + (((LAD_KM[a + 1] - LAD_KM[a]) * (gk & 4095)) >> 12);
    return k < km ? k : km;
}

static inline int32_t lad_tpt(int32_t x, int32_t *s, int32_t gk)
{
    int32_t v = mulq16(x - *s, (uint32_t)gk), y = v + *s;
    *s = y + v;
    return y;
}
/* the four stages with the output fed back by k (Q12) through a saturating input stage; st[0..3] the stages,
 * st[4] the last output */
static inline int32_t lad4(int32_t x, int32_t *st, int32_t gk, int32_t k)
{
    int32_t y = softclip(x - ((k * st[4]) >> 12));
    y = lad_tpt(y, &st[0], gk);
    y = lad_tpt(y, &st[1], gk);
    y = lad_tpt(y, &st[2], gk);
    y = lad_tpt(y, &st[3], gk);
    st[4] = y;
    return y;
}
