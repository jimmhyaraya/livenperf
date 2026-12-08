/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 0.9: nothing may be cut on the screen (Jim 2026-12-08). The host build with LNP_CUT_CHECK notes every
 * text cut to fit (ui_draw.c fit, the LNP_CUTN chops), left out (LNP_CUT "omit") or drawn past its canvas' edge
 * (gfx.c cv_text); this crawler walks the FM-1's screens on the editor harness and fails on any:
 *   1. every engine's every factory preset on each synth track, its sound pages turned through (the names)
 *   2. a random walk over the panel (buttons, holds, SELECT / ALGO / PRESETS / KNOB 1-4, keys), from STAGE and
 *      from every level, with the transport on and off, parts shown and hidden
 *   screen_cut_test [FRAMES] [SEED]
 * (the SMK-37's own screens, BUTTON MAP, FADERS, PRESSURE: the host harness is the FM-1's only; their strings are
 *  checked by width in tests/screen_cut_smk.py) */
#define LNP_ATUN 1
#define LNP_CUT_CHECK 1
#include "editor_host.c"

static uint32_t sd = 7;
static uint32_t rn(uint32_t n) { sd ^= sd << 13; sd ^= sd >> 17; sd ^= sd << 5; return n ? sd % n : 0; }
static void frames(uint32_t n) { while (n--) { ui_frame(); lnp_poll(); } }
static void press(uint32_t b) { edges_btn |= 1u << panel.btn[b]; frames(2); }

static void ppm(const char *dir, const char *name)    /* (screen_cut_test shots DIR: the pages as images) */
{
    char path[512];
    FILE *f;
    unsigned i;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f)
        return;
    fprintf(f, "P6\n240 240\n255\n");
    for (i = 0; i < 240u * 240u; i++) {
        uint16_t q = swap16(screen[i]);
        uint8_t rgb[3] = {(uint8_t)((q >> 11) * 255 / 31), (uint8_t)(((q >> 5) & 63) * 255 / 63), (uint8_t)((q & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}
static void shots(const char *dir)                      /* every page of the sound's and GLO's families, T1 */
{
    uint32_t i;
    song.sel = 0;
    for (i = 0; i < NPAGES; i++) {
        char nm[48];
        uint32_t j;
        if (PAGES[i].fam == FAM_HOME || PAGES[i].fam == FAM_SAVE || !page_shown(&PAGES[i]))
            continue;
        ui.home = 0, ui.menu = 0, lnp_stage = 0;
        ui.page = (uint8_t)i;
        page_entered();
        ui.msg_t = 0;                                    /* (the boot's message off the footer) */
        ui.force = 1;
        frames(3);
        snprintf(nm, sizeof nm, "p%02u-%s", (unsigned)i, PAGES[i].title);
        for (j = 0; nm[j]; j++)
            if (nm[j] == ' ' || nm[j] == '/')
                nm[j] = '_';
        ppm(dir, nm);
    }
}

int main(int argc, char **argv)
{
    uint32_t nf = argc > 1 ? (uint32_t)atoi(argv[1]) : 60000u, e, p, t, f, held = 0;
    if (argc > 2)
        sd = (uint32_t)atoi(argv[2]) | 1u;
    harness_init();
    frames(5);
    if (argc > 2 && !strcmp(argv[1], "shots")) {
        shots(argv[2]);
        return 0;
    }

    /* 1. the names: every preset of every engine on T1..T3, the stage and the pages */
    for (t = 0; t < 3u; t++)
        for (e = 0; e < NENGINES; e++) {
            if (!ENGINES[e] || !ENGINES[e]->npresets)
                continue;
            for (p = 0; p < ENGINES[e]->npresets; p++) {
                song.sel = (uint8_t)t;
                host_preset_req(&trk[t], e, p);
                ui.force = 1;
                frames(2);
                if (p % 4u == 0u) {                      /* (one in four: the pages too) */
                    uint32_t k;
                    for (k = 0; k < 8u; k++) {
                        encs[panel.enc[EN_SELECT]] += 1;
                        frames(1);
                    }
                    go_home();
                    frames(1);
                }
            }
        }

    /* 2. the walk */
    for (f = 0; f < nf; f++) {
        uint32_t r = rn(100);
        if (r < 16) {                                    /* a button tapped */
            uint32_t b = rn(NB);
            edges_btn |= 1u << panel.btn[b];
        } else if (r < 20) {                             /* one held, or let go */
            uint32_t b = rn(NB);
            if (b == B_HOME && rn(4))
                b = B_EDIT;
            held ^= 1u << panel.btn[b];
            fm1_in.buttons = held;
            if (held & (1u << panel.btn[b]))
                edges_btn |= 1u << panel.btn[b];
        } else if (r < 44) {
            encs[panel.enc[rn(NE)]] += (int32_t)rn(7) - 3;
        } else if (r < 52) {
            fm1_in.notes = rn(3) ? 1u << rn(27) : 0u;
        } else if (r < 53) {
            held = 0, fm1_in.buttons = 0;
            go_home();
        } else if (r < 54) {
            song.sel = (uint8_t)rn(NTRK);
        }
        frames(1);
        if (f % 5000u == 4999u) {                        /* (now and then: parts shown / hidden, stopped) */
            lnp_parts_on = (uint8_t)rn(2);
            held = 0, fm1_in.buttons = 0, fm1_in.notes = 0;
            go_home();
            frames(2);
        }
    }
    printf("screen_cut: %u presets' names, %u frames walked (seed %u); cuts: %u\n", 0u, (unsigned)nf, (unsigned)sd,
           (unsigned)lnp_ncut);
    return lnp_ncut ? 1 : 0;
}
