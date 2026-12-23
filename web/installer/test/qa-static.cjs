// SPDX-License-Identifier: GPL-3.0-only
// QA (installer), no browser: the manifest against the real packages (size, SHA-256, identity, board, version, the
// checks of js/pkg.js), every package refused under every OTHER model's entry, the published copy (docs/install) equal
// to web/installer, no -test package published, the links and anchors the page uses, the ES/EN texts (same keys,
// same arguments, the same numbers in both), and the test harness' own defaults.
//   node web/installer/test/qa-static.cjs PKG_DIR
const fs = require("fs"), path = require("path"), crypto = require("crypto");
const { pathToFileURL } = require("url");
const HERE = path.join(__dirname, ".."), ROOT = path.join(HERE, "..", ".."), DOCS = path.join(ROOT, "docs");
const PKG = process.argv[2] || "/mnt/project-files/livenperf/paquetes/v1.4.2/";
let failed = 0, passed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(90)} ${c ? "ok" : "FAIL"}`); if (c) passed++; else failed++; };
const info = (what) => console.log(`${what.padEnd(90)} info`);
const sha = (b) => crypto.createHash("sha256").update(b).digest("hex");

(async () => {
  const P = await import(pathToFileURL(path.join(HERE, "js", "pkg.js")).href);
  const man = JSON.parse(fs.readFileSync(path.join(HERE, "packages.json"), "utf8"));
  const pub = JSON.parse(fs.readFileSync(path.join(DOCS, "install", "manifest.json"), "utf8"));
  ok(JSON.stringify(man) === JSON.stringify(pub), "docs/install/manifest.json = web/installer/packages.json");
  // (2.3.2, M-3) packages.json is for pages cached from 2.3.1 or before: the same, with the FM-1 off
  const old = JSON.parse(fs.readFileSync(path.join(DOCS, "install", "packages.json"), "utf8")), offFm1 = JSON.parse(JSON.stringify(man)); offFm1.models.fm1.enabled = false;
  ok(JSON.stringify(old) === JSON.stringify(offFm1), "docs/install/packages.json = the same with the FM-1 off");
  const rel = path.join(PKG, `packages-installer-${man.version}.json`);
  if (fs.existsSync(rel)) ok(JSON.stringify(JSON.parse(fs.readFileSync(rel))) === JSON.stringify(man), `PKG_DIR ${path.basename(rel)} = packages.json`);
  const sums = fs.existsSync(path.join(PKG, "SHA256SUMS.txt")) ? Object.fromEntries(fs.readFileSync(path.join(PKG, "SHA256SUMS.txt"), "utf8").trim().split("\n").map((l) => l.trim().split(/\s+\*?/)).map(([h, f]) => [f, h])) : {};
  const [X, Y, Z = "0"] = man.version.split(".");   // ("2.0": the identity says _567200)
  const NAME = { fm1: "FM-1", pro: "SMK-37 Pro", elite: "SMK-37 Elite" }, BOARD = { fm1: "fm1", pro: "smk", elite: "smk" };
  const raws = {};
  for (const [k, m] of Object.entries(man.models)) {
    const src = fs.readFileSync(path.join(PKG, m.src)), out = fs.readFileSync(path.join(DOCS, "install", "firmware", m.file));
    raws[k] = src;
    ok(src.length === m.size && sha(src) === m.sha256, `${k}: PKG_DIR/${m.src} size ${src.length} and SHA-256 = manifest`);
    if (sums[m.src]) ok(sums[m.src] === m.sha256, `${k}: SHA256SUMS.txt agrees`);
    ok(out.equals(src), `${k}: docs/install/firmware/${m.file} = PKG_DIR/${m.src} (byte for byte)`);
    ok(m.name === NAME[k] && P.modelOf(m.product) === m.name && m.board === BOARD[k], `${k}: name '${m.name}', product '${m.product}', board ${m.board} consistent`);
    ok(m.product.endsWith(`_567${X}${Y}${Z}`), `${k}: product ${m.product} carries the version ${man.version} (_567${X}${Y}${Z})`);
    ok(P.productOf(src) === m.product, `${k}: identity inside the package = ${P.productOf(src)}`);
    const { image } = P.deinterleave(src);
    ok(P.packageBoard(image) === m.board && !P.packageDamage(image) && P.hasLoaderMark(src), `${k}: package laid out for ${P.packageBoard(image)}, undamaged, LIVEnPERF loader inside`);
    try { await P.checkPackage(new Uint8Array(src), m); ok(true, `${k}: checkPackage() accepts it`); } catch (e) { ok(false, `${k}: checkPackage() ${e.message}`); }
    ok(m.file.includes(man.version) && !/-test/.test(m.file + m.src), `${k}: file ${m.file} names ${man.version}, not a -test build`);
    ok(m.enabled === true, `${k}: enabled`);
  }
  // every package under every other model's entry: refused (the Pro and the Elite only differ by identity)
  for (const [k, raw] of Object.entries(raws)) for (const [o, m] of Object.entries(man.models)) {
    if (k === o) continue;
    const pin = { ...m, size: raw.length, sha256: sha(raw) };      // even with its size and hash pinned by mistake
    let why = "accepted";
    try { await P.checkPackage(new Uint8Array(raw), pin); } catch (e) { why = e.message; }
    ok(why !== "accepted", `${k} package pinned under the ${o} entry: refused (${why})`);
  }
  // truncated packages: refused
  for (const n of [0, 100, 959, 960, 300000]) {
    let why = "accepted";
    try { await P.checkPackage(new Uint8Array(raws.fm1.subarray(0, n)), { ...man.models.fm1, size: n, sha256: sha(raws.fm1.subarray(0, n)) }); } catch (e) { why = e.message; }
    ok(why !== "accepted", `fm1 package cut to ${n} B (its own size+hash pinned): refused (${why})`);
  }
  // the published copy
  const fw = fs.readdirSync(path.join(DOCS, "install", "firmware"));
  ok(fw.length === 3 && !fw.some((f) => /-test/.test(f)), `docs/install/firmware: ${fw.join(", ")} (no -test)`);
  const html = fs.readFileSync(path.join(DOCS, "install", "index.html"), "utf8");
  const build = (/installer\.js\?v=([0-9a-f]+)/.exec(html) || [])[1];
  ok(!!build && html.replace(`?v=${build}`, "?v=@BUILD@") === fs.readFileSync(path.join(HERE, "index.html"), "utf8"), `docs/install/index.html = web/installer/index.html (build ${build})`);
  const srcOf = { "installer.js": path.join(HERE, "js", "installer.js"), "pkg.js": path.join(HERE, "js", "pkg.js"), "fm1ota.js": path.join(HERE, "..", "fm1ota.js"),
    "examples.js": path.join(HERE, "..", "editor", "js", "examples.js"), "proto.js": path.join(HERE, "..", "editor", "js", "proto.js"), "fm6.js": path.join(HERE, "..", "editor", "js", "fm6.js") };
  for (const [f, s] of Object.entries(srcOf)) {
    const p = fs.readFileSync(path.join(DOCS, "install", "js", f), "utf8");
    const vs = [...p.matchAll(/\?v=([0-9a-f]+)/g)].map((m) => m[1]);
    ok(p.replace(/\?v=[0-9a-f]+/g, "") === fs.readFileSync(s, "utf8") && vs.every((v) => v === build), `docs/install/js/${f} = its source (imports ?v=${build})`);
  }
  // links and anchors
  for (const [href, anchor] of [["../editor/", null], ["../manual/", null], [man.recovery.en, "recovery"], [man.recovery.es, "recovery"]]) {
    const f = path.join(DOCS, "install", href.split("#")[0], "index.html");
    const ex = fs.existsSync(f), has = ex && (!anchor || new RegExp(`id="${anchor}"`).test(fs.readFileSync(f, "utf8")));
    ok(has, `link ${href} from /install/: ${path.relative(DOCS, f)}${anchor ? " #" + anchor : ""} exists`);
  }
  const esRec = fs.readFileSync(path.join(DOCS, "manual", "es", "index.html"), "utf8"), enRec = fs.readFileSync(path.join(DOCS, "manual", "index.html"), "utf8");
  ok(/XIAO/.test((/id="recovery"[\s\S]{0,6000}/.exec(enRec) || [""])[0]) && /XIAO/.test((/id="recovery"[\s\S]{0,6000}/.exec(esRec) || [""])[0]), "manual #recovery (EN and ES) speaks of the XIAO");
  // the texts
  const js = fs.readFileSync(path.join(HERE, "js", "installer.js"), "utf8");
  const tsrc = js.slice(js.indexOf("const T = {"), js.indexOf("\n};\n", js.indexOf("const T = {")) + 3);
  const T = new Function(tsrc + "; return T;")();
  const ke = Object.keys(T.en), ks = Object.keys(T.es);
  ok(ke.length === ks.length && ke.every((k) => k in T.es), `ES and EN: the same ${ke.length} keys (${ke.filter((k) => !(k in T.es)).concat(ks.filter((k) => !(k in T.en))).join(",") || "none missing"})`);
  const args = ["9.9.9", "1.2.3", "SMK-37 Pro", "SMK-37 Elite", "X"];
  const nums = (s) => (String(s).match(/\d+(?:[.,]\d+)?/g) || []).map((x) => x.replace(",", ".")).sort().join(" ");
  const badNums = [];
  for (const k of ke) {
    const e = T.en[k], s = T.es[k];
    if (typeof e !== typeof s || (typeof e === "function" && e.length !== s.length)) { badNums.push(k + "(args)"); continue; }
    const a = typeof e === "function" ? e(...args) : e, b = typeof s === "function" ? s(...args) : s;
    if (nums(a) !== nums(b)) badNums.push(`${k}: EN[${nums(a)}] ES[${nums(b)}]`);
  }
  ok(!badNums.length, `ES and EN: the same arguments and the same numbers in every text (${badNums.join("; ") || "all equal"})`);
  const same = ke.filter((k) => typeof T.en[k] === "string" && T.en[k] === T.es[k] && /[a-z]{4}/.test(T.en[k]));
  info(`ES equal to EN (not translated or a name): ${same.join(", ")}`);
  const codes = [...fs.readFileSync(path.join(HERE, "..", "fm1ota.js"), "utf8").matchAll(/fail\("(\w+)"/g)].map((m) => m[1]);
  const used = ke.filter((k) => codes.includes(k) || new RegExp(`["'\`]${k}["'\`]`).test(js.replace(tsrc, "")) || new RegExp(`data-t="${k}"`).test(fs.readFileSync(path.join(HERE, "index.html"), "utf8")) || Object.values(man.models).some((m) => m.note === k || m.warn === k));
  info(`texts never shown with this manifest/code: ${ke.filter((k) => !used.includes(k)).join(", ")}`);
  // the editor's own labels, as the ES installer names them
  const i18n = fs.readFileSync(path.join(HERE, "..", "editor", "js", "i18n.js"), "utf8");
  const tabs = [...i18n.matchAll(/tabUsers: "([^"]+)"/g)].map((m) => m[1]);
  const esTab = [null, tabs.includes("Library") ? tabs[tabs.indexOf("Library") + 1] : null];   // (the last EN/ES pair that says Library)
  const esLib = ["exOff", "exNote", "exNoSlot", "exNoUnit", "exLater"].filter((k) => /Library/.test(typeof T.es[k] === "function" ? T.es[k]("X") : T.es[k]));
  ok(!esLib.length || !esTab[1] || esTab[1] === "Library", `ES installer names the editor tab as the ES editor shows it (editor ES: '${esTab[1]}'; installer ES says 'Library' in ${esLib.join(", ")})`);
  ok(!/Español|English/.test(T.en.title + T.es.title) && T.en.other === "Español" && T.es.other === "English", "language button: EN page offers 'Español', ES page offers 'English'");
  // the test harness itself
  const ic = fs.readFileSync(path.join(HERE, "test", "install.cjs"), "utf8");
  const def = (/process\.argv\[2\] \|\| "([^"]+)"/.exec(ic) || [])[1];
  ok(def && fs.existsSync(path.join(def, man.models.fm1.src)), `install.cjs default PKG_DIR '${def}' holds the ${man.version} packages`);
  const stale = [...ic.matchAll(/"([^"]*\b(?:0\.7|0\.8)\b[^"]*)"/g)].map((m) => m[1]).filter((s) => /Install|manifest/.test(s));
  ok(!stale.length, `install.cjs check labels name the current version (stale: ${stale.join(" | ") || "none"})`);
  // the example samples the page lists (KB shown next to each)
  const exi = path.join(DOCS, "samples", "examples", "index.json");
  if (fs.existsSync(exi)) {
    const idx = JSON.parse(fs.readFileSync(exi));
    const bad = idx.filter((x) => { const f = path.join(DOCS, "samples", "examples", x.id + ".bin"); return !fs.existsSync(f) || fs.statSync(f).size !== x.bytes || sha(fs.readFileSync(f)) !== x.sha256; });
    ok(!bad.length, `docs/samples/examples: ${idx.length} sets, size and SHA-256 as index.json (${bad.map((x) => x.id).join(",") || "all"})`);
  }
  console.log(failed ? `QA STATIC: ${failed} FAIL, ${passed} ok` : `QA STATIC: all ${passed} ok`);
  process.exit(failed ? 1 : 0);
})().catch((e) => { console.error(e); process.exit(1); });
