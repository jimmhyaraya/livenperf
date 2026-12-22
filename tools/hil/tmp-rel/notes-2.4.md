**BETA TEST.** LIVEnPERF 2.4 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. These notes cover everything since 2.3.2. The drum grid now saves by itself, like the bank's tempo and name. Drum tuning belongs to each bank, so one kit can sound different in every song. On the SMK-37, controller mode shows each control you move on its own screen and can be driven by other firmware through an open protocol. Update straight from any version from 2.0 to 2.3.2: your banks, presets, grooves and settings are kept.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **The drum grid saves by itself.** Edit the steps on the GRID and stop: 5 seconds after your last edit the groove is written as a USER groove and the bank plays it. The screen says AUTO SAVED: GRV USER 3. No SAVE needed, and it survives power-off.
- **Drum tuning per bank.** TUNE and DECAY now belong to the bank, not to the kit: the same kit can be tuned differently in each bank (song).
- **SMK-37: "LIVEnPERF Controls".** In controller mode (MODE CONTROL), moving a knob, a fader or a wheel shows its name, its value, a bar and its CC on the SMK-37's screen for about 2 seconds. Each control can have its own colour on screen. The protocol is open and documented, so another firmware or host can name the controls and send their values, colours and its own title.

## New
- Drum grid autosave (FM-1, SMK-37, VIBE):
  - With the music stopped, the edited grid is written 5 seconds after the last edit, once you have let go of the controls. Each save says AUTO SAVED: GRV USER n.
  - A built-in groove you edit goes to a free USER groove. A USER groove you edit is updated in place.
  - Trying other built-in grooves in the same bank reuses the USER groove the autosave wrote for that bank, instead of taking a new one each time.
  - An autosaved USER groove becomes yours, and the autosave never replaces it with a different groove, as soon as you edit it again, STORE into it, or hold SAVE on a bank that plays it. The next built-in groove you edit then takes another USER groove. Editing your USER groove itself still updates it.
  - With no USER groove free, the screen says NO FREE USER GROOVE and the grid stays NOT SAVED until you clear one on GROOVE (KNOB 4 CLEAR, SAVE twice). The autosave then tries again by itself, a few seconds later.
  - A USER groove that other banks also play is not changed by the autosave: the screen says NOT SAVED: SHARED USER. Hold SAVE to store it (it asks first, as before).
  - Nothing is written while playing, in the COUNT IN or in SHOW.
- The bank's tempo, swing, key, scale, time signature and name already saved themselves. They now say so: AUTO SAVED.
- GLO > DEVICE SETUP, KNOB 2: SAVING, AUTO or MANUAL. AUTO is the factory value. In MANUAL, the grid, the tempo and the name stay NOT SAVED until you hold SAVE. The bank order (including which groove a bank plays) and GLO still save themselves.
- Drum TUNE and DECAY belong to the bank. An unsaved tuning shows NOT SAVED like any other bank edit: hold SAVE to keep it. DRUM's bottom line now reads TUNE, DECAY: THIS BANK.
- A USER groove shows where it came from: a USER groove made from ROCK reads "U1 ROCK" on GROOVE, GRID and STAGE.
- **SMK-37 only**: controller mode, "LIVEnPERF Controls":
  - The screen's title is LIVEnPERF Controls. Moving a knob, a fader or a wheel shows its name (MASTER, KNOB 1, FADER A1, PITCH, MOD...), its value in large type, a bar, and the CC and channel it sends, for about 2 seconds.
  - With nothing answering, the screen says CONTROL STATE and MOVE ANY CONTROL. The controls still send, and faders and wheels still show their position.
  - Connected over USB to another LIVEnPERF unit (FM-1, SMK-37, VIBE), that unit sends the real name and value for MASTER and KNOB 1 to 4, on STAGE too: for example FILTER and its value.
  - Colours: knobs, faders and wheels each have a default bar colour on screen, and a host can set the colour of any control.
  - The mode is kept at power-on. PATCH + PARA held 2 seconds goes back to the synth, as before.
