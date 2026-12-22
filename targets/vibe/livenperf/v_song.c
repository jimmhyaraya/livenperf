/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: the native SETLIST, SONGS and SONG (UX Expert's n-setlist-1x.png, n-allsongs-1x.png, n-song-1x.png,
 * approved by Jim 2026-12-16). The level's pages as tabs (their own names), the rows with each song's colour, the four
 * knobs as the unit's; a touch on a row picks it as KNOB 1 does. Read from the core (lnp_set, lnp_name, lnp_song_col,
 * lnp_in_set, lnp_at); nothing of it changed. */

static void vg_rows(void), vg_knobs(void);
/* (QA SCR-4) the song's MIX page (SLOOP's TRACKS, the level's 5th): drawn as the core has it (lnp_on_tracks_draw) */
static int vl_mix(void) { return !LNP_SEQ_UI && lnp_cur != LNP_NONE && cur_page()->graph == GR_TRK && vg_col[0].ok; }
static const char *vl_title(uint32_t o)           /* a tab's name: the core's (MIX: the core calls TRACKS so) */
{
#if LNP_V21                                        /* (2.1, Jim: PRESETS, BANKS, BANK LIST; the bank's PLACES .. MIX) */
    switch (PAGES[o].graph) {
    case GR_BROWSE: return "ALL PRESETS";
    case GR_LLIB: return "BANKS";
    case GR_LSET: return "BANK ORDER";
    case GR_LSND: return "BANK PRESETS";
    case GR_LSONG: return "BANK";
    case GR_LSCN2: return "DRUMS";
    case GR_LSCNL: return "LAYER";
    default: break;
    }
#endif
    return PAGES[o].graph == GR_TRK ? "MIX" : PAGES[o].title;
}
static uint32_t vl_lv(const page_t *p) { return p->graph == GR_TRK && p->fam == FAM_TRK ? 2u : lnp_level(p); }
static int vl_on(void)
{
    const page_t *pg = cur_page();
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && pg->fam == FAM_SAVE &&
           (pg->graph == GR_LSET || pg->graph == GR_LLIB || pg->graph == GR_LSONG ||
            ((pg->graph == GR_LSCN2 || pg->graph == GR_LSCNL) && vg_col[0].ok)) ||
           (!lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && vl_mix());   /* (QA SCR-4) MIX */
}
static const vs_key VL_K[6] = {{"GLO", 0, VA_GLO}, {0, 0, VA_NONE}, {0, 0, VA_NONE},
                               {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VL_SONG_K[6] = {{"GLO", 0, VA_GLO}, {"TAP", 0, VA_TAP}, {0, 0, VA_NONE},
                                    {0, 0, VA_NONE}, {VT("<SONG", "<BANK"), 0, VA_PREV}, {VT("SONG>", "BANK>"), 0, VA_NEXT}};
static const vs_key VL_LIB_K[6] = {{"GLO", 0, VA_GLO}, {"NAME", 0, VA_NAME}, {0, 0, VA_NONE},
                                   {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};   /* (2.1, UX: BANKS) */
static const vs_key *vl_keys(void)
{
    uint32_t g = cur_page()->graph;
    if (LNP_V21 && g == GR_LLIB)
        return VL_LIB_K;
    return g == GR_LSONG || g == GR_TRK ? VL_SONG_K : VL_K;
}

#define VL_MAXT 6u
static uint8_t vl_tab[VL_MAXT];
static uint32_t vl_nt, vl_ct;
static void vl_tabs(void)                          /* the level's pages, as SELECT walks them (lnp_page_walk) */
{
    const page_t *pg = cur_page();
    uint32_t i, lv = vl_lv(pg);
    vl_nt = vl_ct = 0;
    for (i = 0; i < NPAGES && vl_nt < VL_MAXT; i++) {
        uint32_t o = i, mx = PAGES[o].fam == FAM_TRK && PAGES[o].graph == GR_TRK && !LNP_SEQ_UI;
        if ((PAGES[o].fam != FAM_SAVE && !mx) || (PAGES[o].scope == SC_SONG && !mx) || PAGES[o].scope == SC_DRUM ||
            (o != ui.page && !page_shown(&PAGES[o])) || vl_lv(&PAGES[o]) != lv)
            continue;
        if (o == ui.page)
            vl_ct = vl_nt;
        vl_tab[vl_nt++] = (uint8_t)o;
    }
}
static void vl_head(void)
{
    char b[24];
    const page_t *pg = cur_page();
    int at = lnp_at(lnp_cur, lnp_spos), w;
    vs_pick(6, 4, vl_lv(pg), 2);
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    w = vg_text(lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD, lnp_show ? VS_RE : VS_AM, VG_LEFT);
    if (pg->graph == GR_LSONG || pg->graph == GR_LSCN2 || pg->graph == GR_LSCNL || pg->graph == GR_TRK ||
        (LNP_V21 && pg->graph == GR_LLIB)) {       /* (2.1, UX: BANKS says the loaded one, as PRESETS) */
        str_cpy(b, VT("SONG ", "BANK "), sizeof b);
        if (at >= 0) {
            fmt_int(b + 5, at + 1);
            str_cpy(b + str_len(b), "/", 2);
            fmt_int(b + str_len(b), (int32_t)lnp_set.n);
        } else {
            str_cpy(b + 5, "--", 3);
        }
    } else {
        fmt_int(b, (int32_t)lnp_set.n);
        str_cpy(b + str_len(b), lnp_set.n == 1u ? VT(" SONG IN THE SET", " BANK IN THE LIST") : VT(" SONGS IN THE SET", " BANKS IN THE LIST"), 19);
    }
    {
        int bw = vg_text(b, 64 + w + 12, 10, VG_SMALL, VS_MID, VG_LEFT);
        if (LNP_V21 && pg->graph == GR_LLIB && lnp_cur != LNP_NONE) {
            char nm[14];
            lnp_name(lnp_cur, nm);
            vg_text(nm, 64 + w + 12 + bw + 8, 10, VG_BOLD, VS_HI, VG_LEFT);
        }
    }
    fmt_int(b, (int32_t)bpm_div());
    w = vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - w - 46, 14, 6, 10, VS_RE);
    vg_rect(0, 37, 480, 1, VS_SEP);
    vl_tabbar();
}
static void vl_tabbar(void)                        /* the level's pages as tabs (2.1: BROWSE's and SOUNDS' too) */
{
    uint32_t i, x = 10;
    vl_tabs();
    for (i = 0; i < vl_nt; i++) {                  /* the tabs: the pages' own names */
        const char *t = vl_title(vl_tab[i]);
        int tw = vg_text_width(t, VG_BOLD) + 24;
        if (i == vl_ct)
            vg_rect((int)x, 42, tw, 25, VS_AM);
        else
            vg_frame((int)x, 42, tw, 25, 1, VS_SEP);
        vg_text(t, (int)x + tw / 2, 46, VG_BOLD, i == vl_ct ? 0x000000 : VS_MID, VG_CENTER);
        x += (uint32_t)tw + 6u;
    }
    if (v_left_on() && x < 430u)
        v_nth(vl_ct, vl_nt);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static int vl_tab_at(int x)                        /* the tab under x, -1 none (as vl_head lays them) */
{
    uint32_t i;
    int x0 = 10;
    for (i = 0; i < vl_nt; i++) {
        int tw = vg_text_width(vl_title(vl_tab[i]), VG_BOLD) + 24;
        if (x >= x0 && x < x0 + tw)
            return (int)i;
        x0 += tw + 6;
    }
    return -1;
}
static uint32_t vl_col(uint32_t k) { return vs_565(LNP_SCOL[lnp_song_col(k) % 8u]); }
static const char *vl_act(void)
{
    const lnp_acts_t *t = lnp_acts();
    return t ? vt_act(LNP_AN[t->a[lnp_act % t->n] >> 3]) : "";
}

/* ---- SETLIST: four rows, large ---- */
static uint8_t vl_first;
static void vl_set_draw(void)
{
#if LNP_V21 && !LNP_V22                         /* (2.2: four tabs, no room; the tab says it) */
    vg_text("THE ORDER OF BANKS FOR A SHOW", 470, 49, VG_SMALL, VS_DIM, VG_RIGHT);   /* (2.1, UX: BANK LIST's subtitle) */
#endif
    uint32_t r, n = lnp_set.n + 1u;                /* (+ the ADD SONG row) */
    int f = (int)lnp_pos - 1;
    char b[16], nm[14];
    f = f < 0 ? 0 : n > 4u && f > (int)n - 4 ? (int)n - 4 : n <= 4u ? 0 : f;
    vl_first = (uint8_t)f;
    for (r = 0; r < 4u && (uint32_t)f + r < n; r++) {
        uint32_t i = (uint32_t)f + r;
        int y = 72 + (int)r * 36, sel = i == lnp_pos;
        if (sel)
            vg_rect(0, y, 480, 35, VS_AM);
        if (i == lnp_set.n) {
            vg_text("+", 24, y + 4, VG_BIG, sel ? 0x000000 : VS_DIM, VG_LEFT);
            vg_text(VT("ADD SONG", "ADD BANK"), 70, y + 4, VG_BIG, sel ? 0x000000 : VS_DIM, VG_LEFT);
            continue;
        }
        vg_rect(4, y + 4, 6, 27, vl_col(lnp_set.slot[i]));
        b[0] = (char)('0' + (i + 1u) / 10u), b[1] = (char)('0' + (i + 1u) % 10u), b[2] = 0;
        vg_text(b, 20, y + 4, VG_BIG, sel ? 0x000000 : VS_MID, VG_LEFT);
        lnp_name(lnp_set.slot[i], nm);
        vg_text(nm, 70, y + 4, VG_BIG, sel ? 0x000000 : VS_HI, VG_LEFT);
        if ((int32_t)i == lnp_at(lnp_cur, lnp_spos))
            vg_text("LOADED", 470, y + 11, VG_SMALL, sel ? 0x000000 : VS_MID, VG_RIGHT);
        else if ((int32_t)i == lnp_at(lnp_cue, lnp_qpos))
            vg_text("NEXT", 470, y + 11, VG_SMALL, sel ? 0x000000 : VS_AM, VG_RIGHT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    {
        int on = lnp_pos < lnp_set.n;
        char v[12], s[6];
        fmt_int(v, (int32_t)lnp_pos + 1);
        str_cpy(v + str_len(v), "/", 2);
        fmt_int(v + str_len(v), (int32_t)lnp_set.n);
        if (on)
            lnp_slot_label(s, lnp_set.slot[lnp_pos]);
        vn_knob4(VS_CX[0], "POS", on ? v : "ADD", VS_TCOL[0], 1, 0);
        if (lnp_set.n) {
            vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
            vg_rect(VS_CX[0] + 4, 266, (int)((lnp_pos + 1u) * 100u / (lnp_set.n + 1u)), 3, VS_TCOL[0]);
        }
        vn_knob4(VS_CX[1], VT("SONG", "BANK"), on ? s : "", VS_TCOL[1], on, 0);
        vn_knob4(VS_CX[2], "MOVE", on ? "<>" : "", VS_TCOL[2], on, 0);
        vn_knob4(VS_CX[3], VT("SAVE", "ENTER"), on ? vl_act() : "ADD", VS_TCOL[3], 1, 1);
    }
}

/* (2.2, UX "read at 1 metre": the marked row's name at 16 px caps, VG_BIG; the current font only where it does not fit) */
static int vl_bigf(const char *nm, int maxw)
{
    return vg_text_width(nm, VG_BIG) <= maxw ? VG_BIG : VG_MED;
}
static void vl_name(const char *nm, int x, int y, int maxw, int sel, uint32_t col)   /* y: the font's row y (VG_MED's) */
{
    if (sel && vl_bigf(nm, maxw) == VG_BIG)
        vg_text(nm, x, y - 5, VG_BIG, col, VG_LEFT);   /* (caps centred on VG_MED's) */
    else
        vg_text(nm, x, y, VG_MED, col, VG_LEFT);
}

/* ---- SETLIST > ADD SONG: the songs to pick from (QA VB-07; the core's lnp_graph_pick): NEW SONG, then the saved ---- */
static void vl_pick_draw(void)
{
    uint8_t l[LNP_SONGS];
    uint32_t c, n = lnp_pk_list(l, &c), r;
    int f = (int)c - 2;
    char tag[6], nm[14];
    f = f < 0 ? 0 : (int)n + 1 > 6 && f > (int)n + 1 - 6 ? (int)n + 1 - 6 : (int)n + 1 <= 6 ? 0 : f;
    vl_first = (uint8_t)f;
    for (r = 0; r < 6u && (uint32_t)f + r <= n; r++) {
        uint32_t i = (uint32_t)f + r, k;
        int y = 72 + (int)r * 24, sel = i == c;
        if (sel)
            vg_rect(0, y, 480, 23, VS_AM);
        if (!i) {
            vg_text("+", 18, y + 4, VG_BOLD, sel ? 0x000000 : VS_DIM, VG_LEFT);
            vl_name(VT("NEW SONG", "NEW BANK"), 64, y + 4, 330, sel, sel ? 0x000000 : VS_HI);
            continue;
        }
        k = l[i - 1u];
        vg_rect(4, y + 3, 5, 17, vl_col(k));
        lnp_slot_label(tag, k);
        vg_text(tag, 18, y + 4, VG_BOLD, sel ? 0x000000 : VS_MID, VG_LEFT);
        lnp_name(k, nm);
        vl_name(nm, 64, y + 4, 330, sel, sel ? 0x000000 : VS_HI);
        if (lnp_in_set(k))
            vg_text(VT("IN SET", "IN LIST"), 470, y + 4, VG_SMALL, sel ? 0x000000 : VS_MID, VG_RIGHT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    if (c)
        lnp_slot_label(tag, l[c - 1u]);
    else
        str_cpy(tag, "NEW", sizeof tag);
    vn_knob4(VS_CX[0], VT("SONG", "BANK"), tag, VS_TCOL[0], 1, 0);
    vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[0] + 4, 266, (int)((c + 1u) * 100u / (n + 1u)), 3, VS_TCOL[0]);
    vn_knob4(VS_CX[1], "", "", VS_TCOL[1], 0, 0);
    vn_knob4(VS_CX[2], "", "", VS_TCOL[2], 0, 0);
    vn_knob4(VS_CX[3], VT("SAVE", "ENTER"), c ? "ADD" : "NEW", VS_TCOL[3], 1, 1);
}

/* ---- SONGS: every slot, six rows ---- */
#if LNP_V21
static uint8_t vl_np[LNP_SONGS];
static uint32_t vl_np_gen;
#endif
static void vl_lib_draw(void)
{
    uint32_t r;
    int f = (int)lnp_slot - 2;
    char tag[6], nm[14], v[6];
    f = f < 0 ? 0 : f > (int)LNP_SONGS - 6 ? (int)LNP_SONGS - 6 : f;
    vl_first = (uint8_t)f;
    for (r = 0; r < 6u; r++) {
        uint32_t k = (uint32_t)f + r;
        int y = 72 + (int)r * 24, sel = k == lnp_slot, used = lnp_used(k);
        if (sel)
            vg_rect(0, y, 480, 23, VS_AM);
        if (used)
            vg_rect(4, y + 3, 5, 17, vl_col(k));
        lnp_slot_label(tag, k);
        vg_text(tag, 18, y + 4, VG_BOLD, sel ? 0x000000 : VS_MID, VG_LEFT);
        if (used)
            lnp_name(k, nm);
        else
            str_cpy(nm, "EMPTY", sizeof nm);
        vl_name(nm, 64, y + 4, 132, sel, sel ? 0x000000 : used ? VS_HI : VS_DIM);   /* (to the PRESETS count at 200) */
#if LNP_V21
        if (used) {                                /* (2.1, UX: "15 PRESETS"; counted once a bank, until it changes) */
            char c[14];
            uint32_t q, np;
            if (vl_np_gen != (uint32_t)lnp_gen + 1u) {
                for (q = 0; q < LNP_SONGS; q++)
                    vl_np[q] = 0xFFu;
                vl_np_gen = (uint32_t)lnp_gen + 1u;
            }
            if (vl_np[k] == 0xFFu || k == lnp_cur) {   /* (the loaded one: as it is now) */
                const lnp_song_t *sg = lnp_song(k);
                for (q = 0, np = 0; q < LNP_SNDS; q++)
                    np += lnp_snd_kind(sg, q) != LNP_SND_EMPTY;
                vl_np[k] = (uint8_t)np;
            }
            np = vl_np[k];
            fmt_int(c, (int32_t)np);
            str_cpy(c + str_len(c), np == 1u ? " PRESET" : " PRESETS", sizeof c - str_len(c));
            vg_text(c, 200, y + 4, VG_SMALL, sel ? 0x000000 : VS_DIM, VG_LEFT);
        }
#endif
        if (used && lnp_in_set(k))
            vg_text(VT("IN SET", "IN LIST"), 300, y + 4, VG_SMALL, sel ? 0x000000 : VS_MID, VG_LEFT);
        if (k == lnp_cur)
            vg_text("LOADED", 470, y + 4, VG_SMALL, sel ? 0x000000 : VS_MID, VG_RIGHT);
        else if (k == lnp_cue)
            vg_text("NEXT", 470, y + 4, VG_SMALL, sel ? 0x000000 : VS_AM, VG_RIGHT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    lnp_slot_label(v, lnp_slot);
    vn_knob4(VS_CX[0], VT("SLOT", "BANK"), v, VS_TCOL[0], 1, 0);
    vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[0] + 4, 266, (int)((lnp_slot + 1u) * 100u / LNP_SONGS), 3, VS_TCOL[0]);
    vn_knob4(VS_CX[1], "", "", VS_TCOL[1], 0, 0);
    vn_knob4(VS_CX[2], "", "", VS_TCOL[2], 0, 0);
    vn_knob4(VS_CX[3], VT("SAVE", "ENTER"), vl_act(), VS_TCOL[3], lnp_acts() != 0, 1);
}

/* ---- SONG: the loaded song, its four tracks ---- */
static void vl_song_draw(void)
{
    char nm[24], b[16];
    uint32_t i, on = lnp_cur != LNP_NONE;
    const char *u;
    if (on)
        lnp_name(lnp_cur, nm), vg_rect(6, 76, 6, 46, vl_col(lnp_cur));
    else
        str_cpy(nm, VT("NO SONG", "NO BANK"), sizeof nm);
    while (str_len(nm) > 1u && vg_text_width(nm, VG_BIG) > 390)
        nm[str_len(nm) - 1u] = 0;
    vg_text(nm, 22, 84, VG_BIG, on ? VS_HI : VS_DIM, VG_LEFT);   /* (VG_HUGE is taller than the band) */
    if (on) {
        lnp_slot_label(b, lnp_cur);
        vg_text(b, 470, 80, VG_SMALL, VS_MID, VG_RIGHT);
    }
    vg_text(LNP_SIG[lnp_sig_now % LNP_NSIG], 470, 100, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 128, 480, 1, VS_SEP);
#if LNP_VIEW_SOUNDS
    {                                              /* (2.0) 3 of the song's sounds around the chosen one + DRUMS */
        static lnp_vsounds_t sv;
        uint32_t f, k;
        int32_t pn;
        char pb[8];
        int off, quiet;                                /* (2.5: the drums OFF say so, never MUTED) */
        lnp_view_sounds(&sv);
        quiet = sv.muted, off = quiet && !lnp_drum_ix();
        f = sv.sel != 0xFFu && sv.n > 3u ? (uint32_t)clamp((int32_t)sv.sel - 1, 0, (int32_t)sv.n - 3) : 0u;
        for (k = 0; k < 4u; k++) {
            int y = 134 + (int)k * 21, dr = k == 3u;
            uint32_t r = f + k, lv, p, c, sel;
            if (!dr && r >= sv.n)
                continue;
            p = dr ? LNP_PL_DRUM : sv.s[r].place;
            sel = !dr && r == sv.sel;
            lv = lnp_mix_val(p, &pn);
            c = dr ? (quiet ? VS_SEP : VS_RE) : sel ? VS_AM : VS_MID;
            if (dr)
                str_cpy(b, "DR", sizeof b);
            else
                fmt_int(b, (int32_t)p + 1);
            vg_rect(8, y + 1, 22, 17, c);
            vg_text(b, 19, y + 1, VG_BOLD, 0x000000, VG_CENTER);
            {
                char n12[16];
                if (!dr)
                    vs_nm12(p, n12);
                if (!(sel && vl_bigf(n12, 134) == VG_BIG))
                    while (!dr && str_len(n12) > 1u && vg_text_width(n12, VG_MED) > 134)
                        n12[str_len(n12) - 1u] = 0;
                vl_name(dr ? off ? "DRUMS OFF" : "DRUMS" : n12, 38, y + 1, 134, (int)sel, sel ? VS_AM : dr && quiet ? VS_DIM : VS_HI);
            }
            vg_text(dr ? sv.kitnm : sv.s[r].kind == 2u ? "USER" : sv.s[r].eng, 176, y + 2, VG_SMALL, VS_DIM, VG_LEFT);
            vg_rect(290, y + 8, 120, 3, VS_SEP);
            vg_rect(290, y + 8, (int)(lv * 120u / 127u), 3, c);
            if (dr && sv.muted && !off)
                str_cpy(pb, "MUTED", sizeof pb);
            else
                pb[0] = pn < 0 ? 'L' : pn > 0 ? 'R' : 'C', pb[1] = 0, pn ? fmt_int(pb + 1, pn < 0 ? -pn : pn) : (void)0;
            vg_text(pb, 470, y + 2, VG_SMALL, dr && sv.muted && !off ? VS_RE : VS_MID, VG_RIGHT);
        }
        if (sv.n > 3u) {                           /* (coordinator D7: which of how many, and more above / below) */
            char t[40];
            fmt_int(t, (int32_t)f + 1);
            str_cpy(t + str_len(t), "-", sizeof t - str_len(t));
            fmt_int(t + str_len(t), (int32_t)(f + 3u < sv.n ? f + 3u : sv.n));
            str_cpy(t + str_len(t), " OF ", sizeof t - str_len(t));
            fmt_int(t + str_len(t), (int32_t)sv.n);
            str_cpy(t + str_len(t), f && f + 3u < sv.n ? ": MORE UP, DOWN" : f ? ": MORE UP" : ": MORE DOWN",
                    sizeof t - str_len(t));
            vg_text(t, 290, 112, VG_SMALL, VS_MID, VG_LEFT);
        }
        (void)i;
    }
    if (0)
#endif
    for (i = 0; i < NTRK && i < 4u; i++) {         /* the four tracks: badge, sound, engine, level */
        const track_t *t = &trk[i];
        int y = 134 + (int)i * 21, mute = t->p[P_MUTE] != 0;
        int32_t lv = *v_lvl(i);
        uint32_t c = mute ? VS_SEP : v_tcol(i);
        char tg[4];
        v_ttag(tg, i);
        vg_rect(8, y + 1, 20, 17, c);
        vg_text(tg, 18, y + 1, VG_BOLD, 0x000000, VG_CENTER);
        if (i == TRK_DRUM)
            str_cpy(nm, lnp_kit_nm((uint32_t)clamp(t->p[P_E0], 0, DRUM_KITS - 1)), 14);
        else
            trk_short_name(i, nm);
        vg_text(nm, 36, y + 1, VG_MED, mute ? VS_DIM : VS_HI, VG_LEFT);
        vg_text(i == TRK_DRUM ? "KIT" : ENGINES[t->eng_req % NENGINES]->name, 176, y + 2, VG_SMALL, VS_DIM, VG_LEFT);
        vg_rect(300, y + 8, 140, 3, VS_SEP);
        vg_rect(300, y + 8, (int)((uint32_t)(lv < 0 ? 0 : lv > 127 ? 127 : lv) * 140u / 127u), 3, c);
        if (mute)
            vg_text("MUTE", 470, y + 2, VG_SMALL, VS_RE, VG_RIGHT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    fmt_int(b, song.g[G_BPM]);
    vn_knob4(VS_CX[0], "BPM", b, VS_TCOL[0], 1, 0);
    vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
    vg_rect(VS_CX[0] + 4, 266, (int)RATIO(&GP[G_BPM], song.g[G_BPM]) / 10, 3, VS_TCOL[0]);
    param_format(&GP[G_SWING], song.g[G_SWING], b, &u);
    if (u && *u && str_len(b) + str_len(u) < 15u)
        str_cpy(b + str_len(b), u, 16 - str_len(b));
    vn_knob4(VS_CX[1], "SWING", b, VS_TCOL[1], 1, 0);
    vn_knob4(VS_CX[2], "KEY", N_NOTE[trk[0].p[P_ROOT] % 12], VS_TCOL[2], 1, 0);
    vn_knob4(VS_CX[3], "SCALE", N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], VS_TCOL[3], 1, 1);
}

/* ---- MIX: the song's sounds and its drums, a row each (lnp_mix_*: KNOB 1 the row, 2 LEVEL, 3 SWING, 4 PAN) ---- */
#define VL_MX_ROWS 6u
static void vl_mix_rows(uint32_t *n, uint32_t *cur, uint32_t *first)
{
    uint32_t tot;
    *n = lnp_nsounds();
    tot = *n + 1u;
    *cur = lnp_mix_on_dr() ? *n : lnp_list_pos(lnp_place);
    *first = tot > VL_MX_ROWS ? (uint32_t)clamp((int32_t)*cur - 2, 0, (int32_t)(tot - VL_MX_ROWS)) : 0u;
}
static void vl_mix_draw(void)
{
    uint32_t n, cur, first, r;
    char nm[16], eng[10], b[8];
    int32_t pn;
    int quiet = lnp_drums_muted(), off = quiet && !lnp_drum_ix();   /* (2.5: the drums OFF say so, never MUTED) */
    vl_mix_rows(&n, &cur, &first);
    for (r = first; r <= n && r < first + VL_MX_ROWS; r++) {
        int y = 72 + (int)(r - first) * 24, dr = r == n, on = r == cur;
        uint32_t p = dr ? LNP_PL_DRUM : lnp_place_of(r), lv = lnp_mix_val(p, &pn), c;
        if (dr)
            str_cpy(nm, off ? "DRUMS OFF" : "DRUMS", sizeof nm), str_cpy(b, "DR", sizeof b), eng[0] = 0;
        else {
            lnp_lbl_n = 10;
            lnp_place_info(p, nm, eng);
            lnp_lbl_n = 8;
            fmt_int(b, (int32_t)p + 1);
        }
        c = dr ? (quiet ? VS_SEP : VS_RE) : on ? VS_AM : VS_MID;
        if (on)
            vg_frame(4, y, 472, 23, 1, VS_AM);
        vg_rect(10, y + 3, 24, 17, c);
        vg_text(b, 22, y + 3, VG_BOLD, 0x000000, VG_CENTER);
        vl_name(nm, 42, y + 3, 150, on, on ? VS_AM : dr && quiet ? VS_DIM : VS_HI);   /* (to the engine at 196) */
        if (dr && lnp_drums_muted() && !off)
            str_cpy(eng, "MUTED", sizeof eng);
        vg_text(eng, 196, y + 4, VG_SMALL, dr ? VS_RE : VS_DIM, VG_LEFT);
        vg_rect(290, y + 10, 130, 3, VS_SEP);
        vg_rect(290, y + 10, (int)(lv * 130u / 127u), 3, c);
        lnp_mix_pan(b, pn);
        vg_text(b, 466, y + 4, VG_SMALL, VS_MID, VG_RIGHT);
    }
    if (n + 1u > VL_MX_ROWS) {                     /* where the six are in the list, at the right */
        int H = (int)VL_MX_ROWS * 24, bh = H * (int)VL_MX_ROWS / (int)(n + 1u),
            y0 = (H - bh) * (int)first / (int)(n + 1u - VL_MX_ROWS);
        vg_rect(477, 72, 2, H, VS_SEP);
        vg_rect(477, 72 + y0, 2, bh, VS_MID);
    }
}
static void vl_draw(void)
{
#if LNP_V21
    v_list_msg();
#endif
    const char *sub[6] = {0, 0, 0, 0, 0, 0};
    uint32_t g = cur_page()->graph;
    vl_head();
    if (g == GR_LSET && lnp_spk)
        vl_pick_draw();
    else if (g == GR_LSET)
        vl_set_draw();
    else if (g == GR_LLIB)
        vl_lib_draw();
    else if (g == GR_LSONG)
        vl_song_draw();
    else if (g == GR_TRK) {
        uint32_t n, cur, first;                    /* (QA SCR-14) SOUND: the row's name, not the FM-1's 6 letters */
        char eng[10];
        vl_mix_draw();
        vl_mix_rows(&n, &cur, &first);
        if (cur >= n)
            str_cpy(vg_col[0].val, "DRUMS", sizeof vg_col[0].val);
        else {
            lnp_lbl_n = 10;
            lnp_place_info(lnp_place_of(cur), vg_col[0].val, eng);
            lnp_lbl_n = 8;
        }
        while (str_len(vg_col[0].val) > 1u && vg_text_width(vg_col[0].val, VG_BIG) > 106)   /* (its column) */
            vg_col[0].val[str_len(vg_col[0].val) - 1u] = 0;
        vg_knobs();
    }
    else
        vg_rows(), vg_knobs();                     /* PART DRUMS, PART LINK: a row a knob, the core's values */
    vn_keys_draw(vl_keys(), sub, LNP_V21 && g == GR_LLIB && !(lnp_cur != LNP_NONE && lnp_slot == lnp_cur) ? 2u : 0u);   /* (2.1, UX:
                                                    * NAME dim on a bank not loaded) */
    vn_msg();
}
static void vl_key(int i)                          /* (the control flow) */
{
    uint32_t a = vl_keys()[i % 6].act;
    if (a != VA_NONE)
        vs_act(a);
}
static int vl_tab_touch(int x)                     /* a touch on the tab bar: that page (1: a tab) */
{
    int t;
    vl_tabs();
    t = vl_tab_at(x);
    if (t < 0)
        return 0;
    if ((uint32_t)t != vl_ct) {
#if LNP_V21                                        /* (2.1, UX: on the lists the pages' wheel walks rows now) */
        if (v_in_lists())
            lnp_page_step(t - (int)vl_ct);
        else
#endif
            lnp_page_walk(t - (int)vl_ct);
        ui.force = 1;
    }
    return 1;
}
static void vl_touch(int x, int y)
{
    uint32_t g = cur_page()->graph;
    if (y >= 40 && y < 68) {                       /* a tab: that page */
        vl_tab_touch(x);
    } else if (y >= 282) {
        vl_key(x / 80);
    } else if (g == GR_LSET && lnp_spk && y >= 72 && y < 72 + 6 * 24) {   /* (VB-07) the picker's row: that song */
        uint8_t l[LNP_SONGS];
        uint32_t c, n = lnp_pk_list(l, &c), i = vl_first + (uint32_t)(y - 72) / 24u;
        if (i <= n && i != c)
            lnp_knob_set(0, (int32_t)i - (int32_t)c), ui.force = 1;
    } else if (g == GR_LSET && y >= 72 && y < 72 + 4 * 36) {
        uint32_t i = vl_first + (uint32_t)(y - 72) / 36u;
        if (i <= lnp_set.n && i != lnp_pos)
            lnp_knob_set(0, (int32_t)i - (int32_t)lnp_pos), ui.force = 1;
    } else if (g == GR_TRK && y >= 72 && y < 72 + (int)VL_MX_ROWS * 24) {   /* (SCR-4) a row: KNOB 1 to it */
        uint32_t n, cur, first, i, k;
        vl_mix_rows(&n, &cur, &first);
        i = first + (uint32_t)(y - 72) / 24u;
        for (k = 0; k < 2u * LNP_SNDS && i <= n && cur != i; k++)
            lnp_mix_walk(i > cur ? 1 : -1), vl_mix_rows(&n, &cur, &first);
        ui.force = 1;
    } else if (g == GR_LLIB && y >= 72 && y < 72 + 6 * 24) {
        uint32_t k = vl_first + (uint32_t)(y - 72) / 24u;
        if (k < LNP_SONGS && k != lnp_slot)
            lnp_knob_lib(0, (int32_t)k - (int32_t)lnp_slot), ui.force = 1;
    }
}
