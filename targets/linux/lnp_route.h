/* lnp_route.h: where lnp-host's SysEx goes back to (LIVEnPERF 2.0, the SMK-37 as the controller, on the Orange Pi).
 *
 * lnp_linux.c joins every hardware MIDI port both ways. Sent "to the subscribers", each SysEx would reach all of them:
 * the controller's frames (F0 7D 4C 50, lnp_ctlh.c) a second keyboard or the editor's interface, and the editor's
 * replies (F0 7D 46 4C, editor.c) the SMK. Those replies carry their request's own opcode, so an SMK playing the
 * controller would take an echoed SET or TRACK_PARAM as its own edit (its engine, its MIDI channels: editor.c ed_handle).
 * So each kind goes back only to the port that spoke it last: the controller's to the port its HELLO (cmd 07) came
 * from, the editor's to the port of its last request; none heard yet (or that port gone): not sent at all. Notes, CCs,
 * the clock and any other SysEx still go to every port. Pure logic, no ALSA: tests/lnp_route_test.c. */
#ifndef LNP_ROUTE_H
#define LNP_ROUTE_H
#include <stdint.h>

typedef struct { int c, p; } lnp_rport;                   /* an ALSA sequencer address; c < 0: none */
typedef struct { lnp_rport ctl, ed; uint32_t ctl_ms; } lnp_route;   /* ctl_ms: its last HELLO */

enum { LNP_RT_ALL = 0, LNP_RT_ONE = 1, LNP_RT_NONE = -1 };

static inline int lnp_rt_kind(const uint8_t *b, int n)   /* 1 the controller's, 2 the editor's, 0 any other */
{
    if (n < 5 || b[0] != 0xF0 || b[1] != 0x7D)
        return 0;
    if (b[2] == 0x4C && b[3] == 0x50)
        return 1;
    if (b[2] == 0x46 && b[3] == 0x4C)
        return 2;
    return 0;
}

static inline void lnp_route_init(lnp_route *r)
{
    r->ctl.c = r->ctl.p = r->ed.c = r->ed.p = -1;
}

/* a message heard from client c, port p (c < 0: not from a port, as a test script's) at ms: remember who spoke */
static inline void lnp_route_in(lnp_route *r, const uint8_t *b, int n, int c, int p, uint32_t ms)
{
    int k = lnp_rt_kind(b, n);
    if (c < 0)
        return;
    if (k == 1 && b[4] == 0x07 && n >= 7 && b[6] >= 1 && b[6] < 0x80)   /* the controller's HELLO: its port, again every
                                                           * 5 s at most. (2.0.1, QA VBF-LNX-3) only one the firmware
                                                           * takes (lnp_ctlh_frame: a model 1 or 2; 0 is a unit's reply,
                                                           * a truncated one nothing): neither moves the route */
        r->ctl.c = c, r->ctl.p = p, r->ctl_ms = ms;
    else if (k == 2)
        r->ed.c = c, r->ed.p = p;
}

/* a channel message heard from c:p at ms: 0 to drop it. While a controller is hosted (a HELLO within 5 s, as
 * lnp_ctlh.c), channel 16 is the controller's from its own port only: another port's would be taken as its buttons
 * (QA, coordinator 16-dic) */
static inline int lnp_route_ch_ok(const lnp_route *r, const uint8_t *b, int n, int c, int p, uint32_t ms)
{
    if (n < 1 || b[0] < 0x80 || b[0] >= 0xF0 || (b[0] & 15) != 15 || r->ctl.c < 0 || c < 0)
        return 1;
    if (ms - r->ctl_ms >= 5000u)
        return 1;
    return c == r->ctl.c && p == r->ctl.p;
}

/* a port went away (ALSA PORT_EXIT / CLIENT_EXIT: p < 0 for the whole client) */
static inline void lnp_route_gone(lnp_route *r, int c, int p)
{
    if (r->ctl.c == c && (p < 0 || r->ctl.p == p))
        r->ctl.c = r->ctl.p = -1;
    if (r->ed.c == c && (p < 0 || r->ed.p == p))
        r->ed.c = r->ed.p = -1;
}

/* a message to send: LNP_RT_ALL (to every port), LNP_RT_ONE (only to *to) or LNP_RT_NONE (nowhere) */
static inline int lnp_route_out(const lnp_route *r, const uint8_t *b, int n, lnp_rport *to)
{
    int k = lnp_rt_kind(b, n);
    const lnp_rport *d = k == 1 ? &r->ctl : k == 2 ? &r->ed : 0;
    if (!d)
        return LNP_RT_ALL;
    if (d->c < 0)
        return LNP_RT_NONE;
    *to = *d;
    return LNP_RT_ONE;
}

#endif