- **SMK-37 only**: an open controller protocol (SysEx, documented in English in `web/sdk/PROTOCOL.md`, with a Web MIDI test page). Another firmware or host can light the pads and buttons, name each control, send its value and bar colour, put its own name in the screen's title and ask for a wheel calibration.
- **SMK-37 only**: GLO > BUTTON MAP, KNOB 3 KNOBS: REL (factory value) or ABS. In ABS each knob sends its own value from 0 to 127, for receivers that need absolute values. Another LIVEnPERF unit always gets relative knobs.
- **SMK-37 only**: the pitch wheel's range. GLO > MIDI OPTIONS > BEND (1 to 12 semitones) now also sets the range of the SMK-37's own pitch wheel. It was fixed at 2.
- **SMK-37 only**: wheel calibration by itself. GLO > DEVICE SETUP, KNOB 4 WHEELS calibrates the two wheels (rest and ends) without repeating the full panel calibration. OCTAVE+ takes each step; any other button cancels, and so does a step left untouched for 30 seconds. Leave the pitch wheel alone while the MOD wheel is taught: its rest is read once more there. If the pitch wheel was not let go at the rest step, the unit refuses it: PITCH: REST NOT CENTRED.
- **SMK-37 only**: in BANKS pad mode, the pads also work on GRID, KIT and DRUM: you change bank or preset and stay on the drum page.

## Changed
- GLO > DEVICE SETUP, KNOB 4: RESET is now called FACTORY. It does the same.
- PEDAL MAP: PART- and PART+ are no longer listed. A pedal already set on them, such as the factory CC 22 / 23, keeps stepping the banks as before. PART# is now called BANK#.
- The WELCOME guide shows once, the first time a new unit is switched on: not at the next power-on, however you closed it, and not after an update. On the FM-1 its last line reads SAVE: GOT IT   HOME: CLOSE.
- Changing HOLD (KBD HOLD) no longer marks the preset as edited. Turning the arpeggiator on or off still counts as an edit and is kept with the preset.
- GROOVE's footer shows DR, as GRID, KIT and DRUM do.
- GROOVE > CLEAR on a USER groove that other banks also play now says how many banks play it before erasing: AGAIN: CLEAR, 2 BANKS. SAVE again erases it for all of them; any other control cancels.
- Entering SHOW with unsaved changes: the question now reads GLO OR SAVE: KEEP + SHOW (on the SMK-37, with its printed names).
- **SMK-37 only**: in controller mode the screen no longer shows the HOLD PATCH+PARA: SYNTH reminder. The gesture is the same.
- VIBE: the version on its start screen, in INFO and in `livenperf.json` is now the release's own.
- Web emulator: "Start from factory" at the top left, and a notice when the browser keeps data from another version.

