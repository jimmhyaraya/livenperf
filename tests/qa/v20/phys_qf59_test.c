/* SPDX-License-Identifier: GPL-3.0-only */
/* QA 2.0 QF-59 (17-dic-2026): PHYS's slot check (engines.c phys_render_draws, asked by fx.c units_split every block
 * the second core is on) walked MODEL's NEW voice count over the arena's OLD layout. Steps, as the musician:
 *   1. a PHYS STRING sound (small slots, 3 voices), 3 notes held
 *   2. MODEL to SYMP while they sound (layout: 2 big slots)
 *   3. another sound loaded while they still sound (the fade renders with pe_old: SYMP; p[P_E0] the new one's MODEL)
 * Before e6db836 the loop read slot 3 of 2 big ones: past eng_arena[p] (ASan: global-buffer-overflow, engines.c:106).
 * On the last player (trk[2], the arena array's end); the arena a part is exactly 2 big slots.
 * Variants of step 3: another PHYS STRING sound, a PHYS MODAL one, another engine (TINE), MODEL back to STRING.
 * Each variant in its own process; any sanitizer report fails it.
 *   cc -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -DARENA_STATS -Ibuild/gen -Ifirmware/src \
 *      -Ifirmware/hal -Itests -o /tmp/phys_qf59 tests/qa/v20/phys_qf59_test.c -lm && /tmp/phys_qf59 */
#define main hostsim_main
#include "hostsim.c"
#undef main

static uint32_t find_preset(uint32_t e, const char *name)
{
    uint32_t i;
    for (i = 0; i < ENGINES[e]->npresets; i++)
        if (!strcmp(ENGINES[e]->presets[i].name, name))
            return i;
    printf("qf59: preset %s not found\n", name);
    exit(2);
}
static void blocks(uint32_t n)
{
    int32_t o[2u * CTL];
    while (n--)
        mix_block(o, CTL);
}
static uint32_t active(const track_t *t)
{
    uint32_t i, a = 0;
    for (i = 0; i < NVOICE; i++)
        a += t->v[i].active != 0;
    return a;
}
/* v: 0 another PHYS STRING sound, 1 PHYS MODAL, 2 TINE, 3 MODEL back to STRING (no load) */
static void scenario(uint32_t v)
{
    static const uint8_t N[3] = {48, 55, 60};
    track_t *t = &trk[NPART - 1u];                    /* (the last part: its arena the array's end, where ASan sees a
                                                        * read past it; on parts 0, 1 it reads the next part's arena) */
    uint32_t k, a1, a2;
    host_tracks_init();
    host_preset(t, ENGI_PHYS, find_preset(ENGI_PHYS, "STEEL GTR"));
    t->p[P_E0] = PM_STRING;
    blocks(20);
    for (k = 0; k < 3u; k++)
        trk_note_on(t, N[k], 110);
    blocks(200);                                       /* ~0.15 s: 3 voices sounding in small slots */
    a1 = active(t);
    t->p[P_E0] = PM_SYMP;                              /* MODEL to SYMP (the knob: the value, live) */
    blocks(60);
    a2 = active(t);
    if (v == 3u) {
        t->p[P_E0] = PM_STRING;
    } else {
        sound_change(t);                               /* (ui.c apply_preset_to: the sound kept for the fade) */
        if (v == 0u)
            host_preset_req(t, ENGI_PHYS, find_preset(ENGI_PHYS, "NYLON GTR"));
        else if (v == 1u)
            host_preset_req(t, ENGI_PHYS, find_preset(ENGI_PHYS, "BELL TREE"));
        else
            host_preset_req(t, ENGI_TINE, 0);
    }
    for (k = 0; k < 40u; k++) {                        /* the fade and after, every block (units_split asks) */
        blocks(1);
        if (k == 3u)
            trk_note_on(t, 64, 100);                   /* (a note during the fade) */
    }
    for (k = 0; k < 3u; k++)
        trk_note_off(t, N[k]);
    trk_note_off(t, 64);
    blocks(400);
    printf("qf59 variant %u: voices %u (STRING), %u (after SYMP), engine now %u, arena claims %u, bad %u\n", v, a1, a2,
           t->engine, eng_arena_claims, eng_arena_bad);
}
int main(void)
{
    static const char *const V[4] = {"PHYS STRING -> SYMP -> another PHYS STRING (NYLON GTR)",
                                     "PHYS STRING -> SYMP -> PHYS MODAL (BELL TREE)",
                                     "PHYS STRING -> SYMP -> TINE",
                                     "PHYS STRING -> SYMP -> MODEL back to STRING"};
    uint32_t v, bad = 0;
    printf("qf59: arena %u bytes a part, PHYS slots big %u / small %u, model at +%u, parts %u\n",
           (unsigned)sizeof eng_arena[0], (unsigned)PHYS_SLOT_BIG, (unsigned)PHYS_SLOT_SMALL,
           (unsigned)__builtin_offsetof(phys_slot_t, model), (unsigned)NPART);
    for (v = 0; v < 4u; v++) {
        pid_t p;
        int st = 0;
        fflush(stdout);
        p = fork();
        if (p == 0) {
            scenario(v);
            fflush(stdout);
            _exit(0);
        }
        waitpid(p, &st, 0);
        if (!WIFEXITED(st) || WEXITSTATUS(st)) {
            printf("FAIL QF-59 variant %u (%s): %s %d\n", v, V[v], WIFSIGNALED(st) ? "signal" : "exit",
                   WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
            bad++;
        } else
            printf("ok   QF-59 variant %u (%s)\n", v, V[v]);
    }
    printf("phys_qf59: %s (%u of 4 failed)\n", bad ? "FAIL" : "ok", bad);
    return bad ? 1 : 0;
}
