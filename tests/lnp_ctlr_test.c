/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_ctlr_test.c: targets/linux/lnp_ctlr.h, a controller of another make as the SMK-37's contract, and its profiles */
#include <stdio.h>
#include <string.h>
#include "../targets/linux/lnp_ctlr.h"

static int fails;
static void check(int ok, int line, const char *what)
{
    if (!ok)
        printf("FAIL lnp_ctlr_test.c:%d %s\n", line, what), fails++;
}
#define CHECK(c) check((c) ? 1 : 0, __LINE__, #c)

static char fw[8192], dv[65536];                          /* what each side was sent, in hex: " bf 66 7f|" */
static void put(char *o, size_t max, const uint8_t *b, int n)
{
    size_t l = strlen(o);
    int i;
    for (i = 0; i < n && l + 8 < max; i++)
        l += (size_t)snprintf(o + l, max - l, " %02x", b[i]);
    snprintf(o + l, max - l, "|");
}
static void to_fw(void *u, const uint8_t *b, int n)
{
    (void)u;
    if (!(n == 8 && b[0] == 0xF0 && b[4] == 7))           /* (the HELLOs: counted apart) */
        put(fw, sizeof fw, b, n);
    else
        ++*(int *)u;
}
static void to_dev(void *u, int role, const uint8_t *b, int n)
{
    (void)u;
    CHECK(role == CTLR_CTL);                              /* nothing is ever sent to the keys' port */
    put(dv, sizeof dv, b, n);
}
static ctlr c;
static int hellos;
static uint32_t T;
static void in(int role, int a, int b, int d) { uint8_t m[3] = { (uint8_t)a, (uint8_t)b, (uint8_t)d }; ctlr_dev_in(&c, role, m, 3); }
static void run(uint32_t ms) { for (uint32_t e = T + ms; T < e; ) T += 15, ctlr_tick(&c, T); }
static void frame(int cmd, const void *d, int n)
{
    uint8_t f[64] = { 0xF0, 0x7D, 0x4C, 0x50, (uint8_t)cmd };
    memcpy(f + 5, d, (size_t)n), f[5 + n] = 0xF7;
    CHECK(ctlr_fw_in(&c, f, n + 6) == 1);
}
static void text(int f, const char *s) { char b[24]; b[0] = (char)f; strcpy(b + 1, s); frame(5, b, (int)strlen(s) + 1); }
static void start(const char *id, int opt)
{
    fw[0] = dv[0] = 0, hellos = 0;
    c.fw = to_fw, c.dev = to_dev, c.u = &hellos, c.opt = opt;
    ctlr_open(&c, ctlr_by_id(id), T);
}
static void fw_is(const char *s, int line)                /* what the firmware was sent since the last one */
{
    if (strcmp(fw, s))
        printf("FAIL lnp_ctlr_test.c:%d wanted '%s'\n  got '%s'\n", line, s, fw), fails++;
    fw[0] = 0;
}
#define FW(s) fw_is(s, __LINE__)
#define HAS(s) (strstr(dv, s) != 0)

