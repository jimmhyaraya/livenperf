/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.0: the SMK-37 controller and a receiver end to end, as Jim will use them (the SMK in CONTROL driving
 * another LIVEnPERF over USB). Two firmwares, two processes: the controller's lnp_ctl.c in tests/lnp_ctl_peer
 * (stand-ins for its HAL, tests/lnp_ctl_stub.h) and this one, the whole FM-1 firmware on the editor harness (the
 * receiver, lnp_ctlh.c). A frame of 16 ms each, in step: what the controller sends goes in through usb.c, what the
 * receiver sends back (its SysEx ring) goes to the controller's lnp_ctl_frame. Built twice by run_tests.sh: as the FM-1
 * ships (the pads its white keys) and with LNP_PADS + LNP_FADERS (the VIBE's).
 *   1. CONTROL on: the receiver hears the HELLO; the controller is hosted and shows the receiver's song, sound, BPM,
 *      the pads' colours and the buttons' lights as sent
 *   2. a key: the receiver plays it on its track and lets it go; OCT+ moves the controller's keys an octave, once
 *   3. PLAY: the receiver plays, the controller's STATE and PLAY light say so; PLAY again stops
 *   4. KNOB 1 on HOME: the receiver's parameter; the controller shows it (2.4: VALUE, its name over its value; TEXT 5
 *      before); MASTER from K1, its % shown
 *   5. the pads: PLAY's note and pressure (LNP_PADS) or the white key; KNOB BANK + FADER BANK the pads' mode
 *   6. a fader (LNP_FADERS) seen; the pedal down and up
 *   7. at most 30 frames a second back while nothing moves; all of it again every 2 s
 *   8. HOME + SAVE held 2 s on the controller (back to SYNTH) with a key and a pad held: the receiver lets both go and
 *      no button stays held there, nothing stored (Auditor M2)
 *   9. CONTROL again, the remote on a channel, FX and a pad held, the cable pulled: after 5 s the receiver lets go of
 *      FX and the pad (Auditor M1); the cable back: hosted again
 *  11. (2.5, UX S1) the receiver in SHOW, the cable out 0.6 s, FX and a pad let go meanwhile: let go once back
 *  10. (2.5, Port) NOT SAVED at the receiver: the red mark on the controller; the bank cued, TEXT 6: no trouble there
 *   cc ... -o lnp_ctl_peer tests/lnp_ctl_peer.c; cc ... -o lnp_ctl_e2e_test tests/lnp_ctl_e2e_test.c; ./lnp_ctl_e2e_test ./lnp_ctl_peer */
#define LNP_ATUN 1
#include <stdarg.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_ctl_e2e: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

