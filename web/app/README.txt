LIVEnPERF Companion - web app (web/app, published as docs/app: https://jimmhyaraya.github.io/livenperf/app/)

The phone app that goes with the FM-1, built once as a web app and later wrapped as the native app (Capacitor) for
iPhone and Android with the same code. Package 4 PREPARE today: setlist (order, add, remove), songs (name, BPM, key,
scale, time, swing), lyrics and notes kept on the phone, SEND TO FM-1, an automatic backup of the FM-1 on every
connection with history, share a setlist as a file.

Where it runs today: Chrome on Android, Chrome / Edge on a computer (Web MIDI with SysEx). Safari and every
browser on iPhone have no Web MIDI: on iPhone it needs the native app. Without an FM-1: Demo (a simulated FM-1)
or the Emulator (web only).

Stage rules (Jim: stability first; in SHOW nothing is destructive)
  - The app writes to the FM-1 only on SEND or RESTORE, one transfer at a time, never retried behind the person's
    back. In SHOW the firmware refuses every write (rc 6); while playing too (rc 3).
  - Cable out: noticed at once (port event) or within ~4 s (heartbeat PING only while idle). The app reconnects by
    itself when the FM-1 comes back, with no click.
  - Nothing is lost: the working copy is saved on the phone after every change, with what the FM-1 had. On the next
    connection it is merged object by object (changed only here: kept; only on the FM-1: taken; both: kept and the
    person decides).
  - The backup only reads. Each object is stored once per CRC, so a connection with nothing new reads only the list.

Layers (everything above the transport is the same in the web and in the native app)
  js/midi/port.js       the Backend / Port contract
  js/midi/webmidi.js    Web MIDI            js/midi/native.js   the native plugin "LnpMidi" (NATIVE.txt)
  js/midi/emu.js        the emulator (web only, GPLv3: never inside the store app)
  js/midi/demo.js       the simulated FM-1 (the web editor's js/mock.js)
  js/conn.js            finding the FM-1, heartbeat, reconnection, one write at a time
  js/history.js         the automatic backup          js/work.js   the working copy saved and merged
  js/kv.js              phone storage (IndexedDB)     js/app.js    the screens      js/i18n.js   texts (EN, ES)
  #core/...             the web editor's modules (web/editor/js: format, proto, store, backup, mock, i18n), shared
                        as they are through an import map. Their owner is Web Developer; they are not copied here.

Licence: GPL-3.0-only OR MIT (LICENSING-APP.txt, ARAMAR SpA). The emulator stays GPL-3.0 only.
Tests: node --import ./test/register.mjs test/app.mjs   (publish.sh runs them, then writes docs/app)
