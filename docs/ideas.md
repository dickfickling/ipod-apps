# What might come next

Nothing below is promised or started.

## Small things

- **Accents on Mac disks:** a Mac stores ñ as n and a separate ~, which the font lacks, so Niños shows as Ninos in
  the Apps menu. It opens fine. `system.c` could join the common ones.

## Apps that need nothing new

- **Book reader:** Notes stops at 20 KB. `read_file` takes an offset, so any size works, with the place saved.
- **A shooter round the rim of a tunnel:** the wheel is a rotary control, which is what such games were made for.
- **Bat and ball for two:** one on the wheel, one on the buttons.
- **Falling blocks:** wheel to move, buttons to turn and drop.
- **Drawing toy:** wheel draws, buttons switch direction.
- **Text adventures:** a Z-machine interpreter reading the story from disk. `MEMORY` gives plenty of room. Typing with a
  wheel needs a good word picker.
- **Flashcards:** from a text file, with the hard ones coming back sooner.
- **Metronome.**

## Apps that need something added to the interface

- **The date and time:** two-factor codes, world clock, habit tracker. The OS has it; the call hasn't been found.
  Codes would mean secrets in a plain file on the disk.
- **The music player** (what's playing, position, skip, seek): a music quiz of our own, a big-text now
  playing screen, a sleep timer that fades out.
- **Raw wheel position,** if a game needs to know where the finger is. Not known to be available.

## Changes to the iPod itself

- **Podcasts:** a menu for a genre or folder, and remembering the place in long tracks. Means learning how the
  player and its database work. The biggest job here, and the most useful.
- **Cards over 137 GB:** looks feasible; see "The disk driver" in firmware.md. Send the 48-bit commands (0x24, 0x29,
  0x25, 0x34, 0x39) with the high bits written first, and read the size from the right place. It needs a few hundred
  bytes, which the loader's space doesn't have. clicky needs the same commands, to test on a sparse image with files
  past the limit. Disk mode stays limited, so the card would be filled in a reader. The adapter must also support 48-bit.
- **The 5G:** colour, a click wheel, more memory. A new port of everything but the apps.
- **Other people's work on this software:** Frogger (MIT) starts from a loader that skips its patches if Menu is held, and
  resets SD cards that stop answering. RainbOS 3G (GPL) loads extensions. Both use some of the memory this does, so
  they can't be installed together as they are.
- **Sound in the headphones:** apps can only beep. The second CPU feeds the sound chip from a fast interrupt (see Sound in
  firmware.md), and the emulator takes what it's sent, so it could be tested. Not known yet: how to switch the codec on
  and off, and share it with the player. Then chiptunes, and Doom's own sounds.
