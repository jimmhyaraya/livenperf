/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF: a part's voices over the two cores (fx.c vsp): the same output, bit for bit, whatever the share.
 * Each scene renders about two seconds with cpu1_voices = 0 (every voice on this core, as 2.6.1 renders) and again with
 * the firmware's share (-1) and 1, 2, 3, 5 and 8 voices for core 1, each in a fresh fork()ed child, as
 * tests/mix_split_test.c does. The FNV-1a hash of the output must be the one of 0 every time, and core 1 must have been
 * given voices (or the test proves nothing). The scenes:
 *   chords     a J-106 on part 1, eight keys played and let go, played again while they sound (its drained voices stay
 *              on this core: eng_dco.c dco_vs_ok), the drums; the reference measure's scene
 *   three      J-106s on the three parts (only the first of this core is shared), S&H LFO on part 1 (rng() at the
 *              wraps), UNISON and back under the notes (PE_DIP), a preset under the notes (it fades with its old
 *              sound: not shared meanwhile), MUTE coming and going, the chorus' modes, DRIVE and an INSERT
 *   units      the same as chords with the units' split moved: none (no job: no voices either), the drums alone,
 *              part 1 itself on core 1 (then part 2, an ANALOG, is this core's first: nothing shared)
 * With CPU1_TIMEOUT_AT=K a job is lost: the voices core 1 had are given up, not rendered again (Auditor R5), so the
 * output differs from then on by design: there the test asks only that every render ends, with one timeout and no job
 * after it. Runs under every mode of the host double (tests/cpu1_modes.sh) and under ThreadSanitizer.
 *   build/host/lnp_vsplit_test [QUICK]      QUICK: the shares 0, -1 and 8 only (the TSan run) */
#define main hostsim_main
#include "hostsim.c"
#undef main

#define BLOCKS 1500u
static const int32_t SHARES[] = {0, -1, 1, 2, 3, 5, 8};
static const int32_t SHARES_QUICK[] = {0, -1, 8};
static const char *const SCENE_NAME[] = {"chords", "three", "units0", "units8", "units1", "j-8", "j-mini", "j-pro", "j-dx7"};
#define NSCENE 9u
static const uint8_t KEYS[8] = {40, 47, 52, 55, 59, 62, 64, 69};

static void drums_pattern(void)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint8_t n[3];
        uint32_t k = 0;
        if (i % 4u == 0u)
            n[k++] = 36;
        if (i == 4u || i == 12u)
            n[k++] = 38;
        if (i % 2u == 0u)
            n[k++] = 42;
        put_step(TDRUM, i, k, n, k ? ST_NOTE : ST_REST, 0u);
    }
}

static void scene_setup(uint32_t s)
{
    uint32_t k;
    host_tracks_init();
    song.g[G_BPM] = 128;
    song.g[G_DRLVL] = 90;
    drums_pattern();
    host_preset(&trk[0], s == 5u ? ENGI_JU8 : s == 6u ? ENGI_LADDER : s == 7u ? ENGI_POLYMOD : s == 8u ? ENGI_FM6 : ENGI_DCO, s == 5u ? 3 : 0);   /* (theirs go too) */
    if (s >= 6u)
        trk[0].p[P_VOICE] = 0;                           /* (MONO sounds: POLY here, or one voice proves little) */
    if (s == 1u) {
        for (k = 1; k < NPART; k++)
            host_preset(&trk[k], ENGI_DCO, 2 * k);
        trk[0].p[P_LWAVE] = 4;                           /* S&H */
        trk[0].p[P_LRATE] = 115;
        trk[0].p[P_LD_FLT] = 40;
        trk[0].p[P_DIST] = 50;
        trk[0].p[P_REV] = 70;
        trk[1].p[P_ITYPE] = 7;                           /* FLANG */
        trk[1].p[P_IMIX] = 90;
    } else {
        host_preset(&trk[1], 0, 4);                      /* ANALOG */
        cpu1_units = s == 2u ? 0 : s == 3u ? 8 : s == 4u ? 1 : -1;
    }
    song.sel = 0;
    transport_req = 1;
}

static void scene_block(uint32_t s, uint32_t b)
{
    uint32_t i, ph = b % 150u;
    if (ph == 5u)
        for (i = 0; i < 8u; i++)
            trk_note_on(&trk[0], (uint8_t)(KEYS[i] + (b / 150u) % 3u), (uint8_t)(70 + 7 * i));
    if (ph == 60u)                                       /* four of them again while they sound */
        for (i = 0; i < 4u; i++)
            trk_note_on(&trk[0], (uint8_t)(KEYS[2 * i] + (b / 150u) % 3u), 110);
    if (ph == 100u + (b / 150u) % 4u * 10u)
        for (i = 0; i < 8u; i++)
            trk_note_off(&trk[0], (uint8_t)(KEYS[i] + (b / 150u) % 3u));
    if (s == 1u) {
        if (ph == 20u)
            for (i = 0; i < 3u; i++) {
                trk_note_on(&trk[1], (uint8_t)(50 + 4 * i), 100);
                trk_note_on(&trk[2], (uint8_t)(38 + 7 * i), 90);
            }
        if (ph == 120u)
            for (i = 0; i < 3u; i++) {
                trk_note_off(&trk[1], (uint8_t)(50 + 4 * i));
                trk_note_off(&trk[2], (uint8_t)(38 + 7 * i));
            }
        if (b == 330u)
            trk[0].p[P_VOICE] = 3;                       /* UNISON under the notes */
        if (b == 480u)
            trk[0].p[P_VOICE] = 0;
        if (b == 640u) {                                 /* a preset under the notes */
            sound_change(&trk[0]);
            panic_req |= 1u;
            host_preset_req(&trk[0], ENGI_DCO, 5);
        }
        if (b % 200u == 90u)
            trk[0].p[P_MUTE] ^= 1;
        if (b % 256u == 30u)
            trk[0].p[P_E7] = (int16_t)((trk[0].p[P_E7] + 1) & 3);   /* CHOR */
    }
}