/* ---- the controller: a process, a line a command (tests/lnp_ctl_peer.c) */
static FILE *to_peer, *from_peer;
static pid_t peer_pid;
static void peer_start(const char *path)
{
    int a[2], b[2];
    if (pipe(a) || pipe(b)) {
        perror("pipe");
        exit(2);
    }
    if (!(peer_pid = fork())) {
        dup2(a[0], 0), dup2(b[1], 1);
        close(a[0]), close(a[1]), close(b[0]), close(b[1]);
        execl(path, path, (char *)0);
        perror(path);
        _exit(2);
    }
    close(a[0]), close(b[1]);
    to_peer = fdopen(a[1], "w"), from_peer = fdopen(b[0], "r");
}
static void P(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void P(const char *f, ...)
{
    va_list ap;
    va_start(ap, f);
    vfprintf(to_peer, f, ap);
    va_end(ap);
    fputc('\n', to_peer);
    fflush(to_peer);
}
static char pl[4096];
static void peer_line(void)
{
    if (!fgets(pl, sizeof pl, from_peer)) {
        printf("lnp_ctl_e2e: the controller's process ended\n");
        exit(2);
    }
    pl[strcspn(pl, "\n")] = 0;
}
static struct {                                          /* the controller's state (q) */
    unsigned ctl, hosted, bank;
    int oct, mark;
    char rgb[200], padled[200], lvl[32], led[32], st[32], txt[6][32], scr[8][32];
} C;
static void peer_q(void)
{
    char *s;
    P("q");
    peer_line();
    sscanf(pl, "s ctl=%u hosted=%u oct=%d bank=%u", &C.ctl, &C.hosted, &C.oct, &C.bank);
#define FIELD(k, dst) if ((s = strstr(pl, k))) sscanf(s + strlen(k), "%199s", dst)
    FIELD("rgb=", C.rgb);
    FIELD("padled=", C.padled);
    FIELD("lvl=", C.lvl);
    FIELD(" led=", C.led);
    FIELD(" st=", C.st);
    C.mark = -1;
    if ((s = strstr(pl, " mark=")))
        C.mark = atoi(s + 6);
    for (;;) {
        unsigned k;
        peer_line();
        if (!strcmp(pl, "."))
            break;
        if (sscanf(pl, "txt%u=", &k) == 1 && k < 6u)
            snprintf(C.txt[k], sizeof C.txt[k], "%s", strchr(pl, '=') + 1);
        else if (sscanf(pl, "scr%u=", &k) == 1 && k < 8u)
            snprintf(C.scr[k], sizeof C.scr[k], "%s", strchr(pl, '=') + 1);
    }
}

/* ---- the wire, both ways */
static uint32_t up_msgs, up_sx, down_fr;                 /* controller -> receiver messages, its SysEx; frames back */
static int unplugged;                                    /* the cable out: nothing either way */
static void in_sysex(const uint8_t *b, uint32_t n)       /* F0 .. F7 into usb.c, then the editor's service (its frame) */
{
    uint32_t i;
    for (i = 0; i < n; i += 3u) {
        uint32_t k = n - i >= 3u ? 3u : n - i, cin = k == 3u && i + 3u < n ? 4u : k == 3u ? 7u : 4u + k;
        midi_in_event(cin | (uint32_t)b[i] << 8 | (k > 1u ? (uint32_t)b[i + 1] << 16 : 0u) | (k > 2u ? (uint32_t)b[i + 2] << 24 : 0u));
    }
    ed_service();
    sx_fr = sx_fw;
    up_sx++;
}
static void to_receiver(const uint8_t *b, uint32_t n)
{
    uint32_t i = 0;
    while (i < n) {
        uint32_t st = b[i], len;
        if (st == 0xF0u) {
            for (len = 1; i + len < n && b[i + len - 1u] != 0xF7u; len++)
                ;
            in_sysex(b + i, len);
            i += len;
            continue;
        }
        len = (st & 0xF0u) == 0xC0u || (st & 0xF0u) == 0xD0u ? 2u : 3u;
        if (i + len > n)
            break;
        midi_in_event(st >> 4 | st << 8 | (uint32_t)b[i + 1] << 16 | (len > 2u ? (uint32_t)b[i + 2] << 24 : 0u));
        up_msgs++;
        i += len;
    }
}
static uint8_t cur[80];
static uint32_t ncur;
static void back_to_peer(void)                           /* the receiver's SysEx ring: each of our frames to lnp_ctl_frame */
{
    while (so_r != so_w) {
        uint32_t pkt = sx_out_q[so_r % SXQ], cin = pkt & 15u, k, nb = cin == 4u || cin == 7u ? 3u : cin == 6u ? 2u : 1u;
        so_r++;
        for (k = 0; k < nb; k++) {
            uint8_t b = (uint8_t)(pkt >> (8u * (k + 1u)));
            if (b == 0xF0u)
                ncur = 0;
            if (ncur < sizeof cur)
                cur[ncur++] = b;
            if (b == 0xF7u && ncur >= 6u && cur[0] == 0xF0u && cur[1] == 0x7Du && cur[2] == 0x4Cu && cur[3] == 0x50u) {
                char line[300];
                uint32_t j, w = 0;
                line[w++] = 'x';
                for (j = 1; j + 1u < ncur && w + 4u < sizeof line; j++)
                    w += (uint32_t)snprintf(line + w, sizeof line - w, " %02x", cur[j]);
                line[w] = 0;
                down_fr++;
                if (!unplugged)
                    P("%s", line);
            }
        }
    }
}
static void step(void)                                   /* one frame, both ends */
{
    uint8_t b[2048];
    uint32_t n = 0, old;
    char *s, *e;
    P("t 1");
    peer_line();
    for (s = pl + 1;;) {
        unsigned long v = strtoul(s, &e, 16);
        if (e == s || n >= sizeof b)
            break;
        b[n++] = (uint8_t)v, s = e;
    }
    peer_line();                                         /* (".") */
    if (!unplugged)
        to_receiver(b, n);
    old = fm1_in.buttons;                                /* (the matrix's debounce as fm1_input.h: held over MIDI = closed) */
    fm1_in.buttons = fm1_remote_btn;
    edges_btn |= fm1_in.buttons & ~old;
    ui_frame();
#if LNP_PADS
    lnp_pads_poll();                                     /* (main.c's, a port's pads) */
#endif
    lnp_poll();
    back_to_peer();
}
static void steps(uint32_t n) { while (n--) step(); }

/* ---- the controller's controls (tests/lnp_ctl_peer.c's map: FX on hardware button 6 ... REC on 17; OCT- 4, OCT+ 5;
 * K1 MASTER encoder 0, KNOB 1 encoder 4) */
#define HB(b) (b == B_OCTDN ? 4u : b == B_OCTUP ? 5u : (uint32_t)(b) + 6u)
static void tap(uint32_t b) { P("b %x", 1u << HB(b)); steps(3); P("b 0"); steps(3); }
static uint32_t hw_pad(uint32_t n) { return n >= 8u ? n - 8u : n + 8u; }   /* (pad number, 0 bottom left -> hardware) */
static int gate_on(uint32_t note)                        /* a voice of the selected track on note, gated */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (TSEL->v[i].gate && TSEL->v[i].note == note)
            return 1;
    return 0;
}
static int any_gate(void)
{
    uint32_t t, i;
    for (t = 0; t < NTRK; t++)
        for (i = 0; i < NVOICE; i++)
            if (trk[t].v[i].gate)
                return 1;
    return 0;
}
static int lnp_pad_xdn_any(void)
{
#if LNP_PADS
    return lnp_pad_xdn != 0u;
#else
    return 0;
#endif
}
static int is_digit_str(const char *s) { return *s && strspn(s, "0123456789") == strlen(s); }

