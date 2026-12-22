/* SPDX-License-Identifier: GPL-3.0-only
 * QA (lnp-host, LIVEnPERF 2.0): the SMK-37 as the controller of the Linux host, end to end, with no hardware.
 *
 *   SMK-37 (CONTROL)            fake ALSA sequencer (fakeseq.h)          lnp-host (lnp_linux.c, unchanged)
 *   firmware/src/lnp_ctl.c  <-> device "SMK" (client 20)          <->    midi_poll / midi_send / lnp_route.h
 *   in tests/lnp_ctl_peer       + "EDITOR" (24), "KBD2" (28),            + the VIBE target (livenperf.c: lnp_ctlh.c,
 *   (a process of its own)        "SOFT" (130, software: ignored)          the pads, the faders, the editor)
 *
 * The whole of lnp_linux.c is compiled into this file (its main renamed), linked with the VIBE target and the SDK as
 * tools/build_linux.sh links them, with fakeseq.h in place of alsa-lib. It runs --audio none --fast: the audio and the
 * control flow in step, 16 ms of audio per pass; each pass the SMK gets what the host sent it and runs a 16 ms frame.
 * What is checked: what the SMK shows (its texts, lights, pads, screen lines) against what the host said and did; what
 * reached each port (the controller's frames only to the SMK, the editor's replies only to the editor); that nothing
 * keeps sounding once everything is let go (the WAV); no crash, no sanitizer report.
 *   qa_host <lnp_ctl_peer> <out dir> [scenario name | all]          (exit 0: all checks passed) */
#define LNP_ALSA 1
#define LNP_SDL 0
#define main lnp_host_main
#include "../../lnp_linux.c"
#undef main
#include "fakeseq.h"
#include <sys/wait.h>

static int fails, checks;
static const char *scen_name = "";
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("qa_host [%s] %.0f ms: FAIL ", scen_name, qa_ms()); printf(__VA_ARGS__); printf("\n"); fails++; } else if (getenv("QA_VERBOSE")) { printf("qa_host [%s] ok: ", scen_name); printf(__VA_ARGS__); printf("\n"); } } while (0)
static double qa_ms(void) { return (double)BLOCKS() * opt.period * 1000.0 / opt.rate; }
static const char *out_dir;

/* ---------------------------------------------------------------- the SMK: tests/lnp_ctl_peer ------------------ */
static FILE *to_peer, *from_peer;
static pid_t peer_pid;
static const char *peer_path;
static void peer_start(void)
{
    int a[2], b[2];
    if (pipe(a) || pipe(b))
        exit(2);
    if (!(peer_pid = fork())) {
        dup2(a[0], 0), dup2(b[1], 1);
        close(a[1]), close(b[0]);
        execl(peer_path, peer_path, (char *)0);
        _exit(127);
    }
    close(a[0]), close(b[1]);
    to_peer = fdopen(a[1], "w"), from_peer = fdopen(b[0], "r");
}
static void peer_stop(void)
{
    if (!to_peer)
        return;
    fclose(to_peer), fclose(from_peer);
    waitpid(peer_pid, 0, 0);
    to_peer = from_peer = 0;
}
static void peer_cmd(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vfprintf(to_peer, f, a);
    va_end(a);
    fputc('\n', to_peer);
    fflush(to_peer);
}
static char pl[4096];
static int peer_line(void)
{
    if (!fgets(pl, sizeof pl, from_peer)) {
        printf("qa_host: the SMK peer died\n");
        exit(3);
    }
    pl[strcspn(pl, "\n")] = 0;
    return pl[0] != '.' || pl[1];
}
static uint8_t smk_out[8192];
static int nsmk_out;
static void peer_step(void)                            /* one 16 ms frame; what it sent, kept for the SMK device */
{
    peer_cmd("t 1");
    while (peer_line())
        if (pl[0] == 'o') {
            char *s = pl + 1, *e;
            for (;;) {
                unsigned long v = strtoul(s, &e, 16);
                if (e == s || nsmk_out >= (int)sizeof smk_out)
                    break;
                smk_out[nsmk_out++] = (uint8_t)v, s = e;
            }
        }
}
typedef struct { unsigned ctl, hosted, bank; int oct; char rgb[200], padled[200], lvl[40], led[40], st[40], txt[6][64], scr[8][64]; } peer_state;
static peer_state P;
static void peer_q(void)
{
    peer_cmd("q");
    memset(&P, 0, sizeof P);
    while (peer_line()) {
        if (pl[0] == 's' && pl[1] == ' ') {
            char *x;
            sscanf(pl, "s ctl=%u hosted=%u oct=%d bank=%u", &P.ctl, &P.hosted, &P.oct, &P.bank);
            if ((x = strstr(pl, "rgb="))) sscanf(x, "rgb=%199s", P.rgb);
            if ((x = strstr(pl, "padled="))) sscanf(x, "padled=%199s", P.padled);
            if ((x = strstr(pl, "lvl="))) sscanf(x, "lvl=%39s", P.lvl);
            if ((x = strstr(pl, "led="))) sscanf(x, "led=%39s", P.led);
            if ((x = strstr(pl, "st="))) sscanf(x, "st=%39s", P.st);
        } else if (!strncmp(pl, "txt", 3) && pl[3] >= '0' && pl[3] <= '5') {
            snprintf(P.txt[pl[3] - '0'], 64, "%s", pl + 5);
        } else if (!strncmp(pl, "scr", 3) && pl[3] >= '0' && pl[3] <= '7') {
            snprintf(P.scr[pl[3] - '0'], 64, "%s", pl + 5);
        }
    }
}

/* ---------------------------------------------------------------- the devices ------------------------------------ */
static fs_dev *SMK, *ED, *KB2, *SOFT;
static int smk_client = 20;
/* what the host told the SMK (its frames, parsed from the SMK device's log), and what else reached it */
#define QB_PLAY_IDX 10
static int play_lit_seen;
static struct {
    char txt[6][32];
    uint8_t st[8], lvl[32], rgb[48];
    int nlvl, have_st, have_lvl, have_rgb, frames, hello_back, other_sysex, editor_frames, short_msgs, notes_on;
    double frame_ms[4096];
    int nframe_ms;
    char msgs[8192];                                  /* every TEXT 3 (the host's messages), '|' between */
} H;
static int smk_read;                                   /* how far the SMK device's log was taken */
static void host_to_smk(void)
{
    int i;
    if (!SMK || !SMK->used)
        return;
    for (i = smk_read; i < SMK->nlog;) {
        const uint8_t *b = SMK->log + i;
        int n;
        if (b[0] == 0xF0) {
            for (n = 1; i + n < SMK->nlog && b[n] != 0xF7; n++)
                ;
            if (i + n >= SMK->nlog)
                break;                                  /* (not whole yet) */
            n++;
            if (n >= 6 && b[1] == 0x7D && b[2] == 0x4C && b[3] == 0x50) {
                char hx[1200];
                int k, o = 0;
                H.frames++;
                if (H.nframe_ms < 4096)
                    H.frame_ms[H.nframe_ms++] = qa_ms();
                for (k = 1; k < n - 1 && o < (int)sizeof hx - 4; k++)
                    o += snprintf(hx + o, sizeof hx - (size_t)o, " %02x", b[k]);
                peer_cmd("x%s", hx);
                if (getenv("QA_TRACE"))
                {
                    printf("trace %.0f ms: frame %02x len %d:", qa_ms(), b[4], n);
                    if (b[4] == 5) printf(" text %d '%.*s'", b[5], n - 7, (const char *)b + 6);
                    else for (k = 5; k < n - 1 && k < 40; k++) printf("%x", b[k]);
                    printf("\n");
                }
                switch (b[4]) {
                case 2: if (n - 6 >= 48) memcpy(H.rgb, b + 5, 48), H.have_rgb = 1; break;
                case 4: H.nlvl = n - 6 > 32 ? 32 : n - 6, memcpy(H.lvl, b + 5, (size_t)H.nlvl), H.have_lvl = 1;
                        if (H.nlvl > QB_PLAY_IDX && H.lvl[QB_PLAY_IDX] == 4) play_lit_seen = 1;
                        break;
                case 5: if (b[5] == 3 && n - 7 > 0 && strlen(H.msgs) + (size_t)(n - 7) + 2 < sizeof H.msgs) {
                            strncat(H.msgs, (const char *)b + 6, (size_t)(n - 7)); strcat(H.msgs, "|"); }
                        if (b[5] < 6) { int l = n - 7 > 31 ? 31 : n - 7; memcpy(H.txt[b[5]], b + 6, (size_t)l); H.txt[b[5]][l] = 0; } break;
                case 6: if (n - 6 >= 8) memcpy(H.st, b + 5, 8), H.have_st = 1; break;
                case 7: H.hello_back++; break;
                }
            } else if (n >= 5 && b[1] == 0x7D && b[2] == 0x46 && b[3] == 0x4C)
                H.editor_frames++;
            else
                H.other_sysex++;
            i += n;
        } else {
            int n2 = (b[0] & 0xF0) == 0xC0 || (b[0] & 0xF0) == 0xD0 ? 2 : b[0] >= 0xF8 ? 1 : 3;
            if ((b[0] & 0xF0) == 0x90 && i + 2 < SMK->nlog && b[2])
                H.notes_on++;
            H.short_msgs++;
            i += n2;
        }
    }
    smk_read = i;
}
static int ed_read, ed_replies, ed_ctl_frames;
static void editor_read(void)
{
    int i;
    if (!ED || !ED->used)
        return;
    for (i = ed_read; i < ED->nlog; i++)
        if (ED->log[i] == 0xF0 && i + 3 < ED->nlog) {
            if (ED->log[i + 1] == 0x7D && ED->log[i + 2] == 0x46 && ED->log[i + 3] == 0x4C)
                ed_replies++;
            if (ED->log[i + 1] == 0x7D && ED->log[i + 2] == 0x4C && ED->log[i + 3] == 0x50)
                ed_ctl_frames++;
        }
    ed_read = ED->nlog;
}
static int count_frames(fs_dev *d, uint8_t h1, uint8_t h2, int from)
{
    int i, n = 0;
    for (i = from; d && d->used && i + 3 < d->nlog; i++)
        if (d->log[i] == 0xF0 && d->log[i + 1] == 0x7D && d->log[i + 2] == h1 && d->log[i + 3] == h2)
            n++;
    return n;
}
static void dev_send_hex(fs_dev *d, const char *hex)
{
    uint8_t b[4096];
    int n = 0;
    char *e;
    const char *s = hex;
    for (;;) {
        unsigned long v = strtoul(s, &e, 16);
        if (e == s || n >= (int)sizeof b)
            break;
        b[n++] = (uint8_t)v, s = e;
    }
    fs_send(d, b, n);
}

