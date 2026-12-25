#!/usr/bin/env python3
"""Replace Parachute with Simon and Brick with Snake in iPod 3G software 2.3.

    python3 patch.py iPod_2.2.3.ipsw          -> Firmware-2.2.3-games.bin

Works only on that exact release and never modifies the input file.
"""
import hashlib, io, json, os, struct, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
OS_SHA256 = 'b44e91c02ecb604e57bf1d57edbb8ed9e4508db21fbebe2ff49b0f6abe465c97'
DIR = 0x4200                       # firmware directory; 40-byte entries

def patch(fw):
    fw = bytearray(fw)
    if fw[DIR:DIR + 8] != b'!ATAsoso':
        sys.exit('Not an iPod 3G firmware image.')
    off, size = struct.unpack_from('<II', fw, DIR + 12)
    osimg = fw[off:off + size]
    if hashlib.sha256(osimg).hexdigest() != OS_SHA256:
        sys.exit('This is not an unmodified copy of software 2.3; refusing to patch it.')
    for addr, data in json.load(open(os.path.join(HERE, 'games_patch.json'))):
        data = bytes.fromhex(data)
        osimg[addr:addr + len(data)] = data
    assert len(osimg) == size
    fw[off:off + size] = osimg
    struct.pack_into('<I', fw, DIR + 28, sum(osimg) & 0xffffffff)
    return bytes(fw)

if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    raw = open(sys.argv[1], 'rb').read()
    if raw[:2] == b'PK':
        z = zipfile.ZipFile(io.BytesIO(raw))
        raw = z.read(next(n for n in z.namelist() if n.startswith('Firmware')))
    out = 'Firmware-2.2.3-games.bin'
    open(out, 'wb').write(patch(raw))
    print('Wrote', out)
