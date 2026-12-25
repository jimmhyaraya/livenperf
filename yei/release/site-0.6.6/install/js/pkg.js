// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
//
// LIVEnPERF packages (.fwsc) in the browser, as tools/fm1_install.py reads them: the identity, the image the
// device reads during an update (the interleave blocks detected and checked by the files' CRCs), damage, the
// board the package is laid out for (read from the package, never from an identity) and our loader's mark.

export const BLOCKS = 20, BLK = 0x30, KEEP = 0x2F, MAX_BLOCKS = 64;
export const LOADER_MARK = new TextEncoder().encode("FELUCCA-LOADER-1");

export function crc16(data, crc = 0) {                    // CRC-16/XMODEM
  for (const b of data) {
    crc ^= b << 8;
    for (let k = 0; k < 8; k++) crc = crc & 0x8000 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
  }
  return crc;
}

function dec(b) {                                          // JieLi ENC stream cipher (its own inverse)
  const out = Uint8Array.from(b);
  let key = 0xFFFF;
  for (let i = 0; i < out.length; i++) {
    out[i] ^= key & 0xFF;
    key = ((key << 1) ^ (key & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
  }
  return out;
}

function sfc(data, base, key = 0x980F) {                   // JieLi SFC cipher of the app area
  const out = Uint8Array.from(data);
  for (let i = 0; i < out.length; i += 32) {
    let k = (key ^ ((base + i) >> 2)) & 0xFFFF;
    for (let j = i; j < Math.min(i + 32, out.length); j++) {
      out[j] ^= k & 0xFF;
      k = ((k << 1) ^ (k & 0x8000 ? 0x1021 : 0)) & 0xFFFF;
    }
  }
  return out;
}

const u16 = (b, o) => b[o] | (b[o + 1] << 8);
const u32 = (b, o) => (b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24)) >>> 0;
const idChar = (m, i) => { const c = (m - i - 1) & 0xFF; return c >= 0x20 && c < 0x7F; };

function identityBlocks(raw) {
  const marker = (k) => ((k + 1) * BLK <= raw.length ? raw[k * BLK + KEEP] : null);
  let n = BLOCKS, m;
  while (n < MAX_BLOCKS && (m = marker(n)) !== null && m !== 0x7D && idChar(m, n)) n++;
  return n > BLOCKS && marker(n) === 0x7D ? n : BLOCKS;
}

function blockCount(raw) {
  let n = identityBlocks(raw);
  while (n < MAX_BLOCKS && (n + 1) * BLK <= raw.length && raw[n * BLK + KEEP] === 0x7D) n++;
  return n;
}

export function logicalImage(raw, blocks = BLOCKS) {
  const out = new Uint8Array(raw.length - blocks);
  for (let i = 0; i < blocks; i++) out.set(raw.subarray(i * BLK, i * BLK + KEEP), i * KEEP);
  out.set(raw.subarray(blocks * BLK), blocks * KEEP);
  return out;
}

// -> { image, blocks }: the detected count when the files' CRCs agree, else 20
export function deinterleave(raw) {
  const n = blockCount(raw);
  const image = logicalImage(raw, n);
  if (n !== BLOCKS && packageDamage(image)) {
    const alt = logicalImage(raw, BLOCKS);
    if (!packageDamage(alt)) return { image: alt, blocks: BLOCKS };
  }
  return { image, blocks: n };
}

export function productOf(raw) {
  if (raw.length < BLOCKS * BLK) throw new Error("not a package (too short)");
  const ib = identityBlocks(raw);
  const n = ib === BLOCKS ? BLOCKS : Math.min(ib, deinterleave(raw).blocks);
  let s = "";
  for (let i = 0; i < n; i++) { const m = raw[i * BLK + KEEP]; if (m !== 0x7D) s += String.fromCharCode((m - i - 1) & 0xFF); }
  return s;
}

// what is wrong with the update image (header, file list, flash.bin's and ota.bin's CRC), or null
export function packageDamage(image) {
  if (image.length < 0x40) return "too short";
  const hdr = dec(image.subarray(0, 0x40));
  if (crc16(hdr.subarray(2, 0x40)) !== u16(hdr, 0)) return "header CRC";
  const count = u16(hdr, 8);
  if (count < 1 || count > 8 || image.length < 0x40 + 0x50 * count) return "file list";
  const lst = image.subarray(0x40, 0x40 + 0x50 * count);
  if (crc16(lst) !== u16(hdr, 2)) return "file list CRC";
  for (let i = 0; i < count; i++) {
    const e = dec(lst.subarray(i * 0x50, (i + 1) * 0x50));
    const off = u32(e, 8), size = u32(e, 12), typ = u16(e, 0);
    let name = ""; for (let k = 0x40; k < 0x50 && e[k]; k++) name += String.fromCharCode(e[k]);
    if (off + size > image.length) return `${name}: cut short`;
    if ((typ === 0 || typ === 100) && crc16(image.subarray(off, off + size)) !== u16(e, 4)) return `${name}: CRC`;
  }
  return null;
}

function packageFiles(image) {
  if (image.length < 0x40) return [];
  const count = u16(dec(image.subarray(0, 0x40)), 8), out = [];
  for (let i = 0; i < Math.min(count, 11); i++) {
    if (0x90 + i * 0x50 > image.length) break;
    const e = dec(image.subarray(0x40 + i * 0x50, 0x90 + i * 0x50));
    out.push([u16(e, 0), u32(e, 8), u32(e, 12), u32(e, 0x1C), u32(e, 0x20)]);
  }
  return out;
}

function regionTable(flash) {
  if (flash.length < 0x4120) return {};
  const t = sfc(flash.subarray(0x4060, 0x4120), 0x60), out = {};
  for (let r = 0; r < 0xC0; r += 32) {
    let name = "";
    for (let k = r + 16; k < r + 32; k++) { const c = t[k]; if (!(c > 0x20 && c < 0x7F)) break; name += String.fromCharCode(c); }
    if (name) out[name] = [u32(t, r + 4), u32(t, r + 8)];
  }
  return out;
}

const LAYOUT = { smk: [0x9D000, 0xC0000, [0xF4000, 0xA000]], fm1: [0x93000, 0xE9000, [0xEA000, 0x12000]] };

// "smk", "fm1" (any sign of the FM-1's layout) or null
export function packageBoard(image) {
  const files = packageFiles(image);
  const fl = files.find((f) => f[0] === 0);
  if (!fl || fl[1] + fl[2] > image.length) return null;
  const rt = regionTable(image.subarray(fl[1], fl[1] + fl[2]));
  const usr = files.filter((f) => f[0] === 50).map((f) => [f[3], f[4]]);
  const [sLen, sBtif, sUsr] = LAYOUT.smk, [fLen, fBtif, fUsr] = LAYOUT.fm1;
  const same = (a, b) => a && b && a[0] === b[0] && a[1] === b[1];
  if (fl[2] === sLen && (rt.BTIF || [0])[0] === sBtif && same(rt.USR, sUsr) && usr.every((u) => same(u, sUsr))) return "smk";
  if (fl[2] === fLen || (rt.BTIF || [0])[0] === fBtif || (rt.USR || [0])[0] === fUsr[0] || usr.some((u) => u[0] === fUsr[0])) return "fm1";
  return null;
}

export function hasLoaderMark(raw) {
  const m = LOADER_MARK;
  outer: for (let i = 0; i + m.length <= raw.length; i++) {
    if (raw[i] !== m[0]) continue;
    for (let k = 1; k < m.length; k++) if (raw[i + k] !== m[k]) continue outer;
    return true;
  }
  return false;
}

export async function sha256hex(bytes) {
  const d = await crypto.subtle.digest("SHA-256", bytes);
  return [...new Uint8Array(d)].map((x) => x.toString(16).padStart(2, "0")).join("");
}

export const modelOf = (text) => text.split("_")[0].replace(/^ota-/i, "");

// a pinned package from the manifest: { file, product, sha256, size, board } -> { product, image } or throws
// (code "badpkg"): every byte pinned, then the same checks as fm1_install.py
export async function checkPackage(bytes, want) {
  const bad = (why) => { const e = new Error(why); e.code = "badpkg"; e.detail = why; return e; };
  if (bytes.length !== want.size) throw bad(`size ${bytes.length}, expected ${want.size}`);
  if (await sha256hex(bytes) !== want.sha256) throw bad("SHA-256 does not match");
  const product = productOf(bytes);
  if (product !== want.product) throw bad(`identity ${product}, expected ${want.product}`);
  if (!hasLoaderMark(bytes)) throw bad("no LIVEnPERF update loader");
  const { image } = deinterleave(bytes);
  const dmg = packageDamage(image);
  if (dmg) throw bad(dmg);
  const board = packageBoard(image);
  if (board && board !== want.board) throw bad(`laid out for ${board}, expected ${want.board}`);
  return { product, image };
}
