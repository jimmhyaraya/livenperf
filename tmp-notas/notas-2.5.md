LIVEnPERF 2.5 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. Drum kits of your own, a language for the screen, a backup that carries your drum tuning, and a long list of sound fixes. Update straight from any version from 2.0 to 2.4.1: your banks, presets, grooves and settings are kept.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **Your own drum kits.** 16 places, K1 to K16. A user kit starts as a copy of a kit in the unit; each drum then takes its sound from any kit (FROM) and gets its own TUNE, DECAY and LEVEL.
- **A language for the screen.** Load it from the web editor and choose it on the new GLO page, LANGUAGE. English always stays in the unit.
- **Drum tuning travels in the backup.** The editor's backup carries each bank's drum tuning and your user kits.
- **Back where you left off.** Switched on in rehearsal, the unit opens the bank you played last.
- **No gap in USB audio when the unit saves.**

## New
- User drum kits:
  - Copy a kit while stopped, on the KIT page (3/4), with SAVE. The copy goes to a free place and your bank moves to it, sounding the same. While playing the unit says STOP TO COPY; with every place taken, 16 KITS FULL.
  - SOUND (1/2) has DRUM, FROM, TUNE and DECAY. MORE (2/2) has LEVEL (-12 to +6 dB), NAME (8 letters) and COPY or DELETE.
  - Hold SAVE to keep the kit. Autosave leaves kit edits alone, because other banks may use the kit.
  - A saved change is heard in every bank that uses the kit. The unit tells you how many: USED IN n BANKS.
  - Each bank still adds its own TUNE and DECAY on top of the kit's, as in 2.4.
  - Deleting a kit, only while stopped: its banks go back to the kit it was copied from and keep their tuning.
  - A bank that points to an empty place plays the 808 kit and shows the place as empty. User kits are not edited in SHOW.
  - In the web editor, the new KITS tab makes, edits and plays user kits, and shows which banks use each one.
- Language on screen:
  - The web editor loads one language at a time over USB, from its Device tab. Spanish is reviewed. Portuguese, Italian, French, German and Russian are drafts, not yet reviewed by native readers.
  - LANGUAGE is the last page of GLO. KNOB 1 (K5 on the SMK-37) chooses EN or the loaded language. The change shows at once and saves itself.
  - The LANGUAGE page itself is always in English.
  - Back to English without reading the screen. FM-1: press GLO, turn SELECT right to the end, turn KNOB 1 left to the end. SMK-37: press GLOBE, turn K2 right to the end, turn K5 left to the end.
  - Names of presets, banks, kits, grooves and engines, and the button names printed on the unit, are not translated.
- Backup, in the web editor: a full backup holds banks, user kits and drum tuning. Restored on another unit, the banks play as they did on the first. Restored on a unit with 2.4, a bank on a user kit goes to the factory kit it was copied from, and the editor says so.
- At power-on in rehearsal the unit returns to the last bank played, stopped. It remembers a bank after about 4 seconds on it, so stop and wait a few seconds before switching off. In SHOW it still starts on the first bank of the order.
- WHEEL: the rotary is now in stereo, and switching it off slows it down like a brake instead of stopping at once.
- GLIDE is now long enough to be heard on 14 lead presets.
- SMK-37: the volume is kept over a power-off. Set lower than about a quarter, it comes back at a quarter or at the last level kept, so the unit never starts mute.

## Changed
- SELECT (K2 and < > on the SMK-37) now turns the pages on every screen that has more than one. On the preset, bank and drum pages it was PRESETS (K3). PRESETS still picks the preset on STAGE and the row on a list; on other screens it changes nothing and shows PAGES: SELECT (PAGES: K2).
- Entering SHOW with an edited preset that is not saved: the first HOME held 3 seconds does not enter, and the unit says PRESET NOT SAVED: AGAIN. Repeat it and you are in, with SHOW: PRESET NOT STORED. Nothing is saved or lost at that moment. A user kit that is not saved follows the same gesture (KIT NOT SAVED: AGAIN).
- When the bank is not saved either, the one question adds KEEP SAVES THE BANK ONLY.
- Inside SHOW there is never a question. An unsaved preset edit keeps sounding until another bank loads; then the unit says PRESET EDIT NOT KEPT, once.
- GROOVE's STORE also writes the bank, so it comes back on the new USER groove after a power-off.
- The kit list is shorter: 18 factory kits in view (808, 909, 606, 80S, VINTAGE, TRAP, BOOMBAP, LO-FI, HOUSE, TECHNO, DISCO, JUNGLE, LATIN, CHIP, ARCADE, GLITCH, INDUSTR, JAZZ). The rest are hidden, not removed: a bank that uses one sounds the same and still shows its name. SYN1 to SYN4 show only if you changed them.
- Factory presets are dry or nearly dry, as in 2.4.1.

## Fixed
- USB audio no longer drops while the unit saves by itself. Measured on one SMK-37 Elite: 0 gaps in 104 pauses; 2.4 gave 16 in 52. On one FM-1: 0 gaps in 27 saves.
- The battery reading could stick and show the wrong level.
- A function pad could count one press twice.
- SMK-37: the pads on GRID could count a hit twice or miss a fast one.
- Web emulator: MASTER from a MIDI controller (CC 89) now changes the volume you hear, not only the screen.
- LADDER and POLYMOD no longer whistle with CUT near the top.
- PHASE: no jump when a note repeats, and the pitch bend glides smoothly.
- Clicks removed from WHEEL (key release), VOICE (TALK and vowel changes), OPS4 (INDEX), the INSERT effect, LOWCUT, OUTPUT MONO, MUTE and PUNCH.
- PUNCH ECHO keeps its time while the BPM moves. The master FILTER no longer clips a very loud mix.
- ALL PRESETS: a preset you only listened to no longer shows as an edit. USER grooves: the grid's autosave tries again after a bank is erased.

## Devices
- M-VAVE FM-1.
- M-VAVE SMK-37 Pro.
- M-VAVE SMK-37 Elite.
- VIBE FM is in production and not on sale yet. This release has no VIBE file.

## Install or update
- From 2.4 or 2.4.1: everything is kept. K1 to K16 start empty.
- From 2.3 or earlier: drum tunings made per kit in 2.3 are not carried over, as when updating to 2.4.
- **Back up before returning to 2.4.** If you made user kits, the first save in 2.4 erases them, together with the drum tuning of the banks that used them. Updating to 2.5 again does not bring them back.

## Known issues
- Checked on one unit of each model, FM-1, SMK-37 Pro and SMK-37 Elite: the web installer with everything stored kept (from 2.3.2 on the FM-1 and 2.3.1 on the Pro), playing, the last bank after a power-off, and USB audio with no gaps. On the Elite also: the volume after a power-off, soft and fast pad hits, WHEEL's stereo rotary, a user kit made in the web editor and the Spanish screen texts. Everything else was checked on a computer and in the emulator.
- A bank made before 1.1 can hold a preset of a retired engine (SYNC LEAD of the old MY ATUN bank is one). Choosing it lights the red NOT SAVED mark although nothing was edited; the preset sounds right. With it chosen, hold SAVE once to clear the mark in that bank.
- SMK-37: muting with the DRUMS pad counts as a change to the bank, so the red mark stays until you press DRUMS again or hold SAVE.
- PUNCH: a click can be heard if you let go of LOOP, STUTTER, HALF or REVERSE and start another PUNCH within 0.7 seconds.
- If a restore from a backup is cut short, some banks may play untuned. Run the restore again.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
- Quick start: https://livenperf.jimmhy.band/quick-start/
