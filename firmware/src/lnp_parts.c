/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: a song's tracks and parts. A song's sounds <-> the tracks, the parts (scenes: sounds, drums, arp, FX,
 * name, colour, LINK, FILL), the grooves (GROOVES, the user grooves), the SOUNDS page's listening, loading a song,
 * a part change (at once or on the bar), the song's next / previous sound. Was lnp_song.c's middle (split 2026-12-05,
 * no change: felucca.c includes lnp.c, these files in this order, one unit). */

/* -------------------------------------------------- tracks <-> a song --- */
/* ------------------------------------------------------------- scenes --- */
UI_SMALL static void lnp_setobj_find(void)
{
    const void *p = 0;
    uint32_t len = 0;
#if FELUCCA_FLASH
    if (flash_ok)
        p = st_xip(OBJ_SETLIST, &len);
#endif
    lnp_setobj_xip = p && (len == sizeof(lnp_setobj_t) || len == LNP_SETOBJ_V5 || len == LNP_SETOBJ_V4 || len == LNP_SETOBJ_V3 || len == LNP_SETOBJ_V2 ||
                           len == LNP_SETOBJ_V1) ?
                     (const lnp_setobj_t *)p : 0;
    lnp_setobj_len = lnp_setobj_xip ? len : 0u;
    for (len = 0; len < LNP_UGR; len++) {                /* (2.4) the USER grooves' origins ("U1 ROCK") */
        const lnp_ugr_t *u = lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V2 ? &lnp_setobj_xip->ugr[len] : 0;
        lnp_ugo[len] = u && !u->len && u->lane[0] == LNP_UGO_MK ? u->lane[1] : 0u;
        lnp_ugw[len] = u && !u->len && u->lane[0] == LNP_UGO_MK && u->lane[2] <= LNP_SONGS ? u->lane[2] : 0u;
        lnp_ugh[len] = lnp_ugw[len] ? u->lane[3] | (uint32_t)u->lane[4] << 8 | (uint32_t)u->lane[5] << 16 : 0u;
    }
}
/* phase 7.1: the drum grooves built in, a scene's choice (lnp_scn_t.drum bits 1..7: groove + 1, 0 none; bit 0: the drums
 * on). Written into the drum track's steps when a scene asks for another one: the sequencer plays them with PLAY, at the
 * song's tempo. A row: lane, level (LV_*), the steps it plays (bit i: step i, up to 16) */
typedef struct {
    uint8_t lane, lvl;
    uint16_t on;
} lnp_grow_t;
typedef struct {
    char name[7];
    uint8_t len, div, first, n;                  /* steps, DIV (N_SDIV), its rows in LNP_GROW */
} lnp_groove_t;
static const lnp_grow_t LNP_GROW[] = {
    {0, 0, 0x0501}, {2, 0, 0x1010}, {4, 0, 0x5555}, {0, 0, 0x0481},
    {2, 0, 0x1010}, {4, 0, 0x4444}, {4, 3, 0x1111}, {0, 0, 0x0441},
    {2, 0, 0x1010}, {4, 0, 0x5555}, {4, 2, 0xAAAA}, {0, 0, 0x0501},
    {7, 0, 0x1010}, {4, 0, 0x1111}, {4, 2, 0x4444}, {0, 0, 0x0401},
    {2, 0, 0x0100}, {4, 0, 0x5555}, {0, 0, 0x2449}, {2, 0, 0x1010},
    {2, 2, 0x8280}, {4, 0, 0x5555}, {4, 2, 0xAAAA}, {0, 0, 0x1111},
    {3, 0, 0x1010}, {5, 0, 0x4444}, {4, 0, 0x1111}, {4, 2, 0x4444},
    {0, 0, 0x1111}, {3, 0, 0x1010}, {5, 0, 0x4444}, {13, 2, 0xFFFF},
    {0, 0, 0x0481}, {2, 0, 0x1010}, {4, 0, 0x5555}, {0, 0, 0x0C01},
    {2, 0, 0x1010}, {2, 2, 0x0280}, {4, 0, 0x5555}, {0, 0, 0x1111},
    {2, 0, 0x4848}, {4, 0, 0x5555}, {0, 0, 0x0100}, {7, 0, 0x0100},
    {4, 0, 0x4444}, {0, 0, 0x0101}, {13, 0, 0xDDDD}, {14, 0, 0x4444},
    {0, 0, 0x9999}, {7, 0, 0x2449}, {13, 0, 0x5555}, {13, 2, 0xAAAA},
    {0, 0, 0x9999}, {13, 2, 0xEEEE}, {13, 3, 0x1111}, {7, 0, 0x14A5},
    {0, 0, 0x0141}, {2, 0, 0x0208}, {4, 0, 0x0B6D}, {12, 0, 0x0A69},
    {6, 0, 0x0208}, {0, 0, 0x0041}, {2, 0, 0x0208}, {4, 0, 0x0FFF},
    {0, 0, 0x0001}, {7, 0, 0x0110}, {4, 0, 0x0555}, {13, 2, 0xEEEE},
    {13, 3, 0x1111}, {14, 0, 0x1424}, {15, 0, 0x0101}, {9, 0, 0x1049},
    {10, 0, 0x4140}, {13, 0, 0x5555}, {13, 2, 0xAAAA}, {7, 0, 0x1110},
    {7, 3, 0x0001},
};
static const lnp_groove_t LNP_GROOVE[] = {
    {"ROCK", 16, 2, 0, 3},
    {"ROCK 2", 16, 2, 3, 4},
    {"POP", 16, 2, 7, 4},
    {"BALAD", 16, 2, 11, 4},
    {"HALF", 16, 2, 15, 3},
    {"FUNK", 16, 2, 18, 5},
    {"DISCO", 16, 2, 23, 5},
    {"HOUSE", 16, 2, 28, 4},
    {"HIPHOP", 16, 2, 32, 3},
    {"BREAK", 16, 2, 35, 4},
    {"DEMBOW", 16, 2, 39, 3},
    {"REGGAE", 16, 2, 42, 3},
    {"CUMBIA", 16, 2, 45, 3},
    {"BOSSA", 16, 2, 48, 4},
    {"SAMBA", 16, 2, 52, 4},
    {"SHUFL", 12, 4, 56, 3},
    {"JAZZ", 12, 4, 59, 2},
    {"6/8", 12, 1, 61, 3},
    {"WALTZ", 12, 2, 64, 3},
    {"PERC", 16, 2, 67, 4},
    {"TOMS", 16, 2, 71, 4},
    {"CLICK", 16, 2, 75, 2},
};
#define LNP_NGROOVE NELEM(LNP_GROOVE)
#define LNP_NGALL (LNP_NGROOVE + LNP_UGR)        /* the built-in ones, then USER 1..8 */
/* (0.9) user groove i in the bank (lnp_song.c lnp_lgrh_t): its header, its rows at *rows; 0: none there */
UI_SMALL static const lnp_lgrh_t *lnp_lgr(uint32_t i, const uint8_t **rows)
{
    uint32_t j, at = 0;
    const lnp_lgrh_t *h;
    if (!lnp_pbank_xip || i >= LNP_UGR)
        return 0;
    for (j = 0; j < i; j++)
        if (lnp_pbank_xip->gh[j].ok == LNP_LGR_OK)
            at += lnp_pbank_xip->gh[j].nl;
    h = &lnp_pbank_xip->gh[i];
    if (h->ok != LNP_LGR_OK || !h->len || h->len > NSTEP || h->nl > DRUM_LANES || at + h->nl > LNP_LGR_ROWS)
        return 0;
    *rows = lnp_pbank_xip->pool + at * LNP_LGR_ROW;
    return h;
}
UI_SMALL static uint32_t lnp_ugr(uint32_t i)    /* user groove i's steps, 0: empty (the bank's, or 7.2's of 16) */
{
    const uint8_t *r;
    const lnp_ugr_t *u;
    if (i >= LNP_UGR)
        return 0;
    if (lnp_lgr(i, &r))
        return lnp_pbank_xip->gh[i].len;
    if ((lnp_pbank_xip && lnp_pbank_xip->gh[i].ok) || !lnp_setobj_xip || lnp_setobj_len < LNP_SETOBJ_V2)
        return 0;                                        /* (cleared in the bank: the older one no more) */
    u = &lnp_setobj_xip->ugr[i];
    return u->len >= 1u && u->len <= 16u ? u->len : 0u;
}
UI_SMALL static void lnp_groove_name(uint32_t g, char *b)   /* groove g (1..LNP_NGALL): "ROCK", "USER 3" */
{
    if (g >= 1u && g <= LNP_NGROOVE) {
        str_cpy(b, LNP_GROOVE[g - 1u].name, 8);
    } else {
        str_cpy(b, "USER ", 8);
        b[5] = (char)('1' + (g - LNP_NGROOVE - 1u) % LNP_UGR);
        b[6] = 0;
    }
}
/* (2.4, UX) groove g as the titles say it: a USER made from a factory groove "U1 ROCK", n letters in all (n >= 4: the
 * name cut, never the "U1"; b holds n + 1); else as lnp_groove_name ("ROCK", "USER 3") */
UI_SMALL static void lnp_groove_long(uint32_t g, char *b, uint32_t n)
{
    uint32_t u = g - LNP_NGROOVE - 1u;
    lnp_groove_name(g, b);
    if (g <= LNP_NGROOVE || u >= LNP_UGR || !lnp_ugo[u] || lnp_ugo[u] > LNP_NGROOVE || n < 4u)
        return;
    b[0] = 'U', b[1] = (char)('1' + u), b[2] = ' ';
    str_cpy(b + 3, LNP_GROOVE[lnp_ugo[u] - 1u].name, n - 2u);
}
/* groove g as cells: 2 bits a step for each lane, 16 steps a word (cell[lane][step / 16]), its steps and DIV; 0:
 * nothing there */
#define LNP_CELL(c, l, i) (((c)[l][(i) >> 4] >> 2u * ((i) & 15u)) & 3u)
UI_SMALL static uint32_t lnp_groove_cells(uint32_t g, uint32_t (*cell)[4], uint32_t *div)
{
    uint32_t r, i, len = 0;
    memset(cell, 0, sizeof(uint32_t) * 4u * DRUM_LANES);
    if (g >= 1u && g <= LNP_NGROOVE) {
        const lnp_groove_t *gv = &LNP_GROOVE[g - 1u];
        for (r = gv->first; r < (uint32_t)gv->first + gv->n && r < NELEM(LNP_GROW); r++)
            for (i = 0; i < gv->len; i++)
                if ((LNP_GROW[r].on >> i) & 1u)
                    cell[LNP_GROW[r].lane % DRUM_LANES][0] |= (LNP_GROW[r].lvl == LV_HARD ? 3u : LNP_GROW[r].lvl ? 2u : 1u) << 2u * i;
        len = gv->len;
        *div = gv->div;
    } else if (g > LNP_NGROOVE && g <= LNP_NGALL && (len = lnp_ugr(g - LNP_NGROOVE - 1u)) != 0u) {
        const uint8_t *row;
        const lnp_lgrh_t *h = lnp_lgr(g - LNP_NGROOVE - 1u, &row);
        if (h) {
            for (r = 0; r < h->nl; r++, row += LNP_LGR_ROW)
                for (i = 0; row[0] < DRUM_LANES && i < 16u; i++)
                    cell[row[0]][i / 4u] |= (uint32_t)row[1u + i] << 8u * (i % 4u);
            *div = h->div;
        } else {
            const lnp_ugr_t *u = &lnp_setobj_xip->ugr[g - LNP_NGROOVE - 1u];
            for (r = 0; r < LNP_UGRL; r++)
                if (u->lane[r] < DRUM_LANES)
                    cell[u->lane[r]][0] |= u->row[r];
            *div = u->div;
        }
    }
    return len;
}
UI_SMALL static uint32_t lnp_ugr_hash(uint32_t s)       /* (2.4, QA G-4) USER s's steps, length and DIV: 24 bits */
{
    uint32_t cell[DRUM_LANES][4], div = 0, h = 2166136261u, l, i;
    h = (h ^ lnp_groove_cells(LNP_NGROOVE + 1u + s, cell, &div)) * 16777619u;
    h = (h ^ div) * 16777619u;
    for (l = 0; l < DRUM_LANES; l++)
        for (i = 0; i < 16u; i++)
            h = (h ^ ((cell[l][i / 4u] >> 8u * (i % 4u)) & 255u)) * 16777619u;
    return (h ^ h >> 24) & 0xFFFFFFu;
}
UI_SMALL static void lnp_ugw_drop(uint32_t k, int cap)
{
    uint32_t u, j;
    for (u = 0; u < LNP_UGR; u++) {
        int d = lnp_ugw[u] == k + 1u;
        for (j = 0; cap && j < LNP_SCN; j++)
            d |= lnp_scn[j].used == LNP_SCN_USED && (lnp_scn[j].drum & 1u) &&
                 lnp_scn_groove(&lnp_scn[j]) == LNP_NGROOVE + 1u + u;
        if (lnp_ugw[u] && d)
            lnp_ugw[u] = 0, lnp_set_touch();
    }
}
static uint8_t lnp_groove_now;                   /* the groove in the drum steps (+ 1), 0: none written */
static uint8_t lnp_grv_ld;                       /* 0xFE above: the USER groove stored from the steps (lnp_ugr_save) */
UI_SMALL static uint32_t lnp_scn_groove(const lnp_scn_t *sc)   /* a scene's groove + 1, 0: none */
{
    uint32_t g = (uint32_t)sc->drum >> 1;
    return (sc->drum & 1u) && g <= LNP_NGALL ? g : 0u;
}
/* (2.3, UX "the groove you see is the one heard and the one you edit") the drum steps as a groove put them or a USER
 * store took them: their hash then (lnp_dsig, 0: none taken). Differs now: the GRID edited, not stored ("EDITED") */
static uint32_t lnp_dsig;
UI_SMALL static uint32_t lnp_drum_hash(void)
{
    const track_t *t = TDRUM;
    const uint8_t *p = (const uint8_t *)t->dstep;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < sizeof t->dstep; i++)
        h = (h ^ p[i]) * 16777619u;
    for (i = 0; i < NSTEP; i++)
        h = (h ^ (uint8_t)t->micro[i]) * 16777619u;
    for (i = 0; i < NSTEP / 4u; i++)
        h = (h ^ t->fill[i]) * 16777619u;
    h = (h ^ (uint16_t)t->p[P_SLEN]) * 16777619u;
    h = (h ^ (uint16_t)t->p[P_SDIV]) * 16777619u;
    return h | 1u;
}
UI_SMALL static void lnp_groove_put(uint32_t g)  /* the drum steps <- groove g (0: emptied) */
{
    track_t *t = TDRUM;
    uint32_t cell[DRUM_LANES][4], div = 2, len = g <= LNP_NGALL ? lnp_groove_cells(g, cell, &div) : 0u, l, i;
    static const uint8_t LV_OF[4] = {LV_NORM, LV_NORM, LV_SOFT, LV_HARD};
    fm1_irq_off();
    memset(t->dstep, 0, sizeof t->dstep);
    memset(t->micro, 0, sizeof t->micro);
    memset(t->fill, 0, sizeof t->fill);
    for (l = 0; len && l < DRUM_LANES; l++)
        for (i = 0; i < len; i++) {
            uint32_t v = LNP_CELL(cell, l, i);
            if (v) {
                dstep_t *d = &t->dstep[i];
                d->on[l >> 3] |= (uint8_t)(1u << (l & 7u));
                d->lvl[l >> 2] = (uint8_t)((d->lvl[l >> 2] & ~(3u << 2u * (l & 3u))) | (uint32_t)LV_OF[v] << 2u * (l & 3u));
            }
        }
    if (len) {
        t->p[P_SLEN] = (int16_t)len;
        t->p[P_SDIV] = (int16_t)div;
    }
    t->seq_active = len ? 1u : 0u;
    fm1_irq_on();
    lnp_groove_now = (uint8_t)g;
    lnp_dsig = lnp_drum_hash();
}
/* (0.9) user groove slot <- the drum steps, all of them (up to 64) and every sound that has a hit (clear: emptied),
 * into the bank (lnp_song.c lnp_lgrh_t: the grooves' rows packed again). 0 ok, 1 no hits, 2 the flash failed, 3 none,
 * 4 no room left for its rows */
