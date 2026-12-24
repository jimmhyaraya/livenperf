/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.6 (QA, TONE-01): the track's FILTER (TONE) to the right is a high-pass; at its low cutoffs it kept a fixed
 * value after a sound, and the track's last block cut it to 0: a tick after every note. Every TONE 1..63, four notes: once
 * the sound is over, no step over 6 LSB between two samples; and a note played again anywhere in the tail starts without
 * a step larger than from silence. Then with every INSERT on every
 * engine (SV26-05), TONE turned in the tail (SV26-06) and under a held note. Exit status: the number of failed checks. */
#include "editor_host.c"

#include <unistd.h>
#include <sys/wait.h>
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
/* (QA, 2.7) two measures that read another figure after other sounds have played (the mix's state: 0 with every engine
 * built, 50 without CHIP, 44 from a clean start): each in a process of its own, from a clean start, the one preset, the
 * build's own engines. Their limits: what 2.6 (6a7dcd53) reads this way and a quarter more */
static int32_t m_tail(int32_t *at)
{
    int32_t over, ot = 0;
    uint32_t k, i, g;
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
    *at = ot;
    return over;
}
static int32_t m_held(int32_t *at)
{
    int32_t over;
    uint32_t k, i;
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
    *at = 0;
    return over;
}
static int32_t alone(int32_t (*m)(int32_t *), int32_t *at)
{
    int32_t r[2] = {1 << 30, 0};
    int pf[2], st;
    pid_t p;
    fflush(stdout);
    if (pipe(pf) || (p = fork()) < 0)
        return r[0];
    if (!p) {
        host_tracks_init();
        r[0] = m(&r[1]);
        (void)!write(pf[1], r, sizeof r);
        _exit(0);
    }
    close(pf[1]);
    (void)!read(pf[0], r, sizeof r);
    close(pf[0]);
    waitpid(p, &st, 0);
    *at = r[1];
    return r[0];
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
    over = alone(m_tail, &ot);
    sprintf(s, "TONE turned in the tail: its step at most %ld over a quarter of the note's (case x 1000 + block %ld)", (long)over, (long)ot);
    check(over <= 72, s);                               /* (2.6, 6a7dcd53, measured this way: 58; 2.7 the same) */
    over = alone(m_held, &ot);
    sprintf(s, "TONE turned to the right under a held note: its step at most %ld over the note's", (long)over);
    check(over <= 47, s);                               /* (2.6, 6a7dcd53: 38; 2.7 the same) */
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
    /* (DevOps, 386db657) the low-pass in 32 bits again, to cost what tsvf_lp did: its precision with the states at whole steps,
     * against the same filter in floating point. A soft tone far to the left, then silence: tsvf_lp is 130 steps rms off
     * and leaves a value behind; djf_lp half a step, and nothing */
    {
        tsvf_t c;
        int32_t z[2] = {0, 0}, e[2] = {0, 0}, left = 0, y = 0;
        double d1 = 0, d2 = 0, er = 0, a1, a2, a3, ph = 0;
        tsvf_coef(&c, 30 << 8, 40);
        a1 = c.a1 / 8192.0, a2 = c.a2 / 8192.0, a3 = c.a3 / 8192.0;
        for (i = 0; i < 60000u; i++) {
            double w = i < 30000u ? 1.0 : i < 40000u ? (40000u - i) / 10000.0 : 0.0, v3, v1, v2, xs;
            int32_t x;
            ph += 220.0 / 44100.0, ph -= ph >= 1.0 ? 1.0 : 0.0;
            xs = 300.0 * w * (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
            x = (int32_t)(xs < 0 ? xs - 0.5 : xs + 0.5);
            v3 = x - d2, v1 = a1 * d1 + a2 * v3, v2 = d2 + a2 * d1 + a3 * v3;
            d1 = 2 * v1 - d1, d2 = 2 * v2 - d2;
            y = djf_lp(&c, x, &z[0], &z[1], e);
            if (i < 40000u)
                er += (y - v2) * (y - v2);
            else if (i > 50000u)
                left = (y < 0 ? -y : y) > left ? (y < 0 ? -y : y) : left;
        }
        er /= 40000.0;
        sprintf(s, "the low-pass against the exact one: %lu/1000 of a step, mean square (1000 at most); left %ld",
                (unsigned long)(er * 1000.0), (long)left);
        check(er <= 1.0 && left <= 1, s);
    }
    /* (Jim on the FM-1, 956abb94: a low whistle for a second as J-106's DRY PLUCK ends with TONE at -40; QA: in two other
     * presets too) the end of a tail reaches a track's filter within a step or two, and in whole steps the states never came
     * to rest: bursts of 0 and 1 step at a pitch set by the cutoff. A quiet block is filtered 64 times finer (djf_fine).
     * A track's filter on such an input, sparse single steps, against the exact filter: the mean square of the difference,
     * at the track's level (4.4 in whole steps) */
    {
        static djf_t F;
        static int32_t b[CTL];
        tsvf_t c;
        double d1 = 0, d2 = 0, er = 0, a1, a2, a3;
        uint32_t r = 12345u, n = 0;
        memset(&F, 0, sizeof F);
        F.mode = -1;
        tsvf_coef(&c, (127 << 8) - 40 * 360, 40);
        a1 = c.a1 / 8192.0, a2 = c.a2 / 8192.0, a3 = c.a3 / 8192.0;
        for (i = 0; i < 3000u; i++) {
            double ref[CTL];
            for (k = 0; k < CTL; k++) {
                double v3, v1, v2;
                r = r * 1664525u + 1013904223u;
                b[k] = (r >> 24) < (i < 1500u ? 64u : 24u) ? -4 : 0;    /* (a step of the filter's, one sample in 4, then in 10) */
                v3 = b[k] - d2, v1 = a1 * d1 + a2 * v3, v2 = d2 + a2 * d1 + a3 * v3;
                d1 = 2 * v1 - d1, d2 = 2 * v2 - d2, ref[k] = v2;
            }
            tflt_run(&F, &c, b, CTL, 0);
            for (k = 0; i >= 200u && k < CTL; k++)
                er += (b[k] - ref[k]) * (b[k] - ref[k]), n++;
        }
        er /= n;
        sprintf(s, "a track's filter under single steps: %lu/1000 from the exact one, mean square (400 at most)", (unsigned long)(er * 1000.0));
        check(er <= 0.4, s);
        /* the scale itself: finer under that quiet input, whole steps again with the first loud block, the states
         * taken along (a level held through the change comes out as it went in) */
        k = F.up[0];
        for (i = 0; i < 400u; i++) {
            uint32_t j;
            for (j = 0; j < CTL; j++)
                b[j] = 8000;
            tflt_run(&F, &c, b, CTL, 0);
        }
        sprintf(s, "its scale: finer under the quiet input (%lu), whole steps under a loud one (%lu), 8000 held comes out %ld",
                (unsigned long)k, (unsigned long)F.up[0], (long)b[CTL - 1u]);
        check(k == 1u && !F.up[0] && b[CTL - 1u] >= 7996 && b[CTL - 1u] <= 8004, s);
    }
    return fails;
}
