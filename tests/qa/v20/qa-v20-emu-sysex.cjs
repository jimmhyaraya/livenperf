// QA (no product code): 2.0 emulator build 0ab5938 (wasm in node) over the editor's SysEx, with the editor 2.0's own
// protocol / backup code (wt20 web/editor/js, Web Developer branch): INFO, BK_LIST, STATE; a v5 song with per-song
// sounds and its own level / pan per place written by BK_PUT, loaded and SAVED on the unit, backed up and restored:
// kept byte for byte (decoded with songcodec.cjs, independent of the editor). Contract v2 §5, §6 (checks I2).
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-sysex.cjs
const E = require("./qa-v20-emu-lib.cjs");
const C = require("./songcodec.cjs");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const cc = (u, c, ms = 900) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;   // (the red square left of the battery)
function goPos(u, k) { for (let i = 0; i < 40 && u.state()[2] !== k; i++) cc(u, u.state()[2] < k ? 21 : 20); u.run(800); return u.state()[2] === k; }
function saveShow1(u, d) { u.knob("ALGORITHM", d); u.hold("HOME", 3600); u.run(300); u.tap("GLO"); u.run(1500); u.hold("HOME", 3600); u.run(800); }

// a v5 record with every kind of place (contract §6 offsets)
function craft(base) {
  const r = Buffer.from(base);
  r.fill(0, 12, 24); r.write("QA PLACES", 12, "ascii");
  r[8] = 118; r[9] = 0;                                 // bpm 118
  const P = (n, f, ref, lv, pan, pat, lay) => { const o = 24 + n * 7; r[o] = f; r[o + 1] = ref & 255; r[o + 2] = ref >> 8; r[o + 3] = lv; r[o + 4] = pan & 255; r[o + 5] = pat; r[o + 6] = lay; };
  for (let n = 0; n < 16; n++) P(n, 0, 0, 0, 0, 0, 0);
  P(0, 1, (17 << 8) | 0, 104, 0, 0, 0);                 // TINE: level 104, pan centre (C)
  P(1, 1, (17 << 8) | 1, 0, -64, 0, 0);                 // level 0, pan L64
  P(2, 1, (7 << 8) | 0, 127, 63, 0, 0);                 // level 127, pan R63
  P(3, 1, (0 << 8) | 13, 0xFF, -128, 0, 0);             // the sound's own level and pan
  P(4, 1 | 0x80, (0 << 8) | 2, 90, -20, 3, 0);          // muted, bank pattern 3
  P(5, 1, (3 << 8) | 14, 70, 5, 0, 7);                  // LAYER 6 <-> 7
  P(6, 1, (9 << 8) | 3, 71, -5, 0, 6);
  P(7, 1 | 0x40, (2 << 8) | 2, 80, 12, 5, 0);           // MODE PAT here, pattern 5, its arp below
  P(14, 1, 0x8000 | 1, 60, -30, 0, 0);                  // USER slot 0
  P(15, 1, (3 << 8) | 2, 50, 10, 0, 0);
  r.fill(0, 136, 208);
  Buffer.from([8, 15, 2, 1, 50, 9, 80, 0, 1]).copy(r, 136);   // arp[0]: place 8 (1 + 7), P_AMODE..P_AORDER
  r[208] = 5; r[210] = 77; r[210 + 39] = (-10) & 255; r[210 + 40] = 1;   // drums: kit 6, level 77, pan L10, muted
  return r;
}

