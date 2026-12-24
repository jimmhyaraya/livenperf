/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE: the native 480 x 320 STAGE (rehearsal and SHOW), after UX Expert's design approved by Jim
 * (2026-12-16, ux/n-stage-1x.png, n-show-1x.png). Included by livenperf.c (one unit with the core): it reads the core's
 * state as lnp_stage.c's lnp_stage_draw does and draws it with the SDK's vg_*; the touch row acts through the same
 * paths as the FM-1's buttons (labels pressed) or the SMK-37's < > (lnp_song_dir). Every other screen stays the FM-1's
 * picture beside the column (variant D). 2.0-A A5 will give these reads a view of their own (lnp_view). */

#define VS_BL 0x6E9BE0
#define VS_GR 0x6CBE8C
#define VS_YE 0xE3CF5C
#define VS_RE 0xE0664A
#define VS_HI 0xFFE2B4
#define VS_AM 0xFFB64A
#define VS_MID 0xB47120
#define VS_DIM 0x7B4C10
#define VS_SEP 0x4A2C08
#define VS_BG2 0x140E06
static const uint32_t VS_TCOL[4] = {VS_BL, VS_GR, VS_YE, VS_RE};
static const int16_t VS_CX[4] = {10, 125, 240, 355};
/* (2.0, no T1 / T2 / T3) a player's badge: the number of the song's sound it holds ("3"), "DR" the drums, "--" none;
 * its colour: amber a sound, red the drums. Before 2.0: T1 T2 T3 DR in the track's colour */
static void v_ttag(char *b, uint32_t t)            /* b: 4 bytes at least */
{
#if LNP_VIEW_SOUNDS
    uint32_t p;
    if (t == TRK_DRUM) {
        str_cpy(b, "DR", 4);
        return;
    }
    for (p = 0; p < 16u && lnp_place_trk(p) != t; p++)
        ;
    if (p < 16u)
        fmt_int(b, (int32_t)p + 1);
    else
        str_cpy(b, "--", 4);
#else
    b[0] = t == TRK_DRUM ? 'D' : 'T', b[1] = t == TRK_DRUM ? 'R' : (char)('1' + t % 3u), b[2] = 0;
#endif
}
static uint32_t v_tcol(uint32_t t)
{
#if LNP_VIEW_SOUNDS
    return t == TRK_DRUM ? VS_RE : VS_AM;
#else
    return VS_TCOL[t & 3u];
#endif
}
static const char *vt_act(const char *a)           /* (2.1, UX: K4 says what ENTER does: ADD, OPEN, LOAD) */
{
#if LNP_V21
    if (str_eq(a, "USE") || str_eq(a, "PUT IN"))
        return "ADD";
    if (str_eq(a, "ENTER"))
        return "OPEN";
#endif
    return a;
}
static void v_tname(char *b, uint32_t t)           /* in a header: "SOUND 3", "DRUMS" (2.0); T1..DR before */
{
#if LNP_VIEW_SOUNDS
    if (t == TRK_DRUM) {
        str_cpy(b, "DRUMS", 8);
        return;
    }
    str_cpy(b, VT("SOUND ", "PRESET "), 12);
    v_ttag(b + str_len(b), t);
#else
    v_ttag(b, t);
#endif
}

static uint32_t vs_565(uint16_t c)                 /* the core's RGB565 (gfx.c RGB) to 0xRRGGBB */
{
    uint32_t r = c >> 11, g = (c >> 5) & 63u, b = c & 31u;
    return (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2);
}
static int vs_on(void)                             /* the native stage instead of the FM-1's picture */
{
    return lnp_stage && !(lnp_gd && !lnp_show) && !(lnp_show && lnp_show_list) && !lnp_pick && !lnp_ask;
}

/* the pick (the levels' mark, the logo): five bars 9 11 / 11 11 / 11 9 / 7 5 / 3 1 wide, lit down to the level */
static void vs_pick(int x, int y, uint32_t level, int k)
{
    static const uint8_t W[10] = {9, 11, 11, 11, 11, 9, 7, 5, 3, 1};
    static const uint32_t C[5] = {0xFFE2B0, 0xFFCB7D, 0xFFB54A, 0xD8922F, 0xB07020};
    int r;
    for (r = 0; r < 10; r++) {
        int bar = r / 2;
        vg_rect(x + ((11 - W[r]) / 2) * k, y + r * k + bar * 2, W[r] * k, k, (uint32_t)bar < level ? C[bar] : VS_SEP);
    }
}

static const char *vs_way(void)                    /* the way to the lists, by the name of the key that is there: the VIBE's, */
{                                                  /* or a controller's that a host translates (HOME and SAVE of its own) */
    if (v_left_on())
        return lnp_show ? "HOME: BANK ORDER" : "SAVE: BANK PRESETS";
    return lnp_show ? "RETURN: BANK ORDER" : "ENTER: BANK PRESETS";
}

/* the touch row: six keys, 80 px each */
typedef struct { const char *cap, *sub; uint8_t act; } vs_key;
enum { VA_NONE, VA_MODE, VA_TAP, VA_PREV, VA_NEXT, VA_GLO, VA_SAVE, VA_PUNCH, VA_DROP, VA_LATCH,
       VA_HOMEK, VA_FAV, VA_PUTON, VA_PGP, VA_PGN, VA_STORE, VA_SNDS, VA_NAME, VA_PADS, VA_NEW, VA_THRU, VA_PEDAL, VA_FWS, VA_WIFI };   /* (the rows below are tables: a key's place is its index,
                                                                  * F1..F6; UX Expert / Jim may move them) */
/* (Jim 2026-12-16, via UX Expert: the screen does not repeat the VIBE's own keys. HOME is Back (RETURN), held 3 s
 * rehearsal / SHOW; SAVE is DATA pressed; PLAY STOP REC the transport; the house key the host's) */
static const vs_key VS_REH_K[6] = {{"GLO", 0, VA_GLO}, {VT("SOUNDS", "BANK"), VT(0, "PRESETS"), VA_SNDS}, {"TAP", 0, VA_TAP},
                                   {"PADS", 0, VA_PADS}, {VT("<SONG", "<BANK"), 0, VA_PREV}, {VT("SONG>", "BANK>"), 0, VA_NEXT}};
static const vs_key VS_SHOW_K[6] = {{"PUNCH", 0, VA_PUNCH}, {"DROP", 0, VA_DROP}, {"LATCH", 0, VA_LATCH},
                                    {"PADS", 0, VA_PADS}, {VT("<SONG", "<BANK"), 0, VA_PREV}, {VT("SONG>", "BANK>"), 0, VA_NEXT}};
                                    /* (Jim 2026-12-16: PADS on F4, the mode under it; in SHOW the tempo is REC tapped) */
