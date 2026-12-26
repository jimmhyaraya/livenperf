/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * SMK-37 Pro map: from Snoop37 (genkigenki/sloop-fm1, snoop37 259c7bb, M. Geisler), LIVEnPERF's store per DevOps
 * (2026-12-06, smk37-instalacion-y-mapa-devops-es.txt) */
/* The flash map, per board (BOARD_SMK37, fm1_cc.h): which ranges the RAM flash driver (fm1_flash.h) may erase /
 * program. Macros and compile-time checks only, so host tests can include it. */
#pragma once
#include <stdint.h>
#include "fm1_cc.h"

/* [off, off + n) inside [lo, hi), without wrapping: off + n can overflow, and
 * the 1 MiB part ignores the high address bits, so a wrapped range lands low. */
#define FL_IN(off, n, lo, hi) ((uint32_t)(off) >= (lo) && (uint32_t)(off) <= (hi) && \
                               (uint32_t)(n) <= (hi) - (uint32_t)(off))

#if BOARD_SMK37
/* ---- SMK-37 Pro ----
 *   0x00000-0x03FFF  head (SPL, isd_config)                                      NEVER
 *   0x04000-0x94FFF  app area                                                    the update loader only (FL_APP)
 *   0x95000-0x9CFFF  its end, left blank by a 2.5 package (the stock PRCT end): the language pack   FL_LNG (LIVEnPERF 2.5)
 *   0x9D000-0xBAFFF  VM: the SLOOP store (projects, user presets, autosave, FM6, settings, the owner tag)  FL_DATA
 *   0xBB000-0xBFFFF  VM: M-UPGRADE loader staging + the update record (ota.c)   FL_OTA
 *   0xC0000-0xC0FFF  BTIF (Bluetooth pairing)                                    NEVER
 *   0xC1000-0xC1FFF  USRTRIM (key / pad / wheel calibration, "trimdat")          NEVER (read: velocity curves)
 *   0xC2000-0xD5FFF  LIVEnPERF: the setlist and 9 song banks, as the FM-1's (former USR1)   FL_LNP
 *   0xD6000-0xE9FFF  one user sample slot (former USR2)                          FL_SMP
 *                    (0xC2000-0xE9FFF: the stock firmware's key / knob / fader mapping until we write there)
 *   0xEA000-0xEAFFF  the stock end marker "usrdata" at 0xEAFF8: erased (only) before our first erase in
 *                    0xC2000-0xE9FFF (storage.c st_stock_touch), so a return to stock rebuilds its mapping
 *   0xEB000-0xFDFFF  LIVEnPERF 1.4 (Jim 2026-12-13; DevOps, 11 backups of Pro and Elite): the second user sample slot
 *                    USR2, 76 KiB                                                FL_SMP2
 *                    = 0xEB000-0xF3FFF, empty in every backup, and 0xF4000-0xFDFFF, the stock USR resources, which the
 *                    official package rewrites on a return to stock: the app may write there, the update loader never
 *                    (FL_LDR_NET). eng_sample.c checks each slot's data CRC at boot (a slot a return to stock overwrote
 *                    stays empty, never plays noise)
 *   0xFE000-0xFEFFF  empty in every backup, but undocumented and next to key_mac: unused (DevOps)
 *   0xFF000-0xFFFFF  key_mac                                                     NEVER
 * Everything is an explicit allow-list; the asserts keep each allowed window out of the protected ranges at
 * compile time, and the RAM driver refuses a protected range on its own (FL_GUARD). tests/smk_flash_test.c */
#define FL_HEAD_HI      0x00004000u                /* protected: [0, FL_HEAD_HI) */
#define FL_CAL_LO       0x000C0000u                /* protected: BTIF + USRTRIM */
#define FL_CAL_HI       0x000C2000u
#define FL_USRRES_LO    0x000F4000u                /* stock USR resources: protected from the update loader (FL_LDR_NET) */
#define FL_USRRES_HI    0x000FE000u
#define FL_KEYMAC_LO    0x000FF000u                /* protected: key_mac and above */
#define FL_APP_LO       0x00004000u                /* the update loader: the app area */
#define FL_APP_HI       0x0009D000u
#define FL_REC_LO       0x0009D000u                /* the update loader: where it may drop records (VM only) */
#define FL_REC_HI       0x000C0000u
#define FL_LNG_LO       0x00095000u                /* LIVEnPERF 2.5: the language pack, 32 KiB, the app area's end: no app */
#define FL_LNG_HI       0x0009D000u                /* there (tools/fm1pkg_make.py APP_SLOT; the loader leaves what a package
                                                    * has blank there as it is: ldr_core.c LDR_KEEP) */
