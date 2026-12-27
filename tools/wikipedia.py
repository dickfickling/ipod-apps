#!/usr/bin/env python3
"""Put English Wikipedia on the iPod, for the Wikipedia app.

    tools/wikipedia.py /Volumes/IPOD             all of it
    tools/wikipedia.py --intro /Volumes/IPOD     only the top of each article, much smaller
    tools/wikipedia.py --simple /Volumes/IPOD    Simple English instead: far fewer, shorter articles

It downloads Wikipedia's own copy of itself into work/wikipedia (26 GB; under 1 GB for Simple English), keeps the words,
headings, links and lists, and packs them small. Stopped downloads go on where they were. Without an iPod the result
stays in work/wikipedia. Needs only Python 3 and curl. The iPod's fonts have the letters of western Europe: others lose
their accents, or are left out.

The files, in Apps/Data/Wikipedia. Numbers are little-endian.
    info       "IWK1", root block, levels above the leaves, leaf blocks, articles, titles (32 bits each), name 32, date 16
    text000    blocks: packed size, the size of the block before (0: none in this file), then raw deflate. Unpacked, up to
               BLOCK bytes: how many parts (8 bits), where each starts and where the last ends (16 each), the parts.
               A part: its number, how many the article has, a title (length, text), how many headings, and for each
               a part, a place in its text (16) and its words; then the text. Only part 0 has headings. An article's
               parts follow each other. In the text: \\n ends a line, 5 and 6 begin a heading, big and small, 2 begins a link and
               4 ends it, and 2 WHERE 3 WORDS 4 is a link that says something else.
    index00    blocks of 4096: how many entries (16), then each one's shared start with the last key, the rest of its key
               and, in leaves, its title (0: the key with a capital; 255: every word with one), file (16), place (32) and
               which part of that block (8); above them, the block (32) that starts with that key.
"""
import argparse, array, bisect, bz2, hashlib, html, mmap, multiprocessing, os, re, shutil, sqlite3, struct, subprocess, sys, time, unicodedata, zlib

BLOCK, PART, FILE, PAGE = 24 * 1024, 18 * 1024, 64 << 20, 4096
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AGENT = 'ipod-apps wikipedia.py (https://github.com/dickfickling/ipod-apps)'

# ---- letters the iPod has
KEEP = set(map(chr, range(32, 127))) | set(map(chr, range(0xa1, 0x100))) - set('Ýý\xad') | set('–—‘’“”„•…™') | set('\n\2\3\4')
SWAP = dict(zip('łŁđĐħĦıŧŦøØðÐþÞŋĸſ', 'lLdDhHitTøØðÐþÞnks'))
SWAP.update({'−': '-', '‐': '-', '‑': '-', '‒': '–', '―': '—', '‚': ',', '‛': '’', '‟': '“', '′': "'", '″': '"', 'ʻ': '’', 'ʼ': '’', 'ʿ': '’', 'ʾ': '’', '\xa0': ' ',
             '→': '->', '←': '<-', '↔': '<->', '⇒': '=>', '≈': '~', '≠': '!=', '≤': '<=', '≥': '>=', '∞': 'infinity', '√': 'sqrt', '∑': 'sum', '∏': 'product', '∂': 'd', '∈': ' in ',
             '⋅': '·', '∙': '·', '●': '•', '▪': '•', '€': 'EUR ', 'œ': 'oe', 'Œ': 'OE', '♯': '#', '♭': 'b', '⁄': '/', '∕': '/', '×': '×', '\t': ' '})
GREEK = dict(zip('αβγδεζηθικλμνξοπρστυφχψωΓΔΘΛΞΠΣΦΨΩ', 'alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu nu xi omicron pi rho sigma tau upsilon phi chi psi omega Gamma Delta Theta Lambda Xi Pi Sigma Phi Psi Omega'.split()))
ODD = re.compile('[^%s]' % re.escape(''.join(sorted(KEEP))))
LONE = re.compile('(?<![\u0370-\u03ff\u1f00-\u1fff])[%s](?![\u0370-\u03ff\u1f00-\u1fff])' % ''.join(GREEK))
def _odd(m):
    c = m[0]
    if c in SWAP: return SWAP[c]
    return ''.join(x for x in unicodedata.normalize('NFKD', c) if x in KEEP and x >= ' ')