static uint32_t lnp_drum_grv(void);
UI_SMALL static int lnp_ugr_save(uint32_t slot, int clear)
{
    static const uint8_t V_OF[4] = {1, 2, 2, 3};          /* LV_NORM GHOST SOFT HARD -> 1 2 2 3 */
    lnp_pbank_t *bk = (lnp_pbank_t *)lnp_stage_buf();
    uint8_t nr[DRUM_LANES * LNP_LGR_ROW];
    uint32_t len = trk_len(TDRUM), nl = 0, l, i, j, at = 0;
    int rc = 3;
    if (slot >= LNP_UGR)
        return 1;
    memset(nr, 0, sizeof nr);
    for (l = 0; !clear && l < DRUM_LANES; l++) {
        uint8_t *row = nr + nl * LNP_LGR_ROW, any = 0;
        for (i = 0; i < len && i < NSTEP; i++)
            if (dstep_has(&TDRUM->dstep[i], l)) {
                row[1u + i / 4u] |= (uint8_t)(V_OF[dstep_lvl(&TDRUM->dstep[i], l) & 3u] << 2u * (i % 4u));
                any = 1;
            }
        if (any)
            row[0] = (uint8_t)l, nl++;
    }
    if (!clear && !nl)
        return 1;
    if (lnp_pbank_xip)
        memcpy(bk, lnp_pbank_xip, sizeof *bk);
    else
        memset(bk, 0, sizeof *bk);
    memset(bk->pool, 0, sizeof bk->pool);
    for (j = 0; j < LNP_UGR; j++) {
        const uint8_t *src = nr;
        uint32_t n = nl;
        if (j == slot) {
            bk->gh[j].ok = clear ? LNP_LGR_CLR : LNP_LGR_OK;
            bk->gh[j].len = (uint8_t)(clear ? 0u : len);
            bk->gh[j].div = (uint8_t)(clear ? 0 : TDRUM->p[P_SDIV]);
            bk->gh[j].nl = (uint8_t)(clear ? 0u : nl);
            if (clear)
                continue;
        } else if (lnp_lgr(j, &src)) {
            n = lnp_pbank_xip->gh[j].nl;
        } else {
            if (bk->gh[j].ok == LNP_LGR_OK)              /* (damaged: dropped) */
                memset(&bk->gh[j], 0, sizeof bk->gh[j]);
            continue;
        }
        if (at + n > LNP_LGR_ROWS)
            return 4;
        memcpy(bk->pool + at * LNP_LGR_ROW, src, n * LNP_LGR_ROW);
        at += n;
    }
#if FELUCCA_FLASH
    if (flash_ok)
        rc = lnp_st_save(OBJ_PATS, bk, sizeof *bk) ? 2 : 0;
#endif
    if (!rc) {                                           /* (2.4, UX "U1 ROCK") its origin: the factory groove it was made
                                                          * from, or the one of the USER it came from; cleared: none */
        uint32_t g = clear ? 0u : lnp_drum_grv(),
                 o = g >= 1u && g <= LNP_NGROOVE ? g : g > LNP_NGROOVE && g <= LNP_NGALL ? lnp_ugo[g - LNP_NGROOVE - 1u] : 0u;
        if (lnp_ugo[slot] != o)
            lnp_ugo[slot] = (uint8_t)o, lnp_set_touch();
        if (lnp_ugw[slot])                               /* (QA G-4, M-7: STORE, CLEAR, edited in place: the player's; */
            lnp_ugw[slot] = 0, lnp_set_touch();          /* lnp_grv_keep marks its own draft after) */
    }
    lnp_pbank_find();
    if (lnp_groove_now == LNP_NGROOVE + 1u + slot)
        lnp_groove_now = 0xFEu, lnp_grv_ld = (uint8_t)(LNP_NGROOVE + 1u + slot);   /* (the scenes write it again, as it is now) */
    return rc;
}
/* (0.9) the grooves' rows in use (of LNP_LGR_ROWS) */
UI_SMALL static uint32_t lnp_lgr_rows(void)
{
    uint32_t j, n = 0;
    const uint8_t *r;
    for (j = 0; j < LNP_UGR; j++)
        if (lnp_lgr(j, &r))
            n += lnp_pbank_xip->gh[j].nl;
    return n;
}
static uint8_t lnp_grv_sel = 1;                          /* GROOVE: the bank's groove as last shown (1..LNP_NGALL, 0 OFF /
                                                          * KEYS; 2.3: KNOB 1 loads, no cursor of its own; a port's) */
static uint8_t lnp_gst;                                  /* (2.3, UX D5) GROOVE's STORE / CLEAR: the USER (0..7), KNOB 2 */
UI_SMALL static uint32_t lnp_dscn(void) { return lnp_parts_on ? lnp_scene % LNP_SCN : 0u; }   /* the drums' scene */
/* (2.3) the bank's drums as GROOVE's list and DRUMS 3/5's KNOB 2 have them: 0 OFF, 1 KEYS (on, no groove: only what
 * is played, the pads, the keys on the drums' pages, the drums' MIDI channel), 1 + g groove g. No bank: the steps' */
UI_SMALL static uint32_t lnp_drum_ix(void)
{
    uint32_t g = lnp_groove_now == 0xFEu ? lnp_grv_ld : lnp_groove_now;
    if (lnp_cur == LNP_NONE)
        return g >= 1u && g <= LNP_NGALL ? 1u + g : 0u;
    return (lnp_scn[lnp_dscn()].drum & 1u) ? 1u + lnp_scn_groove(&lnp_scn[lnp_dscn()]) : 0u;
}
UI_SMALL static uint32_t lnp_drum_grv(void) { uint32_t ix = lnp_drum_ix(); return ix >= 2u ? ix - 1u : 0u; }
UI_SMALL static int lnp_grv_edited(void)               /* the GRID edited since its groove was put or stored */
{
    return lnp_drum_grv() && lnp_dsig && lnp_drum_hash() != lnp_dsig;
}

UI_SMALL static void lnp_scn_default(lnp_scn_t *sc)     /* scene 1: sounds 1, 2, 3 on tracks 1, 2, 3, the drums on */
{
    memset(sc, 0, sizeof(lnp_scn_t) * LNP_SCN);
    sc[0].used = LNP_SCN_USED;
    sc[0].snd[0] = 0;
    sc[0].snd[1] = 1;
    sc[0].snd[2] = 2;
    sc[0].drum = 1;
}
UI_SMALL static void lnp_scn_read(uint32_t k, lnp_scn_t *sc)    /* song k's scenes (none stored: the default) */
{
    const lnp_scn_t *o = lnp_scn_of(k);                  /* (2.2, M1: a bank left while playing: its scenes waiting) */
    uint32_t i, t;
    if (o)
        memcpy(sc, o, sizeof(lnp_scn_t) * LNP_SCN);
    else
        lnp_scn_default(sc);
    for (i = 0; i < LNP_SCN; i++) {                      /* (damaged values: silent) */
        for (t = 0; t < 3u; t++)
            if (sc[i].snd[t] >= LNP_SNDS)
                sc[i].snd[t] = LNP_NONE;
        if (!(sc[i].drum & 1u) || (uint32_t)(sc[i].drum >> 1) > LNP_NGALL)
            sc[i].drum &= 1u;                            /* (7.1: a groove only with the drums on) */
    }
}
UI_SMALL static uint32_t lnp_scn_count(void)            /* scenes 1..n in use (scene 1 always; the parts hidden: 1) */
{
    uint32_t n = 1;
    if (!lnp_parts_on)
        return 1;
    while (n < LNP_SCN && lnp_scn[n].used == LNP_SCN_USED)
        n++;
    return n;
}
/* the drums play GLO's song.g[G_DRLVL], G_DRREV and G_DRDLY (drums.c), SLOOP's settings of the unit; LIVEnPERF keeps
 * them in the drum sound, as its track's P_LEVEL, P_REV and P_DLY (the GLO review, Jim 2026-12-04: a song's drums
 * their own level and sends). Linked both ways: what changed since the last look wins (KIT edits the G_ ones, FX (DR)
 * and a song's sound the track's); once a frame (lnp_poll) and around each capture and load */
static const uint8_t LNP_DRL_G[3] = {G_DRLVL, G_DRREV, G_DRDLY}, LNP_DRL_P[3] = {P_LEVEL, P_REV, P_DLY};
static int16_t lnp_drl_last[3] = {-1, -1, -1};
UI_SMALL static void lnp_drlink(void)
{
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        int16_t *g = &song.g[LNP_DRL_G[i]], *q = &trk[TRK_DRUM].p[LNP_DRL_P[i]];
        if (*g != lnp_drl_last[i] || *q == lnp_drl_last[i])
            *q = *g;
        else
            *g = (int16_t)clamp(*q, 0, 127);
        lnp_drl_last[i] = *g;
    }
}
/* (2.3, QA C-04 on 2.2) a bank's drum sound just put on the drums (a bank loaded, the power-on's first too): its own
 * level and sends win, whatever the settings hold (at the power-on the project's, the last bank's: lnp_drlink's "the
 * last to change" had nothing seen yet and took them) */
UI_SMALL static void lnp_drlink_own(void)
{
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        int16_t *q = &trk[TRK_DRUM].p[LNP_DRL_P[i]];
        *q = (int16_t)clamp(*q, 0, 127);
        song.g[LNP_DRL_G[i]] = *q;
        lnp_drl_last[i] = *q;
    }
}
/* (1.1, Jim 2026-12-11) what a song keeps of a sound of its own: the mix; the rest, the arpeggiator too (Jim
 * 2026-12-12, C), is its preset's or its USER sound's, as they are now (lnp_sound_put) */
UI_SMALL static int lnp_song_prm(uint32_t i)
{
    return i == P_LEVEL || i == P_PAN || i == P_MUTE;
}
/* (1.1, Jim 2026-12-12) a song's sound brings its own arp: not the one running before (SLOOP 2.7 keeps an arp turned
 * on across sounds, KBD HOLD too: apply_preset_to, up_load_to) */
/* ... but a sound on the song's PAT (MODE PAT, its notes the song's: lnp_pat_to) keeps the song's arp with them */
_Static_assert(AM_PAT == LNP_AM_PAT, "lnp_song4.h: MODE PAT");
UI_SMALL static int lnp_song_arp(uint32_t i, const lnp_snd_t *d)
{
    return arp_param(i) && LNP_SP(d, P_AMODE) == AM_PAT;
}
UI_SMALL static void lnp_arp_own(track_t *t)
{
    fm1_irq_off();
    t->p[P_AMODE] = 0, t->p[P_AHOLD] = 0;
    fm1_irq_on();
}
/* (1.1, Auditor A1) the tracks lnp_smp_fb put on TINE EP for a SAMPLE sound without its set: while they stay on it, a
 * save keeps the SAMPLE sound (nor is it "unsaved"), its set can still come */
static uint8_t lnp_smp_sub, lnp_smp_cap;           /* (lnp_smp_cap: lnp_capture's, a track into its own sound) */
UI_SMALL static int lnp_smp_subbed(uint32_t t)
{
    return t < NPART && ((lnp_smp_sub >> t) & 1u) && trk[t].eng_req == ENGI_FM6 && !trk[t].preset;
}
/* (1.4.3, the coordinator on QA VB-01) a track's sound edited and not stored: a song keeps its preset or USER sound as
 * it is (1.1), so the edit goes when the song is loaded again; SONG SAVED says so (lnp_saved_msg). The values the
 * sound's preset (ui.c apply_preset_to) or USER record gives, compared where the song does not keep its own: not the
 * mix, the pattern's (param_kept), the arp (a running one goes on across sounds); a scene's arp / FX: the sound's */
UI_SMALL static int lnp_snd_vals(uint32_t t, int16_t *v)   /* (2.1) track t's sound as stored -> v; 0: none to compare */
{
    static const uint8_t FX_DEF[4] = {0, 24, 28, 36};    /* (apply_preset_to's) */
    const track_t *tr = &trk[t % NTRK];
    uint32_t i, u = user_of(tr);
    if (t >= NPART || is_drum(tr) || lnp_smp_subbed(t))
        return 0;
    if (u < UP_SLOTS) {
        if (!up_used(u))
            return 0;
        up_cvalues(up_crec(u), v);
        if (LNP_CHIP && up_crec(u)->engine == ENGI_TRIO && tr->eng_req == ENGI_CHIP) {   /* (2.6: TRIO's as the player has them, */
            int16_t m = v[P_E4];                         /* lnp_retired: not an edit) */
            v[P_E4] = v[P_E3], v[P_E3] = v[P_E2], v[P_E2] = v[P_E1], v[P_E1] = v[P_E0];
            v[P_E0] = (int16_t)(5 /* CHIP_SID */ + (m & 3));
        }
    } else {
        const engine_t *e = ENGINES[tr->eng_req % NENGINES];
        const preset_t *pr;
        if (!e->npresets)
            return 0;
        pr = &e->presets[tr->preset % e->npresets];
        for (i = 0; i < P_E0; i++)
            v[i] = TP[i].def;
        for (i = 0; i < 8u; i++)
            v[P_E0 + i] = (int16_t)pr->e[i];
        v[P_ATK] = pr->env[0], v[P_DEC] = pr->env[1], v[P_SUS] = pr->env[2], v[P_REL] = pr->env[3];
        v[P_ED_FLT] = pr->fenv;
        v[P_ED_FX] = preset_trim(tr->eng_req % NENGINES, tr->preset % e->npresets);
        v[P_VOICE] = PRESET_VOICE(pr);
        for (i = 0; i < 4u; i++) {
            v[P_DIST + i] = (int16_t)(pr->fx[i] ? pr->fx[i] - 1 : FX_DEF[i]);
            v[P_AMODE + i] = (int16_t)(pr->arp[i] ? pr->arp[i] - 1 : TP[P_AMODE + i].def);   /* (2.3: its arp,
                                                          * apply_preset_to's) */
        }
        preset_extras(v, pr);
        preset_x(v, tr->eng_req % NENGINES, tr->preset % e->npresets);
    }
    return 1;
}
/* (2.3, QA MU-02 / C-02 on 2.2) the arp is the sound's (lnp_sound_put: its own, lnp_arp_own): an edit of it is the
 * sound's edit as ENV's (PRESET UNSTORED, NOT SAVED, its player kept); not on the bank's PAT (MODE PAT, the bank's
 * arp: lnp_song_arp, lnp_unsaved), as stored or as it is now */
UI_SMALL static int lnp_snd_arp_pat(uint32_t t)
{
    const lnp_song_t *s = lnp_cur != LNP_NONE ? lnp_song(lnp_cur) : 0;
    return trk[t % NTRK].p[P_AMODE] == AM_PAT ||
           (s && t < NPART && lnp_tsnd[t] < LNP_SNDS && s->snd[lnp_tsnd[t]].kind == LNP_SND_PART &&
            LNP_SP(&s->snd[lnp_tsnd[t]], P_AMODE) == AM_PAT);
}
#if LNP_PADS
static int32_t lnp_eg_base(uint32_t t, uint32_t id, int32_t x);   /* (lnp_eg.c) */
static int lnp_eg_on(void);
static void lnp_eg_keep(void);
static void lnp_eg_save(int on);
#endif
UI_SMALL static int lnp_snd_edited(uint32_t t)
{
    const track_t *tr = &trk[t % NTRK];
    int16_t v[P_NALL];
    uint32_t i, j;
    int pat;
    if (!lnp_snd_vals(t, v))
        return 0;
    pat = lnp_snd_arp_pat(t);
    for (i = 0; i < P_NALL; i++) {
        int32_t x = tr->p[i];
        if (param_kept(i) || lnp_song_prm(i) || (pat && arp_param(i)) || i == P_AHOLD || fm6_view(tr, i))   /* (2.4, UX, Auditor: KBD HOLD
                                                          * is playing, not an edit; the arp on or off is, QA M-1: kept
                                                          * with the sound as in 2.3.2, BANK SAVED keeps it) */
            continue;
        for (j = 0; t < 3u && j < 3u; j++)
            if (((lnp_ovr >> (t + 3u * j)) & 1u) && LNP_OVR_P[j] == i)
                x = lnp_keep[t][j];
#if LNP_PADS
        x = lnp_eg_base(t, i, x);                        /* (2.7: ENGINE's pads: playing, not an edit) */
#endif
        if (x != v[i])
            return 1;
    }
    return 0;
}
UI_SMALL static void lnp_snd_forget(uint32_t t)          /* (2.1, V21-05) track t's edit dropped: its preset or USER sound
                                                          * as stored */
{
    track_t *tr = &trk[t % NTRK];
    int16_t v[P_NALL];
    uint32_t i, u = user_of(tr);
    int pat;
    if (!lnp_snd_vals(t, v))
        return;
    pat = lnp_snd_arp_pat(t);
    if (u < UP_SLOTS && up_eng(up_crec(u)) != tr->eng_req) {   /* (another engine: loaded, its notes cut, as ever) */
        up_load_to(tr, u);
        return;
    }
    fm1_irq_off();                                       /* (2.1, risks R2: the same sound, its edited values back and no
                                                          * panic, as lnp_bun_back: a note held through a bank change in
                                                          * Show is not cut for it; the ISR never sees half a sound) */
    for (i = 0; i < P_NALL; i++)                          /* (what lnp_snd_edited compares: the pattern's, the song's, */
        if (!param_kept(i) && !lnp_song_prm(i) && !(pat && arp_param(i)))   /* the bank's PAT stay; 2.3: the arp
                                                          * the sound's, back too) */
            tr->p[i] = v[i];
    fm1_irq_on();
    fm6_track_loaded(tr);
    if (tr == TSEL)
        sync_reload = 1;
    ui.force = 1;
}
static int lnp_any_snd_edited(void);
UI_SMALL static const char *lnp_saved_msg(void)          /* "BANK SAVED", or that a sound's edit is not with it (2.1:
                                                          * ui.msg holds 23; QA M21-18: the colon's space, "SAVED: PRESET
                                                          * NOT STORED" is 24, so the edit's, 22; 2.2, QA NF-03: one form
                                                          * for SAVE, Show and a player taken, PRESET UNSTORED, 22 at most) */
{
    return lnp_any_snd_edited() ? "SAVED: PRESET UNSTORED" : "BANK SAVED";
}
static int lnp_fac_live(uint32_t *e, uint32_t *p);
/* (2.6, Jim on the Pro: SYNC LEAD chosen, the red mark with nothing edited) the bank's sound d on player tr as
 * lnp_sound_put and lnp_retired leave it: a retired engine's (TRIO, DIGITAL, GRAIN) the one it is now, a USER sound or
 * preset gone its engine's INIT. Chosen, not edited: the bank keeps its reference as stored */
