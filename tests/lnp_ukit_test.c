/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5 (Product Owner's specification of the user's kits, 1, 2, 4): K1..K16 as they sound (each drum its FROM
 * kit's, every note; TUNE and DECAY added to the bank's; LEVEL), the kits' list (LNP_KIT_SHOWN, whatever it is), their
 * names, Program Change. FM-1 and SMK-37 (-DBOARD_SMK37=1), ASan + UBSan */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "editor_host.c"

static void frames(uint32_t n)
{
    while (n--) {
        ui_frame();
#if BOARD_SMK37
        lnp_smk_poll();
#endif
        lnp_poll();
    }
}
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_ukit: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
/* a hit alone, 0.4 s: the sum of what it plays (h: every sample) and its energy */
static uint32_t hit(uint32_t kit, uint32_t note, double *en)
{
    uint32_t j, k, h = 2166136261u;
    int32_t l[CTL], r[CTL], rv[CTL], dl[CTL];
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    dr_ok = 0;
    rng_state = 0x1234567u;
    TDRUM->p[P_E0] = (int16_t)kit;
    drum_on(note, 110);
    *en = 0;
    for (j = 0; j < FS * 4u / 10u / CTL; j++) {
        memset(l, 0, sizeof l), memset(r, 0, sizeof r), memset(rv, 0, sizeof rv), memset(dl, 0, sizeof dl);
        drums_render(l, r, rv, dl, CTL);
        for (k = 0; k < CTL; k++)
            h = (h ^ (uint32_t)l[k]) * 16777619u, h = (h ^ (uint32_t)r[k]) * 16777619u, *en += (double)l[k] * l[k];
    }
    return h;
}
static void mk(uint32_t k, uint32_t from, const char *nm)  /* K(k + 1): a copy of factory kit `from` */
{
    uint8_t *u = lnp_ukt[k];
    uint32_t i;
    memset(u, 0, LNP_UKT_SZ);
    u[0] = LNP_UKT_USED, u[1] = (uint8_t)from, u[2] = LNP_UKT_VER;
    memcpy(u + LNP_UKT_NAME, nm, strlen(nm));
    for (i = 0; i < 16u; i++)
        u[LNP_UKT_DR + 3u * i] = (uint8_t)from;
}
static void reset_tw(void) { memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec); }
static uint32_t db_of(int32_t t, int32_t d) { return ((uint32_t)t & 15u) | ((uint32_t)d & 7u) << 4; }

