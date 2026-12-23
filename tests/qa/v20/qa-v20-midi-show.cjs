// QA (no product code), FINAL 2.0 MIDI battery, part 3: SHOW vs rehearsal over MIDI (build 629ff74, EMU_WASM; 1.4.2
// for comparison). In SHOW nothing a pedal or the remote sends may write the flash or change the saved song; every toggle
// has an indicator (STATE bit, a button light, the STAGE screen). Evidence: web_flash_writes_count, STATE, lights, PNG.
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-midi-show.cjs
const M = require("./qa-v20-midi-lib.cjs");
const { E, S, cc } = M, { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const shot = (u, n) => u.png(SH + "/final-m-" + n + ".png");
const W14 = E.WASM14;
const fw = (u) => u.ex.web_flash_writes_count();
const lit = (u) => Object.entries(u.lit()).filter(([, x]) => x).map(([k]) => k);
const dim = (u) => { const m = u.ex.web_dim_buttons(); return Object.entries(E.B).filter(([, b]) => (m >> b) & 1).map(([k]) => k); };
const press = (u, c, ms = 700, ch = 0) => { u.midi(0xB0 | ch, c, 127, 100); u.midi(0xB0 | ch, c, 0, ms); };   // a remote button

(async () => {
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    const u = await M.bootSet({ wasm });
    if (v === "2.0") { M.glo(u, 7); u.knob("K1", -16); u.knob("K1", 14); u.knob("K2", 1); M.home(u); }   // (ALL MUTE on CC 34; 1.4.2 has no such action)
    u.run(3000);
    // HOME over MIDI (CC 108) held 3.5 s: SHOW
    u.midi(0xB0, 108, 127, 3500); u.midi(0xB0, 108, 0, 1000);
    check(S(u).show === 1, `${v} HOME over MIDI (CC 108) held 3.5 s: SHOW`, S(u).flags);
    if (v === "2.0") shot(u, "show-entered");
    const w0 = fw(u), song0 = S(u).song;
    // every toggle and its indicator
    cc(u, 28);
    check(S(u).latch === 1 && lit(u).includes("ARP"), `${v} SHOW LATCH (CC 28): STATE bit 3 and the ARP light full`, { f: S(u).flags, lit: lit(u) });
    cc(u, 28);
    check(S(u).latch === 0 && !lit(u).includes("ARP") && dim(u).includes("ARP"), `${v} SHOW LATCH off: ARP back to dim`, { lit: lit(u), dim: dim(u) });
    u.midi(0xB0, 30, 127, 300);
    check(((S(u).flags >> 4) & 1) && lit(u).includes("FX"), `${v} SHOW PUNCH held: STATE bit 4 and the FX light full`, { f: S(u).flags, lit: lit(u) });
    u.midi(0xB0, 30, 0, 300);
    u.midi(0xB0, 85, 127, 300);
    check(((S(u).flags >> 5) & 1) && lit(u).includes("SEL"), `${v} SHOW DROP held: STATE bit 5 and the SEL light full`, { f: S(u).flags, lit: lit(u) });
    if (v === "2.0") shot(u, "show-drop");
    u.midi(0xB0, 85, 0, 300);
    const h0 = u.hash([0, 160, 240, 180]);
    cc(u, 29);
    if (v === "2.0") {
      check(S(u).drumsMuted === 1 && u.hash([0, 160, 240, 180]) !== h0, "2.0 SHOW DR MUTE (CC 29): STATE 23 and the STAGE drums row shows MUTED", S(u).drumsMuted);
      shot(u, "show-drmute");
      cc(u, 34);
      check(S(u).mute === 1, "2.0 SHOW ALL MUTE (CC 34): STATE bit 6", S(u).flags);
      shot(u, "show-allmute");
      cc(u, 34);
      cc(u, 21); cc(u, 20);
      check(S(u).drumsMuted === 0, "2.0 SHOW DR MUTE is momentary: back to the saved state after a song change (contract 2)", S(u).drumsMuted);
    } else {
      check(S(u).mute === 1, "1.4.2 SHOW CC 29 (MUTE): STATE bit 6", S(u).flags);
      cc(u, 29); cc(u, 21); cc(u, 20);
    }
    // END indicator while playing (press PLAY over MIDI)
    press(u, 112, 1500);
    const he = u.hash();
    cc(u, 31, 300);
    const he2 = u.hash();
    if (v === "2.0") shot(u, "show-end-armed");
    check(he !== he2, `${v} SHOW END (CC 31) while playing: the screen shows it (> END)`, [he, he2]);
    cc(u, 31, 300);
    press(u, 112, 1000);
    // the remote's buttons in SHOW: SAVE (CC 109), EDIT (106), GLO (107): nothing written, the set unchanged
    const st = u.state();
    press(u, 109, 1500); press(u, 109, 1500);
    check(S(u).show === 1 && S(u).song === st[4], `${v} SHOW SAVE twice over MIDI (CC 109): still SHOW, same song`, S(u));
    if (v === "2.0") shot(u, "show-save-remote");
    u.midi(0xB0, 109, 127, 2500); u.midi(0xB0, 109, 0, 800);
    check(S(u).show === 1, `${v} SHOW SAVE held 2.5 s over MIDI: still SHOW`, S(u).flags);
    press(u, 107, 1500);
    note(`${v} SHOW GLO over MIDI: screen ${M.screen(u)}, song ${S(u).song + 1}`);
    press(u, 108, 1500);
    press(u, 106, 1500);
    note(`${v} SHOW EDIT over MIDI: screen ${M.screen(u)}, song ${S(u).song + 1}`);
    press(u, 108, 1500);
    // the knobs and the effects in SHOW: allowed, momentary
    u.midi(0xB0, 3, 20); u.midi(0xB0, 9, 90, 500);
    // PC in SHOW (PC OFF: nothing)
    u.midi(0xC0, 4, 0, 800);
    note(`${v} SHOW PC 4 (PC OFF): song ${S(u).song + 1}`);
    // keys and pedals pressed hard: SND+, STOP, TAP
    cc(u, 27); cc(u, 80); for (let i = 0; i < 4; i++) cc(u, 24, 450);
    const w1 = fw(u);
    check(w1 === w0, `${v} SHOW: every pedal and remote action above wrote nothing to the flash`, w1 - w0);
    // back to rehearsal: HOME over MIDI
    while (S(u).show === 1 && M.screen(u) !== "SHOW STAGE" && M.screen(u) !== "STAGE") press(u, 108, 1000);
    u.midi(0xB0, 108, 127, 3500); u.midi(0xB0, 108, 0, 1500);
    check(S(u).show === 0, `${v} HOME over MIDI held 3.5 s again: rehearsal`, { f: S(u).flags, sc: M.screen(u) });
    if (v === "2.0") shot(u, "show-left");
    check(!M.unsaved(u), `${v} back in rehearsal: the song is not marked unsaved by SHOW's actions`);
    if (v === "2.0") check(S(u).drumsMuted === 0 && S(u).mute === 0 && S(u).latch === 0, "2.0 back in rehearsal: no mute, no LATCH left over", S(u));
    // HOME held over MIDI 6 s (past 5 s): no switch
    u.midi(0xB0, 108, 127, 6000); u.midi(0xB0, 108, 0, 1500);
    check(S(u).show === 0, `${v} HOME over MIDI held 6 s (past the 5 s self-release): no switch to SHOW`, S(u).flags);
    // rehearsal: DR MUTE marks the song unsaved (saved with the song), SHOW did not
    if (v === "2.0") {
      cc(u, 29);
      check(M.unsaved(u), "2.0 rehearsal DR MUTE: the song marked unsaved (saved with the song, contract 2)");
      cc(u, 29);
    }
  }
  E.done("qa-v20-midi-show");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
