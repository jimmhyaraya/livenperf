/* SPDX-License-Identifier: GPL-3.0-only */
/* Shared panels: J-PRO's switches, as groups: the original's switches that stand side by side (POLY-MOD's three
 * destinations, the LFO's three shapes, an oscillator's waves) read and set together, bit 0 the first. One place for
 * what each switch means in je_pro.c's values, a sound of before included (POLY MOD by its routes, no WHEEL-MOD, the
 * LFO's one WAVE): such a sound shows what it has in these words and plays as it did; the first switch set makes it the
 * original's kind (pro_sw_new, pro_sw_wm). Nothing here but a sound's values, p: no screen, no pad, no store.
 * (From the J Edition's yei_panels_five.c, its pads' logic, 24-Dec; LIVEnPERF 2.7 turns a group with one knob.)
 * Included after je_pro.c, PRO_MORE's values defined. The firmware gives:
 *   PRO_SW_WMON(p)   WHEEL-MOD on in PRO_WM, and PRO_SW_WM0: PRO_WM with it on and no destination (its three low
 *                    bits: FREQ, PW, FILTER)
 *   PRO_SW_TRK       the place of the filter's KEYBOARD; PRO_SW_TRK_ON, PRO_SW_TRK_OFF its two ends (any other
 *                    value: a sound of before, between the two)
 *   PRO_SW_ONNEW(p)  optional: what else the firmware does to a sound of before as it becomes the original's kind
 * What that change cannot keep: the route ALL (the envelope to A's pitch, B to A's pitch and to the filter) becomes
 * FREQ A + FILTER from both sources, the original's way: the envelope reaches the filter too */
enum { PRO_SW_PMDST, PRO_SW_LFO, PRO_SW_WMFREQ, PRO_SW_WMREST, PRO_SW_WAVA, PRO_SW_SYNC, PRO_SW_WAVB, PRO_SW_BMODE,
       PRO_SW_FKBD, PRO_SW_REL, PRO_SW_N };

/* POLY MOD as the original has it; a sound of before: its route into the destinations and the two amounts, once */
static uint32_t pro_sw_dst(const int16_t *p)        /* bit 0 FREQ A, 1 PW A, 2 FILTER */
{
    static const uint8_t R[6] = {1, 1, 2, 2, 4, 5};   /* PRO_R_EA BA EPW BPW BFL ALL */
    return p[PRO_PMDST] ? (uint32_t)p[PRO_PMDST] & 7u : p[PRO_PMOD] ? R[(uint32_t)p[PRO_ROUT] % 6u] : 0u;
}
static void pro_sw_new(int16_t *p)
{
    int32_t rt = p[PRO_ROUT], amt = p[PRO_PMOD], d = (int32_t)pro_sw_dst(p);
    if (p[PRO_PMDST])
        return;
    p[PRO_PMB] = (int16_t)(rt == PRO_R_EA || rt == PRO_R_EPW ? 0 : amt);
    if (rt == PRO_R_BA || rt == PRO_R_BPW || rt == PRO_R_BFL)
        p[PRO_PMOD] = 0;
    p[PRO_PMDST] = (int16_t)(d | 8);
#ifdef PRO_SW_ONNEW
    PRO_SW_ONNEW(p);
#endif
}
/* B's KEYBOARD switch (je_pro.c: PRO_FRQA's bit 6, the other way in LO FREQ, so a sound of before is as it was) */
static uint32_t pro_sw_bkbd(const int16_t *p)
{
    return (p[PRO_WAVB] & 3) == 3 ? (p[PRO_FRQA] & 64) != 0 : !(p[PRO_FRQA] & 64);
}
/* the waves lit: A's bit 0 SAW, 1 PULSE; B's bit 0 SAW, 1 TRI, 2 PULSE (LO FREQ apart) */
static uint32_t pro_sw_wa(const int16_t *p)
{
    return p[PRO_PMDST] & 16 ? 0u : p[PRO_WMORE] & 1 ? 3u : p[PRO_WAVA] & 1 ? 2u : 1u;
}
static uint32_t pro_sw_wb(const int16_t *p)
{
    uint32_t w = (uint32_t)p[PRO_WMORE] >> 1 & 7u;
    if (p[PRO_PMDST] & 32)
        return 0;
    return (p[PRO_WAVB] & 3) == 3 ? w : w | 1u << (p[PRO_WAVB] & 3);
}
static void pro_sw_set_wb(int16_t *p, uint32_t w, int low)
{
    pro_sw_new(p);
    p[PRO_WMORE] = (int16_t)((p[PRO_WMORE] & ~14) | (int32_t)(w << 1));
    p[PRO_PMDST] = (int16_t)((p[PRO_PMDST] & ~32) | (w ? 0 : 32));
    p[PRO_WAVB] = (int16_t)(low ? 3 : w & 1u ? 0 : w & 2u ? 1 : w & 4u ? 2 : 0);
}
/* the LFO's shapes lit, bits 0 SAW 1 TRI 2 SQUARE: the switches' (PRO_LFS 48 ..), else the one of the sound's LFO >
 * WAVE (a sound of before; its SINE or S&H: none of the three, and it goes on sounding until one is set) */
