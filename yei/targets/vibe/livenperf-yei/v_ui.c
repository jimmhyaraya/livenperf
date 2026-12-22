/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * The Yei Edition's screens and controls on the VIBE (included by livenperf-yei.c). The map (UX, 2026-12-22):
 *   A the synth, B the preset, encoders 1-4 a row of the page's eight knobs (the page's key again, or a tap on the other
 *   row: the other four), DATA the tempo (a list's or the pads' cursor); DATA pushed: PRESETS, held: SAVE (it asks)
 *   F1 F2 the synth's pages, F3 F4 the synth before / after, F5 PADS, F6 PRESETS; K1 the first page, K2 ENV, K3 the
 *   synth's own function (SEQ), K4 ARP, K5 FX, K6 HOLD; PLAY the arpeggio on / off, STOP silence, REC tap tempo
 *   SHIFT tapped (5 s): F1 SAVE, F2 J-FAV, F3 FACTORY, F4 LEARN, F5 ALL, F6 MENU. HOME: the help.
 * On LIVEnPERF's own host with a Launchkey no knob changes its function: DATA the preset (K2), A the LEVEL (K3), B
 * nothing (K4), encoders 1-4 are K5-K8, < > the synth. */

enum { V_P0, V_P1, V_FX, V_ENV, V_ARP, V_NTAB, V_PADS = V_NTAB, V_LIST, V_ALL, V_MENU, V_CRED };
enum { VA_NONE, VA_SAVE, VA_FACT, VA_FAV, VA_ALL };
static uint8_t v_page, v_row, v_from;              /* the page, the row the encoders have, the page before PADS / PRESETS .. */
static uint8_t v_help, v_ask, v_favw;              /* HOME's help; a question open; PRESETS chooses a place in J-FAV */
static uint8_t v_pcur, v_llist;                    /* PADS' cursor; PRESETS' list (JR_L*) */
static int16_t v_lcur, v_cscr;                     /* .. and its cursor; CREDITS' scroll */
static uint8_t v_sh_dn, v_sh_on, v_sh_used;        /* SHIFT down; its row of soft keys on, since v_sh_ms; not a tap */
static uint32_t v_sh_ms, v_push_ms, v_boot_ms, v_draw_ms;
static uint8_t v_push_done, v_push_b, v_focus;   /* the push that may be a hold: which button; FOCUS (ENTER held) */
static float v_frac[VE_COUNT];
static int8_t v_drag = -1;                         /* the knob under the finger: 0..7, -1 none */
static int16_t v_drag_y;
static uint8_t v_padc = 4, v_padr = 4;

#define VC_BG 0x09090B
#define VC_CELL 0x17171B
#define VC_LINE 0x34343C
#define VC_TEXT 0xF2F2F4
#define VC_DIM 0x9A9AA4
#define VC_AMBER 0xF2A33A
#define VC_RED 0xFF4040
#define VC_ENV 0xE8E8EC
#define VC_ARP 0xF2A33A

static uint32_t v_c(uint16_t c)                    /* RGB565 -> 0xRRGGBB */
{
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u;
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}

/* ---- what the controls do ---- */
/* a load that leaves an edit behind says so (it is never stopped) */
static uint32_t v_ld_gen;
static uint16_t v_ld_of;
static void v_load_begin(void)
{
    uint32_t c = jr_cur(TSEL);
    v_ld_gen = jr_load_gen;
    v_ld_of = (uint16_t)(jr_dirty && jr_dirty_of == c ? c : YEI_NONE);
}
static void v_load_end(void)
{
    char b[24];
    if (jr_load_gen == v_ld_gen)
        return;
    v_row = 0;
    if (v_ld_of == YEI_NONE)
        return;
    jr_name_of(v_ld_of, b);
    ui_say("NOT SAVED: ", b);
}
static void v_preset(int32_t d)
{
    v_load_begin();
    for (; d; d -= d > 0 ? 1 : -1)
        jr_patch_step(d);
    v_load_end();
}
static void v_synth(int32_t d)
{
    v_load_begin();
    jr_synth_jump(d);
    v_load_end();
}
static int v_drum(void) { return jr_pn() && jr_pn()->engi == ENGI_DRUM; }   /* J-BEAT: its drums have no envelope */
static void v_go(uint32_t p)                       /* a page; again: its other row */
{
    if (p == V_ENV && v_drum()) {
        ui_message("NO ADSR IN J-BEAT");
        return;
    }
    if (p == V_P1 && jr_npage(jr_pn()) < 3u)       /* (a synth with one page of its own) */
        p = V_P0;
    v_favw = 0, v_ask = 0, v_help = 0;
    if (v_page == p) {
        if (p <= V_FX)
            v_row ^= 1u;
    } else {
        if (p >= V_NTAB && v_page < V_NTAB)
            v_from = v_page;
        if (v_page == V_MENU && p != V_CRED)
            settings_save();
        v_page = (uint8_t)p, v_row = 0;
        if (p == V_LIST) {
            uint32_t c = jr_cur(TSEL);
            v_llist = (uint8_t)jr_list_cur(TSEL);
            v_lcur = (int16_t)(c == YEI_NONE ? 0u : jr_lin(c));
        }
        if (p == V_MENU)
            velo_pick = (uint8_t)velo_syn(TSEL->eng_req);
    }
    if (v_page <= V_FX)
        jr_page = v_page, jr_hot = (uint8_t)(v_row * 4u);
}
static void v_toggle(uint32_t p) { v_go(v_page == p ? v_from : p); }   /* PADS, PRESETS ..: again, back */
static void v_arp(void)
{
    yei_put_moment(TSEL, P_AMODE, TSEL->p[P_AMODE] ? 0 : 1);
    ui_say("ARP ", TSEL->p[P_AMODE] ? "ON" : "OFF");
}
static void v_hold(void)
{
    track_t *t = TSEL;
    if (!t->p[P_AMODE] && !t->p[P_AHOLD]) {
        ui_message("HOLD: ARP IS OFF");
        return;
    }
    yei_put_moment(t, P_AHOLD, !t->p[P_AHOLD]);
    ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
}
static void v_tempo(int32_t s)
{
    char b[8];
    if (song.g[G_CLOCK]) {
        ui_message("TEMPO: CLOCK IS EXT");
        return;
    }
    song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + s, GP[G_BPM].min, GP[G_BPM].max);
    fmt_int(b, song.g[G_BPM]);
    ui_say("TEMPO ", b);
}
static void v_stop(void)                           /* silence: the arpeggio off, every note let go */
{
    uint32_t c;
    if (TSEL->p[P_AHOLD])
        yei_put_moment(TSEL, P_AHOLD, 0);
    if (TSEL->p[P_AMODE])
        yei_put_moment(TSEL, P_AMODE, 0);
    for (c = 0; c < 16u; c++)
        v_midi(0xB0u | c, 123, 0);
    for (c = 0; c < FM1_NKEY; c++)
        web_key(c, 0);
    panic_req = (1u << NTRK) - 1u;
    ui_message("ALL NOTES OFF");
}
static void v_asked(uint32_t what)
{
    uint32_t c = jr_cur(TSEL);
    if (what == VA_SAVE && c == YEI_NONE) {
        ui_message("NOTHING TO SAVE");
        return;
    }
    if (what == VA_FACT && (c == YEI_NONE || c / YEI_GSIZE == YEI_GU)) {
        ui_message(c == YEI_NONE ? "NO PRESET" : "FAV: NO FACTORY SOUND");
        return;
    }
    v_ask = (uint8_t)what, v_help = 0;
}
/* what cannot be undone: YES on F4, away from the keys that ask for it, and never by DATA or ENTER pushed twice */
static uint32_t v_yes_key(void) { return v_ask == VA_SAVE ? 0u : 3u; }
static void v_yes(void)
{
    uint32_t w = v_ask, c = jr_cur(TSEL);
    v_ask = 0;
    if (w == VA_SAVE) {                            /* (the keyboard's SAVE, its question answered here) */
        jr_save_of = (uint16_t)(c + 1u), jr_save_ms = fm1_ms;
        jr_save_here();
    } else if (w == VA_FACT)
        jr_factory();
    else if (w == VA_ALL)
        jr_restore_all();
    else if (w == VA_FAV) {
        jr_store((uint32_t)v_lcur, 0);
        v_favw = 0;
        v_go(v_from);
    }
}
static void v_list_move(int32_t s)
{
    int32_t n = (int32_t)jr_list_len(v_llist);
    v_lcur = (int16_t)clamp(v_lcur + s, 0, n - 1);
}
static void v_list_turn(int32_t d)                 /* the list browsed: the synth before / after */
{
    uint32_t c = jr_cur(TSEL);
    if (v_favw)
        return;
    v_llist = (uint8_t)((v_llist + (d > 0 ? 1u : JR_NLIST - 1u)) % JR_NLIST);
    v_lcur = (int16_t)(c != YEI_NONE && jr_list_of(c) == v_llist ? jr_lin(c) : 0u);
}
static void v_list_go(void)                        /* PRESETS: load the one under the cursor; J-FAV: save there */
{
    char b[17];
    uint32_t i = jr_list_at(v_llist, (uint32_t)v_lcur);
    if (v_favw) {
        if (jr_user_info((uint32_t)v_lcur, b) && jr_cur(TSEL) != YEI_GU * YEI_GSIZE + (uint32_t)v_lcur)
            v_ask = VA_FAV;
        else
            v_ask = VA_FAV, v_yes();
        return;
    }
    if (i == YEI_NONE || !jr_name_of(i, b)) {
        ui_message("EMPTY PLACE");
        return;
    }
    v_load_begin();
    jr_load(i);
    v_load_end();
}
static void v_fav(void)
{
    uint32_t k, c = jr_cur(TSEL);
    char b[17];
    v_go(V_LIST);
    v_favw = 1, v_llist = JR_LUSER;
    for (k = 0; k + 1u < JR_NUSER && jr_user_info(k, b); k++)
        ;
    v_lcur = (int16_t)(c != YEI_NONE && c / YEI_GSIZE == YEI_GU ? c % YEI_GSIZE : k);
}

