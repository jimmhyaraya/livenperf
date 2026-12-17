/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 "La pantalla principal muestra sonidos" (2026-12-17): automatic assignment of sounds to the hidden tracks
 * T1-T3 (v20-sonidos/fase1-dependencias-T1T3-es.txt A1/A2, modelo-datos-hechos-es.txt point 7). The whole firmware on
 * the host (tests/editor_host.c: UI, audio, flash in RAM), the main loop as main.c runs it. FM-1, or the SMK-37 with
 * -DBOARD_SMK37=1. Nothing here changes the firmware.
 *
 * Two groups:
 *   BASE  (always): what the device does today with the primitives 1.4/2.0 has (track_select, lnp_snd_on, LATCH,
 *         lnp_go, SHOW, STOP): no hanging notes when the sound / track / song / mode changes under a held key or a
 *         LATCH, no flash write in SHOW. They are the comparison line for the contract.
 *   C-xx  (only with -DQA_V20_CONTRACT=1: run_asig.sh sets it when firmware/src has lnp_play_place): the contract
 *         lnp_play_place(n) / lnp_place_of(i). Without it each prints "PENDIENTE CONTRATO" and does not fail.
 *
 * The contract as this test reads it (adjust the ASIG_* macros below, not the cases, if Core's names differ):
 *   ASIG_PLAY(i)    choose list place i (0-based: 0..14 the sounds, 15 the drums) -> lnp_play_place(ASIG_PLACE_BASE + i)
 *   ASIG_SND(i)     the song's v4 sound (0..15) behind list place i -> lnp_place_of(i)
 *   ASIG_LATCHED(t) track t held by LATCH (today: lnp_latch's one track; 2.0: up to 3)
 *   ASIG_LATCH_ON() LATCH on for the chosen sound (today: lnp_latch_tgl when the chosen track is not latched)
 *   ASIG_LATCH_OFF_ALL() every LATCH off (today: lnp_latch_tgl when on)
 * A place sounds on track t when lnp_tsnd[t] == ASIG_SND(i) (lnp_song.c: song.sel / lnp_tsnd stay internal data).
 * Exit 0: no failure (PENDIENTE does not count). */
#ifndef LNP_ATUN
#define LNP_ATUN 1                                       /* (MY ATUN: 16 sounds, the drums the 7th) */
#endif
#include "editor_host.c"
#ifdef ASIG_MOCK_MODEL                                   /* (the harness's self-test: a reference model, asig_mock.h) */
#include "asig_mock.h"
#endif

#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#ifndef ASIG_PLACE_BASE
#define ASIG_PLACE_BASE 0
#endif
#ifndef ASIG_PLAY
#define ASIG_PLAY(i) lnp_play_place((uint32_t)(i) + ASIG_PLACE_BASE)
#endif
#ifndef ASIG_SND
#define ASIG_SND(i) ((uint32_t)lnp_place_of((uint32_t)(i)))
#endif
#ifndef ASIG_LATCHED
#define ASIG_LATCHED(t) (lnp_latch && ((lnp_latch >> 8) & 3u) == (uint32_t)(t))
#endif
#ifndef ASIG_LATCH_ON
#define ASIG_LATCH_ON() do { if (!ASIG_LATCHED(song.sel)) lnp_latch_tgl(); } while (0)
#endif
#ifndef ASIG_LATCH_OFF_ALL
#define ASIG_LATCH_OFF_ALL() do { if (lnp_latch) lnp_latch_tgl(); } while (0)
#endif
#define BOARD_NAME (BOARD_SMK37 ? "SMK-37" : "FM-1")

static int fails, pend, oks;
static const char *cur_case = "";
#define CHECK(c, ...) do { if (!(c)) { printf("asig %s: FAIL %s: ", BOARD_NAME, cur_case); printf(__VA_ARGS__); \
                                          printf("\n"); fails++; } else oks++; } while (0)
static void pending(const char *id, const char *what)
{
    printf("asig %s: PENDIENTE CONTRATO %s: %s\n", BOARD_NAME, id, what);
    pend++;
}

