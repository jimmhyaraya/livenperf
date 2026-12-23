// QA (no product code), FINAL 2.0 MIDI battery, part 4: the stream. (a) the TRS parser (firmware/src/midi_uart.c um_byte
// of origin/claude/v20-sounds, compiled on the host with gcc, the emulator's web_midi takes whole messages): running
// status, note-off as velocity 0, realtime inside a message, SysEx cancelling running status; (b) on the emulator
// (build 629ff74; 1.4.2 to compare): the pedal burst filter (LNP_BURST 20 ms), releases kept, a preset-change dump, SysEx
// (the editor's INFO / BK_LIST / STATE) interleaved with held notes (no note left hanging), the editor-reply echo rule
// (1.4.5: our own reply echoed back within 250 ms is not answered). MIDI out / clock: the emulator exports no MIDI out.
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-midi-stream.cjs
const fs = require("node:fs"), path = require("node:path"), { execSync } = require("node:child_process");
const M = require("./qa-v20-midi-lib.cjs");
const { E, S, cc, voices } = M, { check, note } = E;
const W14 = E.WASM14;
const REPO = "/home/user/livenperf", BR = "origin/claude/v20-sounds";

function parserHarness() {
  const d = path.join(M.TMP, "uart"); fs.mkdirSync(d + "/src", { recursive: true }); fs.mkdirSync(d + "/hal", { recursive: true });
  for (const f of ["src/midi_uart.c", "hal/fm1_uart.h", "hal/fm1_cc.h"])
    fs.writeFileSync(path.join(d, f), execSync(`git -C ${REPO} show ${BR}:firmware/${f}`));
  fs.writeFileSync(d + "/src/h.c", `#include <stdint.h>
#include <stdio.h>
#define RING_PUBLISH() ((void)0)
#define MQ 64u
static volatile uint32_t midi_in_q[MQ], mi_w, mi_r; static volatile uint8_t midi_in_lost;
#include "midi_uart.c"
int main(int argc, char **argv) { unsigned b; for (int i = 1; i < argc; i++) { sscanf(argv[i], "%x", &b); um_byte(b); }
  while (mi_r != mi_w) { uint32_t p = midi_in_q[mi_r++ % MQ]; printf("%02X %02X %02X\\n", (p >> 8) & 255, (p >> 16) & 255, (p >> 24) & 255); } return 0; }
`);
  execSync(`gcc -w -O1 -o ${d}/h ${d}/src/h.c`);
  return (hex) => execSync(`${d}/h ${hex}`).toString().trim().split("\n").filter(Boolean);
}

