#!/usr/bin/env python3
"""Draw Hard Drive's pictures and write them to apps/drive_art.h. Needs: pip install pillow
Each is drawn eight times too big, then shrunk to four shades (0 white, 3 black, 4 see-through), two pixels a byte."""
import os, random, sys
from PIL import Image, ImageDraw
K = 8
L = [255, 170, 85, 0]
class Art:
    def __init__(s, w, h):
        s.w, s.h = w, h; s.c = Image.new('L', (w*K, h*K), 255); s.a = Image.new('L', (w*K, h*K), 0)
        s.dc, s.da = ImageDraw.Draw(s.c), ImageDraw.Draw(s.a)
    def _(s, f, xy, shade, **k):
        xy = [v*K for v in xy]; getattr(s.dc, f)(xy, fill=L[shade], **k); getattr(s.da, f)(xy, fill=255, **k)
    def box(s, x, y, w, h, shade, r=0):
        xy = [x*K, y*K, (x+w)*K-1, (y+h)*K-1]; s.dc.rounded_rectangle(xy, r*K, fill=L[shade]); s.da.rounded_rectangle(xy, r*K, fill=255)
    def oval(s, x, y, w, h, shade): s._('ellipse', (x, y, x+w, y+h), shade)
    def poly(s, shade, *p): s._('polygon', [v for q in p for v in q], shade)
    def line(s, shade, t, *p):
        for d in (s.dc, s.da): d.line([(x*K, y*K) for x, y in p], fill=L[shade] if d is s.dc else 255, width=int(t*K), joint='curve')
    def pixels(s):
        c, a = (i.resize((s.w, s.h), Image.BOX) for i in (s.c, s.a)); cp, ap = c.load(), a.load(); o = []
        for y in range(s.h):
            for x in range(s.w):
                if ap[x, y] < 128: o.append(4); continue
                v = (cp[x, y]*1.0 - (255 - ap[x, y])) / (ap[x, y] / 255); o.append(min(3, max(0, round((255 - v) / 85))))
        return o

def car(turn):                                       # ours: low, wide and open, from behind; turn 0 to 2, to the right
    a = Art(50, 27); d = turn*2.2
    a.box(3, 15, 9, 11, 3, 2); a.box(38, 15, 9, 11, 3, 2)                                   # tyres
    if turn: a.box(40+d*.6, 13, 6, 10, 3, 2)
    a.line(3, 1.4, (9+d, 10), (13+d*1.4, 3.4), (37+d*1.4, 3.4), (41+d, 10))                 # windscreen, from behind the seats
    for x, y, w in ((14.5, 0, 9), (27, .8, 8.4)):                                           # driver and passenger
        a.oval(x+d*1.2, y, w, 9.6, 3); a.box(x+.8+d, y+6.4, w-1.6, 5, 0, 1.5)
    a.oval(15.7+d*1.2, .9, 6.6, 3.2, 1)                                                     # a cap
    a.poly(3, (28+d*1.2, 3), (24.4+d, 6), (24+d*.8, 10), (31+d, 10))                        # hair in the wind
    a.poly(3, (3, 20), (5, 10.5), (11+d, 8.3), (39+d, 8.3), (45+d*.3, 10.5), (47, 20), (45, 23.5), (5, 23.5))   # body
    a.poly(0, (4.6, 14), (6, 11.4), (11.4+d, 9.4), (38.6+d, 9.4), (44+d*.3, 11.4), (45.4, 14))
    a.poly(1, (4.4, 14.5), (45.6, 14.5), (45.8, 17), (4.2, 17))
    a.box(6, 14.6, 11, 4.6, 3, 1); a.box(33, 14.6, 11, 4.6, 3, 1)                           # lamps
    a.box(7, 15.6, 9, 2.6, 2); a.box(34, 15.6, 9, 2.6, 2)
    a.box(19, 15, 12, 4, 0); a.box(20.5, 16.2, 9, 1.6, 3)                                   # number plate
    a.box(5, 20, 40, 1.5, 2); a.box(13, 22.5, 4, 2.4, 1, 1); a.box(33, 22.5, 4, 2.4, 1, 1)
    return a
