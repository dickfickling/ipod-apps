#!/bin/bash
# Put the Apps firmware on your own third-generation iPod, monochrome 4G or iPod mini, or put a backup back. See FLASHING.md.
#
#   ./flash.sh [path/to/iPod_2.2.3.ipsw]          a 3G
#   ./flash.sh path/to/iPod_4.3.1.1.ipsw          a 4G; iPod_10.3.1.1.ipsw is the same
#   ./flash.sh path/to/iPod_3.1.4.1.ipsw          a first iPod mini; iPod_6.1.4.1.ipsw is the same
#   ./flash.sh path/to/iPod_7.1.4.1.ipsw          a second iPod mini
#   ./flash.sh --stock path/to/the.ipsw           Apple's own software, without Apps
#   ./flash.sh --restore ipod-backups/<folder>
#
# For macOS (bash 3.2). Writes only inside the firmware partition of the disk you pick.
set -u -o pipefail

RAW=${IPOD_RAW:-/dev/r}          # raw device prefix; the tests point this at image files
HERE=$(cd "$(dirname "$0")" && pwd) || exit 1
ONDISK=$HERE/firmware/ondisk.py
BACKUPS=$HERE/ipod-backups

say() { printf '%s\n' "$*"; }
die() { printf '\n%s\n' "$*" >&2; exit 1; }

usage() {
    say "Usage: ./flash.sh [path/to/iPod_2.2.3.ipsw]        a 3G"
    say "       ./flash.sh path/to/iPod_4.3.1.1.ipsw        a monochrome 4G"
    say "       ./flash.sh path/to/iPod_3.1.4.1.ipsw        a first iPod mini"
    say "       ./flash.sh path/to/iPod_7.1.4.1.ipsw        a second iPod mini"
    say "       ./flash.sh --stock path/to/the.ipsw         Apple's own software, without Apps"
    say "       ./flash.sh --restore ipod-backups/<folder>"
    exit 1
}

# value of one "Name:   value" line from diskutil info
info() { diskutil info "/dev/$1" 2>/dev/null | sed -n "s|^ *$2: *||p" | head -n 1; }

slices() {
    diskutil list "/dev/$1" 2>/dev/null | awk -v d="$1" '$NF ~ ("^" d "s[0-9]+$") { print $NF }'
}

volume_names() {
    local s name all=""
    for s in $(slices "$1"); do
        name=$(info "$s" "Volume Name")
        case $name in ""|Not\ applicable*) continue ;; esac
        all="$all${all:+, }$name"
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

permission_hint() {
    if grep -q "Operation not permitted" "$WORK/err" 2>/dev/null; then
        say "macOS blocked access to the disk. In System Settings > Privacy & Security >"
        say "Full Disk Access, turn on your terminal app, then quit it, reopen it and run this again."
    fi
}

# read_disk DISK SECTORS OUT: copy the start of the raw disk into a file you own
read_disk() {
    local raw=$RAW$1 sectors=$2 out=$3 full rest
    full=$((sectors / 2048))
    rest=$((sectors % 2048))
    : >"$out" || return 1
    : >"$WORK/err"
    if [ "$full" -gt 0 ]; then
        sudo dd if="$raw" bs=1048576 count="$full" 2>"$WORK/err" >>"$out" || return 1
    fi
    if [ "$rest" -gt 0 ]; then
        sudo dd if="$raw" bs=512 skip=$((full * 2048)) count="$rest" 2>"$WORK/err" >>"$out" || return 1
    fi
    [ $(($(wc -c <"$out"))) -eq $((sectors * 512)) ]
}

unmount_disk() {
    diskutil unmountDisk "/dev/$1" >"$WORK/err" 2>&1
}

sha_of() { shasum -a 256 "$1" | awk '{ print $1 }'; }

# the value of name=value in ondisk.py's output
field() { printf '%s\n' "$1" | sed -n "s/^$2=//p"; }

restore_command() { printf '%q --restore %q\n' "$HERE/flash.sh" "$1"; }

