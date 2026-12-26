/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering.
 * Runs in the audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]), but only NVOICE of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over VK_BLOCKS blocks (stage 4, voice_soft); one of the part's own is restarted in
 * place, as before. Extra UNISON voices only start when there is room. */
#if FELUCCA_JUNO
/* a setting of the track, off on J-C80: it holds values of its own there (eng_dual.c) */
#define OWN_PAR(t, id) ((t)->engine == ENGI_DUAL ? 0 : (t)->p[id])
#else
#define OWN_PAR(t, id) ((t)->p[id])
#endif
#if FELUCCA_JUNO
#define LFO_FREE(t) ((t)->engine == ENGI_DUAL)          /* the CS-80's SUB OSCILLATOR never starts again at a key */
#else
#define LFO_FREE(t) 0
#endif
static uint32_t vage;                                   /* voice ages: one clock for every part */
static int32_t lfo_wave(track_t *t, uint32_t ph)
{
#if FELUCCA_JUNO
    /* (Yei 0.7, JJ) J-PRO, the original's three SHAPE switches, any of them at once: their sum (P_FM3_SUS 48 .. 63: bits 0
     * SAW, 1 TRI, 2 SQUARE, none: no LFO; any other value, what every store had: P_LWAVE's one, as before) */
    if (t->engine == ENGI_POLYMOD && (t->p[P_FM3_SUS] & 0x70) == 0x30) {
        int32_t w = t->p[P_FM3_SUS], s = 0;
        /* (0.7.5, JJ: a trill went a semitone under the key too) the original's square and sawtooth "generate only positive
         * values" (its manual): up from the note and back to it, as far as they went from end to end; the triangle is the
         * one about the centre. Its programs from 0.7.2 on (eng_polymod.c PRO_WFULL); the others as they were */
        int one = t->p[P_FM2_ATK] == 3 && t->p[P_FM1_LEVEL] != 127;
        if (w & 1)
            s += (int32_t)(ph >> 16) - (one ? 0 : 32768);
        if (w & 2)
            s += osc_tri(ph);
        if (w & 4)
            s += ph < 0x80000000u ? (one ? 65534 : 32767) : (one ? 0 : -32767);
        if (one)
            return clamp(s, -32767, 65534);
        return clamp(s, -32767, 32767);
    }
#endif
    switch (t->p[P_LWAVE]) {
    case 1:
#if FELUCCA_JUNO
        if (t->engine == ENGI_DUAL)                     /* (J-C80's SUB OSCILLATOR has no triangle: the saw down) */
            return 32767 - (int32_t)(ph >> 16);
#endif
        return osc_tri(ph);
    case 2:
#if FELUCCA_JUNO
        if (t->engine == ENGI_JU8)                      /* (J-8's, as its panel draws it: the saw down) */
            return 32767 - (int32_t)(ph >> 16);
#endif
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(t->lfo_rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

/* the S&H value of a new LFO cycle. Parts 1..3 draw it from the shared generator (rng); part 4 has its
 * own xorshift, so the shared sequence, which also seeds the engines' noise (PHYS, VOICE, ..), does not
 * depend on part 4's LFO (the golden renders rely on it) */
#define LFO_SHARED_RNG 3u
static uint32_t lfo_rand(track_t *t)
{
    uint32_t s = t->lfo_rnd ? t->lfo_rnd : 0x9E3779B9u;
    if ((uint32_t)(t - trk) < LFO_SHARED_RNG)
        return rng();
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
}

/* LFO 2 (1.2, #154; params.c N_LSYNC): with SYNC on, one cycle lasts the note value of the tempo (fx.c div_samples:
 * BPM, or the external clock's measured tempo while it runs), whatever RATE says (the matrix's RATE too): the phase
 * advances 2^32 x CTL / cycle a block (two 32-bit divides; the 1-bit truncation of 0xFFFFFFFF drifts by less than a
 * millionth of a cycle a cycle). OFF: RATE's table, as before */
static uint32_t div_samples(uint32_t div);         /* (fx.c) */
static __attribute__((noinline)) uint32_t lfo_sync_inc(const track_t *t)   /* (not inlined: its divides stay out of
                                                                           * the audio ISR's loop over the tracks) */
{
    uint32_t cyc, q, r;
    cyc = div_samples(LSYNC_DIV[(uint32_t)t->p[P_LSYNC] % NELEM(LSYNC_DIV)]);
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

#if !FELUCCA_JUNO
#define juno_native(t) 0
#endif
static uint32_t track_lfo_inc(const track_t *t)         /* RATE's step a block */
{
#if CZ_FULL
    if (t->engine == ENGI_PHASE && CZ_ISFULL(t->p))     /* J-CZ1's own scale (je_cz1.c) */
        return cz_vinc(t->p[P_LRATE]);
#endif
#if FELUCCA_JUNO
    if (t->engine == ENGI_DUAL)                         /* J-C80: the touch to the SUB OSCILLATOR's SPEED */
        return LFO_INC[c8_rate(t, t->p[P_LRATE] & 127)];
#endif
    return LFO_INC[t->p[P_LRATE] & 127];
}
#if FELUCCA_CPU2
/* the LFO's block, in two: its phase on the part's own core, in track_render (at the RATE the matrix may have moved,
 * mod.c), and the rest after the parts (fx.c mix_block, part by part as before: lfo_rand's shared generator is drawn
 * in the same order on one core or two). Nothing reads the LFO between the two */
static void track_lfo_adv(track_t *t)
{
    uint32_t old = t->lfo_ph;
#if FELUCCA_JUNO
    if (juno_native(t)) {                               /* J-106: a step a loop of its CPU */
        juno_loop_adv(t);
        if (!t->p[P_LSYNC]) {
            t->lfo_ph += JLOOP(t)->tick ? juno_lfo_inc(t) : 0u;
            t->lfo_wrap = t->lfo_ph < old;
            return;
        }
    }
#endif
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : track_lfo_inc(t);
    t->lfo_wrap = t->lfo_ph < old;
}
static void track_lfo_end(track_t *t)
{
    if (t->lfo_wrap) {
        t->lfo_wrap = 0;
        t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
        t->lfo_rnd = lfo_rand(t);
    }
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
#if FELUCCA_JUNO
    if (juno_native(t)) {
        juno_lfo_smooth(t);
        juno_lfo_fade(t);
        return;
    }
#endif
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[OWN_PAR(t, P_LFADE) & 127] >> 9);
        t->lfo_fade = OWN_PAR(t, P_LFADE) ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
static void track_lfo_tick(track_t *t)                  /* (both at once: the tests) */
{
    track_lfo_adv(t);
    track_lfo_end(t);
}
#else
static void track_lfo_tick(track_t *t)                  /* (one core: the whole block in track_render, as up to 1.6) */
{
    uint32_t old = t->lfo_ph;
#if FELUCCA_JUNO
    if (juno_native(t))                                 /* J-106: a step a loop of its CPU */
        juno_loop_adv(t);
    if (juno_native(t) && !t->p[P_LSYNC])
        t->lfo_ph += JLOOP(t)->tick ? juno_lfo_inc(t) : 0u;
    else
#endif
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t) : track_lfo_inc(t);
    if (t->lfo_ph < old) {
        t->lfo_prev = (int16_t)mod_sh(t);               /* mod.c SLEW: it glides on from there */
        t->lfo_rnd = lfo_rand(t);
    }
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
#if FELUCCA_JUNO
    if (juno_native(t)) {
        juno_lfo_smooth(t);
        juno_lfo_fade(t);
        return;
    }
#endif
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[OWN_PAR(t, P_LFADE) & 127] >> 9);
        t->lfo_fade = OWN_PAR(t, P_LFADE) ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
}
#endif

/* voices the engine may use (POLY and UNISON): its cap, else all of them */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t c = ENGINES[t->engine]->poly;
    return c && c < NVOICE ? c : NVOICE;
}

/* .. in POLY. The Yei with its second core answering: J-PRO eight (the original five) and J-106 eight (six). One core, or
 * the second one given up while playing: as many as one core holds, the original's, so notes are taken over
 * and no block is late. UNISON keeps the original's number: its sound is made of it */
#if CZ_FULL
static int cz_mix_on(const track_t *t)                  /* TONE MIX sounds in track t: its second sound is ready (yei_mix_poll) */
{
    const cz_part_t *z = CZ_MEM(t);
    return t->engine == ENGI_PHASE && cz_mix_lv(t->p) && t->p[P_VOICE] != V_UNISON && z->cur &&
           z->mix[(z->cur - 1u) & 1u].ref == t->p[CF_MIX];
}
#endif
#if YEI && FELUCCA_CPU2
#ifndef C1_ON
#define C1_ON() 0
#endif
#ifndef YEI_POLY2                                       /* (the tests: the same voices with one core and with two) */
#define YEI_POLY2() C1_ON()
#endif
#define YEI_TWO(e) ((e) == ENGI_POLYMOD || (e) == ENGI_JUNO)
/* .. and J-B3 and J-DX7 with one core and the reverb or the delay at work: six (eight took 94 % of a block on the Pro and,
 * in one sound of each, voices were shed; six, 83 %) */
#define YEI_ONE6(t) (((t)->engine == ENGI_TONE || (t)->engine == ENGI_FM6) && ((t)->p[P_REV] || (t)->p[P_DLY]))
static uint32_t trk_npoly(const track_t *t)
{
    uint32_t n = trk_nvoice(t);
#ifdef JU8_SVC
    if (JU8_LAYER(t))                                   /* J-8's DUAL and SPLIT: four and four */
        return NVOICE / 2u;
#endif
    if (cz_mix_on(t))                                   /* J-CZ1's TONE MIX: a note is two voices */
        return NVOICE / 2u;
    if (YEI_POLY2())
        return YEI_TWO(t->engine) ? NVOICE : n;
    return YEI_ONE6(t) && n > 6u ? 6u : n;
}
#elif CZ_FULL
static uint32_t trk_npoly(const track_t *t) { return cz_mix_on(t) || JU8_LAYER(t) ? NVOICE / 2u : trk_nvoice(t); }
#else
#define trk_npoly(t) trk_nvoice(t)
#endif

/* the part's voice mode: P_VOICE, POLY for an engine of hits (engine_t.oneshot: DRUM). (0.9.6, JJ, as the original's manual)
 * J-CZ1 with TONE MIX on plays one note, whatever the sound says */
static uint32_t trk_vmode(const track_t *t)
{
#if CZ_FULL
    if (t->engine == ENGI_PHASE && t->p[P_VOICE] == V_POLY && cz_mix_lv(t->p))
        return V_LEGATO;
#endif
#ifdef JU8_SVC
    if (t->engine == ENGI_JU8 && t->p[P_VOICE] == V_UNISON)   /* J-8: its voices shared among the keys held (ju8_uni_on) */
        return V_POLY;
#endif
    return ENGINES[t->engine]->oneshot ? V_POLY : (uint32_t)t->p[P_VOICE];
}

/* ------------------------------------------------- the shared voice budget --- */
static uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

static uint32_t lowest_held(const track_t *t)           /* index of the lowest held note (the bass), NVOICE = none */
{
    uint32_t i, low = NVOICE;
    for (i = 0; i < NVOICE; i++)
        if (t->v[i].active && t->v[i].gate && (low == NVOICE || t->v[i].note < t->v[low].note))
            low = i;
    return low;
}

/* the voice to give up for a new one (see the top); soft: only released voices and
 * extra voices of other non-POLY parts (also ones left after a mode change).
 * Returns its index, *pp its part; NVOICE = none */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = trk_vmode(t);
        uint32_t low = mode == V_POLY ? lowest_held(t) : NVOICE;
        if (soft && t == self)
            continue;
        for (i = 0; i < NVOICE; i++) {
            const voice_t *v = &t->v[i];
            uint32_t c;
            if (!v->active || v->stage == 4u)
                continue;
            if (!v->gate)
                c = 1;                                  /* released */
            else if (mode != V_POLY && i > 0)
                c = 2;                                  /* extra UNISON, or a voice left by a mode / cap change */
            else if (!soft && mode == V_POLY && i != low)
                c = 3;                                  /* held, not the bass */
            else
                continue;
            if (c < cat || (c == cat && v->age < (*pp)->v[best].age)) {
                cat = c;
                best = i;
                *pp = t;
            }
        }
    }
    return best;
}

