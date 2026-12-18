// QA (no product code), FINAL 2.0 MIDI battery, part 1: the pedal map (GLO 7 PEDAL MAP) as a footswitch board sends it
// (an M-VAVE Chocolate Plus or any 4-switch pedal: momentary CC 127/0, CC "toggle" 127 then 0, 127 only, PC per
// switch, NOTE), LEARN, PC on/off; build 629ff74 (EMU_WASM, default docs/emu-v5e) and 1.4.2 side by side where the
// action exists there. Evidence: STATE (cmd 99), STATS voices, LCD PNG.
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-midi-pedal.cjs
// Factory map (lnp_song.c 928-931): SONG-/+ 20/21, PART-/+ 22/23, TAP 24, PART# 25, SND-/+ 26/27, LATCH 28, DR MUTE 29,
// PUNCH 30, END 31, DROP 85, STOP 80, ALL MUTE OFF; all on the PEDAL channel (SAME = CTRL = PLAY = ch 1).
// The Chocolate Plus's own factory messages are not in the manual nor the firmware: the modes below are the ones such
// pedals offer (the real unit: NO PROBADO).
const M = require("./qa-v20-midi-lib.cjs");
const { E, S, cc, voices } = M, { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const shot = (u, n) => u.png(SH + "/final-m-" + n + ".png");
const W14 = E.WASM14;
const act = (u, a) => { u.knob("K1", -16); if (a) u.knob("K1", a); };   // GLO 7 KNOB 1: action a (0 SONG- .. 14 ALL MUTE)

(async () => {
  // ------------------------------------------------------------ 1. every factory action, momentary CC 127 / 0, ch 1
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    const u = await M.bootSet({ wasm });
    let s = S(u);
    check(s.song === 0 && u.state()[3] === 6, `${v}: a 6-song set, song 1 loaded`, s.song);
    cc(u, 21); check(S(u).song === 1, `${v} SONG+ (CC 21): song 2`, S(u).song);
    cc(u, 21); cc(u, 20); check(S(u).song === 1, `${v} SONG+ then SONG- (CC 20): song 2`, S(u).song);
    cc(u, 23); check(S(u).song === 2, `${v} PART+ (CC 23, parts hidden): as SONG+`, S(u).song);
    cc(u, 22); check(S(u).song === 1, `${v} PART- (CC 22): as SONG-`, S(u).song);
    u.midi(0xB0, 25, 4, 700);
    check(S(u).song === 4, `${v} PART# (CC 25 value 4, no release sent): set place 5`, S(u).song);
    u.midi(0xB0, 25, 127, 60); const p127 = S(u).song; u.midi(0xB0, 25, 0, 700);
    note(`${v} PART# as a momentary pedal (127 then 0): after 127 song ${p127 + 1}, after the release (0) song ${S(u).song + 1}`);
    u.midi(0xB0, 25, 4, 700); u.midi(0xB0, 25, 0, 700);
    check(S(u).song === 0, `${v} PART# (CC 25 value 0): set place 1`, S(u).song);
    // TAP: 4 presses 500 ms apart -> 120 BPM
    for (let i = 0; i < 4; i++) { u.midi(0xB0, 24, 127, 60); u.midi(0xB0, 24, 0, 440); }
    u.run(300);
    check(Math.abs(S(u).bpm - 120) <= 1, `${v} TAP (CC 24) x4 at 500 ms: 120 BPM`, S(u).bpm);
    if (v === "2.0") {
      const p0 = S(u).place;
      cc(u, 27); check(S(u).place !== p0, "2.0 SND+ (CC 27): the next sound of the list", [p0, S(u).place]);
      cc(u, 26); check(S(u).place === p0, "2.0 SND- (CC 26): back", S(u).place);
    } else {
      const t0 = S(u).track;
      cc(u, 27); note(`1.4.2 CC 27 (SND+ there: the track's next sound): track ${t0} -> ${S(u).track}`);
      cc(u, 26);
    }
    cc(u, 28); s = S(u);
    check(s.latch === 1, `${v} LATCH (CC 28): STATE flags bit 3`, s.flags);
    if (v === "2.0") shot(u, "pedal-latch-on");
    cc(u, 28); check(S(u).latch === 0, `${v} LATCH again: off`, S(u).flags);
    cc(u, 29); s = S(u);
    if (v === "2.0") {
      check(s.drumsMuted === 1 && s.mute === 0, "2.0 DR MUTE (CC 29): the drums' mute (STATE 23), master untouched", s);
      shot(u, "pedal-drmute-on");
      cc(u, 29); check(S(u).drumsMuted === 0, "2.0 DR MUTE again: drums on", S(u).drumsMuted);
    } else {
      check(s.mute === 1, "1.4.2 CC 29 (MUTE there): the master MUTE (flags bit 6)", s.flags);
      cc(u, 29); check(S(u).mute === 0, "1.4.2 CC 29 again: master back", S(u).flags);
    }
    // PUNCH held
    u.midi(0xB0, 30, 127, 300); s = S(u);
    check(((s.flags >> 4) & 1) === 1, `${v} PUNCH (CC 30) held: STATE flags bit 4 on`, s.flags);
    if (v === "2.0") shot(u, "pedal-punch-held");
    u.midi(0xB0, 30, 0, 300);
    check(((S(u).flags >> 4) & 1) === 0, `${v} PUNCH released: off`, S(u).flags);
    // END needs the music: stopped it says END: NOT PLAYING
    u.tap("PLAY"); u.run(1500);
    check(S(u).playing === 1, `${v} PLAY: playing`, S(u).flags);
    // DROP held while playing
    u.midi(0xB0, 85, 127, 300);
    check(((S(u).flags >> 5) & 1) === 1, `${v} DROP (CC 85) held: STATE flags bit 5 on`, S(u).flags);
    if (v === "2.0") shot(u, "pedal-drop-held");
    u.midi(0xB0, 85, 0, 100);
    const dropHeld = (S(u).flags >> 5) & 1;
    u.run(4200);   // (a bar at 120 BPM: 2 s; up to two)
    check(((S(u).flags >> 5) & 1) === 0, `${v} DROP released: the drums back by the next 1 (flags bit 5 off)`, { justAfter: dropHeld, later: S(u).flags });
    cc(u, 31, 200);
    if (v === "2.0") shot(u, "pedal-end-armed");
    u.run(5000);
    check(S(u).playing === 0, `${v} END (CC 31) while playing: stops on the next 1`, S(u).flags);
    u.tap("PLAY"); u.run(1000);
    cc(u, 31, 200); cc(u, 31, 200); u.run(5000);
    check(S(u).playing === 1, `${v} END twice: cancelled, still playing`, S(u).flags);
    u.tap("PLAY"); u.run(800);
    // STOP (CC 80): 2.0 only (STOP ▶); on 1.4.2 CC 80 is nothing
    if (v === "2.0") {
      u.keyDown(7); u.run(300); cc(u, 27);
      const ring0 = S(u).ringPlaces.length;
      cc(u, 80);
      check(ring0 >= 1 && S(u).ringPlaces.length === 0, "2.0 STOP (CC 80): the ringing sound let go", { ring0, after: S(u).ringPlaces });
      u.keyUp(7);
    } else {
      const s0 = u.state().join(); cc(u, 80);
      note("1.4.2 CC 80: state " + (u.state().join() === s0 ? "unchanged" : "changed"));
    }
  }
  // ------------------------------------------------------------ 2. ALL MUTE (2.0, OFF from the factory): mapped by the knob
  {
    const u = await M.bootSet();
    cc(u, 34);
    check(S(u).mute === 0, "2.0 ALL MUTE factory OFF: CC 34 does nothing", S(u).flags);
    M.glo(u, 7); act(u, 14); u.knob("K2", 1);
    shot(u, "pedal-allmute-c34");
    M.home(u);
    cc(u, 34); let s = S(u);
    check(s.mute === 1 && s.drumsMuted === 0, "2.0 ALL MUTE on CC 34 (knob from OFF: 20 + 14): master MUTE (flags bit 6)", s);
    shot(u, "pedal-allmute-on");
    u.keyDown(12); u.run(200); const r = E.rms(u, 200); u.keyUp(12);
    check(r < 0.002, "2.0 ALL MUTE: nothing heard from the keys", r.toFixed(4));
    cc(u, 34); check(S(u).mute === 0, "2.0 ALL MUTE again: back", S(u).flags);
  }
  // ------------------------------------------------------------ 3. the pedal's way of sending
  for (const wasm of [W14]) {
    const u = await M.bootSet({ wasm }), gaps = {};
    for (const g of [100, 120, 130, 140, 150, 170]) {
      const s0 = S(u).song, c = s0 >= 3 ? 20 : 21;
      u.midi(0xB0, c, 127, 5); u.midi(0xB0, c, 0, g - 5); u.midi(0xB0, c, 127, 5); u.midi(0xB0, c, 0, 700);
      gaps[g] = Math.abs(S(u).song - s0);
    }
    note("1.4.2: two presses N ms apart -> steps: " + JSON.stringify(gaps));
  }
  {
    const u = await M.bootSet();
    // 127 only (each a press, 150 ms guard)
    u.midi(0xB0, 21, 127, 400); u.midi(0xB0, 21, 127, 700);
    check(S(u).song === 2, "a pedal that sends 127 only: each press a SONG+ (2 presses 400 ms apart: song 3)", S(u).song);
    // a bounce: 127, 0, 127 within 100 ms -> one press
    u.midi(0xB0, 20, 127, 30); u.midi(0xB0, 20, 0, 30); u.midi(0xB0, 20, 127, 30); u.midi(0xB0, 20, 0, 700);
    check(S(u).song === 1, "LNP_PED_DEB: 127 0 127 within 60 ms is one SONG- (song 2)", S(u).song);
    // 140 ms apart (inside 150 ms): one; 170 ms: two
    const gaps = {};
    for (const g of [60, 100, 120, 130, 140, 150, 170, 200]) {
      const s0 = S(u).song, c = s0 >= 3 ? 20 : 21;
      u.midi(0xB0, c, 127, 5); u.midi(0xB0, c, 0, g - 5); u.midi(0xB0, c, 127, 5); u.midi(0xB0, c, 0, 700);
      gaps[g] = Math.abs(S(u).song - s0);
    }
    note("two presses N ms apart -> steps: " + JSON.stringify(gaps));
    check(gaps[60] === 1 && gaps[100] === 1 && gaps[200] === 2, "LNP_PED_DEB 150 ms: presses 60 / 100 ms apart = 1 step, 200 ms apart = 2", gaps);
    check(gaps[120] === 1 && gaps[130] === 1, "LNP_PED_DEB 150 ms: presses 120-130 ms apart = 1 step (inside the guard)", gaps);
    note("(140 ms apart counts as 2 presses: the guard is timed when the main loop takes each press, ~10-15 ms jitter; 1.4.2 the same, see above)");
    u.midi(0xB0, 25, 1, 700);   // (song 2)
    // "toggle" pedal: 127 one press, 0 the next -> SONG+ every other press (as the manual says)
    u.midi(0xB0, 21, 127, 600); u.midi(0xB0, 21, 0, 600); u.midi(0xB0, 21, 127, 600); u.midi(0xB0, 21, 0, 700);
    check(S(u).song === 3, "a toggle pedal (127, 0, 127, 0): SONG+ on every other press only (song 3), as the manual says", S(u).song);
    // a value between: 100 / 0 (a pedal that sends 100): a threshold crossed is a press
    u.midi(0xB0, 20, 0, 300); u.midi(0xB0, 20, 100, 60); u.midi(0xB0, 20, 0, 700);
    check(S(u).song === 2, "a pedal that sends 100 / 0: a press (SONG-)", S(u).song);
    // a knob on a pedal CC (values sweeping 10..120): never a press
    const k0 = S(u).song;
    for (let x = 10; x <= 120; x += 10) u.midi(0xB0, 21, x, 30);
    u.run(800);
    check(S(u).song === k0, "a knob sweeping CC 21 (10..120 in 30 ms steps): no SONG+ (QA MIDI M1 kept)", S(u).song);
  }
  // ------------------------------------------------------------ 4. Program Change (a Chocolate in PC mode: PC 0..3)
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    const u = await M.bootSet({ wasm });
    u.midi(0xC0, 2, 0, 800);
    check(S(u).song === 0, `${v} PC 2 with PC OFF (factory): nothing`, S(u).song);
    M.glo(u, 5); u.knob("K1", 1); M.home(u);
    u.midi(0xC0, 2, 0, 800);
    check(S(u).song === 2, `${v} PC ON (GLO 5 KNOB 1 SONG): PC 2 = song 3`, S(u).song);
    u.midi(0xC0, 3, 0, 800); u.midi(0xC0, 0, 0, 800);
    check(S(u).song === 0, `${v} PC 3 then PC 0: song 1`, S(u).song);
    u.midi(0xC0, 9, 0, 800);
    check(S(u).song === 0, `${v} PC 9 (no such song in a 6-song set): stays`, S(u).song);
    if (v === "2.0") shot(u, "pedal-pc-nosuch");
    u.keyDown(9); u.run(200); u.midi(0xC0, 1, 0, 300);
    const vo = voices(u); u.keyUp(9); u.run(1500);
    check(S(u).song === 1, `${v} PC while a key is held: the song changes`, S(u).song);
    if (v === "2.0") check(voices(u) === 0, `${v} PC while a key is held, key released: no note left hanging (1.5 s, the release tail)`, voices(u));
    note(`${v}: voices right after a PC with a key held: ${vo}`);
    // PC on the PLAY channel when PEDAL has its own: ignored
    M.glo(u, 4); u.knob("K3", 2); M.home(u);   // PEDAL: SAME -> CH 1 -> CH 2
    u.midi(0xC0, 3, 0, 800);
    const onPlay = S(u).song;
    u.midi(0xC1, 3, 0, 800);
    check(onPlay === 1 && S(u).song === 3, `${v} PEDAL CH 2: PC on ch 1 ignored, PC 3 on ch 2 = song 4`, { onPlay, now: S(u).song });
  }
  // ------------------------------------------------------------ 5. LEARN (GLO 7, KNOB 1 the action, SAVE, the pedal)
  {
    const u = await M.bootSet();
    M.glo(u, 7); act(u, 1);                       // SONG+
    u.tap("SAVE"); u.midi(0xB0, 90, 127, 60); u.midi(0xB0, 90, 0, 400);
    shot(u, "pedal-learn-c90");
    M.home(u);
    cc(u, 90);
    check(S(u).song === 1, "LEARN SONG+ = CC 90: CC 90 steps the song", S(u).song);
    cc(u, 21);
    check(S(u).song === 1, "after LEARN: the old CC 21 does nothing", S(u).song);
    // LEARN a CC another action has (CC 80 STOP): it moves, STOP loses it
    M.glo(u, 7); act(u, 1); u.tap("SAVE"); u.midi(0xB0, 80, 127, 60); u.midi(0xB0, 80, 0, 400);
    shot(u, "pedal-learn-c80-from-stop");
    M.home(u); cc(u, 80);
    check(S(u).song === 2, "LEARN SONG+ = CC 80 (STOP's): CC 80 now SONG+ (STOP let go, as the manual says)", S(u).song);
    // a reserved CC (64, sustain): refused (LEARN still waits: SAVE turns it off before leaving, see M1 below)
    M.glo(u, 7); act(u, 1); u.tap("SAVE"); u.midi(0xB0, 64, 127, 60); u.midi(0xB0, 64, 0, 400);
    shot(u, "pedal-learn-c64-refused");
    u.tap("SAVE"); M.home(u);
    let s0 = S(u).song; cc(u, 64); const s64 = S(u).song; cc(u, 80);
    check(s64 === s0 && S(u).song === s0 + 1, "LEARN CC 64: refused (RESERVED: NOT ALLOWED), CC 80 still SONG+", { s0, s64, now: S(u).song });
    // a remote's code (CC 116, KNOB 1) on the same channel: refused
    M.glo(u, 7); act(u, 1); u.tap("SAVE"); u.midi(0xB0, 116, 127, 60); u.midi(0xB0, 116, 0, 400);
    shot(u, "pedal-learn-c116-used");
    u.tap("SAVE"); M.home(u);
    s0 = S(u).song; cc(u, 80);
    check(S(u).song === s0 + 1, "LEARN CC 116 (the remote's KNOB 1): refused (USED BY KNOB 1), CC 80 still SONG+", { s0, now: S(u).song });
    // a NOTE on the PLAY channel: PLAYS:SAVE, SAVE again takes it; then the note steps the song and plays nothing
    M.glo(u, 7); act(u, 0); u.tap("SAVE"); u.midi(0x90, 36, 100, 60); u.midi(0x80, 36, 0, 400);
    shot(u, "pedal-learn-n36-ask");
    u.tap("SAVE"); u.run(400);
    shot(u, "pedal-learn-n36-taken");
    M.home(u);
    s0 = S(u).song;
    u.midi(0x90, 36, 100, 60); const vn = voices(u); u.midi(0x80, 36, 0, 700);
    check(S(u).song === s0 - 1 && vn === 0, "LEARN SONG- = NOTE 36 (PLAYS:SAVE, SAVE again): the note steps the song back, no sound", { s0, song: S(u).song, vn });
    // LEARN cancelled with SAVE: nothing taken
    M.glo(u, 7); act(u, 2); u.tap("SAVE"); u.tap("SAVE"); u.midi(0xB0, 95, 127, 60); u.midi(0xB0, 95, 0, 400);
    M.home(u); const before = S(u).song; cc(u, 95);
    check(S(u).song === before, "LEARN cancelled (SAVE twice): CC 95 maps to nothing", S(u).song);
    // kept after a reboot
    u.run(3000);
    const r = await E.boot({ nor: u.nor().slice(), settle: 4000 });
    for (let i = 0; i < 3 && !(S(r).level === 0 && S(r).page === 127); i++) { r.tap("HOME"); r.run(800); }
    const r0 = S(r).song; cc(r, 80);
    check(S(r).song === r0 + 1, "after a reboot: CC 80 still SONG+ (map kept with the setlist)", { r0, now: S(r).song });
  }
  // ------------------------------------------------------------ 6. QW-V20-M1: LEARN left armed when GLO 7 is left with HOME
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    const u = await M.bootSet({ wasm });
    M.glo(u, 7); act(u, 1); u.tap("SAVE"); u.run(300);      // LEARN for SONG+ armed (PRESS), no pedal pressed
    u.tap("HOME"); u.run(1500);
    const where = M.screen(u);
    const d0 = S(u);
    cc(u, 29);                                                 // the DR MUTE pedal (1.4.2: MUTE), on STAGE
    const d1 = S(u);
    if (v === "2.0") shot(u, "m1-learn-armed-on-stage");
    cc(u, 21); const d2 = S(u);
    cc(u, 29); const d3 = S(u);
    check(where === "STAGE" && (d1.drumsMuted === 1 || d1.mute === 1), `QW-V20-M1 ${v}: LEARN armed on GLO 7, HOME to STAGE, the DR MUTE pedal (CC 29) mutes the drums`, { where, d1: [d1.drumsMuted, d1.mute], d2song: d2.song, d3: [d3.drumsMuted, d3.mute, d3.song] });
    check(d3.song === d0.song + 1 && d2.song === d0.song, `(M1 ${v}) evidence: CC 29 was LEARNED as SONG+ on STAGE (LEARNED on screen), CC 21 dead after, CC 29 now steps the song`, { d0: d0.song, d2: d2.song, d3: d3.song });
  }
  E.done("qa-v20-midi-pedal");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
