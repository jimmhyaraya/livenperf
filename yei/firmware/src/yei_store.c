/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: transparent preset editing, the store of "the user's version of preset N" and the < / > order
 * (API: yei_store.h; flash layout and reasoning: yei/YEI-STORAGE.txt). Compiled at the end of upreset.c (it uses its
 * 192-byte record, up_rec_t, so any engine's sound fits), after storage.c (st_read / st_erase / st_prog, st_crc32).
 *
 * A log in its own flash area (SMK-37: FL_YEI_LO..FL_YEI_HI = 0xB1000..0xBAFFF, ten 4 KiB sectors in FL_DATA, the
 * store's spare). Nothing is mirrored in RAM but an index preset -> slot (one byte each) and the order's bitmap.
 *   sector: 0 magic "YEIS", 4 u16 version, 6 u16 slots a sector (19), 8 u32 retired (FF.. = in use), 12 u32 CRC of
 *           0..7, 16 u32 sequence, 20 its complement, 24 8 bytes FF; then 19 entries from offset 32.
 *   entry (208 B): u16 key (kind << 12 | n), u16 aux, u32 gen, u32 0, u32 CRC of the rest, 192 B payload.
 *           REC n = preset, payload = upreset.c's up_rec_t; DEL n = preset (back to factory); CLR (every preset back
 *           to factory); ORD n = chunk 0..5 of the order (aux its length, gen the order's generation; 96 presets a
 *           chunk, u16 LE). The order of a generation is in use when all its chunks are there. PCH n = preset, a J-DX7
 *           one (since 2026-12-22): the voice its version plays when that is none of the factory's (sent by the editor,
 *           a bank's), packed as up_fm6.c packs a user preset's, the rest FF. It is written BEFORE its REC and both hold
 *           the same gen (never used before): only the REC in use finds its voice. A cut between the two leaves the
 *           version before, with its own. A REC of older firmware has gen 0: none, it loads as it did. Older firmware
 *           reads the REC (it never looked at gen) and takes the PCH for a cut entry.
 * Entries are only appended: a save is one entry (208 B, one or two page programs) in the newest sector. The log is
 * read in sector-sequence then slot order: the last entry of a preset wins. Each write is CRC checked and read back;
 * a cut write is an entry that fails its CRC (skipped); an entry slot is free only when all its bytes are 0xFF.
 * Space: a new sector is opened while two or more are free (one always stays spare). With one free, a sector is
 * compacted: the one with the most dead entries (the oldest on a tie). Its live entries are written into the spare,
 * the spare's header (a new, highest sequence) LAST, then the old sector is retired (its retired word programmed). A
 * cut anywhere leaves either the old sector in charge (the half written spare is not valid: erased when it is next
 * opened) or both (the copies are newer and the same). What lives: a REC the index points to, its PCH, the order's chunks, a
 * DEL that still hides a REC in an older sector (no newer DEL / CLR does); a CLR that still hides something is never
 * dropped: such a sector is compacted only once it is the oldest. So a save programs one entry and, now and then,
 * erases one sector (as a user preset save, upreset.c up_put, erases one every time).
 * Erases only ever in FL_YEI_LO..FL_YEI_HI (storage_hw.c st_erase / st_prog: FL_STORE_OK on top). */
#include "yei_store.h"

uint8_t yei_store_gen;

#if FELUCCA_FLASH && (BOARD_SMK37 || defined(YEI_STORE_FORCE))
#ifdef FL_YEI_LO
#define YS_BASE FL_YEI_LO
#define YS_NSEC ((FL_YEI_HI - FL_YEI_LO) / 0x1000u)
#else                                           /* (a host test of the FM-1 layout with YEI_STORE_FORCE: the SMK's) */
#define YS_BASE 0xB1000u
#define YS_NSEC 10u
#endif
#define YS_SEC 0x1000u
#define YS_MAGIC 0x53494559u                    /* "YEIS" */
#define YS_VER 1u
#define YS_HDR 32u
#define YS_ESZ 208u
#define YS_NSL ((YS_SEC - YS_HDR) / YS_ESZ)     /* 19 entries a sector */
#define YS_NSLOT (YS_NSEC * YS_NSL)
#define YS_NONE 0xFFu
#define YQ_N 4u                                 /* the queue: saves that wait for silence (yq, below) */
#define YS_OPC 96u                              /* presets an order chunk */
#define YS_NOC ((YEI_PRESET_MAX + YS_OPC - 1u) / YS_OPC)   /* 9 (0.5) */
enum { YK_REC = 1, YK_DEL, YK_CLR, YK_ORD, YK_PCH };
#define YS_PBASE 960u                           /* PCH: J-DX7's preset numbers (yei_panel.h group Q) */
#define YS_PN 64u
#define YS_CBASE 576u                            /* .. and J-CZ1's (group Z): a complete sound's envelopes (eng_phase.c cz_tone) */
#define YS_KEY(k, n) ((uint16_t)((uint32_t)(k) << 12 | (n)))
_Static_assert(YS_NSL == 19u && YS_HDR + YS_NSL * YS_ESZ <= YS_SEC, "Yei store: sector layout");
_Static_assert(YS_NSLOT < YS_NONE, "Yei store: a slot in a byte");
_Static_assert(sizeof(up_rec_t) == YS_ESZ - 16u && YS_OPC * 2u == YS_ESZ - 16u, "Yei store: entry payload");
_Static_assert(YS_NSEC >= 4u && (YS_NSEC - 1u) * YS_NSL >= YEI_STORE_MAX + YQ_N + 2u * YS_NOC + 2u,
               "Yei store: room for 128 records and voices (4 more on the way), the order twice, one of each more, a sector spare");
_Static_assert(YS_PBASE + YS_PN <= YEI_PRESET_MAX && YS_CBASE + YS_PN <= YS_PBASE && UPF_PK <= YS_ESZ - 16u, "Yei store: J-DX7's voices");
#ifdef YEI_GSIZE
_Static_assert(YEI_GQ * YEI_GSIZE == YS_PBASE && YEI_GSIZE == YS_PN, "Yei store: J-DX7's preset numbers");
_Static_assert(YEI_GZ * YEI_GSIZE == YS_CBASE, "Yei store: J-CZ1's preset numbers");
#endif
_Static_assert(YEI_NPRESETS <= YEI_PRESET_MAX && YEI_PRESET_MAX <= 0x1000u, "Yei store: preset numbers");
#if BOARD_SMK37
_Static_assert(FL_YEI_LO >= ST_SMK_VBANK + ST_SECTOR && FL_YEI_HI <= FL_DATA_HI, "Yei store: after the FM6 bank");
#endif

typedef struct {
    uint16_t key, aux;
    uint32_t gen, rsv, crc;
    uint8_t d[YS_ESZ - 16u];
} ys_ent_t;
_Static_assert(sizeof(ys_ent_t) == YS_ESZ, "Yei store: entry");

static uint8_t ys_idx[YEI_PRESET_MAX] __attribute__((section(".pool")));   /* preset -> slot (YS_NONE: factory) */
static uint8_t ys_pix[2u * YS_PN] __attribute__((section(".pool")));   /* J-DX7's, J-CZ1's: the slot of its version's voice (YS_NONE: none) */
static uint32_t ys_pq(uint32_t p)               /* preset p's place in it, 2 YS_PN or more: a synth without voices */
{
    return p - YS_PBASE < YS_PN ? p - YS_PBASE : p - YS_CBASE < YS_PN ? YS_PN + p - YS_CBASE : 2u * YS_PN;
}
static uint8_t ys_obm[YEI_PRESET_MAX / 8u] __attribute__((section(".pool")));   /* presets in the stored order */
static uint8_t ys_pbm[YEI_PRESET_MAX / 8u] __attribute__((section(".pool")));   /* .. in the one being written */
static uint8_t ys_ubm[YEI_PRESET_MAX / 8u] __attribute__((section(".pool")));   /* presets whose indexed record this
                                                * firmware cannot read (a newer record version: kept, not EDITED) */
static struct {
    uint32_t sseq[YS_NSEC];                     /* a sector's sequence, 0: not in use (free, retired, foreign) */
    uint8_t sfill[YS_NSEC];                     /* its next free slot */
    uint32_t seq_max;                           /* the newest sequence seen */
    uint32_t gen_max;                           /* the newest generation seen (an order's, a voice's) */
    uint32_t ord_gen;                           /* the order in use (0: none) */
    uint16_t ord_n;                             /* its length (0: the natural order) */
    uint8_t ord_slot[YS_NOC];
    uint32_t pend_gen;                          /* an order being written (0: none) */
    uint16_t pend_n, pend_next;
    uint8_t pend_slot[YS_NOC];
    uint16_t nrec, npch;                        /* the versions and their voices in use: YEI_STORE_MAX at most, together */
    uint8_t pch_new;                            /* a voice written, its REC not yet (YS_NONE: none) */
    uint8_t ready, ok;
    uint8_t idle_todo;                          /* YEI-G-05: a free sector may need an erase (yei_store_idle) */
    uint16_t erases;                            /* (tests: erases so far) */
} ys;

/* Yei 0.6: the panel's saves and BACK TO FACTORYs that wait for silence (upreset.c sv): each preset once, over what the
 * index says; clr: RESTORE ALL first */
static up_rec_t yq_rec[YQ_N] __attribute__((section(".pool")));
static uint8_t yq_pk[YQ_N][UPF_PK] __attribute__((section(".pool")));   /* .. their voices */
static struct {
    uint16_t p[YQ_N];
    uint8_t del[YQ_N], pk[YQ_N], n, clr;        /* pk: it has a voice (yq_pk) */
} yq;

static uint32_t ys_addr(uint32_t s) { return YS_BASE + (s / YS_NSL) * YS_SEC + YS_HDR + (s % YS_NSL) * YS_ESZ; }
static uint32_t ys_sec(uint32_t sec) { return YS_BASE + sec * YS_SEC; }

static int ys_prog(uint32_t off, const void *src, uint32_t n)   /* page by page (a program never wraps a page) */
{
    const uint8_t *p = src;
    while (n) {
        uint32_t k = 256u - (off & 255u);
        int rc;
        if (k > n)
            k = n;
        if ((rc = st_prog(off, p, k)) != 0)
            return rc;
        off += k;
        p += k;
        n -= k;
    }
    return 0;
}
static int ys_same(uint32_t off, const void *src, uint32_t n)   /* read back: 1 = as written */
{
    uint8_t b[64];
    const uint8_t *p = src;
    while (n) {
        uint32_t k = n > sizeof b ? sizeof b : n;
        if (st_read(off, b, k) || memcmp(b, p, k))
            return 0;
        off += k;
        p += k;
        n -= k;
    }
    return 1;
}
static int ys_blank(uint32_t off, uint32_t n)   /* 1 = all 0xFF */
{
    uint8_t b[64];
    uint32_t i;
    while (n) {
        uint32_t k = n > sizeof b ? sizeof b : n;
        if (st_read(off, b, k))
            return 0;
        for (i = 0; i < k; i++)
            if (b[i] != 0xFFu)
                return 0;
        off += k;
        n -= k;
    }
    return 1;
}

static uint32_t ys_crc(const ys_ent_t *e) { return ~st_crc32_add(st_crc32_add(0xFFFFFFFFu, e, 12u), e->d, sizeof e->d); }
static int ys_ent_ok(const ys_ent_t *e)
{
    uint32_t k = e->key >> 12, n = e->key & 0xFFFu;
    if (e->crc != ys_crc(e))
        return 0;
    switch (k) {
    case YK_REC: case YK_DEL: return n < YEI_PRESET_MAX;
    case YK_CLR: return n == 0u;
    case YK_ORD: return n < YS_NOC && e->aux <= YEI_PRESET_MAX && n * YS_OPC < (e->aux ? e->aux : 1u) && e->gen;
    case YK_PCH: return ys_pq(n) < 2u * YS_PN && e->gen;
    default: return 0;
    }
}
static uint32_t ys_nch(uint32_t n) { return n ? (n + YS_OPC - 1u) / YS_OPC : 1u; }   /* chunks of an order of n */

/* sector header: in use -> its sequence (> 0), else 0 */
static uint32_t ys_head_seq(uint32_t sec)
{
    uint32_t h[6];
    if (st_read(ys_sec(sec), h, sizeof h) || h[0] != YS_MAGIC || (h[1] & 0xFFFFu) != YS_VER || h[1] >> 16 != YS_NSL ||
        h[2] != 0xFFFFFFFFu || h[3] != st_crc32(h, 8u) || h[4] != ~h[5] || !h[4])
        return 0;
    return h[4];
}

static int ys_bit(const uint8_t *bm, uint32_t p) { return bm[p >> 3] >> (p & 7u) & 1u; }
static void ys_set(uint8_t *bm, uint32_t p) { bm[p >> 3] |= (uint8_t)(1u << (p & 7u)); }

static uint16_t ys_ord_read(uint32_t pos)      /* entry pos of the stored order (pos < ord_n) */
{
    uint16_t v = 0xFFFFu;
    if (st_read(ys_addr(ys.ord_slot[pos / YS_OPC]) + 16u + (pos % YS_OPC) * 2u, &v, 2u))
        return 0xFFFFu;
    return v;
}
static void ys_order_check(void)               /* the stored order's bitmap; a bad one (another firmware's preset
                                                * count): none (the natural order) */
{
    uint32_t i;
    memset(ys_obm, 0, sizeof ys_obm);
    for (i = 0; i < ys.ord_n; i++) {
        uint16_t p = ys_ord_read(i);
        if (p >= YEI_NPRESETS || ys_bit(ys_obm, p)) {
            ys.ord_n = 0;
            ys.ord_gen = 0;
            memset(ys_obm, 0, sizeof ys_obm);
            return;
        }
        ys_set(ys_obm, p);
    }
}

static int ys_fits(uint32_t p, uint32_t engine);
/* the order in use after a scan: the NEWEST WHOLE generation in the log (2nd audit, Y-M2). A generation whose upload was
 * cut (a refused chunk, the transport started, USB unplugged, a power cut mid-transfer, the last chunk never sent) is
 * left in flash incomplete and newer than the one in use; any number of them, and copies of the in-use chunks moved
 * by a compaction to a newer sector, must not hide it. So no table of candidates that could evict it: one pass over
 * the log per generation tried, newest first (the newest below the last one tried, and its chunks); the first whole
 * one is the order. Usually the newest is whole: one pass (16-byte heads; an entry read whole only when it is a chunk
 * of the generation followed). The flash format is unchanged */
static void ys_scan_order(const uint32_t *order, uint32_t n)
{
    uint32_t bound = 0xFFFFFFFFu;
    ys_ent_t e;
    for (;;) {
        uint32_t gen = 0, cn = 0, have = 0, j, k;
        uint8_t slot[YS_NOC];
        memset(slot, YS_NONE, sizeof slot);
        for (j = 0; j < n; j++) {
            uint32_t sec = order[j];
            for (k = 0; k < ys.sfill[sec]; k++) {
                uint32_t s = sec * YS_NSL + k, c;
                if (st_read(ys_addr(s), &e, 16u) || e.key >> 12 != YK_ORD || !e.gen || e.gen >= bound ||
                    e.gen < gen)
                    continue;
                if (st_read(ys_addr(s), &e, sizeof e) || !ys_ent_ok(&e))
                    continue;                   /* (a cut or damaged entry) */
                c = e.key & 0xFFFu;
                if (e.gen > gen) {              /* a newer generation: followed from here on */
                    gen = e.gen;
                    cn = e.aux;
                    have = 0;
                    memset(slot, YS_NONE, sizeof slot);
                } else if (e.aux != cn)
                    continue;                   /* (the first chunk seen gives the generation's length) */
                have |= 1u << c;
                slot[c] = (uint8_t)s;           /* (a later copy: the one that lives) */
            }
        }
        if (!gen)
            return;                             /* none whole: the natural order */
        if (have == (1u << ys_nch(cn)) - 1u) {
            ys.ord_gen = gen;
            ys.ord_n = (uint16_t)cn;
            memcpy(ys.ord_slot, slot, sizeof ys.ord_slot);
            ys_order_check();
            return;
        }
        bound = gen;                            /* incomplete (an upload cut short): the next older one */
    }
}
/* the versions' voices after a scan: a PCH counts when its preset's REC in use holds its gen (the last copy lives) */
static void ys_scan_pch(const uint32_t *order, uint32_t n)
{
    uint32_t j, k;
    ys_ent_t e;
    for (j = 0; j < n; j++)
        for (k = 0; k < ys.sfill[order[j]]; k++) {
            uint32_t s = order[j] * YS_NSL + k, p, gen;
            if (st_read(ys_addr(s), &e, 16u) || e.key >> 12 != YK_PCH || ys_pq(p = e.key & 0xFFFu) >= 2u * YS_PN ||
                ys_idx[p] == YS_NONE || st_read(ys_addr(ys_idx[p]) + 4u, &gen, 4u) || gen != e.gen ||
                st_read(ys_addr(s), &e, sizeof e) || !ys_ent_ok(&e))
                continue;
            ys.npch += ys_pix[ys_pq(p)] == YS_NONE;
            ys_pix[ys_pq(p)] = (uint8_t)s;
        }
}
/* the whole area -> the index (boot; tests after a simulated power cut) */
static void ys_scan(void)
{
    uint32_t order[YS_NSEC], n = 0, i, j;
    ys_ent_t e;
    memset(&ys, 0, sizeof ys);
    memset(ys_idx, YS_NONE, sizeof ys_idx);
    memset(ys_pix, YS_NONE, sizeof ys_pix);
    ys.pch_new = YS_NONE;
    memset(ys_obm, 0, sizeof ys_obm);
    for (i = 0; i < YS_NSEC; i++) {
        ys.sseq[i] = ys_head_seq(i);
        if (!ys.sseq[i])
            continue;
        if (ys.sseq[i] > ys.seq_max)
            ys.seq_max = ys.sseq[i];
        for (j = n++; j && ys.sseq[order[j - 1u]] > ys.sseq[i]; j--)   /* by sequence */
            order[j] = order[j - 1u];
        order[j] = i;
    }
    memset(ys_ubm, 0, sizeof ys_ubm);
    for (j = 0; j < n; j++) {
        uint32_t sec = order[j], k;
        ys.sfill[sec] = 0;
        for (k = 0; k < YS_NSL; k++) {
            uint32_t s = sec * YS_NSL + k, kind, p;
            if (st_read(ys_addr(s), &e, sizeof e)) {
                ys.sfill[sec] = (uint8_t)(k + 1u);
                continue;
            }
            /* a blank slot is free, but not the end of the sector: the entries after a hole (a program that failed
             * without writing, by firmware before YEI-G-01's fix) are read too; the next free slot is after the last
             * one used */
            if (e.key == 0xFFFFu && ys_blank(ys_addr(s), YS_ESZ))
                continue;
            ys.sfill[sec] = (uint8_t)(k + 1u);
            if (!ys_ent_ok(&e))
                continue;                       /* a cut or damaged entry: skipped */
            kind = e.key >> 12;
            p = e.key & 0xFFFu;
            if (e.gen > ys.gen_max)             /* (the order and the voices are found after: ys_scan_order, _pch) */
                ys.gen_max = e.gen;
            if (kind == YK_REC) {
                up_rec_t r;
                memcpy(&r, e.d, sizeof r);
                ys_idx[p] = (uint8_t)s;
                if (up_valid(&r) && ys_fits(p, r.engine))
                    ys_ubm[p >> 3] &= (uint8_t)~(1u << (p & 7u));
                else
                    ys_set(ys_ubm, p);          /* (another version's record, another synth's sound: kept, the
                                                 * preset plays factory) */
            } else if (kind == YK_DEL) {
                ys_idx[p] = YS_NONE;
            } else if (kind == YK_CLR) {
                memset(ys_idx, YS_NONE, sizeof ys_idx);
            }
        }
    }
    for (i = 0; i < YEI_PRESET_MAX; i++)
        ys.nrec += ys_idx[i] != YS_NONE;
    ys_scan_pch(order, n);
    ys_scan_order(order, n);
    ys.ok = 1;
    ys.ready = 1;
    ys.idle_todo = 1;
}

static int ys_head(void)                        /* the newest sector in use, -1 none */
{
    uint32_t i;
    int h = -1;
    for (i = 0; i < YS_NSEC; i++)
        if (ys.sseq[i] && (h < 0 || ys.sseq[i] > ys.sseq[h]))
            h = (int)i;
    return h;
}
static int ys_oldest(void)
{
    uint32_t i;
    int o = -1;
    for (i = 0; i < YS_NSEC; i++)
        if (ys.sseq[i] && (o < 0 || ys.sseq[i] < ys.sseq[o]))
            o = (int)i;
    return o;
}
static uint32_t ys_nfree(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < YS_NSEC; i++)
        n += !ys.sseq[i];
    return n;
}
static int ys_free_after(int h)                 /* a free sector, the next one after h round the area (wear) */
{
    uint32_t i;
    for (i = 1; i <= YS_NSEC; i++) {
        uint32_t s = ((uint32_t)(h < 0 ? 0 : h) + i) % YS_NSEC;
        if (!ys.sseq[s])
            return (int)s;
    }
    return -1;
}
static int ys_prepare(uint32_t sec)             /* a free sector erased (unless it reads erased already) */
{
    int rc;
    if (ys_blank(ys_sec(sec), YS_SEC))
        return 0;
    ys.erases++;
    if ((rc = st_erase(ys_sec(sec))) != 0)
        return rc;
    return ys_blank(ys_sec(sec), YS_SEC) ? 0 : -7;
}
static int ys_commit(uint32_t sec)              /* the header with the next sequence: the sector is in use */
{
    uint32_t h[6], seq = ys.seq_max + 1u;
    h[0] = YS_MAGIC;
    h[1] = YS_VER | YS_NSL << 16;
    h[2] = 0xFFFFFFFFu;
    h[3] = st_crc32(h, 8u);
    h[4] = seq;
    h[5] = ~seq;
    ys_prog(ys_sec(sec), h, sizeof h);          /* (YEI-G-11: what the flash holds decides, not the driver's rc) */
    if (!ys_same(ys_sec(sec), h, sizeof h))
        return -7;
    ys.seq_max = seq;
    ys.sseq[sec] = seq;
    return 0;
}

