// QA (no product code): a fixed regression of the firmware's screens in the web emulators, the same steps on
// /emu/ (1.4.2) and /emu-2.0/: the tree (SAVE down, HOME up, the level knob), the mic top left on each level, no
// unsaved mark after moving around, the same screen after leaving and coming back, GLO's pages, SHOW and NOT SAVED,
// the pages of ARP / PAT and of the drums, the destructive actions (SAVE twice). The screen is read as pixels (no
// OCR): equal regions, the mic's lit bars, the red unsaved square, the white message bar.
//   NODE_PATH=$(npm root -g) node tests/qa/qa-emu-screens.cjs     (docs/ served on :8766)
// A FAIL names the finding of informe-emuladores.txt (QW-E<n>). Exit 1 on any FAIL.
// Panel (1.4.2, as the page draws it): the knob printed SELECT moves between LEVELS (the firmware's hint says
// "SELECT: DRILL DOWN"); the one printed PRESETS turns the PAGES (on STAGE: the tempo; in SHOW the first one changes the sound).
const { chromium } = require("playwright");
const L = require("./qa-emu-lib.cjs");
const { check } = L;
const PATHS = (process.env.EMU_PATHS || "emu-2.0").split(",");   // (/emu/ is 2.3 since 2026-12-20, another tree: qa-emu-tree23.cjs)
const BODY = [0, 14, 240, 175];        // the screen without the header's right end, the tips band, hints and messages
const UNSAVED = [196, 0, 220, 14];     // the red square left of the battery
const MSG = [0, 220, 240, 240];        // the white message bar over the bottom line
const LEVEL = "SELECT", PAGE = "PRESETS";

async function whiteBar(e) {
  return e.p.evaluate((r) => { const d = document.getElementById("screen").getContext("2d").getImageData(r[0], r[1], r[2] - r[0], r[3] - r[1]).data;
    let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] > 230 && d[i + 1] > 230 && d[i + 2] > 230) n++; return n; }, MSG);
}
const unsaved = async (e) => (await e.redCount(UNSAVED)) > 4;

async function fresh(b, path) {
  const e = await L.boot(b, path);
  await e.wait(4500);                  // (the welcome's hint in the message bar goes)
  return e;
}

