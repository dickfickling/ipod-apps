#!/usr/bin/env python3
"""Compile the apps for the page: apps/*.c and Doom to site/apps/*.wasm.   Needs: pip install ziglang"""
import glob, importlib.machinery, os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
FLAGS = ('-target wasm32-freestanding -O2 -ffreestanding -fno-builtin -fno-sanitize=all -std=gnu11 -w -nostdlib -Wl,--no-entry '
         '-Wl,--export-table -Wl,--export=__stack_pointer -Wl,-z,stack-size=262144 -Wl,--gc-sections -Wl,--strip-all').split()
def build(out, sources, extra=()):
    r = subprocess.run([sys.executable, '-m', 'ziglang', 'cc', *FLAGS, *extra, '-I', ROOT + '/sdk', *sources, HERE + '/host.c', ROOT + '/sdk/runtime.c',
                        '-o', os.path.join(HERE, 'apps', out + '.wasm')])
    if r.returncode: sys.exit(1)
    print(out, os.path.getsize(os.path.join(HERE, 'apps', out + '.wasm')))
NAMES = {'notes': 'Notes', 'pinball': 'Pinball', 'simon': 'Simon', 'snake': 'Snake', 'spin': 'Spin', 'sudoku': 'Sudoku'}
if __name__ == '__main__':
    os.makedirs(HERE + '/apps', exist_ok=True)
    build('menu', [HERE + '/menu.c'])
    for s in sorted(glob.glob(ROOT + '/apps/*.c')):
        n = os.path.basename(s)[:-2]
        build(NAMES.get(n, n), [s])
    doom = importlib.machinery.SourceFileLoader('doom', ROOT + '/doom/build.py').load_module()
    doom.get()
    build('Doom', doom.SOURCES, doom.FLAGS)
