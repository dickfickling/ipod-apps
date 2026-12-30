#!/bin/bash
# Tests partition.sh against disk image files, with stand-ins for diskutil, sudo, newfs_hfs
# and sleep. Never touches a real disk. Needs Linux with mkfs.hfsplus and fsck.hfsplus.
#
#   tests/partition_test.sh iPod_2.2.3.ipsw
#
# Everything it creates, including the scripts' own temporary files, is in one mktemp folder.
set -u -o pipefail

[ $# -eq 1 ] || { echo "Usage: $0 ipsw" >&2; exit 2; }
IPSW=$(realpath -e -- "$1") || exit 2
SELF=$(realpath -e -- "$0") || exit 2
REPO=$(dirname -- "$(dirname -- "$SELF")")
[ -n "$REPO" ] && [ -f "$REPO/partition.sh" ] || { echo "Can't find partition.sh" >&2; exit 2; }
command -v mkfs.hfsplus >/dev/null && command -v fsck.hfsplus >/dev/null ||
    { echo "mkfs.hfsplus and fsck.hfsplus are needed" >&2; exit 2; }

T=$(mktemp -d "${TMPDIR:-/tmp}/partition-test.XXXXXXXX") || exit 2
[ -n "$T" ] && [ -d "$T" ] || { echo "No temporary folder" >&2; exit 2; }
T=$(realpath -e -- "$T") || exit 2
case $T in /*/partition-test.????????) ;; *) echo "Unexpected temporary folder: $T" >&2; exit 2 ;; esac

COPY="$T/my repo"            # a path with a space
BIN="$T/bin"
export FAKE="$T/fake disks"
export IPOD_RAW="$FAKE/r"
export TMPDIR="$T/tmp"       # partition.sh's and flash.sh's mktemp
export FAULT="" SLOW=0

# every path this script writes to or removes must be a non-empty one inside $T
guard() {
    local p
    for p in "$COPY" "$BIN" "$FAKE" "$IPOD_RAW" "$TMPDIR"; do
        case $p in
            *..*) echo "Refusing path $p" >&2; exit 2 ;;
            "$T"/?*) ;;
            *) echo "Refusing path '$p': not inside the temporary folder" >&2; exit 2 ;;
        esac
    done
}
remove_all() { [ -n "$T" ] && [ -d "$T" ] && rm -rf -- "${T:?}"; }
guard
trap remove_all EXIT

mkdir -p "$COPY/firmware" "$BIN" "$FAKE" "$TMPDIR" || exit 2
cp "$REPO/partition.sh" "$REPO/flash.sh" "$COPY/" || exit 2
for f in patch.py ondisk.py blankdisk.py loader_patch.json loader_patch4g.json loader_patchmini1.json loader_patchmini2.json; do
    cp "$REPO/firmware/$f" "$COPY/firmware/" || exit 2
done
cp -R "$REPO/ipod" "$REPO/mini" "$COPY/" || exit 2
PATCHED="$T/patched.bin"
PYTHONDONTWRITEBYTECODE=1
export PYTHONDONTWRITEBYTECODE
python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import patch
open(sys.argv[3], "wb").write(patch.patch(patch.stock(sys.argv[2])))' "$COPY/firmware" "$IPSW" "$PATCHED" || exit 2

cat >"$BIN/sudo" <<'SUDO_STUB'
#!/bin/bash
# stand-in: runs dd and newfs_hfs on image files only, with faults on request
set -u
[ "$1" = -v ] && exit 0
[ "$1" = newfs_hfs ] && exec "$@"
[ "$1" = dd ] || { echo "fake sudo: only dd and newfs_hfs" >&2; exit 99; }
: "${FAKE:?}"
in="" out="" seek=0
for a in "$@"; do
    case $a in
        if=*) in=${a#if=} ;;
        of=*) out=${a#of=} ;;
        seek=*) seek=${a#seek=} ;;
    esac
done
if [ -z "$out" ]; then
    case $in in "$FAKE"/*) ;; *) echo "fake sudo: refusing to read $in" >&2; exit 99 ;; esac
    [ "$FAULT" != eperm ] || { echo "dd: $in: Operation not permitted" >&2; exit 1; }
    exec "$@"
fi
case $out in "$FAKE"/*) ;; *) echo "fake sudo: refusing to write $out" >&2; exit 99 ;; esac
echo "write ${out##*/r} seek=$seek" >>"$FAKE/writes"
name=${out##*/r}
busy() { echo "dd: $out: Resource busy" >&2; exit 1; }
case $FAULT in
    busy) busy ;;
    busyonce) [ -e "$FAKE/was-busy" ] || { touch "$FAKE/was-busy"; busy; } ;;
    remount) # as macOS does: no writing while mounted, and a write mounts it again
        [ ! -e "$FAKE/mounted-$name" ] || busy
        "$@" || exit 1
        [ "$seek" = 0 ] || touch "$FAKE/mounted-$name"
        exit 0 ;;