/* the eight knobs of the page: name (16), value (24) -> 0..100, -1 none; bi: from the middle */
static const uint8_t V_RT[6] = {0, 1, 4, 2, 5, 3};     /* the arpeggio's rates, slow to fast (N_DIV's) */
static int32_t v_knob(uint32_t j, char *n, char *v, int *bi)
{
    static const char *const EN[4] = {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"};
    const track_t *t = TSEL;
    int32_t x;
    uint32_t k;
    *bi = 0, n[0] = v[0] = 0;
    if (v_page <= V_FX) {
        const yei_knob_t *kn = jr_knob(j);
        if (!kn)
            return -1;
        *bi = kn->show >= 2u && kn->param < P_COUNT && track_desc(t, kn->param)->min < 0;
        jr_own = 1;
        x = jr_kshow(j, n, v);
        jr_own = 0;
        return x;
    }
    if (j >= 4u)
        return -1;
    if (v_page == V_ENV) {
        str_cpy(n, EN[j], 16);
        x = clamp(jr_target(t, P_ATK + j), 0, 127);
        jr_fmt10(v, x, 0, 127);
        return x * 100 / 127;
    }
    if (v_page == V_ARP) {
        if (j == 0u) {
            x = clamp(t->p[P_AMODE], 0, track_desc(t, P_AMODE)->max);
            str_cpy(n, "TYPE", 16), str_cpy(v, N_AMODE[x], 24);
            return x * 100 / track_desc(t, P_AMODE)->max;
        }
        if (j == 1u) {
            for (k = 0; k < 5u && V_RT[k] != t->p[P_ARATE]; k++)
                ;
            str_cpy(n, "RATE", 16), str_cpy(v, N_DIV[clamp(t->p[P_ARATE], 0, 9)], 24);
            return (int32_t)k * 20;
        }
        if (j == 2u) {
            str_cpy(n, "TEMPO", 16), fmt_int(v, song.g[G_BPM]);
            return (song.g[G_BPM] - GP[G_BPM].min) * 100 / (GP[G_BPM].max - GP[G_BPM].min);
        }
        str_cpy(n, "HOLD", 16), str_cpy(v, t->p[P_AHOLD] ? "ON" : "OFF", 24);
        return t->p[P_AHOLD] ? 100 : 0;
    }
    if (v_page == V_MENU) {
        static const uint8_t R[4] = {MI_TCH1, MI_TUNE, MI_VCRV, MI_VBEND};
        static const char *const N[4] = {"MIDI CHANNEL", "TUNE", "TOUCH", "BEND RANGE"};
        k = menu_get(R[j]);
        str_cpy(n, N[j], 16), str_cpy(v, menu_vname(R[j], k), 24);
        *bi = j == 1u;
        return menu_n(R[j]) > 1u ? (int32_t)(k * 100u / (menu_n(R[j]) - 1u)) : 0;
    }
    return -1;
}
static void v_turn(uint32_t j, int32_t s)
{
    track_t *t = TSEL;
    int32_t k;
    if (v_page <= V_FX) {
        const yei_knob_t *kn;
        jr_page = v_page;
        kn = jr_knob(j);
        if (kn && kn->param < P_COUNT)
            ypn_release(t, kn->param);             /* (SEQ's switch has it: off, and the turn starts from what is shown) */
        jr_turn(j, s);
        return;
    }
    if (j >= 4u)
        return;
    if (v_page == V_ENV) {
        ml_knob(t, P_ATK + j);
        jr_step(t, P_ATK + j, s, j, 0);
    } else if (v_page == V_ARP) {
        if (j == 0u)
            yei_put_moment(t, P_AMODE, clamp(t->p[P_AMODE] + s, 0, track_desc(t, P_AMODE)->max));
        else if (j == 1u) {
            for (k = 0; k < 5 && V_RT[k] != t->p[P_ARATE]; k++)
                ;
            yei_put_moment(t, P_ARATE, V_RT[clamp(k + s, 0, 5)]);
        } else if (j == 2u)
            v_tempo(s);
        else if ((s > 0) != (t->p[P_AHOLD] != 0))
            v_hold();
    } else if (v_page == V_MENU) {
        static const uint8_t R[4] = {MI_TCH1, MI_TUNE, MI_VCRV, MI_VBEND};
        if (j != 1u)
            s = s > 0 ? 1 : -1;
        menu_put(R[j], menu_step(R[j], s));
    }
}

static void v_pad_go(uint32_t p)                   /* a pad's function from the screen or the cursor */
{
    if (jr_pn() && p < 16u)
        jr_pad(p);
}
static void v_push(void)                           /* DATA pushed, ENTER */
{
    if (v_ask) {
        if (v_ask == VA_SAVE)
            v_yes();
    } else if (v_page == V_PADS)
        v_pad_go(v_pcur);
    else if (v_page == V_LIST)
        v_list_go();
    else
        v_go(V_LIST);
}
static void v_soft(uint32_t f)
{
    if (v_ask) {
        if (f == v_yes_key())
            v_yes();
        else if (f == 5u)
            v_ask = 0;
        return;
    }
    if (v_sh_on) {
        v_sh_on = 0;
        switch (f) {
        case 0: v_asked(VA_SAVE); break;
        case 1: v_fav(); break;
        case 2: v_asked(VA_FACT); break;
        case 3: ml_toggle(); break;
        case 4: v_toggle(V_ALL); break;
        default: v_toggle(V_MENU); break;
        }
        return;
    }
    if (v_page == V_MENU || v_page == V_CRED) {
        if (f == 0u)
            v_ask = v_page == V_MENU ? VA_ALL : 0;
        else if (f == 1u)
            v_page = v_page == V_MENU ? V_CRED : V_MENU, v_cscr = 0;
        else if (f == 2u && v_trawun)
            v_help = 1;
        else if (f == 5u)
            v_go(v_from);
        return;
    }
    if (v_favw) {
        if (f == 5u)
            v_go(v_from), v_favw = 0;
        else if (f == 0u)
            v_list_go();
        return;
    }
    switch (f) {
    case 0: v_go(V_P0); break;
    case 1: v_go(jr_npage(jr_pn()) > 2u ? V_P1 : V_FX); break;
    case 2: case 3:
        if (v_page == V_LIST)
            v_list_turn(f == 2u ? -1 : 1);
        else
            v_synth(f == 2u ? -1 : 1);
        break;
    case 4: v_toggle(V_PADS); break;
    default: v_toggle(V_LIST); break;
    }
}

/* ---- where things are (drawn and touched by the same numbers) ---- */
#define V_TAB_Y 40
#define V_TAB_H 26
#define V_BAND_Y 70
#define V_BAND_H 44
#define V_CELL_Y(r) (120 + (int)(r) * 81)
#define V_CELL_H 77
#define V_CELL_X(c) (10 + (int)(c) * 116)
#define V_CELL_W 112
#define V_SOFT_Y 284
#define V_LROWS 8
#define V_LIST_Y 98
#define V_LIST_H 23
#define V_TAB_W 93
static int v_lpage(void) { return v_lcur / (2 * V_LROWS) * (2 * V_LROWS); }   /* the first of the 16 shown */
static void v_pad_box(uint32_t p, int *x, int *y, int *w, int *h)
{
    *w = 464 / v_padc, *h = 206 / v_padr;
    *x = 8 + (int)(p % v_padc) * *w, *y = 74 + (int)(p / v_padc) * *h;
}

static void v_touch(const vibe_event *e)
{
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e), i;
    if (e->id == VIBE_TOUCH_UP) {
        v_drag = -1;
        return;
    }
    if (e->id == VIBE_TOUCH_MOVE) {
        if (v_drag >= 0 && (i = (v_drag_y - y) / 5) != 0) {
            v_drag_y = (int16_t)(v_drag_y - i * 5);
            v_turn((uint32_t)v_drag, i);
        }
        return;
    }
    if (y >= 282 && v_trawun && !v_help) {         /* (a Launchkey has no F keys: the row is touched) */
        v_soft((uint32_t)clamp(x / 80, 0, 5));
        return;
    }
    if (v_help || v_ask || y >= 282) {
        v_help = 0;
        return;
    }
    if (y < 40) {                                  /* the header: the synth's name, the tempo */
        if (x < 240)
            v_synth(1);
        else if (x >= 380)
            jr_tap(fm1_ms);
        return;
    }
    if (v_page == V_PADS) {
        int bx, by, w, h;
        for (i = 0; i < 16; i++) {
            v_pad_box((uint32_t)i, &bx, &by, &w, &h);
            if (x >= bx && x < bx + w && y >= by && y < by + h)
                v_pcur = (uint8_t)i, v_pad_go((uint32_t)i);
        }
        return;
    }
    if (v_page == V_LIST) {
        if (y < V_LIST_Y)
            v_list_turn(x < 240 ? -1 : 1);
        else {
            i = v_lpage() + (x >= 240 ? V_LROWS : 0) + (y - V_LIST_Y) / V_LIST_H;
            if (i < (int)jr_list_len(v_llist) && (y - V_LIST_Y) / V_LIST_H < V_LROWS)
                v_lcur = (int16_t)i, v_list_go();
        }
        return;
    }
    if (v_page < V_NTAB && y < V_TAB_Y + 28) {
        i = (x - 8) / V_TAB_W;
        if (x >= 8 && i < V_NTAB)
            v_go((uint32_t)i);
        return;
    }
    if (v_page < V_NTAB && y < 118) {              /* the band: the preset before / after */
        v_preset(x < 120 ? -1 : x >= 360 ? 1 : 0);
        if (x >= 120 && x < 360)
            v_go(V_LIST);
        return;
    }
    if (v_page < V_NTAB || v_page == V_MENU) {
        int r = y >= V_CELL_Y(1), c = (x - 10) / 116;
        if (x < 10 || c > 3 || (r && v_page > V_FX))
            return;
        v_row = (uint8_t)r;
        v_drag = (int8_t)(r * 4 + c), v_drag_y = (int16_t)y;
        if (v_page <= V_FX)
            jr_hot = (uint8_t)v_drag;
    }
}

