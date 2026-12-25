/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 ARAMAR SpA */
/* LIVEnPERF 2.5 (Product Owner's specification of the user's kits, 7; criteria 19, 20, 26, 29): a whole unit through the
 * editor's backup (BK_LIST / GET / PUT, the real SysEx). 27 banks on factory kits and on K1..K16, tuned, untuned, with
 * another kit's tuning at rest, the 16 kits full:
 *   R1  into an empty unit in the editor's order (100, 51, the banks, 99, 40): every bank its kit, its tuning, the 16
 *       drums the same sample by sample; again after a power-off; a tuning at rest wakes with its kit
 *   R2  99 before the banks: the tunings go (the rows no stored bank names are freed): why the order is that one
 *   R3  the transfer cut after each object and the unit restarted: no bank on an empty K; sent again whole: as R1
 *   R4  a kit emptied in the editor (the banks first, then 100): cut between, no bank on an empty K
 * With "make FILE" and "take FILE": the same from one board's build to another's (tests/run_tests.sh, FM-1 <-> SMK-37) */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_rest25: FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
#define FORK(...) do { int st_; fflush(stdout); pid_t p_ = fork(); if (!p_) { fails = 0; __VA_ARGS__; fflush(stdout); \
                       _exit(fails ? 1 : 0); } waitpid(p_, &st_, 0); if (!WIFEXITED(st_) || WEXITSTATUS(st_)) fails++; } while (0)
static void frames(uint32_t n)
{
    while (n--) {
        ui_frame();
#if BOARD_SMK37
        lnp_smk_poll();
#endif
        lnp_poll();
    }
}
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
        ed(ED_BK_PUT, a, n);
        if (rx_n < 9 || rx_last[7])
            return rx_n < 9 ? 98u : rx_last[7];
    }
    a[0] = 2; a[1] = (uint8_t)id;
    ed(ED_BK_PUT, a, 2);
    return rx_n < 9 ? 97u : rx_last[7];
}


/* what a unit holds: its backup, and each bank as it sounds */
#define NOBJ 13u
static const uint8_t ORDER[NOBJ] = {100, 51, 41, 42, 43, 44, 45, 46, 47, 48, 49, 99, 40};
typedef struct {
    uint32_t kit;
    uint8_t tw[16];
    uint32_t h;                                          /* the 16 drums, every sample */
    uint32_t rest;                                       /* the kit whose tuning is at rest + 1 (0 none) */
    uint8_t rtw[16];                                     /* ... and that tuning, the kit chosen */
} fp_t;
typedef struct {
    uint32_t len[NOBJ];
    uint8_t d[NOBJ][8192];
    fp_t fp[LNP_SONGS];
} unit_t;
static unit_t *U;