/* what an entry of sector v is to a compaction of v (ys_ctx: the other sectors' entries) */
typedef struct {
    uint8_t older_rec[YEI_PRESET_MAX / 8u];     /* a REC of the preset in a sector older than v */
    uint8_t newer_del[YEI_PRESET_MAX / 8u];     /* a DEL of it in a newer one */
    uint8_t any_older, newer_clr;
} ys_ctx_t;
static void ys_context(uint32_t v, ys_ctx_t *c)   /* (headers only: a cut entry counts as what it says, which keeps more) */
{
    uint32_t sec, k;
    ys_ent_t e;
    memset(c, 0, sizeof *c);
    for (sec = 0; sec < YS_NSEC; sec++) {
        if (!ys.sseq[sec] || sec == v)
            continue;
        for (k = 0; k < ys.sfill[sec]; k++) {
            uint32_t kind, p;
            if (st_read(ys_addr(sec * YS_NSL + k), &e, 16u))
                continue;
            kind = e.key >> 12;
            p = e.key & 0xFFFu;
            if (ys.sseq[sec] < ys.sseq[v] && kind == YK_REC && p < YEI_PRESET_MAX) {
                ys_set(c->older_rec, p);
                c->any_older = 1;
            } else if (ys.sseq[sec] > ys.sseq[v] && kind == YK_DEL && p < YEI_PRESET_MAX) {
                ys_set(c->newer_del, p);
            } else if (ys.sseq[sec] > ys.sseq[v] && kind == YK_CLR) {
                c->newer_clr = 1;
            }
        }
    }
}
static int ys_pch_live(uint32_t s, uint32_t p)  /* slot s, a PCH of preset p: the voice of its version, or of one being saved */
{
    return ys.pch_new == s || (ys_pq(p) < 2u * YS_PN && ys_pix[ys_pq(p)] == s);
}
/* 0 dead, 1 live (to be copied), 2 a CLR still needed (cannot be moved: v is not compacted) */
static int ys_live(uint32_t s, const ys_ent_t *e, const ys_ctx_t *c)
{
    uint32_t kind = e->key >> 12, n = e->key & 0xFFFu, k;
    if (kind == YK_REC)
        return n < YEI_PRESET_MAX && ys_idx[n] == s;
    if (kind == YK_DEL)                         /* it still hides an older REC (and nothing newer does) */
        return n < YEI_PRESET_MAX && ys_idx[n] == YS_NONE && !c->newer_clr && !ys_bit(c->newer_del, n) &&
               ys_bit(c->older_rec, n);
    if (kind == YK_CLR)
        return c->any_older && !c->newer_clr ? 2 : 0;
    if (kind == YK_PCH)
        return ys_pch_live(s, n);
    if (kind != YK_ORD)
        return 0;
    for (k = 0; k < YS_NOC; k++)
        if ((ys.ord_gen && k < ys_nch(ys.ord_n) && ys.ord_slot[k] == s) ||
            (ys.pend_gen && k < ys.pend_next && ys.pend_slot[k] == s))
            return 1;
    return 0;
}
/* sector v's entries that must survive -> from[], their count; -1 a CLR that is still needed, -2 a read error */
static int ys_survivors(uint32_t v, uint8_t *from)
{
    ys_ctx_t c;
    ys_ent_t e;
    uint32_t i, live = 0;
    ys_context(v, &c);
    for (i = 0; i < ys.sfill[v]; i++) {
        uint32_t s = v * YS_NSL + i;
        int l;
        if (st_read(ys_addr(s), &e, sizeof e))
            return -2;
        if (!ys_ent_ok(&e))
            continue;
        if ((l = ys_live(s, &e, &c)) == 2)
            return -1;
        if (l)
            from[live++] = (uint8_t)s;
    }
    return (int)live;
}
/* a cheap lower bound of sector v's dead entries (RECs and chunks the index left, DELs of presets saved since);
 * -1: it holds a CLR and is not the oldest (left alone) */
