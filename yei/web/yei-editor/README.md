# LIVEnPERF Yei Edition: the preset editor (web page)

A static page (`index.html`, `app.js`, `yei-proto.js`, `names.js`): no build step, no server code. It talks to the
device with Web MIDI SysEx (Chrome, Edge or Opera; the browser asks for the SysEx permission) using the Yei commands
82..89 (`web/EDITOR_PROTOCOL.md`, "Yei Edition"; `firmware/src/editor_yei.c`).

- Connect: pick the MIDI input and output (a port named Yei / LIVEnPERF / Felucca / SMK is picked by itself), INFO and
  YEI_INFO are read.
- Preset order: every preset, J-106 1..256, J-MINI, J-PRO, J-FISA, J-C80, J-CZ1, J-B3 and J-BEAT 1..24, J-8 and J-DX7
  1..64, J-OBX 1..48 and J-FAV 1..32 (the user slots), in the device's order (YEI_ORDER_GET). Each row shows its synth and its number in that synth's list, as the keyboard
  does since Yei 0.3 (no groups or banks; the device's key underneath is still group * 64 + bank * 8 + n). The
  keyboard's < / > follow this order within the synth being played. Drag and drop, ↑ ↓, "Top", filter by name /
  synth / number ("j-106 12", "bass"); "Write order" sends it (YEI_ORDER_SET, chunks of 96, in use with the last
  chunk) and reads it back; "Reset order" puts the factory order in the list (written as total 0).
- Edited presets (YEI_LIST) are tagged EDITED with their stored name: "Factory" deletes one (YEI_RESET), "Reset all
  edited presets" all of them (YEI_RESET_ALL, with a confirm dialog; the order stays).
- Backup: one JSON file with every user's version (YEI_GET) and the order. Restore checks the file first, then puts
  back to factory the presets edited on the device that are not in the file, writes each version (YEI_PUT) and the
  order (YEI_ORDER_SET), with a progress bar and a summary.

Note: YEI_GET replies "kind [, 16 x hi], category" but YEI_PUT takes the category only after "kind, 16 x hi"
(`upreset.c` up_parse). `yei-proto.js` `toPut` adds the 16 hi bytes (0) to a kind 0 record; P_COUNT is read from the
YEI_GET of the key space's last number at connect. Since 0.6 that is 1023, J-DX7's 64th preset, which can hold a user's
version: with one saved there, connecting fails (`pcount` in `yei-proto.js`).

`names.js` is generated from the firmware sources: `python3 tools/gen_yei_names.py` (run it again when a preset name
changes).

## Test

`node web/yei-editor/test/test_editor.mjs [screenshot.png]` (from `yei/`): compiles `tests/yei_mockdev.c` (the real
firmware handler of commands 82..89 and the real store, `yei_store.c`, on a simulated NOR flash, with the panel's
numbering from `jr106.c`, speaking SysEx on stdin / stdout), opens the page in Chromium (Playwright) with a fake
`navigator.requestMIDIAccess`, and checks connect, the list, reorder + write + read back, back to factory, reset all,
backup -> reset all -> restore -> identical (byte for byte). Needs `playwright` (or `PLAYWRIGHT=/path/to/playwright`)
and a Chromium (`CHROME=/path`).

## For the web site (Web Developer)

Publish this folder as it is at **`/yei/editor/`** (e.g. `https://<site>/yei/editor/`; HTTPS is required for Web
MIDI). Link it from the Yei Edition page as "Preset editor (Chrome / Edge)": "Order your presets, back up your edited
sounds. Needs a USB cable and Chrome, Edge or Opera on a computer." All four files must be served from the same
folder (ES modules: `text/javascript`); `README.md` and `test/` need not be published.
