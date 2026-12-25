/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK-37 Pro flash map (LIVEnPERF; after Snoop37's tests/smk_flash_test.c, genkigenki/sloop-fm1 snoop37 259c7bb; DevOps
 * 2026-12-06: "a test that fails if anything touches 0x0-0x3FFF, 0xC0000-0xC1FFF, 0xF4000-0xFDFFF or 0xFF000+").
 * Build with -DBOARD_SMK37=1. Every 4 KiB sector of the 1 MiB part through the app's allow-list (FL_RANGE_OK /
 * FL_GUARD), the update loader's and ldr_core.c's record window: none may ever reach the head, BTIF / USRTRIM or
 * key_mac, and the loader never the stock USR resources (1.4: the app's USR2 0xEB000-0xFDFFF lies over them, DevOps'
 * 11 backups); the store's objects (storage.c: the SLOOP ones in FL_DATA, the setlist and songs in FL_LNP
 * 0xC2000-0xD5FFF), the user sample slots (eng_sample.c, 0xD6000, 0xEB000) and the OTA staging (ota.c) lie inside the
 * allowed windows; ranges that wrap or straddle a boundary are refused. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm1_cc.h"
#if !BOARD_SMK37
#error "build with -DBOARD_SMK37=1"
#endif
#include "fm1_flash_map.h"
#include "fm1_flash_id.h"
static int st_read(uint32_t off, void *dst, uint32_t n) { (void)off; (void)dst; (void)n; return -1; }
static int st_erase(uint32_t off) { (void)off; return -1; }
static int st_prog(uint32_t off, const void *src, uint32_t n) { (void)off; (void)src; (void)n; return -1; }
#include "../firmware/src/storage.c"
/* (LIVEnPERF 1.0) USER's banks 1-4 are SLOOP's projects' sectors, 5-6 its user banks' (read once, then theirs) */
static int ub_alias(uint32_t o, uint32_t o2)
{
    if (o2 >= OBJ_UB0) { uint32_t t = o; o = o2; o2 = t; }
    return o >= OBJ_UB0 && ((o - OBJ_UB0 < 4u && o2 == OBJ_PROJECT0 + o - OBJ_UB0) ||
                            (o - OBJ_UB0 >= 4u && o - OBJ_UB0 < 6u && o2 == OBJ_UPRESET0 + o - OBJ_UB0 - 4u) ||
                            (o - OBJ_UB0 >= 10u && o - OBJ_UB0 < 12u && o2 == OBJ_PATS - 2u + o - OBJ_UB0 - 10u) ||   /* (1.4:
                                                                        * the song banks 8, 9 the compact songs left; */
                            (o - OBJ_UB0 >= 12u && o2 == OBJ_SONG0 + 2u + o - OBJ_UB0 - 12u));   /* 1.4.1: 3..7) */
}
#define LDR_RANGE_OK(off, n) FL_LDR_RANGE_OK(off, n)       /* what loader.c uses on the SMK */
#define SMP_USER_SIZE 0x14000u                              /* eng_sample.c (it asserts USR1 = FL_SMP) */

