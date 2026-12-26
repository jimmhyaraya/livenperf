# Changelog

## Next 

- The strip behind the preset's name is darker on every synth, in its same colour (JJ, UX): the white name reads better.
- J-C80 is a new instrument (JJ): two whole channels, each with its oscillator, two resonant filters and two envelopes, and the original's 22 tones from its service manual on the TONE SELECTOR pads; ring modulator, tremolo and chorus as in the original. Its 24 sounds are new, and one you stored plays on the new engine, not as before.
- J-CZ1, as the original's manual (JJ: the buttons and what they do as the original's): SOLO and TONE MIX put each other out; TONE MIX plays one note; with either, the portamento comes only from a key still held; VIBRATO does not come on at DEPTH 0.
- J-MINI's one-note sounds play the lowest key held, as the original (they played the last one).
- A pad pressed twice brings back the sound's own value: J-MINI's DECAY, J-106's PWM LFO and VCF INV, J-PRO's filter KEYBOARD.
- Courtesy lights on the buttons (JJ, as LIVEnPERF's): a button that is not lit glows faintly, to be found in the dark. MENU > LIGHTS sets it with the pads': OFF none, LOW a sixteenth of a lit button's light, HIGH a quarter. SEQ, with no function for now, stays dark, and so do PLAY and REC between their blinks.
- J-OBX's factory sounds (JJ: the buttons as the original's): each oscillator is a saw or a pulse, one of its two pads always lit. 14 had a triangle or both waves at once, which the original has no button for; they were remade with a saw or a pulse as near as that goes: Fat Brass, Soft Horns, Slow Sweep, Wide Pad, Breath Pad, Soft Strings, Ensemble, Soft Lead, Sub Bass, Soft Keys, Bell Tones, Glass Bells, Pluck Harp, Organ Tone. A sound you stored plays as before.
- J-B3's mod wheel takes the expression pedal once it has been at the top, so the organ does not drop as you touch it, and another sound starts at full. A MIDI expression pedal (CC 11) keeps its place when you go through J-B3.
- J-PRO, POLY-MOD's OSC B on the filter (JJ, by ear): 3.5 octaves each way at 10, in proportion, the same with B fast or in LO FREQ, from the original's schematic (it was 5.7 fast and 1.8 slow, read off a video). Filter Mod, Echo Repeat, Random Arp, Saw Arp, Noise Sweep and Flutes change; their levels are set again.
- J-PRO, POLY-MOD's FILT ENV on A's pulse width (JJ, by ear): in proportion to its knob, from the original's schematic (it grew by an eighth power, read off a video). Trumpet Flt and Delayed Harm change; Trumpet Flt's level is set again.
- J-PRO, DECAY and RELEASE past 7.5 (JJ, by ear): 3.2 times longer a mark up to 10, as in the original's service manual (it was twice). 13 of the original's programs have longer tails. A sound of one's own lasts what it lasted; its knob may read a little lower there.
- J-PRO's volume attack (JJ, by ear): the curve of the original's envelope chip, fast at first and rounder towards the top, in place of a straight line; ATTACK lasts the same. Slow strings come in sooner.
- J-PRO's filter (JJ, by ear): the signal goes through clean and only the resonance's feedback bends, as in the filter chip of the original's Rev 3 (its sheet and the voice's schematic; the level it bends at is an estimate). Sounds with resonance keep more of their body; the 59 presets' levels are set again, within 1.2 dB of what they were. A sound of one's own with much resonance comes out louder, up to some 5 dB.
- (0.7.9) J-PRO, OSC B in LO FREQ (JJ, by ear): its rate between the knob's 0 and 5.5 was about 7 times too fast, read on the video's chords where the voices' beats add up; now from one voice: 1.7 Hz at 4 (Random Arpeggiator), 3.6 Hz at 5.5 (Flutes), 0.53 Hz at 0 as before; an estimate past 5.5. Flutes, Trumpet, Pulse Width Mod, Sweeping Harmonics, Random Arpeggiator and Descending PW Mod move slower, and so does a sound saved from them or with B in LO FREQ. Random Arpeggiator: B's pulse width the other way round (the note open about 82 % of B's cycle, the video's ~83 %).
- (0.7.9) REVERB: one more REV TYPE, PLATE II: a plate after Dattorro's figure-of-eight tank (J. Audio Eng. Soc., 1997), written for this memory at half the rate; denser and smoother than the others. The seven types before stay as they were (JJ, by ear on two listening pages). Not yet measured on a keyboard.
- (0.7.9) REVERB (JJ, by ear): the new plate is the only reverb and is named PLATE; ROOM, HALL, SPRING, the PLATE of before, CATHEDRAL, AMBIENCE and STUDIO are gone. The reverb type is a setting of the keyboard, not of a sound: no preset or saved sound changes its own values, but every sound's reverb send now reaches the plate. A keyboard set to a type of before comes to PLATE with its own length; REV TIME sets it from there. (A commit of its own: JR_REV_ONE 0 in jr106.c brings the seven back.) Not yet measured on a keyboard.
- (0.7.9) J-B3 and J-FISA: the mod wheel is the rotary's lever (JJ): down OFF, the middle SLOW, up FAST, a third of its travel each; the screen says ROTARY OFF / SLOW / FAST as it crosses. It acts only when it crosses into another third, so a sound loaded with its own rotary keeps it until the wheel is moved that far. The wheel makes no vibrato on these two (the organ's own vibrato stays on its pad and knobs), and the ROT pad is gone: J-B3's pad 5 and J-FISA's pad 6 are free (UX).
- (0.7.9) SEQ has no function for now, on every synth, and its light stays off (JJ). What it did stays where the original instrument had it: ROTARY on J-B3's and J-FISA's ROT pad, GLIDE on J-MINI's GLID pad, the vibrato on the mod wheel; TOUCH (J-C80), DCW OPEN (J-CZ1), BRIGHT (J-DX7) and J-BEAT's DRIVE switch are gone (J-BEAT's DRIVE fader stays). The PADS page drops its SEQ / PLAY-REC line and gives the room to the pads: taller pads, their names lower (UX). SEQ PLAY and SEQ REC still change the synth.
- (0.7.9) FX page (JJ): DRIVE leaves the page and REV TIME, the reverb's length, comes in: REVERB TYPE, TIME, LEVEL on K2 to K4, DELAY TYPE, TIME, LEVEL on K5 to K7. REV TYPE still loads its own length; TIME then moves it, 0 to 10, and stays after a restart as the other global settings (kept 10 s after the last change). A sound's saved DRIVE still sounds; J-B3's own DRIVE and J-BEAT's DRIVE fader are as before.
- (0.7.9) J-PRO, the programs with OSC B in LO FREQ: B no longer restarts with each note; every voice finds it at its own point, as the original's free-running oscillator. Sawtooth Arpeggiator: B's saw now narrows OSC A's pulse until it shuts, so a held chord sounds one note at a time, each about a third of B's ramp (measured on the video; 0.7.2's weaker law came from reading that chord as one note). A single note there can start silent for up to 1.3 s. Sounds that change: Sawtooth Arp; in Flutes, Trumpet, Noise Sweep, Pulse W Mod, Sweep Harm, Random Arp and Desc PW Mod only where each voice's slow sway begins. A USER sound saved from these changes the same way.
- (0.7.8) J-PRO: POLY-MOD's FILT ENV turned while a synced sound plays (Slow Sync Sweep) moved A's pitch in steps of up to 0.64 semitone; the amount now follows the knob 35 ms behind, between two values (engine hook PRO_PMODC; at rest every sound bit for bit as before) (JJ).
- (0.7.8) PATCH's list: the eight names in larger white letters (a long one whole, in the small ones) and, over them, the pages of 8 as the top row of pads has them, the one shown filled (JJ, UX).
- (0.7.8) The FX page's last section, DRIVE and LEVEL, is titled OUTPUT (it was PRESET) on the eleven synths (JJ, UX).
- (0.7.7) J-PRO Delayed Harmonic, by ear on a third page and measured against the video: A 39 semitones over B, B a triangle alone, a narrower pulse and CUTOFF 6.1; its level set again.
- (0.7.7) J-PRO, by ear on a second listening page: Electric Piano with FILTER ENV AMT 0 and CUTOFF 3.4, Noise Sweep with CUTOFF 5.8 and POLY-MOD OSC B 10; their levels set again.
- (0.7.7) J-PRO engine: on the original's programs POLY-MOD FILT ENV now pushes A's pulse width far past its end, as measured on the original (Delayed Harmonic: the harmonic comes in half a second late; Release-Repeat changes with it). Amounts under about 4 sound as before. The law between the two measured points is an estimate.
- (0.7.7) Every key hint names the control as printed on the SMK-37 (PATCH, K3, K4, K5-8, PARA, BT, GLOBE ...), and so does HARDWARE CALIBRATION (JJ).
- (0.7.7) MENU > CONTROL: LEDS is now LIGHTS, with OFF, LOW and HIGH (a stored INV reads as HIGH). SCREEN OFF and SCREEN WAKE are gone: the screen never goes dark (JJ).
- (0.7.7) Pad 16 keeps beating the tempo for 5 seconds after the last turn of TEMPO (it was 3; JJ).
- (0.7.7) Pads: a pad with no function shows the page of pads too (JJ); it changes nothing in the sound.
- (0.7.7) J-PRO, the original's programs: seven more follow the rev. 2 of the video by ear (a second listening page, Jim's and JJ's answers), CUTOFF alone: Electric Piano 0.9 (the sheet: 2.4), Noise Sweep 4.3 (3.0), Slow Sync 4.3 (3.3), Muted Clav 4.7 (5.4), Flutes 2.1 (2.6), Echo-Repeat 2.0 (3.0), Organ With Resonance 2.4 (0.7.6: 2.1); Electric Piano, Flutes and Organ With Resonance levelled again. A saved version keeps what it had.
- ARP held: the arpeggiator's eight controls are now one page of round knobs in the synth's own panel and colour (ARP: MODE, RATE, OCT, GATE; FEEL: SWING, PROB; KEYS: HOLD, ORDER), instead of the two older pages. KNOB BANK, FX, PATCH or ARP held again go back. A short press of ARP still turns the arpeggio on and off.
- (0.7.6) J-PRO, the original's programs: Sync I, Sync II and Organ With Resonance follow the rev. 2 of the video where its sound and the patch sheet's numbers part, chosen by ear on the listening page (Sync I: POLY-MOD FILT ENV 3.9, filter DECAY 7.0; Sync II: 3.6 and 7.8; Organ With Resonance: CUTOFF 2.1, and its level to match). A saved version of these three keeps what it had.
- (0.7.7) FX, BPM: the last pad beats red on the song's own beat (from the top at PLAY; an external clock's while it leads, dark while that clock is stopped), not on a clock of its own (QA Y76-2).
- (0.7.7) J-PRO, Sync I: its filter one mark more open (CUTOFF 6.5; the sheet says 5.5). Measured against the rev. 2 of the video ours lacked highs above 2 kHz for the whole note, and the brighter one was chosen by ear on a second listening page. A saved version keeps what it had.
- (0.7.6) J-PRO, its own sounds: before any turn, POLY-MOD's FILT ENV and OSC B knobs each show the amount they have (ten sounds showed OSC B's amount on FILT ENV until one was turned; the sound was right; QA Y76-1).
- (0.7.6) Editor protocol: YEI_LOADSTAT (93) reads the processor's load, the longest audio buffer and the notes let go since its last reset, for measuring how many notes each synth holds (`tools/yei_load.py`, over USB-MIDI; nothing is saved).
- (0.7.6) J-MINI: the RANGE and WAVE selectors of the three oscillators move one position a click however fast they turn (a quick turn jumped from the first position to the last).
- (0.7.6) LIM on the pages of round knobs and PADS: a reduction of 10 dB or more is drawn whole (its last digit was cut on redraw and reached FADERS).
- (0.7.6) J-106, PADS page: PULSE is drawn as its wave, as SAW (the word touched LFO's).
- (0.7.6) Every synth: while the BPM knob turns, and for 3 s after its last move, pad 16 blinks red on the beat (JJ).
- (0.7.6) Editor protocol: YEI_LOAD (90), YEI_STORE (91) and YEI_NOW (92) load a preset as < and > do, save what plays as BT does and tell which preset plays; SOUND_VER (103) gives each J- engine's sound version. YEI_INFO answers format 2.
- (0.7.6) J-PRO, its own sounds: POLY-MOD's FILT ENV and OSC B knobs act from the first turn (OSC B did nothing until a POLY-MOD pad had been pressed, and that pad then dropped what had been turned; QA Y75-3). The sound is the same until a knob moves.
- (0.7.6) J-PRO: Random Arpeggiator at the others' level (half a dB up; QA Y75-2).
- (0.7.6) TUNE on the panels' knob pages turns faster when turned fast, as the other knobs (J-106, J-MINI, J-FISA, J-B3, J-DX7; QA Y70-36).
- (0.7.5) MENU > BEND: the number on the screen follows the value at once (it changed, and the row kept showing the old one until another row was chosen; JJ, QA Y75-1).
- (0.7.5) J-PRO, the original's programs: WHEEL-MOD's FREQ B with B in LO FREQ moves B's rate (Random Arpeggiator: the wheel did nothing).
- (0.7.5) J-PRO, the original's programs: LO FREQ's rate as measured on the rev. 2 at four places of B's FREQUENCY (0.53 Hz at 0, 7.75 at 3, 12.5 at 4, 25 at 5.5; 0.7.2 to 0.7.4 ran 1.5, 2.1 and 3.6 Hz at the last three). Random Arpeggiator, Pulse Width Mod, Sweeping Harmonics, Flutes and the others with B in LO FREQ change; a sound saved from one of them too. Between 0 and 3 and past 5.5: an estimate.
- (0.7.5) J-PRO, the original's programs: B in LO FREQ on the filter at a low POLY-MOD amount does less (Flutes: no flutter beside the note, as the rev. 2). Between 2 and 10: an estimate.
- (0.7.5) J-PRO: the noise has a generator a part (shared engine; the first part's sequence as before).

- J-PRO, the original's programs: the LFO's square and sawtooth go one way, up from the note and back to it, as the original's (its manual: they "generate only positive values"); a trill went a semitone under the key played as well. The triangle stays about the centre. Heard with the wheel up: Flutes, Slow Sync Sweep (square), Descending PW Mod (sawtooth).

- FX also turns the four faders to their FX bank (REVERB, DELAY, CHORUS, DRIVE), as FADER BANK would.
- J-PRO: F-ATTACK goes on from the original's 8.4 to its 10 (the value stopped at 8.4 and the number jumped); an older build opens such a sound at 8.4. What is saved sounds the same; the times past 6 follow the service manual's law and are not measured (about 42 s at 10).

- J-C80's HPF, J-106's FREQ and J-OBX's CUTOFF: a turn of the knob is a smooth ramp, as J-PRO's CUTOFF since 0.7.3 (each click was heard as a step).

- J-PRO, the original's programs: CUTOFF goes on under its old bottom to the original's 0.0, a step at a time (with KEYBOARD it stopped at 1.9 and jumped to 0.0).
- SEQ PLAY and SEQ REC blink, about once a second, while something plays or records (0.7.3 said they breathe: those LEDs are on / off).

- A pad pressed from a knob page shows its page of pads at once (the screen only: the knobs keep editing their page, and the first knob turned, or KNOB BANK, shows that page again). The pad acts on that first press.
- (0.7.3-test, JJ) The pages with four knobs (ARP held, ..) name them K5 .. K8, the knobs that turn them on the SMK-37 (they said K1 .. K4).
- (0.7.3-test, JJ) A cutoff knob turned slowly is no longer a staircase (J-PRO, J-MINI, J-C80: a step of the knob was a semitone, applied at once; now a ramp of ~37 ms, and a fast turn lands sooner than before), nor J-PRO's ENVELOPE AMT (1.5 to 2.5 semitones a step).
- J-PRO, the original's programs: POLY-MOD's OSC B on the filter, in LO FREQ, less than in proportion at a low amount (Flutes: the original's sway is 1.5 to 2 dB at 3.6 Hz, ours was 7.4), and with B at audio rate 5.7 octaves, not 1.8 (Filter Modulation and Echo-Repeat against the original, in third octaves: 19 and 14 dB off before, 3 and 4 now); CUTOFF's bottom reads 0.0 also with KEYBOARD off (it read 1.9).
- SEQ PLAY and SEQ REC are always lit (they step the synths); breathing while something plays or records.
- (0.7.3-test, JJ) The FX page's first knob is the tempo, BPM 40 .. 240, on the 11 synths (an external clock leads: CLOCK IS EXT); INSERT has no knob any more, nor INSERT MIX, and the TAP pad is gone: pad 16 is free and dark. A sound stored with an INSERT sounds as it did, and for it alone pad 16 is INS, to put it out and back.
- J-PRO: the LEVEL of 13 of the original's programs (QA Y70-39: Muted Clav with its new DECAY reached the limiter with 4 notes; Uni Glide too loud, Harpsichord, Elec Piano, Random Arp and Noise Sweep too quiet).
- Test page: the install goes on with the tab out of view (the web installer's fix: its waits on a worker's clock, a Web Lock held while writing).
- J-PRO: the two FREQUENCY knobs no longer move each other (each goes its whole way over the other; B up to 60 semitones over the transposition), nor the CUTOFF of a sound whose filter follows the keyboard; B FREQUENCY is accelerated like A; F-ATTACK's top reads 10.0. (JJ: every knob is swept end to end before a build; QA Y70-16, 32, 33, 34.)
(in development)
- J-PRO, the original's programs: LO FREQ's rate follows the knob as a pitch (0.5 Hz at 0, twice every two marks); oscillator B moves A's pulse width and the filter less; DECAY and RELEASE past 7.5 are shorter; Muted Clav has a DECAY (its sheet's drawing has none).
- J-PRO: the MIX and B PULSE W knobs turn as fast as the others; PULSE W's ends read 0.0 and 10.0.
- J-PRO engine: two or three of B's waves with POLY-MOD at its most no longer overflow.
- Test builds are numbered (0.7.1-test, 0.7.2-test ..), in INFO and in the unit's name; the test page says which build the unit has and if the page's is the same one.
- J-PRO: a sound saved before keeps its sound when CUTOFF is turned below its old top; a CC on CUTOFF drops the steps past the top.
- Round knobs: a page with a name wider than its cell (MOD MIX, CUTOFF pages) redraws by cell too.
- J-PRO: on the original's programs the pulse closes at the ends of PULSE WIDTH, as the original's: silent at 0 and at 10 and where POLY-MOD or the wheel push it past. Release Repeat (oscillator A is heard on the release only), Delayed Harmonics and Pulse Width Mod change.
- J-PRO: oscillator B in LO FREQ modulates with the wave that is lit (SAW, TRI, PULSE), as the original; before it was always the triangle. Random Arp, Saw Arp and Desc PW Mod change. A sound saved before keeps the triangle until LO FREQ, B's KEYBOARD or one of B's waves is pressed.
- J-PRO: B's KEYBOARD switch, a pad (PADS 2, OSC B).
- J-PRO: on the original's programs CUTOFF goes on to 10 (Harpsichord and Oct Sawteeth ask for 10: brighter on the low keys).
- J-PRO: the original's programs' UNISON plays the lowest key with the voices tuned alike (Uni Glide, Noise Sweep).
- J-PRO: the MOD page in the panel's order (WHEEL-MOD before GLIDE), SOURCE MIX reads L5 .. 0 .. N5, FILT ENV.
- A round knob that turns redraws its own cell only.

- The knobs answer at once again (JJ: "as of rubber" with the round knobs): a round knob is drawn from a table, the same pixels at a fraction of the work, and a value no longer waits for the screen.

- J-MINI as the original's panel (JJ): four knob pages in its order (CONTROLLERS, OSCILLATOR BANK, MIXER, MODIFIERS) and FX; each oscillator its RANGE (LO to 2') and its six waves, oscillator 1's volume, NOISE white or pink, the MODULATION MIX of two sources to the oscillators and the filter; the pads a switch each. A sound saved before sounds the same.
- J-106: the pads a button of the original's panel each (POLY 1 2, RANGE 16' 8' 4', PWM LFO, PULSE, SAW, VCF INV, VCA ENV, CHORUS OFF I II, PORTA), in groups with their names. HPF is the VCF page's knob; TOUCH is MENU > VELO.
- J-PRO: oscillator A's PULSE WIDTH knob answers at once (it came up to half a second late).

