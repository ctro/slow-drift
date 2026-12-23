// Does every kind of world still sound the same? Level, tone by band and width of a short listen, against test/sound.json.
// node test/sound.js [--keep]: --keep records them as they are now, after a change on purpose.
const { SR, KINDS, sound, db } = require('./lib.js'), fs = require('fs'), f = __dirname + '/sound.json', HZ = [120, 300, 800, 2000, 5000];
const look = k => { const [L, R] = sound(['render', k, 9, 12]), a = HZ.map(h => 1 - Math.exp(-6.2832 * h / SR)), s = [0, 0, 0, 0, 0], e = [0, 0, 0, 0, 0, 0]; let sd = 0, md = 0, pk = 0, bad = 0, n = 0;
  for (let i = SR * 3; i < L.length; i++, n++) { const m = L[i] + R[i], d = L[i] - R[i]; if (!isFinite(m)) bad++; md += m * m; sd += d * d; pk = Math.max(pk, Math.abs(L[i]), Math.abs(R[i])); let p = 0; for (let j = 0; j < 5; j++) { s[j] += (m - s[j]) * a[j]; e[j] += (s[j] - p) ** 2; p = s[j]; } e[5] += (m - p) ** 2; }
  return { bad, pk, v: [db((md + sd) / n / 4), db(sd) - db(md), ...e.map(x => db(x / n / 4))].map(x => +x.toFixed(1)) }; };
const keep = process.argv.includes('--keep'), was = keep ? {} : JSON.parse(fs.readFileSync(f)), now = {}; let fail = 0;
KINDS.forEach((kind, k) => { const { bad, pk, v } = look(k); now[kind] = v; const w = was[kind] || v, off = bad || pk > 1 || v.some((x, i) => Math.abs(x - w[i]) > (i < 2 ? 1.5 : 2.5) && !(i > 1 && w[i] < -52 && x < -50)); if (off) { fail++; console.log('FAIL', kind, 'level, width, six bands:', w.join(' '), '->', v.join(' '), 'peak', pk.toFixed(2), bad ? 'BROKEN' : ''); } });
if (keep) { fs.writeFileSync(f, '{\n' + KINDS.map(k => ` "${k}": [${now[k]}]`).join(',\n') + '\n}\n'); console.log('kept'); } else console.log(KINDS.length - fail, 'of', KINDS.length, 'kinds sound the same'); process.exitCode = fail ? 1 : 0;
