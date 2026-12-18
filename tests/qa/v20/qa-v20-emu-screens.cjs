// QA (no product code): the screens of the 2.0 emulator (build 0ab5938; re-run on Core 4a96c59 = emu-2.0-91791f1 and on
// Core 6bcb7b6 = emu-2.0-e6db836 (docs/emu-v5d) with EMU_WASM: SONG has 5 pages, the 5th = MIX) next to 1.4.2 (docs/emu), the same steps on
// both, wasm in node (deterministic): Jim's fixed regression (tree with SAVE / HOME, the pick indicator top left =
// the mic's lit bars, one screen per level, level knob, autosave and unsaved mark, GLO, ARP, SEQ, SHOW, NOT SAVED)
// and the 2.0 cases C1-C4 (STAGE list + separate drums, SELECT / ALGORITHM / the level knob, no T1/T2/T3 texts).
// Screen text has no hook: texts are checked in the firmware's strings and by pixels against 1.4.2's own drawing
// (the same pixels = the same text); every screen is saved as PNG (QA_SHOTS) for reading.
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-screens.cjs
const E = require("./qa-v20-emu-lib.cjs");
const fs = require("node:fs");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const PFX = process.env.QA_PFX || "v20m";
const BODY = [0, 14, 240, 175];
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;   // (the red square left of the battery)
const S = (u) => E.stateOf(u.state());
const diffs = [];
function both(name, a14, a20, byDesign) { diffs.push({ name, a14, a20, byDesign }); }

function strings(file) { const b = fs.readFileSync(file), out = []; let cur = []; for (const c of b) { if (c >= 32 && c < 127) cur.push(c); else { if (c === 0 && cur.length >= 2) out.push(Buffer.from(cur).toString()); cur = []; } } return out.join("\n"); }

