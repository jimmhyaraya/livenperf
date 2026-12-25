/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: STATE, what the unit is doing over the editor's SysEx, for the Companion app (web/app/STATE.txt v1,
 * package 2). cmd 99 STATE: sub 0 GET (the state now), 1 WATCH (the state now, then cmd 100 STATE_PUSH whenever a
 * field changes, 33 ms apart at least), 2 UNWATCH. Replies: sub, rc, then the state (GET, WATCH). Read only, nothing
 * written; off until an app asks; the watch ends 10 s after the last request (PING, STATS, STATE...), on a USB reset
 * or with USB gone. sub 3 SCREEN (0.6, the app's help, package 5): the screen shown, by the name the manual's "Every
 * screen" annex gives it (ASCII, 0-terminated, 20 at most); read only, safe playing and in SHOW. (2.0 "sounds",
 * contract 5) 28 bytes, byte 0 still 1 (an app reading 21 reads on): 21 the chosen place 0..15 (127 none), 22 the
 * sounds in the list, 23 the drums muted, 24..26 the places still ringing, bit p (24 places 0..6, 25 7..13, 26 14..15),
 * 27 the chosen one's LAYER partner + 1 (0 none) */
#define LNP_ED_STATE 99u
#define LNP_ED_STATE_PUSH 100u
#define LNP_SV_N 28u
static void ed_begin(uint32_t cmd);                      /* (editor.c, after this file) */
static void ed_send(void);
static int ed_room(void);
static void ed_str(const char *s, uint32_t max);
static uint8_t lnp_sv_on, lnp_sv_rst, lnp_sv_last[LNP_SV_N];
static uint32_t lnp_sv_t;
UI_SMALL static uint32_t lnp_sv_slot(uint32_t k) { return k < LNP_SONGS ? k : 127u; }
UI_SMALL static void lnp_sv_fill(uint8_t *s)
{
    uint32_t bar = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG], six = song.playing ? lnp_six() : 0u, b;
    const page_t *pg = cur_page();
    memset(s, 0, LNP_SV_N);
    s[0] = 1;
    s[1] = (uint8_t)((song.playing != 0) | (lnp_show != 0) << 1 | (ci_on != 0) << 2 | (lnp_latch != 0) << 3 |
                     (lnp_pon != 0) << 4 | (lnp_drop != 0) << 5 | (lnp_mute != 0) << 6);
    b = (uint32_t)lnp_at(lnp_cur, lnp_spos);            /* (its place in the set: the one GLO / EDIT / a row gave) */
    s[2] = b < lnp_set.n ? (uint8_t)b : 127u;
    s[3] = lnp_set.n;
    s[4] = (uint8_t)lnp_sv_slot(lnp_cur);
    s[5] = lnp_scene & 127u;
    s[6] = s[7] = 127;
    if (lnp_qscn != 0xFFu) {
        s[6] = lnp_qscn & 127u;
        if (song.playing && lnp_qat >= six)
            s[7] = (uint8_t)((b = (lnp_qat - six) / bar) > 126u ? 126u : b);
    }
    b = six / bar;
    s[8] = b & 127u, s[9] = (b >> 7) & 127u;
    s[10] = (uint8_t)(six % bar) & 127u;
    b = (uint32_t)song.g[G_BPM];
    s[11] = b & 127u, s[12] = (b >> 7) & 127u;
    s[13] = song.sel & 127u;
    s[14] = (uint8_t)clamp(song.g[G_FILT] + 64, 0, 127);   /* (-64..63: centre 64, as the remote's CC 3) */
    s[15] = fx_space & 127u;
    s[16] = (uint8_t)clamp(song.g[G_DUST], 0, 127);
    s[17] = lnp_pfx & 127u;
    s[18] = lnp_stage ? 0u : ui.home ? 2u : (uint8_t)(lnp_level(pg) & 127u);   /* (2.0, QA QW-V20-E26: MIX, SONG's 5th page, 2) */
    s[19] = lnp_stage || ui.home ? 127u : ui.page & 127u;
    s[20] = (uint8_t)lnp_sv_slot(lnp_cue);
    s[21] = lnp_place < 16u ? lnp_place : 127u;          /* (2.0: the chosen sound, the list, the drums, what rings) */
    s[22] = (uint8_t)(lnp_cur != LNP_NONE ? lnp_nsounds() & 127u : 0u);
    s[23] = (uint8_t)(lnp_drums_muted() != 0);
    for (b = 0; b < 16u; b++)
        if (b != lnp_place && lnp_place_ringing(b))
            s[24u + b / 7u] |= (uint8_t)(1u << (b % 7u));
    b = lnp_place < 16u ? lnp_place_layer(lnp_place) : LNP_NONE;
    s[27] = (uint8_t)(b < 16u ? b + 1u : 0u);
}
/* the screen's name, as the manual's annex: the stage and SHOW's, the menu, the drums', a page's title (FILTER: whose;
 * GLO's: LNP_GLO_TI) */
