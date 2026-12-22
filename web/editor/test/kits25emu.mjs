// SPDX-License-Identifier: GPL-3.0-only
// The user kits (100) and the drum tunings (99) against the 2.5 firmware itself (the emulator's wasm), not the simulated unit: what the
// KITS page sends, read back, after a reboot, and cut at every write.   node kits25emu.mjs livenperf.wasm
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { Link, splitFrames, bkList, bkRead, bkWrite, readInfo } from "../js/proto.js";
import { Store } from "../js/store.js";
import { SONG_LAY, SONG5, LNP } from "../js/format.js";
import { KITS, TUNES, kitSlots, kitName, kitDrum, kitWithDrum, kitWithName, newKit, tuneRows, tuneBytes, tuneSig, tuningAt } from "../js/kits.js";
if (!process.argv[2]) { console.error("kits25emu: livenperf.wasm of a 2.5 is needed"); process.exit(2); }
const mod = await WebAssembly.compile(readFileSync(process.argv[2])), SZ = SONG_LAY[5].size;
async function unit(nor = null) {
  const imports = {}; for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
  const ex = (await WebAssembly.instantiate(mod, imports)).exports; ex._initialize();
  const flash = () => new Uint8Array(ex.memory.buffer, ex.web_nor(), ex.web_nor_size());
  if (nor) flash().set(nor); else ex.web_nor_erase();
  ex.web_master(700); ex.web_boot();
  const run = (ms) => { for (let k = 0; k < ms * 44.1; k += 512) ex.web_render(512); };
  run(3000);
  const u = { puts: [], run };
  const link = new Link((d) => {
    new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), d.length).set(d);
    const n = ex.web_sysex(d.length), out = n ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), n)) : [];
    setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
  }, { timeout: 3000 });
  u.rq = (r, o) => { if (r[0] === 36 && r[1][0] === 0) u.puts.push(r[1][1]); return link.request(r, { ...o, timeout: 3000 }); };   // (BK_PUT begin: id)
  u.get = async (id) => { const it = (await bkList(u.rq)).find((x) => x.id === id); return it && it.len ? bkRead(u.rq, it) : new Uint8Array(0); };
  u.reboot = () => { run(4000); return unit(Uint8Array.from(flash())); };
  return u;
}
const state = async (u) => {
  const b = await u.get(41), kits = kitSlots(await u.get(KITS.OBJ)), rows = tuneRows(await u.get(TUNES.OBJ));
  return { kits, banks: Array.from({ length: Math.floor(b.length / SZ) }, (_, k) => { const o = k * SZ, f = { kit: b[o + SONG5.dkit], row: b[o + TUNES.ROW], sig: b[o + TUNES.SIG] }; return b[o] === LNP.USED ? { kit: f.kit, v: tuningAt(f, rows)?.v ?? null } : null; }) };
};
const sound = (s) => { for (const [i, b] of s.banks.entries()) if (b && b.kit >= KITS.K0) assert.ok(s.kits[b.kit - KITS.K0], `bank ${i + 1} on the empty place K${b.kit - KITS.K0 + 1}`); };
let n = 0; const t = async (name, f) => { await f(); n++; console.log("ok -", name); };
const V = Array.from({ length: 16 }, (_, i) => (i * 5 + 1) & 127);

