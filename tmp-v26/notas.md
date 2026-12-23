LIVEnPERF 2.6 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. The engine release: seven engines are replaced by new ones inspired by classic instruments, two engines are added, and each of them brings more pages and knobs. Your banks and USER presets are kept and move to the new engines by themselves, but many of them will sound different, so read "If you already have banks" before you update. Update straight from any version from 2.0 to 2.5.1.

On the SMK-37 the buttons keep their printed names: SAVE is PARA, HOME is PATCH, EDIT is BT, GLO is GLOBE.

## Highlights
- **Ten engines with the J- name.** J-MINI, J-PRO, J-106, J-CZ1, J-C80, J-DX7, J-B3 and J-FISA take the place of LADDER, POLYMOD, DCO, PHASE, BLADE, FM6 and WHEEL. J-8 and J-OBX are new. All ten fit and run on the FM-1, measured on one unit with a test build of 2.6.
- **More to edit.** The J- engines get up to two more EDIT pages (EDIT 3 and EDIT 4), and six of them an envelope of their own for the filter or the timbre (ENV FLT, or ENV DCW on J-CZ1).
- **Nothing stored is thrown away.** Banks, USER presets, favourites and Program Change numbers stay where they are. Sounds of a replaced engine are converted when they load, and a factory preset in a bank keeps its kind of sound, with two exceptions.
- **One preset list, in a new order.** ALL PRESETS goes by type, then by engine, with every INIT at the end.
- **SAMPLE presets at the level of the rest.** Seven of them were too loud and are now lower.

- **J-106 on the FM-1.** With the drums playing it holds 4 notes; with 5 or 6, many of its presets lose 1 or 2.

## If you already have banks
Read this before you update. Make a full backup in the web editor first.

- **Sounds of the replaced engines change in timbre.** This applies to every bank place and every USER preset made with LADDER, POLYMOD, DCO, PHASE, BLADE, FM6 or WHEEL.
  - A USER preset of one of those engines is converted to the new engine each time it loads. The conversion keeps each value as near as the new engine allows. It is not the same sound. Nothing is rewritten in memory until you save.
  - A factory preset in a bank keeps its number, and the number now holds a preset of the new engine. Many have a new name. Each is the same kind of sound as before (a bass stays a bass, a pad stays a pad), with two exceptions. The list is under "Factory presets that changed", below.
  - J-FISA is the exception: the combo registrations of WHEEL are computed as before, except that DRV now glides when turned.
- **SAMPLE presets are quieter.** The levels of seven presets were measured with their samples loaded and lowered: GRAND PNO by 11.5 dB, DUSTY PNO by 13 dB, LOFI KEYS by 11 dB, STRING STB by 17 dB, DEEP BASS by 9.5 dB, VIBES by 5 dB and UP BASS by 0.5 dB. Played hard, the drop you hear is smaller, because the old levels were already held by the limiter. A bank that uses one of them changes in level. If a bank needs it, raise that part's level in the bank and hold SAVE.
- **Going back to 2.5.1 hides USER presets of eight engines.** A USER preset saved in 2.6 with J-MINI, J-PRO, J-106, J-CZ1, J-C80, J-DX7, J-8 or J-OBX shows as an empty place in 2.5.1. The preset is not erased: install 2.6 again and it is back. But if you save another sound into that place while on 2.5.1, it is gone.
  - USER presets you did not save in 2.6 are shown by 2.5.1 as before. So are USER presets of J-FISA, which sound the same there, and of J-B3, which play with the 2.5.1 WHEEL engine and many do not sound identical.
  - In 2.5.1, a bank place that holds a factory preset of J-8 or J-OBX, or one of the new J-FISA presets, shows as PHYS INIT. If you save that bank in 2.5.1 it stays that way for good; saving another bank on the keyboard does not touch it. On 2.5.1, sending any bank from the web editor can also erase them from your other banks.
  - A bank place that holds one of presets 9 to 16 of the J-DX7 list keeps its data in 2.5.1, but there it plays TINE EP. It comes back as it was in 2.6.
  - A bank place that holds one of the new factory presets of J-MINI, J-PRO, J-106, J-CZ1, J-C80, J-DX7 or J-B3 plays the first preset of that engine in 2.5.1, and comes back in 2.6 even if the bank was saved in between.
  - In short: back up before you update, and do not save anything in 2.5.1 after you have used 2.6.