static int32_t v_steps(const vibe_event *e)        /* whole detents, the rest kept */
{
    int32_t s;
    float f = v_frac[e->id] + e->value;
    if ((f > 0) != (e->value > 0) && f != 0)
        f = e->value;
    s = (int32_t)f;
    v_frac[e->id] = f - (float)s;
    return s;
}
static void v_encoder(const vibe_event *e)
{
    int32_t s = e->id < VE_COUNT ? v_steps(e) : 0;
    uint32_t id = e->id;
    if (!s || v_ask)
        return;
    v_help = 0;
    if (id <= VE_4) {
        if (v_page == V_PADS || v_page == V_LIST || v_page == V_ALL)
            return;
        v_turn(v_row * 4u + id, s);
        return;
    }
    if (id == VE_DATA) {
        if (v_page == V_PADS)
            v_pcur = (uint8_t)clamp(v_pcur + s, 0, 15);
        else if (v_page == V_LIST)
            v_list_move(s);
        else if (v_page == V_CRED)
            v_cscr = (int16_t)clamp(v_cscr + s * 20, 0, 4000);
        else if (v_trawun)
            v_preset(s);
        else
            v_tempo(s);
        return;
    }
    if (v_trawun) {                                /* K3 the sound's LEVEL, K4 nothing, on every page */
        if (id == VE_A) {
            char b[8];
            jr_step(TSEL, P_LEVEL, s, 7, 0);
            jr_fmt10(b, jr_target(TSEL, P_LEVEL), 0, 127);
            ui_say("LEVEL ", b);
        }
        return;
    }
    if (id == VE_A) {
        if (v_page == V_LIST)
            v_list_turn(s);
        else
            v_synth(s);
    } else if (v_page == V_LIST)
        v_list_move(s);
    else
        v_preset(s);
}
static void v_tap(uint32_t b)                      /* DATA or ENTER, pushed and let go */
{
    int id;
    vibe_event e = {VIBE_EV_BUTTON, (uint8_t)b, 1, {0, 0, 0}, 1.0f};
    if (v_help)
        v_help = 0;
    else if (v_ask || !v_focus || vf_event(&e, &id) == VF_NO)
        v_push();
}
static void v_button(uint32_t b, int dn)
{
    if (b == VB_K3) {                              /* the synth's own function: held and let go as the keyboard's SEQ */
        web_button(panel.btn[B_SEQ], (uint32_t)dn);
        return;
    }
    if (b == VB_OCT_DOWN || b == VB_OCT_UP) {
        if (dn)
            song.octave = (int8_t)clamp(song.octave + (b == VB_OCT_UP ? 1 : -1), -3, 3);
        if (dn) {
            char o[8];
            str_cpy(o, song.octave > 0 ? "+" : "", 2), fmt_int(o + str_len(o), song.octave);
            ui_say("OCTAVE ", o);
        }
        return;
    }
    if (b == VB_DATA_PUSH || b == VB_ENTER) {      /* a tap on its release; held 0.6 s: SAVE, ENTER: FOCUS */
        if (dn)
            v_push_ms = fm1_ms | 1u, v_push_b = (uint8_t)b, v_push_done = 0;
        else if (v_push_ms && v_push_b == b) {
            v_push_ms = 0;
            if (!v_push_done)
                v_tap(b);
        }
        return;
    }
    if (!dn)
        return;
    if (v_help && b != VB_HOME) {
        v_help = 0;
        return;
    }
    if (b <= VB_F6) {
        v_soft(b - VB_F1);
        return;
    }
    if (v_ask) {                                   /* a question waits: anything but ENTER is no */
        v_ask = 0;
        return;
    }
    switch (b) {
    case VB_K1: v_go(v_trawun ? V_PADS : V_P0); break;
    case VB_K2: v_go(V_ENV); break;
    case VB_K4: v_go(V_ARP); break;
    case VB_K5: v_go(V_FX); break;
    case VB_K6: v_hold(); break;
    case VB_PLAY: v_arp(); break;
    case VB_STOP: v_stop(); break;
    case VB_REC: jr_tap(fm1_ms); break;
    case VB_RETURN:
        if (v_sh_on)
            v_sh_on = 0;
        else if (v_page == V_CRED)
            v_page = V_MENU;
        else if (v_page != V_P0 || v_row)
            v_go(V_P0), v_row = 0, jr_hot = 0;
        break;
    case VB_HOME: v_help ^= 1u; break;
    case VB_MENU: v_toggle(V_MENU); break;
    case VB_LEFT: case VB_RIGHT:
        if (v_page == V_LIST)
            v_list_turn(b == VB_LEFT ? -1 : 1);
        else
            v_synth(b == VB_LEFT ? -1 : 1);
        break;
    default: break;
    }
}