static const char *const VS_PADM[LNP_PADS_N] = {"STAGE", "PLAY", VT("SOUNDS", "PRESETS"), VT("SONGS", "BANKS"), "ENGINE"};   /* (2.0.1: + ENGINE) */
#if LNP_V21                                        /* (2.1, UX: GLO | NEW; ENTER is PUT IN BANK, FAV is KNOB 2's TYPE) */
static const vs_key VS_BRW_K[6] = {{"GLO", 0, VA_GLO}, {"NEW", 0, VA_NEW}, {0, 0, VA_NONE},
                                   {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
#else
static const vs_key VS_BRW_K[6] = {{"GLO", 0, VA_GLO}, {"FAV", 0, VA_FAV}, {"PUT ON", 0, VA_PUTON},
                                   {0, 0, VA_NONE}, {0, 0, VA_NONE}, {0, 0, VA_NONE}};
#endif
/* (2.5, UX) a Launchkey plays the panel: its own < and > (and SAVE, EDIT, HOME), not on the screen again */
static int v_lk(void)
{
#if LNP_LANG
    extern uint8_t lnp_i18n_ctl;
    return lnp_i18n_ctl == 2u;
#else
    return v_left_on();
#endif
}
/* 1: key k is a button of the Launchkey there: < > where they are a page's or a bank's (the GRID's bars, a name's
 * letters are the screen's alone); of STAGE's and SHOW's rows all of them, but PUNCH, DROP and LATCH are drawn while they
 * are on (a state is always seen; the pads' mode: vs_padm). Asked at each picture and each touch: unplugged, the keys are
 * back */
static int vs_dup(const vs_key *k)
{
    if (!v_lk() || !k->cap || k->act == VA_GLO)     /* (GLO: the screen's alone, UX 2026-12-23) */
        return 0;
    if ((k >= VS_REH_K && k < VS_REH_K + 6) || (k >= VS_SHOW_K && k < VS_SHOW_K + 6))
        return !(k->act == VA_PUNCH ? lnp_pon != 0 : k->act == VA_DROP ? lnp_drop != 0 : k->act == VA_LATCH && lnp_latch != 0);
    return k->act == VA_PREV || k->act == VA_NEXT ||
           (k->act == VA_PGP && k->cap[1] == 'P') || (k->act == VA_PGN && k->cap[0] == 'P');
}
static void vs_padm(int y)                         /* (2.5, UX) a Launchkey: what a pad does, said; its button changes it */
{
    static const char *const M[LNP_PADS_N] = {"PADS: STAGE", "PADS: PLAY", "PADS: PRESETS", "PADS: BANKS", "PADS: ENGINE"};
    if (v_lk())
        vg_text(M[lnp_smk_play % LNP_PADS_N], 470, y, VG_SMALL, VS_HI, VG_RIGHT);
}
static int8_t vs_down = -1;                        /* the key under the finger */

static void vs_act(uint32_t a)                     /* (the control flow: the main loop's side) */
{
    switch (a) {
    case VA_SNDS: {                                /* SOUNDS: the song's sounds, on the one the track plays */
#if LNP_V21                                        /* (2.2: F2 BANK PRESETS, as ENTER on STAGE: the core's own way in) */
        vq_put(VQ_TAP, B_SAVE, 80, 0);
        break;
#endif
        uint32_t m = song.sel == TRK_DRUM ? lnp_drum_snd : lnp_tsnd[song.sel % NPART];
        if (lnp_cur == LNP_NONE)
            break;
        if (m < LNP_SNDS)
            lnp_snd_sel = (uint8_t)m;
        lnp_open_graph(GR_LSND);
        ui.force = 1;
        break;
    }
    case VA_TAP: vq_put(VQ_TAP, B_REC, 80, 0); break;
    case VA_NAME:                                  /* (2.1, UX: BANKS' NAME, the loaded bank's; another: load it first) */
        if (lnp_cur != LNP_NONE && lnp_slot == lnp_cur)
            lnp_open_graph(GR_LNAME), ui.force = 1;
        else
            ui_message("ENTER LOADS IT, THEN NAME");
        break;
    case VA_PREV: case VA_NEXT:
        lnp_song_dir(a == VA_NEXT ? 1 : -1);       /* (as the SMK-37's < >: on STAGE and in Show, the set) */
        lnp_show_list = 0;
        ui.force = 1;
        break;
    case VA_GLO: vq_put(VQ_TAP, B_GLO, 80, 0); break;
    case VA_SAVE: vq_put(VQ_TAP, B_SAVE, 80, 0); break;
    case VA_PUNCH: case VA_DROP: {                 /* PUNCH / DROP: on at a tap, off at the next (FX / SEL held) */
        uint32_t l = a == VA_PUNCH ? B_FX : B_SCL, m = 1u << l;
        v_held ^= m;
        vq_put(VQ_BTN, (uint8_t)l, (int16_t)((v_held & m) != 0), 0);
        break;
    }
    case VA_LATCH: vq_put(VQ_TAP, B_ARP, 80, 0); break;
    case VA_PADS: lnp_pads_mode_next(); break;     /* STAGE -> PLAY -> SOUNDS -> SONG+TRACKS (the SMK's KNOB BANK) */
    default: break;
    }
}
static int vs_brw_on(void);
static int vp_on(void);
static const vs_key VP_K[6];
static void vp_key(int i, int down);
static void vp_touch(int x, int y);
static void vs_brw_key(int i);
static int vs_brw_touch(int x, int y);
static int vn_on(void), vo_on(void), vk_on(void), vl_on(void);
static const vs_key VN_K[6], VO_K[6], VK_K[6];
static const vs_key *vl_keys(void);
static void vn_key(int i), vo_key(int i), vn_touch(int x, int y), vo_touch(int x, int y), vk_key(int i), vk_touch(int x, int y);
static void vl_key(int i), vl_touch(int x, int y), vl_tabbar(void);
static int vl_tab_touch(int x);
static int vg_on(void);
static uint8_t vg_index;                  /* (v_glo.c: the INDEX of GLO's pages is open) */
static const vs_key *vg_keys(void);
static void vg_key(int i), vg_touch(int x, int y);
static int vd_on(void), vr_on(void);
static int vt_q_on(void);                 /* (2.5, v_kit.c) a user's kit's question, over any page */
static const vs_key *vt_q_keys(void);
static void vt_q_touch(int x, int y);
static int vw_on(void), vw_pick_on(void), vw_list_on(void), vw_ask_on(void), vu_on(void), vu_drum_on(void);   /* (Port A) */
static const vs_key *vw_keys(void), *vu_keys(void);
static void vw_key(int i), vw_touch(int x, int y), vu_key(int i), vu_touch(int x, int y);
static const vs_key *vd_keys(void);
static void vd_key(int i), vd_touch(int x, int y);
/* F1-F6 under the display (the soft keys: hosts send no touch there, SDK 18): the row's keys. PUNCH / DROP held as
 * the unit's FX / SEL; the rest on the press */
static uint8_t vs_fheld[6];                        /* (QA VB-02) the label an F key holds down (FX / SEL), + 1 */
static void vs_frel_all(void)                      /* (QA VB-02) out of SHOW: let go of what F keys hold */
{
    int i;
    for (i = 0; i < 6; i++)
        if (vs_fheld[i]) {
            vq_put(VQ_BTN, (uint8_t)(vs_fheld[i] - 1u), 0, 0);
            vs_fheld[i] = 0;
        }
}
static int vs_fkey(const vibe_event *e)            /* 1: taken */
{
    const vs_key *k = lnp_show ? VS_SHOW_K : VS_REH_K;
    int i = (int)e->id - VB_F1;
    if (i >= 0 && i <= 5 && !e->down && vs_fheld[i]) {   /* (QA VB-02) its release, whatever row shows now */
        vq_put(VQ_BTN, (uint8_t)(vs_fheld[i] - 1u), 0, 0);
        vs_fheld[i] = 0;
        vs_down = -1;
        return 1;
    }
    if (i >= 0 && i <= 5 && vt_q_on()) {           /* (2.5) a kit's question */
        return 1;                                  /* (no keys there: a controller's GLO comes as F1) */
    }
    if (i >= 0 && i <= 5 && vp_on()) {
        vp_key(i, e->down != 0);
        return 1;
    }
    if (i >= 0 && i <= 5 && (vw_ask_on() || vu_on())) {   /* (Port A) NOT SAVED, NEW, SEND TO, the DRUM track */
        vs_down = e->down ? (int8_t)i : (int8_t)-1;
        if (e->down)
            vw_ask_on() ? vw_key(i) : vu_key(i);
        return 1;
    }
    if (i >= 0 && i <= 5 && (vs_brw_on() || vn_on() || vo_on() || vk_on() || vl_on() || vg_on() || vd_on() || vr_on())) {
        int w = vd_on() || vr_on() ? 6 : vg_on() ? 5 : vl_on() ? 4 : vk_on() ? 3 : vo_on() ? 2 : vn_on() ? 1 : 0;
        vs_down = e->down ? (int8_t)i : (int8_t)-1;
        if (e->down)
            w == 6 ? vd_key(i) : w == 5 ? vg_key(i) : w == 4 ? vl_key(i) : w == 3 ? vk_key(i) : w == 2 ? vo_key(i) : w == 1 ? vn_key(i) : vs_brw_key(i);
        return 1;
    }
    if (!(vs_on() || vw_pick_on() || vw_list_on()) || i < 0 || i > 5)   /* (Port A: PICK, SETLIST keep SHOW's keys) */
        return 0;
    if (k[i].act == VA_PUNCH || k[i].act == VA_DROP) {
        if (!e->down)
            return 1;                              /* (its release: above) */
        vq_put(VQ_BTN, k[i].act == VA_PUNCH ? B_FX : B_SCL, 1, 0);
        vs_fheld[i] = (uint8_t)((k[i].act == VA_PUNCH ? B_FX : B_SCL) + 1u);
        vs_down = e->down ? (int8_t)i : (int8_t)-1;
        return 1;
    }
    if (e->down) {
        vs_down = (int8_t)i;
        vs_act(k[i].act);
    } else {
        vs_down = -1;
    }
    return 1;
}
static int vs_mode(void)                           /* which row of keys: 0 none (the FM-1's picture) */
{
    return vt_q_on() ? 40 + lnp_kq : vw_on() ? 20 + 2 * vw_ask_on() + (vw_list_on() != 0) + 4 * (lnp_show != 0) : vu_on() ? 30 + vu_drum_on() : vs_on() ? 1 + (lnp_show != 0) : vs_brw_on() ? 3 : vp_on() ? 4 : vn_on() ? 5 : vo_on() ? 6 : vk_on() ? 7 : vl_on() ? 8 + (cur_page()->graph == GR_LSONG) : vg_on() ? 10 + vg_index : vr_on() ? 14 : vd_on() ? drum_page == 1u ? 15 + (lnp_kin() ? 1 + (lnp_kin() == LNP_KP_MORE) : 0) : 12 + (drum_page != 0) : 0;
}
static const vs_key *vs_row(void)                  /* F1-F6 now: the 6 keys of the open page, NULL = none (v_io.c reads it) */
{
    int m = vs_mode();
    if (m >= 40)
        return vt_q_keys();
    if (m >= 20)                                   /* (Port A) */
        return m < 30 ? vw_keys() : vu_keys();
    return !m ? 0 : m >= 12 ? vd_keys() : m >= 10 ? vg_keys() : m >= 8 ? vl_keys() : m == 7 ? VK_K : m == 6 ? VO_K : m == 5 ? VN_K : m == 4 ? VP_K : m == 3 ? VS_BRW_K : m == 2 ? VS_SHOW_K : VS_REH_K;
}
static void vs_labels(void)                        /* the keys' captions for the host's panel, when the row changes */
{
    static int8_t last = -1;
    int m = vs_mode(), i;
    const vs_key *K;
    if (m == last)
        return;
    last = (int8_t)m;
    K = vs_row();
    for (i = 0; i < 6; i++)
        vibe_label(VB_F1 + i, K && K[i].cap ? K[i].cap : "");
}
#if LNP_VIEW_SOUNDS && LNP_V22                     /* (2.2, UX lectura-1m 15: read at 1 m) */
#define VS_SY 74                                   /* the preset's amber band, or the cards: y 74-130 */
#define VS_SH 56
#define VS_KY 150                                  /* the knobs right under it */
#define VS_BY 192                                  /* the banks before / after: y 192-218 */
#define VS_BH 26
#define VS_DY 224                                  /* the drums' strip: y 224-250 */
#define VS_DH 26
#elif LNP_VIEW_SOUNDS
#define VS_SY 114                                  /* the cards: y 114-182 */
#define VS_SH 68
#define VS_KY 224
#define VS_DY 186                                  /* the drums' strip: y 186-218 (32 px: a finger on a phone panel) */
#define VS_DH 32
#endif
#if LNP_VIEW_SOUNDS
static void vs_snd_touch(int x, int y);
#endif
#ifndef VS_KY
#define VS_KY 224
#endif
static int vs_touch(const vibe_event *e)           /* 1: taken by the native stage */
{
    int x = VIBE_TOUCH_X(e), y = VIBE_TOUCH_Y(e), i;
    if (vt_q_on()) {                               /* (2.5) a kit's question: nothing else answers */
        vs_down = -1;
        if (e->id == VIBE_TOUCH_DOWN)
            vt_q_touch(x, y);
        return 1;
    }
    if (y >= 282 && x >= 0 && x < 480 && vs_mode() && vs_dup(&vs_row()[x / 80])) {   /* (2.5: a key not drawn) */
        vs_down = -1;
        return 1;
    }
    if (vw_on() || vu_on()) {                      /* (Port A) PICK / SETLIST: SHOW's keys below (vs_on's) */
        if (e->id == VIBE_TOUCH_UP)
            vs_down = -1;
        else if (e->id == VIBE_TOUCH_DOWN && x < 40 && y < 36 && vu_on())
            vq_put(VQ_TAP, B_HOME, 80, 0);
        else if (e->id == VIBE_TOUCH_DOWN && (y < 282 || vw_ask_on() || vu_on()))
            vw_on() ? vw_touch(x, y) : vu_touch(x, y);
        if (vw_ask_on() || vu_on() || y < 282)
            return 1;
    }
    if (e->id == VIBE_TOUCH_DOWN && !vs_on() && (vp_on() || vs_brw_on() || vn_on() || vo_on() || vk_on() || vl_on() || vg_on() || vd_on() || vr_on())) {
        if (x < 40 && y < 36) {                    /* (the Display view, no keys: the pick, up a level, as Back) */
            vq_put(VQ_TAP, B_HOME, 80, 0);
            return 1;
        }
        if (!vp_on() && (!vd_on() || lnp_kin() == LNP_KP_MORE) && !vo_on() && !(vl_on() && (cur_page()->graph == GR_LSONG || cur_page()->graph == GR_TRK)) && !(vg_index && vg_on()) && x >= VS_CX[3] && y >= 220 && y < 280) {   /* (the value that says what SAVE does: SAVE) */
            vs_act(VA_SAVE);
            return 1;
        }
    }
    if (vp_on()) {
        if (e->id == VIBE_TOUCH_DOWN)
            vp_touch(x, y);
        return 1;
    }
    if (vs_brw_on() || vn_on() || vo_on() || vk_on() || vl_on() || vg_on() || vd_on() || vr_on()) {
        int w = vd_on() || vr_on() ? 6 : vg_on() ? 5 : vl_on() ? 4 : vk_on() ? 3 : vo_on() ? 2 : vn_on() ? 1 : 0;
        if (e->id == VIBE_TOUCH_UP)
            vs_down = -1;
        else if (e->id == VIBE_TOUCH_DOWN)
            w == 6 ? vd_touch(x, y) : w == 5 ? vg_touch(x, y) : w == 4 ? vl_touch(x, y) : w == 3 ? vk_touch(x, y) : w == 2 ? vo_touch(x, y) : w == 1 ? vn_touch(x, y) : (void)vs_brw_touch(x, y);
        return 1;
    }
    if (!vs_on() && !vw_pick_on() && !vw_list_on())
        return 0;
    if (e->id == VIBE_TOUCH_UP) {
        vs_down = -1;
        return 1;
    }
    if (e->id != VIBE_TOUCH_DOWN || vs_down >= 0)
        return 1;
    if (y >= 282) {
        const vs_key *k = lnp_show ? VS_SHOW_K : VS_REH_K;
        i = x / 80;
        if (i >= 0 && i < 6) {
            vs_down = (int8_t)i;
            vs_act(k[i].act);
        }
#if LNP_VIEW_SOUNDS
    } else if (y >= VS_SY && y < VS_DY + VS_DH) {
        vs_snd_touch(x, y);
#else
    } else if (y >= 126 && y < 216) {              /* a track's card: the track the keys play (ALGORITHM's) */
        for (i = 0; i < 4; i++)
            if (x >= VS_CX[i] && x < VS_CX[i] + 111) {   /* (QA VB-21: DR too, as DATA picks it) */
                if ((uint32_t)i == song.sel && !lnp_show)
                    vq_put(VQ_TAP, B_EDIT, 80, 0);  /* (UX Expert, Jim 2026-12-16) the track chosen: its sound's pages */
                else
                    track_select((uint32_t)i);
            }
#endif
    }
    return 1;
}

static void vs_header(void)
{
    char b[40];
    int x, at = lnp_at(lnp_cur, lnp_spos);
    uint32_t bt, n, i;
    vs_pick(6, 4, 0, 2);                           /* (level 0: the pick, unlit) */
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    x = 64 + vg_text(lnp_mute ? "MUTE" : lnp_drop ? "DROP" : lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD,
                     lnp_show || lnp_mute || lnp_drop ? VS_RE : VS_AM, VG_LEFT) + 12;
    str_cpy(b, VT("SONG ", "BANK "), sizeof b);
    if (at >= 0) {
        fmt_int(b + 5, at + 1);
        str_cpy(b + str_len(b), "/", 2);
        fmt_int(b + str_len(b), (int32_t)lnp_set.n);
    } else {
        str_cpy(b + 5, "--", 3);
    }
    x += vg_text(b, x, 10, VG_SMALL, VS_MID, VG_LEFT) + 14;
    str_cpy(b, N_NOTE[trk[0].p[P_ROOT] % 12], 4);
    str_cpy(b + str_len(b), " ", 2);
    str_cpy(b + str_len(b), N_SCALE[trk[0].p[P_SCALE] % NELEM(N_SCALE)], 6);
    str_cpy(b + str_len(b), "  ", 3);
    str_cpy(b + str_len(b), LNP_SIG[lnp_sig_now % LNP_NSIG], 5);
    x += vg_text(b, x, 10, VG_SMALL, VS_AM, VG_LEFT) + 10;
    bt = lnp_beat_now(&n);                         /* the beat: dots, the one now lit (the 1 wider) */
    for (i = 0; i < n && i < 8u; i++) {
        int w = i ? 6 : 10;
        vg_rect(x, 16, w, 6, i == bt ? (i ? VS_AM : VS_HI) : VS_SEP);
        x += w + 4;
    }
    fmt_int(b, (int32_t)bpm_div());
    i = (uint32_t)vg_text(b, 474, 4, VG_BIG, LNP_V22 ? 0xFFFFFF : VS_HI, VG_RIGHT);   /* (2.2, UX: white) */
    vg_text("BPM", 474 - (int)i - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - (int)i - 46, 14, 6, 10, VS_RE);   /* (REH: not saved, the zones' red mark) */
    vg_rect(0, 37, 480, 1, VS_SEP);
}

static void vs_band(void)                          /* the band: the part, or the next song; what waits, blinking */
{
    char nm[24], wn[24];
    int at = lnp_at(lnp_cur, lnp_spos);
    uint32_t col;
    if (lnp_cur == LNP_NONE)
        return;
    col = vs_565(LNP_SCOL[lnp_scn_col(lnp_scene)]);
    if (!lnp_parts_on) {
        if (at >= 0 && (uint32_t)at + 1u < lnp_set.n) {
            str_cpy(nm, "NEXT: ", sizeof nm);
            lnp_name(lnp_set.slot[at + 1], nm + 6);
        } else {
#if LNP_V21   /* (2.1, coordinator on QA V21-01: no NEXT, the way to the lists instead) */
            str_cpy(nm, vs_way(), sizeof nm);
#else
            str_cpy(nm, at >= 0 ? "END OF THE SET" : "", sizeof nm);
#endif   /* (QA VB-27: the state; LAST SONG is the
                                                    * message of a tap on SONG> there, in the bar) */
        }
    } else if (!lnp_scn_name(lnp_scene, nm)) {
        str_cpy(nm, "PART ", sizeof nm);
        fmt_int(nm + 5, (int32_t)lnp_scene + 1);
    }
    vg_rect(0, 40, 480, 26, col);
    if (lnp_qscn != LNP_NONE || lnp_end_s != LNP_S_NONE || lnp_cue != LNP_NONE) {
        int e = lnp_end_s != LNP_S_NONE, blink = (v_sn_ms / 400u) & 1u;
        uint32_t wc = e ? VS_RE : vs_565(LNP_SCOL[lnp_scn_col(lnp_qscn != LNP_NONE ? lnp_qscn : lnp_scene)]);
        if (e)
            str_cpy(wn, "> END", sizeof wn);
        else if (lnp_cue != LNP_NONE)
            str_cpy(wn, "> ", sizeof wn), lnp_name(lnp_cue, wn + 2);
        else if (str_cpy(wn, "> ", sizeof wn), !lnp_scn_name(lnp_qscn, wn + 2))
            str_cpy(wn + 2, "PART ", 6), fmt_int(wn + 7, (int32_t)lnp_qscn + 1);
        vg_text(nm, 120, 45, VG_BOLD, 0x000000, VG_CENTER);
        vg_rect(240, 40, 240, 26, blink ? wc : 0x000000);
        vg_text(wn, 360, 45, VG_BOLD, blink ? 0x000000 : VS_HI, VG_CENTER);
    } else {
        vg_text(nm, 240, 45, VG_BOLD, 0x000000, VG_CENTER);
    }
}

static void vs_tracks(void)
{
    char nm[14];
    uint32_t i;
    for (i = 0; i < NTRK && i < 4u; i++) {
        const track_t *t = &trk[i];
        const engine_t *e = ENGINES[t->eng_req % NENGINES];
        int x = VS_CX[i], sel = i == song.sel, mute = t->p[P_MUTE] != 0;
        int32_t lv = *v_lvl(i);
        uint32_t c = mute ? VS_SEP : VS_TCOL[i], w;
        if (sel)
            vg_rect(x, 126, 111, 88, vg_mix(0x000000, c, 0.16f)), vg_frame(x, 126, 111, 88, 1, c);
        vg_rect(x + 6, 132, 20, 16, c);
        vg_text(i == TRK_DRUM ? "DR" : i == 0 ? "T1" : i == 1 ? "T2" : "T3", x + 16, 132, VG_BOLD, 0x000000, VG_CENTER);
        str_cpy(nm, i == TRK_DRUM ? "KIT" : e->name, sizeof nm);
        vg_text(nm, x + 30, 132, VG_SMALL, VS_DIM, VG_LEFT);
        if (i == TRK_DRUM)                         /* (the drums: the kit's name, drums.c) */
            str_cpy(nm, lnp_kit_nm((uint32_t)clamp(t->p[P_E0], 0, DRUM_KITS - 1)), sizeof nm);
        else
            trk_short_name(i, nm);
        while (str_len(nm) > 1u && vg_text_width(nm, VG_MED) > 100)
            nm[str_len(nm) - 1u] = 0;
        vg_text(nm, x + 6, 155, VG_MED, mute ? VS_DIM : sel ? VS_HI : c, VG_LEFT);
        w = (uint32_t)(lv < 0 ? 0 : lv > 127 ? 127 : lv) * 98u / 127u;
        vg_rect(x + 6, 182, 98, 6, VS_SEP);
        vg_rect(x + 6, 182, (int)w, 6, c);
        vg_text(mute ? "MUTE" : "LEVEL", x + 6, 194, VG_SMALL, mute ? VS_RE : VS_DIM, VG_LEFT);
        {                                          /* (QA VB-19) the level as SOUNDS and the pages say it (dB) */
            const char *un = 0;
            param_format(i == TRK_DRUM ? &GP[G_DRLVL] : &TP[P_LEVEL], lv, nm, &un);
            if (un && *un && str_len(nm) + str_len(un) + 1u < sizeof nm)
                str_cpy(nm + str_len(nm), un, sizeof nm - str_len(nm));
        }
        vg_text(nm, x + 104, 194, VG_SMALL, VS_MID, VG_RIGHT);
    }
}

#if LNP_VIEW_SOUNDS
/* ---- (2.0, Jim 2026-12-17: no T1 / T2 / T3; design SEB3rtFZFG35iDq4H9ZyFL, VIBE alternative A) the song's sounds: a row
 * of 4 cards (number, engine, name, "▶" still ringing, "+ LAYER"), the chosen one lit; the drums apart, a strip of their
 * own (groove, kit, MUTED). SELECT (B, ◀ ▶) walks the list, DATA the tempo (the core's roles); a card's touch plays that
 * sound, the chosen one's opens its pages (rehearsal); the strip's opens the drums (rehearsal), mutes them (SHOW) ---- */
static lnp_vsounds_t vs_v;                         /* (read in the draw and in a touch: both under the core's lock) */
static uint8_t vs_first;                           /* the row's first card: it moves only when the chosen one leaves
                                                    * the 4 in view, so a touch never slides the row under the finger
                                                    * (the core's first keeps the choice on the 2nd card: not here) */
static void vs_read(void)
{
    lnp_view_sounds(&vs_v);
    if (vs_v.sel != 0xFFu && vs_v.sel < vs_first)
        vs_first = vs_v.sel;
    else if (vs_v.sel != 0xFFu && vs_v.sel >= vs_first + 4u)
        vs_first = (uint8_t)(vs_v.sel - 3u);
    if (vs_first + 4u > vs_v.n)
        vs_first = (uint8_t)(vs_v.n > 4u ? vs_v.n - 4u : 0u);
    vs_v.first = vs_first;
}
static void vs_nm12(uint32_t place, char *nm)      /* (2.0.1) the big view's names: 12 letters, as the FM-1's */
{
    char eng[10];
    lnp_lbl_n = 12;
    if (!lnp_place_info(place, nm, eng))
        nm[0] = 0;
    lnp_lbl_n = 8;
    (void)VR(nm);
}
static int vs_big(void) { return vs_v.sel != 0xFFu && vs_v.sel < vs_v.n && !lnp_snd_listing(); }
static void vs_sounds(void)
{
    char b[24];
    uint32_t i, k;
    vs_read();
    if (!vs_v.n) {
        vg_frame(10, VS_SY, 460, VS_SH, 1, VS_SEP);
        vg_text(lnp_cur == LNP_NONE ? VT("NO SONG", "NO BANK") : VT("NO SOUNDS IN THIS SONG: SOUNDS (F2) ADDS ONE", "NO PRESETS IN THIS BANK: ENTER, PRESETS"), 240, VS_SY + 26,
                VG_BOLD, VS_DIM, VG_CENTER);
    }
    if (vs_big()) {                                /* (2.0.1, Jim 2026-12-18, Core 2d51d0f) playing: the chosen sound
                                                    * big; the four cards only while SELECT searches (lnp_snd_listing) */
        const lnp_vsnd_t *s = &vs_v.s[vs_v.sel];
#if LNP_V22                                        /* (2.2, UX lectura-1m 15) the preset in black on an amber band, 32 px;
                                                    * under it, small and dim: the one before, the engine, the one after */
        {
            const lnp_vsnd_t *pv = vs_v.sel ? &vs_v.s[vs_v.sel - 1u] : 0, *nx = vs_v.sel + 1u < vs_v.n ? &vs_v.s[vs_v.sel + 1u] : 0;
            int f = VG_BIG | VG_X2;
            char nm[16];
            vg_rect(6, VS_SY, 468, VS_SH, VS_AM);
            vs_nm12(s->place, b);
            if (vg_text_width(b, f) > 456)
                f = VG_BIG;
            while (str_len(b) > 1u && vg_text_width(b, f) > 456)
                b[str_len(b) - 1u] = 0;
            vg_text(b, 240, f == VG_BIG ? VS_SY + 14 : VS_SY + 4, f, 0x000000, VG_CENTER);
            if (s->ring)
                vg_text("\xE2\x96\xB6", 466, VS_SY + 4, VG_SMALL, 0x000000, VG_RIGHT);
            if (pv) {
                vs_nm12(pv->place, nm);
                str_cpy(b, "< ", sizeof b), str_cpy(b + 2, nm, sizeof b - 2);
                vg_text(b, 10, VS_SY + VS_SH + 3, VG_SMALL, VS_DIM, VG_LEFT);
            }
            if (nx) {
                vs_nm12(nx->place, nm);
                str_cpy(b, nm, sizeof b), str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
                vg_text(b, 470, VS_SY + VS_SH + 3, VG_SMALL, VS_DIM, VG_RIGHT);
            }
            if (s->layer != 0xFFu) {
                uint32_t j;
                str_cpy(b, "+ LAYER", sizeof b);
                for (j = 0; j < vs_v.n; j++)
                    if (vs_v.s[j].place == s->layer)
                        vs_nm12(vs_v.s[j].place, nm), str_cpy(b + 7, " ", 2), str_cpy(b + 8, nm, sizeof b - 8);
                vg_text(b, 240, VS_SY + VS_SH + 3, VG_SMALL, 0xAA78DC, VG_CENTER);
            } else {
                vg_text(s->kind == 2 ? "USER" : s->eng, 240, VS_SY + VS_SH + 3, VG_SMALL, VS_DIM, VG_CENTER);
            }
        }
        if (0) {
#else
        {
#endif
        vg_rect(10, VS_SY, 460, VS_SH, vg_mix(0x000000, VS_AM, 0.18f));
        vg_frame(10, VS_SY, 460, VS_SH, 2, VS_AM);
        /* (coordinator, QA VBF-SCR-16, D2: one count on STAGE, the place's SOUND k/16 beside the song; no "n / N") */
        vg_text(s->kind == 2 ? "USER" : s->eng, 462, VS_SY + 4, VG_SMALL, VS_MID, VG_RIGHT);
        if (s->ring)
            vg_text("\xE2\x96\xB6 RINGING", 240, VS_SY + 4, VG_SMALL, VS_GR, VG_CENTER);
        vs_nm12(s->place, b);
        while (str_len(b) > 1u && vg_text_width(b, VG_BIG) > 400)
            b[str_len(b) - 1u] = 0;
        vg_text(b, 240, VS_SY + 17, VG_BIG, VS_AM, VG_CENTER);
        for (k = 0; k < 3u; k++) {                 /* the one before, the LAYER, the one after */
            const lnp_vsnd_t *o = 0;
            uint32_t j;
            if (k == 0u && vs_v.sel)
                o = &vs_v.s[vs_v.sel - 1u];
            else if (k == 2u && vs_v.sel + 1u < vs_v.n)
                o = &vs_v.s[vs_v.sel + 1u];
            else if (k == 1u && s->layer != 0xFFu)
                for (j = 0; j < vs_v.n; j++)
                    if (vs_v.s[j].place == s->layer)
                        o = &vs_v.s[j];
            if (!o)
                continue;
            {
                char nm[16];
                uint32_t L = 0;
                vs_nm12(o->place, nm);
                do {
                    if (L)
                        nm[str_len(nm) - 1u] = 0;
                    L = 1;
                    str_cpy(b, k == 0u ? "< " : k == 1u ? "+ LAYER " : "", sizeof b);
                    str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
                    if (k == 2u)
                        str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
                } while (str_len(nm) > 1u && vg_text_width(b, VG_SMALL) > (k == 1u ? 150 : 140));
            }
            vg_text(b, k == 0u ? 18 : k == 1u ? 240 : 462, VS_SY + 50, VG_SMALL, k == 1u ? 0xAA78DC : VS_DIM,
                    k == 0u ? VG_LEFT : k == 1u ? VG_CENTER : VG_RIGHT);
        }
        }                                          /* (2.2: the old big view's, off) */
    }
    for (k = 0; k < 4u && vs_v.first + k < vs_v.n && !vs_big(); k++) {
        const lnp_vsnd_t *s = &vs_v.s[vs_v.first + k];
        int x = VS_CX[k], sel = vs_v.first + k == vs_v.sel;
        uint32_t c = sel ? VS_AM : VS_MID;
        if (sel)
            vg_rect(x, VS_SY, 111, VS_SH, vg_mix(0x000000, VS_AM, 0.18f));
        vg_frame(x, VS_SY, 111, VS_SH, sel ? 2 : 1, c);
        fmt_int(b, (int32_t)s->place + 1);
        vg_rect(x + 5, VS_SY + 5, 22, 17, sel ? VS_AM : VS_SEP);
        vg_text(b, x + 16, VS_SY + 6, VG_BOLD, sel ? 0x000000 : VS_HI, VG_CENTER);
        vg_text(s->kind == 2 ? "USER" : s->eng, x + 32, VS_SY + 7, VG_SMALL, VS_DIM, VG_LEFT);
        {                                          /* (UX 2.1: the whole name, as elsewhere; narrower letters if needed) */
            int f = VG_MED;
            vs_nm12(s->place, b);
            if (!b[0])
                str_cpy(b, s->nm, sizeof b);
            if (LNP_V22 && sel && vg_text_width(b, VG_BIG) <= 101)
                f = VG_BIG;                        /* (2.2, UX: the marked card at 16 px) */
            else if (vg_text_width(b, VG_MED) > 101)
                f = VG_SMALL;
            while (str_len(b) > 1u && vg_text_width(b, f) > 101)
                b[str_len(b) - 1u] = 0;
            vg_text(b, x + 5, VS_SY + (f == VG_BIG ? (LNP_V22 ? 21 : 24) : f == VG_MED ? 26 : 29), f, sel ? VS_HI : VS_AM, VG_LEFT);
        }
        if (s->ring)                               /* still ringing on its own (LATCH, held, its arp) */
            vg_text("\xE2\x96\xB6 RINGING", x + 5, VS_SY + VS_SH - 16, VG_SMALL, VS_GR, VG_LEFT);
        else if (s->layer != 0xFFu)
            vg_text("+ LAYER", x + 5, VS_SY + VS_SH - 16, VG_SMALL, 0xAA78DC, VG_LEFT);
    }
    if (vs_v.first && !vs_big())                   /* more to the left / right: ◀ ▶ (B) scroll */
        vg_text("\xE2\x97\x80", 2, VS_SY + 26, VG_BOLD, VS_AM, VG_LEFT);
    if (vs_v.first + 4u < vs_v.n && !vs_big())
        vg_text("\xE2\x96\xB6", 478, VS_SY + 26, VG_BOLD, VS_AM, VG_RIGHT);
    i = vs_v.sel != 0xFFu ? vs_v.s[vs_v.sel].place + 1u : 0u;   /* (coordinator D2: always the place's number, as the
                                                    * cards and SOUNDS: SOUND 4/16) */
    fmt_int(b, (int32_t)i);
    str_cpy(b + str_len(b), "/16", sizeof b - str_len(b));
#if LNP_V22                                        /* (2.2, UX: PRESET k/16 small, right of the bank's name) */
    vg_text(b, 470, 50, VG_BOLD, VS_HI, VG_RIGHT);
    vg_text("PRESET", 470 - vg_text_width(b, VG_BOLD) - 6, 50, VG_SMALL, VS_DIM, VG_RIGHT);
#else
    vg_text(VT("SOUND", "PRESET"), 470 - vg_text_width(b, VG_BIG) - 6, 82, VG_SMALL, VS_DIM, VG_RIGHT);
    vg_text(b, 470, 72, VG_BIG, VS_HI, VG_RIGHT);
#endif
    {                                              /* the drums: their own strip, never a sound of the list */
        int off = !lnp_drum_ix() && vs_v.muted, dim = vs_v.muted;   /* (2.5: OFF says so, and never MUTED too; turned on in
                                                    * Show by SEQ they sound: KEYS, the core's name) */
        uint32_t dc = dim ? VS_DIM : VS_RE;
        vg_rect(10, VS_DY, 460, VS_DH, vg_mix(0x000000, dc, dim ? 0.06f : 0.16f));
        vg_frame(10, VS_DY, 460, VS_DH, 1, dc);
        vg_text(off ? "DRUMS OFF" : "DRUMS", 18, VS_DY + VS_DH / 2 - 8, VG_BOLD, dc, VG_LEFT);
        if (!off) {
            str_cpy(b, !vs_v.groove[0] ? "NO GROOVE" : vs_v.groove, sizeof b);
            vg_text(b, 90, VS_DY + VS_DH / 2 - 8, VG_BOLD, vs_v.muted ? VS_DIM : VS_HI, VG_LEFT);
        }
        vg_text(vs_v.kitnm, 250, VS_DY + VS_DH / 2 - 7, VG_SMALL, VS_MID, VG_LEFT);
        if (vs_v.muted && !off)
            vg_text("MUTED", 462, VS_DY + VS_DH / 2 - 8, VG_BOLD, VS_RE, VG_RIGHT);
        else {
            vg_rect(392, VS_DY + VS_DH / 2 - 3, 70, 6, VS_SEP);
            vg_rect(392, VS_DY + VS_DH / 2 - 3, (int)((uint32_t)vs_v.level * 70u / 127u), 6, dc);
        }
    }
}
static void vs_snd_touch(int x, int y)             /* a DOWN in the cards or the strip (rehearsal and SHOW) */
{
    uint32_t k;
#if LNP_V22
    if (y >= VS_BY && y < VS_BY + VS_BH) {         /* (2.2) the bank before / after: <BANK / BANK> */
        vs_act(x < 240 ? VA_PREV : VA_NEXT);
        return;
    }
#endif
    if (y >= VS_DY && y < VS_DY + VS_DH) {
        if (lnp_show)
            lnp_drums_mute_toggle();
        else
            lnp_drums_open(0);
        return;
    }
    if (y < VS_SY || y >= VS_SY + VS_SH)
        return;
    vs_read();
    if (vs_big()) {                                /* (2.0.1) the big one: its sides the one before / after, the middle
                                                    * EDIT as the chosen card was */
        if (x < 130 && vs_v.sel)
            lnp_play_place(vs_v.s[vs_v.sel - 1u].place);
        else if (x >= 350 && vs_v.sel + 1u < vs_v.n)
            lnp_play_place(vs_v.s[vs_v.sel + 1u].place);
        else if (x >= 130 && x < 350 && !lnp_show)
            vq_put(VQ_TAP, B_EDIT, 80, 0);
        return;
    }
    for (k = 0; k < 4u && vs_v.first + k < vs_v.n; k++)
        if (x >= VS_CX[k] && x < VS_CX[k] + 111) {
            if (vs_v.first + k == vs_v.sel && !lnp_show)
                vq_put(VQ_TAP, B_EDIT, 80, 0);      /* the chosen one again: its sound's pages, as before */
            else
                lnp_play_place(vs_v.s[vs_v.first + k].place);
        }
}
#endif

static void vs_knobs(int ky)                       /* the STAGE knobs: FILTER from the middle, SPACE, DUST, PUNCH */
{
    static const char *const KN[4] = {"FILTER", "SPACE", "DUST", "PUNCH"};
    char b[16];
    int32_t v[3];
    int c;
    v[0] = song.g[G_FILT], v[1] = fx_space, v[2] = song.g[G_DUST];
#if !LNP_V22
    vg_rect(0, 220, 480, 1, VS_SEP);
#endif
    for (c = 0; c < 4; c++) {
        int x = VS_CX[c];
        uint32_t col = VS_TCOL[c];
        vg_text(KN[c], x + 4, ky, VG_BOLD, c == 3 && lnp_pon ? VS_RE : col, VG_LEFT);
        if (c < 3) {
            fmt_int(b, v[c]);
            vg_text(b, x + 4, ky + 14, VG_BIG, VS_HI, VG_LEFT);
            vg_rect(x + 62, ky + 26, 46, 5, VS_SEP);
            if (c == 0) {
                int w = (int)(v[0] * 23 / 64);
                vg_rect(w < 0 ? x + 85 + w : x + 85, ky + 26, w < 0 ? -w : w, 5, col);
                vg_rect(x + 85, ky + 24, 1, 9, VS_DIM);
            } else {
                vg_rect(x + 62, ky + 26, (int)(v[c] * 46 / 127), 5, col);
            }
        } else {
            str_cpy(b, PUNCH_NAME[lnp_pfx % PUNCH_NFX], sizeof b);
            vg_text(b, x + 4, ky + 14, VG_BIG, lnp_pon ? VS_RE : VS_HI, VG_LEFT);
        }
        if (c < 3)
            vg_rect(x + 114, ky, LNP_V22 ? 1 : 1, LNP_V22 ? 38 : 52, VS_SEP);
    }
}

static void vs_keys(void)
{
    const vs_key *k = lnp_show ? VS_SHOW_K : VS_REH_K;
    int i;
    vg_rect(0, 280, 480, 1, VS_SEP);
    for (i = 0; i < 6; i++) {
        int a = i * 80, on = vs_down == i, red = 0;
        const char *sub = k[i].sub;
        if (!k[i].cap || vs_dup(&k[i]))
            continue;
        switch (k[i].act) {
        case VA_PUNCH: on |= lnp_pon != 0; red = on; break;
        case VA_DROP: on |= lnp_drop != 0; red = on; break;
        case VA_LATCH: on |= lnp_latch != 0; sub = lnp_latch ? "ON" : 0; break;
        case VA_PADS: sub = VS_PADM[lnp_smk_play % LNP_PADS_N]; break;
        default: break;
        }
        vg_rect(a + 2, 284, 76, 34, on ? (red ? VS_RE : VS_AM) : VS_BG2);
#if LNP_V22
        if (on && lnp_show && (k[i].act == VA_PUNCH || k[i].act == VA_DROP || k[i].act == VA_LATCH) &&
            vg_text_width(k[i].cap, VG_BIG) <= 74) {   /* (2.2, UX: a state lit, read from 1 m) */
            vg_text(k[i].cap, a + 40, 288, VG_BIG, 0x000000, VG_CENTER);
            continue;
        }
#endif
        if (!on)
            vg_frame(a + 2, 284, 76, 34, 1, red ? VS_RE : k[i].act == VA_SAVE ? VS_HI : VS_MID);
        if (sub) {
            const char *cap = k[i].cap;
            if (k[i].act == VA_SNDS)               /* (i18n: two lines that read as one, in the language's order) */
                cap = LGC("KEY1", "BANK"), sub = LGC("KEY2", "PRESETS");
            vg_text(cap, a + 40, 285, VG_BOLD, on ? 0x000000 : red ? VS_RE : VS_HI, VG_CENTER);
            vg_text(sub, a + 40, 301, VG_SMALL, on ? 0x000000 : k[i].act == VA_SNDS ? VS_HI : VS_DIM, VG_CENTER);   /* (UX V21-02: ALL / PRESETS, both lit) */
        } else {
            vg_text(k[i].cap, a + 40, 293, VG_BOLD, on ? 0x000000 : VS_HI, VG_CENTER);
        }
    }
}

static int vs_huge_ok(const char *t)              /* VG_HUGE: digits, capitals, space and . , : ; - + / % # only */
{
    for (; *t; t++)
        if (!((*t >= 'A' && *t <= 'Z') || (*t >= '0' && *t <= '9') || *t == ' ' || *t == '.' || *t == ',' || *t == ':' ||
              *t == ';' || *t == '-' || *t == '+' || *t == '/' || *t == '%' || *t == '#'))
            return 0;
    return 1;
}
static void vs_name(char *nm)                      /* the song's name: VG_HUGE, else VG_BIG; cut with "..." */
{
    uint32_t c = lnp_cur != LNP_NONE ? VS_HI : VS_DIM;
    if (vs_huge_ok(nm) && vg_text_width(nm, VG_HUGE) <= 470) {
        vg_text(nm, 240, 66, VG_HUGE, c, VG_CENTER);
        return;
    }
    if (vg_text_width(nm, VG_BIG) > 470) {
        uint32_t n = str_len(nm);
        while (n > 1u && (nm[n] = 0, str_cpy(nm + n, "...", 4), vg_text_width(nm, VG_BIG) > 470))
            nm[--n] = 0;
    }
    vg_text(nm, 240, 84, VG_BIG, c, VG_CENTER);
}
static int vs_msg_ok(void)                         /* (UX Expert c) no FM-1 hint or tip: their button names are not the VIBE's */
{
    uint32_t i;
    if (str_eq(ui.msg, LNP_HINT_ALLP) || str_eq(ui.msg, "SHOW") || str_eq(ui.msg, "REHEARSAL"))   /* (the header says it) */
        return 0;
    for (i = 0; i < LNP_NTIP; i++)
        if (str_eq(ui.msg, LNP_TIPS[i]))
            return 0;
    return 1;
}
static void v_nth(uint32_t k, uint32_t n)          /* "2/4" right of the tabs */
{
    char b[8];
    if (n < 2u)
        return;
    fmt_int(b, (int32_t)k + 1);
    str_cpy(b + str_len(b), "/", 2);
    fmt_int(b + str_len(b), (int32_t)n);
    vg_text(b, 470, 46, VG_BOLD, VS_MID, VG_RIGHT);
}
static uint8_t vs_vol;                             /* the message is one of these: no white bar for it */
static int vs_vol_msg(int draw, int y)             /* "PRESET VOL 80%", "DRUMS VOL 77%" (livenperf.c v_left), large at y */
{
    char b[12];
    uint32_t n = str_len(ui.msg);
    int v = 0, dr = !memcmp(ui.msg, "DRUMS VOL ", 10);
    const char *q;
    if (!ui.msg_t || (!dr && memcmp(ui.msg, "PRESET VOL ", 11)) || ui.msg[n - 1u] != '%')
        return 0;
    if (!draw)
        return 1;
    for (q = ui.msg + (dr ? 10 : 11); *q >= '0' && *q <= '9'; q++)
        v = v * 10 + *q - '0';
    fmt_int(b, v);
    str_cpy(b + str_len(b), "%", 2);
    vg_rect(0, y, 480, 64, 0xFFFFFF);
    vg_text(dr ? "DRUMS VOL" : "PRESET VOL", 12, y + 12, VG_BIG, 0x000000, VG_LEFT);
    vg_text(b, 468, y + 1, VG_BIG | VG_X2, 0x000000, VG_RIGHT);
    vg_rect(12, y + 50, 456, 10, 0xC0C0C0);
    vg_rect(12, y + 50, v * 456 / 100, 10, 0x000000);
    {                                              /* (2.7) SHOW gives it back at its end: where it is saved, a red mark */
        int32_t sv;
        if (lnp_show && lnp_vol_get((uint32_t)dr, &sv) >= 0)
            vg_rect(11 + sv * 456 / 127, y + 47, 3, 16, VS_RE);
    }
    return 1;
}
#if LNP_V22
static void vs_banks(void)                         /* (2.2, UX lectura-1m 15) the bank before / after in their colours */
{
    int at = lnp_cur != LNP_NONE ? lnp_at(lnp_cur, lnp_spos) : -1, side;
    for (side = 0; side < 2; side++) {
        int x = side ? 242 : 6, k = at < 0 ? -1 : side ? (at + 1 < (int)lnp_set.n ? (int)lnp_set.slot[at + 1] : -1)
                                                         : (at > 0 ? (int)lnp_set.slot[at - 1] : -1);
        char nm[24], b[28];
        if (k < 0) {
            vg_frame(x, VS_BY, 232, VS_BH, 1, VS_SEP);
            if (at >= 0)
                vg_text(side ? "LAST BANK" : "FIRST BANK", x + 116, VS_BY + 5, VG_BOLD, VS_DIM, VG_CENTER);
            continue;
        }
        vg_rect(x, VS_BY, 232, VS_BH, vs_565(LNP_SCOL[lnp_song_col((uint32_t)k)]));
        lnp_name((uint32_t)k, nm);
        do {
            str_cpy(b, side ? "" : "< ", sizeof b);
            str_cpy(b + str_len(b), nm, sizeof b - str_len(b));
            if (side)
                str_cpy(b + str_len(b), " >", sizeof b - str_len(b));
            if (vg_text_width(b, VG_BIG) <= 224 || str_len(nm) <= 1u)
                break;
            nm[str_len(nm) - 1u] = 0;
        } while (1);
        vg_text(b, x + 116, VS_BY + 1, VG_BIG, 0x000000, VG_CENTER);
    }
}
static void vs_help_line(void)                     /* (2.2) the band's hint, small over the keys; what waits, blinking */
{
    char b[24];
    if (ui.msg_t && !vs_vol && vs_msg_ok())        /* (a message's white bar is over it) */
        return;
    vs_padm(260);
    if (lnp_cue != LNP_NONE) {
        str_cpy(b, "> ", sizeof b), lnp_name(lnp_cue, b + 2);
        if ((v_sn_ms / 400u) & 1u)
            vg_text(b, 240, 260, VG_BOLD, VS_AM, VG_CENTER);
        return;
    }
    if (lnp_red_what()) {                          /* (2.5.1, UX's rule of the red mark: what to do about it, whole) */
        vg_text(lnp_dirty() == 2 ? "PRESET: ENTER, HOLD DATA PUSH" : "NOT SAVED: HOLD DATA PUSH", v_lk() ? 10 : 240, 260,
                VG_SMALL, VS_RE, v_lk() ? VG_LEFT : VG_CENTER);
        return;
    }
    if (v_lk())                                    /* (the pads' mode at its right) */
        vg_text(vs_way(), 10, 260, VG_SMALL, VS_DIM, VG_LEFT);
    else if (lnp_show)
        vg_text(vs_way(), 470, 260, VG_SMALL, VS_DIM, VG_RIGHT);
    else
        vg_text(vs_way(), 240, 260, VG_SMALL, VS_DIM, VG_CENTER);
}
#endif
static void vs_draw(void)
{
    char nm[24];
    uint32_t ring = v_home_held();
    vs_header();
#if LNP_V21
    v_list_msg();
#endif
#if !LNP_V22
    vs_band();
#endif
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, VT("NO SONG", "NO BANK"), sizeof nm);
#if LNP_VIEW_SOUNDS && LNP_V22
    {                                              /* (2.2, UX: the bank's name ~24 px in its colour) */
        uint32_t n = str_len(nm);
        int f = VG_MED | VG_X2;
        while (n > 1u && vg_text_width(nm, f) > 330)
            nm[--n] = 0;
        vg_text(nm, 10, 40, f, lnp_cur != LNP_NONE ? vs_565(LNP_SCOL[lnp_song_col(lnp_cur)]) : VS_DIM, VG_LEFT);
    }
    vs_sounds();
    if (lnp_show) {                                /* (2.7, UX's show-volumen) the preset's volume while it is not the saved */
        int32_t sv, v = lnp_vol_get(0, &sv);       /* one; the drums' has its bar in their strip */
        if (v >= 0 && v != sv) {
            str_cpy(nm, "VOL ", sizeof nm);
            fmt_int(nm + 4, v * 100 / 127);
            str_cpy(nm + str_len(nm), "%", 2);
            vg_text(nm, 384, 46, VG_BOLD, VS_AM, VG_RIGHT);
        }
    }
    vs_banks();
    vs_help_line();
#elif LNP_VIEW_SOUNDS
    {                                              /* (2.0) the song's name smaller, left: SOUND k/n at its right */
        uint32_t n = str_len(nm);
        while (n > 1u && vg_text_width(nm, VG_BIG) > 340)
            nm[--n] = 0;
        vg_text(nm, 10, 72, VG_BIG, lnp_cur != LNP_NONE ? VS_HI : VS_DIM, VG_LEFT);
    }
    vs_sounds();
#else
    vs_name(nm);
    vs_tracks();
#endif
    vs_knobs(VS_KY);
    vs_keys();
    if (ui.msg_t && !vs_vol && vs_msg_ok()) {          /* a message: the white bar (zones: the momentary's place) */
        vg_rect(0, LNP_V22 ? 257 : 263, 480, LNP_V22 ? 21 : 17, 0xFFFFFF);
        vg_text(ui.msg, 240, LNP_V22 ? 259 : 263, VG_BOLD, 0x000000, VG_CENTER);
    }
    if (ring)                                      /* HOME held (a pedal, a key): the 3 s to the other mode */
        vg_rect(0, 278, (int)(ring * 480u / 1000u), 3, lnp_show ? VS_AM : VS_RE);
}

/* ---- BROWSE (UX Expert's n-browse, approved by Jim 2026-12-16): the library as rows; KNOB 1-4 as on the unit; the tabs
 * and the rows answer a touch; F1 HOME, F2 FAV, F3 PUT ON, F6 SAVE (KNOB 4's action). Its questions (PUT ON, SEND TO,
 * NAME, NEW) stay the FM-1's picture ---- */
static int vs_brw_on(void)
{
    return !lnp_stage && !(lnp_gd && !lnp_show) && !ui.home && !ui.menu && cur_page()->graph == GR_BROWSE &&
           !on_drum_page() && !lnp_urn_on() && !lnp_usub_on() && !lnp_lconf && !lnp_pon_on();
}
static uint32_t vs_tsid(uint32_t t)                /* as lnp_btsid, for track t */
{
    uint32_t i, u = user_of(&trk[t]), s = LNP_BNONE;
    if (is_drum(&trk[t]))
        return s;
    if (u < UP_SLOTS)
        return 0x8000u | u;
    for (i = 0; i < bank_n; i++)
        if (BANK[bank_list[i]].e == trk[t].eng_req && bank_pi[bank_list[i]] == trk[t].preset)
            s = i;
    return s;
}
#if LNP_V21
static uint32_t vs_psid(uint32_t n)                /* (2.1, UX: "IN BANK n") place n's preset as BROWSE's rows name it */
{
    const lnp_snd_t *d;
    uint32_t su, e, p, i;
    if (lnp_cur == LNP_NONE || !lnp_place_ok(n) || lnp_place_gone(n))
        return LNP_BNONE;
    d = &lnp_song(lnp_cur)->snd[n];
    su = lnp_su(d);
    if (su)
        return su <= UP_SLOTS ? 0x8000u | (su - 1u) : LNP_BNONE;
    e = d->engine, p = d->preset;
    lnp_fac_live(&e, &p);
    for (i = 0; i < bank_n; i++)
        if (BANK[bank_list[i]].e == e && bank_pi[bank_list[i]] == p)
            return i;
    return LNP_BNONE;
}
#endif
#define VS_ROWS 6u
#if LNP_V21
static const uint32_t *vs_ps;
#endif
static uint16_t vs_rowv[VS_ROWS];                  /* the rows drawn (their places), for a touch */
static uint32_t vs_rown;
static void vs_brw_rows(void)
{
    uint32_t r, m, v, i, first, row, ts[3];
    lnp_bprep();
    m = lnp_bcount(&r);
    vs_rown = 0;
    if (lnp_bsel >= LNP_BN || !lnp_bok(lnp_bsel)) {
        vg_text(lnp_btype == 1u && !lnp_bnf ? "NO FAVOURITES YET" : VT("NO SOUND OF THESE", "NO PRESET OF THESE"), 240, 130, VG_MED, VS_DIM, VG_CENTER);
        return;
    }
    for (i = 0; i < 3u; i++)
        ts[i] = vs_tsid(i);
#if LNP_V21
    {
        static uint32_t ps[LNP_SNDS];
        for (i = 0; i < LNP_SNDS; i++)
            ps[i] = vs_psid(i);
        vs_ps = ps;
    }
#endif
    first = r > 2u ? r - 2u : 0u;
    if (m > VS_ROWS && first > m - VS_ROWS)
        first = m - VS_ROWS;
    for (v = lnp_bsel, i = r; i > first; i--)
        v = lnp_bnext((int32_t)v, -1);
    for (row = 0; row < VS_ROWS && v < LNP_BN; row++, v = lnp_bnext((int32_t)v, 1)) {
        int y = 72 + (int)row * 24;
        uint32_t s = lnp_bsid(v), sel = v == lnp_bsel, b, own = (s & 0x8000u) && s != LNP_BNONE, fv = v < LNP_BO, x = 448;
        char tag[6], nm[16], org[8];
        uint32_t c, c2;
        vs_rowv[vs_rown++] = (uint16_t)v;
        if (sel)
            vg_rect(0, y, 480, 23, VS_AM);
        if (!v) {
            vg_text(lnp_bnew ? VT("+ NEW SOUND, EDITED", "+ NEW PRESET, EDITED") : VT("+ NEW SOUND", "+ NEW PRESET"), 240, y + 4, VG_BOLD, sel ? 0x000000 : VS_HI, VG_CENTER);
            continue;
        }
        if (own) {
            up_name(s & 0x7FFFu, nm);
            str_cpy(tag, lnp_u_kind(up_kind(s & 0x7FFFu)), sizeof tag);
            up_slot_label(org, s & 0x7FFFu);
        } else {
            b = bank_list[s % NBANK];
            str_cpy(nm, ENGINES[BANK[b].e]->presets[bank_pi[b]].name, 13);
            str_cpy(tag, BANK_KIND[BANK[b].kind], sizeof tag);
            str_cpy(org, "FACTORY", sizeof org);
        }
        for (i = 0; !fv && i < lnp_bnf; i++)
            fv = lnp_bfb[i] == s;
        c = sel ? 0x000000 : own ? VS_HI : VS_MID;
        c2 = sel ? 0x000000 : VS_DIM;
        vg_text(tag, 12, y + 4, VG_SMALL, c2, VG_LEFT);
        if (LNP_V22 && sel && vg_text_width(nm, VG_BIG) <= 118)
            vg_text(nm, 56, y - 3, VG_BIG, c, VG_LEFT);   /* (2.2, UX: the marked row at 16 px) */
        else
            vg_text(nm, 56, y + 4, VG_MED, c, VG_LEFT);
        vg_text(N_ENGNAME[lnp_beng(s) % NENGINES], 176, y + 4, VG_SMALL, c2, VG_LEFT);
        vg_text(org, 264, y + 4, VG_SMALL, own ? c : c2, VG_LEFT);
        if (fv)
            vg_text("FAV", 344, y + 4, VG_SMALL, c2, VG_LEFT);
#if LNP_V21
        for (i = 0; i < LNP_SNDS; i++)             /* (2.1, UX) in the loaded bank: its place */
            if (vs_ps[i] == s && s != LNP_BNONE) {
                char ib[12];
                str_cpy(ib, "IN BANK ", sizeof ib);
                fmt_int(ib + 8, (int32_t)i + 1);
                vg_text(ib, 470, y + 4, VG_SMALL, sel ? 0x000000 : VS_AM, VG_RIGHT);
                break;
            }
        (void)x;
        if (0)
#endif
        for (i = 3u; i-- > 0u;)                    /* the tracks that play it: T3 T2 T1 from the right */
            if (ts[i] == s) {
                char tn[4];
                v_ttag(tn, i);
                vg_rect((int)x, y + 3, 22, 17, sel ? 0x000000 : v_tcol(i));
                vg_text(tn, (int)x + 11, y + 4, VG_BOLD, sel ? VS_AM : 0x000000, VG_CENTER);
                x -= 26;
            }
    }
}
static void vs_brw_head2(int tab);
static void vs_brw_head(void) { vs_brw_head2(1); }
static void vs_brw_head2(int tab)                  /* tab: 0 SOUNDS, 1 BROWSE lit; -1 no tabs */
{
    char b[24], nm[14];
    uint32_t w;
    vs_pick(6, 4, LNP_V21 ? lnp_level(cur_page()) : 4u, 2);   /* (2.1: PRESETS on level 1, PLACES on 2) */
    if (song.playing)
        vg_tri(40, 10, 40, 26, 54, 18, VS_GR);
    else
        vg_rect(40, 11, 14, 14, VS_HI);
    w = (uint32_t)vg_text(lnp_show ? "SHOW" : "REH", 64, 10, VG_BOLD, lnp_show ? VS_RE : VS_AM, VG_LEFT);
    if (lnp_cur != LNP_NONE)
        lnp_name(lnp_cur, nm);
    else
        str_cpy(nm, VT("NO SONG", "NO BANK"), sizeof nm);
#if LNP_V21
    if (tab == 1 && lnp_cur != LNP_NONE) {         /* (2.1, UX: PRESETS says the bank they go into: "BANK 3/16 OPENER") */
        int at = lnp_at(lnp_cur, lnp_spos);
        str_cpy(b, "BANK ", sizeof b);
        if (at >= 0) {
            fmt_int(b + 5, at + 1);
            str_cpy(b + str_len(b), "/", sizeof b - str_len(b));
            fmt_int(b + str_len(b), (int32_t)lnp_set.n);
        } else
            lnp_slot_label(b + 5, lnp_cur);
        w = 64 + w + 12 + (uint32_t)vg_text(b, 64 + (int)w + 12, 10, VG_SMALL, VS_MID, VG_LEFT) + 8;
        vg_text(nm, (int)w, 10, VG_BOLD, VS_HI, VG_LEFT);
        goto bpm;
    }
    if (tab == -2) {                               /* (2.1, UX: a bank's NAME says the bank alone) */
        vg_text(nm, 64 + (int)w + 12, 10, VG_BOLD, VS_HI, VG_LEFT);
        goto bpm;
    }
#endif
    w = 64 + w + 12 + (uint32_t)vg_text(nm, 64 + (int)w + 12, 10, VG_SMALL, VS_MID, VG_LEFT) + 12;
    v_tname(b, song.sel);
    vg_text(b, (int)w, 10, VG_BOLD, v_tcol(song.sel), VG_LEFT);
#if LNP_V21
bpm:
#endif
    fmt_int(b, (int32_t)bpm_div());
    w = (uint32_t)vg_text(b, 474, 4, VG_BIG, VS_HI, VG_RIGHT);
    vg_text("BPM", 474 - (int)w - 6, 12, VG_SMALL, VS_MID, VG_RIGHT);
    if (lnp_dirty() && !lnp_show)
        vg_rect(474 - (int)w - 46, 14, 6, 10, VS_RE);   /* (QA D11: the red mark on every header, at once) */
    vg_rect(0, 37, 480, 1, VS_SEP);
    if (tab < 0)
        return;
#if LNP_V21                                        /* (2.1) PRESETS 1/3 a sibling of BANKS, BANK LIST; PLACES of BANK .. */
    vl_tabbar();
    vg_rect(0, 68, 480, 1, VS_SEP);
    return;
#endif
    /* the tabs: SOUNDS, BROWSE */
    if (tab == 0)
        vg_rect(10, 42, 86, 25, VS_AM);
    else
        vg_frame(10, 42, 86, 25, 1, VS_SEP);
    vg_text("SOUNDS", 53, 46, VG_BOLD, tab == 0 ? 0x000000 : VS_MID, VG_CENTER);
    if (tab == 1)
        vg_rect(102, 42, 86, 25, VS_AM);
    else
        vg_frame(102, 42, 86, 25, 1, VS_SEP);
    vg_text("BROWSE", 145, 46, VG_BOLD, tab == 1 ? 0x000000 : VS_MID, VG_CENTER);
    vg_rect(0, 68, 480, 1, VS_SEP);
}
static void vs_brw_knobs(void)                     /* as lnp_brw_cols: KNOB 1 the row, 2 TYPE, 3 ENGINE, 4 the action */
{
    static const char *const TY[3] = {"ALL", "FAV", "USER"};
    const lnp_acts_t *t = lnp_acts();
    char v[8], lb[12];
    uint32_t r, m, s;
    int c;
    m = lnp_bcount(&r);
    s = lnp_bsid(lnp_bsel);
    if (lnp_btype || lnp_lib_eng) {
        fmt_int(lb, (int32_t)(m ? r + 1u : 0u));
        str_cpy(lb + str_len(lb), "/", 2);
        fmt_int(lb + str_len(lb), (int32_t)m);
    } else {
        str_cpy(lb, "OF ", sizeof lb);
        fmt_int(lb + 3, (int32_t)m);
    }
    if (!m)
        str_cpy(v, "--", sizeof v);
    else if (!lnp_bsel)
        str_cpy(v, "NEW", sizeof v);
    else if (s != LNP_BNONE && (s & 0x8000u))
        up_slot_label(v, s & 0x7FFFu);
    else
        fmt_int(v, (int32_t)r + 1);
#if LNP_V21                                        /* (2.1, UX: PRESET 74/299, as POS 1/1 and PRESET 1/16) */
    str_cpy(lb, "PRESET", sizeof lb);
    if (m && lnp_bsel && !(s != LNP_BNONE && (s & 0x8000u))) {
        fmt_int(v, (int32_t)r + 1);
        str_cpy(v + str_len(v), "/", sizeof v - str_len(v));
        fmt_int(v + str_len(v), (int32_t)m);
    }
#endif
    vg_rect(0, 220, 480, 1, VS_SEP);
    {
        const char *L[4] = {lb, "TYPE", "ENGINE", VT("SAVE", "ENTER")};
        const char *V[4] = {v, lnp_btype < 3u ? TY[lnp_btype] : lnp_btype == 11u ? "----" : BANK_KIND[lnp_btype - 3u],
                            lnp_lib_eng ? ENGINES[lnp_lib_eng - 1u]->name : "ALL", t ? vt_act(LNP_AN[t->a[lnp_act % t->n] >> 3]) : ""};
        int lit[4] = {1, lnp_btype != 0, lnp_lib_eng != 0, t != 0};
        for (c = 0; c < 4; c++) {
            int x = VS_CX[c];
            vg_text(L[c], x + 4, 224, VG_BOLD, VS_TCOL[c], VG_LEFT);
            vg_text(V[c], x + 4, 238, VG_BIG, lit[c] ? VS_HI : VS_DIM, VG_LEFT);
            if (c == 0 && m > 1u && LNP_V21) {        /* (2.1: under the value, as POS and PRESET elsewhere) */
                vg_rect(x + 4, 266, 100, 3, VS_SEP);
                vg_rect(x + 4, 266, (int)(r * 100u / (m - 1u)) + 1, 3, VS_TCOL[0]);
            } else if (c == 0 && m > 1u) {
                vg_rect(x + 62, 250, 46, 5, VS_SEP);
                vg_rect(x + 62, 250, (int)(r * 46u / (m - 1u)) + 1, 5, VS_TCOL[0]);
            }
            if (c < 3)
                vg_rect(x + 114, 224, 1, 52, VS_SEP);
        }
    }
}
static int vs_brw_row(void) { return lnp_bsel && lnp_bsel < LNP_BN && lnp_bok(lnp_bsel); }
static void vs_brw_key(int i)                      /* (the control flow) */
{
    uint32_t a = VS_BRW_K[i % 6].act;
    if (a == VA_HOMEK)
        vq_put(VQ_TAP, B_HOME, 80, 0);
    else if (a == VA_FAV && vs_brw_row())
        lnp_brw_act(LA_FAV), ui.force = 1;
    else if (a == VA_PUTON && vs_brw_row())
        lnp_brw_act(LA_USE), ui.force = 1;
    else if (a == VA_GLO || a == VA_SAVE)
        vs_act(a);
    else if (a == VA_NEW)                          /* (2.1) NEW: the "+ NEW PRESET" row, and SAVE on it, as today */
        lnp_bgo(0, 1), vs_act(VA_SAVE), ui.force = 1;
}
static void vs_brw_keys(void)
{
    const lnp_acts_t *t = lnp_acts();
    char tn[4];
    int i;
    v_ttag(tn, is_drum(TSEL) ? TRK_DRUM : song.sel);  /* (QA VB-14, Core) the DRUM track: SEND / DR */
    vg_rect(0, 280, 480, 1, VS_SEP);
    for (i = 0; i < 6; i++) {
        uint32_t ac = VS_BRW_K[i].act;
        int a = i * 80, on = vs_down == i, dead = (ac == VA_FAV || ac == VA_PUTON) && !vs_brw_row();
        const char *sub = ac == VA_PUTON ? tn : ac == VA_SAVE ? (t ? LNP_AN[t->a[lnp_act % t->n] >> 3] : "") : VS_BRW_K[i].sub;
        if (!VS_BRW_K[i].cap || vs_dup(&VS_BRW_K[i]))
            continue;
        vg_rect(a + 2, 284, 76, 34, on ? VS_AM : VS_BG2);
        if (!on)
            vg_frame(a + 2, 284, 76, 34, 1, ac == VA_SAVE ? VS_HI : VS_MID);
        if (sub && *sub) {
            vg_text(ac == VA_PUTON && is_drum(TSEL) ? "SEND" : VS_BRW_K[i].cap, a + 40, 285, VG_BOLD, on ? 0x000000 : dead ? VS_DIM : VS_HI, VG_CENTER);
            vg_text(sub, a + 40, 301, VG_SMALL, on ? 0x000000 : VS_DIM, VG_CENTER);
        } else {
            vg_text(ac == VA_PUTON && is_drum(TSEL) ? "SEND" : VS_BRW_K[i].cap, a + 40, 293, VG_BOLD, on ? 0x000000 : dead ? VS_DIM : VS_HI, VG_CENTER);
        }
    }
}
static void vs_brw_draw(void)
{
#if LNP_V21
    v_list_msg();
#endif
    vs_brw_head();
    vs_brw_rows();
    vs_brw_knobs();
    vs_brw_keys();
    if (ui.msg_t && !vs_vol && vs_msg_ok()) {
        vg_rect(0, 263, 480, 17, 0xFFFFFF);
        vg_text(ui.msg, 240, 263, VG_BOLD, 0x000000, VG_CENTER);
    }
}
static int vs_brw_touch(int x, int y)              /* a DOWN on BROWSE: 1 taken */
{
    uint32_t r;
#if LNP_V21
    if (y >= 40 && y < 68)
        return vl_tab_touch(x), 1;
#endif
    if (y >= 40 && y < 68 && x >= 10 && x < 96) {  /* the SOUNDS tab */
        lnp_open_graph(GR_LSND);
        return 1;
    }
    if (y >= 72 && y < 72 + (int)VS_ROWS * 24) {
        r = (uint32_t)(y - 72) / 24u;
        if (r < vs_rown && vs_rowv[r] != lnp_bsel)
            lnp_bgo(vs_rowv[r], 1);
        return 1;
    }
    if (y >= 282 && x >= 0 && x < 480)
        vs_brw_key(x / 80);
    return 1;
}