- **Use the 2.6 web editor before you edit.** Reload the editor page so that you have the 2.6 one before you edit, back up or restore. Editor 0.37.18 or 0.37.19 lists the USER presets saved in 2.6 with the eight engines above as made by a newer firmware: it can copy or delete them, not open or export them. An older copy may show their places as free, so a new sound can be written over them. Restoring a 2.6 backup with editor 0.37.19 on a unit with 2.5.1 leaves out the USER presets of the new engines and names them; the backup file does not change.

### Factory presets that changed
The number in a bank stays. This is what each number of 2.5 holds now, by the name it had in 2.5. Names not listed here stay as they were. Of the 299 factory presets of 2.5, 32 now hold a preset with another name, all of them on the replaced engines. The same comparison was made by loading 2.5 banks in 2.6.

- J-MINI (was LADDER): MINI BASS is THICK BASS, MINI LEAD is FIFTH LEAD, PEDAL BASS is ACID BASS, RUBBER BAS is SNAP FUNK, SOFT LEAD is WHISTLE.
- J-PRO (was POLYMOD): WARM POLY is CHOIR PAD, BELL PAD is BELL HAZE, METAL KEYS is SNAP KEYS.
- J-106 (was DCO): DCO PAD is PULSE HAZE, DCO BASS is NASAL BASS, DCO BRASS is HARD STAB, DCO KEYS is REED KEYS, WARM STR is LOW MIST, PULSE LEAD is SONG LEAD, PLUCK KEYS is WOOD KEYS.
- J-CZ1 (was PHASE): PD BASS is DIGI BASS, SOFT KEYS is PHASE EP, PD STRING is WIRE PAD, RESO PLUCK is DIGI HARP, PD BRASS is DIGI BRASS, PD LEAD is PHASE LEAD, PD PAD is PHASE PAD, PD RESO is ICE BELL, FOLD BASS is DIGI SUB, FOLD LEAD is RESO LEAD.
- J-C80 (was BLADE): FILM BRASS is DUAL BRASS, BLADE PAD is DARK SWEEP, SWELL BRSS is BRASS RISE, DARK STRNG is DUAL STRNG, HOLLOW PAD is GLASS PAD, SOLO BRASS is TOUCH LEAD.
- J-DX7 (was FM6) and J-B3 (was WHEEL): every name stays. The sound is the new engine's.
- **Two places change the kind of sound**, which matters most on stage:
  - J-PRO: BELL MOD keeps its name and is now listed under keys. It was a plucked sound.
  - J-C80: SWELL BRSS, a stab, is now BRASS RISE, a pad.
- **Eight sounds of 2.5 are kept so that a bank that has one still plays the same kind of sound.** They are converted to the new engine and are no longer in the preset list:
  - J-MINI: FAT BRASS and BOUNCE BAS.
  - J-106: DCO STRING (now named WIDE STRNG), CHORUS PAD, HOUSE CHRD and SQUARE BAS.
  - J-C80: SYNC HORNS and EPIC CHORD.
- A favourite or a Program Change on one of those eight gives the nearest listed sound of the same kind: FAT BRASS gives FAT STAB, BOUNCE BAS gives THICK BASS, DCO STRING and CHORUS PAD give PULSE HAZE, HOUSE CHRD gives HARD STAB, SQUARE BAS gives NASAL BASS, SYNC HORNS and EPIC CHORD give DUAL BRASS.

## New
ENGINE now offers 26 engines on every model, in this order: J-MINI, J-PRO, J-OBX, J-8, J-106, J-C80, J-B3, J-FISA, J-DX7, J-CZ1, ANALOG, SUPERSAW, ACID, STRINGS, TINE, CLAV, REED, OPS4, WAVE, LA, CHIP, PHYS, VOICE, SAMPLE, SLICE, NOISE.