UI_SMALL static int lnp_snd_same(const lnp_snd_t *d, const track_t *tr)
{
    uint32_t e = d->engine, pi = d->preset, su = lnp_su(d);
    if (e >= NENGINES)
        return 0;
    if (su && su <= UP_SLOTS && up_used(su - 1u)) {
        e = up_eng(up_crec(su - 1u)) % NENGINES;
        if (!ENG_HIDDEN(e) || (LNP_CHIP && e == ENGI_TRIO))
            return su == tr->user;
        return !tr->user && tr->eng_req == eng_live(e) && tr->preset == LNP_LIVE_P(e);
    }
    if (!su)
        lnp_fac_live(&e, &pi);
    if (su || pi >= ENGINES[e % NENGINES]->npresets) {
        pi = eng_init_pi(e);
        lnp_fac_live(&e, &pi);
    }
    return !tr->user && tr->eng_req == e && tr->preset == pi;
}
/* track t's sound -> d (the mute is the scene's: d keeps its own, 0 when d was empty) */
UI_SMALL static void lnp_snd_from(lnp_snd_t *d, uint32_t t)
{
    const track_t *tr = &trk[t];
    char nm[13];
    uint32_t j;
    int32_t mute = d->kind != LNP_SND_EMPTY ? LNP_SP(d, P_MUTE) : 0;
    lnp_snd_t o = *d;
    uint32_t oe = o.engine, op = o.preset;               /* (2.6, QA R251-01) GRAIN's FLUTE DUST is SAMPLE's now */
    if (!lnp_su(&o))
        lnp_fac_live(&oe, &op);
    if (lnp_smp_cap && o.kind == LNP_SND_PART && (oe == ENGI_SAMPLE || oe == ENGI_SLICE) && lnp_smp_subbed(t)) {
        for (j = 0; j < P_COUNT; j++)                    /* (the SAMPLE sound as stored, the song's own values now) */
            if (lnp_song_prm(j) && j != P_MUTE)
                lnp_sp_set(d, j, trk[t].p[j]);
        for (j = 0; j < 3u; j++)
            if ((lnp_ovr >> (t + 3u * j)) & 1u)
                lnp_sp_set(d, LNP_OVR_P[j], lnp_keep[t][j]);
        return;
    }
    if (t == TRK_DRUM)
        lnp_drlink();
    trk_short_name(t, nm);
    memset(d, 0, sizeof *d);
    d->kind = is_drum(tr) ? LNP_SND_DRUM : LNP_SND_PART;
    d->engine = tr->eng_req;
    d->preset = tr->preset;
    if (!tr->user)
        org_fac_keep(&d->engine, &d->preset);            /* (2.6: J-FISA's first seven as 2.5 has them) */
    lnp_su_set(d, tr->user);                             /* (1.4: past 255, in preset) */
    for (j = 0; j < 8u && nm[j]; j++)
        d->name[j] = nm[j];
    lnp_sp_put(d, tr->p);
    for (j = 0; t < 3u && j < 3u; j++)                    /* (a scene's arp / FX over it: the sound's own values) */
        if ((lnp_ovr >> (t + 3u * j)) & 1u)
            lnp_sp_set(d, LNP_OVR_P[j], lnp_keep[t][j]);
    lnp_sp_set(d, P_MUTE, mute);
    if (o.kind == LNP_SND_PART && d->kind == LNP_SND_PART && ((o.engine == d->engine && o.preset == d->preset &&
        o.user == d->user) || lnp_snd_same(&o, tr))) {                             /* (1.1, Jim 2026-12-11: a song's sound is its preset or USER
                                                          * sound; an edit of it not kept, nor "unsaved": the values */
        int pat = LNP_SP(d, P_AMODE) == AM_PAT;          /* stored stay, but the song's own: lnp_song_prm, its PAT) */
        d->engine = o.engine, d->preset = o.preset, d->user = o.user;   /* (2.6: as stored) */
        for (j = 0; j < P_COUNT; j++)
            if (!lnp_song_prm(j) && !(pat && arp_param(j)))
                d->p[j] = o.p[j], d->athi = j == P_AT ? o.athi : d->athi;
    }
}

/* 6.3: track t's PAT -> song s's sound n, and back (a v1 song, or no sound: none). (1.2.3, Jim 2026-12-13) a sound
 * only points at a bank pattern (pref, lnp_pat_commit first), or at none: the song keeps no notes (pat[] / plen[]
 * written 0, never read; an older song's own: dropped, Jim) */
UI_SMALL static void lnp_pat_from(lnp_song_t *s, uint32_t n, uint32_t t)
{
    if (n >= LNP_SNDS)
        return;
    s->pref[n] = t < NPART && arp_pref[t] <= LNP_NPAT && (arp_plen[t] || (arp_pref[t] && !lnp_patrec(arp_pref[t] - 1u))) ?
                 arp_pref[t] : 0u;                       /* (2.0, QA QW-V20-E5: a bank pattern not there, as BK_PUT may
                                                          * bring it after the song: its reference kept, not lost) */
}
UI_SMALL static void lnp_pat_load(uint32_t t, const uint8_t *ev, uint32_t len, uint32_t pref)
{
    if (t >= NPART)
        return;
    if (arp_prec == t + 1u)
        arp_prec = 0;                                    /* (another sound: its own notes, not recorded over) */
    arp_plen[t] = 0;
    if (len)
        memcpy(arp_pat[t], ev, len);
    arp_plen[t] = (uint8_t)len;
    arp_pref[t] = (uint8_t)(len || (pref && pref <= LNP_NPAT && !lnp_patrec(pref - 1u)) ? pref : 0u);   /* (2.0, E5: a
                                                          * pattern not in the bank: its reference, no notes) */
    arp_pgen++;
}
UI_SMALL static void lnp_pat_to(uint32_t t, const lnp_song_t *s, uint32_t n)
{
    const lnp_patrec_t *r = s->ver == LNP_VER5 && n < LNP_SNDS && s->pref[n] && s->pref[n] <= LNP_NPAT ?
                            lnp_patrec(s->pref[n] - 1u) : 0;
    if (r)
        lnp_pat_load(t, r->ev, r->len, s->pref[n]);     /* (the bank's; deleted, or none: no pattern) */
    else                                                 /* (2.0, E5: not in the bank: its reference, no notes) */
        lnp_pat_load(t, 0, 0u, n < LNP_SNDS && s->pref[n] <= LNP_NPAT ? s->pref[n] : 0u);
}
/* (0.9) the songs' sounds that play bank slot (but song k's sound n), and the tracks now (but track t) */
UI_SMALL static uint32_t lnp_pat_refs(uint32_t slot, uint32_t k, uint32_t n, uint32_t t)
{
    uint32_t c = 0, j, i;
    for (j = 0; j < LNP_SONGS; j++) {
        const lnp_csong_t *s = lnp_csong(j);             /* (1.4.1: as stored, no song unpacked) */
        if (lnp_used(j))
            for (i = 0; i < LNP_SNDS; i++)               /* (2.0: v4's 7, v5's 16) */
                c += (s->ver == LNP_VER5 ? ((const lnp_c5song_t *)s)->pl[i].pat : i < LNP_SND ? s->pref[i] : 0u) ==
                         slot + 1u && (j != k || i != n);   /* (1.2.3: pref alone) */
    }
    for (i = 0; i < NPART; i++)                         /* (1.2.3, QA C30-1: a track on the loaded song's sound that
                                                          * points at it already, counted once) */
        c += i != t && arp_pref[i] == slot + 1u && arp_plen[i] &&
             !(lnp_cur != LNP_NONE && lnp_tsnd[i] < LNP_SNDS && lnp_used(lnp_cur) &&
               lnp_song(lnp_cur)->pref[lnp_tsnd[i]] == slot + 1u &&
               (lnp_cur != k || lnp_tsnd[i] != n));
    return c;
}
UI_SMALL static uint32_t lnp_pat_free(void)              /* a slot empty that nothing points at: LNP_NPAT none */
{
    uint32_t i;
    for (i = 0; i < LNP_NPAT && (lnp_patrec(i) || lnp_pat_refs(i, LNP_NONE, 0, NPART)); i++)
        ;
    return i;
}
UI_SMALL static void lnp_pat_label(char *b, uint32_t slot)   /* "P05" (4 bytes) */
{
    b[0] = 'P', b[1] = (char)('0' + (slot + 1u) / 10u % 10u), b[2] = (char)('0' + (slot + 1u) % 10u), b[3] = 0;
}
static char lnp_pmsg[24];                                /* (said after the save's own message, lnp_poll) */
/* (0.9) bank slot's pattern <- ev (len 0: deleted). 0 ok. (2.0) its NEXT that of slot nxs (itself: kept; edited
 * on the unit, the chain stays); deleted: the patterns that went on to it end there */
UI_SMALL static int lnp_pat_put(uint32_t slot, const uint8_t *ev, uint32_t len, uint32_t nxs)
{
    lnp_pbank_t *bk = (lnp_pbank_t *)lnp_stage_buf();
    int rc = 3;
    uint32_t i, nx;
    if (slot >= LNP_NPAT)
        return 1;
    if (lnp_pbank_xip)
        memcpy(bk, lnp_pbank_xip, sizeof *bk);
    else
        memset(bk, 0, sizeof *bk);
    nx = nxs < LNP_NPAT && bk->p[nxs].next <= LNP_NPAT ? bk->p[nxs].next : 0u;
    memset(&bk->p[slot], 0, sizeof bk->p[slot]);
    if (len) {
        bk->p[slot].used = LNP_PAT_USED;
        bk->p[slot].len = (uint8_t)len;
        bk->p[slot].next = (uint8_t)nx;
        memcpy(bk->p[slot].ev, ev, len);
    } else {
        for (i = 0; i < LNP_NPAT; i++)
            if (bk->p[i].next == slot + 1u)
                bk->p[i].next = 0;
    }
#if FELUCCA_FLASH
    if (flash_ok)
        rc = lnp_st_save(OBJ_PATS, bk, sizeof *bk) ? 2 : 0;
#endif
    lnp_pbank_find();
    return rc;
}
/* (0.9, Jim 2026-12-08) before track t's sound is stored as song k's sound n: a PAT not in the bank (1.2.3: any length,
 * the song keeps none), or a bank pattern edited, into the bank (the same slot if nothing else plays it, else a new
 * one: said); arp_pref then says which (0: the bank full, the sound without one) */
UI_SMALL static void lnp_pat_commit(uint32_t t, uint32_t k, uint32_t n)
{
    uint32_t len, p, slot;
    const lnp_patrec_t *r;
    if (t >= NPART || n >= LNP_SNDS)
        return;
    len = arp_plen[t] <= ARP_PATN ? arp_plen[t] : ARP_PATN;
    p = arp_pref[t] <= LNP_NPAT ? arp_pref[t] : 0u;
    r = p ? lnp_patrec(p - 1u) : 0;
    if (!len) {
        if (!p || r)                                     /* (2.0, E5: a reference to a pattern not in the bank kept) */
            arp_pref[t] = 0;
        return;
    }
    if (r && r->len == len && !memcmp(r->ev, arp_pat[t], len))
        return;                                          /* (the bank's, as it is) */
    slot = r && !lnp_pat_refs(p - 1u, k, n, t) ? p - 1u : lnp_pat_free();
    if (slot >= LNP_NPAT || lnp_pat_put(slot, arp_pat[t], len, r ? p - 1u : slot)) {   /* (a copy: its chain too) */
        arp_pref[t] = 0;
        str_cpy(lnp_pmsg, slot >= LNP_NPAT ? "PATTERNS FULL: NOT KEPT" : "PATTERN NOT SAVED", sizeof lnp_pmsg);
        return;
    }
    arp_pref[t] = (uint8_t)(slot + 1u);
    str_cpy(lnp_pmsg, r && slot != p - 1u ? "SHARED: NEW " : "PATTERN ", sizeof lnp_pmsg);
    lnp_pat_label(lnp_pmsg + str_len(lnp_pmsg), slot);
}
UI_SMALL static void lnp_pats_commit(uint32_t k)         /* every synth track, before song k is saved */
{
    uint32_t t;
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] < LNP_SNDS)                     /* (2.0: every place keeps its pattern) */
            lnp_pat_commit(t, k, lnp_tsnd[t]);
}
UI_SMALL static int lnp_pats_unsaved(void)               /* a PAT the song's save would put into the bank */
{
    uint32_t t, len;
    const lnp_patrec_t *r;
    for (t = 0; t < NPART; t++) {
        len = arp_plen[t] <= ARP_PATN ? arp_plen[t] : ARP_PATN;
        r = arp_pref[t] ? lnp_patrec(arp_pref[t] - 1u) : 0;
        if (lnp_tsnd[t] < LNP_SNDS && len && (!r || r->len != len || memcmp(r->ev, arp_pat[t], len)))
            return 1;
    }
    return 0;
}

/* SOUNDS: KNOB 1 heard as it browses (Jim, 2026-12-04): the track is given back before anything is stored (STORE keeps
 * what the track had); TO keeps what is heard. Dropped, not given back, when the song or the part changed. (1.2, Jim on
 * the Elite: leaving the page or KNOB 2 keeps it too, the sound on that track: lnp_pv_keep; before, given back) */
static struct {
    uint8_t on, trk, cur, scn, tsnd, plen, hush, eng, preset, pref, snd;
    uint16_t user;                                       /* (1.4: 16 bits) */
    int16_t p[P_NALL];
    uint8_t pat[ARP_PATN];
} lnp_pv;
UI_SMALL static void lnp_pv_end(int give_back)
{
    track_t *t = &trk[lnp_pv.trk];
    uint32_t i, ti = lnp_pv.trk, bit = 1u << lnp_pv.trk;
    if (!lnp_pv.on)
        return;
    lnp_pv.on = 0;
    if (!give_back || lnp_cur != lnp_pv.cur || lnp_scene != lnp_pv.scn)
        return;
    if (!is_drum(t))
        sound_change(t);
    fm1_irq_off();
    if (!is_drum(t))
        t->eng_req = lnp_pv.eng, t->preset = lnp_pv.preset;
    for (i = 0; i < P_NALL; i++)
        t->p[i] = lnp_pv.p[i];
    fm1_irq_on();
    if (is_drum(t)) {
        lnp_drlink();
    } else {
        fm6_track_loaded(t);
        t->user = lnp_pv.user;
        memcpy(arp_pat[ti], lnp_pv.pat, ARP_PATN);
        arp_plen[ti] = lnp_pv.plen;
        arp_pref[ti] = lnp_pv.pref;
        arp_pgen++;
        lnp_tsnd[ti] = lnp_pv.tsnd;
        if (lnp_pv.tsnd < LNP_SNDS && lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> lnp_pv.tsnd) & 1u))
            t->p[P_LEVEL] = lnp_mix_lv[lnp_pv.tsnd], t->p[P_PAN] = lnp_mix_pn[lnp_pv.tsnd];   /* (2.0: its level as
                                                          * kept while lent: SOUNDS' KNOB 3 on it meanwhile) */
        lnp_hush = (uint8_t)((lnp_hush & ~bit) | (lnp_pv.hush & bit));
    }
    if (t == TSEL)
        sync_reload = 1;
}
static void lnp_ccm_off(uint32_t t);
/* (2.0, QA VIBE D9) place n, on no player: its level and pan kept as MIX's rows (E30), until SAVE */
UI_SMALL static void lnp_mix_put(uint32_t n, int32_t lv, int32_t pn)
{
    if (n >= LNP_SNDS || lnp_cur == LNP_NONE)
        return;
    if (lnp_mix_k != lnp_cur + 1u)
        lnp_mix_k = (uint8_t)(lnp_cur + 1u), lnp_mix_has = 0, lnp_mix_mom = 0;
    lnp_mix_lv[n] = (int8_t)(lv & 127);
    lnp_mix_pn[n] = (int8_t)clamp(pn, -64, 63);
    lnp_mix_has |= (uint16_t)(1u << n);
    lnp_mix_mom &= ~(3u << (2u * n));
}
UI_SMALL static void lnp_pv_keep(void)                   /* (1.2) the sound heard stays: that track's sound now */
{
    if (lnp_pv.on && lnp_cur == lnp_pv.cur && lnp_scene == lnp_pv.scn && lnp_pv.trk < NPART) {
        uint32_t t, n = lnp_pv.snd, dup = 0, o;
        for (t = 0; n < LNP_SNDS && t < NPART; t++)
            dup |= t != lnp_pv.trk && lnp_tsnd[t] == n && !trk[t].p[P_MUTE];
        if (dup) {                                       /* (2.0, QA QF-37: a sound on one player only: the one that */
            lnp_pv_end(1);                               /* holds it already, chosen there; the heard one given back) */
            lnp_play_place(n);
            return;
        }
        o = lnp_pv.tsnd;
        if (o < LNP_SNDS && o != n) {                    /* (2.0, QA VBF-SCR-2: the sound it leaves keeps its level and
                                                          * pan until SAVE, as SELECT's way does it: lnp_snd_on, E30) */
            if (lnp_mix_k != lnp_cur + 1u)
                lnp_mix_k = (uint8_t)(lnp_cur + 1u), lnp_mix_has = 0, lnp_mix_mom = 0;
            lnp_mix_lv[o] = (int8_t)(lnp_pv.p[P_LEVEL] & 127);
            lnp_mix_pn[o] = (int8_t)clamp(lnp_pv.p[P_PAN], -64, 63);
            lnp_mix_has |= (uint16_t)(1u << o);
            lnp_mix_mom &= ~(3u << (2u * o));
        }
        if (n < LNP_SNDS && lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u))   /* (... and the one it takes */
            trk[lnp_pv.trk].p[P_LEVEL] = lnp_mix_lv[n], trk[lnp_pv.trk].p[P_PAN] = lnp_mix_pn[n];   /* as it was left) */
        lnp_ccm_off(lnp_pv.trk);
        lnp_tsnd[lnp_pv.trk] = (uint8_t)n;
        if (lnp_pv.trk == song.sel && n < LNP_SNDS)
            lnp_place = (uint8_t)n;                      /* (the chosen sound: the one the keys play) */
    }
    lnp_pv_end(0);
}