def under():                                         # the same car on its back, for crashes
    a = Art(50, 22)
    a.poly(3, (3, 6), (6, 2), (44, 2), (47, 6), (45, 13), (39, 16), (11, 16), (5, 13)); a.box(6, 4, 38, 7, 2); a.box(10, 5, 30, 2, 0); a.box(14, 8, 22, 2, 1)
    a.box(2, 0, 9, 10, 3, 2); a.box(39, 0, 9, 10, 3, 2); a.box(5, 3, 3, 4, 1); a.box(42, 3, 3, 4, 1)
    a.poly(3, (12, 16), (16, 21), (34, 21), (38, 16)); a.poly(1, (15, 16), (17.5, 20), (32.5, 20), (35, 16))
    return a
def saloon():
    a = Art(40, 28); a.box(3, 19, 7, 9, 3, 2); a.box(30, 19, 7, 9, 3, 2)
    a.poly(3, (6, 12), (10, 1), (30, 1), (34, 12)); a.poly(1, (9, 11), (12, 3), (28, 3), (31, 11)); a.poly(0, (11, 11), (13.5, 3), (18, 3), (15.5, 11))
    a.box(1.5, 10.5, 37, 13.5, 3, 3); a.box(3, 12, 34, 6, 2, 2); a.box(3, 12, 34, 1.6, 0)
    a.box(4, 15, 7, 4, 0); a.box(29, 15, 7, 4, 0); a.box(5, 16, 5, 2, 2); a.box(30, 16, 5, 2, 2)
    a.box(14.5, 15.5, 11, 4, 0); a.box(3, 20.5, 34, 1.5, 1)
    return a
def beetle():
    a = Art(36, 29); a.box(3, 20, 7, 9, 3, 2); a.box(26, 20, 7, 9, 3, 2)
    a.oval(5, 0, 26, 26, 3); a.oval(6.5, 1.5, 23, 23, 0); a.poly(3, (9, 11), (11.5, 4), (24.5, 4), (27, 11)); a.poly(1, (11, 10), (12.8, 5.3), (23.2, 5.3), (25, 10))
    a.oval(0, 11, 12, 15, 3); a.oval(24, 11, 12, 15, 3); a.oval(1.3, 12.3, 9, 11, 1); a.oval(25.7, 12.3, 9, 11, 1)
    for i in range(4): a.box(14, 13+i*1.9, 8, .9, 3)
    a.oval(4, 16, 4.5, 5, 3); a.oval(27.5, 16, 4.5, 5, 3); a.box(2, 23, 32, 2.6, 3); a.box(3, 23.6, 30, 1.2, 0)
    return a
def truck():
    a = Art(46, 56); a.box(4, 46, 9, 10, 3, 2); a.box(33, 46, 9, 10, 3, 2)
    a.box(0, 0, 46, 46, 3, 1); a.box(1.5, 1.5, 43, 42, 0); a.box(22.3, 3, 1.4, 40, 3); a.box(3, 3, 19, 39, 1); a.box(24, 3, 19, 39, 1)
    a.box(19.5, 6, 1.3, 33, 3); a.box(25.2, 6, 1.3, 33, 3)
    a.oval(7, 14, 8, 16, 3); a.oval(9, 18, 4, 8, 0); a.oval(29, 14, 8, 16, 3); a.oval(31, 18, 4, 8, 0)          # its freight: loudspeakers
    a.box(1, 44, 44, 5, 3); a.box(3, 45, 6, 3, 0); a.box(37, 45, 6, 3, 0); a.box(18, 45, 10, 3, 1)
    return a
