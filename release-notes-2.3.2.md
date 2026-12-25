**BETA TEST.** LIVEnPERF 2.3.2 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. A small update to 2.3.1: the FM-1 package's update loader now has LIVEnPERF's own number, and a few save details are cleaner. Same data as 2.0 to 2.3.1: update straight from any of them, nothing to convert.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Changed
- FM-1: the update loader inside the package now identifies itself as `ota-FM-1_567232` (LIVEnPERF's own number, the same as the firmware's), instead of `ota-FM-1_900`, the number LIVEnPERF inherited from Felucca and that other firmwares also use. Nothing changes for you: the web installer and `fm1_install.py` accept both, so updating from 2.3.1 or resuming a cut install works as before. The SMK-37 Pro and Elite are unchanged.
- Holding SAVE: the message stays on screen while SAVE is held, and then for its full time after you release it. When there are two messages (what was saved, then where), the second follows after the first.

## Fixed
- Entering SHOW with GLO or SAVE after emptying the drum grid saves the bank and enters SHOW with the bank's saved groove back on the grid, so SHOW plays the groove it names. The screen says EMPTY GRID NOT SAVED. If the edited grid cannot be saved (no free USER groove, or the write fails), the unit says so and stays at the question, as before.
- If saving GLO's CLICK, TUNE or DUCK fails, the unit tries again with the regular autosave instead of every second.

## Devices
- M-VAVE FM-1: `livenperf-fm1-2.3.2.fwsc`.
- M-VAVE SMK-37 Pro: `livenperf-smk37-2.3.2.fwsc`.
- M-VAVE SMK-37 Elite: `livenperf-smk37-elite-2.3.2.fwsc`.

## Install or update
- Same data as 2.0 to 2.3.1: update directly, nothing to convert. Your banks, presets, grooves and settings are kept.
- Use the web installer at https://livenperf.jimmhy.band/install/ once it lists 2.3.2. An older copy of the installer does not know the new loader name and would stop at the loader step. Keep the unit connected directly to the computer until the install ends.
- Going back to 2.2: if any drum kit has TUNE or DECAY set, 2.2 resets the synth drum kits and the MIDI settings to factory. Back up before returning to 2.2.

## Known issues
- An edited drum grid is kept only by holding SAVE (it becomes a USER groove). A grid not saved with SAVE held is lost at power-off.
- After updating, the WELCOME screen may show again at the first power-on. Close it as on a new unit.
- SMK-37: tapping PARA in ALL PRESETS may not open PUT IN on screen.
- CC 120 does not stop drum hits already sounding when the drums have their own MIDI channel.
- CC 121 (Reset All Controllers) resets only the expression; pitch bend and sustain stay as they were.
- The web editor's Device tab still offers CLICK REC, which plays no click (as OFF).
- Tested through the emulator and the host test suites on all three models.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
