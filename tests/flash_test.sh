#!/bin/bash
# Tests flash.sh against disk image files, with stand-ins for diskutil and sudo.
# Never touches a real disk.
#
#   tests/flash_test.sh iPod_2.2.3.ipsw windows.img mac.img [ipsw of another model]
#
# windows.img: Windows-formatted iPod disk with unmodified 2.3. mac.img: Mac-formatted iPod
# disk with 2.3, modified or not. Both are copied; the originals are only read.
set -u -o pipefail

[ $# -eq 3 ] || [ $# -eq 4 ] || { echo "Usage: $0 ipsw windows.img mac.img" >&2; exit 2; }
abs() { echo "$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"; }
IPSW=$(abs "$1"); WIN=$(abs "$2"); MAC=$(abs "$3"); OTHER=${4+$(abs "$4")}
REPO=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT

COPY="$T/my repo"            # a path with a space; backups land here, not in the real repo
BIN="$T/bin"
export FAKE="$T/fake disks"
export IPOD_RAW="$FAKE/r"
export FAULT=""
mkdir -p "$COPY/firmware" "$BIN" "$FAKE"
cp "$REPO/flash.sh" "$COPY/"
cp "$REPO/firmware/patch.py" "$REPO/firmware/ondisk.py" "$REPO"/firmware/loader_patch*.json "$COPY/firmware/"
cp -R "$REPO/ipod" "$REPO/mini" "$COPY/"
(cd "$T" && python3 "$COPY/firmware/patch.py" "$IPSW" >/dev/null) || exit 2
case $(python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import patch; print(patch.model_of(patch.stock(sys.argv[2])))' "$COPY/firmware" "$IPSW") in
    mini*) FILES=mini ;;
    *) FILES=ipod ;;
esac
PATCHED=$(echo "$T"/Firmware-*-apps.bin)
python3 -c 'import sys; sys.path.insert(0, sys.argv[1]); import patch
open(sys.argv[3], "wb").write(patch.stock(sys.argv[2]))' "$COPY/firmware" "$IPSW" "$T/stock.bin" || exit 2

cat >"$BIN/sudo" <<'EOF'
#!/bin/bash
# stand-in: runs dd on image files only, with faults on request
[ "$1" = -v ] && exit 0
[ "$1" = dd ] || { echo "fake sudo: only dd" >&2; exit 99; }
in="" out="" seek=0 big=0
for a in "$@"; do
    case $a in
        if=/dev/*|of=/dev/*) echo "fake sudo: refusing $a" >&2; exit 99 ;;
        if=*) in=${a#if=} ;;
        of=*) out=${a#of=} ;;
        seek=*) seek=${a#seek=} ;;
        bs=1048576) big=1 ;;
    esac
done
if [ -z "$out" ]; then
    case $FAULT in
        eperm) echo "dd: $in: Operation not permitted" >&2; exit 1 ;;
        readdiff)
            if [ "$big" = 1 ]; then
                n=$(($(cat "$FAKE/reads" 2>/dev/null || echo 0) + 1)); echo "$n" >"$FAKE/reads"
                if [ "$n" = 2 ]; then "$@" | tr '{' '}'; exit 0; fi
            fi ;;
    esac
    exec "$@"
fi
echo "write $out seek=$seek" >>"$FAKE/writes"
half=$(($(wc -c <"$in") / 1024))
case $FAULT in
    fail-nothing) echo "dd: $out: Input/output error" >&2; exit 1 ;;
    fail-half) "$@" count="$half" 2>/dev/null; echo "dd: $out: Input/output error" >&2; exit 1 ;;
    corrupt) "$@" || exit 1
             printf 'X' | dd of="$out" bs=1 seek=$((seek * 512 + 700)) conv=notrunc 2>/dev/null
             exit 0 ;;
    hang) "$@" count="$half" 2>/dev/null; touch "$FAKE/hanging"; exec sleep 60 ;;
esac
exec "$@"
EOF

cat >"$BIN/diskutil" <<'EOF'
#!/bin/bash
# stand-in: the disks are the files $FAKE/rdiskN
disks() { for f in "$FAKE"/rdisk*; do [ -f "$f" ] && echo "${f##*/r}"; done; }
d=${2-}; d=${d#/dev/}
whole=${d%s[0-9]}
case $1 in
    list)
        if [ -z "$d" ]; then
            for d in $(disks); do
                if [ "$d" = disk0 ]; then echo "/dev/$d (internal, physical):"
                else echo "/dev/$d (external, physical):"; fi
                echo "   #:    TYPE NAME    SIZE    IDENTIFIER"
                echo "   0:                *20.0 GB    $d"
                echo
            done
            echo "/dev/disk9 (synthesized):"
        else
            echo "/dev/$d (external, physical):"
            echo "   0:    FDisk_partition_scheme    *20.0 GB    $d"
            echo "   1:    0x0                        33.6 MB    ${d}s1"
            echo "   2:    DOS_FAT_32 IPOD            19.9 GB    ${d}s2"
        fi ;;
    info)
        if [ "$d" = "$whole" ]; then
            echo "   Device / Media Name:      iPod $d"
            echo "   Disk Size:                20.0 GB (20000000000 Bytes) (exactly 39062500 512-Byte-Units)"
            echo "   Volume Name:              Not applicable (no file system)"
        elif [ "$d" = "${whole}s2" ]; then
            echo "   Volume Name:              $(cat "$FAKE/volname")"
            if [ -f "$FAKE/mounted" ]; then echo "   Mount Point:              $FAKE/Volumes/$(cat "$FAKE/volname")"; fi
        fi ;;
    unmountDisk)
        echo "unmount $d" >>"$FAKE/log"
        rm -f "$FAKE/mounted"
        # something else turns up under the same number while the user is being asked
        if [ "$FAULT" = swap ] && [ "$(grep -c '^unmount' "$FAKE/log")" = 2 ]; then
            printf 'X' | dd of="$FAKE/r$d" bs=1 seek=40000 conv=notrunc 2>/dev/null
        fi ;;
    mountDisk) [ "$FAULT" = nomount ] && exit 1; touch "$FAKE/mounted" ;;
    eject) echo "eject $d" >>"$FAKE/log" ;;
    *) exit 99 ;;
