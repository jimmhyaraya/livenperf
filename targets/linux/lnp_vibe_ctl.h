/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_vibe_ctl.h: fw-host's side of the controller contract (web/sdk/PROTOCOL.md). LIVEnPERF speaks it itself
 * (firmware/src/lnp_ctlh.c); another firmware only knows the VIBE FM SDK's controls, so this file stands between them:
 *
 *   an SMK-37 in CONTROL, or lnp_ctlr.h's Launchkey -> HELLO, channel 16 -> vc_in -> the SDK's buttons, encoders, pads, faders
 *   the firmware's lights, labels and page (vc_look) -> vc_tick -> PADS / BUTTONS / TEXT / VALUE / STATE / NAME back
 *
 * The buttons, by the SDK's house style (HARDWARE.md): FX SEL ENV LFO ARP SEQ are K5 K1 K2 K3 K4 K6, HOME is HOME (held 1 s:
 * back to LIVEnPERF), SAVE is DATA's push, GLO is RETURN, EDIT is SHIFT, < > are LEFT RIGHT, PLAY REC OCT- OCT+ themselves.
 * The Launchkey's own (lnp_ctlr.h CC_DO, CC_ARPSEL, CC_ENVLFO): its pairs are K4 then K1, K2 then K3; its two pairs of arrows
 * by the knobs and Track are LEFT RIGHT, those by the pads the pads' mode, Stop STOP, EDIT held + Function RETURN.
 * The knobs: K1 this host's volume, K2 DATA, K3 A, K4 B, K5-K8 the encoders 1-4. What a controller has no button for is on
 * the pads: their mode button changes them between PADS and BUTTONS (the soft keys and the rest).
 *   PADS     above 1-8, below 9-16 (as a sequencer's steps)
 *   BUTTONS  above F1 F2 F3 F4 F5 F6 MENU ENTER, below OCT- OCT+ REC STOP PLAY SHIFT RETURN HOME
 * Pure logic, no ALSA, no clock of its own, one flow. Test: tests/lnp_vibe_ctl_test.c. */
#ifndef LNP_VIBE_CTL_H
#define LNP_VIBE_CTL_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "vibe.h"

typedef struct {                                      /* what the firmware shows now, copied and checked (lnp_wasm.c fw_look) */
    uint32_t pad_rgb[16]; float pad_lvl[16];
    uint32_t btn_rgb[VB_COUNT]; float btn_lvl[VB_COUNT];
    float ring[VE_COUNT], ring_kind[VE_COUNT];        /* where an encoder stands; 0 not said, 2 from 0, 3 from the middle */
    char label[VB_COUNT][8];
    char page[20], name[VE_COUNT][12], value[VE_COUNT][12];
} vc_look;

#define VC_ALONE 5000u                                /* no HELLO for this long: channel 16 is a keyboard's again */
#define VC_NLVL 15
enum { VC_PADS = 1, VC_BUTTONS = 2, VC_STATE = 4, VC_NAME = 8, VC_TEXT0 = 16 };   /* what goes again (TEXT n: VC_TEXT0 << n, 0-3) */
typedef struct {
    void (*ev)(void *, int type, int id, int down, float value);   /* to the firmware */
    void (*out)(void *, const uint8_t *, int);        /* to the controller */
    void *u;
    const char *id;                                   /* the firmware's */
    float vol;                                        /* this host's volume, 0..1 */
    uint32_t t_hello, t_all, t_out, t_msg, t_touch;   /* ms | 1, 0 none */
    uint8_t hosted, hi, btns, touch, touched, turn, area;  /* btns: the pads are buttons; touch: 1 + encoder, 8 the volume */
    uint32_t due;
    uint16_t pad_dn; uint8_t pad_as[16];              /* what each pad began: 0 a pad, 1 + the button */
    uint8_t n_dn[VB_COUNT];                           /* a button may be down twice (its own and a pad's) */
    uint32_t cc_dn;                                   /* the contract's: bits 0-13 CC 102-115, 14 <, 15 >, 16 the pedal,
                                                       * 17 ARP SEL, 18 ENV LFO */
    uint8_t pair[2], tap;                             /* what those two began; a press without its release: 1 + the button */
    uint32_t t_tap;
    uint8_t s_rgb[48], s_lvl[VC_NLVL];
    char s_txt[4][21], s_touch[24];
} vc;

static const uint8_t VC_BTN[14] = { VB_K5, VB_K1, VB_K2, VB_K3, VB_SHIFT, VB_RETURN, VB_HOME, VB_DATA_PUSH, VB_K4, VB_K6,
                                    VB_PLAY, VB_REC, VB_OCT_DOWN, VB_OCT_UP };
static const uint8_t VC_PAD[16] = { VB_F1, VB_F2, VB_F3, VB_F4, VB_F5, VB_F6, VB_MENU, VB_ENTER,
                                    VB_OCT_DOWN, VB_OCT_UP, VB_REC, VB_STOP, VB_PLAY, VB_SHIFT, VB_RETURN, VB_HOME };

static inline void vc_btn(vc *c, int b, int dn)       /* pressed at the first of its two places, let go at the last */
{
    if (dn && b >= VB_K1 && b <= VB_K6)
        c->area = (uint8_t)b;
    if (dn ? c->n_dn[b]++ == 0 : c->n_dn[b] && --c->n_dn[b] == 0)
        c->ev(c->u, VIBE_EV_BUTTON, b, dn, 0.0f);
}
static inline void vc_pad(vc *c, int p, int vel)      /* p: the contract's, 0 bottom left; the SDK's 0 is top left */
{
    int k = p ^ 8, dn = vel > 0;
    if (dn == ((c->pad_dn >> p) & 1))
        return;
    c->pad_dn ^= (uint16_t)(1u << p);
    if (dn)
        c->pad_as[p] = c->btns ? (uint8_t)(1 + VC_PAD[k]) : 0;
    if (c->pad_as[p])                                 /* (let go as what it was pressed as) */
        vc_btn(c, c->pad_as[p] - 1, dn);
    else
        c->ev(c->u, VIBE_EV_PAD, k, dn, (float)vel / 127.0f);
}
static inline void vc_cc_btn(vc *c, int bit, int dn)
{
    if (dn == (int)((c->cc_dn >> bit) & 1u))
        return;
    c->cc_dn ^= 1u << bit;
    if (bit == 16)
        c->ev(c->u, VIBE_EV_PEDAL, VIBE_PEDAL_SWITCH, dn, 0.0f);
    else if (bit > 16) {                              /* the pair's first; its second when the first is the open one */
        static const uint8_t P[2][2] = { { VB_K4, VB_K1 }, { VB_K2, VB_K3 } };
        uint8_t *o = &c->pair[bit - 17];
        if (dn)
            *o = P[bit - 17][c->area == P[bit - 17][0]];
        vc_btn(c, *o, dn);
    } else
        vc_btn(c, bit < 14 ? VC_BTN[bit] : bit == 14 ? VB_LEFT : VB_RIGHT, dn);
}
static inline void vc_untap(vc *c)
{
    if (c->tap)
        vc_btn(c, c->tap - 1, 0);
    c->tap = 0;
}
static inline void vc_let_go(vc *c)                   /* the controller is gone: nothing stays down */
{
    int i;
    for (i = 0; i < 16; i++)
        vc_pad(c, i, 0);
    for (i = 0; i < 19; i++)
        vc_cc_btn(c, i, 0);
    vc_untap(c);
    c->hosted = 0;
}
static inline int vc_in(vc *c, const uint8_t *b, int n, uint32_t ms)   /* 1: the controller's, taken */
{
    int cc, v, e;
    if (n >= 8 && b[0] == 0xF0 && b[1] == 0x7D && b[2] == 0x4C && b[3] == 0x50) {
        if (b[4] == 7 && b[6] >= 1 && b[6] < 0x80) {
            if (!c->hosted)
                c->hosted = 1, c->hi = 1, c->due = ~0u, c->t_all = ms | 1u;
            c->t_hello = ms | 1u;
        }
        return 1;
    }
    if (!c->hosted || n < 3 || (b[0] & 15) != 15 || b[0] < 0x80 || b[0] > 0xEF)
        return 0;
    cc = b[1] & 127, v = b[2] & 127;
    if (((b[0] & 0xF0) == 0x90 || (b[0] & 0xF0) == 0x80) && cc >= 36 && cc < 52)
        vc_pad(c, cc - 36, (b[0] & 0xF0) == 0x90 ? v : 0);
    if ((b[0] & 0xF0) != 0xB0)
        return 1;                                     /* (a pad's pressure: the SDK has none) */
    if (cc >= 102 && cc < 116)
        vc_cc_btn(c, cc - 102, v > 0);
    else if (cc == 90 || cc == 91)
        vc_cc_btn(c, cc - 90 + 14, v > 0);
    else if (cc == 23)
        vc_cc_btn(c, 16, v > 0);
    else if (cc >= 41 && cc < 49)
        c->ev(c->u, VIBE_EV_FADER, cc - 41, 0, (float)v / 127.0f);
    else if (cc == 98 || cc == 99)
        vc_cc_btn(c, cc - 98 + 17, v > 0);
    else if (cc == 97 && v && v != 5 && v != 6) {     /* CD_*: < > BANK, < > PAGE, (the pads' mode), STOP, GLO */
        static const uint8_t D[9] = { 0, VB_LEFT, VB_RIGHT, VB_LEFT, VB_RIGHT, 0, 0, VB_STOP, VB_RETURN };
        vc_untap(c);
        if (v < 9)                                    /* (let go by vc_tick: a firmware may look only once a picture) */
            vc_btn(c, D[v], 1), c->tap = (uint8_t)(1 + D[v]), c->t_tap = ms | 1u;
    } else if ((cc == 92 || cc == 97) && v)
        c->btns ^= 1, c->t_msg = ms | 1u;
    else if (v && v != 64) {                          /* a knob: steps, two's complement */
        e = cc == 87 || cc == 93 ? VE_DATA : cc == 86 || cc == 94 ? VE_A : cc == 88 || cc == 95 ? VE_B
            : cc == 96 ? VE_3 : cc >= 116 && cc < 120 ? VE_1 + cc - 116 : cc == 89 ? VE_COUNT : -1;
        v = v < 64 ? v : v - 128;
        if (e == VE_COUNT) {
            c->vol += (float)v / 127.0f;
            c->vol = c->vol < 0.0f ? 0.0f : c->vol > 1.0f ? 1.0f : c->vol;
        } else if (e >= 0)
            c->ev(c->u, VIBE_EV_ENCODER, e, 0, (float)v);
        if (e >= 0)
            c->touch = (uint8_t)(1 + e), c->touched = 1, c->t_touch = ms | 1u;
    }
    return 1;
}

/* ---- back to the controller ---- */
static inline float vc_01(float v) { return v > 0.0f ? v < 1.0f ? v : 1.0f : 0.0f; }   /* (NaN: 0) */
static inline void vc_send(vc *c, int cmd, const void *d, int n)
{
    uint8_t m[64] = { 0xF0, 0x7D, 0x4C, 0x50, (uint8_t)cmd };
    memcpy(m + 5, d, (size_t)n);
    m[5 + n] = 0xF7;
    c->out(c->u, m, n + 6);
}
static inline void vc_ascii(char *d, const char *s, int max)   /* capitals, as every screen of the contract; no space at its end */
{
    int i, n = 0;
    for (i = 0; i < max && s[i]; i++) {
        d[i] = s[i] >= 'a' && s[i] <= 'z' ? (char)(s[i] - 32) : s[i] >= 32 && s[i] < 127 ? s[i] : '?';
        n = d[i] != ' ' ? i + 1 : n;
    }
    d[n] = 0;
}
static inline void vc_rgb(uint8_t *d, uint32_t rgb, float lvl)
{
    int i;
    for (i = 0; i < 3; i++)
        d[i] = (uint8_t)((float)((rgb >> (16 - 8 * i)) & 255u) * vc_01(lvl) * 0.498f);
}
static inline int vc_text(vc *c, int f, const char *t)     /* 1: sent (it changed or was due) */
{
    uint8_t m[21] = { (uint8_t)f };
    int n = (int)strlen(t);
    if (!(c->due & (VC_TEXT0 << f)) && !strcmp(t, c->s_txt[f]))
        return 0;
    strcpy(c->s_txt[f], t);
    memcpy(m + 1, t, (size_t)n);
    c->due &= ~(uint32_t)(VC_TEXT0 << f);
    vc_send(c, 5, m, 1 + n);
    return 1;
}
static inline int vc_touch(vc *c, const vc_look *k)   /* the knob in the hand: its name, value and place */
{
    static const uint8_t ID[VE_COUNT + 1] = { 4, 5, 6, 7, 1, 2, 3, 0 };   /* (the contract's ids, 3.9) */
    int e = c->touch - 1, n;
    uint8_t m[24];
    char a[13], b[12], t[24];
    if (e == VE_COUNT)
        strcpy(a, "VOLUME"), snprintf(b, sizeof b, "%d%%", (int)(c->vol * 100.0f + 0.5f));
    else
        vc_ascii(a, k->name[e], 11), vc_ascii(b, k->value[e], 11);
    if (!a[0])
        return 0;                                     /* (a firmware that does not say: the controller's own words) */
    snprintf(t, sizeof t, "%.12s|%.*s", a, 19 - (int)strlen(a), b);
    if (!c->touched && !strcmp(t, c->s_touch))
        return 0;
    c->touched = 0;
    strcpy(c->s_touch, t);
    m[0] = ID[e], m[1] = (uint8_t)(vc_01(e == VE_COUNT ? c->vol : k->ring_kind[e] >= 2.0f ? k->ring[e] : 0.0f) * 127.0f);
    m[2] = e < VE_COUNT && k->ring_kind[e] >= 3.0f;
    n = (int)strlen(t);
    memcpy(m + 3, t, (size_t)n);
    vc_send(c, 10, m, 3 + n);
    m[0] = 5;                                         /* TEXT 5, for one that does not know VALUE */
    snprintf((char *)m + 1, 21, "%.*s %.11s", 19 - (int)strlen(b), a, b);
    vc_send(c, 5, m, 1 + (int)strlen((char *)m + 1));
    return 1;
}
/* each pass of the main loop after the picture. gap: ms between two frames (a real SMK: 33; the profiles' layer: 0) */
static inline void vc_tick(vc *c, const vc_look *k, uint32_t ms, uint32_t gap)
{
    static const uint8_t st[8] = { 0, 0, 0, 127, 0, 0, 0, 0 };
    uint8_t rgb[48], lvl[VC_NLVL];
    char id[21], page[21], msg[21];
    int i;
    if (c->hosted && ms - (c->t_hello & ~1u) >= VC_ALONE)
        vc_let_go(c);
    if (c->tap && ms - (c->t_tap & ~1u) >= 60u)
        vc_untap(c);
    if (!c->hosted || (gap && c->t_out && ms - (c->t_out & ~1u) < gap))
        return;
    if (ms - (c->t_all & ~1u) >= 2000u)
        c->due = ~0u, c->t_all = ms | 1u;
    for (i = 0; i < 16; i++) {
        int b = VC_PAD[i];
        uint8_t *d = rgb + 3 * (i ^ 8);
        if (!c->btns)
            vc_rgb(d, k->pad_rgb[i], k->pad_lvl[i]);
        else {
            vc_rgb(d, k->btn_rgb[b], k->btn_lvl[b]);
            if (d[0] + d[1] + d[2] < 12 && (b > VB_F6 || k->label[b][0]))   /* (a soft key without a name stays dark) */
                d[0] = d[1] = d[2] = 10;
        }
    }
    memset(lvl, 0, sizeof lvl);
    for (i = 0; i < 14; i++) {                        /* never dark: their names are read by the light */
        float v = vc_01(k->btn_lvl[VC_BTN[i]]);
        lvl[i] = k->btn_rgb[VC_BTN[i]] && v > 0.75f ? 3 : k->btn_rgb[VC_BTN[i]] && v > 0.35f ? 2 : 1;
        if (c->n_dn[VC_BTN[i]])
            lvl[i] = 3;
    }
    vc_ascii(id, c->id ? c->id : "", 12);
    vc_ascii(page, k->page[0] || !c->area ? k->page : k->label[c->area], 20);   /* (an older SDK's: the last K's caption) */
    if (c->t_msg && ms - (c->t_msg & ~1u) >= 1500u)
        c->t_msg = 0;
    strcpy(msg, !c->t_msg ? "" : c->btns ? "PADS: BUTTONS" : "PADS: PADS");
    for (;;) {                                        /* the knob in the hand first; the rest in turn (lights that never rest) */
        int j, sent = 1;
        if (c->hi) {
            static const uint8_t h[3] = { 1, 0, 1 };  /* (a host; the knobs as steps) */
            c->hi = 0, vc_send(c, 7, h, 3);
        } else if (!(c->t_touch && ms - (c->t_touch & ~1u) >= 20u && vc_touch(c, k)))   /* (drawn since: its new value) */
            for (sent = 0, j = 0; j < 5 && !sent; j++) {
                int w = (c->turn + j) % 5;
                if (w == 0 && ((c->due & VC_PADS) || memcmp(rgb, c->s_rgb, sizeof rgb)))
                    memcpy(c->s_rgb, rgb, sizeof rgb), vc_send(c, 2, rgb, 48), sent = 1, c->due &= ~(uint32_t)VC_PADS;
                else if (w == 1 && ((c->due & VC_BUTTONS) || memcmp(lvl, c->s_lvl, sizeof lvl)))
                    memcpy(c->s_lvl, lvl, sizeof lvl), vc_send(c, 4, lvl, VC_NLVL), sent = 1, c->due &= ~(uint32_t)VC_BUTTONS;
                else if (w == 2)
                    sent = vc_text(c, 0, id) || vc_text(c, 1, page[0] ? page : id) || vc_text(c, 2, page[0] ? id : "") || vc_text(c, 3, msg);
                else if (w == 3 && (c->due & VC_STATE))
                    vc_send(c, 6, st, 8), sent = 1, c->due &= ~(uint32_t)VC_STATE;
                else if (w == 4 && (c->due & VC_NAME))
                    vc_send(c, 12, id[0] ? id : "-", id[0] ? (int)strlen(id) : 1), sent = 1, c->due &= ~(uint32_t)VC_NAME;
                if (sent)
                    c->turn = (uint8_t)((w + 1) % 5);
            }
        if (!sent)
            break;
        c->t_out = ms | 1u;
        if (gap)
            break;
    }
    if (c->t_touch && ms - (c->t_touch & ~1u) >= 500u)
        c->t_touch = 0;
}
#endif
