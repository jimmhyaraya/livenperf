/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6: flash writes and the sound (quiet.c, upreset.c sv, yei_store.c yq, storage_hw.c snd_hush): the REAL audio ISR,
 * flash driver side, storage, preset store, panel and settings on a simulated DMA (two halves that go on playing, the ISR
 * only while the interrupts are on), clock and NOR flash, whose sector erase keeps the interrupts off for 40 ms, as the
 * device's. What the DAC plays is recorded: a cut is a step in it, measured as its largest second difference (Q15; the
 * music's own beside it). The saves of the panel (BT, WRITE, BACK TO FACTORY, RESTORE ALL), the settings (MENU, MIDI
 * LEARN), the autosave and the store's erases ahead of time, over held notes, an arpeggio with HOLD, the effects' tails;
 * several saves waiting, a player who never stops, power cuts, a flash that fails, the web editor meanwhile.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_quiet_test tests/yei_quiet_test.c -lm
 *   TAILS=1: also every preset's tail (how long till a save is written; ~2 min) */
#define JR_HOST 1
#include <stddef.h>
#include <stdint.h>
static uint32_t host_slots[3u * 0x14000u / 4u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_slots + (k) * SMP_USER_SIZE)
#define FELUCCA_OTA 1
#define FELUCCA_CDC 1
#define main hostsim_main
#include "hostsim.c"
#undef main

/* ---- the clock, the DMA, the interrupts ---- */
#define FM1_AUDIO_HALF 0x80u
#define FM1_TICKS_PER_US 1u
static volatile uint32_t t5_nested_ticks;
static uint32_t host_us, dma_h, pend, irq_n, prog_us, wdt_in;
static double ms_f;
static void dac_half(void);
static uint32_t fm1_ticks(void) { return host_us; }
static uint8_t fm1_audio_pending(void) { return FM1_AUDIO_HALF; }
static void fm1_audio_ack_aux(uint8_t p) { (void)p; }
static uint32_t fm1_audio_free_half(void) { return dma_h ^ 1u; }
static void fm1_audio_ack_half(void) {}
static void fm1_audio_init(int32_t *b, uint32_t n, void (*isr)(void), uint32_t p) { (void)b; (void)n; (void)isr; (void)p; }
void isr_alnk0(void) {}
static void fm1_wdt_feed(void) { if (!irq_n) dac_half(); }   /* (a loop that waits: time passes) */
static uint32_t irq_save(void) { irq_n++; return 0; }
static void irq_restore(uint32_t f);
#include "../firmware/src/audio.c"
static int16_t *rec;                             /* the DAC, L R L R, Q15 */
static uint32_t rn, rcap;
static void isr(void) { pend = 0; fm1_alnk0_irq(); }
static void dac_half(void)                       /* one half plays; the ISR fills it again when it may */
{
    uint32_t i;
    if (rn + HALF_WORDS > rcap)
        rec = realloc(rec, (rcap = rcap * 2u + (1u << 20)) * sizeof *rec);
    for (i = 0; i < HALF_WORDS; i++)
        rec[rn++] = (int16_t)(abuf[dma_h * HALF_WORDS + i] >> OUT_SHIFT);
    dma_h ^= 1u;
    host_us += HALF_FRAMES * 1000000u / FS;
    ms_f += HALF_FRAMES * 1000.0 / FS;
    if (irq_n) {                                 /* (nor does fm1_ms move: TIMER5's) */
        pend = 1;
        return;
    }
    fm1_ms += (uint32_t)ms_f;
    ms_f -= (uint32_t)ms_f;
    isr();
}
static void irq_restore(uint32_t f) { (void)f; if (!--irq_n && pend) isr(); }

/* ---- the flash: 1 MiB, erased ---- */
static uint8_t nor[0x100000];
static uint32_t n_erase, n_prog;
static long cut_at = -1;                         /* the power goes after that many bytes and erases more (0x100 each) */
static int dead, broken;
static int cut(uint32_t n) { if (cut_at >= 0 && (cut_at -= (long)n) < 0) dead = 1; return dead; }
static int fl_erase4k_ram(uint32_t off, uint32_t *took)
{
    uint32_t i;
    for (i = 0; i < 14u; i++)                    /* 40 ms: the DMA loops its buffer */
        dac_half();
    *took = 40000u;
    n_erase++;
    if (broken)
        return -4;
    if (dead || (off & 4095u) || off + 4096u > sizeof nor)
        return -1;
    memset(nor + off, 0xFF, cut(256) ? 1500u : 4096u);
    return dead ? -4 : 0;
}
static int fl_read_ram(uint32_t off, uint8_t *d, uint32_t n) { memcpy(d, nor + off, n); return 0; }
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    uint32_t i;
    if (broken)
        return -4;
    for (i = 0; i < n; i++, n_prog++) {
        if (cut(1))
            return -4;
        nor[off + i] &= s[i];
        if (!((off + i + 1u) & 255u) || i + 1u == n)
            for (prog_us += 700u; prog_us >= 2902u; prog_us -= 2902u)
                dac_half();
    }
    return 0;
}
#define FL_FAR(fn) (fn)
#define FL_STORE_OK(off, n) ((off) + (n) <= sizeof nor)
static uint32_t fl_jedec_ram(void) { return 0; }
static void fl_plain_window_init(void) {}
static void fm1__led_lines(uint32_t m) { (void)m; }

/* ---- the panel (as yei_mockdev.c) ---- */
#define FM1_NCOL 11u
static const int8_t FM1_KEYMAP[6][FM1_NCOL];
static uint8_t fm1_led[FM1_NCOL], fm1_led_dim[FM1_NCOL], fm1_led_breath[FM1_NCOL], fm1_led_mid[FM1_NCOL];
static void fm1_led_dim_level(uint32_t lo) { (void)lo; }
static int fm1_led_anim_on(void) { return 0; }
static void fm1_led_idle_start(uint32_t glow) { (void)glow; }
static int fm1_led_idle_on(void) { return 0; }
static void fm1_led_anim_stop(void) {}
static uint32_t fm1_input_edges(int x) { (void)x; return 0; }
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t fm1_enc_take(uint32_t e) { (void)e; return 0; }
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#define FELUCCA_FLASH 1
#define YEI_STORE_FORCE 1
#ifndef FELUCCA_VERSION
#define FELUCCA_VERSION "YEI-QUIET"
#endif
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
#include "../firmware/src/ui.c"
#include "../firmware/src/menu_items.c"
#include "../firmware/src/icons.c"
#include "../firmware/src/ui_graph.c"
#include "../firmware/src/ui_draw.c"
#include "../firmware/src/ui_menu.c"
#include "../firmware/src/ui_input.c"
#include "../firmware/src/ui_layer.c"
#include "../firmware/src/storage_hw.c"
#include "../firmware/src/storage.c"
#include "../firmware/src/upreset.c"
#include "../firmware/src/project.c"
#include "../firmware/src/yei_last.c"
#include "yei_files.h"
static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static void fl_inval(uint32_t off, uint32_t n) { (void)off; (void)n; }
static int fl_erase4k(uint32_t off, uint32_t *took)
{
    uint32_t f = irq_save();
    int rc = fl_erase4k_ram(off, took);
    irq_restore(f);
    return rc;
}
#include "../firmware/src/editor.c"
#ifndef SND_QUIET_MS                             /* (before 0.6: main.c's own lines) */
#define YEI_LATER 4
static int snd_quiet(void) { return 1; }
static int sv_pending(void) { return 0; }
static void yei_idle_poll(void)
{
    static uint32_t busy;
    if (!autosave_quiet())
        busy = fm1_ms;
    else if (fm1_ms - busy >= 1000u)
        yei_store_idle();
}
#endif

