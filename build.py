"""The browser version: the synth's own program (port/app) as a web page. python3 build.py -> build/web/index.html
Needs Emscripten (emcc). The page and the panel are fm1-base's emulator; this adds a title, a guide and the fonts."""
import re, shutil, subprocess, sys, tomllib
from pathlib import Path
TITLE = "Slow Drift"
META = ''
d = Path(__file__).parent; base = d / 'vendor/fm1-base'; made = d / 'port/app/build'; out = d / 'build/web'
subprocess.run(['node', 'port/gen_tables.js'], cwd=d, check=True, stdout=subprocess.DEVNULL)
r = subprocess.run(['.venv/bin/python', 'tools/build.py', '../../port/app', '--web'], cwd=base, capture_output=True, text=True)
if r.returncode: sys.exit(r.stdout + r.stderr)
out.mkdir(parents=True, exist_ok=True)
for f in [made / 'emu/app.wasm', *(made / 'emu').glob('*.js')]: shutil.copy(f, out / f.name)
shutil.copytree(made / 'emu/parts', out / 'parts', dirs_exist_ok=True); shutil.copytree(made / 'fonts', out / 'fonts', dirs_exist_ok=True)
page = (made / 'emu/index.html').read_text()
def put(a, b):
    global page
    if page.count(a) != 1: sys.exit(f'build.py: fm1-base\'s page changed, {page.count(a)} of {a!r}')
    page = page.replace(a, b)
conf = tomllib.loads((d / 'port/app/fm1.toml').read_text()); name, title = conf['name'], conf.get('title')
put(f'<title>{name} in the browser</title>', f'<title>{title or TITLE}</title>\n' + META)
if title: put(f'<h1>{name}</h1>', f'<h1>{title}</h1>')
put('../fonts/fonts.css', 'fonts/fonts.css')
put('</main>', (d / 'src/guide.html').read_text() + '</main>')
# an iPhone on silent mutes a page's sound unless the page says it is playing music
put("    const ac = new AudioContext(", "    try { if (navigator.audioSession) navigator.audioSession.type = \"playback\"; } catch { /* no such setting */ }\n    const ac = new AudioContext(")
# a quick tap can be over before the app has looked: a button or key stays down at least 90 ms
put("""  if (btnHeldBy.delete(id)) syncButtons();
  if (keyHeldBy.delete(id)) syncKeys();
}""", """  for (const [held, sync] of [[btnHeldBy, syncButtons], [keyHeldBy, syncKeys]]) if (held.has(id)) {
    const late = id + "-" + performance.now();
    held.set(late, held.get(id)); held.delete(id);
    setTimeout(() => { held.delete(late); sync(); }, 90);
  }
}""")
(out / 'index.html').write_text(page)
print(f'{out / "index.html"}  ({(out / "app.wasm").stat().st_size // 1024} KB of program)')