#define FL_PLAIN_LO     FL_LNG_LO                  /* the plain XIP window: the pack, then the VM */
#define FL_DATA_LO      0x0009D000u                /* the SLOOP store (storage.c) */
#define FL_DATA_HI      0x000BB000u
#define FL_OTA_LO       0x000BB000u                /* M-UPGRADE loader staging, ota.c */
#define FL_OTA_HI       0x000C0000u
#define FL_LNP_LO       0x000C2000u                /* LIVEnPERF: the setlist and the song banks (storage.c) */
#define FL_LNP_HI       0x000D6000u
#define FL_SMP_LO       0x000D6000u                /* the user sample slot (eng_sample.c) */
#define FL_SMP_HI       0x000EA000u
#define FL_SMP2_LO      0x000EB000u                /* LIVEnPERF 1.4: the second user sample slot USR2 (eng_sample.c) */
#define FL_SMP2_HI      0x000FE000u
#define FL_USRF_LO      0x000C2000u                /* the stock USRFLASH: FL_LNP + FL_SMP */
#define FL_USRF_HI      0x000EA000u
#define FL_STOCKTAG_LO  0x000EA000u
#define FL_STOCKTAG_HI  0x000EB000u
#define FL_STOCKTAG_OFF 0x000EAFF8u
#define FL_STOCKTAG_OK(off, n) ((uint32_t)(off) == FL_STOCKTAG_LO && (uint32_t)(n) == FL_STOCKTAG_HI - FL_STOCKTAG_LO)
/* a window [lo, hi) is allowed: sector aligned, non-empty, and clear of every protected range */
#define FL_WIN_SAFE(lo, hi) ((lo) % 0x1000u == 0u && (hi) % 0x1000u == 0u && (lo) < (hi) && \
                             (lo) >= FL_HEAD_HI && (hi) <= FL_KEYMAC_LO && \
                             ((hi) <= FL_CAL_LO || (lo) >= FL_CAL_HI))
_Static_assert(FL_WIN_SAFE(FL_LNG_LO, FL_LNG_HI) && FL_LNG_HI == FL_APP_HI && FL_LNG_LO > FL_APP_LO, "SMK: FL_LNG");
_Static_assert(FL_WIN_SAFE(FL_DATA_LO, FL_DATA_HI), "SMK: FL_DATA overlaps a protected range");
_Static_assert(FL_WIN_SAFE(FL_OTA_LO, FL_OTA_HI), "SMK: FL_OTA overlaps a protected range");
_Static_assert(FL_WIN_SAFE(FL_LNP_LO, FL_LNP_HI), "SMK: FL_LNP overlaps a protected range");
_Static_assert(FL_WIN_SAFE(FL_SMP_LO, FL_SMP_HI), "SMK: FL_SMP overlaps a protected range");
_Static_assert(FL_WIN_SAFE(FL_SMP2_LO, FL_SMP2_HI) && FL_SMP2_LO == FL_STOCKTAG_HI && FL_SMP2_HI == FL_USRRES_HI &&
               FL_SMP2_HI - FL_SMP2_LO == FL_SMP_HI - FL_SMP_LO - 0x1000u, "SMK: FL_SMP2, after the stock marker, 76 KiB");
_Static_assert(FL_LNP_HI == FL_SMP_LO && FL_USRF_LO == FL_LNP_LO && FL_USRF_HI == FL_SMP_HI, "SMK: USRFLASH");
_Static_assert(FL_WIN_SAFE(FL_STOCKTAG_LO, FL_STOCKTAG_HI) && FL_STOCKTAG_LO == FL_USRF_HI &&
               FL_STOCKTAG_OFF + 8u == FL_STOCKTAG_HI, "SMK: the stock marker sector");
_Static_assert(FL_WIN_SAFE(FL_APP_LO, FL_APP_HI), "SMK: FL_APP overlaps a protected range");
_Static_assert(FL_WIN_SAFE(FL_REC_LO, FL_REC_HI), "SMK: FL_REC overlaps a protected range");
_Static_assert(FL_REC_HI == FL_CAL_LO && FL_OTA_HI <= FL_REC_HI && FL_OTA_LO >= FL_REC_LO,
               "SMK: the update record (OTA area) must lie in the loader's record window, below BTIF");
