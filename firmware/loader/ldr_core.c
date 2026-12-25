/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca update loader, the portable part (step 2 of the M-UPGRADE update
 * protocol).
 *
 * The host serves the package ("logical image") with cmd 0x30 reads (ota.c).
 * The loader:
 *   1. reads the UFW header and finds flash.bin;
 *   2. checks that the package's app area decrypts with THIS chip's key
 *      (taken from isd_config.ini in the device's own flash head), so a
 *      package for another key is refused before anything is erased;
 *   3. writes ONLY the app area [0x4000, 0x93000), sector by sector, skipping
 *      sectors that are already equal (and, LDR_KEEP, blank ones over the language pack), and verifies each one; the first app
 *      sector is erased before any other changes and written last, after the
 *      CRC (a cut leaves a blank app start: the SPL then runs the loader); the
 *      flash head (SPL, isd_config) is never written;
 *   4. checks the CRC16 the package stores for flash.bin against everything it
 *      was served (the head too, which it never writes; a mismatch: up to two
 *      more passes, rewriting what differs), asks 0xF0000000 ("success"), then
 *      invalidates the update record (RAM and flash) so the SPL boots the new
 *      app, and resets. A damaged package or no "success" leaves the record:
 *      the loader stays (also after a power cycle) and the host can resume.
 * Power loss during 3: the record is still there, the SPL runs the loader
 * again on the next power-on and the host can resume.
 *
 * Hooks from the platform (loader.c, tests/ldr_test.c):
 *   ldr_fread(off, p, n)  ldr_erase(off)  ldr_prog(off, p, n)   flash, 0 = ok
 *   ldr_record_clear()    forget the RAM update record
 *   ldr_flash_known()     the flash chip is the 1 MiB part SLOOP's storage expects (else nothing is
 *                         written: the update records go and the old firmware starts again)
 *   ldr_progress(done, total)
 * plus the ota.c hooks (frames, time, idle). */
#define LDR_APP_LO 0x4000u
#if BOARD_SMK37
/* SMK-37 Pro (Snoop37): app area up to the stock PRCT end; records only in the VM, so ldr_records_drop can never
 * erase BTIF / USRTRIM (0xC0000..0xC1FFF, the key calibration) or anything above */
#define LDR_APP_HI 0x9D000u
#define LDR_REC_LO 0x9D000u
#define LDR_REC_HI 0xC0000u
_Static_assert(LDR_APP_HI <= LDR_REC_LO && LDR_REC_HI <= 0xC0000u && LDR_APP_LO >= 0x4000u,
               "SMK loader windows must stay below BTIF / USRTRIM and above the head");
#else
#define LDR_APP_HI 0x93000u
#define LDR_REC_LO 0x93000u                     /* update records live above the app ... */
#define LDR_REC_HI 0xFC000u                     /* ... and below Felucca's globals */
#endif

/* (LIVEnPERF 2.5) the app area's last 32 KiB hold the language pack the editor wrote (fm1_flash_map.h FL_LNG): a sector
 * there that the package has blank (all 0xFF, as every 2.5 package has the eight) is left as it is, so an update keeps
 * the language. One with anything in it is written as ever: the stock firmware and ours before 2.5 have code or tables
 * there, and an update begun with a 2.5 may be finished with one of them (Auditor 2026-12-21, C1) */
#define LDR_KEEP (LDR_APP_HI - 0x8000u)

static int ldr_fread(uint32_t off, void *p, uint32_t n);
static int ldr_erase(uint32_t off);
static int ldr_prog(uint32_t off, const void *p, uint32_t n);
static void ldr_record_clear(void);
static int ldr_flash_known(void);
static void ldr_progress(uint32_t done, uint32_t total);

