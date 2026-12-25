#!/usr/bin/env python3
"""Add an Apps menu, in place of Notes, to iPod 3G software 2.3.

    python3 patch.py iPod_2.2.3.ipsw          -> Firmware-2.2.3-apps.bin

Works only on that exact release and never modifies the input file.
"""
import hashlib, io, json, os, struct, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
OS_SHA256 = 'b44e91c02ecb604e57bf1d57edbb8ed9e4508db21fbebe2ff49b0f6abe465c97'
DIR = 0x4200                       # firmware directory; 40-byte entries

def patch_os(osimg):
    osimg = bytearray(osimg)
    if hashlib.sha256(osimg).hexdigest() != OS_SHA256:
        sys.exit('This is not an unmodified copy of software 2.3; refusing to patch it.')
    for addr, data in json.load(open(os.path.join(HERE, 'loader_patch.json'))):
        data = bytes.fromhex(data)
        osimg[addr:addr + len(data)] = data
    return bytes(osimg)

def checksum(osimg):
    return sum(osimg) & 0xffffffff

def stock(path):
    """The firmware in an .ipsw, or in the Firmware file from inside one"""
    raw = open(path, 'rb').read()
    if raw[:2] == b'PK':
        z = zipfile.ZipFile(io.BytesIO(raw))
        raw = z.read(next(n for n in z.namelist() if n.startswith('Firmware')))
    if raw[DIR:DIR + 8] != b'!ATAsoso':
        sys.exit('Not an iPod 3G firmware image.')
    return raw

def patch(fw):
    fw = bytearray(fw)
    off, size = struct.unpack_from('<II', fw, DIR + 12)
    fw[off:off + size] = new = patch_os(fw[off:off + size])
    assert len(new) == size
    struct.pack_into('<I', fw, DIR + 28, checksum(new))
    return bytes(fw)

if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    out = 'Firmware-2.2.3-apps.bin'
    open(out, 'wb').write(patch(stock(sys.argv[1])))
    print('Wrote', out)