_Static_assert(FL_DATA_HI <= FL_OTA_LO && FL_APP_HI <= FL_DATA_LO, "SMK: windows overlap");
/* the update loader (loader.c): the app area, and records only in the VM below BTIF */
#define FL_LDR_RANGE_OK(off, n) (FL_IN(off, n, FL_APP_LO, FL_APP_HI) || FL_IN(off, n, FL_REC_LO, FL_REC_HI))
/* our own store: FL_DATA, the songs, the sample slots; the language pack is not of it (FL_RANGE_OK) */
#define FL_STORE_OK(off, n) (FL_IN(off, n, FL_DATA_LO, FL_DATA_HI) || FL_IN(off, n, FL_LNP_LO, FL_LNP_HI) || \
                             FL_IN(off, n, FL_SMP_LO, FL_SMP_HI) || FL_IN(off, n, FL_SMP2_LO, FL_SMP2_HI))
/* (LIVEnPERF 1.4) the update loader defines FL_LDR_NET: its net keeps the stock USR resources too */
#ifdef FL_LDR_NET
#define FL_NET_USR(off, n) FL_HITS(off, n, FL_USRRES_LO, FL_USRRES_HI)
#else
#define FL_NET_USR(off, n) 0
#endif
#ifndef FL_RANGE_OK
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_STOCKTAG_OK(off, n) || \
                             FL_IN(off, n, FL_LNG_LO, FL_LNG_HI))
#endif
/* the second, independent net in the RAM driver: [off, off + n) touches a protected range (also when a caller
 * supplies its own FL_RANGE_OK, as the update loader does) */
#define FL_HITS(off, n, lo, hi) ((uint32_t)(off) < (hi) && \
                                 ((uint32_t)(off) >= (lo) || (uint32_t)(n) > (lo) - (uint32_t)(off)))
#define FL_PROTECTED(off, n) (FL_HITS(off, n, 0u, FL_HEAD_HI) || FL_HITS(off, n, FL_CAL_LO, FL_CAL_HI) || \
                              FL_NET_USR(off, n) || (uint32_t)(off) >= FL_KEYMAC_LO || \
                              (uint32_t)(n) > FL_KEYMAC_LO - (uint32_t)(off))
#define FL_GUARD(off, n) (FL_RANGE_OK(off, n) && !FL_PROTECTED(off, n))
#else /* FM-1 */
#define FL_APP_HI       0x00093000u                /* the app area's end, the FM-1 VM's start */
#define FL_LNG_LO       0x0008B000u                /* LIVEnPERF 2.5: the language pack, 32 KiB, the app area's end: no app */
#define FL_LNG_HI       0x00093000u                /* there (tools/fm1pkg_make.py APP_SLOT; ldr_core.c LDR_KEEP) */
#define FL_PLAIN_LO     FL_LNG_LO                  /* the plain XIP window: the pack, then the VM */
_Static_assert(FL_LNG_HI == FL_APP_HI && FL_LNG_LO % 0x1000u == 0u, "FM-1: FL_LNG");
#define FL_DATA_LO      0x00097000u                /* Felucca main store */
#define FL_DATA_HI      0x000E0000u
#define FL_GLOB_LO      0x000FC000u                /* Felucca superblock / globals */
#define FL_GLOB_HI      0x000FF000u
#define FL_OTA_LO       0x000E0000u                /* M-UPGRADE loader staging, ota.c */
#define FL_OTA_HI       0x000E5000u
#define FL_FM6_LO       0x000E5000u                /* the FM6 patch bank (fm6_bank.c), A / B sectors; SLOOP 2.4 */
#define FL_FM6_HI       0x000E7000u
#define FL_USR4_LO      0x000E7000u                /* the user sample slot USR4 (eng_sample.c), 80 KiB; SLOOP 2.4 */
#define FL_USR4_HI      0x000FB000u
#define FL_PAT_LO       0x000FB000u                /* LIVEnPERF 0.9: the pattern bank's copy A (B: 0xDB000, in FL_DATA) */
#define FL_PAT_HI       0x000FC000u
/* Felucca's own store (projects, user samples; settings; the FM6 bank) */
#define FL_STORE_OK(off, n) (FL_IN(off, n, FL_DATA_LO, FL_DATA_HI) || FL_IN(off, n, FL_GLOB_LO, FL_GLOB_HI) || \
                             FL_IN(off, n, FL_FM6_LO, FL_FM6_HI) || FL_IN(off, n, FL_USR4_LO, FL_USR4_HI) || \
                             FL_IN(off, n, FL_PAT_LO, FL_PAT_HI))
/* Where the RAM driver may erase / program. The app build allows only its own
 * data regions; the update loader (firmware/loader) defines its own window. */
#ifndef FL_RANGE_OK
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_IN(off, n, FL_LNG_LO, FL_LNG_HI))
#endif
#define FL_GUARD(off, n) FL_RANGE_OK(off, n)
#endif /* BOARD_SMK37 */
