# For whoever works on this next

Notes for a coding agent (or person) starting cold. Read this first, then as needed:

- [README.md](README.md): what this is, for its users. [sdk/README.md](sdk/README.md): writing an app.
- [docs/firmware.md](docs/firmware.md): what is known about Apple's OS, with addresses. Read
  before touching `firmware/` or `system/`.
- [docs/history.md](docs/history.md): what was decided and why, dead ends, and bugs already made once.
- [docs/ideas.md](docs/ideas.md): what might come next.
- [FLASHING.md](FLASHING.md): the real iPod.

## Where things stand (25 December 2026)

Everything works in the emulator. On 25 December 2026 the owner reported apps opening on what seems to be their real 3G,
with the screen's contrast dropping in games (nothing in the code sets contrast after startup; probably the old
screen, and patterns make it worse). Ask what has been tried since. Still unproven on hardware, as far as is known:

- **music after an app has borrowed the song cache** (`MEMORY`, Doom). The emulator can't play music, so test with
  `tests/memory.c`: play a song, open it, wait for "0 wrong", close it, play songs for a while
- Doom's speed and feel, and whether its beeps are pleasant
- pausing on unplug: the emulator can't play music, so only the decision was tested, with
  the player's state faked. On hardware also check that plugging in does nothing, and that
  undocking, which Apple pauses for itself, doesn't start the music again
- speed: the emulator's 40 instructions a microsecond is an estimate, not a measurement
- macOS's bash 3.2, `diskutil`, `dd` and raw disks

The owner has a 3G (four touch buttons above a touch wheel) and a 5G. Only the 3G is
supported; the 5G has a different chip, screen and OS, so none of the addresses apply.

## Set up

    pip install ziglang pyelftools capstone pillow      # --break-system-packages if it complains
    export IPOD_IPSW=/path/to/iPod_2.2.3.ipsw           # ask the owner for it; never commit it
    NO_BUILD=1 ./setup.sh $IPOD_IPSW                    # clones and patches clicky, patches the firmware
    tools/fw.py unpack $IPOD_IPSW                       # work/osos.bin, for disassembly

Rust: clicky pins a toolchain. If that can't be downloaded, `export RUSTUP_TOOLCHAIN=stable`
works. `setup.sh` without `NO_BUILD=1` also builds the window version for `run.sh`, which
needs a display.

## Work on an app

    python3 make.py                                     # rebuilds everything
    tools/emu.py --syms snake 22 @apps 8.6:shot 9:wheel:21 9.8:key:sel:120 11:shot \
                 11.5:key:sel:120 11.7:snake:7 21:peek:len:4 21.5:shot

`emu.py` runs in about real time and leaves the pictures in `work/sheet.png`: **look at
it**. Run it with no arguments for everything it can do. Runs are repeatable: the same
events give the same result.

- Six wheel steps move one row; to go back the other way use 7 to 9 for the first row,
  since the OS absorbs some. The list is alphabetical: Doom, MAC-MAN, Notes, Simon, Snake, Sudoku.
- Allow 3 s to boot (it asks for a language on a fresh disk) and about 1 s after opening something.
- Games need a bot to be tested past the first second. The three in
  `clicky-core/examples/headless3g.rs` read the game's variables by name, so renaming a
  variable breaks them, and the compiler may itself rename one (`food` to `food.0`).
- For game rules, compile the app for this machine with a fake `ipod` table and press
  random buttons thousands of times: see `tests/macman_sim.c`. It found a bug that the
  bot, playing sensibly, never would have.

## Check before calling something done

| Changed | Run |
| --- | --- |
| an app | `tools/emu.py`, and look at the pictures |
| MAC-MAN, Sudoku | the command at the top of `tests/macman_sim.c` or `tests/sudoku_sim.c` |
| `doom/` | start, play, die, save, load, quit, open again, then Brick; `python3 doom/build.py --symbols` lists its variables, at 0x34c020; they're really at 0x5781b4 |
| `system/` or `sdk/` | build `tests/memory.c` the same way as below, and wait for "0 wrong" with 20480 KB; build `tests/check.c` with `sdk/build.py`, add it with `--add Check.app:/Apps/Check.app --add tests/check.txt:/Notes/check.txt`, and press Select to turn its two pages. Without that note, the three `read_file` checks fail. Quit and open it again to check saves. On a Windows **and** a Mac disk (`tools/mkdisk_hfs.py`), then `--keep` and `tools/fatcheck.py` |
| `firmware/` | all of that; Brick still plays, pauses, and resumes after a visit to Apps; Solitaire and Contacts still open; both flash tests |
| `flash.sh`, `partition.sh`, `ondisk.py`, `blankdisk.py` | `tests/flash_test.sh IPSW windows.img mac.img` (30 checks), `tests/partition_test.sh IPSW` (39 checks). windows.img: `mkdisk.py` with the unpatched `work/Firmware-2.2.3`; mac.img: `tools/mkdisk_hfs.py` with the same |

