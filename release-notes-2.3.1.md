**BETA TEST.** LIVEnPERF 2.3.1 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. A short update to 2.3: holding SAVE now saves what you are looking at and says what it saved and where, messages stay on screen longer, the SMK-37's GRID pads follow the screen, and MIDI ALL SOUND OFF now ends LATCH. Same data as 2.0 to 2.3: update straight from any of them, nothing to convert.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **SAVE held saves what is on the screen.** On a preset's own pages (ENV, LFO, FX, SEL, EDIT, ARP), and in BANK PRESETS with the edited preset marked, it stores the preset, then saves the bank. Everywhere else it saves the bank, as before. The message says what was saved and where.
- **Messages you can read.** Messages stay about a third longer, and questions stay until you can answer them.

## Changed
- Holding SAVE on a preset's own pages, or in BANK PRESETS with the edited preset marked:
  - A factory preset goes into the first free USER preset, and the bank's place now uses it: PRESET SAVED AS U01, then BANK SAVED.
  - A USER preset used only by this bank is updated: PRESET U01 SAVED, then BANK SAVED.
  - A USER preset that other banks also use asks first, because it changes those banks too: STORE U01: IN 3 BANKS. Press SAVE again to store it; any other control cancels.
  - With no USER preset free: NO FREE USER PRESET, then FREE ONE IN ALL PRESETS. Nothing is saved and the edit stays.
  - With nothing edited, SAVE held saves the bank: BANK SAVED.
- Holding SAVE elsewhere (STAGE, the other rows and lists, the bank's pages) saves the bank. In GLO it saves nothing and says GLO SAVES ITSELF. If a preset is edited and not stored, the unit says BANK SAVED, then PRESET NOT STORED (it used to say SAVED: PRESET UNSTORED).
- Drums: an edited grid on a USER groove that other banks also use asks first (STORE USER 1 IN 3 BANKS). With no USER groove free: NO FREE USER GROOVE, then CLEAR ONE IN GROOVE, and nothing is saved (the grid edit stays until you clear a USER groove in GROOVE and save again).
- Message times in rehearsal: 2 s (was 1.5 s), BANK SAVED included; bank changes on STAGE 2.4 s; a save's result with a USER number (PRESET U01 SAVED, GRV USER 1 + BANK SAVED) 2.5 s; questions (press SAVE again) and NOT SAVED: AGAIN TO GO 3.5 s (was 2 to 2.5 s). In SHOW, messages keep 2.3's times so they cover the drum row as little as possible.
- NOT SAVED: AGAIN TO GO can be answered only while it is on screen. Once its time is up, or another message replaces it, turning again asks again.
- A store question (STORE U01: IN 3 BANKS, STORE USER 1 IN 3 BANKS) is answered only where it was asked: after changing track, page or bank, SAVE does what it does there.
- Tapping SAVE in BANK ORDER on the bank already loaded says BANK LOADED. On NAME, KNOB 4's action now reads DONE (SAVE finishes the name). On ARP PAT with an empty pattern, SAVE says PAT EMPTY.
- Entering SHOW with a preset edited and not stored says SHOW: PRESET NOT STORED.
- SMK-37: switching to CONTROL mode with a preset edited and not stored says PRESET NOT STORED (or BANK NOT SAVED); the edit is still there back in SYNTH.
- SMK-37: on the GRID page the pads follow the screen: the top row is steps 1-8 and the bottom row steps 9-16, as in the STEPS pad mode.

- MIDI CC 120 (ALL SOUND OFF) on a channel the unit plays now also ends LATCH (with its arpeggio), KBD HOLD and the sustain, cuts the sound and sends note-offs on MIDI OUT. LATCH OFF shows on screen. The sequencer keeps playing. CC 123 (ALL NOTES OFF) keeps LATCH, as before.
- A panic on one channel now releases only what that channel plays (with MULTI on, the other channels' notes keep sounding).

## Fixed
- GLO's CLICK, TUNE and DUCK are now saved about 2 s after the last change (in 2.3 it could take about 20 s, and switching off before that lost the change).
- Closing a menu during COUNT IN, while waiting for the 1, or in SHOW no longer writes the settings at that moment; they are written once stopped.
- Editor backup (device settings): restoring now answers only after the values are written, and CLICK accepts only OFF or ON. A backup that holds the old REC value restores as OFF.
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
- An edited drum grid is kept only by holding SAVE (it becomes a USER groove). A grid not saved with SAVE held is lost at power-off.
- After updating, the WELCOME screen may show again at the first power-on. Close it as on a new unit.
- CC 120 does not stop drum hits already sounding when the drums have their own MIDI channel.
- CC 121 (Reset All Controllers) resets only the expression; pitch bend and sustain stay as they were.
- The web editor's Device tab still offers CLICK REC, which plays no click (as OFF).
- Tested through the emulator and the host test suites on all three models.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
