/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* VINTAGE (P_VINT, shared/engines/je_vint.h): every engine has it, a USER sound keeps it in the record as it was, and it
 * stays small. That 0 is the sound of before it, to the sample, is the golden renders' (tests/regress.c).
 *   build/host/lnp_vint_test                        the checks
 *   build/host/lnp_vint_test wav ENGINE PRESET VINT FILE [MONO]   the listening phrase (stereo, 16 bits) */
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

typedef struct { uint64_t hash; double rms; int32_t peak; uint32_t lent; } res_t;
static const uint8_t KEYS[6] = {48, 55, 60, 64, 67, 71};

static res_t render(uint32_t e, uint32_t pi, int32_t vint, int32_t share)   /* six keys held and let go, twice */
{
    res_t r = {0xcbf29ce484222325ull, 0, 0, 0};
    uint32_t b, i;
    host_tracks_init();
    memset(trk[0].v, 0, sizeof trk[0].v);
    vage = 0, vint_clk[0] = 0;
    host_example_preset(0, e, pi, 1);                   /* (SAMPLE: its example set) */
    host_preset(&trk[0], e, pi);
    trk[0].p[P_AMODE] = 0;
    trk[0].p[P_VINT] = (int16_t)vint;
#ifdef LNP_VSPLIT                                       /* (a tree without the voices' split has one way) */
    cpu1_voices = share;
#else
    (void)share;
#endif
    for (b = 0; b < 1000u; b++) {
        int32_t o[2 * CTL];
        for (i = 0; i < 6u; i++) {
            if (b % 500u == 5u)
                trk_note_on(&trk[0], KEYS[i], 100);
            if (b % 500u == 300u)
                trk_note_off(&trk[0], KEYS[i]);
        }
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            r.hash = (r.hash ^ (uint32_t)o[i]) * 0x100000001B3ull;
            r.rms += (double)o[i] * o[i];
            r.peak = o[i] > r.peak ? o[i] : -o[i] > r.peak ? -o[i] : r.peak;
        }
    }
    r.rms = sqrt(r.rms / (2000.0 * CTL));
#ifdef LNP_VSPLIT
    r.lent = vsp.voices;
#endif
    return r;
}
static res_t child(uint32_t e, uint32_t pi, int32_t vint, int32_t share)
{
    int p[2], st = 0;
    res_t r = {0, 0, 0, 0};
    pid_t pid;
    if (pipe(p))
        return r;
    fflush(stdout);
    if (!(pid = fork())) {
        r = render(e, pi, vint, share);
        _exit(write(p[1], &r, sizeof r) != (ssize_t)sizeof r);
    }
    close(p[1]);
    if (read(p[0], &r, sizeof r) != (ssize_t)sizeof r)
        r.hash = 0;
    close(p[0]);
    waitpid(pid, &st, 0);
    return r;
}

static void numbers(void)
{
    static const uint32_t HOW[] = {0, JE_VINT_KEYS, JE_VINT_NOTES, JE_VINT_STEP, JE_VINT_KEYS | JE_VINT_GEARS};
    uint32_t j, part, vi, c, i;
    int32_t q, k, qmax = 0, cmax = 0, dq = 0, dk = 0;
    for (i = 0; i < 3u; i++) {
        int32_t s = 0;
        for (vi = 0; vi < 8u; vi++)
            s += JE_VINT_T[i][vi];
        CHECK(!s, "row %u sums %d, not 0", i, s);
    }
    for (j = 0; j < 5u; j++)
        for (part = 0; part < 3u; part++)
            for (vi = 0; vi < 8u; vi++) {
                int32_t q0 = 0, k0 = 0;
                for (c = 0; c < 30000u; c++) {
                    je_vint(10, HOW[j], part, vi, 60, 77, c * (c < 15000u ? 1u : 0u) + (c < 15000u ? 0u : 0xFFFFFFFFu - 15000u + c - 15000u), &q, &k);
                    if (c && c != 15000u) {
                        dq = abs(q - q0) > dq ? abs(q - q0) : dq;
                        dk = abs(k - k0) > dk ? abs(k - k0) : dk;
                    }
                    q0 = q, k0 = k;
                    qmax = abs(q) > qmax ? abs(q) : qmax, cmax = abs(k) > cmax ? abs(k) : cmax;
                }
            }
    printf("at 10: tuning within %.1f cents, cutoff within %.1f steps; the drift, a block: %d / 4096 st, %d / 256 step\n", qmax / 40.96, cmax / 256.0, dq, dk);
    CHECK(qmax <= 15 * 41 && cmax <= 7 * 256, "too far");
    CHECK(dq <= 2 && dk <= 2, "the drift steps");
    CHECK(je_vint_env(10, 0, 4, 65535u, 65535u) <= 65535u && je_vint_env(10, 1, 6, 1u << 24, 1u << 24) <= 1u << 24, "the envelope past its top");
}

