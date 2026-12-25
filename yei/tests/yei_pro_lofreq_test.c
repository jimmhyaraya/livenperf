/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition: J-PRO, oscillator B in LO FREQ (shared/engines/je_pro.c):
 *   the wave lit for B (PRO_WMORE bits 1..3) is the one that modulates: SAW climbs and falls back at once, TRI up and
 *   down alike, PULSE two values; each of FREQ A, PW A and FILTER takes it; none lit = the triangle of before;
 *   B's KEYBOARD (PRO_FRQA bit 6): off = B at middle C whatever the key; in LO FREQ on = its rate follows the key;
 *   LO FREQ's B in the mixer when POLY MOD is the original's (PRO_PMDST not 0); a sound of before: B not heard.
 *   The "I" lines are hashes of what plays, to compare two builds of the engine.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_pro_lofreq_test tests/yei_pro_lofreq_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main
static double st_of(double turns) { return 69.0 + 12.0 * log2(turns / 4294967296.0 / (1000.0 * CTL / FS) / 440.0); }

static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("yei pro: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)

static void load(track_t *t, uint32_t pi)               /* as ui.c apply_preset_to, with the extras */
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    host_preset(t, ENGI_POLYMOD, pi);
    yei_preset_x(t->p, ENGI_POLYMOD, pi);
}
static track_t *plain(int law)                          /* INIT, A alone, the filter open and still */
{
    track_t *t = &trk[0];
    host_tracks_init();
    memset(t->v, 0, sizeof t->v);
    load(t, 4);
    t->p[P_E0] = t->p[P_E1] = 0, t->p[P_E2] = 0, t->p[P_E3] = 0, t->p[P_E4] = 0;
    t->p[P_E6] = 127, t->p[P_E7] = 0;
    t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 0, t->p[P_ED_FLT] = 0;
    t->p[PM_LAW] = law;
    t->p[PM_FATK] = 0, t->p[PM_FDEC] = 0, t->p[PM_FSUS] = 127, t->p[PM_FREL] = 0;
    return t;
}
static voice_t *vo(track_t *t)                          /* the voice that sounds */
{
    uint32_t i;
    for (i = 0; i < NVOICE && !t->v[i].active; i++)
        ;
    return &t->v[i % NVOICE];
}
static double buf[2 * FS];
static void render(track_t *t, double *x, uint32_t n)
{
    int32_t o[CTL];
    uint32_t f, i;
    for (f = 0; f < n; f += CTL) {
        engine_block(t);
        track_render(t, o, CTL);
        for (i = 0; i < CTL && f + i < n; i++)
            if (x)
                x[f + i] = o[i];
    }
}
#undef main

