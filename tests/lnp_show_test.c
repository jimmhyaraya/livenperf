/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: a whole show, then the Show channel fuzzed (the real firmware on the editor harness's RAM flash).
 *   1. three songs of two or three scenes, a setlist of the three, the Show channel 1, the pedal's default map;
 *      SHOW entered, PLAY. Ten simulated minutes of a set: pedal presses (song - / +, scene - / +, scene by number,
 *      sound - / +, TAP, LATCH, MUTE), each with its release, Program Changes, STOP and PLAY between songs.
 *   2. the Show channel fuzzed: random and malformed MIDI through the TRS parser (running status, data bytes alone,
 *      realtime bytes in the middle, SysEx cut short), CCs and notes without their release, bursts; the pedal's map
 *      changed at random between bursts.
 * Checks, all along: no flash erase or write while in SHOW; the song loaded is one of the set, the scene one of the
 * song's; every track parameter in range (params_check); the output bounded; MUTE let go at the end leaves sound;
 * after STOP every voice ends. Seeded: the same run every time. Built under ASan + UBSan by run_tests.sh. */
#define LNP_PARTS_KEEP 1                      /* (1.1: the parts gone from the unit; their code tested) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_show: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)
static uint32_t seed = 20261204u;
static uint32_t rn(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % (n ? n : 1u); }
static int32_t ob[2u * CTL];
static int32_t peak;

static void blocks(uint32_t n)                           /* audio, the UI's frame every ~12 ms */
{
    while (n--) {
        uint32_t i;
        mix_block(ob, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            int32_t a = ob[i] < 0 ? -ob[i] : ob[i];
            if (a > peak)
                peak = a;
        }
        fm1_ms += 1;                                     /* (CTL samples: 0.73 ms; a frame every ~16 blocks) */
        if (!(fm1_ms % 12u)) {
            ui_frame();
            lnp_poll();
        }
    }
}
static void msg(uint32_t st, uint32_t d1, uint32_t d2)   /* a well-formed message through the TRS parser */
{
    um_byte(st);
    um_byte(d1 & 127u);
    if ((st & 0xF0u) != 0xC0u && (st & 0xF0u) != 0xD0u)
        um_byte(d2 & 127u);
}
static void press(uint32_t cc)                            /* a pedal: CC on the Show channel, down then up */
{
    msg(0xB0u, cc, 127);
    blocks(40);
    msg(0xB0u, cc, 0);
    blocks(40);
}
static int in_set(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < lnp_set.n; i++)
        if (lnp_set.slot[i] == k)
            return 1;
    return 0;
}
static void invariants(const char *when)
{
    char why[160];
    CHECK(lnp_cur == LNP_NONE || in_set(lnp_cur), "%s: song %u not in the set", when, lnp_cur);
    CHECK(lnp_scene < lnp_scn_count(), "%s: scene %u of %u", when, lnp_scene, lnp_scn_count());
    CHECK(params_check(why, sizeof why), "%s: %s", when, why);
}
static uint32_t voices(void)
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active;
    return n;
}

