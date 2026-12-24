/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF 2.8: GLIDE. The Yei Edition's engines (the J-) glide as on the Yei Edition (shared/engines/je_glide.h,
 * voice.c lnp_jgl_*): the same number is the same time, and every note starts from the one before, joined or not. The
 * others keep this firmware's glide: its law, and in LEGATO and UNISON only between tied notes.
 *   a J-: no GLIDE, no glide; MONO, a note after another let go: from it, an octave in the knob's time (53: 110 ms;
 *   70: 240 ms), TIME: a fifth in an octave's time; LEGATO not joined: glides too; POLY: a chord after a note, every
 *   key from that note; the first note after a sound's change: none; J-PRO with the original's laws: only in UNISON;
 *   a sequencer's SLIDE with GLIDE at 0: joined notes slide in this firmware's 50 ms, others do not; the mono note's glide goes on with no key;
 *   another engine: LEGATO not joined: none; joined: this firmware's law (not the Yei's time); POLY as before;
 *   three J- parts at once, each its own GLIDE: each its own time (the state is a part's).
 *   gcc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o out tests/lnp_glide_test.c -lm */
#include "editor_host.c"
static int fails;
#define CHK(ok, ...) do { int ok_ = (ok); printf("glide: "); printf(__VA_ARGS__); printf("  %s\n", ok_ ? "ok" : "FAIL"); fails += !ok_; } while (0)
static void blocks(uint32_t n)                          /* n blocks of the three parts */
{
    int32_t o[CTL];
    uint32_t k;
    while (n--)
        for (k = 0; k < 3; k++) {
            engine_block(&trk[k]);
            track_render(&trk[k], o, CTL);
        }
}
static track_t *part(uint32_t k, uint32_t eng, int voice, int glide)
{
    track_t *t = &trk[k];
    memset(t->v, 0, sizeof t->v);
    host_preset(t, eng, 0);
    t->p[P_VOICE] = (int16_t)voice, t->p[P_GLIDE] = (int16_t)glide, t->p[P_GLMODE] = 0, t->p[P_TRANS] = 0;
    t->p[P_REL] = 10, t->p[P_ALLOC] = 0;
    t->nmono = 0, t->mono_note = 0, t->slide_glide = 0;
    je_gl_reset(&lnp_glp[k]);
    return t;
}
static voice_t *of(track_t *t, uint32_t note)           /* the voice playing the note */
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && t->v[i].note == note)
            return &t->v[i];
    return 0;
}
static double ms_to(track_t *t, uint32_t note)          /* ms until the note's voice is on its pitch (up to 5 s) */
{
    uint32_t n = 0;
    voice_t *v = of(t, note);
    if (!v)
        return -1;
    while (n < 7000 && (v->pitch_cur != v->pitch16 || v->pitch_frac))
        blocks(1), n++;
    return n * (double)CTL * 1000.0 / 44100.0;
}
/* a note, let go, then another: where the second starts (1/16 semitone) and how long it takes */
static double two(track_t *t, uint32_t a, uint32_t b, int tied, int32_t *from)
{
    voice_t *v;
    trk_note_on(t, a, 100);
    blocks(400);
    if (!tied)
        trk_note_off(t, a), blocks(40);
    trk_note_on(t, b, 100);
    v = of(t, b);
    *from = v ? v->pitch_cur : -1;
    return ms_to(t, b);
}
int main(void)
{
    track_t *t;
    int32_t from;
    double ms, ms2;
    uint32_t i, k;
    host_tracks_init();
    song.sel = 0;

    t = part(0, ENGI_LADDER, V_MONO, 0);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 60 * 16 && ms == 0, "J-MINI, GLIDE 0: the note on its pitch at once (from %d, %.1f ms)", (int)from, ms);

    t = part(0, ENGI_LADDER, V_MONO, 53);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 99 && ms < 121, "J-MINI MONO, GLIDE 53, a note let go and one an octave up: from the first, 110 ms (from %d, %.1f ms)", (int)from, ms);
    t = part(0, ENGI_LADDER, V_MONO, 70);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 216 && ms < 264, "GLIDE 70: 240 ms (%.1f ms)", ms);
    t = part(0, ENGI_LADDER, V_MONO, 70);
    ms2 = two(t, 48, 55, 0, &from);
    CHK(ms2 > ms * 7 / 12 * 0.9 && ms2 < ms * 7 / 12 * 1.1, "RATE: a fifth in 7 / 12 of it (%.1f ms)", ms2);
    t = part(0, ENGI_LADDER, V_MONO, 70);
    t->p[P_GLMODE] = 1;
    ms2 = two(t, 48, 55, 0, &from);
    CHK(ms2 > ms * 0.9 && ms2 < ms * 1.1, "TIME: a fifth in the octave's time (%.1f ms)", ms2);

    t = part(0, ENGI_LADDER, V_LEGATO, 53);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 99 && ms < 121, "J-MINI LEGATO, not joined: glides too (from %d, %.1f ms)", (int)from, ms);
    t = part(0, ENGI_LADDER, V_LEGATO, 53);
    ms = two(t, 48, 60, 1, &from);
    CHK(from == 48 * 16 && ms > 99 && ms < 121, "joined: the same (from %d, %.1f ms)", (int)from, ms);

    t = part(0, ENGI_LADDER, V_MONO, 100);              /* slow: let go half way, the pitch goes on with no key */
    trk_note_on(t, 48, 100), blocks(300), trk_note_off(t, 48), blocks(30);
    trk_note_on(t, 72, 100), blocks(200), trk_note_off(t, 72);
    from = t->v[0].pitch_cur;
    blocks(400);                                        /* (REL 10: the voice has ended) */
    CHK(!t->v[0].active && t->v[0].pitch_cur > from + 16 && t->v[0].pitch_cur <= 72 * 16,
        "MONO, the key let go half way: the pitch goes on after the voice (%d then %d, of %d)", (int)from, (int)t->v[0].pitch_cur, 72 * 16);

    t = part(0, ENGI_OBX, V_POLY, 53);
    trk_note_on(t, 48, 100), blocks(400), trk_note_off(t, 48), blocks(80);
    trk_note_on(t, 60, 100), trk_note_on(t, 64, 100), blocks(3), trk_note_on(t, 67, 100);
    {
        voice_t *a = of(t, 60), *b = of(t, 64), *c = of(t, 67);
        int32_t pc = c ? c->pitch_cur : -1;
        CHK(a && b && c && pc >= 48 * 16 && pc < 49 * 16 && a->pitch_cur < 52 * 16 && b->pitch_cur < 52 * 16,
            "J-OBX POLY, a chord after a note: its three keys from that note (the last key starts at %d, the note %d)", (int)pc, 48 * 16);
        ms = ms_to(t, 67);
        CHK(ms > 150 && ms < 190, "and the key 19 semitones away takes 19 / 12 of 110 ms (%.1f ms)", ms);
        trk_note_off(t, 60), trk_note_off(t, 64), trk_note_off(t, 67), blocks(120);
        trk_note_on(t, 72, 100);
        a = of(t, 72);
        CHK(a && a->pitch_cur >= 67 * 16 && a->pitch_cur < 68 * 16, "the next note: from the chord's last key (%d, of %d)", a ? (int)a->pitch_cur : -1, 67 * 16);
    }

    t = part(0, ENGI_LADDER, V_MONO, 53);               /* another sound: its first note does not glide */
    trk_note_on(t, 48, 100), blocks(200), trk_note_off(t, 48), blocks(200);
    t->eng_req = ENGI_OBX;
    for (i = 0; i < 4000 && t->engine != ENGI_OBX; i++)
        blocks(1);
    blocks(50);
    t->p[P_VOICE] = V_MONO, t->p[P_GLIDE] = 53;
    trk_note_on(t, 60, 100);
    CHK(t->engine == ENGI_OBX && of(t, 60) && of(t, 60)->pitch_cur == 60 * 16, "after a change of sound the first note does not glide (%d)", of(t, 60) ? (int)of(t, 60)->pitch_cur : -1);

    t = part(0, ENGI_POLYMOD, V_MONO, 53);
    t->p[P_X19] |= 1;
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 60 * 16 && ms == 0, "J-PRO with the original's laws, MONO: no glide (from %d)", (int)from);
    t = part(0, ENGI_POLYMOD, V_UNISON, 53);
    t->p[P_X19] |= 1;
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 99 && ms < 121, "UNISON: glides (from %d, %.1f ms)", (int)from, ms);
    t = part(0, ENGI_POLYMOD, V_MONO, 53);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 99 && ms < 121, "J-PRO without them, MONO: glides (from %d, %.1f ms)", (int)from, ms);

    t = part(0, ENGI_LADDER, V_LEGATO, 0);              /* SLIDE (seq.c sets slide_glide for the step's note) */
    t->slide_glide = 1;
    ms = two(t, 48, 60, 1, &from);
    CHK(from == 48 * 16 && ms > 42 && ms < 58, "J-MINI LEGATO, GLIDE 0, a SLIDE joined: this firmware's slide, 50 ms (from %d, %.1f ms)", (int)from, ms);
    t = part(0, ENGI_LADDER, V_LEGATO, 0);
    t->slide_glide = 1;
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 60 * 16 && ms == 0, "not joined: no glide (from %d)", (int)from);

    t = part(0, 0 /* ANALOG */, V_LEGATO, 62);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 60 * 16 && ms == 0, "ANALOG LEGATO, GLIDE 62, not joined: no glide, as before (from %d)", (int)from);
    t = part(0, 0, V_LEGATO, 62);
    ms = two(t, 48, 60, 1, &from);
    CHK(from == 48 * 16 && ms > 80 && ms < 100, "joined: its law of before, 90 ms (the Yei's would be 166) (from %d, %.1f ms)", (int)from, ms);
    t = part(0, 0, V_MONO, 62);
    ms = two(t, 48, 60, 0, &from);
    CHK(from == 48 * 16 && ms > 80 && ms < 100, "ANALOG MONO: as before (from %d, %.1f ms)", (int)from, ms);

    {                                                   /* three J- parts at once: each its own */
        static const uint8_t g[3] = {53, 70, 0};
        double m[3];
        for (k = 0; k < 3; k++)
            part(k, k == 1 ? ENGI_OBX : ENGI_LADDER, V_MONO, g[k]);
        for (k = 0; k < 3; k++)
            trk_note_on(&trk[k], 48, 100);
        blocks(300);
        for (k = 0; k < 3; k++)
            trk_note_off(&trk[k], 48);
        blocks(40);
        for (k = 0; k < 3; k++)
            trk_note_on(&trk[k], 60, 100);
        for (k = 0; k < 3; k++) {
            voice_t *v = of(&trk[k], 60);
            uint32_t n = 0;
            m[k] = -1;
            if (!v)
                continue;
            (void)n;
        }
        for (i = 0, m[0] = m[1] = m[2] = -1; i < 2000; i++) {
            for (k = 0; k < 3; k++) {
                voice_t *v = of(&trk[k], 60);
                if (m[k] < 0 && v && v->pitch_cur == v->pitch16 && !v->pitch_frac)
                    m[k] = i * (double)CTL * 1000.0 / 44100.0;
            }
            blocks(1);
        }
        CHK(m[0] > 99 && m[0] < 121 && m[1] > 216 && m[1] < 264 && m[2] == 0, "three J- parts, GLIDE 53, 70 and 0: 110 ms, 240 ms and none (%.1f, %.1f, %.1f)", m[0], m[1], m[2]);
    }
    printf("glide: %d failed\n", fails);
    return fails != 0;
}
