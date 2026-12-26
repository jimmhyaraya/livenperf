/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Host test of the user preset record (firmware/src/upreset.c, -DUP_HOST part):
 * UP_PUT parsing, a bank round trip through storage.c on a simulated NOR,
 * bank / record version checks, map-by-count. LIVEnPERF 1.0: 24 records of 160 B a bank (no pattern), the banks
 * where SLOOP's projects and its two banks were, the projects never written. 1.4: 42 of 90 B ("UPB3", up_pack: 8-bit
 * values, P_AT's high byte apart, a kind). */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __attribute__(x)
#define UP_HOST 1
#include "../firmware/src/core.h"

static uint8_t nor[0x100000];
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    const uint8_t *s = src;
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= s[i];
    return 0;
}
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"

static int check(const char *what, int ok)
{
    printf("%-46s %s\n", what, ok ? "ok" : "FAIL");
    return ok ? 0 : 1;
}

static uint32_t put_frame(uint8_t *a, uint32_t slot, uint32_t eng, const char *name, int32_t base)
{
    uint32_t n = 0, i;
    a[n++] = (uint8_t)slot;
    a[n++] = (uint8_t)eng;
    for (i = 0; name[i]; i++)
        a[n++] = (uint8_t)name[i];
    a[n++] = 0;
    for (i = 0; i < P_COUNT; i++) {
        uint32_t u = (uint32_t)(base + (int32_t)i + 8192);
        a[n++] = u & 127u;
        a[n++] = (u >> 7) & 127u;
    }
    for (i = 0; i < 16u; i++) {
        a[n++] = (uint8_t)(i % 3u ? 40u + i : 0u);  /* rests on 0, 3, 6 .. */
        a[n++] = (uint8_t)(i == 3u ? 4u : i % 3u ? 1u : 2u);   /* step 3: tie; slide on a rest drops */
    }
    return n;
}

