#!/bin/bash
# Set up a blank SD card or flash drive to replace the hard drive of your own third- or
# fourth-generation iPod or iPod mini. ERASES THE WHOLE DISK you pick. See FLASHING.md.
#
#   ./partition.sh
#
# For macOS (bash 3.2). Writes the partition map, blanks the firmware partition and formats
# the data partition. It does not put firmware on the card: run ./flash.sh for that.
# After https://gist.github.com/VinDuv/7aaf08e41b8b6f09ab1d2b7466731569
set -u -o pipefail

RAW=${IPOD_RAW:-/dev/r}          # raw device prefix; the tests point this at image files
HERE=$(cd "$(dirname "$0")" && pwd) || exit 1
ONDISK=$HERE/firmware/ondisk.py
BLANKDISK=$HERE/firmware/blankdisk.py
MIN_SECTORS=1953125              # 1 GB
MAX_SECTORS=268435456            # 2^28: all that 28-bit disk addresses reach, 137 GB. Only the 3G stops there
MOST_SECTORS=4294967295          # the partition map counts in 32 bits

say() { printf '%s\n' "$*"; }
die() { printf '\n%s\n' "$*" >&2; exit 1; }

# value of one "Name:   value" line from diskutil info
info_of() { diskutil info "$1" 2>/dev/null | sed -n "s|^ *$2: *||p" | head -n 1; }
info() { info_of "/dev/$1" "$2"; }

slices() {
    diskutil list "/dev/$1" 2>/dev/null | awk -v d="$1" '$NF ~ ("^" d "s[0-9]+$") { print $NF }'
}

# whole disks of one kind ("physical" or "synthesized")
whole_disks() {
    diskutil list 2>/dev/null | sed -n "s|^/dev/\(disk[0-9][0-9]*\) (.*$1.*):.*\$|\1|p"
}

# the partitions an APFS container is stored on
stores_of() {
    diskutil list "/dev/$1" 2>/dev/null |
        awk '/Physical Store/ || (NF == 1 && $1 ~ /^disk[0-9]+s[0-9]+$/) {
                 for (i = 1; i <= NF; i++) { w = $i; sub(/,$/, "", w)
                     if (w ~ /^disk[0-9]+s[0-9]+$/) print w } }'
}

# APFS containers stored on a disk: their volumes are listed under another disk number
containers_on() {
    local c s
    for c in $(whole_disks synthesized); do
        for s in $(stores_of "$c"); do
            [ "${s%s[0-9]*}" != "$1" ] || { say "$c"; break; }
        done
    done
}

# Sets STARTUP to the disks macOS is running from. Stops if that can't be worked out.
find_startup() {
    local root stores s
    root=$(info_of / "Part of Whole")
    [ -n "$root" ] || die "Can't tell which disk this Mac started from, so no disk is safe to offer.
$STATE"
    stores="$(info_of / "APFS Physical Store") $(stores_of "$root")"
    STARTUP=" $root "
    for s in $stores; do STARTUP="$STARTUP${s%s[0-9]*} "; done
    case " $(whole_disks physical | tr '\n' ' ') " in
        *" $root "*) ;;
        *) [ "$STARTUP" != " $root " ] ||
               die "Can't tell which drive holds this Mac's startup disk, so no disk is safe to offer.
$STATE" ;;
    esac
}

# May this whole, physical disk be offered? External or removable, and not the startup disk.
allowed() {
    local s
    case $STARTUP in *" $1 "*) return 1 ;; esac
    [ "$(info "$1" "Virtual")" != Yes ] || return 1
    [ "$(info "$1" "Protocol")" != "Disk Image" ] || return 1
    for s in $(slices "$1"); do
        [ "$(info "$s" "Mount Point")" != / ] || return 1
    done
    [ "$(info "$1" "Device Location")" != External ] || return 0
    case $(info "$1" "Removable Media") in Removable|Yes) return 0 ;; esac
    return 1
}