/* per voice, what keeps its restarts and ends from clicking (track_render) */
#define VK_BLOCKS 4u                                    /* a voice given up: 2.9 ms to 0 */
typedef struct {
    int32_t next;                                       /* where its last two samples in the part's buffer point to */
    uint16_t ref;                                       /* its level with the key down: the release falls from here */
    uint8_t kill;                                       /* stage 4: blocks left */
    uint8_t re;                                         /* started again while it sounded, this block */
} vdc_t;
static vdc_t vdc[NTRK][NVOICE];
/* the engines that start something again on a voice still sounding (their phases, a filter, a line's envelope); the
 * others go on by themselves */
#define VDC_ENG (~(1u << ENGI_WHEEL | 1u << ENGI_TONE | 1u << ENGI_JUNO | 1u << ENGI_LADDER | 1u << ENGI_DRUM))
static int32_t vdc_r[NTRK][2];                          /* the steps still to be smoothed: every voice, the left ones */
static inline vdc_t *vdc_of(const voice_t *v)
{
    uint32_t k = (uint32_t)((const uint8_t *)v - (const uint8_t *)trk) / (uint32_t)sizeof(track_t) % NTRK;
    return &vdc[k][(uint32_t)(v - trk[k].v) % NVOICE];
}
static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
static void voice_kill(voice_t *v)                      /* fade out over the next VK_BLOCKS (stage 4) */
{
    v->gate = 0;
    if (v->stage != 4u)
        vdc_of(v)->kill = VK_BLOCKS;
    v->stage = 4;
    voice_kills++;
}
static void voice_give(voice_t *v)                      /* .. to a new note: it sounds along with that one meanwhile, so */
{                                                       /* two such at most (the CPU); past them one block, as before */
    uint32_t p, i, k = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            k += trk[p].v[i].active && trk[p].v[i].stage == 4u;
    voice_kill(v);
    if (k >= 2u)
        vdc_of(v)->kill = 1;
}

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    if (voices_busy() < NVOICE)
        return 1;
    k = voice_victim(t, soft, &vp);
    if (k == NVOICE)
        return !soft;                                   /* hard: over the budget (cannot happen: each of the
                                                         * NPART < NVOICE parts protects one voice at most) */
    voice_give(&vp->v[k]);
    return 1;
}

static voice_t *voice_reuse(track_t *t, voice_t *v)
{
    if (v->stage == 4u)
        voice_room(t, 0);                               /* its budget was taken before this block */
    return v;
}

/* GLIDE's time as the part plays it: (0.7) J-PRO's original programs (PM_LAW 2, eng_polymod.c) glide only in UNISON, as
 * the original; the knob keeps its value */
#if YEI
#define T_GLIDE(t) ((t)->engine == ENGI_POLYMOD && (t)->p[P_FM2_ATK] >= 2 && (t)->p[P_VOICE] != V_UNISON ? 0 : (t)->p[P_GLIDE])
#else
#define T_GLIDE(t) ((t)->p[P_GLIDE])
#endif
#ifdef JU8_SVC                                          /* J-8: its PORTAMENTO switch */
#undef T_GLIDE
#define T_GLIDE(t) (((t)->engine == ENGI_POLYMOD && (t)->p[P_FM2_ATK] >= 2 && (t)->p[P_VOICE] != V_UNISON) || \
                    ((t)->engine == ENGI_JU8 && !ju8_porta(t)) ? 0 : (t)->p[P_GLIDE])
#endif
/* POLY allocation (within the engine's voice cap). DRUM: reuse its lane; other engines: the same note.
 * Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE takes the free voice
 * whose last pitch is closest. With GLIDE on (Yei 0.6: every note starts at the one before, glide_from) neither the
 * pitch nor the same note's tail picks the voice: ROTATE. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_npoly(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    int glide = T_GLIDE(t) && !ENGINES[t->engine]->oneshot;
#if !YEI_LEAN
    if (t->engine == ENGI_DRUM) {
        voice_t *v = drum_reuse(t, note);
        if (v)
            return voice_reuse(t, v);
    }
#endif
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note && (t->v[i].gate || !glide))
            return voice_reuse(t, &t->v[i]);
        nfree += !t->v[i].active;
    }
    if (nfree && voices_busy() >= NVOICE) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t)
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k < NVOICE)
            voice_give(&vp->v[k]);
    }
    if (OWN_PAR(t, P_ALLOC) && !glide) {
        for (i = 0; i < np; i++) {
            int32_t d = t->v[i].pitch_cur - (int32_t)note * 16;
            if (t->v[i].active)
                continue;
            d = d < 0 ? -d : d;
            if (!t->v[i].pitch_cur)
                d = 0x7FFFFFF0;                          /* never played: last choice */
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    } else {
        for (i = 0; i < np && best == np; i++) {
            uint32_t k = (t->rr + i) % np;
            if (!t->v[k].active)
                best = k;
        }
        t->rr = (uint8_t)((best == np ? t->rr : best) + 1u) % np;
    }
    if (best < np)
        return &t->v[best];
    for (i = 0; i < np; i++)                             /* the lowest held note is protected */
        if (t->v[i].gate && (low == np || t->v[i].note < t->v[low].note))
            low = i;
    for (i = 0; i < np; i++)                             /* oldest released (not one fading out for another part) */
        if (!t->v[i].gate && t->v[i].stage != 4u && (best == np || t->v[i].age < t->v[best].age))
            best = i;
    if (best == np)
        for (i = 0; i < np; i++)                         /* oldest held, not the bass */
            if (i != low && (best == np || t->v[i].age < t->v[best].age))
                best = i;
    return voice_reuse(t, &t->v[best == np ? 0 : best]);
}

/* GLIDE (Yei 0.6: an octave took 14 blocks, 10 ms, at the pads' 53 and never more than 140): the knob is the time of an
 * octave, exponential, x2 every 15 steps: 11 ms at 1, 110 at 53, 240 at 70, 590 at 90, 3.1 s at 127. RATE: that speed
 * whatever the interval; TIME: that time for any interval. The pitch moves in 1/16 semitones << 16: v->pitch_cur the whole
 * part, gl_fr the rest (track_render adds it to the fine factor).
 * With GLIDE on every note starts from the one before, joined or not: MONO / LEGATO / UNISON from where the part's pitch
 * is (it goes on after the key-up and the voice's end, as the Minimoog's: engine_block); POLY from the last note played
 * before the chord (keys within JE_GL_CHORD blocks are one, all from the same note). None after a load */
#include "je.h"
#include JE_SRC(je_glide.h)             /* (0.7.7) the law, a block's step and a note's origin: one code with LIVEnPERF */
#define GL_ONE JE_GL_ONE                                /* 1/16 semitone */
static uint16_t gl_fr[NTRK][NVOICE];
static je_glide_t gl_p[NTRK];
#define gl_rate je_gl_rate                              /* a block's step; 0: a SLIDE (seq.c) with GLIDE off, as ever */
static inline uint16_t *gl_frac(const voice_t *v)
{
    uint32_t k = (uint32_t)((const uint8_t *)v - (const uint8_t *)trk) / (uint32_t)sizeof(track_t) % NTRK;
    return &gl_fr[k][(uint32_t)(v - trk[k].v) % NVOICE];
}
static int32_t gl_pos(const voice_t *v) { return v->pitch_cur * GL_ONE + *gl_frac(v); }
static void gl_put(voice_t *v, int32_t c)
{
    v->pitch_cur = c >> 16;
    *gl_frac(v) = (uint16_t)c;
}
static void glide_tick(const track_t *t, voice_t *v)    /* a block of it, up to the note exactly */
{
    int32_t c = gl_pos(v), st = v->gstep ? v->gstep : gl_rate(T_GLIDE(t));
    gl_put(v, je_gl_tick(c, v->pitch16, st));
}
static void glide_set(track_t *t, voice_t *v, int32_t from)   /* from: where it starts, < 0 on the note */
{
    v->gstep = 0;
    if (from < 0)
        from = v->pitch16 * GL_ONE;
    gl_put(v, from);
    if (OWN_PAR(t, P_GLMODE))
        v->gstep = je_gl_tstep(from, v->pitch16, gl_rate(T_GLIDE(t)));
}
static int32_t glide_from(track_t *t, uint32_t note)    /* POLY: a note-on's origin, < 0 none (counts it with GLIDE off too) */
{
    return je_gl_poly(&gl_p[(uint32_t)(t - trk) % NTRK], note, T_GLIDE(t) != 0);
}

#if FELUCCA_JUNO
#include "yei_velo.h"                                  /* Yei 0.2: VELOCITY per synth */
#endif
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int32_t from)   /* from: glide_set */
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t was = v->stage;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    uint32_t keep = e->keep;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    v->mvel = t->m_vel;                                 /* mod.c: the note's VEL and RAND */
    v->mrnd = t->m_rnd;
    t->m_vi = (uint8_t)(v - t->v);
    glide_set(t, v, from);
    vdc_of(v)->re = (uint8_t)(sounding && VDC_ENG >> t->engine & 1u);   /* (track_render: what jumps is smoothed) */
    if (sounding && was == 4u)                          /* (given up a moment ago: from the level it fell to) */
        v->env = v->env / (int32_t)VK_BLOCKS * (int32_t)vdc_of(v)->kill;
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
        v->side = t->sp_alt;                            /* SPREAD: left, right, left .. (UNISON: mono_play); a */
        t->sp_alt ^= 1u;                                /* sounding voice keeps its side (no jump) */
    }                                                   /* sounding: the attack starts from the current level */
    e->note_on(t, v);
    if (sounding && !e->sampled) {                     /* retrigger / steal: keep phases and filter */
        v->ph[0] = ph0;                                 /* states (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (keep & 0x01u)                               /* engine_t.keep: the slots the engines use */
            v->s[0] = s0;
        if (keep & 0x02u)
            v->s[1] = s1;
        if (keep & 0x10u)
            v->s[4] = s4;
        if (keep & 0x20u)
            v->s[5] = s5;
        if (keep & 0x40u)
            v->s[6] = s6;
        if (keep & 0x80u)
            v->s[7] = s7;
    }
#if YEI
    if (t->engine == ENGI_JUNO && juno_drain(t, v))     /* (QA Y06-03) */
        vdc_of(v)->re = (uint8_t)sounding;
