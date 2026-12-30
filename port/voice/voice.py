"""What the voice says, as speech sounds: python3 port/voice/voice.py
Turns pali.txt (read by rule) and sayings.txt (with words.txt) into port/app/dsp/sayings.h. The voice itself is dsp/voice.h and dsp/speak.h; its button is voice_input() in app.c."""
import re, sys, unicodedata
from pathlib import Path
here = Path(__file__).resolve().parent; dsp = here.parent / 'app/dsp'
NAMES = re.findall(r'/\* (\S+) +\*/ \{', (dsp / 'speak.h').read_text()); ID = {n: i for i, n in enumerate(NAMES)}; assert len(NAMES) == len(ID) <= 63
VOWELS = 'IY IH EH AE AH AA AO UW UH ER EY OW AY AW OY'.split()
GLIDE = {'EY': ('E1', 'I2'), 'OW': ('O1', 'U2'), 'AY': ('A1', 'I2'), 'AW': ('A1', 'U2'), 'OY': ('AO', 'I2')}
words = dict((l.split()[0], l.split()[1:]) for l in (here / 'words.txt').read_text().splitlines() if l and l[0] != '#')
def sounds(phrase):
    """one phrase, spoken in a breath: a list of [sound, stretch]"""
    ws = re.findall(r"[a-z]+", phrase.lower().replace("'", '')); lack = [w for w in ws if w not in words]
    if lack: raise KeyError(' '.join(lack))
    ph = []
    for i, w in enumerate(ws):
        p = list(words[w])
        if w == 'the' and i + 1 < len(ws) and words[ws[i + 1]][0].rstrip('1') in VOWELS: p = ['DH', 'IY']
        ph += [(x, j == 0) for j, x in enumerate(p)]
    o = []; last = max((i for i, (x, _) in enumerate(ph) if x.rstrip('1') in VOWELS), default=-1); put = lambda n, s=1: o.append([n, s])
    for i, (x, first) in enumerate(ph):
        nx, nf = ph[i + 1] if i + 1 < len(ph) else ('', True); pv = ph[i - 1][0] if i else ''; v = x.rstrip('1'); nv = nx.rstrip('1') in VOWELS; lean = '1' in x
        if v in VOWELS:
            s = 3 if i == last else 2 if lean else 0
            if v == 'AH' and not lean: put('AX', 3 if s == 3 else 1)
            elif v in GLIDE: put(GLIDE[v][0], s); put(GLIDE[v][1], 2 if i == last else 1)
            else: put(v, s if lean or s == 3 else 1 if v in ('ER',) else 0)
        elif x == 'L': put('L' if nv and (first or not o or pv.rstrip('1') not in VOWELS or '1' in nx) else 'LL')
        elif x == 'R': put('R' if nv else 'RR')
        elif x in 'PTK' and len(x) == 1:
            c = x.lower()
            if x == 'T' and pv.rstrip('1') in VOWELS and nv and '1' not in nx and not first and not nf: put('DX'); continue
            if nx == x and nf: continue                                  # "that that": one long stop
            put(c); 
            if nx and nx in ('P', 'T', 'K', 'B', 'D', 'G', 'CH', 'JH', 'M', 'N') : continue    # not let go before another stop
            put(c + '+')
            if (nv or nx in ('L', 'R', 'W', 'Y')) and pv != 'S' and ('1' in nx or first or not nv): put('h+')
        elif x in 'BDG' and len(x) == 1:
            c = x.lower(); put(c)
            if not (nx in ('P', 'T', 'K', 'B', 'D', 'G', 'CH', 'JH', 'M', 'N')): put(c + '+')
        elif x == 'CH': put('t'); put('s+')
        elif x == 'JH': put('d'); put('z+')
        else:
            if nx == x: continue                                         # "his self": one long hiss
            put(x)
    return o
