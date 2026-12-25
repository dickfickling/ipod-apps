# iPod 3G emulator + Simon

    ./setup.sh ~/Downloads/iPod_2.2.3.ipsw
    ./run.sh

Keys: scroll = wheel, Enter = Select, Left = previous, Up = Menu, Down = play/pause,
Right = next, H = hold, Esc = quit. Simon is under Extras > Games, where Parachute was.

- `clicky-ipod3g.patch` adds an iPod 3G to clicky, plus two disk command fixes.
- `simon/` is the game. After editing `simon.c`: `pip install ziglang pyelftools`,
  `simon/build.sh`, then `./setup.sh` again.
- `mkdisk.py FIRMWARE OUT [file:/Path/On/iPod ...]` makes a disk image.
- Scripted runs: `cargo run --release -p clicky-core --example headless3g`.

No Apple code is included; the patcher works on your own copy of software 2.3.
Emulator only so far: this has not been tried on a real iPod.
