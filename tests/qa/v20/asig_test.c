/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 "La pantalla principal muestra sonidos" (2026-12-17): the automatic assignment of the song's sounds to the
 * 3 hidden players (contract 2.0 v2, v20-sonidos/contrato-2.0-sonidos.txt section 2: lnp_play_place and company,
 * lnp_play.c). The whole firmware on the host (tests/editor_host.c: UI, audio, flash in RAM), the main loop as main.c
 * runs it. FM-1, or the SMK-37 with -DBOARD_SMK37=1. Nothing here changes the firmware.
 *
 * Two groups:
 *   BASE  (always): the 1.4 primitives (track_select, lnp_snd_on, LATCH, lnp_go, SHOW, STOP): no hanging notes when
 *         the sound / track / song / mode changes under a held key or a LATCH, no flash write in SHOW.
 *   C0-C18 (with -DQA_V20_CONTRACT=1: run_asig.sh sets it when firmware/src has lnp_play_place): the contract on the
 *         real firmware (the reference model asig_mock.h is gone: the firmware is the thing tested).
 * Exit 0: no failure. */
#ifndef LNP_ATUN
#define LNP_ATUN 1                                       /* (MY ATUN: 16 sounds, the drums the 7th) */
#endif
#include "editor_host.c"

#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#ifndef ASIG_PLAY
#define ASIG_PLAY(p) lnp_play_place((uint32_t)(p))       /* a place 0..15 (contract v2) */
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
#if BOARD_SMK37
static void tap(uint32_t id)                             /* a panel button tapped (as the HAL leaves it) */
{
    uint32_t bit = 1u << id;
    fm1_in.buttons |= bit, fm1_in.pressed |= bit, fm1_press_ms = fm1_ms, frames(3);
    fm1_in.buttons &= ~bit, fm1_in.released |= bit, frames(3);
}
#else
static void tap(uint32_t id)
{
    uint32_t bit = 1u << id;
    fm1_in.buttons |= bit, edges_btn |= bit, frames(3);
    fm1_in.buttons &= ~bit, frames(3);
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
/* contract 2.0 v2 (v20-sonidos/contrato-2.0-sonidos.txt section 2): places 0..15 (a place = the song's sound n,
 * lnp_tsnd[t] == place on its player), the list lnp_nsounds / lnp_place_of(i) -> place, the chosen one lnp_place.
 * LATCH stays one player's (lnp_latch); "free" = no notes (voices, their release too), no LATCH, no arp running. */
static uint32_t ns, pl[16];
static uint32_t trk_of(uint32_t p)                       /* the (unmuted) player holding place p, LNP_NONE none */
{
    uint32_t t;
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == p && !trk[t].p[P_MUTE]) return t;
    return LNP_NONE;
}
static uint32_t n_trk_with(uint32_t p)
{
    uint32_t t, n = 0;
    for (t = 0; t < NPART; t++) n += lnp_tsnd[t] == p && !trk[t].p[P_MUTE];
    return n;
}
static uint32_t g_of(uint32_t p) { uint32_t t = trk_of(p); return t < NPART ? gated(t) : 0u; }
static void play(uint32_t p) { ASIG_PLAY(p); frames(4); }
static void latch_here(void)                             /* LATCH on for the chosen sound (one at a time) */
{
    if (lnp_latch && ((lnp_latch >> 8) & 3u) != song.sel) lnp_latch_tgl(), frames(2);
    if (!lnp_latch) lnp_latch_tgl(), frames(2);
}
static void list_read(void)
{
    uint32_t i;
    ns = lnp_nsounds();
    for (i = 0; i < ns && i < 16u; i++) pl[i] = lnp_place_of(i);
}
static uint32_t ringing_mask(void)
{
    uint32_t p, m = 0;
    for (p = 0; p < 16u; p++) m |= (uint32_t)(lnp_place_ringing(p) != 0) << p;
    return m;
}
/* A latched (a chord tapped), B a key held, C chosen last (a key held when hold_c) */
static void three_ringing(uint32_t a, uint32_t b, uint32_t c, int hold_c)
{
    play(a), latch_here(), kdn(10), kdn(17), kup(10), kup(17), ms(100);
    play(b), kdn(12), ms(50);
    play(c);
    if (hold_c) kdn(14), ms(50);
}
static void contract_cases(void)
{
    uint32_t i, ta, tb, tc, td, ga, gb, gc, d0, e0, w0;
    list_read();

    cur_case = "C0 the list";
    CHECK(ns >= 6u && ns <= 16u, "MY ATUN lists 6..16 sounds (%u)", ns);
    for (i = 0; i < ns; i++) {
        CHECK(pl[i] < 16u && (i == 0u || pl[i] > pl[i - 1u]), "list %u -> place %u (in place order)", i, pl[i]);
        CHECK(lnp_list_pos(pl[i]) == i, "lnp_list_pos(place %u) %u, not %u", pl[i], lnp_list_pos(pl[i]), i);
    }
    CHECK(lnp_place_of(ns) == LNP_NONE, "lnp_place_of(n) past the end: %u", lnp_place_of(ns));
    CHECK(lnp_list_pos(LNP_PL_DRUM) == LNP_NONE, "the drums are no place of the list (%u)", lnp_list_pos(LNP_PL_DRUM));
    CHECK(lnp_place != LNP_NONE && lnp_place == lnp_tsnd[song.sel % NPART] && lnp_list_pos(lnp_place) != LNP_NONE,
          "a song loaded: a sound chosen, on the keys' player (place %u, sel %u holds %u)", lnp_place, song.sel,
          lnp_tsnd[song.sel % NPART]);
    if (ns < 6u) return;

    cur_case = "C1 one sound chosen, the keys play it";
    play(pl[0]);
    ta = trk_of(pl[0]);
    CHECK(lnp_place == pl[0], "lnp_place %u, chosen %u", lnp_place, pl[0]);
    CHECK(ta < NPART && ta == song.sel && lnp_place_trk(pl[0]) == ta, "on a player (%u), the keys' (sel %u), "
          "lnp_place_trk %u", ta, song.sel, lnp_place_trk(pl[0]));
    kdn(10);
    CHECK(ta < NPART && gated(ta) >= 1u && tracks_sounding() == 1u, "the key on its player only (%u; %u sounding)",
          ta < NPART ? gated(ta) : 0u, tracks_sounding());
    kup(10);
    quiet_check("C1");

    cur_case = "C2 three ringing (LATCH, a held key, the chosen one): three players";
    three_ringing(pl[0], pl[1], pl[2], 1);
    ta = trk_of(pl[0]), tb = trk_of(pl[1]), tc = trk_of(pl[2]);
    CHECK(ta < NPART && tb < NPART && tc < NPART && ta != tb && tb != tc && ta != tc, "three players (%u %u %u)", ta, tb, tc);
    CHECK(tracks_sounding() == 3u, "three sounding (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    CHECK(lnp_place_ringing(pl[0]) && lnp_place_ringing(pl[1]) && !lnp_place_ringing(pl[2]),
          "the ▶ marks: latched %d, held %d, the chosen one %d (none)", lnp_place_ringing(pl[0]),
          lnp_place_ringing(pl[1]), lnp_place_ringing(pl[2]));
    CHECK(ringing_mask() == (1u << pl[0] | 1u << pl[1]), "▶ only on those two (mask %04x)", ringing_mask());

    cur_case = "C3 the 4th cuts the one chosen longest ago, only it";
    gb = g_of(pl[1]), gc = g_of(pl[2]);
    play(pl[3]);
    td = trk_of(pl[3]);
    CHECK(td < NPART && td == ta, "the 4th on the oldest's player (%u, oldest %u)", td, ta);
    CHECK(trk_of(pl[0]) == LNP_NONE && lnp_place_trk(pl[0]) == LNP_NONE && !lnp_place_ringing(pl[0]),
          "the oldest gone (on %u, place_trk %u, ▶ %d)", trk_of(pl[0]), lnp_place_trk(pl[0]), lnp_place_ringing(pl[0]));
    CHECK(!lnp_latch, "its LATCH ended with it (lnp_latch %04x)", lnp_latch);
    CHECK(g_of(pl[1]) == gb && g_of(pl[2]) == gc, "the other two go on: %u -> %u, %u -> %u voices", gb, g_of(pl[1]), gc,
          g_of(pl[2]));
    ms(600);
    CHECK(td < NPART && gated(td) == 0u, "the 4th's player: nothing of the oldest left (%u gated)", td < NPART ? gated(td) : 0u);
    kdn(16);
    CHECK(td < NPART && gated(td) == 1u && tracks_sounding() == 3u, "the keys on the 4th (%u; %u sounding)",
          td < NPART ? gated(td) : 0u, tracks_sounding());
    CHECK(ringing_mask() == (1u << pl[1] | 1u << pl[2]), "▶ on the 2 held (mask %04x)", ringing_mask());

    cur_case = "C4 a sound already on a player is not doubled";
    play(pl[1]);
    CHECK(n_trk_with(pl[1]) == 1u && trk_of(pl[1]) == tb && song.sel == tb, "place %u on %u players, on %u (was %u, "
          "sel %u)", pl[1], n_trk_with(pl[1]), trk_of(pl[1]), tb, song.sel);
    CHECK(tracks_sounding() == 3u, "nothing cut (%u sounding)", tracks_sounding());

    cur_case = "C5 note-off on the player that took the note-on";
    kup(12), kup(14), kup(16), ms(800);
    CHECK(gated_parts() == 0u, "keys let go with other sounds chosen: T1 %u, T2 %u, T3 %u", gated(0), gated(1), gated(2));
    quiet_check("C2-C5");

    cur_case = "C6 the oldest is the one CHOSEN longest ago (not the first that sounded)";
    three_ringing(pl[0], pl[1], pl[2], 1);
    ta = trk_of(pl[0]), tb = trk_of(pl[1]), tc = trk_of(pl[2]);
    play(pl[0]);                                         /* (A chosen again: now B is the oldest choice) */
    CHECK(trk_of(pl[0]) == ta && lnp_latch, "A chosen again: its player (%u, was %u), latched", trk_of(pl[0]), ta);
    ga = g_of(pl[0]);
    play(pl[3]);
    CHECK(trk_of(pl[3]) == tb, "the 4th on B's player (%u; B %u, A %u, C %u)", trk_of(pl[3]), tb, ta, tc);
    CHECK(trk_of(pl[0]) == ta && g_of(pl[0]) == ga && lnp_latch, "A and its LATCH untouched (%u voices -> %u, latch %04x)",
          ga, g_of(pl[0]), lnp_latch);

    cur_case = "C7 a held key whose player was taken: its note-off hangs nothing";
    kup(12), ms(600);
    CHECK(tb < NPART && gated(tb) == 0u, "B's key let go on the 4th's player: %u gated", tb < NPART ? gated(tb) : 0u);
    kup(14);
    quiet_check("C6-C7");

    cur_case = "C8 a free player first; LATCH, held notes and a running arp count as busy";
    play(pl[0]), latch_here(), kdn(10), kup(10), ms(100);
    ta = trk_of(pl[0]);
    play(pl[1]);
    tb = trk_of(pl[1]);
    if (tb < NPART) trk[tb].p[P_AMODE] = 1, trk[tb].p[P_AHOLD] = 1, frames(3);   /* (an arp holding its notes) */
    kdn(12), kdn(15), kup(12), kup(15), ms(1500);
    CHECK(tb < NPART && trk[tb].nheld > 0u, "the arp holds its notes (%u)", tb < NPART ? trk[tb].nheld : 0u);
    play(pl[2]);
    tc = trk_of(pl[2]);
    CHECK(tc < NPART && tc != ta && tc != tb, "the 3rd on the free player (%u; LATCH %u, arp %u)", tc, ta, tb);
    kdn(14), kup(14), ms(3000);                          /* (tapped, its release over: free again) */
    play(pl[3]);
    CHECK(trk_of(pl[3]) == tc, "the 4th on the player let go (%u, free %u)", trk_of(pl[3]), tc);
    CHECK(trk_of(pl[0]) == ta && trk_of(pl[1]) == tb, "the latched and the arp kept (%u %u)", trk_of(pl[0]), trk_of(pl[1]));
    kdn(16);
    play(pl[4]);                                         /* (none free: the oldest choice, the latched one) */
    CHECK(trk_of(pl[4]) == ta, "the 5th on the oldest (%u, oldest %u)", trk_of(pl[4]), ta);
    CHECK(tb < NPART && trk[tb].nheld > 0u && trk_of(pl[1]) == tb, "the arp goes on (%u notes)", tb < NPART ? trk[tb].nheld : 0u);
    CHECK(lnp_place_ringing(pl[1]) && lnp_place_ringing(pl[3]), "▶ on the arp's %d and the held one's %d",
          lnp_place_ringing(pl[1]), lnp_place_ringing(pl[3]));
    kup(16);
    if (tb < NPART) trk[tb].p[P_AHOLD] = 0, trk[tb].p[P_AMODE] = 0, trk[tb].nheld = 0;
    quiet_check("C8");

    cur_case = "C9 the drums are never taken";
    d0 = lnp_drum_snd, e0 = (uint32_t)TDRUM->eng_req;
    for (i = 0; i < 6u; i++) play(pl[i]), kdn(8u + 2u * i);
    CHECK(lnp_drum_snd == d0 && (uint32_t)TDRUM->eng_req == e0 && is_drum(TDRUM), "drum sound %u -> %u, engine %u -> %u",
          d0, lnp_drum_snd, e0, (uint32_t)TDRUM->eng_req);
    CHECK(trk_of(LNP_PL_DRUM) == LNP_NONE, "no player holds the drums' slot");
    {
        uint8_t ts[3], p0 = lnp_place, s0 = song.sel;
        uint32_t empty = LNP_NONE;
        memcpy(ts, lnp_tsnd, 3);
        play(LNP_PL_DRUM);
        CHECK(!memcmp(ts, lnp_tsnd, 3) && lnp_place == p0 && song.sel == s0, "lnp_play_place(the drums' slot %u): "
              "nothing changed (%u %u %u -> %u %u %u, place %u -> %u)", LNP_PL_DRUM, ts[0], ts[1], ts[2], lnp_tsnd[0],
              lnp_tsnd[1], lnp_tsnd[2], p0, lnp_place);
        for (i = 0; i < 16u && empty == LNP_NONE; i++)
            if (lnp_list_pos(i) == LNP_NONE) empty = i;
        if (empty != LNP_NONE) {
            play(empty);
            CHECK(!memcmp(ts, lnp_tsnd, 3) && lnp_place == p0, "an empty place (%u) chosen: nothing changed", empty);
        }
        play(200u);
        CHECK(!memcmp(ts, lnp_tsnd, 3) && lnp_place == p0, "place 200: nothing changed");
    }
    all_up();
    quiet_check("C9");

    cur_case = "C10 lnp_ring_stop: lets go all that rings but the chosen one";
    three_ringing(pl[0], pl[1], pl[2], 1);
    ta = trk_of(pl[0]), tb = trk_of(pl[1]), tc = trk_of(pl[2]);
    gc = g_of(pl[2]);
    lnp_ring_stop(), ms(300);
    CHECK(ta < NPART && tb < NPART && gated(ta) == 0u && gated(tb) == 0u, "the latched %u and the held %u let go (%u, %u)",
          ta, tb, ta < NPART ? gated(ta) : 0u, tb < NPART ? gated(tb) : 0u);
    CHECK(!lnp_latch, "LATCH ended (%04x)", lnp_latch);
    CHECK(g_of(pl[2]) == gc && gc >= 1u && lnp_place == pl[2], "the chosen one goes on (%u -> %u voices, place %u)", gc,
          g_of(pl[2]), lnp_place);
    ms(3000);                                            /* (▶ lasts while a cut player's release tail sounds: lnp_ringing) */
    CHECK(ringing_mask() == 0u, "no ▶ left once their tails ended (mask %04x)", ringing_mask());
    kup(12), ms(300);                                    /* (B's key, held through the STOP ▶) */
    CHECK(tb < NPART && gated(tb) == 0u, "B's key let go after STOP ▶: %u", tb < NPART ? gated(tb) : 0u);
    kdn(12), ms(50);
    CHECK(g_of(pl[2]) >= 2u, "a new key plays the chosen one (%u)", g_of(pl[2]));
    quiet_check("C10");

    cur_case = "C11 lnp_sound_step stops at the ends";
    play(pl[0]);
    lnp_sound_step(-1), frames(4);
    CHECK(lnp_place == pl[0], "SND- at the first: stays (%u)", lnp_place);
    lnp_sound_step(1), frames(4);
    CHECK(lnp_place == pl[1] && trk_of(pl[1]) == song.sel, "SND+: the 2nd (%u, on %u, sel %u)", lnp_place, trk_of(pl[1]),
          song.sel);
    play(pl[ns - 1u]);
    lnp_sound_step(1), frames(4);
    CHECK(lnp_place == pl[ns - 1u], "SND+ at the last: stays (%u)", lnp_place);
    quiet_check("C11");

    cur_case = "C17 SOUNDS: a sound heard with KNOB 1 and kept on leaving is not doubled";
    {                                                    /* (fuzz FM-1 seed 1032: lnp_midi.c lnp_pv_keep on leaving) */
        uint32_t a = pl[3], b = pl[5];
        play(a), kdn(13);
        ta = trk_of(a);
        play(b);
        lnp_open_graph(GR_LSND), frames(5);
        lnp_snd_sel = (uint8_t)b;
        lnp_knob_snd(0, (int32_t)a - (int32_t)b), frames(5);   /* (the cursor on A: heard on B's player) */
        tap(panel.btn[B_ENV]), frames(10);               /* (SOUNDS left for ENV: what was heard stays) */
        if (!ui.home && cur_page()->graph == GR_LSND)    /* (the SMK: ENV does not leave it; HOME, as a person) */
            ui.home = 1, frames(10);
        CHECK(n_trk_with(a) == 1u, "place %u on %u players (held on %u; players hold %u %u %u, sel %u)", a,
              n_trk_with(a), ta, lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2], song.sel);
        CHECK(lnp_place != a || !lnp_place_ringing(a), "the chosen sound marked ▶ itself (place %u on %u, sel %u)", a,
              lnp_place_trk(a), song.sel);
        all_up();
        ui.home = 1, lnp_stage = 1, frames(5);
        quiet_check("C17");
        lnp_go(1), ms(300), lnp_go(0), ms(300);          /* (the players as a song leaves them: no double left over) */
    }

    cur_case = "C18 SEQ held + a key (the STAGE layer's 1..16 = the song's sounds): the same rules";
    {                                                    /* (fuzz SMK-37 seed 1098: lnp_stage.c lnp_pick_key) */
        uint32_t a = pl[0], b = pl[1], c = pl[2], k, ka = LNP_NONE, kc = LNP_NONE;
        for (k = 0; k < 32u; k++) {                      /* (the key that picks place a / c: punch_key, as seq.c gives it) */
            if (punch_key(k) == (int32_t)a && ka == LNP_NONE) ka = k;
            if (punch_key(k) == (int32_t)c && kc == LNP_NONE) kc = k;
        }
        CHECK(ka != LNP_NONE && kc != LNP_NONE, "keys for places %u / %u (%u %u)", a, c, ka, kc);
        play(a), latch_here(), kdn(10), kup(10), ms(100);
        ta = trk_of(a);
        play(b), kdn(12);
        tb = trk_of(b);
        if (kc != LNP_NONE) lnp_pick_key(kc), frames(4);   /* (C picked by key: B still held on its player) */
        CHECK(trk_of(b) == tb && g_of(b) >= 1u, "B (held) kept on its player: B on %u (was %u), %u voices", trk_of(b), tb,
              g_of(b));
        CHECK(trk_of(c) != LNP_NONE && trk_of(c) != ta && trk_of(c) != tb && lnp_place == c, "C on the free player (%u; "
              "latched %u, held %u), chosen (lnp_place %u)", trk_of(c), ta, tb, lnp_place);
        if (ka != LNP_NONE) lnp_pick_key(ka), frames(4);   /* (A picked by key: it is on a player already) */
        CHECK(n_trk_with(a) == 1u && trk_of(a) == ta, "A not doubled: on %u players (players hold %u %u %u, muted %d %d %d)",
              n_trk_with(a), lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2], trk[0].p[P_MUTE], trk[1].p[P_MUTE], trk[2].p[P_MUTE]);
        all_up();
        quiet_check("C18");
        lnp_go(1), ms(300), lnp_go(0), ms(300);
    }