#endif
}

#if CZ_FULL
/* TONE MIX: voice v's note on its other voice too, with the second sound (retrig 0: the pitch alone). No room for it in
 * the budget of voices: the track's sound alone */
static void cz_mix_play(track_t *t, voice_t *v, uint32_t vel, int32_t from, int retrig)
{
    voice_t *w = &t->v[((uint32_t)(v - t->v) + NVOICE / 2u) % NVOICE];
    if (!cz_mix_on(t))
        return;
    if (!retrig && w->active && w->gate) {
        w->note = v->note, w->pitch16 = v->pitch16, w->mvel = v->mvel, w->mrnd = v->mrnd;
        glide_set(t, w, from);
        return;
    }
    if ((!w->active || w->stage == 4u) && !voice_room(t, 1))
        return;
    w->fine = v->fine;
    CZ_MEM(t)->next = CZ_MEM(t)->cur;
    voice_start(t, w, v->note, vel, from);
    CZ_MEM(t)->next = 0;
    w->side = v->side;
    t->m_vi = (uint8_t)(v - t->v);
}
#endif

/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
/* (0.9.6, JJ, as the original's manual) J-CZ1, SOLO or TONE MIX: the portamento goes to a new key only from one still held */
#define GL_HELD(t) ((t)->engine == ENGI_PHASE && YEI)
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    /* a glide starts where the first voice's pitch is (its last note the part's), else on the last note (je_gl_mono) */
    int32_t from0 = je_gl_mono(&gl_p[(uint32_t)(t - trk) % NTRK], note, glide, t->v[0].active, t->v[0].note, gl_pos(&t->v[0]));
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t from = glide && v->active ? gl_pos(v) : from0;
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        int st = retrig || !v->active || !v->gate;
        if (st) {
            int was = v->active && v->stage && v->env_out;   /* (sounding: its phase goes on, a new one clicks) */
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, from);
            v->side = (uint8_t)(i & 1u);                    /* SPREAD: the detuned voices alternate */
            if (nv > 1u && i && !was && !ENGINES[t->engine]->sampled) {   /* random start phases: */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                seed = seed * 1664525u + 1013904223u;
                v->ph[0] += seed;
#if FELUCCA_JUNO
                yei_uni_spread(t, v, seed);                 /* Yei Edition: LADDER's / POLYMOD's / DUAL's others */
#endif
            }
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            v->mvel = t->m_vel;
            v->mrnd = t->m_rnd;
            if (vel > v->vel && nv == 1u)
                v->vel = (uint8_t)vel;
            glide_set(t, v, from);
        }
#if CZ_FULL
        cz_mix_play(t, v, vel, from, st);
#endif
    }
    t->mono_note = (uint8_t)note;
}

#ifdef JU8_SVC
/* J-8's keys as the original's assigner has them (owner's manual: ASSIGN MODE). POLY 1, POLY 2 and UNISON: the first notes
 * win, a key past the eight held is not played. 0: not to be played */
static int ju8_keys(track_t *t, uint32_t note)
{
    ju8_part_t *P = JU8_PART(t);
    uint32_t i, k = 0, np = trk_npoly(t), first = P->tick - P->last > 55u;   /* (40 ms: past it, not the same chord) */
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note)
            return P->last = P->tick, 1;
        k += t->v[i].gate;
    }
    if (k >= np && t->p[P_VOICE] != V_UNISON)
        return 0;
    if (first && (ju8_sw(t->p) & 4) && t->p[P_VOICE] == V_POLY)     /* POLY 2: only the last chord has its release */
        for (i = 0; i < NVOICE; i++) {
            if (t->v[i].active && !t->v[i].gate && t->v[i].stage != 4u)
                voice_kill(&t->v[i]);
            P->v[i].old = t->v[i].gate;
        }
    P->last = P->tick;
    return 1;
}
/* UNISON: the voices shared among the keys held, eight for one, four each for two .. one each for eight; every voice as
 * loud, so the sum is the same whatever is held */
static void ju8_uni_on(track_t *t, uint32_t note, uint32_t vel, int32_t from)
{
    const uint32_t nv = trk_npoly(t);
    uint32_t cnt[NVOICE], i, j, n, keys = 1;
    for (i = 0; i < nv; i++) {
        for (cnt[i] = 0, j = 0; j < nv; j++)
            cnt[i] += t->v[i].gate && t->v[j].gate && t->v[j].note == t->v[i].note;
        for (j = 0; j < i && !(t->v[j].gate && t->v[j].note == t->v[i].note); j++)
            ;
        keys += t->v[i].gate && t->v[i].note != note && j == i;
    }
    if (keys > nv)
        return;
    for (n = 0; n < nv / keys; n++) {
        uint32_t b = nv, bc = 99;
        for (i = 0; i < nv; i++) {                      /* this key's own, a free one, a released one, the fullest key's */
            const voice_t *v = &t->v[i];
            uint32_t c = v->gate && v->note == note ? (v->vel & 0x80u ? 99u : 0u) : !v->active ? 1u : !v->gate ? 2u : 20u - cnt[i];
            if (c < bc || (c == bc && c == 2u && v->age < t->v[b].age))
                bc = c, b = i;
        }
        if (b == nv)
            break;
        if (bc >= 2u && t->v[b].gate) {
            for (i = 0; i < nv; i++)
                if (i != b && t->v[i].gate && t->v[i].note == t->v[b].note)
                    cnt[i]--;
        }
        if ((!t->v[b].active || t->v[b].stage == 4u) && !voice_room(t, n > 0))
            break;
        t->v[b].fine = nv > 1u ? (2 * (int32_t)b - (int32_t)(nv - 1u)) * (int32_t)(NVOICE - 1u) / (int32_t)(nv - 1u) * t->p[P_DETUNE] * 56 / 889 : 0;
        voice_start(t, &t->v[b], note, nv >= NVOICE ? vel * 36u / 100u : vel / 2u, from);
        t->v[b].side = (uint8_t)(b & 1u);
        t->v[b].vel |= 0x80u;                           /* (taken, in this loop) */
        JU8_PART(t)->v[b].old = 0;
    }
    for (i = 0; i < nv; i++)
        t->v[i].vel &= 0x7Fu;
}
#endif

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
#ifdef JU8_SVC
        if (t->engine == ENGI_JU8) {                    /* (J-8's SOLO: always the lowest) */
            n = t->mono_stack[i] < n ? t->mono_stack[i] : n;
            continue;
        }
#endif
        if (t->p[P_PRIO] == 1 && t->mono_stack[i] < n)
            n = t->mono_stack[i];
        if (t->p[P_PRIO] == 2 && t->mono_stack[i] > n)
            n = t->mono_stack[i];
    }
    return n;
}

static void mono_remove(track_t *t, uint32_t note)
{
    uint32_t j, k = 0;
    for (j = 0; j < t->nmono; j++)
        if (t->mono_stack[j] != note)
            t->mono_stack[k++] = t->mono_stack[j];
    t->nmono = (uint8_t)k;
}

/* a note-on while the old sound still plays (engine_block) waits here for the new one and lasts there as long as its key
 * was held. While they wait (xp_go): xp_len the blocks since, bit 7 once the key was let go; xp_vel bit 7: a key that was
 * down before the load (its key-up only drops it: it sounded already). Then: xp_len bit 7: the blocks left to its key-up;
 * without it: how much longer a key-up would still come too early by the blocks it waited (xp_vel) */
static uint8_t xp_go[NTRK];
static void ly_note_off(track_t *t, uint32_t note);
static void xp_put(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK, n = t->xp_n;
    if (!xp_go[k]) {
        xp_go[k] = 1;
        t->xp_n = 0;
        for (i = 0; i < n; i++)
            if (t->xp_len[i] & 0x80u)
                ly_note_off(t, t->xp_note[i]);
    }
    for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
        ;
    if (i == t->xp_n && t->xp_n < XP_N)
        t->xp_n++;
    i = i < t->xp_n ? i : t->xp_n - 1u;                 /* (full: the last one is replaced) */
    t->xp_note[i] = (uint8_t)note;
    t->xp_vel[i] = (uint8_t)vel;
    t->xp_len[i] = 0;
}
static void xp_drop(track_t *t, uint32_t i)
{
    for (t->xp_n--; i < t->xp_n; i++) {
        t->xp_note[i] = t->xp_note[i + 1u];
        t->xp_vel[i] = t->xp_vel[i + 1u];
        t->xp_len[i] = t->xp_len[i + 1u];
    }
}

static void ly_note_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = trk_vmode(t);
    if (t->p[P_MUTE])
        return;
    if (snd_pend(t)) {                                  /* a sound load under way: after the fade */
        xp_put(t, note, vel);
        return;
    }
    for (i = 0; i < t->xp_n; i++)                       /* (played again: the off still to come is the old one's) */
        if (t->xp_note[i] == note)
            xp_drop(t, i--);
    vel = mod_note(t, note, vel);                       /* the matrix's VEL / KEY / RAND (1.5.6: VEL as a destination) */
#if FELUCCA_JUNO
    vel = velo_apply(t->engine, vel);                   /* Yei 0.2: the synth's VELOCITY curve (yei_velo.h; J-106 OFF: 127) */
#endif
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any) {                                        /* fresh phrase: LFO retrigger (TRIG NOTE) and fade */
        if (!OWN_PAR(t, P_LTRIG) && !LFO_FREE(t))
            t->lfo_ph = (uint32_t)OWN_PAR(t, P_LPHASE) << 25;
        t->lfo_fade = 0;
#if FELUCCA_JUNO
        juno_lfo_rest(t);
#endif
    }
#ifdef JU8_SVC
    if (t->engine == ENGI_JU8 && mode == V_POLY) {
        t->nmono = 0;
        t->mono_note = 0;
        if (!ju8_keys(t, note))
            return;
        if (t->p[P_VOICE] == V_UNISON) {
            ju8_uni_on(t, note, vel, glide_from(t, note));
            return;
        }
    }
#endif
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        int32_t from = ENGINES[t->engine]->oneshot ? -1 : glide_from(t, note);
        voice_start(t, v, note, vel, from);
#ifdef JU8_SVC
        if (t->engine == ENGI_JU8)
            JU8_PART(t)->v[v - t->v].old = 0;
#endif
#if CZ_FULL
        cz_mix_play(t, v, vel, from, 1);
#endif
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u) {                           /* (full: the oldest goes, or the furthest from winning) */
            uint32_t x = t->mono_stack[0], pr = (uint32_t)t->p[P_PRIO];
#ifdef JU8_SVC
            pr = t->engine == ENGI_JU8 ? 1u : pr;
#endif
            for (i = 0, x = pr == 1u || pr == 2u ? note : x; i < t->nmono && (pr == 1u || pr == 2u); i++)
                x = (pr == 1u) == (t->mono_stack[i] > x) ? t->mono_stack[i] : x;
            mono_remove(t, x);
        }
        if (t->nmono < 8u)
            t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, (T_GLIDE(t) != 0 && (sounding || !GL_HELD(t))) || t->slide_glide);
        else                                            /* LEGATO / UNISON: a held note's envelope goes on */
            mono_play(t, want, vel, !sounding, (T_GLIDE(t) != 0 && (sounding || !GL_HELD(t))) || (sounding && t->slide_glide));
    }
}

