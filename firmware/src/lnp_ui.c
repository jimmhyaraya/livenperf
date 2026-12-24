/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF in the interface: the hooks ui.c, ui_draw.c, ui_menu.c, ui_studio.c, ui_layers.c and ui_input.c call (one
 * line each there), with what only they use; its state and names in lnp_ui.h. Included at the end of ui_input.c, the
 * last of the interface's files, so it sees all of them. Moved here 2026-12-05, no change (UPSTREAM.txt). */

/* (0.9, Jim: no text cut) a name in n letters: its spaces dropped first ("SUB BASS" -> "SUBBASS"), then cut */
UI_SMALL static void lnp_fitn(char *b, uint32_t n)
{
    uint32_t i, j;
    if (str_len(b) <= n)
        return;
    for (i = 0, j = 0; b[i]; i++)
        if (b[i] != ' ' || (j && str_len(b) - (i - j) <= n))   /* (only as many as it takes) */
            b[j++] = b[i];
    b[j] = 0;
    LNP_CUTN(b, n);
}

/* ------------------------------------------------------------------ ui.c --- */
/* LIVEnPERF: the level of a SAVE page (0: not one): 1 the lists, PRESETS BANKS BANK LIST (and SLOOP's TOOLS), 2 the
 * bank's pages (PLACES, BANK, NAME, DRUMS, LAYER; MIX), 3 a part's (the parts shown), 4 SOUNDS (the parts shown;
 * SLOOP's PRESETS, USER), 5 the grooves (SEQ). The PRESETS knob and the page counter keep to one level. (2.1, Jim 2026-12-18: the presets
 * first; PLACES, SOUNDS before, on the bank's level, BROWSE, PRESETS now, on the lists') */
/* (2.2, Jim: 1 the lists BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER; 2 the bank's BANK, NAME, DRUMS, LAYER, MIX) */
#define LNP_LV_OFF 6u                                    /* a SAVE page hidden (the parts hidden: PART FILL, ARP, NAME) */
static uint32_t lnp_level(const page_t *p)
{
    if (LNP_SEQ_UI || p->fam != FAM_SAVE)
        return 0;
    switch (p->graph) {
    case GR_LSONG:
    case GR_LNAME:
        return 2;
    case GR_LSND:                                        /* (2.1: PLACES, the bank's first page; the parts shown, a */
        return LNP_SEQ_UI || lnp_parts_on ? 4u : 1u;     /* test's only since 1.1: below PARTS, as before; 2.2, Jim:
                                                          * BANK PRESETS, the lists' first) */
    case GR_LSCN2:                                       /* (0.7: the parts hidden, PART 1's drums and links are the */
    case GR_LSCNL:                                       /* song's, on its level; its tracks' sounds what they play when */
        return lnp_parts_on ? 3u : 2u;                   /* it is saved (lnp_put); FILL, ARP, NAME: LNP_LV_OFF) */
    case GR_LSCN:
    case GR_LSCNF:
    case GR_LSCN3:
    case GR_LSCNN:
        return lnp_parts_on ? 3u : LNP_LV_OFF;
    case GR_BROWSE:
        return LNP_SEQ_UI ? 4u : 1u;
    case GR_LGRV:
        return 5;
    default:
        return 1;
    }
}
/* LIVEnPERF: TRACKS is MIX, the song's level's last page (after SONG, NAME): its place, the level's count in *n */
UI_SMALL static uint32_t lnp_mix_pos(uint32_t *n)
{
    uint32_t i, c = 1;
    for (i = 0; i < NPAGES; i++)
        c += lnp_level(&PAGES[i]) == 2u;
    *n = c;
    return c;
}

/* (2.1, Jim 2026-12-18) a preset's pages (EDIT ENV LFO FX SEL ARP) and the drums' (SEQ: GROOVE GRID KIT DRUM) open by
 * their button from anywhere, HOME goes back where it was: a page of the tree (a list, a bank's page, MIX, GLO) is where
 * they were opened from (lnp_ret); from one of them to another, the first one's kept. STAGE: lnp_from_stg */
static uint32_t lnp_drum_sib_at(void);
UI_SMALL static int lnp_ret_sub(void)                    /* the page shown is a preset's or the drums' */
{
    const page_t *pg = cur_page();
    return !ui.home && (on_drum_page() || pg->graph == GR_LGRV ||
                        (pg->fam != FAM_SAVE && pg->fam != FAM_GLO && pg->scope != SC_TRK));   /* (MIX: TRACKS, a tree's) */
}
UI_SMALL static uint32_t lnp_ret_here(void)              /* lnp_ret for one of them opened from here */
{
    return LNP_SEQ_UI || lnp_stage || ui.menu ? 0u : ui.home || cur_page()->scope == SC_TRK ? LNP_RET_MIX
         : lnp_ret_sub() ? lnp_ret : ui.page + 1u;
}
/* open_family, first: a page over the stage screen (HOME goes back there, Jim O4); Jim N6: a button opens its family's
 * first page (FX as EDIT, ENV, LFO), SAVE where it was left */
UI_SMALL static int lnp_on_open_family(uint32_t fam)   /* 1: opened from the stage screen (review C4-1: GLO from
                                                         * STAGE opens on GLO 1, not on the page after the one left) */
{
    int st = lnp_stage;
    uint32_t f = cur_page()->fam;
    if (fam == FAM_SAVE || fam == FAM_GLO || st || ui.home || ui.menu || LNP_SEQ_UI)
        lnp_pdr = 0;                                     /* (2.3, V23-04: from the drums' pages, below; from a preset's */
    else if (on_drum_page() || cur_page()->graph == GR_LGRV)   /* page to another the drums' kept) */
        lnp_pdr = (uint8_t)(lnp_drum_sib_at() + 1u), lnp_pdr_r[0] = lnp_ret, lnp_pdr_r[1] = lnp_from_stg;
    else if (!lnp_ret_sub())
        lnp_pdr = 0;
    if (st)
        lnp_from_stg = 1;
    lnp_ret = (uint8_t)(fam == FAM_SAVE || fam == FAM_GLO ? 0u : lnp_ret_here());   /* (2.1) */
    if (!st && lnp_ret)
        lnp_from_stg = 0;                                /* (2.1, QA S21-05: from a page of the tree, GLO opened from
                                                         * STAGE too: HOME back to that page, not STAGE) */
    if (!(fam == FAM_FX && f == FAM_FX && !ui.home))     /* (1.2.2, Jim 2026-12-12: EDIT > FX, then HOME: back on EDIT; FX
                                                         * again, the next FX page, keeps it) */
        lnp_fx_back = (uint8_t)(!LNP_SEQ_UI && !st && !ui.home && !ui.menu && fam == FAM_FX &&
                                (f == FAM_EDIT || f == FAM_ENV || f == FAM_LFO || f == FAM_ARP || f == FAM_SCL) ? ui.page + 1u : 0u);
    lnp_stage = 0;
    if (!LNP_SEQ_UI && fam != FAM_SAVE)
        ui.fam_last[fam] = 0;
    return st;
}
/* (2.8, UX 24-Dec) LFO on a synth whose panel has the LFO's RATE: the button opens EDIT's row with RATE (the panel's
 * place of P_LRATE, a row every four), RATE shown large; again on that row, however reached, the LFO's first page; on
 * through its pages, and after the last back to the row. A synth without RATE on a panel and the drums: as before.
 * was: the page shown before the button (0xFF: none, HOME or STAGE). Returns RATE's column to light, 4: none */
UI_SMALL static uint32_t lnp_lfo_open(uint32_t fam, uint32_t was)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t i, pos, rp = NPAGES;
    if (fam != FAM_LFO || LNP_SEQ_UI || is_drum(TSEL) || !e->panel)
        return 4u;
    for (pos = 0; pos < e->panel->n && e->panel->k[pos].id != P_LRATE; pos++)
        ;
    for (i = 0; i < NPAGES && pos < e->panel->n; i++)
        if (PAGES[i].scope == SC_TRACK && PAGES[i].id[0] == P_PK0 + (pos & ~3u))
            rp = i;
    if (rp >= NPAGES || !page_shown(&PAGES[rp]))
        return 4u;
    if (was == rp) {                                     /* on the row: the LFO's pages */
        ui.page = (uint8_t)page_first(FAM_LFO);
        return 4u;
    }
    if (was < NPAGES && PAGES[was].fam == FAM_LFO && ui.page > was)
        return 4u;                                       /* its next page (open_family) */
    ui.page = (uint8_t)rp;                               /* from elsewhere, or past its last page */
    return pos & 3u;
}
/* open_family, last (review C1-5): the drums open a family on its first page they use (FX: FILTER), not on a
 * "DRUM TRACK" one */
UI_SMALL static void lnp_on_family_opened(uint32_t fam)
{
    uint32_t i;
    if (LNP_SEQ_UI || !is_drum(TSEL) || page_for_drum(&PAGES[ui.page]))
        return;
    for (i = page_first(fam); i < NPAGES && PAGES[i].fam == fam && !page_for_drum(&PAGES[i]); i++)
        ;
    if (i < NPAGES && PAGES[i].fam == fam)
        ui.page = (uint8_t)i;
}
/* (2.0, UX Expert) the drums' four pages, siblings: GROOVE (the song's groove, GROOVES), GRID, KIT, DRUM (its sounds'
 * TUNE, DECAY); SELECT walks them, HOME goes a level up from any. Where: 0..3 */
static const char *const LNP_DRUM_SIB[4] = {"GROOVE", "GRID", "KIT", "DRUM"};
UI_SMALL static uint32_t lnp_drum_sib_at(void)
{
    return on_drum_page() ? (uint32_t)drum_page % 3u + 1u : 0u;
}
UI_SMALL static void lnp_drum_go(uint32_t i, uint32_t j)   /* from the drums' page i to j (0..3); where HOME goes kept */
{
    uint8_t r = lnp_ret, fs = lnp_from_stg;              /* (2.1; 2.3, UX D6: whichever way, the SEQ inside too) */
    if (j == i)
        return;
    lnp_drst = 0;
    if (!i || !j)
        lnp_drums_open(j);                               /* (GROOVE: the keys back on the sound: lnp_grid_sel, lnp_midi.c) */
    else
        drum_page = (uint8_t)(j - 1u);
    lnp_ret = r, lnp_from_stg = fs;
    ui.msg_t = 0;
    ui.force = 1;
}
UI_SMALL static int lnp_drum_sib(int32_t s)      /* SELECT on GROOVES or a drums' page: 1, done here */
{
    uint32_t i = lnp_drum_sib_at();
    int32_t j = clamp((int32_t)i + s, 0, 3);             /* (QA VIBE D3: a turn's detents all counted) */
    if (LNP_SEQ_UI || !s || (!on_drum_page() && (ui.home || ui.menu || lnp_stage || cur_page()->graph != GR_LGRV)))
        return 0;
    if (lnp_kit_page(s))                                 /* (2.5: in a user's kit, its own pages) */
        return 1;
    if (!LNP_DGRID && j == 1)                            /* (no GRID: GROOVE <-> KIT) */
        j += s > 0 ? 1 : -1;
    lnp_drum_go(i, (uint32_t)j);
    return 1;
}
/* page_walk (LIVEnPERF; on STAGE too): the pages' wheel (role EN_SELECT). On the three lists the wheels are swapped
 * (2.1, lnp_stage.c lnp_lists_wheel): there it walks the rows; elsewhere the pages, lnp_page_step */
UI_SMALL static int lnp_page_walk(int32_t s)
{
    return lnp_lists_wheel(EN_SELECT, s) || lnp_page_step(s);
}
/* page_step: a step within a level of the SAVE pages; TRACKS is MIX, the song's level's last page, after NAME */
UI_SMALL static int lnp_page_step(int32_t s)
{
    const page_t *pg = cur_page();
    uint32_t i, fam = pg->fam, n = 0, lv, trk = !LNP_SEQ_UI && (ui.home || pg->scope == SC_TRK), all;
    int32_t cur = -1, to;
    uint8_t idx[16];                               /* (2.7: GLO has 9 pages with MIDI 3) */
    if (lnp_stage || (!trk && (ui.home || pg->scope == SC_SONG || pg->scope == SC_DRUM)))
        return 0;                                  /* (LIVEnPERF: on STAGE, SELECT is the tempo) */
    if (!trk && pg->graph == GR_LGRV)
        return lnp_drum_sib(s);                    /* (2.0: GROOVE, GRID, KIT, DRUM siblings) */
    if (trk)                                       /* LIVEnPERF: TRACKS is MIX, a page of the song's level, after NAME */
        fam = FAM_SAVE;
    lv = trk ? 2u : lnp_level(pg);
    for (i = 0; i < NPAGES && n < 16u; i++) {          /* (2.1: the table's order, PRESETS BANKS BANK LIST; 1.2.1's */
        if (PAGES[i].fam != fam || PAGES[i].scope == SC_SONG || PAGES[i].scope == SC_DRUM || !page_shown(&PAGES[i]) ||
            lnp_level(&PAGES[i]) != lv)                /* swap of SONGS and SETLIST gone) */
            continue;
        if (!trk && i == ui.page)
            cur = (int32_t)n;
        idx[n++] = (uint8_t)i;
    }
    all = n + (trk || (fam == FAM_SAVE && lv == 2u) ? 1u : 0u);   /* (2.0, UX and the coordinator: MIX, a row per sound,
                                                 * is the song's level's last page again; QA QF-51. 1.x: gone, Jim 12-04) */
    if (trk)
        cur = (int32_t)n;
    if (all < 2u || cur < 0)
        return 0;
    to = clamp(cur + s, 0, (int32_t)all - 1);
    if (to == cur)
        return 1;
    if ((uint32_t)to == n) {
        go_home();
        return 1;
    }
    if (!trk && pg->graph == GR_BROWSE)
        lnp_bun_back();                                 /* (2.1: out of PRESETS to its siblings, as HOME: the preset tried
                                                         * given back; PUT IN BANK keeps one) */
    ui.home = 0;
    lnp_spk = 0;                                        /* (1.2.1: SELECT out of SETLIST's picker) */
    ui.page = idx[to];
    ui.fam_last[fam] = ui.page;
    page_entered();
    return 1;
}