def plain(s):
    if s.isascii(): return s
    return ODD.sub(_odd, LONE.sub(lambda m: GREEK[m[0]], unicodedata.normalize('NFC', s)))

FOLD = 'aaaaaa\0ceeeeiiiidnooooo ouuuuy\0\0aaaaaa\0ceeeeiiiidnooooo ouuuuy\0y'      # U+00C0 on; the app has the same
def key(title):
    """What a title is sorted and found by: small letters, digits and single spaces."""
    o = []
    for c in plain(title):
        n = ord(c)
        if 65 <= n <= 90: o.append(chr(n + 32))
        elif 97 <= n <= 122 or 48 <= n <= 57: o.append(c)
        elif c in 'Ææ': o.append('ae')
        elif c in 'Þþ': o.append('th')
        elif c == 'ß': o.append('ss')
        elif n >= 0xc0 and n < 0x100: o.append(FOLD[n - 0xc0])
        elif c not in "'’": o.append(' ')
    return ' '.join(''.join(o).split())[:60].strip().encode()
def cut(s, n):
    """At most n bytes."""
    b = s.encode()
    return b if len(b) <= n else b[:n].decode(errors='ignore').encode()
def number(title): return int.from_bytes(hashlib.blake2b(title.encode(), digest_size=8).digest(), 'big') >> 1

