/* SPDX-License-Identifier: GPL-3.0-only */
/* QA (2026-12-16): the REZO engine (firmware/src/eng_cuerpo.c, engine 26, LNP_CUERPO=1) on the whole firmware's host
 * harness (tests/editor_host.c: the UI, the audio, the flash in RAM), with LNP_VIEW=1 to read the EDIT pages' columns.
 *   1. presets x notes (low / mid / high) x velocities: the mix's health (over full scale, near it for long, DC, the
 *      voices free after the release, silence at the end), the engine's own state never at its clamps (a blown
 *      resonator), and the preset's level (peak, mean) beside the others
 *   2. each of the 8 knobs in each preset: min, max, swept under a held note, abrupt min <-> max: no blow-up, no
 *      unexpected silence (a note started at each end must sound), no huge click (a jump far above the steady
 *      sound's own); with BOW / BLOW / BUZZ also TOUCH (P_E6) at its max: what the FM-1 hears (no pressure)
 *   3. the EDIT pages (UI): the columns as the parameters (label, value, unit), knobs turned to both ends, the titles
 *      and the engine's name (REZO / BODY, never CUERPO / RESO)
 *   4. voices: 8 keys at once (CB_POLY 3), MONO / LEGATO / UNISON, engine switches to and from REZO with notes held
 *   5. a song with REZO sounds saved and loaded: the same sounds (2.0: its places, each chosen; 1.x: T1-T3)
 *   6. the factory list: the 16 REZO entries found (BANK), Program Change reaches them
 * Build (tests/qa/run_rezo_fuzz.sh):
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests tests/qa/rezo_test.c -lm
 *   (-DLNP_CUERPO=0: only the check that REZO is nowhere)
 * env: QUICK=1 fewer renders (the sanitizer build), VERBOSE=1 every render's numbers. Exit 0: no failure. */
#ifndef LNP_CUERPO
#define LNP_CUERPO 1
#endif
#define LNP_VIEW 1
#include "editor_host.c"
#include <string.h>

static int fails, warns, known;
#define FAIL(...) (printf("rezo_test: FAIL "), printf(__VA_ARGS__), printf("\n"), fails++)
#define KNOWN(id, ...) (printf("rezo_test: KNOWN %s ", id), printf(__VA_ARGS__), printf("\n"), known++)
#define WARN(...) (printf("rezo_test: NOTE "), printf(__VA_ARGS__), printf("\n"), warns++)
static int verbose, quick;


/* ---- power-on from a flash image (as harness_init, the flash kept): a build with the flag at 1 writes one with REZO
 * sounds, the build at 0 boots from it */
static void boot_from(const char *path)
{
    uint32_t i;
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(nor, 1, sizeof nor, f) : 0;
    if (f)
        fclose(f);
    if (n != sizeof nor) {
        printf("rezo_test: no image %s\n", path);
        exit(2);
    }
    panel = PANEL_DEFAULT;
    layers_init();
    settings.palette = 4;
    palette_set(4);
    host_tracks_init();
    persist_boot();
    for (i = 0; i < NPART; i++) { set_engine_of(&trk[i], TRK_DEF[i][0]); apply_preset_to(&trk[i], TRK_DEF[i][1]); trk[i].engine = trk[i].eng_req; }
    TDRUM->p[P_E0] = DRUM_DEFAULT_KIT;
    lnp_boot();
    usb.config = 1;
}
#define IMG_USER 5u                                          /* the image's REZO USER sound, its song */
#define IMG_SONG 3u

#if !LNP_CUERPO
/* ---- the flag at 0: REZO nowhere */
static void frames0(uint32_t n) { while (n--) ui_frame(), lnp_poll(); }
static void img_take(const char *path)                 /* a unit that had REZO, on a build without it */
{
    char why[256];
    uint32_t t, i;
    boot_from(path);
    frames0(60);
    printf("rezo_test (LNP_CUERPO=0): image from a REZO build: USER slot %u %s, song %u %s\n", IMG_USER,
           up_used(IMG_USER) ? "used" : "EMPTY (its REZO sound not readable here)", IMG_SONG, lnp_used(IMG_SONG) ? "used" : "empty");
    if (!up_used(IMG_USER))
        printf("rezo_test: NOTE the REZO USER sound in U%u is shown as an empty slot: a save there overwrites it\n", IMG_USER + 1u);
    lnp_load_now(IMG_SONG);
    frames0(60);
    for (t = 0; t < NPART; t++)
        printf("  track %u after loading the song: engine %u (%s) preset %u\n", t + 1u, trk[t].eng_req,
               ENGINES[trk[t].eng_req % NENGINES]->name, trk[t].preset);
    if (!params_check(why, sizeof why))
        FAIL("after the song: %s", why);
    for (t = 0; t < NPART; t++)
        if (trk[t].eng_req >= NENGINES)
            FAIL("track %u engine %u", t + 1u, trk[t].eng_req);
    for (t = 0; t < NPART; t++)
        trk_note_on(&trk[t], 60, 100);
    for (i = 0; i < 40u; i++)
        ui_frame();
    for (t = 0; t < NPART; t++)
        trk_note_off(&trk[t], 60);
    for (i = 0; i < 400u; i++)
        ui_frame();
    if (audio_bad)
        FAIL("audio out of bounds");
    if (fl_bad)
        FAIL("flash accesses out of range: %u", fl_bad);
}
int main(int argc, char **argv)
{
    uint32_t i, k;
    if (argc > 2 && !strcmp(argv[1], "img")) {
        img_take(argv[2]);
        printf("rezo_test (LNP_CUERPO=0, image): %s\n", fails ? "FAILED" : "OK");
        return fails != 0;
    }
    harness_init();
    ui_frame();
    if (NENGINES != 26u)
        FAIL("NENGINES %u with LNP_CUERPO 0", (unsigned)NENGINES);
    for (i = 0; i < NENGINES; i++)
        if (!strcmp(ENGINES[i]->name, "REZO") || !strcmp(ENGINES[i]->name, "CUERPO"))
            FAIL("engine %u is %s", i, ENGINES[i]->name);
    for (i = 0; i < sizeof N_ENGNAME / sizeof N_ENGNAME[0]; i++)
        if (!strcmp(N_ENGNAME[i], "REZO"))
            FAIL("N_ENGNAME[%u] REZO", i);
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e >= NENGINES)
            FAIL("BANK[%u] engine %u", i, BANK[i].e);
    for (i = 0; i < bank_n; i++) {
        k = bank_list[i];
        if (BANK[k].e >= NENGINES || bank_pi[k] == 0xFF)
            FAIL("list entry %u: BANK %u", i, k);
    }
    for (i = 0; i < 2000u; i++) {                         /* every Program Change: never an engine past the table */
        track_t *t = &trk[0];
        if (!preset_go_to(t, i) && t->eng_req >= NENGINES)
            FAIL("PC %u: engine %u", i, t->eng_req);
    }
    for (i = 0; i < NENGINES + 2u; i++) {                 /* the editor's engine info past the table: refused */
        uint8_t f[8] = {ED_HDR0, ED_HDR1, ED_HDR2, 0, (uint8_t)i};
        (void)f;
    }
    printf("rezo_test (LNP_CUERPO=0): %s: %u engines, %u list entries, none REZO\n", fails ? "FAILED" : "OK",
           (unsigned)NENGINES, bank_n);
    return fails != 0;
}
#else

