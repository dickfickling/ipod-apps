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
- **The screen** is 160 by 107 below the title bar, or 128 without it, in four shades.
- **The title** is centred, with room on the right for something short like a score.
- **Opening and leaving:** the system slides the app in and out. Until it's in, about 0.3 s, `tick()` isn't called and
  `millis()` stands still.
- **Time:** the CPU manages tens of millions of simple steps a second and has no divide or
  floating point. Division works, slowly; floats don't link.
- **Buttons** control the music unless the app uses them. A game should call
  `ipod->take_buttons(1)` in `start()`, so that none of them do. Notes doesn't, so you can
  skip a track while reading.
- **Memory:** 76 KB for code and variables together. There's no `malloc`; use static arrays.
  Keep big arrays off the stack, which is small.
- **Lots of memory:** put `MEMORY(4 << 20);` outside any function, and `ipod->memory(&size)` says where that
  much is, up to about 20 MB. It's the iPod's song cache, so the music stops when the app opens, and it goes back when
  the app closes. A program over 76 KB can live there too: build it with `--big`.
- **Fast games:** `ipod->screen(rows)` draws the whole screen from a buffer of your own, and `ipod->held()` says which
  buttons are down now. If you use `held`, wait for all of them to be let go before calling `quit`, or the last press
  lands on the Apps menu. See `doom/ipod.c`.
- **Lists:** `ipod->click()` when the chosen row changes, and `ipod->arrow()` for Apple's own `>`.
- **iPod mini:** its screen is 138 by 89, or 110 without the title bar, so it needs its own build: add `--mini`, which defines `MINI`,
  and copy that to `mini/Apps`. Go by `SCREEN_W`, `SCREEN_H`, `FULL_H`, `LIST_H` and `ROW_BYTES`, and most of the work is done. Five rows
  of a menu fit.
- **Other iPods:** the same `.app` runs on a 3G and a 4G. `CLICK_WHEEL` is 1 where the buttons are at the edges of the wheel, so
  nothing should need a button and the wheel at once there.
- **Sound:** `ipod->tone()` beeps. `ipod->sound(fill)`, called in every `tick()`, plays samples in the headphones, and says if
  it can. Include [chip.h](chip.h) for notes, noises and tunes to give it; `apps/pinball.c` uses all of it. `fill` is called between
  ticks as well, so it should only make samples. What it makes is heard about 0.06 s later.
- **The whole screen:** `ipod->full_screen(1)` takes the title bar away and gives you 128 rows, `FULL_H`, until you call it
  with 0 or the app closes. Redraw often: the OS may still draw a battery or play symbol up there now and then.
- **Needs a newer system:** `build.py` works out the oldest system that an app will run on from what it calls.
- **Names for saves:** don't use two that are the same but for something on the end, like `game.dat` and
  `game.dat size`. The iPod can take them for one file.
- **Folders:** an app works from any folder inside `Apps`. Its saves go by its name alone, so
  moving it keeps them, and two apps with the same name share them.
- **Saving:** `ipod->save("best", &best, sizeof best)`. `load` returns 0, and leaves your
  variable alone or zeroed, if there's nothing saved or the size has changed. Saving
  wakes the hard disk, so save when a game ends, not while it's moving.
- **Compatibility:** apps only touch the table in `ipod.h`, never the OS. New entries go
  at its end, and `API_VERSION` in `appfile.h` goes up when that happens, so old apps
  keep working and new ones are refused by an old `apps.sys` instead of crashing.

`--symbols` lists where each variable ends up, for looking at memory in the emulator.
