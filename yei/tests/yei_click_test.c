/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.2: the clicks the implementation made, not the sound (Jim: "hay que corregirlos nomás"), measured the
 * way tests/yei_ramp_test.c measures LEVEL / PAN / MASTER: through the real mix (mix_block), a part holding a note on
 * each of the five synths, a change between two blocks (the worst a knob, a CC, a key or a load can do), and the
 * largest sample-to-sample jump of the output in the blocks after it, against the sound's own steepest step (the
 * larger of the 100 blocks before and the 100 after, once settled). A jump well over the sound's own is a click.
 * The FX sends are off (the reverb and delay smear a click: we want the part's own signal).
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -o build/host/yei_click_test tests/yei_click_test.c -lm
 * VERBOSE=1 prints every case; BENCH=1 the host ns of a block for the costs. */
#define main hostsim_main
#include "hostsim.c"
#undef main
#include <stdarg.h>

static int fails;
static char mbuf[256];
static const char *msg_(const char *f, ...)
{
    va_list a;
    va_start(a, f);
    vsnprintf(mbuf, sizeof mbuf, f, a);
    va_end(a);
    return mbuf;
}
#define CHK(ok, ...) do { printf("yei click: %-104s %s\n", msg_(__VA_ARGS__), (ok) ? "ok" : "FAIL"); fails += !(ok); } while (0)

static int32_t o[2 * CTL], last_l, last_r;
static int have_last;
static int32_t run(uint32_t nb)            /* nb blocks: the largest |x[i] - x[i-1]| of either channel */
{
    int32_t m = 0;
    uint32_t b, i;
    for (b = 0; b < nb; b++) {
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            int32_t l = o[2 * i], r = o[2 * i + 1];
            if (have_last) {
                int32_t a = abs(l - last_l), c = abs(r - last_r);
                m = a > m ? a : m;
                m = c > m ? c : m;
            }
            last_l = l, last_r = r, have_last = 1;
        }
    }
    return m;
}
static int busy_any(void)
{
    uint32_t p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active)
                return 1;
    return 0;
}
static void quiet(void)
{
    uint32_t p, k, i;
    for (p = 0; p < NPART; p++)
        for (k = 0; k < 128u; k++)
            trk_note_off(&trk[p], k);
    for (i = 0; i < 40000u && busy_any(); i++)
        mix_block(o, CTL);
    run(20);
}
static uint32_t preset_of(uint32_t e, const char *name)
{
    uint32_t i;
    if (!*name)
        return 0;
    for (i = 0; i < ENGINES[e]->npresets; i++)
        if (!strcmp(ENGINES[e]->presets[i].name, name))
            return i;
    printf("yei click: no preset %s\n", name);
    return 0;
}
/* part p on engine e preset name, FX sends off, centre (req: as the UI loads, the engine switched by the audio) */
static void load_(uint32_t p, uint32_t e, const char *name, int req)
{
    track_t *t = &trk[p];
    uint32_t pi = preset_of(e, name);
    uint32_t i;
    if (!req && t->engine != e)                   /* (voice.c engine_block: another engine's slots are cleared) */
        for (i = 0; i < NVOICE; i++)
            memset(t->v[i].s, 0, sizeof t->v[i].s);
    if (req)
        host_preset_req(t, e, pi);
    else
        host_preset(t, e, pi);
    yei_preset_x(t->p, e, pi);
    t->p[P_DLY] = t->p[P_REV] = t->p[P_DIST] = 0;
    if (e != ENGI_JUNO)
        t->p[P_CHOR] = 0;
    t->p[P_PAN] = 0;
    t->p[P_LD_PIT] = 0;                           /* (no vibrato: a steady pitch) */
    t->p[P_LD_AMP] = 0;
}
#define load(p, e, name) load_(p, e, name, 0)
static void fresh(uint32_t e, const char *name)
{
    uint32_t i;
    quiet();
    host_tracks_init();
    for (i = 0; i < NTRK; i++)
        tr_on[i] = 0;
    mg_q8 = -1;
    load(0, e, name);
    have_last = 0;
}

