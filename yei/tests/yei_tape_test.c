/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.5: J-TAPE (TAPE, eng_tape.c) on the host, with the firmware's sources (hostsim.c):
 *   1. no tapes: a note plays the sine at its pitch, snd_missing names the tapes (ui_input.c says NO TAPES), the
 *      status bar (yei_render.c) NO TAPES;
 *   2. the tapes (synthetic, yei_tape_slots.h; TAPES=FILE.yeitape: a pack of tools/gen_tapes.py): both slots scanned,
 *      Init (no wow, flutter, drift) in tune within 0.5 % on each zone's root, between
 *      roots, past the tapes' range and an octave up (TUNE +12); a note held 6 s (past a tape's length) still sounds
 *      (the loop); WOW moves the pitch, Init does not;
 *   3. every preset: in range, a name of 12 at most; one note at six pitches and a chord: sound, no overflow;
 *   4. an empty slot after an upload (USR2 erased): the notes of its range play the nearest tape of USR1.
 *   build: cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o yei_tape_test tests/yei_tape_test.c -lm */
#include "yei_tape_slots.h"
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CK(c, ...) do { int c_ = (c); printf("yei tape: "), printf(__VA_ARGS__), printf("%s\n", c_ ? " ok" : " FAIL"); fails += !c_; } while (0)

static void load(track_t *t, uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;
    host_preset(t, ENGI_TAPE, pi);
}

/* render a note (or 8) of preset pi for s seconds after skip seconds; the frequency of the result by autocorrelation */
static int32_t ybuf[FS * 2];
static uint32_t play(uint32_t pi, const uint8_t *notes, uint32_t nn, double skip, double s, int32_t tune, int32_t *peak)
{
    track_t *t = &trk[0];
    int32_t o[CTL];
    uint32_t k, b, i, n = 0, nb = (uint32_t)((skip + s) * FS / CTL), b0 = (uint32_t)(skip * FS / CTL);
    host_tracks_init();
    for (k = 0; k < NVOICE; k++)
        memset(&t->v[k], 0, sizeof t->v[k]);
    load(t, pi);
    t->p[P_VOICE] = V_POLY;
    t->p[P_SUS] = 127;
    t->p[P_TRANS] = 0;
    t->p[P_E5] = (int16_t)tune;
    for (k = 0; k < nn; k++)
        trk_note_on(t, notes[k], 127);
    *peak = 0;
    for (b = 0; b < nb; b++) {
        engine_block(t);
        track_render(t, o, CTL);
        if (b < b0)
            continue;
        for (i = 0; i < CTL && n < NELEM(ybuf); i++) {
            int32_t a = o[i] < 0 ? -o[i] : o[i];
            *peak = a > *peak ? a : *peak;
            ybuf[n++] = o[i];
        }
    }
    return n;
}
static double cbuf[FS / 20 + 2];
static double freq_of(uint32_t n, double fmin, double fmax)
{
    uint32_t lag, i, lo = (uint32_t)(FS / fmax), hi = (uint32_t)(FS / fmin), best = 0, w = n - hi - 2u;
    double mx = -1, e0 = 0, c[3];
    int d;
    for (i = 0; i < w; i++)
        e0 += (double)ybuf[i] * ybuf[i];
    for (lag = lo; lag <= hi + 1u; lag++) {
        double cc = 0, e1 = 0;
        for (i = 0; i < w; i++) {
            cc += (double)ybuf[i] * ybuf[i + lag];
            e1 += (double)ybuf[i + lag] * ybuf[i + lag];
        }
        cbuf[lag - lo] = cc / (sqrt(e0 * e1) + 1e-9);
        mx = cbuf[lag - lo] > mx ? cbuf[lag - lo] : mx;
    }
    for (lag = lo + 1u; lag <= hi && !best; lag++)   /* the first peak near the highest: the period, not a multiple */
        if (cbuf[lag - lo] >= 0.9 * mx && cbuf[lag - lo] >= cbuf[lag - lo - 1u] && cbuf[lag - lo] >= cbuf[lag - lo + 1u])
            best = lag;
    if (!best)
        return 0;
    for (d = -1; d <= 1; d++) {                   /* parabolic refinement around the peak */
        double cc = 0;
        for (i = 0; i < w; i++)
            cc += (double)ybuf[i] * ybuf[i + best + d];
        c[d + 1] = cc;
    }
    return FS / (best + 0.5 * (c[0] - c[2]) / (c[0] - 2 * c[1] + c[2]));
}
static double hz(uint32_t note) { return 440.0 * pow(2.0, ((double)note - 69.0) / 12.0); }
static int near_hz(double f, double want, double tol) { return f > 0 && fabs(f / want - 1.0) < tol; }

