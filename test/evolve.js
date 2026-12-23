// An hour in a world, notes only: how often it changes, how far it gets, whether it goes stale. node test/evolve.js [evolution knob] [worlds a kind]
const { KINDS, many } = require('./lib.js'), d = +(process.argv[2] ?? .45), N = +(process.argv[3] || 6), avg = a => a.reduce((x, y) => x + y, 0) / Math.max(1, a.length), pc = x => (100 * x).toFixed(0).padStart(3) + '%';
const parse = l => { const [h, w, prog, motif, fixed] = l.split('|'), [t, at] = h.split(' '); return { t, at: +at, p: [...w.split(' '), prog, motif], fixed }; }, far = (a, b) => a.p.filter((x, i) => x !== b.p[i]).length / a.p.length;
const jobs = KINDS.flatMap((_, k) => Array.from({ length: N }, (_, s) => ['hour', k, (s + 1) * 13, d]));
many(jobs).then(r => { let fail = 0; const every = []; KINDS.forEach((kind, k) => { const at = { 5: [], 10: [], 30: [], 60: [] }, gaps = [], homes = []; let same = 0, turns = 0;
    for (let s = 0; s < N; s++) { const l = r[k * N + s].map(parse), e = l.filter(x => x.t === 'E'); for (const x of l) if (x.t === 'A') at[x.at].push(far(x, l[0])); for (let i = 1; i < e.length; i++) { gaps.push(e[i].at - e[i - 1].at); turns++; if (!far(e[i], e[i - 1])) same++; } homes.push(new Set(e.map(x => x.p[9] + ' ' + x.p[10])).size); }
    const g = avg(gaps), bad = d > .3 && d < .6 && (g < 35 || g > 170 || same / turns > .1 || avg(at[30]) < .4); every.push(g); if (bad) fail++;
    console.log(bad ? 'FAIL' : 'ok  ', kind.padEnd(9), 'changes every', g.toFixed(0).padStart(3) + 's  different from the start after', [5, 10, 30, 60].map(m => m + ' min' + pc(avg(at[m]))).join(' '), ' empty changes', pc(same / turns), ' homes', avg(homes).toFixed(1)); });
  console.log('all kinds: a change every', avg(every).toFixed(0), 's'); process.exitCode = fail ? 1 : 0; });