typedef struct { int32_t ev, own; } res_t;
static int verbose;
/* the transition: what moves in the 30 blocks after the change, against the 100 settled blocks before and after */
static res_t measure(void (*change)(void), uint32_t after_settle)
{
    res_t r;
    int32_t b, a;
    run(150);
    b = run(100);
    change();
    r.ev = run(30);
    a = run(after_settle);                        /* (a glide's rest: the transition too) */
    r.ev = a > r.ev ? a : r.ev;
    a = run(100);
    r.own = a > b ? a : b;
    return r;
}
/* ok: the transition within 1.5x the sound's own steepest step (+ a few LSB) */
static int report(const char *what, res_t r, int intended)
{
    int32_t lo = r.own < 32 ? 32 : r.own;
    int ok = r.ev <= lo + lo / 2 + 8;
    if (intended)
        printf("yei click: %-60s jump %6d, the sound's own %6d (x%.2f)  (intended: not checked)\n", what, (int)r.ev,
               (int)r.own, (double)r.ev / lo);
    else
        CHK(ok, "%-60s jump %6d, the sound's own %6d (x%.2f)", what, (int)r.ev, (int)r.own, (double)r.ev / lo);
    return ok;
}

/* ---- the changes ---- */
static uint32_t c_id;
static int16_t c_to;
static void c_param(void) { trk[0].p[c_id] = c_to; }
static void c_retrig(void) { trk_note_on(&trk[0], 52, 110); }
static void c_steal(void) { trk_note_on(&trk[1], 76, 100); }   /* (the budget full: part 1 takes one of part 0's) */
static uint32_t pl_e;
static const char *pl_name;
static void c_preset(void)                       /* as ui.c / yei_store.c: the values with the IRQ off, then load_req */
{
    load_(0, pl_e, pl_name, 1);
    load_req |= 1u;
}
static void c_panic(void) { panic_req |= 1u; }

static uint32_t x_id;                             /* another value set first (once) */
static int16_t x_v;
#define X(id, v) (x_id = (id), x_v = (v))
/* a held note on e / preset, param id jumped from a to b (CC: any distance between two blocks) */
static void pjump(const char *what, uint32_t e, const char *pre, uint32_t note, uint32_t id, int a, int b, int intended)
{
    fresh(e, pre);
    if (x_id)
        trk[0].p[x_id] = x_v, x_id = 0;
    trk[0].p[id] = (int16_t)a;
    trk_note_on(&trk[0], note, 110);
    c_id = id, c_to = (int16_t)b;
    report(what, measure(c_param, 100), intended);
}

/* (atk: the envelope's ATK, from the sustain back to full: 0 = in one block, the preset's own snap, intended) */
static void retrig(const char *what, uint32_t e, const char *pre, int atk)
{
    res_t r;
    int32_t a;
    uint32_t w;
    fresh(e, pre);
    trk[0].p[P_VOICE] = V_MONO;
    if (atk >= 0)
        trk[0].p[P_ATK] = (int16_t)atk;
    trk_note_on(&trk[0], 40, 110);
    r = measure(c_retrig, 100);
    /* the sound's own: also note 52's attack from silence (an envelope's peak is louder and brighter than its
     * sustain), 8 times: the free-running LFO and oscillators (0.6.4) stand elsewhere each time, an edge up to 3 x as
     * steep; 260 blocks: the Juno-106's ATK 20 is 170 ms */
    for (w = 0; w < 8u; w++) {
        fresh(e, pre);
        trk[0].p[P_VOICE] = V_MONO;
        if (atk >= 0)
            trk[0].p[P_ATK] = (int16_t)atk;
        run(10 + 7 * w);
        trk_note_on(&trk[0], 52, 110);
        a = run(260);
        r.own = a > r.own ? a : r.own;
    }
    report(what, r, atk == 0);
}
static void steal(const char *what, uint32_t e, const char *pre)
{
    uint32_t i;
    fresh(e, pre);
    load(1, ENGI_DUAL, "Sine Lead");
    trk[0].p[P_VOICE] = trk[1].p[P_VOICE] = V_POLY;
    for (i = 0; i < 5u; i++)
        trk_note_on(&trk[0], 40 + 7 * i, 110);
    for (i = 0; i < NVOICE - 5u; i++)
        trk_note_on(&trk[1], 70 + i, 100);
    report(what, measure(c_steal, 100), 0);
}
static void pload(const char *what, uint32_t e, const char *pre, uint32_t e2, const char *pre2)
{
    fresh(e, pre);
    if (e == ENGI_JUNO)
        trk[0].p[P_CHOR] = 0;
    trk_note_on(&trk[0], 45, 110);
    pl_e = e2, pl_name = pre2;
    if (e2 == ENGI_JUNO && !*pre2)
        pl_name = ENGINES[ENGI_JUNO]->presets[37].name;
    report(what, measure(c_preset, 400), 0);
}