esac
half=$(($(wc -c <"$in") / 1024))
part=start; [ "$seek" = 0 ] || part=end
case $FAULT in
    fail-$part) echo "dd: $out: Input/output error" >&2; exit 1 ;;
    half-$part) "$@" count="$half" 2>/dev/null; echo "dd: $out: Input/output error" >&2; exit 1 ;;
    short-$part) "$@" count=1 2>/dev/null; exit 0 ;;       # says it worked, but didn't
    corrupt-$part) "$@" || exit 1
        printf 'X' | dd of="$out" bs=1 seek=$((seek * 512 + 700)) conv=notrunc 2>/dev/null
        exit 0 ;;
    hang) if [ "$part" = start ]; then "$@" 2>/dev/null; touch "$FAKE/hanging"; exec /bin/sleep 60; fi ;;
esac
exec "$@"
SUDO_STUB

cat >"$BIN/sleep" <<'SLEEP_STUB'
#!/bin/bash
# stand-in: no waiting, but counts, so partitions can turn up late
set -u
echo . >>"${FAKE:?}/sleeps"
SLEEP_STUB

cat >"$BIN/diskutil" <<'DISKUTIL_STUB'
#!/usr/bin/env python3
# stand-in. The disks are the files $FAKE/rdiskN, described by $FAKE/conf.json. Partitions are
# read from the image, as macOS would after noticing a change.
import json, os, struct, sys
F, FAULT = os.environ['FAKE'], os.environ.get('FAULT', '')
conf = json.load(open(F + '/conf.json'))
RECONNECT = ('late', 'never', 'othercard', 'gone')

def save():
    json.dump(conf, open(F + '/conf.json', 'w'))

def log(line):
    open(F + '/log', 'a').write(line + '\n')

def stale():
    """Is macOS still showing what was there before?"""
    if FAULT == 'never':
        return True
    if FAULT == 'slow':            # catches up by itself after SLOW one-second waits
        waited = os.path.getsize(F + '/sleeps') // 2 if os.path.exists(F + '/sleeps') else 0
        return waited < int(os.environ['SLOW'])
    return FAULT in RECONNECT and not os.path.exists(F + '/reconnected')

def parts(d):
    """[(identifier, type, first sector, sectors)]"""
    if d in conf['synth']:
        return [(d + 's1', 'APFS Volume', 0, 1000)]
    view = conf['disks'][d].get('view')
    if view is not None and stale():
        return view
    with open(F + '/r' + d, 'rb') as f:
        b = f.read(64 * 512)
    out = []
    if b[:2] == b'ER' and b[512:514] == b'PM':
        for i in range(1, min(struct.unpack_from('>I', b, 516)[0], 62) + 1):
            e = b[i * 512:(i + 1) * 512]
            start, n = struct.unpack_from('>II', e, 8)
            out.append((d + 's%d' % i, e[48:80].rstrip(b'\0').decode(), start, n))
    elif b[510:512] == b'\x55\xaa':
        for i in range(4):
            kind = b[446 + 16 * i + 4]
            start, n = struct.unpack_from('<II', b, 446 + 16 * i + 8)
            if n:
                name = {0: 'Empty', 0x0b: 'DOS_FAT_32', 0xee: 'EFI'}.get(kind, 'Other')
                out.append((d + 's%d' % (i + 1), name, start, n))
    return out

def sectors(d):
    c = conf['disks'][d]
    return c['sectors'] if 'sectors' in c else os.path.getsize(F + '/r' + d) // 512

def volume(s):
    """Volume name of a slice, or None"""
    if s in conf['volumes']:
        return conf['volumes'][s]
    d = s[:s.rindex('s')]
    if d not in conf['disks']:
        return None
    for name, kind, start, n in parts(d):
        if name == s and kind == 'Apple_HFS':
            with open(F + '/r' + d, 'rb') as f:
                f.seek(start * 512 + 1024)
                if f.read(2) == b'H+' and os.path.exists(F + '/label'):
                    return open(F + '/label').read()

def size_line(n):
    return '%.1f GB (%d Bytes) (exactly %d 512-Byte-Units)' % (n * 512 / 1e9, n * 512, n)

def table(d):
    print('/dev/%s (%s):' % (d, (conf['disks'].get(d) or conf['synth'][d])['kind']))
    print('   #:                       TYPE NAME                    SIZE       IDENTIFIER')
    print('   0:      some_partition_scheme                        *1.1 GB     %s' % d)
    if d in conf['synth']:
        stores = conf['synth'][d]['stores']
        if stores:
            print('                                 Physical Store%s %s'
                  % ('s' if len(stores) > 1 else '', stores[0]))
        for s in stores[1:]:
            print('                                 %s' % s)
    for i, (s, kind, _, n) in enumerate(parts(d)):
        print('   %d: %26s %-20s %8.1f GB   %s' % (i + 1, kind, volume(s) or '', n * 512 / 1e9, s))

cmd = sys.argv[1]
arg = sys.argv[2] if len(sys.argv) > 2 else ''
d = arg[5:] if arg.startswith('/dev/') else arg
if cmd == 'list' and not d:
    # the card is pulled out and put back, under another number, when the script looks again
    if FAULT in RECONNECT and os.path.exists(F + '/writes') and not os.path.exists(F + '/reconnected'):
        open(F + '/reconnected', 'w')
        c = conf['disks'].pop('disk4')
        os.rename(F + '/rdisk4', F + '/rdisk5')
        if FAULT == 'othercard':       # a different card with the same size and map, in use
            with open(F + '/rdisk5', 'r+b') as f:
                f.seek((63 + 81920) * 512 + 1024)
                f.write(b'H+ somebody else')
        if FAULT != 'gone':
            conf['disks']['disk5'] = c
        save()
    for x in list(conf['disks']) + list(conf['synth']):
        table(x)
        print()