/* --------------------------------------------------------------- ui_draw.c --- */
/* draw_graph / draw_columns, first: the drums' pages (GRID, KIT, SOUND) in the pages' own frame */
/* (0.9, Jim 2026-12-08) on the SMK-37 a message or a hint names its printed buttons (lnp_pages.c lnp_smk_words) */
UI_SMALL static void lnp_on_say(char *m)
{
    lnp_say_n++;                                         /* (2.1: a notice said now, lnp_msg_poll) */
#if BOARD_SMK37
    if (!lng_has(m))                                     /* (2.5: a translation names the buttons as it is drawn) */
        lnp_smk_words(m, sizeof ui.msg);
#else
    (void)m;
#endif
}
UI_SMALL static const char *lnp_bname(uint32_t b)      /* button b's name: the FM-1's, the SMK-37's printed one */
{
#if BOARD_SMK37
    return LNP_PR[panel.btn[b] % FM1_NBTN];
#else
    return B_NAME[b];
#endif
}
static const char *lng_bname(uint32_t b) { return b < NB ? lnp_bname(b) : ""; }   /* (2.5, lnp_lang.h) */
static const char *lng_kname(uint32_t k)
{
    static const char K[4][7] = {"KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4"}, S[4][3] = {"K5", "K6", "K7", "K8"};
    return BOARD_SMK37 ? S[k & 3u] : K[k & 3u];
}
UI_SMALL static const char *lnp_bw(const char *s)
{
#if BOARD_SMK37
    static char b[2][48];
    static uint32_t r;
    char *o;
    if (lng_has(s))
        return s;
    o = b[r++ & 1u];
    str_cpy(o, s, sizeof b[0]);
    lnp_smk_words(o, sizeof b[0]);
    return o;
#else
    return s;
#endif
}
static int lnp_vp_row(const page_t *pg);
static const char *lnp_fx_whose(void);                   /* (lnp_pages.c) */
static const char *lnp_fx_whose_pg(const page_t *pg);
UI_SMALL static int lnp_on_draw_graph(void)
{
    if (lnp_vp_row(cur_page()) >= 0)
        return 1;
    if (lnp_panel_row(cur_page()) >= 0 && !lnp_panel_pic())   /* (2.7) the panel's rows are drawn by the columns' hook */
        return 1;
    if (!LNP_SEQ_UI && lnp_pon_on())                     /* (1.4.1) PUT ON: the tracks */
        return lnp_pon_box();
    if (!LNP_SEQ_UI && !ui.home && lnp_usub_on() == 1u)   /* (1.4) SEND TO: what goes where, always */
        return lnp_lib_box();
    if (!LNP_SEQ_UI && lnp_lconf) {                      /* LIBRARY's question (0.7); another page: forgotten */
        if (!ui.home && cur_page()->graph == GR_BROWSE && !lnp_urn_on())
            return lnp_lib_box();
        lnp_lconf = 0;
        ui.force = 1;
    }
    if (LNP_SEQ_UI || !on_drum_page())
        return 0;
    if (lnp_kin())
        lnp_kit_graph();
    else
        drum_std_pads();
    return 1;
}
/* (2.7) A SYNTH'S PANEL. A page is two rows of four round knobs and each row is a page of PAGES (params.c PK_ROW): KNOB
 * 1-4 turn the lit row, SELECT and EDIT go to the next. Both rows are drawn, the other one dim; over them, large, the
 * knob last turned. The knobs: the engine's list (core.h synpanel_t, from shared/engines/je_<engine>_panel.h), or with
 * none its EDIT 1 and EDIT 2 as they are (their titles the sections, their labels the names). UX's drawing and rules
 * (ux/edicion-de-motores-comun). */
static int lnp_panel_row(const page_t *pg)               /* the row of the panel pg is, or -1 */
{
    return !LNP_SEQ_UI && !ui.home && pg->scope == SC_TRACK && pg->id[0] >= P_PK0 && pg->id[0] < P_PK0 + P_PKN &&
           !is_drum(TSEL) ? (int)((pg->id[0] - P_PK0) / 4u) : -1;
}
/* (UX 24-Dec) a page drawn as the panel's rows: its row (an even one and the next: two rows of one page), or -1 */
static int lnp_vp_row(const page_t *pg)
{
    static const uint8_t R[][3] = {{FAM_EDIT, P_VOICE, 0}, {FAM_EDIT, P_ALLOC, 1}, {FAM_EDIT, P_FTYPE, 2},
        {FAM_ENV, P_X8, 6}, {FAM_ENV, P_ATK, 8}, {FAM_ENV, P_ED_FLT, 10}, {FAM_LFO, P_LRATE, 12},
        {FAM_LFO, P_LSYNC, 14}, {FAM_LFO, P_LD_PIT, 15}, {FAM_FX, P_DIST, 16}, {FAM_FX, P_TFLT, 17},
        {FAM_FX, P_SLCR, 20}, {FAM_FX, P_ITYPE, 22}, {FAM_FX, P_IMIX, 23}, {FAM_SCL, P_ROOT, 26},
        {FAM_SCL, P_TRANS, 28}, {FAM_ARP, P_AMODE, 30}, {FAM_ARP, P_ASWING, 31}};
    uint32_t i;
    if (LNP_SEQ_UI || ui.home || (is_drum(TSEL) && !page_for_drum(pg)))
        return -1;
    if (pg->graph == GR_LAT)
        return is_drum(TSEL) ? -1 : 4;
    if (pg->scope == SC_GLOBAL)
        return pg->fam != FAM_FX ? -1 : pg->id[0] == G_DTIME ? 24 : 25;
    if (pg->scope != SC_TRACK)
        return -1;
    for (i = 0; i < NELEM(R); i++)
        if (pg->fam == R[i][0] && pg->id[0] == R[i][1])
            return R[i][2] == 8u && page_shown(pg - 1) ? 7 : R[i][2] == 17u && is_drum(TSEL) ? 18 : R[i][2];
    return -1;
}
static uint32_t lnp_panel_pages(const synpanel_t *pn) { return pn ? (pn->n + 7u) / 8u : 1u; }
/* knob i of the engine's panel: its section and the name under it (0: an empty place) */
/* (2.7, UX 24-Dec) a place of the panel that is a group of switches or a dial over several values (core.h synsw_t):
 * its row of the engine's table and its number, 0: a value as any other */
UI_SMALL static const synsw_t *lnp_panel_sw(const page_t *pg, uint32_t slot, uint32_t *g)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    uint32_t id = page_id(pg, slot);
    if (lnp_panel_row(pg) < 0 || id < P_SW0 || id >= P_SW0 + P_SWN || !e->sw)
        return 0;
    *g = id - P_SW0;
    return &e->sw->sw[*g];
}
/* a group: a detent, a step of the walk none, each alone, two, all; the ends hold. m: the lamps lit, bit 0 the first */
static const uint8_t LNP_SW_ORD[8] = {0, 1, 2, 4, 3, 5, 6, 7};   /* (two lamps: 0 1 2 3) */
UI_SMALL static uint32_t lnp_sw_turn(uint32_t m, uint32_t n, int32_t steps)
{
    int32_t i, top = (1 << n) - 1, at = 0;
    for (i = 0; i <= 7; i++)
        if (LNP_SW_ORD[i] == m)
            at = n == 2u && i == 4 ? 3 : i;
    at = clamp(at + steps, 0, top);
    return n == 2u && at == 3 ? 3u : LNP_SW_ORD[at];
}
/* its cell, 60 x 44 over the name: a lamp a switch with its word, full: lit, its frame alone: off; one switch: ON,
 * OFF. on: the row KNOB 1-4 turn, c its colour. old: a sound of before, that word as the one lamp lit */
UI_SMALL static void lnp_sw_cell(const char *const *w, uint32_t n, uint32_t m, int on, uint16_t c, const char *old)
{
    int32_t i, h, y;
    const char *s;
    if (old)
        n = 1, m = 1;
    h = n == 3u ? 13 : n == 2u ? 19 : 24, y = n == 1u ? 10 : 2;
    for (i = 0; i < (int32_t)n; i++, y += h + (n == 3u ? 1 : 3)) {
        int lit = (int)(m >> i & 1u);
        s = old ? old : n == 1u ? lit ? "ON" : "OFF" : w[i];
        if (lit)
            cv_rect(3, y, 54, h, on ? c : C_DIM);
        else {
            cv_rect(3, y, 54, 1, C_LINE), cv_rect(3, y + h - 1, 54, 1, C_LINE);
            cv_rect(3, y, 1, h, C_LINE), cv_rect(56, y, 1, h, C_LINE);
        }
        cv_text(30 - (int32_t)text_w(&FONT_S, s) / 2, y + (h - 16) / 2, &FONT_S, s, lit ? C_BLACK : on ? C_AMB : C_DIM);
    }
}
static const char *lnp_panel_name(uint32_t i, const char **sec)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    if (e->panel) {
        if (i >= e->panel->n || e->panel->k[i].id == 0xFFu)
            return 0;
#if LNP_PANEL_SHORT
        *sec = JE_NAMES[e->panel->k[i].s & 63u];
        if (e->panel->k[i].s >> 6)
            return JE_NAMES[e->panel->k[i].s >> 6 == 1u ? JE_N_ENV : e->panel->k[i].s >> 6 == 2u ? JE_N_LFO : JE_N_DEPTH];
        if (e->panel->k[i].id == P_LD_SHP && TSEL->eng_req % NENGINES != ENGI_JU8 && TSEL->eng_req % NENGINES != ENGI_FM6)
            return "PWLFO";                              /* (J-8's is which VCO, J-DX7's the vibrato: their own labels) */
        if (e->sw && e->panel->k[i].id >= P_SW0 && e->panel->k[i].id < P_SW0 + P_SWN)
            return e->sw->sw[e->panel->k[i].id - P_SW0].lab;
        {                                                /* (the FM-1: the value's own short label, core.h) */
            const param_desc_t *d;
            int16_t *vp;
            uint32_t p;
            for (p = 0; p < NPAGES - 8u && PAGES[p].id[0] != P_PK0; p++)   /* (the rows: eight pages in a line) */
                ;
            d = page_desc(&PAGES[p + i / 4u], i & 3u, &vp);
            return d && d->label ? d->label : "";
        }
#else
        *sec = JE_NAMES[e->panel->k[i].s];
        return JE_NAMES[e->panel->k[i].n];
#endif
    }
    if (i >= 8u || !e->edit[i].label || e->edit[i].label[0] == '-')
        return 0;
    *sec = e->page_title[i / 4u];
    return e->edit[i].label;
}
/* the footer on EDIT: the panel's rows are counted as its pages (two rows, one page: EDIT 1/5), the pages after them
 * (VOICE ...) follow; a row's title is EDIT, its own names are over its knobs */
UI_SMALL static void lnp_panel_count(const page_t *pg, char *ti, uint32_t *k, uint32_t *n)
{
    uint32_t i, rows = 0, pgs = lnp_panel_pages(ENGINES[TSEL->eng_req % NENGINES]->panel);
    if (!LNP_SEQ_UI && !ui.home && (pg->fam == FAM_ENV || pg->fam == FAM_LFO || pg->fam == FAM_FX || pg->fam == FAM_ARP)) {
        static const char *const T[32] = {[6] = "ENV", [14] = "LFO TO", [16] = "FX SENDS", [22] = "FX COLOR",
                                          [24] = "FX DLY/REV", [30] = "ARP"};   /* (two rows: one page) */
        int r = lnp_vp_row(pg);
        if (r >= 0 && T[r & ~1])
            str_cpy(ti, T[r & ~1], 12);
        for (i = 0, *k = *n = 0; i < NPAGES; i++)
            if (PAGES[i].fam == pg->fam && page_shown(&PAGES[i]) && ((r = lnp_vp_row(&PAGES[i])) < 0 || !(r & 1)))
                ++*n, *k += &PAGES[i] <= pg;
        return;
    }
    if (LNP_SEQ_UI || ui.home || pg->fam != FAM_EDIT || is_drum(TSEL))
        return;
    for (i = 0; i < NPAGES; i++)
        rows += lnp_panel_row(&PAGES[i]) >= 0 && page_shown(&PAGES[i]);
    if (rows < pgs || *n < rows)
        return;
    *n -= rows - pgs + 1u;                               /* (VOICE and VOICE 2: one page) */
    if (pg->id[0] == P_ALLOC || pg->graph == GR_LAT)
        --*k;
    if (pg->id[0] == P_ALLOC)
        str_cpy(ti, "VOICE", 10);
    if (lnp_panel_row(pg) >= 0) {
        *k = (uint32_t)lnp_panel_row(pg) / 2u + 1u;
        str_cpy(ti, ENGINES[TSEL->eng_req % NENGINES]->name, 10);
    } else if (*k > rows)
        *k -= rows - pgs;
}
/* the value of a row's knob as the panel shows it: s the short text in the knob (four letters), the arc's part of
 * 1000 returned (-1: none, a switch); full: the whole word (the large line). A synth with a list: 0.0 .. 10, a signed
 * one -10 .. 10 on the same scale; the others 0 .. 100. Words, semitones and short counts as they are; the sound's
 * transpose on a panel is the RANGE: 16', 8', 4' */
