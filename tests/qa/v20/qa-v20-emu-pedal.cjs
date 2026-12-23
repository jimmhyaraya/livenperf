// QA (no product code): 2.0 emulator build 0ab5938 (re-run on Core 4a96c59 = emu-2.0-91791f1 with EMU_WASM), the pedal / remote MIDI map and GLO > PLAYER CH, in node on the
// firmware itself (docs/emu-v5/livenperf.wasm). Evidence: STATE (cmd 99, 28 bytes), STATS voices, the LCD (PNG).
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-emu-pedal.cjs        (QA_SHOTS=dir for the screens)
// Defaults on a fresh unit: PEDAL CH SAME (= PLAY ch 1); DRUMS (action 10) CC 29, LATCH CC 28, SND-/SND+ CC 26/27,
// STOP CC 86, MUTE (action 15, the master) OFF.
const E = require("./qa-v20-emu-lib.cjs");
const { check, note } = E;
const SH = process.env.QA_SHOTS || "/mnt/project-files/livenperf/qa/editor-web/capturas";
const cc = (u, c, ms = 700) => { u.midi(0xB0, c, 127, 60); u.midi(0xB0, c, 0, ms); };
const S = (u) => E.stateOf(u.state());
// the "▶" ringing mark in the 4 visible list rows (x 218-228, rows of 22 px from y 68)
const ringMarks = (u) => [0, 1, 2, 3].filter((r) => u.count([218, 70 + r * 22, 228, 86 + r * 22], (R, G, B) => G > 160 && R < 120) > 12);
const STOP_CC = +(process.env.STOP_CC || 80);   // b59bbde: STOP moved from CC 86 to 80 (E1)
const unsaved = (u) => u.red([196, 0, 220, 14]) > 4;   // (the red square left of the battery)
const voices = (u) => E.statsOf(u.stats()).voices;

