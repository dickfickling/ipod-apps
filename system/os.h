/* The parts of Apple's OS that this project calls.
 * Every address is for iPod 3G software 2.3. Apps never see this file. */
#pragma once
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef struct { int top, left, bottom, right; } Rect;
typedef struct {
    int x, y;                 /* pen; y is the text baseline */
    int _8[2];
    u8 mode, rgb[3];          /* 0 copy, 1 black on top, 3 white on top */
    int _14[3];
    const void *font, *charmap;
    int _28[8];
} Port;
typedef struct { void *vt; u32 what, a, b, code; } Msg;
typedef u8 View;

#define OS(addr, ret, ...) ((ret(*)(__VA_ARGS__))(addr))

/* drawing */
#define port_init     OS(0x100304, void, Port *)
#define port_attach   OS(0x071e04, void, View *, Port *)
#define port_target   OS(0x0d962c, void, Port *, void *bits, Rect *)     /* where its drawing goes, and how much of that */
#define SCREEN_BITS   (*(void **)0x383544)
#define port_clip     OS(0x06ac70, void, Port *, Rect *)
#define port_free     OS(0x10a4e4, void, Port *, int)
#define view_bounds   OS(0x0a4bc4, void, View *, Rect *)
#define view_redraw   OS(0x09d680, void, View *)
#define fill_rect     OS(0x0b40c0, void, Port *, Rect *)
#define draw_text     OS(0x064190, void, Port *, const char *, int max_width, int align)
#define measure_text  OS(0x0a9bb4, int, Port *, const char *)
#define FONT_CHICAGO  ((const void *)0x1c389c)
#define MAP_CHICAGO   ((const void *)0x1c372c)

/* the screen's memory: 128 rows of 160 pixels, 2 bits each. Drawing goes here, and then to the display */
#define PICTURE       ((u8 *)0x3835a0)
enum { PICTURE_W = 40, PICTURE_H = 128 };            /* bytes, rows */
#define show_picture  OS(0x0d2db4, void, int unused, const Rect *)

/* events and timing */
#define view_event    OS(0x08ccb8, int, View *, Msg *)
#define wheel_delta   OS(0x09b3d8, int, Msg *)
#define key_class     OS(0x0ab574, int, void *, Msg *)
#define app_object    OS(0x0adb8c, u8 *, void)
#define timer_period  OS(0x0dca54, void, void *, u32)
#define timer_start   OS(0x0e3a3c, void, void *)
#define cancel_hold() OS(0x0ae074, void, u32)(0x380468)   /* no kHld for the button that's down */
#define USEC          (*(volatile u32 *)0xcf001110)

/* sound: a square wave of 750000 / divisor Hz */
#define os_tone        OS(0x0b692c, int, u32 divisor, u32 usec)
#define MENU_ARROW     ((const u8 *)0x185f48)        /* Apple's > in menus: 9 rows of 32 pixels, 1 bit each */
#define os_click       OS(0x0f461c, void, void)      /* the click of a list moving, if the setting is on */
#define CLICKER        (*(volatile u32 *)0x420a34)   /* the setting; bit 0 is clicks from the speaker */

/* the music player */
#define player        (*(void **)(*(u8 **)0x43580c + 0x1c))
#define player_state  OS(0x0764b4, int, void *)      /* 0 stopped, 1 playing, 2 paused */
#define player_toggle OS(0x0e9ad0, int, void *)      /* what play/pause does */
#define show_paused   OS(0x0a756c, void, int)        /* update the screen after pausing */
#define tell_everyone OS(0x0d7988, void, u32 message)

/* songs, and the player */
enum { SONG_LENGTH = 0x54, SONG_PLACE = 0x60, ITEM_SONG = 0x20 };              /* ms */
enum { PLAYER_ITEM = 0x2a8, PLAYER_MS = 0x2164, PLAYER_FLAGS = 0x2380, COUNTS_CHANGED = 0xb41 };
#define player_stop   OS(0x0462cc, int, void *)      /* lets go of the song and the list, keeping an audiobook's place */

/* the library: what's being looked at, which is not always what's playing. It is also the player above */
#define LIBRARY       ((u8 *)player)
enum { LIB_PREFS = 0, LIB_DATABASE = 0x868, PREFS_PLAYER = 4 };
enum { LIB_ARTISTS = 0x880, LIB_ALBUMS = 0x890, LIB_SONGS = 0x898 };
                                                          /* ids in the order shown, and how many; songs are items */
enum { SONG_TITLE = 0x24, SONG_ARTIST = 0x28, SONG_ALBUM = 0x30 };        /* ids */
enum { DB_TITLES = 0xb0, DB_ARTISTS = 0xdc };     /* tables of text; albums 0x134 */
#define table_text    OS(0x0820b4, int, u8 *table, u32 id, u16 *to)       /* to: length, then up to 255 letters */
#define utf8          OS(0x051324, void, int unused, char *to, const u16 *from)
#define db_open       OS(0x0a5054, void, u8 *)
#define db_close      OS(0x0ef76c, void, u8 *)

