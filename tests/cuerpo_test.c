/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* CUERPO (eng_cuerpo.c, LNP_CUERPO=1, the 2.1 prototype): every SOURCE x BODY and every factory preset, through the
 * whole mix (as tests/preset_level.c), with checks:
 *   - level: the peak between -36 dBFS and full scale, nothing clipped; the combinations within 9 dB of each other
 *   - pitch: a STRNG's fundamental (dry, SIZE 0) within 10 cents of the note at A2, A3, A4
 *   - BOW holds: a held note 1.5 s in is at least half the level it had at 0.3 s; PLUCK / STRIKE die away
 *   - the voices free after the release; a second render the same (deterministic)
 *   cc -O2 -DLNP_CUERPO=1 -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/cuerpo_test.c -lm -o build/host/cuerpo_test
 *   build/host/cuerpo_test [DIR]       DIR: the WAVs of each combination and preset (none: only the checks) */
#ifndef LNP_CUERPO
#define LNP_CUERPO 1
#endif
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <math.h>
#include <ctype.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("cuerpo_test: FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

#define MAXF (FS * 12)
static int32_t buf[MAXF];                        /* mono, the mix */
static uint32_t nbuf;

static int quiet;                                /* MASTER 12 dB down: the sound's own level, not the limiter's */
static void setup(uint32_t pi, int src, int body, int dry)
{
    host_tracks_init();
    if (quiet)
        song.master_q12 = 1024;
    song.g[G_BPM] = 100;
    host_preset(&trk[0], ENGI_CUERPO, pi);
    if (src >= 0)
        trk[0].p[P_E0] = (int16_t)src, trk[0].p[P_E1] = (int16_t)body;
    if (dry)
        for (int i = 0; i < 4; i++)
            trk[0].p[P_DIST + i] = 0;
    song.sel = 0;
    if (getenv("CB_SET")) {                         /* (tuning) CB_SET="2=64,4=90": EDIT k = v after the preset */
        const char *q = getenv("CB_SET");
        int k, v, nn;
        while (sscanf(q, "%d=%d%n", &k, &v, &nn) == 2) {
            trk[0].p[P_E0 + (k & 7)] = (int16_t)v;
            q += nn;
            if (*q == ',')
                q++;
        }
    }
}

static void run(uint32_t frames, FILE *w)
{
    int32_t o[2 * CTL];
    for (uint32_t b = 0; b < frames / CTL; b++) {
        mix_block(o, CTL);
        for (uint32_t i = 0; i < CTL; i++) {
            if (nbuf < MAXF)
                buf[nbuf++] = (o[2 * i] + o[2 * i + 1]) / 2;
            if (w)
                wav_put(w, o[2 * i], o[2 * i + 1]);
        }
    }
}

static double rms(uint32_t a, uint32_t b)
{
    double s = 0;
    for (uint32_t i = a; i < b && i < nbuf; i++)
        s += (double)buf[i] * buf[i];
    return b > a ? sqrt(s / (b - a)) : 0;
}
static int32_t peak(void)
{
    int32_t m = 0;
    for (uint32_t i = 0; i < nbuf; i++)
        m = abs(buf[i]) > m ? abs(buf[i]) : m;
    return m;
}

/* the fundamental by autocorrelation (the lag of the first strong peak, refined by a parabola), Hz */
static double pitch_of(uint32_t a, uint32_t len, double fmin, double fmax)
{
    uint32_t lo = (uint32_t)(FS / fmax), hi = (uint32_t)(FS / fmin), k, best = 0;
    double r0 = 0, c[4096], bv = 0;
    for (uint32_t i = 0; i < len; i++)
        r0 += (double)buf[a + i] * buf[a + i];
    for (k = lo; k <= hi + 1 && k < 4096; k++) {
        double s = 0;
        for (uint32_t i = 0; i < len; i++)
            s += (double)buf[a + i] * buf[a + i + k];
        c[k] = s;
    }
    for (k = lo + 1; k <= hi && k < 4095; k++)   /* the first lag over 0.8 of the best: no octave error below */
        if (c[k] > bv)
            bv = c[k];
    for (k = lo + 1; k <= hi && k < 4095; k++)
        if (c[k] >= 0.8 * bv && c[k] >= c[k - 1] && c[k] >= c[k + 1]) {
            best = k;
            break;
        }
    if (!best || r0 <= 0)
        return 0;
    {
        double d = (c[best - 1] - c[best + 1]) / (2 * (c[best - 1] - 2 * c[best] + c[best + 1]));
        return FS / (best + d);
    }
}

