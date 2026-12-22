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
    }
    printf("lnp_dtw: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
