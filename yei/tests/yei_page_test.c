/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition (JJ, 25-Dec): the page of knobs stays when the sound or the synth changes (jr106.c jr_page_for).
 *   G-1  another sound of the same synth, every page: the same page and knob
 *   G-2  every synth to every other, every page: the page of the same kind (the table below), else the one it opens on
 *   G-3  every three: a synth without that page on the way does not lose it; a page chosen there does count
 *   G-4  PADS, PARA's list and the arpeggio's page stay; no page past a synth's last
 *   G-5  the knobs have the new sound's values and changing page or synth changes none
 *   G-6  J-PRO's KEYBOARD, a knob and pads: whichever moves, both read the same; every sound
 *   cc -O1 -w -pthread -DFELUCCA_JUNO=1 -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_page_test tests/yei_page_test.c -lm */
#define YEI_RENDER_LIB 1
#include "yei_render.c"
static int cfails;
#define CK(c, ...) do { int ok_ = !!(c); printf("yei page: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); cfails += !ok_; } while (0)
/* the first letter of each page's kind: Oscillators Filter Modulation Levels X(FX) - (its own); the page it opens on */
static const struct { uint8_t g; const char *pages; uint8_t first; } S[10] = {
    {YEI_GA, "OFX", 0}, {YEI_GM, "MOLFX", 1}, {YEI_GP, "MOFX", 1}, {YEI_GO, "-X", 0}, {YEI_GE, "LOF-M-X", 0}, {YEI_GZ, "MO--X", 0},
    {YEI_GH, "OMX", 0}, {YEI_GJ, "MOF-X", 0}, {YEI_GQ, "OMX", 0}, {YEI_GX, "MOFX", 1}};
static void go(uint32_t s, uint32_t pr) { yload(S[s].g * YEI_GSIZE + pr); fm1_ms += 40; jr_draw(); }
static void hand(uint32_t pg)                              /* as KNOB BANK goes round: by way of another one */
{
    jr_page = pg ? 0 : 1, jr_page_kind(jr_pn());        /* (jr_poll, every pass) */
    jr_page = (uint8_t)pg, jr_hot = 0, jr_draw();
}
static uint32_t want(uint32_t to, char kind)
{
    const char *q = kind == '-' ? 0 : strchr(S[to].pages, kind);
    return q ? (uint32_t)(q - S[to].pages) : S[to].first;
}

