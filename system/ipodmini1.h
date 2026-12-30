/* Where things are in the iPod mini software 1.4.1, first generation (Apple's and HP's are the same). Included by os.h. It is nearly the 4G's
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
#define FONT_TABLE    { { (const void **)0x319868, 12 },    /* Espy Sans bold, which Apple's menus use here */ \
                        { (const void **)0x319858, 11 },    /* Espy Sans 10 */ \
                        { (const void **)0x319318, 9 },     /* Pixo */ \
                        { (const void **)0x319350, 15 } }

/* drawing */
#define port_init     OS(0x0eedf0, void, Port *)
#define port_attach   OS(0x0644fc, void, View *, Port *)
#define port_target   OS(0x0c39a8, void, Port *, void *bits, Rect *)
#define SCREEN_BITS   (*(void **)0x103cdc98)
#define port_clip     OS(0x05e76c, void, Port *, Rect *)
#define port_free     OS(0x0f9744, void, Port *, int)
#define view_bounds   OS(0x0932cc, void, View *, Rect *)
#define view_redraw   OS(0x08bfa8, void, View *)
#define fill_rect     OS(0x09ed20, void, Port *, Rect *)
#define draw_text     OS(0x0588cc, void, Port *, const char *, int max_width, int align)
#define measure_text  OS(0x095f6c, int, Port *, const char *)
#define FONT_CHICAGO  ((const void *)0x25e8b0)
#define MAP_CHICAGO   ((const void *)0x25e6b8)
#define PICTURE       ((u8 *)0x103cdccc)
#define show_picture  OS(0x0bd16c, void, int unused, const Rect *)
#define MENU_ARROW    ((const u8 *)0x196630)

/* events and timing */
#define view_event    OS(0x07d030, int, View *, Msg *)
#define wheel_delta   OS(0x08a288, int, Msg *)
#define key_class     OS(0x097698, int, void *, Msg *)    /* 8 and 9 as well, for a key this iPod doesn't have */
#define app_object    OS(0x09a1ec, u8 *, void)
#define timer_period  OS(0x0c6c1c, void, void *, u32)
#define timer_start   OS(0x0cb898, void, void *)
#define cancel_hold() OS(0x09a6a4, void, u32)(0x103c9fbc)
static inline void hold_again(int key, u32 ms) {              /* a kHld for this key in that time, down or not */
    *(volatile u8 *)0x103c9f1d = key;
    OS(0x09a59c, void, u32, u32)(0x103c9fbc, ms);
    OS(0x09a5d4, void, u32)(0x103c9fbc);
}
#define USEC          (*(volatile u32 *)0x60005010)

/* sound */
#define os_tone       OS(0x0a0f50, int, u32 divisor, u32 usec)
#define os_click      OS(0x0dd5c4, void, void)
#define CLICKER       (*(volatile u32 *)0x104197c8)

/* files */
#define main_volume   OS(0x09d048, u32, void)
#define fs_open       OS(0x09d708, int, u32 vol, const char *path, int mode)
#define fs_read       OS(0x09d7d8, int, int fd, void *, int)
#define fs_write      OS(0x09dbcc, int, int fd, const void *, int)
#define fs_seek       OS(0x09d8b8, int, int fd, int offset, int whence)
#define fs_flush      OS(0x09cf1c, int, int fd)
#define fs_close      OS(0x09c934, int, int fd)
#define fs_mkdir      OS(0x09d48c, int, u32 vol, const char *path, int)
#define fs_stat       OS(0x09d258, int, u32 vol, const char *path, u8 *info)
#define STAT_SIZE     0x40
#define STAT_FOLDER(info) ((info)[0x28])
#define dir_open      OS(0x09da78, int, u32 vol, const char *path, int)
#define dir_read      OS(0x09ce58, int, int dir, char *name, int size)
#define dir_close     OS(0x09cf78, int, int dir)

/* screens */
#define BRICK_VT      0x20ec8
#define LABEL_VT      0x28d30
#define OPEN_NOTES    0x21f2
#define OPEN_BRICK    0x205a

