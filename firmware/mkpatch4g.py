"""loader4g.elf -> loader_patch4g.json, for the 4G's 3.1.1, and the same for the minis' 1.4.1:

    mkpatch4g.py 4g|mini1|mini2 loader.elf loader_patch.json

The same changes as mkpatch.py, but for the headphones, which these iPods get right by themselves. Where those to the music
player go is in system/ipod4g.h and its likes."""
import json, os, re, struct, sys
from elftools.elf.elffile import ELFFile
AT = {   # draw a frame, handle a message, text for the title bar; then calls: <new game>, while creating the screen;
         # <do what a menu item says>; key_class. Then two addresses in what was the Notes screen, which now return at once
    '4g':    (0x58bc8, 0x7fbb4, 0x72d80, 0xe9918, 0x91418, 0xaf694, 0xc6e94, 0xc6ffc),
    'mini1': (0x565b8, 0x7b9b4, 0x6f664, 0xe1b30, 0x8c344, 0xa9334, 0xbff8c, 0xc00f4),
    'mini2': (0x56904, 0x7bce8, 0x6f998, 0xe1c90, 0x8c678, 0xa9668, 0xc028c, 0xc03f4),
}[sys.argv[1]]
# main menu, Extras, and the main menu's settings: English, then Spanish
MENU_NAMES = {
    '4g':    (0x1b36a0, 0x1b5154, 0x1b4fa6, 0x17e3ec, 0x17fd24, 0x17fb82),
    'mini1': (0x19f9b4, 0x1a11e8, 0x1a103a, 0x1715e8, 0x172c30, 0x172a8e),
    'mini2': (0x19f66c, 0x1a0ea0, 0x1a0cf2, 0x1712a0, 0x1728e8, 0x172746),
}[sys.argv[1]]
e = ELFFile(open(sys.argv[2], 'rb'))
sym = {s.name: s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
P = [[s['sh_addr'], s.data().hex()] for s in e.iter_sections() if s['sh_flags'] & 2 and s['sh_size']]
def branch(at, to, op): P.append([at, struct.pack('<I', op << 24 | ((sym[to] - at - 8) >> 2) & 0xffffff).hex()])
for at, to in zip(AT, ('apps_draw', 'apps_event', 'apps_title')): branch(at, to, 0xea)
for at, to in zip(AT[3:], ('apps_create', 'apps_command', 'apps_key')): branch(at, to, 0xeb)
H = dict(re.findall(r'#define (\w+)\s+(0x\w+)', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../system/ipod%s.h' % sys.argv[1])).read()))
for name, to, op in (('SONGS_LOAD', 'songs_load', 0xea), ('SONG_TEXT', 'song_text', 0xeb), ('SONG_READ', 'song_read', 0xeb),
                     ('STORED_ORDER', 'stored_order', 0xeb), ('ARTIST_SHOWN', 'artist_shown', 0xeb), ('SONG_LOADS', 'song_loads', 0xeb),
                     ('SONG_STARTS', 'song_starts', 0xeb), ('SONG_LEFT', 'song_left', 0xea), ('COUNTS_SAVED', 'counts_saved', 0xea),
                     ('SHOW_PICTURE', 'show_picture_too', 0xea)):
    if to in sym: branch(int(H['AT_' + name], 16), to, op)
for at in AT[6:]: P.append([at, struct.pack('<I', 0xe1a0f00e).hex()])   # return
for at in MENU_NAMES: P.append([at, b'Apps\0'.hex()])   # was "Notes" or "Notas"
json.dump(P, open(sys.argv[3], 'w'))
print('loader for the %s: %d bytes' % (sys.argv[1], sum(len(d) // 2 for _, d in P)))