def palm():
    a = Art(56, 84)
    for t, s in ((5, 3), (2.6, 1)): a.line(s, t, (25, 84), (26, 66), (28, 48), (32, 30), (34, 19))
    for y in range(24, 84, 6): a.line(3, 1, (22+max(0, 60-y)*.13+(1 if y < 50 else 0), y), (28.5+max(0, 60-y)*.15, y+1))
    for tip in ((3, 30), (0, 16), (10, 4), (30, 0), (50, 4), (56, 18), (52, 34), (16, 38), (42, 40)):
        x, y = tip; mx, my = (34+x)/2, min(17, y)-3
        a.poly(3, (34, 17), (mx-1, my-2), (x, y), (mx+1, my+5)); a.line(1, .9, (34, 17), (mx, my+1), ((mx+x)/2, (my+y)/2+.5))
    for x in (30, 34, 37): a.oval(x-2, 18, 4.5, 4.5, 3)
    return a
def cactus():
    a = Art(30, 44)
    for s, g in ((3, 0), (1, 1.5)):
        a.box(11+g, 0+g, 9-2*g, 46, s, 4); a.box(0+g, 12+g, 7-2*g, 15-2*g, s, 3); a.box(3+g*0, 21+g, 11, 6.5-2*g, s, 1)
        a.box(24+g, 8+g, 6-2*g, 15-2*g, s, 2.6); a.box(17, 17+g, 10, 6-2*g, s, 1)
    a.box(14, 3, 1, 41, 3); a.box(17, 3, 1, 41, 3)
    return a
def pine():
    a = Art(44, 72); a.box(19, 60, 6, 12, 3)
    for i, (y, w) in enumerate(((0, 17), (12, 26), (25, 34), (38, 42))):
        h = 25; a.poly(3, (22, y), (22-w/2, y+h), (22-w/4, y+h-3), (22, y+h+1), (22+w/4, y+h-3), (22+w/2, y+h))
        a.poly(2, (21, y+5), (21-w/2+6, y+h-4), (21-w/6, y+h-6))
    return a
def snowpine():
    a = pine()
    for y, w in ((0, 17), (12, 26), (25, 34), (38, 42)):
        a.poly(0, (22, y+1), (22-w/2+2.5, y+20), (22-w/5, y+13), (22, y+18), (22+w/5, y+12), (22+w/2-5, y+17))
    return a
def rock():
    a = Art(46, 26); a.poly(3, (0, 26), (3, 13), (12, 3), (24, 0), (36, 6), (43, 15), (46, 26))
    a.poly(1, (3, 24), (5, 14), (13, 5), (23, 2), (20, 12), (12, 16), (10, 24)); a.poly(2, (20, 12), (23, 2), (35, 7.5), (41, 16), (43, 24), (27, 24))
    return a
def bush():
    a = Art(40, 18)
    for x, y, r in ((0, 6, 13), (9, 0, 17), (21, 2, 15), (28, 7, 12)): a.oval(x, y, r, r+4, 3)
    for x, y, r in ((2, 8, 7), (12, 2, 9), (24, 4, 7)): a.oval(x, y, r, r*.7, 1)
    return a
def tower():
    a = Art(52, 100); a.box(0, 4, 52, 96, 3); a.box(2, 0, 20, 6, 3); a.box(38, 2, 2, 5, 3); r = random.Random(7)
    a.box(1, 5, 50, 95, 2)
    for y in range(9, 94, 7):
        for x in range(4, 48, 7): a.box(x, y, 5, 4.5, r.choice((0, 0, 3, 3, 1)))
    return a
def lamp():
    a = Art(30, 80); a.box(24, 6, 4, 74, 3); a.box(25.3, 6, 1.2, 74, 0); a.line(3, 3.4, (26, 8), (22, 3), (8, 3)); a.line(0, 1, (25.8, 8), (22, 3), (8, 3)); a.box(1, 2, 12, 5, 3, 2); a.box(2, 4.6, 10, 2.4, 0)
    return a
