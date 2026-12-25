"""The bytes partition.sh writes to a blank card. Only ever creates ordinary files.

    blankdisk.py SECTORS OUT       SECTORS: size of the whole disk, in 512-byte blocks

Writes OUT.start (the partition map, a zeroed firmware partition and the zeroed first
megabyte of the data partition) and OUT.end (zeros for the last 34 sectors, where a GPT
disk keeps a second copy of its partition table). Prints where things go as name=value
lines for the shell.

The fields are what Apple's pdisk writes (partition_map.c, dpme.h in
github.com/apple-oss-distributions/pdisk). Everything not set here is zero.
"""
import os, stat, struct, sys
S = 512
MAP = 62                           # map partition: blocks 1 to 62
FW_START = 1 + MAP
FW_SECTORS = 81920                 # 40 MB
DATA_START = FW_START + FW_SECTORS
CLEAR = 2048                       # start of the data partition: no old filesystem left there
END = 34
PLAIN = 0x33                       # valid, allocated, readable, writable
HFS = 0x4000037f                   # pdisk's APPLE_HFS_FLAGS_VALUE

def entry(count, start, length, name, kind, flags):
    e = struct.pack('>2sHIII32s32sIII', b'PM', 0, count, start, length, name, kind,
                    0, length, flags)
    return e.ljust(S, b'\0')

def layout(sectors):
    """The start of the disk, up to and including the cleared part of the data partition"""
    parts = [(1, MAP, b'Apple', b'Apple_partition_map', PLAIN),
             (FW_START, FW_SECTORS, b'Firmware', b'Apple_MDFW', PLAIN),
             (DATA_START, sectors - DATA_START, b'iPod', b'Apple_HFS', HFS)]
    d = bytearray((DATA_START + CLEAR) * S)
    struct.pack_into('>2sHI', d, 0, b'ER', S, sectors)      # driver descriptor, no drivers
    for i, p in enumerate(parts, 1):
        d[i * S:(i + 1) * S] = entry(len(parts), *p)
    return bytes(d)

def create(path, data):
    try:
        if not stat.S_ISREG(os.lstat(path).st_mode):
            sys.exit(path + ' is not an ordinary file.')
    except FileNotFoundError:
        pass
    with open(path, 'wb') as f:
        f.write(data)

def main(sectors, out):
    sectors = int(sectors)
    if not DATA_START + CLEAR + END < sectors < 1 << 32:
        sys.exit("A disk of that size can't be laid out.")
    create(out + '.start', layout(sectors))
    create(out + '.end', bytes(END * S))
    for name, value in (('start_count', DATA_START + CLEAR), ('end_seek', sectors - END),
                        ('end_count', END), ('fw_sectors', FW_SECTORS),
                        ('data_sectors', sectors - DATA_START)):
        print('%s=%d' % (name, value))

if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