UI_SMALL static int32_t lnp_panel_val(const page_t *pg, uint32_t slot, char *s, int full)
{
    const char *unit;
    char b[12];
    int16_t *vp;
    const param_desc_t *d = page_desc(pg, slot, &vp);
    const synsw_t *sw;
    uint32_t g;
    int32_t v, t, r, a;
    s[0] = 0;
    if ((sw = lnp_panel_sw(pg, slot, &g)) != 0) {        /* a group: the lit ones, SAW+TRI; a dial: its number, or 0.0 .. 10 */
        const char *old;
        uint32_t i;
        v = ENGINES[TSEL->eng_req % NENGINES]->sw->v(TSEL->p, g, -1, &old);
        if (!sw->n) {
            a = v * 100 / sw->top;
            if (sw->top <= 64 || a == 100)
                fmt_int(s, sw->top <= 64 ? v : 10);
            else
                s[0] = (char)('0' + a / 10), s[1] = '.', s[2] = (char)('0' + a % 10), s[3] = 0;
            return v * 1000 / sw->top;
        }
        if (old || sw->n == 1u || !v || v == (1 << sw->n) - 1)
            str_cpy(s, old ? old : sw->n == 1u ? v ? "ON" : "OFF" : v ? "ALL" : "NONE", 12);
        else
            for (i = 0; i < sw->n; i++)
                if ((uint32_t)v >> i & 1u) {
                    if (s[0])
                        str_cpy(s + str_len(s), "+", 12 - str_len(s));
                    str_cpy(s + str_len(s), sw->w[i], 12 - str_len(s));
                }
        return -1;
    }
    if (!d || !vp)
        return -1;
    v = *vp, r = d->max - d->min;
    if (page_id(pg, slot) == P_TRANS && (v == 0 || v == 12 || v == -12)) {
        str_cpy(s, v ? v > 0 ? "4'" : "16'" : "8'", 4);
        return -1;
    }
    if (d->names || d->fmt == F_ENUM || d->fmt == F_ONOFF || d->fmt == F_SEMI || (d->fmt == F_INT && r <= 64)) {
        param_format(d, (int16_t)v, b, &unit);
        str_cpy(s, !full && str_len(b) > 4u && b[0] == '1' && b[1] == '/' ? b + 2 : b, full ? 12 : 5);   /* (1/16D in a knob: 16D, never 1/16) */
        for (a = (int32_t)str_len(s); !full && a > 1 && (s[a - 1] == '-' || s[a - 1] == ' '); a--)
            s[a - 1] = 0;
        return d->names || d->fmt != F_SEMI ? (d->fmt == F_INT && !d->names ? RATIO(d, v) : -1) : RATIO(d, v);
    }
    if (r <= 0)
        return -1;
    t = d->min < 0 ? v * 100 / (v < 0 ? -d->min : d->max) : (v * 100 + d->max / 2) / d->max;   /* -100 .. 100 */
    a = t < 0 ? -t : t;
    if (t < 0)
        *s++ = '-';
    if (a == 100)
        fmt_int(s, 10);
    else {
        s[0] = (char)('0' + a / 10), s[1] = '.', s[2] = (char)('0' + a % 10), s[3] = 0;
    }
    return d->min < 0 ? 500 + t * 5 : t * 10;
}
/* a knob with a drawing of its own (a wave's shape, J-DX7's algorithm and its six operators) just turned: while its
 * value is lit the page is drawn as every page without a graph, the knob alone and large (lnp_pages.c lnp_focus_draw);
 * then the rows again (UX, 23-Dec) */
UI_SMALL static int lnp_panel_pic(void)
{
    const page_t *pg = cur_page();
    const char *unit;
    char b[12];
    int16_t *vp;
    const param_desc_t *d;
    uint32_t id;
    if (!ui.hot_t || ui.hot_col > 3u || !(d = page_desc(pg, ui.hot_col, &vp)) || !vp)
        return 0;
    id = page_id(pg, ui.hot_col);
    if (TSEL->eng_req % NENGINES == ENGI_FM6 && (id == P_E0 || id == P_X0 || id == P_X1))   /* (ALG; OP, ON/OFF) */
        return 1;
    param_format(d, *vp, b, &unit);
    return lnp_wave_k(b) != 0u;
}
UI_SMALL static void lnp_panel_tick(void)                /* before a frame is drawn: from the rows to the knob's view */
{                                                        /* or back, all of the screen again */
    static uint8_t pic;
    uint32_t now = !LNP_SEQ_UI && !ui.home && !lnp_stage && lnp_panel_row(cur_page()) >= 0 && lnp_panel_pic();
    if (pic != now)
        pic = (uint8_t)now, ui.force = 1;
}
/* Drawn in pieces (Jaime 2026-12-23, the J Edition's round knobs: a turn felt late): the large line, each row's
 * sections, each knob in its own 60 x 62; a value that moved draws its knob and the large line, nothing else (a quarter
 * of the screen's bytes); the row, the track, the engine or the lit knob changed, or ui.force: all of it */
/* (UX 24-Dec, Jim's voice note) EDIT's pages after the synth's panel, drawn as it: FILTER (ANALOG's TYPE), VOICE with
 * VOICE 2 (two rows, one page), PRESSURE. Their sections and names; 0: an empty place */
#define LNP_VP0 8                                        /* (a row past any engine's) */
/* section, name (0: the value's own label); no section: an empty place */
/* (a byte a word: LNP_VPW's place; 0 none. A table of pointers was 1 KB of the FM-1's flash) */
static const uint8_t LNP_VPN[32][4][2] = {
    [0] = {{1, 2}, {3, 4}, {3, 2}, {5, 6}},
    [1] = {{7, 8}, {7, 9}, {10, 11}, {10, 12}},
    [2] = {{13, 14}},
    [4] = {{15, 16}, {15, 17}, {15, 4}},
    [6] = {{13, 0}, {13, 0}, {13, 0}, {13, 0}},
    [7] = {{18, 0}, {18, 0}, {18, 0}, {18, 0}},
    [8] = {{18, 0}, {18, 0}, {18, 0}, {18, 0}},
    [10] = {{19, 0}, {19, 0}, {19, 0}, {20, 21}},
    [12] = {{22, 0}, {22, 0}, {22, 0}, {22, 0}},
    [14] = {{23, 0}, {23, 0}, {24, 0}},
    [15] = {{25, 0}, {25, 0}, {25, 0}, {25, 0}},
    [16] = {{26, 0}, {26, 0}, {26, 0}, {26, 0}},
    [17] = {{27, 0}},
    [18] = {{27, 0}},
    [20] = {{28, 0}, {28, 0}, {28, 0}, {28, 0}},
    [22] = {{29, 0}, {29, 0}, {29, 0}, {29, 0}},
    [23] = {{29, 0}},
    [24] = {{30, 0}, {30, 0}, {30, 0}, {30, 0}},
    [25] = {{31, 0}, {31, 0}, {32, 0}, {32, 0}},
    [26] = {{33, 0}, {33, 0}, {33, 0}, {5, 0}},
    [28] = {{5, 0}, {34, 0}, {34, 0}},
    [30] = {{35, 0}, {35, 0}, {35, 0}, {35, 0}},
    [31] = {{36, 0}, {36, 0}, {5, 0}, {5, 0}},
};
static const char *const LNP_VPW[] = {0, "VOICE", "MODE", "GLIDE", "AMOUNT", "KEYS", "PRIO", "VOICES", "ALLOC", "DETUNE", "OUTPUT", "PAN", "MUTE", "FILTER", "TYPE", "PRESSURE", "SENS", "DEST", "VOLUME", "ENV TO", "TIMES", "SYNC", "LFO", "START", "RANGE", "LFO TO", "SENDS", "", "SLICER", "INSERT", "DELAY", "REVERB", "CHORUS", "SCALE", "CHORD", "ARP", "FEEL"};
UI_SMALL static const char *lnp_row_name(uint32_t i, const char **sec)
{
    static const char *const W[][2] = {{"PIT", "PITCH"}, {"FLT", "FILTER"}, {"SHP", "SHAPE"}, {"PHS", "PHASE"},
        {"SCL", "SCALE"}, {"QNT", "QUANT"}, {"TRN", "TRANS"}, {"SWG", "SWING"}, {"ORD", "ORDER"}};
    const param_desc_t *d;
    int16_t *vp;
    uint32_t r, j;
    if (i < LNP_VP0 * 4u)
        return lnp_panel_name(i, sec);
    i -= LNP_VP0 * 4u, r = i / 4u, i &= 3u;
    if (r >= 32u || !LNP_VPN[r][i][0] || (r == 22u && i && !TSEL->p[P_ITYPE]))   /* (INSERT OFF: its three do nothing) */
        return 0;
    *sec = LNP_VPW[LNP_VPN[r][i][0]];
    if (r >= 16u && r <= 25u) {             /* an FX page says whose its values are (1.2.2, lnp_fx_whose): the
                                                         * section's name with it; one knob, or INSERT off: that alone */
        static char fb[2][20];
        static uint8_t fk;
        char *b = fb[fk ^= 1u];
        uint32_t n = 0, one = 0;
        for (j = 0; j < 4u; j++)                         /* (2.8, QA S28-03: one knob under it: no room for both) */
            one += LNP_VPN[r][j][0] == LNP_VPN[r][i][0];
        if ((*sec)[0] && one > 1u && !(r == 22u && !TSEL->p[P_ITYPE])) {
            str_cpy(b, *sec, 8);
            for (n = 0; b[n]; n++)
                ;
            b[n++] = ':', b[n++] = ' ';
        }
        str_cpy(b + n, lnp_fx_whose_pg(cur_page() - (lnp_vp_row(cur_page()) & 1) + (r & 1u)), 8);   /* (S28-02: the row's page) */
        *sec = b;
    }
    if (LNP_VPN[r][i][1])
        return LNP_VPW[LNP_VPN[r][i][1]];
    d = page_desc(cur_page() - (lnp_vp_row(cur_page()) & 1) + (r & 1u), i, &vp);
    if (!d || !vp || !d->label || d->label[0] == '-')
        return 0;
    for (j = 0; j < NELEM(W); j++)
        if (str_eq(d->label, W[j][0]))
            return W[j][1];
    return d->label;
}
#if BOARD_SMK37
static const char *lnp_at_name(uint32_t v);              /* (lnp_smk.c) */
#endif
UI_SMALL static int32_t lnp_row_val(const page_t *pg, uint32_t slot, char *s, int full)
{
#if BOARD_SMK37
    if (pg->graph == GR_LAT) {
        uint32_t p = (uint32_t)TSEL->p[P_AT], n = LNP_AT_SENS(p);
        int32_t a = LNP_AT_AMT(p);
        s[0] = 0;
        if (slot == 0u) {
            if (n)
                fmt_int(s, (int32_t)n);
            else
                str_cpy(s, "OFF", 4);
            return (int32_t)n * 100;
        }
        if (slot == 1u) {
            str_cpy(s, lnp_at_name(p), full ? 12 : 5);
            return -1;
        }
        if (slot == 2u) {
            a = a < 0 ? a * 100 / 64 : a * 100 / 63;
            fmt_ten(s, a);
            return 500 + a * 5;
        }
        return -1;
    }
#endif
    {
        int16_t *vp;
        const char *u;
        const param_desc_t *d = page_desc(pg, slot, &vp);
        char b[12];
        if (d && vp && (pg->fam == FAM_ARP || pg->fam == FAM_SCL)) {   /* (rhythm and keys: as they are) */
            param_format(d, *vp, b, &u);
            if (pg->fam == FAM_ARP && d->fmt == F_PCT)
                fmt_int(b, (*vp * 100 + d->max / 2) / d->max), str_cpy(b + str_len(b), "%", 2);
            str_cpy(s, !full && str_len(b) > 4u && b[0] == '1' && b[1] == '/' ? b + 2 : b, full ? 12 : 5);   /* (1/16D in a knob: 16D, never 1/16) */
            return d->names || d->fmt == F_ENUM || d->fmt == F_ONOFF ? -1 : RATIO(d, *vp);
        }
        if (d && vp && d->fmt == F_FILT) {               /* TONE: OPEN in the middle, LP and HP to its sides */
            int32_t v = *vp, a = v < 0 ? v * 100 / 64 : v * 100 / 63;
            str_cpy(s, v ? full ? v < 0 ? "LP " : "HP " : "" : "OPEN", 8);
            if (v)
                fmt_ten(s + str_len(s), full && a < 0 ? -a : a);
            return 500 + a * 5;
        }
    }
    return lnp_panel_val(pg, slot, s, full);
}
static int lnp_row_graph(uint32_t r)                     /* a row with its drawing under it */
{
    return r == 8u || r == 12u || r == 20u || r == 26u || r == 28u || (r == 10u && !page_shown(&PAGES[0]));
}
/* a round knob in its cell of 60 x 62 (cv_begin done): the arc, 270 degrees from the lower left, ratio of it lit in c;
 * s inside it, nm under it; lit: just turned; on: its row is the one the knobs turn. ratio -2: a word in a frame */
