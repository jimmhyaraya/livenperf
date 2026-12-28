/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Persistent storage on the SPI NOR.
 *
 * Every object has an A/B sector pair. A save goes to the copy that is not
 * the current one: erase the sector, program the payload (from offset 256),
 * then the 32-byte header at offset 0 last. The header is the commit record;
 * on load the valid copy with the highest seq wins, so a torn write leaves
 * the previous copy in charge.
 *
 * Flash access goes through three hooks (also used by the host test):
 *   st_read(off, dst, n)   st_erase(off)   st_prog(off, src, n)
 */
#ifndef UI_SMALL                 /* (2.7) compiled for size: not the audio path (gfx.c UI_SMALL); the host tests and the loader: nothing */
#define UI_SMALL
#endif
#define ST_MAGIC 0x554C4546u                   /* "FELU" */
#define ST_SECTOR 4096u
#define ST_PAYLOAD_OFF 256u
#define ST_PAYLOAD_MAX (ST_SECTOR - ST_PAYLOAD_OFF)

/* flash map (FL_DATA 0x97000..0xDFFFF, FL_GLOB 0xFC000..): settings 0xFC000 / 0xFD000, projects
 * 0x97000..0x9EFFF, user sample slots 0xA0000..0xDBFFF (eng_sample.c), user preset banks 0xDC000..0xDFFFF
 * (upreset.c); the working project (autosave, project.c): copy A 0x9F000, copy B 0xFE000 (the two sectors
 * left: A/B needs no two neighbours); the FM6 patch bank (fm6_bank.c, SLOOP 2.4): 0xE5000 / 0xE6000, the first
 * two sectors of the free 0xE5000..0xFBFFF after the update staging (FL_FM6, fm1_flash.h) */
/* LIVEnPERF: the setlist and 9 song banks (lnp_song.c) in what was the user sample slot USR4, 0xE7000..0xFAFFF; the
 * pattern bank (0.9, lnp_song.c OBJ_PATS): the FM-1 0xFB000 (A), 0xDB000 (B: USR3's last sector, the slot 76 KiB,
 * eng_sample.c SMP_USER_LEN; DevOps 2026-12-08); the SMK-37 0xB0000 / 0xB1000 (FL_DATA's spare) */
/* LIVEnPERF 1.0 (Jim 2026-12-09): the user presets' UP_NBANK banks (upreset.c, OBJ_UB0..) where SLOOP's 4 projects and
 * its 2 user preset banks were (the projects: never read or written now, st_head); the SMK-37's 7th..10th in FL_DATA's
 * spare 0xB2000..0xB9FFF. SLOOP's banks (OBJ_UPRESET0/1) stay readable for 0.9's USER 1-32 (upreset.c up_boot) */
#ifndef UP_NBANK                                   /* (LIVEnPERF 1.0: USER's banks; a host test that takes storage.c alone) */
#include "core.h"
#endif
enum { OBJ_SETTINGS, OBJ_PROJECT0, OBJ_UPRESET0 = OBJ_PROJECT0 + 4, OBJ_AUTOSAVE = OBJ_UPRESET0 + 2, OBJ_FM6BANK,
       OBJ_SETLIST, OBJ_SONG0, OBJ_PATS = OBJ_SONG0 + 9, OBJ_UB0, OBJ_COUNT = OBJ_UB0 + UP_NBANK };

typedef struct {
    uint32_t magic;
    uint16_t type, slot;
    uint32_t seq, len, crc, rsv[2];
    uint32_t hcrc;
} st_hdr_t;

static int st_read(uint32_t off, void *dst, uint32_t n);
static int st_erase(uint32_t off);
static int st_prog(uint32_t off, const void *src, uint32_t n);

static uint32_t st_crc32(const void *p, uint32_t n)   /* zlib CRC-32, 4 bits per step */
{
    static const uint32_t T[16] = {
        0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    const uint8_t *b = p;
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *b++;
        c = (c >> 4) ^ T[c & 15u];
        c = (c >> 4) ^ T[c & 15u];
    }
    return ~c;
}

