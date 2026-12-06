/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: STATE, what the unit is doing over the editor's SysEx, for the Companion app (web/app/STATE.txt v1,
 * package 2). cmd 99 STATE: sub 0 GET (the state now), 1 WATCH (the state now, then cmd 100 STATE_PUSH whenever a
 * field changes, 33 ms apart at least), 2 UNWATCH. Replies: sub, rc, then the state (GET, WATCH). Read only, nothing
 * written; off until an app asks; the watch ends 10 s after the last request (PING, STATS, STATE...), on a USB reset
 * or with USB gone */
#define LNP_ED_STATE 99u
#define LNP_ED_STATE_PUSH 100u
#define LNP_SV_N 21u
static void ed_begin(uint32_t cmd);                      /* (editor.c, after this file) */
static void ed_send(void);
static int ed_room(void);
static uint8_t lnp_sv_on, lnp_sv_rst, lnp_sv_last[LNP_SV_N];
static uint32_t lnp_sv_t;
UI_SMALL static uint32_t lnp_sv_slot(uint32_t k) { return k < LNP_SONGS ? k : 127u; }
UI_SMALL static void lnp_sv_fill(uint8_t *s)
{
    uint32_t i, bar = 2u * LNP_SIGE[lnp_sig_now % LNP_NSIG], six = song.playing ? lnp_six() : 0u, b;
    const page_t *pg = cur_page();
    memset(s, 0, LNP_SV_N);
    s[0] = 1;
    s[1] = (uint8_t)((song.playing != 0) | (lnp_show != 0) << 1 | (ci_on != 0) << 2 | (lnp_latch != 0) << 3 |
                     (lnp_pon != 0) << 4 | (lnp_drop != 0) << 5 | (lnp_mute != 0) << 6);
    s[2] = 127;
    for (i = lnp_set.n; i--;)                            /* (its first place; the cursor's when it points to it) */
        if (lnp_set.slot[i] == lnp_cur && (s[2] == 127u || i == lnp_pos))
            s[2] = (uint8_t)i;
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
    s[18] = lnp_stage || ui.home ? 0u : (uint8_t)(lnp_level(pg) & 127u);
    s[19] = lnp_stage || ui.home ? 127u : ui.page & 127u;
    s[20] = (uint8_t)lnp_sv_slot(lnp_cue);
}
UI_SMALL static void lnp_sv_put(const uint8_t *s) { uint32_t i; for (i = 0; i < LNP_SV_N; i++) ed_b(s[i]); }
UI_SMALL static int lnp_sv_cmd(const uint8_t *a, uint32_t na)   /* cmd 99: the reply built */
{
    uint32_t sub = na ? a[0] : 127u;
    ed_b(sub);
    ed_b(sub > 2u);
    if (sub == 2u)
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
