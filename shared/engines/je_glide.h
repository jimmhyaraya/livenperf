// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya
/* The Yei Edition's GLIDE (its voice.c, 0.6 on), for both hosts: the knob's law, a block's step and where a note
 * starts from. A host keeps each voice's position (1/16 semitone << 16: the whole part its pitch_cur, the rest where it
 * likes), a je_glide_t a part, and calls these from its own voice code.
 *
 * The knob is the time of an octave, exponential, x2 every 15 steps: 11 ms at 1, 110 at 53, 240 at 70, 590 at 90, 3.1 s
 * at 127. RATE: that speed whatever the interval; TIME: that time for any interval.
 * With GLIDE on every note starts from the one before, joined or not: MONO / LEGATO / UNISON from where the part's pitch
 * is (it goes on after the key-up and the voice's end, as the Minimoog's: the host ticks voice 0 while it is free); POLY
 * from the last note played before the chord (keys within JE_GL_CHORD blocks are one chord, all from the same note). None
 * after a load (je_gl_reset).
 * The host has pitch_inc() and ENV_LIN[] (Felucca's dsp.c and tables). */
#ifndef JE_GLIDE_H
#define JE_GLIDE_H
#define JE_GL_CHORD 55u                                 /* 40 ms */
#define JE_GL_ONE 65536                                 /* 1/16 semitone */
typedef struct {
    uint8_t last, from;                                 /* the last note played, the chord's origin: + 1, 0 none */
    uint8_t age;                                        /* blocks since the chord's first key (up to 255) */
} je_glide_t;
/* a block's step at the knob's g; 0: a sequencer's SLIDE with GLIDE off */
static inline int32_t je_gl_rate(int32_t g)
{
    return g ? (int32_t)(pitch_inc((uint32_t)(1954 - (g & 127) * 25 / 2)) >> 10) : (int32_t)(ENV_LIN[40] >> 14) * JE_GL_ONE;
}
/* a block of it from c, up to the note exactly */
static inline int32_t je_gl_tick(int32_t c, int32_t pitch16, int32_t st)
{
    int32_t d = pitch16 * JE_GL_ONE - c;
    return c + (d > st ? st : d < -st ? -st : d);
}
/* TIME: the step of a glide from `from` to the note, at the knob's rate */
static inline int32_t je_gl_tstep(int32_t from, int32_t pitch16, int32_t rate)
{
    int32_t d = pitch16 * JE_GL_ONE - from;
    d = ((d < 0 ? -d : d) + JE_GL_ONE - 1) >> 16;
    return d * (rate >> 4) / 12;
}
static inline void je_gl_block(je_glide_t *g) { g->age = (uint8_t)(g->age + (g->age < 255u)); }   /* once a block */
static inline void je_gl_reset(je_glide_t *g)           /* a new sound: its first note does not glide */
{
    g->last = g->from = 0;
    g->age = 255u;
}
/* POLY: a note-on's origin, < 0 none (called with GLIDE off too: it counts the note) */
static inline int32_t je_gl_poly(je_glide_t *g, uint32_t note, int glide)
{
    if (g->age > JE_GL_CHORD) {
        g->from = g->last;
        g->age = 0;
    }
    g->last = (uint8_t)(note + 1u);
    return glide && g->from ? (g->from - 1) * 16 * JE_GL_ONE : -1;
}
/* MONO / LEGATO / UNISON: where the note's glide starts, < 0 none: where the first voice's pitch is (pos0) if it sounds or
 * its note was the part's last (there0), else on the last note */
static inline int32_t je_gl_mono(je_glide_t *g, uint32_t note, int glide, int active0, uint32_t note0, int32_t pos0)
{
    uint32_t last = g->last;
    int32_t from = -1;
    if (glide && (active0 || (last && note0 + 1u == last)))
        from = pos0;
    else if (glide && last)
        from = (int32_t)(last - 1u) * 16 * JE_GL_ONE;
    g->last = (uint8_t)(note + 1u);
    g->age = 255u;                                      /* (POLY next: this one its origin) */
    return from;
}
#endif
