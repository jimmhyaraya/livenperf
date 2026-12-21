/* SPDX-License-Identifier: GPL-3.0-only
 * GLO's LANGUAGE, its last page (UX, ux/2.5: the same place on the FM-1 and the SMK): the languages by their own names,
 * English always first and the order never changes. A touch or KNOB 1 chooses, at once; KNOB 1 all the way left is
 * English. The whole page stays in English: it is the way back for who does not read the language that is on.
 * The core stays on the page before it (as with FILES). Included by v_glo.c. */
#if !LNP_LANG
#define lgp_on 0
#define lgp_draw() ((void)0)
#define lgp_event(e) 0
#define lgp_touch(x, y) ((void)0)
#define lgp_open(on) ((void)0)
#else
static uint8_t lgp_on;
static uint32_t lgp_ms;                            /* the last change (ms) */
#define LGP_ROWS ((LG_NLANG + 1u) / 2u)
static void lgp_open(int on)
{
    if (!on && lgp_on)
        lg_store();
    lgp_on = on != 0;
}
static void lgp_pick(uint32_t l)
{
    if (l < LG_NLANG && l != lg_lang)
        lg_set(l), lgp_ms = fm1_ms, ui.force = 1;
}
static void lgp_draw(void)
{
    uint32_t k;
    char b[4];
    if (lg_dirty && fm1_ms - lgp_ms > 800u)
        lg_store();
    for (k = 0; k < LG_NLANG; k++) {
        int x = k < LGP_ROWS ? 6 : 246, y = 73 + (int)(k % LGP_ROWS) * 29, on = k == lg_lang;
        if (on)
            vg_rect(x, y, 228, 28, VS_AM);
        b[0] = LG_LANG[k].code[0] - 32, b[1] = LG_LANG[k].code[1] - 32, b[2] = 0;
        vg_text(b, x + 10, y + 7, VG_BOLD, on ? 0x000000 : VS_MID, VG_LEFT);
        vg_text(VR(LG_LANG[k].own), x + 46, y + 2, VG_BIG, on ? 0x000000 : VS_HI, VG_LEFT);
    }
    vg_rect(0, 220, 480, 1, VS_SEP);
    b[0] = LG_LANG[lg_lang].code[0] - 32, b[1] = LG_LANG[lg_lang].code[1] - 32, b[2] = 0;
    vn_knob4(VS_CX[0], "LANGUAGE", b, VS_TCOL[0], 1, 0);
    if (lg_lang)
        vg_text("KNOB 1 LEFT: ENGLISH", 474, 243, VG_BOLD, VS_HI, VG_RIGHT);
}
static int lgp_event(const vibe_event *e)          /* 1: taken (the core is on another page under it) */
{
    if (!lgp_on || vg_index)
        return 0;
    if (e->type == VIBE_EV_ENCODER) {
        static float acc;
        int n;
        if (e->id != VE_1)
            return e->id >= VE_1 && e->id <= VE_4;
        acc += e->value;
        n = (int)acc;
        acc -= (float)n;
        lgp_pick((uint32_t)clamp((int32_t)lg_lang + n, 0, (int32_t)LG_NLANG - 1));
        return 1;
    }
    return e->type == VIBE_EV_BUTTON && (e->id == VB_DATA_PUSH || e->id == VB_ENTER);
}
static void lgp_touch(int x, int y)
{
    if (y >= 73 && y < 73 + (int)LGP_ROWS * 29) {
        uint32_t r = (uint32_t)(y - 73) / 29u;
        lgp_pick((x >= 240 ? LGP_ROWS : 0u) + r);
    }
}
#endif
