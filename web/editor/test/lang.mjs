// SPDX-License-Identifier: GPL-3.0-only
// The loaded language (2.5, cmd 102) against the simulated unit, and lang/ against its index.   node web/editor/test/lang.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { makeMockDevice } from "../js/mock.js";
import { Link } from "../js/proto.js";
import { langHeader, langInfo, langSend, langErase } from "../js/lang.js";
import { LANG_STR } from "../js/i18n-lang.js";
const file = (f) => new Uint8Array(readFileSync(new URL("../lang/" + f, import.meta.url))), index = JSON.parse(readFileSync(new URL("../lang/index.json", import.meta.url)));
function unit(opts = { kits: true }) {
  const m = makeMockDevice({ latency: 0, ...opts }), l = new Link((b) => m.send(b)); m.onmessage = (b) => l.receive(b);
  return { m, rq: (r, o = {}) => l.request(r, { ...o, timeout: Math.min(o.timeout || 60, 60) }) };
}
let n = 0; const test = async (name, f) => { await f(); n++; console.log("ok - " + name); };
await test("lang/: every file is good and its index says its code and its texts", () => { for (const x of index) { const f = langHeader(file(x.file)); assert.equal(f.code, x.code); assert.equal(f.texts.toString(16).toUpperCase().padStart(8, "0"), x.texts); } });
await test("the words: the same ones in both languages", () => assert.deepEqual(Object.keys(LANG_STR.en), Object.keys(LANG_STR.es)));
await test("a 2.4: no reply, null", async () => assert.equal(await langInfo(unit({}).rq), null));
await test("sent, read back, replaced, removed", async () => {
  const u = unit(); assert.equal((await langInfo(u.rq)).state, 0);
  for (const x of index) { const b = file(x.file), p = []; u.m.lang.texts = parseInt(x.texts, 16); const d = await langSend(u.rq, b, (v) => p.push(v)); assert.deepEqual([d.state, d.chosen, d.code, d.len, d.madeFor], [1, true, x.code, b.length, d.texts]); assert.deepEqual(u.m.lang.file, b); assert.equal(p.at(-1), 1); }
  await langErase(u.rq); assert.equal((await langInfo(u.rq)).state, 0);
});
await test("playing or in SHOW: refused, the one there stays", async () => {
  const u = unit(); await langSend(u.rq, file("es.lnplang"));
  for (const [k, key] of [["playing", "playing"], ["show", "showMode"]]) {
    u.m[k] = true; await assert.rejects(langSend(u.rq, file("fr.lnplang")), (e) => e.key === key && !e.gone); await assert.rejects(langErase(u.rq), (e) => e.key === key); u.m[k] = false;
    assert.equal((await langInfo(u.rq)).code, "es");
  }
});
await test("PLAY pressed half way: said, and that the one there is gone", async () => {
  const u = unit(); await langSend(u.rq, file("es.lnplang"));
  await assert.rejects(langSend(u.rq, file("fr.lnplang"), (v) => { if (v > 0.5) u.m.playing = true; }), (e) => e.key === "playing" && e.gone); assert.equal((await langInfo(u.rq)).state, 0);
});
await test("a reply lost: from BEGIN again, and it ends well", async () => { const u = unit(); u.m.langDrop = 20; assert.equal((await langSend(u.rq, file("de.lnplang"))).code, "de"); });
await test("a damaged file: refused before anything is sent", async () => {
  const u = unit(), b = file("es.lnplang"); b[5000] ^= 1; await assert.rejects(langSend(u.rq, b), (e) => e.key === "lgBadFile"); assert.ok(!u.m.log.includes(102));
  for (const x of [new Uint8Array(0), new Uint8Array(300), file("es.lnplang").subarray(0, 9000)]) assert.throws(() => langHeader(x));
});
console.log(`lang: ${n} tests OK`);
