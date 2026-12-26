/* SPDX-License-Identifier: GPL-3.0-only */
/* LIVEnPERF 2.7 (Jim 2026-12-26): GLO > PLAY > NOTES, how much the unit is asked for, chosen before playing and never
 * changed by the firmware itself. The mode says how many notes may sound at once, by engine: SAFE leaves room for the
 * drums and PUNCH, NORMAL (the factory's) for the drums, MAX for nothing (as before 2.7). The effects and the stored
 * sounds are not touched; the overload's cut (voice.c shed_voice) stays behind it, the last defence.
 *
 * ALL the numbers are here, and only here: LNP_LOAD_T, an engine each row, how many notes in SAFE and in NORMAL, for the
 * FM-1 and for the SMK-37. An engine not listed: LNP_LOAD_SAFE in SAFE, all of them in NORMAL. MAX is never limited (but
 * by the engine's own .poly, as in every mode). A limit is 1..8.
 * STARTING numbers, from the loads measured on 2.6.2 (2026-12-25): to be set again on the whole 2.7.
 *
 * Several parts at once share the unit: a note of an engine limited to n takes 1/n of it (LNP_LOAD_ALL / n), so 3 of
 * J-106's 6 leave room for 4 of another's 8. With no limit in play that is the budget of NVOICE voices, as it was. */
#ifndef LNP_LOAD
#define LNP_LOAD 1                               /* 0: a port with no limits of its own yet (MAX, no NOTES on its page) */
#endif
enum { LNP_LD_NORMAL, LNP_LD_SAFE, LNP_LD_MAX, LNP_LD_N };   /* (as stored: 0 an older unit's, the factory's) */
#define LNP_LOAD_ALL 840u                        /* (divides by 1..8) */
#if LNP_LOAD
static uint8_t lnp_ld_mode = LNP_LD_NORMAL;      /* a setting of the unit (project.c midi_part) */
#if BOARD_SMK37
#define LD_ROW(e, fs, fn, ss, sn) {(e), (ss), (sn)}
#define LNP_LOAD_SAFE 5u
#else
#define LD_ROW(e, fs, fn, ss, sn) {(e), (fs), (fn)}
#define LNP_LOAD_SAFE 6u
#endif
static const struct { uint8_t eng, safe, normal; } LNP_LOAD_T[] = {
    /*      engine         FM-1: SAFE NORMAL  SMK-37: SAFE NORMAL */
    LD_ROW(ENGI_DCO,             4, 6,                3, 5),    /* J-106 */
    LD_ROW(ENGI_JU8,             6, 8,                4, 7),    /* J-8 */
    LD_ROW(ENGI_OBX,             6, 8,                5, 8),    /* J-OBX */
    LD_ROW(ENGI_POLYMOD,         4, 8,                3, 8),    /* J-PRO: not measured; the original has 5 */
    LD_ROW(ENGI_PHASE,           5, 8,                4, 8),    /* J-CZ1: not measured */
};
static uint32_t lnp_ld_lim(uint32_t e, uint32_t mode)    /* the notes engine e may sound in a mode, 1..NVOICE */
{
    uint32_t i;
    if (mode == LNP_LD_MAX)
        return NVOICE;
    for (i = 0; i < sizeof LNP_LOAD_T / sizeof LNP_LOAD_T[0]; i++)
        if (LNP_LOAD_T[i].eng == e)
            return mode == LNP_LD_SAFE ? LNP_LOAD_T[i].safe : LNP_LOAD_T[i].normal;
    return mode == LNP_LD_SAFE ? LNP_LOAD_SAFE : NVOICE;
}
#else
#define lnp_ld_mode LNP_LD_MAX
#define lnp_ld_lim(e, mode) ((void)(e), (void)(mode), NVOICE)
#endif
