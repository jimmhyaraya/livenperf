/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF on VIBE (Port B, vibe/plan-ports-paralelo-es.txt P2): the house's controls over every page.
 *   FOCUS (SDK 10): every control on the display reachable with DATA + ENTER. DATA is ALGORITHM (the track) and DATA
 *     pressed is SAVE (held 1 s: the song stored; held + a key: the live sections), so the SDK's VF_ON_HOLD, which
 *     swallows DATA pressed held, is not used: ENTER alone held 0.6 s turns FOCUS on and off (v_io.c times it), ENTER
 *     tapped stays SAVE tapped, DATA pressed is never touched while FOCUS is off. While it is on: DATA walks the frame,
 *     ENTER or DATA pressed presses or starts / ends editing, RETURN ends editing, then FOCUS. The controls, in the
 *     order DATA walks them: A (the levels, the pick), B (the pages; on STAGE the tempo), KNOB 1-4 where their values
 *     are, then F1-F6 (the open page's row, vs_row) or, on the FM-1 picture, the touch column's buttons.
 *   The rings (SDK 29): where each knob stands, every frame, for a remote's knobs: STAGE's FILTER / SPACE / DUST, a
 *     page of parameters' four (as the core's draw_column: page_desc, home_param); lists and choosers turn free.
 *   The buttons' lights: K1-K6, PLAY, REC, OCT, RETURN (HOME), ENTER (SAVE) as the FM-1 lights its own (ui_leds: full,
 *     the glow, the backlight), sent when they change.
 * Hooks (livenperf.c): v_io_event(e) first in vibe_on_event (1 = taken), v_io_frame() at the end of vibe_on_draw. */

static uint8_t v_view;                             /* (livenperf.c: the drawing the last frame used, 0 = the FM-1 picture) */

#define VIO_HOLD_S 0.6f                            /* ENTER held this long: FOCUS on / off (the SDK's VF_ON_HOLD time) */
#define VIO_BTN 100                                /* vf_button ids of the touch column (the FM-1 picture): VIO_BTN + i */
#define VIO_KEY 200                                /* vf_button ids of NAME's touch keyboard: VIO_KEY + i (vk_keyrect) */
#define VIO_COLOR 0xFF8A1F                         /* the frame (the SDK's FOCUS orange) */

static uint8_t vio_init, vio_on;                   /* FOCUS on */
static uint8_t vio_enter;                          /* ENTER is held (its down not passed on) */
static uint8_t vio_fired;                          /* this hold already turned FOCUS on / off */
static uint64_t vio_enter_t;                       /* (vibe_frames at ENTER down) */
static int vio_ids[64], vio_n;                     /* what the last frame registered, in order */

static void vio_set(int on)
{
    vio_on = (uint8_t)on;
    vf_enable(on);
    if (on && vio_n)
        vf_set_focus(vio_ids[0]);                  /* (on: the frame shows at once, on the first control, the pick) */
}
static void vio_hold_check(void)
{
    if (vio_enter && !vio_fired && (float)(vibe_frames() - vio_enter_t) >= VIO_HOLD_S * v_sr) {
        vio_fired = 1;
        vio_set(!vio_on);
    }
}
static void vio_first(void)
{
    if (vio_init)
        return;
    vio_init = 1;
    vf_mode(VF_ALWAYS);                            /* (on / off is ours: vf_enable) */
    vf_enable(0);
}