int main(void)
{
    verbose = getenv("VERBOSE") != 0;
    host_tracks_init();
    printf("yei click: CTL %u, FS %u\n", (unsigned)CTL, (unsigned)FS);

    /* 1) cutoff and resonance from a CC (any distance between two blocks), the resonance high */
    X(P_E5, 110);
    pjump("J-106 CUT 30 -> 90, RES 110", ENGI_JUNO, "", 40, P_E4, 30, 90, 0);
    X(P_E4, 50);
    pjump("J-106 RES 0 -> 120, CUT 50", ENGI_JUNO, "", 40, P_E5, 0, 120, 0);
    X(P_E6, 110);
    pjump("J-MINI CUT 30 -> 100, EMPH 110", ENGI_LADDER, "Init", 40, P_E5, 30, 100, 0);
    X(P_E6, 110);
    pjump("J-MINI CUT 100 -> 30, EMPH 110", ENGI_LADDER, "Init", 40, P_E5, 100, 30, 0);
    pjump("J-MINI EMPH 0 -> 127", ENGI_LADDER, "Init", 40, P_E6, 0, 127, 0);
    X(P_E7, 110);
    pjump("J-PRO CUT 30 -> 100", ENGI_POLYMOD, "Init", 40, P_E6, 30, 100, 0);
    pjump("J-PRO RES 0 -> 127", ENGI_POLYMOD, "Init", 40, P_E7, 0, 127, 0);
    X(C8_RES, 110);
    pjump("J-C80 LPF 20 -> 100, RES high", ENGI_DUAL, "Brass 16+8", 40, C8_V(0, C8_LPF), 20, 100, 0);
    pjump("J-C80 RES 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_RES, 0, 127, 0);
    /* (on a sine, whose own steepest step is small: the most sensitive to a coefficient's step) */
    X(C8_RES, 120);
    pjump("J-C80 SINE LEAD: LPF 20 -> 110, RES 120", ENGI_DUAL, "Sine Lead", 40, C8_V(0, C8_LPF), 20, 110, 0);
    pjump("J-C80 SINE LEAD: RES 0 -> 127", ENGI_DUAL, "Sine Lead", 40, C8_RES, 0, 127, 0);
    X(P_E0, 1);
    pjump("J-MINI TRI: CUT 20 -> 90", ENGI_LADDER, "Init", 40, P_E5, 20, 90, 0);
    /* 2) the other per-block values */
    /* (a square an octave down stepping its level: at most its own edge, ~1.5x the mix's steepest step: reported) */
    pjump("J-106 SUB 0 -> 127", ENGI_JUNO, "", 40, P_E2, 0, 127, 1);
    pjump("J-106 NOISE 0 -> 127", ENGI_JUNO, "", 40, P_E3, 0, 127, 0);
    pjump("J-106 PWM 0 -> 127", ENGI_JUNO, "", 40, P_E1, 0, 127, 0);
    pjump("J-MINI OSC2 0 -> 127", ENGI_LADDER, "Init", 40, P_E3, 0, 127, 0);
    pjump("J-MINI OSC3 0 -> 127", ENGI_LADDER, "Init", 40, P_E4, 0, 127, 0);
    pjump("J-MINI DRV 0 -> 127", ENGI_LADDER, "Init", 40, P_E7, 0, 127, 0);
    pjump("J-PRO MIXB 0 -> 127", ENGI_POLYMOD, "Init", 40, P_E3, 0, 127, 0);
    pjump("J-C80 BAL 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_MIX, 0, 127, 0);
    pjump("J-C80 CHORUS off -> on", ENGI_DUAL, "Sine Lead", 40, C8_CHO, 0, 1, 0);
    pjump("J-C80 CHORUS on -> TREMOLO", ENGI_DUAL, "Sine Lead", 40, C8_CHO, 1, 2, 0);
    pjump("J-C80 TREMOLO (the ensemble) on -> off", ENGI_DUAL, "Sine Lead", 40, C8_CHO, 2, 0, 0);
    pjump("J-C80 its DEPTH 0 -> 127", ENGI_DUAL, "Sine Lead", 40, C8_CDP, 0, 127, 0);
    pjump("J-C80 NOISE 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_V(0, C8_NOI), 0, 127, 1);
    pjump("J-C80 PW 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_V(0, C8_PW), 0, 127, 0);
    pjump("J-C80 BRILLIANCE 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_BRI, 0, 127, 0);
    pjump("J-C80 INITIAL LEVEL 0 -> 127", ENGI_DUAL, "Brass 16+8", 40, C8_V(0, C8_IL), 0, 127, 0);
    pjump("J-FISA tabs, none -> all", ENGI_WHEEL, "Garage Org", 52, FS_TAB, 0, 127, 0);
    pjump("J-FISA boosters, none -> all", ENGI_WHEEL, "Garage Org", 52, FS_BOO, 0, 31, 0);
    pjump("J-FISA BASS VOLUME 0 -> 127", ENGI_WHEEL, "Garage Org", 40, FS_BVOL, 0, 127, 0);
    pjump("J-106 chorus OFF -> I", ENGI_JUNO, "", 40, P_CHOR, 0, 1, 0);
    pjump("J-106 chorus I -> OFF", ENGI_JUNO, "", 40, P_CHOR, 1, 0, 0);
    pjump("J-106 chorus I -> II", ENGI_JUNO, "", 40, P_CHOR, 1, 2, 0);
    /* (0.6) pad 3 of each synth on a held note (yei_panels_*.c): what it sets, on and off */
    pjump("J-C80 LAYER I+II -> I", ENGI_DUAL, "Brass 16+8", 40, C8_MIX, 64, 0, 0);
    pjump("J-C80 LAYER II -> I+II", ENGI_DUAL, "Brass 16+8", 40, C8_MIX, 127, 64, 0);
    pjump("J-C80 ORGAN: LAYER I -> II", ENGI_DUAL, "Organ 1+2", 40, C8_MIX, 0, 127, 0);
    {                                                   /* (QA Y06-02, 04: every preset) */
        static char w[2][64];
        uint32_t i;
        for (i = 0; i < ENGINES[ENGI_TONE]->npresets; i++) {
            const char *n = ENGINES[ENGI_TONE]->presets[i].name;
            snprintf(w[0], 64, "J-B3 DRIVE off -> on, %s", n), snprintf(w[1], 64, "J-B3 DRIVE on -> off, %s", n);
            pjump(w[0], ENGI_TONE, n, 52, P_E6, 0, 80, 0);
            pjump(w[1], ENGI_TONE, n, 52, P_E6, 80, 0, 0);
        }
        for (i = 0; i < ENGINES[ENGI_FM6]->npresets; i++) {
            const char *n = ENGINES[ENGI_FM6]->presets[i].name;
            snprintf(w[0], 64, "J-DX7 UNISON off -> on, %s", n), snprintf(w[1], 64, "J-DX7 UNISON on -> off, %s", n);
            pjump(w[0], ENGI_FM6, n, 52, P_VOICE, V_POLY, V_UNISON, 0);
            pjump(w[1], ENGI_FM6, n, 52, P_VOICE, V_UNISON, V_POLY, 0);
        }
    }
    pjump("J-8 KEY FOLLOW 120 % -> OFF, a high key", ENGI_JU8, "", 84, J8_FKEY, 127, 0, 0);
    pjump("J-8 KEY FOLLOW OFF -> 33 %, a high key", ENGI_JU8, "", 84, J8_FKEY, 0, 35, 0);
    pjump("J-FISA CHORUS off -> on", ENGI_WHEEL, "Garage Org", 52, P_CHOR, 0, 64, 0);
    X(P_E6, 0);          /* (one saw: two are a steeper sound of their own where their edges meet, once a beat of seconds) */
    pjump("J-OBX CHORUS on -> off", ENGI_OBX, "", 40, P_CHOR, 64, 0, 0);
    pjump("J-MINI VIBRATO off -> on", ENGI_LADDER, "Init", 40, P_LD_PIT, 0, 3, 0);
    pjump("J-DX7 VIBRATO on -> off", ENGI_FM6, "", 52, P_LD_SHP, 8, 0, 0);
    /* (0.6) pad 1's (J-PRO's MONO and J-OBX's GLIDE: the next notes'; J-BEAT's SNAP: the next hits') */
    pjump("J-106 HPF 0 -> 1", ENGI_JUNO, "", 40, P_E6, 0, 1, 0);
    pjump("J-106 HPF 1 -> 2", ENGI_JUNO, "", 40, P_E6, 1, 2, 0);
    pjump("J-106 HPF 2 -> 3", ENGI_JUNO, "", 40, P_E6, 2, 3, 0);
    pjump("J-106 HPF 3 -> 0", ENGI_JUNO, "", 40, P_E6, 3, 0, 0);
    pjump("J-MINI DRIVE off -> on", ENGI_LADDER, "Init", 40, P_E7, 0, 64, 0);
    pjump("J-MINI DRIVE on -> off", ENGI_LADDER, "Init", 40, P_E7, 64, 0, 0);
    pjump("J-PRO MONO on, a note held", ENGI_POLYMOD, "Init", 40, P_VOICE, V_POLY, V_LEGATO, 0);
    pjump("J-FISA TREMOLO off -> on", ENGI_WHEEL, "Garage Org", 52, P_LD_AMP, 0, 64, 0);
    pjump("J-FISA TREMOLO on -> off", ENGI_WHEEL, "Garage Org", 52, P_LD_AMP, 64, 0, 0);
    pjump("J-C80 RING MOD off -> on", ENGI_DUAL, "Sine Lead", 40, C8_RM, 0, 100, 0);   /* (0.6.4: at its slowest) */
    pjump("J-C80 RING MOD on -> off", ENGI_DUAL, "Sine Lead", 40, C8_RM, 100, 0, 0);
    pjump("J-C80 SINE LEVEL 0 -> 127", ENGI_DUAL, "Sine Lead", 40, C8_V(0, C8_SIN), 0, 127, 0);
    pjump("J-C80 HPF 0 -> 90", ENGI_DUAL, "Brass 16+8", 40, C8_V(0, C8_HPF), 0, 90, 0);
    pjump("J-C80 HPF 90 -> 0, RES high", ENGI_DUAL, "Funky 3+4", 40, C8_V(0, C8_HPF), 90, 0, 0);
    pjump("J-C80 TREMOLO off -> on", ENGI_DUAL, "Sine Lead", 40, P_LD_AMP, 0, 64, 0);
    pjump("J-C80 TREMOLO on -> off", ENGI_DUAL, "Sine Lead", 40, P_LD_AMP, 64, 0, 0);
    pjump("J-B3 TREMOLO off -> on", ENGI_TONE, "", 52, P_LD_AMP, 0, 64, 0);
    pjump("J-B3 TREMOLO on -> off", ENGI_TONE, "", 52, P_LD_AMP, 64, 0, 0);
    pjump("J-CZ1 CHORUS off -> on", ENGI_PHASE, "", 52, P_CHOR, 0, 64, 0);
    pjump("J-CZ1 CHORUS on -> off", ENGI_PHASE, "", 52, P_CHOR, 64, 0, 0);
    pjump("J-8 VCF LFO 0 -> 5", ENGI_JU8, "", 40, J8_FLFO, 0, 64, 0);
    pjump("J-8 BEND VCF on, VCA LFO 0 -> 3", ENGI_JU8, "", 40, P_LD_AMP, 0, 127, 0);
    pjump("J-DX7 MOD TIME NORMAL -> LONG", ENGI_FM6, "", 52, P_E4, 0, 63, 0);
    pjump("J-DX7 MOD TIME LONG -> SHORT", ENGI_FM6, "", 52, P_E4, 63, -64, 0);
    pjump("J-DX7 MOD TIME SHORT -> NORMAL", ENGI_FM6, "", 52, P_E4, -64, 0, 0);
    /* 6) a retrigger (MONO: the same voice, a new note while it sounds) */
    retrig("J-MINI MONO retrigger (FAT STAB, its ATK 0: a snap)", ENGI_LADDER, "Fat Stab", 0);
    retrig("J-MINI MONO retrigger (FAT STAB, ATK 20)", ENGI_LADDER, "Fat Stab", 20);
    retrig("J-MINI MONO retrigger (Soft Brass)", ENGI_LADDER, "Soft Brass", -1);
    retrig("J-PRO MONO retrigger (Poly Pad)", ENGI_POLYMOD, "Poly Pad", -1);
    retrig("J-PRO MONO retrigger (INIT, ATK 20)", ENGI_POLYMOD, "Init", 20);
    retrig("J-C80 MONO retrigger (Brass 16+8)", ENGI_DUAL, "Brass 16+8", -1);
    retrig("J-106 MONO retrigger (ATK 20)", ENGI_JUNO, "", 20);
    retrig("J-FISA MONO retrigger", ENGI_WHEEL, "Garage Org", -1);
    /* 6) a voice stolen by another part (the budget of NVOICE full) */
    steal("J-106 voice stolen by part 2", ENGI_JUNO, "");
    steal("J-MINI voice stolen by part 2", ENGI_LADDER, "Soft Brass");
    steal("J-PRO voice stolen by part 2", ENGI_POLYMOD, "Poly Pad");
    steal("J-C80 voice stolen by part 2", ENGI_DUAL, "Brass 16+8");
    steal("J-FISA voice stolen by part 2", ENGI_WHEEL, "Garage Org");
    /* 5) a preset load while a note sounds (the same synth: no engine switch's fade before) */
    pload("J-106 preset A11 -> another, a note sounding", ENGI_JUNO, "", ENGI_JUNO, "");
    pload("J-MINI MINI LEAD -> SUB BASS, a note sounding", ENGI_LADDER, "Mini Lead", ENGI_LADDER, "Sub Bass");
    pload("J-PRO POLY PAD -> BELL MOD, a note sounding", ENGI_POLYMOD, "Poly Pad", ENGI_POLYMOD, "Bell Mod");
    pload("J-C80 BRASS 16+8 -> SINE LEAD, a note sounding", ENGI_DUAL, "Brass 16+8", ENGI_DUAL, "Sine Lead");
    pload("J-FISA GARAGE ORG -> LO BASS, a note sounding", ENGI_WHEEL, "Garage Org", ENGI_WHEEL, "Lo Bass");
    pload("J-C80 -> J-MINI (another synth: the engine switch's fade)", ENGI_DUAL, "Brass 16+8", ENGI_LADDER, "Mini Lead");
    if (getenv("BENCH")) {                        /* host ns: the chorus's line written while OFF, a switching block */
        static int32_t in[CTL], l[CTL], r[CTL];
        juno_chorus_t *c = &juno_part[3].ch;
        double best[3] = {1e30, 1e30, 1e30};
        uint32_t k, m, i, nb = 20000;
        for (i = 0; i < CTL; i++)
            in[i] = (int32_t)(i * 997u % 20000u) - 10000;
        for (k = 0; k < 20u; k++)
            for (m = 0; m < 3u; m++) {
                double t0 = (double)now_ns();
                for (i = 0; i < nb; i++)
                    if (m == 0)
                        jch_feed(c, in, CTL);
                    else if (m == 1)
                        juno_chorus(c, 1, 1, in, l, r, CTL);           /* steady I */
                    else
                        juno_chorus(c, i & 1u ? 1u : 2u, 1, in, l, r, CTL);   /* switching every block */
                t0 = ((double)now_ns() - t0) / nb;
                best[m] = t0 < best[m] ? t0 : best[m];
            }
        printf("yei click: BENCH ns/block: chorus OFF line write %.0f, chorus I steady %.0f, a switching block %.0f\n",
               best[0], best[1], best[2]);
    }
    printf("yei click: %d FAIL\n", fails);
    return fails != 0;
}