static const char *SRC_N[] = {"pluck", "strike", "bow", "blow", "buzz"}, *BODY_N[] = {"string", "plate", "tube", "box"};

/* a phrase that shows a combination: single notes across the range, then a chord; BOW held longer */
static void phrase(int bow, FILE *w)
{
    static const uint8_t NOTES[] = {45, 52, 57, 64, 69, 76};
    uint32_t hold = bow ? FS * 13 / 10 : FS * 7 / 10, gap = FS / 5;
    for (uint32_t i = 0; i < sizeof NOTES; i++) {
        trk_note_on(&trk[0], NOTES[i], i & 1 ? 70 : 110);
        run(hold, w);
        trk_note_off(&trk[0], NOTES[i]);
        run(gap, w);
    }
    trk_note_on(&trk[0], 57, 100), trk_note_on(&trk[0], 61, 95), trk_note_on(&trk[0], 64, 90);
    run(bow ? FS * 2 : FS * 3 / 2, w);
    trk_note_off(&trk[0], 57), trk_note_off(&trk[0], 61), trk_note_off(&trk[0], 64);
    run(FS * 2, w);
}

static uint32_t voices_on(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < NVOICE; i++)
        n += trk[0].v[i].active;
    return n;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : 0;
    char path[512];
    double lv[CS_COUNT][CR_COUNT];
    int32_t pkv[CS_COUNT][CR_COUNT];
    uint32_t pi, s, b;
    quiet = getenv("QUIET") != 0;
    if (dir) {                                       /* PHYS's nearest sounds, the same phrase, to compare by ear */
        static const uint8_t REF[] = {2, 0, 15, 3};  /* STR PLUCK, BELL TREE, CELLO BOW, BOWED MTL */
        for (pi = 0; pi < sizeof REF; pi++) {
            const preset_t *pr = &ENGINES[ENGI_PHYS]->presets[REF[pi]];
            char nm[16];
            uint32_t j;
            FILE *w;
            for (j = 0; pr->name[j] && j < 15u; j++)
                nm[j] = pr->name[j] == ' ' ? '-' : (char)tolower((unsigned char)pr->name[j]);
            nm[j] = 0;
            snprintf(path, sizeof path, "%s/ref-phys-%s.wav", dir, nm);
            if (!(w = fopen(path, "wb")))
                continue;
            wav_hdr(w, 0);
            host_tracks_init();
            song.g[G_BPM] = 100;
            host_preset(&trk[0], ENGI_PHYS, REF[pi]);
            song.sel = 0;
            nbuf = 0;
            phrase(pr->e[6] > 0, w);
            fseek(w, 0, SEEK_SET);
            wav_hdr(w, nbuf);
            fclose(w);
        }
    }
    if (quiet) {                                     /* the levels beside PHYS's, under the limiter */
        static const uint8_t REF[] = {0, 2, 3, 9, 17};
        for (pi = 0; pi < sizeof REF; pi++) {
            host_tracks_init();
            song.master_q12 = 1024;
            song.g[G_BPM] = 100;
            host_preset(&trk[0], ENGI_PHYS, REF[pi]);
            song.sel = 0;
            nbuf = 0;
            phrase(ENGINES[ENGI_PHYS]->presets[REF[pi]].e[6] > 0, 0);
            printf("cuerpo_test: PHYS %-10s peak %5d, mean %5.1f dBFS\n", ENGINES[ENGI_PHYS]->presets[REF[pi]].name, peak(),
                   20 * log10(rms(0, nbuf) / 32768.0 + 1e-12));
        }
    }
    /* 1. each combination (INIT with SRC and BODY set), its phrase as a WAV, level and release */
    for (s = 0; s < CS_COUNT; s++)
        for (b = 0; b < CR_COUNT; b++) {
            FILE *w = 0;
            uint32_t pre = ENGINES[ENGI_CUERPO]->npresets - 1u;   /* INIT */
            int32_t pk;
            if (dir) {
                snprintf(path, sizeof path, "%s/combo-%s-%s.wav", dir, SRC_N[s], BODY_N[b]);
                w = fopen(path, "wb");
                if (w)
                    wav_hdr(w, 0);
            }
            setup(pre, (int)s, (int)b, 0);
            if (b == CR_PLATE)
                trk[0].p[P_E2] = 64;                    /* (a metal plate: INIT's SIZE 0 is wood) */
            nbuf = 0;
            phrase(CS_HELD(s), w);
            pk = peak();
            lv[s][b] = 20 * log10(rms(0, nbuf) / 32768.0 + 1e-12);
            pkv[s][b] = pk;
            printf("cuerpo_test: %-6s x %-6s peak %5d (%5.1f dBFS), mean %5.1f dBFS\n", SRC_N[s], BODY_N[b], pk,
                   20 * log10(pk / 32768.0), lv[s][b]);
            CHECK(pk > 520 && pk < 32700, "%s x %s: peak %d out of -36 .. 0 dBFS", SRC_N[s], BODY_N[b], pk);
            CHECK(voices_on() == 0, "%s x %s: %u voices still on 2 s after the release", SRC_N[s], BODY_N[b], voices_on());
            if (w) {
                fseek(w, 0, SEEK_SET);
                wav_hdr(w, nbuf);
                fclose(w);
            }
        }
    {
        double lo = 1e9, hi = -1e9, plo = 1e9, phi = -1e9;   /* held: the mean; struck: the peak */
        for (s = 0; s < CS_COUNT; s++)
            for (b = 0; b < CR_COUNT; b++)
                if (CS_HELD(s))
                    lo = lv[s][b] < lo ? lv[s][b] : lo, hi = lv[s][b] > hi ? lv[s][b] : hi;
                else {
                    double pd = 20 * log10(pkv[s][b] / 32768.0);
                    plo = pd < plo ? pd : plo, phi = pd > phi ? pd : phi;
                }
        CHECK(phi - plo <= 6.0, "the struck combinations' peaks spread %.1f dB (over 6)", phi - plo);
        CHECK(hi - lo <= 6.0, "the held combinations' levels spread %.1f dB (over 6)", hi - lo);
        if (getenv("GAINS")) {                       /* (tuning) the gains that would bring each to -31 dBFS (QUIET) */
            printf("cuerpo_test: gains for -31 dBFS:");
            for (s = 0; s < CS_COUNT; s++)
                for (b = 0; b < CR_COUNT; b++)
                    printf(" %.0f", CB_GAIN[s][b] * pow(10, (-31 - lv[s][b]) / 20));
            printf("\n");
        }
        (void)pkv;
    }
    /* 2. pitch: a dry STRNG (SIZE 0) by every source, a closed TUBE by the held ones */
    for (uint32_t pb = 0; pb < 2u; pb++)
    for (s = pb ? CS_BOW : 0u; s < CS_COUNT; s++) {
        static const uint8_t NN[] = {45, 57, 69};
        for (uint32_t k = 0; k < 3u; k++) {
            double f, want = 440.0 * pow(2, (NN[k] - 69) / 12.0), cents;
            setup(ENGINES[ENGI_CUERPO]->npresets - 1u, (int)s, pb ? CR_TUBE : CR_STRING, 1);
            trk[0].p[P_E2] = 0;
            nbuf = 0;
            trk_note_on(&trk[0], NN[k], 100);
            run(FS * 6 / 10, 0);
            f = pitch_of(FS * 3 / 10, 2048, want / 1.6, want * 1.6);
            cents = f > 0 ? 1200 * log2(f / want) : 9999;
            printf("cuerpo_test: pitch %-6s %s note %u: %.2f Hz (%+.1f cents)\n", SRC_N[s], BODY_N[pb ? CR_TUBE : 0], NN[k], f, cents);
            CHECK(fabs(cents) <= 10, "%s %s note %u: %.2f Hz, %+.1f cents off", SRC_N[s], BODY_N[pb ? CR_TUBE : 0], NN[k], f, cents);
            trk_note_off(&trk[0], NN[k]);
        }
    }
    /* 3. BOW holds, PLUCK / STRIKE die away (a held note, dry) */
    for (s = 0; s < CS_COUNT; s++)
        for (b = 0; b < CR_COUNT; b++) {
            double a, z;
            setup(ENGINES[ENGI_CUERPO]->npresets - 1u, (int)s, (int)b, 1);
            trk[0].p[P_E3] = 60;
            nbuf = 0;
            trk_note_on(&trk[0], 57, 100);
            run(FS * 2, 0);
            a = rms(FS / 20, FS * 3 / 20), z = rms(FS * 15 / 10, FS * 16 / 10);
            printf("cuerpo_test: hold %-6s x %-6s: 0.1 s %.0f, 1.5 s %.0f\n", SRC_N[s], BODY_N[b], a, z);
            if (CS_HELD(s))
                CHECK(z >= a * 0.5 && a > 100, "%s x %s does not hold (%.0f -> %.0f)", SRC_N[s], BODY_N[b], a, z);
            else
                CHECK(z < a * 0.7, "%s x %s does not die away (%.0f -> %.0f)", SRC_N[s], BODY_N[b], a, z);
        }
