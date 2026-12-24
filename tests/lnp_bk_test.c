/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF's objects in the editor's backup (firmware/src/lnp_bk.c), through usb.c's SysEx as the web editor sends:
 *   - INFO ends with LIVEnPERF's bytes (its contract 1, LNP_VER, the setlist object's 3, 0.6: the board 0, 2.1: the
 *     version, X * 10 + Y; 2.2: a development build's 100 + X * 10 + Y, lnp_ver.h)
 *   - BK_LIST names 40 (the setlist object) and 41..47 (the song banks; 1.4: 4 songs a bank), their CRCs those of what is stored, and
 *     saves what waits first (stopped, out of Show only)
 *   - BK_GET reads them as stored; BK_PUT of what was read is taken back (rc 0)
 *   - a bank and a setlist changed and sent: stored, read again, the song loaded again from them
 *   - what is not valid is refused (rc 2) and nothing changes; while playing rc 3; a begin for 70: rc 5; 51 the pattern bank (0.9);
 *     52.. USER's banks (1.0)
 *   - the unit's own use of the staging buffer: the unsaved check leaves an object being sent alone, a save cuts the
 *     transfer off (rc 5); in Show nothing is written (rc 6, at the begin), the samples neither (Auditor B0, B1, B2)
 *   - a song made in the editor with empty sounds: its tracks keep the sounds they have, what is changed on them
 *     is marked unsaved and saved into those sounds (QA D2)
 *   - STATS (lnp_stats.c) reads the counters, STATS_CLR puts the counts of trouble back to 0; nothing written */
#define LNP_PARTS_KEEP 1                      /* (1.1: the parts gone from the unit; their code tested) */
#include "editor_host.c"
#include "lnp_ver.h"                                     /* (2.2: the development version, checked below) */

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_bk: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void ed(uint32_t cmd, const uint8_t *a, uint32_t na)
{
    uint8_t f[700];
    f[0] = ED_HDR0; f[1] = ED_HDR1; f[2] = ED_HDR2; f[3] = (uint8_t)cmd;
    if (na)
        memcpy(f + 4, a, na);
    usb_sysex(f, 4 + na);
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
static uint32_t r35(const uint8_t *a) { uint32_t v = 0, i; for (i = 0; i < 5; i++) v |= (uint32_t)a[i] << (7 * i); return v; }
static uint32_t w35(uint8_t *a, uint32_t v) { uint32_t i; for (i = 0; i < 5; i++) a[i] = (v >> (7 * i)) & 127u; return 5; }

static uint32_t list_len[128], list_crc[128];
static uint8_t list_has[128];
static int bk_list(void)
{
    uint32_t i, n, p = 7;
    ed(ED_BK_LIST, 0, 0);
    memset(list_has, 0, sizeof list_has);
    if (rx_n < 8 || rx_last[4] != ED_BK_LIST || rx_last[5])
        return -1;
    n = rx_last[6];
    for (i = 0; i < n && p + 11 <= rx_n; i++, p += 11) {
        uint32_t id = rx_last[p];
        list_has[id] = 1, list_len[id] = r35(rx_last + p + 1), list_crc[id] = r35(rx_last + p + 6);
    }
    return (int)n;
}
static uint32_t bk_get(uint32_t id, uint8_t *out, uint32_t len)   /* the bytes read (len when all went well) */
{
    uint32_t off, got = 0;
    for (off = 0; off < len; off += 256) {
        uint8_t a[8];
        uint32_t c = len - off > 256 ? 256 : len - off;
        a[0] = (uint8_t)id; w35(a + 1, off); a[6] = c & 127u; a[7] = (uint8_t)(c >> 7);
        ed(ED_BK_GET, a, 8);
        if (rx_n < 16 || rx_last[6])
            return got;
        got += ed_unpack7(rx_last + 14, rx_n - 15, out + off, c);
    }
    return got;
}
static void (*between)(void);                           /* what the unit does between two blocks of a PUT (0: nothing) */
static uint32_t bk_put(uint32_t id, const uint8_t *p, uint32_t len)   /* the commit's rc (or the step's that failed) */
{
    uint8_t a[700];
    uint32_t n = 0, pos;
    a[n++] = 0; a[n++] = (uint8_t)id; n += w35(a + n, len); n += w35(a + n, st_crc32(p, len));
    ed(ED_BK_PUT, a, n);
    if (rx_n < 9 || rx_last[7])
        return rx_n < 9 ? 99u : rx_last[7];
    for (pos = 0; pos < len; pos += 256) {
        uint32_t c = len - pos > 256 ? 256 : len - pos;
        n = 0; a[n++] = 1; a[n++] = (uint8_t)id; n += w35(a + n, pos);
        n += pack7(a + n, p + pos, c);
        if (between)
            between();
        ed(ED_BK_PUT, a, n);
        if (rx_n < 9 || rx_last[7])
            return rx_n < 9 ? 98u : rx_last[7];
    }
    a[0] = 2; a[1] = (uint8_t)id;
    ed(ED_BK_PUT, a, 2);
    return rx_n < 9 ? 97u : rx_last[7];
}

static void ui_400ms(void) { fm1_ms += 400; frames(2); }   /* the header's unsaved check (every 300 ms) runs */
static uint32_t saves_left;
static void a_save(void)                                 /* a part changed on the unit, saved by itself 1.5 s later */
{
    if (saves_left && !--saves_left) {
        lnp_set_touch();
        fm1_ms += 1600;
        frames(2);
    }
}
static lnp_setobj_t so, so2;
static lnp_csong_t bank[LNP_PER_BANK], bank2[LNP_PER_BANK];

int main(void)
{
    uint32_t i, w, crc;
    harness_init();
    lnp_parts_on = 1;                                  /* (0.7: the parts hidden by default; these test them) */
    frames(5);
    song.playing = 0;

    /* songs 1, 2 and 5 stored (banks 1 and 2: 1.4, 4 a bank), the set: 2, 1, 5; song 1 with a second part */
    song.g[G_BPM] = 100;
    CHECK(lnp_put(0, 1) == 0 && lnp_put(1, 1) == 0 && lnp_put(4, 1) == 0, "songs stored");
    lnp_set.n = 3, lnp_set.slot[0] = 1, lnp_set.slot[1] = 0, lnp_set.slot[2] = 4;
    lnp_load_now(0);
    lnp_scn[1] = lnp_scn[0];
    memcpy(lnp_scn[1].name, "VERSE", 5);
    lnp_set_touch();
    frames(2);

    /* INFO */
    ed(ED_INFO, 0, 0);
    CHECK(rx_n > 9 && rx_last[rx_n - 1] == 0xF7 && rx_last[rx_n - 6] == 2u && rx_last[rx_n - 5] == LNP_VER5 &&
              rx_last[rx_n - 4] == 3u && rx_last[rx_n - 3] == 0u && rx_last[rx_n - 2] == LNP_REL && rx_last[rx_n - 7] == ED_PROTO,
          "INFO: SLOOP's protocol byte, then 2 (2.0), LNP_VER5, 3, the board (0: the FM-1), the version (2.1; %u)",
          rx_last[rx_n - 2]);
    /* (2.2, Auditor L6 of 2.1; after 2.7) no --release: a development build says its X * 10 + Y as the release will
     * (100 + that until 2.7: 2.8 does not fit the byte), and "-DEV" on the screen */
    CHECK(LNP_DEV_REL == LNP_DEV_X * 10u + LNP_DEV_Y && LNP_DEV_REL >= 28u && LNP_DEV_REL < 100u &&
          (!strstr(lnp_version(), "-DEV") || (LNP_REL == LNP_DEV_REL && !strcmp(lnp_version() + 1, LNP_DEV_VERSION))),
          "INFO: a development build says %u, the screen %s (want v%s)", LNP_REL, lnp_version(), LNP_DEV_VERSION);
    CHECK(LNP_DEV_VERSION[0] == '0' + LNP_DEV_X && LNP_DEV_VERSION[1] == '.' && LNP_DEV_VERSION[2] == '0' + LNP_DEV_Y &&
          !strcmp(LNP_DEV_VERSION + 3, "-DEV"), "lnp_ver.h: %s is X.Y-DEV, X %u, Y %u", LNP_DEV_VERSION, LNP_DEV_X,
          LNP_DEV_Y);

    /* LIST in Show: nothing saved (the set waits) */
    lnp_show = 1;
    w = fl_erases + fl_progs;
    CHECK(bk_list() > 0 && list_has[40] && fl_erases + fl_progs == w && lnp_set_dirty, "LIST in Show: nothing written");
    lnp_show = 0;
    /* LIST: the set saved first, then 40..49 as stored */
    CHECK(bk_list() == 24 + (int)UP_NBANK && lnp_set_dirty == 0, "LIST: SLOOP 14 (no MIDI LEARN, no theme) + 40, 41, 42, 50, 51 + the USER banks (1.0) + NAMES (1.4.1) + VELO (2.0) + GLO (2.3) + the tunings, the user's kits (2.5), the set saved first");
    CHECK(list_has[40] && list_len[40] == sizeof(lnp_setobj_t) && list_crc[40] == st_crc32(lnp_setobj_xip, sizeof so),
          "LIST: 40 the setlist object, its CRC");
    CHECK(list_has[41] && list_len[41] == sizeof bank && list_crc[41] == st_crc32(lnp_bank_xip[0], sizeof bank) &&
              list_has[42] && list_len[42] == sizeof bank && !lnp_used(20) && !list_has[43] && !list_has[47] &&
              sizeof bank == 14u * 274u && sizeof bank == LNP_BANK_LEN,
          "LIST: 41, 42 (42 without songs: both written at power-on), no 43.. (1.4.1: 2 banks of 14 songs of 274 B)");
    {   /* the snapshot of 0 (the working project, in the staging RAM) outlives the unit's unsaved check, every 300 ms
         * with a song loaded: it captures the song elsewhere (App Developer, BK_GET 0 after LIST) */
        static uint8_t p0[sizeof(project_t)];
        ui_400ms();
        ui_400ms();
        CHECK(list_has[0] && list_len[0] <= sizeof p0 && bk_get(0, p0, list_len[0]) == list_len[0] &&
                  st_crc32(p0, list_len[0]) == list_crc[0],
              "GET 0 after the unsaved check: what LIST listed");
        fm1_ms += 3000;                                  /* the editor quiet 3 s: the check takes the buffer, */
        ui_400ms();
        CHECK(bk_get(0, p0, 256) == 0 && rx_last[6] == 5u, "GET 0, 3 s after: rc 5 (LIST again), not other bytes");
        CHECK(bk_list() == 24 + (int)UP_NBANK && bk_get(0, p0, list_len[0]) == list_len[0] && st_crc32(p0, list_len[0]) == list_crc[0],
              "LIST again: GET 0 is what it listed");
    }

    /* GET, and PUT of what was read: taken (the unit's own objects pass the checks) */
    CHECK(bk_get(40, (uint8_t *)&so, sizeof so) == sizeof so && memcmp(&so, lnp_setobj_xip, sizeof so) == 0, "GET 40");
    CHECK(bk_get(41, (uint8_t *)bank, sizeof bank) == sizeof bank && memcmp(bank, lnp_bank_xip[0], sizeof bank) == 0,
          "GET 41");
    CHECK(so.set.n == 3 && so.set.slot[0] == 1 && memcmp(so.scn[0][1].name, "VERSE", 5) == 0, "GET 40: the set, the part");
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 0, "PUT 41 as read: rc 0");
    CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 0, "PUT 40 as read: rc 0");

    /* changed and sent: bank 1 (song 1 renamed, 140 BPM, song 2 erased), then the set (4, 1; a part renamed, QUANT) */
    memcpy(bank2, bank, sizeof bank);
    memset(bank2[0].name, 0, sizeof bank2[0].name);
    memcpy(bank2[0].name, "OPENER", 6);
    bank2[0].bpm = 140;
    memset(&bank2[1], 0, sizeof bank2[1]);
    lnp_hdr_t0 = fm1_ms | 1u;                            /* (a SONG change not saved yet: what is sent wins) */
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 0, "PUT 41 changed: rc 0");
    {
        char nm[13];
        lnp_name(0, nm);
        CHECK(strcmp(nm, "OPENER") == 0 && !lnp_used(1) && lnp_cur == 0 && song.g[G_BPM] == 140 && !lnp_hdr_t0,
              "bank 1 sent: song 1 OPENER at 140 BPM, loaded again; song 2 gone (%s, %d)", nm, song.g[G_BPM]);
        CHECK(!lnp_unsaved(), "bank 1 sent: the song loaded has nothing unsaved");
    }
    CHECK(lnp_set.n == 2 && lnp_set.slot[0] == 0 && lnp_set.slot[1] == 4, "song 2 gone: out of the set");
    frames(2);
    so2 = so;
    so2.set.n = 2, so2.set.slot[0] = 4, so2.set.slot[1] = 0;
    memcpy(so2.scn[0][1].name, "CHORUS", 6);
    so2.ext[1] = 2;                                      /* QUANT 2 BARS */
    so2.rmt[55] = 7;                                     /* the PEDAL channel 5 (0.5: rmt[55] = PEDAL + 1, ch 5 = 6) */
    lnp_set_touch();                                     /* (a part change not saved yet: what is sent wins) */
    CHECK(bk_put(40, (const uint8_t *)&so2, sizeof so2) == 0, "PUT 40 changed: rc 0");
    CHECK(lnp_set.n == 2 && lnp_set.slot[0] == 4 && lnp_set.slot[1] == 0 && lnp_quant == 2u && lnp_mch == 5u &&
              !lnp_set_dirty && lnp_cur == 0 && lnp_scn_count() == 2u && memcmp(lnp_scn[1].name, "CHORUS", 6) == 0,
          "setlist sent: the set 5, 1, QUANT 2 BARS, SHOW CH 5, song 1's part CHORUS");
    frames(100);                                         /* (nothing writes it over later) */
    CHECK(memcmp(lnp_setobj_xip, &so2, sizeof so2) == 0, "setlist sent: stored as sent");

    /* refused: rc 2, nothing written */
    w = fl_erases + fl_progs;
    so = so2; so.set.magic ^= 1u;
    CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 2, "setlist: a wrong magic, rc 2");
    so = so2; so.set.slot[1] = 27;
    CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 2, "setlist: slot 27, rc 2");
    so = so2; so.scn[0][1].snd[0] = LNP_SNDS;
    CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 2, "setlist: a part on sound 17, rc 2");
    so = so2; so.ext[0] = 0;
    CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 2, "setlist: no ext mark, rc 2");
    CHECK(bk_put(40, (const uint8_t *)&so2, sizeof so2 - 8) == 2, "setlist: short, rc 2");
    so = so2; so.fad[1] = (uint8_t)(LNP_FD_CPRM + 1u | (P_SLEN & 7u) << 5);
    so.fad[8] = (uint8_t)((so.fad[8] & 15u) | (P_SLEN >> 3) << 4);
    CHECK(LNP_FD_ARG(so.fad, 1) == P_SLEN && bk_put(40, (const uint8_t *)&so, sizeof so) == 2,
          "setlist: a fader on the steps' LEN, rc 2");
    memcpy(bank, bank2, sizeof bank); bank[0].used = 0x55;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: used 0x55, rc 2");
    memcpy(bank, bank2, sizeof bank); bank[0].np = 200;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: np 200, rc 2");
    /* (2.0) the unit's songs are v5 records (lnp_song5.h): the Auditor's I2 checks on song 1. A v4 record's checks
     * (an editor of 1.4) are 1.4.x's, unchanged (lnp_bk_bank_ok) */