static uint32_t hits(void)
{
    uint32_t j, k, n, h = 2166136261u;
    int32_t l[CTL], r[CTL], rv[CTL], dl[CTL];
    for (n = 36; n < 52u; n++) {
        memset(&drums, 0, sizeof drums);
        drums.set = -2;
        dr_ok = 0;
        rng_state = 0x1234567u;
        drum_on(n, 110);
        for (j = 0; j < FS / 20u / CTL; j++) {
            memset(l, 0, sizeof l), memset(r, 0, sizeof r), memset(rv, 0, sizeof rv), memset(dl, 0, sizeof dl);
            drums_render(l, r, rv, dl, CTL);
            for (k = 0; k < CTL; k++)
                h = (h ^ (uint32_t)l[k]) * 16777619u, h = (h ^ (uint32_t)r[k]) * 16777619u;
        }
    }
    return h;
}
static void tw(uint8_t *o) { uint32_t i; for (i = 0; i < 16u; i++) o[i] = (uint8_t)lnp_dtw_pack(i); }
static void setkit(uint32_t k) { TDRUM->p[P_E0] = (int16_t)k; frames(3); }
static void look(uint32_t i, uint32_t rest, fp_t *f)     /* bank i loaded: as it sounds */
{
    memset(f, 0, sizeof *f);
    lnp_load_now(i), frames(3);
    f->kit = drum_kit(), tw(f->tw), f->h = hits();
    if ((f->rest = rest) != 0u)
        setkit(rest - 1u), tw(f->rtw);
}
static void reboot(void)                                 /* the flash as it stands, read again */
{
    uint32_t b;
    lnp_uke = 0, lnp_kpg = 0, lnp_kq = 0, settings_later = 0;
    memset(lnp_ukt, 0, sizeof lnp_ukt), memset(lnp_dtw_kit, 0, sizeof lnp_dtw_kit), memset(lnp_dtw_v, 0, sizeof lnp_dtw_v);
    for (b = 0; b < LNP_BANKS; b++)
        lnp_bank_find(b);
    persist_boot();
    lnp_dtw_load = 0, lnp_dtw_sane();
}
static uint32_t kit_of(uint32_t i) { return i % 3u ? DRUM_UKT + (i * 5u) % 16u : DRUM_SAMPLED + i; }
static void make(void)                                   /* the content, into the unit and U */
{
    uint32_t i, j;
    persist_t p;
    for (i = 0; i < 16u; i++) {                          /* K1..K16 full: drums from many kits, TUNE, DECAY, LEVEL */
        uint8_t *u = lnp_ukt[i];
        memset(u, 0, LNP_UKT_SZ);
        u[0] = LNP_UKT_USED, u[1] = (uint8_t)(i * 2u), u[2] = LNP_UKT_VER;
        u[LNP_UKT_NAME] = 'A' + (uint8_t)i, u[LNP_UKT_NAME + 1u] = '9';
        for (j = 0; j < 16u; j++) {
            u[LNP_UKT_DR + 3u * j] = (uint8_t)((i * 7u + j) % LNP_UKT_FROM);
            u[LNP_UKT_DR + 3u * j + 1u] = (uint8_t)((((i + j) % 16u) & 15u) | ((j + i) & 7u) << 4);
            u[LNP_UKT_DR + 3u * j + 2u] = (uint8_t)(int8_t)((int32_t)((i + j) % 19u) - 12);
        }
    }
    CHECK(!lnp_kit_put(), "the kits written");
    for (i = 0; i < LNP_SONGS; i++) {
        uint32_t rest = 0;
        lnp_load_now(i % 3u), frames(2);
        CHECK(!lnp_put(i, 1), "bank %u made", i);
        lnp_load_now(i), frames(2);
        setkit(kit_of(i));
        memset(drum_tune, 0, sizeof drum_tune), memset(drum_dec, 0, sizeof drum_dec);
        if (i % 4u)                                      /* (every fourth untuned) */
            drum_tune[i % 16u] = (int8_t)(1 + (int32_t)(i % 7u)), drum_dec[(i + 5u) % 16u] = (int8_t)-(int32_t)(1u + i % 4u);
        frames(2);
        CHECK(!lnp_put(i, 1), "bank %u saved", i);
        if (i % 4u == 2u) {                              /* (saved again on another kit: that tuning at rest) */
            rest = kit_of(i) + 1u;
            setkit(DRUM_SAMPLED + (i + 9u) % 32u);
            CHECK(!lnp_put(i, 1), "bank %u on another kit", i);
        }
        U->fp[i].rest = rest;
    }
    lnp_set.n = 0;
    for (i = 0; i < LNP_SONGS && i < LNP_SETMAX; i++)
        lnp_set.slot[lnp_set.n++] = (uint8_t)i;
    lnp_set_touch();
    persist_fill(&p);
    CHECK(!settings_write(&p), "the settings written");
    reboot();
    for (i = 0; i < LNP_SONGS; i++) {
        fp_t f;
        look(i, U->fp[i].rest, &f);
        U->fp[i] = f;
    }
    lnp_load_now(0), frames(2);
    CHECK(bk_list() > 0 && list_has[99] && list_has[100], "BK_LIST with 99 and 100");
    for (i = 0; i < NOBJ; i++) {
        U->len[i] = list_len[ORDER[i]];
        CHECK(U->len[i] <= sizeof U->d[0] && bk_get(ORDER[i], U->d[i], U->len[i]) == U->len[i], "object %u read", ORDER[i]);
    }
    CHECK(U->len[0] == LNP_UKT_BLK && U->len[11] == LNP_DTW_BLK, "99 and 100 whole (%u, %u)", U->len[11], U->len[0]);
}
static void put(uint32_t i)                              /* U's i-th object into this unit */
{
    uint32_t rc;
    if (!U->len[i] && ORDER[i] != 100u)
        return;                                          /* (a bank or pattern bank it did not have) */
    rc = bk_put(ORDER[i], U->d[i], U->len[i]);
    CHECK(!rc, "object %u: rc %u", ORDER[i], rc);
}
static uint32_t cmp(const char *w, int say)              /* the banks that do not sound as U's */
{
    uint32_t i, bad = 0;
    for (i = 0; i < LNP_SONGS; i++) {
        fp_t f;
        look(i, U->fp[i].rest, &f);
        if (!memcmp(&f, &U->fp[i], sizeof f))
            continue;
        bad++;
        if (say)
            printf("lnp_rest25: %s: bank %u: kit %u/%u, tuning %s, sound %s, at rest %s\n", w, i, f.kit, U->fp[i].kit,
                   memcmp(f.tw, U->fp[i].tw, 16) ? "OTHER" : "ok", f.h != U->fp[i].h ? "OTHER" : "ok",
                   memcmp(f.rtw, U->fp[i].rtw, 16) ? "OTHER" : "ok");
    }
    return bad;
}
static uint32_t on_empty(void)                           /* the stored banks on a K that is not there */
{
    uint32_t i, n = 0;
    for (i = 0; i < LNP_SONGS; i++) {
        uint32_t k = lnp_used(i) ? ((const lnp_c5song_t *)lnp_csong(i))->dkit : 0u;
        n += k >= DRUM_UKT && k < DRUM_UKT + 16u && lnp_ukt[k - DRUM_UKT][0] != LNP_UKT_USED;
    }
    return n;
}
static void r1(void)
{
    uint32_t i;
    for (i = 0; i < NOBJ; i++)
        put(i);
    CHECK(!cmp("sent", 1), "R1: every bank as it was");
    reboot();
    CHECK(!on_empty() && !cmp("after a power-off", 1), "R1: and after a power-off");
}

