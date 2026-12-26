/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7 (Jim 2026-12-26): GLO > PLAY > NOTES, SAFE / NORMAL / MAX (firmware/src/lnp_load.h), the FM-1 and
 * (-DBOARD_SMK37=1) the SMK-37:
 *   1. the table: 1..8, SAFE <= NORMAL <= MAX, a row an engine; from the factory NORMAL
 *   2. a chord of 8 on every engine and mode: no more notes than the mode's, the new one always among them, the lowest
 *      kept; all let go: nothing left
 *   3. chords on 2 and 3 parts of different engines: the shared budget holds in every mode; the new note always sounds
 *   4. a mode chosen while notes sound cuts none; UNISON keeps its phrase's voices, its note-off leaves none
 *   5. the page: KNOB 3 stops at SAFE and MAX, says MAX MAY CUT NOTES at MAX only, the counts as they play; kept with the
 *      unit's settings, an older unit's word reads NORMAL
 *   6. a bank whose stored CHORD has more notes than the mode gives says so in rehearsal, never in Show
 *   lnp_notes_test hash: random playing in MAX, the sound's hash (the same as with -DLNP_LOAD=0: MAX changes nothing)
 *   lnp_notes_test shots DIR: the page in each mode (PPM) */
#define LNP_ATUN 1
#define LNP_NO_CALIB 1
#include "editor_host.c"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("lnp_notes: FAIL %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
static int32_t ob[2u * CTL];
static uint32_t oh = 2166136261u;
static void blocks(uint32_t n)
{
    uint32_t i;
    while (n--) {
        mix_block(ob, CTL);
        for (i = 0; i < 2u * CTL; i++)
            oh = (oh ^ (uint32_t)ob[i]) * 16777619u;
        fm1_ms += 1;
        if (!(fm1_ms % 12u)) {
            ui_frame();
            lnp_poll();
        }
    }
}
static uint32_t live(const track_t *t) { uint32_t i, n = 0; for (i = 0; i < NVOICE; i++) n += t->v[i].active && t->v[i].stage != 4u; return n; }
static uint32_t rs = 1u;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % n; }
static void eng(track_t *t, uint32_t e, uint32_t voice)
{
    uint32_t i;
    trk_all_off(t);
    for (i = 0; i < 40u && live(t); i++)                 /* (its tails gone: a mode's limit is not the last one's notes) */
        t->p[P_REL] = 0, blocks(100);
    host_preset(t, e, 0);
    t->p[P_MUTE] = 0, lnp_hush = 0;
    t->p[P_VOICE] = (int16_t)voice, t->p[P_AMODE] = 0, t->p[P_CHORD] = 0;
    blocks(400);
}
static uint32_t keys(const track_t *t)                   /* held notes that sound */
{
    uint32_t i, n = 0;
    for (i = 0; i < NVOICE; i++)
        n += t->v[i].active && t->v[i].gate && t->v[i].stage != 4u;
    return n;
}
static int plays(const track_t *t, uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NVOICE; i++)
        if (((t->v[i].active && t->v[i].gate && t->v[i].stage != 4u) || (t->v[i].pend & VP_ON)) &&
            (t->v[i].note == note || t->v[i].pend_note == note))
            return 1;
    return 0;
}