volume_names() {
    local d s name all=""
    for d in "$1" $(containers_on "$1"); do
        for s in $(slices "$d"); do
            name=$(info "$s" "Volume Name")
            case $name in ""|Not\ applicable*) continue ;; esac
            all="$all${all:+, }$name"
        done
    done
    say "${all:-(none)}"
}

disk_size() {
    local size
    size=$(info "$1" "Disk Size")
    [ -n "$size" ] || size=$(info "$1" "Total Size")
    size=${size%% (*}
    say "${size:-unknown size}"
}

# exact size in 512-byte sectors, or nothing
disk_sectors() {
    local size
    size=$(info "$1" "Disk Size")
    [ -n "$size" ] || size=$(info "$1" "Total Size")
    printf '%s\n' "$size" | sed -n 's|.*(exactly \([1-9][0-9]*\) 512-Byte-Units).*|\1|p'
}

describe() {
    say "/dev/$1  $(info "$1" "Device / Media Name")  $(disk_size "$1"), $(info "$1" "Protocol")"
}

disk_mode() {
    say "       4G or mini:  hold Menu and Select until the Apple logo, then at once Select and Play."
    say "       3G:          hold Menu and Play until the Apple logo, then at once Previous and Next."
}

permission_hint() {
    if grep -q "Operation not permitted" "$WORK/err" 2>/dev/null; then
        say "macOS blocked access to the disk. In System Settings > Privacy & Security >"
        say "Full Disk Access, turn on your terminal app, then quit it, reopen it and run this again."
    fi
}

# read_at DISK START SECTORS OUT: copy part of the raw disk into a file you own
read_at() {
    local raw=$RAW$1 start=$2 sectors=$3 out=$4 full rest
    : >"$out" || return 1
    : >"$WORK/err"
    if [ "$start" -eq 0 ]; then
        full=$((sectors / 2048))
        rest=$((sectors % 2048))
        if [ "$full" -gt 0 ]; then
            sudo dd if="$raw" bs=1048576 count="$full" 2>"$WORK/err" >>"$out" || return 1
        fi
        if [ "$rest" -gt 0 ]; then
            sudo dd if="$raw" bs=512 skip=$((full * 2048)) count="$rest" 2>"$WORK/err" >>"$out" || return 1
        fi
    else
        sudo dd if="$raw" bs=512 skip="$start" count="$sectors" 2>"$WORK/err" >>"$out" || return 1
    fi
    [ $(($(wc -c <"$out"))) -eq $((sectors * 512)) ]
}

unmount_disk() {
    diskutil unmountDisk "/dev/$1" >"$WORK/err" 2>&1
}

# write_at DISK FILE BLOCK_SIZE SEEK: copy a file onto the raw disk.
# macOS mounts a disk again as soon as something has written to it, and then refuses the next write.
write_at() {
    local tries=0
    while :; do
        unmount_disk "$1"
        sudo dd if="$2" of="$RAW$1" bs="$3" seek="$4" conv=notrunc 2>"$WORK/err" && return 0
        grep -q "Resource busy" "$WORK/err" || return 1
        tries=$((tries + 1))
        [ "$tries" -lt 5 ] || return 1
        sleep 1
    done
}

# pick_disk PROMPT: list the disks that may be used and set DISK to the one chosen, or to ""
pick_disk() {
    local d list="" count=0 i answer
    find_startup
    for d in $(whole_disks physical); do
        allowed "$d" || continue
        count=$((count + 1))
        list="$list $d"
        say ""
        say "  $count) $(describe "$d")"
        diskutil list "/dev/$d" 2>/dev/null | sed -n '/^\/dev\//!s/^./       &/p'
        say "     volumes: $(volume_names "$d")"
    done
    DISK=""
    [ "$count" -gt 0 ] || return 0
    say ""
    printf '%s' "$1"
    read -r answer || answer=""
    i=0
    for d in $list; do
        i=$((i + 1))
        [ "$answer" = "$i" ] && DISK=$d
    done
    return 0
}

# Is slice 2 and slice 3 of the disk, as macOS sees them, what was just written?
slices_ready() {
    [ "$(info "$1s2" "Partition Type")" = Apple_MDFW ] &&
    [ "$(disk_sectors "$1s2")" = "$FW_COUNT" ] &&
    [ "$(info "$1s3" "Partition Type")" = Apple_HFS ] &&
    [ "$(disk_sectors "$1s3")" = "$DATA_COUNT" ]
}

wait_for_slices() {
    local n=0
    while ! slices_ready "$1"; do
        n=$((n + 1))
        [ "$n" -lt 10 ] || return 1
        sleep 1
    done
}

# Does the disk still hold exactly what was written, and nothing formatted yet?
holds_ours() {
    [ "$(disk_sectors "$1")" = "$SECTORS" ] &&
    read_at "$1" 0 "$START_COUNT" "$WORK/back.start" &&
    cmp -s "$WORK/back.start" "$WORK/new.start" &&
    read_at "$1" "$END_SEEK" "$END_COUNT" "$WORK/back.end" &&
    cmp -s "$WORK/back.end" "$WORK/new.end"
}

field() { printf '%s\n' "$1" | sed -n "s/^$2=//p"; }

interrupted() {
    trap - INT TERM HUP
    printf '\n\nInterrupted. %s\n' "$STATE"
    exit 130
}

cleanup() {
    # if nothing was written, put the disk back the way it was found
    [ -z "$REMOUNT" ] || diskutil mountDisk "/dev/$REMOUNT" >/dev/null 2>&1
    rm -rf "$WORK"
}

# ---------------------------------------------------------------------------

[ $# -eq 0 ] || die "Usage: ./partition.sh"
[ -z "${SUDO_USER-}" ] || die "Run this without sudo. It asks for your password when it needs it."
command -v diskutil >/dev/null 2>&1 || die "diskutil not found. This script is for macOS."
command -v newfs_hfs >/dev/null 2>&1 || die "newfs_hfs not found. This script is for macOS."
python3 -c '' >/dev/null 2>&1 || die "python3 is needed. Install it with: xcode-select --install"

WORK=$(mktemp -d) || die "Couldn't make a temporary folder."
REMOUNT=""
STATE="Nothing was written."     # what to tell the user about the disk if this stops here
trap cleanup EXIT

say "This sets up a blank SD card or flash drive as the disk of an iPod: a third or fourth"
say "generation, or a mini."
say "It ERASES the whole disk you pick. Have the card in a reader, or already in the iPod"
say "in disk mode, and unplug other external disks to be safe."
say "Your password is needed to read and write the disk."
say ""
sudo -v || die "sudo failed. Nothing was written."

pick_disk "Number of the disk to erase (anything else stops): "
[ -n "$DISK" ] || die "No disk chosen. Nothing was written.
Only external disks and removable cards are listed, never the startup disk."

SECTORS=$(disk_sectors "$DISK")
[ -n "$SECTORS" ] || die "Couldn't read the exact size of /dev/$DISK. Nothing was written."
[ "$(info "$DISK" "Device Block Size")" = "512 Bytes" ] ||
    die "/dev/$DISK doesn't report 512-byte blocks, which this needs. Nothing was written."
[ "$SECTORS" -ge "$MIN_SECTORS" ] ||
    die "/dev/$DISK is smaller than 1 GB. Nothing was written."
[ "$SECTORS" -le "$MOST_SECTORS" ] || die "/dev/$DISK is over 2 TB, which is too big. Nothing was written."
if [ "$SECTORS" -gt "$MAX_SECTORS" ]; then
    say ""
    say "/dev/$DISK is over 137 GB. A mini or a fourth-generation iPod can use all of it. A third-"
    say "generation iPod (four buttons in a row above the wheel) can't, and would damage its own files."
    printf 'Type "mini" or "4g" if that is what this card is for, anything else to stop: '
    read -r answer || answer=""
    case $answer in
        [Mm][Ii][Nn][Ii]|4[Gg]) ;;
        *) die "/dev/$DISK is too big for a third-generation iPod, which reaches only the first 137 GB
