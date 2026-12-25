/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* (1.0, Jim 2026-12-09/10) the time left on the battery, from a measured discharge: {reading, minutes left} from full
 * down to where the reading stops falling (its last hour reads flat: under it, "<1H"). The SMK-37's, Jim's Pro
 * 2026-12-10 (SHOW, playing, ARP: 578 min); the FM-1's, its own (1.0.1) */
#if BOARD_SMK37 && LNP_ELITE                             /* (1.0.1) the SMK-37 Elite's own (build.py MODEL=elite): the */
#define LNP_BT_N 8u                                      /* Pro's until its discharge is measured, then its rows here */
static const uint16_t LNP_BT[LNP_BT_N][2] = {{651, 578}, {635, 456}, {618, 365}, {603, 304},
                                              {589, 243}, {578, 152}, {566, 91}, {559, 60}};
#elif BOARD_SMK37
#define LNP_BT_N 8u
static const uint16_t LNP_BT[LNP_BT_N][2] = {{651, 578}, {635, 456}, {618, 365}, {603, 304},
                                              {589, 243}, {578, 152}, {566, 91}, {559, 60}};
#else                                                    /* (1.0.1) the FM-1's, Jim's 2026-12-10/11 (the same SHOW, PLAY, ARP: */
#define LNP_BT_N 8u                                      /* 668 min). Full reads 633 for its first 1 h 45: from it, the time */
static const uint16_t LNP_BT[LNP_BT_N][2] = {{633, 563}, {618, 492}, {603, 387}, {587, 316},   /* left at its end; 558, */
                                              {575, 211}, {566, 141}, {558, 91}, {555, 70}};  /* between 560 and 555 */
#endif
#if LNP_BT_N
static uint8_t lnp_bt_warn;                              /* the warnings said: 1 at 1 h 30, 2 under 1 h */
/* the minutes left (-1: USB, charging or powered), interpolated */
UI_SMALL static int32_t lnp_bt_min(void)
{
    int32_t r = song.batt_raw, i;
    if (!r || (usb.config && !usb.suspended))           /* (1.1: no reading yet, or the emulator: none) */
        return -1;
    if (r >= LNP_BT[0][0])
        return LNP_BT[0][1];
    for (i = 1; i < (int32_t)LNP_BT_N; i++)
        if (r >= LNP_BT[i][0])
            return LNP_BT[i][1] + (int32_t)(LNP_BT[i - 1][1] - LNP_BT[i][1]) * (r - LNP_BT[i][0]) /
                                      (int32_t)(LNP_BT[i - 1][0] - LNP_BT[i][0]);
    return LNP_BT[LNP_BT_N - 1u][1];
}
/* s: "~2H30", "~3H", "<1H" or "USB" (rounded to half an hour: one discharge measured, +-30 min); the percent back */
UI_SMALL static int32_t lnp_bt_text(char *s)
{
    int32_t m = lnp_bt_min(), h;
    if (m < 0) {
        str_cpy(s, "USB", 4);
        return -1;
    }
    if (m <= LNP_BT[LNP_BT_N - 1u][1]) {
        str_cpy(s, "<1H", 4);
    } else {
        h = (m + 15) / 30;                               /* (half hours) */
        s[0] = '~';
        fmt_int(s + 1, h / 2);
        str_cpy(s + str_len(s), h & 1 ? "H30" : "H", 4);
    }
    return m * 100 / LNP_BT[0][1];
}
#define LNP_BT_SIG ((uint32_t)(lnp_bt_min() + 15) / 30u)   /* (the screens showing it: redrawn when it moves) */
/* the warnings, once each, in Show too: 1 h 30 left (the table's last but one), then under 1 h */
UI_SMALL static void lnp_bt_poll(void)
{
    int32_t m = song.batt_raw ? lnp_bt_min() : -1;
    uint32_t w = m < 0 ? 0u : m <= LNP_BT[LNP_BT_N - 1u][1] ? 2u : m <= LNP_BT[LNP_BT_N - 2u][1] ? 1u : 0u;
    if (m > 120) {
        lnp_bt_warn = 0;                                 /* (charged again: said again) */
    } else if (w > lnp_bt_warn) {
        lnp_bt_warn = (uint8_t)w;
        ui_message(w > 1u ? "BATTERY LOW: <1H" : "BATTERY: ~1H30 LEFT");
        ui.msg_t = 120;
    }
}
#else
#define LNP_BT_SIG 0u
#endif
