/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5: the user's kits on the screen (UX kits-usuario-pantallas, Product Owner's specification 4).
 *   KIT 3/4 > SAVE    a factory kit: COPY KIT 909?, SAVE copies it into a free K, written at once, the bank on it (NOT
 *                     SAVED) and in; a K: in; USR, SYN: said, no copy
 *   in the kit        SOUND 1/2 (DRUM FROM TUNE DECAY), MORE 2/2 (DRUM LEVEL, KNOB 4 NAME / COPY / DELETE), NAME; HOME
 *                     back to KIT 3/4. The edit is a copy in RAM (drums.c lnp_ukw), the one that sounds; SAVE held
 *                     writes it, then the bank; HOME twice drops it; a bank loaded drops it; the autosave never writes it
 *   the questions     full screen: COPY, 16 KITS FULL, DELETE, and a bank saved off a kit out of the list (LEAVES?)
 * Every write stopped only. DELETE: the banks first (the kit they came from, their tuning's signature with it), then the
 * K free and its tunings' rows in one settings write: the power cut between leaves the kit, no bank on an empty K */
enum { LNP_KQ_NO, LNP_KQ_COPY, LNP_KQ_FULL, LNP_KQ_DEL, LNP_KQ_LEAVE };
static uint8_t lnp_kact, lnp_kpos, lnp_kused;            /* MORE's KNOB 4; NAME's letter; the banks that use the kit */
static uint8_t lnp_klv_ok, lnp_kq_go;                    /* LEAVES answered yes for this kit + 1; what goes on after it */
static uint32_t lnp_ka_t, lnp_ka_id;                     /* KIT NOT SAVED asked: since, by which control */
static char lnp_knb[9];                                  /* NAME's letters */
static uint8_t lnp_knl;                                  /* (UX K2) NAME left with letters not taken: to be said */
#define LNP_KA_REST 400u                                 /* (UX K3) the answer after a rest, as the banks' wheel (LNP_BW_REST) */

UI_SMALL static int lnp_kit_dirty(void)                  /* the kit edited, not saved */
{
    return lnp_uke && lnp_uke <= LNP_UKT_N && memcmp(lnp_ukw, lnp_ukt[lnp_uke - 1u], LNP_UKT_SZ);
}
static int lnp_kin(void)                                 /* in the kit (its pages up): which, 0 none */
{
    return lnp_kpg && lnp_uke && on_drum_page() && drum_page == 1u && !lnp_stage && !lnp_show && !ui.menu &&
                   drum_kit() == DRUM_UKT + lnp_uke - 1u
               ? lnp_kpg : 0;
}
UI_SMALL static void lnp_kit_hold(uint32_t k)            /* K(k + 1) under edit, as stored */
{
    uint32_t f = irq_save();                             /* (drum_on reads it in the audio block) */
    lnp_uke = 0;
    memcpy(lnp_ukw, lnp_ukt[k], LNP_UKT_SZ);
    lnp_uke = (uint8_t)(k + 1u);
    irq_restore(f);
}
UI_SMALL static int lnp_kit_nm_dirty(void)               /* NAME up, its letters not the kit's */
{
    uint32_t i;
    for (i = 0; lnp_kpg == LNP_KP_NAME && i < 8u; i++) {
        char c = (char)lnp_ukw[LNP_UKT_NAME + i];
        if (lnp_knb[i] != (c ? lnp_char_step(c, 0) : ' '))
            return 1;
        if (!c)
            for (; i < 8u; i++)
                if (lnp_knb[i] != ' ')
                    return 1;
    }
    return 0;
}
UI_SMALL static int lnp_kit_drop(void)                   /* out of it, the edit gone: 1 there was one */
{
    int d = lnp_kit_dirty();
    lnp_knl |= (uint8_t)lnp_kit_nm_dirty();
    lnp_uke = 0, lnp_kpg = 0, lnp_kq = 0, lnp_ka_t = 0, lnp_klv_ok = 0;
    return d;
}
/* the banks that use kit kit: stored with it, and the loaded one playing it; m: which (a bit a bank) */
UI_SMALL static uint32_t lnp_kit_banks(uint32_t kit, uint32_t *m)
{
    uint32_t k, n = 0;
    for (k = 0, *m = 0; k < LNP_SONGS; k++) {
        const lnp_c5song_t *c = (const lnp_c5song_t *)lnp_csong(k);
        if (c && lnp_used(k) && ((c->ver == LNP_VER5 && c->dkit == kit) || (k == lnp_cur && drum_kit() == kit)))
            n++, *m |= 1u << k;
    }
    return n;
}
_Static_assert(LNP_SONGS <= 32u, "lnp_kit_banks' bits");
UI_SMALL static void lnp_kit_count(void)
{
    uint32_t m;
    lnp_kused = (uint8_t)lnp_kit_banks(DRUM_UKT + lnp_uke - 1u, &m);
}
/* where a copy goes: the first K free that no stored bank names (one restored without its kit would change its sound),
 * else the first free; LNP_UKT_N none */
UI_SMALL static uint32_t lnp_kit_free(uint32_t *left)
{
    uint32_t k, m, a = LNP_UKT_N, b = LNP_UKT_N;
    for (k = 0, *left = 0; k < LNP_UKT_N; k++) {
        if (lnp_ukt[k][0] == LNP_UKT_USED)
            continue;
        ++*left;
        if (b == LNP_UKT_N)
            b = k;
        if (a == LNP_UKT_N && !lnp_kit_banks(DRUM_UKT + k, &m))
            a = k;
    }
    return a < LNP_UKT_N ? a : b;
}
UI_SMALL static int lnp_kit_put(void)                    /* the kits (and the tunings) written now: 0 ok */
{
#if FELUCCA_FLASH
    settings_save();
    return lnp_ukt_crc == lnp_ukt_sum() ? 0 : -1;
#else
    return -1;
#endif
}
UI_SMALL static void lnp_kit_ask(uint32_t id)            /* KIT NOT SAVED: AGAIN, asked by control id */
{
    lnp_ka_t = fm1_ms | 1u, lnp_ka_id = id;
    ui_message(LNP_KIT_TXT);
    ui.msg_t = (uint8_t)(LNP_NSV_MS / UI_TICK_MS);
}
UI_SMALL static int lnp_kit_again(uint32_t id)           /* 1: id is its answer */
{
    int y = lnp_ka_t && lnp_ka_id == id && ui.msg_t && str_eq(ui.msg, LNP_KIT_TXT) && (int32_t)(fm1_ms - lnp_ka_t) <= LNP_NSV_MS;
    if (y && fm1_ms - (lnp_ka_t & ~1u) < LNP_KA_REST)
        return 0;                                        /* (UX K3: pressed on, nobody read it: asked again) */
    lnp_ka_t = 0;
    if (y)
        ui.msg_t = 0;
    return y;
}
UI_SMALL static void lnp_kit_touch(uint32_t id)          /* (lnp_nsv_touch) another control: a no */
{
    if (!lnp_ka_t || id == lnp_ka_id)
        return;
    lnp_ka_t = 0;
    if (ui.msg_t && str_eq(ui.msg, LNP_KIT_TXT))
        ui.msg_t = 0, ui.force = 1;
}
UI_SMALL static void lnp_kit_poll(void)                  /* (lnp_poll) */
{
    if (lnp_kq && (lnp_show || ui.menu || (lnp_kq == LNP_KQ_DEL && !lnp_uke)))
        lnp_kq = 0;
    if (lnp_kpg && !lnp_kq && !lnp_kin()) {
        lnp_knl |= (uint8_t)lnp_kit_nm_dirty();
        lnp_kpg = 0;                                     /* (left by a button, a Program Change: the edit stays) */
    }
    if (lnp_knl && !lnp_ask && !lnp_kq && !(ui.msg_t && lnp_mq2[0])) {   /* (UX K2: after what the way out said) */
        char m[24];
        lnp_knl = 0;
        str_cpy(m, ui.msg, sizeof m);
        if (ui.msg_t && !ui.arm && !lnp_ka_t)
            lnp_say2(m, "NAME NOT SAVED");
        else if (!ui.msg_t)
            ui_message("NAME NOT SAVED");
        else
            lnp_knl = 1;                                 /* (a question up: when it is gone) */
    }
    if (lnp_uke && !lnp_kpg && !lnp_kit_dirty())
        lnp_uke = 0;
}
UI_SMALL static void lnp_kit_q(uint32_t q)               /* a question up */
{
    lnp_kq = (uint8_t)q;
    ui.msg_t = 0;
    ui.force = 1;
}
UI_SMALL static void lnp_kit_enter(uint32_t k)
{
    if (lnp_kit_dirty() && lnp_uke != k + 1u && !lnp_kit_again(LNP_NS_BTN(panel.btn[B_SAVE]))) {
        lnp_kit_ask(LNP_NS_BTN(panel.btn[B_SAVE]));      /* (another kit's edit would go) */
        return;
    }
    if (!lnp_kit_dirty() || lnp_uke != k + 1u) {
        if (lnp_kit_dirty())
            ui_message("KIT EDIT NOT KEPT");             /* (the other's; UX) */
        lnp_kit_hold(k);
    }
    lnp_kpg = LNP_KP_SOUND, lnp_kact = 0;
    lnp_kit_count();
    ui.force = 1;
}
/* the kit playing (a factory one, or a K: as it sounds, its edit with it) into a free K; the bank on it, its tuning too */
UI_SMALL static void lnp_kit_copy(void)
{
    uint32_t left, k = lnp_kit_free(&left), kit = drum_kit(), i, row = lnp_dtw_row, f;
    int lost = lnp_kit_dirty() && kit != DRUM_UKT + lnp_uke - 1u;   /* (another K's edit, left by a button: asked before) */
    int16_t was = TDRUM->p[P_E0];
    uint8_t u[LNP_UKT_SZ];
    if (lnp_audio_busy()) {
        ui_message("STOP TO COPY");
        return;
    }
    if (k >= LNP_UKT_N) {
        lnp_kit_q(LNP_KQ_FULL);
        return;
    }
    memset(u, 0, sizeof u);
    if (kit >= DRUM_UKT) {
        const uint8_t *s = lnp_ukt_at(kit - DRUM_UKT);
        if (!s)
            return;
        memcpy(u, s, sizeof u);
    } else {
        u[0] = LNP_UKT_USED, u[1] = (uint8_t)(kit - DRUM_SAMPLED), u[2] = LNP_UKT_VER;
        str_cpy((char *)u + LNP_UKT_NAME, lnp_kit_nm(kit), 9);   /* (8 letters, the drums after) */
        for (i = 0; i < 16u; i++)
            u[LNP_UKT_DR + 3u * i] = u[1], u[LNP_UKT_DR + 3u * i + 1u] = 0, u[LNP_UKT_DR + 3u * i + 2u] = 0;
    }
    f = irq_save();
    memcpy(lnp_ukt[k], u, sizeof u);
    TDRUM->p[P_E0] = (int16_t)(DRUM_UKT + k);
    irq_restore(f);
    lnp_dtw_last = (uint8_t)(DRUM_UKT + k);              /* (the drums as they are tuned: a row of its own) */
    lnp_dtw_keep(DRUM_UKT + k);
    if (lnp_kit_put()) {
        f = irq_save();
        TDRUM->p[P_E0] = was;
        memset(lnp_ukt[k], 0, sizeof u);
        irq_restore(f);
        lnp_dtw_row = (uint8_t)row, lnp_dtw_last = (uint8_t)kit;
        ui_message("COPY FAILED");
        return;
    }
    lnp_kit_hold(k);
    if (lost)
        ui_message("KIT EDIT NOT KEPT");
    lnp_kpg = LNP_KP_SOUND, lnp_kact = 0;
    lnp_kit_count();
    lnp_gen++;
    ui.force = 1;
}
/* the banks that use kit kit onto `to`, a flash object at a time, each tuning's signature with it: 0 ok */
UI_SMALL static int lnp_kit_move(uint32_t kit, uint32_t to)
{
    uint32_t b, i;
    for (b = 0; b < LNP_BANKS; b++) {
        uint32_t any = 0;
        if (!lnp_bank_xip[b])
            continue;
        lnp_wbk = (lnp_csong_t *)lnp_stage_buf();
        memcpy(lnp_wbk, lnp_bank_xip[b], LNP_BANK_LEN);
        for (i = 0; i < LNP_PER_BANK; i++) {
            lnp_c5song_t *c = (lnp_c5song_t *)&lnp_wbk[i];
            uint32_t r = c->rsv[0];
            if (c->used != LNP_USED || c->ver != LNP_VER5 || c->dkit != kit)
                continue;
            c->dkit = (uint8_t)to, any = 1;
            if (r && lnp_dtw_is(r, c->rsv[1], kit + 1u) && lnp_dtw_kit[r - 1u] == kit + 1u)
                c->rsv[1] = lnp_dtw_sigk(r - 1u, to + 1u);   /* (a row of another kit: at rest, as it is) */
            else if (r && r <= LNP_DTW_N && lnp_dtw_kit[r - 1u] == to + 1u)
                c->rsv[0] = c->rsv[1] = 0;               /* (at rest, but `to`'s own: it would sound again; Auditor K-1) */
        }
        if (!any)
            continue;
#if FELUCCA_FLASH
        i = !flash_ok || lnp_st_save(OBJ_SONG0 + b, lnp_wbk, LNP_BANK_LEN);
#endif
        lnp_bank_find(b);
        if (i)
            return -1;
    }
    return 0;
}
UI_SMALL static void lnp_kit_del(void)
{
    uint32_t k = lnp_uke - 1u, kit = DRUM_UKT + k, to, i, m, n, f;
    int uns = lnp_unsaved();
    char t[24];
    if (!lnp_uke || lnp_ukt[k][0] != LNP_UKT_USED)
        return;
    if (lnp_audio_busy()) {
        ui_message("STOP TO DELETE");
        return;
    }
    to = DRUM_SAMPLED + lnp_ukt[k][1];
    n = lnp_kit_banks(kit, &m);
    if (lnp_kit_move(kit, to)) {                         /* (the kit stays; the banks moved play the one it came from) */
        ui_message("DELETE FAILED");
        ui.force = 1;
        return;
    }
    f = irq_save();
    if (drum_kit() == kit) {
        TDRUM->p[P_E0] = (int16_t)to;                    /* (the bank loaded: as loaded again, its other edits kept) */
        if (lnp_dtw_mine(to) >= 0)
            lnp_dtw_row = 0;                             /* (as lnp_kit_move: `to`'s row at rest stays out) */
    }
    lnp_uke = 0;
    memset(lnp_ukt[k], 0, LNP_UKT_SZ);
    irq_restore(f);
    lnp_kpg = 0;
    for (i = 0; i < LNP_DTW_N; i++)
        if (lnp_dtw_kit[i] == kit + 1u)
            lnp_dtw_kit[i] = (uint8_t)(to + 1u);
    if (lnp_dtw_last == kit)
        lnp_dtw_last = (uint8_t)to;
    if (!uns)
        lnp_load_crc = lnp_cap_crc();                    /* (nothing of the bank's edited: not NOT SAVED) */
    lnp_gen++;
    ui.force = 1;
    if (lnp_kit_put()) {
        ui_message("DELETE FAILED");                     /* (at power-on the kit is back, no bank on it) */
        return;
    }
    if (!n) {
        ui_message("KIT DELETED");
        return;
    }
    str_cpy(t, n == 1u ? "BANK PLAYS " : "BANKS PLAY ", sizeof t);
    str_cpy(t + 11, lnp_kit_nm(to), sizeof t - 11u);
    lnp_say2("KIT DELETED", t);
}
/* SAVE held: the kit edited written. 0 nothing to, 1 done (m: said), -1 not written */
UI_SMALL static int lnp_kit_store(char *m, uint32_t sz)
{
    uint8_t old[LNP_UKT_SZ];
    uint32_t k = lnp_uke - 1u;
    if (!lnp_kit_dirty())
        return 0;
    memcpy(old, lnp_ukt[k], sizeof old);
    memcpy(lnp_ukt[k], lnp_ukw, sizeof old);
    if (lnp_kit_put()) {
        memcpy(lnp_ukt[k], old, sizeof old);
        return -1;
    }
    str_cpy(m, "KIT SAVED: ", sz);
    str_cpy(m + 11, lnp_kit_nm(DRUM_UKT + k), sz - 11u);
    ui.force = 1;
    return 1;
}
/* the bank about to be saved, its stored kit out of the list and another on it: asked (it cannot be picked again). Its
 * copy in a K: nothing goes. go: 1 SAVE held, 2 RF-11's KEEP. 1: asked */
UI_SMALL static int lnp_kit_leaves(uint32_t go)
{
    uint32_t own = lnp_kit_bank(), k = drum_kit();
    const uint8_t *u = k >= DRUM_UKT ? lnp_ukt_at(k - DRUM_UKT) : 0;
    if (own >= DRUM_UKT || own == k || lnp_kit_shown(own) || lnp_klv_ok == k + 1u || (u && DRUM_SAMPLED + u[1] == own))
        return 0;
    lnp_kq_go = (uint8_t)go;
    lnp_kit_q(LNP_KQ_LEAVE);
    return 1;
}
UI_SMALL static int lnp_kit_name_done(void)              /* 1 taken */
{
    uint32_t n = 8;
    while (n && lnp_knb[n - 1u] == ' ')
        n--;
    if (!n) {
        ui_message("NAME IS EMPTY");
        return 0;
    }
    memset(lnp_ukw + LNP_UKT_NAME, 0, 8);
    memcpy(lnp_ukw + LNP_UKT_NAME, lnp_knb, n);
    lnp_kpg = LNP_KP_MORE;
    return 1;
}
static void lnp_kit_name_open(void);
UI_SMALL static int lnp_kit_save_tap(void)               /* SAVE tapped on KIT 3/4 or in the kit: 1 done here */
{
    uint32_t k = drum_kit(), i, left;
    if (LNP_SEQ_UI || lnp_stage || ui.menu || !on_drum_page() || drum_page != 1u)
        return 0;
    ui.force = 1;
    if (lnp_kin()) {
        if (lnp_kpg == LNP_KP_NAME) {
            (void)lnp_kit_name_done();
        } else if (lnp_kpg == LNP_KP_SOUND) {
            return 0;                                    /* (HOLD SAVE TO SAVE) */
        } else if (!lnp_kact) {
            lnp_kit_name_open();
        } else if (lnp_audio_busy()) {
            ui_message(lnp_kact == 1u ? "STOP TO COPY" : "STOP TO DELETE");
        } else {
            lnp_kit_q(lnp_kact == 2u ? LNP_KQ_DEL : lnp_kit_free(&left) < LNP_UKT_N ? LNP_KQ_COPY : LNP_KQ_FULL);
        }
        return 1;
    }
    if (k >= DRUM_UKT) {
        if (lnp_ukt_at(k - DRUM_UKT))
            lnp_kit_enter(k - DRUM_UKT);
        else
            ui_message("NO KIT HERE");
    } else if (k >= DRUM_SYN) {
        ui_message("SYN: NO COPY");
    } else if (k >= DRUM_USR) {
        ui_message("SAMPLES: NOT YET");
    } else if (lnp_cur == LNP_NONE) {
        ui_message("NO BANK LOADED");
    } else if (lnp_audio_busy()) {
        ui_message("STOP TO COPY");
    } else if (lnp_kit_dirty() && !lnp_kit_again(LNP_NS_BTN(panel.btn[B_SAVE]))) {
        lnp_kit_ask(LNP_NS_BTN(panel.btn[B_SAVE]));      /* (a K's edit, left by a button, would go) */
    } else {
        lnp_kit_q(lnp_kit_free(&left) < LNP_UKT_N ? LNP_KQ_COPY : LNP_KQ_FULL);
    }
    return 1;
}
UI_SMALL static int lnp_kit_home(void)                   /* HOME tapped in the kit: a level up, 1 done here */
{
    uint32_t id = LNP_NS_BTN(panel.btn[B_HOME]);
    if (!lnp_kin())
        return 0;
    ui.force = 1;
    if (ui.arm) {                                        /* (UX K3: a no to STORE USER 1 IN 2 BANKS, not a way out) */
        lnp_disarm();
        return 1;
    }
    if (lnp_kpg == LNP_KP_NAME) {
        if (lnp_kit_nm_dirty())
            ui_message("NAME NOT SAVED");                /* (UX K2, as the bank's) */
        lnp_kpg = LNP_KP_MORE;
        return 1;
    }
    if (lnp_kit_dirty() && !lnp_kit_again(id)) {
        lnp_kit_ask(id);
        return 1;
    }
    if (lnp_kit_drop())
        ui_message("KIT EDIT NOT KEPT");
    return 1;
}
/* FROM's list: the factory kits shown, and the drum's own stored one out of it */
UI_SMALL static uint32_t lnp_kit_from(uint32_t f, uint32_t own, int32_t s)
{
    int32_t d = s > 0 ? 1 : -1, n = s > 0 ? s : -s, j;
    while (n-- > 0) {
        for (j = (int32_t)f + d; j >= 0 && j < (int32_t)LNP_UKT_FROM; j += d)
            if (((LNP_KIT_SHOWN >> j) & 1u) || (uint32_t)j == own)
                break;
        if (j < 0 || j >= (int32_t)LNP_UKT_FROM)
            break;
        f = (uint32_t)j;
    }
    return f;
}
#define LNP_KTUNE(b) ((int32_t)(((b) & 15u) ^ 8u) - 8)
#define LNP_KDEC(b) ((int32_t)((((b) >> 4) & 7u) ^ 4u) - 4)
UI_SMALL static void lnp_kit_knob(uint32_t c, int32_t s)
{
    uint32_t at = LNP_UKT_DR + 3u * drum_lane;
    uint8_t *d = lnp_ukw + at, o[3], n[3];
    ui.hot_col = (uint8_t)c, ui.hot_t = 40;
    ui.force = 1;
    if (lnp_kpg == LNP_KP_NAME) {
        if (c == 1u)
            lnp_kpos = (uint8_t)clamp((int32_t)lnp_kpos + s, 0, 7);
        else if (c == 2u)
            lnp_knb[lnp_kpos] = lnp_char_step(lnp_knb[lnp_kpos], s);
        return;
    }
    if (!c) {
        uint8_t l = (uint8_t)clamp(drum_lane + s, 0, DRUM_LANES - 1);
        if (l != drum_lane)
            drum_hear(l);
        drum_lane = l;
        return;
    }
    if (lnp_kpg == LNP_KP_MORE && c == 3u) {
        lnp_kact = (uint8_t)clamp((int32_t)lnp_kact + s, 0, 2);
        return;
    }
    memcpy(o, d, 3), memcpy(n, d, 3);
    if (lnp_kpg == LNP_KP_MORE) {
        if (c == 1u)
            n[2] = (uint8_t)clamp((int8_t)n[2] + s, -12, 6);
    } else if (c == 1u) {
        n[0] = (uint8_t)lnp_kit_from(n[0], lnp_ukt[lnp_uke - 1u][at], s);
    } else {
        int32_t t = LNP_KTUNE(n[1]), e = LNP_KDEC(n[1]);
        if (c == 2u)
            t = clamp(t + s, DRUM_TUNE_MIN, DRUM_TUNE_MAX);
        else
            e = clamp(e + s, DRUM_DEC_MIN, DRUM_DEC_MAX);
        n[1] = (uint8_t)(((uint32_t)t & 15u) | ((uint32_t)e & 7u) << 4);
    }
    if (!memcmp(o, n, 3))
        return;
    d[0] = n[0], d[1] = n[1], d[2] = n[2];
    if (!song.playing)
        audition_lane(drum_lane);                        /* (heard at once; playing: its next hit) */
}
UI_SMALL static void lnp_kit_input(void)                 /* in the kit: its knobs (lnp_on_drum_input) */
{
    uint32_t c;
    int32_t s;
    (void)panel_enc(EN_PRESET);                          /* (the kits' wheel: not here, another kit) */
    for (c = 0; c < 4u; c++)
        if ((s = panel_enc(EN_K1 + c)) != 0)
            lnp_kit_knob(c, s);
}
UI_SMALL static void lnp_kit_name_open(void)             /* NAME, the kit's letters in it */
{
    uint32_t i;
    memset(lnp_knb, ' ', 8), lnp_knb[8] = 0;
    for (i = 0; i < 8u && lnp_ukw[LNP_UKT_NAME + i]; i++)
        lnp_knb[i] = lnp_char_step((char)lnp_ukw[LNP_UKT_NAME + i], 0);
    lnp_kpos = 0, lnp_kpg = LNP_KP_NAME;
}
/* SELECT: SOUND, MORE, NAME (2.7, Jim 2026-12-25, UX: NAME in the sequence, no page reached by a button only; 2.5: NAME
 * stayed). Back from NAME as HOME from it: its letters not taken are said. 1 done here */
UI_SMALL static int lnp_kit_page(int32_t s)
{
    uint32_t p = (uint32_t)clamp((int32_t)lnp_kpg + s, LNP_KP_SOUND, LNP_KP_NAME);
    if (!lnp_kin())
        return 0;
    if (p == lnp_kpg)
        return 1;
    ui.msg_t = 0, ui.force = 1;
    if (lnp_kpg == LNP_KP_NAME && lnp_kit_nm_dirty())
        ui_message("NAME NOT SAVED");
    if (p == LNP_KP_NAME)
        lnp_kit_name_open();
    else
        lnp_kpg = (uint8_t)p;
    return 1;
}

/* ---- the drawing ---- */
UI_SMALL static void lnp_signed(char *v, int32_t n)
{
    v[0] = '+';
    fmt_int(n > 0 ? v + 1 : v, n);
}
UI_SMALL static void lnp_kit_cols(void)
{
    const uint8_t *d = lnp_ukw + LNP_UKT_DR + 3u * drum_lane;
    char v[8];
    int32_t t;
    if (lnp_kpg == LNP_KP_NAME) {
        v[0] = lnp_knb[lnp_kpos], v[1] = 0;
        if (v[0] == ' ')
            str_cpy(v, "SPC", sizeof v);
        draw_column(0, "", "", "", C_HI, -1, ICON_AUTO);
        draw_column(2, "CHAR", v, "", VAL(2u), -1, ICON_AUTO);
        fmt_int(v, lnp_kpos + 1);
        draw_column(1, "POS", v, "/8", VAL(1u), -1, ICON_AUTO);
        draw_column(3, lnp_bname(B_SAVE), "DONE", "", VAL(3u), -1, ICON_AUTO);
        return;
    }
    draw_column(0, "DRUM", LANE_SHORT[drum_lane], "", VAL(0u), (int32_t)drum_lane * 1000 / (DRUM_LANES - 1), ICON_AUTO);
    if (lnp_kpg == LNP_KP_MORE) {
        static const char *const A[3] = {"NAME", "COPY", "DELETE"};
        t = (int8_t)d[2];
        lnp_signed(v, t);
        lnp_col_z = 12 * 1000 / 18;                      /* (its bar from 0 dB) */
        draw_column(1, "LEVEL", v, "dB", VAL(1u), (t + 12) * 1000 / 18, ICON_AUTO);
        lnp_col_z = 0;
        draw_column(2, "", "", "", C_HI, -1, ICON_AUTO);
        draw_column(3, lnp_bname(B_SAVE), A[lnp_kact % 3u], "", VAL(3u), -1, ICON_AUTO);
        return;
    }
    draw_column(1, "FROM", lnp_kit_nm(DRUM_SAMPLED + d[0] % LNP_UKT_FROM), "", VAL(1u), d[0] * 1000 / 31, ICON_AUTO);
    t = LNP_KTUNE(d[1]);
    lnp_signed(v, t);
    draw_column(2, "TUNE", v, "", VAL(2u), (t - DRUM_TUNE_MIN) * 1000 / (DRUM_TUNE_MAX - DRUM_TUNE_MIN), ICON_AUTO);
    t = LNP_KDEC(d[1]);
    lnp_signed(v, t);
    draw_column(3, "DECAY", v, "", VAL(3u), (t - DRUM_DEC_MIN) * 1000 / (DRUM_DEC_MAX - DRUM_DEC_MIN), ICON_AUTO);
}
UI_SMALL static void lnp_mid(int32_t y, const char *s, uint16_t c)
{
    cv_text(120 - (int32_t)text_w(&FONT_S, s) / 2, y, &FONT_S, s, c);
}
UI_SMALL static void lnp_kit_used(char *b, uint32_t sz, const char *pre, uint32_t n)   /* "USED IN 2 BANKS" */
{
    str_cpy(b, pre, sz);
    fmt_int(b + str_len(b), (int32_t)n);
    str_cpy(b + str_len(b), n == 1u ? " BANK" : " BANKS", sz - str_len(b));
}
UI_SMALL static void lnp_kit_graph(void)
{
    static uint32_t psig;
    uint32_t i, sig = lnp_kpg * 7u + drum_lane * 977u + lnp_uke * 131u + lnp_kpos * 31u + lnp_kused * 3001u;
    char tt[32], b[32];
    for (i = 0; i < LNP_UKT_SZ; i++)
        sig = sig * 31u + lnp_ukw[i];
    for (i = 0; i < DRUM_LANES; i++)
        sig = sig * 5u + (pad_lit[i] != 0) + (uint32_t)(drum_tune[i] + 8) * 9u + (uint32_t)(drum_dec[i] + 4);
    if (!ui.force && sig == psig)
        return;
    psig = sig;
    cv_begin(240, H_GRAPH, C_BLACK);
    if (lnp_kpg == LNP_KP_NAME) {
        int32_t x = 12;
        for (i = 0; i < 8u; i++, x += 18) {
            char c[2] = {lnp_knb[i], 0};
            if (i == lnp_kpos)
                cv_rect(x - 1, 40, 18, 3, C_WHITE);
            if (c[0] != ' ')
                cv_text(x + (18 - (int32_t)text_w(&FONT_L, c)) / 2 - 1, 4, &FONT_L, c, i == lnp_kpos ? C_WHITE : C_HI);
            else
                cv_rect(x + 5, 34, 6, 2, C_DIM);
        }
        str_cpy(b, DRUM_KIT_NAMES[DRUM_UKT + lnp_uke - 1u], sizeof b);
        str_cpy(b + str_len(b), " ALWAYS SHOWS WITH IT", sizeof b - str_len(b));
        cv_text(14, 60, &FONT_S, b, C_DIM);
        cv_blit(0, Y_GRAPH);
        return;
    }
    str_cpy(tt, lnp_kit_nm(DRUM_UKT + lnp_uke - 1u), sizeof tt);
    lnp_kit_used(b, sizeof b, "USED IN ", lnp_kused);
    if ((int32_t)(12 + text_w(&FONT_S, tt) + 8 + text_w(&FONT_S, b)) > 236)
        lnp_kit_used(b, sizeof b, "IN ", lnp_kused);
    cv_text(12, 1, &FONT_S, tt, LNP_KIT_VIO);
    cv_text(236 - (int32_t)text_w(&FONT_S, b), 1, &FONT_S, b, C_GRAY);
    for (i = 0; i < DRUM_LANES; i++) {
        int32_t x = 2 + (int32_t)(i % 4u) * 60, y = 18 + (int32_t)(i / 4u) * 22;
        const uint8_t *d = lnp_ukw + LNP_UKT_DR + 3u * i;
        int sel = i == drum_lane;
        cv_rect(x, y, 56, 20, pad_lit[i] ? TE_COL[3] : sel ? C_AMB : TE_G1);
        if (d[0] != lnp_ukw[1] || d[1] || d[2])          /* (not as the kit it came from) */
            cv_rect(x + 3, y + 3, 4, 4, sel || pad_lit[i] ? C_BLACK : LNP_KIT_VIO);
        te_text_c(x + 28, y + 2, LANE_SHORT[i], pad_lit[i] || sel ? C_BLACK : TE_G3);
    }
    if (lnp_kpg == LNP_KP_MORE) {
        str_cpy(b, "KNOB 4: NAME COPY DELETE", sizeof b);
        lnp_mid(106, lnp_bw(b), C_GRAY);
    } else if (drum_tune[drum_lane] || drum_dec[drum_lane]) {   /* (the bank's own under it, DRUM 4/4) */
        int32_t t = drum_tune[drum_lane], e = drum_dec[drum_lane];
        str_cpy(b, t && e ? "BANK ADDS TUNE " : t ? "THIS BANK ADDS TUNE " : "THIS BANK ADDS DECAY ", sizeof b);
        lnp_signed(tt, t ? t : e);
        str_cpy(b + str_len(b), tt, sizeof b - str_len(b));
        if (t && e) {
            str_cpy(b + str_len(b), " DECAY ", sizeof b - str_len(b));
            lnp_signed(tt, e);
            str_cpy(b + str_len(b), tt, sizeof b - str_len(b));
        }
        lnp_mid(106, b, C_AMB);
    } else {
        lnp_mid(106, "THE KIT ITSELF: ALL ITS BANKS", C_GRAY);
    }
    cv_blit(0, Y_GRAPH);
}
/* KIT 3/4's last line: what SAVE does there, or how to get the bank's own kit back */
UI_SMALL static const char *lnp_kit_hint(char *b, uint32_t sz)
{
    uint32_t k = drum_kit(), own = lnp_kit_bank();
    if (own < DRUM_KITS && own != k && !lnp_kit_shown(own) && own < DRUM_UKT) {
        str_cpy(b, "TURN BACK FOR ", sz);
        str_cpy(b + 14, lnp_kit_nm(own), sz - 14u);
        return b;
    }
    if (k >= DRUM_UKT)
        return lnp_ukt_at(k - DRUM_UKT) ? lnp_bw("SAVE: EDIT THIS KIT") : "";
    return k >= DRUM_USR ? "" : lnp_bw(lnp_kit_shown(k) ? "SAVE: COPY TO EDIT" : "SAVE: COPY TO KEEP IT");
}
/* a question, the header above it: its title twice as large (never cut), its lines, SAVE's and HOME's */
UI_SMALL static void lnp_kq_draw(void)
{
    char t[24], ln[5][32], nm[13], tn[13];
    const char *yes = 0, *no = "CANCEL";
    uint32_t n = 0, nr = 0, i, left, m, c, q = lnp_kq, k = q == LNP_KQ_DEL && lnp_uke ? DRUM_UKT + lnp_uke - 1u : drum_kit();
    uint16_t tc = C_AMB;
    int32_t y, ay;
    if (!lnp_kq_was)
        lcd_fill(0, 0, 240, 240, C_BLACK), ui.force = 1;
    lnp_kq_was = 1;
    draw_head();
    if (!ui.force)
        return;
    memset(ln, 0, sizeof ln);
    /* (a language chosen, lnp_lang.h: two spaces after a name, what follows them is translated by itself) */
    str_cpy(nm, lnp_kit_nm(k), 13);                      /* ("K1 DISCO": in the lines; the title "COPY K1?", UX: a K's */
    str_cpy(tn, k >= DRUM_UKT ? DRUM_KIT_NAMES[k] : nm, 13);   /* name may be a factory kit's) */
    if (q == LNP_KQ_COPY) {
        (void)lnp_kit_free(&left);
        str_cpy(t, "COPY KIT ", sizeof t);
        str_cpy(t + 9, tn, sizeof t - 9u), str_cpy(t + str_len(t), "?", 2);
        if (k >= DRUM_UKT || text_w(&FONT_S, t) * 2u > 236u)
            str_cpy(t + 5, tn, sizeof t - 5u), str_cpy(t + str_len(t), "?", 2);
        if (lnp_kit_dirty() && k == DRUM_UKT + lnp_uke - 1u)
            str_cpy(ln[n++], "EDITS GO TO THE COPY", 32);   /* (UX K4: the K itself back as stored) */
        else
            str_cpy(ln[n], nm, 32), str_cpy(ln[n] + str_len(ln[n]), "  STAYS AS IT IS" + !lng_on, 20), n++;
        str_cpy(ln[n++], "THIS BANK USES THE COPY", 32);
        fmt_int(ln[n], (int32_t)left), str_cpy(ln[n] + str_len(ln[n]), " OF 16 FREE", 16), n++;
        yes = "COPY AND EDIT";
    } else if (q == LNP_KQ_FULL) {
        str_cpy(t, "16 KITS FULL", sizeof t);
        str_cpy(ln[n++], "DELETE ONE FIRST:", 32);
        str_cpy(ln[n++], "ITS PAGE, MORE 2/2", 32);
        no = "BACK";
    } else if (q == LNP_KQ_DEL) {
        const uint8_t *u = lnp_ukw;                      /* (its edit too: what is heard now) */
        tc = RGB(255, 60, 60);
        str_cpy(t, "DELETE ", sizeof t);
        str_cpy(t + 7, tn, sizeof t - 7u), str_cpy(t + str_len(t), "?", 2);
        c = lnp_kit_banks(k, &m);
        if (!c) {
            str_cpy(ln[n++], nm, 32), str_cpy(ln[n++], "NO BANK USES IT", 32);
        } else {
            str_cpy(ln[n], nm, 32), i = str_len(ln[n]);  /* ("K1 DISCO  IN 1 BANK:") */
            lnp_kit_used(ln[n] + i, 32u - i, "  IN ", c), str_cpy(ln[n] + str_len(ln[n]), ":", 2), n++;
            nr = n;                                      /* (the banks' names) */
            for (i = 0, left = 0; i < LNP_SONGS && left < 2u; i++)
                if ((m >> i) & 1u) {
                    char bn[13];
                    lnp_name(i, bn);
                    if (left && text_w(&FONT_S, ln[n]) + text_w(&FONT_S, bn) > 220)
                        break;                           /* (two long names: the first, and how many more) */
                    if (left++)
                        str_cpy(ln[n] + str_len(ln[n]), "  ", 3);
                    str_cpy(ln[n] + str_len(ln[n]), bn, 13);
                }
            n++;
            if (c > left)
                str_cpy(ln[n], "AND ", 32), fmt_int(ln[n] + 4, (int32_t)(c - left)), str_cpy(ln[n] + str_len(ln[n]), " MORE", 8), n++;
            str_cpy(ln[n], c == 1u ? "IT WILL PLAY " : "THEY WILL PLAY ", 32);
            str_cpy(ln[n] + str_len(ln[n]), lnp_kit_nm(DRUM_SAMPLED + u[1] % LNP_UKT_FROM), 10), n++;
            for (i = 0; i < 48u && u[LNP_UKT_DR + i] == (i % 3u ? 0u : u[1]); i++)
                ;
            if (i < 48u)
                str_cpy(ln[n++], "SOUND WILL CHANGE", 32);
        }
        yes = "DELETE THE KIT";                          /* (UX I2: its own words, whole in any language) */
    } else {
        uint32_t own = lnp_kit_bank();
        str_cpy(t, lnp_kit_nm(own), 13), str_cpy(t + str_len(t), "  LEAVES?" + !lng_on, 10);
        str_cpy(ln[n], "THE BANK WILL PLAY ", 32), str_cpy(ln[n] + 19, lnp_kit_nm(k), 13);
        if (text_w(&FONT_S, ln[n]) > 232)                /* (a K of 8 wide letters) */
            str_cpy(ln[n], "THE BANK: ", 32), str_cpy(ln[n] + 10, lnp_kit_nm(k), 13);
        n++;
        str_cpy(ln[n], lnp_kit_nm(own), 32), str_cpy(ln[n] + str_len(ln[n]), "  IS NOT IN THE LIST" + !lng_on, 22), n++;
        yes = "SAVE THE BANK";
    }
    ay = 76 + 19 * (int32_t)n + 14;
    ay = ay < 148 ? 148 : ay;
    for (y = H_HEAD; y < 240; y += 110) {
        int32_t h = 240 - y < 110 ? 240 - y : 110, x;
        uint32_t kx = lnp_kfit(t, 236, 2);
        cv_begin(240, (uint32_t)h, C_BLACK);
        cv_oy = -y;
        cv_rect(0, H_HEAD, 240, 1, C_LINE);
        lnp_textk(120 - (int32_t)(text_w(&FONT_S, t) * (kx ? kx : 1u)) / 2, 40, t, tc, kx ? kx : 1u, 2);
        for (i = 0; i < n; i++) {
            lng_nm = q == LNP_KQ_DEL && i == nr ? ln[i] : 0;   /* (names alone: never translated) */
            lnp_mid(76 + 19 * (int32_t)i, ln[i], C_HI);
        }
        lng_nm = 0;
        if (yes) {
            x = cv_text(12, ay, &FONT_S, lnp_bname(B_SAVE), C_AMB);
            cv_text(cv_text(x, ay, &FONT_S, ": ", C_AMB), ay, &FONT_S, yes, C_AMB);
        }
        x = cv_text(12, yes ? ay + 20 : ay, &FONT_S, lnp_bname(B_HOME), C_GRAY);
        cv_text(cv_text(x, yes ? ay + 20 : ay, &FONT_S, ": ", C_GRAY), yes ? ay + 20 : ay, &FONT_S, no, C_GRAY);
        cv_oy = 0;
        cv_blit(0, (uint32_t)y);
    }
}
/* the question's answer: SAVE yes, HOME no; every knob dropped, PLAY still plays (as RF-11's, lnp_ask_input) */
UI_SMALL static void lnp_kq_input(uint32_t pressed, uint32_t home)
{
    uint32_t k, q = lnp_kq;
    for (k = 0; k < NE; k++)
        panel_enc(k);
    if (pressed & (1u << panel.btn[B_PLAY]))
        transport_req = song.playing ? 2 : 1;
    if (home == BT_TAP && !lnp_home_fired) {
        lnp_kq = 0;
        lnp_gd_eat = 1;                                  /* (SAVE's hold that asked, still down: no more either) */
        ui.force = 1;
        return;
    }
    if (q == LNP_KQ_FULL || !(pressed & (1u << panel.btn[B_SAVE])))
        return;
    lnp_kq = 0;
    ui.force = 1;
    lnp_gd_eat = 1;                                      /* (SAVE's hold and its let-go: this answer's, no more) */
    if (q == LNP_KQ_COPY) {
        lnp_kit_copy();
    } else if (q == LNP_KQ_DEL) {
        lnp_kit_del();
    } else if (lnp_audio_busy()) {
        ui_message("STOP TO SAVE");
    } else {
        lnp_klv_ok = (uint8_t)(drum_kit() + 1u);
        if (lnp_kq_go == 2u)
            lnp_ask_input(1u << panel.btn[B_SAVE], 0);
        else
            lnp_save_held();
        lnp_klv_ok = 0;
    }
}