static lnp_snd_t lnp_snd_gone;                   /* (lnp_capture's: a place's record kept, off the stack) */
/* (2.0, QA Web M2, the coordinator) CC 7 / CC 10 over MIDI are momentary, as the tempo ALGORITHM moves: not "unsaved",
 * SAVE / STORE writes them (lnp_seq.h lnp_ccm_on, set in seq.c midi_cc). The place each track holds, taken for the
 * values MIDI set since the last look */
UI_SMALL static void lnp_ccm_bind(void)
{
    uint32_t t, m;
    fm1_irq_off();
    m = lnp_ccm_new;
    lnp_ccm_new = 0;
    fm1_irq_on();
    for (t = 0; t < NTRK; t++)
        if ((m >> t) & 1u)
            lnp_ccm_pl[t] = (uint8_t)(t == TRK_DRUM ? LNP_PL_DRUM : lnp_tsnd[t]);
}
UI_SMALL static void lnp_ccm_off(uint32_t t)            /* track t's: gone (another sound on it, another song) */
{
    fm1_irq_off();
    lnp_ccm_on &= (uint8_t)~(3u << (2u * (t % NTRK)));
    lnp_ccm_new &= (uint8_t)~(1u << (t % NTRK));
    fm1_irq_on();
}
static const int16_t *lnp_ccm_val(uint32_t t, uint32_t b)   /* what CC 7 (b 0) / CC 10 (b 1) set on track t */
{
    return b ? &trk[t % NTRK].p[P_PAN] : t == TRK_DRUM ? &song.g[G_DRLVL] : &trk[t % NTRK].p[P_LEVEL];
}
static int lnp_ccm_holds(uint32_t t, uint32_t b)         /* 1: track t's level / pan still as MIDI set it */
{
    return ((lnp_ccm_on >> (2u * t + b)) & 1u) && *lnp_ccm_val(t, b) == lnp_ccm_v[t][b];
}
/* a capture s of song k (o: as stored) with the values MIDI set put back as stored */
UI_SMALL static void lnp_ccm_back(lnp_song_t *s, const lnp_song_t *o, uint32_t k)
{
    uint32_t t, b, n;
    lnp_ccm_bind();
    for (t = 0; t < NTRK; t++)
        for (b = 0; b < 2u; b++)
            if (lnp_ccm_holds(t, b) && (n = lnp_ccm_pl[t]) == (t == TRK_DRUM ? LNP_PL_DRUM : lnp_tsnd[t]) &&
                n <= LNP_PL_DRUM)
                lnp_sp_set(&s->snd[n], b ? P_PAN : P_LEVEL, LNP_SP(&o->snd[n], b ? P_PAN : P_LEVEL));
    if (lnp_mix_k != k + 1u)
        return;
    for (n = 0; n < LNP_SNDS; n++)                       /* (the places off the players, as they were left: lnp_snd_on) */
        if (((lnp_mix_has >> n) & 1u) && n != lnp_tsnd[0] && n != lnp_tsnd[1] && n != lnp_tsnd[2])
            for (b = 0; b < 2u; b++)
                if ((lnp_mix_mom >> (2u * n + b)) & 1u)
                    lnp_sp_set(&s->snd[n], b ? P_PAN : P_LEVEL, LNP_SP(&o->snd[n], b ? P_PAN : P_LEVEL));
}
UI_SMALL static void lnp_capture(lnp_song_t *s, uint32_t k)     /* the tracks as they are now -> s (its name kept) */
{
    uint32_t i, j;
    if (!s->name[0]) {                                   /* a new song: no name yet (Jim O3; shown as its slot) */
        memset(s->name, 0, sizeof s->name);
        s->name[0] = ' ';
    }
    s->used = LNP_USED;
    s->ver = LNP_VER5;
    s->np = P_COUNT;
    s->root = (uint8_t)trk[0].p[P_ROOT];
    s->scale = (uint8_t)trk[0].p[P_SCALE];
    s->sig = lnp_sig_now < LNP_NSIG ? lnp_sig_now : 0u;
    s->rsv0[0] = (uint8_t)lnp_entm, s->rsv0[1] = (uint8_t)(lnp_entm >> 8);   /* (1.1: ENTRY) */
    s->rsv1[0] = lnp_dtw_row;                            /* (2.4, Jim: the drums' tuning the bank's, lnp_dtw.c) */
    s->rsv1[1] = lnp_dtw_row ? lnp_dtw_sig(lnp_dtw_row - 1u) : 0u;   /* (its signature, Auditor M1) */
    s->bpm = song.g[G_BPM];
    s->swing = song.g[G_SWING];
    lnp_lay_apply(s, k);                                 /* (2.0, E7: a LAYER made on the unit) */
    lnp_mix_apply(s, k);                                 /* (2.0, E30: the levels of the sounds off the players) */
    lnp_smp_cap = 1;
    for (i = 0; i < NPART; i++)                          /* each track into the sound it came from (phase 3: the */
        if (lnp_tsnd[i] < LNP_SNDS && !(lnp_pv.on && lnp_pv.trk == i) && lnp_bun_lent() != i) {   /* others, and the silent tracks, stay as
                                                         * stored; QA QW-V20-E22: one SOUNDS lends to KNOB 1's browsing too) */
            lnp_snd_t *d = &s->snd[lnp_tsnd[i]];
            int32_t ol = LNP_SP(d, P_LEVEL), op = LNP_SP(d, P_PAN);
            int gone = d->kind == LNP_SND_PART && lnp_snd_kind(s, lnp_tsnd[i]) != LNP_SND_PART;
            if (gone)                                    /* (2.0, QA QW-V20-E9, E18: a USER sound erased, played as */
                lnp_snd_gone = *d;                       /* INIT: its reference kept, not the INIT; its mix taken) */
            lnp_snd_from(d, i);
            if (gone) {
                int32_t lv = LNP_SP(d, P_LEVEL), pn = LNP_SP(d, P_PAN);
                *d = lnp_snd_gone;
                lnp_sp_set(d, P_LEVEL, lv);
                lnp_sp_set(d, P_PAN, pn);
            }
            lnp_pat_from(s, lnp_tsnd[i], i);
            if (ol == LNP_LV5_OWN && LNP_SP(d, P_LEVEL) == LNP_LV_DEF)
                lnp_sp_set(d, P_LEVEL, LNP_LV5_OWN);     /* (2.0: its own level and pan, as lnp_sound_put gave them: */
            if (op == LNP_PAN_OWN && !LNP_SP(d, P_PAN))  /* still its own; choosing a sound is not an edit) */
                lnp_sp_set(d, P_PAN, LNP_PAN_OWN);
        }
    lnp_smp_cap = 0;
    lnp_snd_from(&s->snd[LNP_PL_DRUM], TRK_DRUM);       /* (2.0: the song's own drums; their mute, rehearsal's) */
    lnp_sp_set(&s->snd[LNP_PL_DRUM], P_MUTE, lnp_drmute);
    (void)j;
}

/* a song's sound into track t: engine, every value (its pattern parameters stay the track's: the sequencer is not
 * the song's), as up_load_to does it (the old sound fades, the ISR never sees half a sound) */
UI_SMALL static int lnp_sound_put(track_t *t, uint32_t np, const lnp_snd_t *d, int cut)   /* (1.1: 1, a synth sound put) */
{
    int16_t v[P_NALL];
    uint32_t i;
    if (is_drum(t)) {
        if (d->kind != LNP_SND_DRUM)
            return 0;
        for (i = 0; i < P_COUNT; i++) {                  /* (by count, as up_values: the kit the stored P_E0, 0.6's P_AT
                                                          * before it; one missing keeps the track's) */
            const param_desc_t *pd = i == P_E0 ? &DRUM_KIT_DESC : i < P_E0 ? &TP[i] : 0;
            uint32_t k = i == P_E0 ? np - 8u : i;
            v[i] = pd && np >= 8u && np <= UP_PMAX && k < np && (i == P_E0 || i < np - 8u) &&
                           (!param_kept(i) || i == P_LEVEL || i == P_PAN || i == P_TFLT)
                       ? (int16_t)clamp(LNP_SP(d, k), pd->min, pd->max)
                       : t->p[i];   /* (the level too, as the synths'; 2.6.3, QA F263-1: the drums' FILTER, stored, never
                                     * read: it went to the next bank and its own did not come back) */
        }
        fm1_irq_off();
        for (i = 0; i < P_COUNT; i++)
            t->p[i] = v[i];
        fm1_irq_on();
        if (t == TDRUM)
            lnp_drlink_own();                            /* (2.3, QA C-04: the sound's own, was lnp_drlink) */
        return 0;
    }
    if (d->kind != LNP_SND_PART || d->engine >= NENGINES)
        return 0;
    {   /* (1.1, Jim 2026-12-11) the sound by reference: its USER sound, or its factory preset (a retired engine's: the
         * sound it is now), as they are now; the song's own on it (lnp_song_prm). (1.4.1, the songs as references:
         * lnp_song4.h) neither there, an erased USER sound, a preset gone: its engine's INIT */
        uint32_t e = d->engine, pi = d->preset, su = lnp_su(d);
        int u = su && su <= UP_SLOTS && up_used(su - 1u);
        if (!su)
            lnp_fac_live(&e, &pi);
        if (!u && (su || pi >= ENGINES[e % NENGINES]->npresets))
            pi = eng_init_pi(e);
        (void)cut;                                       /* (as before: up_load_to, apply_preset_to fade the old one) */
        lnp_arp_own(t);
        if (u) {
            up_load_to(t, su - 1u);
        } else {
            if (e != t->eng_req)
                set_engine_of(t, e);
            apply_preset_to(t, pi);
        }
        fm1_irq_off();
        for (i = 0; i < P_COUNT && np >= 8u && np <= UP_PMAX; i++)
            if ((lnp_song_prm(i) || lnp_song_arp(i, d)) && i < np - 8u &&
                !(i == P_LEVEL && LNP_SP(d, i) == LNP_LV5_OWN) && !(i == P_PAN && LNP_SP(d, i) == LNP_PAN_OWN))
                t->p[i] = (int16_t)clamp(LNP_SP(d, i), TP[i].min, TP[i].max);   /* (2.0: a level / pan the sound's own) */
        if (LNP_SP(d, P_LEVEL) == LNP_LV5_OWN)          /* (2.0: the sound's own level and pan, the defaults: a player */
            t->p[P_LEVEL] = LNP_LV_DEF;                 /* reused never keeps the sound before's, as MIX shows them) */
        if (LNP_SP(d, P_PAN) == LNP_PAN_OWN)
            t->p[P_PAN] = 0;
        fm1_irq_on();
        return 1;
    }
}
UI_SMALL static void lnp_sound_to(track_t *t, const lnp_song_t *s, const lnp_snd_t *d, int cut)
{
    if (lnp_sound_put(t, s->np, d, cut))
        lnp_pat_to(trk_index(t), s, (uint32_t)(d - s->snd));
}

/* (LIVEnPERF 1.1, Jim 2026-12-11: DIGITAL and GRAIN retired, LOFI + TRIO = CHIP) a factory sound of a retired engine
 * as it is now: TRIO's are CHIP's from CHIP_TRIO0 on, as they were; DIGITAL's and GRAIN's the nearest sound of another
 * engine (by their order in the old tables; Jim: DIGITAL to FM6, GRAIN to SAMPLE, or the nearest). 1: it moved */
typedef struct {
    uint8_t e;
    char n[11];
} lnp_near_t;
static const lnp_near_t LNP_NEAR_DIG[] = {
    {ENGI_TINE, "STAGE EP"}, {ENGI_FM6, "TINE EP"}, {ENGI_TINE, "REED EP"}, {ENGI_CLAV, "FUNK CLAV"},
    {ENGI_TINE, "BELL EP"}, {ENGI_TINE, "SUITCASE"}, {ENGI_FM6, "GLASS BELL"}, {ENGI_FM6, "GLASS BELL"},
    {ENGI_PHYS, "MODAL BAR"}, {ENGI_PHYS, "THUMB PNO"}, {ENGI_FM6, "GLASS BELL"}, {ENGI_FM6, "SOFT PAD"},
    {ENGI_FM6, "ROUND BASS"}, {ENGI_PHYS, "STEEL PAN"}, {ENGI_PHYS, "VIBRA BAR"}, {ENGI_FM6, "GLASS BELL"},
    {ENGI_FM6, "WOOD BARS"}, {ENGI_PHYS, "PHYS HARP"}, {ENGI_PHYS, "PLUCK BASS"}, {ENGI_PHYS, "CHIMES"},
    {ENGI_FM6, "NYLON PICK"}, {ENGI_FM6, "TINE EP"},
};   /* RHODES, DX RHODES, WURLI, CLAV, M1 PIANO, AFRO KEYS, TRAP BELL, MUSIC BOX, MARIMBA, KALIMBA, PLUGG BELL,
      * GLASS PAD, FM BASS, STEEL DRUM, GLOCKEN, CELESTA, XYLOPHONE, HARP, BASS GTR, TUBE BELL, FM PLUCK, FM GRAND */
static const lnp_near_t LNP_NEAR_GRN[] = {
    {ENGI_SAMPLE, "LOFI KEYS"}, {ENGI_PHYS, "VIBRA BAR"}, {ENGI_SAMPLE, "LOFI FLUTE"}, {ENGI_STRINGS, "BIG STRING"},
    {ENGI_DCO, "PULSE HAZE"}, {ENGI_PHYS, "TANPURA"}, {ENGI_SAMPLE, "GRAND PNO"}, {ENGI_SAMPLE, "HORN STAB"},
};   /* LOFI CLOUD, VIBE HAZE, FLUTE DUST, STR CLOUD, SHIMMER, DRONE, PNO FREEZE, HORN CLOUD */
#if !LNP_OPS4
/* (2.7, Jim 2026-12-23: OPS4 retired) its 11 in its order, each J-DX7's nearest */
static const lnp_near_t LNP_NEAR_OPS4[] = {
    {ENGI_FM6, "ROUND BASS"}, {ENGI_FM6, "ROUND BASS"}, {ENGI_FM6, "FM SLAP"}, {ENGI_FM6, "TINE EP"},
    {ENGI_FM6, "CRYSTAL EP"}, {ENGI_FM6, "FM VIBES"}, {ENGI_FM6, "BRASS SECT"}, {ENGI_FM6, "GLASS BELL"},
    {ENGI_FM6, "GLASS BELL"}, {ENGI_FM6, "WOOD BARS"}, {ENGI_FM6, "TINE EP"},
};   /* HOUSE BASS, FM BASS, SLAP BASS, FM EP, HOUSE PNO, AFRO KEYS, FM BRASS, TUBE BELL, MUSIC BOX, FM MARIMBA, INIT */
#endif
#if !LNP_WAVE
/* (after 2.7, Jim 2026-12-24: WAVE off the FM-1) its 10 in its order, each the nearest there is: none has its tables'
 * sweep or its vector; the kind of sound and its place in a song are kept */
static const lnp_near_t LNP_NEAR_WAVE[] = {
    {2, "PHASE PAD"}, {ENGI_LA, "DREAM BELL"}, {2, "RESO LEAD"}, {ENGI_LA, "VOX PAD"}, {2, "RESO PAD"},
    {2, "DIGI BASS"}, {ENGI_LA, "GLASS KEYS"}, {ENGI_DCO, "SLOW DAWN"}, {2, "ICE BELL"}, {2, "INIT"},
};   /* WAVE PAD, DIGI BELL, SYNC WAVE, CHOIR WAVE, VECTOR PAD, RESO BASS, DIGI KEYS, SLOW PWM, GLASS WAVE, INIT */
#endif
#if !LNP_CHIP
/* (2.7, Jim 2026-12-23: CHIP retired) its 23 in its order: the consoles' eight, TRIO's fourteen, INIT. The pulses and
 * the three-oscillator sounds have a near one; the chip arpeggios, the RAM waves and the one-key chords have none */
static const lnp_near_t LNP_NEAR_CHIP[] = {
    {0, "PWM LEAD"}, {0, "PLUGG BASS"}, {0, "TRAP PLUCK"}, {0, "SUB BASS"}, {0, "SYN BRASS"}, {0, "G-FUNK LD"},
    {0, "FAT LEAD"}, {ENGI_NOISE, "NZ ARCADE"},
    {0, "SAW BASS"}, {ENGI_SUPERSAW, "SAW STAB"}, {ENGI_SUPERSAW, "SAW STAB"}, {ENGI_SUPERSAW, "SAW STAB"},
    {ENGI_SUPERSAW, "SAW STAB"}, {ENGI_SUPERSAW, "WARM SAWS"}, {0, "HARD SYNC"}, {ENGI_SUPERSAW, "DETUNE LD"},
    {ENGI_REED, "MASTER ACC"}, {ENGI_SUPERSAW, "HYPER PAD"}, {0, "SYN BRASS"}, {0, "PWM LEAD"},
    {ENGI_SUPERSAW, "SAW STAB"}, {0, "ATMOS PAD"}, {0, "INIT"},
};   /* GAME LEAD, PULSE BASS, 8BIT ARP, TRI BASS, CHIP CHORD, 1BIT BEEP, WAVE LEAD, CHIP NOISE, FAT BASS, MIN STAB,
      * MIN7 STAB, RAVE STAB, DUB CHORD, SAW PAD, SYNC LEAD, HOOVER, ACCORDION, ENSEMBLE, 80S POLY, SQR LEAD,
      * POWER STAB, PULSE PAD, INIT */
