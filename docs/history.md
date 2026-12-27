# How it got this way

All in December 2026. Newest last; the commits follow the same order.

1. **Emulator.** clicky ran a 4G. The 3G system was added until Apple's 2.3 reached its menus.
2. **Simon replaced Parachute, Snake replaced Brick,** compiled into the firmware in the space the
   old games' code took up. It worked, but each game cost one of Apple's and meant new firmware.
   Snake could first be steered by wheel too; the owner preferred only next and previous, as right and left turns.
3. **Apps on the disk.** The firmware now only loads `apps.sys`, which has the menu and the interface.
   The first plan was to give up all the games for the space. Taking over Notes instead was the
   owner's idea: the games all stay, and a notes reader was easy to write as an app.
4. **Pause on unplug.** The detection was already in the firmware, switched off for the 3G.
5. **Flashing scripts.** `dd` of the whole firmware was the usual advice. The script changes the OS in place when it
   can, because that writes less and doesn't start Apple's updater.
6. **MAC-MAN.** A laptop that opens and closes like a mouth, hunted by iPods.
7. **Sudoku,** and folders in the Apps menu.
8. **Doom.** It needed megabytes. The owner's idea, from the Frogger project, was to stop the music and use the song cache.
   The 3D view is drawn at the iPod's size; the title is Doom's 320 by 200 picture, averaged. Doom's menus, status bar and
   messages couldn't be read that small, so they are drawn in the iPod's fonts. It was made while the real iPod was being set up elsewhere, so
   `memory`, `screen` and `held` and `take_buttons` were both "version 2" for a day: the first three became version 3.

9. **Jump by letter and album artists** were added and taken out the same day. Jumping was too aggressive to use, and album
   artists scattered over the list (see "Stored orders" in firmware.md). Commit 44b447e has both. Album artists came back
   two days later, with the cause fixed and the real artist kept for Now Playing.
   So did holding Menu at startup to leave out `apps.sys`: it worked in the emulator and not on the iPod.

10. **Pinball,** and full screen for it and Doom. What moves is solid, and what is shaded stays still, for a slow screen.
   Pressing late was the worry, so a press can go back in time: the last 0.1 s is played again as if it had been earlier.
11. **Sound in the headphones,** with a synthesizer for apps, Doom's music and effects, and a tune for Pinball. The emulator learned to
   record it, which found garbage every 0.55 s that no picture would have shown. Apps gave up 2 KB of room for it.
12. **Hard Drive,** a road with forks, and **Spin.** Both use the wheel all the time. Hard Drive's Look: Simple came from trying
    Pinball on the real screen, where its shaded table had to be turned off.

## Decided

- **Fix the header, grow the table.** Firmware is flashed rarely and apps get copied around,
  so those two interfaces have to last. `apps.sys` is the part that is free to change.
- **Apps get a table of functions, not addresses.** An app then needn't care about the OS version, and other
  firmware could run the same apps.
- **Apps load at a fixed place, but relocate,** so `apps.sys` can move them. `sdk/appfile.h` has the format.
- **Saves have a size and checksum,** in `Apps/Data/<app>`, so a half-written one reads as none.
- **No clicky fork.** clicky has no license, so the repo has a patch and not a copy. This repo is
  under the GPL, version 3 or later, the owner's choice, so that code from RainbOS (GPL 3) can be used. Say in the file
  and in the README where any of it came from.

## Bugs worth remembering

- **Blank title:** answered for Parachute's string id instead of Brick's, then a long detour into text widths.
- **Off-centre titles:** the borrowed label was laid out for Brick's lives. Apple doesn't pad with spaces; it has
  a centred box. Give the label the same rules.
- **Files as folders, then folders as files,** on Mac disks only. See `fs_stat` in firmware.md.
- **Walking through a wall in MAC-MAN:** turning round exactly at the centre of a square, before the next
  move had been checked. Found by random buttons.
- **iPods standing still for 24 seconds in MAC-MAN:** they set off five seconds apart, and one caught during a battery
  waited until the battery ran out. They now start 1.5 seconds apart, stumble about in the dark, and come back lit after 2.5.
- **Pausing would have resumed instead:** the player's 1 and 2 were first read the wrong way round. That call is a toggle,
  so check for playing before using it.
- **Headphone detection did nothing at first:** its task quietly ends on a 3G.
- **The real iPod restarted over and over** (27 December) with a build that passed everything in the emulator: the loader kept a
  variable among the OS's texts, which are write-protected on the real chip. The emulator now stops with WRITE TO PROTECTED
  MEMORY, and the linker refuses variables in the loader. Found with the owner's own library and backup.
- **The title was measured before it existed:** the OS asks for the titles when Apps is picked, before `on_open` has cleared our
  variables, so it got whatever was in memory. On the 4G's emulator that took 4.7 s; a 3G usually found a zero soon. The titles
  are now part of the file.

## Looked at and dropped

- iPodWizard: edits pictures, text and fonts in the firmware. It can't add code.
- Rockbox and iPodLinux run instead of Apple's OS. This is for keeping Apple's.
- Apple Music on the iPod: its downloads are protected, and the iPod can't unlock them.
- A separate screen for Apps: see firmware.md.
