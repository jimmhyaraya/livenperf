/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya
 * Yei Edition: J-CZ1's forty tones of the instrument's own (yei_cz_book.h, tools/gen_cz_book.py) as factory sounds 25..64.
 *   K-1  the packed table read to its last byte, every RATE, LEVEL, SUSTAIN, END and value in range; no two names alike
 *   K-2  loading one leaves nothing of the sound before it, whichever that was, and an older sound after it is as ever
 *   K-3  its version kept (every knob of ENV turned), loaded again, then the factory's back: bit for bit
 *   K-4  as TONE MIX's second sound: the envelopes it has as a first one
 *   K-5  every one sounds, two octaves up and down as well, and ends after its keys
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Itests -o build/host/yei_czbook_test tests/yei_czbook_test.c -lm */
#define JR_HOST 1
#define YEI_RENDER_LIB
#include "yei_render.c"
#undef main
#define Z0 (YEI_GZ * YEI_GSIZE)
#define N0 24u
#define NBOOK 40u
static int bfails;
#define CK(c, ...) do { int ok_ = (c); printf("yei czbook: "); printf(__VA_ARGS__); printf(" %s\n", ok_ ? "ok" : "FAIL"); bfails += !ok_; } while (0)
static int16_t P0[NBOOK][P_COUNT];
static cz_tone_t Q0[NBOOK];
static int same(track_t *t, uint32_t n)
{
    return !memcmp(t->p, P0[n], sizeof P0[n]) && !memcmp(CZ_TONE(t), &Q0[n], sizeof Q0[n]);
}
static int busy(track_t *t) { uint32_t k; for (k = 0; k < NVOICE; k++) if (t->v[k].active) return 1; return 0; }
static double blk(track_t *t)
{
    int32_t b[CTL];
    double m = 0;
    uint32_t i;
    memset(b, 0, sizeof b);
    engine_block(t);
    track_render(t, b, CTL);
    for (i = 0; i < CTL; i++)
        m = fabs((double)b[i]) > m ? fabs((double)b[i]) : m;
    return m;
}
int main(void)
{
    track_t *t;
    uint32_t n, k, i, bad = 0;
    ysetup();
    t = TSEL;
    for (n = 0; n < NBOOK; n++) {
        const uint8_t *b = CZ_BOOK + CZ_BOOK_AT[n];
        uint32_t two = b[0] >> 7, l;
        const cz_tone_t *q = CZ_TONE(t);
        for (b += 7, l = 0; l <= two; l++)
            for (b += 2, k = 0; k < 3u; k++)
                b += 1u + 2u * (b[0] & 15u);
        bad += (uint32_t)(b - CZ_BOOK) != (n + 1u < NBOOK ? CZ_BOOK_AT[n + 1u] : sizeof CZ_BOOK);
        yload(Z0 + N0 + n);
        memcpy(P0[n], t->p, sizeof P0[n]), Q0[n] = *q;
        bad += !CZ_ISFULL(t->p) || t->p[CF_MIX] || t->p[P_REV] || t->p[P_DLY] || t->p[P_DIST] || t->p[P_CHOR];
        bad += two != (t->p[CF_SEL] == 2);                   /* (1+2': the one with a line 2 of its own) */
        for (k = 0; k < CZ_NENV; k++) {
            bad += q->end[k] < 1u || q->end[k] > 8u || q->sus[k] > q->end[k];
            for (i = 0; i < 8u; i++)
                bad += q->rate[k][i] > 99u || q->level[k][i] > 99u;
        }
        for (i = 0; i < P_COUNT; i++) {
            const param_desc_t *d = param_desc_of(ENGI_PHASE, i);
            bad += i < P_E0 && (t->p[i] < d->min || t->p[i] > d->max);
        }
        for (k = 0; k < N0 + n; k++)
            bad += !strcmp(PHASE_PRESETS[k].name, PHASE_PRESETS[N0 + n].name);
    }
    CK(!bad && NELEM(PHASE_PRESETS) == N0 + NBOOK, "K-1 forty tones, %u bytes: whole, in range, their names their own (%u bad)", (uint32_t)sizeof CZ_BOOK, bad);
    for (n = bad = 0; n < NBOOK; n++) {
        static const uint16_t B[5] = {YEI_GQ * YEI_GSIZE + 3u, YEI_GP * YEI_GSIZE + 1u, Z0 + 4u, 7u, YEI_GX * YEI_GSIZE};
        int16_t o[P_COUNT];
        yload(Z0 + n % N0);
        memcpy(o, t->p, sizeof o);
        yload(B[n % 5u]), yload(Z0 + N0 + n);
        bad += !same(t, n);
        yload(Z0 + N0 + (n * 7u + 3u) % NBOOK), yload(Z0 + N0 + n);
        bad += !same(t, n);
        yload(Z0 + n % N0);
        bad += memcmp(o, t->p, sizeof o) != 0 || CZ_ISFULL(t->p);
    }
    CK(!bad, "K-2 loaded after another synth's, after another tone, and an older sound after it (%u bad)", bad);
    for (n = bad = 0; n < NBOOK; n++) {
        cz_tone_t q;
        yload(Z0 + N0 + n);
        q = *CZ_TONE(t);
        for (k = 0; k < CZ_NENV; k++)
            q.rate[k][0] = (uint8_t)((q.rate[k][0] + 11u) % 100u);
        cz_tone_set((uint32_t)(t - trk), (const uint8_t *)&q);
        t->p[CF_FINE] = 33;
        bad += yei_store_save((uint16_t)(Z0 + N0 + n)) != 0;
        for (k = 0; k < 40u; k++)
            yei_store_idle();
        yload(Z0 + 2u), yload(Z0 + N0 + n);
        bad += t->p[CF_FINE] != 33 || memcmp(CZ_TONE(t), &q, sizeof q) != 0;
        yei_store_reset((uint16_t)(Z0 + N0 + n));
        yload(Z0 + N0 + n);
        bad += !same(t, n);
    }
    CK(!bad, "K-3 changed, saved, loaded, the factory's back: bit for bit (%u bad)", bad);
    for (n = bad = 0; n < NBOOK; n++) {
        const cz_part_t *z = CZ_MEM(t);
        yload(Z0 + N0 + (n + 9u) % NBOOK);
        blk(t), ycz_tmix(t, (int32_t)(1u + N0 + n), 9, 1), yei_mix_poll();
        bad += !cz_mix_on(t) || memcmp(&z->mix[z->cur - 1u].q, &Q0[n], sizeof Q0[n]) != 0 || z->mix[z->cur - 1u].p[CZ_HW] != 2;
    }
    CK(!bad, "K-4 the second sound of a TONE MIX: its own envelopes (%u bad)", bad);
    for (n = bad = 0; n < NBOOK; n++)
        for (k = 0; k < 3u; k++) {
            double m = 0;
            yload(Z0 + N0 + n);
            trk_note_on(t, 36u + k * 24u, 100);
            for (i = 0; i < 700u; i++) {
                double x = blk(t);
                m = x > m ? x : m;
            }
            trk_note_off(t, 36u + k * 24u);
            for (i = 0; i < 30000u && busy(t); i++)
                blk(t);
            if (m < 3000 || busy(t))
                bad++, printf("  %s note %u: peak %.0f%s\n", PHASE_PRESETS[N0 + n].name, 36u + k * 24u, m, busy(t) ? ", still on" : "");
        }
    CK(!bad, "K-5 every one sounds at C2 C4 C6 and ends (%u bad)", bad);
    printf("yei czbook: %s (%d FAIL)\n", bfails ? "FAILED" : "all ok", bfails);
    return bfails != 0;
}
