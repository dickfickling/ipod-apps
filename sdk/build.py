#!/usr/bin/env python3
"""Turn C files into an iPod app.

    python3 sdk/build.py mygame.c                 -> Mygame.app
    python3 sdk/build.py -o "Space War.app" a.c b.c

The file's name is what the iPod shows in its menu.
Needs: pip install ziglang pyelftools
"""
import argparse, os, re, struct, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
ZIG = [sys.executable, '-m', 'ziglang']
FLAGS = ('-target arm-freestanding-eabi -mcpu=arm7tdmi -Os -marm -ffreestanding -fno-builtin '
         '-fomit-frame-pointer -fno-sanitize=all -fno-unwind-tables -ffunction-sections '
         '-fdata-sections -std=c11 -Wall').split()
MAGIC, ROOM = 0x31505041, 0x13040 - 32
SINCE = {'take_buttons': 2, 'memory': 3, 'screen': 3, 'held': 3, 'full_screen': 4, 'sound': 5, 'arrow': 6, 'click': 6}     # calls that older systems don't have
LOAD = 0x34cfe0     # where the current system happens to put an app; only used by --symbols

def compile_c(src, obj, extra=()):
    r = subprocess.run(ZIG + ['cc', *FLAGS, '-I', HERE, *extra, '-c', src, '-o', obj])
    if r.returncode: sys.exit(1)

def link(objs, script, out, extra=()):
    r = subprocess.run(ZIG + ['ld.lld', '-T', script, *extra, *objs, '-o', out])
    if r.returncode: sys.exit(1)

def checksum(data):
    s = 1
    for b in data: s = ((s << 5 | s >> 27) + b) & 0xffffffff
    return s

def build(sources, out, symbols=False, big=False, flags=()):
    from elftools.elf.elffile import ELFFile
    with tempfile.TemporaryDirectory() as t:
        objs = []
        for i, s in enumerate([*sources, os.path.join(HERE, 'runtime.c')]):
            objs.append(os.path.join(t, '%d.o' % i)); compile_c(s, objs[-1], flags)
        elf = os.path.join(t, 'app.elf')
        link(objs, os.path.join(HERE, 'app.ld'), elf, ['--gc-sections', '--emit-relocs', '-e', 'app_main', '-u', 'app_memory'])
        e = ELFFile(open(elf, 'rb'))
        table = e.get_section_by_name('.symtab')
        main = table.get_symbol_by_name('app_main')
        if not main: sys.exit('No APP(...) line found.')
        program = e.get_section_by_name('.image').data()
        bss = e.get_section_by_name('.bss')
        relocs = []
        for s in e.iter_sections():
            if s.name != '.rel.image': continue
            for r in s.iter_relocations():
                kind, sym = r['r_info_type'], table.get_symbol(r['r_info_sym'])
                if kind == 2:                          # a plain address
                    if sym['st_shndx'] not in ('SHN_ABS', 'SHN_UNDEF'): relocs.append(r['r_offset'])
                elif kind not in (1, 3, 27, 28, 29, 40, 42):   # relative ones need nothing
                    sys.exit('Unexpected relocation type %d' % kind)
    zeroed = bss['sh_size'] if bss else 0
    total = max(len(program) + zeroed, len(program) + 4 * len(relocs))
    # a program too big for the usual place goes into the memory borrowed from the song cache
    ask = table.get_symbol_by_name('app_memory')
    memory = struct.unpack_from('<I', program, ask[0]['st_value'])[0] if ask else 0
    if total > ROOM and not big: sys.exit('Too big: %d bytes, and there is room for %d. --big uses the song cache.' % (total, ROOM))
    text = ''.join(open(s, encoding='latin1').read() for s in sources)
    api = max([3 if memory or total > ROOM else 1] + [v for f, v in SINCE.items() if re.search(r'ipod\s*->\s*%s\b' % f, text)])
    body = program + struct.pack('<%dI' % len(relocs), *sorted(set(relocs)))
    head = struct.pack('<8I', MAGIC, api, len(program), zeroed, len(relocs), main[0]['st_value'], checksum(body), memory)
    with open(out, 'wb') as f: f.write(head + body)
    if symbols:
        for x in table.iter_symbols():
            if x['st_info']['type'] == 'STT_OBJECT': print('%s=%x' % (x.name, LOAD + x['st_value']))
    print('%s: %d bytes, plus %d of memory' % (out, len(head + body), zeroed))

if __name__ == '__main__':
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument('sources', nargs='+'); a.add_argument('-o', '--output')
    a.add_argument('--symbols', action='store_true', help='also list where variables end up, for debugging')
    a.add_argument('--big', action='store_true', help='allow more than 76 KB, using the song cache')
    a.add_argument('--mini', action='store_true', help="for an iPod mini's screen")
    a = a.parse_args()
    name = os.path.splitext(os.path.basename(a.sources[0]))[0]
    build(a.sources, a.output or name[:1].upper() + name[1:] + '.app', a.symbols, a.big, ['-DMINI'] if a.mini else [])