static int ys_dead_est(uint32_t v, int oldest)
{
    ys_ent_t e;
    uint32_t i, dead = 0;
    for (i = 0; i < ys.sfill[v]; i++) {
        uint32_t s = v * YS_NSL + i, kind, p, k, live = 0;
        if (st_read(ys_addr(s), &e, 16u))
            return 0;
        kind = e.key >> 12;
        p = e.key & 0xFFFu;
        if (kind == YK_REC)
            live = p < YEI_PRESET_MAX && ys_idx[p] == s;
        else if (kind == YK_DEL)
            live = !oldest && p < YEI_PRESET_MAX && ys_idx[p] == YS_NONE;
        else if (kind == YK_CLR) {
            if (!oldest)
                return -1;
        } else if (kind == YK_PCH) {
            live = (uint32_t)ys_pch_live(s, p);
        } else if (kind == YK_ORD) {
            for (k = 0; k < YS_NOC; k++)
                live |= (ys.ord_gen && k < ys_nch(ys.ord_n) && ys.ord_slot[k] == s) ||
                        (ys.pend_gen && k < ys.pend_next && ys.pend_slot[k] == s);
        }
        dead += !live;
    }
    return (int)dead;
}
static void ys_moved(uint32_t from, uint32_t to)   /* the index follows a copy */
{
    uint32_t i;
    for (i = 0; i < YEI_PRESET_MAX; i++)
        if (ys_idx[i] == from)
            ys_idx[i] = (uint8_t)to;
    for (i = 0; i < sizeof ys_pix; i++)
        if (ys_pix[i] == from)
            ys_pix[i] = (uint8_t)to;
    if (ys.pch_new == from)
        ys.pch_new = (uint8_t)to;
    for (i = 0; i < YS_NOC; i++) {
        if (ys.ord_slot[i] == from)
            ys.ord_slot[i] = (uint8_t)to;
        if (ys.pend_slot[i] == from)
            ys.pend_slot[i] = (uint8_t)to;
    }
}

