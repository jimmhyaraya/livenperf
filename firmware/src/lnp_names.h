/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 1.1 (Jim 2026-12-11): GLO > SETUP NAMES, SONGS or BANKS. With BANKS every word drawn is said the other
 * way, once, where it is drawn (gfx.c cv_text, text_w; the messages too): SONG -> BANK, SONGS -> BANKS, SETLIST ->
 * LIST, S01 -> B01. Whole words only; a text starting with \1 is drawn as it is (the \1 left out). Kept in the
 * settings' side record (ui.c side_rec_t) */
static uint8_t lnp_banks;
#define LNX_MK 0x4Eu
static void lnx_put(uint8_t *b) { b[0] = LNX_MK, b[1] = lnp_banks, b[2] = b[3] = 0; }
static void lnx_take(const uint8_t *b)
{
    if (b[0] == LNX_MK && b[1] < 2u)
        lnp_banks = b[1];
}
static int lnx_al(char c) { return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'); }
static int lnx_is(const char *s, uint32_t n, const char *w)   /* s's n letters are the word w */
{
    uint32_t i;
    for (i = 0; i < n && w[i] == s[i]; i++)
        ;
    return i == n && !w[n];
}
static const char *lnp_names(const char *s)
{
    static char o[2][64];
    static uint32_t r;
    char *b;
    uint32_t i = 0, n = 0, w, k;
    if (s[0] == '\1')
        return s + 1;
    if (!lnp_banks)
        return s;
    for (k = 0; s[k] && s[k] != 'S'; k++)                /* (most texts: no S, as they are) */
        ;
    if (!s[k])
        return s;
    b = o[r++ & 1u];
    while (s[i]) {
        const char *t = 0;
        for (w = i; lnx_al(s[w]); w++)
            ;
        if (w == i) {
            w = i + 1u;
        } else if (lnx_is(s + i, w - i, "SONG")) {
            t = "BANK";
        } else if (lnx_is(s + i, w - i, "SONGS")) {
            t = "BANKS";
        } else if (lnx_is(s + i, w - i, "SETLIST")) {
            t = "LIST";
        } else if (w - i == 3u && s[i] == 'S' && s[i + 1u] >= '0' && s[i + 1u] <= '9' && s[i + 2u] >= '0' &&
                   s[i + 2u] <= '9') {
            b[n < sizeof o[0] - 1u ? n++ : n] = 'B';
            i++;
        }
        if (t) {
            while (*t && n + 1u < sizeof o[0])
                b[n++] = *t++;
            i = w;
        }
        while (i < w && n + 1u < sizeof o[0])
            b[n++] = s[i++];
        if (n + 1u >= sizeof o[0])
            return s;                                    /* (too long to say again: as it is) */
    }
    b[n] = 0;
    return b;
}
