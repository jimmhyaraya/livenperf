/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.6.3, 2.7 (QA; the FM-1's and the SMK-37's panels): a value that is a list of names goes a name a detent, up
 * and down, and stops at its ends: every engine's EDIT values, PHYS's and NOISE's that come with their MODEL / MODE,
 * J-8's TUN2. The presets' wheel walks the pages' rows (2.7) */
#define LNP_ATUN 1
#define LNP_VIEW 1
#define LNP_NO_CALIB 1
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "editor_host.c"

#if BOARD_SMK37
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_smk_poll(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; fm1_in.pressed |= 1u << panel.btn[b]; fm1_press_ms = fm1_ms; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); fm1_in.released |= 1u << panel.btn[b]; }
#define ENC_ADD(e, s) (fm1_in.enc_steps[panel.enc[e]] = (int16_t)(fm1_in.enc_steps[panel.enc[e]] + (s)))
#else
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void bdown(uint32_t b) { fm1_in.buttons |= 1u << panel.btn[b]; edges_btn |= 1u << panel.btn[b]; }
static void bup(uint32_t b) { fm1_in.buttons &= ~(1u << panel.btn[b]); }
#define ENC_ADD(e, s) (encs[panel.enc[e]] += (s))
#endif
static void press(uint32_t b) { bdown(b); frames(3); bup(b); frames(3); }
static void knob(uint32_t e, int32_t s) { ENC_ADD(e, s); frames(3); fm1_ms += 500; frames(2); }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); \
                           fails++; } } while (0)
static void engine(uint32_t e) { set_engine_of(TSEL, e); apply_preset_to(TSEL, 0); TSEL->engine = TSEL->eng_req; frames(6); }
static uint32_t go(uint32_t id)                          /* (EDIT's page with the value id; its knob, 9: none) */
{
    uint32_t r, k;
    int16_t *vp;
    press(B_HOME); press(B_EDIT);
    for (r = 0; r < 60u; r++) {
        for (k = 0; k < 4u; k++)
            if (page_desc(cur_page(), k, &vp) && vp == &TSEL->p[id])
                return k;
        knob(EN_SELECT, 1);
    }
    return 9u;
}
static const char *name(uint32_t k)
{
    static char s[16];
    const char *u;
    int16_t *vp;
    const param_desc_t *d = page_desc(cur_page(), k, &vp);
    param_format(d, *vp, s, &u);
    return s;
}
static uint32_t lists;
/* value id of the engine set: if it is a list over a range now, a name a detent, all of them, up and down */
static void walk(uint32_t e, uint32_t id, const char *what)
{
    uint32_t k = go(id), n = 0, i, bad = 0;
    int16_t *vp;
    const param_desc_t *d;
    char was[16];
    if (k > 3u)
        return;
    d = page_desc(cur_page(), k, &vp);
    if (!d || d->fmt != F_INT || !d->names || !d->names[1])
        return;
    while (d->names[n])
        n++;
    lists++;
    *vp = d->min;
    frames(2);
    CHECK(!strncmp(name(k), d->names[0], 5), "%s %s%s: starts at %s (%s)", ENGINES[e]->name, d->label, what, d->names[0], name(k));
    for (i = 1; i < n; i++) {
        knob(EN_K1 + k, 1);
        bad += strncmp(name(k), d->names[i], 5) != 0;
    }
    strcpy(was, name(k));
    knob(EN_K1 + k, 1);
    bad += strcmp(was, name(k)) != 0;                    /* (past the end: the last) */
    for (i = n - 1u; i--;) {
        knob(EN_K1 + k, -1);
        bad += strncmp(name(k), d->names[i], 5) != 0;
    }
    CHECK(!bad, "%s %s%s: a name a detent, %u names up and down (%u wrong)", ENGINES[e]->name, d->label, what, n, bad);
}

