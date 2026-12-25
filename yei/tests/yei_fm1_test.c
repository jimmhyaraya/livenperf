/* SPDX-License-Identifier: GPL-3.0-only
 * LIVEnPERF Yei Edition on the FM-1: its controls (src/jr_fm1.c, hal/fm1_yei.h) in the simulated FM-1 of
 * web/emu/felucca_web.c, by the printed labels, and the screens they show.
 *   cc -O1 -ffp-contract=off -w -DYEI_FM1=1 -DFELUCCA_JUNO=1 -DFELUCCA_SLICE=0 -DFELUCCA_CPU2=0 -Ibuild/gen \
 *      -Ifirmware/src -Ifirmware/hal -o build/host/yei_fm1 tests/yei_fm1_test.c -lm && build/host/yei_fm1 [OUTDIR] */
#include "../web/emu/felucca_web.c"

static const char *outdir;
static int bad;
static void run(uint32_t ms) { while (ms--) web_ms(); }
static void press(uint32_t b, uint32_t ms) { web_buttons(1u << b); run(ms); web_buttons(0); run(60); }
static void turn(uint32_t r, int32_t n) { int32_t d = n < 0 ? -1 : 1; for (; n; n -= d) { web_enc(r, d); run(20); } }
static void ok(int c, const char *what) { printf("fm1: %-68s %s\n", what, c ? "ok" : "BAD"); bad |= !c; }
static void shot(const char *name)
{
    char p[256];
    FILE *f;
    uint32_t i;
    run(100);
    if (!outdir)
        return;
    snprintf(p, sizeof p, "%s/fm1-%s.ppm", outdir, name);
    if (!(f = fopen(p, "wb")))
        return;
    fprintf(f, "P6 240 240 255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint32_t c = web_fb[i], v = (c >> 8 | c << 8) & 0xFFFFu;
        fputc((int)(v >> 11 << 3), f), fputc((int)((v >> 5 & 63u) << 2), f), fputc((int)((v & 31u) << 3), f);
    }
    fclose(f);
}
static uint32_t peak(uint32_t ms)
{
    uint32_t m = 0, k;
    while (ms--) {
        web_ms();
        for (k = 0; k < HALF_WORDS * 2u; k++) {
            uint32_t a = (uint32_t)(abuf[k] < 0 ? -abuf[k] : abuf[k]);
            if (a > m)
                m = a;
        }
    }
    return m;
}

