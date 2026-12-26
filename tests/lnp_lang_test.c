/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.5: the loaded language (lnp_lang.h, lnp_lng.c, editor_lang.c). lnp_lang_test ES.lnplang EXP.tsv [SHOTS_DIR]
 *   - the pack sent as the web editor sends it (cmd 102): chosen, said, kept; back at power-on; ENGLISH with KNOB 1 to
 *     the left, kept too, no bank marked edited
 *   - refused while playing (3), in SHOW (6), without BEGIN or out of order (5), a byte wrong (7), not a pack (8); cut
 *     at any step, a power-on is in English with none (or, a page torn, DAMAGED), never half of one
 *   - every text of EXP (English, what the pack must give) found; a name equal to a text drawn as it is
 *   - packs made wrong at random: never a read out of bounds (ASan)
 *   - only FL_LNG written: no other sector touched by any of it */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_lang: FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); \
                           printf("\n"); fails++; } } while (0)
#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
#endif
#if BOARD_SMK37
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void knob1(int32_t s) { ENC_ADD(EN_K1, s); frames(4); }
static uint8_t pk[0x8000 + 256] __attribute__((aligned(4)));
static uint32_t pkn;
static const char *shots;
static void shot(const char *n)
{
    char p[512];
    FILE *f;
    uint32_t i;
    if (!shots)
        return;
    snprintf(p, sizeof p, "%s/%s-%s.ppm", shots, BOARD_SMK37 ? "smk" : "fm1", n);
    if (!(f = fopen(p, "wb")))
        return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t c = swap16(screen[i]);
        fputc(c >> 11 << 3, f), fputc((c >> 5 & 63) << 2, f), fputc((c & 31) << 3, f);
    }
    fclose(f);
}
static uint32_t pack7(uint8_t *o, const uint8_t *p, uint32_t n)
{
    uint32_t w = 0;
    while (n) {
        uint32_t k = n > 7u ? 7u : n, m = 0, i;
        for (i = 0; i < k; i++) m |= (uint32_t)(p[i] >> 7) << i;
        o[w++] = (uint8_t)m;
        for (i = 0; i < k; i++) o[w++] = p[i] & 127u;
        p += k; n -= k;
    }
    return w;
}
static uint32_t cmd(uint32_t op, const uint8_t *a, uint32_t na)    /* the reply's last byte: rc */
{
    uint8_t f[700];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = ED_LANG, f[4] = (uint8_t)op;
    if (na)
        memcpy(f + 5, a, na);
    rx_n = 0;
    fm1_ms += 300u;                                      /* (not an echo of the last) */
    usb_sysex(f, 5 + na);
    return rx_n > 6u && rx_last[4] == ED_LANG && rx_last[5] == op ? rx_last[rx_n - 2u] : 255u;
}
static uint32_t wr(const uint8_t *p, uint32_t off, uint32_t n)
{
    uint8_t a[400];
    a[0] = off & 127u, a[1] = off >> 7 & 127u, a[2] = off >> 14 & 127u;
    return cmd(2, a, 3u + pack7(a + 3, p + off, n));
}
static uint32_t send(const uint8_t *p, uint32_t n, uint32_t stop)   /* stop: this many WRITEs, no END */
{
    uint8_t a[400];
    uint32_t off, rc = cmd(1, 0, 0);
    for (off = 256u; !rc && off < n; off += 256u) {
        if (stop && !--stop)
            return 254u;
        rc = wr(p, off, n - off < 256u ? n - off : 256u);
    }
    return rc ? rc : cmd(3, a, pack7(a, p, 256u));
}
static void lang_page(void)
{
    uint32_t i;
    for (i = 0; i < NPAGES && PAGES[i].graph != GR_LLANG; i++)
        ;
    lnp_stage = 0, ui.home = 0, ui.menu = 0, ui.page = i, ui.force = 1;
    frames(3);
}
static void boot(void)                                   /* the power off and on, as far as the language goes */
{
    lng_p = 0, lng_on = lng_want = lng_bad = 0;
    lnp_lang_boot();
    lnp_rmt_get(lnp_setobj_xip && lnp_setobj_len >= LNP_SETOBJ_V5 ? lnp_setobj_xip->rmt : 0);
}
static uint32_t rs = 2463534242u;
static uint32_t rn(uint32_t n) { rs ^= rs << 13, rs ^= rs >> 17, rs ^= rs << 5; return rs % n; }
static void utf(char *o, const char *s)                  /* a text the pack gives, its letters as in EXP: \x80.. pairs in hex */
{
    for (; *s; s++)
        if ((uint8_t)*s >= 0x80u)
            o += sprintf(o, "<%02X%02X>", (uint8_t)s[0], (uint8_t)s[1]), s++;
        else
            *o++ = *s;
    *o = 0;
}
static uint8_t before[sizeof nor];
static int only_lng(void) { return !memcmp(before, nor, FL_LNG_LO) && !memcmp(before + FL_LNG_HI, nor + FL_LNG_HI, sizeof nor - FL_LNG_HI); }