# ---- from Wikipedia's markup to words
MONTHS = 'January February March April May June July August September October November December'.split()
UNITS = {'sqmi': 'sq mi', 'sqkm': 'km²', 'km2': 'km²', 'm2': 'm²', 'm3': 'm³', 'ft2': 'sq ft', 'sqft': 'sq ft', 'C': '°C', 'F': '°F', 'K': 'K', 'kph': 'km/h', 'km/h': 'km/h', 'acre': 'acres', 'mi': 'miles', 'ft': 'ft', 'in': 'in', 'e6mi': 'million miles', 'e6km': 'million km', '/km2': 'per km²', '/sqmi': 'per sq mi', '/sqkm': 'per km²'}
FIRST = {'nowrap', 'nobr', 'small', 'smaller', 'big', 'larger', 'em', 'strong', 'abbr', 'tooltip', 'nihongo', 'var', 'mvar', 'math', 'nbsp', 'formatnum', 'val', 'num', 'gaps', 'linktext', 'visible anchor', 'vanchor', 'sup', 'sub', 'underline', 'u', 'mono', 'code', 'quote', 'blockquote', 'cquote', 'lang-la', 'transl', 'keypress', 'ship', 'uss', 'hms', 'noitalic', 'not a typo', 'proper name', 'resize', 'bigger', 'center', 'plainlist', 'flatlist', 'unbulleted list', 'ubl', 'avoid wrap', 'nowraplinks', 'chem2', 'tq', 'poemquote', 'tooltip', 'red', 'color box'}
FIXED = {'ndash': '–', 'mdash': '—', 'spaced ndash': ' – ', 'snd': ' – ', 'spnd': ' – ', 'snds': ' – ', 'spaced en dash': ' – ', "'": "'", "'s": "'s", '"': '"', '=': '=', '!': '|', '·': ' · ', '•': ' • ', 'dot': ' · ', 'bull': ' • ', 'middot': ' · ', 'times': '×', 'sp': ' ', 'space': ' ', 'clear': '', '-': '', 'ad': 'AD', 'bc': 'BC', 'pi': 'pi', '%': '%', 'degree': '°', 'colon': ':', 'half': '1/2', 'minus': '-'}
def template(m):
    bits = m[1].split('|'); name = bits[0].strip().replace('_', ' ').lower(); a = []; named = {}
    for b in bits[1:]:
        k, eq, v = b.partition('=')
        if eq and re.fullmatch(r'\s*[\w -]{1,24}\s*', k):
            named[k.strip()] = v.strip()
        else: a.append(b.strip())
    for i in range(1, 9):                                      # {{x|1=...}}
        if str(i) in named and len(a) < i: a.append(named[str(i)])
    if name in FIXED: return FIXED[name]
    if ':' in name:
        what, _, rest = m[1].partition(':')
        if what.strip().lower() in ('formatnum', 'lc', 'uc', 'ucfirst', 'lcfirst'): return rest.split('|')[0]
        return ''
    if name in FIRST: return a[0] if a else ''
    if name in ('convert', 'cvt') and len(a) > 1:
        if len(a) > 3 and a[1] in ('to', '-', '–', 'and', 'x', 'by', 'or', 'to(-)', '×'):
            return '%s %s %s %s' % (a[0], a[1], a[2], UNITS.get(a[3], a[3])) if a[1] not in '-–' else '%s–%s %s' % (a[0], a[2], UNITS.get(a[3], a[3]))
        return '%s %s' % (a[0], UNITS.get(a[1], a[1]))
    if name == 'lang' or name in ('langx', 'transliteration', 'translit', 'script'): return a[1] if len(a) > 1 else ''
    if name.startswith(('lang-', 'ipa', 'pron', 'respell', 'audio', 'cite', 'citation', 'infobox', 'sfn', 'efn', 'harv')): return a[0] if name.startswith('lang-') and a else ''
    if name in ('main', 'main article', 'see also', 'further', 'details'):
        links = [x.replace('[', '').replace(']', '') for x in a if x and not x.startswith('\2')]
        return '\n%s%s\n' % ('See ', ', '.join('[[%s]]' % x for x in links)) if links else ''
    if name in ('circa', 'c.', 'ca.', 'c'): return 'c. ' + '–'.join(a[:2])
    if name in ('as of', 'asof'): return 'As of ' + ' '.join(([MONTHS[int(a[1]) - 1]] if len(a) > 1 and a[1].isdigit() and 0 < int(a[1]) < 13 else a[1:2]) + a[:1])
    if name in ('frac', 'fraction', 'sfrac', 'tfrac'): return a[0] if len(a) == 1 else '/'.join(a[:2]) if len(a) == 2 else '%s %s/%s' % tuple(a[:3]) if len(a) > 2 else ''
    if name in ('reign', 'floruit', 'fl.', 'born-in', 'r.'): return '–'.join(a[:2])
    if re.match(r'(birth|death|start|end|film|dts|date)', name) and a and all(re.fullmatch(r'\d+', x) for x in a[:3]):
        n = [int(x) for x in a[:3]]
        if len(n) == 3 and 0 < n[1] < 13: return '%d %s %d' % (n[2], MONTHS[n[1] - 1], n[0])
        return str(n[0]) if len(n) == 1 else ''
    if name in ('chem', ): return ''.join(a)
    if name in ('hlist', 'ubl', 'unbulleted list', 'bulleted list', 'flowlist', 'plain list'): return ', '.join(x for x in a if x)
    return ''

HIDDEN = re.compile(r'class\s*=\s*"?[^"\n]*(infobox|navbox|metadata|toc|sidebar|ambox|vertical-navbox)', re.I)
def table(m):
    t = m[0]
    if HIDDEN.search(t[:300]): return '\n'
    rows, out = re.split(r'\n\s*\|-[^\n]*', '\n' + t[2:-2]), []
    for n, r in enumerate(rows):
        cells = []
        for line in r.split('\n')[1 if n == 0 else 0:]:
            line = line.strip()
            if not line: continue
            if line.startswith('|+'): out.append(line[2:].split('|')[-1].strip()); continue
            if line[0] in '|!':
                for c in re.split(r'\|\||!!' if line[0] == '!' else r'\|\|', line[1:]):
                    if '|' in c and '\3' not in c.split('|')[0]: c = c.split('|')[-1]       # style | words
                    cells.append(c.strip())
            elif cells: cells[-1] += ' ' + line
        cells = [c for c in cells if c]
        if cells: out.append('* ' + ' · '.join(cells))
    return '\n' + '\n'.join(out) + '\n'