static int bad;
static char msg[256];
static void ck(int ok)
{
    printf("yei quiet: %-128s %s\n", msg, ok ? "ok" : "FAIL");
    bad += !ok;
}
#define CK(ok, ...) do { int ok_ = (ok); snprintf(msg, sizeof msg, __VA_ARGS__); ck(ok_); } while (0)

/* ---- the main loop: one pass a half ---- */
#define P_TST P_ATK                              /* what the edits change: ATTACK (not heard in notes that sound) */
static char shown[8][24];                        /* the messages, the last first */
static void look(void)
{
    if (ui.msg[0] && !str_eq(ui.msg, shown[0])) {
        memmove(shown[1], shown[0], sizeof shown - sizeof shown[0]);
        snprintf(shown[0], sizeof shown[0], "%s", ui.msg);
    }
}
static int no_last = 1;                          /* (yei_last.c off: the tests of the other writes; t_last turns it on) */
static void pass(void)
{
    static uint32_t fr;
    dac_half();
    look();
    ed_service();
    settings_poll();
    look();
    autosave_poll();
    if (!no_last)
        last_poll();
    yei_idle_poll();
    if (++fr % 6u == 0u && ui.msg_t && !--ui.msg_t && ui.msg2[0]) {   /* (the panel's drawing) */
        str_cpy(ui.msg, ui.msg2, sizeof ui.msg);
        ui.msg2[0] = 0;
        ui.msg_t = 60;
    }
}
static void run(uint32_t ms) { uint32_t n = ms * FS / 1000u / HALF_FRAMES; while (n--) pass(); }
static uint32_t until_written(uint32_t max)      /* ms till a byte goes to the flash (max: none) */
{
    uint32_t t = fm1_ms, e = n_erase + n_prog;
    while (n_erase + n_prog == e && fm1_ms - t < max)
        pass();
    return fm1_ms - t;
}
static void forget(void) { memset(shown, 0, sizeof shown); ui.msg[0] = ui.msg2[0] = 0; ui.msg_t = 0; }
static void reboot(void)                         /* the RAM gone, the flash as it is */
{
    uint32_t i;
#ifdef SND_QUIET_MS
    memset(&sv, 0, sizeof sv);
    memset(&yq, 0, sizeof yq);
    st_soft = st_defer = hush_req = 0;
    snd_ms = 0;
#endif
    dead = broken = 0;
    cut_at = -1;
    memset(trk, 0, sizeof trk);
    memset(&song, 0, sizeof song);
    memset(&chain, 0, sizeof chain);
    memset(&ui, 0, sizeof ui);
    memset(&as, 0, sizeof as);
    memset(&persist_saved, 0, sizeof persist_saved);
    persist_pending = 0;
    memset(up_bank, 0xA5, sizeof up_bank);
    memset(&ys, 0, sizeof ys);
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    song.master_q12 = MASTER_FULL;
    for (i = 0; i < NTRK; i++) {
        track_defaults(&trk[i]);
        set_engine_of(&trk[i], ENGI_JUNO);
        apply_preset_to(&trk[i], 0);
        trk[i].engine = trk[i].eng_req;
    }
    flash_ok = 1;
    up_boot();
    yei_store_init();
    memset(&last, 0, sizeof last);
    smk_master = 724;
    jr_last_on = (uint16_t)last_boot();
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    as.saved = as.seen = autosave_sig();
    as.gsaved = autosave_gsig();
    as.t = fm1_ms;
    forget();
}
static void power_on(void) { memset(nor, 0xFF, sizeof nor); reboot(); run(1500); rn = 0; n_erase = n_prog = 0; }

static void chord(int on)
{
    static const uint8_t N[4] = {45, 52, 57, 60};
    uint32_t i;
    for (i = 0; i < 4u; i++)
        if (on) trk_note_on(TSEL, N[i], 100); else trk_note_off(TSEL, N[i]);
}
/* the largest second difference of the DAC from frame a to b (a cut: about the level it cuts), and the longest silence
 * (|x| < 4) in it, in ms */
static uint32_t frames(void) { return rn / 2u; }
static int32_t rough(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    uint32_t i;
    for (i = 2u * a + 4u; i < 2u * b; i++) {
        int32_t d = abs((int32_t)rec[i] - 2 * rec[i - 2u] + rec[i - 4u]);
        m = d > m ? d : m;
    }
    return m;
}
static double hole(uint32_t a, uint32_t b)
{
    uint32_t i, z = 0, m = 0;
    for (i = a; i < b; i++) {
        z = abs(rec[2u * i]) < 4 && abs(rec[2u * i + 1u]) < 4 ? z + 1u : 0;
        m = z > m ? z : m;
    }
    return m * 1000.0 / FS;
}
static int32_t peak(uint32_t a, uint32_t b)
{
    int32_t m = 0;
    uint32_t i;
    for (i = 2u * a; i < 2u * b; i++)
        m = abs(rec[i]) > m ? abs(rec[i]) : m;
    return m;
}
static int smooth(int32_t r, int32_t own) { return r <= own + own / 2 + 8; }

static void edit(int32_t d) { TSEL->p[P_TST] = (int16_t)clamp(TSEL->p[P_TST] + d, 0, 127); jr_mark_edit(TSEL); }
static void bt(void) { jr_save_here(); look(); jr_save_here(); look(); }   /* BT, BT */
static int stored(uint32_t p, int32_t v)      /* p's version in the store (RAM or flash) has ATTACK = v */
{
    up_rec_t r;
    return ys_get_rec(p, &r) && up_value(&r, P_TST) == v;
}

static void full(void)                           /* the store's next append must erase: its sector full, no blank one */
{
    up_rec_t r;
    uint32_t i;
    up_rec_from(&r, TSEL);
    up_set_name(&r, 0, "FULL");
    for (i = 0; i < YS_NSL; i++)
        ys_put_rec(1000u, &r);
    for (i = 0; i < YS_NSEC; i++)
        if (!ys.sseq[i])
            nor[ys_sec(i) + 100u] = 0;
}

