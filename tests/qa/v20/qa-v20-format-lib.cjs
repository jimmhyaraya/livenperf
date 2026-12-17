// SPDX-License-Identifier: GPL-3.0-only
// QA Web 2.0 (format v5, v4 <-> v5 in the editor): shared helpers for tests/qa/v20/qa-v20-format-*.cjs.
// Data is checked at BK level: the editor's own backup file (Backup tab, "Back up to a file") decoded with songcodec.cjs,
// never only the screen. Serve the build: cd <worktree>/docs && python3 -m http.server 8767 ; QA_BASE=http://localhost:8767
process.env.QA_BASE = process.env.QA_BASE || "http://localhost:8767";
const L = require("../../../web/editor/test/qa/qa-set-lib.cjs");
const C = require("./songcodec.cjs");
const fs = require("node:fs");
const path = require("node:path");

const crcT = Array.from({ length: 256 }, (_, i) => { let c = i; for (let k = 8; k--;) c = (c >>> 1) ^ (c & 1 ? 0xEDB88320 : 0); return c >>> 0; });
const crc32 = (b) => { let c = -1; for (const x of b) c = crcT[(c ^ x) & 255] ^ (c >>> 8); return ~c >>> 0; };
const FIX27 = path.join(__dirname, "fixture-v4-27.json");
const REF = "/mnt/project-files/livenperf/qa/editor-web/v20/";
const sec = (n) => `main section:nth-of-type(${n})`;

// a backup file's object as bytes / set it back (len and CRC kept right unless told otherwise)
const objOf = (f, id) => { const o = f.objects.find((x) => x.id === id); return o ? Buffer.from(o.data, "base64") : null; };
function setObj(f, id, buf, { badCrc = false, len = null } = {}) {
  let o = f.objects.find((x) => x.id === id);
  if (!o) { o = { id }; f.objects.push(o); }
  o.data = Buffer.from(buf).toString("base64"); o.len = len ?? buf.length; o.crc = badCrc ? (crc32(buf) ^ 1) >>> 0 : crc32(buf);
  return f;
}
const clone = (f) => JSON.parse(JSON.stringify(f));
const loadJson = (f) => JSON.parse(fs.readFileSync(f, "utf8"));
function writeTmp(name, obj) { const d = fs.mkdtempSync("/tmp/qa-v20f-"); const f = path.join(d, name); fs.writeFileSync(f, typeof obj === "string" ? obj : JSON.stringify(obj)); return f; }

// the setlist object: part 1 of song k (snd[3], drum, arp[3], dry)
const SET = { scn: 40, SCN: 8, SZ: 16 };
const part1 = (b, k) => { const p = SET.scn + k * SET.SCN * SET.SZ; return { p, used: b[p], snd: [b[p + 1], b[p + 2], b[p + 3]], drum: b[p + 4], dry: b[p + 8] }; };

// contract v2 section 6 CHECKS (lnp_bk_bank_ok) on a v5 record -> [] or the reasons
function check5(r, upSlots = 714) {
  const why = [], v = C.v5(r);
  for (let n = 0; n < 16; n++) {
    const o = 24 + n * 7, f = r[o], q = v.pl[n];
    if (f & 0x3C) why.push(`place ${n + 1}: f bits ${f.toString(16)}`);
    if ((f & 3) > 1) why.push(`place ${n + 1}: kind ${f & 3}`);
    if (!q.kind) { if (r.subarray(o, o + 7).some((x) => x)) why.push(`place ${n + 1}: empty but bytes`); continue; }
    if (q.user && q.user > upSlots) why.push(`place ${n + 1}: USER ${q.user}`);
    if (q.level > 127 && q.level !== 255) why.push(`place ${n + 1}: level ${q.level}`);
    if ((q.pan < -64 || q.pan > 63) && q.pan !== -128) why.push(`place ${n + 1}: pan ${q.pan}`);
    if (q.pattern > 24) why.push(`place ${n + 1}: pattern ${q.pattern}`);
    if (q.layer != null) {
      const w = v.pl[q.layer];
      if (q.layer === n) why.push(`place ${n + 1}: layer to itself`);
      else if (!w || !w.kind) why.push(`place ${n + 1}: layer to empty place ${q.layer + 1}`);
      else if (w.layer !== n) why.push(`place ${n + 1}: layer to ${q.layer + 1} not mutual (${q.layer + 1} -> ${w.layer == null ? "none" : w.layer + 1})`);
    }
  }
  const seen = new Set();
  for (const a of v.arp) {
    if (a.place > 15) why.push(`arp place ${a.place + 1}`);
    else if (seen.has(a.place)) why.push(`arp place ${a.place + 1} twice`);
    else if (!v.pl[a.place].kind) why.push(`arp on empty place ${a.place + 1}`);
    seen.add(a.place);
  }
  if (v.rsv.some((x) => x)) why.push(`rsv 199-207 not 0`);
  return why;
}

// open the editor (demo unit or other URL), English or Spanish
async function open(b, url, opt = {}) {
  const r = await L.editor(b, url, { wait: 1500, ...opt });
  return r;
}
// Backup tab: download the full backup -> parsed file (and its path)
async function backup(p, name = "bk.json") {
  await L.tab(p, "backup");
  const [dl] = await Promise.all([p.waitForEvent("download", { timeout: 90000 }), p.click(`${sec(2)} button.primary`)]);
  const out = L.tmpFile(name, ""); await dl.saveAs(out); await L.waitWork(p, 30000);
  return { f: loadJson(out), file: out };
}
// Backup tab: choose a file to restore; -> the card's text after choosing
async function chooseRestore(p, file) {
  await L.tab(p, "backup");
  await p.setInputFiles(`${sec(3)} input[type=file]`, file); await p.waitForTimeout(500);
  return p.$eval(sec(3), (s) => s.innerText);
}
// ... and press Restore (dialogs accepted unless dlg.next set by caller) -> the message
async function restore(p, dlg, file, accept = true) {
  const card = await chooseRestore(p, file);
  const btn = await p.$(`${sec(3)} .restore button.primary`);
  if (!btn) return { card, msg: await L.msg(p), noButton: true };
  const n0 = dlg.log.length;
  dlg.next = accept; await btn.click(); await L.waitWork(p, 180000); await p.waitForTimeout(300);
  return { card, msg: await L.msg(p), dialogs: dlg.log.slice(n0).map((d) => d.msg) };
}
// the demo unit's writes counter and its song banks / setlist (raw), as the unit holds them
const demoRaw = (p) => p.evaluate(() => { const d = globalThis.__lnpDemo; if (!d) return null; const o = {}; for (const id of [40, 41, 42]) { const x = d.objs.get(id); o[id] = x ? Array.from(x) : null; } return { writes: d.writes, objs: o, refusal: d.lastRefusal || null }; });

module.exports = { L, C, fs, path, crc32, FIX27, REF, sec, objOf, setObj, clone, loadJson, writeTmp, SET, part1, check5, open, backup, chooseRestore, restore, demoRaw };
