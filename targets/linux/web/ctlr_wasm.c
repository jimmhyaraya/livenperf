/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya */
/* lnp_ctlr.h alone as a .wasm, for the page that runs LIVEnPERF with a controller in Chrome, without the box
 * (targets/linux/web/page.html; built by tools/build_ctlr_page.sh). The same layer and the same profile as lnp-host's:
 * the page only carries bytes between Web MIDI, this and the firmware. */
#include "../lnp_ctlr.h"
#define IMP(n) __attribute__((import_module("env"), import_name(#n)))
#define EXP(n) __attribute__((export_name(#n)))
IMP(dev) void js_dev(int role, const uint8_t *b, int n);
IMP(fw) void js_fw(const uint8_t *b, int n);

static ctlr C;
static uint8_t buf[4096];                                 /* a message on its way in */
static void to_dev(void *u, int role, const uint8_t *b, int n) { (void)u; js_dev(role, b, n); }
static void to_fw(void *u, const uint8_t *b, int n) { (void)u; js_fw(b, n); }

EXP(cw_buf) uint8_t *cw_buf(void) { return buf; }
EXP(cw_open) void cw_open(int opt, int light, uint32_t ms)
{
    C.dev = to_dev, C.fw = to_fw, C.opt = opt, C.light = light;
    ctlr_open(&C, &ctlr_launchkey_mk4, ms);
}
EXP(cw_close) void cw_close(int unplugged) { ctlr_close(&C, unplugged); }
EXP(cw_dev) void cw_dev(int role, int n) { if (n > 0 && n <= (int)sizeof buf) ctlr_dev_in(&C, role, buf, n); }
EXP(cw_fw) int cw_fw(int n) { return n > 0 && n <= (int)sizeof buf ? ctlr_fw_in(&C, buf, n) : 0; }
EXP(cw_tick) void cw_tick(uint32_t ms) { ctlr_tick(&C, ms); }
EXP(cw_build) int cw_build(void) { return C.build; }        /* the keyboard's own firmware; 0: it has not said */
EXP(cw_old) int cw_old(void) { return C.old; }
EXP(cw_hosted) int cw_hosted(void) { return C.hosted; }
