// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Jimmhy Araya (LIVEnPERF)
// The mock device for the editor's tests: tests/yei_mockdev.c (the REAL firmware handler of the Yei commands 82..89,
// editor_yei.c, and the store, yei_store.c, on a simulated flash) as a child process speaking SysEx on stdin / stdout.
import { spawn, execFileSync } from "node:child_process";
import { existsSync, mkdirSync } from "node:fs";
import { dirname, join } from "node:path";
import { fileURLToPath } from "node:url";

export const YEI_ROOT = join(dirname(fileURLToPath(import.meta.url)), "..", "..", "..");

/** compile tests/yei_mockdev.c (FELUCCA_JUNO=1, -O1 as the other host tests) -> the binary's path */
export function buildMock() {
  const out = join(YEI_ROOT, "build", "host", "yei_mockdev");
  mkdirSync(dirname(out), { recursive: true });
  execFileSync(process.env.CC || "cc", ["-O1", "-w", "-Ibuild/gen", "-Ifirmware/src", "-Itests", "-o", out, "tests/yei_mockdev.c", "-lm"],
    { cwd: YEI_ROOT, env: { ...process.env, FELUCCA_JUNO: "1" }, stdio: "inherit" });
  if (!existsSync(out)) throw new Error("mock device not built");
  return out;
}

/** start the mock: {send(bytes), onFrame(cb), request(cmd, args) -> reply args, close()} */
export function startMock(bin) {
  const ch = spawn(bin, [], { stdio: ["pipe", "pipe", "inherit"] });
  let cur = null, listener = null, waiter = null;
  ch.stdout.on("data", (buf) => {
    for (const b of buf) {
      if (b === 0xf0) cur = [b];
      else if (cur) {
        cur.push(b);
        if (b === 0xf7) {
          const f = cur;
          cur = null;
          if (waiter) { const w = waiter; waiter = null; w(f); } else if (listener) listener(f);
        }
      }
    }
  });
  const m = {
    send: (bytes) => ch.stdin.write(Buffer.from(bytes)),
    onFrame: (cb) => { listener = cb; },
    /** a direct request from the test (only while the page is idle) */
    request: (cmd, args = []) => new Promise((resolve, reject) => {
      const t = setTimeout(() => { waiter = null; reject(new Error(`mock: no reply to ${cmd}`)); }, 3000);
      waiter = (f) => { clearTimeout(t); resolve(f.slice(5, -1)); };
      m.send([0xf0, 0x7d, 0x46, 0x4c, cmd, ...args, 0xf7]);
    }),
    close: () => { ch.stdin.end(); ch.kill(); },
  };
  return m;
}
