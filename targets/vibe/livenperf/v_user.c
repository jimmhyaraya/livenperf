/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE (Port A): USER's NEW SOUND and SEND TO (from BROWSE / PUT ON), and the sound pages with the DRUM
 * track selected, after UX Expert's seventh round approved by Jim (2026-12-16 15:47 UTC: ux/n-newsound-1x.png,
 * n-sendto-1x.png, n-sendto2-1x.png, n-drumtrk-1x.png). Until now the FM-1's picture (census). Reads the core as
 * lnp_pages.c's lnp_graph_browse / lnp_lib_box do; what a touch does is what the unit's knob or SAVE does: the engine
 * (lnp_new_e, as lnp_new_step), the place (lnp_ldest, as lnp_ldst_knob), SAVE (B_SAVE tapped), a track (track_select),
 * the drums' KIT (EDIT on the drums). Nothing of the core changed. WHERE (KNOB 2 on SEND TO, UX Expert): the songs or
 * USER, as KNOB 1 turned fast crosses them; vu_event takes it (the lead routes VE_2 there). Included after v_show.c
 * (vw_tag), v_page.c (vp_pages, the tabs) and v_sounds.c (vn_knob4, vn_keys_draw), v_stage.c (vs_msg_ok). */

static int vu_base(void)
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu;
}
static int vu_new_on(void)                         /* NEW SOUND: the engine of the new sound in the free USER place */
{
    return vu_base() && lnp_usub_on() == 2u;
}
static int vu_send_on(void)                        /* SEND TO: where the sound goes; lnp_lconf: SAVE again (a taken place) */
{
    return vu_base() && lnp_usub_on() == 1u;
}
static int vu_drum_on(void)                        /* a sound page (SEL ENV LFO ARP FX EDIT) with the DRUM track selected */
{
    const page_t *pg = cur_page();
    return vu_base() && is_drum(TSEL) && (!LNP_PAGE(pg) || pg->graph == GR_LPAT || pg->graph == GR_LPBK) &&
           (pg->fam == FAM_EDIT || pg->fam == FAM_ENV || pg->fam == FAM_LFO || pg->fam == FAM_SCL || pg->fam == FAM_ARP ||
            pg->fam == FAM_FX);
}
static int vu_on(void)
{
    return vu_new_on() || vu_send_on() || vu_drum_on();
}

