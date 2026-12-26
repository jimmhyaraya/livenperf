/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei 0.6.1 (JJ: the J-106's chorus made its presets quieter): how loud the chorus is against OFF, the same preset and
 * the same notes, on yei_level_test.c's meter: K-weighted, in stereo and with both sides summed (the keyboard's speaker,
 * a mono cable). Two signals that do not hang together would add up to 3.7 dB with the original's
 * gains (je_106_chorus.h), 0.8 dB less by JJ's ear (0.9.9.5); low notes, whose phase turns little in 3.3 ms, to less.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_chorus_test tests/yei_chorus_test.c -lm */
#define YEI_LEVEL_LIB 1
#include "yei_level_test.c"
typedef struct { double st[4], mo[4]; } cho_t;
static double run_(uint32_t idx, uint32_t mode, double *mono)
{
    static const uint8_t N[4] = {48, 60, 64, 67};
    static bq_t kl[2], kr[2], km[2];
    double e = 0, em = 0;
    uint32_t b, i, k;
    int32_t o[2 * CTL];
    jr_load_q(idx, 1);
    TSEL->p[P_CHOR] = (int16_t)mode;
    for (b = 0; b < 100u; b++)
        blk1(o);
    k_init(kl), k_init(kr), k_init(km);
    for (k = 0; k < 4u; k++)
        midi_in_q[mi_w++ % MQ] = 0x9009u | (uint32_t)N[k] << 16 | 100u << 24;
    for (b = 0; b < 4u * FS / CTL; b++) {
        blk1(o);
        for (i = 0; i < CTL; i++) {
            double l = mix_l[i] + (double)wet[i], r = mix_r[i] + (double)wet[i], x;
            x = bq_run(&kl[1], bq_run(&kl[0], l)), e += x * x;
            x = bq_run(&kr[1], bq_run(&kr[0], r)), e += x * x;
            x = bq_run(&km[1], bq_run(&km[0], (l + r) / 2.0)), em += 2.0 * x * x;
        }
    }
    *mono = db10(em + 1.0);
    return db10(e + 1.0);
}
int main(void)
{
    static const char *const M[4] = {"OFF", "I", "II", "I+II"};
    cho_t *R = mmap(0, 256u * sizeof *R, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    uint32_t i, m, w, nw = (uint32_t)sysconf(_SC_NPROCESSORS_ONLN), bad = 0;
    ui_power_on();
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0, jr_patch = jr_write = 0, ui.home = 1;
    fm1_in.notes = fm1_in.buttons = 0;
    song.master_q12 = MASTER_FULL;
    for (w = 0; w < nw; w++)
        if (!fork()) {
            for (i = w; i < 256u; i += nw)
                for (m = 0; m < 4u; m++) {
                    pid_t p = fork();
                    if (!p) {
                        R[i].st[m] = run_(i, m, &R[i].mo[m]);
                        _exit(0);
                    }
                    waitpid(p, 0, 0);
                }
            _exit(0);
        }
    while (wait(0) > 0) {}
    for (m = 1; m < 4u; m++) {
        double a = 0, am = 0, lo = 99, lom = 99;
        uint32_t under = 0, il = 0;
        for (i = 0; i < 256u; i++) {
            double d = R[i].st[m] - R[i].st[0], dm = R[i].mo[m] - R[i].mo[0];
            a += d / 256.0, am += dm / 256.0;
            if (d < lo)
                lo = d, il = i;
            lom = dm < lom ? dm : lom;
            under += d < 0;
        }
        w = a > 2.0 && a < 3.3 && am > 0.5 && under <= 12u;
        printf("yei chorus: %-4s against OFF, 256 presets: stereo %+.1f dB on average (least %+.1f, preset %u), mono %+.1f (least %+.1f), %u quieter   %s\n",
               M[m], a, lo, il + 1u, am, lom, under, w ? "ok" : "FAIL");
        bad += !w;
    }
    printf("yei chorus: %s (%u FAIL)\n", bad ? "FAILED" : "all ok", bad);
    return bad != 0;
}
