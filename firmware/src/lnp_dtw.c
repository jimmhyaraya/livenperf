/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.4 (Jim 2026-12-21: "the tuning goes with the bank, not with the kit: one kit tuned differently in each
 * bank"): the drums' TUNE and DECAY (drums.c drum_tune / drum_dec, DRUM 4/4) belong to the bank. The tunings are
 * kept with the settings (project.c: the settings object's last part, after the MIDI part, "DTW2"; the RAM copy
 * lnp_dtw_kit / lnp_dtw_v): LNP_DTW_N rows, each its kit + 1 (0 free) and a byte a drum, TUNE (4 bits, -8..7) |
 * DECAY (3 bits, -4..3) << 4. A bank names its row in its record (lnp_song_t rsv1[0], stored as v5's rsv[0]: the
 * row + 1, 0 none): 9 bytes were free in a bank, a tuning takes 16. A row is given when the bank's kit is the row's
 * (another kit chosen in the bank: its drums as the kit has them). An edit goes into a row no stored bank names
 * (a draft: the first edit takes a free one, the next ones write it): the bank then names another row, NOT SAVED
 * as any edit of the bank; saved, it is that bank's; not saved, the stored bank keeps its old one and the draft is
 * free again. A bank copied names the same row: an edit of either makes it its own. Back to 0 everywhere (DRUM's
 * RESET): the bank names none. LNP_DTW_N 32 rows: 27 banks and a draft never run out. The bank keeps the row's signature too (rsv1[1], lnp_dtw_sig; Auditor M1): a bank from a backup or another
 * unit whose row is not the one it was saved with plays its drums untuned. 2.3's table (a row a kit,
 * "DTW1") is not read (Jim: the tunings made before do not matter) */
UI_SMALL static uint32_t lnp_kit_bank(void)              /* the loaded bank's kit as stored; none: DRUM_KITS */
{
    const lnp_song_t *s = lnp_cur < LNP_SONGS ? lnp_song(lnp_cur) : 0;
    return s && s->snd[LNP_PL_DRUM].kind == LNP_SND_DRUM ? lnp_kit_real(LNP_SP(&s->snd[LNP_PL_DRUM], P_E0)) : DRUM_KITS;
}
static uint8_t lnp_dtw_last = 0xFFu;                     /* the kit the drums hold the values of (0xFF: none yet) */
UI_SMALL static uint32_t lnp_dtw_pack(uint32_t l)
{
    return ((uint32_t)drum_tune[l] & 15u) | ((uint32_t)drum_dec[l] & 7u) << 4;
}
UI_SMALL static int lnp_dtw_mine(uint32_t kit)          /* the bank's row, if it is the kit's: its index, else -1 */
{
    uint32_t r = lnp_dtw_row;
    return r >= 1u && r <= LNP_DTW_N && lnp_dtw_kit[r - 1u] == kit + 1u ? (int)(r - 1u) : -1;
}
UI_SMALL static void lnp_dtw_give(uint32_t kit)         /* the drums <- the bank's row for this kit (none: all 0) */
{
    int i = lnp_dtw_mine(kit);
    uint32_t l, v;
    for (l = 0; l < DRUM_LANES; l++) {
        v = i >= 0 ? lnp_dtw_v[i][l] : 0u;
        drum_tune[l] = (int8_t)((int32_t)((v & 15u) ^ 8u) - 8);
        drum_dec[l] = (int8_t)((int32_t)(((v >> 4) & 7u) ^ 4u) - 4);
    }
}
UI_SMALL static int lnp_dtw_tuned(uint32_t kit) { return lnp_dtw_mine(kit) >= 0; }   /* (KIT, DRUM: the mark) */
UI_SMALL static uint32_t lnp_dtw_named(void)            /* the rows the stored banks name, a bit each */
{
    uint32_t k, m = 0;
    for (k = 0; k < LNP_SONGS; k++) {
        const lnp_c5song_t *c = (const lnp_c5song_t *)lnp_csong(k);
        if (c && c->used == LNP_USED && c->ver == LNP_VER5 && lnp_dtw_is(c->rsv[0], c->rsv[1], lnp_kit_real(c->dkit) + 1u))
            m |= 1u << (c->rsv[0] - 1u);
    }
    return m;
}
UI_SMALL static void lnp_dtw_keep(uint32_t kit)         /* the drums' values into the bank's row, if they differ */
{
    int i = lnp_dtw_mine(kit);
    uint32_t l, any = 0, diff = 0, m = 0;
    for (l = 0; l < DRUM_LANES; l++) {
        uint32_t v = lnp_dtw_pack(l);
        any |= v;
        diff |= v != (i >= 0 ? lnp_dtw_v[i][l] : 0u);
    }
    if (!diff)
        return;
    if (lnp_cur == LNP_NONE)                             /* (no bank: the drums as they are, nothing kept) */
        return;
    if (!any) {                                          /* (RESET: the bank names none) */
        lnp_dtw_row = 0;
        return;
    }
    if (i < 0 || ((m = lnp_dtw_named()) >> i & 1u)) {    /* a stored bank's (or none, another kit's): a draft row */
        if (i < 0)
            m = lnp_dtw_named();
        for (i = 0; i < (int)LNP_DTW_N && ((m >> i & 1u) || (uint32_t)i + 1u == lnp_dtw_row); i++)
            ;
        if (i == (int)LNP_DTW_N) {                       /* (none: cannot be, 27 banks; the change undone, said) */
            lnp_dtw_give(kit);
            ui_message("TUNINGS FULL: RESET ONE");   /* (cannot be: 32 rows, 27 banks) */
            ui.force = 1;
            return;
        }
        lnp_dtw_kit[i] = (uint8_t)(kit + 1u);
        lnp_dtw_row = (uint8_t)(i + 1);
    }
    for (l = 0; l < DRUM_LANES; l++)
        lnp_dtw_v[i][l] = (uint8_t)lnp_dtw_pack(l);
    settings_later = 1;                                  /* (project.c: written stopped and quiet) */
}
static void lnp_dtw_tidy(void)                          /* (Auditor M3) the rows no stored bank names, but the loaded
                                                          * bank's: freed (a RESET, a draft not saved) */
{
    uint32_t i, m = lnp_dtw_named();
    for (i = 0; i < LNP_DTW_N; i++)
        if (lnp_dtw_kit[i] && !((m >> i) & 1u) && i + 1u != lnp_dtw_row)
            lnp_dtw_kit[i] = 0, memset(lnp_dtw_v[i], 0, sizeof lnp_dtw_v[0]);
}
UI_SMALL static void lnp_dtw_sane(void)                 /* a stored table: a row of no kit freed */
{
    uint32_t i;
    for (i = 0; i < LNP_DTW_N; i++)
        if (!lnp_dtw_kit[i] || lnp_dtw_kit[i] > DRUM_KITS)
            lnp_dtw_kit[i] = 0, memset(lnp_dtw_v[i], 0, sizeof lnp_dtw_v[0]);
}
UI_SMALL static void lnp_dtw_poll(void)                 /* each frame (lnp_poll) */
{
    uint32_t k = drum_kit();
    if (lnp_dtw_load) {                                  /* (the settings' table read at power-on) */
        lnp_dtw_load = 0;
        lnp_dtw_sane();
        lnp_dtw_new = 1;
    }
    if (lnp_dtw_new || k != lnp_dtw_last) {              /* a bank loaded, power-on, another kit: the bank's own */
        lnp_dtw_new = 0;
        lnp_dtw_last = (uint8_t)k;
        lnp_dtw_give(k);
        return;
    }
    lnp_dtw_keep(k);
}