UI_SMALL static void lnp_round(int32_t ratio, uint16_t c, const char *s, const char *nm, int lit, int on)
{
    int32_t a, q, end = ratio * 768 / 1000;
    if (ratio < -1) {
        cv_rect(1, 11, 58, 22, c);
        if (!lit)
            cv_rect(2, 12, 56, 20, C_BLACK);
    }
    for (a = 0; a <= 768 && ratio >= -1; a += 3) {
        uint32_t t = (uint32_t)(384 + a) & 1023u;
        int32_t co = SINE[(t + 256u) & 1023u], si = SINE[t];
        for (q = 2 * 17; q <= 2 * 21; q++)
            cv_pset(30 + ((co * q + 32768) >> 16), 22 + ((si * q + 32768) >> 16), end > 0 && a <= end ? c : C_LINE);
    }
    if (lit && ratio >= -1)
        te_disc(30, 22, 15, c);
    cv_text(30 - (int32_t)text_w(&FONT_S, s) / 2, 15, &FONT_S, s, on ? (lit ? C_BLACK : C_HI) : C_GRAY);
    cv_text(30 - (int32_t)text_w(&FONT_S, nm) / 2, 45, &FONT_S, nm, on ? C_HI : C_GRAY);
}
UI_SMALL static void lnp_big_row(const char *nm, const char *s, uint16_t c)   /* over the knobs: the one last turned, large */
{
    int32_t w = (int32_t)text_w(&FONT_S, s) * 2;
    cv_begin(240, 28, C_BLACK);
    lnp_textk(236 - w, 3, s, C_HI, 2, 2);
    lnp_textk(5, 3, nm, c, (int32_t)text_w(&FONT_S, nm) * 2 < 224 - w ? 2 : 1, 2);
    cv_blit(0, 22);
}
UI_SMALL static void lnp_panel_draw(int row)
{
    static uint32_t was;
    static uint16_t val[8];
    const page_t *p0 = cur_page() - (row & 1);           /* (the page's two rows: two pages of PAGES, one after the other) */
    uint32_t pg0 = (uint32_t)row / 2u * 8u, on = (uint32_t)row & 1u, hot = on * 4u + (ui.hot_col & 3u), r, i;
    uint32_t sig = (uint32_t)row * 977u + (row == LNP_VP0 + 22) * (TSEL->p[P_ITYPE] != 0) * 7u + song.sel * 131u + TSEL->eng_req * 7919u + (ui.hot_t != 0) * 17u;
    uint32_t all, ch = 0;
    const char *nm, *sec = 0;
    char s[12];
    for (i = 0; i < 4u && !lnp_row_name(pg0 + hot, &sec); i++)   /* (UX 24-Dec: the knob last turned is an empty place */
        hot = on * 4u + i;                               /* of this row: the row's first knob, large) */
    sig += hot * 31u;
    all = ui.force || sig != was;
    was = sig;
    for (i = 0; i < 8u; i++) {                           /* (QA S27-02: what a knob shows, not its value alone: its words */
        int16_t *vp;                                     /* may hang on another's, PHYS's STRC / ROOT, NOISE's DENS) */
        uint32_t h = 0, j;
        vp = 0;
        if (((page_desc(p0 + i / 4u, i & 3u, &vp) && vp) || row >= LNP_VP0 || lnp_panel_sw(p0 + i / 4u, i & 3u, &j)) &&
            (nm = lnp_row_name(pg0 + i, &sec)) != 0) {
            h = vp ? (uint16_t)*vp : 0u;
            lnp_row_val(p0 + i / 4u, i & 3u, s, 1);
            for (j = 0; s[j]; j++)
                h = h * 33u + (uint8_t)s[j];
            for (j = 0; nm[j]; j++)
                h = h * 33u + (uint8_t)nm[j];
        }
        h = (h ^ h >> 16) & 0xFFFFu;
        if (all || h != val[i])
            ch |= 1u << i;
        val[i] = (uint16_t)h;
    }
    for (i = 0; i < 4u && row >= LNP_VP0; i++) {         /* (the page's model for a port, as draw_column gives it) */
        nm = lnp_row_name(pg0 + on * 4u + i, &sec);
        s[0] = 0;
        if (nm)
            LNP_VIEW_COL(i, nm, s, "", C_HI, lnp_row_val(p0 + on, i, s, 1));
        else
            LNP_VIEW_COL(i, "", s, "", C_HI, -1);
    }
    if (!ch)
        return;
    if (all || (ch >> hot & 1u)) {
        s[0] = 0;                                        /* the knob last turned, large */
        if ((nm = lnp_row_name(pg0 + hot, &sec)) != 0)
            lnp_row_val(p0 + on, hot & 3u, s, 1);
        lnp_big_row(nm ? nm : "", s, TE_COL[hot & 3u]);
    }
    if (all && row == LNP_VP0 + 4) {                     /* (PRESSURE: what it said below, in the empty row) */
        cv_begin(240, 76, C_BLACK);
        cv_text(9, 20, &FONT_S, "PADS: PLAY MODE ONLY", C_GRAY);
        cv_text(9, 38, &FONT_S, "MIDI OUT: AFTERTOUCH", C_GRAY);
        cv_blit(0, 126);
    }
    if (row >= LNP_VP0 && lnp_row_graph((uint32_t)row - LNP_VP0)) {
        static uint8_t at;
        uint32_t g = (uint32_t)row - LNP_VP0;
        if (all || ch || (g == 20u && at != sl[TSEL - trk].idx)) {
            uint16_t c = TE_COL[song.sel & 3u];
            at = (uint8_t)sl[TSEL - trk].idx;
            cv_begin(240, 76, C_BLACK);
            cv_oy = -6, lnp_gk = 14;
            if (g == 12u)
                graph_lfo(TSEL, c);
            else if (g == 20u)
                graph_slicer(TSEL, c);
            else if (g >= 26u)
                graph_scale(TSEL, c);
            else
                graph_adsr(TSEL, c);
            cv_oy = 0, lnp_gk = 0;
            cv_blit(0, 126);
        }
    }
    for (r = 0; r < (row == LNP_VP0 + 4 || (row >= LNP_VP0 && lnp_row_graph((uint32_t)row - LNP_VP0)) ? 1u : 2u); r++) {
        uint32_t a4, b4;
        const char *s2;
        if (all) {
            cv_begin(240, 14, C_BLACK);
            for (a4 = 0; a4 < 4u; a4 = b4 + 1u) {        /* the sections: a name and a line over the knobs that share it */
                int32_t x0, x1;
                b4 = a4;
                if (!lnp_row_name(pg0 + r * 4u + a4, &sec))
                    continue;
                while (b4 < 3u && lnp_row_name(pg0 + r * 4u + b4 + 1u, &s2) && str_eq(sec, s2))
                    b4++;
                x0 = (int32_t)a4 * 60 + 3, x1 = (int32_t)b4 * 60 + 57;
                cv_text((x0 + x1 - (int32_t)text_w(&FONT_S, sec)) / 2, -1, &FONT_S, sec, r == on ? C_AMB : C_DIM);
                cv_rect(x0, 13, x1 - x0, 1, r == on ? C_AMB : C_LINE);
            }
            cv_blit(0, 50 + (int32_t)r * 76);
        }
        for (i = 0; i < 4u; i++) {
            int32_t x = 30, end;
            uint16_t c = r == on ? TE_COL[i] : C_DIM;
            int lit = r == on && r * 4u + i == hot && ui.hot_t;
            if (!(ch >> (r * 4u + i) & 1u))
                continue;
            cv_begin(60, 62, C_BLACK);
            const synsw_t *sw;
            uint32_t g;
            if ((sw = lnp_panel_sw(p0 + r, i, &g)) != 0 && sw->n && (nm = lnp_row_name(pg0 + r * 4u + i, &sec)) != 0) {
                const char *old;
                uint32_t m = (uint32_t)ENGINES[TSEL->eng_req % NENGINES]->sw->v(TSEL->p, g, -1, &old);
                lnp_sw_cell(sw->w, sw->n, m, r == on, c, old);
                cv_text(x - (int32_t)text_w(&FONT_S, nm) / 2, 45, &FONT_S, nm, r == on ? C_HI : C_GRAY);
            } else if ((nm = lnp_row_name(pg0 + r * 4u + i, &sec)) != 0) {
                end = lnp_row_val(p0 + r, i, s, 0);
                lnp_round(end, c, s, nm, lit, r == on);
            }
            cv_blit((int32_t)i * 60, 64 + (int32_t)r * 76);
        }
    }
}
/* a panel's RANGE (the sound's transpose on a row): a detent an octave, to the nearest one that way from a value
 * between; 16' .. 4', and no further from them than the sound already is */
UI_SMALL static int lnp_panel_range(const page_t *pg, uint32_t slot, int32_t steps)
{
    int32_t v, to;
    const char *say;
    const synsw_t *sw;
    uint32_t g;
    if ((sw = lnp_panel_sw(pg, slot, &g)) != 0) {        /* (UX 24-Dec) a group: a detent, the next combination of its
                                                          * switches; a sound of before with a word of its own there:
                                                          * as it is until the turn sets one (one switch: either way) */
        const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
        v = e->sw->v(TSEL->p, g, -1, &say);
        to = sw->n ? (int32_t)lnp_sw_turn((uint32_t)v, sw->n, steps)
                   : clamp(v + accel(EN_K1 + slot, steps, sw->top), 0, sw->top);
        if (say && sw->n > 1u)                           /* (UX: from a word of before never to none lit: its middle */
            to = steps > 0 ? 2 : v;                      /* one, the LFO's TRI from SINE) */
        if (steps && (to != v || (say && sw->n == 1u)))
            e->sw->v(TSEL->p, g, to, &say);
        if (steps && sw->ml)                             /* (Auditor A2: MIDI LEARN takes the dial's value, as 2.6 took CUTOFF) */
            ml_knob(TSEL, sw->ml);
        return 1;
    }
    if (lnp_panel_row(pg) < 0 || page_id(pg, slot) != P_TRANS || !steps)
        return 0;
    v = TSEL->p[P_TRANS];
    to = steps > 0 ? (v + 24) / 12 * 12 - 12 : (v + 35) / 12 * 12 - 36;   /* (v -24 .. 24: the octave above, below) */
    to = clamp(to, v < -12 ? v : -12, v > 12 ? v : 12);
    if ((say = param_touch(TSEL, P_TRANS)) != 0)
        ui_message(say);
    TSEL->p[P_TRANS] = (int16_t)to;
    ml_knob(TSEL, P_TRANS);
    return 1;
}
UI_SMALL static int lnp_on_columns_top(void)
{
    if (LNP_SEQ_UI)
        return 0;
    if (lnp_panel_row(cur_page()) >= 0) {                /* (2.7) a row of the synth's panel: all the screen's middle */
        if (lnp_panel_pic())
            return 0;
        lnp_panel_draw(lnp_panel_row(cur_page()));
        return 1;
    }
    if (!ui.home && cur_page()->graph == GR_BROWSE && !on_drum_page()) {   /* (1.4.1) BROWSE (lnp_pages.c) */
        lnp_brw_cols();
        return 1;
    }
    if (lnp_vp_row(cur_page()) >= 0) {
        lnp_panel_draw(LNP_VP0 + lnp_vp_row(cur_page()));
        return 1;
    }
    if (!on_drum_page())
        return 0;
    lnp_dk = drum_page != 0u;                            /* (GRID: its columns) */
    if (lnp_kin())
        lnp_kit_cols();
    else
        drum_std_cols();
    lnp_dk = 0;
    return 1;
}
/* a page the drum track has no use for, its second line (C1-5: FX, the drums' sends are on KIT) */
UI_SMALL static const char *lnp_drum_hint(const page_t *pg, const char *l1)
{
    return !LNP_SEQ_UI && pg->graph == GR_FX ? (BOARD_SMK37 ? "SENDS: KIT  PRESETS >" : "SENDS: KIT  SELECT >") : l1;   /* (2.5: the
                                                         * FM-1's knob printed SELECT turns the pages; the SMK's K2 by lnp_bw,
                                                         * which goes by the role: PRESETS) */
}
UI_SMALL static void lnp_on_graph(uint32_t g)       /* its pages' graph (lnp_pages.c), from the top */
{
    cv_oy = 0;
    lnp_graph(g);
}
/* draw_columns: its pages (lnp_pages.c); TOOLS, KNOB 4 ACTION */
UI_SMALL static int lnp_on_columns(const page_t *pg)
{
    if (LNP_PAGE(pg)) {
        lnp_columns(pg->graph);
        return 1;
    }
    if (!LNP_SEQ_UI && pg->fam == FAM_SAVE && pg->graph == GR_NONE) {
        lnp_act_cols(0);
        return 1;
    }
    return 0;
}
/* (1.1, Jim 2026-12-11) NEW SOUND in USER: on an empty slot KNOB 2 picks an engine (at first the track's) and EDIT
 * (shown NEW) starts it from its INIT, then its EDIT pages; SAVE in USER stores it in that slot */
static uint8_t lnp_new_e = 0xFFu;
UI_SMALL static uint32_t lnp_new_eng(void)
{
    return lnp_new_e < NENGINES && !ENG_HIDDEN(lnp_new_e) ? lnp_new_e : eng_live(TSEL->eng_req) % NENGINES;
}
UI_SMALL static int lnp_on_user_cols(void) { return 0; }    /* (1.4.1: no USER page, BROWSE has it) */
UI_SMALL static int lnp_on_user_graph(void) { return 0; }
UI_SMALL static int lnp_glo_page(void)                   /* a GLO page shown (not HOME, the menu): its title in the */
{                                                        /* footer (lnp_pages.c LNP_GLO_TI) */
    return !LNP_SEQ_UI && !ui.home && !ui.menu && cur_page()->fam == FAM_GLO;
}
/* (2.3) GLO open now: one of its pages, not STAGE or Show over it (ui.page stays GLO's under STAGE) */
UI_SMALL static int lnp_in_glo(void) { return !lnp_stage && !lnp_show && lnp_glo_page(); }
/* (2.3, the coordinator on UX's GLO review 5.5 A) params.c page_shown: GLO > PLAYER CH only while MULTI is ON (with
 * MULTI OFF its channels play nothing); the other pages, as they were */
#ifndef LNP_TCH_HIDE
#if defined(LNP_BOARD_ID)
#define LNP_TCH_HIDE 0                                   /* (a port that draws its own GLO, the VIBE: its titles by the
                                                          * walk's place, targets/vibe v_glo.c; as 2.2 there) */
#else
#define LNP_TCH_HIDE 1
#endif
#endif
static int lnp_page_hidden(const page_t *pg)
{
    return LNP_TCH_HIDE && !LNP_SEQ_UI && pg->graph == GR_LTCH && !lnp_multi;
}
/* (2.3) GLO's pages by the table, not by their place now: graph g's place among all of GLO's (0-based; its footer
 * title, lnp_pages.c LNP_GLO_TI), and "GLO k/n" as the footer counts the pages shown (UX 5.5: was "GLO 4/13" fixed,
 * wrong with PLAYER CH hidden) */
UI_SMALL static uint32_t lnp_glo_idx(uint32_t g, uint32_t *k, uint32_t *n)
{
    uint32_t i, a = 0, r = 0xFFu;
    *k = 0, *n = 0;
    for (i = 0; i < NPAGES; i++) {
        if (PAGES[i].fam != FAM_GLO)
            continue;
        if (page_shown(&PAGES[i]) || PAGES[i].graph == g)
            (*n)++;
        if (PAGES[i].graph == g && r == 0xFFu)
            r = a, *k = *n;
        a++;
    }
    return r;
}
UI_SMALL static void lnp_glo_ref(char *b, uint32_t cap, const char *pre, uint32_t g, const char *post)
{
    uint32_t k, n, l;
    (void)lnp_glo_idx(g, &k, &n);
    str_cpy(b, pre, cap);
    l = str_len(b);
    if (l + 10u > cap)                                   /* ("GLO kk/nn" and its end) */
        return;
    str_cpy(b + l, "GLO ", cap - l), l += 4u;
    fmt_int(b + l, (int32_t)k), l = str_len(b);
    b[l++] = '/', fmt_int(b + l, (int32_t)n), l = str_len(b);
    str_cpy(b + l, post, cap - l);
}
/* the footer's title: the level's (or button's) name, not the page's (Jim, 2026-12-04: "SONG 2/3", "PARTS 4/5",
 * "ENV 2/2"); k of n */
