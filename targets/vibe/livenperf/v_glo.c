/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: GLO, native (UX Expert's n-glo-1x.png, n-glo-list-1x.png, n-glo-index-1x.png, approved by Jim
 * 2026-12-16). The strip "<  TITLE  k/n  >" (the arrows the pages, the title the INDEX); a page of settings as four rows,
 * one a knob (its label, its value large); PEDAL MAP, REMOTE MAP, FADERS as lists; the INDEX of the pages in two columns
 * (KNOB 1 walks it, DATA opens, Back closes). F1 GLO (out), F2 < PAGE, F3 PAGE >, F4 INDEX. CALIB, LIGHTS and USB are
 * the FM-1's: not shown here. The knobs' labels and values are the ones the core draws (draw_column, LNP_COL_HOOK);
 * until the core has that hook nothing is captured, and GLO stays the FM-1 picture. */

/* (vg_col, the columns as the core last drew them: declared in v_page.c) */
static void v_col_hook(unsigned int c, const char *lb, const char *val, const char *un, unsigned int vc)
{
    if (c >= 4u)
        return;
    str_cpy(vg_col[c].lb, lb ? lb : "", sizeof vg_col[c].lb);
    str_cpy(vg_col[c].val, val ? val : "", sizeof vg_col[c].val);
    str_cpy(vg_col[c].un, un ? un : "", sizeof vg_col[c].un);
    vg_col[c].vc = (uint16_t)vc;
    vg_col[c].ok = 1;
}
static uint8_t vg_isel;                  /* the INDEX open; its row */
#include "../../i18n/lnp_i18n_page.c"             /* (i18n) the LANGUAGE page: lgp_* (nothing with LNP_LANG 0) */
#include "v_wifi.c"                                /* the editor on the box: vwf_* (nothing on a host without it) */
#if __has_include("v_media.c")                     /* (Port C) FILES: a page of GLO's own, before INFO (v_media.c) */
#define VG_FILES 1
static int vm_files_here(void), vm_files_on(void), vm_files_sub(void);
static void vm_files_open(int on), vm_files_draw(void), vm_files_key(int i);
static const vs_key *vm_files_keys(void);
#else
#define VG_FILES 0
#define vm_files_here() 0
#define vm_files_on() 0
#define vm_files_sub() 0
#endif
#define VG_FP 0xFFu                                /* (vg_pg: the FILES page) */

