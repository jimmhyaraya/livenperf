// QA (no product code): re-test of Core build 4a96c59 (emulator copy emu-2.0-91791f1, staged at docs/emu-v5c), wasm in
// node (qa-v20-emu-lib.cjs) plus the editor 2.0 through the emulator bridge (Playwright):
//   E7  the SONG level's page 4/4 = LAYER by sound (KNOB 1 SOUND, KNOB 2 LAYER): heard at once, autosave ~1.5 s, mutual,
//       OFF clears both sides, not in SHOW, never onto itself / the drums / an empty place, HOME/SAVE as other SONG
//       pages, kept after a reboot; the editor 2.0 (Read through the bridge) shows the same pair.
//   E9  a place whose USER sound was erased: stays in the STAGE list and the count (STATE 22) as "EMPTY", SELECT stops
//       on it, plays its engine's INIT (voices, RMS); what a SAVE then writes (BK_GET decoded with songcodec.cjs).
//   GLO 4/11 MIDI CHANNELS: "LAST IN" shows the last message and where it went; checked against what is heard.
// Evidence: STATE (cmd 99), STATS voices, BK_GET bytes, LCD PNG (QA_SHOTS/v20l-*.png).
//   EMU_WASM=/home/user/wt20/docs/emu-v5c/livenperf.wasm QA_BASE=http://localhost:8767 NODE_PATH=$(npm root -g) \
//     node tests/qa/v20/qa-v20-emu-layer.cjs            (QA_NO_BROWSER=1: skip the editor part)
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5c/livenperf.wasm";
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
const E = require("./qa-v20-emu-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const S = (u) => E.stateOf(u.state());
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;          // (the red square left of the battery)
const voices = (u) => E.statsOf(u.stats()).voices;
const cc = (u, c, ms = 900) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
const STOP_CC = 80;
const shot = (u, n) => u.png(`${SH}/v20l-${n}.png`);
function strings(file) { const b = fs.readFileSync(file), out = []; let cur = []; for (const c of b) { if (c >= 32 && c < 127) cur.push(c); else { if (c === 0 && cur.length >= 2) out.push(Buffer.from(cur).toString()); cur = []; } } return out.join("\n"); }
const lm = (u) => [u.micLevel(), S(u).level, S(u).page];
const stage = (u) => { for (let i = 0; i < 6 && S(u).page !== 127; i++) u.tap("HOME"); u.run(200); };
const page4 = (u) => { stage(u); u.tap("SAVE"); u.tap("SAVE"); u.knob("PRESETS", 3); };
// a key on the chosen sound: voices while held, audio RMS
function hear(u, key = 12, pre = 800) { u.run(pre); u.keyDown(key); u.run(150); const v = voices(u), r = E.rms(u, 150); u.keyUp(key); u.run(900); return { v, rms: +r.toFixed(4) }; }
// purple text ("+ LAYER") in a STAGE row (rows 1-4 at y 70 + 22 r)
const purple = (u, row) => u.count([130, 70 + row * 22, 236, 88 + row * 22], (R, G, B) => R > 110 && B > 170 && G < 150);
// lit text columns in a box -> the text's width in px (a rough character count without OCR)
function textW(u, r, pred) { const f = u.fb(); let a = 999, b = -1; for (let y = r[1]; y < r[3]; y++) for (let x = r[0]; x < r[2]; x++) { const v = f[y * 240 + x]; const R = ((v >> 11) & 31) * 255 / 31, G = ((v >> 5) & 63) * 255 / 63, B = (v & 31) * 255 / 31; if (pred(R, G, B)) { a = Math.min(a, x); b = Math.max(b, x); } } return b < 0 ? 0 : b - a + 1; }

async function api(u) { const A = await E.editorApi(u); return { A, rec: async (k = 0) => Buffer.from(C.songsOf(Buffer.from((await A.objects()).m.get(41)))[k]) }; }
const layers = (r) => C.v5(r).pl.map((p) => p.layer);
const diff = (a, b) => { const d = []; for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) d.push(`${i}:${a[i]}>${b[i]}`); return d; };

