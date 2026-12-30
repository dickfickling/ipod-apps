/* Where things are in the iPod mini software 1.4.1, second generation. Included by os.h. It is nearly the 4G's
 * 3.1.1: see ipod4g.h. The screen is 138 by 110. Made by matching the two with tools/match_os.py. */
#define MUSIC 1                  /* see ipod3g.h */
#define LEND 0                   /* not yet */
#define SOUND 2
#define SOUND_ROOM    0x10380000 /* 0x8200 bytes of the same untouched memory */
#define SYSTEM_BASE   0x10358000 /* 0x1033ed00 to 0x10390000 is untouched */
#define SYSTEM_ROOM   0x8000
#define APP_BASE      0x10360000
#define APP_ROOM      0x20000
#define HEAP_LOW      0x10420000
#define HEAP_MID      0x10600000
#define HEAP_TOP      0x12000000
#define LEFT_OF_LIVES 0x2621
#define TONE_CLOCK    91225
#define FONT_TABLE    { { (const void **)0x3194f4, 12 },    /* Espy Sans bold, which Apple's menus use here */ \
                        { (const void **)0x3194e4, 11 },    /* Espy Sans 10 */ \
                        { (const void **)0x318fd4, 9 },     /* Pixo */ \
                        { (const void **)0x31900c, 15 } }

/* drawing */
#define port_init     OS(0x0eef50, void, Port *)
#define port_attach   OS(0x064848, void, View *, Port *)
#define port_target   OS(0x0c3b40, void, Port *, void *bits, Rect *)
#define SCREEN_BITS   (*(void **)0x103cdc68)
#define port_clip     OS(0x05eab8, void, Port *, Rect *)
#define port_free     OS(0x0f98a4, void, Port *, int)
#define view_bounds   OS(0x093600, void, View *, Rect *)
#define view_redraw   OS(0x08c2dc, void, View *)
#define fill_rect     OS(0x09f054, void, Port *, Rect *)
#define draw_text     OS(0x058c18, void, Port *, const char *, int max_width, int align)
#define measure_text  OS(0x0962a0, int, Port *, const char *)
#define FONT_CHICAGO  ((const void *)0x25e56c)
#define MAP_CHICAGO   ((const void *)0x25e374)
#define PICTURE       ((u8 *)0x103cdc9c)
#define show_picture  OS(0x0bd46c, void, int unused, const Rect *)
#define MENU_ARROW    ((const u8 *)0x1962e8)

/* events and timing */
#define view_event    OS(0x07d364, int, View *, Msg *)
#define wheel_delta   OS(0x08a5bc, int, Msg *)
#define key_class     OS(0x0979cc, int, void *, Msg *)    /* 8 and 9 as well, for a key this iPod doesn't have */
#define app_object    OS(0x09a520, u8 *, void)
#define timer_period  OS(0x0c6db4, void, void *, u32)
#define timer_start   OS(0x0cba30, void, void *)
#define cancel_hold() OS(0x09a9d8, void, u32)(0x103c9f8c)
static inline void hold_again(int key, u32 ms) {              /* a kHld for this key in that time, down or not */
    *(volatile u8 *)0x103c9eed = key;
    OS(0x09a8d0, void, u32, u32)(0x103c9f8c, ms);
    OS(0x09a908, void, u32)(0x103c9f8c);
}
#define USEC          (*(volatile u32 *)0x60005010)

/* sound */
#define os_tone       OS(0x0a1284, int, u32 divisor, u32 usec)
#define os_click      OS(0x0dd724, void, void)
#define CLICKER       (*(volatile u32 *)0x10419798)

/* files */
#define main_volume   OS(0x09d37c, u32, void)
#define fs_open       OS(0x09da3c, int, u32 vol, const char *path, int mode)
#define fs_read       OS(0x09db0c, int, int fd, void *, int)
#define fs_write      OS(0x09df00, int, int fd, const void *, int)
#define fs_seek       OS(0x09dbec, int, int fd, int offset, int whence)
#define fs_flush      OS(0x09d250, int, int fd)
#define fs_close      OS(0x09cc68, int, int fd)
#define fs_mkdir      OS(0x09d7c0, int, u32 vol, const char *path, int)
#define fs_stat       OS(0x09d58c, int, u32 vol, const char *path, u8 *info)
#define STAT_SIZE     0x40
#define STAT_FOLDER(info) ((info)[0x28])
#define dir_open      OS(0x09ddac, int, u32 vol, const char *path, int)
#define dir_read      OS(0x09d18c, int, int dir, char *name, int size)
#define dir_close     OS(0x09d2ac, int, int dir)

