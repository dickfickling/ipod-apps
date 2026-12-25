"""games.elf -> games_patch.json: [offset in OS, bytes] pairs. Contains none of Apple's code."""
import json,struct
from elftools.elf.elffile import ELFFile
e=ELFFile(open('games.elf','rb')); sym={s.name:s['st_value'] for s in e.get_section_by_name('.symtab').iter_symbols()}
P=[]; und=[s.name for s in e.get_section_by_name('.symtab').iter_symbols() if s['st_shndx']=='SHN_UNDEF' and s.name]
assert not und,und
for s in e.iter_sections():
    if s['sh_flags']&2 and s['sh_size']:
        P.append([s['sh_addr'],s.data().hex()]); print('%-4s %#x %d bytes'%(s.name,s['sh_addr'],s['sh_size']))
# hook the three entry points
for a,f in ((0x62410,'simon_draw'),(0x8b26c,'simon_event'),(0xce30c,'simon_reset'),
            (0x61a70,'snake_draw'),(0x8af40,'snake_event'),(0x49838,'snake_reset')):
    P.append([a,struct.pack('<I',0xea000000|((sym[f]-a-8)>>2)&0xffffff).hex()])
P.append([0xbe8b8,struct.pack('<I',0xeb000000|((sym['simon_classify']-0xbe8b8-8)>>2)&0xffffff).hex()])   # was bl key_class
P.append([0x19188c,b'Simon\0\0\0\0'.hex()])   # menu title, was "Parachute"
P.append([0x494dc,struct.pack('<I',0xe1a0f00e).hex()])   # Brick's layout routine: return at once
P.append([0x1918a4,b'Snake'.hex()])                       # was "Brick"
json.dump(P,open('games_patch.json','w'))