def bend():
    a = Art(26, 30); a.box(5, 16, 3, 14, 3); a.box(18, 16, 3, 14, 3); a.box(0, 0, 26, 18, 3, 1); a.box(1.3, 1.3, 23.4, 15.4, 0)
    for x in (3, 12): a.poly(3, (x, 2.5), (x+4.5, 2.5), (x+11, 9), (x+4.5, 15.5), (x, 15.5), (x+6, 9))
    return a
def board():
    a = Art(76, 50); a.box(10, 30, 4, 20, 3); a.box(62, 30, 4, 20, 3); a.box(0, 0, 76, 34, 3, 1); a.box(2, 2, 72, 30, 0)
    a.box(8, 5, 15, 25, 3, 2); a.box(10, 7, 11, 8, 0); a.oval(11.2, 18.5, 8.6, 8.6, 1); a.oval(14, 21.3, 3, 3, 3)      # a small player and its tune
    for x in (34, 54): a.oval(x, 21, 8, 6.5, 3); a.box(x+6, 7, 2, 17, 3)
    a.poly(3, (40, 7), (62, 5), (62, 10), (40, 12))
    return a
def fork():
    a = Art(64, 46); a.box(12, 20, 4, 26, 3); a.box(48, 20, 4, 26, 3); a.box(0, 0, 64, 26, 3, 1); a.box(1.5, 1.5, 61, 23, 0)
    for f in (lambda x: x, lambda x: 64-x): a.poly(3, *((f(x), y) for x, y in ((4, 13), (13, 4), (13, 9.5), (28, 9.5), (28, 16.5), (13, 16.5), (13, 22))))
    return a
ALL = dict(CAR=(car(0), 720), CAR_TURN=(car(1), 720), CAR_HARD=(car(2), 720), UNDER=(under(), 720), SALOON=(saloon(), 760), BEETLE=(beetle(), 680), TRUCK=(truck(), 1000),
           PALM=(palm(), 1700), CACTUS=(cactus(), 700), PINE=(pine(), 1500), SNOWPINE=(snowpine(), 1500), ROCK=(rock(), 900), BUSH=(bush(), 900), TOWER=(tower(), 2600),
           LAMP=(lamp(), 800), BEND=(bend(), 700), BOARD=(board(), 1900), FORK=(fork(), 1500))
if __name__ == '__main__':
    out = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'apps/drive_art.h')
    f = open(out, 'w'); f.write('/* Hard Drive\'s pictures, made by tools/drive_art.py: two pixels a byte, left one low; 0 white to 3 black, 4 see-through. */\n')
    f.write('enum { %s, PICTURES };\n' % ', '.join(ALL))
    total = 0
    for n, (a, _) in ALL.items():
        p = a.pixels(); assert a.w % 2 == 0; b = [p[i] | p[i+1] << 4 for i in range(0, len(p), 2)]; total += len(b)
        f.write('static const u8 %s_ART[] = {' % n + ''.join(('\n    ' if i % 32 == 0 else '') + '%d,' % v for i, v in enumerate(b)) + ' };\n')
    f.write('static const struct { const u8 *bits; short w, h, wide; } ART[] = {     /* wide: on the road, in its units */\n')
    f.writelines('    [%s] = { %s_ART, %d, %d, %d },\n' % (n, n, a.w, a.h, wide) for n, (a, wide) in ALL.items()); f.write('};\n'); f.close()
    print(out, total, 'bytes of pictures')
    if len(sys.argv) > 1:
        s = Image.new('RGB', (1300, 720), (120, 150, 190)); x = y = 6; tall = 0
        for a, _ in ALL.values():
            i = Image.new('RGB', (a.w, a.h), (120, 150, 190)); i.putdata([(120, 150, 190) if v == 4 else (L[v],)*3 for v in a.pixels()]); i = i.resize((a.w*4, a.h*4), 0)
            if x + i.width > 1290: x, y, tall = 6, y + tall + 8, 0
            s.paste(i, (x, y)); x += i.width + 8; tall = max(tall, i.height)
        s.save(sys.argv[1])
