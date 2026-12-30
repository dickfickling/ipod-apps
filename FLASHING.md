# Putting it on a real iPod

For a third-generation iPod, a monochrome fourth-generation one or an iPod mini, from a Mac. **Nobody has put this on a real 4G
or mini yet**: there it has only run in an emulator, and `flash.sh` on images of disks.
 `flash.sh` has worked on one real iPod: a 15 GB 3G,
Mac-formatted, with unmodified 2.3. Other cases have only been tested on disk image files, on
Linux, so be ready to restore.

## Before you start

- Copy off anything on the iPod you can't replace. The backup made here covers the
  firmware, not your music or files.
- Charge the iPod. A 3G does not charge over USB.
- Have your own `iPod_2.2.3.ipsw`, and python3 (`xcode-select --install`).
- A FireWire charger is needed if the iPod has another software version or a blank
  firmware partition.
- A blank SD card (in place of the hard drive) must be partitioned first: see below.

## A new SD card

**`partition.sh` erases the whole card. There is no undo and it takes no backup. It has
never run on a real Mac or iPod**: only on disk image files, on Linux.

It is a scripted version of
[VinDuv's partitioning guide](https://gist.github.com/VinDuv/7aaf08e41b8b6f09ab1d2b7466731569).
Put the card (or flash drive) in a reader, or connect the iPod in disk mode with the card
already in it, then:

    ./partition.sh

1. Lists external disks and removable cards, never the startup disk. You pick one by
   number. It must be at least 1 GB. Over 137 GB it asks which iPod the card is for: a mini or a 4G can
   use all of it, but a 3G is widely reported to reach no further than that, so use 128 GB or less in one.
2. Warns you if the disk is already laid out as an iPod's, and writes only if you type
   `erase diskN`, with that disk's number.
3. Writes an Apple partition map and a blank 40 MB firmware partition, and compares every
   byte written.
4. If macOS doesn't notice the new partitions, asks you to reconnect. With the card in the
   iPod, unplug it and get it back into disk mode.
5. Formats the rest as HFS+ (not journaled), named `iPod`, and ejects.

The card then has no software on it. Run `flash.sh`, below, which writes the whole firmware.
If `partition.sh` stops part way, run it again; it may then warn that the disk is already
laid out as an iPod's, because of the first run.

It differs from the guide in using no `pdisk` (the bytes come from `firmware/blankdisk.py`,
following [Apple's pdisk source](https://github.com/apple-oss-distributions/pdisk)), in a
40 MB firmware partition rather than one the size of the firmware file, and in leaving the
firmware to `flash.sh`.

## Running it

Put the iPod in disk mode: hold Menu and Play until the Apple logo, then immediately hold
Previous and Next. Connect it, then:

    ./flash.sh ~/Downloads/iPod_2.2.3.ipsw

For a **4G** the buttons are Menu and Select until the Apple logo, then Select and Play, and the file is `iPod_4.3.1.1.ipsw` or
`iPod_10.3.1.1.ipsw`, which are the same inside. The script refuses a file for another model. If the firmware partition is
blank it can't tell which model it is, so check. Restart a 4G with Menu and Select.

An **iPod mini** has the same buttons as a 4G. The file is `iPod_3.1.4.1.ipsw` for the first one (`iPod_6.1.4.1.ipsw`, for HP's, is the
same inside) and `iPod_7.1.4.1.ipsw` for the second, which has its capacity engraved on the back and wheel labels in the colour of the
case. If you copy the apps yourself, a mini needs `mini/Apps` and not `ipod/Apps`: those are for the bigger screen.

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
6. Copies `ipod/Apps`, or `mini/Apps` for a mini, to the iPod, keeping saved games, and ejects it.

Then unplug it and hold Menu and Play until the Apple logo (4G and mini: Menu and Select).

## Restoring

With the iPod in disk mode:

    ./flash.sh --restore ipod-backups/<folder>

Use the folder from your first install: `about.txt` in each says when and from which disk.
Later runs back up whatever is there then, including these changes. Restoring leaves the
`Apps` folder on the iPod; Apple's software ignores it. Keep a copy of the backup somewhere
else too.

## Apple's software, as it was

Without a backup, or on a card that never had Apple's software, with the iPod in disk mode:

    ./flash.sh --stock path/to/the.ipsw

It writes that file unchanged, and leaves music and the `Apps` folder alone.

## If it won't start

Disk mode should still work, because it doesn't load from the disk (not tried here): hold
Menu and Play, then immediately Previous and Next. Then restore. If the script reports a bad write,
don't restart the iPod; run the command it prints first.

## Not tried

- A 4G or a mini.
- A Windows-formatted iPod, or one with another software version.
- Whether Apple's updater runs after a whole-firmware write.
- Restoring a backup to a real iPod.
- SD card replacements for the hard drive: whether a 3G starts from a card set up this
  way, or gets into disk mode with a blank one.

The tests: `tests/flash_test.sh iPod_2.2.3.ipsw windows.img mac.img` and
`tests/partition_test.sh iPod_2.2.3.ipsw` (needs `mkfs.hfsplus` and `fsck.hfsplus`).