int main(void)
{
    uint8_t lvl[15] = { 0 }, rgb[48] = { 0 }, st[8] = { 0, 120, 0, 0, 0, 0, 0, 0 };
    char l[3][21];
    int i, n;

    /* which device is which */
    CHECK(ctlr_find("Launchkey MK4 37") == ctlr_by_id("launchkey-mk4"));
    CHECK(ctlr_find("Launchkey Mini MK4 37") == ctlr_by_id("launchkey-mini-mk4"));
    CHECK(!ctlr_find("Launchkey MK3 37") && !ctlr_find("M-VAVE SMK-37") && !ctlr_find("") && !ctlr_by_id("x"));

    /* the SMK-37: the contract is its own language, nothing is touched */
    start("smk37", 0);
    in(CTLR_KEYS, 0xBF, 102, 127), in(CTLR_CTL, 0x90, 60, 100), run(5000);
    { uint8_t f[] = { 0xF0, 0x7D, 0x4C, 0x50, 0x04, 0, 0xF7 }; CHECK(ctlr_fw_in(&c, f, sizeof f) == 0); }
    CHECK(!fw[0] && !dv[0] && !hellos);
    ctlr_close(&c, 0);

    /* every table: no button of the contract missing (the octave is the keyboard's own), 16 pads, 8 knobs, a light each */
    for (i = 1; i < CTLR_NPROF; i++) {
        const ctlr_profile *p = ctlr_profiles[i];
        uint32_t b = 0, pd = 0, led = 0;
        int kn = 0, k;
        CHECK(p->nin <= 256);
        for (k = 0; k < p->nin; k++) {
            b |= p->in[k].kind == CI_BTN ? 1u << p->in[k].arg : 0;
            pd |= p->in[k].kind == CI_PAD ? 1u << p->in[k].arg : 0;
            kn += p->in[k].kind == CI_REL64;
        }
        for (k = 0; k < p->nmap; k++) {                   /* (a map instead: ARPSEL and ENVLFO are two each; GLO is on the screen) */
            int f = p->map[k].reh, y;
            uint32_t m = f == CF_ARPSEL ? 1u << CB_ARP | 1u << CB_SEL : f == CF_ENVLFO ? 1u << CB_ENV | 1u << CB_LFO
                         : f && f <= CF_OCTUP ? 1u << (f - 1) : 0;
            b |= m | (p->map[k].edit == CF_GLOBAL ? 1u << CB_GLO : 0), led |= m | (p->map[k].edit == CF_GLOBAL ? 1u << CB_GLO : 0);
            for (y = 0; y < k; y++) CHECK(p->map[y].num != p->map[k].num);
        }
        for (k = 0; k < p->nled; k++)
            led |= p->led[k].lvl < CB_N ? 1u << p->led[k].lvl : 0;
        CHECK((b & 0xFFFu) == 0xFFFu && pd == 0xFFFFu && kn == 8 && led == 0xFFFu);
    }

    /* the 37: opened in DAW mode, knobs relative, its Arp and Scale off; HELLO every 2 s */
    start("launchkey-mk4", 0);
    CHECK(!strncmp(dv, " 9f 0c 7f|", 10) && HAS(" b6 45 7f|") && HAS(" b6 49 00|") && HAS(" b6 4a 00|") && HAS(" b6 6c 02|"));
    CHECK(HAS(" f0 00 20 29 02 14 04 20 02 f7|"));
    run(6000);
    CHECK(hellos == 3 || hellos == 4);
    CHECK(HAS(" 4c 49 56 45 6e 50 45 52 46 f7|"));       /* "LIVEnPERF" till the firmware speaks */
    FW("");

    /* the keys, the wheels: channel 1, whatever the device's */
    in(CTLR_KEYS, 0x92, 60, 100), in(CTLR_KEYS, 0x82, 60, 0), in(CTLR_KEYS, 0xE2, 0, 64), in(CTLR_KEYS, 0xB2, 1, 9);
    FW(" 90 3c 64| 80 3c 00| e0 00 40| b0 01 09|");
    /* the pedal: the next bank's as the SMK's (one press, whatever it says on the way), or the sustain; let go as pressed */
    in(CTLR_KEYS, 0xB2, 64, 0), in(CTLR_KEYS, 0xB2, 64, 80), in(CTLR_KEYS, 0xB2, 64, 127), in(CTLR_KEYS, 0xB2, 64, 0);
    FW(" bf 17 7f| bf 17 00|");
    in(CTLR_KEYS, 0xB2, 64, 127), c.ped = 1, in(CTLR_KEYS, 0xB2, 64, 0), in(CTLR_KEYS, 0xB2, 64, 40), in(CTLR_KEYS, 0xB2, 64, 0);
    FW(" bf 17 7f| bf 17 00| b0 40 28| b0 40 00|");
    in(CTLR_KEYS, 0xB2, 64, 127), c.ped = 0, in(CTLR_KEYS, 0xB2, 64, 0);
    FW(" b0 40 7f| b0 40 00|");
    { uint8_t clk = 0xF8, sx[] = { 0xF0, 0x7E, 0xF7 }, at[2] = { 0xD0, 33 };
      ctlr_dev_in(&c, 0, &clk, 1), ctlr_dev_in(&c, 1, sx, 3), ctlr_dev_in(&c, 0, at, 2); }
    FW(" d0 21|");

    /* the buttons, the pads (Drum mode, channel 10) with pressure, the knobs */
    in(1, 0xB0, 0x73, 127), in(1, 0xB0, 0x73, 0), in(1, 0xB0, 0x4A, 127), in(1, 0xB0, 0x4A, 0);
    FW(" bf 70 7f| bf 70 00| bf 6c 7f| bf 6c 00|");
    in(1, 0xB0, 0x4A, 0);                                 /* a release alone: nothing */
    in(1, 0xAF, 36, 50), in(1, 0x99, 36, 80), in(1, 0xA9, 36, 50), in(1, 0x89, 36, 0), in(1, 0x99, 51, 1), in(1, 0x99, 51, 0);
    FW(" 9f 24 50| af 24 32| 8f 24 00| 9f 33 01| 8f 33 00|");
    in(1, 0xBF, 0x55, 65), in(1, 0xBF, 0x55, 61), in(1, 0xBF, 0x56, 67), in(1, 0xBF, 0x59, 63), in(1, 0xBF, 0x5C, 0), in(1, 0xBF, 0x5C, 64);
    FW(" bf 59 01| bf 59 7d| bf 5d 03| bf 74 7f| bf 77 41|");
    in(1, 0xB0, 0x67, 127), in(1, 0xB0, 0x67, 0), in(1, 0xB0, 0x69, 127), in(1, 0xB0, 0x69, 0), in(1, 0xBF, 5, 90), in(1, 0xB0, 0x7F, 9);
    FW(" bf 61 01| bf 66 7f| bf 66 00| bf 29 5a|");
    in(1, 0xB0, 0x68, 127), in(1, 0xB0, 0x4A, 127), in(1, 0xB0, 0x68, 0), in(1, 0xB0, 0x4A, 0);   /* EDIT + HOME: OCT-; EDIT let go first */
    FW(" bf 6a 7f| bf 72 7f| bf 6a 00| bf 72 00|");
    /* its map: once each, or held as they are; the arrows, the pairs, Stop; EDIT held + Function: GLO */
    in(1, 0xB0, 0x66, 127), in(1, 0xB0, 0x66, 0), in(1, 0xB0, 0x33, 127), in(1, 0xB0, 0x33, 0), in(1, 0xB0, 0x34, 127), in(1, 0xB0, 0x34, 0);
    FW(" bf 61 02| bf 61 03| bf 61 04|");
    in(1, 0xB0, 0x6A, 127), in(1, 0xB0, 0x6A, 0), in(1, 0xB0, 0x6B, 127), in(1, 0xB0, 0x6B, 0), in(1, 0xB0, 0x74, 127), in(1, 0xB0, 0x74, 0);
    FW(" bf 61 05| bf 61 06| bf 61 07|");
    in(1, 0xB0, 0x4B, 127), in(1, 0xB0, 0x4B, 0), in(1, 0xB0, 0x4C, 127), in(1, 0xB0, 0x4C, 0), FW(" bf 62 7f| bf 62 00| bf 63 7f| bf 63 00|");
    in(1, 0xB0, 0x68, 127), in(1, 0xB0, 0x69, 127), in(1, 0xB0, 0x69, 0), in(1, 0xB0, 0x68, 0), FW(" bf 6a 7f| bf 61 08| bf 6a 00|");
    /* in SHOW others; what was pressed before the change is let go as it began */
    in(1, 0xB0, 0x4C, 127), st[2] = 1, frame(6, st, 8), in(1, 0xB0, 0x4C, 0), FW(" bf 63 7f| bf 63 00|");
    for (i = 0; i < 4; i++) { static const uint8_t D[4] = { 0x4D, 0x33, 0x34, 0x68 }; in(1, 0xB0, D[i], 127), in(1, 0xB0, D[i], 0); }
    FW("");
    in(1, 0xB0, 0x4B, 127), in(1, 0xB0, 0x4B, 0), in(1, 0xB0, 0x4C, 127), st[2] = 0, frame(6, st, 8), in(1, 0xB0, 0x4C, 0), FW(" bf 6e 7f| bf 6e 00| bf 67 7f| bf 67 00|");

    /* the lights: only what changes; blinking; PLAY white (UX), lit while recording; a pad down is white */
    lvl[CB_HOME] = 1, lvl[CB_FX] = 3, lvl[CB_PLAY] = 4;
    rgb[0] = 127, rgb[8 * 3 + 2] = 127;
    text(2, "STAGE"), text(0, "MY VERY LONG BANK"), text(1, "DIGI PIANO"), text(4, "3/9"), frame(4, lvl, 15), frame(2, rgb, 48), frame(6, st, 8);
    dv[0] = 0, run(600);
    CHECK(HAS(" b3 4a 0c|") && HAS(" b3 69 0c|") && HAS(" b3 73 7f|") && HAS(" b3 73 0c|") && !HAS(" b0 73|") && HAS(" 99 24 05|") && HAS(" 99 28 2d|"));
    CHECK(HAS(" b3 67 0c|"));                             /* (the bank: glows, the firmware is there) */
    CHECK(HAS(" b3 74 0c|") && !HAS(" b3 33 0c|"));      /* (Stop too; STAGE has no pages: their arrows dark) */
    ctlr_lines(&c, l);
    CHECK(!strcmp(l[0], "MY VERY LONG 3/9") && !strcmp(l[1], "DIGI PIANO") && !l[2][0]);
    lvl[CB_PLAY] = 3, lvl[CTLR_PLAY_RED] = 3, frame(4, lvl, 15);
    run(30), dv[0] = 0, n = (int)c.n_dev;
    run(990), CHECK((int)c.n_dev == n && !dv[0]);         /* nothing changed: silence */
    CHECK(c.s_led[0x73] == (3 | CTLR_RED));
    in(1, 0x99, 37, 100), run(30), CHECK(HAS(" 99 25 03|")), in(1, 0x89, 37, 0), run(30), CHECK(HAS(" 99 25 00|"));
    fw[0] = 0;

    /* the screen: the control touched 2 s, a message, SHOW, a page */
    text(5, "FILTER 64"), ctlr_lines(&c, l), CHECK(!strcmp(l[0], "FILTER") && !strcmp(l[1], "64") && !l[2][0]);
    text(5, "PRESET VOL 50%"), ctlr_lines(&c, l), CHECK(!strcmp(l[0], "PRESET VOL") && !strcmp(l[1], "50%") && !strcmp(l[2], "=======------"));
    run(1500), frame(4, lvl, 15), run(600), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "DIGI PIANO"));
    text(3, "PADS: PRESETS"), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "PADS: PRESETS"));
    text(3, "HOLD HOME 3 S: SHOW"), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "HOLD MENU 3") && !strcmp(l[2], "S: SHOW"));   /* (its names) */
    text(3, "SAVE AGAIN: LOAD"), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "ENTER AGAIN:") && !strcmp(l[2], "LOAD"));
    text(3, "SAVE FAILED"), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "SAVE FAILED"));
    text(3, "ONE LONGER MESSAGE 1"), ctlr_lines(&c, l), CHECK(!strcmp(l[1], "ONE LONGER") && !strcmp(l[2], "MESSAGE 1"));
    text(3, "ABCDEFGHIJKLMNOPQRST"), run(15);             /* (no space at all: the profile cuts it) */
    text(3, ""), ctlr_lines(&c, l), CHECK(!strcmp(l[2], "PADS: PRESETS"));
    text(2, "FX"), ctlr_lines(&c, l), CHECK(!strcmp(l[0], "FX") && !strcmp(l[2], "3/9"));
    st[2] = 1, frame(6, st, 8), ctlr_lines(&c, l), CHECK(!strcmp(l[0], "SHOW 120") && !strcmp(l[1], "MY VERY LONG BANK"));


    /* someone changes the pads' or the knobs' mode on the keyboard: put back, everything lit again */
    run(300), dv[0] = 0, in(1, 0xB6, 0x1E, 1), run(15), CHECK(HAS(" b6 1e 02|") && HAS(" b6 45 7f|")), run(15), CHECK(HAS(" 99 24 05|") && HAS(" b3 4a 0c|"));
    CHECK(!HAS(" b3 4d 0c|") && !HAS(" b3 68 0c|"));      /* (SHOW: SAVE and EDIT dark) */
    dv[0] = 0, in(1, 0xB6, 0x1E, 2), in(1, 0xB6, 0x1D, 1), in(1, 0xB6, 0x1D, 0x0F), run(600), CHECK(!dv[0]);
    fw[0] = 0;

    /* let go: nothing stays held; its own mode back. Unplugged: nothing is sent */
    in(1, 0xB0, 0x69, 127), in(1, 0x99, 36, 99), fw[0] = 0, dv[0] = 0, ctlr_close(&c, 0);
    CHECK(strstr(fw, " bf 66 00|") && strstr(fw, " 8f 24 00|") && HAS(" 9f 0c 00|") && !c.p);
    start("launchkey-mk4", 0), dv[0] = 0, ctlr_close(&c, 1), CHECK(!dv[0]);

    /* its firmware: an old one is told to be updated, on its own screen; a good one nothing */
    { static const uint8_t v[2][17] = { { 0xF0, 0x7E, 0, 6, 2, 0, 0x20, 0x29, 0x44, 1, 0, 1, 1, 1, 0x09, 0x5C, 0xF7 },
                                        { 0xF0, 0x7E, 0, 6, 2, 0, 0x20, 0x29, 0x44, 1, 0, 1, 2, 0, 0x0C, 0x6E, 0xF7 } };
      start("launchkey-mk4", 2), CHECK(HAS(" f0 7e 7f 06 01 f7|"));
      run(30), dv[0] = 0, ctlr_dev_in(&c, 1, v[0], 17), run(30), CHECK(c.old && c.build == 1244 && HAS(" 4f 4c 44 20 46 49 52 4d 57 41 52 45 f7|"));
      dv[0] = 0, in(1, 0xBF, 0x59, 65), run(30), CHECK(!c.old && HAS(" 4c 49 56 45 6e 50 45 52 46 f7|"));   /* its knobs come: not told */
      ctlr_dev_in(&c, 1, v[0], 17), run(30), CHECK(c.old);
      dv[0] = 0, ctlr_dev_in(&c, 0, v[1], 17), run(30), CHECK(!c.old && c.build == 1646 && HAS(" 4c 49 56 45 6e 50 45 52 46 f7|"));
      frame(2, rgb, 48), dv[0] = 0, c.paint = 1, run(15), CHECK(HAS(" b0 74 01|") && !HAS(" b3 74"));   /* (opt 2: the palette) */
      ctlr_close(&c, 0); }

    /* the pads in DAW mode (--ctlr-opt 1): notes 96-119, any colour */
    start("launchkey-mk4", 1), CHECK(HAS(" b6 1d 02|"));
    frame(2, rgb, 48), dv[0] = 0, run(30);
    CHECK(HAS(" f0 00 20 29 02 14 01 43 70 7f 00 00 f7|") && HAS(" 01 43 60 00 00 7f f7|"));
    in(1, 0x90, 112, 90), in(1, 0x90, 112, 0), FW(" 9f 24 5a| 8f 24 00|");
    ctlr_close(&c, 0);

    /* the Mini: its own header; four pads are buttons, on GRID they are steps */
    start("launchkey-mini-mk4", 0), CHECK(HAS(" f0 00 20 29 02 13 04 20 02 f7|"));
    memset(lvl, 0, sizeof lvl), lvl[CB_FX] = 2, frame(4, lvl, 15), frame(2, rgb, 48), text(2, "STAGE"), dv[0] = 0, run(30);
    CHECK(HAS(" 99 32 02|"));                             /* pad 14 (note 50): FX's level, white */
    in(1, 0x99, 50, 90), in(1, 0x89, 50, 0), FW(" bf 66 7f| bf 66 00|");
    text(2, "GRID"), dv[0] = 0, run(30), CHECK(HAS(" 99 32 00|"));
    in(1, 0x99, 50, 90), text(2, "STAGE"), in(1, 0x89, 50, 0), FW(" 9f 32 5a| 8f 32 00|");   /* (its release: the step's) */

    /* two buttons together are the pair; one alone is told after 120 ms, or when let go */
    in(1, 0xB0, 0x6A, 127), run(45), in(1, 0xB0, 0x6B, 127), FW(" bf 5c 7f| bf 5c 00|");
    run(300), in(1, 0xB0, 0x6A, 0), in(1, 0xB0, 0x6B, 0), run(60), FW("");
    in(1, 0xB0, 0x6A, 127), FW(""), run(150), FW(" bf 6a 7f|"), run(3000), in(1, 0xB0, 0x6A, 0), FW(" bf 6a 00|");
    in(1, 0xB0, 0x6A, 127), run(45), in(1, 0xB0, 0x6A, 0), FW(" bf 6a 7f|"), run(60), FW(" bf 6a 00|");
    in(1, 0xB0, 0x6A, 127), in(1, 0xB0, 0x6A, 0), in(1, 0xB0, 0x6A, 127), in(1, 0xB0, 0x6A, 0), run(60);   /* twice, quickly */
    FW(" bf 6a 7f| bf 6a 00| bf 6a 7f| bf 6a 00|");
    in(1, 0xB0, 0x6A, 127), run(150), in(1, 0xB0, 0x33, 127), in(1, 0xB0, 0x33, 0), in(1, 0xB0, 0x6A, 0);   /* EDIT + HOME */
    FW(" bf 6a 7f| bf 72 7f| bf 72 00| bf 6a 00|");
    /* quicker than the wait (Auditor F4): EDIT still goes first; and a pad after GLO */
    in(1, 0xB0, 0x6A, 127), run(45), in(1, 0xB0, 0x33, 127), in(1, 0xB0, 0x33, 0), in(1, 0xB0, 0x6A, 0);
    FW(" bf 6a 7f| bf 72 7f| bf 72 00| bf 6a 00|");
    in(1, 0xB0, 0x6B, 127), run(15), in(1, 0x99, 36, 9), in(1, 0x89, 36, 0), in(1, 0xB0, 0x6B, 0);
    FW(" bf 6b 7f| 9f 24 09| 8f 24 00| bf 6b 00|");
    in(1, 0xB0, 0x6A, 127), run(15), in(1, 0xB0, 0x68, 127), FW(" bf 6a 7f| bf 6e 7f|");
    in(1, 0xB0, 0x68, 0), in(1, 0xB0, 0x6A, 0), FW(" bf 6e 00| bf 6a 00|");
    /* a device that keeps reporting another mode is answered twice a second, not each time */
    n = (int)c.n_dev;
    for (i = 0; i < 100; i++)
        in(1, 0xB6, 0x1D, 5), run(15);
    CHECK((int)c.n_dev - n < 4 * (6 + 16 + 12 + 5));
    ctlr_close(&c, 1);

    /* anything at all from the device or the firmware: no crash (ASan, UBSan) */
    for (n = 1; n < CTLR_NPROF; n++) {
        uint32_t x = 1;
        start(ctlr_profiles[n]->id, n & 1);
        for (i = 0; i < 300000; i++) {
            uint8_t b[64];
            int k, m;
            for (k = 0; k < 64; k++)
                x = x * 1664525u + 1013904223u, b[k] = (uint8_t)(x >> 24);
            m = 1 + b[63] % 60;
            if (i & 1)
                b[0] = 0xF0, b[1] = 0x7D, b[2] = 0x4C, b[3] = 0x50, b[4] &= 7, b[5] &= 7, ctlr_fw_in(&c, b, m);
            else
                b[1] &= 127, b[2] &= 127, ctlr_dev_in(&c, b[62] & 1, b, 1 + b[61] % 3);
            if (!(i & 7))
                T += 15, ctlr_tick(&c, T);
            if (!(i & 1023))
                fw[0] = dv[0] = 0;
        }
        ctlr_close(&c, 0);
    }
    printf(fails ? "lnp_ctlr_test: %d FAILED\n" : "lnp_ctlr_test: PASSED\n", fails);
    return fails != 0;
}