/* The song cache: a pool of 256 KB blocks, taken from the heap at boot until it runs out, about 87
 * of them. Apple's code takes and returns them holding the lock, after a purge. */
typedef struct Block { struct Block *next; struct Pool *pool; u32 size, used; } Block;
typedef struct Pool { u32 magic, stride, size, total, free, in_use; Block *first; } Pool;
#define POOL_MAGIC    0x4348554e
#define song_cache    (*(u8 **)0x439bfc)
#define song_pool     ((Pool *)(song_cache + 0xb60))
#define pool_lock     OS(0x0ad7b0, void, void *)
#define pool_unlock   OS(0x0adeac, void, void *)
#define POOL_LOCK     ((void *)0x439c10)
#define pool_take     OS(0x0abdc0, Block *, Pool *)         /* one block, or 0 */
#define pool_return   OS(0x05e5e8, void, Block *)           /* a chain of them */
#define cache_purge   OS(0x0c998c, void, u8 *cache, int)    /* 0: also mark songs in use to go when done; takes the lock */

/* the buttons, 0 while pressed: next, select, play, previous, menu */
#define BUTTONS       (*(volatile u32 *)0xcf000030)

/* Set to QUIET_AT to leave the screen as it is. Older firmware doesn't look at it. */
#define QUIET_AT      0x346ff0
#define QUIET         (*(volatile u32 *)QUIET_AT)

/* files; paths look like Apps\Snake.app, and results below 0 are errors */
#define main_volume   OS(0x0b1d50, u32, void)
#define fs_open       OS(0x0b2630, int, u32 vol, const char *path, int mode)  /* 1 read, 2 write */
#define fs_read       OS(0x0b26dc, int, int fd, void *, int)
#define fs_write      OS(0x0b2d80, int, int fd, const void *, int)
#define fs_seek       OS(0x0b2844, int, int fd, int offset, int whence)      /* -1 from the start */
#define fs_flush      OS(0x0b1bc4, int, int fd)
#define fs_close      OS(0x0b1358, int, int fd)
#define fs_mkdir      OS(0x0b23b0, int, u32 vol, const char *path, int)
#define fs_stat       OS(0x0b2048, int, u32 vol, const char *path, u8 *info) /* 0 if it exists */
#define STAT_SIZE     0x11c
#define STAT_FOLDER(info) ((info)[0x11b] & 2)
#define dir_open      OS(0x0b2bf0, int, u32 vol, const char *path, int)
#define dir_read      OS(0x0b1b04, int, int dir, char *name, int size)       /* UTF-8 */
#define dir_close     OS(0x0b1c4c, int, int dir)

/* The view that is Brick, or Apps */
#define BRICK_VT     0x27300
#define V_FLAGS(v)   (*(u32 *)((v) + 0x20))
#define V_VISIBLE(v) ((V_FLAGS(v) & 0x1800) == 0x800)
#define V_RUN(v)     (*((v) + 0x68))          /* 0 until the first press of Select, then 2 */
#define V_TIMER(v)   ((void *)((v) + 0x694))
#define V_TITLE(v)   (*(u32 **)((v) + 0x6c4))  /* supplies the two strings in the title bar */

/* The label for the left half of the title bar, which Brick shows its lives in */
#define LABEL_VT 0x2eb24
#define LIVES_ID 0x2882
typedef struct { u32 to, how; int by; } Edge;    /* where an edge goes: 0x80000002 is the container's */
typedef struct {
    u32 vt, _4[4];
    void *model;
    u32 type, id, flags, _24;
    Edge top, left, bottom, right;
    Rect at;
    u32 port[17];
    u8 _ac, align, _ae[2];                       /* 0 left, 1 centre, 2 right */
    u32 _b0;
    int too_long;                                /* 0 cut off, 4 end with ... */
} Label;
_Static_assert(__builtin_offsetof(Label, too_long) == 0xb4, "");

/* what menu items do, in 0x9d89c */
#define OPEN_NOTES 0x2136
#define OPEN_BRICK 0x1f9e

/* Screens. The navigator keeps a stack of the open ones, each named by the script that sets it up; scripts are
 * the same thing as what menu items do. A screen's keys are bound to scripts as well. */
#define run_script    OS(0x09d89c, int, u32 id, void *message)           /* the message it was picked with */
#define empty_message OS(0x10037c, void *, void *, u32 what)
#define handlers(it)  OS(0x0fbc80, void, u32 *it, void *list, int)(it, *(void **)(app_object() + 0x2c), -2)
#define next_handler  OS(0x0acda0, int, u32 *it, u8 **)
#define NAVIGATOR_VT  0x28764
typedef struct Screen { u32 vt; struct Screen *below; u32 id, leave; } Screen;
#define NAV_TOP(nav)  (*(Screen **)((nav) + 0x104))
#define close_until   OS(0x0bac80, void, u8 *nav, u32 id)                /* that screen is on top */
#define bind_key      OS(0x01fbc8, void, u8 *nav, int when, int key, u32 script)
enum { WHEN_DOWN, WHEN_HELD = 2, WHEN_UP };
enum { MAIN_MENU = 0x1b02, NOW_PLAYING = 0x1ce2 };                       /* screens */
enum { OPEN_MUSIC = 0x1da6, OPEN_ARTISTS = 0x1e06, OPEN_ALBUMS = 0x1dee, /* items */
       PICK_ARTIST = 0x1e12, PICK_ALBUM = 0x1df6 };                      /* the chosen row of those lists */

