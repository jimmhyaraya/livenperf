/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5: the user's 16 drum kits, K1..K16, as kept (included by drums.c; Product Owner's specification,
 * especificacion-kits-y-respaldo-2.5, 2 and 3). The settings object's last part, "UKT1", written only while there is a
 * kit; then the parts before it (the MIDI part, the tunings) are written whole, each at its place.
 *   the part  0 "UKT1" | 4 kits, 16 | 5 bytes a kit, 60 | 6 0, 0 | 8 the kits
 *   a kit     0 0xA5 used, else free | 1 the factory kit it came from (DS_KITS' place 0..31), what its banks go back to |
 *             2 version 1 | 3 0 | 4 name, 8 letters, 0 after | 12 its 16 drums (lane_of_note's order), 3 B each:
 *             the kit it sounds from (DS_KITS) | TUNE -8..7, 4 bits, DECAY -4..3 << 4 | LEVEL -12..6 dB, signed */
#define LNP_UKT_N 16u
#define LNP_UKT_SZ 60u
#define LNP_UKT_MAGIC 0x31544B55u                      /* "UKT1" */
#define LNP_UKT_BLK (8u + LNP_UKT_N * LNP_UKT_SZ)
#define LNP_UKT_USED 0xA5u
#define LNP_UKT_VER 1u
#define LNP_UKT_NAME 4u
#define LNP_UKT_DR 12u
#define LNP_UKT_FROM 32u                               /* (the factory kits: DS_KITS' places) */
_Static_assert(LNP_UKT_DR + 16u * 3u == LNP_UKT_SZ, "a kit: its head, 16 drums");
static struct { uint8_t h[8], k[LNP_UKT_N][LNP_UKT_SZ]; } lnp_uktb;   /* (as the part: the backup reads it in place) */
#define lnp_ukt lnp_uktb.k
_Static_assert(sizeof lnp_uktb == LNP_UKT_BLK, "the part, byte by byte");
static uint32_t lnp_ukt_any(void)
{
    uint32_t k, n = 0;
    for (k = 0; k < LNP_UKT_N; k++)
        n += lnp_ukt[k][0] == LNP_UKT_USED;
    return n;
}
/* a kit as read: free unless it says used, version 1 and a factory kit it came from; what is out of range mended (a drum
 * of no kit: the origin's; TUNE, DECAY, LEVEL: 0) */
static void lnp_ukt_fix(uint8_t *u)
{
    uint32_t i;
    if (u[0] != LNP_UKT_USED || u[1] >= LNP_UKT_FROM || u[2] != LNP_UKT_VER) {
        memset(u, 0, LNP_UKT_SZ);
        return;
    }
    u[3] = 0;
    for (i = 0; i < 8u && u[LNP_UKT_NAME + i] >= 32u && u[LNP_UKT_NAME + i] < 127u; i++)
        ;
    for (; i < 8u; i++)
        u[LNP_UKT_NAME + i] = 0;
    for (i = 0; i < 16u; i++) {
        uint8_t *d = u + LNP_UKT_DR + 3u * i;
        if (d[0] >= LNP_UKT_FROM)
            d[0] = u[1];
        if (d[1] > 127u)
            d[1] = 0;
        if ((int8_t)d[2] < -12 || (int8_t)d[2] > 6)
            d[2] = 0;
    }
}
static const uint8_t *lnp_ukt_part(void)      /* the part, LNP_UKT_BLK bytes */
{
    uint32_t m = LNP_UKT_MAGIC;
    memcpy(lnp_uktb.h, &m, 4u);
    lnp_uktb.h[4] = LNP_UKT_N, lnp_uktb.h[5] = LNP_UKT_SZ, lnp_uktb.h[6] = lnp_uktb.h[7] = 0;
    return lnp_uktb.h;
}
static int lnp_ukt_ok(const uint8_t *b)       /* a part this version reads */
{
    uint32_t m;
    memcpy(&m, b, 4u);
    return m == LNP_UKT_MAGIC && b[4] == LNP_UKT_N && b[5] == LNP_UKT_SZ;
}
static void lnp_ukt_take(const uint8_t *b)    /* <- the part (0, or not one it reads: no kits) */
{
    uint32_t k;
    memset(lnp_ukt, 0, sizeof lnp_ukt);
    if (b && lnp_ukt_ok(b)) {
        memcpy(lnp_ukt, b + 8, sizeof lnp_ukt);
        for (k = 0; k < LNP_UKT_N; k++)
            lnp_ukt_fix(lnp_ukt[k]);
    }
}
/* the kit under edit (lnp_kit.c): a copy in RAM, the one that sounds; lnp_uke: which, + 1 (0 none) */
static uint8_t lnp_ukw[LNP_UKT_SZ];
static volatile uint8_t lnp_uke;
/* kit K(k + 1) as it plays, 0: none there (its banks play the 808) */
static const uint8_t *lnp_ukt_at(uint32_t k)
{
    return k >= LNP_UKT_N || lnp_ukt[k][0] != LNP_UKT_USED ? 0 : lnp_uke == k + 1u ? lnp_ukw : lnp_ukt[k];
}
