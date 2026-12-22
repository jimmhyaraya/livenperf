/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: the native SOUNDS and PUT ON (UX Expert's n-sounds-1x.png and n-puton-1x.png, approved by Jim
 * 2026-12-16). SOUNDS: the song's 16 sounds as rows (number, name, engine, its level, the track that plays it), the tabs
 * SOUNDS / BROWSE, KNOB 1 SOUND, 2 ON, 3 LEVEL, 4 the action SAVE runs. PUT ON: the places the sound can go, SAVE puts
 * it there. Read from the core as lnp_graph_snd / lnp_pon_box read it; what a key or a touch does is what the unit's
 * knob or SAVE does (lnp_knob_snd, lnp_pon_*): nothing of the core changed. */

static int vn_on(void)                             /* the native SOUNDS instead of the FM-1's picture */
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && cur_page()->graph == GR_LSND &&
           lnp_cur != LNP_NONE && !lnp_pon_on() && !lnp_usub_on() && !lnp_lconf && !lnp_urn_on();
}
static int vo_on(void)                             /* PUT ON, from SOUNDS or BROWSE */
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && lnp_pon_on() != 0;
}

/* the rows (positions are tables: UX Expert / Jim may move them) */
#if LNP_VIEW_SOUNDS                                /* (2.0: TO chooses the sound, PUT ON is BROWSE's) */
static const vs_key VN_K[6] = {{"GLO", 0, VA_GLO}, {"CHOOSE", 0, VA_PUTON}, {0, 0, VA_NONE},
#else
static const vs_key VN_K[6] = {{"GLO", 0, VA_GLO}, {"PUT ON", 0, VA_PUTON}, {0, 0, VA_NONE},
#endif
                               {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};

static void vn_keys_draw(const vs_key *K, const char *const sub[6], uint32_t dead)
{
    int i;
    vg_rect(0, 280, 480, 1, VS_SEP);
    for (i = 0; i < 6; i++) {
        int a = i * 80, on = vs_down == i, dd = (int)(dead >> i) & 1;
        const char *sb = sub[i] ? sub[i] : K[i].sub;
        if (!K[i].cap || vs_dup(&K[i]))
            continue;
        vg_rect(a + 2, 284, 76, 34, on ? VS_AM : VS_BG2);
        if (!on)
            vg_frame(a + 2, 284, 76, 34, 1, K[i].act == VA_SAVE ? VS_HI : VS_MID);
        if (sb && *sb) {
            vg_text(K[i].cap, a + 40, 285, VG_BOLD, on ? 0x000000 : dd ? VS_DIM : VS_HI, VG_CENTER);
            vg_text(sb, a + 40, 301, VG_SMALL, on ? 0x000000 : K[i].act == VA_SNDS ? VS_HI : VS_DIM, VG_CENTER);
        } else {
            vg_text(K[i].cap, a + 40, 293, VG_BOLD, on ? 0x000000 : dd ? VS_DIM : VS_HI, VG_CENTER);
        }
    }
}
static void vn_msg(void)
{
    if (ui.msg_t && !vs_vol && vs_msg_ok()) {
        vg_rect(0, 263, 480, 17, 0xFFFFFF);
        vg_text(ui.msg, 240, 263, VG_BOLD, 0x000000, VG_CENTER);
    }
}
static void vn_knob4(int x, const char *lb, const char *v, uint32_t c, int lit, int last)
{
#if LNP_V21
    if (lb && str_eq(lb, "SAVE"))                  /* (2.1, UX: the VIBE's key is ENTER; SAVE is the FM-1's) */
        lb = "ENTER";
#endif
    vg_text(lb, x + 4, 224, VG_BOLD, c, VG_LEFT);
    vg_text(v, x + 4, 238, VG_BIG, lit ? VS_HI : VS_DIM, VG_LEFT);
    if (!last)
        vg_rect(x + 114, 224, 1, 52, VS_SEP);
}

/* ---- SOUNDS ---- */
#define VN_ROWS 6u
static uint8_t vn_first;
static uint32_t vn_trk(uint32_t n)                 /* the track that plays sound n (NTRK none), as lnp_graph_snd marks it */
{
    return lnp_snd_trk(n);
}
static const char *vn_eng(uint32_t n, char *b)     /* sound n's engine, as stored (KIT and its kit for the drums) */
{
    const lnp_csong_t *c = lnp_csong(lnp_cur);
    const lnp_plc_t *p;
    uint32_t u, h = vn_trk(n);
#if LNP_VIEW_SOUNDS                                /* (2.0, QA VB-41: the v5 place, read by the core) */
    {
        char nm[16];
        (void)c, (void)p, (void)u, (void)h;
        if (n >= 16u || !lnp_place_info(n, nm, b))
            return "";
        return b;
    }
#endif
    if (!c)                                        /* (not stored yet: as its track plays it) */
        return h < NPART ? N_ENGNAME[trk[h].eng_req % NENGINES] : "";   /* (stored: a track may be lending it to the
                                                    * sound heard while KNOB 1 picks, lnp_pv_hear) */
    p = &c->plc[n % LNP_SNDS];
    if ((p->kind & LNP_PL_KIND) == LNP_SND_EMPTY)
        return "";
    if ((p->kind & LNP_PL_KIND) == LNP_SND_DRUM) {
        str_cpy(b, "KIT ", 12);
        str_cpy(b + 4, lnp_kit_nm((uint32_t)clamp(p->preset, 0, DRUM_KITS - 1)), 8);
        return b;
    }
    u = p->ulo + 256u * p->uhi;
    return N_ENGNAME[(u ? up_crec(u - 1u)->engine : p->engine) % NENGINES];
}
static void vn_rows(void)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    const lnp_csong_t *c = lnp_csong(lnp_cur);
    uint32_t row, n, sel = lnp_snd_sel;
    int f = (int)sel - 2;
    f = f < 0 ? 0 : f > (int)(LNP_SNDS - VN_ROWS) ? (int)(LNP_SNDS - VN_ROWS) : f;
    vn_first = (uint8_t)f;
    for (row = 0; row < VN_ROWS; row++) {
        int y = 72 + (int)row * 24, on, big;
        uint32_t kd, h, lv, cl, c2;
        char tag[4], nm[16], eb[12];
        n = (uint32_t)f + row;
        on = n == sel;
        kd = lnp_snd_kind(s, n);
        h = vn_trk(n);
        if (on)
            vg_rect(0, y, 480, 23, VS_AM);
        fmt_int(tag, (int32_t)n + 1);
        lnp_lbl_n = 12;                            /* (2.1, UX: the full name, as STAGE and PRESETS) */
        lnp_snd_label(nm, lnp_cur, n);
        lnp_lbl_n = 8;
        big = on && vg_text_width(nm, VG_BIG) <= 132;   /* (2.2, UX: the marked row at 16 px caps, where it fits) */
        while (!big && str_len(nm) > 1u && vg_text_width(nm, VG_MED) > 132)
            nm[str_len(nm) - 1u] = 0;
        cl = on ? 0x000000 : kd == LNP_SND_EMPTY ? VS_DIM : n >= LNP_SND && !LNP_VIEW_SOUNDS ? VS_MID : VS_HI;
        c2 = on ? 0x000000 : VS_DIM;
        vg_text(tag, 12, y + 4, VG_BOLD, c2, VG_LEFT);
        vg_text(nm, 40, big ? y - 1 : y + 4, big ? VG_BIG : VG_MED, cl, VG_LEFT);
        if (kd != LNP_SND_EMPTY)                   /* (QA VB-39: no empty text on an empty place) */
            vg_text(vn_eng(n, eb), 176, y + 4, VG_SMALL, c2, VG_LEFT);
        if (kd != LNP_SND_EMPTY && LNP_ENTRY(n))
            vg_text("ON 1", 250, y + 4, VG_SMALL, c2, VG_LEFT);   /* (ENTRY BAR: its arp waits for the 1) */
        if (kd != LNP_SND_EMPTY) {                 /* its level: the track's, or the one kept with it */
#if LNP_VIEW_SOUNDS
            int32_t pn;
            lv = lnp_mix_val(n, &pn);              /* (2.0: the core's, v5 place or its player) */
            if (1)
                ;
            else
#endif
            if (h == TRK_DRUM)
                lv = (uint32_t)song.g[G_DRLVL];
            else if (h < NTRK)
                lv = (uint32_t)trk[h].p[P_LEVEL];
            else
                lv = c && c->plc[n].level != LNP_LV_OWN ? c->plc[n].level : LNP_LV_DEF;
            vg_rect(290, y + 10, 90, 3, on ? 0x5A3A10 : VS_SEP);
            vg_rect(290, y + 10, (int)(lv * 90u / 127u), 3, on ? 0x000000 : h < NTRK ? VS_AM : VS_DIM);
        }
#if LNP_VIEW_SOUNDS                                /* (2.0) the row is the place: no badge, "▶" still ringing */
        if (n < 16u && lnp_place_ringing(n))
            vg_text("\xE2\x96\xB6", 460, y + 4, VG_BOLD, on ? 0x000000 : VS_GR, VG_CENTER);
        if (0)
#endif
        {                                          /* the tracks that play it, their colours, from the right */
            int x = 448;
            uint32_t t;
            for (t = NTRK; t-- > 0u;) {
                char tn[4];
                if (t == TRK_DRUM ? !(h == TRK_DRUM) : !(t < NPART && lnp_tsnd[t] == n))
                    continue;
                v_ttag(tn, t);
                vg_rect(x, y + 3, 22, 17, on ? 0x000000 : v_tcol(t));
                vg_text(tn, x + 11, y + 4, VG_BOLD, on ? VS_AM : 0x000000, VG_CENTER);
                x -= 26;
            }
        }
    }
}
static void vn_knobs(void)                         /* as lnp_cols_snd: SOUND n/16, ON, LEVEL, the action */
{
    const lnp_acts_t *t = lnp_acts();
    uint32_t h = lnp_snd_trk(lnp_snd_sel);
    char v[16], on[4], lv[16];
    const char *un = "";
    fmt_int(v, (int32_t)lnp_snd_sel + 1);
    str_cpy(v + str_len(v), "/16", 4);
#if LNP_VIEW_SOUNDS                                /* (QA VBF-SCR-8: as the model, KEYS on the chosen one) */
    char ok[6];
    str_cpy(ok, lnp_snd_sel == lnp_place ? "KEYS" : "--", sizeof ok);
    (void)on;
#define VN_ON ok
#else
    if (h == TRK_DRUM || h < NPART)
        v_ttag(on, h);
    else
        str_cpy(on, "--", sizeof on);
#define VN_ON on
#endif
    if (h == TRK_DRUM)
        param_format(&GP[G_DRLVL], song.g[G_DRLVL], lv, &un);
    else if (h < NTRK)
        param_format(&TP[P_LEVEL], trk[h].p[P_LEVEL], lv, &un);
    else
        str_cpy(lv, "--", sizeof lv);
    if (h < NTRK && un && *un && str_len(lv) + str_len(un) < sizeof lv)   /* (QA VB-19: dB, as STAGE says it) */
        str_cpy(lv + str_len(lv), un, sizeof lv - str_len(lv));
    vg_rect(0, 220, 480, 1, VS_SEP);
    vn_knob4(VS_CX[0], lnp_snd_sel >= LNP_SND && !LNP_VIEW_SOUNDS ? "PRESET" : VT("SOUND", "PRESET"), v, VS_TCOL[0], 1, 0);   /* (QA VBF-SCR-9) */
    vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[0] + 4, 266, (int)((lnp_snd_sel + 1u) * 100u / LNP_SNDS), 3, VS_TCOL[0]);
    vn_knob4(VS_CX[1], LGC("KEYS", "ON"), VN_ON, VS_TCOL[1], h < NTRK, 0);
    vn_knob4(VS_CX[2], "LEVEL", lv, VS_TCOL[2], h < NTRK, 0);
    if (h < NTRK) {
        uint32_t l = (uint32_t)(h == TRK_DRUM ? song.g[G_DRLVL] : trk[h].p[P_LEVEL]);
        vg_rect(VS_CX[2] + 4, 266, 100, 3, VS_SEP);
        vg_rect(VS_CX[2] + 4, 266, (int)(l * 100u / 127u), 3, VS_TCOL[2]);
    }
    {
        const char *av = t ? LNP_AN[t->a[lnp_act % t->n] >> 3] : "";
        if (LNP_V21 && str_eq(av, "ENTER"))
            av = "EDIT";                           /* (2.1, UX: ENTER and what it does; here the preset's pages) */
        vn_knob4(VS_CX[3], VT("SAVE", "ENTER"), av, VS_TCOL[3], t != 0, 1);
    }
}
static int vn_full(void)
{
    return lnp_snd_kind(lnp_song(lnp_cur), lnp_snd_sel) != LNP_SND_EMPTY;
}
static void vn_draw(void)
{
    const lnp_acts_t *t = lnp_acts();
    char on[4];
    const char *sub[6] = {0, LNP_VIEW_SOUNDS ? 0 : on, 0, 0, 0, 0};   /* (QA VBF-SCR-8: no number under CHOOSE) */
    uint32_t h = lnp_snd_trk(lnp_snd_sel);
    v_ttag(on, h < NPART || h == TRK_DRUM ? h : song.sel % 3u);
    vs_brw_head2(0);
    vn_rows();
    vn_knobs();
#if LNP_VIEW_SOUNDS
    vn_keys_draw(VN_K, sub, vn_full() && lnp_snd_sel != lnp_place ? 0u : 2u);   /* (QA D4: CHOOSE on the chosen one does nothing) */
#else
    vn_keys_draw(VN_K, sub, vn_full() ? 0u : 2u);
#endif
    vn_msg();
}
static void vn_sel(uint32_t n)                     /* to sound n, as KNOB 1 turned there (heard as it is picked) */
{
    if (n < LNP_SNDS && n != lnp_snd_sel)
        lnp_knob_snd(0, (int32_t)n - (int32_t)lnp_snd_sel), ui.force = 1;
}
static void vn_key(int i)                          /* (the control flow) */
{
    uint32_t a = VN_K[i % 6].act;
    if (a == VA_HOMEK) {
        vq_put(VQ_TAP, B_HOME, 80, 0);
    } else if (a == VA_PUTON) {                    /* TO, as SAVE on KNOB 4's TO: PUT ON */
        lnp_act_run = 1;
        lnp_knob_snd(1, 1);
        lnp_act_run = 0;
        ui.force = 1;
    } else if (a == VA_GLO || a == VA_SAVE) {
        vs_act(a);
    }
}
static void vn_touch(int x, int y)                 /* a DOWN on SOUNDS */
{
#if LNP_V21
    if (y >= 40 && y < 68) {                       /* (2.1) PLACES among the bank's pages: the tab touched */
        vl_tab_touch(x);
        return;
    }
#endif
    if (y >= 40 && y < 68 && x >= 102 && x < 188) {   /* the BROWSE tab: the page after SOUNDS, as SELECT */
        lnp_page_step(1);
        ui.force = 1;
    } else if (y >= 72 && y < 72 + (int)VN_ROWS * 24) {
        vn_sel(vn_first + (uint32_t)(y - 72) / 24u);
    } else if (y >= 282) {
        vn_key(x / 80);
    }
}