/* the music player */
#define OS_APP        (*(u8 **)0x1041e7e4)
#define player        (*(void **)(OS_APP + 0x1c))
#define player_state  OS(0x068cec, int, void *)
#define player_stop   OS(0x03ed0c, int, void *)
#define TABLE_TEXT    0x072e8c
#define table_text    OS(TABLE_TEXT, int, u8 *table, u32 id, u16 *to)
#define utf8          OS(0x047634, void, int unused, char *to, const u16 *from)
#define db_open       OS(0x093744, void, u8 *)
#define db_close      OS(0x0d8010, void, u8 *)
#define read_text(stream, again, n, kind, table, id) OS(0x0b1e00, int, void *, int, int, u8 *, u32 *)(stream, n, kind, table, id)
#define list_order    OS(0x039f8c, int, u8 *list, int order)
#define count_playlists OS(0x0c81c0, void, u8 *app)
#define remove_item   OS(0x04f2c4, int, u8 *item)
#define sort_artist   OS(0x03c500, void, u8 *song)
#define os_alloc      OS(0x096398, void *, u32)
#define os_free       OS(0x0961b4, void, void *)
#define run_script    OS(0x08c330, int, u32 id, void *message)
#define empty_message OS(0x0eee38, void *, void *, u32 what)
#define handlers(it)  OS(0x0e5ae4, void, u32 *it, void *list, int)(it, *(void **)(app_object() + 0x2c), -2)
#define next_handler  OS(0x098c70, int, u32 *it, u8 **)
#define end_handlers(it) OS(0x0f50a4, void, u32 *it, int)(it, 0)
#define NAVIGATOR_VT  0x223e8
#define close_until   OS(0x0a4d2c, void, u8 *nav, u32 id)
#define bind_key      OS(0x01b8b8, void, u8 *nav, int when, int key, u32 script)
#define LIST_CHOOSE   0x0bf29c
#define LIST_CHOOSE_AT 0x140
#define QUIET_AT      0x10357ff0
enum { MAIN_MENU = 0x1b1a, NOW_PLAYING = 0x1d2e, OPEN_MUSIC = 0x1e0e, OPEN_ARTISTS = 0x1e9a, OPEN_ALBUMS = 0x1e5e,
       PICK_ARTIST = 0x1ea6, PICK_ALBUM = 0x1e66 };

/* sound in the headphones: system/sound_dma.c */
#define AUDIO         ((u8 *)0x14503d8c)
#define AUDIO_OUTPUT  0x1c
#define audio_message OS(0x1429bc, int, u8 *, void *)
#define audio_write   OS(0x157604, int, u8 *, u32 from, u32 size)
#define set_volume    OS(0x0a3cf4, int, u8 *music, int volume, int balance, int anyway)
#define AUDIO_OPEN    0x20c68
#define AUDIO_FORMAT  0x2338c
#define AUDIO_RUN     0x229c8

/* where the loader changes the OS for the music player */
#define AT_SONGS_LOAD   0x0aff90
#define AT_SONG_TEXT    0x0b045c
#define TEXT_DONE       0x0b072c
#define AT_SONG_READ    0x0b0758
#define AT_STORED_ORDER 0x0b1360
#define ORDER_OF        0x04b4ac
#define AT_ARTIST_SHOWN 0x0da1b4
#define AT_SONG_LOADS   0x0a3690
#define AT_SONG_STARTS  0x0a37bc
#define AT_SONG_LEFT    0x0c4b24
#define AT_COUNTS_SAVED 0x0ddc1c
#define AT_SHOW_PICTURE 0x0bd16c
#define OS_MARKER       0x1033ece4

/* Solitaire: system/solitaire.c says what these do */
#define GAME          ((u8 *)0x10419fa8)
#define pile_last     OS(0x073dec, u8 *, u8 *pile)
#define pile_take     OS(0x056b54, u8 *, u8 *pile)
#define pile_put      OS(0x030434, void, u8 *pile, u8 *card)
#define pile_turn_up  OS(0x05eb50, void, u8 *pile, int)
#define card_mark     OS(0x0c6458, void, u8 *card, int on)
#define GAME_MOVED    0x2e3c4
enum { SOLITAIRE = 0x20be, SOLITAIRE_KEY = SOLITAIRE - 8 };

/* the resources: layouts, text and so on. system/album.c */
#define RESOURCES     0x19260c