/* screens */
#define BRICK_VT      0x21348
#define LABEL_VT      0x291b0
#define OPEN_NOTES    0x21f2
#define OPEN_BRICK    0x205a

/* the music player */
#define OS_APP        (*(u8 **)0x1041e7b4)
#define player        (*(void **)(OS_APP + 0x1c))
#define player_state  OS(0x069038, int, void *)
#define player_stop   OS(0x03f164, int, void *)
#define TABLE_TEXT    0x0731c0
#define table_text    OS(TABLE_TEXT, int, u8 *table, u32 id, u16 *to)
#define utf8          OS(0x047a8c, void, int unused, char *to, const u16 *from)
#define db_open       OS(0x093a78, void, u8 *)
#define db_close      OS(0x0d8170, void, u8 *)
#define read_text(stream, again, n, kind, table, id) OS(0x0b2114, int, void *, int, int, u8 *, u32 *)(stream, n, kind, table, id)
#define list_order    OS(0x03a404, int, u8 *list, int order)
#define count_playlists OS(0x0c8358, void, u8 *app)
#define remove_item   OS(0x04f610, int, u8 *item)
#define sort_artist   OS(0x03c958, void, u8 *song)
#define os_alloc      OS(0x0966cc, void *, u32)
#define os_free       OS(0x0964e8, void, void *)
#define run_script    OS(0x08c664, int, u32 id, void *message)
#define empty_message OS(0x0eef98, void *, void *, u32 what)
#define handlers(it)  OS(0x0e5c44, void, u32 *it, void *list, int)(it, *(void **)(app_object() + 0x2c), -2)
#define next_handler  OS(0x098fa4, int, u32 *it, u8 **)
#define end_handlers(it) OS(0x0f5204, void, u32 *it, int)(it, 0)
#define NAVIGATOR_VT  0x22868
#define close_until   OS(0x0a5060, void, u8 *nav, u32 id)
#define bind_key      OS(0x01bd38, void, u8 *nav, int when, int key, u32 script)
#define LIST_CHOOSE   0x0bf59c
#define LIST_CHOOSE_AT 0x140
#define QUIET_AT      0x10357ff0
enum { MAIN_MENU = 0x1b1a, NOW_PLAYING = 0x1d2e, OPEN_MUSIC = 0x1e0e, OPEN_ARTISTS = 0x1e9a, OPEN_ALBUMS = 0x1e5e,
       PICK_ARTIST = 0x1ea6, PICK_ALBUM = 0x1e66 };

/* sound in the headphones: system/sound_dma.c */
#define AUDIO         ((u8 *)0x14503d54)
#define AUDIO_OUTPUT  0x1c
#define audio_message OS(0x142a00, int, u8 *, void *)
#define audio_write   OS(0x157334, int, u8 *, u32 from, u32 size)
#define set_volume    OS(0x0a4028, int, u8 *music, int volume, int balance, int anyway)
#define AUDIO_OPEN    0x210e8
#define AUDIO_FORMAT  0x2380c
#define AUDIO_RUN     0x22e48

/* where the loader changes the OS for the music player */
#define AT_SONGS_LOAD   0x0b02a4
#define AT_SONG_TEXT    0x0b0770
#define TEXT_DONE       0x0b0a40
#define AT_SONG_READ    0x0b0a6c
#define AT_STORED_ORDER 0x0b1674
#define ORDER_OF        0x04b904
#define AT_ARTIST_SHOWN 0x0da314
#define AT_SONG_LOADS   0x0a39c4
#define AT_SONG_STARTS  0x0a3af0
#define AT_SONG_LEFT    0x0c4cbc
#define AT_COUNTS_SAVED 0x0ddd7c
#define AT_SHOW_PICTURE 0x0bd46c
#define OS_MARKER       0x1033ec3c

/* Solitaire: system/solitaire.c says what these do */
#define GAME          ((u8 *)0x10419f78)
#define pile_last     OS(0x074120, u8 *, u8 *pile)
#define pile_take     OS(0x056ea0, u8 *, u8 *pile)
#define pile_put      OS(0x0308ac, void, u8 *pile, u8 *card)
#define pile_turn_up  OS(0x05ee9c, void, u8 *pile, int)
#define card_mark     OS(0x0c65f0, void, u8 *card, int on)
#define GAME_MOVED    0x2e83c
enum { SOLITAIRE = 0x20be, SOLITAIRE_KEY = SOLITAIRE - 8 };

/* the resources: layouts, text and so on. system/album.c */
#define RESOURCES     0x1922c4