/* sector v compacted: retired when nothing in it lives, else its survivors into a free sector, that sector's
 * header last, then v retired. 0 done, 1 v cannot be compacted now (a CLR still needed, or no free sector for its
 * survivors), < 0 a flash error */
static int ys_compact(uint32_t v)
{
    uint8_t from[YS_NSL];
    uint32_t i, d;
    int f, rc, live;
    ys_ent_t e;
    if ((live = ys_survivors(v, from)) == -1)
        return 1;
    if (live < 0)
        return -7;
    if (live) {
        if ((f = ys_free_after((int)v)) < 0)
            return 1;
        if ((rc = ys_prepare((uint32_t)f)) != 0)
            return rc;
        for (i = 0; i < (uint32_t)live; i++) {
            d = (uint32_t)f * YS_NSL + i;
            if (st_read(ys_addr(from[i]), &e, sizeof e) || !ys_ent_ok(&e) ||
                (ys_prog(ys_addr(d), &e, sizeof e), !ys_same(ys_addr(d), &e, sizeof e)))
                return -7;                      /* (the copy is not valid until its header: v still holds all) */
        }
        if ((rc = ys_commit((uint32_t)f)) != 0)
            return rc;
        ys.sfill[f] = (uint8_t)live;
        for (i = 0; i < (uint32_t)live; i++)
            ys_moved(from[i], (uint32_t)f * YS_NSL + i);
    }
    {
        static const uint32_t ZERO = 0;
        ys.sseq[v] = 0;                         /* retired (a cut program: not all 1s, retired as well) */
        ys.idle_todo = 1;                       /* (erased at idle time, yei_store_idle) */
        st_prog(ys_sec(v) + 8u, &ZERO, 4u);
    }
    return 0;
}

/* room for one entry in the newest sector: 0, or < 0 */
static int ys_room(void)
{
    uint32_t it, sec;
    int h, rc;
    for (it = 0; it < 2u * YS_NSEC; it++) {
        int best = -1, best_dead = -1, old = ys_oldest(), done = 0;
        uint32_t tried = 0;
        h = ys_head();
        if (h >= 0 && ys.sfill[h] < YS_NSL)
            return 0;
        if (ys_nfree() >= 2u) {                 /* a new sector, one stays spare */
            int f = ys_free_after(h);
            if ((rc = ys_prepare((uint32_t)f)) != 0 || (rc = ys_commit((uint32_t)f)) != 0)
                return rc;
            ys.sfill[f] = 0;
            continue;
        }
        /* one free sector (none after a cut between a copy's header and the retire: then a sector with nothing live,
         * retired without a copy): compact the sector with the most dead entries, the oldest on a tie; one that
         * cannot be compacted now is passed over */
        while (!done && tried != (1u << YS_NSEC) - 1u) {
            best = -1;
            best_dead = -1;
            for (sec = 0; sec < YS_NSEC; sec++) {
                int dd;
                if (!ys.sseq[sec] || (int)sec == h || (tried >> sec & 1u))
                    continue;
                dd = ys_dead_est(sec, (int)sec == old);
                if (dd < 0) {
                    tried |= 1u << sec;
                    continue;
                }
                if (dd > best_dead || (dd == best_dead && ys.sseq[sec] < ys.sseq[best]))
                    best = (int)sec, best_dead = dd;
            }
            if (best < 0)
                break;
            tried |= 1u << best;
            if ((rc = ys_compact((uint32_t)best)) < 0)
                return rc;
            done = rc == 0;
        }
        if (!done)
            return YEI_EFULL;                   /* (nothing could be compacted: not with 128 records at most) */
    }
    return YEI_EFULL;
}

/* e appended (its CRC set here) -> its slot, or < 0 */
static int ys_append_do(ys_ent_t *e)
{
    int h, rc;
    uint32_t s;
    if (!ys.ok)
        return YEI_EFLASH;
    if ((rc = ys_room()) != 0)
        return rc == YEI_EFULL || rc == ST_ELATER ? rc : YEI_EFLASH;
    h = ys_head();
    s = (uint32_t)h * YS_NSL + ys.sfill[h];
    e->rsv = 0;
    e->crc = ys_crc(e);
    /* YEI-G-11: the result is what the flash holds (what a power-on will read), not the driver's rc: an error after
     * the whole entry was programmed (a timeout on the last page; a DEL / CLR's data is all in its first page) is a
     * success. Else: YEI-G-01, a program that wrote nothing leaves the slot free (the next write tries it again); one
     * that wrote a part uses it and is made unreadable for sure (its key programmed to 0: no kind, skipped when read,
     * even when the part written passes its CRC). Never a blank slot before used ones that the RAM state counts on
     * (ys_scan reads past holes as well) */
    ys_prog(ys_addr(s), e, sizeof *e);
    if (!ys_same(ys_addr(s), e, sizeof *e)) {
        if (!ys_blank(ys_addr(s), YS_ESZ)) {
            static const uint16_t KEY0 = 0;
            st_prog(ys_addr(s), &KEY0, 2u);
            ys.sfill[h]++;
        }
        ys.idle_todo = 1;
        return YEI_EFLASH;
    }
    ys.sfill[h]++;
    return (int)s;
}

static int ys_append(ys_ent_t *e)
{
    uint32_t h = ST_HUSH();                     /* (storage_hw.c: ducked when something sounds) */
    int s = ys_append_do(e);
    ST_UNHUSH(h);
    return s;
}

static void ys_pch_of(uint32_t p, uint32_t s)   /* preset p's version has its voice in slot s (YS_NONE: none) */
{
    if (ys_pq(p) >= 2u * YS_PN)
        return;
    ys.npch = (uint16_t)(ys.npch + (s != YS_NONE) - (ys_pix[ys_pq(p)] != YS_NONE));
    ys_pix[ys_pq(p)] = (uint8_t)s;
}
/* record r as the user's version of p (r valid, upreset.c up_valid), pk its voice (J-DX7's: UPF_PK bytes, up_fm6.c; 0:
 * none), written first: 0 or YEI_E* */