static uint32_t pro_sw_lfo(const int16_t *p)
{
    if ((p[PRO_LFS] & 0x70) == 0x30)
        return (uint32_t)p[PRO_LFS] & 7u;
    return p[P_LWAVE] == 2 ? 1u : p[P_LWAVE] == 1 ? 2u : p[P_LWAVE] == 3 ? 4u : 0u;
}
static int32_t pro_sw_lfs(const int16_t *p) { return (p[PRO_LFS] & 0x50) == 0x10 ? p[PRO_LFS] : 16; }
#ifndef JE_NO_WHEEL                      /* (a keyboard with no wheel: no group of WHEEL-MOD's, je_pro_panel.h) */
/* WHEEL-MOD: a sound of before has none; the first switch of its own gives it the original's, the LFO's depths the
 * wheel's from there on. Its five: bits 0 FREQ A, 1 FREQ B, 2 PW A, 3 PW B, 4 FILTER */
static void pro_sw_wm(int16_t *p)
{
    if (PRO_SW_WMON(p))
        return;
    p[PRO_WM] = PRO_SW_WM0;
    p[P_LD_PIT] = 6, p[P_LD_SHP] = 40, p[P_LD_FLT] = 30;
    p[PRO_WMORE] = (int16_t)(p[PRO_WMORE] & ~112);
}
static uint32_t pro_sw_wmd(const int16_t *p)
{
    int32_t w = p[PRO_WM], m = p[PRO_WMORE];
    uint32_t d = 0;
    if (!PRO_SW_WMON(p))
        return 0;
    if (w & 1)
        d |= m & 64 ? 1u : m & 32 ? 2u : 3u;
    if (w & 2)
        d |= ((p[PRO_LFS] & 0x58) == 0x18 ? 0u : 4u) | (m & 16 ? 8u : 0u);
    return d | (w & 4 ? 16u : 0u);
}
static void pro_sw_set_wmd(int16_t *p, uint32_t d)
{
    pro_sw_wm(p);
    p[PRO_WM] = (int16_t)(PRO_SW_WM0 | (d & 3u ? 1 : 0) | (d & 12u ? 2 : 0) | (d & 16u ? 4 : 0));
    p[PRO_WMORE] = (int16_t)((p[PRO_WMORE] & ~112) | ((d & 3u) == 1u ? 64 : (d & 3u) == 2u ? 32 : 0) | (d & 8u ? 16 : 0));
    p[PRO_LFS] = (int16_t)((pro_sw_lfs(p) & ~8) | ((d & 12u) == 8u ? 8 : 0));
}
#endif
/* the RELEASE switch off: the amplifier's and the filter envelope's RELEASE short, the knobs' values kept. The Yei
 * Edition's mark is PRO_PMDST's bit 6 (with its bit 3); a host that keeps it elsewhere defines the two */
#ifndef PRO_SW_RELOFF
#define PRO_SW_RELOFF(p) (((p)[PRO_PMDST] & 72) == 72)
#define PRO_SW_RELSET(p, off) (pro_sw_new(p), (p)[PRO_PMDST] = (int16_t)(((p)[PRO_PMDST] & ~64) | ((off) ? 64 : 0)))
#endif
/* group g: the switches lit. old: a sound of before with what none of the group's switches says (the LFO's SINE or
 * S&H, the filter's KEYBOARD half way): that word, to show in their place until the group is set; else 0 */
