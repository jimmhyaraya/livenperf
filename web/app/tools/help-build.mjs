// SPDX-License-Identifier: GPL-3.0-only OR MIT
// Copyright (C) 2026 ARAMAR SpA. Dual licence: see LICENSING-APP.txt at the root of the repository.
// Package 5 DISCOVER: the help that follows the unit is the manual's own "Every screen" annex (Marketing's text,
// EN and ES), taken at publish time: node tools/help-build.mjs <docs/manual> <out dir>. Writes help.json and copies
// the screenshots it uses into <out>/help-img/.
import { readFileSync, writeFileSync, mkdirSync, copyFileSync, existsSync } from "node:fs";
import { join } from "node:path";

const [, , man, out] = process.argv;
const ent = (s) => s.replace(/&#x([0-9a-f]+);/gi, (_, h) => String.fromCodePoint(parseInt(h, 16))).replace(/&#(\d+);/g, (_, d) => String.fromCodePoint(+d))
  .replace(/&quot;/g, '"').replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&nbsp;/g, " ").replace(/&amp;/g, "&");
const text = (h) => ent(h.replace(/<br\s*\/?>/gi, "\n").replace(/<[^>]+>/g, "")).replace(/[ \t]+/g, " ").trim();

export function annex(html, id) {
  const i = html.indexOf(`id="${id}"`), j = html.indexOf("</section>", i);
  if (i < 0) throw new Error("no annex " + id);
  const out = [];
  let grp = "";
  for (const m of html.slice(i, j < 0 ? undefined : j).matchAll(/<li class="(grp|scr)"[^>]*>([\s\S]*?)<\/li>/g)) {
    if (m[1] === "grp") { grp = text(m[2]); continue; }
    const img = (m[2].match(/<img src="([^"]+)"/) || [])[1] || "";
    const b = (m[2].match(/<b>([\s\S]*?)<\/b>/) || [])[1] || "";
    const head = text(b), num = +(head.match(/^(\d+)\./) || [])[1] || 0;
    const rest = text(m[2].replace(/<img[^>]*>/, "").replace(/<b>[\s\S]*?<\/b>/, ""));
    const title = head.replace(/^\d+\.\s*/, "").trim();
    const sub = (rest.match(/^\(([^)]*)\)/) || [])[1] || "";
    out.push({ n: num, title, sub, text: rest.replace(/^\([^)]*\)\s*/, "").trim(), img: img.replace(/^.*\//, ""), grp });
  }
  return out;
}

if (man && out) {
  const en = annex(readFileSync(join(man, "index.html"), "utf8"), "screens");
  const es = annex(readFileSync(join(man, "es/index.html"), "utf8"), "pantallas");
  mkdirSync(join(out, "help-img"), { recursive: true });
  for (const e of en) if (e.img && existsSync(join(man, "nav/img", e.img))) copyFileSync(join(man, "nav/img", e.img), join(out, "help-img", e.img));
  writeFileSync(join(out, "help.json"), JSON.stringify({ en, es }));
  console.log(`help: ${en.length} screens (EN), ${es.length} (ES)`);
}
