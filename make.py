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
    kit.compile_c('system/system.c', o('s.o')); kit.compile_c('sdk/runtime.c', o('r.o'))
    kit.link([o('s.o'), o('r.o')], 'system/system.ld', o('s.elf'), ['--gc-sections', '-e', 'header'])
    from elftools.elf.elffile import ELFFile
    data = ELFFile(open(o('s.elf'), 'rb')).get_section_by_name('.image').data()
    open('ipod/Apps/System/apps.sys', 'wb').write(data)
    print('system: %d bytes' % len(data))
for c in sorted(glob.glob('apps/*.c')):
    n = os.path.splitext(os.path.basename(c))[0]
    folder = '' if n in ('notes', 'Wikipedia') else 'Games/'
    kit.build([c], 'ipod/Apps/%s%s.app' % (folder, n[:1].upper() + n[1:]))