find_ipod() {
    local d out list="" count=0 i answer blocked=0
    say "Looking for the iPod..."
    for d in $(diskutil list | sed -n 's|^/dev/\(disk[0-9][0-9]*\) (.*physical.*):.*$|\1|p'); do
        if ! read_disk "$d" 64 "$WORK/head"; then
            grep -q "Operation not permitted" "$WORK/err" 2>/dev/null && blocked=1
            continue
        fi
        out=$(python3 "$ONDISK" find "$WORK/head" 2>/dev/null) || continue
        count=$((count + 1))
        list="$list $d"
        say ""
        say "  $count) /dev/$d  $(info "$d" "Device / Media Name")  $(disk_size "$d")"
        say "     $(field "$out" format)-formatted, volumes: $(volume_names "$d")"
    done
    if [ "$count" -eq 0 ]; then
        [ "$blocked" -eq 0 ] || { echo "Operation not permitted" >"$WORK/err"; permission_hint; }
        die "No iPod found. Is it in disk mode and plugged in? Nothing was changed."
    fi
    say ""
    printf 'Number of your iPod (anything else stops): '
    read -r answer || answer=""
    i=0
    DISK=""
    for d in $list; do
        i=$((i + 1))
        [ "$answer" = "$i" ] && DISK=$d
    done
    [ -n "$DISK" ] || die "Stopped. Nothing was changed."
    out=""
    read_disk "$DISK" 64 "$WORK/head" && out=$(python3 "$ONDISK" find "$WORK/head")
    [ -n "$out" ] || die "Couldn't read /dev/$DISK again. Nothing was changed."
    SECTORS=$(field "$out" sectors)
    FORMAT=$(field "$out" format)
}

back_up() {
    local base n=1
    unmount_disk "$DISK" || { cat "$WORK/err" >&2; die "Couldn't unmount /dev/$DISK. Nothing was changed."; }
    base=$BACKUPS/$(date +%Y-%m-%d-%H%M%S)-$DISK
    BACKUP=$base
    mkdir -p "$BACKUPS" || die "Couldn't create $BACKUPS. Nothing was changed."
    while ! mkdir "$BACKUP" 2>/dev/null; do
        n=$((n + 1))
        [ "$n" -le 20 ] || die "Couldn't create a backup folder in $BACKUPS. Nothing was changed."
        BACKUP=$base-$n
    done
    say ""
    say "Backing up $((SECTORS * 512)) bytes to $BACKUP"
    read_disk "$DISK" "$SECTORS" "$BACKUP/start-of-disk.img" || {
        permission_hint
        rm -f "$BACKUP/start-of-disk.img"; rmdir "$BACKUP"
        die "Couldn't read the disk. Nothing was changed."
    }
    say "Reading it again to check..."
    if ! read_disk "$DISK" "$SECTORS" "$WORK/second" || ! cmp -s "$BACKUP/start-of-disk.img" "$WORK/second"; then
        rm -f "$BACKUP/start-of-disk.img"; rmdir "$BACKUP"
        die "Two reads of the disk don't match, so it can't be backed up reliably.
Try another cable or port. Nothing was changed."
    fi
    {
        say "Taken:   $(date)"
        say "Disk:    /dev/$DISK  $(info "$DISK" "Device / Media Name")  $(disk_size "$DISK")"
        say "Format:  $FORMAT"
        say "Volumes: $(volume_names "$DISK")"
        say "Holds:   the first $SECTORS sectors (partition map and firmware partition)"
    } >"$BACKUP/about.txt" || die "Couldn't write the backup note. Nothing was changed."
    (cd "$BACKUP" && shasum -a 256 start-of-disk.img >start-of-disk.img.sha256) ||
        die "Couldn't save the backup's checksum. Nothing was changed."
    say "Backup checked."
}

check_backup() {
    local saved
    [ -f "$1/start-of-disk.img" ] && [ -f "$1/start-of-disk.img.sha256" ] ||
        die "$1 is not a complete backup folder. Nothing was changed."
    saved=$(awk 'NR == 1 { print $1 }' "$1/start-of-disk.img.sha256")
    [ -n "$saved" ] && [ "$saved" = "$(sha_of "$1/start-of-disk.img")" ] ||
        die "The backup in $1 is damaged: its checksum doesn't match. Nothing was changed."
}

interrupted() {
    trap - INT TERM HUP
    printf '\n\nInterrupted while writing. The firmware may be half written.\n'
    printf 'Leave the iPod in disk mode and run:\n\n    '
    restore_command "$UNDO"
    printf '\n(If it is unplugged, see FLASHING.md for how to get disk mode back.)\n'
    exit 130
}

