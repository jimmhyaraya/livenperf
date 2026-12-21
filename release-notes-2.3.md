**BETA TEST.** LIVEnPERF 2.3 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. These notes cover everything since 2.2. A new unit now comes with three example banks ready to play, GLO is a set of pages you walk with the wheels, the unit answers a DAW's MIDI panic, and a full backup in the editor now keeps GLO's click, tuning and ducking. The drum pages are simpler: choosing a groove loads it, and each kit keeps its own tuning. Same data as 2.0, 2.0.1 and 2.2: update straight from any of them, nothing to convert, and your banks stay as they are. Coming from 1.x, read the 2.0 notes first (back up the unit).

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **Three example banks on a new unit.** A first installation brings MYGIRLS (pop, 104 BPM), MYATUN (rock, 100 BPM) and MYMILA (funk, 112 BPM) in the bank order, each with 15 presets of its own and its drums on: press PLAY and it plays.
- **Drums in fewer steps.** On GROOVE, choosing a groove loads it into the bank: what you see is what plays. SAVE held keeps an edited groove and the bank in one go. Each kit keeps its own TUNE and DECAY, and KIT and DRUM show the kit's name.
- **GLO, page by page.** In GLO the wheels only turn the page; a setting changes only with the knob under it, and GLO keeps what you set by itself.

## New
- Example banks: MYGIRLS (POP groove on the DISCO kit; DIGI PIANO, SOFT STR, DCO BASS among its presets), MYATUN (ROCK on the 80S kit; TINE EP, WARM PAD, SUB BASS) and MYMILA (FUNK on the VINTAGE kit; DIRTY B3, MINI LEAD, SLAP BASS). All in C major, no preset repeated between them. The unit starts on MYGIRLS. They are written only on a unit with nothing stored: an update never adds them and never touches your banks.
- MIDI panic: on a channel the unit plays, CC 123 (All Notes Off) ends the notes held by MIDI (the sustain pedal still holds them, as in the MIDI standard), and CC 120 (All Sound Off) also lets the sustain go and fades those voices out at once. A DAW's panic button now clears a hanging note.
- Full backup in the editor: the backup now includes GLO's CLICK, TUNE and DUCK, which earlier backups left out.
- Drums, redesigned (GROOVE, GRID, KIT, DRUM):
  - GROOVE shows the bank's own drums: OFF, KEYS (drums on, no groove: they play only from the pads, the keys on the drum pages or the drums' MIDI channel) or one of the 30 grooves. KNOB 1 loads the groove into the bank at once; there is no LOAD and no audition any more. A bank without a groove no longer shows a groove that does not play.
  - GRID's title is the bank's groove (GRV 4/30 BALAD). With OFF or KEYS there is no grid to edit: the page says DRUMS OFF or KEYS: NO GROOVE PLAYS and KNOB 1 ON GROOVE: PICK ONE.
  - An edited groove says EDITED in its title. SAVE held on any drum page stores it as a USER groove (a factory groove takes the first free USER, a USER groove is updated in place), points the bank to it and saves the bank: GRV USER 2 + BANK SAVED. With no USER free the unit says NO FREE USER GROOVE, saves the bank and keeps the edit playing.
  - Changing the groove while the grid is edited asks NOT SAVED: AGAIN TO GO.
  - GROOVE's KNOB 4 offers STORE and CLEAR only (ENTER and LOAD are gone); KNOB 2 picks the USER groove. STORE over a full USER and CLEAR ask for SAVE twice.
  - SEQ on a drum page goes to the next one, round: GROOVE, GRID, KIT, DRUM, GROOVE. HOME goes back to where the drums were opened (STAGE, a list, a bank page, a preset page or DRUMS 3/5).
  - KIT's top line names the kit (KIT 9  80S), DRUM's the drum and the kit (KICK - 80S). Drums with TUNE or DECAY moved are marked on DRUM.
  - TUNE and DECAY belong to the kit: every bank that uses that kit sounds the same, and changing kit gives that kit's values. The unit remembers 16 tuned kits, shown as TUNED on KIT and DRUM. A tuning is never dropped by itself: with 16 kits tuned, a 17th says KITS FULL: RESET ONE and nothing changes. DRUM's KNOB 4 is RESET (the drum) or RST ALL (the 16 drums), with SAVE twice; a kit back to 0 is free again. A unit updated from 2.2 gives its current 16 values to the kit it starts on.
  - The red polyphony notice on DRUMS 3/5 is gone (it shows only with the parts shown).

