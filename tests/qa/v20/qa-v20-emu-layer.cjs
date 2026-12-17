// QA (no product code): re-test of Core build 6bcb7b6 (emulator copy emu-2.0-e6db836, staged at docs/emu-v5d), wasm in
// node (qa-v20-emu-lib.cjs) plus the editor 2.0 through the emulator bridge (Playwright).
// Design since 6bcb7b6 (Core notes + coordinator UX decision), checked as such, not as faults:
//   E7/E21  SONG 4/5 LAYER by sound (KNOB 1 SOUND, KNOB 2 LAYER): heard at once, NOT saved by itself: red unsaved
//           mark until SAVE (like level and pan); SAVE writes the mutual pair; loading another song drops the change;
//           KNOB 2 walks from the pairs as they were when you started turning on that sound (a pair passed over keeps
//           its partner); landing on a paired sound lets its old partner go (mutual, no chains).
//   E9/E18/E19  a place whose USER sound was erased: SAVE keeps the USER reference bytes; choosing it / erasing its
//           USER sound is no edit (no unsaved mark); STAGE and SOUNDS both name it EMPTY.
//   E20     GLO 4 MULTI OFF: "CH <drums ch> DRUMS, OTHERS IGNORED"; the number follows GLO 6's DR; DR OFF: "ALL OTHER
//           CHANNELS: IGNORED".
//   E22     SOUNDS: KNOB 1 browsing is no edit; LEVEL on a row not heard says "HOME CHOOSES IT FIRST"; HOME chooses the
//           browsed row (design).   E23 LATCH stays with its player in SHOW (design QF-43).
//   MIX     SONG's 5th page: level / pan per place (+ the drums), SWING; unsaved until SAVE.
// Evidence: STATE (cmd 99), STATS voices, audio RMS (L/R), BK_GET bytes (songcodec.cjs), LCD PNG (QA_SHOTS/v20m-*.png).
//   EMU_WASM=/home/user/wt20/docs/emu-v5d/livenperf.wasm QA_BASE=http://localhost:8767 QA_EMU=/emu-v5d/ \
//     NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-layer.cjs            (QA_NO_BROWSER=1: skip the editor part)
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5d/livenperf.wasm";
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
const E = require("./qa-v20-emu-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const PFX = process.env.QA_PFX || "v20m";
const WASM_PREV = process.env.EMU_WASM_PREV || "/home/user/wt20/docs/emu-v5c/livenperf.wasm";   // (4a96c59: 4 SONG pages)
const S = (u) => E.stateOf(u.state());
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;          // (the red square left of the battery)
const voices = (u) => E.statsOf(u.stats()).voices;
const cc = (u, c, ms = 900) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
const shot = (u, n) => u.png(`${SH}/${PFX}-${n}.png`);
function strings(file) { const b = fs.readFileSync(file), out = []; let cur = []; for (const c of b) { if (c >= 32 && c < 127) cur.push(c); else { if (c === 0 && cur.length >= 2) out.push(Buffer.from(cur).toString()); cur = []; } } return out.join("\n"); }
const lm = (u) => [u.micLevel(), S(u).level, S(u).page];
const stage = (u) => { for (let i = 0; i < 6 && S(u).page !== 127; i++) u.tap("HOME"); u.run(200); };
const song = (u, pg) => { stage(u); u.tap("SAVE"); u.tap("SAVE"); if (pg) u.knob("PRESETS", pg); };
const page4 = (u) => song(u, 3);
const mixPage = (u) => song(u, 4);
const saveHeld = (u) => { u.hold("SAVE", 1300); u.run(1500); };
// the unsaved mark over time (every 100 ms): (after SysEx reads the panel redraws the header late: ask after ~3 s)
const markLine = (u, n) => { const t = []; for (let i = 0; i < n; i++) { u.run(100); t.push(unsaved(u) ? 1 : 0); } return t.join(""); };
// a key on the chosen sound: voices while held, audio RMS (L, R)
function lr(u, ms = 150) { let l = 0, r = 0; const N = Math.round(ms * 44.1); let n = 0; for (let k = 0; k < N; k += 128) { u.ex.web_render(128); const L = new Float32Array(u.ex.memory.buffer, u.ex.web_out_l(), 128), R = new Float32Array(u.ex.memory.buffer, u.ex.web_out_r(), 128); for (let i = 0; i < 128; i++) { l += L[i] * L[i]; r += R[i] * R[i]; n++; } } return [+Math.sqrt(l / n).toFixed(4), +Math.sqrt(r / n).toFixed(4)]; }
function hear(u, key = 12, pre = 800) { u.run(pre); u.keyDown(key); u.run(150); const v = voices(u), r = E.rms(u, 150), [L, R] = lr(u, 150); u.keyUp(key); u.run(1200); return { v, rms: +r.toFixed(4), L, R }; }
// purple text ("+ LAYER") in a STAGE row (rows 1-4 at y 70 + 22 r)
const purple = (u, row) => u.count([130, 70 + row * 22, 236, 88 + row * 22], (R, G, B) => R > 110 && B > 170 && G < 150);
// lit text columns in a box -> the text's width in px (a rough character count without OCR)
function textW(u, r, pred) { const f = u.fb(); let a = 999, b = -1; for (let y = r[1]; y < r[3]; y++) for (let x = r[0]; x < r[2]; x++) { const v = f[y * 240 + x]; const R = ((v >> 11) & 31) * 255 / 31, G = ((v >> 5) & 63) * 255 / 63, B = (v & 31) * 255 / 31; if (pred(R, G, B)) { a = Math.min(a, x); b = Math.max(b, x); } } return b < 0 ? 0 : b - a + 1; }
const msgBar = (u) => u.count([0, 140, 240, 240], (R, G, B) => R > 230 && G > 230 && B > 230) > 1500;   // (the white message bar)

async function api(u) { const A = await E.editorApi(u); return { A, rec: async (k = 0) => Buffer.from(C.songsOf(Buffer.from((await A.objects()).m.get(41)))[k]) }; }
const layers = (r) => C.v5(r).pl.map((p) => p.layer);
const diff = (a, b) => { const d = []; for (let i = 0; i < a.length; i++) if (a[i] !== b[i]) d.push(`${i}:${a[i]}>${b[i]}`); return d; };
const offs = (d) => d.map((x) => +x.split(":")[0]);
// a second song in the set: song 1 (MY ATUN) copied to slot 2 as "QA TWO", the set = [1, 2]
async function twoSongs(u) {
  const A = await E.editorApi(u);
  const b41 = Buffer.from((await A.objects()).m.get(41)); const r = Buffer.from(C.songsOf(b41)[0]);
  r.fill(0, 12, 24); r.write("QA TWO", 12, "ascii"); r.copy(b41, 274);
  await A.bkWrite(41, Uint8Array.from(b41)); u.run(500);
  const st = new A.ST.Store(); await st.read(A.rq); st.setobj.set.slot = [0, 1]; await st.send(A.rq); u.run(1500);
}
function goPos(u, k) { for (let i = 0; i < 10 && u.state()[2] !== k; i++) cc(u, u.state()[2] < k ? 21 : 20); u.run(800); return u.state()[2] === k; }

async function e7() {
  note("---- E7 / E21: SONG 4/5 LAYER by sound (unsaved until SAVE)");
  const s20 = strings(process.env.EMU_WASM);
  for (const t of ["LNK 1", "LNK 2", "LNK 3"]) check(!s20.includes(t), `E7 the firmware no longer holds "${t}" (no per-track LINK page)`);
  const u = await E.boot(); const { rec } = await api(u);
  const r0 = await rec();
  check(layers(r0).every((x) => x === null), "E7 fresh unit: MY ATUN has no LAYER (BK_GET)", layers(r0));
  page4(u); u.run(3000);
  check(S(u).level === 2 && S(u).page === 38 && u.micLevel() === 2, "E7 SONG level page 4 (LAYER) reached (level 2, mic 2)", lm(u));
  shot(u, "e7-song-p4-off");
  const lit = (r) => u.count(r, (R, G, B) => R + G + B > 300);
  check(lit([122, 16, 238, 34]) < 10 && lit([2, 16, 118, 34]) > 40, "E7 page 4: two knob columns (SOUND, LAYER); columns 3-4 empty", { c34: lit([122, 16, 238, 34]), c12: lit([2, 16, 118, 34]) });
  check(S(u).layer === 0 && !unsaved(u), "E7 page 4, LAYER OFF: STATE 27 = 0, nothing unsaved");
  u.knob("K1", 1); const a = S(u).place; u.knob("K1", -3); const b = S(u).place; u.knob("K1", 30); const c = S(u).place; u.knob("K1", -30);
  check(a === 1 && b === 0 && c === 14 && S(u).place === 0, "E7 KNOB 1 = SOUND: chooses the next / previous sound (STATE 21), stops at both ends (0, 14)", { a, b, c });
  check(S(u).level === 2 && S(u).page === 38 && !unsaved(u), "E7 KNOB 1 keeps the page and is no edit (no unsaved mark)", lm(u));
  // KNOB 2 = LAYER: heard at once
  const h0 = hear(u);
  u.knob("K2", 1);
  check(S(u).layer === 2, "E7 KNOB 2 +1: sound 1 + LAYER sound 2 at once (STATE 27 = partner + 1 = 2)", S(u).layer);
  shot(u, "e7-song-p4-layer-1-2");
  u.keyDown(12); u.run(60); const h1 = { v: voices(u), rms: +E.rms(u, 60).toFixed(4) }; u.keyUp(12);
  check(h1.v === 2 && h0.v === 1 && h1.rms > h0.rms * 1.1, "E7 a key right after the turn plays both sounds (voices 1 -> 2, louder)", { before: h0, after: h1 });
  // no longer saved by itself: the mark comes and stays; nothing written
  const t = markLine(u, 60);
  note(`unsaved mark after KNOB 2, every 100 ms for 6 s: ${t}`);
  check(t.indexOf("1") >= 0 && t.indexOf("1") <= 20 && !t.slice(t.indexOf("1")).includes("0"), "design E21/UX: LAYER marks the song unsaved (within 2 s) and the mark stays (no autosave)", t);
  let r = await rec();
  check(r.equals(r0), "design E21/UX: 6 s after KNOB 2 nothing is written (BK_GET bank 41 unchanged)", diff(r0, r).join(" "));
  // STAGE: "+ LAYER" on the partner's row, still unsaved
  stage(u); u.run(3000);
  check(unsaved(u), "E7 back on STAGE: the red unsaved mark is there (LAYER not saved yet)");
  shot(u, "e7-stage-plus-layer-unsaved");
  const p1 = [purple(u, 0), purple(u, 1)];
  u.knob("PRESETS", 1); const p2 = [purple(u, 0), purple(u, 1)], st2 = S(u);
  u.knob("PRESETS", -1);
  check(p1[0] < 5 && p1[1] > 20, "E7 STAGE, sound 1 chosen: \"+ LAYER\" on sound 2's row", p1);
  check(p2[0] > 20 && p2[1] < 5 && st2.layer === 1, "E7 STAGE, sound 2 chosen: \"+ LAYER\" on sound 1's row, STATE 27 = 1 (mutual)", { p2, layer: st2.layer });
  // HOME held with the unsaved LAYER: NOT SAVED asks (as for level / pan); HOME there cancels, the LAYER stays
  u.hold("HOME", 3600); u.run(300);
  const asked = S(u).show === 0; shot(u, "e7-layer-notsaved");
  u.tap("HOME"); u.run(500);
  check(asked && S(u).show === 0 && S(u).layer === 2, "E7 unsaved LAYER: HOME held asks NOT SAVED; HOME cancels, the LAYER is kept", { asked, layer: S(u).layer });
  // SAVE (held on STAGE) writes it: mutual, only the two layer bytes
  saveHeld(u);
  r = await rec();
  check(layers(r)[0] === 1 && layers(r)[1] === 0 && layers(r).filter((x) => x !== null).length === 2, "E7 SAVE held: BK_GET place 1 layer -> 2 and place 2 -> 1 (mutual), nothing else", layers(r).slice(0, 6));
  check(C.v5(r).ver === 5 && offs(diff(r0, r)).every((o) => [30, 37].includes(o)) && diff(r0, r).length === 2, "E7 SAVE changed only the two layer bytes (30, 37)", diff(r0, r).join(" "));
  u.run(3000);
  check(!unsaved(u), "E7 after SAVE: no unsaved mark");
  const rA = Buffer.from(r);
  // E21: KNOB 2 on sound 3 walks OFF -> 1 -> 2 -> 4 -> 5 past the pair 1 <-> 2: the pair keeps its partner
  page4(u);
  u.knob("K1", 2);
  const walk = [S(u).layer]; for (let i = 0; i < 16 && S(u).layer !== 5; i++) { u.knob("K2", 1, 40); walk.push(S(u).layer); }
  note("sound 3, KNOB 2 (STATE 27 each step): " + walk.join(","));
  check(S(u).place === 2 && S(u).layer === 5, "E21 sound 3 + LAYER 5 at once (STATE 27 = 5)", { place: S(u).place, layer: S(u).layer });
  u.knob("K1", -2); const l1 = S(u).layer; u.knob("K1", 1); const l2 = S(u).layer; u.knob("K1", 1);
  check(l1 === 2 && l2 === 1, "QW-V20-E21 (design 6bcb7b6) the pair 1 <-> 2 passed over keeps its partner (sound 1 LAYER 2, sound 2 LAYER 1)", { l1, l2 });
  r = await rec();
  check(r.equals(rA), "E21 before SAVE nothing new is written (BK_GET as after the last SAVE)", diff(rA, r).join(" "));
  saveHeld(u);
  r = await rec();
  note("after SAVE: layers " + JSON.stringify(layers(r).slice(0, 6)));
  check(S(u).page === 38 && layers(r)[0] === 1 && layers(r)[1] === 0 && layers(r)[2] === 4 && layers(r)[4] === 2 && layers(r).filter((x) => x !== null).length === 4, "E21 SAVE held on the page: 1 <-> 2 and 3 <-> 5 written (two pairs), the page stays", { page: S(u).page, L: layers(r).slice(0, 6) });
  check(offs(diff(rA, r)).every((o) => [44, 58].includes(o)), "E21 SAVE changed only places 3 and 5's layer bytes (44, 58)", diff(rA, r).join(" "));
  shot(u, "e7-song-p4-layer-3-5");
  // mutual, one step: pairs 4 <-> 5 and 2 <-> 3, then sound 3 + LAYER 4 (the next value): 4's old partner lets go
  {
    const w = await E.boot(); const { rec: rw } = await api(w);
    page4(w);
    w.knob("K1", 3); for (let i = 0; i < 16 && S(w).layer !== 5; i++) w.knob("K2", 1, 40);
    w.knob("K1", -2); for (let i = 0; i < 16 && S(w).layer !== 3; i++) w.knob("K2", 1, 40);
    saveHeld(w);
    let L = layers(await rw());
    check(L[1] === 2 && L[2] === 1 && L[3] === 4 && L[4] === 3, "E7 two pairs in one song: 2 <-> 3 and 4 <-> 5 (made, SAVE, BK_GET)", L.slice(0, 6));
    check(hear(w).v === 2, "E7 sound 2 chosen: a key plays 2 + 3 (voices 2)");
    w.knob("K1", 1); w.knob("K2", 1); const now = S(w);
    saveHeld(w);
    L = layers(await rw());
    check(now.place === 2 && now.layer === 4 && L[2] === 3 && L[3] === 2, "E7 sound 3, KNOB 2 one step (2 -> 4), SAVE: 3 <-> 4", { place: now.place, layer: now.layer, L: L.slice(0, 6) });
    check(L[1] === null, "E7 ... sound 3's old partner (2) lets go (no back-link)", L.slice(0, 6));
    check(L[4] === null, "E7 ... sound 4's old partner (5) lets go (no back-link)", L.slice(0, 6));
    check(L.filter((x) => x !== null).length === 2, "E7 ... exactly one pair left (no chain, no half pair)", L);
    shot(w, "e7-song-p4-layer-3-4");
    stage(w); w.run(3000); w.knob("PRESETS", 1); const s4 = S(w); w.knob("PRESETS", 1); const s5 = S(w);
    check(s4.layer === 3 && s5.layer === 0 && !unsaved(w), "E7 STAGE: sound 4 shows LAYER 3 (STATE 27 = 3), sound 5 none; no unsaved mark", { s4: s4.layer, s5: s5.layer });
  }
  // OFF clears both sides of 3 <-> 5 (1 <-> 2 stays)
  page4(u);
  for (let i = 0; i < 20 && S(u).layer !== 0; i++) u.knob("K2", -1, 40);
  saveHeld(u);
  r = await rec();
  check(S(u).place === 2 && S(u).layer === 0 && layers(r)[2] === null && layers(r)[4] === null && layers(r)[0] === 1 && layers(r)[1] === 0, "E7 KNOB 2 to OFF + SAVE: both sides of 3 <-> 5 cleared, 1 <-> 2 untouched", layers(r).slice(0, 6));
  shot(u, "e7-song-p4-off-again");
  check(hear(u).v === 1, "E7 after OFF a key plays one sound (voices 1)");
  // HOME / SAVE from page 4 as from the other SONG pages
  const nav = {};
  for (const pg of [0, 1, 3, 4]) { stage(u); u.tap("SAVE"); u.tap("SAVE"); u.knob("PRESETS", pg); u.tap("SAVE"); const sv = lm(u); u.tap("HOME"); const h = lm(u); u.tap("HOME"); nav[pg + 1] = JSON.stringify([sv, h, lm(u)]); }
  note("SONG pages: SAVE -> [mic, level, page], HOME, HOME: " + JSON.stringify(nav));
  check(nav[4] === nav[1] && nav[4] === nav[2], "E7 page 4: SAVE and HOME go where they go from SONG pages 1 and 2 (SOUNDS, back to SONG 1, then level 1)", nav);
  stage(u);
  // no layer onto itself / an empty place: a full sweep of KNOB 2 on sound 1 (fresh unit); back to OFF = no change
  {
    const w = await E.boot();
    page4(w); const seen = [S(w).layer];
    for (let i = 0; i < 20; i++) { w.knob("K2", 1, 30); seen.push(S(w).layer); }
    shot(w, "e7-song-p4-layer-last");
    for (let i = 0; i < 20; i++) w.knob("K2", -1, 30);
    const back = markLine(w, 30);
    const vals = [...new Set(seen)];
    note("KNOB 2 sweep on sound 1, STATE 27: " + seen.join(","));
    check(!vals.includes(1) && !vals.includes(16) && vals.length === 15 && vals[0] === 0, "E7 LAYER choices: OFF + the 14 other sounds; never itself (1), never the empty place 16; the drums are no place", vals);
    check(seen[seen.length - 1] === 15 && seen[19] === 15, "E7 KNOB 2 stops at the last sound", seen.slice(-3));
    const { rec: rw } = await api(w);
    check(layers(await rw()).every((x) => x === null) && !back.includes("1"), "E7 sweep up and back to OFF: nothing in the record, no unsaved mark (a change undone is no change)", back);
  }
  // SHOW: the page is not reachable, KNOB 2 on STAGE does not layer
  {
    const before = await rec();
    u.hold("HOME", 3600); u.run(500);
    check(S(u).show === 1, "E7 SHOW on (HOME held)");
    u.tap("SAVE"); u.tap("SAVE");
    check(S(u).level === 0, "E7 SHOW: SAVE does not open the SONG level (LAYER and MIX pages not reachable)", lm(u));
    const l0 = S(u).layer; u.knob("K2", 2); u.run(2000);
    const after = await rec();
    check(S(u).layer === l0 && after.equals(before), "E7 SHOW: KNOB 2 on STAGE changes no layer, nothing written", { l0, l1: S(u).layer, d: diff(before, after).join(" ") });
    shot(u, "e7-show-k2");
    u.knob("K2", -2); u.hold("HOME", 3600); u.run(800);
    check(S(u).show === 0, "E7 back to REH");
  }
  // a reboot: what was SAVEd is there
  {
    const rr = await rec();
    const w = await E.boot({ nor: u.nor().slice(), welcome: false }); w.run(800);
    const p = S(w).place, want = layers(rr)[p] === null ? 0 : layers(rr)[p] + 1;
    check(S(w).layer === want && layers(rr)[0] === 1, "E7 after a reboot: the saved pairs are there (chosen sound's STATE 27 = its saved partner + 1)", { place: p, layer: S(w).layer, want });
    w.knob("PRESETS", -p); const hb = hear(w);
    check(S(w).layer === 2 && hb.v === 2, "E7 after a reboot: sound 1 plays with its saved LAYER 2 (voices 2)", { layer: S(w).layer, v: hb.v });
    shot(w, "e7-reboot-stage");
  }
  // NOT saved, then a reboot: the LAYER is gone (nothing written)
  {
    const w = await E.boot();
    page4(w); w.knob("K2", 1); w.run(2500); const before = S(w).layer;
    const x = await E.boot({ nor: w.nor().slice(), welcome: false }); x.run(800);
    check(before === 2 && S(x).layer === 0 && hear(x).v === 1, "design E21/UX: an unsaved LAYER is not in flash: after a reboot sound 1 has no LAYER (voices 1)", { before, after: S(x).layer });
  }
  // loading another song drops the unsaved LAYER
  {
    const w = await E.boot(); await twoSongs(w); const { rec: rw } = await api(w);
    goPos(w, 0); const q0 = await rw(), q1 = await rw(1);
    page4(w); w.knob("K2", 1); stage(w); w.run(3000);
    const m0 = unsaved(w), l0 = S(w).layer;
    shot(w, "e7-layer-unsaved-before-song-plus");
    w.midi(0xB0, 21, 127, 60); w.midi(0xB0, 21, 0, 250);
    const bar1 = msgBar(w), sA = S(w); shot(w, "e7-layer-song-plus-1");
    w.run(800);
    check(sA.song === 0 && sA.layer === 2 && bar1, "design E21/UX: with an unsaved LAYER, SONG+ (pedal CC 21) first warns \"NOT SAVED: AGAIN TO GO\" and stays on song 1", { song: sA.song, layer: sA.layer, bar1 });
    cc(w, 21); w.run(800);
    const s1 = S(w); shot(w, "e7-layer-song-plus-2");
    note(`unsaved LAYER (STATE 27 ${l0}, mark ${m0}), SONG+ twice: STATE song ${s1.song}, SHOW ${s1.show}, level ${s1.level}, page ${s1.page}`);
    check(m0 && l0 === 2 && s1.song === 1 && s1.layer === 0, "design E21/UX: SONG+ again loads song 2 (its own sound, no LAYER)", { m0, l0, song: s1.song, layer: s1.layer });
    goPos(w, 0); w.run(3000);
    const s0 = S(w), z0 = await rw(), z1 = await rw(1);
    check(s0.song === 0 && s0.layer === 0 && hear(w).v === 1, "design E21/UX: back on song 1: the unsaved LAYER was dropped (STATE 27 = 0, a key = 1 voice)", { song: s0.song, layer: s0.layer });
    check(z0.equals(q0) && z1.equals(q1), "design E21/UX: nothing written to either song (BK_GET song 1 and 2 as before)", diff(q0, z0).concat(diff(q1, z1)).join(" "));
    w.run(3000);
    check(!unsaved(w), "design E21/UX: song 1 reloaded: no unsaved mark");
  }
  return u;
}

async function e9() {
  note("---- E9 / E18 / E19: a place whose USER sound was erased");
  const u = await E.boot(); const { A, rec } = await api(u);
  // U01 made on the unit (BROWSE > USER > + NEW SOUND, SAVE) and PUT ON the empty place 16
  u.knob("PRESETS", 2);
  u.hold("EDIT", 1200); u.knob("K2", 2); u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", 5); u.tap("HOME"); u.tap("SAVE"); u.run(1500);
  u.knob("K1", 1); u.tap("SAVE"); u.tap("SAVE"); u.run(1000);
  stage(u);
  saveHeld(u);
  const rUser = Buffer.from(await rec()), P16 = 24 + 15 * 7;
  check(C.v5(rUser).pl[15].kind === 1 && C.v5(rUser).pl[15].user === 1 && S(u).nsounds === 16 && S(u).place === 15, "E9 setup: U01 made on the unit, PUT ON place 16, song saved (BK_GET place 16 = USER slot 1; 16 sounds)", { p16: C.v5(rUser).pl[15], n: S(u).nsounds });
  note(`place 16 bytes with U01: ${[...rUser.slice(P16, P16 + 7)].join(" ")}`);
  const hu = hear(u);
  shot(u, "e9-stage-user");
  const nameUser = textW(u, [28, 136, 180, 152], (R, G, B) => R + G + B < 200);
  // erase U01 (BROWSE > USER > U01, KNOB 4 ERASE, SAVE twice: "IN 1 SONG: SAVE AGAIN")
  const o52 = Buffer.from((await A.objects()).m.get(52));
  u.hold("EDIT", 1200); u.knob("K2", 2); u.knob("K1", 1); u.knob("K4", 5); u.tap("SAVE"); shot(u, "e9-erase-ask"); u.tap("SAVE"); u.run(1000);
  shot(u, "e9-erased");
  const o52b = Buffer.from((await A.objects()).m.get(52));
  check(!o52.equals(o52b), "E9 ERASE U01: the USER object changed (BK_GET 52)", diff(o52, o52b).length + " bytes");
  stage(u); u.run(3000);
  shot(u, "e9-stage-empty");
  const s = S(u);
  check(s.nsounds === 16 && s.place === 15, "E9 after the erase: the place stays in the list and the count (STATE 22 = 16, chosen place 16)", s);
  const nameEmpty = textW(u, [28, 136, 180, 152], (R, G, B) => R + G + B < 200);
  note(`STAGE row 16 name width: USER ${nameUser} px, after the erase ${nameEmpty} px ("EMPTY")`);
  check(nameEmpty !== nameUser && nameEmpty > 0, "E9 STAGE row 16 relabelled (v20m-e9-stage-empty.png: \"16 EMPTY\")", { nameUser, nameEmpty });
  const he = hear(u);
  check(he.v > 0 && he.rms > 0.005, "E9 the EMPTY place chosen plays (INIT): voices > 0, audible", { user: hu, empty: he });
  let r = await rec();
  check(r.equals(rUser), "E9 the erase does not touch the song's record (BK_GET bank 41 the same)", diff(rUser, r).join(" "));
  u.run(3000);
  check(!unsaved(u), "QW-V20-E18 erasing the USER sound is no edit: no unsaved mark on STAGE");
  { u.hold("HOME", 3600); u.run(300); const sh = S(u).show === 1; shot(u, "e9-erase-home-held"); if (!sh) u.tap("HOME"); else u.hold("HOME", 3600); u.run(800);
    check(sh, "QW-V20-E18 after the erase, HOME held 3 s goes to SHOW at once (no NOT SAVED)", sh ? "" : "NOT SAVED asked"); }
  // SELECT stops on it (REH), both ways; choosing it is no edit
  u.knob("PRESETS", -1); const a = S(u).place; u.knob("PRESETS", 1); const b = S(u).place; u.knob("PRESETS", 2); const c = S(u).place;
  check(a === 14 && b === 15 && c === 15, "E9 SELECT (printed PRESETS) reaches the EMPTY place and stops on it (last)", { a, b, c });
  u.run(2500);
  check(!unsaved(u), "QW-V20-E18 choosing the EMPTY place (away and back with SELECT) is no edit: no unsaved mark");
  // the SOUNDS page (level 3) names it as STAGE does
  u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE"); u.run(300);
  shot(u, "e9-sounds-page");
  const wRow = textW(u, [50, 179, 160, 194], (R, G, B) => R + G + B < 200), w15 = textW(u, [50, 162, 160, 177], (R, G, B) => R + G + B > 450);
  const white = (R, G, B) => R > 200 && G > 200 && B > 150, wFoot = textW(u, [20, 224, 140, 238], white);
  note(`SOUNDS page: row 16 name width ${wRow} px (row 15 "8BIT ARP", 8 letters: ${w15} px); footer name ${wFoot} px`);
  check(Math.round(wRow / (w15 / 8)) === 5, "QW-V20-E19 SOUNDS page names the erased place as STAGE does (\"EMPTY\", 5 letters)", `${wRow} px = ${Math.round(wRow / (w15 / 8))} letters; v20m-e9-sounds-page.png`);
  check(Math.round(wFoot / (w15 / 8)) === 5, "QW-V20-E19 SOUNDS page footer names the chosen place \"EMPTY\" too (5 letters)", `footer \"16 INIT\": ${wFoot} px = ${Math.round(wFoot / (w15 / 8))} letters while the row says EMPTY; v20m-e9-sounds-page.png`);
  song(u); u.run(300); shot(u, "e9-song-p1-footer");
  const wSong = textW(u, [20, 224, 140, 238], white);
  u.tap("EDIT"); u.run(300); shot(u, "e9-edit-footer"); const wEdit = textW(u, [20, 224, 140, 238], white); u.tap("HOME");
  note(`footer name with the EMPTY place chosen: SONG page 1 ${wSong} px, EDIT ${wEdit} px (letters of ${(w15 / 8).toFixed(1)} px)`);
  check(Math.round(wSong / (w15 / 8)) === 5 && Math.round(wEdit / (w15 / 8)) === 5, "QW-V20-E19 the other pages' footer names it \"EMPTY\" too (SONG page 1, EDIT)", `SONG ${Math.round(wSong / (w15 / 8))} letters, EDIT ${Math.round(wEdit / (w15 / 8))} letters; v20m-e9-song-p1-footer.png, v20m-e9-edit-footer.png`);
  stage(u);
  // a reboot before any save: still EMPTY and counted; SHOW stops on it; choosing it is no edit
  {
    const w = await E.boot({ nor: u.nor().slice(), welcome: false }); w.run(800);
    check(S(w).nsounds === 16 && S(w).place === 15, "E9 reboot: 16 sounds, the EMPTY place chosen", S(w));
    shot(w, "e9-reboot-stage");
    w.knob("PRESETS", -3); w.knob("PRESETS", 3); w.run(2500);
    check(!unsaved(w), "QW-V20-E18 after a reboot, choosing the EMPTY place: no unsaved mark");
    w.hold("HOME", 3600); w.run(500);
    w.knob("PRESETS", -1); const x = S(w).place; w.knob("PRESETS", 1); const y = S(w).place; w.knob("PRESETS", 1); const z = S(w).place;
    check(S(w).show === 1 && x === 14 && y === 15 && z === 15, "E9 SHOW: SELECT stops on the EMPTY place", { x, y, z });
    const hs = hear(w);
    check(hs.v > 0 && hs.rms > 0.005, "E9 SHOW: the EMPTY place plays (voices, RMS)", hs);
    shot(w, "e9-show-empty");
  }
  // SAVE now: the record keeps the USER reference (byte for byte)
  saveHeld(u);
  r = await rec();
  const p = C.v5(r).pl[15];
  shot(u, "e9-stage-after-save");
  note("place 16 after SAVE: " + JSON.stringify(p) + " bytes " + [...r.slice(P16, P16 + 7)].join(" "));
  check(p.kind === 1 && p.user === 1 && r.slice(P16, P16 + 3).equals(rUser.slice(P16, P16 + 3)), "QW-V20-E9 SAVE after the erase keeps place 16's USER reference (f, ref lo, ref hi bytes as before)", `place 16: ${JSON.stringify(p)}`);
  check(r.equals(rUser), "QW-V20-E9 SAVE after the erase: the whole record byte for byte as before the erase", diff(rUser, r).join(" "));
  u.run(2500);
  const nameAfter = textW(u, [28, 136, 180, 152], (R, G, B) => R + G + B < 200);
  check(nameAfter === nameEmpty, "QW-V20-E9 STAGE still names it EMPTY after SAVE", { nameAfter, nameEmpty });
  // the same erase, then another sound chosen and back before SAVE: the same bytes
  {
    const w = await E.boot(); const { rec: rw } = await api(w);
    w.knob("PRESETS", 2);
    w.hold("EDIT", 1200); w.knob("K2", 2); w.tap("SAVE"); w.tap("SAVE"); w.knob("K1", 5); w.tap("HOME"); w.tap("SAVE"); w.run(1500);
    w.knob("K1", 1); w.tap("SAVE"); w.tap("SAVE"); w.run(1000); stage(w); saveHeld(w);
    const wUser = await rw();
    w.hold("EDIT", 1200); w.knob("K2", 2); w.knob("K1", 1); w.knob("K4", 5); w.tap("SAVE"); w.tap("SAVE"); w.run(1000); stage(w);
    w.knob("PRESETS", -3); w.knob("PRESETS", 3);
    saveHeld(w);
    const q = await rw();
    shot(w, "e9-stage-after-save-2");
    check(q.equals(wUser), "QW-V20-E9 erase, other sound and back, SAVE: the record byte for byte as before (USER ref kept)", diff(wUser, q).join(" "));
  }
}

async function glo4() {
  note("---- GLO 4/11 MIDI CHANNELS: LAST IN, E20 drums channel");
  const u = await E.boot();
  u.tap("GLO"); u.knob("PRESETS", 3);
  check(S(u).page !== 127 && S(u).level === 0, "GLO 4/11 MIDI CHANNELS open", lm(u));
  shot(u, "glo4-last-in-none");
  const line = [0, 170, 240, 186], txt = [0, 156, 240, 170];   // (LAST IN line; the "CH 10 DRUMS, OTHERS IGNORED" line)
  const h = [u.hash(line)];
  const probe = (st, d1, name) => { u.ex.web_midi(st, d1, 100); u.run(40); const v = voices(u), r = E.rms(u, 120); if ((st & 0xF0) === 0x90) u.ex.web_midi(0x80 | (st & 15), d1, 0); u.run(1500); h.push(u.hash(line)); if (name) shot(u, "glo4-last-in-" + name); return { v, rms: +r.toFixed(4) }; };
  const ch5 = probe(0x94, 60, "n60-ch5"), ch1 = probe(0x90, 62, "n62-ch1"), ch10 = probe(0x99, 36, "n36-ch10");
  u.midi(0xB1, 7, 64, 300); h.push(u.hash(line)); shot(u, "glo4-last-in-cc7-ch2");
  const song0 = S(u).song; u.midi(0xC2, 5, 0, 600); h.push(u.hash(line)); shot(u, "glo4-last-in-pc-ch3");
  note("heard: ch5 " + JSON.stringify(ch5) + " ch1 " + JSON.stringify(ch1) + " ch10 " + JSON.stringify(ch10));
  check(new Set(h).size === h.length, "GLO 4: LAST IN changes with every message (--, N60/5, N62/1, N36/10, C7/2, PC6/3)", h.length);
  check(ch5.v === 0 && ch5.rms < 0.002, "GLO 4: N60 on ch 5 (\"> IGNORED\") is not heard", ch5);
  check(ch1.v === 1 && ch1.rms > 0.005, "GLO 4: N62 on ch 1 (\"> KEYS\") plays the chosen sound", ch1);
  check(S(u).song === song0, "GLO 4: PC on ch 3 (\"> IGNORED\") changes no song");
  check(ch10.rms > 0.02 && ch10.v === 0, "design E20: N36 on ch 10 plays the drums (GLO 6 DR = 10), as LAST IN \"> DRUMS\" says", ch10);
  const s20 = strings(process.env.EMU_WASM);
  check(s20.includes(" DRUMS, OTHERS IGNORED"), "QW-V20-E20 the firmware holds the new text \"CH <n> DRUMS, OTHERS IGNORED\"");
  const tDR10 = u.hash(txt);
  // the number follows GLO 6's DR: DR 13 -> "CH 13 DRUMS", ch 13 = drums, ch 10 ignored; DR OFF -> "ALL OTHER CHANNELS: IGNORED"
  const toDR = (n) => { u.knob("PRESETS", 2); for (let i = 0; i < 20; i++) u.knob("K4", -1, 80); if (n) u.knob("K4", n, 120); u.run(3000); shot(u, `glo6-dr-${n ? "x" + n : "off"}`); u.knob("PRESETS", -2); u.run(3000); };
  toDR(10);                                                       // (OFF, then 10 steps: 4..13: P1-P3's channels skipped)
  const tDR13 = u.hash(txt); shot(u, "glo4-dr13");
  const d10 = probe(0x99, 36), d13 = probe(0x9C, 36, "n36-ch13-dr13");
  note(`DR 13: ch10 ${JSON.stringify(d10)}, ch13 ${JSON.stringify(d13)}`);
  check(tDR13 !== tDR10 && d13.rms > 0.02 && d10.rms < 0.002, "QW-V20-E20 DR = 13 (GLO 6): GLO 4 reads \"CH 13 DRUMS, OTHERS IGNORED\" (v20m-glo4-dr13.png), ch 13 plays the drums, ch 10 is ignored", { textChanged: tDR13 !== tDR10, d10, d13 });
  toDR(0);
  const tOFF = u.hash(txt); shot(u, "glo4-dr-off");
  const o10 = probe(0x99, 36), o13 = probe(0x9C, 36);
  check(tOFF !== tDR10 && tOFF !== tDR13 && o10.rms < 0.002 && o13.rms < 0.002, "QW-V20-E20 DR OFF: GLO 4 reads \"ALL OTHER CHANNELS: IGNORED\" (v20m-glo4-dr-off.png), the drums answer no channel", { o10, o13 });
  // back to DR 10 (OFF + 7 steps: 4..10)
  u.knob("PRESETS", 2); u.knob("K4", 7, 120); u.run(2500); u.knob("PRESETS", -2); u.run(2500);
  check(u.hash(txt) === tDR10, "GLO 4: DR back to 10: the default text again");
  // PLAY (keys) channel = the drums channel: the text vs what is heard
  u.knob("K1", 9, 200); u.run(3000);
  const tPlay10 = u.hash(txt); shot(u, "glo4-play10-dr10");
  const k10 = probe(0x99, 36, "play10-n36-ch10");
  u.knob("PRESETS", 2); u.run(500); shot(u, "glo6-play10"); u.knob("PRESETS", -2); u.run(2500);
  note(`PLAY = 10, DR = 10: N36 on ch 10 ${JSON.stringify(k10)} (voices > 0: the keys' sound; drums: voices 0)`);
  check(!(tPlay10 === tDR10 && k10.v > 0), "QW-V20-E24 GLO 4 with PLAY = DR = 10: the text tells what ch 10 does (drums, or the keys)", `the page still says "CH 10 DRUMS, OTHERS IGNORED" (same pixels as with PLAY 1) but ch 10 plays the chosen sound (voices ${k10.v}, RMS ${k10.rms}); GLO 6 says "DR = PLAY CH: NO OWN INPUT"; v20m-glo4-play10-dr10.png, v20m-glo6-play10.png`);
  u.knob("K1", -9, 200); u.run(2000);
  // MULTI ON: P2 / P3 channels say PLAYER
  u.knob("K4", 1); u.run(500); shot(u, "glo4-multi-on");
  const m2 = probe(0x91, 60, "multi-n60-ch2"), m4 = probe(0x93, 60, "multi-n60-ch4");
  note("MULTI ON: ch2 " + JSON.stringify(m2) + " ch4 " + JSON.stringify(m4) + " (player 2 holds nothing: silent; LAST IN \"> PLAYER\")");
  check(m4.v === 0, "GLO 4 MULTI ON: ch 4 (\"> IGNORED\") not heard", m4);
  u.knob("K4", -1); u.tap("HOME"); u.run(2500);
}

async function extras() {
  note("---- E22 (SOUNDS page cursor) and E23 (LATCH in SHOW): design checks");
  {
    const u = await E.boot(); const { rec } = await api(u); const r0 = await rec();
    u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE"); u.run(3000);
    const m0 = unsaved(u); u.knob("K1", 3); u.run(300); const onPage = S(u).place;
    const t = markLine(u, 25);
    shot(u, "e22-sounds-cursor");
    check(!m0 && !t.includes("1") && onPage === 0, "QW-V20-E22 (design) SOUNDS: KNOB 1 browsing to row 4 is no edit (no unsaved mark) and chooses nothing (STATE 21 = 0)", { m0, t, onPage });
    const hc = hear(u); u.keyDown(12); u.run(100); const k = S(u).place; u.keyUp(12); u.run(600);
    check(hc.v === 1 && k === 0, "E22 while browsing, the keys still play sound 1 (the chosen one)", { hc, k });
    u.knob("K3", -3); u.run(150);
    const bar = msgBar(u); shot(u, "e22-level-on-browsed");
    u.run(2500); const r1 = await rec();
    check(bar && r1.equals(r0) && S(u).place === 0, "QW-V20-E22 (design) LEVEL on a row not heard: the message \"HOME CHOOSES IT FIRST\" (white bar, v20m-e22-level-on-browsed.png); nothing changes", { bar, d: diff(r0, r1).join(" ") });
    check(strings(process.env.EMU_WASM).includes("HOME CHOOSES IT FIRST"), "E22 the firmware holds \"HOME CHOOSES IT FIRST\"");
    u.tap("HOME"); const after = S(u).place; u.run(3000); const m3 = unsaved(u);
    shot(u, "e22-home");
    check(after === 3 && !m3, "design E22: HOME makes the browsed row the chosen sound (STATE 21 = 3), no unsaved mark", { after, m3 });
  }
  {
    const u = await E.boot();
    const lat = () => u.count([60, 222, 96, 238], (R, G, B) => R > 200 && G > 140 && B < 110);
    u.hold("HOME", 3600); u.run(500);
    cc(u, 28); u.keyDown(7); u.run(300); u.keyUp(7); u.run(500);
    const l1 = lat(); u.knob("PRESETS", 1);
    u.keyDown(9); u.run(300); u.keyUp(9); u.run(900);
    const s = S(u), v = voices(u), l2 = lat();
    shot(u, "show-latch-sound2");
    note(`SHOW, LATCH on sound 1 then sound 2 chosen: LAT box ${l1} -> ${l2} px lit, STATE latch ${s.latch}, voices after sound 2's note ${v}, ring ${s.ringPlaces}`);
    check(l1 > 40 && s.ringPlaces.join() === "0" && v === 1, "design E2 in SHOW: sound 1 latched and ringing, sound 2's note not latched");
    check(l2 > 40 && s.latch === 1, "design E23 (QF-43): LATCH stays with its player: the LAT box stays lit, STATE latch 1, while sound 2 is chosen", { l2, latch: s.latch });
    cc(u, 28); u.run(500);
    check(voices(u) === 0 && S(u).ringPlaces.length === 0, "design E23: LATCH pressed again lets go sound 1 (voices 0, nothing ringing)", { v: voices(u) });
    u.hold("HOME", 3600); u.run(500);
  }
}

// ---------------------------------------------------------------------------------------------------- MIX (SONG 5/5)
async function mix() {
  note("---- MIX: SONG's 5th page (level / pan per place, the drums, SWING)");
  const u = await E.boot(); const { rec } = await api(u);
  const r0 = await rec();
  // reached with the page knob (role SELECT, printed PRESETS) as the 5th SONG page, the knob stops on it
  song(u); const pg = [S(u).page]; for (let i = 0; i < 5; i++) { u.knob("PRESETS", 1); pg.push(S(u).page); }
  note("SONG pages by the page knob (STATE page): " + pg.join(","));
  check(new Set(pg).size === 5 && pg[4] === 50 && pg[5] === 50, "MIX: the SONG level has 5 pages, MIX is the last (STATE page 50), the knob stops on it", pg);
  u.run(3000); shot(u, "mix-1");
  u.knob("PRESETS", -1); const back = S(u).page; u.knob("PRESETS", 1);
  check(back === 38, "MIX: the page knob back -1 = LAYER (page 4)", back);
  // what the page says about itself (pages 1-4 vs MIX): the n/N counter, the level indicator, STATE level
  const sv = S(u), mic = u.micLevel();
  note(`MIX: STATE level ${sv.level} page ${sv.page}, pick indicator (mic) ${mic}; SONG pages 1-4: STATE level 2, mic 2`);
  check(sv.level === 2 && mic === 2, "QW-V20-E26 MIX is a SONG page: STATE level 2 and the pick indicator (mic) at 2 as on SONG pages 1-4", `STATE level ${sv.level} (= STAGE/GLO), page ${sv.page}; no status bar, no mic (v20m-mix-1.png)`);
  {
    const p = await E.boot({ wasm: WASM_PREV });
    const foot = [120, 222, 240, 240], hs = [];
    for (let i = 0; i < 4; i++) { const w = await E.boot(); song(w, i); w.run(300); song(p, i); p.run(300); hs.push(w.hash(foot) === p.hash(foot)); if (i === 0) shot(w, "mix-song-p1-footer"); }
    note("SONG pages 1-4 footer counter: the same pixels as 4a96c59 (\"SONG 1/4\" .. \"LAYER 4/4\"): " + hs.join(","));
    check(!hs.includes(true), "QW-V20-E25 SONG pages 1-4 count 5 pages (\"SONG 1/5\" ...) as MIX says \"MIX 5/5\"", `pages 1-4 still say n/4 (same pixels as the 4-page build 4a96c59): ${hs.join(",")}; v20m-mix-song-p1-footer.png vs v20m-mix-1.png`);
  }
  // KNOB 1 = SOUND: chooses the sound (STATE 21) and the row; past the last: the DRUMS row; no edit
  const walk = []; for (let i = 0; i < 18; i++) { u.knob("K1", 1); walk.push(S(u).place); }
  u.run(150); const lastMsg = msgBar(u); shot(u, "mix-drums-row");
  check(walk[13] === 14 && walk[17] === 14 && lastMsg, "MIX KNOB 1 walks the 15 sounds (STATE 21 0..14) then the DRUMS row (\"THE DRUMS: LAST\")", walk.join(","));
  for (let i = 0; i < 20; i++) u.knob("K1", -1, 30);
  u.run(2500);
  check(S(u).place === 0 && !unsaved(u) && (await rec()).equals(r0), "MIX KNOB 1 is no edit (no unsaved mark, nothing written)");
  // each place: KNOB 2 (LEVEL) and KNOB 4 (PAN) change exactly that place; nothing written before SAVE; SAVE writes those bytes only
  const lvO = (k) => 24 + k * 7 + 3;
  let prev = r0; const rowsBad = [];
  for (const k of [0, 1, 6, 13, 14]) {
    mixPage(u); u.knob("K1", 20, 30); u.knob("K1", -20, 30); u.knob("K1", k, 60);
    const ch = S(u).place;
    u.knob("K2", -(3 + k % 4)); u.knob("K4", 2 + k % 3);
    u.run(2500); const pre = await rec();
    if (k === 1) shot(u, "mix-place2-changed");
    saveHeld(u);
    const r = await rec(), d = diff(prev, r);
    const pl = C.v5(r).pl[k], pp = C.v5(prev).pl[k];
    const ownL = pp.level === 255 ? null : pp.level;
    const ok = ch === k && pre.equals(prev) && offs(d).every((o) => o === lvO(k) || o === lvO(k) + 1) && pl.pan === (pp.pan === -128 ? 0 : pp.pan) + 2 + k % 3 && pl.level < (ownL ?? 127) && S(u).page === 50;
    if (!ok) rowsBad.push({ k, ch, pre: pre.equals(prev), d: d.join(" "), pl: [pl.level, pl.pan], page: S(u).page });
    note(`MIX place ${k + 1}: KNOB 2 -${3 + k % 4}, KNOB 4 +${2 + k % 3}, SAVE held: ${d.join(" ")} (level ${pl.level}, pan ${pl.pan})`);
    prev = r;
  }
  check(!rowsBad.length, "MIX places 1, 2, 7, 14, 15: LEVEL / PAN change exactly that place's level / pan bytes (BK_GET), nothing before SAVE, SAVE held writes them and stays on MIX", rowsBad);
  // several places in one go (the point of a mix page): rows 1, 2, 3 then one SAVE
  {
    const w = await E.boot(); const { rec: rw } = await api(w); const q0 = await rw();
    mixPage(w); w.knob("K4", 5); shot(w, "mix-e30-row1-r5"); w.knob("K1", 1); shot(w, "mix-e30-row2"); w.knob("K4", 3); w.knob("K1", 1); w.knob("K2", -6); w.knob("K1", -2); shot(w, "mix-e30-back-row1");
    w.run(2500); const m = unsaved(w);
    saveHeld(w); const q = await rw(), pl = C.v5(q).pl;
    note(`MIX row 1 pan +5, row 2 pan +3, row 3 level -6, back on row 1, SAVE: ${diff(q0, q).join(" ") || "nothing written"}`);
    check(pl[0].pan === 5 && pl[1].pan === 3 && pl[2].level !== 255, "QW-V20-E30 MIX: changes on several rows are all kept until SAVE (row 1 pan R5, row 2 pan R3, row 3 level)", `only the last chosen row's change survives: moving KNOB 1 to another row puts the previous row back (R5 -> C on screen, v20m-mix-e30-row2.png); written: ${diff(q0, q).join(" ") || "nothing"}`);
    // the same outside MIX: SOUNDS LEVEL on the chosen sound, then SELECT on STAGE to another sound and back
    const x = await E.boot(); const { rec: rx } = await api(x); const x0 = await rx();
    x.tap("SAVE"); x.tap("SAVE"); x.tap("SAVE"); x.knob("K3", -4); x.run(2500); stage(x); x.run(3000); const mk1 = unsaved(x);
    x.knob("PRESETS", 1); x.run(3000); const mk2 = unsaved(x); x.knob("PRESETS", -1);
    x.hold("HOME", 3600); x.run(300); const asks = S(x).show === 0; if (asks) x.tap("HOME"); else x.hold("HOME", 3600); x.run(500);
    saveHeld(x); const x1 = await rx();
    note(`SOUNDS LEVEL -4 on sound 1: mark ${mk1}; SELECT to sound 2: mark ${mk2}; HOME held asks NOT SAVED: ${asks}; SAVE: ${diff(x0, x1).join(" ") || "nothing written"} (4a96c59 the same)`);
    check(C.v5(x1).pl[0].level !== 255 || (mk2 && asks), "QW-V20-E30 SOUNDS LEVEL on sound 1, SELECT to sound 2 and back, SAVE: the level is kept (or at least still marked unsaved)", `lost without a word: the red mark goes when another sound is chosen, HOME held goes to SHOW, SAVE writes nothing`);
  }
  // the drums row: dp's P_LEVEL (210) and P_PAN (210 + 39)
  mixPage(u); u.knob("K1", 16); u.knob("K2", 2); u.knob("K4", -2); saveHeld(u);
  { const r = await rec(), d = diff(prev, r); check(offs(d).every((o) => o === 210 || o === 249) && d.length === 2 && C.v5(r).dp[39] === -2, "MIX DRUMS row: LEVEL / PAN change the song's drums level / pan only (dp P_LEVEL, P_PAN)", d.join(" ")); prev = r; }
  shot(u, "mix-drums-changed");
  // SWING (KNOB 3): the song's swing (bytes 10-11), as SONG page 1 shows it
  mixPage(u); u.knob("K3", 2); saveHeld(u);
  { const r = await rec(), d = diff(prev, r); song(u); u.run(300); shot(u, "mix-swing-song-p1");
    check(offs(d).every((o) => o === 10 || o === 11) && C.v5(r).swing === 2, "MIX SWING (KNOB 3): the song's swing (bytes 10-11) only", d.join(" ")); prev = r; }
  // heard at once: level down / pan left on the chosen sound
  {
    const w = await E.boot();
    const h0 = hear(w);
    mixPage(w); w.knob("K2", -40, 30); const h1 = hear(w); w.knob("K2", 40, 30);
    w.knob("K4", -200, 10); const hL = hear(w); w.knob("K4", 300, 10); const hR = hear(w);
    shot(w, "mix-pan-r63");
    note(`MIX audio: own ${JSON.stringify(h0)}, level -40 ${JSON.stringify(h1)}, pan L64 ${JSON.stringify(hL)}, pan R63 ${JSON.stringify(hR)}`);
    check(h1.rms < h0.rms * 0.8 && hL.L > hL.R * 2 && hR.R > hR.L * 2, "MIX: LEVEL and PAN heard at once (quieter; left / right)", { h0, h1, hL, hR });
    // the limits: L64 / R63 and level 0 / 127 in the record
    w.knob("K4", -200, 10); w.knob("K2", -200, 10); saveHeld(w);
    const { rec: rw } = await api(w); let q = C.v5(await rw()).pl[0];
    shot(w, "mix-min");
    w.knob("K4", 300, 10); w.knob("K2", 300, 10); saveHeld(w); const q2 = C.v5(await rw()).pl[0];
    shot(w, "mix-max");
    check(q.level === 0 && q.pan === -64 && q2.level === 127 && q2.pan === 63, "MIX limits: level 0..127, pan L64..R63 (contract §6)", { min: [q.level, q.pan], max: [q2.level, q2.pan] });
  }
  // unsaved: the mark on the way out, NOT SAVED at SHOW, HOME / SAVE as other SONG pages; MIX itself shows no mark
  {
    const w = await E.boot();
    mixPage(w); w.run(3000);
    const hdr0 = w.hash([0, 0, 240, 40]);
    w.knob("K2", -5); const t = markLine(w, 30);
    const red = w.red([0, 0, 240, 240]), hdr1 = w.hash([0, 0, 240, 40]);
    shot(w, "mix-unsaved");
    note(`MIX after LEVEL -5: red pixels on the whole screen ${red}, the header ${hdr0 === hdr1 ? "unchanged" : "changed"} (mark line ${t})`);
    check(red > 4 || hdr0 !== hdr1, "QW-V20-E27 MIX shows that the song has unsaved changes (the red mark of the other pages)", `no red mark and no other sign on MIX after a change (v20m-mix-unsaved.png)`);
    w.tap("SAVE"); const sv1 = lm(w); w.run(1500); const mSounds = unsaved(w); w.tap("HOME"); const h1 = lm(w); w.tap("HOME"); const h2 = lm(w);
    stage(w); w.run(3000); const mStage = unsaved(w);
    note(`MIX: SAVE -> ${JSON.stringify(sv1)} (mark ${mSounds}), HOME -> ${JSON.stringify(h1)}, HOME -> ${JSON.stringify(h2)}; STAGE mark ${mStage}`);
    check(JSON.stringify([sv1, h1, h2]) === JSON.stringify([[3, 4, 40], [2, 2, 32], [1, 1, 30]]), "MIX: SAVE goes to SOUNDS, HOME back to SONG 1, HOME to level 1 (as from SONG pages 1-4)", [sv1, h1, h2]);
    check(mSounds && mStage, "MIX change: the unsaved mark on SOUNDS and on STAGE", { mSounds, mStage });
    w.hold("HOME", 3600); w.run(300); const asks = S(w).show === 0; shot(w, "mix-notsaved"); w.tap("HOME"); w.run(500);
    check(asks, "MIX change unsaved: HOME held asks NOT SAVED");
    mixPage(w); w.knob("K2", 5); const t2 = markLine(w, 30); stage(w); w.run(3000);
    check(!unsaved(w), "MIX: LEVEL -5 then +5 (back to the saved value): no unsaved mark", t2);
    // HOME held on MIX itself (rehearsal): the same as elsewhere
  }
  // SHOW: SAVE does not open the SONG level: MIX not reachable; knobs on SHOW's STAGE change no level / pan
  {
    const w = await E.boot(); const { rec: rw } = await api(w); const q0 = await rw();
    w.hold("HOME", 3600); w.run(500);
    w.tap("SAVE"); w.tap("SAVE"); w.knob("PRESETS", 4); const s = S(w);
    w.knob("K2", -3); w.knob("K4", 2); w.run(2000);
    shot(w, "mix-show");
    const q1 = await rw();
    check(s.show === 1 && s.page !== 50 && q1.equals(q0), "MIX in SHOW: not reachable (SAVE keeps STAGE), KNOB 2 / 4 write nothing", { page: s.page, level: s.level, d: diff(q0, q1).join(" ") });
    w.hold("HOME", 3600); w.run(500);
  }
  // loading another song drops the unsaved MIX change
  {
    const w = await E.boot(); await twoSongs(w); const { rec: rw } = await api(w);
    goPos(w, 0); const q0 = await rw(), q1 = await rw(1);
    mixPage(w); w.knob("K2", -10); w.knob("K4", 3); stage(w); w.run(3000); const m = unsaved(w);
    w.midi(0xB0, 21, 127, 60); w.midi(0xB0, 21, 0, 250); const bar1 = msgBar(w), s0 = S(w).song; shot(w, "mix-song-plus-1"); w.run(800);
    cc(w, 21); w.run(800); const s1 = S(w).song; goPos(w, 0); w.run(3000);
    check(bar1 && s0 === 0, "MIX unsaved change: SONG+ first warns \"NOT SAVED: AGAIN TO GO\" (song 1 stays)", { bar1, s0 });
    mixPage(w); w.run(300); shot(w, "mix-after-song-change");
    const z0 = await rw(), z1 = await rw(1);
    w.hold("SAVE", 1300); w.run(1500); const z2 = await rw();
    check(m && s1 === 1 && z0.equals(q0) && z1.equals(q1), "MIX unsaved change, SONG+ and back: nothing written to either song", { m, s1, d: diff(q0, z0).join(" ") });
    check(z2.equals(q0), "MIX: the change was dropped with the song change (SAVE afterwards writes the old values)", diff(q0, z2).join(" "));
  }
  // the same level on MIX and on the SOUNDS page (LEVEL in dB) and on the editor (below)
  {
    const w = await E.boot();
    mixPage(w); w.knob("K1", 2); w.knob("K2", -5); w.run(300); shot(w, "mix-place3-level");
    w.tap("SAVE"); w.run(300); shot(w, "mix-sounds-place3-level");
    note("level of place 3 after MIX LEVEL -5: MIX shows it 0..100 (v20m-mix-place3-level.png), SOUNDS in dB (v20m-mix-sounds-place3-level.png)");
    stage(w);
  }
  return u;
}

async function editor() {
  if (process.env.QA_NO_BROWSER) { note("editor part skipped (QA_NO_BROWSER)"); return; }
  note("---- E7 and MIX in the editor 2.0 (Read through the bridge, emulator " + (process.env.QA_EMU || "/emu-v5d/") + ")");
  const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
  const V = require("./qa-v20-views-lib.cjs");
  const P = await import((process.env.ED_JS || "/home/user/wt20/web/editor/js") + "/proto.js");
  const b = await L.launch();
  try {
    const { p, ctx, errs } = await L.editor(b, "/editor/", { wait: 800 });
    const { emu, eerrs } = await L.withEmu(p, ctx, { emuPath: process.env.QA_EMU || "/emu-v5d/", wait: 7000 });
    await L.emuTap(emu, "SAVE");                                    // (the welcome)
    let nid = 0;
    const sx = (bytes) => emu.evaluate(([bytes, id]) => new Promise((res) => {
      const on = (ev) => { const m = ev.data; if (m && m.lnp === "sysex-reply" && m.id === id) { removeEventListener("message", on); res(m.bytes); } };
      addEventListener("message", on); postMessage({ lnp: "sysex", id, bytes }, location.origin); setTimeout(() => res(null), 4000);
    }), [Array.from(bytes), "qa" + (++nid)]);
    const rq = async ([cmd, args]) => { const out = await sx(P.frame(cmd, args)); for (const f of P.splitFrames(Uint8Array.from(out || []))) { const x = P.unframe(f); if (x && x.cmd === cmd) return x.a; } throw new Error("no answer " + cmd); };
    const info = await P.readInfo(rq);
    check(info.lnp === 2 && info.songVer === 5, "editor bridge: the emulator answers INFO lnp 2, songVer 5", { lnp: info.lnp, songVer: info.songVer });
    const turn = async (name, n) => { const h = emu.locator(`.hit.knob[aria-label="${name}"]`); const bb = await h.boundingBox(); await emu.mouse.move(bb.x + bb.width / 2, bb.y + bb.height / 2); for (let i = 0; i < Math.abs(n); i++) { await emu.mouse.wheel(0, n > 0 ? -100 : 100); await emu.waitForTimeout(250); } };
    const holdSave = async () => { const x = emu.locator('.hit[aria-label="SAVE"]').first(); await x.click({ modifiers: ["Shift"] }); await emu.waitForTimeout(1400); await x.click({ modifiers: ["Shift"] }); await emu.waitForTimeout(1500); };
    const lcd = async (name) => { const d = await emu.evaluate(() => { const s = document.getElementById("screen"), c = document.createElement("canvas"); c.width = c.height = 480; const x = c.getContext("2d"); x.imageSmoothingEnabled = false; x.drawImage(s, 0, 0, 480, 480); return c.toDataURL("image/png"); }); fs.writeFileSync(`${SH}/${name}`, Buffer.from(d.split(",")[1], "base64")); };
    const bank = async () => C.v5(C.songsOf(Buffer.from(await P.bkRead(rq, (await P.bkList(rq)).find((x) => x.id === 41))))[0]);
    // on the unit's own panel: sound 3 + LAYER 5 (SONG page 4), then MIX: place 3 level -6 pan +4, place 5 pan -3, drums level -4
    await L.emuTap(emu, "SAVE"); await L.emuTap(emu, "SAVE");
    await turn("PRESETS", 3); await turn("KNOB 1", 2); await turn("KNOB 2", 4);
    await emu.waitForTimeout(2500);
    const before = await bank();
    await lcd(`${PFX}-ed-unit-song-p4-3-5.png`);
    check(before.pl[2].layer === null, "E7 on the emulator page: LAYER turned, not saved yet (BK_GET: no layer on sound 3)", before.pl.map((x) => x.layer).slice(0, 6));
    await turn("PRESETS", 1); await emu.waitForTimeout(500);
    await turn("KNOB 2", -6); await turn("KNOB 4", 4); await holdSave();          // (one row per SAVE: QW-V20-E30)
    await turn("KNOB 1", 2); await turn("KNOB 4", -3); await holdSave();
    await turn("KNOB 1", 12); await turn("KNOB 2", -4);
    await lcd(`${PFX}-ed-unit-mix.png`);
    await holdSave();
    const v = await bank();
    const lay = v.pl.map((x) => x.layer);
    check(lay[2] === 4 && lay[4] === 2, "E7 on the emulator page: SONG 4/5 sound 3 + LAYER 5, SAVE held on MIX: BK_GET 3 <-> 5", lay.slice(0, 6));
    note(`MIX on the panel, BK_GET: place 3 level ${v.pl[2].level} pan ${v.pl[2].pan}; place 5 level ${v.pl[4].level} pan ${v.pl[4].pan}; drums level ${v.dp[0]} pan ${v.dp[39]}`);
    check(v.pl[2].pan === 4 && v.pl[4].pan === -3 && v.pl[2].level !== 255 && v.dp[0] < 100, "MIX on the emulator page (panel knobs), SAVE held after each row: place 3 level / pan R4, place 5 pan L3, drums level", { p3: [v.pl[2].level, v.pl[2].pan], p5: [v.pl[4].level, v.pl[4].pan], dr: v.dp[0] });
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
      note("editor table [place, level, pan, layer]: " + JSON.stringify(t.map((x) => [x.place + 1, x.level, x.pan, x.layer])));
      check(row(2).layer === "5" && row(4).layer === "3", "E7 editor 2.0, song view: sound 3's Layer = 5 and sound 5's Layer = 3 (the unit's pair)", { r3: row(2).layer, r5: row(4).layer });
      check(t.filter((x) => x.layer && x.layer !== "0").length === 2 && row(2).layerMark && row(4).layerMark, "E7 editor 2.0: only those two rows layered, both marked \"+ Layer\"", t.filter((x) => x.layer !== "0").map((x) => x.place + 1));
      check(+row(2).level === v.pl[2].level && +row(2).pan === v.pl[2].pan && +row(4).pan === v.pl[4].pan, "MIX -> editor 2.0 song view: place 3 and 5 level / pan as the unit's MIX wrote them", { ed3: [row(2).level, row(2).pan], ed5: [row(4).level, row(4).pan], unit3: [v.pl[2].level, v.pl[2].pan], unit5: [v.pl[4].level, v.pl[4].pan] });
      const others = t.filter((x) => ![2, 4].includes(x.place) && x.place < 15).filter((x) => x.pan !== "0" && x.pan !== "" && x.pan !== "-128");
      check(!others.length, "MIX -> editor 2.0: the other places' pan untouched", others.map((x) => [x.place + 1, x.pan]));
      try { const d = await V.drums(p); note("editor drums: " + JSON.stringify(d)); check(+d.level === v.dp[0] && +d.pan === v.dp[39], "MIX -> editor 2.0: the drums' level / pan as the unit's MIX wrote them", { ed: [d.level, d.pan], unit: [v.dp[0], v.dp[39]] }); } catch (e) { check(false, "MIX -> editor 2.0: drums panel readable", e.message); }
      await V.shot(p, `${PFX}-ed-song-mix-layer.png`);
    }
    check(!errs.length && !eerrs.length, "no page errors (editor, emulator)", errs.concat(eerrs).join(" | "));
  } finally { await b.close(); }
}

