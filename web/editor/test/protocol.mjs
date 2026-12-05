// SPDX-License-Identifier: GPL-3.0-only
// The editor against the simulated FM-1 (js/mock.js): read, edit, send, read back; refusals; a file round trip.
import assert from "node:assert/strict";
import { Link, readInfo } from "../js/proto.js";
import { makeMockDevice } from "../js/mock.js";
import { Store } from "../js/store.js";
import { LNP, cleanName, encodeSong, decodeSong, encodeSetobj, decodeSetobj } from "../js/format.js";

globalThis.btoa ??= (s) => Buffer.from(s, "binary").toString("base64");
globalThis.atob ??= (s) => Buffer.from(s, "base64").toString("binary");
function connect(opts) {
  const dev = makeMockDevice(opts);
  const link = new Link((d) => dev.send(d), { timeout: 200 });
  dev.onmessage = (d) => link.receive(d);
  return { dev, rq: (r, o) => link.request(r, o) };
}
let n = 0;
const t = async (name, f) => { await f(); n++; console.log("ok -", name); };

await t("codec round trip is byte-exact on the demo", async () => {
  const { dev } = connect();
  for (const [id, d] of dev.objs) {
    if (id === LNP.OBJ_SETLIST) assert.deepEqual(encodeSetobj(decodeSetobj(d)), d);
    else for (let i = 0; i < 3; i++) { const s = d.subarray(i * 1280, (i + 1) * 1280); assert.deepEqual(encodeSong(decodeSong(s, i)), Uint8Array.from(s)); }
  }
});
await t("read, nothing changed, nothing sent", async () => {
  const { dev, rq } = connect(); const st = new Store();
  const info = await st.read(rq);
  assert.equal(info.lnp, 1); assert.equal(st.songs[0].name, "CONVERSION"); assert.equal(st.setobj.set.slot.length, 16);
  assert.deepEqual(st.changed(), []);
  assert.deepEqual(await st.send(rq), []); assert.equal(dev.writes, 0);
});
await t("edit a song and the set: banks first, then the setlist; read back equal", async () => {
  const { dev, rq } = connect(); const st = new Store();
  await st.read(rq);
  st.songs[4].bpm = 101; st.songs[4].name = "Jornalero 2";
  st.setobj.set.slot.reverse(); st.setobj.quant = 2; st.setobj.ped[4] = 0x80 + 60;
  st.setobj.scn[4][1] = { used: true, snd: [0, 0xFF, 2], drum: 0, arp: [3, 0, 0], dry: 1 | 8, name: "PUENTE", col: 5, fill: 1 };
  const sent = await st.send(rq);
  assert.deepEqual(sent, [LNP.OBJ_SONG0 + 1, LNP.OBJ_SETLIST]);
  const st2 = new Store(); await st2.read(rq);
  assert.equal(st2.songs[4].bpm, 101); assert.equal(st2.songs[4].name, "JORNALERO 2");
  assert.equal(st2.setobj.set.slot[0], 15); assert.equal(st2.setobj.quant, 2); assert.equal(st2.setobj.ped[4], 188);
  assert.deepEqual(st2.setobj.scn[4][1], st.setobj.scn[4][1].name ? { ...st.setobj.scn[4][1] } : null);
  assert.equal(dev.writes, 2);
});
await t("a new song in an empty slot and in the set", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  const s = st.songs[20];
  Object.assign(s, { used: true, ver: LNP.VER, np: st.info.pcount, name: "NUEVA", bpm: 90 });
  s.snd = s.snd.map((x, i) => ({ ...x, kind: i < 3 ? 1 : i === 3 ? 2 : 0 }));
  st.setobj.set.slot.push(20);
  await st.send(rq);
  const st2 = new Store(); await st2.read(rq);
  assert.equal(st2.songs[20].name, "NUEVA"); assert.equal(st2.setobj.set.slot.at(-1), 20);
});
await t("a set slot pointing to an empty song is dropped before sending", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.setobj.set.slot.push(25); await st.send(rq);
  assert.ok(!st.setobj.set.slot.includes(25));
});
await t("refusals: playing (rc 3) and an old firmware", async () => {
  const { dev, rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[0].bpm = 99; dev.playing = true;
  await assert.rejects(st.send(rq), (e) => e.key === "playing");
  assert.ok(st.dirty);                       // nothing lost: still to send
  const old = connect({ legacy: true });
  await assert.rejects(readInfo(old.rq), (e) => e.key === "firmwareOld");
});
await t("file round trip", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[2].bpm = 77;
  const f = JSON.parse(JSON.stringify(st.toFile()));
  const st2 = new Store(); st2.fromFile(f);
  assert.equal(st2.songs[2].bpm, 77); assert.equal(st2.source, "file");
  f.objects[0].crc ^= 1; assert.throws(() => new Store().fromFile(f));
});
await t("QA 0.1: counts, blank names, accents, reconnect keeps changes", async () => {
  const { rq } = connect(); const st = new Store(); await st.read(rq);
  st.songs[1].bpm = 99; st.songs[2].bpm = 98; st.setobj.quant = 1; st.setobj.ped[0] = 40; st.setobj.showCh = 3;
  st.setobj.scn[1][0].drum = 0; st.setobj.ugr[0].len = 8;
  assert.equal(st.changeCount(), 5);                       // 2 songs, pedals+play, 1 song's parts, 1 groove
  assert.equal(cleanName("Quédate ñu", 12), "QUEDATE NU");
  const s = st.songs[22]; Object.assign(s, { used: true, ver: 2, np: 71, name: "" }); st.setobj.set.slot.push(22);
  await st.send(rq);
  const st2 = new Store(); await st2.read(rq);
  assert.ok(st2.songs[22].used); assert.equal(st2.songs[22].name, ""); assert.equal(st2.setobj.set.slot.at(-1), 22);
  st2.songs[0].bpm = 111;
  const st3 = st2; await st3.read(rq, () => {}, true);      // reconnect, keeping the work
  assert.equal(st3.songs[0].bpm, 111); assert.equal(st3.changeCount(), 1);
});
console.log(`protocol: ${n} tests OK`);