static uint32_t pro_sw_get(const int16_t *p, uint32_t g, const char **old)
{
    *old = 0;
    switch (g) {
    case PRO_SW_PMDST: return pro_sw_dst(p);
    case PRO_SW_LFO:
        if ((p[PRO_LFS] & 0x70) != 0x30 && (p[P_LWAVE] < 1 || p[P_LWAVE] > 3))
            *old = p[P_LWAVE] ? "S&H" : "SINE";
        return pro_sw_lfo(p);
#ifndef JE_NO_WHEEL
    case PRO_SW_WMFREQ: return pro_sw_wmd(p) & 3u;
    case PRO_SW_WMREST: return pro_sw_wmd(p) >> 2;
#endif
    case PRO_SW_WAVA: return pro_sw_wa(p);
    case PRO_SW_SYNC: return (p[PRO_WAVA] & 2) != 0;
    case PRO_SW_WAVB: return pro_sw_wb(p);
    case PRO_SW_BMODE: return ((p[PRO_WAVB] & 3) == 3) | pro_sw_bkbd(p) << 1;
    case PRO_SW_FKBD:
        if (p[PRO_SW_TRK] != PRO_SW_TRK_ON && p[PRO_SW_TRK] != PRO_SW_TRK_OFF)
            *old = "1/2";
        return p[PRO_SW_TRK] == PRO_SW_TRK_ON;
    case PRO_SW_REL: return !PRO_SW_RELOFF(p);
    default: return 0;
    }
}
/* group g set to m, each of its switches as its bit says */
static void pro_sw_set(int16_t *p, uint32_t g, uint32_t m)
{
    switch (g) {
    case PRO_SW_PMDST:
        pro_sw_new(p);
        p[PRO_PMDST] = (int16_t)((p[PRO_PMDST] & ~7) | (int32_t)(m & 7u));
        break;
    case PRO_SW_LFO:                                /* each on / off, their sum (none: no LFO) */
        p[PRO_LFS] = (int16_t)((pro_sw_lfs(p) & 0x18) | 0x20 | (int32_t)(m & 7u));
        break;
#ifndef JE_NO_WHEEL
    case PRO_SW_WMFREQ: pro_sw_set_wmd(p, (pro_sw_wmd(p) & ~3u) | (m & 3u)); break;
    case PRO_SW_WMREST: pro_sw_set_wmd(p, (pro_sw_wmd(p) & 3u) | (m & 7u) << 2); break;
#endif
    case PRO_SW_WAVA:
        m &= 3u;
        pro_sw_new(p);
        p[PRO_WMORE] = (int16_t)((p[PRO_WMORE] & ~1) | (m == 3u));
        p[PRO_PMDST] = (int16_t)((p[PRO_PMDST] & ~16) | (m ? 0 : 16));
        p[PRO_WAVA] = (int16_t)((p[PRO_WAVA] & 2) | (m == 2u));
        break;
    case PRO_SW_SYNC: p[PRO_WAVA] = (int16_t)((p[PRO_WAVA] & 1) | (m & 1u ? 2 : 0)); break;
    case PRO_SW_WAVB: pro_sw_set_wb(p, m & 7u, (p[PRO_WAVB] & 3) == 3); break;
    case PRO_SW_BMODE:                              /* LO FREQ on / off, B's waves kept; B's KEYBOARD as m says (the */
        if (((p[PRO_WAVB] & 3) == 3) != (m & 1u))   /* bit is the other way in LO FREQ) */
            pro_sw_set_wb(p, pro_sw_wb(p), (int)(m & 1u));
        if (pro_sw_bkbd(p) != (m >> 1 & 1u))
            p[PRO_FRQA] = (int16_t)(p[PRO_FRQA] ^ 64);
        break;
    case PRO_SW_FKBD: p[PRO_SW_TRK] = (int16_t)(m & 1u ? PRO_SW_TRK_ON : PRO_SW_TRK_OFF); break;
    case PRO_SW_REL: PRO_SW_RELSET(p, !(m & 1u)); break;
    default: break;
    }
}