int main(void)
{
    uint8_t a[640];
    up_rec_t r, got;
    (void)got;
    uint32_t n, slot = 99, i;
    int bad = 0, len, ok;
    int16_t v[P_NALL], def[P_NALL];
    memset(nor, 0xFF, sizeof nor);

    n = put_frame(a, 5, 2, "Bass One", -40);
    bad += check("UP_PUT frame < 640 bytes", 5u + n + 1u < 640u);
    bad += check("UP_PUT parses", up_parse(a, n, &r, &slot) == 0 && slot == 5u && r.engine == 2u &&
                                      up_valid(&r, UP_VER) && !memcmp(r.name, "Bass One", 8) && !r.name[8]);
    ok = 1;
    for (i = 0; i < P_COUNT; i++)
        ok &= r.p[i] == (int16_t)(-40 + (int32_t)i);
    bad += check("UP_PUT values (negative v14 too)", ok);
    bad += check("UP_PUT short frame -> args", up_parse(a, n - 1u, &r, &slot) == 1);
    n = put_frame(a, 127, 0, "X", 0);
    bad += check("UP_PUT slot 127 (< UP_SLOTS 336) ok", up_parse(a, n, &r, &slot) == 0 && slot == 127u);
    n = put_frame(a, 0, NENGINES, "X", 0);
    bad += check("UP_PUT bad engine -> args", up_parse(a, n, &r, &slot) == 1);
    n = put_frame(a, 0, 0, "", 0);
    bad += check("UP_PUT empty name -> args", up_parse(a, n, &r, &slot) == 1);
    n = put_frame(a, 0, 0, "THIRTEEN CHRS", 0);
    bad += check("UP_PUT 13-char name -> args", up_parse(a, n, &r, &slot) == 1);
    n = put_frame(a, 0, 0, "TWELVE CHARS", 0);
    bad += check("UP_PUT 12-char name ok", up_parse(a, n, &r, &slot) == 0 && !memcmp(r.name, "TWELVE CHARS", 12));
    {
        char nm[13];
        up_pack(up_crec(31), r.engine, "Low case", r.p, 0);
        up_name(31, nm);
        bad += check("name shown upper case", !strcmp(nm, "LOW CASE"));
    }
    {   /* (1.4) the stored record: values in 8 bits, P_AT's 16, the kind; back as they were (up_cparams) */
        int16_t w[P_NALL], d0[P_NALL];
        static const int16_t AT[] = {-8192, -3000, -129, -128, -1, 0, 1, 127, 128, 255, 256, 4133, 8191};
        for (i = 0; i < P_COUNT; i++)
            w[i] = (int16_t)((int32_t)(i * 37u % 256u) - 128), d0[i] = 0;
        ok = 1;
        for (n = 0; n < sizeof AT / sizeof AT[0]; n++) {
            w[P_AT] = AT[n];
            up_pack(up_crec(40), 3, "PACKED", w, 1u + n % 8u);
            up_cparams(up_crec(40), v, d0);
            ok &= !memcmp(v, w, P_COUNT * sizeof v[0]) && up_used(40) && up_crec(40)->kind == 1u + n % 8u && up_crec(40)->np == P_COUNT;
        }
        bad += check("pack: 8-bit values, P_AT -8192..8191, the kind", ok);
        w[0] = 300, w[1] = -300;
        up_pack(up_crec(40), 3, "PACKED", w, 9);
        up_cparams(up_crec(40), v, d0);
        bad += check("pack: past 8 bits held at the ends, a kind past 8: none", v[0] == 127 && v[1] == -128 &&
                                                                              up_crec(40)->kind == 0u);
        up_crec(40)->kind = 9u;
        bad += check("a kind past 8 read: not a record", !up_used(40));
        memset(up_crec(40), 0, sizeof(up_crec_t));
    }

    /* bank round trip through storage.c */
    n = put_frame(a, 17, 3, "Keys", 7);
    up_parse(a, n, &r, &slot);
    up_pack(up_crec(50), r.engine, "Keys", r.p, 2);         /* (bank 1: slots 42..83) */
    up_bank[1].magic = UP_BANK3_MAGIC;
    bad += check("bank fits one object", sizeof(up_bank_t) <= ST_PAYLOAD_MAX && UP_SLOTS == 504u && UP_NBANK == 13u);   /* (1.4.1: 13 banks; 2.7: the last one J-CZ1's envelopes) */
    bad += check("bank save", st_save(OBJ_UB0 + 1, &up_bank[1], sizeof up_bank[1]) == 0);
    {
        up_crec_t c = *up_crec(50);
        memset(up_bank, 0, sizeof up_bank);
        len = st_load(OBJ_UB0 + 1, &up_bank[1], sizeof up_bank[1]);
        up_bank_check(1, len);
        bad += check("bank load: the record is back", up_used(50) && !memcmp(up_crec(50), &c, sizeof c));
    }
    bad += check("other slots empty", !up_used(49) && !up_used(51) && !up_used(0) && !up_used(17));
    len = st_load(OBJ_UB0, &up_bank[0], sizeof up_bank[0]);
    up_bank_check(0, len);
    bad += check("bank 0 never written -> empty", len < 0 && !up_used(0));
    bad += check("banks 1-4 where SLOOP's projects were, 5-6 its banks'",
                 st_sector(OBJ_UB0, 0) == 0x97000u && st_sector(OBJ_UB0 + 3, 1) == 0x9E000u &&
                     st_sector(OBJ_UB0 + 4, 0) == 0xDC000u && st_sector(OBJ_UB0 + 5, 1) == 0xDF000u &&
                     st_sector(OBJ_UPRESET0 + 1, 1) == 0xDF000u);
    {
        static uint8_t was[2u * ST_SECTOR];
        memcpy(was, nor + st_sector(OBJ_UB0 + 2, 0), sizeof was);
        bad += check("SLOOP's sections: a save does nothing (RAM only), never read",
                     st_save(OBJ_PROJECT0 + 2, &r, sizeof r) == 0 && !memcmp(was, nor + st_sector(OBJ_UB0 + 2, 0), sizeof was) &&
                         st_load(OBJ_PROJECT0 + 2, &got, sizeof got) < 0);
    }
    up_bank_check(1, (int)sizeof up_bank[1] - 4);           /* another length */
    bad += check("bank of another length -> empty", !up_used(50));
    up_pack(up_crec(50), r.engine, "Keys", r.p, 2);
    up_bank[1].magic = 0;
    up_bank_check(1, (int)sizeof up_bank[1]);
    bad += check("bank without its magic (1.0's had none) -> empty", !up_used(50));
    up_pack(up_crec(50), r.engine, "Keys", r.p, 2);
    up_crec(50)->ver = 2u;
    bad += check("record of another version (1.0's 2) -> empty", !up_used(50));

    /* map by count: a record from a build with 2 parameters fewer */
    for (i = 0; i < P_COUNT; i++)
        def[i] = (int16_t)(1000 + i);
    r.np = P_COUNT - 2u;
    for (i = 0; i < P_COUNT; i++)
        r.p[i] = (int16_t)i;
    up_params(&r, v, def);
    ok = 1;
    for (i = 0; i < P_E0; i++)
        ok &= v[i] == (i < P_E0 - 2u ? (int16_t)i : def[i]);
    for (i = 0; i < 8u; i++)
        ok &= v[P_E0 + i] == (int16_t)(P_E0 - 2u + i);
    bad += check("np < P_COUNT: mapped by count", ok);
    /* a record saved before the SLICER (P_COUNT 53, P_E0 45): the four SLICER parameters (just
     * before P_E0) take their defaults, everything else keeps its id */
    r.np = 53;
    for (i = 0; i < 53u; i++)
        r.p[i] = (int16_t)(2000 + i);
    up_params(&r, v, def);
    ok = P_SLCR == 45 && P_SLDEPTH + 1 == P_CHORD && P_CHORD == 49 && P_TFLT == 50 && P_VLEAD == 52 && P_ITYPE == 53 && P_AT == 63 &&
         P_E0 == 64;   /* (LIVEnPERF 0.6: P_AT before P_E0) */
    for (i = 0; i < 45u; i++)
        ok &= v[i] == (int16_t)(2000 + i);
    for (i = P_SLCR; i < P_E0; i++)
        ok &= v[i] == def[i];
    for (i = 0; i < 8u; i++)
        ok &= v[P_E0 + i] == (int16_t)(2000 + 45 + i);
    bad += check("old record (np 53): SLICER, CHORD and FILTER defaults, E0..E7 kept", ok);
    /* a record of SLOOP 2.0 .. 2.3 (P_COUNT 58, P_E0 50): only the FILTER (2.4) takes its default */
    r.np = 58;
    for (i = 0; i < 58u; i++)
        r.p[i] = (int16_t)(3000 + i);
    up_params(&r, v, def);
    ok = 1;
    for (i = 0; i < P_TFLT; i++)
        ok &= v[i] == (int16_t)(3000 + i);
    for (i = P_TFLT; i < P_E0; i++)
        ok &= v[i] == def[i];
    for (i = 0; i < 8u; i++)
        ok &= v[P_E0 + i] == (int16_t)(3000 + 50 + i);
    bad += check("2.3 record (np 58): FILTER, STRUM, VLEAD and the 2.6 ten defaults, CHORD and E0..E7 kept", ok);
    /* a record of SLOOP 2.4 .. 2.5 (P_COUNT 61, P_E0 53): the ten of 2.6 (INSERT, FTYPE, ESYNC, LFO 2) default */
    r.np = 61;
    for (i = 0; i < 61u; i++)
        r.p[i] = (int16_t)(4000 + i);
    up_params(&r, v, def);
    ok = 1;
    for (i = 0; i < P_ITYPE; i++)
        ok &= v[i] == (int16_t)(4000 + i);
    for (i = P_ITYPE; i < P_E0; i++)
        ok &= v[i] == def[i];
    for (i = 0; i < 8u; i++)
        ok &= v[P_E0 + i] == (int16_t)(4000 + 53 + i);
    bad += check("2.5 record (np 61): the 2.6 parameters (INSERT, FTYPE, ESYNC, LFO 2) default, the rest and E0..E7 kept", ok);
    /* a record of SLOOP 1.0 (P_COUNT 57, P_E0 49): CHORD (SLOOP 2.0) takes its default */
    r.np = 57;
    for (i = 0; i < 57u; i++)
        r.p[i] = (int16_t)(3000 + i);
    up_params(&r, v, def);
    ok = 1;
    for (i = 0; i < P_CHORD; i++)
        ok &= v[i] == (int16_t)(3000 + i);
    ok &= v[P_CHORD] == def[P_CHORD];
    for (i = 0; i < 8u; i++)
        ok &= v[P_E0 + i] == (int16_t)(3000 + 49 + i);
    bad += check("SLOOP 1.0 record (np 57): CHORD default, the rest kept", ok);
    r.np = P_COUNT;
    for (i = 0; i < P_COUNT; i++)
        r.p[i] = (int16_t)i;
    up_params(&r, v, def);
    ok = 1;
    for (i = 0; i < P_COUNT; i++)
        ok &= v[i] == (int16_t)i;
    bad += check("np == P_COUNT: as stored", ok);

    printf("%s\n", bad ? "USER PRESET TEST FAILED" : "user preset test passed");
    return bad != 0;
}