/* SFC cipher: per 32-byte block, key ^ (block offset >> 2) */
static void ldr_sfc(uint8_t *p, uint32_t n, uint32_t base_off, uint32_t key)
{
    uint32_t i, j;
    for (i = 0; i < n; i += 32u) {
        uint32_t k = key ^ ((base_off + i) >> 2);
        for (j = 0; j < 32u && i + j < n; j++) {
            p[i + j] ^= (uint8_t)k;
            k = ((k << 1) ^ (k & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu;
        }
    }
}

/* chip key from the device's flash head: JLFS top entries (ENC 0xFFFF) -> isd_config.ini blob */
static int ldr_chip_key(uint32_t *key)
{
    uint8_t e[32], blob[34];
    uint32_t off, i, sum, k;
    for (off = 32; off < 0x400u; off += 32u) {
        if (ldr_fread(off, e, 32))
            return -1;
        ota_jl_enc(e, 32);
        if (ota_crc16(e + 2, 30, 0) != ota_rd16(e))
            return -2;
        if (!ota_memeq(e + 16, (const uint8_t *)"isd_config.ini", 15)) {
            if (ota_rd16(e + 14))
                return -3;                               /* last entry, not found */
            continue;
        }
        if (ldr_fread(ota_rd32(e + 4), blob, 34) || ota_crc16(blob, 32, 0) != ota_rd16(blob + 32))
            return -4;
        for (i = 0, sum = 0; i < 16u; i++)
            sum += blob[i];
        sum &= 0xFFu;
        sum = sum >= 0xE0u ? 0xAAu : sum <= 0x10u ? 0x55u : sum;
        for (i = 0, k = 0; i < 16u; i++)
            if ((uint32_t)(blob[16 + i] ^ blob[15 - i]) < sum)
                k |= 1u << i;
        *key = k;
        return 0;
    }
    return -3;
}

#define LDR_EBADPKG (-12)                       /* flash.bin as served does not match the package's CRC16 */
#define LDR_ENOFIN (-13)                        /* no "success" from the host */
#define LDR_EFLASH (-14)                        /* another flash chip: nothing written, the records dropped */

/* the update records (RAM, and flash: a 4K boundary - 256) go: the SPL boots the app */
static void ldr_records_drop(void)
{
    uint32_t s;
    ldr_record_clear();
    for (s = LDR_REC_HI; s > LDR_REC_LO; s -= 0x1000u) {
        uint8_t r[80];
        if (ldr_fread(s - 0x100u, r, 80))
            break;
        if (ota_rd16(r + 6) == 0x5441u && ota_rd16(r) && ota_rd16(r) == ota_crc16(r + 2, 78, 0))
            ldr_erase(s - 0x1000u);
    }
}

/* one sector written as sec: erase, program, verify (twice at most); its first page last (Auditor L1: the app
 * start's page 0 holds the app's head, so a cut inside this sector still leaves it blank) */
static int ldr_sector(uint32_t s, const uint8_t *sec, uint8_t *cur)
{
    uint32_t tries, k;
    for (tries = 0; tries < 2u; tries++) {
        if (ldr_erase(s))
            return -9;
        for (k = 256u; k <= 0x1000u; k += 256u)
            if (ldr_prog(s + k % 0x1000u, sec + k % 0x1000u, 256))
                return -10;
        if (ldr_fread(s, cur, 0x1000u))
            return -8;
        if (ota_memeq(sec, cur, 0x1000u))
            return 0;
    }
    return -11;                                          /* verify failed twice */
}

static int ldr_blank(const uint8_t *p)
{
    uint32_t i;
    for (i = 0; i < 0x1000u && p[i] == 0xFFu; i++)
        ;
    return i == 0x1000u;
}

#ifdef OTA_RES2
/* the SMK (2026-12-08): an app before 0.8 wrote the flash record only at OTA_RES (0xBFF00), which the SPL may not
 * read; before the app start is blanked, the record is copied to OTA_RES2 (0xBEF00, the stock 016 app's place) when
 * that sector is still empty (this loader, staged at OTA_AREA, ends below it), so a cut in this very update resumes */
static void ldr_record_mirror(void)
{
    uint8_t r[112], e[256];
    uint32_t i, k;
    if (ldr_fread(OTA_RES, r, sizeof r) || ota_rd16(r + 6) != 0x5441u || !ota_rd16(r) ||
        ota_rd16(r) != ota_crc16(r + 2, 78, 0))
        return;
    for (k = OTA_RES2 & ~0xFFFu; k < (OTA_RES2 & ~0xFFFu) + 0x1000u; k += sizeof e) {
        if (ldr_fread(k, e, sizeof e))
            return;
        for (i = 0; i < sizeof e; i++)
            if (e[i] != 0xFFu)
                return;                                  /* (a record there already, or anything else: left) */
    }
    for (k = 0; k < sizeof r; k += i) {                  /* (in the 256-byte pages' bounds) */
        i = 256u - ((OTA_RES2 + k) & 0xFFu);
        if (i > sizeof r - k)
            i = sizeof r - k;
        if (ldr_prog(OTA_RES2 + k, r + k, i))
            return;
    }
}
#endif

static int ldr_pass(void)
{
    static uint8_t hdr[0x400], sec[0x1000], cur[0x1000];
    uint32_t i, k, fl_off, fl_size, ota_off, ota_len, key, s, n, want, crc = 0, done = 0, first, c0 = 0;
    int rc;
    /* 1. UFW header + entry list (ota.c) */
    if ((rc = ota_ufw(hdr, &fl_off, &fl_size, &ota_off, &ota_len, &want)) != 0)
        return rc;
    if (!fl_off || fl_size < LDR_APP_HI)
        return -3;
    /* 2. the package's app area must decrypt with this chip's key */
    if ((rc = ldr_chip_key(&key)) != 0)
        return -40 + rc;
    if (ota_read(fl_off + LDR_APP_LO, sec, 32))
        return -5;
    ldr_sfc(sec, 32, 0, key);
    if (ota_crc16(sec + 2, 30, 0) != ota_rd16(sec))
        return -6;                                       /* package for another chip key */
    if (!ldr_flash_known()) {                            /* SLOOP would run without its storage and could not */
        ldr_records_drop();                              /* be updated again: keep the firmware there is */
        return LDR_EFLASH;
    }
    /* the head of flash.bin is never written, but it is part of the package's CRC */
    for (s = 0; s < LDR_APP_LO; s += 512u) {
        if (ota_read(fl_off + s, sec, 512))
            return -7;
        crc = ota_crc16(sec, 512, crc);
    }
#ifdef OTA_RES2
    ldr_record_mirror();
#endif
    /* 3. app area, sector by sector; the first app sector last: erased before any other sector changes and
     *    written only once the whole package checked out, so a cut (power, cable) always leaves a blank app
     *    start, and with it the SPL runs the loader from the flash record at the next power-on, not a half
     *    written app (the SMK-37 Elite, 2026-12-08: the app start intact, a black screen; "a blank app start:
     *    the flash update record", fm1-dev wiki, DUB-1) */
    first = 0;                                           /* 1: the first sector differs, 2: and is blank now */
    for (s = LDR_APP_LO; s < LDR_APP_HI; s += 0x1000u) {
        for (k = 0; k < 0x1000u; k += 512u)
            if (ota_read(fl_off + s + k, sec + k, 512))
                return -7;
        crc = ota_crc16(sec, 0x1000u, crc);
        if (ldr_fread(s, cur, 0x1000u))
            return -8;
        if (s == LDR_APP_LO) {
            c0 = ota_crc16(sec, 0x1000u, 0);             /* (Auditor L2: served again at the end, checked again) */
            first = !ota_memeq(sec, cur, 0x1000u);
            for (k = 0; first && k < 0x1000u && cur[k] == 0xFFu; k++)
                ;
            if (first && k == 0x1000u)
                first = 2;                               /* (a cut before: blank already) */
        } else if (!(s >= LDR_KEEP && ldr_blank(sec)) && !ota_memeq(sec, cur, 0x1000u)) {
            if (first != 2u && ldr_erase(LDR_APP_LO))
                return -9;
            first = 2;
            if ((rc = ldr_sector(s, sec, cur)) != 0)
                return rc;
        }
        done += 0x1000u;
        ldr_progress(done, LDR_APP_HI - LDR_APP_LO);
    }
    for (s = LDR_APP_HI; s < fl_size; s += n) {          /* (a flash.bin longer than the app area) */
        n = fl_size - s < 512u ? fl_size - s : 512u;
        if (ota_read(fl_off + s, sec, n))
            return -7;
        crc = ota_crc16(sec, n, crc);
    }
    /* 4. finish: the whole package arrived as it was built, the host confirms, the record goes,
     *    the SPL boots the app */
    if (crc != want)
        return LDR_EBADPKG;
    if (first) {                                         /* the app start, last: served again, written, verified */
        for (k = 0; k < 0x1000u; k += 512u)
            if (ota_read(fl_off + LDR_APP_LO + k, sec + k, 512))
                return -7;
        if (ota_crc16(sec, 0x1000u, 0) != c0)
            return LDR_EBADPKG;                          /* (served otherwise the second time: the start stays blank) */
        if ((rc = ldr_sector(LDR_APP_LO, sec, cur)) != 0)
            return rc;
    }
    for (i = 0; i < 4u; i++)
        if (!ota_read(0xF0000000u, sec, 8))
            break;
    if (i == 4u)
        return LDR_ENOFIN;
    ldr_records_drop();
    return 0;
}

/* a pass that does not add up (a byte damaged on the way) is run again: the host answers any read, so it
 * just serves the image once more and the sectors that differ are rewritten; a package that is damaged
 * itself fails every pass and the record stays */
static int ldr_session(void)
{
    int rc = LDR_EBADPKG;
    uint32_t pass;
    for (pass = 0; pass < 3u && rc == LDR_EBADPKG; pass++)
        rc = ldr_pass();
    return rc;
}