elif cmd == 'list':
    if d not in conf['disks'] and d not in conf['synth']:
        sys.exit(1)
    table(d)
elif cmd == 'info':
    out = {}
    if arg == '/':
        out = dict(conf['root'])
    elif d in conf['disks']:
        c = conf['disks'][d]
        out = {'Device Identifier': d, 'Part of Whole': d, 'Device / Media Name': c['name'],
               'Volume Name': 'Not applicable (no file system)', 'Protocol': c['protocol'],
               'Disk Size': size_line(sectors(d)), 'Device Block Size': '%d Bytes' % c.get('block', 512),
               'Media Read-Only': c.get('readonly', 'No'), 'Device Location': c['location'],
               'Removable Media': c['removable'], 'Virtual': c.get('virtual', 'No')}
        if 'sizeline' in c:
            out['Disk Size'] = c['sizeline']
            if not c['sizeline']:
                del out['Disk Size']
    else:
        whole = d[:d.rindex('s')] if 's' in d[4:] else None
        known = whole in conf['disks'] or whole in conf['synth']
        found = [p for p in parts(whole) if p[0] == d] if known else []
        if not found:
            sys.exit(1)
        _, kind, start, n = found[0]
        name = volume(d)
        out = {'Device Identifier': d, 'Part of Whole': whole, 'Partition Type': kind,
               'Volume Name': name or 'Not applicable (no file system)', 'Disk Size': size_line(n)}
        if d in conf['mounts']:
            out['Mount Point'] = conf['mounts'][d]
        elif name and os.path.exists(F + '/mounted-' + whole):
            out['Mount Point'] = F + '/Volumes/' + name
            os.makedirs(out['Mount Point'], exist_ok=True)
    for k, v in out.items():
        print('   %-26s%s' % (k + ':', v))
elif cmd == 'unmountDisk':
    log('unmount ' + d)
    if os.path.exists(F + '/mounted-' + d):
        os.remove(F + '/mounted-' + d)
    n = open(F + '/log').read().count('unmount ')

    def scribble():
        with open(F + '/r' + d, 'r+b') as f:
            f.seek(1000)
            f.write(b'X')
    # something else turns up under the same number while the user is being asked
    if n == 2 and FAULT == 'swap':
        scribble()
    if n == 2 and FAULT == 'swapsize':
        os.truncate(F + '/r' + d, os.path.getsize(F + '/r' + d) + 512 * 1000)
    if n == 2 and FAULT == 'swapname':
        conf['disks'][d]['name'] = 'Another reader'
        save()
    # changed between noticing the partitions and formatting
    if n == 5 and FAULT == 'swaplate':
        scribble()
elif cmd == 'mountDisk':
    log('mount ' + d)
    if FAULT == 'nomount':
        sys.exit(1)
    open(F + '/mounted-' + d, 'w')
elif cmd == 'eject':
    log('eject ' + d)
    sys.exit(1 if FAULT == 'noeject' else 0)
else:
    sys.exit(99)
DISKUTIL_STUB

cat >"$T/newfs_hfs" <<'NEWFS_STUB'
#!/usr/bin/env python3
# stand-in: makes a real HFS+ volume, with mkfs.hfsplus, in slice 3 of an image file
import os, struct, subprocess, sys, tempfile
F = os.environ['FAKE']
args = sys.argv[1:]
if len(args) != 3 or args[0] != '-v' or not args[2].startswith(F + '/rdisk') or not args[2].endswith('s3'):
    sys.exit('fake newfs_hfs: unexpected arguments %r' % args)
open(F + '/newfs', 'a').write(args[2].rsplit('/r', 1)[1] + '\n')
if os.environ.get('FAULT') == 'newfs':
    sys.exit('newfs_hfs: Input/output error')
image = args[2][:-2]
with open(image, 'r+b') as f, tempfile.NamedTemporaryFile(dir=F) as t:
    f.seek(3 * 512)
    start, n = struct.unpack_from('>II', f.read(512), 8)
    chunks = range(0, n * 512, 1 << 20)
    t.truncate(n * 512)
    for at in chunks:
        f.seek(start * 512 + at)
        b = f.read(min(1 << 20, n * 512 - at))
        if b.count(0) != len(b):
            t.seek(at)
            t.write(b)
    t.flush()
    subprocess.run(['mkfs.hfsplus', '-v', args[1], t.name], check=True, stdout=subprocess.DEVNULL)
    for at in chunks:
        t.seek(at)
        new = t.read(1 << 20)
        f.seek(start * 512 + at)
        if f.read(len(new)) != new:
            f.seek(start * 512 + at)
            f.write(new)
open(F + '/label', 'w').write(args[1])
NEWFS_STUB
cp "$T/newfs_hfs" "$BIN/newfs_hfs" || exit 2
chmod +x "$BIN/sudo" "$BIN/sleep" "$BIN/diskutil" "$BIN/newfs_hfs" || exit 2
export PATH="$BIN:$PATH"
unset SUDO_USER
for c in sudo diskutil newfs_hfs sleep; do
    [ "$(command -v $c)" = "$BIN/$c" ] || { echo "The stand-in for $c isn't first in PATH" >&2; exit 2; }