static void stored(void)                                 /* in PRIO's place of the record; one of before it: 0 */
{
    uint32_t e, i;
    int32_t pr, vi;
    for (e = 0; e < NENGINES; e++) {
        int16_t v[P_NALL], w[P_NALL];
        up_crec_t c;
        if (ENG_LACK(e) || ENGINES[e] == &ENG_RETIRED)
            continue;
        for (i = 0; i < up_xn(e); i++)
            CHECK(up_xat(e, i) != P_PRIO, "%s: a value of its own in PRIO's place", ENGINES[e]->name);
        CHECK(up_desc(e, P_VINT)->max == 10 && !strcmp(up_desc(e, P_VINT)->label, "VINTAGE"), "engine %u has no VINTAGE", e);
        up_defs(e, v);
        for (pr = 0; pr < 3; pr++)
            for (vi = 0; vi <= 10; vi++) {
                v[P_PRIO] = (int16_t)pr, v[P_VINT] = (int16_t)vi;
                up_pack(&c, e, "V", v, 1);
                up_cvalues(&c, w);
                CHECK(w[P_PRIO] == pr && w[P_VINT] == vi && c.ver == UP_VER && c.np == P_COUNT, "%s: PRIO %d VINTAGE %d -> %d %d", ENGINES[e]->name, pr, vi, w[P_PRIO], w[P_VINT]);
                CHECK(vi || c.p[P_PRIO] == pr, "a record with VINTAGE 0 is not the one of before");
                CHECK(clamp(c.p[P_PRIO], 0, 2) == (vi ? 0 : pr), "a firmware before it");
            }
        TSEL->eng_req = (uint8_t)e;                      /* its page, on every engine; none on the drums */
        for (i = 0; i < NPAGES && PAGES[i].id[0] != P_VINT; i++)
            ;
        CHECK(i < NPAGES && PAGES[i].fam == FAM_EDIT && page_shown(&PAGES[i]), "%s: no VINTAGE page", ENGINES[e]->name);
    }
}

static void put16(FILE *f, int32_t x) { x = x > 32767 ? 32767 : x < -32768 ? -32768 : x; fputc(x & 255, f), fputc((x >> 8) & 255, f); }
static int wav(uint32_t e, uint32_t pi, int32_t vint, const char *path, int mono)
{   /* a chord held, a slow line, the chord again: the voices apart, each note its own, the drift */
    static const uint8_t CH[2][4] = {{48, 55, 60, 64}, {45, 52, 60, 67}}, LN[8] = {60, 60, 60, 60, 67, 64, 62, 60}, LB[8] = {36, 36, 36, 48, 36, 36, 43, 36};
    const uint32_t S = 1378u, N = S * 14u;
    FILE *f = fopen(path, "wb");
    uint32_t b, i;
    if (!f)
        return 1;
    host_tracks_init();
    host_preset(&trk[0], e, pi);
    trk[0].p[P_AMODE] = 0, trk[0].p[P_VINT] = (int16_t)vint, trk[0].p[P_DLY] = 0;
    if (!mono)
        trk[0].p[P_VOICE] = V_POLY;
    wav_hdr(f, N * CTL);
    for (b = 0; b < N; b++) {
        int32_t o[2 * CTL];
        for (i = 0; !mono && i < 8u; i++) {
            uint32_t at = i < 4u ? 0u : S * 3u;
            if (b == at + 10u + (i & 3u))
                trk_note_on(&trk[0], CH[i / 4u][i & 3u], 96);
            if (b == at + S * 5u / 2u)
                trk_note_off(&trk[0], CH[i / 4u][i & 3u]);
        }
        for (i = 0; i < (mono ? 32u : 16u); i++) {
            uint32_t at = (mono ? 0u : S * 7u) + i * S * 2u / 5u;
            uint32_t nt = mono ? LB[i & 7u] : LN[i & 7u];
            if (b == at + 10u)
                trk_note_on(&trk[0], (uint8_t)nt, 100);
            if (b == at + S * 3u / 10u)
                trk_note_off(&trk[0], (uint8_t)nt);
        }
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            put16(f, o[i]);
    }
    return fclose(f) != 0;
}

/* the plainest there is, to hear VINTAGE alone: one oscillator, no LFO, effects or glide, an organ's envelope; a chord held
 * 6 s, or one note held three times, 2.4 s each (another voice each time) */