#if BOARD_SMK37
/* SMK-37 Pro (LIVEnPERF; Snoop37's store, DevOps' map, fm1_flash_map.h): every SLOOP object in FL_DATA 0x9D000..0xBAFFF
 * (the stock VM), A/B neighbours: projects 0x9D000..0xA4FFF, user preset banks 0xA5000..0xA8FFF, autosave 0xA9000 /
 * 0xAA000, FM6 bank 0xAB000 / 0xAC000, settings 0xAD000 / 0xAE000; the owner tag 0xAF000; 0xB0000..0xBAFFF spare.
 * The setlist and the 9 song banks in FL_LNP 0xC2000..0xD5FFF, as the FM-1's (the same format: the editor and the app do
 * not change). Never near BTIF / USRTRIM (0xC0000..0xC1FFF) or key_mac (0xFF000); (1.4) the stock resources 0xF4000..
 * 0xFDFFF: the sample slot USR2's only (eng_sample.c) */
#define ST_SMK_BASE 0x9D000u
#define ST_SMK_SECTORS (2u * OBJ_SETLIST)
#define ST_OWNER_OFF (ST_SMK_BASE + ST_SMK_SECTORS * ST_SECTOR)
_Static_assert(OBJ_SETLIST == 9 && OBJ_SONG0 == OBJ_SETLIST + 1, "the SLOOP objects come first, then the songs");
_Static_assert(ST_OWNER_OFF + ST_SECTOR <= FL_DATA_HI, "SMK store: past FL_DATA");
_Static_assert(FL_LNP_LO + 2u * (OBJ_PATS - OBJ_SETLIST) * ST_SECTOR == FL_LNP_HI, "SMK: the setlist and songs fill FL_LNP");
#define ST_SMK_PATS 0xB0000u                 /* (0.9) the pattern bank, A / B, in FL_DATA's spare 0xB0000..0xBAFFF */
_Static_assert(ST_SMK_PATS >= ST_OWNER_OFF + ST_SECTOR && ST_SMK_PATS + 2u * ST_SECTOR <= FL_DATA_HI, "SMK: OBJ_PATS");
#define ST_SMK_UB6 0xB2000u                  /* (1.0) the user presets' banks 7..10, A / B (1.4: 11, 12 the song banks 8, 9's) */
_Static_assert(ST_SMK_UB6 >= ST_SMK_PATS + 2u * ST_SECTOR && ST_SMK_UB6 + 8u * ST_SECTOR <= FL_DATA_HI, "SMK: OBJ_UB0 + 6..9");
UI_SMALL static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1) */
{
    static const uint8_t ORDER[OBJ_SETLIST] = {
        [OBJ_PROJECT0] = 0, [OBJ_PROJECT0 + 1] = 1, [OBJ_PROJECT0 + 2] = 2, [OBJ_PROJECT0 + 3] = 3,
        [OBJ_UPRESET0] = 4, [OBJ_UPRESET0 + 1] = 5, [OBJ_AUTOSAVE] = 6, [OBJ_FM6BANK] = 7, [OBJ_SETTINGS] = 8};
    if (obj == OBJ_PATS)
        return ST_SMK_PATS + (copy & 1u) * ST_SECTOR;
    if (obj >= OBJ_UB0)                          /* (1.0) the projects' 4, SLOOP's 2 banks', then the spare */
        return obj < OBJ_UB0 + 6u ? st_sector(obj - OBJ_UB0 < 4u ? OBJ_PROJECT0 + obj - OBJ_UB0 : OBJ_UPRESET0 + obj - OBJ_UB0 - 4u, copy)
             : obj >= OBJ_UB0 + 12u ? st_sector(OBJ_SONG0 + 2u + obj - OBJ_UB0 - 12u, copy)   /* (LIVEnPERF 1.4.1: the */
             : obj >= OBJ_UB0 + 10u ? st_sector(OBJ_PATS - 2u + obj - OBJ_UB0 - 10u, copy)   /* songs as references; 1.4: */
                                  : ST_SMK_UB6 + ((obj - OBJ_UB0 - 6u) * 2u + (copy & 1u)) * ST_SECTOR;   /* compact) */
    if (obj >= OBJ_SETLIST)
        return FL_LNP_LO + ((obj - OBJ_SETLIST) * 2u + (copy & 1u)) * ST_SECTOR;
    return ST_SMK_BASE + (ORDER[obj] * 2u + (copy & 1u)) * ST_SECTOR;
}

