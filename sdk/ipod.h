/* Everything an iPod app can use. See sdk/README.md for a walkthrough.
 *
 * An app is one or more C files ending in APP(...), which lists its functions.
 * All of them are optional except draw:
 *
 *   start()    once, when the app opens. Variables start out zeroed.
 *   draw()     draws the whole screen, which is white beforehand. Drawing calls
 *              only work in here.
 *   tick()     about 50 times a second.
 *   button(b)  a button went down. Return 1 if you used it; if you return 0 the
 *              iPod does its usual thing (play/pause controls the music).
 *   wheel(n)   the wheel turned n steps, clockwise positive; 96 steps to a turn.
 *   stop()     the app is closing.
 *
 * Menu closes the app, unless the app has called ipod->use_menu(1). A game should call
 * ipod->take_buttons(1) in start(), so that no button controls the music.
 */
#pragma once

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;

#ifdef MINI                                             /* built with sdk/build.py --mini */
enum { SCREEN_W = 138, SCREEN_H = 89, FULL_H = 110, ROW_BYTES = 36 };
#else
enum { SCREEN_W = 160, SCREEN_H = 107, FULL_H = 128, ROW_BYTES = 40 };
#endif
enum { LIST_H = SCREEN_H + 2 };                        /* there are two more rows than SCREEN_H, which Apple's lists use */
enum { BLACK, DARK, LIGHT, WHITE };
enum { PREVIOUS, MENU, PLAY, NEXT, SELECT };           /* left to right, then the centre */
enum { FONT_MENU, FONT_SMALL, FONT_TINY, FONT_BIG };   /* 15, 13, 11 and 19 pixels high */
enum { LEFT, CENTER, RIGHT };

/* Entries are only ever added at the end, so an app keeps working on newer systems. */
typedef struct {
    int version;

    /* ---- drawing, in draw() only ---- */
    void (*fill)(int x, int y, int w, int h, int shade);
    /* y is the top of the text; align says which part of the text x marks.
       shade is BLACK or WHITE. Text is UTF-8. */
    void (*text)(const char *s, int x, int y, int font, int align, int shade);
    /* one bit per pixel, leftmost pixel in the top bit, rows padded to whole bytes;
       draws the 1 bits */
    void (*image)(const u8 *bits, int x, int y, int w, int h, int shade);

    /* ---- anywhere ---- */
    void (*redraw)(void);                               /* have draw() called soon */
    void (*title)(const char *left, const char *right); /* title bar; copied; 0 leaves a side as it is */
    void (*tone)(int hz, int ms);                       /* returns at once; tones queue up; silent if Clicker is off */
    u32 (*millis)(void);                                /* since the app opened */
    int (*random)(int n);                               /* 0 to n - 1 */
    int (*format)(char *out, const char *fmt, ...);     /* sprintf with %d %u %x %s %c %% and widths */
    void (*use_menu)(int on);                           /* 1: button(MENU) instead of closing */
    void (*quit)(void);                                 /* back to the list, once this call returns */

    /* ---- storage: each app has its own, in Apps/Data/<app> ---- */
    int (*save)(const char *name, const void *data, int size);  /* 1 if it worked */
    int (*load)(const char *name, void *data, int size);        /* 1 if it was there, intact and this size */

    /* ---- reading files: paths are from the top of the iPod, like "Notes/todo.txt" ---- */
    int (*read_file)(const char *path, int offset, void *data, int size);  /* bytes read; -1 if there's no such file */
    /* the index-th name in a folder: 1 if it's a file, 2 a folder, 0 if there are no more */
    int (*list_folder)(const char *path, int index, char *name, int size);

    /* ---- text again ---- */
    int (*text_width)(const char *s, int font);         /* in pixels; works anywhere */

    /* ---- since version 2 ---- */
    void (*take_buttons)(int on);                       /* 1: none of them control the music, used or not */
    /* ---- since version 3 ---- */
    /* the memory asked for with MEMORY(bytes), below: where it is, and how much there is */
    void *(*memory)(int *size);
    /* in draw() only: the whole screen at once, ROW_BYTES a row, SCREEN_H rows, leftmost pixel in the
       top two bits; 0 is white and 3 is black */
    void (*screen)(const u8 *rows);
    int (*held)(void);                                  /* buttons down now: 1 << PREVIOUS and so on */
    /* ---- since version 4 ---- */
    void (*full_screen)(int on);                        /* 1: the title bar goes, and the screen has FULL_H rows,
                                                           in screen() too; best in start() */
    /* ---- since version 5 ---- */
    /* Sound in the headphones. Call it in every tick(), with a function that fills in the next `count` samples:
       22050 a second, -32768 to 32767. Returns 1 while they're heard. 0, and nothing is heard, if there are no
       headphones or a song is playing, so use tone() then. 0 instead of a function turns it off. sdk/chip.h
       makes notes and noises to put in. */
    int (*sound)(void (*fill)(short *samples, int count));
    /* ---- since version 6 ---- */
    void (*arrow)(int right, int y, int shade);         /* in draw() only: Apple's > for a row 18 high at y, that ends at right */
    void (*click)(void);                                /* the click of a list moving; silent if Clicker is off */
    /* ---- since version 7 ---- */
    int click_wheel;                                    /* 1 on a 4G, whose buttons are at the edges of the wheel: Menu on top,
                                                           Play at the bottom. Pressing one while turning is awkward. Read it
                                                           with CLICK_WHEEL, which works on older systems too */
} iPod;

typedef struct {
    const iPod **ipod;
    void (*start)(void);
    void (*draw)(void);
    void (*tick)(void);
    int (*button)(int b);
    void (*wheel)(int steps);
    void (*stop)(void);
} App;

/* Ask for up to about 20 MB, once, outside any function: MEMORY(4 << 20);
 * It's the iPod's song cache, so the music stops when the app opens. */
#define MEMORY(bytes) const int app_memory __attribute__((used)) = (bytes)

extern const iPod *ipod;
#define CLICK_WHEEL (ipod->version >= 7 && ipod->click_wheel)
#define APP(...) const App app_main = { &ipod, __VA_ARGS__ }
