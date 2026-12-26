/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Voice allocation, envelopes, LFO and per-track rendering. Runs in the
 * audio ISR.
 *
 * Each synth part has its own NVOICE voices (so MONO / LEGATO / UNISON keep using
 * v[0..]), but only NVOICE of all the parts' voices sound at once: a part that starts
 * a voice while the budget is full takes one from any part (voice_victim): the oldest
 * released voice, else the oldest extra UNISON voice, else the oldest held voice of a
 * POLY part that is not its lowest note. A voice taken from another part fades out
 * over one block (stage 4: the envelope goes to 0, the block's amplitude ramp
 * declicks it); one of the part's own is restarted in place. Extra UNISON
 * voices only start when there is room. The drum track has its own voices (drums.c). */
#include "lnp_load.h"                                   /* LIVEnPERF 2.7: the modes' limits of notes, an engine */
#ifndef LNP_VEL_SMK                                     /* (LIVEnPERF 0.9: the velocity, lnp_vel_played) */
#define LNP_VEL_SMK BOARD_SMK37
#endif
static uint32_t vage;                                   /* voice ages: one clock for every part */
#if BOARD_SMK37
/* the SMK-37 Pro's wheels (main.c smk_wheels; Snoop37), on the selected synth track: the pitch wheel bends (1/4096
 * semitone, BEND 2 semitones, smk_wheel.h), the mod wheel adds a vibrato of its own (a triangle at SMK_VIB_HZ from the
 * 24 MHz time base, not the preset's LFO; 0..127 = up to +-1 semitone) */
#define SMK_VIB_HZ 6u
#define SMK_VIB_K (SMK_VIB_HZ * 179u)          /* phase per TIMER4 tick: 2^32 / 24e6 = 178.96 */
static volatile int32_t perf_bend;
static volatile int32_t perf_modw;
#endif
#if LNP_AT
#ifndef SMK_VIB_K
#define SMK_VIB_HZ 6u
#define SMK_VIB_K (SMK_VIB_HZ * 179u)          /* (AFTERTOUCH's VIBRATO, as the SMK's mod wheel's) */
#endif
static volatile uint8_t lnp_modw[NTRK];        /* LIVEnPERF: a MIDI keyboard's mod wheel (CC 1, seq.c midi_cc), 0..127: the
                                                * vibrato, as the SMK's own */
static volatile uint8_t perf_at[NTRK];         /* LIVEnPERF 0.6: each track's pressure now, 0..127 (lnp_smk.c: the pads;
                                                * 2.0-A, not the SMK: a MIDI keyboard's pressure, lnp_seq.c lnp_on_at_msg) */
static int16_t at_g[NTRK];                      /* the pressure gliding (Q4, ~6 ms): let go at once, no step of the sound */
static uint32_t lnp_no_voice(const track_t *t)  /* (nothing sounds on it: what glides is taken as it is) */
{
    uint32_t i;
    for (i = 0; i < NVOICE && !t->v[i].active; i++)
        ;
    return i == NVOICE;
}
static uint32_t lnp_at_glide(const track_t *t, uint32_t ti)   /* (once a block a track) */
{
    int32_t to = perf_at[ti] * 16, d = to - at_g[ti];
    at_g[ti] = (int16_t)((d <= 8 && d >= -8) || lnp_no_voice(t) ? to : at_g[ti] + d / 8);
    return (uint32_t)at_g[ti] >> 4;
}
#if !BOARD_SMK37
static uint32_t at_vph[NTRK];                   /* (the vibrato's phase per track: 2^32/44100 a Hz-sample) */
#endif
#endif
/* engines that play recorded material (a position, not a phase): no phases kept or spread */
#if FELUCCA_SLICE
static int eng_sampled(const engine_t *e) { return e == &ENG_SAMPLE || e == &ENG_SLICE; }
#else
static int eng_sampled(const engine_t *e) { return e == &ENG_SAMPLE; }
#endif
static int32_t lfo_wave(track_t *t, uint32_t ph)
{
    /* LIVEnPERF 2.7: J-PRO, the original's three SHAPE switches, any of them at once: their sum (eng_polymod.c PRO_LFS
     * 48 .. 63: bit 0 SAW, 1 TRI, 2 SQUARE; none: no LFO). Any other value: the sound's LFO > WAVE, as 2.6 */
    if (t->engine == ENGI_POLYMOD && (t->p[P_X14] & 0x70) == 0x30) {
        int32_t w = t->p[P_X14], s = 0;
        /* (the Yei Edition's 0.7.5, JJ: a trill went a semitone under the key too) the original's square and sawtooth
         * "generate only positive values" (its manual): up from the note and back, as far as they went from end to end;
         * the triangle is the one about the centre */
        if (w & 1)
            s += (int32_t)(ph >> 16);
        if (w & 2)
            s += osc_tri(ph);
        if (w & 4)
            s += ph < 0x80000000u ? 65534 : 0;
        return clamp(s, -32767, 65534);
    }
    switch (t->p[P_LWAVE]) {
    case 1:
        return osc_tri(ph);
    case 2:
        return (int32_t)(ph >> 16) - 32768;
    case 3:
        return ph < 0x80000000u ? 32767 : -32767;
    case 4:
        return (int32_t)(t->lfo_rnd >> 16) - 32768;
    default:
        return osc_sine(ph);
    }
}

/* LFO 2 (SLOOP 2.6, after Felucca 1.4 by Leo Kuroshita, #154; params.c N_LSYNC): with SYNC on, one cycle lasts the
 * note value of the tempo, whatever RATE says: the phase advances 2^32 x CTL / cycle a block (two 32-bit divides; the
 * 1-bit truncation of 0xFFFFFFFF drifts by less than a millionth of a cycle a cycle). OFF: RATE's table, as before.
 * LSYNC_PULSES: a cycle in 24ths of a beat (4BAR .. 1/32) */
static const uint16_t LSYNC_PULSES[11] = {0, 384, 192, 96, 48, 24, 12, 8, 6, 4, 3};
static __attribute__((noinline)) uint32_t lfo_sync_inc(const int16_t *p)   /* (not inlined: its divides stay out of
                                                                           * the audio ISR's loop over the tracks) */
{
    uint32_t beat = (uint32_t)FS * 60u / (uint32_t)clamp(song.g[G_BPM], 20, 300), cyc, q, r;
    cyc = beat * LSYNC_PULSES[(uint32_t)p[P_LSYNC] % NELEM(LSYNC_PULSES)] / 24u;   /* (p: fx.c units_split asks too) */
    cyc = cyc ? cyc : 1u;
    q = 0xFFFFFFFFu / cyc;
    r = 0xFFFFFFFFu % cyc;
    return q * CTL + (r * CTL + CTL) / cyc;
}

static void track_lfo_tick(track_t *t)
{
    uint32_t old = t->lfo_ph;
    t->lfo_ph += t->p[P_LSYNC] ? lfo_sync_inc(t->p) : t->engine == ENGI_PHASE && CZ_ISFULL(t->p) ? cz_vinc(t->p[P_LRATE]) :
                 LFO_INC[t->p[P_LRATE] & 127];          /* (LIVEnPERF 2.7: J-CZ1's own VIBRATO RATE) */
    if (t->lfo_ph < old)
        t->lfo_rnd = rng();
    t->lfo_val = lfo_wave(t, t->lfo_ph);
    if (t->p[P_LPOL])                                   /* UNI: 0..+1 (the depths reach as far, one way only) */
        t->lfo_val = (t->lfo_val + 32768) >> 1;
    if (t->lfo_fade < 32767) {
        int32_t step = (int32_t)(ENV_LIN[t->p[P_LFADE] & 127] >> 9);
        t->lfo_fade = t->p[P_LFADE] ? clamp(t->lfo_fade + (step ? step : 1), 0, 32767) : 32767;
    }
}

/* voices the engine may use (POLY and UNISON): its cap, else all of them */
static uint32_t trk_npoly(const track_t *t, uint32_t e)  /* (engine e: the part's, or the one it is going to) */
{
    uint32_t c = ENGINES[e] == &ENG_PHYS ? phys_poly(t) : ENGINES[e]->poly;   /* (PHYS: by MODEL) */
    return c && c < NPOLY ? c : NPOLY;
}
/* (LIVEnPERF 2.7) and within the mode's limit (lnp_load.h). A UNISON keeps the count its phrase began with (its voices'
 * levels and its note-off go by it): a mode chosen while it sounds is the next phrase's */
static uint8_t lnp_un[NTRK];                            /* each part's limit as its phrase began; 0: none yet */
static uint32_t trk_nvoice(const track_t *t)
{
    uint32_t c = trk_npoly(t, t->engine), k = (uint32_t)(t - trk) % NTRK, l;
    l = LNP_LOAD && t->p[P_VOICE] == V_UNISON && lnp_un[k] ? lnp_un[k] : lnp_ld_lim(t->engine, lnp_ld_mode);
    return l < c ? l : c;
}

/* ------------------------------------------------- the shared voice budget --- */
static __attribute__((unused)) uint32_t voices_busy(void)                       /* sounding voices of all parts (not the fading ones) */
{
    uint32_t p, i, n = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            n += trk[p].v[i].active && trk[p].v[i].stage != 4u;
    return n;
}

/* no room for one more note of part t: every part's sounding voices, each by its engine's limit in this mode (lnp_load.h),
 * and the new one, over the whole. With no limit in play (MAX): NVOICE voices sounding, as it was. own 0: without the new
 * one, which takes the place of another of the part's (MAX: always, as it was) */
