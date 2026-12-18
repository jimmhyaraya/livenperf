/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the Felucca update loader (firmware/loader/ldr_core.c): a fake
 * host serves a package over the SysEx protocol, the "device" flash starts as
 * another package's flash.bin (as if that firmware were installed).
 *   ldr_test OLD.fwsc NEW.fwsc
 * With -DBOARD_SMK37=1 (packages from fm1pkg_make.py --board smk37): the SMK-37 Pro windows (app area
 * up to 0x9D000, records 0x9D000..0xBFFFF) and the protected ranges BTIF / USRTRIM 0xC0000..0xC1FFF,
 * USR 0xF4000..0xFDFFF and key_mac 0xFF000 never touched, even with a valid-looking record in them. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)   /* (the sources' .pool sections: no Mach-O section names) */

#if BOARD_SMK37
#define FELUCCA_ID "ota-SMK-37 Pro_900"
#define T_APP_HI 0x9D000u                   /* end of the app area the loader writes */
#define T_REC 0xBFF00u                      /* the SMK build's update record (ota.c OTA_RES) */
#define T_REC2 0xAEF00u                     /* a record elsewhere in the VM (the stock app's staging is not fixed) */
#define T_ERASE_LO 0x9D000u                 /* records: the VM only */
#define T_ERASE_HI 0xC0000u                 /* nothing erased at or above (BTIF, USRTRIM, ...) */
#define T_DATA_LO 0u                        /* no store range skipped (user samples are in USRFLASH) */
#define T_DATA_HI 0u
#define T_USER 0xC2000u                     /* user sample data (USR1), outside the record window */
#define T_FL_OTHER 0x93000u                 /* another board's (the FM-1's) flash.bin size */
#define T_FL_OTHER_NAME "0x93000"
#define T_FL_NAME "0x9D000"
#else
#define FELUCCA_ID "ota-FM-1_900"
#define T_APP_HI 0x93000u
#define T_REC 0xE4F00u
#define T_REC2 0xE8F00u                     /* the stock firmware's */
#define T_ERASE_LO 0x4000u
#define T_ERASE_HI 0xFC000u
#define T_DATA_LO 0x97000u
#define T_DATA_HI 0xE0000u
#define T_USER 0xA0000u
#define T_FL_OTHER 0x9D000u                 /* an SMK-37 Pro package's flash.bin size */
#define T_FL_OTHER_NAME "0x9D000"
#define T_FL_NAME "0x93000"
#endif
#define FELUCCA_OTA_DRYRUN 0

static uint8_t nor[0x100000], *logical;
static size_t logical_len;
static uint8_t rx[1024];
static uint32_t rx_len, rx_full, now_ms, requests, erases, bad_range, record_cleared, f0_asked;
static uint32_t flip_addr = 0xFFFFFFFFu, flip_seen, flip_on;   /* serve addr's flip_on-th reply with a byte changed */
/* LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF 0.8 (after LIVEnPERF's tests/ldr_test.c): */
static uint32_t cut_after;                            /* the host gone after this many reads (a cut: power, cable) */
static uint32_t cut_prog, progs0;                     /* power gone at the app start's n-th page write */
static uint32_t corrupt_at, corrupt_nth, corrupt_from, served_nth;   /* serve a damaged byte at corrupt_at: only its
                                                      * corrupt_nth-th serving, or from its corrupt_from-th on, or always */
static uint32_t no_finish, mirror_progs;              /* the host never says "success"; programs at OTA_RES2 */

static uint32_t pack7(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 8;
        while (nb >= 7) { out[o++] = acc & 0x7F; acc >>= 7; nb -= 7; }
    }
    if (nb) out[o++] = acc & 0x7F;
    return o;
}
static uint32_t unpack7h(const uint8_t *in, uint32_t n, uint8_t *out)
{
    uint32_t acc = 0, nb = 0, o = 0;
    while (n--) {
        acc |= (uint32_t)*in++ << nb;
        nb += 7;
        if (nb >= 8) { out[o++] = (uint8_t)acc; acc >>= 8; nb -= 8; }
    }
    return o;
}

