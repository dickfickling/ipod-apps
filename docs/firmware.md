# Apple's iPod 3G software 2.3, as far as we know it

Everything here was worked out from the owner's `iPod_2.2.3.ipsw` by disassembly and by
tracing it in the emulator. Addresses are for this version only. The ones the project calls
are named in [system/os.h](../system/os.h) with their arguments; this explains them and adds the rest.

**Seen** means watched running in the emulator. **Read** means only read in the disassembly,
or inferred. The patched firmware runs on a real 3G, but the
details here have not been checked on hardware one by one.

## The file and the disk

- `iPod_2.2.3.ipsw` is a zip: family 2 (3G), version 2.3. Inside, `Firmware-2.2.3`, 4,563,968 bytes.
- A directory at 0x4200, entries starting `!ATAsoso` (the OS) and `!ATAdpua` (Apple's flash-ROM
  updater), each with offset +12, length +16, address, entry point, checksum +28, version +32.
- The OS is at 0x4400, 0x346368 bytes, not encrypted or signed. The checksum is the plain
  32-bit sum of its bytes. `firmware/patch.py` puts it right.
- It runs at address 0. The same RAM also appears at 0x28000000 and 0x04000000. Code is
  below 0x14d000, then data and resources.
- Windows iPods: an MBR, firmware in a type 0 partition at sector 63, FAT32. Mac iPods: an Apple
  partition map, firmware in an `Apple_MDFW` partition, HFS+. On some, the OS's offset may count from the
  partition's second sector; `ondisk.py` tries both.
- Writing the whole of Apple's file makes the iPod run its updater at the next start (from guides, not
  tried). Changing the OS in place doesn't touch that, so `flash.sh` prefers it.

## Machine