static const vs_key VU_K[6] = {{"GLO", 0, VA_GLO}, {0, 0, VA_NONE}, {0, 0, VA_NONE},
                               {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (Back: back; DATA: SAVE) */
static const vs_key VU_NEW_K[6] = {{"GLO", 0, VA_GLO}, {"<MORE", 0, VA_NONE}, {"MORE>", 0, VA_NONE},
                                   {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (F2 / F3: vu_key, 12 at a time) */
static const vs_key VU_DRUM_K[6] = {{"GLO", 0, VA_GLO}, {"DRUM", "KIT", VA_NONE}, {0, 0, VA_NONE},
                                    {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (F2: vu_key) */
static const vs_key *vu_keys(void)
{
    return vu_drum_on() ? VU_DRUM_K : vu_new_on() ? VU_NEW_K : VU_K;
}
static void vu_band(const char *t)                 /* the line under the header: what the screen asks */
{
    vg_rect(0, 38, 480, 30, VS_BG2);
    vg_text(t, 240, 46, VG_BOLD, VS_HI, VG_CENTER);
    vg_rect(0, 68, 480, 1, VS_SEP);
}

static void vu_msg(const char *ask)             /* (UX Expert: one place for a message in the whole VIBE, 263 over the
                                                * F row; one at a time, the question of the screen first) */
{
    const char *m = ask && *ask ? ask : ui.msg_t && !vs_vol && vs_msg_ok() ? ui.msg : 0;
    if (!m)
        return;
    vg_rect(0, 263, 480, 17, 0xFFFFFF);
    vg_text(m, 240, 263, VG_BOLD, 0x000000, VG_CENTER);
}

/* ---- NEW SOUND: the engines as cells (the ones shown on the unit), KNOB 1 ENGINE, SAVE NEW ---- */
#define VU_EX 6                                    /* (UX Expert: 4 x 3 cells of 42 px for the finger; the unit offers 22, */
#define VU_EY 74                                   /* a window of 3 rows that follows KNOB 1, F2 / F3 12 at a time) */
#define VU_EW 112
#define VU_EH 38
#define VU_ESX 118
#define VU_ESY 42
#define VU_EROWS 3
static uint8_t vu_eng[NENGINES], vu_etop;
static uint32_t vu_engs(void)                      /* the engines NEW can start (lnp_new_step's walk) */
{
    uint32_t e, n = 0;
    for (e = 0; e < NENGINES; e++)
        if (!ENG_HIDDEN(e))
            vu_eng[n++] = (uint8_t)e;
    return n;
}
static uint32_t vu_eat(uint32_t n)                 /* the place of the engine picked in the list */
{
    uint32_t i, cur = lnp_new_eng();
    for (i = 0; i < n; i++)
        if (vu_eng[i] == cur)
            return i;
    return 0;
}
static void vu_new_draw(void)
{
    char t[8], b[48];
    uint32_t i, n = vu_engs(), cur = lnp_new_eng(), at = vu_eat(n), row = at / 4u;
    if (row < vu_etop)                             /* (the window follows the engine picked, a row at a time) */
        vu_etop = (uint8_t)row;
    else if (row >= vu_etop + VU_EROWS)
        vu_etop = (uint8_t)(row - VU_EROWS + 1u);
    vs_brw_head2(-1);
    up_slot_label(t, ui.uslot);
    str_cpy(b, VT("NEW SOUND IN ", "NEW PRESET IN "), sizeof b);
    str_cpy(b + str_len(b), t, 8);
    str_cpy(b + str_len(b), ": PICK AN ENGINE", sizeof b - str_len(b));
    vu_band(b);
    fmt_int(b, (int32_t)vu_etop * 4 + 1);
    str_cpy(b + str_len(b), "-", 2);
    fmt_int(b + str_len(b), (int32_t)(vu_etop * 4u + 4u * VU_EROWS < n ? vu_etop * 4u + 4u * VU_EROWS : n));
    str_cpy(b + str_len(b), " OF ", 5);
    fmt_int(b + str_len(b), (int32_t)n);
    vg_text(b, 470, 47, VG_SMALL, VS_MID, VG_RIGHT);
    for (i = vu_etop * 4u; i < n && i < (vu_etop + VU_EROWS) * 4u; i++) {
        uint32_t k = i - vu_etop * 4u;
        int x = VU_EX + (int)(k % 4u) * VU_ESX, y = VU_EY + (int)(k / 4u) * VU_ESY, on = vu_eng[i] == cur;
        if (on)
            vg_rect(x, y, VU_EW, VU_EH, VS_AM);
        else
            vg_frame(x, y, VU_EW, VU_EH, 1, VS_MID);
        vg_text(ENGINES[vu_eng[i]]->name, x + VU_EW / 2, y + 11, VG_BOLD, on ? 0x000000 : VS_HI, VG_CENTER);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    vn_knob4(VS_CX[0], "ENGINE", ENGINES[cur]->name, VS_TCOL[0], 1, 0);
    vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[0] + 4, 266, n ? (int)((at + 1u) * 100u / n) : 0, 3, VS_TCOL[0]);
    vn_knob4(VS_CX[1], "", "", VS_TCOL[1], 0, 0);
    vn_knob4(VS_CX[2], "", "", VS_TCOL[2], 0, 0);
    vn_knob4(VS_CX[3], "SAVE", "NEW", VS_TCOL[3], 1, 1);
    vn_keys_draw(VU_NEW_K, (const char *const[6]){0, 0, 0, 0, 0, 0},
                 (vu_etop ? 0u : 2u) | ((vu_etop + VU_EROWS) * 4u >= n ? 4u : 0u));
    vu_msg(0);
}
static void vu_new_more(int d)                     /* <MORE / MORE>: the dozen before / after, on its first engine */
{
    uint32_t n = vu_engs(), at = vu_eat(n);
    int32_t to = d > 0 ? (int32_t)((vu_etop + VU_EROWS) * 4u) : (int32_t)vu_etop * 4 - 4 * VU_EROWS;
    (void)at;
    if (to < 0)
        to = 0;
    if ((uint32_t)to >= n || (d < 0 && !vu_etop))
        return;
    vu_etop = (uint8_t)((uint32_t)to / 4u);
    lnp_new_e = vu_eng[to], ui.force = 1;
}
static void vu_new_touch(int x, int y)             /* an engine: picked (only: SAVE creates it, UX Expert) */
{
    int c = (x - VU_EX) / VU_ESX, r = (y - VU_EY) / VU_ESY;
    uint32_t i, n = vu_engs();
    if (x < VU_EX || y < VU_EY || c > 3 || r >= VU_EROWS || (x - VU_EX) % VU_ESX >= VU_EW || (y - VU_EY) % VU_ESY >= VU_EH)
        return;
    i = vu_etop * 4u + (uint32_t)(r * 4 + c);
    if (i < n)
        lnp_new_e = vu_eng[i], ui.force = 1;
}

/* ---- SEND TO: the places (the songs' sounds, then U01..), what is there, KNOB 1 TO, KNOB 2 WHERE, SAVE ---- */
#define VU_RY 72
#define VU_RH 24
#define VU_ROWS 5
static int32_t vu_step(int32_t n, int32_t d)       /* the place before / after n, as lnp_ldst_knob walks (-1: none) */
{
    int32_t m = n + d;
    while (m >= 0 && m < (int32_t)LNP_LDST_USER && !lnp_used((uint32_t)m / LNP_SNDS))
        m = d > 0 ? (m / (int32_t)LNP_SNDS + 1) * (int32_t)LNP_SNDS : m / (int32_t)LNP_SNDS * (int32_t)LNP_SNDS - 1;
    return m < 0 || m >= (int32_t)LNP_LDST_END ? -1 : m;
}
static int vu_place(uint32_t n, char *where, char *what)   /* place n's name and what it holds ("FREE"); 1: taken */
{
    if (n >= LNP_LDST_USER) {
        up_slot_label(where, n - LNP_LDST_USER);
        if (!up_used(n - LNP_LDST_USER))
            return str_cpy(what, "FREE", 16), 0;
        up_name(n - LNP_LDST_USER, what);
        return 1;
    }
    {
        uint32_t l, k = n % LNP_SNDS + 1u;
        lnp_name(n / LNP_SNDS, where);
        l = str_len(where);
        where[l] = ' ', where[l + 1u] = (char)('0' + k / 10u), where[l + 2u] = (char)('0' + k % 10u), where[l + 3u] = 0;
    }
    if (lnp_snd_kind(lnp_song(n / LNP_SNDS), n % LNP_SNDS) == LNP_SND_EMPTY)
        return str_cpy(what, "FREE", 16), 0;
    lnp_lbl_n = 12;                                /* (2.1, census: the names whole, 12 letters, not 8) */
    lnp_snd_label(what, n / LNP_SNDS, n % LNP_SNDS);
    lnp_lbl_n = 8;
    return 1;
}
static int32_t vu_rows[VU_ROWS], vu_top = -1;
static void vu_send_draw(void)
{
    char nm[16], b[48], wh[24], wt[16], v[8];
    int32_t cur = (int32_t)lnp_ldst(), f = cur, i, row;
    int taken = 0;
    vs_brw_head2(-1);
    lnp_up_name(nm);
    str_cpy(b, "SEND ", sizeof b);
    str_cpy(b + 5, nm, 16);
    str_cpy(b + str_len(b), " TO", sizeof b - str_len(b));
    vu_band(b);
    for (i = 0, f = vu_top; f >= 0 && i < VU_ROWS && f != cur; i++)   /* (the rows stay while the place picked is on them: */
        f = vu_step(f, 1);                         /* a touch, then SAVE by touching it again) */
    if (vu_top < 0 || f != cur) {
        for (f = cur, i = 0; i < 2; i++) {         /* (else the place picked third of five, where there is room) */
            int32_t p = vu_step(f, -1);
            if (p < 0)
                break;
            f = p;
        }
        vu_top = f;
    }
    f = vu_top;
    for (row = 0; row < VU_ROWS; row++) {
        int y = VU_RY + row * VU_RH, on = f == cur, tk;
        vu_rows[row] = f;
        if (f < 0)
            continue;
        tk = vu_place((uint32_t)f, wh, wt);
        if (on)
            vg_rect(0, y, 480, VU_RH - 1, VS_AM), taken = tk;
        vg_text(wh, 12, y + 4, VG_MED, on ? 0x000000 : VS_HI, VG_LEFT);
        vg_text(wt, 200, y + 4, VG_MED, on ? 0x000000 : tk ? VS_AM : VS_DIM, VG_LEFT);
        if (on && tk)
            vg_text("REPLACE", 468, y + 4, VG_BOLD, 0x000000, VG_RIGHT);
        f = vu_step(f, 1);
    }
    b[0] = 0;
    if (lnp_lconf) {                               /* (the second SAVE: the bar says what it does) */
        vu_place((uint32_t)cur, wh, wt);
        str_cpy(b, VT("SAVE AGAIN: REPLACE ", "ENTER AGAIN: REPLACE "), sizeof b);
        str_cpy(b + str_len(b), wt, 16);
        str_cpy(b + str_len(b), " IN ", 5);
        str_cpy(b + str_len(b), wh, sizeof b - str_len(b));
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    lnp_ldst_txt(v);
    vn_knob4(VS_CX[0], "TO", v, VS_TCOL[0], 1, 0);
    vn_knob4(VS_CX[1], "WHERE", cur >= (int32_t)LNP_LDST_USER ? "USER" : VT("SONGS", "BANKS"), VS_TCOL[1], 1, 0);
    vn_knob4(VS_CX[2], "", "", VS_TCOL[2], 0, 0);
    vn_knob4(VS_CX[3], "SAVE", taken ? "REPLACE" : "SEND", VS_TCOL[3], 1, 1);
    vn_keys_draw(VU_K, (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
    vu_msg(b);
}
static void vu_send_to(int32_t n)                  /* the place: n (as KNOB 1 landed there), the question dropped */
{
    if (n < 0 || n >= (int32_t)LNP_LDST_END)
        return;
    lnp_ldest = (uint16_t)n;
    lnp_lconf = 0;
    ui.force = 1;
}
static void vu_where(int d)                        /* WHERE: the songs (the first one's sound 1) or USER (the first free) */
{
    int32_t cur = (int32_t)lnp_ldst(), g;
    if (d > 0 && cur < (int32_t)LNP_LDST_USER) {
        vu_send_to((int32_t)(LNP_LDST_USER + lnp_ufree() % UP_SLOTS));
    } else if (d < 0 && cur >= (int32_t)LNP_LDST_USER) {
        for (g = 0; g < (int32_t)LNP_SONGS && !lnp_used((uint32_t)g); g++)
            ;
        if (g < (int32_t)LNP_SONGS)
            vu_send_to(g * (int32_t)LNP_SNDS);
        else
            ui_message(VT("NO SONGS", "NO BANKS"));
    }
}
static void vu_send_touch(int x, int y)            /* a place: picked; the one picked: SAVE */
{
    int row = (y - VU_RY) / VU_RH;
    (void)x;
    if (y < VU_RY || row >= VU_ROWS || vu_rows[row] < 0)
        return;
    if (vu_rows[row] == (int32_t)lnp_ldst())
        vs_act(VA_SAVE);
    else
        vu_send_to(vu_rows[row]);
}

/* ---- the DRUM track on a sound page: its family's tabs, the four tracks to pick, F2 the drums' KIT ---- */
#define VU_CY 128
#define VU_CH 86
static void vu_drum_draw(void)
{
    char b[48], nm[14];
    uint32_t i, k, x;
    vs_brw_head2(-1);
    vp_pages();
    for (k = vp_tab0(), x = 10; k < vp_n; k++) {   /* (the family's tabs, as on its native page) */
        const char *t = vp_title(&PAGES[vp_idx[k]]);
        uint32_t tw = (uint32_t)vg_text_width(t, VG_BOLD) + 20u;
        if (!vp_tab(k))
            continue;
        if (x + tw > 470u)
            break;
        if (k == vp_tcur())
            vg_rect((int)x, 42, (int)tw, 25, VS_AM), vg_text(t, (int)(x + tw / 2u), 46, VG_BOLD, 0x000000, VG_CENTER);
        else
            vg_frame((int)x, 42, (int)tw, 25, 1, VS_SEP), vg_text(t, (int)(x + tw / 2u), 46, VG_BOLD, VS_MID, VG_CENTER);
        x += tw + 6u;
    }
    if (k < vp_n && x <= 466u)
        vg_text(">", (int)x + 2, 46, VG_BOLD, VS_MID, VG_LEFT);
    vg_rect(0, 68, 480, 1, VS_SEP);
    str_cpy(b, vp_n ? vp_title(&PAGES[vp_idx[0]]) : cur_page()->title, sizeof b);
    str_cpy(b + str_len(b), " IS FOR T1, T2 AND T3", sizeof b - str_len(b));
    vg_text(b, 240, 80, VG_BOLD, VS_HI, VG_CENTER);
    vg_text("THE DRUMS HAVE THEIR KIT. PICK A TRACK:", 240, 98, VG_BOLD, VS_AM, VG_CENTER);
    for (i = 0; i < NTRK && i < 4u; i++) {
        int cx = VS_CX[i], dr = i == TRK_DRUM;
        uint32_t c = VS_TCOL[i];
        if (dr)
            vg_rect(cx, VU_CY, 111, VU_CH, vg_mix(0x000000, c, 0.16f));
        vg_frame(cx, VU_CY, 111, VU_CH, 1, dr ? c : VS_MID);
        vw_tag(cx + 6, VU_CY + 6, i, 0);
        if (dr)
            str_cpy(nm, lnp_kit_nm((uint32_t)clamp(trk[i].p[P_E0], 0, DRUM_KITS - 1)), sizeof nm);
        else
            trk_short_name(i, nm);
        while (str_len(nm) > 1u && vg_text_width(nm, VG_MED) > 100)
            nm[str_len(nm) - 1u] = 0;
        vg_text(nm, cx + 6, VU_CY + 32, VG_MED, dr ? VS_HI : c, VG_LEFT);
        vg_text(dr ? "DRUM KIT" : ENGINES[trk[i].eng_req % NENGINES]->name, cx + 6, VU_CY + 56, VG_SMALL, VS_DIM, VG_LEFT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    for (i = 1; i < 4u; i++)
        vg_rect(VS_CX[i] - 4, 224, 1, 52, VS_SEP);
    vn_keys_draw(VU_DRUM_K, (const char *const[6]){0, 0, 0, 0, 0, 0}, 0u);
    vu_msg(0);
}
static void vu_drum_touch(int x, int y)
{
    uint32_t i;
    if (y >= 40 && y < 68) {
        vp_touch(x, y);                            /* (a tab: the family's page, as on the native page) */
        return;
    }
    if (y < VU_CY || y >= VU_CY + VU_CH)
        return;
    for (i = 0; i < NTRK && i < 4u; i++)
        if (x >= VS_CX[i] && x < VS_CX[i] + 111) {
            if (i == TRK_DRUM)
                vq_put(VQ_TAP, B_EDIT, 80, 0);     /* (the drums' card: their KIT, as F2) */
            else
                track_select(i), ui.force = 1;     /* (a track: this page, now native for it) */
        }
}

/* ---- the hooks (livenperf.c / v_stage.c, the lead's) ---- */
static void vu_draw(void)
{
    if (vu_new_on())
        vu_new_draw();
    else if (vu_send_on())
        vu_send_draw();
    else
        vu_drum_draw();
}
static void vu_key(int i)                          /* F1-F6 */
{
    if (i == 0)
        vs_act(VA_GLO);
    else if (i == 1 && vu_drum_on())
        vq_put(VQ_TAP, B_EDIT, 80, 0);             /* DRUM KIT: EDIT on the drums opens their KIT */
    else if ((i == 1 || i == 2) && vu_new_on())
        vu_new_more(i == 2 ? 1 : -1);
}
static void vu_touch(int x, int y)                 /* a DOWN */
{
    if (y >= 282) {
        vu_key(x / 80);
        return;
    }
    if (vu_send_on() || vu_new_on()) {
        if (x >= VS_CX[3] && y >= 220 && y < 280) {   /* (the value that says what SAVE does: SAVE) */
            vs_act(VA_SAVE);
            return;
        }
    }
    if (vu_new_on())
        vu_new_touch(x, y);
    else if (vu_send_on())
        vu_send_touch(x, y);
    else if (vu_drum_on())
        vu_drum_touch(x, y);
}
static int vu_event(const vibe_event *e)           /* SEND TO's KNOB 2 (WHERE), which the core leaves unused (1: taken) */
{
    if (e->type == VIBE_EV_BUTTON && e->id == VB_RETURN) {
        if (e->down && vw_pick_on()) {             /* (QA VB-20) RETURN closes PICK (the core would open the SETLIST under
                                                    * it); (QA VB-35) held 3 s: back to REH (v_prt, v_held_rel) */
#ifndef lnp_pick
            lnp_pick = 0;
#endif
            ui.force = 1, v_prt = 1, v_prt_t = fm1_ms;
            return 1;
        }
        if (!e->down && v_prt)
            return v_prt = 0, 1;
    }
    if (e->type == VIBE_EV_ENCODER && e->id >= VE_1 && e->id <= VE_4 && vu_drum_on())
        return 1;                                  /* (QA VB-04) the DRUM track's notice: its knobs edit nothing unseen */
    if (vk_user() && vk_on() &&
        ((e->type == VIBE_EV_BUTTON && ((e->id >= VB_K1 && e->id <= VB_K6) || e->id == VB_MENU || e->id == VB_LEFT ||
                                        e->id == VB_RIGHT)) ||
         (e->type == VIBE_EV_ENCODER && (e->id == VE_A || e->id == VE_B)))) {
        if (e->type == VIBE_EV_BUTTON && e->down)  /* (QA VB-17) a USER name open: nothing else closes it unsaid */
            ui_message(v_left_on() ? "HOME: OUT  SAVE: STORE" : "RETURN: OUT  DATA: SAVE");
        return 1;
    }
    /* (QA VB-15 was here: DATA, the track, blocked in PUT ON / SEND TO. Core 2.0.1 2d51d0f: DATA off STAGE is KNOB 1,
     * which both pages take as their own: no block) */
    if (e->type == VIBE_EV_ENCODER && e->id == VE_2 && vu_send_on() && e->value != 0.0f) {
        vu_where(e->value > 0.0f ? 1 : -1);
        return 1;
    }
    return 0;
}