int main(void)
{
    const char *pack = getenv("TAPES");
    uint32_t init = NELEM(TAPE_PRESETS) - 1u, n, pi, code = 0;
    int32_t pk;
    double f;
    uint8_t nt;

    /* 1 */
    tape_slots_clear();
    smp_user_scan(0), smp_user_scan(1);
    trk[0].eng_req = trk[0].engine = ENGI_TAPE;
    load(&trk[0], init);
    CK(tape_missing() && snd_missing(&trk[0], &code) && code == 96u,
       "no tapes: missing (code %u)", code);
    nt = 60;
    n = play(init, &nt, 1, 0.3, 0.5, 0, &pk);
    f = freq_of(n, 100, 1000);
    CK(pk > 1000 && near_hz(f, hz(60), 0.01), "no tapes: note 60 plays the sine: %.1f Hz (want %.1f), peak %d", f, hz(60), pk);

    /* 2 */
    if (pack && !tape_slots_pack(pack)) {
        printf("yei tape: TAPES=%s is not a tape pack FAIL\n", pack);
        return 1;
    }
    if (!pack)
        tape_slots_synth();
    smp_user_scan(0), smp_user_scan(1);
    CK(usr_nz[0] && usr_nz[1] && !tape_missing() && !snd_missing(&trk[0], &code), "tapes (%s): USR1 %u zones, USR2 %u, ", pack ? pack : "synthetic", usr_nz[0], usr_nz[1]);
    if (pack) {                                   /* a real set: each tape at its root (a player's own vibrato: 2 %) */
        uint32_t k, z, ok = 1;
        for (k = 0; k < 2u; k++)
            for (z = 0; z < usr_nz[k]; z++) {
                nt = (uint8_t)(usr_zone[k][z].root16 / 16);
                n = play(init, &nt, 1, 0.6, 0.5, 0, &pk);
                f = freq_of(n, hz(nt) / 1.6, hz(nt) * 1.6);
                printf("yei tape:   tape %u.%u root %u: %.2f Hz (want %.2f), peak %d\n", k + 1u, z, nt, f, hz(nt), pk);
                ok &= near_hz(f, hz(nt), 0.0058) && pk > 1000;   /* (QA JA-02: 10 cents; gen_tapes.py tunes each root) */
            }
        CK(ok, "every tape in tune at its root (within 10 cents), not silent");
    }
    if (!pack) {
        static const uint8_t N[6] = {48, 60, 72, 52, 66, 96};
        uint32_t i, ok = 1;
        for (i = 0; i < 6u; i++) {
            nt = N[i];
            n = play(init, &nt, 1, 0.3, 0.6, 0, &pk);
            f = freq_of(n, hz(N[i]) / 1.6, hz(N[i]) * 1.6);
            printf("yei tape:   Init note %u: %.2f Hz (want %.2f), peak %d\n", N[i], f, hz(N[i]), pk);
            ok &= near_hz(f, hz(N[i]), 0.005) && pk > 1000;
        }
        CK(ok, "Init in tune within 0.5 %% (roots 48 60 72, between, past the range at 96)");
        nt = 60;
        n = play(init, &nt, 1, 0.3, 0.6, 12, &pk);
        f = freq_of(n, 300, 800);
        CK(near_hz(f, hz(72), 0.005), "TUNE +12: note 60 at %.2f Hz (want %.2f)", f, hz(72));
        n = play(init, &nt, 1, 6.0, 0.5, 0, &pk);
        CK(pk > 1000, "a note held 6 s (the tape 2 s, looped from 0.5 s) still sounds: peak %d", pk);
        {
            double fa, fb;
            track_t *t = &trk[0];
            n = play(init, &nt, 1, 0.3, 0.3, 0, &pk);
            fa = freq_of(n, 150, 500);
            n = play(init, &nt, 1, 1.2, 0.3, 0, &pk);
            fb = freq_of(n, 150, 500);
            CK(fabs(fa - fb) < 0.002 * fa, "Init: the pitch steady (%.2f, %.2f Hz)", fa, fb);
            (void)t;
        }
        {
            /* WOW 127 (FLUTTER, DRIFT 0): over 2 s the pitch swings (0.55 Hz, +-0.3 st ~ +-1.7 %) */
            double lo = 1e9, hi = 0, fx;
            uint32_t s;
            for (s = 0; s < 6u; s++) {
                host_tracks_init();
                memset(&trk[0].v, 0, sizeof trk[0].v);
                load(&trk[0], init);
                trk[0].p[P_E0] = 127;
                trk[0].p[P_SUS] = 127;
                trk_note_on(&trk[0], 60, 127);
                {
                    int32_t o[CTL];
                    uint32_t b, i, m = 0, nb = (uint32_t)((0.3 + s * 0.3 + 0.12) * FS / CTL), b0 = (uint32_t)((0.3 + s * 0.3) * FS / CTL);
                    for (b = 0; b < nb; b++) {
                        engine_block(&trk[0]);
                        track_render(&trk[0], o, CTL);
                        if (b >= b0)
                            for (i = 0; i < CTL; i++)
                                ybuf[m++] = o[i];
                    }
                    fx = freq_of(m, 150, 500);
                }
                lo = fx < lo ? fx : lo;
                hi = fx > hi ? fx : hi;
            }
            CK(hi / lo > 1.008 && hi / lo < 1.05, "WOW 127: the pitch swings %.2f .. %.2f Hz (%.1f %%)", lo, hi,
               (hi / lo - 1) * 100);
        }
    }

    /* 3 */
    {
        static const uint8_t NOTE[6] = {36, 48, 60, 72, 84, 96};
        static const uint8_t CH[8] = {48, 52, 55, 59, 60, 64, 67, 71};
        uint32_t bad = 0, i;
        for (pi = 0; pi < NELEM(TAPE_PRESETS); pi++) {
            const char *nm = TAPE_PRESETS[pi].name;
            load(&trk[0], pi);
            for (i = 0; i < P_COUNT; i++) {
                int32_t lo = i < P_E0 ? TP[i].min : ENG_TAPE.edit[(i - P_E0) & 7u].min,
                        hi = i < P_E0 ? TP[i].max : ENG_TAPE.edit[(i - P_E0) & 7u].max;
                if (i < P_E0 + 8u && (trk[0].p[i] < lo || trk[0].p[i] > hi)) {
                    printf("yei tape:   %s: parameter %u = %d out of %d..%d\n", nm, i, trk[0].p[i], lo, hi);
                    bad++;
                }
            }
            if (strlen(nm) > 12u)
                bad++, printf("yei tape:   %s: name over 12\n", nm);
            for (i = 0; i < 7u; i++) {
                n = i < 6u ? play(pi, &NOTE[i], 1, 0.2, 0.4, TAPE_PRESETS[pi].e[5], &pk)
                           : play(pi, CH, 8, 0.2, 0.4, TAPE_PRESETS[pi].e[5], &pk);
                if (pk < 200 || pk > (i < 6u ? 8 * 32768 : 64 * 32768)) {
                    printf("yei tape:   %s: %s %u peak %d\n", nm, i < 6u ? "note" : "chord", i < 6u ? NOTE[i] : 0u, pk);
                    bad++;
                }
            }
        }
        CK(!bad, "%u presets: in range, names <= 12, sound at 6 pitches and a chord, no overflow", (unsigned)NELEM(TAPE_PRESETS));
    }

    if (!pack) {   /* (0.5 QA JA-03) LEGATO: 48 held, then 72: the voice moves to 72's own tape (USR2), in tune */
        track_t *t = &trk[0];
        int32_t o[CTL];
        uint32_t bb, i, m = 0;
        host_tracks_init();
        memset(&t->v, 0, sizeof t->v);
        load(t, init);
        t->p[P_VOICE] = V_LEGATO;
        t->p[P_SUS] = 127;
        trk_note_on(t, 48, 127);
        for (bb = 0; bb < (uint32_t)(0.2 * FS / CTL); bb++)
            engine_block(t), track_render(t, o, CTL);
        trk_note_on(t, 72, 127);
        for (bb = 0; bb < (uint32_t)(0.8 * FS / CTL); bb++) {
            engine_block(t), track_render(t, o, CTL);
            if (bb >= (uint32_t)(0.3 * FS / CTL))
                for (i = 0; i < CTL; i++)
                    ybuf[m++] = o[i];
        }
        f = freq_of(m, 300, 1200);
        CK(t->v[0].note == 72 && ((uint32_t)t->v[0].s[4] >> 5 & 1u) && near_hz(f, hz(72), 0.005),
           "LEGATO 48 -> 72: 72's own tape (USR2) at %.1f Hz (want %.1f)", f, hz(72));
    }
    if (!pack) {   /* (0.5 QA JA-04) MONO retrigger 48 -> 60 on a sounding voice: the wave does not jump (old output faded) */
        track_t *t = &trk[0];
        int32_t o[CTL], prev = 0;
        uint32_t bb, i, ok = 1;
        double jump = 0, steady = 0;
        host_tracks_init();
        memset(&t->v, 0, sizeof t->v);
        load(t, init);
        t->p[P_VOICE] = V_MONO;
        t->p[P_SUS] = 127;
        t->p[P_ATK] = 0;
        trk_note_on(t, 48, 127);
        for (bb = 0; bb < (uint32_t)(0.4 * FS / CTL); bb++) {
            engine_block(t), track_render(t, o, CTL);
            prev = o[CTL - 1];
        }
        trk_note_on(t, 60, 127);
        for (bb = 0; bb < (uint32_t)(0.6 * FS / CTL); bb++) {
            engine_block(t), track_render(t, o, CTL);
            for (i = 0; i < CTL; i++) {
                double d = fabs((double)o[i] - prev);
                prev = o[i];
                if (bb * CTL + i < FS / 200)            /* the first 5 ms */
                    jump = d > jump ? d : jump;
                else if (bb * CTL > FS / 5)             /* 60 steady */
                    steady = d > steady ? d : steady;
            }
        }
        ok = steady > 0 && jump < 1.5 * steady;
        CK(ok, "MONO 48 -> 60 retrigger: largest step %.0f in the first 5 ms vs %.0f steady (< x1.5)", jump, steady);
    }

    /* 4 */
    if (!pack) {
        memset((uint8_t *)host_slots + 0x14000u, 0xFF, 0x14000u);   /* USR2 erased (an upload begun) */
        smp_user_scan(1);
        CK(tape_half() && snd_missing(&trk[0], &code) && code == 97u, "(QA ED-01) one slot only: HALF SET (code %u)", code);
        nt = 84;
        n = play(init, &nt, 1, 0.3, 0.5, 0, &pk);
        f = freq_of(n, 500, 2000);
        CK(!usr_nz[1] && !tape_missing() && near_hz(f, hz(84), 0.005), "USR2 empty: note 84 from USR1's 60 tape at %.1f Hz "
           "(want %.1f)", f, hz(84));
    }
    if (pack && getenv("WAV")) {                  /* WAV=FILE: a demo (Tape Classic, Worn Tape, Slow Swell, Clean Tape): a
                                                   * melody, then a chord held 4 s, 16-bit mono 44.1 kHz */
        static const uint8_t PRE[4] = {0, 2, 8, 1}, MEL[8] = {60, 62, 64, 67, 69, 67, 64, 62}, CHD[4] = {48, 60, 64, 67};
        static int16_t w[FS * 40];
        uint32_t m = 0, p, i, b, k;
        int32_t o[CTL];
        FILE *fw;
        for (p = 0; p < 4u; p++) {
            track_t *t = &trk[0];
            host_tracks_init();
            memset(&t->v, 0, sizeof t->v);
            load(t, PRE[p]);
            for (i = 0; i < 13u; i++) {               /* 8 notes of 0.4 s, the chord 4 s, 1 s of release */
                uint32_t nb = (uint32_t)((i < 8u ? 0.4 : i == 8u ? 4.0 : 0.25) * FS / CTL);
                if (i < 8u)
                    trk_note_on(t, MEL[i], 100);
                if (i == 8u)
                    for (k = 0; k < 4u; k++)
                        trk_note_on(t, CHD[k], 100);
                for (b = 0; b < nb && m + CTL < NELEM(w); b++) {
                    memset(o, 0, sizeof o);
                    engine_block(t);
                    track_render(t, o, CTL);
                    for (k = 0; k < CTL; k++) {
                        int32_t v = o[k] / 2;
                        w[m++] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
                    }
                    if (i < 8u && b == nb * 3u / 4u)
                        trk_note_off(t, MEL[i]);
                }
                if (i == 8u)
                    for (k = 0; k < 4u; k++)
                        trk_note_off(t, CHD[k]);
            }
        }
        if ((fw = fopen(getenv("WAV"), "wb"))) {
            uint8_t h[44] = "RIFF....WAVEfmt \x10\0\0\0\1\0\1\0....\0\0\0\0\2\0\x10\0data....";
            ts_put32(h + 4, 36u + m * 2u), ts_put32(h + 24, FS), ts_put32(h + 28, FS * 2u), ts_put32(h + 40, m * 2u);
            fwrite(h, 1, 44, fw);
            fwrite(w, 2, m, fw);
            fclose(fw);
            printf("yei tape: demo %s (%.1f s)\n", getenv("WAV"), (double)m / FS);
        }
    }
    printf("yei tape: %s (%d FAIL)\n", fails ? "FAILED" : "all ok", fails);
    return fails != 0;
}