static void ly_note_off(track_t *t, uint32_t note)
{
    uint32_t i, mode = trk_vmode(t);
    for (i = 0; i < t->xp_n; i++)                       /* (xp_put: it waited, or still does) */
        if (t->xp_note[i] == note) {
            if (!xp_go[(uint32_t)(t - trk) % NTRK]) {
                if (!(t->xp_len[i] & 0x80u))
                    t->xp_len[i] = 0x80u | t->xp_vel[i];
                return;
            }
            if (t->xp_vel[i] & 0x80u)
                xp_drop(t, i--);
            else if (!(t->xp_len[i] & 0x80u))
                t->xp_len[i] = 0x80u | (t->xp_len[i] ? t->xp_len[i] : 1u);
        }
    if (t->xf_on)
        return;                                         /* (what sounds is fading out) */
    mono_remove(t, note);                              /* a mode change must not retain a released key */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, T_GLIDE(t) != 0);
            } else {
                for (i = 0; i < nv; i++)
                    if (t->v[i].gate) {
                        t->v[i].gate = 0;
                        t->v[i].stage = 3;
                    }
                t->mono_note = 0;
            }
        }
    }
    for (i = 0; i < NVOICE; i++)                        /* a fallback above already has its new pitch */
        if (t->v[i].note == note && t->v[i].gate) {
            t->v[i].gate = 0;
#ifdef JU8_SVC
            if (t->engine == ENGI_JU8 && JU8_PART(t)->v[i].old && (ju8_sw(t->p) & 4) && t->p[P_VOICE] == V_POLY) {
                voice_kill(&t->v[i]);                   /* (POLY 2: not the last chord's) */
                continue;
            }
#endif
            t->v[i].stage = 3;
        }
}

/* a note of track t, wherever it comes from. J-8's pair: track 1's notes go to UPPER, LOWER or both, by KEY MODE; pair_at:
 * the notes each layer has from here, so a key ends where it began when the split point moved meanwhile */
#ifdef JU8_SVC
static uint32_t pair_at[2][4];
#define PAIR_BIT(k, note) (pair_at[k][(note) >> 5 & 3u] >> ((note) & 31u) & 1u)
#define ju8_upper(note) ((int32_t)(note) >= trk[0].p[J8_SPLT])
#endif
static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)
{
#ifdef JU8_SVC
    if (ju8_pair && t == trk) {
        uint32_t k, up = ju8_upper(note);
        for (k = 0; k < 2u; k++)
            if (ju8_pair == 1u || up == (k == 0u)) {
                pair_at[k][note >> 5 & 3u] |= 1u << (note & 31u);
                ly_note_on(&trk[k], note, vel);
            }
        return;
    }
#endif
    ly_note_on(t, note, vel);
}
static void trk_note_off(track_t *t, uint32_t note)
{
#ifdef JU8_SVC
    if (ju8_pair && t == trk) {
        uint32_t k, any = PAIR_BIT(0, note) | PAIR_BIT(1, note);
        for (k = 0; k < 2u; k++)
            if (!any || PAIR_BIT(k, note)) {            /* (none: from before the pair) */
                pair_at[k][note >> 5 & 3u] &= ~(1u << (note & 31u));
                ly_note_off(&trk[k], note);
            }
        return;
    }
#endif
    ly_note_off(t, note);
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    for (i = 0; i < NVOICE && !t->xf_on; i++) {         /* (the old sound fading out: as it is, no release of its own) */
        t->v[i].gate = 0;
        t->v[i].stage = t->v[i].active ? 3 : 0;
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
    xp_go[(uint32_t)(t - trk) % NTRK] = 0;
}

/* A SOUND LOAD: another engine (eng_req) or a preset (seq.c: panic_req / load_req). The main loop writes t->p, so the
 * screens show the new sound at once; the part goes on with the old one, WHOLE (snd_old: every parameter as the part last
 * played it; before, only P_E0..P_E7 were kept and the voices took the new envelope, filter depths, LFO, voice mode and
 * effects in the middle of their sound: a click). The part's output fades to 0 over XF_BLOCKS blocks (tr_begin, fx.c: after
 * DIST, the INSERT and the chorus); then the voices go, the effects' states clear and the new sound starts, with the notes
 * that came meanwhile (xp_put). A load during the fade only changes what comes after it: the last one lands. A part that
 * is silent switches at once. */
#define XF_BLOCKS 6u                                    /* 6 x 32 samples: 4.4 ms */
static int16_t snd_old[NTRK][(P_COUNT + 1u) & ~1u] __attribute__((aligned(4), section(".pool")));   /* (even: whole words) */
static uint8_t snd_snap[NTRK];                          /* the part sounded last block, with snd_old */
static uint8_t tr_on[NTRK];                             /* (fx.c: the part reaches the mix) */
static void part_fx_rest(track_t *t);                   /* fx.c */
static int32_t xf_gain(const track_t *t)                /* the fade's gain at this block's end, Q8 (a raised cosine) */
{
    static const uint8_t G[XF_BLOCKS] = {0, 17, 64, 128, 192, 239};
    return !t->xf_on ? 256 : t->xf ? G[(t->xf - 1u) % XF_BLOCKS] : 0;
}
typedef uint32_t __attribute__((may_alias)) snd_w_t;    /* (two parameters at a time: the ISR) */
#if YEI
/* .. and a complete J-CZ1 sound's envelopes, which are beside them (eng_phase.c cz_tone) */
static cz_tone_t snd_cz[NTRK] __attribute__((aligned(4), section(".pool")));
static void snd_cz_swap(const track_t *t, uint32_t k)
{
    if (t->engine == ENGI_PHASE && (CZ_ISFULL(t->p) || CZ_ISFULL(snd_old[k]))) {
        cz_tone_t q = cz_tone[k];
        cz_tone[k] = snd_cz[k];
        snd_cz[k] = q;
    }
}
#endif
#define SND_W (P_COUNT / 2u)
/* around mix_part (fx.c part_block): the old sound's parameters in t->p while it still plays */
static void snd_swap(track_t *t)
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK;
    snd_w_t *a = (snd_w_t *)(void *)t->p, *b = (snd_w_t *)(void *)snd_old[k];
    int16_t x = t->p[P_COUNT - 1u];
#if YEI
    snd_cz_swap(t, k);
#endif
    for (i = 0; i < SND_W; i++) {
        uint32_t v = a[i];
        a[i] = b[i];
        b[i] = v;
    }
    if (P_COUNT & 1u) {
        t->p[P_COUNT - 1u] = snd_old[k][P_COUNT - 1u];
        snd_old[k][P_COUNT - 1u] = x;
    }
}
static void snd_keep(track_t *t)                        /* nothing pending: what the part played with this block */
{
    uint32_t i, k = (uint32_t)(t - trk) % NTRK;
    const snd_w_t *a = (const snd_w_t *)(const void *)t->p;
    snd_w_t *b = (snd_w_t *)(void *)snd_old[k];
    snd_snap[k] = tr_on[k];
    if (!tr_on[k])
        return;
    for (i = 0; i < SND_W; i++)
        b[i] = a[i];
    snd_old[k][P_COUNT - 1u] = t->p[P_COUNT - 1u];
#if YEI
    if (t->engine == ENGI_PHASE && CZ_ISFULL(t->p))
        snd_cz[k] = cz_tone[k];
#endif
}
static void trk_fade_out(track_t *t)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    if (t->xf_on)
        return;
    if (!xp_go[k])
        t->xp_n = 0;                                    /* (key-ups to come of notes that fade now) */
    t->xf_on = 1;
    t->xf = snd_snap[k] ? XF_BLOCKS : 0u;
}
/* a preset load (seq.c, load_req): the notes held end; those already let go, waiting, still sound on the new sound */
static void trk_load_off(track_t *t)
{
    uint32_t i;
    for (i = 0; i < t->xp_n; i++)
        if (!(t->xp_len[i] & 0x80u))
            xp_drop(t, i--);
    t->nmono = 0;
    t->mono_note = 0;
}
static void trk_load_held(track_t *t)                   /* .. and what waits now was held before the load */
{
    uint32_t i;
    for (i = 0; i < t->xp_n; i++)
        if (!(t->xp_len[i] & 0x80u))
            t->xp_vel[i] |= 0x80u;
}
/* at each block start (events_block), before any note of the block */
static void engine_block(track_t *t)
{
    uint32_t i, j, n, k = (uint32_t)(t - trk) % NTRK;
    je_gl_block(&gl_p[k]);
    if (T_GLIDE(t) && !t->v[0].active)               /* (the mono note's glide goes on: mono_play) */
        glide_tick(t, &t->v[0]);
    for (i = 0; i < t->xp_n; i++)
        if (xp_go[k]) {
            t->xp_len[i] += t->xp_len[i] < 0x7Fu;
        } else if (!(--t->xp_len[i] & 0x7Fu)) {
            n = t->xp_note[i];
            j = t->xp_len[i];
            xp_drop(t, i--);
            if (j)                                      /* a note let go while it waited, or soon after: its key-up */
                ly_note_off(t, n);
        }
    if (t->eng_req != t->engine)
        trk_fade_out(t);
    if (t->xf_on && t->xf)
        return;                                         /* still fading (fx.c part_block counts down) */
    if (t->xf_on == 1u) {                               /* faded to 0: gone */
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
            vdc[k][i].next = 0;                         /* (QA Y06-01: a second waiting key took the old sound's step) */
            vdc[k][i].re = 0;
        }
        t->nmono = 0;
        t->mono_note = 0;
        je_gl_reset(&gl_p[k]);                          /* (the new sound's first note does not glide) */
        part_fx_rest(t);
        vdc_r[k][0] = vdc_r[k][1] = 0;
        snd_snap[k] = 0;
        t->xf_on = 2;
    }
    if (snd_busy[k])
        return;                                         /* the main loop is still writing the new one */
    if (t->engine != eng_idx(t->eng_req))
        for (i = 0; i < NVOICE; i++)                    /* (Yei 0.4, QA A-01: another engine reads its slots as its */
            memset(t->v[i].s, 0, sizeof t->v[i].s);     /* own: J-CZ1's FOLD marker in s[4] was J-106's filter) */
    t->engine = eng_idx(t->eng_req);
    eng_mem_claim(t);                                   /* its state region, before the waiting notes (or an engine set
                                                         * directly: power-on, a test) */
    t->xf_on = 0;
    if (!xp_go[k])
        return;
    xp_go[k] = 0;
    n = t->xp_n;
    t->xp_n = 0;
    for (i = j = 0; i < n; i++) {
        uint32_t note = t->xp_note[i], len = t->xp_len[i], vel = t->xp_vel[i];
        ly_note_on(t, note, vel & 0x7Fu);
        if (!(vel & 0x80u) && len) {
            t->xp_note[j] = (uint8_t)note;
            t->xp_vel[j] = len & 0x7Fu;
            t->xp_len[j++] = (uint8_t)len;
        }
    }
    t->xp_n = (uint8_t)j;
}