of a disk (28-bit addresses). Use a card of 128 GB or less for that. Nothing was written." ;;
    esac
fi
case $(info "$DISK" "Media Read-Only")$(info "$DISK" "Read-Only Media") in
    *Yes*) die "/dev/$DISK is write-protected (check the card's lock switch). Nothing was written." ;;
esac
NAME=$(info "$DISK" "Device / Media Name")

unmount_disk "$DISK" || { cat "$WORK/err" >&2; die "Couldn't unmount /dev/$DISK. Nothing was written."; }
REMOUNT=$DISK
# An iPod in disk mode says it has one sector more than it does, and may stop answering if that one is
# read. So leave it out: there when the disk's name says iPod, elsewhere if it can't be read.
USABLE=$SECTORS
case $NAME in *[iI][pP]od*) USABLE=$((SECTORS - 1)) ;; esac
picked_end() { read_at "$DISK" $((USABLE - 34)) 34 "$WORK/picked.end"; }
if ! read_at "$DISK" 0 64 "$WORK/picked.start" ||
   { ! picked_end && { [ "$USABLE" -ne "$SECTORS" ] || { USABLE=$((SECTORS - 1)); ! picked_end; }; }; }; then
    cat "$WORK/err" >&2
    permission_hint
    die "Couldn't read /dev/$DISK. Nothing was written."