static uint32_t hsh(track_t *t, uint32_t n)
{
    int32_t o[CTL]; uint32_t f, i, h = 2166136261u;
    for (f = 0; f < n; f += CTL) { engine_block(t); track_render(t, o, CTL); for (i = 0; i < CTL; i++) h = (h ^ (uint32_t)o[i]) * 16777619u; }
    return h;
}
static track_t *lo(int wmore, int pmdst, int tun, int mixb)
{
    track_t *t = plain(1);
    t->p[P_E1] = 3, t->p[PRO_CUTP] = 0 /* (PRO_LOWAVE: the mark of LO FREQ by its wave) */, t->p[P_E2] = tun, t->p[P_E3] = mixb, t->p[P_FM3_ATK] = wmore, t->p[P_FM3_REL] = pmdst, t->p[P_FM4_ATK] = 100, t->p[P_E4] = 100;
    return t;
}
int main(void)
{
    uint32_t pi, k, r;
    int id = getenv("IDENT") != 0;

    /* every factory sound, a chord, held and let go */
    for (pi = 0; pi < ENGINES[ENGI_POLYMOD]->npresets; pi++) {
        track_t *t = &trk[0]; host_tracks_init(); memset(t->v, 0, sizeof t->v); load(t, pi);
        trk_note_on(t, 48, 100); trk_note_on(t, 55, 90); trk_note_on(t, 64, 127);
        k = hsh(t, 16000); trk_note_off(t, 48); trk_note_off(t, 55); trk_note_off(t, 64);
        printf("I preset %u %08x %08x\n", pi, k, hsh(t, 8000));
    }
    /* LO FREQ with no wave lit, and the triangle: every route of before, and the original's destinations, B's level 0 */
    for (r = 0; r < 6; r++)
        for (k = 0; k < 2; k++) {
            track_t *t = lo(k ? 4 : 0, 0, 40, 0); t->p[P_E5] = (int16_t)r; t->p[P_E0] = (int16_t)(r & 3);
            trk_note_on(t, 50, 100);
            printf("I low route %u tri %u %08x\n", r, k, hsh(t, 16000));
        }
    for (r = 1; r < 16; r++)
        for (k = 0; k < 2; k++) {
            track_t *t = lo(k ? 4 : 0, (int)r, 40, 0); t->p[P_E0] = 1;
            trk_note_on(t, 50, 100);
            printf("I low dest %u tri %u %08x\n", r, k, hsh(t, 16000));
        }
    for (k = 0; k < 4; k++) {                           /* B heard (not LO FREQ), its waves, the keyboard as ever */
        track_t *t = plain(1); t->p[P_E1] = (int16_t)(k % 3), t->p[P_E2] = 7, t->p[P_E3] = 100, t->p[P_FM3_ATK] = (int16_t)(k * 2), t->p[P_FM3_REL] = (int16_t)(k & 1 ? 1 : 0);
        trk_note_on(t, 50, 100);
        printf("I b heard %u %08x\n", k, hsh(t, 16000));
    }
    if (id)
        return 0;
    /* the new: LO FREQ's wave is the one lit. A's pitch (its phase's step a block) under B at 2 Hz to FREQ A */
    {
        static const char *const NM[3] = {"SAW", "TRI", "PULSE"};
        uint32_t hh[3][3];
        for (k = 0; k < 3; k++) {
            track_t *t = lo(2 << k, 1, 11, 0);          /* (11: 0.25 Hz steps .. ~2.3 Hz) */
            int32_t o[CTL]; uint32_t b, was, up = 0, dn = 0, big = 0, lv = 0; double prev = 0, mn = 1e30, mx = 0, d[3000];
            t->p[P_E4] = 0;                             /* (the envelope's share of POLY MOD: none) */
            trk_note_on(t, 48, 100); render(t, 0, 640);
            was = vo(t)->ph[0];
            for (b = 0; b < 3000u; b++) {
                engine_block(t); track_render(t, o, CTL);
                d[b] = (double)(uint32_t)(vo(t)->ph[0] - was); was = vo(t)->ph[0];
                if (d[b] < mn) mn = d[b];
                if (d[b] > mx) mx = d[b];
            }
            { static double q[3000]; uint32_t x, y; memcpy(q, d, sizeof q);     /* (the 2nd and the 98th of a hundred) */
              for (x = 1; x < 3000u; x++) { double v = q[x]; for (y = x; y && q[y - 1] > v; y--) q[y] = q[y - 1]; q[y] = v; }
              mn = q[60], mx = q[2939]; }
            for (b = 1; b < 3000u; b++) {
                double s = (d[b] - d[b - 1]) / (mx - mn);
                up += s > 1e-4; dn += s < -1e-4; big += s < -0.5 || s > 0.5;
                lv += d[b] > mn + 0.1 * (mx - mn) && d[b] < mx - 0.1 * (mx - mn);
            }
            printf("  %s: rising %u falling %u jumps %u between %u, %.2f semitones\n", NM[k], up, dn, big, lv, 12 * log2(mx / mn));
            if (k == 0) CHK(up > 2700 && big >= 3 && big <= 40 && dn < 60, "LO FREQ SAW to FREQ A: the pitch climbs and falls back at once");
            if (k == 1) CHK(up > 1300 && dn > 1300 && !big, "LO FREQ TRI to FREQ A: up and down alike");
            if (k == 2) CHK(lv < 60 && big >= 6, "LO FREQ PULSE to FREQ A: two pitches");
            (void)prev;
        }
        for (r = 0; r < 3; r++)                             /* PW A and FILTER too: the three waves, three sounds */
            for (k = 0; k < 3; k++) {
                track_t *t = lo(2 << k, 1 << r, 11, 0); t->p[P_E0] = 1; t->p[P_ED_FX] = -50; t->p[P_E6] = 50;
                trk_note_on(t, 48, 100); hh[r][k] = hsh(t, 48000);
            }
        for (r = 0; r < 3; r++)
            CHK(hh[r][0] != hh[r][1] && hh[r][1] != hh[r][2] && hh[r][0] != hh[r][2], "destination bit %u: SAW, TRI and PULSE of LO FREQ each its own", r);
    }
    /* KEYBOARD (PMDST bit 6): B not in LO FREQ stays at middle C; in LO FREQ its rate follows the key */
    {
        double a, b2; track_t *t;
        uint32_t was; int32_t o[CTL]; uint32_t i2; double s;
#define BTURNS(res) do { s = 0; render(t, 0, 640); was = vo(t)->ph[1]; for (i2 = 0; i2 < 1000u; i2++) { engine_block(t); track_render(t, o, CTL); s += (uint32_t)(vo(t)->ph[1] - was), was = vo(t)->ph[1]; } res = s; } while (0)
        t = plain(1); t->p[P_E3] = 100; t->p[P_FM4_DEC] = 64; trk_note_on(t, 36, 100); BTURNS(a);
        t = plain(1); t->p[P_E3] = 100; t->p[P_FM4_DEC] = 64; trk_note_on(t, 72, 100); BTURNS(b2);
        CHK(fabs(st_of(a) - 60) < 0.1 && fabs(st_of(b2) - 60) < 0.1, "KEYBOARD off: B at middle C from a low key and a high one (%.2f, %.2f)", st_of(a), st_of(b2));
        t = plain(1); t->p[P_E3] = 100; trk_note_on(t, 36, 100); BTURNS(a);
        CHK(fabs(st_of(a) - 36) < 0.1, "KEYBOARD on, as ever: B at the key (%.2f)", st_of(a));
        t = lo(4, 1, 40, 0); t->p[P_FM4_DEC] = 64; trk_note_on(t, 60, 100); BTURNS(a);
        t = lo(4, 1, 40, 0); trk_note_on(t, 60, 100); BTURNS(b2);
        CHK(a == b2, "LO FREQ with KEYBOARD at middle C: the rate of without");
        t = lo(4, 1, 40, 0); t->p[P_FM4_DEC] = 64; trk_note_on(t, 72, 100); BTURNS(b2);
        CHK(fabs(b2 / a - 2) < 0.01, "LO FREQ with KEYBOARD an octave up: twice the rate (%.4f)", b2 / a);
        t = lo(4, 1, 40, 0); t->p[P_FM4_DEC] = 64; trk_note_on(t, 36, 100); BTURNS(b2);
        CHK(fabs(b2 / a - 0.25) < 0.002, "LO FREQ with KEYBOARD two octaves down: a quarter (%.4f)", b2 / a);
        t = lo(4, 1, 40, 0); trk_note_on(t, 36, 100); BTURNS(b2);
        CHK(b2 == a, "LO FREQ without KEYBOARD: the same rate at every key");
    }
    /* B in the mixer in LO FREQ: heard with the original's POLY MOD, not in a sound of before */
    {
        track_t *t = lo(2, 8, 100, 127); double e = 0; uint32_t i2;
        t->p[P_FM2_SUS] = 0;                            /* (A's level 0: B alone) */
        trk_note_on(t, 48, 100); render(t, buf, 16000);
        for (i2 = 4000; i2 < 16000; i2++) e += buf[i2] * buf[i2];
        CHK(e > 1e6, "LO FREQ's B at its level in the mixer (the original's POLY MOD): heard (%.0f)", sqrt(e / 12000));
        t = lo(2, 0, 100, 127); t->p[P_FM2_SUS] = 0; trk_note_on(t, 48, 100); render(t, buf, 16000);
        for (e = 0, i2 = 4000; i2 < 16000; i2++) e += buf[i2] * buf[i2];
        CHK(e < 1, "a sound of before in LO FREQ: B not heard, as ever (%.0f)", sqrt(e / 12000));
    }
    printf(fails ? "lofreq: FAILED (%d)\n" : "lofreq: ok\n", fails);
    return fails != 0;
}
