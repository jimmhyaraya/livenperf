/* LIVEnPERF 2.6.3 (UX, 2026-12-25): FX pressed on the drums' pages (GRID, KIT, DRUM) opens the drums' FILTER, SLICER and
 * INSERT, and the knobs there move the drum track's values: they moved the selected preset's (lnp_midi.c gave the track
 * chosen before the GRID back as soon as the drums' page was left). HOME goes back to the drums; a preset's family (LFO)
 * gives the preset back.
 *   cc -O1 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -Itests -o lnp_drumfx_test tests/lnp_drumfx_test.c -lm */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void press(uint32_t b)
{
    uint32_t i = panel.btn[b];
    fm1_in.buttons |= 1u << i, edges_btn |= 1u << i;
    frames(3);
    fm1_in.buttons &= ~(1u << i);
    frames(3);
}
static void knob(uint32_t e, int32_t s) { encs[panel.enc[e]] += s; frames(3); fm1_ms += 500; frames(1); }
static int diff(const track_t *a, const track_t *b)
{
    int c = 0;
    uint32_t i;
    for (i = 0; i < sizeof a->p / sizeof a->p[0]; i++)
        c += a->p[i] != b->p[i];
    return c;
}
static void boot(void)
{
    harness_init(); frames(10); lnp_put(1, 1); lnp_put(2, 1);
    lnp_set.slot[lnp_set.n++] = 1; lnp_set.slot[lnp_set.n++] = 2; lnp_set_touch(); lnp_set_save(); frames(5);
    lnp_stage = 1; ui.force = 1; frames(5); ui.msg_t = 0; lnp_gd = 0; lnp_step(1); frames(10); ui.msg_t = 0;
}
int main(void)
{
    static const char *const W[4] = {"GRID", "KIT", "DRUM", "GRID, its bank"};
    uint32_t w, n, k;
    boot();
    for (w = 0; w < 4; w++)
        for (n = 1; n <= 3; n++) {                       /* FILTER, SLICER, INSERT */
            pid_t pid;
            int st = 0;
            fflush(stdout);
            if (!(pid = fork())) {
                uint32_t sel0 = song.sel, moved = 0;
                track_t org = trk[TRK_DRUM];             /* (both banks as new) */
                for (k = 0; k < w % 3u + 2u; k++)
                    press(B_SEQ);
                frames(400);
                CHECK(on_drum_page(), "%s: not a drums' page", W[w]);
                for (k = 0; k < n; k++)
                    press(B_FX);
                frames(3);
                CHECK(cur_page()->fam == FAM_FX && page_for_drum(cur_page()), "%s, FX x%u: page '%s'", W[w], n, cur_page()->title);
                CHECK(is_drum(TSEL), "%s, FX x%u: track %u selected, not the drums", W[w], n, (unsigned)song.sel);
                for (k = 0; k < 4u; k++) {
                    track_t a = trk[sel0], d = trk[TRK_DRUM];
                    if (cur_page()->id[k] == 0xFFu)
                        continue;
                    knob(EN_K1 + k, 6);
                    CHECK(!diff(&a, &trk[sel0]), "%s, '%s', knob %u moved the preset", W[w], cur_page()->title, k + 1u);
                    moved += (uint32_t)diff(&d, &trk[TRK_DRUM]);
                }
                CHECK(moved, "%s, '%s': no knob moved the drums", W[w], cur_page()->title);
                if (w == 3u) {                           /* (QA F263-1) kept with the bank: another bank its own, back this one's */
                    track_t d = trk[TRK_DRUM];
                    int16_t o[4];
                    uint8_t ids[4];
                    uint32_t c0 = lnp_cur, i = panel.btn[B_SAVE], id;
                    for (k = 0; k < 4u; k++)
                        ids[k] = cur_page()->id[k], o[k] = org.p[ids[k] == 0xFFu ? 0u : ids[k]];
                    fm1_in.buttons |= 1u << i, edges_btn |= 1u << i, frames(90), fm1_in.buttons &= ~(1u << i), frames(3);
                    lnp_load_now(c0 == 1u ? 2u : 1u), frames(20);
                    for (k = 0; k < 4u; k++)
                        if ((id = ids[k]) != 0xFFu)
                            CHECK(trk[TRK_DRUM].p[id] == o[k], "FX x%u: param %u in the other bank: %d, not %d", n, id,
                                  trk[TRK_DRUM].p[id], o[k]);
                    lnp_load_now(c0), frames(20);
                    for (k = 0; k < 4u; k++)
                        if ((id = ids[k]) != 0xFFu)
                            CHECK(trk[TRK_DRUM].p[id] == d.p[id], "FX x%u: param %u back in its bank: %d, not %d", n, id,
                                  trk[TRK_DRUM].p[id], d.p[id]);
                    fflush(stdout);
                    _exit(fails ? 1 : 0);
                }
                if (n == 1u) {
                    press(B_HOME);
                    frames(5);
                    CHECK(on_drum_page() && is_drum(TSEL), "%s: HOME from the drums' FX not back on the drums", W[w]);
                } else if (n == 2u) {
                    press(B_EDIT);                       /* (EDIT on the drums: their KIT, as from any page) */
                    frames(5);
                    CHECK(on_drum_page() && is_drum(TSEL), "%s: EDIT from the drums' FX not on the drums' KIT", W[w]);
                } else {
                    press(B_LFO);                        /* a preset's page: the preset chosen before, back */
                    frames(5);
                    CHECK(song.sel == sel0, "%s: LFO from the drums' FX: track %u, not the preset's %u", W[w],
                          (unsigned)song.sel, (unsigned)sel0);
                }
                fflush(stdout);
                _exit(fails ? 1 : 0);
            }
            waitpid(pid, &st, 0);
            fails += st != 0;
        }
    printf("drums' FX: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