#define LIST_CHOOSE   0x0d609c           /* a list's method at 0x140 that moves to a row; 0 is All */

/* message types */
#define M_TICK  0x74696d65   /* 'time' */
#define M_WHEEL 0x5765656c   /* 'Weel' */
#define M_KEY   0x6b44776e   /* 'kDwn' */
#define M_NEW   0x47800001
#define M_PLAY  0x47800002   /* the first press of Select arrives as this */
#define M_LEAVE 0x47800003
enum { K_PREV = 0x59, K_MENU = 0x6e, K_PLAY = 0x10, K_NEXT = 0x5a, K_SELECT = 0x6f };

/* ---- what the loader in the firmware expects at the start of Apps\System\apps.sys.
 * The firmware is only flashed once, so THIS MUST NEVER CHANGE. ---- */
#define SYSTEM_BASE  0x347000
#define SYSTEM_ROOM  0x5000      /* the most the firmware loads; with its variables it can go up to 0x34cc00, and apps get the rest, up to 0x360000 */
#define SYSTEM_MAGIC 0x31535950  /* "PYS1" */
typedef struct {
    u32 magic, file_size;
    void (*open)(View *);              /* Apps was picked in a menu */
    void (*draw)(View *);
    int (*event)(View *, Msg *);
    const char *(*title)(int right);
    int (*key)(View *, int cls, Msg *); /* reclassify a key: 0/1/4 Menu down/up/held, 2/3/5 others */
} System;

/* What the hooks outside Apps call, right after System. value is what the OS was about to use,
 * and the result is used instead. More can be added at the end. */
#define EXTRAS_MAGIC 0x41525458   /* "XTRA" */
enum { ON_SCRIPT, ON_LOAD, ON_START, ON_LEAVE, ON_COUNTS };
typedef struct {
    u32 magic;
    int (*call[5])(int value, void *what);
} Extras;
#define EXTRAS ((Extras *)(SYSTEM_BASE + sizeof(System)))

/* And these, right after that, while the songs are loaded. */
#define LIBRARY_MAGIC 0x3142494c  /* "LIB1" */
typedef struct {
    u32 magic;
    int (*call[4])(int value, void *what);
} LibraryHooks;
#define LIBRARY_HOOKS ((LibraryHooks *)(SYSTEM_BASE + sizeof(System) + sizeof(Extras)))
#define read_text     OS(0x0c62f8, int, void *stream, void *, int, int kind, u8 *table, u32 *id)  /* one of a song's; 0 if it worked */
#define sort_artist   OS(0x043e30, void, u8 *song)                       /* work out where the song's artist belongs */
#define os_alloc      OS(0x0aa10c, void *, u32)
#define os_free       OS(0x0a9f70, void, void *)

/* Sound in the headphones. When no song is loaded all of this is idle. The second CPU's fast interrupt sends
 * what's between READ and WRITE, 16 bit stereo at 44.1 kHz, and silence when there's nothing. The ring is at
 * the address that both CPUs see the same way, without their caches. */
#define RING_START    0x04449f80u
#define RING_END      0x04461980u
#define SOUND_IRQ     ((volatile u32 *)0x400177c0)     /* that interrupt's code; the 10 words before it are free */
#define RING_READ     (*(volatile u32 *)0x40017704)
#define RING_NEXT     (*(volatile u32 *)0x40017708)    /* where the next song starts, or 0 */
#define RING_WRITE    (*(volatile u32 *)0x4001770c)
#define i2s_start     OS(0x1258b8, void, int)          /* 1: with the second CPU. Waits for the codec's clock */
#define i2s_stop      OS(0x12588c, void, int)
#define I2S           (*(volatile u32 *)0xc0002500)
#define SECOND_IRQS   (*(volatile u32 *)0xcf001030)    /* the interrupts it takes; 0x20 is sound */
#define PORT_C        (*(volatile u32 *)0xcf000038)    /* bit 0: headphones are in */
#define PORT_D        (*(volatile u32 *)0xcf00003c)    /* bit 6: the codec's left/right clock */
#define CODEC         ((volatile u16 *)0x044be49c)     /* the OS's copy of its registers, number << 9 | value */
#define codec_open    OS(0x13fc38, void, int)          /* 8: 44.1 kHz. Sets the volume very high! */
#define codec_volume  OS(0x1403d0, void, int, int left, int right)     /* 2: both */
#define CODEC_LEVELS  ((volatile u16 *)0x04449e06)     /* what they were last set to */
