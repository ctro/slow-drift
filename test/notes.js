// Is every world still composed the same? Saved worlds and world numbers must not change by accident.
// node test/notes.js [--keep]: --keep records them as they are now, after a change on purpose.
const { KINDS, many, world } = require('./lib.js'), fs = require('fs'), crypto = require('crypto'), f = __dirname + '/notes.json', PER = 6, SECS = 260;
const SETS = [[.5, .4137, .5, .45], [.83, .7731, .23, .93], [.31, .1713, .87, .67]], jobs = [], names = [];
KINDS.forEach((kind, k) => { for (let i = 0; i < PER; i++) { const num = 1 + i * 37 % 999; names.push(kind + ' ' + num); jobs.push(['compose', k, num, Math.floor(SECS * 98 / 15), ...SETS[i % 3]]); } });
many(jobs).then(r => { let n = 0; const now = Object.fromEntries(r.map((l, i) => { n += l.length; return [names[i], crypto.createHash('sha1').update(l.join('\n')).digest('hex').slice(0, 12)]; }));
  if (process.argv.includes('--keep')) { fs.writeFileSync(f, JSON.stringify(now, null, 1) + '\n'); return console.log('kept', names.length, 'worlds,', n, 'notes, hits and chords'); }
  const was = JSON.parse(fs.readFileSync(f)), bad = names.filter(x => was[x] !== now[x]); if (bad.length) console.log('FAIL', bad.length, 'worlds are composed differently:', bad.slice(0, 8).join(', '), '\n  on purpose? node test/notes.js --keep'); else console.log('all', names.length, 'worlds the same,', n, 'notes, hits and chords'); process.exitCode = bad.length ? 1 : 0; });
