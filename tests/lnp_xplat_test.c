/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.0: one LIVEnPERF on several platforms. Songs, USER sounds, the setlist and the favourites made on one
 * (the FM-1, the SMK-37, the VIBE's capabilities) and moved through the editor's backup (BK_LIST / BK_GET there, BK_PUT
 * here, as the web editor's "Move to another unit" does: the objects the unit lists) load and sound the same on the others.
 * Built once per platform (tests/run_tests.sh):
 *   lnp_xplat make OUT.bk OUT.fp      makes the content, writes the backup and its fingerprint
 *   lnp_xplat take IN.bk OUT.fp       a fresh unit: the backup restored, then its fingerprint
 * then the fingerprints are compared. The fingerprint, per song of the setlist: its name, tempo, swing, and per track its
 * engine, preset, USER slot and every parameter, and a hash of what it plays (three notes on the PLAY channel). The
 * unit's own maps (pedal, remote, MIDI channels, faders) ride along in object 40 and are not compared. */
#define LNP_PARTS_KEEP 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_xplat: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void frames(uint32_t n) { while (n--) { fm1_ms += 16; ui_frame(); lnp_poll(); } }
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
static uint32_t list_len[128];
static uint8_t list_has[128];
static int bk_list(void)
{
    uint32_t i, n, p = 7;
    ed(ED_BK_LIST, 0, 0);
    memset(list_has, 0, sizeof list_has);
    if (rx_n < 8 || rx_last[4] != ED_BK_LIST || rx_last[5])
        return -1;
    n = rx_last[6];
    for (i = 0; i < n && p + 11 <= rx_n; i++, p += 11)
        list_has[rx_last[p] & 127u] = 1, list_len[rx_last[p] & 127u] = r35(rx_last + p + 1);
    return (int)n;
}
static uint32_t bk_get(uint32_t id, uint8_t *out, uint32_t len)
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
static uint32_t bk_put(uint32_t id, const uint8_t *p, uint32_t len)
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
        ed(ED_BK_PUT, a, n);
        if (rx_n < 9 || rx_last[7])
            return rx_n < 9 ? 98u : rx_last[7];
    }
    a[0] = 2; a[1] = (uint8_t)id;
    ed(ED_BK_PUT, a, 2);
    return rx_n < 9 ? 97u : rx_last[7];
}

/* the objects the editor moves (web/editor/js/backup.js MOVE_KEYS: sounds, songs), in its order: the sounds before the
 * songs that use them, the pattern bank before the songs, the songs' banks before the setlist */
static int moved(uint32_t id)
{
    return (id >= LNP_BK_UB0 && id < 80u) || id == LNP_BK_FAV || id == LNP_BK_PATS ||
           (id > LNP_BK_SET && id <= LNP_BK_SET + LNP_BANKS) || id == LNP_BK_SET;
}
static uint32_t rank(uint32_t id)
{
    return id >= LNP_BK_UB0 && id < 80u ? 0u : id == LNP_BK_FAV ? 1u : id == LNP_BK_PATS ? 2u : id == LNP_BK_SET ? 4u : 3u;
}

#define XP_HIGH 600u                                  /* a USER slot past the FM-1's (546), on the SMK's (714) */
static void set_sound(uint32_t t, uint32_t eng, uint32_t preset)
{
    set_engine_of(&trk[t], eng);
    apply_preset_to(&trk[t], preset);
    trk[t].engine = trk[t].eng_req;
}
static void name_song(uint32_t k, const char *nm)
{
    lnp_song_t *s = lnp_wget(k);
    memset(s->name, ' ', sizeof s->name);
    memcpy(s->name, nm, strlen(nm));
    CHECK(lnp_wput(k) == 0, "song %u named", k + 1);
}

