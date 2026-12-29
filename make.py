#!/usr/bin/env python3
"""Rebuild everything: the firmware patch, the system file and the bundled apps.
Needs: pip install ziglang pyelftools"""
import glob, os, sys, tempfile, subprocess
HERE = os.path.dirname(os.path.abspath(__file__)); os.chdir(HERE); sys.path.insert(0, 'sdk')
import build as kit
os.makedirs('ipod/Apps/System', exist_ok=True); os.makedirs('ipod/Apps/Games', exist_ok=True)
with tempfile.TemporaryDirectory() as t:
    o = lambda n: os.path.join(t, n)
    kit.compile_c('firmware/loader.c', o('l.o'))
    kit.link([o('l.o')], 'firmware/loader.ld', o('l.elf'), ['--no-gc-sections', '-e', 'apps_draw'])
    subprocess.run([sys.executable, 'firmware/mkpatch.py', o('l.elf'), 'firmware/loader_patch.json'], check=True)
    # without the limit, short functions are repeated so often that it doesn't fit in the 0x5000 bytes the loader reads
    kit.compile_c('system/system.c', o('s.o'), ['-mllvm', '-inline-threshold=25']); kit.compile_c('sdk/runtime.c', o('r.o'))
    kit.link([o('s.o'), o('r.o')], 'system/system.ld', o('s.elf'), ['--gc-sections', '-e', 'header'])
    from elftools.elf.elffile import ELFFile
    data = ELFFile(open(o('s.elf'), 'rb')).get_section_by_name('.image').data()
    open('ipod/Apps/System/apps.sys', 'wb').write(data)
    print('system: %d bytes' % len(data))
    # the same for the 4G and the two minis
    for name, model, file in ('4g', 4, 'apps4g.sys'), ('mini1', 11, 'appsm1.sys'), ('mini2', 12, 'appsm2.sys'):
        kit.compile_c('firmware/loader.c', o('l4.o'), ['-DMODEL=%d' % model])
        kit.link([o('l4.o')], 'firmware/loader%s.ld' % name, o('l4.elf'), ['--no-gc-sections', '-e', 'apps_draw'])
        subprocess.run([sys.executable, 'firmware/mkpatch4g.py', name, o('l4.elf'), 'firmware/loader_patch%s.json' % name], check=True)
        kit.compile_c('system/system.c', o('s4.o'), ['-DMODEL=%d' % model])
        kit.link([o('s4.o'), o('r.o')], 'system/system4g.ld', o('s4.elf'), ['--gc-sections', '-e', 'header'])
        data = ELFFile(open(o('s4.elf'), 'rb')).get_section_by_name('.image').data()
        to = 'mini/Apps' if model > 10 else 'ipod/Apps'
        os.makedirs(to + '/System', exist_ok=True)
        open(to + '/System/' + file, 'wb').write(data)
        print('system for the %s: %d bytes' % (name, len(data)))
for c in sorted(glob.glob('apps/*.c')):
    n = os.path.splitext(os.path.basename(c))[0]
    folder = '' if n in ('notes', 'Wikipedia') else 'Games/'
    for to, flags in ('ipod/Apps', []), ('mini/Apps', ['-DMINI']):       # a mini's screen is smaller, so it has its own
        os.makedirs(to + '/Games', exist_ok=True)
        kit.build([c], '%s/%s%s.app' % (to, folder, n[:1].upper() + n[1:]), flags=flags)
