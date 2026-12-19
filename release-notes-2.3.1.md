**BETA TEST.** LIVEnPERF 2.3.1 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. A short update to 2.3: holding SAVE now saves what you are looking at and says what it saved and where, messages stay on screen longer, and the SMK-37's GRID pads follow the screen. Same data as 2.0 to 2.3: update straight from any of them, nothing to convert.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **SAVE held saves what is on the screen.** On a preset's own pages (ENV, LFO, FX, SEL, EDIT, ARP) it stores the preset, then saves the bank. Everywhere else it saves the bank, as before. The message says what was saved and where.
- **Messages you can read.** Messages stay about a third longer, and questions stay until you can answer them.

## Changed
- Holding SAVE on a preset's own pages, with the preset edited:
  - A factory preset goes into the first free USER preset, and the bank's place now uses it: PRESET SAVED AS U01, then BANK SAVED.
  - A USER preset used only by this bank is updated: PRESET U01 SAVED, then BANK SAVED.
  - A USER preset that other banks also use asks first, because it changes those banks too: STORE U01: IN 3 BANKS. Press SAVE again to store it; any other control cancels.
  - With no USER preset free: NO FREE USER PRESET, then FREE ONE IN ALL PRESETS. Nothing is saved and the edit stays.
  - With nothing edited, SAVE held saves the bank: BANK SAVED.
- Holding SAVE elsewhere (STAGE, the lists, the bank's pages) saves the bank. If a preset is edited and not stored, the unit says BANK SAVED, then PRESET NOT STORED (it used to say SAVED: PRESET UNSTORED).
- Drums: an edited grid on a USER groove that other banks also use asks first (STORE USER 1 IN 3 BANKS). With no USER groove free: NO FREE USER GROOVE, then CLEAR ONE IN GROOVE, and nothing is saved (the grid edit stays until you clear a USER groove in GROOVE and save again).
- Message times: 2 s (was 1.5 s); bank changes on STAGE 2.4 s; a save's result 2.5 s; questions (press SAVE again) and NOT SAVED: AGAIN TO GO 3.5 s (was 2 to 2.5 s), and you can answer them for as long as they show.
- SMK-37: on the GRID page the pads follow the screen: the top row is steps 1-8 and the bottom row steps 9-16, as in the STEPS pad mode.

## Fixed
- Entering SHOW with GLO while the drum grid is edited and no USER groove is free now says NO FREE USER GROOVE and stays on the question, so the grid is not lost.

## Devices
- M-VAVE FM-1: `livenperf-fm1-2.3.1.fwsc`.
- M-VAVE SMK-37 Pro: `livenperf-smk37-2.3.1.fwsc`.
- M-VAVE SMK-37 Elite: `livenperf-smk37-elite-2.3.1.fwsc`.

## Install or update
- Same data as 2.0 to 2.3: update directly, nothing to convert. Your banks, presets, grooves and settings are kept.
- Going back to 2.2: if any drum kit has TUNE or DECAY set, 2.2 resets the synth drum kits and the MIDI settings to factory. Back up before returning to 2.2.
- Web installer: https://livenperf.jimmhy.band/install/. Keep the unit connected directly to the computer until the install ends.

## Known issues
- See the 2.3 notes.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