# write_and_check SEEK COUNT: write $WORK/plan.piece and compare the disk with $WORK/plan.want
write_and_check() {
    local seek=$1 count=$2 answer status=0

    say ""
    say "About to write to /dev/$DISK  ($(info "$DISK" "Device / Media Name"), $(disk_size "$DISK"))"
    say "  volumes: $(volume_names "$DISK")"
    say "  $((count * 512)) bytes ($count sectors), starting at sector $seek, in the firmware partition."
    printf 'Type flash to write, anything else to stop: '
    read -r answer || answer=""
    [ "$answer" = flash ] || die "Stopped. Nothing was changed."

    unmount_disk "$DISK" || { cat "$WORK/err" >&2; die "Couldn't unmount /dev/$DISK. Nothing was changed."; }
    # disk numbers can be reused if something was unplugged while we waited
    read_disk "$DISK" "$SECTORS" "$WORK/now" && cmp -s "$WORK/now" "$CURRENT" ||
        die "/dev/$DISK is no longer what was backed up. Nothing was changed. Run this again."

    say "Writing. Don't unplug the iPod..."
    trap interrupted INT TERM HUP
    sudo dd if="$WORK/plan.piece" of="$RAW$DISK" bs=512 seek="$seek" conv=notrunc 2>"$WORK/err" || status=$?
    sync
    if [ "$status" -ne 0 ]; then
        cat "$WORK/err" >&2
        permission_hint
    fi

    say "Reading it back..."
    if ! read_disk "$DISK" "$SECTORS" "$WORK/after"; then
        say ""
        say "Couldn't read the disk back, so the write is unchecked. Reconnect the iPod in disk mode and run:"
        say ""
        say "    $(restore_command "$UNDO")"
        exit 1
    fi
    trap - INT TERM HUP
    if cmp -s "$WORK/after" "$WORK/plan.want"; then
        say "Written and checked: every byte matches."
    elif cmp -s "$WORK/after" "$CURRENT"; then
        die "The write failed. The iPod is exactly as before."
    else
        say ""
        say "The write went wrong: the disk has changed, but not to what was intended."
        say "Don't restart the iPod. Leave it in disk mode and run:"
        say ""
        say "    $(restore_command "$UNDO")"
        exit 1
    fi
}

find_volume() {
    local s m first=""
    for s in $(slices "$DISK"); do
        m=$(info "$s" "Mount Point")
        [ -n "$m" ] && [ -d "$m" ] || continue
        if [ -d "$m/iPod_Control" ]; then
            say "$m"
            return 0
        fi
        first=${first:-$m}
    done
    [ -n "$first" ] && say "$first"
}

# Copies file by file with cat, so no ._ files; leaves anything already there, saves included
copy_apps() {
    local vol=$1
    (
        cd "$HERE/$FILES" || exit 1
        find Apps -type d ! -name '._*' ! -path 'Apps/Data*' | while IFS= read -r f; do
            mkdir -p "$vol/$f" || exit 1
            rm -f "$vol/$(dirname "$f")/._$(basename "$f")"
        done || exit 1
        find Apps -type f ! -name '._*' ! -name .DS_Store ! -path 'Apps/Data/*' | while IFS= read -r f; do
            cat "$f" >"$vol/$f" || exit 1
            rm -f "$vol/$(dirname "$f")/._$(basename "$f")"
            cmp -s "$f" "$vol/$f" || exit 1
        done
    )
}

install_apps() {
    local vol=""
    say ""
    say "Copying the apps..."
    if diskutil mountDisk "/dev/$DISK" >"$WORK/err" 2>&1; then
        vol=$(find_volume)
    fi
    if [ -z "$vol" ]; then
        say "The iPod's volume didn't mount. The firmware is in place; copy this folder to the"
        say "top level of the iPod yourself, then eject it:"
        say "    $HERE/$FILES/Apps"
        return 1
    fi
    if ! copy_apps "$vol"; then
        say "Copying to $vol failed. The firmware is in place; copy this folder to the top level"
        say "of the iPod yourself, then eject it:"
        say "    $HERE/$FILES/Apps"
        return 1
    fi
    sync
    say "Apps copied to $vol and checked."
}

eject_disk() {
    if diskutil eject "/dev/$DISK" >"$WORK/err" 2>&1; then
        say "Ejected. You can unplug it."
    else
        say "Couldn't eject. Eject it in Finder before unplugging."
    fi
}

# ---------------------------------------------------------------------------