await t("read: nothing to send; the unit says 2.5", async () => { const u = await unit(), i = await readInfo(u.rq), st = new Store(); assert.equal(i.rel % 100, 25); await st.read(u.rq); assert.deepEqual(st.changed(), []); assert.ok(st.kits); });
// two kits made in the page, banks 1 and 2 on them, bank 1 with a tuning of its own
const setup = async () => {
  const u = await unit(), st = new Store(); await st.read(u.rq);
  let k = kitWithName(newKit(5), "MINE"); k = kitWithDrum(k, 0, { from: 1, tune: -8, decay: 3, level: -12 }); k = kitWithDrum(k, 15, { tune: 7, decay: -4, level: 6 });
  st.setKit(0, k); st.setKit(2, newKit(15));
  const used = st.songs.filter((s) => s.used); used[0].v5.dkit = KITS.K0; used[1].v5.dkit = KITS.K0 + 2;
  await st.send(u.rq);
  const rows = tuneRows(await u.get(TUNES.OBJ)), b = Uint8Array.from(await u.get(41)); rows[3] = { kit: KITS.K0, v: V }; b[TUNES.ROW] = 4; b[TUNES.SIG] = tuneSig(KITS.K0, V);
  await bkWrite(u.rq, 41, b); await bkWrite(u.rq, TUNES.OBJ, tuneBytes(rows));
  await st.read(u.rq); u.puts.length = 0; return { u, st, k };
};
await t("kits made, two banks on them, a tuning: read back the same, and after a reboot", async () => {
  const { u, k } = await setup();
  for (const x of [u, await u.reboot()]) { const s = await state(x); assert.deepEqual(s.kits[0], k); assert.equal(kitName(s.kits[2]), kitName(newKit(15))); assert.deepEqual([s.banks[0], s.banks[1]], [{ kit: KITS.K0, v: V }, { kit: KITS.K0 + 2, v: null }]); const st = new Store(); await st.read(x.rq); assert.deepEqual(st.changed(), []); }
});
await t("a drum changed and sent: that kit only", async () => {
  const { u, st, k } = await setup(); st.setKit(0, kitWithDrum(k, 4, { level: 3 })); await st.send(u.rq); assert.deepEqual([...new Set(u.puts)].filter((x) => x !== 40), [KITS.OBJ]);
  const s = await state(u); assert.equal(kitDrum(s.kits[0], 4).level, 3); assert.deepEqual(s.banks[0].v, V);
});
await t("a kit emptied: its bank on the factory kit it came from, its tuning kept; the place free after a reboot", async () => {
  const { u, st, k } = await setup(); st.emptyKit(0); await st.send(u.rq); console.log("     written:", u.puts.join());
  for (const x of [u, await u.reboot()]) { const s = await state(x); sound(s); assert.equal(s.kits[0], null); assert.deepEqual(s.banks[0], { kit: KITS.FAC0 + k[1], v: V }); assert.ok(s.kits[2]); }
  assert.deepEqual(st.changed(), []);
});
await t("cut at every write: no bank on an empty place, and sent again it ends right (criterion 29)", async () => {
  for (let cutAt = 1; ; cutAt++) {
    const { u, st, k } = await setup(); st.emptyKit(0); st.setKit(st.kitFree(), newKit(3));
    let left = cutAt, cut = false; const rq = async (r, o) => { if (r[0] === 36 && r[1][0] === 0 && !--left) cut = true; if (cut) throw new Error("cut"); return u.rq(r, o); };
    try { await st.send(rq); } catch (e) { if (!cut) throw e; }
    const x = await u.reboot(); sound(await state(x));                  // (the cable out, the power off)
    if (cut) await st.send(u.rq);
    const s = await state(u); sound(s); assert.deepEqual(s.banks[0], { kit: KITS.FAC0 + k[1], v: V }, "cut " + cutAt); assert.equal(s.kits[0], null);
    if (!cut) { console.log(`     ${cutAt - 1} cuts`); break; }
  }
});
await t("a bank saved on the unit on a kit emptied here: asked; sent anyway, it is on the factory kit, also after a reboot (QW-25-1)", async () => {
  const { u, st } = await setup(); st.setKit(3, newKit(9)); await st.send(u.rq); st.emptyKit(3);
  const b = Uint8Array.from(await u.get(41)); b[2 * SZ + SONG5.dkit] = KITS.K0 + 3; assert.equal(b[2 * SZ], LNP.USED); await bkWrite(u.rq, 41, b); u.run(200);
  await assert.rejects(st.send(u.rq), (e) => e.key === "changedOnDevice" && e.fell[0].slot === 2); await st.send(u.rq, () => {}, true);
  for (const x of [u, await u.reboot()]) { const s = await state(x); sound(s); assert.equal(s.banks[2].kit, KITS.FAC0 + 9); assert.equal(s.kits[3], null); assert.deepEqual(s.banks[0], { kit: KITS.K0, v: V }); }
  assert.deepEqual(st.changed(), []);
});
console.log(`kits25emu: ${n} tests OK`);
