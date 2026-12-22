// SPDX-License-Identifier: GPL-3.0-only
// QA Web: every QA script of the editor, the installer and the emulators, in one run.
// A FAIL line that matches a known open finding (known.txt: "QW-id | regex") is reported and does not fail the run;
// any other FAIL, or a script that stops without its summary, fails it. A known finding no longer seen is said, so its
// line can be taken out of known.txt (then the check is required again).
// Needs Playwright and docs/ served on :8766 (cd docs && python3 -m http.server 8766).
//   NODE_PATH=$(npm root -g) node web/editor/test/qa/run.cjs PKG_DIR [script-name-filter]
// PKG_DIR: the installer's packages under their packages.json "src" names (CI: built from docs/install/firmware).
const { spawn } = require("node:child_process");
const fs = require("node:fs"), path = require("node:path");
const ROOT = path.resolve(__dirname, "../../../..");
const PKG = process.argv[2], ONLY = process.argv[3] ? new RegExp(process.argv[3]) : null;
if (!PKG) { console.error("usage: run.cjs PKG_DIR [filter]"); process.exit(2); }
const E = "web/editor/test/qa/", I = "web/installer/test/", T = "tests/qa/";
const JOBS = [
  ...["songs", "pedals-grooves", "backup", "files", "i18n", "cross", "emu", "names", "kit"].map((n) => ({ f: E + `qa-set-${n}.cjs` })),
  { f: E + "qa-set-emu.cjs", name: "qa-set-emu (2.0)", env: { QA_EMU: "/emu-2.0/" } },
  ...["browser", "song", "library", "userfull", "faders", "pat", "i18n", "emu"].map((n) => ({ f: E + `qa-snd-${n}.cjs` })),
  ...["static", "flows", "cut", "ui"].map((n) => ({ f: I + `qa-${n}.cjs`, args: [PKG] })),
  ...["page", "tree23", "smk"].map((n) => ({ f: T + `qa-emu-${n}.cjs` })),
  { f: T + "qa-emu-screens.cjs", env: { EMU_PATHS: "emu-2.0" } },   // (2.0's tree of five levels; /emu/ has 2.3's: tree23)
].filter((j) => !ONLY || ONLY.test(j.name || j.f));
const known = fs.readFileSync(path.join(__dirname, "known.txt"), "utf8").split("\n")
  .map((l) => l.trim()).filter((l) => l && !l.startsWith("#"))
  .map((l) => { const i = l.indexOf("|"); return { id: l.slice(0, i).trim(), re: new RegExp(l.slice(i + 1).trim()), seen: 0 }; });
const isFail = (l) => /\bFAIL\b/.test(l) && !/\d+ ok, \d+ FAIL|\d+ FAIL, \d+ ok/.test(l);
const isSummary = (l) => /\d+ ok, \d+ FAIL|\d+ FAIL, \d+ ok|: (all tests )?OK\b|tests OK|: all \d+ ok/.test(l);
function run(j) {
  return new Promise((res) => {
    const out = [];
    const c = spawn(process.execPath, [j.f, ...(j.args || [])], { cwd: ROOT, env: { ...process.env, ...(j.env || {}) } });
    const t = setTimeout(() => c.kill("SIGKILL"), 25 * 60 * 1000);
    c.stdout.on("data", (d) => out.push(d)); c.stderr.on("data", (d) => out.push(d));
    c.on("close", (code) => { clearTimeout(t); res({ code, text: Buffer.concat(out).toString() }); });
  });
}
(async () => {
  const N = Number(process.env.QA_JOBS || 3), q = JOBS.slice(), results = [];
  await Promise.all(Array.from({ length: N }, async () => { for (let j; (j = q.shift());) {
    const t0 = Date.now(), r = await run(j), lines = r.text.split("\n");
    const fails = lines.filter(isFail), unk = [], kn = [];
    for (const l of fails) { const k = known.find((k) => k.re.test(l)); if (k) { k.seen++; kn.push(k.id); } else unk.push(l); }
    const summary = lines.some(isSummary);
    const bad = unk.length > 0 || (r.code !== 0 && fails.length === 0) || !summary;
    results.push({ name: j.name || path.basename(j.f), bad, unk, kn, code: r.code, summary, tail: lines.slice(-12).join("\n"), s: ((Date.now() - t0) / 1000).toFixed(0) });
    console.log(`${bad ? "FAIL" : "ok  "} ${j.name || j.f} (${results.at(-1).s} s; known: ${[...new Set(kn)].join(" ") || "-"})`);
    if (bad) { for (const l of unk) console.log("     new: " + l.slice(0, 300)); if (!summary || (r.code !== 0 && !fails.length)) console.log("     stopped without its summary:\n" + results.at(-1).tail); }
  } }));
  const gone = known.filter((k) => !k.seen && !ONLY);
  if (gone.length) console.log("known findings no longer seen (take them out of known.txt): " + gone.map((k) => k.id).join(", "));
  const nBad = results.filter((r) => r.bad).length;
  console.log(`QA web: ${results.length - nBad} scripts ok, ${nBad} failed; known open findings seen: ${known.filter((k) => k.seen).length}`);
  process.exit(nBad ? 1 : 0);
})();