done

SMALL=2200000                      # sectors: a 1.1 GB card
DATA=$((63 + 81920))               # where the data partition starts
CANARY=1500000                     # a sector well inside the data partition

# config PYTHON: change the description of the disks
config() {
    python3 - "$FAKE/conf.json" "$1" <<'CONFIG_PY'
import json, sys
conf = json.load(open(sys.argv[1]))
disks = conf['disks']
exec(sys.argv[2])
json.dump(conf, open(sys.argv[1], 'w'))
CONFIG_PY
}
image() { guard; truncate -s $(($2 * 512)) "$FAKE/r$1"; }

# setup [blank|old|none]: a Mac that started from internal disk0, plus a card as disk4
setup() {
    guard
    rm -rf -- "${FAKE:?}" "${COPY:?}/ipod-backups"
    mkdir -p "$FAKE"
    cp "$T/newfs_hfs" "$BIN/newfs_hfs" && chmod +x "$BIN/newfs_hfs"
    FAULT=""
    SLOW=0
    python3 - "$FAKE/conf.json" <<'SETUP_PY'
import json, sys
disk = lambda name, location, removable, protocol, kind: dict(
    name=name, location=location, removable=removable, protocol=protocol, kind=kind)
json.dump({
    'disks': {'disk0': disk('APPLE SSD', 'Internal', 'Fixed', 'Apple Fabric', 'internal, physical'),
              'disk4': disk('Generic SD Reader', 'External', 'Removable', 'USB', 'external, physical')},
    'synth': {'disk3': {'kind': 'synthesized', 'stores': ['disk0s2']}},
    'root': {'Part of Whole': 'disk3', 'APFS Physical Store': 'disk0s2'},
    'volumes': {'disk3s1': 'Macintosh HD'}, 'mounts': {'disk3s1': '/'},
}, open(sys.argv[1], 'w'))
SETUP_PY
    image disk0 $SMALL
    case ${1-blank} in
        none) config 'del disks["disk4"]' ;;
        blank) image disk4 $SMALL ;;
        old) image disk4 $SMALL; old_data "$FAKE/rdisk4" ;;
    esac
    cp --sparse=always "$FAKE/rdisk0" "$T/disk0.orig"
}

# a used card: GPT with its backup at the end, junk where the firmware goes, an old volume
# header where the data partition will be, and a canary further in
old_data() {
    python3 - "$1" "$DATA" "$CANARY" <<'OLD_PY'
import os, struct, sys
path, data, canary = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
n = os.path.getsize(path) // 512
with open(path, 'r+b') as f:
    def at(sector, b):
        f.seek(sector * 512); f.write(b)
    at(2, os.urandom((data + 100) * 512))
    mbr = bytearray(512); mbr[450] = 0xee
    struct.pack_into('<II', mbr, 454, 1, n - 1); mbr[510:512] = b'\x55\xaa'
    at(0, mbr); at(1, b'EFI PART' + bytes(504))
    at(data + 2, b'H+' + os.urandom(510))
    at(n - 33, os.urandom(32 * 512)); at(n - 1, b'EFI PART' + bytes(504))
    at(canary, b'CANARY' * 85 + bytes(2))
OLD_PY
}

run() {
    local answers=$1
    OUT=$(printf '%b' "$answers" | bash "$COPY/partition.sh" 2>&1)
    STATUS=$?
}
ERASE='1\nerase disk4\n'
RECONNECT='1\nerase disk4\n\n1\n'

PASSES=0; FAILS=0; NAME=""; OK=1; OUT=""; STATUS=0
t() { NAME=$1; OK=1; }
check() { # description command...
    local what=$1
    shift
    "$@" >/dev/null 2>&1 || { OK=0; echo "    failed: $what"; }
}
has() { case $OUT in *"$1"*) return 0 ;; *) return 1 ;; esac; }
lacks() { ! has "$1"; }
done_t() {
    if [ "$OK" = 1 ]; then PASSES=$((PASSES + 1)); echo "ok    $NAME"
    else FAILS=$((FAILS + 1)); echo "FAIL  $NAME"; printf '%s\n' "$OUT" | sed 's/^/    | /'; fi
}
no_writes() { [ ! -e "$FAKE/writes" ] && [ ! -e "$FAKE/newfs" ]; }
no_format() { [ ! -e "$FAKE/newfs" ]; }
formatted() { [ "$(cat "$FAKE/newfs" 2>/dev/null)" = "$1" ]; }
logged() { grep -q "^$1\$" "$FAKE/log"; }
not_ejected() { ! grep -q '^eject' "$FAKE/log"; }
disk0_untouched() {
    cmp -s "$FAKE/rdisk0" "$T/disk0.orig" && logged "unmount disk4" &&
        ! grep -q disk0 "$FAKE/writes" "$FAKE/newfs" "$FAKE/log"
}
offered() { printf '%s\n' "$OUT" | sed -n 's|^  [0-9][0-9]*) /dev/\(disk[0-9]*\) .*|\1|p' | sort -u | tr '\n' ' '; }

