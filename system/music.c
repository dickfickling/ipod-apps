/* A change to the music player: long songs start where they were left.
 * Loaded when the iPod starts, and called by the hooks in firmware/loader.c.
 *
 * Based on Frogger, https://github.com/jrvgr/frogger, under this license:
 *
 * MIT License
 *
 * Copyright (c) 2026 jrvgr
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#define WORD(base, at) (*(u32 *)((u8 *)(base) + (at)))

/* ---- long songs ----
 * Apple keeps the place in audiobooks, and saves it with the play counts. A flag on the song
 * being played turns that on. */
enum { LONG_MS = 20 * 60 * 1000, BACK_MS = 5000, END_MS = 15000, KEEP_PLACE = 0x40 };
static u8 *long_song KEEP = 0;               /* the one loaded, if it's long */

static int place(int ms, u8 *song) {         /* a finished one starts again */
    return ms + END_MS >= (int)WORD(song, SONG_LENGTH) ? 0 : ms;
}

static int on_load(int flags, void *song) {
    long_song = 0;
    if (!song || flags & KEEP_PLACE || WORD(song, SONG_LENGTH) < LONG_MS)
        return flags;
    long_song = song;
    return flags | KEEP_PLACE;
}

static int is_playing(void *music) {
    u8 *item = (u8 *)WORD(music, PLAYER_ITEM);
    return long_song && item && (u8 *)WORD(item, ITEM_SONG) == long_song;
}

static int on_start(int ms, void *music) {
    if (!is_playing(music))
        return ms;
    ms = place(ms, long_song);
    return ms > BACK_MS ? ms - BACK_MS : 0;
}

static int on_leave(int ms, void *song) { return song == long_song ? place(ms, song) : ms; }

/* The play counts are about to be saved, perhaps because the iPod is going to sleep mid-song */
static int on_counts(int lib, void *unused) {
    u8 *prefs = (u8 *)WORD(lib, 0), *music = prefs ? (u8 *)WORD(prefs, 4) : 0;
    if (!music || !is_playing(music) || !(WORD(music, PLAYER_FLAGS) & KEEP_PLACE))
        return lib;
    int ms = place(WORD(music, PLAYER_MS), long_song);
    if (ms != (int)WORD(long_song, SONG_PLACE)) {
        WORD(long_song, SONG_PLACE) = ms;
        prefs[COUNTS_CHANGED] = 1;
    }
    return lib;
}

static int unused(int value, void *what) { return value; }

__attribute__((section(".header.extras"), used)) const Extras extras = {
    EXTRAS_MAGIC, { unused, on_load, on_start, on_leave, on_counts },
};