fi

if python3 "$ONDISK" find "$WORK/picked.start" >/dev/null 2>&1; then
    say ""
    say "*** STOP AND CHECK: /dev/$DISK IS ALREADY LAID OUT AS AN IPOD'S DISK. ***"
    say "It may be a working iPod disk with your music on it. To change only the software,"
    say "you don't need this script: ./flash.sh is all it takes, and keeps your files."
fi

say ""
say "Everything on this disk will be erased:"
say "  $(describe "$DISK")"
say "  volumes: $(volume_names "$DISK")"
say "There is no undo, and no backup is taken."
printf 'Type "erase %s" to go on, anything else to stop: ' "$DISK"
read -r answer || answer=""
[ "$answer" = "erase $DISK" ] || die "Stopped. Nothing was written."

unmount_disk "$DISK" || { cat "$WORK/err" >&2; die "Couldn't unmount /dev/$DISK. Nothing was written."; }
# disk numbers can be reused if something was unplugged while we waited
find_startup
case " $(whole_disks physical | tr '\n' ' ') " in *" $DISK "*) still=1 ;; *) still=0 ;; esac
if [ "$still" -ne 1 ] || ! allowed "$DISK" ||
   [ "$(disk_sectors "$DISK")" != "$SECTORS" ] ||
   [ "$(info "$DISK" "Device / Media Name")" != "$NAME" ] ||
   ! read_at "$DISK" 0 64 "$WORK/now.start" ||
   ! cmp -s "$WORK/now.start" "$WORK/picked.start" ||
   ! read_at "$DISK" $((USABLE - 34)) 34 "$WORK/now.end" ||
   ! cmp -s "$WORK/now.end" "$WORK/picked.end"; then
    REMOUNT=""
    die "/dev/$DISK is no longer the disk you picked. Nothing was written. Run this again."
fi

plan=$(python3 "$BLANKDISK" "$USABLE" "$WORK/new") || die "Nothing was written."
START_COUNT=$(field "$plan" start_count)
END_SEEK=$(field "$plan" end_seek)
END_COUNT=$(field "$plan" end_count)
FW_COUNT=$(field "$plan" fw_sectors)
DATA_COUNT=$(field "$plan" data_sectors)
[ -n "$START_COUNT" ] && [ -n "$END_SEEK" ] && [ -n "$END_COUNT" ] &&
    [ -n "$FW_COUNT" ] && [ -n "$DATA_COUNT" ] ||
    die "Couldn't work out what to write. Nothing was written."

say ""
say "Writing. Don't unplug it..."
STATE="/dev/$DISK is partly written: count its old contents as lost. Run this again."
REMOUNT=""
trap interrupted INT TERM HUP
if ! write_at "$DISK" "$WORK/new.end" 512 "$END_SEEK" ||
   ! write_at "$DISK" "$WORK/new.start" 1048576 0; then
    cat "$WORK/err" >&2
    permission_hint
    die "The write failed. $STATE"
