#!/usr/bin/env python3
"""Run a monochrome 4G or an iPod mini without a window, like tools/emu.py does a 3G, and look at the result.
Needs ./setup.sh to have been run, and: pip install pillow

    tools/emu4g.py 24 @apps 14:shot 15:key:sel:120 17:shot

runs 24 emulated seconds, which takes about 2.5 times as long, and puts every shot in work/sheet.png, in order.
Events are TIME:WHAT, as for emu.py: key (menu play prev next sel hold), wheel (96 steps to a turn, about 5 a row in
menus), shot, peek, poke, and also:
    T:log:FILE  T:log:end      every function called: time, stack, to, from, r0 to r3
    T:dump:ADDR:LEN:FILE       memory, both in hex
    T:phones:0  T:phones:1     unplug headphones, or plug them in
    @apps                      short for: pick English, go to Extras, open Apps by 12.5 s

Options, before the time:
    --ipsw FILE    default $IPOD4G_IPSW or ~/Downloads/iPod_4.3.1.1.ipsw. For a mini, iPod_3.1.4.1 (first) or iPod_7.1.4.1 (second)
    --stock        Apple's firmware, unpatched
    --add F:/P     another file on the iPod's disk; repeatable
    --disk FILE    use this image as it is, instead of a new one in work/disk4g.img

Environment: TRACE=9cf04,7fbb4 prints each call to these addresses, with what the registers point at. PEEKAT=ADDR prints 64
bytes from there as well, each time. JUNK=N fills the memory with that byte first, as a real iPod's has something in it.
PHONES=1 starts with headphones in, and WAV=out.wav records them.
BATTERY=1 starts without a charger.
IDELOG=1 prints disk commands. LOG=info prints what clicky has to say, which is a lot.
It stops with WRITE TO PROTECTED MEMORY where a real iPod would restart.
"""
import glob, os, subprocess, sys
import emu
sys.path[:0] = [os.path.join(emu.ROOT, 'firmware')]
import patch
APPS = '4:key:sel:120 6.5:wheel:%d 8:key:sel:120 10:wheel:%d 12:key:sel:120'

def main(a):
    ipsw, stock, add, disk = os.environ.get('IPOD4G_IPSW', os.path.expanduser('~/Downloads/iPod_4.3.1.1.ipsw')), False, [], None
    while a and a[0].startswith('-'):
        k = a.pop(0)
        if k == '--stock': stock = True
        elif k == '--add': add.append(a.pop(0))
        elif k == '--ipsw': ipsw = a.pop(0)
        elif k == '--disk': disk = a.pop(0)
        else: sys.exit(__doc__)
    if not a: sys.exit(__doc__)
    shots = os.path.join(emu.WORK, 'shots4g'); os.makedirs(shots, exist_ok=True)
    for f in glob.glob(os.path.join(shots, '*.ppm')): os.unlink(f)
    fw = os.path.join(emu.WORK, 'firmware4g.bin'); raw = patch.stock(ipsw)
    model = patch.model_of(raw)
    if model not in ('4G', 'mini1', 'mini2'): sys.exit("That isn't the 4G's 3.1.1 or a mini's 1.4.1.")
    apps = (APPS % ((6, 17) if model == 'mini1' else (12, 15))).split()
    open(fw, 'wb').write(raw if stock else patch.patch(raw))
    if not disk:
        disk = os.path.join(emu.WORK, 'disk4g.img')
        subprocess.run([sys.executable, os.path.join(emu.ROOT, 'mkdisk.py'), fw, disk, os.path.join(emu.ROOT, 'ipod/Apps' if model == '4G' else 'mini/Apps'), *add], check=True)
    clicky = os.path.join(emu.ROOT, 'clicky')
    if subprocess.run(['cargo', 'build', '--release', '-q', '-p', 'clicky-core', '--features', 'manual-clock', '--example', 'headless4g'],
                      cwd=clicky, env=dict(os.environ, RUSTFLAGS='-Awarnings')).returncode: sys.exit('The emulator did not build.')
    events = [e for x in a[1:] for e in (apps if x == '@apps' else [x])]
    sys.stdout.flush()
    subprocess.run([os.path.join(clicky, 'target/release/examples/headless4g'), fw, disk, a[0], shots, *events],
                   env=dict(os.environ, **({} if model == '4G' else {'KIND': model})))
    emu.sheet('shots4g')

if __name__ == '__main__':
    main(sys.argv[1:])