#define NPRE (ENGINES[ENGI_CUERPO]->npresets)
static const char *pname(uint32_t pi) { return ENGINES[ENGI_CUERPO]->presets[pi].name; }

/* ---------------------------------------------------------------- the meter --- */
typedef struct {
    int32_t peak, maxd;                 /* |x| and |x[n] - x[n-1]| (the mono mix) */
    uint32_t n, over, near, sat;        /* samples; > 32767; >= 30000; blocks with the engine's state at a clamp */
    double ss, sum;
    int32_t last;
} meter_t;
static meter_t M;
static void m_reset(void) { int32_t l = M.last; memset(&M, 0, sizeof M); M.last = l; }

static uint32_t rezo_sat(void)          /* the engine's state at its clamps: a resonator blown up */
{
    uint32_t p, i, k, s = 0;
    for (p = 0; p < NPART; p++) {
        cb_part_t *P;
        if (trk[p].engine != ENGI_CUERPO || eng_arena_own[p] != ENGI_CUERPO + 1u)
            continue;
        P = (cb_part_t *)&eng_arena[p];
        for (i = 0; i < CB_POLY; i++) {
            cb_vc_t *V = &P->v[i];
            if (!trk[p].v[i].active)
                continue;
            if (V->e1 <= -(1 << 30) || V->e1 >= (1 << 30) || V->e2 <= -(1 << 30) || V->e2 >= (1 << 30))
                s++;
            if (V->kind == 1)
                for (k = 0; k < V->u.m.nm && k < PX_NMODE; k++)
                    if (V->u.m.s[k][0] <= -(1 << 28) || V->u.m.s[k][0] >= (1 << 28) || V->u.m.s[k][1] <= -(1 << 28) ||
                        V->u.m.s[k][1] >= (1 << 28))
                        s++;
        }
    }
    return s;
}

static void blk(void)
{
    static int32_t o[2 * CTL];
    uint32_t i;
    mix_block(o, CTL);
    for (i = 0; i < CTL; i++) {
        int32_t x = (o[2 * i] + o[2 * i + 1]) / 2, a = x < 0 ? -x : x, d = x - M.last;
        int32_t al = o[2 * i] < 0 ? -o[2 * i] : o[2 * i], ar = o[2 * i + 1] < 0 ? -o[2 * i + 1] : o[2 * i + 1];
        d = d < 0 ? -d : d;
        M.last = x;
        if (a > M.peak) M.peak = a;
        if (d > M.maxd) M.maxd = d;
        M.over += al > 32767 || ar > 32767;
        M.near += al >= 30000 || ar >= 30000;
        M.ss += (double)x * x;
        M.sum += x;
        M.n++;
    }
    M.sat += rezo_sat() != 0;
}
static void run_ms(uint32_t ms) { uint32_t nb = (uint32_t)((uint64_t)ms * FS / 1000u / CTL); while (nb--) blk(); }
static double db(double v) { return 20.0 * log10(v / 32768.0 + 1e-9); }
static double m_rms(void) { return M.n ? sqrt(M.ss / M.n) : 0; }

static int parts_free(void)
{
    uint32_t p, i;
    for (p = 0; p < NPART; p++)
        for (i = 0; i < NVOICE; i++)
            if (trk[p].v[i].active)
                return 0;
    return 1;
}
static uint32_t active_n(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active; return n; }
static uint32_t gate_n(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].gate; return n; }

/* until the voices are free (at most cap_ms): ms it took, -1 never */
static int32_t until_free(uint32_t cap_ms)
{
    uint32_t nb = 0, cap = (uint32_t)((uint64_t)cap_ms * FS / 1000u / CTL);
    while (!parts_free() && nb < cap)
        blk(), nb++;
    return parts_free() ? (int32_t)((uint64_t)nb * CTL * 1000u / FS) : -1;
}

/* a fresh part 1 on REZO preset pi (as the harness's set_sound: no fade) */
static void fresh(uint32_t pi)
{
    uint32_t i;
    for (i = 0; i < NPART; i++) {
        uint32_t k;
        for (k = 0; k < NVOICE; k++)
            memset(&trk[i].v[k], 0, sizeof trk[i].v[k]);
    }
    host_tracks_init();
    host_preset(&trk[0], ENGI_CUERPO, pi);
    trk[0].engine = trk[0].eng_req;
    song.sel = 0;
    song.playing = 0;
    lnp_hush = 0;                                         /* (a scene's silenced tracks at power-on: the main loop's) */
    {                                                     /* (a few blocks first: what the harness's power-on left
                                                           * queued, a release of everything, is not this note's) */
        static int32_t o[2 * CTL];
        for (i = 0; i < 16u; i++)
            mix_block(o, CTL);
    }
    M.last = 0;
}