static int ys_rec_now(uint32_t p, const up_rec_t *r, const uint8_t *pk)
{
    ys_ent_t e;
    int s;
    uint32_t q = ys_pq(p), more;
    if (p >= YEI_PRESET_MAX || !up_valid(r))
        return YEI_EARG;
    if (!ys.ok)
        return YEI_EFLASH;
    if (q >= 2u * YS_PN)
        pk = 0;
    /* (ys_put counts what the whole queue leaves: on the way there may be up to YQ_N more) */
    more = (uint32_t)(ys_idx[p] == YS_NONE) + (pk && ys_pix[q] == YS_NONE);
    if (more && ys.nrec + ys.npch + more > YEI_STORE_MAX + YQ_N)
        return YEI_EFULL;
    e.aux = 0;
    e.gen = 0;
    if (pk) {
        memset(e.d, 0xFF, sizeof e.d);
        memcpy(e.d, pk, UPF_PK);
        e.key = YS_KEY(YK_PCH, p);
        e.gen = ++ys.gen_max;
        if ((s = ys_append(&e)) < 0)
            return s;
        ys.pch_new = (uint8_t)s;                /* (it lives through a compaction that makes room for the REC) */
    }
    e.key = YS_KEY(YK_REC, p);
    memcpy(e.d, r, sizeof e.d);
    s = ys_append(&e);
    if (s >= 0)
        ys_pch_of(p, ys.pch_new);
    ys.pch_new = YS_NONE;
    if (s < 0)
        return s;
    ys.nrec += ys_idx[p] == YS_NONE;
    ys_idx[p] = (uint8_t)s;
    ys_ubm[p >> 3] &= (uint8_t)~(1u << (p & 7u));
    yei_store_gen++;
    return 0;
}
static int yq_find(uint32_t p);
static int ys_get_rec(uint32_t p, up_rec_t *r)  /* 1 = the user's version of p, valid, in *r */
{
    int q = yq_find(p);
    if (q >= 0) {                               /* (one that waits for silence) */
        *r = yq_rec[q];
        return !yq.del[q];
    }
    if (!ys.ready || yq.clr || p >= YEI_PRESET_MAX || ys_idx[p] == YS_NONE || st_read(ys_addr(ys_idx[p]) + 16u, r, sizeof *r))
        return 0;
    return up_valid(r);
}
static int ys_get_pk(uint32_t p, uint8_t *pk)   /* 1 = its voice (UPF_PK bytes) in *pk */
{
    int q = yq_find(p);
    if (q >= 0) {
        memcpy(pk, yq_pk[q], UPF_PK);
        return !yq.del[q] && yq.pk[q];
    }
    p = ys_pq(p);
    return ys.ready && !yq.clr && p < 2u * YS_PN && ys_pix[p] != YS_NONE && !st_read(ys_addr(ys_pix[p]) + 16u, pk, UPF_PK);
}
static int ys_mark(uint32_t kind, uint32_t p)   /* a DEL / CLR entry */
{
    ys_ent_t e;
    int s;
    memset(&e, 0xFF, sizeof e);
    e.key = YS_KEY(kind, p);
    e.aux = 0;
    e.gen = 0;
    if ((s = ys_append(&e)) < 0)
        return s;
    yei_store_gen++;
    return 0;
}

/* the order, written chunk by chunk (the editor sends one a frame): begin, then chunks 0.. in turn; the order is in
 * use when its last chunk is written. n = 0: one empty chunk, the natural order again */
static int ys_ord_begin(uint32_t n)
{
    if (!ys.ok)
        return YEI_EFLASH;
    if (n > YEI_NPRESETS)
        return YEI_EARG;
    ys.pend_gen = ++ys.gen_max;
    ys.pend_n = (uint16_t)n;
    ys.pend_next = 0;
    memset(ys_pbm, 0, sizeof ys_pbm);
    return 0;
}
static int ys_ord_chunk(uint32_t c, const uint16_t *v, uint32_t cnt)   /* 1 = the order is in use now, or < 0 */
{
    ys_ent_t e;
    uint32_t i, want;
    int s;
    if (!ys.pend_gen || c != ys.pend_next)
        return YEI_EARG;
    want = ys.pend_n - c * YS_OPC > YS_OPC ? YS_OPC : ys.pend_n - c * YS_OPC;
    if (cnt != want)
        goto bad;
    memset(&e, 0xFF, sizeof e);
    for (i = 0; i < cnt; i++) {
        if (v[i] >= YEI_NPRESETS || ys_bit(ys_pbm, v[i]))
            goto bad;
        ys_set(ys_pbm, v[i]);
        e.d[2u * i] = (uint8_t)v[i];
        e.d[2u * i + 1u] = (uint8_t)(v[i] >> 8);
    }
    e.key = YS_KEY(YK_ORD, c);
    e.aux = ys.pend_n;
    e.gen = ys.pend_gen;
    if ((s = ys_append(&e)) < 0) {
        ys.pend_gen = 0;
        return s;
    }
    ys.pend_slot[c] = (uint8_t)s;
    if (++ys.pend_next < ys_nch(ys.pend_n))
        return 0;
    ys.ord_gen = ys.pend_gen;                   /* complete: in use */
    ys.ord_n = ys.pend_n;
    memcpy(ys.ord_slot, ys.pend_slot, sizeof ys.ord_slot);
    memcpy(ys_obm, ys_pbm, sizeof ys_obm);
    ys.pend_gen = 0;
    yei_store_gen++;
    return 1;
bad:
    ys.pend_gen = 0;
    return YEI_EARG;
}

void yei_store_init(void)
{
    if (ys.ready)
        return;
    if (!flash_ok)                                      /* (not the expected part, or before persist_boot found it:
                                                         * not ready, every preset factory; the next call scans) */
        return;
    ys_scan();
}
/* YEI-G-05: a save that needs a sector erases it (~40 ms of silence) unless it is erased already. The main loop
 * calls this while nothing sounds and the transport is stopped (main.c, project.c autosave_quiet): a free sector
 * (not in use: retired, a cut copy, another version's) that is not blank is erased now, one a call, so the saves
 * after it find their sector ready. Power cuts: the same erase ys_prepare does, of a sector nothing reads (the
 * sectors in use are never touched); a cut one is not blank and is erased again (or by ys_prepare). 1 = erased */
int yei_store_idle(void)
{
    uint32_t i;
    if (!ys.ready || !ys.ok || !ys.idle_todo)
        return 0;
    for (i = 0; i < YS_NSEC; i++)
        if (!ys.sseq[i] && !ys_blank(ys_sec(i), YS_SEC)) {
            int rc;
            st_soft = 1;
            rc = st_erase(ys_sec(i));
            st_soft = 0;
            if (rc == ST_ELATER)                /* (a note came in: another time) */
                return 0;
            ys.erases++;
            if (rc || !ys_blank(ys_sec(i), YS_SEC))
                ys.idle_todo = 0;               /* (a flash error: left to ys_prepare, not retried every pass) */
            return 1;
        }
    ys.idle_todo = 0;
    return 0;
}
/* (before yei_store_init, or without the flash: ys.ready 0, the .pool index not read: every preset factory) */
static int ys_stored(uint32_t p) { return ys.ready && !yq.clr && ys_idx[p] != YS_NONE; }
static int ys_in(uint32_t preset)
{
    int q = yq_find(preset);
    return preset < YEI_PRESET_MAX && (q >= 0 ? !yq.del[q] : ys_stored(preset));
}
/* EDITED: a record this firmware reads (YEI-G-08: one it cannot, a newer version's, is kept and listed for the editor,
 * counts for the 128, but the preset plays and shows factory; BACK TO FACTORY or a save replaces it) */
int yei_store_edited(uint16_t preset)
{
    return ys_in(preset) && (yq_find(preset) >= 0 || !ys_bit(ys_ubm, preset));
}
uint16_t yei_store_count(void)
{
    uint32_t i, n = yq.clr ? 0u : ys.nrec;
    for (i = 0; i < yq.n; i++)
        n += (uint32_t)!yq.del[i] - (uint32_t)ys_stored(yq.p[i]);
    return (uint16_t)n;
}
int yei_order_custom(void) { return ys.ord_n != 0; }

static int ys_del_now(uint32_t p)
{
    int rc = ys_mark(YK_DEL, p);
    if (rc)
        return rc;
    ys_idx[p] = YS_NONE;
    ys_pch_of(p, YS_NONE);
    ys_ubm[p >> 3] &= (uint8_t)~(1u << (p & 7u));
    ys.nrec--;
    return 0;
}
static int ys_clr_now(void)
{
    int rc = ys_mark(YK_CLR, 0);
    if (rc)
        return rc;
    memset(ys_idx, YS_NONE, sizeof ys_idx);
    memset(ys_pix, YS_NONE, sizeof ys_pix);
    memset(ys_ubm, 0, sizeof ys_ubm);
    ys.nrec = ys.npch = 0;
    return 0;
}