async function e7() {
  note("---- E7: SONG 4/4 LAYER by sound");
  const s20 = strings(process.env.EMU_WASM);
  for (const t of ["LNK 1", "LNK 2", "LNK 3"]) check(!s20.includes(t), `E7 the firmware no longer holds "${t}" (no per-track LINK page)`);
  const u = await E.boot(); const { rec } = await api(u);
  const r0 = await rec();
  check(layers(r0).every((x) => x === null), "E7 fresh unit: MY ATUN has no LAYER (BK_GET)", layers(r0));
  page4(u);
  check(S(u).level === 2 && S(u).page === 38 && u.micLevel() === 2, "E7 SONG level page 4/4 reached (level 2, mic 2)", lm(u));
  shot(u, "e7-song-p4-off");
  // columns 3 and 4 of the header empty (only SOUND and LAYER)
  const lit = (r) => u.count(r, (R, G, B) => R + G + B > 300);
  check(lit([122, 16, 238, 34]) < 10 && lit([2, 16, 118, 34]) > 40, "E7 page 4/4: two knob columns (SOUND, LAYER); columns 3-4 empty (no LNK 1-3)", { c34: lit([122, 16, 238, 34]), c12: lit([2, 16, 118, 34]) });
  check(S(u).layer === 0, "E7 page 4/4, LAYER OFF: STATE 27 = 0");
  // KNOB 1 = SOUND (the chosen one, as SELECT)
  u.knob("K1", 1); const a = S(u).place; u.knob("K1", -3); const b = S(u).place; u.knob("K1", 30); const c = S(u).place; u.knob("K1", -30);
  check(a === 1 && b === 0 && c === 14 && S(u).place === 0, "E7 KNOB 1 = SOUND: chooses the next / previous sound (STATE 21), stops at both ends (0, 14)", { a, b, c });
  check(S(u).level === 2 && S(u).page === 38, "E7 KNOB 1 keeps the page", lm(u));
  // KNOB 2 = LAYER: heard at once
  const h0 = hear(u);
  u.knob("K2", 1);
  check(S(u).layer === 2, "E7 KNOB 2 +1: sound 1 + LAYER sound 2 at once (STATE 27 = partner + 1 = 2)", S(u).layer);
  shot(u, "e7-song-p4-layer-1-2");
  const markNow = unsaved(u);
  u.keyDown(12); u.run(60); const h1 = { v: voices(u), rms: +E.rms(u, 60).toFixed(4) }; u.keyUp(12);
  check(h1.v === 2 && h0.v === 1 && h1.rms > h0.rms * 1.1, "E7 a key right after the turn plays both sounds (voices 1 -> 2, louder)", { before: h0, after: h1 });
  // autosave ~1.5 s, the unsaved mark goes (the key above took ~0.2 s)
  const t = []; for (let i = 0; i < 25; i++) { u.run(100); t.push(unsaved(u) ? 1 : 0); }
  const clearedAt = t.indexOf(0);
  note(`unsaved mark after KNOB 2 (+ a key), every 100 ms from ~0.2 s: ${t.join("")}`);
  check(markNow && clearedAt >= 8 && clearedAt <= 18 && !t.slice(clearedAt).includes(1), "E7 the change marks the song, the mark goes by itself about 1.5 s later (autosave) and stays off", { markNow, clearedAt });
  let r = await rec();
  check(layers(r)[0] === 1 && layers(r)[1] === 0 && layers(r).filter((x) => x !== null).length === 2, "E7 BK_GET after the autosave: place 1 layer -> 2 and place 2 -> 1 (mutual), nothing else", layers(r).slice(0, 6));
  check(C.v5(r).ver === 5 && diff(r0, r).every((d) => [30, 37].includes(+d.split(":")[0])), "E7 the autosave changed only the two layer bytes (30, 37)", diff(r0, r).join(" "));
  // STAGE: "+ LAYER" on the partner's row
  stage(u);
  check(!unsaved(u), "E7 back on STAGE after the autosave: no unsaved mark");
  shot(u, "e7-stage-plus-layer");
  const p1 = [purple(u, 0), purple(u, 1)];
  u.knob("PRESETS", 1); const p2 = [purple(u, 0), purple(u, 1)], st2 = S(u);
  shot(u, "e7-stage-plus-layer-partner");
  u.knob("PRESETS", -1);
  check(p1[0] < 5 && p1[1] > 20, "E7 STAGE, sound 1 chosen: \"+ LAYER\" on sound 2's row", p1);
  check(p2[0] > 20 && p2[1] < 5 && st2.layer === 1, "E7 STAGE, sound 2 chosen: \"+ LAYER\" on sound 1's row, STATE 27 = 1 (mutual)", { p2, layer: st2.layer });
  // KNOB 2 applies every step at once: turning it past sounds already paired (1 <-> 2) on the way to 5
  page4(u);
  u.knob("K1", 2);
  for (let i = 0; i < 16 && S(u).layer !== 5; i++) u.knob("K2", 1, 40);
  u.run(2000);
  r = await rec();
  note("sound 3, KNOB 2 OFF -> 1 -> 2 -> 4 -> 5 (1 <-> 2 paired before): " + JSON.stringify(layers(r).slice(0, 6)));
  check(S(u).place === 2 && layers(r)[2] === 4 && layers(r)[4] === 2, "E7 sound 3 + LAYER 5: 3 <-> 5 written", layers(r).slice(0, 6));
  check(layers(r)[0] === 1 && layers(r)[1] === 0, "QW-V20-E21 turning KNOB 2 on sound 3 past sounds 1 and 2 (already a pair) on the way to 5 leaves their pair", `1 <-> 2 lost on the way (each step is applied and autosaved): ${JSON.stringify(layers(r).slice(0, 6))}`);
  shot(u, "e7-song-p4-layer-3-5");
  // mutual, one step: pairs 4 <-> 5 and 2 <-> 3 (made without passing a pair), then sound 3 + LAYER 4 (the next value)
  {
    const w = await E.boot(); const { rec: rw } = await api(w);
    page4(w);
    w.knob("K1", 3); for (let i = 0; i < 16 && S(w).layer !== 5; i++) w.knob("K2", 1, 40);
    w.knob("K1", -2); for (let i = 0; i < 16 && S(w).layer !== 3; i++) w.knob("K2", 1, 40);
    w.run(2000);
    let L = layers(await rw());
    check(L[1] === 2 && L[2] === 1 && L[3] === 4 && L[4] === 3, "E7 two pairs in one song: 2 <-> 3 and 4 <-> 5 (BK_GET)", L.slice(0, 6));
    check(hear(w).v === 2, "E7 sound 2 chosen: a key plays 2 + 3 (voices 2)");
    w.knob("K1", 1); w.knob("K2", 1); const now = S(w);
    w.run(2000);
    L = layers(await rw());
    check(now.place === 2 && now.layer === 4 && L[2] === 3 && L[3] === 2, "E7 sound 3, KNOB 2 one step (2 -> 4): 3 <-> 4", { place: now.place, layer: now.layer, L: L.slice(0, 6) });
    check(L[1] === null, "E7 ... sound 3's old partner (2) lets go (no back-link)", L.slice(0, 6));
    check(L[4] === null, "E7 ... sound 4's old partner (5) lets go (no back-link)", L.slice(0, 6));
    check(L.filter((x) => x !== null).length === 2, "E7 ... exactly one pair left (no chain, no half pair)", L);
    shot(w, "e7-song-p4-layer-3-4");
    stage(w); w.knob("PRESETS", 1); const s4 = S(w); w.knob("PRESETS", 1); const s5 = S(w);
    check(s4.layer === 3 && s5.layer === 0 && !unsaved(w), "E7 STAGE: sound 4 shows LAYER 3 (STATE 27 = 3), sound 5 none; no unsaved mark", { s4: s4.layer, s5: s5.layer });
  }
  page4(u);
  // OFF clears both sides (sound 3 <-> 5; sound 3 is the chosen one)
  for (let i = 0; i < 20 && S(u).layer !== 0; i++) u.knob("K2", -1, 40);
  u.run(2000);
  r = await rec();
  check(S(u).place === 2 && S(u).layer === 0 && layers(r).every((x) => x === null), "E7 KNOB 2 to OFF: both sides cleared (BK_GET: no layer at all)", layers(r).slice(0, 6));
  shot(u, "e7-song-p4-off-again");
  check(hear(u).v === 1, "E7 after OFF a key plays one sound (voices 1)");
  // SAVE (hold) on the page writes it at once too; HOME / SAVE as other SONG pages
  u.knob("K1", -2); u.knob("K2", 1); u.hold("SAVE", 1300);
  r = await rec();
  check(layers(r)[0] === 1 && layers(r)[1] === 0 && S(u).page === 38, "E7 KNOB 2 then SAVE held on the page: written (1 <-> 2), the page stays", { L: layers(r).slice(0, 3), page: S(u).page });
  const nav = {};
  for (const pg of [0, 1, 3]) { stage(u); u.tap("SAVE"); u.tap("SAVE"); u.knob("PRESETS", pg); u.tap("SAVE"); const sv = lm(u); u.tap("HOME"); const h1 = lm(u); u.tap("HOME"); nav[pg + 1] = JSON.stringify([sv, h1, lm(u)]); }
  note("SONG pages: SAVE -> [mic, level, page], HOME, HOME: " + JSON.stringify(nav));
  check(nav[4] === nav[1] && nav[4] === nav[2], "E7 page 4/4: SAVE and HOME go where they go from SONG pages 1 and 2 (level 3 SOUNDS, back to SONG, then level 1)", nav);
  stage(u);
  // no layer onto itself / the drums / an empty place: a full sweep of KNOB 2 on sound 1, on a fresh unit
  {
    const w = await E.boot();
    page4(w); const seen = [S(w).layer];
    for (let i = 0; i < 20; i++) { w.knob("K2", 1, 30); seen.push(S(w).layer); }
    shot(w, "e7-song-p4-layer-last");
    for (let i = 0; i < 20; i++) w.knob("K2", -1, 30);
    w.run(2000);
    const vals = [...new Set(seen)];
    note("KNOB 2 sweep on sound 1, STATE 27: " + seen.join(","));
    check(!vals.includes(1) && !vals.includes(16) && vals.length === 15 && vals[0] === 0, "E7 LAYER choices: OFF + the 14 other sounds; never itself (1), never the empty place 16; the drums are no place", vals);
    check(seen[seen.length - 1] === 15 && seen[19] === 15, "E7 KNOB 2 stops at the last sound", seen.slice(-3));
    const { rec: rw } = await api(w);
    check(layers(await rw()).every((x) => x === null) && !unsaved(w), "E7 sweep back to OFF: nothing left in the record, no unsaved mark");
  }
  // SHOW: the page is not reachable, KNOB 2 on STAGE does not layer
  {
    const before = await rec();
    u.hold("HOME", 3600); u.run(500);
    check(S(u).show === 1, "E7 SHOW on (HOME held)");
    u.tap("SAVE"); u.tap("SAVE");
    check(S(u).level === 0, "E7 SHOW: SAVE does not open the SONG level (page 4/4 not reachable)", lm(u));
    const l0 = S(u).layer; u.knob("K2", 2); u.run(2000);
    const after = await rec();
    check(S(u).layer === l0 && after.equals(before), "E7 SHOW: KNOB 2 on STAGE changes no layer, nothing written", { l0, l1: S(u).layer, d: diff(before, after).join(" ") });
    shot(u, "e7-show-k2");
    u.knob("K2", -2); u.hold("HOME", 3600); u.run(800);
    check(S(u).show === 0 && !unsaved(u), "E7 back to REH, nothing unsaved");
  }
  // kept after a reboot (the record in flash): sound 1 plays both
  {
    const w = await E.boot({ nor: u.nor().slice(), welcome: false }); w.run(800);
    check(S(w).place === 0 && S(w).layer === 2, "E7 after a reboot: sound 1 chosen with LAYER 2 (STATE 27)", S(w));
    check(hear(w).v === 2, "E7 after a reboot: a key plays both (voices 2)");
    shot(w, "e7-reboot-stage");
  }
  return u;
}

