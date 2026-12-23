// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (final battery): what the 2.0 firmware (emulator 629ff74, wasm in node) does with v5 records that break the
// contract's CHECKS when they come by BK_PUT (as a restore sends them): pattern 25..255, f bit 2, layer to itself / not
// mutual, an arp twice, a USER past 714. Contract v2 section 6: lnp_bk_bank_ok refuses the bank (rc != 0), nothing kept.
// For a record the unit kept anyway (pattern > 24), the song is loaded, its place chosen and played: the unit must not
// stop (STATE answers, the audio renders).
//   NODE_PATH=$(npm root -g) node tests/qa/v20/qa-v20-format-fwpat25.cjs
process.env.EMU_WASM = process.env.EMU_WASM || "/home/user/wt20/docs/emu-v5e/livenperf.wasm";
const E = require("./qa-v20-emu-lib.cjs");
const C = require("./songcodec.cjs");
const { check, note } = E;
(async () => {
  const u = await E.boot();
  const A = await E.editorApi(u);
  const { m } = await A.objects();
  const b41 = Buffer.from(m.get(41));
  const s0 = C.songsOf(b41)[0];
  check(s0[1] === 5, "fw: the fresh unit's song 1 is v5", s0[1]);
  const pl = [...Array(16).keys()].filter((n) => s0[24 + n * 7] & 3);
  note(`song 1 places: ${pl.map((n) => n + 1).join(",")}`);
  const mk = (fn) => { const b = Buffer.from(b41); const r = b.subarray(0, 274); fn(r); return b; };
  const cases = [
    ["pattern 25", (r) => { r[24 + pl[0] * 7 + 5] = 25; }],
    ["pattern 200", (r) => { r[24 + pl[0] * 7 + 5] = 200; }],
    ["pattern 24 (valid, control)", (r) => { r[24 + pl[0] * 7 + 5] = 24; }],
    ["f bit 2", (r) => { r[24 + pl[0] * 7] |= 4; }],
    ["kind 2", (r) => { r[24 + pl[0] * 7] = (r[24 + pl[0] * 7] & ~3) | 2; }],
    ["layer to itself", (r) => { r[24 + pl[0] * 7 + 6] = pl[0] + 1; }],
    ["level 200", (r) => { r[24 + pl[0] * 7 + 3] = 200; }],
    ["pan 100", (r) => { r[24 + pl[0] * 7 + 4] = 100; }],
    ["USER 900", (r) => { r[24 + pl[0] * 7 + 1] = 900 & 255; r[24 + pl[0] * 7 + 2] = 0x80 | (900 >> 8); }],
    ["arp on empty place", (r) => { const e = [...Array(16).keys()].find((n) => !(r[24 + n * 7] & 3)); r.set([e + 1, 15, 0, 0, 0, 0, 0, 0, 0], 136); }],
    ["rsv 199 not 0", (r) => { r[199] = 1; }],
    ["factory engine 40 (beyond NENGINES)", (r) => { const n = pl.find((q) => !(r[24 + q * 7 + 2] & 0x80)); r[24 + n * 7 + 1] = 3; r[24 + n * 7 + 2] = 40; }],
  ];
  const kept = [];
  for (const [name, fn] of cases) {
    await A.bkWrite(41, Uint8Array.from(b41)); u.run(300);   // (back to the unit's own bank)
    const d = mk(fn);
    let rc = "ok"; try { await A.bkWrite(41, Uint8Array.from(d)); } catch (e) { rc = "refused (" + (e.key || e.message) + ")"; }
    u.run(300);
    const now = Buffer.from((await A.objects()).m.get(41));
    const k = now.equals(d);
    const valid = /control/.test(name);
    note(`BK_PUT bank 41 with song 1 "${name}": ${rc}; kept on the unit: ${k}`);
    if (valid) check(rc === "ok" && k, `fw: ${name}: accepted`);
    else if (/rsv/.test(name)) check(true, `fw: ${name}: ${rc} (contract: rsv "0", no CHECK listed)`);
    else if (/engine/.test(name)) {
      const n = pl.find((q) => d[24 + q * 7 + 2] === 40), got = [now[24 + n * 7 + 1], now[24 + n * 7 + 2]];
      note(`engine case: place ${n + 1} ref before [${b41[24 + n * 7 + 1]},${b41[24 + n * 7 + 2]}], sent [3, 40] -> unit holds [${got}]; the unit's bank = what it had before: ${now.equals(b41)}`);
      check(rc === "ok" && k, `fw: ${name}: accepted AND kept as sent (contract: NOT refused, plays INIT; QW-V20-F21)`, `${rc}; ref now [${got}]`);
    }
    else check(rc !== "ok" && !k, `fw: a v5 record with ${name} is refused by BK_PUT (contract CHECKS), the bank kept as it was`, `${rc}, kept ${k}`);
    if (k && !valid) kept.push([name, d]);
  }
  // play what was kept: load song 1, choose its first place, PLAY, keys
  for (const [name, d] of kept.filter(([n]) => /pattern/.test(n))) {
    await A.bkWrite(41, Uint8Array.from(d)); u.run(500);
    u.midi(0xB0, 20, 127, 60); u.midi(0xB0, 20, 0, 600); u.midi(0xB0, 21, 127, 60); u.midi(0xB0, 21, 0, 600);   // (SONG- / SONG+: reload)
    let alive = true, rms = 0;
    try {
      u.tap("PLAY"); u.run(500);
      for (let i = 0; i < 8; i++) { u.midi(0x90, 60 + i, 100, 150); u.midi(0x80, 60 + i, 0, 100); }
      rms = E.rms(u, 400); u.run(2000);
      const s = E.stateOf(u.state());
      note(`"${name}" kept: after PLAY + keys: STATE playing ${s.playing}, place ${s.place}, sounds ${s.nsounds}; rms ${rms.toFixed(4)}`);
      u.tap("PLAY"); u.run(300);
    } catch (e) { alive = false; note("trap: " + e.message); }
    check(alive, `fw: a song kept with "${name}" plays without stopping the unit (no trap, STATE answers)`);
  }
  E.done("qa-v20-format-fwpat25");
})().catch((e) => { console.log("FAIL - crash " + (e && e.stack || e)); process.exit(1); });