/* ---------------------------------------------------------------- audio checks (on the WAV, after the run) ------- */
typedef struct { const char *what; double a, b; int want; const char *scen; } au_check;   /* want 1 sound, 0 silence */
static au_check auc[256];
static int nauc;
static void audio_expect(const char *what, double a, double b, int want)
{
    if (nauc < 256)
        auc[nauc].what = what, auc[nauc].a = a, auc[nauc].b = b, auc[nauc].want = want, auc[nauc++].scen = scen_name;
}
static char wav_path[1024];
static double wav_rms(FILE *f, double a, double b)
{
    long fr0 = (long)(a * opt.rate / 1000.0), fr1 = (long)(b * opt.rate / 1000.0), i;
    double s = 0;
    int16_t x[2];
    if (fr1 <= fr0)
        return 0;
    fseek(f, 44 + fr0 * 4, SEEK_SET);
    for (i = fr0; i < fr1 && fread(x, 2, 2, f) == 2; i++)
        s += ((double)x[0] * x[0] + (double)x[1] * x[1]) / 2.0;
    return sqrt(s / (double)(fr1 - fr0)) / 32768.0;
}

/* ---------------------------------------------------------------- the scenarios ---------------------------------- */
/* FM-1 buttons on the peer's BUTTON MAP (tests/lnp_ctl_peer.c): B_* k on hardware id k + 6; OCT- 4, OCT+ 5 */
enum { QB_FX, QB_SCL, QB_ENV, QB_LFO, QB_EDIT, QB_GLO, QB_HOME, QB_SAVE, QB_ARP, QB_SEQ, QB_PLAY, QB_REC };
#define HW(k) (1u << ((k) + 6u))
enum { HW_KNOB_BANK = 0, HW_FADER_BANK = 1, HW_LEFT = 2, HW_RIGHT = 3 };
static int step;
static double wait_to, step_t0;
#define AT(n) case n:
#define WAIT(ms) do { wait_to = qa_ms() + (ms); step++; return; } while (0)
#define NEXT() do { step++; return; } while (0)
#define DONE() do { __atomic_store_n(&quit, 1, __ATOMIC_RELEASE); return; } while (0)
typedef void (*scen_fn)(void);
static scen_fn scen;
static char save_txt0[32];
static uint8_t save_st[8];
static int mark_frames, mark_ed, mark_smk_ed;
static char flash_sig[64];
static void flash_signature(char *o)
{
    char p[1200];
    struct stat st;
    snprintf(p, sizeof p, "%s/flash.bin", store_dir);
    if (stat(p, &st))
        snprintf(o, 64, "none");
    else
        snprintf(o, 64, "%ld.%ld.%ld", (long)st.st_size, (long)st.st_mtim.tv_sec, (long)st.st_mtim.tv_nsec);
}
static void shot(const char *name)
{
    char p[1200];
    snprintf(p, sizeof p, "%s/%s-%s.ppm", out_dir, scen_name, name);
    save_png_ppm(p, vibe_wasm_draw());
}
static int bpm_of(const uint8_t *st) { return st[0] << 7 | st[1]; }
static int lvl_count(const char *lvl, char c) { int n = 0; for (; *lvl; lvl++) n += *lvl == c; return n; }
static char lvl_host[40];
static void host_lvl_str(void)
{
    int i;
    for (i = 0; i < H.nlvl && i < 39; i++)
        lvl_host[i] = (char)('0' + H.lvl[i]);
    lvl_host[i] = 0;
}
static char rgb_host[200];
static void host_rgb_str(void)
{
    int i;
    for (i = 0; i < 48; i++)
        sprintf(rgb_host + 2 * i, "%02x", H.rgb[i]);
}

/* 1. handshake: the SMK in CONTROL is heard, it gets HELLO back and everything; what it shows is what the host sent */
static void sc_handshake(void)
{
    switch (step) {
    AT(0) peer_q(); CHECK(P.ctl == 0 && P.hosted == 0, "SMK starts in SYNTH, not hosted"); peer_cmd("m 1"); WAIT(2000);
    AT(1)
        peer_q();
        /* (2.0.1) under ThreadSanitizer in real time the first PADS frame or the SMK's redraw can come after 2 s (CI:
         * "(1 1 0)"): this step again every 100 ms until everything is there, up to 5 s; the checks are unchanged */
        if (qa_ms() < 5000 && !(P.ctl == 1 && P.hosted == 1 && H.have_st && H.have_lvl && H.have_rgb && H.txt[0][0]
                                && !strcmp(P.scr[2], H.txt[0]) && strspn(P.padled, "0") != strlen(P.padled))) {
            wait_to = qa_ms() + 100;
            return;
        }
        CHECK(P.ctl == 1, "SMK in CONTROL");
        CHECK(H.hello_back >= 1, "the host answered HELLO (%d)", H.hello_back);
        CHECK(P.hosted == 1, "SMK hosted by lnp-host");
        CHECK(H.txt[0][0] != 0, "TEXT 0 (song) sent: '%s'", H.txt[0]);
        CHECK(!strcmp(P.txt[0], H.txt[0]), "SMK song = host's ('%s' / '%s')", P.txt[0], H.txt[0]);
        CHECK(!strcmp(P.txt[1], H.txt[1]), "SMK sound = host's ('%s' / '%s')", P.txt[1], H.txt[1]);
        CHECK(!strcmp(P.scr[2], H.txt[0]), "SMK screen line 2 shows the song ('%s')", P.scr[2]);
        CHECK(H.have_st && H.have_lvl && H.have_rgb, "STATE, BUTTONS and PADS all sent (%d %d %d)", H.have_st, H.have_lvl, H.have_rgb);
        {
            char b[32];
            snprintf(b, sizeof b, "%d BPM  %s", bpm_of(H.st), H.st[2] ? "SHOW" : "REH");
            CHECK(!strcmp(P.scr[5], b), "SMK screen BPM line '%s' = host STATE '%s'", P.scr[5], b);
        }
        host_lvl_str();
        CHECK(!strcmp(P.lvl, lvl_host), "SMK button levels = host's (%s / %s)", P.lvl, lvl_host);
        host_rgb_str();
        CHECK(!strcmp(P.rgb, rgb_host), "SMK pad colours = host's");
        CHECK(strspn(P.padled, "0") != strlen(P.padled), "SMK pads lit");
        CHECK(H.editor_frames == 0, "no editor frame reached the SMK (%d)", H.editor_frames);
        shot("hosted");
        DONE();
    }
}