/* the content: three songs in two banks, a USER sound one of them plays, the setlist, two favourites */
static void make(void)
{
    set_sound(0, 0, 3);                               /* ANALOG */
    set_sound(1, 7, 2);                               /* (an FM engine) */
    trk[1].p[P_E1] = 40;
    set_sound(2, 2, 1);
    TDRUM->p[P_E0] = 3;
    song.g[G_BPM] = 128;
    song.g[G_SWING] = 20;
    CHECK(lnp_put(0, 1) == 0, "song 1 stored");
    name_song(0, "XPLAT ONE");

    lnp_go(0);
    frames(30);
    TSEL->p[P_E2] = 77;
    TSEL->p[P_REL] = 90;
    CHECK(up_store(10, "XP USER") == 0 && up_used(10), "USER U11 stored");
    CHECK(up_load_to(&trk[0], 10) == 0, "U11 on track 1");
    set_sound(2, 4, 0);
    song.g[G_BPM] = 96;
    CHECK(lnp_put(1, 1) == 0, "song 2 stored");
    name_song(1, "XPLAT TWO");

    set_sound(0, 1, 5);
    set_sound(1, 3, 2);
    if (getenv("XP_HIGH") && UP_SLOTS > XP_HIGH) {                         /* (a unit with more USER slots than the FM-1's: one past them) */
        TSEL->p[P_E3] = 33;
        CHECK(up_store(XP_HIGH, "XP HIGH") == 0 && up_load_to(&trk[2], XP_HIGH) == 0, "USER U%u on track 3", XP_HIGH + 1);
    }
    song.g[G_BPM] = 140;
    song.g[G_SWING] = 0;
    CHECK(lnp_put(4, 1) == 0, "song 5 stored");
    name_song(4, "XPLAT FIVE");

    lnp_set.n = 3, lnp_set.slot[0] = 1, lnp_set.slot[1] = 0, lnp_set.slot[2] = 4;
    lnp_set_touch();
    fav[0] = 5, fav[1] = FAV_USER | 10u, fav_dirty = 1;
    if (getenv("XP_HIGH") && UP_SLOTS > XP_HIGH)
        fav[2] = (uint16_t)(FAV_USER | XP_HIGH);
    fm1_ms += 3000;
    frames(10);
}

static uint8_t obj[128][32768];
static uint32_t obj_len[128];
static void save_backup(const char *path)
{
    FILE *f = fopen(path, "wb");
    uint32_t id, n = 0;
    CHECK(bk_list() > 0, "LIST");
    for (id = 0; id < 128; id++)
        if (list_has[id] && moved(id)) {
            uint32_t len = list_len[id];
            CHECK(len <= sizeof obj[0], "object %u: %u B", id, len);
            CHECK(bk_get(id, obj[id], len) == len, "GET %u (%u B)", id, len);
            fwrite(&id, 4, 1, f), fwrite(&len, 4, 1, f), fwrite(obj[id], 1, len, f);
            n++;
        }
    fclose(f);
    CHECK(n >= 5, "objects in the backup: %u", n);
}
static void take_backup(const char *path)
{
    FILE *f = fopen(path, "rb");
    uint32_t id, len, r;
    if (!f) { printf("lnp_xplat: no %s\n", path); exit(2); }
    while (fread(&id, 4, 1, f) == 1 && fread(&len, 4, 1, f) == 1 && id < 128 && len <= sizeof obj[0])
        if (fread(obj[id], 1, len, f) == len)
            obj_len[id] = len, list_has[id] = 2;
    fclose(f);
    for (id = 0; id < 128; id++)
        if (list_has[id] == 2)
            list_has[id] = 0, obj_len[id] |= 0x80000000u;
    bk_list();
    for (r = 0; r < 5; r++)
        for (id = 0; id < 128; id++) {
            uint32_t rc;
            if (!(obj_len[id] & 0x80000000u) || rank(id) != r)
                continue;
            len = obj_len[id] & 0x7FFFFFFFu;
            if (!list_has[id]) {                         /* (a bank this unit has not: the editor leaves it out) */
                printf("lnp_xplat: object %u (%u B) not on this unit: left out\n", id, len);
                continue;
            }
            if (!len)
                continue;                                /* (an empty one is not written: backup.js) */
            rc = bk_put(id, obj[id], len);
            CHECK(rc == 0, "PUT %u (%u B): rc %u", id, len, rc);
            frames(2);
        }
    fm1_ms += 3000;
    frames(10);
}

