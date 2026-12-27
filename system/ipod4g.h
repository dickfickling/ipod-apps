/* Where things are in iPod 4G (monochrome, click wheel) software 3.1.1. Included by os.h. The two versions of that iPod
 * have exactly the same OS. Its code runs at 0, and its data and the heap are used at 0x10000000 and up, which is the same
 * memory. The chip's cache doesn't know that they're the same, so everything of ours uses the high address. */
#define MUSIC 0                  /* not yet: changes to the music player, sound in the headphones, borrowed memory */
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
