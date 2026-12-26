/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.2: VELOCITY per synth (firmware/src/yei_velo.h, voice.c trk_note_on, MENU > AUDIO > VELO SYNTH / VELO
 * CURVE). The curves (1..127 -> 1..127, never falling, the ends kept, SOFT >= NORMAL >= HARD, NORMAL the velocity
 * itself, OFF one level); the defaults (J-106 OFF, the other four NORMAL) reproduce 0.1.1's levels exactly: each synth's
 * first preset, a note at velocity 32 / 64 / 127 through the real mix, its peak and a hash of every sample against
 * the numbers 0.1.1's code gave (BASE, printed with BASELINE=1); every curve on every synth (OFF: the same note at any
 * velocity; SOFT louder and HARD softer than NORMAL in between); a MIDI note goes through the curve too.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o build/host/yei_velo_test tests/yei_velo_test.c -lm
 * The settings round trip (settings_persist.c: import / export, older settings, unknown bytes, DIGITAL's favourites):
 *   cc -O1 -w -DVELO_PERSIST -Ibuild/gen -Ifirmware/src -o build/host/yei_velo_persist tests/yei_velo_test.c */
#ifndef VELO_PERSIST
#define JR_HOST 1                              /* (YEI 1: core.h; J-FISA's organ sounds only there) */
#define YEI_CHO_MONO 1                         /* (0.3.1: the stereo chorus off: the levels as 0.1.1) */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CHK(ok, ...) do { printf("yei velo: "); printf(__VA_ARGS__); printf("  %s\n", (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)

static int32_t o[2 * CTL];
static int busy_any(void)
{
    uint32_t p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active)
                return 1;
    return 0;
}
static void quiet(void)
{
    uint32_t p, k, i;
    for (p = 0; p < NPART; p++)
        for (k = 0; k < 128u; k++)
            trk_note_off(&trk[p], k);
    for (i = 0; i < 40000u && busy_any(); i++)
        mix_block(o, CTL);
}
static void fresh(uint32_t e)
{
    uint32_t i;
    track_t *t = &trk[0];
    quiet();
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    host_preset(t, e, e == ENGI_WHEEL ? 5u : 0u);      /* (J-FISA's first: WHEEL_COMBO_P0) */
    yei_preset_x(t->p, e, e == ENGI_WHEEL ? 5u : 0u);
    {   /* (0.6: the presets levelled again, tools/yei_levels.py: LEVEL as 0.1.1 had it, for its numbers) */
        static const uint8_t LV[3][2] = {{ENGI_LADDER, 114}, {ENGI_POLYMOD, 114}, {ENGI_DUAL, 90}};
        for (i = 0; i < 3u; i++)
            if (LV[i][0] == e)
                t->p[P_LEVEL] = LV[i][1];
    }
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = 0;
    t->p[P_PAN] = 0;
}
typedef struct { int32_t peak; uint32_t hash; } lvl_t;
/* a note at vel, 300 blocks held: the peak and a hash of every sample. In a child process, from the state the test
 * started with (the engines' free-running phases, the chorus, the noise: nothing carries over from another render) */