async function e9() {
  note("---- E9: a place whose USER sound was erased");
  const u = await E.boot(); const { A, rec } = await api(u);
  // U01 made on the unit (BROWSE > USER > + NEW SOUND, SAVE) and PUT ON the empty place 16
  u.knob("PRESETS", 2);
  u.hold("EDIT", 1200); u.knob("K2", 2); u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 5); u.tap("HOME"); u.tap("SAVE"); u.run(1500);
  u.knob("K1", 1); u.tap("SAVE"); u.tap("SAVE"); u.run(1000);
  stage(u);
  u.hold("SAVE", 1300); u.run(1500);
  let r = await rec(); const rUser = Buffer.from(r);
  check(C.v5(r).pl[15].kind === 1 && C.v5(r).pl[15].user === 1 && S(u).nsounds === 16 && S(u).place === 15, "E9 setup: U01 made on the unit, PUT ON place 16, song saved (BK_GET place 16 = USER slot 1; 16 sounds)", { p16: C.v5(r).pl[15], n: S(u).nsounds });
  const hu = hear(u);
  shot(u, "e9-stage-user");
  const nameUser = textW(u, [28, 136, 180, 152], (R, G, B) => R + G + B < 200);
  // erase U01 (BROWSE > USER > U01, KNOB 4 ERASE, SAVE twice: "IN 1 SONG: SAVE AGAIN")
  const o52 = Buffer.from((await A.objects()).m.get(52));
  u.hold("EDIT", 1200); u.knob("K2", 2); u.knob("K1", 1); u.knob("K4", 5); u.tap("SAVE"); shot(u, "e9-erase-ask"); u.tap("SAVE"); u.run(1000);
  shot(u, "e9-erased");
  const o52b = Buffer.from((await A.objects()).m.get(52));
  check(!o52.equals(o52b), "E9 ERASE U01: the USER object changed (BK_GET 52)", diff(o52, o52b).length + " bytes");
  stage(u);
  shot(u, "e9-stage-empty");
  const s = S(u);
  check(s.nsounds === 16 && s.place === 15, "E9 after the erase: the place stays in the list and the count (STATE 22 = 16, chosen place 16)", s);
  const nameEmpty = textW(u, [28, 136, 180, 152], (R, G, B) => R + G + B < 200);
  note(`STAGE row 16 name width: USER ${nameUser} px, after the erase ${nameEmpty} px ("SOULORGA" -> "EMPTY")`);
  check(nameEmpty !== nameUser && nameEmpty > 0, "E9 STAGE row 16 relabelled (see v20l-e9-stage-empty.png: \"16 EMPTY\")", { nameUser, nameEmpty });
  const he = hear(u);
  check(he.v > 0 && he.rms > 0.005, "E9 the EMPTY place chosen plays (INIT): voices > 0, audible", { user: hu, empty: he });
  r = await rec();
  check(r.equals(rUser), "E9 the erase does not touch the song's record (BK_GET bank 41 the same)", diff(rUser, r).join(" "));
  check(!unsaved(u), "QW-V20-E18 after erasing a USER sound the song on screen is not marked unsaved (nothing in it changed; NOT SAVED would ask at SHOW)", "red mark on STAGE, see v20l-e9-stage-empty.png");
  { u.hold("HOME", 3600); u.run(300); const asks = S(u).show === 0; shot(u, "e9-erase-notsaved"); if (asks) u.tap("HOME"); else u.hold("HOME", 3600); u.run(500); note(`after the erase, HOME held 3 s: ${asks ? "NOT SAVED asks (still REH)" : "SHOW at once"}`); }
  // SELECT stops on it (REH), both ways
  u.knob("PRESETS", -1); const a = S(u).place; u.knob("PRESETS", 1); const b = S(u).place; u.knob("PRESETS", 2); const c = S(u).place;
  check(a === 14 && b === 15 && c === 15, "E9 SELECT (printed PRESETS) reaches the EMPTY place and stops on it (last)", { a, b, c });
  // the SOUNDS page (level 3) names it the same way
  u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE"); u.run(300);
  shot(u, "e9-sounds-page");
  const wRow = textW(u, [50, 179, 160, 194], (R, G, B) => R + G + B < 200), w15 = textW(u, [50, 162, 160, 177], (R, G, B) => R + G + B > 450);
  note(`SOUNDS page: row 16 name width ${wRow} px (4 letters "INIT" vs 5 "EMPTY"; row 15 "8BIT ARP", 8 letters: ${w15} px)`);
  check(Math.round(wRow / (w15 / 8)) === 5, "QW-V20-E19 SOUNDS page names the erased place as STAGE does (\"EMPTY\")", `the SOUNDS page says "INIT" (${wRow} px = 4 letters), STAGE "EMPTY": v20l-e9-sounds-page.png`);
  stage(u);
  // a reboot before any save: still EMPTY and counted
  {
    const w = await E.boot({ nor: u.nor().slice(), welcome: false }); w.run(800);
    check(S(w).nsounds === 16 && S(w).place === 15, "E9 reboot before saving: 16 sounds, the EMPTY place chosen", S(w));
    shot(w, "e9-reboot-stage");
    w.hold("HOME", 3600); w.run(500);
    w.knob("PRESETS", -1); const x = S(w).place; w.knob("PRESETS", 1); const y = S(w).place; w.knob("PRESETS", 1); const z = S(w).place;
    check(S(w).show === 1 && x === 14 && y === 15 && z === 15, "E9 SHOW: SELECT stops on the EMPTY place", { x, y, z });
    const hs = hear(w);
    check(hs.v > 0 && hs.rms > 0.005, "E9 SHOW: the EMPTY place plays (voices, RMS)", hs);
    shot(w, "e9-show-empty");
  }
  // SAVE now: what the record gets for the place
  u.hold("SAVE", 1300); u.run(1500);
  r = await rec();
  const p = C.v5(r).pl[15];
  shot(u, "e9-stage-after-save");
  note("place 16 after SAVE: " + JSON.stringify(p));
  check(p.kind === 1 && p.user === 1, "QW-V20-E9 SAVE after the erase keeps place 16 a USER place (EMPTY, its own INIT), not a factory preset", `BK_GET place 16: factory engine ${p.engine} preset ${p.preset} (user ${p.user}); STAGE now names it as that preset`);
  check(diff(rUser, r).every((d) => +d.split(":")[0] >= 24 + 15 * 7 && +d.split(":")[0] < 24 + 16 * 7), "E9 SAVE after the erase: no other byte of the record changes", diff(rUser, r).join(" "));
  // the same erase, then another sound chosen and back before SAVE: the place gets yet another preset
  {
    const w = await E.boot(); const { rec: rw } = await api(w);
    w.knob("PRESETS", 2);
    w.hold("EDIT", 1200); w.knob("K2", 2); w.tap("SAVE"); w.tap("SAVE"); w.knob("K1", 5); w.tap("HOME"); w.tap("SAVE"); w.run(1500);
    w.knob("K1", 1); w.tap("SAVE"); w.tap("SAVE"); w.run(1000); stage(w); w.hold("SAVE", 1300); w.run(1500);
    w.hold("EDIT", 1200); w.knob("K2", 2); w.knob("K1", 1); w.knob("K4", 5); w.tap("SAVE"); w.tap("SAVE"); w.run(1000); stage(w);
    w.hold("SAVE", 1300); w.run(1500);
    const q = C.v5(await rw()).pl[15];
    shot(w, "e9-stage-after-save-2");
    note("place 16 after SAVE (saved right after the erase, place not chosen again): " + JSON.stringify(q));
    check(q.engine === p.engine && q.preset === p.preset && q.user === p.user, "QW-V20-E9 what SAVE writes for the erased place does not depend on what was played before", `first run: engine ${p.engine} preset ${p.preset}; second run: engine ${q.engine} preset ${q.preset}`);
  }
}