/* ---- 1. the player's saves over a held chord ---- */
static void t_held(const char *what, uint32_t idx, int fav)
{
    uint32_t a, b, cur, e, t;
    int32_t own, r, v, late;
    double h;
    power_on();
    jr_load_q(idx, 1);
    run(50);
    chord(1);
    run(600);
    a = frames();
    run(400);
    own = rough(a, frames());                    /* the music's own */
    edit(-9);
    v = TSEL->p[P_TST];
    run(300);
    if (!fav)
        full();
    run(300);
    cur = jr_cur(TSEL);
    forget();
    a = frames();
    e = n_erase + n_prog;
    if (fav) { jr_store(fav - 1, 0); look(); cur = YEI_GU * YEI_GSIZE + fav - 1; } else bt();
    late = n_erase + n_prog == e;
    b = !jr_dirty && jr_cur(TSEL) == cur && (fav ? up_value(up_rec(fav - 1), P_TST) == v : stored(cur, v) && yei_store_edited(cur));
    CK(b && late && str_eq(shown[0], fav ? "WRITE: WHEN QUIET" : "SAVE: WHEN QUIET"),
       "%s: in RAM at once, nothing written over the chord, the screen: %s", what, shown[0]);
    run(1500);
    chord(0);
    t = fm1_ms;
    while (sv_pending() && fm1_ms - t < 30000u)
        pass();
    run(100);
    r = rough(a, frames());
    CK(smooth(r, own) && n_prog, "%s: written %u ms after the release; the largest step in the output %d (the music's own %d)",
       what, late ? (unsigned)(fm1_ms - t - 100u) : 0u, r, own);
    CK(str_eq(shown[0], fav ? "WRITTEN 1" : "SAVED") || (fav && !strncmp(shown[0], "WRITTEN ", 8)), "%s: then the screen: %s", what, shown[0]);
    reboot();
    CK(fav ? up_value(up_rec(fav - 1), P_TST) == v : stored(cur, v), "%s: there after a power-on", what);
    if (fav && ENGINES[ENGI_FM6]->npresets && up_rec(fav - 1)->engine == ENGI_FM6)
        CK(upf.used >> (fav - 1) & 1u, "%s: .. with its FM6 patch", what);

    /* a player who never stops: 5 s at most, then under a duck */
    power_on();
    jr_load_q(idx, 1);
    run(50);
    chord(1);
    run(800);
    edit(-9);
    if (!fav)
        full();
    run(200);
    v = TSEL->p[P_TST];
    a = frames();
    e = n_erase + n_prog;
    if (fav) jr_store(fav - 1, 0); else bt();
    t = n_erase + n_prog == e ? until_written(9000) : 0u;
    run(300);
    r = rough(a, frames());
    h = hole(a, frames());
    CK(smooth(r, own) && t > 4900u && t < 5200u, "%s, the chord never let go: written after %u ms, the output ducked: the largest step %d "
       "(own %d), silent %.0f ms", what, t, r, own, h);
    run(500);
    CK(rough(frames() - FS / 4, frames()) > 0 && hole(frames() - FS / 4, frames()) < 20 && TSEL->v[0].active, "%s: .. and the chord goes on", what);
    chord(0);
}

#ifdef SV_TAIL_MS
static void t_long(void)                         /* a preset whose tail is longer than SV_WAIT_MS */
{
    uint32_t a, t, idx = 193u, k;
    int32_t own, r;
    for (k = 0; k < 2u; k++) {
        power_on();
        jr_load_q(idx, 1);
        run(50);
        chord(1);
        run(1500);
        own = rough(frames() - FS, frames());
        edit(-9);
        full();
        bt();
        run(500);
        chord(0);
        a = frames();
        if (!k) {
            t = until_written(30000);
            r = rough(a, frames());
            CK(t > SV_WAIT_MS && smooth(r, own) && peak(frames() - FS / 4, frames() - HALF_FRAMES) < 10,
               "a save, then the chord let go, a tail of %u ms: waited for, no duck in it (the output at %d when written)", t,
               peak(frames() - FS / 4, frames() - HALF_FRAMES));
        } else {
            run(8000);
            chord(1);                            /* (in the tail, 8 s on: played on) */
            t = until_written(30000);
            run(200);
            r = rough(a, frames());
            CK(t >= 490u && t < 600u && smooth(r, own), ".. a new chord in the tail: written %u ms after the first note's start, ducked: the largest step %d (own %d)",
               t, r, own);
            chord(0);
        }
    }
}
#endif

/* ---- 2. what is never written over a sound: settings, the autosave, erases ahead ---- */
static void t_auto(void)
{
    uint32_t a, b, e, t, i;
    int32_t own, r, pk, p0;
    power_on();
    chord(1);
    run(1000);
    own = rough(frames() - FS / 4, frames());
    a = frames();
    e = n_erase + n_prog;
    ui_prefs ^= PREF_RESTORE_OFF;                /* (a MENU row) */
    settings_save();
    run(12000);
    ui_prefs ^= PREF_RESTORE_OFF;
    settings_save();
    ui_prefs ^= PREF_RESTORE_OFF;
    settings_save();
    run(12000);
    r = rough(a, frames());
    CK(n_erase + n_prog == e && smooth(r, own), "settings changed (MENU, MIDI LEARN) over a chord held 24 s: %u erases, the largest step %d (own %d)",
       n_erase, r, own);
    chord(0);
    t = until_written(30000);
    CK(t < 20000u && !persist_pending, "settings: written %u ms after the release", t);
    ui_prefs &= (uint8_t)~PREF_RESTORE_OFF;
    settings_save();
    run(3000);

    /* an arpeggio with HOLD, no key down: its pauses are not silence */
    power_on();
    TSEL->p[P_AMODE] = 1;
    TSEL->p[P_AHOLD] = 1;
    TSEL->p[P_AGATE] = 10;
    TSEL->p[P_REL] = 5;
    song.g[G_BPM] = 60;
    fm1_in.notes = 1u << 7 | 1u << 11;
    run(300);
    fm1_in.notes = 0;
    edit(-9);
    run(16000);
    own = rough(frames() - 15u * FS, frames());
    a = frames();
    e = n_erase + n_prog;
    ui_prefs ^= PREF_RESTORE_OFF;
    settings_save();
    run(16000);
    r = rough(a, frames());
    CK(n_erase + n_prog == e && smooth(r, own) && TSEL->nheld, "an arpeggio on HOLD, 16 s: settings, autosave, erases: none written; the largest step %d (own %d)",
       r, own);
    a = frames();
    bt();
    t = n_erase + n_prog == e ? until_written(9000) : 0u;
    run(300);
    r = rough(a, frames());
    CK(smooth(r, own) && t > 4900u && t < 5200u, "a save meanwhile: after %u ms, ducked: the largest step %d (own %d)", t, r, own);
    TSEL->p[P_AHOLD] = 0;
    TSEL->p[P_AMODE] = 0;
    panic_req = (1u << NTRK) - 1u;
    run(3000);

    /* the effects' tails: no voice, but sound: an erase ahead (1 s after the last voice), the autosave (10 s) */
    for (i = 0; i < 2u; i++) {
        power_on();
        song.g[G_DTIME] = 0;
        song.g[G_DFDBK] = GP[G_DFDBK].max;
        song.g[G_DCOLOR] = 127;
        TSEL->p[P_REL] = 10;
        song.g[G_DMIX] = GP[G_DMIX].max;
        TSEL->p[P_DLY] = 127;
        run(200);
        chord(1);
        run(1000);
        if (!i)                                  /* a sector to erase ahead of time: a torn header */
            nor[ys_sec(5) + 100u] = 0, ys.idle_todo = 1;
        chord(0);
        for (t = 0; t < 400u && voices_busy(); t++)
            run(20);
        own = rough(frames() - FS / 4, frames());
        a = frames();
        e = n_erase;
        if (i)
            edit(-9);
        p0 = peak(frames() - FS / 4, frames());
        for (t = fm1_ms, b = frames(); n_erase == e && fm1_ms - t < 90000u;) {
            b = frames();
            pass();
        }
        pk = peak(b - FS / 4, b - 1u);
        run(100);
        r = rough(a, frames());
        CK(n_erase > e && smooth(r, own) && pk < 10, "%s, a delay's tail: %u ms after the last voice, the output at %d (it was %d); the largest step %d (the tail's %d)",
           i ? "the autosave" : "an erase ahead of time", (unsigned)(fm1_ms - t - 100u), pk, p0, r, own);
    }
}

