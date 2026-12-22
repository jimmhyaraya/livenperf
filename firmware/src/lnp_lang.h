/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5 (Jim 2026-12-21): a language pack, one at a time, sent by the web editor; English is the firmware's own.
 * The code keeps passing English texts around (comparisons, buffers, tests as they were): a text is translated where it
 * is drawn (gfx.c cv_text, text_w, through lnp_names) and in ui_draw.c fit(). With English chosen, or no pack, or a pack
 * that fails its checks, the cost is one test and every text is the firmware's.
 *
 * The pack (tools/lang_pack.py makes it from lang/fm1/catalog.tsv + lang/fm1/xx.tsv) is read where it lies, in the flash's plain
 * XIP window: no RAM copy. Little endian:
 *   lng_hdr_t (64 B)
 *   u32 key[ntext]    sorted: FNV-1a of the English text, spaces at its ends left out, each run of digits as one 0x01
 *   u16 at[ntext]     where its translation starts in the texts
 *   texts             each ends in 0. 0x20..0x7E: ASCII. 0x80..0xFF: a pack letter, two bytes: (b & 7F) << 7 | (next & 7F).
 *                     0x01..0x04: the English text's 1st..4th number, as it was. 0x05: what a '*' key left (a name);
 *                     0x06: the same, translated if it can be. 0x08..0x0B: KNOB 1..4 as printed on this unit.
 *                     0x10..0x1F: button b - 0x10 (panel.c B_*) as printed on this unit
 *   letters           nglyph x (cell * 2) B: 16 rows of cell (8 or 16) bits; then nglyphl x 64 B: 16 x 32, the first ones'
 *                     large shape (the others are drawn at 2x)
 * A key may end in " *": "NEXT: *" is any text that starts "NEXT: " and has no key of its own. A text with no key and two
 * spaces in it ("ROCK  EDITED": a name, what is said of it): what follows them, by its own key.
 * Names (a bank's, a preset's, a button's) are never translated: lng_nm names the text being drawn, or fit() marks it.
 * Plain C, nothing but stdint: the Linux targets include it too. */
#pragma once
#include <stdint.h>
#define LNG_MAGIC 0x474E4C4Cu                            /* "LLNG" */
#define LNG_VER 1u
#define LNG_MAX 0x8000u                                  /* the flash kept for it: 32 KiB */
#define LNG_BUF 96u
typedef struct {
    uint32_t magic;
    uint16_t ver, hdr;                                   /* 1, 64 */
    uint32_t len, crc;                                   /* the whole pack; CRC-32 of what follows the header */
    uint16_t ntext, nglyph, nglyphl, cell;
    char code[4];                                        /* "es" */
    char name[16];                                       /* its own name, as the texts are: "ESPAÑOL" */
    uint32_t o_at, o_str, o_gs, o_gl;                    /* from the pack's start (the keys: right after the header) */
    uint32_t cat;                                        /* the texts it was made for, LNG_CAT */
} lng_hdr_t;
_Static_assert(sizeof(lng_hdr_t) == 64u, "language pack header");
/* this firmware's texts: lang/fm1/catalog.tsv's keys (tools/lang_pack.py --check says the number). A pack made for others is
 * used, what it lacks in English: GLO > LANGUAGE says so */
#define LNG_CAT 0x57F8FF69u

static const uint8_t *lng_p;                             /* the pack in the flash, 0: none that passes lng_open */
static uint8_t lng_want;                                 /* chosen in GLO > LANGUAGE, kept with the set (lnp_rmt.c) */
static uint8_t lng_bad;                                  /* there is one, damaged */
static uint8_t lng_on;                                   /* its language is the one shown: lng_want and lng_p */
static const char *lng_nm;                               /* the text at this address is a name: drawn as it is */
static uint8_t lng_hit;                                  /* lnp_names' last text is a translation (pack letters in it) */
#define LNG_H ((const lng_hdr_t *)lng_p)

/* a pack that can be read without a check at every step: its CRC, its tables inside it, the keys in order, every text
 * inside the texts, which end in 0. At boot and when the editor wrote one: never while drawing */
static int lng_name_ok(const lng_hdr_t *h)               /* its name and code: letters it has, ended */
{
    uint32_t i;
    for (i = 0; i < 15u && h->name[i]; i++) {
        uint32_t c = (uint8_t)h->name[i];
        if (c >= 0x80u) {
            uint32_t d = (uint8_t)h->name[++i];
            if (d < 0x80u || ((c & 127u) << 7 | (d & 127u)) >= h->nglyph)
                return 0;
        } else if (c < 32u || c > 126u) {
            return 0;
        }
    }
    return i && !h->name[i & 15u] && h->code[0] >= 'a' && h->code[0] <= 'z' && h->code[1] >= 'a' && h->code[1] <= 'z' &&
           !h->code[2];
}
static int lng_open(const uint8_t *p, uint32_t room, uint32_t (*crc)(const void *, uint32_t))
{
    const lng_hdr_t *h = (const lng_hdr_t *)p;
    const uint32_t *key = (const uint32_t *)(p + 64);
    const uint16_t *at;
    uint32_t i, ns;
    lng_p = 0, lng_on = 0;
    lng_bad = h->magic == LNG_MAGIC;
    if (h->magic != LNG_MAGIC || h->ver != LNG_VER || h->hdr != 64u || h->len < 64u || h->len > room || !h->ntext ||
        h->ntext > 4096u || h->nglyph > 4096u || h->nglyphl > h->nglyph || (h->cell != 8u && h->cell != 16u) ||
        h->o_at != 64u + 4u * h->ntext || h->o_str != h->o_at + 2u * h->ntext || h->o_gs <= h->o_str || h->o_gs > h->len ||
        h->o_gl != h->o_gs + (uint32_t)h->nglyph * h->cell * 2u || h->len != h->o_gl + 64u * h->nglyphl ||
        crc(p + 64, h->len - 64u) != h->crc || !lng_name_ok(h))
        return 0;
    at = (const uint16_t *)(p + h->o_at);
    ns = h->o_gs - h->o_str;
    if (p[h->o_gs - 1u])
        return 0;
    for (i = 0; i < h->ntext; i++)
        if (at[i] >= ns || (i && key[i] <= key[i - 1u]))
            return 0;
    lng_p = p, lng_bad = 0, lng_on = lng_want;
    return 1;
}

#define LNG_STEP(h, c) (((h) ^ (uint32_t)(c)) * 16777619u)
static int32_t lng_find(uint32_t k)
{
    const uint32_t *key = (const uint32_t *)(lng_p + 64);
    uint32_t lo = 0, hi = LNG_H->ntext;
    while (lo < hi) {
        uint32_t m = (lo + hi) >> 1;
        if (key[m] < k)
            lo = m + 1u;
        else
            hi = m;
    }
    return lo < LNG_H->ntext && key[lo] == k ? (int32_t)lo : -1;
}
/* the entry of an English text, -1: none. rest: where a '*' key's name starts, else 0 */
static int32_t lng_id(const char *s, const char **rest)
{
    uint32_t h = 2166136261u, n = 0, sp = 0, sh[6], al = 0;
    const char *e, *sa[6];
    int32_t i;
    *rest = 0;
    while (*s == ' ')
        s++;
    for (e = s; *e; e++)
        n = *e != ' ' ? (uint32_t)(e - s) + 1u : n;      /* (the spaces at its end left out) */
    for (e = s + n; s < e;) {
        uint32_t c = (uint8_t)*s++;
        if (c >= '0' && c <= '9') {
            while (s < e && *s >= '0' && *s <= '9')
                s++;
            c = 1u;
        } else if (c >= 'A') {
            al = 1;
        }
        h = LNG_STEP(h, c);
        if (c == ' ' && sp < 6u)
            sh[sp] = LNG_STEP(h, '*'), sa[sp++] = s;
    }
    if (!al)                                             /* (a number, a sign: never) */
        return -1;
    i = lng_find(h);
    while (i < 0 && sp) {                                /* the longest "... *" */
        i = lng_find(sh[--sp]);
        if (i >= 0)
            *rest = sa[sp];
    }
    return i;
}
static const char *lng_2sp(const char *s)                 /* after its last two spaces together, 0: none */
{
    const char *r = 0;
    for (; s[0]; s++)
        if (s[0] == ' ' && s[1] == ' ' && s[2] > ' ')
            r = s + 2;
    return r;
}
static const char *lng_bname(uint32_t b);                /* button b as printed on this unit */
static const char *lng_kname(uint32_t k);                /* KNOB k + 1, the same */
static char *lng_put(char *o, const char *e, const char *s)
{
    while (*s && o < e)
        *o++ = *s++;
    return o;
}
/* s's translation, s itself when there is none. Straight from the flash unless it holds a number, a name or a button */
static const char *lng_tr(const char *s)
{
    static char buf[2][LNG_BUF];
    static uint8_t r;
    const char *rest = 0, *t, *q = s, *w2 = 0;
    char *o, *e;
    int32_t i;
    lng_hit = 0;
    if ((uint8_t)s[0] == 2u) {                           /* fit()'s: an entry by its number */
        i = (int32_t)(((uint32_t)(uint8_t)s[1] & 127u) << 7 | ((uint32_t)(uint8_t)s[2] & 127u));
        s = q = "";
        if (i >= LNG_H->ntext)
            return s;
    } else if ((i = lng_id(s, &rest)) < 0) {
        if (!(w2 = lng_2sp(s)) || w2 == s + 2 || (i = lng_id(w2, &rest)) < 0)
            return s;
    }
    lng_hit = 1;
    t = (const char *)lng_p + LNG_H->o_str + ((const uint16_t *)(lng_p + LNG_H->o_at))[i];
    for (o = (char *)t; (uint8_t)*o >= 0x20u; o++)
        ;
    if (!*o && s[0] != ' ' && !w2) {
        for (q = s; *q; q++)
            ;
        if (q == s || q[-1] != ' ')
            return t;
        q = s;
    }
    r ^= 1u;
    o = buf[r], e = o + LNG_BUF - 1u;
    for (; (w2 ? q < w2 : *q == ' ') && o < e; q++)      /* its spaces, or the name before, as they were */
        *o++ = *q;
    if (w2)
        s = w2;
    for (; *t && o < e; t++) {
        uint32_t c = (uint8_t)*t;
        if (c >= 0x80u) {                                /* (two bytes, never one alone) */
            if (o + 1 >= e || !t[1])
                break;
            *o++ = *t++, *o++ = *t;
        } else if (c >= 0x20u) {
            *o++ = (char)c;
        } else if (c <= 4u) {                            /* the c-th run of digits */
            const char *d = s;
            for (;; d++) {
                while (*d && (*d < '0' || *d > '9'))
                    d++;
                if (!*d || !--c)
                    break;
                while (d[1] >= '0' && d[1] <= '9')
                    d++;
            }
            while (*d >= '0' && *d <= '9' && o < e)
                *o++ = *d++;
        } else if ((c == 5u || c == 6u) && rest) {
            const char *no, *w = rest;
            if (c == 6u && (i = lng_id(rest, &no)) >= 0 && !no) {
                w = (const char *)lng_p + LNG_H->o_str + ((const uint16_t *)(lng_p + LNG_H->o_at))[i];
                for (q = w; (uint8_t)*q >= 0x20u; q++)
                    ;
                w = *q ? rest : w;                       /* (one that asks for something itself: as it is) */
            }
            o = lng_put(o, e, w);
        } else if (c >= 8u && c < 12u) {
            o = lng_put(o, e, lng_kname(c - 8u));
        } else if (c >= 0x10u) {
            o = lng_put(o, e, lng_bname(c - 0x10u));
        }
    }
    if (!rest) {
        for (q = s; *q; q++)
            ;
        for (; q > s && q[-1] == ' ' && o < e; q--)
            *o++ = ' ';
    }
    *o = 0;
    return buf[r];
}
/* the letter at *s (a byte >= 0x80 in a translation), *s moved to its last byte: its bitmap, high bit first, rows of
 * *w bits; *sh 1: to be drawn at 2x. lg: for the large font */
static const uint8_t *lng_glyph(const char **s, int lg, uint32_t *w, uint32_t *sh)
{
    const lng_hdr_t *h = LNG_H;
    uint32_t g = ((uint32_t)(uint8_t)(*s)[0] & 127u) << 7 | ((uint32_t)(uint8_t)(*s)[1] & 127u);
    if ((*s)[1])
        ++*s;
    if (g >= h->nglyph)
        return 0;
    if (lg && g < h->nglyphl) {
        *w = 16, *sh = 0;
        return lng_p + h->o_gl + 64u * g;
    }
    *w = lg ? h->cell * 2u : h->cell, *sh = lg ? 1u : 0u;
    return lng_p + h->o_gs + g * h->cell * 2u;
}
/* s has a translation (the SMK-37's button names are then the translation's: lnp_ui.c lnp_on_say, lnp_bw) */
static int lng_has(const char *s)
{
    const char *rest;
    return lng_on && lng_id(s, &rest) >= 0;
}
/* for a buffer too short for a translation (ui_draw.c fit): d (4 bytes) names s's entry; lng_tr draws it. 0: none, or
 * one that needs s itself (a number, a name) */
static int lng_ref(char *d, const char *s)
{
    const char *rest, *t;
    int32_t i = lng_on && s != lng_nm ? lng_id(s, &rest) : -1;
    if (i < 0 || rest)
        return 0;
    for (t = (const char *)lng_p + LNG_H->o_str + ((const uint16_t *)(lng_p + LNG_H->o_at))[i]; *t; t++)
        if ((uint8_t)*t < 8u)
            return 0;
    d[0] = 2, d[1] = (char)(0x80u | (uint32_t)i >> 7), d[2] = (char)(0x80u | ((uint32_t)i & 127u)), d[3] = 0;
    return 1;
}
