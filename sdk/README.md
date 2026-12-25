# Writing an iPod app

Start from `hello.c`:

    pip install ziglang pyelftools
    cp sdk/hello.c mygame.c
    python3 sdk/build.py mygame.c        # makes Mygame.app
    cp Mygame.app ipod/Apps/ && ./setup.sh ~/Downloads/iPod_2.2.3.ipsw && ./run.sh

The file's name is what the menu shows. `-o "Space War.app"` picks another, and several C
files can be given at once.

[ipod.h](ipod.h) is the whole interface, with a comment on everything: which functions an
app can provide, and what it can call. A few things to know:

- **Drawing** happens only in `draw()`, which redraws the whole screen. Call
  `ipod->redraw()` when something has changed; don't draw from `tick()`.
- **The screen** is 160 by 107 below the title bar, in four shades.
- **The title** is centred, with room on the right for something short like a score.
- **Opening and leaving:** the system slides the app in and out. Until it's in, about 0.3 s, `tick()` isn't called and
  `millis()` stands still.
- **Time:** the CPU manages tens of millions of simple steps a second and has no divide or
  floating point. Division works, slowly; floats don't link.
- **Buttons** control the music unless the app uses them. A game should call
  `ipod->take_buttons(1)` in `start()`, so that none of them do. Notes doesn't, so you can
  skip a track while reading.
- **Memory:** 80 KB for code and variables together. There's no `malloc`; use static arrays.
  Keep big arrays off the stack, which is small.
- **Folders:** an app works from any folder inside `Apps`. Its saves go by its name alone, so
  moving it keeps them, and two apps with the same name share them.
- **Saving:** `ipod->save("best", &best, sizeof best)`. `load` returns 0, and leaves your
  variable alone or zeroed, if there's nothing saved or the size has changed. Saving
  wakes the hard disk, so save when a game ends, not while it's moving.
- **Compatibility:** apps only touch the table in `ipod.h`, never the OS. New entries go
  at its end, and `API_VERSION` in `appfile.h` goes up when that happens, so old apps
  keep working and new ones are refused by an old `apps.sys` instead of crashing.

`--symbols` lists where each variable ends up, for looking at memory in the emulator.
