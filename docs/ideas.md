# What might come next

First: try it on a real iPod. Everything else rests on that. Nothing below is promised or started.

## Apps that need nothing new

- **Book reader:** Notes stops at 20 KB. `read_file` takes an offset, so any size works, with the place saved.
- **A shooter round the rim of a tunnel:** the wheel is a rotary control, which is what such games were made for.
- **Bat and ball for two:** one on the wheel, one on the buttons.
- **Falling blocks:** wheel to move, buttons to turn and drop.
- **Drawing toy:** wheel draws, buttons switch direction.
- **Text adventures:** a Z-machine interpreter reading the story from disk. 80 KB is tight, and typing with a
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
- **Cards over 137 GB:** the disk driver uses 28-bit addresses. Needs hardware to test.
- **More room for apps:** 80 KB now. The heap could give more, if its allocator is found.
- **The 5G:** colour, a click wheel, more memory. A new port of everything but the apps.
