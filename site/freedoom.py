#!/usr/bin/env python3
"""Make site/files/freedoom.bin for the page, a gzipped wad: the first episode of Freedoom (BSD licence), with only what it uses.

    site/freedoom.py [freedoom1.wad]      without one, it's downloaded
"""
import gzip, io, os, re, struct, subprocess, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__)); OUT = HERE + '/files/freedoom.bin'
URL = 'https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip'
name = lambda b: b.split(b'\0')[0].decode().upper()
def main():
    if len(sys.argv) > 1: d = open(sys.argv[1], 'rb').read()
    else:
        z = zipfile.ZipFile(io.BytesIO(subprocess.run(['curl', '-sSfL', URL], check=True, stdout=subprocess.PIPE).stdout))
        d = z.read('freedoom-0.13.0/freedoom1.wad')
    n, at = struct.unpack_from('<II', d, 4)
    lumps = [(name(e[8:16]), d[p:p + s]) for e in (d[at + 16 * i:at + 16 * i + 16] for i in range(n)) for p, s in [struct.unpack('<II', e[:8])]]
    first = {k: v for k, v in reversed(lumps)}
    lumps = [(k, first['DEMO1'] if k[:4] == 'DEMO' else v) for k, v in lumps]     # the others are of other episodes
    # ---- the maps to keep, and the walls and floors in them
    maps, used, i = [], set(), 0
    LUMPS = 'THINGS LINEDEFS SIDEDEFS VERTEXES SEGS SSECTORS NODES SECTORS REJECT BLOCKMAP'.split()
    rest = []
    while i < n:
        k, v = lumps[i]
        if re.fullmatch(r'E\dM\d', k):
            if k[1] == '1':
                maps += lumps[i:i + 11]
                m = dict(lumps[i + 1:i + 11])
                for s in range(0, len(m['SIDEDEFS']), 30): used |= {name(m['SIDEDEFS'][s + 4 + 8 * j:s + 12 + 8 * j]) for j in range(3)}
                for s in range(0, len(m['SECTORS']), 26): used |= {name(m['SECTORS'][s + 4 + 8 * j:s + 12 + 8 * j]) for j in range(2)}
            i += 11
        else: rest.append((k, v)); i += 1
    # ---- textures: whole groups, as switches and moving ones go by order
    src = open(os.path.join(HERE, '../doom/source/doomgeneric/p_switch.c')).read() + open(os.path.join(HERE, '../doom/source/doomgeneric/p_spec.c')).read()
    for a, b in re.findall(r'\{"(\w+)",\s*"(\w+)"', src) + re.findall(r'true,\s*"(\w+)",\s*"(\w+)"', src): used |= {a, b}
    used |= {'SKY1', 'SKY2', 'SKY3', 'SKY4', 'F_SKY1', 'FLOOR4_8', 'FLOOR7_2'}
    pn = first['PNAMES']; patches = [name(pn[4 + 8 * j:12 + 8 * j]) for j in range(struct.unpack_from('<I', pn)[0])]
    texs, keep = [], []
    for t in ('TEXTURE1', 'TEXTURE2'):
        if t not in first: continue
        v = first[t]; c = struct.unpack_from('<I', v)[0]
        for o in struct.unpack_from('<%dI' % c, v, 4): texs.append((name(v[o:o + 8]), v[o:o + 22 + 10 * struct.unpack_from('<H', v, o + 20)[0]]))
    names = [t for t, _ in texs]
    anims = [(names.index(a), names.index(b)) for b, a in re.findall(r'\{true,\s*"(\w+)",\s*"(\w+)"', src) if a in names and b in names]
    span = {j for a, b in anims for j in range(a, b + 1)} | {0}
    pick = [t for j, t in enumerate(texs) if t[0] in used or j in span]
    need, body = [], b''
    tab = struct.pack('<I', len(pick)); o = 4 + 4 * len(pick)
    for _, v in pick:
        v = bytearray(v)
        for q in range(22, len(v), 10):
            p = patches[struct.unpack_from('<H', v, q + 4)[0]]
            if p not in need: need.append(p)
            struct.pack_into('<H', v, q + 4, need.index(p))
        tab += struct.pack('<I', o); o += len(v); body += bytes(v)
    # ---- everything else, without what only other episodes have
    out, zone = [], ''
    flats = [k for k, v in rest if len(v) == 4096]
    fspan = set()
    for b, a in re.findall(r'\{false,\s*"(\w+)",\s*"(\w+)"', src):
        if a in flats and b in flats: fspan |= set(flats[flats.index(a):flats.index(b) + 1])
    for k, v in rest:
        if k.endswith('_START') or k.endswith('_END'):
            zone = k[0] if k.endswith('_START') else ''
            if k in ('P_START', 'F_START', 'S_START', 'P_END', 'F_END', 'S_END'): out.append((k, v)) if k[0] != 'P' else None
            continue
        if zone == 'P': continue
        if zone == 'F' and k not in used | fspan: continue
        if k == 'TEXTURE1': v = tab + body
        if k == 'TEXTURE2': continue
        if k == 'PNAMES': v = struct.pack('<I', len(need)) + b''.join(p.encode().ljust(8, b'\0') for p in need)
        if re.match(r'D_E[2-4]M|D_(RUNNIN|STALKS|COUNTD|BETWEE|DOOM|THE_DA|SHAWN|DDTBLU|IN_CIT|DEAD|STLKS|MESSAG|ROMERO|MESSG|AMPIE|ADRIAN|TENSE|OPENIN|EVIL|ULTIMA|READ_M|DM2)|WIA[12]|WILV[123]|CWILV|WIMAP[123]|DMX|GENMIDI', k): continue
        if v and k in out: continue
        out.append((k, v))
    have = {k for k, _ in out}
    out = maps + [(p, first[p]) for p in need if p not in have] + out
    data, table = b'', b''
    same = {}
    for k, v in out:
        if v and v in same: p = same[v]
        else:
            p = 12 + len(data); same[v] = p; data += v + b'\0' * (-len(v) % 4)
        table += struct.pack('<II8s', p, len(v), k.encode())
    os.makedirs(HERE + '/files', exist_ok=True)
    open(OUT, 'wb').write(gzip.compress(struct.pack('<4sII', b'IWAD', len(out), 12 + len(data)) + data + table, 9, mtime=0))
    print(OUT, len(out), 'lumps', os.path.getsize(OUT))
main()