## Fixed
- CC 120 (All Sound Off) now also stops drum hits still ringing, when the drums have their own MIDI channel too.
- CC 121 (Reset All Controllers) now resets pitch bend, sustain (releasing the notes it held) and pressure, as well as expression.
- A KNOB 4 question that timed out: a late SAVE now says TIMED OUT: PICK AGAIN instead of running the first action on the list.
- Holding SAVE: the answer stays on screen while SAVE is down. On STAGE, a knob's value no longer covers a notice about something not saved.
- With every USER groove full and the grid emptied, holding SAVE saves the bank and says NO DRUM HITS.
- SMK-37: PARA in ALL PRESETS opens PUT IN BANK.
- A panel calibration (CALIB) is now written to the settings by itself once the unit is quiet.
- GLO > DEVICE SETUP: FACTORY is shown whole on screen, and the page's help names it.
- The red not-saved mark beside the battery now also shows a preset you edited and have not stored.
- Sound: playing a note again while the one before still sounds no longer clicks (LADDER, POLYMOD, SUPERSAW, WAVE, STRINGS, BLADE, REED, LA, OPS4 and TINE presets).
- Sound: changing preset under held notes lets the old sound's tail ring out instead of cutting it with a click: the DCO's chorus, the STRINGS' ensemble, DRIVE, INSERT and the track FILTER.
- Sound: the PUNCH effects LOOP, STUTTER, REWIND, ECHO and FREEZE come in and go out without clicks.
- Sound: INSERT on FLANGE or CHORUS comes on without a click.
- Sound: SPACE at its top with several loud layers no longer makes a burst of noise.
- Sound: ACID. An accented note (velocity 100 and up) no longer makes the filter whistle by itself over the note. The factory ACID presets were levelled again without that whistle: eight of them are 3 to 13 dB louder (see "Install or update" for your own ACID presets).
- Sound: ten factory presets that came out too loud on held notes are 2 to 6 dB quieter: DREAM BELL, STUTTER, SWELL BRSS, EPIC CHORD, CELLO BASS, BASSOON, CHIP CHORD, SITAR, BANDONEON and MIN STAB.
- Sound: turning DRIVE fast under a chord no longer crackles.
- Sound: the first note after a preset change starts at the new preset's level, not at the level of the one before.
- An automatic save never pauses the sound while you play (FM-1, SMK-37). It now waits until 3 seconds have passed without any note, from the keys or over MIDI, so a write never falls in a short rest and cuts into the next note. It used to write after up to 10 seconds anyway, with a short gap in the sound.
- Holding SAVE on ALL PRESETS saves the bank as it was, not the preset you were only listening to. The screen says BANK SAVED, then PREVIEW NOT IN THE BANK, and the bank's own preset sounds again. To put the preset you hear into the bank, use PUT IN BANK.
- A USER preset opened with EDIT from ALL PRESETS: holding SAVE on its pages stores that USER preset alone (PRESET U03 SAVED). The bank keeps the preset it had.
- With the NOT SAVED question before SHOW on the screen, nothing changes the bank underneath: < and > on the SMK-37, a pedal and a Program Change wait until you answer.
- On a layer's page, a long message such as PRESET SAVED AS U01 no longer runs off the screen: it shows in the place of the layer's name.

## For editor and app developers
- LIVEnPERF Controller protocol, version 1: `web/sdk/PROTOCOL.md`. New in 2.4: SysEx 09 (wheel calibration), 0A VALUE, 0B COLOR, 0C NAME, and ABS knobs. Firmware 2.0 to 2.3 ignores the new messages.
- Licence: the protocol document and its test page are under GPL-3.0-only or MIT, at your choice (Copyright (c) 2026 ARAMAR SpA; full text in LICENSING-APP.txt). The firmware stays under GPL-3.0-only.
- Hosts must leave at least 10 ms between SysEx messages and must not answer the SMK-37's periodic HELLO with a HELLO.
- A set backup may now carry two new option bits (SAVING MANUAL, KNOBS ABS). Firmware 2.3 and earlier refuses a set that has them; the web editor (0.34.4) leaves them out for those versions and says so.

## Devices
- M-VAVE FM-1: `livenperf-fm1-2.4.fwsc`.
- M-VAVE SMK-37 Pro: `livenperf-smk37-2.4.fwsc`.
- M-VAVE SMK-37 Elite: `livenperf-smk37-elite-2.4.fwsc`.
- VIBE FM is in production and not on sale yet. LIVEnPERF runs on it today only in the Playground and as a plugin: `livenperf.wasm` and `livenperf.json`, attached to this release.

