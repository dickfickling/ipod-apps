#!/usr/bin/env python3
"""Add an Apps menu, in place of Notes, to iPod 3G software 2.3 or monochrome iPod 4G software 3.1.1.

    python3 patch.py iPod_2.2.3.ipsw          -> Firmware-2.2.3-apps.bin
    python3 patch.py iPod_4.3.1.1.ipsw        -> Firmware-4.3.1.1-apps.bin

Works only on those exact releases and never modifies the input file.
"""
import hashlib, io, json, os, struct, sys, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
# by the SHA-256 of the OS: which iPod, and the changes
MODELS = {
    'b44e91c02ecb604e57bf1d57edbb8ed9e4508db21fbebe2ff49b0f6abe465c97': ('3G', 'loader_patch.json'),
    'e6068744c2922845029591b54834b5447425701441daee1a7f11cfc5ba4bbd2a': ('4G', 'loader_patch4g.json'),
}
DIR = 0x4200                       # firmware directory; 40-byte entries

def patch_os(osimg):
    osimg = bytearray(osimg)
    model = MODELS.get(hashlib.sha256(osimg).hexdigest())
    if not model:
        sys.exit('This is not an unmodified copy of software 2.3 for the 3G or 3.1.1 for the 4G; refusing to patch it.')
    for addr, data in json.load(open(os.path.join(HERE, model[1]))):
        data = bytes.fromhex(data)
        osimg[addr:addr + len(data)] = data
    return bytes(osimg)

def model_of(fw):
    """'3G' or '4G', of untouched firmware; 0 if it's neither"""
    off, size = os_at(fw)
    return MODELS.get(hashlib.sha256(fw[off:off + size]).hexdigest(), (0,))[0]

def checksum(osimg):
    return sum(osimg) & 0xffffffff

def stock(path):
    """The firmware in an .ipsw, or in the Firmware file from inside one"""
    raw = open(path, 'rb').read()
    if raw[:2] == b'PK':
        z = zipfile.ZipFile(io.BytesIO(raw))
        raw = z.read(next(n for n in z.namelist() if n.startswith('Firmware')))
    if raw[DIR:DIR + 8] != b'!ATAsoso':
        sys.exit('Not an iPod firmware image that this knows.')
    return raw

def os_at(fw):
    """Where the OS is, and its size. Newer firmware counts from a sector later."""
    off, size = struct.unpack_from('<II', fw, DIR + 12)
    for at in off, off + 512:
        if checksum(fw[at:at + size]) == struct.unpack_from('<I', fw, DIR + 28)[0]:
            return at, size
    sys.exit("The firmware file doesn't match its own checksum.")

def patch(fw):
    fw = bytearray(fw)
    off, size = os_at(fw)
    fw[off:off + size] = new = patch_os(fw[off:off + size])
    assert len(new) == size
    struct.pack_into('<I', fw, DIR + 28, checksum(new))
    return bytes(fw)

if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    fw = stock(sys.argv[1])
    out = 'Firmware-%s-apps.bin' % ('4.3.1.1' if model_of(fw) == '4G' else '2.2.3')
    open(out, 'wb').write(patch(fw))
    print('Wrote', out)