int main(int argc, char **argv)
{
    uint32_t i, c;
    U = mmap(0, sizeof *U, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    harness_init();
    frames(40);
    lnp_gd = 0, song.playing = 0, lnp_stage = 0;
    frames(300);
    if (argc > 2 && !strcmp(argv[1], "take")) {
        FILE *f = fopen(argv[2], "rb");
        CHECK(f && fread(U, sizeof *U, 1, f) == 1, "%s", argv[2]);
        if (!fails)
            r1();
        printf("lnp_rest25 take: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
        return fails != 0;
    }
    FORK(make());
    if (argc > 2 && !strcmp(argv[1], "make")) {
        FILE *f = fopen(argv[2], "wb");
        CHECK(f && fwrite(U, sizeof *U, 1, f) == 1 && !fclose(f), "%s", argv[2]);
        printf("lnp_rest25 make: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
        return fails != 0;
    }
    FORK(r1());                                          /* R1 (19, 26) */
    FORK(   /* R2 (20) */
        put(0), put(1), put(11);
        for (i = 2; i < 11u; i++)
            put(i);
        put(12);
        CHECK(cmp("99 first", 0) > 10u, "R2: 99 before the banks: the tunings go"));
    for (c = 1; c < NOBJ; c++)
        FORK(   /* R3 (17, 19) */
            for (i = 0; i < c; i++)
                put(i);
            reboot();
            CHECK(!on_empty(), "R3: cut after object %u: %u banks on an empty K", ORDER[c - 1u], on_empty());
            r1());
    for (c = 0; c < 10u; c++)
        FORK(   /* R4 (29) K6 emptied in the editor: its banks on a factory kit, sent first, 100 last */
            for (i = 0; i < NOBJ; i++)
                put(i);
            for (i = 2; i < 11u; i++) {
                lnp_c5song_t *s = (lnp_c5song_t *)U->d[i];
                uint32_t k;
                for (k = 0; U->len[i] && k < LNP_PER_BANK; k++)
                    if (((lnp_c5song_t *)((lnp_csong_t *)s + k))->dkit == DRUM_UKT + 5u)
                        ((lnp_c5song_t *)((lnp_csong_t *)s + k))->dkit = DRUM_SAMPLED;
            }
            memset(U->d[0] + 8u + 5u * LNP_UKT_SZ, 0, LNP_UKT_SZ);
            for (i = 0; i < c; i++)
                put(2u + i);
            if (c == 9u)
                put(0);
            reboot();
            CHECK(!on_empty(), "R4: cut after %u banks: %u banks on an empty K", c, on_empty());
            CHECK(c < 9u || lnp_ukt[5][0] != LNP_UKT_USED, "R4: K6 gone");
            _exit(fails != 0));
    printf("lnp_rest25: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails != 0;
}