USELESS = set('references|external links|further reading|notes|footnotes|citations|sources|other websites|notes and references|references and notes|bibliography'.split('|'))
class Cleaner:
    def __init__(s, header, exists):
        names = {6: {'file', 'image'}, 14: {'category'}}
        s.other = set()
        for k, n in re.findall(r'<namespace key="(-?\d+)"[^>]*>([^<]*)</namespace>', header):
            if int(k) in names: names[int(k)].add(n.lower())
            s.other.add(n.lower())
        s.gone, s.exists = names[6] | names[14], exists
    def link(s, m):
        to, bar, label = m[1].partition('|'); tail = m[2]
        colon = to.startswith(':'); to = to.lstrip(':'); before = to.partition(':')
        if before[1]:
            space = before[0].strip().lower()
            if space in s.gone and not colon: return tail
            if space in s.gone or space in s.other or re.fullmatch(r'[a-z]{2,3}(-[a-z-]+)?|simple|wikt|wiktionary|commons|s|q|b|d|w', space):
                return (label or before[2] if bar or colon else '') + tail
        label = (label.rpartition('|')[2] if bar else to).strip() + tail
        to = html.unescape(to.partition('#')[0]).replace('_', ' ').strip()
        if not to or not label or '\2' in label: return label
        to = to[0].upper() + to[1:]
        if not s.exists(to): return label
        shown, target = plain(re.sub("'''?", '', html.unescape(label))), plain(to)
        if not shown.strip() or not key(target): return shown
        return '\2%s\4' % shown if shown[:1].upper() + shown[1:] == target else '\2%s\3%s\4' % (target, shown)
    def clean(s, t):
        t = re.sub(r'<!--.*?(-->|$)', '', t, flags=re.S)
        t = re.sub(r'<ref\b[^>]*/>|<(ref|gallery|timeline|imagemap|score|templatestyles|graph|hiero|mapframe|maplink)\b[^>]*>.*?</\1\s*>|<templatestyles[^>]*/>', '', t, flags=re.S | re.I)
        t = re.sub(r'<(math|chem|ce)\b[^>]*>(.*?)</\1>', lambda m: ' ' + re.sub(r'\s+', ' ', re.sub(r'\\([a-zA-Z]+)', lambda c: {'cdot': '·', 'times': '×', 'pm': '±', 'frac': '', 'mathrm': '', 'text': '', 'left': '', 'right': '', 'displaystyle': '', 'operatorname': '', 'mathbf': '', 'le': '<=', 'ge': '>=', 'approx': '~'}.get(c[1], c[1] + ' '), m[2].replace('}{', '/')).replace('\\', '').replace('{', '').replace('}', '')).strip()[:120] + ' ', t, flags=re.S | re.I)
        t = re.sub(r'__[A-Z]+__', '', t)
        for _ in range(25):
            n = t
            t = re.sub(r'\{\{([^{}]*)\}\}', template, t)
            t = re.sub(r"\[\[([^\[\]\n]*(?:\n[^\[\]\n]*){0,3})\]\]([^\W\d_]*)", s.link, t)
            if t == n:
                t = re.sub(r'\{\|(?:(?!\{\||\|\}).)*\|\}', table, t, flags=re.S)
                if t == n: break
        t = re.sub(r'\{\{.*?(\}\}|\n\n|$)|\{\|.*?(\|\}|\n\n|$)|\}\}|\|\}', '', t, flags=re.S)
        t = re.sub(r'\[(?:https?:|ftp:|)//[^\s\]]+ *([^\]\n]*)\]', r'\1', t, flags=re.I)
        t = re.sub(r"'''''|'''|''", '', t)
        t = re.sub(r'<br\s*/?>', '\n', t, flags=re.I)
        t = plain(html.unescape(re.sub(r'</?[a-zA-Z][^<>\n]{0,300}>', '', t)).replace('[[', '').replace(']]', ''))
        t = re.sub(r'\x02([^\x02\x04]*\x03)?\s*\x04', '', t)
        for _ in range(2):
            t = re.sub(r'\(\s*(?:[;,:/–-]\s*|(?:or|and)\s+)+', '(', t); t = re.sub(r'(?:\s*[;,:])+\s*\)', ')', t); t = re.sub(r'\s?\(\s*\)|\s?\[\s*\]|\s?“\s*”', '', t)
        out, was, skip = [], '', ''
        for line in t.split('\n'):
            line = re.sub(r'  +', ' ', line).strip()
            line = re.sub(r' ([,.;:)])(?=\s|$)', r'\1', line)
            h = re.fullmatch(r'(={1,6})\s*(.*?)\s*=+', line)
            if h:
                level = '\5' if len(h[1]) < 3 else '\6'
                words = re.sub(r'\x02(?:[^\x03\x04]*\x03)?|\x04', '', h[2]).strip()
                if level == '\5' or not skip: skip = words.lower() in USELESS and level
                if skip: continue
                while out and (not out[-1] or out[-1][0] in '\5\6' and out[-1][0] >= level): out.pop()    # nothing under it
                if words: out.append(level + words)
                was = 'h'; continue
            if skip: continue
            b = re.match(r'([*#:;]+)\s*(.*)', line)
            if b:
                if not b[2]: continue
                line = ('• ' if '*' in b[1] or '#' in b[1] else '') + b[2]
                if was == 'p': out.append('')
                out.append(line); was = 'b'; continue
            if not line or not re.search(r'\w', line): was = '' if was != 'h' else was; continue
            if was in ('p', 'b', '') and out: out.append('')
            out.append(line); was = 'p'
        while out and (not out[-1] or out[-1][0] in '\5\6'): out.pop()
        return '\n'.join(out)

