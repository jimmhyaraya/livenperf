/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.6 (QA, TONE-01): the track's FILTER (TONE) to the right is a high-pass; at its low cutoffs it kept a fixed
 * value after a sound, and the track's last block cut it to 0: a tick after every note. Every TONE 1..63, four notes: once
 * the sound is over, no step over 6 LSB between two samples; and a note played again anywhere in the tail starts without
 * a step larger than from silence. Then with every INSERT on every
 * engine (SV26-05), TONE turned in the tail (SV26-06) and under a held note. Exit status: the number of failed checks. */
#include "editor_host.c"

static int fails;
static void check(int ok, const char *what)
{
    printf("tone: %-100s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}
static int32_t last;
static int32_t blk(void)                                /* a block: its largest step */
{
    static int32_t o[2u * CTL];
    int32_t d, m = 0;
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < CTL; i++)
        d = o[2u * i] - last, d = d < 0 ? -d : d, m = d > m ? d : m, last = o[2u * i];
    return m;
}
static track_t *start(int32_t tone)
{
    track_t *t = TSEL;
    uint32_t i;
    host_preset(t, 0, 5);
    t->p[P_E0] = 3, t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0, t->p[P_E4] = 127, t->p[P_E5] = t->p[P_E6] = 0;
    t->p[P_ED_FX] = t->p[P_ED_FLT] = t->p[P_ATK] = 0, t->p[P_SUS] = 127, t->p[P_REL] = 10;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_VOICE] = V_POLY, t->p[P_LEVEL] = 100, t->p[P_PAN] = 0, t->p[P_TFLT] = (int16_t)tone;
    for (i = 0; i < 400u; i++)
        blk();
    return t;
}
int main(void)
{
    static const uint8_t NOTE[4] = { 36, 45, 52, 60 };
    int32_t tone, worst = 0, wt = 0, over = 0, ot = 0;
    uint32_t k, i, g;
    char s[120];
    host_tracks_init();
    for (tone = 1; tone <= 63; tone++)
        for (k = 0; k < 4u; k++) {
            track_t *t = start(tone);
            trk_note_on(t, NOTE[k], 110);
            for (i = 0; i < 200u; i++)
                blk();
            trk_note_off(t, NOTE[k]);
            for (i = 0; i < 700u; i++) {
                int32_t d = blk();
                if (t->tail <= 8u && d > worst)         /* (the voices over, the track's last blocks and after) */
                    worst = d, wt = tone;
            }
        }
    sprintf(s, "after the sound, the largest step: %ld (TONE %ld)", (long)worst, (long)wt);
    check(worst <= 6, s);
    /* (QA, RUIDO-03) to the left too: the low-pass kept a value after the note, cut by the track's last block */
    for (worst = 0, tone = -63; tone <= -1; tone++)
        for (k = 0; k < 4u; k++) {
            track_t *t = start(tone);
            trk_note_on(t, NOTE[k], 110);
            for (i = 0; i < 200u; i++)
                blk();
            trk_note_off(t, NOTE[k]);
            for (i = 0; i < 700u; i++) {
                int32_t d = blk();
                if (t->tail <= 8u && d > worst)
                    worst = d, wt = tone;
            }
        }
    sprintf(s, "to the left, after the sound, the largest step: %ld (TONE %ld)", (long)worst, (long)wt);
    check(worst <= 6, s);
    for (tone = 1; tone <= 40; tone += 13) {
        int32_t in = 0, rest = 0;
        for (g = 1; g < 260u; g += 7u) {
            track_t *t = start(tone);
            int32_t m = 0, d;
            uint32_t vend = 0, full;
            trk_note_on(t, 36, 110);
            for (i = 0; i < 200u; i++)
                blk();
            full = t->tail;
            trk_note_off(t, 36);
            for (i = 0; i < 400u && (i < g || !vend); i++) {   /* (g blocks after its last voice) */
                blk();
                if (!vend && t->tail && t->tail < full)
                    vend = 1, i = 0;
            }
            trk_note_on(t, 36, 110);
            for (i = 0; i < 60u; i++)
                d = blk(), m = d > m ? d : m;
            if (g < 170u)
                in = m > in ? m : in;                   /* in the tail (160 blocks) */
            else
                rest = m > rest ? m : rest;             /* from silence, at any phase */
        }
        if (in - rest > over)
            over = in - rest, ot = tone;
    }
    sprintf(s, "a note again in the tail: its step at most %ld over one from silence (TONE %ld)", (long)over, (long)ot);
    check(over <= 12, s);
    /* SV26-05: every INSERT with it; SV26-06: TONE turned in the tail, over the centre too; and under a held note (its state
     * is not the fade's): no step past the held note's own */
    for (worst = 0, k = 1; k < NELEM(N_ITYPE); k++)
        for (g = 0; g < NENGINES; g++) {
            track_t *t;
            if (ENGINES[g] == &ENG_RETIRED || g == ENGI_SAMPLE || g == ENGI_SLICE)
                continue;
            t = start(30);
            host_preset(t, g, k % ENGINES[g]->npresets);
            t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0, t->p[P_TFLT] = 30, t->p[P_LEVEL] = 100;
            t->p[P_REL] = (int16_t)(t->p[P_REL] > 40 ? 40 : t->p[P_REL]);
            t->p[P_ITYPE] = (int16_t)k, t->p[P_IA] = 80, t->p[P_IB] = 90, t->p[P_IC] = 100, t->p[P_IMIX] = 127;
            trk_note_on(t, 48, 100), trk_note_on(t, 60, 100);
            for (i = 0; i < 300u; i++)
                blk();
            trk_note_off(t, 48), trk_note_off(t, 60);
            for (i = 0; i < 3000u; i++) {
                int32_t d = blk();
                if (t->tail <= 8u && d > worst)
                    worst = d, wt = (int32_t)(k * 100u + g);
            }
        }
    sprintf(s, "with an INSERT, the largest step after: %ld (TYPE x 100 + engine %ld)", (long)worst, (long)wt);
    check(worst <= 12, s);
    for (over = 0, k = 0; k < 6u; k++)
        for (g = 1; g < 200u; g += 6u) {
            static const int8_t FR[6] = { 20, 20, 0, -20, 50, 0 }, TO[6] = { 0, -20, 20, 20, 1, 60 };
            track_t *t = start(FR[k]);
            int32_t ref = 0, m = 0, d;
            uint32_t full;
            trk_note_on(t, 36, 110);
            for (i = 0; i < 200u; i++)
                d = blk(), ref = i > 60u && d > ref ? d : ref;
            full = t->tail;
            trk_note_off(t, 36);
            for (i = 0; i < 400u && t->tail == full; i++)
                blk();
            for (i = 0; i < g; i++)
                blk();
            t->p[P_TFLT] = TO[k];
            for (i = 0; i < 400u; i++)
                d = blk(), m = d > m ? d : m;
            if (m - ref / 4 > over)
                over = m - ref / 4, ot = (int32_t)(k * 1000u + g);
        }
    sprintf(s, "TONE turned in the tail: its step at most %ld over a quarter of the note's (case x 1000 + block %ld)", (long)over, (long)ot);
    check(over <= 200, s);                              /* (568 before; 162: from 50 to 1 at once, the filter opening) */
    for (over = 0, k = 0; k < 2u; k++) {
        track_t *t = start(k ? 0 : -20);
        int32_t ref = 0, m = 0, d;
        trk_note_on(t, 36, 110);
        for (i = 0; i < 200u; i++)
            d = blk(), ref = i > 60u && d > ref ? d : ref;
        t->p[P_TFLT] = 20;
        for (i = 0; i < 100u; i++)
            d = blk(), m = d > m ? d : m;
        over = m - ref > over ? m - ref : over;
    }
    sprintf(s, "TONE turned to the right under a held note: its step at most %ld over the note's", (long)over);
    check(over <= 40, s);
    /* SV26-07: MUTE in the tail or (g 1, Auditor) with the key still held, off 2 s later: nothing of the old sound; and the track at rest by then */
    for (worst = 0, tone = 10; tone <= 60; tone += 10)
        for (g = 1; g < 160u; g += 9u) {
            track_t *t = start(tone);
            uint32_t full;
            trk_note_on(t, 36, 110);
            for (i = 0; i < 200u; i++)
                blk();
            full = t->tail;
            if (g == 1u) {
                t->p[P_MUTE] = 1;
                for (i = 0; i < 100u; i++)
                    blk();
            }
            trk_note_off(t, 36);
            for (i = 0; i < 400u && t->tail == full; i++)
                blk();
            for (i = 0; i < g; i++)
                blk();
            t->p[P_MUTE] = 1;
            for (i = 0; i < 2700u; i++)
                blk();
            wt = t->tail > wt ? t->tail : g == 1u && tone == 10 ? t->tail : wt;
            t->p[P_MUTE] = 0;
            for (i = 0; i < 300u; i++) {
                int32_t d = blk();
                worst = d > worst ? d : worst;
            }
        }
    sprintf(s, "MUTE in the tail and off again: the largest step %ld, the tail left %ld", (long)worst, (long)wt);
    check(worst <= 6 && !wt, s);
    /* (Jim on the FM-1) J-106's RAIN PLUCK, four keys held until it has died: what is left under it, through the whole mix.
     * Its chorus left a hiss there: a mean square of 308 at this level, 6 now */
    {
        static int32_t o[2u * CTL];
        track_t *t = TSEL;
        uint64_t e = 0;
        uint32_t n = 0;
        for (i = 0; i < ENG_DCO.npresets && strcmp(ENG_DCO.presets[i].name, "RAIN PLUCK"); i++)
            ;
        host_preset(t, ENGI_DCO, i < ENG_DCO.npresets ? i : 0u);
        for (i = 0; i < 400u; i++)
            mix_block(o, CTL);
        trk_note_on(t, 48, 100), trk_note_on(t, 55, 100), trk_note_on(t, 60, 100), trk_note_on(t, 64, 100);
        for (i = 0; i < 2400u; i++) {
            mix_block(o, CTL);
            for (k = 0; i >= 1900u && k < CTL; k++)
                e += (uint64_t)((int64_t)o[2u * k] * o[2u * k]), n++;
        }
        trk_note_off(t, 48), trk_note_off(t, 55), trk_note_off(t, 60), trk_note_off(t, 64);
        sprintf(s, "RAIN PLUCK held until it has died: the mean square left under it %lu (64 at most: 8 rms)", (unsigned long)(e / n));
        check(e / n <= 64u, s);
    }
    /* (QA, RUIDO-03) GLO's FILTER with a mix past its room, then a quiet one: the mix scaled down for it (djf_sh) comes back
     * whole at once (when the states were 64 times finer, the old comparison kept it down while a note sounded) */
    {
        static int32_t o[2u * CTL];
        track_t *t = start(0);
        uint32_t up = 0, n;
        song.g[G_FILT] = -40;
        t->p[P_LEVEL] = 127;
        for (k = 0; k < 8u; k++)
            trk_note_on(t, 36u + 4u * k, 127);
        for (i = 0; i < 400u; i++)
            mix_block(o, CTL), up = djf_sh > up ? djf_sh : up;
        for (k = 0; k < 8u; k++)
            trk_note_off(t, 36u + 4u * k);
        for (i = 0; i < 300u; i++)
            mix_block(o, CTL);
        for (k = 0; k < 3u; k++)
            trk_note_on(t, 48u + 7u * k, 110);
        for (i = n = 0; i < 400u; i++)
            mix_block(o, CTL), n += djf_sh != 0;
        for (k = 0; k < 3u; k++)
            trk_note_off(t, 48u + 7u * k);
        sprintf(s, "GLO's FILTER: the loud mix scaled down by %lu bits, a chord within its room after it for %lu blocks of 400 (60 at most)",
                (unsigned long)up, (unsigned long)n);
        check(up && n <= 60u, s);
        trk_note_off(t, 60);
        song.g[G_FILT] = 0;
    }
    return fails;
}