typedef struct { uint64_t hash; uint32_t jobs, timeouts, blocks, voices, early; } res_t;

static res_t render(uint32_t s, int32_t share)
{
    res_t r = {0xcbf29ce484222325ull, 0, 0, 0, 0, 0};
    lnp_vs_early = 0;
    uint32_t b, i, k;
    cpu1_host_mode();
    scene_setup(s);
    cpu1_voices = share;
    for (b = 0; b < BLOCKS; b++) {
        int32_t o[2 * CTL];
        scene_block(s, b);
        mix_block(o, CTL);
        for (i = 0; i < 2u * CTL; i++) {
            uint32_t u = (uint32_t)o[i];
            for (k = 0; k < 4u; k++) {
                r.hash ^= (u >> (8u * k)) & 0xFFu;
                r.hash *= 0x100000001B3ull;
            }
        }
    }
    r.jobs = cpu1_host_jobs();
    r.timeouts = cpu1_host_timeouts();
    r.blocks = vsp.blocks, r.voices = vsp.voices, r.early = lnp_vs_early;
    return r;
}

static int child(uint32_t s, int32_t share, res_t *out)
{
    int p[2], st = 0;
    pid_t pid;
    size_t got = 0;
    ssize_t n;
    if (pipe(p))
        return -1;
    fflush(stdout);
    if (!(pid = fork())) {
        res_t r = render(s, share);
        close(p[0]);
        if (write(p[1], &r, sizeof r) != (ssize_t)sizeof r)
            _exit(1);
        _exit(0);
    }
    close(p[1]);
    while (got < sizeof *out && (n = read(p[0], (char *)out + got, sizeof *out - got)) > 0)
        got += (size_t)n;
    close(p[0]);
    waitpid(pid, &st, 0);
    return got == sizeof *out && WIFEXITED(st) && WEXITSTATUS(st) == 0 ? 0 : -1;
}

int main(int argc, char **argv)
{
    int quick = argc > 1 && !strcmp(argv[1], "QUICK"), fails = 0;
    const int32_t *sh = quick ? SHARES_QUICK : SHARES;
    uint32_t nm = quick ? sizeof SHARES_QUICK / sizeof SHARES_QUICK[0] : sizeof SHARES / sizeof SHARES[0], s, m;
    const char *e = getenv("CPU1_TIMEOUT_AT");
    uint32_t lost = e ? (uint32_t)atoi(e) : 0;
    {   /* (QA DN-01) a note waiting for its part's fade starts inside the render and may take another part's voice: on
         * that block no part goes to the second core */
        uint32_t m0, m1;
        scene_setup(1);
        cpu1_units = -1;
        m0 = units_split();
        trk[1].v[2].active = 0, trk[1].v[2].pend = VP_ON;
        m1 = units_split();
        trk[1].v[2].pend = 0;
        if (!(m0 & ((1u << NPART) - 1u)) || (m1 & ((1u << NPART) - 1u))) {
            printf("voices: a pending note: the parts for core 1 %x, with it %x: FAIL (a part goes while a note may take its voice)\n", m0, m1);
            fails++;
        }
    }
    for (s = 0; s < NSCENE; s++) {
        res_t ref;
        int none = s == 2u || s == 4u;                   /* (no job at all; part 1 on core 1: nothing to share) */
        if (child(s, 0, &ref)) {
            printf("voices: %-7s none: CRASH\n", SCENE_NAME[s]);
            fails++;
            continue;
        }
        for (m = 0; m < nm; m++) {
            res_t r;
            const char *why = 0;
            if (child(s, sh[m], &r))
                why = "crashed";
            else if (r.early)                            /* (the Pro, 4c9f7867: this core's voices before cpu1_run, the
                                                         * two cores took turns: 104 % of the block against 87) */
                why = "a voice of the shared part rendered before the hand-off: the cores would not work at once";
            else if (lost) {
                if (r.timeouts > 1u || r.jobs > lost)
                    why = "jobs handed over after the lost one (core 1 should be held)";
            } else if (r.hash != ref.hash)
                why = "the output differs from the render with every voice on this core";
            else if (sh[m] && !none && !r.voices)
                why = "core 1 was given no voice";
            else if ((!sh[m] || none) && r.voices)
                why = "voices given to core 1 where none may go";
            printf("voices: %-7s share %2d  %016llx  jobs %4u  blocks %4u  voices %5u  timeouts %u  %s\n", SCENE_NAME[s], sh[m],
                   (unsigned long long)r.hash, r.jobs, r.blocks, r.voices, r.timeouts, why ? why : lost ? "ended" : "same");
            if (why)
                fails++;
        }
    }
    printf("voices over the two cores: %u scenes x %u shares, CORES=%d CHAOS=%s CPU1_TIMEOUT_AT=%u: %s\n", NSCENE, nm,
           cpu1_host_mode(), getenv("CHAOS") ? getenv("CHAOS") : "0", lost, fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