static int ota_wire_send(const uint8_t *p, uint32_t n)
{
    uint8_t u[64], m[600];
    uint32_t addr, len, i, s = 0;
    unpack7h(p + 1, n - 2, u);
    if (u[2] == 0x11) return 0;
    addr = u[7] | u[8] << 8 | u[9] << 16 | (uint32_t)u[10] << 24;
    len = u[11] | u[12] << 8 | u[13] << 16;
    requests++;
    if (cut_after && requests > cut_after)
        return 0;                                    /* no reply: gone */
    if (addr == 0xF0000000u && no_finish) {
        f0_asked++;
        return 0;                                    /* no reply */
    }
    memcpy(m, "\x00\x59\x30", 3);
    m[3] = (uint8_t)(len + 8); m[4] = (uint8_t)((len + 8) >> 8); m[5] = 0; m[6] = 0;
    memcpy(m + 7, &addr, 4);
    m[11] = (uint8_t)len; m[12] = (uint8_t)(len >> 8); m[13] = 0;
    if (addr >= 0xE0000000u) {
        f0_asked += addr == 0xF0000000u;
        memset(m + 14, 0, len);
        memcpy(m + 14, "success", 8);
    } else {
        if (addr + len > logical_len) { printf("read past the package %#x\n", addr); exit(1); }
        memcpy(m + 14, logical + addr, len);
        if (addr == flip_addr && ++flip_seen == flip_on)
            m[14 + len / 2u] ^= 0x10;                /* a transfer error the frame checksum does not see */
        if (corrupt_at && addr <= corrupt_at && corrupt_at < addr + len) {
            ++served_nth;
            if ((!corrupt_nth || served_nth == corrupt_nth) && (!corrupt_from || served_nth >= corrupt_from))
                m[14 + corrupt_at - addr] ^= 0x08;   /* (the frame's own checksum is fine: only the CRC sees it) */
        }
    }
    for (i = 6; i < 14 + len; i++) s += m[i];
    m[14 + len] = (uint8_t)~s;
    rx_len = pack7(m, 15 + len, rx);
    rx_full = 1;
    return 0;
}
static int ota_frame_get(const uint8_t **p, uint32_t *n) { if (!rx_full) return 0; *p = rx; *n = rx_len; return 1; }
static void ota_frame_done(void) { rx_full = 0; }
static uint32_t ota_now_ms(void) { return now_ms; }
static void ota_idle(void) { now_ms++; }
static int ota_erase(uint32_t off) { (void)off; return -1; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { (void)step; (void)code; }
static void ota_commit(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/ota.c"

static int ldr_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ldr_erase(uint32_t off)
{
    if (off < 0x4000u || off >= T_ERASE_HI || (off & 0xFFFu) || (off >= T_DATA_LO && off < T_DATA_HI) ||
        (off >= T_APP_HI && off < T_ERASE_LO)) bad_range++;
    if (off < 0x4000u) { printf("ERASE IN THE HEAD %#x\n", off); exit(1); }
    erases++;
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int ldr_prog(uint32_t off, const void *p, uint32_t n)
{
    const uint8_t *s = p;
    uint32_t i;
#ifdef OTA_RES2
    if (off >= OTA_RES2 && off + n <= OTA_RES2 + 112u && ((off & 0xFFu) + n) <= 256u) {   /* the record's mirror */
        mirror_progs++;
        for (i = 0; i < n; i++) nor[off + i] &= s[i];
        return 0;
    }
#endif
    if (off < 0x4000u || off + n > T_APP_HI || ((off & 0xFFu) + n) > 256u) bad_range++;
    if (cut_prog && off >= 0x4000u && off < 0x5000u && ++progs0 >= cut_prog) return -1;   /* (gone: nothing more) */
    for (i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
static void ldr_record_clear(void) { record_cleared++; }
static void ldr_progress(uint32_t done, uint32_t total) { (void)done; (void)total; }
#include "../firmware/loader/ldr_core.c"

static uint8_t *load_logical(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    uint8_t *raw = malloc(0x200000), *lg;
    size_t n, i;
    if (!f) { perror(path); exit(2); }
    n = fread(raw, 1, 0x200000, f);
    fclose(f);
    if (n < 20 * 48 + 0x400) { printf("%s: too short for a package\n", path); exit(2); }
    lg = malloc(n);
    for (i = 0; i < 20; i++) memcpy(lg + i * 47, raw + i * 48, 47);
    memcpy(lg + 20 * 47, raw + 20 * 48, n - 20 * 48);
    *len = n - 20;
    free(raw);
    return lg;
}

static uint32_t flash_off(const uint8_t *lg)        /* flash.bin offset in the logical image */
{
    uint8_t h[0x400];
    uint32_t i, n;
    memcpy(h, lg, sizeof h);
    ota_jl_enc(h, 0x40);
    n = ota_rd16(h + 8);
    for (i = 0; i < n; i++) {
        uint8_t *e = h + 0x40 + i * 0x50u;
        ota_jl_enc(e, 0x50);
        if (ota_rd16(e) == 0) return ota_rd32(e + 8);
    }
    return 0;
}

/* rewrite flash.bin's size in the logical image's UFW entry list (the entries' and the header's CRCs too): a package
 * of the same chip whose app area is another board's size */
static void set_fl_size(uint8_t *lg, uint32_t size)
{
    uint8_t h[0x40 + 11 * 0x50];
    uint32_t i, n;
    memcpy(h, lg, sizeof h);
    ota_jl_enc(h, 0x40);
    n = ota_rd16(h + 8);
    for (i = 0; i < n; i++) {
        uint8_t *e = h + 0x40 + i * 0x50u;
        ota_jl_enc(e, 0x50);
        if (ota_rd16(e) == 0)
            ota_wr32(e + 12, size);
        ota_jl_enc(e, 0x50);
    }
    ota_wr16(h + 2, ota_crc16(h + 0x40, n * 0x50u, 0));   /* (over the entries as stored) */
    ota_wr16(h, ota_crc16(h + 2, 0x3E, 0));
    ota_jl_enc(h, 0x40);
    memcpy(lg, h, 0x40 + n * 0x50u);
}

static int check(const char *what, int ok) { printf("%-56s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }

static void put_record_at(uint32_t at)              /* a valid update record (the SPL runs the loader) */
{
    uint8_t r[112] = {0};
    r[2] = 0x0D; r[3] = 0x5A; r[4] = 0x01; r[5] = 0x5A; r[6] = 0x41; r[7] = 0x54;
    ota_wr16(r, ota_crc16(r + 2, 78, 0));
    memcpy(nor + at, r, sizeof r);
}

#if BOARD_SMK37
/* the SMK's protected ranges: a pattern, and a valid-looking record in BTIF, USRTRIM and USR */
static const uint32_t PROT[][2] = {{0xC0000u, 0xC2000u}, {0xF4000u, 0xFE000u}, {0xFF000u, 0x100000u}};
static uint8_t prot_img[sizeof nor];
static void protect_fill(void)
{
    uint32_t i, k;
    for (k = 0; k < sizeof PROT / sizeof PROT[0]; k++)
        for (i = PROT[k][0]; i < PROT[k][1]; i++)
            nor[i] = (uint8_t)(i * 13u + 5u);
    memcpy(nor + 0xC1224u, "trimdat", 8);
    put_record_at(0xC1F00u);                       /* USRTRIM sector: must never be erased */
    put_record_at(0xC0F00u);                       /* BTIF */
    put_record_at(0xF4F00u);                       /* USR */
    memcpy(prot_img, nor, sizeof nor);
}
static int protect_ok(void)
{
    uint32_t k;
    for (k = 0; k < sizeof PROT / sizeof PROT[0]; k++)
        if (memcmp(nor + PROT[k][0], prot_img + PROT[k][0], PROT[k][1] - PROT[k][0]))
            return 0;
    return 1;
}
#else
static void protect_fill(void) {}
static int protect_ok(void) { return 1; }
#endif

int main(int argc, char **argv)
{
    size_t olen;
    static uint8_t user[0x1000];
    uint8_t *old, head[0x4000];
    uint32_t ofo, nfo, i;
    int bad = 0, rc;
    if (argc < 3) { printf("usage: ldr_test OLD.fwsc NEW.fwsc\n"); return 2; }
    old = load_logical(argv[1], &olen);
    logical = load_logical(argv[2], &logical_len);
    ofo = flash_off(old);
    nfo = flash_off(logical);
    /* device: OLD installed, plus a valid update record at T_REC (Felucca's step 1; FM-1 0xE4F00) and T_REC2 (FM-1:
     * the stock firmware's 0xE8F00, a first install from it); user sample data that looks like a record */
    memset(nor, 0xFF, sizeof nor);
    memcpy(nor, old + ofo, T_APP_HI);
    protect_fill();
    memcpy(head, nor, sizeof head);
    put_record_at(T_REC);
    put_record_at(T_REC2);
    for (i = 0; i < 0x1000u; i++) nor[T_USER + i] = (uint8_t)(i * 7u);
    put_record_at(T_USER + 0xF00u);
    memcpy(user, nor + T_USER, sizeof user);
    /* 1.6.1: flash.bin must be exactly this board's [0, app area end): a package with another board's size (an
     * SMK-37's app area ends at 0x9D000, the FM-1's at 0x93000; one byte short too) is refused before any erase */
    {
        static const uint32_t SZ[2] = {T_FL_OTHER, LDR_APP_HI - 1u};
        uint32_t k;
        for (k = 0; k < 2u; k++) {
            set_fl_size(logical, SZ[k]);
            erases = 0;
            rc = ldr_session();
            bad += check(k ? "flash.bin a byte short of the app area: refused, nothing erased" :
                             "another board's size (" T_FL_OTHER_NAME "): refused (-14), nothing erased",
                         rc == -14 && erases == 0 && !memcmp(nor + 0x4000, old + ofo + 0x4000, T_APP_HI - 0x4000));
        }
        set_fl_size(logical, LDR_APP_HI);           /* back: this board's size, the install below takes it */
        requests = 0;
    }
    /* a damaged package (one byte deep in the app area): refused before anything is erased */
    {
        size_t at = nfo + 0x50123u;
        logical[at] ^= 0x01;
        erases = 0;
        rc = ldr_session();
        bad += check("damaged package (flash.bin CRC) refused, nothing erased", rc == -12 && erases == 0 &&
                     !memcmp(nor + 0x4000, old + ofo + 0x4000, T_APP_HI - 0x4000) && nor[T_REC + 6u] == 0x41);
        logical[at] ^= 0x01;
        requests = 0;
    }
    /* a sector that comes in different the second time (a transfer error after the check) is read again */
    flip_addr = nfo + 0x20000u; flip_on = 2; flip_seen = 0;
    rc = ldr_session();
    printf("  rc %d, %u requests, %u sector erases\n", rc, requests, erases);
    bad += check("install completes (flash.bin exactly the app area, " T_FL_NAME ")", rc == 0);
    bad += check("a sector changed in transfer after the check is read again", flip_seen == 3);
    flip_addr = 0xFFFFFFFFu;
    bad += check("app area == the new package's flash.bin", !memcmp(nor + 0x4000, logical + nfo + 0x4000, T_APP_HI - 0x4000));
    bad += check("flash head [0, 0x4000) untouched", !memcmp(nor, head, sizeof head));
    bad += check("finish asked (0xF0000000)", f0_asked >= 1);
    bad += check("update records cleared (RAM + flash: ours, the other one)",
                 record_cleared && nor[T_REC + 6u] == 0xFF && nor[T_REC2 + 6u] == 0xFF);
    bad += check("user sample data that looks like a record is kept", !memcmp(nor + T_USER, user, sizeof user));
    bad += check("no write outside the allowed windows", bad_range == 0);
    /* same package again: nothing to erase */
    erases = 0; requests = 0;
    rc = ldr_session();
    bad += check("re-run with the same package erases nothing", rc == 0 && erases == 0);
    /* a package for another chip key is refused before any erase */
    {
        uint8_t save = logical[nfo + 0x4000 + 5];
        logical[nfo + 0x4000 + 5] ^= 0x5A;           /* app area head no longer decrypts */
        memcpy(nor, old + ofo, T_APP_HI);
        erases = 0;
        rc = ldr_session();
        bad += check("foreign key / damaged app head refused, nothing erased", rc == -6 && erases == 0);
        logical[nfo + 0x4000 + 5] = save;
    }
    /* LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF 0.8 */
    {
        const uint8_t r6 = 0x41;                     /* byte 6 of a valid record ("AT"); 0xFF once erased */
        static const uint32_t PCT[] = {3, 10, 35, 60, 70, 97, 99, 0};   /* (0: in the app start's own reads, at the end) */
        static const uint32_t AT[] = {1, 8, 16};
        uint32_t c, j, full, blank, moved;
#define T_FRESH() (memcpy(nor, old + ofo, T_APP_HI), put_record_at(T_REC), record_cleared = 0, requests = 0, \
                   erases = 0, mirror_progs = 0)
#define T_NEW_APP() (!memcmp(nor + 0x4000, logical + nfo + 0x4000, T_APP_HI - 0x4000))
#define T_OLD_APP() (!memcmp(nor + 0x4000, old + ofo + 0x4000, T_APP_HI - 0x4000))
#ifdef OTA_RES2
#define T_MIRROR_KEPT() (nor[OTA_RES2 + 6u] == r6 && !memcmp(nor + OTA_RES2, nor + T_REC, 112))
#define T_MIRROR_GONE() (nor[OTA_RES2 + 6u] == 0xFF)
#else
#define T_MIRROR_KEPT() 1
#define T_MIRROR_GONE() 1
#endif
        /* no "success" from the host: the app is written, the record stays (the host can finish later) */
        T_FRESH();
        no_finish = 1;
        rc = ldr_session();
        bad += check("no \"success\" from the host: the record stays", rc == LDR_ENOFIN && !record_cleared &&
                     nor[T_REC + 6u] == r6 && T_MIRROR_KEPT() && T_NEW_APP());
        no_finish = 0;
        rc = ldr_session();
        bad += check("... and the next session finishes", rc == 0 && record_cleared && nor[T_REC + 6u] == 0xFF &&
                     T_MIRROR_GONE() && T_NEW_APP());
        /* a cut at any point (power, cable): the old app whole, or its start blank, the record kept; the next
         * session finishes (LIVEnPERF: the SMK-37 Elite, 2026-12-08) */
        T_FRESH();
        rc = ldr_session();
        full = requests;
        for (c = 0; c < sizeof PCT / sizeof PCT[0]; c++) {
            T_FRESH();
            cut_after = PCT[c] ? full * PCT[c] / 100u : full - 5u;
            rc = ldr_session();
            for (j = 0x4000, blank = 1; j < 0x5000; j++)
                blank &= nor[j] == 0xFFu;
            moved = !T_OLD_APP();
            printf("  cut at %u%% (0: the end; %u of %u reads): rc %d, app start %s, app %s\n", PCT[c], cut_after,
                   full, rc, blank ? "blank" : "kept", moved ? "partly written" : "as before");
            cut_after = 0;
            bad += check("a cut: the old app whole, or its start blank; the record kept", rc != 0 && (blank || !moved) &&
                         !record_cleared && nor[T_REC + 6u] == r6);
#ifdef OTA_RES2
            bad += check("... the record also at 0xBEF00 once the app start is blanked", !blank ||
                         (mirror_progs > 0 && T_MIRROR_KEPT()));
#endif
            rc = ldr_session();
            bad += check("... the next session finishes", rc == 0 && record_cleared && nor[T_REC + 6u] == 0xFF &&
                         T_MIRROR_GONE() && T_NEW_APP());
        }
        /* a cut while the app start itself is written, last (Auditor L1): its first page is the last one */
        for (c = 0; c < 3u; c++) {
            T_FRESH();
            progs0 = 0;
            cut_prog = AT[c];
            rc = ldr_session();
            cut_prog = 0;
            for (j = 0x4000, blank = 1; j < 0x4100; j++)
                blank &= nor[j] == 0xFFu;
            printf("  cut at the app start's page write %u: rc %d\n", AT[c], rc);
            bad += check("... its first page blank, the record kept", rc != 0 && blank && !record_cleared &&
                         nor[T_REC + 6u] == r6 && T_MIRROR_KEPT());
            rc = ldr_session();
            bad += check("... the next session finishes", rc == 0 && record_cleared && T_NEW_APP());
        }
        /* the app start served otherwise at the end (Auditor L2; servings: 1 the check of 2b, 2 the pass, 3 the end) */
        T_FRESH();
        corrupt_at = nfo + 0x4800u;
        corrupt_nth = 3, served_nth = 0;
        rc = ldr_session();
        bad += check("the app start served otherwise once at the end: read again, completes", rc == 0 &&
                     record_cleared && served_nth == 4 && T_NEW_APP());
        T_FRESH();
        corrupt_nth = 0, corrupt_from = 3, served_nth = 0;
        rc = ldr_session();
        for (j = 0x4000, blank = 1; j < 0x5000; j++)
            blank &= nor[j] == 0xFFu;
        bad += check("... otherwise every time at the end: -13, not written, the start blank, the record kept",
                     rc == -13 && blank && !record_cleared && nor[T_REC + 6u] == r6 && T_MIRROR_KEPT());
        corrupt_at = 0, corrupt_from = 0;
        rc = ldr_session();
        bad += check("... the next session finishes", rc == 0 && record_cleared && T_NEW_APP());
        /* a damaged package with the record set: refused before anything is erased, the record stays */
        T_FRESH();
        corrupt_at = nfo + 0x30123u;
        rc = ldr_session();
        corrupt_at = 0;
        bad += check("a damaged package: refused (-12), nothing erased, the record stays", rc == -12 && erases == 0 &&
                     !record_cleared && nor[T_REC + 6u] == r6 && T_OLD_APP());
        corrupt_at = nfo + 0x100u;                   /* in the head: never written, still in the package's CRC */
        rc = ldr_session();
        corrupt_at = 0;
        bad += check("... also when the damage is in the head", rc == -12 && erases == 0 && !record_cleared);
    }
    bad += check("no write outside the allowed windows (cut tests)", bad_range == 0);
    bad += check("protected ranges untouched (SMK: BTIF, USRTRIM, USR, key_mac)", protect_ok());
    printf("%s\n", bad ? "LOADER TEST FAILED" : "loader test passed");
    return bad != 0;
}