/* ENV SYNC (1.5, #175; P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as note values of the tempo (BPM, or the external
 * clock's measured tempo: fx.c beat_samples, as LFO 2 SYNC). The part's three steps (t->esync_k), made once a block
 * before its voices (track_render), as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms:
 * the attack's linear step 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way
 * after T), here as x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The
 * coefficient is Q16 as ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %).
 * Value 0 (and a time below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked
 * up once a block here instead of once a voice in env_tick: the same numbers) */
static uint32_t beat_samples(void);                /* (fx.c) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
#if FELUCCA_CPU2
#define T_ESYNC(t) ((t)->esync_k)                       /* the part's own (two cores render parts at once) */
#else
static uint32_t esync_k[3];      /* ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick) */
#define T_ESYNC(t) esync_k                              /* (one core: one for the part rendering, as up to 1.6) */
#endif
static uint32_t esync_one(uint32_t quarter, int32_t v, uint32_t i)
{
    uint32_t u = ESYNC_UNITS[esync_idx(v)], T = quarter * u / 96u, x, x2, x3, x4;   /* T: samples */
    if (T < CTL)
        return i ? ENV_EXP[0] : ENV_LIN[0];
    if (!i)
        return ((1u << 24) * CTL + T / 2u) / T;
    x = (9646899u + T / 2u) / T;                        /* 4.6 CTL (CTL 32), Q16, rounded */
    if (x > 49152u)                                     /* (below ~200 samples: 0.75, the series 0.3 % low) */
        x = 49152u;
    x2 = x * x >> 16;
    x3 = x2 * x >> 16;
    x4 = x3 * x >> 16;
    x = x - x2 / 2u + x3 / 6u - x4 / 24u;
    return x < 1u ? 1u : x > 65535u ? 65535u : x;
}
static __attribute__((noinline)) void esync_coef(track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    const int16_t *p = t->p;
    if (OWN_PAR(t, P_ESYNC)) {
        uint32_t q = beat_samples();
        T_ESYNC(t)[0] = esync_one(q, p[P_ATK], 0);
        T_ESYNC(t)[1] = esync_one(q, p[P_DEC], 1);
        T_ESYNC(t)[2] = esync_one(q, p[P_REL], 2);
    } else {                                            /* OFF: the tables, as always */
        T_ESYNC(t)[0] = ENV_LIN[p[P_ATK] & 127];
        T_ESYNC(t)[1] = ENV_EXP[p[P_DEC] & 127];
        T_ESYNC(t)[2] = ENV_EXP[p[P_REL] & 127];
#if YEI
        if (t->engine == ENGI_POLYMOD) {                /* (0.7) J-PRO: the original's programs' longer times */
            yei_pro_tick++;
            T_ESYNC(t)[1] = yei_pro_k(p, P_DEC, 0);
            T_ESYNC(t)[2] = yei_pro_k(p, P_REL, 1);
        }
        if (t->engine == ENGI_WHEEL)                    /* J-FISA: a contact, whatever a CC says (eng_wheel.c fisa_only) */
            T_ESYNC(t)[0] = ENV_LIN[0], T_ESYNC(t)[2] = ENV_EXP[8];
        if (t->engine == ENGI_LADDER)                   /* J-MINI: no release of its own, the DECAY switch's */
            T_ESYNC(t)[2] = MINI_DECAY(p) ? T_ESYNC(t)[1] : ENV_EXP[4];
#endif
    }
}

/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
/* VINTAGE (P_VINT, shared/engines/je_vint.h, the same as LIVEnPERF's): each voice's own tuning, cutoff and envelope speed.
 * J-FISA's by the note's name (twelve oscillators, the octaves divided), J-B3's by its wheels, PHYS by the key; the engines
 * that take their pitch in 1/16 semitones in those steps; DRUM none. J-106's envelopes are its processor's, the same in
 * every voice: only its tuning and filter differ */
static uint32_t vint_clk[NTRK];                         /* each part's blocks (its drift) */
static uint32_t vint_how(uint32_t e)
{
    return e == ENGI_WHEEL ? JE_VINT_NOTES : e == ENGI_TONE ? JE_VINT_KEYS | JE_VINT_GEARS : e == ENGI_PHYS ? JE_VINT_KEYS :
           e == 3u /* LOFI */ || e == ENGI_SAMPLE || e == 8u /* GRAIN */ || e == 11u /* NOISE */ ? JE_VINT_STEP : 0u;
}
static __attribute__((noinline)) void vint_voice(const track_t *t, const voice_t *v, int32_t *q, int32_t *cut)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    je_vint(t->p[P_VINT], vint_how(t->engine), k, (uint32_t)(v - t->v), v->note, v->age, vint_clk[k], q, cut);
}
/* stage s's step or coefficient k (0 ATK, 1 DEC, 2 REL) as voice v has it */
static uint32_t vint_k(const track_t *t, const voice_t *v, uint32_t s, uint32_t k)
{
#ifdef JU8_SVC
    if (t->engine == ENGI_JU8 && (t->p[J8_SW] & 2) && v->note < 60u)     /* J-8: ENV-2's KEY FOLLOW */
        k = (uint32_t)(((uint64_t)k * ju8_kf(v->note) + 255u) >> 8);
#endif
    return !t->p[P_VINT] ? k : je_vint_env(t->p[P_VINT], (uint32_t)(t - trk), (uint32_t)(v - t->v), k, s ? 65535u : 1u << 24);
}
static int32_t env_tick(track_t *t, voice_t *v)
{
    const int16_t *p = t->p;
    int32_t sus = (int32_t)p[P_SUS] << 17;              /* Q24 */
#if FELUCCA_JUNO
    if (juno_native(t) && !p[P_ESYNC])
        return juno_env(t, v);
#endif
    switch (v->stage) {
    case 1:
#if YEI
        if ((t->engine == ENGI_POLYMOD && t->p[P_FM2_ATK]) ||   /* J-PRO, but what was saved before 0.6.4 (eng_polymod.c PM_LAW 0) */
            (t->engine == ENGI_OBX && t->p[P_FM4_DEC] == 3))    /* .. and J-OBX (its envelope chip: the same RC to a 1.3) */
            v->env = je_pro_atk(v->env, vint_k(t, v, 0, T_ESYNC(t)[0]));
        else
#endif
        v->env += (int32_t)vint_k(t, v, 0, T_ESYNC(t)[0]);                  /* ATK's step (esync_coef: the table's, or ENV SYNC's) */
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, vint_k(t, v, 1, T_ESYNC(t)[1]));
        break;
    case 3:
        v->env -= mulq16(v->env, vint_k(t, v, 2, T_ESYNC(t)[2]));
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: track_render fades it */
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

/* SPREAD (#148, fx.c mix_spread): while T_SPREAD(t) (mix_part sets it for the part it renders), track_render renders
 * the voices of side 0 into the part's spread_buf and the others into out, then adds spread_buf to out: out is every
 * voice, as always (the engines add into either the same way), spread_buf the left ones. A cost per block, none per
 * voice. A buffer per part (the two cores render parts at once, fx.c mix_block) */
#if FELUCCA_CPU2
#define T_SPREAD(t) ((t)->spread_on)
static int32_t spread_buf[NTRK][CTL];
#define SPREAD_BUF(t) spread_buf[C1_PI(t)]
#define SPREAD_CLEAR(t) spread_clear(SPREAD_BUF(t))
#define SPREAD_SUM(out, t) spread_sum(out, SPREAD_BUF(t))
static __attribute__((noinline)) void spread_clear(int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        sb[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out, const int32_t *sb)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += sb[i];
}
#else                                                   /* one core: one flag and one buffer, as up to 1.6 */
static uint8_t spread_on;
#define T_SPREAD(t) spread_on
static int32_t spread_buf[CTL];
#define SPREAD_BUF(t) spread_buf
#define SPREAD_CLEAR(t) spread_clear()
#define SPREAD_SUM(out, t) spread_sum(out)
static __attribute__((noinline)) void spread_clear(void)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        spread_buf[i] = 0;
}
static __attribute__((noinline)) void spread_sum(int32_t *out)
{
    uint32_t i;
    for (i = 0; i < CTL; i++)
        out[i] += spread_buf[i];
}
#endif

#if FELUCCA_JUNO
/* J-OBX's voices each at a place of its own (eng_obx.c OBX_PL): it adds a voice to out whole, and its left part here */
static int32_t *obx_side(const track_t *t)
{
    return T_SPREAD(t) && t->engine == ENGI_OBX && t->p[P_FM4_DEC] > 1 ? SPREAD_BUF(t) : 0;
}
#endif

/* a voice started again in the middle of its sound (the same note again, a steal, UNISON) goes on from where it was:
 * what its engine set back (phases, filters, gains) is a step, taken out here and let go of in ~4 ms */
static __attribute__((noinline)) void voice_smooth(int32_t *r, int32_t *out, uint32_t n)
{
    uint32_t i;
    int32_t d = *r;
    for (i = 0; i < n; i++) {
        out[i] += d;
        d -= (d + (d > 0 ? 63 : 0)) >> 6;
    }
    *r = d;
}
/* the voice's level at this block's end (Q15): never from its held level to 0 in less than ~2.2 ms, whatever REL (GATE
 * too: nothing of it for a slower one), nor J-106's from 0 to full in less than ~1.5 ms; one given up falls to 0 in
 * VK_BLOCKS. A hit (DRUM) ends as its engine says */
static int32_t voice_soft(const track_t *t, voice_t *v, vdc_t *d, int32_t a0, int32_t a1, int hit)
{
    int32_t rise = FELUCCA_JUNO && t->engine == ENGI_JUNO ? 16384 : 32767;
    if (v->stage == 4u) {
        if (d->kill > VK_BLOCKS || !d->kill)
            d->kill = VK_BLOCKS;
        a1 = a0 - a0 / (int32_t)d->kill;
        if (!--d->kill || !a0) {
            v->active = 0;
            v->stage = 0;
            v->env = 0;
        }
        return a1;
    }
    if (v->gate) {
        if (a1 > a0 + rise)
            a1 = a0 + rise;
        d->ref = (uint16_t)a1;
    } else if (!hit && a1 < a0 - (int32_t)d->ref / 3 - 1) {
        a1 = a0 - (int32_t)d->ref / 3 - 1;
        if (a1 > 0 && !v->active) {                     /* (its envelope is over: one more block) */
            v->active = 1;
            v->stage = 3;
        }
    }
    return a1 < 0 ? 0 : a1;
}

/* render one block of a part into out (cleared here); returns the voices rendered */
/* Channel bend is live performance state, outside projects/presets. Q8 semitones. */
static int32_t midi_bend_q8[NTRK], midi_bend_target[NTRK];
/* (Yei, two cores) a part's voices on both cores. track_render works out every sounding voice's block first (its
 * envelope, glide and modulation: c1v_q, in the voices' order, on this core), then the engine renders them: the
 * first ones here, the rest on the second core into buffers of its own (c1v_buf: out, and SPREAD's left), added in
 * afterwards. An engine's render writes its own voice and adds into the buffers it is given, and the sums are
 * integers: the block is bit for bit one core's, whatever the share (tests/yei_c1v_test.c, under ThreadSanitizer
 * too). No second core (the host, one that did not answer or was given up): every voice here, as ever */