fi
sync
say "Reading it back..."
holds_ours "$DISK" || die "What's on the disk is not what was written. $STATE
If that happens again, try another reader, cable or card."
say "Partition map written and checked."

STATE="/dev/$DISK has the new partition map and a blank firmware partition, but the data
partition is NOT formatted. Its old contents are gone. Run this again."
if ! wait_for_slices "$DISK"; then
    say ""
    say "macOS hasn't noticed the new partitions yet. Disconnect it and connect it again:"
    say "  card in a reader:  unplug the reader, then plug it back in."
    say "  card in the iPod:  unplug the iPod, get it into disk mode again and plug it back in."
    disk_mode
    say "If macOS says the disk isn't readable, click Ignore, NOT Initialize."
    printf 'Press Return when the Mac has it again: '
    read -r answer || die "Stopped. $STATE"
    pick_disk "Number of the same card (anything else stops): "
    [ -n "$DISK" ] || die "No disk chosen. The card has the new partition map and a blank firmware
partition, but the data partition is NOT formatted. Run this again."
    holds_ours "$DISK" || die "/dev/$DISK doesn't hold what was just written, so it was left alone.
The card you set up has its new partition map, but its data partition is NOT formatted.
Run this again."
    STATE="/dev/$DISK has the new partition map and a blank firmware partition, but the data
partition is NOT formatted. Its old contents are gone. Run this again."
    wait_for_slices "$DISK" || die "macOS still doesn't show the new partitions. $STATE"
fi

unmount_disk "$DISK" || { cat "$WORK/err" >&2; die "Couldn't unmount /dev/$DISK. $STATE"; }
holds_ours "$DISK" && slices_ready "$DISK" ||
    die "/dev/$DISK changed while waiting, so nothing was formatted.
The card you set up has its new partition map, but its data partition is NOT formatted.
Run this again."

say ""
say "Formatting the data partition (/dev/${DISK}s3)..."
if ! sudo newfs_hfs -v iPod "$RAW${DISK}s3" >"$WORK/err" 2>&1; then
    cat "$WORK/err" >&2
    permission_hint
    die "Formatting failed. /dev/$DISK has the new partition map and a blank firmware partition,
but its data partition is not usable. Its old contents are gone. Run this again."
fi
sync

STATE="/dev/$DISK is partitioned and formatted, but not checked or ejected."
diskutil mountDisk "/dev/$DISK" >"$WORK/err" 2>&1
n=0
while [ -z "$(info "${DISK}s3" "Mount Point")" ] || [ "$(info "${DISK}s3" "Volume Name")" != iPod ]; do
    n=$((n + 1))
    if [ "$n" -ge 10 ]; then
        cat "$WORK/err" >&2
        die "/dev/$DISK was partitioned and formatted, but the iPod volume didn't mount, so it
isn't confirmed to be usable. Unplug it, plug it in again and look for it in Finder. If it
doesn't appear, run this again."
    fi
    sleep 1
done
say "The iPod volume is there."
trap - INT TERM HUP

if diskutil eject "/dev/$DISK" >"$WORK/err" 2>&1; then
    say "Ejected. You can unplug it."
else
    say "Couldn't eject. Eject it in Finder before unplugging."
fi

say ""
say "The card is ready, but has no software on it yet. Next:"
say "  1. If it was in a reader, put it in the iPod."
say "  2. Charge the iPod, get it into disk mode and connect it to this Mac."
disk_mode
say "  3. Run ./flash.sh with the file for your iPod:"
say "       3rd generation  iPod_2.2.3.ipsw         4th generation   iPod_4.3.1.1.ipsw"
say "       mini, 1st gen   iPod_3.1.4.1.ipsw       mini, 2nd gen    iPod_7.1.4.1.ipsw"
say "     The card is blank, so flash.sh can't check that it's the right one."
say "  4. Have a FireWire charger for the first start: Apple's updater runs."