#define LNP_CHIP_TRIO0 8u         /* (TRIO's fourteen: CHIP's from here on, eng_chip.c CHIP_TRIO0) */
#endif
UI_SMALL static uint32_t lnp_preset_named(uint32_t e, const char *n)
{
    uint32_t p;
    for (p = 0; p < ENGINES[e]->npresets; p++)
        if (str_eq(ENGINES[e]->presets[p].name, n))
            return p;
    return 0;
}
UI_SMALL static int lnp_fac_live(uint32_t *e, uint32_t *p)
{
    const lnp_near_t *m = 0;
#if LNP_CHIP
    if (*e == ENGI_TRIO) {
        *e = ENGI_CHIP;
        *p = *p < ENG_TRIO.npresets ? *p + CHIP_TRIO0 : 0u;
        return 1;
    }
#else
    if (*e == ENGI_TRIO)
        *e = ENGI_CHIP, *p = *p < 14u ? *p + LNP_CHIP_TRIO0 : NELEM(LNP_NEAR_CHIP) - 1u;
    if (*e == ENGI_CHIP)
        m = &LNP_NEAR_CHIP[*p < NELEM(LNP_NEAR_CHIP) ? *p : NELEM(LNP_NEAR_CHIP) - 1u];
    else
#endif
    if (org_fac_live(e, p))                              /* (2.6: J-B3's 9..15 are J-FISA's) */
        return 1;
    if (*e == ENGI_DIGITAL)
        m = *p < NELEM(LNP_NEAR_DIG) ? &LNP_NEAR_DIG[*p] : 0;
    else if (*e == ENGI_GRAIN)
        m = *p < NELEM(LNP_NEAR_GRN) ? &LNP_NEAR_GRN[*p] : 0;
#if !LNP_OPS4
    else if (*e == ENGI_OPS4)
        m = &LNP_NEAR_OPS4[*p < NELEM(LNP_NEAR_OPS4) ? *p : NELEM(LNP_NEAR_OPS4) - 1u];
#endif
#if !LNP_WAVE
    else if (*e == ENGI_WAVE)
        m = &LNP_NEAR_WAVE[*p < NELEM(LNP_NEAR_WAVE) ? *p : NELEM(LNP_NEAR_WAVE) - 1u];
#endif
    else if (!m)
        return 0;
    *e = m ? m->e : eng_live(*e);
    *p = m ? lnp_preset_named(*e, m->n) : 0u;
    return 1;
}
/* a part whose sound names a retired engine (a song, a USER sound, the last session, the editor...): TRIO's values
 * into CHIP's order, the same sound; DIGITAL's and GRAIN's the nearest factory sound (a USER one: the engine's first),
 * said once. From the main loop (lnp_poll), as lnp_smp_fb */
UI_SMALL static void lnp_retired(void)
{
    uint32_t tr, e, p, i;
    char b[24];
    for (tr = 0; tr < NPART; tr++) {
        track_t *t = &trk[tr];
        int16_t q[8];
        e = t->eng_req % NENGINES;
        if (org_reg_live(e, t->p[P_E0])) {               /* (2.6: engine 7 with a combo registration, J-FISA's, however it
                                                          * came: the same sound) */
            uint32_t pi = t->preset;
            fm1_irq_off();
            t->p[P_E0] -= 16;
            e = ENGI_DRAWBAR, t->preset = (uint8_t)(org_fac_live(&e, &pi) ? pi : 0u);
            t->eng_req = ENGI_FISA;
            fm1_irq_on();
            if (t == TSEL)
                sync_reload = 1;
            continue;
        }
        if (!ENG_HIDDEN(e))
            continue;
#if LNP_CHIP
        if (e == ENGI_TRIO) {
            for (i = 0; i < 8u; i++)
                q[i] = t->p[P_E0 + i];
            fm1_irq_off();
            t->p[P_E0] = (int16_t)(CHIP_SID + (q[4] & 3));   /* CHIP: SID + TRIO's MODE */
            t->p[P_E1] = q[0], t->p[P_E2] = q[1], t->p[P_E3] = q[2], t->p[P_E4] = q[3];
            t->eng_req = ENGI_CHIP;
            t->preset = (uint8_t)(t->preset < ENG_TRIO.npresets ? t->preset + CHIP_TRIO0 : 0u);
            fm1_irq_on();
            if (t == TSEL)
                sync_reload = 1;
            continue;
        }
#endif
        p = t->user ? 0xFFu : t->preset;
        i = e;                                           /* (the retired one, said) */
        if (!lnp_fac_live(&e, &p) || p == 0xFFu)
            p = LNP_LIVE_P(e), e = eng_live(e);
        set_engine_of(t, e);
        apply_preset_to(t, p);
        str_cpy(b, ENGINES[e]->presets[p % ENGINES[e]->npresets].name, 12);
        str_cpy(b + str_len(b), i == ENGI_DIGITAL ? " (WAS DIGITAL)" : i == ENGI_GRAIN ? " (WAS GRAIN)" : i == ENGI_OPS4 ? " (WAS OPS4)" :
                !LNP_WAVE && i == ENGI_WAVE ? " (WAS WAVE)" : " (WAS CHIP)", 15);
        ui_message(b);
        ui.msg_t = 120;
    }
}

/* (0.7) song s's sound n, 0..15: its kind (a reference: a synth sound while its preset or user slot is there) */
UI_SMALL static uint32_t lnp_snd_kind(const lnp_song_t *s, uint32_t n)   /* (2.0: 16 equal places; LNP_PL_DRUM the drums) */
{
    const lnp_snd_t *d = n <= LNP_PL_DRUM ? &s->snd[n] : 0;
    uint32_t su, e, p;
    if (!d || d->kind != LNP_SND_PART || n == LNP_PL_DRUM)
        return d ? d->kind : LNP_SND_EMPTY;
    if ((su = lnp_su(d)) != 0u)                          /* (by reference, as 1.4's 8..16: a USER sound erased, a */
        return su <= UP_SLOTS && up_used(su - 1u) ? LNP_SND_PART : LNP_SND_EMPTY;   /* preset gone: empty) */
    e = d->engine, p = d->preset;
    lnp_fac_live(&e, &p);                                /* (1.1: a retired engine's: the sound it is now) */
    return e < NENGINES && p < ENGINES[e]->npresets ? LNP_SND_PART : LNP_SND_EMPTY;
}
/* song s's sound n into track t (a reference: its preset or user sound, as PRESETS loads it) */
/* (2.7: and a SLICE sound without BREAK.) (1.1, Jim 2026-12-11) a SAMPLE sound whose set is not installed (its example not in a user slot, eng_sample.c
 * smp_res) plays FM6's TINE EP instead, never silence on stage, and says so: however it came (a song, PRESETS, USER,
 * the editor, the last session). Not while EDIT shows that sound (a SET being picked: only the message, once). From
 * the main loop (lnp_poll): set_engine_of turns the audio off and on */
static uint8_t lnp_smp_warned;                   /* (lnp_smp_fb_on: lnp_seq.h) */
/* what engine e's sound with si in P_E0 plays and no slot has: its name (SAMPLE's set; 2.7: SLICE's BREAK, its audio
 * out of the program, for SRC BREAK or an empty USR), else 0 */
UI_SMALL static const char *lnp_smp_miss(uint32_t e, uint32_t si)
{
    const engine_t *g = ENGINES[e % NENGINES];
#if FELUCCA_SLICE
    if (g == &ENG_SLICE)
        return si > SMP_USER_SLOTS || slc_src(si & 3u) ? 0 : SLC_BREAK_NAME;
#endif
    return g == &ENG_SAMPLE && si < SMP_NSETS && smp_res(si) >= SMP_NALL ? SMP_SET_NAMES[si] : 0;
}
static int lnp_smp_out(const track_t *t)
{
    return lnp_smp_fb_on && !is_drum(t) && lnp_smp_miss(t->eng_req, (uint32_t)t->p[P_E0]) != 0;
}
UI_SMALL static void lnp_smp_unsub(uint32_t tr)         /* track tr's own sound again, not TINE EP for a SAMPLE one */
{
    uint32_t n = str_len(ui.msg);
    lnp_smp_sub &= (uint8_t)~(1u << tr);
    if (ui.msg_t && n >= 14u && str_eq(ui.msg + n - 14u, " NOT INSTALLED"))
        ui.msg_t = 0, ui.force = 1;                      /* (2.1, QA L21-01: its notice goes with it, PRESETS' next row) */
}
UI_SMALL static void lnp_smp_fb(void)
{
    uint32_t tr;
    char b[24];
    for (tr = 0; tr < NPART; tr++) {
        int ed;
        if (!lnp_smp_subbed(tr) && ((lnp_smp_sub >> tr) & 1u))
            lnp_smp_unsub(tr);                           /* (another sound picked since: a save keeps that one) */
        if (!lnp_smp_out(&trk[tr])) {
            lnp_smp_warned &= (uint8_t)~(1u << tr);
            continue;
        }
        ed = tr == song.sel && ((!ui.home && cur_page()->fam == FAM_EDIT) || lnp_ed_on);   /* (1.1: the web
                                                          * editor on it too: its SET kept, Web Developer) */
        if (ed && (lnp_smp_warned & (1u << tr)))
            continue;
        str_cpy(b, lnp_smp_miss(trk[tr].eng_req, (uint32_t)trk[tr].p[P_E0]), 9);
        str_cpy(b + str_len(b), " NOT INSTALLED", 15);
        ui_message(b);
        ui.msg_t = 120;
        lnp_smp_warned |= (uint8_t)(1u << tr);
        if (!ed)
            set_engine_of(&trk[tr], ENGI_FM6), lnp_smp_sub |= (uint8_t)(1u << tr);   /* (its first preset: TINE EP) */
    }
}
UI_SMALL static void lnp_snd_to(track_t *t, const lnp_song_t *s, uint32_t n, int cut)
{
    if (n <= LNP_PL_DRUM)
        lnp_sound_to(t, s, &s->snd[n], cut);
}

static int lnp_unsaved(void), lnp_unsaved_own(void), lnp_unsaved_snd(void);
static uint32_t lnp_cap_crc(void);
/* v0.3: the sixteenth the next phrase of QUANT's bars starts on (bars: that many instead, 0: QUANT's); on its first
 * sixteenth already (a press a little late), this one: now */
UI_SMALL static uint32_t lnp_bar_at(uint32_t bars)
{
    static const uint8_t QB[4] = {1, 1, 2, 4};
    uint32_t p = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG] * (bars ? bars : QB[lnp_quant & 3u]), s = lnp_six();
    return s % p ? (s / p + 1u) * p : s;
}
/* the fill over the last beat before part n (its FILL on, the drums playing, a sixteenth still to come) */
UI_SMALL static void lnp_fill_arm(uint32_t n)
{
    uint32_t s = lnp_six(), f = lnp_qat > 4u ? lnp_qat - 4u : 0u;
    lnp_fill_s = LNP_S_NONE;
    if (n >= LNP_SCN || !(lnp_scn[n].col & 0x80u) || TDRUM->p[P_MUTE] || lnp_qat <= s + 1u)
        return;
    lnp_fill_e = lnp_qat;
    lnp_fill_s = f > s ? f : s + 1u;
}
/* a place in the set holding song k; lnp_at: k's place, the one given if it holds k, else its first (-1: none) */
UI_SMALL static int lnp_at_ok(uint32_t at, uint32_t k)
{
    return at < lnp_set.n && lnp_set.slot[at] == k;
}
UI_SMALL static int32_t lnp_at(uint32_t k, uint32_t at)
{
    uint32_t i;
    if (k == LNP_NONE)
        return -1;
    if (lnp_at_ok(at, k))
        return (int32_t)at;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return (int32_t)i;
    return -1;
}
/* (2.2, Auditor M1 of 2.1) a bank left while playing, the set not saved: the scenes it leaves wait in RAM (lnp_scn_pd)
 * for the set's save once stopped (lnp_midi.c: stopped, 1.5 s, quiet, out of Show), read meanwhile as stored (lnp_scn_of).
 * The same as kept: nothing to hold. (2.2, Auditor M-1 of 2.2) never the flash here: up to LNP_SCN_PN banks wait, the
 * one left last the newest; a fifth bank's edits in the same take: the oldest waiting dropped (its scenes read as stored
 * again), the newest edits kept, said ("PARTS LOST: <its name>", 2.3, Auditor L3 of 2.2: was "STOP TO KEEP PARTS",
 * read as "they will be kept"). Never bank k, the one being loaded: dropped, it came back without its edits (L3 a).
 * Also in Show (Auditor L-2b): RAM only, written when Show is left. Not kept over a power-off: what waits reaches the
 * flash only once stopped out of Show (Auditor L-2a: a trade-off, for the release notes) */
UI_SMALL static uint32_t lnp_scn_keep(uint32_t k)       /* the bank dropped + 1 (said by lnp_load_now), 0: none */
{
    lnp_scn_t sc[LNP_SCN];
    uint32_t i, lost = 0;
    if (lnp_cur >= LNP_SONGS)
        return 0;
    lnp_scn_read(lnp_cur, sc);
    if (!memcmp(sc, lnp_scn, sizeof sc))
        return 0;
    for (i = 0; i < lnp_scn_pn && lnp_scn_pk[i] != lnp_cur; i++)
        ;
    if (i == lnp_scn_pn && lnp_scn_pn == LNP_SCN_PN) {   /* (full: the oldest dropped, not k: no entry twice, so the */
        for (i = 0; i + 1u < lnp_scn_pn && lnp_scn_pk[i] == k; i++)   /* first or the second) */
            ;
        lost = lnp_scn_pk[i] + 1u;
    }
    if (i < lnp_scn_pn) {                                /* (out of its place; back as the newest, below) */
        lnp_scn_pn--;
        for (; i < lnp_scn_pn; i++) {                    /* (one down each; no memmove in the firmware's libc) */
            memcpy(lnp_scn_pd[i], lnp_scn_pd[i + 1], sizeof lnp_scn_pd[0]);
            lnp_scn_pk[i] = lnp_scn_pk[i + 1];
        }
    }
    memcpy(lnp_scn_pd[lnp_scn_pn], lnp_scn, sizeof lnp_scn_pd[0]);
    lnp_scn_pk[lnp_scn_pn++] = (uint8_t)lnp_cur;
    return lost;
}
#define LNP_PNK_TXT "PRESET EDIT NOT KEPT"
static uint8_t lnp_play_k;                               /* (2.7) GLO > PLAY: the knob turned last (0: QUANT, as it opens) */
#if LNP_LOAD
static const char *const LNP_LD_NAME[LNP_LD_N] = {"NORMAL", "SAFE", "MAX"};
UI_SMALL static uint32_t lnp_ld_notes(uint32_t ti, uint32_t mode)   /* (2.7) how many notes track ti's sound gives in a mode */
{
    const track_t *t = &trk[ti % NPART];
    uint32_t e = t->eng_req % NENGINES, c = trk_npoly(t, e), l = lnp_ld_lim(e, mode);
    return t->p[P_VOICE] == V_MONO || t->p[P_VOICE] == V_LEGATO ? 1u : l < c ? l : c;
}
/* (2.7, UX) a bank just loaded, in rehearsal: a preset whose stored CHORD has more notes than the mode gives it (a limit
 * of the mode, not of the engine) says so: "SAFE: 3 OF 4 NOTES"; 0: nothing to say. The hands' chords are not known */
