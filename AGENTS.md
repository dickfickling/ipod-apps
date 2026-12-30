# For whoever works on this next

Notes for a coding agent (or person) starting cold. Read this first, then as needed:

- [README.md](README.md): what this is, for its users. [sdk/README.md](sdk/README.md): writing an app.
- [docs/firmware.md](docs/firmware.md): what is known about Apple's OS, with addresses. Read
  before touching `firmware/` or `system/`.
- [docs/history.md](docs/history.md): what was decided and why, dead ends, and bugs already made once.
- [docs/ideas.md](docs/ideas.md): what might come next.
- [FLASHING.md](FLASHING.md): the real iPod.

## Where things stand (25 December 2026)

Everything works in the emulator, which plays music too. On 25 December 2026 `flash.sh` ran on the owner's Mac and put
this on their real 3G (15 GB, Mac-formatted, unmodified 2.3), and it works. Doom and borrowing the song cache came on
the 26th and need only files copied, not flashing. Still unproven:

- Hard Drive: whether the wheel and Next work at the same time on the real thing (they do in the emulator; if not, its menu
  has Steer With: Buttons and Gas: Always), how the steering feels (the numbers are at the top), and which Look suits the screen.
- Pinball: whether the ball can be seen and the flippers timed. `tests/ball.c` measures both; the numbers to change are at
  the top of `apps/pinball.c`, and Ball Speed and Flipper Help are in its menu
- sound in the headphones: whether it's clean, how loud, any pop as it starts or stops, and songs after it. Try it with the
  headphones off the ears first, and before any song has been played since a restart as well as after
- `full_screen`: what the OS draws over the top while an app has it (charging, unplugging)
- Doom and `tests/memory.c` on hardware: that songs still play after either, and Doom's speed, feel and beeps. The owner
  noticed the screen's contrast drop in games; nothing in the code sets it after startup
- that the memory it uses is always free on hardware: nothing has gone wrong so far
- pausing when headphones are unplugged works there; not reported yet is whether undocking,
  which Apple pauses for itself, could start the music again
- speed: the emulator's 40 instructions a microsecond is an estimate, not a measurement
- the menu in Now Playing (hold Select) and album artists: only in the emulator so far. `tests/album_artists.py` makes libraries
  for the second, with the orders that broke the first attempt