- J-PRO: SOURCE MIX, the knob of WHEEL-MOD that goes from the LFO to noise, on the MOD page. Sounds saved before keep the LFO alone.
- Round knobs, four over four with the value inside and the sections' names, on every synth's knob pages (J-PRO had them): J-106, J-MINI, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT, J-8, J-DX7 and J-OBX. Their knobs are now in the order of each original's panel, left to right (UX's table); J-B3 and J-FISA open on BARS and VOICES; J-106's INSERT is the FX page's first knob, as on the others (VOLUME stays on the FX faders). No value or sound changes.
- J-PRO, the original's 35 programs: their times and their filter as measured on the original, a note at a time, in two recordings (they were calibrated on one phrase with chords). ATTACK 0.28 ms x 3.2 per mark (10 to 90 %), DECAY and RELEASE a tau of 0.145 ms x 3.2 per mark: three to six times shorter than before; the filter envelope's ATTACK by its own curve; CUTOFF with KEYBOARD two and a half octaves lower and following the key, not TRANS; without KEYBOARD from 8.2 Hz; ENV AMT 1.12 octaves a mark (`PM_LAW` 3; it was 0.9). PULSE WIDTH 12 % a mark with the square at 4.7 (it was 8.2 % around 5). Their levels again. A sound saved from these programs in a 0.7 test build keeps its law (`PM_LAW` 2) and its sound; the 24 own sounds are unchanged. The panel shows ATTACK, DECAY, RELEASE, F-ATTACK and CUTOFF by the new laws.
- QA's review of the round knobs: EDITED and J-FAV show on the thin band, left of the number (they were gone from the round knobs' and the PADS pages); a delay TYPE of ANALOG reads ANLG where only four letters fit; the round knobs draw with fewer square roots, the same picture.
- J-PRO's knob pages are eight round knobs, four over four (JJ): each with its value inside, its whole name under it and its section's name over it; the knob moved last is filled in the synth's colour. The band and the footer are the thin ones of the PADS page. MOD's LFO FREQ and GLIDE move to knobs 3 and 4 (the top row). The other synths keep their bars for now.
- J-PRO's knob pages: the sections' names over the bars, a line under each, as over the pads (MOD: POLY-MOD, LFO, GLIDE; OSC: OSC A, OSC B, MIXER; FILTER: FILTER, FILTER ENV), and which page of pads is up (PADS 1 / PADS 2) in the footer. The pads' line says SEQ WHEEL where SEQ is the wheel.
- Pads: one that is off glows at 6 % (3 % with MENU > LEDS at DIM LO), it was 20 %: far too bright on the keyboard; the colour is rounded so its hue stays.
- QA's review of the 0.7 test build (J-PRO): a saved sound keeps OSC B's pulse width above the middle (it came back at the middle; sounds saved with the 0.6.8 test build too); A PULSE W turns below 5.0; SEQ on a sound with WHEEL-MOD is the wheel all the way (it said VIBRATO and did nothing); PARA lists the four pages; the original's programs are in tune by MIDI IN (TRANS by octaves); the RELEASE pad works in every sound; MIDI LEARN takes A FREQUENCY, B FREQUENCY and B PULSE W; KNOB BANK followed by MENU no longer changes the page on the way back.
- J-PRO: every switch of the original is a pad of its own, on or off, on two pages of pads split as the panel reads from the left: PADS 1 POLY-MOD, LFO, WHEEL-MOD; PADS 2 OSC A, OSC B, the filter's KEYBOARD, UNISON, RELEASE. KNOB BANK twice (within 0.35 s) shows the pads and changes their page; on J-PRO one press of KNOB BANK acts after that wait.
- Pads' lights (J-PRO): a pad with no function is dark, one that is off glows at 20 % (`YEI_PAD_OFF`), on is full; the shades by option are gone there.
- J-PRO's engine: the LFO's three shapes can be on together (their sum), WHEEL-MOD reaches FREQ A, FREQ B, PW A, PW B and FILTER each on its own. Saved sounds are untouched (`PRO_LFS`).
- The PADS page of every synth: a thinner band (the preset's name and number) and footer, the pads' rows further apart, larger labels where they fit, waves drawn as on a panel, the sections' names over their pads (J-PRO).
- Pads with several options show the chosen one as their label on the PADS page, on ten more synths (RNG 8', LFO SAW, V1 TRI, HPF 2 ..): a table by the pad's function (`yei_panel.h` `opt`), each line 30 px at most (`tests/yei_render.c`).

- **J-PRO: the panel in the order of the original's** (JJ). Four knob pages, MOD, OSC (the one it opens on), FILTER
  and FX; the pads left to right as the original's switches: POLY-MOD's three destinations, LFO SHAPE, WHEEL-MOD's
  three destinations, UNISON, A SAW, A PULSE, SYNC, B SAW, B TRI, B PULSE, LO FREQ. RANGE, VOICE, KEY TRACK and GLIDE
  left the pads: KEYBOARD and GLIDE are knobs, the octave is the two FREQUENCY knobs'.
- **J-PRO: every knob reads as the original's**, 0.0 to 10.0 by its own law, so that a program's sheet can be checked
  against the screen control by control. The mixer keeps the sheet's levels, a knob keeps its value when its switch
  is off, and an oscillator with no wave lit is silent.
- **J-PRO: WHEEL-MOD.** In a sound that has it, the mod wheel brings the LFO to the destinations lit (FREQ of A, B
  or both, PW, FILTER); the noise source is not there yet. Sounds saved before keep the wheel's vibrato.
- The original's programs: the LFO shapes were one off (SAW read as TRI, SQUARE as SAW); corrected.
- **The original's programs: tuned as each sheet's text says.** The two FREQUENCY knobs were read as an even scale,
  which the original's is not: 29 of the 35 programs were out of tune or had the wrong interval between A and B.
- **J-PRO: the original's long decays and releases** (up to some 20 s) in the original's programs; RELEASE off and
  GLIDE without UNISON keep their knob's value and do what the original does. Sounds saved before: as they were.
- **Pads with several options show a shade of the synth's colour** at full light instead of a dimmer light, on the
  eleven synths (JJ); J-PRO's also show the option chosen as the pad's label on the PADS page. The faders' ADSR reads
  0.0 to 10.0 as the original's on J-PRO.

- **J-PRO**: 35 of the original's factory programs, set as its panel had them, come first in its list (1 to 35); J-PRO's
  own 24 follow (36 to 59). What you saved, your favourites and the last sound played keep their sound: only the numbers moved.
  A Program Change follows the list: 0 is now Brass, and Sync Sweep, 0 before, is 35. If you wrote an order of your own
  with the web editor, J-PRO still opens on Sync Sweep: Reset order and Write order there give the new one.
  A first reading: to be played and compared with the original, one by one. Three are left out (two need the filter to
  sing by itself, one is a slow effect).
- **J-PRO**'s engine has what its panel lacked: the level of A, noise, both waves of A at once, B's waves added, B's own
  pulse width, POLY MOD with its two amounts and three destinations, B's FINE, the vibrato on A or B alone, and A's
  FREQUENCY above the key. No control shows them yet; the sounds you saved play as before.
- MENU > CONTROL has LEDS and SCREEN OFF again: what you had set in 0.3 kept working in 0.6.6 and 0.6.7 with no way to change it.

## LIVEnPERF Yei Edition 0.6.7 (beta) — December 2026

- **J-106**: no faint hiss behind a sound with CHORUS, the one you could hear as a note faded. The chorus mixed its two
  signals with too few bits; the sound itself is the same, in the factory presets and in what you saved.

## LIVEnPERF Yei Edition 0.6.6 (beta) — December 2026

The first public release since 0.3: 0.4, 0.5 and 0.6 to 0.6.5, below, were test builds. What changes for a keyboard with
0.3: `release/notes-0.6.6-en.md`.

**The same engines as LIVEnPERF.** The sound of all eleven synths is now one copy of the code for both firmwares
(`shared/engines`): what is fixed or made lighter in one is in the other. The sounds you saved, and every factory preset but
the three below, play exactly as in 0.6.5.

- **J-8**: SYNC is cleaner, far less of a harsh noise around high notes. Heard in Sync Bass, Sync Brass and Sync Lead, and in
  any factory preset when you turn SYNC on. A sound you saved keeps the SYNC it had: load the factory preset again for the new one.
- No thump when you change SPEAKER EQ while it sounds.

## LIVEnPERF Yei Edition 0.6.5 (beta, test) — December 2026

The synths measured against recordings of the real instruments, note by note. **The sounds you saved play exactly as
before** (go BACK TO FACTORY for the new version).

- **J-C80**: both filters follow the key, an octave an octave, as the original's: high notes open up, low ones stay round.
  Fat Bass, Deep Bass and Wah Bass have their BRILLIANCE set again for it.
- **J-B3**: played by the original's service manual. A tone two keys share adds up, always the same, and a big chord is
  as loud as before; every note of a
  rolled chord gets its percussion, which dies away as the original's capacitor and comes back once all keys are up; FAST
  is louder than SLOW. The vibrato is half as deep, smooth, at 7 Hz. The lowest octave of the 16' bar folds back, and
  Organ Bass plays as the pedals.
- **J-PRO**: Sync Sweep is brighter and its filter follows the key.
- **J-CZ1**: PD Brass and PD Strings set again: the brass opens at once and closes in a second, without vibrato; the
  strings come in sooner and stay open.
- **J-OBX**: each voice has its own place between left and right, uneven as in the original, with the same total width. The
  4 POLE pad no longer clicks.
- J-106: compared too, 25 sounds; no change was needed.
- No click when SPREAD comes in from 0 or goes with VOICE, BASS, ASSIGN or UNISON on held notes, nor when you turn J-DX7's
  FEEDBACK, or DRIVE on J-B3 and J-FISA.

## LIVEnPERF Yei Edition 0.6.4 (beta, test) — December 2026

Six synths closer to the instruments they are inspired by, from the originals' service manuals. Their factory presets are
set again and sound different; **the sounds you saved play exactly as before** (go BACK TO FACTORY for the new version).

- **J-106**: the envelope, the LFO and its DELAY run as the original's own program does, step by step; the filter's CUT
  curve is the measured one and its resonance is in tune; the LFO moves the filter twice as far; the pulse width covers its
  whole range; the noise has the original's filter. CHORUS II is as deep as I, the chorus adds to a dry sound that stays,
  and what it adds is softer above 9 kHz.
- **J-OBX**: set by a recording of the real instrument. The oscillators stand about 20 cents apart, not 8; the notes open
  to both sides (0.6.3 had them too close to the middle). The filter stays open longer, then shuts fast; notes end clean;
  the resonance is gentle until the top, then sings; the square LFO goes one way only and the noise is pink.
- **J-MINI**: the filter has its own contour (F-ATTACK, F-DECAY, F-SUSTAIN), up to 8 octaves. EMPHASIS stays in tune over
  the whole CUTOFF range, and with TRACK on FULL you can play the whistle. Square and pulse are as loud as the saw, the
  pulse gets as narrow as the original's. Oscillator 3 has its own interval and wave.
- **J-PRO**: the filter has its own envelope (F-ATTACK to F-RELEASE), which also drives POLY MOD; the faders are the
  volume's. Clean SYNC, sweeps up to four octaves, deeper POLY MOD, resonance in tune at any cutoff, very narrow to very
  wide pulses, drier note endings. KEY TRACK pad: OFF, 20 %, FULL.
- **J-C80**: the sine goes straight to the output with its own SINE LEVEL, both filters resonate, and the filter has its
  own envelope (F-ATTACK, F-DECAY). A harder touch is brighter for the whole note; pressure adds brightness and level
  smoothly. Pad 1 is RING MOD: OFF, SLOW, FAST; the sound gets about 4 dB softer with it.
- **J-CZ1**: the top treble is a little softer, like the original's output.
- Off the panel to make room: LFO DELAY and TUNE on J-MINI and J-PRO (TUNE is in MENU), LFO > AMP on J-PRO, UNI DETUNE, LFO
  DELAY and TREMOLO on J-C80. INSERT is knob 1 of the FX page on J-MINI and J-PRO.

## LIVEnPERF Yei Edition 0.6.3 (beta, test) — December 2026

- **The rotary slows down to a stop** on J-B3 and J-FISA when you switch it OFF, as a real one does: from FAST the high
  rotor takes about 2 s and the low one about 6. It was cut at once. Another preset still comes in without it.
- **J-OBX keeps its notes together.** Its presets put one note left and the next one right, some all the way; now they
  move a quarter as far.
- **J-OBX's presets are brighter, its basses above all**, which had almost nothing left over their lowest harmonics. The
  filter's resonance also gives way a little on loud sounds, as an analog filter's.
- **No function twice.** MONO and UNISON are one pad, VOICE (POLY, MONO, UNISON), on J-PRO (pad 3), J-C80 (12) and J-DX7
  (10). The pads this frees: POLY MOD on / off (J-PRO 1), VIBRATO (J-C80 10), LFO TRIG (J-DX7 11).
- Knobs that repeated a fader or a pad have a function that was missing: on J-DX7 ATTACK, DECAY, RELEASE and CHORUS are now
  TREMOLO, UNI DETUNE, TUNE and SPREAD; on J-FISA ROTARY, CHORUS and REVERB are LFO WAVE, TUNE and INSERT MIX; on J-B3 the
  same three are LFO WAVE, VIB DELAY and GLIDE; CHORUS is UNI DETUNE on J-C80 and GLIDE on J-CZ1. The chorus's amount is
  fader 4 of the FX bank, the reverb's fader 2, the rotary is its pad.
- A pad that shares its amount with SEQ (J-C80 VIBRATO with TOUCH, J-MINI GLIDE) no longer comes back with SEQ's value
  instead of yours.
- Your own saved J-OBX sounds keep their old width and filter: go BACK TO FACTORY for the new ones.

## LIVEnPERF Yei Edition 0.6.2 (beta, test) — December 2026

- **J-MINI plays chords again.** Fat Brass, Init, Sweep Pad, Fat Stab, Soft Brass, Brass Stab, Hollow Pad and Tine Bell
  are POLY, as in LIVEnPERF, where the engine comes from; since 0.1 all 24 presets had been mono. The basses and leads
  stay LEGATO. Fat Stab, Brass Stab and Tine Bell are a little quieter, so a 4-note chord stays clean.
- **J-MINI pad 12 is VOICE** (was LEGATO): POLY, MONO (each note starts again), LEGATO, in three steps of light, on any
  preset. A sound saved in POLY loads in POLY.
- Your own saved versions of those 8 presets, also in J-FAV, stay mono and at their old LEVEL: go BACK TO FACTORY to get
  the new ones. A bass or lead switched to POLY can reach the limiter with a loud chord (LIM): lower its LEVEL.
- **The overall VOLUME is back where you left it** when you switch on (it was always 7.1). It is kept at the first short
  silence after you move it, or after 10 s if you play on; a volume under 1.0 is not kept, so the keyboard never comes back
  mute.
- **The battery's percent moves again**: a rounding kept the number of the power-on for hours, charging or not. The
  table it reads was corrected with it.

## LIVEnPERF Yei Edition 0.6.1 (beta, test) — December 2026

- **J-106's chorus makes the sound louder, as on the original.** Its output was halved, so a preset lost 3 dB on
  average when the chorus came on. The dry signal now stays and the chorus is added to it, with the proportions measured on the
  original hardware (the KR-106 project): it gains 3 dB on average. Switching OFF, I, II and I+II over held
  notes no longer steps. J-106's presets were levelled again, so they are as loud as the other synths'.
- **The keyboard comes back on the sound you were playing.** The preset was only kept after 10 s of silence; it is now
  written at the first short silence after you choose it, or after 10 s if you play on without one. Changes to a sound still need a SAVE.
- **Notes after a pause start on time**: the memory's own writes that stop the sound for a moment now wait for 3 s of
  silence (some came after 0.3 s, where a note could be late), and the session's autosave is written less often (TUNE,
  REV TYPE and the tempo still about 10 s after you change them, at most once a minute).
- **J-8's presets come dry**: no reverb, delay or drive send, as the other synths'.
- Your own versions of J-106 presets that use the chorus, saved before, play about 6 dB louder than the factory ones and loud
  chords can pump: lower
  LEVEL and save again. Your own versions of J-8 presets keep the reverb they were saved with.

## LIVEnPERF Yei Edition 0.6 (beta, test) — December 2026

**Three new synths**
- **J-8**: an eight-voice polysynth after the classic of 1981: two oscillators with SYNC, LOW FREQ and CROSS MOD, PWM,
  high-pass, a 12 / 24 dB filter, two envelopes. Its voice is Mini-Ju08's by Stephane Schmitz (GPL-3.0-only), its 64
  presets his patches converted.
- **J-DX7**: a six-operator FM synth, 32 algorithms, 64 sounds written for the Yei Edition (no factory cartridge). The
  pads switch the operators.
- **J-OBX**: a two-oscillator polysynth with a 12 dB filter or 4 POLE, SYNC with its envelope sweep, UNISON, 48 presets.
- The synth round is J-106, J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, J-BEAT, J-8, J-DX7, J-OBX, J-FAV.

**J-CZ1, a new engine**
- **J-CZ1** sounded unlike the 1980s phase-distortion synths it is named after; its engine is new and follows their
  sound chip's arithmetic (after the description in MAME's `upd933.cpp` by Devin Acker, BSD-3-Clause; see CREDITS.md).
  The eight waves are the chip's: the resonance waves are a sine at up to 16.9 times the note's pitch under the saw,
  triangle or trapezoid window (before: at most 5 times, with a step in the wave), DOUBLE SINE is a sine an octave up
  that bends into the fundamental (it was the other way round), and DCW reaches the full bend (before it stopped at
  about the 15th harmonic of a low note; now the saw, square and pulse open up to the top, limited at high notes as
  the chip limits them). DCW moves smoothly inside a block. The amp's envelope moves the level in dB (the instrument's
  slow swells and long tails), RING is line 2 multiplied by line 1 with line 1 still heard, NOISE is new (line 2's
  pitch jumps at random), and the output has the chip's 11-bit phase, 12-bit wave and its level steps.
