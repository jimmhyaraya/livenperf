// SPDX-License-Identifier: GPL-3.0-only
import assert from "node:assert/strict";
import { filterResponse, oscSample } from "../js/viz.js";
const fr = [50, 200, 1000, 4000, 16000];
const lp = filterResponse("LP", 1000, 0.707, fr);
assert.ok(lp[0] > -1 && lp[1] > -1, "passband flat");
assert.ok(lp[3] < -20 && lp[4] < lp[3], "low pass attenuates above cutoff");
assert.ok(Math.abs(lp[2] + 3) < 0.2, "-3 dB at cutoff");
const rs = filterResponse("LP", 1000, 8, fr);
assert.ok(rs[2] > lp[2] + 10, "resonance raises the peak");
const hp = filterResponse("HP", 1000, 0.707, fr);
assert.ok(hp[0] < -30 && hp[4] > -1, "high pass attenuates below cutoff");
const bp = filterResponse("BP", 1000, 2, fr);
assert.ok(bp[2] > bp[0] && bp[2] > bp[4], "band pass peaks at cutoff");
assert.ok(Math.abs(oscSample("SIN", 0.25)) > 0.99 && oscSample("SQR", 0.1, 0.5, 1) !== undefined);
console.log("viz ok");