#if LNP_AT
    /* 3b. (the SMK) TOUCH 127: a key with no pressure plays by its velocity (QA REZO-2); a pad holds the bow by its
     * pressure, and once it pressed, letting go lets the body ring out (-20 dB by 1.5 s: relative, as the preset's
     * level trim moves it) */
    for (int at = 0; at < 3; at++) {                   /* 0 none, 1 held at 100, 2 at 100 for 0.3 s then let go */
        double a, z;
        setup(ENGINES[ENGI_CUERPO]->npresets - 1u, CS_BOW, CR_STRING, 1);
        trk[0].p[P_E3] = 60, trk[0].p[P_E6] = 127;
        perf_at[0] = at ? 100 : 0;
        nbuf = 0;
        trk_note_on(&trk[0], 57, 100);
        run(FS * 4 / 10, 0);
        if (at == 2)
            perf_at[0] = 0;
        run(FS * 16 / 10, 0);
        a = rms(FS * 3 / 10, FS * 4 / 10), z = rms(FS * 15 / 10, FS * 16 / 10);
        printf("cuerpo_test: BOW, TOUCH 127, pad pressure %s: 0.3 s %.0f, 1.5 s %.0f\n",
               at == 0 ? "none" : at == 1 ? "100" : "100 then 0", a, z);
        CHECK(at < 2 ? z > 200 && z >= a * 0.5 : z < a * 0.1, "BOW, TOUCH 127, %s",
              at == 0 ? "a key with no pressure does not hold" : at == 1 ? "the pad's pressure does not hold" :
                        "the pad let go does not ring out");
        perf_at[0] = 0;
        trk_note_off(&trk[0], 57);
    }