static int voices_full(const track_t *t, uint32_t own)
{
#if LNP_LOAD
    uint32_t p, i, n = own ? LNP_LOAD_ALL / lnp_ld_lim(t->engine, lnp_ld_mode) : 0u;
    if (!own && lnp_ld_mode == LNP_LD_MAX)
        return 0;
    for (p = 0; p < NPART; p++) {
        uint32_t c = LNP_LOAD_ALL / lnp_ld_lim(trk[p].engine, lnp_ld_mode);
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active && trk[p].v[i].stage != 4u)
                n += c;
    }
    return n > LNP_LOAD_ALL;
#else
    (void)t;
    return own && voices_busy() >= NVOICE;
#endif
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
 * extra UNISON voices of other parts. Returns its index, *pp its part; NVOICE = none */
static uint32_t voice_victim(const track_t *self, int soft, track_t **pp)
{
    uint32_t p, i, best = NVOICE, cat = 4;
    for (p = 0; p < NPART; p++) {
        track_t *t = &trk[p];
        uint32_t mode = (uint32_t)t->p[P_VOICE], nu = mode == V_UNISON ? trk_nvoice(t) : 1u;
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
            else if (mode == V_UNISON && i > 0 && i < nu)
                c = 2;                                  /* an extra UNISON voice */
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

static uint32_t voice_kills;                            /* voices given up (budget, overload): console, hostsim */
#define KILL_BLOCKS 2u                                  /* 1.5 ms: no click on a bass, little extra load */
static void voice_kill(voice_t *v)                      /* fade out over the next blocks (env_tick stage 4) */
{
    v->gate = 0;
    if (v->stage != 4u)
        v->kill = KILL_BLOCKS;
    v->stage = 4;
    voice_kills++;
}

/* overload (after Felucca 1.0; audio.c asks for it when two halves in a row took > 85 % of their time):
 * fade one voice out over the next blocks (voice_kill: no click), one more each half while it lasts. A
 * single late half (a USB burst, a flash write) sheds nothing. First the quietest releasing voice; else
 * the oldest held one that is not a part's lowest POLY note nor its MONO / LEGATO / UNISON lead, as the
 * voice budget keeps them: a dense chord on a heavy engine thins out from its oldest key, bass and lead stay. */
static uint32_t shed_count;

static void shed_voice(void)
{
    uint32_t p, i;
    voice_t *best = 0;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && !v->gate && v->stage != 4u && (!best || v->env < best->env))
                best = v;
        }
    if (best) {
        voice_kill(best);
        shed_count++;
        return;
    }
    for (p = 0; p < NPART; p++) {
        const track_t *t = &trk[p];
        uint32_t mode = (uint32_t)t->p[P_VOICE], low = mode == V_POLY ? lowest_held(t) : 0u;
        for (i = 0; i < NVOICE; i++) {
            voice_t *v = &trk[p].v[i];
            if (v->active && v->gate && v->stage != 4u &&
                ((mode == V_POLY && i != low) || (mode != V_POLY && i > 0u)) && (!best || v->age < best->age))
                best = v;
        }
    }
    if (best) {
        voice_kill(best);
        shed_count++;
    }
}

/* the budget is full: free a voice for part t. 0 = nothing to take (soft) */
static int voice_room(track_t *t, int soft)
{
    track_t *vp = 0;
    uint32_t k;
    while (voices_full(t, 1)) {                         /* (LIVEnPERF 2.7: once, but for a note that takes more than the one
                                                         * given up, lnp_load.h) */
        k = voice_victim(t, soft, &vp);
        if (k == NVOICE)
            return !soft;                               /* hard: over the budget (cannot happen with 3 parts) */
        voice_kill(&vp->v[k]);
    }
    return 1;
}

/* POLY allocation (within the engine's voice cap). Same note: reuse its voice. Else a free voice: ROTATE takes
 * the next one round-robin (release tails ring out), REUSE (or any GLIDE) takes
 * the free voice whose last pitch is closest, so poly portamento moves each
 * voice the shortest way. Steal: the oldest released voice, else the oldest
 * held one, never the lowest held note (the bass). A free voice needs room in the
 * shared budget: when the voice to give up is one of this part's, it is restarted
 * in place instead. */