(async () => {
  // ------------------------------------------------------------ (a) the TRS parser
  {
    let P = null;
    try { P = parserHarness(); } catch (e) { check(false, "the TRS parser harness builds (gcc)", String(e.message).slice(0, 200)); }
    if (P) {
      let o = P("90 3C 64 3E 64 3C 00 3E 00");
      check(o.join("|") === "90 3C 64|90 3E 64|90 3C 00|90 3E 00", "TRS running status: 90 3C 64, 3E 64, 3C 00, 3E 00 -> 4 note-ons (2 of them velocity 0 = note-offs)", o);
      o = P("B0 15 7F 15 00 15 7F 15 00");
      check(o.join("|") === "B0 15 7F|B0 15 00|B0 15 7F|B0 15 00", "TRS running status: a pedal's CC 21 127 / 0 twice, one status byte", o);
      o = P("90 3C F8 64 3E 64");
      check(o.join("|") === "F8 00 00|90 3C 64|90 3E 64", "TRS: a clock byte (F8) inside a note: queued, the note and running status kept", o);
      o = P("C0 01 02 03");
      check(o.join("|") === "C0 01 00|C0 02 00|C0 03 00", "TRS running status: C0 01 02 03 -> PC 1, 2, 3", o);
      o = P("90 3C 64 F0 7D 46 4C 01 F7 3C 00");
      check(o.join("|") === "90 3C 64", "TRS: SysEx cancels running status (MIDI 1.0): a note-off sent without its status after a SysEx is dropped", o);
      note("  (a sender that leans on running status across a SysEx would leave a note hanging; MIDI 1.0 says the status must be sent again)");
      o = P("3C 64 90 3C 64");
      check(o.join("|") === "90 3C 64", "TRS: data bytes before any status: dropped", o);
    }
  }
  for (const wasm of [process.env.EMU_WASM, W14]) {
    const v = wasm === W14 ? "1.4.2" : "2.0";
    // ---------------------------------------------------------- (b) the burst filter
    {
      const u = await M.bootSet({ wasm });
      // two mapped codes within 20 ms: both dropped
      u.ex.web_midi(0xB0, 21, 127); u.run(5); u.ex.web_midi(0xB0, 28, 127); u.run(5);
      u.ex.web_midi(0xB0, 21, 0); u.ex.web_midi(0xB0, 28, 0); u.run(800);
      check(S(u).song === 0 && S(u).latch === 0, `${v} burst: SONG+ and LATCH within 10 ms: both ignored`, S(u));
      if (v === "2.0") u.png("/mnt/project-files/livenperf/qa/editor-web/capturas/final-m-burst-ignored.png");
      // music's CCs never cancel: expression (11) and sustain (64) around a press
      let s0 = S(u).song;
      u.ex.web_midi(0xB0, 11, 90); u.run(3); u.ex.web_midi(0xB0, 64, 127); u.run(3); u.ex.web_midi(0xB0, 21, 127); u.run(3); u.ex.web_midi(0xB0, 11, 95); u.run(5); u.ex.web_midi(0xB0, 21, 0); u.ex.web_midi(0xB0, 64, 0); u.run(800);
      check(S(u).song === s0 + 1, `${v} a press with expression (CC 11) and sustain (CC 64) around it: applied`, [s0, S(u).song]);
      // a note on the same channel never cancels
      s0 = S(u).song;
      u.ex.web_midi(0x90, 60, 100); u.run(3); u.ex.web_midi(0xB0, 21, 127); u.run(5); u.ex.web_midi(0xB0, 21, 0); u.run(300); u.ex.web_midi(0x90, 60, 0); u.run(600);
      check(S(u).song === s0 + 1, `${v} a press 3 ms after a note on the same channel: applied`, [s0, S(u).song]);
      // factory (PEDAL = PLAY = CTRL ch 1, shared): unmapped CCs near a press do not count (lnp_rshare, by design)
      s0 = S(u).song;
      u.ex.web_midi(0xB0, 70, 10); u.run(3); u.ex.web_midi(0xB0, 71, 10); u.run(3); u.ex.web_midi(0xB0, 20, 127); u.run(5); u.ex.web_midi(0xB0, 20, 0); u.run(800);
      check(S(u).song === s0 - 1, `${v} PEDAL shared with PLAY (factory): SONG- right after unmapped CCs 70, 71: applied (the unmapped rule is off on a shared channel)`, [s0, S(u).song]);
      // PEDAL on its own channel (16): a press right after two unmapped CCs of that channel is a burst
      M.glo(u, 4); u.knob("K3", 17); M.home(u);
      s0 = S(u).song;
      u.ex.web_midi(0xBF, 70, 10); u.run(3); u.ex.web_midi(0xBF, 71, 10); u.run(3); u.ex.web_midi(0xBF, 21, 127); u.run(5); u.ex.web_midi(0xBF, 21, 0); u.run(800);
      check(S(u).song === s0, `${v} PEDAL ch 16: SONG+ right after unmapped CCs 70, 71 of ch 16: ignored (burst)`, [s0, S(u).song]);
      u.ex.web_midi(0xBF, 21, 127); u.run(5); u.ex.web_midi(0xBF, 21, 0); u.run(800);
      check(S(u).song === s0 + 1, `${v} PEDAL ch 16: the same SONG+ alone: applied`, [s0, S(u).song]);
      M.glo(u, 4); u.knob("K3", -17); u.knob("K3", 1); M.home(u);   // (back to SAME)
      // a preset-change dump: PC + 7 CCs in 7 ms (PC ON): the PC applies, the pedal codes in it do not
      M.glo(u, 5); u.knob("K1", 1); M.home(u);
      u.ex.web_midi(0xC0, 4); for (const c of [20, 21, 28, 29, 70, 71, 72]) { u.ex.web_midi(0xB0, c, 127); u.run(1); }
      u.run(1000);
      let s = S(u);
      check(s.song === 4 && s.latch === 0 && (v === "1.4.2" ? s.mute === 0 : s.drumsMuted === 0), `${v} a preset dump (PC 4 + CC 20 21 28 29 70 71 72 in 7 ms): PC 4 = song 5, no pedal action`, s);
      for (const c of [20, 21, 28, 29, 70, 71, 72]) u.ex.web_midi(0xB0, c, 0);
      u.run(800);
      // QW-V20-M2: the same dump with CC 7 (volume) in it, as many keyboards send on a preset change
      u.ex.web_midi(0xC0, 1); for (const c of [20, 21, 7, 70]) { u.ex.web_midi(0xB0, c, 100); u.run(1); }
      u.run(1000);
      s = S(u);
      check(s.song === 1, `QW-V20-M2 ${v} a preset dump with CC 7 (volume) on the PLAY channel: PC 1 = song 2 at once`, { song: s.song, unsaved: M.unsaved(u) });
      for (const c of [20, 21, 7, 70]) u.ex.web_midi(0xB0, c, 0);
      u.run(800);
      if (S(u).song !== 1) { u.ex.web_midi(0xC0, 1); u.run(1000); }
      u.ex.web_midi(0xB0, 25, 4); u.run(800);
      // releases kept: DROP held, then its release inside a burst
      u.tap("PLAY"); u.run(1000);
      u.midi(0xB0, 85, 127, 400);
      const held = (S(u).flags >> 5) & 1;
      u.ex.web_midi(0xB0, 85, 0); u.run(2); u.ex.web_midi(0xB0, 21, 127); u.run(2); u.ex.web_midi(0xB0, 28, 127); u.run(5000);
      check(held === 1 && ((S(u).flags >> 5) & 1) === 0 && S(u).song === 4, `${v} DROP held, its release inside a burst (with SONG+ and LATCH): released, the presses dropped`, { held, f: S(u).flags, song: S(u).song });
      u.ex.web_midi(0xB0, 21, 0); u.ex.web_midi(0xB0, 28, 0);
      u.tap("PLAY"); u.run(800);
    }
    // ---------------------------------------------------------- (c) SysEx interleaved with held notes
    {
      const u = await E.boot({ wasm });
      const A = await E.editorApi(u);
      for (const n of [60, 64, 67]) u.ex.web_midi(0x90, n, 100);
      u.run(100);
      let ok = true;
      try { await A.info(); u.ex.web_midi(0x90, 72, 90); await A.bkList(); for (let i = 0; i < 20; i++) { u.state(); u.run(33); } } catch (e) { ok = false; note(String(e.message)); }
      const r1 = E.rms(u, 100);
      for (const n of [60, 64, 67, 72]) { u.ex.web_midi(0x80, n, 0); u.sx(A.P.frame(A.P.CMD.INFO, [])); }
      u.run(3000);
      const r2 = E.rms(u, 200);
      check(ok, `${v} INFO, BK_LIST and 20 STATE polls answered while 4 notes are held`);
      check(r1 > 0.01 && r2 < 0.0005, `${v} SysEx between the note-ons and between the note-offs: the notes sounded, none left hanging`, [r1.toFixed(4), r2.toFixed(5)]);
      if (v === "2.0") check(voices(u) === 0, "2.0 STATS voices 0 after", voices(u));
      // while playing: a BK_GET of the setlist (a long read) with notes
      u.tap("PLAY"); u.run(800);
      u.ex.web_midi(0x90, 62, 100);
      const it = (await A.bkList()).find((x) => x.id === 40); const so = await A.bkRead(it);
      u.ex.web_midi(0x90, 62, 0); u.run(3000);
      check(so.length > 1000 && u.playing(), `${v} playing: the setlist object read (${so.length} B) with a note held, the music goes on`, so.length);
      u.tap("PLAY"); u.run(3000);
      check(E.rms(u, 200) < 0.0005, `${v} after stop: silent (no hung note)`, E.rms(u, 200).toFixed(5));
    }
    // ---------------------------------------------------------- (d) the editor's reply echoed back
    {
      const u = await E.boot({ wasm });
      const A = await E.editorApi(u);
      const req = A.P.frame(A.P.CMD.INFO, []);
      const rep = u.sx(req);
      check(rep.length > 8, `${v} INFO answered`, rep.length);
      const echo = u.sx(rep);
      if (v === "2.0") check(echo.length === 0, "2.0 our own INFO reply echoed back at once (a port that loops): not answered (1.4.5 rule)", echo.length);
      else note(`1.4.2 our own INFO reply echoed back: ${echo.length ? "answered (" + echo.length + " B)" : "not answered"} (the rule came in 1.4.5)`);
      const rs = u.cmd(99, [0]); const e2 = u.sx(rs);
      if (v === "2.0") check(e2.length === 0, "2.0 a STATE reply echoed back: not answered", e2.length);
      // a loop: echo every reply 50 times; the unit stays quiet and well
      let n = 0, r = u.sx(req);
      for (let i = 0; i < 50 && r.length; i++) { r = u.sx(r); if (r.length) n++; }
      if (v === "2.0") check(n === 0, "2.0 a MIDI loop (every reply sent back, 50 turns): no reply storm", n);
      else note(`1.4.2 a MIDI loop: ${n} answers to echoes in 50 turns`);
      u.run(300);
      const after = u.sx(req);
      check(after.length > 8, `${v} after the loop, 300 ms later: a real INFO request answered`, after.length);
      u.ex.web_midi(0x90, 64, 100); const rr = E.rms(u, 200); u.ex.web_midi(0x80, 64, 0);
      check(rr > 0.01, `${v} after the loop: the keys still play`, rr.toFixed(4));
      // the same reply resent after 300 ms (not an echo any more): treated as a frame, not a hang
      u.run(300); const late = u.sx(rep);
      note(`${v} the INFO reply resent 300 ms later: ${late.length} B back`);
    }
  }
  note("MIDI out / thru / clock out: the emulator (web_* exports) has no MIDI out; firmware side NOT tested here (NO PROBADO)");
  E.done("qa-v20-midi-stream");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
