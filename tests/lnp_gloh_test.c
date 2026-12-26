/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: GLO's help lines in one place (lnp_glo_help, lnp_pages.c), read by the FM-1 / SMK-37 drawing and by a
 * port (the VIBE's GLO, a phrase by each knob). The real firmware on the editor harness; built twice by run_tests.sh,
 * as the FM-1 ships and with the pads and faders (LNP_PADS, LNP_FADERS).
 *   1. every GLO page's graph, in the states that change its text (the pedal / control channel off, MULTI, PC off,
 *      a track on PLAY's channel), drawn into the canvas: its CRC as before the help went into a table (G[] below,
 *      taken from 57bde38's drawing). A text changed on purpose: run with -g and paste the new table
 *   2. lnp_glo_help: the lines in order, NULL after the last; a knob's lines (MIDI OPTIONS: one each; PLAY: QUANT two,
 *      COUNT IN two, DUCK none); the pedal's page has lines only while its channel is off;  a page without help none;
 *      INFO: its credits, and BETA's line (2.7)
 *      With LNP_GH_ALL (the port's build): a phrase for the knobs the FM-1 has none for, not drawn (x 0)
 *   3. LNP_COL_HOOK (a port's, defined before ui_draw.c): every column's label and value as drawn (GLO > PLAY) */
#define LNP_ATUN 1
#define LNP_VERSION "0.9"                                /* (2.2: INFO drawn with the version its table was taken with, not
                                                          * the development one that follows lnp_ver.h) */
#include <stdint.h>
#include <stdio.h>
static char col_l[4][16], col_v[4][16];                  /* 3. LNP_COL_HOOK (ui_draw.c draw_column): what a port reads */
#define LNP_COL_HOOK(c, label, val, unit, vc) col_hook(c, label, val)
static void col_hook(uint32_t c, const char *l, const char *v)
{
    if (c < 4u)
        snprintf(col_l[c], 16, "%s", l), snprintf(col_v[c], 16, "%s", v);
}
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_gloh: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static uint32_t crc_cv(void)
{
    return ~lnp_dh_b(0xFFFFFFFFu, (const uint8_t *)cv_px, cv_w * cv_h * 2u);
}
static uint32_t draw(uint32_t g)
{
    cv_begin(240, H_GRAPH, C_BLACK);
    lnp_on_graph(g);
    return crc_cv();
}
static void chans(uint32_t play, uint32_t ctl, uint32_t ped, uint32_t multi, uint32_t pc_off)
{
    lnp_play = (uint8_t)play, lnp_rctl = (uint8_t)ctl, lnp_pedset = (uint8_t)ped, lnp_multi = (uint8_t)multi;
    lnp_mpc_off = (uint8_t)pc_off;
    lnp_rmt_sync();
}
#define NS 6u
static void state(uint32_t s)                            /* 0 factory; 1 PEDAL off; 2 CTRL off (PEDAL SAME: off); 3 MULTI,
                                                          * PC off; 4 MULTI, T1 on PLAY's channel; 5 T2 on CTRL's */
{
    song.g[G_CH1] = 0, song.g[G_CH1 + 1] = 0, song.g[G_CH1 + 2] = 0, song.g[G_DRCH] = 0;
    if (s == 0u)
        chans(2, 1, 1, 0, 0);
    else if (s == 1u)
        chans(2, 1, 0, 0, 0);
    else if (s == 2u)
        chans(2, 0, 1, 0, 0);
    else if (s == 3u)
        chans(2, 1, 1, 1, 1);
    else if (s == 4u)
        chans(2, 1, 1, 1, 0), song.g[G_CH1] = 1;
    else
        chans(2, 5, 1, 0, 0), song.g[G_CH1 + 1] = 4, song.g[G_CH1 + 2] = 9;
}
static const uint8_t GS[] = {GR_LPLAY, GR_LVEL, GR_LMCH, GR_LMIDI, GR_LTCH, GR_LPED, GR_LRMT,
#if LNP_FADERS
                             GR_LFAD,
#endif
                             GR_LSETUP, GR_LSET2, GR_LUSB, GR_LINFO};
#define NG (sizeof GS)
#include "lnp_gloh_golden.h"                             /* G (as the FM-1 ships), GF (the faders); -g makes them */
#if LNP_FADERS
#define GOLD GF
#else
#define GOLD G
#endif

static void api(void)
{
    lnp_gh_t m;
    const char *s;
    uint32_t k, n;
    state(0);
    for (k = 0; k < 4u; k++) {                           /* MIDI OPTIONS: a line by each knob, in their order */
        s = lnp_glo_help(GR_LMIDI, k, &m);
        CHECK(s && m.knob == k && m.x == 14u && m.y == 4u + k * 18u, "MIDI OPTIONS line %u (%s, knob %u)", k,
              s ? s : "-", m.knob);
    }
    CHECK(!lnp_glo_help(GR_LMIDI, 4, &m), "MIDI OPTIONS: four lines");
    CHECK(!strcmp(lnp_glo_help(GR_LMIDI, 2, 0), "BEND: PITCH BEND RANGE"), "BEND's line, m left out");
    CHECK(lnp_glo_help(GR_LMIDI, 0, &m) && m.tone == 4u, "PC's line bright with the pedal channel");
    for (k = 0, n = 0; lnp_glo_help(GR_LPLAY, k, &m); k++)   /* PLAY: QUANT two, COUNT IN two, NOTES one (2.7), DUCK none */
        n += m.knob == 0u ? 1u : m.knob == 1u ? 16u : m.knob == 3u ? 256u : m.knob == 2u ? 4096u : 0u;
    CHECK(k == 4u + LNP_LOAD + LNP_GH_ALL && n == 2u + 32u + 4096u * LNP_LOAD + 256u * LNP_GH_ALL, "PLAY's lines by knob (%u lines, %x)", k, n);
#if LNP_GH_ALL
    for (k = 0, n = 0; (s = lnp_glo_help(GR_NONE, k, &m)) != 0; k++)   /* a port's: GLO's first page, a line a knob */
    {
        n |= 1u << m.knob;
        CHECK(m.x == 0u && strlen(s) <= 28u, "GLO 1's line %u (%s)", k, s);
    }
    CHECK(k == 4u && n == 15u, "GLO 1: CLICK, TUNE, SYNC, CLOCK (%u, %x)", k, n);
    for (k = 0, n = 0; (s = lnp_glo_help(GR_LVEL, k, &m)) != 0; k++)
        n |= m.knob < 4u ? 1u << m.knob : 0u;
    CHECK(n == 15u, "VELO: CURVE, MIN, MAX, ENGINE (%x)", n);
    for (k = 0, n = 0; (s = lnp_glo_help(GR_LMCH, k, &m)) != 0; k++)
        n |= m.knob < 4u ? 1u << m.knob : 0u;
    CHECK(n == 15u, "MIDI CHANNELS: PLAY, CTRL, PEDAL, MULTI (%x)", n);
#else
    CHECK(!lnp_glo_help(GR_NONE, 0, &m), "the FM-1's build: no port's lines");
#endif
    CHECK(!lnp_glo_help(GR_LPED, 0, &m), "the pedal's page: its list, no help, with its channel on");
    CHECK(!lnp_glo_help(GR_LTCH, 4, &m), "PLAYER CH: no taken channel, four lines");
    s = lnp_glo_help(GR_LTCH, 2, &m);
    CHECK(s && !strcmp(s, "P1-P3: THE 3 PRESET PLAYERS"), "PLAYER CH: the players said (%s)", s ? s : "-");
    CHECK(!lnp_glo_help(GR_LGRV, 0, &m) && !lnp_glo_help(GR_LFAD, 0, &m), "a page without help: none");
    s = lnp_glo_help(GR_LINFO, 0, &m);                   /* INFO: the credits, BETA */
    CHECK(s && !strcmp(s, "CREATED BY JIMMHY ARAYA") && lnp_glo_help(GR_LINFO, 4, &m) && !lnp_glo_help(GR_LINFO, 6, &m),
          "INFO's credits");
    s = lnp_glo_help(GR_LINFO, 5, &m);                   /* (2.7, Jim: saved data may not be kept) */
    CHECK(s && !strncmp(s, "BETA: ", 6) && m.x + text_w(&FONT_S, s) <= 226 && m.y + 14 <= 116, "INFO's BETA line, in the graph");
    state(1);
    s = lnp_glo_help(GR_LPED, 0, &m);
    CHECK(s && !strcmp(s, "PEDAL CH OFF") && m.knob == 0xFFu && lnp_glo_help(GR_LPED, 1, &m), "PEDAL CH OFF");
    CHECK(lnp_glo_help(GR_LMIDI, 0, &m) && m.tone == 1u, "PC's line dim without the pedal channel");
    state(3);
    s = lnp_glo_help(GR_LMCH, 1, &m);
    CHECK(s && !strncmp(s, "MULTI: PLAYER CH, GLO 6/", 24) && m.knob == 3u, "MIDI CHANNELS with MULTI (%s)", s ? s : "-");
    state(4);
    s = lnp_glo_help(GR_LTCH, 4, &m);
    CHECK(s && !strcmp(s, "P1 = PLAY CH: NO OWN INPUT"), "PLAYER CH: P1 on PLAY's channel (%s)", s ? s : "-");
    {                                                    /* (2.0 "sounds", coordinator 2026-12-17) no T1-T3 in GLO */
        uint32_t st, i, c;
        for (st = 0; st < NS; st++) {
            state(st);
            for (i = 0; i < NG; i++) {
                for (k = 0; (s = lnp_glo_help(GS[i], k, &m)) != 0; k++)
                    CHECK(!strstr(s, "T1") && !strstr(s, "T2") && !strstr(s, "T3") && !strstr(s, "TRACK"),
                          "no T1-T3 in GLO's help (%s)", s);
                memset(col_l, 0, sizeof col_l);
                lnp_columns(GS[i]);
                for (c = 0; c < 4u; c++)
                    CHECK(strcmp(col_l[c], "T1") && strcmp(col_l[c], "T2") && strcmp(col_l[c], "T3"),
                          "no T1-T3 in GLO's columns (graph %u: %s)", (unsigned)GS[i], col_l[c]);
            }
        }
    }
    state(0);
    memset(col_l, 0, sizeof col_l);
    lnp_quant = 0, lnp_cin = 1;
    lnp_columns(GR_LPLAY);
    CHECK(!strcmp(col_l[0], "QUANT") && !strcmp(col_l[1], "COUNT") && !strcmp(col_v[1], "1 BAR") &&
          !strcmp(col_l[3], "DUCK"), "the columns seen by LNP_COL_HOOK (%s %s / %s %s)", col_l[0], col_l[1], col_v[1],
          col_l[3]);
}

int main(int argc, char **argv)
{
    uint32_t i, s, h[NG][NS];
    int gen = argc > 1 && !strcmp(argv[1], "-g");
    harness_init();
    for (s = 0; s < NS; s++) {
        state(s);
        for (i = 0; i < NG; i++)
            h[i][s] = draw(GS[i]);
    }
    if (gen) {
        printf("static const uint32_t G%s[NG][NS] = {\n", LNP_FADERS ? "F" : "");
        for (i = 0; i < NG; i++) {
            printf("    {");
            for (s = 0; s < NS; s++)
                printf("0x%08Xu%s", h[i][s], s + 1u < NS ? ", " : "");
            printf("},\n");
        }
        printf("};\n");
        return 0;
    }
    for (i = 0; i < NG; i++)
        for (s = 0; s < NS; s++)
            CHECK(h[i][s] == GOLD[i][s], "graph %u in state %u drawn otherwise (0x%08X, was 0x%08X)", GS[i], s,
                  h[i][s], GOLD[i][s]);
    {                                                    /* (the states drew something different where they should) */
        uint32_t ped = 0, mch = 0;
        for (i = 0; i < NG; i++)
            ped = GS[i] == GR_LPED ? i : ped, mch = GS[i] == GR_LMCH ? i : mch;
        CHECK(h[ped][0] != h[ped][1], "the pedal's page the same with its channel off");
        CHECK(h[mch][0] != h[mch][3], "MIDI CHANNELS the same with MULTI");
    }
    api();
    {                                                    /* (2.4, QA M-1 on 8e960e58: GLO > SETUP's KNOB 4 "FACTORY" whole,
                                                          * fit cut it to 6 letters before measuring: "FACTOR") */
        char d[16];
        fit(d, "FACTORY", &FONT_S, 56);
        CHECK(!strcmp(d, "FACTORY"), "GLO SETUP's FACTORY drawn as %s", d);
    }
    if (fails)
        return 1;
    printf("lnp_gloh: ok (%u pages x %u states)\n", (unsigned)NG, NS);
    return 0;
}
