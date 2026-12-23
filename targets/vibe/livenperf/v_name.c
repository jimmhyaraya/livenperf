/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: NAME with a touch keyboard (UX Expert's n-name-1x.png, approved by Jim 2026-12-16): the song's
 * name (SONG > NAME) and a USER sound's (BROWSE > NAME). 9 x 4 keys, A..Z then 0..9 (pitch 52 x 36, keys 48 x 32); a
 * key writes its letter where the cursor is and moves it on. The row: < > DEL SPACE. Back leaves (a USER name as it
 * was), DATA is SAVE (KNOB 4's first action: the song's ENTER, the USER name's SAVE). The knobs stay the unit's. */

static int vk_user(void) { return lnp_urn_on(); }
static int vk_kit(void) { return lnp_kin() == LNP_KP_NAME; }   /* (2.5) a user's kit's: 8 letters, KNOB 4 DONE */
static uint32_t vk_len(void) { return vk_kit() ? 8u : 12u; }
static void vd_top(const char *what, uint32_t lv), vt_mine(char *b, uint32_t n);   /* (v_drum.c, v_kit.c) */
static int vk_on(void)
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu &&
           (vk_user() || vk_kit() || (cur_page()->graph == GR_LNAME && lnp_cur != LNP_NONE));
}
static const vs_key VK_K[6] = {{"<", 0, VA_PGP}, {">", 0, VA_PGN}, {"DEL", 0, VA_STORE},
                               {"SPACE", 0, VA_TAP}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const char VK_CH[37] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
#define VK_X0 8
#define VK_Y0 72
static int vk_keyrect(int i, int *x, int *y, int *w, int *h)   /* key i's place (A..Z 0..9), 0 past the last (v_io.c) */
{
    if (i < 0 || i >= 36)
        return 0;
    *x = VK_X0 + (i % 9) * 52, *y = VK_Y0 + (i / 9) * 36, *w = 48, *h = 32;
    return 1;
}
static char *vk_buf(uint8_t **pos)                 /* the name under edit (12 + 0) and its cursor */
{
    if (vk_user()) {
        *pos = &lnp_urn_pos;
        return lnp_urn_nm;
    }
    if (vk_kit()) {
        *pos = &lnp_kpos;
        return lnp_knb;
    }
    lnp_nm_sync();
    *pos = &lnp_nm_pos;
    return lnp_nm;
}
static void vk_touched(void)
{
    if (!vk_user() && !vk_kit())
        lnp_hdr_touch();                           /* (the song's: as KNOB 3 marks it changed) */
    lnp_gen++;
    ui.force = 1;
}
static void vk_put(char c)                         /* a letter at the cursor, the cursor on */
{
    uint8_t *p;
    char *b = vk_buf(&p);
    b[*p % vk_len()] = c;
    if (*p + 1u < vk_len())
        (*p)++;
    vk_touched();
}
static void vk_key(int i)                          /* (the control flow) */
{
    uint8_t *p;
    char *b = vk_buf(&p);
    uint32_t a = VK_K[i % 6].act, k;
    if (a == VA_PGP && *p > 0u)
        (*p)--, ui.force = 1;
    else if (a == VA_PGN && *p + 1u < vk_len())
        (*p)++, ui.force = 1;
    else if (a == VA_STORE) {                      /* DEL: the letter out, the rest moves left */
        for (k = *p; k + 1u < vk_len(); k++)
            b[k] = b[k + 1u];
        b[vk_len() - 1u] = ' ';
        vk_touched();
    } else if (a == VA_TAP) {
        vk_put(' ');
    }
}
static void vk_touch(int x, int y)
{
    int c, r;
    if (y >= 40 && y < 68 && x >= 112 && x < 112 + (int)vk_len() * 22) {   /* the name: the cursor where touched */
        uint8_t *p;
        vk_buf(&p);
        *p = (uint8_t)((x - 112) / 22);
        ui.force = 1;
        return;
    }
    if (y >= 282) {
        vk_key(x / 80);
        return;
    }
    if (x < VK_X0 || y < VK_Y0)
        return;
    c = (x - VK_X0) / 52, r = (y - VK_Y0) / 36;
    if (c < 9 && r < 4 && (x - VK_X0) % 52 < 48 && (y - VK_Y0) % 36 < 32)
        vk_put(VK_CH[r * 9 + c]);
}
static void vk_draw(void)
{
    uint8_t *p;
    char *b = vk_buf(&p), v[8], ch[4] = {0, 0, 0, 0};
    const lnp_acts_t *t;
    int i, x;
    lnp_act = 0;                                   /* (DATA: SAVE's first action, the name's own) */
    t = lnp_acts();
    if (vk_kit()) {
        char h[16];
        vt_mine(h, sizeof h);
        vd_top(h, lnp_pick_lv());
    } else {
        vs_brw_head2(LNP_V21 && !vk_user() ? -2 : -1);
    }
    vg_text(vk_user() ? VT("SOUND NAME", "PRESET NAME") : vk_kit() ? "KIT NAME" : "NAME", 12, 46, VG_SMALL, VS_DIM, VG_LEFT);
    for (i = 0, x = 112; i < (int)vk_len(); i++, x += 22) {   /* the name, the letter under edit marked */
        char c[2] = {b[i], 0};
        if (c[0] != ' ')
            vg_text(c, x + 11, 40, VG_BIG, i == *p ? 0xFFFFFF : VS_HI, VG_CENTER);
        vg_rect(x + 2, 64, 18, i == *p ? 3 : 1, i == *p ? VS_AM : VS_SEP);
    }
    if (vk_kit()) {                                /* (UX: two kits may have a name; the number tells them) */
        char w[32];
        str_cpy(w, DRUM_KIT_NAMES[DRUM_UKT + (lnp_uke ? lnp_uke - 1u : 0u)], sizeof w);
        str_cpy(w + str_len(w), " ALWAYS SHOWS WITH IT", sizeof w - str_len(w));
        vg_text(w, 474, 46, VG_SMALL, VS_DIM, VG_RIGHT);
    }
    vg_rect(0, 68, 480, 1, VS_SEP);
    for (i = 0; i < 36; i++) {
        int kx, ky, kw, kh;
        char c[2] = {VK_CH[i], 0};
        vk_keyrect(i, &kx, &ky, &kw, &kh);
        vg_rect(kx, ky, kw, kh, VS_BG2);
        vg_frame(kx, ky, kw, kh, 1, VS_DIM);
        vg_text(c, kx + kw / 2, ky + 7, VG_BOLD, VS_HI, VG_CENTER);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    if (vk_kit())
        vn_knob4(VS_CX[0], "", "", VS_TCOL[0], 0, 0);
    else if (vk_user())
        vn_knob4(VS_CX[0], "TYPE", lnp_u_kind(lnp_urn_k), VS_TCOL[0], 1, 0);
    else
        vn_knob4(VS_CX[0], "SIG", LNP_SIG[lnp_sig_now % LNP_NSIG], VS_TCOL[0], 1, 0);
    fmt_int(v, (int32_t)*p + 1);
    str_cpy(v + str_len(v), vk_kit() ? "/8" : "/12", 4);
    vn_knob4(VS_CX[1], "POS", v, VS_TCOL[1], 1, 0);
    vg_rect(VS_CX[1] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[1] + 4, 266, (int)((*p + 1u) * 100u / vk_len()), 3, VS_TCOL[1]);
    ch[0] = b[*p % vk_len()];
    if (ch[0] == ' ')
        str_cpy(ch, "SPC", sizeof ch);
    vn_knob4(VS_CX[2], "CHAR", ch, VS_TCOL[2], 1, 0);
    if (vk_kit())
        vn_knob4(VS_CX[3], "SAVE", "DONE", VS_TCOL[3], 1, 1);
    else
        vn_knob4(VS_CX[3], "SAVE", t ? vt_act(LNP_AN[t->a[0] >> 3]) : "", VS_TCOL[3], t != 0, 1);
    {
        const char *sub[6] = {0, 0, 0, 0, 0, 0};
        vs_key kk[6];
        memcpy(kk, VK_K, sizeof kk);
        kk[3].cap = LGC("KEY", "SPACE");           /* (i18n: the space bar, not the SPACE macro) */
        kk[2].cap = " ";                           /* (2.5, UX) an arrow: a letter, not the kit, goes */
        vn_keys_draw(kk, sub, 0u);
        vg_tri(188, 301, 199, 293, 199, 309, vs_down == 2 ? 0x000000 : VS_HI);
        vg_rect(199, 299, 14, 4, vs_down == 2 ? 0x000000 : VS_HI);
    }
    vn_msg();
}
