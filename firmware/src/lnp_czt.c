/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.7: the envelopes edited of J-CZ1's complete tones, kept. A USER record (90 B) has no room for a tone's six
 * envelopes: 96 RATEs and LEVELs, six SUSTAIN and END points, 89 B. They go in the places of the last USER bank, which is
 * no sound's any more (UP_SLOTS): the object, its size and its backup id as they were. A place: CZT_USED, then the 96
 * values of 7 bits and the 12 of 3, the lowest bit first. The sound's record names it: TREF, 41 .. 82.
 * Whose it is: nobody keeps a count. A place is taken while a USER record or a part names it, or a sound stored there by a
 * version before is in it (never written over); a sound erased or stored anew leaves its own free. Two sounds with the same
 * envelopes share one. Included by upreset.c */
#define CZT_USED 0xC5u                           /* (not UP_USED: an empty slot for a version before, and for the editor) */
_Static_assert(CZ_T_STORE + UP_PER_BANK <= (uint32_t)CZ_T_LIVE && sizeof(up_crec_t) == 1u + 89u && 8u * 89u >= 96u * 7u + 12u * 3u,
               "a tone's envelopes in a USER record's place");
/* value n of the 108 in b: v < 0 read, else set */
UI_SMALL static uint32_t czt_val(uint8_t *b, uint32_t n, int32_t v)
{
    uint32_t w = n < 96u ? 7u : 3u, at = n < 96u ? n * 7u : 672u + (n - 96u) * 3u, r = 0, i;
    for (i = 0; i < w; i++, at++) {
        if (v >= 0 && ((uint32_t)v >> i & 1u))
            b[at >> 3] |= (uint8_t)(1u << (at & 7u));
        r |= (uint32_t)(b[at >> 3] >> (at & 7u) & 1u) << i;
    }
    return r;
}
UI_SMALL static void czt_pack(up_crec_t *c, const cz_tone_t *q)
{
    uint8_t *b = (uint8_t *)c;
    uint32_t k, i;
    memset(c, 0, sizeof *c);
    *b++ = CZT_USED;
    for (k = 0; k < CZ_NENV; k++) {
        for (i = 0; i < 8u; i++) {                       /* (past END: nothing heard; 0, so the same tone is the same bytes) */
            czt_val(b, k * 16u + i, i < q->end[k] ? q->rate[k][i] : 0);
            czt_val(b, k * 16u + 8u + i, i + 1u < q->end[k] ? q->level[k][i] : 0);
        }
        czt_val(b, 96u + k, q->sus[k]), czt_val(b, 102u + k, q->end[k] - 1);
    }
}
/* TREF n's envelopes into *q, each value in its range; 0: none there (cz_store) */
UI_SMALL static int czt_get(uint32_t n, cz_tone_t *q)
{
    const up_crec_t *c;
    uint8_t *b;
    uint32_t k, i;
    if (n - CZ_T_STORE >= UP_PER_BANK || (c = up_crec(UP_SLOTS + n - CZ_T_STORE))->used != CZT_USED)
        return 0;
    b = (uint8_t *)c + 1;                                /* (read only: v < 0) */
    cz_tone_init(q);
    for (k = 0; k < CZ_NENV; k++) {
        for (i = 0; i < 8u; i++) {
            q->rate[k][i] = (uint8_t)clamp((int32_t)czt_val(b, k * 16u + i, -1), 0, 99);
            q->level[k][i] = (uint8_t)clamp((int32_t)czt_val(b, k * 16u + 8u + i, -1), 0, 99);
        }
        q->end[k] = (uint8_t)(czt_val(b, 102u + k, -1) + 1u);
        i = czt_val(b, 96u + k, -1);
        q->sus[k] = (uint8_t)(i >= q->end[k] ? 0u : i);
    }
    return 1;
}
/* the TREF of a USER record, 0: it names none (up_xvals' reading, that value only) */
UI_SMALL static uint32_t czt_ref(const up_crec_t *c)
{
    const int8_t *k = ENG_PHASE.xpk;
    uint32_t at = 0;
    if (!up_cvalid(c) || c->engine != ENGI_PHASE || (c->kind & UP_KIND_FL) != UP_KIND_FL)
        return 0;
    for (; k[0] != CZ_TREF - P_X0; k += 3)
        at += (uint32_t)k[1];
    return up_pk_bits((int8_t *)c->p, at, (uint32_t)k[1], -1);
}
/* *q kept, for USER slot k (its record about to be written): the TREF that names it; 0: no place, -1: not written */
UI_SMALL static int32_t czt_put(uint32_t k, const cz_tone_t *q)
{
    uint64_t busy = 0, own = 0;
    up_crec_t c;
    uint32_t i, r, at = UP_PER_BANK, old = 0;
    czt_pack(&c, q);
    for (i = 0; i < UP_PER_BANK; i++)
        if (!memcmp(up_crec(UP_SLOTS + i), &c, sizeof c))
            return (int32_t)(CZ_T_STORE + i);
#define CZT_BIT(r) ((r) - CZ_T_STORE < UP_PER_BANK ? 1ull << ((r) - CZ_T_STORE) : 0ull)
    for (i = 0; i < UP_SLOTS; i++) {
        r = czt_ref(up_crec(i));
        if (i == k)
            own = CZT_BIT(r);
        else
            busy |= CZT_BIT(r);
    }
    for (i = 0; i < NPART; i++)
        if (trk[i].eng_req == ENGI_PHASE && CZ_ISFULL(trk[i].p)) {
            r = (uint32_t)trk[i].p[CZ_TREF];
            busy |= CZT_BIT(r);
        }
    for (i = 0; i < UP_PER_BANK; i++)
        old |= (uint32_t)up_used_at(UP_SLOTS + i);
    for (i = 0; i < UP_PER_BANK; i++)                    /* (its own of before last: a cut between the two writes) */
        if (!(busy >> i & 1u) && !up_used_at(UP_SLOTS + i) && (at == UP_PER_BANK || (own >> at & 1u)))
            at = i;
    if (at == UP_PER_BANK) {
        cz_say = old ? "NO ROOM: USE WEB EDITOR" : "NO ROOM: 42 J-CZ1 ENVS";   /* (old: sounds of before there, not listed) */
        return 0;
    }
    if (up_putc(UP_SLOTS + at, &c))
        return -1;
    for (i = 0; i < NPART; i++)                          /* (no part plays what was there) */
        for (r = 0; r < 2u; r++)
            if (cz_tr[i][r] == CZ_T_STORE + at)
                cz_tr[i][r] = 0;
    return (int32_t)(CZ_T_STORE + at);
}
/* the part's envelopes edited are the store's r now: they sound on, named so */
UI_SMALL static void czt_live(track_t *t, uint32_t r)
{
    uint32_t k = (uint32_t)(t - trk) % NPART, b, old = t->pold || t->xf_on ? (uint32_t)t->p_old[CZ_TREF] : 0u;
    b = old && old == cz_tr[k][0] ? 1u : 0u;
    fm1_irq_off();
    cz_tb[k][b] = cz_tb[k][2];
    cz_tr[k][b] = (uint8_t)r;
    if (cz_tr[k][b ^ 1u] == r)
        cz_tr[k][b ^ 1u] = 0;
    t->p[CZ_TREF] = (int16_t)r;
    fm1_irq_on();
}
/* the store changed under the parts (a backup restored): read again */
UI_SMALL static void czt_fresh(void)
{
    uint32_t i, r;
    for (i = 0; i < NPART; i++)
        for (r = 0; r < 2u; r++)
            if (cz_tr[i][r] >= CZ_T_STORE)
                cz_tr[i][r] = 0;
    cz_poll();
}
