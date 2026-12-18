/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: the user's versions of the presets and the < / > order (yei_store.c; yei_store_stub.c until
 * it lands). preset: a Yei preset number, group * 64 + bank * 8 + number (yei_panel.h YEI_GSIZE, YEI_NPRESET: A B C D
 * M P O U = groups 0..7). The panel (jr106.c) loads every preset through yei_store_load first, saves in place with
 * yei_store_save (BT tap), back to factory with yei_store_reset (SEQ REC held 2 s), RESTORE ALL (the menu) with
 * yei_store_reset_all, and steps < / > through yei_order_at(0 .. yei_order_count() - 1) (a number with nothing in
 * it is skipped). Needs core.h (preset_t). */
#pragma once
#include <stdint.h>

void yei_store_init(void);
int  yei_store_load(uint16_t preset, preset_t *out, char name[16]); /* 1 = the user's version exists (filled) */
int  yei_store_save(uint16_t preset);   /* the selected track's sound as the user's version of 'preset' */
int  yei_store_reset(uint16_t preset);  /* back to factory */
int  yei_store_reset_all(void);
int  yei_store_edited(uint16_t preset); /* 1 = has a user's version (EDITED tag) */
uint16_t yei_order_count(void); uint16_t yei_order_at(uint16_t pos); /* the < / > order; default = natural order */
int  yei_order_set(const uint16_t *list, uint16_t n);
