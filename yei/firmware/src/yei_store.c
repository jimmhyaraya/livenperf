/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: transparent preset editing, the store of "the user's version of preset N" and the < / > order
 * (API: yei_store.h; flash layout and reasoning: yei/YEI-STORAGE.txt). Compiled at the end of upreset.c (it uses its
 * 192-byte record, up_rec_t, so any engine's sound fits), after storage.c (st_read / st_erase / st_prog, st_crc32).
 *
 * A log in its own flash area (SMK-37: FL_YEI_LO..FL_YEI_HI = 0xB1000..0xBAFFF, ten 4 KiB sectors in FL_DATA, the
 * store's spare). Nothing is mirrored in RAM but an index preset -> slot (one byte each) and the order's bitmap.
 *   sector: 0 magic "YEIS", 4 u16 version, 6 u16 slots a sector (19), 8 u32 retired (FF.. = in use), 12 u32 CRC of
 *           0..7; 16 eight sequence pairs (seq, ~seq): the first written with the header, the others "bump" a sector
 *           that holds only live entries to the newest place without copying it (see ys_room); then 19 entries.
 *   entry (208 B): u16 key (kind << 12 | n), u16 aux, u32 gen, u32 0, u32 CRC of the rest, 192 B payload.
 *           REC n = preset, payload = upreset.c's up_rec_t; DEL n = preset (back to factory); CLR (every preset back
 *           to factory); ORD n = chunk 0..5 of the order (aux its length, gen the order's generation; 96 presets a
 *           chunk, u16 LE). The order of a generation is in use when all its chunks are there.
 * Entries are only appended: a save is one entry (208 B, one or two page programs) in the newest sector. The log is
 * read in sector-sequence then slot order: the last entry of a preset wins. Each write is CRC checked and read back;
 * a cut write is an entry that fails its CRC (skipped); an entry slot is free only when all its bytes are 0xFF.
 * Space: a new sector is opened while two or more are free (one always stays spare). With one free, the OLDEST sector
 * is compacted: its live entries are written into the spare first, the spare's header LAST, then the old sector
 * is retired (its retired word programmed); a cut anywhere leaves either the old sector in charge (the half written
 * spare is not valid: erased when it is next opened) or both (the copies are newer: the same content). Deletions and
 * CLR die with the oldest sector (nothing older is left for them to hide). An oldest sector that is all live is
 * bumped instead (a sequence pair: no erase, no copy). So a save programs one entry and, now and then, erases one
 * sector (as a user preset save, upreset.c up_put, erases one every time).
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
#define YS_NSEQ 8u                              /* sequence pairs a sector (1 + 7 bumps) */
#define YS_HDR (16u + YS_NSEQ * 8u)             /* 80 */
#define YS_ESZ 208u
#define YS_NSL ((YS_SEC - YS_HDR) / YS_ESZ)     /* 19 entries a sector */
#define YS_NSLOT (YS_NSEC * YS_NSL)
#define YS_NONE 0xFFu
#define YS_OPC 96u                              /* presets an order chunk */
#define YS_NOC ((YEI_PRESET_MAX + YS_OPC - 1u) / YS_OPC)   /* 6 */
enum { YK_REC = 1, YK_DEL, YK_CLR, YK_ORD };
#define YS_KEY(k, n) ((uint16_t)((uint32_t)(k) << 12 | (n)))
_Static_assert(YS_NSL == 19u && YS_HDR + YS_NSL * YS_ESZ <= YS_SEC, "Yei store: sector layout");
_Static_assert(YS_NSLOT < YS_NONE, "Yei store: a slot in a byte");
_Static_assert(sizeof(up_rec_t) == YS_ESZ - 16u && YS_OPC * 2u == YS_ESZ - 16u, "Yei store: entry payload");
_Static_assert(YS_NSEC >= 4u && (YS_NSEC - 1u) * YS_NSL >= YEI_STORE_MAX + 2u * YS_NOC + 1u,
               "Yei store: room for 128 records, the order twice and one more, a sector spare");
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
static uint8_t ys_obm[YEI_PRESET_MAX / 8u] __attribute__((section(".pool")));   /* presets in the stored order */
static uint8_t ys_pbm[YEI_PRESET_MAX / 8u] __attribute__((section(".pool")));   /* .. in the one being written */
static struct {
    uint32_t sseq[YS_NSEC];                     /* a sector's sequence, 0: not in use (free, retired, foreign) */
    uint8_t sfill[YS_NSEC];                     /* its next free slot */
    uint8_t sbump[YS_NSEC];                     /* sequence pairs used (written or cut) */
    uint32_t seq_max;                           /* the newest sequence seen */
    uint32_t gen_max;                           /* the newest order generation seen */
    uint32_t ord_gen;                           /* the order in use (0: none) */
    uint16_t ord_n;                             /* its length (0: the natural order) */
    uint8_t ord_slot[YS_NOC];
    uint32_t pend_gen;                          /* an order being written (0: none) */
    uint16_t pend_n, pend_next;
    uint8_t pend_slot[YS_NOC];
    uint16_t nrec;
    uint8_t ready, ok;
    uint16_t erases;                            /* (tests: erases so far) */
} ys;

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
    default: return 0;
    }
}
static uint32_t ys_nch(uint32_t n) { return n ? (n + YS_OPC - 1u) / YS_OPC : 1u; }   /* chunks of an order of n */