PP5002: two ARM7TDMI cores, no divide or floating point. 32 MB of RAM. A 160x128 screen, 2 bits a pixel;
160x109 of it is below the title bar (`SCREEN_H` says 107; Apple's lists and scroll bars use all 109). The OS is a kernel called RTXC 3.2 under a UI toolkit from Pixo.

| Address | What |
| --- | --- |
| 0xcf001110 | microseconds since power-on |
| 0x43580c | pointer to a struct whose +0x1c is the music player |
| 0x346368-0x360000 | nothing seen writing here, in any run: ours. The names in the Apps menu are at 0x346400 |
| 0x360000-0x36fc00 | used by code the OS copies in |
| 0x37c000-0x600000 | screens and labels are in here |

Ours: `apps.sys` at 0x347000 (0x5000), apps at 0x34cfc0 (0x13040, of which the first 32 are the
header). Just below 0x347000: 0x346ffc which mode Brick's screen is in, 0x346ff8 whether Brick was
paused, 0x346ff4 the title label's old width.

## How Apps gets on the screen

Notes supplied the menu item and the space for code; Brick supplied a working screen. A flag
says which of Brick and Apps the screen is at the moment. Every change is in `firmware/mkpatch.py`:

| At | Was | Now |
| --- | --- | --- |
| 0x9d8b0, 0x9d868 | call 0xab774, "do this menu command" | shows the id to `on_script` in apps.sys, notes which of Notes (0x2136) or Brick (0x1f9e) was picked, opens Brick's screen for both |
| 0x61a70 | Brick: draw | to us in Apps mode |
| 0x8af40 | Brick: handle a message | same |
| 0x7d560 | Brick: text for the title bar | same |
| 0xf937c | call 0x49838, reset Brick, while making the screen | also clears the flag |
| 0xbe8b8 | call 0xab574, "what sort of key is this" | lets an app have Menu |
| 0xd6cac-0xd72c8 | the Notes screen's open and back code | the loader. Entries 0xd6f40 and 0xd7194 can still be reached, so they return at once |
| 0x18fe70, 0x1918b4, 0x19172a | "Notes" | "Apps", in English |
| 0x15c424, 0x15dcdc, 0x15db5e | "Notas" | "Apps", in Spanish |
| 0xb9354, 0xb9550, 0xb903c, 0xf4d6c | loading, starting and leaving a song, and saving the play counts | ask `system/music.c`, for long songs |
| 0xd2db4 | send part of the picture to the screen | does nothing while `QUIET` is set |
| 0xc4a68, 0xc4e68, 0xc5140, 0xc4918, 0xf1464 | loading the songs, and the artist for Now Playing | load `apps.sys` first, then ask `system/artists.c` |
| 0x172fd8-0x1730d8, 0x190dbc-0x190e50 | Notes' Instructions in Dutch and English | code for the line above |
| 0x346364 | 0xaa55aa55, a marker at the end that nothing uses | cleared once apps.sys has been loaded |
| 0x1193d4, 0x13b91c, 0x8ddd4 | headphones, below | |
| 0x81a68, 0x81a78 | the version in About: 2 and 0x30 | 3 and 0, so 3.0. What the iPod tells iTunes in `SysInfo` comes from the boot ROM's data and is untouched |

**Nothing below 0x200000 can be written** (confirmed on a real iPod, the hard way). At 0xa92d8 the OS sets the chip's memory map
(0xf000f000 and up) so that writes to its first 2 MB don't go to the RAM. Reading and running code there is fine, so code can be
placed there but variables can't. One in 0x1730a4 made a real iPod restart over and over, 0.9 s after each start.

The cost of borrowing: the title label is set up for Brick's lives and must be laid out again and put
back, and a paused game of Brick must stay paused. A screen of our own would avoid both, but means
learning how the OS makes and registers screens, and nobody would see a difference.

A side effect: the notes-only ("museum") mode no longer works.

## Screens (seen)

- A screen is an object that starts with a pointer to its table of functions. **Those tables hold offsets from
  each entry's own address, not addresses**, so searching for a function's address doesn't find them. Event
  is at +0x24, draw at +0x64. Brick's table is 0x27300, Parachute's 0x27ad0.
- The current screen is `*(app_object() + 0x28)`.
- Brick's screen: flags +0x20 (visible if `& 0x1800` is `0x800`), +0x68 0 new, 1 paused, 2 playing;
  timer +0x694; title +0x6c4. It is made once, at boot, and kept.
- Messages, in order: `M_NEW` each time it opens, `M_PLAY` at the first Select (instead of a key),
  `M_LEAVE`. Others are `time`, `Weel`, `kDwn`.
- **The title bar** asks for string 0x4781 (right side) and for the left 0x2882 for Brick, 0x4782 for
  Parachute. Using Parachute's by mistake gives an empty title. To say it changed, call entry +0x48 of
  the title object's table with (object, 'Str ', id).
- **The left title label** (table 0x2eb24, id 0x2882 at +0x1c) has rules for where each edge goes, from
  +0x28: what it's relative to, how, and by how much. Apple's own centred title is 34 px in from
  both sides (34 to 126), with +0xad = 1 for centred and +0xb4 = 4 to end in "..." if too long. `system.c`
  finds the label by scanning the heap when Apps opens.
- **Menu:** `key_class` returns 0, 1, 4 for Menu down, up, held, and 2, 3, 5 for the same of other keys.
  An app that wants Menu gets it by returning the second set. The release must also have its key code changed,
  because a later stage recognises Menu by code.
- **Music buttons:** right after `key_class`, and before the screen gets the message, the OS looks up a command by
  message and key code (0xbbf84). Next up `kUp ` skips (0xaca28), previous goes back (0xbcc50), play toggles
  (0xe9ad0); held `kHld` they seek, and play sleeps. Going down does nothing. For a used press we make the key code
  of its `kUp ` 0, which has no command, in the `key_class` hook. `kHld` doesn't go through that hook, so we stop
  the timer that sends it, 0x380468, with 0xae074, as the OS does when a button comes up.

- **Slides:** 0xe3a9c slides between two screens: about 0.3 s, a step every 31 ms, by 5, 17, 36, 60, 85, 110, 132, 148 and 158
  pixels, everything from row 19 down. The title changes first. Folders and apps are all one screen to the OS, so `system.c`
  slides them itself, in whole bytes, on the timer.

## Drawing (seen)

- The picture is at 0x3835a0: 128 rows of 40 bytes, 2 bits a pixel, leftmost on top. 0xd2db4(unused, rect) sends part of it to
  the display. After drawing, the OS calls that itself.

- `port_init`, `port_attach`, `port_clip`, draw, `port_free`. Rectangles are top, left, bottom, right.
- Mode 0 copies, 1 only adds black, 3 draws white on top.
- `draw_text` aligns inside a box of the width given, so for centred or right-aligned text pass a wide
  box around the point wanted. y is the baseline.
- `0xa9bb4` is the width of a string. `0xa9b68` gives a *height* for a wrapping width.
- Fonts come in pairs, {character map, font}, listed by `tools/fw.py fonts`. A font's ascent and descent are
  at +0x50 and +0x52. Used here: Chicago (0x315c30, the menus), Espy Sans 10 (0x315d70), and two Pixo
  fonts, tiny (0x314eb8) and big (0x314ef0). These are places in the table where the font's address is.

## Menus and strings (seen)

One resource database at 0x181d20, with types such as `Str `, `Menu` and `TCmd`; `resources()` in
`tools/fw.py` reads it. A menu item has a string id and a command id. Commands are little
scripts, base about 0x191dcc. Ids: Notes 0x2136, Brick 0x1f9e, Parachute 0x1fbe, Solitaire 0x1fe6, Games
0x1c36, Contacts 0x2032, Calendar 0x2076, Clock 0x2322. Text can be changed in place if it isn't longer.

## The music library (seen)

- Startup: the songs load at about 0.9 s and the screens are made at 1.2 s, which is when `apps.sys` is loaded. So what
  happens while songs load can't be in `apps.sys`.
- `[0x43580c] + 0x1c` is the library: +0x40 the playlist showing (0 for none), +0x86c the level (1 artists, 3 albums or an
  album's songs, 4 songs), and the counts +0x884, +0x894, +0x89c. Artists and Albums have one more row, All.
- 0x7998c(ui, 'Str ', list, row, &text) gives a row's text. Lists: songs 0x335f, albums 0x3362, artists 0x3364. A
  playlist's songs are 0x335f too, but aren't in alphabetical order.
- **Sorting:** accents and punctuation don't count, numbers come first. Artists also skips articles, in all of Apple's
  languages at once (their strings are 0x334b to 0x335a); Songs and Albums don't.
- **Stored orders:** syncing apps put the songs in several ready-made orders in the iTunesDB (mhod 52: 3 by title, 4 album,
  5 artist, 7 genre, 18 composer), and the OS uses them as they are (0xc4938). Reading the album artist (mhod 22) as the
  artist at 0xc4e64 therefore scattered "Various Artists" all over Artists. Now the order by artist is ignored if any song's
  album artist differs, and the OS makes its own the first time it's needed: about 1 s for 1,700 songs and 2.5 s for 5,000
  in the emulator, once per start.
- **Album artists** (`system/artists.c`, *seen*): the texts of a song are read by the switch at 0xc4e68, into ids in the tables
  of the database. 22 is read into the artists' table by the same function as the rest (0xc62f8), and when the song is done
  its id replaces the artist's at +0x28; 0x43e30 then works out the sort key at +0x2c. Equal names have equal ids. Only Now
  Playing reads the artist to show it, at 0xf1464, and it is told the song's own. Smart playlists that update on the iPod
  probably see the album artist (*read*).
- **Lists** (*seen*): the database (library +8, or a song's first word) has the first list at +0x2c, each list's first word is the next,
  and On-The-Go is library +0x48. The first has every song, and Artists, Albums, Songs, Genres, Composers and Shuffle Songs
  all come from it. A song that isn't in it still plays from another list. `system/hide.c` takes songs off it at startup.
- A list's items: count at list +0x24 +0x2c, first at +0x20 there. An item: +0 its list, +8 the next, +0x20 the song, +0x28 the
  same song's next item, whose first is at song +0x20. 0x5b2ec(item) takes one off. 0x40ef4(list, order) makes an order, kept at
  list +0x250 + 4 * order: count, room, bytes, items. An order is the iTunesDB's plus 2, so 6 is by album. 0x5b2ec leaves
  gone items in them.
- The Playlists screen: the lists are at library +0x870 and how many at +0x874, the first being all songs and the last On-The-Go.
  0xde39c(app) passes the number on to the screen. Adding to On-The-Go is a script of its own on each kind of screen (0x1d6e,
  0x1dfa, 0x1dbe...), run with a `kHld` for Select; nothing else of Apple's uses that, so `on_script` runs 0x1aba instead.
- A list's name is the third text of its own table: list +0xb4 leads to pairs of place and length, +0xbc to the letters.
- Play Counts goes by all the songs, not by the first list, so it stays right.
- Notes' Instructions are unused, in every language: room for more code. English and Dutch are taken.
- **Audiobooks:** 0x40 in the player's flags (+0x2380) makes the OS keep a song's place, at +0x60 in the song and in the
  Play Counts file. It sets that for .m4b files; we set it for long songs too.
- With songs on the disk, screens are near the top of memory, not below 0x600000. **Test with a library as well.**

## Files (seen)

Paths look like `Apps\System\apps.sys`. Below 0 is an error.

- `fs_open` and `dir_open` both succeed on files *and* folders on Mac disks. Ask `fs_stat`:
  byte +0x11b, bit 1 is a folder, bit 2 hidden; size at +0x11c. Apple does the same at 0xc03c0.
- Open mode 2 creates the file, or empties it. Seek mode -1 is from the start. Reading at the end is an error.
- On FAT the OS updates only the first copy of the table. It does that unmodified too.

## The song cache (seen)

- The heap is 0x53e010 to 0x2000000 (first found by the Frogger project, github.com/jrvgr/frogger, whose `docs/` are well
  worth reading: MIT license, same firmware, runs on a real 3G). Counters at 0x380504: bytes free, bytes used, allocations.
  Allocate 0xe9a08(bytes, kind), free 0xe9c0c.
- At boot, 0x52c0c fills it with 256 KB blocks for the song cache until there's no more, 87 here, then frees a 2 MB
  reserve it had taken first for everything else. The blocks are side by side, 0x40004 apart: 4 bytes of the heap's, then 16 of
  the pool's.
- The pool is `*(0x439bfc) + 0xb60`: magic 'NUHC', stride, size, total, free, in use, first free block. Take one with
  0xabdc0(pool), return a chain with 0x5e5e8(first), holding the lock 0x439c10 (0xad7b0, 0xadeac). 0xc998c(cache, 0) lets go
  of songs that aren't playing. Apple's own code does it in that order at 0x34648.
- `borrow` in `system.c` stops the music (0x462cc on the library, which is also how Apple does it: it lets go of the song, saving an audiobook's place, and of the
  temporary list; 0xb8eb4(player, 0) is the first half), waits up to 3 s for every block to be free, takes them
  all, keeps a run of neighbours, and returns the rest. The heap's word in front of each block is put back afterwards.
- The picture on the screen is at 0x3835a0: 40 bytes a row, two bits a pixel, left first, 0 white. An app's part starts at row 19.
- The window that both our view and the title bar are in comes from the view's method at +0x50. `full_screen` attaches the port
  to that, then sets what it may draw on with 0xd962c(port, *(0x383544), rect), as attaching limits it to what the OS is
  redrawing. Redrawing the window itself each time also works, but draws the title too: 39 frames a second, not 50.
- Two files whose names differ only after a space and the extension, like `a.dsg` and `a.dsg size`, can open as each other.

## The disk driver, and the 137 GB limit

Everything above the driver passes sector numbers as full 32-bit words, which reach 2 TB. The limit is where the
driver builds a command, keeping 28 bits and dropping the rest without an error (*read*, apart from ordinary traffic):

- Command builders, called with (disk, buffer, sector, drive, [sp] count): read several 0xdf014 (0xc4, or 0xc8 with
  DMA), write several 0xdf138 (0xc5), read 0xdf700 (0x20, or 0xc8), write 0xe012c (0x30). They fill
  bytes +0x19 (count) to +0x1e (command) of the disk object.
- 0x1416f0 writes the command byte to the disk. *Seen.*
- 0x11eaa4 takes the size from words 60 and 61 of the disk's identity, which stop at 28 bits. A bigger disk
  gives its real size in words 100 to 103. What uses the result (+0x28) hasn't been traced.
- Disk mode is a separate program in flash ROM. Apple's updater (`aupd`, which writes that ROM) has three copies of
  a disk driver, at 0xf020, 0x1b614 and 0xe7198 in it, each building 28-bit commands 0x20 and 0x30. So
  expect disk mode to have the limit whatever is done to the OS. It doesn't trim the sector number (0xe7198): bit 28 lands on the bit
  that picks the drive, so just past the limit it probably fails instead of wrapping round. Reflashing the ROM is the one step that could brick an iPod.

A sector past the limit wraps round to the start of the disk, so **a write there would land on the partition map or
firmware**. Don't format a card bigger than that for an unpatched OS or use it in disk mode.

## Sound (seen)

`os_tone(divisor, microseconds)`: a square wave at 750000 / divisor Hz, on the second serial port's clock. Tones queue.

The Clicker setting is at 0x420a34: bit 0 plays Apple's click, `os_tone(100, 100)`, at 0xf461c and 0xa2a3c;
bit 1 is a separate switch, probably the headphones (*read*). 0xd85cc sets it, and 0xc3a98 loads it at boot. Apps' tones need bit 0.

### In the headphones (seen in the emulator, and heard in its recordings; not yet on a real iPod)

When no song is loaded, the way songs are played is free to use:

- The second CPU's fast interrupt (code at 0x400177c0, copied there from 0x3443d4 or a near twin) sends 16 bit stereo at 44.1 kHz from
  a ring at 0x4449f80-0x4461980. It reads at `[0x40017704]` up to `[0x4001770c]`, and sends silence if they're the same.
- **The ring's end is in r8 of that interrupt's own registers, and nothing sets it before the first song.** Until then it would run
  on past the end. `start_sound` puts three instructions in front of the interrupt, for its first run, that set it.
- 0x1258b8(1) starts it, after waiting (for ever) for the codec's clock, and 0x12588c(1) stops it. Paused songs are stopped
  that way, but keep their place in the ring, so for them the player has to be stopped first.
- The codec, a WM8731, is set up at startup and stays on after songs. Its registers' last values are at 0x44be49c. 0x13fc38(8) sets it up
  again and **turns the volume nearly all the way up**; 0x1403d0(2, left, right) is the volume, and what it was is at 0x4449e06.
- Worked out from Frogger's notes on its headphone clicks (MIT), which don't use the ring when nothing is playing.

## Music player and headphones

- State: 0 stopped, 1 playing, 2 paused (0x764b4). Play/pause is 0xe9ad0, which goes to 0xb8488 to pause and
  0xb8548 to resume; 0xa756c(1) updates the screen. *Read, and called with a faked state; never with music.*
- Apple's own "if playing, pause" is at 0x8e4ac, for when an accessory is unplugged, and at 0xe47d0. Ours copies the first.
- `HPhoneDetTask` (loop 0x58e9c, handler 0x8d470) watches a headphone pin, but gives up unless 0x1193c0
  names one, which it does only for the 2G: 0x20, meaning port B, bit 0. We return 0x30, port C, bit 0,
  the 3G's according to Rockbox. The task then sends 0x33000013 unplugged, 0x33000012 plugged in.
- 0x13b91c is where the remote control's task asks if headphones are in. It is forced to "no", which is what a 3G
  always got, so that nothing else changes.
- Volume and play buttons on modern earphones: the 3G's socket has no microphone contact, so there's
  nothing to read. Its remote uses a separate connector beside the socket.

## Going from screen to screen (seen)

For the menu in Now Playing, `system/nowplaying.c`. Names are in `system/os.h`.

- What a menu item, a key or a screen's opening does is a script, found by id at 0x191dcc + id. 0x9d89c runs one.
- The navigator (an object with vtable 0x28764, in the list at app_object() + 0x2c) keeps the open screens as a chain from
  +0x104: {vtable, below, id of its set-up script, id of the one for leaving}. 0xc054c opens one, 0xbac80 goes back
  to a given one. Going back runs the set-up script of each on the way.
- 0x1fbc8(navigator, 0 down / 2 held / 3 up, key, script) binds a key for the screen on top. Holding Select is unused in Now
  Playing, so we bind it there each time that screen is set up (0x1ce2), to Notes' script, and see where it came from.
- The library ([0x43580c] + 0x1c) has the lists being looked at: artists +0x880, albums +0x890, songs +0x898, each with its
  count after it. The first two hold the ids that songs have at +0x28 and +0x30. "All" is row 0 and isn't in them.
- Going to an artist is done as a person would: back to the main menu, then Music, Artists, choose the row, pick it. So
  everything Apple keeps track of is right. The rows are chosen with the list's method 0xd609c.
- Albums with the same name are one album to Apple's Albums list, whoever they're by.
- 0x506ec copies a list item to the end of a playlist, On-The-Go being library +0x48. Not used: the owner dropped it.

## Solitaire (seen)

For the long press, `system/solitaire.c`. The game object stays at 0x41fea8. Each pile is 0x34 bytes with its count at +8:
turned cards +0x5c, the four at the top +0x90, seven columns +0x160, stock +0x2cc, the hand +0x304. The places the hand can
go are at +0x33c, their count +0x340, the chosen one +0x354. +0x360 says a game is on.

- A card: +0 its pile, +4 rank 1 to 13, +8 suit (1 hearts, 2 diamonds, 3 clubs, 4 spades, 0 is the pile's own place),
  +0xc face up, +0xd marked by the hand.
- 0x43b30 counts a pile, 0x8349c is its last card, 0x62088 takes that, 0x36788 puts one, 0x6b14c turns one over.
- Scripts: 0x2002 sets the screen up, 0x1ffa gets keys and the wheel with the message as its argument. The game acts when
  Select is let go. The end of that, from 0x33cf0, looks for a win, draws, and works out where the hand can go.
- The pause between cards is the OS's own timer for held buttons, 0x380468: with the key at 0x3803c9, a period in ms (0xadf3c)
  and a start (0xadf90), another `kHld` comes, even if the button is up. The next button to go down stops it.
- On the 4G and the minis the game's fields from +0x5c on are 8 further, the addresses are at the end of each model's header, and
  the scripts are 0x230e and 0x2306, or 0x20be and 0x20b6. A button counts as held after a second there. The key is at the timer's
  address - 0x9f; the word at - 0x88 is a lock, and writing there crashes.

## A freeze that is only in the emulators

Choose Shuffle Songs, press Menu, choose Shuffle Songs again: it freezes in clicky and in emupod, with Apple's unpatched
software too. The owner could not make it happen on the real iPod. So it's something both emulators get wrong, not ours to fix
in the firmware. What was seen in clicky:

- About 0.2 s after the second song starts, something writes over the interrupt vectors at address 0, as if through a null pointer.
  The next interrupt then goes nowhere. The first writes come from 0x4000e1d4 and 0x4000c138 in the fast memory, where the
  MP3 decoder is (`sys.board.watch` in headless3g.rs records writes to a range).
- Probably how the second CPU is stopped and started between songs. Not proved.
- It isn't the headphone change at 0x1193d4, which looked guilty for a while: with other steps (play the last song in Songs, then
  Shuffle Songs) only software with that change froze. Compare with --stock on exactly the same steps first.
- Nor separate or shared song files, headphones in or out, or the CPU's speed. A disk delay of 0.3 ms avoided it, 0, 1, 3 and 10 didn't.

## What the emulator needed (seen)

In `clicky-core/src/sys/ipod3g/mod.rs`. It starts the OS directly, without the boot ROM. Each took a while to find:
the clock chip must report locked at reset; the FireWire chip at 0x30000000 must say its reset is done; the
RAM window mask is 0x3a000000; the disk must interrupt after commands 0x90 and 0xc6; the hardware
id is at sysinfo +0x128; the second serial port must interrupt when empty or sound hangs. 
Sound: the second CPU signals the first through 0xc8004010 (interrupt 18), waits for the codec's left/right clock on port D bit 6,
and feeds the FIFO at 0xc0002540 from a fast interrupt (5), asking 0xc000251c how much room there is. The emulator throws the
sound away but takes it at the right speed. Worked out with help from Frogger's notes and emulator patches (MIT).

## Finding things

    tools/fw.py find 'some text'         then  words ADDRESS  for what uses it
    tools/fw.py dis 9d8a0-40
    tools/fw.py callers ab774            direct calls only; see the note on tables above
    TRACE=ab774 tools/emu.py --stock 9 @games          who calls it, with what
    FIND=Solitaire tools/emu.py --stock 9 @games       what gets handed a string

To find code that only one feature uses, record what runs with and without it (`T:cov:start`, `T:cov:FILE`)
and compare with `tools/fw.py only`. That is how the space for the loader was found.

## The 4G's software 3.1.1 (seen, in the emulator only)

The same OS two years on. Most functions, objects, messages, key codes and the title label are the same but for their addresses,
which are in `system/ipod4g.h`; the changes to it are in `firmware/mkpatch4g.py`. iPod_4.3.1.1 and iPod_10.3.1.1 hold the same
file. What differs:

- PP5020: registers are at 0x60000000 and 0x70000000. RAM is at 0x10000000; the OS maps it at 0 as well and runs its code there,
  but uses its data and the heap at the high addresses. 0x14000000 is the same RAM without the cache. The cache goes by address,
  so use one address for one thing: ours are all high.
- The first megabyte is protected, as the first two are on the 3G.
- The firmware file's directory counts from a sector later (`os_at` in `patch.py`).
- 0x10356f14 to 0x10390000 is untouched, also with music playing: 228 KB. The system is at 0x10358000, apps at 0x10360000.
- `fs_stat` fills in a smaller struct: a folder has 1 at +0x28.
- The buttons are read by the OS from the wheel's controller, so `held` remembers the key messages. `key_class` also returns 8
  and 9, for a key 0x46 that this iPod doesn't have.
- Commands: Notes 0x2442, Brick 0x22aa, Parachute 0x22ca, Games 0x1ece, Extras 0x1ec6.
- The beeper's pitch is 91225 divided by the number given, according to Rockbox; not checked by ear.
- Two of clicky's bugs with the disk (an interrupt too many) stopped Mac disks and music from working; fixed in our patch. The
  record that says which model it is must start with 'IsyS' at 0x40017f18.
- While charging, the OS draws the battery over an app that has the whole screen.
- **Player:** the names and places are in `system/os.h` and the model's header, `AT_...` where the loader changes something. The OS
  keeps a song's place itself if the song asks for it (+0xa6, bit 2), so ours only sets that for long ones. It writes Play Counts
  when a song has loaded, 1.7 s after it starts, and at a full shutdown; not when a song stops, nor when the iPod sleeps, which keeps
  it in memory. An entry is 20 bytes here, with the place at +8, and the file is ignored unless its count is that of all songs.
- **Unplugged headphones:** a song pauses, without us. The function that does it (0x7a738 on the first mini) skips board 4, the first mini.
- **The album on the minis** (`system/album.c`): layouts are `View` resources, a count and then parts, each with its size, type,
  what it shows and four edges. 0x3312 is the text in Now Playing: 0x3320 title, 0x3321 artist, 0x3322 album. The minis' has no
  third part, but their code still answers for it. The lines are made once, 2.2 s after the start, and only moved after
  that, so a new one has to be there before: `album.c` runs as the first song is read. So with no songs yet, the album shows from
  the next start. 0x3313 is the same for audiobooks with chapters (*not tried*).
- **Sound in the headphones** (`system/sound_dma.c`): songs go out by DMA. The audio device is an object that takes messages: open,
  format, run (0 go, 1 stop, 2 pause, 3 go on). When a piece is done the DMA channel tells the object at its +0x50, which starts the
  next, or silence. Ours takes that object's place. Two pieces have to be waiting before "go", and it has to be put back
  to stopped or paused afterwards, or it sends silence for ever and later songs don't start.
- **There are two audio devices**, and a function picks one by the board number: 4 and 7, the minis, have one, and 5, the 4G, the
  other. The wrong one answers 2 to everything and plays nothing. Inside, the output is at +0x1c and +0x38.
- Headphones are in if GPIO A's bit 7 is set (0x6000d030), which is Rockbox's.

## The minis' software 1.4.1 (seen, in the emulator only)

Nearly the 4G's: `tools/match_os.py` finds almost everything, and the same memory is free, so the system and the apps go at the same
addresses. The first mini's file (iPod_3.1.4.1) and HP's (iPod_6.1.4.1) hold the same OS. What differs from the 4G:

- The screen is 138x110, and a row of a picture is 36 bytes. Menus are in Espy Sans, with five rows of 18.
- Commands: Notes 0x21f2, Brick 0x205a, Games 0x1c7e, Extras 0x1c76.
- First mini: PP5020, board 0x40013. The buttons and the wheel are on GPIO pins, not the 4G's controller.
- Second mini: PP5022, board 0x70002. The pointer to the record that says which model it is lives at 0x4001ff1c, and the screen is on
  a serial port: 0x74 starts a command and 0x76 data.

The loader's code is where Notes' Instructions were, in most languages (`firmware/loadermini1.ld` and the others list them). Nothing else uses them: the file the OS makes holds only
`<INSTRUCTIONS>`, which Apple's Notes replaced with the text. Ours takes it for a tag and shows a blank note, on every model.

## Cards over 137 GB

The 4G's and the minis' OS can address them: it reads the drive's 48-bit size and has the commands for it (0x25, 0x35, 0xea). The 3G's
can't. Disk mode has its own code, which is encrypted in the updater and wasn't looked at, and nothing here has run on such a card. Other people's minis do: one was restored by iTunes onto 256 GB
(forums.macrumors.com/threads/1843060). `partition.sh` asks for the model over 137 GB.

## When only a real iPod crashes

After an exception the OS calls what's at 0x37b0dc, if that isn't 0, and then restarts (0x132e6c). It passes the kind in r0: 1
undefined instruction, 3 prefetch abort, 4 data abort. The stack pointer is at r0-r12 and then the address, plus 4, or 8 for a
data abort. The threads run in mode 0x13. So a test version of the system can switch to that mode, write the registers and the
stack to a file, and restart. That found the one in AGENTS.md about loops, in one go.
