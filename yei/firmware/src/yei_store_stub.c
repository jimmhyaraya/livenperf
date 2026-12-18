/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Fabio Lopes Music (FLM Firmware Lab)
 * LIVEnPERF Yei Edition: TEMPORARY stand-in for yei_store.c (the storage agent's), so the panel builds and runs
 * alone. Delete it when yei_store.c lands. Nothing is stored: no user's version ever loads; only the EDITED marks are
 * kept in RAM (so the panel's SAVE / back to factory / RESTORE ALL show what they do). Return values as the real
 * one's: 1 = done / exists, 0 = not. The order: the natural one (every preset number, 0 .. YEI_NPRESET - 1). */
static uint8_t yei_stub_ed[YEI_NPRESET / 8u];

void yei_store_init(void) {}
int yei_store_load(uint16_t preset, preset_t *out, char name[16])
{
    (void)preset, (void)out, (void)name;
    return 0;
}
int yei_store_save(uint16_t preset)
{
    if (preset >= YEI_NPRESET)
        return 0;
    yei_stub_ed[preset / 8u] |= (uint8_t)(1u << (preset % 8u));
    return 1;
}
int yei_store_reset(uint16_t preset)
{
    if (preset >= YEI_NPRESET)
        return 0;
    yei_stub_ed[preset / 8u] &= (uint8_t)~(1u << (preset % 8u));
    return 1;
}
int yei_store_reset_all(void)
{
    uint32_t i;
    for (i = 0; i < sizeof yei_stub_ed; i++)
        yei_stub_ed[i] = 0;
    return 1;
}
int yei_store_edited(uint16_t preset)
{
    return preset < YEI_NPRESET && (yei_stub_ed[preset / 8u] >> (preset % 8u) & 1u);
}
uint16_t yei_order_count(void) { return (uint16_t)YEI_NPRESET; }
uint16_t yei_order_at(uint16_t pos) { return pos < YEI_NPRESET ? pos : (uint16_t)YEI_NONE; }
int yei_order_set(const uint16_t *list, uint16_t n)
{
    (void)list, (void)n;
    return 0;
}