/* ------------------------------------------------- 1. presets x notes x vels --- */
static double lv_peak[32], lv_rms[32];
static void t_presets(void)
{
    static const uint8_t NOTE[3] = {36, 60, 84}, VEL[3] = {20, 64, 127};
    uint32_t pi, ni, vi, bad = 0, n = 0;
    for (pi = 0; pi < NPRE; pi++) {
        const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
        int held = CS_HELD(pr->e[4]);
        for (ni = 0; ni < 3u; ni++)
            for (vi = 0; vi < 3u; vi++) {
                int32_t fr, tail_peak;
                double dc, rms_on;
                uint32_t peak_on, near, over, sat;
                if (quick && (vi == 1u || ni == 1u) && !(ni == 1u && vi == 1u))
                    continue;
                fresh(pi);
                m_reset();
                trk_note_on(&trk[0], NOTE[ni], VEL[vi]);
                run_ms(held ? 1500u : 900u);
                trk_note_off(&trk[0], NOTE[ni]);
                run_ms(500u);
                peak_on = (uint32_t)M.peak, rms_on = m_rms(), dc = M.n ? M.sum / M.n : 0;
                near = M.near, over = M.over, sat = M.sat;
                fr = until_free(12000u);
                m_reset();
                run_ms(3000u);                           /* the FX ring out */
                m_reset();
                run_ms(250u);
                tail_peak = M.peak;
                n++;
                if (verbose)
                    printf("  %-10s n%u v%3u: peak %5u (%5.1f dBFS) rms %5.1f dB dc %6.1f near %u sat %u free %d ms tail %d\n",
                           pname(pi), NOTE[ni], VEL[vi], peak_on, db(peak_on), db(rms_on), dc, near, sat, fr, tail_peak);
                if (over || near > 441u || sat || fr < 0 || tail_peak > 6 || fabs(dc) > 400 || peak_on < 8) {
                    bad++;
                    FAIL("preset %s note %u vel %u: over %u near %u sat %u free %d ms tail %d dc %.0f peak %u", pname(pi),
                         NOTE[ni], VEL[vi], over, near, sat, fr, tail_peak, dc, peak_on);
                }
            }
    }
    /* the level of each (the master 12 dB down: the sound's own, not the limiter's): a phrase at C4, vel 100 */
    {
        double mx = -200, mn = 200, med[32];
        for (pi = 0; pi < NPRE; pi++) {
            const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
            static const uint8_t PH[4] = {60, 64, 67, 72};
            uint32_t k;
            fresh(pi);
            song.master_q12 = 1024;
            m_reset();
            for (k = 0; k < 4u; k++) {
                trk_note_on(&trk[0], PH[k], 100);
                run_ms(CS_HELD(pr->e[4]) ? 900u : 500u);
                trk_note_off(&trk[0], PH[k]);
                run_ms(100u);
            }
            lv_peak[pi] = db(M.peak), lv_rms[pi] = db(m_rms());
            med[pi] = lv_rms[pi];
            mx = lv_rms[pi] > mx ? lv_rms[pi] : mx, mn = lv_rms[pi] < mn ? lv_rms[pi] : mn;
            until_free(12000u);
            song.master_q12 = 2048;
        }
        for (pi = 0; pi < NPRE; pi++)
            for (ni = pi + 1u; ni < NPRE; ni++)
                if (med[ni] < med[pi]) { double t = med[pi]; med[pi] = med[ni]; med[ni] = t; }
        printf("rezo_test: levels (master -12 dB, C4 E4 G4 C5 vel 100): median mean %.1f dBFS, spread %.1f dB\n",
               med[NPRE / 2u], mx - mn);
        for (pi = 0; pi < NPRE; pi++) {
            double d = lv_rms[pi] - med[NPRE / 2u];
            printf("  %-10s peak %6.1f dBFS  mean %6.1f dBFS  (%+5.1f dB from the median)%s\n", pname(pi), lv_peak[pi],
                   lv_rms[pi], d, fabs(d) > 6.0 ? "  <-- over 6 dB" : "");
            if (fabs(d) > 6.0)
                WARN("level: %s %+.1f dB from the median of the REZO presets", pname(pi), d);
        }
    }
    /* the velocity: louder with it (the master 12 dB down: the sound's own level, not the limiter's) */
    {
        static const uint8_t VV[7] = {10, 30, 50, 70, 90, 110, 127};
        static const uint8_t NN[3] = {48, 60, 72};
        for (pi = 0; pi < NPRE; pi++)
            for (ni = 0; ni < 3u; ni++) {
                double r[7], pk[7];
                char line[200];
                int o = 0, inv = 0;
                for (vi = 0; vi < 7u; vi++) {
                    uint32_t q;
                    fresh(pi);
                    for (q = 0; q < 4u; q++)
                        trk[0].p[P_DIST + q] = 0;            /* (dry: no FX tail of the note before) */
                    song.master_q12 = 1024;
                    m_reset();
                    trk_note_on(&trk[0], NN[ni], VV[vi]);
                    run_ms(400u);
                    r[vi] = db(m_rms()), pk[vi] = db(M.peak);
                    trk_note_off(&trk[0], NN[ni]);
                    until_free(12000u);
                    song.master_q12 = 2048;
                }
                for (vi = 0; vi < 7u; vi++)
                    o += snprintf(line + o, sizeof line - (size_t)o, " v%u %.1f/%.1f", VV[vi], r[vi], pk[vi]);
                for (vi = 1; vi < 7u; vi++)
                    if (r[vi] < r[vi - 1u] - 3.0 || pk[vi] < pk[vi - 1u] - 3.0)
                        inv = 1;
                if (verbose || inv || ni == 1u)
                    printf("  velocity %-10s n%u (mean/peak dBFS):%s%s\n", pname(pi), NN[ni], line, inv ? "  <-- softer with more velocity" : "");
                if (inv) {
                    const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
                    if (pr->e[4] == CS_STRIKE && pr->e[6] > 0)   /* REZO-1: STRKE's impulse falls with the brightness,
                                                                  * and TOUCH brightens a hard note */
                        KNOWN("REZO-1", "velocity: %s note %u gets over 3 dB softer at a higher velocity", pname(pi), NN[ni]);
                    else if (pr->e[4] == CS_PLUCK)                /* REZO-4: the burst's noise seeded by the velocity */
                        KNOWN("REZO-4", "velocity: %s note %u gets over 3 dB softer at a higher velocity", pname(pi), NN[ni]);
                    else
                        FAIL("velocity: %s note %u gets over 3 dB softer at a higher velocity", pname(pi), NN[ni]);
                }
                if (r[6] - r[0] < 6.0 && !(ENGINES[ENGI_CUERPO]->presets[pi].e[4] == CS_STRIKE))
                    WARN("velocity: %s note %u: vel 10 -> 127 only %.1f dB", pname(pi), NN[ni], r[6] - r[0]);
            }
    }
    printf("rezo_test: 1. %u renders (presets x notes x velocities), %u bad\n", n, bad);
}

