import ELK from 'elkjs/lib/elk.bundled.js';
import fs from 'fs';
const elk = new ELK();
const g = JSON.parse(fs.readFileSync('elk_in.json'));
const out = await elk.layout(g);
fs.writeFileSync('elk_out.json', JSON.stringify(out));
console.log(out.width, out.height);
