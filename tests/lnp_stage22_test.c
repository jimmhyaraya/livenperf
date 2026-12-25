/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.2 (ux/lectura-1m/regla-lectura-1m-es.txt 11-13, Jim 2026-12-18 22:09): STAGE read at 1 metre, on the
 * real firmware (the editor's harness; -DBOARD_SMK37=1 the SMK-37's):
 *   1. the bank's name 30 px in its colour; "100 BPM" white; the key and PRESET n/N right of the name
 *   2. the preset in the amber band 54..101, black letters 40 px; the engine and the next preset under it (107)
 *   3. the four knobs under them: FILTER SPACE DUST PUNCH in their colours (124), the bars 140..145, PUNCH's effect
 *   4. the bank line 158..177: the previous bank left, the next right, each filled in its colour; FIRST BANK / LAST
 *      BANK outlined at the ends
 *   5. no bulb's line: a tip goes in the footer (224), nothing between the drums and it; the drums' row: no square
 *      stopped, the green triangle while they play
 *   6. the presets' list (2.2, Jim: the wheel's fourth detent in a row; the first three keep the band): the marked row
 *      in the band 85..113, the knobs gone, back after 1 s
 *   7. SHOW: the tempo white, 20 px, right of the bank; PCH DRP LAT as three boxes (lit filled, off outlined); the
 *      help HOME: BANK ORDER alone at 229; a notice over the drums' row
 *   8. the banks' eight colours: 4.5:1 or more on black (the floor for the big name, rule 10); nothing cut
 *   9. (UX 14) the SMK only: the pads' mode at 10 px, right, y 210 (Show: in the footer's row); none on the FM-1
 *  10. (2.3) the lists BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER: the marked row 26 px, its name 20 px tall, never cut
 *  11. (2.7) the pads' ENGINE mark: a purple dot right of the preset's name (the boards with pads)
 *   lnp_stage22_test shots DIR: the screens as PPM images */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#define LNP_CUT_CHECK 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_stage22: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)