/* ---- the queue (yq): RESTORE ALL, then the deletions, then the records (never over the 128 on the way) ---- */
static int yq_pending(void) { return yq.n || yq.clr; }
static int yq_find(uint32_t p)
{
    uint32_t i;
    for (i = 0; i < yq.n; i++)
        if (yq.p[i] == p)
            return (int)i;
    return -1;
}
static int yq_has(uint32_t p) { return yq.clr || yq_find(p) >= 0; }
static void yq_out(uint32_t i)
{
    for (yq.n--; i < yq.n; i++) {
        yq.p[i] = yq.p[i + 1u];
        yq.del[i] = yq.del[i + 1u];
        yq.pk[i] = yq.pk[i + 1u];
        yq_rec[i] = yq_rec[i + 1u];
        memcpy(yq_pk[i], yq_pk[i + 1u], UPF_PK);
    }
}
static int yq_write(void)                       /* the next one to flash: 0 ok, else it stays */
{
    uint32_t i;
    int rc;
    if (yq.clr) {
        if (!(rc = ys.nrec ? ys_clr_now() : 0))
            yq.clr = 0;
        return rc;
    }
    if (!yq.n)
        return 0;
    for (i = 0; i + 1u < yq.n && !yq.del[i]; i++)
        ;
    if (!yq.del[i])
        i = 0;
    if (!(rc = yq.del[i] ? ys_del_now(yq.p[i]) : ys_rec_now(yq.p[i], &yq_rec[i], yq.pk[i] ? yq_pk[i] : 0)))
        yq_out(i);
    return rc;
}
static int yq_flush(void)                       /* all of it (a write that does not wait comes after it) */
{
    int rc = 0;
    while (yq_pending() && !rc)
        rc = yq_write();
    return rc;
}
static void yq_drop(void)
{
    yq.n = yq.clr = 0;
    yei_store_gen++;
}
static int yq_add(uint32_t p, const up_rec_t *r, const uint8_t *pk)   /* p's version r (its voice pk), 0: back to factory */
{
    int i = yq_find(p), rc;
    if (i >= 0)
        yq_out((uint32_t)i);                    /* (the older one: never written) */
    if (r || ys_stored(p)) {                    /* (a deletion of one never written: nothing left to do) */
        if (yq.n == YQ_N && (rc = yq_flush()) != 0)
            return rc;
        yq.p[yq.n] = (uint16_t)p;
        yq.del[yq.n] = !r;
        yq.pk[yq.n] = pk != 0;
        if (r)
            yq_rec[yq.n] = *r;
        if (pk)
            memcpy(yq_pk[yq.n], pk, UPF_PK);
        yq.n++;
    }
    yei_store_gen++;
    return yq_pending() ? YEI_LATER : 0;
}

/* the entries preset p's version takes in the flash (it, its voice), and those of all the others once the queue is written */
static uint32_t ys_ents(uint32_t p) { return !ys_stored(p) ? 0u : 1u + (ys_pq(p) < 2u * YS_PN && ys_pix[ys_pq(p)] != YS_NONE); }
static uint32_t ys_others(uint32_t p)
{
    uint32_t i, n = (yq.clr ? 0u : ys.nrec + ys.npch) - ys_ents(p);
    for (i = 0; i < yq.n; i++)
        if (yq.p[i] != p)
            n += (yq.del[i] ? 0u : 1u + yq.pk[i]) - ys_ents(yq.p[i]);
    return n;
}
/* record r as the user's version of p, pk its voice (UPF_PK bytes, 0: none): 0, YEI_LATER (st_defer, upreset.c sv: in
 * RAM, written once it is quiet) or YEI_E* */
static int ys_put(uint32_t p, const up_rec_t *r, const uint8_t *pk)
{
    int rc;
    if (p >= YEI_PRESET_MAX || !up_valid(r))
        return YEI_EARG;
    if (!ys.ok)
        return YEI_EFLASH;
    if (ys_others(p) + 1u + (pk != 0) > YEI_STORE_MAX && (!ys_in(p) || pk))
        return YEI_EFULL;
    if (sv_later())
        return yq_add(p, r, pk);
    if ((rc = yq_flush()) != 0)
        return rc;
    return ys_rec_now(p, r, pk);
}
int yei_store_reset(uint16_t preset)
{
    int rc;
    if (preset >= YEI_PRESET_MAX)
        return YEI_EARG;
    if (!ys_in(preset))
        return 0;
    if (transport_busy())
        return YEI_EBUSY;
    if (sv_later())
        return yq_add(preset, 0, 0);
    if ((rc = yq_flush()) != 0)
        return rc;
    return ys_del_now(preset);
}
int yei_store_reset_all(void)
{
    int rc;
    if (!yei_store_count() && !yq.n)
        return 0;
    if (transport_busy())
        return YEI_EBUSY;
    if (sv_later()) {
        yq.n = 0;
        yq.clr = 1;
        yei_store_gen++;
        return YEI_LATER;
    }
    if ((rc = ys.nrec ? ys_clr_now() : 0) == 0)
        yq.n = yq.clr = 0;                      /* (what waited goes with the rest) */
    return rc;
}

uint16_t yei_order_at(uint16_t pos)
{
    uint32_t p, k;
    if (pos >= YEI_NPRESETS)
        return 0;
    if (pos < ys.ord_n) {
        uint16_t v = ys_ord_read(pos);
        return v < YEI_NPRESETS ? v : 0;
    }
    k = pos - ys.ord_n;                         /* the k-th preset the stored order leaves out */
    for (p = 0; p < YEI_NPRESETS; p++)          /* (0.3.1: the natural order, yei_nat_at) */
        if (!ys_bit(ys_obm, yei_nat_at(p)) && !k--)
            return yei_nat_at(p);
    return 0;
}
uint16_t yei_order_pos(uint16_t preset)
{
    uint32_t i, n = 0;
    if (preset >= YEI_NPRESETS)
        return YEI_NPRESETS;
    if (!ys_bit(ys_obm, preset)) {              /* after the stored ones, in natural order */
        for (i = 0; i < yei_nat_pos(preset); i++)
            n += !ys_bit(ys_obm, yei_nat_at(i));
        return (uint16_t)(ys.ord_n + n);
    }
    for (i = 0; i < ys.ord_n; i += YS_OPC) {     /* in the stored order: a chunk at a time */
        uint16_t v[YS_OPC];
        uint32_t k, cnt = ys.ord_n - i > YS_OPC ? YS_OPC : ys.ord_n - i;
        if (st_read(ys_addr(ys.ord_slot[i / YS_OPC]) + 16u, v, cnt * 2u))
            break;
        for (k = 0; k < cnt; k++)
            if (v[k] == preset)
                return (uint16_t)(i + k);
    }
    return YEI_NPRESETS;
}
int yei_order_set(const uint16_t *list, uint16_t n)
{
    uint32_t c;
    int rc;
    if (n > YEI_NPRESETS || (n && !list))
        return YEI_EARG;
    if (transport_busy())
        return YEI_EBUSY;
    if ((rc = ys_ord_begin(n)) != 0)
        return rc;
    for (c = 0; c < ys_nch(n); c++) {
        uint32_t cnt = n - c * YS_OPC > YS_OPC ? YS_OPC : n - c * YS_OPC;
        if ((rc = ys_ord_chunk(c, n ? list + c * YS_OPC : 0, cnt)) < 0)
            return rc;
    }
    return 0;
}