# ---- packing
def parts(title, text):
    """The article, in pieces that end between paragraphs."""
    heads, bodies, now, size, title = [], [], [], 0, cut(plain(title), 80)
    for line in text.split('\n'):
        b = line.encode()
        while len(b) > PART // 2:                              # one enormous paragraph
            at = b.rfind(b' ', 0, PART // 2)
            if at < 1 or b.count(b'\2', 0, at) != b.count(b'\4', 0, at): at = max(b.rfind(b'. ', 0, PART // 2), b.rfind(b'\4', 0, PART // 2)) + 1
            if at < 1: b = b[:PART // 2].decode(errors='ignore').encode(); break
            now.append(b[:at]); size += at + 1; b = b[at:].lstrip()
            if size > PART // 2: bodies.append(b'\n'.join(now)); now, size = [], 0
        if size + len(b) > PART or (size > PART * 3 // 4 and b[:1] in (b'\5', b'\6')):
            bodies.append(b'\n'.join(now)); now, size = [], 0
        if not now and not b and bodies: continue
        if b[:1] in (b'\5', b'\6') and len(heads) < 70: heads.append((len(bodies), size, (b'  ' if b[:1] == b'\6' else b'') + cut(line[1:], 34)))
        now.append(b); size += len(b) + 1
    bodies.append(b'\n'.join(now))
    if len(bodies) > 250: bodies = bodies[:250]; heads = [h for h in heads if h[0] < 250]
    if len(heads) < 2: heads = []
    out = []
    for n, b in enumerate(bodies):
        toc = heads if n == 0 else []
        out.append(bytes([n, len(bodies), len(title)]) + title + bytes([len(toc)]) + b''.join(struct.pack('<BHB', p, at, len(w)) + w for p, at, w in toc) + b)
    return out
class Packer:
    def __init__(s): s.blocks, s.now, s.size = [], [], 0
    def flush(s):
        if not s.now: return
        at, places = 1 + 2 * (len(s.now) + 1), []
        for p in s.now: places.append(at); at += len(p)
        z = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
        assert at <= BLOCK, at
        s.blocks.append(z.compress(struct.pack('<B%dH' % (len(s.now) + 1), len(s.now), *places, at) + b''.join(s.now)) + z.flush())
        s.now, s.size = [], 0
    def add(s, ps):
        """Where the first of them is."""
        for n, p in enumerate(ps):
            if s.now and (s.size + len(p) + 2 * len(s.now) + 8 > BLOCK or len(s.now) == 250): s.flush()
            if n == 0: where = len(s.blocks), len(s.now)
            s.now.append(p); s.size += len(p)
        return where

def streams(path, spans):
    with open(path, 'rb') as f:
        for start, end in spans:
            f.seek(start); left = end - start; d = bz2.BZ2Decompressor(); out = []
            while left > 0 or not d.eof:
                b = f.read(min(left, 1 << 20)) if left > 0 else b''
                if not b: break
                left -= len(b)
                while b:
                    out.append(d.decompress(b)); b = d.unused_data if d.eof else b''
                    if d.eof and b: d = bz2.BZ2Decompressor()
            yield b''.join(out)
PAGES = re.compile(r'<page>\s*<title>(.*?)</title>\s*<ns>0</ns>(.*?)</page>', re.S)
work = {}
def prepare(path, header, hashes, intro):
    f = open(hashes, 'rb'); all_ = memoryview(mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)).cast('Q')
    def exists(t, n=len(all_)):
        h = number(t); i = bisect.bisect_left(all_, h); return i < n and all_[i] == h
    work.update(path=path, cleaner=Cleaner(header, exists), intro=intro)
def convert(spans):
    pack, articles, redirects, bad = Packer(), [], [], 0
    for x in streams(work['path'], spans):
        for m in PAGES.finditer(x.decode(errors='replace')):
            title = html.unescape(m[1]); to = re.search(r'<redirect title="(.*?)" />', m[2])
            if to: redirects.append((title, html.unescape(to[1]))); continue
            t = re.search(r'<text[^>]*>(.*)</text>', m[2], re.S)
            if not t or not key(title): continue
            try:
                t = html.unescape(t[1])
                if work['intro']: t = re.split(r'\n==[^=]', t, maxsplit=1)[0]
                t = work['cleaner'].clean(t)
            except Exception as e: bad += 1; print('\n%s: %r' % (title, e), file=sys.stderr); continue
            if t: articles.append((title, *pack.add(parts(title, t))))
    pack.flush()
    return pack.blocks, articles, redirects, bad

def title_code(title, k):
    b = cut(plain(title), 80); s = k.decode()
    if b == s.capitalize().encode(): return b'\0'
    if b == ' '.join(w.capitalize() for w in s.split()).encode(): return b'\xff'
    return bytes([len(b)]) + b
class Index:
    def __init__(s, folder): s.folder, s.n, s.f = folder, 0, None
    def write(s, body, count):
        if s.n % (FILE // PAGE) == 0:
            if s.f: s.f.close()
            s.f = open('%s/index%02d' % (s.folder, s.n // (FILE // PAGE)), 'wb')
        s.f.write((struct.pack('<H', count) + body).ljust(PAGE, b'\0')); s.n += 1
        return s.n - 1
    def level(s, entries):
        """Write blocks of (key, the rest) and give (first key, block) for the level above."""
        up, body, count, last, first = [], bytearray(), 0, b'', None
        for k, rest in entries:
            n = 0
            if count:
                while n < len(k) and n < len(last) and k[n] == last[n]: n += 1
            e = bytes([n, len(k) - n]) + k[n:] + rest
            if len(body) + len(e) + 2 > PAGE:
                up.append((first, struct.pack('<I', s.write(body, count)))); body, count = bytearray(), 0
                e = bytes([0, len(k)]) + k + rest
            if not count: first = k
            body += e; count += 1; last = k
        if count: up.append((first, struct.pack('<I', s.write(body, count))))
        return up

def build(dump, listing, out, name, date, intro, jobs):
    start = time.time(); os.makedirs(out, exist_ok=True)
    for f in os.listdir(out): os.remove(os.path.join(out, f))
    print('Reading the list of articles...')
    offsets, hashes = [], [array.array('Q') for _ in range(256)]
    with bz2.open(listing, 'rt', encoding='utf-8') as f:
        for line in f:
            at, _, t = line.rstrip('\n').split(':', 2)
            if not offsets or offsets[-1] != int(at): offsets.append(int(at))
            h = number(html.unescape(t)); hashes[h >> 55].append(h)
    offsets = sorted(set(offsets))
    temp = out + '.tmp'; os.makedirs(temp, exist_ok=True); hashed = temp + '/hashes'
    with open(hashed, 'wb') as f:
        for h in hashes: array.array('Q', sorted(h)).tofile(f)
    del hashes
    header = next(streams(dump, [(0, offsets[0])])).decode()
    total, spans, todo = os.path.getsize(dump), [], []
    for a, b in zip(offsets, offsets[1:] + [total]):
        spans.append((a, b))
        if spans[-1][1] - spans[0][0] > 1500000: todo.append(spans); spans = []
    if spans: todo.append(spans)
    if os.path.exists(temp + '/db'): os.remove(temp + '/db')
    os.environ['SQLITE_TMPDIR'] = temp
    db = sqlite3.connect(temp + '/db', isolation_level=None)
    db.executescript('PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=FILE; PRAGMA cache_size=-300000; CREATE TABLE a(h INTEGER PRIMARY KEY, place INTEGER, idx INTEGER); CREATE TABLE e(key BLOB, title TEXT, h INTEGER, moved INTEGER); BEGIN')
    f, number_, size, before, articles, written, bad = None, -1, 0, 0, 0, 0, 0
    with multiprocessing.Pool(jobs, prepare, (dump, header, hashed, intro)) as pool:
        for spans, (blocks, found, moved, b) in zip(todo, pool.imap(convert, todo)):
            if f is None or size + sum(map(len, blocks)) + 8 * len(blocks) > FILE:
                if f: f.close()
                number_ += 1; f = open('%s/text%03d' % (out, number_), 'wb'); size = before = 0
            places = []
            for z in blocks:
                places.append(size); f.write(struct.pack('<II', len(z), before) + z); size += len(z) + 8; before = len(z)
            db.executemany('INSERT OR IGNORE INTO a VALUES(?,?,?)', [(number(t), number_ << 32 | places[p], i) for t, p, i in found])
            db.executemany('INSERT INTO e VALUES(?,?,?,0)', [(key(t), t, number(t)) for t, p, i in found])
            db.executemany('INSERT INTO e VALUES(?,?,?,1)', [(key(t), t, number(to)) for t, to in moved if key(t) and key(t) != key(to)])
            articles += len(found); bad += b; done = spans[-1][1] / total; gone = time.time() - start
            print('\r%5.1f%%  %d articles, %d MB, about %d min left   ' % (done * 100, articles, (number_ * FILE + size) >> 20, gone * (1 - done) / done / 60), end='', flush=True)
    if f: f.close()
    print('\nSorting the titles...')
    db.execute('COMMIT'); titles = 0
    def leaves():
        nonlocal titles
        last = None
        for k, t, place, i in db.execute('SELECT key, title, place, idx FROM e JOIN a ON a.h = e.h ORDER BY key, moved, title'):
            if last == (k, place, i): continue
            last = k, place, i; titles += 1
            yield k, title_code(t, k) + struct.pack('<HIB', place >> 32, place & 0xffffffff, i)
    ix = Index(out); up = ix.level(leaves()); leaf, depth = ix.n, 0
    if not up: sys.exit('No articles came out of that.')
    while len(up) > 1 or not depth: up = ix.level(up); depth += 1
    ix.f.close()
    with open(out + '/info', 'wb') as f: f.write(b'IWK1' + struct.pack('<5I', ix.n - 1, depth, leaf, articles, titles) + cut(plain(name), 31).ljust(32, b'\0') + date.encode()[:15].ljust(16, b'\0'))
    db.close(); shutil.rmtree(temp)
    size = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out))
    print('%d articles and %d other titles, %d MB, in %d minutes%s' % (articles, titles - articles, size >> 20, (time.time() - start) / 60, ', %d skipped' % bad if bad else ''))
    return size

def fetch(url, to):
    if os.path.exists(to): return
    print('Downloading', url)
    if subprocess.call(['curl', '-fL', '-C', '-', '--retry', '5', '-A', AGENT, '-o', to + '.part', url]): sys.exit("That didn't finish. Run it again to go on from there.")
    os.rename(to + '.part', to)

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('ipod', nargs='?', help='the iPod, or its card')
    p.add_argument('--simple', action='store_true', help='Simple English')
    p.add_argument('--intro', action='store_true', help='only the top of each article'); p.add_argument('--jobs', type=int, default=os.cpu_count())
    p.add_argument('--files', nargs=2, metavar=('DUMP', 'LIST'), help='a multistream dump and its index, already downloaded')
    o = p.parse_args(); here = os.path.join(ROOT, 'work/wikipedia'); os.makedirs(here, exist_ok=True)
    if o.ipod and not os.path.isdir(o.ipod): sys.exit("There's nothing at %s. Is the iPod in disk mode?" % o.ipod)
    wiki = 'simplewiki' if o.simple else 'enwiki'; out = os.path.join(here, wiki + ('-intro' if o.intro else ''))
    if o.files: dump, listing = o.files
    else:
        dump, listing = ('%s/%s-%s.bz2' % (here, wiki, x) for x in ('articles.xml', 'index.txt'))
        need = 2 if o.simple else 15 if os.path.exists(dump) else 50; free = shutil.disk_usage(here).free >> 30
        if free < need: sys.exit('This needs about %d GB free on this computer, and there are %d.' % (need, free))
        base = 'https://dumps.wikimedia.org/%s/latest/%s-latest-pages-articles-multistream' % (wiki, wiki)
        fetch(base + '-index.txt.bz2', listing); fetch(base + '.xml.bz2', dump)
    if not os.path.exists(out + '/info') or os.path.getmtime(out + '/info') < max(os.path.getmtime(dump), os.path.getmtime(__file__)):
        build(dump, listing, out, 'Simple English' if o.simple else 'English', time.strftime('%B %Y', time.localtime(os.path.getmtime(dump))), o.intro, o.jobs)
    size = sum(os.path.getsize(os.path.join(out, f)) for f in os.listdir(out))
    if not o.ipod: print("It's in", out); print('Copy what is in it to Apps/Data/Wikipedia on the iPod.'); return
    to = os.path.join(o.ipod, 'Apps/Data/Wikipedia'); os.makedirs(to, exist_ok=True)
    for f in os.listdir(to):
        if re.fullmatch(r'\.?_?(info|(text|index)\d+)', f): os.remove(os.path.join(to, f))
    if shutil.disk_usage(to).free < size * 1.02: sys.exit('The iPod has %d MB free and this needs %d. Try --intro.' % (shutil.disk_usage(to).free >> 20, size >> 20))
    print('Copying %d MB to the iPod...' % (size >> 20))
    for f in sorted(os.listdir(out), key=lambda f: f == 'info'): shutil.copyfile(os.path.join(out, f), os.path.join(to, f))
    app = os.path.join(ROOT, 'ipod/Apps/Wikipedia.app')
    if os.path.exists(app): shutil.copyfile(app, os.path.join(o.ipod, 'Apps/Wikipedia.app'))
    print('Done. Eject it before you unplug it.')
if __name__ == '__main__': main()