#if YEI && FELUCCA_CPU2
#define YEI_C1V 1
#ifndef C1_RUN
#define C1_ON() 0
#define C1_RUN(fn, arg) 0
#define C1_WAIT() 0
#endif
#ifndef C1_MARK                                         /* (as C1_WAIT: a build that hands no job over) */
#define C1_MARK() ((void)0)                             /* the second core: the voices of its job are done */
#define C1_WAIT_MARK() 0                                /* this one waits for that: 0 = they are */
#endif
/* the reverb and the delay on the second core (fx.c c1fx_*), in the job of the lent voices, after them */
#define YEI_C1FX 1
static uint8_t c1fx_on = 1;                             /* on from the start; the console's "c1fx 0|1", for measuring */
static uint8_t c1fx_due, c1fx_busy, c1fx_fail;          /* this block's still to be handed over; in the job running; lost */
static uint32_t c1fx_lost;                              /* times the second core stopped with them */
static void c1fx_render(void);                          /* fx.c */
#ifndef C1FX_SHARE                                      /* of q voices, how many go with them: half, as they weigh about
                                                         * what this core has besides its voices (counted on the host) */
#define C1FX_SHARE(q) (c1v_set < 0 ? (q) / 2u : (uint32_t)c1v_set)
#endif
static int8_t c1v_set = -1;                             /* the console's "c1v N": voices the second core takes of a part,
                                                         * at most; 0 none (one core's block, as ever), -1 its share */
#ifndef C1V_SHARE                                       /* of q voices, how many the second core renders: more than
                                                         * half, this core has the effects and the mix after them */
#define C1V_SHARE(q) (c1v_set < 0 ? ((q) * 5u + 4u) / 8u : (uint32_t)c1v_set)
#endif
#ifndef C1V_TICKS                                       /* a clock for the second core's time in a block (0: none) */
#define C1V_TICKS() 0u
#endif
/* The share, balanced by the time each core took in the blocks before (a voice here and there, the effects, what this
 * core has after its voices, all smoothed over 8 blocks): the one that leaves the block the shortest. A fixed half left
 * this core waiting with dear voices and the reverb and the echo on (J-PRO on the Pro: 98 % of a block, 2026-12-26). The
 * sound does not depend on it (above). No clock, or nothing timed yet: C1FX_SHARE, C1V_SHARE; "c1v N": N */
typedef struct { int32_t v0, v1; } c1b_t;               /* a voice's ticks on this core, on the second */
static c1b_t c1b[32];                                   /* .. of each engine: another synth loaded starts from its own,
                                                         * not from the last one's (J-PRO's first chord, 98 % on the Pro) */
static int32_t c1b_fx, c1b_post;                        /* the effects' there; this core's after its last voice */
static uint32_t c1b_t1, c1b_tf;                         /* its last job's voices, effects (read after the wait) */
static uint32_t c1b_end, c1b_wait;                      /* when that was (0: no voice this block); its waits since */
static void c1b_to(int32_t *a, int32_t t)
{
    *a += *a ? (t - *a) / 8 : t;
}
static uint32_t c1b_share(uint32_t e, uint32_t q, uint32_t fx, uint32_t dflt)      /* of q voices, with the effects or not */
{
    const c1b_t *b = &c1b[e & 31u];
    int32_t v1 = b->v1 ? b->v1 : b->v0, best = 0x7FFFFFFF;
    uint32_t k, r = 0;
    if (c1v_set >= 0 || !b->v0)
        return dflt;
    for (k = 0; k < q; k++) {
        int32_t here = (int32_t)(q - k) * b->v0, there = (int32_t)k * v1, t = (here > there ? here : there) + c1b_post;
        if (fx && there + c1b_fx > t)
            t = there + c1b_fx;
        if (t < best)
            best = t, r = k;
    }
    return r;
}
/* the engines whose voices may be shared (bit e: engine e), each one after tests/yei_c1v_test.c passed with it, under
 * ThreadSanitizer too: J-FISA (WHEEL), J-106, J-MINI, J-PRO, J-C80, J-B3, J-OBX, J-8, J-DX7 (FM6), J-CZ1 (PHASE). J-MINI
 * and J-CZ1 with their noise on stay here (c1v_noise). Not J-BEAT (nothing to gain) */
#ifndef C1V_ENGINES
#define C1V_ENGINES (1u << ENGI_WHEEL | 1u << ENGI_JUNO | 1u << ENGI_LADDER | 1u << ENGI_POLYMOD | 1u << ENGI_DUAL | \
                     1u << ENGI_TONE | 1u << ENGI_OBX | 1u << ENGI_JU8 | 1u << ENGI_FM6 | \
                     1u << ENGI_PHASE)
#endif
typedef struct { voice_t *v; vdc_t *d; vmod_t m; uint8_t left, i; } c1v_rec_t;
static c1v_rec_t c1v_q[NVOICE];
static int32_t c1v_buf[2][CTL];                         /* the second core's: out, SPREAD's left */
static int32_t c1v_r[2][2];                             /* each core's part of vdc_r this block */
static track_t *c1v_t;
static uint32_t c1v_n, c1v_blocks, c1v_lost;             /* blocks shared; times its voices were given up */
static uint32_t c1v_job_max, c1v_wait_max;              /* the second core's longest block, this core's longest wait (ticks) */
static uint8_t c1v_placed;
static int32_t c1v_step[2];                             /* where the voices lent this block point to (vdc_t.next), as vdc_r:
                                                         * the step they leave if they are lost */
int32_t yei_pro_l16[NVOICE];                            /* (eng_polymod.c PRO_LFO16: each voice's, not one for all) */

/* a noise the part's voices draw one after the other (je_mini.c mini_noise, je_cz1.c cz_lines: LINE's NOISE, now or in
 * a voice's last block, which the change is crossfaded from): on one core, in order. J-PRO's and J-OBX's places in theirs
 * are taken before the split (pro_prep, obx_prep) */
static int c1v_noise(track_t *t, uint32_t q)
{
    if (t->engine == ENGI_PHASE) {
        if (cz_noisy(CZ_ISFULL(t->p) ? cz_fsig(t->p) : cz_sig(t->p)))
            return 1;
        while (q--) {
            const cz_mix_t *x = cz_mx(t, &CZ_MEM(t)->v[(uint32_t)(c1v_q[q].v - t->v) % NVOICE]);
            if (cz_noisy(c1v_q[q].v->s[7]) || (x && cz_noisy(cz_fsig(x->p))))
                return 1;
        }
    }
    return (t->engine == ENGI_LADDER && MINI_V2(t->p) && t->p[MINI_SW] & 8 && t->p[MINI_NL] > 0);
}
static void c1v_do(uint32_t core, uint32_t a, uint32_t b, int32_t *out, int32_t *left)
{
    track_t *t = c1v_t;
    const engine_t *e = ENGINES[t->engine];
    uint32_t n = c1v_n, k;
    for (k = a; k < b; k++) {
        c1v_rec_t *q = &c1v_q[k];
        int32_t *vb = q->left ? left : out, b0 = vb[0], b1 = 2 * vb[n - 1u] - vb[n - 2u];
        e->render(t, q->v, vb, n, &q->m);
        if (q->d->re) {                                 /* started again while it sounded: from where it was */
            c1v_r[core][q->left] += q->d->next - (vb[0] - b0);
#if FELUCCA_JUNO
            if (c1v_placed)
                c1v_r[core][1] += mulq15((q->d->next - (vb[0] - b0)) >> 2, OBX_PL[q->i]) * 4;
#endif
        }
        q->d->re = 0;
        q->d->next = 2 * vb[n - 1u] - vb[n - 2u] - b1;
    }
}
static void c1v_job(uint32_t arg)                       /* the second core's: the voices arg & 255 .. arg >> 8 & 255 */
{                                                       /* (none when equal); arg >> 16: then the effects (fx.c) */
    uint32_t i, a = arg & 255u, b = arg >> 8 & 255u, t0 = C1V_TICKS();
    if (a < b) {
        for (i = 0; i < c1v_n; i++)
            c1v_buf[0][i] = c1v_buf[1][i] = 0;
        c1v_r[1][0] = c1v_r[1][1] = 0;
        c1v_do(1, a, b, c1v_buf[0], c1v_buf[1]);
        c1b_t1 = C1V_TICKS() - t0;
    }
    if (arg >> 16) {
        uint32_t f0 = C1V_TICKS();
        C1_MARK();                                      /* the voices are the first core's from here on */
        c1fx_render();
        c1b_tf = C1V_TICKS() - f0;
    }
    t0 = C1V_TICKS() - t0;
    if (t0 > c1v_job_max)
        c1v_job_max = t0;
}
/* (engines/src/eng_wheel.c FS_CORE) the second core renders into c1v_buf alone */
static uint32_t c1v_core(const int32_t *out) { return out == c1v_buf[0] || out == c1v_buf[1]; }
#if FELUCCA_JUNO
/* J-OBX's left buffer for the voice it renders into out: the second core's when out is */
static int32_t *obx_side_o(const track_t *t, const int32_t *out)
{
    int32_t *l = obx_side(t);
    return l && out == c1v_buf[0] ? c1v_buf[1] : l;
}
#endif
#endif

static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* TUNE in cents: whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
#if YEI
    int32_t cents = song.g[G_TUNE] + (t->engine == ENGI_LADDER ? (p[MINI_TUNE] - 64) * 4 : 0);   /* (J-MINI: its own TUNE too) */
#else
    int32_t cents = song.g[G_TUNE];
#endif
    int32_t tune = cents >= 0 ? cents * 16 / 100 : -((-cents * 16 + 99) / 100);
    int32_t tune_fine = (cents * 16 - tune * 100) * 2367 / 16000;            /* rest, in 1/4096 (1 ct = 2.367) */
    int32_t bend, bend16, bend_fine;
    uint32_t ti = (uint32_t)(t - trk);
    if (e == &ENG_DRUM) {
        midi_bend_q8[ti] = midi_bend_target[ti] = 0;
    } else {
        int32_t d = midi_bend_target[ti] - midi_bend_q8[ti];
        /* ~6 ms smoothing, with an exact landing (no permanent small offset). */
        midi_bend_q8[ti] += d > 0 ? (d < 4 ? d : (d + 3) / 4) : (d > -4 ? d : (d - 3) / 4);
    }
    bend = midi_bend_q8[ti];
#ifdef JU8_SVC
    if (t->engine == ENGI_JU8)                          /* J-8: the engine's, to each of its VCOs and its VCF by its own depth */
        ju8_bend[ti % NPART] = bend, bend = 0;
    if (t->engine == ENGI_OBX)                          /* J-OBX: to each of its oscillators (OSC 2 ONLY) */
        obx_bend[ti % NPART] = bend, bend = 0;
#endif
#ifdef YEI_PRO_BLOCK
    if (t->engine == ENGI_POLYMOD) {                    /* (0.7.3: J-PRO's ENV AMOUNT glides, eng_polymod.c) */
        int on = 0;
        for (i = 0; i < NVOICE && !on; i++)
            on = t->v[i].active && ((uint32_t)t->v[i].s[5] >> 15);   /* (a voice past its first block: je_pro.c) */
        yei_pro_block(ti, p, on);
    }
#endif
#if YEI
    /* Yei 0.3: the mod wheel is vibrato on J-MINI, J-PRO, J-FISA and J-C80 too (J-106's comes from its LFO, below): a
     * sine of its own at 5.5 Hz, +-50 cents at 127, added to the bend (q8 semitones: the fine part goes through the
     * voices' fine factor, no 1/16 semitone steps). The wheel at 0: nothing, the sound as before */