static void to_pads(void)
{
    uint32_t i;
    for (i = 0; i < 12u && !jr_pads; i++)
        press(B_SCL, 60), run(500);
}
static void midi16(uint32_t st, uint32_t a, uint32_t b) { web_midi(st | 15u, a, b); run(40); }
static void controls(void)
{
    uint32_t i, s, k, wrong = 0, seen = 0, c0;
    uint8_t v;
    int l0;
    /* K1 with SEQ */
    int16_t p0[P_COUNT];
    while (TSEL->eng_req != ENGI_JUNO)
        press(B_REC, 60), run(200);
    while (jr_page || jr_pads)
        press(B_SCL, 60), run(500);
    press(B_SEQ, 60);
    memcpy(p0, TSEL->p, sizeof p0);
    turn(EN_SELECT, 5);
    ok(fm1y_k1 && jr_hot == 0, "SEQ: SELECT turns K1");
    shot("30-seq-k1");
    press(B_SEQ, 60);
    turn(EN_SELECT, 2);
    ok(!fm1y_k1 && jr_hot == 1, "SEQ again: SELECT turns K2");
    press(B_ENV, 60);
    l0 = jr_adsr(TSEL, 3);
    turn(EN_K4, l0 > 64 ? -9 : 9);
    ok(fm1y_env && jr_adsr(TSEL, 3) != l0, "ENV: KNOB 4 is the release");
    shot("31-env");
    press(B_ENV, 60);
    /* the pads of every synth: right on, left off, the first click only says it */
    for (s = 0; s < 11u; s++) {
        const yei_panel_t *pn = jr_pn();
        char nm[40];
        to_pads();
        if (!jr_pads) {
            printf("fm1: %s: no PADS page\n", pn->logo);
            wrong++;
        }
        fm1y_row = 0;
        for (i = 0; i < 16u; i++) {
            uint32_t r = i & 7u, role = r == 0u ? EN_SELECT : r == 1u ? EN_SELECT : r == 2u ? EN_ALGO : r == 3u ? EN_PRESET : EN_K1 + r - 4u;
            if (i == 8u)
                press(B_ENV, 60), run(100);
            if (!jr_pads)                                /* (J-CZ1's pads that open a page of knobs) */
                to_pads();
            pn = jr_pn();
            if (!jr_pad_def(pn, i)->name || i == JR_PAD_TAP)
                continue;
            if (r < 2u && (r == 0u) != (fm1y_k1 != 0))
                press(B_SEQ, 60), run(50);
            l0 = pn->pad_lit ? pn->pad_lit((int)JR_PX(pn, i)) : 0;
            run(FM1Y_ARM + 100u);
            turn(role, 1);
            if ((pn->pad_lit ? pn->pad_lit((int)JR_PX(pn, i)) : 0) != l0)
                printf("fm1: %s pad %u %s: the first click changed it\n", pn->logo, i + 1u, jr_pad_def(pn, i)->name), wrong++;
            turn(role, l0 ? -1 : 1);
            run(30);
            k = pn->pad_lit ? (uint32_t)(pn->pad_lit((int)JR_PX(pn, i)) != l0) : 0u;
            printf("     %-7s pad %2u %-14s lit %3d -> %3d%s\n", pn->logo, i + 1u, jr_pad_def(pn, i)->name, l0,
                   pn->pad_lit ? pn->pad_lit((int)JR_PX(pn, i)) : 0, k ? "" : "   SAME");
            seen++;
            turn(role, l0 ? 1 : -1);
        }
        snprintf(nm, sizeof nm, "s%02u-pads", s);
        shot(nm);
        press(B_ENV, 60);
        if (fm1y_k1)
            press(B_SEQ, 60);
        while (jr_page || jr_pads)
            press(B_SCL, 60), run(500);
        press(B_REC, 60);
        run(300);
    }
    printf("fm1: %u pads turned\n", seen);
    ok(!wrong, "PADS: every synth has its page, the first click changes nothing");
    while (TSEL->eng_req != ENGI_PHASE)
        press(B_REC, 60), run(200);
    to_pads();
    press(B_SCL, 60);
    press(B_SCL, 60);
    run(500);
    ok(jr_pp2, "SCL twice: J-CZ1's PADS 2");
    to_pads();
    shot("29-pads2");
    press(B_SCL, 60);
    press(B_SCL, 60);
    run(500);
    ok(!jr_pp2, "SCL twice again: PADS 1");
    /* the list of presets */
    press(B_HOME, 60);
    ok(jr_patch, "HOME: the list of presets");
    c0 = jr_cur(TSEL);
    turn(EN_PRESET, 3);
    run(200);
    ok(jr_cur(TSEL) != c0, "PRESETS: another preset");
    shot("32-list");
    v = TSEL->eng_req;
    turn(EN_ALGO, 1);                                   /* (J-FAV, empty: it says so) */
    turn(EN_ALGO, 1);
    run(200);
    ok(TSEL->eng_req != v, "ALGORITHM: another synth");
    press(B_HOME, 60);
    ok(!jr_patch && jr_active(), "HOME again: the knobs");
    /* SAVE */
    turn(EN_K1, 7);
    press(B_SAVE, 60);
    shot("33-save");
    press(B_SAVE, 2300);
    ok(jr_write, "SAVE held: WRITE");
    turn(EN_PRESET, 2);
    shot("34-write");
    i = fm1y_slot;
    press(B_SAVE, 60);
    run(200);
    shot("35-written");
    if (jr_write) {
        press(B_SAVE, 60);
        run(200);
    }
    ok(!jr_write, "SAVE: written, out of WRITE");
    printf("fm1: slot %u, user slot used %d\n", i + 1u, up_used(i));
    ok(up_used(i), "the sound is in J-FAV");
    press(B_SAVE, 2300);
    press(B_HOME, 60);
    ok(!jr_write && !up_used(fm1y_slot + 1u), "SAVE held, HOME: cancelled");
    /* the rest */
    press(B_FX, 60);
    shot("36-fx");
    press(B_FX, 60);
    press(B_ARP, 60);
    ok(TSEL->p[P_AMODE] != 0, "ARP: on");
    press(B_ARP, 1200);
    shot("37-arp");
    press(B_ARP, 1200);
    if (TSEL->p[P_AMODE])
        press(B_ARP, 60);
    press(B_LFO, 60);
    shot("38-hold");
    press(B_LFO, 60);
    press(B_GLO, 60);
    ok(ui.ml.on, "GLO: MIDI LEARN");
    shot("39-learn");
    press(B_GLO, 60);
    ok(!ui.ml.on, "GLO again: off");
    press(B_EDIT, 60);
    shot("40-edit");
    press(B_EDIT, 60);
    press(B_HOME, 1500);
    ok(ui.menu == 1, "HOME held: MENU");
    shot("41-menu");
    press(B_HOME, 60);
    ok(!ui.menu && jr_active(), "HOME: out of the menu");
    /* MASTER */
    web_master(100);
    run(500);
    i = (uint32_t)smk_master;
    web_master(1000);
    run(800);
    ok((uint32_t)smk_master > i + 300u, "MASTER: the volume");
    /* a control surface on channel 16 */
    while (TSEL->eng_req != ENGI_JUNO)
        press(B_REC, 60), run(200);
    l0 = jr_adsr(TSEL, 0);
    midi16(0xB0, 41, 0);
    for (i = 1; i < 127u; i += 6u)
        midi16(0xB0, 41, i);
    ok(jr_adsr(TSEL, 0) != l0, "channel 16, CC 41: the attack");
    for (i = 0, seen = 0; i < 15u; i++) {
        const yei_panel_t *pn = jr_pn();
        if (!jr_pad_def(pn, i)->name)
            continue;
        l0 = pn->pad_lit((int)JR_PX(pn, i));
        midi16(0x90, i < 8u ? 44u + i : 28u + i, 100);
        seen += l0 != pn->pad_lit((int)JR_PX(pn, i));
        midi16(0x80, i < 8u ? 44u + i : 28u + i, 0);
    }
    printf("fm1: %u pads of J-106 changed by MIDI\n", seen);
    ok(seen >= 6u, "channel 16, notes 36 .. 51: the pads");
    ok(peak(700) < 4000000u, "no note sounds from them");
    run(20000);                                         /* (the saves that wait for quiet) */
    printf("fm1: %u flash writes, 0x%05X .. 0x%05X\n", web_flash_writes, web_flash_lo, web_flash_hi);
    ok(web_flash_writes && web_flash_lo >= 0xB4000u && web_flash_hi < 0xD2000u, "every write inside 0xB4000 .. 0xD1FFF");
    {   /* off and on: a process of its own, with this flash */
        FILE *f = tmpfile();
        char a[32], b[32];
        pid_t pid;
        int st = 1;
        fwrite(nor, sizeof nor, 1, f);
        fflush(f);
        snprintf(a, sizeof a, "%d", fileno(f));
        snprintf(b, sizeof b, "%u", jr_cur(TSEL));
        fflush(stdout);
        if (!(pid = fork())) {
            execl("/proc/self/exe", "yei_fm1", "--again", a, b, (char *)0);
            _exit(2);
        }
        waitpid(pid, &st, 0);
        bad |= st != 0;
    }
}

