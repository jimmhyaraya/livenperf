/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition: a complete J-CZ1 sound's six envelopes (eng_phase.c cz_tone) kept with it: in a project (capture, its stored
 * form, restore), in a user preset (across a power-off, a rename, no entry of its own), in the user's version of a factory
 * preset (yei_store.c), by the undo; and an older J-CZ1 sound and a J-DX7 voice stored as before.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_czstore_test tests/yei_czstore_test.c -lm */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define FELUCCA_FLASH 1
#define YEI_STORE_FORCE 1                        /* (the host build is the FM-1's: the store at the SMK's address) */
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
static void panel_setup(void) {}

static uint8_t nor[0x100000], flash_ok = 1;
static int st_read(uint32_t off, void *dst, uint32_t n) { memcpy(dst, nor + off, n); return 0; }
static int st_erase(uint32_t off) { memset(nor + off, 0xFF, 4096); return 0; }
static int st_prog(uint32_t off, const void *src, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        nor[off + i] &= ((const uint8_t *)src)[i];
    return 0;
}
static uint32_t irq_save(void) { return 0; }
static void irq_restore(uint32_t f) { (void)f; }
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
#define FL_FAR(fn) (fn)
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"

/* the web editor's commands for the store alone: what editor.c gives them */
static uint8_t ed_out[664];
static uint32_t ed_n;
static void ed_begin(uint32_t cmd) { ed_out[4] = (uint8_t)cmd; ed_n = 5; }
static void ed_b(uint32_t v) { ed_out[ed_n++] = (uint8_t)(v & 127u); }
static void ed_v(int32_t v) { ed_b((uint32_t)(v + 8192)), ed_b((uint32_t)(v + 8192) >> 7); }
static void ed_str(const char *s, uint32_t n) { while (*s && n--) ed_b((uint8_t)*s++); ed_b(0); }
static int ed_flash_stop(void) { return 0; }
#include "../firmware/src/editor_yei.c"

#define CZ_NUM 577u                                    /* (yei_panel.h: J-CZ1 is group 9 of 64) */
static int fails;
#define CK(c, ...) do { int ok_ = (c); printf("yei czstore: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)

static void other(void)                                 /* another sound on track 1, another tone in its envelopes */
{
    host_preset(&trk[0], ENGI_JUNO, 3);
    cz_tone_set(0, 0);
}
static int back(const cz_tone_t *w) { return trk[0].eng_req == ENGI_PHASE && trk[0].p[CZ_HW] == 2 && !memcmp(&cz_tone[0], w, sizeof *w); }