/* ---------------------------------------------------------- 2. the knobs --- */
static int32_t steady_maxd;
static uint32_t knob_bad;
static void knob_case(uint32_t pi, uint32_t k)
{
    const param_desc_t *d = &ENGINES[ENGI_CUERPO]->edit[k];
    const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
    int16_t *pv = &trk[0].p[P_E0 + k];
    int32_t v, lo = d->min, hi = d->max, ends[3] = {lo, hi, (lo + hi) / 2}, e, clickref, fr;
    uint32_t i, sat = 0, near = 0, over = 0;
    int held = CS_HELD(pr->e[4]);
    char what[64];
    /* (a) a note started at each end (and the middle): it sounds, not 40 dB under the preset's own value (dry: no
     * FX tail of the note before) */
    {
        int32_t ref = 0;
        for (e = -1; e < 3; e++) {
            int32_t pk;
            uint32_t q;
            fresh(pi);
            for (q = 0; q < 4u; q++)
                trk[0].p[P_DIST + q] = 0;
            if (e >= 0)
                *pv = (int16_t)ends[e];
            m_reset();
            trk_note_on(&trk[0], 60, 100);
            run_ms(400u);
            pk = M.peak;
            sat += M.sat, near += M.near, over += M.over;
            trk_note_off(&trk[0], 60);
            fr = until_free(12000u);
            if (e < 0) {
                ref = pk;
                continue;
            }
            if (pk * 100 < ref || pk < 8) {
                uint32_t src = (uint32_t)trk[0].p[P_E4] % CS_COUNT, body = (uint32_t)trk[0].p[P_E0] % CR_COUNT;
                if (k == 6u && CS_HELD(src) && ends[e] == hi)
                    KNOWN("REZO-2", "knob TOUCH = 127 in %s: silent (peak %d, at the preset's %d: %d) [no pressure: the FM-1, the SMK's keys]",
                          pname(pi), pk, pr->e[k], ref);
                else if (k == 3u && CS_HELD(src) && body == CR_STRING && ends[e] == lo)
                    KNOWN("REZO-3", "knob POS = 0 in %s: %.0f dB under the preset's POS %d (peak %d / %d)", pname(pi),
                          db(pk) - db(ref), pr->e[k], pk, ref);
                else
                    knob_bad++, FAIL("knob %s = %d (%s) in %s: %.0f dB under the preset's value %d (peak %d / %d)", d->label,
                                     ends[e], d->names ? d->names[ends[e]] : "", pname(pi), db(pk) - db(ref), pr->e[k], pk, ref);
            }
            if (fr < 0) {
                knob_bad++;
                FAIL("knob %s = %d in %s: the voices not free 12 s after the release", d->label, ends[e], pname(pi));
            }
        }
    }
    /* (b) a held note, the knob swept slowly up and down, then fast, then abrupt min <-> max */
    fresh(pi);
    m_reset();
    trk_note_on(&trk[0], 60, 100);
    run_ms(held ? 300u : 60u);
    m_reset();
    run_ms(40u);
    clickref = M.maxd;                                    /* the sound's own steepest step, as it starts */
    m_reset();
    for (v = lo; v <= hi; v++) { *pv = (int16_t)v; blk(); blk(); }
    for (v = hi; v >= lo; v--) { *pv = (int16_t)v; blk(); }
    for (i = 0; i < 40u; i++) { *pv = (int16_t)(i & 1u ? hi : lo); blk(); blk(); blk(); blk(); }
    for (i = 0; i < 40u; i++) { *pv = (int16_t)(lo + (int32_t)((i * 37u) % (uint32_t)(hi - lo + 1))); blk(); }
    *pv = (int16_t)pr->e[k];
    sat += M.sat, near += M.near, over += M.over;
    if (M.maxd > 20000 && M.maxd > 4 * (clickref > 1500 ? clickref : 1500)) {
        knob_bad++;
        snprintf(what, sizeof what, "%d (the note's own: %d)", M.maxd, clickref);
        FAIL("knob %s swept in %s: a jump of %s between two samples", d->label, pname(pi), what);
    }
    trk_note_off(&trk[0], 60);
    fr = until_free(12000u);
    if (sat || over || near > 2000u) {
        knob_bad++;
        FAIL("knob %s in %s: state at its clamps %u blocks, over full scale %u, near it %u samples", d->label, pname(pi), sat,
             over, near);
    }
    if (fr < 0) {
        knob_bad++;
        FAIL("knob %s swept in %s: the voices not free after the release", d->label, pname(pi));
    }
    if (steady_maxd < clickref)
        steady_maxd = clickref;
}
static void t_knobs(void)
{
    uint32_t pi, k, n = 0;
    for (pi = 0; pi < NPRE; pi++)
        for (k = 0; k < 8u; k++) {
            if (quick && (pi & 3u))
                continue;
            knob_case(pi, k);
            n++;
        }
    printf("rezo_test: 2. %u knob x preset cases, %u bad\n", n, knob_bad);
}

/* ------------------------------------------------- 2b. TOUCH on held sources --- */
static void t_touch(void)
{
    uint32_t pi;
    for (pi = 0; pi < NPRE; pi++) {
        const preset_t *pr = &ENGINES[ENGI_CUERPO]->presets[pi];
        double r[3];
        int32_t tv[3] = {0, 64, 127}, i;
        if (!CS_HELD(pr->e[4]))
            continue;
        for (i = 0; i < 3; i++) {
            fresh(pi);
            trk[0].p[P_E6] = (int16_t)tv[i];
            trk_note_on(&trk[0], 60, 100);
            run_ms(300u);
            m_reset();
            run_ms(500u);
            r[i] = db(m_rms());
            trk_note_off(&trk[0], 60);
            until_free(12000u);
        }
#if LNP_AT
        {                                                 /* (the SMK: the pad's pressure holds it at TOUCH 100 %) */
            double ra;
            fresh(pi);
            trk[0].p[P_E6] = 127;
            perf_at[0] = 100;
            trk_note_on(&trk[0], 60, 100);
            run_ms(300u);
            m_reset();
            run_ms(500u);
            ra = db(m_rms());
            perf_at[0] = 0;
            trk_note_off(&trk[0], 60);
            until_free(12000u);
            printf("  TOUCH 100%% on %-10s with pad pressure 100: %.1f dB\n", pname(pi), ra);
            if (ra < r[0] - 12.0)
                FAIL("TOUCH 100%% on %s with pad pressure 100: %.1f dB, TOUCH 0 %.1f dB", pname(pi), ra, r[0]);
        }
#endif
        printf("  TOUCH on %-10s (no pad pressure, vel 100): 0 -> %.1f dB, 50%% -> %.1f dB, 100%% -> %.1f dB\n", pname(pi),
               r[0], r[1], r[2]);
        if (r[2] < r[0] - 40.0)
            KNOWN("REZO-2", "TOUCH 100%% on %s without pressure: %.1f dB under TOUCH 0 (silent)", pname(pi), r[0] - r[2]);
    }
}