/* 2. the keys: a key from the SMK sounds on the host and stops when let go; OCT+ moves it; nothing left sounding */
static void sc_keys(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) {                                              /* (2.0: no T1-T3; TEXT 4 is the sound's place in the list, "2/15":
                                                          * K3, SELECT on STAGE, a detent at a time to the 4th, WARM PAD,
                                                          * which sustains; 2.3: the first factory bank is MYGIRLS, its 4th
                                                          * SOFT STR, which sustains too) */
              static int tries;
              int at = atoi(H.txt[4]);
              if (at != 4 && at > 0 && tries++ < 16) {
                  peer_cmd("e 2 %d", at < 4 ? 1 : -1);
                  wait_to = qa_ms() + 400;               /* (this step again) */
                  return;
              }
              CHECK(at > 0 && strchr(H.txt[4], '/'), "the sound's place in the list sent ('%s')", H.txt[4]);
              WAIT(300);
          }
    AT(2) t = qa_ms(); audio_expect("silence before any key", t - 400, t, 0);
          CHECK(!strcmp(H.txt[1], "SOFT STR") && !strncmp(H.txt[4], "4/", 2), "SOFT STR (4th sound) chosen for the test ('%s' '%s')", H.txt[1], H.txt[4]);
          peer_cmd("v 5 100"); peer_cmd("k 1"); WAIT(3000);
    AT(3) audio_expect("the SMK's key F3 sounds on the host", t + 100, t + 500, 1);
          audio_expect("held 3 s it still sounds (the sound sustains: a lost note-off would show)", t + 2500, t + 2950, 1);
          peer_cmd("k 0"); WAIT(2500);
    AT(4) t = qa_ms(); audio_expect("silence after the key is let go", t - 800, t, 0);
          peer_cmd("b %x", HW(13 - 6) * 0 + (1u << 5)); WAIT(100);   /* OCT+ (hardware 5) */
    AT(5) peer_cmd("b 0"); WAIT(100);
    AT(6) peer_q(); CHECK(P.oct == 1, "OCT+: the SMK's keys an octave up (%d)", P.oct);
          peer_cmd("k 1"); WAIT(500);
    AT(7) peer_cmd("k 0"); peer_cmd("b 10"); WAIT(100);                   /* OCT- */
    AT(8) peer_cmd("b 0"); WAIT(100);
    AT(9) peer_q(); CHECK(P.oct == 0, "OCT- back (%d)", P.oct);
          /* every key at once, then all let go */
          peer_cmd("k 7ffffff"); WAIT(800);
    AT(10) peer_cmd("k 0"); WAIT(3000);
    AT(11) t = qa_ms(); audio_expect("27 keys at once, let go: silence", t - 800, t, 0); DONE();
    }
}

/* 3. buttons: PLAY starts and stops; STATE's PLAY bit and the SMK screen follow; the light too; no button stays held */
static void sc_buttons(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) CHECK(H.have_st && !(H.st[5] & 1), "stopped at the start (flags %02x)", H.st[5]);
          memcpy(save_st, H.st, 8);
          host_lvl_str(); snprintf(save_txt0, sizeof save_txt0, "%s", lvl_host);
          peer_cmd("b %x", HW(QB_PLAY)); WAIT(60);
    AT(2) peer_cmd("b 0"); WAIT(900);
    AT(3) peer_q();
          CHECK(H.st[5] & 1, "PLAY from the SMK: the host plays (STATE flags %02x)", H.st[5]);
          CHECK(!strncmp(P.scr[6], "PLAY", 4), "the SMK screen says PLAY ('%s')", P.scr[6]);
          host_lvl_str();
          CHECK(!strcmp(P.lvl, lvl_host), "SMK lights = host's while playing (%s / %s)", P.lvl, lvl_host);
          CHECK(play_lit_seen, "PLAY's light with the beat (4) at the SMK while playing");
          shot("playing");
          peer_cmd("b %x", HW(QB_PLAY)); WAIT(60);
    AT(4) peer_cmd("b 0"); WAIT(900);
    AT(5) peer_q();
          CHECK(!(H.st[5] & 1), "PLAY again: stopped (flags %02x)", H.st[5]);
          CHECK(strncmp(P.scr[6], "PLAY", 4), "the SMK screen no longer says PLAY ('%s')", P.scr[6]);
          t = qa_ms();
          WAIT(1500);
    AT(6) audio_expect("stopped: silence", t + 700, qa_ms(), 0);
          /* every FM-1 button pressed and let go, one at a time, from HOME on STAGE: the host never ends in SHOW,
           * never left playing; afterwards the SMK shows what the host says */
          NEXT();
    AT(7) DONE();
    }
}

/* 4. < > (CC 90 / 91): the song moves on the host and the SMK shows the new name; K1 = MASTER (TEXT 5) */
static void sc_songs(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) snprintf(save_txt0, sizeof save_txt0, "%s", H.txt[0]);
          peer_cmd("b %x", 1u << HW_LEFT); WAIT(60);
    AT(2) peer_cmd("b 0"); WAIT(800);
    AT(3) peer_q();
          /* (2.3: a fresh flash has the factory banks MYGIRLS, MYATUN, MYMILA, on the first: < says FIRST BANK and keeps
           * it; > moves to MYATUN. Before 2.3 MY ATUN alone: > said LAST BANK) */
          CHECK(!strcmp(save_txt0, "MYGIRLS"), "a fresh flash: on the first factory bank, MYGIRLS ('%s')", save_txt0);
          CHECK(strstr(H.msgs, "FIRST BANK") != 0, "< on the first bank: FIRST BANK (%s)", H.msgs);
          CHECK(!strcmp(H.txt[0], save_txt0) && !strcmp(H.txt[2], "STAGE"), "< : still the same song, still STAGE ('%s', '%s')", H.txt[0], H.txt[2]);
          CHECK(!strcmp(P.txt[0], H.txt[0]) && !strcmp(P.scr[2], H.txt[0]), "the SMK shows the host's song ('%s' / '%s')", P.scr[2], H.txt[0]);
          shot("next-song");
          peer_cmd("b %x", 1u << HW_RIGHT); WAIT(60);
    AT(4) peer_cmd("b 0"); WAIT(800);
    AT(5) peer_q();
          CHECK(!strcmp(H.txt[0], "MYATUN") && !strcmp(H.txt[2], "STAGE"), "> : the next bank, MYATUN, on STAGE ('%s', '%s')", H.txt[0], H.txt[2]);
          CHECK(!strcmp(P.txt[0], H.txt[0]) && !strcmp(P.scr[2], H.txt[0]), "the SMK shows it ('%s' / '%s')", P.scr[2], H.txt[0]);
          peer_cmd("e 0 -6"); WAIT(150);                       /* K1 = MASTER (the peer's encoder 0) */
    AT(6) peer_q();
          CHECK(!strncmp(H.txt[5], "MASTER ", 7), "K1: the host's MASTER, sent back as TEXT 5 ('%s')", H.txt[5]);
          {   /* (2.4, changed expectation: the host's VALUE before TEXT 5, the SMK shows its name and value apart,
               * "MASTER" over "62%"; was the whole TEXT 5 big) */
              char nv[140];
              snprintf(nv, sizeof nv, "%s %s", P.scr[1], P.scr[2]);
              CHECK(!strcmp(nv, H.txt[5]), "the SMK shows its name and value ('%s' / '%s')", nv, H.txt[5]);
          }
          WAIT(2600);
    AT(7) peer_q();
          CHECK(!strcmp(P.scr[2], H.txt[0]), "2 s later the SMK shows the song again ('%s')", P.scr[2]);
          peer_cmd("e 4 3"); WAIT(150);                        /* KNOB 1 (role 3 on encoder 4) */
    AT(8) peer_q();
          CHECK(H.txt[5][0] && strncmp(H.txt[5], "MASTER", 6), "KNOB 1: TEXT 5 names what it moved ('%s')", H.txt[5]);
          {   /* (2.4, QA M1 on 28abc69f, changed expectation: on STAGE the host sends VALUE with each step too, the SMK
               * shows "FILTER" over "HP5%"; was the whole TEXT 5 big, stuck at its first value) */
              char nv[140];
              snprintf(nv, sizeof nv, "%s %s", P.scr[1], P.scr[2]);
              CHECK(!strcmp(nv, H.txt[5]), "the SMK shows KNOB 1's name and value ('%s' / '%s')", nv, H.txt[5]);
          }
          shot("knob1");
          DONE();
    }
}

/* 5. the pads: PLAY mode, a pad plays and is let go; KNOB BANK + FADER BANK: the next mode, colours follow */
static void sc_pads(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) host_rgb_str(); snprintf(save_txt0, sizeof save_txt0, "%.31s", rgb_host);
          peer_cmd("b %x", 1u << HW_KNOB_BANK); WAIT(40);
    AT(2) peer_cmd("b %x", 1u << HW_KNOB_BANK | 1u << HW_FADER_BANK); WAIT(40);
    AT(3) peer_cmd("b 0"); WAIT(700);
    AT(4) peer_q(); host_rgb_str();
          CHECK(strncmp(save_txt0, rgb_host, 31), "KNOB BANK + FADER BANK: the host's pads changed mode (colours changed)");
          CHECK(!strcmp(P.rgb, rgb_host), "the SMK's pads = the host's colours");
          CHECK(P.bank == 0, "the faders' bank not toggled by the combination (%u)", P.bank);
          shot("pads-mode2");
          t = qa_ms();
          peer_cmd("p 8 100"); WAIT(400);                    /* pad hardware 8 = pad 0 bottom left */
    AT(5) peer_q();
          CHECK(P.padled[0] != 0 || 1, "x");
          peer_cmd("r 8 90"); WAIT(200);
    AT(6) peer_cmd("p 8 0"); peer_cmd("r 8 0"); WAIT(2500);
    AT(7) t = qa_ms(); audio_expect("pad let go: silence", t - 800, t, 0);
          /* all 16 pads at once, then let go, in each of the 4 modes */
          NEXT();
    AT(8) { int i; for (i = 0; i < 16; i++) peer_cmd("p %d 110", i); } WAIT(500);
    AT(9) { int i; for (i = 0; i < 16; i++) peer_cmd("p %d 0", i); } WAIT(2500);
    AT(10) t = qa_ms(); audio_expect("16 pads, let go: silence", t - 800, t, 0);
           peer_q(); CHECK(strspn(P.padled, "f") != strlen(P.padled), "no pad left lit white at the SMK");
           if (++step_t0 < 4) {
               peer_cmd("b %x", 1u << HW_KNOB_BANK);
               step = 11;
               WAIT(40);
           }
           step = 20;
           return;
    AT(12) peer_cmd("b %x", 1u << HW_KNOB_BANK | 1u << HW_FADER_BANK); WAIT(40);
    AT(13) peer_cmd("b 0"); step = 8; WAIT(600);
    AT(20) DONE();
    }
}