(async () => {
  const u = await E.boot();
  const A = await E.editorApi(u);
  // ---- INFO / BK_LIST / STATE
  const info = await A.info();
  note(`INFO: "${info.version}" lnp ${info.lnp} songVer ${info.songVer} setVer ${info.setVer} ntrk ${info.ntrk} board ${info.board}`);
  check(info.lnp === 2 && info.songVer === 5, "INFO: lnp_proto 2 (1.x + 1) and song_ver 5 (contract §6)", info);
  check(info.ntrk === 4 && info.board === 0 && info.setVer === 3, "INFO: ntrk 4, board 0 (FM-1), set_ver 3", info);
  const list = await A.bkList();
  const ids = list.map((x) => x.id);
  check([9, 40, 41, 42, 50].every((i) => ids.includes(i)), "BK_LIST: objects 9 40 41 42 50 listed", ids.join(" "));
  let crcOk = true, bad = [];
  for (const it of list) if (it.len && it.id !== 97) { const d = await A.bkRead(it); if (A.P.crc32(d) !== it.crc) { crcOk = false; bad.push(it.id); } }
  check(crcOk, "BK_LIST's CRC = crc32 of BK_GET's bytes, every object", bad);
  note("BK_LIST also lists object 97 (" + (list.find((x) => x.id === 97) || {}).len + " B), new in 2.0 (1.4.2 lists up to 96)");
  const st0 = u.state();
  check(st0.length === 28 && st0[0] === 1 && st0[21] === 0 && st0[22] === 15, "STATE: 28 bytes, byte 0 = 1, chosen place 0, 15 sounds (contract §5)", st0.slice(0, 1).concat(st0.slice(21)));
  // ---- a v5 song with every kind of place, by BK_PUT
  let b41 = Buffer.from((await A.objects()).m.get(41));
  const rec = craft(C.songsOf(b41)[0]);
  rec.copy(b41, 274);
  await A.bkWrite(41, Uint8Array.from(b41)); u.run(800);
  let back = Buffer.from((await A.objects()).m.get(41));
  check(back.equals(b41), "BK_PUT of a v5 bank (song 2 QA PLACES: level 104 / pan C, 0 / L64, 127 / R63, own, muted + pattern, LAYER pair, MODE PAT + arp, USER ref, drums kit 6 77 L10 muted) read back byte for byte");
  const V = C.v5(C.songsOf(back)[1]);
  check(V.pl[0].level === 104 && V.pl[0].pan === 0 && V.pl[5].layer === 6 && V.pl[6].layer === 5 && V.arp[0].place === 7, "decoded (songcodec): place 1 level 104 pan 0 (C), LAYER 6<->7, arp slot on place 8", { l: V.pl[0].level, p: V.pl[0].pan });
  // invalid v5 records are refused (contract I2), the bank stays
  for (const [what, f] of [["LAYER not mutual", (r) => { r[24 + 6 * 7 + 6] = 0; }], ["level 200", (r) => { r[24 + 3] = 200; }], ["pan 100", (r) => { r[24 + 4] = 100; }],
    ["pattern 25", (r) => { r[24 + 5] = 25; }], ["LAYER on itself", (r) => { r[24 + 5 * 7 + 6] = 6; }], ["arp on an empty place", (r) => { r[136] = 10; }], ["f bit 2 set", (r) => { r[24] |= 4; }]]) {
    const x = Buffer.from(b41), r = C.songsOf(x)[1]; f(r); r.copy(x, 274);
    let rc = "ok"; try { await A.bkWrite(41, Uint8Array.from(x)); } catch (e) { rc = e.key || e.message; }
    u.run(300);
    const now = Buffer.from((await A.objects()).m.get(41));
    check(rc !== "ok" && now.equals(b41), `BK_PUT of a v5 bank with ${what}: refused, the bank as it was`, rc);
  }
  {
    const x = Buffer.from(b41), r = C.songsOf(x)[1]; r[24 + 15 * 7 + 2] = 40; r.copy(x, 274);   // engine 40 >= NENGINES
    let rc = "ok"; try { await A.bkWrite(41, Uint8Array.from(x)); } catch (e) { rc = e.key || e.message; }
    check(rc === "ok", "BK_PUT of a v5 bank with a factory engine >= NENGINES: accepted (plays INIT, contract)", rc);
    await A.bkWrite(41, Uint8Array.from(b41)); u.run(500);
  }
  // ---- load it on the unit, look, save, read back
  const s = new A.ST.Store(); await s.read(A.rq); s.setobj.set.slot = [0, 1]; await s.send(A.rq); u.run(1500);
  check(goPos(u, 1) && u.state()[4] === 1, "song 2 QA PLACES loaded from the set (STATE song 1)", u.state()[4]);
  const S = E.stateOf(u.state());
  { const seen = []; for (let i = 0; i < 12; i++) { seen.push(u.state()[21]); u.knob("PRESETS", 1); } u.knob("PRESETS", -12); note("the list, by SELECT: places " + [...new Set(seen)].map((x) => x + 1).join(" ")); }
  check(S.nsounds === 10, "QW-V20-E9 STAGE: 10 sounds (place 15 = a USER ref to an empty USER slot counted) (16 places, 6 empty: holes skipped; STATE 22)", S.nsounds);
  check(S.drumsMuted === 1, "the song's own drums muted (dp P_MUTE) -> STATE 23 = 1", S.drumsMuted);
  check(!unsaved(u), "loaded only: no unsaved mark");
  u.png(SH + "/v20e-sx-places-stage.png");
  u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE"); u.png(SH + "/v20e-sx-places-sounds-page.png"); u.tap("HOME"); u.tap("HOME"); u.tap("HOME"); u.run(300);
  // a layered place: both players
  u.knob("PRESETS", 5); const L = E.stateOf(u.state());
  check(L.place === 5 && L.layer === 7, "choose place 6 (LAYER with 7): STATE 27 = partner + 1 = 7", L);
  u.png(SH + "/v20e-sx-layer-stage.png");
  u.knob("PRESETS", -5);
  // autosave (the SONG page)
  u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 1); u.knob("K1", -1); u.run(2500); u.tap("HOME"); u.tap("HOME"); u.run(500);
  back = Buffer.from((await A.objects()).m.get(41));
  let z = C.songsOf(back)[1];
  const diff = (a, b) => { const d = []; for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) d.push(`${i}:${a[i]}>${b[i]}`); return d; };
  check(z.equals(rec), "autosave of the v5 song (SONG page BPM +1 -1): the record byte for byte", diff(rec, z).join(" "));
  // SAVE + SHOW twice (BPM +1, then -1), the chosen place 1 has no pattern
  saveShow1(u, 1); saveShow1(u, -1);
  back = Buffer.from((await A.objects()).m.get(41)); z = C.songsOf(back)[1];
  check(z.equals(rec), "SAVE + SHOW twice (BPM +1 then -1), place 1 chosen: the record byte for byte", diff(rec, z).join(" "));
  // the same with place 5 (muted, pattern 3) chosen
  u.knob("PRESETS", 4); check(u.state()[21] === 4, "place 5 chosen", u.state()[21]);
  saveShow1(u, 1); saveShow1(u, -1);
  back = Buffer.from((await A.objects()).m.get(41)); z = C.songsOf(back)[1];
  check(z.equals(rec), "QW-V20-E5 SAVE + SHOW with place 5 (pattern 3) chosen: the record byte for byte", diff(rec, z).join(" ") + " (place 5 pattern = byte 57)");
  // ---- backup (editor 2.0 backup.js) -> change -> restore
  const bkf = JSON.parse(JSON.stringify(await A.BK.capture(A.rq, await A.info())));
  check(bkf.songVer === 5, "backup file: songVer 5", bkf.songVer);
  const m = A.BK.objectsOf(bkf);
  check(Buffer.from(m.get(41)).equals(back), "backup: bank 41 = the unit's bytes");
  { const x = Buffer.from(back); x.write("CHANGED  ", 274 + 12, "ascii"); x[274 + 24 + 3] = 20; await A.bkWrite(41, Uint8Array.from(x)); u.run(500); }
  const r = await A.BK.restore(A.rq, m, ["gSongs"]);
  check(r.failed.length === 0, "restore (gSongs): no failures", r);
  u.run(800);
  back = Buffer.from((await A.objects()).m.get(41));
  const want = C.songsOf(Buffer.from(m.get(41)))[1];
  check(C.songsOf(back)[1].equals(want), "after restore: QA PLACES = the backup's record byte for byte (level 104 / pan C ... kept)", diff(want, C.songsOf(back)[1]).join(" "));
  // reboot: still there and the same
  const w = await E.boot({ nor: u.nor().slice(), welcome: false });
  const Aw = await E.editorApi(w);
  check(C.songsOf(Buffer.from((await Aw.objects()).m.get(41)))[1].equals(want), "after a reboot: the record the same");
  E.done("qa-v20-emu-sysex");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
