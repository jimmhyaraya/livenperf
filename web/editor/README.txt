LIVEnPERF web editor (web/editor, published as docs/editor: https://jimmhyaraya.github.io/livenperf/editor/)

Set up the live set on a computer and send it to the FM-1 over USB: setlist, songs (name, BPM, key, scale, time
signature, swing), parts, user grooves, pedal map, QUANT / COUNT IN, sound names, and a backup file.
Chrome or Edge on a computer, Chrome on Android (Web MIDI with SysEx). Safari, iPhone and iPad have no Web MIDI.
Without an FM-1: the emulator (opened by the Emulator button) or the Demo (a simulated FM-1, js/mock.js).

  index.html, css/, js/       the page (plain ES modules, no build step)
    js/format.js              the song and setlist formats, byte for byte as firmware/src/lnp_song.c
    js/proto.js               SysEx framing and the backup commands (after SLOOP's web/editor.html)
    js/store.js               the working copy: read, what changed, send, files
    js/sound.js               making and editing a song's sounds, heard on an FM-1 track (TRACK_PARAM, PRESET, DESC)
    js/backup.js              the full backup (file version 2): every object of the unit, restored by groups
    js/transport.js           USB (Web MIDI), the emulator (postMessage), the demo
    js/mock.js                the simulated FM-1 with the firmware's checks
  test/layout.mjs             the formats against lnp_song.c (compiled with gcc)
  test/protocol.mjs           read / edit / send / refusals / files against the simulated FM-1
  publish.sh                  runs both tests, then copies the page to docs/editor
  PROTOCOL.txt                the contract with the firmware

Only web/editor, docs/editor and the emulator page's bridge belong to the editor; the firmware is not touched here.

Before publishing a change to transport.js or the emulator's bridge, also run test/bridge.cjs (Playwright, the
editor and the emulator in a browser; docs/ served on :8766).