#if LNP_LOAD
static uint32_t load_now(void)                           /* what the held notes take, LNP_LOAD_ALL the whole (not the voices
                                                          * an engine rings out for a block after their fade: je_obx.c) */
{
    uint32_t p, n = 0;
    for (p = 0; p < NPART; p++)
        n += keys(&trk[p]) * (LNP_LOAD_ALL / lnp_ld_lim(trk[p].engine, lnp_ld_mode));
    return n;
}
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); fm1_ms += 12; } }
static void page_to(uint32_t g)
{
    uint32_t i;
    for (i = 0; i < NPAGES && !(PAGES[i].graph == g && PAGES[i].fam == FAM_GLO); i++)
        ;
    lnp_stage = 0, ui.home = 0, ui.page = (uint8_t)i, ui.force = 1;
    frames(3);
}
static void shot(const char *dir, const char *n, int quiet)
{
    char p[256];
    FILE *f;
    uint32_t i;
    ui.msg_t = quiet ? 0 : ui.msg_t, ui.force = 1;
    frames(4);
    snprintf(p, sizeof p, "%s/%s.ppm", dir, n);
    if (!(f = fopen(p, "wb")))
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint32_t c = swap16(screen[i]);
        fputc((int)((c >> 11) * 255u / 31u), f), fputc((int)(((c >> 5) & 63u) * 255u / 63u), f), fputc((int)((c & 31u) * 255u / 31u), f);
    }
    fclose(f);
}
static void table(void)
{
    uint32_t i, k;
    CHECK(lnp_ld_mode == LNP_LD_NORMAL, "NORMAL from the factory");
    for (i = 0; i < sizeof LNP_LOAD_T / sizeof LNP_LOAD_T[0]; i++) {
        CHECK(LNP_LOAD_T[i].safe >= 1u && LNP_LOAD_T[i].safe <= LNP_LOAD_T[i].normal && LNP_LOAD_T[i].normal <= NVOICE,
              "row %u: SAFE %u NORMAL %u", (unsigned)i, LNP_LOAD_T[i].safe, LNP_LOAD_T[i].normal);
        CHECK(LNP_LOAD_T[i].eng < NENGINES && !ENG_HIDDEN(LNP_LOAD_T[i].eng), "row %u: an engine of this unit", (unsigned)i);
        for (k = 0; k < i; k++)
            CHECK(LNP_LOAD_T[k].eng != LNP_LOAD_T[i].eng, "engine %u twice", LNP_LOAD_T[i].eng);
    }
    for (k = 1; k <= NVOICE; k++)
        CHECK(LNP_LOAD_ALL % k == 0u, "the whole by %u", (unsigned)k);
}
static void chords(void)
{
    track_t *t = &trk[0];
    uint32_t e, m, i;
    for (e = 0; e < NENGINES; e++) {
        if (ENG_HIDDEN(e))
            continue;
        eng(t, e, V_POLY);
        for (m = 0; m < LNP_LD_N; m++) {
            uint32_t lim, top = 0;
            lnp_ld_mode = (uint8_t)m;
            lim = lnp_ld_notes(0, m);
            CHECK(lim <= lnp_ld_lim(e, m), "engine %u mode %u: %u notes", (unsigned)e, (unsigned)m, (unsigned)lim);
            for (i = 0; i < 8u; i++) {
                trk_note_on(t, 40u + 3u * i, 100);
                CHECK(plays(t, 40u + 3u * i), "engine %u mode %u: note %u of 8 sounds", (unsigned)e, (unsigned)m, (unsigned)i);
                blocks(3);
                top = live(t) > top ? live(t) : top;
            }
            CHECK(top <= lim, "engine %s mode %u: %u notes at most, %u", ENGINES[e]->name, (unsigned)m, (unsigned)lim, (unsigned)top);
            if (!ENGINES[e]->ownenv && lim > 1u && live(t) == lim)
                CHECK(plays(t, 40u), "engine %s mode %u: the lowest kept", ENGINES[e]->name, (unsigned)m);
            for (i = 0; i < 8u; i++)
                trk_note_off(t, 40u + 3u * i);
            blocks(20);
            CHECK(!keys(t), "engine %s mode %u: nothing left", ENGINES[e]->name, (unsigned)m);
            eng(t, e, V_POLY);
        }
    }
}
static void parts(void)
{
    static const uint8_t E[4] = {ENGI_DCO, ENGI_JU8, ENGI_OBX, ENGI_LADDER};
    uint32_t c, m, k, i, np, lo;
    for (m = 0; m < LNP_LD_N; m++) {
        lnp_ld_mode = (uint8_t)m;
        for (np = 2; np <= 3u; np++)
            for (c = 0; c < 40u; c++) {
                if (!(c % 10u))
                    for (k = 0; k < np; k++)
                        eng(&trk[k], E[rnd(4)], c < 30u ? V_POLY : rnd(4));
                lo = 36u + rnd(24);
                for (i = 0; i < 8u; i++) {
                    for (k = 0; k < np; k++) {
                        uint32_t n = lo + 4u * i + k;
                        trk_note_on(&trk[k], n, 100);
                        CHECK(trk[k].p[P_VOICE] == V_UNISON || plays(&trk[k], n), "mode %u, %u parts: the new note sounds", (unsigned)m, (unsigned)np);
                        CHECK(load_now() <= LNP_LOAD_ALL, "mode %u, %u parts: the budget %u", (unsigned)m, (unsigned)np, (unsigned)load_now());
                    }
                    blocks(rnd(4));
                    CHECK(load_now() <= LNP_LOAD_ALL, "mode %u, %u parts: the budget %u", (unsigned)m, (unsigned)np, (unsigned)load_now());
                }
                for (i = 0; i < 8u; i++)
                    for (k = 0; k < np; k++)
                        trk_note_off(&trk[k], lo + 4u * i + k);
                blocks(4);
                for (k = 0; k < np; k++)
                    CHECK(!keys(&trk[k]), "mode %u, part %u: nothing left", (unsigned)m, (unsigned)k);
            }
    }
    for (k = 0; k < NPART; k++)
        eng(&trk[k], ENGI_LADDER, V_POLY);
}
static void change(void)
{
    track_t *t = &trk[0];
    uint32_t i, n, v, a, b;
    eng(t, ENGI_OBX, V_POLY);
    lnp_ld_mode = LNP_LD_MAX;
    for (i = 0; i < 8u; i++)
        trk_note_on(t, 40u + 3u * i, 100);
    blocks(20);
    n = keys(t);
    lnp_ld_mode = LNP_LD_SAFE;
    blocks(200);
    CHECK(n == 8u && keys(t) == 8u, "SAFE chosen under a chord of %u: none cut (%u)", (unsigned)n, (unsigned)keys(t));
    trk_note_on(t, 70, 100);
    CHECK(plays(t, 70), "then a new note sounds");
    for (i = 0; i < 8u; i++)
        trk_note_off(t, 40u + 3u * i);
    trk_note_off(t, 70);
    blocks(10);
    CHECK(!keys(t), "all let go: nothing left (%u)", (unsigned)keys(t));
    for (a = 0; a < LNP_LD_N; a++)                       /* UNISON: a phrase begun in a, b chosen, legato, let go */
        for (b = 0; b < LNP_LD_N; b++) {
            eng(t, ENGI_DCO, V_UNISON);
            lnp_ld_mode = (uint8_t)a;
            trk_note_on(t, 48, 100);
            blocks(20);
            v = keys(t);
            CHECK(v == lnp_ld_notes(0, a), "UNISON in mode %u: %u voices (%u)", (unsigned)a, (unsigned)lnp_ld_notes(0, a), (unsigned)v);
            lnp_ld_mode = (uint8_t)b;
            trk_note_on(t, 55, 100);
            blocks(20);
            CHECK(keys(t) == v, "UNISON %u to %u: the phrase's voices (%u, %u)", (unsigned)a, (unsigned)b, (unsigned)v, (unsigned)keys(t));
            trk_note_off(t, 55);
            blocks(5);
            CHECK(keys(t) == v, "UNISON %u to %u: back on the held note", (unsigned)a, (unsigned)b);
            trk_note_off(t, 48);
            blocks(5);
            CHECK(!keys(t), "UNISON %u to %u: nothing left (%u)", (unsigned)a, (unsigned)b, (unsigned)keys(t));
            trk_note_on(t, 48, 100);
            blocks(5);
            CHECK(keys(t) == lnp_ld_notes(0, b), "UNISON, the next phrase in mode %u", (unsigned)b);
            trk_note_off(t, 48);
        }
    lnp_ld_mode = LNP_LD_NORMAL;
}
static void page(void)
{
    uint8_t b[MIDI_PART], d[MIDI_PART];
    uint32_t m;
    eng(&trk[0], ENGI_DCO, V_POLY);
    track_select(0);
    page_to(GR_LPLAY);
    lnp_ld_mode = LNP_LD_NORMAL;
    ui.msg_t = 0;
    lnp_knob(GR_LPLAY, 2, 1);
    CHECK(lnp_ld_mode == LNP_LD_MAX && ui.msg_t && !strcmp(ui.msg, "MAX MAY CUT NOTES"), "MAX says so (%s)", ui.msg);
    ui.msg_t = 0;
    lnp_knob(GR_LPLAY, 2, 1);
    CHECK(lnp_ld_mode == LNP_LD_MAX && !ui.msg_t, "MAX is the last, said once");
    lnp_knob(GR_LPLAY, 2, -1);
    CHECK(lnp_ld_mode == LNP_LD_NORMAL && !ui.msg_t, "NORMAL, nothing said");
    lnp_knob(GR_LPLAY, 2, -1), lnp_knob(GR_LPLAY, 2, -1);
    CHECK(lnp_ld_mode == LNP_LD_SAFE && !ui.msg_t && settings_later, "SAFE is the first, to be kept");
    for (m = 0; m < 4u; m++) {                           /* (UX: the lines of the knob turned last lit, no other) */
        lnp_gh_t h;
        uint32_t k, lit = 0;
        lnp_knob(GR_LPLAY, m, 1), lnp_knob(GR_LPLAY, m, -1);
        for (k = 0; lnp_glo_help(GR_LPLAY, k, &h); k++)
            lit |= h.tone == 4u ? 1u << h.knob : 0u;
        CHECK(lit == (m == 3u ? 0u : 1u << m), "KNOB %u's help lit (%x)", (unsigned)m + 1u, (unsigned)lit);
    }
    for (m = 0; m < LNP_LD_N; m++) {
        lnp_ld_mode = LNP_LD_NORMAL, midi_part_fill(d);
        lnp_ld_mode = (uint8_t)m, midi_part_fill(b);
        CHECK(midi_part_default(b) == (m == LNP_LD_NORMAL && midi_part_default(d)), "mode %u: written only when it is not the factory's", (unsigned)m);
        CHECK(((b[2u * ML_N + 6u] >> 2) & 15u) == ((d[2u * ML_N + 6u] >> 2) & 15u) && !memcmp(b, d, 2u * ML_N + 6u), "mode %u: the rest of the word as it was", (unsigned)m);
        lnp_ld_mode = 1, midi_part_read(b, sizeof b);
        CHECK(lnp_ld_mode == m, "mode %u kept (%u)", (unsigned)m, lnp_ld_mode);
    }
    midi_part_fill(b), b[2u * ML_N + 6u] |= 0xC0u, midi_part_read(b, sizeof b);
    CHECK(lnp_ld_mode == LNP_LD_NORMAL, "3: NORMAL");
}
static void chord_said(void)
{
    uint32_t m, a, n;
    char w[24];
    eng(&trk[0], ENGI_DCO, V_POLY);
    trk[0].p[P_CHORD] = 3;                               /* 9TH: 4 notes */
    lnp_put(5, 1);
    for (m = 0; m < LNP_LD_N; m++) {
        lnp_ld_mode = (uint8_t)m;
        lnp_load_now(5);
        a = 4u, n = lnp_ld_notes(0, m);
        snprintf(w, sizeof w, "%s: %u OF 4 NOTES", LNP_LD_NAME[m], (unsigned)n);
        CHECK((trk[0].eng_req == ENGI_DCO && trk[0].p[P_CHORD] == 3) && (n < a ? !strcmp(ui.msg, w) : !strncmp(ui.msg, "BANK ", 5)),
              "mode %u, a stored chord of 4, %u given: \"%s\"", (unsigned)m, (unsigned)n, ui.msg);
        blocks(300);
    }
    lnp_ld_mode = LNP_LD_SAFE, lnp_show = 1;
    lnp_load_now(5);
    CHECK(!strncmp(ui.msg, "BANK ", 5), "in Show, not said (%s)", ui.msg);
    lnp_show = 0;
}
#endif