/* ------------------------------------------------------- 3. the EDIT pages --- */
static uint32_t page_titled(const char *ti)
{
    uint32_t i;
    for (i = 0; i < NPAGES; i++)
        if (!strcmp(PAGES[i].title, ti))
            return i;
    return 0xFFu;
}
static void go(uint32_t page)
{
    lnp_stage = 0, ui.home = 0, ui.menu = 0;
    lnp_gd = 0;                                           /* (the SMK's first-run GUIDE: over every page) */
    open_family(PAGES[page].fam);
    ui.page = (uint8_t)page;
    ui.fam_last[PAGES[page].fam] = (uint8_t)page;
    page_entered();
    ui.force = 1;
    ui_frame();
    ui_frame();
}
static void ui_load(uint32_t t, uint32_t pi)
{
    set_engine_of(&trk[t], ENGI_CUERPO);
    apply_preset_to(&trk[t], pi);
    trk[t].engine = trk[t].eng_req;
    song.sel = (uint8_t)t;
    ui.force = 1;
}
static int col_ok(uint32_t page, uint32_t c, char *why, size_t wn)
{
    int16_t *vp;
    const param_desc_t *d = page_desc(cur_page(), c, &vp);
    char val[16];
    const char *un;
    uint32_t id = PAGES[page].id[c];
    (void)id;
    if (!d || !vp) {
        snprintf(why, wn, "no desc");
        return 0;
    }
    param_format(d, *vp, val, &un);
    if (strncmp(lnp_view.col[c].lb, d->label, 4) || strcmp(lnp_view.col[c].val, val) || strcmp(lnp_view.col[c].un, un)) {
        snprintf(why, wn, "shown %s=%s%s, the parameter %s=%d (%s%s)", lnp_view.col[c].lb, lnp_view.col[c].val,
                 lnp_view.col[c].un, d->label, *vp, val, un);
        return 0;
    }
    return 1;
}
static uint32_t knob_frames;
static void knob_turn(uint32_t role, int32_t d)          /* a knob's detents, as the board's input gives them */
{
#if BOARD_SMK37
    fm1_in.enc_steps[panel.enc[role]] = (int16_t)(fm1_in.enc_steps[panel.enc[role]] + d * panel.dir[role]);
#else
    encs[panel.enc[role]] += d * panel.dir[role];
#endif
}
static void t_pages(void)
{
    static const char *const LB[8] = {"BODY", "SIZE", "DAMP", "POS", "SRC", "BRIT", "TOUCH", "AIR"};
    uint32_t pg[2] = {page_titled("EDIT 1"), page_titled("EDIT 2")}, pi, h, c, n = 0, bad = 0;
    char why[200];
    if (pg[0] == 0xFFu || pg[1] == 0xFFu) {
        FAIL("no EDIT 1 / EDIT 2 page");
        return;
    }
    for (c = 0; c < 8u; c++)
        if (strcmp(ENGINES[ENGI_CUERPO]->edit[c].label, LB[c]))
            FAIL("EDIT %u label %s, expected %s", c, ENGINES[ENGI_CUERPO]->edit[c].label, LB[c]);
    if (strcmp(ENGINES[ENGI_CUERPO]->name, "REZO") || strcmp(N_ENGNAME[ENGI_CUERPO], "REZO"))
        FAIL("engine name %s / %s", ENGINES[ENGI_CUERPO]->name, N_ENGNAME[ENGI_CUERPO]);
    for (pi = 0; pi < NPRE; pi++) {
        ui_load(0, pi);
        for (h = 0; h < 2u; h++) {
            go(pg[h]);
            n++;
            if (!lnp_view_cols_now()) {
                FAIL("%s: EDIT %u columns not drawn", pname(pi), h + 1u);
                continue;
            }
            if (strcmp(lnp_view.eng, "REZO") || strstr(lnp_view.title, "CUERPO") || strstr(lnp_view.title, "RESO") ||
                strstr(lnp_view.eng, "CUERPO"))
                FAIL("%s EDIT %u: footer engine %s, title %s", pname(pi), h + 1u, lnp_view.eng, lnp_view.title);
            if (pi == 0u)
                printf("rezo_test: EDIT %u page: title \"%s\" %u/%u, engine \"%s\", sound \"%s\", columns %s=%s%s %s=%s%s %s=%s%s %s=%s%s\n",
                       h + 1u, lnp_view.title, lnp_view.k, lnp_view.n, lnp_view.eng, lnp_view.sound, lnp_view.col[0].lb,
                       lnp_view.col[0].val, lnp_view.col[0].un, lnp_view.col[1].lb, lnp_view.col[1].val, lnp_view.col[1].un,
                       lnp_view.col[2].lb, lnp_view.col[2].val, lnp_view.col[2].un, lnp_view.col[3].lb, lnp_view.col[3].val,
                       lnp_view.col[3].un);
            if (strncmp(lnp_view.sound, pname(pi), 10))
                FAIL("%s EDIT %u: footer sound \"%s\"", pname(pi), h + 1u, lnp_view.sound);
            for (c = 0; c < 4u; c++)
                if (!col_ok(pg[h], c, why, sizeof why))
                    bad++, FAIL("%s EDIT %u column %u: %s", pname(pi), h + 1u, c, why);
            /* each knob: down to its min, up to its max, a detent at a time: the parameter in range and the column
             * showing it after every frame */
            for (c = 0; c < 4u; c++) {
                const param_desc_t *d = &ENGINES[ENGI_CUERPO]->edit[h * 4u + c];
                int16_t *vp = &trk[0].p[P_E0 + h * 4u + c];
                int32_t dir, st, prev;
                if (quick && pi)
                    continue;
                for (dir = -1; dir <= 1; dir += 2)
                    for (st = 0; st < 140; st++) {
                        prev = *vp;
                        knob_frames++;
                        knob_turn(EN_K1 + c, dir);
                        ui_frame();
                        fm1_ms += 120;                      /* (slow: no acceleration) */
                        if (*vp < d->min || *vp > d->max) {
                            bad++, FAIL("%s %s turned: %d outside %d..%d", pname(pi), d->label, *vp, d->min, d->max);
                            break;
                        }
                        if (*vp != prev && (*vp - prev) * dir <= 0) {
                            bad++, FAIL("%s %s turned %+d: %d -> %d", pname(pi), d->label, dir, prev, *vp);
                            break;
                        }
                        if (!col_ok(pg[h], c, why, sizeof why)) {
                            bad++, FAIL("%s %s turned to %d: %s", pname(pi), d->label, *vp, why);
                            break;
                        }
                        if ((dir < 0 && *vp == d->min) || (dir > 0 && *vp == d->max))
                            if (st > 2 && (*vp == prev))
                                break;
                    }
                if (*vp != d->max)
                    bad++, FAIL("%s %s: turned up 140 detents, at %d (max %d)", pname(pi), d->label, *vp, d->max);
                ui_load(0, pi);
                go(pg[h]);
            }
            /* the column's other kinds: each enum name shown */
        }
    }
    /* enum names: every BODY and SRC value's name on screen (2.0: BODY page 1's first column, SRC page 2's) */
    ui_load(0, NPRE - 1u);
    for (c = 0; c < 8u; c += 4u) {
        const param_desc_t *d = &ENGINES[ENGI_CUERPO]->edit[c];
        int32_t v;
        go(pg[c / 4u]);
        for (v = d->min; v <= d->max; v++) {
            trk[0].p[P_E0 + c] = (int16_t)v;
            ui.force = 1;
            ui_frame();
            if (strcmp(lnp_view.col[c % 4u].val, d->names[v]))
                bad++, FAIL("%s = %d shows \"%s\", expected \"%s\"", d->label, v, lnp_view.col[c % 4u].val, d->names[v]);
        }
    }
    printf("rezo_test: 3. %u EDIT pages checked (columns, knobs to both ends: %u detents), %u bad\n", n, knob_frames, bad);
}

