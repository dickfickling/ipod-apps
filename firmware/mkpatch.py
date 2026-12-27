"""loader.elf -> loader_patch.json: [offset in OS, bytes] pairs. Contains none of Apple's code."""
import json, struct, sys
from elftools.elf.elffile import ELFFile
e = ELFFile(open(sys.argv[1], 'rb'))
# main menu, Extras, and the main menu's settings
MENU_NAMES = (0x18fe70, 0x1918b4, 0x19172a,    # English
              0x15c424, 0x15dcdc, 0x15db5e)    # Spanish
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
branch(0xd2db4, 'show_picture_too', 0xea) # was: push {r4-r10, lr}; sending a part of the picture to the screen
branch(0xc4a68, 'songs_load', 0xea)    # was: push {r4-r11, lr}; loading the songs
branch(0xc4e68, 'song_text', 0xeb)     # was: cmp r0, #12; what kind of text of a song comes next
branch(0xc5140, 'song_read', 0xeb)     # was: ldr r1, [sp, #0x4bc]; that song is done
branch(0xc4918, 'stored_order', 0xeb)  # was: bl 0x57534; which order the songs are in, stored by the syncing app
branch(0xf1464, 'artist_shown', 0xeb)  # was: ldr r1, [r4, #0x28]; the artist for Now Playing
branch(0xb9354, 'song_loads', 0xeb)    # was: ldr r0, [sp, #0x230]; flags for the song in r6
branch(0xb9550, 'song_starts', 0xeb)   # was: str r0, [r4, #0x164]; where it starts, in ms
branch(0xb903c, 'song_left', 0xeb)     # was: str r0, [r6, #0x60]; where it was left
branch(0xf4d6c, 'counts_saved', 0xea)  # was: push {r4-r11, lr}; writing the play counts
for at in 0xd6f40, 0xd7194: P.append([at, struct.pack('<I', 0xe1a0f00e).hex()])   # return
# Apple's headphone detection was written for the 2G and turns itself off on other models.
# It names its pin as port and bit: 0x20 is B0, where the 2G has the switch; the 3G's is C0.
word = lambda at, op: P.append([at, struct.pack('<I', op).hex()])
word(0x1193d4, 0xe3a00030)               # mov r0, #0x30; was: moveq r0, #0x20
word(0x13b91c, 0xe3a00000)               # keep telling the remote control task there are none
branch(0x8ddd4, 'headphones_out', 0xeb)  # was: bl tell_everyone
for at in MENU_NAMES: P.append([at, b'Apps\0'.hex()])   # was "Notes" or "Notas"
word(0x81a68, 0xe3a00003)                # About says 3.0; was: mov r0, #2
word(0x81a78, 0xe3a01000)                # was: mov r1, #0x30
json.dump(P, open(sys.argv[2], 'w'))
print('loader: %d bytes' % sum(len(d) // 2 for _, d in P))
