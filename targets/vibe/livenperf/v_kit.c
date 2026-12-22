/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA
 * LIVEnPERF 2.5 on VIBE and TRAWUN: the user's kits, native (UX kits-usuario-pantallas; Product Owner's specification 4).
 * The core does everything (firmware/src/lnp_kit.c): this draws what it holds, and the keys and the touch are its SAVE,
 * its HOME and its KNOB 4.
 *   in the kit     SOUND and MORE: the 16 drums of v_drum.c with the kit's marks, violet (what is a kit's, not the bank's);
 *                  NAME is v_name.c's keyboard
 *   the questions  full screen, over any page: COPY, 16 KITS FULL, DELETE, and the kit that leaves with a bank saved */
#define VT_VIO 0xB070FF

static const vs_key VT_SK[6] = {{"GLO", 0, VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VT_MK[6] = {{"GLO", 0, VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                                {"NAME", 0, VA_NAME}, {"COPY", 0, VA_NEW}, {"DELETE", 0, VA_STORE}};   /* (MORE's KNOB 4, a touch each) */
static vs_key VT_KK[6] = {{"GLO", 0, VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                          {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static int vt_tap(void)                            /* KIT: what SAVE does with the kit there: 0 nothing, 1 copy, 2 in */
{
    uint32_t k = drum_kit();
    return k >= DRUM_UKT ? 2 * (lnp_ukt_at(k - DRUM_UKT) != 0) : k < DRUM_USR && lnp_cur != LNP_NONE;
}
static const vs_key *vt_keys(void)                 /* KIT's and the kit's own rows */
{
    int t = vt_tap();
    if (lnp_kin())
        return lnp_kin() == LNP_KP_MORE ? VT_MK : VT_SK;
    VT_KK[5].cap = !t ? 0 : t == 2 ? LGC("KIT", "EDIT") : "COPY";
    VT_KK[5].sub = t ? "KIT" : 0;
    VT_KK[5].act = t ? VA_SAVE : VA_NONE;
    return VT_KK;
}
static int vt_key(uint32_t a)                      /* (the control flow) 1: taken */
{
    if (a == VA_SAVE) {
        vq_put(VQ_TAP, B_SAVE, 80, 0);
        return 1;
    }
    if (lnp_kin() != LNP_KP_MORE || (a != VA_NAME && a != VA_NEW && a != VA_STORE))
        return 0;
    lnp_kact = a == VA_NAME ? 0u : a == VA_NEW ? 1u : 2u;
    vq_put(VQ_TAP, B_SAVE, 80, 0);
    return 1;
}
static const char *vt_nm(uint32_t k)               /* a kit's name: never translated ("K3 EMPTY" is) */
{
    const char *s = lnp_kit_nm(k);
    return k >= DRUM_UKT && !lnp_ukt_at(k - DRUM_UKT) ? s : VR(s);
}
static void vt_cat(char *b, uint32_t n, const char *s) { str_cpy(b + str_len(b), s, n - str_len(b)); }
static void vt_num(char *b, uint32_t n, int32_t v)
{
    char t[8];
    fmt_int(t, v);
    vt_cat(b, n, t);
}
static void vt_sgn(char *b, uint32_t n, int32_t v) { vt_cat(b, n, v > 0 ? "+" : ""), vt_num(b, n, v); }
static void vt_mine(char *b, uint32_t n)           /* "MY KIT K3": the header's */
{
    str_cpy(b, "MY KIT ", n);
    vt_cat(b, n, DRUM_KIT_NAMES[DRUM_UKT + (lnp_uke ? lnp_uke - 1u : 0u)]);
}
/* the row of tabs in the kit: SOUND, MORE; its name; how many banks play it (all of them change with it) */
static void vt_tabs(void)
{
    char b[32];
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        int x = vd_tab_x(k), on = lnp_kin() == (int)k + LNP_KP_SOUND;
        if (on)
            vg_rect(x, 42, VD_TW, 25, VT_VIO);
        else
            vg_frame(x, 42, VD_TW, 25, 1, VS_SEP);
        vg_text(k ? "MORE" : LGC("KIT", "SOUND"), x + VD_TW / 2, 46, VG_BOLD, on ? 0x000000 : VS_MID, VG_CENTER);
    }
    vg_text(vt_nm(DRUM_UKT + lnp_uke - 1u), 180, 42, VG_BIG, VT_VIO, VG_LEFT);
    str_cpy(b, "USED IN ", sizeof b);
    vt_num(b, sizeof b, lnp_kused);
    vt_cat(b, sizeof b, lnp_kused == 1u ? " BANK" : " BANKS");
    vg_text(b, 474, 48, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static void vt_tab_touch(int x)
{
    int k = lnp_kin() - LNP_KP_SOUND, j;
    for (j = 0; j < 2; j++)
        if (x >= vd_tab_x((uint32_t)j) && x < vd_tab_x((uint32_t)j) + VD_TW && j != k)
            vq_put(VQ_ENC, EN_SELECT, (int16_t)((j - k) * 256), 0);
}
static int vt_differs(uint32_t i)                  /* drum i is not as in the kit it came from */
{
    const uint8_t *d = lnp_ukw + LNP_UKT_DR + 3u * i;
    return d[0] != lnp_ukw[1] || d[1] || d[2];
}
/* the line under the pads. KIT: what the kit is, what SAVE does with it; in the kit: what the bank adds, or whose it is */
static void vt_line(void)
{
    char b[48], tb[4 + LNP_KNM];
    const char *t = "", *h = b;
    uint32_t tc = VS_AM, hc = VS_MID;
    b[0] = 0;
    if (lnp_kin() == LNP_KP_MORE) {
        str_cpy(b, "KNOB 4: NAME COPY DELETE", sizeof b);
    } else if (lnp_kin()) {
        int32_t tu = drum_tune[drum_lane], de = drum_dec[drum_lane];
        if (tu || de) {                            /* (the bank's own under it, DRUM) */
            str_cpy(b, "THIS BANK ADDS ", sizeof b), hc = VS_AM;
            if (tu)
                vt_cat(b, sizeof b, "TUNE "), vt_sgn(b, sizeof b, tu);
            if (tu && de)
                vt_cat(b, sizeof b, " ");
            if (de)
                vt_cat(b, sizeof b, "DECAY "), vt_sgn(b, sizeof b, de);
        } else {
            str_cpy(b, "THE KIT ITSELF: ALL ITS BANKS", sizeof b);
        }
    } else if (drum_page == 1u) {
        uint32_t k = drum_kit(), own = lnp_kit_bank();
        t = lnp_kit_tag(tb, sizeof tb);
        if (own < DRUM_UKT && own != k && !lnp_kit_shown(own))
            str_cpy(b, "TURN BACK FOR ", sizeof b), vt_cat(b, sizeof b, lnp_kit_nm(own));
        else if (k >= DRUM_UKT)
            h = lnp_ukt_at(k - DRUM_UKT) ? "ENTER: EDIT THIS KIT" : "";
        else if (k < DRUM_USR)
            h = lnp_kit_shown(k) ? "ENTER: COPY TO EDIT" : "ENTER: COPY TO KEEP IT";
    } else {
        t = lnp_dtw_tuned(drum_kit()) ? "TUNED" : "", h = "TUNE, DECAY: THIS BANK", hc = VS_DIM;
    }
    {
        int w = t[0] ? vg_text_width(t, VG_SMALL) : 0, w2 = h[0] ? vg_text_width(h, VG_SMALL) : 0,
            x = 240 - (w + w2 + (w && w2 ? 24 : 0)) / 2;
        if (w)
            vg_text(t, x, 204, VG_SMALL, tc, VG_LEFT), x += w + 24;
        if (w2)
            vg_text(h, x, 204, VG_SMALL, hc, VG_LEFT);
    }
}

/* ---- the questions ---- */
#define VT_QY 204
#define VT_QH 70
static int vt_q_on(void) { return lnp_kq != LNP_KQ_NO; }
static const vs_key *vt_q_keys(void)
{
    static vs_key K[6];
    K[0].cap = lnp_kq == LNP_KQ_COPY ? "COPY" : lnp_kq == LNP_KQ_DEL ? "DELETE" : lnp_kq == LNP_KQ_LEAVE ? "SAVE" : 0;
    K[1].cap = lnp_kq == LNP_KQ_FULL ? "BACK" : "CANCEL";
    return K;
}
static void vt_q_do(int i)
{
    if (i == 0 && lnp_kq != LNP_KQ_FULL)
        vq_put(VQ_TAP, B_SAVE, 80, 0);
    else if (i == 1)
        vq_put(VQ_TAP, B_HOME, 80, 0);
}
static void vt_q_touch(int x, int y)
{
    if (y >= 282)
        vt_q_do(x / 80);
    else if (y >= VT_QY && y < VT_QY + VT_QH)
        vt_q_do(lnp_kq == LNP_KQ_FULL ? 1 : x >= 240);
}
static void vt_q_box(int x, const char *what, const char *key, uint32_t c)
{
    vg_frame(x, VT_QY, 226, VT_QH, 1, c);
    vg_text(what, x + 113, VT_QY + 10, VG_BIG, c, VG_CENTER);
    vg_text(key, x + 113, VT_QY + 46, VG_BOLD, VS_DIM, VG_CENTER);
}
static void vt_q_draw(void)
{
    char t[24], ln[6][64], nm[LNP_KNM], tn[LNP_KNM];
    uint32_t n = 0, raw = 0, vio = 0, i, left, m, c, q = lnp_kq,
             k = q == LNP_KQ_DEL && lnp_uke ? DRUM_UKT + lnp_uke - 1u : drum_kit();
    int del = q == LNP_KQ_DEL, dy;
    str_cpy(nm, lnp_kit_nm(k), sizeof nm);
    str_cpy(tn, k >= DRUM_UKT ? DRUM_KIT_NAMES[k] : nm, sizeof tn);   /* (a K by its number: two may have a name) */
    if (q == LNP_KQ_COPY) {
        (void)lnp_kit_free(&left);
        str_cpy(t, k >= DRUM_UKT ? "COPY " : "COPY KIT ", sizeof t), vt_cat(t, sizeof t, tn), vt_cat(t, sizeof t, "?");
        str_cpy(ln[n], nm, sizeof ln[n]), vt_cat(ln[n], sizeof ln[n], " STAYS AS IT IS"), n++;
        str_cpy(ln[n++], "THIS BANK USES THE COPY", sizeof ln[0]);
        ln[n][0] = 0, vt_num(ln[n], sizeof ln[n], (int32_t)left), vt_cat(ln[n], sizeof ln[n], " OF 16 FREE"), n++;
    } else if (q == LNP_KQ_FULL) {
        str_cpy(t, "16 KITS FULL", sizeof t);
        str_cpy(ln[n++], "DELETE ONE FIRST:", sizeof ln[0]);
        str_cpy(ln[n++], "IN ITS PAGE, MORE", sizeof ln[0]);
    } else if (del) {
        const uint8_t *u = lnp_ukw;
        str_cpy(t, "DELETE ", sizeof t), vt_cat(t, sizeof t, tn), vt_cat(t, sizeof t, "?");
        vio = raw = 1u << n, str_cpy(ln[n++], nm, sizeof ln[0]);
        c = lnp_kit_banks(k, &m);
        if (!c) {
            str_cpy(ln[n++], "NO BANK USES IT", sizeof ln[0]);
        } else {
            str_cpy(ln[n], "USED IN ", sizeof ln[n]), vt_num(ln[n], sizeof ln[n], (int32_t)c);
            vt_cat(ln[n], sizeof ln[n], c == 1u ? " BANK" : " BANKS"), n++;
            raw |= 1u << n, ln[n][0] = 0;
            for (i = 0, left = 0; i < LNP_SONGS && left < 4u; i++)
                if ((m >> i) & 1u) {
                    char bn[16];
                    lnp_name(i, bn);
                    if (left++)
                        vt_cat(ln[n], sizeof ln[n], "   ");
                    vt_cat(ln[n], sizeof ln[n], bn);
                }
            n++;
            if (c > left)
                str_cpy(ln[n], "AND ", sizeof ln[n]), vt_num(ln[n], sizeof ln[n], (int32_t)(c - left)), vt_cat(ln[n], sizeof ln[n], " MORE"), n++;
            str_cpy(ln[n], c == 1u ? "IT WILL PLAY " : "THEY WILL PLAY ", sizeof ln[n]);
            vt_cat(ln[n], sizeof ln[n], lnp_kit_nm(DRUM_SAMPLED + u[1] % LNP_UKT_FROM)), n++;
            for (i = 0; i < 16u && !vt_differs(i); i++)
                ;
            if (i < 16u)
                str_cpy(ln[n++], "SOUND WILL CHANGE", sizeof ln[0]);
        }
    } else {
        uint32_t own = lnp_kit_bank();
        str_cpy(t, lnp_kit_nm(own), sizeof t), vt_cat(t, sizeof t, " LEAVES?");
        str_cpy(ln[n], "THE BANK WILL PLAY ", sizeof ln[n]), vt_cat(ln[n], sizeof ln[n], nm), n++;
        str_cpy(ln[n], lnp_kit_nm(own), sizeof ln[n]), vt_cat(ln[n], sizeof ln[n], " IS NOT IN THE LIST"), n++;
    }
    vd_top("KIT", lnp_pick_lv());
    i = vg_text_width(t, VG_BIG | VG_X2) <= 464 ? VG_BIG | VG_X2 : VG_BIG;
    vg_text(t, 240, i == VG_BIG ? 58 : 42, (int)i, del ? VS_RE : VS_AM, VG_CENTER);
    dy = n > 5u ? 17 : 19;
    for (i = 0; i < n; i++)
        vg_text((raw >> i) & 1u ? VR(ln[i]) : ln[i], 240, 100 + (int)i * dy, VG_BOLD, (vio >> i) & 1u ? VT_VIO : VS_HI, VG_CENTER);
    if (q == LNP_KQ_FULL) {
        vt_q_box(127, "BACK", "RETURN", VS_AM);
    } else {
        vt_q_box(10, q == LNP_KQ_COPY ? "COPY AND EDIT" : del ? "DELETE" : "SAVE THE BANK", "ENTER", del ? VS_RE : VS_GR);
        vt_q_box(244, "CANCEL", "RETURN", VS_AM);
    }
    vn_keys_draw(vt_q_keys(), (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
    vn_msg();
}
#ifdef LG_LOG                                      /* (targets/i18n/tests/kits.mjs) the bank stored with factory kit k, a hidden one */
__attribute__((export_name("lg_test_hidden"))) void lg_test_hidden(void)
{
    uint32_t k;
    for (k = 0; k < 32u && ((LNP_KIT_SHOWN >> k) & 1u); k++)
        ;
    TDRUM->p[P_E0] = (int16_t)(DRUM_SAMPLED + k);
    (void)lnp_put(lnp_cur, 1);
    lnp_load_now(lnp_cur);
}
#endif