# check_disk IMAGE: the map, the blank firmware partition and the cleared ends, field by field
check_disk() {
    python3 - "$1" "$COPY/firmware" <<'DISK_PY'
import os, struct, sys
sys.path.insert(0, sys.argv[2])
import ondisk
path = sys.argv[1]
n = os.path.getsize(path) // 512
with open(path, 'rb') as f:
    d = f.read((63 + 81920) * 512)
    f.seek((n - 34) * 512)
    end = f.read()
assert d[:8] == b'ER' + struct.pack('>HI', 512, n), 'block 0'
assert d[8:512] == bytes(504), 'rest of block 0'
want = [(1, 62, b'Apple', b'Apple_partition_map', 0x33),
        (63, 81920, b'Firmware', b'Apple_MDFW', 0x33),
        (81983, n - 81983, b'iPod', b'Apple_HFS', 0x4000037f)]
for i, (start, length, name, kind, flags) in enumerate(want, 1):
    e = d[i * 512:(i + 1) * 512]
    assert e[:2] == b'PM' and e[2:4] == bytes(2), 'signature %d' % i
    assert struct.unpack_from('>III', e, 4) == (3, start, length), 'place %d' % i
    assert e[16:48] == name.ljust(32, b'\0') and e[48:80] == kind.ljust(32, b'\0'), 'names %d' % i
    assert struct.unpack_from('>III', e, 80) == (0, length, flags), 'logical and flags %d' % i
    assert e[92:] == bytes(420), 'rest of entry %d' % i
assert d[4 * 512:] == bytes(len(d) - 4 * 512), 'rest of map and firmware partition not zero'
# the last 1024 bytes but 512 hold the new volume's second header
assert end[:-1024] == bytes(32 * 512), 'backup GPT entries left'
assert end[-512:] == bytes(512), 'backup GPT header left'
assert ondisk.firmware_partition(d) == (63, 81920, 'Mac')
DISK_PY
}
# the data partition holds a sound HFS+ volume
check_volume() {
    guard
    python3 - "$1" "$T/volume" "$DATA" <<'VOLUME_PY' && fsck.hfsplus -fn "$T/volume"
import sys
with open(sys.argv[1], 'rb') as f, open(sys.argv[2], 'wb') as o:
    f.seek(int(sys.argv[3]) * 512)
    while True:
        b = f.read(1 << 20)
        if not b: break
        if b.count(0) == len(b): o.seek(len(b), 1)
        else: o.write(b)
    o.truncate()
VOLUME_PY
}
canary() { [ "$(dd if="$1" bs=512 skip=$CANARY count=1 2>/dev/null | head -c 6)" = CANARY ]; }

for kind in blank old; do
    t "$kind disk: partitioned, formatted, ejected"
    setup $kind; run "$ERASE"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "only the card offered" [ "$(offered)" = "disk4 " ]
    check "no iPod warning" lacks "ALREADY LAID OUT"
    check "says no undo" has "There is no undo, and no backup is taken."
    check "layout" check_disk "$FAKE/rdisk4"
    check "HFS+ volume passes fsck" check_volume "$FAKE/rdisk4"
    check "formatted slice 3" formatted disk4s3
    check "size unchanged" [ "$(($(wc -c <"$FAKE/rdisk4")))" -eq $((SMALL * 512)) ]
    check "ejected" logged "eject disk4"
    check "next step" has "Run ./flash.sh with the file for your iPod"
    check "charger" has "FireWire charger"
    check "no reconnect asked" lacks "Press Return"
    check "disk0 untouched" disk0_untouched
    [ $kind = blank ] || check "rest of data partition left alone" canary "$FAKE/rdisk4"
    done_t
done

for fault in remount busyonce; do
    t "disk busy because macOS mounted it again ($fault)"
    setup old; FAULT=$fault; run "$ERASE"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "layout" check_disk "$FAKE/rdisk4"
    check "HFS+ volume passes fsck" check_volume "$FAKE/rdisk4"
    check "disk0 untouched" disk0_untouched
    done_t
done

t "disk stays busy: gives up and says so"
setup old; cp --sparse=always "$FAKE/rdisk4" "$T/before"; FAULT=busy; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says why" has "Resource busy"
check "says it failed" has "The write failed."
check "tried five times" [ "$(grep -c write "$FAKE/writes")" = 5 ]
check "identical" cmp -s "$FAKE/rdisk4" "$T/before"
done_t

t "startup, internal, synthesized, virtual and image disks are never offered"
setup
config '
d = dict(disks["disk4"])
disks["disk6"] = dict(d, name="Disk image", protocol="Disk Image", virtual="Yes", kind="disk image")
disks["disk7"] = dict(d, name="Virtual", virtual="Yes", kind="external, virtual")
disks["disk8"] = dict(d, name="Internal HDD", location="Internal", removable="Fixed", kind="internal, physical")
disks["disk9"] = dict(d, name="Has root")
conf["mounts"]["disk9s1"] = "/"
conf["synth"]["disk10"] = {"kind": "synthesized", "stores": ["disk4s1"]}
'
for d in disk6 disk7 disk8 disk9; do image $d $SMALL; done
old_data "$FAKE/rdisk9"
run '9\n'
check "only disk4" [ "$(offered)" = "disk4 " ]
check "nothing written" no_writes
done_t

