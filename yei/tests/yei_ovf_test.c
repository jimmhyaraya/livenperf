/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* Yei Edition 0.6 (after LIVEnPERF's tests/lnp_ovf24_test.c, whose J-B3 case turned a sum's sign: a click): no sum or
 * product past 32 bits anywhere in the render, engines and effects. Every factory preset of the eleven synths, loaded as
 * the panel loads it, LEVEL and VOLUME at the top, chords of 8 notes at velocity 127, in NCF settings: every send full,
 * PAN hard left / right, SPREAD, UNISON, DRIVE, the eight INSERTs, REV TYPE's seven and DLY TYPE's four (also turned while
 * they sound), the rotary at eight phases of its rotors, slow and fast, the mod wheel, SPEAKER EQ, the FX layer's THROWs and
 * sweeps. Built with -fsanitize=signed-integer-overflow (no -fwrapv, recovering: every place is reported once a preset);
 * prints each place in the sources that overflowed, its first case and on how many presets. JOBS=n: processes; STEP=n: every
 * n-th preset; ONLY=n: list n's (0 J-106 .. 10 J-OBX); FUZZ=n: n settings more with every knob of the synth at random
 *   cc -O1 -w -fsanitize=signed-integer-overflow,integer-divide-by-zero -Ibuild/gen -Ifirmware/src -Itests
 *      -o build/host/yei_ovf_test tests/yei_ovf_test.c -lm   (build/gen as tests/yei_render.sh makes it) */
#define UI_TEST_NO_MAIN 1
#define JR_HOST 1
#define YEI_STORE_RAM 1
#include "ui_test.c"
#include "yei_files.h"
#include <sys/mman.h>
#include <sys/wait.h>

#define NCF 22u
static void blk1(int32_t *o)
{
    static uint32_t nb, tot;
    mix_block(o, CTL);
    host_ticks += CTL * 1000000u / FS;
    tot += CTL;
    fm1_ms = 100000u + (uint32_t)((uint64_t)tot * 1000u / FS);
    if (nb++ % 20u == 0u)
        jr_glide_run();
}
static void rev_type(uint32_t r) { song.g[G_RTYPE] = JR_RTG[r % JR_NRT], song.g[G_RSIZE] = JR_RSZ[r % JR_NRT], song.g[G_RDAMP] = JR_RDP[r % JR_NRT]; }

static uint32_t fuzz;
/* every value of the sound but its level, sends and sequencers: a third of the common ones and all of the engine's, at
 * their ends or anywhere between */
static void any(track_t *t, uint32_t x)
{
    uint32_t id;
    for (id = P_DEC; id < P_COUNT; id++) {
        const param_desc_t *d = param_desc_of(t->eng_req, id);
        x ^= x << 13, x ^= x >> 17, x ^= x << 5;
        if ((id >= P_AMODE && id <= P_AORDER) || (id >= P_ROOT && id <= P_SGATE) || id == P_DLY || id == P_REV || id == P_MUTE ||
            id == P_ITYPE || id == P_CHRD || !d || d->max <= d->min || (id < P_E0 && x % 3u))
            continue;
        t->p[id] = (int16_t)(x / 8u % 3u == 0u ? d->max : x / 8u % 3u == 1u ? d->min : d->min + (int32_t)(x / 64u % (uint32_t)(d->max - d->min + 1)));
    }
}