## Install or update
- From 2.0 to 2.3.2: update directly, nothing to convert. Your banks, bank order, presets, grooves, maps and settings are kept. Backing up first (Backup tab in the editor) is still a good habit.
- Banks that use factory presets take the new levels by themselves. A USER preset you made from an ACID preset keeps its old level and can sound up to 13 dB quieter than the others: raise its LEVEL (BANK PRESETS, KNOB 3, or MIX) and hold SAVE. LEVEL goes up 11.5 dB from its factory value; if that is not enough (ACID LEAD, ACID HARD), make the USER preset again from the factory one.
- Drum tunings made in 2.3 (per kit) are not carried over. After the update the drums are back at 0, with no message: tune again in each bank and hold SAVE.
- **Back up before returning to 2.3.** Once a bank's drums are tuned in 2.4, going back to 2.3 resets the synth drum kits and the MIDI settings (LEARN, BEND, CLOCK OUT, drum map, FX channel, REMOTE) to factory.
- A set backup made in 2.4 with SAVING on MANUAL or KNOBS on ABS goes into 2.3 without those two options: the web editor leaves them out and tells you.
- Coming back to 2.4 from a later version: 2.4 reads the settings it knows (synth drum kits, MIDI settings, each bank's drum tuning) and leaves unused what the later version added. This does not change the way back to 2.3 above.
- Use the web installer: https://livenperf.jimmhy.band/install/
- Keep the unit connected directly to the computer (no hub) until the install ends.

## Good to know
- What saves by itself: the drum grid, the bank's tempo, swing, key, scale, time signature and name, the bank order and GLO. What still needs SAVE held: presets, drum tuning, the kit, the mix and the layers (NOT SAVED shows until then).
- After PLAY, the clock keeps time in the background once you stop. While it runs, nothing saves by itself until the unit has been untouched and silent for 30 seconds; press STOP once more to stop that clock and not wait. This is by design: a write would be heard.
- On the FM-1 and the SMK-37, what saves by itself also waits until 3 seconds have passed without any note. If you switch off sooner than that after your last note, the last change is not saved; holding SAVE writes the bank at once. A sound that never ends (a drone, LATCH) keeps the save waiting; after 10 seconds the red not-saved mark beside the battery shows it.
- A USER preset made from an ACID preset before 2.4 can sound up to 13 dB quieter than the factory presets: raise its LEVEL and hold SAVE. For ACID LEAD, ACID HARD and ACID PLUCK the LEVEL does not reach: make the USER preset again from the factory one (see "Install or update").
- With SAVING on MANUAL, an edited grid is kept only by holding SAVE, as in 2.3. A grid not saved is lost at power-off.
- Holding SAVE works as before in AUTO too: GRV USER 3 + BANK SAVED.

## Known issues
- Eight presets of the PHASE engine still give a small jump in the sound when the same note is repeated. This is fixed in 2.5.
- Spanish on screen is not part of 2.4.
- After an update from 2.3, drum tunings are back at 0 with no message on the unit.
- Its sound was recorded on a real SMK-37 Elite played over USB MIDI (72 cases: the ACID presets, the ten presets whose level changed, DRIVE and the automatic save). The FM-1, the SMK-37 Pro and the handling from the panel were checked in the emulator and the automatic test suites. The wheel calibration and the new controller screens have not been tried on a real unit yet.
- When the unit saves by itself, the audio it sends to a computer over USB can lose the start of a note, up to about 0.3 s. This matters if you record or monitor over USB. On the headphone output, the notes played from the keys in the test came out on time (one unit, 38 notes; none fell exactly inside a write). If you record over USB: in SHOW the unit does not save by itself; going into SHOW can write once, so wait a moment before the first note.
- USER presets made from ACID presets before 2.4 are not raised by the update: up to 13 dB quieter until you raise LEVEL and save, or make them again from the factory preset (see "Install or update").
- The drum tuning of each bank does not travel in the editor's backup: restored on another device, the bank plays with the kit untuned. The editor tells you so.
- Entering SHOW with an edited preset that was not saved: the red dot shows it, but SHOW does not ask. That question arrives in the next version.
- VIBE and the web emulator only: MASTER moved from a MIDI controller (CC 89) changes on the screen, but the volume you hear stays the same. Fixed in the next version.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
- Controller protocol: https://github.com/jimmhyaraya/livenperf/blob/livenperf/web/sdk/PROTOCOL.md
- Controller test page (Web MIDI): https://livenperf.jimmhy.band/sdk/