t "startup disk on external or removable media is not offered"
for case in apfs hfs fusion; do
    setup
    config 'disks["disk0"].update(location="External", removable="Removable", kind="external, physical")'
    case $case in
        hfs) config 'conf["root"] = {"Part of Whole": "disk0"}; conf["synth"] = {}; conf["mounts"] = {}' ;;
        fusion) config 'conf["root"] = {"Part of Whole": "disk3"}; conf["synth"]["disk3"]["stores"] = ["disk8s2", "disk0s2"]' ;;
    esac
    run '9\n'
    check "$case: only disk4" [ "$(offered)" = "disk4 " ]
    check "$case: nothing written" no_writes
done
done_t

t "startup disk unknown: nothing offered"
setup; config 'conf["root"] = {}'; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "none offered" [ "$(offered)" = "" ]
check "nothing written" no_writes
setup; config 'conf["root"] = {"Part of Whole": "disk3"}; conf["synth"]["disk3"]["stores"] = []'; run "$ERASE"
check "no physical store: non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "Can't tell which drive"
check "nothing written" no_writes
done_t

t "built-in SD reader (internal, removable) is offered and works"
setup; config 'disks["disk4"].update(location="Internal", removable="Removable", protocol="Secure Digital", kind="internal, physical")'
run "$ERASE"
check "exit 0" [ "$STATUS" -eq 0 ]
check "layout" check_disk "$FAKE/rdisk4"
done_t

t "older macOS wording (Removable Media: Yes), and a fixed external drive"
setup; config 'disks["disk4"].update(location="Internal", removable="Yes")'; run '9\n'
check "removable Yes offered" [ "$(offered)" = "disk4 " ]
setup; config 'disks["disk4"].update(removable="Fixed")'; run '9\n'
check "external fixed offered" [ "$(offered)" = "disk4 " ]
done_t

t "nothing suitable attached"
setup none; run '1\n'
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "No disk chosen"
check "nothing written" no_writes
done_t

t "wrong number writes nothing, even with one disk"
for answer in 2 0 '' y 01 disk4; do
    setup old; cp --sparse=always "$FAKE/rdisk4" "$T/before"
    run "$answer\nerase disk4\n"
    check "non-zero for '$answer'" [ "$STATUS" -ne 0 ]
    check "says so for '$answer'" has "No disk chosen"
    check "no writes for '$answer'" no_writes
    check "identical for '$answer'" cmp -s "$FAKE/rdisk4" "$T/before"
done
done_t

t "wrong confirmation writes nothing"
for answer in yes erase 'erase disk0' 'erase disk5' 'Erase disk4' 'erase /dev/disk4' 'erase disk4s3' ''; do
    setup old; cp --sparse=always "$FAKE/rdisk4" "$T/before"
    run "1\n$answer\n"
    check "non-zero for '$answer'" [ "$STATUS" -ne 0 ]
    check "says stopped" has "Stopped. Nothing was written."
    check "no writes for '$answer'" no_writes
    check "identical for '$answer'" cmp -s "$FAKE/rdisk4" "$T/before"
    check "mounted again" logged "mount disk4"
done
setup; run '1\n'
check "no answer" no_writes
done_t

t "existing iPod disk: warned before the confirmation"
setup; run "$ERASE"
check "first run" [ "$STATUS" -eq 0 ]
guard; rm -f -- "${FAKE:?}/writes" "${FAKE:?}/newfs"
cp --sparse=always "$FAKE/rdisk4" "$T/before"
run '1\nno\n'
check "Mac layout warned" has "ALREADY LAID OUT AS AN IPOD"
check "points at flash.sh" has "./flash.sh is all it takes"
check "nothing written" no_writes
check "identical" cmp -s "$FAKE/rdisk4" "$T/before"
setup
python3 -c 'import struct, sys
with open(sys.argv[1], "r+b") as f:
    d = bytearray(512); struct.pack_into("<II", d, 454, 63, 65536); d[466] = 0x0b
    struct.pack_into("<II", d, 470, 65599, 1000000); d[510:512] = b"\x55\xaa"; f.write(d)' "$FAKE/rdisk4"
run '1\nno\n'
check "Windows layout warned" has "ALREADY LAID OUT AS AN IPOD"
check "nothing written" no_writes
done_t

t "a 256 GB card for a mini: partitioned, formatted, ejected"
setup; image disk4 500118192; run '1\nmini\nerase disk4\n'
check "exit 0" [ "$STATUS" -eq 0 ]
check "says it's ready" has "The card is ready"
check "the data partition reaches the end" python3 -c 'import struct, sys
d = open(sys.argv[1], "rb").read(2048); start, length = struct.unpack_from(">II", d, 3 * 512 + 8); sys.exit(start + length != 500118192)' "$FAKE/rdisk4"
done_t

for name in "iPod Media" "Generic SD Reader"; do
    t "$name that reports one sector too many"
    setup; image disk4 2200000
    config "disks['disk4'].update(name='$name', sizeline='1.1 GB (1126400512 Bytes) (exactly 2200001 512-Byte-Units)')"
    run "$ERASE"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "says it's ready" has "The card is ready"
    check "size unchanged" [ $(($(stat -c %s "$FAKE/rdisk4"))) -eq $((2200000 * 512)) ]
    check "the data partition stops at the real end" python3 -c 'import struct, sys
