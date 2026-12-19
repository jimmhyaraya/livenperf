/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (Jim 2026-12-19): the drums' TUNE / DECAY a kit's (lnp_dtw.c): 16 kits remembered with the settings,
 * a 17th refused ("KITS FULL: RESET ONE") until a RESET frees a row, a unit from before 2.3 gives its values to its
 * kit; the settings object: 2.2's read whole, the table after the MIDI part, back at power-on (Auditor B1). FM-1
 * and SMK-37 (-DBOARD_SMK37=1), ASan + UBSan */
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

int main(void)
{
    uint32_t i;
    harness_init();
    frames(40);
    lnp_gd = 0;
    song.playing = 0;
    /* power-on from before 2.3: the drums' values go to the kit they have */
    memset(lnp_dtw_kit, 0, sizeof lnp_dtw_kit), memset(lnp_dtw_v, 0, sizeof lnp_dtw_v);
    TDRUM->p[P_E0] = 10;
    memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec);
    drum_tune[3] = 2, drum_dec[3] = -1;
    lnp_dtw_last = 0xFFu;
    frames(1);
    CHECK(lnp_dtw_kit[0] == 11u && lnp_dtw_v[0][3] == (2u | 7u << 4) && drum_tune[3] == 2,
          "from before 2.3: kit 10's row holds its TUNE 2 DECAY -1 (kit %u, %u)", lnp_dtw_kit[0], lnp_dtw_v[0][3]);
    /* a kit each its own */
    kit(11);
    CHECK(drum_tune[3] == 0 && drum_dec[3] == 0, "kit 11: none of kit 10's");
    drum_tune[1] = -5, frames(1);
    CHECK(lnp_dtw_find(11) == 0 && lnp_dtw_find(10) == 1, "kit 11 tuned: its row first, kit 10's second");
    kit(10);
    CHECK(drum_tune[3] == 2 && drum_dec[3] == -1 && drum_tune[1] == 0, "kit 10 again: its own back, not 11's");
    kit(11);
    CHECK(drum_tune[1] == -5 && drum_tune[3] == 0, "kit 11 again: its -5");
    /* RESET: the kit as it is, its row freed */
    drum_tune[1] = 0, frames(1);
    CHECK(lnp_dtw_find(11) < 0 && lnp_dtw_find(10) == 0 && lnp_dtw_kit[1] == 0u, "kit 11 back to 0: its row freed");
    /* 16 kits remembered; a 17th not tuned (Jim: never a tuning dropped but by its user) */
    for (i = 0; i < 15u; i++) {
        kit(20u + i);
        drum_tune[2] = (int8_t)(1 + (int)(i % 6u));
        frames(1);
    }
    CHECK(lnp_dtw_find(10) == 15 && lnp_dtw_kit[15] == 11u, "16 kits: kit 10 the oldest, last (%d)", lnp_dtw_find(10));
    ui.msg_t = 0;
    kit(40);
    drum_dec[5] = 2, frames(1);
    CHECK(ui.msg_t && !strcmp(ui.msg, "KITS FULL: RESET ONE"), "a 17th: KITS FULL: RESET ONE (%s)", ui.msg);
    CHECK(drum_dec[5] == 0 && lnp_dtw_find(40) < 0 && lnp_dtw_find(10) == 15 && lnp_dtw_tuned(20),
          "a 17th: its change undone, the 16 kept (kit 10 too)");
    kit(10);
    CHECK(drum_tune[3] == 2 && drum_dec[3] == -1, "kit 10: its own still");
    drum_tune[3] = 0, drum_dec[3] = 0, frames(1);
    CHECK(!lnp_dtw_tuned(10), "kit 10 RESET: freed");
    kit(40);
    drum_dec[5] = 2, frames(1);
    CHECK(lnp_dtw_find(40) == 0 && drum_dec[5] == 2, "then the 17th: tuned, in the row freed");
    kit(25);
    CHECK(drum_tune[2] == 1 + 5 % 6, "kit 25: its own still (%d)", drum_tune[2]);
    CHECK(settings_later || song_dirty, "kept with the settings, written stopped (settings_later)");
    /* (Auditor B1) the settings object: persist_t as 2.2's, the SYN kits, the MIDI part, then the kits' table */
    {
        persist_t p;
        uint8_t kk[16], vv[16][16], mp0[MIDI_PART], mp1[MIDI_PART];
        dsu_bank_t d0;
        st_hdr_t h;
        uint32_t pal = settings.palette ^ 1u;
        memcpy(kk, lnp_dtw_kit, 16), memcpy(vv, lnp_dtw_v, sizeof vv);
        settings.palette = (uint8_t)pal, palette_set(settings.palette);
        ml_tab[0] = 0x1234u;                             /* (a LEARN entry: kept through) */
        midi_part_fill(mp0);
        d0 = dsu;
        /* 1. a 2.2 unit's object (no table): read whole, the table empty, the 16 values to the kit (first frame) */
        persist_fill(&p);
        CHECK(st_save3(OBJ_SETTINGS, &p, sizeof p, &dsu, sizeof dsu, mp0, sizeof mp0) == 0, "a 2.2 object written");
        memset(lnp_dtw_kit, 0x5A, 16), memset(lnp_dtw_v, 0x5A, sizeof vv);
        memset(lnp_dtw_kit, 0, 16), memset(lnp_dtw_v, 0, sizeof vv);
        memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
        persist_boot();
        midi_part_fill(mp1);
        CHECK(settings.palette == pal && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u && !memcmp(mp0, mp1, sizeof mp0),
              "2.2's object: the palette, the SYN kits, LEARN and the MIDI part as written");
        CHECK(!lnp_dtw_kit[0] && !lnp_dtw_load, "2.2's object: no table (the drums' values go to their kit, first frame)");
        /* 2. 2.3's: written with the table after the MIDI part; read back whole */
        memcpy(lnp_dtw_kit, kk, 16), memcpy(lnp_dtw_v, vv, sizeof vv);
        persist_fill(&p);
        CHECK(settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 &&
                  h.len == sizeof p + sizeof dsu + MIDI_PART + LNP_DTW_BLK, "2.3's object: the table last (%u B)", h.len);
        memset(lnp_dtw_kit, 0, 16), memset(lnp_dtw_v, 0, sizeof vv);
        memset(&dsu, 0, sizeof dsu), ml_tab[0] = 0, settings.palette = (uint8_t)(pal ^ 1u);
        persist_boot();
        midi_part_fill(mp1);
        CHECK(settings.palette == pal && !memcmp(&dsu, &d0, sizeof dsu) && ml_tab[0] == 0x1234u && !memcmp(mp0, mp1, sizeof mp0),
              "2.3's object: the palette, the SYN kits, LEARN and the MIDI part as written");
        CHECK(!memcmp(lnp_dtw_kit, kk, 16) && !memcmp(lnp_dtw_v, vv, sizeof vv) && lnp_dtw_load, "2.3's object: the table back");
        drum_tune[2] = 0, frames(1);
        CHECK(drum_tune[2] == 1 + 5 % 6, "2.3's object: kit 25's values to the drums (%d)", drum_tune[2]);
        /* 3. no kit tuned: the object exactly 2.2's (a unit taken back to 2.2 reads it) */
        memset(lnp_dtw_kit, 0, 16), memset(lnp_dtw_v, 0, sizeof vv);
        persist_fill(&p);
        CHECK(settings_write(&p) == 0 && st_current(OBJ_SETTINGS, &h) >= 0 &&
                  (h.len == sizeof p + sizeof dsu || h.len == sizeof p + sizeof dsu + MIDI_PART), "no kit tuned: 2.2's object (%u B)", h.len);
        /* 4. (Auditor L1) a stored table's impossible rows dropped */
        memcpy(lnp_dtw_kit, kk, 16), memcpy(lnp_dtw_v, vv, sizeof vv);
        lnp_dtw_kit[1] = 200u, lnp_dtw_kit[2] = lnp_dtw_kit[0];
        lnp_dtw_load = 1, frames(1);
        for (i = 0; i < 16u; i++)
            CHECK(lnp_dtw_kit[i] <= DRUM_KITS && (!lnp_dtw_kit[i] || lnp_dtw_find(lnp_dtw_kit[i] - 1u) == (int)i),
                  "L1: row %u a kit once (%u)", i, lnp_dtw_kit[i]);
        {
            uint32_t nk = 0;
            for (i = 0; i < 16u; i++)
                nk += kk[i] != 0;
            CHECK(nk >= 4u && lnp_dtw_kit[0] == kk[0] && lnp_dtw_kit[1] == kk[3] && lnp_dtw_kit[nk - 3u] == kk[nk - 1u] &&
                      !lnp_dtw_kit[nk - 2u], "L1: the others kept in order (%u rows)", nk);
        }
        /* 5. the settings' backup (object 1) never touches the table */
        memcpy(lnp_dtw_kit, kk, 16), memcpy(lnp_dtw_v, vv, sizeof vv);
        persist_fill(&p);
        lnp_dtw_kit[0] = 0x33u;
        CHECK(settings_restore(&p, sizeof p) == 0u && lnp_dtw_kit[0] == 0x33u, "PUT 1: the unit's table kept");
        memcpy(lnp_dtw_kit, kk, 16);
    }
    printf("lnp_dtw: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