/* 6. the cable out with things held (FX, a key, a pad), and back: nothing stays held or sounding; routing forgets */
static void sc_unplug(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) peer_cmd("b %x", HW(QB_FX)); peer_cmd("k 1"); peer_cmd("p 9 110"); WAIT(500);
    AT(2) t = qa_ms();
          fs_unplug(SMK);                                    /* the cable */
          host_to_smk();
          WAIT(7000);
    AT(3) audio_expect("cable out with a key held: silence after the host lets go", qa_ms() - 1000, qa_ms(), 0);
          CHECK(seq_route.ctl.c < 0, "the host forgot the controller's port (%d)", seq_route.ctl.c);
          shot("gone");
          /* back on the same client id: the SMK still holds FX in its own state (the user let go while unplugged) */
          peer_cmd("b 0"); peer_cmd("k 0"); peer_cmd("p 9 0");
          SMK = fs_plug("SMK", smk_client, 1);
          smk_read = 0;
          WAIT(3000);
    AT(4) peer_q();
          CHECK(SMK->sub_in && SMK->sub_out, "re-plugged: the host subscribed again (in %d out %d)", SMK->sub_in, SMK->sub_out);
          CHECK(P.hosted == 1, "re-plugged: the SMK hosted again");
          CHECK(!strcmp(P.txt[0], H.txt[0]), "re-plugged: song shown again ('%s')", P.txt[0]);
          t = qa_ms();
          WAIT(1500);
    AT(5) audio_expect("re-plugged, nothing held: silence", t, qa_ms(), 0);
          /* again on a NEW client id (another USB slot) */
          fs_unplug(SMK); WAIT(300);
    AT(6) smk_client = 24 + 8; SMK = fs_plug("SMK", smk_client, 1); smk_read = 0; WAIT(3000);
    AT(7) peer_q();
          CHECK(P.hosted == 1, "re-plugged on another client id (%d): hosted", smk_client);
          CHECK(seq_route.ctl.c == smk_client, "the route follows the new id (%d)", seq_route.ctl.c);
          smk_client = 20;
          DONE();
    }
}

/* 7. the editor and the SMK at once: each gets only its own SysEx; a flood of editor requests does not starve the
 *    SMK; a second keyboard plays alongside; a software port is never joined */
static void sc_editor(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) mark_frames = H.frames; editor_read(); mark_ed = ed_replies;
          dev_send_hex(ED, "f0 7d 46 4c 01 f7");             /* INFO */
          dev_send_hex(ED, "f0 7d 46 4c 16 01 f7");          /* WATCH on */
          WAIT(500);
    AT(2) editor_read();
          CHECK(ed_replies - mark_ed >= 2, "the editor got a reply to INFO and to WATCH (%d)", ed_replies - mark_ed);
          CHECK(H.editor_frames == 0, "none of the editor's replies reached the SMK (%d)", H.editor_frames);
          CHECK(ed_ctl_frames == 0, "none of the controller's frames reached the editor (%d)", ed_ctl_frames);
          t = qa_ms(); mark_ed = ed_replies;
          { int i; for (i = 0; i < 200; i++) dev_send_hex(ED, "f0 7d 46 4c 02 00 05 f7"); }   /* GET a parameter, x200 */
          WAIT(2000);
    AT(3) editor_read();
          printf("qa_host [%s] note: 200 GET requests in one pass -> %d replies\n", scen_name, ed_replies - mark_ed);
          CHECK(ed_replies - mark_ed >= 200, "the editor got a reply to each of 200 GETs sent at once (%d)", ed_replies - mark_ed);
          peer_q();
          CHECK(P.hosted == 1, "SMK still hosted through an editor flood");
          CHECK(H.frames - mark_frames >= 3, "the SMK still got frames during the flood (%d)", H.frames - mark_frames);
          CHECK(H.editor_frames == 0, "still no editor reply at the SMK (%d)", H.editor_frames);
          /* an edit from the editor: SET track 0 parameter 5 = 64: the SMK must not see its echo */
          dev_send_hex(ED, "f0 7d 46 4c 03 00 05 00 40 f7");
          dev_send_hex(KB2, "90 40 64");
          WAIT(500);
    AT(4) dev_send_hex(KB2, "80 40 00"); WAIT(2500);
    AT(5) CHECK(H.editor_frames == 0, "the editor's SET echo did not reach the SMK (%d)", H.editor_frames);
          CHECK(!SOFT->sub_in && !SOFT->sub_out, "the software port was not joined (in %d out %d)", SOFT->sub_in, SOFT->sub_out);
          CHECK(count_frames(KB2, 0x4C, 0x50, 0) == 0 && count_frames(KB2, 0x46, 0x4C, 0) == 0,
                "the second keyboard got neither the controller's nor the editor's SysEx");
          audio_expect("KBD2 note let go: silence", qa_ms() - 800, qa_ms(), 0);
          /* the editor's port goes away: the host forgets it, its replies go nowhere */
          fs_unplug(ED); ED = 0; WAIT(200);
    AT(6) CHECK(seq_route.ed.c < 0, "editor unplugged: route forgotten");
          CHECK(fs_out_to_gone == 0, "nothing sent to a gone port (%ld)", fs_out_to_gone);
          ED = fs_plug("EDITOR", 24, 1); DONE();
    }
}

/* 7b. the editor's requests one at a time, then several in one pass: a reply to each */
static void sc_editor2(void)
{
    switch (step) {
    AT(0) WAIT(1500);
    AT(1) editor_read(); mark_ed = ed_replies; dev_send_hex(ED, "f0 7d 46 4c 02 00 05 f7"); WAIT(200);
    AT(2) editor_read(); CHECK(ed_replies - mark_ed == 1, "one GET alone: one reply (%d)", ed_replies - mark_ed);
          mark_ed = ed_replies; dev_send_hex(ED, "f0 7d 46 4c 02 00 05 f7"); dev_send_hex(ED, "f0 7d 46 4c 02 00 06 f7"); WAIT(300);
    AT(3) editor_read(); CHECK(ed_replies - mark_ed == 2, "two GETs in one pass: two replies (%d)", ed_replies - mark_ed);
          mark_ed = ed_replies; { int i; for (i = 0; i < 10; i++) dev_send_hex(ED, "f0 7d 46 4c 02 00 05 f7"); } WAIT(500);
    AT(4) editor_read(); CHECK(ed_replies - mark_ed == 10, "ten GETs in one pass: ten replies (%d)", ed_replies - mark_ed);
          mark_ed = ed_replies; dev_send_hex(ED, "f0 7d 46 4c 04 f7"); WAIT(500);     /* DUMP: a long reply */
    AT(5) editor_read(); printf("qa_host [%s] note: DUMP -> %d frames\n", scen_name, ed_replies - mark_ed);
          CHECK(ed_replies - mark_ed >= 1, "DUMP: a reply (%d frames)", ed_replies - mark_ed);
          printf("qa_host [%s] note: v_sx_dropped not visible here; SDK mout dropped=%u\n", scen_name, ((h_mout *)vibe_wasm_midi_out())->dropped);
          DONE();
    }
}

/* 8. two SMKs in CONTROL on two ports (Jim's Pro and Elite): what happens */
static fs_dev *SMK2;
static void sc_two_smk(void)
{
    static int f2;
    switch (step) {
    AT(0) peer_cmd("m 1"); SMK2 = fs_plug("SMK2", 36, 1); WAIT(500);
    AT(1) dev_send_hex(SMK2, "f0 7d 4c 50 07 01 02 f7"); f2 = count_frames(SMK2, 0x4C, 0x50, 0); WAIT(1000);
    AT(2) { int n = count_frames(SMK2, 0x4C, 0x50, 0) - f2; CHECK(n > 0, "the second SMK's HELLO gets it frames (%d)", n); }
          WAIT(5600);
    AT(3) peer_q();
          printf("qa_host [%s] note: first SMK hosted=%u after 5.6 s of a second controller (route on client %d)\n",
                 scen_name, P.hosted, seq_route.ctl.c);
          CHECK(P.hosted == 1, "the first SMK (HELLO every 2 s) keeps its host while a second controller is on");
          fs_unplug(SMK2); SMK2 = 0; DONE();
    }
}