esac
EOF
chmod +x "$BIN/sudo" "$BIN/diskutil"
export PATH="$BIN:$PATH"
unset SUDO_USER

VOLNAME="Dick's old iPod"
VOL="$FAKE/Volumes/$VOLNAME"

# setup [image for disk4]: an internal disk that isn't an iPod, and optionally one that is
setup() {
    rm -rf "$FAKE" "$COPY/ipod-backups"
    mkdir -p "$VOL/iPod_Control" "$VOL/Apps/Data/Snake"
    echo "$VOLNAME" >"$FAKE/volname"
    echo 1234 >"$VOL/Apps/Data/Snake/best"
    # an ordinary PC disk: boot signature, one FAT32 partition
    python3 -c 'import struct, sys
d = bytearray(1 << 20); d[450] = 0x0b; struct.pack_into("<II", d, 454, 2048, 1000); d[510:512] = b"\x55\xaa"
open(sys.argv[1], "wb").write(d)' "$FAKE/rdisk0"
    [ $# -eq 0 ] || cp --sparse=always "$1" "$FAKE/rdisk4" 2>/dev/null || cp "$1" "$FAKE/rdisk4"
    FAULT=""
}

# run ANSWERS ARGS...: output in $OUT, status in $STATUS
run() {
    local answers=$1
    shift
    OUT=$(printf '%b' "$answers" | bash "$COPY/flash.sh" "$@" 2>&1)
    STATUS=$?
}
install() { run "${1-1\nflash\n}" "$IPSW"; }
backup_dir() { ls -d "$COPY"/ipod-backups/*/ 2>/dev/null | head -n "${1-1}" | tail -n 1 | sed 's|/$||'; }

PASSES=0; FAILS=0; NAME=""; OK=1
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
same() { cmp -s "$1" "$2"; }
untouched() { same "$FAKE/rdisk4" "$1" && [ ! -e "$FAKE/writes" ]; }

# compare IMAGE ORIGINAL: only the firmware partition differs, and it holds what patch.py makes
verify_patched() {
    python3 - "$1" "$2" "$PATCHED" "$COPY/firmware" <<'EOF'
import sys
sys.path.insert(0, sys.argv[4])
import ondisk
new, old, fw = (open(p, 'rb').read() for p in sys.argv[1:4])
start, length, _ = ondisk.firmware_partition(old)
a, b = start * 512, (start + length) * 512
assert len(new) == len(old), 'size changed'
assert new[:a] == old[:a], 'changed before the firmware partition'
assert new[b:] == old[b:], 'changed after the firmware partition'
assert new[a:b] != old[a:b], 'nothing changed'
assert new[a:a + len(fw)] == fw, 'not what patch.py makes'
assert new[a + len(fw):b] == old[a + len(fw):b], 'tail of the partition changed'
EOF
}
firmware_end() { # image: how many bytes there are up to the end of the firmware partition
    python3 - "$1" "$COPY/firmware" <<'EOF'
import sys
sys.path.insert(0, sys.argv[2])
import ondisk
start, length, _ = ondisk.firmware_partition(open(sys.argv[1], 'rb').read(64 * 512))
print((start + length) * 512)
EOF
}
backup_matches() { # backup original
    local n
    n=$(($(wc -c <"$1/start-of-disk.img")))
    [ "$n" -eq "$(firmware_end "$2")" ] && head -c "$n" "$2" | cmp -s "$1/start-of-disk.img" -
}
apps_copied() {
    (cd "$COPY/$FILES" && find Apps -type f | while IFS= read -r f; do cmp -s "$f" "$VOL/$f" || exit 1; done)
}

# edit IMAGE PYTHON: change the firmware partition p of a copy
edit() {
    python3 - "$1" "$COPY/firmware" "$T/stock.bin" "$2" <<'EOF'
import struct, sys
sys.path.insert(0, sys.argv[2])
import ondisk, patch
with open(sys.argv[1], 'r+b') as f:
    d = f.read(64 * 512)
    start, length, _ = ondisk.firmware_partition(d)
    f.seek(start * 512)
    p = bytearray(f.read(length * 512))
    fw = open(sys.argv[3], 'rb').read()
    fwlen = len(fw)
    exec(sys.argv[4])
    assert len(p) == length * 512
    f.seek(start * 512)
    f.write(p)
EOF
}

# the Mac image may already have been modified, so put Apple's firmware back in a copy
cp "$MAC" "$T/mac-stock.img"; edit "$T/mac-stock.img" 'p[:fwlen] = fw'
# and a copy with an "earlier version" of the changes: a few other bytes in the OS, checksum fixed
cp "$T/mac-stock.img" "$T/mac-changed.img"
edit "$T/mac-changed.img" 'o, n = patch.os_at(p); p[o + 0x1000:o + 0x1010] = b"earlier version!"; struct.pack_into("<I", p, patch.DIR + 28, patch.checksum(p[o:o + n]))'

for fmt in Windows Mac; do
    if [ "$fmt" = Windows ]; then IMG=$WIN; else IMG="$T/mac-stock.img"; fi
    how="unmodified "

    t "$fmt: install"
    setup "$IMG"; install
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "says format" has "$fmt-formatted"
    check "volume name" has "$VOLNAME"
    check "disk name and size" has "iPod disk4  20.0 GB"
    check "no tool errors" lacks "sed:"
    check "case explained" has "$how"
    check "verified" has "every byte matches"
    check "only firmware partition changed, matches patch.py" verify_patched "$FAKE/rdisk4" "$IMG"
    check "backup equals original" backup_matches "$(backup_dir)" "$IMG"
    check "backup checksum" sh -c "cd '$(backup_dir | sed "s/'/'\\\\''/g")' && shasum -a 256 -c start-of-disk.img.sha256"
    check "note names disk" grep -q /dev/disk4 "$(backup_dir)/about.txt"
    check "apps copied" apps_copied
    check "save survives" [ "$(cat "$VOL/Apps/Data/Snake/best")" = 1234 ]
    check "no ._ files" [ -z "$(find "$VOL" -name '._*')" ]
    check "ejected" grep -q '^eject disk4' "$FAKE/log"
    check "one write" [ "$(grep -c . "$FAKE/writes")" = 1 ]
    done_t

    t "$fmt: second run says already installed"
    cp "$FAKE/rdisk4" "$T/installed.img"; rm "$FAKE/writes"
    run '1\n' "$IPSW"
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "says so" has "already installed"
    check "nothing written" untouched "$T/installed.img"
    done_t

    t "$fmt: restore gives back byte-identical disk (printed command works)"
    cmd=$(printf '%q --restore %q' "$COPY/flash.sh" "$(backup_dir 1)")
    OUT=$(printf '1\nflash\n' | bash -c "bash $cmd" 2>&1); STATUS=$?
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "whole disk identical to original" same "$FAKE/rdisk4" "$IMG"
    check "save survives" [ "$(cat "$VOL/Apps/Data/Snake/best")" = 1234 ]
    done_t
done

t "earlier version of the changes: updated, and restored to that version"
setup "$T/mac-changed.img"; install
check "exit 0" [ "$STATUS" -eq 0 ]
check "explains" has "other changes already"
check "matches patch.py, nothing else touched" verify_patched "$FAKE/rdisk4" "$T/mac-changed.img"
run '1\nflash\n' --restore "$(backup_dir 1)"
check "restore identical" same "$FAKE/rdisk4" "$T/mac-changed.img"
done_t

t "Mac image exactly as given"
setup "$MAC"; install
check "exit 0" [ "$STATUS" -eq 0 ]
check "verified or already there" sh -c 'case $1 in *"every byte matches"*|*"already installed"*) ;; *) exit 1 ;; esac' - "$OUT"
check "apps copied" apps_copied
echo "    (given Mac image: $(printf '%s\n' "$OUT" | grep -E 'already installed|every byte matches'))"
done_t

t "wrong word at the confirmation writes nothing"
setup "$WIN"; install '1\nFlash\n'
check "non-zero" [ "$STATUS" -ne 0 ]
check "says stopped" has "Stopped. Nothing was changed."
check "nothing written" untouched "$WIN"
done_t

t "no answer at all writes nothing"
setup "$WIN"; install '1\n'
check "non-zero" [ "$STATUS" -ne 0 ]
check "nothing written" untouched "$WIN"
done_t

t "wrong disk number stops before backup"
for answer in 2 0 '' y 01; do
    setup "$WIN"; install "$answer\nflash\n"
    check "non-zero for '$answer'" [ "$STATUS" -ne 0 ]
    check "no backup for '$answer'" [ -z "$(backup_dir)" ]
    check "nothing written for '$answer'" untouched "$WIN"
done
done_t

t "no iPod attached; non-iPod disk never offered"
setup; cp "$FAKE/rdisk0" "$T/pc.img"; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says none" has "No iPod found"
check "disk0 not offered" lacks "1) /dev/"
check "nothing written" same "$FAKE/rdisk0" "$T/pc.img"
check "no writes" [ ! -e "$FAKE/writes" ]
done_t

t "non-iPod disk not offered next to an iPod"
setup "$WIN"; install '1\nno\n'
check "iPod is number 1" has "1) /dev/disk4"
check "disk0 not offered" lacks "/dev/disk0"
check "no second choice" lacks "2) /dev/"
done_t

t "damaged backup refused"
setup "$WIN"; install; B=$(backup_dir); cp "$FAKE/rdisk4" "$T/installed.img"; rm "$FAKE/writes"
printf 'X' | dd of="$B/start-of-disk.img" bs=1 seek=100000 conv=notrunc 2>/dev/null
run '1\nflash\n' --restore "$B"
check "non-zero" [ "$STATUS" -ne 0 ]
check "says damaged" has "damaged"
check "nothing written" untouched "$T/installed.img"
: >"$B/start-of-disk.img.sha256"
run '1\nflash\n' --restore "$B"
check "empty checksum refused" [ "$STATUS" -ne 0 ]
rm "$B/start-of-disk.img.sha256"
run '1\nflash\n' --restore "$B"
check "missing checksum refused" has "not a complete backup"
check "still nothing written" untouched "$T/installed.img"
done_t

t "two reads that differ stop it"
setup "$WIN"; FAULT=readdiff; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "don't match"
check "no backup left" [ -z "$(backup_dir)" ]
check "nothing written" untouched "$WIN"
done_t

t "disk changed while waiting for the word"
setup "$WIN"; FAULT=swap; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "no longer what was backed up"
check "no writes" [ ! -e "$FAKE/writes" ]
done_t

t "Operation not permitted points at Full Disk Access"
setup "$WIN"; FAULT=eperm; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "hint" has "Full Disk Access"
check "nothing written" untouched "$WIN"
done_t

t "write fails with nothing written"
setup "$WIN"; FAULT=fail-nothing; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "as before" has "exactly as before"
check "disk identical" same "$FAKE/rdisk4" "$WIN"
check "apps not copied" [ ! -e "$VOL/Apps/Games/Snake.app" ]
done_t

for fault in fail-half corrupt; do
    t "write $fault is detected, and the printed command repairs it"
    setup "$WIN"; FAULT=$fault; install
    check "non-zero" [ "$STATUS" -ne 0 ]
    check "says wrong" has "The write went wrong"
    check "not 'as before'" lacks "exactly as before"
    check "disk did change" sh -c '! cmp -s "$1" "$2"' - "$FAKE/rdisk4" "$WIN"
    cmd=$(printf '%s\n' "$OUT" | sed -n 's/^    \(.*--restore.*\)$/\1/p' | tail -n 1)
    check "command printed" [ -n "$cmd" ]
    FAULT=""
    OUT=$(printf '1\nflash\n' | bash -c "bash $cmd" 2>&1); STATUS=$?
    check "restore exit 0" [ "$STATUS" -eq 0 ]
    check "disk identical again" same "$FAKE/rdisk4" "$WIN"
    done_t
done

t "Ctrl-C during the write prints the restore command"
setup "$WIN"
# a new session, so the signal reaches the script and its children as it would from a terminal
OUT=$(FAULT=hang python3 - "$COPY/flash.sh" "$IPSW" 2>&1 <<'EOF'
import os, signal, subprocess, sys, time
p = subprocess.Popen(['bash'] + sys.argv[1:], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                     stderr=subprocess.STDOUT, start_new_session=True,
                     preexec_fn=lambda: signal.signal(signal.SIGINT, signal.SIG_DFL))
p.stdin.write(b'1\nflash\n'); p.stdin.flush()
for _ in range(600):
    if os.path.exists(os.environ['FAKE'] + '/hanging') or p.poll() is not None: break
    time.sleep(0.1)
os.killpg(p.pid, signal.SIGINT)
out = p.communicate(timeout=30)[0]
sys.stdout.write(out.decode())
sys.exit(p.returncode)
EOF
); STATUS=$?
check "exit 130" [ "$STATUS" -eq 130 ]
check "says interrupted" has "Interrupted while writing"
cmd=$(printf '%s\n' "$OUT" | sed -n 's/^    \(.*--restore.*\)$/\1/p' | tail -n 1)
check "command printed" [ -n "$cmd" ]
OUT=$(printf '1\nflash\n' | bash -c "bash $cmd" 2>&1); STATUS=$?
check "restore exit 0" [ "$STATUS" -eq 0 ]
check "disk identical again" same "$FAKE/rdisk4" "$WIN"
done_t

for fmt in Windows Mac; do
    if [ "$fmt" = Windows ]; then IMG=$WIN; else IMG="$T/mac-stock.img"; fi
    t "$fmt: blank firmware partition: written whole, then restored to blank"
    cp "$IMG" "$T/blank.img"; edit "$T/blank.img" 'p[:] = bytes(len(p))'
    setup "$T/blank.img"; install
    check "exit 0" [ "$STATUS" -eq 0 ]
    check "explains" has "firmware partition is blank"
    check "charger" has "charger ready"
    check "matches patch.py, nothing else touched" verify_patched "$FAKE/rdisk4" "$T/blank.img"
    run '1\nflash\n' --restore "$(backup_dir 1)"
    check "restore exit 0" [ "$STATUS" -eq 0 ]
    check "identical" same "$FAKE/rdisk4" "$T/blank.img"
    done_t
done

t "other 3G software version: whole firmware written"
cp "$WIN" "$T/other.img"
edit "$T/other.img" 'import struct; struct.pack_into("<I", p, patch.DIR + 16, struct.unpack_from("<I", p, patch.DIR + 16)[0] - 512)'
setup "$T/other.img"; install
check "exit 0" [ "$STATUS" -eq 0 ]
check "explains" has "different software version"
check "matches patch.py, nothing else touched" verify_patched "$FAKE/rdisk4" "$T/other.img"
done_t

t "an iPod of another model refused"
cp "$WIN" "$T/4g.img"; edit "$T/4g.img" 'p[patch.DIR + 33] = 5'
setup "$T/4g.img"; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "for another model"
check "nothing written" untouched "$T/4g.img"
done_t

t "something that isn't Apple's firmware refused"
cp "$WIN" "$T/linux.img"; edit "$T/linux.img" 'p[:8] = b"NOTAPPLE"'
setup "$T/linux.img"; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "isn't Apple's firmware"
check "nothing written" untouched "$T/linux.img"
done_t

t "OS that fails its checksum refused"
cp "$WIN" "$T/sum.img"
edit "$T/sum.img" 'import struct; o = struct.unpack_from("<I", p, patch.DIR + 12)[0]; p[o + 1000] ^= 1'
setup "$T/sum.img"; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "says so" has "checksum"
check "nothing written" untouched "$T/sum.img"
done_t

if [ "$(basename "$PATCHED")" = Firmware-2.2.3-apps.bin ]; then      # all 4Gs are like that
t "OS stored one sector further on (some iPods)"
cp "$WIN" "$T/shift.img"
edit "$T/shift.img" 'import struct; o, n = patch.os_at(p); p[o + 512:o + 512 + n] = p[o:o + n]; p[o:o + 512] = bytes(512)'
setup "$T/shift.img"; install
check "exit 0" [ "$STATUS" -eq 0 ]
check "treated as original" has "unmodified 2.3"
check "OS patched in place" python3 -c '
import sys, struct; sys.path.insert(0, sys.argv[3]); import ondisk, patch
new, fw = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
a = ondisk.firmware_partition(new)[0] * 512
o, n = struct.unpack_from("<II", fw, patch.DIR + 12)
assert new[a + o + 512:a + o + 512 + n] == fw[o:o + n]
' "$FAKE/rdisk4" "$PATCHED" "$COPY/firmware"
run '1\nflash\n' --restore "$(backup_dir 1)"
check "restore identical" same "$FAKE/rdisk4" "$T/shift.img"
done_t
fi

t "--stock: Apple's own software back, then on a blank partition"
setup "$WIN"; install
check "patched first" verify_patched "$FAKE/rdisk4" "$WIN"
run '1\nflash\n' --stock "$IPSW"
check "exit 0" [ "$STATUS" -eq 0 ]
check "says so" has "Apple's own code will be put back"
check "disk as it was before Apps" same "$FAKE/rdisk4" "$WIN"
check "copies no apps" sh -c '! printf "%s" "$1" | grep -q "Copying the apps"' - "$OUT"
run '1\n' --stock "$IPSW"
check "again: nothing to write" has "Nothing to write"
setup "$T/blank.img"; run '1\nflash\n' --stock "$IPSW"
check "blank: exit 0" [ "$STATUS" -eq 0 ]
check "blank: exactly Apple's file, nothing else touched" python3 -c '
import sys; sys.path.insert(0, sys.argv[4]); import ondisk, patch
new, old = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read(); fw = patch.stock(sys.argv[3])
a = ondisk.firmware_partition(old)[0] * 512
assert new == old[:a] + fw + old[a + len(fw):]
' "$FAKE/rdisk4" "$T/blank.img" "$IPSW" "$COPY/firmware"
check "blank: charger" has "charger ready"
done_t

t "wrong firmware file writes nothing"
setup "$WIN"; echo junk >"$T/bad.ipsw"; run '1\nflash\n' "$T/bad.ipsw"
check "non-zero" [ "$STATUS" -ne 0 ]
check "nothing written" untouched "$WIN"
run '1\n' "$T/nothing here.ipsw"
check "missing file refused" has "No firmware file"
done_t

t "volume doesn't mount: told to copy by hand"
setup "$WIN"; FAULT=nomount; install
check "non-zero" [ "$STATUS" -ne 0 ]
check "firmware written" verify_patched "$FAKE/rdisk4" "$WIN"
check "by hand" has "didn't mount"
check "restore command" has "--restore"
check "not ejected" sh -c '! grep -q ^eject "$1"' - "$FAKE/log"
done_t

if [ -n "$OTHER" ]; then
    t "firmware for another model: refused"
    setup "$WIN"; run '1\nflash\n' "$OTHER"
    check "non-zero" [ "$STATUS" -ne 0 ]
    check "says why" has "for another model"
    check "nothing written" untouched "$WIN"
    done_t
fi

echo
echo "$PASSES passed, $FAILS failed"
[ "$FAILS" -eq 0 ]