/* ---- the host's parameters ---- */
enum { VP_VOL, VP_BPM, VP_LVL, VP_ATK, VP_DEC, VP_SUS, VP_REL, VP_REV, VP_DLY, VP_DRV, V_NPAR };
static const uint8_t VP_ID[V_NPAR] = {0, 0, P_LEVEL, P_ATK, P_DEC, P_SUS, P_REL, P_REV, P_DLY, P_DIST};
static const vibe_param V_PARAMS[V_NPAR] = {
    {"volume", "Volume", 0, 10, 10, "", 0, 0}, {"tempo", "Tempo", 40, 240, 120, "BPM", 0, 0},
    {"level", "Level", 0, 10, 8, "", 0, 0},       {"attack", "Attack", 0, 10, 0, "", 0, 0},
    {"decay", "Decay", 0, 10, 5, "", 0, 0},       {"sustain", "Sustain", 0, 10, 10, "", 0, 0},
    {"release", "Release", 0, 10, 3, "", 0, 0},   {"reverb", "Reverb", 0, 10, 0, "", 0, 0},
    {"delay", "Delay", 0, 10, 0, "", 0, 0},       {"drive", "Drive", 0, 10, 0, "", 0, 0}};
static const char *const V_GROUPS[V_NPAR] = {"Sound", "Sound", "Sound", "Envelope", "Envelope", "Envelope", "Envelope",
                                             "Effects", "Effects", "Effects"};
static float v_seen[V_NPAR];
static float v_par(uint32_t i)
{
    return i == VP_VOL ? (float)smk_master / 102.3f : i == VP_BPM ? (float)song.g[G_BPM]
                       : (float)clamp(jr_target(TSEL, VP_ID[i]), 0, 127) / 12.7f;
}
static void v_par_in(uint32_t i, float v)
{
    if (i >= V_NPAR)
        return;
    v_seen[i] = v;
    if (i == VP_VOL)
        smk_master = clamp((int32_t)(v * 102.3f + 0.5f), 0, 1023);
    else if (i == VP_BPM)
        song.g[G_BPM] = (int16_t)clamp((int32_t)(v + 0.5f), GP[G_BPM].min, GP[G_BPM].max);
    else
        jr_glide(TSEL, VP_ID[i], clamp((int32_t)(v * 12.7f + 0.5f), 0, 127));
}

static void v_event(const vibe_event *e)
{
    int id;
    vibe_event own;
    if (v_trawun && e->type == VIBE_EV_BUTTON && (e->id == VB_HOME || e->id == VB_RETURN)) {
        own = *e, e = &own;                        /* LIVEnPERF's keys there: HOME goes back, GLO is the menu (its HELP: the controls) */
        own.id = own.id == VB_HOME ? VB_RETURN : VB_MENU;
    }
    if (v_focus && !(e->type == VIBE_EV_BUTTON && (e->id == VB_DATA_PUSH || e->id == VB_ENTER)) && vf_event(e, &id) != VF_NO)
        return;                                    /* (those two may be a hold: v_tap) */
    if (v_focus && e->type == VIBE_EV_BUTTON && e->id == VB_RETURN) {
        v_focus = e->down ? 2 : v_focus == 2 ? 0 : v_focus;   /* leaves FOCUS (its release: nobody else's) */
        return;
    }
    switch (e->type) {
    case VIBE_EV_PAD:
        if (e->id < 16u) {
            if (e->down && v_page == V_PADS)
                v_pcur = e->id;
            web_pad(e->id, e->down ? (uint32_t)clamp((int32_t)(e->value * 127.0f + 0.5f), 1, 127) : 0u);
        }
        break;
    case VIBE_EV_KEY:
        web_key(e->id, e->down ? (uint32_t)clamp((int32_t)(e->value * 127.0f + 0.5f), 1, 127) : 0u);
        break;
    case VIBE_EV_MIDI: v_midi(e->midi[0], e->midi[1], e->midi[2]); break;
    case VIBE_EV_PEDAL:
        if (e->id == VIBE_PEDAL_SWITCH)
            v_midi(0xB0, 64, e->down ? 127 : 0);
        else
            v_midi(0xB0, 11, (uint32_t)clamp((int32_t)(e->value * 127.0f), 0, 127));
        break;
    case VIBE_EV_BUTTON:
        if (e->id == VB_SHIFT) {
            if (e->down)
                v_sh_dn = 1, v_sh_used = 0;
            else {
                if (v_sh_dn && !v_sh_used && e->value > -0.5f)
                    v_sh_on = !v_sh_on, v_sh_ms = fm1_ms;
                v_sh_dn = 0;
            }
            break;
        }
        v_sh_used = 1;
        v_button(e->id, e->down);
        break;
    case VIBE_EV_ENCODER: v_sh_used = 1; v_encoder(e); break;
    case VIBE_EV_FADER:                            /* 1-4 the envelope, 5-8 the effects, as the keyboard's two banks */
        if (e->id < 8u) {
            uint32_t v = (uint32_t)clamp((int32_t)(e->value * 127.0f + 0.5f), 0, 127);
            static uint8_t seen[8];
            if (!seen[e->id])
                seen[e->id] = 1, jr_fpos[e->id & 3u] = e->id < 4u ? (uint8_t)v : jr_fpos[e->id & 3u];
            if (e->id < 4u)
                jr_fader(e->id, v);
            else
                jr_ffx(e->id - 4u, v);
        }
        break;
    case VIBE_EV_PARAM: v_par_in(e->id, e->value); break;
    case VIBE_EV_TRANSPORT:
        if (e->id == VIBE_TRANSPORT_TEMPO && e->value > 0.0f)
            v_par_in(VP_BPM, e->value);
        break;
    case VIBE_EV_TOUCH: v_touch(e); break;
    default: break;
    }
}
void vibe_on_event(const vibe_event *e)
{
    V_ENTER();
    if (e->type == VIBE_EV_SAVE)
        jr_glide_flush(TSEL);
    else
        v_event(e);
    web_loop();
    V_LEAVE();
    if (e->type == VIBE_EV_SAVE) {                 /* (files: out of the lock) */
        v_session_save();
        v_store_save();
    }
}