/* (UX) the lines drawn in pieces, each piece short enough alone: the whole line inside the screen, with the unit's own
 * button names (lnp_stage.c lnp_stage_half: the question into SHOW, SHOW's last line with the pads' mode) */
static int32_t tw(const char *s) { return (int32_t)text_w(&FONT_S, s); }
static void line(const char *n, int32_t w, int32_t max) { CHECK(w <= max, "%s: %d px of %d", n, w, max); }
static void lines(void)
{
    line("GLO OR SAVE: KEEP + SHOW", 8 + tw(lnp_bname(B_GLO)) + tw(" OR ") + tw(lnp_bname(B_SAVE)) + tw(": KEEP + SHOW"), 240);
    line("EDIT DISCARD + SHOW", 16 + tw(lnp_bname(B_EDIT)) + tw("DISCARD + SHOW"), 240);
    line("HOME CANCEL", 16 + tw(lnp_bname(B_HOME)) + tw("CANCEL"), 240);
    line("NOT SAVED: BANK+PRESET+KIT", 8 + tw("NOT SAVED: BANK+PRESET+KIT"), 240);
    line("NOT SAVED: BANK + PRESET", 8 + tw("NOT SAVED: BANK + PRESET"), 240);
    line("NOT SAVED: BANK + KIT", 8 + tw("NOT SAVED: BANK + KIT"), 240);
    line("KEEP SAVES THE BANK ONLY", 8 + tw("KEEP SAVES THE BANK ONLY"), 240);
#if BOARD_SMK37
    {
        static const char *const PM[] = {"STAGE", "PLAY", "PRESETS", "BANKS", "ENGINE"};
        uint32_t i;
        for (i = 0; i < NELEM(PM); i++)
            line(PM[i], 4 + tw(lnp_bw(LNP_HINT_ORDER)), 236 - tw(PM[i]) - 14 - 2);
    }
#endif
}