(async () => {
  // ---------------------------------------------------------------- 1. DRUMS (action 10, CC 29) = the drums' mute
  {
    const u = await E.boot();
    let s = S(u);
    check(s.len === 28 && s.drumsMuted === 0 && s.mute === 0, "fresh: STATE 28 bytes, drums on, master not muted", s);
    cc(u, 29);
    s = S(u);
    check(s.drumsMuted === 1, "pedal DRUMS (CC 29): STATE byte 23 drums muted = 1", s.drumsMuted);
    check(s.mute === 0, "pedal DRUMS: the master MUTE (flags bit 6) untouched", s.flags);
    u.png(SH + "/v20e-pedal-drums-muted.png");
    check(unsaved(u), "rehearsal: the drums' mute marks the song unsaved (contract: saved with the song)");
    cc(u, 29);
    s = S(u);
    check(s.drumsMuted === 0 && !unsaved(u), "pedal DRUMS again: drums back on, the unsaved mark goes", s.drumsMuted);
    // sound still plays while the drums are muted (the drums' mute is not the sound's)
    cc(u, 29); u.keyDown(12); u.run(200);
    check(voices(u) >= 1, "drums muted: the keys still play the chosen sound", voices(u));
    u.keyUp(12); cc(u, 29);
    // ------------------------------------------------------------ 2. MUTE (action 15) = the master; via GLO > PEDAL MAP
    u.tap("GLO"); u.knob("PRESETS", 6); u.knob("K1", 14);
    u.png(SH + "/v20e-pedal-map-mute-off.png");
    u.knob("K2", 1);                                   // (from OFF: its factory CC, 20 + 14 = 34)
    u.png(SH + "/v20e-pedal-map-mute-c34.png");
    u.tap("HOME"); u.run(2500);
    cc(u, 34);
    s = S(u);
    check(s.mute === 1, "pedal action 15 MUTE (CC 34): STATE flags bit 6 MUTE on (the master)", s.flags);
    check(s.drumsMuted === 0, "pedal action 15: the drums' mute untouched", s.drumsMuted);
    u.png(SH + "/v20e-pedal-master-muted.png");
    u.keyDown(12); u.run(200); const r = E.rms(u, 200); u.keyUp(12);
    check(r < 0.002, "master MUTE: nothing heard from the keys", r.toFixed(4));
    cc(u, 34);
    check(S(u).mute === 0, "pedal action 15 again: master back on", S(u).flags);
    // LEARN on action 15, then reboot: the code is kept (setlist ext[5] = code ^ 0x80)
    u.tap("GLO"); u.knob("PRESETS", 6); u.knob("K1", 14); u.tap("SAVE");
    cc(u, 90); u.tap("HOME"); u.run(2500);
    cc(u, 90);
    check(S(u).mute === 1, "LEARN action 15 with CC 90, then CC 90: master MUTE on", S(u).flags);
    cc(u, 90);
    const A = await E.editorApi(u);
    const it = (await A.bkList()).find((x) => x.id === 40), so = await A.bkRead(it);
    check(so[3764 + 5] === (90 ^ 0x80), "setlist object 40: ext[5] = 90 ^ 0x80 (patch 0003)", so[3764 + 5]);
    check(so[3764 + 7] >= 0x80 || so[3764 + 7] === 0 || so[3764 + 7] === 86, "setlist ext[7] (STOP): the default (no CC written)", so[3764 + 7]);
    u.run(2000);
    const v = await E.boot({ nor: u.nor().slice(), welcome: false });
    cc(v, 90);
    check(S(v).mute === 1, "after a reboot: CC 90 still the master MUTE", S(v).flags);
  }
  // ---------------------------------------------------------------- 3. STOP (CC 86) and the ▶ mark; SND- / SND+
  {
    const u = await E.boot();
    u.keyDown(7); u.run(300); u.knob("PRESETS", 1);       // TINE EP held, STAGE EP chosen
    let s = S(u);
    check(s.place === 1 && s.ringPlaces.join() === "0", "a held note, the next sound chosen: place 1 chosen, place 0 ringing (STATE 24)", s);
    check(ringMarks(u).join() === "0", "STAGE: the ▶ mark on the ringing sound's row (row 1)", ringMarks(u));
    u.png(SH + "/v20e-stop-ringing.png");
    cc(u, STOP_CC);
    s = S(u);
    check(s.ringPlaces.length === 0, `pedal STOP (CC ${STOP_CC})`+": nothing ringing in STATE", s.ringPlaces);
    check(ringMarks(u).length === 0, "pedal STOP: the ▶ mark gone", ringMarks(u));
    u.png(SH + "/v20e-stop-stopped.png");
    check(s.place === 1, "pedal STOP: the chosen sound stays chosen", s.place);
    u.keyUp(7);
    // STOP with LATCH: the chosen sound's LATCH
    cc(u, 28);
    check(S(u).latch === 1, "pedal LATCH (CC 28): STATE flags LATCH on", S(u).flags);
    u.keyDown(9); u.run(200); u.keyUp(9); u.run(200);
    cc(u, STOP_CC);
    check(S(u).latch === 1, "STOP lets go the OTHER sounds only: the chosen sound's LATCH stays on (contract 2: not the chosen one)", `latch ${S(u).latch}`);
    // SND- / SND+ (CC 26 / 27): the list, stops at the ends
    const p0 = S(u).place;
    cc(u, 27); check(S(u).place === p0 + 1, "pedal SND+ (CC 27): the next sound", S(u).place);
    cc(u, 26); cc(u, 26); check(S(u).place === p0 - 1, "pedal SND- twice: back past it", S(u).place);
    cc(u, 26); cc(u, 26);
    check(S(u).place === 0, "pedal SND- at the first: stays on place 0", S(u).place);
    // the remote map's PAGES default CC 86 = STOP's default CC 86, both on the SAME channel
    u.tap("GLO"); u.knob("PRESETS", 7); u.knob("K1", 21);
    u.png(SH + "/v20e-remote-pages-c86.png");
    u.tap("HOME"); u.run(2500);
    const was = S(u).place;
    u.midi(0xB0, 86, 64, 100); u.midi(0xB0, 86, 70, 700);   // (the remote's PAGES, ABS: a turn)
    check(S(u).place !== was, "QW-V20-E1 remote PAGES (default CC 86) turns the pages / sounds on STAGE (STOP's pedal default is CC 86 too: the remote's PAGES never gets it)", `place ${was} -> ${S(u).place}`);
  }
  {   // control: the same CC 86 turn reaches the remote's PAGES once the pedals are on another channel
    const u = await E.boot();
    u.tap("GLO"); u.knob("PRESETS", 3); u.knob("K3", 2); u.tap("HOME"); u.run(2500);
    u.midi(0xB0, 86, 64, 100); u.midi(0xB0, 86, 70, 700);
    check(S(u).place === 1, "control: PEDAL CH 2, then CC 86 on ch 1 = the remote's PAGES: the next sound (so E1 is the default map's clash)", S(u).place);
  }
  {   // STOP while a LATCHed sound rings
    const u = await E.boot();
    cc(u, 28); u.keyDown(7); u.run(300); u.keyUp(7); u.run(300); u.knob("PRESETS", 1);
    check(S(u).ringPlaces.join() === "0" && S(u).latch === 1, "LATCH on, place 0 latched, place 1 chosen: place 0 rings", S(u));
    cc(u, STOP_CC);
    const s = S(u);
    check(s.ringPlaces.length === 0, "STOP: the latched place 0 let go", s.ringPlaces);
    check(s.latch === 0, "design (QW-V20-E3 kept): STOP lets go every ringing sound and turns LATCH off (STATE flags bit 3 = 0)", `flags ${s.flags} latch ${s.latch}`);
    u.keyDown(9); u.run(300); u.keyUp(9); u.run(800);
    check(voices(u) === 0, "design (E3): after STOP a key on the chosen sound is not latched (voices 0 after release)", voices(u));
    u.png(SH + "/v20e-stop-latch.png");
  }
  // ---------------------------------------------------------------- 4. automatic voice assignment (C2)
  {
    const u = await E.boot();
    const keys = [7, 9, 11, 12, 14];
    const tr = [];
    for (let i = 0; i < 4; i++) { u.keyDown(keys[i]); u.run(300); u.knob("PRESETS", 1); const s = S(u); tr.push({ place: s.place, trk: s.track, ring: s.ringPlaces.join(",") }); }
    note("held notes: " + JSON.stringify(tr));
    check(tr[0].ring === "0" && tr[1].ring === "0,1" && tr[2].ring === "1,2" && tr[3].ring === "2,3",
      "C2 held: 3 players; the 4th sound cuts the oldest (0), the previous ones keep ringing", JSON.stringify(tr));
    check(new Set(tr.slice(0, 3).map((x) => x.trk)).size === 3, "C2 held: a free player each time while one is free (P1, P2, P3)", tr.map((x) => x.trk));
    u.png(SH + "/v20e-c2-held.png");
    for (const k of keys) u.keyUp(k);
    // the drums are never cut: PLAY, then four sounds held
    u.tap("PLAY"); u.run(1500);
    for (let i = 0; i < 4; i++) { u.keyDown(keys[i]); u.run(300); u.knob("PRESETS", 1); }
    check(u.playing() && S(u).playing === 1, "C2: the groove keeps playing while 4 sounds take the players (drums never cut)", S(u).flags);
    u.tap("PLAY"); for (const k of keys) u.keyUp(k);
  }
  {
    const u = await E.boot();
    cc(u, 28);
    const keys = [7, 9, 11, 12], tr = [];
    for (let i = 0; i < 4; i++) {
      u.keyDown(keys[i]); u.run(300); u.keyUp(keys[i]); u.run(500);
      tr.push({ place: S(u).place, voices: voices(u) });
      u.knob("PRESETS", 1);
    }
    const s = S(u);
    note("LATCH: " + JSON.stringify(tr) + " ring " + s.ringPlaces);
    // design (QW-V20-E2 kept, coordinator): LATCH is tied to the player that had it: the first sound stays latched and
    // rings; the sounds chosen after it are not latched (their notes stop on release)
    check(tr.every((x) => x.voices === 1) || (tr[3].voices <= 2 && tr.slice(0, 3).every((x) => x.voices === 1)), "design (QW-V20-E2 kept): LATCH tied to the player: only the first sound's note stays latched (voices 1 after each release)", JSON.stringify(tr));
    check(s.ringPlaces.join() === "0", "design (QW-V20-E2 kept): after 4 sounds in turn only the first (latched) rings", s.ringPlaces);
    u.run(1500); check(voices(u) === 1, "design (E2): 1.5 s later one voice (the latched note of sound 1)", voices(u));
    u.png(SH + "/v20e-c2-latch.png");
  }
  // ---------------------------------------------------------------- 5. GLO > PLAYER CH (P1-P3, DR)
  {
    const u = await E.boot();
    u.tap("GLO"); u.knob("PRESETS", 5);
    u.png(SH + "/v20e-glo-player-ch.png");
    check(S(u).page !== 127, "GLO 6/11 PLAYER CH opens (P1 P2 P3 DR)", S(u).page);
    u.knob("PRESETS", -2); u.knob("K4", 1); u.tap("HOME"); u.run(2500);   // MIDI CHANNELS: MULTI ON
    // place 0 held on P1, place 1 chosen -> P2: a note on P2's channel (2) plays place 1, P3's (3) nothing
    u.keyDown(7); u.run(300); u.knob("PRESETS", 1); u.keyUp(7); u.run(1500);
    const t = S(u).track;
    const probe = (ch) => { u.run(1500); u.ex.web_midi(0x90 | ch, 72, 100); u.run(60); const v = voices(u); u.ex.web_midi(0x80 | ch, 72, 0); u.run(300); return v; };
    const v2 = probe(1), v3 = probe(2), v1 = probe(0);
    note(`chosen place 1 on player ${t + 1}; voices: ch2 ${v2}, ch3 ${v3}, ch1 ${v1}`);
    check(t === 1 && v2 >= 1, "design (QW-V20-E16 kept): MULTI ON by player: a note on P2's channel (2) plays the sound player 2 holds (the chosen one here)", { t, v2 });
    check(v3 === 0, "design (QW-V20-E16 kept): MULTI ON: P3's channel (3) with nothing on player 3: silent", v3);
    check(v1 >= 1, "PLAY channel (1): the keys' channel plays the chosen sound", v1);
    // which sound a channel plays depends on where the core put it: choose place 2 with nothing held -> its player
    u.knob("PRESETS", 1); u.run(500);
    note(`place 2 chosen with nothing held: player ${S(u).track + 1}`);
  }
  E.done("qa-v20-emu-pedal");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
