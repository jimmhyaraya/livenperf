/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.2: no click when a control moves live. The sister firmware (Yei Edition 0.1.1) clicked when MASTER or a
 * level turned: the gain was held for the whole block of CTL samples (0.73 ms), so a move was a step of the gain at the
 * block's edge on the whole signal at once. Here every gain or parameter the mix takes from a live control is checked
 * the same way: a low sine sounds (a held part at 110 Hz, or the 808 kick's long tail), the control jumps between two
 * blocks, and over the next WIN blocks the largest sample-to-sample step AT a block's edge is compared with the largest
 * one INSIDE the blocks (the signal's own slope, plus a ramp's increments). A gain ramped sample by sample: the same
 * (measured x0.7 .. x1.2). A gain held per block: the whole move in one sample (measured x2.3 .. x63 before 2.2).
 * The bound, edge <= inside x 1.25 + 4 LSB: a ramp's edge step is one more of its inside steps, so the ratio is 1 but
 * for the sine's slope changing by < 1 % from one sample to the next and the rounding; the smallest click found (DUST
 * leaving 0, x2.3; SPACE's glide x3.8) is far over it. Each case is run with the move at 13 points of the sine's turn
 * (110 Hz: 12.5 blocks), each in its own fork()ed process (no echo, voice or glide left from the case before).
 * Where the gain is applied is where it is measured: the codec's output (LEVEL, PAN, MUTE, MASTER, the drums' LEVEL,
 * PAN and MUTE, DUST, FILTER, the track's FILTER, a note let go as LATCH OFF lets it go), USB AUDIO = FULL's stream (the
 * pedal's MUTE), the send buses into the reverb / delay / chorus (a track's REV, DLY, CHO, SPACE, the drums' sends, with
 * and without the SLICER), the delay line as written (its REPEAT, which SPACE raises: ECHO THROW) and the delay's output
 * (its LEVEL). The SMK-37's faders and the remote move these same values (lnp_pads.c lnp_fd_set: LEVEL, REV, DLY,
 * FILTER, SPACE, DUST, PUNCH, MASTER through the main loop's MASTER).
 * PUNCH (punch.c, every one of its 27 effects): on and off, the largest step in the 4 blocks after each must not pass
 * the larger of the dry sine's and the held effect's own (x 1.25 + 4: a loop's seam, a gate, a crusher are the effect);
 * its amount (PUNCH DEPTH, the pads' pressure) moved while held, as a scene. DROP: its steps silent, nothing ringing
 * cut. Then: nothing moving, nothing changes (tests/regress.c's golden renders, bit for bit, are the check of that).
 * LIVEnPERF 2.2, second pass: every engine's own values, the DRIVE, VCE, TYPE and ENV / LFO amounts, an edited sound
 * given back at once (engines_all); the reverb's SIZE and DAMP and the chorus' DEPTH (bus_into); a bank change's
 * STAGE knobs back to 0 in time.
 * argv[1] (any): where each large step is. Exit status: the number of failed checks. */
#include "editor_host.c"                               /* (hostsim.c and the rest: the songs, scenes and SHOW) */

#define WIN 64u                                         /* blocks measured after the move (FILTER's glide: ~40) */
#define NB (WIN + 4u)
#define NPH 13u
static int fails;
static int eng_ok;                                     /* (LIVEnPERF 2.2) the engines' cases passed */
static int verbose;
static void check(int ok, const char *what)
{
    printf("ramp: %-104s %s\n", what, ok ? "ok" : "FAIL");
    fails += !ok;
}

enum { S_OUTL, S_OUTR, S_USBL, S_SR, S_SD, S_SC, S_N };
static int32_t cap[S_N][NB * CTL];

static void part_sine(track_t *t, uint32_t note)
{
    host_preset(t, 0, 5);                               /* ANALOG, a plain held sine (hostsim.c xfade_sine) */
    t->p[P_E0] = 3;
    t->p[P_E1] = t->p[P_E2] = t->p[P_E3] = 0;
    t->p[P_ED_FX] = 0;
    t->p[P_E4] = 127;
    t->p[P_E5] = t->p[P_E6] = 0;
    t->p[P_ED_FLT] = 0;
    t->p[P_ATK] = 0;
    t->p[P_SUS] = 127;
    t->p[P_REL] = 100;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_VOICE] = V_POLY;
    t->p[P_LEVEL] = 90;
    t->p[P_PAN] = 0;
    trk_note_on(t, note, 100);
}

/* one block of the whole mix, its streams kept at block b of the capture */
static void blk(uint32_t b)
{
    static int32_t o[2u * CTL];
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < CTL; i++) {
        uint32_t j = b * CTL + i;
        cap[S_OUTL][j] = o[2u * i], cap[S_OUTR][j] = o[2u * i + 1u];
        cap[S_USBL][j] = usb_out[2u * i];
        cap[S_SR][j] = acc[0].sr[i], cap[S_SD][j] = acc[0].sd[i], cap[S_SC][j] = acc[0].sc[i];
    }
}

/* the largest step of y[a .. b) at the blocks' edges (*edge) and inside them (*in) */
static void steps(const int32_t *y, uint32_t a, uint32_t b, int32_t *edge, int32_t *in)
{
    uint32_t j;
    *edge = *in = 0;
    for (j = a ? a : 1u; j < b; j++) {
        int32_t d = y[j] - y[j - 1u];
        d = d < 0 ? -d : d;
        if (j % CTL == 0u)
            *edge = d > *edge ? d : *edge;
        else
            *in = d > *in ? d : *in;
        if (verbose && d > 2000)
            printf("  step %d at block %u sample %u\n", d, j / CTL, j % CTL);
    }
}
static int32_t peak(const int32_t *y, uint32_t a, uint32_t b)
{
    int32_t pk = 0;
    for (; a < b; a++)
        pk = y[a] > pk ? y[a] : -y[a] > pk ? -y[a] : pk;
    return pk;
}

/* run f(arg) in a child (all state as at the start), its three numbers back */
static void forked(void (*f)(uint32_t, int32_t *), uint32_t arg, int32_t r[3])
{
    int fd[2];
    pid_t p;
    r[0] = r[1] = r[2] = -1;
    if (pipe(fd))
        return;
    fflush(stdout);
    if (!(p = fork())) {
        int32_t v[3] = {0, 0, 0};
        close(fd[0]);
        f(arg, v);
        fflush(stdout);
        if (write(fd[1], v, sizeof v) != (ssize_t)sizeof v)
            _exit(1);
        _exit(0);
    }
    close(fd[1]);
    if (read(fd[0], r, 3 * sizeof(int32_t)) != 3 * (ssize_t)sizeof(int32_t))
        r[0] = r[1] = r[2] = -1;
    close(fd[0]);
    waitpid(p, 0, 0);
}

static void report(const char *name, int from, int to, int32_t pk, int32_t e, int32_t in, int check_it)
{
    char m[220];
    snprintf(m, sizeof m, "%-26s %5d -> %-5d peak %6d, edge step %6d, inside %6d (x%.1f)", name, from, to, pk, e, in,
             in > 0 ? (double)e / in : 0.0);
    if (check_it)
        check(e >= 0 && in > 0 && e <= in + in / 4 + 4, m);
    else
        printf("ramp: %s (not checked)\n", m);
}

/* ---- a scene: prep() sets the sound up (and plays it), the control at from, settle (+ the phase) blocks; then 2
 * blocks, the control to `to`, WIN + 2 blocks more; the steps of stream s */
static struct {
    void (*prep)(void);
    void (*set)(int);
    int from, to, s;
    uint32_t settle;
} sc;
static void scene_run(uint32_t ph, int32_t *v)
{
    uint32_t b;
    host_tracks_init();
    sc.prep();
    sc.set(sc.from);
    for (b = 0; b < sc.settle + ph; b++)
        blk(0);
    blk(0), blk(1);
    sc.set(sc.to);
    for (b = 2; b < NB; b++)
        blk(b);
    steps(cap[sc.s], 0, NB * CTL, &v[0], &v[1]);
    v[2] = peak(cap[sc.s], 0, NB * CTL);
}
static void scene(const char *name, void (*prep)(void), void (*set)(int), int from, int to, uint32_t settle, int s,
                  int check_it)
{
    uint32_t ph;
    int32_t e = 0, in = 0, pk = 0, r[3];
    sc.prep = prep, sc.set = set, sc.from = from, sc.to = to, sc.settle = settle, sc.s = s;
    for (ph = 0; ph < NPH; ph++) {
        forked(scene_run, ph, r);
        if (r[0] < 0) {
            e = -1;
            break;
        }
        e = r[0] > e ? r[0] : e, in = r[1] > in ? r[1] : in, pk = r[2] > pk ? r[2] : pk;
    }
    report(name, from, to, pk, e, in, check_it);
}

static void p_part(void) { part_sine(&trk[0], 45); }   /* A2, 110 Hz */
static void p_part_usb(void) { p_part(); usb_full_now = 1; }
static void p_part_rel0(void) { p_part(); trk[0].p[P_REL] = 0; }
static void p_part_rev(void) { p_part(); trk[0].p[P_REV] = 60; }
static void s_level(int v) { trk[0].p[P_LEVEL] = (int16_t)v; }
static void s_pan(int v) { trk[0].p[P_PAN] = (int16_t)v; }
static void s_rev(int v) { trk[0].p[P_REV] = (int16_t)v; }
static void s_dly(int v) { trk[0].p[P_DLY] = (int16_t)v; }
static void s_cho(int v) { trk[0].p[P_CHOR] = (int16_t)v; }
static void s_space(int v) { fx_space = (uint8_t)v; }
static void s_mute(int v) { trk[0].p[P_MUTE] = (int16_t)v; }
static void s_solo(int v) { song.solo = (uint8_t)v; }
static void s_master(int v) { song.master_q12 = (uint32_t)v; }
static void s_pmute(int v) { lnp_mute = (uint8_t)v; }
static void s_dust(int v) { song.g[G_DUST] = (int16_t)v; }
static void s_filt(int v) { song.g[G_FILT] = (int16_t)v; }
static void s_tflt(int v) { trk[0].p[P_TFLT] = (int16_t)v; }
static void s_acut(int v) { trk[0].p[P_E4] = (int16_t)v; }
static void s_latch(int v)                              /* LATCH OFF: what it held ends (lnp_seq.c: the keys let go) */
{
    if (v)
        trk_note_off(&trk[0], 45);
}

static void p_kick(void)
{
    memset(&drums, 0, sizeof drums);
    drums.set = -2;
    TDRUM->p[P_E0] = (int16_t)DRUM_SAMPLED;             /* the 808: its kick a long low sine */
    song.g[G_DRLVL] = 100, song.g[G_DRREV] = 0, song.g[G_DRDLY] = 0;
    drum_on(36, 110);
}
static void p_kick_slcr(void) { p_kick(); TDRUM->p[P_SLCR] = SL_GATE; TDRUM->p[P_SLDEPTH] = 0; }
static void s_drlvl(int v) { song.g[G_DRLVL] = (int16_t)v; }
static void s_drpan(int v) { TDRUM->p[P_PAN] = (int16_t)v; }
static void s_drrev(int v) { song.g[G_DRREV] = (int16_t)v; }
static void s_drdly(int v) { song.g[G_DRDLY] = (int16_t)v; }
static void s_drmute(int v) { TDRUM->p[P_MUTE] = (int16_t)v; }
static void s_drflt(int v) { TDRUM->p[P_TFLT] = (int16_t)v; }
static void s_drop(int v) { lnp_drop = (uint8_t)v; }

/* ---- the delay bus alone (as tests/lnp_dly_test.c): a 110 Hz sine into its send; its LEVEL (G_DMIX) seen at its
 * output, its REPEAT (G_DFDBK, and SPACE raising it: ECHO THROW's glide) in the line as written (the step there comes
 * out a delay time later, wherever that falls in a block) */
static struct {
    int16_t *gv;
    int from, to, line, space, into;                    /* into: 0 the delay, 1 the reverb, 2 the chorus (2.2) */
} bs;
static void bus_run(uint32_t k, int32_t *v)
{
    static int32_t z[CTL], in[CTL], wl[CTL], wr[CTL], y[NB * CTL];
    uint32_t b, i, ph = 0, w0;
    host_tracks_init();
    song.g[G_DMIX] = 100, song.g[G_DFDBK] = 40, song.g[G_DCOLOR] = 127, song.g[G_DTIME] = 1;
    *bs.gv = (int16_t)bs.from;
    for (b = 0; b < 600u + k + NB; b++) {
        int32_t bb = (int32_t)b - (int32_t)(600u + k);
        if (bb == 2)
            *bs.gv = (int16_t)bs.to, fx_space = (uint8_t)bs.space;
        thr_dly = lnp_thr(thr_dly, 0);                  /* (as mix_block: SPACE's floor) */
        for (i = 0; i < CTL; i++)
            in[i] = (int32_t)(16000.0 * sin(6.283185307 * 110.0 * ph++ / FS));
        w0 = bs.line == 2 ? fx.line_i[1] : fx.dly_w;
        fx_buses(bs.into == 2 ? in : z, bs.into ? z : in, bs.into == 1 ? in : z, wl, wr, CTL);
        if (bb >= 0)
            for (i = 0; i < CTL; i++)
                y[(uint32_t)bb * CTL + i] = bs.line == 2 ? rev_line[REV_LINE[0] + REV_MOD + 2u + (w0 + i) % REV_LINE[1]]
                                          : bs.line ? dly_buf[(w0 + i) & (DLY_LEN - 1u)] : wl[i];
    }
    steps(y, 0, NB * CTL, &v[0], &v[1]);
    v[2] = peak(y, 0, NB * CTL);
}
static int16_t no_value;
static void bus_into(const char *name, int16_t *gv, int from, int to, int line, int space, int into)
{
    uint32_t k;
    int32_t e = 0, in = 0, pk = 0, r[3];
    bs.gv = gv, bs.from = from, bs.to = to, bs.line = line, bs.space = space, bs.into = into;
    for (k = 0; k < NPH; k++) {
        forked(bus_run, k, r);
        if (r[0] < 0) {
            e = -1;
            break;
        }
        e = r[0] > e ? r[0] : e, in = r[1] > in ? r[1] : in, pk = r[2] > pk ? r[2] : pk;
    }
    report(name, space ? 0 : from, space ? space : to, pk, e, in, 1);
}

static void bus(const char *name, int16_t *gv, int from, int to, int line, int space)
{
    bus_into(name, gv, from, to, line, space, 0);
}

/* ---- LIVEnPERF 2.2: an engine's own values (P_E0..P_E7, its EDIT page), and the sound pages' values an engine reads
 * per block (DRIVE, VOICE's mode, the filter TYPE, the ENV / LFO amounts on FLT and SHP), moved under a held note, on
 * every engine's INIT (or first) preset: each value to its far end and a quarter of the way there, the common ones from
 * their default to their top. Then an edited sound given back all at once (lnp_parts.c lnp_snd_forget, lnp_pages.c
 * lnp_bun_back: the same engine, every value written in one go, the note held). At b9a7fb61 here: 65 of these failed, up
 * to 31 times the slope (FM6 VCE), 19 (PHASE WAVE), a sound given back 24 (FM6), 6 engines of it; over every preset, up
 * to 53 (PHASE WAVE). Now a ramp, a crossfade or (a value with names) the part out and back in over 2 blocks each (voice.c PE_DIP):
 * the same bound. 4 phases each; a case silent at its end is not checked. argv[1]: each case printed */
static struct {
    uint32_t e, pi, id, give;
    int from, to;
} en;
static void eng_run(uint32_t ph, int32_t *v)
{
    static int16_t keep[P_COUNT];
    uint32_t b, k;
    track_t *t = &trk[0];
    const engine_t *E = ENGINES[en.e];
    host_tracks_init();
    host_preset(t, en.e, en.pi);
    t->p[P_ATK] = 0;
    t->p[P_SUS] = 127;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[P_LEVEL] = 90, t->p[P_PAN] = 0;
    host_example_preset(0, en.e, en.pi, 1);             /* (SAMPLE: a sound in its slot) */
    memcpy(keep, t->p, sizeof keep);
    if (en.give) {                                      /* the edit: a quarter of the way to each value's far end */
        for (k = 0; k < 8u; k++) {
            const param_desc_t *d = &E->edit[k];
            int x = t->p[P_E0 + k], to = x - d->min > d->max - x ? d->min : d->max;
            t->p[P_E0 + k] = (int16_t)(x + (to - x) / 4);
        }
        t->p[P_ED_FLT] = 40, t->p[P_DIST] = 30, t->p[P_REV] = 60, t->p[P_DETUNE] = 20;
    } else {
        t->p[en.id] = (int16_t)en.from;
    }
    trk_note_on(t, en.e == ENGI_SLICE ? 60 : 45, 100);
    for (b = 0; b < 136u + ph; b++)
        blk(0);
    for (b = 0; b < 14u; b++)                           /* (a turn of the note before: a saw's own edge may fall on a
                                                         * block's edge, the sound after the move be darker) */
        blk(b);
    if (en.give)
        memcpy(t->p, keep, sizeof keep);                /* (as lnp_bun_back: all of it at once) */
    else
        t->p[en.id] = (int16_t)en.to;
    for (b = 14; b < NB; b++)
        blk(b);
    steps(cap[S_OUTL], 0, NB * CTL, &v[0], &v[1]);
    v[2] = peak(cap[S_OUTL], (NB - 8u) * CTL, NB * CTL);
}
static void eng_case(const char *what, uint32_t id, int from, int to, uint32_t give)
{
    uint32_t ph;
    int32_t e = 0, in = 0, pk = 0, r[3];
    char m[120];
    en.id = id, en.from = from, en.to = to, en.give = give;
    for (ph = 0; ph < 4u; ph++) {
        forked(eng_run, ph * 3u, r);
        if (r[0] < 0) {
            e = -1;
            break;
        }
        e = r[0] > e ? r[0] : e, in = r[1] > in ? r[1] : in, pk = r[2] > pk ? r[2] : pk;
    }
    snprintf(m, sizeof m, "%s %s %s", ENGINES[en.e]->name, ENGINES[en.e]->presets[en.pi].name, what);
    if (e >= 0 && !pk && !verbose)
        return;                                         /* (silent at its end: nothing to hear) */
    if (verbose || e < 0 || in <= 0 || e > in + in / 4 + 4)
        report(m, from, to, pk, e, in, 1);
    else
        eng_ok++;
}
static void engines_all(void)
{
    static const uint8_t COM[] = {P_DIST, P_VOICE, P_FTYPE, P_ED_FLT, P_ED_SHP, P_LD_FLT, P_LD_SHP};
    uint32_t e, k;
    for (e = 0; e < NENGINES; e++) {
        const engine_t *E = ENGINES[e];
        if (ENG_HIDDEN(e) || !E->npresets)
            continue;
        en.e = e;
        en.pi = str_eq(E->presets[E->npresets - 1u].name, "INIT") ? E->npresets - 1u : 0u;
        if (str_eq(E->presets[en.pi].name, "GM KIT"))
            continue;                                   /* (a drum kit: the drums' cases above) */
        for (k = 0; k < 8u; k++) {
            const param_desc_t *d = &E->edit[k];
            int x = E->presets[en.pi].e[k], to = x - d->min > d->max - x ? d->min : d->max;
            if (d->min == d->max)
                continue;
            eng_case(d->label, P_E0 + k, x, to, 0);
            eng_case(d->label, P_E0 + k, x, x + (to - x) / 4, 0);
        }
        for (k = 0; k < sizeof COM; k++)
            eng_case(TP[COM[k]].label, COM[k], TP[COM[k]].def, TP[COM[k]].max, 0);
        eng_case("given back (all at once)", 0, 0, 0, 1);
    }
    printf("ramp: engines: %d moves under a held note within the bound\n", eng_ok);
}

/* ---- LIVEnPERF 2.3 (audit of 2.2's clicks, L5): PHYS MODAL / MEMB, STRC or POS moved under a held high note: the
 * block's extra call with the old values (eng_phys.c, the gains' ramp) leaves the modes' states as they are. Its own
 * mode count (the old values at this block's pitch, a bend moving it) can be lower than this block's or the last
 * one's: it zeroed the modes above it, a ringing top mode cut. arg: note | model << 8
 * | moved << 9 | id << 10 (0 STRC, 1 POS) | from << 11 | to << 18. v[0]: a hash of every mode's state after the move's
 * block, v[1]: the modes ringing; moved 0: the same block with the old values already the new ones (no extra call) */
static void phys_run(uint32_t arg, int32_t *v)
{
    track_t *t = &trk[0];
    uint32_t b, i, note = arg & 0xFFu, md = (arg >> 8) & 1u ? PM_MEMB : PM_MODAL, id = (arg >> 10) & 1u ? P_E4 : P_E1;
    int from = (int)((arg >> 11) & 127u), to = (int)((arg >> 18) & 127u);
    phys_slot_t *S;
    uint32_t h = 2166136261u;
    host_tracks_init();
    host_preset(t, ENGI_PHYS, 0);
    t->p[P_E0] = (int16_t)md;
    t->p[P_E6] = 0;                                     /* (struck: no bow / no bend) */
    t->p[P_ATK] = 0, t->p[P_SUS] = 127;
    t->p[P_DIST] = t->p[P_CHOR] = t->p[P_DLY] = t->p[P_REV] = 0;
    t->p[id] = (int16_t)from;
    trk_note_on(t, note, 120);
    for (b = 0; b < 6u; b++)
        blk(0);
    t->p[id] = (int16_t)to;
    song.g[G_BEND] = 12, t->bend = 8191;                /* (the pitch up in the same block: a bend, as the audit says:
                                                          * the old values' modes counted at this block's pitch) */
    if (!((arg >> 9) & 1u))                             /* (as if the last block had rendered the new value) */
        pe_last[0][(id - P_E0) & 7u] = (int16_t)to;
    blk(1);
    S = phys_slot_of(t, &t->v[0]);
    for (i = 0; S && i < PX_NMODE; i++) {
        h = (h ^ (uint32_t)S->u.m.s[i][0]) * 16777619u;
        h = (h ^ (uint32_t)S->u.m.s[i][1]) * 16777619u;
        v[1] += S->u.m.s[i][0] != 0 || S->u.m.s[i][1] != 0;
    }
    v[0] = (int32_t)(h & 0x7FFFFFFFu);
    v[2] = S != 0;
}
static void phys_modes(void)
{
    static const uint8_t NOTE[] = {84, 96, 108, 115};
    static const uint8_t MV[][3] = {{0, 127, 0}, {0, 0, 127}, {1, 0, 127}, {1, 127, 0}};   /* id, from, to */
    uint32_t n, k, md, bad = 0, cases = 0;
    char m[120];
    for (md = 0; md < 2u; md++)
        for (n = 0; n < sizeof NOTE; n++)
            for (k = 0; k < sizeof MV / sizeof MV[0]; k++) {
                uint32_t a = NOTE[n] | md << 8 | (uint32_t)MV[k][0] << 10 | (uint32_t)MV[k][1] << 11 |
                             (uint32_t)MV[k][2] << 18;
                int32_t ra[3], rb[3];
                forked(phys_run, a | 1u << 9, ra);
                forked(phys_run, a, rb);
                cases++;
                if (ra[2] != 1 || rb[2] != 1 || ra[0] != rb[0]) {
                    bad++;
                    snprintf(m, sizeof m, "PHYS %s note %u %s %u -> %u: the modes' states kept (%d / %d ringing)",
                             md ? "MEMB" : "MODAL", NOTE[n], MV[k][0] ? "POS" : "STRC", MV[k][1], MV[k][2], ra[1], rb[1]);
                    check(0, m);
                }
            }
    snprintf(m, sizeof m, "PHYS MODAL / MEMB: STRC, POS moved: every mode's state kept (%u cases)", cases);
    check(!bad, m);
}

/* ---- PUNCH: the effect fx on a 110 Hz sine (as the mix reaches punch_process), on at block E, off at E + H. arg:
 * fx | phase << 8 | depth move << 16. v: the largest step after on and after off (4 blocks each), and the larger of
 * the dry sine's and the held effect's own steps (a depth move: the 4 blocks after it, against the held effect's) */
#define PE 100u
#define PH 300u
static int32_t py[(PE + 16u + PH + 40u) * CTL];   /* (the phase: up to 9 blocks later) */
static void punch_run(uint32_t arg, int32_t *v)
{
    static int32_t l[CTL], r[CTL], sc_[CTL], sd[CTL], sr[CTL], wl[CTL], wr[CTL];
    uint32_t fx = arg & 0xFFu, ph = (arg >> 8) & 0xFFu, dm = arg >> 16, b, i, t = 0, E = PE + ph, n = E + PH + 40u;
    int32_t a, bb, c, d, e2, f2;
    host_tracks_init();
    punch.req = -1, punch.cur = -1, punch.g = 0, punch.hold = 0;
    lnp_pwet = 127;
    for (b = 0; b < n; b++) {
        if (b == E)
            punch.req = (int8_t)fx;
        if (dm && b == E + PH / 2u)
            lnp_pwet = 40;
        if (b == E + PH)
            punch.req = -1;
        for (i = 0; i < CTL; i++, t++)
            l[i] = r[i] = (int32_t)(30000.0 * sin(6.283185307 * 110.0 * t / FS));
        memset(sc_, 0, sizeof sc_), memset(sd, 0, sizeof sd), memset(sr, 0, sizeof sr);
        punch_freeze_feed(sr, l, r, CTL);               /* (FREEZE: the reverb, as mix_block) */
        fx_buses(sc_, sd, sr, wl, wr, CTL);
        for (i = 0; i < CTL; i++)
            l[i] += wl[i], r[i] += wr[i];
        punch_process(l, r, CTL);
        for (i = 0; i < CTL; i++)
            py[b * CTL + i] = l[i];
    }
    steps(py, (E - 20u) * CTL, E * CTL, &a, &bb);       /* dry */
    a = a > bb ? a : bb;
    if (dm) {
        steps(py, (E + 8u) * CTL, (E + PH / 2u) * CTL, &c, &d);   /* held, before the move */
        steps(py, (E + PH / 2u) * CTL, (E + PH / 2u + 4u) * CTL, &e2, &f2);
        v[0] = e2 > f2 ? e2 : f2, v[1] = 0, v[2] = c > d ? c : d;
        v[2] = (v[2] + v[2] / 4 + 4) | peak(py, (E + 8u) * CTL, (E + PH) * CTL) << 16;
        return;
    }
    steps(py, (E + 8u) * CTL, (E + PH) * CTL, &c, &d);  /* held */
    c = c > d ? c : d;
    steps(py, E * CTL, (E + 4u) * CTL, &e2, &f2);       /* on */
    v[0] = e2 > f2 ? e2 : f2;
    steps(py, (E + PH) * CTL, (E + PH + 4u) * CTL, &e2, &f2);   /* off */
    v[1] = e2 > f2 ? e2 : f2;
    v[2] = a > c ? a : c;
    v[2] = (v[2] + v[2] / 4 + 4) | peak(py, (E + 8u) * CTL, (E + PH) * CTL) << 16;   /* (the bound; the held peak) */
}
static void punch_case(uint32_t fx, uint32_t dm)
{
    uint32_t ph;
    int32_t on = 0, off = 0, bound = 0, pk = 30000, r[3];
    char m[220];
    for (ph = 0; ph < 4u; ph++) {                       /* the move at 4 points of the sine's turn */
        forked(punch_run, fx | ph * 3u << 8 | dm << 16, r);
        if (r[0] < 0) {
            on = -1;
            break;
        }
        on = r[0] > on ? r[0] : on, off = r[1] > off ? r[1] : off;
        bound = (r[2] & 0xFFFF) > bound ? r[2] & 0xFFFF : bound, pk = (r[2] >> 16) > pk ? r[2] >> 16 : pk;
    }
    bound += (30000 + pk) * 512 / 32768;                /* + the FADE's step: dry and wet a fade of 64 samples apart */
    if (dm)
        snprintf(m, sizeof m, "PUNCH %-9s DEPTH 127 -> 40 while held: step %6d, bound %6d", PUNCH_NAME[fx], on, bound);
    else
        snprintf(m, sizeof m, "PUNCH %-9s on: step %6d, off: step %6d, bound %6d", PUNCH_NAME[fx], on, off, bound);
    check(on >= 0 && on <= bound && off <= bound, m);
}

/* ---- a part (scene) change and a bank (song) change, in rehearsal and in SHOW, with the parts shown (T1..T3) or one
 * player (the unit's way): two songs, each with sound 1 (ANALOG SUB BASS) and sound 2 (ANALOG SINE PAD) and two scenes
 * (sound 1, then sound 2). A note held on the chosen player, then the change; the largest step in the 60 blocks after
 * it against the larger of the steps before (40 blocks) and after them (60 more), x 1.25 + 4, plus what a fade of 64
 * samples between the two may add (as PUNCH's). arg: bit 0 SHOW, bit 1 the bank, bit 2 the parts shown, bit 3 the
 * STAGE knobs up (DUST 20, FILTER +40, SPACE 100: a bank sets them back to 0), 8.. phase */
static int32_t sy[(40u + 120u) * CTL];
static void show_blocks(uint32_t n, uint32_t *at)
{
    static int32_t o[2u * CTL];
    uint32_t i;
    while (n--) {
        mix_block(o, CTL);
        if (at && *at < 160u) {
            for (i = 0; i < CTL; i++)
                sy[*at * CTL + i] = o[2u * i];
            ++*at;
        }
        fm1_ms += 1;
        if (!(fm1_ms % 12u)) {
            if (!at)
                ui_frame();                             /* (it renders 22 blocks of its own: not while measured) */
            lnp_poll();
        }
    }
}
static void show_run(uint32_t arg, int32_t *v)
{
    static const uint8_t SND[2][2] = {{0, 2}, {0, 22}};  /* engine, preset: ANALOG SUB BASS, SINE PAD */
    uint32_t k, i, at = 0, ph = arg >> 8;
    int32_t a, b, c, d, e, f, pk;
    harness_init();
    lnp_parts_on = (uint8_t)((arg >> 2) & 1u);
    for (k = 0; k < 2u; k++) {
        for (i = 0; i < NPART; i++) {
            set_engine_of(&trk[i], SND[i & 1u][0]);
            apply_preset_to(&trk[i], SND[i & 1u][1]);
            trk[i].engine = trk[i].eng_req;
            trk[i].p[P_AMODE] = 0;
        }
        TDRUM->p[P_MUTE] = 1;
        if (lnp_put(k, 1))
            return;
        lnp_load_now(k);
        for (i = 0; i < 2u; i++) {
            song.sel = (uint8_t)i;
            if (lnp_put_snd(i, i))
                return;
        }
        lnp_scn[0].snd[0] = 0, lnp_scn[0].drum = 0;
        lnp_scn[1] = lnp_scn[0];
        lnp_scn[1].used = LNP_SCN_USED;
        lnp_scn[1].snd[0] = 1;
        lnp_set_touch();
        lnp_set_save();
    }
    lnp_set.n = 2, lnp_set.slot[0] = 0, lnp_set.slot[1] = 1;
    lnp_set_save();
    lnp_load_now(0);
    lnp_scene_apply(0, 0);
    if (arg & 1u)
        lnp_show_enter();
    show_blocks(200, 0);
    trk_note_on(lnp_parts_on ? &trk[0] : TSEL, 45, 100);   /* A2 held on T1 / the chosen player */
    if (arg & 8u)                                       /* the STAGE knobs turned (a bank starts them clean) */
        song.g[G_DUST] = 20, song.g[G_FILT] = 40, fx_space = 100;
    show_blocks(300u + ph, 0);
    show_blocks(40, &at);
    if (arg & 16u) {                                    /* (LIVEnPERF 2.2, the audit's L6) the STAGE knobs back to 0 */
        lnp_load_now(1);
        for (k = 1; k <= 64u; k++) {
            show_blocks(1, 0);
            if (!djf.mode && !dust.d && !thr_rev && !song.g[G_FILT] && !song.g[G_DUST] && !fx_space)
                break;
        }
        v[0] = (int32_t)k, v[1] = v[2] = 0;
        return;
    }
    if (arg & 2u)
        lnp_load_now(1);                                /* the bank */
    else
        lnp_scene_apply(1, 0);                          /* the part (scene) */
    show_blocks(120, &at);
    steps(sy, 0, 40u * CTL, &a, &b);                    /* before */
    steps(sy, 100u * CTL, 160u * CTL, &c, &d);          /* after */
    steps(sy, 40u * CTL, 100u * CTL, &e, &f);           /* the change */
    a = a > b ? a : b, c = c > d ? c : d;
    pk = peak(sy, 0, 40u * CTL) + peak(sy, 100u * CTL, 160u * CTL);
    v[0] = e > f ? e : f;
    v[1] = (a > c ? a : c);
    v[2] = v[1] + v[1] / 4 + 4 + pk * 512 / 32768;
}
static void show_case(uint32_t arg)
{
    uint32_t ph;
    int32_t st = 0, own = 0, bound = 0, r[3];
    char m[220];
    for (ph = 0; ph < 4u; ph++) {
        forked(show_run, arg | ph * 3u << 8, r);
        if (r[0] < 0) {
            st = -1;
            break;
        }
        st = r[0] > st ? r[0] : st, own = r[1] > own ? r[1] : own, bound = r[2] > bound ? r[2] : bound;
    }
    snprintf(m, sizeof m, "%s change, %-9s %-11s%s step %6d, own before / after %6d, bound %6d", arg & 2u ? "bank " : "scene",
             arg & 1u ? "SHOW," : "rehearsal,", arg & 4u ? "parts shown" : "one player", arg & 8u ? ", STAGE knobs" : "",
             st, own, bound);
    check(st >= 0 && st <= bound, m);
}

#ifndef RAMP_NO_MAIN                                    /* (2.6: tests/shared_obx_test.c takes its measures) */
int main(int argc, char **argv)
{
    uint32_t fx;
    verbose = argc > 1;
    printf("ramp: each move against the signal's own slope (edge step <= inside x 1.25 + 4)\n");
    scene("part LEVEL", p_part, s_level, 40, 120, 200, S_OUTL, 1);
    scene("part LEVEL", p_part, s_level, 120, 0, 200, S_OUTL, 1);
    scene("part PAN", p_part, s_pan, 0, 63, 200, S_OUTL, 1);
    scene("part MUTE", p_part, s_mute, 0, 1, 200, S_OUTL, 1);
    scene("part UNMUTE", p_part, s_mute, 1, 0, 200, S_OUTL, 1);
    scene("part SOLO (another)", p_part, s_solo, 0, 2, 200, S_OUTL, 1);
    scene("part REV send", p_part, s_rev, 0, 127, 200, S_SR, 1);
    scene("part REV send", p_part, s_rev, 60, 70, 200, S_SR, 1);
    scene("part DLY send", p_part, s_dly, 0, 127, 200, S_SD, 1);
    scene("part DLY send", p_part, s_dly, 127, 0, 200, S_SD, 1);
    scene("part CHO send", p_part, s_cho, 0, 127, 200, S_SC, 1);
    scene("SPACE (reverb send)", p_part, s_space, 0, 127, 200, S_SR, 1);
    scene("SPACE (delay send)", p_part, s_space, 0, 127, 200, S_SD, 1);
    scene("SPACE (reverb send)", p_part_rev, s_space, 127, 0, 200, S_SR, 1);
    scene("MASTER", p_part, s_master, 1024, 4096, 200, S_OUTL, 1);
    scene("MASTER", p_part, s_master, 4096, 0, 200, S_OUTL, 1);
    scene("pedal MUTE", p_part, s_pmute, 0, 1, 200, S_OUTL, 1);
    scene("pedal UNMUTE", p_part, s_pmute, 1, 0, 200, S_OUTL, 1);
    scene("pedal MUTE (USB FULL)", p_part_usb, s_pmute, 0, 1, 200, S_USBL, 1);
    scene("pedal UNMUTE (USB FULL)", p_part_usb, s_pmute, 1, 0, 200, S_USBL, 1);
    scene("DUST", p_part, s_dust, 0, 10, 200, S_OUTL, 1);
    scene("DUST", p_part, s_dust, 10, 0, 200, S_OUTL, 1);
    scene("DUST", p_part, s_dust, 5, 15, 200, S_OUTL, 1);
    scene("FILTER (STAGE) LP", p_part, s_filt, 0, -40, 200, S_OUTL, 1);
    scene("FILTER (STAGE) LP off", p_part, s_filt, -40, 0, 200, S_OUTL, 1);
    scene("FILTER (STAGE) HP", p_part, s_filt, 0, 40, 200, S_OUTL, 1);
    scene("FILTER (STAGE) HP off", p_part, s_filt, 40, 0, 200, S_OUTL, 1);
    scene("FILTER (STAGE) LP -> HP", p_part, s_filt, -40, 40, 200, S_OUTL, 1);
    scene("FILTER (STAGE) HP -> LP", p_part, s_filt, 63, -64, 200, S_OUTL, 1);   /* (2.2: the glide across, 4x) */
    scene("FILTER (STAGE) LP -> HP", p_part, s_filt, -64, 63, 200, S_OUTL, 1);
    scene("track FILTER LP", p_part, s_tflt, 0, -40, 200, S_OUTL, 1);
    scene("track FILTER LP off", p_part, s_tflt, -40, 0, 200, S_OUTL, 1);
    scene("track FILTER HP", p_part, s_tflt, 0, 40, 200, S_OUTL, 1);
    scene("track FILTER HP off", p_part, s_tflt, 40, 0, 200, S_OUTL, 1);
    scene("ANALOG CUT (a sound's knob)", p_part, s_acut, 127, 40, 200, S_OUTL, 1);
    scene("LATCH OFF (REL 0)", p_part_rel0, s_latch, 0, 1, 200, S_OUTL, 1);
    scene("LATCH OFF (REL 100)", p_part, s_latch, 0, 1, 200, S_OUTL, 1);
    scene("drums LEVEL", p_kick, s_drlvl, 40, 127, 60, S_OUTL, 1);
    scene("drums PAN", p_kick, s_drpan, 0, 63, 60, S_OUTL, 1);
    scene("drums REV send", p_kick, s_drrev, 0, 127, 60, S_SR, 1);
    scene("drums DLY send", p_kick, s_drdly, 0, 127, 60, S_SD, 1);
    scene("drums MUTE", p_kick, s_drmute, 0, 1, 60, S_OUTL, 1);
    scene("drums FILTER HP off", p_kick, s_drflt, 40, 0, 60, S_OUTL, 1);
    scene("drums PAN (SLICER on)", p_kick_slcr, s_drpan, 0, 63, 60, S_OUTL, 1);
    scene("drums REV send (SLICER on)", p_kick_slcr, s_drrev, 0, 127, 60, S_SR, 1);
    scene("drums DLY send (SLICER on)", p_kick_slcr, s_drdly, 0, 127, 60, S_SD, 1);
    scene("DROP (the kick ringing)", p_kick, s_drop, 0, 1, 60, S_OUTL, 1);
    bus("delay LEVEL (output)", &song.g[G_DMIX], 40, 127, 0, 0);
    bus("delay REPEAT (line)", &song.g[G_DFDBK], 20, 100, 1, 0);
    bus("SPACE: REPEAT (line)", &no_value, 0, 0, 1, 127);
    bus_into("reverb SIZE (line 2)", &song.g[G_RSIZE], 10, 127, 2, 0, 1);   /* (2.2: the loop gain ramped) */
    bus_into("reverb SIZE (line 2)", &song.g[G_RSIZE], 127, 0, 2, 0, 1);
    bus_into("reverb DAMP (line 2)", &song.g[G_RDAMP], 0, 127, 2, 0, 1);
    bus_into("reverb DAMP (line 2)", &song.g[G_RDAMP], 127, 0, 2, 0, 1);
    bus_into("chorus DEPTH (output)", &song.g[G_CDEPTH], 10, 127, 0, 0, 2);
    bus_into("chorus DEPTH (output)", &song.g[G_CDEPTH], 127, 0, 0, 0, 2);
    engines_all();
    phys_modes();
    for (fx = 0; fx < PUNCH_NFX; fx++)
        punch_case(fx, 0);
    punch_case(PX_LPF, 1);
    punch_case(PX_CRUSH, 1);
    for (fx = 0; fx < 16u; fx++)
        show_case(fx);
    {   /* LIVEnPERF 2.2 (the audit's L6): a bank change sets FILTER, DUST and SPACE back to 0; each is there (the
         * filter off, DUST's drive 0, the reverb's THROW floor 0) within 32 blocks (23 ms), in rehearsal and SHOW */
        int32_t r[3];
        char m[160];
        for (fx = 0; fx < 2u; fx++) {
            forked(show_run, 16u | 8u | 2u | fx, r);
            snprintf(m, sizeof m, "bank change, %s the STAGE knobs at their defaults after %d blocks (<= 32)",
                     fx ? "SHOW," : "rehearsal,", r[0]);
            check(r[0] >= 1 && r[0] <= 32, m);
        }
    }
    printf("ramp: %d failed\n", fails);
    return fails;
}
#endif