/* The owner of the store (Snoop37). Several FM-1 firmwares are ported to the SMK-37 with the same board layer and this
 * same store area, each with its own object formats: a firmware must never parse another's data. The sector after the
 * objects holds "SMK37DATA" + the firmware family ("LNP"). Ours: load as ever. Anything else (erased: the stock
 * firmware's VM, or a SLOOP / Snoop37 store): clear the SLOOP objects and take the store. The songs (FL_LNP) check
 * themselves (magic, type, CRC); calibration, BT pairing and key_mac are outside: never touched.
 * (LIVEnPERF 2.7.2, Jim 2026-12-27: five USER sounds gone unsaid) Data of another firmware there (the Yei Edition's, a
 * SLOOP's): not one sector erased at power-on. st_foreign: the area read as empty (st_head) and nothing saved (st_save3)
 * until the player says ERASE (lnp_stage.c lnp_fq_draw, st_take); the other firmware put back finds its data whole.
 * Only the stock firmware's VM or an empty area is taken unasked. What is LIVEnPERF's alone there (USER's banks, the
 * patterns: types no other family has, each with its CRC) stays, and a store that lost only its tag is ours again */
#define ST_YEIS 0x53494559u                     /* "YEIS": the Yei Edition's preset store (yei_store.c) */
static uint8_t st_foreign;                      /* 1: asked on the screen, 2: answered KEEP (asked at the next power-on) */
UI_SMALL static int st_lnp_sector(uint32_t off)  /* a USER bank or the patterns, whole, where they belong */
{
    st_hdr_t h;
    return !st_read(off, &h, sizeof h) && h.magic == ST_MAGIC && h.type >= OBJ_PATS && h.type < OBJ_COUNT && h.slot < 2u &&
           h.hcrc == st_crc32(&h, sizeof h - 4u) && st_sector(h.type, h.slot) == off;
}
UI_SMALL static void st_owner_tag(uint8_t *want)
{
    uint32_t i;
    for (i = 0; i < 16u; i++)
        want[i] = i < 12u ? (uint8_t)"SMK37DATALNP"[i] : 0u;
}
UI_SMALL static int st_take(int all)            /* the store ours: what is not LIVEnPERF's erased (all 0: only the tag). The
                                                 * tag last: a power cut before it, asked again */
{
    uint8_t want[16];
    uint32_t s;
    int bad = 0;
    for (s = ST_SMK_BASE; all && s < FL_DATA_HI; s += ST_SECTOR)   /* (to its end: the Yei's presets are 0xB1000..) */
        if (s != ST_OWNER_OFF && !st_lnp_sector(s))
            bad |= st_erase(s);
    st_owner_tag(want);
    bad |= st_erase(ST_OWNER_OFF);
    bad |= st_prog(ST_OWNER_OFF, want, 16);
    if (!bad)
        st_foreign = 0;
    return bad;
}
UI_SMALL static void st_owner_check(void)
{
    uint8_t tag[16], want[16];
    uint32_t s, w, other, known = 0, mine = 0, yeis = 0, data = 0;
    st_foreign = 0;
    st_owner_tag(want);
    if (st_read(ST_OWNER_OFF, tag, 16)) {
        st_foreign = 2;                         /* (not readable: nothing known, nothing written) */
        return;
    }
    if (!memcmp(tag, want, 16))
        return;
    other = !memcmp(tag, want, 9);              /* (another family's tag) */
    for (s = ST_SMK_BASE; s < FL_DATA_HI; s += ST_SECTOR)
        if (s != ST_OWNER_OFF && !st_read(s, &w, 4)) {
            data |= w != 0xFFFFFFFFu;
            known |= w == ST_MAGIC || w == ST_YEIS;
            yeis |= w == ST_YEIS;               /* (the Yei's presets by a USER bank of ours, its tag lost: asked too) */
            mine |= (uint32_t)st_lnp_sector(s);
        }
    if (other ? data : known && (!mine || yeis))
        st_foreign = 1;
    else
        st_take(!mine);
}

/* The stock firmware's mapping in USRFLASH (fm1_flash_map.h FL_STOCKTAG; Snoop37): global settings at 0xC2000 (magic
 * A3 3A), 8 presets from 0xC3000, the end marker "usrdata\0" at 0xEAFF8. While the marker is there the stock firmware
 * loads the area as it is and never rebuilds it, so after a return to stock our songs would be its mapping. So the
 * marker's sector is erased (the stock firmware then rebuilds its factory mapping at its next start): before our first
 * erase in USRFLASH (felucca.c fl_erase4k_quiet: st_stock_touch), and at boot when the marker sits over data that is
 * not the stock mapping (st_stock_boot). An intact stock mapping stays as it is until a song or a sample is stored */
