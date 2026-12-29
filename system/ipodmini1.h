/* Where things are in the iPod mini software 1.4.1, first generation (Apple's and HP's are the same). Included by os.h. It is nearly the 4G's
 * 3.1.1: see ipod4g.h. The screen is 138 by 110. Made by matching the two with tools/match_os.py. */
#define MUSIC 0                  /* not yet: changes to the music player, sound in the headphones, borrowed memory */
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
