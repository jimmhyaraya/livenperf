/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF Yei Edition 0.6: J-CZ1's engine (shared/engines/je_cz1.c) on the host.
 *   CZ-1  the oscillator against the sound chip's published arithmetic (the uPD933 as MAME's upd933.cpp documents it:
 *         the transfer functions with their divisions, the chip's own cosine table, the windows, the volume before
 *         the centring), written out here on its own: every wave at four DCW values, a wave pair under one window,
 *         sample for sample from the voice's own phase and through its AC coupling (the engine multiplies by
 *         reciprocals and reads Felucca's sine table: within 1 % RMS)
 *   CZ-2  the pitch's limit on DCW: a high note at DCW 127 is the wave at the limit, not brighter
 *   CZ-3  the DCA: the attack a line in dB (a quarter of it is 19.6 dB), a release that ends the voice, a voice
 *         held at SUS 0 stays (silent) and ends with its key
 *   CZ-4  the DCW envelope: its own A D S R or the amp's; ENV opens DCW with it (brighter in the attack's peak)
 *   CZ-5  a sound stored before 0.7 (OP ENV / OP LEVEL at their defaults): one line, the DCW envelope the amp's;
 *         the engine's descriptors keep TP's defaults and stay inside TP's ranges; every factory value in them
 *   CZ-6  no clicks: a wave change, RING / NOISE on, DCW jumping 0 -> 127 on a held note (the largest step against
 *         the sound's own)
 *   CZ-7  line 2, RING, NOISE, SUB, FOLD, the pitch envelope: each sounds, changes the sound, stays in the headroom
 *   CZ-8  the output has no DC (a narrow pulse rests at its floor in the chip: AC-coupled here as the instrument's
 *         output); a fast release of it ends without a step (the blocker's tail rings out before the voice ends)
 *   CZ-9  the output's treble (0.6.4, CZ_HW): every factory sound's, 10 and 15 kHz against the instrument's circuits
 *         (a 40 kHz hold and a 17.1 kHz pole); a sound stored before has none of it
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_cz_test tests/yei_cz_test.c -lm */
#define JR_HOST 1
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CK(c, ...) do { int ok_ = (c); printf("yei cz: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)

static track_t *T0;
static void init(const int8_t e[8], int a, int d, int s, int r)
{
    track_t *t = T0 = &trk[0];
    uint32_t i;
    host_tracks_init();
    for (i = 0; i < NTRK; i++)                          /* (one process for every case: no voice left over) */
        memset(trk[i].v, 0, sizeof trk[i].v);
    host_preset(t, ENGI_PHASE, 23);                     /* Init */
    for (i = 0; i < P_E0; i++)
        t->p[i] = TP[i].def;                            /* (the OP ENV / OP LEVEL values too: as a stored sound's) */
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = e[i];
    t->p[P_ATK] = (int16_t)a;
    t->p[P_DEC] = (int16_t)d;
    t->p[P_SUS] = (int16_t)s;
    t->p[P_REL] = (int16_t)r;
    t->p[P_VOICE] = V_POLY;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
}
static void block(int32_t *b)
{
    memset(b, 0, CTL * sizeof(int32_t));
    engine_block(T0);
    track_render(T0, b, CTL);
}
static voice_t *sounding(void)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (T0->v[i].active)
            return &T0->v[i];
    return 0;
}
static uint32_t nactive(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += T0->v[i].active != 0;
    return n;
}

/* ---- the chip, as published: a line's 12-bit sample at pos (11 bits) and dcw (10 bits) ---- */
static int ref_cos[0x800];
static int ref_u12(int wave, int win, unsigned pos, unsigned dcw)
{
    unsigned pivot = 0x400u - dcw, phase = 0, window = 0;
    int sample;
    switch (wave) {
    case 0: phase = pos < pivot ? pos * 0x400u / pivot : 0x400u + (pos - pivot) * 0x400u / (0x800u - pivot); break;
    case 1: phase = ((pos & 0x3ffu) < pivot ? (pos & 0x3ffu) * 0x400u / pivot : 0x3ffu) | (pos & 0x400u); break;
    case 2: phase = pos < pivot * 2u ? pos * 0x800u / (pivot * 2u) : 0x7ffu; break;
    case 3: phase = pos < pivot ? pos * 0x800u / pivot : (pos - pivot) * 0x800u / (0x800u - pivot); break;
    case 4: phase = pos < 0x400u ? pos : pos < pivot + 0x400u ? 0x400u + (pos & 0x3ffu) * 0x400u / pivot : 0x7ffu; break;
    default: phase = (pos + ((pos * dcw) >> 6)) & 0x7ffu; break;
    }
    if (win == 1)
        window = pos;
    else if (win == 2) {
        window = (pos & 0x3ffu) * 2u;
        if (pos < 0x400u)
            window ^= 0x7feu;
    } else if (win == 3 && pos >= 0x400u)
        window = (pos & 0x3ffu) * 2u;
    sample = ref_cos[phase & 0x7ffu];
    if (window)
        sample = sample * (int)(0x800u - window) / 0x800;
    return sample;
}
static int ref_tf(int w) { return w > 5 ? 5 : w; }
static int ref_win(int w1, int w2) { return w1 >= 5 ? w1 - 4 : w2 >= 5 ? w2 - 4 : 0; }

/* a held note of the waves w1 / w2 (panel numbers, w2 < 0: none) at DCW d: the engine's blocks against the chip's
 * samples from the voice's own phase; -> the RMS error over the RMS signal, the DCW it played through *used */
static double against_chip(int w1, int w2, int d, int note, unsigned *used)
{
    const int8_t e[8] = {(int8_t)w1, (int8_t)(w2 < 0 ? 0 : w2 + 1), (int8_t)d, 0, 0, 0, 0, 0};
    int32_t b[CTL];
    double se = 0, ss = 0;
    uint32_t f, i;
    voice_t *v;
    if (w2 < 0)
        w2 = w1;
    init(e, 0, 0, 127, 0);
    trk_note_on(T0, (uint32_t)note, 100);
    for (f = 0; f < 600u; f++) {
        uint32_t ph0, half, lim;
        int32_t a0, x1, y;
        v = sounding();
        ph0 = v ? v->ph[0] : 0;
        a0 = v ? v->env_out : 0;
        x1 = v ? v->s[4] : 0;                           /* the voice's AC coupling: its state as the block starts */
        y = v ? v->s[5] : 0;
        block(b);
        v = sounding();
        if (f < 300u || !v || a0 != v->env_out)
            continue;                                   /* (the level and DCW settled) */
        half = (v->ph[0] - ph0) / CTL;
        lim = cz_lim(half * 2u);
        *used = (unsigned)d * 8u > lim ? lim : (unsigned)d * 8u;
        for (i = 0; i < CTL; i++) {
            uint32_t ph = ph0 + i * half;
            int w = ph >> 31 ? w2 : w1, vol = a0 >> 2;
            int u = ref_u12(ref_tf(w), ref_win(w1, w2), (ph >> 20) & 0x7ffu, *used);
            int x = (((u * vol) >> 12) - (vol >> 1)) * 12;
            y += ((x - x1) << 8) - (y >> 9);            /* (the output's AC coupling, ~14 Hz) */
            x1 = x;
            x = y >> 8;
            se += (double)(b[i] - x) * (b[i] - x);
            ss += (double)x * x;
        }
    }
    return ss > 0 ? sqrt(se / ss) : 9.0;
}

static double rms_of(const int32_t *b, uint32_t n)
{
    double s = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        s += (double)b[i] * b[i];
    return sqrt(s / n);
}
/* the share of a stretch's power above its 8th harmonic or so: a first difference against the signal (brightness) */
static double bright_of(const int32_t *x, uint32_t n)
{
    double d = 0, s = 0;
    uint32_t i;
    for (i = 1; i < n; i++) {
        d += (double)(x[i] - x[i - 1]) * (x[i] - x[i - 1]);
        s += (double)x[i] * x[i];
    }
    return s > 0 ? sqrt(d / s) : 0;
}
static int32_t big[FS * 2];
static uint32_t render(uint32_t blocks)                /* into big[], -> samples */
{
    uint32_t f;
    for (f = 0; f < blocks && (f + 1u) * CTL <= NELEM(big); f++)
        block(big + f * CTL);
    return f * CTL;
}
static int32_t max_step(const int32_t *x, uint32_t n)
{
    int32_t m = 0;
    uint32_t i;
    for (i = 1; i < n; i++) {
        int32_t d = x[i] - x[i - 1];
        m = d > m ? d : -d > m ? -d : m;
    }
    return m;
}
static int32_t peak_of(const int32_t *x, uint32_t n)
{
    int32_t m = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        m = x[i] > m ? x[i] : -x[i] > m ? -x[i] : m;
    return m;
}

int main(void)
{
    static const char *const WN[8] = {"SAW", "SQR", "PLS", "DSIN", "SPLS", "RSAW", "RTRI", "RTRP"};
    static const int DC[4] = {0, 40, 90, 120};
    uint32_t i, n;
    unsigned used = 0;
    int w, k;
    for (i = 0; i < 0x800u; i++)
        ref_cos[i] = (int)(0xfff * (1 - cos(2.0 * M_PI * i / 0x7ff)) / 2);
    {   /* CZ-1 */
        double worst = 0, e;
        int ww = 0, wd = 0;
        for (w = 0; w < 8; w++)
            for (k = 0; k < 4; k++) {
                e = against_chip(w, -1, DC[k], 45, &used);
                if (e > worst)
                    worst = e, ww = w, wd = DC[k];
            }
        CK(worst < 0.01, "CZ-1 the 8 waves x DCW 0 40 90 120 against the chip's arithmetic: worst %.2f %% RMS (%s at %d)",
           worst * 100, WN[ww], wd);
        e = against_chip(0, 5, 90, 45, &used);          /* SAW / RSAW: the saw window on both cycles */
        CK(e < 0.01, "CZ-1 a wave pair (SAW / RSAW) alternates by the cycle under the resonant one's window: %.2f %%", e * 100);
        e = against_chip(3, 1, 70, 57, &used);
        CK(e < 0.01, "CZ-1 a wave pair (DSIN / SQR): %.2f %%", e * 100);
    }
    {   /* CZ-2 */
        double e = against_chip(0, -1, 127, 96, &used);
        CK(e < 0.01 && used < 1016u && used > 0u, "CZ-2 C7 at DCW 127: the pitch's limit (DCW %u of 1016) and still the chip's wave: %.2f %%",
           used, e * 100);
        e = against_chip(2, -1, 127, 33, &used);
        CK(e < 0.01 && used >= 1008u, "CZ-2 A1 at DCW 127: the whole range (DCW %u), the narrowest pulse: %.2f %%", used, e * 100);
    }
    {   /* CZ-3: ATK 64 = 103.7 ms = 143 blocks; the level a line in dB: 13 octaves over the attack */
        const int8_t e[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        double r50, r75, r100;
        uint32_t held, freed = 0;
        init(e, 64, 60, 127, 50);
        trk_note_on(T0, 69, 100);
        n = render(72);
        r50 = rms_of(big + n - 4 * CTL, 4 * CTL);
        n = render(36);
        r75 = rms_of(big + n - 4 * CTL, 4 * CTL);
        n = render(60);
        r100 = rms_of(big + n - 4 * CTL, 4 * CTL);
        CK(r75 / r50 > 7.0 && r75 / r50 < 13.0 && r100 / r75 > 7.0 && r100 / r75 < 13.0,
           "CZ-3 the attack is a line in dB: x%.1f over its third quarter, x%.1f over its last (9.5: 19.6 dB)", r75 / r50, r100 / r75);
        trk_note_off(T0, 69);
        for (i = 0; i < 400u && nactive(); i++)
            render(1);
        CK(i > 60u && i < 140u, "CZ-3 the release (REL 50: 40 dB in 38 ms) ends the voice: %u blocks (78 dB: ~100)", i);
        init(e, 0, 40, 0, 40);
        trk_note_on(T0, 69, 100);
        render(1378);                                   /* a second held at SUS 0 */
        held = nactive();
        n = render(4);
        held += peak_of(big, n) != 0;                   /* (silent) */
        trk_note_off(T0, 69);
        for (i = 0; i < 100u && nactive(); i++)
            render(1), freed = i;
        CK(held == 1u && !nactive(), "CZ-3 held at SUS 0: silent, the voice kept; it ends with the key (%u blocks)", freed);
    }
    {   /* CZ-4: DCW 0, ENV 127; the amp sustains at once. The DCW envelope: its own (a 100 ms decay to 0) or the amp's */
        const int8_t e[8] = {0, 0, 0, 127, 0, 0, 0, 0};
        double b0, b1, c0, c1;
        init(e, 0, 0, 127, 20);
        T0->p[CZ_DLINK] = 0;
        T0->p[CZ_DA] = 0, T0->p[CZ_DD] = 64, T0->p[CZ_DS] = 0, T0->p[CZ_DR] = 0;
        trk_note_on(T0, 45, 100);
        n = render(600);
        b0 = bright_of(big + 8 * CTL, 16 * CTL);
        b1 = bright_of(big + n - 16 * CTL, 16 * CTL);
        init(e, 0, 0, 127, 20);                         /* (the amp's: full for as long as the key is down) */
        trk_note_on(T0, 45, 100);
        n = render(600);
        c0 = bright_of(big + 8 * CTL, 16 * CTL);
        c1 = bright_of(big + n - 16 * CTL, 16 * CTL);
        CK(b0 > 2.0 * b1 && c1 > 3.0 * b1 && c0 > 0.7 * c1 && c0 < 1.4 * c1,
           "CZ-4 the DCW envelope: its own (bright %.3f -> %.3f, a sine) or the amp's (%.3f -> %.3f)", b0, b1, c0, c1);
    }
    {   /* CZ-5 */
        const int8_t e[8] = {0, 0, 60, 64, 0, 0, 0, 0};
        uint32_t id, bad = 0, pi;
        init(e, 0, 64, 127, 30);
        for (id = 0; id < P_E0; id++) {
            const param_desc_t *d = cz_desc(id);
            if (d)
                bad += d->def != TP[id].def || d->min < TP[id].min || d->max > TP[id].max;
        }
        CK(!bad && !((cz_sig(T0->p) - 1) >> 9 & 1) && T0->p[CZ_DLINK] >= 64,
           "CZ-5 a sound stored before 0.7: one line, the DCW envelope the amp's; the descriptors keep TP's defaults and ranges");
        bad = 0;
        for (pi = 0; pi < ENG_PHASE.npresets; pi++) {
            host_tracks_init();
            host_preset(T0, ENGI_PHASE, pi);
            yei_preset_x(T0->p, ENGI_PHASE, pi);
            for (id = 0; id < P_E0; id++) {
                const param_desc_t *d = param_desc_of(ENGI_PHASE, id);
                bad += T0->p[id] < d->min || T0->p[id] > d->max;
            }
            for (id = 0; id < 8u; id++)
                bad += T0->p[P_E0 + id] < ENG_PHASE.edit[id].min || T0->p[P_E0 + id] > ENG_PHASE.edit[id].max;
        }
        CK(!bad && ENG_PHASE.npresets == 64u, "CZ-5 the 64 factory sounds: every value inside J-CZ1's ranges");
    }
    {   /* CZ-6: the sound's own largest step, then the change's */
        static const struct { const char *what; uint8_t id; int16_t from, to; } C[5] = {
            {"WAVE SAW -> SQR", P_E0, 0, 1}, {"WAVE SAW -> RES SAW", P_E0, 0, 5}, {"RING on", P_E5, 0, 1},
            {"NOISE on", P_E5, 0, 2}, {"DCW 0 -> 127 at once", P_E2, 0, 127}};
        for (k = 0; k < 5; k++) {
            const int8_t e[8] = {0, 0, 100, 0, 0, 0, 0, 0};
            int32_t own, own2, jump;
            init(e, 0, 0, 127, 20);
            T0->p[C[k].id] = C[k].from;
            if (C[k].id == P_E2)
                T0->p[P_E2] = 0;
            trk_note_on(T0, 57, 100);
            n = render(400);
            own = max_step(big + 100 * CTL, n - 100 * CTL);
            T0->p[C[k].id] = C[k].to;
            n = render(40);
            jump = max_step(big, n);
            n = render(400);
            own2 = max_step(big + 100 * CTL, n - 100 * CTL);
            if (own2 > own)
                own = own2;
            CK(jump <= own + own / 4, "CZ-6 %-22s the largest step %6d, the sound's own %6d (x%.2f)", C[k].what, jump, own,
               own ? (double)jump / own : 0.0);
        }
    }
    {   /* CZ-7 */
        static const struct { const char *what; uint8_t id; int16_t v; } C[8] = {
            {"DETUNE 10 (line 2)", P_E4, 10}, {"LINE 2 PITCH +12", CZ_L2P, 12}, {"LINE 2 WAVE SQR", CZ_L2W, 2},
            {"RING", P_E5, 1}, {"NOISE", P_E5, 2}, {"SUB 80", P_E6, 80}, {"FOLD 80", P_E7, 80}, {"PITCH ENV 40", CZ_PA, 40}};
        const int8_t e[8] = {0, 0, 80, 0, 0, 0, 0, 0};
        static int32_t plain[FS / 2];
        uint32_t m;
        init(e, 0, 0, 127, 20);
        trk_note_on(T0, 57, 100);
        m = render(600);
        memcpy(plain, big, m * sizeof(int32_t));
        for (k = 0; k < 8; k++) {
            double df = 0;
            init(e, 0, 0, 127, 20);
            if (C[k].id == P_E5)
                T0->p[P_E4] = 10;                       /* (RING / NOISE with a detuned line 2) */
            if (C[k].id == CZ_PA)
                T0->p[CZ_PT] = 80;
            T0->p[C[k].id] = C[k].v;
            trk_note_on(T0, 57, 100);
            n = render(600);
            for (i = 0; i < n && i < m; i++)
                df += fabs((double)big[i] - plain[i]);
            CK(peak_of(big, n) > 2000 && peak_of(big, n) < 4 * 32768 && df / n > 200.0,
               "CZ-7 %-20s sounds (peak %6d), differs from the plain wave (%.0f a sample)", C[k].what, peak_of(big, n), df / n);
        }
    }
    {   /* CZ-8 */
        const int8_t e[8] = {2, 0, 120, 0, 0, 0, 0, 0};  /* a narrow pulse */
        double dc = 0;
        int32_t own, tail;
        uint32_t m;
        init(e, 0, 0, 127, 0);
        trk_note_on(T0, 45, 100);
        n = render(1200);
        for (i = n - 8820u; i < n; i++)
            dc += big[i];
        own = max_step(big + 600 * CTL, n - 600 * CTL);
        trk_note_off(T0, 45);
        for (m = 0; m < 400u && nactive(); m++)
            render(1), memcpy(big + FS + m * CTL, big, CTL * sizeof(int32_t));
        tail = max_step(big + FS, m * CTL);
        CK(fabs(dc / 8820.0) < 60.0 && m > 4u && m < 300u && tail <= own && abs(big[FS + m * CTL - 1]) < 80,
           "CZ-8 a narrow pulse: DC %.1f of 49152; REL 0: %u blocks to the end, its last sample %d, no step (%d, the sound's %d)",
           dc / 8820.0, m, big[FS + m * CTL - 1], tail, own);
    }
    {   /* CZ-9: a saw at A2 (110 Hz), harmonics 1 .. 160, with the treble's law and without */
        const int8_t e[8] = {0, 0, 127, 0, 0, 0, 0, 0};
        static double l[2][161];
        double e10 = 0, e15 = 0, w10 = 0, w1 = 0;
        int h, all = 1;
        for (k = 0; k < 2; k++) {
            init(e, 0, 0, 127, 0);
            T0->p[CZ_HW] = (int16_t)k;
            trk_note_on(T0, 45, 100);
            render(100);
            n = render(1300);
            for (h = 1; h <= 160; h++) {
                double re = 0, im = 0, a = 2.0 * M_PI * 110.0 * h / FS;
                for (i = 0; i < n; i++) {
                    double wd = 0.5 - 0.5 * cos(2.0 * M_PI * i / n);
                    re += big[i] * wd * cos(a * i), im += big[i] * wd * sin(a * i);
                }
                l[k][h] = 10.0 * log10(re * re + im * im + 1.0);
            }
        }
        for (h = 1; h <= 145; h++) {                    /* .. to 16 kHz: the difference against the circuits' */
            double fq = 110.0 * h, x = M_PI * fq / 40000.0;
            double ref = 20.0 * log10(sin(x) / x) - 10.0 * log10(1.0 + (fq / 17100.0) * (fq / 17100.0));
            double d = l[1][h] - l[0][h];
            if (h == 1) w1 = d;
            if (h == 91) e10 = d;
            if (h == 136) e15 = d;
            if (fabs(d - ref) > w10) w10 = fabs(d - ref);
        }
        for (k = 0; k < (int)NELEM(CZ_X); k++) {
            int16_t q[P_COUNT] = {0};
            cz_preset_x(q, (uint32_t)k, 0);
            all &= q[CZ_HW] == 1;
        }
        CK(fabs(w1) < 0.05 && fabs(e10 + 2.2) < 0.3 && fabs(e15 + 4.6) < 0.8 && w10 < 1.0 && all && !TP[CZ_HW].def,
           "CZ-9 the treble: %.2f dB at 110 Hz, %.1f at 10 kHz (the circuits' -2.2), %.1f at 15 kHz (-4.6), within %.1f dB to 16 kHz; every preset", w1,
           e10, e15, w10);
    }
    printf("yei cz: %s (%d FAIL)\n", fails ? "FAIL" : "all ok", fails);
    return fails != 0;
}
