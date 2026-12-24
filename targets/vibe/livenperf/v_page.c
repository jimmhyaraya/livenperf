/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: the native sound pages (UX Expert's second set, approved by Jim 2026-12-16: n-edit-1x.png,
 * n-env-1x.png). EDIT, ENV and LFO: the header (the pick at the sound's level), the family's pages as tabs (a touch
 * opens one), in the middle every page of the family as a row of its four values (the one shown framed, a touch opens
 * it) or, on ENV and LFO's own pages, their curve drawn at full width; the four knobs; the row F1 HOME, F2 < PAGE,
 * F3 PAGE >, F4 STORE (SAVE held; red while the song is not saved), F5 GLO, F6 SAVE. Read from the core's tables
 * (PAGES, page_desc, param_format) as draw_columns reads them: one unit with the core, nothing of it changed. */

static struct { char lb[10], val[14], un[6]; uint8_t ok; uint16_t vc; } vg_col[4];   /* (v_glo.c: the core's columns) */
static void vg_knobs(void);
static int vp_on(void)                             /* the native sound page instead of the FM-1's picture */
{
    const page_t *pg = cur_page();
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && !is_drum(TSEL) &&
           (!LNP_PAGE(pg) || ((pg->graph == GR_LPAT || pg->graph == GR_LPBK) && vg_col[0].ok)) &&
           (pg->fam == FAM_EDIT || pg->fam == FAM_ENV || pg->fam == FAM_LFO || pg->fam == FAM_SCL || pg->fam == FAM_ARP ||
            pg->fam == FAM_FX) &&
           (pg->graph == GR_NONE || pg->graph == GR_ADSR || pg->graph == GR_LFO || pg->graph == GR_SCALE ||
            pg->graph == GR_FX || pg->graph == GR_SLCR || pg->graph == GR_INS || pg->graph == GR_LPAT ||
            pg->graph == GR_LPBK) && pg->scope != SC_STEP &&
           !lnp_pon_on() && !lnp_usub_on() && !lnp_lconf && !lnp_urn_on();
}
#define VP_MAXP 16u                                /* (2.7: J-PRO's panel, eight rows, then FILTER, VOICE ..) */
static uint8_t vp_idx[VP_MAXP];
static uint32_t vp_n, vp_cur, vp_np;               /* vp_np: how many of them, the first ones, are a panel's rows */
static int vp_prow(const page_t *pg)               /* (2.7) the row of the synth's panel pg is, or -1; the drums': 0, 1 */
{
    return pg->scope == SC_TRACK && pg->id[0] >= P_PK0 && pg->id[0] < P_PK0 + P_PKN ? (int)((pg->id[0] - P_PK0) / 4u) : -1;
}
static int vp_tab(uint32_t k) { return vp_prow(&PAGES[vp_idx[k]]) < 1 || !(vp_prow(&PAGES[vp_idx[k]]) & 1); }   /* it has a
                                                    * tab: a panel's page is two rows, one tab (lnp_ui.c lnp_panel_draw) */
static uint32_t vp_tcur(void) { return vp_cur && !vp_tab(vp_cur) ? vp_cur - 1u : vp_cur; }   /* the current one's */
static uint32_t vp_nth(uint32_t end)               /* how many tabs before place end */
{
    uint32_t k, n = 0;
    for (k = 0; k < end; k++)
        n += (uint32_t)vp_tab(k);
    return n;
}
static void vp_pages(void)                         /* the family's pages as the pages' wheel walks them (lnp_page_step) */
{
    const page_t *pg = cur_page();
    uint32_t i;
    vp_n = vp_cur = vp_np = 0;
    for (i = 0; i < NPAGES && vp_n < VP_MAXP; i++) {
        uint32_t o = i;
        if (PAGES[o].fam != pg->fam || PAGES[o].scope == SC_SONG || PAGES[o].scope == SC_DRUM ||
            (o != ui.page && !page_shown(&PAGES[o])))
            continue;
        if (o == ui.page)
            vp_cur = vp_n;
        vp_np += vp_prow(&PAGES[o]) >= 0;
        vp_idx[vp_n++] = (uint8_t)o;
    }
}
/* a panel's page by its first two sections ("VCF VCA", J-PRO's "OSC A OSC B"); a synth without a list, its EDIT 1 and 2 */
static const char *vp_ptitle(uint32_t row)
{
    static char b[4][28];
    static uint32_t n;
    char *o = b[n++ & 3u];
    const char *s, *was = 0;
    uint32_t i, k = 0;
    o[0] = 0;
    if (is_drum(TSEL))
        return "EDIT";
    for (i = row / 2u * 8u; i < row / 2u * 8u + 8u && k < 2u; i++) {
        if (!lnp_panel_name(i, &s) || !s || !s[0] || (was && str_eq(s, was)))
            continue;
        if (k++)
            str_cpy(o + str_len(o), " ", 2);
        str_cpy(o + str_len(o), s, 13);
        was = s;
    }
    return o[0] ? o : "EDIT";
}
/* a panel's row on a controller's screen, 16 letters: its own sections, those that fit ("OSC B", "ENV-1 LFO") */
static const char *vp_rtitle(uint32_t row)
{
    static char o[20];
    const char *s, *was = 0;
    uint32_t c, n;
    o[0] = 0;
    for (c = 0; c < 4u; c++) {
        if (!lnp_panel_name(row * 4u + c, &s) || !s || !s[0] || (was && str_eq(s, was)))
            continue;
        was = s, n = str_len(o);
        if (n && n + 1u + str_len(s) > 16u)
            break;
        str_cpy(o + n, n ? " " : "", 2);
        str_cpy(o + str_len(o), s, 17);
    }
    return o[0] ? o : "EDIT";
}
static const char *vp_title(const page_t *pg)
{
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    const char *pt = pg->scope == SC_ENGINE ? e->page_title[pg->id[0] != P_E0] :   /* (as ui_draw.c) */
                     pg->scope == SC_TRACK && pg->id[0] >= P_X0 && pg->id[0] < P_NALL ? e->xtitle[(pg->id[0] - P_X0) / 4u] : 0;
    /* (2.6, UX) ENV's and LFO's pages by the FM-1's names (lnp_ui.c lnp_foot_title), here and on a controller's screen */
    static const char *const T[][2] = {{"ENV", "ENV ADSR"}, {"ENV DEST", "ENV TO"}, {"LFO", "LFO RATE"}, {"LFO 2", "LFO SYNC"},
                                       {"LFO DEST", "LFO TO"}};
    uint32_t i;
    if (vp_prow(pg) >= 0)
        return vp_ptitle((uint32_t)vp_prow(pg));
    for (i = 0; !pt && (pg->fam == FAM_ENV || pg->fam == FAM_LFO) && i < NELEM(T); i++)
        if (str_eq(pg->title, T[i][0]))
            return T[i][1];
    return pt ? pt : pg->title;
}
static void vp_go(uint32_t k)                      /* to page k of the family (a touch: no wheel's role) */
{
    if (k < vp_n && k != vp_cur)
        lnp_page_step((int32_t)k - (int32_t)vp_cur), ui.force = 1;
}
static int32_t vp_p(uint32_t id) { return TSEL->p[id]; }
static int vp_val(const page_t *pg, uint32_t c, char *lb, char *val, int32_t *ratio)   /* 0: an empty slot */
{
    int16_t *vp;
    const char *unit, *nm, *sec;
    const param_desc_t *d = page_desc(pg, c, &vp);
    if (vp_prow(pg) >= 0) {                        /* (2.7) a panel's knob: its name there, its value as it shows it */
        uint32_t g;
        if (is_drum(TSEL) || !(nm = lnp_panel_name((uint32_t)vp_prow(pg) * 4u + c, &sec)) ||
            (!(d && vp) && !lnp_panel_sw(pg, c, &g)))
            return 0;
        str_cpy(lb, nm, 8);
        *ratio = lnp_panel_val(pg, c, val, 1);
        return 1;
    }
    if (!d || !d->label || d->label[0] == '-' || !vp)
        return 0;
    str_cpy(lb, d->label, 8);
    param_format(d, *vp, val, &unit);
    if (unit && unit[0] && str_len(val) + str_len(unit) < 11u)
        str_cpy(val + str_len(val), unit, 12 - str_len(val));
    *ratio = d->fmt == F_ENUM && d->max < 2 ? -1 : RATIO(d, *vp);
    return 1;
}

static const char *vp_famkey(void)                 /* the physical key that opens the family (UX Expert) */
{
    uint32_t f = cur_page()->fam;
    return f == FAM_ENV ? "K2 ENV" : f == FAM_LFO ? "K3 LFO" : f == FAM_SCL ? "K1 SEL" : f == FAM_ARP ? "K4 ARP" :
           f == FAM_FX ? "K5 FX" : ENGINES[TSEL->eng_req % NENGINES]->name;
}
static uint32_t vp_tabx(void)                      /* where the tabs begin: after "< ARP" on SEL's (one button for both) */
{
    const char *t = v_pair_to(0);
    return 10u + (t ? (uint32_t)vg_text_width(t, VG_SMALL) + 22u : 0u);
}
static uint32_t vp_tab0(void)                      /* the first tab drawn: the current one fits in 400 px */
{
    uint32_t f, k, x, cur = vp_tcur();
    for (f = 0; f < cur; f++) {
        if (!vp_tab(f))
            continue;
        for (k = f, x = vp_tabx(); k <= cur; k++)
            x += vp_tab(k) ? (uint32_t)vg_text_width(vp_title(&PAGES[vp_idx[k]]), VG_BOLD) + 26u : 0u;
        if (x <= 406u)
            break;
    }
    return f;
}
static uint32_t vp_row0(void)                      /* the first summary row: the current one among the 6 shown (2.7: a panel's
                                                    * rows are drawn as its panel, not here) */
{
    uint32_t n = vp_n - vp_np, c = vp_cur > vp_np ? vp_cur - vp_np : 0u;
    return vp_np + (n <= 6u || c < 3u ? 0u : c + 3u > n ? n - 6u : c - 2u);
}
static int vp_store(void)                          /* STORE only when what is edited is the sound's (UX Expert) */
{
    return cur_page()->scope != SC_GLOBAL && cur_page()->graph != GR_LPBK;
}
static void vp_head(void)
{
    char b[24], nm[14];
    uint32_t w, k, x;
    const engine_t *e = ENGINES[TSEL->eng_req % NENGINES];
    vs_pick(6, 4, 5, 2);
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    w = (uint32_t)vg_text(lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD, lnp_show ? VS_RE : VS_AM, VG_LEFT);
    trk_short_name(song.sel, nm);
    w = 64 + w + 12 + (uint32_t)vg_text(nm, 64 + (int)w + 12, 10, VG_SMALL, VS_MID, VG_LEFT) + 12;
    v_tname(b, song.sel);
    vg_text(b, (int)w, 10, VG_BOLD, v_tcol(song.sel), VG_LEFT);
    fmt_int(b, (int32_t)bpm_div());
    w = (uint32_t)vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - (int)w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - (int)w - 46, 14, 6, 10, VS_RE);
    vg_rect(0, 37, 480, 1, VS_SEP);
    {
        const char *t = v_pair_to(0);
        if (t)
            vg_text("<", 8, 46, VG_SMALL, VS_MID, VG_LEFT), vg_text(t, 20, 46, VG_SMALL, VS_MID, VG_LEFT);
    }
    for (k = vp_tab0(), x = vp_tabx(); k < vp_n; k++) {   /* the tabs (from the first that lets the current show) */
        const char *t = vp_title(&PAGES[vp_idx[k]]);
        uint32_t tw = (uint32_t)vg_text_width(t, VG_BOLD) + 20u;
        if (!vp_tab(k))
            continue;
        if (x + tw > 400u)
            break;
        if (k == vp_tcur())
            vg_rect((int)x, 42, (int)tw, 25, VS_AM), vg_text(t, (int)(x + tw / 2u), 46, VG_BOLD, 0x000000, VG_CENTER);
        else
            vg_frame((int)x, 42, (int)tw, 25, 1, VS_SEP), vg_text(t, (int)(x + tw / 2u), 46, VG_BOLD, VS_MID, VG_CENTER);
        x += tw + 6u;
    }
    if (k == vp_n && v_pair_to(1)) {               /* and "SEL >" after ARP's last; ">" alone where it does not fit */
        const char *t = v_pair_to(1);
        w = (uint32_t)vg_text_width(t, VG_SMALL);
        if (x + w + 22u <= 430u)
            vg_text(t, (int)x + 2, 46, VG_SMALL, VS_MID, VG_LEFT), x += w + 8u;
        vg_text(">", (int)x + 2, 46, VG_SMALL, VS_MID, VG_LEFT);
    } else if (k < vp_n)                           /* (2.6, UX) more of them than fit: a touch there, the next one */
        vg_text(">", (int)x + 2, 46, VG_BOLD, VS_MID, VG_LEFT);
    (void)e;
    if (v_left_on())                               /* (its pages go by the button again and by PAGE: which one of how many) */
        v_nth(vp_nth(vp_tcur()), vp_nth(vp_n));
    else
        vg_text(vp_famkey(), 470, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static void vp_rows(void)                          /* every page of the family: its name, its four values */
{
    uint32_t k, c;
    char lb[10], val[14];
    int32_t r;
    uint32_t k0 = vp_row0();
    for (k = k0; k < vp_n && k < k0 + 6u; k++) {
        const page_t *pg = &PAGES[vp_idx[k]];
        int y = 74 + (int)(k - k0) * 24, cur = k == vp_cur;
        if (cur)
            vg_frame(4, y - 2, 472, 24, 1, VS_AM), vg_rect(5, y - 1, 470, 22, 0x1A1206);
        vg_text(vp_title(pg), 12, y + 2, VG_SMALL, cur ? VS_HI : VS_DIM, VG_LEFT);
        if (pg->graph == GR_LPAT || pg->graph == GR_LPBK)   /* (no values of their own: what opening them shows, UX) */
            vg_text(pg->graph == GR_LPAT ? "PATTERN EDITOR" : "PATTERN BANK", 88, y + 2, VG_SMALL, VS_DIM, VG_LEFT);
        for (c = 0; c < 4u; c++) {
            int x = 88 + (int)c * 97;
            if (!vp_val(pg, c, lb, val, &r))
                continue;
            (void)VR(lb), (void)VR(val);           /* (i18n, UX: a sound's parameters are in English everywhere) */
            x += vg_text(lb, x, y + 2, VG_SMALL, cur ? VS_TCOL[c] : VS_DIM, VG_LEFT) + 5;
            vg_text(val, x, y + 2, VG_BOLD, cur ? VS_HI : VS_MID, VG_LEFT);
        }
    }
}
/* (2.7) A SYNTH'S PANEL as the FM-1's (lnp_ui.c lnp_panel_draw, UX's edicion-de-motores-comun): a page's two rows of
 * four, over the knobs their sections' names, the row KNOB 1-4 turn lit, the other one dim (a touch: that one). A knob:
 * its arc, its name, its value; a word (a wave, a mode): no arc; J-PRO's switches: a lamp each. The words and values
 * are the core's (lnp_panel_name, lnp_panel_val, lnp_panel_sw) */
#define VP_PY 70
#define VP_PH 74
static void vp_arc(int cx, int cy, int32_t r, uint32_t c)   /* 270 degrees from the lower left, r of 1000 lit */
{
    int32_t a;
    float px = 0, py = 0;
    for (a = 0; a <= 30; a++) {
        uint32_t t = (uint32_t)(384 + a * 768 / 30) & 1023u;
        float x = (float)cx + (float)SINE[(t + 256u) & 1023u] * 15.0f / 32768.0f, y = (float)cy + (float)SINE[t] * 15.0f / 32768.0f;
        if (a)
            vg_line(px, py, x, y, 3.0f, r > 0 && a * 1000 <= r * 30 + 500 ? c : VS_SEP);
        px = x, py = y;
    }
}
static void vp_lamps(int x, int y, const char *const *w, uint32_t n, uint32_t m, int on, uint32_t c, const char *old)
{
    int i, lw;
    if (old)
        n = 1, m = 1;
    lw = n == 1u ? 40 : (112 - 2 * ((int)n - 1)) / (int)n;
    for (i = 0; i < (int)n; i++, x += lw + 2) {
        int lit = (int)(m >> i & 1u);
        if (lit)
            vg_rect(x, y, lw, 22, on ? c : VS_DIM);
        else
            vg_frame(x, y, lw, 22, 1, on ? VS_MID : VS_SEP);
        vg_text(VR(old ? old : n == 1u ? lit ? "ON" : "OFF" : w[i]), x + lw / 2, y + 4, VG_SMALL,
                lit ? 0x000000 : on ? VS_MID : VS_DIM, VG_CENTER);
    }
}
static void vp_panel(void)
{
    uint32_t row = (uint32_t)vp_prow(cur_page()), on = row & 1u, r, i, j, g;
    const page_t *p0 = cur_page() - on;
    const char *sec, *s2, *nm, *old;
    const synsw_t *sw;
    char lb[10], val[14];
    int32_t ra;
    for (r = 0; r < 2u; r++) {
        int y = VP_PY + (int)r * VP_PH, lit = r == on;
        uint32_t k0 = (row / 2u * 2u + r) * 4u;
        if (lit)
            vg_rect(4, y, 472, VP_PH - 1, 0x1A1206), vg_frame(4, y, 472, VP_PH - 1, 1, VS_AM);
        for (i = 0; i < 4u; i = j) {               /* the sections: a name, a line over the knobs that share it */
            j = i + 1u;
            if (!lnp_panel_name(k0 + i, &sec))
                continue;
            while (j < 4u && lnp_panel_name(k0 + j, &s2) && str_eq(sec, s2))
                j++;
            vg_text(VR(sec), (VS_CX[i] + VS_CX[j - 1u] + 111) / 2, y + 1, VG_SMALL, lit ? VS_AM : VS_DIM, VG_CENTER);
            vg_rect(VS_CX[i] + 2, y + 17, VS_CX[j - 1u] - VS_CX[i] + 105, 1, lit ? VS_MID : VS_SEP);
        }
        for (i = 0; i < 4u; i++) {
            int x = VS_CX[i] + 2;
            uint32_t c = lit ? VS_TCOL[i] : VS_DIM;
            if (!vp_val(p0 + r, i, lb, val, &ra) || !(nm = lnp_panel_name(k0 + i, &sec)))
                continue;
            if ((sw = lnp_panel_sw(p0 + r, i, &g)) != 0 && sw->n) {
                uint32_t m = (uint32_t)ENGINES[TSEL->eng_req % NENGINES]->sw->v(TSEL->p, g, -1, &old);
                vg_text(VR(nm), x, y + 21, VG_SMALL, lit ? VS_HI : VS_MID, VG_LEFT);
                vp_lamps(x, y + 41, sw->w, sw->n, m, lit, c, old);
                continue;
            }
            if (TSEL->eng_req == ENGI_FM6 && page_id(p0 + r, i) == DX7_X_ON) {   /* J-DX7's six operators: the one of */
                vg_text(VR(nm), x, y + 21, VG_SMALL, lit ? VS_HI : VS_MID, VG_LEFT);   /* OPERATOR framed, one off a dash */
                for (g = 1; g <= 6u; g++) {
                    char n[2] = {(char)('0' + g), 0};
                    int ox = x + (int)g * 18 - 9, off = (vp_p(DX7_OFF) >> (g - 1u)) & 1;
                    if (vp_p(DX7_X_OP) == (int32_t)g)
                        vg_frame(ox - 9, y + 41, 18, 22, 1, lit ? VS_HI : VS_DIM);
                    vg_text(off ? "-" : n, ox, y + 44, VG_BOLD, off ? VS_DIM : lit ? c : VS_MID, VG_CENTER);
                }
                continue;
            }
            if (ra >= 0) {
                vp_arc(x + 18, y + 45, ra, c);
                x += 41;
            }
            vg_text(VR(nm), x, y + 26, VG_SMALL, lit ? VS_HI : VS_MID, VG_LEFT);
            vg_text(VR(val), x, y + 43, VG_BOLD, lit ? VS_HI : VS_MID, VG_LEFT);
        }
    }
}
static void vp_env(void)                           /* ATK DEC SUS REL at full width: each time as its share (a floor of 14, so 0 stays readable) */
{
    float x0 = 22.0f, y0 = 190.0f, h = 110.0f, a = (float)vp_p(P_ATK) + 14.0f, d = (float)vp_p(P_DEC) + 14.0f, s = (float)vp_p(P_SUS) / 127.0f,
          r = (float)vp_p(P_REL) + 14.0f, tot = a + d + r + 50.0f, k = 436.0f / tot, xa, xd, xs, xr, px, py;
    int i;
    xa = x0 + a * k, xd = xa + d * k, xs = xd + 50.0f * k, xr = xs + r * k;
    vg_line(x0, y0, xa, y0 - h, 2.0f, VS_BL);
    for (i = 1, px = xa, py = y0 - h; i <= 24; i++) {   /* the decay: an exponential towards SUS */
        float t = (float)i / 24.0f, e = 1.0f - t, yy = y0 - h * (s + (1.0f - s) * e * e * e), xx = xa + (xd - xa) * t;
        vg_line(px, py, xx, yy, 2.0f, VS_BL), px = xx, py = yy;
    }
    vg_line(xd, py, xs, py, 2.0f, VS_BL);
    for (i = 1, px = xs; i <= 24; i++) {
        float t = (float)i / 24.0f, e = 1.0f - t, yy = y0 - h * s * e * e * e, xx = xs + (xr - xs) * t;
        vg_line(px, py, xx, yy, 2.0f, VS_BL), px = xx, py = yy;
    }
    vg_text("ATK", (int)x0 + 2, 197, VG_SMALL, VS_MID, VG_LEFT);
    vg_text("DEC", (int)xa + 4, 197, VG_SMALL, VS_MID, VG_LEFT);
    vg_text("SUS", (int)xd + 4, 197, VG_SMALL, VS_MID, VG_LEFT);
    vg_text("REL", (int)xs + 4, 197, VG_SMALL, VS_MID, VG_LEFT);
    vg_rect(20, 192, 440, 1, VS_SEP);              /* (the axis; the names under it, UX Expert) */
}
static void vp_lfo(void)                           /* the wave, its rate as cycles across, its phase, its fade-in */
{
    uint32_t w = (uint32_t)vp_p(P_LWAVE) % 5u, i, seed = 0x2545F491u;
    float cyc = 1.0f + (float)vp_p(P_LRATE) * 6.0f / 127.0f, ph = (float)vp_p(P_LPHASE) / 128.0f,
          fade = (float)vp_p(P_LFADE) / 127.0f, px = 0, py = 0, sh = 0;
    for (i = 0; i <= 220u; i++) {
        float t = (float)i / 220.0f, u = t * cyc + ph, f = u - (float)(int)u, v, amp, xx, yy;
        v = w == 0u ? -4.0f * (2.0f * f - 1.0f) * (1.0f - (f < 0.5f ? 1.0f - 2.0f * f : 2.0f * f - 1.0f)) : w == 1u ? (f < 0.5f ? 4.0f * f - 1.0f : 3.0f - 4.0f * f) : w == 2u ? 2.0f * f - 1.0f
            : w == 3u ? (f < 0.5f ? 1.0f : -1.0f) : sh;
        if (w == 4u && (i == 0u || (int)(u) != (int)(u - cyc / 220.0f)))   /* S&H: a new level each cycle */
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5, sh = (float)(seed & 0xFFFFu) / 32768.0f - 1.0f, v = sh;
        amp = fade > 0.0f && t < fade ? t / fade : 1.0f;
        xx = 22.0f + t * 436.0f, yy = 140.0f - v * amp * 58.0f;
        if (i)
            vg_line(px, py, xx, yy, 2.0f, VS_GR);
        px = xx, py = yy;
    }
    vg_rect(20, 140, 440, 1, VS_SEP);
}
static void vp_scale(void)                         /* SEL: an octave, the scale's notes lit, the root white (graph_scale) */
{
    static const uint8_t BLACK[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    uint32_t i, mask = scale_mask(TSEL), root = (uint32_t)TSEL->p[P_ROOT] % 12u;
    for (i = 0; i < 12u; i++) {
        uint32_t deg = (i + 12u - root) % 12u, on = (mask >> deg) & 1u;
        int x = 24 + (int)i * 36, y = BLACK[i] ? 82 : 132;
        uint32_t c = on ? (deg == 0u ? 0xFFFFFF : VS_TCOL[song.sel & 3u]) : VS_SEP;
        vg_rect(x, y, 30, 50, on ? vg_mix(0x000000, c, 0.25f) : 0x000000);
        vg_frame(x, y, 30, 50, on ? 2 : 1, c);
        vg_text(NN[i], x + 15, y + 16, VG_BOLD, on ? (deg == 0u ? 0xFFFFFF : VS_HI) : VS_DIM, VG_CENTER);
    }
}
/* ARP PAT, PAT BANK (UX Expert's fifth set, n-arppat-1x.png, n-patbank-1x.png): a PAT as a piano roll, x the
 * steps (a window of w0.. w0 + ns), y the pitch within the pattern's range; a note a bar as long as its ties, a rest
 * a gap (pat_dur: < 0x80 a note, 0x80 | n a tie, 0xC0 | n a rest) */
static void vp_roll(const uint8_t *ev, uint32_t n, int x0, int y0, int w0, int h0, uint32_t s0, uint32_t ns,
                    uint32_t play, uint32_t col, int rec)
{
    uint32_t i, at, lo = 127, hi = 0, tot = 0, rh;
    float sw = (float)w0 / (float)ns;
    for (i = 0; i < n; i++) {
        tot += pat_dur(ev[i]);
        if (ev[i] < 0x80u)
            lo = ev[i] < lo ? ev[i] : lo, hi = ev[i] > hi ? ev[i] : hi;
    }
    if (lo > hi)
        lo = hi = 60u;
    rh = (uint32_t)h0 / (hi - lo + 1u);
    rh = rh < 3u ? 3u : rh > 10u ? 10u : rh;
    for (i = 0; i <= ns; i++)                      /* the bars, the beats */
        if ((s0 + i) % 16u == 0u)
            vg_rect(x0 + (int)((float)i * sw), y0, 1, h0, VS_MID);
        else if ((s0 + i) % 4u == 0u)
            vg_rect(x0 + (int)((float)i * sw), y0 + h0 - 4, 1, 4, VS_SEP);
    for (i = 0, at = 0; i < n; i++) {
        uint32_t e = ev[i], d = pat_dur(e), len = d, j, a, b;
        if (e < 0x80u) {
            for (j = i + 1u; j < n && (ev[j] & 0xC0u) == 0x80u; j++)
                len += pat_dur(ev[j]);
            a = at > s0 ? at : s0;
            b = at + len < s0 + ns ? at + len : s0 + ns;
            if (b > a)
                vg_rect(x0 + (int)((float)(a - s0) * sw) + 1, y0 + (int)((hi - e) * (uint32_t)(h0 - (int)rh) / (hi - lo + 1u)),
                        (int)((float)(b - a) * sw) - 2, (int)rh, i + 1u == n && rec ? 0xFFFFFF : col);
        }
        at += d;
    }
    if (tot > s0 && tot <= s0 + ns)                /* the pattern's end */
        vg_rect(x0 + (int)((float)(tot - s0) * sw), y0, 2, h0, VS_AM);
    if (play >= s0 && play < s0 + ns)              /* the step playing */
        vg_rect(x0 + (int)(((float)(play - s0) + 0.5f) * sw), y0, 1, h0, VS_GR);
}
#define VP_RW 64u                                  /* (steps a screen: four bars) */
static void vp_pat(void)
{
    uint32_t ti = song.sel, n, tot, play = 0xFFFFu, w0, i;
    char b[48];
    if (ti >= NPART)
        return;
    n = arp_plen[ti] <= ARP_PATN ? arp_plen[ti] : ARP_PATN;
    tot = arp_psteps(ti);
    v_ttag(b, ti);
    vg_text(b, 10, 72, VG_BOLD, v_tcol(ti), VG_LEFT);
    if (arp_prec)
        str_cpy(b, "REC", sizeof b);
    else
        lnp_pat_name(b, ti);
    vg_text(b, 40, 72, VG_BOLD, arp_prec ? VS_RE : VS_HI, VG_LEFT);
    fmt_int(b, (int32_t)n);
    str_cpy(b + str_len(b), "/64 EVENTS   ", 14);
    fmt_int(b + str_len(b), (int32_t)tot);
    str_cpy(b + str_len(b), "/128 STEPS   ", 14);
    fmt_int(b + str_len(b), (int32_t)(tot / 16u));
    i = str_len(b);
    b[i] = '.', b[i + 1u] = (char)('0' + tot % 16u * 10u / 16u), b[i + 2u] = 0;
    str_cpy(b + str_len(b), " BARS", 6);
    vg_text(b, 470, 74, VG_SMALL, n >= ARP_PATN || tot >= ARP_PSTEPS ? VS_RE : VS_MID, VG_RIGHT);
    if (song.playing && tot && TSEL->p[P_AMODE] == AM_PAT)
        play = TSEL->arp_idx % tot;
    {                                              /* the window: the pattern's bars (1..4; recording: one more as it grows) */
        uint32_t rw = (tot + (arp_prec ? 1u : 0u) + 15u) / 16u * 16u;
        rw = rw < 16u ? 16u : rw > VP_RW ? VP_RW : rw;
        w0 = !arp_prec && play < tot ? play / rw * rw : tot ? (tot - (arp_prec ? 0u : 1u)) / rw * rw : 0u;
        vg_rect(10, 92, 460, 104, 0x0C0A08);
        vp_roll(arp_pat[ti], n, 10, 92, 460, 104, w0, rw, play, VS_BL, arp_prec != 0);
        for (i = 0; i < rw / 16u; i++) {           /* the bars' numbers */
            fmt_int(b, (int32_t)((w0 / 16u) + i + 1u));
            vg_text(b, 12 + (int)(i * 460u / (rw / 16u)), 198, VG_SMALL, VS_DIM, VG_LEFT);
        }
    }
}
static uint8_t vp_pbk_k[LNP_NPAT], vp_pbk_n, vp_pbk_first;   /* the patterns that exist, the first row shown */
static void vp_pbk_list(void)                      /* (UX: a list without empty rows; KNOB 1 lands on one that exists) */
{
    static uint8_t prev;
    uint32_t k, i;
    vp_pbk_n = 0;
    for (k = 0; k < LNP_NPAT; k++)
        if (lnp_patrec(k))
            vp_pbk_k[vp_pbk_n++] = (uint8_t)k;
    if (vp_pbk_n && !lnp_patrec(lnp_pbk_sel)) {    /* on an empty slot: on to the next one that way, else back */
        int d = lnp_pbk_sel >= prev ? 1 : -1, t;
        for (i = 0; i < 2u; i++, d = -d)
            for (t = (int)lnp_pbk_sel + d; t >= 0 && t < (int)LNP_NPAT; t += d)
                if (lnp_patrec((uint32_t)t)) {
                    lnp_pbk_sel = (uint8_t)t, i = 2u, ui.force = 1;
                    break;
                }
    }
    prev = lnp_pbk_sel;
}
static void vp_pbk(void)
{
    int f, r, cur = 0;
    const lnp_patrec_t *p;
    char b[24];
    vp_pbk_list();
    if (!vp_pbk_n) {
        vg_text("NO PATTERNS YET", 10, 76, VG_MED, VS_HI, VG_LEFT);
    }
    for (r = 0; r < (int)vp_pbk_n; r++)
        if (vp_pbk_k[r] == lnp_pbk_sel)
            cur = r;
    f = cur - 2;
    f = f < 0 ? 0 : f > (int)vp_pbk_n - 5 ? (int)vp_pbk_n - 5 : f;
    f = f < 0 ? 0 : f;
    vp_pbk_first = (uint8_t)f;
    for (r = 0; r < 5 && f + r < (int)vp_pbk_n; r++) {
        uint32_t k = vp_pbk_k[f + r], st = 0, j, on = k == lnp_pbk_sel;
        const lnp_patrec_t *q = lnp_patrec(k);
        int y = 72 + r * 24;
        char tag[6];
        if (on)
            vg_rect(0, y, 244, 23, VS_AM);
        lnp_pat_label(tag, k);
        vg_text(tag, 10, y + 4, VG_BOLD, on ? 0x000000 : VS_HI, VG_LEFT);
        for (j = 0; j < q->len; j++)
            st += pat_dur(q->ev[j]);
        fmt_int(b, (int32_t)q->len), str_cpy(b + str_len(b), " EV", 4);
        vg_text(b, 60, y + 5, VG_SMALL, on ? 0x000000 : VS_MID, VG_LEFT);
        fmt_int(b, (int32_t)st), str_cpy(b + str_len(b), " ST", 4);
        vg_text(b, 116, y + 5, VG_SMALL, on ? 0x000000 : VS_MID, VG_LEFT);
        if ((j = lnp_pbk_used(k)) != 0u) {
            str_cpy(b, "USED ", sizeof b), fmt_int(b + 5, (int32_t)j);
            vg_text(b, 236, y + 5, VG_SMALL, on ? 0x000000 : VS_AM, VG_RIGHT);
        }
    }
    if (vp_pbk_n) {
        fmt_int(b, (int32_t)vp_pbk_n);
        str_cpy(b + str_len(b), " OF 24 PATTERNS", 16);
        vg_text(b, 10, 72 + (r < 5 ? r : 5) * 24 + 5, VG_SMALL, VS_DIM, VG_LEFT);
    }
    vg_rect(254, 72, 216, 140, 0x0C0A08);
    vg_frame(254, 72, 216, 140, 1, VS_SEP);
    if ((p = lnp_patrec(lnp_pbk_sel)) != 0) {      /* the one under KNOB 1, as it is in the bank (not loaded) */
        uint32_t j, st = 0;
        for (j = 0; j < p->len; j++)
            st += pat_dur(p->ev[j]);
        vp_roll(p->ev, p->len <= ARP_PATN ? p->len : ARP_PATN, 256, 76, 212, 132, 0, st > 16u ? (st + 15u) / 16u * 16u : 16u,
                0xFFFFu, VS_BL, 0);
    } else {
        vg_text("EMPTY", 362, 134, VG_SMALL, VS_DIM, VG_CENTER);
    }
}
static void vp_knobs(void)
{
    char lb[10], val[14];
    int32_t r;
    uint32_t c;
    vg_rect(0, 220, 480, 1, VS_SEP);
    for (c = 0; c < 4u; c++) {
        int x = VS_CX[c];
        if (vp_val(cur_page(), c, lb, val, &r)) {
            if (cur_page()->graph != GR_LPAT && cur_page()->graph != GR_LPBK)
                (void)VR(lb), (void)VR(val);       /* (as the rows; the patterns' pages: words) */
            vg_text(lb, x + 4, 224, VG_BOLD, VS_TCOL[c], VG_LEFT);
            vg_text(val, x + 4, 238, vg_text_width(val, VG_BIG) > 106 ? VG_BOLD : VG_BIG, c == ui.hot_col && ui.hot_t ? 0xFFFFFF : VS_HI, VG_LEFT);
            vg_rect(x + 4, 266, 100, 4, VS_SEP);
            if (r >= 0)
                vg_rect(x + 4, 266, (int)(r * 100 / 1000) + 1, 4, VS_TCOL[c]);
        }
        if (c < 3u)
            vg_rect(x + 114, 224, 1, 52, VS_SEP);
    }
}
static const vs_key VP_K[6] = {{"GLO", 0, VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                               {"STORE", VT("SOUND", "PRESET"), VA_STORE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static void vp_keys(void)
{
    int i, dirty = lnp_dirty();
    vp_pages();
    vg_rect(0, 280, 480, 1, VS_SEP);
    for (i = 0; i < 6; i++) {
        int a = i * 80, on = vs_down == i, red = VP_K[i].act == VA_STORE && dirty;
        int dd = (VP_K[i].act == VA_PGP && !vp_cur) || (VP_K[i].act == VA_PGN && vp_cur + 1u >= vp_n);   /* (QA D4) */
        if (!VP_K[i].cap || vs_dup(&VP_K[i]) || (VP_K[i].act == VA_STORE && !vp_store()))
            continue;                              /* (a place without an action: nothing drawn, UX Expert) */
        vg_rect(a + 2, 284, 76, 34, on ? (red ? VS_RE : VS_AM) : VS_BG2);
        if (!on)
            vg_frame(a + 2, 284, 76, 34, 1, red ? VS_RE : VP_K[i].act == VA_SAVE ? VS_HI : VS_MID);
        if (VP_K[i].sub) {
            vg_text(VP_K[i].cap, a + 40, 285, VG_BOLD, on ? 0x000000 : red ? VS_RE : VS_HI, VG_CENTER);
            vg_text(VP_K[i].sub, a + 40, 301, VG_SMALL, on ? 0x000000 : VS_DIM, VG_CENTER);
        } else {
            vg_text(VP_K[i].cap, a + 40, 293, VG_BOLD, on ? 0x000000 : dd ? VS_DIM : VS_HI, VG_CENTER);
        }
    }
}
static void vp_key(int i, int down)                /* (the control flow) F1-F6 on a sound page */
{
    uint32_t a = VP_K[i % 6].act;
    vs_down = down ? (int8_t)i : (int8_t)-1;
    if (a == VA_STORE && !vp_store())
        return;
    if (a == VA_STORE) {                           /* (QA VB-01, D-2, boceto) STORE / SOUND: the selected track's sound into
                                                    * its place in the song, as SOUNDS' STORE (twice; stopped only) */
        uint32_t t = song.sel, nn = is_drum(TSEL) ? lnp_drum_snd : lnp_tsnd[t % 3u];
        if (!down)
            return;
        if (lnp_cur == LNP_NONE || nn >= LNP_SNDS)
            ui_message(VT("NO SOUND PLACE", "NO PLACE"));
        else if (nn >= LNP_SND && is_drum(TSEL))
            ui_message("NO DRUMS IN 8-16");
        else if (!is_drum(TSEL)) {                 /* (QA VB-01 re-test) a sound's edits live in a USER sound: its own one,
                                                    * or (a factory sound) a new one, which the song's place then plays */
            uint32_t k = user_of(TSEL);
            char b[16];
            if (k >= UP_SLOTS)
                k = lnp_ufree();
            if (k >= UP_SLOTS) {
                ui_message("USER FULL");
            } else {
                str_cpy(b, user_of(TSEL) < UP_SLOTS ? "STORE " : "NEW ", sizeof b);
                up_slot_label(b + str_len(b), k);
                if (lnp_armed(0xD6u, b)) {
                    up_ui(2u, k);
                    if (up_used(k)) {
                        TSEL->user = (uint16_t)(k + 1u);
                        if (lnp_put_snd(nn, t) == 0)
                            lnp_snd_stored(nn, t);
                    }
                }
            }
        } else if (lnp_armed(0xD6u, "STORE")) {
            if (lnp_put_snd(nn, t) == 0) {
                lnp_snd_stored(nn, t);
                ui_message(nn >= LNP_SND ? "STORED AS ITS PRESET" : VT("SOUND STORED", "PRESET STORED"));
            } else
                ui_message("STORE FAILED");
        }
        ui.force = 1;
        return;
    }
    if (!down)
        return;
    vp_pages();
    if (a == VA_HOMEK)
        vq_put(VQ_TAP, B_HOME, 80, 0);
    else if (a == VA_PGP)
        vp_go(vp_cur ? vp_cur - 1u : 0u);
    else if (a == VA_PGN)
        vp_go(vp_cur + 1u);
    else if (a == VA_GLO || a == VA_SAVE)
        vs_act(a);
}
static int vp_summary(void)                         /* the middle is the family's rows (no graph of its own) */
{
    uint32_t g = cur_page()->graph;
    return g != GR_ADSR && g != GR_LFO && g != GR_SCALE && g != GR_LPAT && g != GR_LPBK && vp_prow(cur_page()) < 0;
}
static void vp_touch(int x, int y)                 /* a DOWN: a tab, or a row (EDIT's summary) */
{
    uint32_t k, tx;
    vp_pages();
    if (y >= 282) {                                /* (QA VB-29) the F row touched: as its key, pressed and let go */
        vp_key(x / 80, 1), vp_key(x / 80, 0);
        return;
    }
    if (y >= 40 && y < 68) {
        for (k = vp_tab0(), tx = vp_tabx(); k < vp_n; k++) {
            if (!vp_tab(k))
                continue;
            uint32_t tw = (uint32_t)vg_text_width(vp_title(&PAGES[vp_idx[k]]), VG_BOLD) + 20u;
            if ((uint32_t)x >= tx && (uint32_t)x < tx + tw) {
                vp_go(k);
                return;
            }
            tx += tw + 6u;
        }
    } else if (cur_page()->graph == GR_LPBK && x < 244 && y >= 72 && y < 72 + 6 * 24) {
        k = vp_pbk_first + (uint32_t)(y - 72) / 24u;   /* a pattern: under KNOB 1 */
        k = k < vp_pbk_n && (y - 72) / 24 < 5 ? vp_pbk_k[k] : LNP_NPAT;
        if (k < LNP_NPAT && k != lnp_pbk_sel)
            lnp_knob(GR_LPBK, 0, (int32_t)k - (int32_t)lnp_pbk_sel), ui.force = 1;
    } else if (y >= VP_PY && y < VP_PY + 2 * VP_PH && vp_prow(cur_page()) >= 0) {
        k = vp_tcur() + (uint32_t)(y >= VP_PY + VP_PH);   /* (2.7) the panel's other row, if it has knobs */
        if (k < vp_np)
            vp_go(k);
    } else if (y >= 72 && y < 216 && vp_summary()) {
        k = vp_row0() + (uint32_t)(y - 72) / 24u;
        vp_go(k);
    }
}
static void vp_draw(void)
{
    vp_pages();
    vp_head();
    if (cur_page()->graph == GR_ADSR)
        vp_env();
    else if (cur_page()->graph == GR_LFO)
        vp_lfo();
    else if (cur_page()->graph == GR_SCALE)
        vp_scale();
    else if (cur_page()->graph == GR_LPAT)
        vp_pat();
    else if (cur_page()->graph == GR_LPBK)
        vp_pbk();
    else if (vp_prow(cur_page()) >= 0)
        vp_panel();
    else
        vp_rows();
    if (LNP_PAGE(cur_page()))
        vg_knobs();                                /* (ARP PAT, PAT BANK: the core's columns) */
    else
        vp_knobs();
    vp_keys();
    if (ui.msg_t && !vs_vol && vs_msg_ok()) {
        vg_rect(0, 263, 480, 17, 0xFFFFFF);
        vg_text(ui.msg, 240, 263, VG_BOLD, 0x000000, VG_CENTER);
    }
}