static int st_stock_tagged(void)
{
    static const uint8_t TAG[8] = {'u', 's', 'r', 'd', 'a', 't', 'a', 0};
    uint8_t t[8];
    uint32_t i;
    if (st_read(FL_STOCKTAG_OFF, t, 8))
        return 0;
    for (i = 0; i < 8u; i++)
        if (t[i] != TAG[i])
            return 0;
    return 1;
}
static int st_stock_intact(void)                /* the marker over the stock layout (none of our data there) */
{
    static const uint32_t PRESET[2] = {0xC3000u, 0xD7000u};   /* presets 0, 4 */
    uint8_t b[9];
    uint32_t k, i;
    if (!st_stock_tagged() || st_read(FL_USRF_LO, b, 2) || b[0] != 0xA3u || b[1] != 0x3Au)
        return 0;
    for (k = 0; k < 2u; k++) {
        if (st_read(PRESET[k], b, 9))
            return 0;
        for (i = 5; i < 9u; i++)
            if (b[i] & 0x80u)
                return 0;                       /* not a preset's key notes (erased, or ours) */
    }
    return 1;
}
static void st_stock_release(void)              /* erase the marker's sector (later calls: nothing to do) */
{
    if (st_stock_tagged())
        st_erase(FL_STOCKTAG_LO);
}
static void st_stock_touch(uint32_t off)        /* an erase at off: in USRFLASH, the marker first */
{
    if (off >= FL_USRF_LO && off < FL_USRF_HI)
        st_stock_release();
}
static void st_stock_boot(void)                 /* the marker over data that is not the stock mapping: released */
{
    if (st_stock_tagged() && !st_stock_intact())
        st_stock_release();
}
#else
static void st_owner_check(void) {}
static void st_stock_boot(void) {}
UI_SMALL static uint32_t st_sector(uint32_t obj, uint32_t copy)  /* flash offset of copy A (0) / B (1) */
{
    if (obj >= OBJ_UB0)                          /* (1.0) the projects' 4 sectors pairs, then SLOOP's 2 banks', then */
        obj = obj - OBJ_UB0 < 4u ? OBJ_PROJECT0 + obj - OBJ_UB0 : obj - OBJ_UB0 < 6u ? OBJ_UPRESET0 + obj - OBJ_UB0 - 4u
              : obj - OBJ_UB0 < 8u ? OBJ_PATS - 2u + obj - OBJ_UB0 - 6u : OBJ_SONG0 + 2u + obj - OBJ_UB0 - 8u;   /* (LIVEnPERF
                                                     * 1.4: the last 2 song banks'; 1.4.1: banks 2..6's, lnp_song.c) */
    if (obj == OBJ_SETTINGS)
        return 0xFC000u + copy * ST_SECTOR;
    if (obj == OBJ_AUTOSAVE)
        return copy ? 0xFE000u : 0x9F000u;
    if (obj == OBJ_FM6BANK)
        return 0xE5000u + copy * ST_SECTOR;
    if (obj == OBJ_SETLIST)
        return 0xE7000u + copy * ST_SECTOR;
    if (obj == OBJ_PATS)
        return copy ? 0xDB000u : 0xFB000u;               /* (0.9, LIVEnPERF: the pattern bank) */
    if (obj >= OBJ_SONG0)
        return 0xE9000u + (obj - OBJ_SONG0) * 2u * ST_SECTOR + copy * ST_SECTOR;   /* .. 0xFAFFF */
    if (obj >= OBJ_UPRESET0 && obj < OBJ_AUTOSAVE)
        return 0xDC000u + (obj - OBJ_UPRESET0) * 2u * ST_SECTOR + copy * ST_SECTOR;
    return 0x97000u + (obj - OBJ_PROJECT0) * 2u * ST_SECTOR + copy * ST_SECTOR;
}
#endif /* BOARD_SMK37 */
#if BOARD_SMK37
#define ST_FOREIGN (st_foreign != 0u)
#define ST_FOREIGN_AT(off) (st_foreign && (off) < FL_DATA_HI)
#else                                         /* (the FM-1: no owner, every edition's objects in the same places) */
#define ST_FOREIGN 0
#define ST_FOREIGN_AT(off) 0
#endif

#include "scratch.h"                          /* sloop-lab: the payload buffer is the main loop's shared scratch */
#define st_buf (main_scratch.st)
_Static_assert(sizeof main_scratch.st == ST_PAYLOAD_MAX, "the scratch holds a payload");

