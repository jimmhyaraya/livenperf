// QA (no product code), FINAL 2.0 MIDI battery: helpers over qa-v20-emu-lib.cjs. A unit with a 6-song set (from the v4
// fixture by BK_PUT + the editor 2.0's store), cached as a NOR image per wasm under /tmp/qa-v20-midi/.
const fs = require("node:fs"), path = require("node:path");
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm";   // build 629ff74
const E = require("./qa-v20-emu-lib.cjs");
const TMP = "/tmp/qa-v20-midi"; fs.mkdirSync(TMP, { recursive: true });
const FIX = path.join(__dirname, "fixture-v4-27.json");
const S = (u) => E.stateOf(u.state());
// a pedal press: value 127 then 0 (momentary), on channel ch (0-based)
const cc = (u, c, ms = 700, ch = 0) => { u.midi(0xB0 | ch, c, 127, 60); u.midi(0xB0 | ch, c, 0, ms); };
const voices = (u) => E.statsOf(u.stats()).voices;
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;
async function bootSet(opts = {}) {
  const wasm = opts.wasm || E.WASM20, n = opts.songs || 6;
  const key = path.join(TMP, "nor-" + require("node:crypto").createHash("md5").update(fs.readFileSync(wasm)).digest("hex").slice(0, 8) + "-" + n + ".bin");
  if (!fs.existsSync(key)) {
    const u = await E.boot({ wasm });
    await E.putObjects(u, FIX, [41, 42]); u.run(1000);
    const A = await E.editorApi(u);
    const st = new A.ST.Store(); await st.read(A.rq);
    st.setobj.set.slot = [...Array(n).keys()];
    await st.send(A.rq); u.run(3000);
    fs.writeFileSync(key, Buffer.from(u.nor()));
  }
  const u = await E.boot({ wasm, nor: new Uint8Array(fs.readFileSync(key)), settle: opts.settle ?? 4000 });
  u.run(500);
  for (let i = 0; i < 3 && !(S(u).level === 0 && S(u).page === 127); i++) { u.tap("HOME"); u.run(800); }   // (to STAGE)
  return u;
}
// GLO page k (1-based, as the footer "k/11"), from anywhere
function glo(u, k) { u.tap("HOME"); u.run(300); u.tap("GLO"); u.run(300); u.knob("PRESETS", -12); if (k > 1) u.knob("PRESETS", k - 1); u.run(300); }
function home(u) { u.tap("HOME"); u.run(1500); }
// SHOW <-> rehearsal: HOME held 3.6 s (a NOT SAVED question first if the song changed: GLO = save + SHOW)
function toggleShow(u) { u.hold("HOME", 3600); u.run(800); }
module.exports = { E, S, cc, voices, unsaved, bootSet, glo, home, toggleShow, TMP };
// STATE sub 3: the screen's name (GLO pages: their title)
function screen(u) { const r = u.cmd(99, [3]); return String.fromCharCode(...r.slice(7, r.length - 1).filter((b) => b >= 32 && b < 127)); }
module.exports.screen = screen;
