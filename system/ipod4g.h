/* Where things are in iPod 4G (monochrome, click wheel) software 3.1.1. Included by os.h. The two versions of that iPod
 * have exactly the same OS. Its code runs at 0, and its data and the heap are used at 0x10000000 and up, which is the same
 * memory. The chip's cache doesn't know that they're the same, so everything of ours uses the high address. */
#define MUSIC 1                  /* see ipod3g.h */
#define LEND 0                   /* not yet */
#define SOUND 2
#define SOUND_ROOM    0x10380000 /* 0x8200 bytes of the same untouched memory */
#define SYSTEM_BASE   0x10358000 /* 0x10356f14 to 0x10390000 is untouched, also while playing music */
#define SYSTEM_ROOM   0x8000
#define APP_BASE      0x10360000
#define APP_ROOM      0x20000
#define HEAP_LOW      0x10420000
#define HEAP_MID      0x10600000
#define HEAP_TOP      0x12000000
#define LEFT_OF_LIVES 0x2621
#define TONE_CLOCK    91225
#define FONT_TABLE    { { (const void **)0x331a84, 13 },    /* Chicago 12 */ \
                        { (const void **)0x331a8c, 11 },    /* Espy Sans 10 */ \
                        { (const void **)0x331544, 9 },     /* Pixo */ \
                        { (const void **)0x33157c, 15 } }

/* drawing */
#define port_init     OS(0x0f745c, void, Port *)
#define port_attach   OS(0x066efc, void, View *, Port *)
#define port_target   OS(0x0ca9d8, void, Port *, void *bits, Rect *)
#define SCREEN_BITS   (*(void **)0x103cdcc8)
#define port_clip     OS(0x060ef0, void, Port *, Rect *)
#define port_free     OS(0x102318, void, Port *, int)
#define view_bounds   OS(0x0986d0, void, View *, Rect *)
#define view_redraw   OS(0x09107c, void, View *)
#define fill_rect     OS(0x0a4a38, void, Port *, Rect *)
#define draw_text     OS(0x05aed8, void, Port *, const char *, int max_width, int align)
#define measure_text  OS(0x09b440, int, Port *, const char *)
#define FONT_CHICAGO  ((const void *)0x271614)
#define MAP_CHICAGO   ((const void *)0x27147c)
#define PICTURE       ((u8 *)0x103cdcfc)
#define show_picture  OS(0x0c3f7c, void, int unused, const Rect *)
#define MENU_ARROW    ((const u8 *)0x1a964c)

/* events and timing */
#define view_event    OS(0x0813a8, int, View *, Msg *)
#define wheel_delta   OS(0x08f35c, int, Msg *)
#define key_class     OS(0x09cd38, int, void *, Msg *)    /* 8 and 9 as well, for a key this iPod doesn't have */
#define app_object    OS(0x09f9a8, u8 *, void)
#define timer_period  OS(0x0cdd84, void, void *, u32)
#define timer_start   OS(0x0d2bd0, void, void *)
#define cancel_hold() OS(0x09fe60, void, u32)(0x103c9fec)
static inline void hold_again(int key, u32 ms) {              /* a kHld for this key in that time, down or not */
    *(volatile u8 *)0x103c9f4d = key;
    OS(0x09fd58, void, u32, u32)(0x103c9fec, ms);
    OS(0x09fd90, void, u32)(0x103c9fec);
}
#define USEC          (*(volatile u32 *)0x60005010)

/* sound */
#define os_tone       OS(0x0a6e6c, int, u32 divisor, u32 usec)
#define os_click      OS(0x0e5090, void, void)
#define CLICKER       (*(volatile u32 *)0x10419c80)

/* files */
#define main_volume   OS(0x0a2b60, u32, void)
#define fs_open       OS(0x0a3398, int, u32 vol, const char *path, int mode)
#define fs_read       OS(0x0a34a8, int, int fd, void *, int)
#define fs_write      OS(0x0a38e4, int, int fd, const void *, int)
#define fs_seek       OS(0x0a3588, int, int fd, int offset, int whence)
#define fs_flush      OS(0x0a2a34, int, int fd)
#define fs_close      OS(0x0a2188, int, int fd)
#define fs_mkdir      OS(0x0a2fa4, int, u32 vol, const char *path, int)
#define fs_stat       OS(0x0a2d70, int, u32 vol, const char *path, u8 *info)
#define STAT_SIZE     0x40
#define STAT_FOLDER(info) ((info)[0x28])
#define dir_open      OS(0x0a3790, int, u32 vol, const char *path, int)
#define dir_read      OS(0x0a2970, int, int dir, char *name, int size)
#define dir_close     OS(0x0a2a90, int, int dir)

