LIVEnPERF 2.5.1 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. A fix release: no new features, nothing to learn again. It removes false NOT SAVED marks, makes muting the drums a simple gesture, brings back the last preset at power-on and fixes twelve sound details. Update straight from any version from 2.0 to 2.5: your banks, presets, grooves, kits and settings are kept.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Who should update
- Anyone on 2.5 who saw NOT SAVED on a bank they had not touched, or was asked a question on every bank change.
- Anyone who mutes the drums while playing.
- Anyone who uses PUNCH, the performance knobs or FREEZE on stage: most of the sound fixes are there.

## Fixed
- **NOT SAVED with nothing changed.** A bank holding a preset whose engine was retired in an earlier version showed the red mark as soon as it loaded, and asked before every bank change. It no longer does.
- **Muting the drums is a gesture, not an edit.** The DRUMS pad of the SMK-37, the DR MUTE pedal and the remote silence the drums for the moment: no red mark, and no question on a bank change or on entering SHOW. The next bank, or a power-off, brings the drums back as the bank has them stored.
  - SAVE held does not keep the mute, except on the drums' GROOVE page. There the unit says BANK SAVED and then IT STARTS DRUMS MUTED, or IT STARTS DRUMS ON.
  - A bank saved with its drums muted in an earlier version still starts muted. To change it: bring the drums back and hold SAVE on GROOVE.
- **Back to the last preset too.** At power-on in rehearsal the unit returns to the last bank (as in 2.5) and now to the preset you had chosen in it. It remembers them a few seconds after the last note has faded. Before switching off: stop the music, turn LATCH off and wait about 10 seconds after the last note.
- **The screen says what still needs SAVE.**
  - GLO → DEVICE SETUP now reads SAVING: GRID, BPM, NAME and, under it, THE REST: HOLD SAVE. In AUTO the unit keeps the bank's tempo, name and drum grid by itself; levels, kits and edited presets wait for SAVE held.
  - On STAGE in rehearsal, while the red mark is on, the bottom line turns red and says NOT SAVED: HOLD SAVE, or PRESET: SAVE, HOLD SAVE when an edited preset is waiting. It never shows in SHOW.
- **The drums' LEVEL on GROOVE.** KNOB 3 of the drums' GROOVE page (K7 on the SMK-37) is now the drums' level, the same value as on KIT and MIX. Like them, it waits for SAVE held.
- **ADD TO LIST.** SELECT no longer leaves the picker.
- VIBE FM (in production, not on sale; Playground and plugin): SELECT turns the pages there too.

## Sound
Twelve fixes from the sound review of 2.5. A bank can sound slightly different where it used one of these; nothing has to be saved again.
- PUNCH: far fewer clicks when an effect hands over to the next one or is released.
- TONE no longer adds a sound of its own in silence.
- VOICE RAND, and ANALOG's DRV and MIX: no step when the knob moves.
- WOBBLE: the hiss it left above 9 kHz on clean presets is gone.
- GATE and TEMPO effects: no click at the edges.
- DEPTH at full: no jump in level. CRUSH still changes in steps, by design.
- STUTTER started together with PLAY: clean.
- SUS with DEC at 0 and pad pressure: no click. FREEZE on release: a fainter one (see Known).

## Tested
- On a computer and in the emulator: the full regression; 80 random sessions with 4,800 actions (drums mute, notes, presets, banks, PLAY) with no false NOT SAVED and no write while playing; 430 power cuts, one at every memory step of a save, never leaving anything but the data from before or the data from after; the twelve sound fixes measured on all the presets involved.
- On one FM-1: updated from 2.5 with every stored object identical; the last preset came back after a power-off; PUNCH effects one after another with no click heard, and none in the USB recording without drums; all 299 presets with 8-note chords, 0 audio gaps and 0 notes dropped.
- On one SMK-37 Elite: updated from 2.5 with every stored object identical; 69 presets with 8-note chords, 0 audio gaps and 0 notes dropped. The DRUMS pad leaves no red mark, and the last bank and preset come back after a power-off.
- Not tried on a real SMK-37 Pro: same firmware as the Elite, with the model name changed.

## Known
- Three sound details from the 2.5 review stay open: a tone at RES 127 on the DCO engine, the NOISE CLK control, and a faint tick from PUNCH FREEZE when the reverb is high or it is pressed many times in a row (2.5 has it too).
- A bank that uses the preset FLUTE DUST without the LOFI FLUTE sample set installed still shows NOT SAVED when it loads. Installing the set, or picking another preset, clears it.
- With the drums playing and an 8-note chord on the heaviest presets (such as DCO PAD, or ANTHEM and MASTER ACC on the FM-1), with or without PUNCH, the unit can drop two notes of the chord to keep the audio clean.
- With PUNCH on, the processor works about 1 to 2 % more than in 2.5.
- Holding HOME from a MIDI controller does not enter SHOW while a preset is edited and not saved. Save the preset first, or use the keyboard's own HOME button. 2.5 has it too.

## Updating
- Use the web installer: https://livenperf.jimmhy.band/install/ . It keeps everything stored in the unit.
- **Screen in another language.** 2.5.1 adds five texts. If your screen is in Spanish, Portuguese, Italian, French, German or Russian, those five show in English until you send the 2.5.1 language file again from the web editor (Device tab, Language card). The editor tells you when the loaded language is from another version and offers to send it again. Everything else stays in your language.
- **Going back to 2.5** keeps banks, USER grooves, kits and tunings. The unit forgets the SMK-37's volume and the last bank until the next time a setting is saved.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
- Quick start: https://livenperf.jimmhy.band/quick-start/
