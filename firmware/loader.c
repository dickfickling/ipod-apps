/* The only new code in the firmware: the Apps menu, and pausing when headphones are
 * unplugged.
 *
 * Choosing Notes in a menu now opens the screen that belongs to Brick, in a mode where
 * everything that happens to it is passed on to Apps\System\apps.sys, loaded from the
 * main partition. Opened from the Games menu, that screen is still Brick. This code sits
 * where the Notes screen's own code was.
 *
 * apps.sys is loaded when the iPod starts, because it also changes the music player: a few hooks
 * there ask it what to do. */
#include "../system/os.h"
#define IN(s) __attribute__((section(s), noinline))
#define SYS   ((System *)SYSTEM_BASE)

/* two words of the unused memory below the system */
#define MODE    (*(u32 *)(SYSTEM_BASE - 4))
#define PAUSED  (*(u32 *)(SYSTEM_BASE - 8))   /* Brick's V_RUN while Apps has the screen */
enum { BRICK, APPS };
#if MODEL == 11
#define SYSTEM_FILE "Apps\\System\\appsm1.sys"
#elif MODEL == 12
#define SYSTEM_FILE "Apps\\System\\appsm2.sys"
#elif MODEL == 4
#define SYSTEM_FILE "Apps\\System\\apps4g.sys"
#else
#define SYSTEM_FILE "Apps\\System\\apps.sys"
#endif

/* A patched function's first instruction is replaced by a branch to here; these run that
 * instruction and carry on with the original. */