int main(int argc, char **argv)
{
    uint32_t c, k, i;
    harness_init();
    blocks(400);
    if (argc > 1 && !strcmp(argv[1], "hash")) {
#if LNP_LOAD
        lnp_ld_mode = LNP_LD_MAX;
#endif
        for (c = 0; c < 400u; c++) {
            if (!(c % 20u))
                for (k = 0; k < NPART; k++) {
                    uint32_t e;
                    do
                        e = rnd(NENGINES);
                    while (ENG_HIDDEN(e));
                    eng(&trk[k], e, rnd(3) ? V_POLY : rnd(4));
                    trk[k].p[P_ALLOC] = (int16_t)rnd(2), trk[k].p[P_GLIDE] = (int16_t)(rnd(3) ? 0 : 40);
                }
            for (i = 0; i < 12u; i++) {
                k = rnd(NPART);
                if (rnd(3))
                    trk_note_on(&trk[k], 36u + rnd(48), 40u + rnd(88));
                else
                    trk_note_off(&trk[k], 36u + rnd(48));
                blocks(rnd(12));
            }
            if (!(c % 4u))
                for (k = 0; k < NPART; k++)
                    for (i = 36; i < 84u; i++)
                        trk_note_off(&trk[k], i);
        }
        printf("lnp_notes: MAX %08x kills %u\n", (unsigned)oh, (unsigned)voice_kills);
        return 0;
    }
#if LNP_LOAD
    if (argc > 2) {
#if BOARD_SMK37
        lnp_gd = 0;                                      /* (the first power-on's guide: not under it) */
#endif
        static const uint8_t E[3] = {ENGI_DCO, ENGI_JU8, ENGI_LADDER};
        eng(&trk[0], ENGI_DCO, V_POLY);                  /* a bank with a stored chord of 4, loaded in SAFE, on STAGE */
        trk[0].p[P_CHORD] = 3;
        lnp_put(5, 1), lnp_set_add(5), lnp_set_save();
        lnp_ld_mode = LNP_LD_SAFE, lnp_stage = 1, ui.home = 0;
        lnp_load_now(5);
        shot(argv[2], "load", 0);
        for (k = 0; k < 3u; k++)
            for (i = 0; i < LNP_LD_N; i++) {
                char n[32];
                eng(&trk[0], E[k], V_POLY);
                track_select(0);
                page_to(GR_LPLAY);
                lnp_knob(GR_LPLAY, 2, 1);
                lnp_ld_mode = (uint8_t)i;
                snprintf(n, sizeof n, "notes-%s-%s", ENGINES[E[k]]->name, LNP_LD_NAME[i]);
                shot(argv[2], n, 1);
            }
        return 0;
    }
    table(), chords(), parts(), change(), page(), chord_said();
#endif
    printf("lnp_notes: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
