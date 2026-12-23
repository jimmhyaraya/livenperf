// QA (no product code): contract v2 §6 conversion ON THE UNIT (2.0 emulator build 0ab5938, wasm in node).
// The v4 fixture (27 songs, 1.4.x) is put on the unit by BK_PUT untouched (what editor 0.25 sends: verified in the
// browser run of qa-v20-convert.cjs); the banks stay v4. Then songs are loaded and SAVED on the unit (SAVE + SHOW, and
// the SONG page's autosave), read back by BK_GET and checked with songcodec.cjs (independent of the editor):
//   saved -> ver 5 and sameV4V5(v4, v5) = []; not saved -> v4 byte for byte (a mixed bank).
// Part 1's LINK (setlist object 40, scn[song][0].dry bits 3-5) -> mutual LAYER partners (2 at most).
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-convert.cjs
const E = require("./qa-v20-emu-lib.cjs");
const C = require("./songcodec.cjs");
const path = require("node:path");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const FIX = path.join(__dirname, "fixture-v4-27.json");
const fx = require(FIX);
const fixBank = (id) => Buffer.from(fx.objects.find((o) => o.id === id).data, "base64");
const recOf = (banks, k) => C.songsOf(banks[k < 14 ? 41 : 42])[k % 14];
const fixRec = (k) => C.songsOf(fixBank(k < 14 ? 41 : 42))[k % 14];
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;   // (the red square left of the battery)
const cc = (u, c, ms = 900) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
const SCN = (k) => 40 + k * 8 * 16;                    // (setlist object: scn[k][0], 16 bytes; .snd at +1, .dry at +8)

async function banks(u) { const A = await E.editorApi(u); const { m } = await A.objects(); return { 40: Buffer.from(m.get(40)), 41: Buffer.from(m.get(41)), 42: Buffer.from(m.get(42)) }; }
function goPos(u, k) {   // SONG+ / SONG- (pedal CC 21 / 20) until STATE set_pos = k
  for (let i = 0; i < 60 && u.state()[2] !== k; i++) cc(u, u.state()[2] < k ? 21 : 20);
  u.run(800);
  return u.state()[2] === k;
}
function saveShow1(u, d) {   // the SONG page's BPM d, out at once: marked; its autosave (1.5 s) stores it. (ALGORITHM's tempo is momentary since
  // PR #61 / E28, so nothing on STAGE marks a song any more; HOME 3 s then finds it saved and goes to SHOW, where GLO is the next song)
  u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", d, 40); u.tap("HOME", 60, 60); u.tap("HOME", 60, 60);
  const dirty = unsaved(u);
  u.run(2500);
  return { dirty, show: true, reh: E.stateOf(u.state()).show === 0, clean: !unsaved(u) };
}
// (a change undone is no change: ALGO +1 -1 leaves no unsaved mark) so: BPM +1, save; BPM -1, save again
function saveShow(u) { const a = saveShow1(u, 1), b = saveShow1(u, -1); return { a, b, dirty: a.dirty || b.dirty, show: a.show && b.show, reh: a.reh && b.reh && b.clean }; }
function autosave(u) {   // the SONG page: BPM +1 -1, the page saves itself 1.5 s after
  u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 1); u.knob("K1", -1); u.run(2500); u.tap("HOME"); u.tap("HOME"); u.run(500);
  return E.stateOf(u.state()).level === 0;
}

