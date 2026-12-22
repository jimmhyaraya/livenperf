// QA (no product code): the published emulator's (/emu/, 2.3 and later) screens: STAGE -> BANK PRESETS -> EDIT with SAVE and back
// with HOME, the bank and the preset knobs on STAGE and their ends, GLO's pages all the way round, SHOW and its lock; and that
// looking around changes nothing. (qa-emu-screens.cjs has the 2.0 tree of five levels: /emu-2.0/.) The screen is read as pixels.
//   NODE_PATH=$(npm root -g) node tests/qa/qa-emu-tree23.cjs     (docs/ served on :8766). Exit 1 on any FAIL.
const { chromium } = require("playwright");
const L = require("./qa-emu-lib.cjs");
const { check } = L;
const NAME = [0, 14, 160, 90];         // STAGE: the bank's and the preset's names
const BODY = [0, 14, 240, 200];        // without the header and the message bar
const FOOT = [0, 222, 240, 240];       // the page's name and number
const UNSAVED = [196, 0, 220, 14];     // the red square left of the battery
(async () => {
  const b = await chromium.launch(), T = "[emu 2.3]";
  const e = await L.boot(b, "emu"); await e.wait(4500);
  const unsaved = async () => (await e.redCount(UNSAVED)) > 4, same = async (r, h) => (await e.hash(r)) === h;
  const name = await e.hash(NAME);
  // ---- the tree
  check(await e.micLevel() === 0, `${T} STAGE: level 0`, await e.micLevel());
  await e.tap("SAVE"); await e.wait(400);
  const presets = await e.hash(BODY); check(await e.micLevel() === 1, `${T} SAVE -> BANK PRESETS: level 1`, await e.micLevel());
  await e.tap("SAVE"); await e.wait(400);
  const edit = await e.hash(BODY); check(await e.micLevel() === 4 && edit !== presets, `${T} SAVE -> EDIT: level 4`, await e.micLevel());
  await e.tap("SAVE"); await e.wait(400);
  check(await e.micLevel() === 4 && await same(BODY, edit), `${T} SAVE on EDIT: nothing below, the page stays`);
  await e.tap("HOME"); await e.wait(400);
  check(await e.micLevel() === 1 && await same(BODY, presets), `${T} HOME -> BANK PRESETS as on the way down`, await e.micLevel());
  for (const n of [1, 2]) { await e.tap("HOME"); await e.wait(400); check(await e.micLevel() === 0 && await same(NAME, name), `${T} HOME ${n}: STAGE, the same bank and preset`, await e.micLevel()); }
  check(!(await unsaved()), `${T} looking around: no unsaved mark`);
  // ---- the knobs on STAGE: banks (3 in the factory set) and presets, with their ends
  for (const [knob, what] of [["SELECT", "bank"], ["PRESETS", "preset"]]) {
    const seen = [name], N = what === "bank" ? 3 : 2;
    for (let i = 1; i < N; i++) { await e.knob(knob, 1, 700); await e.wait(500); seen.push(await e.hash(NAME)); }
    check(new Set(seen).size === N, `${T} ${knob}: ${N} different ${what}s`, new Set(seen).size);
    if (what === "bank") { await e.knob(knob, 1, 700); await e.wait(500); check(await same(NAME, seen[N - 1]), `${T} ${knob}: stops on the last bank`); }
    for (let i = N - 2; i >= 0; i--) { await e.knob(knob, -1, 700); await e.wait(500); check(await same(NAME, seen[i]), `${T} ${knob} back: ${what} ${i + 1}`); }
    await e.knob(knob, -1, 700); await e.wait(500);
    if (what === "bank") check(await same(NAME, name), `${T} ${knob}: stops on the first bank`);
  }
  // ---- GLO: every page different, then the first again; HOME leaves
  await e.tap("GLO"); await e.wait(400);
  const pages = [await e.hash(FOOT)];
  for (let i = 0; i < 20; i++) { await e.tap("GLO"); await e.wait(250); const p = await e.hash(FOOT); if (p === pages[0]) break; pages.push(p); }
  const NP = parseFloat(require("../../docs/install/manifest.json").version) >= 2.5 ? 11 : 10;   // (2.5: LANGUAGE)
  check(pages.length === NP && new Set(pages).size === NP, `${T} GLO: ${NP} different pages, then the first`, `${pages.length}/${new Set(pages).size}`);
  await e.tap("HOME"); await e.wait(400);
  check(await e.micLevel() === 0 && !(await unsaved()), `${T} HOME leaves GLO: STAGE, nothing unsaved`);
  // ---- SHOW: HOME held; SAVE opens nothing there; HOME held again leaves
  await e.wait(3000); const reh = await e.hash([24, 0, 60, 14]);
  await e.hold("HOME", 3400); await e.wait(800);
  const show = await e.hash([24, 0, 60, 14]); check(show !== reh, `${T} HOME held 3 s: SHOW`);
  await e.tap("SAVE"); await e.wait(400); check(await e.micLevel() === 0 && await same([24, 0, 60, 14], show), `${T} SHOW: SAVE opens nothing`, await e.micLevel());
  await e.hold("HOME", 3400); await e.wait(800); check(await same([24, 0, 60, 14], reh), `${T} HOME held again: rehearsal`);
  check(e.errs.length === 0, `${T} no page error`, e.errs.join(" | "));
  await b.close();
  L.done("qa-emu-tree23");
})().catch((err) => { console.error("qa-emu-tree23: FAIL", err); process.exit(1); });