#if YEI     /* the organs' wheel makes no vibrato: J-B3's is the expression pedal (seq.c b3_pedal), J-FISA's
             * original has none (JJ, 26-Dec: and no rotary) */
#define VO_ROT_WHEEL(e) ((e) == ENGI_WHEEL || (e) == ENGI_TONE)
#else
#define VO_ROT_WHEEL(e) 0
#endif
    /* (0.7) J-PRO with WHEEL-MOD (eng_polymod.c PRO_WM under 8): the wheel brings its LFO to the destinations chosen,
     * below, and not this vibrato */
    if (t->mw && !VO_ROT_WHEEL(t->engine) && !(t->engine == ENGI_POLYMOD && p[P_FM4_LEVEL] < 8) && !(t->engine == ENGI_LADDER && p[P_FM2_ATK] >= 2 && (p[P_FM4_DEC] & 96)) && ((1u << t->engine) & (1u << ENGI_LADDER | 1u << ENGI_POLYMOD | 1u << ENGI_WHEEL | 1u << ENGI_DUAL | 1u << ENGI_TONE |
                                                        1u << ENGI_PHASE))) {
        static uint32_t vib_ph[NTRK];
        vib_ph[ti] += (uint32_t)(5.5 * 4294967296.0 / FS) * n;
        bend += (osc_sine(vib_ph[ti]) * (int32_t)t->mw) >> 15;
    }
#endif
    bend16 = bend >= 0 ? bend / 16 : -((-bend + 15) / 16);
    bend_fine = (bend - bend16 * 16) * 2367 / 2560;
    uint32_t nr = 0;
#if FELUCCA_JUNO
    int placed = obx_side(t) != 0;
#else
    const int placed = 0;
#endif
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (MOD(t).on && MOD(t).ldep < 32767)                     /* the matrix's DEPTH (mod.c) */
        lfo = mulq15(lfo, MOD(t).ldep);
    int32_t ld_pit = p[P_LD_PIT], ld_flt = p[P_LD_FLT], ld_shp = p[P_LD_SHP], wlfo = lfo;   /* the LFO's depths; J-PRO's WHEEL-MOD: */
#if YEI
    if (t->engine == ENGI_POLYMOD && p[P_FM4_LEVEL] < 8) {                                  /* by the wheel, where its switches say */
        if (p[P_FM4_SUS] > 0 && p[P_FM4_SUS] <= 100) {   /* (0.7, JJ) SOURCE MIX (eng_polymod.c PRO_WMIX): this much of it
                                                         * noise, a new value a block, the rest the LFO */
            static uint32_t wn = 90001u;
            wn = wn * 1664525u + 1013904223u;
            wlfo = (lfo * (100 - p[P_FM4_SUS]) + ((int32_t)(wn >> 16) - 32768) * p[P_FM4_SUS]) / 100;   /* (0.7.5, QA S27-07:
                                                         * the wheel's source alone: mixed into lfo it was noise in LFO > AMP's
                                                         * volume too, the wheel at 0 or not) */
        }
        wlfo = wlfo * (int32_t)t->mw / 127;
        ld_pit = p[P_FM4_LEVEL] & 1 ? ld_pit : 0;
        ld_shp = p[P_FM4_LEVEL] & 2 ? ld_shp : 0;
        ld_flt = p[P_FM4_LEVEL] & 4 ? ld_flt : 0;
    }
    /* (0.7, JJ) J-MINI with the original's panel (eng_ladder.c MINI_LAW 2): the MODULATION MIX of two sources, by the
     * wheel plus MINI_MAMT, to the oscillators and the filter where their switches say. This block's second source (the
     * LFO, or noise: a new value a block) and the amount; the first is each voice's own, below */
    int32_t mini_b = 0, mini_d = 0;
    if (t->engine == ENGI_LADDER && p[P_FM2_ATK] >= 2 && (p[P_FM4_DEC] & 96)) {
        static uint32_t mn = 70001u;
        mn = mn * 1664525u + 1013904223u;
        mini_b = p[P_FM4_SUS] & 4 ? lfo : (int32_t)(mn >> 16) - 32768;
        mini_d = clamp((int32_t)t->mw + p[P_FM4_LEVEL], 0, 127);
    }
#endif
    if (T_SPREAD(t))
        SPREAD_CLEAR(t);
#if FELUCCA_CPU2 && !YEI
    track_lfo_adv(t);                                   /* (the rest of its block after the parts: fx.c mix_block) */
#else                                                   /* (the Yei's two cores share voices, not parts: the LFO's whole
                                                         * block here, as with one core; J-106 reads it in its render) */
    track_lfo_tick(t);
#endif
    vint_clk[ti % NTRK]++;
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
#if YEI
    for (i = 0; i < NVOICE && !t->v[i].active; i++)
        ;                                               /* (a pair's LOWER that has left, muted and silent: nothing to do) */
    if (e->block && (ti == 0u || !p[P_MUTE] || i < NVOICE))
#else
    if (e->block)                                       /* the engine's per-part work (WHEEL: bars, rotor) */
#endif
        e->block(t);
#if YEI
    if (t->engine == ENGI_FM6 && fm6_alg_new[ti % NTRK]) {   /* (J-DX7, ALGORITHM turned: other operators sound) */
        fm6_alg_new[ti % NTRK] = 0;
        for (i = 0; i < NVOICE; i++)
            if (t->v[i].env_out)
                vdc[ti % NTRK][i].re = 1;
    }
#endif
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vdc_t *d = &vdc[ti % NTRK][i];
        vmod_t m;
        int32_t env, pitch, fine, lfof, *vb, b0, b1, vq = 0, vc = 0;
        if (!v->active)
            continue;
        {
            uint32_t up = v->stage == 4u;               /* given up: its engine does not bring it back (J-CZ1's DCA) */
            env = env_tick(t, v);
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                if (e->done(t, v)) {
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->env = v->env_out = 0;
                    continue;
                }
                v->env = 1 << 24;                       /* (the ADSR's release never ends it) */
                env = 32767;
            }
            m.envq15 = e->ownenv ? 0 : env;             /* (Jr-106: the VCF follows the ADSR with the VCA in GATE too) */
            if (e->amp)                                 /* the engine's own amplitude curve */
                env = e->amp(t, v, env);
            if (up)
                v->stage = 4;
#if !FELUCCA_JUNO
            m.envq15 = e->ownenv ? 0 : env;
#else
            if (t->engine != ENGI_JUNO)
                m.envq15 = e->ownenv ? 0 : env;
            if (t->engine == ENGI_POLYMOD)              /* J-PRO (0.6.4): the filter envelope, POLY MOD's too */
                m.envq15 = polymod_fenv(t, v, m.envq15);
#endif
#if FELUCCA_JUNO
            if (t->engine == ENGI_JUNO && velo_get(0) == VELO_OFF)   /* Jr-106: no velocity, as the Juno-106 (every key */
                m.amp1 = mulq15(env, 127 * 258);                     /* full, UNISON too); Yei 0.2: MENU's VELO OFF */
            else
#endif
            m.amp1 = e->ownenv ? env : mulq15(env, v->vel * 258);
            if (p[P_LD_AMP])
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            m.amp0 = v->env_out;
            m.amp1 = voice_soft(t, v, d, m.amp0, m.amp1, e->oneshot);
            v->env_out = m.amp1;
        }
        if ((v->pitch_cur != v->pitch16 || gl_fr[ti % NTRK][i]) && !(t->engine == ENGI_DUAL && c8_hold(t, v)))
            glide_tick(t, v);
        if (!env && !m.amp0 && v->stage == 2 && !e->sampled)
        {                                               /* held at a silent sustain (SUS 0): nothing to render */
            d->next = 0;
            d->re = 0;
            continue;
        }
        pitch = (t->engine == ENGI_DUAL ? c8_step(t, v->pitch_cur) : v->pitch_cur) + tune + bend16 + ((wlfo * ld_pit * 3) >> 15) + ((m.envq15 * p[P_ED_PIT] * 3) >> 15);
#if YEI
        int32_t mini_m = 0;
        if (mini_d) {                                   /* J-MINI's modulation: oscillator 3 as it is now, or the filter's contour */
            uint32_t ph3 = v->ph[2], w3 = (uint32_t)p[P_FM3_ATK] % 7u;
            int32_t a = p[P_FM4_SUS] & 2 ? clamp((v->s[6] & ((1 << 25) - 1)) >> 9, 0, 32767)
                        : w3 == 0u ? osc_tri(ph3) : w3 == 1u ? 32767 - (int32_t)(ph3 >> 16) : w3 == 2u ? (int32_t)(ph3 >> 16) - 32768
                        : ph3 < (w3 == 4u ? 0x49374BC6u : w3 == 5u ? 0x249BA5E3u : 0x80000000u) ? 32767 : -32767;
            mini_m = (a * (127 - p[P_FM4_REL]) + mini_b * p[P_FM4_REL]) / 127 * mini_d / 127;
            if (p[P_FM4_DEC] & 32)                      /* OSCILLATOR MODULATION: an octave either way with the wheel up; MINI_CAL: 18 to 23 semitones from end to end (the manual, 5-37) */
                pitch += (mini_m * (p[P_FM2_ATK] >= 3 ? 164 : 192)) >> 15;
        }
#endif
        lfof = 0;
#if YEI
#ifdef YEI_C1V
#define yei_pro_lfo16 yei_pro_l16[i]
#else
        extern int32_t yei_pro_lfo16;
#endif
        yei_pro_lfo16 = 0;
        if (t->engine == ENGI_POLYMOD && (p[P_FM3_ATK] & 96)) {   /* J-PRO: the vibrato on one oscillator (je_pro.c) */
            yei_pro_lfo16 = (wlfo * ld_pit * 3) >> 15;
            pitch -= yei_pro_lfo16;
        }
#ifdef YEI_C1V
#undef yei_pro_lfo16
#endif
#endif
#if FELUCCA_JUNO
        if (t->engine == ENGI_JUNO) {                   /* Jr-106: the MOD wheel is the bender lever pushed: vibrato from */
            lfof = (t->lfo_val * (int32_t)t->mw * 3) >> 12;   /* the LFO, past its DELAY; full: +-0.75 st (1/16 st, Q8) */
            if (p[P_ED_FX] & 2) {                       /* .. and the LFO's own depth, the 106's (je_106.c) */
                pitch -= (lfo * p[P_LD_PIT] * 3) >> 15;
                lfof += juno_vib(lfo, p[P_LD_PIT]);
            }
            pitch += lfof >> 8;
            lfof = p[P_ED_FX] & 2 ? ((lfof & 255) * 948) >> 14 : 0;   /* (the rest, finer than 1/16 st: no steps in a
                                                         * slow vibrato; not in a sound saved before 0.6.4) */
        }
#endif
#if FELUCCA_JUNO
        if (t->engine == ENGI_TONE && p[TONE_LAW] && p[P_LD_PIT]) {   /* J-B3 (0.6.5): as its scanner, 8.8 cents a step (3: V3, */
            pitch -= (lfo * p[P_LD_PIT] * 3) >> 15;                   /* +-26), smooth (1/16 st, Q8) */
            lfof = (((lfo * p[P_LD_PIT]) >> 7) * 360) >> 8;
            pitch += lfof >> 8;
            lfof = ((lfof & 255) * 948) >> 14;
        }
