**BETA TEST.** LIVEnPERF 2.2 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. 2.1 was an internal build and was never published, so these notes cover everything since 2.0.1. The headline: SAVE on STAGE opens the presets of the bank you play, STAGE reads at 1 metre, and moving a control live no longer clicks. Same data as 2.0 and 2.0.1: update straight from either, nothing to convert. Coming from 1.x, read the 2.0 notes first (back up the unit).

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## What is new
- One word for each thing, everywhere on the unit: PRESET (was sound), BANK (was song; a bank can be a song) and BANK ORDER (was setlist). A bank without a name shows its slot, B01, B02… (was S01). The pedal and remote actions are BANK-, BANK+, PRST- and PRST+, with the same codes as before, so your pedal and remote mappings still work. The SMK-37 pad modes are STAGE, PLAY, PRESETS, BANKS and ENGINE. GLO > SETUP no longer has NAMES (songs or banks).
- SAVE on STAGE always opens BANK PRESETS: the 16 places of the bank that is loaded, with the cursor on the preset that plays. SAVE again edits that preset. So SAVE, SAVE takes you from STAGE to the sound you hear. SAVE on STAGE does not go back to the list you used last.
- The lists have four pages. SELECT (SMK-37: K2 or < >) walks them, and the PRESETS wheel (SMK-37: K3) moves through the rows:
  - BANK PRESETS 1/4: the loaded bank's places (was SOUNDS 1/2). STORE, CLEAR and INIT act on the highlighted place.
  - BANKS 2/4: every bank (was SONGS). SAVE loads the bank and opens its pages: BANK, NAME, DRUMS, LAYER, MIX.
  - ALL PRESETS 3/4: every preset on the unit (was SOUNDS 2/2 on screen, BROWSE in the 2.0.1 manual). KNOB 1 plays each one as you scroll, KNOB 2 filters by TYPE (ALL, USER, BASS, KEYS… and FAV last) and KNOB 3 by engine. SAVE is PUT IN BANK. HOME gives back the preset you had before.
  - BANK ORDER 4/4: the show's order of banks (was SETLIST). SAVE loads the bank and the list stays on screen (KNOB 4: LOAD, REMOVE). The list opens on the place that is playing.
- New STAGE screen, readable at 1 metre (FM-1 and SMK-37). The bank's name is large, in the bank's own colour. The preset that plays is in large black letters on an amber band, with its engine and the next preset small under it. The four STAGE knobs (FILTER, SPACE, DUST, PUNCH) sit right under the preset, with their labels and bars. One line shows the previous and the next bank in their colours (FIRST BANK and LAST BANK at the ends). The tempo is in white. The bulb line with the tips is gone: one help line at the bottom says what fits the moment. The drums row shows only a green triangle while the drums play. The presets list and SHOW use the same style. SHOW shows PCH, DRP and LAT as three large boxes, lit when on. SMK-37: a permanent PADS indicator shows the pad mode (STAGE, PLAY, PRESETS, BANKS, ENGINE).
- STAGE's PRESETS wheel (SMK-37: K3): each of the first three steps in a row plays the next preset. The fourth step in a row shows the list, and the big view comes back 1 s later. SELECT (SMK-37: K2) changes the bank directly in rehearsal, in BANK ORDER, with no list in between. While playing, the next bank is cued, as with the pedal.
- No clicks when you change things live. The sends (reverb, delay, chorus), SPACE, DUST, FILTER (STAGE and track), the drums' level, pan and sends, the delay's level and repeats, the USB audio mute and the FLANGER punch now glide instead of jumping. So do every engine's own knobs under a held note (including DRIVE, the filter TYPE and the ENV / LFO amounts), the reverb's SIZE and DAMP, the chorus DEPTH, an edited preset given back, and a bank change with the STAGE knobs up.
- NOT SAVED: AGAIN TO GO now also appears in rehearsal when a bank change would lose a preset you edited but did not store. This covers SELECT, the pedal and the remote, a PC message, and BANKS or BANK ORDER. While a bank plays, a cued bank that would lose an edit is not loaded: the cue is cancelled and the unit says NOT SAVED: AGAIN TO GO, so cueing it again goes. SHOW never asks and never writes. As in 2.0, a tempo set with ALGORITHM or TAP lasts only until you change bank, unless you SAVE it. The tempo on the BANK page is part of the bank and is kept by itself.
- BANK PRESETS > STORE of an edited preset now keeps the edit as a USER sound (the unit says PRESET STORED IN U07, for example). A factory preset gets a new USER slot. A USER sound is updated in its own slot, so the change reaches every bank that uses it: when other banks use it, the question says so first (STORE U12: IN 3 BANKS). With no slot free, the unit says USER FULL. When you store onto another place, that place becomes the one the bank starts on.
- SMK-37: TAP TEMPO is now on a pad in the STAGE pad mode: the 3rd pad of the bottom row, blinking with the beat. It was STOP ▶, which is still on the BANKS pad mode, the pedal and the remote. In SHOW a tapped tempo is never written.
- Help lines: in rehearsal STAGE's bottom line says SAVE: BANK PRESETS. In SHOW it says HOME: BANK ORDER (SMK-37: PATCH: BANK ORDER). The first-power-on guide uses the new words and gestures.
- The boot screen no longer has the credit line. The credits are in GLO > INFO and the documentation.