UI_SMALL static void lnp_foot_title(const page_t *pg, char *ti, uint32_t *k, uint32_t *n)
{
    static const char *const LVN[6] = {"", "", "BANK", "PARTS", "PRESETS", "GROOVE"};   /* (2.1: the lists by their name) */
    /* (0.9, Jim 2026-12-08: the sound's pages say what they are, the family and the page, 12 letters at most with
     * " k/n": the sound's name, up to 12, keeps its room beside it) */
    static const char *const PGN[][2] = {{"FX", "FX SENDS"}, {"SLICER", "FX SLICE"}, {"INSERT", "FX COLOR"},
                                         {"INSERT 2", "FX MIX"}, {"DLY", "FX DELAY"}, {"REV/CHO", "FX REV"},
                                         {"ENV", "ENV ADSR"}, {"ENV DEST", "ENV TO"}, {"LFO", "LFO RATE"},
                                         {"LFO 2", "LFO SYNC"}, {"LFO DEST", "LFO TO"}, {"PRESSURE", "PRESS"},
                                         {"ARP 2", "ARP MORE"}, {"SEL 2", "SEL"}};
    uint32_t i;
    lnp_ft_bare = 0;
    if (pg->fam == FAM_SAVE) {
        if (LVN[lnp_level(pg) % 6u][0])
            str_cpy(ti, LVN[lnp_level(pg) % 6u], 10);
        if (lnp_level(pg) == 2u && !lnp_parts_on)   /* (2.1, UX: the bank's pages each by its own name: BANK, NAME, */
            str_cpy(ti, pg->graph == GR_LSCN2 ? "DRUMS" : pg->title, 10);   /* DRUMS (PART DRUMS), as PLACES, MIX) */
        if (pg->graph == GR_LSCNL && !lnp_parts_on)
            str_cpy(ti, "LAYER", 10);                /* (2.0, UX: SONG 4/4 named for what it sets) */
        if (lnp_level(pg) == 2u)
            (void)lnp_mix_pos(n);                    /* (2.0, QA QW-V20-E25: k/5, MIX the song's 5th page) */
        if (lnp_level(pg) == 1u || pg->graph == GR_LSND)   /* (2.1, UX Expert: "PRESETS 1/3", "BANKS 2/3", "BANK LIST */
            str_cpy(ti, pg->title, 16);                  /* 3/3"; the bank's PLACES by its name, as LAYER, MIX; 2.2, Jim:
                                                          * "ALL PRESETS 1/3", "BANK PRESETS 1/6", 12 letters, not 9) */
        lnp_ft_bare = pg->graph == GR_BROWSE || pg->graph == GR_LSND;   /* (2.2: those two whole, no sound's name beside
                                                          * them: "BANK PRESETS 1/6" and a 10-letter name do not fit 240 px;
                                                          * the list shows the presets, the badge the place) */
    } else if (pg->fam == FAM_GLO) {
        str_cpy(ti, "GLO", 10);
    } else if (pg->fam == FAM_FX && str_eq(pg->title, "FILTER")) {
        str_cpy(ti, "FX TONE", 10);                  /* (the DJ filter; EDIT's FILTER is the engine's) */
    } else if (LNP_CHIP && pg->scope == SC_ENGINE && str_eq(ti, "MOTN") && TSEL->p[P_E0] >= 5 /* CHIP_SID */) {
        str_cpy(ti, "FILT", 10);                     /* (2.0, UX: CHIP's SID page 2 is DTN CUT RES PW, a filter) */
    } else {
        for (i = 0; i < NELEM(PGN); i++)
            if (str_eq(ti, PGN[i][0]) && str_eq(pg->title, PGN[i][0]))
                str_cpy(ti, PGN[i][1], 10);
    }
    if (ui.home || pg->scope == SC_TRK)
        str_cpy(ti, "MIX", 10), *k = lnp_mix_pos(n);    /* (TRACKS: the song's last page; QA QF-61: named, as LAYER) */
    if (on_drum_page() || (!ui.home && pg->graph == GR_LGRV)) {   /* (2.0, UX: the drums' four pages, siblings) */
        i = lnp_drum_sib_at();
        str_cpy(ti, LNP_DRUM_SIB[i], 10), *k = i + (LNP_DGRID || !i ? 1u : 0u), *n = LNP_DGRID ? 4u : 3u;
    }
    if ((i = (uint32_t)lnp_kin()) != 0u)               /* (2.5: a user's kit, its pages) */
        str_cpy(ti, i == 1u ? "SOUND" : i == 2u ? "MORE" : "NAME", 10), *k = i == 2u ? 2u : 1u, *n = i == 3u ? 0u : 2u;   /* (NAME: alone, no "1/1") */
    if (lnp_glo_page())
        ti[0] = 0;                                 /* (GLO: its name in the badge, its title left; here "k/9") */
    if (ui.home || ui.menu || lnp_spk || on_drum_page() || lnp_glo_page())
        lnp_ft_bare = 0;                           /* (2.2: another title than those two: the name as before) */
}
/* the footer's row 2: the sound's place ("3", 2.0: no T1-T3 in sight; the drums "DR") in amber (a filled badge), then
 * the sound and the page; x after it */
UI_SMALL static int32_t lnp_foot_badge(const track_t *t, char *en)
{
    int g = lnp_glo_page();                        /* (GLO: "GLO", no track: its pages are the unit's) */
    uint32_t p = lnp_place;                        /* (the chosen sound, the one the keys play) */
    int dr = is_drum(t) || (!ui.home && !lnp_stage && cur_page()->graph == GR_LGRV);   /* (2.4, UX: GROOVE 1/4 "DR" as
                                                         * GRID, KIT, DRUM; was the sound's "1") */
    if (lnp_pv_place(t) < 16u)
        p = lnp_pv_place(t);                       /* (QA QF-E08: SOUNDS browsing, the one heard: as its name) */
    if (g)
        str_cpy(en, "GLO", 4);
    else if (lnp_kin())
        str_cpy(en, "KIT", 4);
    else if (dr)
        str_cpy(en, "DR", 4);
    else if (p < 16u)
        fmt_int(en, (int32_t)p + 1);
    else
        str_cpy(en, "--", 4);
    lnp_rrect(2, 19, text_w(&FONT_S, en) + 5, 18, g ? C_GRAY : lnp_kin() ? LNP_KIT_VIO : dr ? TE_COL[TRK_DRUM] : C_AMB);
    return cv_text(4, 20, &FONT_S, en, C_BLACK) + 2;
}
/* the pick (Jim, UX Expert 2026-12-05): the navigation's mark, top left on every screen at (2, 1), 11 x 14: five bars,
 * the tree's levels from SETLIST (top) to the sound's pages (bottom), lit down to where you are; all unlit on STAGE
 * (level 0), Show, GLO, the menu. Its shape a table (the pick's outline, variant 2): each bar two rows of 1 px, every
 * 3 px, centred. Its tones the palette's, top to bottom C_HI .. C_GRAY with the halves between (in AMBER #FFE2B0
 * #FFCB7D #FFB54A #D8922F #B07020); unlit C_LINE */
/* LIVEnPERF 1.4.2 (Jim 2026-12-15, the insignia M2): the mic's head, a round base where the pick had its point */
static const uint8_t LNP_PICK_W[10] = {9, 11, 11, 11, 11, 11, 11, 9, 7, 5};
UI_SMALL static uint16_t lnp_mix565(uint16_t a, uint16_t b)     /* halfway between two RGB565 colours */
{
    return (uint16_t)((((a & 0xF7DEu) >> 1) + ((b & 0xF7DEu) >> 1)));
}
UI_SMALL static uint32_t lnp_pick_lv5(void)              /* the tree's level shown, 0..5 */
{
    const page_t *pg = cur_page();
    if (LNP_SEQ_UI || lnp_stage || lnp_show || ui.menu || (!ui.home && pg->fam == FAM_GLO))
        return 0;
    if (ui.home || pg->scope == SC_TRK)
        return 2;                                        /* (TRACKS: the song's level) */
    if (on_drum_page())
        return 4;                                        /* (2.0, QA QF-60: GRID, KIT, DRUM, GROOVE's siblings, its level) */
    if (pg->fam != FAM_SAVE)
        return 5;                                        /* the sound's pages */
    return lnp_level(pg) == 5u ? 4u : lnp_level(pg) % 6u;   /* (GROOVES: beside SOUNDS) */
}
UI_SMALL static uint32_t lnp_pick_lv(void)               /* the level the pick shows, 0..5; the parts hidden (0.7): its
                                                         * four bars, SOUNDS right under SONG */
{
    uint32_t lv = lnp_pick_lv5();
    return !lnp_parts_on && lv >= 4u ? lv - 1u : lv;
}
UI_SMALL static int32_t lnp_pick_draw(uint32_t lv)            /* drawn in the canvas begun (its top the screen's); its room */
{
    uint32_t i;
    uint16_t c[5];
    if (LNP_SEQ_UI)
        return 0;
    c[0] = C_HI, c[2] = C_AMB, c[4] = C_GRAY;
    c[1] = lnp_mix565(c[0], c[2]), c[3] = lnp_mix565(c[2], c[4]);
    if (!lnp_parts_on) {                                 /* (0.7: the parts hidden, four bars: SETLIST, SONG, SOUNDS,
                                                         * the sound's pages; the third bar left out) */
        static const uint8_t W4[8] = {9, 11, 11, 11, 11, 9, 7, 5}, C4[4] = {0, 1, 3, 4};   /* (1.4.2 M2) */
        for (i = 0; i < 8u; i++)
            cv_rect(2 + (11 - W4[i]) / 2, 1 + 3 * (int32_t)(i >> 1) + (int32_t)(i & 1u), W4[i], 1,
                    i >> 1 < lv ? c[C4[i >> 1]] : C_LINE);
        return 14;
    }
    for (i = 0; i < 10u; i++)
        cv_rect(2 + (11 - LNP_PICK_W[i]) / 2, 1 + 3 * (int32_t)(i >> 1) + (int32_t)(i & 1u), LNP_PICK_W[i], 1,
                i >> 1 < lv ? c[i >> 1] : C_LINE);
    return 14;
}
/* the one place for messages (UX Expert, Jim 2026-12-05): a white bar over the screen's last line, black letters
 * centred, on every screen (y: the bar's top in the canvas begun, the screen's 220) */
UI_SMALL static uint32_t lnp_msg_sig(void)
{
    return LNP_SEQ_UI || !ui.msg_t ? 0u : str_hash(0x51ED27u, ui.msg);
}
UI_SMALL static void lnp_foot_msg(int32_t y)
{
    if (LNP_SEQ_UI || !ui.msg_t)
        return;
    lnp_rrect(0, y, 240, 20, C_WHITE);
    lng_nm = cur_page()->graph == GR_LLANG && !lnp_stage ? ui.msg : 0;   /* (2.5, UX: LANGUAGE always in English) */
    cv_text(120 - text_w(&FONT_S, ui.msg) / 2, y + 2, &FONT_S, ui.msg, C_BLACK);
    lng_nm = 0;
}
/* ui_draw.c draw_head: the room before the transport (Jim: its square apart from the pick, not read as part of it) */
UI_SMALL static int32_t lnp_head_pick(void)
{
    return lnp_pick_draw(lnp_pick_lv()) ? 24 : 0;
}
/* LIVEnPERF (Jim 2026-12-04, screens 41, 42 "out of the norm"): KIT and SOUND in the pages' own frame: the header,
 * the four columns, the 16 pads in the graph, the footer (SND KIT 1/2, 2/2); the knobs as before (drum_screen_input) */
/* (2.3, UX K1 / K2) KIT's and DRUM's top line: "KIT 9  80S", "KICK - 80S" (the kit by its name, never cut: 5 + 8) */
UI_SMALL static void lnp_lane_up(char *b, uint32_t l)    /* a drum's name as the texts say it: "KICK" */
{
    uint32_t i;
    str_cpy(b, LANE_SHORT[l % DRUM_LANES], 8);
    for (i = 0; b[i]; i++)
        b[i] = (char)(b[i] >= 'a' && b[i] <= 'z' ? b[i] - 32 : b[i]);
}
/* (2.5) the kits' list: the 18 factory ones shown (LNP_KIT_SHOWN), K1..K16 in use, USR1..USR3, a SYN someone edited; and
 * the stored bank's own kit, whatever it is, until another is saved */
UI_SMALL static uint32_t lnp_kit_real(int32_t k)         /* a GM kit (1.1: out): the kit it plays, drums.c */
{
    k = clamp(k, 0, DRUM_KITS - 1);
    return k < (int32_t)DRUM_SAMPLED ? DRUM_SAMPLED + LNP_GM_DS[k] : (uint32_t)k;
}
UI_SMALL static int lnp_kit_shown(uint32_t k)            /* in the list whatever the bank */
{
    if (k >= DRUM_UKT)
        return lnp_ukt_at(k - DRUM_UKT) != 0;
    if (k >= DRUM_SYN)
        return lnp_syn_mod(k - DRUM_SYN);
    if (k >= DRUM_USR || k < DRUM_SAMPLED)
        return !LNP_KIT_OFF(k);
    return (int)((LNP_KIT_SHOWN >> (k - DRUM_SAMPLED)) & 1u);
}
UI_SMALL static uint32_t lnp_kit_at(uint32_t o)          /* the list's order: factory, K1..K16, USR, SYN */
{
    return o < DRUM_USR ? o : o < DRUM_USR + LNP_UKT_N ? o - DRUM_USR + DRUM_UKT : o - LNP_UKT_N;
}
UI_SMALL static uint32_t lnp_kit_place(uint32_t kit, uint32_t *n)   /* kit's place in the list, 1.. (0: hidden); n: of how many */
{
    uint32_t o, p = 0;
    for (o = 0, *n = 0; o < DRUM_KITS; o++) {
        uint32_t k = lnp_kit_at(o);
        if (lnp_kit_shown(k) && (++*n, k == kit))
            p = *n;
    }
    return p;
}
static int16_t lnp_kit_step(int32_t k0, int32_t s)       /* kit k moved s kits along the list */
{
    uint32_t k = lnp_kit_real(k0), own = lnp_kit_bank(), o, q;
    int32_t d = s > 0 ? 1 : -1, n = s > 0 ? s : -s, j;
    for (o = 0; o < DRUM_KITS - 1u && lnp_kit_at(o) != k; o++)
        ;
    while (n-- > 0) {
        for (j = (int32_t)o + d; j >= 0 && j < (int32_t)DRUM_KITS; j += d) {
            q = lnp_kit_at((uint32_t)j);
            if (lnp_kit_shown(q) || q == own)
                break;
        }
        if (j < 0 || j >= (int32_t)DRUM_KITS)
            break;
        o = (uint32_t)j;
    }
    k = lnp_kit_at(o);
    return (int16_t)(LNP_KIT_OFF(k) ? DRUM_USR + 2u : k);   /* (USR4, USR3+4 of an older set, the last of the list: USR3) */
}
/* (UX, kits-usuario-pantallas) KIT's title, its right side: a K with no kit here, a kit out of the list, the bank's own
 * out of it (still a detent away), its drums tuned */
