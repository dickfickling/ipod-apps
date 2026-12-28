# iPodApps in a phone's browser

A page that runs the patched iPod software: the screen, a touch wheel and the four buttons. You pick your own
`iPod_2.2.3.ipsw`; the page patches it and keeps it, with the disk, in the browser (IndexedDB). Nothing is uploaded.

    phone/setup.sh                       build it: makes phone/assets.js
    cd phone && python3 -m http.server   then open http://localhost:8000

GitHub builds it with the rest of the site at each push to `main` (`.github/workflows/site.yml`):
https://dickfickling.github.io/ipod-apps/phone/. It was at the top until the home page came (`site/`), and a Home Screen copy from then
is sent on; its files are kept, as they go by site and not by page. Add it to the Home Screen and it opens full screen and offline.

On a phone it has to come from an https address, or the browser won't check the firmware.

- `player.js` is the page: time, screen, sound, keys, wheel, files. `disk.js` makes the disk image and patches the
  firmware; it does what `mkdisk.py` and `firmware/patch.py` do. `build.py` packs the core and the apps into `assets.js`.
- The core is [emupod](https://github.com/davidbarnhart/emupod.com) (MIT, `LICENSE-emupod`) with
  [Frogger](https://github.com/jrvgr/frogger)'s 3G changes and ours, all in `emupod-ipod3g.patch`.
- In the patched emupod, `cargo run --release -p pp5002 --example ipod3g` runs a disk image with the same events as
  `tools/emu.py`. It makes a second opinion when clicky does something odd.
- Not like a real iPod: the disk is instant, nothing drains the battery, and the CPU's speed is a guess (40 instructions
  a microsecond), so a game's frame rate here says little about the real one.
