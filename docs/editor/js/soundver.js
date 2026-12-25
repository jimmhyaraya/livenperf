// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 ARAMAR SpA
// The version of each engine's sound (command 103, in LIVEnPERF and in the Yei Edition): it goes up with every change to how a stored
// preset plays. A preset's file carries the one it was made with; a unit with an older one is asked to be updated first.
import { Reader } from "./proto.js?v=6a4733f8";
const VER = 103, seen = new WeakMap();
export const readVers = (a) => { const r = new Reader(a), o = {}; r.b(); for (let n = r.b(); n > 0 && r.more; n--) { const k = r.s(); o[k] = r.b(); } return o; };
// a unit's, by engine name; {} when it does not know the command (every engine at 0)
export async function unitVers(dev) {
  if (!seen.has(dev)) { let v = {}; try { v = readVers(await dev.rq([VER, []], { timeout: 400, retries: 0 })); } catch { /* an older firmware */ } seen.set(dev, v); }
  return seen.get(dev);
}
export const stamp = (f, vers) => { for (const x of f.sounds) if (vers[x.engine]) x.sv = vers[x.engine]; return f; };
// the engines of a file that are newer than the unit's
export const newer = (f, vers) => [...new Set((f && Array.isArray(f.sounds) ? f.sounds : []).filter((x) => x && Number.isInteger(x.sv) && x.sv > (vers[x.engine] || 0)).map((x) => x.engine))];
