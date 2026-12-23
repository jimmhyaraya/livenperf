// SPDX-License-Identifier: GPL-3.0-only
// The install page's packages.json and SHA256-site.txt, from the packages themselves: identity, size and SHA-256
// read from each .fwsc, then checked with the function the installer runs in the browser.
// node tools/yei_page.mjs <page folder> <folder with the .fwsc>
import { readFileSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { join } from "node:path";
import { checkPackage, modelOf, productOf } from "../../docs/install/js/pkg.js";

const [page, packages] = process.argv.slice(2);
const sha = (b) => createHash("sha256").update(b).digest("hex");
const manifest = join(page, "packages.json"), list = join(page, "SHA256-site.txt");
const j = JSON.parse(readFileSync(manifest, "utf8")), firmware = {}, products = new Set();
for (const m of Object.values(j.models)) {
  const b = new Uint8Array(readFileSync(join(packages, m.file)));
  m.product = productOf(b);
  if (modelOf(m.product) !== m.name) throw new Error(`${m.file} is for ${m.product}, not ${m.name}`);
  m.size = b.length;
  m.sha256 = sha(b);
  firmware["firmware/" + m.file] = m.sha256;
  products.add(m.product.split("_")[1]);
  await checkPackage(b, m);
  console.log("ok", m.file, m.product);
}
if (products.size !== 1) throw new Error("the packages are of different builds: " + [...products]);
writeFileSync(manifest, JSON.stringify(j, null, 1) + "\n");
writeFileSync(list, readFileSync(list, "utf8").trim().split("\n").map((l) => {
  const n = l.split(/\s+/)[1];
  return `${firmware[n] ?? sha(readFileSync(join(page, n)))}  ${n}\n`;
}).join(""));