#endif
#if FELUCCA_JUNO
        if (t->engine == ENGI_DUAL && ld_pit) {          /* J-C80's SUB OSCILLATOR to the VCO: its own law, as smooth (1/16 st, Q8) */
            pitch -= (wlfo * ld_pit * 3) >> 15;
            lfof = c8_vib(wlfo, ld_pit);
            pitch += lfof >> 8;
            lfof = ((lfof & 255) * 948) >> 14;
        }
#endif
#if CZ_FULL
        if (t->engine == ENGI_PHASE && CZ_ISFULL(p) && ld_pit) {      /* J-CZ1's own VIBRATO depth, as smooth (1/16 st, Q8) */
            pitch -= (wlfo * ld_pit * 3) >> 15;
            lfof = (wlfo * cz_vdepth(p)) >> 9;
            pitch += lfof >> 8;
            lfof = ((lfof & 255) * 948) >> 14;
        }
#endif
        if (p[P_VINT] && e != &ENG_DRUM) {              /* VINTAGE: whole 1/16 semitones, the rest as fine */
            vint_voice(t, v, &vq, &vc);
            pitch += vq >> 8;
            vq = (vq & 255) * 3792 >> 16;
        }
        m.pitch16 = clamp(pitch, 0, 2047);
        m.inc = pitch_inc(m.pitch16);
        fine = vq + v->fine + tune_fine + bend_fine + lfof + (t->engine == ENGI_DUAL && p[C8_CHO] & 4 ? 0 : (gl_fr[ti % NTRK][i] * 237) >> 20);   /* (the glide's: 14.8 = 1/16 st) */
        m.fine = fine;
        if (fine)                                        /* residual below 1/16 semitone */
            m.inc += (uint32_t)((int32_t)(m.inc >> 12) * fine);
        m.cutoff = ((wlfo * ld_flt) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7);
#ifdef YEI_PRO_BLOCK
        if (t->engine == ENGI_POLYMOD)                  /* (.. its ENV AMOUNT, gliding: the same number at rest) */
            m.cutoff = ((wlfo * ld_flt) >> 7) + (int32_t)(((int64_t)m.envq15 * pro_fa_now) >> 15);
#endif
#if YEI
        if (mini_m && (p[P_FM4_DEC] & 64))              /* FILTER MODULATION: 3 octaves either way; MINI_CAL: 2.65 (its parts) */
            m.cutoff += (mini_m * (p[P_FM2_ATK] >= 3 ? 37 : 42)) >> 7;
#endif
#if YEI
        /* the accent: a hard key opens the filter with the envelope, a line from velocity 100 to 127 (Felucca's step past
         * 110 made one key up to 12 dB louder than the next), up to the same 24 steps; J-OBX and J-8 have none, as the originals */
        if (v->vel > 100u && t->engine != ENGI_OBX && t->engine != ENGI_JU8)
            m.cutoff += (m.envq15 * (((int32_t)v->vel - 100) * 8) / 9) >> 7;
#else
        if (v->vel > 110)                               /* accent opens the filter with the env */
            m.cutoff += (m.envq15 * 24) >> 7;
#endif
#if FELUCCA_JUNO
        if (t->engine == ENGI_JUNO)                     /* Jr-106: as the 106, in slider steps (q8): ENV up to 2 x P_ED_FLT */
            m.cutoff = juno_cut_mod(p, lfo, m.envq15);  /* steps, the LFO up to P_LD_FLT / 2 (saved before 0.6.4: / 4) */
#endif
        m.cutoff += vc;                                 /* VINTAGE */
        m.shape = (64 << 8) + ((wlfo * ld_shp) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7);
#if FELUCCA_JUNO
        if (t->engine == ENGI_JUNO && (p[P_ED_FX] & 2))   /* (its PWM does not wait for the LFO's DELAY) */
            m.shape += ((juno_pwm_lfo(t) - lfo) * p[P_LD_SHP]) >> 7;
#endif
        if (MOD(t).on)                                  /* the modulation matrix (mod.c) */
            mod_voice(t, v, &m, fine);
        vb = T_SPREAD(t) > v->side && !placed ? SPREAD_BUF(t) : out;   /* (SPREAD: the left ones) */
#ifdef YEI_C1V
        (void)b0, (void)b1;
        c1v_q[nr].v = v, c1v_q[nr].d = d, c1v_q[nr].m = m;   /* rendered below, with the others */
        c1v_q[nr].left = vb != out, c1v_q[nr].i = (uint8_t)i;
        if (t->engine == ENGI_POLYMOD)                  /* its noise: each voice's place in the part's sequence, in order */
            c1v_on = 1, pro_prep(t, v, n);
        if (t->engine == ENGI_OBX)
            c1v_on = 1, obx_prep(t, v, n);
#if FELUCCA_JUNO
        if (t->engine == ENGI_WHEEL)                    /* J-FISA: what its voices share, in order */
            fisa_prep(t, v, &m);
#endif
        nr++;
    }
    {
        uint32_t k1 = 0, arg = 0;
        c1v_t = t, c1v_n = n, c1v_placed = (uint8_t)placed;
        c1v_r[0][0] = c1v_r[0][1] = c1v_r[1][0] = c1v_r[1][1] = 0;
        if (nr && !c1fx_busy && C1_ON()) {              /* (busy: another part's job has the effects still) */
            uint32_t fxj = c1fx_due, pair = 0;
#ifdef JU8_SVC
            for (i = 0; i < NVOICE && ju8_pair && ti == 0u; i++)   /* (J-8's pair: the effects go with LOWER's voices, so */
                pair |= trk[1].v[i].active;                        /* both layers are shared) */
            if (pair)
                fxj = 0;
#endif
            if (nr >= 2u && (C1V_ENGINES >> (t->engine & 31u) & 1u) && !c1v_noise(t, nr))
                k1 = c1b_share(t->engine, nr, fxj, fxj || pair ? C1FX_SHARE(nr) : C1V_SHARE(nr));
            k1 = k1 >= nr ? nr - 1u : k1;
            arg = (nr - k1) | nr << 8 | fxj << 16;
            c1v_step[0] = c1v_step[1] = 0;              /* (before the job: it writes d->next) */
            for (i = nr - k1; i < nr; i++) {
                const c1v_rec_t *q = &c1v_q[i];
                if (q->m.amp0) {                        /* (it sounded in the block before) */
                    c1v_step[q->left] += q->d->next;
#if FELUCCA_JUNO
                    if (placed)
                        c1v_step[1] += mulq15(q->d->next >> 2, OBX_PL[q->i]) * 4;
#endif
                }
            }
            if (!(k1 | fxj) || !C1_RUN(c1v_job, arg))
                k1 = 0;
            else if (fxj)
                c1fx_busy = 1, c1fx_due = 0;
        }
        c1b_end = C1V_TICKS();
        c1v_do(0, 0, nr - k1, out, SPREAD_BUF(t));
        if (nr)
            c1b_to(&c1b[t->engine & 31u].v0, (int32_t)((C1V_TICKS() - c1b_end) / (nr - k1)));
        if (k1) {
            uint32_t w0 = C1V_TICKS();
            c1v_blocks++;
            if (c1fx_busy ? C1_WAIT_MARK() : C1_WAIT()) {   /* (its effects run on: fx.c waits for them) */
                                                        /* it stopped answering (held from now on): what it rendered of its
                                                         * voices is not played, and they are not rendered again (their
                                                         * phases and envelopes have moved): they are given up, so the
                                                         * part is within one core's budget from this block on. The
                                                         * step they leave goes out in ~4 ms, as a restarted voice's
                                                         * (voice_smooth); what the engine keeps in them may be half
                                                         * written: cleared, as for another engine's */
                uint32_t k;
                for (i = 0; i < n; i++)
                    c1v_buf[0][i] = c1v_buf[1][i] = 0;
                c1v_r[1][0] = c1v_step[0], c1v_r[1][1] = c1v_step[1];
                for (k = nr - k1; k < nr; k++) {
                    memset(c1v_q[k].v->s, 0, sizeof c1v_q[k].v->s);
#if FELUCCA_JUNO
                    if (t->engine == ENGI_WHEEL)
                        fisa_lost(t);
                    if (t->engine == ENGI_JU8)          /* (J-8's are in its own memory: as never sounded) */
                        memset(&JU8_PART(t)->v[c1v_q[k].i], 0, sizeof JU8_PART(t)->v[0]);
#endif
                    c1v_q[k].v->active = c1v_q[k].v->gate = 0;
                    c1v_q[k].v->stage = 0;
                    c1v_q[k].v->env = c1v_q[k].v->env_out = 0;
                    c1v_q[k].d->re = 0, c1v_q[k].d->next = 0;
                }
                c1v_lost++;
                c1fx_fail |= c1fx_busy, c1fx_busy = 0;  /* (and the effects of the same job) */
            }
            else
                c1b_to(&c1b[t->engine & 31u].v1, (int32_t)(c1b_t1 / k1));
            w0 = C1V_TICKS() - w0;
            if (w0 > c1v_wait_max)
                c1v_wait_max = w0;
            for (i = 0; i < n; i++)
                out[i] += c1v_buf[0][i];
            if (T_SPREAD(t)) {
                int32_t *sb = SPREAD_BUF(t);
                for (i = 0; i < n; i++)
                    sb[i] += c1v_buf[1][i];
            }
        }
        c1b_end = nr ? C1V_TICKS() | 1u : 0u, c1b_wait = 0;
        vdc_r[ti % NTRK][0] += c1v_r[0][0] + c1v_r[1][0];
        vdc_r[ti % NTRK][1] += c1v_r[0][1] + c1v_r[1][1];
    }
#else
        b0 = vb[0];
        b1 = 2 * vb[n - 1u] - vb[n - 2u];
        e->render(t, v, vb, n, &m);
        if (d->re) {                                    /* started again while it sounded: from where it was */
            vdc_r[ti % NTRK][vb != out] += d->next - (vb[0] - b0);
#if FELUCCA_JUNO
            if (placed)
                vdc_r[ti % NTRK][1] += mulq15((d->next - (vb[0] - b0)) >> 2, OBX_PL[i]) * 4;
#endif
        }
        d->re = 0;
        d->next = 2 * vb[n - 1u] - vb[n - 2u] - b1;
        nr++;
    }
#endif
    if (vdc_r[ti % NTRK][0])
        voice_smooth(&vdc_r[ti % NTRK][0], out, n);
    if (vdc_r[ti % NTRK][1])                            /* (SPREAD just off: the rest goes with the others) */
        voice_smooth(&vdc_r[ti % NTRK][1], T_SPREAD(t) ? SPREAD_BUF(t) : out, n);
#if FELUCCA_JUNO
    if (t->engine == ENGI_DUAL)                         /* J-C80's ring modulator, on the sum of its voices */
        c8_ring(t, out, T_SPREAD(t) ? SPREAD_BUF(t) : 0, n);
#endif
    if (T_SPREAD(t) && !placed)
        SPREAD_SUM(out, t);                /* out: every voice; spread_buf: the left ones */
    return nr;
}
