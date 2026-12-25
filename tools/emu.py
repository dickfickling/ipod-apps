#!/usr/bin/env python3
"""Run the iPod without a window, following a script, and look at the result.
Needs ./setup.sh to have been run, and: pip install pillow

    tools/emu.py 14 @apps 8.6:key:sel:120 10:shot 12:shot

runs 14 emulated seconds (about real time) and puts every shot in work/sheet.png, in order.

Events are TIME:WHAT, in seconds since power-on:
    T:key:NAME:MS          press menu, play, prev, next, sel or hold
    T:wheel:N              turn the wheel; 96 steps to a turn, 6 a row in menus, minus is back
    T:shot                 save the screen
    T:peek:ADDR:LEN        print memory          T:poke:ADDR:WORD   change it
    T:phones:in|out        the headphone plug
    T:cov:start|FILE       record which code runs, for  tools/fw.py only
    T:bot:N  T:snake:N  T:macman     play Simon to level N, Snake to length N, MAC-MAN; the app
                           must be on its Press Select screen (MAC-MAN) or just started
    T:syms:NAME            another of the --syms apps is opening; stops the bots
    @apps                  short for: pick English, go to Extras, open Apps by 7.1 s
    @games                 the same for the Games menu

Options, before the time:
    --ipsw FILE    default $IPOD_IPSW or ~/Downloads/iPod_2.2.3.ipsw
    --stock        Apple's firmware, unpatched
    --syms APP     let bots and peek see an app's variables, e.g. --syms snake; repeatable.
                   Then T:peek:NAME:LEN works for the first one
    --add F:/P     another file on the iPod's disk, e.g. My.app:/Apps/My.app; repeatable
    --disk FILE    use this image as it is, instead of a new one in work/disk.img
    --keep         write the iPod's changes back to the image (then see tools/fatcheck.py)
    -v             don't hide the emulator's own statistics

Environment, for finding out what the OS does:
    TRACE=9d8b0,8af40    print each call to these addresses: time, r0-r3, what they point at,
                         return addresses
    FIND=text            print calls that are passed a pointer to this text
    FIND==2136,2880      print calls that are passed one of these numbers
    TONES=1              print key presses, wheel turns and sounds
    LOG=1 IRQ=1 IO=1 HOT=1 STOP=ADDR   disk, interrupts, registers, hot spots, stop at ADDR
"""
import glob, os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK = os.path.join(ROOT, 'work')
sys.path[:0] = [os.path.join(ROOT, 'firmware')]
NAV = {'@apps': '3:key:sel:120 4.2:wheel:6 5:key:sel:120 5.9:wheel:18 7.1:key:sel:120',
       '@games': '3:key:sel:120 4.2:wheel:6 5:key:sel:120 5.9:wheel:24 7.1:key:sel:120'}
NOISE = 'core', 'raw', 'gap', '  R', '  W'

def symbols(app):
    c = next(p for p in (os.path.join(ROOT, 'apps', app + '.c'), app) if os.path.exists(p))
    out = subprocess.run([sys.executable, os.path.join(ROOT, 'sdk/build.py'), c, '-o', os.path.join(WORK, 'syms.app'), '--symbols'],
                         capture_output=True, text=True, check=True).stdout
    return dict(l.split('=') for l in out.split('\n') if '=' in l)

def run(seconds, events, ipsw, stock=False, syms=(), add=(), disk=None, keep=False, out='shots'):
    """Returns what the runner printed. Shots are in work/<out>/*.ppm, named by time."""
    import patch
    os.makedirs(os.path.join(WORK, out), exist_ok=True)
    for f in glob.glob(os.path.join(WORK, out, '*.ppm')): os.unlink(f)
    fw = os.path.join(WORK, 'firmware.bin'); raw = patch.stock(ipsw)
    open(fw, 'wb').write(raw if stock else patch.patch(raw))
    if not disk:
        disk = os.path.join(WORK, 'disk.img')
        subprocess.run([sys.executable, os.path.join(ROOT, 'mkdisk.py'), fw, disk, os.path.join(ROOT, 'ipod/Apps'), *add], check=True)
    env = dict(os.environ)
    if keep: env['KEEP'] = '1'
    tables = [(os.path.basename(a), symbols(a)) for a in syms]
    for i, (n, t) in enumerate(tables):
        env['SYMS_' + n] = ','.join('%s=%s' % x for x in t.items())
        if not i: env['SYMS'] = env['SYMS_' + n]
    ev = []
    for e in events:
        p = e.split(':')
        if len(p) > 2 and p[1] == 'peek' and tables: p[2] = tables[0][1].get(p[2], p[2])
        ev += NAV[e].split() if e in NAV else [':'.join(p)]
    cargo = ['cargo', 'build', '--release', '-q', '-p', 'clicky-core', '--example', 'headless3g']
    clicky = os.path.join(ROOT, 'clicky')
    if subprocess.run(cargo, cwd=clicky, env=dict(env, RUSTFLAGS='-Awarnings')).returncode: sys.exit('The emulator did not build.')
    exe = os.path.join(clicky, 'target/release/examples/headless3g')
    r = subprocess.run([exe, fw, disk, str(seconds), os.path.join(WORK, out), *ev], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    return r.stdout.decode('utf8', 'replace')

def sheet(out='shots', columns=4):
    from PIL import Image
    when = lambda p: os.path.basename(p)[:-4]
    f = sorted(glob.glob(os.path.join(WORK, out, '*.ppm')), key=lambda p: float('inf') if when(p) == 'final' else float(when(p)))
    if not f: return
    W = Image.new('RGB', (columns * 328, ((len(f) - 1) // columns + 1) * 264), (200, 60, 60))
    for i, p in enumerate(f): W.paste(Image.open(p).resize((320, 256), 0), (i % columns * 328 + 4, i // columns * 264 + 4))
    W.save(os.path.join(WORK, 'sheet.png')); print('work/sheet.png:', *[os.path.basename(p)[:-4] for p in f])

if __name__ == '__main__':
    o = dict(ipsw=os.environ.get('IPOD_IPSW', os.path.expanduser('~/Downloads/iPod_2.2.3.ipsw')), syms=[], add=[]); verbose = False
    a = sys.argv[1:]
    while a and a[0].startswith('-'):
        k = a.pop(0)
        if k in ('--stock', '--keep'): o[k[2:]] = True
        elif k in ('--syms', '--add'): o[k[2:]].append(a.pop(0))
        elif k in ('--ipsw', '--disk'): o[k[2:]] = a.pop(0)
        elif k == '-v': verbose = True
        else: sys.exit(__doc__)
    if not a: sys.exit(__doc__)
    for l in run(float(a[0]), a[1:], **o).split('\n'):
        if l and (verbose or not (l.startswith(NOISE) or 'regs' in l)): print(l[:1200])
    sheet()
