// SPDX-License-Identifier: GPL-3.0-only
// The editor on board, from the same sources as the site's (web/editor/box.sh): node tools/onboard.mjs box|vibe OUT ESBUILD
// One classic script (no modules: the VIBE's window may not take them, and a phone asks for one file instead of eighty), nothing from the network.
//   box:  index.html, editor.js, editor.css, fonts, the languages and the sound packs, each with its .gz
//   vibe: index.html, editor.js, editor.css with the fonts inside; no storage of the browser's: what it keeps is kept while it is open
import { readFileSync, writeFileSync, mkdirSync, rmSync, readdirSync, copyFileSync, existsSync, statSync } from "node:fs"; import path from "node:path"; import { gzipSync } from "node:zlib"; import { createHash } from "node:crypto"; import { fileURLToPath, pathToFileURL } from "node:url";
const [host, out, esb] = process.argv.slice(2), dir = path.resolve(path.dirname(fileURLToPath(import.meta.url)), ".."); if (!["box", "vibe"].includes(host) || !out || !esb) throw new Error("node tools/onboard.mjs box|vibe OUT ESBUILD");
const { build } = await import(pathToFileURL(esb).href).then((m) => m.default || m), rd = (f) => readFileSync(path.join(dir, f), "utf8"), vibe = host === "vibe", version = /EDITOR_VERSION = "([^"]+)"/.exec(rd("js/app.js"))[1];
const mem = `const m = new Map(), s = { getItem: (k) => (m.has(String(k)) ? m.get(String(k)) : null), setItem: (k, v) => { m.set(String(k), String(v)); }, removeItem: (k) => { m.delete(String(k)); }, clear: () => m.clear(), key: (i) => [...m.keys()][i] ?? null, get length() { return m.size; } };\nexport { s as localStorage, s as sessionStorage };`;
const swap = { name: "lnp", setup(b) {
  b.onLoad({ filter: /\.js$/ }, (a) => { let t = readFileSync(a.path, "utf8"); const f = path.basename(a.path);
    if (f === "host.js") t = t.replace('HOST = "web"', `HOST = "${host}"`); if (f === "community-config.js") t = 'export const COMMUNITY = { url: "", key: "" };';
    if (vibe) t = t.replaceAll("globalThis.localStorage", "localStorage").replace(/https:\/\/(?=[a-z.]*github)/g, "");   // (no network there: an address is only a name to read)
    return { contents: t.replace(/import\((["'])(\.\/[a-z0-9-]+\.js)\1\s*\+\s*(?:q\b|new URL\(import\.meta\.url\)\.search)\)/g, 'import("$2")'), loader: "js" }; });
  b.onResolve({ filter: /^lnp-mem$/ }, () => ({ path: "lnp-mem", namespace: "lnp" })); b.onLoad({ filter: /.*/, namespace: "lnp" }, () => ({ contents: mem, loader: "js" }));
} };
const r = await build({ entryPoints: [path.join(dir, "js/app.js")], bundle: true, format: "iife", target: ["safari15", "chrome90"], charset: "utf8", legalComments: "none", minifyWhitespace: true, minifySyntax: true, write: false, plugins: [swap], define: { "import.meta.url": '"vibe:/"' }, ...(vibe ? { inject: ["lnp-mem"] } : {}), logLevel: "error" });
const js = `// SPDX-License-Identifier: GPL-3.0-only\n// LIVEnPERF's editor ${version} on board. Copyright (C) 2026 ARAMAR SpA. Source: ${vibe ? "" : "https://"}github.com/jimmhyaraya/livenperf (web/editor)\n` + r.outputFiles[0].text;
if (/\bimport\(/.test(js.replace(/`[^`]*`|"[^"\n]*"/g, ""))) throw new Error("a module is still asked for at run time");
let html = rd("index.html"); const sheets = [...html.matchAll(/<link rel="stylesheet" href="([^"?]+)[^>]*>\n/g)].map((m) => m[1]); const b64 = (f) => readFileSync(path.join(dir, "fonts", f)).toString("base64");
let css = sheets.map(rd).join("\n").replace(/url\(\.\.\/fonts\/([a-z]+\.ttf)[^)]*\)/g, (_, f) => (vibe ? `url(data:font/ttf;base64,${b64(f)})` : `url(fonts/${f})`));
const build8 = createHash("sha256").update(js + css + html).digest("hex").slice(0, 8);
html = html.replace(/<link rel="stylesheet"[^>]*>\n/g, "").replace("</head>", `<link rel="stylesheet" href="editor.css?v=${build8}">\n</head>`).replace(/<script type="module"[^>]*><\/script>/, `<script src="editor.js?v=${build8}"></script>`).replace(/@VERSION@/g, version).replace(/@BUILD@/g, build8).replace(/<footer[\s\S]*?<\/footer>\n/, "");
// (vibe-editor.js is the program's own, put beside this page by it: it makes window.vibe)
if (vibe) { html = html.replace('<script src="editor.js', '<script src="vibe-editor.js"></script>\n<script src="editor.js'); const pick = "data:image/svg+xml;base64," + readFileSync(path.join(dir, "pick.svg")).toString("base64"); html = html.replaceAll('"pick.svg"', `"${pick}"`).replace(/\?v=[0-9a-f]{8}/g, ""); }
rmSync(out, { recursive: true, force: true }); mkdirSync(out, { recursive: true }); const wr = (f, t) => { mkdirSync(path.dirname(path.join(out, f)), { recursive: true }); writeFileSync(path.join(out, f), t); };
wr("index.html", html); wr("editor.css", css); wr("editor.js", vibe ? js.replaceAll('"pick.svg"', `"data:image/svg+xml;base64,${readFileSync(path.join(dir, "pick.svg")).toString("base64")}"`) : js);
if (!vibe) { copyFileSync(path.join(dir, "pick.svg"), path.join(out, "pick.svg")); for (const d of ["fonts", "lang"]) for (const f of readdirSync(path.join(dir, d))) { if (statSync(path.join(dir, d, f)).isFile()) wr(`${d}/${f}`, readFileSync(path.join(dir, d, f))); } }
const walk = (d) => readdirSync(d, { withFileTypes: true }).flatMap((e) => (e.isDirectory() ? walk(path.join(d, e.name)) : [path.join(d, e.name)])); let raw = 0, gz = 0;
for (const f of walk(out)) { const t = readFileSync(f), g = gzipSync(t, { level: 9 }); raw += t.length; gz += g.length; if (!vibe) writeFileSync(f + ".gz", g); }
if (vibe && raw > 2 * 1024 * 1024) throw new Error(`${raw} bytes: the VIBE takes 2 MB`); if (existsSync(path.join(out, "js"))) throw new Error("js");
console.log(`${host}: ${out} (version ${version}, build ${build8}, ${Math.round(raw / 1024)} KB, ${Math.round(gz / 1024)} KB compressed)`);