## Rules

- **No Apple code or data in the repo, its history, or anything sent to anyone**: no ipsw,
  firmware, `osos.bin`, disk image, or long disassembly. `.gitignore` covers the usual
  names, and `work/` is for scratch.
- **The `System` struct in `system/os.h` never changes.** Flashed firmware depends on it.
- **The table in `sdk/ipod.h` only grows, at its end**, and `API_VERSION` in `sdk/appfile.h`
  goes up when it does (also `API` in `sdk/build.py`). Old apps must keep working.
- **Prefer changing `apps.sys` to changing the firmware.** A new `apps.sys` is a file copy;
  new firmware means flashing again. Put into `loader.c` only what can't be anywhere else.
- Commit `firmware/loader_patch.json` and `ipod/Apps/**` with the source they come from:
  people who only flash don't have the compiler.
- `clicky-ipod3g.patch` is made from the changed clone, against the commit in `setup.sh`:
  `cd clicky && git add -N . && git diff > ../clicky-ipod3g.patch`. Edit there, regenerate,
  and check it applies to a fresh clone. An existing `clicky/` isn't updated by `setup.sh`.
- Say which things were tested and which weren't. "Works in the emulator" isn't "works".

## Mistakes already made, so you needn't

1. **Guessing what an OS function does from a glance at it.** `0xa9b68` looked like "text width"
   and isn't. Trace a call Apple makes (`TRACE=`) and compare arguments and result first.
2. **Long theorising when something broke.** The quickest way was always to compare a trace
   of the broken build with one of a working build, or remove changes one at a time.
3. **Testing on one disk format.** On Mac-formatted iPods every file looked like a folder,
   then every folder like a file. The OS's open calls accept either; use `fs_stat`.
4. **Trusting the OS's helpers.** Its `sprintf` misbehaves for us, so `system.c` has its own.
   Reading at the end of a file is an error, not 0 bytes.
5. **Hidden compile errors.** `gcc ... | grep` hid a failure and an old binary ran. Check exit codes.
6. **Not watching the whole thing.** The owner spotted off-centre titles and an iPod that
   stood still for 24 seconds, both visible in pictures already taken. Compare with Apple's
   own screens pixel by pixel (rows are 18 px, the first starts 1 px down).
7. **Setting up the app when its screen is created.** The screen is made once, at boot. The
   message `M_NEW` is what arrives each time it opens.
8. **Running out of room in the loader.** Its three holes are nearly full. If the linker
   complains, move a function to another section in `loader.c` (`IN(".a")`, `.b`, `.c`).
9. **Putting shell scripts with nested heredocs through a shell.** Part of one ran as
   commands. Write such files with an editor tool.

10. **A test that couldn't fail.** The first memory test said "0 wrong" because it had been given no memory. Make tests say
    what they tested.
11. **Losing a key press.** An app that polls the buttons can act before the press reaches the OS's queue, and it then goes to
    whatever is open next. Doom's Quit opened Doom again.

## Working with the owner

- Direct and concise. Finish the job, then say what was done and what isn't known. Don't
  end on a question unless the answer is needed.
- For anything visual, send a picture or a video from the emulator.
- They make the GitHub repo and push themselves. An agent in a cloud workspace can't run commands on
  their Mac. What has worked: commit, zip the repo with its `.git`, and have them
  `git pull /path/to/unzipped/ipod-apps main` into their copy.
- `flash.sh` and `partition.sh` write to raw disks, and an agent's permission checks may
  refuse to create or edit them. If so, stop and say so; don't look for a way round.
- Style: plain C, short, comments only for what the code can't say. No em dashes or jargon in docs.
