// Writes port/app/dsp/tables.h and port/app/looks.h from src/sounds.js.
const fs = require('fs'), B = require('../src/sounds.js'), K = Object.keys, out = [], w = x => out.push(x);
const f = x => { const s = String(+(+x).toPrecision(8)); return (/[.e]/.test(s) ? s : s + '.0') + 'f'; }, id = s => s.toUpperCase().replace(/[^A-Z0-9]+/g, '_'), q = s => JSON.stringify(s.replace(/\u266d/g, 'b').replace(/\u266f/g, '#'));
const uni = a => a.join(', '), LOOKS = ['blob', 'lines', 'grass', 'bars', 'beads', 'facets', 'pools', 'dashes', 'flakes', 'twigs', 'orbits', 'sunflower']; for (const k in B.KINDS) if (!LOOKS.includes(B.KINDS[k].look[0])) throw 'no look ' + k;
w('/* Made by port/gen_tables.js from src/sounds.js. Do not edit. */\n#pragma once\n#include <stdint.h>\n');
const P = ['saw','tri','sin','det','fr','fi','fd','cut','ce','cd','a','d','s','r','vib','trem','nz','sq','ks','br','kn','scoop','body','dec','dry','bow','late','hold','sw','lv'];
w(`typedef struct { float ${uni(P.map(p => p === 'sin' ? 'sine' : p))}; uint8_t ens, nform, two_vowels, plucked, nshape; int8_t pluck[4]; float form[4][3], form2[4][3], shape[4][3]; } patch_t;`);
const grid = (a, n) => '{' + Array.from({ length: n }, (_, i) => '{' + (a && a[i] ? a[i] : [0, 0, 0]).map(f).join(',') + '}').join(',') + '}';
const patch = m => { if (m.vow) throw 'old vowel patch'; return `{${P.map(p => f(m[p] || 0)).join(',')}, ${m.ens},${m.form ? m.form.length : 0},${m.form2 ? 1 : 0},${m.pluck ? 1 : 0},${m.shape ? m.shape.length : 0}, {${(m.pluck || [0, 0, 0, 0]).join(',')}}, ${grid(m.form, 4)}, ${grid(m.form2, 4)}, ${grid(m.shape, 4)}}`; };
const bank = (N, o) => { w(`enum { ${uni(K(o).map(n => N + '_' + id(n)))}, ${N}_N };`); w(`static const char *const ${N}_NAME[] = {${uni(K(o).map(q))}};`); };
const Bk = { PAD: B.PADS, KEY: B.KEYS, DRN: B.DRONES, BAS: B.BASSES }; for (const N in Bk) { bank(N, Bk[N]); w(`static const patch_t ${N}[] = {\n${K(Bk[N]).map(n => '  /* ' + n + ' */ ' + patch(Bk[N][n])).join(',\n')}\n};`); }
bank('TEX', B.TEXTURES); w(`static const float TEX[][4] = {${K(B.TEXTURES).map(t => '{' + B.TEXTURES[t].map(f) + '}')}};`);
bank('KIT', B.KITS); w(`typedef struct { float sf, sn, st, hc, hd; } kit_t; static const kit_t KIT[] = {${K(B.KITS).map(k => '{' + ['sf','sn','st','hc','hd'].map(x => f(B.KITS[k][x])) + '}')}};`);
bank('KICK', B.KICKS); const kk = ['f','drop','dt','d','on','h','n','nt','nc','lv']; w(`typedef struct { float ${kk} ; } kick_t; static const kick_t KICK[] = {${K(B.KICKS).map(k => '{' + kk.map(x => f(B.KICKS[k][x])) + '}')}};`);
const G = { ...B.GROOVES, ...B.SWAYS }, gn = K(G); bank('GRV', G); w(`#define GRV_SWAY ${K(B.GROOVES).length}   /* from here on: beats for bars of twelve */`);
w('typedef struct { uint8_t i, st; float v, th; } hit_t;   /* i: 0 k, 1 s, 2 c, 3 t, 4 o, 5 b, 6 h */');
gn.forEach((g, i) => { if (new Set(G[g].map(h => h[0] + h[1])).size !== G[g].length) throw 'doubled hit in ' + g; w(`static const hit_t GH${i}[] = {${G[g].map(h => `{${'ksctobh'.indexOf(h[0])},${h[1]},${f(h[2])},${f(h[3])}}`)}};`); }); w(`static const struct { const hit_t *h; uint8_t n; } GRV[] = {${gn.map((g, i) => `{GH${i},${G[g].length}}`)}};`);
const M = K(B.MODES); bank('MODE', B.MODES); const prog = p => '{' + p + '}';
w(`typedef struct { uint8_t s[7], dim, np, nc, rel, reloff, bright; uint8_t p[8][4], c[4][4]; } scale_t;\nstatic const scale_t MODE[] = {\n${M.map(m => { const o = B.MODES[m], c = B.CHORUS[m]; return `  {${prog(o.s)}, ${o.dim}, ${o.p.length}, ${c.length}, ${M.indexOf(B.RELATIVE[m][0])}, ${B.RELATIVE[m][1]}, ${B.BRIGHT.indexOf(m)}, {${o.p.map(prog)}}, {${c.map(prog)}}}`; }).join(',\n')}\n};`);
w(`static const uint8_t BRIGHT[] = {${B.BRIGHT.map(m => M.indexOf(m))}};`);
bank('STY', B.STYLE); w(`static const float STY[] = {${K(B.STYLE).map(k => f(B.STYLE[k]))}}, BLV[] = {${K(B.BASSES).map(k => f(B.BLV[k]))}};`);
w(`static const float LIFT[] = {${gn.map(g => f(B.LIFT[g] || 1))}};`); bank('KIND', B.KINDS); w(`enum { ${B.DIRT.map(d => 'DIRT_' + id(d))} };`);
w('typedef struct { uint8_t n; int8_t x[10]; } list_t;   /* -1: nobody */');
const L = (a, names) => { if (a.length > 10) throw 'list'; const v = a.map(x => x === '' ? -1 : names.indexOf(x)); a.forEach((x, i) => { if (x && v[i] < 0) throw 'no ' + x; }); return `{${a.length}, {${v}}}`; };
const S = { keys: K(B.KEYS), two: K(B.KEYS), pad: K(B.PADS), drone: K(B.DRONES), bass: K(B.BASSES), groove: gn, kit: K(B.KITS), texture: K(B.TEXTURES), style: K(B.STYLE) };
// a name belongs to one slot, except that the two leads share theirs
for (const s of ['pad', 'drone', 'bass', 'groove', 'kit', 'texture']) for (const n of S[s]) if (S.keys.includes(n)) throw 'shared name ' + n;
w(`typedef struct { float bpm0, bpm1; uint8_t nbar, bar[4]; list_t ${K(S)}; list_t wkeys, wtwo, wpad; float grit, haze, beat, song, pipes, perc_odds; list_t perc; int8_t mo, sc, reg; float sw; uint8_t look, look_n; } kind_t;\nstatic const kind_t KIND[] = {\n${K(B.KINDS).map(k => { const o = B.KINDS[k], W = B.WORN[k], p = B.PERC[k]; return `  {${f(o.bpm[0])}, ${f(o.bpm[1])}, ${o.bar.length}, {${o.bar}}, ${K(S).map(s => L(o[s], S[s])).join(', ')}, ${L(W.keys, S.keys)}, ${L(W.two, S.two)}, ${L(W.pad, S.pad)}, ${[W.grit, o.haze, o.beat, B.SONG[k], B.PIPES[k] || 0, p[0]].map(f)}, ${L(p.slice(1), gn)}, ${o.mo}, ${o.sc}, ${o.reg}, ${f(o.sw)}, ${LOOKS.indexOf(o.look[0])}, ${o.look[1]}}`; }).join(',\n')}\n};`);
w(`static const char *const FAMILY_NAME[] = {${B.FAMILY.map(q)}};\nstatic const int8_t GAPS[4][2][2] = {${B.GAPS.map(g => g ? '{' + g.map(x => `{${x[0]},${x[1] ?? -1}}`) + '}' : '{{-1,-1},{-1,-1}}')}};   /* [scale with gaps][dark mode] */`);
fs.writeFileSync(__dirname + '/app/looks.h', '/* Made by port/gen_tables.js: how a kind of world is drawn */\nenum { ' + LOOKS.map(l => 'LOOK_' + id(l)).join(', ') + ' };\n');
w(`static const char *const SYL[3][32] = {${B.SYL.map(l => `{${l.map(q)}}`)}};   /* world names are stitched from these */\n#define SYL_A ${B.SYL[0].length}u\n#define SYL_B ${B.SYL[1].length}u\n#define SYL_C ${B.SYL[2].length}u\nstatic const char *const NN[] = {${B.NN.map(q)}};`);
const pr = (N, a, n) => w(`static const struct { uint8_t st; float th; } ${N}[][${n}] = {${a.map(r => '{' + r.map(([s, t]) => `{${s},${f(t)}}`) + '}')}};`);
pr('RHY', B.RHYTHMS, 6); pr('RIFF', B.RIFFS, 8); w(`#define RHY_N ${B.RHYTHMS.length}\nstatic const int8_t PICKS[][16] = {${B.PICKS.map(prog)}};`);
w(`typedef struct { uint8_t st, what; float th, v; } line_t; static const line_t LINE[][6] = {${B.LINES.map(l => '{' + l.map(([s, t, h, v]) => `{${s},${t},${f(h)},${f(v)}}`) + '}')}}; static const uint8_t LINE_LEN[] = {${B.LINES.map(l => l.length)}};\n#define LINE_N ${B.LINES.length}`);
fs.writeFileSync(__dirname + '/app/dsp/tables.h', out.join('\n') + '\n'); console.log('tables.h', out.join('\n').length, 'bytes');