async function regression(tag, wasm) {
  const T = `[${tag}]`, R = {};
  let u = await E.boot({ wasm });
  const stage = u.hash(BODY);
  check(u.micLevel() === 0, `${T} STAGE: the pick indicator (mic) top left unlit`);
  const via = {};
  for (const lvl of [1, 2, 3, 4]) { u.tap("SAVE"); check(u.micLevel() === lvl, `${T} SAVE -> level ${lvl}: the mic shows ${lvl}`, u.micLevel()); via[lvl] = u.hash(BODY); }
  u.tap("SAVE"); check(u.micLevel() === 4 && u.hash(BODY) === via[4], `${T} SAVE on the last level: nothing below, the page stays`);
  for (const lvl of [3, 2, 1, 0]) { u.tap("HOME"); check(u.micLevel() === lvl && (!lvl || u.hash(BODY) === via[lvl]), `${T} HOME -> level ${lvl}: the same screen as on the way down`, u.micLevel()); }
  check(u.hash(BODY) === stage && !unsaved(u), `${T} back on STAGE: same screen, nothing unsaved`);
  // the knob printed SELECT (role PRESETS since 1.4.2): the levels
  const lv = []; for (let i = 0; i < 5; i++) { u.knob("SELECT", 1, 300); lv.push(u.micLevel()); }
  R.selectKnob = lv.join(",");
  check(lv.join() === "1,2,3,4,4", `${T} the knob printed SELECT drills down one level a notch, stops at 4`, lv);
  for (let i = 0; i < 5; i++) u.knob("SELECT", -1, 300);
  check(u.micLevel() === 0 && u.hash(BODY) === stage, `${T} the knob printed SELECT back: STAGE as before`);
  // SONG level: its pages (knob printed PRESETS), KNOB 1 = BPM, autosave. 1.4.2: 4 pages; 2.0 (6bcb7b6+): 5 (the 5th = MIX)
  const NP = tag === "2.0" ? 5 : 4;
  u.tap("SAVE"); u.tap("SAVE");
  const pg = [u.hash(BODY)]; for (let i = 0; i < NP; i++) { u.knob("PRESETS", 1); pg.push(u.hash(BODY)); if (i === 2) { u.png(`${SH}/${PFX}-scr-${tag}-song-p4.png`); R.linkPage = u.hash([0, 14, 240, 70]); } }
  R.songPages = new Set(pg).size;
  check(new Set(pg.slice(0, NP)).size === NP && pg[NP] === pg[NP - 1], `${T} SONG level: ${NP} pages, the page knob stops on the last`, R.songPages);
  if (tag === "2.0") u.png(`${SH}/${PFX}-scr-${tag}-song-p5-mix.png`);
  u.knob("PRESETS", -(NP - 1));
  check(S(u).page === 32 || tag !== "2.0", `${T} the page knob back ${NP - 1} steps: SONG page 1`, S(u).page);
  R.bpmSaved0 = S(u).bpm;
  u.knob("K1", 3); u.run(2500);
  R.autosaveMark = unsaved(u);
  check(!unsaved(u), `${T}${tag === "2.0" ? " QW-V20-E10" : ""} SONG page BPM +3: saved by itself after 1.5 s, no unsaved mark`);
  u.tap("HOME"); u.tap("HOME"); u.run(300);
  check(!unsaved(u), `${T}${tag === "2.0" ? " QW-V20-E10" : ""} back on STAGE after the autosave: no unsaved mark`);
  u.png(`${SH}/${PFX}-scr-${tag}-stage-after-autosave.png`);
  u.tap("SAVE"); u.tap("SAVE"); u.knob("K1", -3); u.run(2500); u.tap("HOME"); u.tap("HOME"); u.run(300);
  // GLO: 11 pages, the 12th turn back on the first (GLO pressed again)
  u.tap("GLO"); const g = [u.hash(BODY)]; for (let i = 0; i < 10; i++) { u.tap("GLO"); g.push(u.hash(BODY)); } u.tap("GLO");
  check(new Set(g).size === 11 && u.hash(BODY) === g[0], `${T} GLO: 11 pages, a 12th press back on the first`, new Set(g).size);
  check(u.micLevel() === 0, `${T} GLO: the mic unlit (outside the tree)`);
  u.tap("HOME"); u.run(300);
  check(S(u).page === 127, `${T} HOME from GLO: STAGE`);
  // ARP: 4 pages
  u.tap("ARP"); const a = [u.hash(BODY)]; for (let i = 0; i < 3; i++) { u.tap("ARP"); a.push(u.hash(BODY)); } u.tap("ARP");
  check(new Set(a).size === 4 && u.hash(BODY) === a[0], `${T} ARP: 4 pages, a 5th press back on the first`, new Set(a).size);
  u.tap("HOME"); u.run(300);
  // SEQ: the drums
  u.tap("SEQ"); R.seq1 = [u.micLevel(), S(u).page]; u.png(`${SH}/${PFX}-scr-${tag}-seq1.png`);
  u.tap("SEQ"); R.seq2 = [u.micLevel(), S(u).page]; u.png(`${SH}/${PFX}-scr-${tag}-seq2.png`);
  u.tap("HOME"); R.seqHome1 = [u.micLevel(), S(u).page];
  u.tap("HOME"); R.seqHome2 = [u.micLevel(), S(u).page];
  for (let i = 0; i < 4 && S(u).page !== 127; i++) u.tap("HOME");
  check(S(u).page === 127 && !unsaved(u), `${T} back on STAGE after the drums' pages: nothing unsaved`);
  note(`${T} SEQ -> mic/page ${R.seq1}; SEQ again -> ${R.seq2}; HOME -> ${R.seqHome1}; HOME -> ${R.seqHome2}`);
  // SHOW
  u.hold("HOME", 3600); u.run(500);
  check(S(u).show === 1, `${T} HOME held 3 s: SHOW (STATE flags bit 1)`);
  u.png(`${SH}/${PFX}-scr-${tag}-show.png`);
  const sh = u.hash(BODY); u.tap("SAVE");
  check(S(u).show === 1 && S(u).level === 0, `${T} SHOW: SAVE does not enter the tree (SHOW LOCK)`);
  R.showSelectKnob = (() => { const p0 = u.state()[21], b0 = S(u).song; u.knob("SELECT", 1); const r = [u.state()[21] !== p0 || S(u).song !== b0, S(u).level]; u.knob("SELECT", -1); return r; })();
  u.hold("HOME", 3600); u.run(500);
  check(S(u).show === 0 && !unsaved(u), `${T} HOME held again: REH, nothing unsaved`);
  // NOT SAVED (the saved tempo first: discarding must come back to it)
  const bpmSaved = S(u).bpm;
  u.knob("ALGORITHM", tag === "2.0" ? 2 : 0); if (tag !== "2.0") u.knob("PRESETS", 2);   // (the tempo: 2.0 ALGORITHM, 1.4.2 the page knob on STAGE)
  const bpm2 = S(u).bpm;
  check(unsaved(u), `${T} the tempo changed on STAGE: unsaved mark`, bpm2);
  u.hold("HOME", 3600); u.run(300);
  check(S(u).show === 0, `${T} HOME held with a change: NOT SAVED asks (still REH)`);
  u.png(`${SH}/${PFX}-scr-${tag}-notsaved.png`);
  u.tap("HOME"); u.run(500);
  check(S(u).show === 0 && S(u).bpm === bpm2, `${T} NOT SAVED, HOME: cancelled, the change kept`);
  u.hold("HOME", 3600); u.run(300); u.tap("EDIT"); u.run(1500);
  check(S(u).show === 1 && S(u).bpm === bpmSaved && bpmSaved === 100, `${T} NOT SAVED, EDIT: discarded (back to the saved ${bpmSaved} BPM) and SHOW`, [S(u).show, S(u).bpm]);
  u.hold("HOME", 3600); u.run(500);
  return R;
}