int main(void)
{
    static project_t P, R;
    static project_store_t S;
    cz_tone_t want, plain;
    uint32_t k, i;
    uint8_t v[FP_SIZE + 1u], dx[FP_SIZE];
    char nm[16];
    preset_t pr;
    memset(nor, 0xFF, sizeof nor);
    host_tracks_init();
    fm6_init();
    up_boot();
    song.sel = 0;
    cz_tone_init(&plain);
    want = plain;
    for (k = 0; k < 6u; k++)
        for (i = 0; i < 8u; i++)
            want.rate[k][i] = (uint8_t)(10 + k * 9 + i), want.level[k][i] = (uint8_t)(90 - k * 8 - i);
    want.sus[2] = 3, want.end[2] = 7;
    host_preset(&trk[0], ENGI_PHASE, 1);
    yei_preset_x(trk[0].p, ENGI_PHASE, 1);
    trk[0].p[CZ_HW] = 2, trk[0].p[CF_W2A] = 3;
    cz_tone_set(0, (const uint8_t *)&want);
    /* a project */
    project_capture(&P);
    CK(!memcmp(P.fm6[0], &want, 128), "a project holds the envelopes in the voice's place");
    fm6_pack(fm6_patch[1], v);
    CK(!memcmp(P.fm6[1], v, FM6_PACKED), "the other tracks' voices as before");
    CK(proj_pack(&S, &P) && proj_import(&R, &S, sizeof S) && !memcmp(R.fm6, P.fm6, sizeof R.fm6) && R.t[0].p[CZ_HW] == 2, "its stored form too");
    other();
    CK(!project_restore_runtime(&R) && back(&want), "the project back: the envelopes with it");
    /* a user preset */
    k = (uint32_t)up_store(3, "FULL");
    while (sv.bank || sv.upf)
        sv_write();
    other();
    CK((k == 0 || k == UP_LATER) && !up_load(3) && back(&want), "a user preset brings them back");
    up_rename(3, "OTHER NAME");
    while (sv.bank || sv.upf)
        sv_write();
    memset(&upf, 0, sizeof upf);
    other();
    up_boot();
    CK(!up_load(3) && back(&want), ".. after a rename and a power-off");
    upf.used &= ~(1u << 3);
    CK(!up_load(3) && back(&plain), ".. without its entry: the plain envelopes");
    /* an older sound, a J-DX7 voice */
    host_preset(&trk[0], ENGI_PHASE, 4);
    yei_preset_x(trk[0].p, ENGI_PHASE, 4);
    up_store(4, "OLD");
    CK(!cz_full_on(&trk[0]) && !(upf.used >> 4 & 1u), "an older J-CZ1 sound: no entry, the engine before it");
    host_preset(&trk[0], ENGI_FM6, 2);
    fm6_track_loaded(&trk[0]);
    memcpy(dx, fm6_patch[0], FP_SIZE);
    up_store(5, "DX");
    other();
    up_load(5);
    CK(!memcmp(dx, fm6_patch[0], FP_SIZE) && trk[0].eng_req == ENGI_FM6, "a J-DX7 user preset's voice as before");
    /* the user's version of a factory one */
    host_preset(&trk[0], ENGI_PHASE, 1);
    trk[0].p[CZ_HW] = 2;
    cz_tone_set(0, (const uint8_t *)&want);
    k = (uint32_t)yei_store_save_named(CZ_NUM, "MINE");
    for (i = 0; i < 50u; i++)
        yei_store_idle();
    other();
    CK((k == 0 || k == YEI_LATER) && yei_store_load(CZ_NUM, &pr, nm) && !yei_store_apply(CZ_NUM) && back(&want),
       "the user's version of a factory sound brings them back (%d)", (int)k);
    /* a backup of the web editor: the records, then their voices (editor_yei.c 94, 95) */
    {
        static const uint32_t N[2] = {CZ_NUM, 1024u + 3u};
        uint8_t q[130], g[2];
        host_preset(&trk[0], ENGI_PHASE, 1);
        trk[0].p[CZ_HW] = 2;
        cz_tone_set(0, (const uint8_t *)&want);
        up_store(3, "FULL");
        for (i = 0; i < 2u; i++) {
            up_rec_t r;
            int ok;
            q[0] = g[0] = N[i] & 127u, q[1] = g[1] = (uint8_t)(N[i] >> 7);
            ed_begin(ED_YEI_VOICE_GET), ed_yei_handle(ED_YEI_VOICE_GET, g, 2);
            ok = ed_n == 5u + 3u + 128u && ed_out[7] == 2u && !memcmp(ed_out + 8, &want, 128);
            memcpy(q + 2, ed_out + 8, 128);
            if (i) {
                r = *up_rec(3);
                upf.used &= ~(1u << 3), up_put(3, &r);
            } else {
                ys_get_rec(CZ_NUM, &r);
                yei_store_reset_all(), ys_put_rec(CZ_NUM, &r);
            }
            ed_begin(ED_YEI_VOICE_GET), ed_yei_handle(ED_YEI_VOICE_GET, g, 2);
            ok &= ed_out[7] == 0u && ed_n == 8u;
            ed_begin(ED_YEI_VOICE_PUT), ed_yei_handle(ED_YEI_VOICE_PUT, q, 130);
            ok &= ed_n == 8u && ed_out[7] == 0u;
            for (k = 0; k < 50u; k++)
                yei_store_idle();
            while (sv.bank || sv.upf)
                sv_write();
            other();
            ok &= i ? !up_load(3) : !yei_store_apply(CZ_NUM);
            CK(ok && back(&want), "a backup and a restore: the envelopes of %s", i ? "a user preset" : "a factory sound's version");
        }
        q[2 + 126] = 'X';
        ed_begin(ED_YEI_VOICE_PUT), ed_yei_handle(ED_YEI_VOICE_PUT, q, 130);
        k = ed_out[7];
        q[0] = CZ_NUM & 127u, q[1] = CZ_NUM >> 7;
        ed_begin(ED_YEI_VOICE_PUT), ed_yei_handle(ED_YEI_VOICE_PUT, q, 130);
        CK(k == 1u && ed_out[7] == 1u, "128 bytes that are no envelopes: refused, for both kinds");
        q[2 + 126] = 'C';
        q[0] = 0, q[1] = 0;
        ed_begin(ED_YEI_VOICE_PUT), ed_yei_handle(ED_YEI_VOICE_PUT, q, 130);
        CK(ed_out[7] == 1u, "a voice for a sound that is not there: refused");
        cz_tone_set(0, (const uint8_t *)&want);
        host_preset(&trk[0], ENGI_PHASE, 1);
        trk[0].p[CZ_HW] = 2;
        cz_tone_set(0, (const uint8_t *)&want);
    }
    /* the undo */
    undo.keep = 0;                                      /* (not one more of the loads above) */
    load_begin(&trk[0], UNDO_SOUND);
    trk[0].p[CZ_HW] = 1;
    cz_tone_set(0, 0);
    load_end(&trk[0]);
    undo_swap();
    CK(back(&want), "the undo puts them back");
    printf("yei czstore: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
