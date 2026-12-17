// SPDX-License-Identifier: GPL-3.0-only
// Screenshots of test/graphs-gallery.html (every engine's pictures), one PNG per engine:
//   node test/graphs-gallery.cjs OUTDIR [FONT.ttf] [ENGINE,...]
const http = require("http"), fs = require("fs"), path = require("path");
const { chromium } = require("playwright");
const root = path.join(__dirname, ".."), out = process.argv[2] || "/tmp/graphs", font = process.argv[3], only = process.argv[4];
const types = { ".js": "text/javascript", ".mjs": "text/javascript", ".html": "text/html", ".ttf": "font/ttf" };
const srv = http.createServer((q, r) => {
  const u = decodeURIComponent(q.url.split("?")[0]);
  const f = u === "/font/lnp.ttf" && font ? font : u === "/font/lnpbig.ttf" && font ? font.replace(/lnp\.ttf$/, "lnpbig.ttf") : path.join(root, path.normalize(u));
  if (!f.startsWith(root) && !f.startsWith(path.dirname(font || "/nonexistent"))) { r.writeHead(403); return r.end(); }
  fs.readFile(f, (e, b) => { if (e) { r.writeHead(404); return r.end(); } r.writeHead(200, { "content-type": types[path.extname(f)] || "application/octet-stream" }); r.end(b); });
}).listen(0, async () => {
  fs.mkdirSync(out, { recursive: true });
  const b = await chromium.launch(), pg = await b.newPage({ viewport: { width: 1400, height: 900 }, deviceScaleFactor: 1 });
  const errs = []; pg.on("console", (m) => m.type() !== "log" && errs.push(m.text())); pg.on("pageerror", (e) => errs.push(String(e)));
  const base = `http://localhost:${srv.address().port}/test/graphs-gallery.html`;
  const screens = (process.env.SCREENS || "").split(" ").filter(Boolean);   // SCREENS="ANALOG FM6:BRASS SECT ANALOG::6": the 2 x 2 screen at 1280
  if (screens.length) {
    await pg.setViewportSize({ width: 1280, height: 800 });
    for (const s of screens) {
      const [e, x, t] = s.split(":");
      await pg.goto(`http://localhost:${srv.address().port}/test/graphs-screen.html?e=${e}` + (x ? `&x=${encodeURIComponent(x.replace(/_/g, " "))}` : "") + (t ? `&touch=${t}` : ""));
      await pg.waitForSelector("body[data-done]");
      await pg.screenshot({ path: path.join(out, `pantalla-${s.replace(/[: ]/g, "-")}.png`), fullPage: true });
    }
    if (errs.length) console.log("page errors:\n" + errs.join("\n"));
    console.log("screens:", out); await b.close(); srv.close(); return;
  }
  const { ENGINES } = await import(path.join(root, "js/graphs.js"));
  for (const name of Object.keys(ENGINES)) {
    if (only && !only.split(",").includes(name)) continue;
    await pg.goto(`${base}?e=${name}`); await pg.waitForSelector("body[data-done]");
    await pg.screenshot({ path: path.join(out, `${name}.png`), fullPage: true });
  }
  if (errs.length) console.log("page errors:\n" + errs.join("\n"));
  console.log("gallery:", out); await b.close(); srv.close();
});