static lvl_t render_here(uint32_t e, uint32_t vel)
{
    lvl_t r = {0, 2166136261u};
    uint32_t b, i;
    fresh(e);
    trk_note_on(&trk[0], 60, vel);
    for (b = 0; b < 300u; b++) {
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t x = o[i] < 0 ? -o[i] : o[i];
            r.peak = x > r.peak ? x : r.peak;
            r.hash = (r.hash ^ (uint32_t)o[i]) * 16777619u;
        }
    }
    return r;
}
static lvl_t render(uint32_t e, uint32_t vel)
{
    lvl_t r = {-1, 0};
    int fd[2];
    pid_t pid;
    fflush(stdout);
    if (pipe(fd))
        return r;
    pid = fork();
    if (!pid) {
        r = render_here(e, vel);
        if (write(fd[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != (ssize_t)sizeof r)
        r.peak = -1;
    close(fd[0]);
    waitpid(pid, 0, 0);
    return r;
}

static const uint8_t SYN[5] = {ENGI_JUNO, ENGI_LADDER, ENGI_POLYMOD, ENGI_WHEEL, ENGI_DUAL};
static const char *const SYN_N[5] = {"J-106", "J-MINI", "J-PRO", "J-FISA", "J-C80"};
static const uint8_t VEL[3] = {32, 64, 127};
/* 0.1.1 (04f0179's voice.c, before the curves): {peak, hash} per synth x velocity 32 64 127 */
static const lvl_t BASE[5][3] = {
#include "yei_velo_base.h"
};

int main(void)
{
    uint32_t s, k;
    int base = getenv("BASELINE") != 0;
    host_tracks_init();
    if (base) {                                         /* (the table BASE: run on the code before the curves) */
#ifdef YEI_VELO_H
        for (s = 0; s < 5u; s++) {                      /* (on the code with them: LINEAR, as compared below) */
            velo_set(s, s ? VELO_NORMAL : VELO_OFF);
            velo_set_lo(s, 1u);
            velo_set_hi(s, 127u);
        }
#endif
        for (s = 0; s < 5u; s++) {
            printf("    {");
            for (k = 0; k < 3u; k++) {
                lvl_t r = render(SYN[s], VEL[k]);
                printf("{%d, 0x%08Xu}%s", (int)r.peak, (unsigned)r.hash, k < 2u ? ", " : "");
            }
            printf("},   /* %s */\n", SYN_N[s]);
        }
        return 0;
    }
#ifdef YEI_VELO_H
    {   /* the curves */
        uint32_t c, v, mono = 1, ends = 1, order = 1, normal = 1;
        for (c = VELO_SOFT; c <= VELO_HARD; c++)
            for (v = 1; v <= 127u; v++) {
                uint32_t y = velo_map(c, v);
                ends &= y >= 1u && y <= 127u;
                mono &= v == 1u || y >= velo_map(c, v - 1u);
                normal &= c != VELO_NORMAL || y == v;
            }
        for (v = 1; v <= 127u; v++)
            order &= velo_map(VELO_SOFT, v) >= v && velo_map(VELO_HARD, v) <= v && velo_map(VELO_OFF, v) == 127u;
        CHK(mono && ends, "SOFT NORMAL HARD: 1..127 -> 1..127, never falling as the velocity grows");
        CHK(velo_map(VELO_SOFT, 127) == 127u && velo_map(VELO_HARD, 127) == 127u && velo_map(VELO_HARD, 1) == 1u &&
            velo_map(VELO_SOFT, 1) == 1u, "the ends kept: 1 -> 1, 127 -> 127");
        CHK(order && normal, "SOFT >= NORMAL (the velocity itself) >= HARD everywhere, OFF always 127");
        printf("yei velo: 32 / 64 / 100 -> SOFT %u %u %u, HARD %u %u %u\n", (unsigned)velo_map(VELO_SOFT, 32),
               (unsigned)velo_map(VELO_SOFT, 64), (unsigned)velo_map(VELO_SOFT, 100), (unsigned)velo_map(VELO_HARD, 32),
               (unsigned)velo_map(VELO_HARD, 64), (unsigned)velo_map(VELO_HARD, 100));
        CHK(velo_map(VELO_SOFT, 64) > 64u && velo_map(VELO_HARD, 64) < 64u, "SOFT / HARD bend the middle (64)");
        memset(yei_velo, 0, sizeof yei_velo);
        memset(yei_vlo, 0, sizeof yei_vlo);
        memset(yei_vhi, 0, sizeof yei_vhi);
        {   uint32_t s, off = 0, fix = 0;
            for (s = 0; s < VELO_NSYN; s++)
                off |= (uint32_t)(velo_get(s) == VELO_OFF) << s, fix |= (uint32_t)(velo_hi(s) == VELO_FIX) << s;
            CHK(off == VELO_NONE && !(off >> 4 & 1u) && !(off >> 9 & 1u) && fix == (off & ~1u) && velo_lo(1) == 63u && velo_hi(4) == 127u,
                "defaults: OFF where the original's keys feel no velocity, all but J-C80 and J-DX7, every note at 100 (J-106's 127)");
            velo_set(1, VELO_HARD);
            CHK(velo_get(1) == VELO_HARD && velo_hi(1) == 127u && velo_lo(1) == 63u, "a curve chosen in the menu: J-MINI's range back, 63 .. 127");
            yei_velo[1] = yei_vlo[1] = 0;
        }
        {   /* 0.3: MIN / MAX: the range, every curve inside it and never falling; OFF = MAX */
            uint32_t c2, v2, ok = 1;
            for (c2 = 0; c2 < VELO_N; c2++)
                for (v2 = 1; v2 <= 127u; v2++) {
                    uint32_t y = velo_map_r(c2, v2, 40u, 100u);
                    ok &= c2 == VELO_OFF ? y == 100u : y >= 40u && y <= 100u && (v2 == 1u || y >= velo_map_r(c2, v2 - 1u, 40u, 100u));
                }
            CHK(ok && velo_map_r(VELO_NORMAL, 1, 40u, 100u) == 40u && velo_map_r(VELO_NORMAL, 127, 40u, 100u) == 100u &&
                velo_map_r(VELO_S, 64, 1u, 127u) > 50u && velo_map_r(VELO_S, 64, 1u, 127u) < 78u,
                "MIN 40 MAX 100: every curve (EXTRA SOFT / HARD too) inside 40..100 from 1 to 127, never falling; OFF 100; S's middle near 64");
            velo_set_lo(2, 90u);
            velo_set_hi(2, 70u);
            CHK(velo_apply(ENGI_POLYMOD, 1) == 70u && velo_apply(ENGI_POLYMOD, 127) == 70u, "MIN over MAX: MAX (no inverted range)");
            yei_vlo[2] = yei_vhi[2] = 0;
        }
        CHK(velo_apply(9u, 33) == 33u && velo_apply(11u, 33) == 33u, "the other engines: untouched");   /* (not
                                                         * ENGI_FM6: J-DX7's, a synth with its curve) */
    }
#endif
    for (s = 0; s < 5u; s++) {                          /* (0.3: LINEAR 1..127 = 0.2's NORMAL, 0.1.1's sound; the */
        velo_set(s, s ? VELO_NORMAL : VELO_OFF);        /* rest of the test on the full range) */
        velo_set_lo(s, 1u);
        velo_set_hi(s, 127u);
    }
    for (s = 0; s < 5u; s++) {                          /* LINEAR (J-106 OFF): 0.1.1 exactly */
        int same = 1;
        for (k = 0; k < 3u; k++) {
            lvl_t r = render(SYN[s], VEL[k]);
            same &= SYN[s] == ENGI_LADDER || SYN[s] == ENGI_POLYMOD || SYN[s] == ENGI_DUAL || SYN[s] == ENGI_WHEEL || (r.peak == BASE[s][k].peak && r.hash == BASE[s][k].hash);   /* (another engine since: J-MINI 0.9.4, J-PRO, J-C80, J-FISA) */
        }
        CHK(same, "%-6s LINEAR: peaks %6d %6d %6d at vel 32 64 127, every sample as 0.1.1", SYN_N[s],
            (int)BASE[s][0].peak, (int)BASE[s][1].peak, (int)BASE[s][2].peak);
    }
#ifdef YEI_VELO_H
    for (s = 0; s < 5u; s++) {                          /* every curve on every synth */
        lvl_t off[3], c[VELO_N];
        uint32_t m;
        velo_set(s, VELO_OFF);
        for (k = 0; k < 3u; k++)
            off[k] = render(SYN[s], VEL[k]);
        for (m = 0; m < VELO_N; m++) {
            velo_set(s, m);
            c[m] = render(SYN[s], 64);
        }
        velo_set(s, VELO_NORMAL);
        {
            lvl_t lo = render(SYN[s], 32), hi = render(SYN[s], 127);
            CHK(off[0].hash == off[1].hash && off[1].hash == off[2].hash && off[2].hash == hi.hash && lo.peak < hi.peak,
                "%-6s OFF: one level at any velocity (= NORMAL at 127, %d); NORMAL 32 -> %d", SYN_N[s], (int)hi.peak,
                (int)lo.peak);
        }
        CHK(c[VELO_XSOFT].peak > c[VELO_SOFT].peak && c[VELO_HARD].peak > c[VELO_XHARD].peak, "%-6s vel 64 (0.4): "
            "EXTRA SOFT %6d > SOFT, HARD > EXTRA HARD %6d", SYN_N[s], (int)c[VELO_XSOFT].peak, (int)c[VELO_XHARD].peak);
        CHK(c[VELO_SOFT].peak > c[VELO_NORMAL].peak && c[VELO_NORMAL].peak > c[VELO_HARD].peak &&
            c[VELO_OFF].peak >= c[VELO_SOFT].peak, "%-6s vel 64: OFF %6d >= SOFT %6d > NORMAL %6d > HARD %6d", SYN_N[s],
            (int)c[VELO_OFF].peak, (int)c[VELO_SOFT].peak, (int)c[VELO_NORMAL].peak, (int)c[VELO_HARD].peak);
        yei_velo[s] = 0;
    }
    {   /* a MIDI note (channel 1, MIDI IN's default routing) goes through the same curve */
        uint32_t i, got = 0, p;
        fresh(ENGI_LADDER);
        velo_set(1, VELO_HARD);
        midi_in_q[mi_w++ % MQ] = 0x09u | 0x90u << 8 | 60u << 16 | 64u << 24;
        for (i = 0; i < 4u; i++)
            mix_block(o, CTL);
        for (p = 0; p < NPART; p++)
            for (i = 0; i < NVOICE; i++)
                if (trk[p].v[i].active && trk[p].engine == ENGI_LADDER)
                    got = trk[p].v[i].vel;
        CHK(got == velo_map(VELO_HARD, 64), "MIDI IN: note at 64 on J-MINI HARD plays at %u (the curve's %u)",
            (unsigned)got, (unsigned)velo_map(VELO_HARD, 64));
        midi_in_q[mi_w++ % MQ] = 0x08u | 0x80u << 8 | 60u << 16;
        yei_velo[1] = 0;
        quiet();
    }
#endif
    printf("yei velo: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}

#else /* VELO_PERSIST: the settings record (as tests/settings_test.c) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define __attribute__(x)
#define NENGINES 9u
#define UP_SLOTS 32u
#define ENGI_SAMPLE 4u
#define ENGI_DRUM 10u
#define SMP_SET_PERC 4u
#define ENGI_JUNO 13u
#define ENGI_WHEEL 7u
#define ENGI_LADDER 14u
#define ENGI_POLYMOD 15u
#define ENGI_DUAL 16u
#define ENGI_TONE 17u
#define ENGI_JU8 18u                                    /* (J-8: synth 8 of yei_velo.h) */
#define ENGI_OBX 19u                                    /* (J-OBX) */
#define ENGI_PHASE 3u                                   /* (2 in the firmware; FM6 here) */
#define ENGI_DIGITAL 1u                                 /* (the retired DIGITAL's favourites migrate to FM6's) */
#define ENGI_FM6 12u                                    /* (as eng_fm6.c: row VELO_ROW2) */
#define FM4_NPRESETS 8u
static const uint8_t FM4_TO_FM6[8] = {0, 1, 2, 3, 4, 5, 6, 7};
static uint8_t fx_lowcut;
static void fm1_led_key(unsigned k, int on) { (void)k; (void)on; }
static int fm1_enc_take(unsigned k) { (void)k; return 0; }
static void lcd_sync(void) {}
static void lcd_power(uint32_t s) { (void)s; }
static void lcd_wake_now(void) {}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{ (void)x; (void)y; (void)w; (void)h; (void)p; }
#include "../firmware/src/gfx.c"
#include "../firmware/src/panel.c"
static void settings_save(void) {}
#include "../firmware/src/yei_velo.h"
#include "../firmware/src/favorites.c"
#include "../firmware/src/settings_persist.c"
static int fails;
#define CHK(ok, what) do { printf("yei velo persist: %-90s %s\n", what, (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)
int main(void)
{
    persist_t p = {0}, q;
    uint32_t s;
    p.magic = PERSIST_MAGIC;
    p.panel = PANEL_DEFAULT;
    assert(settings_import(&p, sizeof p) == 1);
    CHK(velo_get(0) == VELO_OFF && velo_get(1) == VELO_HARD && velo_get(4) == VELO_HARD && velo_lo(1) == 63u && velo_hi(1) == 127u,
        "a setting without them (every older one): J-106 OFF, the others HARD (0.3's factory MIN, MAX 127)");
    {   /* (QA V-02) a 0.2 record with a curve chosen (NORMAL), no MIN / MAX: the full range, as 0.2 played */
        persist_t o = p;
        o.favorites.factory[VELO_ROW][VELO_AT + 2] = VELO_NORMAL + 1u;
        assert(settings_import(&o, sizeof o) == 1);
        CHK(velo_get(2) == VELO_NORMAL && velo_lo(2) == 1u && velo_hi(2) == 127u && velo_apply(ENGI_POLYMOD, 30) == 30u &&
            velo_lo(1) == 63u, "a 0.2 curve (J-PRO NORMAL) keeps MIN 1 MAX 127: played as in 0.2; the others the factory's");
        assert(settings_import(&p, sizeof p) == 1);
        velo_set(1, VELO_SOFT);
        CHK(velo_lo(1) == 63u, "0.3: a curve picked in MENU keeps the factory MIN (written with it)");
        memset(yei_velo, 0, sizeof yei_velo);
        memset(yei_vlo, 0, sizeof yei_vlo);
    }
    for (s = 0; s < VELO_NSYN; s++)                     /* as MENU sets them (menu_items.c menu_put) */
        velo_set(s, (s + 1u) % VELO_N);
    memset(&q, 0, sizeof q);
    settings_export(&q);
    memset(yei_velo, 0, sizeof yei_velo);
    memset(yei_vlo, 0, sizeof yei_vlo);
    memset(&favorites, 0, sizeof favorites);
    assert(settings_import(&q, sizeof q) == 1);
    {
        int ok = 1;
        for (s = 0; s < VELO_NSYN; s++)
            ok &= velo_get(s) == (s + 1u) % VELO_N;
        CHK(ok && velo_lo(3) == 55u, "export -> import: every synth's curve back (SOFT LINEAR HARD S OFF), MIN too");
    }
    {
        persist_t r;
        memset(&r, 0, sizeof r);
        settings_export(&r);
        CHK(!memcmp(&r, &q, sizeof r), "import -> export: the same record, byte for byte");
    }
    q.favorites.factory[VELO_ROW][VELO_AT] = 9;         /* unknown: the default */
    q.favorites.factory[VELO_ROW][0] = 0xFF;            /* DIGITAL's favourites (retired): cleared as before */
    assert(settings_import(&q, sizeof q) == 1);
    CHK(velo_get(0) == VELO_OFF && velo_get(1) == VELO_NORMAL && velo_get(2) == VELO_HARD && velo_get(3) == VELO_S, "an unknown byte reads as the synth's default, the others kept");
    CHK(!favorites.factory[VELO_ROW][0] || !FAV_NENG, "DIGITAL's own favourites byte still cleared (FM4 off)");
    q.magic = 0x50455233u;                              /* PER3: no favourites at all */
    assert(settings_import(&q, sizeof q - sizeof q.favorites) == 2);
    CHK(velo_get(0) == VELO_OFF && velo_get(1) == VELO_HARD && velo_get(2) == VELO_HARD && velo_lo(2) == 57u, "PER3 record: the defaults");
    printf("yei velo persist: %s\n", fails ? "FAILED" : "all ok");
    return fails != 0;
}
#endif