UI_SMALL static const char *lnp_kit_tag(char *b, uint32_t sz)
{
    uint32_t k = drum_kit(), own = lnp_kit_bank();
    if (k >= DRUM_UKT && !lnp_ukt_at(k - DRUM_UKT))
        return "PLAYS 808";
    if (drum_page == 1u && !lnp_kit_shown(k))
        return "NOT IN LIST";
    if (drum_page == 1u && own < DRUM_KITS && own != k && !lnp_kit_shown(own)) {
        str_cpy(b, "WAS ", sz);
        str_cpy(b + 4, lnp_kit_nm(own), sz - 4u);
        return b;
    }
    return lnp_dtw_tuned(k) ? "TUNED" : "";
}
UI_SMALL static void lnp_drum_title(char *b)
{
    uint32_t kit = drum_kit();
    if (drum_page == 2u) {
        lnp_lane_up(b, drum_lane);
        str_cpy(b + str_len(b), " - ", 4);
    } else {
        str_cpy(b, kit >= DRUM_UKT ? "" : "KIT ", 5);    /* (2.5: its place in KNOB 1's column, not its number) */
    }
    str_cpy(b + str_len(b), lnp_kit_nm(kit), LNP_KNM);
}
/* (2.3, UX K4) DRUM 4/4's KNOB 4: none, RESET (the drum's TUNE, DECAY back to the kit's), RESET ALL (the 16); SAVE
 * twice. 1: SAVE tapped was its (lnp_stage.c lnp_save_tap) */
UI_SMALL static int lnp_drum_rst(void)
{
    char m[20];
    uint32_t l;
    if (LNP_SEQ_UI || !on_drum_page() || drum_page != 2u || !lnp_drst)
        return 0;
    str_cpy(m, "RESET ", sizeof m);
    if (lnp_drst == 1u)
        lnp_lane_up(m + 6, drum_lane);
    else
        str_cpy(m + 6, "ALL 16", sizeof m - 6u);
    if (!lnp_armed(0xD9u, m))
        return 1;
    for (l = 0; l < DRUM_LANES; l++)
        if (lnp_drst == 2u || l == drum_lane)
            drum_tune[l] = 0, drum_dec[l] = 0;
    str_cpy(m + str_len(m), " DONE", sizeof m - str_len(m));
    ui_message(lnp_drst == 1u ? m : "ALL DRUMS RESET");
    lnp_drst = 0;
    ui.force = 1;
    return 1;
}
UI_SMALL static void drum_std_cols(void)               /* (2.1, QA M21-10 / M21-20: KNOB 1 the DRUM, was SOUND) */
{
    char v[8];
    uint32_t kit = drum_kit();
    if (!drum_page) {                                   /* GRID (Jim F1): the lane, the step, its hit and level */
        const dstep_t *s = &TDRUM->dstep[drum_cursor];
        uint32_t len = (uint32_t)clamp(TDRUM->p[P_SLEN], 1, 64), on = dstep_has(s, drum_lane);
        draw_column(0, "DRUM", LANE_SHORT[drum_lane], "", VAL(0u), (int32_t)drum_lane * 1000 / (DRUM_LANES - 1), ICON_AUTO);
        fmt_int(v, drum_cursor + 1);
        draw_column(1, "STEP", v, "", VAL(1u), (int32_t)drum_cursor * 1000 / (int32_t)(len > 1u ? len - 1u : 1u), ICON_AUTO);
        draw_column(2, "HIT", on ? "ON" : "--", "", VAL(2u), on ? 1000 : 0, ICON_AUTO);
        str_cpy(v, on ? LV_NAME[dstep_lvl(s, drum_lane)] : "--", sizeof v);
        for (len = 0; v[len]; len++)
            v[len] = (char)(v[len] >= 'a' && v[len] <= 'z' ? v[len] - 32 : v[len]);
        draw_column(3, "LEVEL", v, "", VAL(3u), on ? (int32_t)lvl_rank(dstep_lvl(s, drum_lane)) * 333 : 0, ICON_AUTO);
        return;
    }
    if (drum_page == 2u) {
        draw_column(0, "DRUM", LANE_SHORT[drum_lane], "", VAL(0u), (int32_t)drum_lane * 1000 / (DRUM_LANES - 1), ICON_AUTO);
        fmt_int(v, drum_tune[drum_lane]);
        if (drum_tune[drum_lane] > 0) { v[0] = '+'; fmt_int(v + 1, drum_tune[drum_lane]); }
        draw_column(1, "TUNE", v, "", VAL(1u), (drum_tune[drum_lane] - DRUM_TUNE_MIN) * 1000 / (DRUM_TUNE_MAX - DRUM_TUNE_MIN),
                    ICON_AUTO);
        fmt_int(v, drum_dec[drum_lane]);
        if (drum_dec[drum_lane] > 0) { v[0] = '+'; fmt_int(v + 1, drum_dec[drum_lane]); }
        draw_column(2, "DECAY", v, "", VAL(2u), (drum_dec[drum_lane] - DRUM_DEC_MIN) * 1000 / (DRUM_DEC_MAX - DRUM_DEC_MIN),
                    ICON_AUTO);
        draw_column(3, lnp_bname(B_SAVE), lnp_drst == 1u ? "RESET" : lnp_drst ? "RST ALL" : "", "", VAL(3u), -1,
                    ICON_AUTO);                          /* (2.3, UX K4: an action, RESET; LEVEL is KIT's, MIX's) */
        return;
    }
    {
        uint32_t n, p = lnp_kit_place(kit, &n);          /* (2.5: its place, 2/19; one out of the list: --) */
        fmt_int(v, (int32_t)p);
        str_cpy(v + str_len(v), "/", 2);
        fmt_int(v + str_len(v), (int32_t)n);
        draw_column(0, "KIT", p ? v : "--", "", VAL(0u), p ? ((int32_t)p - 1) * 1000 / (int32_t)(n > 1u ? n - 1u : 1u) : -1,
                    ICON_AUTO);
    }
    fmt_ten(v, song.g[G_DRLVL] * 100 / 127);
    draw_column(1, "LEVEL", v, "", VAL(1u), song.g[G_DRLVL] * 1000 / 127, ICON_AUTO);
    fmt_ten(v, song.g[G_DRREV] * 100 / 127);
    draw_column(2, "REVERB", v, "", VAL(2u), song.g[G_DRREV] * 1000 / 127, ICON_AUTO);
    fmt_ten(v, TDRUM->p[P_PAN] < 0 ? TDRUM->p[P_PAN] * 100 / 64 : TDRUM->p[P_PAN] * 100 / 63);
    draw_column(3, "PAN", v, "", VAL(3u), (TDRUM->p[P_PAN] + 64) * 1000 / 127, ICON_AUTO);
}
UI_SMALL static void drum_std_grid(void)               /* GRID (Jim F1): the 16 lanes x 16 steps of this bank */
{
    static uint32_t gsig;
    uint32_t i, j, len = (uint32_t)clamp(TDRUM->p[P_SLEN], 1, 64), bank = drum_cursor / 16u;
    uint32_t sig = drum_lane * 7u + drum_cursor * 101u + song.playing * 71u + len * 3u + ui.sheet * 7919u +
                   (uint32_t)(TDRUM->micro[drum_cursor] + 64) * 104729u + step_fill(TDRUM, drum_cursor) * 13u;
    int32_t lp = ui.sheet ? 5 : 6, ch = lp - 1;
    char tt[24];
    if (song.playing)
        sig = sig * 31u + TDRUM->seq_idx;
    sig = sig * 3u + lnp_drec;
    lnp_grid_title(tt);
    for (i = 0; tt[i]; i++)
        sig = sig * 31u + (uint8_t)tt[i];
    for (i = 0; i < DRUM_LANES; i++)
        sig = sig * 3u + (pad_lit[i] != 0);
    for (i = 0; i < len; i++) {
        const dstep_t *st = &TDRUM->dstep[i];
        sig = sig * 31u + dstep_mask(st);
        sig = sig * 31u + st->lvl[0] + st->lvl[1] * 7u + st->lvl[2] * 49u + st->lvl[3] * 343u;
        sig = sig * 31u + st->rat[0] + st->rat[1] * 7u + st->rat[2] * 49u + st->rat[3] * 343u;
    }
    if (!ui.force && sig == gsig)
        return;
    gsig = sig;
    cv_begin(240, H_GRAPH, C_BLACK);
    cv_text(12, 1, &FONT_S, tt, C_HI);                  /* the groove, on top (Jim N3) */
    if (!lnp_drum_grv()) {                              /* (2.3, UX D2: OFF, KEYS: no empty grid, what to do) */
        lnp_grv_none(12, 40, lnp_drum_ix());
        cv_blit(0, Y_GRAPH);
        return;
    }
    {                                                   /* (0.9) the page shown of the LEN's, REC */
        char pg[8];
        fmt_int(pg, (int32_t)bank + 1);
        str_cpy(pg + str_len(pg), "/", 2);
        fmt_int(pg + str_len(pg), (int32_t)(len + 15u) / 16);
        cv_text(238 - text_w(&FONT_S, pg), 1, &FONT_S, pg, C_HI);
        if (lnp_drec)
            cv_text(238 - text_w(&FONT_S, pg) - 34, 1, &FONT_S, "REC", RGB(255, 70, 70));
    }
    for (i = 0; i < DRUM_LANES; i++) {
        int32_t y = (int32_t)i * lp + 20;
        cv_rect(2, y, 6, ch, pad_lit[i] ? C_WHITE : i == drum_lane ? TE_COL[3] : TE_G2);
        for (j = 0; j < 16u; j++) {
            uint32_t p = bank * 16u + j;
            const dstep_t *st = &TDRUM->dstep[p < NSTEP ? p : 0];
            uint16_t c;
            if (p >= len)
                continue;
            c = dstep_has(st, i) ? lvl_col(dstep_lvl(st, i)) : i == drum_lane ? TE_G2 : TE_G1;
            if (song.playing && p == TDRUM->seq_idx && c == TE_G1)
                c = TE_G2;
            cv_rect(12 + (int32_t)j * 14, y, 12, ch, c);
            if (dstep_has(st, i) && dstep_rat(st, i)) {
                uint32_t r;
                for (r = 0; r < dstep_rat(st, i); r++)
                    cv_rect(13 + (int32_t)j * 14 + (int32_t)r * 3, y + 1, 2, 1, C_BLACK);
            }
            if (p == drum_cursor && i == drum_lane) {
                cv_rect(11 + (int32_t)j * 14, y - 1, 14, 1, C_WHITE);
                cv_rect(11 + (int32_t)j * 14, y + ch, 14, 1, C_WHITE);
            }
        }
    }
    if (ui.sheet) {                                     /* OCT+ held: the hit's sheet, a strip at the bottom */
        const dstep_t *st = &TDRUM->dstep[drum_cursor];
        char r[4], nu[8];
        const char *val[6] = {r, nu, FILL_N[step_fill(TDRUM, drum_cursor) % 3u], "", "", ""};
        int8_t m = TDRUM->micro[drum_cursor];
        str_cpy(r, dstep_has(st, drum_lane) ? "x1" : "--", 4);
        if (dstep_has(st, drum_lane))
            r[1] = (char)('1' + dstep_rat(st, drum_lane));
        fmt_int(nu, m);
        if (m > 0) { nu[0] = '+'; fmt_int(nu + 1, m); }
        sheet_bar(H_GRAPH - 24, DSHEET_N, val, ui.sheet - 1u, TE_DIM[3]);
    }
    cv_blit(0, Y_GRAPH);
}
/* (UX 24-Dec) KIT, DRUM and a user's kit: a row of round knobs over the 16 drums. KNOB 4 with no gauge is what SAVE does,
 * a key: filled when there is something to do. A drum's or a kit's name (DRUM, FROM) whole, in a frame */