/* ---- 3. several saves waiting ---- */
#ifdef SND_QUIET_MS
static up_rec_t rr;
static void later(void)                 /* sound: what follows waits. A load just asked for is taken by the audio first (a */
{                                       /* pass): it drops the keys down before it (seq.c), and the chord would be silent */
    run(20);
    chord(1);
    run(30);
    if (snd_quiet())
        CK(0, "a chord to wait for: nothing sounds");
}
static void settle(void) { uint32_t n; chord(0); panic_req = (1u << NTRK) - 1u; for (n = 0; n < 20000u && sv_pending(); n++) pass(); }
static int put(uint32_t p, int32_t v)
{
    int rc;
    up_rec_from(&rr, TSEL);
    up_set_name(&rr, 0, "TEST");
    up_set_value(&rr, P_TST, (int16_t)v);
    st_defer = 1;
    rc = ys_put_rec(p, &rr);
    st_defer = 0;
    return rc;
}
static int del(uint32_t p) { int rc; st_defer = 1; rc = yei_store_reset((uint16_t)p); st_defer = 0; return rc; }
static int clr(void) { int rc; st_defer = 1; rc = yei_store_reset_all(); st_defer = 0; return rc; }
static void t_queue(void)
{
    uint32_t i, e, ok;
    int rc;
    power_on();
    later();
    e = n_prog;
    ok = 1;
    for (i = 0; i < 10u; i++)
        ok &= put(3, (int32_t)(i + 20u)) == YEI_LATER;
    ok &= put(4, 50) == YEI_LATER && put(5, 51) == YEI_LATER;
    CK(ok && n_prog == e && stored(3, 29) && stored(4, 50) && yei_store_count() == 3 && yei_store_edited(5),
       "12 saves of 3 presets wait: read back, listed and counted (3) as saved");
    ok = del(4) == YEI_LATER && !yei_store_edited(4) && yei_store_count() == 2 && !stored(4, 50);
    CK(ok, "BACK TO FACTORY of one that waits: never written");
    settle();
    CK(n_prog - e <= 2u * YS_ESZ + 64u && !yq.n, ".. two records written (%u bytes) for the 12", n_prog - e);
    reboot();
    CK(stored(3, 29) && stored(5, 51) && !yei_store_edited(4) && yei_store_count() == 2, ".. the last version of each after a power-on");

    /* one more than the queue holds: all of it written, under one duck, never lost */
    run(1500);
    later();
    for (i = ok = 0; i < YQ_N + 3u; i++)
        ok += put(100u + i, (int32_t)i) >= 0;
    for (i = 0; i < YQ_N + 3u; i++)
        ok += stored(100u + i, (int32_t)i);
    settle();
    reboot();
    for (i = 0; i < YQ_N + 3u; i++)
        ok += stored(100u + i, (int32_t)i);
    CK(ok == 3u * (YQ_N + 3u), "%u different presets while it sounds (the queue holds %u): all saved", YQ_N + 3u, YQ_N);

    /* RESTORE ALL, then a save, then a deletion: in their order */
    run(1500);
    later();
    rc = clr();
    CK(rc == YEI_LATER && !yei_store_count() && !yei_store_edited(3) && !stored(100, 0), "RESTORE ALL waits: every preset factory at once");
    put(5, 77);
    put(6, 78);
    del(6);
    CK(yei_store_count() == 1 && stored(5, 77), ".. a save after it: 1 edited");
    settle();
    reboot();
    CK(yei_store_count() == 1 && stored(5, 77) && !yei_store_edited(3) && !yei_store_edited(6), ".. the same after a power-on");

    /* the web editor (no st_defer) while a save waits: what waited is written first, then its own */
    run(1500);
    later();
    put(7, 11);
    up_set_value(&rr, P_TST, 12);
    rc = ys_put_rec(7, &rr);
    CK(rc == 0 && !yq.n && stored(7, 12), "the editor saves over one that waits: rc 0, both in the flash, its own last");
    settle();
    reboot();
    CK(stored(7, 12) && stored(5, 77), ".. the same after a power-on");

    /* 128 at most, those that wait counted */
    run(1500);
    clr();
    for (i = 0; i < 126u; i++)
        put(200u + i, 1);
    later();
    ok = put(1, 1) == YEI_LATER && put(2, 1) == YEI_LATER && put(3, 1) == YEI_EFULL && put(2, 9) == YEI_LATER && yei_store_count() == 128;
    ok &= del(200) == YEI_LATER && put(3, 1) == YEI_LATER && yei_store_count() == 128;
    settle();
    reboot();
    CK(ok && yei_store_count() == 128 && stored(3, 1) && stored(2, 9) && !yei_store_edited(200), "128 at most, with those that wait; a deletion first makes room");
}

