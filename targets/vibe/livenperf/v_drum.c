/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: the drums and the grooves, native (UX Expert's fifth set, approved by Jim 2026-12-16 10:30 UTC:
 * n-grid-1x.png, n-kit-1x.png). The drum track's GRID (16 steps a bar, 6 of the 16 sounds at a time, following SOUND;
 * a touch on a cell puts or takes a hit there), its KIT and SOUND (the 16 sounds 4 x 4 as the VIBE's pads, 1 bottom
 * left: a touch picks the sound and plays it), and GROOVES (SEQ: the list, the one under KNOB 1 previewed). The knobs'
 * labels and values are the ones the core draws (vg_col, LNP_COL_HOOK); a hit is written through the core's own knob
 * (KNOB 3, HIT), so the song's "not saved" and the undo stay the core's. */

static int vd_base(void)
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && vg_col[0].ok;
}
static int vd_on(void)                              /* GRID, KIT, SOUND */
{
    return vd_base() && on_drum_page() && song.sel == TRK_DRUM;
}
static int vr_on(void)                              /* GROOVES */
{
    return vd_base() && !on_drum_page() && cur_page()->graph == GR_LGRV;
}
static const vs_key VD_GK[6] = {{"GLO", 0, VA_GLO}, {"<BAR", 0, VA_PGP}, {"BAR>", 0, VA_PGN},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VD_KK[6] = {{"GLO", 0, VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VR_K[6] = {{"GLO", 0, VA_GLO}, {"GRID", 0, VA_SNDS}, {0, 0, VA_NONE},
                               {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key *vd_keys(void) { return vr_on() ? VR_K : drum_page ? VD_KK : VD_GK; }

static void vd_top(const char *what, uint32_t lv)  /* the header: pick, transport, REH, what, BPM */
{
    char b[8];
    int w;
    vs_pick(6, 4, lv, 2);
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    w = vg_text(lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD, lnp_show ? VS_RE : VS_AM, VG_LEFT);
    vg_text(what, 64 + w + 12, 10, VG_SMALL, VS_MID, VG_LEFT);
    fmt_int(b, (int32_t)bpm_div());
    w = vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - w - 46, 14, 6, 10, VS_RE);
    vg_rect(0, 37, 480, 1, VS_SEP);
}
static const char *const VD_TAB[3] = {"GRID", "DRUM KIT", VT("SOUND", "PRESET")};
static int vd_tab_x(uint32_t k) { return 10 + (int)k * 110; }
static void vd_tabs(const char *right)
{
    uint32_t k;
    for (k = 0; k < 3u; k++) {
        int x = vd_tab_x(k);
        if (k == drum_page)
            vg_rect(x, 42, 104, 25, VS_AM), vg_text(VD_TAB[k], x + 52, 46, VG_BOLD, 0x000000, VG_CENTER);
        else
            vg_frame(x, 42, 104, 25, 1, VS_SEP), vg_text(VD_TAB[k], x + 52, 46, VG_BOLD, VS_MID, VG_CENTER);
    }
    vg_text(right, 470, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static uint32_t vd_lvcol(uint32_t lv)              /* a hit by its level: a low one dimmer (UX Expert) */
{
    return lv == LV_HARD ? 0xFFE2B0 : lv == LV_SOFT ? 0xB07020 : lv == LV_GHOST ? 0x6A4A1C : VS_AM;
}

/* ---- GRID ---- */
#define VD_ROWS 6u
static uint8_t vd_first;
static uint32_t vd_len(void) { return (uint32_t)clamp(TDRUM->p[P_SLEN], 1, 64); }
static void vd_grid(void)
{
    uint32_t len = vd_len(), bar = drum_cursor / 16u, r, j, f;
    f = drum_lane < 2u ? 0u : drum_lane - 2u;
    f = f > DRUM_LANES - VD_ROWS ? DRUM_LANES - VD_ROWS : f;
    vd_first = (uint8_t)f;
    if (song.playing && TDRUM->seq_idx / 16u == bar)   /* the step playing: a green mark above its column */
        vg_rect(62 + (int)(TDRUM->seq_idx % 16u) * 26, 70, 24, 3, VS_GR);
    for (r = 0; r < VD_ROWS; r++) {
        uint32_t l = f + r;
        int y = 74 + (int)r * 24;
        if (l == drum_lane)
            vg_rect(0, y, 4, 22, VS_TCOL[3]);
        {
            char nm[10];
            uint32_t i;                            /* (too wide: the 5-letter name, in capitals) */
            str_cpy(nm, vg_text_width(LANE_NAME[l], VG_SMALL) > 50 ? LANE_SHORT[l] : LANE_NAME[l], sizeof nm);
            for (i = 0; nm[i]; i++)
                nm[i] = (char)(nm[i] >= 'a' && nm[i] <= 'z' ? nm[i] - 32 : nm[i]);
            vg_text(nm, 8, y + 3, VG_SMALL, pad_lit[l] ? 0xFFFFFF : l == drum_lane ? VS_HI : VS_MID, VG_LEFT);
        }
        for (j = 0; j < 16u; j++) {
            uint32_t p = bar * 16u + j;
            int x = 62 + (int)j * 26;
            const dstep_t *s;
            if (p >= len) {
                vg_frame(x, y, 24, 22, 1, 0x161616);
                continue;
            }
            s = &TDRUM->dstep[p];
            if (dstep_has(s, l)) {
                uint32_t rt = dstep_rat(s, l), k;
                vg_rect(x, y, 24, 22, vd_lvcol(dstep_lvl(s, l)));
                for (k = 0; k < rt; k++)           /* a ratchet: a notch per extra hit */
                    vg_rect(x + 3 + (int)k * 6, y + 3, 4, 3, 0x000000);
            } else {
                vg_rect(x, y, 24, 22, j % 4u == 0u ? 0x2A2016 : 0x1A140E);
            }
            if (p == drum_cursor && l == drum_lane)
                vg_frame(x - 1, y - 1, 26, 24, 2, 0xFFFFFF);
        }
    }
}
static void vd_grid_touch(int x, int y)
{
    uint32_t len = vd_len(), l, p;
    if (y < 72 || y >= 72 + (int)VD_ROWS * 24)
        return;
    l = vd_first + (uint32_t)(y - 72) / 24u;
    if (l >= DRUM_LANES)
        return;
    if (x < 60) {                                  /* the name: that sound, heard */
        if (l != drum_lane)
            drum_hear(l);
        drum_lane = (uint8_t)l, ui.force = 1;
        return;
    }
    p = drum_cursor / 16u * 16u + (uint32_t)(x - 62) / 26u;
    if (p >= len || x >= 62 + 16 * 26)
        return;
    drum_lane = (uint8_t)l, drum_cursor = (uint8_t)p, ui.force = 1;
    vq_put(VQ_ENC, EN_K3, (int16_t)(dstep_has(&TDRUM->dstep[p], l) ? -256 : 256), 0);   /* (the core's HIT) */
}
static void vd_bar(int d)                          /* <BAR BAR>: the bar of 16 steps, the cursor's place kept */
{
    uint32_t len = vd_len(), bars = (len + 15u) / 16u, b = drum_cursor / 16u, idx;
    b = (b + (d > 0 ? 1u : bars - 1u)) % bars;
    idx = b * 16u + drum_cursor % 16u;
    drum_cursor = (uint8_t)(idx < len ? idx : len - 1u);
    ui.force = 1;
}

/* ---- KIT, SOUND: the 16 sounds as the pads ---- */
static void vd_cells(void)
{
    uint32_t i;
    for (i = 0; i < DRUM_LANES; i++) {
        int x = 6 + (int)(i % 4u) * 118, y = 72 + (int)(i < 8u ? 2u + i / 4u : (i - 8u) / 4u) * 36;
        /* (QA VB-11) as the VIBE's pads (livenperf.c, VIBE_EV_PAD): 9-12 and 13-16 above, 1-4 and 5-8 below */
        int sel = i == drum_lane;
        char b[20];
        vg_rect(x, y, 112, 32, pad_lit[i] ? VS_AM : sel ? 0x2A1A10 : 0x141414);
        vg_frame(x, y, 112, 32, sel ? 2 : 1, sel ? VS_RE : VS_SEP);
        fmt_int(b, (int32_t)i + 1);
        vg_text(b, x + 8, y + 8, VG_SMALL, pad_lit[i] ? 0x000000 : VS_DIM, VG_LEFT);
        str_cpy(b, LANE_NAME[i], sizeof b);
        vg_text(b, x + 30, y + 8, VG_SMALL, pad_lit[i] ? 0x000000 : sel ? VS_HI : VS_MID, VG_LEFT);
        if (drum_page == 2u && (drum_tune[i] || drum_dec[i]))
            vg_rect(x + 102, y + 4, 6, 6, VS_AM);  /* (tuned or shortened / lengthened) */
    }
}
static void vd_cells_touch(int x, int y)
{
    uint32_t c, r, l;
    if (y < 72 || y >= 216 || x < 6 || x >= 6 + 4 * 118)
        return;
    c = (uint32_t)(x - 6) / 118u, r = (uint32_t)(y - 72) / 36u, l = (r < 2u ? 8u + r * 4u : (r - 2u) * 4u) + c;
    drum_lane = (uint8_t)l, ui.force = 1;
    drum_hear(l);
}

/* ---- GROOVES ---- */
static uint8_t vr_first;
static void vr_preview(uint32_t g, int x0, int y0, int w0, int h0)   /* a groove's cells, its sounds in use a row each */
{
    uint32_t cell[DRUM_LANES][4], div = 2, len = lnp_groove_cells(g, cell, &div), l, i, n = 0, rh, w;
    int y = y0;
    vg_frame(x0, y0, w0, h0, 1, VS_SEP);
    if (!len) {
        vg_text("EMPTY", x0 + w0 / 2, y0 + h0 / 2 - 8, VG_SMALL, VS_DIM, VG_CENTER);
        return;
    }
    for (l = 0; l < DRUM_LANES; l++)
        n += (cell[l][0] | cell[l][1] | cell[l][2] | cell[l][3]) != 0u;
    rh = n ? (uint32_t)(h0 - 8) / n : 1u;
    rh = rh > 22u ? 22u : rh;
    w = (uint32_t)(w0 - 8) / (len > 16u ? (len + 15u) / 16u * 16u : 16u);
    y += 4;
    for (l = 0; l < DRUM_LANES; l++) {
        if (!(cell[l][0] | cell[l][1] | cell[l][2] | cell[l][3]))
            continue;
        for (i = 0; i < len; i++) {
            uint32_t v = LNP_CELL(cell, l, i);
            vg_rect(x0 + 4 + (int)(i * w), y, (int)(w > 3u ? w - 1u : w), (int)(rh > 2u ? rh - 2u : 1u),
                    v == 3u ? 0xFFE2B0 : v == 2u ? VS_AM : v ? 0xB07020 : i % 4u == 0u ? 0x2A2016 : 0x1A140E);
        }
        y += (int)rh;
    }
}
static void vr_draw_mid(void)
{
    uint32_t n = LNP_NGALL, sel = lnp_grv_sel, r;
    int f = (int)sel - 1 - 2;
    char b[24];
    f = f < 0 ? 0 : f > (int)n - 6 ? (int)n - 6 : f;
    vr_first = (uint8_t)f;
    for (r = 0; r < 6u && (uint32_t)f + r < n; r++) {
        uint32_t g = (uint32_t)f + r + 1u, cell[DRUM_LANES][4], div = 2, len = lnp_groove_cells(g, cell, &div);
        int y = 72 + (int)r * 24, on = g == sel;
        if (on)
            vg_rect(0, y, 244, 23, VS_AM);
        lnp_groove_name(g, b);
        vg_text(b, 10, y + 4, VG_MED, on ? 0x000000 : g > LNP_NGROOVE ? VS_AM : VS_HI, VG_LEFT);
        if (len) {
            fmt_int(b, (int32_t)len);
            str_cpy(b + str_len(b), " X ", 4);
            str_cpy(b + str_len(b), N_SDIV[div % NELEM(N_SDIV)], 6);
        } else {
            str_cpy(b, "EMPTY", sizeof b);
        }
        vg_text(b, 236, y + 5, VG_SMALL, on ? 0x000000 : VS_DIM, VG_RIGHT);
    }
    vr_preview(sel, 254, 72, 216, 140);
}
static void vr_touch(int x, int y)
{
    if (x < 244 && y >= 72 && y < 72 + 6 * 24) {
        uint32_t g = vr_first + (uint32_t)(y - 72) / 24u + 1u;
        if (g <= LNP_NGALL && g != lnp_grv_sel)
            lnp_knob(GR_LGRV, 0, (int32_t)g - (int32_t)lnp_grv_sel), ui.force = 1;
    }
}

static void vd_draw(void)
{
    const char *sub[6] = {0, 0, 0, 0, 0, 0};
    char b[32];
    if (vr_on()) {
        uint32_t n = LNP_NGALL;
        vd_top("GROOVES", lnp_pick_lv());
        vg_rect(10, 42, 104, 25, VS_AM), vg_text("GROOVES", 62, 46, VG_BOLD, 0x000000, VG_CENTER);
        fmt_int(b, (int32_t)lnp_grv_sel);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)n);
        str_cpy(b + str_len(b), "   K6 SEQ", 10);
        vg_text(b, 470, 46, VG_SMALL, VS_MID, VG_RIGHT);
        vg_rect(0, 68, 480, 1, VS_SEP);
        vr_draw_mid();
    } else {
        uint32_t kit = drum_kit();
        vd_top("DRUMS  DR", lnp_pick_lv());
        if (!drum_page) {
            uint32_t len = vd_len();
            lnp_grid_title(b);
            if (str_eq(b, "GRV --"))               /* (no groove in the steps: nothing, UX) */
                b[0] = 0;
            if (len > 16u) {                       /* (more than a bar: which one, UX Expert) */
                str_cpy(b + str_len(b), "  ", 3);
                fmt_int(b + str_len(b), (int32_t)(drum_cursor / 16u) + 1);
                str_cpy(b + str_len(b), "/", 2);
                fmt_int(b + str_len(b), (int32_t)((len + 15u) / 16u));
            }
            vd_tabs(b);
            vd_grid();
        } else {
            str_cpy(b, "KIT ", sizeof b);
            fmt_int(b + 4, (int32_t)kit + 1);
            vd_tabs(b);
            vd_cells();
        }
    }
    vg_knobs();
    vn_keys_draw(vd_keys(), sub, !vr_on() && !drum_page && vd_len() <= 16u ? 6u : 0u);   /* (QA D4: one bar, <BAR BAR> do nothing) */
    vn_msg();
}
static void vd_key(int i)                          /* (the control flow) */
{
    uint32_t a = vd_keys()[i % 6].act;
    if (a == VA_GLO)
        vs_act(VA_GLO);
    else if (a == VA_SNDS)                         /* GROOVES: SEQ again, the GRID */
        vq_put(VQ_TAP, B_SEQ, 80, 0);
    else if ((a == VA_PGP || a == VA_PGN) && !drum_page)
        vd_bar(a == VA_PGN ? 1 : -1);
    else if (a == VA_PGP || a == VA_PGN)
        vq_put(VQ_ENC, EN_SELECT, (int16_t)(a == VA_PGN ? 256 : -256), 0);
}
static void vd_touch(int x, int y)
{
    if (y >= 282) {
        vd_key(x / 80);
    } else if (vr_on()) {
        vr_touch(x, y);
    } else if (y >= 40 && y < 68) {                /* a tab: GRID, DRUM KIT, SOUND (as SEQ / EDIT walk them) */
        uint32_t k;
        for (k = 0; k < 3u; k++)
            if (x >= vd_tab_x(k) && x < vd_tab_x(k) + 104 && k != drum_page)
                drum_page = (uint8_t)k, ui.msg_t = 0, ui.force = 1;
    } else if (!drum_page) {
        vd_grid_touch(x, y);
    } else {
        vd_cells_touch(x, y);
    }
}