/* ---- the display ---- */
static void v_canvas(uint16_t *fb, int x, int y)   /* the firmware's canvas (its fonts) as it is */
{
    uint32_t i, j;
    for (j = 0; j < cv_h && y + (int)j < 320; j++)
        for (i = 0; i < cv_w && x + (int)i < 480; i++) {
            uint16_t c = cv_px[j * cv_w + i];
            fb[(y + (int)j) * 480 + x + (int)i] = (uint16_t)(c << 8 | c >> 8);
        }
}
static uint16_t v_spl[240 * 240];                   /* its picture, kept: the keyboard's own screen goes black under it at 0.4 s */
static void v_splash(uint16_t *fb)                 /* the picture, 4/3 to 320 x 320 in the middle */
{
    uint32_t x, y;
    vg_clear(0x000000);
    for (y = 0; y < 320u; y++)
        for (x = 0; x < 320u; x++) {
            uint16_t c = v_spl[y * 3u / 4u * 240u + x * 3u / 4u];
            fb[y * 480u + 80u + x] = (uint16_t)(c << 8 | c >> 8);
        }
    vg_text("by jimmhy", 240, 262, VG_BIG, 0xD0D0D6, VG_CENTER);
}
/* a message of the keyboard's that names one of its buttons, in this device's words */
static const char *v_words(const char *m)
{
    return str_eq(m, "J-FAV EMPTY: HOLD BT") ? (v_trawun ? "J-FAV EMPTY: EDIT, J-FAV" : "J-FAV EMPTY: SHIFT, J-FAV") : m;
}
static void v_header(uint16_t *fb, const yei_panel_t *pn)
{
    const char *st = pn->status ? pn->status() : 0;
    char b[40], n[12];
    const track_t *t = TSEL;
    int x;
    if (ui.msg_t || ui.ml.on) {
        const char *m = v_words(ui.msg);
        if (!ui.msg_t) {
            if (ui.ml.pick)
                str_cpy(b, "LEARN ", sizeof b), ml_name(n), str_cpy(b + 6, n + 3, 12), str_cpy(b + str_len(b), ": SEND A CC", 12);
            else
                str_cpy(b, "LEARN: TURN A KNOB", sizeof b);
            m = b;
        }
        vg_text(m, 12, 7, VG_BIG, VC_AMBER, VG_LEFT);
    } else {
        cv_begin(230, 28, 0x0841);                 /* (VC_BG in RGB565) */
        jr_draw_logo(pn, 1);
        v_canvas(fb, 4, 5);
        x = 310;
        if (t->p[P_AMODE] || t->p[P_AHOLD]) {
            str_cpy(b, t->p[P_AMODE] ? N_AMODE[clamp(t->p[P_AMODE], 0, track_desc(t, P_AMODE)->max)] : "", sizeof b);
            if (t->p[P_AHOLD])
                str_cpy(b + str_len(b), b[0] ? " HOLD" : "HOLD", 6);
            x -= vg_text(b, x, 11, VG_BOLD, VC_AMBER, VG_RIGHT) + 14;
        }
        if (st && st[0])
            vg_text(st, x, 11, VG_BOLD, 0x5FD0C8, VG_RIGHT);
    }
    if (!ui.msg_t && !ui.ml.on) {                  /* the output limiter's dB, as on the keyboard (Jaime) */
        uint32_t d = jr_lm.db;
        str_cpy(b, "LIM ", sizeof b), fmt_int(b + 4, (int32_t)(d / 10u));
        n[0] = '.', n[1] = (char)('0' + d % 10u), n[2] = 0;
        str_cpy(b + str_len(b), n, 3);
        vg_text(b, 378, 11, VG_BOLD, !d ? 0x5E8A64 : d <= 30u ? 0xFFD23C : 0xFF5046, VG_RIGHT);
    }
    fmt_int(b, song.g[G_BPM]);
    vg_text(b, 434, 7, VG_BIG, VC_TEXT, VG_RIGHT);
    vg_text("BPM", 470, 13, VG_SMALL, VC_DIM, VG_RIGHT);
}
static void v_tabs(const yei_panel_t *pn)
{
    int i;
    for (i = 0; i < V_NTAB; i++) {
        int x = 8 + i * V_TAB_W, on = i == v_page;
        const char *s = i == V_ENV ? "ADSR" : i == V_ARP ? "ARP" : (uint32_t)i < jr_npage(pn) ? pn->pg[i].name : "";
        uint32_t c = i == V_ENV ? VC_ENV : i == V_ARP ? VC_ARP : v_c(pn->pg[i].col);
        if (!s || !s[0] || (i == V_ENV && v_drum()))
            continue;
        vg_round(x, V_TAB_Y, V_TAB_W - 4, V_TAB_H, 5, on ? c : VC_CELL);
        vg_text(s, x + (V_TAB_W - 4) / 2, V_TAB_Y + 5, VG_MED, on ? 0x000000 : VC_DIM, VG_CENTER);
    }
}
static void v_band(uint16_t *fb, const yei_panel_t *pn)
{
    uint32_t cur = jr_cur(TSEL), n;
    char b[24], c[24];
    int x = 14;
    vg_rect(0, V_BAND_Y, 480, V_BAND_H, v_c(pn->band));
    if (jr_dirty && jr_dirty_of == cur) {          /* changed and not saved: the red dot, ringed */
        vg_circle(18.0f, V_BAND_Y + V_BAND_H / 2.0f, 8.0f, 0xFFFFFF);
        vg_circle(18.0f, V_BAND_Y + V_BAND_H / 2.0f, 6.0f, 0xE02020);
        x = 34;
    }
    if (cur == YEI_NONE)
        str_cpy(b, "-", sizeof b);
    else
        jr_name_of(cur, b);
    cv_begin(350, V_BAND_H, pn->band);
    cv_text(0, CAP_IN(R, V_BAND_H), &AF_R, b, JR_WHITE);
    v_canvas(fb, x, V_BAND_Y);
    jr_label(cur, c);
    vg_text(c, 470, V_BAND_Y + 2, VG_BIG, 0xFFFFFF, VG_RIGHT);
    if (cur != YEI_NONE) {
        n = jr_list_len(jr_list_of(cur));
        str_cpy(c, yei_store_edited((uint16_t)cur) ? "EDITED \xC2\xB7 OF " : "OF ", sizeof c);
        fmt_int(c + str_len(c), (int32_t)n);
        vg_text(c, 470, V_BAND_Y + 25, VG_SMALL, 0xFFFFFF, VG_RIGHT);
    }
}
static void v_cells(const yei_panel_t *pn)
{
    static const char *const CAP[2][4] = {{"1", "2", "3", "4"}, {"K5", "K6", "K7", "K8"}};
    uint32_t r, k, rows = v_page <= V_FX ? 2u : 1u;
    char n[20], v[24];
    uint32_t col = v_page <= V_FX ? v_c(pn->pg[v_page].col) : v_page == V_ENV ? VC_ENV : VC_ARP;
    for (r = 0; r < rows; r++) {
        int on = r == v_row, y = V_CELL_Y(r);
        for (k = 0; k < 4u; k++) {
            uint32_t j = r * 4u + k, c = col;
            int bi, x = V_CELL_X(k);
            int32_t p = v_knob(j, n, v, &bi), w = V_CELL_W - 16;
            const yei_knob_t *kn = v_page <= V_FX ? jr_knob(j) : 0;
            if (kn && kn->col)
                c = v_c(kn->col);
            vg_round(x, y, V_CELL_W, V_CELL_H, 6, on ? c : VC_CELL);
            if (on)
                vg_round(x + 3, y + 3, V_CELL_W - 6, V_CELL_H - 6, 4, 0x101010);
            if (p < 0)
                continue;
            vg_text(n, x + 8, y + 7, VG_BOLD, on ? c : VC_DIM, VG_LEFT);
            vg_text(v, x + 8, y + 27, vg_text_width(v, VG_BIG) > V_CELL_W - 14 ? VG_BOLD : VG_BIG, on ? 0xFFFFFF : 0xC4C4CC, VG_LEFT);
            if (on)
                vg_text(CAP[v_trawun][k], x + V_CELL_W - 8, y + 35, VG_SMALL, VC_DIM, VG_RIGHT);
            vg_rect(x + 8, y + V_CELL_H - 17, w, 7, VC_LINE);
            if (bi)
                p >= 50 ? vg_rect(x + 8 + w / 2, y + V_CELL_H - 17, (p - 50) * w / 100 + 1, 7, c)
                        : vg_rect(x + 8 + p * w / 100, y + V_CELL_H - 17, (50 - p) * w / 100 + 1, 7, c);
            else
                vg_rect(x + 8, y + V_CELL_H - 17, p * w / 100, 7, on ? c : vg_mix(VC_CELL, c, 0.6f));
            if (on) {
                n[11] = v[11] = 0;
                vibe_led_ring(VE_1 + (int)k, (float)p / 100.0f, bi);
                vibe_link_encoder(VE_1 + (int)k, n, v);
                vf_encoder(VE_1 + (int)k, x, y, V_CELL_W, V_CELL_H);
            }
        }
    }
}
static void v_env_curve(void)                      /* ENV: its shape under the four knobs */
{
    float a = (float)jr_target(TSEL, P_ATK) / 127.0f, d = (float)jr_target(TSEL, P_DEC) / 127.0f,
          s = (float)jr_target(TSEL, P_SUS) / 127.0f, r = (float)jr_target(TSEL, P_REL) / 127.0f;
    float y0 = 272.0f, h = 60.0f, x = 14.0f, x1 = x + 4.0f + a * 104.0f, x2 = x1 + 4.0f + d * 108.0f, x3 = 350.0f,
          x4 = x3 + 4.0f + r * 104.0f, ys = y0 - h * s;
    vg_line(10, y0 + 2, 470, y0 + 2, 1.5f, VC_LINE);
    vg_line(x, y0, x1, y0 - h, 3.0f, VC_ENV);
    vg_line(x1, y0 - h, x2, ys, 3.0f, VC_ENV);
    vg_line(x2, ys, x3, ys, 3.0f, VC_ENV);
    vg_line(x3, ys, x4, y0, 3.0f, VC_ENV);
}
static void v_pad_name(const char *s, int x, int y, int w, uint32_t c)   /* one line, or two where it does not fit (8 x 2) */
{
    char a[24];
    const char *b = 0;
    uint32_t k;
    int f = vg_text_width(s, VG_MED) > w ? VG_SMALL : VG_MED;
    str_cpy(a, s, sizeof a);
    if (vg_text_width(s, f) > w)
        for (k = str_len(a); k-- && !b;)
            if (a[k] == ' ')
                a[k] = 0, b = &a[k + 1u];
    if (!b && vg_text_width(s, f) > w + 8)         /* (RING/NOISE, SAW-PULSE) */
        for (k = 1; s[k] && s[k + 1u] && !b; k++)
            if (s[k] == '/' || s[k] == '-')
                a[k + 1u] = 0, b = &s[k + 1u];
    if (!b) {
        vg_text(a, x, y - 8, f, c, VG_CENTER);
        return;
    }
    f = vg_text_width(a, VG_MED) > w || vg_text_width(b, VG_MED) > w ? VG_SMALL : VG_MED;
    vg_text(a, x, y - 16, f, c, VG_CENTER);
    vg_text(b, x, y + 2, f, c, VG_CENTER);
}
static void v_draw_pads(const yei_panel_t *pn)
{
    uint32_t p;
    for (p = 0; p < 16u; p++) {
        uint32_t lit, c = jr_pad_col(pn, p, &lit), full = jr_pad_def(pn, p)->col;
        const char *s = jr_pad_def(pn, p)->name;
        int x, y, w, h, dark;
        /* (a screen shows a tenth of the light as black: the least of a pad's options starts at a third here) */
        if (lit)
            c = vg_mix(0x000000, full, 0.33f + 0.67f * (float)lit / 100.0f);
        dark = (c >> 16) * 30u + ((c >> 8) & 255u) * 59u + (c & 255u) * 11u < 11000u;
        char b[4];
        v_pad_box(p, &x, &y, &w, &h);
        if (!s) {
            vg_frame(x + 2, y + 2, w - 4, h - 4, 1, 0x222226);
            continue;
        }
        vg_round(x + 2, y + 2, w - 4, h - 4, 6, lit ? c : VC_CELL);
        if (!lit)
            vg_frame(x + 4, y + 4, w - 8, h - 8, 1, vg_mix(0, full, 0.55f));
        v_pad_name(s, x + w / 2, y + h / 2, w - 10, !lit ? 0xD8D8DE : dark ? 0xFFFFFF : 0x000000);
        fmt_int(b, (int32_t)p + 1);
        vg_text(b, x + 8, y + 5, VG_SMALL, !lit ? VC_DIM : dark ? 0xFFFFFF : 0x000000, VG_LEFT);
        if (p == v_pcur)
            vg_frame(x, y, w, h, 3, 0xFFFFFF);
    }
}
static void v_draw_list(const yei_panel_t *pn)
{
    int i, a = v_lpage(), n = (int)jr_list_len(v_llist);
    uint32_t cur = jr_cur(TSEL);
    char b[48], c[20];
    str_cpy(b, v_favw ? "SAVE TO J-FAV: CHOOSE A PLACE" : JR_SYN_NAME[v_llist], sizeof b);
    vg_rect(0, 70, 480, 25, v_favw ? 0x8A1C1C : v_c(pn->band));
    if (!v_favw)
        vg_text("<", 14, 75, VG_BOLD, 0xFFFFFF, VG_LEFT), vg_text(">", 466, 75, VG_BOLD, 0xFFFFFF, VG_RIGHT);
    vg_text(b, 240, 75, VG_MED, 0xFFFFFF, VG_CENTER);
    fmt_int(b, a + 1), str_cpy(b + str_len(b), "-", 2);
    fmt_int(b + str_len(b), a + 2 * V_LROWS < n ? a + 2 * V_LROWS : n);
    str_cpy(b + str_len(b), " OF ", 5), fmt_int(b + str_len(b), n);
    vg_text(b, 440, 76, VG_SMALL, 0xFFFFFF, VG_RIGHT);
    for (i = a; i < n && i < a + 2 * V_LROWS; i++) {
        int k = i - a, x = k >= V_LROWS ? 242 : 6, y = V_LIST_Y + k % V_LROWS * V_LIST_H, on = i == v_lcur;
        uint32_t idx = jr_list_at(v_llist, (uint32_t)i);
        int has = jr_name_of(idx, c), play = idx == cur;
        if (on)
            vg_round(x, y, 232, V_LIST_H - 1, 4, 0xF2F2F4);
        fmt_int(b, i + 1);
        vg_text(b, x + 34, y + 3, VG_SMALL, on ? 0x404048 : VC_DIM, VG_RIGHT);
        vg_text(has ? c : "empty", x + 44, y + 3, VG_MED, on ? 0x000000 : play ? VC_AMBER : has ? VC_TEXT : 0x606068, VG_LEFT);
        if (play)
            vg_text("ON", x + 224, y + 3, VG_BOLD, on ? 0x000000 : VC_AMBER, VG_RIGHT);
    }
}
static void v_draw_all(const yei_panel_t *pn)
{
    uint32_t pg, k, keep = jr_page, np = jr_npage(pn);
    char n[16], v[24];
    for (pg = 0; pg < np; pg++) {
        int x = 8 + (int)pg * 157;
        uint32_t c = v_c(pn->pg[pg].col);
        jr_page = (uint8_t)pg;
        vg_round(x, 70, 150, 22, 4, c);
        vg_text(pn->pg[pg].name, x + 75, 73, VG_MED, 0x000000, VG_CENTER);
        for (k = 0; k < 8u; k++) {
            if (!jr_knob(k))
                continue;
            jr_own = 1;
            jr_kshow(k, n, v);
            jr_own = 0;
            v[9] = 0;
            vg_text(n, x + 2, 97 + (int)k * 23, VG_SMALL, c, VG_LEFT);
            vg_text(v, x + 150, 97 + (int)k * 23, VG_BOLD, VC_TEXT, VG_RIGHT);
        }
    }
    jr_page = (uint8_t)keep;
}
static int v_wrap(const char *s, int y, int font, uint32_t c, int lo, int hi)   /* a paragraph; drawn between lo and hi */
{
    char l[100];
    uint32_t n = 0, sp = 0;
    int h = vg_font_height(font) + 2;
    while (*s || n) {
        l[n] = *s == (char)0xFC ? 'u' : *s;        /* (the firmware's Latin-1) */
        l[n + 1u] = 0;
        if (*s == ' ')
            sp = n;
        if (*s && n < 98u && vg_text_width(l, font) <= 456) {
            n++, s++;
            continue;
        }
        if (*s && sp)
            s -= n - sp - 1u, n = sp;
        l[n] = 0;
        if (y >= lo && y + h <= hi)
            vg_text(l, 12, y, font, c, VG_LEFT);
        y += h, n = 0, sp = 0;
    }
    return y;
}
static void v_draw_menu(void)
{
    int y = 206;
    y = v_wrap("LIVEnPERF Yei Edition " FELUCCA_VERSION ", by Jimmhy Araya. Free software, GPL-3.0-only.", y, VG_BOLD, VC_TEXT, 0, 282);
    y = v_wrap("Whose work it stands on: CREDITS.", y + 2, VG_SMALL, VC_DIM, 0, 282);
    v_wrap("RESTORE brings every factory preset back.", y + 2, VG_SMALL, VC_DIM, 0, 282);
}
static void v_draw_credits(void)
{
    uint32_t i;
    int y = 72 - v_cscr;
    for (i = 0; i < NELEM(MENU_CREDITS); i++) {
        const menu_credit_t *c = &MENU_CREDITS[i];
        if (!c->text[0])
            y += 10;
        else
            y = v_wrap(c->text, y, c->kind == MC_TITLE ? VG_BIG : VG_SMALL,
                       c->kind == MC_TITLE ? VC_AMBER : c->kind == MC_URL ? 0x80B0FF : VC_TEXT, 68, 282);
    }
    y = v_wrap("VIBE FM SDK (Sven Trogus, Apache-2.0; fonts OFL-1.1)", y + 10, VG_SMALL, VC_TEXT, 68, 282);
    if (y < 200 && v_cscr > 0)                     /* (the end: no further) */
        v_cscr = (int16_t)(v_cscr - (200 - y) > 0 ? v_cscr - (200 - y) : 0);
}
static void v_draw_ask(void)
{
    static const char *const Q[5] = {"", "SAVE THIS SOUND?", "BACK TO FACTORY?", "REPLACE THIS FAVOURITE?", "RESTORE ALL PRESETS?"};
    static const char *const W[5] = {"", "Your version takes the place of this preset. SHIFT, then FACTORY undoes it.",
                                     "Your changes to this preset are deleted, the saved ones too. This cannot be undone.",
                                     "The sound kept in this place is lost. This cannot be undone.",
                                     "Every preset you changed goes back to its factory sound. J-FAV stays. This cannot be undone."};
    uint32_t cur = jr_cur(TSEL);
    char b[48], n[20];
    vg_rect(0, 40, 480, 242, VC_BG);
    vg_rect(0, 46, 480, 40, v_ask == VA_SAVE ? 0x1F5F3A : 0x8A1C1C);
    vg_text(Q[v_ask], 240, 55, VG_BIG, 0xFFFFFF, VG_CENTER);
    if (v_ask != VA_ALL) {
        uint32_t i = v_ask == VA_FAV ? YEI_GU * YEI_GSIZE + (uint32_t)v_lcur : cur;
        str_cpy(b, JR_SYN_NAME[jr_list_of(i)], sizeof b), str_cpy(b + str_len(b), " ", 2);
        fmt_int(b + str_len(b), (int32_t)jr_lin(i) + 1), str_cpy(b + str_len(b), "  ", 3);
        jr_name_of(i, n), str_cpy(b + str_len(b), n, 20);
        vg_text(b, 240, 110, VG_BIG, VC_AMBER, VG_CENTER);
    }
    v_wrap(v_trawun && v_ask == VA_SAVE ? "Your version takes the place of this preset. EDIT, then FACTORY undoes it." : W[v_ask], 156, VG_MED, VC_TEXT, 0, 282);
    vg_text(v_ask == VA_SAVE ? (v_trawun ? "SAVE: YES     HOME: NO" : "DATA pushed or F1: YES     RETURN or F6: NO")
                             : v_trawun ? "TOUCH YES     HOME: NO" : "F4: YES     RETURN or F6: NO", 240, 240, VG_BOLD, VC_DIM, VG_CENTER);
}
static void v_softkeys(const yei_panel_t *pn)
{
    static const char *const SH[6] = {"SAVE", "J-FAV", "FACTORY", "LEARN", "ALL", "MENU"};
    static uint8_t said[6][8];
    uint32_t f;
    for (f = 0; f < 6u; f++) {
        const char *s = "";
        int on = 0, x = (int)f * 80;
        uint32_t c = VC_DIM;
        char l[8];
        if (v_ask)
            s = f == v_yes_key() ? "YES" : f == 5u ? "NO" : "", c = f == 5u ? 0xFFFFFF : 0x60E090;
        else if (v_sh_on)
            s = SH[f], c = 0x000000;
        else if (v_page == V_MENU || v_page == V_CRED)
            s = f == 0u && v_page == V_MENU ? "RESTORE" : f == 1u ? "CREDITS" : f == 2u && v_trawun ? "HELP" : f == 5u ? "BACK" : "", on = f == 1u && v_page == V_CRED;
        else if (v_favw)
            s = f == 0u ? "SAVE" : f == 5u ? "CANCEL" : "";
        else if (f == 0u)
            s = pn->pg[0].name, on = v_page == V_P0, c = v_c(pn->pg[0].col);
        else if (f == 1u)
            s = pn->pg[jr_npage(pn) > 2u ? 1 : 2].name ? pn->pg[jr_npage(pn) > 2u ? 1 : 2].name : "FX", on = v_page == V_P1,
                   c = v_c(pn->pg[1].col);
        else
            s = f == 2u ? "< SYNTH" : f == 3u ? "SYNTH >" : f == 4u ? "PADS" : "PRESETS",
            on = (f == 4u && v_page == V_PADS) || (f == 5u && v_page == V_LIST), c = VC_TEXT;
        vg_round(x + 2, V_SOFT_Y, 76, 34, 5, v_sh_on && !v_ask ? VC_AMBER : on ? c : VC_CELL);
        vg_text(s, x + 40, V_SOFT_Y + 9, VG_BOLD, on ? 0x000000 : c, VG_CENTER);
        vf_key(VB_F1 + (int)f, x + 2, V_SOFT_Y, 76, 34);
        str_cpy(l, s, sizeof l);
        if (!str_eq(l, (const char *)said[f])) {
            str_cpy((char *)said[f], l, 8);
            vibe_label(VB_F1 + (int)f, l);
        }
    }
}
static const char *const V_HELP[] = {
    "KEYS", "play",                       "PADS", "synth switches",
    "A", "synth",                         "B", "preset",
    "ENCODERS 1-4", "the lit row",        "DATA", "tempo, lists",
    "DATA PUSHED", "presets",             "DATA HELD", "save sound",
    "K1", "first page",                   "K2", "envelope",
    "K3", "SEQ switch",           "K4", "arpeggio page",
    "K5", "effects",                      "K6", "HOLD",
    "PLAY", "arpeggio on",          "STOP", "silence",
    "REC", "tap tempo",                   "\xE2\x97\x80 \xE2\x96\xB6", "synth",
    "SAME PAGE AGAIN", "other 4 knobs",   "SHIFT TAPPED", "save, menu ..",
    "RETURN", "first page",               "ENTER HELD", "one-knob use"};
