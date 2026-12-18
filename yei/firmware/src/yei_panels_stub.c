/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: TEMPORARY stand-ins for J-MONO, J-FIVE and J-COMBO (the engine agent's yei_panels_mono.c,
 * _five.c, _combo.c replace them): delete this file when those land. Each: the engine's EDIT 1..8 on the first page, the
 * LFO / ENV / GLIDE / LEVEL on the second, the shared FX page; pads ARP, HOLD and MANUAL as J-106's (14, 15, 16), the
 * others do nothing yet. */
static void ys_pad(int p)
{
    track_t *t = TSEL;
    if (p == 13) {
        yei_put(P_AHOLD, !t->p[P_AHOLD]);
        ui_say("HOLD ", t->p[P_AHOLD] ? "ON" : "OFF");
    } else if (p == 14) {
        yei_put(P_AMODE, t->p[P_AMODE] ? 0 : 1);
        ui_say("ARP ", t->p[P_AMODE] ? "ON" : "OFF");
    } else if (p == 15) {
        yei_manual();
        ui_message("MANUAL: ADSR FROM THE FADERS");
    }
}
static int ys_lit(int p)
{
    const track_t *t = TSEL;
    return p == 13 ? t->p[P_AHOLD] != 0 : p == 14 ? t->p[P_AMODE] != 0 : 0;
}
#define YS_EDIT {{"E1", "EDIT 1", P_E0, 0, 0}, {"E2", "EDIT 2", P_E1, 0, 0}, {"E3", "EDIT 3", P_E2, 0, 0},        \
                 {"E4", "EDIT 4", P_E3, 0, 0}, {"E5", "EDIT 5", P_E4, 0, 0}, {"E6", "EDIT 6", P_E5, 0, 0},        \
                 {"E7", "EDIT 7", P_E6, 0, 0}, {"E8", "EDIT 8", P_E7, 0, 0}}
#define YS_MOD {{"RTE", "LFO RATE", P_LRATE, 0, 0}, {"VIB", "LFO PITCH", P_LD_PIT, 0, 0},                        \
                {"LFO", "LFO FILTER", P_LD_FLT, 0, 0}, {"ENV", "ENV FILTER", P_ED_FLT, 2, 0},                    \
                {"GLD", "GLIDE", P_GLIDE, 0, 0}, {"LVL", "LEVEL", P_LEVEL, 0, 0}, {"", "", 0, 0, 0}, {"", "", 0, 0, 0}}
#define YS_PADS(c) {{"KNOBS", c}, {"-", c}, {"GROUP", c}, {"-", c}, {"-", c}, {"-", c}, {"-", c}, {"-", c},       \
                    {"-", c}, {"-", c}, {"-", c}, {"-", c}, {"-", c}, {"HOLD", 0x9646FFu}, {"ARP", 0x9646FFu},     \
                    {"MANUAL", 0x9646FFu}}

const yei_panel_t YEI_PMONO = {
    YEI_E_MONO, "J-MONO", "MONO", RGB(122, 74, 42), RGB(46, 40, 36), RGB(255, 140, 58),
    {{"OSC", RGB(255, 140, 58), YS_EDIT, 0}, {"MOD", RGB(201, 138, 75), YS_MOD, 0}, {"FX", YEI_FX_COL, YEI_FX_KNOBS, YEI_FX_PAD}},
    YS_PADS(0xC98A4Bu), ys_pad, ys_lit, 0, 0,
};
const yei_panel_t YEI_PFIVE = {
    YEI_E_FIVE, "J-FIVE", "POLY 5", RGB(150, 112, 30), RGB(36, 30, 22), RGB(242, 201, 76),
    {{"OSC", RGB(242, 201, 76), YS_EDIT, 0}, {"MOD", RGB(224, 178, 74), YS_MOD, 0}, {"FX", YEI_FX_COL, YEI_FX_KNOBS, YEI_FX_PAD}},
    YS_PADS(0xF2C94Cu), ys_pad, ys_lit, 0, 0,
};
const yei_panel_t YEI_PCOMBO = {
    ENGI_WHEEL, "J-COMBO", "COMBO", RGB(214, 40, 40), RGB(40, 40, 44), RGB(255, 211, 77),
    {{"REG", RGB(255, 107, 90), YS_EDIT, 0}, {"MOD", RGB(255, 211, 77), YS_MOD, 0}, {"FX", YEI_FX_COL, YEI_FX_KNOBS, YEI_FX_PAD}},
    YS_PADS(0xD62828u), ys_pad, ys_lit, 0, 0,
};