/* ---- PUT ON (2.0, coordinator via UX: "put this sound in the song") the song's places 1-16 as a 4x4 grid of touch
 * cells (118 x 54: a finger), the one picked lit, a taken place showing what it holds; OTHER SONG... and USER...
 * (SEND TO) on F3 / F4; the replace question in the white bar (y 263). KNOB A walks the places, SAVE / DATA puts it ---- */
#define VO_GY 40
#define VO_GH 55
#define VO_GW 120
static const vs_key VO_K[6] = {{0, 0, VA_NONE}, {0, 0, VA_NONE}, {VT("SONG...", "BANK..."), "OTHER", VA_NONE},
                               {"USER...", "SEND TO", VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (Back: back; DATA: SAVE) */
static int vo_same(uint32_t r)                     /* place r already holds this very sound */
{
    return r < LNP_PON_NPL && !lnp_pon_taken(r) && lnp_snd_kind(lnp_song(lnp_cur), r) != LNP_SND_EMPTY;
}
static void vo_draw(void)
{
    char nm[16], b[16], hd[32];
    uint32_t r, src = lnp_pon_on();
    const char *ask;
    if (src == LNP_PON_BRW)
        lnp_up_name(nm);
    else
        lnp_snd_label(nm, lnp_cur, src - 1u);
    vs_pick(6, 4, 4, 2);                           /* (QA VB-38) its own header: the pick, the title, the tempo */
    vg_rect(0, 37, 480, 1, VS_SEP);
    str_cpy(hd, "PUT ", sizeof hd);
    str_cpy(hd + 4, nm, 14);
    str_cpy(hd + str_len(hd), VT(" IN SONG", " IN BANK"), sizeof hd - str_len(hd));
    vg_text(hd, 40, 10, VG_BOLD, VS_HI, VG_LEFT);
    fmt_int(b, (int32_t)bpm_div());
    {
        uint32_t w = (uint32_t)vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
        vg_text("BPM", 474 - (int)w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
        if (lnp_dirty() && !lnp_show)
            vg_rect(474 - (int)w - 46, 14, 6, 10, VS_RE);   /* (QA D11) */
    }
    for (r = 0; r < LNP_PON_NPL && r < 16u; r++) {
        int x = (int)(r % 4u) * VO_GW, y = VO_GY + (int)(r / 4u) * VO_GH, on = r == lnp_pon_row;
        int taken = lnp_pon_taken(r), same = !taken && lnp_snd_kind(lnp_song(lnp_cur), r) != LNP_SND_EMPTY;
        uint32_t c = on ? VS_AM : taken ? VS_SEP : VS_MID;   /* (UX: the free ones bright, the taken ones dim) */
        vg_rect(x + 2, y + 2, VO_GW - 4, VO_GH - 4, on ? VS_AM : VS_BG2);
        vg_frame(x + 2, y + 2, VO_GW - 4, VO_GH - 4, 1, c);
        vg_text(lnp_pon_tag(r), x + 8, y + 6, VG_BOLD, on ? 0x000000 : VS_HI, VG_LEFT);
        if (taken || same) {
            char eg[10];
            uint32_t kd;
            lnp_lbl_n = 10;                        /* (the full name, 10 letters, as the core's lists) */
            kd = lnp_place_info(r, b, eg);
            lnp_lbl_n = 8;
            if (!kd)
                lnp_pon_label(b, r);
            while (str_len(b) > 1u && vg_text_width(b, VG_SMALL) > VO_GW - 16)
                b[str_len(b) - 1u] = 0;
            vg_text(b, x + 8, y + 28, VG_SMALL, on ? 0x000000 : same ? VS_GR : VS_DIM, VG_LEFT);
        } else
            vg_text("FREE", x + 8, y + 28, VG_BOLD, on ? 0x000000 : VS_HI, VG_LEFT);
    }
    ask = ui.msg_t && ui.arm && ui.arm_t ? ui.msg : lnp_pon_row >= LNP_PON_NPL ? VT("SAVE: SEND TO", "ENTER: SEND TO")
          : vo_same(lnp_pon_row) ? "ALREADY HERE"
          : lnp_pon_taken(lnp_pon_row) ? VT("SAVE: REPLACE WHAT IT HOLDS", "ENTER: REPLACE WHAT IT HOLDS") : VT("SAVE: PUT IT HERE", "ENTER: PUT IT HERE");
    {                                              /* (QA VB-40: the core's armed question, REPLACE n, in the bar) */
        int q = ui.msg_t && ui.arm && ui.arm_t;
        vg_rect(0, 263, 480, 17, q ? 0xFFFFFF : 0x000000);
        vg_text(ask, 240, 263, VG_BOLD, q ? 0x000000 : VS_AM, VG_CENTER);
    }
    vn_keys_draw(VO_K, (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
}
static void vo_key(int i)                          /* (the control flow) */
{
    uint32_t a = VO_K[i % 6].act;
    if (a == VA_HOMEK)
        vq_put(VQ_TAP, B_HOME, 80, 0);
    else if (a == VA_SAVE)
        vs_act(a);
    else if (i == 2 || i == 3) {                   /* OTHER SONG... / USER...: there, then SAVE (SEND TO) */
        lnp_pon_knob((int32_t)(LNP_PON_NPL + (uint32_t)(i - 2)) - (int32_t)lnp_pon_row);
        vs_act(VA_SAVE);
    }
}
static void vo_touch(int x, int y)                 /* a DOWN on PUT ON: a cell picks it; the cell picked, SAVE */
{
    if (y >= VO_GY && y < VO_GY + 4 * VO_GH) {
        uint32_t r = (uint32_t)((y - VO_GY) / VO_GH) * 4u + (uint32_t)(x / VO_GW);
        if (r >= LNP_PON_NPL)
            return;
        if (r == lnp_pon_row) {
            if (!vo_same(r))                       /* (UX: ALREADY HERE, SAVE does nothing) */
                vs_act(VA_SAVE);
        } else
            lnp_pon_knob((int32_t)r - (int32_t)lnp_pon_row);
    } else if (y >= 282) {
        vo_key(x / 80);
    }
}