static int live_any(void)                                /* a key held on a part (MIDI in) */
{
    uint32_t i, j, a = 0;
    for (i = 0; i < NPART; i++)
        for (j = 0; j < NVOICE; j++)
            a |= trk[i].v[j].gate;
    return a != 0;
}
int main(int argc, char **argv)
{
    uint32_t i, n0, f0, p0, progs, bent;
    char b[24];
    signal(SIGPIPE, SIG_IGN);
    peer_start(argc > 1 ? argv[1] : "./lnp_ctl_peer");
    harness_init();
    steps(3);
    CHECK(!lnp_ctlh_on, "SYNTH: nobody's controller");

    /* 1 */
    P("m 1");
    steps(2);
    CHECK(lnp_ctlh_on && !strcmp(ui.msg, "SMK CONTROLLER"), "CONTROL on: the receiver hears it (%s)", ui.msg);
    steps(60);
    peer_q();
    CHECK(C.ctl == 1u && C.hosted == 1u, "the controller hosted (%u %u)", C.ctl, C.hosted);
    lnp_ctlh_text(0, b);
    CHECK(!strcmp(C.txt[0], b) && !strcmp(C.scr[2], b), "the song on the controller (%s / %s / %s)", C.txt[0], C.scr[2], b);
    lnp_ctlh_text(1, b);
    CHECK(!strcmp(C.txt[1], b) && strstr(C.scr[4], b), "the sound (%s / %s)", C.txt[1], C.scr[4]);
    snprintf(b, sizeof b, "%d BPM  REH", song.g[G_BPM]);
    CHECK(!strcmp(C.scr[5], b), "the BPM (%s, %s)", C.scr[5], b);
    {
        char want[200];
        uint32_t w = 0;
        for (i = 0; i < 16u; i++)
            w += (uint32_t)snprintf(want + w, sizeof want - w, "%02x%02x%02x", lnp_ctlh_s_rgb[i][0], lnp_ctlh_s_rgb[i][1],
                                    lnp_ctlh_s_rgb[i][2]);
        CHECK(!strcmp(C.rgb, want), "the pads' colours as the receiver sent them");
        for (w = 0, i = 0; i < LNP_CH_NL; i++)
            want[w++] = (char)('0' + lnp_ctlh_s_lvl[i]);
        want[w] = 0;
        CHECK(!strcmp(C.lvl, want), "the buttons' lights as sent (%s / %s)", C.lvl, want);
    }

    /* 2 */
    CHECK(!any_gate(), "nothing sounding yet");
    P("v 5 100");                                        /* (F3: keybed key 5, bit 0 of the 27) */
    P("k 1");
    steps(3);
    CHECK(gate_on(53u), "F3 played on the receiver's track");
    P("k 0");
    steps(3);
    CHECK(!gate_on(53u), "F3 let go");
    tap(B_OCTUP);
    peer_q();
    CHECK(C.oct == 1, "OCT+: the controller's keys an octave up (%d)", C.oct);
    P("k 1");
    steps(3);
    CHECK(gate_on(65u) && !gate_on(77u), "F3 an octave up, once (not the receiver's octave on top)");
    P("k 0");
    steps(3);
    tap(B_OCTDN);
    peer_q();
    CHECK(C.oct == 0, "OCT- back (%d)", C.oct);

    /* 3 */
    CHECK(!song.playing, "stopped");
    tap(B_PLAY);
    steps(70);
    peer_q();
    CHECK(song.playing, "PLAY from the controller: playing");
    {
        char fl[3] = {C.st[10], C.st[11], 0};
        CHECK(strtoul(fl, 0, 16) & 1u, "the controller's STATE: PLAY (%s)", C.st);
    }
    /* (the lights: the harness has no LED map, ui_leds' picture stays dark here; lnp_ctlh_test checks the levels, the
     * hardware the rest) */
    CHECK(!strncmp(C.scr[6], "PLAY", 4), "the controller's screen says PLAY (%s)", C.scr[6]);
    tap(B_PLAY);
    steps(6);
    CHECK(!song.playing, "PLAY again: stopped");

    /* 4 */
    lnp_stage = 0, lnp_show = 0, ui.home = 1;
    steps(3);
    P("e 4 3");                                          /* (KNOB 1 +3) */
    steps(8);
    peer_q();
    {                                                    /* (2.4: VALUE, its name over its value; TEXT 5 still sent,
                                                          * for an SMK before 2.4: it was shown whole, big) */
        char nv[48];
        snprintf(nv, sizeof nv, "%s %s", C.scr[1], C.scr[2]);
        CHECK(C.txt[5][0] && !strcmp(nv, C.txt[5]), "KNOB 1: its name and value on the controller (%s / %s)", C.txt[5], nv);
    }
    ed_master = 0;
    P("e 0 -2");                                         /* (K1: MASTER -2) */
    steps(4);
    CHECK(ed_master != 0u && !strncmp(ui.msg, "MASTER ", 7), "K1: the receiver's MASTER (%u, %s)", ed_master, ui.msg);
    peer_q();
    CHECK(!strcmp(C.scr[1], "MASTER") && !strcmp(C.scr[2], ui.msg + 7), "K1: MASTER and its %% on the controller (%s %s)",
          C.scr[1], C.scr[2]);
    ui.home = 0;
    steps(150);                                          /* (TEXT 5 gone) */

    /* 5 */
#if LNP_PADS
    lnp_smk_play = 1;
    song.sel = 0;
    lnp_stage = 1, ui.home = 1;                          /* (2.7: PLAY's pads are STAGE's and Show's) */
    steps(3);
    P("p %u 100", hw_pad(0));
    steps(2);
    CHECK(lnp_pp_note[8] != 0u, "pad 1 in PLAY: a note on the receiver");
    P("r %u 90", hw_pad(0));
    steps(3);
    CHECK(lnp_pp_v[8] == 90u, "pad 1's pressure (%u)", lnp_pp_v[8]);
    P("r %u 0", hw_pad(0));
    P("p %u 0", hw_pad(0));
    steps(3);
    CHECK(lnp_pp_note[8] == 0u, "pad 1 let go");
    for (i = 0; i < 2u; i++) {                           /* (2.7: the modes are STAGE's and Show's: elsewhere nothing) */
        lnp_stage = (uint8_t)i;
        steps(3);
        p0 = lnp_smk_play;
        P("b 1");                                        /* (KNOB BANK, then FADER BANK with it) */
        steps(1);
        P("b 3");
        steps(2);
        P("b 0");
        steps(3);
        CHECK(lnp_smk_play == (p0 + i) % LNP_PADS_N, "KNOB BANK + FADER BANK: the receiver's pads' next mode on STAGE (%u, %u)", i, lnp_smk_play);
    }
    lnp_smk_play = 2, lnp_stage = 1;                     /* (SOUNDS on STAGE: the song's sounds' colours, no LED map needed) */
    steps(150);
    peer_q();
    {
        char want[200];
        uint32_t w = 0;
        for (i = 0; i < 16u; i++)
            w += (uint32_t)snprintf(want + w, sizeof want - w, "%02x%02x%02x", lnp_ctlh_s_rgb[i][0], lnp_ctlh_s_rgb[i][1],
                                    lnp_ctlh_s_rgb[i][2]);
        CHECK(!strcmp(C.rgb, want), "SOUNDS: the pads' colours on the controller as sent");
        CHECK(strspn(want, "0") != strlen(want), "SOUNDS: some pads lit (%s)", want);
        CHECK(strspn(C.padled, "0") != strlen(C.padled), "SOUNDS: the controller's pads lit");
    }
    lnp_stage = 0;
    lnp_smk_play = 0;
    ui.home = 0;
    steps(3);
#endif
    P("p %u 100", hw_pad(0));
    steps(2);
#if LNP_PADS
    CHECK(lnp_pad_xdn != 0u, "pad 1 on STAGE / SOUNDS: the receiver's pads");
#else
    CHECK((lnp_ctlh_kb & 1u) && gate_on(53u), "pad 1, no pads here: the white key F3 plays");
#endif
    P("p %u 0", hw_pad(0));
    steps(3);
    CHECK(!(lnp_ctlh_kb & 1u) && !gate_on(53u), "pad 1 let go");

    /* 6 */
#if LNP_FADERS
    P("f 0 10");
    steps(3);
    CHECK(lnp_fknown & 0x100u, "fader 1: seen by the receiver");
#endif
    P("d 100");
    steps(4);
    P("d 900");
    steps(4);
    CHECK(lnp_ctlh_pdn, "the pedal down at the receiver");
    P("d 100");
    steps(4);
    CHECK(!lnp_ctlh_pdn, "the pedal up");

    /* 7 */
    steps(10);
    f0 = down_fr;
    n0 = up_msgs;
    steps(125);                                          /* (2 s quiet) */
    CHECK(down_fr - f0 <= 2u * 30u + 1u, "at most 30 frames a second back (%u in 2 s)", down_fr - f0);
    CHECK(down_fr - f0 >= 3u, "all of it again every 2 s (%u)", down_fr - f0);
    CHECK(up_msgs - n0 <= 4u, "the controller quiet while nothing moves (%u messages)", up_msgs - n0);

    /* 8 */
    lnp_stage = 0, lnp_show = 0, ui.home = 1;            /* (HOME: where SAVE held 1 s stores the song) */
#if LNP_PADS
    lnp_smk_play = 1;                                    /* (PLAY: the pad a note; SOUNDS would change the sound, stored) */
#endif
    steps(3);
    P("k 1");
    P("p %u 100", hw_pad(2));
    steps(3);
    CHECK(any_gate() || lnp_ctlh_kb || lnp_pad_xdn_any(), "a key and a pad held");
    steps(400);                                          /* (what earlier changes left to store: stored first) */
    progs = fl_progs;
    P("b %x", 1u << HB(B_HOME) | 1u << HB(B_SAVE));
    steps(2100u / 16u + 3u);
    peer_q();
    CHECK(C.ctl == 0u, "HOME + SAVE 2 s: the controller back to SYNTH");
    P("b 0");
    P("k 0");
    steps(10);
    CHECK(!gate_on(53u), "SYNTH: the key it held let go at the receiver (Auditor M2)");
    CHECK(!(lnp_ctlh_kb & 4u) && !lnp_pad_xdn_any(), "SYNTH: the pad it held let go (Auditor M2)");
#if LNP_PADS
    CHECK(lnp_pp_note[hw_pad(2)] == 0u, "SYNTH: the pad's PLAY note ended (Auditor M2)");
    lnp_smk_play = 0, ui.home = 0;
#endif
    CHECK(!fm1_remote_btn, "no button left held at the receiver (%x)", fm1_remote_btn);
    CHECK(fl_progs == progs, "HOME + SAVE: nothing stored at the receiver (%u writes)", fl_progs - progs);
    for (i = 0; i < 400u && lnp_ctlh_on; i++)
        step();
    CHECK(!lnp_ctlh_on, "SYNTH: the receiver lets the controller go after 5 s");

    /* 9 */
    song.g[G_RMCH] = 3;                                  /* (the remote on channel 3: remote_poll drops nothing by itself) */
    P("m 1");
    steps(40);
    CHECK(lnp_ctlh_on, "CONTROL again: heard");
#if LNP_PADS
    lnp_smk_play = 1, ui.home = 1;
    steps(2);
#endif
    P("b %x", 1u << HB(B_FX));
    P("p %u 100", hw_pad(0));
    P("k 1");
    P("w %d 60", -65536);
    steps(5);
    CHECK((fm1_remote_btn >> panel.btn[B_FX]) & 1u, "FX held from the controller");
    for (i = 0, bent = 0; i < NPART; i++)
        bent |= trk[i].bend != 0;
    CHECK(bent && live_any(), "a key and the pitch wheel held from it");
    unplugged = 1;
    for (i = 0; i < 400u && lnp_ctlh_on; i++)
        step();
    steps(5);
    CHECK(!lnp_ctlh_on, "the cable out: gone (%u frames)", i);
    CHECK(!((fm1_remote_btn >> panel.btn[B_FX]) & 1u), "gone: FX let go at the receiver (Auditor M1)");
    for (i = 0, bent = 0; i < NPART; i++)
        bent |= trk[i].bend != 0;
    CHECK(!bent && !live_any(), "gone: its key and its wheel let go too (2.5, QA M-10)");
    P("k 0");
    P("w 0 0");
#if LNP_PADS
    CHECK(lnp_pp_note[8] == 0u && !lnp_pad_xdn_any(), "gone: the PLAY pad's note let go (Auditor M1)");
#else
    CHECK(!lnp_ctlh_kb && !gate_on(53u), "gone: the white key let go");
#endif
    P("b 0");
    P("p %u 0", hw_pad(0));
    unplugged = 0;
    steps(200);
    peer_q();
    CHECK(lnp_ctlh_on && C.hosted, "the cable back: both connected again");
    /* 11 */
    lnp_stage = 1, lnp_show = 1, ui.home = 0;
    steps(20);
    P("b %x", 1u << HB(B_FX));
    P("p %u 100", hw_pad(0));
    steps(5);
    CHECK((fm1_remote_btn >> panel.btn[B_FX]) & 1u, "SHOW: FX held from the controller");
    unplugged = 1;
    P("u 0");
    steps(20);
    P("b 0");
    P("p %u 0", hw_pad(0));
    steps(20);
    unplugged = 0;
    P("u 1");
    steps(10);
    CHECK(lnp_ctlh_on && !((fm1_remote_btn >> panel.btn[B_FX]) & 1u), "SHOW, the cable out 0.6 s, FX let go meanwhile: let go (UX S1)");
    CHECK(!lnp_ctlh_kb && !lnp_pad_xdn_any(), "the pad too");
    lnp_show = 0;
    steps(5);
    /* 10 */
    lnp_stage = 1, lnp_show = 0, ui.home = 0;
    lnp_load_now(0);                                     /* (a bank as it is stored) */
    steps(130);
    peer_q();
    CHECK(!lnp_dirty() && C.mark < 0, "saved: no mark on the controller (%d)", C.mark);
    trk[0].p[P_REV] ^= 1;
    steps(130);
    peer_q();
    CHECK(lnp_dirty() && C.mark >= 120 && C.mark <= 230, "NOT SAVED: the mark on the controller (%d)", C.mark);
    lnp_ctlh_text(0, b);
    CHECK(!strcmp(C.scr[2], b), "its name in its place (%s / %s)", C.scr[2], b);
    trk[0].p[P_REV] ^= 1;
    steps(130);
    peer_q();
    CHECK(C.mark < 0, "as it was: the mark gone (%d)", C.mark);
    song.playing = 1, lnp_cue = 0;
    steps(130);
    peer_q();
    CHECK(!strcmp(lnp_ctlh_s_txt[6], (lnp_name(0, b), b)) && C.hosted && !strcmp(C.scr[2], C.txt[0]),
          "the bank cued: told (%s), the controller's screen the same (%s)", lnp_ctlh_s_txt[6], C.scr[2]);
    lnp_cue = LNP_NONE, song.playing = 0;
    (void)is_digit_str;
    fclose(to_peer);
    waitpid(peer_pid, 0, 0);
    if (fails)
        return 1;
    printf("lnp_ctl_e2e: ok (%s; %u messages up, %u SysEx up, %u frames back)\n", LNP_PADS ? "pads, faders" : "the white keys",
           up_msgs, up_sx, down_fr);
    return 0;
}
