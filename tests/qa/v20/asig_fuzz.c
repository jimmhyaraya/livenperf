/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 (2026-12-17) asig_fuzz: tests/qa/fuzz_test.c copied (2026-12-16, livenperf 108f41a) and extended for the 2.0
 * automatic assignment of sounds to the hidden tracks (v20-sonidos A1/A2, point 7). What changes from fuzz_test.c:
 *   - the unit boots on MY ATUN (LNP_ATUN 1) and a second song is stored, the set holds both (song changes load).
 *   - new actions (A_PLACE choose sound n, A_SELECT, A_LATCH, A_SETSONG, A_SHOW, A_SPAD the SMK's pads), mixed in with
 *     their own random stream, so with them off (ASIG_NEW=0, the default without the contract) a seed gives exactly
 *     fuzz_test.c's sequence: the BASE line to compare the contract's firmware with. A_PLACE needs the contract
 *     (-DQA_V20_CONTRACT=1: lnp_play_place / lnp_place_of); without it the action is skipped (one frame) and counted.
 *     ASIG_NEW=1 turns the others on without the contract (exploring today's firmware with them).
 *   - invariants added after every frame: at most 3 synth tracks with notes (players: NPART), the drum track a drum
 *     track and never holding a part sound; with the contract also: no place on two tracks (lnp_tsnd) and at most 3
 *     places sounding. At the end, as before: no note held without a key / LATCH / ARP after letting everything go.
 * ------------------------------------------------------------------------------------------------------------------
 * QA (2026-12-16): robustness fuzz of the whole firmware on the host (tests/editor_host.c: the UI, the audio, the flash
 * in RAM), the main loop as main.c runs it, under -fsanitize=address,undefined. FM-1, or the SMK-37 with
 * -DBOARD_SMK37=1 (its inputs as its HAL leaves them: fm1_in.buttons / pressed / released, the keybed's key events,
 * the pads, the knobs' enc_steps, the faders, the pedal).
 *   fuzz_test SEED NACT         one sequence (seed, actions); prints FAIL and the minimal sequence on a failure
 *   fuzz_test SEEDS FROM N NACT  seeds FROM .. FROM+N-1, each in a child; minimises each failure (FUZZ_MIN=0: no)
 * Actions: buttons tapped, held, pressed and let go in any order (combos), knobs turned, keys (taps, holds, chords),
 * MIDI in (notes on every channel, CC, sustain, PC, bend, clock, start / stop), the editor's SysEx (well formed
 * commands with random arguments, cut, mutated, garbage), song changes, waits; on the SMK also pads, faders, pedal.
 * Invariants after every frame: no sanitizer report, no assert; every parameter inside its range (params_check: trk[]
 * and song.g[] against params.c); the audio bounded; no refused flash access (fl_bad 0); no flash write in a frame that
 * begins and ends in SHOW. At the end: everything let go (keys, buttons, the MIDI notes it sent and the pedal), STOP,
 * 15 s: no voice still held (gate) on any part unless a latch the sequence turned on holds it (reported apart); then,
 * with nothing touched, the screen the same frame after frame. A failure is minimised to the shortest sequence of
 * actions that still gives it (ddmin, each try in a child). Exit 0: no failure. */
#ifndef LNP_CUERPO
#define LNP_CUERPO 0
#endif
#ifndef LNP_ATUN
#define LNP_ATUN 1                                       /* (2.0: MY ATUN, 16 sounds, the drums the 7th) */
#endif
#ifndef QA_V20_CONTRACT
#define QA_V20_CONTRACT 0
#endif
#include <stddef.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include "editor_host.c"
#include <sanitizer/common_interface_defs.h>
#ifndef ASIG_PLAY
#define ASIG_PLAY(p) lnp_play_place((uint32_t)(p))       /* a place 0..15 (contract 2.0 v2) */
#endif

#define BOARD_NAME (BOARD_SMK37 ? (QA_V20_CONTRACT ? "SMK-37 v20" : "SMK-37") : (QA_V20_CONTRACT ? "FM-1 v20" : "FM-1"))

/* ---------------------------------------------------------------- random --- */
static uint32_t xr(uint32_t *s) { *s ^= *s << 13; *s ^= *s >> 17; *s ^= *s << 5; return *s; }
static uint32_t rr(uint32_t *s, uint32_t n) { return n ? xr(s) % n : 0; }

/* ---------------------------------------------------------------- actions --- */
enum { A_TAP, A_HOLD, A_DOWN, A_UP, A_KNOB, A_KEYTAP, A_KEYDN, A_KEYUP, A_CHORD, A_MIDI, A_SYX, A_SYXBAD, A_WAIT,
       A_SONG, A_PLAY, A_PAD, A_FADER, A_PEDAL,
       A_PLACE, A_SELECT, A_LATCH, A_SETSONG, A_SHOW, A_SPAD, A_STEP, A_RSTOP, A_DMUTE, A_NKIND };   /* (2.0, asig) */
#define A_OLD A_PLACE                                    /* (fuzz_test.c's kinds: before it) */
static const char *const A_NAME[A_NKIND] = {"TAP", "HOLD", "DOWN", "UP", "KNOB", "KEYTAP", "KEYDN", "KEYUP", "CHORD",
                                            "MIDI", "SYSEX", "SYSEX-BAD", "WAIT", "SONG", "PLAY/STOP/REC", "PAD", "FADER",
                                            "PEDAL", "PLACE", "SELECT", "LATCH", "SETSONG", "SHOW", "SPAD", "SND-STEP",
                                            "STOP-RING", "DRUMS-MUTE"};
typedef struct { uint8_t kind; uint32_t s; } act_t;     /* the kind, and the seed of its details */
#define MAXACT 20000u
static act_t acts[MAXACT];
static uint32_t nacts;

static int asig_new = -1;                                /* the 2.0 actions mixed in (ASIG_NEW, default: the contract) */
static uint32_t n_place_skip;                            /* A_PLACE without the contract: skipped */
static void gen(uint32_t seed, uint32_t n)
{
    uint32_t s = seed * 2654435761u + 12345u, i;
    if (!s) s = 1;
    nacts = n > MAXACT ? MAXACT : n;
    for (i = 0; i < nacts; i++) {
        static const uint8_t W[A_OLD] = {22, 5, 6, 6, 22, 10, 4, 4, 2, 7, 4, 2, 4, 1, 4, 3, 2, 1};
        uint32_t tot = 0, k, r;
        for (k = 0; k < A_OLD; k++) tot += W[k];
        r = rr(&s, tot);
        for (k = 0; k < A_OLD && r >= W[k]; k++) r -= W[k];
        if (!BOARD_SMK37 && (k == A_PAD || k == A_FADER || k == A_PEDAL)) k = A_KNOB;
        acts[i].kind = (uint8_t)k;
        acts[i].s = xr(&s) | 1u;
    }
    if (asig_new < 0)
        asig_new = getenv("ASIG_NEW") ? atoi(getenv("ASIG_NEW")) != 0 : QA_V20_CONTRACT;
    if (asig_new) {                                      /* (2.0) one action in 4 replaced by a new one: its own stream, */
        uint32_t s2 = seed * 2246822519u + 777u;         /* fuzz_test.c's sequence untouched with them off */
        static const uint8_t W2[A_NKIND - A_OLD] = {12, 3, 4, 2, 1, 3, 4, 3, 1};
        if (!s2) s2 = 1;
        for (i = 0; i < nacts; i++) {
            uint32_t tot = 0, k, r;
            if (rr(&s2, 4)) continue;
            for (k = 0; k < A_NKIND - A_OLD; k++) tot += W2[k];
            r = rr(&s2, tot);
            for (k = 0; k < A_NKIND - A_OLD && r >= W2[k]; k++) r -= W2[k];
            k += A_OLD;
            if (!BOARD_SMK37 && k == A_SPAD) k = A_PLACE;
            acts[i].kind = (uint8_t)k;
            acts[i].s = xr(&s2) | 1u;
        }
    }
}

/* ---------------------------------------------------------------- the state --- */
static uint32_t btn_down;                               /* physical buttons held by the sequence */
static uint32_t frame_no, hang_escapes, show_writes, show_write_syx, n_syx_in_frame, known_mode_pend;
static uint8_t midi_on[16][128];                        /* notes the sequence sent on, not off yet */
static uint8_t sus_down[16];
static uint8_t midi_sel0[16][128], dup_moved[128];       /* FUZZ-2: a note on again, another track selected between */
static uint32_t known_dup, known_arp;
static uint8_t keys_down[40];
static int fail_kind;                                   /* 0 none */
static char fail_why[400];
static int32_t fail_at = -1;
static uint32_t cur_act;
static int quiet_run, trace;
enum { F_NONE, F_PARAM, F_AUDIO, F_FLASH, F_SHOW, F_HUNG, F_SCREEN, F_HANG, F_ASIG };
static const char *const F_NAME[] = {"-", "PARAM", "AUDIO", "FLASH", "SHOW-WRITE", "HUNG-NOTE", "SCREEN", "BLOCKED",
                                     "ASIG"};

static void failf(int kind, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void failf(int kind, const char *fmt, ...)
{
    va_list ap;
    if (fail_kind)
        return;
    fail_kind = kind;
    fail_at = (int32_t)cur_act;
    va_start(ap, fmt);
    vsnprintf(fail_why, sizeof fail_why, fmt, ap);
    va_end(ap);
}

/* the blocking screens (HARDWARE CALIBRATION, the wheels' steps) wait for fm1_ms, which the device's timer ISR moves:
 * a frame that does not end in 3 s gets their idle time-out (fm1_ms + 40 s), counted */
static volatile uint32_t wd_frame, wd_seen;
static void wd_tick(int sig)
{
    (void)sig;
    if (wd_frame == wd_seen) {
        fm1_ms += 40000u;
        hang_escapes++;
    }
    wd_seen = wd_frame;
}

/* ---------------------------------------------------------------- inputs --- */
#if BOARD_SMK37
#define NPHYS FM1_NBTN
static void btn_set(uint32_t id, int down)
{
    uint32_t bit = 1u << id, was = (fm1_in.buttons & bit) != 0u;
    if (down && !was) fm1_in.buttons |= bit, fm1_in.pressed |= bit, fm1_press_ms = fm1_ms;
    if (!down && was) fm1_in.buttons &= ~bit, fm1_in.released |= bit;
}
static void key_set(uint32_t k, uint32_t vel)           /* keybed key 0..36 (5..31 the FM-1's 27) */
{
    if (k >= FM1_NKEY) return;
    if (vel && ((fm1_in.keys >> k) & 1u)) return;
    if (!vel && !((fm1_in.keys >> k) & 1u)) return;
    smk__key_event(k, vel);
}
#define NKEYS FM1_NKEY
static void enc_add(uint32_t e, int32_t d) { fm1_in.enc_steps[e % FM1_NENC] = (int16_t)(fm1_in.enc_steps[e % FM1_NENC] + d); }
#define NENC FM1_NENC
#else
#define NPHYS 16u
static void btn_set(uint32_t id, int down)
{
    uint32_t bit = 1u << id, was = (fm1_in.buttons & bit) != 0u;
    if (down && !was) fm1_in.buttons |= bit, edges_btn |= bit;
    if (!down && was) fm1_in.buttons &= ~bit;
}
static void key_set(uint32_t k, uint32_t vel)           /* note key 0..26 */
{
    if (k >= 27u) return;
    if (vel) fm1_in.notes |= 1u << k;
    else fm1_in.notes &= ~(1u << k);
}
#define NKEYS 27u
static void enc_add(uint32_t e, int32_t d) { encs[e % 7u] += d; }
#define NENC 7u
#endif
static uint32_t phys_btn(uint32_t *s)                   /* a role's button mostly, any physical one sometimes */
{
    if (rr(s, 5) == 0) return rr(s, NPHYS);
    return panel.btn[rr(s, NB)];
}

static void midi_pkt(uint32_t cin, uint32_t st, uint32_t d1, uint32_t d2)
{
    uint8_t b[4] = {(uint8_t)cin, (uint8_t)st, (uint8_t)d1, (uint8_t)d2};
    uint32_t tries = 0;
    static int tr = -1;
    if (tr < 0) tr = getenv("FUZZ_TRACE") != 0;
    if (tr) printf("    midi %02x %02x %02x %02x\n", b[0], b[1], b[2], b[3]);
    while (!ep1_take(b, 4) && tries++ < 64) audio_blocks(1);
}

/* ---------------------------------------------------------------- a frame: main.c's loop --- */
static uint32_t gated_n(uint32_t t)
{
    uint32_t v, n = 0;
    for (v = 0; v < NVOICE; v++) n += trk[t].v[v].active && trk[t].v[v].gate;
    return n;
}
static uint32_t asig_selmis, asig_selrun;                /* frames where the keys' player did not hold lnp_place */
static uint32_t asig4_mask, known_pvdup;                 /* ASIG-4: places doubled by SOUNDS' preview kept on leaving */
static uint32_t asig5_mask, known_kbdup;                 /* ASIG-5: by SEQ held + a key (lnp_pick_key) */
static void asig_check(void)                             /* (2.0) the players: 3 synth tracks + the drums */
{
    uint32_t t, u, n = 0;
    for (t = 0; t < NPART; t++) n += gated_n(t) > 0;
    if (n > 3u)
        failf(F_ASIG, "%u synth tracks sounding (players: 3)", n);
    if (!is_drum(TDRUM))
        failf(F_ASIG, "the drum track is no drum track any more");
    if (lnp_cur != LNP_NONE)
        for (t = 0; t < NPART; t++)
            if (lnp_tsnd[t] != LNP_NONE && lnp_tsnd[t] == lnp_drum_snd)
                failf(F_ASIG, "T%u holds the drums' sound %u", t + 1u, lnp_drum_snd);
#if QA_V20_CONTRACT
    for (t = 0; t < NPART; t++)                          /* (a place on one player only: chosen again, not doubled) */
        for (u = t + 1u; u < NPART; u++)
            if (lnp_tsnd[t] != LNP_NONE && lnp_tsnd[t] == lnp_tsnd[u] && gated_n(t) && gated_n(u) && !trk[t].p[P_MUTE] &&
                !trk[u].p[P_MUTE]) {                     /* (a muted player is silent: a song change parks them) */
                if (lnp_tsnd[t] < 16u && ((asig4_mask >> lnp_tsnd[t]) & 1u)) {
                    if (!((asig4_mask >> (16u + lnp_tsnd[t])) & 1u))
                        known_pvdup++, asig4_mask |= 1u << (16u + lnp_tsnd[t]);   /* (asig_known.txt ASIG-4) */
                } else if (lnp_tsnd[t] < 16u && ((asig5_mask >> lnp_tsnd[t]) & 1u)) {
                    if (!((asig5_mask >> (16u + lnp_tsnd[t])) & 1u))
                        known_kbdup++, asig5_mask |= 1u << (16u + lnp_tsnd[t]);   /* (asig_known.txt ASIG-5) */
                } else
                    failf(F_ASIG, "place %u sounds on players %u and %u", lnp_tsnd[t], t, u);
            }
    for (t = 0; t < NPART; t++)
        if (lnp_tsnd[t] == LNP_PL_DRUM)
            failf(F_ASIG, "player %u holds the drums' slot", t);
    if (lnp_cur != LNP_NONE) {
        uint32_t p, l;
        if (lnp_place != LNP_NONE && lnp_list_pos(lnp_place) == LNP_NONE)
            failf(F_ASIG, "lnp_place %u is no sound of the list", lnp_place);
        for (p = 0; p < 16u; p++)
            if ((l = lnp_place_layer(p)) != LNP_NONE && (l == p || lnp_place_layer(l) != p))
                failf(F_ASIG, "LAYER not mutual: %u -> %u -> %u", p, l, lnp_place_layer(l));
        if (lnp_place != LNP_NONE && song.sel < NPART && !lnp_grid_sel && lnp_tsnd[song.sel] != lnp_place) {
            asig_selmis++;                               /* (the keys play the chosen sound: lnp_place on song.sel's
                                                          * player; a frame or two in passing counted, 1 s a FAIL) */
            if (++asig_selrun == 63u)
                failf(F_ASIG, "1 s with the keys' player %u holding place %u, not the chosen lnp_place %u (page %u, "
                      "stage %u, show %u)", song.sel, lnp_tsnd[song.sel], lnp_place, ui.page, lnp_stage, lnp_show);
        } else
            asig_selrun = 0;
    }
#else
    (void)u;
#endif
}
static void check_frame(void)
{
    char why[256];
    asig_check();
    if (!params_check(why, sizeof why))
        failf(F_PARAM, "%s", why);
    if (audio_bad)
        failf(F_AUDIO, "audio out of bounds (%u samples over 40000, peak %d)", audio_bad, audio_peak);
    if (fl_bad)
        failf(F_FLASH, "flash access out of range (fl_bad %u)", fl_bad);
}
static uint32_t known_hdr;                               /* ASIG-1 (asig_known.txt): a SONG header pending, saved in SHOW */
static void frame(void)
{
    uint32_t show0 = lnp_show, w0 = fl_erases + fl_progs, pend0 = lnp_mode_pend, hdr0 = lnp_hdr_t0, pv0 = lnp_pv.on,
             kb0 = lnp_kb_pick;
    wd_frame++;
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
    frame_no++;
    {                                                    /* ASIG-4: the SOUNDS preview kept (lnp_pv_keep) on a place
                                                          * another player holds: marked (known), until it is single */
        uint32_t t, u, m = 0;
        for (t = 0; t < NPART; t++)
            for (u = t + 1u; u < NPART; u++)
                if (lnp_tsnd[t] < 16u && lnp_tsnd[t] == lnp_tsnd[u] && !trk[t].p[P_MUTE] && !trk[u].p[P_MUTE])
                    m |= 1u << lnp_tsnd[t];
        if (pv0 && !lnp_pv.on)
            asig4_mask |= m & ~(asig4_mask | asig5_mask);
        else if (kb0 || lnp_kb_pick)
            asig5_mask |= m & ~(asig4_mask | asig5_mask);
        asig4_mask &= m | m << 16;
        asig5_mask &= m | m << 16;
    }
    if (trace) {
        static uint32_t ls = 0xFFFFFFFFu;
        uint32_t st = lnp_show | lnp_stage << 1 | song.playing << 2 | (uint32_t)ui.menu << 3 | (uint32_t)ui.home << 5 |
                      (uint32_t)ui.page << 8 | (uint32_t)ui.layer << 16 | 0u |
                      (uint32_t)trk[0].p[P_VOICE] << 24;
        if (st != ls || fl_erases + fl_progs != w0)
            printf("    frame %u act %u: show %u stage %u playing %u menu %u home %u page %u (%s) layer %u, track %u (eng %u, "
                   "voice %d), flash +%u, msg %s\n", frame_no, cur_act, lnp_show, lnp_stage, song.playing, ui.menu, ui.home,
                   ui.page, PAGES[ui.page % NPAGES].title, ui.layer, 1u, trk[0].engine,
                   trk[0].p[P_VOICE], fl_erases + fl_progs - w0, ui.msg_t ? ui.msg : "");
        ls = st;
        {
            static uint32_t lh = 99;
            uint32_t v, h = 0;
            for (v = 0; v < NVOICE; v++) h += trk[0].v[v].active && trk[0].v[v].gate;
            h |= (uint32_t)trk[0].nheld << 8 | (uint32_t)trk[0].arp_phys << 16 | (uint32_t)trk[0].p[P_AMODE] << 24;
            if (h != lh)
                printf("    frame %u act %u: track 1 gated voices %u, arp %u [%u notes, %u keys down], sel %u\n", frame_no,
                       cur_act, h & 255u, h >> 24, (h >> 8) & 255u, (h >> 16) & 255u, song.sel), lh = h;
        }
    }
    if (show0 && lnp_show && fl_erases + fl_progs != w0) {
        show_writes++;
        if (n_syx_in_frame) show_write_syx++;
        else if (pend0 && !lnp_mode_pend) known_mode_pend++;
        else if (hdr0 && !lnp_hdr_t0) known_hdr++;      /* ASIG-1: SONG's BPM / NAME edit pending when SHOW came in
                                                         * (its save waits for !lnp_show), a song loaded in SHOW saves it
                                                         * (lnp_parts.c lnp_load_now -> lnp_put_hdr) */   /* FUZZ-1: SHOW entered while playing, its mode saved
                                                                * at the STOP (lnp_stage.c lnp_mode_save, lnp_midi.c) */
        else failf(F_SHOW, "a flash write in SHOW (%u erases + programs in one frame, no SysEx)", fl_erases + fl_progs - w0);
    }
    n_syx_in_frame = 0;
    check_frame();
}
static void frames(uint32_t n) { while (n-- && !fail_kind) frame(); }

/* the editor's frames */
static void syx_send(const uint8_t *f, uint32_t n, int via_usb)
{
    n_syx_in_frame++;
    if (via_usb) usb_sysex(f, n);
    else ed_inject(f, n);
}
static void act_syx(uint32_t *s, int bad)
{
    static const uint8_t CMD[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
                                  29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 68, 69, 70, 77, 90, 91,
                                  92, 93, 94, 95, 96, 97, 98, 99, 100};
    uint8_t f[600];
    uint32_t n = 0, i, na;
    if (!bad) {
        f[n++] = ED_HDR0, f[n++] = ED_HDR1, f[n++] = ED_HDR2;
        f[n++] = CMD[rr(s, sizeof CMD)];
        na = rr(s, 4) ? rr(s, 12) : rr(s, 300);
        for (i = 0; i < na; i++)
            f[n++] = (uint8_t)(rr(s, 3) ? rr(s, 128) : rr(s, 4) ? rr(s, 8) : 127u);
    } else {
        switch (rr(s, 4)) {
        case 0:                                          /* the header, a command, cut */
            f[n++] = ED_HDR0, f[n++] = ED_HDR1;
            if (rr(s, 2)) f[n++] = ED_HDR2;
            if (rr(s, 2)) f[n++] = (uint8_t)rr(s, 128);
            break;
        case 1:                                          /* another maker's */
            f[n++] = (uint8_t)rr(s, 128), f[n++] = (uint8_t)rr(s, 128);
            na = rr(s, 40);
            for (i = 0; i < na; i++) f[n++] = (uint8_t)rr(s, 128);
            break;
        case 2:                                          /* 8-bit bytes inside (straight into the frame buffer) */
            f[n++] = ED_HDR0, f[n++] = ED_HDR1, f[n++] = ED_HDR2, f[n++] = (uint8_t)rr(s, 256);
            na = rr(s, 64);
            for (i = 0; i < na; i++) f[n++] = (uint8_t)rr(s, 256);
            syx_send(f, n, 0);
            return;
        default:                                         /* huge */
            f[n++] = ED_HDR0, f[n++] = ED_HDR1, f[n++] = ED_HDR2, f[n++] = (uint8_t)rr(s, 128);
            na = 500 + rr(s, 90);
            for (i = 0; i < na; i++) f[n++] = (uint8_t)rr(s, 128);
            break;
        }
    }
    syx_send(f, n, rr(s, 2));
}
static void act_midi(uint32_t *s)
{
    uint32_t ch = rr(s, 4) ? rr(s, 4) : rr(s, 16), n = 36u + rr(s, 60), v = 1u + rr(s, 127);
    switch (rr(s, 12)) {
    case 0: case 1: case 2:
        if (!midi_on[ch][n]) midi_sel0[ch][n] = (uint8_t)(song.sel + 1u);
        else if (midi_sel0[ch][n] != song.sel + 1u) dup_moved[n] = 1;
        midi_pkt(9, 0x90 | ch, n, v), midi_on[ch][n] = 1;
        break;
    case 3: case 4:                                      /* a note it sent let go (vel-0 note-on sometimes) */
        for (n = 0; n < 128u; n++)
            if (midi_on[ch][n]) {
                if (rr(s, 2)) midi_pkt(8, 0x80 | ch, n, rr(s, 128));
                else midi_pkt(9, 0x90 | ch, n, 0);
                midi_on[ch][n] = 0;
                break;
            }
        break;
    case 5:
        sus_down[ch] = (uint8_t)rr(s, 2);
        midi_pkt(11, 0xB0 | ch, 64, sus_down[ch] ? 127u : 0u);
        break;
    case 6: midi_pkt(11, 0xB0 | ch, rr(s, 128), rr(s, 128)); break;
    case 7: midi_pkt(12, 0xC0 | ch, rr(s, 128), 0); break;
    case 8: midi_pkt(14, 0xE0 | ch, rr(s, 128), rr(s, 128)); break;
    case 9: midi_pkt(13, 0xD0 | ch, rr(s, 128), 0); break;
    case 10: midi_pkt(15, (uint32_t)(0xF8 + rr(s, 5)), 0, 0); break;   /* clock, start, continue, stop */
    default: midi_pkt(rr(s, 16), rr(s, 256), rr(s, 256), rr(s, 256)); break;   /* garbage */
    }
}

static void run_act(const act_t *a)
{
    uint32_t s = a->s, b, k;
    switch (a->kind) {
    case A_TAP:
        b = phys_btn(&s);
        btn_set(b, 1), frames(1 + rr(&s, 3)), btn_set(b, 0), frames(1 + rr(&s, 2));
        break;
    case A_HOLD:
        b = phys_btn(&s);
        btn_set(b, 1), frames(20 + rr(&s, 200)), btn_set(b, 0), frames(2);
        break;
    case A_DOWN:
        b = phys_btn(&s);
        btn_set(b, 1), btn_down |= 1u << b, frames(1 + rr(&s, 4));
        break;
    case A_UP:
        if (btn_down) {
            for (k = rr(&s, 32); !((btn_down >> (k % 32u)) & 1u); k++)
                ;
            btn_set(k % 32u, 0), btn_down &= ~(1u << (k % 32u));
        }
        frames(1 + rr(&s, 3));
        break;
    case A_KNOB: {
        int32_t d = (int32_t)rr(&s, 9) - 4;
        if (rr(&s, 8) == 0) d *= 12;                     /* spun */
        enc_add(rr(&s, 4) ? panel.enc[rr(&s, NE)] : rr(&s, NENC), d ? d : 1);
        frames(1 + rr(&s, 2));
        break;
    }
    case A_KEYTAP:
        k = rr(&s, NKEYS);
        key_set(k, 1 + rr(&s, 127)), frames(1 + rr(&s, 20)), key_set(k, 0), frames(1);
        break;
    case A_KEYDN:
        k = rr(&s, NKEYS);
        key_set(k, 1 + rr(&s, 127)), keys_down[k] = 1, frames(1);
        break;
    case A_KEYUP:
        for (k = rr(&s, NKEYS); k < NKEYS && !keys_down[k]; k++)
            ;
        if (k < NKEYS) key_set(k, 0), keys_down[k] = 0;
        frames(1);
        break;
    case A_CHORD: {
        uint32_t base = rr(&s, NKEYS - 8u), m = 3 + rr(&s, 4), i;
        for (i = 0; i < m; i++) key_set(base + i * 2u, 40 + rr(&s, 80));
        frames(5 + rr(&s, 60));
        for (i = 0; i < m; i++) key_set(base + i * 2u, 0);
        frames(1);
        break;
    }
    case A_MIDI: {
        uint32_t n = 1 + rr(&s, 6), i;
        for (i = 0; i < n; i++) act_midi(&s);
        frames(1);
        break;
    }
    case A_SYX: act_syx(&s, 0), frames(1); break;
    case A_SYXBAD: act_syx(&s, 1), frames(1); break;
    case A_WAIT: frames(1 + (rr(&s, 4) ? rr(&s, 30) : rr(&s, 300))); break;
    case A_SONG:                                         /* a song asked for (the SONGS list's, a stage's < >) */
        if (rr(&s, 2)) lnp_go(rr(&s, LNP_SONGS));
        else lnp_song_dir(rr(&s, 2) ? 1 : -1);
        frames(2);
        break;
    case A_PLAY:
        b = panel.btn[rr(&s, 3) ? B_PLAY : B_REC];
        btn_set(b, 1), frames(1 + rr(&s, 2)), btn_set(b, 0), frames(1 + rr(&s, 10));
        break;
#if BOARD_SMK37
    case A_PAD: {
        uint32_t p = rr(&s, SMK_NPAD);
        smk__padq(p, 1 + rr(&s, 127)), frames(1 + rr(&s, 20)), smk__padq(p, 0), frames(1);
        break;
    }
    case A_FADER: fm1_in.fader[rr(&s, 4)] = (uint8_t)rr(&s, 128), frames(1); break;
    case A_PEDAL: fm1_in.pedal = (uint16_t)(rr(&s, 2) ? 1000u : 0u), frames(2 + rr(&s, 80)); break;
    case A_SPAD: {                                       /* (2.0) the pads, mostly in the SOUNDS mode's half */
        uint32_t p = rr(&s, 2) ? rr(&s, SMK_NPAD / 2u) : rr(&s, SMK_NPAD);
        smk__padq(p, 1 + rr(&s, 127)), frames(1 + rr(&s, 6)), smk__padq(p, 0), frames(1 + rr(&s, 4));
        break;
    }
#endif
    case A_PLACE:                                        /* (2.0) choose a sound: mostly one of the list, else any */
#if QA_V20_CONTRACT                                      /* place 0..17 (16 the drums' slot, empty ones, out of range) */
        {
            uint32_t n = lnp_nsounds();
            ASIG_PLAY(rr(&s, 6) && n ? lnp_place_of(rr(&s, n)) : rr(&s, 18));
        }
        frames(1 + rr(&s, 3));
#else
        n_place_skip++;
        frames(1);
#endif
        break;
    case A_SELECT:                                       /* SELECT: the sounds (2.0), today the tempo / tracks */
        b = panel.btn[B_SCL];
        btn_set(b, 1), frames(1 + rr(&s, 3)), btn_set(b, 0), frames(1 + rr(&s, 3));
        if (rr(&s, 2)) enc_add(panel.enc[rr(&s, NE)], (int32_t)rr(&s, 5) - 2), frames(1);
        break;
    case A_LATCH: lnp_latch_tgl(), frames(1 + rr(&s, 4)); break;   /* (as the pedal's LATCH) */
#if QA_V20_CONTRACT
    case A_STEP: lnp_sound_step(rr(&s, 2) ? 1 : -1), frames(1 + rr(&s, 3)); break;   /* (the pedal's SND- / SND+) */
    case A_RSTOP: lnp_ring_stop(), frames(1 + rr(&s, 3)); break;                     /* (STOP ▶) */
    case A_DMUTE: lnp_drums_mute_toggle(), frames(1 + rr(&s, 3)); break;             /* (DRUMS mute) */
#endif
    case A_SETSONG:                                      /* a song of the set (stopped: at once; playing: cued) */
        if (rr(&s, 3)) lnp_go(lnp_set.n ? lnp_set.slot[rr(&s, lnp_set.n)] : 0u);
        else lnp_song_dir(rr(&s, 2) ? 1 : -1);
        frames(2 + rr(&s, 20));
        break;
    case A_SHOW:                                         /* HOME held 3 s: SHOW in / out */
        b = panel.btn[B_HOME];
        btn_set(b, 1), frames(3300u / 16u), btn_set(b, 0), frames(4);
        break;
    default: frames(1); break;
    }
}

/* ---------------------------------------------------------------- the end: let go, stop, wait --- */
static void let_go_all(void)
{
    uint32_t ch, n, k;
    for (k = 0; k < 32u; k++) if ((fm1_in.buttons >> k) & 1u) btn_set(k, 0);
    btn_down = 0;
    for (k = 0; k < NKEYS; k++) key_set(k, 0), keys_down[k] = 0;
#if BOARD_SMK37
    for (k = 0; k < SMK_NPAD; k++) smk__padq(k, 0);
    fm1_in.pedal = 0;
#endif
    for (ch = 0; ch < 16u; ch++) {
        for (n = 0; n < 128u; n++)
            if (midi_on[ch][n]) midi_pkt(8, 0x80 | ch, n, 0), midi_on[ch][n] = 0;
        if (sus_down[ch]) midi_pkt(11, 0xB0 | ch, 64, 0), sus_down[ch] = 0;
        audio_blocks(1);
    }
    frames(4);
}
static void stop_all(void)
{
    uint32_t i;
    ui.menu = 0;
    for (i = 0; i < 8u && (song.playing || transport_req == 1u || lnp_w1 || lnp_bg || ci_on); i++) {
        if ((song.playing || lnp_w1) && !ci_on)          /* STOP as a person does: PLAY (stops; a PLAY waiting for the
                                                          * 1, lnp_w1: PLAY again cancels it) */
            btn_set(panel.btn[B_PLAY], 1), frames(2), btn_set(panel.btn[B_PLAY], 0), frames(4);
        else                                             /* stopped, the background clock on (lnp_bg: its beat dots move,
                                                          * by design), or a count-in (ci_on): a STOP ends it (lnp_seq.c
                                                          * lnp_bg_block, seq.c events_block) */
            transport_req = 2, frames(4);
    }
    if (getenv("FUZZ_TRACE"))
        printf("  stop_all: playing %u req %u bg %u w1 %u page %u menu %u layer %u stage %u show %u\n", song.playing,
               transport_req, lnp_bg, lnp_w1, ui.page, ui.menu, ui.layer, lnp_stage, lnp_show);
}
static int latched(uint32_t t, char *b, size_t n)        /* what holds a note on purpose */
{
    const track_t *T = &trk[t];
    int k = 0;
    b[0] = 0;
    if (T->p[P_AHOLD]) k += snprintf(b + k, n - (size_t)k, "KBD/ARP HOLD %d ", T->p[P_AHOLD]);
    if (lnp_latch) k += snprintf(b + k, n - (size_t)k, "STAGE LATCH %04x ", lnp_latch);
    return k > 0;
}
static void end_checks(void)
{
    uint32_t t, v, i, held = 0;
    char lb[64], why[300];
    let_go_all();
    stop_all();
    frames(15000u / 16u);                                /* 15 s */
    why[0] = 0;
    for (t = 0; t < NPART && !fail_kind; t++)
        for (v = 0; v < NVOICE; v++)
            if (trk[t].v[v].active && trk[t].v[v].gate) {
                held++;
                if (latched(t, lb, sizeof lb)) {
                    if (!quiet_run)
                        printf("  (held on purpose: track %u note %u: %s)\n", t + 1u, trk[t].v[v].note, lb);
                } else if (dup_moved[trk[t].v[v].note & 127u]) {
                    known_dup++;                        /* FUZZ-2: seq.c midi_route, one track per channel and note */
                    if (!quiet_run)
                        printf("  (known FUZZ-2: track %u note %u, a MIDI note on twice, another track selected between)\n",
                               t + 1u, trk[t].v[v].note);
                } else if (trk[t].p[P_AMODE] && trk[t].nheld) {
                    known_arp++;                        /* FUZZ-3: lnp_seq.c LATCH off with a key down keeps the latched
                                                         * notes; FUZZ-4: seq.c a sound loaded under the arp, a key let go
                                                         * under the pedal (sus_wait cleared, the arp's note kept). (Coarse:
                                                         * any arp note left with everything let go) */
                    if (!quiet_run)
                        printf("  (known FUZZ-3/4: track %u arp note %u, %u notes left in the arp, %u keys counted down)\n",
                               t + 1u, trk[t].v[v].note, trk[t].nheld, trk[t].arp_phys);
                } else
                    snprintf(why, sizeof why, "track %u voice %u note %u held 15 s after everything let go and STOP "
                             "(engine %u, voice mode %d, arp %d [%u notes, %u keys down], playing %u, show %u, stage %u, layer %u)",
                             t + 1u, v, trk[t].v[v].note, trk[t].engine, trk[t].p[P_VOICE], trk[t].p[P_AMODE], trk[t].nheld,
                             trk[t].arp_phys, song.playing, lnp_show, lnp_stage, ui.layer);
            }
    if (why[0])
        failf(F_HUNG, "%s", why);
    else if (known_dup || known_arp)
        panic_req = (uint8_t)((1u << NTRK) - 1u), frames(60);   /* (a known one: ended, as a sound change does, so the
                                                                 * screen check below sees a quiet unit) */
    /* nothing touched: the same screen frame after frame (a message times out first) */
    if (!fail_kind) {
        static uint16_t a[240 * 240];
        uint32_t diff = 0, x0 = 240, y0 = 240, x1 = 0, y1 = 0, f, tip_seen = 0;
        frames(400);
        memcpy(a, screen, sizeof a);
        for (f = 0; f < 180u && !fail_kind; f++) {
            frame();
            tip_seen |= lnp_tip_on;
            for (i = 0; i < 240u * 240u; i++)
                if (screen[i] != a[i]) {
                    uint32_t x = i % 240u, y = i / 240u;
                    if (y < 16u && x >= 186u)
                        continue;                       /* (USB connected: the battery's bars fill 1, 2, 3, ui_draw.c
                                                         * batt_shown: by design) */
                    diff++;
                    x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
                }
            memcpy(a, screen, sizeof a);
        }
        if (diff && tip_seen && y0 >= 200u)
            diff = 0;                                   /* (the STAGE's tips, 20 s untouched, then one every 8 s:
                                                         * lnp_stage.c lnp_tip, by design) */
        if (diff && getenv("FUZZ_DUMP")) {              /* the last screen, as a picture (triage) */
            FILE *o = fopen(getenv("FUZZ_DUMP"), "wb");
            if (o) {
                fprintf(o, "P6 240 240 255\n");
                for (i = 0; i < 240u * 240u; i++) {
                    uint16_t c = (uint16_t)(screen[i] >> 8 | screen[i] << 8);
                    fputc((c >> 11) << 3, o), fputc(((c >> 5) & 63u) << 2, o), fputc((c & 31u) << 3, o);
                }
                fclose(o);
            }
        }
        if (diff)
            failf(F_SCREEN, "the screen changes with nothing touched (stopped, 6 s after): %u pixel changes in 3 s, "
                  "box %u,%u..%u,%u (page %u, home %u, stage %u, show %u, menu %u, layer %u, playing %u)", diff, x0, y0,
                  x1, y1, ui.page, ui.home, lnp_stage, lnp_show, ui.menu, ui.layer, song.playing);
    }
}

/* (2.0) MY ATUN and a copy of it with other sounds, both in the set (as asig_test.c's setup) */
static void asig_songs(void)
{
    uint32_t i;
    uint32_t w0 = fl_erases + fl_progs;
    if (lnp_cur == LNP_NONE || !lnp_used(0))
        return;
    for (i = 0; i < NPART; i++)
        apply_preset_to(&trk[i], (trk[i].preset + 2u + i) % ENGINES[trk[i].eng_req % NENGINES]->npresets);
    frames(10);
    lnp_put(1, 1);
    lnp_set.n = 2, lnp_set.slot[0] = 0, lnp_set.slot[1] = 1;
    lnp_set_save();
    lnp_load_now(0);
    frames(60);
    (void)w0;
}

/* ---------------------------------------------------------------- one run --- */
static const uint8_t *run_mask;                          /* the actions kept (minimising), 0 all */
static int run_seq(uint32_t upto)
{
    uint32_t i;
    struct itimerval it = {{3, 0}, {3, 0}};
    signal(SIGALRM, wd_tick);
    setitimer(ITIMER_REAL, &it, 0);
    harness_init();
    frames(120);
    asig_songs();
    for (i = 0; i < nacts && i < upto && !fail_kind; i++) {
        if (run_mask && !run_mask[i]) continue;
        cur_act = i;
        run_act(&acts[i]);
        if (trace)                                       /* (2.0: the players after each action) */
            printf("  after #%u %s: players hold %u %u %u, muted %d %d %d, gated %u %u %u, sel %u, lnp_place %u, "
                   "latch %04x, link %x, page %u\n", i, A_NAME[acts[i].kind], lnp_tsnd[0], lnp_tsnd[1], lnp_tsnd[2],
                   trk[0].p[P_MUTE], trk[1].p[P_MUTE], trk[2].p[P_MUTE], gated_n(0), gated_n(1), gated_n(2), song.sel,
                   lnp_place, lnp_latch, lnp_link, ui.page);
    }
    cur_act = i;
    if (!fail_kind)
        end_checks();
    return fail_kind;
}

/* a try in a child: its failure kind (crash: 100 + signal, sanitizer: 99) */
static int try_child(const uint8_t *mask, uint32_t upto, char *why, size_t wn)
{
    int fd[2], st = 0;
    pid_t pid;
    if (pipe(fd)) return -1;
    fflush(stdout), fflush(stderr);
    pid = fork();
    if (!pid) {
        int k, devnull = open("/dev/null", 1);
        close(fd[0]);
        if (devnull >= 0) dup2(devnull, 1), dup2(devnull, 2);
        quiet_run = 1;
        run_mask = mask;
        k = run_seq(upto);
        {
            char b[512];
            int m = k ? snprintf(b, sizeof b, "%d %d %s", k, fail_at, fail_why)
                      : snprintf(b, sizeof b, "0 -1 known: FUZZ-1 %u, FUZZ-2 %u, FUZZ-3/4 %u, ASIG-1 %u; PLACE skipped %u; "
                                 "sel-mismatch frames %u; ASIG-4 %u, ASIG-5 %u", known_mode_pend, known_dup, known_arp,
                                 known_hdr, n_place_skip, asig_selmis, known_pvdup, known_kbdup);
            if (write(fd[1], b, (size_t)m + 1u) < 0) _exit(3);
        }
        _exit(k ? 1 : 0);
    }
    close(fd[1]);
    {
        char b[512];
        ssize_t r = read(fd[0], b, sizeof b - 1u);
        int k = 0;
        close(fd[0]);
        waitpid(pid, &st, 0);
        if (r > 0 && !(WIFSIGNALED(st) || (WIFEXITED(st) && WEXITSTATUS(st) > 1))) {
            b[r] = 0;
            k = atoi(b);
            if (why) snprintf(why, wn, "%s", k ? b : strstr(b, "known") ? strstr(b, "known") : "");
            return k;
        }
        if (WIFSIGNALED(st)) { if (why) snprintf(why, wn, "signal %d", WTERMSIG(st)); return 100 + WTERMSIG(st); }
        if (WIFEXITED(st) && WEXITSTATUS(st)) { if (why) snprintf(why, wn, "exit %d (sanitizer / assert)", WEXITSTATUS(st)); return 99; }
    }
    return 0;
}

/* ddmin over the kept actions: the shortest subsequence that gives the same failure kind */
static uint8_t mask[MAXACT];
static uint32_t minimise(int kind, uint32_t upto)
{
    uint32_t n, gran = 2, i, tries = 0;
    char why[512];
    memset(mask, 0, sizeof mask);
    for (i = 0; i < upto && i < nacts; i++) mask[i] = 1;
    for (;;) {
        uint32_t idx[MAXACT], m = 0, chunk, c, progress = 0;
        for (i = 0; i < upto; i++) if (mask[i]) idx[m++] = i;
        n = m;
        if (n <= 1 || tries > 600) break;
        if (gran > n) gran = n;
        chunk = (n + gran - 1) / gran;
        for (c = 0; c < gran && tries <= 600; c++) {       /* the complement of each chunk */
            uint32_t a = c * chunk, b = a + chunk > n ? n : a + chunk, j;
            if (a >= b) continue;
            for (j = a; j < b; j++) mask[idx[j]] = 0;
            tries++;
            if (try_child(mask, upto, why, sizeof why) == kind) {
                progress = 1;
                break;
            }
            for (j = a; j < b; j++) mask[idx[j]] = 1;
        }
        if (progress) {
            gran = gran > 2 ? gran - 1 : 2;
            continue;
        }
        if (gran >= n) break;
        gran = gran * 2 > n ? n : gran * 2;
    }
    for (i = 0, n = 0; i < upto; i++) n += mask[i];
    return n;
}
static void print_seq(const uint8_t *m, uint32_t upto)
{
    uint32_t i;
    static int ready;
    if (!ready) {                                        /* (the panel's roles: the harness's, read in this process) */
        ready = 1;
        harness_init();
    }
    for (i = 0; i < upto && i < nacts; i++) {
        uint32_t s = acts[i].s, b;
        if (m && !m[i]) continue;
        printf("    #%u %s", i, A_NAME[acts[i].kind]);
        switch (acts[i].kind) {
        case A_TAP: case A_HOLD: case A_DOWN:
            b = phys_btn(&s);
            {
                uint32_t r;
                for (r = 0; r < NB && panel.btn[r] != b; r++)
                    ;
                printf(" button %u (%s)", b, r < NB ? B_NAME[r] : "not a role");
            }
            break;
        case A_KNOB: {
            int32_t d = (int32_t)rr(&s, 9) - 4;
            uint32_t e, r;
            if (rr(&s, 8) == 0) d *= 12;
            e = rr(&s, 4) ? panel.enc[rr(&s, NE)] : rr(&s, NENC);
            for (r = 0; r < NE && panel.enc[r] != e; r++)
                ;
            printf(" enc %u (role %u) %+d", e, r, d ? d : 1);
            break;
        }
        case A_KEYTAP: case A_KEYDN: printf(" key %u", rr(&s, NKEYS)); break;
        case A_PLACE: printf(" (a place; 5 in 6 one of the list)"); break;
        default: break;
        }
        printf("  (seed %08x)\n", acts[i].s);
    }
}

static int one_seed(uint32_t seed, uint32_t n, int do_min)
{
    char why[512];
    int k;
    gen(seed, n);
    k = try_child(0, nacts, why, sizeof why);
    if (!k) {
        printf("fuzz %s seed %u: %u actions ok (%s)\n", BOARD_NAME, seed, nacts, why);
        return 0;
    }
    printf("fuzz %s seed %u: FAIL %s: %s\n", BOARD_NAME, seed, k < 99 && k > 0 ? F_NAME[k] : "CRASH", why);
    if (do_min) {
        uint32_t upto = nacts, m;
        {                                               /* the action it failed at (from the child's report) */
            const char *p = strchr(why, ' ');
            int at = p ? atoi(p + 1) : -1;
            if (k < 99 && at >= 0 && (uint32_t)at < nacts && k != F_HUNG && k != F_SCREEN) upto = (uint32_t)at + 1u;
        }
        m = minimise(k, upto);
        printf("  minimal: %u of %u actions (then: let go of everything, STOP, 15 s, 3 s untouched):\n", m, upto);
        print_seq(mask, upto);
        try_child(mask, upto, why, sizeof why);
        printf("  it gives: %s\n", why);
    }
    return 1;
}

#ifndef FUZZ_NO_MAIN
int main(int argc, char **argv)
{
    int fails = 0;
    if (argc >= 5 && !strcmp(argv[1], "seeds")) {
        uint32_t from = (uint32_t)atoi(argv[2]), n = (uint32_t)atoi(argv[3]), na = (uint32_t)atoi(argv[4]), i;
        int dm = !getenv("FUZZ_MIN") || atoi(getenv("FUZZ_MIN"));
        for (i = 0; i < n; i++)
            fails += one_seed(from + i, na, dm);
        printf("fuzz %s: %u seeds x %u actions, %d failed\n", BOARD_NAME, n, na, fails);
        return fails != 0;
    }
    if (argc >= 3) {
        uint32_t seed = (uint32_t)atoi(argv[1]), na = (uint32_t)atoi(argv[2]);
        gen(seed, na);
        trace = getenv("FUZZ_TRACE") != 0;
        if (getenv("FUZZ_INLINE")) {                    /* (in this process: a debugger, the sanitizer's report) */
            int k;
            uint32_t upto = nacts;
            if (getenv("FUZZ_KEEP")) {                  /* FUZZ_KEEP=i,j,..: only these actions (a minimal sequence) */
                const char *q = getenv("FUZZ_KEEP");
                memset(mask, 0, sizeof mask);
                upto = 0;
                while (*q) {
                    uint32_t i = (uint32_t)atoi(q);
                    if (i < MAXACT) mask[i] = 1, upto = i + 1u > upto ? i + 1u : upto;
                    while (*q && *q != ',') q++;
                    if (*q) q++;
                }
                run_mask = mask;
                print_seq(mask, upto);
            }
            k = run_seq(upto);
            printf("fuzz %s seed %u: %s %s (frames %u, blocked screens left %u, SHOW writes by SysEx %u)\n", BOARD_NAME,
                   seed, k ? F_NAME[k] : "ok", fail_why, frame_no, hang_escapes, show_write_syx);
            return k != 0;
        }
        return one_seed(seed, na, 1);
    }
    printf("asig_fuzz SEED NACT | asig_fuzz seeds FROM N NACT   (ASIG_NEW=0/1, FUZZ_MIN, FUZZ_INLINE, FUZZ_TRACE, FUZZ_KEEP)\n");
    return 2;
}
#endif /* FUZZ_NO_MAIN */