- playlists that hide their songs (`system/hide.c`): the same, and not tried after a sync without a restart
- Solitaire's long press: only in the emulator so far, on every model
- long songs that start where they were left: only in the emulator so far
- `partition.sh` on a real card since its fix for "Resource busy" (with macOS's own tools it works on a disk image),
  and `flash.sh --restore` on a real iPod

The owner has a 3G (four touch buttons above a touch wheel) and a 5G. The 5G has a different chip, screen and OS, so none of
the addresses apply.

**The monochrome 4G** (27 December 2026) runs Apps in the emulator and has never been on a real one. The code is shared:
`MODEL` is 3 or 4, addresses are in `system/ipod3g.h` and `ipod4g.h`, and it loads `apps4g.sys`. What a model has is set there too:
`MUSIC` the changes to the player, `SOUND` 1 the 3G's headphone sound or 2 the click wheel iPods' (`system/sound_dma.c`), `LEND` the
borrowed song memory, which Doom needs and only the 3G has. Both models' files go in the same `Apps` folder and the `.app` files are the same. **A change for one must
leave the other's files as they were**: compare them before and after `make.py`. `tools/emu4g.py` runs it.

**In this emulator Apple's own, unmodified 4G and mini software can't play a second song after a first**: it stays at 0:00, or stops
with FATAL at 0x40017af8. So songs one after another, and going back to a long song without a restart, have to be tried on a real
one. A long song's place
can be tried in two halves: pause it, play Pinball with headphones in (which stops it), and start it again; and start with a Play
Counts file that has places in it. `BATTERY=1` takes the charger out, so that the iPod can sleep.

**The two iPod minis** (29 December 2026): the same, and also never on a real one. `MODEL` is 11 for the first and 12 for the second,
with `system/ipodmini1.h` and `ipodmini2.h`, `appsm1.sys` and `appsm2.sys`. The screen is 138x110, so the apps are built again with
`MINI` defined, into `mini/Apps`. `tools/emu4g.py --ipsw iPod_7.1.4.1.ipsw` runs one. What to look at first on a real one: whether
it starts, the wheel in games, what the battery is drawn over while charging, Pinball in the headphones (off the ears at first), and
whether songs play after it.

## Set up

    pip install ziglang pyelftools capstone pillow      # --break-system-packages if it complains
    export IPOD_IPSW=/path/to/iPod_2.2.3.ipsw           # ask the owner for it; never commit it
    export IPOD4G_IPSW=/path/to/iPod_4.3.1.1.ipsw       # the same for the 4G; the minis' go to --ipsw
    NO_BUILD=1 ./setup.sh $IPOD_IPSW                    # clones and patches clicky, patches the firmware
    tools/fw.py unpack $IPOD_IPSW                       # work/osos.bin, for disassembly

Rust: clicky pins a toolchain. If that can't be downloaded, `export RUSTUP_TOOLCHAIN=stable`
works. `setup.sh` without `NO_BUILD=1` also builds the window version for `run.sh`, which
needs a display.

## Work on an app

    python3 make.py                                     # rebuilds everything
    tools/emu.py --syms snake 22 @apps 8.6:key:sel:120 9.6:wheel:12 10.4:shot \
                 10.6:key:sel:120 11.6:key:sel:120 11.8:snake:7 21:peek:len:4 21.5:shot

`emu.py` runs in about real time and leaves the pictures in `work/sheet.png`: **look at
it**. Run it with no arguments for everything it can do. Runs are repeatable: the same
events give the same result.

- Six wheel steps move one row; to go back the other way use 7 to 9 for the first row,
  since the OS absorbs some. Lists are alphabetical: Games, Notes, Wikipedia, and in Games Doom,
  Block Drop, Hard Drive, MAC-MAN, Pinball, Simon, Snake, Spin, Sudoku, Toad Road. `make.py` puts everything but Notes and Wikipedia in Games.
- Allow 3 s to boot (it asks for a language on a fresh disk) and about 1 s after opening something.
- Games need a bot to be tested past the first second. The three in
  `clicky-core/examples/headless3g.rs` read the game's variables by name, so renaming a
  variable breaks them, and the compiler may itself rename one (`food` to `food.0`).
- Test with music on the disk too: `--add FILE:/iPod_Control/iTunes/iTunesDB`. An empty iPod lays out its memory
  differently, which hid off-centre titles, and a real iTunesDB has sort orders in it (mhod 52) that a made-up one may not.
- Hear it: `WAV=out.wav tools/emu.py ...` records the headphones from startup, in step with the pictures. Look for silences, jumps, and
  left and right differing. `phones:out` and `phones:in` unplug them.
- Play music: `tools/mkmusic.py` makes a library out of one mp3. Choose Music, Songs and a song; the last line of `-v` output
  says how much sound was played. Don't use Shuffle Songs with so few songs: Apple's code then writes over the interrupt
  code, and playing hangs. That's what used to look like the emulator hanging on a second song, along with missing parts of it.
- For game rules, compile the app for this machine with a fake `ipod` table and press
  random buttons thousands of times: see `tests/macman_sim.c`. It found a bug that the
  bot, playing sensibly, never would have.

## Check before calling something done

| Changed | Run |
| --- | --- |
| an app | `tools/emu.py`, and look at the pictures |
| Wikipedia | the command at the top of `tests/wiki_sim.c`, over what `tools/wikipedia.py --files DUMP LIST` makes. The app and that script must agree on `key()` and the file layout, which is described at the top of the script. All of English has not been run from here: a sample of 106 real articles and 250,000 made-up ones have. |
| Block Drop | the command at the top of `tests/drop_sim.c`: a bot plays it through the buttons and the wheel. |
| Hard Drive | the command at the top of `tests/drive_sim.c`: how far a bot gets, and pictures of its drive. `tools/drive_art.py` draws the cars and trees. |
| Toad Road | the command at the top of `tests/toad_sim.c`, also with `-DMINI`: how many roads a bot gets across, and pictures. 200 to 450 ms slow is nearer a person. |
| MAC-MAN, Sudoku, Pinball | the command at the top of `tests/macman_sim.c`, `sudoku_sim.c` or `pinball_sim.c`. Pinball's says how long a ball lasts for a bot that reacts late: 60 or 120 ms late is nearer a person |
| `doom/` | start, play, die, save, load, quit, open again, then Brick; `python3 doom/build.py --symbols` lists its variables, at 0x34c820; they're really at the address the memory test shows |
| `system/` or `sdk/` | build `tests/memory.c` the same way as below, and wait for "0 wrong" with 20480 KB; build `tests/check.c` with `sdk/build.py`, add it with `--add Check.app:/Apps/Check.app --add tests/check.txt:/Notes/check.txt`, and press Select to turn its two pages. Without that note, the three `read_file` checks fail. Quit and open it again to check saves. Do the memory test and Doom **while a song plays**, and play it again after: a long one starts 5 s before where it was. On a Windows **and** a Mac disk (`tools/mkdisk_hfs.py`), then `--keep` and `tools/fatcheck.py` |
| `firmware/` | all of that; Brick still plays, pauses, and resumes after a visit to Apps; Solitaire and Contacts still open; both flash tests |
| `flash.sh`, `partition.sh`, `ondisk.py`, `blankdisk.py` | `tests/flash_test.sh IPSW windows.img mac.img` (31 checks), `tests/partition_test.sh IPSW` (45 checks; needs Linux: Debian with `python3 hfsprogs perl`, in Docker for example). windows.img: `mkdisk.py` with the unpatched `work/Firmware-2.2.3`; mac.img: `tools/mkdisk_hfs.py` with the same |

## Rules

- **No Apple code or data in the repo, its history, or anything sent to anyone**: no ipsw,
  firmware, `osos.bin`, disk image, or long disassembly. `.gitignore` covers the usual
  names, and `work/` is for scratch.
- **The `System` struct in `system/os.h` never changes, and `Extras` only grows at its end.** Flashed firmware depends on them.
- **The table in `sdk/ipod.h` only grows, at its end**, and `API_VERSION` in `sdk/appfile.h`
  goes up when it does (also `API` in `sdk/build.py`). Old apps must keep working.
- **Prefer changing `apps.sys` to changing the firmware.** A new `apps.sys` is a file copy;
  new firmware means flashing again. Put into `loader.c` only what can't be anywhere else.
- Commit `firmware/loader_patch.json` and `ipod/Apps/**` with the source they come from:
  people who only flash don't have the compiler.
- `clicky-ipod3g.patch` is made from the changed clone, against the commit in `setup.sh`:
  `cd clicky && git add -N . && git diff > ../clicky-ipod3g.patch`. Edit there, regenerate,
  and check it applies to a fresh clone. An existing `clicky/` isn't updated by `setup.sh`.
- `phone/emupod-ipod3g.patch` is made the same way from `phone/emupod`, `git diff -- rust`. See `phone/README.md`. After
  changing `apps.sys` or an app, rerun `phone/setup.sh`: the page carries copies.
- `site/` compiles the apps themselves to WebAssembly over its own copy of the interface, `site/host.c`. A new call in `sdk/ipod.h`
  has to be added there too, and a new app to the lists at the top of `site/player.js` and in `site/index.html`.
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
8. **Variables in the loader.** It lives in the first 2 MB, which is write-protected on a real iPod: writing there restarts
   it. The emulator stops with WRITE TO PROTECTED MEMORY; if yours is older, delete `clicky/` and run `setup.sh`.
9. **Running out of room in the loader.** Its three holes are nearly full. If the linker
   complains, move a function to another section in `loader.c` (`IN(".a")`, `.b`, `.c`). firmware.md has another hole.
9. **Branching to a plain address in the loader's assembly.** `b 0xf4d70` goes somewhere else without a warning. Use
   `ldr pc, =0xf4d70`.
9. **Leaving one of the OS's loops early.** `handlers(it)` puts `it`, which is on our stack, in a list of the OS's until
   `end_handlers(it)`. A `return` in between left it there, and the event loop later followed what had become of that
   memory: a restart on a real iPod, or not, depending on how much stack some other function used. The emulator got away
   with it. To check, compare calls to 0xfbc80 (start) and 0xef418 (end) with `TRACE`.
10. **Writing to a raw disk twice.** macOS mounts the disk again within half a second of a write, and the next write gets
   "Resource busy". Unmount before every write (`write_at` in `partition.sh`). Disk images are fast enough to hide this.
11. **Putting shell scripts with nested heredocs through a shell.** Part of one ran as
   commands. Write such files with an editor tool.
11. **A test that couldn't fail.** The first memory test said "0 wrong" because it had been given no memory. Make tests say
    what they tested.
12. **Losing a key press.** An app that polls the buttons can act before the press reaches the OS's queue, and it then goes to
    whatever is open next. Doom's Quit opened Doom again.
13. **Trusting a name in someone else's notes.** 0xa97bc was said to stop the playing list. It marks its songs for removal, and
    the music goes on; it showed only once music was playing in the test. 0x462cc is the one that stops.
14. **Blaming the drawing for a low frame rate.** Pinball sat at exactly 33 frames a second whatever it drew. The OS's timers count
    in 10 ms from the end of a tick, so one of 20 ms became 30 when the screen took long to send. Time it before making it faster.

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