/* screens */
#define BRICK_VT      0x20fd8
#define LABEL_VT      0x293bc
#define OPEN_NOTES    0x2442
#define OPEN_BRICK    0x22aa

/* the music player */
#define OS_APP        (*(u8 **)0x1041f138)
#define player        (*(void **)(OS_APP + 0x1c))
#define player_state  OS(0x06ba14, int, void *)
#define player_stop   OS(0x03f790, int, void *)
#define TABLE_TEXT    0x076c90
#define table_text    OS(TABLE_TEXT, int, u8 *table, u32 id, u16 *to)
#define utf8          OS(0x048984, void, int unused, char *to, const u16 *from)
#define db_open       OS(0x098b48, void, u8 *)
#define db_close      OS(0x0dfa74, void, u8 *)
#define read_text(stream, again, n, kind, table, id) OS(0x0b8880, int, void *, int, int, u8 *, u32 *)(stream, n, kind, table, id)
#define list_order    OS(0x03a768, int, u8 *list, int order)
#define count_playlists OS(0x0cf328, void, u8 *app)
#define remove_item   OS(0x0515e0, int, u8 *item)
#define sort_artist   OS(0x03ceb0, void, u8 *song)
#define os_alloc      OS(0x09b8e0, void *, u32)
#define os_free       OS(0x09b6fc, void, void *)
#define run_script    OS(0x091404, int, u32 id, void *message)
#define empty_message OS(0x0f74a4, void *, void *, u32 what)
#define handlers(it)  OS(0x0ed98c, void, u32 *it, void *list, int)(it, *(void **)(app_object() + 0x2c), -2)
#define next_handler  OS(0x09e310, int, u32 *it, u8 **)
#define end_handlers(it) OS(0x0fd824, void, u32 *it, int)(it, 0)
#define NAVIGATOR_VT  0x224f8
#define close_until   OS(0x0aad88, void, u8 *nav, u32 id)
#define bind_key      OS(0x01b964, void, u8 *nav, int when, int key, u32 script)
#define LIST_CHOOSE   0x0c60ac
#define LIST_CHOOSE_AT 0x140
#define QUIET_AT      0x10357ff0
enum { MAIN_MENU = 0x1d6a, NOW_PLAYING = 0x1f7e, OPEN_MUSIC = 0x205e, OPEN_ARTISTS = 0x20ea, OPEN_ALBUMS = 0x20ae,
       PICK_ARTIST = 0x20f6, PICK_ALBUM = 0x20b6 };

/* sound in the headphones: system/sound_dma.c */
#define AUDIO         ((u8 *)0x14504784)
#define AUDIO_OUTPUT  0x38
#define audio_message OS(0x14bdb4, int, u8 *, void *)
#define audio_write   OS(0x1608c4, int, u8 *, u32 from, u32 size)
#define set_volume    OS(0x0a9d50, int, u8 *music, int volume, int balance, int anyway)
#define AUDIO_OPEN    0x20d78
#define AUDIO_FORMAT  0x234ac
#define AUDIO_RUN     0x22ae8

/* where the loader changes the OS for the music player */
#define AT_SONGS_LOAD   0x0b6748
#define AT_SONG_TEXT    0x0b6c14
#define TEXT_DONE       0x0b6ee4
#define AT_SONG_READ    0x0b6f10
#define AT_STORED_ORDER 0x0b7c28
#define ORDER_OF        0x04d234
#define AT_ARTIST_SHOWN 0x0e1c80
#define AT_SONG_LOADS   0x0a96ec
#define AT_SONG_STARTS  0x0a9818
#define AT_SONG_LEFT    0x0cbbf0
#define AT_COUNTS_SAVED 0x0e57bc
#define AT_SHOW_PICTURE 0x0c3f7c
#define OS_MARKER       0x10356f10

/* Solitaire: system/solitaire.c says what these do */
#define GAME          ((u8 *)0x1041a8e8)
#define pile_last     OS(0x077bf0, u8 *, u8 *pile)
#define pile_take     OS(0x059160, u8 *, u8 *pile)
#define pile_put      OS(0x030c0c, void, u8 *pile, u8 *card)
#define pile_turn_up  OS(0x0612d4, void, u8 *pile, int)
#define card_mark     OS(0x0cd56c, void, u8 *card, int on)
#define GAME_MOVED    0x2ea68
enum { SOLITAIRE = 0x230e, SOLITAIRE_KEY = SOLITAIRE - 8 };
