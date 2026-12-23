// SPDX-License-Identifier: GPL-3.0-only
// The loaded language (cmd 102) against the 2.5 firmware itself (the emulator's wasm), with the files of lang/.
//   node langemu.mjs livenperf.wasm
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { LANG, langHeader, langInfo, langSend, langErase } from "../js/lang.js";
import { Store } from "../js/store.js";
import { makeUnits } from "./emu-unit.mjs";
if (!process.argv[2]) { console.error("langemu: livenperf.wasm of a 2.5 is needed"); process.exit(2); }
const unit = await makeUnits(process.argv[2]), lang = (f) => new URL("../lang/" + f, import.meta.url), file = (f) => new Uint8Array(readFileSync(lang(f))), index = JSON.parse(readFileSync(lang("index.json")));
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const hex = (v) => v.toString(16).toUpperCase().padStart(8, "0");

const texts = hex((await langInfo((await unit()).rq)).texts), mine = index.filter((x) => x.texts === texts);   // (the files made for this version: lang/ has those of the ones before too)
assert.equal(mine.length, 6, "lang/ has the six languages for this unit's texts"); const fileOf = (code) => file(mine.find((x) => x.code === code).file);
await t("a unit as it comes: no language", async () => { const i = await langInfo((await unit()).rq); console.log("     texts", hex(i.texts), "room", i.room, "files", [...new Set(index.map((x) => x.texts))].join()); assert.equal(i.state, 0); assert.ok(index.every((x) => file(x.file).length <= i.room)); });
await t("each file of lang/: sent, shown at once, read back, there after a reboot; the last one removed", async () => {
  let u = await unit();
  for (const x of mine) {
    const b = file(x.file), f = langHeader(b), d = await langSend(u.rq, b); assert.deepEqual([d.state, d.chosen, d.code, d.len, d.crc], [1, true, x.code, b.length, f.crc]);
    u = await u.reboot(); const r = await langInfo(u.rq); assert.deepEqual([r.state, r.chosen, r.code, r.crc], [1, true, x.code, f.crc]);
  }
  await langErase(u.rq); assert.equal((await langInfo(u.rq)).state, 0); u = await u.reboot(); assert.equal((await langInfo(u.rq)).state, 0);
});
await t("cut at the start, in the middle and before the end, with a reboot: English, never half a language; sent again it is there", async () => {
  const b = fileOf("fr"), all = Math.ceil((b.length - 256) / 256) + 2;
  for (const at of [1, 2, all >> 1, all - 1]) {
    let u = await unit(); await langSend(u.rq, fileOf("es")); let k = 0;
    await assert.rejects(langSend((r, o) => { if (r[0] === LANG.CMD && k++ >= at) throw new Error("cut"); return u.rq(r, o); }, b), (e) => e.gone);
    u = await u.reboot(); assert.notEqual((await langInfo(u.rq)).state, 1, "cut " + at); assert.equal((await langSend(u.rq, b)).code, "fr");
  }
});
await t("playing: refused, the one there stays; started half way: said that it is gone", async () => {
  const u = await unit(); u.play = (on) => { if (!!u.ex.web_playing() !== on) { u.ex.web_buttons(1 << 10); u.run(80); u.ex.web_buttons(0); u.run(300); } };   // (PLAY / STOP)
  await langSend(u.rq, fileOf("es")); u.play(true); assert.ok(u.ex.web_playing());
  await assert.rejects(langSend(u.rq, fileOf("de")), (e) => e.key === "playing" && !e.gone); await assert.rejects(langErase(u.rq), (e) => e.key === "playing"); u.play(false); assert.equal((await langInfo(u.rq)).code, "es");
  await assert.rejects(langSend(u.rq, fileOf("de"), (v) => { if (v > 0.5 && !u.ex.web_playing()) u.play(true); }), (e) => e.key === "playing" && e.gone); u.play(false); assert.notEqual((await langInfo(u.rq)).state, 1);
});
await t("a set read before the language was loaded, then edited and sent: not asked, and the language stays chosen", async () => {
  const u = await unit(), st = new Store(); await st.read(u.rq); await langSend(u.rq, fileOf("es")); u.run(1500);
  st.setobj.ped[1] = 44; const ids = await st.send(u.rq); assert.deepEqual(ids, [40]); const i = await langInfo((await u.reboot()).rq); assert.deepEqual([i.state, i.chosen, i.code], [1, true, "es"]);
});
console.log(`langemu: ${n} tests OK`);
