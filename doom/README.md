# Doom for the iPod

Doom from its published source, by way of [doomgeneric](https://github.com/ozkl/doomgeneric), as an app.

**The data file:** Doom.app has no levels or pictures in it. Put `doom1.wad`, the free shareware episode, on the iPod in
`Apps/Data/Doom`. It's in the Debian and Ubuntu package `doom-wad-shareware`, among many other places. With `doom.wad` or
`doom2.wad` from a copy you own there instead, it should play that, but only the shareware one has been tried.

| | |
| --- | --- |
| Wheel | turn |
| Next, Previous | walk forward, back |
| Select | fire |
| Play | open doors, press switches |
| Play + wheel | change weapon |
| Play + Next or Previous | step sideways |
| Play + Menu | map |
| Menu | menu |

It uses the memory the iPod keeps songs in, so the music stops when it opens. In the headphones there are
Doom's own effects, and its music on a small synthesizer. Without headphones, the effects are the ones Doom had for the
PC's beeper, on the iPod's own.

**Building:** `python3 doom/build.py`. `ipod.c` is the iPod's side of it, `libc.c` and `include/` are the parts of the C library it
needs, and `ipod.patch` is what's changed in Doom's source. About 30 frames a second in the emulator.

**License:** Doom's source is under the GNU General Public License, version 2 or later, and so is everything in this folder. Doom.app also has code from `sdk/` in it, so as a whole it is under version 3.