static void vio_press_column(int i);
static void vio_press_key(int i)                   /* NAME: key i of the touch keyboard, as a touch on it */
{
    int x, y, w, h;
    if (vk_keyrect(i, &x, &y, &w, &h))
        vk_touch(x + w / 2, y + h / 2);
}
static int vio_press(int r, int id)                /* a FOCUS press on one of our own buttons */
{
    if (r == VF_PRESS && id >= VIO_BTN && id < VIO_BTN + 6)
        vio_press_column(id - VIO_BTN);
    else if (r == VF_PRESS && id >= VIO_KEY && id < VIO_KEY + 36)
        vio_press_key(id - VIO_KEY);
    return r;
}
static void vio_press_column(int i)                /* (the FM-1 picture) a touch on the column's button i: as a finger */
{
    vibe_event t;
    int x = ((i & 1) ? V_COL_X1 : V_COL_X0) + V_BW / 2, y = V_ROW_Y[i >> 1] + V_BH / 2;
    t.type = VIBE_EV_TOUCH, t.id = VIBE_TOUCH_DOWN, t.down = 1, t.midi[0] = t.midi[1] = t.midi[2] = 0;
    t.value = (float)(y * 512 + x);
    v_touch(&t);
    t.id = VIBE_TOUCH_UP, t.down = 0;
    v_touch(&t);
}

int v_io_event(const vibe_event *e)                /* (livenperf.c, first in vibe_on_event) 1 = taken */
{
    int id = -1, r;
    vio_first();
    vio_hold_check();
    if (v_help || (e->type != VIBE_EV_BUTTON && e->type != VIBE_EV_ENCODER))
        return 0;
    if (e->type == VIBE_EV_BUTTON && e->id == VB_ENTER) {
        if (e->down) {                             /* held back: short = a tap (SAVE, or FOCUS' press), long = FOCUS */
            if (!vio_enter)
                vio_enter = 1, vio_fired = 0, vio_enter_t = vibe_frames();
            return 1;
        }
        if (!vio_enter)
            return 1;
        vio_enter = 0;
        if (!vio_fired && (float)(vibe_frames() - vio_enter_t) >= VIO_HOLD_S * v_sr)
            vio_fired = 1, vio_set(!vio_on);       /* (no frame drawn in between: the release decides) */
        if (vio_fired)
            return 1;
        if (vio_on) {                              /* FOCUS: ENTER presses the control in the frame */
            vibe_event d = *e;
            d.down = 1;
            r = vio_press(vf_event(&d, &id), id);
            if (r != VF_NO)
                return 1;
        }
        if (vg_index && vg_on()) {                 /* (QA GDS-8) GLO's INDEX: ENTER opens the page, as DATA */
            vg_open(vg_isel);
            return 1;
        }
        {                                          /* ENTER tapped: what ENTER is (vb_label, SAVE), once */
            int8_t b = vb_label(VB_ENTER);
            if (b >= 0)
                vq_put(VQ_TAP, (uint8_t)b, 80, 0);
        }
        return 1;
    }
    if (!vio_on)
        return 0;
    if (e->type == VIBE_EV_BUTTON && e->id == VB_RETURN && !vf_editing()) {
        if (e->down) {
            vio_set(0);                            /* RETURN: FOCUS off (DATA is ALGORITHM again) */
            if (ui.arm)                            /* (QA VBF-SCR-11: and a question armed is dropped, as without FOCUS) */
                ui.arm = 0, ui.msg_t = 0, ui.force = 1;
        }
        return 1;
    }
    if (e->type == VIBE_EV_ENCODER && e->id != VE_DATA)
        return 0;                                  /* (the other knobs, a stand-in's turns: as always) */
    r = vio_press(vf_event(e, &id), id);
    return r != VF_NO;
}