## Fixed
- NOT SAVED: AGAIN TO GO is cancelled by any other control: another knob, button or key, a pedal (TAP, LATCH, PUNCH, DR MUTE), the SMK-37's TAP pad or a MIDI note the unit plays. Only the same control again, for the same bank, goes. On BANKS and BANK ORDER the question belongs to its row: only SAVE again on that row loads the bank.
- Leaving ALL PRESETS any way other than SAVE (ENV, EDIT, FX, SEQ, GLO) now gives back the preset you had before. If you opened ALL PRESETS and changed nothing, nothing is written to memory.
- Loading a bank while playing, counting in or in SHOW no longer writes to memory. The parts you edited in up to four banks wait and are saved after you stop (after you leave SHOW). A fifth bank in the same take keeps only the newest four and says STOP TO KEEP PARTS. Switch off only after stopping, or those edits are lost.
- An edited preset lost with a bank change no longer counts as unsaved in every bank after it.
- HOME held 3 s on ALL PRESETS while trying a preset now goes to SHOW without asking NOT SAVED.
- SMK-37: picking a place with the pads in the PRESETS pad mode now plays the preset shown on STAGE. Before, STAGE could show one preset and play another, and SAVE held could store the wrong one.
- ALGORITHM (SMK-37: K4) does nothing on the four lists, on PUT IN BANK's places and on GLO's PEDAL MAP and REMOTE MAP. It used to move the row.
- TYPE on ALL PRESETS stops at ALL and at FAV instead of wrapping around. It shows ---- only while a USER preset has no type.
- ALL PRESETS no longer covers its footer with an ENGINE notice when a preset of another engine plays: the ENGINE column beside the row already names it.
- The NOT PUT IN BANK notice goes away with the next control.
- One wording for an edit you did not store: SAVED: PRESET UNSTORED, SHOW: PRESET UNSTORED and LOST: PRESET UNSTORED.
- BANKS keeps its row when you come back with HOME from a preset's page.
- A preset's page opened from GLO goes back to GLO with HOME.
- On GROOVE, GRID, KIT and DRUM, SELECT does nothing. HOME goes back to where SEQ was pressed.
- BANK PRESETS > INIT acts on the highlighted place, like STORE and CLEAR. An empty place says EMPTY PLACE.
- SHOW's BANK ORDER with no banks says THE LIST IS EMPTY, and STAGE's bank line says THE LIST IS EMPTY. A bank that is not in BANK ORDER shows the banks around the place it left.
- A sample's NOT INSTALLED notice goes away with its row.
- Shorter names that fit: engine names in six letters (POLYMD, STRNGS, SUPSAW), the pedal's DRMUTE and ALLMUT, the slicer's REPT, GRID's and DRUM's first column says DRUM.
- Messages stay on their own page and are gone when the page changes. MIX's first column shows the place (1/15), not a cut name.

## For editor and app developers
- INFO has one more byte at the end: LIVEnPERF's version, major × 10 + minor (22 = 2.2; 21 was the internal 2.1). A development build adds 100 (122). Editors that ignore extra bytes keep working.
- The screen names follow the new words: BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER (level 1), then BANK, NAME, DRUMS, LAYER, MIX (a bank's pages). Match them by text and keep the old ones for older units. See `web/editor/PROTOCOL.txt`.
- A backup's NAMES object (96) is still accepted but changes nothing.

## Good to know
- Data and backups made with 2.2 always carry the BANKS names setting (backup object 96, NAMES). A unit still on 2.0.x that receives them starts with the BANKS names. 2.2 itself no longer has that option.
- Holding EDIT for 1 s is no longer the way to the presets. SAVE on STAGE is the way the unit shows.

## Known issues
- A manual SAVE can cut the audio for about 0.1 s (cleanly, no click).
- The ACID engine fix is not in this version.
- Tested on the SMK-37 Elite (2.1 build) and through the emulator and the host test suites on all three models.

## Files
`livenperf-fm1-2.2.fwsc` (FM-1; up to 2.0.1 the FM-1's file was named `felucca-X.Y.fwsc`), `livenperf-smk37-2.2.fwsc` (SMK-37 Pro), `livenperf-smk37-elite-2.2.fwsc` (SMK-37 Elite). Check them against `SHA256SUMS.txt`. Use the package of your own model only.
