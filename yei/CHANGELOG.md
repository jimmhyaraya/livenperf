# Changelog

## LIVEnPERF Yei Edition 0.3.1 (in progress)

- **KNOBS (pad 1) in the page's colour** again, as in 0.2: each knob page lights it in the colour of its bars on
  screen (FX a stronger one), the PADS page white.
- **The envelope view** (moving a fader on ENV) stays about 2 s (was 1.5 s).
- **The PADS page stays** when you change synth (SYNTH, < > held, PATCH); from a knob page the new synth opens on its
  first page, as before.
- **SAVE asks first**: BT tapped once says SAVE? BT AGAIN; a second tap within 3 s saves (a load in between cancels).
- **Messages stay 2.5 s** on screen at least (was 1.5 s); a new one still replaces them at once.
- **MANUAL (pad 3) with FADERS on FX** does nothing and says MANUAL: FADERS ON ENV (it used to set the ADSR from the
  FX faders' positions).
- **Factory sounds closer to the originals**: J-MINI, J-PRO, J-FISA and J-C80 load with REVERB, DELAY and DRIVE at 0
  (the originals had none); turn them up as you like. Presets you saved keep their own values.
- **INIT moves to the end** of J-MINI's and J-PRO's lists (24): it sat 4th / 5th between real sounds. **The numbers
  after it move one up** (J-MINI 5-24, J-PRO 6-24) and so does **Program Change** on those two synths; your saved
  versions stay with their sounds. J-C80's INIT was already last. The web editor shows the same numbers.
- **MENU > DISPLAY** without SCOPE and HOME (the Yei has no scope).
- **The chorus is stereo** on J-MINI, J-PRO, J-FISA and J-C80 (the J-106 chorus already was).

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
