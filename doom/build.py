#!/usr/bin/env python3
"""Build Doom for the iPod:   python3 doom/build.py     -> ipod/Apps/Games/Doom.app

The first time, this gets Doom's source (github.com/ozkl/doomgeneric, GPL version 2) at the version
this was made for, and applies ipod.patch to it. To change the source, edit it in doom/source, then
  git -C doom/source diff > doom/ipod.patch
"""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'sdk'))
import build
SOURCE, COMMIT = os.path.join(HERE, 'source'), 'e257a09527062bfb986b6e5e0780839b6cbd5b71'
FILES = '''am_map doomdef doomstat dstrings d_event d_items d_loop d_main d_mode d_net f_finale f_wipe g_game
hu_lib hu_stuff info m_argv m_bbox m_cheat m_controls m_fixed m_menu m_misc m_random p_ceilng p_doors p_enemy
p_floor p_inter p_lights p_map p_maputl p_mobj p_plats p_pspr p_saveg p_setup p_sight p_spec p_switch p_telept
p_tick p_user r_bsp r_data r_draw r_main r_plane r_segs r_sky r_things sounds st_lib st_stuff s_sound tables
v_video wi_stuff w_main w_wad z_zone'''.split()
SOURCES = [os.path.join(HERE, 'ipod.c'), os.path.join(HERE, 'libc.c')] + [os.path.join(SOURCE, 'doomgeneric', f + '.c') for f in FILES]
FLAGS = ['-w', '-std=gnu11', '-D__arm_ipod__', '-I', os.path.join(HERE, 'include'), '-I', os.path.join(SOURCE, 'doomgeneric')]
def get():
    if os.path.exists(SOURCE): return
    run = lambda *a: subprocess.run(['git', *a], check=True)
    run('clone', '-q', 'https://github.com/ozkl/doomgeneric', SOURCE)
    run('-C', SOURCE, 'checkout', '-q', COMMIT)
    run('-C', SOURCE, 'apply', os.path.join(HERE, 'ipod.patch'))
if __name__ == '__main__':
    get()
    build.build(SOURCES, os.path.join(ROOT, 'ipod/Apps/Games/Doom.app') if len(sys.argv) < 2 or sys.argv[1][0] == '-' else sys.argv[1],
                '--symbols' in sys.argv, big=True, flags=['-O2'] + FLAGS)