UI_SMALL static void lnp_dk_col(uint32_t c, const char *nm, const char *val, int32_t ratio)
{
    static uint32_t was[4], big;
    uint32_t h = str_hash(str_hash(drum_page * 31u + (uint32_t)ratio, nm), val), i;
    int lit = ui.hot_t && ui.hot_col == c, kit = nm[0] == 'K';
    char s[10];
    if (c == (ui.hot_col & 3u) && (ui.force || big != h)) {
        big = h;
        lnp_big_row(nm, kit ? lnp_kit_nm(drum_kit()) : val, TE_COL[c]);
    }
    h += (uint32_t)lit * 7919u;
    if (!ui.force && was[c] == h)
        return;
    was[c] = h;
    str_cpy(s, val[0] ? val : "--", sizeof s);
    for (i = 0; kit && s[i]; i++)                        /* (11/21: its place alone, 11) */
        if (s[i] == '/')
            s[i] = 0;
    if ((nm[0] && nm[1] == 'R') || (c == 3u && ratio < 0))          /* DRUM, FROM; what SAVE does */
        lit |= c == 3u && val[0], ratio = -2;
    cv_begin(60, 62, C_BLACK);
    if (nm[0])
        lnp_round(ratio, val[0] ? TE_COL[c] : C_LINE, s, nm, lit, 1);
    cv_blit((int32_t)c * 60, 64);
}
/* their section: what kit it is, what there is to know of it on the right */
UI_SMALL static void lnp_dk_head(const char *l, const char *r, uint16_t lc, uint16_t rc)
{
    cv_begin(240, 14, C_BLACK);
    cv_text(4, -1, &FONT_S, l, lc);
    cv_text(236 - (int32_t)text_w(&FONT_S, r), -1, &FONT_S, r, rc);
    cv_rect(3, 13, 234, 1, lc);
    cv_blit(0, 50);
}
/* and under the knobs the 16 drums, 15 px a row (sel: the one on KNOB 1, 16 none; m: marked, in mc), a line of text */
UI_SMALL static void lnp_dk_pads(uint32_t sel, uint32_t m, uint16_t mc, const char *s, uint16_t sc)
{
    uint32_t i;
    cv_begin(240, 76, C_BLACK);
    for (i = 0; i < DRUM_LANES; i++) {
        int32_t x = 2 + (int32_t)(i % 4u) * 60, y = (int32_t)(i / 4u) * 15;
        int on = i == sel || pad_lit[i];
        cv_rect(x, y, 56, 14, pad_lit[i] ? TE_COL[3] : on ? C_AMB : TE_G1);
        if (m >> i & 1u)
            cv_rect(x + 2, y + 5, 4, 4, on ? C_BLACK : mc);
        te_text_c(x + 28, y - 1, LANE_SHORT[i], on ? C_BLACK : TE_G3);
    }
    cv_text(120 - (int32_t)text_w(&FONT_S, s) / 2, 60, &FONT_S, s, sc);
    cv_blit(0, 126);
}
UI_SMALL static void drum_std_pads(void)
{
    static uint32_t psig;
    uint32_t i, m = 0, sig = drum_page * 7u + drum_lane * 977u + drum_kit() * 131u;
    if (!drum_page) {
        drum_std_grid();
        return;
    }
    char tt[32], tb[4 + LNP_KNM], hb[32];
    const char *tg = lnp_kit_tag(tb, sizeof tb), *hi = drum_page == 1u ? lnp_kit_hint(hb, sizeof hb) : "";
    for (i = 0; i < DRUM_LANES; i++)
        sig = sig * 5u + (uint32_t)(drum_tune[i] + 8) * 9u + (uint32_t)(drum_dec[i] + 4) + (pad_lit[i] != 0) * 3u;
    lnp_drum_title(tt);
    for (i = 0; tt[i]; i++)
        sig = sig * 31u + (uint8_t)tt[i];
    for (i = 0; tg[i]; i++)
        sig = sig * 31u + (uint8_t)tg[i];
    for (i = 0; hi[i]; i++)
        sig = sig * 31u + (uint8_t)hi[i];
    if (!ui.force && sig == psig)
        return;
    psig = sig;
    for (i = 0; i < DRUM_LANES && drum_page == 2u; i++)  /* (UX K2: TUNE or DECAY moved, marked) */
        m |= (uint32_t)(drum_tune[i] || drum_dec[i]) << i;
    lnp_dk_head(tt, tg, C_AMB, tg[0] == 'T' ? TE_COL[3] : C_HI);   /* (2.3, UX K1 / K2: the kit by its name, whole; Jim:
                                                          * TUNED, this kit's TUNE / DECAY kept, lnp_dtw.c) */
    lnp_dk_pads(drum_page == 2u ? drum_lane : DRUM_LANES, m, TE_COL[3], drum_page == 2u ? "TUNE, DECAY: THIS BANK" : hi,
                C_GRAY);                                 /* (2.5, UX: on KIT what SAVE does with it) */
}

/* ui_draw: the stage screen (lnp_stage.c) up, or just left */
UI_SMALL static int lnp_on_draw(void)
{
    lnp_panel_tick();                                    /* (2.7) */
#if BOARD_SMK37
    if (LNP_CTL_ON()) {                                  /* (2.0) the SMK-37 as a controller */
        lnp_ctl_draw();
        ui_timers();
        ui.force = 0;
        return 1;
    }
#endif
    if (lnp_gd && !lnp_show) {                           /* (1.0) the GUIDE (lnp_stage.c) */
        lnp_gd_draw();
        ui_timers();
        ui.force = 0;
        return 1;
    }
    if (lnp_kq) {                                        /* (2.5) a kit's question (lnp_kit.c) */
        lnp_kq_draw();
        ui_timers();
        ui.force = 0;
        return 1;
    }
    if (lnp_kq_was) {                                    /* back from it */
        lnp_kq_was = 0, lnp_stage_last = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.force = 1;
    }
    if (lnp_stage) {
        if (!lnp_stage_last)
            lcd_fill(0, 0, 240, 240, C_BLACK);
        lnp_stage_last = 1;
        lnp_stage_draw();
        ui_timers();
        ui.force = 0;
        return 1;
    }
    if (lnp_stage_last) {                               /* back from it */
        lnp_stage_last = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        ui.force = 1;
    }
    return 0;
}

/* --------------------------------------------------------------- ui_menu.c --- */
#if LNP_SEQ_UI                                           /* (1.0: no menu in LIVEnPERF, ui_menu.c) */
/* draw_menu (Jim N5): the pages' own header and footer ("SETUP 2/5"), not the menu's; 1: so */
UI_SMALL static uint32_t lnp_on_menu_draw(uint32_t sec)
{
    uint32_t std = !LNP_SEQ_UI && ui.menu != 2u;
if (std) {
    str_cpy(lnp_menu_ti, "SETUP ", sizeof lnp_menu_ti);
    fmt_int(lnp_menu_ti + str_len(lnp_menu_ti), (int32_t)sec + 1);
    str_cpy(lnp_menu_ti + str_len(lnp_menu_ti), "/", 2);
    fmt_int(lnp_menu_ti + str_len(lnp_menu_ti), MS_COUNT);
    draw_head();
    draw_foot();
}
    return std;
}
UI_SMALL static void lnp_text_hugelton(int32_t y)  /* ABOUT: an ASCII font, the U-umlaut's dots drawn over the U */
{
    int32_t ux = cv_text(4, y, &FONT_S, "H", C_HI);
    cv_text(4, y, &FONT_S, "HUGELTON INSTRUMENTS", C_HI);
    cv_rect(ux + 2, y, 2, 2, C_HI), cv_rect(ux + 5, y, 2, 2, C_HI);
}
/* a menu row (N5): the value at the right, on the label's line; what goes with it under the label (the x it starts at) */
UI_SMALL static int32_t lnp_menu_value(int32_t y, int32_t xv, const char *v, uint16_t vc, int cur)
{
    uint16_t c = cur && vc == C_HI ? C_WHITE : vc;
    int32_t room = 236 - (xv + 8);
    const char *a = v[0] ? v : "SAVE OPENS";
    if (!v[0])
        c = cur ? C_WHITE : C_DIM;
    if (text_w(&FONT_L, a) <= room)
        cv_text(236 - text_w(&FONT_L, a), y + 2, &FONT_L, a, c);
    else if (text_w(&FONT_S, a) <= room)
        cv_text(236 - text_w(&FONT_S, a), y + 2, &FONT_S, a, c);
    else
        cv_text(236 - text_w(&FONT_S, a), y + 18, &FONT_S, a, c);
    return 14 - 8;                          /* (the swatches and the notes: under the label) */

}
#endif

/* ------------------------------------------------------------- ui_studio.c --- */
/* TRACKS' header: the scene, in its colour; no sections */
static int lnp_dirty(void);
UI_SMALL static void lnp_on_tracks_head(uint32_t *head, int32_t sect)
{
    static uint8_t dw;
    char tb[12];
    uint16_t tc = LNP_SEQ_UI ? 0u : lnp_trk_label(NTRK, tb, 0);
    uint32_t h0;
    int d = !LNP_SEQ_UI && tc && lnp_dirty();
    if (d != dw)
        dw = (uint8_t)d, *head = 0;                      /* (the mark on or off: the header drawn again) */
    h0 = *head;
    te_header(tc ? tb : "tracks", tc ? tc : TE_G3, head, LNP_SEQ_UI ? sect : -1);
    if (d && (ui.force || *head != h0)) {                /* (2.0, QA QW-V20-E27: MIX's unsaved mark, red, left of its */
        cv_begin(5, 5, RGB(255, 60, 60));                /* title, as the other pages' beside the battery) */
        cv_blit(240 - text_w(&FONT_S, tb) - 15, 7);
    }
}
/* TRACKS' knobs: KNOB 1 the scene's sound, 3 the swing */
UI_SMALL static void lnp_on_tracks_vals(const track_t *t, char (*v)[8], int32_t *ratio)
{
    char e[16];
    if (LNP_SEQ_UI)
        return;
    str_cpy(v[2], v[0], 8);
    if (is_drum(t))
        str_cpy(v[0], lnp_kit_nm(drum_kit()), 8);
    else if (!lnp_trk_label(song.sel, v[0], e))
        trk_short_name(song.sel, v[0]);
    lnp_fitn(v[0], 6);
    ratio[2] = ratio[0];
    ratio[0] = 500;
}
/* the drums' pages, first: never the GRID without it (LNP_DGRID); HOME a level up (GRID: GROOVES), as on every page */
UI_SMALL static int lnp_on_drum_input(uint32_t home)
{
    uint32_t k;
    int32_t s;
    if (!LNP_DGRID && !drum_page)
        drum_page = 1;
    if (home == 1u && !LNP_SEQ_UI && song.sel == TRK_DRUM) {
        lnp_home_tap();
        return 1;
    }
    if (lnp_kin())
        lnp_kit_input();                                 /* (2.5: a user's kit: its knobs; the rest as the drums') */
    if (!LNP_SEQ_UI && drum_page == 2u && (s = panel_enc(EN_K4)) != 0) {   /* (2.3, UX K4: DRUM's KNOB 4 the action */
        lnp_drst = (uint8_t)clamp((int32_t)lnp_drst + s, 0, 2);   /* none, RESET, RESET ALL; not LEVEL. 2.3, QA MU-04:
                                                          * no wrap, RESET ALL never a detent left of none) */
        ui.arm = 0;
        ui.force = 1;
    }
    if (!LNP_SEQ_UI && LNP_DGRID && !drum_page && !lnp_drum_grv())   /* (2.3, UX D2: OFF, KEYS: no grid to edit; its */
        for (k = 0; k < 4u; k++)                         /* knobs nothing, the drums' others as ever) */
            if (panel_enc(EN_K1 + k))
                ui_message(lnp_drum_ix() ? "KEYS: NO GROOVE PLAYS" : "DRUMS OFF");
    return 0;
}
/* (0.9, Jim 2026-12-08) GRID: OCT+ tapped turns the LEN round, 1 to 4 pages of 16 (1, 2, 3, 4, 1). A shorter LEN
 * hides the pages after it, nothing cleared: longer again, they come back as they were (an empty one is silence) */
UI_SMALL static void lnp_grid_len(void)
{
    track_t *t = TDRUM;
    uint32_t len = trk_len(t), nl = len >= NSTEP ? 16u : (len / 16u + 1u) * 16u;
    char m[16];
    t->p[P_SLEN] = (int16_t)nl;
    if (drum_cursor >= nl)
        drum_cursor = (uint8_t)(drum_cursor % 16u);
    sync_reload = 1;
    str_cpy(m, "LEN ", sizeof m);
    fmt_int(m + 4, (int32_t)nl / 16);
    str_cpy(m + str_len(m), nl > 16u ? " PAGES" : " PAGE", 8);
    ui_message(m);
    ui.force = 1;
}
/* (0.9) the GRID shown (no menu, no stage): REC records the drums there */
UI_SMALL static int lnp_grid_shown(void)
{
    return LNP_DGRID && !LNP_SEQ_UI && on_drum_page() && !drum_page && song.sel == TRK_DRUM && !ui.menu && !lnp_stage &&
           !lnp_show && lnp_drum_grv();                  /* (2.3: OFF, KEYS: no grid, nothing recorded into it) */
}
UI_SMALL static void lnp_drum_leave(void)          /* off the drums: SLOOP's HOME; LIVEnPERF, that track's sound */
{
    if (LNP_SEQ_UI)
        go_home();
    else
        open_family(FAM_EDIT);
}

/* ------------------------------------------------------------- ui_layers.c --- */
/* (1.0.1, Jim 2026-12-10) TAP: a tap at ms now (the press's, not the UI frame's), by the song's figure (lnp_tapu). A
 * burst (taps less than 2 s apart): a line fitted to its last 16 taps (least squares) gives the tempo from its 3rd tap
 * (BPM in beats, 40-240) and the phase: its first tap the 1, each tap a figure on, the line's own time for it (an
 * uneven tap weighs little). A tap off the line by more than 30 %: the line again from the last two; two in a row off
 * by 15 % the same way, from the last three (the count goes on). A tap or two: the pulse onto the nearest figure, the 1 where it was; stopped with no clock, nothing. Three
 * stopped: the background clock starts (lnp_seq.c lnp_tap_apply). An external clock rules the tempo (RF-07) */
static uint32_t lnp_tp_t[16], lnp_tp_j, lnp_tap_t = 0x80000000u;   /* (lnp_tap_t: the last, REC's flash in Show) */
static uint8_t lnp_tp_n, lnp_tp_dv;
UI_SMALL static void lnp_tap(uint32_t now)
{
    uint32_t n = lnp_tp_n, j = lnp_tp_j, i, t0, x, y, sx = 0, sy = 0, sxx = 0, sxy = 0, u = lnp_tapu ? lnp_tapu : 4u,
             uu = u * (BEAT_U / 4u), tpb = 2u * lnp_bar_e / u, run = song.playing || lnp_bg, p;
    int32_t num, den, b16, a16, d;
    if (mclk_on()) {
        ui_message("EXT CLOCK");
        return;
    }
    lnp_tap_t = fm1_ms;
    if (n && now - lnp_tp_t[j & 15u] > 2000u)
        n = 0;                                          /* a pause: a new burst */
    if (n >= 2u) {
        uint32_t iv = now - lnp_tp_t[j & 15u], m = (lnp_tp_t[j & 15u] - lnp_tp_t[(j + 1u - n) & 15u]) / (n - 1u),
                 dv = iv * 100u > m * 115u ? 1u : iv * 100u < m * 85u ? 2u : 0u;
        if (iv * 10u > m * 13u || iv * 10u < m * 7u)
            n = 1;                                      /* off the line: again from the last two */
        else if (dv && dv == lnp_tp_dv && n > 2u)
            n = 2;                                      /* (two in a row off by 15 % the same way: a new tempo, the
                                                         * line from the last three) */
        lnp_tp_dv = (uint8_t)dv;
    }
    j = n ? j + 1u : 0u;
    lnp_tp_t[j & 15u] = now;
    n = n < 16u ? n + 1u : 16u;
    lnp_tp_n = (uint8_t)n, lnp_tp_j = j;
    lnp_tpu = uu;
    if (n < 3u) {
        if (run)
            lnp_tpq = 1;
        return;
    }
    t0 = lnp_tp_t[(j + 1u - n) & 15u];
    for (i = 0; i < n; i++) {
        x = i, y = lnp_tp_t[(j + 1u - n + i) & 15u] - t0;
        sx += x, sy += y, sxx += x * x, sxy += x * y;
    }
    num = (int32_t)(n * sxy) - (int32_t)(sx * sy);
    den = (int32_t)(n * sxx) - (int32_t)(sx * sx);
    b16 = num * 16 / den;                               /* (ms x 16 a figure) */
    if (b16 <= 0)
        return;
    a16 = ((int32_t)sy * 16 - b16 * (int32_t)sx) / (int32_t)n;   /* (the line at the series' first tap) */
    song.g[G_BPM] = (int16_t)clamp((int32_t)((240000u * u + (uint32_t)b16 / 2u) / (uint32_t)b16), 40, 240);
    lnp_bpm_mom = song.g[G_BPM];                        /* (2.0, E28: momentary until SAVE) */
    ui.bpm_t = 40;
    d = (int32_t)(now - t0) * 16 - a16;
    p = (j + 1u - n) * 1024u + (uint32_t)(d > 0 ? d : 0) * 1024u / (uint32_t)b16;   /* (figures since the 1, x 1024) */
    p %= (tpb ? tpb : 4u) * 1024u;
    lnp_tph = (p >> 10) * uu + (p & 1023u) * (uu >> 10);
    lnp_tpq = (uint8_t)(run ? 2u : 3u);
}
UI_SMALL static uint32_t lnp_press_ms(void)          /* a button's press, its ms (the input's scan, not the frame) */
{
    return fm1_ms - fm1_press_ms < 200u ? fm1_press_ms : fm1_ms;
}
UI_SMALL static int lnp_on_tap_tempo(void)          /* (SLOOP's tap_tempo: LIVEnPERF's, above) */
{
    lnp_tap(lnp_press_ms());
    return 1;
}

