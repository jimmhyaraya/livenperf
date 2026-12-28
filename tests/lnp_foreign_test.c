/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7.2 (Jim, 2026-12-27: five USER presets gone, nothing said). The SMK-37's store found
 * with another firmware's tag or data (storage.c st_owner_check) on the real firmware, the editor's harness:
 *   1. ours: nothing asked, nothing erased; the stock firmware's VM, an empty part: taken, nothing asked
 *   2. the Yei Edition's tag and data: asked; not a byte of the store changed by playing, editing, SAVE, the autosave,
 *      the settings; HOME: KEPT, the same after it, and asked again at the next power-on; the banks are read
 *   3. SAVE let go before 3 s: nothing; held 3 s: erased, tagged ours, a restart asked, what is LIVEnPERF's alone kept
 *   4. only the tag lost: ours again, USER whole, nothing asked; a power cut in the erase: asked again */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#endif
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_foreign: FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static void user_put(uint32_t k, const char *n)
{
    up_rec_t r;
    memset(&r, 0, sizeof r);
    r.used = UP_USED, r.ver = UP_VER, r.engine = 0, r.np = P_COUNT;
    strcpy(r.name, n);
    CHECK(!up_putc(k, &r) && up_used(k), "USER %u not stored", k);
}
static uint8_t was[sizeof nor];
#if BOARD_SMK37
#define LO 0x9D000u
#define HI 0xBB000u
static int same(void) { return !memcmp(was + LO, nor + LO, HI - LO) && !memcmp(was + 0xC2000, nor + 0xC2000, 0x14000); }
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void hold(uint32_t b, uint32_t n) { bdown(b); frames(n); bup(b); frames(3); }
static void boot0(void) { persist_boot(), lnp_boot(), lnp_rebooted = 0, lnp_show = 0, lnp_fq_was = 0; }
static void boot(void) { boot0(), frames(70); }          /* (the question on the screen 1 s: it answers) */
static void yei(void)                                    /* what the Yei leaves: its tag, its settings, its presets' store */
{
    st_hdr_t h = {ST_MAGIC, OBJ_SETTINGS, 0, 7, 16, 0, {~0u, ~0u}, 0};
    memset(nor + LO, 0xFF, HI - LO);
    memcpy(nor + ST_OWNER_OFF, "SMK37DATAFELUCCA", 16);
    memset(nor + 0xAD100, 0x5A, 16), h.crc = st_crc32(nor + 0xAD100, 16), h.hcrc = st_crc32(&h, sizeof h - 4);
    memcpy(nor + 0xAD000, &h, sizeof h);
    memcpy(nor + 0xB1000, "YEIS\2\0\23\0", 8);
}
static int blank(uint32_t s) { uint32_t i; for (i = 0; i < 4096u; i++) if (nor[s + i] != 0xFF) return 0; return 1; }
#endif