- **Line 2** is a real second oscillator: its own wave (LINE 2 WAVE; SAME = line 1's), pitch (LINE 2 PITCH, 0 to 48
  semitones above line 1), level and DETUNE. **The DCW envelope** has its own ATTACK, DECAY, SUSTAIN and RELEASE on
  the ENV page once pad 15 (DCW ENV) is lit; dark, it follows the four faders as before. DCW KEY FLW (0 to 9) makes
  high notes duller, as on the instrument; the presets also use an amp key follow (high notes shorter) and a pitch
  envelope (the brass's scoop).
- **Panel**: DCO = WAVE 2, DCW, DCW ENV, DETUNE, LINE 2 WAVE, LINE 2 PITCH, LINE 2 LEVEL, CHORUS; ENV (MOD before) =
  DCW ATTACK, DECAY, SUSTAIN, RELEASE, DCW KEY FLW, VIB DEPTH, LFO RATE, LFO DELAY; LEVEL is K8 of FX, as on every synth. Pad 12 is
  RING/NOISE (MIX, RING, NOISE), pad 15 DCW ENV (LFO WAVE before). SUB OSC, FOLD, GLIDE's time, LFO > DCW, TREMOLO,
  TUNE and SPREAD left the knobs (GLIDE keeps its pad).
- **The 24 presets are voiced again** as the sounds those synths are known for, dry (the chorus send only): PD Brass,
  PD Strings, PD E.Piano, PD Sub Bass, Reso Lead, Glass Bell, PD Organ, Clavi, Soft Pad, Saw Pad, Sweep Pad, Air Pad,
  Wire Pad, Ring Pad, Digi Harp, Bright Keys, PD Bass, Square Bass, PD Lead (Fold Lead before), Sqr Lead, Reso Sweep,
  Metal, Pluck, Init. They keep their numbers and are as loud as J-106's.
- **Your saved J-CZ1 sounds** keep their place, name and every value, and play on the new engine: one line (two with
  DETUNE or RING, as before), the DCW envelope on the faders, no key follow. They do sound different: brighter at the
  same DCW, the resonance waves about three times higher, DOUBLE SINE the right way round, a slower-starting attack.
  SUB OSC and FOLD of a saved sound still sound but have no knob. BACK TO FACTORY gives the new preset.

**Favourites**
- **J-FAV** (USER before): the last stop of the synth list, up to 32 of your sounds from any synth, empty as shipped.
  BT held 2 s saves the sound you are playing into it (a copy: editing the original later does not change it); a
  favourite plays on its own synth's panel. While empty it is a stop that says J-FAV EMPTY: HOLD BT.
- **SEQ PLAY** goes to the synth before, **SEQ REC** to the next (held 2 s it still goes back to factory);
  **both together** go straight to J-FAV from any synth. SEQ PLAY no longer switches a function of each synth: those
  are on pad 3 (below) or on their knobs and pads. SEQ is unchanged.

**Pads, faders, screen**
- **TAP is pad 16** on every synth (pad 3 before), red and always lit, and works as a button: a soft tap and a hard one
  count alike, from the moment the finger comes down (before, it was taken up to some 25 ms later, as the screen got to
  it, and the tempo's fraction was cut off: 119 for 120). The SYNTH pad is gone: SEQ PLAY / SEQ REC change synth.
- **Pad 1 is a function of each synth** (KNOBS before: the page of knobs is the KNOB BANK button's): J-106 HPF (its four
  positions), J-MINI DRIVE, J-PRO MONO, J-FISA, J-C80 and J-B3 TREMOLO, J-CZ1 and J-8 CHORUS, J-BEAT SNAP, J-DX7 MOD TIME
  (SHORT, NORMAL, LONG), J-OBX GLIDE.
- **The pads' light says the state**, the same way on every synth: off is dark and on is full; two options, least and
  full; three, least, middle and full; more, even steps; an OFF among them is dark. J-CZ1's DCW ENV, J-8's 24 DB, J-OBX's
  4 POLE, LFO TRIG and J-106's PWM, ENV +/- and VCA have two options and no off, so they are never dark now. J-DX7's
  operators are full when on (a modulator was dimmer than a carrier: the message says which). J-BEAT's drums are always lit.
- **No white pads**: all of a synth's pads are its one colour. J-DX7's, J-OBX's and J-FISA's are deeper on the LEDs, where
  they looked white (J-FISA's: TAP's red).
- J-106's **ENV +/-** does something when the filter's ENV is at 0 (61 of its presets): it was dead there.
- The **UNISON** pad, off again, brings a MONO sound back to MONO (it left it in POLY).
- **Pad 3 is a function of each synth**, one that no other pad or button has: J-106 TOUCH (the keys' velocity off, as
  the Juno-106, or on with the curve of MENU > VELO; the keyboard's setting, not the sound's), J-MINI, J-CZ1 and J-DX7
  VIBRATO, J-PRO UNISON (it had lost its switch), J-FISA and J-OBX CHORUS, J-C80 LAYER (I alone, II alone, both), J-B3
  DRIVE, J-BEAT LONG, J-8 KEY FOLLOW (it had no control).
- **Fader 4 of the FX bank is CHORUS** (DRIVE before; DRIVE keeps its knob on the FX page): the synth's chorus, also on
  the synths with no knob for it. On J-106 four zones: OFF, I, II, I+II. On J-BEAT it stays DRIVE. The knob on the
  screen lights up on whichever page has it, and FADER BANK says what the four faders are.
- **LIM**, beside KNOBS at the bottom of the screen: how many dB the output limiter takes off right now, the peak held
  a second. Green 0: nothing; yellow: up to 3 dB; red: more.
- **LEVEL** (the sound's own) is the last knob of the FX page on every synth and on no other. **INSERT**, one more
  effect, which was there, takes LEVEL's old places: J-106 DCO K5, J-MINI FILTER K8, J-PRO OSC K8, J-FISA VOICES K8,
  J-B3 BARS K8, and FX K1 on J-C80, J-CZ1, J-BEAT, J-8, J-DX7 and J-OBX (their VOLUME is fader 1 of the FX bank).
- **Function pads: one press, one action**: a pad that bounced or was held hard could count twice. J-BEAT's drums and the
  keys play as before.
- MENU > VELO: BEND shows "-" on J-BEAT, whose drums do not bend (the row did nothing).

**Sound**
- **All the factory sounds are as loud as each other**, from one synth to the next too (J-BEAT 3 dB lower), and four
  notes played as hard as possible with VOLUME at 10 no longer reach the limiter (it took up to 18.7 dB off). Only the
  sounds' LEVEL changed. **Sounds you saved before keep their LEVEL**: they play about 7 to 12 dB louder than the new
  factory ones; turn their LEVEL (FX K8) down and save them again to match.
- **No more clicks** when you change preset or synth with notes sounding (the old sound fades out in 4 ms and the new one
  starts, no note lost), when a note is struck again, when there are more notes than voices, at the end of a gated note, in
  UNISON, and when REV TYPE, DLY TYPE, DRIVE or INSERT change. The effects' tails are no longer cut after the last note.
- **GLIDE works**: on, it could hardly be heard (an octave in about a hundredth of a second, 0.14 s with the knob at
  its top), it needed joined notes on the mono sounds and often had nothing to glide from in POLY. Now every note glides
  from the last one played, joined or not, in every mode; the pad's time is about 0.18 s an octave and the knob goes up to
  3 s. The sounds with GLIDE have their times set again; **one you saved glides more slowly than in 0.5**.
- J-106's HPF changes on a held note without a click.
- J-106's sounds with the filter's ENV inverted (NOISE SWEEP, HELICOPTER, FX SWEEP, THUD WAH) no longer thump when a note
  or a chord is played again. J-DX7's UNISON pad and J-B3's DRIVE pad switch without a click over a held note.
- J-PRO's SYNC sounds have no DC offset; the rotary speaker of J-FISA and J-B3 no longer breaks up on loud chords; the
  delay takes a loud chord without clipping.

**Saving**
- **Saving no longer cuts the sound.** Writing the memory stops the audio for some 20 to 45 ms, so everything now waits
  for silence. BT with something sounding says **SAVE: WHEN QUIET**: the sound is already kept, and it says SAVED once
  written, at the first silence, or after 5 s with the output faded down for a moment if you go on playing. The
  settings and the autosave only ever write in silence (SETTINGS: WHEN QUIET, if an arpeggio left in HOLD keeps them waiting). The web editor's writes wait up to 0.6 s.
- **Going back to 0.5**: back up in the web editor first. If 0.5 then saves a sound, coming back to 0.6 can lose your versions
  of J-8, J-DX7 and J-OBX presets, and versions you had deleted can return. The editor's backup does not carry a J-DX7
  voice sent to the keyboard and saved over a preset.

**Removed**
- **J-TAPE** is out of the Yei: its presets sounded alike, its tapes could not be part of the firmware and only one
  set fit at a time. Its engine, presets, editor card and tapes are gone; tapes already loaded stay unused in the
  user sample area. The preset numbers J-TAPE used stay reserved, so stored edits and orders read as before.

**Fixed**
- The web editor connects again when J-DX7's preset 64 has a saved version.
- With USB power the battery's bolt is drawn inside the battery, no longer cut at the screen's right edge.

## LIVEnPERF Yei Edition 0.5 (beta, test) — December 2026

**A new synth**
- **J-BEAT**, electronic drums (pink): every hit is synthesized, no samples, no patterns, no sequencer. 24 kits with
  INIT last, from the pieces of the classic drum machines (KIT 80, 10, 66, 55, 77, DEEP, TIGHT, PERC) to trap, house,
  techno, electro and lo-fi kits. The keys play the General MIDI drum map with the kick on the first C; pads 4 to 15
  strike KICK, SNARE, CLAP, RIM, HAT CL, HAT OP, three toms, BELL/CYM (the kit's own), KICK 2 and SNARE 2. Pages KIT
  (kit, tune, tone, decay, snap, accent, kick type, drive), MIX (each drum's level) and FX. SEQ = DRIVE, SEQ PLAY = LONG
  (longer decay). A drum struck again while it still rings fades its tail instead of clicking. SYNTH, < > held and PATCH now go J-106 ... J-B3, J-BEAT, USER; the web editor shows it.
- **J-TAPE**, a tape-replay keyboard (indigo), after the classic 1960s instruments that played a recorded tape per key.
  The firmware holds only the engine: **its sounds are tapes you load from the web editor** into the keyboard's user
  sample area (J-TAPE's TAPES card), one set at a time (FLUTE, STRINGS or CHOIR, offered as a separate download with
  their own licence; they are not part of the firmware). Without tapes it plays a plain tone and says NO TAPES - SEE
  EDITOR; the status bar names the set loaded. 24 presets, INIT last, each a way of playing the tapes (clean, worn,
  warped, dark, driven, short, octave up / down ..). Pages TAPE (WOW, FLUTTER, TONE, DRIVE, HISS, DRIFT, TUNE, LEVEL),
  PLAY (envelope, vibrato, chorus, spread) and FX. Pads: OCT - / 0 / +, WOW, FLUTTER, HISS, DRIVE, DARK, MONO, GLIDE,
  SWELL, LONG. SEQ = WARP (full wow while on), SEQ PLAY = VIBRATO. Its own velocity and bend in MENU > VELO.
  Loading tapes replaces what the user sample area held (the stock firmware rebuilds its own on its return).
  A load cut short says HALF SET - SEE EDITOR; the editor checks a file before sending anything. A retriggered or
  stolen voice and LEGATO to another tape fade the old tape out instead of clicking; each tape is tuned to its note.

**Playing**
- **HOLD works only with the arpeggiator**: with the arpeggiator off, NOTE REPEAT says HOLD: ARP IS OFF; turning the
  arpeggiator off turns HOLD off too.
- **SCALE changes the arpeggiator's type** (UP, DOWN, UP-DOWN ...; from off it starts it) and **CHORD its rate**
  (1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32). J-106's SEQ PLAY no longer changes the arpeggiator.
- **SEQ and SEQ PLAY are switches** on every synth: a tap turns the synth's function on and its LED lights; another
  tap turns it off. Loading another preset turns them off. Saving while one is on saves the preset's own value.
  On always adds (a preset that already has more keeps its own); a knob or pad that moves the value lets the switch
  go. J-CZ1's DCW OPEN and J-C80's LAYER SWAP sweep in the engine (~45 ms), and J-BEAT's DRIVE crossfades, so none clicks.
  J-106 VIBRATO / CHORUS, J-MINI GLIDE / VIBRATO, J-PRO VIBRATO / UNISON, J-FISA and J-B3 ROTARY SPEED / VIBRATO,
  J-C80 TOUCH / LAYER SWAP, J-CZ1 DCW OPEN / VIBRATO, J-BEAT DRIVE / LONG.
- **PARA lights its LED** and stays open while pad 1 changes the knob pages; PARA again or PATCH closes it.
- **GLOBE opens MIDI LEARN** from the panel: press GLOBE (its LED lights and the screen shows LEARN), turn a knob,
  send a CC from your controller; press GLOBE again or PATCH when done. Changing synth ends it too.
- Moving the octave does not move notes already sounding (as on other keyboards).

**Sound**
- **Each preset has its own LEVEL** (J-C80 and J-BEAT: first knob of the FX page); VOLUME stays the overall level.
- **Seven reverb types**: ROOM, HALL, SPRING, PLATE, CATHEDRAL, AMBIENCE, STUDIO.
- **The rotary is stereo** on J-FISA and J-B3: the sound turns between left and right as the rotors spin.
- J-CZ1 and J-B3 factory presets start without reverb, delay or drive, as the other synths'.

**Screen and names**
- The battery icon fits inside the screen.
- J-106's SYNTH pad and pad 1 use the J-106 blue.
- Preset names of every synth written like the J-106's ("Poly Brass", "Full Organ"), acronyms kept (PD, PWM).
- J-CZ1 presets renamed PD Brass, PD Strings, PD E.Piano, PD Sub Bass and PD Organ.

## LIVEnPERF Yei Edition 0.4 (beta, test) — December 2026

0.4 includes everything prepared for 0.3.1, which was not released on its own.

**Only synths**
- **Two new synths**: **J-CZ1** (phase distortion, after the classic 1980s digital synths: 8 waves, DCW, ring,
  unison; cyan) and **J-B3** (tonewheel organ: 16 drawbar registrations with three adjustable groups, percussion, key click,
  rotary; amber), 24 presets each with INIT last.
  SYNTH, < > held and PATCH go J-106, J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3, USER. Each has its own pages, pads,
  colour and velocity settings, and the web editor shows them.
- **What a synth does not use is gone**: the inherited drum kits, grooves, patterns, samples and their menus
  (SCALE LEDS, STEP PREVIEW, CHORD ENTRY, CLICK, COUNT-IN, tracks 2-4 channels, AUTO SELECT). The firmware is about
  165 KB smaller.

**Playing**
- **Pad 3 TAP TEMPO** (it was MANUAL): tap it in time to set the tempo of the arpeggiator and the delay.
- **PARA shows every parameter**: a tap lists the eight knobs of all three pages with their values; a tap again, or
  another page, goes back to the bars.
- **MENU > VELO > BEND** sets each synth's pitch bend range, 1 to 12 semitones (factory 2).
- **Two more velocity curves**: EXTRA SOFT and EXTRA HARD. The CURVE row now goes from OFF to the softest and on
  to the hardest: OFF, EXTRA SOFT, SOFT, LINEAR, S, HARD, EXTRA HARD.
- **HOLD** works as in 0.2 (it sustains the chord also without the arpeggiator); turning the arpeggiator off now also
  releases the notes it held, and HOLD stays on for the next chord.
- **J-FISA VIBRATO page, knob 3 = ROTARY** (OFF, SLOW, FAST).
- **SAVE asks first**: BT tapped once says SAVE? BT AGAIN; a second tap within 3 s saves (a load in between cancels).

**Screen**
- **New synth screen**: one black status line (synth, state, battery upright with its percent: green, amber under 30,
  red under 15; messages take the whole line in amber for 2.5 s at least), the preset name a bit smaller, and a
  footer with the knobs' page (KNOBS), the preset number with EDITED above it, and the faders' bank (FADERS ENV / FX)
  big.
- **KNOBS (pad 1) in the page's colour** again, as in 0.2; **the PADS page stays** when you change synth.
- **The envelope view** (moving a fader on ENV) stays about 2 s.
- **The PADS page shows what SEQ and SEQ PLAY do** on the synth you are playing (e.g. SEQ DCW OPEN, PLAY VIBRATO).
- **Power-on comes back to the last preset you played** (RESTORE LAST is always on; it is kept about 10 s after you
  stop playing).
- **MENU only has what a synth uses**: no DISPLAY tab (the synth screen has fixed settings), and no HOLD, FX LATCH,
  BPM LOCK, SELECT, RESTORE LAST or MIDI IN; T1 CHANNEL is now MIDI CHANNEL, the channel the synth listens to
  (1-16 or OMNI; channel 1 by default). A CLICK, COUNT-IN or AUTO SELECT left on by 0.3
  is turned off.
- **FX, GLOBE and SCALE stay on the synth**: FX opens the synth's FX page; GLOBE and SCALE (and BT, KNOB BANK on the
  arpeggiator's settings) go back to the synth screen. The knob next to the arpeggiator's settings no longer changes
  preset, and turning a knob in PATCH goes back to the bars.

**Sound**
- **Factory sounds closer to the originals**: J-MINI, J-PRO, J-FISA and J-C80 load with REVERB, DELAY and DRIVE at 0;
  turn them up as you like. Presets you saved keep their own values.
- **The chorus is stereo** on all synths (the J-106 chorus already was).
- **INIT moves to the end** of J-MINI's and J-PRO's lists (24). **The numbers after it move one up** (J-MINI 5-24,
  J-PRO 6-24), and so does **Program Change** on those two synths; your saved versions stay with their sounds.

## LIVEnPERF Yei Edition 0.3 (beta, test) — December 2026

- **Presets in one list per synth**: J-106 1-256, J-MINI, J-PRO, J-FISA and J-C80 1-24, USER 1-32; no groups or
  banks on screen. < > step through the list and wrap; Program Change n loads preset n+1 of the synth you are playing
  (J-106 129-256: Bank Select CC 0 = 1 first).
- **Pad 16 SYNTH** goes to the next synth (J-106 -> J-MINI -> J-PRO -> J-FISA -> J-C80 -> USER), back to the preset
  last played on each. **Pad 3 MANUAL** sets the envelope to where the faders stand.
- **PATCH** browses with the pads: the top row the pages of 8, the bottom row the presets of the page; OCT- / OCT+
  move by 64 and on to the next list.
- **Same pads on every synth**: 1 KNOBS, 2 RANGE, 3 MANUAL, 16 SYNTH (13 LFO TRIG on J-106, J-MINI and J-C80; PM>FILT on J-PRO); pads 14 and 15 now hold one switch
  of each synth (e.g. J-106 GLIDE and UNISON, J-MINI OSC 3 and LFO WAVE). J-FISA has its eight registrations on pads.
- **No knob repeats a pad**: the knobs that only switched a wave or a route now set an amount (e.g. J-MINI OSC 2 WAVE
  and LFO DELAY, J-PRO UNI DETUNE and LFO>AMP, J-C80 CHORUS and LFO DELAY).
- **HOLD** is the NOTE REPEAT button (it was pad 14). With HOLD on, OCT- / OCT+ move the held chord.
- **ARP button**: a tap turns the arpeggiator on and off, held 0.6 s opens its settings (it was pad 15).
- **PADS page**: the fourth KNOB BANK page shows the 16 pads as on the keyboard, with their state.
- **FADER BANK** switches the faders between the envelope (ENV) and the effects (FX); the footer shows which.
  A fader takes over at its own position after the switch (no jump).
- **An unsaved edit is kept from a stray tap**: SYNTH or a PATCH pad asks for a second tap (NOT SAVED: AGAIN TO GO).
- **Velocity as LIVEnPERF's**: MENU > VELO sets, per synth, the CURVE (LINEAR, SOFT, HARD, S, OFF) and the
  MIN and MAX it gives. Factory: J-106 OFF, the others HARD from a MIN measured on the SMK-37's keys (0.2's NORMAL
  is LINEAR; a curve set in 0.2 is kept).
- **Messages stay 1.5 s** at the top of the synth screen (a new one replaces it at once).
- **PARA held** no longer opens the inherited engine picker (ENG, INIT, CLEAN): each synth sets its engine.
- **Mod wheel = vibrato** on all five synths.
- The second CPU core is off: the Yei plays one part, and the core only split parts.

## LIVEnPERF Yei Edition 0.2 (beta) — December 2026

0.2 includes everything prepared for 0.1.1, which was not released on its own.

- **No more clicks** when something changes while playing: VOLUME, track LEVEL, PAN and effect sends now glide per
  sample; the J-106 chorus fades in and out; changing preset (also by Program Change) fades the old sound out in
  under 3 ms; J-MINI and J-PRO retrigger without resetting the filter; J-C80's CUT and BRI glide.
- **HOLD works like the 106's**: it sustains the chord also with the arpeggiator off, a new chord after all keys are
  released replaces it, and only pressing HOLD again turns it off. Panic and All Notes Off clear it.
- **Jump between synths**: hold < or > for 0.6 s to go to the previous or next synth (J-106, J-MINI, J-PRO, J-FISA,
  J-C80); a tap still moves one preset.
- **Velocity per synth**: MENU > AUDIO > VELO SYNTH / VELO CURVE turns velocity on or off and picks a curve (SOFT,
  NORMAL, HARD) for each synth. The defaults keep the previous behaviour (J-106 without velocity, like the original).
- **Shorter preset names** so every name shows large on screen (e.g. "Brass Ens.", "Dark Piano", "Combo Org. II").
- The preset number in the footer uses proportional figures ("11" no longer looks spaced out).

## LIVEnPERF Yei Edition 0.1.1 (beta, not released) — December 2026

- **Install-cut protection** (from LIVEnPERF 0.8): the update loader writes the app's first sector last and checks it,
  and the update record is mirrored where the SMK-37's boot code finds it, so an update cut by a power loss resumes at
  the next power-on (not yet tried with a real cut on hardware).
- **New synth screen**: the preset name much larger, taller bars, a one-colour LIVEnPERF palette per synth, BANK and
  the preset number in plain figures, the synth's name in the header with the "Yei" signature.
- **Names**: J-106, J-MINI, J-PRO, J-FISA and J-C80 (formerly J-MONO, J-FIVE, J-COMBO and J-80).
- **Splash**: the LIVEnPERF picture with "Yei Edition" written on it, no text underneath.
- PAN (fader bank or CC) no longer marks the preset as changed: it belongs to the track.

## LIVEnPERF Yei Edition 0.1 (beta) — December 2026

The first release of the **LIVEnPERF Yei Edition**, by Jimmhy Araya, built on Jr-106 v0.7 (FLM Firmware Lab, Fabio
Lopes Music), Felucca (Hügelton Instruments) and the Ultramaster KR-106. GPL-3.0-only. Not yet tested on hardware.

- **Five synths in one firmware**, each with its own preset groups: J-106 (80s six-voice poly, Jr-106's voice,
  groups A-D), J-MONO (three-oscillator mono, LIVEnPERF's LADDER, group M), J-FIVE (five-voice poly-mod, LIVEnPERF's
  POLYMOD, group P), J-COMBO (60s combo organ, the WHEEL engine's combo registrations, group O) and J-80 (eight-voice
  dual-layer, the new DUAL engine, group E); U holds your own sounds.
- **One panel for all five**: eight knobs on three pages, the parameters always on screen, switches on the lit pads,
  the faders as the envelope, the arpeggiator. SEQ / SEQ PLAY are synth functions; there is no sequencer.
- **Transparent editing**: every preset, factory ones included, can be edited and saved over itself (BT tap), saved
  as a new sound in U (BT held), or taken back to factory (SEQ REC held). The preset is the whole sound, octave and
  level included. A wear-levelled preset store of its own in flash.
- **Yei editor** (`web/yei-editor/`): browse, back up, restore, reset and reorder the presets over USB-MIDI.
- **Browser emulator** (`web/emu-yei/`): the firmware compiled to WebAssembly, to try the five synths without a unit.
- The unit shows itself as **"LIVEnPERF Yei"** over USB; the ABOUT screen and the credits name the edition and keep
  every upstream credit. On screen the J-106 engine is called "J-106".

What follows is Jr-106's own history.

## v0.7 (beta) — December 2026

### Sound

- **New VCF**: the KR-106's model of the Juno-106's filter. The resonance loop goes through the BA662's
  differential pair, as on the hardware: the resonance lifts the input instead of thinning it, and the
  self-oscillation is bounded and clean. The filter's own noise lets a patch with only resonance start to sing.
- **The filter runs between notes**, as the real one: a self-oscillating patch sounds at once, at its level,
  instead of growing out of the noise.
- **Juno-60 curves for groups C and D**: the Juno-60's resonance curve, and its envelope's attack and release
  shapes (a release ends sooner from a lower sustain, as on the 60). A sound saved in the U group remembers
  whether it came from a Juno-106 or a Juno-60 patch.
- **No velocity**, as the Juno-106: every note plays at full level.
- **Patch levels matched to the KR-106's**, patch by patch: moving between patches no longer jumps in volume.
- **More headroom**: six loud voices through the chorus no longer clip (the chorus line is now 32-bit); this
  removes the saturation some patches had.
- **Quieter reverb tails**: the reverb now runs in 32 bits; its tails were grainy before.
- The **HPF** no longer leaves grit on quiet notes or an offset after them.
- **D34 Drawbar Organ** fixed: it was nearly silent.

### Panel

- **Values read 0.0 to 10.0**, like the Juno's sliders (128 steps underneath).
- **New knob feel**: a click at a time is the finest step; a fast turn covers the whole range in about 2
  seconds. The sound follows smoothly: a fast turn of FREQ is a sweep, not a staircase.
- **Faders pick up the patch's values**: a fader changes the ADSR only once it reaches the patch's value, so
  loading a patch and touching a fader never makes the sound jump. The envelope view shows the patch's ADSR in
  grey, the faders' in amber, and an arrow (▲ / ▼) under each fader still to move. Pad 16 (MANUAL) takes all four.
- **FX page, System-8 style** (TYPE / TIME / LEVEL):
  - K2 **REV TYPE**: ROOM, HALL or SPRING, each with its own size and damping
  - K3 **REV LEVEL**
  - K4 **DLY TYPE**: MONO, PING-PONG, STEREO or ANALOG (a bucket-brigade echo), each with its own feedback
  - K5 **DLY TIME**: 20 ms to 1.4 s, gliding like a tape echo
  - K6 **DLY LEVEL**
- Fixed: on the FX page, turning K4 could load another patch.

### Documentation

- README: the new FX page, the faders' pick-up, the values, no velocity, the new sound notes.
- New panel guide and screens.
- `tools/jr106/`: the generator of the factory patches (`gen_patches.cpp`, `j6map.txt`, `level_fix.txt`).

## v0.5 (beta) — 29 November 2026

The first public release: a 6-voice Juno-106 voice and its chorus, 256 factory patches (Juno-106 and Juno-60),
a U group of 32 slots, three knob pages, the ADSR on the faders and the Juno's switches on the pads.