static void one(uint32_t idx, uint32_t cf)
{
    static const uint8_t N[8] = {36, 43, 48, 52, 55, 60, 64, 72};
    static int32_t o[2 * CTL];
    track_t *t = TSEL;
    int16_t *p = t->p;
    uint32_t b, i, w = (uint32_t)(t - trk) % NPART, in = cf >= 6u && cf < 14u ? cf - 5u : 0u;
    if (!jr_load_q(idx, 1))
        return;
    for (b = 0; b < 12u; b++)
        blk1(o);
    song.master_q12 = MASTER_FULL;
    fx_lowcut = cf == 14u ? 1 : cf == 15u ? 2 : 0;
    rev_type(cf);
    song.g[G_JDTYPE] = (int16_t)(cf & 3u), song.g[G_JDTIME] = (int16_t)(cf % 3u ? 0 : 60);
    p[P_LEVEL] = 127;
    if (cf) {                                               /* (0: the preset's own, LEVEL up) */
        p[P_DLY] = p[P_REV] = 127;
        p[P_CHOR] = t->eng_req == ENGI_JUNO ? (int16_t)(cf & 3u) : 127;
        p[P_PAN] = (int16_t)(cf & 1u ? -64 : 63);
        p[P_SPRD] = (int16_t)(cf & 2u ? 127 : cf & 4u ? 60 : 0);
        p[P_DIST] = (int16_t)(cf == 2u || cf == 12u || cf >= 18u ? 127 : cf == 3u || cf == 9u ? 40 : 0);
        if (cf >= NCF)
            any(t, idx * 7919u + cf * 104729u + 12345u);
        p[P_SUS] = 127;
        p[P_ITYPE] = (int16_t)(cf < NCF ? in : cf % IT_N);
        p[P_IA] = 100, p[P_IB] = 110, p[P_IC] = 127, p[P_IMIX] = 127;   /* (DRIVE TONE LEVEL / RATE DEPTH FDBK) */
        if (cf == 4u || cf == 5u)
            p[P_VOICE] = V_UNISON, p[P_DETUNE] = (int16_t)(cf == 4u ? 0 : 127);
        t->mw = (uint8_t)(cf & 1u ? 127 : 0);
        if (t->eng_req == ENGI_WHEEL || t->eng_req == ENGI_TONE) {   /* the rotary: at once, its rotors an eighth on */
            p[P_E7] = (int16_t)(1u + (cf & 1u));
            organ_mem[w].t.rwet[0] = organ_mem[w].t.rwet[1] = 32767;
            organ_mem[w].t.rph[0] = cf * 0x20000000u, organ_mem[w].t.rph[1] = cf * 0x60000000u;
        }
        if (cf >= 16u && cf < 18u)
            perf_held = cf == 16u ? PF_BIT(PF_RTHR) | PF_BIT(PF_ETHR) | PF_BIT(PF_FLG) | PF_BIT(PF_PHS)
                                  : PF_BIT(PF_LPF) | PF_BIT(PF_HPF) | PF_BIT(PF_FRZ) | PF_BIT(PF_RTHR);
    }
    for (b = 0; b < 420u; b++) {
        if (t->eng_req == ENGI_DRUM) {                      /* (J-BEAT: its sixteen pads, in two hands) */
            for (i = 0; b % 35u == 0u && i < 8u; i++)
                trk_note_on(t, 36u + i * 2u + (b / 35u & 1u), 127);
        } else if (b % 210u == 0u)
            for (i = 0; i < 8u; i++)
                trk_note_on(t, N[i] + b / 210u * 7u + (cf & 4u ? 12u : 0u), 127);
        if (b % 210u == 180u)
            for (i = 0; i < 8u; i++)
                trk_note_off(t, N[i] + b / 210u * 7u + (cf & 4u ? 12u : 0u));
        if (cf >= 18u && cf < NCF && b % 70u == 35u) {                  /* everything at once, REV and DLY TYPE turned */
            rev_type(cf + b / 70u);
            song.g[G_JDTYPE] = (int16_t)((cf + b / 70u) & 3u);
            p[P_ITYPE] = (int16_t)((cf + b / 70u) % IT_N);
        }
        blk1(o);
    }
    for (i = 0; i < 128u; i++)
        trk_note_off(t, i);
    perf_held = 0;
}