// The FAIL "[2.0] NOT SAVED, EDIT: discarded (100 BPM) and SHOW [[1,97]]" of the 4-page script on 6bcb7b6, replayed step
// by step with BK_GET: is the discard wrong, or did the old steps save 97 BPM first?
async function oldStepsReplay() {
  const C = require("./songcodec.cjs");
  const u = await E.boot(); const A = await E.editorApi(u);
  const rec = async () => C.v5(Buffer.from(C.songsOf(Buffer.from((await A.objects()).m.get(41)))[0]));
  u.tap("SAVE"); u.tap("SAVE"); for (let i = 0; i < 4; i++) u.knob("PRESETS", 1);
  const p4 = S(u).page; u.knob("PRESETS", -3); const pAfter = S(u).page;
  u.png(`${SH}/${PFX}-scr-replay-page-after-minus3.png`);
  u.knob("K1", 3); u.run(2500); const r1 = await rec();
  u.png(`${SH}/${PFX}-scr-replay-k1-on-page2.png`);
  u.tap("HOME"); u.tap("HOME"); u.run(300);
  u.tap("SAVE"); u.tap("SAVE"); const pBack = S(u).page; u.knob("K1", -3); u.run(2500); const r2 = await rec(); u.tap("HOME"); u.tap("HOME"); u.run(300);
  u.knob("ALGORITHM", 2); u.hold("HOME", 3600); u.run(300); u.tap("EDIT"); u.run(1500);
  const after = S(u);
  note(`replay of the 4-page steps on 2.0: PRESETS x4 -> page ${p4} (MIX), -3 -> page ${pAfter} (SONG 2: SIG); KNOB 1 +3 there -> saved sig ${r1.sig}, bpm ${r1.bpm}; SONG level again -> page ${pBack}, KNOB 1 -3 -> saved bpm ${r2.bpm}; ALGO +2, NOT SAVED, EDIT -> ${after.bpm} BPM, SHOW ${after.show}`);
  check(p4 === 50 && pAfter === 33 && r2.bpm === 97 && after.bpm === r2.bpm && after.show === 1, "the old FAIL [[1,97]] is a test assumption: with 5 SONG pages the old steps saved 97 BPM themselves (KNOB 1 +3 landed on page 2, -3 on page 1); EDIT restored the saved 97", { p4, pAfter, savedBpm: r2.bpm, after: after.bpm });
  u.hold("HOME", 3600); u.run(500);
}