/* ---- 4. power cuts, a flash that fails ---- */
static void t_cuts(void)
{
    uint32_t n, tot, badn = 0, half = 0, was = 0;
    static uint8_t img[sizeof nor];
    power_on();
    put(3, 40);
    jr_load_q(1, 1);
    chord(1);
    run(200);
    edit(-5);
    TSEL->p[P_TST] = 41;
    jr_store(4, 0);                              /* J-FAV 5: written under the chord or not, the old one is whole */
    settle();
    run(1500);
    memcpy(img, nor, sizeof nor);
    /* before the write: nothing changed */
    later();
    put(3, 60);
    TSEL->p[P_TST] = 61;
    st_defer = 1; up_store(4, "X"); st_defer = 0;
    run(1000);
    CK(sv_pending() && !memcmp(img, nor, sizeof nor), "two saves wait: the flash untouched (a power cut: as it was)");
    reboot();
    CK(stored(3, 40) && up_value(up_rec(4), P_TST) == 41, ".. after it: the versions before");
    /* in the middle: after every n-th byte, each object old or new, never damaged */
    for (n = 0, tot = 1; n < tot; n += 37u) {
        uint32_t s0;
        memcpy(nor, img, sizeof nor);
        reboot();
        run(400);
        later();
        put(3, 60);
        TSEL->p[P_TST] = 61;
        st_defer = 1; up_store(4, "X"); st_defer = 0;
        s0 = n_prog + 256u * n_erase;
        if (n)
            cut_at = (long)n;
        settle();
        if (!n)
            tot = n_prog + 256u * n_erase - s0;
        reboot();
        {
            int o3 = stored(3, 40), n3 = stored(3, 60), o4 = up_value(up_rec(4), P_TST) == 41, n4 = up_value(up_rec(4), P_TST) == 61;
            if (!(o3 ^ n3) || !(o4 ^ n4) || (n && n >= tot && !(n3 && n4)))
                badn++;
            half += n && (n3 != n4);
            was += n && !n3 && !n4;
        }
    }
    CK(!badn && half && was, "a power cut after each of %u points of the write (%u bytes and erases): each save old or new, whole (%u: neither yet, %u: one)",
       tot / 37u, tot, was, half);

    /* the flash fails */
    memcpy(nor, img, sizeof nor);
    reboot();
    run(400);
    jr_load_q(2, 1);
    later();
    edit(-5);
    bt();
    CK(yei_store_edited(2) && !jr_dirty, "a save waits, then the flash fails:");
    broken = 1;
    chord(0);
    run(9000);
    CK(!sv_pending() && !yei_store_edited(2) && jr_dirty && str_eq(shown[0], "SAVE FAILED"), ".. tried 3 times, then the screen: %s, EDITED gone, the asterisk back",
       shown[0]);
    broken = 0;
    bt();
    run(200);
    CK(yei_store_edited(2) && !sv_pending() && str_eq(shown[0], "SAVED"), ".. BT again once it works: %s", shown[0]);

    /* before a reset on purpose (an update, UBOOT): what waits is written */
    later();
    edit(-5);
    bt();
    ui_prefs ^= PREF_RESTORE_OFF;
    settings_save();
    n = sv_pending();
    flash_settle();
    CK(n && !sv_pending() && !persist_pending, "before a reset on purpose: all that waits is written at once");
    ui_prefs &= (uint8_t)~PREF_RESTORE_OFF;
    chord(0);
}
#endif

/* ---- 5. the web editor's writes over a chord: it waits 0.6 s at most, answers once it is in the flash ---- */
static uint32_t ask(uint32_t cmd, const uint8_t *a, uint32_t n, int *rc)   /* -> ms till the answer; rc: its last byte */
{
    uint32_t t = fm1_ms, i, last = 0x100, w;
    *rc = -1;
    so_r = so_w;
    sysex_byte(0xF0); sysex_byte(ED_HDR0); sysex_byte(ED_HDR1); sysex_byte(ED_HDR2); sysex_byte((uint8_t)cmd);
    for (i = 0; i < n; i++)
        sysex_byte(a[i]);
    sysex_byte(0xF7);
    while (*rc < 0 && fm1_ms - t < 5000u) {
        pass();
        while (so_r != so_w)
            for (w = sx_out_q[so_r++ % SXQ], i = 1; i < 4u && *rc < 0; i++) {
                if ((w >> (8u * i) & 255u) == 0xF7u)
                    *rc = (int)last;
                last = w >> (8u * i) & 255u;
            }
    }
    return fm1_ms - t;
}
static void t_editor(void)
{
    uint32_t a, i, t[3];
    int32_t own, r;
    int rc[3], ok;
    up_rec_t rec1;
    uint8_t arg[4] = {0};
    power_on();
    up_rec_from(&rec1, TSEL);
    up_set_name(&rec1, 0, "ED");
    for (i = 10; i < 13u; i++)
        ys_put_rec(i, &rec1);
    usb.config = 1;
    chord(1);
    run(800);
    full();
    run(1000);
    own = rough(frames() - FS / 2, frames());
    a = frames();
    for (i = 0; i < 3u; i++) {
        arg[0] = (uint8_t)(10u + i);
        t[i] = ask(ED_YEI_RESET, arg, 2, &rc[i]);
    }
    run(100);
    r = rough(a, frames());
    ok = !rc[0] && !rc[1] && !rc[2] && !yei_store_edited(10) && !yei_store_edited(12) && !sv_pending();
    CK(ok && smooth(r, own) && t[0] < 800u && t[1] < 200u && t[2] < 200u,
       "the editor resets 3 presets over a chord: rc %d %d %d after %u, %u, %u ms, the largest step %d (own %d)", rc[0], rc[1], rc[2], t[0],
       t[1], t[2], r, own);
    run(2000);
    a = frames();
    arg[0] = 0;
    t[0] = ask(ED_SMP_ERASE, arg, 1, &rc[0]);
    run(100);
    r = rough(a, frames());
    CK(!rc[0] && smooth(r, own) && t[0] < 2000u, "the editor erases a whole sample slot (20 sectors) over a chord: rc %d after %u ms (its timeout 2500), the largest step %d (own %d), silent %.0f ms",
       rc[0], t[0], r, own, hole(a, frames()));
    chord(0);
    run(4000);
    ys_put_rec(10, &rec1);
    arg[0] = 10;
    t[0] = ask(ED_YEI_RESET, arg, 2, &rc[0]);
    CK(!rc[0] && t[0] < 50u, "the editor in silence: rc %d after %u ms", rc[0], t[0]);
}

static void t_tails(void)                        /* every preset: a chord of 1 s, then how long till a save is written */
{
    uint32_t i, k, step = getenv("TAILS") ? 1u : 23u, n = 0, worst = 0, wi = 0, over = 0, sum = 0;
    char nm[17];
    power_on();
    for (i = 0; i < YEI_NPRESET; i += step) {
        uint32_t t;
        if (!jr_name_of(i, nm))
            continue;
        rn = 0;
        panic_req = (1u << NTRK) - 1u;
        run(20);
        jr_load_q(i, 1);
        run(20);
        chord(1);
        run(1000);
        chord(0);
        for (t = fm1_ms; !snd_quiet() && fm1_ms - t < 60000u;)
            dac_half();
        t = fm1_ms - t;
        n++;
        sum += t;
        over += t >= 5000u;
        if (t > worst) { worst = t; wi = i; }
        if (t >= 60000u) { jr_name_of(i, nm); printf("  never quiet: %u %s\n", i, nm); }
    }
    jr_name_of(wi, nm);
    CK(worst < 60000u, "%u presets, a chord let go: quiet after %u ms on average, %u over 5 s, the longest %u ms (%u %s)", n, sum / n, over, worst, wi, nm);
}