UI_SMALL static int st_head(uint32_t obj, uint32_t copy, st_hdr_t *h)   /* commit record valid: 0 */
{
    if (obj >= OBJ_COUNT || copy > 1u || (obj >= OBJ_PROJECT0 && obj < OBJ_PROJECT0 + 4u))   /* (LIVEnPERF 1.0: SLOOP's
                                                     * projects' sectors are the user presets' now: none) */
        return -1;
    if (ST_FOREIGN_AT(st_sector(obj, copy)))     /* (LIVEnPERF 2.7.2: another firmware's data: never read as ours) */
        return -1;
    if (st_read(st_sector(obj, copy), h, sizeof *h))
        return -1;
    if (h->magic != ST_MAGIC || h->type != obj || h->slot != copy || h->len > ST_PAYLOAD_MAX ||   /* (slot: the copy
                                                     * it was written to; after Felucca 1.0) */
        h->hcrc != st_crc32(h, sizeof *h - 4u))
        return -1;
    return 0;
}

UI_SMALL static int st_body(uint32_t obj, uint32_t copy, const st_hdr_t *h)   /* payload -> st_buf, CRC ok: 0 */
{
    if (st_read(st_sector(obj, copy) + ST_PAYLOAD_OFF, st_buf, h->len) || st_crc32(st_buf, h->len) != h->crc)
        return -1;
    return 0;
}

/* the current copy: the valid one with the highest seq (A on a tie), -1 when
 * neither is valid. Headers first, so only the winner's payload is read (it
 * is left in st_buf); *h gets its header. */
UI_SMALL static int st_current(uint32_t obj, st_hdr_t *h)
{
    st_hdr_t a, b;
    int va = st_head(obj, 0, &a) == 0, vb = st_head(obj, 1, &b) == 0;
    if (vb && (!va || b.seq > a.seq)) {
        if (st_body(obj, 1, &b) == 0) {
            *h = b;
            return 1;
        }
        vb = 0;
    }
    if (va && st_body(obj, 0, &a) == 0) {
        *h = a;
        return 0;
    }
    if (vb && st_body(obj, 1, &b) == 0) {
        *h = b;
        return 1;
    }
    return -1;
}

#ifdef ST_XIP_PTR                                  /* sloop-lab: the firmware (felucca.c); the host tests have no XIP */
/* the current copy's payload where it is, in the flash's plain XIP window (fm1_flash.h fl_plain_window_init; the
 * driver drops the cache lines it erases and programs, so a save is seen at once): its CRC is checked through the
 * window, nothing is copied. 0 = no valid copy, else *len = the payload's length. The copy is the one st_current
 * would take: the valid header with the highest seq, A on a tie, the other when its payload fails. */
UI_SMALL static const void *st_xip(uint32_t obj, uint32_t *len)
{
    st_hdr_t h[2];
    int v[2], i, first;
    v[0] = st_head(obj, 0, &h[0]) == 0;
    v[1] = st_head(obj, 1, &h[1]) == 0;
    first = v[1] && (!v[0] || h[1].seq > h[0].seq) ? 1 : 0;
    for (i = 0; i < 2; i++) {
        uint32_t c = (uint32_t)(first ^ i);
        const uint8_t *p = ST_XIP_PTR(st_sector(obj, c) + ST_PAYLOAD_OFF);
        if (v[c] && st_crc32(p, h[c].len) == h[c].crc) {
            *len = h[c].len;
            return p;
        }
    }
    return 0;
}
#endif

/* load object into dst (up to max bytes); returns the length, or -1 */
UI_SMALL static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    uint32_t i;
    st_hdr_t h;
    if (st_current(obj, &h) < 0)
        return -1;
    if (h.len > max)
        h.len = max;
    for (i = 0; i < h.len; i++)
        ((uint8_t *)dst)[i] = st_buf[i];
    return (int)h.len;
}

/* SLOOP 2.7: a side record in a copy's own sector, between the header (0..31) and the payload (256..): bytes
 * ST_SIDE_OFF.. carry what an older SLOOP must never see in the payload (it checks the payload's exact length:
 * the settings object's would no longer be one it reads). st_save3 programs st_side there with the payload,
 * before the header, so it is committed with its copy; an older save leaves the area erased (0xFF), and the record
 * goes with that copy. The record checks itself (project.c: a magic and a CRC): st_side_load reads the bytes. */
