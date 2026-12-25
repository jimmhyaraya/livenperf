/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition on the FM-1: the panel's controls without the SMK-37's pads, faders, KNOB BANK, FADER BANK and < >
 * (included by jr106.c). The knobs stand as on the SMK-37's screen, the MASTER pot where K1 is:
 *   MASTER         the volume, always
 *   SELECT ALGORITHM PRESETS, KNOB 1..4     K2 .. K8 of the page shown
 *   SEQ            K1: while it is lit SELECT turns K1 (again: K2)
 *   SCL            KNOB BANK: the next page; twice: the synth's second page of pads
 *   the PADS page  the knobs turn the pads of a row: right on (or the next option), left off (or the option before); the
 *                  first click only says which pad it is. ENV: the other row
 *   ENV            on a knob page: KNOB 1..4 are attack, decay, sustain, release; again: the page's
 *   HOME tapped    the list of presets: PRESETS the preset, ALGORITHM the synth; HOME again: back to the knobs
 *   SAVE held      WRITE: PRESETS chooses the place in J-FAV, SAVE writes it, HOME cancels
 * PLAY / REC the synth before / after, LFO HOLD, ARP, FX, GLO (MIDI LEARN), EDIT (every parameter) as on the SMK-37. */
static uint8_t fm1y_k1, fm1y_env, fm1y_row;    /* SEQ, ENV on a knob page, ENV on the PADS page */
static uint8_t fm1y_hot = 0xFF;                 /* the pad the last click was for, until fm1y_hot_ms + FM1Y_ARM */
static uint32_t fm1y_hot_ms;
#define FM1Y_ARM 1500u