/* ---------------------------------------------------------------- the main loop, as main.c (and fuzz_test.c) --- */
static uint32_t show_writes;                             /* flash erases + programs in frames that began and ended in SHOW */
static void frame(void)
{
    uint32_t show0 = lnp_show, w0 = fl_erases + fl_progs;
    audio_blocks(22);
    ed_service();
    ui_input();
    ui_leds();
#if BOARD_SMK37
    lnp_smk_poll();
#elif LNP_PADS
    lnp_pads_poll();
#endif
    ui_draw();
    if (!lnp_show) {
        autosave_tick();
        sections_flush();
    }
    lnp_poll();
    fm1_ms += 16;
    if (show0 && lnp_show)
        show_writes += fl_erases + fl_progs - w0;
}
static void frames(uint32_t n) { while (n--) frame(); }
static void ms(uint32_t m) { frames(m / 16u + 1u); }

/* the keys (as fuzz_test.c) */
#if BOARD_SMK37
#define NKEYS FM1_NKEY
static void key(uint32_t k, uint32_t vel)
{
    if (k >= FM1_NKEY || (vel != 0) == (((fm1_in.keys >> k) & 1u) != 0)) return;
    smk__key_event(k, vel);
}
#else
#define NKEYS 27u
static void key(uint32_t k, uint32_t vel)
{
    if (k >= 27u) return;
    if (vel) fm1_in.notes |= 1u << k;
    else fm1_in.notes &= ~(1u << k);
}
#endif
static void kdn(uint32_t k) { key(k, 100), frames(3); }
static void kup(uint32_t k) { key(k, 0), frames(3); }
static void all_up(void)
{
    uint32_t k;
    for (k = 0; k < NKEYS; k++) key(k, 0);
    frames(3);
}

static uint32_t gated(uint32_t t)                        /* voices of track t sounding with their gate on (a note held) */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += trk[t].v[i].active && trk[t].v[i].gate;
    return n;
}
static uint32_t gated_parts(void) { return gated(0) + gated(1) + gated(2); }
static uint32_t tracks_sounding(void) { return (gated(0) > 0) + (gated(1) > 0) + (gated(2) > 0); }
static void latch_off(void)
{
    if (lnp_latch) lnp_latch_tgl();
    ASIG_LATCH_OFF_ALL();
    frames(4);
}
static void stop(void)
{
    uint32_t i;
    for (i = 0; i < 8u && (song.playing || transport_req == 1u || lnp_w1); i++)
        transport_req = 2, frames(6);
}
/* the end of every case: everything let go, LATCH off, STOP, 3 s: nothing gated anywhere */
static void quiet_check(const char *when)
{
    all_up();
    latch_off();
    stop();
    ms(3000);
    CHECK(gated_parts() == 0u, "%s: notes left after everything let go, LATCH off, STOP, 3 s (T1 %u, T2 %u, T3 %u; "
          "arp %d/%d/%d, %u/%u/%u notes in the arp)", when, gated(0), gated(1), gated(2), trk[0].p[P_AMODE],
          trk[1].p[P_AMODE], trk[2].p[P_AMODE], trk[0].nheld, trk[1].nheld, trk[2].nheld);
    if (gated_parts()) {                                 /* (the next case starts quiet) */
        uint32_t t;
        for (t = 0; t < NPART; t++) trk[t].p[P_AMODE] = 0, trk[t].p[P_AHOLD] = 0;
        panic_req = (uint8_t)((1u << NTRK) - 1u), frames(60);
    }
}

/* two songs in the set: MY ATUN (song 0) and a copy with other sounds (song 1) */
static void setup(void)
{
    uint32_t i;
    harness_init();
    frames(200);
    if (lnp_cur == LNP_NONE || !lnp_used(0)) {
        printf("asig %s: FAIL setup: no factory song MY ATUN (lnp_cur %u)\n", BOARD_NAME, lnp_cur);
        exit(1);
    }
    for (i = 0; i < NPART; i++)
        apply_preset_to(&trk[i], (trk[i].preset + 2u + i) % ENGINES[trk[i].eng_req % NENGINES]->npresets);
    frames(10);
    if (lnp_put(1, 1) != 0)
        printf("asig %s: (setup: song 2 not stored; song changes go to song 1 only)\n", BOARD_NAME);
    lnp_set.n = 2, lnp_set.slot[0] = 0, lnp_set.slot[1] = 1;
    lnp_set_save();
    lnp_load_now(0);
    frames(60);
    track_select(0);
    frames(10);
}