static int px_is(int32_t x, int32_t y, uint16_t c) { uint16_t q = screen[y * 240 + x]; return q == c || q == swap16(c); }
static uint32_t count(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* pixels of colour c in the box */
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += px_is(x, y, c);
    return n;
}
static uint32_t ink(int32_t x0, int32_t y0, int32_t x1, int32_t y1)    /* pixels not black */
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            n += !px_is(x, y, C_BLACK);
    return n;
}
/* this text drawn kx x ky (capitals' top y) at x: its pixels on the screen (and some) */
static int text_at(const char *s, int32_t x, int32_t y, uint16_t c, uint32_t kx, uint32_t ky)
{
    int32_t i, j, n = 0, ok = 1;
    cv_begin(240, 60, C_BLACK);
    lnp_textk(x, 10 + 2 * (int32_t)ky, s, RGB(8, 200, 8), kx, ky);   /* (a mark: black letters too) */
    for (j = 0; j < 60; j++)
        for (i = 0; i < 240; i++)
            if (cv_px[j * 240 + i] != C_BLACK) {
                int32_t yy = y - 2 * (int32_t)ky - 10 + j;
                n++;
                ok &= yy >= 0 && yy < 240 && px_is(i, yy, c);
            }
    return ok && n > 10;
}
static void stage(void) { lnp_stage = 1, ui.home = 0, ui.menu = 0, ui.msg_t = 0, ui.force = 1; frames(4); ui.msg_t = 0; ui.force = 1; frames(2); }
static void ppm(const char *dir, const char *name)
{
    char path[512];
    FILE *f;
    unsigned i;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    if (!(f = fopen(path, "wb")))
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t q = swap16(screen[i]);
        uint8_t rgb[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)(((q >> 5) & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static double lum565(uint16_t c)                         /* WCAG's relative luminance of an RGB565 colour */
{
    double v[3] = {(c >> 11) * 255.0 / 31.0, ((c >> 5) & 63) * 255.0 / 63.0, (c & 31) * 255.0 / 31.0}, l[3];
    int i;
    for (i = 0; i < 3; i++) {
        v[i] /= 255.0;
        l[i] = v[i] <= 0.03928 ? v[i] / 12.92 : pow((v[i] + 0.055) / 1.055, 2.4);
    }
    return 0.2126 * l[0] + 0.7152 * l[1] + 0.0722 * l[2];
}
static void bank_line(const char *when, int32_t at, int32_t y)   /* 4. the line as the list says */
{
    int32_t side;
    for (side = 0; side < 2; side++) {
        int32_t i = side ? at + 1 : at - 1, x0 = side ? 121 : 2;
        if (i < 0 || i >= (int32_t)lnp_set.n) {
            const char *t = side ? "LAST BANK" : "FIRST BANK";
            CHECK(px_is(x0 + 58, y, C_DIM) && px_is(x0 + 58, y + 19, C_DIM) && px_is(x0, y + 10, C_DIM) &&
                  px_is(x0 + 116, y + 10, C_DIM) && px_is(x0 + 58, y + 10, C_BLACK) &&
                  text_at(t, x0 + 58 - text_w(&FONT_S, t) / 2, y + 5, C_DIM, 1, 1),
                  "%s: the bank line's %s box: %s, outlined", when, side ? "right" : "left", t);
        } else {
            uint16_t c = LNP_SCOL[lnp_song_col(lnp_set.slot[i])];
            char nm[13], b[20];
            lnp_name(lnp_set.slot[i], nm);
            lnp_fitn(nm, 12);
            snprintf(b, sizeof b, side ? "%s >" : "< %s", nm);
            CHECK(count(x0 + 1, y + 1, x0 + 116, y + 19, c) > 1200u && text_at(b, x0 + 58 - text_w(&FONT_S, b) / 2, y + 5,
                  C_BLACK, 1, 1), "%s: the bank line's %s box: \"%s\" in black on its bank's colour", when,
                  side ? "right" : "left", b);
        }
    }
}

int main(int argc, char **argv)
{
    uint32_t i, n;
    int32_t at;
    const char *shots = argc > 2 && !strcmp(argv[1], "shots") ? argv[2] : 0;
    harness_init();
    frames(10);
#if BOARD_SMK37
    frames(30);                                          /* (the guide closed: PATCH + PARA) */
    if (lnp_gd) {
        bdown(B_HOME); frames(1); bdown(B_SAVE); frames(2); bup(B_SAVE); bup(B_HOME); frames(4);
    }
#endif
    lnp_gd = 0;
    if (lnp_cur == LNP_NONE || lnp_set.n < 3u) {         /* (three banks in the list: a first, a middle, a last) */
        for (i = 1; lnp_set.n < 3u && i < 4u; i++)
            if (!lnp_used(i))
                lnp_put(i, 1), lnp_set_add(i);
        lnp_set_save();
    }
    if (lnp_cur == LNP_NONE || lnp_at(lnp_cur, lnp_spos) != 0)
        lnp_load_now(lnp_set.slot[0]), lnp_spos = 0;
    frames(5);
    lnp_tips = 0;
    song.g[G_BPM] = 100;
    stage();
    at = lnp_at(lnp_cur, lnp_spos);
    CHECK(lnp_set.n >= 3u && at == 0, "the first of three banks on STAGE (%d of %u)", at, lnp_set.n);
    if (shots)
        ppm(shots, "stage-first");

    /* 1. the bank's name in its colour, the white tempo */
    {
        uint16_t bc = LNP_SCOL[lnp_song_col(lnp_cur)];
        char nm[13], b[16];
        lnp_name(lnp_cur, nm);
        int32_t rw;
        snprintf(b, sizeof b, "PRESET %u/%u", lnp_list_pos(lnp_place) + 1u, lnp_nsounds());
        rw = text_w(&FONT_S, b) > 72 ? text_w(&FONT_S, b) : 72;   /* (and "C MAJ 4/4") */
        n = lnp_kfit(nm, 236 - rw - 14, 3);
        CHECK(count(6, 19, 140, 49, bc) > 300u && count(6, 0, 240, 19, bc) + count(6, 49, 240, 54, bc) == 0u,
              "1. the bank's name 30 px (19..48) in its colour (%u px)", count(6, 19, 140, 49, bc));
        CHECK(n >= 2u && text_at(nm, 6, 19, bc, n, 3), "1. the bank's name \"%s\" 30 px, %ux wide, from x 6 y 19", nm, n);
        snprintf(b, sizeof b, "%d BPM", song.g[G_BPM]);
        CHECK(count(100, 2, 216, 14, C_WHITE) > 40u,
              "1. \"%s\" in white (%u px)", b, count(100, 2, 216, 14, C_WHITE));
        snprintf(b, sizeof b, "PRESET %u/%u", lnp_list_pos(lnp_place) + 1u, lnp_nsounds());
        CHECK(text_at(b, 236 - text_w(&FONT_S, b), 36, C_GRAY, 1, 1), "1. %s at 10 px, right, y 36", b);
    }
    /* 2. the band, the engine's line */
    CHECK(count(0, 54, 240, 102, C_AMB) > 6000u && px_is(120, 55, C_AMB) && px_is(2, 100, C_AMB) &&
          count(0, 58, 240, 98, C_BLACK) > 600u && !count(8, 54, 232, 58, C_BLACK) && !count(8, 98, 232, 102, C_BLACK),
          "2. the amber band 54..101, black letters (%u amber, %u black)", count(0, 54, 240, 102, C_AMB),
          count(0, 58, 240, 98, C_BLACK));
    {
        char nm[16], eng[10];
        lnp_lbl_n = 12;
        lnp_place_info(lnp_place, nm, eng);
        lnp_lbl_n = 8;
        lnp_fitn(nm, 12);
        n = lnp_kfit(nm, 232, 3);
        CHECK(n >= 2u && text_at(nm, 120 - text_w(&FONT_S, nm) * (int32_t)n / 2, 58, C_BLACK, n, 4),
              "2. the preset \"%s\" 40 px tall, %ux wide, centred, from y 58", nm, n);
        eng[9] = 0;
        CHECK(text_at(eng, 6, 107, C_DIM, 1, 1), "2. the engine %s, 10 px, dim, y 107", eng);
    }
    /* 3. the knobs */
    {
        static const char *const KN[4] = {"FILTER", "SPACE", "DUST", "PUNCH"};
        for (i = 0; i < 4u; i++)
            CHECK(text_at(KN[i], 4 + 60 * (int32_t)i, 124, TE_COL[i], 1, 1), "3. %s at x %u y 124 in its colour", KN[i],
                  4 + 60 * i);
        CHECK(count(64, 140, 116, 146, RGB(48, 32, 8)) + count(64, 140, 116, 146, TE_COL[1]) == 52u * 6u,
              "3. SPACE's bar 52 x 6 at y 140");
    }
    /* 4. the bank line, first, middle, last */
    bank_line("the first bank", 0, 158);
    lnp_step(1); frames(5); stage();
    if (shots)
        ppm(shots, "stage-middle");
    CHECK(lnp_at(lnp_cur, lnp_spos) == 1, "the middle bank (%d)", lnp_at(lnp_cur, lnp_spos));
    bank_line("the middle bank", 1, 158);
    CHECK(count(6, 19, 140, 49, LNP_SCOL[lnp_song_col(lnp_cur)]) > 300u, "1. the middle bank's name in its colour");
    while (lnp_at(lnp_cur, lnp_spos) + 1 < (int32_t)lnp_set.n)
        lnp_step(1), frames(5);
    stage();
    bank_line("the last bank", (int32_t)lnp_set.n - 1, 158);
    /* 5. no bulb's line; the drums */
    CHECK(ink(0, 178, 240, 186) == 0u && ink(0, 208, 240 - (BOARD_SMK37 ? 120 : 0), 220) == 0u, "5. nothing between the "
          "bank line and the drums, the drums and the footer (stopped: no beat; the SMK: its pads' mode, right)");
#if BOARD_SMK37
    {   /* 9. (UX 14) the SMK's pads' mode, right, y 210: STAGE mid tone, another in full colour; Show: in the footer */
        static const char *const PM[5] = {"STAGE", "PLAY", "PRESETS", "BANKS", "ENGINE"};
        uint8_t m0 = lnp_smk_play;
        char b[16];
        for (i = 0; i < 5u; i++) {
            uint16_t c = i == 0u ? RGB(181, 113, 33) : i == 1u ? RGB(60, 220, 120) : i == 2u ? C_AMB :
                         i == 4u ? RGB(190, 120, 255) : LNP_SCOL[lnp_song_col(lnp_cur)];
            lnp_smk_play = (uint8_t)i, ui.force = 1, frames(2);
            snprintf(b, sizeof b, "PADS %s", PM[i]);
            CHECK(text_at(b, 236 - text_w(&FONT_S, b), 210, c, 1, 1) && count(236 - text_w(&FONT_S, b) - 14, 210,
                  236 - text_w(&FONT_S, b) - 5, 219, c) == 64u, "9. the SMK: \"%s\" and its icon, right, y 210", b);
            if (shots && i == 4u)
                ppm(shots, "stage-pads-engine");
        }
        lnp_smk_play = m0, ui.force = 1, frames(2);
    }
#else
    CHECK(ink(0, 208, 240, 220) == 0u, "9. the FM-1: no pads' mode line");
#endif
#if LNP_PADS
    {   /* 11. (2.7, UX) the ENGINE pads moved the sound: a purple dot of 8 px in a black edge, 6 px right of the name, at its
         * capitals' middle, in the band (STAGE, Show) and in the list's marked row; every factory preset's name leaves it
         * the room, and a USER sound's of 12 wide letters at a place of two figures */
        const uint16_t PU = RGB(190, 120, 255);
        const uint32_t pl0 = lnp_place;
        lnp_snd_t *d = (lnp_snd_t *)(uintptr_t)&lnp_song(lnp_cur)->snd[lnp_place], keep = *d;
        uint32_t e, pi, v, wide = 0, m0 = lnp_eg.n;
        char nm[16], eng[10];
        stage();
        lnp_stage_draw();
        CHECK(count(0, 54, 240, 114, PU) == 0u, "11. nothing moved: no dot");
        CHECK(!up_store(50, "WWWWWWWWWWWW") && !up_store(51, "MW MW MW MWM"), "11. the USER sounds stored");
        for (e = 0; e <= NENGINES; e++) {
            if (e == NENGINES) {                         /* the USER sounds, on the bank's last place */
                *d = keep, lnp_place = (uint8_t)lnp_place_of(lnp_nsounds() - 1u);
                d = (lnp_snd_t *)(uintptr_t)&lnp_song(lnp_cur)->snd[lnp_place], keep = *d;
                CHECK(lnp_place >= 9u, "11. a place of two figures (%u)", lnp_place + 1u);
            }
            for (pi = 0; e == NENGINES ? pi < 2u : !ENG_HIDDEN(e) && !ENG_LACK(e) && pi < ENGINES[e]->npresets; pi++)
                for (v = 0; v < 3u; v++) {               /* 0 STAGE, 1 Show, 2 the list */
                    int32_t x, y, x0 = 240, x1 = 0, y0 = 240, y1 = 0, nx = 0, mid = v == 2u ? 99 : 78, big;
                    d->kind = LNP_SND_PART, d->engine = (uint8_t)e, d->preset = (uint8_t)pi, d->user = 0, d->name[0] = 0;
                    if (e == NENGINES)
                        d->engine = 0, lnp_su_set(d, 51u + pi);
                    lnp_show = v == 1u, lnp_sndl_until = v == 2u ? (fm1_ms + 900u) | 1u : 0u;
                    lnp_eg.n = 1, ui.force = 1, lnp_stage_draw();
                    lnp_lbl_n = 12, lnp_place_info(lnp_place, nm, eng), lnp_lbl_n = 8;
                    for (y = 54; y < 114; y++)
                        for (x = 0; x < 240; x++)
                            if (px_is(x, y, PU))
                                x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
                    for (y = v == 2u ? 86 : 55; y < (v == 2u ? 112 : 101); y++)
                        for (x = 4; x < x0; x++)
                            if (x < x0 - 1 && px_is(x, y, C_BLACK) && x > nx)
                                nx = x;
                    big = count(x0, y0, x1 + 1, y1 + 1, PU) == 52u && x1 - x0 == 7 && y1 - y0 == 7;
                    CHECK(big && y0 == mid - 4 && x0 - nx - 2 >= 6 && x0 - nx - 2 <= 10 && x1 < (v == 2u ? 236 -
                          text_w(&FONT_S, "KEYS") - 4 : 237), "11. %s, view %u: the dot %d..%d, %d..%d, the name to %d", nm,
                          (unsigned)v, x0, x1, y0, y1, nx);
                    CHECK(px_is(x0 - 1, mid, C_BLACK) && px_is(x1 + 1, mid, C_BLACK) && px_is(x0 + 3, y0 - 1, C_BLACK) &&
                          px_is(x0 + 3, y1 + 1, C_BLACK) && px_is(x0, y0, C_BLACK) == px_is(x1, y1, C_BLACK) &&
                          !px_is(x1 + 2, mid, C_BLACK), "11. %s, view %u: the black edge", nm, (unsigned)v);
                    if (e == NENGINES)
                        CHECK(str_len(nm) >= 10u, "11. the USER sound's name whole (%s)", nm);
                    if (text_w(&FONT_S, nm) >= (int32_t)wide) {
                        static const char *const F[3] = {"engine-dot-stage", "engine-dot-show", "engine-dot-list"};
                        if (v == 0u)
                            wide = (uint32_t)text_w(&FONT_S, nm);
                        if (shots)
                            ppm(shots, F[v]);
                    }
                }
        }
        *d = keep, lnp_place = (uint8_t)pl0, lnp_eg.n = (uint8_t)m0, lnp_show = 0, lnp_sndl_until = 0;
        lnp_stage_draw();
        CHECK(count(0, 54, 240, 114, PU) == 0u, "11. given back: drawn again without it");
        ui.force = 1, frames(2);
    }
#endif
    CHECK(ink(222, 186, 240, 206) == 0u, "5. the drums' row, stopped: no square");
    lnp_tips = 1;
    lnp_set.rsv[2] &= (uint8_t)~LNP_R2_ALLS;
    ui_input_ms = fm1_ms;
    fm1_ms += 21000;
    ui.force = 1, frames(3);
    if (shots)
        ppm(shots, "stage-tip");
    CHECK(lnp_tip_on && count(0, 160, 240, 220, RGB(58, 46, 10)) == 0u && count(0, 160, 240, 220, RGB(255, 226, 120)) == 0u,
          "5. a tip: no bulb's band");
    CHECK(count(0, 222, 240, 236, C_DIM) > 40u, "5. the tip in the footer, dim");
    lnp_tips = 0, ui.force = 1, frames(2);
    lnp_scn[lnp_scene % LNP_SCN].drum |= 1u;
    lnp_drmute = 0;
    song.playing = 1, ui.force = 1, frames(2);
    CHECK(lnp_drums_muted() || count(220, 186, 240, 206, RGB(60, 220, 120)) > 20u, "5. the drums playing: the green triangle");
    song.playing = 0, ui.force = 1, frames(2);
    CHECK(ink(222, 186, 240, 206) == 0u, "5. stopped again: nothing");
    /* 6. the presets' list */
    stage();
    for (i = 0; i < 3u; i++) {                           /* (2.2, Jim: three detents in a row, each a preset, big) */
        ENC_ADD(EN_SELECT, 1), frames(3);
        CHECK(!lnp_snd_listing() && count(0, 54, 240, 102, C_AMB) > 6000u, "6. detent %u in a row: the band still", i + 1u);
    }
    ENC_ADD(EN_SELECT, 1), frames(3);
    if (shots)
        ppm(shots, "stage-list");
    CHECK(lnp_snd_listing(), "6. the fourth detent: the list");
    CHECK(count(0, 85, 240, 114, C_AMB) > 3000u && count(0, 54, 240, 85, C_AMB) == 0u && px_is(236, 100, C_AMB),
          "6. the marked row: the band 85..113 (%u)", count(0, 85, 240, 114, C_AMB));
    CHECK(count(0, 120, 240, 150, TE_COL[0]) == 0u && count(0, 150, 240, 152, C_BLACK) == 480u, "6. the knobs gone under "
          "the list");
    CHECK(ink(0, 121, 240, 133) > 40u && ink(0, 135, 240, 147) > 40u, "6. the two rows under the marked one drawn "
          "(QA V22-SMK-01: %u, %u)", ink(0, 121, 240, 133), ink(0, 135, 240, 147));
    bank_line("the list", (int32_t)lnp_set.n - 1, 158);
    {
        uint32_t s = lnp_list_pos(lnp_place);
        char num[4];
        snprintf(num, sizeof num, "%u", lnp_place_of(s) + 1u);
        CHECK(text_at(num, 6, 89, C_BLACK, 2, 2), "6. the marked row's number, 20 px");
    }
    fm1_ms += 1200, ui.force = 1, frames(3);
    CHECK(!lnp_snd_listing() && count(0, 54, 240, 102, C_AMB) > 6000u, "6. 1 s on: the band again");
    /* 7. SHOW */
    lnp_show = 1, lnp_show_list = 0, lnp_cue = LNP_NONE;
    stage();
    {
        char b[8];
        snprintf(b, sizeof b, "%d", song.g[G_BPM]);
        CHECK(text_at(b, 206 - 2 * text_w(&FONT_S, b), 24, C_WHITE, 2, 2) && text_at("BPM", 236 - 24, 34, C_GRAY, 1, 1),
              "7. SHOW: the tempo white, 20 px, right of the bank");
        CHECK(text_at("SHOW", 44, 4, RGB(255, 60, 60), 1, 1), "7. SHOW in the header");
    }
    CHECK(text_at(BOARD_SMK37 ? "PATCH: BANK ORDER" : "HOME: BANK ORDER", BOARD_SMK37 ? 4 :
                  120 - text_w(&FONT_S, lnp_bw("HOME: BANK ORDER")) / 2, 229, C_DIM, 1, 1),
          "7. SHOW: HOME: BANK ORDER at y 229 (the SMK: left, its pads' mode right)");
#if BOARD_SMK37
    {
        const char *pm = lnp_smk_play == 0u ? "STAGE" : lnp_smk_play == 1u ? "PLAY" : lnp_smk_play == 2u ? "PRESETS" :
                         lnp_smk_play == 3u ? "BANKS" : "ENGINE";
        CHECK(text_at(pm, 236 - text_w(&FONT_S, pm), 229, lnp_smk_play == 0u ? RGB(181, 113, 33) : lnp_smk_play == 2u ?
                      C_AMB : lnp_smk_play == 4u ? RGB(190, 120, 255) : lnp_smk_play == 1u ? RGB(60, 220, 120) :
                      LNP_SCOL[lnp_song_col(lnp_cur)], 1, 1), "9. SHOW, the SMK: the pads' mode %s right of the help", pm);
        if (lnp_set.n > 1u) {                            /* (Auditor M1 on f7529e87: NEXT: and the pads' mode apart) */
            char nb[24];
            uint32_t sv = lnp_smk_play;
            lnp_smk_play = 2u;                           /* (PRESETS, the widest word) */
            lnp_cue = lnp_set.slot[lnp_set.slot[0] == lnp_cur ? 1 : 0];
            str_cpy(nb, "NEXT: ", sizeof nb);
            lnp_name(lnp_cue, nb + 6);
            ui.force = 1, ui_frame();                    /* (drawn as cued; stopped, lnp_poll would take the cue) */
            CHECK(text_at(nb, 4, 229, C_HI, 1, 1) && text_at("PRESETS", 236 - text_w(&FONT_S, "PRESETS"), 229, C_AMB, 1, 1),
                  "9. SHOW, the SMK, a bank cued: %s left, PRESETS right, apart", nb);
            lnp_cue = LNP_NONE, lnp_smk_play = sv, ui.force = 1, frames(2);
        }
    }
#endif
    bank_line("SHOW", lnp_at(lnp_cur, lnp_spos), 153);
    lnp_pon = 1, ui.force = 1, frames(2);
    if (shots)
        ppm(shots, "show-pch");
    CHECK(count(3, 202, 77, 225, RGB(255, 60, 60)) > 900u && text_at("PCH", 2 + 38 - 24, 204, C_BLACK, 2, 2),
          "7. PCH lit: filled, black letters 20 px");
    CHECK(px_is(82 + 38, 201, C_GRAY) && px_is(82, 213, C_GRAY) && px_is(84, 213, C_BLACK) && text_at("DRP", 82 + 38 - 24, 204, C_GRAY, 2, 2),
          "7. DRP off: outlined");
    lnp_pon = 0;
    ui_message("FIRST BANK"), ui.force = 1, frames(1);
    CHECK(px_is(120, 177, C_WHITE) && count(3, 202, 77, 225, C_WHITE) == 0u, "7. a notice over the drums' row, the "
          "boxes seen");
    ui.msg_t = 0, lnp_show = 0, stage();
    /* 8. the colours' floor, nothing cut */
    for (i = 0; i < 8u; i++) {
        double r = (lum565(LNP_SCOL[i]) + 0.05) / 0.05;
        CHECK(r >= 4.5, "8. bank colour %u: %.2f:1 on black, under the floor 4.5:1", i, r);
    }
    {
        static const char *const NM[] = {"W", "BRASS", "MY ATUN", "STRINGSX", "ABCDEFGHI", "ABCDEFGHIJKL"};
        for (i = 0; i < sizeof NM / sizeof NM[0]; i++) {
            uint32_t kb = lnp_kfit(NM[i], 236 - 88 - 14, 3), kp = lnp_kfit(NM[i], 232, 3);
            CHECK(kb >= 1u && kp >= 1u && (strlen(NM[i]) > 5u || kb == 3u) && (strlen(NM[i]) > 8u || kb >= 2u) &&
                  (strlen(NM[i]) > 9u || kp == 3u) && kp >= 2u, "8. \"%s\": the bank %ux, the preset %ux", NM[i], kb, kp);
        }
    }
    for (i = 0; i < lnp_nsounds(); i++) {                /* (every preset of the bank, big and in the list) */
        lnp_play_place(lnp_place_of(i));
        ui.force = 1, frames(2);
    }
    CHECK(!lnp_ncut, "8. nothing cut on STAGE (%u)", lnp_ncut);
    /* 10. (2.3, Jim: as STAGE's list) the four lists' marked row: a box 26 px tall, its name 20 px tall (black on
     *     amber), the others as before; a name of 12 wide letters: narrower, never cut, nothing over the row's marks */
    {
        static const uint32_t G[] = {GR_LSND, GR_LLIB, GR_BROWSE, GR_LSET};
        static const char *const GN[] = {"BANK PRESETS", "BANKS", "ALL PRESETS", "BANK ORDER"};
        uint32_t g, pass;
        lnp_song_t *ws = lnp_wget(lnp_cur);
        memcpy(ws->name, "WWWWWWWWWWWW", 12);            /* (12 wide letters: BANKS, BANK ORDER) */
        CHECK(lnp_wput(lnp_cur) == 0, "10. the bank renamed");
        lnp_bsel = 0;
        for (pass = 0; pass < 2u; pass++)
            for (g = 0; g < 4u; g++) {
                int32_t x, y, top = -1, bot = -1, bt = -1, bb = -1;
                lnp_open_graph(G[g]);
                if (G[g] == GR_LLIB)
                    lnp_slot = lnp_cur;
                if (G[g] == GR_LSET)
                    lnp_pos = (uint32_t)lnp_at(lnp_cur, lnp_spos);
                if (G[g] == GR_BROWSE)
                    lnp_bsel = lnp_bnext(0, 1);          /* (a preset's row, not NEW) */
                lnp_stage = 0, ui.home = 0, ui.menu = 0, ui.msg_t = 0, ui.force = 1;
                frames(3);
                CHECK(cur_page()->graph == G[g] || G[g] == GR_BROWSE, "10. %s open (%u)", GN[g], cur_page()->graph);
                for (y = Y_GRAPH; y < Y_GRAPH + H_GRAPH; y++)   /* (the box: amber at its right edge's inside) */
                    if (px_is(232, y, C_AMB)) {
                        top = top < 0 ? y : top;
                        bot = y;
                    }
                for (y = top < 0 ? 0 : top; top >= 0 && y <= bot; y++)   /* (the name's black letters) */
                    for (x = 60; x < 150; x++)
                        if (px_is(x, y, C_BLACK)) {
                            bt = bt < 0 ? y : bt;
                            bb = y;
                        }
                CHECK(top >= 0 && bot - top + 1 >= 24 && bot - top + 1 <= 26, "10. %s %u: the marked row 26 px (%d..%d)",
                      GN[g], pass, top, bot);
                CHECK(bt >= 0 && bb - bt + 1 == 20, "10. %s %u: its name 20 px tall (%d..%d)", GN[g], pass, bt, bb);
                if (shots) {
                    char sn[32];
                    snprintf(sn, sizeof sn, "10-list-%u-%u", pass, g);
                    ppm(shots, sn);
                }
            }
        CHECK(!lnp_ncut, "10. nothing cut in the lists (%u)", lnp_ncut);
        stage();
    }
    printf("lnp_stage22: %s (%d failed)\n", fails ? "FAILED" : "ok (the bank in its colour, the band, the knobs, the bank "
           "line, no bulb, the drums, the list, SHOW, the colours' floor)", fails);
    return fails != 0;
}
