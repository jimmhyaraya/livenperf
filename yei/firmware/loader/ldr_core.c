/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Felucca update loader, the portable part (step 2 of the M-UPGRADE update
 * protocol).
 *
 * The host serves the package ("logical image") with cmd 0x30 reads (ota.c).
 * The loader:
 *   1. reads the UFW header and finds flash.bin, which must be exactly
 *      [0, LDR_APP_HI): the head and this board's app area (the PRCT end), so
 *      another board's package (its app area another size) is refused;
 *   2. checks that the package's app area decrypts with THIS chip's key
 *      (taken from isd_config.ini in the device's own flash head), so a
 *      package for another key is refused before anything is erased;
 *   2b. reads the whole flash.bin once and checks it against the CRC16 of its
 *      UFW entry (the vendor tools' check), keeping each app sector's CRC16:
 *      a damaged or truncated package is refused before anything is erased;
 *   3. writes ONLY the app area [0x4000, 0x93000), sector by sector, skipping
 *      sectors that are already equal, and verifies each one; a sector that
 *      comes in different from the checked pass is read again, never written;
 *      the flash head (SPL, isd_config) is never written;
 *      LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF
 *      0.8: the first app sector is erased before any other sector changes and written LAST, its page 0
 *      last of all (Auditor L1), from a second serving checked against the
 *      CRC of 2b (L2): a cut (power, cable) leaves a blank app start, so the
 *      SPL does not boot a half-written app but runs the loader again from
 *      the flash update record; on the SMK the record an older app wrote only
 *      at OTA_RES (0xBFF00) is first copied to OTA_RES2 (0xBEF00);
 *   4. asks 0xF0000000 ("success"), then invalidates the update record (RAM
 *      and flash: 4K boundary - 256 between 0x93000 and 0xFC000, outside
 *      Felucca's store, where only user data lives) so the SPL boots the new
 *      app, and resets. No "success": the record stays (LDR_ENOFIN), the
 *      loader keeps waiting and the host can finish.
 * Power loss during 3: the record is still there, the SPL runs the loader
 * again on the next power-on and the host can resume.
 *
 * Hooks from the platform (loader.c, ldr_test.c):
 *   ldr_fread(off, p, n)  ldr_erase(off)  ldr_prog(off, p, n)   flash, 0 = ok
 *   ldr_record_clear()    forget the RAM update record
 *   ldr_progress(done, total)
 * plus the ota.c hooks (frames, time, idle). */
#define LDR_APP_LO 0x4000u
#if BOARD_SMK37
/* SMK-37 Pro: app area up to the stock PRCT end; records only in the VM, so ldr_records_drop can never
 * erase BTIF / USRTRIM (0xC0000..0xC1FFF, the key calibration) or anything above */
#define LDR_APP_HI 0x9D000u
#define LDR_REC_LO 0x9D000u
#define LDR_REC_HI 0xC0000u
/* records are dropped in the whole VM, where the stock app may have staged its own (its staging address is only
 * known at run time): the store there holds only Felucca's objects (commit records at +0, user samples are in
 * USRFLASH 0xC2000.., outside this window), so no skipped range */
#define LDR_DATA_LO 0u
#define LDR_DATA_HI 0u
_Static_assert(LDR_APP_HI <= LDR_REC_LO && LDR_REC_HI <= 0xC0000u && LDR_APP_LO >= 0x4000u,
               "SMK loader windows must stay below BTIF / USRTRIM and above the head");
#else
#define LDR_APP_HI 0x93000u
#define LDR_REC_LO 0x93000u                     /* update records live above the app ... */
#define LDR_REC_HI 0xFC000u                     /* ... and below Felucca's globals (Felucca's records: 0xE4F00, */
#define LDR_DATA_LO 0x97000u                    /* the stock firmware's: 0xE8F00), never in Felucca's store, whose */
#define LDR_DATA_HI 0xE0000u                    /* bytes (user samples) the host writes */
#endif
#define LDR_NSEC ((LDR_APP_HI - LDR_APP_LO) >> 12)

static int ldr_fread(uint32_t off, void *p, uint32_t n);
static int ldr_erase(uint32_t off);
static int ldr_prog(uint32_t off, const void *p, uint32_t n);
static void ldr_record_clear(void);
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

/* 2b. flash.bin [0, fl_size) from the host, before any erase: its CRC16 must be the UFW entry's (want); sc gets
 * the CRC16 of each app sector as it came in */
static int ldr_check(uint32_t fl_off, uint32_t fl_size, uint32_t want, uint16_t *sc, uint8_t *b)
{
    uint32_t i, n, crc = 0;
    for (i = 0; i < fl_size; i += n) {
        n = fl_size - i > 512u ? 512u : fl_size - i;
        if (ota_read(fl_off + i, b, n))
            return -7;
        crc = ota_crc16(b, n, crc);
        if (i >= LDR_APP_LO && i < LDR_APP_HI) {     /* (512-byte reads from 0: never across a sector) */
            uint32_t k = (i - LDR_APP_LO) >> 12;
            sc[k] = (uint16_t)ota_crc16(b, n, (i & 0xFFFu) ? sc[k] : 0u);
        }
    }
    return crc == want ? 0 : -12;
}

/* ---- LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF 0.8 ---- */
#define LDR_ENOFIN (-15)                                 /* no "success" from the host: the record stays */

/* one app sector as checked in 2b (its CRC16 in sc), read up to three times: -13 if it never comes in so */
static int ldr_get(uint32_t fl_off, uint32_t s, const uint16_t *sc, uint8_t *sec)
{
    uint32_t again, k;
    for (again = 0;; again++) {
        for (k = 0; k < 0x1000u; k += 512u)
            if (ota_read(fl_off + s + k, sec + k, 512))
                return -7;
        if (ota_crc16(sec, 0x1000u, 0) == sc[(s - LDR_APP_LO) >> 12])
            return 0;
        if (again == 2u)
            return -13;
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

#ifdef OTA_RES2
/* the SMK: an app before 0.1.1 (Yei 0.1, Jr-106, Felucca) wrote the flash record only at OTA_RES (0xBFF00), which
 * the SPL may not read; before the app start is blanked, the record is copied to OTA_RES2 (0xBEF00, the stock 016
 * app's place) when that sector is still empty (this loader, staged at OTA_AREA, ends below it), so a cut in this
 * very update resumes */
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

static int ldr_session(void)
{
    static uint8_t hdr[0x400], sec[0x1000], cur[0x1000];
    static uint16_t sc[LDR_NSEC];
    uint32_t i, k, fl_off, fl_size, ota_off, ota_len, key, s, want = ~0u, done = 0, first;   /* (want: no CRC16 if no flash.bin entry) */
    int rc;
    /* 1. UFW header + entry list (ota.c; it leaves the entries decoded in hdr) */
    if ((rc = ota_ufw(hdr, &fl_off, &fl_size, &ota_off, &ota_len)) != 0)
        return rc;
    if (!fl_off)
        return -3;
    if (fl_size != LDR_APP_HI)
        return -14;                                      /* another board's package: refused before any erase */
    for (i = 0; i < ota_rd16(hdr + 8); i++)
        if (ota_rd16(hdr + 0x40 + i * 0x50u) == 0)
            want = ota_rd16(hdr + 0x40 + i * 0x50u + 4u);   /* flash.bin's data CRC16 */
    /* 2. the package's app area must decrypt with this chip's key */
    if ((rc = ldr_chip_key(&key)) != 0)
        return -40 + rc;
    if (ota_read(fl_off + LDR_APP_LO, sec, 32))
        return -5;
    ldr_sfc(sec, 32, 0, key);
    if (ota_crc16(sec + 2, 30, 0) != ota_rd16(sec))
        return -6;                                       /* package for another chip key */
    /* 2b. the whole package first: nothing is erased for a damaged one */
    if ((rc = ldr_check(fl_off, fl_size, want, sc, sec)) != 0)
        return rc;
    /* 3. app area, sector by sector. LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF 0.8:
     *    the first app sector last, erased before any other sector changes, so a cut always leaves a blank app
     *    start and with it the SPL runs the loader from the flash record at the next power-on, not a half-written
     *    app (LIVEnPERF, the SMK-37 Elite 2026-12-08: the app start intact, a black screen) */
#ifdef OTA_RES2
    ldr_record_mirror();
#endif
    first = 0;                                           /* 1: the first sector differs, 2: and is blank now */
    for (s = LDR_APP_LO; s < LDR_APP_HI; s += 0x1000u) {
        if ((rc = ldr_get(fl_off, s, sc, sec)) != 0)
            return rc;
        if (ldr_fread(s, cur, 0x1000u))
            return -8;
        if (s == LDR_APP_LO) {
            first = !ota_memeq(sec, cur, 0x1000u);
            for (k = 0; first && k < 0x1000u && cur[k] == 0xFFu; k++)
                ;
            if (first && k == 0x1000u)
                first = 2;                               /* (a cut before: blank already) */
        } else if (!ota_memeq(sec, cur, 0x1000u)) {
            if (first != 2u && ldr_erase(LDR_APP_LO))
                return -9;
            first = 2;
            if ((rc = ldr_sector(s, sec, cur)) != 0)
                return rc;
        }
        done += 0x1000u;
        ldr_progress(done, LDR_APP_HI - LDR_APP_LO);
    }
    if (first) {                                         /* the app start, last: served again (L2), written, verified */
        if ((rc = ldr_get(fl_off, LDR_APP_LO, sc, sec)) != 0)
            return rc;                                   /* (served otherwise each time: the start stays blank) */
        if ((rc = ldr_sector(LDR_APP_LO, sec, cur)) != 0)
            return rc;
    }
    /* 4. finish: the host confirms, the record goes, the SPL boots the app */
    for (i = 0; i < 4u; i++)
        if (!ota_read(0xF0000000u, sec, 8))
            break;
    if (i == 4u)
        return LDR_ENOFIN;                               /* (Yei 0.1.1) the record stays */
    ldr_record_clear();
    for (s = LDR_REC_HI; s > LDR_REC_LO; s -= 0x1000u) {   /* flash records: 4K boundary - 256 */
        uint8_t r[80];
        if (s - 0x1000u >= LDR_DATA_LO && s - 0x1000u < LDR_DATA_HI)
            continue;                                    /* Felucca's store: user data that may look like one */
        if (ldr_fread(s - 0x100u, r, 80))
            break;
        if (ota_rd16(r + 6) == 0x5441u && ota_rd16(r) && ota_rd16(r) == ota_crc16(r + 2, 78, 0))
            ldr_erase(s - 0x1000u);
    }
    return 0;
}