(async () => {
  const b = await chromium.launch();
  const shots = process.env.QA_SHOTS || "";
  for (const path of PATHS) {
    const tag = `[${path}]`;
    let e = await fresh(b, path);
    // ---- 1. the tree with SAVE and HOME, the mic on each level
    const stage = await e.hash(BODY);
    check(await e.micLevel() === 0, `${tag} STAGE: the mic whole and unlit`);
    const via = {};
    for (const [lvl, name] of [[1, "SETLIST"], [2, "SONG"], [3, "SOUNDS"], [4, "EDIT"]]) {
      await e.tap("SAVE"); await e.wait(200);
      check(await e.micLevel() === lvl, `${tag} SAVE -> ${name}: mic level ${lvl}`, await e.micLevel());
      via[lvl] = await e.hash(BODY);
    }
    await e.tap("SAVE");
    check(await e.micLevel() === 4 && await e.hash(BODY) === via[4], `${tag} SAVE on the sound's page: nothing below, the page stays`);
    for (const lvl of [3, 2, 1, 0]) {
      await e.tap("HOME"); await e.wait(200);
      check(await e.micLevel() === lvl, `${tag} HOME -> level ${lvl}`, await e.micLevel());
      if (lvl) check(await e.hash(BODY) === via[lvl], `${tag} HOME -> level ${lvl}: the same screen as on the way down`);
    }
    check(await e.hash(BODY) === stage, `${tag} back on STAGE: the same song, nothing changed`);
    check(!(await unsaved(e)), `${tag} moving around: no unsaved mark`);
    await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === stage && await e.micLevel() === 0, `${tag} HOME on STAGE (the top): stays, same song`);
    // ---- 2. the level knob: one click a level, stops at both ends
    for (const lvl of [1, 2, 3, 4, 4]) {
      await e.knob(LEVEL, 1, 700); await e.wait(500);
      check(await e.micLevel() === lvl, `${tag} level knob +1 -> level ${lvl}`, await e.micLevel());
    }
    check(await e.hash(BODY) === via[4], `${tag} level knob: lands where SAVE does (the sound's first page)`);
    for (const lvl of [3, 2, 1, 0, 0]) {
      await e.knob(LEVEL, -1, 700); await e.wait(500);
      check(await e.micLevel() === lvl, `${tag} level knob -1 -> level ${lvl}`, await e.micLevel());
    }
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} level knob: back on STAGE, nothing changed, nothing unsaved`);
    // ---- 3. pages of a level: SONG has 4 (SONG NAME DRUMS LINK); the page knob stops at the ends; values kept
    await e.tap("SAVE"); await e.tap("SAVE");
    const song1 = await e.hash(BODY), pages = [song1];
    for (let i = 0; i < 5; i++) { await e.knob(PAGE, 1); pages.push(await e.hash(BODY)); }
    // (2.0 final, QF-61: MIX joined SONG's pages: 5; the 2.0 preview and 1.4.2: 4)
    const NSONG = new Set(pages).size;
    check((NSONG === 4 || NSONG === 5) && pages[5] === pages[4] && pages[NSONG] === pages[NSONG - 1], `${tag} SONG level: ${NSONG} pages, the page knob stops on the last`, NSONG);
    const FINAL20 = NSONG === 5;   // (the published 2.0: ALGORITHM's / the page knob's tempo on STAGE is momentary, E28)
    check(await e.micLevel() === 2, `${tag} SONG level pages: the mic stays on 2`);
    await e.knob(PAGE, -(NSONG - 1));
    check(await e.hash(BODY) === song1, `${tag} page knob back: SONG again, the same`);
    // a value, away and back: SONG's BPM +3, then STAGE and SAVE SAVE again
    await e.knob("KNOB 1", 3); await e.wait(300);
    const bpm = await e.hash(BODY);
    check(bpm !== song1, `${tag} SONG KNOB 1 moves the BPM`);
    await e.wait(2500);                // (the page saves itself 1.5 s after)
    check(!(await unsaved(e)), `${tag} SONG: saved by itself after 1.5 s (no unsaved mark)`);
    await e.tap("HOME"); await e.tap("HOME"); await e.wait(300);
    const stage2 = await e.hash(BODY);
    if (!FINAL20) check(stage2 !== stage, `${tag} STAGE shows the new BPM (its line changed)`);   // (2.0 final: the BPM is in the header, outside BODY)
    await e.tap("SAVE"); await e.tap("SAVE"); await e.wait(300);
    check(await e.hash(BODY) === bpm, `${tag} SONG after leaving and coming back: the same values`);
    await e.knob("KNOB 1", -3); await e.wait(2500);
    await e.tap("HOME"); await e.tap("HOME"); await e.wait(300);
    check(await e.hash(BODY) === stage, `${tag} BPM back: STAGE as at the start`);
    // ---- 4. GLO: 11 pages in a ring, the mic unlit, HOME to STAGE
    await e.tap("GLO"); const glo1 = await e.hash(BODY), glos = [glo1];
    check(await e.micLevel() === 0, `${tag} GLO: the mic unlit (outside the tree)`);
    for (let i = 1; i < 11; i++) { await e.tap("GLO"); glos.push(await e.hash(BODY)); }
    check(new Set(glos).size === 11, `${tag} GLO: 11 different pages`, new Set(glos).size);
    if (shots) await e.shot(`${shots}/${path}-glo-info.png`);
    await e.tap("GLO");
    check(await e.hash(BODY) === glo1, `${tag} GLO a 12th time: back on the first page`);
    await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} HOME from GLO: STAGE, nothing changed`);
    // ---- 5. a sound's page from STAGE: HOME back to STAGE in one; FX from a page: HOME to that page first
    await e.tap("EDIT"); await e.wait(200);
    check(await e.micLevel() === 4, `${tag} EDIT on STAGE: the sound's page (mic 4)`);
    const edit = await e.hash(BODY);
    await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === stage, `${tag} EDIT opened from STAGE: HOME goes back to STAGE`);
    await e.tap("SAVE"); await e.tap("SAVE"); await e.tap("SAVE"); await e.tap("SAVE");
    await e.tap("FX"); await e.wait(200);
    check(await e.hash(BODY) !== edit, `${tag} FX on EDIT: the FX page`);
    await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === edit, `${tag} FX opened from EDIT: HOME back to EDIT first`);
    await e.tap("HOME"); await e.wait(200);
    check(await e.micLevel() === 3, `${tag} then HOME: SOUNDS`);
    // ---- 6. ARP's pages (ARP, ARP 2, ARP PAT, PAT BANK) in a ring
    await e.tap("ARP"); const arp1 = await e.hash(BODY), arps = [arp1];
    for (let i = 1; i < 4; i++) { await e.tap("ARP"); arps.push(await e.hash(BODY)); }
    check(new Set(arps).size === 4, `${tag} ARP: 4 pages (ARP, ARP 2, ARP PAT, PAT BANK)`);
    await e.tap("ARP");
    check(await e.hash(BODY) === arp1, `${tag} ARP a 5th time: back on ARP`);
    await e.tap("HOME"); await e.tap("HOME"); await e.tap("HOME"); await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} ARP pages visited: back on STAGE, nothing unsaved`);
    // ---- 7. the drum track: ALGORITHM to DR, EDIT KIT <-> SOUND
    // (2.0 final: no tracks; ALGORITHM is the tempo, the drums are DRUMS: tests/qa/v20/qa-v20-emu-*.cjs cover them)
    if (!FINAL20) {
    await e.knob("ALGORITHM", 3); await e.wait(300);
    const stageDR = await e.hash(BODY);
    check(stageDR !== stage, `${tag} ALGORITHM +3: the drum track selected (STAGE underlines DR)`);
    await e.tap("EDIT"); const kit = await e.hash(BODY);
    await e.tap("EDIT"); const kit2 = await e.hash(BODY);
    await e.tap("EDIT");
    check(kit !== kit2 && await e.hash(BODY) === kit, `${tag} DR: EDIT switches KIT <-> SOUND`);
    await e.tap("HOME"); await e.knob("ALGORITHM", -3); await e.wait(300);
    check(await e.hash(BODY) === stage, `${tag} ALGORITHM back to T1: STAGE as before`);
    // ---- 8. SEQ: GROOVES, GRID, HOME up the tree
    await e.tap("SEQ"); check(await e.micLevel() === 3, `${tag} SEQ: GROOVES (mic 3)`);
    await e.tap("SEQ"); check(await e.micLevel() === 4, `${tag} SEQ again: the drum GRID (mic 4)`);
    await e.tap("HOME"); check(await e.micLevel() === 3, `${tag} HOME from the GRID: GROOVES`);
    await e.tap("HOME"); check(await e.micLevel() === 2, `${tag} HOME from GROOVES: the song's DRUMS page`);
    await e.tap("HOME"); await e.tap("HOME"); await e.wait(200);
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} back on STAGE after the grooves: T1 selected again, nothing unsaved`);
    }
    // ---- 9. SHOW: HOME held 3 s; SAVE locked; HOME held 3 s back
    const MODE = [24, 0, 60, 14], reh = await e.hash(MODE);   // (REH / SHOW: the 2.0 preview changes nothing else)
    await e.hold("HOME", 3600); await e.wait(400);
    const show = await e.hash(BODY);
    check(await e.hash(MODE) !== reh && await e.micLevel() === 0, `${tag} HOME held 3 s: SHOW`);
    await e.tap("SAVE"); await e.wait(200);
    const lockBar = FINAL20 ? await e.p.evaluate(() => { const d = document.getElementById("screen").getContext("2d").getImageData(0, 170, 240, 30).data;
      let n = 0; for (let i = 0; i < d.length; i += 4) if (d[i] > 230 && d[i + 1] > 230 && d[i + 2] > 230) n++; return n; }) : await whiteBar(e);   // (2.0 image D: the bar over the knobs' line)
    check(await e.micLevel() === 0 && lockBar > 200, `${tag} SHOW: SAVE does nothing but say SHOW LOCK`, lockBar);
    await e.tap("EDIT"); await e.wait(200);
    check(await e.hash(BODY) === show, `${tag} SHOW, one song: EDIT stays on it (FIRST SONG)`);
    await e.knob(LEVEL, 1); await e.wait(300);
    check(await e.hash(BODY) !== show, `${tag} SHOW: the level knob changes the track's sound`);
    await e.hold("HOME", 3600); await e.wait(600);
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} HOME held 3 s again: REH, the song's own sound back, nothing unsaved`);
    // ---- 10. NOT SAVED: a tempo change, then HOME held: HOME cancels, EDIT discards
    // (2.0 final: the tempo on STAGE is momentary (E28) and the song's pages save themselves: nothing on STAGE marks a song,
    // so NOT SAVED is not reached this way; checked: the tempo turned leaves no mark)
    if (FINAL20) {
      await e.knob(PAGE, 2); await e.wait(300);
      check(!(await unsaved(e)), `${tag} 2.0: the page knob on STAGE turns the tempo for the moment, no unsaved mark (E28)`);
      await e.knob(PAGE, -2); await e.wait(300);
    } else {
    await e.knob(PAGE, 2); await e.wait(300);
    check(await unsaved(e), `${tag} the page knob on STAGE: the tempo, unsaved mark on`);
    await e.hold("HOME", 3600); await e.wait(300);
    check(await e.redCount([0, 110, 240, 160]) > 300, `${tag} HOME held with changes: NOT SAVED asks`);
    await e.tap("HOME"); await e.wait(300);
    check(await unsaved(e) && await e.hash(BODY) !== show, `${tag} NOT SAVED, HOME: cancelled, still REH with the change`);
    await e.hold("HOME", 3600); await e.wait(300); await e.tap("EDIT"); await e.wait(500);
    check(await e.hash(BODY) === show, `${tag} NOT SAVED, EDIT: discarded and SHOW (100 BPM again)`);
    await e.hold("HOME", 3600); await e.wait(600);
    check(await e.hash(BODY) === stage && !(await unsaved(e)), `${tag} back in REH: the song as saved`);
    }
    await e.close();

    // ---- 11. SETLIST REMOVE: SAVE twice; armed, left with HOME and opened again: one SAVE must not remove
    e = await fresh(b, path);
    await e.tap("SAVE"); await e.knob("KNOB 1", 1); await e.tap("SAVE"); await e.tap("SAVE"); await e.wait(900);   // + NEW SONG
    await e.tap("HOME"); await e.tap("HOME"); await e.wait(300);
    const two = await e.hash([0, 0, 190, 14]);            // the header: REH SONG 2/2
    await e.tap("SAVE"); await e.knob("KNOB 4", 2);         // REMOVE
    await e.tap("SAVE");
    check(await whiteBar(e) > 200, `${tag} SETLIST REMOVE: the first SAVE asks (SAVE AGAIN: REMOVE)`);
    await e.tap("HOME"); await e.wait(200); await e.tap("SAVE"); await e.wait(200);
    await e.tap("SAVE"); await e.wait(300);                 // (one SAVE after coming back)
    await e.tap("HOME"); await e.wait(300);
    check(await e.hash([0, 0, 190, 14]) === two, `${tag} QW-E2 REMOVE armed, HOME, back: one SAVE must not remove the song (STAGE still SONG 2/2)`);
    await e.close();
    // the SONGS page: after leaving, KNOB 4 is back on ENTER; the question must not stay on screen
    e = await fresh(b, path);
    await e.tap("SAVE"); await e.knob(PAGE, 1); await e.knob("KNOB 4", 3); await e.tap("SAVE");   // ERASE armed
    await e.tap("HOME"); await e.tap("SAVE"); await e.knob(PAGE, 1); await e.wait(200);
    check(await whiteBar(e) < 200, `${tag} QW-E3 SONGS again, KNOB 4 back on ENTER: "SAVE AGAIN: ERASE" no longer shown`);
    await e.tap("SAVE"); await e.wait(300);
    check(await e.micLevel() === 2, `${tag} SONGS again: SAVE enters the song (nothing erased)`);
    await e.close();
    // ---- 12. BROWSE: KNOB 1 tries sounds; HOME back must leave the track and the song as they were
    e = await fresh(b, path);
    const sounds0 = await e.hash([0, 90, 240, 110]);         // STAGE's row of the sounds playing
    await e.hold("EDIT", 1300); await e.wait(300);
    check(await e.micLevel() === 3, `${tag} EDIT held 1 s: BROWSE (mic 3)`);
    await e.knob("KNOB 1", 3); await e.wait(300);
    await e.tap("HOME"); await e.tap("HOME"); await e.tap("HOME"); await e.wait(2500);
    check(await e.micLevel() === 0, `${tag} BROWSE, HOME x3: STAGE`);
    check(!(await unsaved(e)), `${tag} QW-E4 BROWSE left with HOME (no USE): no unsaved change`);
    check(await e.hash([0, 90, 240, 110]) === sounds0, `${tag} QW-E4 BROWSE left with HOME: STAGE's sounds as before (T1 TINE EP)`);
    await e.close();
  }
  await b.close();
  L.done("qa-emu-screens");
})().catch((err) => { console.error("qa-emu-screens: FAIL", err); process.exit(1); });
