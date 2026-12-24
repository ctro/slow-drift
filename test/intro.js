// The first drum hit of a world against the ones after it: once it came out three to six times too loud. node test/intro.js
const { KINDS, sound } = require('./lib.js'); let bad = 0; const r = [];
for (const [k, n] of [['dusk', 256], ['fern', 273], ['islands', 317], ['tide', 475], ['canopy', 721], ['marsh', 889]]) {
  const s = sound(['render', KINDS.indexOf(k), n, 20], { ONLY: 'drum' }), a = s.L || s[0], w = 2205, p = [];
  for (let i = 0; i + w < a.length; i += w) { let m = 0; for (let j = i; j < i + w; j++) m = Math.max(m, Math.abs(a[j])); p.push(m); }
  const f = p.findIndex(x => x > .02), first = Math.max(...p.slice(f, f + 12)), later = p.slice(f + 30).sort((x, y) => y - x)[Math.floor((p.length - f - 30) * .03)], q = first / later; r.push(q);
  console.log((q < 2 ? 'ok   ' : 'FAIL ') + k + ' ' + n + ': first hit ' + q.toFixed(2) + ' times the later ones'); if (!(q < 2)) bad = 1; }
process.exit(bad);
