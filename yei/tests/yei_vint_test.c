/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: VINTAGE (P_VINT, 0..10; shared/engines/je_vint.h, voice.c vint_voice) on the ten synths with voices, a chord
 * and its release through the real mix (mix_block), the first six presets of each:
 *   VINT-1  at 10 the sound changes, and its level stays within 2.5 dB of the one at 0; nothing at full scale
 *   VINT-2  the same value played again gives the same sound (the differences are each voice's, not a dice roll)
 *   VINT-3  J-BEAT: no change at any value
 * That 0 is the sound of before is tests/yei_same.sh's, against the tree without it; the limits of the differences
 * themselves are LIVEnPERF's tests/lnp_vint_test.c, the same table.
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_vint_test tests/yei_vint_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#include <sys/wait.h>

static const struct { const char *name; uint32_t e; } SYN[] = {
    {"J-106", ENGI_JUNO}, {"J-MINI", ENGI_LADDER}, {"J-PRO", ENGI_POLYMOD}, {"J-FISA", ENGI_WHEEL}, {"J-C80", ENGI_DUAL},
    {"J-CZ1", ENGI_PHASE}, {"J-B3", ENGI_TONE}, {"J-8", ENGI_JU8}, {"J-DX7", ENGI_FM6}, {"J-OBX", ENGI_OBX}, {"J-BEAT", ENGI_DRUM},
};
typedef struct { uint64_t h; double rms; int32_t top; } res_t;
/* in a process of its own: from power-on, preset pr of SYN[y] at VINTAGE vint, 0.9 s held and 0.5 s released */
static res_t play(uint32_t y, uint32_t pr, int32_t vint)
{
    static const uint8_t N[4] = {48, 55, 60, 64};
    res_t r = {0xCBF29CE484222325ull, 0, 0};
    int fd[2];
    if (pipe(fd))
        exit(2);
    fflush(stdout);
    if (!fork()) {
        static int32_t o[2 * CTL];
        const uint32_t nb = FS * 14u / 10u / CTL, off = FS * 9u / 10u / CTL;
        uint32_t b, i;
        track_t *t = &trk[0];
        host_tracks_init();
        host_preset(t, SYN[y].e, pr);
        yei_preset_x(t->p, SYN[y].e, pr);
        t->p[P_VINT] = (int16_t)vint;
        t->p[P_REV] = t->p[P_DLY] = 0;
        for (b = 0; b < nb; b++) {
            for (i = 0; i < 4u; i++) {
                if (b == 4u * i)
                    trk_note_on(t, SYN[y].e == ENGI_DRUM ? 36u + 2u * i : N[i], 100);
                if (b == off)
                    trk_note_off(t, SYN[y].e == ENGI_DRUM ? 36u + 2u * i : N[i]);
            }
            mix_block(o, CTL);
            for (i = 0; i < 2u * CTL; i++) {
                r.h = (r.h ^ (uint32_t)o[i]) * 0x100000001B3ull;
                r.rms += (double)o[i] * o[i];
                r.top = o[i] > r.top ? o[i] : -o[i] > r.top ? -o[i] : r.top;
            }
        }
        r.rms = sqrt(r.rms / (2.0 * CTL * nb));
        if (write(fd[1], &r, sizeof r) != sizeof r)
            exit(2);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], &r, sizeof r) != sizeof r)
        printf("yei vint: %s preset %u VINTAGE %d: crashed\n", SYN[y].name, pr, vint), r.rms = -1;
    close(fd[0]);
    wait(0);
    return r;
}
int main(void)
{
    uint32_t y, pr;
    int bad = 0;
    for (y = 0; y < sizeof SYN / sizeof *SYN; y++) {
        double worst = 0;
        int ok = 1;
        for (pr = 0; pr < 6u && pr < ENGINES[SYN[y].e]->npresets; pr++) {
            res_t a = play(y, pr, 0), b = play(y, pr, 10), c = play(y, pr, 10);
            double db = 20 * log10((b.rms + 1) / (a.rms + 1));
            worst = fabs(db) > fabs(worst) ? db : worst;
            ok &= a.rms > 1 && b.rms > 1 && b.h == c.h && fabs(db) <= 2.5 && (SYN[y].e == ENGI_DRUM ? a.h == b.h : a.h != b.h);
        }
        printf("yei vint: %s: %u presets, VINTAGE 10 %s, the same twice, level %+.1f dB at worst  %s\n", SYN[y].name, pr,
               SYN[y].e == ENGI_DRUM ? "changes nothing" : "differs from 0", worst, ok ? "ok" : "FAIL");
        bad += !ok;
    }
    printf("yei vint: %s\n", bad ? "FAILED" : "all ok");
    return bad != 0;
}