/* ---- the frame's controls ---- */
static void vio_add_enc(int enc, int x, int y, int w, int h)
{
    if (vio_n < 64)
        vio_ids[vio_n++] = 0x40000000 + enc;       /* (the SDK's id of a stand-in encoder: VF_ENC + enc) */
    vf_encoder(enc, x, y, w, h);
}
static void vio_add_key(int b, int x, int y, int w, int h)
{
    if (vio_n < 64)
        vio_ids[vio_n++] = 0x40001000 + b;         /* (VF_KEY + b) */
    vf_key(b, x, y, w, h);
}
static void vio_add_btn(int id, int x, int y, int w, int h)
{
    if (vio_n < 64)
        vio_ids[vio_n++] = id;
    vf_button(id, x, y, w, h);
}
static int vio_col_has(uint32_t c)                 /* KNOB c+1 has a value on this page (the core's column) */
{
    const char *lb = vg_col[c].lb;
    return vg_col[c].ok && lb[0] && lb[0] != '-';
}
static void vio_controls(void)
{
    int c, i;
    vf_begin();
    vio_n = 0;
    if (v_view) {                                  /* the native pages: the house layout */
        vio_add_enc(VE_A, 0, 0, 32, 34);           /* the pick: the levels */
        if (v_view == 1)
            vio_add_enc(VE_B, 404, 0, 76, 34);     /* STAGE: B is the tempo */
        else
            vio_add_enc(VE_B, 36, 0, 360, 34);     /* the header: the pages */
        if (v_view == 7) {                         /* NAME: the touch keyboard, A..Z 0..9 */
            int kx, ky, kw, kh;
            for (i = 0; vk_keyrect(i, &kx, &ky, &kw, &kh); i++)
                vio_add_btn(VIO_KEY + i, kx, ky, kw, kh);
        }
        for (c = 0; c < 4; c++)
            if (v_view != 12 && (v_view == 1 || vio_col_has((uint32_t)c)))   /* (12: a question) */
                vio_add_enc(VE_1 + c, VS_CX[c], 222, 111, 56);
        {
            const vs_key *k = vs_row();
            for (i = 0; k && i < 6; i++)
                if (k[i].cap && !(k[i].act == VA_STORE && vp_on() && !vp_store()))   /* (QA VBF-SCR-7: NAME's DEL) */
                    vio_add_key(VB_F1 + i, i * 80 + 2, 284, 76, 34);
        }
    } else {                                       /* the FM-1 picture (320 x 320, 4/3) and its touch column */
        const v_btn *bt = lnp_show ? V_SHOW : V_REH;
        vio_add_enc(VE_A, 0, 0, 30, 27);
        vio_add_enc(VE_B, 32, 0, 286, 27);
        for (c = 0; c < 4; c++)
            if (vio_col_has((uint32_t)c))
                vio_add_enc(VE_1 + c, c * 80 + 2, 34, 76, 60);
        for (i = 0; i < 6; i++)
            if (bt[i].cap)
                vio_add_btn(VIO_BTN + i, (i & 1) ? V_COL_X1 : V_COL_X0, V_ROW_Y[i >> 1], V_BW, V_BH);
    }
    if (vio_on) {                                  /* (the control in focus gone with the page: the first one) */
        int f = vf_focus();
        for (i = 0; i < vio_n && vio_ids[i] != f; i++)
            ;
        if (i == vio_n && vio_n)
            vf_set_focus(vio_ids[0]);
    }
    vf_end(VIO_COLOR);
}

/* ---- the rings: where KNOB 1-4 stand ---- */
static void vio_ring(int enc, const param_desc_t *d, int32_t v)
{
    int32_t r;
    if (!d || d->max <= d->min || (d->fmt == F_ENUM && d->max - d->min < 2))
        return;                                    /* (a switch: a free knob) */
    r = RATIO(d, v);
    vibe_led_ring(enc, (float)(r < 0 ? 0 : r > 1000 ? 1000 : r) / 1000.0f, d->min < 0 && d->max > 0);
}
static void vio_rings(void)
{
    uint32_t c;
    if (lnp_stage || lnp_show) {                   /* STAGE / SHOW: FILTER (from the middle), SPACE, DUST; PUNCH chooses */
        vio_ring(VE_1, &GP[G_FILT], song.g[G_FILT]);
        vibe_led_ring(VE_2, (float)(fx_space > 127 ? 127 : fx_space) / 127.0f, 0);
        vio_ring(VE_3, &GP[G_DUST], song.g[G_DUST]);
        return;
    }
    if (ui.menu || (lnp_gd && !lnp_show))
        return;
    for (c = 0; c < 4u; c++) {
        int16_t *vp = 0;
        const param_desc_t *d = 0;
        if (ui.home)
            d = home_param(c, &vp);
        else if (!LNP_PAGE(cur_page()) && cur_page()->scope != SC_STEP)
            d = page_desc(cur_page(), c, &vp);
        int32_t r = -1;
        if (!ui.home && vp_prow(cur_page()) >= 0 && !is_drum(TSEL)) {   /* (2.7: a panel's knob as the panel shows it: a dial
                                                                         * over several values, J-PRO's POLY MOD of before) */
            char s[14];
            r = lnp_panel_val(cur_page(), c, s, 1);
        }
        if (r >= 0)
            vibe_led_ring(VE_1 + (int)c, (float)(r > 1000 ? 1000 : r) / 1000.0f, d && d->min < 0);
        else if (d && vp && d->label && d->label[0] != '-')
            vio_ring(VE_1 + (int)c, d, *vp);
        else if (lnp_view_cols_now() && lnp_view.col[c].ratio >= 0 && lnp_view.col[c].vc != C_DIM)
            vibe_led_ring(VE_1 + (int)c, (float)(lnp_view.col[c].ratio > 1000 ? 1000 : lnp_view.col[c].ratio) / 1000.0f,
                          lnp_view.col[c].bipolar);   /* (QA VBF-SCR-10: the core's own pages, the drums', by the model) */
    }
}