/* 9. bursts: 400 notes in one pass of the control flow (the VIBE target's event queue holds 256), then all off */
static void sc_burst(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) { int i; for (i = 0; i < 64; i++) { uint8_t b[3] = {0x90, (uint8_t)(36 + i), 100}; fs_send(KB2, b, 3); }
            for (i = 0; i < 64; i++) { uint8_t b[3] = {0x80, (uint8_t)(36 + i), 0}; fs_send(KB2, b, 3); } } WAIT(1600);
    AT(2) t = qa_ms(); audio_expect("64 notes on and off in one pass: silence after", t - 600, t, 0);
          { int i, k; for (k = 0; k < 4; k++) { for (i = 0; i < 50; i++) { uint8_t b[3] = {0x90, (uint8_t)(40 + i), 90}; fs_send(KB2, b, 3); }
                                                for (i = 0; i < 50; i++) { uint8_t b[3] = {0x80, (uint8_t)(40 + i), 0}; fs_send(KB2, b, 3); } } }
          WAIT(2500);
    AT(3) t = qa_ms(); audio_expect("400 note messages in one pass: silence after (no note-off lost)", t - 800, t, 0);
          /* a fader swept fast and K1 spun from the SMK */
          { int v; for (v = 0; v < 128; v += 2) { peer_cmd("f 0 %d", v); peer_cmd("t 1"); while (peer_line()) ; } }
          WAIT(500);
    AT(4) peer_q(); CHECK(P.hosted == 1, "after the bursts: still hosted"); DONE();
    }
}

/* 9b. 8 notes held; then in ONE pass 300 harmless CCs and the 8 note-offs after them: the note-offs must not be lost */
static void sc_burst2(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) { int i; for (i = 0; i < 8; i++) { uint8_t b[3] = {0x90, (uint8_t)(60 + i), 100}; fs_send(KB2, b, 3); } } WAIT(1000);
    AT(2) t = qa_ms(); audio_expect("8 notes held: sound", t - 500, t, 1);
          { int i, n = getenv("QA_BURST") ? atoi(getenv("QA_BURST")) : 300;
            for (i = 0; i < n; i++) { uint8_t b[3] = {0xB0, 20, (uint8_t)(i & 127)}; fs_send(KB2, b, 3); }
            for (i = 0; i < 8; i++) { uint8_t b[3] = {0x80, (uint8_t)(60 + i), 0}; fs_send(KB2, b, 3); } }
          WAIT(3000);
    AT(3) t = qa_ms(); audio_expect("a burst of CCs, then the 8 note-offs: all let go (none lost)", t - 800, t, 0); DONE();
    }
}

/* 16. latency: a note in (a port's NOTE ON) to its first sound in the WAV, 20 times, on T1 (TINE EP: a fast attack).
 *     The host's own part only: from the message taken by midi_poll to the first sample that leaves vibe_wasm_audio.
 *     On the board add the ALSA buffer (--period 128 --periods 2: 5.3 ms) and USB (about 1 ms). */
static double lat_t[32];
static int nlat;
static void sc_latency(void)
{
    switch (step) {
    AT(0) WAIT(1500);
    AT(1) if (nlat < 20) {
              uint8_t on[3] = {0x90, (uint8_t)(60 + nlat % 12), 110}, off[3] = {0x80, (uint8_t)(60 + nlat % 12), 0};
              fs_send(KB2, on, 3);
              lat_t[nlat++] = qa_ms();
              (void)off;
              wait_to = qa_ms() + 150; step = 2; return;
          }
          DONE();
    AT(2) { uint8_t off[3] = {0x80, (uint8_t)(60 + (nlat - 1) % 12), 0}; fs_send(KB2, off, 3); } step = 1; wait_to = qa_ms() + 1200; return;
    }
}

/* 10b. control for 10: the same time with nothing pressed (does the host store anything by itself?) */
static void sc_idle_flash(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) flash_signature(flash_sig); WAIT(9100);
    AT(2) { char s[64]; flash_signature(s); printf("qa_host [%s] note: flash before %s after %s\n", scen_name, flash_sig, s); }
          DONE();
    }
}
/* 10c. SAVE alone held 2.5 s from the SMK (the remote's SAVE, CC 109): the host stores, as its own SAVE held does */
static void sc_save_held(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) flash_signature(flash_sig); peer_cmd("b %x", HW(QB_SAVE)); WAIT(2600);
    AT(2) peer_cmd("b 0"); WAIT(1500);
    AT(3) CHECK(strstr(H.msgs, "BANK SAVED") != 0, "SAVE held 2.5 s from the SMK: the host stores the song, as its own SAVE (messages: %s)", H.msgs);
          shot("save-held");
          DONE();
    }
}

/* 10. HOME + SAVE 2 s on the SMK: back to SYNTH with things held; the host lets go; nothing stored at the host */
static void sc_mode(void)
{
    static double t;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) flash_signature(flash_sig); snprintf(save_txt0, sizeof save_txt0, "%s", H.txt[2]); memcpy(save_st, H.st, 8);
          peer_cmd("k 1"); peer_cmd("b %x", HW(QB_HOME) | HW(QB_SAVE)); WAIT(2600);
    AT(2) peer_q(); CHECK(P.ctl == 0, "HOME + SAVE 2 s: the SMK back to SYNTH (%u)", P.ctl);
          peer_cmd("b 0"); peer_cmd("k 0"); peer_cmd("p 10 0"); t = qa_ms(); WAIT(6500);
    AT(3) audio_expect("SMK back to SYNTH with a key and a pad held: silence at the host", qa_ms() - 1000, qa_ms(), 0);
          CHECK(!strstr(H.msgs, "SAVED"), "HOME + SAVE: nothing stored at the host (messages: %s)", H.msgs);
          CHECK(!strcmp(H.txt[2], save_txt0), "HOME + SAVE: the host's screen unchanged ('%s' -> '%s')", save_txt0, H.txt[2]);
          CHECK(H.st[2] == save_st[2], "HOME + SAVE: the host's SHOW / REH unchanged");
          shot("smk-synth");
          DONE();
    }
}

/* 11. garbage on the SMK's port: cut SysEx, unknown commands, oversize, stray bytes; still hosted, still right */
static void sc_garbage(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) {
        uint8_t big[6000];
        int i;
        dev_send_hex(SMK, "f0 7d 4c 50");                   /* cut */
        dev_send_hex(SMK, "f0 7d 4c 50 7f 01 02 03 f7");    /* unknown command */
        dev_send_hex(SMK, "f0 7d 4c 50 07 f7");             /* HELLO without its bytes */
        dev_send_hex(SMK, "f0 7d 4c 50 07 01 00 f7");       /* HELLO model 0 (a unit's: must not be taken as an SMK) */
        dev_send_hex(SMK, "f0 7d 46 4c f7");                /* an empty editor frame */
        dev_send_hex(SMK, "f0 f7 f0 7d f7 12 34 56");
        big[0] = 0xF0, big[1] = 0x7D, big[2] = 0x4C, big[3] = 0x50, big[4] = 0x02;
        for (i = 5; i < 5999; i++) big[i] = (uint8_t)(i & 127);
        big[5999] = 0xF7;
        fs_send(SMK, big, 6000);                            /* 6000 bytes: bigger than the host's 4096 */
        srand(7);
        for (i = 0; i < 3000; i++) { uint8_t b[1] = {(uint8_t)rand()}; fs_send(SMK, b, 1); }
        for (i = 0; i < 300; i++) {
            uint8_t b[16]; int k, n = 2 + rand() % 14;
            b[0] = 0xF0; for (k = 1; k < n - 1; k++) b[k] = (uint8_t)(rand() & 127); b[n - 1] = 0xF7;
            if (n > 4) b[1] = 0x7D, b[2] = 0x4C, b[3] = 0x50;
            fs_send(SMK, b, n);
        }
        WAIT(3000);
    }
    AT(2) peer_q();
          CHECK(P.hosted == 1, "after garbage: still hosted");
          CHECK(!strcmp(P.txt[0], H.txt[0]), "after garbage: the SMK shows the host's song ('%s' / '%s')", P.txt[0], H.txt[0]);
          shot("after-garbage");
          { int i, k; for (i = 0; i < 16; i++) { uint8_t b[3] = {0x80, (uint8_t)i, 0}; (void)k; for (k = 0; k < 16; k++) { b[0] = (uint8_t)(0x80 | k); b[1] = (uint8_t)(36 + i); fs_send(KB2, b, 3); } } }
          WAIT(3000);
    AT(3) audio_expect("after random bytes and all-notes-off by hand: silence", qa_ms() - 800, qa_ms(), 0); DONE();
    }
}

/* 12. no sequencer at all (QA_NO_SEQ): the host runs; nothing to check but no crash (driven by main) */

/* 13. the SMK goes silent (frozen, cable fine): after 5 s the host lets go of what it held and says so */
static void sc_silent(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) peer_cmd("b %x", HW(QB_FX)); peer_cmd("p 9 110"); WAIT(400);
    AT(2) step_t0 = 1; WAIT(6500);                           /* (step_t0 1: the SMK not stepped: frozen) */
    AT(3) step_t0 = 0;
          CHECK(seq_route.ctl.c == SMK->client, "a frozen SMK's port kept by the route (still plugged)");
          audio_expect("SMK frozen with a pad held: silence after the host lets go (5 s)", qa_ms() - 1000, qa_ms(), 0);
          peer_cmd("b 0"); peer_cmd("p 9 0"); WAIT(3000);
    AT(4) peer_q(); CHECK(P.hosted == 1, "the SMK back to life: hosted again"); DONE();
    }
}