/* the footer's right side: what the knobs do now, 0 nothing special (jr106.c, where the SMK-37 names its faders) */
static const char *fm1y_foot(void)
{
    if (jr_write)
        return "SAVE: WRITE";
    if (jr_patch)
        return "ALGO: SYNTH";
    if (jr_pads)
        return fm1y_k1 ? fm1y_row ? "SELECT: 9" : "SELECT: 1" : fm1y_row ? "KNOBS: 9-16" : "KNOBS: 1-8";
    return fm1y_env ? "KNOBS: ADSR" : fm1y_k1 ? "SELECT: 1" : 0;
}
static void fm1y_pad_say(uint32_t p)
{
    const yei_panel_t *pn = jr_pn();
    const yei_pad_t *pd = jr_pad_def(pn, p);
    yei_step_n = 0;
    ui_say(pd->name ? pd->name : "NO PAD", !pd->name ? "" : pn->pad_lit && pn->pad_lit((int)JR_PX(pn, p)) ? ": ON" : ": OFF");
}
/* one click of the knob over pad p */
static void fm1y_pad_turn(uint32_t p, int32_t d)
{
    const yei_panel_t *pn = jr_pn();
    uint32_t n = 1, i;
    int lit;
    if (fm1y_hot != p || fm1_ms - fm1y_hot_ms > FM1Y_ARM) {
        fm1y_hot = (uint8_t)p;
        fm1y_hot_ms = fm1_ms;
        fm1y_pad_say(p);
        return;
    }
    fm1y_hot_ms = fm1_ms;
    if (!jr_pad_def(pn, p)->name)
        return;
    yei_step_n = 0;
    lit = p == JR_PAD_TAP ? TSEL->p[P_ITYPE] != 0 : pn->pad_lit ? pn->pad_lit((int)JR_PX(pn, p)) : 0;
    if (yei_step_n > 1u)                                /* several options, a press the next one: left, all the way round but one */
        n = d > 0 ? 1u : yei_step_n - 1u;
    else if ((d > 0) == (lit != 0))
        return;                                         /* (already so) */
    for (i = 0; i < n; i++)
        jr_pad(p);
    if (!ui.msg_t)
        fm1y_pad_say(p);
}
static void fm1y_env_turn(uint32_t i, int32_t s)
{
    int32_t v = clamp(jr_adsr(TSEL, i) + s, 0, 127);
    jr_caught |= (uint8_t)(1u << i);                    /* (a knob has no place of its own to reach) */
    fm1y_fader[i] = (uint8_t)v;
    jr_fader(i, (uint32_t)v);
    ui.force = 1;
}
static uint8_t fm1y_slot;
static void fm1y_list_turn(uint32_t j, int32_t s)       /* the list of presets, WRITE */
{
    uint32_t c;
    if (jr_write) {
        char b[4];
        if (j != 3u)
            return;
        fm1y_slot = (uint8_t)clamp((int32_t)fm1y_slot + (s > 0 ? 1 : -1), 0, (int32_t)JR_NUSER - 1);
        jr_ppage = (uint8_t)(fm1y_slot / 8u);
        jr_wr_arm = 0;
        fmt_int(b, (int32_t)fm1y_slot + 1);
        ui_say("SAVE: TO FAV ", b);
    } else if (j == 3u)
        jr_patch_step(s > 0 ? 1 : -1);
    else if (j == 2u)
        jr_synth_jump(s > 0 ? 1 : -1);
    else
        return;
    if (!jr_write && (c = jr_cur(TSEL)) != YEI_NONE) {
        jr_plist = (uint8_t)jr_list_cur(TSEL);
        jr_ppage = (uint8_t)(jr_lin(c) / 8u);
    }
    ui.force = 1;
}
static void jr_knobs(void)
{
    static const uint8_t ROLE[8] = {EN_SELECT, EN_SELECT, EN_ALGO, EN_PRESET, EN_K1, EN_K2, EN_K3, EN_K4};
    uint32_t j, k;
    for (j = 1; j < 8u; j++) {
        int32_t s = panel_enc(ROLE[j]);
        if (!s)
            continue;
        k = j == 1u && fm1y_k1 ? 0u : j;
        if (jr_write || jr_patch)
            fm1y_list_turn(j, s);
        else if (jr_pads)
            fm1y_pad_turn(k + (fm1y_row ? 8u : 0u), s);
        else if (fm1y_env && j >= 4u)
            fm1y_env_turn(j - 4u, s);
        else
            jr_turn(k, s);
    }
}
/* ENV and SEQ on the panel's screen (jr_poll, before the framework's buttons) */
static void fm1y_buttons(uint32_t *pressed)
{
    uint32_t e = 1u << panel.btn[B_ENV], q = 1u << panel.btn[B_SEQ];
    if (jr_active() && !jr_patch) {
        if (*pressed & e) {
            if (jr_pads) {
                fm1y_row ^= 1u;
                fm1y_hot = 0xFF;
                ui_message(fm1y_row ? "KNOBS: PADS 9-16" : "KNOBS: PADS 1-8");
            } else {
                fm1y_env ^= 1u;
                ui_message(fm1y_env ? "KNOB 1-4: A D S R" : "KNOB 1-4: THE PAGE");
            }
            *pressed &= ~e;
            ui.force = 1;
        }
        if (*pressed & q) {
            fm1y_k1 ^= 1u;
            ui_message(fm1y_k1 ? "SELECT: KNOB 1" : "SELECT: KNOB 2");
            *pressed &= ~q;
            ui.force = 1;
        }
    }
}
/* the main loop, every pass: a control surface's pads and faders (hal/fm1_yei.h) */
static void jr_surface(void)
{
    static uint8_t seen;
    uint32_t k = fm1__lock(), hits = fm1y_pads, fn = fm1y_fnew, i;
    fm1y_pads = fm1y_fnew = 0;
    fm1__unlock(k);
    if (!jr_active())
        return;
    for (i = 0; i < 16u; i++)
        if ((hits >> i) & 1u)
            jr_pad(i);
    for (i = 0; i < 8u; i++) {
        uint32_t v = fm1y_fader[i];
        if (!((fn >> i) & 1u))
            continue;
        if (!((seen >> i) & 1u)) {                      /* (its first value: where it stands) */
            seen |= (uint8_t)(1u << i);
            if (i < 4u)
                jr_fpos[i] = (uint8_t)v;
            else
                jr_fxpos[i - 4u] = (uint8_t)v;
        }
        if (i < 4u)
            jr_fader(i, v);
        else
            jr_ffx(i - 4u, v);
        ui.force = 1;
    }
}