P_VOWEL = {'a': 'AH', 'i': 'IH', 'u': 'UH', 'ā': 'AA', 'ī': 'IY', 'ū': 'UW', 'e': 'E1', 'o': 'O1'}
P_STOP = {'k': 'k', 'g': 'g', 'ṭ': 't', 't': 't', 'ḍ': 'd', 'd': 'd', 'p': 'p', 'b': 'b', 'c': 't', 'j': 'd'}
P_REST = {'ṅ': 'NG', 'ṁ': 'NX', 'ṃ': 'NX', 'ñ': 'N', 'ṇ': 'N', 'n': 'N', 'm': 'M', 'y': 'Y', 'l': 'L', 'ḷ': 'L', 'v': 'V', 's': 'S', 'h': 'HH', 'r': 'DX'}
def pali_sounds(phrase):
    """Pali is written as it is said. Its metre is long against short: a long vowel is held about twice as long as a short one, and a doubled consonant is waited on"""
    t = re.findall('[kgcjṭḍtdpb]h|.', re.sub(r'\s', '', unicodedata.normalize('NFC', phrase).lower())); lack = [x for x in t if x[0] not in P_VOWEL and x[0] not in P_STOP and x[0] not in P_REST]
    if lack: raise KeyError(' '.join(lack))
    o = []; last = max(i for i, x in enumerate(t) if x in P_VOWEL)
    for i, x in enumerate(t):
        nx = t[i + 1] if i + 1 < len(t) else ''; twice = nx[:1] == x[0]; pv = t[i - 1] if i else ''
        if x in P_VOWEL:
            v = P_VOWEL[x]; close = len(t) > i + 2 and nx not in P_VOWEL and t[i + 2] not in P_VOWEL
            heavy = close or x not in 'aiu' or nx in ('ṁ', 'ṃ')                            # one count or two: the metre's own long and short
            o.append([v, 3 if i == last else 2 if heavy else 0])
        elif x[0] in P_STOP:
            c = P_STOP[x[0]]
            if twice: continue
            o.append([c, 3 if pv == x[0] else 1]); o.append([{'c': 's+', 'j': 'z+'}.get(x[0], c + '+'), 1])
            if len(x) > 1: o.append(['h+', 1])
        elif twice: continue
        else:
            s = P_REST[x]
            if x == 'r' and pv and pv not in P_VOWEL: s = 'R'
            o.append([s, 3 if pv == x and x != 'r' else 2 if x in 'ṁṃ' else 1])
            if x == 'ñ' and nx in P_VOWEL: o.append(['Y', 0])
    return o
def sayings(file='sayings.txt', sounds=sounds):
    n = 0; lack = set(); all_ = []; txt = '\n'.join(l for l in (here / file).read_text().splitlines() if not l.startswith('#'))
    for s in re.split(r'\n\s*\n', txt):
        s = ' '.join(s.split());
        if not s: continue
        b = [ID['_']| 1 << 6]
        for ph, mark in re.findall(r'([^,.;:!?]+)([,.;:!?]*)', s):
            if not ph.strip(): continue
            try: b += [ID[x] | k << 6 for x, k in sounds(ph.replace('-', ' '))]
            except KeyError as e: lack |= set(e.args[0].split()); continue
            b.append(ID['.' if re.search('[.!?]', mark) else ','] | 1 << 6)
        assert 255 not in b; all_.append((s, b + [255]))
    if lack: sys.exit('not known (words.txt has the English words): ' + ' '.join(sorted(lack)))
    return all_
def pali(): return sayings('pali.txt', pali_sounds)
def header(all_, first):
    at, t = 0, ['/* made by port/voice/voice.py from pali.txt and sayings.txt */', f'#define SAYINGS {len(all_)}', f'#define SAY_PALI {first}                    /* the first so many are Pali, the rest English */']; pos = []; body = []
    for s, b in all_: pos.append(at); at += len(b); body.append(f'    /* {s[:60]} */ ' + ','.join(map(str, b)) + ',')
    return '\n'.join(t + ['static const uint16_t SAY_AT[SAYINGS] = {' + ','.join(map(str, pos)) + '};', 'static const uint8_t SAY[] = {'] + body + ['};', '']), at
if __name__ == '__main__':
    first = pali(); all_ = first + sayings(); h, size = header(all_, len(first)); print(f'{len(first)} sayings in Pali, {len(all_) - len(first)} in English, {sum(len(s.split()) for s, _ in all_)} words, {size} bytes'); (dsp / 'sayings.h').write_text(h)