#endif
    /* 4. every preset (the phrase as the combination's), a WAV each; and deterministic */
    for (pi = 0; pi < ENGINES[ENGI_CUERPO]->npresets; pi++) {
        const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
        FILE *w = 0;
        uint64_t h1 = 1469598103934665603ull, h2 = 1469598103934665603ull;
        int32_t pk;
        if (dir) {
            char nm[16];
            uint32_t j;
            for (j = 0; pr->name[j] && j < 15u; j++)
                nm[j] = pr->name[j] == ' ' ? '-' : (char)tolower((unsigned char)pr->name[j]);
            nm[j] = 0;
            snprintf(path, sizeof path, "%s/preset-%02u-%s.wav", dir, pi, nm);
            w = fopen(path, "wb");
            if (w)
                wav_hdr(w, 0);
        }
        setup(pi, -1, 0, 0);
        nbuf = 0;
        phrase(CS_HELD(pr->e[0]), w);
        pk = peak();
        for (int rep = 0; rep < 2; rep++) {             /* each in a child, from the state at start (as regress.c) */
            int fd[2];
            uint64_t h = 1469598103934665603ull;
            pid_t c;
            if (pipe(fd))
                return 2;
            c = fork();
            if (!c) {
                setup(pi, -1, 0, 1);
                nbuf = 0;
                phrase(CS_HELD(pr->e[0]), 0);
                for (uint32_t i = 0; i < nbuf; i++)
                    h = (h ^ (uint32_t)buf[i]) * 1099511628211ull;
                if (write(fd[1], &h, 8) != 8)
                    _exit(1);
                _exit(0);
            }
            if (read(fd[0], &h, 8) != 8)
                h = rep;
            waitpid(c, 0, 0);
            close(fd[0]), close(fd[1]);
            *(rep ? &h2 : &h1) = h;
        }
        printf("cuerpo_test: preset %-10s peak %5d (%5.1f dBFS), mean %5.1f dBFS\n", pr->name, pk, 20 * log10(pk / 32768.0),
               20 * log10(rms(0, nbuf) / 32768.0 + 1e-12));
        CHECK(pk > 520 && pk < 32700, "preset %s: peak %d", pr->name, pk);
        CHECK(h1 == h2, "preset %s: two renders differ", pr->name);
        if (w) {
            fseek(w, 0, SEEK_SET);
            wav_hdr(w, nbuf);
            fclose(w);
        }
    }
    printf("cuerpo_test: %s (%d failed)\n", fails ? "FAILED" : "OK", fails);
    return fails != 0;
}