#define ST_SIDE_OFF 64u
#define ST_SIDE_MAX (ST_PAYLOAD_OFF - ST_SIDE_OFF)
static const void *st_side;                         /* the next save's side record (0: none), for one save */
static uint32_t st_side_len;
_Static_assert(sizeof(st_hdr_t) <= ST_SIDE_OFF, "the side record starts after the header");
/* the current copy's side bytes (n <= ST_SIDE_MAX) into dst: 0, or -1 (no valid copy) */
UI_SMALL static int st_side_load(uint32_t obj, void *dst, uint32_t n)
{
    st_hdr_t h;
    int c = st_current(obj, &h);
    if (c < 0 || n > ST_SIDE_MAX)
        return -1;
    return st_read(st_sector(obj, (uint32_t)c) + ST_SIDE_OFF, dst, n) ? -1 : 0;
}

/* an object in up to three parts, src then src2 then src3 (SLOOP 2.5: the settings and the SYN kits after them;
 * 2.6: then the MIDI LEARN map) */
UI_SMALL static int st_save3(uint32_t obj, const void *src, uint32_t len, const void *src2, uint32_t len2, const void *src3,
                    uint32_t len3)
{
    uint32_t seq, base, off;
    int cur, rc;
    st_hdr_t h;
    if (obj >= OBJ_PROJECT0 && obj < OBJ_PROJECT0 + 4u)
        return 0;                                    /* (LIVEnPERF 1.0: SLOOP's sections stay in RAM; their sectors are USER's) */
    if (obj >= OBJ_COUNT || len + len2 + len3 > ST_PAYLOAD_MAX)
        return -1;
    if (ST_FOREIGN)
        return -10;                                  /* (LIVEnPERF 2.7.2: not before the player's answer, st_owner_check) */
    cur = st_current(obj, &h);
    seq = cur < 0 ? 0u : h.seq;
    base = st_sector(obj, cur == 0 ? 1u : 0u);       /* write the other copy */
    for (off = 0; off < len; off++)
        st_buf[off] = ((const uint8_t *)src)[off];    /* the driver wants RAM sources */
    for (off = 0; off < len2; off++)
        st_buf[len + off] = ((const uint8_t *)src2)[off];
    len += len2;
    for (off = 0; off < len3; off++)
        st_buf[len + off] = ((const uint8_t *)src3)[off];
    len += len3;
    if ((rc = st_erase(base)) != 0)
        return rc;
    for (off = 0; off < len; off += 256u) {
        uint32_t n = len - off > 256u ? 256u : len - off;
        if ((rc = st_prog(base + ST_PAYLOAD_OFF + off, st_buf + off, n)) != 0)
            return rc;
    }
    if (st_side && st_side_len && st_side_len <= ST_SIDE_MAX) {   /* (2.7) the side record, before the commit */
        uint8_t sb[ST_SIDE_MAX];
        for (off = 0; off < st_side_len; off++)
            sb[off] = ((const uint8_t *)st_side)[off];      /* (RAM source) */
        if ((rc = st_prog(base + ST_SIDE_OFF, sb, st_side_len)) != 0)
            return rc;
    }
    h.magic = ST_MAGIC;
    h.type = (uint16_t)obj;
    h.slot = (uint16_t)(cur == 0 ? 1 : 0);
    h.seq = seq + 1u;
    h.len = len;
    h.crc = st_crc32(st_buf, len);
    h.rsv[0] = h.rsv[1] = 0xFFFFFFFFu;
    h.hcrc = st_crc32(&h, sizeof h - 4u);
    if ((rc = st_prog(base, &h, sizeof h)) != 0)       /* the commit record, last */
        return rc;
    {   /* read back: a write-protected or failing part must not report SAVED */
        st_hdr_t chk;
        uint32_t c = cur == 0 ? 1u : 0u;
        if (st_head(obj, c, &chk) || memcmp(&chk, &h, sizeof h) || st_body(obj, c, &chk))   /* the whole record */
            return -7;
    }
    return 0;
}
UI_SMALL static int st_save2(uint32_t obj, const void *src, uint32_t len, const void *src2, uint32_t len2)
{
    return st_save3(obj, src, len, src2, len2, 0, 0);
}
UI_SMALL static int st_save(uint32_t obj, const void *src, uint32_t len) { return st_save2(obj, src, len, 0, 0); }