async function glo4() {
  note("---- GLO 4/11 MIDI CHANNELS: LAST IN");
  const u = await E.boot();
  u.tap("GLO"); u.knob("PRESETS", 3);
  check(S(u).page !== 127 && S(u).level === 0, "GLO 4/11 MIDI CHANNELS open", lm(u));
  shot(u, "glo4-last-in-none");
  const line = [0, 170, 240, 186];
  const h = [u.hash(line)];
  const probe = (st, d1, name) => { u.ex.web_midi(st, d1, 100); u.run(40); const v = voices(u), r = E.rms(u, 120); if ((st & 0xF0) === 0x90) u.ex.web_midi(0x80 | (st & 15), d1, 0); u.run(500); h.push(u.hash(line)); shot(u, "glo4-last-in-" + name); return { v, rms: +r.toFixed(4) }; };
  const ch5 = probe(0x94, 60, "n60-ch5"), ch1 = probe(0x90, 62, "n62-ch1"), ch10 = probe(0x99, 36, "n36-ch10");
  u.midi(0xB1, 7, 64, 300); h.push(u.hash(line)); shot(u, "glo4-last-in-cc7-ch2");
  const song0 = S(u).song; u.midi(0xC2, 5, 0, 600); h.push(u.hash(line)); shot(u, "glo4-last-in-pc-ch3");
  note("heard: ch5 " + JSON.stringify(ch5) + " ch1 " + JSON.stringify(ch1) + " ch10 " + JSON.stringify(ch10));
  check(new Set(h).size === h.length, "GLO 4: LAST IN changes with every message (--, N60/5, N62/1, N36/10, C7/2, PC6/3)", h.length);
  check(ch5.v === 0 && ch5.rms < 0.002, "GLO 4: N60 on ch 5 (\"> IGNORED\") is not heard", ch5);
  check(ch1.v === 1 && ch1.rms > 0.005, "GLO 4: N62 on ch 1 (\"> KEYS\") plays the chosen sound", ch1);
  check(S(u).song === song0, "GLO 4: PC on ch 3 (\"> IGNORED\") changes no song");
  check(ch10.rms > 0.02, "GLO 4: N36 on ch 10 (\"> DRUMS\") plays the drums, as LAST IN says", ch10);
  check(ch10.rms < 0.002, "QW-V20-E20 GLO 4 MULTI OFF says \"ALL OTHER CHANNELS: IGNORED\" and ch 10 is ignored (1.4.2: silent); 2.0 plays the drums on ch 10 (LAST IN \"> DRUMS\")", `drums heard on ch 10, RMS ${ch10.rms}; v20l-glo4-last-in-n36-ch10.png`);
  // MULTI ON: P2 / P3 channels say PLAYER
  u.knob("K4", 1);
  const m2 = probe(0x91, 60, "multi-n60-ch2"), m4 = probe(0x93, 60, "multi-n60-ch4");
  note("MULTI ON: ch2 " + JSON.stringify(m2) + " ch4 " + JSON.stringify(m4) + " (player 2 holds nothing: silent; LAST IN \"> PLAYER\")");
  check(m4.v === 0, "GLO 4 MULTI ON: ch 4 (\"> IGNORED\") not heard", m4);
  u.knob("K4", -1); u.tap("HOME"); u.run(2500);
}

