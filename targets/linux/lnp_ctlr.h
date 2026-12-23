/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_ctlr.h: a controller keyboard of any make as LIVEnPERF's controller (lnp-host). The firmware is not told: it hears
 * the contract the SMK-37 speaks in CONTROL (firmware/src/lnp_ctlh.c's header) and this file is the interpreter between
 * that contract and a device's own messages, described by a profile (targets/linux/ctlr/<id>.h).
 *
 *   device -> ctlr_dev_in  -> the contract: HELLO every 2 s, channel 16 (buttons CC 102-115, < > 90/91, the pads' mode 92,
 *                             knobs 89/87/86/88/116-119 relative, faders 41-48, pads notes 36-51 and their poly
 *                             aftertouch, pedal 23), the keys on channel 1
 *   firmware -> ctlr_fw_in -> PADS / BUTTONS / TEXT / STATE kept here -> ctlr_tick -> the profile's pad(), button(), text():
 *                             only what changed; blinking and "lit while pressed" are done here, for every device alike
 *
 * The SMK-37 is the first profile and a native one: it speaks the contract itself, nothing here touches its messages.
 * Pure logic, no ALSA, no clock of its own (ms is given), one flow only. Test: tests/lnp_ctlr_test.c. */
#ifndef LNP_CTLR_H
#define LNP_CTLR_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* the FM-1's buttons in the contract's order (panel.c B_*), CC 102 + n; CTLR_PLAY_RED: PLAY's second light (recording);
 * CTLR_GLOW: no light in the contract (< >, the pads' mode, the pedal): dim while the firmware is there */
enum { CB_FX, CB_SEL, CB_ENV, CB_LFO, CB_EDIT, CB_GLO, CB_HOME, CB_SAVE, CB_ARP, CB_SEQ, CB_PLAY, CB_REC, CB_OCTDN, CB_OCTUP,
       CB_N, CTLR_PLAY_RED = CB_N, CTLR_NLVL, CTLR_GLOW };
/* the contract's codes on channel 16 */
enum { CC_PAGES = 86, CC_LEVELS = 87, CC_ALGO = 88, CC_MASTER = 89, CC_PREV = 90, CC_NEXT = 91, CC_PADMODE = 92,
       CC_LEFT2 = 93, CC_LEFT3, CC_LEFT4, CC_LEFT7,   /* a translated one's second, third, fourth and seventh knob
                                                            * (livenperf.c v_left: choose, the two volumes, KNOB 3 or the tempo) */
       CC_DO, CC_ARPSEL, CC_ENVLFO,                       /* ... and its buttons' (livenperf.c v_fn): CC_DO's value a
                                                           * CD_*, once, as pressed; ARP and SEL, ENV and LFO on one */
       CC_KNOB1 = 116, CC_KNOB2, CC_KNOB3, CC_KNOB4, CC_FADER1 = 41, CC_PEDAL = 23, CC_BTN0 = 102, CTLR_PAD0 = 36 };
enum { CD_BANKP = 1, CD_BANKN, CD_PAGEP, CD_PAGEN, CD_PADSP, CD_PADSN, CD_STOP, CD_GLO };   /* (livenperf.c V_CD_*) */
enum { CTLR_KEYS = 0, CTLR_CTL = 1, CTLR_NROLE };         /* a device's MIDI ports: the keys', and the lights' and controls' */

/* one rule of a profile's input: a message (role, status, channel, number) and what it is */
enum { CI_BTN = 1,      /* arg CB_*: held as it is */
       CI_TAP,          /* arg a contract CC: 127 / 0 as pressed (CC_PREV, CC_NEXT, CC_PADMODE, CC_PEDAL) */
       CI_PAD,          /* arg the pad 0..15 (0 bottom left): a note (velocity) */
       CI_PADAT,        /* arg the pad: its pressure (poly aftertouch) */
       CI_REL2C,        /* arg a contract CC: 1..63 up, 127..65 down */
       CI_REL64,        /* arg a contract CC: 64 still, 65.. up, 63.. down */
       CI_FADER,        /* arg 0..7: absolute */
       CI_SHIFT,        /* the device's Shift: CL_SHIFT's rules while held */
       CI_DROP };       /* known and not used */
#define CH_ANY 0xFF
/* when a rule (or a light) counts; the first rule that matches is the one, so the narrow ones go first in a table */
enum { CL_BASE,         /* the device's Shift up */
       CL_SHIFT,        /* ... held */
       CL_ANY,
       CL_NOGRID,       /* not on the drums' GRID, where the 16 pads are the steps */
       CL_EDIT };       /* the EDIT button held */
#define CTLR_CHORD_MS 120u                                /* two buttons this close are the pair, not each its own */
#define CTLR_REL_MS 30u                                   /* the shortest press the firmware is given */
typedef struct { uint8_t role, st, ch, num, kind, arg, layer; } ctlr_in;   /* st 0x90 (note on and off), 0xA0, 0xB0 */
typedef struct { uint8_t lvl, id, layer; } ctlr_led;      /* the light of a contract button (CB_*, CTLR_GLOW):
                                                           * the CC of the device's button (0..127; its light's too), or
                                                           * CTLR_LPAD + a pad that is that button; and its layer */
#define CTLR_LPAD 128
/* a button by what it does (a profile whose buttons change with the screen: map): one line each, and that is all there is
 * to change. num: its CC, its light's too; reh, show: what it does in rehearsal and in SHOW; edit: with the EDIT button
 * held, 0 the same. A CF_*: the light follows it (CF_NONE: dark). Let go, it ends what its press began */
enum { CF_NONE, CF_FX, CF_SEL, CF_ENV, CF_LFO, CF_EDIT, CF_GLO, CF_HOME, CF_SAVE, CF_ARP, CF_SEQ, CF_PLAY, CF_REC, CF_OCTDN,
       CF_OCTUP,                                          /* CB_* + 1: the contract's button, held as it is */
       CF_ARPSEL, CF_ENVLFO, CF_DO, CF_BANKP = CF_DO + CD_BANKP, CF_BANKN, CF_PAGEP, CF_PAGEN, CF_PADSP, CF_PADSN, CF_STOP,
       CF_GLOBAL };                                       /* (GLO opened, not its button: from EDIT held) */
typedef struct { uint8_t num, reh, show, edit; } ctlr_btn;
typedef struct { uint8_t a, b, arg; } ctlr_pair;    /* two buttons (their CC) together: a tap of the contract CC arg */
#define CTLR_RED 0x10                                     /* with a level: PLAY while recording */
typedef struct ctlr ctlr;
typedef struct {
    const char *id, *name;                                /* "launchkey37mk4", and the name people know */
    const char *client;                                   /* the ALSA client's name begins with it */
    const char *ctl_port;                                 /* CTLR_CTL's port name contains it, else it is the client's
                                                           * second port (Linux before 6.12.31 cuts the name off); 0: one
                                                           * port for both roles */
    uint8_t model;                                        /* the profile's own (a SysEx header's byte) */
    uint8_t native;                                       /* speaks the contract itself: left alone */
    uint8_t npad, cols, cols2;                            /* pads with a light of their own; letters in the screen's first
                                                            * line, and in the other two (0: as the first) */
    const ctlr_in *in; int nin;
    const ctlr_led *led; int nled;
    const ctlr_pair *pair; int npair;
    const ctlr_btn *map; int nmap;                        /* its buttons, before the table in (at most 24) */
    void (*open)(ctlr *), (*close)(ctlr *);               /* enter and leave the mode where the host has the lights */
    void (*pad)(ctlr *, int pad, int r, int g, int b);    /* 0..127 each; pad 0..npad-1 */
    void (*button)(ctlr *, int id, int lvl);              /* 0 off, 1 glow, 2 mid, 3 lit (blinking comes as 0 and 3); + CTLR_RED */
    void (*text)(ctlr *, const char line[3][21]);         /* what to show now, plain ASCII, any may be "" */
    void (*modes)(ctlr *);                                /* the device's modes as this profile reads them (c->remode) */
    int (*raw)(ctlr *, int role, const uint8_t *b, int n);   /* 1: taken (for what a rule cannot say); may be 0 */
} ctlr_profile;

struct ctlr {
    const ctlr_profile *p;                                /* 0: none connected */
    void (*dev)(void *, int role, const uint8_t *b, int n);   /* a message to the device */
    void (*fw)(void *, const uint8_t *b, int n);          /* a message to the firmware (the contract) */
    void *u;
    uint32_t ms, t_hello, t_touch, t_host, t_mode;
    uint8_t shift, hosted, all, paint;                    /* all: just opened; paint: every light and text again */
    uint16_t build;                                       /* the device's own firmware, as it says (0: not said) */
    uint8_t old;                                          /* ... too old for this profile: its screen says to update it */
    uint8_t remode;                                       /* the device left its modes: put back, twice a second at most */
    int opt;                                              /* the profile's variant (lnp-host --ctlr-opt; kept by ctlr_open) */
    int light;                                            /* its lights at most this bright, 1-100 % (--ctlr-light; kept too; 0: as it is) */
    uint8_t ped, ped_dn;                                  /* the pedal (CC 64 on its keys' port): ped 0 the SMK's (the next
                                                           * bank), 1 the sustain (kept by ctlr_open); ped_dn: down, as 1 the bank's, 2 the sustain */
    uint8_t held[256];                                    /* by rule: down */
    uint8_t mdn[24], mon[24];                             /* by line of the map: down, and the CF_* its press began */
    uint32_t btn_dn;                                      /* the contract's buttons down */
    struct { uint8_t num, on; uint32_t t; } wait[4];      /* a pair's button: on 1 pressed, not told yet; 2 eaten by the
                                                           * pair till let go; 3 told, its release at t */
    char padmode[21];                                     /* "PADS: STAGE", the last the firmware said */
    uint16_t pads_dn;                                     /* the contract's pads down */
    uint8_t rgb[16][3], lvl[CTLR_NLVL], st[8];            /* as the firmware said */
    char txt[6][21], val[21];                             /* val: VALUE's, "PERC|2 SOFT": where TEXT 5's name ends */
    uint8_t s_rgb[16][3]; int8_t s_led[128];              /* as the device has them */
    char s_line[3][21];
    uint32_t n_dev;                                       /* messages sent to the device (tests: the traffic) */
};

static inline void ctlr_send(ctlr *c, int role, const uint8_t *b, int n)   /* the profiles' way out */
{
    c->n_dev++;
    c->dev(c->u, c->p->ctl_port ? role : CTLR_KEYS, b, n);
}
static inline void ctlr_send3(ctlr *c, int role, int a, int b, int d)
{
    uint8_t m[3] = { (uint8_t)a, (uint8_t)(b & 127), (uint8_t)(d & 127) };
    ctlr_send(c, role, m, 3);
}
static inline void ctlr_cc(ctlr *c, int cc, int v)        /* a contract CC, channel 16 */
{
    uint8_t m[3] = { 0xBF, (uint8_t)cc, (uint8_t)(v & 127) };
    c->fw(c->u, m, 3);
}
static inline void ctlr_hello(ctlr *c)
{
    static const uint8_t h[] = { 0xF0, 0x7D, 0x4C, 0x50, 0x07, 0x01, 0x03, 0xF7 };   /* (model 3: a translated one) */
    c->t_hello = c->ms;
    c->fw(c->u, h, sizeof h);
}

/* ---- in: the device's messages ---- */
static inline void ctlr_do(ctlr *c, int f, int dn)        /* a CF_* */
{
    if (f > CF_NONE && f <= CF_OCTUP) {
        c->btn_dn = dn ? c->btn_dn | 1u << (f - 1) : c->btn_dn & ~(1u << (f - 1));
        ctlr_cc(c, CC_BTN0 + f - 1, dn ? 127 : 0);
    } else if (f == CF_ARPSEL || f == CF_ENVLFO)
        ctlr_cc(c, f == CF_ARPSEL ? CC_ARPSEL : CC_ENVLFO, dn ? 127 : 0);
    else if (f > CF_DO && dn)
        ctlr_cc(c, CC_DO, f - CF_DO);
}
static inline int ctlr_map(ctlr *c, int num, int dn)      /* 1: a button of the map */
{
    int i;
    for (i = 0; i < c->p->nmap; i++) {
        const ctlr_btn *b = &c->p->map[i];
        if (b->num != num)
            continue;
        if (dn && !c->mdn[i]) {
            c->mon[i] = c->st[2] ? b->show : b->edit && ((c->btn_dn >> CB_EDIT) & 1u) ? b->edit : b->reh;
            c->mdn[i] = 1;
            ctlr_do(c, c->mon[i], 1);
        } else if (!dn && c->mdn[i])
            c->mdn[i] = 0, ctlr_do(c, c->mon[i], 0);
        return 1;
    }
    return 0;
}
static inline int ctlr_map_lvl(const ctlr *c, int i, int blink)   /* its light, 0..3 */
{
    int f = c->st[2] ? c->p->map[i].show : c->p->map[i].reh, a, b = 0;
    if (!c->hosted || f == CF_NONE || ((f == CF_PAGEP || f == CF_PAGEN) && !strcmp(c->txt[2], "STAGE")))
        return 0;                                         /* (nothing to do there: STAGE has no pages) */
    if (c->mdn[i] && c->mon[i])
        return 3;
    a = f <= CF_OCTUP ? c->lvl[f - 1] : f == CF_ARPSEL ? c->lvl[CB_ARP] : f == CF_ENVLFO ? c->lvl[CB_ENV] : 1;
    b = f == CF_ARPSEL ? c->lvl[CB_SEL] : f == CF_ENVLFO ? c->lvl[CB_LFO] : 0;
    a = b > a ? b : a;
    a = a == 4 ? (blink ? 3 : 0) : a;
    if (f != CF_PLAY && f != CF_REC && !c->st[2] && !strcmp(c->txt[2], "STAGE"))
        a = 1;                                            /* (full: its page is open; STAGE is none's) */
    return a < 1 ? 1 : a;                                 /* (its label is read by its light: never dark) */
}
static inline int ctlr_layer(const ctlr *c, int l)
{
    return l == CL_ANY || (l == CL_NOGRID ? strcmp(c->txt[2], "GRID") != 0 : l == CL_EDIT ? (int)(c->btn_dn >> CB_EDIT & 1u)
                                                                                         : l == c->shift);
}
static inline int ctlr_cont(int kind)                     /* a value, not a press */
{
    return kind == CI_REL2C || kind == CI_REL64 || kind == CI_FADER || kind == CI_PADAT;
}
static inline void ctlr_rule(ctlr *c, int i, int st, int v)
{
    const ctlr_in *r = &c->p->in[i];
    int dn = st != 0x80 && v > 0;
    uint8_t m[3];
    if (!ctlr_cont(r->kind))
        c->held[i] = (uint8_t)dn;
    switch (r->kind) {
    case CI_BTN:
        c->btn_dn = dn ? c->btn_dn | 1u << r->arg : c->btn_dn & ~(1u << r->arg);
        ctlr_cc(c, CC_BTN0 + r->arg, dn ? 127 : 0);
        break;
    case CI_TAP: ctlr_cc(c, r->arg, dn ? 127 : 0); break;
    case CI_SHIFT: c->shift = (uint8_t)dn; break;
    case CI_FADER: ctlr_cc(c, CC_FADER1 + r->arg, v); break;
    case CI_REL2C:
        if (v && v != 64)
            ctlr_cc(c, r->arg, v);
        break;
    case CI_REL64:
        if (v != 64) {
            v -= 64;
            v = v < -63 ? -63 : v;
            ctlr_cc(c, r->arg, v < 0 ? 128 + v : v);
        }
        break;
    case CI_PAD:
        m[0] = dn ? 0x9F : 0x8F, m[1] = (uint8_t)(CTLR_PAD0 + r->arg), m[2] = (uint8_t)(dn ? v : 0);
        c->pads_dn = (uint16_t)(dn ? c->pads_dn | 1u << r->arg : c->pads_dn & ~(1u << r->arg));
        c->fw(c->u, m, 3);
        break;
    case CI_PADAT:
        if ((c->pads_dn >> r->arg) & 1u) {
            m[0] = 0xAF, m[1] = (uint8_t)(CTLR_PAD0 + r->arg), m[2] = (uint8_t)v;
            c->fw(c->u, m, 3);
        }
        break;
    default: break;
    }
}
static inline int ctlr_short(ctlr *c, int role, int st, int ch, int num, int v)   /* a message by the table: 1 it is in it */
{
    int i, hit = 0, up = st == 0x80 || (v == 0 && (st == 0x90 || st == 0xB0)), s = st == 0x80 ? 0x90 : st;
    if (up)                                               /* a release ends what its press began, whatever counts now */
        for (i = 0; i < c->p->nin; i++) {
            const ctlr_in *r = &c->p->in[i];
            if (c->held[i] && r->role == role && r->st == s && (r->ch == CH_ANY || r->ch == ch) && r->num == num) {
                ctlr_rule(c, i, 0x80, 0);
                return 1;
            }
        }
    for (i = 0; i < c->p->nin; i++) {
        const ctlr_in *r = &c->p->in[i];
        if (r->role != role || r->st != s || (r->ch != CH_ANY && r->ch != ch) || r->num != num)
            continue;
        hit = 1;
        if (!ctlr_layer(c, r->layer))
            continue;
        if (!up || ctlr_cont(r->kind))                    /* (a release with no press here: from before we were connected) */
            ctlr_rule(c, i, st, v);
        return 1;
    }
    return hit;
}
static inline void ctlr_told(ctlr *c)                     /* another control: what waits goes first, in the order pressed */
{
    int k, j;
    for (j = 0; j < 4; j++) {
        int o = -1;
        for (k = 0; k < 4; k++)
            if (c->wait[k].on == 1 && (o < 0 || (int32_t)(c->wait[k].t - c->wait[o].t) < 0))
                o = k;
        if (o < 0)
            return;
        c->wait[o].on = 0;
        ctlr_short(c, CTLR_CTL, 0xB0, 0, c->wait[o].num, 127);
    }
}
/* a button that is half of a pair waits CTLR_CHORD_MS for the other one: then the pair, else its own press (1: taken) */
static inline int ctlr_wait(ctlr *c, int num, int dn)
{
    int i, k, w = -1, fr = -1;
    for (i = 0; i < c->p->npair && c->p->pair[i].a != num && c->p->pair[i].b != num; i++)
        ;
    if (i == c->p->npair)
        return 0;
    for (k = 0; k < 4; k++) {
        if (c->wait[k].on && c->wait[k].num == num)
            w = k;
        if (!c->wait[k].on && fr < 0)
            fr = k;
    }
    if (!dn) {
        if (w < 0)
            return 0;                                     /* (told already: its own release) */
        if (c->wait[w].on == 1) {                         /* a short press: told now, let go a little later */
            ctlr_short(c, CTLR_CTL, 0xB0, 0, num, 127);
            c->wait[w].on = 3, c->wait[w].t = c->ms + CTLR_REL_MS;
        } else if (c->wait[w].on == 2)
            c->wait[w].on = 0;
        return 1;
    }
    if (w >= 0 && c->wait[w].on == 3)                     /* pressed again before that */
        ctlr_short(c, CTLR_CTL, 0xB0, 0, num, 0), c->wait[w].on = 0, fr = w;
    for (i = 0; i < c->p->npair; i++) {
        const ctlr_pair *q = &c->p->pair[i];
        int o = q->a == num ? q->b : q->b == num ? q->a : -1;
        for (k = 0; o >= 0 && k < 4; k++)
            if (c->wait[k].on == 1 && c->wait[k].num == o && fr >= 0) {
                c->wait[k].on = 2;
                c->wait[fr].on = 2, c->wait[fr].num = (uint8_t)num;
                ctlr_cc(c, q->arg, 127), ctlr_cc(c, q->arg, 0);
                return 1;
            }
    }
    ctlr_told(c);                                         /* (another pair's) */
    if (fr < 0)
        return 0;
    c->wait[fr].on = 1, c->wait[fr].num = (uint8_t)num, c->wait[fr].t = c->ms;
    return 1;
}
static inline void ctlr_dev_in(ctlr *c, int role, const uint8_t *b, int n)
{
    int st, ch, v;
    uint8_t m[3];
    if (!c->p || c->p->native || n < 2 || (c->p->raw && c->p->raw(c, role, b, n)))
        return;
    if (b[0] < 0x80 || b[0] >= 0xF0)
        return;                                           /* (its SysEx answers and clock: the profile's, not the firmware's) */
    st = b[0] & 0xF0, ch = b[0] & 15, v = n > 2 ? b[2] : 0;
    if (n < 3 && st != 0xC0 && st != 0xD0)
        return;
    if (role == CTLR_CTL && st == 0xB0 && ch == 0 && ctlr_map(c, b[1], v > 0))
        return;
    if (role == CTLR_CTL && st == 0xB0 && ch == 0 && ctlr_wait(c, b[1], v > 0))
        return;
    if (role == CTLR_CTL && v > 0 && (st == 0xB0 || st == 0x90))
        ctlr_told(c);
    if (role == CTLR_KEYS && st == 0xB0 && b[1] == 64) {
        if (c->ped_dn ? c->ped_dn == 1 : !c->ped) {       /* (let go as it was pressed) */
            if ((v >= 64) != (c->ped_dn != 0))
                c->ped_dn = v >= 64, ctlr_cc(c, CC_PEDAL, v >= 64 ? 127 : 0);
            return;
        }
        c->ped_dn = v ? 2 : 0;
    }
    if (ctlr_short(c, role, st, ch, b[1], v) || role != CTLR_KEYS)
        return;                                           /* (a control with no use here; the lights' port plays no notes) */
    m[0] = (uint8_t)st, m[1] = b[1], m[2] = (uint8_t)v;   /* the keys, wheels, aftertouch, sustain: channel 1 */
    c->fw(c->u, m, st == 0xD0 || st == 0xC0 ? 2 : 3);
}

/* ---- from the firmware: its frames, F0 7D 4C 50 cmd ... F7. 1: one of them */
static inline int ctlr_fw_in(ctlr *c, const uint8_t *b, int n)
{
    int i;
    if (!c->p || c->p->native || n < 6 || b[0] != 0xF0 || b[1] != 0x7D || b[2] != 0x4C || b[3] != 0x50)
        return 0;
    c->hosted = 1, c->t_host = c->ms;
    b += 5, n -= 6;                                       /* (cmd = b[-1]; F7 off) */
    if (b[-1] == 2 && n >= 48)
        for (i = 0; i < 48; i++)
            c->rgb[i / 3][i % 3] = b[i] & 127;
    else if (b[-1] == 1 && n >= 4 && b[0] < 16)
        for (i = 0; i < 3; i++)
            c->rgb[b[0]][i] = b[1 + i] & 127;
    else if (b[-1] == 4)
        for (i = 0; i < CTLR_NLVL && i < n; i++)
            c->lvl[i] = b[i] <= 4 ? b[i] : 0;
    else if (b[-1] == 3 && n >= 2 && b[0] < CTLR_NLVL)
        c->lvl[b[0]] = b[1] <= 4 ? b[1] : 0;
    else if (b[-1] == 5 && n >= 1 && b[0] < 6) {
        char *t = c->txt[b[0]];
        for (i = 0; i < 20 && i + 1 < n; i++)
            t[i] = (char)(b[i + 1] >= 0x20 && b[i + 1] < 0x7F ? b[i + 1] : ' ');
        t[i] = 0;
        if (b[0] == 5)                                    /* (a page's place without a value, "-- 0": nothing to say) */
            c->t_touch = t[0] == '-' && (t[1] == ' ' || t[1] == '-') ? (t[0] = 0, 0u) : c->ms | 1u;
        if (b[0] == 3 && !strncmp(t, "PADS: ", 6))
            memcpy(c->padmode, t, 21);
    } else if (b[-1] == 6 && n >= 8)
        memcpy(c->st, b, 8);
    else if (b[-1] == 10 && n >= 4) {
        for (i = 0; i < 20 && i + 3 < n; i++)
            c->val[i] = (char)b[i + 3];
        c->val[i] = 0;
    }
    return 1;
}

/* ---- out: what the device shows ---- */
/* (UX, small line, the big one, small line; the box's own screen is the main one) */
static inline void ctlr_put(char *l, const char *a, const char *b)   /* a and b in one line, b whole, a cut */
{
    char t[48];
    int nb = (int)strlen(b), na = 20 - nb - (nb > 0);
    snprintf(t, sizeof t, "%.*s%s%.20s", na < 0 ? 0 : na, a, nb && a[0] ? " " : "", b);
    t[20] = 0;
    memcpy(l, t, 21);
}
static inline void ctlr_split(char *a, char *b, const char *s, int cols)   /* at the last space that leaves b something */
{
    const char *q = strrchr(s, ' ');
    while (q && q - s > cols) {
        const char *k = q - 1;
        while (k > s && *k != ' ')
            k--;
        q = k > s ? k : 0;
    }
    if (!q)
        q = s;
    memcpy(a, s, (size_t)(q - s)), a[q - s] = 0;
    memmove(b, q + (*q == ' '), strlen(q + (*q == ' ')) + 1);
}
static inline void ctlr_say(const ctlr *c, char o[32], const char *s)   /* a message with its buttons' names: a profile with a map
                                                           * has MENU and ENTER (Jim), the firmware's HOME and SAVE (the verb stays) */
{
    static const char *const W[][2] = { { "HOLD HOME", "HOLD MENU" }, { "HOME:", "MENU:" }, { "HOLD SAVE", "HOLD ENTER" },
                                        { "SAVE AGAIN", "ENTER AGAIN" }, { "SAVE:", "ENTER:" } };
    int i;
    for (i = 0; c->p && c->p->nmap && i < 5; i++)
        if (!strncmp(s, W[i][0], strlen(W[i][0]))) {
            snprintf(o, 32, "%s%s", W[i][1], s + strlen(W[i][0]));
            return;
        }
    snprintf(o, 32, "%s", s);
}
static inline void ctlr_lines(const ctlr *c, char l[3][21])
{
    char b[32] = { 0 };
    int cols = c->p && c->p->cols ? c->p->cols : 20, low = c->p && c->p->cols2 ? c->p->cols2 : cols;
    memset(l, 0, 3 * 21);
    if (c->old) {                                         /* (before all: its knobs do nothing until then) */
        strcpy(l[0], "OLD FIRMWARE");
        strcpy(l[1], "UPDATE WITH");
        strcpy(l[2], "COMPONENTS");
    } else if (!c->hosted) {
        strcpy(l[0], "LIVEnPERF");
        strcpy(l[1], "CONNECTING");
    } else if (c->t_touch && c->ms - (c->t_touch & ~1u) < 2000u && c->txt[5][0]) {
        int pc = 0, k;
        const char *v = strchr(c->val, '|');              /* the control touched, 2 s: its name, its value, a bar of a % */
        int nn = v ? (int)(v - c->val) : 0;
        if (nn && nn <= cols && !strncmp(c->txt[5], c->val, (size_t)nn) && c->txt[5][nn] == ' ' &&
            !strncmp(c->txt[5] + nn + 1, v + 1, strlen(c->txt[5] + nn + 1)))
            memcpy(l[0], c->val, (size_t)nn), strcpy(l[1], v + 1);   /* (a value of more than a word: "8 4 2", "2 SOFT") */
        else
            ctlr_split(l[0], l[1], c->txt[5], cols);
        if (sscanf(l[1], "%3d%1[%]", &pc, b) == 2 && pc >= 0 && pc <= 100)
            for (k = 0; k < low; k++)
                l[2][k] = k * 100 < pc * low ? '=' : '-';
    } else if (c->txt[3][0]) {                              /* a message of the firmware's */
        memcpy(l[0], c->txt[2], 21);
        ctlr_say(c, b, c->txt[3]);
        if ((int)strlen(b) > low)
            ctlr_split(l[1], l[2], b, low);
        else
            memcpy(l[1], b, 21);
        if (!strncmp(l[2], "AGAIN TO", 8) && !l[2][8 + (l[2][8] == ' ')])
            strcpy(l[2], "AGAIN TO GO");               /* (NOT SAVED: the contract's 20 letters cut it) */
    } else if (c->st[2]) {
        snprintf(b, sizeof b, "SHOW %u", (unsigned)c->st[0] << 7 | c->st[1]);
        memcpy(l[0], b, 20);
        memcpy(l[1], c->txt[0][0] ? c->txt[0] : "-", c->txt[0][0] ? 21 : 2);
        memcpy(l[2], c->txt[1], 21);
    } else if (!strcmp(c->txt[2], "STAGE")) {
        ctlr_put(l[0], c->txt[0], c->txt[4]);
        if ((int)strlen(l[0]) > cols) {                   /* (the bank's name cut, not its "3/9") */
            snprintf(b, sizeof b, "%.*s", cols - 1 - (int)strlen(c->txt[4]), c->txt[0]);
            ctlr_put(l[0], b, c->txt[4]);
        }
        memcpy(l[1], c->txt[1], 21);
        memcpy(l[2], c->padmode, 21);
    } else {                                              /* a list, a page, the drums */
        memcpy(l[0], c->txt[2], 21);
        memcpy(l[1], c->txt[1], 21);
        memcpy(l[2], c->txt[4], 21);
    }
}
static inline int ctlr_lvl(const ctlr *c, const ctlr_led *d, int blink)   /* a light's level now, 0..3 */
{
    int v = d->lvl == CTLR_GLOW ? c->hosted : c->lvl[d->lvl];
    return v == 4 ? (blink ? 3 : 0) : v;
}
static inline void ctlr_tick(ctlr *c, uint32_t ms)        /* the main loop's, about every 15 ms (all is a comparison) */
{
    const ctlr_profile *p = c->p;
    int i, k, blink = (int)((ms / 250u) & 1u);
    char l[3][21];
    c->ms = ms;
    if (!p || p->native)
        return;
    if (c->hosted && ms - c->t_host >= 5000u) {
        c->hosted = 0;                                    /* (the firmware says all again every 2 s: it is gone) */
        memset(c->rgb, 0, sizeof c->rgb), memset(c->lvl, 0, sizeof c->lvl);
    }
    for (i = 0; i < 4; i++) {                             /* a pair's button that stayed alone */
        if (c->wait[i].on == 1 && ms - c->wait[i].t >= CTLR_CHORD_MS)
            c->wait[i].on = 0, ctlr_short(c, CTLR_CTL, 0xB0, 0, c->wait[i].num, 127);
        else if (c->wait[i].on == 3 && (int32_t)(ms - c->wait[i].t) >= 0)
            c->wait[i].on = 0, ctlr_short(c, CTLR_CTL, 0xB0, 0, c->wait[i].num, 0);
    }
    if (c->remode && p->modes && (!c->t_mode || ms - c->t_mode >= 500u))
        c->remode = 0, c->t_mode = ms | 1u, p->modes(c), c->paint = 1;
    if (c->all || ms - c->t_hello >= 2000u)
        ctlr_hello(c);
    if (c->all)
        c->paint = 1, c->all = 0;
    for (i = 0; p->pad && i < p->npad; i++) {
        static const uint8_t w[4][3] = { { 0, 0, 0 }, { 10, 10, 10 }, { 42, 42, 42 }, { 127, 127, 127 } };
        const uint8_t *v = c->rgb[i];
        for (k = 0; k < p->nled; k++)                     /* a pad that is a button: white, as bright as it */
            if (p->led[k].id == CTLR_LPAD + i && ctlr_layer(c, p->led[k].layer))
                v = w[(c->btn_dn >> p->led[k].lvl) & 1u ? 3 : ctlr_lvl(c, &p->led[k], blink)];
        if ((c->pads_dn >> i) & 1u)
            v = w[3];
        if (c->paint || memcmp(v, c->s_rgb[i], 3))
            memcpy(c->s_rgb[i], v, 3), p->pad(c, i, v[0], v[1], v[2]);
    }
    for (i = 0; p->button && i < p->nled; i++) {
        const ctlr_led *d = &p->led[i];
        int v;
        if (d->id >= CTLR_LPAD || !ctlr_layer(c, d->layer))
            continue;
        /* its name is a label lit from behind (UX, coordinator, 21-dic): never dark while it has something to do, between
         * the beats or with LIGHTS OFF either; SAVE does nothing in SHOW */
        v = ctlr_lvl(c, d, blink);
        if (c->hosted && v <= 1)
            v = !(d->lvl == CB_SAVE && c->st[2]);
        for (k = 0; k < p->nin; k++)                      /* a button down: lit */
            if (c->held[k] && p->in[k].st == 0xB0 && p->in[k].num == d->id)
                v = 3;
        if (d->lvl == CB_PLAY && c->lvl[CTLR_PLAY_RED])
            v |= CTLR_RED;
        if (c->paint || v != c->s_led[d->id])
            c->s_led[d->id] = (int8_t)v, p->button(c, d->id, v);
    }
    for (i = 0; p->button && i < p->nmap; i++) {
        int v = ctlr_map_lvl(c, i, blink), id = p->map[i].num;
        if ((c->st[2] ? p->map[i].show : p->map[i].reh) == CF_PLAY && c->lvl[CTLR_PLAY_RED])
            v |= CTLR_RED;
        if (c->paint || v != c->s_led[id])
            c->s_led[id] = (int8_t)v, p->button(c, id, v);
    }
    if (p->text) {
        ctlr_lines(c, l);
        if (c->paint || memcmp(l, c->s_line, sizeof l))
            memcpy(c->s_line, l, sizeof l), p->text(c, (const char (*)[21])l);
    }
    c->paint = 0;
}

/* ---- connected and gone ---- */
static inline void ctlr_open(ctlr *c, const ctlr_profile *p, uint32_t ms)
{
    void (*dev)(void *, int, const uint8_t *, int) = c->dev;
    void (*fw)(void *, const uint8_t *, int) = c->fw;
    void *u = c->u;
    int opt = c->opt, light = c->light;
    uint8_t ped = c->ped;
    memset(c, 0, sizeof *c);
    c->p = p, c->dev = dev, c->fw = fw, c->u = u, c->opt = opt, c->light = light, c->ped = ped, c->ms = ms, c->all = 1;
    if (!p->native && p->open)
        p->open(c);
}
static inline void ctlr_close(ctlr *c, int unplugged)     /* unplugged: nothing more can be sent to it */
{
    int i;
    if (!c->p)
        return;
    for (i = 0; !c->p->native && i < c->p->nin; i++)
        if (c->held[i])
            ctlr_rule(c, i, 0x80, 0);                     /* (nothing stays held in the firmware) */
    for (i = 0; i < c->p->nmap; i++)
        if (c->mdn[i])
            c->mdn[i] = 0, ctlr_do(c, c->mon[i], 0);
    if (c->ped_dn == 1)
        ctlr_cc(c, CC_PEDAL, 0);
    c->ped_dn = 0;                                        /* (the sustain: lnp-host's held_gone) */
    if (!unplugged && !c->p->native && c->p->close)
        c->p->close(c);
    c->p = 0;
}
static inline int ctlr_match(const ctlr_profile *p, const char *client)
{
    return p->client && !strncmp(client, p->client, strlen(p->client));
}

/* ---- the profiles ---- */
static const ctlr_profile ctlr_smk37 = { .id = "smk37", .name = "M-VAVE SMK-37", .native = 1, .npad = 16, .cols = 20 };
#include "ctlr/launchkey_mk4.h"
static const ctlr_profile *const ctlr_profiles[] = { &ctlr_smk37, &ctlr_launchkey_mk4, &ctlr_launchkey_mini_mk4 };
#define CTLR_NPROF ((int)(sizeof ctlr_profiles / sizeof ctlr_profiles[0]))
static inline const ctlr_profile *ctlr_find(const char *client)   /* by the ALSA client's name: 0 none (a plain keyboard) */
{
    int i;
    for (i = 0; i < CTLR_NPROF; i++)
        if (!ctlr_profiles[i]->native && ctlr_match(ctlr_profiles[i], client))
            return ctlr_profiles[i];
    return 0;
}
static inline const ctlr_profile *ctlr_by_id(const char *id)
{
    int i;
    for (i = 0; i < CTLR_NPROF; i++)
        if (!strcmp(ctlr_profiles[i]->id, id))
            return ctlr_profiles[i];
    return 0;
}
#endif
