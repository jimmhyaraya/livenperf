/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5: the web editor writes the language pack (lnp_lang.h; tools/lang_pack.py makes it). ED_LANG = 102, its
 * first byte what to do, first in the reply too:
 *   0 INFO   -> state (0 none, 1 good, 2 damaged), chosen (0 / 1), room in KiB, LNG_CAT (5 x 7 bit), then with a good one:
 *            its code (text), its length (3 x 7), its CRC (5 x 7), the LNG_CAT it was made for (5 x 7)
 *   1 BEGIN  -> rc: the one there is gone (its first sector erased), English shown
 *   2 WRITE  off (3 x 7), pack7 data (256 B, the last less) -> off, rc: the bytes from 256 on, in order; a sector is
 *            erased when a write reaches its start
 *   3 END    pack7 the first 256 B -> rc: the CRC of what the flash has now, then these written: only then is there a
 *            pack, so a cable out or a power cut before leaves English, never half a language. It is chosen
 *   4 ERASE  -> rc: none
 * rc: 0 done, 1 not a request, 2 the erase failed, 3 playing (each erase stops the sound ~50 ms), 4 the write failed, 5 no
 * BEGIN, or not in order, 6 SHOW, 7 the CRC, 8 not a pack this firmware reads. After 3..8 in a WRITE: BEGIN again. */
#define ED_LANG 102u
static uint32_t ed_lng_at, ed_lng_crc;                   /* the next WRITE's place (0: no BEGIN), the CRC of its bytes so far */
UI_SMALL static void ed_n7(uint32_t v, uint32_t n)
{
    for (; n--; v >>= 7)
        ed_b(v);
}
UI_SMALL static void ed_lng_inval(uint32_t off, uint32_t n)
{
    fm1_irq_off();
    fl_inval(LNG_OFF + off, n);
    fm1_irq_on();
}
UI_SMALL static uint32_t ed_lng_erase(uint32_t off)
{
    uint32_t took, rc = fl_erase4k_quiet(LNG_OFF + off, &took) ? 2u : 0u;
    fm1_wdt_feed();
    ed_lng_inval(off, 0x1000u);
    return rc;
}
UI_SMALL static uint32_t ed_lng_none(void)               /* the screen reads the pack where it lies: first off, then erased */
{
    lng_p = 0, lng_bad = 0, lng_on = 0, ui.force = 1;
    ed_lng_at = 0;
    return ed_lng_erase(0);
}
UI_SMALL static uint32_t ed_lng_write(const uint8_t *a, uint32_t na, uint32_t off)
{
    uint32_t len = ed_unpack7(a, na, ed_smp_buf, 256u), rc = 0;
    uint32_t at = ed_lng_at;
    ed_lng_at = 0;                                       /* (until this one is in) */
    if (!at || off != at)
        return 5;
    if (!len || off + len > LNG_MAX)
        return 1;
    if (!(off & 0xFFFu) && (rc = ed_lng_erase(off)) != 0)
        return rc;
    if (fl_write(LNG_OFF + off, ed_smp_buf, len))
        return 4;
    ed_lng_inval(off, len);
    ed_lng_at = off + len;                               /* (less than 256: the last, no other follows) */
    return 0;
}
UI_SMALL static uint32_t ed_lng_end(const uint8_t *a, uint32_t na)
{
    const lng_hdr_t *h = (const lng_hdr_t *)ed_smp_buf;
    uint32_t at = ed_lng_at;
    char m[24] = "LANGUAGE LOADED: ";
    if (!at)
        return 5;
    ed_lng_at = 0;
    if (ed_unpack7(a, na, ed_smp_buf, 256u) != 256u)
        return 1;
    if (h->magic != LNG_MAGIC || h->ver != LNG_VER || h->len != at)
        return 8;
    if (~ed_crc_on(ed_crc_on(0xFFFFFFFFu, ed_smp_buf + 64, 192u), LNG_XIP() + 256u, at - 256u) != h->crc)
        return 7;
    if (fl_write(LNG_OFF, ed_smp_buf, 256u))
        return 4;
    ed_lng_inval(0, 256u);
    if (!lng_open(LNG_XIP(), LNG_MAX, st_crc32))
        return 8;
    lng_want = lng_on = 1, ui.force = 1;
    lnp_set_touch();
    lnp_lang_code(m + 17);
    ui_message(m);
    return 0;
}
UI_SMALL static int ed_lang_handle(uint32_t cmd, const uint8_t *a, uint32_t na)   /* 1: the reply is built */
{
    uint32_t op, off, rc;
    if (!LNP_LNGP || cmd != ED_LANG || !na || a[0] > 4u || !flash_ok)
        return 0;
    op = a[0];
    ed_b(op);
    if (!op) {
        ed_b(lng_p ? 1u : lng_bad ? 2u : 0u);
        ed_b(lng_on);
        ed_b(LNG_MAX / 1024u);
        ed_n7(LNG_CAT, 5);
        if (lng_p) {
            ed_str(LNG_H->code, 3);
            ed_n7(LNG_H->len, 3), ed_n7(LNG_H->crc, 5), ed_n7(LNG_H->cat, 5);
        }
        return 1;
    }
    rc = lnp_flash_rc();                                 /* (3 playing, 6 SHOW: at every step, as the samples) */
    if (op == 2u) {
        off = na >= 4u ? (uint32_t)a[1] | (uint32_t)a[2] << 7 | (uint32_t)a[3] << 14 : 0u;
        ed_n7(off, 3);
        if (rc)
            ed_lng_at = 0;
        else
            rc = na > 5u && off >= 256u && !(off & 0xFFu) ? ed_lng_write(a + 4, na - 4u, off) : 1u;
    } else if (rc) {
        ed_lng_at = 0;
    } else if (op == 3u) {
        rc = ed_lng_end(a + 1, na - 1u);
    } else {
        rc = ed_lng_none();
        if (!rc && op == 1u)
            ed_lng_at = 256u;
    }
    ed_b(rc);
    return 1;
}
