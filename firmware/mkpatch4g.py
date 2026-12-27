"""loader4g.elf -> loader_patch4g.json, for the 4G's 3.1.1. The same changes as mkpatch.py, less those to the music player."""
import json, struct, sys
from elftools.elf.elffile import ELFFile
e = ELFFile(open(sys.argv[1], 'rb'))
# main menu, Extras, and the main menu's settings
MENU_NAMES = (0x1b36a0, 0x1b5154, 0x1b4fa6,    # English
              0x17e3ec, 0x17fd24, 0x17fb82)    # Spanish
sym = {s.name: s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
P = [[s['sh_addr'], s.data().hex()] for s in e.iter_sections() if s['sh_flags'] & 2 and s['sh_size']]
def branch(at, to, op): P.append([at, struct.pack('<I', op << 24 | ((sym[to] - at - 8) >> 2) & 0xffffff).hex()])
branch(0x58bc8, 'apps_draw', 0xea)     # draw a frame
branch(0x7fbb4, 'apps_event', 0xea)    # handle a message
branch(0x72d80, 'apps_title', 0xea)    # text for the title bar
branch(0xe9918, 'apps_create', 0xeb)   # was: bl <new game>, while creating the screen
branch(0x91418, 'apps_command', 0xeb)  # was: bl <do what a menu item says>
branch(0xaf694, 'apps_key', 0xeb)      # was: bl key_class
for at in 0xc6e94, 0xc6ffc: P.append([at, struct.pack('<I', 0xe1a0f00e).hex()])   # return
for at in MENU_NAMES: P.append([at, b'Apps\0'.hex()])   # was "Notes" or "Notas"
json.dump(P, open(sys.argv[2], 'w'))
print('loader for the 4G: %d bytes' % sum(len(d) // 2 for _, d in P))