UI_SMALL static int lnp_ld_ask(void)
{
    uint32_t i;
    for (i = 0; i < NPART && !lnp_show; i++) {
        uint8_t c[8];
        uint32_t n = lnp_ld_notes(i, lnp_ld_mode), a, m = lnp_ld_notes(i, LNP_LD_MAX);
        if (lnp_tsnd[i] == LNP_NONE || !trk[i].p[P_CHORD] || trk[i].p[P_VOICE] != V_POLY)
            continue;
        a = chord_notes(&trk[i], 60, c);
        if ((a = a < m ? a : m) > n) {
            char b[24];
            str_cpy(b, LNP_LD_NAME[lnp_ld_mode], sizeof b);
            str_cpy(b + str_len(b), ": ", 3);
            fmt_int(b + str_len(b), (int32_t)n);
            str_cpy(b + str_len(b), " OF ", 5);
            fmt_int(b + str_len(b), (int32_t)a);
            str_cpy(b + str_len(b), " NOTES", 7);
            ui_message(b);
            return 1;
        }
    }
    return 0;
}
#else
#define lnp_ld_ask() 0
#endif
UI_SMALL static void lnp_load_now(uint32_t k)
{
    const lnp_song_t *s = lnp_song(k);
    uint32_t i, lost = 0, pnk = 0, knk;
    char nm[13];
    if (!lnp_used(k))
        return;
    knk = (uint32_t)lnp_kit_drop();                      /* (2.5: a kit edited, not saved: gone with its bank) */
    lnp_entm = (uint16_t)(s->rsv0[0] | s->rsv0[1] << 8);
    if (lnp_hdr_t0) {                                    /* (SONG / NAME changed less than 1.5 s ago: kept first; the same
                                                         * song too, at another place of the set: Auditor P1) */
        if (!lnp_audio_busy() && !lnp_show)              /* (QA QF-44: Show never writes the flash; 2.3: nor COUNT IN) */
            lnp_put_hdr(lnp_cur);
        lnp_hdr_t0 = 0;
    }
    {
        uint32_t kp = s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM ? lnp_kit_real(LNP_SP(&s->snd[LNP_PL_DRUM], P_E0)) + 1u : 0u;
        lnp_dtw_row = lnp_dtw_is(s->rsv1[0], s->rsv1[1], kp) ? s->rsv1[0] : 0u;
        if (lnp_dtw_row && s->rsv1[1] != lnp_dtw_sig(lnp_dtw_row - 1u))
            lnp_dtw_kit[lnp_dtw_row - 1u] = (uint8_t)kp, settings_later = 1;   /* (2.5: the row its bank's kit's) */
    }
    lnp_dtw_new = 1;                                     /* (2.4: the bank's tuning, its row as saved, lnp_dtw.c; 2.5,
                                                          * Auditor L-3: after the bank before's header, on its own row) */
    if (lnp_hdr_man)                                     /* (2.4, QA G-2: MANUAL, a SONG / NAME change not saved: asked */
        lnp_hdr_man = 0, lnp_nm_for = LNP_NONE;          /* before, gone; the name read again as stored) */
    lnp_latch_off();                                     /* (8: the pedal's LATCH let go with the song) */
    lnp_lay_k = 0, lnp_lay_cp = LNP_NONE;               /* (2.0, E7: a LAYER not saved: gone, as the levels) */
    lnp_mix_k = 0;                                       /* (2.0, E30: the levels kept, gone with the song) */
    lnp_vol_k = 0;                                       /* (2.7: Show's volumes: this bank's as loaded) */
    lnp_ccm_off(0), lnp_ccm_off(1), lnp_ccm_off(2), lnp_ccm_off(TRK_DRUM);   /* (2.0, QA Web M2: MIDI's, with it) */
    if (lnp_set_dirty) {                                 /* (the scenes edited of the song before: kept) */
        if (!lnp_audio_busy() && !lnp_show)
            lnp_set_save();
        else
            lost = lnp_scn_keep(k);                       /* (2.2, Auditor M1 of 2.1, M-1, L-1, L-2b of 2.2: playing,
                                                          * counting in or in Show: RAM only, no flash write) */
    }
    song.g[G_BPM] = (int16_t)clamp(s->bpm, GP[G_BPM].min, GP[G_BPM].max);
    lnp_bpm_mom = -1;                                    /* (E28: the song's own tempo) */
    song.g[G_SWING] = (int16_t)clamp(s->swing, GP[G_SWING].min, GP[G_SWING].max);
    song.g[G_FILT] = 0, song.g[G_DUST] = 0, fx_space = 0;   /* (the STAGE knobs: each song starts clean) */
    lnp_scn_read(k, lnp_scn);
    if (s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM) {
        lnp_sound_to(TDRUM, s, &s->snd[LNP_PL_DRUM], 1);   /* (2.0: the song's own drums) */
    } else {                                             /* (QA QF-45, the contract's 6: none of its own, a v4 song: */
        static lnp_snd_t dd;                             /* the factory kit, default values, as its save writes them) */
        memset(&dd, 0, sizeof dd);
        dd.kind = LNP_SND_DRUM;
        for (i = 0; i < P_E0; i++)
            lnp_sp_set(&dd, i, TP[i].def);
        lnp_sound_put(TDRUM, s->np, &dd, 1);
    }
    lnp_drmute = (uint8_t)(s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM && LNP_SP(&s->snd[LNP_PL_DRUM], P_MUTE));
    lnp_cur = (uint8_t)k;
    lnp_tsnd[0] = lnp_tsnd[1] = lnp_tsnd[2] = LNP_NONE;
    lnp_ovr = 0;                                         /* (every sound loaded again: its own values) */
    for (i = 0; i < NPART; i++)                          /* (2.1, QA V21-05: a preset edited, not STOREd, is lost with */
        if (lnp_snd_edited(i))                           /* the bank (asked, or Show): its stored values back, its */
            pnk = 1, lnp_snd_forget(i);                           /* player free; no NOT SAVED for it in the next bank) */
    lnp_scene_apply(0, 1);
    for (i = 0; i < NPART; i++) {
        trk[i].p[P_ROOT] = (int16_t)(s->root % 12u);
        trk[i].p[P_SCALE] = (int16_t)clamp(s->scale, TP[P_SCALE].min, TP[P_SCALE].max);
    }
    lnp_sig_now = s->sig < LNP_NSIG ? s->sig : 0u;
    lnp_bgx = 1;                                         /* (1.0.1: another song, the background clock off) */
    lnp_cur = (uint8_t)k;
    LNP_T_MARK(4u, k);
    lnp_spos = k == lnp_cue && lnp_at_ok(lnp_qpos, k) ? lnp_qpos : lnp_at_ok(lnp_want, k) ? lnp_want :
               lnp_at_ok(lnp_spos, k) ? lnp_spos : LNP_NONE;   /* (the place the set gave it, if any) */
    lnp_qpos = lnp_want = LNP_NONE;
    lnp_cue = LNP_NONE;
    lnp_qsong = 0, lnp_qscn = LNP_NONE;
    lnp_fill_s = LNP_S_NONE;
    lnp_gen++;
    ui.force = 1;
    lnp_load_crc = LNP_ED_STAGING() ? LNP_CRC_LATER : lnp_cap_crc();   /* (what the load gave: not "unsaved", QA D1) */
    lnp_name(lost ? lost - 1u : k, nm);
    if (lost)                                            /* (2.2, M-1: a waiting bank's edits dropped: said, not the name;
                                                          * 2.3, Auditor L3: which one, lost: 23 characters at most) */
        ui_say(str_len(nm) < 12u ? "PARTS LOST: " : "PARTS LOST ", nm);
    else if (knk)                                        /* (2.5, UX: in rehearsal too, the question answered) */
        ui_message("KIT EDIT NOT KEPT");
    else if (pnk && lnp_show)
        ui_message(LNP_PNK_TXT);                         /* (2.5, UX: Show never asks; the bank's name is on STAGE) */
    else if (!lnp_ld_ask())                              /* (2.7: a stored chord of more notes than NOTES gives) */
        ui_say("BANK ", nm);
}
static int lnp_nsv_lost(void);
/* (2.1, QA fuzz, the coordinator) the bank waiting was asked for in rehearsal with something not saved already (NOT
 * SAVED answered, or a way that does not ask): it goes at its STOP / bar as before. Cued with nothing to lose (or in
 * Show), what is edited after it asks when it would load (lnp_cue_held) and before another is cued (lnp_nsv_hold) */
static uint8_t lnp_cue_ok;
/* a song asked for: at once when stopped, else at the next STOP (CUE) */
UI_SMALL static void lnp_go(uint32_t k)
{
    char nm[13];
    if (!lnp_used(k)) {
        lnp_want = LNP_NONE;
        return;
    }
    if (!song.playing) {
        lnp_load_now(k);
        return;
    }
    lnp_cue = (uint8_t)k;
    lnp_cue_ok = (uint8_t)(!lnp_show && lnp_nsv_lost());
    lnp_qpos = lnp_want, lnp_want = LNP_NONE;
    lnp_gen++;
    lnp_name(k, nm);
    if (lnp_quant && (lnp_show || (!lnp_set_dirty && !lnp_hdr_t0 && !lnp_unsaved()))) {   /* (v0.3 QUANT: on the bar;
                                                         * rehearsal with something not saved: at STOP, as before) */
        if (!lnp_qsong)
            lnp_qat = lnp_bar_at(0);
        lnp_qsong = 1, lnp_qscn = LNP_NONE;
        lnp_fill_s = LNP_S_NONE;
        ui_say("CUED: ", nm);
        return;
    }
    ui_say("NEXT: ", nm);
}
/* scene n of the loaded song: each part track its sound (loaded only when it changes: the same sound goes on
 * sounding) or silent, the drums on / off. cut: the notes playing cut (a song), else they end with their release */
UI_SMALL static void lnp_ovr_one(uint32_t t, uint32_t k, int32_t v)   /* v < 0: the track's own value back */
{
    uint32_t b = 1u << (t + 3u * k), p = LNP_OVR_P[k];
    if (v >= 0) {
        if (!(lnp_ovr & b)) {
            lnp_keep[t][k] = trk[t].p[p];
            lnp_ovr |= (uint16_t)b;
        }
        trk[t].p[p] = (int16_t)v;
    } else if (lnp_ovr & b) {
        trk[t].p[p] = lnp_keep[t][k];
        lnp_ovr &= (uint16_t)~b;
    }
}
UI_SMALL static uint32_t lnp_scn_link(const lnp_scn_t *sc)   /* the tracks linked and sounding (2 or more, else none) */
{
    uint32_t t, m = 0, c = 0;
    for (t = 0; t < NPART; t++)
        if (((sc->dry >> (3u + t)) & 1u) && sc->snd[t] < LNP_SNDS) {
            m |= 1u << t;
            c++;
        }
    return c >= 2u ? m : 0u;
}
UI_SMALL static int lnp_ringing(uint32_t t)               /* a voice of track t still sounding (its release too) */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (trk[t].v[i].active)
            return 1;
    return 0;
}
/* (2.0) the sound chosen when song s loads: PART 1's first, else its first sound (LNP_NONE: none) */
UI_SMALL static uint32_t lnp_load_place(const lnp_song_t *s, const lnp_scn_t *sc)
{
    uint32_t n = sc->snd[0];
    if (n < LNP_SNDS && s->snd[n].kind == LNP_SND_PART)
        return n;
    for (n = 0; n < LNP_SNDS && s->snd[n].kind != LNP_SND_PART; n++)
        ;
    return n < LNP_SNDS ? n : LNP_NONE;
}
static uint8_t lnp_sh_stay __attribute__((section(".bss.lnp_tail")));   /* (2.7.x, lnp_show_exit) the preset that plays
                                                         * and its LAYER, one edited: they stay, the edit with them */
static int lnp_snd_now(uint32_t t);
UI_SMALL static void lnp_scene_apply(uint32_t n, int cut)
{
    const lnp_song_t *s;
    const lnp_scn_t *sc;
    uint32_t t, adopt = 0, pl = LNP_NONE;
    if (lnp_cur == LNP_NONE || n >= LNP_SCN || lnp_scn[n].used != LNP_SCN_USED)
        return;
    s = lnp_song(lnp_cur);
    sc = &lnp_scn[n];
    if (!lnp_parts_on) {                                 /* (2.0, no T1 / T2 / T3: one sound chosen, on player 1; its
                                                         * LAYER beside it, lnp_play_place) */
        lnp_scene = (uint8_t)n;
        pl = lnp_sh_stay ? lnp_place : lnp_load_place(s, sc);
        for (t = 0; t < NPART; t++) {
            if (lnp_sh_stay && lnp_snd_now(t))
                ;
            else if (!cut && !trk[t].p[P_MUTE] && lnp_ringing(t) && lnp_tsnd[t] != pl) {
                lnp_hush |= (uint8_t)(1u << t);          /* (a part change: its notes ring out) */
                kh_release(&trk[t]);
                fm1_irq_off();
                trk_all_off(&trk[t]);
                fm1_irq_on();
            } else if (lnp_tsnd[t] != pl) {
                lnp_hush &= (uint8_t)~(1u << t);
                trk[t].p[P_MUTE] = 1;
            }
            if (lnp_tsnd[t] != pl && !(lnp_sh_stay && lnp_snd_now(t)))
                lnp_tsnd[t] = LNP_NONE;
            lnp_ovr_one(t, 0, -1), lnp_ovr_one(t, 1, -1), lnp_ovr_one(t, 2, -1);
        }
        if (!lnp_sh_stay)
            lnp_link = 0, lnp_place = LNP_NONE;
        if (pl != LNP_NONE && !lnp_sh_stay) {
            if (cut && lnp_tsnd[0] == LNP_NONE)
                lnp_puse[1] = lnp_puse[2] = 0, lnp_puse[0] = 0;   /* (a song: player 1 first) */
            lnp_play_place(pl);
        }
        TDRUM->p[P_MUTE] = (int16_t)(!(sc->drum & 1u) || lnp_drmute);   /* (the song's drums muted, apart) */
        if ((lnp_scn_groove(sc) != lnp_groove_now && (lnp_scn_groove(sc) || lnp_groove_now)) || (cut && !lnp_scn_groove(sc)) ||
            (cut && lnp_dsig && lnp_drum_hash() != lnp_dsig))   /* (2.3: a bank loaded: its groove as stored, not the */
            lnp_groove_put(lnp_scn_groove(sc));         /* GRID edited before; QA QF-46: a song with no groove: no steps of the one before) */
        LNP_T_MARK(3u, n);
        lnp_gen++;
        ui.force = 1;
        return;
    }
    for (t = 0; !lnp_show && t < NPART; t++)             /* (QA C11-2: a sound new on a track, a save would write it as
                                                         * the track has it: an empty one, a value the song's (the
                                                         * scale) where the web editor wrote another. Not an edit: a
                                                         * song saved before the part change is still saved; Show's
                                                         * part changes: lnp_show_exit) */
        adopt |= sc->snd[t] < LNP_SNDS && lnp_tsnd[t] != sc->snd[t] && lnp_snd_kind(s, sc->snd[t]) != LNP_SND_DRUM;
    adopt = adopt && !LNP_ED_STAGING() && lnp_load_crc != LNP_CRC_LATER && !lnp_unsaved();
    for (t = 0; t < NPART; t++) {
        uint32_t w = sc->snd[t];
        if (w < LNP_SNDS && lnp_snd_kind(s, w) != LNP_SND_DRUM) {   /* (an empty sound, a song made in the editor: the
                                                         * track keeps the sound it has and is it, so what is
                                                         * changed on it is captured and saved; QA D2) */
            if (lnp_tsnd[t] != w && lnp_snd_kind(s, w) == LNP_SND_PART) {
                lnp_ovr &= (uint16_t)~LNP_OVR_T(t);       /* (a new sound: its own arp and sends) */
                lnp_snd_to(&trk[t], s, w, cut);
            }
            lnp_tsnd[t] = (uint8_t)w;
            lnp_hush &= (uint8_t)~(1u << t);
            trk[t].p[P_MUTE] = 0;
        } else {
            if (!cut && !trk[t].p[P_MUTE] && lnp_ringing(t)) {   /* still sounding: no new notes, its notes released */
                lnp_hush |= (uint8_t)(1u << t);          /* and their tails ring out (a song: cut, muted at once) */
                kh_release(&trk[t]);
                fm1_irq_off();
                trk_all_off(&trk[t]);
                fm1_irq_on();
            } else {
                lnp_hush &= (uint8_t)~(1u << t);
                trk[t].p[P_MUTE] = 1;
            }
            lnp_tsnd[t] = LNP_NONE;
        }
        lnp_ovr_one(t, 0, sc->arp[t] && lnp_parts_on ? clamp(sc->arp[t] - 1, TP[P_AMODE].min, TP[P_AMODE].max) : -1);
        lnp_ovr_one(t, 1, (sc->dry >> t) & 1u && lnp_parts_on ? 0 : -1);   /* (bits 0..2; the parts hidden: the */
        lnp_ovr_one(t, 2, (sc->dry >> t) & 1u && lnp_parts_on ? 0 : -1);   /* sound's own arp and sends, 0.7) */
    }
    TDRUM->p[P_MUTE] = (int16_t)(!(sc->drum & 1u) || lnp_drmute);   /* (2.0: the song's drums muted, apart) */
    lnp_link = lnp_scn_link(sc);
    if ((lnp_scn_groove(sc) != lnp_groove_now && (lnp_scn_groove(sc) || lnp_groove_now)) ||
        (cut && lnp_scn_groove(sc) && lnp_dsig && lnp_drum_hash() != lnp_dsig))   /* (2.3: a song loaded: as stored) */
        lnp_groove_put(lnp_scn_groove(sc));             /* (7.1: none asked, none written: the steps left alone) */
    lnp_scene = (uint8_t)n;
    lnp_place = (uint8_t)(song.sel < NPART && lnp_tsnd[song.sel] < LNP_SNDS ? lnp_tsnd[song.sel] : LNP_NONE);
    if (adopt)                                           /* (2.0: the parts shown, the chosen sound the selected track's) */
        lnp_load_crc = lnp_cap_crc();
    LNP_T_MARK(3u, n);
    lnp_gen++;
    ui.force = 1;
}
/* phase 6: the scenes' colours, told apart on the small screen (a scene's own, or by its number: each new one another) */
static const uint16_t LNP_SCOL[8] = {RGB(110, 155, 224), RGB(108, 190, 140), RGB(227, 207, 92), RGB(224, 102, 74),
                                     RGB(208, 84, 112), RGB(183, 127, 196), RGB(111, 194, 201), RGB(216, 208, 196)};