int main(void)
{
    uint32_t i, n0;
    harness_init(), frames(30), lnp_gd = 0, song.playing = 0;
    user_put(0, "MINE A"), user_put(300, "MINE B"), user_put(500, "MINE C");
    if (!lnp_used(1))
        lnp_put(1, 1);
#if BOARD_SMK37
    settings_save();
    /* 1. */
    memcpy(was, nor, sizeof nor), fl_erases = 0;
    st_owner_check();
    CHECK(!st_foreign && !fl_erases && !memcmp(was, nor, sizeof nor), "1: our own store touched or asked");
    memset(nor + LO, 0xA5, HI - LO), st_owner_check();
    CHECK(!st_foreign && blank(0x9D000) && blank(0xB9000) && !memcmp(nor + ST_OWNER_OFF, "SMK37DATALNP\0\0\0", 16),
          "1: the stock VM not taken");
    memset(nor + LO, 0xFF, HI - LO), st_owner_check();
    CHECK(!st_foreign && !memcmp(nor + ST_OWNER_OFF, "SMK37DATALNP", 12), "1: an empty part not taken");
    memset(nor + LO, 0xFF, HI - LO), memcpy(nor + ST_OWNER_OFF, "SMK37DATAFELUCCA", 16), st_owner_check();
    CHECK(!st_foreign, "1: another's tag and no data: asked for nothing");
    /* 2. */
    yei(), memcpy(was, nor, sizeof nor), fl_erases = fl_progs = 0;
    boot();
    CHECK(st_foreign == 1 && lnp_used(1) && !up_used(0), "2: not asked, or the banks not read, or its data read as ours");
    boot0(), bdown(B_HOME), frames(20), bup(B_HOME), frames(3);   /* (HOME down since the boot picture, let go as it goes) */
    CHECK(st_foreign == 1, "2: a HOME from before the question answered it");
    frames(70);
    settings_save(), settings_later = 1, persist_flush_now(), lnp_set_save();
    CHECK(lnp_put(1, 1) != 0, "2: a bank said saved");
    for (i = 0; i < 40u; i++)
        fm1_ms += 5000, frames(4);
    CHECK(st_foreign == 1 && same() && !fl_erases && !fl_progs, "2: written while asking (%u erases)", fl_erases);
    press(B_ENV), press(B_GLO);
    CHECK(st_foreign == 1, "2: another button answered");
    hold(B_SAVE, 60);
    CHECK(st_foreign == 1 && !lnp_rebooted && same(), "3: SAVE let go at 1 s erased");
    press(B_HOME);
    CHECK(st_foreign == 2 && !strcmp(ui.msg, "KEPT: NOTHING IS SAVED") && same(), "2: HOME: %s", ui.msg);
    press(B_HOME), fm1_ms += 60000, TSEL->p[P_ATK]++, frames(200), fm1_ms += 60000, frames(200), hold(B_SAVE, 90);
    CHECK(!strcmp(ui.msg, "KEPT: NOTHING IS SAVED"), "2: SAVE after KEEP, a bank: %s", ui.msg);   /* (UX) */
    ui.msg[0] = 0, lnp_stage = 0, open_family(FAM_EDIT), frames(4), TSEL->p[P_DEC]++, frames(3), hold(B_SAVE, 90);
    CHECK(!strcmp(ui.msg, "KEPT: NOTHING IS SAVED"), "2: SAVE after KEEP, a preset: %s", ui.msg);
    lnp_stage = 1, frames(3);
    CHECK(same() && !fl_erases && !fl_progs, "2: written after KEEP");
    boot();
    CHECK(st_foreign == 1, "2: not asked at the next power-on");
    /* 3. */
    {   /* a USER bank of ours among it (the 9th, 0xB6000) */
        st_foreign = 0;
        st_owner_check(), st_foreign = 0;
        user_put(8u * UP_PER_BANK, "KEPT ONE");
        st_owner_check();
        CHECK(st_foreign == 1, "3: not asked with one of our banks there");
    }
    song.playing = 0, hold(B_SAVE, 200);
    CHECK(lnp_rebooted && !st_foreign, "3: SAVE held 3 s: not erased");
    CHECK(blank(0x9D000) && blank(0xAD000) && !memcmp(nor + ST_OWNER_OFF, "SMK37DATALNP\0\0\0", 16), "3: its data still there");
    boot();
    CHECK(!st_foreign && up_used(8u * UP_PER_BANK) && !up_used(0), "3: asked again, or our bank gone");
    user_put(1, "NEW ONE"), settings.lowcut ^= 1u, settings_save();
    CHECK(up_used(1), "3: not saved after the answer");
    /* 3b. the Yei's data beside USER banks of ours, with its tag and with no tag at all: asked, not a byte changed; ERASE:
     * all of the Yei's gone (its presets' first and last sectors too), our bank whole */
    for (i = 0; i < 2u; i++) {
        yei(), st_foreign = 0;
        memcpy(nor + 0xBA000, "YEIS\2\0\23\0", 8);
        up_bank_find(8), user_put(8u * UP_PER_BANK, "KEPT ONE");
        if (i)
            memset(nor + ST_OWNER_OFF, 0xFF, 4096);
        memcpy(was, nor, sizeof nor), fl_erases = fl_progs = 0;
        boot();
        CHECK(st_foreign == 1 && same() && !fl_erases && !fl_progs, "3b: the Yei's data by our bank, %s tag: not asked (%u) or written",
              i ? "no" : "its", st_foreign);
        song.playing = 0, hold(B_SAVE, 200), boot();
        CHECK(!st_foreign && up_used(8u * UP_PER_BANK), "3b: asked again, or our bank gone");
        CHECK(blank(0xAD000) && blank(0xB1000) && blank(0xBA000), "3b: the Yei's data left after ERASE");
    }
    user_put(1, "NEW ONE"), settings.lowcut ^= 1u, settings_save();
    /* 4. */
    memset(nor + ST_OWNER_OFF, 0xFF, 4096), boot();
    CHECK(!st_foreign && up_used(1) && up_used(8u * UP_PER_BANK) && !(blank(0xAD000) && blank(0xAE000)), "4: the tag lost: USER gone or asked (%u %d %d %d %d)", st_foreign, up_used(1), up_used(8u * UP_PER_BANK), blank(0xAD000), blank(0xAE000));
    yei(), boot(), fl_fail_at = 1;
    CHECK(st_take(1) && st_foreign, "4: a tag not written taken as ours");
    fl_fail_at = -1;
    yei(), memset(nor + LO, 0xFF, 0x10000), boot();      /* (cut before its last sectors, its settings among them) */
    CHECK(st_foreign == 1, "4: the erase cut: not asked again");
    CHECK(!st_take(1), "4: not taken");
    boot();
    user_put(0, "MINE A");
#endif
    printf(fails ? "lnp_foreign: %d FAILED\n" : "lnp_foreign: all ok\n", fails);
    return fails != 0;
}