static voice_t *voice_alloc(track_t *t, uint32_t note)
{
    uint32_t i, np = trk_nvoice(t), best = np, low = np, nfree = 0;
    int32_t bd = 0x7FFFFFFF;
    for (i = 0; i < np; i++) {
        if (t->v[i].active && t->v[i].note == note) {
            if (t->v[i].stage == 4u && voices_full(t, 1))
                voice_room(t, 0);                       /* (2.8.3) a voice fading out (given up) sounds again: within the
                                                         * budget of NVOICE, as a new one (after Melodee's voice_reuse) */
            return &t->v[i];
        }
        nfree += !t->v[i].active;
    }
    while (nfree && voices_full(t, 1)) {
        track_t *vp = 0;
        uint32_t k = voice_victim(t, 0, &vp);
        if (k < np && vp == t && !voices_full(t, 0))
            return &t->v[k];                            /* our own: restart it in place (no click) */
        if (k == NVOICE) {                              /* (each part down to its bass, by the mode's limits: the part's own */
            k = lowest_held(t);                         /* gives its place, as a MONO's) */
            if (k < np)
                return &t->v[k];
            break;
        }
        voice_kill(&vp->v[k]);
    }
    if (t->p[P_ALLOC] || t->p[P_GLIDE]) {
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
    best = best == np ? 0 : best;
    if (t->v[best].stage == 4u && voices_full(t, 1))
        voice_room(t, 0);                                /* (LIVEnPERF 2.6, SV26-04: as the same note's above; chords on 2 or 3
                                                         * parts at once went to 24 voices) */
    return &t->v[best];
}

/* glide, in 1/4096 semitone a control tick (pitch_cur . pitch_frac): RATE = GLIDE is the time an octave
 * takes (any interval at that speed), TIME = GLIDE is the time of any glide. A sequencer SLIDE with
 * GLIDE 0 glides in SLIDE_T (TIME), as an acid slide */
#define SLIDE_T 54                                       /* TIME_MS index: ~50 ms */
static int32_t glide_ticks(int32_t g)                    /* control ticks of TIME_MS index g */
{
    int32_t k = (int32_t)ENV_LIN[g & 127];
    return k ? (int32_t)((1u << 24) / (uint32_t)k) : 1;
}
static void glide_set(track_t *t, voice_t *v, int glide)
{
    int32_t d, ticks;
    if (!glide || !v->pitch_cur) {
        v->pitch_cur = v->pitch16;
        v->pitch_frac = 0;
        v->gstep = 0;
        return;
    }
    if (t->p[P_GLMODE] || !t->p[P_GLIDE]) {
        d = (v->pitch16 << 8) - ((v->pitch_cur << 8) + v->pitch_frac);
        d = d < 0 ? -d : d;
        ticks = glide_ticks(t->p[P_GLIDE] ? t->p[P_GLIDE] : SLIDE_T);
        v->gstep = d / ticks > 0 ? d / ticks : 1;
    } else {
        v->gstep = 0;
    }
}

/* (2.8.3) a sample (SAMPLE, SLICE) played again on a voice still sounding: it starts over at its first frame, so
 * its attack must start from silence too. Up to 2.8.2 the envelope went on from the level it had: the sample jumped
 * from where it was to its start at that level (a click), and ATK did nothing. That was every note in MONO /
 * LEGATO / UNISON (one voice) and the same note played again in POLY (its voice reused); different notes in POLY
 * took fresh voices and faded in (a user's chopped breaks, ATK set to soften the chops' starts). Now the voice fades
 * out over KILL_BLOCKS (~1.5 ms: env_tick stage 4), then the note starts on it from silence with its ATK
 * (track_render: VP_ON). A note-off within the fade is kept for it (VP_OFF: released as it starts) */
#define VP_ON 1u
#define VP_OFF 2u
#define VP_GLIDE 4u
#define VP_UNI 8u   /* (after Clipper 1.2) an extra UNISON voice: its start spread (unison_spread) */
static void voice_start(track_t *t, voice_t *v, uint32_t note, uint32_t vel, int glide)
{
    const engine_t *e = ENGINES[t->engine];
    int sounding = v->active && v->stage != 0;
    uint32_t ph0 = v->ph[0], ph1 = v->ph[1], ph2 = v->ph[2];
    int32_t s0 = v->s[0], s1 = v->s[1], s4 = v->s[4], s5 = v->s[5], s6 = v->s[6], s7 = v->s[7];
    if (sounding && eng_sampled(e)) {                   /* (2.8.3) fade it out first, then this note from silence */
        v->note = (uint8_t)note;                        /* (the same note again finds it: voice_alloc) */
        v->pend_note = (uint8_t)note;
        v->pend_vel = (uint8_t)vel;
        v->pend = (uint8_t)(VP_ON | (glide ? VP_GLIDE : 0u));
        v->gate = 0;
        if (v->stage != 4u)
            v->kill = KILL_BLOCKS;
        v->stage = 4;
        v->age = ++vage;
        return;
    }
    v->pend = 0;
    v->note = (uint8_t)note;
    v->vel = (uint8_t)vel;
    v->gate = 1;
    v->active = 1;
    v->stage = 1;
    v->age = ++vage;
    v->pitch16 = (int32_t)note * 16;
    glide_set(t, v, glide);
    v->penv = 32767;                                    /* the pitch envelope starts over (not on legato) */
    if (!sounding) {
        v->env = 0;
        v->env_out = 0;
    }                                                   /* sounding: the attack starts from the current level */
    e->note_on(t, v);
    if (sounding && !eng_sampled(e)) {                 /* retrigger / steal: keep phases and filter states */
        v->ph[0] = ph0;                                 /* (resetting them clicks) */
        v->ph[1] = ph1;
        v->ph[2] = ph2;
        if (e == &ENG_ANALOG) {
            v->s[0] = s0;
            v->s[1] = s1;
#if LNP_CHIP
        } else if (e == &ENG_CHIP) {                    /* (LIVEnPERF 1.1: LOFI, TRIO; DIGITAL retired) */
            v->s[0] = s0;                               /* LOFI: the held sample; TRIO: the filter */
            if (chip_sid(t))
                v->s[1] = s1;
            v->s[4] = s4;                               /* LOFI: the low-pass; TRIO: the sample waiting for its steps */
#endif
        } else if (e == &ENG_NOISE) {
            v->s[0] = s0;                               /* the filter and the colour poles (2.5) */
            v->s[1] = s1;
            v->s[4] = s4;
            v->s[5] = s5;
            v->s[6] = s6;
            v->s[7] = s7;
        }
    }
}

/* a UNISON voice's start phases moved by r (Q32: a turn of its note), as if it had started that much of a period
 * sooner: in phase the voices stack, spread they sum as noise */
static void unison_spread(track_t *t, voice_t *v, uint32_t r)
{
    const engine_t *e = ENGINES[t->engine];
    /* (after Clipper 1.2) each engine moves all its oscillators (and reseeds its noise): ph[0] alone left the others in
     * phase (ANALOG's osc 2, TRIO's 2 and 3, DIGITAL's and FM6's operators, the subs, SAMPLE's start...) */
    if (e == &ENG_ANALOG)
        analog_spread(t, v, r);
#if LNP_CHIP
    else if (e == &ENG_LOFI)
        lofi_spread(t, v, r);
    else if (e == &ENG_TRIO)
        trio_spread(t, v, r);
#endif
    else if (e == &ENG_NOISE)
        noise_spread(t, v, r);
    else if (e == &ENG_FM6)
        fm6_spread(t, v, r);
    else if (e == &ENG_SAMPLE)
        sample_spread(t, v, r);
    else if (e == &ENG_LADDER)                        /* (LIVEnPERF 1.1) */
        ladder_spread(t, v, r);
    else if (e->spread)                               /* (LIVEnPERF 1.1: the other classic engines) */
        e->spread(t, v, r);
#if FELUCCA_SLICE
    else if (e == &ENG_SLICE)
        ;                                            /* (slices: as played) */
#endif
    else
        v->ph[0] += r;
}

/* MONO / LEGATO / UNISON: one note on one voice (eight for UNISON, or the
 * engine's voice cap, spread by DETUNE over the same width) */
static void mono_play(track_t *t, uint32_t note, uint32_t vel, int retrig, int glide)
{
    uint32_t mode = (uint32_t)t->p[P_VOICE], nv = mode == V_UNISON ? trk_nvoice(t) : 1u, i;
    int32_t fx = 32767, fy = 0;                     /* (LIVEnPERF) the voices' fundamentals summed, Q15 (voice 0 at 0) */
    for (i = 0; i < nv; i++) {
        voice_t *v = &t->v[i];
        int32_t k = 2 * (int32_t)i - (int32_t)(nv - 1u);   /* -7 .. 7 */
        if (nv > 1u && nv < NVOICE)
            k = k * (NVOICE - 1) / (int32_t)(nv - 1u);      /* fewer voices: the outer ones as wide */
        v->fine = nv > 1u ? k * t->p[P_DETUNE] * 56 / 889 : 0;   /* up to ~±40 cents */
        if (retrig || !v->active || !v->gate) {
            int was_sounding = v->active && v->stage != 0;
            if ((!v->active || v->stage == 4u) && !voice_room(t, i > 0))
                continue;                                   /* no room for this extra UNISON voice */
            /* level: about the same sum for 8 or 4 voices at random phases */
            voice_start(t, v, note, nv >= NVOICE ? vel * 36u / 100u : nv > 1u ? vel / 2u : vel, glide);
            if (nv > 1u && i && !was_sounding) {   /* random start phases (SAMPLE: its start; not SLICE): */
                static uint32_t seed = 0x1234567u;          /* in phase they stack, evenly spread they cancel */
                uint32_t r, a;
                int32_t c, sn;
                seed = seed * 1664525u + 1013904223u;
                /* (LIVEnPERF after 1.2.3) random phases sometimes stacked the fundamentals (+8 dB over POLY on a few
                 * presets): a phase that would take their sum over twice its expected power (i + 1 voices) is turned
                 * half a turn, which keeps it under (the usual draws as they were) */
                r = seed, a = r >> 22;
                c = SINE[(a + 256u) & 1023u], sn = SINE[a];
                if ((int64_t)(fx + c) * (fx + c) + (int64_t)(fy + sn) * (fy + sn) > (int64_t)(2u * (i + 1u)) * 32767 * 32767)
                    r += 0x80000000u, c = -c, sn = -sn;
                fx += c, fy += sn;
                unison_spread(t, v, r);
            } else if (nv > 1u && i && (v->pend & VP_ON))
                v->pend |= VP_UNI;                          /* (a sample's, after its fade: spread as it starts) */
        } else {                                            /* legato: new pitch, same envelope */
            v->note = (uint8_t)note;
            v->pitch16 = (int32_t)note * 16;
            if ((vel > v->vel || LNP_VEL_SMK) && nv == 1u)   /* (LIVEnPERF 0.9, the SMK-37: each its own) */
                v->vel = (uint8_t)vel;
            glide_set(t, v, glide);
        }
    }
    t->mono_note = (uint8_t)note;
}

/* the note the mono stack asks for (PRIO: LAST / LOW / HIGH), 0 = none */
static uint32_t mono_pick(const track_t *t)
{
    uint32_t i, n;
    if (!t->nmono)
        return 0;
    n = t->mono_stack[t->nmono - 1u];
    for (i = 0; i < t->nmono; i++) {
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

/* the notes each synth part started since the UI last looked (menu NOTES: a short note lights its key
 * for a few frames, as a drum hit does; ui_studio.c pads_tick). Set here (mostly the audio ISR), taken
 * by the UI with the IRQ off */
static volatile uint32_t note_hits[NPART][4];
/* the visualiser (ui_vis.c): the tracks a note started on (bit per track), each one's last note, a kick */
static volatile uint8_t vis_hit, vis_kick_hit, vis_note[NTRK];

static void trk_note_on(track_t *t, uint32_t note, uint32_t vel)
{
    uint32_t any = 0, i, mode = (uint32_t)t->p[P_VOICE];
    if (trk_silent(t) || ((lnp_hush >> ((uint32_t)(t - trk) & 7u)) & 1u))
        return;                                         /* MUTE, or another track soloed (LIVEnPERF: or ringing out) */
    vis_hit |= (uint8_t)(1u << ((uint32_t)(t - trk) & 3u));
    vis_note[(uint32_t)(t - trk) & 3u] = (uint8_t)note;
    if (is_drum(t)) {                                   /* the drum track: GM drums (drums.c) */
        if (note == 35u || note == 36u)
            vis_kick_hit = 1;
        drum_on(note, vel);
        return;
    }
    if ((uint32_t)(t - trk) < NPART && note < 128u)
        note_hits[t - trk][note >> 5] |= 1u << (note & 31u);
    if (t->xf_on || t->eng_req != t->engine || t->pold) {   /* engine switch / preset under way: after the fade */
        for (i = 0; i < t->xp_n && t->xp_note[i] != note; i++)
            ;
        if (i == t->xp_n && t->xp_n < 4u)
            t->xp_n++;
        i = i < t->xp_n ? i : t->xp_n - 1u;             /* (full: the last one is replaced) */
        t->xp_note[i] = (uint8_t)note;
        t->xp_vel[i] = (uint8_t)vel;
        return;
    }
    for (i = 0; i < NVOICE; i++)
        any |= t->v[i].gate;
    if (!any) {                                        /* fresh phrase: LFO retrigger (TRIG NOTE) and fade */
#if LNP_LOAD
        lnp_un[(uint32_t)(t - trk) % NTRK] = (uint8_t)lnp_ld_lim(t->engine, lnp_ld_mode);   /* (UNISON's, trk_nvoice) */
#endif
        if (!t->p[P_LTRIG])
            t->lfo_ph = (uint32_t)t->p[P_LPHASE] << 25;
        t->lfo_fade = 0;
    }
    if (mode == V_POLY) {
        voice_t *v = voice_alloc(t, note);
        t->nmono = 0;                                   /* no stale mono stack after a mode change */
        t->mono_note = 0;
        v->fine = 0;
        voice_start(t, v, note, vel, t->p[P_GLIDE] != 0);
        return;
    }
    {
        uint32_t sounding = t->mono_note && t->v[0].active && t->v[0].gate, want;
        mono_remove(t, note);
        if (t->nmono >= 8u)
            mono_remove(t, t->mono_stack[0]);
        t->mono_stack[t->nmono++] = (uint8_t)note;
        want = mono_pick(t);
        if (sounding && want == t->mono_note)
            return;                                     /* LOW / HIGH priority: this key does not win */
        if (mode == V_MONO)                             /* MONO: always retrigger, glide when GLIDE is set */
            mono_play(t, want, vel, 1, t->p[P_GLIDE] != 0 || t->slide_glide);
        else                                            /* LEGATO / UNISON: glide only between held notes */
            mono_play(t, want, vel, !sounding, sounding && (t->p[P_GLIDE] != 0 || t->slide_glide));
    }
}

/* STRUM (2.4, P_STRUM): a chord's notes start one after the other, |P_STRUM| ms apart (> 0 from the lowest up, as
 * a guitar's down stroke; < 0 from the highest down). The later ones wait here, in samples; a note-off before its
 * start cancels it, a track's all-off (STOP) clears them */
#define STQ 16u
static struct { uint8_t on, trk, note, vel; uint32_t left; } stq[STQ];
static void strum_cancel(const track_t *t, uint32_t note, int all)
{
    uint32_t i;
    for (i = 0; i < STQ; i++)
        if (stq[i].on && stq[i].trk == (uint8_t)(t - trk) && (all || stq[i].note == note))
            stq[i].on = 0;
}
static void trk_note_off(track_t *t, uint32_t note)
{
    uint32_t i, k = 0, mode = (uint32_t)t->p[P_VOICE];
    if (is_drum(t))
        return;                                         /* one-shots */
    strum_cancel(t, note, 0);
    for (i = 0; i < t->xp_n; i++)                       /* not sounding yet (engine switch): forget it */
        if (t->xp_note[i] != note) {
            t->xp_note[k] = t->xp_note[i];
            t->xp_vel[k++] = t->xp_vel[i];
        }
    t->xp_n = (uint8_t)k;
    mono_remove(t, note);                               /* in any mode: a key let go after a VOICE change must
                                                         * not stay in the MONO stack (after Felucca 1.0) */
    if (mode != V_POLY) {
        uint32_t nv = mode == V_UNISON ? trk_nvoice(t) : 1u;
        if (t->mono_note == note) {
            uint32_t next = mono_pick(t);
            if (next) {                                 /* fall back to a held note, legato */
                mono_play(t, next, t->v[0].vel, 0, t->p[P_GLIDE] != 0);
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
    for (i = 0; i < NVOICE; i++) {                      /* POLY voices (also ones left from another mode: */
        if (t->v[i].note == note && t->v[i].gate &&     /* VOICE changed while they were held) */
            (mode == V_POLY || i >= (mode == V_UNISON ? trk_nvoice(t) : 1u) || t->mono_note != note)) {
            t->v[i].gate = 0;
            t->v[i].stage = 3;
        }
        if ((t->v[i].pend & VP_ON) && t->v[i].pend_note == note && t->mono_note != note)
            t->v[i].pend |= VP_OFF;                     /* (2.8.3) waiting for its fade: it starts, then releases */
    }
}

static void trk_all_off(track_t *t)
{
    uint32_t i;
    strum_cancel(t, 0, 1);
    for (i = 0; i < NVOICE; i++) {
        t->v[i].gate = 0;
        t->v[i].stage = t->v[i].active ? 3 : 0;
        t->v[i].pend = 0;                               /* (2.8.3: a note waiting for its voice's fade: gone too) */
    }
    t->nmono = 0;
    t->mono_note = 0;
    t->xp_n = 0;
}

/* note i of a chord of n (notes[]): at once, or strummed (rank: its place from the lowest, or the highest) */
static void trk_note_chord(track_t *t, const uint8_t *notes, uint32_t n, uint32_t i, uint32_t vel)
{
    int32_t s = t->p[P_STRUM];
    uint32_t rank = 0, j, q;
    if (!s || n < 2u || is_drum(t)) {
        trk_note_on(t, notes[i], vel);
        return;
    }
    for (j = 0; j < n; j++)                             /* its place: lowest first (down), highest first (up) */
        if (j != i && (s > 0 ? notes[j] < notes[i] || (notes[j] == notes[i] && j < i)
                             : notes[j] > notes[i] || (notes[j] == notes[i] && j < i)))
            rank++;
    if (!rank) {
        trk_note_on(t, notes[i], vel);
        return;
    }
    strum_cancel(t, notes[i], 0);
    for (q = 0; q < STQ && stq[q].on; q++)
        ;
    if (q == STQ) {                                     /* (full: at once) */
        trk_note_on(t, notes[i], vel);
        return;
    }
    stq[q].trk = (uint8_t)(t - trk);
    stq[q].note = (uint8_t)notes[i];
    stq[q].vel = (uint8_t)vel;
    stq[q].left = rank * (uint32_t)(s < 0 ? -s : s) * (uint32_t)FS / 1000u;
    stq[q].on = 1;
}
/* each audio block: the strummed notes due */
static void strum_block(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < STQ; i++)
        if (stq[i].on) {
            if (stq[i].left <= n) {
                stq[i].on = 0;
                trk_note_on(&trk[stq[i].trk % NTRK], stq[i].note, stq[i].vel);
            } else {
                stq[i].left -= n;
            }
        }
}

/* engine switch, at each block start (events_block), before any note of the block. The UI writes
 * eng_req and the new engine's P_E0..P_E7 together (IRQ off). The part's sounding voices (released by
 * the preset change) then fade out over XF_BLOCKS blocks on the old engine, rendered with its own
 * parameters (pe_old: an engine never reads another engine's values, which index its tables); only
 * then the engine switches and the notes that came during the fade start on it. A part with nothing
 * sounding switches at once. */
#define XF_BLOCKS 8u                                    /* 8 x 32 samples: 5.8 ms (2.6, as Clipper: a bass fades
                                                         * without a thump; 2.9 ms before) */
/* SLOOP 2.6: a preset (factory or user) about to load on t: the sound as it is now kept for the fade (UI, before the
 * new values; IRQ off). The voices sounding then fade out over XF_BLOCKS rendered with these values, the part's DIST,
 * INSERT, level trim and sends included (fx.c mix_part), as for an engine switch: no jump of a filter, a drive or a
 * release in the middle of a note (a click). A fade under way keeps the sound it started from */
static void sound_change(track_t *t)
{
    if (!t->pold) {                                     /* (the ISR reads p_old only once pold is set: no IRQ-off
                                                         * here, the caller's own IRQ-off section stays whole; an
                                                         * engine fade without a preset takes it too, never an old
                                                         * p_old) */
        memcpy(t->p_old, t->p, sizeof t->p_old);
        __asm__ volatile("" ::: "memory");
        t->pold = 1;
    }
}
/* LIVEnPERF 2.2 (Jim: no click from a value turned live): an engine's value with names (a WAVE, an ALG, a MODEL, a
 * MODE, a SET) changed under a sounding note switched the sound in the middle of a wave: a step of the output (up to
 * 50 times the wave's own, tests/lnp_ramp_test.c). Now the part's voices go out over PE_DIP - 1 blocks with the old
 * values (1/2, 0), the engine switches, they come back over 2 (1/2, 1): 2.9 ms, no click. Nothing sounding: at once */
#define PE_DIP 3u
static uint8_t pe_dip[NTRK];                            /* blocks of it left, per part (track_render) */
/* (LIVEnPERF 2.2) as pe_last: ENV > FLT, ENV > SHP, LFO > FLT, LFO > SHP (m.cut0, m.shp0: an engine whose bend or level they move
 * ramps from them), VOICE's mode and ANALOG's filter TYPE (switches: PE_DIP) as the part's last block rendered them */
static const uint8_t PM_IDS[4] = {P_ED_FLT, P_ED_SHP, P_LD_FLT, P_LD_SHP};
static int16_t pm_last[NTRK][6];
static uint8_t pe_on[NTRK];                             /* per part: pe_last, pm_last hold its values (a byte each:
                                                         * the two cores render parts at once, fx.c mix_units) */
/* LIVEnPERF 2.4 (the Auditor's sound pass): the DCO's chorus and the STRINGS' ensemble (engine_t.post) go on POST_TAIL
 * blocks after the part's last voice: their delay line (up to 9.8 ms) was cut there and what it held came out with the
 * next note. And a sound changed under sounding voices waits for that (xf_hold: after the voices' fade the part still
 * renders with its old values): until it is quiet, 16 blocks at most with a note waiting, 40 without, the last one of
 * them faded out if it is not (XF_HOLD_OUT; fx.c mix_part_run, which counts the quiet blocks in xf_quiet) */
#define POST_TAIL 16u
#define XF_HOLD_NOTE 16u
#define XF_HOLD_MAX 40u
#define XF_HOLD_OUT 255u
static uint8_t post_tail[NTRK], xf_hold[NTRK], xf_quiet[NTRK];
#define ENG_POST_LINE(e) ((e) == ENGI_DCO || (e) == ENGI_STRINGS)
#define XF_OLD(t) ((t)->xf_on && ((t)->xf || xf_hold[(uint32_t)((t) - trk) % NTRK]))   /* rendering with the old sound */
static uint32_t xf_tail(const track_t *t)               /* what the old sound leaves ringing that the new one cuts */
{
    const int16_t *p = t->pold ? t->p_old : t->p;       /* (the DRIVE of the old one, at its LEVEL; an INSERT or a FILTER
                                                         * the new one lacks) */
    if (p[P_DIST] || p[P_ITYPE] != t->p[P_ITYPE] || (p[P_TFLT] && !t->p[P_TFLT]))
        return 1;
    return ENG_POST_LINE(t->engine) && post_tail[(uint32_t)(t - trk) % NTRK] &&
           (t->engine == ENGI_DCO ? t->pe_old[7] & 3 : t->pe_old[5]);   /* (CHOR, ENS: on) */
}
static void engine_block(track_t *t)
{
    uint32_t i, any = 0;
    uint8_t *hold = &xf_hold[(uint32_t)(t - trk) % NTRK], *quiet = &xf_quiet[(uint32_t)(t - trk) % NTRK];
    if (t->xf_on || t->eng_req != t->engine || t->pold) {
        if (!t->xf_on) {
            for (i = 0; i < NVOICE; i++)
                any |= t->v[i].active;
            if (any) {
                *hold = *quiet = 0;
                t->xf_on = 1;
                t->xf = XF_BLOCKS;
                return;
            }
        } else if (t->xf) {
            return;                                     /* still fading (track_render counts down) */
        }
        for (i = 0; i < NVOICE; i++) {                  /* faded to 0: gone */
            voice_t *v = &t->v[i];
            v->active = v->gate = 0;
            v->stage = 0;
            v->env = v->env_out = 0;
            if (t->eng_req != t->engine)                /* (2.6: J-106's filter goes on from note to note: not from what */
                memset(v->s, 0, sizeof v->s);           /* another engine kept in its places) */
        }
        if (!t->xf_on) {
            *hold = 0;
        } else if (*hold != XF_HOLD_OUT) {              /* (LIVEnPERF 2.4: its tail first) */
            if (!*hold && !*quiet && xf_tail(t)) {
                *hold = 1;
                return;
            }
            if (*hold && *quiet < 2u) {
                *hold = (uint8_t)(*hold >= (t->xp_n ? XF_HOLD_NOTE : XF_HOLD_MAX) ? XF_HOLD_OUT : *hold + 1u);
                return;
            }
        }
        if (*hold)
            *hold = 0, *quiet = 2;                      /* (once a change: fm6_pend may wait below) */
        if (ENG_POST_LINE(t->engine) && post_tail[(uint32_t)(t - trk) % NTRK]) {   /* (the old sound not in the new one's
                                                         * chorus) */
            if (t->engine == ENGI_DCO) {
                dco_rest(t);
            } else {
                bbd_t *b = (bbd_t *)eng_arena_of(t, t->engine);
                memset(b->line, 0, sizeof b->line);
                b->lp = 0;
            }
            post_tail[(uint32_t)(t - trk) % NTRK] = 0;
        }
        if (t->xf_on && t->eng_req == ENGI_FM6 && ((fm6_pend >> ((uint32_t)(t - trk) % NPART)) & 1u))
            return;                                     /* (2.6) FM6: the new notes wait for the preset's patch
                                                         * (eng_fm6.c fm6_poll, main loop): not a note of the old */
        t->engine = t->eng_req % NENGINES;
        for (i = 0; i < PE_N; i++)                      /* (LIVEnPERF 2.2: the new engine starts from its own values) */
            pe_last[(uint32_t)(t - trk) % NTRK][i] = t->p[PE_ID(i)];
        pm_last[(uint32_t)(t - trk) % NTRK][4] = t->p[P_VOICE], pm_last[(uint32_t)(t - trk) % NTRK][5] = t->p[P_FTYPE];
        pe_dip[(uint32_t)(t - trk) % NTRK] = 0;
        if (t->engine != ENGI_FM6)                      /* LIVEnPERF (Felucca #315): FM6's copy made again on return */
            fm6_eff_drop(t);
        t->xf_on = 0;
        t->pold = 0;
        *hold = *quiet = 0;
        t->nmono = 0;
        t->mono_note = 0;
        {
            uint32_t n = t->xp_n;
            t->xp_n = 0;
            for (i = 0; i < n; i++)
                trk_note_on(t, t->xp_note[i], t->xp_vel[i]);
        }
    }
    for (i = 0; i < 8u; i++)                            /* the engine's own values, for a later fade */
        t->pe_old[i] = t->p[P_E0 + i];
}

/* ENV SYNC (SLOOP 2.6, after Felucca 1.5 by Leo Kuroshita, #175; P_ESYNC, params.c ESYNC_NAMES): ATK DEC REL as
 * note values of the tempo. The part's three steps, made once a block before its voices (track_render; the parts
 * render one at a time), as gen_tables.py makes ENV_LIN / ENV_EXP for a time in ms: the attack's linear step
 * 2^24 CTL / T (rounded), the decay's and release's 1 - e^-x (x = 4.6 CTL / T: ~99 % of the way after T), here as
 * x - x^2/2 + x^3/6 - x^4/24 (x <= 0.33 at the shortest, 1/64T at 240 BPM: under 0.04 % off). The coefficient is Q16 as
 * ENV_EXP's: past ~2 s it is a few units, the time within half of one (4BAR at 90 BPM: 2.5 %). Value 0 (and a time
 * below a block) takes the tables' 0, as with SYNC OFF. OFF: the tables' values, as before (looked up once a block here
 * instead of once a voice in env_tick: the same numbers) */
_Static_assert(CTL == 32, "esync_one: 4.6 CTL in Q16 is 9646899");
static int32_t sus_g[NTRK] = {-1, -1, -1, -1};      /* SUS as the envelopes see it, Q15: gliding (mix_glide, ~3 ms), or with a
                                     * short DEC a turn of SUS was a step of the level in one block (-1: none yet) */
_Static_assert(NTRK == 4u, "sus_g: a -1 a track");
static uint32_t esync_k[NTRK][3];   /* ATK's step, DEC's and REL's coefficient (Q16): the part's, this block (env_tick);
                                     * per track (dualcore: a part renders on each core at once) */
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
static __attribute__((noinline)) void esync_coef(const track_t *t)   /* (not inlined: its divides stay out of the
                                                                    * audio ISR's loop over the voices) */
{
    const int16_t *p = t->p;
    uint32_t *ek = esync_k[(uint32_t)(t - trk) % NTRK];
    int32_t *sg = &sus_g[(uint32_t)(t - trk) % NTRK], s1 = (int32_t)p[P_SUS] << 8;
    *sg = *sg < 0 || lnp_no_voice(t) ? s1 : mix_glide(*sg, s1);
    if (p[P_ESYNC]) {
        uint32_t q = (uint32_t)FS * 60u / (uint32_t)clamp(song.g[G_BPM], 20, 300);   /* a beat (a quarter), samples */
        ek[0] = esync_one(q, p[P_ATK], 0);
        ek[1] = esync_one(q, p[P_DEC], 1);
        ek[2] = esync_one(q, p[P_REL], 2);
    } else {                                            /* OFF: the tables, as always */
        ek[0] = ENV_LIN[p[P_ATK] & 127];
        ek[1] = ENV_EXP[p[P_DEC] & 127];
        ek[2] = ENV_EXP[p[P_REL] & 127];
        if (t->engine == ENGI_POLYMOD && (p[P_X19] & 3)) {   /* (LIVEnPERF, after 2.7: J-PRO with the original's laws, its
                                                              * longer DECAY and RELEASE; eng_polymod.c) */
            ek[1] = lnp_pro_envk(p, P_DEC, (uint32_t)(t - trk) % NTRK, 0);
            ek[2] = lnp_pro_envk(p, P_REL, (uint32_t)(t - trk) % NTRK, 1);
        }
    }
}

/* LIVEnPERF 0.9 (Jim 2026-12-08, the SMK-37's velocity keys: "two velocities, soft or loud"; tests/vel_curve.c):
 * the played velocity of a voice (UNISON's voices hold a share of it, mono_play), 1..127. With LNP_VEL_SMK (the
 * SMK-37) a voice's level follows the velocity squared (64: -12 dB from 127, was -6) and its brightness rises with
 * it from 64 to 127 (127: SLOOP's accent, as before; it was all or nothing over 110). The FM-1 (keys at 100, the
 * sequencer's accent at 127) as SLOOP has it */
#if LNP_VEL_SMK
static uint32_t lnp_vel_played(const track_t *t, const voice_t *v)
{
    uint32_t nv = t->p[P_VOICE] == V_UNISON ? trk_nvoice(t) : 1u, pv = v->vel;
    if (nv >= NVOICE)
        pv = pv * 100u / 36u;
    else if (nv > 1u)
        pv *= 2u;
    return pv > 127u ? 127u : pv;
}
#endif
/* VINTAGE (P_VINT, shared/engines/je_vint.h): each voice's own tuning, cutoff and envelope speed. By what the engine makes a
 * note with: a generator a key (TINE CLAV REED PHYS REZO), a note's name (STRINGS, J-FISA), J-B3's wheels; SAMPLE, SLICE
 * and CHIP take their pitch in 1/16 semitones; the rest a voice */
static uint32_t vint_clk[NTRK];                         /* each part's blocks (its drift) */
#define VINT_IN(e, set) (((set) >> (e)) & 1u)
static uint32_t vint_how(uint32_t e)
{
    return VINT_IN(e, 1u << ENGI_TINE | 1u << ENGI_CLAV | 1u << ENGI_REED | 1u << ENGI_PHYS | 1u << ENGI_CUERPO) ? JE_VINT_KEYS :
           VINT_IN(e, 1u << ENGI_STRINGS | 1u << ENGI_FISA) ? JE_VINT_NOTES : e == ENGI_DRAWBAR ? JE_VINT_KEYS | JE_VINT_GEARS :
           VINT_IN(e, 1u << ENGI_SAMPLE | 1u << ENGI_SLICE | 1u << ENGI_CHIP | 1u << ENGI_NOISE) ? JE_VINT_STEP : 0u;
}
static __attribute__((noinline)) void vint_voice(const track_t *t, const voice_t *v, int32_t *q, int32_t *cut)
{
    uint32_t k = (uint32_t)(t - trk) % NTRK;
    je_vint(t->p[P_VINT], vint_how(t->engine), k, (uint32_t)(v - t->v), v->note, v->age, vint_clk[k], q, cut);
}
/* one control tick (CTL samples) of the amplitude envelope; returns Q15 */
static int32_t env_tick(track_t *t, voice_t *v)
{
    const uint32_t *ek = esync_k[(uint32_t)(t - trk) % NTRK];   /* the part's steps (esync_coef) */
    uint32_t vk[3];
    int32_t sus = sus_g[(uint32_t)(t - trk) % NTRK] << 9;   /* Q24 */
    if (t->p[P_VINT] && v->stage - 1u < 3u) {           /* (VINTAGE: this voice's own) */
        uint32_t s = v->stage - 1u;
        vk[s] = je_vint_env(t->p[P_VINT], (uint32_t)(t - trk), (uint32_t)(v - t->v), ek[s], s ? 65535u : 1u << 24);
        ek = vk;
    }
    switch (v->stage) {
    case 1:
        if (t->engine == ENGI_POLYMOD || (LNP_OBX && t->engine == ENGI_OBX))   /* LIVEnPERF 2.7: J-PRO's and J-OBX's (their chip: an RC on its way to 1.3) */
            v->env = je_pro_atk(v->env, ek[0]);
        else
        v->env += (int32_t)ek[0];                       /* ATK's step (esync_coef: the table's, or ENV SYNC's) */
        if (v->env >= (1 << 24)) {
            v->env = 1 << 24;
            v->stage = 2;
        }
        break;
    case 2:
        v->env += mulq16(sus - v->env, ek[1]);
        break;
    case 3:
        v->env -= mulq16(v->env, ek[2]);
        if (v->env < (1 << 12)) {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
        }
        break;
    case 4:                                             /* given up for another part: faded out over KILL_BLOCKS */
        if (v->kill > 1u) {
            v->env -= v->env / v->kill;
            v->kill--;
        } else {
            v->env = 0;
            v->stage = 0;
            v->active = 0;
            v->kill = 0;
        }
        break;
    default:
        v->env = 0;
        break;
    }
    return v->env >> 9;
}

#if LNP_PADS
/* LIVEnPERF 2.7 (QA PE-1): the ENGINE pads (lnp_eg.c) turn a value the whole way at a tap; under sounding voices the
 * engine gets there over PAD_GL blocks (23 ms), no step in the wave. t->p has the new value at once, for every other
 * reader: the render alone sees the way (pad_gl_in .. pad_gl_out, the part's own core; pads move one part at a time).
 * The list is changed with the IRQs off. A value with names goes by PE_DIP, as from a knob */
#define PAD_GL 32
#define PAD_GLN 24u
static struct {
    uint8_t t, n, eng;
    struct { uint8_t id, k; int16_t was, now; } m[PAD_GLN];   /* k: blocks left; was: where it came from */
} pad_gl;
static int32_t pad_gl_at(int32_t v, uint32_t i) { return v + (pad_gl.m[i].was - v) * pad_gl.m[i].k / PAD_GL; }
UI_SMALL static void pad_glide(const track_t *t, uint32_t id)   /* t->p[id] is about to change (IRQs off) */
{
    uint32_t i;
    if (pad_gl.t != (uint8_t)(t - trk) || pad_gl.eng != t->engine)
        pad_gl.t = (uint8_t)(t - trk), pad_gl.eng = t->engine, pad_gl.n = 0;
    for (i = 0; i < pad_gl.n && pad_gl.m[i].id != id; i++)
        ;
    if (i == PAD_GLN)
        return;
    pad_gl.m[i].was = (int16_t)(i < pad_gl.n ? pad_gl_at(t->p[id], i) : t->p[id]);
    pad_gl.m[i].id = (uint8_t)id, pad_gl.m[i].k = PAD_GL;
    pad_gl.n += i == pad_gl.n;
}
static __attribute__((noinline)) void pad_gl_in(track_t *t)
{
    uint32_t i;
    if (t->xf_on || t->engine != pad_gl.eng)             /* (another sound: its own fade) */
        pad_gl.n = 0;
    for (i = 0; i < pad_gl.n; i++) {
        pad_gl.m[i].now = t->p[pad_gl.m[i].id];
        t->p[pad_gl.m[i].id] = (int16_t)pad_gl_at(pad_gl.m[i].now, i);
    }
}
static __attribute__((noinline)) void pad_gl_out(track_t *t)
{
    uint32_t i;
    for (i = 0; i < pad_gl.n; i++)
        t->p[pad_gl.m[i].id] = pad_gl.m[i].now;
    for (i = pad_gl.n; i-- > 0;)
        if (!--pad_gl.m[i].k)
            pad_gl.m[i] = pad_gl.m[--pad_gl.n];
}
#define PAD_GL_IN(t) do { if (pad_gl.n && pad_gl.t == (uint8_t)((t) - trk)) pad_gl_in(t); } while (0)
#define PAD_GL_OUT(t) do { if (pad_gl.n && pad_gl.t == (uint8_t)((t) - trk)) pad_gl_out(t); } while (0)
#else
#define PAD_GL_IN(t) do { } while (0)
#define PAD_GL_OUT(t) do { } while (0)
#endif

/* ---- LIVEnPERF 2.7 (CPU): a part's voices on both cores, after the Yei Edition's c1v -----------------------------------
 * One part a block (fx.c cv_plan chooses it and how many): track_render works out every sounding voice's block first (its
 * envelope, glide and modulation, in the voices' order, on this core), hands core 1 its job, which begins with the last
 * voices (into cv_buf) and goes on with its units and the buses, and renders the first ones meanwhile. A voice's render
 * writes its own state and adds into the buffer it is given, and the sums are integers: bit for bit one core's, whatever
 * the share (tests/lnp_vsplit_test.c, under ThreadSanitizer too).
 * CV_ENGINES: the engines whose voices may go, each one after that test passed with it */
#ifndef LNP_VSPLIT
#define LNP_VSPLIT 1
#endif
#include "cpu1.h"
#ifndef CV_ENGINES                                      /* (all but VOICE, one breath noise for all its voices, and J-CZ1, */
#define CV_ENGINES (~(1u << 5u | 1u << ENGI_PHASE))     /* whose LINE NOISE draws from the part's one generator: QA VS-1) */
#endif
/* what an engine's voices take one after the other from the part (J-OBX's and J-PRO's noise), taken before, in their order */
#if LNP_OBX
#define CV_PREP_OBX(t, v, n) obx_prep(t, v, n)
#else
#define CV_PREP_OBX(t, v, n) do { } while (0)
#endif
#define CV_PREP(t, v, n) do { if ((t)->engine == ENGI_OBX) CV_PREP_OBX(t, v, n); \
                              else if ((t)->engine == ENGI_POLYMOD) pro_prep(t, v, n); } while (0)
enum { CV_OFF, CV_DUE, CV_RUN, CV_LATE };               /* core 1's job this block: not here (fx.c hands it over), to be
                                                         * handed over by track_render(cv.t), handed over, not finished */
static struct {
    const track_t *t;
    uint32_t q, arg;                                    /* the voices to lend; the rest of the job (fx.c cpu1_units_job) */
    uint32_t a, b, n;                                   /* those lent: cv_q[a .. b - 1], n samples */
    uint8_t st;
} cv;
static struct { voice_t *v; vmod_t m; } cv_q[NVOICE];
static void cpu1_units_job(uint32_t arg);               /* fx.c */
#define U_LENT (1u << 16)                               /* (in its arg: the voices lent first) */
#if defined(__linux__) || defined(__APPLE__) || defined(__wasm__)
#define CV_FAR __attribute__((noinline))
#else                                                   /* (after the rest of the code: fx.c LNP_FAR) */
#define CV_FAR __attribute__((noinline, section(".text.lnpfar")))
#endif
CV_FAR static void cv_do(uint32_t a, uint32_t b, int32_t *out)
{
    track_t *t = (track_t *)(uintptr_t)cv.t;
    const engine_t *e = ENGINES[t->engine];
    for (; a < b; a++)
        e->render(t, cv_q[a].v, out, cv.n, &cv_q[a].m);
}
CV_FAR static void cv_lent(void)                        /* core 1's, first in its job */
{
    uint32_t i;
    for (i = 0; i < cv.n; i++)
        cv_buf[i] = cv_aux[0][i] = 0;
    cv_do(cv.a, cv.b, cv_buf);
}
CV_FAR static void cv_go(int32_t *out, uint32_t n, uint32_t nr)   /* the part's nr voices are in cv_q */
{
    uint32_t i, k = cv.q < nr ? cv.q : nr ? nr - 1u : 0u;
    cv.a = nr - k, cv.b = nr, cv.n = n;
    cv.st = CV_RUN;
    if (!cpu1_run(cpu1_units_job, cv.arg | (k ? U_LENT : 0u)))
        cv.st = CV_LATE, k = 0;
    cv_do(0, nr - k, out);
    if (cv.st == CV_LATE)
        return;
    if (k) {
        PF_T(pf_w);
        if (cpu1_wait_mark()) {                         /* core 1 did not finish in time (held from now on): here, once, and */
            cv.st = CV_LATE;                            /* its units after the parts (fx.c mix_block) */
            cv_lent();
        }
        PF_ADD(PF_WAIT, pf_w);
        for (i = 0; i < n; i++)
            out[i] += cv_buf[i];
#if LNP_OBX_SIDE
        if (cv.t->engine == ENGI_OBX && OBX_SIDE(cv.t)) {
            int32_t *sd = OBX_SIDE(cv.t);
            for (i = 0; i < n; i++)
                sd[i] += cv_aux[0][i];
        }
#endif
    }
}

/* render one block of a part into out (cleared here); returns the voices rendered */
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const engine_t *e = ENGINES[t->engine];
    const int16_t *p = t->p;
    uint32_t i;
    int32_t lfo = mulq15(t->lfo_val, t->lfo_fade);
    /* TUNE in cents: whole 1/16 semitones in the pitch, the rest as a fine factor (no dead zone) */
    int32_t tune = song.g[G_TUNE] >= 0 ? song.g[G_TUNE] * 16 / 100 : -((-song.g[G_TUNE] * 16 + 99) / 100);
    int32_t tune_fine = (song.g[G_TUNE] * 16 - tune * 100) * 2367 / 16000;   /* rest, in 1/4096 (1 ct = 2.367) */
    uint32_t nr = 0, fade = XF_OLD(t);
    int32_t bendq;
#if LNP_AT
    int32_t at_q, at_c, at_s, at_v;                     /* (LIVEnPERF: AFTERTOUCH's pitch, cutoff, shape, vibrato) */
#if !BOARD_SMK37
    uint32_t at_ph;                                     /* (2.0-A) the vibrato's phase this block, once per track */
#endif
#endif
    int16_t pe_new[PE_N];
    int16_t *pl = pe_last[(uint32_t)(t - trk) % NTRK];   /* (LIVEnPERF 2.2) the engine's values as it rendered its last block */
    int16_t *pm = pm_last[(uint32_t)(t - trk) % NTRK], pc_new[2];
    uint8_t *dip = &pe_dip[(uint32_t)(t - trk) % NTRK];
    uint32_t held = 0, pmv = 0, lend = LNP_VSPLIT && cv.st == CV_DUE && cv.t == t;
    int32_t lnp_wm = 7, lnp_lp, lnp_lf, lnp_ls;         /* (LIVEnPERF 2.7: J-PRO's WHEEL-MOD, below) */
    PAD_GL_IN(t);                                       /* (LIVEnPERF 2.7) a pad's value on its way */
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (!pe_on[(uint32_t)(t - trk) % NTRK]) {   /* (LIVEnPERF 2.2: the part's first block: as it is) */
        pe_on[(uint32_t)(t - trk) % NTRK] = 1;
        for (i = 0; i < PE_N; i++)
            pl[i] = t->p[PE_ID(i)];
        for (i = 0; i < 4u; i++)
            pm[i] = t->p[PM_IDS[i]];
        pm[4] = t->p[P_VOICE], pm[5] = t->p[P_FTYPE];
    }
    if (fade)                                           /* engine switch: the old engine, its own values */
        for (i = 0; i < 8u; i++) {
            pe_new[i] = t->p[P_E0 + i];
            t->p[P_E0 + i] = t->pe_old[i];
        }
    else {   /* LIVEnPERF 2.2: a switch of the engine (PE_DIP) under sounding voices: out over 2 blocks, switched, in */
        if (!*dip) {
            uint32_t sw = t->p[P_VOICE] != pm[4] || t->p[P_FTYPE] != pm[5];   /* (VOICE's mode, ANALOG's TYPE: too) */
            for (i = 0; i < 8u; i++)
                sw |= e->edit[i].names && t->p[P_E0 + i] != pl[i];
            for (i = 0; i < e->xn; i++)                 /* (2.6: the engine's own switches: SYNC, SLOPE...) */
                sw |= e->xedit[i].names && t->p[P_X0 + i] != pl[8u + i];
            for (i = 0; sw && i < NVOICE; i++)
                if (t->v[i].active && t->v[i].env_out)
                    *dip = PE_DIP;
        }
        if (*dip > 1u) {                                /* (the blocks out: every value as it was) */
            held = 1;
            for (i = 0; i < PE_N; i++) {
                pe_new[i] = t->p[PE_ID(i)];
                t->p[PE_ID(i)] = pl[i];
            }
            pc_new[0] = t->p[P_VOICE], pc_new[1] = t->p[P_FTYPE];
            t->p[P_VOICE] = pm[4], t->p[P_FTYPE] = pm[5];
        }
    }
    for (i = 0; i < 4u; i++)                            /* (LIVEnPERF 2.2) an ENV / LFO amount moved (m.cut0, m.shp0) */
        pmv |= (uint32_t)(t->p[PM_IDS[i]] != pm[i]);
    track_lfo_tick(t);
    esync_coef(t);                                      /* this block's envelope steps for env_tick (ENV SYNC) */
    vint_clk[(uint32_t)(t - trk) % NTRK]++;
    t->bend_s = (int16_t)(t->bend_s + ((t->bend - t->bend_s) >> 2) + (t->bend > t->bend_s) - (t->bend < t->bend_s));
    bendq = ((int32_t)t->bend_s * clamp(song.g[G_BEND], 1, 12)) >> 1;   /* MIDI pitch bend (2.6): 1/4096 semitone,
                                                                         * gliding (a quarter of the way a block) */
    if (e->block)                                       /* the engine's per-part work (DRAWBAR: bars, rotor) */
        e->block(t);
#if LNP_AT
    {   /* LIVEnPERF 0.6 AFTERTOUCH (the sound's P_AT, lnp_core.h): the track's pressure by SENS, to PITCH, CUT, SHAPE or
         * a vibrato of its own, AMOUNT either way; this block's */
        uint32_t ti = (uint32_t)(t - trk), a = ti < NTRK ? lnp_at_glide(t, ti) : 0u, s = LNP_AT_SENS(p[P_AT]);
        int32_t amt = LNP_AT_AMT(p[P_AT]);
        at_q = at_c = at_s = at_v = 0;
        if (a && s && amt) {
            a = a * (s + 2u) / 7u > 127u ? 127u : a * (s + 2u) / 7u;   /* (SENS 5: as pressed; 1 firm .. 10 light) */
            switch (LNP_AT_DST(p[P_AT])) {
            case LNP_AT_PITCH: at_q = (int32_t)a * amt; break;   /* (up to +-2 semitones) */
            case LNP_AT_CUT: at_c = (int32_t)a * amt * 4; break;
            case LNP_AT_SHAPE: at_s = (int32_t)a * amt * 2; break;
            case LNP_AT_VIB: at_v = (int32_t)a * (amt < 0 ? -amt : amt) / 64; break;   /* (as the mod wheel's) */
            default: break;
            }
        }
        if (ti < NTRK && at_v < (int32_t)lnp_modw[ti] && !(t->engine == ENGI_POLYMOD && LNP_PRO_WMD(p)))
            at_v = lnp_modw[ti];                        /* (the wheel or the pressure, the deeper) */
#if !BOARD_SMK37
        at_ph = (at_vph[ti % NTRK] += n * (SMK_VIB_HZ * 97391u));   /* (one step a block, whatever the voices) */
#endif
    }
#endif
    /* LIVEnPERF 2.7: the LFO to the pitch (1/4096 semitone), the filter and the shape. J-PRO with WHEEL-MOD on (eng_polymod.c
     * LNP_PRO_WM): the wheel brings it, to the destinations lit only (bit 0 FREQ, 1 PW, 2 FILTER), and is no vibrato; SOURCE
     * MIX: that much of it noise, a new value a block. The wheel: the part's CC 1 or, on the part selected, the keyboard's
     * own, the higher; none: at 0. No destination lit: the wheel is the vibrato again (UX: the same switches, the same).
     * J-PRO's vibrato kept off A or B: out of the pitch, the engine gives it to the other (lnp_pro_lfo16). Every other
     * sound: lnp_lf and lnp_ls are the LFO, as before */
    lnp_lf = lnp_ls = lfo;
    if (t->engine == ENGI_POLYMOD) {                    /* (LIVEnPERF 2.7: J-PRO's ENV AMOUNT and CUT + glide, eng_polymod.c) */
        int on = 0;
        for (i = 0; i < NVOICE && !on; i++)
            on = t->v[i].active && ((uint32_t)t->v[i].s[5] >> 15);   /* (a voice past its first block: je_pro.c) */
        lnp_pro_block((uint32_t)(t - trk) % NTRK, p, on);
    }
    if (t->engine == ENGI_POLYMOD && LNP_PRO_WM(p)) {
        int32_t wl = lfo;                               /* (QA S27-07: the wheel's source apart: SOURCE MIX's noise went with
                                                         * the LFO to LFO > AMP too, the wheel at 0 or not) */
        if (p[P_X15] > 0) {
            static uint32_t wns[NTRK];                  /* (QA S27-06: a part's each, as je_pro.c's noise; kept ^ its seed) */
            uint32_t wk = 90001u + ((uint32_t)(t - trk) % NTRK) * 0x9E3779B9u, wn = wns[(uint32_t)(t - trk) % NTRK] ^ wk;
            int32_t mix = clamp(p[P_X15], 0, 100);
            wn = wn * 1664525u + 1013904223u;
            wns[(uint32_t)(t - trk) % NTRK] = wn ^ wk;
            wl = (lfo * (100 - mix) + ((int32_t)(wn >> 16) - 32768) * mix) / 100;
        }
        lnp_wm = p[P_X16];
        lnp_lf = 0;
#if LNP_AT
        lnp_lf = lnp_modw[(uint32_t)(t - trk) % NTRK];
#endif
#if BOARD_SMK37
        if (t == TSEL && perf_modw > lnp_lf)
            lnp_lf = perf_modw;
#endif
        lnp_lf = wl * clamp(lnp_lf, 0, 127) / 127;
        lnp_ls = lnp_wm & 2 ? lnp_lf : 0;
        lnp_lp = lnp_wm & 1 ? (lnp_lf * p[P_LD_PIT] * 3) >> 7 : 0;
        lnp_lf = lnp_wm & 4 ? lnp_lf : 0;
    } else if (t->engine == ENGI_PHASE && CZ_ISFULL(p))
        lnp_lp = (lfo * cz_vdepth(p)) >> 9;             /* (LIVEnPERF 2.7: J-CZ1's own VIBRATO DEPTH) */
    else
        lnp_lp = (lfo * p[P_LD_PIT] * 3) >> 7;
    if (t->engine == ENGI_POLYMOD) {
        lnp_pro_lfo16[(uint32_t)(t - trk) % NTRK] = 0;
        if (p[P_X3] & 96)
            lnp_pro_lfo16[(uint32_t)(t - trk) % NTRK] = lnp_lp >> 8, lnp_lp = 0;
    }
    for (i = 0; i < NVOICE; i++) {
        voice_t *v = &t->v[i];
        vmod_t m;
        int32_t env, pitch, vq = 0, vc = 0;
        if ((v->pend & VP_ON) && !v->active && !fade) {   /* (2.8.3) faded out: the sample's note, from silence */
            uint32_t pf = v->pend;
            v->pend = 0;
            if (voice_room(t, 0)) {                     /* (it was not counted while fading: within the budget) */
                voice_start(t, v, v->pend_note, v->pend_vel, (pf & VP_GLIDE) != 0);
                if (pf & VP_UNI) {                      /* (after Clipper 1.2) UNISON: not in phase with the others */
                    static uint32_t seed = 0x13579BDu;
                    seed = seed * 1664525u + 1013904223u;
                    unison_spread(t, v, seed);
                }
                if (pf & VP_OFF) {                      /* let go within the fade (~1.5 ms): released as it starts */
                    v->gate = 0;
                    v->stage = 3;
                }
            }
        }
        if (!v->active)
            continue;
        {
            env = env_tick(t, v);
            if (e->ownenv && v->active) {               /* the engine's envelopes (FM6): they end the voice */
                if (e->done(t, v)) {
                    v->active = v->gate = 0;
                    v->stage = 0;
                    v->kill = 0;
                    v->env = v->env_out = 0;
                    continue;
                }
                if (v->stage != 4u) {                   /* (the ADSR's release never ends it; a voice given up for
                                                         * another part still fades out: env_tick stage 4) */
                    v->env = 1 << 24;
                    env = 32767;
                }
            }
            if (e->amp)                                 /* the engine's own amplitude curve */
                env = e->amp(t, v, env);
            m.envq15 = e->ownenv ? 0 : e->fenv ? e->fenv(t, v, env) : env;   /* (2.6: the filter's own envelope) */
            m.amp1 = e->ownenv ? env : mulq15(env, v->vel * 258);
#if LNP_VEL_SMK
            if (!e->ownenv)                             /* (LIVEnPERF 0.9: the velocity squared) */
                m.amp1 = mulq15(m.amp1, (int32_t)lnp_vel_played(t, v) * 258);
#endif
            if (p[P_LD_AMP])
                m.amp1 = mulq15(m.amp1, 32767 - mulq15(p[P_LPOL] ? lfo : (lfo + 32768) >> 1, p[P_LD_AMP] * 258));
            if (fade)                                   /* linear to 0 over the fade */
                m.amp1 = m.amp1 * (int32_t)(t->xf - 1u) / (int32_t)XF_BLOCKS;
            else if (*dip)                              /* (LIVEnPERF 2.2) PE_DIP: 1/2, 0 (the old values), 1/2 (the new) */
                m.amp1 = *dip == 2u ? 0 : m.amp1 >> 1;
            m.amp0 = v->env_out;
            v->env_out = m.amp1;
        }
        if (v->pitch_cur != v->pitch16 || v->pitch_frac) {   /* glide, in 1/4096 semitone */
            int32_t q = (v->pitch_cur << 8) + v->pitch_frac, d = (v->pitch16 << 8) - q;
            int32_t st = v->gstep ? v->gstep : (int32_t)((ENV_LIN[p[P_GLIDE] & 127] * 3u) >> 10);   /* RATE: an octave in GLIDE */
            if (st < 1)
                st = 1;
            q += d > 0 ? (d < st ? d : st) : (-d < st ? d : -st);
            v->pitch_cur = q >> 8;
            v->pitch_frac = (uint8_t)(q & 255);
        }
        if (v->penv)                                    /* the pitch envelope: ~40 ms */
            v->penv = (int16_t)(v->penv - ((v->penv * 590 + 32767) >> 15));
        if (!env && !m.amp0 && v->stage == 2 && !eng_sampled(e))
            continue;                                   /* held at a silent sustain (SUS 0): nothing to render */
        if (p[P_VINT] && !is_drum(t))
            vint_voice(t, v, &vq, &vc);
        {   /* the pitch in 1/4096 semitone: glide, LFO, the pitch envelope; the fraction goes into the increment */
            int32_t q = (v->pitch_cur << 8) + v->pitch_frac + (lnp_b3_law(t) ? (lfo * p[P_LD_PIT] * 45) >> 12 : lnp_lp) +   /* (2.6: J-B3) */
                        ((v->penv * p[P_ED_PIT] * 3) >> 7) + bendq;
#if BOARD_SMK37
            if (t == TSEL || at_v) {                    /* the wheels: bend and vibrato (LIVEnPERF: AFTERTOUCH's) */
                uint32_t ph = fm1_ticks() * SMK_VIB_K;
                int32_t tri = (int32_t)((ph >> 15) & 0xFFFFu);
                tri = (ph & 0x80000000u ? 0xFFFF - tri : tri) - 32768;   /* triangle, +-32767 */
                if (t == TSEL)
                    q += perf_bend + (lnp_wm > 8 ? 0 : (tri * perf_modw) >> 10);   /* (2.7: J-PRO's WHEEL-MOD is no vibrato) */
                q += (tri * at_v) >> 10;
            }
            q += at_q;
#elif LNP_AT
            if (at_v) {                                 /* (2.0-A) AFTERTOUCH's vibrato, as the SMK's: a phase of the
                                                         * track's own, by samples (no TIMER4 on a host) */
                uint32_t ph = at_ph;
                int32_t tri = (int32_t)((ph >> 15) & 0xFFFFu);
                tri = (ph & 0x80000000u ? 0xFFFF - tri : tri) - 32768;
                q += (tri * at_v) >> 10;
            }
            q += at_q;
#endif
            q += vq;                                    /* VINTAGE */
            pitch = (q >> 8) + tune;
            m.pitch16 = clamp(pitch, 0, 2047);
            m.inc = pitch_inc(m.pitch16);
            q = (q & 255) * 3792 >> 16;                 /* the fraction, as fine (1/16 st = 14.8) */
            m.fine = v->fine + tune_fine + q;
            if (m.fine)                                 /* unison detune, fine tune and the fraction */
                m.inc += (uint32_t)((int32_t)(m.inc >> 12) * m.fine);
        }
        m.cutoff = ((lnp_lf * p[P_LD_FLT]) >> 7) + ((m.envq15 * p[P_ED_FLT]) >> 7);
        if (t->engine == ENGI_POLYMOD)                  /* (LIVEnPERF 2.7: .. its ENV AMOUNT gliding: the same number at rest) */
            m.cutoff = ((lnp_lf * p[P_LD_FLT]) >> 7) + (int32_t)(((int64_t)m.envq15 * lnp_pro_g[(uint32_t)(t - trk) % NTRK][0]) >> 15);
#if LNP_VEL_SMK
        {   /* (LIVEnPERF 0.9) the accent's opening by degrees, 64 .. 127 */
            int32_t pv = (int32_t)lnp_vel_played(t, v);
            if (pv > 64)
                m.cutoff += (m.envq15 * 24 * (pv - 64)) / (63 << 7);
        }
#else
        if (v->vel > 110)                               /* accent opens the filter with the env */
            m.cutoff += (m.envq15 * 24) >> 7;
#endif
#if LNP_AT
        m.cutoff += at_c;                               /* LIVEnPERF: AFTERTOUCH */
#endif
        m.cutoff += vc;                                 /* VINTAGE */
        m.shape = (64 << 8) + ((lnp_ls * p[P_LD_SHP]) >> 7) + ((m.envq15 * p[P_ED_SHP]) >> 7);
#if LNP_AT
        m.shape += at_s;                                /* LIVEnPERF: AFTERTOUCH */
        m.at_shp = at_s;
#else
        m.at_shp = 0;
#endif
        m.cut0 = m.cutoff, m.shp0 = m.shape;            /* (LIVEnPERF 2.2) with the last block's amounts (PM_IDS) */
        if (pmv) {
            m.cut0 += ((lnp_lf * (pm[2] - p[P_LD_FLT])) >> 7) + ((m.envq15 * (pm[0] - p[P_ED_FLT])) >> 7);
            m.shp0 += ((lnp_ls * (pm[3] - p[P_LD_SHP])) >> 7) + ((m.envq15 * (pm[1] - p[P_ED_SHP])) >> 7);
        }
        if (LNP_VSPLIT && lend) {                       /* (LIVEnPERF 2.7: rendered below, on both cores) */
            CV_PREP(t, v, n);
            cv_q[nr].v = v, cv_q[nr].m = m;
        } else {
            e->render(t, v, out, n, &m);
        }
        nr++;
    }
    if (LNP_VSPLIT && lend)
        cv_go(out, n, nr);
    if (e->post && ENG_POST_LINE(t->engine)) {          /* (LIVEnPERF 2.4: POST_TAIL blocks on, a voice to the mix) */
        uint8_t *pt = &post_tail[(uint32_t)(t - trk) % NTRK];
        if (nr)
            *pt = POST_TAIL;
        else if (*pt)
            --*pt, nr = 1;
    }
    if (e->post && nr)                                  /* (LIVEnPERF 1.1) the DCO's chorus, the STRINGS' ensemble */
        e->post(t, out, n);
    for (i = 0; i < PE_N; i++)                          /* (LIVEnPERF 2.2: what this block rendered with) */
        pl[i] = t->p[PE_ID(i)];
    for (i = 0; i < 4u; i++)
        pm[i] = t->p[PM_IDS[i]];
    pm[4] = t->p[P_VOICE], pm[5] = t->p[P_FTYPE];
    if (fade || held)
        for (i = 0; i < (fade ? 8u : PE_N); i++)
            t->p[PE_ID(i)] = pe_new[i];
    if (held)
        t->p[P_VOICE] = pc_new[0], t->p[P_FTYPE] = pc_new[1];
    if (fade)
        t->xf -= t->xf != 0;                            /* (LIVEnPERF 2.4: 0 while xf_hold) */
    else if (*dip)
        --*dip;
    PAD_GL_OUT(t);
    return nr;
}
