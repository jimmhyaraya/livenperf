// SPDX-License-Identifier: GPL-3.0-only
// LIVEnPERF on VIBE, Port C: checks media_test.sh's backups with the web editor's own code.
//   A (a WAV in USR1, the bank in B1..B27), B (the long WAV cut, voices 6..9 in B4..B7), C (after restoring A): C = A.
// Each file must open in the editor (backup.js objectsOf); USR1 must be byte for byte the editor's slotImage of the same
// file; object 8 the editor's FM6 bank of the same voices. node media_check.mjs build/vibe-test
import fs from "fs";
import { objectsOf } from "../../../web/editor/js/backup.js";
import { decodeAudio, slotImage, rootFromName, slotLen } from "../../../web/editor/js/samples.js";
import { FM6 } from "../../../web/editor/js/fm6.js";
const T = process.argv[2], dir = `${T}/out/media-sd/VIBE FM/livenperf`;
const files = fs.readdirSync(dir).filter((f) => /^livenperf-backup.*\.json$/.test(f)).sort((a, b) => fs.statSync(`${dir}/${a}`).mtimeMs - fs.statSync(`${dir}/${b}`).mtimeMs || a.localeCompare(b, "en", { numeric: true }));
let bad = 0;
const ok = (c, m) => { console.log(`${c ? "ok  " : "FAIL"} ${m}`); if (!c) bad++; };
ok(files.length === 3, `3 backups written (${files.join(", ")})`);
const [A, B, C] = files.map((f) => objectsOf(JSON.parse(fs.readFileSync(`${dir}/${f}`, "utf8"))));
ok(A && B && C, "the three open in the editor (format, lengths, CRCs)");
const eq = (x, y) => x && y && x.length === y.length && x.every((v, i) => v === y[i]);
async function img(name, loop) {
  const buf = fs.readFileSync(`${T}/in/${name}`), base = name.replace(/\.[^.]*$/, "");
  const x = await decodeAudio(buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.length));
  return slotImage(base.toUpperCase().replace(/[^A-Z0-9]/g, "").slice(0, 8) || "SAMPLE", x, { root: rootFromName(base), loop, size: slotLen(0, 2) });
}
const a32 = await img("test C3.wav", false), b32 = await img("test2 A4.wav", true);
const diff = (x, y) => { if (!x || !y) return "missing"; if (x.length !== y.length) return `length ${x.length} vs ${y.length}`; const i = x.findIndex((v, k) => v !== y[k]); return i < 0 ? "same" : `first difference at byte ${i}`; };
ok(eq(A.get(32), a32.img), `A: USR1 = the editor's slotImage of "test C3.wav" (${diff(A.get(32), a32.img)})`);
ok(eq(B.get(32), b32.img) && b32.cut, `B: USR1 = the editor's slotImage of "test2 A4.wav", cut, LOOP (${diff(B.get(32), b32.img)})`);
const v = FM6.parseSysex(fs.readFileSync(`${T}/in/test.syx`)).voices.map((x) => FM6.pack(x.v));
const bankA = FM6.bankObj(Array.from({ length: 27 }, (_, k) => v[k]));
ok(eq(A.get(8), bankA), `A: object 8 = the editor's bank of voices 1..27 (${diff(A.get(8), bankA)})`);
const bankB = FM6.bankObj(Array.from({ length: 27 }, (_, k) => (k >= 3 && k < 7 ? v[k + 2] : v[k])));
ok(eq(B.get(8), bankB), `B: object 8 = A's with voices 6..9 in B4..B7 (${diff(B.get(8), bankB)})`);
// (2.5: read as they are in the file: an editor before 2.5's does not know them)
const raw = (id) => files.map((f) => Buffer.from(JSON.parse(fs.readFileSync(`${dir}/${f}`, "utf8")).objects.find((o) => o.id === id)?.data || "", "base64"));
const K = raw(100), D = raw(99), kit = (o) => (o.toString("latin1").match(/KIT[AB]/) || ["none"])[0];
ok(K.map(kit).join() === "KITA,KITB,KITA" && K[0].equals(K[2]), `the user's kits (object 100), restored: ${K.map(kit).join(", ")}`);
ok(D[0].length === 484 && D[0].equals(D[2]), "the banks' tunings (object 99), restored");
const ids = [...new Set([...A.keys(), ...C.keys()])].sort((x, y) => x - y);
const differ = ids.filter((id) => !eq(A.get(id), C.get(id)));
ok(!differ.length, `C = A after the restore (${ids.length} objects${differ.length ? "; differ: " + differ.join(" ") : ""})`);
console.log(bad ? `media_check: ${bad} FAILED` : "media_check: PASSED");
process.exit(bad ? 1 : 0);