async function editor() {
  if (process.env.QA_NO_BROWSER) { note("editor part skipped (QA_NO_BROWSER)"); return; }
  note("---- E7 in the editor 2.0 (Read through the bridge, emulator /emu-v5c/)");
  const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
  const V = require("./qa-v20-views-lib.cjs");
  const P = await import("/home/user/wt20/web/editor/js/proto.js");
  const b = await L.launch();
  try {
    const { p, ctx, errs } = await L.editor(b, "/editor/", { wait: 800 });
    const { emu, eerrs } = await L.withEmu(p, ctx, { emuPath: process.env.QA_EMU || "/emu-v5c/", wait: 7000 });
    await L.emuTap(emu, "SAVE");                                    // (the welcome)
    let nid = 0;
    const sx = (bytes) => emu.evaluate(([bytes, id]) => new Promise((res) => {
      const on = (ev) => { const m = ev.data; if (m && m.lnp === "sysex-reply" && m.id === id) { removeEventListener("message", on); res(m.bytes); } };
      addEventListener("message", on); postMessage({ lnp: "sysex", id, bytes }, location.origin); setTimeout(() => res(null), 4000);
    }), [Array.from(bytes), "qa" + (++nid)]);
    const rq = async ([cmd, args]) => { const out = await sx(P.frame(cmd, args)); for (const f of P.splitFrames(Uint8Array.from(out || []))) { const x = P.unframe(f); if (x && x.cmd === cmd) return x.a; } throw new Error("no answer " + cmd); };
    const st = async () => { const a = await rq([99, [0]]); return a; };
    const info = await P.readInfo(rq);
    check(info.lnp === 2 && info.songVer === 5, "editor bridge: the /emu-v5c/ emulator answers INFO lnp 2, songVer 5", { lnp: info.lnp, songVer: info.songVer });
    const turn = async (name, n) => { const h = emu.locator(`.hit.knob[aria-label="${name}"]`); const bb = await h.boundingBox(); await emu.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2); for (let i = 0; i < Math.abs(n); i++) { await emu.mouse.wheel(0, n > 0 ? -100 : 100); await emu.waitForTimeout(250); } };
    const lcd = async (name) => { const d = await emu.evaluate(() => { const s = document.getElementById("screen"), c = document.createElement("canvas"); c.width = c.height = 480; const x = c.getContext("2d"); x.imageSmoothingEnabled = false; x.drawImage(s, 0, 0, 480, 480); return c.toDataURL("image/png"); }); fs.writeFileSync(`${SH}/${name}`, Buffer.from(d.split(",")[1], "base64")); };
    // on the unit's own panel: sound 3 + LAYER 5 on SONG 4/4
    await L.emuTap(emu, "SAVE"); await L.emuTap(emu, "SAVE");
    await turn("PRESETS", 3); await turn("KNOB 1", 2); await turn("KNOB 2", 4);
    await emu.waitForTimeout(2500);
    await lcd("v20l-ed-unit-song-p4-3-5.png");
    const sv = await st(); note("bridge STATE (after sub, rc): " + JSON.stringify(sv && sv.slice(0, 30)));
    const it41 = (await P.bkList(rq)).find((x) => x.id === 41);
    const lay = C.v5(C.songsOf(Buffer.from(await P.bkRead(rq, it41)))[0]).pl.map((x) => x.layer);
    check(lay[2] === 4 && lay[4] === 2, "E7 on the emulator page: SONG 4/4 sound 3 + LAYER 5 (panel knobs), BK_GET bank 41: 3 <-> 5", lay.slice(0, 6));
    await L.emuTap(emu, "HOME"); await L.emuTap(emu, "HOME");
    await p.click("#bRead"); await L.waitWork(p, 60000); await p.waitForTimeout(1500);
    const m1 = await L.msg(p);
    check(!/older|newer|editorOld|update/i.test(m1) && !errs.length, "editor 2.0 reads the emulator", m1 + " " + errs.join(" | "));
    await V.tab(p, "set");
    const lis = await p.$$eval("#lists ul.list li", (ls) => ls.map((l) => l.textContent.trim()));
    const qi = lis.findIndex((t) => /MY ATUN/.test(t));
    if (check(qi >= 0, "the editor's song library lists MY ATUN", lis.slice(0, 3))) {
      await V.libPick(p, qi); await p.waitForTimeout(800);
      const t = await V.table(p);
      const row = (pl) => t.find((x) => x.place === pl) || {};
      note("editor table layers: " + JSON.stringify(t.map((x) => [x.place + 1, x.layer, x.layerMark])));
      check(row(2).layer === "5" && row(4).layer === "3", "E7 editor 2.0, song view: sound 3's Layer = 5 and sound 5's Layer = 3 (the unit's pair)", { r3: row(2).layer, r5: row(4).layer });
      check(t.filter((x) => x.layer && x.layer !== "0").length === 2 && row(2).layerMark && row(4).layerMark, "E7 editor 2.0: only those two rows layered, both marked \"+ Layer\"", t.filter((x) => x.layer !== "0").map((x) => x.place + 1));
      await V.shot(p, "v20l-ed-song-layer-3-5.png");
    }
    check(!errs.length && !eerrs.length, "no page errors (editor, emulator)", errs.concat(eerrs).join(" | "));
  } finally { await b.close(); }
}