int main(void)
{
    uint32_t i, k, n, bad;
    double e0, e1;
    harness_init();
    frames(40);
    lnp_gd = 0;
    song.playing = 0;
    CHECK(DRUM_UKT == 46u && DRUM_KITS == 62u, "K1 is 46, 62 kits");

    /* criterion 9: a copy sounds as its kit, tuned by the bank or not, every note 35..81, the 32 kits */
    for (k = 0, bad = 0; k < 32u; k++) {
        mk(3, k, "COPY");
        for (n = 35; n <= 81u; n += k % 4u ? 7u : 1u) {
            reset_tw();
            bad += hit(DRUM_SAMPLED + k, n, &e0) != hit(DRUM_UKT + 3u, n, &e1);
            drum_tune[lane_of_note(n)] = (int8_t)((int32_t)(n % 16u) - 8), drum_dec[lane_of_note(n)] = (int8_t)((int32_t)(n % 8u) - 4);
            bad += hit(DRUM_SAMPLED + k, n, &e0) != hit(DRUM_UKT + 3u, n, &e1);
        }
    }
    CHECK(!bad, "9: a copy as its kit (%u differ)", bad);
    /* 10: FROM a drum: as in that kit, all its notes, that kit's crush; the other drums as they were */
    mk(0, 1, "MIX");
    for (i = 0; i < 16u; i++)
        lnp_ukt[0][LNP_UKT_DR + 3u * i] = (uint8_t)((i * 7u + 3u) % 32u);
    reset_tw();
    for (n = 35, bad = 0; n <= 81u; n++)
        bad += hit(DRUM_UKT, n, &e1) != hit(DRUM_SAMPLED + (lane_of_note(n) * 7u + 3u) % 32u, n, &e0);
    CHECK(!bad, "10: each drum its FROM's (%u differ)", bad);
    /* 11: the kit's TUNE, DECAY and the bank's added, held at the ends */
    for (i = 0, bad = 0; i < 16u; i++) {
        static const int8_t T[4][4] = {{7, 3, 7, 3}, {-8, -4, -8, -4}, {3, 1, 2, -2}, {-5, 2, 4, 3}};
        uint32_t c;
        for (c = 0; c < 4u; c++) {
            uint32_t h;
            mk(0, 1, "MIX");
            reset_tw();
            lnp_ukt[0][LNP_UKT_DR + 3u * i + 1u] = (uint8_t)db_of(T[c][0], T[c][1]);
            drum_tune[i] = T[c][2], drum_dec[i] = T[c][3];
            h = hit(DRUM_UKT, LANE_NOTE[i], &e1);
            drum_tune[i] = (int8_t)clamp(T[c][0] + T[c][2], -8, 7), drum_dec[i] = (int8_t)clamp(T[c][1] + T[c][3], -4, 3);
            bad += h != hit(DRUM_SAMPLED + 1u, LANE_NOTE[i], &e0);
        }
    }
    CHECK(!bad, "11: the sum of the two tunings, held (%u differ)", bad);
    /* 12: LEVEL in dB (0.3 of tolerance), every sound of the 32 kits, and none past an int32 (UBSan) */
    reset_tw();
    for (k = 0, bad = 0; k < 32u; k++)
        for (i = 0; i < 16u; i++) {
            static const int8_t L[3] = {-12, 0, 6};
            uint32_t c;
            (void)hit(DRUM_SAMPLED + k, LANE_NOTE[i], &e0);
            for (c = 0; c < 3u; c++) {
                double db;
                mk(5, k, "LVL");
                lnp_ukt[5][LNP_UKT_DR + 3u * i + 2u] = (uint8_t)L[c];
                (void)hit(DRUM_UKT + 5u, LANE_NOTE[i], &e1);
                db = 10.0 * log10(e1 / e0);
                if (fabs(db - L[c]) > 0.3)
                    bad++, printf("  kit %u drum %u: %.2f dB for %d\n", k, i, db, L[c]);
            }
        }
    CHECK(!bad, "12: LEVEL -12, 0, +6 dB (%u off)", bad);
    /* a K with no kit: the 808; its name says so */
    memset(lnp_ukt, 0, sizeof lnp_ukt);
    CHECK(hit(DRUM_UKT + 2u, 36, &e1) == hit(DRUM_SAMPLED, 36, &e0) && !strcmp(lnp_kit_nm(DRUM_UKT + 2u), "K3 EMPTY"), "K3 EMPTY plays the 808");
    mk(2, 1, "909MIX"), mk(15, 4, "ABCDEFGH");
    CHECK(!strcmp(lnp_kit_nm(DRUM_UKT + 2u), "K3 909MIX") && !strcmp(lnp_kit_nm(DRUM_UKT + 15u), "K16 ABCDEFGH") &&
              !strcmp(lnp_kit_nm(DRUM_SAMPLED), "808"), "the names: %s", lnp_kit_nm(DRUM_UKT + 15u));
    /* any bytes in a kit: played, nothing read out of range (the ISR may see one half taken) */
    for (n = 0; n < 400u; n++) {
        for (i = 0; i < LNP_UKT_SZ; i++)
            lnp_ukt[7][i] = (uint8_t)(rand() >> 7);
        lnp_ukt[7][0] = LNP_UKT_USED;
        drum_tune[n % 16u] = (int8_t)(rand() % 16 - 8);
        memset(&drums, 0, sizeof drums), drums.set = -2;
        TDRUM->p[P_E0] = (int16_t)(DRUM_UKT + 7u);
        drum_on(35u + n % 47u, 127);
        { int32_t l[CTL] = {0}, r[CTL] = {0}, v[CTL] = {0}, d[CTL] = {0}; drums_render(l, r, v, d, CTL); }
    }
    reset_tw();

    /* 6: the list: what it shows, in its order, one detent each, there and back; the numbers never move */
    harness_init();
    frames(40);
    lnp_gd = 0;
    {
        uint32_t own = lnp_kit_bank(), want[64], w = 0, m, at;
        int32_t a;
        memset(lnp_ukt, 0, sizeof lnp_ukt);
        mk(2, 1, "909MIX"), mk(9, 0, "B");
        dsu_defaults(), dsu.k[1].s[0].pitch ^= 1u;           /* (SYN2 edited, the others as they come) */
        CHECK(own >= DRUM_SAMPLED && own < DRUM_KITS, "the bank's kit, stored: %u", own);
        for (k = DRUM_SAMPLED; k < DRUM_USR; k++)
            if (((LNP_KIT_SHOWN >> (k - DRUM_SAMPLED)) & 1u) || k == own)
                want[w++] = k;
        want[w++] = DRUM_UKT + 2u, want[w++] = DRUM_UKT + 9u;
        want[w++] = DRUM_USR, want[w++] = DRUM_USR + 1u, want[w++] = DRUM_USR + 2u;
        want[w++] = DRUM_SYN + 1u;
        for (i = 0, bad = 0; i + 1u < w; i++)
            bad += lnp_kit_step((int32_t)want[i], 1) != (int16_t)want[i + 1u] || lnp_kit_step((int32_t)want[i + 1u], -1) != (int16_t)want[i];
        CHECK(!bad && lnp_kit_step((int32_t)want[w - 1u], 1) == (int16_t)want[w - 1u] && lnp_kit_step((int32_t)want[0], -1) == (int16_t)want[0] &&
                  lnp_kit_step((int32_t)want[0], 99) == (int16_t)want[w - 1u], "6: the list's %u, one detent each (%u wrong)", w, bad);
        for (k = 0, at = 0, bad = 0; k < w; k++)
            if (lnp_kit_shown(want[k]))
                at++, bad += lnp_kit_place(want[k], &m) != at;
        CHECK(!bad && m == at, "the places 1..%u", at);
        /* 7: a bank of a hidden kit: it is one more, there and back, the bank as it was */
        for (k = 0; k < 32u && ((LNP_KIT_SHOWN >> k) & 1u); k++)
            ;
        if (k < 32u) {
            uint32_t c;
            TDRUM->p[P_E0] = (int16_t)(DRUM_SAMPLED + k);
            CHECK(!lnp_put(lnp_cur, 1), "the bank saved");
            lnp_load_now(lnp_cur), frames(3);
            CHECK(drum_kit() == DRUM_SAMPLED + k && lnp_kit_bank() == drum_kit() && !lnp_kit_place(drum_kit(), &m), "a bank's kit out of the list");
            c = lnp_cap_crc();
            drum_page = 1;
            a = lnp_kit_step(TDRUM->p[P_E0], 1);
            { char b[24]; CHECK(!strcmp(lnp_kit_tag(b, sizeof b), "NOT IN LIST"), "said: %s", lnp_kit_tag(b, sizeof b)); }
            TDRUM->p[P_E0] = (int16_t)a;
            { char b[24], t[24]; snprintf(t, sizeof t, "WAS %s", DRUM_KIT_NAMES[DRUM_SAMPLED + k]);
              CHECK(!strcmp(lnp_kit_tag(b, sizeof b), t), "said: %s", b); }
            CHECK(a != (int32_t)(DRUM_SAMPLED + k) && lnp_cap_crc() != c && lnp_kit_step(a, -1) == (int16_t)(DRUM_SAMPLED + k), "7: a detent away, and back");
            TDRUM->p[P_E0] = lnp_kit_step(a, -1);
            CHECK(lnp_cap_crc() == c, "7: back: the bank as stored");
        }
        /* 8: Program Change: every factory kit, a K in use; an empty K, GM, USR4, past the end: nothing */
        for (n = 0, bad = 0; n < 127u; n++) {
            int ok = (n >= DRUM_SAMPLED && n < DRUM_UKT && n != DRUM_USR + 3u && n != DRUM_PAIR) || n == DRUM_UKT + 2u || n == DRUM_UKT + 9u;
            TDRUM->p[P_E0] = DRUM_SAMPLED + 20;
            pc_req[TRK_DRUM] = (uint8_t)(n + 1u);
            pc_poll();
            bad += TDRUM->p[P_E0] != (ok ? (int16_t)n : (int16_t)(DRUM_SAMPLED + 20));
        }
        CHECK(!bad, "8: Program Change (%u wrong)", bad);
        /* a learned CC on KIT: its kits where 2.4 had them */
        for (n = 0, bad = 0; n < 128u; n++)
            midi_cc_set(TDRUM, P_E0, n), bad += TDRUM->p[P_E0] != (int16_t)(((int32_t)n * 45 + 63) / 127);
        CHECK(!bad, "a CC on KIT as before (%u differ)", bad);
        /* KIT 3/4 drawn: every kit, its place, its title and what stands right of it */
        for (k = 0; k < DRUM_KITS; k++) {
            char t[32], b[24];
            const char *g;
            TDRUM->p[P_E0] = (int16_t)k, drum_page = 1, ui.force = 1, frames(1);
            lnp_drum_title(t), g = lnp_kit_tag(b, sizeof b);
            CHECK(12 + text_w(&FONT_S, t) + (g[0] ? 8 + text_w(&FONT_S, g) : 0) <= 236, "the title fits: %s | %s", t, g);
        }
    }
    printf("lnp_ukit: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