// the tempo changed on STAGE (ALGORITHM) is unsaved (red mark, NOT SAVED at SHOW) but SONG+ drops it without the warning
async function tempoSongPlus() {
  const w = await E.boot(); await twoSongs(w); goPos(w, 0); w.run(1500);
  w.knob("ALGORITHM", 3); w.run(1500); const m = unsaved(w);
  w.midi(0xB0, 21, 127, 60); w.midi(0xB0, 21, 0, 250); const bar = msgBar(w), s0 = S(w).song; shot(w, "tempo-song-plus"); w.run(800);
  const s1 = S(w).song; goPos(w, 0); w.run(1500); const bpm = S(w).bpm;
  note(`ALGORITHM +3 (unsaved mark ${m}), SONG+ once: warning ${bar}, song ${s0} -> ${s1}; back on song 1: ${bpm} BPM (1.4.2 does the same with its tempo knob)`);
  check(!m || s0 === 0, "QW-V20-E28 an unsaved tempo (red mark) gets the same \"NOT SAVED: AGAIN TO GO\" on SONG+ as LAYER / level / pan", `no warning: SONG+ loads song 2 at once and the tempo change is lost (back on song 1: ${bpm} BPM)`);
}

// the tempo: REH header "100 BPM"; SHOW (no room in the header): on the key line
async function tempo() {
  note("---- the tempo's place (REH header / SHOW key line)");
  const u = await E.boot(); u.run(500);
  const hdr = [100, 0, 196, 14], key = [120, 14, 240, 26];
  const lit = (r) => u.count(r, (R, G, B) => R + G + B > 300);
  const reh = { hdr: lit(hdr), key: u.hash(key) }; shot(u, "tempo-reh");
  u.knob("ALGORITHM", 1); u.run(300); const reh2 = { hdr: u.hash(hdr), key: u.hash(key) }; u.knob("ALGORITHM", -1); u.run(300);
  const rehH = u.hash(hdr);
  u.hold("HOME", 3600); u.run(800);
  const show = { hdr: u.hash(hdr), key: u.hash(key) }; shot(u, "tempo-show");
  u.knob("ALGORITHM", 20); u.run(300); const show2 = { hdr: u.hash(hdr), key: u.hash(key) }; shot(u, "tempo-show-120");
  u.knob("ALGORITHM", 200, 10); u.run(300); shot(u, "tempo-show-max");
  u.knob("ALGORITHM", -400, 10); u.run(300); shot(u, "tempo-show-min");
  note(`REH header lit ${reh.hdr} px; ALGO +1 REH: header ${reh2.hdr !== rehH ? "changes" : "same"}, key line ${reh2.key !== reh.key ? "changes" : "same"}; SHOW: key line ${show.key !== reh.key ? "differs from REH" : "same as REH"}; ALGO +20 in SHOW: header ${show2.hdr !== show.hdr ? "changes" : "same"}, key line ${show2.key !== show.key ? "changes" : "same"}`);
  check(reh2.hdr !== rehH && reh2.key === reh.key, "tempo REH: ALGORITHM changes the number in the header (\"100 BPM\"), the key line stays", reh2);
  check(show.key !== reh.key && show2.key !== show.key && show2.hdr === show.hdr, "tempo SHOW (\"SHOW\" leaves no room in the header): the tempo is on the key line (\"C MAJ 4/4 100\") and ALGORITHM changes it there only", { show, show2 });
  u.knob("ALGORITHM", 100, 10);
  u.hold("HOME", 3600); u.run(500);
  // a long key line: the song's key / scale / sig at their longest (SONG page 1 K3 KEY, K4 SCALE; page 2 K1 SIG) with a 3-digit tempo
  song(u); u.knob("K3", 1); u.knob("K4", 30, 30); u.knob("PRESETS", 1); u.knob("K1", 30, 30); u.run(2500); stage(u);
  const nameW = () => textW(u, [0, 14, 150, 42], (R, G, B) => R > 200 && G > 180 && B > 120);
  u.knob("ALGORITHM", 200, 10); u.run(300); saveHeld(u); shot(u, "tempo-reh-long-key"); const wR = nameW();
  u.hold("HOME", 3600); u.run(800); shot(u, "tempo-show-long-key"); const wS = nameW();
  check(S(u).show === 1, "tempo: SHOW with the long key line");
  note(`song name "MY ATUN" width: REH ${wR} px, SHOW (tempo on the key line "C# DIMWH 5/8 240") ${wS} px`);
  check(wS >= wR, "QW-V20-E29 SHOW: the tempo on the key line does not cut the song's name (same name as REH)", `REH "MY ATUN" ${wR} px, SHOW "MY ATU" ${wS} px: v20m-tempo-reh-long-key.png vs v20m-tempo-show-long-key.png`);
  note("long key line (C#, last scale, last signature, top tempo): v20m-tempo-reh-long-key.png, v20m-tempo-show-long-key.png (read on the PNG)");
  u.hold("HOME", 3600); u.run(500);
  // a long header in REH: 14 songs in the set, the 12th loaded ("REH SONG 12/14 240 BPM" has no room)
  {
    const w = await E.boot(); const A = await E.editorApi(w);
    const b41 = Buffer.from((await A.objects()).m.get(41)); const r = Buffer.from(C.songsOf(b41)[0]);
    r.writeInt16LE(240, 8); r[4] = 1; r[5] = 3;
    for (let k = 1; k < 14; k++) { const x = Buffer.from(r); x.fill(0, 12, 24); x.write("QA SONG " + (k + 1), 12, "ascii"); x.copy(b41, k * 274); }
    await A.bkWrite(41, Uint8Array.from(b41)); w.run(500);
    const st = new A.ST.Store(); await st.read(A.rq); st.setobj.set.slot = [...Array(14).keys()]; await st.send(A.rq); w.run(1500);
    goPos(w, 11); w.run(1500);
    const kl = w.hash([120, 14, 240, 26]); shot(w, "tempo-reh-song12");
    w.hold("HOME", 3600); w.run(800); shot(w, "tempo-show-song12");
    note("REH, song 11/14 at 240 BPM (header full: the tempo on the key line in REH too): v20m-tempo-reh-song12.png; SHOW: v20m-tempo-show-song12.png");
    w.hold("HOME", 3600); w.run(500);
  }
  // names of 10 and 12 letters, the plain key line "C MAJ 4/4": REH vs SHOW
  {
    const w = await E.boot(); const A = await E.editorApi(w);
    const b41 = Buffer.from((await A.objects()).m.get(41)); const r = Buffer.from(C.songsOf(b41)[0]);
    const names = ["QA SONG 11", "ABCDEFGHIJKL"];
    for (let k = 0; k < 2; k++) { const x = Buffer.from(r); x.fill(0, 12, 24); x.write(names[k], 12, "ascii"); x.copy(b41, k * 274); }
    await A.bkWrite(41, Uint8Array.from(b41)); w.run(500);
    const st = new A.ST.Store(); await st.read(A.rq); st.setobj.set.slot = [0, 1]; await st.send(A.rq); w.run(2500);
    const nw = () => textW(w, [0, 14, 150, 42], (R, G, B) => R > 200 && G > 180 && B > 120), res = [];
    for (let k = 0; k < 2; k++) { if (k) cc(w, 21); w.run(1500); const a = nw(); shot(w, `tempo-name${k + 1}-reh`); w.hold("HOME", 3600); w.run(800); const b = nw(); shot(w, `tempo-name${k + 1}-show`); w.hold("HOME", 3600); w.run(800); res.push([names[k], a, b]); }
    note("name width REH / SHOW: " + JSON.stringify(res) + " (v20m-tempo-name1-reh.png \"QA SONG 1\", v20m-tempo-name1-show.png \"QA SONG\")");
    check(res.every((x) => x[2] >= x[1]), "QW-V20-E29 SHOW shows as much of the song's name as REH (plain key line \"C MAJ 4/4\")", JSON.stringify(res));
  }
}

(async () => {
  note("wasm " + process.env.EMU_WASM);
  await e7();
  await e9();
  await glo4();
  await extras();
  await mix();
  await tempo();
  await tempoSongPlus();
  await editor();
  E.done("qa-v20-emu-layer");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