#define ORIGINAL(name, saved, next) \
    __asm__(".section .a,\"ax\",%progbits\n" #name ": push {" saved "}\n ldr pc, =" #next "\n .ltorg\n")
#if MODEL != 3
#define LOAD  ".e"                /* which hole each goes in: see loader4g.ld */
#define KEY   ".f"
#define EVENT ".d"
#define TITLE ".g"
#define ASK   ".h"
#define DO    ".k"
#if MODEL == 4
#define DO_COMMAND 0x09cf04
#define NEW_GAME   0x0be8d4
#define AFTER(four, one, two) four
#elif MODEL == 11
#define DO_COMMAND 0x097864
#define NEW_GAME   0x0b7b30
#define AFTER(four, one, two) one
#else
#define DO_COMMAND 0x097b98
#define NEW_GAME   0x0b7e44
#define AFTER(four, one, two) two
#endif
#define ORIGINAL_(name, saved, next) ORIGINAL(name, saved, next)
ORIGINAL_(brick_draw, "r4-r8, lr", AFTER(0x58bcc, 0x565bc, 0x56908));
ORIGINAL_(brick_event, "r3-r7, lr", AFTER(0x7fbb8, 0x7b9b8, 0x7bcec));
ORIGINAL_(brick_title, "r3-r9, lr", AFTER(0x72d84, 0x6f668, 0x6f99c));
#else
#define DO_COMMAND 0x0ab774
#define NEW_GAME   0x049838
#define LOAD  ".c"
#define KEY   ".c"
#define EVENT ".b"
#define TITLE ".a"
#define ASK   ".b"
#define DO    ".c"
ORIGINAL(brick_draw, "r4-r10, lr", 0x61a74);
ORIGINAL(brick_event, "r3-r7, lr", 0x8af44);
ORIGINAL(brick_title, "r3-r9, lr", 0x7d564);
#endif
extern void brick_draw(View *, int, int, int);
extern int brick_event(View *, Msg *);
extern int brick_title(void *, u32, u32, const char **);

#if MUSIC
IN(ASK) int extra(int value, void *what, int which) {
    return EXTRAS->magic == EXTRAS_MAGIC ? EXTRAS->call[which](value, what) : value;
}

#else
#define extra(value, what, which) (value)
#endif

IN(".b") static int ready(void) {
    return SYS->magic == SYSTEM_MAGIC;
}

static inline void unload(void) {
    SYS->magic = 0;
#if MUSIC
    EXTRAS->magic = 0;
#endif
}

IN(LOAD) static void load(void) {
    unload();
    int f = fs_open(main_volume(), SYSTEM_FILE, 1);
    if (f < 0)
        return;
    int n = fs_read(f, SYS, SYSTEM_ROOM);
    fs_close(f);
    if (n < (int)sizeof(System) || SYS->file_size != (u32)n)
        unload();
}

/* A menu item was chosen, or something else that has a script; id says which. */
IN(DO) int apps_command(u32 id, void *b, void *c, void *d) {
    id = extra(id, b, ON_SCRIPT);
    if (id == OPEN_NOTES) {
        id = OPEN_BRICK;
        MODE = APPS;
    } else if (id == OPEN_BRICK) {
        MODE = BRICK;
    }
#if MODEL != 3
    if (!id)                                     /* DO_NOTHING */
        return 0;
#endif
    return OS(DO_COMMAND, int, u32, void *, void *, void *)(id, b, c, d);
}

#if MUSIC
/* Once each time the iPod starts, from whichever comes first: the songs, usually. The last word of the OS is a marker
 * that nothing uses. The OS is read from the disk at each start, and the marker with it, so it can't be left over from
 * before a restart as the memory below the system can. A variable of our own can't be here: the chip is set up so that
 * writing below 0x200000 crashes. */
#if MODEL == 3
#define MARKER (*(volatile u32 *)0x346364)
#define ONCE ".e"
#else
#define MARKER (*(volatile u32 *)OS_MARKER)
#define ONCE ".l"
#endif
IN(ONCE) void start_up(void) {
    if (MARKER == 0xaa55aa55) {
        MARKER = 0;
        load();
    }
}
#else
#define start_up load                /* only from the next function, which is once */
#endif

/* The screen is created once, when the iPod starts, and kept. */
IN(".c") void apps_create(View *v) {
    MODE = BRICK;
    start_up();
    OS(NEW_GAME, void, View *)(v);
}

IN(".b") void apps_draw(View *v, int b, int c, int d) {
    if (MODE != APPS) {
        brick_draw(v, b, c, d);
        return;
    }
    if (ready()) {
        SYS->draw(v);
        return;
    }
    Port p;
    Rect r;
    port_init(&p);
    port_attach(v, &p);
    view_bounds(v, &r);
    port_clip(&p, &r);
    p.mode = 1;
    p.font = FONT_CHICAGO;
    p.charmap = MAP_CHICAGO;
    p.x = 0;
    p.y = 50;
    draw_text(&p, "No Apps folder", PIXELS_W, 1);
    port_free(&p, 0);
}

IN(EVENT) int apps_event(View *v, Msg *m) {
    if (MODE != APPS)
        return brick_event(v, m);
    if (m->what == M_NEW) {
        /* a paused game of Brick stays paused */
        PAUSED = V_RUN(v) == 1;
        V_RUN(v) = 0;
        if (!ready())
            load();
        if (ready())
            SYS->open(v);
    } else {
        int used = ready() ? SYS->event(v, m) : view_event(v, m);
        if (m->what == M_LEAVE)
            V_RUN(v) = PAUSED;
        return used;
    }
    return view_event(v, m);
}

/* The title bar asks for string 0x4781 (right) and 0x2882 (left) */
IN(TITLE) int apps_title(void *self, u32 type, u32 id, const char **out) {
    int right = id == 0x4781;
    if (MODE != APPS || type != 0x53747220 || !(right || id == 0x2882))
        return brick_title(self, type, id, out);
    *out = ready() ? SYS->title(right) : "";
    return 1;
}

IN(KEY) int apps_key(void *self, Msg *m) {
    int c = key_class(self, m);
    View *v = *(View **)(app_object() + 0x28);
    if (c <= 5 && MODE == APPS && ready() && v && *(u32 *)v == BRICK_VT)
        c = SYS->key(v, c, m);
    return c;
}

#if MODEL == 3
/* Headphones were unplugged. This runs on the player's own thread, in place of a call that
 * only passed the message on. The OS pauses the same way when an accessory is removed. */
IN(".a") void headphones_out(u32 message) {
    if (player_state(player) == 1) {
        player_toggle(player);
        show_paused(1);
    }
    tell_everyone(message);
}
#endif

#if MUSIC
/* ---- the music player ----
 * Each replaces one instruction, and does what that did as well. */
#if MODEL == 3
#define ASK2 ".f"
#else
#define ASK2 ASK
#endif
IN(ASK2) int library(int value, void *what, int which) {
    return LIBRARY_HOOKS->magic == LIBRARY_MAGIC ? LIBRARY_HOOKS->call[which](value, what) : value;
}
#define STR(x)  STR_(x)
#define STR_(x) #x
#define HOOK(in, name, code) __asm__(".section " in ",\"ax\",%progbits\n .global " #name "\n" #name ":\n" code)
#if MODEL == 3
HOOK(".c", song_loads, "push {r1-r3, r12, lr}\n ldr r0, [sp, #580]\n mov r1, r6\n mov r2, #1\n bl extra\n"
                 "pop {r1-r3, r12, pc}\n");
HOOK(".c", song_starts, "push {r1-r3, r12, lr}\n mov r1, r5\n mov r2, #2\n bl extra\n"
                  "str r0, [r4, #0x164]\n pop {r1-r3, r12, pc}\n");
HOOK(".b", song_left, "push {r1-r3, r12, lr}\n mov r1, r6\n mov r2, #3\n bl extra\n"
                "str r0, [r6, #0x60]\n pop {r1-r3, r12, pc}\n");
HOOK(".b", counts_saved, "push {r0-r3, r12, lr}\n mov r2, #4\n bl extra\n pop {r0-r3, r12, lr}\n"
                   "push {r4-r11, lr}\n ldr pc, =0xf4d70\n .ltorg\n");
/* ---- loading the songs, for album artists: system/artists.c ---- */
HOOK(".e", songs_load, "push {r0-r3, r12, lr}\n bl start_up\n pop {r0-r3, r12, lr}\n push {r4-r11, lr}\n ldr pc, =0xc4a6c\n .ltorg\n");
/* r0 says which of the texts of the song in r4 comes next. An album artist is read here, and others are left to the OS,
 * which passes over the ones that it doesn't know. */
HOOK(".f", song_text, "cmp r0, #22\n beq 1f\n 0: cmp r0, #12\n mov pc, lr\n"
                 "1: push {r0-r3, r12, lr}\n mov r0, r4\n mov r1, r6\n mov r2, #0\n bl library\n cmp r0, #0\n"
                 "pop {r0-r3, r12, lr}\n bne 0b\n mov r5, #0\n ldr pc, =0xc510c\n .ltorg\n");
HOOK(".f", song_read, "ldr r1, [sp, #0x4bc]\n push {r1, lr}\n mov r0, r4\n mov r2, #1\n bl library\n pop {r1, pc}\n");
HOOK(".f", stored_order, "push {r4, lr}\n ldr r3, =0x57534\n mov lr, pc\n mov pc, r3\n mov r2, #2\n bl library\n pop {r4, pc}\n .ltorg\n");
HOOK(".f", artist_shown, "push {r0, r2, r3, r12, lr}\n mov r0, r4\n ldr r1, [r4, #0x28]\n mov r2, #3\n bl library\n"
                 "cmp r0, r4\n ldreq r0, [r4, #0x28]\n mov r1, r0\n pop {r0, r2, r3, r12, pc}\n");
/* The screen stays as it is while QUIET holds its own address, which it can't by chance. */
HOOK(".c", show_picture_too, "ldr r3, =" STR(QUIET_AT) "\n ldr r2, [r3]\n cmp r2, r3\n moveq pc, lr\n"
                   "push {r4-r10, lr}\n ldr pc, =0xd2db8\n .ltorg\n");
#else
/* The same on the click wheel iPods. Their system keeps places itself for songs that ask for it, so song_left is the function
 * that does. */
#define TO(address) " ldr pc, =" STR(address) "\n .ltorg\n"
HOOK(".h", songs_load, "push {r0-r3, r12, lr}\n bl start_up\n pop {r0-r3, r12, lr}\n push {r4-r11, lr}\n" TO(AT_SONGS_LOAD + 4));
HOOK(".i", song_text, "cmp r0, #22\n beq 1f\n 0: cmp r0, #17\n mov pc, lr\n"
                 "1: push {r0-r3, r12, lr}\n mov r0, r4\n mov r1, r6\n mov r2, #0\n bl library\n cmp r0, #0\n"
                 "pop {r0-r3, r12, lr}\n bne 0b\n mov r5, #0\n" TO(TEXT_DONE));
HOOK(".i", song_read, "ldr r1, [sp, #0x518]\n push {r1, lr}\n mov r0, r4\n mov r2, #1\n bl library\n pop {r1, pc}\n");
HOOK(".i", stored_order, "push {r4, lr}\n ldr r3, =" STR(ORDER_OF) "\n mov lr, pc\n mov pc, r3\n mov r2, #2\n bl library\n pop {r4, pc}\n .ltorg\n");
/* was: a call that copies the name of the artist of the song in r0 to r1 */
HOOK(".j", artist_shown, "push {r1, r4, r5, lr}\n mov r4, r0\n ldr r5, [r0, #0x28]\n mov r1, r5\n mov r2, #3\n bl library\n"
                 "cmp r0, r4\n moveq r0, r5\n mov r1, r0\n ldr r0, [r4]\n add r0, r0, #0xdc\n pop {r2, r4, r5, lr}\n" TO(TABLE_TEXT));
HOOK(".j", song_loads, "push {r1-r3, r12, lr}\n ldr r0, [sp, #576]\n mov r1, r6\n mov r2, #1\n bl extra\n"
                 "pop {r1-r3, r12, pc}\n");
HOOK(".j", song_starts, "push {r1-r3, r12, lr}\n mov r1, r5\n mov r2, #2\n bl extra\n"
                  "str r0, [r4, #0x778]\n pop {r1-r3, r12, pc}\n");
/* r0: the item, r1: the place */
HOOK(".k", song_left, "push {r0, r2, r3, r12, lr}\n mov r3, r1\n ldr r1, [r0, #0x20]\n mov r0, r3\n mov r2, #3\n bl extra\n"
                "mov r1, r0\n pop {r0, r2, r3, r12, lr}\n push {r2, r3, r4, lr}\n" TO(AT_SONG_LEFT + 4));
HOOK(".k", counts_saved, "push {r0-r3, r12, lr}\n mov r2, #4\n bl extra\n pop {r0-r3, r12, lr}\n"
                   "push {r4, lr}\n" TO(AT_COUNTS_SAVED + 4));
HOOK(".l", show_picture_too, "ldr r3, =" STR(QUIET_AT) "\n ldr r2, [r3]\n cmp r2, r3\n moveq pc, lr\n"
                   "push {r4-r10, lr}\n" TO(AT_SHOW_PICTURE + 4));
#endif
#endif