#elif defined(YEI_STORE_RAM) /* (host tests of the panel, tests/yei_render.c: the store in RAM, the natural order) */
static up_rec_t ys_ram[YEI_PRESET_MAX];
static uint8_t ys_has[YEI_PRESET_MAX], ys_rpk[YEI_PRESET_MAX][UPF_PK];   /* (ys_has 2: with a voice) */
static int ys_put(uint32_t p, const up_rec_t *r, const uint8_t *pk)
{
    ys_ram[p] = *r;
    ys_has[p] = pk ? 2 : 1;
    if (pk)
        memcpy(ys_rpk[p], pk, UPF_PK);
    yei_store_gen++;
    return 0;
}
static int ys_get_rec(uint32_t p, up_rec_t *r)
{
    if (p >= YEI_PRESET_MAX || !ys_has[p])
        return 0;
    *r = ys_ram[p];
    return 1;
}
static int ys_get_pk(uint32_t p, uint8_t *pk)
{
    if (p >= YEI_PRESET_MAX || ys_has[p] != 2u)
        return 0;
    memcpy(pk, ys_rpk[p], UPF_PK);
    return 1;
}
static int yq_pending(void) { return 0; }
static int yq_has(uint32_t p) { (void)p; return 0; }
static int yq_write(void) { return 0; }
static void yq_drop(void) {}
static int ys_ord_begin(uint32_t n) { (void)n; return YEI_EFLASH; }
static int ys_ord_chunk(uint32_t c, const uint16_t *v, uint32_t cnt) { (void)c; (void)v; (void)cnt; return YEI_EFLASH; }
void yei_store_init(void) {}
int yei_store_idle(void) { return 0; }
int yei_store_edited(uint16_t preset) { return preset < YEI_PRESET_MAX && ys_has[preset] != 0; }
static int ys_in(uint32_t preset) { return yei_store_edited((uint16_t)preset); }
uint16_t yei_store_count(void)
{
    uint16_t n = 0;
    for (uint32_t i = 0; i < YEI_PRESET_MAX; i++)
        n += ys_has[i] != 0;
    return n;
}
static uint16_t ys_rord[YEI_NPRESETS];          /* (Yei 0.3: an order in RAM too, for the < / > tests) */
static uint8_t ys_rcustom;
int yei_order_custom(void) { return ys_rcustom; }
int yei_store_reset(uint16_t preset)
{
    if (preset >= YEI_PRESET_MAX)
        return YEI_EARG;
    ys_has[preset] = 0;
    yei_store_gen++;
    return 0;
}
int yei_store_reset_all(void)
{
    memset(ys_has, 0, sizeof ys_has);
    yei_store_gen++;
    return 0;
}
uint16_t yei_order_at(uint16_t pos) { return pos < YEI_NPRESETS ? (ys_rcustom ? ys_rord[pos] : yei_nat_at(pos)) : 0; }
uint16_t yei_order_pos(uint16_t preset)
{
    uint32_t i;
    if (preset >= YEI_NPRESETS || !ys_rcustom)
        return preset < YEI_NPRESETS ? yei_nat_pos(preset) : YEI_NPRESETS;
    for (i = 0; i < YEI_NPRESETS && ys_rord[i] != preset; i++)
        ;
    return (uint16_t)i;
}
int yei_order_set(const uint16_t *list, uint16_t n)   /* (as the flash one: the list, then the rest in natural order) */
{
    static uint8_t seen[YEI_NPRESETS];
    uint32_t i, k = 0;
    if (n > YEI_NPRESETS || (n && !list))
        return YEI_EARG;
    memset(seen, 0, sizeof seen);
    for (i = 0; i < n; i++) {
        if (list[i] >= YEI_NPRESETS || seen[list[i]])
            return YEI_EARG;
        seen[list[i]] = 1;
    }
    for (i = 0; i < n; i++)
        ys_rord[k++] = list[i];
    for (i = 0; i < YEI_NPRESETS; i++)
        if (!seen[yei_nat_at(i)])
            ys_rord[k++] = yei_nat_at(i);
    ys_rcustom = n != 0;
    yei_store_gen++;
    return 0;
}

#else /* no store on this build (the FM-1, or no flash): every preset is factory, the natural order */
static int ys_put(uint32_t p, const up_rec_t *r, const uint8_t *pk) { (void)p; (void)r; (void)pk; return YEI_EFLASH; }
static int ys_get_rec(uint32_t p, up_rec_t *r) { (void)p; (void)r; return 0; }
static int ys_get_pk(uint32_t p, uint8_t *pk) { (void)p; (void)pk; return 0; }
static int yq_pending(void) { return 0; }
static int yq_has(uint32_t p) { (void)p; return 0; }
static int yq_write(void) { return 0; }
static void yq_drop(void) {}
static int ys_ord_begin(uint32_t n) { (void)n; return YEI_EFLASH; }
static int ys_ord_chunk(uint32_t c, const uint16_t *v, uint32_t cnt) { (void)c; (void)v; (void)cnt; return YEI_EFLASH; }
void yei_store_init(void) {}
int yei_store_idle(void) { return 0; }
int yei_store_edited(uint16_t preset) { (void)preset; return 0; }
static int ys_in(uint32_t preset) { (void)preset; return 0; }
uint16_t yei_store_count(void) { return 0; }
int yei_order_custom(void) { return 0; }
int yei_store_reset(uint16_t preset) { return preset < YEI_PRESET_MAX ? 0 : YEI_EARG; }
int yei_store_reset_all(void) { return 0; }
uint16_t yei_order_at(uint16_t pos) { return pos < YEI_NPRESETS ? yei_nat_at(pos) : 0; }
uint16_t yei_order_pos(uint16_t preset) { return preset < YEI_NPRESETS ? yei_nat_pos(preset) : YEI_NPRESETS; }
int yei_order_set(const uint16_t *list, uint16_t n) { (void)list; return n > YEI_NPRESETS ? YEI_EARG : YEI_EFLASH; }
#endif

uint16_t yei_order_count(void) { return YEI_NPRESETS; }

/* a record without a voice of its own (the editor's YEI_PUT, whose frame has none): p's version keeps the one it has
 * when only its name changes (up_fm6.c's rule for a user preset) */
static int ys_put_rec(uint32_t p, const up_rec_t *r)
{
    up_rec_t old;
    uint8_t pk[UPF_PK];
    return ys_put(p, r, ys_get_rec(p, &old) && upf_tag(&old) == upf_tag(r) && ys_get_pk(p, pk) ? pk : 0);
}

/* YEI-G-06: a user's version must be a sound of the preset's own synth, for a preset the panel has (not a U number:
 * those are the user slots, cmds 16..21; not past a group's presets): else opening it would move the panel to another
 * synth's group, or it would take one of the 128 and never be shown. Without the panel (the FM-1, host tests of the
 * store alone): any number of the key space */
static int ys_fits(uint32_t p, uint32_t engine)
{
#ifdef YEI_GSIZE
    uint32_t g = p / YEI_GSIZE;
    return p < YEI_NPRESET && g != YEI_GU && p % YEI_GSIZE < yg_count(g) && engine < NENGINES &&
           YEI_GROUPS[g].engi == engine;
#else
    (void)engine;
    return p < YEI_PRESET_MAX;
#endif
}

/* ---- the selected track (as upreset.c up_store / up_load) ---- */
/* the name a save without one gives (YEI-G-07): the factory preset's own ("Clavichord 1"; the panel's numbers,
 * jr106.c), else "PRESET 123" */
static void ys_default_name(char *b, uint32_t p)
{
#ifdef YEI_GSIZE
    uint32_t g = p / YEI_GSIZE, l = p % YEI_GSIZE, i;
    if (p < YEI_NPRESET && g != YEI_GU && l < yg_count(g)) {
        const char *n = ENGINES[YEI_GROUPS[g].engi]->presets[YEI_GROUPS[g].first + l].name;
        for (i = 0; n && i < 12u && n[i]; i++)
            b[i] = n[i] >= 32 && n[i] <= 126 ? n[i] : ' ';
        b[i] = 0;
        if (i && b[0] != ' ')
            return;
    }
#endif
    str_cpy(b, "PRESET ", 8);
    b[7] = (char)('0' + p / 100u % 10u);
    b[8] = (char)('0' + p / 10u % 10u);
    b[9] = (char)('0' + p % 10u);
    b[10] = 0;
}
/* the voice the selected J-DX7 track plays, when it is not the factory patch its SLOT says -> pk (UPF_PK bytes), 1 */
static int ys_own_pk(uint8_t *pk)
{
    uint8_t v[FM6_PACKED > FP_SIZE + 1u ? FM6_PACKED : FP_SIZE + 1u];
    const uint8_t *own = fm6_patch[(uint32_t)(TSEL - trk) % NTRK];
    int32_t s;
#if FELUCCA_JUNO
    if (CZ_HAS_TONE(TSEL->eng_req, TSEL->p)) {          /* a complete J-CZ1 sound: its envelopes */
        upf_pk_put((const uint8_t *)&cz_tone[(uint32_t)(TSEL - trk) % NTRK], pk);
        return 1;
    }
#endif
    if (TSEL->eng_req != ENGI_FM6)
        return 0;
    fm6_poll();                                         /* (a SLOT turned in this pass: its patch) */
    s = TSEL->p[P_E7];
    if (s >= 0 && s < (int32_t)FM6_NFACTORY) {
        fm6_unpack(FM6_FACTORY[s], v);
        if (!memcmp(v, own, FP_SIZE))
            return 0;
    }
    fm6_pack(own, v);
    upf_pk_put(v, pk);
    return 1;
}
int yei_store_save_named(uint16_t preset, const char *name)
{
    up_rec_t r, old;
    char b[16];
    uint8_t pk[UPF_PK];
    int own;
    uint32_t i, n;
    if (preset >= YEI_PRESET_MAX)
        return YEI_EARG;
    if (transport_busy())                               /* (as up_put: no erase while playing) */
        return YEI_EBUSY;
    for (n = 0; name && name[n] && n < 13u; n++)
        ;
    if (n > 12u || (n && !up_name_ok((const uint8_t *)name, n)))
        return YEI_EARG;
    if (!n) {                                           /* the name it had, or "PRESET nnn" */
        if (ys_get_rec(preset, &old)) {
            for (i = 0; i < 12u && old.name[i]; i++)
                b[i] = old.name[i];
            b[i] = 0;
        } else {
            ys_default_name(b, preset);
        }
        name = b;
    }
    own = ys_own_pk(pk);
    up_rec_from(&r, TSEL);
    memset(r.name, 0, sizeof r.name);
    for (i = 0; i < 12u && name[i]; i++)
        r.name[i] = name[i];
    return ys_put(preset, &r, own ? pk : 0);
}
int yei_store_save(uint16_t preset) { return yei_store_save_named(preset, 0); }