int main(void)
{
    uint32_t a, b, c, p, q, i, bad, n;
    static int16_t v[P_COUNT];
    ysetup();
    jr_pads = jr_pk = jr_plv = jr_arpg = 0;
    for (a = bad = 0; a < 10u; a++) {
        go(a, 0);
        bad += jr_npage(jr_pn()) != strlen(S[a].pages) || jr_pn()->page0 != S[a].first;
        for (p = 0; p < strlen(S[a].pages); p++) {
            hand(p);
            for (i = 0; i < 6u; i++) {
                go(a, 1u + i);
                bad += jr_page != p || jr_hot != 0;
            }
        }
    }
    CK(!bad, "G-1 another sound of the same synth (%u bad)", bad);
    for (a = bad = n = 0; a < 10u; a++)
        for (p = 0; p < strlen(S[a].pages); p++)
            for (b = 0; b < 10u; b++) {
                if (a == b)
                    continue;
                go(a, 0), hand(p), go(b, 1);
                n++;
                if (jr_page != want(b, S[a].pages[p]) || !jr_knob(jr_hot))
                    bad++, printf("  %s page %u -> %s page %u\n", yei_panel_for((uint8_t)YEI_GROUPS[S[a].g].engi)->logo, p + 1u, jr_pn()->logo, jr_page + 1u);
            }
    CK(!bad, "G-2 %u changes of synth: the same page (%u bad)", n, bad);
    for (a = bad = n = 0; a < 10u; a++)
        for (p = 0; p < strlen(S[a].pages); p++)
            for (b = 0; b < 10u; b++)
                for (c = 0; c < 10u; c++) {
                    if (a == b || b == c)
                        continue;
                    go(a, 0), hand(p), go(b, 1), go(c, 0);
                    n++;
                    bad += jr_page != want(c, S[a].pages[p]);
                    q = (p + 1u) % (uint32_t)strlen(S[b].pages);
                    go(a, 0), hand(p), go(b, 1);
                    if (jr_page == q)
                        continue;
                    hand(q), go(c, 0);
                    bad += jr_page != want(c, S[b].pages[q]);
                }
    CK(!bad, "G-3 %u by way of a third (%u bad)", n, bad);
    for (a = bad = 0; a < 10u; a++)
        for (b = 0; b < 10u; b++) {
            go(a, 0), jr_pads = 1, go(b, 1);
            bad += !jr_pads || (a != b && jr_page != jr_npage(jr_pn()) - 1u);
            jr_pads = 0, go(a, 0), hand(0), jr_plv = 1, go(b, 1);
            bad += !jr_plv || jr_page >= jr_npage(jr_pn());
            jr_plv = 0, go(a, 0), jr_arpg = 1, go(b, 1);
            bad += !jr_arpg || jr_page >= jr_npage(jr_pn());
            jr_arpg = 0;
        }
    CK(!bad, "G-4 PADS, PARA's list, ARP stay (%u bad)", bad);
    for (a = bad = 0; a < 10u; a++)
        for (b = 0; b < 10u; b++) {
            go(a, 2), hand(1), go(b, 3);
            memcpy(v, TSEL->p, sizeof v);
            for (p = 0; p < jr_npage(jr_pn()); p++)
                hand(p);
            bad += memcmp(v, TSEL->p, sizeof v) != 0;
            yload(S[a].g * YEI_GSIZE), yload(S[b].g * YEI_GSIZE + 3u);
            bad += memcmp(v, TSEL->p, sizeof v) != 0;
        }
    CK(!bad, "G-5 the new sound's values, none changed (%u bad)", bad);
    for (a = bad = n = 0; a < 1u; a++)     /* (0.9.10: J-MINI has the pads alone, as the original) */
        for (i = 0; i < yg_count(a ? YEI_GM : YEI_GP); i++)
            for (p = 0; p < 24u; p++) {
                char nm[JR_KN], s1[24];
                uint32_t k = 3, x, y;
                static uint32_t kb;                         /* J-PRO's pad */
                if (!p)
                    yload((a ? YEI_GM : YEI_GP) * YEI_GSIZE + i), jr_draw(), hand(a ? 3 : 2), memcpy(v, TSEL->p, sizeof v);
                for (q = 0; !a && !p && q < 32u; q++) {
                    const yei_pad_t *pd = q < 16u ? jr_pn()->pad : jr_pn()->pad2;
                    if (pd && (q & 15u) < 15u && pd[q & 15u].name && !strcmp(pd[q & 15u].name, "FLT KBD"))
                        kb = q;
                }
                fm1_ms += 200;
                if (p < 12u)
                    jr_turn(k, p < 6u ? 1 : -1);
                else if (a)
                    ymono_press(12 + (int)(p & 1u));
                else
                    jr_pn()->pad_press((int)kb);
                jr_kshow(k, nm, s1);
                if (a) {
                    x = (uint32_t)(ymono_lit(12) != 0) | (uint32_t)(ymono_lit(13) != 0) << 1;
                    y = !strcmp(s1, "OFF") ? 0 : !strcmp(s1, "1/3") ? 1 : !strcmp(s1, "2/3") ? 2 : !strcmp(s1, "FULL") ? 3 : 9;
                } else {
                    x = jr_pn()->pad_lit((int)kb) == 1;
                    y = !strcmp(s1, "FULL");
                }
                n++;
                bad += x != y;
                for (q = 0; q < P_COUNT; q++)
                    bad += q != (a ? (uint32_t)MINI_TRK : (uint32_t)PM_TRK) && v[q] != TSEL->p[q];
            }
    CK(!bad, "G-6 KEYBOARD, the knob and the pads the same, nothing else moved (%u turns and presses, %u bad)", n, bad);
    {   /* (JJ) the knob being turned is filled, and only it: a page at rest has none; 2 s and it is as the others, nothing more is drawn */
        uint32_t g, p, k, ok = 1, seen = 0;
        for (g = 0; g < (uint32_t)YEI_NPRESET / YEI_GSIZE; g++) {
            if (g == YEI_GU || !yg_count(g))
                continue;
            yload(g * YEI_GSIZE);
            jr_pads = jr_pk = jr_plv = jr_arpg = 0;
            for (p = 0; p < jr_npage(jr_pn()); p++) {
                jr_page = (uint8_t)p;
                ok &= jr_lit() == 8u;
                for (k = 0; k < 8u; k++) {
                    if (!jr_knob(k))
                        continue;
                    jr_turn(k, 1), ok &= jr_page == p ? jr_lit() == k : 1u;
                    fm1_ms += 1900, ok &= jr_page == p ? jr_lit() == k : 1u;
                    if (k & 1u)                         /* (the next one takes it at once, or it goes out) */
                        fm1_ms += 200, ok &= jr_lit() == 8u;
                    seen++, jr_page = (uint8_t)p;
                }
                fm1_ms += 2100;
            }
        }
        printf("yei page: the knob being turned is filled, for 2 s, on every page (%u knobs): %s\n", (unsigned)seen, ok ? "ok" : "FAIL");
        cfails += !ok;
    }
    printf("yei page: %s (%d FAIL)\n", cfails ? "FAILED" : "all ok", cfails);
    return cfails != 0;
}
