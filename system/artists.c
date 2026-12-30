/* Album artists. Apple's software doesn't know them. Here each song goes under its album artist, if it has one, as the
 * songs are loaded, so everything of Apple's that lists or sorts by artist uses that. The song's own artist is kept for
 * Now Playing.
 *
 * Syncing apps store the songs in order of artist, and that's their own artist, so the OS is told to sort them itself.
 *
 * How RainbOS does it was a help: https://github.com/rainbos-ipod/rainbos-extensions (GNU GPL, version 3). */
enum { TEXT_ALBUM_ARTIST = 22, BY_ARTIST = 7, NO_ORDER = 0xff };

typedef struct { u8 *song; u32 artist; } Guest;                  /* a song and its own artist */
static Guest *guests KEEP = 0;
static int guest_count KEEP = 0, guest_room KEEP = 0;
static u32 album_artist KEEP = 0;                                /* of the song that's being read */
static Guest asked KEEP = { 0, 0 };                              /* the last answer */

static int on_album_artist(int song, void *stream) {
    album_artist = 0;
    return read_text(stream, stream, 1, TEXT_ALBUM_ARTIST, (u8 *)WORD(song, 0) + DB_ARTISTS, &album_artist);
}

static int keep_guest(u8 *song, u32 artist) {
    if (guest_count == guest_room) {
        int room = guest_room ? guest_room * 2 : 256;
        Guest *more = os_alloc(room * sizeof(Guest));
        if (!more)
            return 0;
        for (int i = 0; i < guest_count; i++)
            more[i] = guests[i];
        if (guests)
            os_free(guests);
        guests = more;
        guest_room = room;
    }
    guests[guest_count++] = (Guest){ song, artist };
    return 1;
}

static int on_song(int song, void *index) {
    if (!index) {                                                /* the first: a new library */
        add_album();
        guest_count = 0;
        asked.song = 0;
        new_library = (u8 *)WORD(song, 0);
    }
    u32 artist = album_artist;
    album_artist = 0;
    if (artist && artist != WORD(song, SONG_ARTIST) && keep_guest((u8 *)song, WORD(song, SONG_ARTIST))) {
        WORD(song, SONG_ARTIST) = artist;
        sort_artist((u8 *)song);
    }
    return 0;
}

static int on_order(int order, void *unused) { return order == BY_ARTIST && guest_count ? NO_ORDER : order; }

static int on_artist(int at, void *artist) {
    u8 *song = (u8 *)at;
    if (song != asked.song) {
        asked = (Guest){ song, (u32)artist };
        for (int i = 0; i < guest_count; i++)
            if (guests[i].song == song && guests[i].artist)
                asked.artist = guests[i].artist;
    }
    return asked.artist;
}

__attribute__((section(".header.library"), used)) const LibraryHooks library_hooks = {
    LIBRARY_MAGIC, { on_album_artist, on_song, on_order, on_artist },
};
