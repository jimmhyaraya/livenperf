/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition: the labels inside the PADS page's pads (0.9.4; jr106.c jr_center_pads).
 *   D-1  every label a pad can show, of every synth, both banks: each pad's own, each option it steps through, and the
 *        tables of options whole: every letter is in the face (tools/gen_aa_font.py N_CHARS), and no line is wider than
 *        26 px of the pad's 28
 *   D-2  drawn: with each of them, nothing of the text's colour on the pad's edge, some of it inside
 *   D-3  its colour, black or white, stands 3 to 1 at least from the pad's (each synth's, lit and dim)
 *   D-4  J-CZ1's 1+2' and 1+1': 1, + and the lower number on one middle
 * With a directory: the screens there. cc -O1 -w -pthread -Ibuild/gen -Ifirmware/src -Itests -o X tests/yei_padlabel_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei pads: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
static char seen[300][12];
static uint32_t nseen, wide, missing, edge;
static uint16_t swap(uint16_t v) { return (uint16_t)(v >> 8 | v << 8); }
static double lum(uint16_t v)
{
    double r = (v >> 11) / 31.0, g = (v >> 5 & 63) / 63.0, b = (v & 31) / 31.0;
    return 0.2126 * pow(r, 2.2) + 0.7152 * pow(g, 2.2) + 0.0722 * pow(b, 2.2);
}
static void label(const char *who, const char *s)
{
    char b[12], *w;
    uint32_t i;
    int32_t k[4];
    for (i = 0; i < nseen && strcmp(seen[i], s); i++)
        ;
    if (i < nseen)
        return;
    if (strlen(s) > 11u || nseen == NELEM(seen)) {
        missing++;
        return;
    }
    strcpy(seen[nseen++], s);
    if (jr_wave(0, -99, s, 0))
        return;
    for (i = 0; s[i]; i++)
        if (glyph_at(&AF_N, (uint8_t)s[i]) < 0)
            missing++, printf("  %s \"%s\": no '%c'\n", who, s, s[i]);
    if (s[0] == '1' && s[1] == '+')
        return;                                         /* (D-4) */
    strcpy(b, s);
    if ((w = strchr(b, ' ')))
        *w++ = 0;
    for (i = 0; i < 2u; i++) {
        const char *l = i ? w : b;
        if (!l)
            break;
        text_ink(&AF_N, l, k);
        if (k[2] - k[0] > 28 - (i || w) * 2 || (i && strchr(l, ' ')))
            wide++, printf("  %s \"%s\": %d px\n", who, s, (int)(k[2] - k[0]));
    }
}
int main(int argc, char **argv)
{
    uint32_t g, bank, p, k, i, x, y, low = 0, mid = 0, steps = 0;
    double worst = 99;
    ydir = argc > 1 ? argv[1] : ".";
    ysetup();
    for (g = 0; g < 11u; g++) {
        const yei_panel_t *pn;
        const yei_opt_t *o;
        yload(YG11[g] * YEI_GSIZE + (YG11[g] == YEI_GZ ? 0u : 1u));
        pn = jr_pn();
        for (o = pn->opt; o && o->name; o++)
            for (k = 0; k < NELEM(o->o) && o->o[k]; k++)
                label(pn->logo, o->o[k]);
        for (bank = 0; bank < (pn->pad2 ? 2u : 1u); bank++) {
            yload(YG11[g] * YEI_GSIZE + (YG11[g] == YEI_GZ ? 0u : 1u));
            jr_pshown = pn, jr_page = 2, jr_pads = 1, jr_hot = 0, jr_pp2 = (uint8_t)bank;
            ydraw();
            if (argc > 1) {
                char n[24];
                snprintf(n, sizeof n, "pads_%02u_%u", g, bank + 1u);
                yshot(n);
            }
            for (p = 0; p < 15u; p++)
                for (k = 0; k < 6u; k++) {
                    const yei_pad_t *pd = jr_pad_def(pn, p);
                    const char *s = pd->lab ? pd->lab : pd->name, *op = s ? jr_pad_opt(pn, pd, p) : 0;
                    int32_t x0 = (int32_t)(p % 8u) * 30 + 1, y0 = JR_HEAD_H + JR_BAND_HC + JR_PADS_TOP + (int32_t)(p / 8u) * JR_PADS_PITCH;
                    uint16_t bg;
                    uint32_t in = 0, out = 0;
                    double a, b, c1, c2;
                    if (!s)
                        break;
                    label(pn->logo, op ? op : s);
                    jr_pads = 1, jr_pp2 = (uint8_t)bank, jr_view_t = 0;       /* (J-CZ1's envelope pads open its page) */
                    ydraw(), steps++;
                    bg = host_screen[(uint32_t)(y0 + 2) * 240u + (uint32_t)x0 + 10u];
                    for (y = 0; y < JR_PAD_H; y++)
                        for (x = 0; x < JR_PAD_W; x++) {
                            int corner = (x < 6u || x >= JR_PAD_W - 6u) && (y < 6u || y >= JR_PAD_H - 6u);
                            if (host_screen[((uint32_t)y0 + y) * 240u + (uint32_t)x0 + x] == bg || corner)
                                continue;
                            in++;
                            out += x == 0u || y == 0u || x == JR_PAD_W - 1u || y == JR_PAD_H - 1u;
                        }
                    if (out || !in)
                        edge++, printf("  %s bank %u pad %u \"%s\": %u on the edge, %u inside\n", pn->logo, bank + 1u, p + 1u, op ? op : s, out, in);
                    a = lum(swap(bg));
                    c1 = 1.05 / (a + 0.05), c2 = (a + 0.05) / 0.05;     /* white on it, black on it */
                    {   uint32_t lit, c = jr_pad_col(pn, p, &lit);
                        uint8_t q[3];
                        int32_t j;
                        for (i = 0; i < 3u; i++) {
                            int32_t ch = (int32_t)(c >> (16u - 8u * i)) & 255;
                            for (j = 0; j * j < ch * 255; j++)
                                ;
                            q[i] = (uint8_t)j;
                        }
                        b = jr_pad_ink(q) == JR_BLACK ? c2 : c1;
                    }
                    if (b < worst)
                        worst = b;
                    if (b < 3)
                        low++, printf("  %s pad %u \"%s\": %.1f to 1 (the other %.1f)\n", pn->logo, p + 1u, op ? op : s, b, b == c1 ? c2 : c1);
                    jr_pad(p);
                    ysettle();
                }
        }
        jr_pp2 = 0;
    }
    CK(!missing && !wide, "D-1 %u labels: every letter in the face, no line over 26 px, a single one 28, drawn in 26 (%u, %u)", nseen, missing, wide);
    CK(!edge, "D-2 %u pads drawn, each with its label inside it (%u bad)", steps, edge);
    CK(!low, "D-3 the label against its pad: %.1f to 1 at the least", worst);
    {
        static const char *const T[4] = {"1", "+", "2", "1"};
        int32_t m[4], kk[4];
        for (i = 0; i < 4u; i++) {
            int32_t at = ink_in(&AF_N, T[i], JR_PAD_W);
            text_ink(&AF_N, T[i], kk);
            m[i] = 2 * at + kk[0] + kk[2];
            mid += abs(m[i] - JR_PAD_W) > 1;
        }
        text_ink(&AF_N, "2'", kk);
        CK(!mid && ink_in(&AF_N, "2", JR_PAD_W) + kk[2] <= 27, "D-4 J-CZ1's 1+2', 1+1': the three on the pad's middle (%d %d %d %d of 28)", (int)m[0], (int)m[1], (int)m[2], (int)m[3]);
    }
    printf("yei pads: %s\n", cfails ? "FAILED" : "all ok");
    return cfails != 0;
}