async function extras() {
  note("---- other screens met on the way");
  // the SOUNDS page's cursor (KNOB 1): the unsaved mark, and HOME choosing the row
  {
    const u = await E.boot(); const { rec } = await api(u); const r0 = await rec();
    u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE"); u.run(300);
    const m0 = unsaved(u); u.knob("K1", 3); u.run(300); const m1 = unsaved(u), onPage = S(u).place;
    shot(u, "sounds-cursor-unsaved");
    u.run(2000); const m2 = unsaved(u);
    stage(u); const after = S(u).place, m3 = unsaved(u), r1 = await rec();
    shot(u, "sounds-cursor-home-stage");
    note(`SOUNDS page: mark before ${m0}, cursor on row 4 ${m1} (2 s later ${m2}); STATE place on the page ${onPage}, after HOME on STAGE ${after}; record changed: ${!r0.equals(r1)}`);
    check(!m1 && !m2, "QW-V20-E22 SOUNDS page: moving the cursor (KNOB 1) to another row does not mark the song unsaved (nothing changes in it)", `red mark while the cursor is off the chosen row; record unchanged: ${r0.equals(r1)}`);
    check(after === onPage, "QW-V20-E22 SOUNDS page: HOME leaves the chosen sound as it was (the page said \"NOT PLAYING: CHOOSE IT\", nothing was chosen)", `chosen place ${onPage} on the page -> ${after} on STAGE after HOME`);
  }
  // SHOW + LATCH tied to the player (design E2): what the LAT box says
  {
    const u = await E.boot();
    const lat = () => u.count([60, 222, 96, 238], (R, G, B) => R > 200 && G > 140 && B < 110);
    u.hold("HOME", 3600); u.run(500);
    cc(u, 28); u.keyDown(7); u.run(300); u.keyUp(7); u.run(500);
    const l1 = lat(); u.knob("PRESETS", 1);
    u.keyDown(9); u.run(300); u.keyUp(9); u.run(900);
    const s = S(u), v = voices(u), l2 = lat();
    shot(u, "show-latch-sound2");
    note(`SHOW, LATCH on sound 1 then sound 2 chosen: LAT box ${l1} -> ${l2} px lit, STATE latch ${s.latch}, sound 2's note after release: voices ${v} (sound 1's latched note), ring ${s.ringPlaces}`);
    check(l1 > 40 && s.ringPlaces.join() === "0" && v === 1, "design E2 in SHOW: sound 1 latched and ringing, sound 2's note not latched");
    check(l2 < 10 || v === 2, "QW-V20-E23 SHOW: the LAT box shows the chosen sound's LATCH (lit only if its keys latch)", `LAT lit (${l2} px) and STATE latch ${s.latch} while sound 2's keys do not latch; LATCH pressed now says LATCH OFF and lets go sound 1`);
    cc(u, 28); shot(u, "show-latch-press-on-sound2");
    u.hold("HOME", 3600); u.run(500);
  }
}

(async () => {
  note("wasm " + process.env.EMU_WASM);
  await e7();
  await e9();
  await glo4();
  await extras();
  await editor();
  E.done("qa-v20-emu-layer");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