static const char *const LNP_SCOLN[8] = {"BLUE", "GREEN", "YELLW", "ORANG", "RED", "PINK", "CYAN", "WHITE"};
UI_SMALL static uint32_t lnp_scn_col(uint32_t n)           /* scene n's colour, 0..7 */
{
    uint32_t c = n < LNP_SCN ? lnp_scn[n].col & 15u : 0u;   /* (bit 7: FILL, v0.3) */
    return c >= 1u && c <= 8u ? c - 1u : n || lnp_parts_on ? n % 8u : lnp_cur != LNP_NONE ? lnp_cur % 8u : 0u;   /* (1.1, Jim: a song */
}                                                          /* without a colour of its own, parts hidden: by its place) */
/* (1.1) song k's colour (its PART 1's, as kept with the set), 0..7, without loading it */
UI_SMALL static uint32_t lnp_song_col(uint32_t k)
{
    const lnp_scn_t *o = lnp_scn_of(k);                  /* (2.2, M1: waiting, else stored) */
    uint32_t c;
    if (k == lnp_cur)
        return lnp_scn_col(0);
    c = o ? o[0].col & 15u : 0u;
    return c >= 1u && c <= 8u ? c - 1u : k % 8u;
}
/* scene n's name (b holds 7; spaces at the end dropped), 0 when it has none */
UI_SMALL static uint32_t lnp_scn_name(uint32_t n, char *b)
{
    uint32_t i, l = 0;
    for (i = 0; i < 6u; i++) {
        char c = n < LNP_SCN ? lnp_scn[n].name[i] : 0;
        b[i] = c >= 32 && c < 127 ? c : ' ';
        if (b[i] != ' ')
            l = i + 1u;
    }
    b[l] = 0;
    return l;
}
UI_SMALL static void lnp_scene_go(uint32_t n)            /* scene n, heard at once, its name (or number) said */
{
    char b[8];
    uint32_t nm = lnp_scn_name(n, b);
    if (!nm)                                             /* no name: PART n, as on the band (C3-1) */
        str_cpy(b, "PART ", sizeof b), fmt_int(b + 5, (int32_t)n + 1);
    if ((lnp_quant & 3u) && !(lnp_quant & 0x80u) && song.playing && lnp_cur != LNP_NONE && n != lnp_scene) {   /* (v0.3
                                                         * QUANT: it waits for the bar) */
        uint32_t at = lnp_qscn == LNP_NONE ? lnp_bar_at(0) : lnp_qat;
        if (at != lnp_six()) {
            lnp_qat = at, lnp_qscn = (uint8_t)n;
            lnp_fill_arm(n);
            lnp_gen++;
            ui_say("CUED: ", b);
            return;
        }
    }
    if (lnp_qscn != LNP_NONE && n == lnp_scene)
        ui_message("PART KEPT");                         /* (the one playing asked again: nothing waits) */
    else
        ui_say(nm ? "PART " : "", b);
    lnp_qscn = LNP_NONE;
    lnp_fill_s = LNP_S_NONE;
    lnp_scene_apply(n, 0);
}
UI_SMALL static void lnp_scene_now(uint32_t n)           /* (v0.3) the part that waited, on its bar */
{
    lnp_qscn = (uint8_t)n;
    lnp_quant |= 0x80u;                                  /* (not queued again) */
    lnp_scene_go(n);
    lnp_quant &= 3u;
}
static uint32_t lnp_nsv;                                 /* the scene change held back (NOT SAVED), since */
/* (2.1, QA S21-10 / S21-11, the coordinator) "NOT SAVED: AGAIN TO GO" is answered only by the same control asking
 * for the same bank (lnp_nsv_key: who << 16 | where); any other control is a no (lnp_nsv_touch: a button, a key, a
 * pad, a fader, a knob, a pedal, a PC), the next bank change asks again. Who: lnp_nsv_src, set by each control just
 * before it asks for a bank (0: not said; LNP_NS_*, lnp_seq.h). Where: the set's place, or 0x8000 | the bank (BANKS) */
static uint32_t lnp_nsv_key, lnp_nsv_src;
static uint32_t lnp_sh_q;                                /* (2.5) lnp_stage.c: PRESET NOT SAVED: AGAIN, asked by HOME */
static uint8_t lnp_sh_ok;
static void lnp_sh_off(void);
/* (1.4.4, QA QF-04, the coordinator) a song picked without a question (the pedal's SONG- / SONG+ and PART#, a Program
 * Change, the SMK-37's < > and pads), in rehearsal with edits not saved: the first asks, as a part does; the same
 * again within 2 s goes. Show never asks (nothing there is kept). (2.1, QA fuzz) A bank waiting asked for over what was
 * not saved (lnp_cue_ok): another goes too; one cued with nothing to lose: another asks if something would be lost now */
static uint8_t lnp_cap_nobpm;                            /* (1.4.4) lnp_cap_crc: the tempo as saved (lnp_stage.c) */
/* (2.1, the coordinator on V21-04, found by Port on the VIBE) a preset edited and not STOREd is lost with the bank too
 * (a bank keeps its presets as stored, lnp_snd_edited), the bank itself saved or not: every bank change of rehearsal
 * that asks NOT SAVED asks for it as well, here, the one place they share (the levels' wheel on STAGE, the SMK's < >,
 * the pedal's and the remote's BANK- / BANK+, PART# and a PC, BANKS' and BANK LIST's SAVE / LOAD). Show never asks */
/* (2.7.x, Jim on the FM-1: the red mark for good, Show not entered, for a preset left before) only the sounds that play
 * now: the chosen one, its LAYER (T1..T3 with the parts shown). A preset left loses its edit (lnp_leave_held asks first,
 * lnp_left_drop), it marks and holds back nothing. The player + 1, 0: none */
UI_SMALL static int lnp_snd_now(uint32_t t)
{
    return lnp_parts_on || t == song.sel || ((lnp_link >> t) & 1u) || (lnp_tsnd[t] < LNP_SNDS && lnp_tsnd[t] == lnp_place);
}
UI_SMALL static int lnp_any_snd_edited(void)
{
    uint32_t i, t, s = song.sel < NPART ? song.sel : 0u;
    for (i = 0; i < NPART; i++) {                        /* (the chosen one first: it is the one named) */
        t = (s + i) % NPART;
        if (lnp_snd_now(t) && lnp_snd_edited(t))
            return (int)t + 1;
    }
    return 0;
}
static void trk_short_name(uint32_t c, char *b);         /* (ui_draw.c) */
UI_SMALL static const char *lnp_pend_name(void)          /* "UNSAVED: HARD STAB": which one it is */
{
    static char b[24] __attribute__((section(".bss.lnp_tail")));
    char nm[13];
    uint32_t t = (uint32_t)lnp_any_snd_edited();
    trk_short_name(t ? t - 1u : 0u, nm);
    str_cpy(b, "UNSAVED: ", sizeof b);
    str_cpy(b + 9, nm, 13);
    return b;
}
UI_SMALL static int lnp_nsv_lost(void)                  /* what a bank change of rehearsal would lose (2: a kit's edit,
                                                          * nothing else) */
{
    int u;
    lnp_cap_nobpm = 1;                                   /* (the coordinator: a tempo tapped, the usual in rehearsal, */
    u = lnp_unsaved() || lnp_any_snd_edited() ? 1 : lnp_kit_dirty() ? 2 : 0;   /* does not ask; it goes as any change does; 2.1: a preset */
    lnp_cap_nobpm = 0;                                   /* edited not stored asks, V21-04) */
    return u;
}
/* (2.3.1, UX guardado-2.3.1: what was saved, then where) two messages one after the other: the first UI_MSG_T, the
 * second LNP_MSG_SAVED once the first has gone by itself (another message over it: the second not shown) */
static char lnp_mq1[24], lnp_mq2[24];
UI_SMALL static uint8_t lnp_msg_dur(const char *s)    /* (2.3.1, the coordinator: a USER's number in it 2.5 s, */
{                                                        /* BANK SAVED and the others 2 s) */
    for (; *s; s++)
        if (*s >= '0' && *s <= '9')
            return LNP_MSG_SAVED;
    return UI_MSG_T;
}
UI_SMALL static void lnp_say2(const char *a, const char *b)
{
    ui_message(a);
    ui.msg_t = lnp_msg_dur(ui.msg);
    str_cpy(lnp_mq1, ui.msg, sizeof lnp_mq1);
    str_cpy(lnp_mq2, b, sizeof lnp_mq2);
}
UI_SMALL static void lnp_say_saved(const char *a)        /* a save's result */
{
    lnp_mq2[0] = 0;
    ui_message(a);
    ui.msg_t = lnp_msg_dur(ui.msg);
}
static uint8_t lnp_sh_keep;                              /* (2.3.2, the coordinator, QA DISEÑO-2) SAVE held's message
                                                          * stays while SAVE is down, its whole time from the release
                                                          * (lnp_save_held and SAVE held's other answers set it 1;
                                                          * lnp_mq_poll) */
static uint8_t lnp_sh_t, lnp_sh_at, lnp_sh_arm;          /* (2.4, QA B-1, B-2) its time and its question's, as said */
static char lnp_sh_txt[sizeof ui.msg];                   /* its text: another message over it ends the keep */
UI_SMALL static void lnp_mq_poll(void)                   /* (lnp_poll, every frame) */
{
    if (lnp_sh_keep) {
        if (panel.btn[B_SAVE] >= FM1_NBTN || !((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u) || !ui.msg_t ||
            (lnp_sh_keep == 2u && !str_eq(ui.msg, lnp_sh_txt))) {
            lnp_sh_keep = 0;                             /* (released; or another message said: not kept, QA B-2) */
        } else {
            if (lnp_sh_keep == 1u) {                     /* (the frame it was said: what it is, how long) */
                uint8_t d = lnp_msg_dur(ui.msg);
                str_cpy(lnp_sh_txt, ui.msg, sizeof lnp_sh_txt);
                lnp_sh_t = ui.msg_t > d ? ui.msg_t : d;
                lnp_sh_arm = ui.arm, lnp_sh_at = ui.arm_t, lnp_sh_keep = 2u;
            }
            if (ui.msg_t < lnp_sh_t)
                ui.msg_t = lnp_sh_t;
            if (lnp_sh_arm && ui.arm == lnp_sh_arm && ui.arm_t < lnp_sh_at)
                ui.arm_t = lnp_sh_at;                    /* (its question, STORE ... IN n BANKS: still a question at
                                                          * the release, its whole time; QA B-1) */
        }
    }
    if (!lnp_mq2[0] || ui.msg_t)
        return;
    if (str_eq(ui.msg, lnp_mq1)) {
        ui_message(lnp_mq2);
        ui.msg_t = lnp_msg_dur(ui.msg);
    }
    lnp_mq2[0] = 0;
}
#define LNP_KIT_TXT "KIT NOT SAVED: AGAIN"               /* (2.5: only a kit edited, not saved; lnp_kit.c's, lnp_stage.c's too) */
UI_SMALL static int lnp_nsv_said(void)                   /* the question's text on the screen */
{
    return ui.msg_t && (str_eq(ui.msg, "NOT SAVED: AGAIN TO GO") || (lnp_nsv && str_eq(ui.msg, LNP_KIT_TXT)));
}
/* (2.3.1, QA, the coordinator: a fault) NOT SAVED is answered only while its text is on the screen: its time, and
 * the question gone with its text once a frame ends without it (lnp_nsv_gone: another message over it). Checked at
 * the frame's end, not at the answer: a control that says something and then asks or answers in one go (a pedal on
 * both BANK- and BANK+ at the list's end: FIRST BANK, then the question) keeps it */
UI_SMALL static int lnp_nsv_shown(void)
{
    return lnp_nsv && (int32_t)(fm1_ms - lnp_nsv) <= LNP_NSV_MS;
}
UI_SMALL static void lnp_nsv_gone(void)                  /* (lnp_poll, at its end) */
{
    if (lnp_nsv && !lnp_nsv_said())
        lnp_nsv = 0, lnp_nsv_key = 0;
}
UI_SMALL static void lnp_nsv_ask(uint32_t key)          /* the question, asked by key */
{
    lnp_nsv = fm1_ms | 1u, lnp_nsv_key = key;
    ui_message("NOT SAVED: AGAIN TO GO");
    ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);       /* (2.3.1: shown as long as it can be answered) */
}
UI_SMALL static void lnp_nsv_kit(void)                  /* (2.5, UX) only a kit's edit would go with the bank: named */
{
    if (lnp_nsv_lost() == 2)
        str_cpy(ui.msg, LNP_KIT_TXT, sizeof ui.msg);
}
UI_SMALL static int lnp_ns_bank(uint32_t id)            /* a control that can ask for a bank (the cue held's answer) */
{
    uint32_t k = id >> 8, c = id & 0xFFu;
#if BOARD_SMK37
    if (id == LNP_NS_BTN(SMK_BTN_LEFT) || id == LNP_NS_BTN(SMK_BTN_RIGHT))
        return 1;
#endif
    if (k == 3u)                                         /* (2.2, QA S21-15: a pedal mapped to BANK- / BANK+, or PART- / */
        return c != LNP_PED_OFF && (c == lnp_ped[LNP_PA_SONGD] || c == lnp_ped[LNP_PA_SONGU] ||   /* PART+ (the parts */
               (!lnp_parts_on && ((c == lnp_ped[LNP_PA_SCND] && !lnp_pa_yield(LNP_PA_SCND)) ||   /* hidden: a bank); TAP, */
                                  (c == lnp_ped[LNP_PA_SCNU] && !lnp_pa_yield(LNP_PA_SCNU)))));   /*
                                                         * LATCH, PUNCH, a MUTE are a no) */
    return id == LNP_NS_KNOB(EN_PRESET) || id == LNP_NS_PC || k == 5u || k == 6u;   /* (a bank's pad: LNP_NS_PAD, the
                                                         * others LNP_NS_PADX, lnp_tch_bnk; the controller's < >, pedals) */
}
/* a control touched (lnp_on_touch, lnp_bw_poll, the pedals' and a PC's): not the one that asked: no, the question
 * gone, its text with it. The cue held's question: any control that asks for a bank may answer it, for its bank */
#define LNP_LEAVE_TXT "EDITS LOST IF YOU GO ON"          /* (2.7.x) lnp_play.c lnp_leave_held, as this question: */
static uint16_t lnp_lv_by __attribute__((section(".bss.lnp_tail")));   /* who asked, 0 a knob, known at the pass's end */
static uint16_t lnp_lv_id __attribute__((section(".bss.lnp_tail")));   /* touched this pass (lnp_bw_poll ends it) */
UI_SMALL static void lnp_lv_touch(uint32_t id)          /* another control: a no; the keys play on, not one; pads, any */
{
    if (id == LNP_NS_KEYS)
        return;
    lnp_lv_id = (uint16_t)id;
    if (!ui.msg_t || !str_eq(ui.msg, LNP_LEAVE_TXT))
        return;
    if (!lnp_lv_by)
        lnp_lv_by = (uint16_t)id;
    else if (id != lnp_lv_by && !(id >= 0x500u && (id ^ lnp_lv_by) < 0x100u))
        ui.msg_t = 0, ui.force = 1;
}
UI_SMALL static void lnp_nsv_touch(uint32_t id)
{
    uint32_t w = lnp_nsv_key >> 16;
    lnp_lv_touch(id);
    lnp_kit_touch(id);                                   /* (2.5: KIT NOT SAVED: AGAIN, the same rule) */
    if ((lnp_sh_q || lnp_sh_ok) && id != LNP_NS_BTN(panel.btn[B_HOME]))
        lnp_sh_off();                                    /* (2.5: HOME's question before Show, the same rule) */
    if (!lnp_nsv || w == id || (w == LNP_NS_CUE && lnp_ns_bank(id)))
        return;
    lnp_nsv = 0, lnp_nsv_key = 0;
    if (lnp_nsv_said())
        ui.msg_t = 0, ui.force = 1;
}
static void lnp_bun_brw_back(void);
UI_SMALL static int lnp_nsv_hold(uint32_t to)            /* to: where (the set's place, 0x8000 | a bank) */
{
    uint32_t key = lnp_nsv_src << 16 | (to & 0xFFFFu);
    lnp_nsv_src = 0;
    if (lnp_show)
        return 0;
    if (lnp_ask || lnp_kq)                               /* (2.4, UX K1) NOT SAVED asked over the screen (SHOW): it first. */
        return 1;                                        /* The SMK's < >, a pedal, a PC twice left the bank and its edits */
    lnp_bun_brw_back();                                  /* (2.1, QA fuzz: a row only tried on PRESETS: given back
                                                         * first, lost by no bank change) */
    if ((lnp_cue != LNP_NONE && lnp_cue_ok) || !lnp_nsv_lost())
        return 0;
    if (lnp_nsv_shown() &&
        (lnp_nsv_key == key || (lnp_nsv_key >> 16 == LNP_NS_CUE && (lnp_nsv_key & 0xFFFFu) == (key & 0xFFFFu)))) {
        lnp_nsv = 0, lnp_nsv_key = 0;                    /* (the same control, the same bank: the answer) */
        return 0;
    }
    lnp_nsv_ask(key);                                    /* (another control or bank: its own question) */
    lnp_nsv_kit();
    return 1;
}
/* (2.1, QA fuzz, the coordinator) the bank waiting, at the moment it would load (its STOP, its bar, the same side
 * again: lnp_song_dir), in rehearsal, cued with nothing to lose and something edited since: not loaded. The cue gone,
 * "NOT SAVED: AGAIN TO GO" with lnp_nsv_hold's 2 s: the wheel, a pedal, < > again within them cue it again and it goes
 * (lnp_cue_ok, no second question). 1: held. Show: it goes, as always */
UI_SMALL static int lnp_cue_held(void)
{
    int32_t at;
    if (lnp_show || lnp_cue == LNP_NONE || lnp_cue_ok || !lnp_nsv_lost())
        return 0;
    at = lnp_at(lnp_cue, lnp_qpos);
    lnp_nsv_ask(LNP_NS_CUE << 16 | (at >= 0 ? (uint32_t)at : 0x8000u | lnp_cue));
    lnp_nsv_kit();
    lnp_cue = LNP_NONE, lnp_qsong = 0, lnp_qpos = LNP_NONE;
    lnp_gen++;
    return 1;
}
static void lnp_step(int32_t d);
UI_SMALL static void lnp_scene_step(int32_t d)           /* the previous / next scene (no wrap; from the one waiting);
                                                         * the parts hidden: the previous / next song of the set */
{
    int32_t n = (int32_t)(lnp_qscn != LNP_NONE ? lnp_qscn : lnp_scene) + d;
    uint32_t key;
    if (!lnp_parts_on) {
        lnp_step(d);
        return;
    }
    key = lnp_nsv_src << 16 | 0x4000u | ((uint32_t)n & 0xFFFu);   /* (2.2, Auditor L2 of 2.1: keyed as a bank's, the */
    lnp_nsv_src = 0;                                     /* control that asked and the part: 0x4000 | n) */
    if (lnp_cur == LNP_NONE)
        return;
    if (n < 0 || n >= (int32_t)lnp_scn_count()) {
        ui_message(n < 0 ? "FIRST PART" : "LAST PART");
        return;
    }
    if (!lnp_show && n != (int32_t)lnp_scene && lnp_unsaved() &&   /* rehearsal, edits not saved: a new scene may */
        !(lnp_nsv_shown() && lnp_nsv_key == key)) {   /* load over them: asked; the same
                                                         * control for the same part again within 2 s goes */
        lnp_nsv_ask(key);
        return;
    }
    lnp_nsv = 0, lnp_nsv_key = 0;
    lnp_scene_go((uint32_t)n);
}

