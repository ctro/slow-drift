// Scores numbered worlds. node test/worlds.js [how many per kind] [first number], or exact ones: node test/worlds.js porch:291 tide:522
// OUT=scores.json keeps the numbers for test/why.js.
const { KINDS, many, world } = require('./lib.js'), fs = require('fs'), db = x => 20 * Math.log10(x + 1e-9);
// What a good world measures like. All levels are above 150 Hz: what a small speaker can play.
const RULES = {
  beat:   { why: 'drums against everything else, dB', lo: k => ({ tide: -26, peaks: -26 }[k] || -20), hi: () => -2 },
  lead:   { why: 'melody against everything else, dB', lo: () => -15, hi: () => 4 },
  clash:  { why: 'share of time two loud notes grind', lo: () => 0, hi: () => .12 },
  notes:  { why: 'melody notes a second', lo: () => .15, hi: () => 7 },
  range:  { why: 'different melody pitches', lo: () => 4, hi: () => 40 },
  hits:   { why: 'drum hits a bar', lo: () => 1, hi: () => 16 },
  peak:   { why: 'highest peak', lo: () => .15, hi: () => .93 },
  loud:   { why: 'loudness, dB', lo: () => -27, hi: () => -15 },
  bright: { why: 'tone, Hz', lo: () => 180, hi: () => 2600 },
};
const per = +process.argv[2] || 12, from = +process.argv[3] || 1, named = process.argv.slice(2).filter(x => x.includes(':')), t0 = Date.now();
const jobs = named.length ? named.map(x => [x.split(':')[0], +x.split(':')[1]]) : Array.from({ length: per }, (_, i) => KINDS.map(k => [k, from + i])).flat();
many(jobs.map(([k, n]) => ['score', KINDS.indexOf(k), n])).then(r => { const out = r.map((l, i) => { const [kind, num] = jobs[i], [f, nd, d, k, nk] = l.map(x => x.split(' ').map(Number)), w = world(KINDS.indexOf(kind), num);
    const m = { beat: db(d[0]) - db(nd[0]), lead: db(k[0]) - db(nk[0]), clash: f[4], notes: f[5], range: f[6], hits: f[7], peak: f[2], loud: db(f[1]), bright: f[3] };
    return { kind, num, m, fail: Object.keys(RULES).filter(q => !(m[q] >= RULES[q].lo(kind) && m[q] <= RULES[q].hi(kind))), w: [w.style, w.bar, w.bpm, w.keys, w.two, w.pad, w.bass, w.groove, w.kit].join(', ') }; });
  if (process.env.OUT) fs.writeFileSync(process.env.OUT, JSON.stringify(out)); console.log(out.length + ' worlds in ' + ((Date.now() - t0) / 1000).toFixed(0) + 's');
  const med = a => a.sort((x, y) => x - y)[a.length >> 1]; console.log('middle values'); for (const k of KINDS) { const q = out.filter(x => x.kind === k); if (q.length) console.log(' ', k.padEnd(9), (q.filter(x => !x.fail.length).length + '/' + q.length + ' pass').padEnd(12), Object.keys(RULES).map(n => n + ' ' + med(q.map(x => x.m[n])).toFixed(n === 'clash' || n === 'peak' ? 2 : 1)).join('  ')); }
  const bad = out.filter(x => x.fail.length); console.log(out.length - bad.length, 'of', out.length, 'pass'); for (const b of bad.slice(0, 22)) console.log('  MISS', b.kind, b.num, b.fail.map(q => q + ' ' + b.m[q].toFixed(2)).join(', '), '|', b.w); });