int main(int argc, char **argv)
{
    uint32_t s, k, n = 0, sw = 0;
    int16_t p0[P_COUNT];
    if (argc == 4 && !strcmp(argv[1], "--again")) {
        bad |= pread(atoi(argv[2]), nor, sizeof nor, 0) != (ssize_t)sizeof nor;
        web_boot();
        run(1500);
        ok(up_used(2) && jr_active(), "off and on: J-FAV 3 still there");
        ok(jr_cur(TSEL) == (uint32_t)atoi(argv[3]), "off and on: the preset that was playing");
        return bad;
    }
    outdir = argc > 1 ? argv[1] : 0;
    web_nor_erase();
    web_boot();
    run(1500);
    ok(jr_active(), "power-on: the panel's screen");
    ok(peak(200) == 0, "silent without keys");
    shot("01-start");
    for (s = 0; s < 11u; s++) {                         /* every synth: sounds, its knobs, its pads */
        char nm[40];
        const yei_panel_t *pn = jr_pn();
        web_keys(0x91);
        ok(peak(300) > 20000u, pn->logo);
        web_keys(0);
        run(300);
        memcpy(p0, TSEL->p, sizeof p0);
        for (k = 0; k < 7u; k++)
            turn(k, 6);
        for (k = 0, n = 0; k < P_COUNT; k++)
            n += p0[k] != TSEL->p[k];
        snprintf(nm, sizeof nm, "  %s: the knobs change its sound (%u)", pn->logo, n);
        ok(n >= 3u, nm);
        snprintf(nm, sizeof nm, "s%02u-knobs", s);
        shot(nm);
        press(B_SCL, 60);
        run(400);
        snprintf(nm, sizeof nm, "s%02u-scl", s);
        shot(nm);
        while (jr_page || jr_pads) {                    /* (back to the first page) */
            press(B_SCL, 60);
            run(500);
            if (++sw > 200u)
                break;
        }
        press(B_REC, 60);                               /* the next synth */
        run(300);
    }
    ok(sw <= 200u, "SCL goes round the pages");
    controls();
    printf("done %s\n", bad ? "BAD" : "ok");
    return bad;
}