int main(void)
{
    static const uint8_t ENG[3][3] = {{2, 5, 1}, {0, 3, 6}, {4, 2, 7}};
    uint32_t k, i, e0, p0, step, songs_seen = 0, scenes_seen = 0;
    harness_init();
    lnp_parts_on = 1;                                  /* (0.7: the parts hidden by default; these test them) */
    for (k = 0; k < 3u; k++) {                           /* three songs, two or three scenes each */
        for (i = 0; i < NPART; i++) {
            set_engine_of(&trk[i], ENG[k][i] % NENGINES);
            apply_preset_to(&trk[i], k + i);
            trk[i].engine = trk[i].eng_req;
            trk[i].p[P_AMODE] = (int16_t)(i == 1u);
        }
        song.g[G_BPM] = (int16_t)(96 + 12 * k);
        CHECK(lnp_put(k, 1) == 0, "save song %u", k + 1);
        lnp_load_now(k);
        for (i = 0; i < 2u + (k & 1u); i++) {            /* sound 1..3 stored, then scenes 2.. */
            song.sel = (uint8_t)(i % NPART);
            CHECK(lnp_put_snd(i, i % NPART) == 0, "song %u sound %u", k + 1, i + 1);
        }
        for (i = 1; i < 2u + (k & 1u); i++) {
            lnp_scn[i] = lnp_scn[0];
            lnp_scn[i].used = LNP_SCN_USED;
            lnp_scn[i].snd[0] = (uint8_t)(i % 3u);
            lnp_scn[i].drum = (uint8_t)((i << 1) | 1u);
        }
        lnp_set_touch();
        lnp_set_save();
    }
    lnp_set.n = 3;
    lnp_set.slot[0] = 0, lnp_set.slot[1] = 1, lnp_set.slot[2] = 2;
    lnp_pedset = 2u, lnp_rmt_sync();
    lnp_set.rsv[1] = 1;
    lnp_set_save();
    lnp_load_now(0);
    for (i = 0; i < 3u; i++)
        CHECK(lnp_used(i), "song %u stored", i + 1);
    lnp_show_enter();
    blocks(200);
    CHECK(lnp_show, "SHOW on");
    e0 = fl_erases, p0 = fl_progs;
    transport_req = 1;
    blocks(100);
    CHECK(song.playing, "playing");

    /* 1. a set: ten minutes, an action every ~1.5 s */
    for (step = 0; step < 400u; step++) {
        uint32_t c = rn(16), before = lnp_cur, sc = lnp_scene;
        switch (c) {
        case 0: press(20); break;                        /* song - */
        case 1: press(21); break;                        /* song + */
        case 2: case 3: case 4: press(22); break;        /* scene - */
        case 5: case 6: case 7: press(23); break;        /* scene + */
        case 8: msg(0xB0u, 25, rn(3)); blocks(40); msg(0xB0u, 25, 0); break;   /* scene by number */
        case 9: press(26 + rn(2)); break;                /* sound - / + */
        case 10: press(24); break;                       /* TAP */
        case 11: press(28); break;                       /* LATCH */
        case 12: press(29); blocks(400); press(29); break;   /* MUTE, a moment, back */
        case 13: msg(0xC0u, rn(4), 0); break;            /* PC: song n + 1 (a 4th: none) */
        case 14: transport_req = 2; blocks(600); transport_req = 1; break;   /* STOP, PLAY */
        default: { uint32_t j; for (j = 0; j < 4u; j++) { um_byte(0x90u); um_byte(48u + rn(24)); um_byte(100); }
                   blocks(200); for (j = 48; j < 72u; j++) msg(0x80u, j, 0); } break;   /* keys over MIDI */
        }
        blocks(1500u + rn(1000));
        songs_seen += lnp_cur != before;
        scenes_seen += lnp_scene != sc;
        invariants("set");
    }
    /* (a song asked for while playing is cued: it loads at STOP) */
    CHECK(songs_seen > 5u && scenes_seen > 40u, "the set moved: %u song changes, %u scene changes", songs_seen,
          scenes_seen);
    CHECK(fl_erases == e0 && fl_progs == p0, "the set wrote the flash in SHOW: %u erases, %u writes", fl_erases - e0,
          fl_progs - p0);

    /* 2. the Show channel fuzzed */
    for (step = 0; step < 3000u; step++) {
        uint32_t n = 1u + rn(12), j;
        for (j = 0; j < n; j++) {
            uint32_t r = rn(20);
            if (r < 6)
                msg(0xB0u | (rn(8) ? 0u : rn(16)), 16u + rn(20), rn(128));   /* CCs near the map, any value */
            else if (r < 9)
                msg((rn(2) ? 0x90u : 0x80u) | (rn(4) ? 0u : rn(16)), rn(128), rn(128));
            else if (r < 10)
                msg(0xC0u | rn(16), rn(128), 0);
            else if (r < 12)
                um_byte(rn(128));                            /* a data byte alone (running status) */
            else if (r < 13)
                um_byte(0xF8u + rn(8));                      /* realtime in the middle */
            else if (r < 14) {
                uint32_t q = rn(8);
                um_byte(0xF0u);
                while (q--)
                    um_byte(rn(128));                       /* SysEx, cut short or not */
                if (rn(2))
                    um_byte(0xF7u);
            } else
                um_byte(0x80u + rn(0x80));                   /* any status */
        }
        if (!rn(200)) {                                   /* the map changed (rehearsal only: in SHOW, a set) */
            uint32_t a = rn(LNP_PA);
            lnp_ped[a] = (uint8_t)(rn(3) == 0 ? LNP_PED_OFF : rn(2) ? 0x80u | (1u + rn(127)) : rn(128));
            lnp_ped_sync();
        }
        blocks(20u + rn(200));
        invariants("fuzz");
    }
    CHECK(fl_erases == e0 && fl_progs == p0, "the fuzz wrote the flash in SHOW: %u erases, %u writes", fl_erases - e0,
          fl_progs - p0);
    for (i = 0; i < 128u; i++) {                          /* every CC and note let go, MUTE off */
        msg(0xB0u, i, 0);
        msg(0x80u, i, 0);
    }
    lnp_mute = 0;
    lnp_hush = 0;
    lnp_latch_off();                                      /* (1.4.2: LATCH holds what was played until it is let go) */
    transport_req = 2;
    blocks(44100u * 6u / CTL);                            /* six seconds after STOP */
    CHECK(!song.playing, "stopped");
    CHECK(voices() == 0u, "after STOP: %u voices still sounding", voices());
    CHECK(peak < (1 << 27), "output bounded (peak %d)", peak);
    printf("lnp_show: a set of %u song and %u scene changes, then the Show channel fuzzed; %s\n", songs_seen,
           scenes_seen, fails ? "FAILED" : "ok");
    return fails != 0;
}