/* -------------------------------------------------------------- ui_input.c --- */
/* TRACKS' knobs: KNOB 1 the scene's sound on the track, 3 the swing (KNOB 3, the pattern's length, is out) */
UI_SMALL static int lnp_on_tracks_knob(uint32_t *slot, int32_t steps)
{
    if (LNP_SEQ_UI)
        return 0;
    if (lnp_mix_knob(*slot, steps))
        return 1;                                       /* (2.0: MIX, a row per sound + DRUMS; lnp_play.c) */
    if (*slot == 0u) {
        lnp_trk_snd(steps);
        return 1;
    }
    if (*slot == 2u)
        *slot = 0;
    return 0;
}
/* edit_param: KNOB 4 is ACTION, SAVE runs it (lnp_pages.c); its pages' knobs */
UI_SMALL static int lnp_on_edit_param(const page_t *pg, uint32_t slot, int32_t steps)
{
    if (lnp_panel_range(pg, slot, steps))                /* (2.7) */
        return 1;
    if (!LNP_SEQ_UI && lnp_act_knob(slot, steps))
        return 1;
    if (!LNP_SEQ_UI && pg->fam == FAM_GLO && pg->graph == GR_NONE && steps &&
        (pg->id[slot] == G_CLOCK || (BOARD_SMK37 && pg->id[slot] == G_SYNC))) {   /* (2.3, UX's GLO review 4.8 / 4.9) */
        if (pg->id[slot] == G_CLOCK)                     /* CLICK: OFF / ON (REC sounded only with SLOOP's recording, */
            song.g[G_CLOCK] = (int16_t)(steps > 0 ? 2 : 0);   /* off since 1.0: it was OFF) */
        else                                             /* SYNC on the SMK-37: INT / USB (its jack is MIDI OUT only, */
            song.g[G_SYNC] = (int16_t)clamp(song.g[G_SYNC] + (steps > 0 ? 1 : -1), 0, 1);   /* felucca.c FELUCCA_UART:
                                                         * TRS never heard) */
        return 1;
    }
    if (LNP_PAGE(pg)) {                                 /* (never a STEP or TRACKS page) */
        lnp_knob(pg->graph, slot, steps);
        return 1;
    }
    return 0;
}
/* a layer button tapped: SEQ is the rhythm (GROOVES, then the drum GRID); EDIT / GLO walk the set on the stage screen */
UI_SMALL static int lnp_on_layer_tap(uint32_t layer)
{
    if (!LNP_SEQ_UI && layer == LY_STEP) {
        lnp_seq_tap();
        ui.force = 1;
        return 1;
    }
    if (!LNP_SEQ_UI && layer == LY_ERASE && on_drum_page()) {   /* (2.0, the contract's 3, QA QF-50: EDIT on the
                                                         * drums' pages, the chosen sound's; the drums' KIT, DRUM by SELECT) */
        lnp_drums_back();
        open_family(FAM_EDIT);
        return 1;
    }
    return lnp_stage && lnp_stage_tap(layer);
}
UI_SMALL static void lnp_on_drum_open(void)        /* EDIT on the drums: their KIT (review R2-1: from STAGE too) */
{
    if (LNP_SEQ_UI)
        return;
    drum_page = 1;
    lnp_from_stg |= lnp_stage;
    lnp_stage = 0;
}
/* (ui_input) a button or a key pressed (2.0, QA NV-09, the manual: "anything else cancels it"): a question armed is
 * not asked any more (lnp_arm_poll), as a knob turned (panel_enc); SAVE, its answer, not. LIBRARY's (SEND TO's)
 * question too */
UI_SMALL static void lnp_on_touch(uint32_t pressed, uint32_t notes)
{
    uint32_t b;
    lnp_touched |= 0x80u;                                /* (2.1, QA N21-01: SAVE too, lnp_bw_poll) */
    for (b = 0; pressed >> b; b++)                       /* (2.1, QA S21-10: NOT SAVED's question, any control but the */
        if ((pressed >> b) & 1u)                         /* one that asked is a no; SAVE too) */
            lnp_nsv_touch(LNP_NS_BTN(b));
    for (b = 0; lnp_tch_pad && notes >> b; b++)
        if ((notes >> b) & 1u)
            lnp_nsv_touch((lnp_tch_bnk >> b) & 1u ? LNP_NS_PAD(b) : LNP_NS_PADX(b));   /* (2.2, S21-15: a pad that asks
                                                         * for no bank is a no to the cue's question too) */
    if (notes && !lnp_tch_pad)
        lnp_nsv_touch(LNP_NS_KEYS);
    if (!(pressed & ~(1u << panel.btn[B_SAVE])) && !notes)
        return;
    lnp_turned = 1;
    if (lnp_lconf)
        lnp_lconf = 0, ui.force = 1;
}
/* ui_input, first: HOME held 3 s (rehearsal <-> Show), RF-11's question (unsaved changes before Show), Show's controls */
UI_SMALL static int lnp_on_ui_input(uint32_t pressed, uint32_t home)
{
#if BOARD_SMK37
    if (LNP_CTL_ON()) {                                  /* (2.0) the SMK-37 as a controller: its own (lnp_ctl.c) */
        lnp_ctl_input();
        return 1;
    }
#endif
    if (lnp_gd_eat) {                                    /* (1.0) the GUIDE left with HOME + SAVE: HOME's release eaten
                                                          * (1.2.3: SAVE's too) */
        lnp_gd_eat = (uint8_t)((fm1_in.buttons & (1u << panel.btn[B_HOME] | 1u << panel.btn[B_SAVE])) != 0u);
        return 1;
    }
    if (lnp_gd && !lnp_show) {
        kb_grid = 0;
        lnp_gd_input(pressed, home);
        return 1;
    }
    if (lnp_home_poll())
        return 1;
    if (lnp_kq) {                                        /* (2.5: a kit's question, over RF-11's too) */
        kb_grid = 0;
        lnp_kq_input(pressed, home);
        return 1;
    }
    if (lnp_ask) {
        kb_grid = 0;
        lnp_ask_input(pressed, home);
        return 1;
    }
    if (lnp_show) {
        kb_grid = 0;
        lnp_show_input(pressed, home);
        return 1;
    }
    lnp_lvl_wheel();                                     /* rehearsal: PRESETS walks the tree's levels (lnp_stage.c) */
    if (!LNP_SEQ_UI && on_drum_page() &&
        (pressed & (1u << panel.btn[B_ENV] | 1u << panel.btn[B_LFO]))) {
        lnp_drums_back();                                /* (2.0, the contract's 3, QA QF-50: ENV, LFO always the chosen */
        open_family(pressed & 1u << panel.btn[B_ENV] ? FAM_ENV : FAM_LFO);   /* sound's, from the drums' pages too;
                                                         * EDIT: lnp_on_layer_tap) */
        return 1;
    }
    return 0;
}
UI_SMALL static int lnp_on_menu_home(uint32_t home) /* the menu: HOME a level up, ABOUT -> the menu -> SETUP */
{
    if (LNP_SEQ_UI || home != BT_TAP)
        return 0;
    if (ui.menu == 2)
        ui.menu = 1, ui.force = 1;
    else
        menu_close();
    return 1;
}
/* REC is the tap tempo (no recording, no clear hold), a beat for the transport too (phase 8); REC and SAVE eaten */
UI_SMALL static uint32_t lnp_on_rec_tap(uint32_t pressed)
{
    if (pressed & (1u << panel.btn[B_REC])) {
        if (lnp_grid_shown()) {                          /* (0.9, Jim) GRID: REC records the drums, PLAY and play */
            lnp_drec = lnp_drec ? 0u : (uint8_t)(1u << TRK_DRUM);
            ui_message(!lnp_drec ? "REC OFF" : song.playing ? "REC: PLAY THE KIT" : "REC ON: PRESS PLAY");
            ui.force = 1;
        } else if (!ui.home && !ui.menu && !lnp_stage && !lnp_show && cur_page()->graph == GR_LPAT && !is_drum(TSEL) &&
                   song.sel < NPART) {
            lnp_knob_pat(0u, arp_prec ? -1 : 1);         /* (0.9) ARP PAT: REC as KNOB 1 */
            ui.force = 1;
        } else {
            lnp_tap(lnp_press_ms());
        }
    }
    (void)holds_input;
    return pressed & ~((1u << panel.btn[B_REC]) | (1u << panel.btn[B_SAVE]));
}
/* HOME tapped: a level up (lnp_stage.c); with SLOOP's interface, HOME closes the stage screen and opens it from the
 * SAVE pages of LIVEnPERF (1: done) */
UI_SMALL static int lnp_on_home_tap(void)
{
    if (!LNP_SEQ_UI) {
        lnp_home_tap();
        return 1;
    }
    if (lnp_stage) {
        lnp_stage = 0;
        ui.force = 1;
        return 1;
    }
    if (!ui.home && LNP_PAGE(cur_page()) && cur_fam() == FAM_SAVE) {
        lnp_stage = 1;
        ui.force = 1;
        return 1;
    }
    return 0;
}
UI_SMALL static int lnp_on_oct(uint32_t b)          /* recording PAT: OCT- a rest, OCT+ a tie */
{
    if (LNP_SEQ_UI || !arp_prec)
        return 0;
    if (!arp_pat_ev(b == B_OCTDN ? 0xC0u : 0x80u))
        ui_message("PAT FULL: UNDO / CLEAR");
    return 1;
}
/* (2.0, Jim 2026-12-17: no T1 / T2 / T3) ALGORITHM: on STAGE (and Show) the tempo (SELECT the sounds, ui_input.c).
 * (2.0.1, Jim 2026-12-18: off STAGE it changed the song's sound under the page, turned by mistake while walking the
 * menus) elsewhere KNOB 1's, the blue knob (the SMK's K5): its steps handed to KNOB 1 (lnp_on_enc), the page's first
 * value, as KNOB 1 itself; the drums' pages and GROOVE too (was the tempo); not where KNOB 1 picks the song's sound or
 * kit, nor on 2.1's three lists (QA N21-11), nor on GLO's two maps (2.2, QA N21-13). Never SLOOP's track */
UI_SMALL static int lnp_on_algo(int32_t s)
{
    if (LNP_SEQ_UI)
        return 0;
    if (lnp_stage) {
        lnp_tempo_step(accel(EN_ALGO, s, 200));
        return 1;
    }
    if (lnp_in_glo()) {                                /* (2.3, Jim on the Elite, UX's GLO review 5.1 A: in GLO the
                                                          * left wheels only walk its pages, as PRESETS; a global
                                                          * setting changes only by the knob under its column) */
        lnp_page_step(s);
        return 1;
    }
    if (!ui.menu) {                                      /* (2.0.1, coordinator on QA AMP-01: where KNOB 1 picks the
                                                         * song's sound or kit, nothing: SOUNDS, LAYER / PARTS, MIX, KIT) */
        const page_t *pg = cur_page();
        if (on_drum_page() ? lnp_drum_sib_at() == 2u
                           : ui.home || pg->scope == SC_TRK || pg->graph == GR_LSND || pg->graph == GR_LSCN ||
                                 pg->graph == GR_LSCNL)
            return 1;
        if (pg->graph == GR_LPED || pg->graph == GR_LRMT)
            return 1;                                    /* (2.2, QA N21-13: GLO's PEDAL MAP and REMOTE MAP, lists of
                                                          * rows as the three below: nothing either) */
        if (!lnp_stage && !lnp_show && pg->fam == FAM_SAVE && lnp_level(pg) == 1u)
            return 1;                                    /* (2.1, QA N21-11: the three lists, PRESETS, BANKS, BANK LIST,
                                                          * PUT IN BANK's places and ADD's picker too: nothing. Their rows
                                                          * have KNOB 1 and the presets' wheel; PRESETS' row is the preset
                                                          * heard, PUT IN BANK's the place written: AMP-01's rule, and
                                                          * 2.0.1's ALL SOUNDS, where ALGORITHM did nothing) */
    }
    fm1_irq_off();
    lnp_rmt_steps(EN_K1, s);
    fm1_irq_on();
    return 1;
}
UI_SMALL static int lnp_on_knob(uint32_t k, int32_t s)   /* on STAGE, the performance knobs (not the page under it) */
{
    if (LNP_SEQ_UI)
        return 0;
    if (lnp_pon_on()) {                                  /* (1.4.1) PUT ON: KNOB 1 the track; the others nothing */
        if (k == 0u && s)
            lnp_pon_knob(s);
        return 1;
    }
    if (!lnp_stage && !ui.home && cur_page()->graph == GR_BROWSE) {   /* (1.4.1) BROWSE: KNOB 1 the rows, 2 TYPE, 3 the
                                                         * engine, 4 the action (lnp_pages.c) */
        lnp_brw_knob(k, s);
        return 1;
    }
    if (!lnp_stage)
        return 0;
    lnp_stage_knob(k, s);
    return 1;
}

/* ----------------------------------------------------------------- drums --- */