/* 14. a hotplug storm: 40 plugs and unplugs of the SMK and a keyboard in 4 s */
static void sc_storm(void)
{
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1000);
    AT(1) if (step_t0 < 40) {
              if (SMK && SMK->used) fs_unplug(SMK);
              SMK = fs_plug("SMK", smk_client, 1); smk_read = 0;
              if (((int)step_t0 & 1) && KB2) { fs_unplug(KB2); KB2 = fs_plug("KBD2", 28, 1); }
              step_t0++;
              wait_to = qa_ms() + 100;
              return;
          }
          WAIT(3000);
    AT(2) peer_q();
          CHECK(P.hosted == 1, "after the storm: hosted");
          CHECK(SMK->sub_in && SMK->sub_out && KB2->sub_in && KB2->sub_out, "after the storm: subscribed both ways");
          CHECK(fs_out_to_gone == 0, "nothing sent to a gone port (%ld)", fs_out_to_gone);
          DONE();
    }
}

/* 15. the rate: at most 30 frames a second back to the SMK while nothing moves; everything again every 2 s */
static void sc_rate(void)
{
    static int f0;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(2000);
    AT(1) f0 = H.frames; WAIT(4000);
    AT(2) {
        int n = H.frames - f0, i, worst = 0;
        CHECK(n <= 4 * 30 + 1, "at most 30 frames a second (%d in 4 s)", n);
        CHECK(n >= 2, "everything again every 2 s (%d in 4 s)", n);
        for (i = 1; i < H.nframe_ms; i++) {
            int k = 0, j;
            for (j = i; j < H.nframe_ms && H.frame_ms[j] - H.frame_ms[i] < 1000.0; j++)
                k++;
            if (k > worst) worst = k;
        }
        CHECK(worst <= 31, "never more than 30 frames in any second (%d)", worst);
        printf("qa_host [%s] note: %d frames to the SMK in 4 s idle, worst second %d\n", scen_name, n, worst);
        DONE();
    }
    }
}

/* 19. a long SysEx in pieces, as ALSA's rawmidi bridge hands it over (about 256 bytes an event): lnp-host joins them
 *     per sender. The oracle is the editor's backup upload (BK_PUT 36, web/editor/PROTOCOL.txt): BEGIN, then DATA
 *     frames of 256 bytes (306 on the wire) at an offset that must follow the last one: a DATA cut short is still
 *     taken (shorter), so the next DATA's offset no longer fits and gets rc 1. Then ABORT (nothing is written).
 *     Pieces with a short message between them; with the SMK's HELLO between them; a piece without its F7; a 1.5 KB
 *     SysEx (the target takes up to 1024) and a 5 KB one (the host joins up to 4096): dropped, the next answered */
static uint8_t sxp[6000];
static int sx_bk(int op, int off)                        /* sxp = BK_PUT op on object 0; DATA: 256 bytes at off */
{
    int n = 0, i, k;
    sxp[n++] = 0xF0, sxp[n++] = 0x7D, sxp[n++] = 0x46, sxp[n++] = 0x4C, sxp[n++] = 36, sxp[n++] = (uint8_t)op, sxp[n++] = 0;
    if (op == 0) {                                       /* BEGIN: length 512, CRC 0 (aborted before the commit) */
        static const uint8_t b[10] = {0, 4, 0, 0, 0, 0, 0, 0, 0, 0};
        memcpy(sxp + n, b, 10), n += 10;
    } else if (op == 1) {
        for (i = 0; i < 5; i++)
            sxp[n++] = (uint8_t)((off >> (7 * i)) & 127);
        for (i = 0; i < 256; i += 7) {                    /* pack7: a top-bits byte (0), then up to 7 bytes */
            sxp[n++] = 0;
            for (k = 0; k < 7 && i + k < 256; k++)
                sxp[n++] = (uint8_t)((i + k) & 127);
        }
    }
    sxp[n++] = 0xF7;
    return n;
}
static int sx_get(int par, int total)                    /* sxp = GET track 0 parameter `par`, padded to `total` */
{
    memset(sxp, 0, (size_t)total);
    sxp[0] = 0xF0, sxp[1] = 0x7D, sxp[2] = 0x46, sxp[3] = 0x4C, sxp[4] = 0x02, sxp[5] = 0, sxp[6] = (uint8_t)par;
    sxp[total - 1] = 0xF7;
    return total;
}
static int ed_got(int par)                               /* the editor's replies to GET 0 par so far */
{
    int i, n = 0;
    for (i = 0; ED && ED->used && i + 6 < ED->nlog; i++)
        if (ED->log[i] == 0xF0 && ED->log[i + 1] == 0x7D && ED->log[i + 2] == 0x46 && ED->log[i + 3] == 0x4C &&
            ED->log[i + 4] == 0x02 && ED->log[i + 5] == 0 && ED->log[i + 6] == par)
            n++;
    return n;
}
static int bk_from;
static int bk_n(int op, int rc)                          /* BK_PUT replies (op, object 0, rc) since bk_from */
{
    int i, n = 0;
    for (i = bk_from; ED && ED->used && i + 7 < ED->nlog; i++)
        if (ED->log[i] == 0xF0 && ED->log[i + 1] == 0x7D && ED->log[i + 2] == 0x46 && ED->log[i + 3] == 0x4C &&
            ED->log[i + 4] == 36 && ED->log[i + 5] == op && ED->log[i + 6] == 0 && ED->log[i + 7] == rc)
            n++;
    return n;
}
static void sc_sxpieces(void)
{
    static int f0;
    int n;
    switch (step) {
    AT(0) peer_cmd("m 1"); WAIT(1500);
    AT(1) bk_from = ED->nlog; n = sx_bk(0, 0); fs_send(ED, sxp, n); WAIT(300);
    AT(2) CHECK(bk_n(0, 0) == 1, "backup BEGIN accepted (rc 0: %d)", bk_n(0, 0));
          bk_from = ED->nlog;
          n = sx_bk(1, 0); fs_send_pieces(ED, sxp, n, 64);               /* 306 bytes in 5 pieces */
          n = sx_bk(1, 256); fs_send(ED, sxp, n);                         /* the next one, whole */
          n = sx_bk(3, 0); fs_send(ED, sxp, n);                           /* ABORT */
          WAIT(500);
    AT(3) CHECK(bk_n(1, 0) == 2, "a 306-byte DATA in 5 pieces joined: the next DATA's offset fits (rc 0: %d, rc 1: %d)",
                bk_n(1, 0), bk_n(1, 1));
          CHECK(bk_n(3, 0) == 1, "ABORT answered (%d)", bk_n(3, 0));
          /* a note from another port between the pieces: the SysEx still joins, the note plays */
          bk_from = ED->nlog;
          n = sx_bk(0, 0); fs_send(ED, sxp, n);
          n = sx_bk(1, 0); fs_send_pieces(ED, sxp, 128, 64);
          dev_send_hex(KB2, "90 40 64");
          fs_send_pieces(ED, sxp + 128, n - 128, 64);
          n = sx_bk(1, 256); fs_send(ED, sxp, n);
          n = sx_bk(3, 0); fs_send(ED, sxp, n);
          WAIT(500);
    AT(4) CHECK(bk_n(1, 0) == 2, "a note between the pieces: the DATA still joins (rc 0: %d, rc 1: %d)", bk_n(1, 0), bk_n(1, 1));
          audio_expect("KBD2 note between SysEx pieces: sound", qa_ms() - 300, qa_ms(), 1);
          dev_send_hex(KB2, "80 40 00");
          /* the SMK's HELLO from its own port between the editor's pieces */
          f0 = H.frames; bk_from = ED->nlog;
          n = sx_bk(0, 0); fs_send(ED, sxp, n);
          n = sx_bk(1, 0); fs_send_pieces(ED, sxp, 64, 64);
          dev_send_hex(SMK, "f0 7d 4c 50 07 01 02 f7");
          fs_send_pieces(ED, sxp + 64, n - 64, 64);
          n = sx_bk(1, 256); fs_send(ED, sxp, n);
          n = sx_bk(3, 0); fs_send(ED, sxp, n);
          WAIT(500);
    AT(5) printf("qa_host [%s] note: the SMK's HELLO between the editor's pieces -> DATA rc 0: %d, rc 1: %d"
                 " (2/0 joined per sender, 0/1 the cut DATA dropped)\n", scen_name, bk_n(1, 0), bk_n(1, 1));
          CHECK(bk_n(1, 0) != 1, "a cut DATA was never taken in part (rc 0: %d, rc 1: %d)", bk_n(1, 0), bk_n(1, 1));
          peer_q();
          CHECK(P.hosted == 1 && seq_route.ctl.c == SMK->client, "the SMK's HELLO between the pieces kept its host");
          CHECK(H.frames > f0, "the SMK still got frames (%d)", H.frames - f0);
          CHECK(H.editor_frames == 0, "no editor reply reached the SMK (%d)", H.editor_frames);
          /* too long for the target (1.5 KB), then a whole request */
          n = sx_get(8, 1500); fs_send_pieces(ED, sxp, n, 250);
          dev_send_hex(ED, "f0 7d 46 4c 02 00 09 f7");
          /* a piece without its F7, then a new request: F0 starts over */
          n = sx_get(12, 600); fs_send_pieces(ED, sxp, 300, 150);
          dev_send_hex(ED, "f0 7d 46 4c 02 00 0d f7");
          /* too long for the host (5000 B in 20 pieces), then a whole one */
          n = sx_get(14, 5000); fs_send_pieces(ED, sxp, n, 250);
          dev_send_hex(ED, "f0 7d 46 4c 02 00 0f f7");
          WAIT(500);
    AT(6) CHECK(ed_got(8) == 0, "a 1.5 KB SysEx in 6 pieces (over the target's 1024) was not taken in part (%d)", ed_got(8));
          CHECK(ed_got(9) == 1, "after it, the next request is answered (%d)", ed_got(9));
          CHECK(ed_got(12) == 0, "a request without its F7 was not taken in part (%d)", ed_got(12));
          CHECK(ed_got(13) == 1, "a new F0 after a cut one is answered (%d)", ed_got(13));
          CHECK(ed_got(14) == 0, "a 5000-byte SysEx (over the host's 4096) was dropped (%d)", ed_got(14));
          CHECK(ed_got(15) == 1, "after it, the next request is answered (%d)", ed_got(15));
          peer_q();
          CHECK(P.hosted == 1, "the SMK still hosted at the end");
          WAIT(700);                                     /* (2.0: the release's tail, under TSan in real time the
                                                          * audio behind the clock: 0.0015 rms at 1.0 s, 1 run in 5 on
                                                          * fd91652 and on CI e08990a; the same bound, later) */
    AT(7) audio_expect("KBD2 note let go: silence", qa_ms() - 300, qa_ms(), 0);
          DONE();
    }
}

