/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.3 (Jim 2026-12-19): the drums' TUNE / DECAY a kit's (lnp_dtw.c): 16 kits remembered with the settings,
 * the 17th takes the oldest one's row ("KIT TUNING FULL: OLDEST REUSED"), RESET frees a row, a unit from before 2.3
 * gives its values to its kit, the settings' backup (object 1) carries the table, an older one leaves the unit's. FM-1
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
    /* the settings: the table in persist_t, a backup's restore takes it; an older backup's leaves the unit's */
    {
        persist_t p;
        uint8_t kk[16], vv[16][16];
        persist_fill(&p);
        CHECK(!memcmp(p.dtw_kit, lnp_dtw_kit, 16) && !memcmp(p.dtw, lnp_dtw_v, sizeof vv), "persist_fill: the table");
        memcpy(kk, lnp_dtw_kit, 16), memcpy(vv, lnp_dtw_v, sizeof vv);
        memset(lnp_dtw_kit, 0, 16), memset(lnp_dtw_v, 0, sizeof vv);
        drum_tune[2] = 0;
        CHECK(settings_restore(&p, sizeof p) == 0u && !memcmp(lnp_dtw_kit, kk, 16), "PUT 1: the backup's table");
        frames(1);
        CHECK(drum_tune[2] == 1 + 5 % 6, "PUT 1: kit 25's values to the drums (%d)", drum_tune[2]);
        lnp_dtw_kit[0] = 0x33u;
        CHECK(settings_restore(&p, PERSIST_SIZE_V24) == 0u && lnp_dtw_kit[0] == 0x33u,
              "PUT 1 from before 2.3 (no table): the unit's kept");
        memcpy(lnp_dtw_kit, kk, 16);
    }
    printf("lnp_dtw: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