/* main loop, once a frame: a cued song at STOP; the setlist into flash 1.5 s after its last change, stopped */
static void tap_tempo(void);
/* phase 8: the pedal's map -> seq.c (what it takes from the Show channel; the TAP's code, resynced there) */
UI_SMALL static void lnp_ped_codes(void)
{
    uint32_t m[8], a, c, k;
    memset(m, 0, sizeof m);
    for (a = 0; a < LNP_PA; a++)
        if ((c = lnp_ped[a]) != LNP_PED_OFF && !lnp_pa_yield(a))
            for (k = 0; k < (a == LNP_PA_SCN && c > 0x80u ? 8u : 1u) && c + k < 256u; k++)
                m[(c + k) >> 5] |= 1u << ((c + k) & 31u);
    fm1_irq_off();
    for (a = 0; a < 8u; a++)
        lnp_pmap[a] = m[a];
    lnp_ptap = lnp_ped[LNP_PA_TAP] == LNP_PED_OFF ? 0xFFFFu : lnp_ped[LNP_PA_TAP];
    fm1_irq_on();
}
UI_SMALL static void lnp_ped_sync(void)
{
    lnp_ped_codes();
    lnp_ped_hi = 0;                                      /* (a new map: no pedal is down on it yet) */
}
static void lnp_snd_label(char *b, uint32_t k, uint32_t n);
/* the song's sound n into the selected track (the STAGE layer, the pedal's SND - / +); 0: not one it can take */
/* 0.7 (Jim 2026-12-08, Product Owner's "play at once"): a unit with nothing stored (a first power-on, a RESET) starts
 * on ATUN, a song of 16 factory sounds, so the keys play and the pads pick sounds before anything is learnt. Written
 * once; a unit with songs, or a setlist object, is never changed. Sounds 1-6 the everyday ones, 7 the drums (the
 * drum track's sound lives in 1-7), 8-16 by reference. The presets by name (a missing one: that sound empty) */
#ifndef LNP_ATUN
#define LNP_ATUN 1                                       /* (the host tests: 0, tests/hostsim.c) */
#endif
#if LNP_ATUN
/* (2.7: OPS4 retired) a factory bank's OPS4 sound and J-DX7's nearest, which it names now */
#if LNP_OPS4
#define O4(a, b) a
#else
#define O4(a, b) b
#endif
#if LNP_CHIP                                     /* (.. and CHIP's or TRIO's, and the sound that takes its place) */
#define C4(a, b) a
#else
#define C4(a, b) b
#endif
/* (2.3, Jim 2026-12-19) a first installation ships 3 example banks, the setlist in this order: MYGIRLS, MYATUN, MYMILA
 * (names without spaces; MYATUN was MY ATUN). Each its own sounds (none shared between them), its own groove, kit and
 * tempo, the drums on in PART A: PLAY plays at once. PART A: places 1, 4 and 5 on tracks 1..3 (keys / lead, pad, bass) */
typedef struct {
    const char *name;
    const char *snd[LNP_SNDS];                   /* places 1..16 by preset name (0 or a missing one: that place empty) */
    uint8_t grv, kit, bpm;                       /* PART A's groove (1: ROCK, LNP_GROOVE + 1), the kit (DRUM_KIT_NAMES) */
} lnp_fbank_t;
#define LNP_ATUN_GRV 1u                                  /* (2.0, Jim 2026-12-17) MYATUN's groove: ROCK */
#define LNP_ATUN_KIT (DRUM_SAMPLED + 3u)                 /* ... and its kit: 80S ("80S POP", drums.c): no ROCK kit; the
                                                          * punchiest kick and snare of the sampled kits (ACOUSTIC and the
                                                          * other GM kits are out since 1.1: LNP_KIT_OFF, ACOUSTIC plays JAZZ) */
#define LNP_FAC_POP 3u                                   /* (LNP_GROOVE: ROCK 1, ROCK 2 2, POP 3, BALAD 4, HALF 5, FUNK 6) */
#define LNP_FAC_FUNK 6u
static const lnp_fbank_t LNP_FBANK[] = {
    {"MYGIRLS",                                          /* pop: piano, strings, bass; POP on DISCO, 104 */
     {"DIGI PIANO", "BALLAD EP", "GOSPEL", "SOFT STR", "NASAL BASS", "SONG LEAD", "POLY BRASS", "SLOW DAWN", O4("FM BASS", "ROUND BASS"),
      "SUPERSAW", "SOUL OOH", "VIOLINS 8", "STEEL GTR", O4("MUSIC BOX", "GLASS BELL"), "DREAM BELL", 0},
     LNP_FAC_POP, DRUM_SAMPLED + 15u, 104},
    {"MYATUN",                                           /* (0.7's MY ATUN) EP, pad, bass; ROCK on 80S, 100 */
     {"TINE EP", "STAGE EP", /* (1.1: no sample in the template) */ "SOUL ORGAN", "WARM PAD", "SUB BASS", C4("SYNC LEAD", "HARD SYNC"),
      "BRASS SECT", "POLY STRGS", "THICK BASS", "ACID SAW", "CHOIR AAH", C4("80S POLY", "POLY PAD"), "BIG STRING", "NYLON GTR", C4("8BIT ARP", "TRAP PLUCK"),
      0},                                                /* (2.0: 15 in a row, place 16 free; the drums the song's own) */
     LNP_ATUN_GRV, LNP_ATUN_KIT, 100},
    {"MYMILA",                                           /* funk: organ, lead, bass; FUNK on VINTAGE, 112 */
     {"DIRTY B3", "FUNK CLAV", O4("FM EP", "CRYSTAL EP"), "PROG LEAD", O4("SLAP BASS", "FM SLAP"), "FAT STAB", "SYN BRASS", "STRINGS", "SNAP FUNK",
      "TALKBOX", "DISCO STR", "MUTED GTR", "G-FUNK LD", "WAH CHORD", "WAH CLAV", 0},
     LNP_FAC_FUNK, DRUM_SAMPLED + 4u, 112},
};
#define LNP_NFAC NELEM(LNP_FBANK)
_Static_assert(LNP_ATUN_GRV <= LNP_NGROOVE && LNP_FAC_POP <= LNP_NGROOVE && LNP_FAC_FUNK <= LNP_NGROOVE,
               "the factory banks' grooves: built in");
_Static_assert(LNP_NFAC <= LNP_PER_BANK && LNP_NFAC <= LNP_SCN_PN && LNP_NFAC <= LNP_SETMAX,
               "the factory banks: one flash bank, their scenes in one setlist save");
UI_SMALL static void lnp_atun(void)
{
    lnp_song_t *s = lnp_wget(0);                         /* (the flash bank of songs 1..14, empty: a new unit) */
    uint32_t i, e, p, k;
    memset(lnp_wbk, 0, LNP_BANK_LEN);
    for (k = 0; k < LNP_NFAC; k++) {
        const lnp_fbank_t *f = &LNP_FBANK[k];
        memset(s, 0, sizeof *s);
        for (i = 0; i < LNP_SNDS; i++) {
            if (!f->snd[i])
                continue;
            for (e = 0, p = 0; e < NENGINES; e++) {
                for (p = 0; p < ENGINES[e]->npresets && !str_eq(ENGINES[e]->presets[p].name, f->snd[i]); p++)
                    ;
                if (p < ENGINES[e]->npresets)
                    break;
            }
            if (e >= NENGINES)
                continue;
            s->snd[i].kind = LNP_SND_PART;               /* (2.0: every place by reference, the sound's own mix) */
            s->snd[i].engine = (uint8_t)e, s->snd[i].preset = (uint8_t)p;
            s->snd[i].p[P_LEVEL] = LNP_LV5_OWN, s->snd[i].p[P_PAN] = LNP_PAN_OWN;
        }
        lnp_snd_from(&s->snd[LNP_PL_DRUM], TRK_DRUM);    /* (the factory kit) */
        lnp_sp_set(&s->snd[LNP_PL_DRUM], P_E0, f->kit);  /* (2.0, Jim: a kit loaded, the one for its groove; it took
                                                          * whatever the drum track held at power-on) */
        lnp_sp_set(&s->snd[LNP_PL_DRUM], P_MUTE, 0);
        s->used = LNP_USED, s->ver = LNP_VER5, s->np = P_COUNT;
        s->root = 0, s->scale = 1, s->sig = 0;           /* C MAJ, 4/4 */
        s->bpm = f->bpm;
        memcpy(s->name, f->name, str_len(f->name));       /* (Jim 2026-12-08: "My Atun"; the screen shows capitals) */
        if (k + 1u < LNP_NFAC)
            lnp_w_c5((lnp_c5song_t *)&lnp_wbk[k], s);    /* (into the bank; the last one writes it: one flash save) */
        else if (lnp_wput(k))
            return;
        lnp_scn_default(lnp_scn_pd[k]);                  /* PART A: places 1, 4, 5, the drums on, the bank's groove */
        lnp_scn_pd[k][0].snd[1] = 3, lnp_scn_pd[k][0].snd[2] = 4;
        lnp_scn_pd[k][0].drum = (uint8_t)(1u | f->grv << 1);   /* (1.4.5, Jim: PLAY plays the drums; never groove 0,
                                                          * KEYS: the bank's own grid, empty, silent) */
        memcpy(lnp_scn_pd[k][0].name, "PART A", 6);
        lnp_scn_pk[k] = (uint8_t)k;
        lnp_set.slot[k] = (uint8_t)k;
    }
    lnp_scn_pn = (uint8_t)LNP_NFAC;                      /* (their scenes: lnp_set_save writes them with the set) */
    lnp_set.n = (uint8_t)LNP_NFAC;
    lnp_set.rsv[2] |= LNP_R2_ALLS;                       /* (1.2.3, Jim) STAGE says the way to every sound till it is taken */
    lnp_cur = LNP_NONE;
    lnp_set_save();
}
#endif
/* the loaded song's sound n onto track ti, now */
UI_SMALL static void lnp_snd_on(uint32_t ti, uint32_t n)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    track_t *t = &trk[ti % NTRK];
    uint32_t o = lnp_tsnd[ti % NTRK < NPART ? ti % NTRK : 0u];
    if (!is_drum(t) && o < LNP_SNDS && o != n && lnp_cur != LNP_NONE && !(lnp_pv.on && lnp_pv.trk == ti)) {
        uint32_t b;
        if (lnp_mix_k != lnp_cur + 1u)                   /* (2.0, QA QW-V20-E30: the sound it leaves keeps its level */
            lnp_mix_k = (uint8_t)(lnp_cur + 1u), lnp_mix_has = 0, lnp_mix_mom = 0;   /* and pan until SAVE, MIX's rows
                                                         * one by one) */
        lnp_mix_lv[o] = (int8_t)(t->p[P_LEVEL] & 127);
        lnp_mix_pn[o] = (int8_t)clamp(t->p[P_PAN], -64, 63);
        lnp_mix_has |= (uint16_t)(1u << o);
        lnp_ccm_bind();                                  /* (2.0, QA Web M2: what MIDI set there, momentary still) */
        lnp_mix_mom &= ~(3u << (2u * o));
        for (b = 0; b < 2u; b++)
            if (ti % NTRK < NPART && lnp_ccm_holds(ti % NTRK, b) && lnp_ccm_pl[ti % NTRK] == o)
                lnp_mix_mom |= 1u << (2u * o + b);
    }
    lnp_snd_to(t, s, n, 0);
    if (!is_drum(t) && ti % NTRK < NPART && lnp_tsnd[ti % NTRK] != n)
        lnp_ccm_off(ti);                                 /* (M2: another sound on it) */
    if (!is_drum(t) && n < LNP_SNDS && lnp_mix_k == lnp_cur + 1u && ((lnp_mix_has >> n) & 1u)) {
        uint32_t b, m = (lnp_mix_mom >> (2u * n)) & 3u;
        t->p[P_LEVEL] = lnp_mix_lv[n], t->p[P_PAN] = lnp_mix_pn[n];   /* (E30: back as it was left) */
        lnp_mix_mom &= ~(3u << (2u * n));
        for (b = 0; b < 2u; b++)                         /* (M2: as MIDI left it, momentary again) */
            if ((m >> b) & 1u) {
                fm1_irq_off();
                lnp_ccm_v[ti % NTRK][b] = t->p[b ? P_PAN : P_LEVEL];
                lnp_ccm_pl[ti % NTRK] = (uint8_t)n;
                lnp_ccm_on |= (uint8_t)(1u << (2u * (ti % NTRK) + b));
                fm1_irq_on();
            }
    }
    if (!is_drum(t)) {
        lnp_tsnd[ti] = (uint8_t)n;
        t->p[P_MUTE] = 0;
        lnp_hush &= (uint8_t)~(1u << ti);                /* (a track a scene silenced: playing again) */
    }
}
/* (1.2, Jim on the Elite) sound n plays SAMPLE from a set not installed (lnp_smp_fb: it would be FM6 TINE EP, as sound
 * 1 often is): SOUND -/+ passes it, not a tap spent on it */
UI_SMALL static int lnp_snd_noset(const lnp_song_t *s, uint32_t n)
{
    uint32_t e, p, si;
    const up_crec_t *r = 0;
    if (!lnp_smp_fb_on || n >= LNP_SNDS || lnp_snd_kind(s, n) != LNP_SND_PART)
        return 0;
    {
        const lnp_snd_t *d = &s->snd[n];
        uint32_t su = lnp_su(d);
        if (su && su <= UP_SLOTS && up_used(su - 1u))
            r = up_crec(su - 1u);
        e = d->engine, p = d->preset;
        if (!r && !d->user)
            lnp_fac_live(&e, &p);
        si = r || d->user || p >= ENGINES[e % NENGINES]->npresets ? 0xFFu :
             (uint32_t)ENGINES[e % NENGINES]->presets[p].e[0];   /* (2.0: by reference, as 8..16 were) */
    }
    if (r)
        e = r->engine, si = (uint32_t)(int32_t)r->p[r->np - 8u];   /* (up_used: np in range) */
    return lnp_smp_miss(e, si) != 0;
}
static int lnp_leave_held(uint32_t to);                  /* (lnp_play.c) */
UI_SMALL static int lnp_snd_pick(uint32_t n)
{
    const lnp_song_t *s;
    uint32_t drum = is_drum(TSEL);
    char nm[9];
    if (lnp_cur == LNP_NONE || n >= LNP_SNDS)
        return 0;
    s = lnp_song(lnp_cur);
    if (lnp_snd_kind(s, n) == LNP_SND_EMPTY || drum != (lnp_snd_kind(s, n) == LNP_SND_DRUM))
        return 0;
    lnp_snd_label(nm, lnp_cur, n);
    if (drum)
        lnp_snd_on(song.sel, n);
    else if (lnp_leave_held(n))                          /* (2.7.x: over an edit: said first, nothing changed) */
        return 1;
    else
        lnp_play_place(n);                               /* (2.0, QA QF-38: the players' rules, as every sound chosen) */
    if (lnp_smp_out(&trk[song.sel % NTRK]))
        lnp_smp_fb();                                    /* (1.2: its set not installed: the warning at once, not */
    else                                                 /* the name and then the warning, Jim) */
        ui_say("PRESET ", nm);
    return 1;
}
#if defined(LNP_PADS) && LNP_PADS
/* (1.2) another sound of the song the selected track can take (SONG+TRACKS: SOUND - / + lit only then) */
UI_SMALL static int lnp_snd_other(void)
{
    const lnp_song_t *s = lnp_cur != LNP_NONE ? lnp_song(lnp_cur) : 0;
    uint32_t drum = is_drum(TSEL) != 0, cur = drum ? lnp_drum_snd : lnp_tsnd[song.sel % 3u], n, k;
    for (n = 0; s && n < LNP_SNDS; n++)
        if (n != cur && (k = lnp_snd_kind(s, n)) != LNP_SND_EMPTY && drum == (k == LNP_SND_DRUM) && !lnp_snd_noset(s, n))
            return 1;
    return 0;
}
#endif
UI_SMALL static void lnp_snd_step(int32_t d)
{
    uint32_t cur = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[song.sel % 3u], i;
    if (cur >= LNP_SNDS)
        cur = 0;
    for (i = 1; i < LNP_SNDS; i++) {
        uint32_t n = (uint32_t)((int32_t)cur + d * (int32_t)i + 2 * (int32_t)LNP_SNDS) % LNP_SNDS;
        if (lnp_cur != LNP_NONE && lnp_snd_noset(lnp_song(lnp_cur), n))
            continue;                                    /* (1.2: passed, Jim) */
        if (lnp_snd_pick(n))
            return;
    }
    ui_message(is_drum(TSEL) ? "NO OTHER DRUM SOUND" : "NO OTHER PRESET");
}