int main(void)
{
    uint32_t e, i, m, k;
    int16_t *p;
    harness_init();
    frames(10);
    for (e = 0; e < NENGINES; e++) {
        if (ENG_HIDDEN(e))
            continue;
        press(B_HOME); engine(e);
        for (i = 0; i < 8u; i++) {
            const char *l = ENGINES[e]->edit[i].label;
            if (l && l[0] && l[0] != '-')
                walk(e, P_E0 + i, "");
        }
    }
    for (m = 0; m < 2u; m++) {                           /* the two whose lists come with the MODEL / MODE */
        e = m ? ENGI_NOISE : ENGI_PHYS;
        press(B_HOME); engine(e);
        for (k = 0; k < (m ? (uint32_t)NZ_META + 1u : (uint32_t)PM_SYMP + 1u); k++)
            for (i = 1; i < 8u; i++) {
                char w[24];
                TSEL->p[P_E0] = (int16_t)k, frames(2);
                snprintf(w, sizeof w, " (%s %u)", m ? "MODE" : "MODEL", k);
                walk(e, P_E0 + i, w);
            }
    }
    CHECK(lists >= 5u, "lists of names found (%u)", lists);
    press(B_HOME); engine(ENGI_PHYS);
    p = TSEL->p, p[P_E0] = PM_SYMP, p[P_E1] = 0, frames(4);
    k = go(P_E1);
    CHECK(k < 4u && !strcmp(name(k), "OCT"), "PHYS SYMP: CHRD at OCT (%s)", k < 4u ? name(k) : "-");
    knob(EN_K1 + (k & 3u), 1);
    CHECK(!strcmp(name(k & 3u), "5TH"), "a detent: 5TH (%s)", name(k & 3u));
    press(B_HOME); engine(ENGI_JU8);
    p = TSEL->p, p[J8_V2MD] = 2, p[J8_TUN2] = 0, frames(4);
    k = go(J8_TUN2);
    CHECK(k < 4u, "J-8's TUN2 found");
    knob(EN_K1 + (k & 3u), 1);
    CHECK(p[J8_TUN2] == 1, "LOFRQ, TUN2: a detent, a step (%d)", p[J8_TUN2]);
    knob(EN_K1 + (k & 3u), 1), knob(EN_K1 + (k & 3u), 1), knob(EN_K1 + (k & 3u), -1);
    CHECK(p[J8_TUN2] == 2, "two up and one down: 2 (%d)", p[J8_TUN2]);
    {   /* LIVEnPERF 2.7 (QA V27-GLO1): GLO's names in the footer, one a page, each on its own */
        static const struct { uint8_t g; const char *n; } W[] = {{GR_NONE, "CLICK + SYNC"}, {GR_LPLAY, "LIVE PLAY"},
            {GR_LVEL, "KEY VELOCITY"}, {GR_LMCH, "MIDI CHANNELS"}, {GR_LMIDI, "MIDI OPTIONS"}, {GR_LTCH, "PLAYER CH"},
            {GR_LPED, "PEDAL MAP"}, {GR_LRMT, "REMOTE MAP"}, {GR_LFAD, "FADERS"}, {GR_LSETUP, "DEVICE SETUP"},
            {GR_LSET2, "LIGHTS + AUDIO"}, {GR_LUSB, "USB RECORDING"}, {GR_LMAP, "BUTTON MAP"}, {GR_LINFO, "INFO"},
            {GR_LLANG, "LANGUAGE"}};
        uint32_t j, a = 0;
        for (i = 0; i < NPAGES; i++) {
            if (PAGES[i].fam != FAM_GLO)
                continue;
            for (j = 0; j < NELEM(W) && W[j].g != PAGES[i].graph; j++)
                ;
            CHECK(j < NELEM(W) && a < NELEM(LNP_GLO_TI) && !strcmp(LNP_GLO_TI[a], W[j].n), "GLO page %u (%s): its name in the footer (%s)",
                  a + 1u, PAGES[i].title, a < NELEM(LNP_GLO_TI) ? LNP_GLO_TI[a] : "none");
            a++;
        }
        CHECK(a == NELEM(LNP_GLO_TI), "GLO: %u pages, %u names", a, (uint32_t)NELEM(LNP_GLO_TI));
    }
    printf("%u lists of names walked\n", lists);
    printf(fails ? "FAILED: %d\n" : "PASS: a name a detent on every list of names\n", fails);
    return fails != 0;
}
