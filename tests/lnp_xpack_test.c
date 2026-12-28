/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: an engine's own values packed in a USER record (firmware/src/lnp_xpack.h, upreset.c).
 *   the list fits the record's 120 bits, no value listed twice, each value's range fits its bits;
 *   every listed value at each end of its range, one at a time and all at once, and 20000 sounds at random: stored and
 *   read, every value of the sound the same; the 15 places read at their defaults;
 *   the layout itself, bit by bit, against the spec's words (the editor reads the same table);
 *   records as 2.6 stored them (tests/lnp_xpack_r26.h, made with 2.6's own code): the values 2.6 read, the new ones at
 *   their defaults; stored again: packed, and the same sound;
 *   J-CZ1's of 2.6.2 (tests/lnp_xpack_cz26.h; QA CZ26-1): there P_X12 .. 15 lay in P_X4 .. 7's places, unused then: every
 *   value as 2.6 read it, P_X4 .. 7 at their defaults (a sound of before), and stored again the same;
 *   a damaged packed record (any bits): every value in its range; a packed mark without 2.6's, or on an engine with no
 *   list: not garbage (not shown; the engine's defaults).
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/lnp_xpack_test.c -lm */
#include "editor_host.c"
#include "lnp_xpack_r26.h"
#include "lnp_xpack_cz26.h"
static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("xpack: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
static uint32_t rs = 27001u;
static uint32_t rnd(uint32_t n) { return ((rs = rs * 1664525u + 1013904223u) >> 12) % n; }
#define E ENGI_POLYMOD
static const uint8_t AT[15] = {P_ROOT, P_SCALE, P_QUANT, P_SLEN, P_SDIV, P_SSWING, P_SGATE, P_CHORD, P_TFLT, P_STRUM,
                               P_VLEAD, P_MUTE, P_LEVEL, P_PAN, P_FTYPE};   /* (the spec's words, not upreset.c's table) */
static int kept(uint32_t i)
{
    uint32_t k;
    for (k = 0; k < 15u; k++)
        if (AT[k] == i)
            return 1;
    return 0;
}
/* (a line with LNP_XPK_OVER: the other value counts only over a 127, and is kept only there: under it, 0) */
static void norm(int16_t *v)
{
    const int8_t *k;
    for (k = ENGINES[E]->xpk; k[0] >= 0; k += 3)
        if (LNP_XPK_ISOVER(k[2]) && v[P_X0 + k[0]] != 127)
            v[P_X0 + k[2] + 128] = 0;
}
static int32_t held(const int16_t *v, const int8_t *k)  /* the number a line's bits hold, by the spec */
{
    return LNP_XPK_ISOVER(k[2]) ? v[P_X0 + k[0]] + v[P_X0 + k[2] + 128] : v[P_X0 + k[0]] - k[2];
}
static void rand_sound(int16_t *v, int mode)            /* mode 0 random, 1 every value at its least, 2 at its most */
{
    uint32_t j;
    for (j = 0; j < P_NALL; j++) {
        const param_desc_t *d = up_desc(E, j);
        v[j] = (int16_t)(mode == 1 ? d->min : mode == 2 ? d->max : d->min + (int32_t)rnd((uint32_t)(d->max - d->min + 1)));
    }
    norm(v);
}
static uint32_t diff(const int16_t *v, const int16_t *r, const int16_t *def)   /* a sound's values, and the places */
{
    uint32_t j, bad = 0;
    for (j = 0; j < P_NALL; j++)
        bad += kept(j) ? r[j] != def[j] : j >= P_COUNT && j < P_X0 ? 0u : r[j] != v[j];
    return bad;
}
static uint32_t trip(const int16_t *v)
{
    int16_t r[P_NALL], def[P_NALL], e[P_NALL];
    up_crec_t c;
    up_defs(E, def);
    up_pack(&c, E, "TEST", v, 3);
    up_cvalues(&c, r);
    memcpy(e, v, sizeof e);                             /* (after 2.7: read, a sound is never POLY MOD's kind of before, */
    pro_sw_new(e);                                      /* upreset.c: the same sound as the original's kind) */
    return diff(e, r, def) + (c.kind != (3u | 0xC0u)) + !up_cvalid(&c);
}
static void list(void)
{
    const int8_t *k = ENGINES[E]->xpk;
    uint32_t bits = 0, seen = 0, bad = 0, n = 0;
    CHK(k != 0, "J-PRO has a list");
    for (; k && k[0] >= 0; k += 3, n++) {
        const param_desc_t *d = up_desc(E, P_X0 + (uint32_t)k[0]);
        bad += (seen >> k[0]) & 1u;
        seen |= 1u << k[0];
        if (LNP_XPK_ISOVER(k[2])) {                     /* (the value's 0 .. 127 and the other's most over it, in the bits) */
            const param_desc_t *o = up_desc(E, P_X0 + (uint32_t)(k[2] + 128));
            bad += (seen >> (k[2] + 128)) & 1u;
            seen |= 1u << (k[2] + 128);
            bad += d->label[0] == '-' || o->label[0] == '-' || d->min != 0 || d->max != 127 || o->min != 0 || 127 + o->max > (1 << k[1]) - 1;
        } else
        bad += d->label[0] == '-' || d->min != k[2] || d->max - d->min > (1 << k[1]) - 1;
        bits += (uint32_t)k[1];
    }
    CHK(!bad && bits <= 120u, "%u values, %u of 120 bits (%u free), each once, its range in its bits (%u wrong)", (unsigned)n,
        (unsigned)bits, (unsigned)(120u - bits), (unsigned)bad);
    for (n = 0, bad = 0; n < NPX; n++)                  /* every value the engine has is listed: none is lost */
        bad += up_desc(E, P_X0 + n)->label[0] != '-' && !((seen >> n) & 1u);
    CHK(!bad, "every value the engine names is in the list (%u not)", (unsigned)bad);
}
static void ends(void)
{
    const int8_t *k;
    int16_t v[P_NALL];
    uint32_t bad = 0, i;
    up_defs(E, v);
    bad += trip(v);
    for (k = ENGINES[E]->xpk; k[0] >= 0; k += 3)
        for (i = 0; i < 2u; i++) {
            const param_desc_t *d = up_desc(E, P_X0 + (uint32_t)k[0]);
            up_defs(E, v);
            v[P_X0 + k[0]] = (int16_t)(i ? d->max : d->min);
            bad += trip(v);
            if (LNP_XPK_ISOVER(k[2]) && i) {            /* .. and the other at its most over it, and one step over it */
                v[P_X0 + k[2] + 128] = up_desc(E, P_X0 + (uint32_t)(k[2] + 128))->max, bad += trip(v);
                v[P_X0 + k[2] + 128] = 1, bad += trip(v);
            }
        }
    CHK(!bad, "each value at each end, the rest at their defaults: %u values changed", (unsigned)bad);
    rand_sound(v, 1), bad = trip(v);
    rand_sound(v, 2), bad += trip(v);
    CHK(!bad, "all at their least, all at their most: %u values changed", (unsigned)bad);
    for (i = 0, bad = 0; i < 20000u; i++) {
        rand_sound(v, 0);
        bad += trip(v);
    }
    CHK(!bad, "20000 sounds at random stored and read: %u values changed", (unsigned)bad);
}
/* a value over 127's other, under a value that is not at 127: not kept (it does nothing there), read back 0 */
static void over(void)
{
    const int8_t *k;
    uint32_t n = 0, bad = 0;
    for (k = ENGINES[E]->xpk; k[0] >= 0; k += 3)
        if (LNP_XPK_ISOVER(k[2])) {
            int16_t v[P_NALL], r[P_NALL];
            up_crec_t c;
            up_defs(E, v);
            v[P_X0 + k[0]] = 126, v[P_X0 + k[2] + 128] = 5;
            up_pack(&c, E, "TEST", v, 3);
            up_cvalues(&c, r);
            bad += r[P_X0 + k[0]] != 126 || r[P_X0 + k[2] + 128] != 0;
            n++;
        }
    CHK(n == 1u && !bad, "%u value past its 127 in another: under 127 the other reads 0 (%u wrong)", (unsigned)n, (unsigned)bad);
}
static void layout(void)                                /* by the spec: value - min, LSB first, no gaps, over the 15 places */
{
    uint32_t i, bad = 0;
    for (i = 0; i < 2000u; i++) {
        const int8_t *k;
        int16_t v[P_NALL];
        up_crec_t c;
        uint8_t want[15] = {0};
        uint32_t at = 0, b, j;
        rand_sound(v, 0);
        up_pack(&c, E, "TEST", v, 1);
        for (k = ENGINES[E]->xpk; k[0] >= 0; k += 3)
            for (b = 0; b < (uint32_t)k[1]; b++, at++)
                if (((uint32_t)held(v, k) >> b) & 1u)
                    want[at >> 3] |= (uint8_t)(1u << (at & 7u));
        for (j = 0; j < 15u; j++)
            bad += (uint8_t)c.p[AT[j]] != want[j];
    }
    CHK(!bad, "the bits where the spec says, 2000 sounds: %u bytes differ", (unsigned)bad);
}
static void from26(void)
{
    uint32_t i, j, bad = 0, badx = 0, again = 0, inv = 0;
    int16_t def[P_NALL];
    up_defs(E, def);
    _Static_assert(sizeof R26[0] == sizeof(up_crec_t), "the record's size");
    for (i = 0; i < R26_N; i++) {
        int16_t r[P_NALL], r2[P_NALL];
        up_crec_t c, c2;
        memcpy(&c, R26[i], sizeof c);
        inv += !up_cvalid(&c) || up_eng(&c) != E || (c.kind & 0xC0u) != 0x80u;
        up_cvalues(&c, r);
        int16_t e[P_NALL];
        memset(e, 0, sizeof e);
        for (j = 0; j < P_X0 + 12u; j++)
            e[j] = V26[i][j];
        pro_sw_new(e);                                  /* (after 2.7: .. as the original's kind) */
        for (j = 0; j < P_NALL; j++)                    /* what 2.6 read: all but the values 2.6 had not */
            if (j < P_X0 + 12u && !(j >= P_X0 + 2u && j < P_X0 + 8u))
                bad += r[j] != e[j];
        for (j = 2; j < NPX; j++)
            if (j < 8u || j >= 12u)                     /* (after 2.7: but POLY MOD's two, the original's kind) */
                badx += r[P_X0 + j] != (j == 5u || j == 6u ? e[P_X0 + j] : def[P_X0 + j]);
        up_pack(&c2, E, "AGAIN", r, 1);                 /* stored by 2.7: packed, the same sound */
        up_cvalues(&c2, r2);
        again += (c2.kind & 0xC0u) != 0xC0u || diff(r, r2, def) != 0;   /* (the places: LEVEL, PAN, TYPE no more the record's) */
    }
    CHK(!inv, "%u records of 2.6: valid, J-PRO's, with 2.6's mark alone (%u not)", (unsigned)R26_N, (unsigned)inv);
    CHK(!bad, ".. read: the values 2.6 read (%u differ)", (unsigned)bad);
    CHK(!badx && def[P_X0 + 12] == 0, ".. the values 2.6 had not: at their defaults, every one 0 (A full: kept as 127 - level) (%u not)", (unsigned)badx);
    CHK(!again, ".. stored again: packed, the same sound (%u not)", (unsigned)again);
}
static void cz26(void)
{
    uint32_t i, j, inv = 0, bad = 0, badx = 0, again = 0;
    int16_t def[P_NALL], r[P_NALL], r2[P_NALL];
    up_defs(ENGI_PHASE, def);
    _Static_assert(P_NALL == 97, "the values' ids are 2.6's");
    for (i = 0; i < CZ26_N; i++) {
        up_crec_t c, c2;
        memcpy(&c, CZ26[i], sizeof c);
        inv += !up_cvalid(&c) || up_eng(&c) != ENGI_PHASE || (c.kind & 0xC0u) != 0x80u;
        up_cvalues(&c, r);
        for (j = 0; j < P_NALL; j++)
            bad += r[j] != CZV26[i][j];
        for (j = 4; j < 8u; j++)
            badx += r[P_X0 + j] != 0 || def[P_X0 + j] != 0;
        up_pack(&c2, ENGI_PHASE, "AGAIN", r, 1);
        up_cvalues(&c2, r2);
        for (j = 0; j < P_NALL; j++)
            again += !kept(j) && !(j >= P_COUNT && j < P_X0) && r2[j] != r[j];
        again += (c2.kind & 0xC0u) != 0xC0u;
    }
    CHK(!inv, "%u records of 2.6.2: valid, J-CZ1's, with 2.6's mark alone (%u not)", (unsigned)CZ26_N, (unsigned)inv);
    CHK(!bad, ".. read: every value as 2.6.2 read it (%u differ)", (unsigned)bad);
    CHK(!badx, ".. P_X4 .. 7, that 2.6 had not: 0, a sound of before (%u not)", (unsigned)badx);
    CHK(!again, ".. stored again: packed, the same sound (%u not)", (unsigned)again);
}
static void damaged(void)
{
    uint32_t i, j, bad = 0, shown = 0, plain = 0;
    int16_t v[P_NALL], r[P_NALL], def[P_NALL];
    up_crec_t c;
    for (i = 0; i < 20000u; i++) {                      /* any bits in the 15 places (and now and then anywhere in p) */
        rand_sound(v, 0);
        up_pack(&c, E, "TEST", v, 1);
        for (j = 0; j < 15u; j++)
            c.p[AT[j]] = (int8_t)rnd(256);
        if (i & 1u)
            for (j = 0; j < 8u; j++)
                c.p[rnd(sizeof c.p)] = (int8_t)rnd(256);
        up_cvalues(&c, r);
        for (j = 0; j < P_NALL; j++)
            bad += r[j] < up_desc(E, j)->min || r[j] > up_desc(E, j)->max;
    }
    CHK(!bad, "20000 damaged packed records: every value in its range (%u out)", (unsigned)bad);
    rand_sound(v, 0);
    up_pack(&c, E, "TEST", v, 1);
    c.kind = (uint8_t)(c.kind & ~0x80u);                /* the packed mark alone: no record of any version */
    shown += up_cvalid(&c);
    c.kind = 1u | 0x20u;                                /* a mark nobody knows */
    shown += up_cvalid(&c);
    CHK(!shown, "a packed mark without 2.6's, an unknown mark: not a sound to show (%u shown)", (unsigned)shown);
    for (i = 0; i < NENGINES; i++) {                    /* a packed mark on an engine with no list: its defaults */
        const engine_t *en = ENGINES[i];
        if (!eng_live(i) || en->xpk || !en->xedit)
            continue;
        up_defs(i, def), up_defs(i, v);
        up_pack(&c, i, "TEST", v, 1);
        for (j = 0; j < 15u; j++)
            c.p[AT[j]] = (int8_t)rnd(256);
        c.kind |= 0x40u;
        up_cvalues(&c, r);
        for (j = 0; j < NPX; j++)
            plain += i != ENGI_FM6 && r[P_X0 + j] != def[P_X0 + j];
        for (j = 0; j < P_NALL; j++)
            plain += r[j] < up_desc(i, j)->min || r[j] > up_desc(i, j)->max;
    }
    CHK(!plain, "the packed mark on an engine without a list: its own values at their defaults (%u not)", (unsigned)plain);
}
int main(void)
{
    list();
    ends();
    over();
    layout();
    from26();
    cz26();
    damaged();
    printf(fails ? "xpack: %d FAILED\n" : "xpack: passed\n", fails);
    return fails != 0;
}