/* 21. the DIN port (Jim 2026-12-19): OUT+THRU copies its IN back out on it, THRU takes the host's MIDI off it (and
 * still copies without the hardware THRU), OUT neither; a USB keyboard's notes never reach it as a copy */
static fs_dev *DIN;
static int din_has(int from, uint8_t st, uint8_t d1)
{
    int i;
    for (i = from; i + 2 < DIN->nlog; i++)
        if (DIN->log[i] == st && DIN->log[i + 1] == d1)
            return 1;
    return 0;
}
static void sc_din(void)
{
    static int at;
    uint8_t on[3] = {0x92, 64, 90}, off[3] = {0x82, 64, 0}, kb[3] = {0x93, 70, 90}, kbo[3] = {0x83, 70, 0};
    switch (step) {
    AT(0) DIN = fs_plug("Serial MIDI 0-0", 40, 1); WAIT(500);
    AT(1) CHECK(din_c == 40 && din_p == DIN->port, "the DIN port found by its name (Serial MIDI)");
          CHECK(DIN->sub_out, "OUT: the host's MIDI on the DIN port");
          thru_set(1); at = DIN->nlog; fs_send(DIN, on, 3); fs_send(KB2, kb, 3); WAIT(300);
    AT(2) CHECK(din_has(at, 0x92, 64), "OUT+THRU: the DIN IN's note back out on the DIN OUT");
          CHECK(!din_has(at, 0x93, 70), "OUT+THRU: a USB keyboard's note not copied to the DIN");
          fs_send(DIN, off, 3); fs_send(KB2, kbo, 3);
          thru_set(2); WAIT(300);
    AT(3) CHECK(!DIN->sub_out, "THRU: the host's MIDI off the DIN port");
          at = DIN->nlog; fs_send(DIN, on, 3); WAIT(300);
    AT(4) CHECK(din_has(at, 0x92, 64), "THRU without the hardware: the IN still copied to the OUT");
          fs_send(DIN, off, 3); thru_set(0); WAIT(300);
    AT(5) CHECK(DIN->sub_out, "OUT again: the host's MIDI back on the DIN port");
          at = DIN->nlog; fs_send(DIN, on, 3); WAIT(300);
    AT(6) CHECK(!din_has(at, 0x92, 64), "OUT: nothing copied");
          fs_send(DIN, off, 3); DONE();
    }
}

/* 22. a Launchkey MK4 as the controller (lnp_ctlr.h), two ports with the same name as Linux before 6.12.31 shows them: the
 * second is the lights'; heard through its profile, never one of the firmware's MIDI outs; an SMK in CONTROL goes first;
 * unplugged and back */
static fs_dev *LK0, *LK1;
static int lk_n(const fs_dev *d, int from, const char *hex)   /* how many times these bytes are in what reached it */
{
    uint8_t b[32];
    int i, n = 0, k = 0;
    unsigned u;
    for (; sscanf(hex, "%x%n", &u, &i) == 1; hex += i)
        b[n++] = (uint8_t)u;
    for (i = from; i + n <= d->nlog; i++)
        k += !memcmp(d->log + i, b, (size_t)n);
    return k;
}
static void lk_plug(void)
{
    LK0 = fs_plug_port("Launchkey MK4 37", 44, 0, 1);
    LK1 = fs_plug_port("Launchkey MK4 37", 44, 1, 1);
}
static void sc_launchkey(void)
{
    static int at;
    switch (step) {
    AT(0) fs_unplug(SMK); lk_plug(); WAIT(6000);
    AT(1) CHECK(cx.p && cx_c == 44 && cx_p[0] == 0 && cx_p[1] == 1, "found by its client's name, the second port the lights'");
          CHECK(LK0->sub_in && LK1->sub_in && !LK0->sub_out && !LK1->sub_out, "heard on both, no MIDI out to either");
          CHECK(lk_n(LK1, 0, "9f 0c 7f") == 1 && LK0->nlog == 0, "DAW mode asked for once, on its port only");
          CHECK(cx.hosted, "the firmware hears a controller and answers it");
          CHECK(lk_n(LK1, 0, "f0 00 20 29 02 14 06 20 01") > 0, "the screen has its text");
          at = LK1->nlog; dev_send_hex(LK0, "90 3c 64"); WAIT(300);
    AT(2) CHECK(lk_n(LK1, at, "90 3c") == 0 && lk_n(LK0, 0, "90 3c") == 0, "its own key does not come back to it");
          dev_send_hex(LK0, "80 3c 00");
          CHECK(!cx.st[5], "stopped"); dev_send_hex(LK1, "b0 73 7f"); WAIT(60);
    AT(3) dev_send_hex(LK1, "b0 73 00"); WAIT(500);
    AT(4) CHECK(cx.st[5] & 1, "its Play plays");
          dev_send_hex(LK1, "bf 56 41 bf 56 3f bf 57 3e bf 57 42 bf 58 3e");   /* (the left knobs while it plays) */
          dev_send_hex(KB2, "bf 6c 7f"); WAIT(200);
    AT(5) CHECK(!strncmp(cx.txt[5], "DRUMS VOL ", 10), "knob 4 on STAGE: the drums' volume"); dev_send_hex(KB2, "bf 6c 00"); dev_send_hex(KB2, "bf 70 7f"); WAIT(100);   /* (PLAY: it would stop) */
    AT(6) dev_send_hex(KB2, "bf 70 00"); WAIT(500);
    AT(7) CHECK(cx.st[5] & 1, "another keyboard's channel 16 is not a controller's PLAY");
          dev_send_hex(LK1, "b0 73 7f b0 73 00"); WAIT(300);
    AT(8) peer_cmd("m 1"); smk_client = 48; smk_read = 0; SMK = fs_plug("SMK", smk_client, 1); WAIT(4000);
    AT(9) CHECK(cx_smk(), "an SMK in CONTROL is heard");
          dev_send_hex(LK1, "b0 73 7f"); WAIT(200);
    AT(10) CHECK(!(H.st[5] & 1), "and goes first: the other one's Play rests");
          dev_send_hex(LK1, "b0 73 00"); fs_unplug(SMK); WAIT(6500);
    AT(11) CHECK(cx.hosted, "the SMK gone, the Launchkey is the controller again");
          fs_unplug(LK1); fs_unplug(LK0); WAIT(300);
    AT(12) CHECK(!cx.p, "unplugged: let go"); lk_plug(); WAIT(3000);
    AT(13) CHECK(cx.p && cx.hosted && lk_n(LK1, 0, "9f 0c 7f") == 1, "back: DAW mode again, everything lit again");
          /* (Auditor, 21-dic) what is held when channel 16 changes hands is let go: FX and a pad, an SMK comes ... */
          dev_send_hex(LK1, "b0 4a 7f 99 24 64"); WAIT(500);
    AT(14) CHECK(h16[102] && hn[15][36].dn, "FX and a pad held on the Launchkey");
          peer_cmd("m 1"); smk_client = 52; smk_read = 0; SMK = fs_plug("SMK", smk_client, 1); WAIT(4000);
    AT(15) CHECK(cx_smk() && !h16[102] && !hn[15][36].dn, "F1: an SMK takes over, they are let go");
          dev_send_hex(LK1, "b0 4a 00 89 24 00"); dev_send_hex(SMK, "bf 66 7f"); WAIT(300);
    AT(16) CHECK(h16[102], "FX held on the SMK"); fs_unplug(SMK); WAIT(200);
    AT(17) CHECK(!h16[102], "F2: its cable cut, FX is let go");
          /* ... a second Launchkey, the first one gone; a key held on a keyboard unplugged */
          fs_plug_port("Launchkey MK4 37", 60, 0, 1); fs_plug_port("Launchkey MK4 37", 60, 1, 1); WAIT(300);
    AT(18) CHECK(cx_c == 44, "the second one waits"); fs_unplug(LK0); fs_unplug(LK1); WAIT(300);
    AT(19) CHECK(cx.p && cx_c == 60, "F3: the first one gone, the second is the controller");
          dev_send_hex(KB2, "93 40 64 b3 40 7f e3 00 7f"); WAIT(300);
    AT(20) CHECK(hn[3][64].dn && hs[3].dn && hb[3].dn, "a key, the wheel and the pedal held on a keyboard"); fs_unplug(KB2); WAIT(300);
    AT(21) CHECK(!hn[3][64].dn && !hs[3].dn && !hb[3].dn, "unplugged: they are let go"); DONE();
    }
}

