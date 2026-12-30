/* Where things are in iPod 3G software 2.3. Included by os.h. */
#define MUSIC 1                  /* the music player's changes work here */
#define LEND 1                   /* and borrowed memory */
#define SOUND 1                  /* and sound in the headphones: 1 by the second CPU's interrupt, 2 by DMA */
#define APP_BASE      0x34cfc0
#define APP_ROOM      0x13040
#define HEAP_LOW      0x37c000   /* where a title label can be: low if there's no music, and otherwise near the top */
#define HEAP_MID      0x600000
#define HEAP_TOP      0x2000000
#define LEFT_OF_LIVES 0x25e9     /* what the lives in Brick's title are to the right of */
#define TONE_CLOCK    750000     /* the beeper's pitch is this divided by the first number os_tone gets */
/* {character map, font} pairs: where the OS's table mentions each font, and its ascent */
#define FONT_TABLE    { { (const void **)0x315c30, 12 },    /* Chicago 12 */ \
                        { (const void **)0x315d70, 11 },    /* Espy Sans 10 */ \
                        { (const void **)0x314eb8, 9 },     /* Pixo, in several sizes */ \
                        { (const void **)0x314ef0, 15 } }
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
#define PICTURE       ((u8 *)0x3835a0)
#define show_picture  OS(0x0d2db4, void, int unused, const Rect *)
#define view_event    OS(0x08ccb8, int, View *, Msg *)
#define wheel_delta   OS(0x09b3d8, int, Msg *)
#define key_class     OS(0x0ab574, int, void *, Msg *)
#define app_object    OS(0x0adb8c, u8 *, void)
#define timer_period  OS(0x0dca54, void, void *, u32)
#define timer_start   OS(0x0e3a3c, void, void *)
#define cancel_hold() OS(0x0ae074, void, u32)(0x380468)   /* no kHld for the button that's down */
static inline void hold_again(int key, u32 ms) {              /* a kHld for this key in that time, down or not */
    *(volatile u8 *)0x3803c9 = key;
    OS(0x0adf3c, void, u32, u32)(0x380468, ms);
    OS(0x0adf90, void, u32)(0x380468);
}
#define USEC          (*(volatile u32 *)0xcf001110)
#define os_tone        OS(0x0b692c, int, u32 divisor, u32 usec)
#define MENU_ARROW     ((const u8 *)0x185f48)        /* Apple's > in menus: 9 rows of 32 pixels, 1 bit each */
#define os_click       OS(0x0f461c, void, void)      /* the click of a list moving, if the setting is on */
#define CLICKER        (*(volatile u32 *)0x420a34)   /* the setting; bit 0 is clicks from the speaker */
#define OS_APP           (*(u8 **)0x43580c)
#define player        (*(void **)(OS_APP + 0x1c))
#define player_state  OS(0x0764b4, int, void *)      /* 0 stopped, 1 playing, 2 paused */
#define player_toggle OS(0x0e9ad0, int, void *)      /* what play/pause does */
#define show_paused   OS(0x0a756c, void, int)        /* update the screen after pausing */
#define tell_everyone OS(0x0d7988, void, u32 message)
#define player_stop   OS(0x0462cc, int, void *)      /* lets go of the song and the list, keeping an audiobook's place */
#define table_text    OS(0x0820b4, int, u8 *table, u32 id, u16 *to)       /* to: length, then up to 255 letters */
#define utf8          OS(0x051324, void, int unused, char *to, const u16 *from)
#define db_open       OS(0x0a5054, void, u8 *)
#define db_close      OS(0x0ef76c, void, u8 *)
#define song_cache    (*(u8 **)0x439bfc)
#define pool_lock     OS(0x0ad7b0, void, void *)
#define pool_unlock   OS(0x0adeac, void, void *)
#define POOL_LOCK     ((void *)0x439c10)
#define pool_take     OS(0x0abdc0, Block *, Pool *)         /* one block, or 0 */
#define pool_return   OS(0x05e5e8, void, Block *)           /* a chain of them */
#define cache_purge   OS(0x0c998c, void, u8 *cache, int)    /* 0: also mark songs in use to go when done; takes the lock */
#define BUTTONS       (*(volatile u32 *)0xcf000030)
#define QUIET_AT      0x346ff0
#define main_volume   OS(0x0b1d50, u32, void)
#define fs_open       OS(0x0b2630, int, u32 vol, const char *path, int mode)  /* 1 read, 2 write */
#define fs_read       OS(0x0b26dc, int, int fd, void *, int)
#define fs_write      OS(0x0b2d80, int, int fd, const void *, int)
#define fs_seek       OS(0x0b2844, int, int fd, int offset, int whence)      /* -1 from the start */
#define fs_flush      OS(0x0b1bc4, int, int fd)
#define fs_close      OS(0x0b1358, int, int fd)
#define fs_mkdir      OS(0x0b23b0, int, u32 vol, const char *path, int)
#define fs_stat       OS(0x0b2048, int, u32 vol, const char *path, u8 *info) /* 0 if it exists */
#define dir_open      OS(0x0b2bf0, int, u32 vol, const char *path, int)
#define dir_read      OS(0x0b1b04, int, int dir, char *name, int size)       /* UTF-8 */
#define dir_close     OS(0x0b1c4c, int, int dir)
#define BRICK_VT     0x27300
#define LABEL_VT 0x2eb24
#define OPEN_NOTES 0x2136
#define OPEN_BRICK 0x1f9e
#define run_script    OS(0x09d89c, int, u32 id, void *message)           /* the message it was picked with */
#define empty_message OS(0x10037c, void *, void *, u32 what)
#define handlers(it)  OS(0x0fbc80, void, u32 *it, void *list, int)(it, *(void **)(app_object() + 0x2c), -2)
#define next_handler  OS(0x0acda0, int, u32 *it, u8 **)
#define end_handlers(it) OS(0x10601c, void, u32 *it, int)(it, 0)      /* always: the list keeps a pointer to `it` until then */
#define NAVIGATOR_VT  0x28764
#define close_until   OS(0x0bac80, void, u8 *nav, u32 id)                /* that screen is on top */
#define bind_key      OS(0x01fbc8, void, u8 *nav, int when, int key, u32 script)
#define LIST_CHOOSE   0x0d609c           /* a list's method that moves to a row; 0 is All */
#define LIST_CHOOSE_AT 0x140
#define SYSTEM_BASE  0x347000
#define SYSTEM_ROOM  0x5000      /* the most the firmware loads; with its variables it can go up to 0x34cfc0, and apps get the rest, up to 0x360000 */
#define read_text     OS(0x0c62f8, int, void *stream, void *, int, int kind, u8 *table, u32 *id)  /* one of a song's; 0 if it worked */
#define list_order    OS(0x040ef4, int, u8 *list, int order)           /* makes a list's items in that order, if it hasn't yet */
#define count_playlists OS(0x0de39c, void, u8 *app)                     /* tells the Playlists screen how many there are */
#define remove_item   OS(0x05b2ec, int, u8 *item)                       /* takes a song off its list */
#define sort_artist   OS(0x043e30, void, u8 *song)                       /* work out where the song's artist belongs */
#define os_alloc      OS(0x0aa10c, void *, u32)
#define os_free       OS(0x0a9f70, void, void *)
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