d = open(sys.argv[1], "rb").read(2048); start, length = struct.unpack_from(">II", d, 3 * 512 + 8); sys.exit(start + length != 2200000)' "$FAKE/rdisk4"
    done_t
done

t "size limits"
for n in 1953124 268435457 4294967296; do
    setup; image disk4 $n; run "$ERASE"
    check "$n refused" [ "$STATUS" -ne 0 ]
    check "$n nothing written" no_writes
    check "$n no confirmation asked" lacks 'to go on'
done
setup; image disk4 268435457; run "$ERASE"; check "says why too big" has "28-bit"
for n in 268435457 500118192; do
    for model in mini 4G; do
        setup; image disk4 $n; run "1\n$model\nno\n"
        check "$n for a $model accepted up to the confirmation" has 'Type "erase disk4"'
        check "$n for a $model nothing written" no_writes
    done
    setup; image disk4 $n; run '1\n3g\nerase disk4\n'
    check "$n for a 3G refused" [ "$STATUS" -ne 0 ]
    check "$n for a 3G nothing written" no_writes
done
for n in 1953125 250085376 268435456; do
    setup; image disk4 $n; run '1\nno\n'
    check "$n accepted up to the confirmation" has 'Type "erase disk4"'
    check "$n nothing written" no_writes
done
done_t

t "unreadable size, wrong block size, write protection"
for change in 'sizeline=""' 'sizeline="1.1 GB (1126400000 Bytes)"' 'sizeline="garbage"' 'block=4096' 'readonly="Yes"'; do
    setup; config "disks['disk4'].update($change)"; run "$ERASE"
    check "$change: non-zero" [ "$STATUS" -ne 0 ]
    check "$change: says nothing written" has "Nothing was written."
    check "$change: no writes" no_writes
done
done_t

for fault in swap swapsize swapname; do
    t "disk replaced while waiting for the confirmation ($fault)"
    setup; FAULT=$fault; run "$ERASE"
    check "non-zero" [ "$STATUS" -ne 0 ]
    check "says so" has "no longer the disk you picked"
    check "no writes" no_writes
    done_t
done

t "no permission to read: Full Disk Access hint"
setup; FAULT=eperm; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "hint" has "Full Disk Access"
check "no writes" no_writes
done_t

for fault in fail-end fail-start half-start short-start short-end corrupt-start corrupt-end; do
    t "write fault $fault is caught, nothing formatted, and a second run repairs it"
    setup old; FAULT=$fault; run "$ERASE"
    check "non-zero" [ "$STATUS" -ne 0 ]
    check "says partly written" has "partly written"
    check "not formatted" no_format
    check "not ejected" not_ejected
    FAULT=""; run "$ERASE"
    check "second run exit 0" [ "$STATUS" -eq 0 ]
    check "layout" check_disk "$FAKE/rdisk4"
    check "volume" check_volume "$FAKE/rdisk4"
    done_t
done

t "Ctrl-C during the write says what state the disk is in"
setup
OUT=$(FAULT=hang python3 - "$COPY/partition.sh" 2>&1 <<'HANG_PY'
import os, signal, subprocess, sys, time
p = subprocess.Popen(['bash'] + sys.argv[1:], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT, start_new_session=True,
                     preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL))
p.stdin.write(b'1\nerase disk4\n'); p.stdin.flush()
for _ in range(600):
    if os.path.exists(os.environ['FAKE'] + '/hanging') or p.poll() is not None: break
    time.sleep(0.1)
os.killpg(p.pid, signal.SIGINT)       # the session started just above, nothing else
out = p.communicate(timeout=30)[0]
sys.stdout.write(out.decode())
sys.exit(p.returncode)
HANG_PY
); STATUS=$?
check "exit 130" [ "$STATUS" -eq 130 ]
check "says interrupted" has "Interrupted. /dev/disk4 is partly written"
check "not formatted" no_format
done_t

for waits in 1 9; do
    t "partitions turn up after $waits s, without reconnecting"
    setup; config 'disks["disk4"]["view"] = []'; FAULT=slow; SLOW=$waits; run "$ERASE"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "no reconnect asked" lacks "Press Return"
    check "it did wait" [ "$(($(wc -l <"$FAKE/sleeps")))" -ge "$waits" ]
    check "formatted" formatted disk4s3
    check "volume" check_volume "$FAKE/rdisk4"
    done_t
done

t "partitions turn up only after 10 s: asks to reconnect, same number afterwards"
setup; config 'disks["disk4"]["view"] = []'; FAULT=slow; SLOW=10; run "$RECONNECT"
check "exit 0" [ "$STATUS" -eq 0 ]
check "asks to reconnect" has "Press Return"
check "formatted" formatted disk4s3
done_t