static int vg_on(void)
{
    const page_t *pg = cur_page();
    if (!vg_col[0].ok || !(!lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && pg->fam == FAM_GLO)) {
#if LNP_LANG
        lgp_open(0);
#endif
        vwf_open(0);
        return vg_index = 0, 0;
    }
    return 1;
}
static const vs_key VG_K[6] = {{"GLO", "EXIT", VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                               {"INDEX", 0, VA_NAME}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static const vs_key VG_IK[6] = {{"GLO", "EXIT", VA_GLO}, {0, 0, VA_NONE}, {0, 0, VA_NONE},
                                {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
static vs_key VG_MK[6] = {{"GLO", "EXIT", VA_GLO}, {"<PAGE", 0, VA_PGP}, {"PAGE>", 0, VA_PGN},
                          {"INDEX", 0, VA_NAME}, {"DIN OUT", 0, VA_THRU}, {"PEDAL", 0, VA_PEDAL}};
static int vg_midi_pg(void)                        /* MIDI OPTIONS (beside the core's OUT), where the host has a DIN port, or a controller's pedal */
{
    return (v_din || v_ped) && cur_page()->graph == GR_LMIDI;
}
static const vs_key *vg_keys(void)
{
#if VG_FILES
    if (vm_files_on())
        return vm_files_keys();
#endif
    if (!vg_index && vg_midi_pg()) {
        static const vs_key din = {"DIN OUT", 0, VA_THRU}, ped = {"PEDAL", 0, VA_PEDAL}, no = {0, 0, VA_NONE};
        VG_MK[4] = v_din ? din : no, VG_MK[5] = v_ped ? ped : no;
        if (v_din)
            VG_MK[4].sub = V_THRU_N[v_thru % 3u];
        if (v_ped)
            VG_MK[5].cap = LGC("KEY", "PEDAL"),    /* (i18n: the foot's, not the hi-hat's drum) */
            VG_MK[5].sub = v_pedal & 1u ? LGC("KEY", "SUSTAIN") : V_PEDAL_N[0];
        return VG_MK;
    }
    if (!vg_index && vwf_on) {
        static vs_key k[6];
        memcpy(k, VG_K, sizeof k);
        k[4].cap = "WI-FI", k[4].sub = vwf_run ? "ON" : "OFF", k[4].act = VA_WIFI;
        return k;
    }
    if (!vg_index && v_fws && cur_page()->graph == GR_LINFO
#if LNP_LANG
        && !lgp_on                                 /* (LANGUAGE lies over INFO) */
#endif
        ) {   /* (stopped only: LIVEnPERF is left) */
        static vs_key k[6];
        memcpy(k, VG_K, sizeof k);
        k[5].cap = "FIRMWARE", k[5].sub = song.playing ? "STOP FIRST" : "OTHERS", k[5].act = VA_FWS;
        return k;
    }
    return vg_index ? VG_IK : VG_K;
}

#define VG_NS_FWS (0xA00u << 16)                    /* FIRMWARE's question (lnp_seq.h LNP_NS_*: whose NOT SAVED it is) */
#define VG_MAXP 15u
static uint8_t vg_pg[VG_MAXP];
static uint32_t vg_np, vg_cp, vg_fp = VG_MAXP;      /* vg_fp: where FILES is (VG_MAXP: none) */
#if LNP_LANG
static uint32_t vg_lp = VG_MAXP;                    /* where LANGUAGE is, after all of them (i18n) */
#else
#define vg_lp VG_MAXP
#endif
static uint32_t vg_wp = VG_MAXP;                    /* where WI-FI is, before LANGUAGE (VG_MAXP: none) */
static void vg_pages(void)                         /* GLO's pages, as SELECT walks them */
{
    uint32_t i;
    vg_np = vg_cp = 0;
    for (i = 0; i < NPAGES && vg_np < VG_MAXP; i++) {
        uint32_t o = i;
        if (PAGES[o].fam != FAM_GLO || PAGES[o].scope == SC_SONG || PAGES[o].scope == SC_DRUM ||
            (o != ui.page && !page_shown(&PAGES[o])) || lnp_level(&PAGES[o]) != lnp_level(cur_page()))
            continue;
        if (o == ui.page)
            vg_cp = vg_np;
        vg_pg[vg_np++] = (uint8_t)o;
    }
    vg_fp = VG_MAXP;
#if VG_FILES
    if (vg_np && vg_np < VG_MAXP) {                /* FILES before INFO (or last); the core stays on the page before it */
        uint32_t f = vg_np, j;
        for (j = 0; j < vg_np; j++)
            if (PAGES[vg_pg[j]].graph == GR_LINFO)
                f = j;
        if (f) {
            for (j = vg_np; j > f; j--)
                vg_pg[j] = vg_pg[j - 1u];
            vg_pg[f] = (uint8_t)VG_FP, vg_np++, vg_fp = f;
            if (vm_files_here())
                vg_cp = f;
            else if (vg_cp >= f)
                vg_cp++;
        }
    }
#endif
    vg_wp = VG_MAXP;
    if (vwf_here() && vg_np && vg_np < VG_MAXP) {  /* (as LANGUAGE: the core stays on the last of its own) */
        vg_pg[vg_np] = (uint8_t)VG_FP, vg_wp = vg_np++;
        if (vwf_on)
            vg_cp = vg_wp;
    }
#if LNP_LANG
    vg_lp = VG_MAXP;
    if (vg_np && vg_np < VG_MAXP) {                /* the last; the core stays on the page before it */
        vg_pg[vg_np] = (uint8_t)VG_FP, vg_lp = vg_np++;
        if (lgp_on)
            vg_cp = vg_lp;
    }
#endif
}
static uint32_t vg_core(uint32_t k) { k = k == vg_lp ? k - 1u : k; k = k == vg_wp ? k - 1u : k; return k > vg_fp ? k - 1u : k; }   /* list position -> the core's walk */
static const char *vg_title(uint32_t k)            /* page k's (0..) title, as the footer names it */
{
    const char *t;
    if (k == vg_fp)
        return "FILES";
    if (k == vg_wp)
        return "WI-FI";
    if (k == vg_lp)
        return "LANGUAGE";
#if LNP_V23
    {                                              /* (2.3) by the page's place among all of GLO's, not by the walk's:
                                                    * PLAYER CH hidden with MULTI OFF (QA V23-02, LNP_TCH_HIDE) */
        uint32_t a, n, i = lnp_glo_idx(PAGES[vg_pg[k % VG_MAXP]].graph, &a, &n);
        t = i < NELEM(LNP_GLO_TI) ? LNP_GLO_TI[i] : PAGES[vg_pg[k % VG_MAXP]].title;
    }
#else
    t = vg_core(k) < NELEM(LNP_GLO_TI) ? LNP_GLO_TI[vg_core(k)] : PAGES[vg_pg[k % VG_MAXP]].title;
#endif
    return str_eq(t, "LIGHTS + AUDIO") ? "AUDIO" : t;   /* (no LIGHTS on a VIBE: UX Expert) */
}
static void vg_go(uint32_t k)
{
    uint32_t c = vg_cp == vg_fp ? vg_fp - 1u : vg_core(vg_cp), t = k == vg_fp ? vg_fp - 1u : vg_core(k);
    if (k >= vg_np || k == vg_cp)
        return;
#if VG_FILES
    vm_files_open(k == vg_fp);                     /* (FILES: the core on the page before it) */
#endif
    lgp_open(k == vg_lp);
    vwf_open(k == vg_wp);
    if (t != c)
        lnp_page_step((int32_t)t - (int32_t)c);
    ui.force = 1;
}
/* (QA VB-09, VB-10) GLO EXIT, MENU in GLO: out of GLO, as the unit's HOME there (the top: STAGE). GLO itself, tapped
 * in GLO, is the core's next page: not an exit */
static void vg_exit(void)
{
#if VG_FILES
    if (vm_files_here())
        vm_files_open(0);
#endif
    vg_index = 0;
    vq_put(VQ_TAP, B_HOME, 80, 0);
    ui.force = 1;
}
static int vg_hidden(uint32_t c)                   /* (UX Expert, Jim: the FM-1's own, nothing on a VIBE) */
{
    const char *lb = vg_col[c].lb;
    return str_eq(lb, "CALIB") || str_eq(lb, "LIGHTS") || str_eq(lb, "USB") || str_eq(lb, "BATT") ||
           str_eq(lb, "LEFT");                     /* (QA VB-05: DEVICE SETUP's action, RESET, is no longer hidden) */
}
static void vg_head(void)
{
    char b[16];
    int w;
    vs_pick(6, 4, 0, 2);
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    w = vg_text(lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD, lnp_show ? VS_RE : VS_AM, VG_LEFT);
    vg_text("GLO", 64 + w + 12, 10, VG_SMALL, VS_MID, VG_LEFT);
    fmt_int(b, (int32_t)bpm_div());
    w = vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - w - 46, 14, 6, 10, VS_RE);   /* (QA D11) */
    vg_rect(0, 37, 480, 1, VS_SEP);
    vg_pages();
    vg_rect(0, 40, 480, 27, VS_BG2);
    if (!vg_index) {                               /* (the INDEX: no arrows, "12 PAGES") */
        vg_text("<", 16, 44, VG_BOLD, vg_cp ? VS_HI : VS_SEP, VG_CENTER);
        vg_text(">", 464, 44, VG_BOLD, vg_cp + 1u < vg_np ? VS_HI : VS_SEP, VG_CENTER);
    }
    vg_text(vg_index ? "INDEX" : vg_title(vg_cp), 240, 44, VG_BOLD, VS_HI, VG_CENTER);
    if (vg_index) {
        fmt_int(b, (int32_t)vg_np);
        str_cpy(b + str_len(b), " PAGES", 8);
    } else {
        fmt_int(b, (int32_t)vg_cp + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)vg_np);
    }
    vg_text(b, 440, 46, VG_SMALL, VS_MID, VG_RIGHT);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static void vg_whole(char *v)                      /* "74.0%" to "74%" (UX: the drums' LEVEL) */
{
    char *d = v;
    while (*d && *d != '.')
        d++;
    if (*d)
        str_cpy(d, "%", 2);
}
static void vg_knobs(void)                         /* the four values as the core draws them */
{
    int c;
    vg_rect(0, 220, 480, 1, VS_SEP);
    for (c = 0; c < 4; c++) {
        char v[20];
        int hid = vg_hidden((uint32_t)c) ||        /* (UX 2.5: DRUM's SAVE, nothing until KNOB 4 picks RESET) */
                  (c == 3 && !vg_col[c].val[0] && ((vd_on() && !vr_on() && drum_page == 2u) || vr_on()));   /* (GROOVE too) */
        str_cpy(v, str_eq(vg_col[c].val, "CALIB") ? "---" : vg_col[c].val, sizeof v);   /* (CALIB: not a VIBE's) */
        if (((vg_col[c].un[0] >= 'A' && vg_col[c].un[0] <= 'Z') || (vd_on() && str_eq(vg_col[c].un, "dB"))) && v[0] && str_len(v) + 1u < sizeof v)
            str_cpy(v + str_len(v), " ", 2);       /* (UX 2.3: a word, "USER 3 EMPTY"; a unit stays on: "80%") */
        if (vg_col[c].un[0] && str_len(v) + str_len(vg_col[c].un) < sizeof v)
            str_cpy(v + str_len(v), vg_col[c].un, sizeof v - str_len(v));
        if (c == 2 && (vr_on() || vd_on()) && str_eq(vg_col[c].un, "%"))
            vg_whole(v);
        {
            uint32_t i;                            /* (the FM-1's small names, "kick": capitals here) */
            for (i = 0; vd_on() && v[i]; i++)
                v[i] = (char)(v[i] >= 'a' && v[i] <= 'z' ? v[i] - 32 : v[i]);
        }
        if (vd_on() && !vr_on() && !(c == 3 && lnp_kin() == LNP_KP_MORE))   /* (2.5: NAME, COPY, DELETE are words) */
            (void)(str_eq(vg_col[c].lb, "LEVEL") ? 0 : VR(vg_col[c].lb)), (void)VR(v);   /* (i18n, UX: the drums' parameters, their names: English everywhere) */
        if (c == 2 && vr_on() && v_left_on()) {   /* (GROOVE: a translated controller's KNOB 3 is the tempo) */
            fmt_int(v, song.g[G_BPM]);
            vn_knob4(VS_CX[c], "BPM", v, VS_TCOL[c], 1, 0);
            continue;
        }
        vn_knob4(VS_CX[c], hid ? "" : vg_col[c].lb, hid ? "" : v, VS_TCOL[c], vg_col[c].ok && !hid, c == 3);
    }
}

static void vg_page_help(uint32_t g, int y);

/* the lists: PEDAL MAP, REMOTE MAP, FADERS */
static uint8_t vg_first;
static uint32_t vg_list_n(uint32_t g) { return g == GR_LPED ? LNP_PA : g == GR_LRMT ? LNP_RC : 8u; }
static uint32_t vg_list_sel(uint32_t g) { return g == GR_LPED ? lnp_pact : g == GR_LRMT ? lnp_rsel : lnp_fsel; }
static void vg_list(uint32_t g)
{
    uint32_t n = vg_list_n(g), sel = vg_list_sel(g), r;
    int f = (int)sel - 2;
    f = f < 0 ? 0 : f > (int)n - 6 ? (int)n - 6 : f;
    vg_first = (uint8_t)f;
    if ((g == GR_LPED && !lnp_mch) || (g == GR_LRMT && !lnp_cch)) {
        vg_page_help(g, 100);                     /* (the core's words: the channel is off, where to set it) */
        return;
    }
    for (r = 0; r < 6u && (uint32_t)f + r < n; r++) {
        uint32_t i = (uint32_t)f + r, on = i == sel, off = 0;
        int y = 72 + (int)r * 24;
        char tag[4], b[16], c3[16];
        const char *nm;
        c3[0] = 0;
        if (on)
            vg_rect(0, y, 480, 23, VS_AM);
        fmt_int(tag, (int32_t)i + 1);
        if (g == GR_LPED) {
            nm = LNP_PAN[i];
            lnp_code_lbl(b, lnp_ped[i]);
            off = lnp_ped[i] == LNP_PED_OFF;
        } else if (g == GR_LRMT) {
            nm = LNP_RCN[i];
            lnp_rmt_code(b, lnp_rc[i], 0);
            off = lnp_rc[i] == LNP_PED_OFF;
            if (lnp_rch[i] && !off)
                str_cpy(c3, "CH ", sizeof c3), fmt_int(c3 + 3, lnp_rch[i]);
        } else {
            uint32_t d = lnp_fd_dest(i);
            tag[0] = (char)('A' + i / 4u), tag[1] = (char)('1' + i % 4u), tag[2] = 0;
            nm = LNP_FDN[d];
            off = d == LNP_FD_OFF;
            str_cpy(b, LNP_FD_TRK(d) ? LNP_FTN[lnp_fd_trk(i)] : "", sizeof b);
            if (d == LNP_FD_CC)
                str_cpy(b, "CC ", sizeof b), fmt_int(b + 3, lnp_fd_arg(i));
            if (d == LNP_FD_PARAM && lnp_fd_pdesc(i))
                str_cpy(c3, lnp_fd_pdesc(i)->label, sizeof c3);
        }
        vg_text(tag, 20, y + 4, VG_BOLD, on ? 0x000000 : VS_MID, VG_LEFT);
        vg_text(nm, 56, y + 4, VG_MED, on ? 0x000000 : off ? VS_DIM : VS_HI, VG_LEFT);
        vg_text(b, 300, y + 4, VG_MED, on ? 0x000000 : off ? VS_DIM : VS_AM, VG_LEFT);
        if (c3[0])
            vg_text(c3, 470, y + 4, VG_SMALL, on ? 0x000000 : VS_MID, VG_RIGHT);
    }
}

/* the core's help (lnp_glo_help): a knob's lines joined, or the page's (knob 0xFF) one by one */
static int vg_help(uint32_t g, uint32_t knob, char *out, uint32_t n)
{
    uint32_t k;
    const char *t;
    lnp_gh_t m;
    out[0] = 0;
    for (k = 0; (t = lnp_glo_help(g, k, &m)) != 0 && k < 16u; k++) {
        uint32_t l = str_len(out);
        if (m.knob != knob)
            continue;
        while (*t && (*t < ' ' || *t > '~'))         /* (the FM-1 font's own marks: not here) */
            t++;
        if (str_eq(t, "THE REST: HOLD SAVE")) {   /* (2.5.1, UX: under SAVING, whole, by the VIBE's key) */
            str_cpy(out + l, l ? "  THE REST: HOLD DATA PUSH" : "THE REST: HOLD DATA PUSH", n - l);
            continue;
        }
        {
            uint32_t i;                            /* "QUANT: ..." under QUANT: the words after the name */
            for (i = 0; t[i] && i < 12u && t[i] != ':'; i++)
                ;
            if (t[i] == ':' && t[i + 1] == ' ')
                t += i + 2;
        }
        if (l && l + 1u < n)
            out[l++] = ' ', out[l] = 0;
        str_cpy(out + l, t, n - l);
    }
    return out[0] != 0;
}
static void vg_page_help(uint32_t g, int y)     /* the page's lines, centred, from y */
{
    uint32_t k;
    const char *t;
    lnp_gh_t m;
    for (k = 0; (t = lnp_glo_help(g, k, &m)) != 0 && k < 16u; k++)
        if (m.knob == 0xFFu)
            vg_text(t, 240, y, VG_SMALL, m.tone >= 4 ? VS_HI : VS_MID, VG_CENTER), y += 18;
}

/* a page of settings: a row a knob, the core's help under its label */
static void vg_rows(void)
{
    int c, r = 0;
    for (c = 0; c < 4; c++) {
        int y = 72 + r * 36;
        char v[20];
        if (!vg_col[c].ok || !vg_col[c].lb[0] || vg_hidden((uint32_t)c))
            continue;
        str_cpy(v, str_eq(vg_col[c].val, "CALIB") ? "---" : vg_col[c].val, sizeof v);   /* (CALIB: not a VIBE's) */
        if (vg_col[c].un[0] >= 'A' && vg_col[c].un[0] <= 'Z' && v[0] && str_len(v) + 1u < sizeof v)
            str_cpy(v + str_len(v), " ", 2);       /* (UX 2.3: a word, "USER 3 EMPTY"; a unit stays on: "80%") */
        if (vg_col[c].un[0] && str_len(v) + str_len(vg_col[c].un) < sizeof v)
            str_cpy(v + str_len(v), vg_col[c].un, sizeof v - str_len(v));
        vg_rect(4, y + 4, 4, 28, VS_TCOL[c]);
        if (str_eq(vg_col[c].lb, "COLOR") && !str_eq(vg_col[c].val, "--"))   /* (the colour it names, UX) */
            vg_rect(470 - vg_text_width(v, VG_BIG) - 22, y + 8, 14, 20, vs_565(vg_col[c].vc));
        {
            char h[LG_HELP];
            const char *lb = c == 3 && str_eq(vg_col[c].lb, "SAVE") ? "ENTER" : vg_col[c].lb;   /* (as vn_knob4: one name) */
            int vw = vg_text(v, 470, y + 2, VG_BIG, str_eq(vg_col[c].lb, "COLOR") && !str_eq(vg_col[c].val, "--") ? vs_565(vg_col[c].vc) : VS_HI, VG_RIGHT);
            if (vg_help(cur_page()->graph, (uint32_t)c, h, sizeof h)) {
                int room = 470 - vw - 16 - 16;
                lg_fit(h, room);                   /* (i18n: in the language, then cut; else as it was) */
                while (str_len(h) > 3u && vg_text_width(h, VG_SMALL) > room)   /* (too long: cut, with "..") */
                    h[str_len(h) - 3u] = '.', h[str_len(h) - 2u] = '.', h[str_len(h) - 1u] = 0;
                vg_text(lb, 16, y + 2, VG_BOLD, VS_TCOL[c], VG_LEFT);
                vg_text(h, 16, y + 19, VG_SMALL, VS_MID, VG_LEFT);
            } else {
                vg_text(lb, 16, y + 10, VG_BOLD, VS_TCOL[c], VG_LEFT);
            }
        }
        if (c < 3)
            vg_rect(16, y + 35, 456, 1, VS_SEP);
        r++;
    }
}

/* INFO: the version; the credits are the core's (asked of Core: lnp_glo_help, and INFO's lines) */
static void vg_info(void)
{
    vg_text("LIVEnPERF", 16, 80, VG_BIG, VS_HI, VG_LEFT);
    vg_text(lnp_version(), 16, 116, VG_BOLD, VS_AM, VG_LEFT);
    vg_text("VIBE", 16, 142, VG_BOLD, VS_MID, VG_LEFT);
    vg_text("GPL-3.0", 464, 142, VG_BOLD, VS_DIM, VG_RIGHT);
    {
        uint32_t k;
        const char *t;
        for (k = 0; (t = lnp_glo_help(GR_LINFO, k, 0)) != 0 && k < 6u; k++)   /* the credits, the core's */
            vg_text(t, 16, 168 + (int)k * 16, VG_SMALL, k ? VS_MID : VS_HI, VG_LEFT);
    }
}

/* the INDEX (two columns; 7 rows a little closer with FILES's 13th page) */
static uint32_t vg_in(void) { return vg_np + (v_left_on() && !lnp_show); }   /* (its last: HELP, where the controller's HOME is Back; UX) */
static uint32_t vg_ir(void) { return vg_in() > 12u ? (vg_in() + 1u) / 2u : 6u; }
static int vg_ih(void) { return vg_ir() > 7u ? 18 : vg_ir() > 6u ? 21 : 24; }
static void vg_idx_draw(void)
{
    uint32_t k, r = vg_ir();
    for (k = 0; k < vg_in(); k++) {
        int x = k < r ? 6 : 246, y = 72 + (int)(k % r) * vg_ih(), on = k == vg_isel;
        char b[4];
        if (on)
            vg_rect(x, y, 228, vg_ih() - 1, VS_AM);
        fmt_int(b, (int32_t)k + 1);
        y -= vg_ih() < 20 ? 3 : 0;                 /* (16 of them: closer) */
        vg_text(b, x + 22, y + 4, VG_BOLD, on ? 0x000000 : VS_MID, VG_RIGHT);
        vg_text(k < vg_np ? vg_title(k) : "HELP", x + 32, y + 4, VG_MED, on ? 0x000000 : k == vg_cp ? VS_AM : VS_HI, VG_LEFT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    {
        char v[8];
        fmt_int(v, (int32_t)vg_isel + 1);
        str_cpy(v + str_len(v), "/", 2);
        fmt_int(v + str_len(v), (int32_t)vg_in());
        vn_knob4(VS_CX[0], "PAGE", v, VS_TCOL[0], 1, 0);
        vg_rect(VS_CX[0] + 4, 266, 100, 3, VS_SEP);
        vg_rect(VS_CX[0] + 4, 266, (int)((vg_isel + 1u) * 100u / (vg_in() ? vg_in() : 1u)), 3, VS_TCOL[0]);
        vn_knob4(VS_CX[1], "", "", VS_TCOL[1], 0, 0);
        vn_knob4(VS_CX[2], "", "", VS_TCOL[2], 0, 0);
        vn_knob4(VS_CX[3], "SAVE", "OPEN", VS_TCOL[3], 1, 1);
    }
}

static void vg_draw(void)
{
    const char *sub[6] = {0, 0, 0, 0, 0, 0};
    uint32_t g = cur_page()->graph;
#if LNP_LANG
    lg_off = lgp_on && !vg_index;                  /* (LANGUAGE itself stays in English) */
#endif
#if VG_FILES
    if (vm_files_on()) {                           /* (FILES: the strip GLO's on its first screen, then its own) */
        if (!vm_files_sub())
            vg_head();
        vm_files_draw();
    } else
#endif
    {
    vg_head();
    if (vg_index) {
        vg_idx_draw();
    } else if (vwf_on) {
        vwf_draw();
    } else if (lgp_on) {
        lgp_draw();
    } else {
        if (g == GR_LPED || g == GR_LRMT || g == GR_LFAD)
            vg_list(g);
        else
            vg_rows();
        if (g == GR_LINFO)
            vg_info();
        vg_knobs();
    }
    vg_pages();
    vn_keys_draw(vg_keys(), sub, (vg_cp ? 0u : 2u) | (vg_cp + 1u < vg_np ? 0u : 4u));   /* (QA D4: <PAGE PAGE> dim at the ends) */
    }
    if (vs_down != 0) {                            /* GLO lit: the state it names is on (UX Expert, as LATCH ON) */
        vg_rect(2, 284, 76, 34, VS_AM);
        vg_text("GLO", 40, 285, VG_BOLD, 0x000000, VG_CENTER);
        vg_text("EXIT", 40, 301, VG_SMALL, 0x000000, VG_CENTER);
    }
    if (!vm_files_on())                            /* (FILES: its own question or notice, else this, in the one place) */
        vn_msg();
}
static void vg_open(uint32_t k)                    /* the INDEX: page k */
{
    vg_pages();
    if (k >= vg_np && k < vg_in()) {              /* HELP: over the INDEX, there again when it closes */
        v_help = 1;
        return;
    }
    vg_index = 0;
    vg_go(k);
}
static void vg_key(int i)                          /* (the control flow) */
{
    uint32_t a = vg_keys()[i % 6].act;
#if VG_FILES
    if (vm_files_sub()) {                          /* (its own keys; it hands <PAGE PAGE> INDEX back on TASKS) */
        vm_files_key(i);
        return;
    }
#endif
    vg_pages();
    if (a == VA_GLO)
        vg_exit();
    else if (a == VA_PGP && vg_cp)
        vg_go(vg_cp - 1u);
    else if (a == VA_PGN)
        vg_go(vg_cp + 1u);
    else if (a == VA_NAME)
        vg_index = 1, vg_isel = (uint8_t)vg_cp, ui.force = 1;
    else if (a == VA_THRU)
        v_thru_set(v_thru + 1u), ui.force = 1;     /* OUT, OUT+THRU, THRU */
    else if (a == VA_WIFI)
        vwf_flip();
    else if (a == VA_PEDAL)
        v_pedal_set(v_pedal + 1u), ui.force = 1;   /* NEXT BANK, SUSTAIN */
    else if (a == VA_FWS && !song.playing) {
        if (!lnp_show && (lnp_unsaved() || lnp_any_snd_edited() || lnp_as_late() || lnp_kit_dirty()) &&   /* (the red mark) */
            !(lnp_nsv_shown() && lnp_nsv_key == VG_NS_FWS)) {
            lnp_nsv_ask(VG_NS_FWS);                /* (UX) what is edited goes with LIVEnPERF: NOT SAVED: AGAIN TO GO */
            return;
        }
        vibe_request(VIBE_REQ_FIRMWARE_MENU);      /* (the host saves as at its end, and shows them) */
    }
}
static int vg_event(const vibe_event *e)           /* the INDEX's own: KNOB 1 walks, DATA opens, Back closes (1: taken) */
{
    if (vg_on() && (lgp_event(e) || vwf_event(e)))
        return 1;
    if (vg_on() && e->type == VIBE_EV_BUTTON && (e->id == VB_MENU || e->id == VB_LEFT || e->id == VB_RIGHT)) {
        if (e->down && e->id == VB_MENU)          /* (QA VB-09/VB-10) in GLO: MENU out, < > GLO's pages with FILES */
            vg_exit();
        else if (e->down && !vg_index && !vm_files_sub())
            vg_pages(), vg_go(e->id == VB_RIGHT ? vg_cp + 1u : vg_cp ? vg_cp - 1u : 0u);
        return 1;
    }
    if (!vg_index && vg_on() && e->type == VIBE_EV_ENCODER && e->id >= VE_1 && e->id <= VE_4 &&
        vg_hidden((uint32_t)(e->id - VE_1)))
        return 1;                                  /* (QA VB-05, GDS-4) a knob not shown changes nothing */
    if (!vg_index || !vg_on())
        return 0;
    if (e->type == VIBE_EV_ENCODER && (e->id == VE_1 || e->id == VE_DATA)) {
        static float acc;
        int n;
        acc += e->value;
        n = (int)acc;
        acc -= (float)n;
        vg_pages();
        vg_isel = (uint8_t)clamp((int32_t)vg_isel + n, 0, (int32_t)vg_in() - 1);
        return 1;
    }
    if (e->type == VIBE_EV_ENCODER)
        return 1;                                  /* (QA GDS-8) the other knobs change nothing under the INDEX */
    if (e->type == VIBE_EV_BUTTON && (e->id == VB_DATA_PUSH || e->id == VB_ENTER)) {
        if (e->down)
            vg_open(vg_isel);
        return 1;
    }
    if (e->type == VIBE_EV_BUTTON && e->id == VB_RETURN) {
        if (e->down)
            vg_index = 0;
        return 1;
    }
    return 0;
}
static void vg_touch(int x, int y)
{
    uint32_t g = cur_page()->graph;
    vg_pages();
    if (y >= 40 && y < 68) {                       /* the strip: the arrows the pages, the title the INDEX */
        if (x < 60 && vg_cp)
            vg_index = 0, vg_go(vg_cp - 1u);
        else if (x >= 420)
            vg_index = 0, vg_go(vg_cp + 1u);
        else
            vg_index = !vg_index, vg_isel = (uint8_t)vg_cp;
        ui.force = 1;
    } else if (y >= 282) {
        vg_key(x / 80);
    } else if (vwf_on && !vg_index) {
        vwf_touch(x, y);
    } else if (lgp_on && !vg_index) {
        lgp_touch(x, y);
    } else if (vg_index && y >= 220 && y < 280 && x >= VS_CX[3]) {
        vg_open(vg_isel);                          /* (QA GDS-8) SAVE's value, OPEN: as DATA */
    } else if (vg_index && y >= 72 && y < 72 + (int)vg_ir() * vg_ih()) {
        uint32_t k = (x >= 240 ? vg_ir() : 0u) + (uint32_t)(y - 72) / (uint32_t)vg_ih();
        if (k < vg_in())
            vg_open(k);
    } else if ((g == GR_LPED || g == GR_LRMT || g == GR_LFAD) && y >= 72 && y < 72 + 6 * 24) {
        uint32_t i = vg_first + (uint32_t)(y - 72) / 24u;
        if (i < vg_list_n(g) && i != vg_list_sel(g))
            lnp_knob(g, 0, (int32_t)i - (int32_t)vg_list_sel(g)), ui.force = 1;
    }
}