/* ---- 6. the preset playing comes back at power-on (yei_last.c) ---- */
static uint32_t at(void) { return jr_cur(&trk[0]); }
static void t_last(void)
{
    uint32_t g, i, n, e, ok, bad_g = 0, t, x;
    int32_t r, own;
    no_last = 0;
    power_on();
    for (g = n = 0; g < YEI_NGRP; g++)
        for (i = 0; i < yg_count(g); i += 37u) {
            uint32_t p = g * YEI_GSIZE + i;
            if (g == YEI_GU || !jr_load_q(p, 1))
                continue;
            n++;
            run(100);
            chord(1);                            /* played at once, the keys never up, switched off 10.4 s after */
            run(10300);
            reboot();
            if (at() != p)
                bad_g++, printf("  preset %u: came back as %u\n", (unsigned)p, (unsigned)at());
        }
    CK(n > 20u && !bad_g, "a preset chosen, a chord at once, the power off 10.4 s later, keys down: %u presets of every synth, %u not back", n, bad_g);

    power_on();                                  /* a J-FAV one, and one the user has saved over */
    up_rec_from(&rr, TSEL);
    up_set_name(&rr, 0, "FAV");
    ok = up_put(4, &rr) == 0;
    run(2000);
    ok &= jr_load_q(YEI_GU * YEI_GSIZE + 4u, 1);
    run(600);
    reboot();
    CK(ok && at() == YEI_GU * YEI_GSIZE + 4u && trk[0].user == 5u, "a J-FAV sound comes back (%u)", (unsigned)at());

    power_on();                                  /* a note played as soon as chosen: nothing written on it */
    jr_load_q(70, 1);
    TSEL->p[P_REL] = 10;
    x = n_prog;
    run(200);
    chord(1);
    run(2000);
    ok = n_prog == x;
    chord(0);
    for (t = fm1_ms; n_prog == x && fm1_ms - t < 30000u;)
        pass();
    n = n_prog - x;
    ok &= n == 4u && snd_quiet();
    CK(ok, "a chord 0.2 s after the choice: nothing written while it sounds; at the first silence, %u ms after the keys", (unsigned)(fm1_ms - t));

    power_on();                                  /* the sound: no step from the write, no erase */
    chord(1);
    run(1500);
    own = rough(frames() - FS / 2, frames());
    e = n_erase;
    x = n_prog;
    t = frames();
    TSEL->preset++;                              /* (the number alone: the sound stays) */
    run(10500);
    r = rough(t, frames());
    CK(n_prog == x + 4u && n_erase == e && smooth(r, own), "written over a held chord: 4 bytes, no erase; the largest step %d (own %d)", r, own);

    power_on();                                  /* many: the sectors take turns, the last always back */
    e = n_erase;
    for (i = 0, ok = 1; i < 2400u; i++) {
        jr_load_q(i * 7u % 64u, 1);
        last.t[0] = fm1_ms - LAST_MS;
        last.seen[0] = (uint16_t)at();
        last_poll();
        snd_ms = 0;
        if (i % 97u == 0u || (last.pos < 3u)) {
            uint32_t p = at();
            reboot();
            ok &= at() == p;
        }
    }
    CK(ok && n_erase - e <= 5u, "2400 presets one after the other: the last one back every time, %u erases", (unsigned)(n_erase - e));

    for (x = 0, ok = 1; x < 2u; x++)             /* the power cut after every byte: the new one or the one before */
        for (i = 0; i < 300u; i++) {
            uint32_t a, b;
            power_on();
            jr_load_q(9, 1);
            run(600);
            if (x) {                             /* .. and while the other sector takes over */
                last.pos = LAST_NEXT;
                for (b = 0; b < LAST_NEXT; b++)
                    st_prog(last_off(last.sec) + 8u + b * 4u, &(uint32_t){9u | (~9u & 0xFFFFu) << 16}, 4u);
            }
            jr_load_q(70, 1);
            snd_ms = 0;
            last.seen[0] = 70, last.t[0] = fm1_ms - LAST_MS;
            cut_at = (long)i;
            last_poll();
            if (!dead)
                last_poll();                     /* (the other sector's second record: the preset or VOLUME) */
            a = dead;
            cut_at = -1;
            reboot();
            ok &= at() == 70u || at() == 9u;
            if (!a) {
                ok &= at() == 70u;
                break;
            }
        }
    CK(ok, "a power cut after every byte: the new preset or the one before, never another");

    power_on();                                  /* a project 4 restored from the editor over the log */
    jr_load_q(9, 1);
    run(1000);
    project_capture(&proj_scratch);
    proj_pack(&proj_wire, &proj_scratch);
    ok = !st_save(OBJ_PROJECT0 + 3u, &proj_wire, sizeof proj_wire);
    ok &= !st_save(OBJ_PROJECT0 + 3u, &proj_wire, sizeof proj_wire);
    jr_load_q(70, 1);
    run(6000);
    reboot();
    CK(ok && at() == 70u, "project 4 restored from the editor, both sectors: the preset chosen after it still comes back");

    power_on();                                  /* an erase nobody asked for: 3 s after the last sound */
    for (i = 0; i < 3u; i++) {
        power_on();
        TSEL->p[P_REL] = 0;
        if (!i)
            last.pos = LAST_NEXT;
        chord(1);
        run(500);
        if (i == 1u)
            persist_pending = 1;
        if (i == 2u)
            nor[ys_sec(5) + 100u] = 0, ys.idle_todo = 1;
        chord(0);
        e = n_erase;
        run(2900);
        ok = n_erase == e;
        for (t = fm1_ms; n_erase == e && fm1_ms - t < 5000u;)
            pass();
        CK(ok && n_erase > e, "%s: no erase within 3 s of the last sound, then %u ms later", i == 0 ? "the preset's other sector" : i == 1u ? "the settings" : "the store's erase ahead", (unsigned)(fm1_ms - t));
    }

    for (i = 0; i < 3u; i++) {                   /* QA Y61-06: the global values come back without a long wait */
        static const uint32_t WAIT[3] = {60000, 3000, 14000};
        int32_t v = song.g[G_DTIME];
        power_on();
        jr_load_q(70, 1);
        run(WAIT[i]);
        v = song.g[G_DTIME] == GP[G_DTIME].min ? GP[G_DTIME].max : GP[G_DTIME].min;
        song.g[G_DTIME] = (int16_t)v;
        run(12000);
        x = n_erase;
        ok = as.gsaved == autosave_gsig();
        for (t = 0; t < 40u; t++) {              /* .. and presets after it, 5 s each: no more erases */
            jr_load_q(t % 9u, 1);
            run(5000);
        }
        CK(ok && n_erase <= x + 1u, "a preset, %u s, a global value: written within 12 s; 40 presets after it: %u erases", (unsigned)(WAIT[i] / 1000u), (unsigned)(n_erase - x));
    }

    /* 0.6.2 (JJ): VOLUME comes back too */
    power_on();
    for (i = 0, ok = 1; i < 1024u; i += 31u) {
        int32_t was = smk_master;
        smk_master = (int32_t)i;
        run(600);
        reboot();
        ok &= smk_master == (i < LAST_VMIN ? was : (int32_t)i);
    }
    CK(ok, "VOLUME 0 to 10 in 34 steps, the power off 0.6 s after each: back where it was; under 1.0 the level before it");
    for (i = 1, ok = 1; i <= 10u; i++) {         /* QA Y62-03: faded out in 1 to 10 s, then off */
        uint32_t q;
        power_on();
        smk_master = 818;
        run(1000);
        for (q = 0; q < 100u; q++)
            smk_master = 818 - 818 * (int32_t)(q + 1u) / 100, run(i * 10u);
        run(2000);
        reboot();
        ok &= smk_master == 818;
    }
    CK(ok, "VOLUME 8.0 faded to 0 in 1 to 10 s, the power off: back at 8.0, not at the last step on the way down");
    power_on();                                  /* QA Y62-04: the log full, no rest of 3 s: a new preset still written */
    run(600);
    last.pos = LAST_NEXT;
    chord(1);
    last.t[1] = fm1_ms - 60000u;
    jr_load_q(70, 1);
    for (i = 0; i < 12u; i++)
        chord(1), run(1000);
    CK(last.saved[0] == 70u, "the log at its change of sector, no silence for it: a new preset is written all the same");
    power_on();
    run(4000);
    chord(1);
    run(1500);
    own = rough(frames() - FS / 2, frames());
    x = n_prog;
    e = n_erase;
    smk_master = 500;                            /* (this test's sound does not follow it: the write alone) */
    t = frames();
    run(9000);
    ok = n_prog == x;
    run(3000);
    r = rough(t, frames());
    ok &= own > 0 && n_prog == x + 4u && n_erase == e && smooth(r, own);
    reboot();
    CK(ok && smk_master == 500 && at() == 0u, "VOLUME moved over a held chord: 4 bytes 10 s later, no erase, the largest step %d (own %d); it and the preset back", r, own);
    power_on();                                  /* the sound playing, the knob going on: nothing written while it moves */
    run(4000);
    x = n_prog;
    for (i = 0; i < 100u; i++)
        smk_master = 300 + (int32_t)i, run(100);
    ok = n_prog == x;
    run(600);
    CK(ok && n_prog == x + 4u, "VOLUME turned for 10 s: one record, when it stops");
    for (x = 0, ok = 1; x < 2u; x++)             /* the power cut after every byte, also while the other sector takes over */
        for (i = 0; i < 300u; i++) {
            uint32_t a, b;
            power_on();
            jr_load_q(9, 1);
            smk_master = 400;
            run(600);
            if (x) {
                for (b = last.pos; b < LAST_NEXT; b++)
                    st_prog(last_off(last.sec) + 8u + b * 4u, &(uint32_t){9u | (~9u & 0xFFFFu) << 16}, 4u);
                last.pos = LAST_NEXT;
            }
            smk_master = 900;
            snd_ms = 0;
            last.seen[1] = LAST_VOL + 900u, last.t[1] = fm1_ms - LAST_MS;
            cut_at = (long)i;
            last_poll();
            if (!dead)
                last_poll();
            a = dead;
            cut_at = -1;
            reboot();
            ok &= at() == 9u && (smk_master == 900 || smk_master == 400);
            if (!a) {
                ok &= smk_master == 900;
                break;
            }
        }
    CK(ok, "a power cut after every byte of VOLUME's record: the new level or the one before, the preset kept");
    power_on();                                  /* a log of 0.6.1's: the preset, VOLUME as it was then */
    jr_load_q(9, 1);
    run(600);
    reboot();
    {
        uint16_t lr[2] = {YEI_NONE, YEI_NONE};
        uint32_t b, q = last_scan(last.sec, lr), w;
        for (b = ok = 0; b < q; b++)
            if (!st_read(last_off(last.sec) + 8u + b * 4u, &w, 4u))
                ok += (w & 0xFFFFu) >= YEI_NPRESET;
        CK(lr[0] == 9u && ok >= 1u, "0.6.1 reading this log takes VOLUME's records (%u) for bad ones, and finds the preset", (unsigned)ok);
    }

    power_on();                                  /* why it was lost before */
    no_last = 1;
    jr_load_q(70, 1);
    run(200);
    for (i = 0; i < 10u; i++)
        chord(1), run(1500), chord(0), run(1500);
    run(8000);
    reboot();
    no_last = 0;
    printf("yei quiet: (the autosave alone: chosen, 30 s played, switched off 8 s after: %s)\n", at() == 70u ? "back" : "lost");
}