/* ---- the buttons' lights: the FM-1's three levels (lit, glow, backlight) ---- */
static const struct { uint8_t vb, label; uint32_t rgb; } VIO_LED[] = {
    {VB_K1, B_SCL, 0xFFB54A}, {VB_K2, B_ENV, 0xFFB54A}, {VB_K3, B_LFO, 0xFFB54A}, {VB_K4, B_ARP, 0xFFB54A},
    {VB_K5, B_FX, 0xFFB54A},  {VB_K6, B_SEQ, 0xFFB54A}, {VB_PLAY, B_PLAY, 0x30D060}, {VB_REC, B_REC, 0xE0402A},
    {VB_OCT_DOWN, B_OCTDN, 0xFFB54A}, {VB_OCT_UP, B_OCTUP, 0xFFB54A}, {VB_RETURN, B_HOME, 0xFFB54A},
    {VB_ENTER, B_SAVE, 0xFFB54A}};
#define VIO_NLED (sizeof VIO_LED / sizeof VIO_LED[0])
static uint32_t vio_lvl_of(uint32_t label)         /* 0 dark, 1 backlight, 2 glow, 3 lit */
{
    uint32_t id = panel.btn[label], p, bit;
    if (id >= sizeof led_pos || led_pos[id] == 0xFFu)
        return 0;
    p = led_pos[id] >> 3, bit = 1u << (led_pos[id] & 7u);
    if (fm1_led[p] & bit)
        return 3;
    if (fm1_led_dim[p] & bit)
        return 2;
    return (fm1_led_bg[p] & bit) && fm1_led_bg_ns ? 1u : 0u;
}
static void vio_leds(void)
{
    static uint8_t last[VIO_NLED], once;
    static const float LV[4] = {0.0f, 0.12f, 0.4f, 1.0f};
    uint32_t i;
    for (i = 0; i < VIO_NLED; i++) {
        uint32_t l = vio_lvl_of(VIO_LED[i].label);
        uint32_t rgb = VIO_LED[i].rgb;
        if (VIO_LED[i].vb == VB_PLAY && song.playing && SONG_REC)
            rgb = 0xE0402A;                        /* (PLAY's red: recording, as the SMK's) */
        if (once && last[i] == (uint8_t)(l | (rgb != VIO_LED[i].rgb) << 2))
            continue;
        last[i] = (uint8_t)(l | (rgb != VIO_LED[i].rgb) << 2);
        vibe_led_button(VIO_LED[i].vb, l ? rgb : 0, LV[l]);
    }
    once = 1;
}

void v_io_frame(void)                              /* (livenperf.c, the end of vibe_on_draw) */
{
    vio_first();
    vio_hold_check();
    vio_controls();
    vio_rings();
    vio_leds();
}
