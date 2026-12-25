/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
 * Yei Edition: transparent preset editing, the storage side (yei_store.c; flash layout: yei/YEI-STORAGE.txt).
 *
 * "The user's version of preset N": any preset number 0..YEI_PRESET_MAX-1 (factory or not) may hold one edited
 * sound, kept in its own log-structured flash area (SMK-37: 0xB1000..0xBAFFF), linked to N. Opening N loads that
 * version if there is one (yei_store_apply), "back to factory" deletes it. The < / > order is a separate table of
 * preset numbers (yei_order_*), set by the web editor; moving a preset never breaks its link.
 *
 * Included early (jr106.c, before storage.c and upreset.c): declarations only. The unity build compiles
 * yei_store.c at the end of upreset.c. */
#pragma once
#include <stdint.h>

#define YEI_PRESET_MAX 1024u             /* preset numbers 0..1023 (the store's key space; J-8's J 832..895, room for
                                          * two more groups; 832 before; 0.5: J-TAPE's T (the order's
                                          * chunks 9: a stored order of 8 reads as before); 704 before J-BEAT's R (the
                                          * order's chunks the same, 8); 0.4: 576 before J-CZ1's Z and
                                          * J-B3's H, after U; 512 before J-C80's group E: the
                                          * flash layout is the same, format 1) */
#ifndef YEI_NPRESETS
#define YEI_NPRESETS 256u                /* the presets the firmware has (the panel defines it before this header:
                                          * factory + the synths' groups (+ U, if the panel numbers U as presets));
                                          * the default order is 0..YEI_NPRESETS-1 */
#endif
/* (Yei 0.3.1, JJ) the natural (factory) order: each synth's list as the player numbers it. J-MINI (group M, 4) and
 * J-PRO (group P, 5) have INIT at their 4th / 5th place (LIVEnPERF's: the sounds added after it); it goes to their
 * 24th, the ones after it one up. The keys (the user's versions) stay: only the order and the numbers shown move.
 * yei_nat_at(k): the preset at natural place k; yei_nat_pos(p): preset p's natural place (the same space 0..575) */
#define YEI_NAT_N 24u
/* (0.6.9, JJ) J-PRO: the original's programs first, 1 .. YEI_NAT_P5 (the presets YEI_NAT_N .. of its table, added after
 * its own); then its own 24 as before, INIT last. The keys stay, so what was saved or made a favourite is the same sound */
#define YEI_NAT_P5 35u
static inline uint32_t yei_nat_init(uint32_t g) { return g == 4u ? 3u : g == 5u ? 4u : 0xFFu; }
static inline uint32_t yei_nat_own(uint32_t i, uint32_t n)        /* place n of a list of 24 -> its preset */
{
    return n < i ? n : n == YEI_NAT_N - 1u ? i : n + 1u;
}
static inline uint32_t yei_nat_ownp(uint32_t i, uint32_t n)       /* .. and back */
{
    return n < i ? n : n == i ? YEI_NAT_N - 1u : n - 1u;
}
static inline uint16_t yei_nat_at(uint32_t k)
{
    uint32_t g = k / 64u, n = k % 64u, i = yei_nat_init(g);
    if (g == 5u && n < YEI_NAT_P5 + YEI_NAT_N)
        return (uint16_t)(g * 64u + (n < YEI_NAT_P5 ? YEI_NAT_N + n : yei_nat_own(i, n - YEI_NAT_P5)));
    if (i == 0xFFu || n >= YEI_NAT_N)
        return (uint16_t)k;
    return (uint16_t)(g * 64u + yei_nat_own(i, n));
}
static inline uint16_t yei_nat_pos(uint32_t p)
{
    uint32_t g = p / 64u, n = p % 64u, i = yei_nat_init(g);
    if (g == 5u && n < YEI_NAT_P5 + YEI_NAT_N)
        return (uint16_t)(g * 64u + (n >= YEI_NAT_N ? n - YEI_NAT_N : YEI_NAT_P5 + yei_nat_ownp(i, n)));
    if (i == 0xFFu || n >= YEI_NAT_N)
        return (uint16_t)p;
    return (uint16_t)(g * 64u + yei_nat_ownp(i, n));
}
#define YEI_STORE_MAX 128u               /* edited presets (user's versions) the store holds at most */

/* save / reset results (> 0: YEI_LATER, quiet.c: a panel's save over a sound, in RAM, in the flash once it is quiet) */
#define YEI_OK 0
#define YEI_EFULL (-1)                   /* 128 user's versions already (save) */
#define YEI_EFLASH (-2)                  /* a flash error, or no store on this build (nothing changed in RAM) */
#define YEI_EBUSY (-3)                   /* the transport runs (a flash erase would silence the audio): stop first */
#define YEI_EARG (-4)                    /* preset number out of range, bad list */

void yei_store_init(void);                                       /* at boot, after storage init (idempotent; upreset.c
                                                                  * up_boot calls it) */
void yei_mix_poll(void);                                         /* every pass: J-CZ1's TONE MIX, its second sound read */
int yei_store_idle(void);                                        /* YEI-G-05: main loop, while nothing sounds and
                                                                  * the transport is stopped: a free sector erased
                                                                  * ahead of the saves (one a call); 1 = erased */
int yei_store_load(uint16_t preset, preset_t *out, char name[16]);   /* 1 = the user's version of 'preset' exists:
                                                                  * *out its factory-format summary (out->name = name),
                                                                  * name its stored name (<= 12 chars) */
int yei_store_apply(uint16_t preset);                            /* the user's version -> the selected track's sound
                                                                  * (engine, every parameter but the track's own, as
                                                                  * upreset.c up_load): 0 ok, 1 none. t->preset and
                                                                  * the steps are left as they are; t->user = 0 */
int yei_store_save(uint16_t preset);                             /* the selected track's sound as the user's version
                                                                  * of 'preset' (name kept if one exists, else
                                                                  * "PRESET nnn"); 0 ok, < 0 YEI_E* */
int yei_store_save_named(uint16_t preset, const char *name);     /* the same with its name (<= 12 printable chars;
                                                                  * 0 or "": as yei_store_save) */
int yei_store_reset(uint16_t preset);                            /* back to factory: 0 ok (also: nothing to delete) */
int yei_store_reset_all(void);                                   /* every preset back to factory (the order stays) */
int yei_store_edited(uint16_t preset);                           /* 1 = a user's version exists */
uint16_t yei_store_count(void);                                  /* user's versions stored */
extern uint8_t yei_store_gen;                                    /* +1 on every change (save, reset, order, editor) */

uint16_t yei_order_count(void);                                  /* = YEI_NPRESETS */
uint16_t yei_order_at(uint16_t pos);                             /* the preset at position pos (< / >) */
uint16_t yei_order_pos(uint16_t preset);                         /* its position (YEI_NPRESETS if none) */
int yei_order_set(const uint16_t *list, uint16_t n);             /* the order (n = 0: back to 0..N-1); presets
                                                                  * missing from the list follow it in natural order.
                                                                  * 0 ok, < 0 YEI_E* (duplicates, >= YEI_NPRESETS) */
int yei_order_custom(void);                                      /* 1 = a stored order is in use */
