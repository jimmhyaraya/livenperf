LIVEnPERF HARDWARE TESTS (tools/hil)

A runner that tests the FM-1 or the SMK-37 Pro itself over USB (the same runner, protocol and suites for both: the
buttons and knobs are named by role, the keys are the 27 the FM-1 has, F3..G5 on the SMK-37): it reads the unit's counters (STATS), drives it like a person
would (the MIDI remote; on a test build the TEST command), records its USB audio, and writes a report.
The same suites run against the emulator (docs/emu/livenperf.wasm), so every test is written and checked
before it meets the unit. The protocol is in TEST-PROTOCOL.txt.

WHAT YOU NEED
  - Python 3.9+ and: pip3 install -r tools/hil/requirements.txt   (mido, python-rtmidi, numpy, sounddevice)
  - Node 18+ only for the emulator target, the screen comparison (--ref-wasm) and install_emu.
  - The FM-1 on USB, directly (no hub), charged. GLO > MIDI CHANNELS: CTRL on channel 1 (SAME, PLAY 1: the
    factory's) and GLO > REMOTE MAP the factory map (INIT brings it back).
  - USB audio (the gap / click analysis): the FM-1 as an audio input. On macOS 13 or later this needs the
    firmware's USB interface-order fix (Felucca #67, "F4"); without it the audio tests say "not captured" and
    everything else runs.

SAFETY
  - Every run first saves the unit's objects (songs, setlist, settings) in out/<time>/backup/, checked by CRC.
  - The quick, full and soak suites write nothing to flash: SHOW never saves, and REH is only played and stopped.
  - install writes firmware (tools/fm1_install.py) and only when given --packages; it checks after each step
    that the songs, the setlist and the settings are the same.
  - The TEST command exists only in a test build (LNP_TEST=1, livenperf-fm1-<ver>-test.fwsc from 2.1, before it
    felucca-<ver>-test.fwsc; never a Release). It is
    unlocked for 60 s at a time, and any real button, key or knob takes it back (except in WATCH, sub 10, where it
    drives nothing and only records the marks while a person plays: keylat_play).

RUN
  python3 tools/hil/hil.py --list                          the suites and tests
  python3 tools/hil/hil.py                                  quick: identity, backup, health, PLAY / STOP (2 min)
  python3 tools/hil/hil.py --suite full                     + SHOW, parts, 60 s of load; test build: latency,
                                                            screens (with --ref-wasm docs/emu/livenperf.wasm), watchdog
  python3 tools/hil/hil.py --suite keylat --play 30         test build: a key's latency, TEST's keys then 30 s of
                                                            a person playing single notes (T1-T3 selected, stopped)
  python3 tools/hil/hil.py --model pro --suite smk          SMK-37 test build (Pro or Elite: --model elite): its stage
                                                            pads, the faders' pickup, PLAY (a pad's note and pressure),
                                                            a pad's and a key's latency (TEST's pads and keys)
  python3 tools/hil/hil.py --model pro --suite smk --look   + smk_leds: a person looks at the pads for 12 s while it
                                                            plays (steady colours, no pink / blue flicker, each pad lit
                                                            in PLAY) and answers y / n; a song must be loaded
  --model fm1|pro|elite: the unit in your hands (its label; an Elite with an older firmware reports a Pro). The report
  names it with the port and the flash part (STATS); a run on the wrong board stops (exit 2). install needs it.
  python3 tools/hil/hil.py --suite soak --minutes 240       a night in SHOW, STATS every 4 s
  python3 tools/hil/hil.py --suite cpu                      1.1: CPU with 8 voices held, a preset of each engine
                                                            (LADDER, PHASE, the drives); out/<run>/cpu_engines.json.
                                                            Any build (no TEST); the selected track put back after
  python3 tools/hil/hil.py --suite install --model fm1 --packages NEW.fwsc OLD.fwsc
  python3 tools/hil/hil.py --target emu --fixture --suite full    the same on the emulator (a demo setlist)
  python3 tools/hil/selftest.py                             the runner itself, with a simulated FM-1
  python3 tools/hil/velmon.py --seconds 60                  read only: the velocities a person plays (SMK-37)
  Report: tools/hil/out/<time>/report.txt and report.json; a .wav where the audio showed a gap or a click.
  Exit code: 0 passed, 1 a test failed, 2 the FM-1 was not found.

LIMITS (suites.LIMITS, change with --limits FILE.json)
  CPU max 85 %, late audio blocks 0, voices shed 0, free stack >= 256 B, a flash write <= 80 ms,
  USB stalls 0, MIDI to action <= 20 ms, a key down to its first sample out <= 15 ms (keylat: the scan frame
  that saw the key, the audio block that took it, one I2S half; expected ~6-13 ms, 5.8 ms halves).

FILES
  hil.py         the command line and the report
  suites.py      the tests and suites
  targets.py     the FM-1 (mido + sounddevice) and the emulator (emu_bridge.mjs)
  lnp_proto.py   the SysEx: INFO, STATS, BK_LIST / BK_GET / BK_PUT, TEST
  audio.py       level, clipping, gaps and clicks in the captured audio
  emu_bridge.mjs the emulator as a target (and the TEST command's reference on its exports)
  selftest.py    the runner tested without a unit
  velmon.py      listens to the unit's MIDI out (sends nothing): each played velocity, then a histogram
