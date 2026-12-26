#!/usr/bin/env python3
"""Make a small music library to test with:   tools/mkmusic.py OUT_FOLDER SONG.mp3 [MINUTES [COUNT]]

COUNT entries, all of the same file, each said to be MINUTES long. Put it on the emulator's disk with emu.py's
--add OUT_FOLDER/iTunesDB:/iPod_Control/iTunes/iTunesDB --add SONG.mp3:/iPod_Control/Music/F00/A.mp3"""
import os, struct, sys
def chunk(tag, size, body, count=None, fields=()):
    """fields are (offset, format, value); count replaces the total length in lists"""
    h = bytearray(size); h[:4] = tag
    struct.pack_into('<II', h, 4, size, size + len(body) if count is None else count)
    for at, f, v in fields: struct.pack_into('<' + f, h, at, v)
    return bytes(h) + body
def text(kind, s):
    s = s.encode('utf-16le')
    return chunk(b'mhod', 24, struct.pack('<4I', 1, len(s), 1, 0) + s, fields=[(12, 'I', kind)])
def library(size, ms, count):
    songs = items = b''
    for i in range(count):
        t = [text(1, 'Song %d' % (i + 1)), text(2, ':iPod_Control:Music:F00:A.mp3'), text(3, 'Album'), text(4, 'Artist')]
        songs += chunk(b'mhit', 0x9c, b''.join(t), fields=[(12, 'I', len(t)), (16, 'I', 100 + i), (20, 'I', 1), (28, 'B', 1), (29, 'B', 1),
            (36, 'I', size), (40, 'I', ms), (44, 'I', i + 1), (48, 'I', count), (56, 'I', 128), (60, 'I', 44100 << 16)])
        items += chunk(b'mhip', 0x4c, b'', fields=[(16, 'I', i + 1), (24, 'I', 100 + i)])
    main = chunk(b'mhyp', 0x6c, text(1, 'iPod') + items, fields=[(12, 'I', 1), (16, 'I', count), (20, 'I', 1)])
    sets = [chunk(b'mhsd', 0x60, chunk(b'mhlt', 0x5c, songs, count), fields=[(12, 'I', 1)]),
            chunk(b'mhsd', 0x60, chunk(b'mhlp', 0x5c, main, 1), fields=[(12, 'I', 2)])]
    return chunk(b'mhbd', 0x68, b''.join(sets), fields=[(12, 'I', 1), (16, 'I', 9), (20, 'I', 2)])
if __name__ == '__main__':
    if len(sys.argv) < 3: sys.exit(__doc__)
    out, song = sys.argv[1:3]; minutes = float((sys.argv + ['25'])[3]) if len(sys.argv) > 3 else 25
    os.makedirs(out, exist_ok=True)
    open(os.path.join(out, 'iTunesDB'), 'wb').write(library(os.path.getsize(song), int(minutes * 60000), int(sys.argv[4]) if len(sys.argv) > 4 else 3))
