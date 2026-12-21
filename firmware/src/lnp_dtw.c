/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (Jim 2026-12-19: "if the kits are different, their sounds are different"): the drums' TUNE and DECAY
 * (drums.c drum_tune / drum_dec, DRUM 4/4) belong to the kit. 16 kits remembered with the settings (project.c: the
 * settings object's last part, after the MIDI part, only once a kit is tuned; the RAM copy lnp_dtw_kit / lnp_dtw_v): a byte a drum, TUNE (4 bits, -8..7) | DECAY (3 bits,
 * -4..3) << 4; the kit + 1 (0 free), the most recent first. drum_tune / drum_dec stay the kit playing's values, as
 * every reader has them: lnp_dtw_poll (each frame) gives a kit chosen its own (a bank's, a knob's) and keeps an edit
 * in its kit's row. A 17th kit is not tuned (Jim: a tuning is never dropped but by its user): its drums stay as the
 * kit has them, "KITS FULL: RESET ONE" (16 KITS TUNED: RESET ONE, 24 letters, is one more than a notice holds). A kit
 * back to 0 everywhere (DRUM's RESET) frees its row. Kept as any setting: written stopped and quiet (settings_later). A unit from
 * before 2.3: its 16 values go to the kit it has (the first frame adopts them) */
#define LNP_DTW_N 16u
static uint8_t lnp_dtw_last = 0xFFu;                     /* the kit the drums hold the values of (0xFF: none yet) */
UI_SMALL static uint32_t lnp_dtw_pack(uint32_t l)
{
    return ((uint32_t)drum_tune[l] & 15u) | ((uint32_t)drum_dec[l] & 7u) << 4;
}
UI_SMALL static int lnp_dtw_find(uint32_t kit)
{
    uint32_t i;
    for (i = 0; i < LNP_DTW_N; i++)
        if (lnp_dtw_kit[i] == kit + 1u)
            return (int)i;
    return -1;
}
UI_SMALL static void lnp_dtw_give(uint32_t kit)         /* the drums <- the kit's row (none: all 0) */
{
    int i = lnp_dtw_find(kit);
    uint32_t l, v;
    for (l = 0; l < DRUM_LANES; l++) {
        v = i >= 0 ? lnp_dtw_v[i][l] : 0u;
        drum_tune[l] = (int8_t)((int32_t)((v & 15u) ^ 8u) - 8);
        drum_dec[l] = (int8_t)((int32_t)(((v >> 4) & 7u) ^ 4u) - 4);
    }
}
UI_SMALL static int lnp_dtw_tuned(uint32_t kit) { return lnp_dtw_find(kit) >= 0; }   /* (KIT, DRUM: the mark) */
UI_SMALL static void lnp_dtw_front(uint32_t i)          /* row i to the front (the most recent), the others down one */
{
    uint8_t k = lnp_dtw_kit[i], v[DRUM_LANES];
    memcpy(v, lnp_dtw_v[i], sizeof v);
    for (; i > 0u; i--) {
        lnp_dtw_kit[i] = lnp_dtw_kit[i - 1u];
        memcpy(lnp_dtw_v[i], lnp_dtw_v[i - 1u], sizeof v);
    }
    lnp_dtw_kit[0] = k;
    memcpy(lnp_dtw_v[0], v, sizeof v);
}
UI_SMALL static void lnp_dtw_keep(uint32_t kit)         /* the drums' values into the kit's row, if they differ */
{
    int i = lnp_dtw_find(kit);
    uint32_t l, any = 0, diff = 0;
    for (l = 0; l < DRUM_LANES; l++) {
        uint32_t v = lnp_dtw_pack(l);
        any |= v;
        diff |= v != (i >= 0 ? lnp_dtw_v[i][l] : 0u);
    }
    if (!diff)
        return;
    if (i < 0) {                                         /* a kit tuned for the first time: a free row */
        for (i = 0; i < (int)LNP_DTW_N && lnp_dtw_kit[i]; i++)
            ;
        if (i == (int)LNP_DTW_N) {                       /* (none: the change undone, said) */
            lnp_dtw_give(kit);
            ui_message("KITS FULL: RESET ONE");
            ui.force = 1;
            return;
        }
        lnp_dtw_kit[i] = (uint8_t)(kit + 1u);
    }
    for (l = 0; l < DRUM_LANES; l++)
        lnp_dtw_v[i][l] = (uint8_t)lnp_dtw_pack(l);
    lnp_dtw_front((uint32_t)i);
    if (!any) {                                          /* (RESET: the kit as it is: its row freed, the free ones last) */
        uint32_t j;
        for (j = 0; j + 1u < LNP_DTW_N; j++) {
            lnp_dtw_kit[j] = lnp_dtw_kit[j + 1u];
            memcpy(lnp_dtw_v[j], lnp_dtw_v[j + 1u], sizeof lnp_dtw_v[0]);
        }
        lnp_dtw_kit[LNP_DTW_N - 1u] = 0;
        memset(lnp_dtw_v[LNP_DTW_N - 1u], 0, sizeof lnp_dtw_v[0]);
    }
    settings_later = 1;                                  /* (project.c: written stopped and quiet) */
}
UI_SMALL static void lnp_dtw_sane(void)                 /* (Auditor L1) a stored table: a row of no kit, or a kit's
                                                          * second row, dropped; the rows kept in order, the free last */
{
    uint32_t i, j, n = 0;
    for (i = 0; i < LNP_DTW_N; i++) {
        uint32_t k = lnp_dtw_kit[i], ok = k && k <= DRUM_KITS;
        for (j = 0; ok && j < n; j++)
            ok = lnp_dtw_kit[j] != k;
        if (!ok)
            continue;
        if (n != i) {
            lnp_dtw_kit[n] = (uint8_t)k;
            memcpy(lnp_dtw_v[n], lnp_dtw_v[i], sizeof lnp_dtw_v[0]);
        }
        n++;
    }
    for (i = n; i < LNP_DTW_N; i++)
        lnp_dtw_kit[i] = 0, memset(lnp_dtw_v[i], 0, sizeof lnp_dtw_v[0]);
}
UI_SMALL static void lnp_dtw_poll(void)                 /* each frame (lnp_poll) */
{
    uint32_t k = drum_kit();
    if (lnp_dtw_load) {                                  /* (the settings' table read at power-on: this kit's values) */
        lnp_dtw_load = 0;
        lnp_dtw_sane();
        lnp_dtw_last = (uint8_t)k;
        lnp_dtw_give(k);
        return;
    }
    if (lnp_dtw_last == 0xFFu) {                         /* power-on: the kit's row if it has one; else what the drums
                                                          * have (a unit from before 2.3: its values to its kit) */
        lnp_dtw_last = (uint8_t)k;
        if (lnp_dtw_find(k) >= 0)
            lnp_dtw_give(k);
        else
            lnp_dtw_keep(k);
        return;
    }
    if (k != lnp_dtw_last) {                             /* another kit: its own values */
        lnp_dtw_last = (uint8_t)k;
        lnp_dtw_give(k);
        return;
    }
    lnp_dtw_keep(k);
}
