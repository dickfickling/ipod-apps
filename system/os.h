/* The parts of Apple's OS that this project calls.
 * Where each one is depends on the model: ipod3g.h, ipod4g.h. Apps never see these files. */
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

#define WORD(base, at) (*(u32 *)((u8 *)(base) + (at)))
#define OS(addr, ret, ...) ((ret(*)(__VA_ARGS__))(addr))

#ifndef MODEL
#define MODEL 3
#endif
/* 3 and 4 are those generations; 11 and 12 are the two minis */
#if MODEL == 4
#include "ipod4g.h"
#elif MODEL == 11
#include "ipodmini1.h"
#elif MODEL == 12
#include "ipodmini2.h"
#else
#include "ipod3g.h"
#endif
#if MODEL != 3
#define PORT_A        (*(volatile u8 *)0x6000d030)     /* bit 7: headphones are in */
#endif

/* drawing */

/* the screen's memory: 128 rows of 160 pixels, 2 bits each, or 110 rows of 138 on a mini. Drawing goes here, and then to the
 * display */
#if MODEL > 10
#define MINI                                         /* also for sdk/ipod.h */
enum { PICTURE_W = 36, PICTURE_H = 110, PIXELS_W = 138 };
#else
enum { PICTURE_W = 40, PICTURE_H = 128, PIXELS_W = 160 };     /* bytes, rows, pixels */
#endif

/* events and timing */

/* sound: a square wave of 750000 / divisor Hz */

/* the music player */

/* songs, and the player */
#if MODEL == 3
enum { SONG_LENGTH = 0x54, SONG_PLACE = 0x60, ITEM_SONG = 0x20 };              /* ms */
enum { PLAYER_ITEM = 0x2a8, PLAYER_MS = 0x2164, PLAYER_FLAGS = 0x2380, COUNTS_CHANGED = 0xb41 };
#else
enum { SONG_LENGTH = 0x5c, SONG_PLACE = 0x68, ITEM_SONG = 0x20 };
enum { PLAYER_ITEM = 0x2a8, PLAYER_MS = 0x2778, PLAYER_FLAGS = 0x2994, PLAYER_VOLUME = 0x2770, COUNTS_CHANGED = 0xb45 };
#endif

/* the library: what's being looked at, which is not always what's playing. It is also the player above */
#define LIBRARY       ((u8 *)player)
enum { LIB_PREFS = 0, PREFS_PLAYER = 4, LIB_ON_THE_GO = 0x48 };
#if MODEL == 3
enum { LIB_DATABASE = 0x868, LIB_PLAYLISTS = 0x870 };
enum { LIB_ARTISTS = 0x880, LIB_ALBUMS = 0x890, LIB_SONGS = 0x898 };
#else
enum { LIB_DATABASE = 0xa70, LIB_PLAYLISTS = 0xa7c };
enum { LIB_ARTISTS = 0xa8c, LIB_ALBUMS = 0xa9c, LIB_SONGS = 0xaa4 };
#endif
                                                          /* ids in the order shown, and how many; songs are items */
enum { SONG_TITLE = 0x24, SONG_ARTIST = 0x28, SONG_ALBUM = 0x30 };        /* ids */
enum { DB_TITLES = 0xb0, DB_ARTISTS = 0xdc };     /* tables of text; albums 0x134 */

/* a list's songs in some order: how many there are, and where they start */
#if MODEL == 3
enum { ORDERS = 0x25, PL_ORDERS = 0x250, ORDER_COUNT = 0, ORDER_ITEMS = 3 };
#else
enum { ORDERS = 0x27, PL_ORDERS = 0x264, ORDER_COUNT = 1, ORDER_USED = 3, ORDER_ITEMS = 4 };
#endif

/* The song cache: a pool of 256 KB blocks, taken from the heap at boot until it runs out, about 87
 * of them. Apple's code takes and returns them holding the lock, after a purge. */
typedef struct Block { struct Block *next; struct Pool *pool; u32 size, used; } Block;
typedef struct Pool { u32 magic, stride, size, total, free, in_use; Block *first; } Pool;
#define POOL_MAGIC    0x4348554e
#define song_pool     ((Pool *)(song_cache + 0xb60))

/* the buttons, 0 while pressed: next, select, play, previous, menu */

/* Set to QUIET_AT to leave the screen as it is. Older firmware doesn't look at it. */
#define QUIET         (*(volatile u32 *)QUIET_AT)

/* files; paths look like Apps\Snake.app, and results below 0 are errors */
#ifndef STAT_SIZE
#define STAT_SIZE     0x11c
#define STAT_FOLDER(info) ((info)[0x11b] & 2)
#endif

/* The view that is Brick, or Apps */
#define V_FLAGS(v)   (*(u32 *)((v) + 0x20))
#define V_VISIBLE(v) ((V_FLAGS(v) & 0x1800) == 0x800)
#define V_RUN(v)     (*((v) + 0x68))          /* 0 until the first press of Select, then 2 */
#define V_TIMER(v)   ((void *)((v) + 0x694))
#define V_TITLE(v)   (*(u32 **)((v) + 0x6c4))  /* supplies the two strings in the title bar */

/* The label for the left half of the title bar, which Brick shows its lives in */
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

/* Screens. The navigator keeps a stack of the open ones, each named by the script that sets it up; scripts are
 * the same thing as what menu items do. A screen's keys are bound to scripts as well. */
typedef struct Screen { u32 vt; struct Screen *below; u32 id, leave; } Screen;
#define NAV_TOP(nav)  (*(Screen **)((nav) + 0x104))
enum { WHEN_DOWN, WHEN_HELD = 2, WHEN_UP };
#if MODEL == 3
enum { MAIN_MENU = 0x1b02, NOW_PLAYING = 0x1ce2 };                       /* screens */
enum { OPEN_MUSIC = 0x1da6, OPEN_ARTISTS = 0x1e06, OPEN_ALBUMS = 0x1dee, /* items */
       PICK_ARTIST = 0x1e12, PICK_ALBUM = 0x1df6 };                      /* the chosen row of those lists */
enum { DO_NOTHING = 0x1aba };
#else
enum { DO_NOTHING = 0 };                                                 /* the loader doesn't pass this on */
#endif

/* message types */
#define M_TICK  0x74696d65   /* 'time' */
#define M_WHEEL 0x5765656c   /* 'Weel' */
#define M_KEY   0x6b44776e   /* 'kDwn' */
#define M_UP    0x6b557020   /* 'kUp ' */
#define M_HELD  0x6b486c64   /* 'kHld' */
#define M_NEW   0x47800001
#define M_PLAY  0x47800002   /* the first press of Select arrives as this */
#define M_LEAVE 0x47800003
enum { K_PREV = 0x59, K_MENU = 0x6e, K_PLAY = 0x10, K_NEXT = 0x5a, K_SELECT = 0x6f };

/* ---- what the loader in the firmware expects at the start of Apps\System\apps.sys.
 * The firmware is only flashed once, so THIS MUST NEVER CHANGE. ---- */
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

/* Sound in the headphones. When no song is loaded all of this is idle. The second CPU's fast interrupt sends
 * what's between READ and WRITE, 16 bit stereo at 44.1 kHz, and silence when there's nothing. The ring is at
 * the address that both CPUs see the same way, without their caches. */
