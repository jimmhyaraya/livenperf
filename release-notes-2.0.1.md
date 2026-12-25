**BETA TEST.** LIVEnPERF 2.0.1 for the M-VAVE FM-1, SMK-37 Pro and SMK-37 Elite. Same data as 2.0: update straight from 2.0, nothing to convert. Coming from 1.x, read the 2.0 notes first (back up the unit).

## What is new
- ALGORITHM: on STAGE it still sets the tempo. On any other page it now works as KNOB 1 of that page. On SOUNDS, LAYER, MIX and KIT it does nothing (before, it could change the song's sound under the page).
- STAGE shows the chosen sound big. One step of SELECT changes the sound; a second step right after shows the list, and the big view comes back 1 s later.
- SMK-37: new pad mode ENGINE (STAGE > PLAY > SOUNDS > SONGS > ENGINE). Pads 9-15 pick the main setting of the chosen sound's engine, pads 1-4 and 5-8 two more settings in steps, pad 16 resets the sound as saved. In SHOW nothing is saved: the changes last until the next song or until you leave SHOW.
- Names follow 2.0 everywhere: PADS: SONGS (was SONG+TRACKS), the FADERS column SOUND (was TRACK), and the screen names a controller receives (MIX, LAYER, GROOVE, GRID, KIT, DRUM).
- SEQ in rehearsal opens the song's own groove in GROOVE.
- A sound edited and not stored keeps playing in its player. When no player is free the unit says LOST: SOUND NOT STORED.
- Pedal and remote: STOP on a NOTE 64-127 is kept. PART# by CC ignores a footswitch's press (64 or more) and the 0 that releases it.
- Names of 11 and 12 letters show whole, PUT ON included. QUANT help says COMES ON THE BAR. The SMK header says SONG.
- The SHOW help line is fixed: EDIT<SONG>GLO (SMK: BT<SONG>GLOBE). LATCH has its box in rehearsal too.
- BROWSE > USE on a sound whose samples are not installed only warns (SAMPLES NOT INSTALLED).

## Known issues
- A manual SAVE can cut the audio for about 0.1 s (cleanly, no click).
- The ACID engine fix is not in this version.
- Hardware-tested on an SMK-37 Elite. The FM-1 and the Pro run the same code through the emulator and the test suites.

## Files
`felucca-2.0.1.fwsc` (FM-1), `livenperf-smk37-2.0.1.fwsc` (SMK-37 Pro), `livenperf-smk37-elite-2.0.1.fwsc` (SMK-37 Elite). Check them against `SHA256SUMS.txt`. Use the package of your own model only.