/* ================================================================ BASE: today's primitives ================== */
static void base_cases(void)
{
    uint32_t e0, d0;

    cur_case = "B1 held key, the selected track changed";      /* the note-off goes to the track that took the note-on */
    track_select(0), frames(5);
    kdn(10);
    CHECK(gated(0) >= 1u, "the key sounds on T1 (%u)", gated(0));
    track_select(1), frames(5);
    kup(10), ms(500);
    CHECK(gated(0) == 0u && gated(1) == 0u, "the key let go on T2 selected: T1 %u, T2 %u still gated", gated(0), gated(1));
    quiet_check("B1");

    cur_case = "B2 held key, another sound loaded on its track"; /* the load restarts that track's voices */
    track_select(0), frames(5);
    kdn(12);
    track_select(1), frames(5), kdn(14);
    d0 = gated(1);
    lnp_snd_on(0, 1), frames(10);                       /* (sound 2 onto T1 under the held key) */
    kup(12), ms(500);
    CHECK(gated(0) == 0u, "T1 after its load and the key up: %u gated", gated(0));
    CHECK(gated(1) == d0, "T2 untouched by T1's load (%u before, %u after)", d0, gated(1));
    kup(14);
    quiet_check("B2");

    cur_case = "B3 LATCH, then a song change";
    track_select(0), frames(5);
    lnp_latch_tgl(), frames(3);
    kdn(10), kdn(14), kup(10), kup(14), ms(200);
    CHECK(gated(0) >= 2u, "LATCH holds the chord on T1 (%u)", gated(0));
    lnp_go(1), ms(300);
    CHECK(lnp_cur == 1u, "song 2 loaded (cur %u)", lnp_cur);
    CHECK(!lnp_latch, "the song change lets LATCH go (lnp_latch %04x)", lnp_latch);
    ms(2000);
    CHECK(gated_parts() == 0u, "nothing held after the song change (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    lnp_go(0), ms(200);
    quiet_check("B3");

    cur_case = "B4 LATCH + key held, SHOW in and out";
    track_select(1), frames(5);
    lnp_latch_tgl(), frames(3);
    kdn(9), kdn(13), kup(13), ms(100);
    lnp_show_enter(), ms(300);
    CHECK(lnp_show, "SHOW on");
    kup(9), ms(200);
    CHECK(gated(1) >= 1u, "in SHOW the latched notes go on (%u)", gated(1));
    lnp_show_exit(), ms(2000);
    CHECK(!lnp_show && !lnp_latch, "SHOW left, LATCH off (show %u latch %04x)", lnp_show, lnp_latch);
    CHECK(gated_parts() == 0u, "SHOW left: nothing held (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    quiet_check("B4");

    cur_case = "B5 ARP + LATCH playing, STOP and a cued song";
    track_select(2), frames(5);
    trk[2].p[P_AMODE] = 1, frames(5);
    lnp_latch_tgl(), frames(3);
    transport_req = 1, ms(300);
    CHECK(song.playing, "PLAY");
    kdn(8), kdn(12), kup(8), kup(12), ms(600);
    lnp_go(1), ms(200);                                 /* (cued: loads at STOP) */
    stop(), ms(300);
    CHECK(lnp_cur == 1u, "the cued song loaded at STOP (cur %u)", lnp_cur);
    ms(2000);
    CHECK(gated_parts() == 0u, "STOP + song: nothing held (T1 %u, T2 %u, T3 %u, arp notes %u)", gated(0), gated(1),
          gated(2), trk[2].nheld);
    trk[2].p[P_AMODE] = 0;
    lnp_go(0), ms(200);
    quiet_check("B5");

    cur_case = "B6 SHOW writes nothing";                 /* sound picks, LATCH, keys, song changes, PLAY / STOP */
    lnp_show_enter(), ms(300);
    e0 = fl_erases + fl_progs;
    {
        uint32_t i;
        for (i = 0; i < 12u; i++) {
            track_select(i % NPART), frames(3);
            lnp_snd_on(i % NPART, (i * 5u) % LNP_SND == 6u ? 7u : (i * 5u) % LNP_SND), frames(5);
            if (i % 3u == 0) lnp_latch_tgl(), frames(2);
            kdn(5u + i), kup(5u + i), ms(150);
            if (i == 4u) transport_req = 1, ms(400);
            if (i == 6u) lnp_go(1), ms(300);
            if (i == 8u) stop(), ms(200);
            if (i == 10u) lnp_go(0), ms(200);
        }
    }
    CHECK(fl_erases + fl_progs == e0, "%u flash erases / programs in SHOW", fl_erases + fl_progs - e0);
    lnp_show_exit(), ms(300);
    quiet_check("B6");

    cur_case = "B8 SHOW writes nothing: a SONG header edit pending when SHOW is entered";   /* (asig_known.txt ASIG-1) */
    {
        uint32_t w0;
        transport_req = 1, ms(300);                      /* (playing: the header's own save waits, lnp_midi.c) */
        song.g[G_BPM] = (int16_t)(song.g[G_BPM] + 7);    /* (SONG: BPM changed, as the SONG page does) */
        lnp_hdr_touch();
        ms(100);
        lnp_show_enter(), ms(300);
        stop(), ms(2000);                                /* (in SHOW the header's save never comes: !lnp_show) */
        w0 = fl_erases + fl_progs;
        lnp_go(1), ms(300);                              /* (a song change in SHOW, stopped) */
        CHECK(fl_erases + fl_progs == w0, "ASIG-1: the song change in SHOW wrote the pending header (%u erases + "
              "programs; lnp_load_now -> lnp_put_hdr)", fl_erases + fl_progs - w0);
        lnp_show_exit(), ms(300);
        lnp_go(0), ms(300);
    }
    quiet_check("B8");

    cur_case = "B7 the drums: a part sound never loads on the drum track";
    d0 = lnp_drum_snd;
    {
        uint32_t t;
        for (t = 0; t < NPART; t++) lnp_snd_on(t, (t + 1u) % LNP_SND == d0 ? 7u : (t + 1u) % LNP_SND), frames(5);
    }
    CHECK(lnp_drum_snd == d0 && is_drum(TDRUM), "the drum sound moved (%u -> %u)", d0, lnp_drum_snd);
    quiet_check("B7");
}

/* ================================================================ C: the 2.0 contract ========================= */
#if QA_V20_CONTRACT
static uint32_t nplaces;                                 /* the song's sound places in the list (15 at most) */
static uint32_t pl[16];                                  /* the first part places (list index) */
static uint32_t drum_place = 15u;
static int track_of(uint32_t i)                          /* the track list place i sounds on, -1: none */
{
    uint32_t t, s = ASIG_SND(i);
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == s) return (int)t;
    return -1;
}
static uint32_t tracks_with(uint32_t i)
{
    uint32_t t, n = 0, s = ASIG_SND(i);
    for (t = 0; t < NPART; t++) n += lnp_tsnd[t] == s;
    return n;
}
static void places_read(void)
{
    const lnp_song_t *s = lnp_song(lnp_cur);
    uint32_t i;
    nplaces = 0;
    for (i = 0; i < 15u; i++) {
        uint32_t v = ASIG_SND(i);
        if (v < LNP_SNDS && lnp_snd_kind(s, v) == LNP_SND_PART) pl[nplaces++] = i;
    }
}
static void play(uint32_t i) { ASIG_PLAY(i); frames(4); }
static void play_latched(uint32_t i, uint32_t k)        /* choose i, LATCH on for it, a key down and up */
{
    play(i);
    ASIG_LATCH_ON();
    frames(2);
    kdn(k), kup(k), ms(100);
}
static void contract_cases(void)
{
    int t0, t1, t2, t3;
    uint32_t g1, g2, d0, e0;
    places_read();
    CHECK(nplaces >= 5u, "MY ATUN lists at least 5 part sounds (%u)", nplaces);
    CHECK(ASIG_SND(drum_place) == lnp_drum_snd, "place 16 is the drums (place_of(15) %u, drum sound %u)",
          ASIG_SND(drum_place), lnp_drum_snd);
    if (nplaces < 5u) return;

    cur_case = "C1 one sound chosen, the keys play it";
    play(pl[0]);
    t0 = track_of(pl[0]);
    CHECK(t0 >= 0 && (uint32_t)t0 == song.sel, "place %u on a track (%d), the selected one (%u)", pl[0], t0, song.sel);
    kdn(10);
    CHECK(t0 >= 0 && gated((uint32_t)t0) >= 1u, "the key sounds on its track (%u)", t0 >= 0 ? gated((uint32_t)t0) : 0u);
    CHECK(tracks_sounding() == 1u, "only that track sounds (%u tracks)", tracks_sounding());
    kup(10);
    quiet_check("C1");

    cur_case = "C2 three sounds with LATCH: three tracks";
    play_latched(pl[0], 10), play_latched(pl[1], 12), play_latched(pl[2], 14);
    t0 = track_of(pl[0]), t1 = track_of(pl[1]), t2 = track_of(pl[2]);
    CHECK(t0 >= 0 && t1 >= 0 && t2 >= 0 && t0 != t1 && t1 != t2 && t0 != t2, "three different tracks (%d %d %d)", t0, t1, t2);
    CHECK(tracks_sounding() == 3u, "three sounding (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));

    cur_case = "C3 the 4th cuts the oldest, only it";
    g1 = t1 >= 0 ? gated((uint32_t)t1) : 0u, g2 = t2 >= 0 ? gated((uint32_t)t2) : 0u;
    play_latched(pl[3], 16);
    t3 = track_of(pl[3]);
    CHECK(t3 >= 0 && t3 == t0, "the 4th on the oldest's track (%d, oldest %d)", t3, t0);
    CHECK(track_of(pl[0]) < 0, "the oldest gone from the tracks (on %d)", track_of(pl[0]));
    CHECK(t1 >= 0 && gated((uint32_t)t1) == g1 && t2 >= 0 && gated((uint32_t)t2) == g2,
          "the other two go on: %u -> %u, %u -> %u voices", g1, t1 >= 0 ? gated((uint32_t)t1) : 0u, g2,
          t2 >= 0 ? gated((uint32_t)t2) : 0u);
    CHECK(tracks_sounding() <= 3u, "at most 3 synth tracks (%u)", tracks_sounding());
    CHECK(t3 >= 0 && gated((uint32_t)t3) == 1u, "the 4th's track: only its own note (%u)", t3 >= 0 ? gated((uint32_t)t3) : 0u);

    cur_case = "C4 a sound that already sounds is not doubled";
    play(pl[1]);
    CHECK(tracks_with(pl[1]) == 1u, "place %u on %u tracks", pl[1], tracks_with(pl[1]));
    CHECK(t1 >= 0 && track_of(pl[1]) == t1 && song.sel == (uint32_t)t1, "chosen again: its own track (%d, sel %u)",
          track_of(pl[1]), song.sel);
    CHECK(tracks_sounding() == 3u, "nothing cut (%u tracks)", tracks_sounding());
    quiet_check("C2-C4");

    cur_case = "C5 the keys play the chosen sound";
    play(pl[2]), kdn(11);
    t2 = track_of(pl[2]);
    play(pl[4]), kdn(15);
    t3 = track_of(pl[4]);
    CHECK(t3 >= 0 && t3 != t2 && gated((uint32_t)t3) == 1u, "key 2 on the newly chosen track %d (%u)", t3,
          t3 >= 0 ? gated((uint32_t)t3) : 0u);
    CHECK(t2 >= 0 && gated((uint32_t)t2) == 1u, "key 1 stays on its track %d (%u)", t2, t2 >= 0 ? gated((uint32_t)t2) : 0u);

    cur_case = "C6 a held note gets its note-off on its own track";
    kup(11), ms(400);
    CHECK(t2 >= 0 && gated((uint32_t)t2) == 0u, "key 1 let go with another sound chosen: %u left on track %d",
          t2 >= 0 ? gated((uint32_t)t2) : 0u, t2);
    kup(15);
    quiet_check("C5-C6");

    cur_case = "C7 a free track first; ARP and LATCH count as busy";
    play_latched(pl[0], 10);
    t0 = track_of(pl[0]);
    play(pl[1]);
    t1 = track_of(pl[1]);
    trk[t1 >= 0 ? (uint32_t)t1 : 0u].p[P_AMODE] = 1, frames(3);   /* (an arp running on it, latched) */
    ASIG_LATCH_ON();
    kdn(12), kup(12), ms(300);
    play(pl[2]);
    t2 = track_of(pl[2]);
    CHECK(t2 >= 0 && t2 != t0 && t2 != t1, "the 3rd on the free track (%d; LATCH %d, ARP %d)", t2, t0, t1);
    kdn(14), kup(14);
    play(pl[3]);                                         /* (the 3rd let go, not latched: its track is free again) */
    CHECK(track_of(pl[3]) == t2, "the 4th on the track let go (%d, free %d)", track_of(pl[3]), t2);
    ASIG_LATCH_ON();
    kdn(16), kup(16), ms(100);
    play(pl[4]);                                         /* (no free one: the oldest, the latched one) */
    CHECK(track_of(pl[4]) == t0, "the 5th on the oldest (%d, oldest %d)", track_of(pl[4]), t0);
    CHECK(t1 >= 0 && gated((uint32_t)t1) + trk[t1].nheld > 0u, "the arp goes on (%u voices, %u notes)",
          t1 >= 0 ? gated((uint32_t)t1) : 0u, t1 >= 0 ? trk[t1].nheld : 0u);
    if (t1 >= 0) trk[t1].p[P_AMODE] = 0;
    quiet_check("C7");

    cur_case = "C8 the drums are never taken";
    d0 = lnp_drum_snd, e0 = (uint32_t)TDRUM->p[P_E0];
    play_latched(pl[0], 10), play_latched(pl[1], 12), play_latched(pl[2], 14), play_latched(pl[3], 16),
        play_latched(pl[4], 18);
    CHECK(lnp_drum_snd == d0 && (uint32_t)TDRUM->p[P_E0] == e0 && is_drum(TDRUM), "drum sound %u -> %u, kit %u -> %u",
          d0, lnp_drum_snd, e0, (uint32_t)TDRUM->p[P_E0]);
    {
        uint8_t ts[3];
        memcpy(ts, lnp_tsnd, 3);
        play(drum_place);
        CHECK(!memcmp(ts, lnp_tsnd, 3), "the drums chosen: no synth track reloaded (%u %u %u -> %u %u %u)", ts[0], ts[1],
              ts[2], lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2]);
    }
    quiet_check("C8");

#ifdef ASIG_LINK
    cur_case = "C9 LINK takes 2 tracks";
    ASIG_LINK(pl[0], pl[1]);
    play_latched(pl[0], 10);
    CHECK(track_of(pl[0]) >= 0 && track_of(pl[1]) >= 0 && tracks_sounding() == 2u, "a linked place sounds on 2 tracks (%d %d, %u sounding)",
          track_of(pl[0]), track_of(pl[1]), tracks_sounding());
    play_latched(pl[2], 12), play_latched(pl[3], 14);
    CHECK(tracks_sounding() <= 3u, "at most 3 (%u)", tracks_sounding());
    quiet_check("C9");
#else
    pending("C9", "LINK by place takes 2 players (no LINK by place in the contract yet: -DASIG_LINK(a,b)=...)");
#endif

    cur_case = "C10 three latched, a song change";
    play_latched(pl[0], 10), play_latched(pl[1], 12), play_latched(pl[2], 14);
    lnp_go(1), ms(2000);
    lnp_go(0), ms(300);
    all_up(), ms(1000);
    CHECK(tracks_sounding() == 0u || lnp_latch, "after the song change nothing held but by LATCH (%u tracks)",
          tracks_sounding());
    quiet_check("C10");

    cur_case = "C11 three latched, SHOW in and out";
    lnp_show_enter(), ms(300);
    e0 = fl_erases + fl_progs;
    play_latched(pl[0], 10), play_latched(pl[1], 12), play_latched(pl[2], 14), play_latched(pl[3], 16);
    CHECK(tracks_sounding() <= 3u, "SHOW: at most 3 (%u)", tracks_sounding());
    CHECK(fl_erases + fl_progs == e0, "SHOW: sounds chosen wrote the flash (%u)", fl_erases + fl_progs - e0);
    lnp_show_exit(), ms(2000);
    CHECK(gated_parts() == 0u, "SHOW left: nothing held (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    quiet_check("C11");

    cur_case = "C12 three latched, PLAY, STOP";
    transport_req = 1, ms(200);
    play_latched(pl[0], 10), play_latched(pl[1], 12), play_latched(pl[2], 14);
    stop();
    quiet_check("C12");
}
#else
static void contract_cases(void)
{
    static const char *const C[][2] = {
        {"C1", "one sound chosen: it sounds on a track, the keys play it"},
        {"C2", "three sounds with LATCH: three sounding on different tracks"},
        {"C3", "the 4th cuts exactly the oldest, the other two go on (voices per track)"},
        {"C4", "a sound that already sounds is not doubled"},
        {"C5", "the keys play the chosen sound"},
        {"C6", "a note held across a sound change gets its note-off on its own track"},
        {"C7", "a free track first; ARP and LATCH count as busy"},
        {"C8", "the drums are never taken"},
        {"C9", "LINK by place takes 2 players"},
        {"C10", "three latched + a song change: no hanging notes"},
        {"C11", "three latched + SHOW in and out: no hanging notes, no flash write"},
        {"C12", "three latched + PLAY / STOP: no hanging notes"},
    };
    uint32_t i;
    for (i = 0; i < sizeof C / sizeof C[0]; i++)
        pending(C[i][0], C[i][1]);
}
#endif

int main(void)
{
    setup();
    base_cases();
    contract_cases();
    printf("asig %s: %s (%d checks ok, %d failures, %d PENDIENTE CONTRATO; contract %s)\n", BOARD_NAME,
           fails ? "FAIL" : "ok", oks, fails, pend, QA_V20_CONTRACT ? "built in" : "absent");
    return fails != 0;
}
