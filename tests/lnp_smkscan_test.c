/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* LIVEnPERF: the SMK-37's frame (hal/smk_input.h fm1__frame) does only what changed. The same frames through it twice: as
 * it is, and made to look at everything each time (smk_still = 0, the LEDs' words asked again). Random hands: keys by
 * their two contacts with bounces, buttons, knobs turning, buttons held over MIDI, LEDs, rests. After every frame the
 * two must hold the same state, all of fm1_in, the outer keys' ring and the LED words.
 *   cc -O1 -w -Ifirmware/hal -o build/host/lnp_smkscan_test tests/lnp_smkscan_test.c */
#define BOARD_SMK37 1
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../firmware/hal/fm1_time.h"
static uint32_t sim_t;
#define fm1_ticks() (sim_t)
#include "../firmware/hal/smk_input.h"

typedef struct {
    uint8_t in[sizeof fm1_in], still, kp, bp, grp, w, r;
    uint16_t q[SMK_EXTQ];
    uint32_t lw[2], lg[2], lm[2], press;
} st_t;
static void save(st_t *s)
{
    memset(s, 0, sizeof *s);
    memcpy(s->in, (void *)&fm1_in, sizeof fm1_in);
    s->still = smk_still, s->kp = smk_kpend, s->bp = smk_bpend, s->grp = smk_grp, s->w = smk_extq_w, s->r = smk_extq_r;
    memcpy(s->q, (void *)smk_extq, sizeof s->q);
    memcpy(s->lw, (void *)smk_ledw, 8), memcpy(s->lg, (void *)smk_ledg, 8), memcpy(s->lm, (void *)smk_ledm, 8);
    s->press = fm1_press_ms;
}
static void load(const st_t *s)
{
    memcpy((void *)&fm1_in, s->in, sizeof fm1_in);
    smk_still = s->still, smk_kpend = s->kp, smk_bpend = s->bp, smk_grp = s->grp, smk_extq_w = s->w, smk_extq_r = s->r;
    memcpy((void *)smk_extq, s->q, sizeof s->q);
    memcpy((void *)smk_ledw, s->lw, 8), memcpy((void *)smk_ledg, s->lg, 8), memcpy((void *)smk_ledm, s->lm, 8);
    fm1_press_ms = s->press;
}
static uint32_t rs = 7;
static uint32_t rnd(uint32_t n) { rs = rs * 1664525u + 1013904223u; return (rs >> 8) % n; }
static uint8_t rows[FM1_NCOL];
static void set(uint32_t code, uint32_t on)         /* a contact, as smk__closed reads it: column, row */
{
    uint8_t *c = &rows[code >> 4];
    *c = (uint8_t)(on ? *c | 1u << (code & 15u) : *c & ~(1u << (code & 15u)));
}

int main(void)
{
    static st_t a, b;
    uint32_t f, bad = 0, skipped = 0, notes = 0, press = 0, steps = 0, i;
    int32_t enc[FM1_NENC] = {0};
    uint8_t kph[FM1_NKEY] = {0};
    memset((void *)&fm1_in, 0, sizeof fm1_in);
    for (i = 0; i < FM1_NENC; i++)
        fm1_in.enc_last[i] = 0xFF;
    smk_trim_defaults();
    memset(fm1_led, 0, sizeof fm1_led);
    save(&a), b = a;
    for (f = 0; f < 400000u && bad < 5u; f++) {
        uint32_t busy = (f / 400u) % 3u, c;        /* (a rest one time in three) */
        sim_t += 38400u, fm1_ms = f * 8u / 5u;
        if (busy) {
            uint32_t k = rnd(FM1_NKEY);
            if (!rnd(6)) {                          /* a key a step down or up its travel; a bounce is the way back */
                kph[k] = (uint8_t)(rnd(2) ? kph[k] < 2u ? kph[k] + 1u : 2u : kph[k] ? kph[k] - 1u : 0u);
                set(SMK_KEYC[k][0], kph[k] > 0), set(SMK_KEYC[k][1], kph[k] > 1);
            }
            if (!rnd(40))
                set(SMK_KEYC[k][1], rnd(2));       /* contact 2 alone */
            if (!rnd(12))
                set(SMK_BTNC[rnd(FM1_NBTN)], rnd(2));
            if (f % (2u + (f >> 6) % 3u) == 0u) {   /* a knob turned a while one way, 2 to 4 frames a state */
                static const uint8_t G[4] = {0, 1, 3, 2};
                uint32_t e = (f / 97u) % FM1_NENC;
                enc[e] += (f / 211u) & 1u ? 1 : -1;
                set(SMK_ENCC[e][0], G[enc[e] & 3] & 1u), set(SMK_ENCC[e][1], G[enc[e] & 3] >> 1);
            }
            if (!rnd(50))
                fm1_remote_btn ^= 1u << rnd(FM1_NBTN);
        }
        if (!rnd(20))
            fm1_led[rnd(SMK_NLED)] = (uint8_t)rnd(4);
        load(&a);                                   /* as it is */
        for (c = 0; c < FM1_NCOL; c++)              /* (fm1_input_tick's rows) */
            if (fm1_in.raw[c] != rows[c])
                fm1_in.raw[c] = rows[c], smk_still = 0;
        skipped += smk_still >= 2u && !smk_kpend && !smk_bpend;
        fm1__frame();
        if (rnd(5) == 0)
            smk_extq_r = smk_extq_w;
        save(&a);
        load(&b);                                   /* everything looked at */
        for (c = 0; c < FM1_NCOL; c++)
            fm1_in.raw[c] = rows[c];
        smk_still = 0, smk_ledw[0] = 0;
        fm1__frame();
        if (a.r == a.w)
            smk_extq_r = smk_extq_w;
        save(&b);
        b.still = a.still, b.kp = a.kp, b.bp = a.bp;
        if (memcmp(&a, &b, sizeof a))
            printf("smkscan: frame %u: not the same\n", f), bad++;
        load(&a);                                   /* (the main loop takes them) */
        notes += fm1_in.notes_pressed != 0, press += fm1_in.pressed != 0;
        fm1_in.notes_pressed = fm1_in.pressed = fm1_in.released = 0;
        for (i = 0; i < FM1_NENC; i++)
            steps += fm1_in.enc_steps[i] != 0, fm1_in.enc_steps[i] = 0;
        save(&a), b = a;
    }
    printf("smkscan: %u frames with notes, buttons and knobs (%u, %u, %u), %u %% with nothing to look at: %s\n", f, notes, press, steps,
           skipped * 100u / f, bad ? "FAIL" : "the same as looking at everything, ok");
    if (skipped < f / 5u || !notes || !press || !steps)
        printf("smkscan: the hands did not play enough FAIL\n"), bad++;
    return bad != 0;
}
