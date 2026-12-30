/* The menu that opens when Select is held in Now Playing: go to the song's artist or album.
 * It uses the Apps screen. */
enum { ARTIST, ALBUM };
static int held_in_now_playing KEEP = 0;
static int actions, going, select_down; /* going: 1 + the list to go to */
static u8 kind[2], *song_item;

static u8 *navigator(void) {
    u32 it[5];
    u8 *h, *found = 0;
    handlers(it);
    while (!found && next_handler(it, &h))
        if (WORD(h, 0) == NAVIGATOR_VT)
            found = h;
    end_handlers(it);
    return found;
}

static u8 *playing(void) {
    u8 *prefs = (u8 *)WORD(LIBRARY, LIB_PREFS), *music = prefs ? (u8 *)WORD(prefs, PREFS_PLAYER) : 0;
    u8 *item = music ? (u8 *)WORD(music, PLAYER_ITEM) : 0;
    return item && WORD(item, ITEM_SONG) ? item : 0;
}

#if MODEL == 3
#include "solitaire.c"
#else
enum { SOLITAIRE_KEY = -1 };
static void solitaire(int id, Msg *m) {}
#endif
#include "hide.c"

/* Anything with a script is about to happen */
static int on_script(int id, void *args) {
    u8 *nav;
    hide_songs();
    solitaire(id, args);
    if (id == NOW_PLAYING && (nav = navigator()))
        bind_key(nav, WHEN_HELD, K_SELECT, OPEN_NOTES);
    else if (id == OPEN_NOTES) {
        held_in_now_playing = (nav = navigator()) && NAV_TOP(nav) && NAV_TOP(nav)->id == NOW_PLAYING;
        u8 *item = held_in_now_playing ? playing() : 0, *song = item ? (u8 *)WORD(item, ITEM_SONG) : 0;
        if (held_in_now_playing && !(song && (WORD(song, SONG_ARTIST) || WORD(song, SONG_ALBUM)))) {
            held_in_now_playing = 0;
            return NOW_PLAYING;              /* nowhere to go: stay */
        }
    }
    else if (!on_the_go && args && id != SOLITAIRE_KEY && ((Msg *)args)->what == M_HELD && ((Msg *)args)->code >> 16 == K_SELECT)
        return DO_NOTHING;                   /* all that Apple uses it for is adding to On-The-Go */
    return id;
}

static void add_action(int what, const char *name) {
    kind[count] = what;
    copy(names[count++], name, NAME);
}

static int open_actions(void) {
    u16 text[256];
    char title[32 * 3 + 1];
    song_item = playing();
    if (!song_item)
        return 0;
    u8 *song = (u8 *)WORD(song_item, ITEM_SONG), *db = (u8 *)WORD(LIBRARY, LIB_DATABASE);
    count = 0;
    if (WORD(song, SONG_ARTIST))
        add_action(ARTIST, "Go to Artist");
    if (WORD(song, SONG_ALBUM) && is_in(song, (u8 **)(db + 0x2c), 1))        /* not from a hidden list */
        add_action(ALBUM, "Go to Album");
    text[0] = 0;
    db_open(db);
    table_text(db + DB_TITLES, WORD(song, SONG_TITLE), text);
    db_close(db);
    text[1 + (text[0] < 32 ? text[0] : 32)] = 0;
    utf8(0, title, text + 1);
    actions = 1;
    mode = LIST;
    sys_title(title, "");
    sys_redraw();
    return 1;
}

static void choose_row(int row) {
    View *list = *(View **)(app_object() + 0x28);
    u32 vt = list ? WORD(list, 0) : 0;
    if (vt && vt + WORD(vt, LIST_CHOOSE_AT) == LIST_CHOOSE)
        ((void (*)(View *, int))LIST_CHOOSE)(list, row);
}

/* Which row of a list this is, counted from 0, or -1 */
static int find_row(int list, u32 id) {
    u8 *lib = LIBRARY;
    u32 *ids = (u32 *)WORD(lib, list);
    int n = WORD(lib, list + 4);
    for (int i = 0; ids && i < n; i++)
        if ((list == LIB_SONGS ? WORD(ids[i], ITEM_SONG) : ids[i]) == id)
            return i;
    return -1;
}

/* Open the list as if it had been picked in the menus, so that Menu goes back up through them. The
 * screen is left alone until the last step. */
static void go_to(u8 *nav, int album) {
    u32 song = WORD(song_item, ITEM_SONG), none[2];
    empty_message(none, 0);
    QUIET = QUIET_AT;
    close_until(nav, MAIN_MENU);
    run_script(OPEN_MUSIC, none);
    choose_row(1 + album);
    run_script(album ? OPEN_ALBUMS : OPEN_ARTISTS, none);
    int row = find_row(album ? LIB_ALBUMS : LIB_ARTISTS, WORD(song, album ? SONG_ALBUM : SONG_ARTIST));
    if (row >= 0)
        choose_row(row + 1);
    QUIET = 0;
    if (row < 0) {
        show_picture(0, &(Rect){ 0, 0, PICTURE_H - 1, SCREEN_W });
        return;
    }
    run_script(album ? PICK_ALBUM : PICK_ARTIST, none);
    row = album ? find_row(LIB_SONGS, song) : 1 + find_row(LIB_ALBUMS, WORD(song, SONG_ALBUM));
    if (row > 0)
        choose_row(row);
}

static void act(void) { going = 1 + kind[chosen]; }

/* Changing screens closes this one, so it waits for the next tick after Select is let go */
static int act_later(void) {
    u8 *nav = going && !select_down ? navigator() : 0;
    if (!nav)
        return 0;
    int album = going - 1 == ALBUM;
    going = 0;
    go_to(nav, album);
    return 1;
}