/* (0.7.6) the editor's 90 YEI_LOAD, 91 YEI_STORE, 92 YEI_NOW and 103 SOUND_VER */
static void t_ed76(void)
{
    uint8_t a[20];
    int rc;
    uint32_t u = YEI_GU * YEI_GSIZE + 3u;
    a[0] = 200 & 127, a[1] = 200 >> 7;
    ask(ED_YEI_LOAD, a, 2, &rc);
    CK(rc == 0 && jr_cur(TSEL) == 200u, "90 YEI_LOAD 200 (a J-106 preset past 127): rc %d, plays %u", rc, (unsigned)jr_cur(TSEL));
    a[0] = 321 & 127, a[1] = 321 >> 7;
    ask(ED_YEI_LOAD, a, 2, &rc);
    CK(rc == 0 && jr_cur(TSEL) == 321u, "90 YEI_LOAD 321 (J-PRO): rc %d, plays %u", rc, (unsigned)jr_cur(TSEL));
    ask(ED_YEI_NOW, a, 0, &rc);
    CK(rc == 0, "92 YEI_NOW: unchanged (%d)", rc);
    TSEL->p[P_TST] = (int16_t)(TSEL->p[P_TST] ^ 5);
    jr_dirty = 1, jr_dirty_of = 321;
    ask(ED_YEI_NOW, a, 0, &rc);
    CK(rc == 1, "92 YEI_NOW: changed (%d)", rc);
    a[0] = 322 & 127, a[1] = 322 >> 7, a[2] = 0;
    ask(ED_YEI_STORE, a, 3, &rc);
    CK(rc == 1 && !yei_store_edited(322), "91 YEI_STORE on a preset it does not play: rc 1 (%d), nothing written", rc);
    a[0] = 321 & 127, a[1] = 321 >> 7, a[2] = 'E', a[3] = 'D', a[4] = 0;
    ask(ED_YEI_STORE, a, 5, &rc);
    {
        char n[16] = "";
        uint32_t i;
        for (i = 0; i < 4000u && !yei_store_edited(321); i++)
            pass();
        yei_store_load(321, 0, n);
        CK(rc == 0 && yei_store_edited(321) && !strcmp(n, "ED") && !jr_dirty, "91 YEI_STORE 321 \"ED\": rc %d, edited %d, name %s, the asterisk gone", rc, yei_store_edited(321), n);
    }
    a[0] = (uint8_t)(u & 127u), a[1] = (uint8_t)(u >> 7), a[2] = 'F', a[3] = 0;
    ask(ED_YEI_STORE, a, 4, &rc);
    CK(rc == 0 && TSEL->user == 4 && jr_cur(TSEL) == u, "91 YEI_STORE on J-FAV 4: rc %d, the track plays it (%u)", rc, (unsigned)jr_cur(TSEL));
    a[0] = (uint8_t)((u + 17u) & 127u), a[1] = (uint8_t)((u + 17u) >> 7);
    ask(ED_YEI_LOAD, a, 2, &rc);
    CK(rc == 1 && jr_cur(TSEL) == u, "90 YEI_LOAD of an empty J-FAV: rc 1 (%d), the sound stays", rc);
    {   /* (Web, 24-Dec) a J-DX7 voice that is none of the Yei's 64 (LIVEnPERF's TINE EP ..): 91 saves it on a J-FAV slot
         * with its voice, and it comes back the same after another sound */
        uint32_t x = YEI_GQ * YEI_GSIZE, f = YEI_GU * YEI_GSIZE + 9u, tr = (uint32_t)(TSEL - trk), i;
        uint8_t v[FP_SIZE];
        a[0] = (uint8_t)(x & 127u), a[1] = (uint8_t)(x >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        fm6_patch[tr][FP_FB] = (uint8_t)((fm6_patch[tr][FP_FB] + 3u) & 7u);
        fm6_patch[tr][FP_ALG] = (uint8_t)((fm6_patch[tr][FP_ALG] + 5u) & 31u);
        fm6_adopt(tr);
        memcpy(v, fm6_patch[tr], sizeof v);
        a[0] = (uint8_t)(f & 127u), a[1] = (uint8_t)(f >> 7), a[2] = 'O', a[3] = 'W', a[4] = 'N', a[5] = 0;
        ask(ED_YEI_STORE, a, 6, &rc);
        CK(rc == 0 && TSEL->user == 10, "91 YEI_STORE of a J-DX7 voice of its own on J-FAV 10: rc %d", rc);
        for (i = 0; i < 4000u; i++)
            pass();
        a[0] = (uint8_t)((x + 7u) & 127u), a[1] = (uint8_t)((x + 7u) >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        for (i = 0; i < 200u; i++)
            pass();
        CK(memcmp(v, fm6_patch[tr], sizeof v) != 0, "another J-DX7 sound: another voice (%d)", rc);
        a[0] = (uint8_t)(f & 127u), a[1] = (uint8_t)(f >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        for (i = 0; i < 200u; i++)
            pass();
        CK(rc == 0 && !memcmp(v, fm6_patch[tr], sizeof v), "J-FAV 10 again: the voice saved, byte for byte (rc %d)", rc);
        /* .. and as the user's version of the factory preset it plays */
        a[0] = (uint8_t)((x + 3u) & 127u), a[1] = (uint8_t)((x + 3u) >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        for (i = 0; i < 200u; i++)
            pass();
        fm6_patch[tr][FP_FB] = (uint8_t)((fm6_patch[tr][FP_FB] + 2u) & 7u);
        fm6_patch[tr][FP_ALG] = (uint8_t)((fm6_patch[tr][FP_ALG] + 9u) & 31u);
        fm6_adopt(tr);
        memcpy(v, fm6_patch[tr], sizeof v);
        a[2] = 0;
        ask(ED_YEI_STORE, a, 3, &rc);
        CK(rc == 0, "91 YEI_STORE of a J-DX7 voice of its own as its factory preset's version: rc %d", rc);
        for (i = 0; i < 4000u; i++)
            pass();
        a[0] = (uint8_t)((x + 7u) & 127u), a[1] = (uint8_t)((x + 7u) >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        for (i = 0; i < 200u; i++)
            pass();
        CK(memcmp(v, fm6_patch[tr], sizeof v) != 0, "another J-DX7 sound in between (%d)", rc);
        a[0] = (uint8_t)((x + 3u) & 127u), a[1] = (uint8_t)((x + 3u) >> 7);
        ask(ED_YEI_LOAD, a, 2, &rc);
        for (i = 0; i < 200u; i++)
            pass();
        CK(rc == 0 && !memcmp(v, fm6_patch[tr], sizeof v), "the preset again: its version's voice, byte for byte (rc %d)", rc);
        ask(ED_YEI_RESET, a, 2, &rc);
        for (i = 0; i < 4000u; i++)
            pass();
    }
    shed_count = 5, voice_kills = 3;
    a[0] = 1;
    ask(ED_YEI_LOADSTAT, a, 1, &rc);
    CK(rc == 0 && !shed_count && !voice_kills, "93 YEI_LOADSTAT 1: answers (given up's high byte %d), then the counters from zero", rc);
    ask(ED_SOUND_VER, a, 0, &rc);
    CK(rc == 1, "103 SOUND_VER answers, the last engine's version 1 (%d)", rc);
    ask(ED_YEI_INFO, a, 0, &rc);
    a[0] = 321 & 127, a[1] = 321 >> 7;
    ask(ED_YEI_RESET, a, 2, &rc);
}
int main(void)
{
    host_tracks_init();
    t_held("BT SAVE, J-106", 0, 0);
    t_held("J-FAV, J-106", 5, 3);
    {
        uint32_t g;
        for (g = 0; g < YEI_NGRP; g++)
            if (g != YEI_GU && YEI_GROUPS[g].engi == ENGI_FM6)
                break;
        if (g < YEI_NGRP)
            t_held("J-FAV, J-DX7", g * YEI_GSIZE, 9);
    }
#ifdef SV_TAIL_MS
    t_long();
#endif
    t_auto();
    t_editor();
#ifdef SND_QUIET_MS
    t_queue();
    t_cuts();
    t_tails();
    t_last();
#else
    CK(0, "several saves waiting, power cuts: not in this firmware");
#endif
    t_ed76();
    {   /* (0.7.9) REV TIME moves G_RSIZE under a REV TYPE: the type shown must stay the one chosen at every size,
         * so no two types of one model may share their damping */
        int32_t r, sz, nb = 0;
        for (r = 0; r < JR_NRT; r++)
            for (sz = 0; sz < 128; sz++) {
                song.g[G_RTYPE] = JR_RTG[r], song.g[G_RDAMP] = JR_RDP[r], song.g[G_RSIZE] = (int16_t)sz;
                nb += jr_rtype() != r;
            }
        CK(nb == 0, "REV TYPE keeps its name at every REV TIME (every type x 128 sizes):");
    }
    {   /* (0.7.9, QA Y79-5, Y79-6) the REV TYPE knob, also with one type only: it draws, and a turn that finds
         * no other type leaves the REV TIME the player chose */
        char n[32], v[32];
        uint8_t pg = jr_page, ag = jr_arpg;
        int32_t j, kj = -1, r, x, nb = 0;
        jr_arpg = 0, jr_page = 2;
        for (j = 0; j < 8; j++)
            if (jr_knob((uint32_t)j) && jr_knob((uint32_t)j)->param == YEI_K_REVTYPE) kj = j;
        CK(kj >= 0, "the FX page has the REV TYPE knob:");
        if (kj >= 0) {
            for (r = 0; r < JR_NRT; r++) {
                song.g[G_RTYPE] = JR_RTG[r], song.g[G_RDAMP] = JR_RDP[r], song.g[G_RSIZE] = 68;
                x = jr_kshow((uint32_t)kj, n, v);
                nb += x < 0 || x > 100 || strcmp(v, JR_RTN[r]);
                if (r == 0) jr_turn((uint32_t)kj, -1), nb += song.g[G_RSIZE] != 68;
                if (r == JR_NRT - 1) jr_turn((uint32_t)kj, 1), nb += song.g[G_RSIZE] != 68;
            }
            CK(nb == 0, "REV TYPE draws 0..100 with its name, and a turn past the last type keeps REV TIME:");
        }
        jr_page = pg, jr_arpg = ag;
    }
    printf("yei quiet: %s (%d FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