static const char *const V_HELP_T[] = {            /* (22 lines at most) */
    "PADS", "synth switches",
    "K1", "volume",                       "K2", "preset, lists",
    "K3", "sound level",           "K5-K8", "the lit row",
    "< >", "synth",                       "SEL", "pads page",
    "ENV", "envelope",                    "LFO", "SEQ switch",
    "ARP", "arpeggio page",               "FX", "effects",
    "SEQ", "HOLD",                        "PLAY", "arpeggio on",
    "REC", "tap tempo",                   "SAVE HELD", "save sound",
    "SAVE", "presets",                    "SAME PAGE AGAIN", "other 4 knobs",
    "HOME", "back",                       "GLO", "menu, this help",
    "EDIT", "save, J-FAV .."};

static void v_lights(const yei_panel_t *pn)
{
    uint32_t p, lit, i;
    for (p = 0; p < 16u; p++) {
        uint32_t c = jr_pad_col(pn, p, &lit), d = jr_pad_def(pn, p)->col;
        (void)c;
        vibe_led_pad((int)p, d, (float)lit / 100.0f);
    }
    for (i = 0; i < 6u; i++)
        vibe_led_button(VB_F1 + (int)i, v_sh_on ? VC_AMBER : 0xFFFFFF, 0.3f);
    vibe_led_button(VB_SHIFT, VC_AMBER, v_sh_on ? 1.0f : 0.2f);
    vibe_led_button(VB_K1, v_c(pn->pg[0].col), v_page == (v_trawun ? V_PADS : V_P0) ? 1.0f : 0.3f);
    vibe_led_button(VB_K2, VC_ENV, v_drum() ? 0.0f : v_page == V_ENV ? 1.0f : 0.3f);
    vibe_led_button(VB_K3, 0x5FD0C8, fm1_led[panel.btn[B_SEQ]] ? 1.0f : 0.3f);
    vibe_led_button(VB_K4, VC_ARP, v_page == V_ARP ? 1.0f : 0.3f);
    vibe_led_button(VB_K5, 0x5696FF, v_page == V_FX ? 1.0f : 0.3f);
    vibe_led_button(VB_K6, VC_AMBER, TSEL->p[P_AHOLD] ? 1.0f : 0.15f);
    vibe_led_button(VB_PLAY, 0x40E070, TSEL->p[P_AMODE] ? 1.0f : 0.15f);
    vibe_led_button(VB_REC, 0xFF3030, 0.4f);
}
static void v_tick(void)                           /* what waits for time to pass, each frame */
{
    uint32_t i, n;
    if (v_push_ms && !v_push_done && fm1_ms - (v_push_ms & ~1u) >= 600u) {
        v_push_done = 1;
        if (v_push_b == VB_ENTER)
            v_focus = !v_focus;
        else
            v_asked(VA_SAVE);
    }
    if (v_sh_on && fm1_ms - v_sh_ms >= 5000u)
        v_sh_on = 0;
    for (n = 0; fm1_ms - v_draw_ms >= 15u && n < 8u; n++) {   /* the keyboard's own frames: its messages' timers */
        v_draw_ms += 15u;
        if (ui.msg_t == 1u && fm1_ms - ui.msg_ms < JR_MSG_MS)
            continue;
        if (ui.msg_t && !--ui.msg_t && ui.msg2[0]) {
            str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
            ui.msg2[0] = 0, ui.msg_t = 60;
        }
    }
    if (n == 8u)
        v_draw_ms = fm1_ms;
    for (i = 0; i < V_NPAR; i++) {
        float v = v_par(i), d = v - v_seen[i];
        if (d > 0.05f || d < -0.05f)
            v_seen[i] = v, vibe_param_set((int)i, v);
    }
    jr_lim_poll();
}
void vibe_on_draw(uint16_t *fb)
{
    const yei_panel_t *pn = jr_pn();
    vg_begin(fb);
    V_ENTER();                                     /* the keyboard's main loop: one step */
    web_loop();
    v_tick();
    V_LEAVE();
    v_store_poll();
    /* (drawn without the lock: what is read below is the control flow's own, or a single number the audio sets) */
    if (web_boot_ms || !pn || fm1_ms - v_boot_ms < 1800u) {
        v_splash(fb);
        return;
    }
    if (v_page <= V_FX)
        jr_page = v_page;
    if ((v_page == V_P1 && jr_npage(pn) < 3u) || (v_page == V_ENV && v_drum()))
        v_page = V_P0;
    v_lights(pn);
    if (v_help) {
        if (v_trawun)
            vg_controls("LIVEnPERF Yei Edition", V_HELP_T, (int)(NELEM(V_HELP_T) / 2u));
        else
            vg_controls("LIVEnPERF Yei Edition", V_HELP, (int)(NELEM(V_HELP) / 2u));
        return;
    }
    vg_clear(VC_BG);
    vf_enable(v_focus == 1 && !v_ask && v_page != V_PADS && v_page != V_LIST && v_page != V_CRED);
    vf_begin();
    v_header(fb, pn);
    if (v_ask)
        v_draw_ask();
    else if (v_page < V_NTAB) {
        v_tabs(pn);
        v_band(fb, pn);
        v_cells(pn);
        if (v_page == V_ENV)
            v_env_curve();
        if (v_page == V_ARP)
            vg_text(TSEL->p[P_AMODE] ? "Hold a chord. HOLD keeps it playing." : "PLAY starts the arpeggio.", 240, 232, VG_MED, VC_DIM, VG_CENTER);
    } else if (v_page == V_PADS)
        vg_text("PADS", 14, 48, VG_MED, VC_TEXT, VG_LEFT), v_draw_pads(pn);
    else if (v_page == V_LIST)
        vg_text("PRESETS", 14, 46, VG_MED, VC_TEXT, VG_LEFT), v_draw_list(pn);
    else if (v_page == V_ALL)
        vg_text("ALL THE KNOBS", 14, 46, VG_MED, VC_TEXT, VG_LEFT), v_draw_all(pn);
    else if (v_page == V_MENU)
        vg_text("MENU", 14, 80, VG_BIG, VC_TEXT, VG_LEFT), v_cells(pn), v_draw_menu();
    else
        v_draw_credits();
    v_softkeys(pn);
    vf_end(0xFFFFFF);
    vibe_link_page(v_page <= V_FX ? pn->pg[v_page].name : v_page == V_ENV ? "ADSR" : v_page == V_ARP ? "ARP" : v_page == V_PADS ? "PADS" :
                   v_page == V_LIST ? "PRESETS" : "MENU");
    if (v_page < V_NTAB || v_page == V_PADS) {
        char b[12], n[20];
        str_cpy(b, pn->logo, sizeof b);
        jr_name_of(jr_cur(TSEL), n);
        n[11] = 0;
        vibe_link_encoder(VE_A, v_trawun ? "LEVEL" : "SYNTH", v_trawun ? "" : b);
        if (!v_trawun)
            vibe_link_encoder(VE_B, "PRESET", n);
        fmt_int(b, song.g[G_BPM]);
        vibe_link_encoder(VE_DATA, v_trawun ? "PRESET" : "TEMPO", v_trawun ? n : b);
    }
}

static void v_ui_init(void)
{
    vibe_device_info d;
    uint32_t i;
    for (i = 0; i < 240u * 240u; i++)
        v_spl[i] = web_fb[i];
    vibe_device(&d);
    if (d.pad_cols == 8u && d.pad_rows == 2u)      /* (two rows of eight, as a Launchkey's) */
        v_padc = 8, v_padr = 2;
    else if (v_trawun)
        v_padc = 8, v_padr = 2;
    vf_mode(VF_ALWAYS);                            /* (the SDK's own hold takes DATA too, and DATA held is SAVE: v_focus) */
    vibe_params(V_PARAMS, V_NPAR);
    vibe_param_groups(V_GROUPS);
    for (i = 0; i < V_NPAR; i++)
        v_seen[i] = v_par(i), vibe_param_set((int)i, v_seen[i]);
    vibe_label(VB_K1, v_trawun ? "PADS" : "PAGE 1"), vibe_label(VB_K2, "ENV"), vibe_label(VB_K3, "SWITCH");
    vibe_label(VB_K4, "ARP"), vibe_label(VB_K5, "FX"), vibe_label(VB_K6, "HOLD");
    v_boot_ms = v_draw_ms = fm1_ms;
}
