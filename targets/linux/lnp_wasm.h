/* SPDX-License-Identifier: GPL-3.0-only
 * fw-host: a .wasm in place of LIVEnPERF's C (lnp_wasm.c), between it and lnp_linux.c. Copyright (C) 2026 jimmhy araya. */
#ifndef LNP_WASM_H
#define LNP_WASM_H
#include "lnp_vibe_ctl.h"
#define FW_EXIT_BROKEN 70                             /* the firmware trapped, hung or could not be loaded */
#define FW_EXIT_MENU   77                             /* HOME held 1 s: another firmware is wanted */
/* lnp_wasm.c */
int fw_open(const char *path, const char *cache, int workers);   /* 0, or -1: fw_why() */
const char *fw_why(void);
int fw_flows(void);
int fw_close(void);                                   /* -1: a worker of its own does not come back */
void fw_look(vc_look *k);
/* lnp_linux.c */
void vibe_host_log(const char *s, int n);
void vibe_host_request(int what);
int vibe_host_store(int op, const char *name, int len, void *data, int n);
void fw_host_stop(int code);                          /* the host ends, the ordinary way, with this code */
int fw_host_ctlr(void);                               /* an SMK-37 or a controller by lnp_ctlr.h is there; 2: its HOME says MENU */
int fw_host_code(int code);                           /* the exit code already asked for, or this one */
int fw_host_asked(void);                              /* the power button and the signals, while it opens; 1 = to end */
void fw_host_flush(void);                             /* what the firmware wrote: on the disk (10 s at most) */
int fw_host_room(int more);                           /* (-1: a write elsewhere) 1 = the card takes it, and the firmware's own files stay within their share */
#endif
