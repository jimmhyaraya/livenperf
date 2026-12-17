// QA (no product code), FINAL 2.0 MIDI battery, part 2: a generic MIDI keyboard / controller on the 2.0 emulator
// (build 629ff74, EMU_WASM; default docs/emu-v5e) against 1.4.2: notes on PLAY, the remote's factory CCs (FILTER SPACE
// DUST PUNCH 3/9/14/15, KNOB 1-4 116-119, PAGES LEVELS ALGO 86-88, the buttons 102-115), STOP 80 vs PAGES 86, the
// channels (GLO 4 PLAY / CTRL / PEDAL / MULTI, GLO 6 PLAYER CH P1-P3 + DR), LAST IN (GLO 4) with MULTI off / on, the
// channels nobody has (ignored). Evidence: STATE (cmd 99), STATS voices, the audio's RMS, LCD PNG.
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-midi-generic.cjs
const M = require("./qa-v20-midi-lib.cjs");
const { E, S, cc, voices } = M, { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const shot = (u, n) => u.png(SH + "/final-m-" + n + ".png");
const W14 = E.WASM14;
const fx = (u) => u.state().slice(14, 18);
// a note on channel ch (0-based): the sound heard (RMS while held), then released (vel 0 note-on when off0)
function probe(u, ch, n = 64, off0 = false) {
  u.ex.web_midi(0x90 | ch, n, 110); const r = E.rms(u, 250);
  if (off0) u.ex.web_midi(0x90 | ch, n, 0); else u.ex.web_midi(0x80 | ch, n, 0);
  u.run(2500); return r;
}

(async () => {
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    // ---------------------------------------------------------- 1. notes on PLAY (ch 1); note-off and note-on vel 0
    // (a fresh unit: the fixture set's songs are near silent on purpose, RMS 0.002)
    {
      const u = await E.boot({ wasm });
      const r1 = probe(u, 0);
      check(r1 > 0.01, `${v} a note on ch 1 (PLAY): heard`, r1.toFixed(4));
      check(E.rms(u, 200) < 0.0005, `${v} note-off (0x80): silent after the tail`, E.rms(u, 200).toFixed(5));
      const r0 = probe(u, 0, 64, true);
      check(r0 > 0.01 && E.rms(u, 200) < 0.0005, `${v} note-on velocity 0 as note-off: heard, then silent`, [r0.toFixed(4), E.rms(u, 200).toFixed(5)]);
      // a chord, released by vel-0 note-ons
      for (const n of [60, 64, 67]) u.ex.web_midi(0x90, n, 100);
      u.run(300); const vc = v === "2.0" ? voices(u) : 3;
      for (const n of [60, 64, 67]) u.ex.web_midi(0x90, n, 0);
      u.run(2500);
      check(vc === 3 && E.rms(u, 200) < 0.0005, `${v} a 3-note chord, released by vel-0 note-ons: 3 voices, then silent`, vc);
      // channels nobody has (MULTI OFF): 2, 3, 5, 16 ignored; 10 plays the drums (DR 10)
      for (const ch of [1, 2, 4, 15]) {
        const r = probe(u, ch);
        check(r < 0.0005, `${v} MULTI OFF: a note on ch ${ch + 1} ignored (silent)`, r.toFixed(5));
      }
      const rd = probe(u, 9, 36);
      note(`${v} ch 10 (DR) note 36 with MULTI OFF: rms ${rd.toFixed(4)} (GLO 4 says "CH 10 DRUMS, OTHERS IGNORED")`);
      if (v === "2.0") check(rd > 0.003, "2.0 MULTI OFF: ch 10 (DR's channel) plays the drums, as GLO 4 says (E20/E24)", rd.toFixed(4));
      // CC / PC / bend on an ignored channel: nothing changes
      const st0 = u.state().join();
      u.midi(0xB4, 3, 10); u.midi(0xB4, 21, 127); u.midi(0xB4, 21, 0); u.midi(0xB4, 112, 127); u.midi(0xB4, 112, 0);
      u.midi(0xC4, 3); u.midi(0xE4, 0, 127, 600);
      check(u.state().join() === st0, `${v} ch 5: CC 3, CC 21 (SONG+), CC 112 (PLAY), PC 3, pitch bend: nothing changes`, u.state().join());
    }
    // ---------------------------------------------------------- 2. the remote's factory CCs (CTRL SAME = ch 1)
    {
      const u = await M.bootSet({ wasm });
      u.midi(0xB0, 3, 20); u.midi(0xB0, 9, 90); u.midi(0xB0, 14, 50); u.midi(0xB0, 15, 40, 600);
      const f = fx(u);
      check(f[0] === 20 && f[1] === 90 && f[2] === 50, `${v} FILTER / SPACE / DUST (CC 3 / 9 / 14): STATE 14-16 = 20 / 90 / 50`, f);
      check(f[3] > 0, `${v} PUNCH effect (CC 15 value 40): STATE 17 the effect picked`, f[3]);
      if (v === "2.0") shot(u, "generic-fx-cc");
      u.midi(0xB0, 3, 64, 400);
      const p0 = S(u).place, t0 = S(u).track;
      u.midi(0xB0, 86, 64, 100); u.midi(0xB0, 86, 72, 700);
      const p1 = S(u).place, t1 = S(u).track;
      if (v === "2.0") check(p1 > p0, "2.0 PAGES (CC 86) turned up: the next sound(s) on STAGE", [p0, p1]);
      else note(`1.4.2 PAGES (CC 86): track ${t0} -> ${t1}`);
      // STOP (CC 80) vs PAGES (CC 86): no clash (E1 fixed)
      cc(u, 80);
      if (v === "2.0") check(S(u).place === p1, "2.0 CC 80 (STOP ▶): the chosen sound stays (not PAGES)", S(u).place);
      const b0 = S(u).bpm;
      u.midi(0xB0, 88, 64, 100); u.midi(0xB0, 88, 70, 700);
      if (v === "2.0") check(S(u).bpm !== b0, "2.0 ALGO (CC 88): the tempo turns on STAGE (contract 3: ALGORITHM = tempo)", [b0, S(u).bpm]);
      else note(`1.4.2 ALGO (CC 88) on STAGE: BPM ${b0} -> ${S(u).bpm} (2.0 changed ALGORITHM to the tempo: by design)`);
      // KNOB 1 (CC 116) on STAGE = FILTER
      const k0 = u.state()[14];
      for (let x = 64; x >= 20; x -= 4) u.midi(0xB0, 116, x, 40);
      u.run(400);
      check(u.state()[14] !== k0, `${v} KNOB 1 (CC 116) on STAGE: the FILTER moves`, [k0, u.state()[14]]);
      const k2 = u.state()[15];
      for (let x = 0; x <= 60; x += 4) u.midi(0xB0, 117, x, 40);
      u.run(400);
      check(u.state()[15] !== k2, `${v} KNOB 2 (CC 117) on STAGE: SPACE moves`, [k2, u.state()[15]]);
      // the buttons: PLAY (CC 112), GLO (CC 107), HOME (CC 108)
      u.midi(0xB0, 112, 127, 100); u.midi(0xB0, 112, 0, 1000);
      check(S(u).playing === 1, `${v} CC 112 (PLAY button) pressed and released: playing`, S(u).flags);
      u.midi(0xB0, 112, 127, 100); u.midi(0xB0, 112, 0, 1000);
      check(S(u).playing === 0, `${v} CC 112 again: stopped`, S(u).flags);
      u.midi(0xB0, 107, 127, 100); u.midi(0xB0, 107, 0, 800);
      check(M.screen(u) !== "STAGE", `${v} CC 107 (GLO button): GLO opens`, M.screen(u));
      u.midi(0xB0, 108, 127, 100); u.midi(0xB0, 108, 0, 1500);
      check(M.screen(u) === "STAGE", `${v} CC 108 (HOME button): back to STAGE`, M.screen(u));
      // a button held over MIDI and never released: let go by itself after 5 s
      u.midi(0xB0, 112, 127, 6000);
      const pl = S(u).playing;
      u.midi(0xB0, 112, 0, 800);
      note(`${v} CC 112 held (never released) 6 s: playing ${pl}; released after: playing ${S(u).playing}`);
      if (S(u).playing) { u.midi(0xB0, 112, 127, 100); u.midi(0xB0, 112, 0, 800); }
    }
    // ---------------------------------------------------------- 3. GLO 4 channels: PLAY 2, CTRL 3, PEDAL 4; OFF
    {
      const u = await E.boot({ wasm });
      M.glo(u, 4); u.knob("K1", 1); u.knob("K2", 3); u.knob("K3", 4);   // PLAY 1->2; CTRL SAME->1->2->3; PEDAL SAME->1->2->3->4
      if (v === "2.0") shot(u, "generic-glo4-2-3-4");
      M.home(u);
      const a = probe(u, 0), b = probe(u, 1);
      check(a < 0.0005 && b > 0.01, `${v} PLAY ch 2: a note on ch 1 ignored, on ch 2 heard`, [a.toFixed(5), b.toFixed(4)]);
      u.midi(0xB0, 3, 10, 400); const c1 = u.state()[14]; u.midi(0xB2, 3, 30, 400); const c3 = u.state()[14];
      check(c1 === 64 && c3 === 30, `${v} CTRL ch 3: FILTER CC 3 on ch 1 ignored, on ch 3 taken`, [c1, c3]);
      cc(u, 28, 700, 0); const s1 = S(u).latch; cc(u, 28, 700, 2); const s3 = S(u).latch; cc(u, 28, 700, 3); const s4 = S(u).latch;
      check(s1 === 0 && s3 === 0 && s4 === 1, `${v} PEDAL ch 4: LATCH (CC 28) on ch 1 and 3 ignored, on ch 4 taken`, [s1, s3, s4]);
      cc(u, 28, 700, 3);
      // PLAY OFF: no channel plays
      M.glo(u, 4); u.knob("K1", -5); M.home(u);
      const off = [0, 1, 2].map((ch) => probe(u, ch));
      check(off.every((r) => r < 0.0005), `${v} PLAY OFF: notes on ch 1-3 all ignored`, off.map((r) => r.toFixed(5)));
      // CTRL OFF: the remote dead; PEDAL stays (its own channel)
      M.glo(u, 4); u.knob("K2", -5); M.home(u);
      const fb = u.state()[14];
      u.midi(0xB2, 3, 90, 400); u.midi(0xB0, 3, 90, 400);
      check(u.state()[14] === fb, `${v} CTRL OFF: CC 3 on ch 3 (its old channel) and ch 1 ignored`, [fb, u.state()[14]]);
      cc(u, 28, 700, 3);
      check(S(u).latch === 1, `${v} CTRL OFF, PEDAL ch 4: the pedal still works (LATCH)`, S(u).flags);
    }
  }
  // ------------------------------------------------------------ 4. MULTI ON (2.0: by player P1-P3, DR) and LAST IN (GLO 4)
  {
    const u = await E.boot();
    M.glo(u, 4);
    shot(u, "lastin-none");
    u.midi(0xB0, 21, 127, 60); u.midi(0xB0, 21, 0, 400);
    M.glo(u, 4); shot(u, "lastin-c21-songplus");
    u.midi(0x90, 60, 100, 100); u.midi(0x80, 60, 0, 400); shot(u, "lastin-n60-keys");
    u.midi(0xB4, 74, 100, 400); shot(u, "lastin-c74-ch5-ignored");
    u.midi(0x99, 36, 100, 100); u.midi(0x89, 36, 0, 400); shot(u, "lastin-n36-ch10-drums");
    u.midi(0xB0, 116, 70, 400); shot(u, "lastin-c116-knob1");
    u.midi(0xC0, 3, 0, 400); shot(u, "lastin-pc-off");
    u.midi(0x91, 60, 100, 100); u.midi(0x81, 60, 0, 400); shot(u, "lastin-n60-ch2-multioff");
    const h0 = u.hash([0, 90, 240, 110]);
    u.midi(0x80, 61, 0, 400);
    check(u.hash([0, 90, 240, 110]) === h0, "LAST IN: a note-off does not overwrite it (LNP_MIN_REC skips 0x80 / vel 0)");
    u.knob("K4", 1); u.run(500);
    shot(u, "lastin-multi-on-before");
    u.midi(0x91, 60, 100, 100); u.midi(0x81, 60, 0, 400); shot(u, "lastin-n60-ch2-multion");
    u.midi(0x96, 60, 100, 100); u.midi(0x86, 60, 0, 400); shot(u, "lastin-n60-ch7-multion");
    M.home(u);
    // MULTI ON: P1 = ch 1 (shared with PLAY), P2 = 2, P3 = 3; the chosen sound's player plays on PLAY
    u.keyDown(7); u.run(300); u.knob("PRESETS", 1); u.keyUp(7); u.run(1500);
    const t = S(u).track;
    const r2 = probe(u, 1), r3 = probe(u, 2), r7 = probe(u, 6);
    note(`MULTI ON, chosen sound on player ${t + 1}: rms ch2 ${r2.toFixed(4)} ch3 ${r3.toFixed(4)} ch7 ${r7.toFixed(5)}`);
    check(r7 < 0.0005, "MULTI ON: a channel no player has (7) ignored", r7.toFixed(5));
    check(r2 > 0.01 || r3 > 0.01, "MULTI ON: a player's own channel (P2 2 / P3 3) plays the sound that player holds", [r2.toFixed(4), r3.toFixed(4)]);
    // DR on its own channel 10 with MULTI ON
    const rd = probe(u, 9, 36);
    check(rd > 0.003, "MULTI ON: ch 10 (DR) plays the drums", rd.toFixed(4));
    // GLO 6: P2 to 5; a note on 5 plays, on 2 not any more
    M.glo(u, 6); u.knob("K2", 3); shot(u, "glo6-p2-moved"); M.home(u);   // (2 -> 4 -> 5 -> 6: 3 is P3's, skipped)
    const n6 = probe(u, 5), n2 = probe(u, 1);
    note(`GLO 6 P2 = 6 (KNOB 2 +3, CH 3 = P3 skipped): rms ch6 ${n6.toFixed(4)} ch2 ${n2.toFixed(5)}`);
    check(n6 > 0.01 && n2 < 0.0005, "GLO 6 P2 moved to 6: ch 6 plays player 2's sound, ch 2 no longer", [n6.toFixed(4), n2.toFixed(5)]);
    // GLO 6 skips PLAY / CTRL / PEDAL's channel 1 except P1's own factory 1
    M.glo(u, 6); u.knob("K3", -5); u.run(300); shot(u, "glo6-p3-down");
    M.home(u);
  }
  // ------------------------------------------------------------ 5. QW-V20-M2: CC 7 / CC 10 from a keyboard mark the song unsaved
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    const res = {};
    for (const c of [1, 7, 10, 11, 64, 74]) {
      const u = await M.bootSet({ wasm });
      u.midi(0xB0, c, 100, 1500);
      res[c] = M.unsaved(u) ? "UNSAVED" : "-";
      if (c === 7) {
        if (v === "2.0") u.png(SH + "/final-m-m2-cc7-unsaved.png");
        cc(u, 21); res.songAfterPedal = S(u).song + 1;
        if (v === "2.0") u.png(SH + "/final-m-m2-cc7-songplus-held.png");
      }
    }
    note(`${v} one CC on the PLAY channel (value 100), rehearsal: ${JSON.stringify(res)}`);
    check(res[7] === "-" && res[10] === "-", `QW-V20-M2 ${v}: a keyboard's CC 7 (volume) / CC 10 (pan) on the PLAY channel does not mark the rehearsal song unsaved (as 1.4.2)`, res);
    check(res.songAfterPedal === 2, `QW-V20-M2 ${v}: after that CC 7, the SONG+ pedal steps the song at once (no NOT SAVED: AGAIN TO GO)`, res.songAfterPedal);
  }
  E.done("qa-v20-midi-generic");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