#if !defined(ASIG_NO_LAYER)
    cur_case = "C12 a LAYER takes 2 players (mutual)";
    {
        lnp_song_t *w = (lnp_song_t *)lnp_song(lnp_cur);  /* (the song's working record, as a v4 link or the editor */
        uint32_t a = pl[0], b = pl[1], tl;               /*  leaves it: lnp_song.c lnp_w_links) */
        uint8_t la = w->layer[a], lb = w->layer[b];
        w->layer[a] = (uint8_t)(b + 1u), w->layer[b] = (uint8_t)(a + 1u);
        CHECK(lnp_place_layer(a) == b && lnp_place_layer(b) == a, "lnp_place_layer %u <-> %u (%u, %u)", a, b,
              lnp_place_layer(a), lnp_place_layer(b));
        play(pl[2]), ms(100);
        play(a);
        ta = trk_of(a), tl = trk_of(b);
        CHECK(ta < NPART && tl < NPART && ta != tl, "A on %u, its LAYER on %u", ta, tl);
        kdn(10);
        CHECK(ta < NPART && tl < NPART && gated(ta) == 1u && gated(tl) == 1u, "a key plays both (%u, %u)",
              ta < NPART ? gated(ta) : 0u, tl < NPART ? gated(tl) : 0u);
        CHECK(!lnp_place_ringing(a) && !lnp_place_ringing(b), "the chosen one and its layer: no ▶ (%d %d)",
              lnp_place_ringing(a), lnp_place_ringing(b));
        kup(10), ms(600);
        CHECK(gated_parts() == 0u, "its note-off on both (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
        play(b);
        CHECK(trk_of(a) == ta && trk_of(b) == tl && n_trk_with(a) == 1u && n_trk_with(b) == 1u, "its partner chosen: the "
              "same 2 players (%u %u)", trk_of(a), trk_of(b));
        lnp_ring_stop(), frames(4);
        CHECK(trk_of(a) == ta && trk_of(b) == tl, "STOP ▶ leaves the chosen layer (%u %u)", trk_of(a), trk_of(b));
        latch_here(), kdn(10), kup(10), ms(300);
        CHECK(tl < NPART && ta < NPART && gated(ta) >= 1u && gated(tl) >= 1u, "LAYER + LATCH: both halves held "
              "(A %u, its layer %u)", ta < NPART ? gated(ta) : 0u, tl < NPART ? gated(tl) : 0u);
        latch_off();
        kdn(10);                                         /* (held: the layer rings) */
        play(pl[3]), kdn(12);
        play(pl[4]);
        CHECK(tracks_sounding() <= 3u, "at most 3 players (%u)", tracks_sounding());
        if ((trk_of(a) == LNP_NONE) ^ (trk_of(b) == LNP_NONE))   /* (the contract does not say: a note, not a FAIL) */
            printf("asig %s: NOTA C12: the oldest choice was a LAYER: only one half cut (A on %u, its layer on %u, the "
                   "5th on %u; the other half rings alone)\n", BOARD_NAME, trk_of(a), trk_of(b), trk_of(pl[4]));
        all_up();
        w = (lnp_song_t *)lnp_song(lnp_cur);
        w->layer[a] = la, w->layer[b] = lb;
        quiet_check("C12");
    }
#endif

    cur_case = "C13 ringing + a song change (stopped): no notes left, the new song's sound chosen";
    three_ringing(pl[0], pl[1], pl[2], 1);
    lnp_go(1), ms(300);
    CHECK(lnp_cur == 1u && !lnp_latch, "song 2 (cur %u), LATCH off (%04x)", lnp_cur, lnp_latch);
    all_up(), ms(2000);
    CHECK(gated_parts() == 0u, "nothing held (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    CHECK(lnp_place != LNP_NONE && lnp_tsnd[song.sel % NPART] == lnp_place && ringing_mask() == 0u,
          "a sound of song 2 chosen on the keys' player (place %u, sel %u holds %u), no ▶ (%04x)", lnp_place, song.sel,
          lnp_tsnd[song.sel % NPART], ringing_mask());
    kdn(10);
    CHECK(tracks_sounding() == 1u, "a key: one player (%u)", tracks_sounding());
    lnp_go(0), ms(300);
    quiet_check("C13");

    cur_case = "C14 ringing + PLAY + a cued song + STOP";
    transport_req = 1, ms(300);
    three_ringing(pl[0], pl[1], pl[2], 1);
    lnp_go(1), ms(300);
    stop(), ms(300);
    CHECK(lnp_cur == 1u, "the cued song at STOP (cur %u)", lnp_cur);
    all_up(), ms(2000);
    CHECK(gated_parts() == 0u, "nothing held (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    lnp_go(0), ms(300);
    quiet_check("C14");

    cur_case = "C15 ringing + STOP: nothing but LATCH holds";
    transport_req = 1, ms(200);
    three_ringing(pl[0], pl[1], pl[2], 0);
    kup(12);
    stop(), ms(2000);
    CHECK(tracks_sounding() <= 1u && (tracks_sounding() == 0u || (lnp_latch && gated((lnp_latch >> 8) & 3u))),
          "after STOP only the latched one (T1 %u, T2 %u, T3 %u, latch %04x)", gated(0), gated(1), gated(2), lnp_latch);
    quiet_check("C15");

    cur_case = "C16 SHOW: choosing, ringing, STOP ▶, songs: no flash write, nothing left";
    lnp_show_enter(), ms(300);
    w0 = fl_erases + fl_progs;
    show_writes = 0;
    list_read();
    three_ringing(pl[0], pl[1], pl[2], 1);
    play(pl[3]), play(pl[4]);
    CHECK(tracks_sounding() <= 3u, "SHOW: at most 3 (%u)", tracks_sounding());
    lnp_sound_step(1), frames(4), lnp_sound_step(-1), frames(4);
    lnp_ring_stop(), frames(4);
    lnp_drums_mute_toggle(), frames(4);
    all_up();
    lnp_go(1), ms(300);
    three_ringing(pl[0], pl[1], pl[2], 1);
    lnp_go(0), ms(300);
    all_up();
    transport_req = 1, ms(300), play(pl[1]), stop(), ms(300);
    CHECK(fl_erases + fl_progs == w0, "SHOW wrote the flash: %u erases + programs", fl_erases + fl_progs - w0);
    lnp_show_exit(), ms(2000);
    all_up(), latch_off(), ms(1500);
    CHECK(gated_parts() == 0u, "SHOW left: nothing held (T1 %u, T2 %u, T3 %u)", gated(0), gated(1), gated(2));
    quiet_check("C16");
}
#else
static void contract_cases(void)
{
    pending("C0-C18", "lnp_play_place not in firmware/src");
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
