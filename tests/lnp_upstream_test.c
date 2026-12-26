/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: two Felucca sound fixes that SLOOP 2.8.5 already carries in its own way, checked so they stay:
 *   - Felucca #321 (1.8.3): TRIO retriggered in its release kept no filter state and clicked. SLOOP keeps the
 *     filter (voice.c voice_start, the ENG_TRIO branch; LIVEnPERF 1.1: ENG_CHIP's, TRIO inside CHIP): a retrigger's first samples may not step more than the
 *     same samples with no retrigger, plus a quarter of the steady signal's largest step (unkept: ~17x that).
 *   - Felucca-Engines #4 (Felucca 1.8.4): LOFI's tone filter multiply overflowed 32 bits when WAVE changed under a
 *     sounding note. SLOOP clamps the difference to +-65535 (eng_lofi.c): every CHIP, WAVE switched each block,
 *     DUTY and TONE at both ends, built with UBSan for signed overflow (run_tests.sh: no recovery). */
#define main hostsim_main
#include "hostsim.c"
#undef main

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_upstream: FAIL " __VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("lnp_upstream: ok   " __VA_ARGS__); printf("\n"); } } while (0)

static int32_t iabs(int32_t x) { return x < 0 ? -x : x; }

static void trio_retrigger(void)
{
    track_t *t = &trk[0];
    voice_t *v = &t->v[0];
    vmod_t m;
    int32_t a[CTL], b[CTL], steady = 0, jump, last, own;
    uint32_t i, k;
    host_tracks_init();
    host_preset(t, ENGI_CHIP, CHIP_TRIO0);               /* TRIO, in CHIP (LIVEnPERF 1.1: its FAT BASS) */
    t->p[P_E5] = 64;                                     /* the filter about half open, little resonance */
    t->p[P_E6] = 10;
    memset(&m, 0, sizeof m);
    m.pitch16 = 48 * 16;
    m.inc = pitch_inc(48 * 16);
    m.amp0 = m.amp1 = m.envq15 = 32767;
    m.shape = 64 << 8;
    voice_start(t, v, 48, 100, 0);
    for (k = 0; k < 250u; k++) {
        memset(a, 0, sizeof a);
        ENG_CHIP.render(t, v, a, CTL, &m);
        if (k >= 200u)
            for (i = 1; i < CTL; i++)
                if (iabs(a[i] - a[i - 1]) > steady)
                    steady = iabs(a[i] - a[i - 1]);
    }
    last = a[CTL - 1];
    v->gate = 0;
    v->stage = 4;                                        /* in its release */
    {                                                    /* the same block with no retrigger: the signal's own steps */
        voice_t keep = *v;
        int32_t c[CTL] = {0};
        ENG_CHIP.render(t, v, c, CTL, &m);
        own = iabs(c[0] - last);
        for (i = 1; i < 8u; i++)
            if (iabs(c[i] - c[i - 1]) > own)
                own = iabs(c[i] - c[i - 1]);
        *v = keep;
    }
    voice_start(t, v, 48, 100, 0);                       /* the retrigger */
    memset(b, 0, sizeof b);
    ENG_CHIP.render(t, v, b, CTL, &m);
    jump = iabs(b[0] - last);
    for (i = 1; i < 8u; i++)
        if (iabs(b[i] - b[i - 1]) > jump)
            jump = iabs(b[i] - b[i - 1]);
    CHECK(steady > 0 && jump <= own + steady / 4, "Felucca #321: TRIO retriggered in its release: jump %d (the same "
          "samples with no retrigger %d, steady step %d)", jump, own, steady);
}

static void lofi_wave_change(void)
{
    track_t *t = &trk[1];
    uint32_t chip, b, i, d, tone, peak = 0;
    for (chip = 0; chip < 5u; chip++)
        for (d = 0; d < 2u; d++)
            for (tone = 0; tone < 2u; tone++) {
                host_tracks_init();
                host_preset(t, ENGI_CHIP, 0);            /* LOFI, in CHIP (ENGINES[3]) */
                t->p[P_E0] = (int16_t)chip;
                t->p[P_E2] = d ? 127 : 0;                /* DUTY */
                t->p[P_E7] = tone ? 127 : 0;             /* TONE */
                trk_note_on(t, 36, 127);
                trk_note_on(t, 60, 127);
                for (b = 0; b < 200u; b++) {
                    int32_t out[CTL] = {0};
                    t->p[P_E1] = (int16_t)((b * 3u + chip) % 5u);   /* WAVE, every block, under the notes */
                    track_render(t, out, CTL);
                    for (i = 0; i < CTL; i++)
                        if ((uint32_t)iabs(out[i]) > peak)
                            peak = (uint32_t)iabs(out[i]);
                }
            }
    CHECK(peak > 0 && peak < 1000000u, "Felucca-Engines #4: LOFI, WAVE switched under 2 notes, every CHIP, DUTY / TONE "
          "at both ends: no overflow (peak %u)", peak);
}

int main(void)
{
    trio_retrigger();
    lofi_wave_change();
    printf(fails ? "lnp_upstream: FAILED\n" : "lnp_upstream: ok\n");
    return fails != 0;
}
