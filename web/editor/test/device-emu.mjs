// SPDX-License-Identifier: GPL-3.0-only
// The editor against the firmware itself: docs/emu/livenperf.wasm (the emulator's build), driven as the worklet
// drives it, with the editor's Store over web_sysex. Run after the emulator is rebuilt: node web/editor/test/emu.mjs
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { Link, splitFrames } from "../js/proto.js";
import { Store } from "../js/store.js";
import { LNP, decodeSetobj, decodePats, putPat, PBANK } from "../js/format.js";

globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
const root = join(dirname(fileURLToPath(import.meta.url)), "../../..");
const mod = await WebAssembly.compile(readFileSync(join(root, "docs/emu/livenperf.wasm")));
const imports = {};
for (const i of WebAssembly.Module.imports(mod)) if (i.kind === "function") (imports[i.module] ??= {})[i.name] = () => 0;
const ex = (await WebAssembly.instantiate(mod, imports)).exports;
ex._initialize(); ex.web_nor_erase(); ex.web_master(700); ex.web_boot();
const run = (ms) => { const n = Math.round(ms * 44.1); for (let k = 0; k < n; k += 512) ex.web_render(512); };
run(3000);                                                       // (the boot)
const link = new Link((d) => {
  const n = d.length;
  new Uint8Array(ex.memory.buffer, ex.web_sysex_buf(), n).set(d);
  const len = ex.web_sysex(n);
  const out = len ? Uint8Array.from(new Uint8Array(ex.memory.buffer, ex.web_sysex_out(), len)) : [];
  setTimeout(() => { for (const f of splitFrames(out)) link.receive(f); run(20); }, 0);
}, { timeout: 2000 });
const rq = (r, o) => link.request(r, { ...o, timeout: 3000 });
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };

// (2026-12-16) the Device tab's three ways in, against the firmware: live G_* (GET / SET scope 1, kept by the unit),
// object 1 (LIGHTS / LOWCUT / USB, LIST + GET + PUT), the setlist object's bits (TIPS, TAP, PUNCH, KNOBS, the remote's map)
import { bkList, bkRead, bkWrite } from "../js/proto.js";
import * as GL from "../js/glo.js";
const d = (id) => GL.LIVE.find((x) => x.id === id);
await t("live: read all GLO values, SET SYNC / BEND / CH2 / TUNE, read back; SYNC lands in the settings' lights word", async () => {
  const v = await GL.readLive(rq);
  assert.equal(v[GL.G.CH1], 1); assert.equal(v[GL.G.BEND], 2);
  assert.equal(await GL.writeLive(rq, d(GL.G.SYNC), 2), 2);
  assert.equal(await GL.writeLive(rq, d(GL.G.BEND), 7), 7);
  assert.equal(await GL.writeLive(rq, d(GL.G.CH2), 5), 5);
  assert.equal(await GL.writeLive(rq, d(GL.G.TUNE), -12), -12);
  assert.equal(await GL.writeLive(rq, d(GL.G.TUNE), -99), -50);          // (the unit clamps too)
  run(8000);                                                             // (sections_flush: kept when quiet)
  const w = await GL.readLive(rq);
  assert.equal(w[GL.G.SYNC], 2); assert.equal(w[GL.G.BEND], 7); assert.equal(w[GL.G.CH2], 5);
  const it = (await bkList(rq)).find((x) => x.id === 1), o = await bkRead(rq, it);
  assert.equal((new DataView(o.buffer).getUint32(GL.SET1.LIGHTS, true) >> 12) & 3, 2);
  await GL.writeLive(rq, d(GL.G.SYNC), 0); await GL.writeLive(rq, d(GL.G.BEND), 2); await GL.writeLive(rq, d(GL.G.CH2), 2); await GL.writeLive(rq, d(GL.G.TUNE), 0);
  run(8000);
});
await t("object 1: LIGHTS HIGH, LOWCUT ON, USB FULL written; the rest of the object (panel, SYNC bits) as it came", async () => {
  const it = (await bkList(rq)).find((x) => x.id === 1), o = await bkRead(rq, it), s = GL.decodeSettings(o);
  const out = GL.encodeSettings(o, { ...s, lights: 3, lowcut: 1, usb: 1 });
  await bkWrite(rq, 1, out); run(500);
  const it2 = (await bkList(rq)).find((x) => x.id === 1), o2 = await bkRead(rq, it2);
  assert.deepEqual(GL.decodeSettings(o2), { lights: 3, lowcut: 1, usb: 1 });
  const diff = [...o2].map((x, i) => (x !== o[i] ? i : -1)).filter((i) => i >= 0);
  assert.ok(diff.every((i) => (i >= 8 && i < 12) || (i >= 84 && i < 88)), "only lowcut and the lights word: " + diff);
  await bkWrite(rq, 1, o); run(500);
});
await t("setlist bits: TIPS off, TAP 8THS, PUNCH ECHO, KNOBS REL2C, remote FX -> NOTE 40 ch 3; Send; read back", async () => {
  const st = new Store(); await st.read(rq);
  const raw = st.setobj.raw;
  assert.ok(GL.decodeRemote(raw), "a 0.5+ set has the remote's map");
  GL.setUnitBit(raw, "tips", 0); GL.setUnitBit(raw, "tap8", 1); GL.setUnitBit(raw, "punch", 14); GL.setUnitBit(raw, "knobs", 2);
  GL.setRemote(raw, 0, 0x80 + 40, 3);
  assert.deepEqual(await st.send(rq), [LNP.OBJ_SETLIST]);
  run(500);
  const b = new Store(); await b.read(rq);
  const u = GL.decodeUnitBits(b.setobj.raw);
  assert.equal(u.tips, 0); assert.equal(u.tap8, 1); assert.equal(u.punch, 14); assert.equal(u.knobs, 2);
  assert.deepEqual(GL.decodeRemote(b.setobj.raw)[0], { name: "FX", code: 0x80 + 40, ch: 3 });
});
await t("VELO (object 97): read, change, write, read back (skipped on a firmware without it)", async () => {
  const it = (await bkList(rq)).find((x) => x.id === GL.VEL_ID);
  if (!it) { console.log("    (this emulator has no object 97 yet)"); return; }
  const v = GL.decodeVel(await bkRead(rq, it)); assert.ok(v);
  v[0] = { curve: 4, min: 100, max: 127 };
  await bkWrite(rq, GL.VEL_ID, GL.encodeVel(v)); run(300);
  const it2 = (await bkList(rq)).find((x) => x.id === GL.VEL_ID);
  assert.deepEqual(GL.decodeVel(await bkRead(rq, it2))[0], { curve: 4, min: 100, max: 127 });
});
console.log(`device-emu: ${n} tests OK`);
process.exit(0);