UI_SMALL static const char *lnp_sv_screen(void)
{
    const page_t *pg = cur_page();
    uint32_t n, k;
    if (ui.menu)
        return "MENU";
    if (lnp_kq)                                          /* (2.5: a user's kit, its questions) */
        return lnp_kq == 1u ? "COPY KIT" : lnp_kq == 2u ? "16 KITS FULL" : lnp_kq == 3u ? "DELETE KIT" : "KIT LEAVES";
    if ((k = (uint32_t)lnp_kin()) != 0u)
        return k == 1u ? "KIT SOUND" : k == 2u ? "KIT MORE" : "KIT NAME";
    if (lnp_show && lnp_show_list)
        return "SHOW BANK ORDER";                        /* (2.2, Jim: was SHOW BANK LIST) */
    if (lnp_stage || lnp_show)                         /* (2.0.1, App AP-4: the screen's and the 2.0 manual's names, */
        return lnp_show ? "SHOW STAGE" : "STAGE";      /* as lnp_ui.c's title: SEQ held is STAGE's, no page of its own) */
    if (on_drum_page() || (!ui.home && pg->graph == GR_LGRV))
        return LNP_DRUM_SIB[lnp_drum_sib_at()];        /* GROOVE GRID KIT DRUM */
    if (ui.home || pg->scope == SC_TRK)
        return "MIX";
    if (pg->graph == GR_LSCNL && !lnp_parts_on)
        return "LAYER";
    if (pg->graph == GR_LSCN2 && !lnp_parts_on)          /* (2.1, the coordinator: the bank's 4/6 as its title and the */
        return "DRUMS";                                  /* 2.1 manual say it, lnp_ui.c lnp_foot_title; PART DRUMS before) */
    if (pg->fam == FAM_GLO) {
        k = lnp_glo_idx(pg->graph, &n, &n);              /* (2.3: by the table, PLAYER CH may be hidden) */
        return k < NELEM(LNP_GLO_TI) ? LNP_GLO_TI[k] : pg->title;
    }
    if (pg->graph == GR_NONE && pg->id[0] == P_FTYPE)
        return "FILTER (EDIT)";
    if (pg->id[0] == P_TFLT)
        return "FILTER (FX)";
    return pg->title;
}
UI_SMALL static void lnp_sv_put(const uint8_t *s) { uint32_t i; for (i = 0; i < LNP_SV_N; i++) ed_b(s[i]); }
UI_SMALL static int lnp_sv_cmd(const uint8_t *a, uint32_t na)   /* cmd 99: the reply built */
{
    uint32_t sub = na ? a[0] : 127u;
    ed_b(sub);
    ed_b(sub > 3u);
    if (sub == 3u)
        ed_str(lnp_sv_screen(), 20);
    else if (sub == 2u)
        lnp_sv_on = 0;
    else if (sub < 2u) {
        lnp_sv_fill(lnp_sv_last);
        lnp_sv_put(lnp_sv_last);
        if (sub)
            lnp_sv_on = 1, lnp_sv_rst = (uint8_t)usb.resets, lnp_sv_t = fm1_ms;
    }
    return 1;
}
/* the main loop (editor.c ed_service, with the editor's own pushes): a field changed, the watch on: pushed */
UI_SMALL static void lnp_state_poll(void)
{
    uint8_t s[LNP_SV_N];
    if (!lnp_sv_on)
        return;
    if (!usb.config || (uint8_t)usb.resets != lnp_sv_rst || fm1_ms - lnp_sv_req > 10000u) {
        lnp_sv_on = 0;
        return;
    }
    if (fm1_ms - lnp_sv_t < 33u || !ed_room())
        return;
    lnp_sv_fill(s);
    if (!memcmp(s, lnp_sv_last, LNP_SV_N))
        return;
    memcpy(lnp_sv_last, s, LNP_SV_N);
    lnp_sv_t = fm1_ms;
    ed_begin(LNP_ED_STATE_PUSH);
    lnp_sv_put(s);
    ed_send();
}
