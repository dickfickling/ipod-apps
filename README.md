
# iPodApps

Adds an **Apps** menu to Apple's own software for the third-generation iPod (version 2.3) and, new and so far only in an
emulator, the monochrome fourth-generation one with the click wheel (version 3.1.1) and both iPod minis (version 1.4.1).
It lists the apps in a folder on the iPod's disk, so adding one is copying a file.
Folders inside it work too. Comes
with **MAC-MAN**, **Snake**, **Simon**, **Sudoku** and **Notes**, a kit for writing more in C, and an iPod 3G system
for the [clicky](https://github.com/daniel5151/clicky) emulator to run it all in.

**[Play the apps in your browser](https://dickfickling.github.io/ipod-apps/)**, with nothing to install.

https://github.com/user-attachments/assets/8de35700-738c-485e-a87c-a2ebcedf73b0

**Runs on a real iPod**: installed with `flash.sh` on a 15 GB 3G in December 2026.

## Running it

Needs git, Python 3, Rust, and your own copy of `iPod_2.2.3.ipsw`.

    ./setup.sh ~/Downloads/iPod_2.2.3.ipsw
    ./run.sh

| Key | iPod |
| --- | --- |
| Scroll | wheel |
| Enter | Select |
| Left, Up, Down, Right | previous, Menu, play/pause, next |
| H | hold switch |
| Esc | quit |

Apps is under Extras, where Notes was, and can be put on the main menu in Settings.
All of Apple's games are still there. Apps are silent when Clicker is off in Settings. Music also
pauses when headphones are unplugged. `setup.sh` makes a new disk, without old saves.

Hold Select on the Now Playing screen for a second to go to the song's artist or album. Menu goes back up
from there as usual.

Start a playlist's name with a dot, like `.Random`, and its songs play only from there: they aren't in Artists, Albums, Songs or
Shuffle Songs. The iPod shows the name without the dot. Songs from an album you have more of stay with their album.

On-The-Go is gone from Playlists, and holding Select on a song doesn't add to it. For those who use it, any file named
`On-The-Go` in `Apps/System` brings it back at the next restart.

In Apple's Solitaire, hold Select to send every card that can go to the four piles at the top, one by one. Press Select again
to send the rest at once. Cards that are face down stay.

Artists goes by album artist where a song has one, so guests and compilations don't fill the list. Now Playing still
shows the song's own artist.

Songs of 20 minutes or more start where you left them, which is based on
[Frogger](https://github.com/jrvgr/frogger).

A **4G** and the **minis** get the same, with the buttons on the click wheel, headphone sound, and the changes to the music player
above; on a mini the apps are laid out again for its smaller screen, and Now Playing shows the album too. Not there yet: Doom. Pausing
when headphones are unplugged is Apple's own there, and Apple left it out on the first mini.

The apps:

- **MAC-MAN:** a laptop eats the dots while iPods hunt it. Next and previous turn right and
  left at the next opening, and at a wall it stops until you press something. Select turns
  round, and batteries knock the iPods out for a while. A new maze every level.
- **Snake:** next turns right, previous turns left.
- **Simon:** the four buttons are the four squares, laid out as they are on that iPod. Menu exits except during your turn.
- **Sudoku:** the wheel moves between squares, previous and next go up and down a row, and Select
  picks a number. Play makes small notes instead. New puzzles are made on the iPod, in three
  levels, each with one answer. Menu keeps the game for later.
- **Doom:** the real one, from its published source. It needs a data file: see [doom/](doom/README.md).
- **Block Drop:** pieces fall and full rows go. The wheel slides the piece, Select turns it and Previous turns it back,
  Play held down hurries it, Next drops it, and Menu pauses.
- **Hard Drive:** an open road, five stages and a clock. Next is the gas, Play the brake, the wheel steers and Select
  pauses. Each stage ends in a fork, and the side you take picks the next place. Its menu can move the steering to
  Previous and Menu, hold the gas for you, or make it plainer: Look: Simple is meant for the iPod's slow screen.
- **Spin:** turn the wheel the way the arrow points, a point a turn. The arrow flips now and then, and turns the wrong
  way cost a point. Hold Select to start over.
- **Toad Road:** a toad on his way to the pond, and there's traffic. Select hops forward, Previous and Next sideways, Play back.
  His tongue catches moths two hops ahead by itself, and a friend waiting on the grass can ride along, for more points and
  slower hops. Every road is new.
- **Pinball:** Previous and Next are the flippers, Select pulls the plunger, and a flick of the wheel nudges the
  table. Its menu has a plainer table, Ball Speed, and Flipper Help, which makes up for the slow screen by counting a press as earlier.
- **Sound:** Pinball and Doom play in the headphones, music too, at the volume songs were last played at. If a song is playing,
  Pinball lets it go on and beeps instead.
- **Notes:** reads the same Notes folder Apple's did, up to 20 KB a note. Links show as
  plain text.
- **Wikipedia:** all of the English one, offline, words only. The articles aren't in this repository: with the iPod or its
  card plugged into a computer, `tools/wikipedia.py /Volumes/IPOD` downloads them, packs them and copies them over. It
  needs a big card; `--intro` keeps just the top of each article, and `--simple` is Simple English. Turn the wheel to a
  letter and press Select to add it, Previous to take it back, and Next for the results. In an article Next and Previous
  go from link to link, Select opens one, or the contents if none is marked, and Menu goes back. Music plays on, and Play
  still pauses it. Wikipedia's text is under [CC BY-SA](https://creativecommons.org/licenses/by-sa/4.0/).

## On a real iPod

`./flash.sh` backs up your iPod's firmware, installs this and checks it, from a Mac. Read
[FLASHING.md](FLASHING.md) first. For an SD card in place of the hard drive, `./partition.sh`
sets the card up, erasing all of it; that script has not been run on a real card yet.

## Writing an app

See [sdk/README.md](sdk/README.md). In short:

    pip install ziglang pyelftools
    python3 sdk/build.py mygame.c        # makes Mygame.app; copy it to ipod/Apps

## How it works

The iPod's disk gets this folder (`ipod/Apps` here, or `mini/Apps` for a mini):

    Apps/Notes.app ...         the apps
    Apps/Games/Snake.app ...   folders of them show up as folders, up to 8 deep
    Apps/System/apps.sys       the menu, and the interface apps use
    Apps/Data/Snake/best       what an app saved

The firmware change is about 1.9 KB (`firmware/loader.c`). It loads `apps.sys` when the iPod starts, and hands it
the screen and a few questions from the player, so most things can be updated without flashing again: copy
the file and restart. If a bad `apps.sys` stops the iPod from starting, delete it in disk mode.
It borrows Brick's screen, and lives where the code for the Notes screen was.

- Apps run at 0x34cfc0, above the OS, in memory nothing else was seen to use: 76 KB each.
- Nothing protects the iPod from an app: one that crashes or never returns hangs it until
  it's reset (hold Menu and Play).
- The iPod setting that starts it in a notes-only mode no longer works.
- Menus say Apps in English and Spanish only; in other languages the item still says Notes.

## What's here

- `apps/`: the apps' source. `system/`: the menu and interface. `system/os.h` lists the OS
  functions used. `firmware/`: the loader, and `patch.py`, which adds it to a firmware file.
- `make.py`: rebuilds all of that; then run `./setup.sh` again.
- `tests/check.c`: an app that tries everything in the interface and says what failed.
- `mkdisk.py FIRMWARE OUT [folder | file:/Path/On/iPod ...]`: makes a disk image.
- `doom/`: Doom, and what it needs to run here.
- `tools/`: run the emulator from a script, and look inside the firmware. `docs/`: what was
  learned. [AGENTS.md](AGENTS.md): start here to work on it, person or agent.
- `clicky-ipod3g.patch`: the emulator changes, for the clicky commit named in `setup.sh`.
- `site/`: the project's page, with the apps compiled for the browser. See [site/README.md](site/README.md).
- `phone/`: a page that runs it all in a phone's browser, on a second emulator (emupod).
  [Try it](https://dickfickling.github.io/ipod-apps/phone/) with your own `iPod_2.2.3.ipsw`.

There is no Apple code here. The patcher works on your own firmware file, refuses
anything but the unmodified versions above, and never changes the input.

## License

Copyright © 2026 Dick Fickling. [GNU GPL](LICENSE), version 3 or, at your option, any later version. Some of it comes from others:

- `doom/`: Doom's source is under the GPL, version 2 or later. `Doom.app` also has our code in it, so as a whole it is
  under version 3.
- `system/music.c` is based on [Frogger](https://github.com/jrvgr/frogger), MIT, © 2026 jrvgr.
- `system/artists.c` learned from [RainbOS](https://github.com/rainbos-ipod/rainbos-extensions), GPL, version 3.
- `site/fonts.h` is X11's Helvetica, © Adobe Systems and Digital Equipment Corporation, under the terms in it; `site/fonts/` has
  Jersey 10 and Hanken Grotesk, under the SIL Open Font License. The site's Doom levels are Freedoom's: `site/freedoom-license.txt`.
- `phone/emupod-ipod3g.patch` changes emupod, MIT, © 2026 David Barnhart: `phone/LICENSE-emupod`.
- `clicky-ipod3g.patch` changes [clicky](https://github.com/daniel5151/clicky), which has no license. The lines of
  clicky in it are its author's.
