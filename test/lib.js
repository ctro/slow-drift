// For the tests: builds test/engine.c (the synth's own engine) when something changed, and runs it.
const fs = require('fs'), path = require('path'), os = require('os'), { execFileSync, spawnSync, execFile } = require('child_process');
const root = path.join(__dirname, '..'), dsp = path.join(root, 'port/app/dsp'), exe = path.join(root, 'build/test/engine');
const from = [path.join(__dirname, 'engine.c'), ...fs.readdirSync(dsp).map(f => path.join(dsp, f))], at = f => fs.statSync(f).mtimeMs;
if (!fs.existsSync(exe) || from.some(f => at(f) > at(exe))) { fs.mkdirSync(path.dirname(exe), { recursive: true }); const t = exe + process.pid; execFileSync('cc', ['-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Wno-unused', '-Wno-misleading-indentation', '-I', path.join(root, 'vendor/fm1-base/include'), '-o', t, path.join(__dirname, 'engine.c'), '-lm'], { stdio: 'inherit' }); fs.renameSync(t, exe); }
const SR = 44100, B = require('../src/sounds.js'), KINDS = Object.keys(B.KINDS), big = { maxBuffer: 1 << 29 };
const args = a => a.map(String), check = r => { if (r.status) throw Error((r.stderr || '') + ' ' + r.error); return r; };
const text = (...a) => check(spawnSync(exe, args(a), big)).stdout.toString().trim().split('\n');
const sound = (a, env = {}) => { const o = check(spawnSync(exe, args(a), { ...big, env: { ...process.env, ...env } })).stdout, f = new Float32Array(o.buffer, o.byteOffset, o.length >> 2), n = f.length >> 1, L = new Float32Array(n), R = new Float32Array(n); for (let i = 0; i < n; i++) { L[i] = f[2 * i]; R[i] = f[2 * i + 1]; } return [L, R]; };
// many at once, half the processors: jobs is a list of argument lists; answers in the same order, as lines
const many = async jobs => { const out = []; let k = 0; const one = async () => { while (k < jobs.length) { const i = k++; out[i] = await new Promise((ok, no) => execFile(exe, args(jobs[i]), big, (e, o) => e ? no(e) : ok(o.trim().split('\n')))); } }; await Promise.all(Array.from({ length: Math.max(2, os.cpus().length >> 1) }, one)); return out; };
const WHAT = ['name', 'style', 'bar', 'bpm', 'keys', 'two', 'pad', 'bass', 'drone', 'groove', 'kit', 'off', 'haze'];
const world = (kind, num) => { const v = text('world', kind, num)[0].split('|'); return Object.fromEntries(WHAT.map((w, i) => [w, /^(bar|bpm|off|haze)$/.test(w) ? +v[i] : v[i]])); };
const power = x => { let s = 0; for (const v of x) s += v * v; return s / x.length; }, db = x => 10 * Math.log10(x + 1e-12);
module.exports = { SR, B, KINDS, text, sound, many, world, power, db };
