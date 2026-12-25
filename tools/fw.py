#!/usr/bin/env python3
"""Look around inside Apple's OS image. Needs: pip install capstone

    tools/fw.py unpack ~/Downloads/iPod_2.2.3.ipsw   first, once; fills work/ (never commit it)
    tools/fw.py dis 9d8a0-40 61a70-61b00             disassemble: START-LENGTH, or START-END
                                                     (more than 3 hex digits after - is an end)
    tools/fw.py callers 9d8b0 ab774                  direct branches to it, and words holding it
    tools/fw.py words 2880 33000013                  where a 32-bit value appears
    tools/fw.py find 'Brick' 'Notes\\'                where text appears
    tools/fw.py menus Notes Brick                    menu definitions that mention these names
    tools/fw.py fonts                                the {character map, font} table
    tools/fw.py only WANTED OTHER...                 functions run in coverage file WANTED but in
                                                     none of the others (see cov in tools/emu.py)

Addresses are hex. The OS runs at address 0, so an address is also an offset in work/osos.bin.
callers only sees direct branches: calls through tables of functions (most of the UI) hold
self-relative offsets, so use TRACE in tools/emu.py for those.
"""
import bisect, collections, os, re, struct, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, 'work')
CODE_END = 0x14d000                      # code is below this; data and resources above

def unpack(ipsw):
    sys.path.insert(0, os.path.join(ROOT, 'firmware'))
    import patch
    raw = patch.stock(ipsw)
    at, size = struct.unpack_from('<II', raw, patch.DIR + 12)
    os.makedirs(WORK, exist_ok=True)
    open(os.path.join(WORK, 'Firmware-2.2.3'), 'wb').write(raw)
    open(os.path.join(WORK, 'osos.bin'), 'wb').write(raw[at:at + size])
    print('work/osos.bin: %#x bytes' % size)

def load():
    global b, w, where
    try: b = open(os.path.join(WORK, 'osos.bin'), 'rb').read()
    except FileNotFoundError: sys.exit('Run  tools/fw.py unpack IPSW  first.')
    w = struct.unpack('<%dI' % (len(b) // 4), b[:len(b) // 4 * 4])
    where = collections.defaultdict(list)
    for i, x in enumerate(w): where[x].append(i * 4)

def branches():
    """(from, to, is a call)"""
    for i in range(CODE_END // 4):
        if w[i] >> 25 & 7 == 5:
            o = w[i] & 0xffffff
            yield i * 4, i * 4 + 8 + 4 * (o - (o >> 23 << 24)), bool(w[i] >> 24 & 1)

def dis(span):
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM); md.skipdata = True
    a, z = span.split('-'); a, z = int(a, 16), int(z, 16) if len(z) > 3 else int(a, 16) + int(z, 16)
    print('##', hex(a))
    for i in md.disasm(b[a:z], a):
        m = re.search(r'\[pc, #(-?0x[0-9a-f]+|-?\d+)\]', i.op_str)
        t = i.address + 8 + int(m[1], 0) if m else -1
        print(' ', hex(i.address), i.mnemonic, i.op_str, '; =' + hex(struct.unpack_from('<I', b, t)[0]) if 0 <= t < len(b) - 4 else '')

def resources(at=0x181d20):
    """The English resource database: {type: [(id, offset, length)]}, and where its data starts"""
    _, off, count = struct.unpack_from('<3I', b, at); R = {}
    for k in range(count):
        e = at + 12 + k * 16
        n, _, to = struct.unpack_from('<3I', b, e + 4)
        R[b[e:e + 4][::-1].decode()] = [struct.unpack_from('<3I', b, at + to + j * 12) for j in range(n)]
    return R, at + off

def menus(names):
    R, D = resources()
    S = {a: b[D + o:D + o + n].split(b'\0')[0].decode('utf8', 'replace') for a, o, n in R['Str ']}
    print('strings:', [(hex(k), hex(next(D + o for a, o, n in R['Str '] if a == k)), v) for k, v in S.items() if v.strip('\xa0 ') in names])
    for a, o, n in R['Menu']:
        q = struct.unpack_from('<%dI' % (n // 4), b, D + o); hit = [S[x] for x in q if x in S]
        if n < 900 and any(h.strip('\xa0 ') in names for h in hit):
            print('menu %#x at %#x: %s' % (a, D + o, hit))
            for i in range(0, len(q), 8): print('   %#x' % (D + o + i * 4), ' '.join('%8x' % x for x in q[i:i + 8]))

def fonts():
    for r in [*range(0x314e90, 0x314ef8, 8), 0x315c30, 0x315d70, 0x315d78, 0x315d80]:
        m, f = struct.unpack_from('<II', b, r - 4)
        print('table entry %#x: font %#x, map %#x, ascent %d, descent %d' % (r, f, m, *struct.unpack_from('<hh', b, f + 0x50)))

def only(wanted, *others):
    read = lambda f: {int(l.split()[0], 16) for l in open(f)}
    A = set().union(*map(read, others)); calls = collections.defaultdict(list)
    for at, to, call in branches():
        if 0 <= to < CODE_END and w[at // 4] >> 28 == 14: calls[to].append((at, call))
    starts = sorted({t for t, c in calls.items() if any(k for _, k in c)} |
                    {i * 4 for i in range(CODE_END // 4) if w[i] & 0xffff4000 == 0xe92d4000})
    start = lambda a: starts[bisect.bisect_right(starts, a) - 1]
    F = collections.Counter(start(a) for a in read(wanted) - A if a < CODE_END)
    rows = []
    for s in F:
        e = starts[bisect.bisect_right(starts, s)]
        if not any(a in A for a in range(s, e, 4)):
            rows.append((e - s, hex(s), [hex(start(q)) + '*' * (start(q) in F) for q, _ in calls[s]][:6], len(where[s])))
    print('bytes, start, called from (* = also only here), words pointing at it')
    for r in sorted(rows, reverse=True)[:30]: print(*r)

if __name__ == '__main__':
    if len(sys.argv) < 2 or (len(sys.argv) < 3 and sys.argv[1] != 'fonts'): sys.exit(__doc__)
    what, args = sys.argv[1], sys.argv[2:]
    if what == 'unpack': unpack(args[0]); sys.exit()
    load()
    if what == 'dis': [dis(a) for a in args]
    elif what == 'callers':
        B = list(branches())
        for a in args:
            t = int(a, 16); print(hex(t), [('bl ' if c else 'b ') + hex(s) for s, to, c in B if to == t], 'words', [hex(x) for x in where[t]])
    elif what == 'words': [print(a, [hex(x) for x in where[int(a, 16)]][:40]) for a in args]
    elif what == 'find':
        for a in args: print(a, [(hex(m.start()), b[max(0, m.start() - 8):m.start() + 28]) for m in re.finditer(re.escape(a.encode()), b)][:20])
    elif what == 'menus': menus(args)
    elif what == 'fonts': fonts()
    elif what == 'only': only(*args)
    else: sys.exit(__doc__)