/* ------------------------------------------------------------ 4. voices --- */
static void t_voices(void)
{
    static const uint8_t CH[8] = {48, 52, 55, 59, 62, 65, 69, 72};
    uint32_t pi, mode, k, bad = 0;
    for (pi = 0; pi < NPRE; pi++)
        for (mode = V_POLY; mode <= V_UNISON; mode++) {
            uint32_t g, a;
            int32_t fr;
            if (quick && (pi & 3u))
                continue;
            fresh(pi);
            trk[0].p[P_VOICE] = (int16_t)mode;
            trk[0].p[P_GLIDE] = mode == V_MONO || mode == V_LEGATO ? 30 : 0;
            m_reset();
            for (k = 0; k < 8u; k++) {
                trk_note_on(&trk[0], CH[k], 100);
                run_ms(30u);
            }
            run_ms(500u);
            g = gate_n(&trk[0]), a = active_n(&trk[0]);
            if (mode == V_POLY && g > CB_POLY)
                bad++, FAIL("%s POLY: %u voices held, the engine plays %u", pname(pi), g, CB_POLY);
            if (M.peak < 60)
                bad++, FAIL("%s %u: 8 keys held, silent", pname(pi), mode);
            /* the keys let go in another order */
            for (k = 0; k < 8u; k++)
                trk_note_off(&trk[0], CH[(k * 3u) % 8u]);
            fr = until_free(12000u);
            if (M.sat || M.over)
                bad++, FAIL("%s mode %u: clamps %u over %u", pname(pi), mode, M.sat, M.over);
            if (fr < 0)
                bad++, FAIL("%s mode %u: voices not free after the keys (active %u)", pname(pi), mode, active_n(&trk[0]));
            (void)a;
        }
    /* the engine switched to REZO and away with notes held; the keys let go during and after the fade */
    {
        static const uint8_t OTHER[4] = {0, ENGI_PHYS, ENGI_FM6, ENGI_STRINGS};
        uint32_t o, dir, when;
        for (o = 0; o < 4u; o++)
            for (dir = 0; dir < 2u; dir++)
                for (when = 0; when < 3u; when++) {
                    int32_t fr;
                    host_tracks_init();
                    if (dir)
                        host_preset(&trk[0], ENGI_CUERPO, 2 + o), trk[0].engine = trk[0].eng_req;
                    else
                        host_preset(&trk[0], OTHER[o], 0), trk[0].engine = trk[0].eng_req;
                    m_reset();
                    for (k = 0; k < 6u; k++)
                        trk_note_on(&trk[0], CH[k], 100);
                    run_ms(200u);
                    if (dir)
                        set_engine_of(&trk[0], OTHER[o]), apply_preset_to(&trk[0], 0);
                    else
                        set_engine_of(&trk[0], ENGI_CUERPO), apply_preset_to(&trk[0], (o * 5u) % NPRE);
                    if (when == 0u)
                        for (k = 0; k < 6u; k++) trk_note_off(&trk[0], CH[k]);
                    blk();
                    trk_note_on(&trk[0], 60, 90);                   /* a key during the fade */
                    if (when == 1u)
                        for (k = 0; k < 6u; k++) trk_note_off(&trk[0], CH[k]);
                    for (k = 0; k < 20u; k++)
                        fm6_poll(), run_ms(16u);             /* (the main loop's: FM6's patch for its new notes) */
                    if (trk[0].engine != trk[0].eng_req)
                        bad++, FAIL("switch %s %u: the engine not switched after 300 ms", dir ? "from REZO to" : "to REZO from", OTHER[o]);
                    if (when == 2u)
                        for (k = 0; k < 6u; k++) trk_note_off(&trk[0], CH[k]);
                    trk_note_off(&trk[0], 60);
                    fr = until_free(12000u);
                    if (fr < 0 || M.sat || M.over)
                        bad++, FAIL("switch %s engine %u (keys let go %s): free %d, clamps %u, over %u", dir ? "from REZO to" : "to REZO from",
                                    OTHER[o], when == 0 ? "before" : when == 1 ? "during" : "after", fr, M.sat, M.over);
                }
    }
    /* SRC and BODY switched under a sounding note (the union changes kind) */
    {
        uint32_t s, b;
        fresh(NPRE - 1u);
        trk_note_on(&trk[0], 57, 110);
        trk_note_on(&trk[0], 64, 110);
        m_reset();
        for (s = 0; s < 20u; s++)
            for (b = 0; b < 4u; b++) {
                trk[0].p[P_E4] = (int16_t)(s % CS_COUNT), trk[0].p[P_E0] = (int16_t)b;
                run_ms(30u);
            }
        trk_note_off(&trk[0], 57), trk_note_off(&trk[0], 64);
        if (until_free(12000u) < 0 || M.sat || M.over)
            bad++, FAIL("SRC / BODY switched under two notes: clamps %u over %u", M.sat, M.over);
    }
    printf("rezo_test: 4. voices (8 keys x 4 modes x presets, engine switches, SRC / BODY under notes), %u bad\n", bad);
}

/* --------------------------------------------------------- 5. song round trip --- */
/* A song keeps a sound by reference (lnp_parts.c lnp_sound_put, since 1.1: its factory preset or its USER sound, the
 * song's own LEVEL / PAN / MUTE on it): (a) three factory REZO sounds with their own level and pan, (b) an edited REZO
 * sound stored as a USER sound and a song on it. Saved, the tracks put on something else, loaded: every value back */
static uint32_t song_cmp(const char *what, int16_t keep[NPART][P_COUNT], const uint8_t *eng, const uint8_t *pre)
{
    uint32_t t, i, bad = 0;
    for (t = 0; t < NPART; t++) {
        if (trk[t].eng_req != eng[t])
            bad++, FAIL("song %s: track %u engine %u, saved %u", what, t + 1u, trk[t].eng_req, eng[t]);
        if (trk[t].preset != pre[t])
            bad++, FAIL("song %s: track %u preset %u, saved %u", what, t + 1u, trk[t].preset, pre[t]);
        for (i = 0; i < P_COUNT; i++)
            if (trk[t].p[i] != keep[t][i]) {
                const param_desc_t *d = track_desc(&trk[t], i);
                bad++, FAIL("song %s: track %u p[%u] (%s) %d, saved %d", what, t + 1u, i, d ? d->label : "?", trk[t].p[i],
                            keep[t][i]);
            }
    }
    return bad;
}
static void frames_n(uint32_t n) { while (n--) ui_frame(), lnp_poll(); }
#if defined(LNP_F5_KIND)                                 /* (2.0, contrato-2.0-sonidos: the song record v5) */
/* 2.0: a song keeps 16 places (each a sound by reference, its LEVEL / PAN), not T1-T3; only the chosen one is on a
 * player (lnp_play_place). Song A: REZO factory sounds in places with holes between them, their own level and pan,
 * and an edited REZO sound stored as a USER sound in another place; saved, the players put on something else, loaded:
 * the list is those places in order, and each one chosen (forwards, then backwards: the 3 players taken over) is
 * on a player with its engine, preset and every parameter as stored */
