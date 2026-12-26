/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0, image D (UX 2026-12-17, ux/tipografia/especificacion-imagen-D-es.txt section 3): rounded shapes.
 * Radius 5 for bars and bands 16 px tall or more, 3 below; the corners are LNP_RR5 / LNP_RR3, a row's inset from the
 * edge (the UX mock's pixels). A box narrower than 40 px (the foot's badge, PCH/DRP/LAT, ON) takes 3 at any height:
 * 5 made a pill of it (the comparison emulator, 2026-12-17). Rounded: the lists' selection bar, the full-width bands (NEXT, notices, tips), the
 * boxed chips (DRUMS, PCH/DRP/LAT ..) and the foot's badges. Not rounded: the mic badge, level and knob bars, the
 * scroll bar, the GRID, the icons. The thin guides under the knobs are dotted (lnp_dots).
 * Drawn on gfx.c's canvas (cv_rect, cv_pset); included once, by lnp_ui.h (after gfx.c). */
static const uint8_t LNP_RR5[5] = {3, 2, 1, 0, 0}, LNP_RR3[3] = {2, 1, 0};
#define LNP_RN(w, h) ((h) >= 16 && (w) >= 40 ? 5 : 3)   /* the radius */

/* a filled rounded rectangle */
UI_SMALL static void lnp_rrect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t n = LNP_RN(w, h), i;
    const uint8_t *r = n == 5 ? LNP_RR5 : LNP_RR3;
    if (w < 2 * n || h < 2 * n) {
        cv_rect(x, y, w, h, c);
        return;
    }
    for (i = 0; i < n; i++) {
        cv_rect(x + r[i], y + i, w - 2 * r[i], 1, c);
        cv_rect(x + r[i], y + h - 1 - i, w - 2 * r[i], 1, c);
    }
    cv_rect(x, y + n, w, h - 2 * n, c);
}

/* a rounded outline, 1 px */
UI_SMALL static void lnp_rframe(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t n = LNP_RN(w, h), i;
    const uint8_t *r = n == 5 ? LNP_RR5 : LNP_RR3;
    cv_rect(x + r[0], y, w - 2 * r[0], 1, c);
    cv_rect(x + r[0], y + h - 1, w - 2 * r[0], 1, c);
    cv_rect(x, y + n, 1, h - 2 * n, c);
    cv_rect(x + w - 1, y + n, 1, h - 2 * n, c);
    for (i = 1; i < n; i++) {                         /* a corner row: from its inset to the row above's */
        int32_t a = r[i], l = r[i - 1] - r[i] > 1 ? r[i - 1] - r[i] : 1;
        cv_rect(x + a, y + i, l, 1, c), cv_rect(x + w - a - l, y + i, l, 1, c);
        cv_rect(x + a, y + h - 1 - i, l, 1, c), cv_rect(x + w - a - l, y + h - 1 - i, l, 1, c);
    }
}

/* a dotted guide: a dot every 3 px */
UI_SMALL static void lnp_dots(int32_t x, int32_t y, int32_t w, uint16_t c)
{
    int32_t i;
    for (i = 0; i < w; i += 3)
        cv_pset(x + i, y, c);
}

/* LIVEnPERF 2.2 (ux/lectura-1m, the reading at 1 m): FONT_S's letter kx wide and ky tall, its capitals 10 * ky px from
 * y + 2 * ky (FONT_S's capitals: rows 2..11); the end x. Through cv_text (gfx.c cv_kx / cv_ky): the names, the host's
 * cut check and the QA probes see it as any text */
UI_SMALL static int32_t lnp_textk(int32_t x, int32_t y, const char *s, uint16_t c, uint32_t kx, uint32_t ky)
{
    cv_kx = (uint8_t)kx, cv_ky = (uint8_t)ky;
    x = cv_text(x, y - 2 * (int32_t)ky, &FONT_S, s, c);
    cv_kx = cv_ky = 1;
    return x;
}
/* the widest of k, k - 1 .. 1 times FONT_S's width that fits in room px; 0: none (never cut: narrower first) */
UI_SMALL static uint32_t lnp_kfit(const char *s, int32_t room, uint32_t k)
{
    int32_t w = text_w(&FONT_S, s);
    while (k && w * (int32_t)k > room)
        k--;
    return k;
}
