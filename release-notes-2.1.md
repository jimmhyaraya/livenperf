**BETA TEST.** LIVEnPERF 2.1 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. The headline: navigation with the presets first. SAVE on STAGE now opens every preset. Same data as 2.0 and 2.0.1: update straight from either, nothing to convert. Coming from 1.x, read the 2.0 notes first (back up the unit).

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## What is new
- One word for each thing, everywhere on the unit: PRESET (was sound), BANK (was song; a bank can be a song) and BANK LIST (was setlist). The pages are PRESETS, BANKS, BANK LIST, PLACES and BANK, and a bank without a name shows its slot, B01, B02… (was S01). The pedal and remote actions are BANK-, BANK+, PRST- and PRST+, with the same codes as before, so your pedal and remote mappings still work. The SMK-37 pad modes are STAGE, PLAY, PRESETS, BANKS and ENGINE. GLO > SETUP no longer has NAMES (songs or banks).
- STAGE shows the preset that plays in big letters, in rehearsal and in SHOW. The PRESETS wheel (SMK-37: K3): one step plays the next preset, a second step right after shows the list, and the big view comes back 1 s later. SELECT (SMK-37: K2) now changes the bank directly in rehearsal, in BANK LIST order, with no list in between. While playing, the next bank is cued, as with the pedal.
- SAVE on STAGE opens three lists side by side:
  - PRESETS: every preset. KNOB 1 plays each one as you scroll, KNOB 2 filters by TYPE (ALL, USER, BASS, KEYS… and FAV last) and KNOB 3 by engine. SAVE is PUT IN BANK. HOME gives back the preset you had before.
  - BANKS: SAVE opens the bank and its pages: PLACES, BANK, NAME, DRUMS, LAYER, MIX.
  - BANK LIST: SAVE loads the bank and the list stays on screen (KNOB 4: LOAD, REMOVE). The list opens on the place that is playing.

  On the lists, the PRESETS wheel (SMK-37: K3) moves through the rows, and SELECT (SMK-37: K2 or < >) switches between the lists. SAVE on STAGE opens the list you used last. Holding EDIT for 1 s is no longer the way to the presets. It still opens PRESETS, but SAVE is the way the unit shows.
- NOT SAVED: AGAIN TO GO now also appears in rehearsal when a bank change would lose a preset you edited but did not store. This covers SELECT, the pedal and the remote, a PC message, and BANKS or BANK LIST. While a bank plays, a cued bank that would lose an edit is not loaded: the cue is cancelled and the unit says NOT SAVED: AGAIN TO GO, so cueing it again goes. SHOW never asks and never writes. As in 2.0, a tempo set with ALGORITHM or TAP lasts only until you change bank, unless you SAVE it. The tempo on the BANK page is part of the bank and is kept by itself.
- PLACES > STORE of an edited preset now keeps the edit as a USER sound (the unit says PRESET STORED IN U07, for example). A factory preset gets a new USER slot. A USER sound is updated in its own slot, so the change reaches every bank that uses it: when other banks use it, the question says so first (STORE U12: IN 3 BANKS). With no slot free, the unit says USER FULL. When you store onto another place, that place becomes the one the bank starts on.
- SMK-37: TAP TEMPO is now on a pad in the STAGE pad mode: the 3rd pad of the bottom row, blinking with the beat. It was STOP ▶, which is still on the BANKS pad mode, the pedal and the remote. In SHOW a tapped tempo is never written.
- Help lines: in rehearsal STAGE's bottom line says SAVE: ALL PRESETS. In SHOW it says HOME: BANK LIST (SMK-37: PATCH: BANK LIST). The tips and the first-power-on guide use the new words and gestures.
- The boot screen no longer has the credit line. The credits are in GLO > INFO and the documentation.

## Fixed
- After NOT SAVED from SELECT (SMK-37: K2) on STAGE, any other control now cancels the question. Only another turn of the same knob changes the bank.
- Leaving PRESETS any way other than SAVE (ENV, EDIT, FX, SEQ, GLO) now gives back the preset you had before. If you opened PRESETS and changed nothing, nothing is written to memory.
- An edited preset lost with a bank change no longer counts as unsaved in every bank after it.
- HOME held 3 s on PRESETS while trying a preset now goes to SHOW without asking NOT SAVED.
- SMK-37: picking a place with the pads on PRESETS now plays the preset shown on STAGE. Before, STAGE could show one preset and play another, and SAVE held could store the wrong one.
- BANKS keeps its row when you come back with HOME from a preset's page.
- A preset's page opened from GLO goes back to GLO with HOME.
- On GROOVE, GRID, KIT and DRUM, SELECT does nothing. HOME goes back to where SEQ was pressed.
- On BANKS and BANK LIST, NOT SAVED belongs to its row: another row, a knob, another button or a key cancels the question, and only SAVE again loads the bank.
- ALGORITHM (SMK-37: K4) does nothing on the three lists and on PUT IN BANK's places. It used to move the row.
- PLACES > INIT acts on the highlighted place, like STORE and CLEAR. An empty place says EMPTY PLACE.
- TYPE on PRESETS shows ---- only while a USER preset has no type.
- SHOW's BANK LIST with no banks says THE LIST IS EMPTY, and STAGE's band says NOT IN THE LIST or THE LIST IS EMPTY instead of staying blank.
- A sample's NOT INSTALLED notice goes away with its row.
- Shorter names that fit: engine names in six letters (POLYMD, STRNGS, SUPSAW), the pedal's DRMUTE and ALLMUT, the slicer's REPT, GRID's and DRUM's first column says DRUM.
- Messages stay on their own page and are gone when the page changes. MIX's first column shows the place (1/15), not a cut name. The FM-1's knobs tip fits the screen.

## For editor and app developers
- INFO has one more byte at the end: LIVEnPERF's version, major × 10 + minor (21 = 2.1). Editors that ignore extra bytes keep working.
- The screen names follow the new words (PRESETS, BANKS, BANK LIST, PLACES, BANK, SHOW BANK LIST, DRUMS (was PART DRUMS)). A backup's NAMES object (96) is still accepted but changes nothing: it always reads back as BANKS (4E 01 00 00), so a check after restoring a 2.0.x backup must not count it as a difference.

## Good to know
- Data and backups made with 2.1 always carry the BANKS names setting (backup object 96, NAMES). A unit still on 2.0.x that receives them starts with the BANKS names. 2.1 itself no longer has that option.
- On a unit as new, the SAVE: ALL PRESETS line under the tips is remembered as seen only until the unit is switched off. It can show again after a restart, until PRESETS is opened.

## Known issues
- A manual SAVE can cut the audio for about 0.1 s (cleanly, no click).
- The ACID engine fix is not in this version.
- Tested through the emulator and the host test suites on all three models.

## Files
`livenperf-fm1-2.1.fwsc` (FM-1; up to 2.0.1 the FM-1's file was named `felucca-X.Y.fwsc`), `livenperf-smk37-2.1.fwsc` (SMK-37 Pro), `livenperf-smk37-elite-2.1.fwsc` (SMK-37 Elite). Check them against `SHA256SUMS.txt`. Use the package of your own model only.