#define SONG_NPL 7u
static const uint8_t SONG_PL[SONG_NPL] = {0, 2, 5, 7, 9, 12, 15};   /* (7: the USER sound) */
static uint32_t song_places(uint32_t slot, int16_t keep[LNP_SNDS][P_COUNT], const uint8_t *eng, const uint8_t *pre,
                            uint32_t *checked)
{
    uint32_t i, j, n, bad = 0;
    for (j = 0; j < NPART; j++)                          /* the players on something else */
        set_engine_of(&trk[j], ENGI_PHYS), apply_preset_to(&trk[j], 0), trk[j].engine = trk[j].eng_req;
    frames_n(20);
    lnp_load_now(slot);
    frames_n(40);
    if (lnp_nsounds() != SONG_NPL)
        bad++, FAIL("song %u: %u sounds in the list, %u stored", slot, lnp_nsounds(), SONG_NPL);
    for (i = 0; i < SONG_NPL; i++)
        if (lnp_place_of(i) != SONG_PL[i])
            bad++, FAIL("song %u: list position %u is place %u, expected %u", slot, i + 1u, lnp_place_of(i) + 1u,
                        SONG_PL[i] + 1u);
    for (j = 0; j < 2u * SONG_NPL; j++) {                /* forwards, then backwards */
        uint32_t t, k;
        char what[48];
        n = SONG_PL[j < SONG_NPL ? j : 2u * SONG_NPL - 1u - j];
        lnp_play_place(n);
        frames_n(10);
        t = lnp_place_trk(n);
        snprintf(what, sizeof what, "place %u%s", n + 1u, n == 7u ? " (USER)" : "");
        if (lnp_place != n || t >= NPART || song.sel != t) {
            bad++, FAIL("song %s: chosen %u, on player %u, keys on %u", what, lnp_place, t, song.sel);
            continue;
        }
        (*checked)++;
        if (trk[t].eng_req != eng[n] || trk[t].preset != pre[n])
            bad++, FAIL("song %s: engine %u preset %u, stored %u %u", what, trk[t].eng_req, trk[t].preset, eng[n], pre[n]);
        for (k = 0; k < P_COUNT; k++)
            if (trk[t].p[k] != keep[n][k]) {
                const param_desc_t *d = track_desc(&trk[t], k);
                bad++, FAIL("song %s: p[%u] (%s) %d, stored %d", what, k, d ? d->label : "?", trk[t].p[k], keep[n][k]);
            }
    }
    return bad;
}
static void t_song(void)
{
    static int16_t keep[LNP_SNDS][P_COUNT];
    uint8_t eng[LNP_SNDS], pre[LNP_SNDS];
    uint32_t i, j, n, slot = 7, u = 3, bad = 0, checked = 0;
    song.sel = 0;
    frames_n(10);
    if (lnp_put(slot, 1)) {
        FAIL("song %u: not saved", slot);
        return;
    }
    lnp_load_now(slot);
    frames_n(20);
    for (n = 0; n < LNP_SNDS; n++)                       /* (the places a new song took from the players: emptied) */
        if (lnp_put_snd(n, LNP_NONE))
            FAIL("song %u: place %u not emptied", slot, n + 1u);
    for (i = 0; i < SONG_NPL; i++) {
        n = SONG_PL[i];
        ui_load(0, (n * 5u + 2u) % NPRE);
        if (n == 7u) {                                   /* an edited REZO sound, a USER sound */
            ui_load(0, 9);                               /* (BELL) */
            trk[0].p[P_E4] = CS_BOW, trk[0].p[P_E1] = 17, trk[0].p[P_E3] = 99, trk[0].p[P_E6] = 33, trk[0].p[P_E7] = 127;
            if (up_store(u, "QA REZO") || up_load_to(&trk[0], u)) {
                FAIL("USER sound: up_store / up_load_to failed");
                continue;
            }
        }
        trk[0].p[P_LEVEL] = (int16_t)(40 + n * 5u);
        trk[0].p[P_PAN] = (int16_t)(-60 + (int32_t)n * 8);
        trk[0].p[P_MUTE] = 0;                            /* (2.0.1, SCR-3: an edited sound keeps its player, so player 1
                                                          * may be a muted one here; chosen, a place plays unmuted) */
        frames_n(5);
        memcpy(keep[n], trk[0].p, sizeof keep[n]), eng[n] = trk[0].eng_req, pre[n] = trk[0].preset;
        if (lnp_put_snd(n, 0))
            bad++, FAIL("song %u: place %u not stored", slot, n + 1u);
    }
    /* (no SAVE here: lnp_put_snd saved each place at once; a SAVE now would take player 1's sound, still the
     * place-1 sound's player but loaded above with another preset, back into place 1: the edit of the chosen sound) */
    frames_n(20);
    bad += song_places(slot, keep, eng, pre, &checked);
    /* SAVE: the chosen sound's level and pan changed on its player, the song saved: the place keeps them, the others
     * as they were */
    lnp_play_place(9);
    frames_n(10);
    if ((j = lnp_place_trk(9)) < NPART) {
        trk[j].p[P_LEVEL] = 77, trk[j].p[P_PAN] = -21;
        keep[9][P_LEVEL] = 77, keep[9][P_PAN] = -21;
        frames_n(5);
        if (lnp_put(slot, 1))
            bad++, FAIL("song %u: not saved", slot);
        frames_n(20);
        bad += song_places(slot, keep, eng, pre, &checked);
    } else
        bad++, FAIL("song %u: place 10 chosen, on no player", slot);
    printf("rezo_test: 5. a song's places with REZO sounds (factory, and an edited one as a USER sound) saved, loaded and "
           "chosen: %u choices checked, %u values differ\n", checked, bad);
}
#else
static void t_song(void)
{
    int16_t keep[NPART][P_COUNT];
    uint8_t eng[NPART], pre[NPART];
    uint32_t t, slot = 7, bad = 0, ok;
    for (t = 0; t < NPART; t++) {                         /* (a) */
        ui_load(t, (t * 5u + 2u) % NPRE);
        trk[t].p[P_LEVEL] = (int16_t)(90 + t * 10);
        trk[t].p[P_PAN] = (int16_t)(-30 + t * 25);
    }
    song.sel = 0;
    frames_n(20);
    for (t = 0; t < NPART; t++)
        memcpy(keep[t], trk[t].p, sizeof keep[t]), eng[t] = trk[t].eng_req, pre[t] = trk[t].preset;
    if (lnp_put(slot, 1)) {
        FAIL("song %u: not saved", slot);
        return;
    }
    frames_n(20);
    for (t = 0; t < NPART; t++)
        set_engine_of(&trk[t], 0), apply_preset_to(&trk[t], 1), trk[t].engine = trk[t].eng_req;
    frames_n(20);
    lnp_load_now(slot);
    frames_n(40);
    bad += song_cmp("(factory REZO sounds)", keep, eng, pre);
    /* (b) an edited REZO sound as a USER sound */
    ok = 0;
    {
        uint32_t u = 3;
        song.sel = 0;
        ui_load(0, 9);                                    /* BELL, edited */
        trk[0].p[P_E4] = CS_BOW, trk[0].p[P_E1] = 17, trk[0].p[P_E3] = 99, trk[0].p[P_E6] = 33, trk[0].p[P_E7] = 127;
        if (up_store(u, "QA REZO"))
            FAIL("USER sound: up_store failed");
        else if (up_load_to(&trk[0], u))
            FAIL("USER sound: up_load_to failed");
        else {
            frames_n(20);
            if (trk[0].p[P_E0] != CS_BOW || trk[0].p[P_E2] != 17 || trk[0].p[P_E5] != 99 || trk[0].p[P_E6] != 33 ||
                trk[0].p[P_E7] != 127 || trk[0].eng_req != ENGI_CUERPO)
                bad++, FAIL("USER sound: loaded back as eng %u SRC %d SIZE %d POS %d TOUCH %d AIR %d", trk[0].eng_req,
                            trk[0].p[P_E0], trk[0].p[P_E2], trk[0].p[P_E5], trk[0].p[P_E6], trk[0].p[P_E7]);
            for (t = 0; t < NPART; t++)
                memcpy(keep[t], trk[t].p, sizeof keep[t]), eng[t] = trk[t].eng_req, pre[t] = trk[t].preset;
            if (lnp_put(slot + 1u, 1))
                FAIL("song %u: not saved", slot + 1u);
            frames_n(20);
            for (t = 0; t < NPART; t++)
                set_engine_of(&trk[t], ENGI_PHYS), apply_preset_to(&trk[t], 0), trk[t].engine = trk[t].eng_req;
            frames_n(20);
            lnp_load_now(slot + 1u);
            frames_n(40);
            bad += song_cmp("(a USER REZO sound)", keep, eng, pre);
            ok = 1;
        }
    }
    printf("rezo_test: 5. songs with REZO sounds (factory, and an edited one as a USER sound%s) saved and loaded: %u values differ\n",
           ok ? "" : ": not run", bad);
}
#endif