MODE=install
PLAN=plan                        # or stock: Apple's software as it is
IPSW=$HOME/Downloads/iPod_2.2.3.ipsw
FROM=""
case ${1-} in
    --restore) [ $# -eq 2 ] || usage; MODE=restore; FROM=${2%/} ;;
    --stock) [ $# -eq 2 ] || usage; PLAN=stock; IPSW=$2 ;;
    -*) usage ;;
    "") [ $# -eq 0 ] || usage ;;
    *) [ $# -eq 1 ] || usage; IPSW=$1 ;;
esac

[ -z "${SUDO_USER-}" ] || die "Run this without sudo. It asks for your password when it needs it."
command -v diskutil >/dev/null 2>&1 || die "diskutil not found. This script is for macOS."
python3 -c '' >/dev/null 2>&1 || die "python3 is needed. Install it with: xcode-select --install"
command -v shasum >/dev/null 2>&1 || die "shasum not found."
if [ "$MODE" = install ]; then
    [ -f "$IPSW" ] || die "No firmware file at $IPSW. Give the path to your iPod_2.2.3.ipsw, or for another model its own: see FLASHING.md."
    [ -d "$HERE/ipod/Apps" ] && [ -d "$HERE/mini/Apps" ] || die "The Apps folders are missing from $HERE."
else
    check_backup "$FROM"
    FROM=$(cd "$FROM" && pwd) || die "Couldn't open the backup folder."
fi

WORK=$(mktemp -d) || die "Couldn't make a temporary folder."
trap 'rm -rf "$WORK"' EXIT

say "Charge the iPod first: a 3G does not charge over USB."
say "Disk mode, 3G:   hold Menu and Play until the Apple logo, then immediately hold Previous and Next."
say "     4G and mini: hold Menu and Select until the Apple logo, then immediately hold Select and Play."
say "Connect it to this Mac. Your password is needed to read and write the disk."
say ""
sudo -v || die "sudo failed. Nothing was changed."

find_ipod
back_up
CURRENT=$BACKUP/start-of-disk.img

if [ "$MODE" = install ]; then
    UNDO=$BACKUP
    plan=$(python3 "$ONDISK" "$PLAN" "$CURRENT" "$IPSW" "$WORK/plan") || die "Nothing was changed."
    how=$(field "$plan" how)
    model=$(field "$plan" model)
    FILES=ipod
    case $model in
        3G) software=2.3 ;;
        4G) software=3.1.1 ;;
        mini*)
            software=1.4.1 FILES=mini
            [ "$model" = mini1 ] && model="first iPod mini" || model="second iPod mini" ;;
        *) die "Unexpected model. Nothing was changed." ;;
    esac
else
    UNDO=$FROM
    plan=$(python3 "$ONDISK" undo "$CURRENT" "$FROM/start-of-disk.img" "$WORK/plan") ||
        die "Nothing was changed."
    how=restore
    say "Before this restore." >>"$BACKUP/about.txt"
fi
seek=$(field "$plan" seek)
count=$(field "$plan" count)
[ -n "$seek" ] && [ -n "$count" ] || die "Couldn't work out what to write. Nothing was changed."

say ""
case $how in
    original) if [ "$PLAN" = stock ]; then
                  say "This iPod has Apple's unmodified $software already."
              else
                  say "This iPod has Apple's unmodified $software. Only the changed part of it will be written."
              fi ;;
    changed)  if [ "$PLAN" = stock ]; then
                  say "This iPod has $software with changes. Apple's own code will be put back over them."
              else
              say "This iPod has $software with other changes already, perhaps an earlier version of these."
              say "The backup just taken includes them: it is not untouched Apple firmware."
              fi ;;
    other|blank)
        if [ "$how" = other ]; then
            say "This $model has a different software version."
        else
            say "The firmware partition is blank, so there is no telling which model this is."
            say "The firmware file is for a $model. Stop here if yours is anything else."
        fi
        say "The whole firmware will be written, and at the next start the iPod runs Apple's own"
        say "updater. Have a charger ready (for a 3G, a FireWire one)." ;;
    restore)
        say "Restoring from $FROM, which says:"
        sed 's/^/    /' "$FROM/about.txt" 2>/dev/null ;;
    *) die "Unexpected plan. Nothing was changed." ;;
esac

if [ "$count" -eq 0 ]; then
    if [ "$PLAN" = stock ]; then
        say "Nothing to write."
    elif [ "$MODE" = install ]; then
        say "The firmware is already installed. Nothing to write."
    else
        say "The iPod already matches that backup. Nothing to write."
    fi
else
    write_and_check "$seek" "$count"
fi

result=0
if [ "$MODE" = install ] && [ "$PLAN" = plan ]; then
    install_apps || result=1
fi
[ "$result" -ne 0 ] || eject_disk

say ""
say "To restart the iPod: unplug it, then hold Menu and Play until the Apple logo (4G and mini: Menu and Select)."
case $how in other|blank) say "Then connect the charger and let Apple's updater finish." ;; esac
if [ "$MODE" = install ]; then
    if [ "$count" -ne 0 ]; then
        say "To undo this:"
        say "    $(restore_command "$BACKUP")"
    else
        [ "$PLAN" = stock ] || say "To undo the firmware, restore the backup taken when you first installed it."
    fi
fi
if [ "$MODE" = restore ] || [ "$PLAN" = stock ]; then
    say "The Apps folder on the iPod was left alone; Apple's software ignores it."
fi
say "If it won't start, disk mode should still work: see above."
exit "$result"