typedef struct { char loc[72], what[120], first[64]; uint32_t n; } spot_t;
#define MAXSPOT 256u
static struct { volatile uint32_t next, lock, n; spot_t s[MAXSPOT]; } *sh;
static void spot(const char *line, const char *name, uint32_t cf)   /* "/path/fx.c:123:45: runtime error: what" */
{
    const char *e = strstr(line, ": runtime error: "), *a = line, *q;
    char loc[72], *c;
    uint32_t i;
    if (!e)
        return;
    for (q = line; q < e; q++)
        if (*q == '/')
            a = q + 1;
    snprintf(loc, sizeof loc, "%.*s", (int)(e - a), a);
    c = strrchr(loc, ':');                                  /* (the column off) */
    if (c)
        *c = 0;
    while (__sync_lock_test_and_set(&sh->lock, 1u)) {}
    for (i = 0; i < sh->n && strcmp(sh->s[i].loc, loc); i++) {}
    if (i < MAXSPOT) {
        spot_t *s = &sh->s[i];
        if (i == sh->n) {
            sh->n++;
            snprintf(s->loc, sizeof s->loc, "%s", loc);
            snprintf(s->what, sizeof s->what, "%s", e + 17);
            snprintf(s->first, sizeof s->first, "%s, setting %u", name, cf);
        }
        s->n++;
    }
    __sync_lock_release(&sh->lock);
}
/* fn(arg) in a child, its reports read back; name: the preset */
static int watch(void (*fn)(uint32_t), uint32_t arg, const char *name)
{
    static char line[1024];
    int fd[2], st;
    uint32_t cf = 0;
    FILE *f;
    pid_t p;
    if (pipe(fd))
        return 1;
    fflush(stdout);
    if (!(p = fork())) {
        dup2(fd[1], 2);
        close(fd[0]);
        fn(arg);
        _exit(0);
    }
    close(fd[1]);
    f = fdopen(fd[0], "r");
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        if (line[0] == '@')
            cf = (uint32_t)atoi(line + 1);
        else
            spot(line, name, cf);
    }
    fclose(f);
    waitpid(p, &st, 0);
    return st != 0;
}
static void preset(uint32_t idx)
{
    uint32_t cf;
    char m[16];
    for (cf = 0; cf < NCF + fuzz; cf++) {
        write(2, m, (size_t)sprintf(m, "@%u\n", cf));
        one(idx, cf);
    }
}
static volatile int32_t big = 0x7FFFFFFF;
static void selftest(uint32_t a) { big = big + (int32_t)a; }

int main(void)
{
    static uint16_t idx[1024];
    uint32_t l, n, np = 0, k = 0, w, nw = getenv("JOBS") ? (uint32_t)atoi(getenv("JOBS")) : (uint32_t)sysconf(_SC_NPROCESSORS_ONLN);
    uint32_t step = getenv("STEP") ? (uint32_t)atoi(getenv("STEP")) : 1u, bad;
    nw = nw < 1u ? 1u : nw > 64u ? 64u : nw;
    fuzz = getenv("FUZZ") ? (uint32_t)atoi(getenv("FUZZ")) : 0;
    ui_power_on();
    song.playing = 0;
    fm1_ms = 100000u;
    jr_boot();
    jr_force = 0;
    jr_patch = jr_write = 0;
    ui.home = 1;
    fm1_in.notes = 0;
    fm1_in.buttons = 0;
    song.g[G_BPM] = 120;
    sh = mmap(0, sizeof *sh, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    watch(selftest, 1, "self test");                        /* built with the sanitizer? */
    if (sh->n != 1u) {
        printf("yei ovf: FAIL: built without -fsanitize=signed-integer-overflow, nothing would be seen\n");
        return 1;
    }
    memset(sh, 0, sizeof *sh);
    for (l = 0; l < JR_LUSER; l++)
        for (n = 0; n < jr_list_len(l) && np < NELEM(idx); n++)
            if (k++ % step == 0u && (!getenv("ONLY") || (uint32_t)atoi(getenv("ONLY")) == l))
                idx[np++] = (uint16_t)jr_list_at(l, n);
    fflush(stdout);
    for (w = 0; w < nw; w++)
        if (!fork()) {
            uint32_t i, b = 0;
            while ((i = __sync_fetch_and_add(&sh->next, 1u)) < np) {
                char nm[48] = "", s[40] = "";
                jr_name_of(idx[i], s);
                snprintf(nm, sizeof nm, "%s %s", JR_SYN_NAME[jr_list_of(idx[i])], s);
                if (watch(preset, idx[i], nm))
                    b = 1, printf("yei ovf: FAIL: %s: the render crashed\n", nm);
            }
            fflush(stdout);
            _exit((int)b);
        }
    for (bad = 0; wait((int *)&k) > 0;)
        bad += k != 0;
    for (n = 0; n < sh->n; n++)
        printf("yei ovf: FAIL: %s: %s (%u presets, first %s)\n", sh->s[n].loc, sh->s[n].what, sh->s[n].n, sh->s[n].first);
    printf("yei ovf: %u presets x %u settings: %u places past 32 bits: %s\n", np, NCF + fuzz, sh->n, bad || sh->n ? "FAIL" : "all ok");
    return bad || sh->n;
}