## Changed
- GLO: SELECT, PRESETS and ALGORITHM (SMK-37: K2, K3 and K4) walk GLO's pages and stop at the first and the last one. ALGORITHM no longer changes the first setting of the page (it could set MIDI CHANNELS' PLAY to OFF).
- GLO: holding SAVE saves nothing there (it used to save the bank, BANK SAVED). SAVE tapped on a page with no action says GLO SAVES ITSELF.
- GLO > PLAYER CH shows only while MULTI is ON, since with MULTI OFF its channels play nothing. GLO has 10 pages from the factory on the FM-1 and 12 on the SMK-37, and the footer's GLO k/n counts the pages shown.
- SMK-37: while GLO is open, < > and the PRESETS, BANKS and ENGINE pad modes do nothing (PLAY's pads still play).
- SMK-37 > GLO > BUTTON MAP: turning MODE to CONTROL only asks (SAVE: CONTROL, NO SOUND); PARA does it, and any other control or leaving the page is a no. LEARN (the panel calibration) asks for PARA twice, as DEVICE SETUP's CALIB. Its reset is called FACTORY MAP, as on REMOTE MAP.
- CLICK offers OFF or ON (the REC option never sounded). On the SMK-37, SYNC offers INT or USB: it has no TRS MIDI input.
- PEDAL MAP and REMOTE MAP: turning KNOB 1 while LEARN waits says LEARN OFF.
- The lists (BANK PRESETS, BANKS, ALL PRESETS, BANK ORDER) show six rows, the marked one larger.
- A settings restore from a backup keeps the panel calibration of the unit it goes to, as the SMK-37's wheels already did: another unit's buttons never move.

## Fixed
- STAGE's preset list (shown at the fourth step in a row of the PRESETS wheel) draws the two rows under the marked one again; they were missing.
- Nothing saves itself during the COUNT IN, nor while PLAY waits for the next bar's first beat: the write cut the audio between the clicks.
- FM-1: channel messages on the TRS MIDI input now count as TRS, as its clock already did. A pedal held on TRS (DROP, PUNCH) stays held if the USB cable is unplugged at that moment.
- The COUNT IN now counts as playing everywhere: the editor's backup, a new bank's setup and the pad mode's save wait until you stop, as they already did while playing.
- A fifth bank in one take now names the bank whose parts are lost: PARTS LOST: <name>.
- PHYS keeps its modes' states through a POS or STRC glide.
- BANK PRESETS: leaving a preset you edited without storing it now asks NOT SAVED first; it used to drop the edit without a word.
- An edited drum grid is no longer lost when you change bank or enter SHOW: the unit asks first, and GLO stores it as a USER groove with the bank.
- ARP changes count as an edit of the preset: they are marked and asked about like any other change.
- At power-on the bank's own drum level, reverb and delay apply at once (they waited for the first change of bank).
- The bank's tempo, key, swing, scale, signature and name are written once, after you stop turning the knob; they were written at every step.
- HOME held between 0.7 and 3 s now goes up a level, as a tap does; it did nothing.
- KNOB 4's action list stops at its first and last action instead of wrapping round onto ERASE or CLEAR.
- GROOVE: STORE and CLEAR write only while stopped; playing, they say STOP TO STORE or STOP TO CLEAR and change nothing.
- GRID: a hit written from a key or a pad is heard as it is written.
- Erasing the bank that is loaded asks twice and names it (AGAIN: ERASE LOADED B01).
- A new bank's NAME: leaving with HOME puts back the name it was created with and says NAME NOT SAVED.
- SMK-37: on the drum pages the PRESETS pads choose the preset and stay on the page (PRESET <name>). In ENGINE pad mode the RESET pad asks for a second press (PAD 16 AGAIN: RESET).
- Manual, MIDI chapter (QA M23-04): CC 29 is DR MUTE, which silences the drums only; ALL MUTE (silences everything, OFF from the factory) and STOP (CC 80) are listed; the names match the screen (BANK- / BANK+, PRST- / PRST+, and PRESET, BANK, ALGO on REMOTE MAP); the drums' channel always plays the drums.

## For editor and app developers
- INFO's last byte is 23 for 2.3 (a development build: 123).
- New backup object 98 (GLO): 'G', 1, n, 0, then n int16 little-endian values: CLICK, TUNE, DUCK, in this order. Its PUT checks each value against its range and takes only these three. The backup LIST counts one more object. A 2.2 unit does not list it. See `web/editor/PROTOCOL.txt`.
- Restoring object 1 (settings) keeps the receiving unit's panel calibration. Object 1 has the same size and layout as in 2.2. The kits' TUNE / DECAY is not part of the backup: a restore keeps the receiving unit's tuned kits.
- GLO's footer title counts the pages shown (GLO 4/10 with MULTI OFF on the FM-1). Match GLO pages by their title, not by their number.

## Devices
- M-VAVE FM-1: `livenperf-fm1-2.3.fwsc`.
- M-VAVE SMK-37 Pro: `livenperf-smk37-2.3.fwsc`.
- M-VAVE SMK-37 Elite: `livenperf-smk37-elite-2.3.fwsc`.
- VIBE FM is in production and not on sale. LIVEnPERF runs on it today only in the Playground and as a DAW plugin (release vibe-v2.3).

## Install or update
- Same data as 2.0, 2.0.1 and 2.2: update directly, nothing to convert. Your banks, bank order, grooves, maps, settings, synth drum kits and MIDI settings are kept; the example banks are added only to a unit with nothing stored. Backing up first (Backup tab in the editor) is still a good habit. Coming from 1.x, read the 2.0 notes first.
- Going back from 2.3 to 2.2: if any kit has TUNE or DECAY set, 2.2 resets the synth drum kits and the MIDI settings (channels, LEARN, remote map) to factory. Back up before returning to 2.2.
- Web installer: https://livenperf.jimmhy.band/install/. Keep the unit connected directly to the computer until the install ends.
- Or download the package for your model from this release and check it against `SHA256SUMS.txt`. Use the package of your own model only.
- After updating, the WELCOME screen may show again at the first power-on. This is expected: close it as on a new unit.

## Good to know
- After changing CLICK, TUNE or DUCK in GLO, wait about 20 s before switching the unit off, or the change may be lost.
- An edited drum grid is kept only by holding SAVE (it becomes a USER groove). A grid not saved with SAVE held is lost at power-off.

## Known issues
- CC 121 (Reset All Controllers) resets only the expression; pitch bend and sustain stay as they were.
- A Program Change to the bank already loaded loads it again: stopped, the chosen preset goes back to the first one. A pedalboard that sends the same PC on every press does this when the same switch is pressed twice.
- The pedal LEARN listens only on the PEDAL channel: a pedal on another channel gets no answer and no message.
- A manual SAVE can cut the audio for about 0.1 s (cleanly, no click).
- The ACID engine fix is not in this version.
- Tested through the emulator and the host test suites on all three models.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
- Quick start: https://livenperf.jimmhy.band/quick-start/
