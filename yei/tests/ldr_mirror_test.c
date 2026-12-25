/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF Yei Edition (0.1.1): install-cut protection from LIVEnPERF 0.8 (this test from LIVEnPERF's
 * tests/ldr_mirror_test.c; no ldr_flash_known hook in the Yei loader).
 * LIVEnPERF (2026-12-08): the SMK update loader copies the flash update record an older app wrote at OTA_RES
 * (0xBFF00) to OTA_RES2 (0xBEF00, the stock 016 app's place) before it blanks the app start (ldr_core.c
 * ldr_record_mirror), only into an empty sector, only a valid record.   cc -DBOARD_SMK37=1 ... */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __attribute__(x)   /* (the sources' .pool sections: no Mach-O section names) */

#define FELUCCA_ID "ota-SMK-37 Pro_900"
#define FELUCCA_OTA_DRYRUN 0

static uint8_t nor[0x100000];
static uint32_t progs, bad;
static int ota_wire_send(const uint8_t *p, uint32_t n) { (void)p; (void)n; return 0; }
static int ota_frame_get(const uint8_t **p, uint32_t *n) { (void)p; (void)n; return 0; }
static void ota_frame_done(void) {}
static uint32_t ota_now_ms(void) { return 0; }
static void ota_idle(void) {}
static int ota_erase(uint32_t off) { (void)off; return -1; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { (void)off; (void)p; (void)n; return -1; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { (void)step; (void)code; }
static void ota_commit(const uint8_t *parm) { (void)parm; }
#include "../firmware/src/ota.c"

static int ldr_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ldr_erase(uint32_t off) { (void)off; bad++; return -1; }
static int ldr_prog(uint32_t off, const void *p, uint32_t n)
{
    const uint8_t *s = p;
    uint32_t i;
    if (off < 0x9D000u || off + n > 0xC0000u || ((off & 0xFFu) + n) > 256u)
        bad++;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    progs++;
    return 0;
}
static void ldr_record_clear(void) {}
static void ldr_progress(uint32_t done, uint32_t total) { (void)done; (void)total; }
#include "../firmware/loader/ldr_core.c"

static int fails;
static void check(const char *what, int ok) { printf("%-60s %s\n", what, ok ? "ok" : "FAIL"); fails += !ok; }

static void put_record(uint32_t at)
{
    uint8_t r[112] = {0};
    r[2] = 0x0D; r[3] = 0x5A; r[4] = 0x01; r[5] = 0x5A; r[6] = 0x41; r[7] = 0x54;
    memcpy(r + 8, "ota-SMK-37 Pro_016", 18);
    ota_wr32(r + 72, OTA_AREA);
    ota_wr16(r, ota_crc16(r + 2, 78, 0));
    memcpy(nor + at, r, sizeof r);
}

int main(void)
{
    _Static_assert(OTA_RES == 0xBFF00u && OTA_RES2 == 0xBEF00u, "the SMK's two places");
    /* Yei 0.1 (or Jr-106 / Felucca) updating: the record at 0xBFF00 only, the ~7 KB loader at 0xBB000 */
    memset(nor, 0xFF, sizeof nor);
    memset(nor + OTA_AREA, 0x5A, 7600);
    put_record(OTA_RES);
    ldr_record_mirror();
    check("record copied to 0xBEF00, the same 112 bytes", !memcmp(nor + OTA_RES2, nor + OTA_RES, 112) && !bad);
    progs = 0;
    ldr_record_mirror();
    check("a second time: nothing written (the sector holds it)", progs == 0);
    /* the sector not empty (a loader that reaches it, the stock one): left alone */
    memset(nor, 0xFF, sizeof nor);
    memset(nor + OTA_AREA, 0x5A, 0x4DE1);
    put_record(OTA_RES);
    progs = 0;
    ldr_record_mirror();
    check("0xBE000 not empty: nothing written", progs == 0);
    /* no valid record at 0xBFF00 (a warm reset only, or damaged): nothing */
    memset(nor, 0xFF, sizeof nor);
    put_record(OTA_RES);
    nor[OTA_RES + 20] ^= 1;
    progs = 0;
    ldr_record_mirror();
    check("a damaged record: not copied", progs == 0);
    memset(nor, 0xFF, sizeof nor);
    progs = 0;
    ldr_record_mirror();
    check("no record: nothing", progs == 0);
    printf("%s\n", fails ? "LOADER MIRROR TEST FAILED" : "loader mirror test passed");
    return fails != 0;
}