/* vint 11: the knob turned while they sound: 0..10 and back at 3 steps a second, then at 40, twice */
static int32_t turned(uint32_t b, uint32_t S)
{
    uint32_t slow = S / 3u, fast = S / 40u, k;
    if (b < S)
        return 0;
    b -= S;
    if (b < 20u * slow)
        k = b / slow + 1u;
    else if (b < 20u * slow + S)
        return 0;
    else
        k = (b - 20u * slow - S) / fast + 1u;
    return k > 40u ? 0 : k % 20u > 10u ? (int32_t)(20u - k % 20u) : (int32_t)(k % 20u);
}
static int hold(uint32_t e, uint32_t pi, int32_t vint, const char *path, int chord)
{
    static const uint8_t CH[4] = {48, 55, 60, 64};
    static const uint8_t OFF[] = {P_LD_PIT, P_LD_FLT, P_LD_SHP, P_LD_AMP, P_ED_PIT, P_ED_FLT, P_ED_SHP, P_DIST, P_CHOR, P_DLY, P_REV,
                                  P_ITYPE, P_GLIDE, P_AMODE, P_CHORD, P_DETUNE, P_ATK};
    const uint32_t S = 1378u, N = vint > 10 ? S * 11u : chord ? S * 7u : S * 8u;
    FILE *f = fopen(path, "wb");
    track_t *t = &trk[0];
    uint32_t b, i;
    if (!f)
        return 1;
    host_tracks_init();
    host_preset(t, e, pi);
    for (i = 0; i < sizeof OFF; i++)
        t->p[OFF[i]] = 0;
    if (e == 14u)                                        /* J-106: its chorus */
        t->p[P_E7] = 0;
    if (e == 13u || e == 28u)                            /* J-PRO, J-OBX: one oscillator */
        t->p[P_E3] = 0;
    if (e == 12u)                                        /* J-MINI: the same */
        t->p[P_E3] = t->p[P_E4] = 0;
    if (e == 28u)                                        /* J-OBX: its own DRIFT, its filter's envelope */
        t->p[P_X0 + 7u] = 0, t->p[P_E2] = 0;
    t->p[P_LEVEL] = (int16_t)(t->p[P_LEVEL] - 12);   /* (the chord under the limiter) */
    t->p[P_SUS] = 127, t->p[P_REL] = 30, t->p[P_VOICE] = V_POLY, t->p[P_ALLOC] = 0, t->p[P_VINT] = (int16_t)vint;
    wav_hdr(f, N * CTL);
    for (b = 0; b < N; b++) {
        int32_t o[2 * CTL];
        for (i = 0; i < (chord ? 4u : vint > 10 ? 1u : 3u); i++) {
            uint32_t at = 10u + (chord ? 0u : i * S * 26u / 10u), to = at + (vint > 10 ? S * 10u : chord ? S * 6u : S * 24u / 10u);
            if (b == at)
                trk_note_on(t, chord ? CH[i] : 57u, 96);
            if (b == to)
                trk_note_off(t, chord ? CH[i] : 57u);
        }
        if (vint > 10)
            t->p[P_VINT] = (int16_t)turned(b, S);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++)
            put16(f, o[i]);
    }
    return fclose(f) != 0;
}

#ifndef VINT_NO_MAIN
int main(int argc, char **argv)
{
    uint32_t e, pi, n = 0;
    if (argc >= 6 && !strcmp(argv[1], "wav"))
        return wav((uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]), atoi(argv[4]), argv[5], argc > 6);
    if (argc >= 6 && !strcmp(argv[1], "hold"))           /* hold ENGINE PRESET VINT FILE [CHORD] */
        return hold((uint32_t)atoi(argv[2]), (uint32_t)atoi(argv[3]), atoi(argv[4]), argv[5], argc > 6);
    numbers();
    stored();
    for (e = 0; e < NENGINES; e++) {
        const engine_t *en = ENGINES[e];
        if (ENG_LACK(e) || ENG_HIDDEN(e) || en == &ENG_RETIRED || !en->npresets)
            continue;
        for (pi = 0; pi < 3u && pi < en->npresets; pi++, n++) {
            res_t a = child(e, pi, 0, 0), b = child(e, pi, 10, 0), c = child(e, pi, 10, 8);
            double db = a.rms > 0 && b.rms > 0 ? 20 * log10(b.rms / a.rms) : 0;
            printf("%-8s %u  level at 10 %+.2f dB, peak %6d -> %6d%s%s\n", en->name, pi, db, a.peak, b.peak, c.lent ? "  two cores" : "",
                   a.hash == b.hash ? (a.peak ? "  THE SAME" : "  silent here") : "");
            CHECK(a.hash && b.hash && c.hash, "%s %u: a crash", en->name, pi);
            CHECK(b.hash == c.hash, "%s %u: over the two cores it is another", en->name, pi);
            CHECK(!a.peak || a.hash != b.hash, "%s %u: VINTAGE does nothing", en->name, pi);
            CHECK(fabs(db) < 2.5, "%s %u: %+.1f dB", en->name, pi, db);
        }
    }
    printf("VINTAGE: %u sounds: %s\n", n, fails ? "FAIL" : "PASS");
    return fails != 0;
}
#endif