#define B5 ((lnp_c5song_t *)bank)
    CHECK(((const lnp_c5song_t *)bank2)[0].ver == LNP_VER5 && (((const lnp_c5song_t *)bank2)[0].pl[0].f & 3u) == 1u,
          "2.0: song 1 as the unit keeps it: v5, sound 1 there");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].f = 3;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: a sound of kind 3, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].f |= 0x10u;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: a place's kind with a spare bit, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].layer = 1;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "2.0 bank: a sound layered on itself, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].layer = 16, B5[0].pl[15].f = 0, B5[0].pl[15].layer = 0;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "2.0 bank: a layer on an empty place, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].f = 1, B5[0].pl[0].rlo = (uint8_t)(UP_SLOTS_ANY + 1u),
        B5[0].pl[0].rhi = (uint8_t)(0x80u | (UP_SLOTS_ANY + 1u) >> 8);
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: a USER slot past any board's last, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].rlo = 0, B5[0].pl[0].rhi = 0x80u;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "2.0 bank: a USER reference to slot 0, rc 2");
    /* (2.0) one past this unit's, in another board's (the SMK's 714 on the FM-1): taken, played as a USER sound
     * gone (tests/lnp_xplat_test.c) */
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].level = 128;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: level 128, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].pan = 64;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: pan 64, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[15].f = 0, B5[0].pl[15].layer = 0, B5[0].arp[0][0] = 16,
        B5[0].arp[0][1] = (uint8_t)LNP_AM_PAT;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "2.0 bank: a PAT arpeggiator on an empty place, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].arp[0][0] = 1, B5[0].arp[0][1] = (uint8_t)LNP_AM_PAT, B5[0].arp[1][0] = 1,
        B5[0].arp[1][1] = (uint8_t)LNP_AM_PAT;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "2.0 bank: two arpeggiators for one place, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].name[2] = 7;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: a name with a control byte, rc 2");
    memcpy(bank, bank2, sizeof bank); B5[0].pl[0].pat = LNP_NPAT + 1u;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 2, "bank: a pattern past the bank's, rc 2");
    CHECK(fl_erases + fl_progs == w && memcmp(lnp_setobj_xip, &so2, sizeof so2) == 0 &&
              memcmp(lnp_bank_xip[0], bank2, sizeof bank2) == 0,
          "refused: nothing written");
    {   /* 0.6, the faders (fad[], 12 bytes at the end): a fader on T1's E1 taken and loaded; a 0.5 editor's object
         * (without them, LNP_SETOBJ_V5) keeps the unit's */
        static const uint8_t f0[12] = {0};
        so = so2;
        memset(so.fad, 0, sizeof so.fad);
        so.fad[5] = (uint8_t)(LNP_FD_CPRM + 1u | (P_E0 & 7u) << 5);
        so.fad[10] = (uint8_t)((P_E0 >> 3) << 4);
        so.fad[0] = 11u | (74u & 7u) << 5, so.fad[8] = (uint8_t)(74u >> 3);   /* A1: CC 74 */
        CHECK(LNP_FD_ARG(so.fad, 5) == P_E0 && LNP_FD_ARG(so.fad, 0) == 74u && LNP_FD_ARG(so.fad, 4) == 0u &&
                  bk_put(40, (const uint8_t *)&so, sizeof so) == 0 && memcmp(lnp_fad, so.fad, 12) == 0 &&
                  memcmp(lnp_setobj_xip->fad, so.fad, 12) == 0,
              "setlist: the faders sent (B2 T1 E1, A1 CC 74), stored and loaded");
        CHECK(bk_put(40, (const uint8_t *)&so2, LNP_SETOBJ_V5) == 0 && memcmp(lnp_fad, so.fad, 12) == 0 &&
                  memcmp(lnp_setobj_xip->fad, so.fad, 12) == 0 && lnp_setobj_xip->set.n == so2.set.n,
              "setlist of 0.5 (%u B): the unit's faders kept", (unsigned)LNP_SETOBJ_V5);
        so.ext[5] = 0x82u, so.ext[6] = 100u;              /* (a 0.6 draft's global pressure: taken, spare again) */
        CHECK(bk_put(40, (const uint8_t *)&so, sizeof so) == 0, "setlist: ext[5..6] spare, taken");
        CHECK(bk_put(40, (const uint8_t *)&so2, sizeof so2) == 0 && memcmp(lnp_fad, f0, 12) == 0,
              "setlist as before: the factory's faders");
        w = fl_erases + fl_progs;
    }
    memcpy(bank, bank2, sizeof bank);                    /* (1.4.1: the arpeggiator on PAT, a song's own) */
    B5[0].pl[0].f = 1u | LNP_F5_PAT, B5[0].arp[0][0] = 1, B5[0].arp[0][1] = (uint8_t)LNP_AM_PAT,
        B5[0].arp[0][1u + P_AORDER - P_AMODE] = 2;
    w = bk_put(41, (const uint8_t *)bank, sizeof bank);
    CHECK(w == 0 && ((const lnp_c5song_t *)lnp_bank_xip[0])[0].arp[0][1u + P_AORDER - P_AMODE] == 2 && LNP_SP(&lnp_song(0)->snd[0], P_AORDER) == 2 &&
              LNP_SP(&lnp_song(0)->snd[0], P_AMODE) == LNP_AM_PAT, "bank: MODE PAT's arpeggiator, taken");
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 0, "bank: back as it was");
    w = fl_erases + fl_progs;
    /* a value out of range is taken, clamped when loaded */
    memcpy(bank, bank2, sizeof bank); bank[0].bpm = 9999;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 0 && song.g[G_BPM] == GP[G_BPM].max,
          "bank: BPM 9999 taken, loaded at the most (%d)", song.g[G_BPM]);
    CHECK(!lnp_unsaved(), "bank: BPM 9999 sent and loaded: nothing unsaved (QA D1)");
    up_hi = 0;                                           /* (1.4.1, Auditor M1: the songs' conversion not done) */
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 4, "songs not converted: bank 1 rc 4");
    {
        static up_bank_t eb;
        eb.magic = UP_BANK3_MAGIC;
        CHECK(bk_put(LNP_BK_UB0 + UP_NBANK3, (const uint8_t *)&eb, sizeof eb) == 4 &&
                  bk_put(LNP_BK_UB0 + UP_NBANK3 - 1u, (const uint8_t *)&eb, sizeof eb) == 0,
              "songs not converted: USER bank %u rc 4, %u taken", (unsigned)UP_NBANK3 + 1u, (unsigned)UP_NBANK3);
    }
    up_hi = 1;
    /* playing: rc 3 */
    song.playing = 1;
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 3, "playing: rc 3");
    song.playing = 0;
    ci_on = 1;                                           /* (2.0, QA VBF-SX-6) PLAY's wait: the count-in, WAIT 1 */
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 3, "SX-6: the count-in: rc 3");
    ci_on = 0, lnp_w1 = 1;
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 3, "SX-6: WAIT 1: rc 3");
    lnp_w1 = 0;
    /* an id that is not ours, a begin for 70: refused (52.. are USER's banks since 1.0) */
    {
        uint8_t a[12];
        a[0] = 0; a[1] = 70; w35(a + 2, 16); w35(a + 7, 0);
        ed(ED_BK_PUT, a, 12);
        CHECK(rx_n >= 9 && rx_last[7] == 5u, "PUT begin 70: rc 5 (no such object)");
    }
    crc = st_crc32(lnp_bank_xip[0], sizeof bank);
    CHECK(bk_list() == 24 + (int)UP_NBANK && list_crc[41] == crc && list_crc[40] == st_crc32(lnp_setobj_xip, sizeof so), "LIST again");
    for (i = 0; i < LNP_BANKS - 1u; i++)
        CHECK(list_len[42 + i] == sizeof bank, "LIST: bank %u", (unsigned)(i + 2));

    /* (Auditor B2) the staging buffer is the unit's too: the header's unsaved check between the blocks leaves the
     * object alone; a save on the unit cuts the transfer off (rc 5: sent again), never a CRC gone wrong */
    memcpy(bank, lnp_bank_xip[0], sizeof bank);
    memset(bank[0].name, 0, sizeof bank[0].name);
    memcpy(bank[0].name, "SET OPEN", 8);
    bank[0].bpm = 97;
    song.g[G_SWING] = 33;                                /* (the song loaded with a change: its capture differs) */
    between = ui_400ms;
    CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 0 && memcmp(lnp_bank_xip[0], bank, sizeof bank) == 0,
          "B2: frames of 400 ms between the blocks: the bank taken as sent");
    saves_left = 3;
    between = a_save;
    CHECK(bk_put(40, (const uint8_t *)&so2, sizeof so2) == 5u, "B2: a save on the unit during the transfer: rc 5");
    between = 0;
    CHECK(bk_put(40, (const uint8_t *)&so2, sizeof so2) == 0, "B2: sent again: rc 0");
    /* (Auditor H1) Show entered during a transfer, SLOOP's settings (id 1): the commit writes nothing, rc 6 */
    {
        static uint8_t sb[4096];
        uint32_t sl;
        CHECK(bk_list() > 0 && list_has[1] && (sl = list_len[1]) && sl <= sizeof sb && bk_get(1, sb, sl) == sl,
              "H1: settings read");
        w = fl_erases + fl_progs;
        saves_left = 0;
        between = 0;
        lnp_show = 0;
        {
            uint8_t a[12];
            uint32_t n2 = 0, pos;
            a[n2++] = 0; a[n2++] = 1; n2 += w35(a + n2, sl); n2 += w35(a + n2, st_crc32(sb, sl));
            ed(ED_BK_PUT, a, n2);
            CHECK(rx_n >= 9 && rx_last[7] == 0u, "H1: begin rc 0");
            for (pos = 0; pos < sl; pos += 256) {
                uint8_t d[700];
                uint32_t c = sl - pos > 256 ? 256 : sl - pos, m = 0;
                d[m++] = 1; d[m++] = 1; m += w35(d + m, pos); m += pack7(d + m, sb + pos, c);
                ed(ED_BK_PUT, d, m);
            }
            lnp_show = 1;
            a[0] = 2; a[1] = 1;
            ed(ED_BK_PUT, a, 2);
            CHECK(rx_n >= 9 && rx_last[7] == 6u && fl_erases + fl_progs == w, "H1: Show before the commit: rc 6, nothing written");
            lnp_show = 0;
        }
    }
    /* (Auditor B0, B1) in Show, nothing written: rc 6 (3 playing); the samples neither while playing nor in Show */
    w = fl_erases + fl_progs;
    lnp_show = 1;
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 6, "B0: in Show (stopped): rc 6 at the begin");
    song.playing = 1;
    CHECK(bk_put(41, (const uint8_t *)bank2, sizeof bank2) == 6, "B0: in Show and playing: rc 6");
    song.playing = 0;
    {
        uint8_t a[2] = {0, 0};
        ed(ED_SMP_BEGIN, a, 1);
        CHECK(rx_n >= 8 && rx_last[6] == 6u, "B1: SMP_BEGIN in Show: rc 6");
        lnp_show = 0;
        song.playing = 1;
        ed(ED_SMP_ERASE, a, 1);
        CHECK(rx_n >= 8 && rx_last[6] == 3u, "B1: SMP_ERASE playing: rc 3");
        song.playing = 0;
        ed(ED_SMP_BEGIN, a, 1);                          /* begun stopped, Show before the header: not written */
        CHECK(rx_n >= 8 && rx_last[6] == 0u, "B1: SMP_BEGIN stopped: rc 0");
        w = fl_erases + fl_progs;
        lnp_show = 1;
        {
            uint8_t h[600];
            memset(h, 0, sizeof h);
            h[0] = 0;
            ed(ED_SMP_END, h, 1 + 2 + 480 * 8 / 7);
        }
        CHECK(rx_n >= 8 && rx_last[6] == 6u, "B1: SMP_END in Show: rc 6 (begin again)");
        lnp_show = 0;
    }
    CHECK(fl_erases + fl_progs == w, "B0, B1: nothing written");
    {   /* (2.0, Port M7) a sample's CRC counted as its writes come: in order, out of order (counted at END), a bad one */
        static uint8_t d[600], a[700], hdr[sizeof(smp_user_hdr_t)];
        smp_user_hdr_t *h = (smp_user_hdr_t *)hdr;
        static const uint32_t ord[3][3] = {{0, 1, 2}, {1, 0, 2}, {0, 1, 2}};
        uint32_t r, j, i, n, k = 0, rcs[3];
        for (i = 0; i < sizeof d; i++)
            d[i] = (uint8_t)(i * 37u + 11u);
        memset(hdr, 0, sizeof hdr);
        h->magic = SMP_USER_MAGIC, h->version = 1, h->nz = 1, h->data_len = sizeof d;
        memcpy(h->name, "CRC", 3);
        h->zone[0].n = 2u * sizeof d, h->zone[0].le = 2u * sizeof d - 1u, h->zone[0].rate = 1u << 16;
        h->zone[0].root16 = 960, h->zone[0].hi = 127;
        for (r = 0; r < 3u; r++) {
            a[0] = (uint8_t)k;
            ed(ED_SMP_ERASE, a, 1);
            ed(ED_SMP_BEGIN, a, 1);
            for (j = 0; j < 3u; j++) {
                uint32_t c = ord[r][j], o = SMP_USER_DATA + c * 256u, l = sizeof d - c * 256u > 256u ? 256u : sizeof d - c * 256u;
                n = 0;
                a[n++] = (uint8_t)k, a[n++] = o & 127u, a[n++] = (o >> 7) & 127u, a[n++] = (o >> 14) & 127u;
                n += pack7(a + n, d + c * 256u, l);
                ed(ED_SMP_WRITE, a, n);
            }
            h->crc = st_crc32(d, sizeof d) ^ (r == 2u ? 1u : 0u);
            n = 0;
            a[n++] = (uint8_t)k;
            n += pack7(a + n, hdr, sizeof hdr);
            ed(ED_SMP_END, a, n);
            rcs[r] = rx_n >= 8 ? rx_last[6] : 99u;
        }
        CHECK(rcs[0] == 0u && rcs[1] == 0u && rcs[2] == 3u,
              "M7: SMP_END rc 0 in order, 0 out of order, 3 with a bad CRC (%u %u %u)", rcs[0], rcs[1], rcs[2]);
        a[0] = (uint8_t)k;
        ed(ED_SMP_ERASE, a, 1);
    }

    /* (QA D2) a song made in the editor: its sounds empty, its part on sounds 1 and 2 (as the web editor sends a new
     * song). Loaded, its tracks keep the sounds they had and are those sounds: nothing unsaved; a change marked, and
     * saved into the sounds */
    {
        int16_t lv;
        memcpy(bank, lnp_bank_xip[0], sizeof bank);
        bank[2] = bank[0];
        memset(bank[2].name, 0, sizeof bank[2].name);
        memcpy(bank[2].name, "NEW", 3);
        memset(B5[2].pl, 0, sizeof B5[2].pl);           /* (2.0: v5, its 16 places empty, no arpeggiator kept) */
        memset(B5[2].arp, 0, sizeof B5[2].arp);
        memcpy(&so, lnp_setobj_xip, sizeof so);
        so.scn[2][0] = so.scn[0][0];
        so.scn[2][0].snd[0] = 0, so.scn[2][0].snd[1] = 1, so.scn[2][0].snd[2] = LNP_NONE;
        CHECK(bk_put(41, (const uint8_t *)bank, sizeof bank) == 0 && bk_put(40, (const uint8_t *)&so, sizeof so) == 0,
              "D2: the new song and its part sent");
        trk[0].p[P_MUTE] = 0, trk[1].p[P_MUTE] = 0;
        lv = trk[0].p[P_LEVEL];
        lnp_load_now(2);
        frames(2);
        ui_400ms();
        CHECK(lnp_cur == 2 && !trk[0].p[P_MUTE] && !trk[1].p[P_MUTE] && trk[2].p[P_MUTE] && lnp_tsnd[0] == 0 &&
                  lnp_tsnd[1] == 1 && trk[0].p[P_LEVEL] == lv && !lnp_unsaved(),
              "D2: loaded, T1 and T2 heard with the sounds they had, T3 silent, nothing unsaved");
        {
            char a1[16], t1[13];
            lnp_snd_label(a1, 2, 0);
            trk_short_name(0, t1);
            t1[8] = 0;
            CHECK(strcmp(a1, t1) == 0 && strcmp(a1, "--") != 0, "D2: sound 1 named as T1's sound (%s, %s)", a1, t1);
        }
        trk[0].p[P_LEVEL] = (int16_t)(lv > 60 ? 40 : 90);
        ui_400ms();
        CHECK(lnp_unsaved(), "D2: T1's level changed: unsaved");
        CHECK(lnp_put(2, 1) == 0 && ((const lnp_c5song_t *)lnp_bank_xip[0])[2].ver == LNP_VER5 &&
                  ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[0].f == 1u &&
                  ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[0].level == trk[0].p[P_LEVEL] &&
                  ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[1].f == 1u && !((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[2].f,
              "D2: saved: sounds 1 and 2 are T1's and T2's, 3 still empty (ver %u, f %u %u %u, level %u / %d)",
              ((const lnp_c5song_t *)lnp_bank_xip[0])[2].ver, ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[0].f,
              ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[1].f, ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[2].f,
              ((const lnp_c5song_t *)lnp_bank_xip[0])[2].pl[0].level, trk[0].p[P_LEVEL]);
        ui_400ms();
        CHECK(!lnp_unsaved(), "D2: saved: nothing unsaved");
        {   /* (2.0, QA QF-47, QF-48) read from the flash: a factory place of an engine this build lacks plays PHYS's
             * INIT; a USER reference past any unit's slots is no sound, and SAVE does not write it back */
            lnp_c5song_t *c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2, keep = *c5;
            const lnp_song_t *sg;
            c5->pl[14].f = 1u, c5->pl[14].rhi = (uint8_t)NENGINES, c5->pl[14].rlo = 0;
            c5->pl[15].f = 1u, c5->pl[15].rhi = (uint8_t)((LNP_R5_USER | (UP_SLOTS_ANY + 1u)) >> 8),
            c5->pl[15].rlo = (uint8_t)(UP_SLOTS_ANY + 1u);
            c5->pl[14].level = c5->pl[15].level = 0xFFu, c5->pl[14].pan = c5->pl[15].pan = LNP_PAN_OWN;
            lnp_sc_gone();
            sg = lnp_song(2);
            CHECK(sg->snd[14].kind == LNP_SND_PART && sg->snd[14].engine == ENGI_PHYS &&
                      sg->snd[14].preset == eng_init_pi(ENGI_PHYS) && sg->snd[15].kind != LNP_SND_PART,
                  "QF-47/48: a gone engine read as PHYS's INIT, a bad USER reference as no sound (%u %u, %u)",
                  sg->snd[14].engine, sg->snd[14].preset, sg->snd[15].kind);
            CHECK(lnp_put(2, 1) == 0 && c5->ver == LNP_VER5 && c5->pl[14].f == 1u && (c5->pl[14].rhi & 0x7Fu) == ENGI_PHYS &&
                      !(c5->pl[15].f & 3u),
                  "QF-48: SAVE writes them sane (%u %u, %u)", c5->pl[14].f, c5->pl[14].rhi, c5->pl[15].f);
            *c5 = keep;
            lnp_sc_gone();
        }
        {   /* (2.0, QA QW-V20-E5) a place's bank pattern not in the bank (a backup's songs before its patterns): its
             * reference kept by a save with the place on a player, as the places not played */
            lnp_c5song_t *c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2, keep = *c5;
            uint32_t e = LNP_NPAT, pl;
            while (e-- && lnp_patrec(e))
                ;
            lnp_load_now(2);
            frames(3);
            pl = lnp_place < LNP_SNDS ? lnp_place : 0u;
            c5->pl[pl].pat = (uint8_t)(e + 1u);
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
            CHECK(e < LNP_NPAT && lnp_put(2, 1) == 0 && c5->pl[pl].pat == e + 1u,
                  "E5: the chosen place's pattern P%u, not in the bank: kept by SAVE (%u)", e + 1u, c5->pl[pl].pat);
            *c5 = keep;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
        }
        {   /* (2.0, QA QW-V20-E10) a song loaded not as it stores (a value the load clamps: the drums' kit): SONG's BPM
             * saved by itself, nothing unsaved after */
            lnp_c5song_t *c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2, keep = *c5;
            int u0, u1, u2;
            c5->dkit = 200u;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
            ui_400ms();
            u0 = lnp_unsaved();
            song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 3);
            u1 = lnp_unsaved();
            u2 = lnp_put_hdr(2) == 0 ? lnp_unsaved() : 9;
            CHECK(!u0 && u1 && !u2, "E10: loaded, unsaved %d; BPM +3, %d; the header saved by itself, %d", u0, u1, u2);
            *c5 = keep;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
        }
        {   /* (2.0, coordinator on QA QW-V20-E9) a place whose USER sound is erased stays in the list as EMPTY; chosen,
             * it plays its engine's INIT */
            lnp_c5song_t *c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2, keep = *c5;
            uint32_t u = UP_SLOTS, n0, n1, i0, k1;
            char nm[16], eng[12];
            while (u-- && up_used(u))
                ;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
            n0 = lnp_nsounds();
            c5->pl[15].f = 1u, c5->pl[15].rhi = (uint8_t)((LNP_R5_USER | (u + 1u)) >> 8), c5->pl[15].rlo = (uint8_t)(u + 1u);
            c5->pl[15].level = 0xFFu, c5->pl[15].pan = LNP_PAN_OWN;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
            n1 = lnp_nsounds();
            i0 = lnp_list_pos(15);
            k1 = lnp_place_info(15, nm, eng);
            lnp_play_place(15);
            frames(2);
            CHECK(u < UP_SLOTS && n1 == n0 + 1u && i0 == n1 - 1u && k1 == 2u && str_eq(nm, "EMPTY") && lnp_place == 15u &&
                      song.sel < NPART && lnp_tsnd[song.sel] == 15u,
                  "E9: an erased USER sound listed as EMPTY (%u -> %u sounds, at %u, kind %u, %s), chosen (%u)", n0, n1, i0,
                  k1, nm, lnp_place);
            ui_400ms();
            {   /* (QA QW-V20-E18, E9 again) chosen and played as INIT: nothing unsaved; SAVE keeps its reference */
                int un = lnp_unsaved();
                const lnp_c5song_t *c6;
                int ok = lnp_put(2, 1) == 0;
                c6 = (const lnp_c5song_t *)lnp_bank_xip[0] + 2;
                CHECK(!un && ok && (c6->pl[15].f & 3u) == 1u && c6->pl[15].rlo == (uint8_t)(u + 1u) &&
                          c6->pl[15].rhi == (uint8_t)((LNP_R5_USER | (u + 1u)) >> 8),
                      "E18, E9: the EMPTY place chosen, unsaved %d; SAVE keeps its USER %u (f %u, %u %u)", un, u + 1u,
                      c6->pl[15].f, c6->pl[15].rhi, c6->pl[15].rlo);
                c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2;
            }
            *c5 = keep;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
        }
        {   /* (2.0, coordinator on QA QW-V20-E7; UX's adjustments) SONG's LAYER page: KNOB 2 a sound played with the
             * chosen one, heard at once, unsaved (SONG's own save does not store it) until SAVE; OFF undoes both */
            lnp_c5song_t *c5;
            lnp_c5song_t keep = *((lnp_c5song_t *)lnp_bank_xip[0] + 2);
            uint32_t p0, p1, l0, lk, u0, h0, s0, u1, s1;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
            ui_400ms();
            p0 = lnp_place_of(0), p1 = lnp_place_of(1);
            lnp_play_place(p0);
            lnp_knob_layer(1, 1);
            l0 = lnp_place_layer(p0), lk = lnp_link;
            u0 = (uint32_t)lnp_unsaved();
            h0 = lnp_put_hdr(2) == 0 && !((lnp_c5song_t *)lnp_bank_xip[0] + 2)->pl[p0].layer && lnp_unsaved();
            s0 = lnp_put(2, 1) == 0 && (c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2)->pl[p0].layer == p1 + 1u &&
                 c5->pl[p1].layer == p0 + 1u && !lnp_lay_k;
            ui_400ms();
            u1 = (uint32_t)lnp_unsaved();
            CHECK(p1 < LNP_SNDS && l0 == p1 && lnp_place == p0 && lk == (1u << lnp_place_trk(p0) | 1u << lnp_place_trk(p1)) &&
                      u0 && h0 && s0 && !u1,
                  "E7: LAYER %u with %u (%u), both on the keys (%u), unsaved %u, not by SONG's save %u, by SAVE %u, then %u",
                  p0 + 1u, p1 + 1u, l0, lk, u0, h0, s0, u1);
            lnp_knob_layer(1, -1);
            s1 = lnp_place_layer(p0) == LNP_NONE && !lnp_link && lnp_unsaved() && lnp_put(2, 1) == 0 &&
                 !(c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2)->pl[p0].layer && !c5->pl[p1].layer;
            ui_400ms();
            CHECK(s1 && !lnp_unsaved(), "E7: LAYER OFF: undone both ways, unsaved, then saved (%u %u %u)",
                  lnp_place_layer(p0), lnp_link, c5->pl[p0].layer);
            lnp_knob_layer(1, 1);
            lnp_load_now(2);
            frames(2);
            CHECK(lnp_place_layer(lnp_place_of(0)) == LNP_NONE && !lnp_lay_k, "E7: a LAYER not saved, the song loaded again: gone");
            {   /* (QA QW-V20-E21) KNOB 2 walking past a pair leaves it: 2+3 paired, sound 1's KNOB 2 over 2, 3, 4 */
                uint32_t a, b2, b3, b4, q;
                c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2;
                for (q = 2; q < 6u; q++)                     /* (song 3: four sounds at least) */
                    if (!(c5->pl[q].f & 3u))
                        c5->pl[q] = c5->pl[0], c5->pl[q].layer = 0, c5->pl[q].pat = 0;
                lnp_sc_gone();
                lnp_load_now(2);
                frames(3);
                a = lnp_place_of(0), b2 = lnp_place_of(1), b3 = lnp_place_of(2), b4 = lnp_place_of(3);
                lnp_play_place(b2);
                lnp_knob_layer(1, 2);                        /* (OFF -> 1 -> 3: the list skips sound 2 itself) */
                lnp_play_place(a);
                lnp_knob_layer(1, 1);                        /* OFF -> 2 (2+3 broken) */
                lnp_knob_layer(1, 1);                        /* -> 3 (2+3 broken: 3 taken) */
                lnp_knob_layer(1, 1);                        /* -> 4: 2+3 again */
                CHECK(b4 < LNP_SNDS && lnp_place_layer(a) == b4 && lnp_place_layer(b2) == b3 && lnp_place_layer(b3) == b2,
                      "E21: 1 with 4, 2+3 kept (%u %u %u)", lnp_place_layer(a), lnp_place_layer(b2), lnp_place_layer(b3));
                lnp_knob_layer(1, -2);                       /* -> 2: 3 left alone */
                CHECK(lnp_put(2, 1) == 0, "E21: saved");
                CHECK(lnp_place_layer(a) == b2 && lnp_place_layer(b3) == LNP_NONE, "E21: 1 with 2, 3 alone (%u)",
                      lnp_place_layer(b3));
                lnp_load_now(2);
                frames(2);
            }
            lnp_knob_layer(0, 1);
            CHECK(lnp_place == lnp_place_of(1), "E7: KNOB 1 chooses the sound (%u)", lnp_place);
            {   /* (QA QW-V20-E30) MIX row by row: a sound's level and pan, its player taken by the next sound, kept
                 * (unsaved, shown, given back) until SAVE stores every row; the song loaded again: gone */
                uint32_t a = lnp_place_of(0), b = lnp_place_of(3), u0, g0, s0, la;   /* (4 sounds, 3 players) */
                int32_t pn = 0;
                lnp_load_now(2);
                frames(3);
                ui_400ms();
                lnp_play_place(a);
                la = (uint32_t)trk[song.sel].p[P_LEVEL] & 127u;
                trk[song.sel].p[P_PAN] = 5;
                lnp_play_place(b);                           /* (a's player, silent: b on it) */
                trk[song.sel].p[P_PAN] = -3, trk[song.sel].p[P_LEVEL] = 50;
                u0 = (uint32_t)lnp_unsaved();
                g0 = lnp_mix_val(a, &pn) == la && pn == 5;
                lnp_play_place(a);
                CHECK(u0 && g0 && trk[song.sel].p[P_PAN] == 5, "E30: row 1 kept (unsaved %u, shown %u, back %d)", u0, g0,
                      trk[song.sel].p[P_PAN]);
                lnp_play_place(b);                           /* (b back as left; a off the players for the SAVE) */
                CHECK(trk[song.sel].p[P_PAN] == -3 && trk[song.sel].p[P_LEVEL] == 50 && lnp_place_trk(a) == LNP_NONE,
                      "E30: row 2 back (%d %d), row 1 on no player (%u)", trk[song.sel].p[P_PAN], trk[song.sel].p[P_LEVEL],
                      lnp_place_trk(a));
                s0 = lnp_put(2, 1) == 0 && (c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2)->pl[a].pan == 5 &&
                     c5->pl[b].pan == -3 && c5->pl[b].level == 50u && !lnp_mix_k;
                ui_400ms();
                CHECK(s0 && !lnp_unsaved(), "E30: SAVE stores both rows (pan %d / %d, level %u)", c5->pl[a].pan,
                      c5->pl[b].pan, c5->pl[b].level);
                trk[song.sel].p[P_PAN] = 9;
                lnp_play_place(b);
                lnp_load_now(2);
                frames(2);
                CHECK(!lnp_mix_k && lnp_mix_val(a, &pn) == la && pn == 5, "E30: not saved (9), loaded again: gone (%d)",
                      pn);
            }
            {   /* (QA QW-V20-M2, the coordinator) CC 7 / CC 10 over MIDI: momentary as the tempo ALGORITHM moves: not
                 * unsaved (on the player, off it as left), SAVE writes them; a knob after them: unsaved */
                uint32_t a = lnp_place_of(0), b = lnp_place_of(3), u0, u1, u2, u3, s0;
                lnp_load_now(2);
                frames(3);
                ui_400ms();
                lnp_play_place(a);
                midi_cc(&trk[song.sel], 7u, 30u);
                midi_cc(&trk[song.sel], 10u, 100u);
                midi_cc(TDRUM, 7u, 20u);
                frames(1);
                ui_400ms();
                u0 = (uint32_t)lnp_unsaved();
                lnp_play_place(b);                           /* (a off the players, its level as MIDI left it) */
                ui_400ms();
                u1 = (uint32_t)lnp_unsaved();
                lnp_play_place(a);
                u2 = (uint32_t)lnp_unsaved();
                CHECK(!u0 && !u1 && !u2 && trk[song.sel].p[P_LEVEL] == 30 && trk[song.sel].p[P_PAN] > 0,
                      "M2: CC 7 / 10 not unsaved (%u %u %u, level %d pan %d)", u0, u1, u2, trk[song.sel].p[P_LEVEL],
                      trk[song.sel].p[P_PAN]);
                s0 = lnp_put(2, 1) == 0 && (c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2)->pl[a].level == 30u &&
                     c5->pl[a].pan > 0;
                CHECK(s0, "M2: SAVE writes them (level %u pan %d)", c5->pl[a].level, c5->pl[a].pan);
                trk[song.sel].p[P_LEVEL] = 31;               /* (a knob, after) */
                ui_400ms();
                u3 = (uint32_t)lnp_unsaved();
                CHECK(u3, "M2: a knob after MIDI: unsaved");
                lnp_load_now(2);
                frames(2);
                CHECK(!lnp_ccm_on, "M2: another load: MIDI's gone (%x)", lnp_ccm_on);
            }
            {   /* (QA VBF-SCR-2) SOUNDS, KNOB 1 to another sound, CHOOSE (TO): the level of the one it leaves kept, unsaved,
                 * back when it is chosen again, as SELECT's way */
                uint32_t a = lnp_place_of(0), b = lnp_place_of(3), u0, g0;
                int32_t pn = 0;
                lnp_load_now(2);
                frames(3);
                ui_400ms();
                lnp_play_place(a);
                trk[song.sel].p[P_LEVEL] = 44;
                lnp_snd_sel = (uint8_t)b;
                lnp_pv_hear(b);
                lnp_act_run = 1;
                lnp_knob_snd(1, 1);                          /* (CHOOSE: TO) */
                lnp_act_run = 0;
                ui_400ms();
                u0 = (uint32_t)lnp_unsaved();
                g0 = lnp_mix_val(a, &pn) == 44u;
                CHECK(lnp_place == b && u0 && g0, "SCR-2: CHOOSE another: the level left kept (unsaved %u, kept %u, %u)", u0,
                      g0, lnp_mix_val(a, &pn));
                lnp_snd_sel = (uint8_t)a;
                lnp_pv_hear(a);
                lnp_act_run = 1;
                lnp_knob_snd(1, 1);
                lnp_act_run = 0;
                CHECK(lnp_place == a && trk[song.sel].p[P_LEVEL] == 44, "SCR-2: chosen again: its level back (%d)",
                      trk[song.sel].p[P_LEVEL]);
                lnp_load_now(2);
                frames(2);
            }
            c5 = (lnp_c5song_t *)lnp_bank_xip[0] + 2;
            *c5 = keep;
            lnp_sc_gone();
            lnp_load_now(2);
            frames(3);
        }
    }

    /* STATS (96) and STATS_CLR (97, lnp_stats.c): version 1, LNP_ST_N values of 5 x 7 bits; read only */
    {
        uint32_t v[LNP_ST_N];
        w = fl_erases + fl_progs;
        voice_kills = 3, shed_count = 2;
        lnp_show = 1, lnp_scene = 1;
        ed(LNP_ED_STATS, 0, 0);
        CHECK(rx_n == 8u + 5u * LNP_ST_N && rx_last[4] == LNP_ED_STATS && rx_last[5] == 1u && rx_last[6] == LNP_ST_N,
              "STATS: version 1, %u values (%u bytes)", (unsigned)LNP_ST_N, (unsigned)rx_n);
        for (i = 0; i < LNP_ST_N && 7u + 5u * i + 5u <= rx_n; i++)
            v[i] = r35(rx_last + 7 + 5 * i);
        CHECK(v[LNP_ST_UPTIME] == fm1_ms && v[LNP_ST_GIVEN_UP] == 3u && v[LNP_ST_SHED] == 2u && v[LNP_ST_SHOW] == 1u &&
                  v[LNP_ST_SONG] == lnp_cur && v[LNP_ST_PART] == 1u && v[LNP_ST_FLASH_OK] == 1u &&
                  v[LNP_ST_FLASH_WRITES] > 0u && v[LNP_ST_FLASH_ID] == 0x856014u && LNP_ST_FLASH_ID == 35,
              "STATS: uptime, voices, Show, song, part, flash (%u %u %u %u %u %u %u %u %u / %u)", (unsigned)v[0],
              (unsigned)v[LNP_ST_GIVEN_UP], (unsigned)v[LNP_ST_SHED], (unsigned)v[LNP_ST_SHOW], (unsigned)v[LNP_ST_SONG],
              (unsigned)v[LNP_ST_PART], (unsigned)v[LNP_ST_FLASH_OK], (unsigned)v[LNP_ST_FLASH_WRITES],
              (unsigned)v[LNP_ST_MIDI_RX], (unsigned)fm1_ms);
        ed(LNP_ED_STATS_CLR, 0, 0);
        for (i = 0; i < LNP_ST_N && 7u + 5u * i + 5u <= rx_n; i++)
            v[i] = r35(rx_last + 7 + 5 * i);
        CHECK(rx_last[4] == LNP_ED_STATS_CLR && v[LNP_ST_GIVEN_UP] == 0u && v[LNP_ST_SHED] == 0u &&
                  v[LNP_ST_FLASH_MAX_MS] == 0u && voice_kills == 0u && lnp_show == 1u,
              "STATS_CLR: the counts of trouble at 0, nothing else changed");
        CHECK(fl_erases + fl_progs == w, "STATS: nothing written");
        {   /* (1.4.3) the main loop's turns: two in the same ms, then one of 1.5 s (DevOps on the Elite: -1 counted) */
            uint32_t s0 = lnp_loop_slow;
            lnp_loop_max = 0;
            lnp_poll(), lnp_poll();
            CHECK(lnp_loop_max < 100u && lnp_loop_slow == s0, "STATS: two turns in the same ms, no gap (%u, %u)",
                  (unsigned)lnp_loop_max, (unsigned)(lnp_loop_slow - s0));
            fm1_ms += 1500u;
            lnp_poll();
            CHECK(lnp_loop_max == 1500u && lnp_loop_slow == s0 + 1u && lnp_loop_slow_at == fm1_ms,
                  "STATS: a turn of 1.5 s, counted once (%u)", (unsigned)lnp_loop_max);
        }
        {   /* (1.4.3) requests before the main loop takes the first: SXF (2.0: four) wait in order, the next lost and
             * counted (DevOps: INFO unanswered now and then on the SMK) */
            static const uint8_t F[] = {0xF0, ED_HDR0, ED_HDR1, ED_HDR2, LNP_ED_STATS, 0xF7, 0};
            uint32_t in0 = lnp_sx_in, lost0 = lnp_sx_lost, out0 = lnp_sx_out, k, j;
            for (k = 0; k < SXF + 1u; k++)
                for (j = 0; j < 6u; j += 3u)
                    midi_in_event(4u | (j ? 3u : 0u) | (uint32_t)F[j] << 8 | (uint32_t)F[j + 1] << 16 |
                                  (uint32_t)F[j + 2] << 24);
            for (k = 0; k < SXF; k++) {
                ed_service();
                rx_take();
            }
            CHECK(lnp_sx_in == in0 + SXF && lnp_sx_lost == lost0 + 1u && lnp_sx_out == out0 + SXF && sx_fw == sx_fr,
                  "STATS: five requests at once, four answered, the fifth lost and counted (in %u lost %u out %u)",
                  (unsigned)(lnp_sx_in - in0), (unsigned)(lnp_sx_lost - lost0), (unsigned)(lnp_sx_out - out0));
            /* (1.4.3) the main loop calls ota_service only when ed_service says it left a frame that is not the
             * editor's: a request completing after ed_service looked is its own next turn's, never ota_take's (which
             * decoded it as not M-UPGRADE's and dropped it: ~1 in 2,000 unanswered at 20/s on the Elite) */
            CHECK(ed_service() == 0, "ed_service: nothing waiting -> 0 (ota_service not called)");
            for (j = 0; j < 6u; j += 3u)
                midi_in_event(4u | (j ? 3u : 0u) | (uint32_t)F[j] << 8 | (uint32_t)F[j + 1] << 16 |
                              (uint32_t)F[j + 2] << 24);
            out0 = lnp_sx_out;
            k = (uint32_t)ed_service();
            rx_take();
            CHECK(k == 0 && lnp_sx_out == out0 + 1u && sx_fw == sx_fr, "ed_service: its own request -> answered, 0");
            midi_in_event(4u | 0xF0u << 8 | 0x01u << 16 | 0x02u << 24);       /* a frame that is someone else's */
            midi_in_event(5u | 0xF7u << 8);
            k = (uint32_t)ed_service();
            CHECK(k == 1 && sx_fw != sx_fr, "ed_service: another's frame -> left for ota_service, 1");
            ota_frame_done();
        }
        {   /* (1.4.5, DevOps on the Pro: REAPER echoing the port) our own reply coming back is not answered: no ping-pong */
            static const uint8_t PING[] = {ED_HDR0, ED_HDR1, ED_HDR2, ED_PING};
            static const uint8_t BAD[] = {ED_HDR0, ED_HDR1, ED_HDR2, ED_BK_GET, 0, 1, 1, 1, 1, 1, 1, 0, 0};
            uint8_t e[64];
            uint32_t m, q;
            for (q = 0; q < 2u; q++) {
                ed_inject(q ? BAD : PING, q ? sizeof BAD : sizeof PING);
                CHECK(rx_n > 6u && rx_last[4] == (q ? ED_BK_GET : ED_PING), "echo %u: the request answered (%u B)", q,
                      (unsigned)rx_n);
                m = rx_n - 2u;
                memcpy(e, rx_last + 1, m);
                ed_inject(e, m);
                CHECK(rx_n == 0u, "echo %u: the reply coming back: not answered (%u B)", q, (unsigned)rx_n);
                fm1_ms += 1000u;                         /* (2.0, QA VBF-SX-4: a slow loop, 260..1000 ms: still an echo) */
                ed_inject(e, m);
                CHECK(rx_n == 0u, "echo %u: the reply back 1 s later: not answered (%u B)", q, (unsigned)rx_n);
                fm1_ms += 1100u;
                ed_inject(e, m);
                CHECK(rx_n > 0u, "echo %u: the same frame 2.1 s after the reply: a request again, answered", q);
                fm1_ms += 2100u;
            }
            {   /* (2.0, QA QW-V20-E32) PRESET's reply is its request (engine, preset): the same preset asked again
                 * 400 ms later (the editor's sounds heard in turn) is answered; at once, within 250 ms, an echo still */
                uint8_t pr[] = {ED_HDR0, ED_HDR1, ED_HDR2, ED_PRESET, 0, 0};
                pr[4] = (uint8_t)ed_eng(TSEL);
                for (q = 0; q < 20u; q++) {
                    pr[5] = (uint8_t)(q % 8u);
                    ed_inject(pr, sizeof pr);
                    CHECK(rx_n > 6u && rx_last[4] == ED_PRESET, "PRESET %u, 50 ms apart: answered (%u B)", q, (unsigned)rx_n);
                    m = rx_n - 2u;
                    memcpy(e, rx_last + 1, m);
                    fm1_ms += 50u;
                }
                fm1_ms += 100u;
                ed_inject(e, m);
                CHECK(rx_n == 0u, "PRESET: its reply coming back within 250 ms: not answered (%u B)", (unsigned)rx_n);
                fm1_ms += 2100u;
            }
        }
        {   /* a flash part fm1_flash_id.h does not know (DevOps P2): said at power-on and on a save of the set */
            uint8_t ok0 = flash_ok, sh = lnp_show;
            flash_ok = 0, lnp_show = 0;
            ui.msg[0] = 0;
            lnp_boot();
            CHECK(strcmp(ui.msg, "UNKNOWN FLASH: NO SAVES") == 0 && ui.msg_t == 255, "no flash: said at power-on (%s)", ui.msg);
            ui.msg[0] = 0;
            lnp_set_save();
            CHECK(strcmp(ui.msg, "UNKNOWN FLASH: NO SAVES") == 0 && fl_erases + fl_progs == w, "no flash: a set save says it");
            flash_ok = ok0;
            lnp_boot();
            lnp_show = sh;
        }
        lnp_show = 0, lnp_scene = 0;
    }

    {                                                    /* 50: the favourites (QA RB-1: SLOOP's backup left them out) */
        uint16_t f0[FAV_N], f1[FAV_N], got[FAV_N];
        uint32_t k;
        memcpy(f0, fav, sizeof f0);
        CHECK(bk_list() && list_has[50] && list_len[50] == 32u, "LIST: 50, the favourites, 32 B");
        for (k = 0; k < FAV_N; k++) f1[k] = FAV_NONE;
        f1[0] = 3u, f1[1] = (uint16_t)(FAV_USER | 2u);
        CHECK(bk_put(50, (const uint8_t *)f1, sizeof f1) == 0u && fav[0] == 3u && fav[1] == (FAV_USER | 2u) && !fav_dirty,
              "PUT 50: the favourites taken and written");
        {
            side_rec_t r;                                /* (as at power-on: persist_boot reads the side record) */
            CHECK(st_side_load(OBJ_SETTINGS, &r, sizeof r) == 0 && r.fav[0] == 3u && r.fav[1] == (FAV_USER | 2u),
                  "the favourites in the settings' side record (power-on)");
        }
        CHECK(bk_list() && bk_get(50, (uint8_t *)got, sizeof got) == sizeof got && !memcmp(got, f1, sizeof got), "GET 50: the same");
        f1[2] = 9999u;
        CHECK(bk_put(50, (const uint8_t *)f1, sizeof f1) == 2u && fav[2] == FAV_NONE, "PUT 50, a sound that is not: rc 2");
        f1[2] = FAV_NONE;
        lnp_show = 1;
        CHECK(bk_put(50, (const uint8_t *)f0, sizeof f0) == 6u, "PUT 50 in SHOW: rc 6");
        lnp_show = 0;
        CHECK(bk_put(50, (const uint8_t *)f0, sizeof f0) == 0u && !memcmp(fav, f0, sizeof f0), "PUT 50: back as they were");
    }
    {                                                    /* (2.5) 99, the banks' tunings; 100, the user's kits */
        static uint8_t t0[LNP_DTW_BLK], t1[LNP_DTW_BLK + 1], u0[LNP_UKT_BLK], u1[LNP_UKT_BLK + 1], bkb[LNP_BANK_LEN];
        uint32_t i, k, b0 = lnp_cur, r, kt = drum_kit(), id = LNP_BK_SET + 1u + b0 / LNP_PER_BANK, rnd = 7;
        CHECK(b0 != LNP_NONE && bk_list() && list_has[99] && list_len[99] == 484u && list_has[100] && !list_len[100],
              "LIST: 99, 484 B; 100 there with 0 B: no kit");
        /* a kit, a bank tuned and saved */
        memset(lnp_ukt[2], 0, LNP_UKT_SZ);
        lnp_ukt[2][0] = LNP_UKT_USED, lnp_ukt[2][1] = 1, lnp_ukt[2][2] = LNP_UKT_VER, memcpy(lnp_ukt[2] + LNP_UKT_NAME, "909MIX", 6);
        for (i = 0; i < 16u; i++)
            lnp_ukt[2][LNP_UKT_DR + 3u * i] = (uint8_t)i, lnp_ukt[2][LNP_UKT_DR + 3u * i + 2u] = (uint8_t)(-(int)i % 12);
        TDRUM->p[P_E0] = (int16_t)(DRUM_UKT + 2u), frames(2);
        drum_tune[3] = 2, drum_dec[3] = -1, frames(2);
        CHECK(!lnp_put(b0, 1), "the bank saved");
        settings_save();
        lnp_load_now(b0), frames(2);
        r = lnp_dtw_row;
        CHECK(r && drum_tune[3] == 2 && bk_list() && list_len[100] == 968u, "LIST: 100, 968 B (row %u)", r);
        CHECK(bk_get(99, t0, 484) == 484u && !memcmp(t0, "DTW2", 4) && t0[4 + r - 1u] == DRUM_UKT + 3u, "GET 99: DTW2, the bank's row its kit's");
        CHECK(bk_get(100, u0, 968) == 968u && !memcmp(u0, "UKT1\x10\x3c\0", 8) && !memcmp(u0 + 8 + 120, lnp_ukt[2], 60), "GET 100: UKT1, 16, 60");
        CHECK(bk_get(id, bkb, LNP_BANK_LEN) == LNP_BANK_LEN, "GET the banks");
        /* another unit: neither. 100, the banks, 99: all as it was */
        memset(lnp_ukt, 0, sizeof lnp_ukt), memset(lnp_dtw_kit, 0, sizeof lnp_dtw_kit), memset(lnp_dtw_v, 0, sizeof lnp_dtw_v);
        lnp_dtw_row = 0;
        CHECK(!bk_put(100, u0, 968) && !memcmp(lnp_ukt[2], u0 + 128, 60), "PUT 100: the kits back");
        CHECK(!bk_put(id, bkb, LNP_BANK_LEN), "PUT the banks");
        frames(2);
        CHECK(!lnp_dtw_row && !drum_tune[3], "the banks before 99: not tuned yet");
        CHECK(!bk_put(99, t0, 484), "PUT 99");
        frames(2);
        CHECK(lnp_dtw_row == r && drum_kit() == DRUM_UKT + 2u && drum_tune[3] == 2 && drum_dec[3] == -1, "PUT 99: the bank as tuned, loaded again");
        /* (criterion 20) 99 before the banks: the next write of the settings frees its rows: the order is the editor's */
        memset(lnp_ukt, 0, sizeof lnp_ukt);
        dsu_boot(), lnp_dtw_sane();                      /* (from flash) */
        CHECK(!memcmp(lnp_ukt[2], u0 + 128, 60) && lnp_dtw_kit[r - 1u] == DRUM_UKT + 3u && lnp_dtw_v[r - 1u][3] == (2u | 7u << 4), "both in flash");
        /* wrong: rc 2, nothing taken */
        memcpy(t1, t0, 484), memcpy(u1, u0, 968);
        t1[4 + 5] = 9, u1[8 + 60] = LNP_UKT_USED, u1[8 + 62] = 1;
        t1[3] = '1', u1[4] = 15;
        CHECK(bk_put(99, t1, 484) == 2u && bk_put(100, u1, 968) == 2u, "99 not DTW2, 100 of 15 kits: rc 2");
        t1[3] = '2', u1[4] = 16;
        CHECK(bk_put(99, t1, 483) == 2u && bk_put(99, t1, 485) == 2u && bk_put(99, t1, 0) == 2u && bk_put(100, u1, 967) == 2u &&
                  bk_put(100, u1, 969) == 2u, "a length more, less: rc 2");
        CHECK(bk_get(99, t1, 484) == 0u, "(GET after a PUT: LIST first)");
        CHECK(bk_list() && bk_get(99, t1, 484) == 484u && !memcmp(t1, t0, 484) && bk_get(100, u1, 968) == 968u && !memcmp(u1, u0, 968),
              "nothing taken");
        lnp_show = 1;
        CHECK(bk_put(99, t0, 484) == 6u && bk_put(100, u0, 968) == 6u, "in SHOW: rc 6");
        lnp_show = 0, song.playing = 1;
        CHECK(bk_put(99, t0, 484) == 3u && bk_put(100, u0, 968) == 3u, "playing: rc 3");
        song.playing = 0;
        /* a row of a kit past K16: freed; a kit's values out of range: mended */
        memcpy(t1, t0, 484), t1[4 + (r - 1u)] = 63;
        CHECK(!bk_put(99, t1, 484) && !lnp_dtw_kit[r - 1u] && !lnp_dtw_row, "a row of kit 63: free");
        memcpy(u1, u0, 968), u1[8 + 120 + 12] = 77;
        CHECK(!bk_put(100, u1, 968) && lnp_ukt[2][12] == 1u, "FROM 77: the origin's");
        for (k = 0; k < 60u; k++) {                      /* any bytes */
            for (i = 4; i < 484u; i++)
                rnd = rnd * 1664525u + 1013904223u, t1[i] = (uint8_t)(rnd >> 24);
            for (i = 8; i < 968u; i++)
                rnd = rnd * 1664525u + 1013904223u, u1[i] = (uint8_t)(rnd >> 24);
            for (i = 0; i < 16u; i++)
                u1[8 + 60 * i] = LNP_UKT_USED, u1[9 + 60 * i] &= 63u, u1[10 + 60 * i] = 1;
            CHECK(!bk_put(99, t1, 484) && !bk_put(100, u1, 968), "any bytes: taken, mended");
            for (i = 0; i < 32u; i++)
                CHECK(lnp_dtw_kit[i] <= DRUM_KITS, "a row's kit in range");
            drum_on(35u + k % 47u, 100), frames(1);
        }
        CHECK(!bk_put(100, u1, 0) && !lnp_ukt_any() && drum_kit() == DRUM_UKT + 2u, "PUT 100, 0 B: no kits; the bank keeps its K");
        CHECK(bk_list() && !list_len[100], "LIST: 100, 0 B again");
        TDRUM->p[P_E0] = (int16_t)kt, memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec), frames(2);
        CHECK(!lnp_put(b0, 1), "(the bank as it was)");
        settings_save();
        lnp_load_now(b0), frames(2);
    }
    {                                                    /* (2.3, QA GLO-M2) 98: GLO's settings in song.g: CLICK TUNE DUCK */
        uint8_t got[10], w[10], panel0[sizeof panel];
        int16_t c0 = song.g[G_CLOCK], t0 = song.g[G_TUNE], d0 = song.g[G_DUCK], b0 = song.g[G_BPM];
        CHECK(bk_list() && list_has[98] && list_len[98] == 10u, "LIST: 98, GLO, 10 B");
        song.g[G_CLOCK] = 2, song.g[G_TUNE] = -17, song.g[G_DUCK] = 31;
        CHECK(bk_get(98, got, 10) == 10u && got[0] == 'G' && got[1] == 1u && got[2] == 3u && got[4] == 2u && got[5] == 0u &&
                  (int16_t)(got[6] | got[7] << 8) == -17 && got[8] == 31u, "GET 98: 'G' 1 3, CLICK 2, TUNE -17, DUCK 31");
        song.g[G_CLOCK] = 0, song.g[G_TUNE] = 0, song.g[G_DUCK] = 0, song.g[G_BPM] = 99;
        CHECK(bk_put(98, got, 10) == 0u && song.g[G_CLOCK] == 2 && song.g[G_TUNE] == -17 && song.g[G_DUCK] == 31 &&
                  song.g[G_BPM] == 99, "PUT 98: the three back, nothing else (BPM kept)");
        memcpy(w, got, 10), w[6] = 51, w[7] = 0;
        CHECK(bk_put(98, w, 10) == 2u && song.g[G_TUNE] == -17, "PUT 98, TUNE 51 (out of range): rc 2, nothing taken");
        memcpy(w, got, 10), w[0] = 'X';
        CHECK(bk_put(98, w, 10) == 2u, "PUT 98, not 'G': rc 2");
        CHECK(bk_put(98, got, 8) == 2u, "PUT 98, short: rc 2");
        song.g[G_CLOCK] = c0, song.g[G_TUNE] = t0, song.g[G_DUCK] = d0, song.g[G_BPM] = b0;
        {                                                /* (2.3) PUT 1: the settings, the panel's calibration this unit's */
            uint8_t s1[sizeof(persist_t)];
            persist_t *ps = (persist_t *)s1;
            CHECK(bk_list() && bk_get(1, s1, list_len[1]) == list_len[1] && list_len[1] == sizeof s1, "GET 1: the settings (LIST again: a PUT took the staging RAM)");
            memcpy(panel0, &panel, sizeof panel);
            ps->panel.dir[0] = (int8_t)-ps->panel.dir[0];
            CHECK(bk_put(1, s1, sizeof s1) == 0u && !memcmp(&panel, panel0, sizeof panel),
                  "PUT 1 with another panel: rc 0, this unit's calibration kept");
        }
    }
    {                                                    /* (1.4.1) 96: GLO > SETUP NAMES (lnp_names.h, 4 B). 2.1 (Jim
                                                          * 2026-12-18): no option; written as BANKS (the editor says it
                                                          * the unit's way), an older backup's checked and left */
        uint8_t n1[4] = {LNX_MK, 1, 0, 0}, n0[4] = {LNX_MK, 0, 0, 0}, got[4], bad[4] = {0x31, 0, 0, 0};
        CHECK(bk_list() && list_has[96] && list_len[96] == 4u && !list_has[49], "LIST: 96, NAMES, 4 B (49: none)");
        CHECK(bk_list() && bk_get(96, got, 4) == 4u && !memcmp(got, n1, 4), "GET 96: BANKS (2.1: always)");
        CHECK(bk_put(96, n0, 4) == 0u && lnp_banks == 0u && !fav_dirty, "PUT 96: SONGS (an older backup's): rc 0, left");
        {
            side_rec_t r;
            CHECK(st_side_load(OBJ_SETTINGS, &r, sizeof r) == 0 && r.lnx[0] == LNX_MK && r.lnx[1] == 1u,
                  "NAMES in the settings' side record: BANKS (power-on)");
        }
        CHECK(bk_list() && bk_get(96, got, 4) == 4u && !memcmp(got, n1, 4), "GET 96: BANKS still");
        CHECK(bk_put(96, bad, 4) == 2u, "PUT 96, not NAMES (an old song bank's bytes): rc 2");
        CHECK(bk_put(96, n1, 3) == 2u, "PUT 96, 3 B: rc 2");
        n1[1] = 2;
        CHECK(bk_put(96, n1, 4) == 2u, "PUT 96, NAMES 2: rc 2");
        n1[1] = 1;
        CHECK(bk_put(96, n1, 4) == 0u && lnp_banks == 0u, "PUT 96: BANKS: rc 0");
    }
    {                                                    /* (2.0) 97: GLO > VELO (lnp_vel.h vel_put2, 3 x VEL_NE + 3 B) */
        static uint8_t v0[VEL2_LEN], v1[VEL2_LEN], got[VEL2_LEN];
        uint32_t L = 3u * VEL_NE + 3u, e, n_old;
        CHECK(bk_list() && list_has[97] && list_len[97] == L, "LIST: 97, VELO, %u B", (unsigned)L);
        CHECK(bk_get(97, v0, L) == L && v0[0] == VEL2_MK && v0[1] == VEL_NE, "GET 97: this unit's curves");
        memcpy(v1, v0, L);
        v1[2u + 3u * 4u] = VC_SOFT, v1[3u + 3u * 4u] = 20u, v1[4u + 3u * 4u] = 110u;   /* engine 4 */
        v1[2u + 3u * VEL_DRUMS] = VC_FIXED, v1[3u + 3u * VEL_DRUMS] = 90u;              /* the drums */
        v1[L - 1u] = vel_sum(v1, L - 1u);
        CHECK(bk_put(97, v1, L) == 0u && !fav_dirty && vel_c[4] == VC_SOFT && vel_lo[4] == 20u && vel_hi[4] == 110u &&
                  vel_c[VEL_DRUMS] == VC_FIXED && vel_map_e(VEL_DRUMS, 5u) == 90u && vel_map_e(4u, 127u) == 110u,
              "PUT 97: taken at once (the next note plays it) and written");
        {
            side_rec_t r;                                /* (as at power-on) */
            CHECK(st_side_load(OBJ_SETTINGS, &r, sizeof r) == 0 && !memcmp(r.vel2, v1, L),
                  "VELO in the settings' side record (power-on)");
        }
        CHECK(bk_list() && bk_get(97, got, L) == L && !memcmp(got, v1, L), "GET 97: the same");
        memcpy(got, v1, L), got[L - 1u] ^= 1u;
        CHECK(bk_put(97, got, L) == 2u && vel_c[4] == VC_SOFT, "PUT 97, a wrong sum: rc 2, nothing taken");
        memcpy(got, v1, L), got[2u + 3u * 4u] = VC_N, got[L - 1u] = vel_sum(got, L - 1u);
        CHECK(bk_put(97, got, L) == 2u && vel_c[4] == VC_SOFT, "PUT 97, a CURVE that is not: rc 2");
        memcpy(got, v1, L), got[3u + 3u * 4u] = 0u, got[L - 1u] = vel_sum(got, L - 1u);
        CHECK(bk_put(97, got, L) == 2u && vel_lo[4] == 20u, "PUT 97, MIN 0: rc 2");
        CHECK(bk_put(97, v1, L - 3u) == 2u, "PUT 97, its count and its length not agreeing: rc 2");
        n_old = VEL_NE - 2u;                             /* another unit's firmware with 2 engines less: its engines, */
        got[0] = VEL2_MK, got[1] = (uint8_t)n_old;      /* its last curve the drums' */
        for (e = 0; e < n_old; e++)
            got[2u + 3u * e] = VC_HARD, got[3u + 3u * e] = 30u, got[4u + 3u * e] = 100u;
        got[3u + 3u * (n_old - 1u)] = 7u;
        got[2u + 3u * n_old] = vel_sum(got, 2u + 3u * n_old);
        CHECK(bk_put(97, got, 3u * n_old + 3u) == 0u && vel_c[0] == VC_HARD && vel_lo[VEL_DRUMS] == 7u &&
                  vel_c[NENGINES - 1u] == v1[2u + 3u * (NENGINES - 1u)],
              "PUT 97 with fewer engines: theirs and the drums taken, the rest kept");
        lnp_show = 1;
        CHECK(bk_put(97, v0, L) == 6u, "PUT 97 in SHOW: rc 6");
        lnp_show = 0;
        e = bk_put(97, v0, L);
        CHECK(e == 0u && bk_list() && bk_get(97, got, L) == L && !memcmp(got, v0, L), "PUT 97: back as they were (rc %u)",
              (unsigned)e);
    }
    {                                                    /* (1.0) 52..: USER's banks (1.4: "UPB3", 42 records of 90 B) */
        static up_bank_t ub, got;
        uint32_t id = LNP_BK_UB0 + 1u;                   /* bank 1: U43..U84 */
        CHECK(up_store(50, "BANK TEST") == 0 && up_used(50), "USER: U51 stored");
        CHECK(bk_list() && list_has[id] && list_len[id] == sizeof ub && list_has[LNP_BK_UB0 + UP_NBANK - 1u] &&
                  !list_has[LNP_BK_UB0 + UP_NBANK] && list_len[LNP_BK_UB0] == 0u,
              "LIST: the USER banks, 1 stored (%u), 0 empty", (unsigned)list_len[id]);
        CHECK(bk_get(id, (uint8_t *)&ub, sizeof ub) == sizeof ub && ub.r[8].used && !memcmp(ub.r[8].name, "BANK TEST", 9),
              "GET: U51 is record 8 of bank 1");
        memcpy(&got, &ub, sizeof got);
        memcpy(got.r[9].name, "\x01" "BAD", 4), got.r[9].used = ub.r[8].used, got.r[9].ver = ub.r[8].ver;
        CHECK(bk_put(id, (const uint8_t *)&got, sizeof got) == 2u && up_used(50) && !up_used(51), "PUT: a bad name, rc 2");
        CHECK(bk_put(id, (const uint8_t *)&ub, sizeof ub - 1u) == 2u, "PUT: short, rc 2");
        memset(&got, 0, sizeof got);
        CHECK(bk_put(id, (const uint8_t *)&got, sizeof got) == 2u && up_used(50), "PUT: no UPB3 magic (1.0's layout), rc 2");
        got.magic = UP_BANK3_MAGIC;
        got.r[0] = ub.r[8];
        TSEL->user = 51u;
        CHECK(bk_put(id, (const uint8_t *)&got, sizeof got) == 0u && up_used(42) && !up_used(50) && TSEL->user == 0u,
              "PUT: U43 taken, U51 gone (the track's tag too)");
        CHECK(bk_put(id, (const uint8_t *)&ub, sizeof ub) == 0u && up_used(50) && !up_used(42), "PUT: back as read");
    }
    {   /* (1.1, Web Developer W-5) the editor keeps an edited song sound as a USER sound: the song's bank sent with the
         * sound's user = slot + 1; the loaded song plays it, and a save keeps it */
        static lnp_csong_t sb[LNP_PER_BANK];
        uint32_t k = lnp_cur, b, n, t;
        CHECK(k < LNP_SONGS, "W-5: a song loaded (%u)", k);
        b = k / LNP_PER_BANK;
        t = 0;
        n = lnp_tsnd[t];
        bk_list();
        CHECK(n < LNP_SND && bk_get(LNP_BK_SET + 1u + b, (uint8_t *)sb, sizeof sb) == sizeof sb, "W-5: its bank read");
        CHECK(sb[k % LNP_PER_BANK].ver == LNP_VER5, "W-5: the song as 2.0 keeps it (v5)");
        ((lnp_c5song_t *)sb)[k % LNP_PER_BANK].pl[n].rlo = 51u;   /* (U51, stored above: 2.0's USER reference) */
        ((lnp_c5song_t *)sb)[k % LNP_PER_BANK].pl[n].rhi = 0x80u;
        CHECK(bk_put(LNP_BK_SET + 1u + b, (const uint8_t *)sb, sizeof sb) == 0u, "W-5: PUT the bank");
        CHECK(lnp_cur == k && trk[t].user == 51u && lnp_su(&lnp_song(k)->snd[n]) == 51u,
              "W-5: the song plays U51 (track user %u, stored %u)", trk[t].user, lnp_su(&lnp_song(k)->snd[n]));
        CHECK(lnp_put(k, 1) != 2 && lnp_su(&lnp_song(k)->snd[n]) == 51u, "W-5: saved again: still U51 (%u)",
              lnp_su(&lnp_song(k)->snd[n]));
        lnp_load_now(k);
        CHECK(trk[t].user == 51u, "W-5: loaded again: U51 (%u)", trk[t].user);
        {   /* the other order: the song first (its USER sound not there yet), then the USER bank */
            static up_bank_t ub1, none;
            uint32_t id = LNP_BK_UB0 + 1u;
            bk_list();
            CHECK(bk_get(id, (uint8_t *)&ub1, sizeof ub1) == sizeof ub1, "W-5: USER bank 1 read");
            memset(&none, 0, sizeof none);
            none.magic = UP_BANK3_MAGIC;
            CHECK(bk_put(id, (const uint8_t *)&none, sizeof none) == 0u && !up_used(50) && trk[t].user == 0u,
                  "W-5: U51 gone, the track plays its engine's INIT (1.4.1)");
            CHECK(bk_put(id, (const uint8_t *)&ub1, sizeof ub1) == 0u && up_used(50) && trk[t].user == 51u,
                  "W-5: U51 sent after the song: the song plays it (%u)", trk[t].user);
        }
    }

    {   /* (2.0, coordinator 2026-12-16) a backup from a unit with REZO (26; LNP_CUERPO 0 here): its sounds PHYS, said */
        static up_bank_t ub, got;
        static lnp_csong_t sb[LNP_PER_BANK], sv[LNP_PER_BANK];
        uint32_t id = LNP_BK_UB0 + 1u, k, i, sid = 0, si = 0, found = 0;
        bk_list();
        CHECK(bk_get(id, (uint8_t *)&ub, sizeof ub) == sizeof ub && ub.r[8].used, "REZO: USER bank 1 read (U51)");
        memcpy(&got, &ub, sizeof got);
        got.r[8].engine = ENGI_CUERPO;
        ui.msg[0] = 0;
        CHECK(bk_put(id, (const uint8_t *)&got, sizeof got) == 0u && up_used(50) && up_crec(50)->engine == ENGI_PHYS &&
                  !memcmp(up_crec(50)->name, "BANK TEST", 9),
              "REZO: a USER sound of REZO taken as PHYS, its name kept (engine %u)", up_crec(50)->engine);
        CHECK(!strcmp(ui.msg, "REZO -> PHYS: 1"), "REZO: said (%s)", ui.msg);
        CHECK(bk_put(id, (const uint8_t *)&ub, sizeof ub) == 0u && up_crec(50)->engine == ub.r[8].engine, "REZO: USER put back");
        for (k = 0; k < LNP_BANKS && !found; k++) {
            bk_list();
            if (bk_get(LNP_BK_SET + 1u + k, (uint8_t *)sb, sizeof sb) != sizeof sb)
                continue;
            for (i = 0; i < LNP_PER_BANK * LNP_SNDS && !found; i++) {   /* (2.0: v5 records; the next place empty) */
                const lnp_c5song_t *c = &((const lnp_c5song_t *)sb)[i / LNP_SNDS];
                const lnp_pl5_t *q = &c->pl[i % LNP_SNDS];
                if (c->used == LNP_USED && c->ver == LNP_VER5 && (q->f & 3u) == 1u && !(q->rhi & 0x80u) &&
                    i % LNP_SNDS + 1u < LNP_SNDS && !c->pl[i % LNP_SNDS + 1u].f)
                    found = 1, sid = k, si = i;
            }
        }
        CHECK(found, "REZO: a song with a factory sound");
        memcpy(sv, sb, sizeof sv);
        {
            lnp_c5song_t *c = &((lnp_c5song_t *)sb)[si / LNP_SNDS];
            uint32_t n = si % LNP_SNDS;
            c->pl[n].rhi = (uint8_t)ENGI_CUERPO, c->pl[n].rlo = 3;
            c->pl[n + 1u].f = 1u, c->pl[n + 1u].rhi = 40, c->pl[n + 1u].rlo = 0;   /* (two: counted) */
            c->pl[n + 1u].level = 0xFFu, c->pl[n + 1u].pan = LNP_PAN_OWN, c->pl[n + 1u].layer = 0;
        }
        ui.msg[0] = 0;
        CHECK(bk_put(LNP_BK_SET + 1u + sid, (const uint8_t *)sb, sizeof sb) == 0u, "REZO: a song bank with REZO taken (rc 0)");
        bk_list();
        {
            const lnp_c5song_t *c = &((const lnp_c5song_t *)sb)[si / LNP_SNDS];
            uint32_t n = si % LNP_SNDS;
            CHECK(bk_get(LNP_BK_SET + 1u + sid, (uint8_t *)sb, sizeof sb) == sizeof sb && c->pl[n].rhi == ENGI_PHYS &&
                      c->pl[n].rlo == eng_init_pi(ENGI_PHYS) && c->pl[n + 1u].rhi == ENGI_PHYS,
                  "REZO: its sound stored as PHYS's INIT, an engine 40 too");
        }
        CHECK(!strcmp(ui.msg, "NEW ENGINE -> PHYS: 2") || !strcmp(ui.msg, "REZO -> PHYS: 2"), "REZO: said, 2 (%s)", ui.msg);
        CHECK(bk_put(LNP_BK_SET + 1u + sid, (const uint8_t *)sv, sizeof sv) == 0u, "REZO: the song bank put back");
    }

    {   /* (1.4, Web Developer) TRACK_PUT 101: track 0's sound (TRACK_DUMP) onto track 1 in one message; the drum track, a
         * short frame, an engine there is not: rc 1; SHOW as TRACK_PARAM (RAM only) */
        static uint8_t a1[3 + 2 * P_COUNT];
        uint32_t i, ok = 1;
        a1[0] = 0;
        ed(ED_TRACK_DUMP, a1, 1);
        CHECK(rx_last[4] == ED_TRACK_DUMP && rx_last[5] == 0, "TRACK_PUT: track 0 dumped");
        memcpy(a1, rx_last + 5, 3 + 2 * P_COUNT);
        a1[0] = 1;
        trk[1].user = 7;
        lnp_show = 1;
        ed(101, a1, sizeof a1);
        lnp_show = 0;
        for (i = 0; i < P_COUNT; i++)
            ok &= trk[1].p[i] == trk[0].p[i];
        CHECK(rx_last[4] == 101 && rx_last[5] == 1 && rx_last[6] == 0 && ok && trk[1].eng_req == trk[0].eng_req &&
                  trk[1].preset == trk[0].preset && trk[1].user == 0u, "TRACK_PUT: track 1 plays track 0's sound, in SHOW too");
        {   /* (2.6, the Auditor's A2) an engine's own values: dumped, put, one by one, pushed; an old USER sound's converted */
            static uint8_t a2[4 + 2 * P_NALL], b2[4];
            int16_t def[P_NALL], w[P_NALL];
            uint32_t e2 = ENGI_BLADE, j;
            set_engine_of(&trk[0], e2);
            apply_preset_to(&trk[0], 0);
            for (i = 0; i < 400u; i++) { engine_block(&trk[0]); }
            trk[0].p[P_X0 + 2] = (int16_t)(trk[0].p[P_X0 + 2] ? 0 : 33);
            a2[0] = 0;
            ed(ED_TRACK_DUMP, a2, 1);
            memcpy(a2, rx_last + 5, 3 + 2 * P_NALL);
            a2[0] = 1;
            ed(101, a2, 3 + 2 * P_NALL);
            for (ok = 1, i = 0; i < P_NALL; i++)
                ok &= trk[1].p[i] == trk[0].p[i];
            CHECK(rx_last[6] == 0 && ok, "TRACK_PUT: the engine's own values too");
            ed(101, a2, 3 + 2 * P_COUNT);
            preset_x(w, e2, 0);
            for (ok = 1, i = P_X0; i < P_NALL; i++)
                ok &= trk[1].p[i] == w[i];
            CHECK(rx_last[6] == 0 && ok, "TRACK_PUT without them: its preset's");
            a2[3 + 2 * P_COUNT] = 1;
            ed(101, a2, 4 + 2 * P_COUNT);
            up_defs(e2, def);
            for (i = 0; i < P_COUNT; i++)
                w[i] = trk[0].p[i];
            up_xvals(e2, 0, 0, w, def);
            up_clampv(e2, w);
            for (ok = 1, j = i = 0; i < P_NALL; i++)
                ok &= trk[1].p[i] == w[i], j += w[i] != trk[0].p[i];
            CHECK(rx_last[6] == 0 && ok && j, "TRACK_PUT, a sound of before 2.6: converted as the unit does (%u differ)", (unsigned)j);
            b2[0] = 1, b2[1] = P_X0 + 2, b2[2] = (8192 + 21) & 127, b2[3] = (8192 + 21) >> 7;
            ed(ED_TRACK_PARAM, b2, 4);
            CHECK(trk[1].p[P_X0 + 2] == 21, "TRACK_PARAM: one of them (%d)", trk[1].p[P_X0 + 2]);
            b2[1] = P_NALL;
            ed(ED_TRACK_PARAM, b2, 4);
        }
        a1[2] = 127;                                    /* (Auditor 1.4 M1) a preset the engine has not: 0 */
        ed(101, a1, sizeof a1);
        CHECK(rx_last[6] == 0 && ENGINES[a1[1]]->npresets < 127u && trk[1].preset == 0u, "TRACK_PUT: preset 127 -> 0 (%u)",
              (unsigned)trk[1].preset);
        ed(101, a1, sizeof a1 - 1u);
        CHECK(rx_last[5] == 1 && rx_last[6] == 1, "TRACK_PUT: a short frame, rc 1");
        a1[0] = TRK_DRUM;
        ed(101, a1, sizeof a1);
        CHECK(rx_last[5] == TRK_DRUM && rx_last[6] == 1, "TRACK_PUT: the drum track, rc 1");
        a1[0] = 1, a1[1] = NENGINES;
        ed(101, a1, sizeof a1);
        CHECK(rx_last[6] == 1, "TRACK_PUT: an engine there is not, rc 1");
    }
    {   /* STATE (lnp_state.c, web/app/STATE.txt v1): GET, WATCH and its pushes (a field changed, 33 ms apart), the
         * watch's end (10 s without a request), UNWATCH; a sub it does not know: rc 1 */
        uint8_t a1[1];
        int16_t f0 = song.g[G_FILT];
        usb.config = 1;
        a1[0] = 0;
        ed(99, a1, 1);
        CHECK(rx_n == 5 + 2 + 28 + 1 && rx_last[4] == 99 && rx_last[5] == 0 && rx_last[6] == 0 && rx_last[7] == 1 &&
                  rx_last[7 + 4] == (lnp_cur == LNP_NONE ? 127 : lnp_cur) && rx_last[7 + 14] == song.g[G_FILT] + 64 &&
                  rx_last[7 + 11] == (song.g[G_BPM] & 127) && rx_last[7 + 12] == (song.g[G_BPM] >> 7),
              "STATE GET: sub 0, rc 0, 28 bytes (%u)", (unsigned)rx_n);
        CHECK(rx_last[7 + 21] == (lnp_place < 16u ? lnp_place : 127u) && rx_last[7 + 22] == (lnp_cur == LNP_NONE ? 0u :
              lnp_nsounds()) && rx_last[7 + 23] == (uint8_t)(lnp_drums_muted() != 0),
              "STATE GET (2.0): the chosen place %u, %u sounds, the drums", rx_last[7 + 21], rx_last[7 + 22]);
        if (lnp_cur != LNP_NONE && lnp_nsounds() >= 2u) {   /* (2.0: another chosen, the drums muted: pushed) */
            uint32_t p1 = lnp_place_of(1), dm = (uint32_t)lnp_drums_muted();
            a1[0] = 1;
            ed(99, a1, 1);
            rx_n = 0;
            lnp_play_place(p1);
            lnp_drums_mute(!dm);
            fm1_ms += 50; ed_service(); rx_take();
            CHECK(rx_n == 5 + 28 + 1 && rx_last[4] == 100 && rx_last[5 + 21] == p1 && rx_last[5 + 23] == !dm,
                  "STATE (2.0): a sound chosen, the drums muted: pushed (%u, %u)", rx_last[5 + 21], rx_last[5 + 23]);
            lnp_drums_mute((int)dm);
            lnp_play_place(lnp_place_of(0));
            a1[0] = 2;
            ed(99, a1, 1);
            a1[0] = 0;
        }
        a1[0] = 1;
        ed(99, a1, 1);
        CHECK(rx_last[4] == 99 && rx_last[5] == 1 && rx_last[6] == 0 && lnp_sv_on, "STATE WATCH: on, the state now");
        rx_n = 0;
        fm1_ms += 50; ed_service(); rx_take();
        CHECK(rx_n == 0, "STATE WATCH: nothing changed, nothing pushed");
        song.g[G_FILT] = 30 - 64;
        fm1_ms += 50; ed_service(); rx_take();
        CHECK(rx_n == 5 + 28 + 1 && rx_last[4] == 100 && rx_last[5 + 14] == 30, "STATE: FILTER moved, pushed (cmd 100)");
        rx_n = 0;
        song.g[G_FILT] = 31 - 64;
        fm1_ms += 10; ed_service(); rx_take();
        CHECK(rx_n == 0, "STATE: 10 ms after a push, not yet");
        fm1_ms += 30; ed_service(); rx_take();
        CHECK(rx_n && rx_last[5 + 14] == 31, "STATE: 33 ms after, pushed");
        fm1_ms += 10001; song.g[G_FILT] = 32 - 64; rx_n = 0;
        ed_service(); rx_take();
        CHECK(rx_n == 0 && !lnp_sv_on, "STATE: 10 s without a request, the watch ends");
        ed(99, a1, 1);
        a1[0] = 2;
        ed(99, a1, 1);
        CHECK(rx_n == 5 + 2 + 1 && rx_last[5] == 2 && rx_last[6] == 0 && !lnp_sv_on, "STATE UNWATCH: rc 0, off");
        a1[0] = 5;
        ed(99, a1, 1);
        CHECK(rx_last[5] == 5 && rx_last[6] == 1, "STATE, a sub it does not know: rc 1");
        song.g[G_FILT] = f0;
    }
    {   /* STATE sub 3 SCREEN (0.6, the app's help): the manual's names of the screens */
        static const struct { const char *title; uint32_t fam; uint32_t dp; const char *want; } SC[] = {
            {"PARTS", FAM_SAVE, 0, "PARTS"}, {"BANK PRESETS", FAM_SAVE, 0, "BANK PRESETS"},   /* (2.1: SOUNDS is PLACES; 2.2: BANK PRESETS) */ {"EDIT 1", FAM_EDIT, 0, "EDIT 1"},
            {"FILTER", FAM_EDIT, 0, "FILTER (EDIT)"}, {"FILTER", FAM_FX, 0, "FILTER (FX)"},
            {"GLOBAL", FAM_GLO, 0, "CLICK + SYNC"}, {"REMOTE", FAM_GLO, 0, "REMOTE MAP"}, {"SETUP", FAM_GLO, 0, "DEVICE SETUP"},
            {"TRACKS", FAM_TRK, 0, "MIX"}, {"DRUMS", FAM_TRK, 1, "KIT"}, {"DRUMS", FAM_TRK, 2, "DRUM"},
            {"DRUMS", FAM_TRK, 0, "GRID"}, {"GROOVES", FAM_SAVE, 0, "GROOVE"},   /* (2.0.1, AP-4: the 2.0 names) */
            {"PART LINK", FAM_SAVE, 0, "LAYER"}, {"PART DRUMS", FAM_SAVE, 0, "DRUMS"},   /* (2.1: its title, DRUMS 4/6) */
            {"BANK", FAM_SAVE, 0, "BANK"}, {"NAME", FAM_SAVE, 0, "NAME"}, {"BANKS", FAM_SAVE, 0, "BANKS"},
            {"BANK ORDER", FAM_SAVE, 0, "BANK ORDER"}, {"ALL PRESETS", FAM_SAVE, 0, "ALL PRESETS"}};   /* (2.2: was PRESETS) */
        uint8_t a1[1] = {3}, pg0 = ui.page, hm = ui.home, st = lnp_stage, sh = lnp_show, sl = lnp_show_list, dp = drum_page;
        uint32_t i, j;
        char why[48];
        ui.home = 0, lnp_show = 0, lnp_show_list = 0, lnp_parts_on = 0;   /* (2.0: no parts; LAYER is the song's) */
        for (i = 0; i < sizeof SC / sizeof SC[0]; i++) {
            lnp_stage = 0, ui.menu = 0;
            for (j = 0; j < NPAGES && (PAGES[j].fam != SC[i].fam || strcmp(PAGES[j].title, SC[i].title)); j++)
                ;
            ui.page = (uint8_t)j, drum_page = (uint8_t)SC[i].dp;
            ed(99, a1, 1);
            snprintf(why, sizeof why, "%s", (const char *)rx_last + 7);
            CHECK(j < NPAGES && rx_last[5] == 3 && rx_last[6] == 0 && !strcmp(why, SC[i].want) && rx_n == 5 + 2 + strlen(why) + 1 + 1,
                  "SCREEN: %s (%s)", SC[i].want, why);
        }
        lnp_stage = 1;
        ed(99, a1, 1);
        CHECK(!strcmp((const char *)rx_last + 7, "STAGE"), "SCREEN: STAGE");
        lnp_show = 1;
        ed(99, a1, 1);
        CHECK(!strcmp((const char *)rx_last + 7, "SHOW STAGE"), "SCREEN: SHOW STAGE");
        lnp_show_list = 1;
        ed(99, a1, 1);
        CHECK(!strcmp((const char *)rx_last + 7, "SHOW BANK ORDER"), "SCREEN: SHOW BANK ORDER (2.2; 2.1 SHOW BANK LIST, "
              "SHOW SETLIST before)");
        ui.menu = 1;
        ed(99, a1, 1);
        CHECK(!strcmp((const char *)rx_last + 7, "MENU"), "SCREEN: MENU");
        ui.menu = 0, ui.page = pg0, ui.home = hm, lnp_stage = st, lnp_show = sh, lnp_show_list = sl, drum_page = dp, lnp_parts_on = 1;
    }

    printf("lnp_bk: %s\n", fails ? "FAILED" : "ok");
    /* (2.8) SOUND_VER (103): the ten J- engines by name, each one this firmware has, and GLIDE (the glide's law, not an
     * engine), the Yei Edition's numbers (0.7.7: J-PRO at 2); an argument: not answered */
    {
        uint32_t p = 7, n, e, got = 0;
        ed(103, 0, 0);
        CHECK(rx_n > 8 && rx_last[4] == 103 && rx_last[5] == 1 && rx_last[6] == 11, "SOUND_VER answers ten engines and GLIDE (%u %u %u)",
              (unsigned)rx_last[4], (unsigned)rx_last[5], (unsigned)rx_last[6]);
        for (n = 0; n < rx_last[6] && p < rx_n; n++) {
            const char *nm = (const char *)rx_last + p;
            for (e = 0; e < NENGINES && strcmp(ENGINES[e]->name, nm); e++)
                ;
            CHECK(e < NENGINES || !strcmp(nm, "GLIDE"), "SOUND_VER: %s is an engine of this firmware, or GLIDE", nm);
            if (!strcmp(nm, "J-PRO"))
                CHECK(rx_last[p + 6] == 2u, "SOUND_VER: J-PRO is at 2 (%u)", (unsigned)rx_last[p + 6]);
            p += (uint32_t)strlen(nm) + 1u;
            CHECK(rx_last[p] == JE_SOUND_VER[n].ver && rx_last[p] >= 1u, "SOUND_VER: %s is at %u", nm, (unsigned)rx_last[p]);
            p++, got++;
        }
        CHECK(got == 11u && rx_last[p] == 0xF7, "SOUND_VER: eleven read, the frame ends after them (%u)", (unsigned)got);
        {
            uint8_t one = 0;
            rx_n = 0;
            ed(103, &one, 1);
            CHECK(!rx_n || rx_last[4] != 103 || rx_last[5] != 1, "SOUND_VER with an argument is not answered as a list");
        }
    }
    return fails ? 1 : 0;
}
