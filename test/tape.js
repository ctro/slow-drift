// The tape: pitch wobble in cents from full light down, on one steady tone. node test/tape.js
const { SR, sound } = require('./lib.js'), wob = []; let fail = 0;
for (const light of [1, .9, .75, .6, .5, .25, 0]) { const [x] = sound(['tape', light, 20]), c = [], M = 441; let was = null;
  for (let i = SR; i + M < x.length; i += M) { let a = 0, b = 0; for (let k = 0; k < M; k++) { const t = 2 * Math.PI * 440 * (i + k) / SR, w = 1 - Math.cos(2 * Math.PI * k / M); a += x[i + k] * w * Math.cos(t); b -= x[i + k] * w * Math.sin(t); } const ph = Math.atan2(b, a);   // the tone's phase, a hundred times a second
    if (was !== null) { let d = ph - was; d -= 2 * Math.PI * Math.round(d / 2 / Math.PI); c.push(1200 * Math.log2(1 + d / (2 * Math.PI) * SR / M / 440)); } was = ph; }
  const s = c.slice().sort((p, q) => p - q), slow = c.map((_, i) => { const q = c.slice(Math.max(0, i - 9), i + 10); return q.reduce((p, r) => p + r) / q.length; });
  const fl = c.map((y, i) => Math.abs(y - slow[i])).sort((p, q) => p - q)[c.length >> 1] * 1.48, lo = s[s.length * .03 | 0], hi = s[s.length * .97 | 0]; wob.push(hi - lo); const bad = !(Math.abs(hi + lo) < 12 && hi - lo < 90); if (bad) fail++; console.log(bad ? 'FAIL' : 'ok  ', `light ${light}`.padEnd(11), 'wow', lo.toFixed(1), 'to', hi.toFixed(1), 'cents, flutter', fl.toFixed(1)); }
if (!(wob[0] < 6 && wob[6] > wob[0] * 3)) { fail++; console.log('FAIL: clean when bright, worn when dark'); } process.exitCode = fail ? 1 : 0;
