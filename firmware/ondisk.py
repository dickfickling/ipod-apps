"""The part of flash.sh that looks at bytes. Only ever reads and writes ordinary files.

    ondisk.py find START               is this the start of an iPod's disk?
    ondisk.py plan START IPSW OUT      what to change to install the Apps firmware
    ondisk.py stock START IPSW OUT     what to change to have Apple's own firmware, without Apps
    ondisk.py undo START BACKUP OUT    what to change to go back to a backup

START and BACKUP are copies of the start of the disk. plan, stock and undo write OUT.want (how the
start of the disk should end up) and OUT.piece (the stretch that differs), and print where
the piece goes. Results are printed as name=value lines for the shell.
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import patch
S = 512
NAMES = {'3G': 'a 3G', '4G': 'a 4G', 'mini1': 'a first iPod mini', 'mini2': 'a second iPod mini'}

def firmware_partition(d):
    """First sector and length of the partition the OS is in, and how the disk is formatted"""
    if d[:2] == b'ER':                                   # Apple partition map
        for i in range(1, min(struct.unpack_from('>I', d, S + 4)[0], 62) + 1):
            e = d[i * S:(i + 1) * S]
            if e[:2] == b'PM' and e[48:80].rstrip(b'\0') == b'Apple_MDFW':
                return struct.unpack_from('>II', e, 8) + ('Mac',)
    elif d[510:512] == b'\x55\xaa':
        kind, (start, length) = d[446 + 4], struct.unpack_from('<II', d, 446 + 8)
        if kind == 0 and start and length and d[462 + 4] in (0x0b, 0x0c):
            return start, length, 'Windows'
    sys.exit("not an iPod's disk")

def partition(d):
    start, length, _ = firmware_partition(d)
    p = d[start * S:(start + length) * S]
    if len(p) != length * S:
        sys.exit('The copy of the disk is too short.')
    return start, p

def install(p, fw, plain=False):
    """The partition as it should be, and how it was done"""
    at, size = patch.os_at(fw)
    stock = fw[at:at + size]
    new = patch.patch_os(stock)                          # also checks that it's a file we know
    if plain:
        new = stock
    if p[:S].strip(b'\0') and p[:8] != fw[:8]:
        sys.exit("The firmware partition holds something that isn't Apple's firmware.")
    if p[:8] == fw[:8]:
        # the format, and a byte that differs from model to model
        if p[0x10a:0x10c] != fw[0x10a:0x10c] or p[patch.DIR:patch.DIR + 8] != b'!ATAsoso' or \
                p[patch.DIR + 33] != fw[patch.DIR + 33]:
            sys.exit('This is an iPod, but that firmware file is for another model: %s.' % NAMES.get(patch.model_of(fw), 'a different one'))
        there, there_size, _, _, total = struct.unpack_from('<5I', p, patch.DIR + 12)
        # some iPods count from the partition's second sector
        for shift in (0, S) if there_size == size else ():
            i = there + shift
            now = p[i:i + size]
            # the same software, possibly with an earlier version of these changes
            if len(now) == size and sum(a != b for a, b in zip(now, stock)) < size // 100:
                if patch.checksum(now) != total:
                    sys.exit("The OS on the iPod doesn't match its own checksum. Not touching it.")
                q = bytearray(p)
                q[i:i + size] = new
                struct.pack_into('<I', q, patch.DIR + 28, patch.checksum(new))
                return bytes(q), 'original' if now == stock else 'changed'
    if len(p) < len(fw):
        sys.exit('The firmware partition is too small.')
    return (fw if plain else patch.patch(fw)) + p[len(fw):], 'other' if p[:S].strip(b'\0') else 'blank'

def write_plan(d, start, old, new, out):
    want = d[:start * S] + new
    a = [i for i in range(0, len(old), S) if old[i:i + S] != new[i:i + S]]
    first, last = (a[0] // S, a[-1] // S + 1) if a else (0, 0)
    open(out + '.want', 'wb').write(want)
    open(out + '.piece', 'wb').write(new[first * S:last * S])
    print('seek=%d\ncount=%d' % (start + first, last - first))

def main(what, image, *rest):
    d = open(image, 'rb').read()
    if what == 'find':
        start, length, kind = firmware_partition(d)
        print('format=%s\nsectors=%d' % (kind, start + length))
        return
    start, p = partition(d)
    d = d[:start * S + len(p)]
    if what in ('plan', 'stock'):
        fw = patch.stock(rest[0])
        new, how = install(p, fw, what == 'stock')
        print('how=%s\nmodel=%s' % (how, patch.model_of(fw)))
    else:
        b = open(rest[0], 'rb').read()
        there, new = partition(b)
        if (there, len(new)) != (start, len(p)):
            sys.exit("That backup is from a disk that's divided up differently.")
    write_plan(d, start, p, new, rest[1])

if __name__ == '__main__':
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
