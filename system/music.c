/* Changes to the music player: jump by letter, and long songs that start where they were left.
 * Loaded when the iPod starts, and called by the hooks in firmware/loader.c.
 *
 * Both are based on Frogger, https://github.com/jrvgr/frogger, under this license:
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

/* ---- jump by letter ---- */
enum { MANY_ROWS = 40, FAST_US = 150000, FAST_MOVES = 3, ROWS_PER_LETTER = 3 };
static u32 moved_at[FAST_MOVES] KEEP = { 0 };
static int rows_owed KEEP = 0;

/* What Apple's sorting skips at the start of an artist, in any language */
static const char ARTICLES[] = "the |el |la |los |las |de |den |det |en |et |die |der |das |le |les |"
                               "il |lo |i |gli |het |een |o |a |os |as |";
/* U+00C0 to U+00DF without their accents, and the same 32 further on */
static const char PLAIN[] = "AAAAAAACEEEEIIIIDNOOOOO OUUUUYTS";

static const char *skip_article(const char *s) {
    const char *a = ARTICLES;
    while (*a) {
        int n = 0;
        while (a[n] != '|' && lower(s[n]) == a[n])
            n++;
        if (a[n] == '|')
            return s + n;
        while (*a++ != '|')
            ;
    }
    return s;
}

/* A to Z; # for numbers, which come first; [ for other alphabets, which come last.
 * Punctuation doesn't count. */
static int first_letter(const char *s) {
    for (; *s; s++) {
        int c = (u8)*s;
        if (c == 0xc3)
            c = PLAIN[*++s & 31];
        else if (c == 0xc2)
            s++;
        else if (c >= 0x80)
            return '[';
        if (c >= '0' && c <= '9')
            return '#';
        c = lower(c);
        if (c >= 'a' && c <= 'z')
            return c - 32;
    }
    return '#';
}

static int row_letter(int list, int row) {
    const char *s = 0;
    if (list != LIST_SONGS && !row)
        return '#';                          /* All */
    list_label(music_ui, 0x53747220, list, row, &s);
    if (!s)
        return '#';
    return first_letter(list == LIST_ARTISTS ? skip_article(s) : s);
}

/* The first row from lo up to hi with this letter or a later one */
static int find_letter(int list, int lo, int hi, int letter) {
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (row_letter(list, mid) < letter)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

/* Which alphabetical list this is, or 0. Playlists and albums are in an order of their own. */
static int sorted_list(int rows) {
    u8 *lib = LIBRARY;
    if (WORD(lib, LIB_PLAYLIST))
        return 0;
    switch (WORD(lib, LIB_LEVEL)) {
    case 1: return rows == (int)WORD(lib, LIB_ARTISTS) + 1 ? LIST_ARTISTS : 0;
    case 3: return rows == (int)WORD(lib, LIB_ALBUMS) + 1 ? LIST_ALBUMS : 0;
    case 4: return rows == (int)WORD(lib, LIB_SONGS) ? LIST_SONGS : 0;
    }
    return 0;
}

/* The wheel is about to move a list by step rows; returns how many instead */
static int on_roll(int step, void *widget) {
    int rows = WORD(widget, LIST_ROWS), list;
    if (!step || rows < MANY_ROWS || !(list = sorted_list(rows)))
        return step;
    for (int i = 0; i < FAST_MOVES - 1; i++)
        moved_at[i] = moved_at[i + 1];
    moved_at[FAST_MOVES - 1] = USEC;
    if (!moved_at[0] || USEC - moved_at[0] > FAST_US) {
        rows_owed = 0;
        return step;
    }
    if ((rows_owed ^ step) < 0)
        rows_owed = 0;
    rows_owed += step;
    if (rows_owed > -ROWS_PER_LETTER && rows_owed < ROWS_PER_LETTER)
        return 0;
    rows_owed = 0;
    int row = list_row(widget), to;
    if (row < 0 || row >= rows)
        return step;
    int letter = row_letter(list, row);
    if (step > 0) {
        to = find_letter(list, row + 1, rows, letter + 1);
        if (to == rows)
            to--;
    } else {
        to = find_letter(list, 0, row, letter);
        if (to == row && row)
            to = find_letter(list, 0, row, row_letter(list, row - 1));
    }
    return to - row;
}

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

__attribute__((section(".header.extras"), used)) const Extras extras = {
    EXTRAS_MAGIC, { on_roll, on_load, on_start, on_leave, on_counts },
};
