// SPDX-License-Identifier: GPL-3.0-only
// The language loaded in the unit's flash (2.5): cmd 102 and the .lnplang file, web/editor/PROTOCOL.txt 11.
import { pack7, crc32, u35dec, Reader, DeviceError } from "./proto.js?v=7a28d5ed";

export const LANG = Object.freeze({ CMD: 102, INFO: 0, BEGIN: 1, WRITE: 2, END: 3, ERASE: 4, HEAD: 256, HDR: 64, MAGIC: 0x474E4C4C /* "LLNG" */ });
const RC = { 2: "lgFlash", 3: "playing", 4: "lgFlash", 5: "lgCut", 6: "showMode", 7: "lgCrc", 8: "lgNotRead" };
const u21 = (v) => [v & 127, (v >> 7) & 127, (v >> 14) & 127];
const fail = (rc, what) => new DeviceError(RC[rc] || "lgFlash", `language ${what} rc ${rc}`);

// the file -> {code, len, crc, texts}; throws DeviceError lgBadFile
export function langHeader(b) {
  const v = b.length >= LANG.HEAD ? new DataView(b.buffer, b.byteOffset, b.byteLength) : null;
  if (!v || v.getUint32(0, true) !== LANG.MAGIC || v.getUint16(4, true) !== 1 || v.getUint32(8, true) !== b.length || v.getUint32(12, true) !== crc32(b.subarray(LANG.HDR)))
    throw new DeviceError("lgBadFile", "not a language file, or damaged");
  return { code: String.fromCharCode(...b.subarray(24, 28)).replace(/\0.*$/, ""), len: b.length, crc: v.getUint32(12, true), texts: v.getUint32(60, true) };
}

// -> {state 0 none / 1 good / 2 damaged, chosen, room, texts, code, len, crc, madeFor}, or null: a unit without it (no reply)
export async function langInfo(rq) {
  let a;
  try { a = await rq([LANG.CMD, [LANG.INFO]], { timeout: 1000, retries: 1 }); }
  catch (e) { if (/^no answer/.test(e.message || "")) return null; throw e; }
  const r = new Reader(a.slice(1)), d = { state: r.b(), chosen: !!r.b(), room: r.b() * 1024, texts: u35dec(r) };
  if (d.state === 1) { d.code = r.s(); d.len = r.b() + r.b() * 128 + r.b() * 16384; d.crc = u35dec(r); d.madeFor = u35dec(r); }
  return d;
}

// sends it whole and reads back what the unit has. The one there is gone from BEGIN on: an error after it carries e.gone
export async function langSend(rq, b, progress = () => {}) {
  const f = langHeader(b);
  const one = async (args, what) => { const a = await rq([LANG.CMD, args], { timeout: 5000, retries: 0 }), rc = a[args[0] === LANG.WRITE ? 4 : 1]; if (rc) throw fail(rc, what); };
  let begun = false;
  const go = async () => {
    await one([LANG.BEGIN], "BEGIN"); begun = true;
    for (let off = LANG.HEAD; off < b.length; off += 256) { await one([LANG.WRITE, ...u21(off), ...pack7(b.subarray(off, off + 256))], `WRITE ${off}`); progress(off / b.length); }
    await one([LANG.END, ...pack7(b.subarray(0, LANG.HEAD))], "END");
  };
  try {
    // (a reply lost on the way: the piece may be in or not, so from the start again, once)
    try { await go(); } catch (e) { if (!/^no answer/.test(e.message || "") && e.key !== "lgCut") throw e; await go(); }
    const d = await langInfo(rq);
    if (!d || d.state !== 1 || d.len !== f.len || d.crc !== f.crc) throw new DeviceError("lgCrc", "read back: not what was sent");
    progress(1);
    return d;
  } catch (e) { e.gone = begun; throw e; }
}
export async function langErase(rq) {
  const rc = (await rq([LANG.CMD, [LANG.ERASE]], { timeout: 5000, retries: 0 }))[1];
  if (rc) throw fail(rc, "ERASE");
}