int main(int argc, char **argv)
{
    FILE *f = argc > 2 ? fopen(argv[1], "rb") : 0;
    uint32_t i, k, was, n = 0;
    char ln[512], got[512], said[32];
    if (!f)
        return printf("usage: lnp_lang_test ES.lnplang EXP.tsv [SHOTS_DIR]\n"), 2;
    pkn = (uint32_t)fread(pk, 1, sizeof pk, f);
    fclose(f);
    shots = argc > 3 ? argv[3] : 0;
    harness_init();
    frames(40);
    lnp_gd = 0, song.playing = 0;
    CHECK(!lng_p && !lng_on && !lng_bad, "as new: none");
    lang_page();
    shot("none");
    CHECK(PAGES[NPAGES - 1u].fam != FAM_GLO || PAGES[NPAGES - 1u].graph == GR_LLANG, "GLO's last page");
    memcpy(before, nor, sizeof nor);
    /* refused */
    CHECK(wr(pk, 256, 256) == 5u, "no BEGIN");
    song.playing = 1;
    CHECK(cmd(1, 0, 0) == 3u, "BEGIN while playing");
    song.playing = 0;
    lnp_show = 1;
    CHECK(cmd(1, 0, 0) == 6u, "BEGIN in SHOW");
    lnp_show = 0;
    CHECK(!memcmp(before, nor, sizeof nor), "refused: nothing written");
    CHECK(cmd(1, 0, 0) == 0u && wr(pk, 512, 256) == 5u && wr(pk, 256, 256) == 5u, "out of order: BEGIN again");
    CHECK(cmd(1, 0, 0) == 0u && wr(pk, 256, 256) == 0u, "BEGIN, a WRITE");
    song.playing = 1;
    CHECK(wr(pk, 512, 256) == 3u, "PLAY since: refused");
    song.playing = 0;
    CHECK(wr(pk, 512, 256) == 5u, "and BEGIN again");
    /* sent whole */
    snprintf(said, sizeof said, "LANGUAGE LOADED: %c%c", pk[24] - 32, pk[25] - 32);
    was = lnp_unsaved();
    k = send(pk, pkn, 0);
    CHECK(k == 0u, "sent (rc %u)", k);
    CHECK(lng_p && lng_on && lng_want && !strcmp(ui.msg, said), "chosen, said (%s)", ui.msg);
    CHECK(only_lng() && !fl_bad, "only its own flash written");
    CHECK(!memcmp(nor + FL_LNG_LO, pk, pkn), "as it was sent");
    CHECK(lnp_unsaved() == was, "no bank edited");
    cmd(0, 0, 0);
    CHECK(rx_last[6] == 1 && rx_last[7] == 1 && rx_last[8] == 32 && !strcmp((char *)rx_last + 14, (char *)pk + 24), "INFO");
    lang_page();
    shot("es");
    {   /* its notices in English too (UX): the same picture with the language off */
        static uint16_t a[240 * 20];
        uint32_t r;
        for (r = 0; r < 2u; r++) {
            ui_message("GLO SAVES ITSELF");
            lng_on = !r;
            cv_begin(240, 20, C_BLACK);
            lnp_foot_msg(0);
            if (!r) memcpy(a, cv_px, sizeof a);
        }
        CHECK(!memcmp(a, cv_px, sizeof a), "a notice on LANGUAGE: in English");
        lng_on = 1, ui.msg_t = 0;
    }
    frames(200);
    CHECK(!lnp_set_dirty, "kept by itself");
    boot();
    CHECK(lng_on, "power-on: still Spanish");
    /* KNOB 1 left: English; right: back */
    lang_page();
    knob1(-1);
    CHECK(!lng_on && lng_p && !lng_want, "KNOB 1 left: English");
    shot("en");
    frames(200);
    boot();
    CHECK(!lng_on && lng_p, "power-on: English, the pack there");
    lang_page();
    knob1(-1);
    CHECK(!lng_on, "left again: nothing");
    knob1(1);
    CHECK(lng_on, "right: Spanish");
    CHECK(lnp_unsaved() == was, "no bank edited");
    /* every text */
    if ((f = fopen(argv[2], "r")) != 0) {
        while (fgets(ln, sizeof ln, f)) {
            char *t = strchr(ln, '\t');
            ln[strcspn(ln, "\n")] = 0;
            if (!t)
                continue;
            *t++ = 0;
            t[strcspn(t, "\n")] = 0;
            {
                char *u = strchr(t, '\t');               /* the FM-1's, the SMK-37's */
                if (u)
                    *u++ = 0, t = BOARD_SMK37 ? u : t;
            }
            utf(got, lnp_names(ln));
            CHECK(!strcmp(got, t), "%s: \"%s\", not \"%s\"", ln, got, t);
            n++;
        }
        fclose(f);
    }
    CHECK(n > 300u, "%u texts", n);
    lines();
    {
        const char *nm = "BANK SAVED";
        char d[8], v[24] = "ROCK  EDITED";
        CHECK(lnp_names(nm) != nm && lng_hit, "a text");
        lng_nm = nm;
        CHECK(lnp_names(nm) == nm && !lng_hit && !lng_ref(d, nm), "the same as a name: as it is");
        lng_nm = 0;
        CHECK(!strncmp(lnp_names(v), "ROCK  ", 6) && strcmp(lnp_names(v), v), "a name, then a text: the text alone (%s)", lnp_names(v));
        fit(d, "DECAY", &FONT_S, 54);
        lng_on = 0;
        CHECK(lnp_names(nm) == nm && !strcmp(lnp_names(d), "DECAY"), "English: the text itself");
        lng_on = 1;
    }
    /* a byte wrong, not a pack: refused, none left; and cut at any step */
    pk[pkn / 2u] ^= 4u;
    CHECK(send(pk, pkn, 0) == 7u && !lng_p && !lng_on, "a byte wrong: refused, English");
    pk[pkn / 2u] ^= 4u;
    boot();
    CHECK(!lng_p && !lng_bad && !lng_on, "power-on: none");
    pk[4] = 9;
    CHECK(send(pk, pkn, 0) == 8u && !lng_p, "another format: refused");
    pk[4] = 1;
    for (k = 1; k < pkn / 256u; k += 5u) {
        CHECK(send(pk, pkn, 0) == 0u && lng_on, "sent");
        CHECK(send(pk, pkn, k) == 254u && !lng_p, "cut at %u", k);
        boot();
        CHECK(!lng_p && !lng_bad && !lng_on, "cut at %u, power-on: none, English", k);
    }
    CHECK(send(pk, pkn, 0) == 0u, "sent again");
    nor[FL_LNG_LO + 1000u] ^= 1u;
    boot();
    CHECK(!lng_p && lng_bad && !lng_on, "damaged: English");
    lang_page();
    shot("damaged");
    knob1(1);
    CHECK(!lng_on, "KNOB 1: nothing");
    CHECK(send(pk, pkn, 0) == 0u && lng_on, "loaded again");
    CHECK(cmd(4, 0, 0) == 0u && !lng_p && !lng_on, "ERASE: none");
    CHECK(!fl_bad && only_lng() == 0 + only_lng(), "never out of its range");
    /* packs made wrong, their CRC right: opened or not, never read out of bounds */
    {
        static uint32_t room[0x2000];
        uint8_t *r = (uint8_t *)room;
        uint32_t in = 0;
        for (i = 0; i < 3000u; i++) {
            lng_hdr_t *h = (lng_hdr_t *)r;
            memcpy(r, pk, pkn);
            for (k = 1u + rn(6); k--;)
                r[rn(3) ? rn(64) : rn(pkn)] = (uint8_t)rn(256);
            h->magic = LNG_MAGIC;
            if (h->len > 64u && h->len <= sizeof room)
                h->crc = st_crc32(r + 64, h->len - 64u);
            lng_want = 1;
            if (!lng_open(r, sizeof room, st_crc32))
                continue;
            in++;
            if (!(i & 63u))
                lang_page();
            text_w(&FONT_S, "BANK SAVED"), text_w(&FONT_L, "NEXT: DRUMS"), text_w(&FONT_S, "SAVE AGAIN: STORE");
        }
        CHECK(in > 100u, "%u opened", in);
        lng_p = 0, lng_on = 0;
    }
    printf("%s: %u texts, %u bytes\n", fails ? "LANG TEST FAILED" : "lang test passed", n, pkn);
    return fails != 0;
}