/* sector header: in use -> its sequence (> 0), else 0; *bumps the pairs used */
static uint32_t ys_head_seq(uint32_t sec, uint8_t *bumps)
{
    uint32_t h[YS_HDR / 4u], i, seq = 0;
    *bumps = 0;
    if (st_read(ys_sec(sec), h, sizeof h) || h[0] != YS_MAGIC || (h[1] & 0xFFFFu) != YS_VER || h[1] >> 16 != YS_NSL ||
        h[2] != 0xFFFFFFFFu || h[3] != st_crc32(h, 8u))
        return 0;
    for (i = 0; i < YS_NSEQ; i++) {
        uint32_t a = h[4u + 2u * i], b = h[5u + 2u * i];
        if (a == 0xFFFFFFFFu && b == 0xFFFFFFFFu)
            break;
        *bumps = (uint8_t)(i + 1u);
        if (a == ~b && a)
            seq = a;                            /* the last whole pair (a cut one is skipped) */
    }
    return seq;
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

/* the whole area -> the index (boot; tests after a simulated power cut) */
static void ys_scan(void)
{
    uint32_t order[YS_NSEC], n = 0, i, j;
    uint32_t cand_gen = 0, cand_n = 0, cand_have = 0, act_n = 0, act_gen = 0;
    uint8_t cand_slot[YS_NOC], act_slot[YS_NOC];
    ys_ent_t e;
    memset(&ys, 0, sizeof ys);
    memset(ys_idx, YS_NONE, sizeof ys_idx);
    memset(ys_obm, 0, sizeof ys_obm);
    for (i = 0; i < YS_NSEC; i++) {
        ys.sseq[i] = ys_head_seq(i, &ys.sbump[i]);
        if (!ys.sseq[i])
            continue;
        if (ys.sseq[i] > ys.seq_max)
            ys.seq_max = ys.sseq[i];
        for (j = n++; j && ys.sseq[order[j - 1u]] > ys.sseq[i]; j--)   /* by sequence */
            order[j] = order[j - 1u];
        order[j] = i;
    }
    for (j = 0; j < n; j++) {
        uint32_t sec = order[j], k;
        ys.sfill[sec] = YS_NSL;
        for (k = 0; k < YS_NSL; k++) {
            uint32_t s = sec * YS_NSL + k, kind, p;
            if (st_read(ys_addr(s), &e, sizeof e))
                continue;
            if (e.key == 0xFFFFu && ys_blank(ys_addr(s), YS_ESZ)) {
                ys.sfill[sec] = (uint8_t)k;     /* (entries are appended: the rest is free) */
                break;
            }
            if (!ys_ent_ok(&e))
                continue;                       /* a cut or damaged entry: skipped */
            kind = e.key >> 12;
            p = e.key & 0xFFFu;
            if (kind == YK_REC)
                ys_idx[p] = (uint8_t)s;
            else if (kind == YK_DEL)
                ys_idx[p] = YS_NONE;
            else if (kind == YK_CLR)
                memset(ys_idx, YS_NONE, sizeof ys_idx);
            else {                              /* YK_ORD */
                if (e.gen > ys.gen_max)
                    ys.gen_max = e.gen;
                if (e.gen == act_gen && e.aux == act_n) {
                    act_slot[p] = (uint8_t)s;   /* (a compaction's copy) */
                } else if (e.gen == cand_gen && e.aux == cand_n) {
                    cand_slot[p] = (uint8_t)s;
                    cand_have |= 1u << p;
                } else if (e.gen > act_gen && e.gen > cand_gen) {
                    cand_gen = e.gen;
                    cand_n = e.aux;
                    cand_have = 1u << p;
                    cand_slot[p] = (uint8_t)s;
                } else {
                    continue;
                }
                if (cand_gen && cand_have == (1u << ys_nch(cand_n)) - 1u) {
                    act_gen = cand_gen;
                    act_n = cand_n;
                    memcpy(act_slot, cand_slot, sizeof act_slot);
                    cand_gen = cand_have = 0;
                }
            }
        }
    }
    for (i = 0; i < YEI_PRESET_MAX; i++)
        ys.nrec += ys_idx[i] != YS_NONE;
    ys.ord_gen = act_gen;
    ys.ord_n = (uint16_t)act_n;
    memcpy(ys.ord_slot, act_slot, sizeof ys.ord_slot);
    if (act_gen)
        ys_order_check();
    ys.ok = 1;
    ys.ready = 1;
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
    if (ys_prog(ys_sec(sec), h, sizeof h) || !ys_same(ys_sec(sec), h, sizeof h))
        return -7;
    ys.seq_max = seq;
    ys.sseq[sec] = seq;
    ys.sbump[sec] = 1;
    return 0;
}

/* slot s (a REC or ORD entry) holds what the index says: it must survive a compaction */
static int ys_live(uint32_t s, const ys_ent_t *e)
{
    uint32_t kind = e->key >> 12, n = e->key & 0xFFFu, c;
    if (kind == YK_REC)
        return n < YEI_PRESET_MAX && ys_idx[n] == s;
    if (kind != YK_ORD)
        return 0;
    for (c = 0; c < YS_NOC; c++)
        if ((ys.ord_gen && c < ys_nch(ys.ord_n) && ys.ord_slot[c] == s) ||
            (ys.pend_gen && c < ys.pend_next && ys.pend_slot[c] == s))
            return 1;
    return 0;
}
static void ys_moved(uint32_t from, uint32_t to)   /* the index follows a copy */
{
    uint32_t i;
    for (i = 0; i < YEI_PRESET_MAX; i++)
        if (ys_idx[i] == from)
            ys_idx[i] = (uint8_t)to;
    for (i = 0; i < YS_NOC; i++) {
        if (ys.ord_slot[i] == from)
            ys.ord_slot[i] = (uint8_t)to;
        if (ys.pend_slot[i] == from)
            ys.pend_slot[i] = (uint8_t)to;
    }
}

/* the oldest sector v: retired when nothing in it lives; bumped when everything does; else its live entries into a
 * free sector, that sector's header last, then v retired. 0 done, < 0 a flash error */
static int ys_compact(uint32_t v)
{
    uint8_t from[YS_NSL];
    uint32_t i, live = 0, d;
    int f, rc;
    ys_ent_t e;
    for (i = 0; i < ys.sfill[v]; i++) {
        uint32_t s = v * YS_NSL + i;
        if (st_read(ys_addr(s), &e, 16u))
            return -7;
        if (ys_live(s, &e))
            from[live++] = (uint8_t)s;
    }
    if (live && live == ys.sfill[v] && live == YS_NSL && ys.sbump[v] < YS_NSEQ) {   /* all live: bump it */
        uint32_t pr[2], off = ys_sec(v) + 16u + ys.sbump[v] * 8u, seq = ys.seq_max + 1u;
        pr[0] = seq;
        pr[1] = ~seq;
        ys.sbump[v]++;                          /* (used, written or not) */
        if (ys_prog(off, pr, 8u) || !ys_same(off, pr, 8u))
            return -7;
        ys.seq_max = seq;
        ys.sseq[v] = seq;
        return 0;
    }
    if (live) {
        if ((f = ys_free_after((int)v)) < 0)
            return -7;                          /* (no spare: cannot happen, see ys_room) */
        if ((rc = ys_prepare((uint32_t)f)) != 0)
            return rc;
        for (i = 0; i < live; i++) {
            d = (uint32_t)f * YS_NSL + i;
            if (st_read(ys_addr(from[i]), &e, sizeof e) || !ys_ent_ok(&e) || ys_prog(ys_addr(d), &e, sizeof e) ||
                !ys_same(ys_addr(d), &e, sizeof e))
                return -7;                      /* (the copy is not valid until its header: v still holds all) */
        }
        if ((rc = ys_commit((uint32_t)f)) != 0)
            return rc;
        ys.sfill[f] = (uint8_t)live;
        for (i = 0; i < live; i++)
            ys_moved(from[i], (uint32_t)f * YS_NSL + i);
    }
    {
        static const uint32_t ZERO = 0;
        ys.sseq[v] = 0;                         /* retired (a cut program: not all 1s, retired as well) */
        st_prog(ys_sec(v) + 8u, &ZERO, 4u);
    }
    return 0;
}

/* room for one entry in the newest sector: 0, or < 0 */
static int ys_room(void)
{
    uint32_t it;
    int h, rc;
    for (it = 0; it < 4u * YS_NSEC + YS_NSEQ; it++) {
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
        if ((rc = ys_compact((uint32_t)ys_oldest())) != 0)
            return rc;
    }
    return YEI_EFULL;
}

/* e appended (its CRC set here) -> its slot, or < 0 */
static int ys_append(ys_ent_t *e)
{
    int h, rc;
    uint32_t s;
    if (!ys.ok)
        return YEI_EFLASH;
    if ((rc = ys_room()) != 0)
        return rc == YEI_EFULL ? rc : YEI_EFLASH;
    h = ys_head();
    s = (uint32_t)h * YS_NSL + ys.sfill[h]++;  /* (the slot is used, written or not) */
    e->rsv = 0;
    e->crc = ys_crc(e);
    if (ys_prog(ys_addr(s), e, sizeof *e) || !ys_same(ys_addr(s), e, sizeof *e))
        return YEI_EFLASH;
    return (int)s;
}

/* record r as the user's version of p (r valid, upreset.c up_valid): 0 or YEI_E* */
static int ys_put_rec(uint32_t p, const up_rec_t *r)
{
    ys_ent_t e;
    int s;
    if (p >= YEI_PRESET_MAX || !up_valid(r))
        return YEI_EARG;
    if (ys_idx[p] == YS_NONE && ys.nrec >= YEI_STORE_MAX)
        return YEI_EFULL;
    e.key = YS_KEY(YK_REC, p);
    e.aux = 0;
    e.gen = 0;
    memcpy(e.d, r, sizeof e.d);
    if ((s = ys_append(&e)) < 0)
        return s;
    ys.nrec += ys_idx[p] == YS_NONE;
    ys_idx[p] = (uint8_t)s;
    yei_store_gen++;
    return 0;
}
static int ys_get_rec(uint32_t p, up_rec_t *r)  /* 1 = the user's version of p, valid, in *r */
{
    if (p >= YEI_PRESET_MAX || ys_idx[p] == YS_NONE || st_read(ys_addr(ys_idx[p]) + 16u, r, sizeof *r))
        return 0;
    return up_valid(r);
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
    if (!flash_ok) {                                    /* (not the expected part: RAM only, every preset factory) */
        memset(&ys, 0, sizeof ys);
        memset(ys_idx, YS_NONE, sizeof ys_idx);
        memset(ys_obm, 0, sizeof ys_obm);
        ys.ready = 1;
        return;
    }
    ys_scan();
}
int yei_store_edited(uint16_t preset) { return preset < YEI_PRESET_MAX && ys_idx[preset] != YS_NONE; }
uint16_t yei_store_count(void) { return ys.nrec; }
int yei_order_custom(void) { return ys.ord_n != 0; }

int yei_store_reset(uint16_t preset)
{
    int rc;
    if (preset >= YEI_PRESET_MAX)
        return YEI_EARG;
    if (ys_idx[preset] == YS_NONE)
        return 0;
    if (transport_busy())
        return YEI_EBUSY;
    if ((rc = ys_mark(YK_DEL, preset)) != 0)
        return rc;
    ys_idx[preset] = YS_NONE;
    ys.nrec--;
    return 0;
}
int yei_store_reset_all(void)
{
    int rc;
    if (!ys.nrec)
        return 0;
    if (transport_busy())
        return YEI_EBUSY;
    if ((rc = ys_mark(YK_CLR, 0)) != 0)
        return rc;
    memset(ys_idx, YS_NONE, sizeof ys_idx);
    ys.nrec = 0;
    return 0;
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
    for (p = 0; p < YEI_NPRESETS; p++)
        if (!ys_bit(ys_obm, p) && !k--)
            return (uint16_t)p;
    return 0;
}
uint16_t yei_order_pos(uint16_t preset)
{
    uint32_t i, n = 0;
    if (preset >= YEI_NPRESETS)
        return YEI_NPRESETS;
    if (!ys_bit(ys_obm, preset)) {              /* after the stored ones, in natural order */
        for (i = 0; i < preset; i++)
            n += !ys_bit(ys_obm, i);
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

#else /* no store on this build (the FM-1, or no flash): every preset is factory, the natural order */
static int ys_put_rec(uint32_t p, const up_rec_t *r) { (void)p; (void)r; return YEI_EFLASH; }
static int ys_get_rec(uint32_t p, up_rec_t *r) { (void)p; (void)r; return 0; }
static int ys_ord_begin(uint32_t n) { (void)n; return YEI_EFLASH; }
static int ys_ord_chunk(uint32_t c, const uint16_t *v, uint32_t cnt) { (void)c; (void)v; (void)cnt; return YEI_EFLASH; }
void yei_store_init(void) {}
int yei_store_edited(uint16_t preset) { (void)preset; return 0; }
uint16_t yei_store_count(void) { return 0; }
int yei_order_custom(void) { return 0; }
int yei_store_reset(uint16_t preset) { return preset < YEI_PRESET_MAX ? 0 : YEI_EARG; }
int yei_store_reset_all(void) { return 0; }
uint16_t yei_order_at(uint16_t pos) { return pos < YEI_NPRESETS ? pos : 0; }
uint16_t yei_order_pos(uint16_t preset) { return preset < YEI_NPRESETS ? preset : YEI_NPRESETS; }
int yei_order_set(const uint16_t *list, uint16_t n) { (void)list; return n > YEI_NPRESETS ? YEI_EARG : YEI_EFLASH; }
#endif

uint16_t yei_order_count(void) { return YEI_NPRESETS; }

/* ---- the selected track (as upreset.c up_store / up_load) ---- */
static void ys_default_name(char *b, uint32_t p)   /* "PRESET 123" */
{
    str_cpy(b, "PRESET ", 8);
    b[7] = (char)('0' + p / 100u % 10u);
    b[8] = (char)('0' + p / 10u % 10u);
    b[9] = (char)('0' + p % 10u);
    b[10] = 0;
}
int yei_store_save_named(uint16_t preset, const char *name)
{
    up_rec_t r, old;
    char b[16];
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
    up_rec_from(&r, TSEL);
    memset(r.name, 0, sizeof r.name);
    for (i = 0; i < 12u && name[i]; i++)
        r.name[i] = name[i];
    return ys_put_rec(preset, &r);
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
    int16_t v[P_COUNT];
    uint32_t i;
    track_t *t = TSEL;
    if (!ys_get_rec(preset, &r))
        return 1;
    up_values(&r, v);
    load_begin(t, UNDO_SOUND);
    panic_req |= (uint8_t)(1u << song.sel);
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
    }
    t->user = 0;
    load_end(t);
    sync_reload = 1;
    ui.force = 1;
    return 0;
}
