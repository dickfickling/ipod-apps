#!/usr/bin/env python3
"""tools/mkdisk_hfs.py FIRMWARE OUT [FOLDER]: a Mac-formatted disk image, like mkdisk.py's Windows one.

FOLDER (default ipod/) goes to the top of the iPod's disk. Test file code on both kinds: they
behave differently. The hfsplus tool garbles accents in names. Linux only. Needs:
    apt install hfsprogs                       for mkfs.hfsplus
    https://github.com/mozilla/libdmg-hfsplus  built with cmake; point $HFSPLUS at hfs/hfsplus
"""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'firmware'))
import blankdisk as B
if len(sys.argv) < 3: sys.exit(__doc__)
firmware, out, folder = (sys.argv[1:] + [os.path.join(ROOT, 'ipod')])[:3]
tool = os.environ.get('HFSPLUS', 'hfsplus')
SECTORS = B.DATA_START + 200 * 2048                       # a 200 MB data partition
with tempfile.TemporaryDirectory() as t:
    vol = os.path.join(t, 'vol')
    with open(vol, 'wb') as f: f.truncate((SECTORS - B.DATA_START) * B.S)
    quiet = dict(check=True, stdout=subprocess.DEVNULL)
    subprocess.run(['mkfs.hfsplus', '-v', 'iPod', vol], **quiet)
    # the OS expects these to be there
    for d in 'iPod_Control', 'iPod_Control/iTunes', 'iPod_Control/Device', 'iPod_Control/Music', 'Notes', 'Contacts', 'Calendars':
        subprocess.run([tool, vol, 'mkdir', d], **quiet)
    subprocess.run([tool, vol, 'addall', folder, '/'], **quiet)
    head = bytearray(B.layout(SECTORS)[:B.DATA_START * B.S])
    fw = open(firmware, 'rb').read(); head[B.FW_START * B.S:B.FW_START * B.S + len(fw)] = fw
    with open(out, 'wb') as f:
        f.write(head)
        with open(vol, 'rb') as v:
            while c := v.read(1 << 24): f.write(c)
print(out)
