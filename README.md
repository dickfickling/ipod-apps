# iPod 3G games

Replaces two games inside Apple's own software (version 2.3) for the third-generation
iPod: **Snake** instead of Brick, and **Simon** instead of Parachute. Both fit in the
code space the originals leave behind. Includes an iPod 3G system for the
[clicky](https://github.com/daniel5151/clicky) emulator to run them in.

**Emulator only so far: this has not been tried on a real iPod.**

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

The games are under Extras > Games.

- **Snake:** turn the wheel an eighth of a turn, or press next / previous, to turn
  right / left.
- **Simon:** the four buttons are the four squares. Menu exits except during your turn.

## What's here

- `games/`: the games, and `patch.py`, which applies them to the firmware. After editing,
  `pip install ziglang pyelftools`, run `games/build.sh`, then `./setup.sh` again.
- `games/os.h`: the OS functions they call.
- `clicky-ipod3g.patch`: the emulator changes, for the clicky commit named in `setup.sh`.
- `mkdisk.py FIRMWARE OUT [file:/Path/On/iPod ...]`: makes a disk image.

There is no Apple code here. The patcher works on your own firmware file, refuses
anything but an unmodified 2.3, and never changes the input.