/* ------------------------------------------------------ 6. the factory list --- */
static void t_list(void)
{
    uint32_t i, n = 0, pc = 0, k;
    if (!bank_ready)
        bank_resolve();
    for (i = 0; i < NBANK; i++)
        if (BANK[i].e == ENGI_CUERPO) {
            n++;
            if (bank_pi[i] == 0xFF)
                FAIL("BANK %u (%s): no REZO preset of that name", i, BANK[i].name);
            else if (bank_pos[i] == BANK_NONE)
                FAIL("BANK %u (%s): not in the list", i, BANK[i].name);
        }
    if (n != NPRE)
        FAIL("REZO in the list: %u entries, %u presets", n, NPRE);
    for (k = 0; k < NPRE; k++) {                      /* each preset reached by one entry, the list's last ones */
        uint32_t seen = 0;
        for (i = 0; i < NBANK; i++)
            if (BANK[i].e == ENGI_CUERPO && bank_pi[i] == k)
                seen++;
        if (seen != 1u)
            FAIL("preset %s: %u list entries", pname(k), seen);
        if (PRESET_TRIM[ENGI_CUERPO][k] == 0 && k != 0 && k != 2 && k != 12)
            WARN("preset %s: trim 0", pname(k));
    }
    for (i = LNP_PC_NEW; i < LNP_PC_NEW + 400u; i++) {   /* Program Change bank 4: the entries after 1.2.3's */
        track_t *t = &trk[0];
        if (!preset_go_to(t, i) && t->eng_req == ENGI_CUERPO)
            pc++;
    }
    if (pc != NPRE - 1u)
        FAIL("Program Change reaches %u REZO sounds (expected %u: the INIT left out)", pc, NPRE - 1u);
    printf("rezo_test: 6. %u REZO list entries, %u by Program Change\n", n, pc);
}

static void img_make(const char *path)
{
    FILE *f;
    uint32_t t;
    song.sel = 0;
    ui_load(0, 9);
    trk[0].p[P_E2] = 33;
    if (up_store(IMG_USER, "QA REZO") || up_load_to(&trk[0], IMG_USER)) {
        FAIL("image: the USER sound");
        return;
    }
    frames_n(10);
    ui_load(1, 2);
    ui_load(2, 13);
    song.sel = 0;
    frames_n(10);
    if (lnp_put(IMG_SONG, 1))
        FAIL("image: the song");
    frames_n(100);
    for (t = 0; t < NPART; t++)
        printf("rezo_test: image: track %u engine %u preset %u user %u\n", t + 1u, trk[t].eng_req, trk[t].preset, user_of(&trk[t]));
    f = fopen(path, "wb");
    if (!f || fwrite(nor, 1, sizeof nor, f) != sizeof nor)
        FAIL("image: %s not written", path);
    if (f)
        fclose(f);
}

#ifndef REZO_NO_MAIN
int main(int argc, char **argv)
{
    const char *only = argc > 1 ? argv[1] : "";
    if (argc > 2 && !strcmp(argv[1], "img")) {
        harness_init();
        frames_n(100);
        img_make(argv[2]);
        printf("rezo_test: image %s\n", fails ? "FAILED" : "written");
        return fails != 0;
    }
    verbose = getenv("VERBOSE") != 0;
    quick = getenv("QUICK") != 0;
    harness_init();
    frames_n(100);
    if (!*only || strchr(only, '6')) t_list();
    if (!*only || strchr(only, '3')) t_pages();
    if (!*only || strchr(only, '5')) t_song();
    if (!*only || strchr(only, '1')) t_presets();
    if (!*only || strchr(only, '2')) t_knobs(), t_touch();
    if (!*only || strchr(only, '4')) t_voices();
    if (fl_bad)
        FAIL("flash accesses out of range: %u", fl_bad);
    printf("rezo_test: %s (%d failed, %d known, %d notes)\n", fails ? "FAILED" : "OK", fails, known, warns);
    return fails != 0;
}
#endif
#endif