(async () => {
  await oldStepsReplay();
  const R14 = await regression("1.4.2", E.WASM14);
  const R20 = await regression("2.0", E.WASM20);
  both("the SONG level's page 4 (LINK: LNK 1 LNK 2 LNK 3)", "LNK 1-3 (tracks)", R20.linkPage === R14.linkPage ? "the same pixels as 1.4.2 (LNK 1-3)" : "changed", false);
  check(R20.linkPage !== R14.linkPage, "QW-V20-E7 SONG level page 4: no longer 1.4.2's per-track LINK page LNK 1 / LNK 2 / LNK 3 (2.0: LAYER per place)", "same pixels as 1.4.2");
  both("SEQ from STAGE / again / HOME / HOME (mic, page)", JSON.stringify([R14.seq1, R14.seq2, R14.seqHome1, R14.seqHome2]), JSON.stringify([R20.seq1, R20.seq2, R20.seqHome1, R20.seqHome2]), true);
  both("SHOW: the knob printed SELECT (changed the sound/song, level)", JSON.stringify(R14.showSelectKnob), JSON.stringify(R20.showSelectKnob), true);
  both("autosave leaves the unsaved mark", String(R14.autosaveMark), String(R20.autosaveMark), false);
  // ------------------------------------------------------------------ 2.0 only: C1-C4
  const u = await E.boot();
  let s = S(u);
  check(s.nsounds === 15 && s.place === 0, "C1 STAGE: the song's list (15 sounds, the first chosen; STATE 21/22)", s);
  u.png(SH + `/${PFX}-scr-2.0-stage.png`);
  // the knob printed PRESETS (role SELECT): the sounds, both ends
  const seen = []; for (let i = 0; i < 16; i++) { u.knob("PRESETS", 1); seen.push(S(u).place); }
  check(seen[13] === 14 && seen[15] === 14, "C1 SELECT (the knob printed PRESETS) steps through the list, stops at the last", seen.join(","));
  u.png(SH + `/${PFX}-scr-2.0-stage-last.png`);
  for (let i = 0; i < 16; i++) u.knob("PRESETS", -1);
  check(S(u).place === 0, "C1 SELECT back: stops at the first", S(u).place);
  check(S(u).level === 0, "C1 choosing sounds: STAGE stays");
  u.knob("PRESETS", 1); const dirty = unsaved(u); u.png(SH + `/${PFX}-scr-2.0-choose-unsaved.png`); u.knob("PRESETS", -1);
  check(!dirty, "QW-V20-E14 choosing another sound in rehearsal does not mark the song unsaved (it is not an edit; NOT SAVED would ask at every SHOW)");
  // ALGORITHM = the tempo (contract §3); the level knob = the tree
  u.knob("ALGORITHM", 1); check(S(u).bpm === 101 && S(u).place === 0, "C1 ALGORITHM: the tempo +1 (contract: ALGORITHM = lnp_tempo_step), the sound stays", S(u).bpm); u.knob("ALGORITHM", -1);
  // E12 (Core b59bbde+): the STAGE hint reads "PRESETS: SOUND  ALGO: BPM" (the knobs as printed); check what they do
  check(strings(E.WASM20).includes("PRESETS: SOUND  ALGO: BPM"), "QW-V20-E12 the STAGE hint is \"PRESETS: SOUND  ALGO: BPM\" (firmware string; see " + PFX + "-scr-2.0-stage.png)");
  { const p0 = S(u).place, b0 = S(u).bpm; u.knob("PRESETS", 1); const a = S(u); u.knob("PRESETS", -1);
    check(a.place === p0 + 1 && a.bpm === b0 && a.level === 0, "QW-V20-E12 the knob PRINTED PRESETS on STAGE: the next sound (as the hint says), tempo and STAGE stay", { place: a.place, bpm: a.bpm, level: a.level });
    u.knob("ALGORITHM", 1); const c = S(u); u.knob("ALGORITHM", -1);
    check(c.bpm === b0 + 1 && c.place === p0 && c.level === 0, "QW-V20-E12 the knob PRINTED ALGORITHM on STAGE: BPM +1 (as the hint says), the sound stays", { place: c.place, bpm: c.bpm }); }
  u.knob("SELECT", 1);
  check(S(u).level === 1, "design: the knob PRINTED SELECT on STAGE drills down the levels as in 1.4.2 (not named by the hint)", S(u).level);
  u.png(SH + `/${PFX}-scr-2.0-printed-select-on-stage.png`);
  u.knob("SELECT", -1);
  // SHOW: the list too
  u.hold("HOME", 3600); u.run(500);
  check(S(u).show === 1, "SHOW on");
  u.knob("PRESETS", 2); check(S(u).place === 2, "C1 SHOW: SELECT (the knob printed PRESETS) steps the sounds", S(u).place);
  u.knob("SELECT", 1); check(S(u).place === 3, "C3 SHOW: the knob printed SELECT (role PRESETS) changes the chosen sound too", S(u).place);
  u.knob("ALGORITHM", 1); check(S(u).bpm === 101, "C1 SHOW: ALGORITHM the tempo", S(u).bpm);
  u.tap("SEQ"); check(S(u).drumsMuted === 1, "C1 SHOW: SEQ mutes the drums (contract §3)", S(u).drumsMuted);
  u.png(SH + `/${PFX}-scr-2.0-show-drums-muted.png`);
  u.tap("SEQ"); check(S(u).drumsMuted === 0, "C1 SHOW: SEQ again: drums back", S(u).drumsMuted);
  u.knob("ALGORITHM", -1); u.hold("HOME", 3600); u.run(500);
  check(S(u).show === 0, "back to REH");
  // SOUNDS (level 3): the 1.4.2 page with its T1 badge and "ON T1"
  const v = await E.boot({ wasm: E.WASM14 });
  for (const x of [u, v]) { x.tap("SAVE"); x.tap("SAVE"); x.tap("SAVE"); }
  u.png(SH + `/${PFX}-scr-2.0-sounds-page-T1.png`); v.png(SH + `/${PFX}-scr-1.4.2-sounds-page.png`);
  // E6 (Core b59bbde+): the chosen row / ON column say KEYS (not 1.4.2's T1); another row: "NOT PLAYING: CHOOSE IT"
  const tw = (x, r) => { const f = x.fb(); let a = 999, b = -1; for (let y = r[1]; y < r[3]; y++) for (let X = r[0]; X < r[2]; X++) { const q = f[y * 240 + X]; if (((q >> 11) & 31) > 24 && ((q >> 5) & 63) > 48) { a = Math.min(a, X); b = Math.max(b, X); } } return b < 0 ? 0 : b - a + 1; };
  const on20 = tw(u, [62, 44, 124, 58]), on14 = tw(v, [62, 44, 124, 58]);
  note(`SOUNDS page ON value width: 2.0 ${on20} px, 1.4.2 ("T1") ${on14} px`);
  check(u.hash([62, 44, 124, 58]) !== v.hash([62, 44, 124, 58]) && on20 >= 2 * on14 - 2, "QW-V20-E6 SOUNDS page: the ON column says KEYS (4 letters, twice 1.4.2's \"T1\"; see " + PFX + "-scr-2.0-sounds-page-T1.png)", { on20, on14 });
  check(u.hash([180, 77, 219, 94]) !== v.hash([180, 77, 219, 94]), "QW-V20-E6 SOUNDS page: no \"T1\" badge on the chosen row (2.0 shows KEY)");
  u.knob("K1", 1); u.knob("K3", -3); u.run(100);
  u.png(SH + `/${PFX}-scr-2.0-sounds-page-not-on-a-track.png`);
  const msgBar = u.count([0, 220, 240, 240], (R, G, B) => R > 230 && G > 230 && B > 230) > 1500;
  const onDash = [tw(u, [62, 44, 124, 58]), u.count([62, 44, 124, 58], (R, G, B) => R + G + B > 120)];   // (no bright KEYS; the dim "--")
  check(msgBar && onDash[0] === 0 && onDash[1] > 4 && onDash[1] < 60, "QW-V20-E6 SOUNDS page, LEVEL (KNOB 3) on a sound not chosen: the message bar \"NOT PLAYING: CHOOSE IT\" (white bar, read on the PNG) and ON \"--\"", { msgBar, onDash });
  u.knob("K1", -1); u.run(2500);
  for (let i = 0; i < 3; i++) u.tap("HOME");
  // the 16th row: an empty place listed on SOUNDS (STAGE lists 15)
  u.tap("SAVE"); u.tap("SAVE"); u.tap("SAVE");
  u.knob("K1", -20, 400);
  const hs = new Set([u.hash([0, 14, 240, 210])]); for (let i = 0; i < 20; i++) { u.knob("K1", 1, 400); hs.add(u.hash([0, 14, 240, 210])); }
  u.png(SH + `/${PFX}-scr-2.0-sounds-page-16.png`);
  check(hs.size === 16, "design (QW-V20-E13 kept): SOUNDS page lists the song's 16 places (the empty one \"16 --\", header \"SOUND n/16\"); STAGE lists the 15 sounds", hs.size);
  for (let i = 0; i < 3; i++) u.tap("HOME");
  // ------------------------------------------------------------------ texts in the firmware (C1, B1)
  const s20 = strings(E.WASM20), s14 = strings(E.WASM14);
  for (const t of ["SELECT T1, T2 OR T3", " ON T1", "PAT NOT KEPT: T1 NO SND", "DRUM SOUND: SELECT DR", "TRACK CH MULTI", "KEYS PLAY THE TRACK IN USE"])
    check(!s20.includes(t), `C1 the 2.0 firmware no longer holds "${t}"${s14.includes(t) ? " (1.4.2 does)" : ""}`);
  for (const t of [" = TRACK 1", " = TRACK 2", " = TRACK 3", "DRUM TRACK: NO SOUND", "IN USE ON A TRACK", "SYNTH TRACKS ONLY"])
    check(!s20.includes(t), `QW-V20-E11 the 2.0 firmware still holds the track text "${t}"`);
  // ------------------------------------------------------------------ the differences, by design or not
  for (const d of diffs) note(`DIFF ${d.name}: 1.4.2 ${d.a14} | 2.0 ${d.a20} | ${d.byDesign ? "by design" : "NOT by design"}`);
  E.done("qa-v20-emu-screens");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