(async () => {
  const u = await E.boot();
  // ---- 1. the v4 fixture by BK_PUT, untouched
  const put = await E.putObjects(u, FIX, [1, 9, 40, 41, 42, 50]);
  check(Object.values(put).every((x) => x === "ok"), "BK_PUT of the v4 fixture's objects 1 9 40 41 42 50 (as editor 0.25 sends them)", put);
  u.run(1000);
  check(!unsaved(u), "QW-V20-E4 after receiving the v4 banks, the song on screen is not marked unsaved (1.4.2: not marked; nothing was edited)");
  u.png(SH + "/v20e-conv-after-bkput.png");
  let b = await banks(u);
  check(b[41].equals(fixBank(41)) && b[42].equals(fixBank(42)), "banks 41 42 read back = the v4 fixture byte for byte (v4 kept on BK_PUT)");
  // the set: all 27 songs; part 1 LINKs on three songs (v4): slot 4 tracks 1+2 linked (snd 0,1,2; drum place 4),
  // slot 5 all three linked, slot 1 tracks 1+2 linked where track 2 holds the v4 drum place (1)
  const A = await E.editorApi(u);
  const st = new A.ST.Store(); await st.read(A.rq);
  st.setobj.set.slot = [...Array(27).keys()];
  const link = { 4: 8 | 16, 5: 8 | 16 | 32, 1: 8 | 16 };
  for (const [k, dry] of Object.entries(link)) st.setobj.scn[+k][0] = { ...st.setobj.scn[+k][0], snd: [0, 1, 2], dry };
  const sent = await st.send(A.rq); u.run(1500);
  note("the editor 2.0 data layer sent objects " + JSON.stringify(sent));
  b = await banks(u);
  check(b[40][SCN(5) + 8] === 56 && b[40][SCN(4) + 8] === 24, "setlist object: 27 songs in the set, part 1 LINK bits written (v4 style)", [b[40][4], b[40][SCN(5) + 8]]);
  check(b[41].equals(fixBank(41)) && b[42].equals(fixBank(42)), "the setlist write leaves the song banks v4 untouched");
  // ---- 2. load songs; save some (SAVE + SHOW, the autosave), others only loaded
  const plan = { 0: "auto", 2: "save", 7: "auto", 15: "save", 22: "save", 4: "save", 5: "auto", 1: "save", 9: "load", 20: "load" };
  const done = {};
  for (const [ks, how] of Object.entries(plan)) {
    const k = +ks;
    const at = goPos(u, k);
    const s = E.stateOf(u.state());
    if (!check(at && s.song === k, `song ${k + 1} (${C.v4(fixRec(k)).name}) loaded from the set (STATE song ${s.song})`, { at, song: s.song })) continue;
    const v = C.v4(fixRec(k)), nsnd = v.pl.filter((p, i) => p.kind === 1 && i !== v.drum).length;
    check(s.nsounds === nsnd, `song ${k + 1}: STAGE lists ${nsnd} sounds (v4 places minus its drum place; STATE 22)`, s.nsounds);
    if (how === "load") { check(!unsaved(u), `song ${k + 1} loaded only: not marked unsaved`); continue; }
    if (how === "save") { const r = saveShow(u); check(r.dirty && r.show && r.reh, `song ${k + 1}: SONG BPM +1 then -1, out at once: marked, then stored by its autosave (net change 0)`, r); }
    else check(autosave(u), `song ${k + 1}: SONG page BPM +1 -1, the page's autosave (1.5 s), back on STAGE`);
    if (k === 4) u.png(SH + "/v20e-conv-link-layer-stage.png");
    done[k] = how;
  }
  u.run(1500);
  b = await banks(u);
  // ---- 3. read back: saved -> v5 with nothing lost; the rest v4 byte for byte
  let n4 = 0, n5 = 0;
  for (let k = 0; k < 27; k++) {
    const z = recOf(b, k), a = fixRec(k), nm = C.v4(a).name;
    if (done[k]) {
      if (!check(z[1] === 5 && z[0] === 0xA6, `${nm} (${done[k] === "auto" ? "autosave" : "SAVE"}): stored as v5 (used A6, ver 5)`, [z[0], z[1]])) continue;
      n5++;
      const d = C.sameV4V5(a, z).filter((x) => !(link[k] && / layer /.test(x)));
      check(d.length === 0, `${nm}: sameV4V5(v4, v5) reports no differences${done[k] === "save" ? " (QW-V20-E5 when a pattern is lost)" : ""}`, d.join(" | "));
      const V = C.v5(z), ar = V.pl.map((p, i) => [i, p.layer]).filter(([, l]) => l !== null);
      if (link[k] === undefined) check(ar.length === 0, `${nm}: no LAYER without a v4 LINK`, JSON.stringify(ar));
    } else {
      if (C.isSong(a)) { n4++; check(z.equals(a), `${nm}: not saved on 2.0 -> still v4, byte for byte`, `ver ${z[1]}`); }
    }
  }
  note(`mixed banks: ${n5} v5 + ${n4} v4`);
  check(n5 > 0 && n4 > 0, "a bank mixing v4 and v5 records (contract §6)", { n5, n4 });
  // ---- 4. LINK -> LAYER (mutual, 2 at most, never to an empty place)
  const L = (k) => C.v5(recOf(b, k)).pl.map((p) => p.layer);
  const l4 = L(4), l5 = L(5), l1 = L(1);
  note(`layers: song 5 ${JSON.stringify(l4.slice(0, 4))}, song 6 ${JSON.stringify(l5.slice(0, 4))}, song 2 ${JSON.stringify(l1.slice(0, 4))}`);
  check(l4[0] === 1 && l4[1] === 0, "V4 05 D5 (tracks 1+2 LINKed on places 1, 2): LAYER partners, mutual (place 1 <-> 2)", JSON.stringify(l4.slice(0, 3)));
  const pairs5 = l5.map((x, i) => [i, x]).filter(([, x]) => x !== null);
  check(pairs5.length === 2 && pairs5.every(([i, x]) => l5[x] === i), "V4 06 D6 (3 tracks LINKed): exactly 2 places LAYERed, mutual (2 at most)", JSON.stringify(pairs5));
  check(l1.every((x) => x === null), "V4 02 D2 (LINK onto the v4 drum place): no LAYER (its partner is an empty place)", JSON.stringify(l1.slice(0, 3)));
  // ---- 4b. QW-V20-E5: SAVE through NOT SAVED (GLO/SAVE: SAVE + SHOW) and the chosen sound's bank pattern
  {
    const k = 15;                                      // V4 16 D-: place 1 pattern 16, place 4 pattern 19, place 7 pattern 22 (v5 already, saved above)
    goPos(u, k); u.knob("PRESETS", 3);                 // choose place 4 (pattern 19)
    u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 1); u.knob("K1", -1); u.run(2500); u.tap("HOME"); u.tap("HOME"); u.run(500);
    let z = C.v5(recOf(await banks(u), k));
    check(z.pl[3].pattern === 19, "V4 16 D- place 4 chosen, autosave: its pattern 19 kept", z.pl[3].pattern);
    saveShow1(u, 1);
    z = C.v5(recOf(await banks(u), k));
    check(z.pl[3].pattern === 19, "QW-V20-E5 same song, BPM +1, HOME 3 s -> NOT SAVED -> GLO (SAVE + SHOW): the chosen sound's pattern 19 kept in the record", `place 4 pattern ${z.pl[3].pattern}; bpm ${z.bpm}`);
    u.png(SH + "/v20e-conv-e5-after-save-show.png");
    saveShow1(u, -1); u.run(1500);
    b = await banks(u);
  }
  // the STAGE mark on a layered song
  // ---- 5. the same flash on a 1.4.2 emulator: v4 songs play, v5 ones untouched
  const w = await E.boot({ wasm: E.WASM14, nor: u.nor().slice(), welcome: false });
  const b14 = await banks(w);
  check(b14[41].equals(b[41]) && b14[42].equals(b[42]), "1.4.2 on the same flash: banks read back the same bytes (v5 records untouched)");
  const i14 = await (await E.editorApi(w)).info();
  note(`1.4.2 INFO songVer ${i14.songVer}; v5 songs show as empty there (contract)`);
  w.png(SH + "/v20e-conv-on-142.png");
  E.done("qa-v20-emu-convert");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
