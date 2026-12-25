# Shared engines

One copy of each synthesizer engine, used by two firmwares: LIVEnPERF (`firmware/`) and the J Edition (`yei/firmware/`).
A fix or an optimization is made here once and both take it. Nothing in this folder may exist in two versions.

## What is here
- `je_common.h`: helpers more than one engine uses.
- `je_<engine>.c` (and its tables, `je_<engine>_tables.h`): the sound. Note on, render, block, envelopes, the names and
  ranges of the values, and the factory sounds as the engine's own values, when both firmwares can offer them.

## What stays in each firmware
Its `eng_<engine>.c` is a thin file: it maps the values, includes the shared one and fills in its own `engine_t`
(name, pages, colour, knobs, which presets it offers, level trims, conversion of older sounds).

## The contract
1. A shared file never names `P_E0`, `P_FM1_ATK`, `P_X3`... It uses its own names (`MINI_CUT`, `MINI_FATK`), and the host
   defines each one before the include. Common values both hosts have (`P_ATK`, `P_GLIDE`, `P_LEVEL`...) are used as they are.
2. No register, no screen, no storage code. State in `voice_t` (`ph`, `s`) or in the part's memory, asked for with a macro
   the host defines (`<ENG>_MEM(t)`).
3. `JE_OLD_LAW`: the J Edition builds it as 1 (sounds saved before keep their old law), LIVEnPERF as 0. All of that code is
   inside `#if JE_OLD_LAW`, and with 0 no value is spent on the mark.
4. A function only one host needs (LIVEnPERF's fader, the J Edition's panel) is behind a named `#if`, off by default.
5. Same input, same samples in both hosts: `tests/shared_*` renders the same sound in each and compares.
6. The block's values (coefficients, increments, drive) are worked out together before the sample loop, so a target with
   more CPU can put a finer loop in its place.
