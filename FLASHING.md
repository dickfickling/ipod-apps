# Putting it on a real iPod

For a third-generation iPod, from a Mac. `flash.sh` has never run on a real iPod or a real
Mac: it has only been tested on disk image files, on Linux. Expect rough edges, and be
ready to restore.

## Before you start

- Copy off anything on the iPod you can't replace. The backup made here covers the
  firmware, not your music or files.
- Charge the iPod. A 3G does not charge over USB.
- Have your own `iPod_2.2.3.ipsw`, and python3 (`xcode-select --install`).
- A FireWire charger is needed if the iPod has another software version or a blank
  firmware partition.
- A blank SD card (in place of the hard drive) must be partitioned first:
  see [this guide](https://gist.github.com/VinDuv/7aaf08e41b8b6f09ab1d2b7466731569).

## Running it

Put the iPod in disk mode: hold Menu and Play until the Apple logo, then immediately hold
Previous and Next. Connect it, then:

    ./flash.sh ~/Downloads/iPod_2.2.3.ipsw

Don't use `sudo` yourself; the script asks for your password. If macOS says "Operation not
permitted", turn on your terminal app in System Settings > Privacy & Security > Full Disk
Access, then reopen it.

## What it does

1. Lists only the disks laid out like an iPod's. You pick one by number.
2. Backs up the partition map and firmware partition to `ipod-backups/<date-time>-<disk>/`,
   reads them a second time to compare, and saves a checksum.
3. Works out what has to change. On unmodified 2.3 that is only part of the firmware. With
   another version or a blank partition the whole firmware is written, and the iPod runs
   Apple's updater at its next start.
4. Shows the disk and the amount, and writes only if you type `flash`.
5. Reads everything back and compares every byte.
6. Copies `ipod/Apps` to the iPod, keeping saved games, and ejects it.

Then unplug it and hold Menu and Play until the Apple logo.

## Restoring

With the iPod in disk mode:

    ./flash.sh --restore ipod-backups/<folder>

Use the folder from your first install: `about.txt` in each says when and from which disk.
Later runs back up whatever is there then, including these changes. Restoring leaves the
`Apps` folder on the iPod; Apple's software ignores it. Keep a copy of the backup somewhere
else too.

## If it won't start

Disk mode should still work, because it doesn't load from the disk (not tried here): hold
Menu and Play, then immediately Previous and Next. Then restore. If the script reports a bad write,
don't restart the iPod; run the command it prints first.

## Not tried

- Any real iPod or Mac, including macOS's bash, `diskutil` and raw disk access.
- Whether the changed firmware boots on real hardware, or Apple's updater runs after a
  whole-firmware write.
- SD card replacements for the hard drive.

The tests: `tests/flash_test.sh iPod_2.2.3.ipsw windows.img mac.img`.
