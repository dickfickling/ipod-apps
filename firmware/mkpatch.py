"""loader.elf -> loader_patch.json: [offset in OS, bytes] pairs. Contains none of Apple's code."""
import json, struct, sys
from elftools.elf.elffile import ELFFile
e = ELFFile(open(sys.argv[1], 'rb'))
MENU_NAMES = 0x18fe70, 0x1918b4, 0x19172a    # main menu, Extras, and the main menu's settings
sym = {s.name: s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
P = [[s['sh_addr'], s.data().hex()] for s in e.iter_sections() if s['sh_flags'] & 2 and s['sh_size']]
def branch(at, to, op): P.append([at, struct.pack('<I', op << 24 | ((sym[to] - at - 8) >> 2) & 0xffffff).hex()])
branch(0x61a70, 'apps_draw', 0xea)     # draw a frame
branch(0x8af40, 'apps_event', 0xea)    # handle a message
branch(0x7d560, 'apps_title', 0xea)    # text for the title bar
branch(0xf937c, 'apps_create', 0xeb)   # was: bl <new game>, while creating the screen
branch(0x9d8b0, 'apps_command', 0xeb)  # was: bl <do what a menu item says>
branch(0x9d868, 'apps_command', 0xeb)  # the same
branch(0xbe8b8, 'apps_key', 0xeb)      # was: bl key_class
for at in 0xd6f40, 0xd7194: P.append([at, struct.pack('<I', 0xe1a0f00e).hex()])   # return
for at in MENU_NAMES: P.append([at, b'Apps\0'.hex()])   # was "Notes"
json.dump(P, open(sys.argv[2], 'w'))
print('loader: %d bytes' % sum(len(d) // 2 for _, d in P))