static int bad;
static void check(const char *what, int ok) { printf("smk flash: %-80s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }

/* (1.4, Jim 2026-12-13) the stock USR resources 0xF4000-0xFDFFF: the app's sample slot USR2 may write them (the official
 * package rewrites them on a return to stock, DevOps), the update loader never */
static int protected_sector(uint32_t s)
{
    return s < 0x4000u || (s >= 0xC0000u && s < 0xC2000u) || s >= 0xFF000u;
}
static int usr_sector(uint32_t s) { return s >= 0xF4000u && s < 0xFE000u; }

int main(void)
{
    uint32_t s, o, c, leak_app = 0, leak_ldr = 0, leak_guard = 0, allowed = 0, in_store = 1, usr_app = 0, usr_ldr = 0;
    for (s = 0; s < 0x100000u; s += 0x1000u) {
        if (usr_sector(s)) {
            usr_app += FL_GUARD(s, 0x1000u) && FL_STORE_OK(s, 0x1000u) && !FL_PROTECTED(s, 0x1000u);
            usr_ldr += LDR_RANGE_OK(s, 0x1000u) || LDR_RANGE_OK(s + 0xF00u, 256u);
        }
        if (!protected_sector(s))
            continue;
        leak_app += FL_RANGE_OK(s, 0x1000u) || FL_STORE_OK(s, 0x1000u) || FL_RANGE_OK(s, 256u) || FL_RANGE_OK(s + 0xF00u, 256u);
        leak_ldr += LDR_RANGE_OK(s, 0x1000u) || LDR_RANGE_OK(s + 0xF00u, 256u);
        leak_guard += !FL_PROTECTED(s, 0x1000u) || !FL_PROTECTED(s + 0xF00u, 256u);
    }
    for (s = 0; s < 0x100000u; s += 0x1000u)
        allowed += FL_GUARD(s, 0x1000u);
    check("no protected sector passes the app's allow-list (erase, page)", leak_app == 0);
    check("no protected sector passes the loader's allow-list", leak_ldr == 0);
    check("the RAM driver's own net (FL_PROTECTED) covers every protected sector", leak_guard == 0);
    check("(1.4) the stock USR 0xF4000-0xFDFFF: the app's USR2 only, never the loader", usr_app == 10u && usr_ldr == 0);
    check("straddling ranges refused: 0xBF000+0x2000, 0xE9000+0x2000, 0x3000+0x2000",
          !FL_GUARD(0xBF000u, 0x2000u) && !FL_GUARD(0xE9000u, 0x2000u) && !LDR_RANGE_OK(0xBF000u, 0x2000u) &&
          !LDR_RANGE_OK(0x3000u, 0x2000u) && FL_PROTECTED(0xBF000u, 0x2000u) && FL_PROTECTED(0x3F00u, 0x200u));
    check("wrapping ranges refused (off + n past 4 GiB)",
          !FL_GUARD(0xBB000u, 0xFFFFF000u) && !LDR_RANGE_OK(0x9D000u, 0xFFFFFF00u) && FL_PROTECTED(0xBB000u, 0xFFFFF000u));
    check("(2.5) the language pack FL_LNG = 0x95000-0x9CFFF, the app area's last 32 KiB, exactly; the app below it never",
          FL_LNG_LO == 0x95000u && FL_LNG_HI == 0x9D000u && FL_GUARD(0x95000u, 0x8000u) && FL_GUARD(0x9C000u, 0x1000u) &&
          !FL_GUARD(0x94000u, 0x1000u) && !FL_GUARD(0x94F00u, 0x200u) && !FL_GUARD(0x94F00u, 256u) &&
          !FL_GUARD(0x9C000u, 0x2000u) && !FL_STORE_OK(0x95000u, 0x1000u));
    check("app windows: (2.5) FL_LNG, FL_DATA 0x9D000-0xBAFFF, FL_OTA -0xBFFFF, FL_LNP 0xC2000-0xD5FFF, FL_SMP -0xE9FFF, the marker, "
          "(1.4) FL_SMP2 0xEB000-0xFDFFF",
          FL_GUARD(0x9D000u, 0x1000u) && FL_GUARD(0xBA000u, 0x1000u) && FL_GUARD(0xBF000u, 0x1000u) &&
          FL_GUARD(0xC2000u, 0x1000u) && FL_GUARD(0xD5000u, 0x1000u) && FL_GUARD(0xD6000u, 0x1000u) &&
          FL_GUARD(0xE9000u, 0x1000u) && FL_GUARD(0xEA000u, 0x1000u) && FL_GUARD(0xEB000u, 0x1000u) &&
          FL_GUARD(0xFD000u, 0x1000u) && !FL_GUARD(0xFE000u, 0x1000u) && !FL_GUARD(0xFF000u, 0x1000u) &&
          !FL_GUARD(0x94000u, 0x1000u) && !FL_GUARD(0xC0000u, 0x1000u) && !FL_GUARD(0xC1000u, 0x1000u) &&
          allowed == (0xC0000u - 0x95000u + 0xFE000u - 0xC2000u) / 0x1000u);
    check("the stock marker sector 0xEA000: the whole sector only (its erase), never a page or a range into it",
          FL_STOCKTAG_OK(0xEA000u, 0x1000u) && !FL_GUARD(0xEA000u, 256u) && !FL_GUARD(0xEAF00u, 256u) &&
          !FL_GUARD(0xEAFF8u, 8u) && !FL_GUARD(0xE9000u, 0x2000u) && !FL_GUARD(0xEA000u, 0x2000u) &&
          !FL_GUARD(0xE9000u, 0x3000u) &&
          !FL_STORE_OK(0xEA000u, 0x1000u) && FL_STOCKTAG_OFF == 0xEAFF8u);
    check("loader: app area 0x4000-0x9CFFF, records 0x9D000-0xBFFFF only",
          LDR_RANGE_OK(0x4000u, 0x1000u) && LDR_RANGE_OK(0x9C000u, 0x1000u) && LDR_RANGE_OK(0xBF000u, 0x1000u) &&
          !LDR_RANGE_OK(0xC0000u, 0x1000u) && FL_REC_HI == 0xC0000u);
    for (o = 0; o < OBJ_COUNT; o++)
        for (c = 0; c < 2u; c++)
            in_store &= FL_STORE_OK(st_sector(o, c), 0x1000u) && FL_GUARD(st_sector(o, c), 0x1000u);
    {   /* every object's two copies distinct, none on the owner tag */
        uint32_t o2, c2, distinct = 1;
        for (o = 0; o < OBJ_COUNT; o++)
            for (c = 0; c < 2u; c++) {
                distinct &= st_sector(o, c) != ST_OWNER_OFF;
                for (o2 = 0; o2 < OBJ_COUNT; o2++)
                    for (c2 = 0; c2 < 2u; c2++)
                        if ((o != o2 || c != c2) && !ub_alias(o, o2) && st_sector(o, c) == st_sector(o2, c2))
                            distinct = 0;
            }
        check("storage.c: every object (A/B) in our store, no two share a sector, none on the owner tag",
              in_store && distinct && FL_GUARD(ST_OWNER_OFF, 0x1000u));
    }
    check("storage.c: the SLOOP objects in FL_DATA (projects from 0x9D000, settings 0xAD000/0xAE000, owner 0xAF000)",
          st_sector(OBJ_PROJECT0, 0) == 0x9D000u && st_sector(OBJ_SETTINGS, 0) == 0xAD000u &&
          st_sector(OBJ_SETTINGS, 1) == 0xAE000u && ST_OWNER_OFF == 0xAF000u && st_sector(OBJ_FM6BANK, 1) < FL_DATA_HI);
    check("storage.c: the setlist 0xC2000/0xC3000, the last song bank 0xD4000/0xD5000 (FL_LNP, DevOps' map)",
          st_sector(OBJ_SETLIST, 0) == 0xC2000u && st_sector(OBJ_SETLIST, 1) == 0xC3000u &&
          st_sector(OBJ_PATS - 1, 0) == 0xD4000u && st_sector(OBJ_PATS - 1, 1) == 0xD5000u);
    check("storage.c: (0.9) the pattern bank 0xB0000/0xB1000 (free below FL_OTA, DevOps' map)",
          OBJ_PATS == OBJ_UB0 - 1 && st_sector(OBJ_PATS, 0) == 0xB0000u && st_sector(OBJ_PATS, 1) == 0xB1000u);
    check("storage.c: (1.0) USER's banks: 1-4 SLOOP's projects', 5-6 its banks', 7-10 0xB2000..0xB9FFF, 11-12 (1.4) song "
          "banks 8, 9's 0xD2000..0xD5FFF, 13-17 (1.4.1) song banks 3..7's 0xC8000..0xD1FFF; the -test's log 0xBA000",
          OBJ_UB0 == OBJ_PATS + 1 && UP_NBANK == 17u && st_sector(OBJ_UB0, 0) == st_sector(OBJ_PROJECT0, 0) &&
              st_sector(OBJ_UB0 + 12, 0) == 0xC8000u && st_sector(OBJ_UB0 + 16, 1) == 0xD1000u &&
              st_sector(OBJ_SONG0 + 2, 0) == 0xC8000u &&
              st_sector(OBJ_UB0 + 10, 0) == 0xD2000u && st_sector(OBJ_UB0 + 11, 1) == 0xD5000u &&
              st_sector(OBJ_UB0 + 4, 1) == st_sector(OBJ_UPRESET0, 1) && st_sector(OBJ_UB0 + 6, 0) == 0xB2000u &&
              st_sector(OBJ_UB0 + 9, 1) == 0xB9000u && 0xBA000u + ST_SECTOR <= FL_DATA_HI);
    check("the user sample slot (eng_sample.c USR1) = FL_SMP 0xD6000-0xE9FFF, 80 KiB; its dummy 0xEA000 refused",
          FL_SMP_LO == 0xD6000u && FL_SMP_HI - FL_SMP_LO == SMP_USER_SIZE && FL_STORE_OK(FL_SMP_LO, SMP_USER_SIZE) &&
          !FL_STORE_OK(0xEA000u, 0x1000u) && !FL_GUARD(0xEA000u, 256u));
    check("(1.4) USR2 = FL_SMP2 0xEB000-0xFDFFF, 76 KiB, whole and page by page; never 0xFE000 (DevOps), the marker",
          FL_SMP2_LO == 0xEB000u && FL_SMP2_HI - FL_SMP2_LO == SMP_USER_SIZE - 0x1000u &&
          FL_STORE_OK(FL_SMP2_LO, SMP_USER_SIZE - 0x1000u) && FL_GUARD(FL_SMP2_LO, SMP_USER_SIZE - 0x1000u) &&
          FL_GUARD(0xFDF00u, 256u) && !FL_GUARD(0xFDF00u, 0x200u) && !FL_GUARD(FL_SMP2_LO, SMP_USER_SIZE) &&
          !FL_GUARD(0xFE000u, 256u) && !FL_GUARD(0xEA000u, SMP_USER_SIZE) && !FL_STORE_OK(0xEAF00u, 0x200u));
    check("ota.c staging 0xBB000-0xBFFFF inside FL_OTA, below BTIF", FL_GUARD(0xBB000u, 0x5000u) && 0xBB000u + 0x5000u <= FL_CAL_LO);
    check("FL_PLAIN_LO = the language pack's start 0x95000 (2.5; was the VM's, 0x9D000)", FL_PLAIN_LO == 0x95000u);
    check("FL_JEDEC_OK: 0xEB6014, 0x856014 (Puya) and 0xB36014 (UC25HQ80) on both SMK models, nothing else",
          FL_JEDEC_OK(0xEB6014u) && FL_JEDEC_OK(0x856014u) && FL_JEDEC_OK(0xB36014u) && !FL_JEDEC_OK(0u) &&
          !FL_JEDEC_OK(0xEF4014u) &&
          !FL_JEDEC_OK(0xFFFFFFu) && !FL_JEDEC_OK(0xEB6015u));
    printf("%s\n", bad ? "SMK FLASH TEST FAILED" : "smk flash test passed");
    return bad != 0;
}