int yei_store_load(uint16_t preset, preset_t *out, char name[16])
{
    up_rec_t r;
    int16_t v[P_COUNT];
    uint32_t i;
    if (!ys_get_rec(preset, &r))
        return 0;
    for (i = 0; i < 12u && r.name[i]; i++)
        name[i] = r.name[i];
    name[i] = 0;
    if (out) {
        up_values(&r, v);
        memset(out, 0, sizeof *out);
        out->name = name;
        for (i = 0; i < 8u; i++)
            out->e[i] = (int8_t)v[P_E0 + i];
        out->env[0] = (uint8_t)v[P_ATK];
        out->env[1] = (uint8_t)v[P_DEC];
        out->env[2] = (uint8_t)v[P_SUS];
        out->env[3] = (uint8_t)v[P_REL];
        out->fenv = (int8_t)v[P_ED_FLT];
        out->mono = v[P_VOICE] != V_POLY;
        for (i = 0; i < 4u; i++)
            out->fx[i] = (uint8_t)(v[P_DIST + i] + 1);
    }
    return 1;
}

/* the user's version of preset -> the selected track: its engine and every parameter but the track's own
 * (param_kept), as upreset.c up_load; t->preset and the steps stay (the panel keeps which preset it is). 0 ok, 1 none */
int yei_store_apply(uint16_t preset)
{
    up_rec_t r;
    uint8_t pk[UPF_PK];
    int16_t v[P_COUNT];
    uint32_t i;
    track_t *t = TSEL;
    if (!ys_get_rec(preset, &r) || !ys_fits(preset, r.engine))   /* (another synth's sound: factory, YEI-G-06) */
        return 1;
    up_values(&r, v);
    load_begin(t, UNDO_SOUND);
    load_req |= (uint8_t)(1u << song.sel);           /* (a preset load: the keys and the ARP go on, seq.c; YEI-A-02) */
#if !FELUCCA_FM4
    if (r.engine == ENGI_DIGITAL) {
        int16_t p[P_COUNT];
        for (i = 0; i < P_COUNT; i++)
            p[i] = param_kept(i) ? t->p[i] : v[i];
        fm4_apply(t, p);
    } else
#endif
    {
        fm1_irq_off();                                  /* the audio ISR must not see half a sound */
        t->eng_req = r.engine;
        for (i = 0; i < P_COUNT; i++)
            if (!param_kept(i))
                t->p[i] = v[i];
        fm1_irq_on();
#if FELUCCA_JUNO
        if (CZ_HAS_TONE(r.engine, v)) {
            uint8_t c[FM6_PACKED];
            int has = ys_get_pk(preset, pk);
            if (has)
                upf_pk_get(pk, c);
            cz_tone_set((uint32_t)(t - trk), has ? c : 0);
        }
#endif
        if (r.engine == ENGI_FM6 && ys_get_pk(preset, pk)) {   /* J-DX7: the version's own voice (SLOT says so) */
            uint8_t c[FM6_PACKED], w[FP_SIZE + 1u];
            uint32_t tr = (uint32_t)(t - trk);
            upf_pk_get(pk, c);
            fm6_unpack(c, w);
            fm6_set_patch(tr, w);
            fm6_adopt(tr);
        }
    }
    t->user = 0;
    load_end(t);
    sync_reload = 1;
    ui.force = 1;
    return 0;
}

/* J-CZ1's TONE MIX: the second sound of each part that asks for one (CF_MIX: 1 + its number in the group), the user's
 * version of it when there is one, as a complete tone in the engine's memory (je_cz1.c cz_mix_t). The notes to come take
 * it; what sounds keeps the one it has */
#if FELUCCA_JUNO && defined(YEI_GSIZE)
/* a place no voice sounds from, the other one than the coming notes' first: 0 1. Both sounding (notes held through two
 * turns): the older one's voices fade, and 2, not yet (called locked) */
static uint32_t ymx_free(track_t *t)
{
    cz_part_t *z = CZ_MEM(t);
    uint32_t i, o = z->cur == 1u, used = 0;                 /* (o: the other place) */
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && z->v[i].mx)
            used |= 1u << ((z->v[i].mx - 1u) & 1u);
    if (!(used >> o & 1u))
        return o;
    if (!(used >> (o ^ 1u) & 1u))
        return o ^ 1u;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].stage != 4u && z->v[i].mx == o + 1u)
            voice_kill(&t->v[i]);
    return 2;
}
static int ymx_fill(track_t *t, uint32_t n)             /* 0: no place yet */
{
    cz_mix_t m;
    cz_part_t *z = CZ_MEM(t);
    up_rec_t r;
    uint8_t c[UPF_PK], pk[FM6_PACKED];
    const preset_t *f = &ENG_PHASE.presets[(n - 1u) % ENG_PHASE.npresets];
    uint32_t i, k;
    int32_t a, b, tr;
    k = fm1__lock();
    i = ymx_free(t);
    fm1__unlock(k);
    if (i > 1u)
        return 0;
    for (i = 0; i < P_COUNT; i++)
        m.p[i] = TP[i].def;
    if (ys_get_rec((uint16_t)(YEI_GZ * YEI_GSIZE + n - 1u), &r) && r.engine == ENGI_PHASE) {
        up_values(&r, m.p);
        k = CZ_ISFULL(m.p) && ys_get_pk(YEI_GZ * YEI_GSIZE + n - 1u, c);
        if (k)
            upf_pk_get(c, pk);
        if (CZ_ISFULL(m.p) && (!k || cz_tone_read(&m.q, pk)))
            cz_tone_init(&m.q);
    } else {
        for (i = 0; i < 8u; i++)
            m.p[P_E0 + i] = f->e[i];
        for (i = 0; i < 4u; i++)
            m.p[P_ATK + i] = f->env[i];
        cz_preset_x(m.p, (n - 1u) % ENG_PHASE.npresets, &m.q);
    }
    if (!CZ_ISFULL(m.p))
        cz_convert(m.p, &m.q);
    a = LEVEL_Q12[m.p[P_LEVEL] & 127], b = LEVEL_Q12[(t->p[CF_MIXV] > 0 ? t->p[CF_MIXV] : t->p[P_LEVEL]) & 127];
    m.g = b && a < b ? (a << 15) / b : 32767;
    tr = (m.p[P_TRANS] + 53) / 12 - (t->p[P_TRANS] + 53) / 12;   /* (the octaves; KEY TRANS is the track's) */
    m.oct = (int16_t)tr;
    m.ref = (int16_t)n;
    k = fm1__lock();
    i = 2;
    if (t->engine == ENGI_PHASE && eng_mem_owner[(uint32_t)(t - trk) % NPART] == ENGI_PHASE + 1u && (i = ymx_free(t)) < 2u) {
        z->mix[i] = m;                                      /* (looked at again: a note may have come meanwhile) */
        z->cur = (uint8_t)(i + 1u);
    }
    fm1__unlock(k);
    return i < 2u;
}
void yei_mix_poll(void)
{
    static uint32_t was[NPART];
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        track_t *t = &trk[i];
        uint32_t key;
        if (t->engine != ENGI_PHASE || t->eng_req != ENGI_PHASE || !cz_mix_lv(t->p))
            continue;
        key = (uint32_t)t->p[CF_MIX] | (uint32_t)(t->p[CF_MIXV] & 127) << 8 | (uint32_t)((t->p[P_TRANS] + 53) / 12) << 16 |
              (uint32_t)yei_store_gen << 24;
        if (CZ_MEM(t)->cur && was[i] == key)
            continue;
        if (!ymx_fill(t, (uint32_t)clamp(t->p[CF_MIX], 1, YEI_GSIZE)))
            continue;                                       /* (the next pass) */
        was[i] = key;
        if (CZ_MEM(t)->cur)
            CZ_MEM(t)->mix[CZ_MEM(t)->cur - 1u].ref = t->p[CF_MIX];
    }
}
#else
void yei_mix_poll(void) {}
#endif
