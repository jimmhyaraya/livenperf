/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the Felucca update loader (firmware/loader/ldr_core.c): a fake
 * host serves a package over the SysEx protocol, the "device" flash starts as
 * another package's flash.bin (as if that firmware were installed).
 *   ldr_test OLD.fwsc NEW.fwsc [FULL.fwsc]    FULL: a package as before LIVEnPERF 2.5, its app area used to the end */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FELUCCA_ID "ota-FM-1_900"
#define FELUCCA_OTA_DRYRUN 0

static uint8_t nor[0x100000], *logical;
static size_t logical_len;
static uint8_t rx[1024];
static uint32_t rx_len, rx_full, now_ms, requests, erases, bad_range, record_cleared, f0_asked;
static uint32_t cut_after, cut_prog, progs0;          /* cut_prog: power gone at the app start's n-th page */                             /* the host gone after this many reads (a cut: power, cable) */
static uint32_t corrupt_at, corrupt_once, no_finish, corrupt_nth, served_nth;   /* corrupt_nth: only its n-th serving */   /* the host serves a damaged byte / never says "success" */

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
    memcpy(m, "\x00\x59\x30", 3);
    m[3] = (uint8_t)(len + 8); m[4] = (uint8_t)((len + 8) >> 8); m[5] = 0; m[6] = 0;
    memcpy(m + 7, &addr, 4);
    m[11] = (uint8_t)len; m[12] = (uint8_t)(len >> 8); m[13] = 0;
    if (addr == 0xF0000000u && no_finish) {
        f0_asked++;
        return 0;                                    /* no reply */
    }
    if (addr >= 0xE0000000u) {
        f0_asked += addr == 0xF0000000u;
        memset(m + 14, 0, len);
        memcpy(m + 14, "success", 8);
    } else {
        if (addr + len > logical_len) { printf("read past the package %#x\n", addr); exit(1); }
        memcpy(m + 14, logical + addr, len);
        if (corrupt_at && addr <= corrupt_at && corrupt_at < addr + len && (!corrupt_nth || ++served_nth == corrupt_nth)) {
            m[14 + corrupt_at - addr] ^= 0x08;       /* (the frame's own checksum is fine: only the CRC sees it) */
            if (corrupt_once)
                corrupt_at = 0;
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
    if (off < 0x4000u || off >= 0xFC000u || (off & 0xFFFu)) bad_range++;
    if (off < 0x4000u) { printf("ERASE IN THE HEAD %#x\n", off); exit(1); }
    erases++;
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int ldr_prog(uint32_t off, const void *p, uint32_t n)
{
    const uint8_t *s = p;
    uint32_t i;
    if (off < 0x4000u || off + n > 0x93000u || ((off & 0xFFu) + n) > 256u) bad_range++;
    if (cut_prog && off >= 0x4000u && off < 0x5000u && ++progs0 >= cut_prog) return -1;   /* (gone: nothing more) */
    for (i = 0; i < n; i++) nor[off + i] &= s[i];
    return 0;
}
static void ldr_record_clear(void) { record_cleared++; }
static uint32_t flash_unknown;
static int ldr_flash_known(void) { return !flash_unknown; }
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

/* the app area as the package has it; (LIVEnPERF 2.5) in its last 32 KiB a sector the package has blank: as it was */
static int app_ok(const uint8_t *pkg, const uint8_t *was)
{
    uint32_t s, i;
    for (s = 0x4000; s < 0x93000; s += 0x1000) {
        for (i = 0; s >= 0x8B000 && i < 0x1000 && pkg[s + i] == 0xFF; i++)
            ;
        if (memcmp(nor + s, (i == 0x1000 ? was : pkg) + s, 0x1000)) return 0;
    }
    return 1;
}

static int check(const char *what, int ok) { printf("%-56s %s\n", what, ok ? "ok" : "FAIL"); return ok ? 0 : 1; }

static void put_record(void)                         /* a valid update record at 0xE4F00 (the SPL runs the loader) */
{
    uint8_t r[112] = {0};
    r[2] = 0x0D; r[3] = 0x5A; r[4] = 0x01; r[5] = 0x5A; r[6] = 0x41; r[7] = 0x54;
    ota_wr16(r, ota_crc16(r + 2, 78, 0));
    memcpy(nor + 0xE4F00, r, sizeof r);
}

int main(int argc, char **argv)
{
    size_t olen;
    uint8_t *old, head[0x4000];
    uint32_t ofo, nfo;
    int bad = 0, rc;
    if (argc < 3) { printf("usage: ldr_test OLD.fwsc NEW.fwsc\n"); return 2; }
    old = load_logical(argv[1], &olen);
    logical = load_logical(argv[2], &logical_len);
    ofo = flash_off(old);
    nfo = flash_off(logical);
    /* device: OLD installed, plus a valid update record at 0xE4F00 */
    memset(nor, 0xFF, sizeof nor);
    memcpy(nor, old + ofo, 0x93000);
    memcpy(head, nor, sizeof head);
    put_record();
    rc = ldr_session();
    printf("  rc %d, %u requests, %u sector erases\n", rc, requests, erases);
    bad += check("install completes", rc == 0);
    bad += check("app area == the new package's flash.bin", app_ok(logical + nfo, old + ofo));
    bad += check("flash head [0, 0x4000) untouched", !memcmp(nor, head, sizeof head));
    bad += check("finish asked (0xF0000000)", f0_asked >= 1);
    bad += check("update record cleared (RAM + flash)", record_cleared && nor[0xE4F06] == 0xFF);
    bad += check("no write outside the allowed windows", bad_range == 0);
    /* same package again: nothing to erase */
    erases = 0; requests = 0;
    rc = ldr_session();
    bad += check("re-run with the same package erases nothing", rc == 0 && erases == 0);
    /* a package for another chip key is refused before any erase */
    {
        uint8_t save = logical[nfo + 0x4000 + 5];
        logical[nfo + 0x4000 + 5] ^= 0x5A;           /* app area head no longer decrypts */
        memcpy(nor, old + ofo, 0x93000);
        erases = 0;
        rc = ldr_session();
        bad += check("foreign key / damaged app head refused, nothing erased", rc == -6 && erases == 0);
        logical[nfo + 0x4000 + 5] = save;
    }
    /* one bit damaged on the way, once: the CRC sees it, the next pass rewrites that sector */
    {
        const uint8_t r6 = 0x41;                     /* byte 6 of a valid record ("AT"); 0xFF once erased */
        memcpy(nor, old + ofo, 0x93000);
        put_record();
        record_cleared = 0;
        corrupt_at = nfo + 0x30123u;
        corrupt_once = 1;
        rc = ldr_session();
        bad += check("a byte damaged once: caught by the CRC, fixed by a 2nd pass", rc == 0 && record_cleared
                     && nor[0xE4F06] == 0xFF && app_ok(logical + nfo, old + ofo));
        /* the package itself damaged (every pass): the record stays, nothing is booted */
        memcpy(nor, old + ofo, 0x93000);
        put_record();
        record_cleared = 0;
        corrupt_at = nfo + 0x30123u;
        corrupt_once = 0;
        rc = ldr_session();
        bad += check("a damaged package: refused after 3 passes, the record stays", rc == -12 && !record_cleared
                     && nor[0xE4F06] == r6);
        corrupt_at = nfo + 0x100u;                   /* in the head: never written, still checked */
        rc = ldr_session();
        bad += check("... also when the damage is in the head", rc == -12 && !record_cleared);
        corrupt_at = 0;
        /* no "success" from the host: the record stays (the host can finish later) */
        no_finish = 1;
        rc = ldr_session();
        bad += check("no \"success\" from the host: the record stays", rc == -13 && !record_cleared && nor[0xE4F06] == r6);
        no_finish = 0;
        rc = ldr_session();
        bad += check("... and the next session finishes", rc == 0 && record_cleared && nor[0xE4F06] == 0xFF);
    }
    /* a cut at any point of the writing (power, cable): the app start is blank and the record stays, so the
     * SPL runs the loader at the next power-on; the next session finishes (the SMK-37 Elite, 2026-12-08) */
    {
        static const uint32_t PCT[] = {3, 10, 35, 70, 97, 99, 0};   /* (0: in the app start's own reads, at the end) */
        uint32_t c, j, full, blank, moved;
        memcpy(nor, old + ofo, 0x93000);
        put_record();
        requests = 0;
        rc = ldr_session();
        full = requests;
        for (c = 0; c < sizeof PCT / sizeof PCT[0]; c++) {
            memcpy(nor, old + ofo, 0x93000);
            put_record();
            record_cleared = 0;
            requests = 0;
            cut_after = PCT[c] ? full * PCT[c] / 100u : full - 5u;
            rc = ldr_session();
            for (j = 0x4000, blank = 1; j < 0x5000; j++)
                blank &= nor[j] == 0xFFu;
            moved = memcmp(nor + 0x4000, old + ofo + 0x4000, 0x93000 - 0x4000) != 0;
            printf("  cut at %u%% (0: the end; %u of %u reads): rc %d, app start %s, app %s\n", PCT[c], cut_after, full,
                   rc, blank ? "blank" : "kept", moved ? "partly written" : "as before");
            cut_after = 0;
            bad += check("a cut: the old app whole, or its start blank; the record kept", rc != 0 && (blank || !moved) &&
                         !record_cleared && nor[0xE4F06] == 0x41);
            rc = ldr_session();
            bad += check("... the next session finishes", rc == 0 && record_cleared && nor[0xE4F06] == 0xFF &&
                         app_ok(logical + nfo, old + ofo));
        }
    }
    /* a cut while the app start itself is written, last (Auditor L1): its first page is the last one, so the start
     * stays blank; the app start served otherwise the second time (L2): not written */
    {
        static const uint32_t AT[] = {1, 8, 16};
        uint32_t c, j, blank;
        for (c = 0; c < 3u; c++) {
            memcpy(nor, old + ofo, 0x93000);
            put_record();
            record_cleared = 0;
            progs0 = 0;
            cut_prog = AT[c];
            rc = ldr_session();
            cut_prog = 0;
            for (j = 0x4000, blank = 1; j < 0x4100; j++)
                blank &= nor[j] == 0xFFu;
            printf("  cut at the app start's page write %u: rc %d\n", AT[c], rc);
            bad += check("... its first page blank, the record kept", rc != 0 && blank && !record_cleared &&
                         nor[0xE4F06] == 0x41);
            rc = ldr_session();
            bad += check("... the next session finishes", rc == 0 && record_cleared &&
                         app_ok(logical + nfo, old + ofo));
        }
        memcpy(nor, old + ofo, 0x93000);
        put_record();
        record_cleared = 0;
        corrupt_at = nfo + 0x4800u;                  /* the app start: damaged when served again, at the end (L2) */
        corrupt_once = 1;
        corrupt_nth = 2, served_nth = 0;
        erases = 0;
        rc = ldr_session();
        corrupt_nth = 0;
        bad += check("the app start served otherwise at the end: caught, a 2nd pass completes", rc == 0 &&
                     record_cleared && erases > 0 &&
                     app_ok(logical + nfo, old + ofo));
        corrupt_at = 0;
    }
    /* another flash chip: nothing written, the records go (the old firmware starts again) */
    {
        memcpy(nor, old + ofo, 0x93000);
        put_record();
        record_cleared = 0;
        erases = 0;
        flash_unknown = 1;
        rc = ldr_session();
        bad += check("unknown flash chip: nothing written, record dropped", rc == -14 && record_cleared && erases == 1
                     && nor[0xE4F06] == 0xFF && !memcmp(nor, old + ofo, 0x93000));
        flash_unknown = 0;
    }
    /* (LIVEnPERF 2.5) the language pack in the app area's last 32 KiB: kept by the same package, by another 2.5, across a
     * cut; an update begun with a 2.5 and finished with a package that uses that area is that package, whole (C1) */
    {
        static uint8_t dev[0x93000];
        uint32_t i, k, full;
        memcpy(dev, logical + nfo, sizeof dev);
        for (i = 0x8B000; i < 0x90000; i++)
            dev[i] = (uint8_t)(i * 7u ^ i >> 8);
        memcpy(nor, dev, sizeof dev);
        put_record();
        erases = 0;
        rc = ldr_session();
        bad += check("a language: the same package erases nothing, it stays", rc == 0 && erases == 0 + 1 &&
                     !memcmp(nor + 0x4000, dev + 0x4000, 0x93000 - 0x4000));
        memcpy(dev + 0x4000, old + ofo + 0x4000, 0x8B000 - 0x4000);
        for (k = 0; k < 2u; k++) {                       /* another app under it; then the same, cut on the way */
            memcpy(nor, dev, sizeof dev);
            put_record();
            requests = 0;
            cut_after = k ? full * 60u / 100u : 0;
            rc = ldr_session();
            full = requests;
            if (k) {
                cut_after = 0;
                bad += check("... a cut: nothing of it written", rc != 0 && !memcmp(nor + 0x8B000, dev + 0x8B000, 0x8000));
                rc = ldr_session();
            }
            bad += check(k ? "... finished: the new app, the language" : "a new version: the new app, the language", rc == 0 &&
                         app_ok(logical + nfo, dev) && !memcmp(nor + 0x8B000, dev + 0x8B000, 0x8000));
        }
        if (argc > 3) {
            memcpy(nor, dev, sizeof dev);
            put_record();
            requests = 0, cut_after = full * 60u / 100u;
            rc = ldr_session();
            cut_after = 0;
            free(logical);
            logical = load_logical(argv[3], &logical_len);
            nfo = flash_off(logical);
            bad += check("a 2.5 cut, finished with a package that uses the area", rc != 0 && ldr_session() == 0);
            bad += check("... all of it there, byte for byte", !memcmp(nor + 0x4000, logical + nfo + 0x4000, 0x93000 - 0x4000));
        }
    }
    printf("%s\n", bad ? "LOADER TEST FAILED" : "loader test passed");
    return bad != 0;
}