/* what a song plays: three notes on the PLAY channel, the tracks' output hashed */
static uint32_t play_hash(void)
{
    int32_t o[2 * CTL];
    uint32_t h = 2166136261u, b, i;
    for (b = 0; b < 400; b++) {
        if (b == 10)
            midi_in_event(0x09u | 0x90u << 8 | 60u << 16 | 100u << 24), midi_in_event(0x09u | 0x90u << 8 | 64u << 16 | 90u << 24),
            midi_in_event(0x09u | 0x90u << 8 | 67u << 16 | 80u << 24);
        if (b == 250)
            midi_in_event(0x08u | 0x80u << 8 | 60u << 16), midi_in_event(0x08u | 0x80u << 8 | 64u << 16),
            midi_in_event(0x08u | 0x80u << 8 | 67u << 16);
        mix_block(o, CTL);
        for (i = 0; i < 2 * CTL; i++)
            h = (h ^ (uint32_t)o[i]) * 16777619u;
        if (b % 8u == 0)
            fm1_ms += 3, ui_frame(), lnp_poll();
    }
    return h;
}
static void fingerprint(const char *path)
{
    FILE *f = fopen(path, "w");
    uint32_t i, t, k, q;
    fprintf(f, "set %u:", lnp_set.n);
    for (i = 0; i < lnp_set.n; i++)
        fprintf(f, " %u", lnp_set.slot[i]);
    fprintf(f, "\nfav");
    for (i = 0; i < FAV_N; i++)
        fprintf(f, " %04x", fav[i]);
    fprintf(f, "\n");
    for (i = 0; i < lnp_set.n; i++) {
        const lnp_song_t *s;
        k = lnp_set.slot[i];
        CHECK(lnp_used(k), "song %u stored", k + 1);
        lnp_go(k);
        frames(40);
        s = lnp_song(k);
        fprintf(f, "song %u '%.12s' bpm %d swing %d\n", k + 1, s->name, song.g[G_BPM], song.g[G_SWING]);
        for (t = 0; t < NTRK; t++) {
            if (t < NPART && lnp_tsnd[t] >= LNP_SNDS) {  /* (2.0: a player on no sound of the song is no part of it: */
                fprintf(f, " t%u idle\n", t);           /* what it held before, unit by unit) */
                continue;
            }
            fprintf(f, " t%u e%u p%u u%u:", t, trk[t].eng_req, trk[t].preset, trk[t].user);
            for (q = 0; q < P_COUNT; q++)
                fprintf(f, " %d", trk[t].p[q]);
            fprintf(f, "\n");
        }
        song.playing = 0;
        fprintf(f, " sound %08x\n", play_hash());
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc != 4 || (strcmp(argv[1], "make") && strcmp(argv[1], "take"))) {
        printf("usage: lnp_xplat make|take BACKUP FINGERPRINT\n");
        return 2;
    }
    harness_init();
    frames(5);
    song.playing = 0;
    if (!strcmp(argv[1], "make")) {
        make();
#if BOARD_SMK37
        if (getenv("XP_CTL")) {                          /* (the SMK in MODE CONTROL: settings' rmt[54] bit 2, saved) */
            lnp_ctl_want = 1, lnp_set_touch();
            fm1_ms += 3000;
            frames(10);
        }
#endif
        save_backup(argv[2]);
        {                                                /* (2.0, editor thread on the Elite) the unit's own settings
                                                          * (object 1) back as read: the SMK's buttons 14..17, K8 */
            static uint8_t o1[4096];
            uint32_t n1;
            bk_list();
            n1 = list_has[1] && list_len[1] < sizeof o1 ? bk_get(1u, o1, list_len[1]) : 0u;
            CHECK(n1 && n1 < sizeof o1, "GET 1: the settings (%u B)", n1);
            if (n1 && n1 < sizeof o1) {
                uint32_t rc = bk_put(1u, o1, n1);
                CHECK(rc == 0u, "PUT 1: its own settings taken (rc %u)", rc);
            }
            frames(2);
        }
    } else {
        take_backup(argv[2]);
    }
    fingerprint(argv[3]);
    printf("lnp_xplat: control %u\n", (unsigned)LNP_CTL_WANT);
    if (fails) { printf("lnp_xplat: FAILED (%d)\n", fails); return 1; }
    printf("lnp_xplat: %s ok\n", argv[1]);
    return 0;
}
