# Pro audio look at random worlds, from the FM-1's own engine. Run: test/analyse.sh   (pictures and numbers in build/analysis)
import subprocess, sys, os, numpy as np, pyloudnorm, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from concurrent.futures import ThreadPoolExecutor
exe, out = sys.argv[1], sys.argv[2]; SR = 44100; KIND = "porch meadow tide city marsh islands peaks".split(); rng = np.random.default_rng(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
jobs = [(k, int(rng.integers(1, 999)), np.round(rng.uniform([.3, .2, .1, .3], [.9, .9, 1, .8]), 2)) for k in range(7) for _ in range(4)]
def render(k, n, knobs, voices=None):
    env = dict(os.environ); voices and env.update(VOICES=str(voices)); r = subprocess.run([exe, "render", str(k), str(n), "50", *map(str, knobs)], capture_output=True, env=env); return np.frombuffer(r.stdout, "<f4").reshape(-1, 2)[8 * SR:]
def spec(x):
    m = x.mean(1); n = 8192; w = np.hanning(n); f = np.abs(np.fft.rfft(np.stack([m[i:i + n] * w for i in range(0, len(m) - n, n // 2)]))) ** 2; return np.fft.rfftfreq(n, 1 / SR), f
EDGE = [20, 60, 120, 250, 500, 2000, 6000, 16000]; NAME = ["sub", "bass", "low-mid", "mud", "mid", "presence", "air"]
def look(j):
    k, n, kn = j; x = render(k, n, kn); y = render(k, n, kn, 10); f, S = spec(x); P = S.mean(0); tot = P[f > 20].sum(); band = [10 * np.log10(P[(f >= a) & (f < b)].sum() / tot + 1e-9) for a, b in zip(EDGE, EDGE[1:])]
    mid, side = x.mean(1), (x[:, 0] - x[:, 1]) / 2; low = f < 120; L = np.abs(np.fft.rfft(side[:SR * 20])) ** 2; M = np.abs(np.fft.rfft(mid[:SR * 20])) ** 2; lf = np.fft.rfftfreq(SR * 20, 1 / SR) < 120
    met = pyloudnorm.Meter(SR); lufs = met.integrated_loudness(x.astype(float)); pk = 20 * np.log10(np.abs(x).max()); blk = np.array([met.integrated_loudness(x[i:i + 3 * SR].astype(float)) for i in range(0, len(x) - 3 * SR, 3 * SR)])
    return dict(name=f"{KIND[k]} {n}", kn=kn, x=x, S=S, f=f, lufs=lufs, crest=pk - 20 * np.log10(np.sqrt((x ** 2).mean())), pk=pk, band=band, corr=np.corrcoef(x[:, 0], x[:, 1])[0, 1], lowside=10 * np.log10(L[lf].sum() / M[lf].sum() + 1e-9), rng=np.ptp(blk), jump=np.abs(np.diff(x, axis=0)).max(), dc=np.abs(x.mean(0)).max(), cap=met.integrated_loudness(y.astype(float)) - lufs, capsim=np.corrcoef(np.log(spec(y)[1].mean(0)[5:3000]), np.log(P[5:3000]))[0, 1])
with ThreadPoolExecutor(6) as p: R = list(p.map(look, jobs))
print("world          knobs beat/cplx/light/evo     LUFS  peak crest swing |", " ".join(f"{b:>8}" for b in NAME), "| corr lowside jump  | 10 voices: level")
for r in R: print(f"{r['name']:14} {str(r['kn']):28} {r['lufs']:6.1f} {r['pk']:5.1f} {r['crest']:5.1f} {r['rng']:5.1f} |", " ".join(f"{b:8.1f}" for b in r["band"]), f"| {r['corr']:4.2f} {r['lowside']:6.1f} {r['jump']:.2f}  | {r['cap']:+.1f} dB")
A = lambda k: np.array([r[k] for r in R]); print("\nmiddle: LUFS %.1f (spread %.1f), crest %.1f, correlation %.2f, 10-voice level %+.1f dB" % (np.median(A("lufs")), np.ptp(A("lufs")), np.median(A("crest")), np.median(A("corr")), np.median(A("cap")))); print("bands :", dict(zip(NAME, np.round(np.median(A("band"), 0), 1))))
fig, ax = plt.subplots(7, 4, figsize=(20, 22))
for a, r in zip(ax.flat, R):
    s = 10 * np.log10(r["S"][:, 1:].T + 1e-9); fr = r["f"][1:]; t = np.arange(s.shape[1]) * 4096 / SR; a.pcolormesh(t, fr, s, vmin=s.max() - 75, vmax=s.max(), cmap="magma", rasterized=True); a.set_yscale("log"); a.set_ylim(30, 16000)
    b = a.twinx(); q = r["x"].mean(1); m = len(q) // 600; e = np.abs(q[:m * 600].reshape(600, m)).max(1); b.plot(np.linspace(0, t[-1], 600), e, color="w", lw=.8); b.set_ylim(0, 3); b.set_yticks([]); a.set_title(f"{r['name']}  {r['lufs']:.0f} LUFS  light {r['kn'][2]}", fontsize=11)
plt.tight_layout(); plt.savefig(out + "/worlds.png", dpi=60)
