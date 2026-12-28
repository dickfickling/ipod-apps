#!/usr/bin/env python3
"""Make site/fonts.h, the page's stand-ins for Apple's fonts, from X11's Helvetica bitmaps.

    apt-get download xfonts-75dpi && dpkg -x xfonts-75dpi*.deb x && site/fonts.py x/usr/share/fonts/X11/75dpi
"""
import gzip, os, struct, sys
FONTS = [('helvB12', 12, 15), ('helvR10', 11, 13), ('helvR08', 9, 11), ('helvB14', 15, 19)]     # menu, small, tiny, big: file, baseline, height
KEEP = [*range(32, 127), *range(0xa1, 0x100), *map(ord, '–—‘’“”„•…™')]
def glyphs(path):
    d = gzip.open(path).read()
    tables = {t: at for t, _, _, at in (struct.unpack_from('<4I', d, 8 + 16 * i) for i in range(struct.unpack_from('<I', d, 4)[0]))}
    def table(t):
        f = struct.unpack_from('<I', d, tables[t])[0]
        return f, tables[t] + 4, '>' if f & 4 else '<'
    f, at, e = table(4)                                       # sizes
    if f & 0x100: size = [tuple(b - 128 for b in d[at + 2 + 5 * i:at + 7 + 5 * i]) for i in range(struct.unpack_from(e + 'H', d, at)[0])]
    else: size = [struct.unpack_from(e + '5h', d, at + 4 + 12 * i) for i in range(struct.unpack_from(e + 'I', d, at)[0])]
    f, at, e = table(8)                                       # pictures
    n = struct.unpack_from(e + 'I', d, at)[0]; start = struct.unpack_from(e + '%dI' % n, d, at + 4); base = at + 20 + 4 * n; pad = 1 << (f & 3)
    _, at, e = table(32)                                      # which character is which
    c0, c1, r0, r1, _ = struct.unpack_from(e + '5H', d, at); out = {}
    for i, (r, c) in enumerate((r, c) for r in range(r0, r1 + 1) for c in range(c0, c1 + 1)):
        g = struct.unpack_from(e + 'H', d, at + 10 + 2 * i)[0]
        if g == 65535 or r << 8 | c not in KEEP: continue
        left, right, wide, up, down = size[g]; w, step = right - left, ((right - left + 7) // 8 + pad - 1) // pad * pad; bits = b''
        for y in range(up + down):
            row = d[base + start[g] + y * step:][:(w + 7) // 8]
            bits += row if f & 8 else bytes(int('{:08b}'.format(b)[::-1], 2) for b in row)
        out[r << 8 | c] = (left, w, up, up + down, wide, bits)
    return out
if __name__ == '__main__':
    o = ['''/* Made by site/fonts.py from X11's bitmap fonts, for the page only; the iPod uses its own.
 * Copyright 1984-1989, 1994 Adobe Systems Incorporated. Copyright 1988, 1994 Digital Equipment Corporation.
 * Adobe is a trademark of Adobe Systems Incorporated which may be registered in certain jurisdictions. Permission to use
 * these trademarks is hereby granted only in association with the images described in this file.
 * Permission to use, copy, modify, distribute and sell this software and its documentation for any purpose and without fee
 * is hereby granted, provided that the above copyright notices appear in all copies and that both those copyright notices
 * and this permission notice appear in supporting documentation, and that the names of Adobe Systems and Digital Equipment
 * Corporation not be used in advertising or publicity pertaining to distribution of the software without specific, written
 * prior permission. Adobe Systems and Digital Equipment Corporation make no representations about the suitability of this
 * software for any purpose. It is provided "as is" without express or implied warranty. */
typedef struct { unsigned short code; signed char left, w, up, h, wide; unsigned short bits; } Glyph;''']
    rows = []
    for k, (name, base, high) in enumerate(FONTS):
        g = glyphs(os.path.join(sys.argv[1], name + '.pcf.gz')); bits = b''; t = []
        for c in sorted(g):
            l, w, up, h, wide, b = g[c]; t.append('{%d,%d,%d,%d,%d,%d,%d}' % (c, l, w, up, h, wide, len(bits))); bits += b
        o += ['static const Glyph g%d[] = {%s};' % (k, ','.join(t)), 'static const unsigned char b%d[] = {%s};' % (k, ','.join(map(str, bits)))]
        rows.append('{g%d, b%d, %d, %d}' % (k, k, len(t), base))
    o.append('static const struct { const Glyph *g; const unsigned char *bits; int n, base; } FONTS[] = {%s};' % ', '.join(rows))
    open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'fonts.h'), 'w').write('\n'.join(o) + '\n')
