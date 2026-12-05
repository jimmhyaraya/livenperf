/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF hardware tests: the screen's hash (TEST-PROTOCOL.txt, cmd 98 sub 5). One function for both sides, so a
 * screen on the FM-1 (LNP_TEST build: lnp_test.h wraps lcd_blit / lcd_fill) is compared with the same screen in the
 * emulator (web/emu/livenperf_web.c, its lcd stand-ins; exports web_draw_crc / web_draw_crc_reset) and on the host.
 * What is on the screen, not how it got there: the panel keeps no copy to read, so the hash keeps the last primitive
 * drawn on each rectangle (a table of LNP_DH_N; one drawn over another's whole rectangle replaces it), each with the
 * CRC-32 of its content; the same screen drawn again, or one part of it redrawn the same (USB's battery, every 0.6 s),
 * leaves it as it was. Rows above lnp_dh_y0 (the header band: battery, USB, transport, TEST) are left out; a primitive
 * across it is clipped to its rows below.
 *   a primitive's CRC (zlib's): a blit [0x01, x, y, w, h (16 bits each, LE), its pixels as the panel gets them (16 bits
 *   LE)], a fill [0x02, x, y, w, h, the colour as passed (16 bits LE)]; y and h the clipped ones
 *   the screen's: zlib's CRC-32 over the table sorted by y, x, h, w, each entry [x, y, w, h (8 bits each), CRC (32, LE)]
 * Off (lnp_dh_on 0): nothing done, nothing counted. */
#ifndef LNP_DHASH_H
#define LNP_DHASH_H
#define LNP_DH_HDR 20u                                   /* (ui.c H_HEAD: the header band, STAGE's too) */
#define LNP_DH_N 32u
static uint32_t lnp_dh_draws, lnp_dh_ms;
static uint8_t lnp_dh_on, lnp_dh_y0 = LNP_DH_HDR, lnp_dh_n, lnp_dh_full;
static struct { uint8_t x, y, w, h; uint32_t c; } lnp_dh_t[LNP_DH_N];
static uint32_t lnp_dh_b(uint32_t c, const uint8_t *b, uint32_t n)   /* zlib's CRC-32, running (c: ~ the CRC so far) */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return c;
}
static void lnp_dh_reset(uint32_t y0)
{
    lnp_dh_draws = 0, lnp_dh_n = 0, lnp_dh_full = 0, lnp_dh_y0 = (uint8_t)y0, lnp_dh_on = 1;
}
static uint32_t lnp_dh_crc(void)
{
    uint32_t i, j, c = 0xFFFFFFFFu;
    uint8_t o[LNP_DH_N], b[8];
    for (i = 0; i < lnp_dh_n; i++) {                     /* (sorted: y, x, h, w) */
        uint32_t k = (uint32_t)lnp_dh_t[i].y << 24 | (uint32_t)lnp_dh_t[i].x << 16 | (uint32_t)lnp_dh_t[i].h << 8 |
                     lnp_dh_t[i].w;
        for (j = i; j && ((uint32_t)lnp_dh_t[o[j - 1u]].y << 24 | (uint32_t)lnp_dh_t[o[j - 1u]].x << 16 |
                          (uint32_t)lnp_dh_t[o[j - 1u]].h << 8 | lnp_dh_t[o[j - 1u]].w) > k; j--)
            o[j] = o[j - 1u];
        o[j] = (uint8_t)i;
    }
    for (i = 0; i < lnp_dh_n; i++) {
        j = o[i];
        b[0] = lnp_dh_t[j].x, b[1] = lnp_dh_t[j].y, b[2] = lnp_dh_t[j].w, b[3] = lnp_dh_t[j].h;
        b[4] = (uint8_t)lnp_dh_t[j].c, b[5] = (uint8_t)(lnp_dh_t[j].c >> 8);
        b[6] = (uint8_t)(lnp_dh_t[j].c >> 16), b[7] = (uint8_t)(lnp_dh_t[j].c >> 24);
        c = lnp_dh_b(c, b, 8u);
    }
    return ~c;
}
/* kind 1 a blit (px), 2 a fill (c); before the panel's own clipping, as called */
static void lnp_dh_prim(uint32_t kind, uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px, uint16_t c)
{
    uint8_t hd[11];
    uint32_t skip, i, k, crc;
    if (!lnp_dh_on || !w || !h || y + h <= lnp_dh_y0 || x >= 240u || y >= 240u)
        return;
    skip = y < lnp_dh_y0 ? lnp_dh_y0 - y : 0u;
    y += skip, h -= skip;
    if (w > 240u) w = 240u;
    if (h > 240u) h = 240u;
    hd[0] = (uint8_t)kind;
    hd[1] = (uint8_t)x, hd[2] = (uint8_t)(x >> 8), hd[3] = (uint8_t)y, hd[4] = (uint8_t)(y >> 8);
    hd[5] = (uint8_t)w, hd[6] = (uint8_t)(w >> 8), hd[7] = (uint8_t)h, hd[8] = (uint8_t)(h >> 8);
    hd[9] = (uint8_t)c, hd[10] = (uint8_t)(c >> 8);
    crc = lnp_dh_b(0xFFFFFFFFu, hd, kind == 1u ? 9u : 11u);
    if (kind == 1u)
        for (px += skip * w, i = 0; i < w * h; i++) {    /* (16 bits LE whatever the CPU) */
            hd[0] = (uint8_t)px[i], hd[1] = (uint8_t)(px[i] >> 8);
            crc = lnp_dh_b(crc, hd, 2u);
        }
    for (i = k = 0; i < lnp_dh_n; i++)                   /* (what it covers whole: gone) */
        if (!(lnp_dh_t[i].x >= x && lnp_dh_t[i].y >= y && lnp_dh_t[i].x + lnp_dh_t[i].w <= x + w &&
              lnp_dh_t[i].y + lnp_dh_t[i].h <= y + h))
            lnp_dh_t[k++] = lnp_dh_t[i];
    if (k == LNP_DH_N) {                                 /* (full: the oldest gone; said in SCREEN's draws, bit 31) */
        for (i = 1; i < LNP_DH_N; i++)
            lnp_dh_t[i - 1u] = lnp_dh_t[i];
        k--, lnp_dh_full = 1;
    }
    lnp_dh_t[k].x = (uint8_t)x, lnp_dh_t[k].y = (uint8_t)y, lnp_dh_t[k].w = (uint8_t)w, lnp_dh_t[k].h = (uint8_t)h;
    lnp_dh_t[k].c = ~crc;
    lnp_dh_n = (uint8_t)(k + 1u);
    lnp_dh_draws++;
    lnp_dh_ms = fm1_ms;
}
#endif