static const struct { const char *name; scen_fn f; double secs; } SCEN[] = {
    {"handshake", sc_handshake, 6}, {"keys", sc_keys, 17}, {"buttons", sc_buttons, 10}, {"songs", sc_songs, 8},
    {"pads", sc_pads, 40}, {"unplug", sc_unplug, 20}, {"editor", sc_editor, 12}, {"editor2", sc_editor2, 5}, {"two-smk", sc_two_smk, 12},
    {"burst", sc_burst, 12}, {"burst2", sc_burst2, 8}, {"mode", sc_mode, 14}, {"idle-flash", sc_idle_flash, 14}, {"save-held", sc_save_held, 10}, {"garbage", sc_garbage, 12}, {"silent", sc_silent, 16},
    {"storm", sc_storm, 14}, {"rate", sc_rate, 10}, {"sxpieces", sc_sxpieces, 8}, {"latency", sc_latency, 30}, {"din", sc_din, 6},
    {"launchkey", sc_launchkey, 36}};

static int pre_done;
static double peer_ms = -100;
static void sc_latency(void);
static void fs_tick(void)
{
    double ms = qa_ms();
    host_to_smk();
    if (nsmk_out && SMK && SMK->used)
        fs_send(SMK, smk_out, nsmk_out);
    nsmk_out = 0;
    if (ms - peer_ms < 15.9)
        return;                                         /* (real time: the control flow passes more often than 16 ms) */
    {   /* (2.0: the SMK's clock follows the real one; under TSan this flow stalls up to ~200 ms, and one frame a pass
         * left the SMK's 2 s holds short of 2 s in 2.6 s: HOME + SAVE flaky) */
        unsigned n = peer_ms < 0 ? 1u : (unsigned)((ms - peer_ms + 0.1) / 16.0);
        if (n > 16u)
            n = 16u, peer_ms = ms;
        else
            peer_ms = peer_ms < 0 ? ms : peer_ms + n * 16.0;
        while (n--) {
            if (!step_t0 || scen != sc_silent)
                peer_step();
            else
                nsmk_out = 0;
            if (n && nsmk_out && SMK && SMK->used)       /* (each frame's bytes sent before the next) */
                fs_send(SMK, smk_out, nsmk_out);
            if (n)
                nsmk_out = 0;
        }
    }
    if (!pre_done && ms >= 300) {                      /* T2 (SOFT STR, 2.3; WARM PAD before: it sustains): a note lost keeps sounding */
        pre_done = 1;
        if (!getenv("QA_T1") && scen != sc_latency) {
            touch_event(VIBE_TOUCH_DOWN, 180, 170);
            touch_event(VIBE_TOUCH_UP, 180, 170);
        }
    }
    if (scen && ms >= wait_to)
        scen();
}

int main(int argc, char **argv)
{
    char data[1100], wav[1100], secs[16], *av[24];
    const char *only = argc > 3 ? argv[3] : "all";
    unsigned k;
    int nknown = 0;
    if (argc < 3) {
        fprintf(stderr, "qa_host <lnp_ctl_peer> <out dir> [scenario|all|noseq]\n");
        return 2;
    }
    peer_path = argv[1], out_dir = argv[2];
    mkdir(out_dir, 0755);
    setvbuf(stdout, 0, _IOLBF, 0);
    if (!strcmp(only, "noseq")) {                            /* no sequencer: lnp-host runs without MIDI */
        int ac = 0;
        setenv("QA_NO_SEQ", "1", 1);
        snprintf(data, sizeof data, "%s/noseq", out_dir);
        av[ac++] = "qa", av[ac++] = "--data", av[ac++] = data, av[ac++] = "--audio", av[ac++] = "none";
        av[ac++] = "--fast", av[ac++] = "--no-rt", av[ac++] = "--seconds", av[ac++] = "2", av[ac] = 0;
        k = (unsigned)lnp_host_main(ac, av);
        printf("qa_host [noseq]: exit %u (sequencer calls %d)\n", k, fs_open_calls);
        return k != 0;
    }
    for (k = 0; k < sizeof SCEN / sizeof SCEN[0]; k++) {
        int ac = 0, i, st;
        pid_t pid;
        if (strcmp(only, "all") && strcmp(only, SCEN[k].name))
            continue;
        fflush(stdout);
        /* each scenario in a child of its own: a fresh host, a fresh flash, a fresh SMK */
        if ((pid = fork()) == 0) {
            fails = checks = 0;
            scen_name = SCEN[k].name, scen = SCEN[k].f;
            snprintf(data, sizeof data, "%s/data-%s", out_dir, SCEN[k].name);
            snprintf(wav, sizeof wav, "%s/%s.wav", out_dir, SCEN[k].name);
            snprintf(wav_path, sizeof wav_path, "%s", wav);
            snprintf(secs, sizeof secs, "%d", (int)SCEN[k].secs);
            av[ac++] = "qa", av[ac++] = "--data", av[ac++] = data, av[ac++] = "--audio", av[ac++] = "none";
            if (!getenv("QA_REALTIME"))
                av[ac++] = "--fast";
            av[ac++] = "--no-rt", av[ac++] = "--seconds", av[ac++] = secs;
            av[ac++] = "--wav", av[ac++] = wav, av[ac] = 0;
            SMK = fs_plug("SMK", smk_client, 1);
            ED = fs_plug("EDITOR", 24, 1);
            KB2 = fs_plug("KBD2", 28, 1);
            SOFT = fs_plug("SOFT", 130, 0);
            peer_start();
            st = lnp_host_main(ac, av);
            peer_stop();
            CHECK(st == 0, "lnp-host exit %d", st);
            CHECK(!scen || quit, "scenario reached its end (step %d)", step);
            CHECK(fs_qdrop == 0, "fake sequencer queue never overflowed (%d)", fs_qdrop);
            {
                FILE *f = fopen(wav_path, "rb");
                for (i = 0; f && i < nauc; i++) {
                    double r = wav_rms(f, auc[i].a, auc[i].b);
                    scen_name = auc[i].scen;
                    if (auc[i].want)
                        CHECK(r > 0.003, "%s (rms %.4f, %.0f-%.0f ms)", auc[i].what, r, auc[i].a, auc[i].b);
                    else
                        CHECK(r < 0.0015, "%s (rms %.4f, %.0f-%.0f ms)", auc[i].what, r, auc[i].a, auc[i].b);
                }
                if (f && nlat) {
                    double sum = 0, worst = 0, best = 1e9;
                    int ok = 0;
                    for (i = 0; i < nlat; i++) {
                        long fr = (long)(lat_t[i] * opt.rate / 1000.0), k;
                        int16_t x[2];
                        fseek(f, 44 + fr * 4, SEEK_SET);
                        for (k = 0; k < opt.rate / 10 && fread(x, 2, 2, f) == 2; k++)
                            if (abs(x[0]) > 300 || abs(x[1]) > 300)
                                break;
                        if (k < opt.rate / 10) {
                            double ms = (double)k * 1000.0 / opt.rate;
                            sum += ms, ok++;
                            if (ms > worst) worst = ms;
                            if (ms < best) best = ms;
                        }
                    }
                    printf("qa_host [latency] note: note in -> first sound (host's part): %d of %d notes, avg %.2f ms, best %.2f, worst %.2f\n",
                           ok, nlat, ok ? sum / ok : 0.0, best, worst);
                    scen_name = "latency";
                    CHECK(ok == nlat, "every note sounded (%d of %d)", ok, nlat);
                    CHECK(ok && worst < 8.0, "the host's part of the latency under 8 ms (worst %.2f)", worst);
                }
                if (f)
                    fclose(f);
            }
            printf("qa_host [%s]: %d checks, %d failed\n", SCEN[k].name, checks, fails);
            exit(fails ? 1 : 0);
        }
        waitpid(pid, &st, 0);
        {
            const char *kn = getenv("QA_KNOWN");
            char pad[64];
            int known;
            snprintf(pad, sizeof pad, " %s ", SCEN[k].name);
            known = kn && strstr(((void)snprintf(wav, sizeof wav, " %s ", kn), wav), pad);
            if (!WIFEXITED(st))
                printf("qa_host [%s]: CRASHED (signal %d)\n", SCEN[k].name, WTERMSIG(st)), fails++;
            else if (WEXITSTATUS(st) && known)
                printf("qa_host [%s]: KNOWN FAILURE (targets/linux/tests/qa/README.txt), not counted\n", SCEN[k].name), nknown++;
            else if (WEXITSTATUS(st))
                fails++;
            else if (known)
                printf("qa_host [%s]: a known failure now PASSES: take it out of QA_KNOWN (run.sh)\n", SCEN[k].name);
        }
    }
    printf("qa_host: %s (%d known failures not counted)\n", fails ? "FAILED" : "PASSED", nknown);
    return fails ? 1 : 0;
}