for start in blank old; do
    t "$start disk: partitions not noticed until reconnected, under another number"
    setup $start
    if [ $start = blank ]; then config 'disks["disk4"]["view"] = []'
    else config 'disks["disk4"]["view"] = [["disk4s1", "DOS_FAT_32", 2048, 1000]]'; fi
    FAULT=late; run "$RECONNECT"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "asks to reconnect" has "Press Return"
    check "covers the card in the iPod" has "get it into disk mode again"
    check "warns about Initialize" has "NOT Initialize"
    check "formatted under the new number" formatted disk5s3
    check "layout" check_disk "$FAKE/rdisk5"
    check "volume" check_volume "$FAKE/rdisk5"
    check "ejected" logged "eject disk5"
    done_t
done

t "stale partitions of the wrong size are not formatted"
setup
config 'disks["disk4"]["view"] = [["disk4s1", "Apple_partition_map", 1, 62], ["disk4s2", "Apple_MDFW", 63, 65536], ["disk4s3", "Apple_HFS", 65599, 2000000]]'
FAULT=late; run "$RECONNECT"
check "waits for the right ones" has "Press Return"
check "formatted only after reconnect" formatted disk5s3
done_t

t "partitions never appear: nothing formatted"
setup; config 'disks["disk4"]["view"] = []'; FAULT=never; run "$RECONNECT"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says still not there" has "still doesn't show"
check "says not formatted" has "NOT formatted"
check "no newfs" no_format
done_t

t "after reconnecting: no answer, wrong number, card gone, another card"
for case in 'late:1\nerase disk4\n' 'late:1\nerase disk4\n\n7\n' 'gone:1\nerase disk4\n\n1\n' 'othercard:1\nerase disk4\n\n1\n'; do
    setup; config 'disks["disk4"]["view"] = []'; FAULT=${case%%:*}; run "${case#*:}"
    check "$case: non-zero" [ "$STATUS" -ne 0 ]
    check "$case: says not formatted" has "NOT formatted"
    check "$case: no newfs" no_format
done
check "another card: says so" has "doesn't hold what was just written"
done_t

t "disk changed just before formatting"
setup; FAULT=swaplate; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "changed while waiting"
check "no newfs" no_format
done_t

t "newfs_hfs fails"
setup; FAULT=newfs; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says state" has "its data partition is not usable"
check "not ejected" not_ejected
done_t

t "volume doesn't mount; eject fails"
setup; FAULT=nomount; run "$ERASE"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "didn't mount"
setup; FAULT=noeject; run "$ERASE"
check "eject failure still exit 0" [ "$STATUS" -eq 0 ]
check "says eject in Finder" has "Eject it in Finder"
done_t

t "preconditions: sudo, missing newfs_hfs"
setup; export SUDO_USER=someone; run "$ERASE"; unset SUDO_USER
check "sudo refused" has "without sudo"
if [ "$(command -v newfs_hfs)" = "$BIN/newfs_hfs" ]; then
    guard; rm -f -- "${BIN:?}/newfs_hfs"; hash -r; run "$ERASE"
    check "newfs_hfs missing" has "newfs_hfs not found"
fi
check "nothing written" no_writes
done_t

t "blankdisk.py only writes ordinary files, and refuses silly sizes"
setup
ln -s "$FAKE/elsewhere" "$T/x.start"
OUT=$(python3 "$COPY/firmware/blankdisk.py" $SMALL "$T/x" 2>&1); STATUS=$?
check "symlink refused" [ "$STATUS" -ne 0 ]
check "says so" has "not an ordinary file"
check "nothing written through it" [ ! -e "$FAKE/elsewhere" ]
OUT=$(python3 "$COPY/firmware/blankdisk.py" 1000 "$T/y" 2>&1); STATUS=$?
check "tiny refused" [ "$STATUS" -ne 0 ]
done_t

t "end to end: partition.sh, then flash.sh"
setup old; run "$ERASE"
check "partition exit 0" [ "$STATUS" -eq 0 ]
cp --sparse=always "$FAKE/rdisk4" "$T/partitioned"
OUT=$(printf '1\nflash\n' | bash "$COPY/flash.sh" "$IPSW" 2>&1); STATUS=$?
check "flash exit 0" [ "$STATUS" -eq 0 ]
check "sees a blank firmware partition" has "firmware partition is blank"
check "verified" has "every byte matches"
check "apps on the volume" cmp -s "$COPY/ipod/Apps/Games/Snake.app" "$FAKE/Volumes/iPod/Apps/Games/Snake.app"
check "firmware is patch.py's, rest of disk as partition.sh left it" \
    python3 - "$FAKE/rdisk4" "$T/partitioned" "$PATCHED" <<'END_PY'
import sys
new, old, fw = sys.argv[1:4]
a, b = 63 * 512, (63 + 81920) * 512
with open(new, 'rb') as n, open(old, 'rb') as o:
    fw = open(fw, 'rb').read()
    assert n.read(a) == o.read(a), 'map changed'
    part = n.read(b - a); o.read(b - a)
    assert part[:len(fw)] == fw, 'not what patch.py makes'
    assert part[len(fw):] == bytes(b - a - len(fw)), 'tail not blank'
    while True:
        x, y = n.read(1 << 20), o.read(1 << 20)
        assert x == y, 'volume or end of disk changed'
        if not x: break
END_PY
check "volume still sound" check_volume "$FAKE/rdisk4"
done_t

echo
echo "$PASSES passed, $FAILS failed"
[ "$FAILS" -eq 0 ]