On every J- engine, press EDIT again, or use SELECT (K2 and < > on the SMK-37), to reach the new pages. A page shows only on the engines that have it. PW shows the real width of the pulse, in percent.

On one FM-1, a test build of 2.6 played each sound on its own with 8-note chords and no note dropped. J-106 plays 6 voices on its own; **with the drums playing it holds 4 notes, and with 5 or 6 many of its presets lose 1 or 2.** On one SMK-37 Pro, the final build was measured with 22 presets: see "Tested" and "Known".

The seven synth engines (J-MINI, J-PRO, J-106, J-CZ1, J-C80, J-8 and J-OBX) list 104 factory presets between them, plus an INIT each.

- **J-MINI**, in LADDER's place. EDIT 1 (OSC) and EDIT 2 (MIX+FLT) as before.
  - EDIT 3, OSC 3: WAV3 (the third oscillator's wave and interval: SAW, TRI, SQR or PLS, at -12, 0, +7 or +12), PW, TRK (how far the filter follows the keys: OFF, 1/3, 2/3, 1/1).
  - ENV FLT: ATK, DEC, SUS. The filter has its own envelope.
  - 11 factory presets and INIT. Two more than before: TINE BELL, HOLLOW PAD.
- **J-PRO**, in POLYMOD's place. Up to 8 voices. EDIT 1 (OSC) and EDIT 2 (MOD+FLT) as before.
  - EDIT 3, MORE: PW, TRK (OFF, 1/2, 1/1).
  - ENV FLT: ATK, DEC, SUS, REL.
  - 16 factory presets and INIT. Five more than before: SCREAM, SHARD BELL, 80S SYNC, WAH CHORD, QUACK BASS.
- **J-106**, in DCO's place. 6 voices, as before. Its own envelope, LFO and chorus.
  - EDIT 1, OSC, changes: WAVE, PWM, SUB, NOIS. WAVE chooses SAW, PLS, S+P or OFF. The saw has no level of its own any more.
  - EDIT 2, FLT: HPF, CUT, RES, CHOR, as before.
  - EDIT 3, MORE: KYBD (how far the filter follows the keys), VCA (ENV or GATE).
  - On this engine ENV's ATK, DEC and REL and the LFO's RATE and DELAY read as slider positions, in percent.
  - 14 factory presets and INIT. Seven more than before: STATIC SEA, OWL LEAD, DRY PLUCK, PIPE TONE, PALE AIR, SLOW DAWN, RAIN PLUCK.
- **J-CZ1**, in PHASE's place. EDIT 1 (PHS) as before.
  - EDIT 2, LINE: the LINE knob adds NOISE to MIX and RING.
  - EDIT 3, LINE 2: WAVE (SAME, or one of the eight waves), PITCH (0 to 48 semitones), LEVEL, TRK.
  - ENV DCW: ATK, DEC, SUS, REL. It follows the volume envelope until you turn one of its knobs. Then the unit says DCW ENV: OWN and it is its own.
  - ENV TO and LFO TO: FLT reads DCW.
  - 16 factory presets and INIT. Six more than before: DIGI ORGAN, RESO PAD, HOLLOW LD, RESO SWEEP, WIRE KEYS, BRITE KEYS.
- **J-C80**, in BLADE's place. Up to 8 voices. Two layers, each with its own filter, and a ring modulator. SLOW is kept.
  - EDIT 1, LAYERS: WAV1 and WAV2 now choose one of seven waves (SAW, PLS, S+P, SIN, S+SI, P+SI, ALL). DTUN is in cents.
  - EDIT 2, TOUCH: SLOW, TCH, CUT, RES, as before.
  - EDIT 3, COLOR: HPF, PW, SINE, RING.
  - EDIT 4, RING MOD: SPEED, DEPTH, HRES.
  - ENV FLT: ATK, DEC, START (where the filter starts from), REL.
  - 15 factory presets and INIT. Nine more than before: CHIME KEYS, SINE LEAD, PLUCK HARP, SOFT BELLS, RISE TIDE, FILM BASS, AIR CHOIR, DUAL PIANO, PWM ENS.
- **J-DX7**, in FM6's place. 6 voices, as before. Imported voices, the voice bank and the PTCH numbers are kept.
  - EDIT 1 is now titled ALG. ALG and FB show the real values of the voice.
  - EDIT 2, PATCH: MEG, VMOD, DTUN, PTCH, as before. PTCH adds eight voices, F9 to F16.
  - EDIT 3, OPS: OP chooses an operator, ON/OFF switches it.
  - ENV: ATK, DEC, SUS and REL now act on the voice. In FM6 they did nothing.
  - LFO TO: the third knob is VIB, a vibrato.
  - 16 factory presets. Eight more than before: CRYSTAL EP, FM SLAP, FRETLESS, FM VIBES, STEEL DRUM, FLUTE, FM HARP, FM CHOIR.
- **J-B3 and J-FISA**, in WHEEL's place. WHEEL is now two engines with the same pages: J-B3 has the 16 tonewheel registrations, J-FISA the 8 combo registrations.
  - EDIT 1 (BARS on J-B3, TABS on J-FISA): REG, SUB, BODY, TOP. EDIT 2, TONE: PERC, CLICK, DRV, ROTR. The knobs are the ones WHEEL had.
  - J-B3 has a new tone generator. On J-B3, LFO TO's PIT is the organ's own vibrato. The stereo rotary of 2.5 is kept.
  - A sound stored with a combo registration opens as J-FISA by itself.
  - An organ has no filter and no shape to move: on ENV TO and LFO TO the places of those two knobs are empty, and on the SMK-37 the pressure's FILTER and SHAPE destinations are not offered.
  - New factory presets. J-B3: FULL ORGAN, SOFT FLUTE, SLOW PERC, ORGAN BASS, GRIT ORGAN. J-FISA: MELLOW TAB, FULL COMBO, SOLO REED, TREM ORGAN, FUZZ ORGAN, SPY THEME, TEX MEX, CARNIVAL.
- **J-8**, new. A two-oscillator synth. Up to 8 voices. 16 factory presets and INIT.
  - EDIT 1, FILTER: CUT, RES, ENV, MIX.
  - EDIT 2, OSC: WAV1, WAV2, TUN2, FINE.
  - EDIT 3, MOD: XMOD, SYNC (OFF, ON, LOFRQ), PW, HPF. With SYNC on LOFRQ, TUN2 reads in Hz.
  - EDIT 4, MORE: PWM (LFO, MAN, ENV), SLOPE (12DB, 24DB), TRK, ESRC (which envelope moves the filter: ADSR, FLT, -FLT, A-FLT). ADSR is the volume envelope, FLT is ENV FLT, and -FLT is ENV FLT upside down.
  - ENV FLT: ATK, DEC, SUS, REL.
  - ENV TO: FLT is the same value as EDIT 1's ENV. LFO TO: the third knob is VCO, which oscillator the LFO moves (1+2, 1, 2).
- **J-OBX**, new. A two-oscillator synth. Up to 8 voices, each at its own place in the stereo in POLY and UNISON. 16 factory presets and INIT. One of them, UNI LEAD, starts in UNISON.
  - EDIT 1, FILTER: CUT, RES, ENV, MIX.
  - EDIT 2, OSC: WAV1, WAV2, TUN2, FINE.
  - EDIT 3, MOD: SWEEP, SYNC, PW, NOIS.
  - EDIT 4, MORE: VCO (which oscillator the LFO moves: 1+2, 1, 2), SLOPE (12DB, 24DB), TRK, DRIFT.
  - ENV FLT: ATK, DEC, SUS, REL. ENV TO: FLT is the same value as EDIT 1's ENV.
- **Drums: J-BEAT.** On every model, the FM-1 too. The 808 and VINTAGE kits get a new sound for their main drums. Nothing stored changes, TUNE, DECAY and LEVEL work as on every kit, and a user kit that takes drums from them follows.
- SMK-37, pads in ENGINE: rows for J-8, J-OBX and J-FISA. On J-106 two pads switch the SAW and the PLS of WAVE. The pads now reach values of EDIT 3 and EDIT 4, and RESET brings those back too.

## Changed
- **Engine names.** LADDER is J-MINI, POLYMOD is J-PRO, DCO is J-106, PHASE is J-CZ1, BLADE is J-C80, FM6 is J-DX7, WHEEL is J-B3 and J-FISA.
- **ALL PRESETS.** The list goes by type; inside a type, by engine, in the order of ENGINE; the INITs come last. They used to come first. Turning ENGINE stops at both ends, and passes over the engines that have no preset of the chosen type.
- Favourites and Program Change numbers stay on the same presets. Seven of them now read J-FISA, with the sound they had.
- Words on screen: the registration 3 BARS is 888. TRK reads 1/3, 2/3 and 1/1 on J-MINI and 1/2 and 1/1 on J-PRO. LOFRQ names the low-frequency setting on J-PRO and J-8.
- Screen in another language: the names of the new engines, pages and knobs are in English in every language, like the engine and preset names before them.
- GROOVE lights SEQ, like the drum pages beside it.

## Fixed
- Holding HOME from a MIDI controller with a preset edited and not saved: the second hold now enters SHOW, as with the unit's own button. It was a known issue of 2.5.1.
- A button held while leaving SHOW no longer counts as a tap.
- A bank that uses FLUTE DUST without the LOFI FLUTE sample set installed no longer shows NOT SAVED when it loads. It was a known issue of 2.5.1.

## Sound
- J-106's chorus leaves no hiss under a note that fades.
- TONE turned to the left: the faint tick after a note is gone. 2.5.1 had it.
- TONE turned to the right: the tick at the end of every note is gone. 2.5.1 had the tick too.
- PUNCH FREEZE held with a lot of reverb: the tick that came about 70 ms after pressing it is fixed. In the computer measurement, with an early build of 2.6, it showed on 87 of 362 presets. It was a known issue of 2.5.1.
- PUNCH FREEZE held while the STAGE FILTER moves toward the highs: the faint ticks are gone on almost every preset measured (365 of 370). They showed on 78 of 362.
- PUNCH with several parts playing chords at full LEVEL: it no longer distorts with crackles.
- Chorus DEPTH turned fast: no click.
- J-8: SYNC leaves much less noise outside the note. J-DX7: FB turned with keys held no longer clicks.
- Switches of the J- engines (SYNC, SLOPE and the like) change without a click while notes sound.

## Tested
- On one FM-1, with the final build: the heaviest cases, on the presets HARD STAB (J-106), ANTHEM (SUPERSAW) and TINE EP, with TONE and GLO's FILTER at rest and moved.
  - Without the drums, 8-note chords on HARD STAB and TINE EP lost no notes. ANTHEM lost one with TONE moved.
  - With the drums, 8-note chords can lose notes: see "Known".
- On one FM-1, with earlier test builds of 2.6:
  - Every new engine fits and runs, and J-BEAT too.
  - One sound alone with 8-note chords, TONE and FILTER at rest, on 373 presets: 0 notes dropped and 0 late audio blocks. J-106 plays 6 voices.
- On one SMK-37 Pro, with the final build, updated from 2.5.1, measured and listened to:
  - Everything stored was kept, with no restarts.
  - Measured with 22 presets (ANTHEM, INIT, MASTER ACC, TINE EP and the J-106 presets), not the whole list.
  - Without the drums, no notes were lost.
  - J-106 with the drums playing and TONE and FILTER at rest: 4-note chords lost no notes.
- The SMK-37 Elite has not been measured with 2.6. It runs the same firmware as the Pro.
- The rest was checked on a computer and in the emulator. Memory and power cuts on earlier builds of 2.6; sound, drums and the random USER records on the final candidate:
  - Memory: 432 places visited in each of three memories made with 2.5.1, with no false NOT SAVED; opening a bank does not rewrite USER presets. 9,000 random USER records of every engine, old and new, in the FM-1 build, read with no value out of range.
  - Power cuts: one at every memory step of eight kinds of save, 183 per model, in simulated FM-1 and SMK-37 memories. Each object was left whole, as before or as after.
  - Going back to 2.5.1 and returning to 2.6: every USER preset came back.
  - Sound: 1,956 preset changes and 314 bank changes with keys held, with no step and no stuck or silent note. 14,583 random moves of knobs, PUNCH, pitch bend and pressure on 370 presets, with no hang. The 27 PUNCH effects on 157 presets. 8 keys at full force on 376 presets: no sample at the ceiling.
  - Drums: all 32 kits with fast repeated hits on all 16 drums: no hit lost.

## Known
- FM-1, J-106 with the drums playing: it holds 4 notes; with 5 or 6, many of its presets lose 1 or 2. With GLO's FILTER moved, HARD STAB can lose a note even on a 4-note chord.
- SMK-37 Pro, J-106 with the drums playing: it holds 4 notes with TONE and FILTER at rest. With them moved (the part's TONE or the drums' TONE too), HARD STAB can lose 1 or 2 of the 4. With 5 notes, 10 presets lose 1; with 6 or 8, almost all lose 1 or 2.
- FM-1, TINE EP: with an 8-note chord, the drums and the three filters moved at once (the part's TONE, the drums' TONE and GLO's FILTER), one note can be lost.
- With 8 notes on the heaviest sounds, the drums and a TONE or FILTER knob moved, an audio block can come late, which may be heard as a click. Measured on one FM-1 and one SMK-37 Pro.
- Big chords played at once on two or three parts: the limit of 8 voices is now kept, so they can sound with fewer notes than in 2.5.1.
- With the drums and PUNCH on together, an 8-note chord on the heaviest sounds can lose two notes, as in 2.5.1. Measured on one FM-1 with a test build of 2.6 (PUNCH was not measured again on the final build): E-PIANO (J-8) with four of the PUNCH effects, and ANTHEM (SUPERSAW) as in 2.5.1. This case was not measured on the SMK-37.
- When that happens the unit lets go first of a note already released, then of the oldest key still held. It never drops the lowest note of a sound in POLY, nor the note of a MONO, LEGATO or UNISON sound, and it leaves the drums alone. A dropped note does not come back while its key stays down.
- An editor from before 2.6 cannot open or export USER presets saved in 2.6 with eight engines. See "If you already have banks".
- Two bank places now hold another kind of sound. See "Factory presets that changed".
- PUNCH FREEZE tapped quickly (shorter than about 0.2 s) with the reverb at maximum: a faint tick can still be heard on some presets, as in 2.5.1. Holding it longer avoids it.
- SMK-37 Pro: while a computer records the USB audio, a faint whine can be heard in the headphone output. It is not in the recording and it stops when the recording is closed. It is not new in 2.6 (noted on the same unit with 1.0.1). The SMK-37 Elite has not been checked.
- ANALOG, preset 808 DIRTY: a faint click when MIX is turned fast.
- The NOISE CLK control: a sound detail from the 2.5 review stays open.

## Updating
- Make a full backup in the web editor before you update.
- Use the web installer: https://livenperf.jimmhy.band/install/ . It keeps everything stored in the unit.
- From 2.5.1 or earlier: banks, USER presets, grooves, kits and settings are kept. Sounds of the replaced engines are converted when they load, and nothing is rewritten until you save.
- **Going back to 2.5.1.** Read "If you already have banks" first. USER presets saved in 2.6 with eight engines look empty there until you return to 2.6. Do not save in 2.5.1 after you have used 2.6.

## Documentation
- Manual: https://livenperf.jimmhy.band/manual/ (Spanish: https://livenperf.jimmhy.band/manual/es/)
- Quick start: https://livenperf.jimmhy.band/quick-start/

## Credits
- J-8 builds on Mini-Ju08 by Stephane Schmitz (GPL-3.0). J-106 builds on Jr-106 by Fabio Lopes Music, with constants and curves from KR-106 by Ultramaster (GPL-3.0). The full list is in LICENSING.md.
