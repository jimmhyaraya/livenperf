/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.4 (Jim 2026-12-21; 2.3 a kit's): the drums' TUNE / DECAY a bank's (lnp_dtw.c): rows kept with the
 * settings, a bank naming its row; an edit into a draft row no stored bank names; a bank copied shares its row until
 * one is edited; never out of rows; the settings object: 2.2's and 2.3's read whole (2.3's table not taken), "DTW2"
 * after the MIDI part, back at power-on. FM-1 and SMK-37 (-DBOARD_SMK37=1), ASan + UBSan */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#endif
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_dtw: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
static void kit(uint32_t k) { TDRUM->p[P_E0] = (int16_t)k; frames(1); }

static int lnp_save_now(uint32_t k) { int rc = lnp_put(k, 1); lnp_load_crc = lnp_cap_crc(); return rc; }
static uint32_t row_named(uint32_t r) { return lnp_dtw_named() >> r & 1u; }

int main(void)
{
    uint32_t i, b0, r0;
    harness_init();
    frames(40);
    lnp_gd = 0;
    song.playing = 0;
    b0 = lnp_cur;
    CHECK(b0 != LNP_NONE && !lnp_dtw_row, "a bank loaded, no tuning");
    /* an edit: a draft row, the bank NOT SAVED; saved: the bank names it */
    drum_tune[3] = 2, drum_dec[3] = -1, frames(2);
    r0 = lnp_dtw_row;
    CHECK(r0 && lnp_dtw_kit[r0 - 1u] == drum_kit() + 1u && lnp_dtw_v[r0 - 1u][3] == (2u | 7u << 4) && !row_named(r0 - 1u),
          "edited: a draft row (%u), no stored bank names it", r0);
    CHECK(lnp_unsaved(), "edited: the bank NOT SAVED");
    CHECK(lnp_save_now(b0) == 0 && row_named(r0 - 1u) && !lnp_unsaved(), "saved: the bank names its row");
    drum_tune[3] = 3, frames(2);
    CHECK(lnp_dtw_row != r0 && lnp_dtw_v[r0 - 1u][3] == (2u | 7u << 4), "an edit of a stored row: a new draft, the stored one as it was");
    /* every bank tuned, and edited again: never out of rows (every place a bank first) */
    for (i = 0; i < LNP_SONGS; i++) {
        if (!lnp_used(i)) {
            lnp_load_now(b0), frames(1);
            CHECK(lnp_put(i, 1) == 0 && lnp_used(i), "bank %u made", i);
        }
        lnp_load_now(i), frames(2);
        drum_dec[5] = (int8_t)(1 + (int)(i % 3u)), drum_tune[6] = (int8_t)(i % 7u), frames(2);
        CHECK(lnp_save_now(i) == 0, "bank %u saved", i);
    }
    for (i = 0; i < LNP_SONGS; i++)
        if (lnp_used(i)) {
            lnp_load_now(i), frames(2);
            CHECK(drum_dec[5] == (int8_t)(1 + (int)(i % 3u)) && drum_tune[6] == (int8_t)(i % 7u), "bank %u: its own (%d %d)",
                  i, drum_dec[5], drum_tune[6]);
            drum_tune[7] = 1, frames(2);
            CHECK(!ui.msg_t || strcmp(ui.msg, "NO ROOM FOR TUNING"), "bank %u edited: a row found", i);
        }
    CHECK(settings_later || song_dirty, "kept with the settings, written stopped (settings_later)");
    {   /* Auditor M3: the rows no stored bank names (drafts left by edits not saved) freed, the bank's draft kept */
        uint32_t n = 0, u = 0, r = lnp_dtw_row;
        lnp_dtw_tidy();
        for (i = 0; i < LNP_DTW_N; i++)
            n += lnp_dtw_kit[i] != 0u;
        for (i = 0; i < LNP_SONGS; i++)
            u += lnp_used(i);
        CHECK(r && lnp_dtw_kit[r - 1u] && n <= u + 1u, "tidy: %u rows for %u banks and a draft", n, u);
    }
    {   /* Auditor M1: a bank whose row is not the one it was saved with (a backup, another unit): untuned */
        uint32_t r, v;
        lnp_load_now(b0), frames(2);
        r = lnp_dtw_row;
        CHECK(r && drum_dec[5] == (int8_t)(1 + (int)(b0 % 3u)), "bank %u: its row (%u)", b0, r);
        v = lnp_dtw_v[r - 1u][5], lnp_dtw_v[r - 1u][5] = (uint8_t)(v ^ 0x10u);
        CHECK(!row_named(r - 1u), "the row changed: the bank's signature no longer its");
        lnp_load_now(b0), frames(2);
        CHECK(!lnp_dtw_row && !drum_dec[5] && !drum_tune[6], "signature not the row's: the drums untuned (%d %d)",
              drum_dec[5], drum_tune[6]);
        lnp_dtw_v[r - 1u][5] = (uint8_t)v;
        lnp_load_now(b0), frames(2);
        CHECK(lnp_dtw_row == r && drum_dec[5] == (int8_t)(1 + (int)(b0 % 3u)), "the row as saved: tuned again");
    }
    /* the settings object: persist_t as 2.2's, the SYN kits, the MIDI part, then the tunings ("DTW2") */
    {
        persist_t p;
        uint8_t kk[LNP_DTW_N], vv[LNP_DTW_N][16], mp0[MIDI_PART], mp1[MIDI_PART], t23[MIDI_PART + LNP_DTW_BLK1];
        dsu_bank_t d0;
        st_hdr_t h;
        uint32_t pal = settings.palette ^ 1u, m = 0x31575444u;
        memcpy(kk, lnp_dtw_kit, sizeof kk), memcpy(vv, lnp_dtw_v, sizeof vv);
        settings.palette = (uint8_t)pal, palette_set(settings.palette);
        ml_tab[0] = 0x1234u;
        midi_part_fill(mp0);
        d0 = dsu;
        /* 1. a 2.2 unit's object (no table) */
        persist_fill(&p);
        CHECK(st_save3(OBJ_SETTINGS, &p, sizeof p, &dsu, sizeof dsu, mp0, sizeof mp0) == 0, "a 2.2 object written");
        memset(lnp_dtw_kit, 0, sizeof kk), memset(lnp_dtw_v, 0, sizeof vv), lnp_dtw_load = 0;
        memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
        persist_boot();
        midi_part_fill(mp1);
        CHECK(settings.palette == pal && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u && !memcmp(mp0, mp1, sizeof mp0),
              "2.2's object: the palette, the SYN kits, LEARN and the MIDI part as written");
        CHECK(!lnp_dtw_kit[0] && !lnp_dtw_load, "2.2's object: no table");
        /* 2. a 2.3 object (a row a kit, "DTW1"): read whole, its table not taken (Jim: not wanted) */
        memcpy(t23, mp0, MIDI_PART), memcpy(t23 + MIDI_PART, &m, 4u), memset(t23 + MIDI_PART + 4u, 3, LNP_DTW_BLK1 - 4u);
        persist_fill(&p);
        CHECK(st_save3(OBJ_SETTINGS, &p, sizeof p, &dsu, sizeof dsu, t23, sizeof t23) == 0, "a 2.3 object written");
        memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
        persist_boot();
        midi_part_fill(mp1);
        CHECK(settings.palette == pal && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u && !memcmp(mp0, mp1, sizeof mp0) &&
                  !lnp_dtw_load && !lnp_dtw_kit[0], "2.3's object: all but its table");
        /* 3. 2.4's: the tunings after the MIDI part, back whole */
        memcpy(lnp_dtw_kit, kk, sizeof kk), memcpy(lnp_dtw_v, vv, sizeof vv);
        persist_fill(&p);
        CHECK(settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 &&
                  h.len == sizeof p + sizeof dsu + MIDI_PART + LNP_DTW_BLK, "2.4's object: the tunings last (%u B)", h.len);
        CHECK(h.len <= ST_PAYLOAD_MAX, "fits its sector (%u of %u)", h.len, (unsigned)ST_PAYLOAD_MAX);
        memcpy(kk, lnp_dtw_kit, sizeof kk), memcpy(vv, lnp_dtw_v, sizeof vv);   /* (as written: tidy ran) */
        for (i = 0; i < LNP_DTW_N && !kk[i]; i++)
            ;
        CHECK(i < LNP_DTW_N, "rows written");
        memset(lnp_dtw_kit, 0, sizeof kk), memset(lnp_dtw_v, 0, sizeof vv);
        memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
        persist_boot();
        CHECK(!memcmp(lnp_dtw_kit, kk, sizeof kk) && !memcmp(lnp_dtw_v, vv, sizeof vv) && lnp_dtw_load, "2.4's object: the table back");
        frames(2);
        CHECK(drum_tune[7] == 1 || lnp_dtw_row, "power-on: the loaded bank's tuning given");
        /* 3b. a later version's: 2.4's parts, then 968 B more, or 16: all of 2.4's read, the rest left; a table with other
         * letters: only the table not taken */
        {
            static uint8_t t25[MIDI_PART + LNP_DTW_BLK + 968u];
            uint32_t x;
            midi_part_fill(mp0);
            for (x = 0; x < 3u; x++) {
                uint32_t tn = MIDI_PART + LNP_DTW_BLK + (x == 1u ? 16u : 968u);
                CHECK(st_current(OBJ_SETTINGS, &h) >= 0, "x");
                memset(t25, 0xA7, sizeof t25);
                memcpy(t25, mp0, MIDI_PART);
                m = x == 2u ? 0x39575444u : LNP_DTW_MAGIC, memcpy(t25 + MIDI_PART, &m, 4u);
                memcpy(t25 + MIDI_PART + 4u, kk, sizeof kk);
                memcpy(lnp_dtw_kit, kk, sizeof kk), memcpy(lnp_dtw_v, vv, sizeof vv);
                for (i = 0; i < LNP_DTW_N; i++)
                    lnp_dtw_pk(t25 + MIDI_PART + 4u + LNP_DTW_N + i * LNP_DTW_PK, i, 1);
                persist_fill(&p);
                p.palette = pal;
                CHECK(st_save3(OBJ_SETTINGS, &p, sizeof p, &dsu, sizeof dsu, t25, tn) == 0, "a longer object written (%u B)",
                      (unsigned)(sizeof p + sizeof dsu + tn));
                memset(lnp_dtw_kit, 0, sizeof kk), memset(lnp_dtw_v, 0, sizeof vv), lnp_dtw_load = 0;
                memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
                persist_boot();
                midi_part_fill(mp1);
                CHECK(settings.palette == pal && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u &&
                          !memcmp(mp0, mp1, sizeof mp0), "%u: longer: the palette, the SYN kits, the MIDI part", x);
                CHECK(x == 2u ? !lnp_dtw_load && !lnp_dtw_kit[0] :
                      lnp_dtw_load && !memcmp(lnp_dtw_kit, kk, sizeof kk) && !memcmp(lnp_dtw_v, vv, sizeof vv),
                      "%u: longer: the tunings %s", x, x == 2u ? "of other letters left" : "back");
            }
            memcpy(lnp_dtw_kit, kk, sizeof kk), memcpy(lnp_dtw_v, vv, sizeof vv);
            frames(2);
        }
        /* 4. no row: the object 2.2's */
        memset(lnp_dtw_kit, 0, sizeof kk), memset(lnp_dtw_v, 0, sizeof vv);
        persist_fill(&p);
        CHECK(settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 &&
                  (h.len == sizeof p + sizeof dsu || h.len == sizeof p + sizeof dsu + MIDI_PART), "no tuning: 2.2's object (%u B)", h.len);
        /* 5. a stored row of no kit freed */
        memcpy(lnp_dtw_kit, kk, sizeof kk), memcpy(lnp_dtw_v, vv, sizeof vv);
        lnp_dtw_kit[1] = 200u, lnp_dtw_load = 1, frames(1);
        CHECK(!lnp_dtw_kit[1], "a row of kit 200: freed");
        /* 6. the settings' backup (object 1) never touches the table */
        persist_fill(&p);
        lnp_dtw_tidy();                                  /* (settings_write tidies: the table as it would be written) */
        memcpy(kk, lnp_dtw_kit, sizeof kk), memcpy(vv, lnp_dtw_v, sizeof vv);
        CHECK(settings_restore(&p, sizeof p) == 0u && !memcmp(lnp_dtw_kit, kk, sizeof kk) && !memcmp(lnp_dtw_v, vv, sizeof vv),
              "PUT 1: the unit's table kept");
        /* 7. 2.5: the user's kits, the last part */
        {
            static uint8_t o24[ST_PAYLOAD_MAX], o25[ST_PAYLOAD_MAX], u[LNP_UKT_N][LNP_UKT_SZ];
            uint32_t n24 = (uint32_t)(sizeof p + sizeof dsu + MIDI_PART + LNP_DTW_BLK), k, bad;
            persist_fill(&p);
            CHECK(!lnp_ukt_any() && settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 && h.len == n24, "no kit: 2.4's length (%u)", h.len);
            memcpy(o24, st_buf, n24);
            for (k = 0; k < LNP_UKT_N; k++) {            /* all 16, every value in range */
                uint8_t *q = lnp_ukt[k];
                q[0] = LNP_UKT_USED, q[1] = (uint8_t)(31u - k), q[2] = LNP_UKT_VER, memcpy(q + 4, "KIT A", 6), q[8] = (uint8_t)('A' + k);
                for (i = 0; i < 16u; i++)
                    q[12 + 3 * i] = (uint8_t)((k * 5u + i) & 31u), q[13 + 3 * i] = (uint8_t)((k * 16u + i * 7u) & 127u),
                    q[14 + 3 * i] = (uint8_t)(int8_t)((int)((k + i) % 19u) - 12);
            }
            memcpy(u, lnp_ukt, sizeof u);
            settings_save();
            CHECK(st_current(OBJ_SETTINGS, &h) >= 0 && h.len == n24 + 968u && h.len == (BOARD_SMK37 ? 3060u : 3044u),
                  "with kits: %u B", h.len);
            memcpy(o25, st_buf, h.len);
            CHECK(!memcmp(o24, o25, n24) && !memcmp(o25 + n24, "UKT1\x10\x3c\0\0", 8) && !memcmp(o25 + n24 + 8, u, sizeof u),
                  "with kits: 2.4's object, then the part");
            {   uint32_t e0 = fl_erases;
                settings_save();
                CHECK(fl_erases == e0, "nothing changed: not written");
                lnp_ukt[3][14] ^= 1u, settings_save();
                CHECK(fl_erases != e0, "a kit changed: written");
                lnp_ukt[3][14] ^= 1u, settings_save(); }
            memset(lnp_ukt, 0, sizeof lnp_ukt), memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, memset(lnp_dtw_kit, 0, sizeof kk);
            persist_boot();
            CHECK(!memcmp(lnp_ukt, u, sizeof u) && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u &&
                      !memcmp(lnp_dtw_kit, o24 + sizeof p + sizeof dsu + MIDI_PART + 4, sizeof kk), "power-on: all back");
            frames(2);
            /* a damaged part: only the kits lost; 16 B more after it: read */
            for (k = 0; k < 4u; k++) {
                static const uint8_t AT[4] = {0, 4, 5, 0};
                static uint8_t t[MIDI_PART + LNP_DTW_BLK + LNP_UKT_BLK + 16u];
                memcpy(t, o25 + sizeof p + sizeof dsu, sizeof t - 16u), memset(t + sizeof t - 16u, 0x4C, 16);
                if (k < 3u)
                    t[MIDI_PART + LNP_DTW_BLK + AT[k]] ^= 1u;
                CHECK(st_save3(OBJ_SETTINGS, &p, sizeof p, &d0, sizeof d0, t, sizeof t) == 0, "written");
                memset(lnp_dtw_kit, 0, sizeof kk), ml_tab[0] = 0, memset(lnp_ukt, 7, sizeof lnp_ukt);
                persist_boot();
                CHECK(ml_tab[0] == 0x1234u && !memcmp(lnp_dtw_kit, o24 + sizeof p + sizeof dsu + MIDI_PART + 4, sizeof kk) &&
                          (k < 3u ? !lnp_ukt_any() : !memcmp(lnp_ukt, u, sizeof u)), "part %u damaged / longer: the rest read", k);
                frames(2);
            }
            /* one kit, no tuning, the MIDI part the factory's: every part at its place */
            memset(lnp_dtw_kit, 0, sizeof kk), memset(lnp_dtw_v, 0, sizeof vv), lnp_dtw_row = 0;
            memset(lnp_ukt[0], 0, sizeof lnp_ukt - 60u);
            persist_fill(&p);
            CHECK(settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 && h.len == n24 + 968u &&
                      !memcmp(st_buf + n24 - LNP_DTW_BLK, "DTW2", 4) && !memcmp(st_buf + n24, "UKT1", 4), "one kit, no tuning: %u B", h.len);
            persist_boot();
            CHECK(lnp_ukt_any() == 1u && !memcmp(lnp_ukt[15], u[15], 60), "one kit back");
            /* out of range: mended or freed; any bytes: never out of range after */
            memcpy(lnp_ukt[0], u[0], 60);
            lnp_ukt[0][12] = 32, lnp_ukt[0][13] = 0x85, lnp_ukt[0][14] = 7, lnp_ukt[0][17] = 0xF3, lnp_ukt[0][3] = 9;
            lnp_ukt_fix(lnp_ukt[0]);
            CHECK(lnp_ukt[0][12] == u[0][1] && !lnp_ukt[0][13] && !lnp_ukt[0][14] && !lnp_ukt[0][17] && !lnp_ukt[0][3] &&
                      lnp_ukt[0][0] == LNP_UKT_USED, "out of range: mended");
            lnp_ukt[0][1] = 32, lnp_ukt_fix(lnp_ukt[0]);
            CHECK(!lnp_ukt[0][0], "no origin: free");
            {
                static uint8_t b[LNP_UKT_BLK];
                uint32_t rnd = 1, n, x;
                for (n = 0, bad = 0; n < 2000u; n++) {
                    memcpy(b, lnp_ukt_part(), LNP_UKT_BLK);
                    for (x = 8; x < sizeof b; x++)
                        rnd = rnd * 1664525u + 1013904223u, b[x] = (uint8_t)(rnd >> 24);
                    for (k = 0; k < 16u; k++)
                        b[8 + 60 * k] = LNP_UKT_USED, b[10 + 60 * k] = 1, b[9 + 60 * k] &= 63u;
                    lnp_ukt_take(b);
                    for (k = 0; k < 16u; k++)
                        for (i = 0; i < 16u && lnp_ukt[k][0]; i++) {
                            const uint8_t *q = lnp_ukt[k] + 12 + 3 * i;
                            bad += lnp_ukt[k][1] > 31u || q[0] > 31u || q[1] > 127u || (int8_t)q[2] < -12 || (int8_t)q[2] > 6;
                        }
                }
                CHECK(!bad, "2000 parts at random: %u out of range", bad);
            }
        }
    }
    {   /* 2.5: the signature with the bank's kit: a bank moved to another kit, the power cut before its row: kept, mended */
        uint8_t v[16];
        uint32_t r, k = lnp_cur, kt;
        memset(lnp_dtw_kit, 0, sizeof lnp_dtw_kit), memset(lnp_dtw_v, 0, sizeof lnp_dtw_v);
        lnp_dtw_v[0][3] = 0x72;
        CHECK(lnp_dtw_sigk(0, 6) == 240u && lnp_dtw_sigk(0, 47) == 178u, "the specification's example: 240, 178 (%u, %u)",
              lnp_dtw_sigk(0, 6), lnp_dtw_sigk(0, 47));
        lnp_dtw_v[0][3] = 0, lnp_dtw_row = 0, lnp_load_now(k), frames(2);
        drum_tune[3] = 2, drum_dec[3] = -1, frames(2);
        CHECK(!lnp_save_now(k) && lnp_dtw_row, "tuned, saved");
        r = lnp_dtw_row - 1u, kt = lnp_dtw_kit[r];
        memcpy(v, lnp_dtw_v[r], 16);
        lnp_dtw_kit[r] = DRUM_UKT + 1u, lnp_dtw_row = 0;     /* (the row still the deleted kit's, no bank loaded) */
        CHECK(lnp_dtw_named() >> r & 1u, "its bank names it still");
        lnp_dtw_tidy();
        CHECK(lnp_dtw_kit[r] == DRUM_UKT + 1u && !memcmp(v, lnp_dtw_v[r], 16), "not freed");
        lnp_load_now(k), frames(2);
        CHECK(lnp_dtw_row == r + 1u && lnp_dtw_kit[r] == kt && drum_tune[3] == 2 && drum_dec[3] == -1 && !lnp_unsaved(),
              "loaded: tuned, the row its kit's, the bank as saved");
        {   /* (criterion 26) tuned on one kit, saved on another: the row stays the first's, back with it */
            uint32_t k2 = kt == DRUM_SAMPLED + 1u ? DRUM_SAMPLED + 2u : DRUM_SAMPLED + 1u;
            kit(k2), frames(2);
            CHECK(!drum_tune[3] && !lnp_save_now(k), "another kit: not tuned, saved");
            settings_save(), lnp_dtw_tidy(), lnp_load_now(k), frames(2);
            CHECK(lnp_dtw_kit[r] == kt && !drum_tune[3], "26: the row still the first kit's");
            kit(kt - 1u), frames(2);
            CHECK(drum_tune[3] == 2 && drum_dec[3] == -1, "26: turned back: its tuning");
            CHECK(!lnp_save_now(k), "saved");
        }
        lnp_dtw_v[r][5] ^= 1u, lnp_dtw_row = 0;
        CHECK(!(lnp_dtw_named() >> r & 1u), "another row's values: not named");
        lnp_dtw_v[r][5] ^= 1u;
    }
    printf("lnp_dtw: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
