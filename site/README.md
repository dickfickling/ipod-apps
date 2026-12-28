# The project's page

https://dickfickling.github.io/ipod-apps/: what this is, with every app to play in it.

    pip install ziglang
    site/build.sh --no-phone     builds into site/out; without --no-phone also the full emulator, which needs Rust
    cd site/out && python3 -m http.server

GitHub builds it at each push to `main` (`.github/workflows/site.yml`).

This isn't an emulator of the iPod. The apps only ever talk to `sdk/ipod.h`, so `build.py` compiles their source for the
browser with `host.c`, which is that interface over again, and `menu.c`, which is the Apps menu. So there's nothing of Apple's in it
and no file to pick. `player.js` gives it a screen, wheel, buttons, sound, files and time. The full one, with Apple's software,
is `phone/`.

- `fonts.h`: X11's Helvetica in place of the iPod's fonts, made by `fonts.py`. Text is a little narrower or wider than on the iPod.
- `freedoom.py`: Doom's data, the first episode of Freedoom cut down to 5 MB. Any demo but the first is replaced by the first, as the
  others are played in other episodes.
- `articles.txt`: articles for the Wikipedia app, written for this, and packed by `sample_wiki.py`. `notes/`: notes.
- `shots/`: pictures of the apps from this page, and of the menus from `tools/emu.py`.
- `sw.js`: takes away the service worker that the phone page left when it was here.
- The files to download come from `ipod/`, as they are in the repository. On a phone, Save opens the share sheet, whose Save to Files
  can put one straight on an iPod that's plugged in.
- Speed: apps get their 50 ticks a second whatever they do, so it says nothing about the real one.
