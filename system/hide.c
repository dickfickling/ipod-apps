/* A playlist whose name starts with a dot keeps its songs to itself: they play from it, but aren't in Songs, Albums, Artists
 * and the rest, nor in Shuffle Songs. A song from an album that is in the library otherwise stays, so that albums keep theirs.
 *
 * All of those come from one list, the first playlist, with every song. So a song is hidden by taking it off that, as Apple's
 * software takes songs off On-The-Go. The dot isn't shown. */
enum { BY_ALBUM = 6, PL_NAMES = 0xb4, PL_LETTERS = 0xbc, SONG_ITEMS = 0x20, ITEM_NEXT = 0x28 };

static u8 *new_library KEEP = 0;                                 /* the database, when it has just been read */

static int is_in(u8 *song, u8 *const *lists, int n) {
    for (u8 *item = (u8 *)WORD(song, SONG_ITEMS); item; item = (u8 *)WORD(item, ITEM_NEXT))
        for (int i = 0; i < n; i++)
            if ((u8 *)WORD(item, 0) == lists[i])
                return 1;
    return 0;
}

/* No On-The-Go: not in Playlists, where it's the last, and holding Select on a song, an album or anything else with songs
 * doesn't add to it. A file brings it back. */
static u8 on_the_go KEEP = 1;

static void hide_on_the_go(void) {
    u8 *lib = LIBRARY, info[0x140];
    u32 *lists = (u32 *)WORD(lib, LIB_PLAYLISTS), n = WORD(lib, LIB_PLAYLISTS + 4);
    on_the_go = fs_stat(main_volume(), "Apps\\System\\On-The-Go", info) >= 0;
    if (!on_the_go && lists && n && lists[n - 1] == WORD(lib, LIB_ON_THE_GO)) {
        WORD(lib, LIB_PLAYLISTS + 4) = n - 1;
        count_playlists(OS_APP);
    }
}

static void hide_songs(void) {
    u8 *db = new_library, *hidden[8], *all = db ? (u8 *)WORD(db, 0x2c) : 0;
    int n = 0;
    new_library = 0;
    if (!all)
        return;
    hide_on_the_go();
    for (u8 *list = (u8 *)WORD(all, 0); list && n < 8; list = (u8 *)WORD(list, 0)) {
        u32 *names = (u32 *)WORD(list, PL_NAMES), *letters = (u32 *)WORD(list, PL_LETTERS);
        if (!names || !letters)
            continue;
        names = (u32 *)names[0] + 4;                             /* the third is its own: where it is, how long */
        if (names[1] > 2 && *(u16 *)(letters[0] + names[0]) == '.') {
            names[0] += 2, names[1] -= 2;
            hidden[n++] = list;
        }
    }
    if (!n)
        return;
    db_open(db);
    list_order(all, BY_ALBUM);
    u32 *order = (u32 *)WORD(all, PL_ORDERS + 4 * BY_ALBUM), *gone = order ? os_alloc(order[ORDER_COUNT] * 4 + 4) : 0;
    int count = 0;
    if (gone) {
        u32 *items = order + ORDER_ITEMS, songs = order[ORDER_COUNT];
        for (u32 i = 0, end; i < songs; i = end) {
            u32 album = WORD(WORD(items[i], ITEM_SONG), SONG_ALBUM);
            for (end = i + 1; end < songs && WORD(WORD(items[end], ITEM_SONG), SONG_ALBUM) == album; end++)
                ;
            for (u32 a = i; a < end; a++) {
                u8 *song = (u8 *)WORD(items[a], ITEM_SONG);
                int keep = !is_in(song, hidden, n);
                for (u32 b = i; album && !keep && b < end; b++) {
                    u8 *other = (u8 *)WORD(items[b], ITEM_SONG);
                    keep = WORD(other, SONG_ARTIST) == WORD(song, SONG_ARTIST) && !is_in(other, hidden, n);
                }
                if (!keep)
                    gone[count++] = items[a];
            }
        }
        for (int i = 0; i < count; i++)
            WORD(gone[i], 0) = 0;                                /* marked, for the next step only */
        for (int k = 0; k < ORDERS; k++)
            if ((order = (u32 *)WORD(all, PL_ORDERS + 4 * k))) {
                u32 left = 0;
                for (u32 i = 0; i < order[ORDER_COUNT]; i++)
                    if (WORD(order[ORDER_ITEMS + i], 0))
                        order[ORDER_ITEMS + left++] = order[ORDER_ITEMS + i];
                order[ORDER_COUNT] = left;
#if MODEL != 3
                order[ORDER_USED] = left;
#endif
            }
        for (int i = 0; i < count; i++) {
            WORD(gone[i], 0) = (u32)all;
            remove_item((u8 *)gone[i]);
        }
        os_free(gone);
    }
    db_close(db);
}
