/* The only new code in the firmware: the Apps menu, and pausing when headphones are
 * unplugged.
 *
 * Choosing Notes in a menu now opens the screen that belongs to Brick, in a mode where
 * everything that happens to it is passed on to Apps\System\apps.sys, loaded from the
 * main partition. Opened from the Games menu, that screen is still Brick. This code sits
 * where the Notes screen's own code was.
 *
 * apps.sys is loaded when the iPod starts, because it also changes the music player: a few hooks
 * there ask it what to do. Holding Menu then leaves it out, in case it's what stops the iPod starting. */
#include "../system/os.h"
#define IN(s) __attribute__((section(s), noinline))
#define SYS   ((System *)SYSTEM_BASE)

/* two words of the unused memory below the system */
#define MODE    (*(u32 *)(SYSTEM_BASE - 4))
#define PAUSED  (*(u32 *)(SYSTEM_BASE - 8))   /* Brick's V_RUN while Apps has the screen */
enum { BRICK, APPS };

/* A patched function's first instruction is replaced by a branch to here; these run that
 * instruction and carry on with the original. */
#define ORIGINAL(name, saved, next) \
    __asm__(".section .a,\"ax\",%progbits\n" #name ": push {" saved "}\n ldr pc, =" #next "\n .ltorg\n")
ORIGINAL(brick_draw, "r4-r10, lr", 0x61a74);
ORIGINAL(brick_event, "r3-r7, lr", 0x8af44);
ORIGINAL(brick_title, "r3-r9, lr", 0x7d564);
extern void brick_draw(View *, int, int, int);
extern int brick_event(View *, Msg *);
extern int brick_title(void *, u32, u32, const char **);

IN(".b") static int ready(void) {
    return SYS->magic == SYSTEM_MAGIC;
}

static inline void unload(void) {
    SYS->magic = 0;
    EXTRAS->magic = 0;
}

IN(".c") static void load(void) {
    unload();
    int f = fs_open(main_volume(), "Apps\\System\\apps.sys", 1);
    if (f < 0)
        return;
    int n = fs_read(f, SYS, SYSTEM_ROOM);
    fs_close(f);
    if (n < (int)sizeof(System) || SYS->file_size != (u32)n)
        unload();
}

/* A menu item was chosen; id says what it does. */
IN(".c") int apps_command(u32 id, void *b, void *c, void *d) {
    if (id == OPEN_NOTES) {
        id = OPEN_BRICK;
        MODE = APPS;
    } else if (id == OPEN_BRICK) {
        MODE = BRICK;
    }
    return OS(0x0ab774, int, u32, void *, void *, void *)(id, b, c, d);
}

/* The screen is created once, when the iPod starts, and kept. */
IN(".c") void apps_create(View *v) {
    MODE = BRICK;
    unload();
    if (MENU_IS_UP)
        load();
    OS(0x049838, void, View *)(v);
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
    draw_text(&p, "Apps folder missing", 160, 1);
    port_free(&p, 0);
}

IN(".b") int apps_event(View *v, Msg *m) {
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
IN(".a") int apps_title(void *self, u32 type, u32 id, const char **out) {
    int right = id == 0x4781;
    if (MODE != APPS || type != 0x53747220 || !(right || id == 0x2882))
        return brick_title(self, type, id, out);
    *out = ready() ? SYS->title(right) : "";
    return 1;
}

IN(".c") int apps_key(void *self, Msg *m) {
    int c = key_class(self, m);
    View *v = *(View **)(app_object() + 0x28);
    if (c <= 5 && MODE == APPS && ready() && v && *(u32 *)v == BRICK_VT)
        c = SYS->key(v, c, m);
    return c;
}

/* Headphones were unplugged. This runs on the player's own thread, in place of a call that
 * only passed the message on. The OS pauses the same way when an accessory is removed. */
IN(".a") void headphones_out(u32 message) {
    if (player_state(player) == 1) {
        player_toggle(player);
        show_paused(1);
    }
    tell_everyone(message);
}

/* ---- the music player ---- */
IN(".b") int extra(int value, void *what, int which) {
    return EXTRAS->magic == EXTRAS_MAGIC ? EXTRAS->call[which](value, what) : value;
}

/* Each replaces one instruction, and does what that did as well. */
#define HOOK(in, name, code) __asm__(".section " in ",\"ax\",%progbits\n .global " #name "\n" #name ":\n" code)
HOOK(".c", list_rolls, "push {r0-r3, r12, lr}\n mov r0, r4\n mov r1, r5\n mov r2, #0\n bl extra\n"
                 "mov r4, r0\n pop {r0-r3, r12, lr}\n cmp r4, #0\n bx lr\n");
HOOK(".c", song_loads, "push {r1-r3, r12, lr}\n ldr r0, [sp, #580]\n mov r1, r6\n mov r2, #1\n bl extra\n"
                 "pop {r1-r3, r12, pc}\n");
HOOK(".c", song_starts, "push {r1-r3, r12, lr}\n mov r1, r5\n mov r2, #2\n bl extra\n"
                  "str r0, [r4, #0x164]\n pop {r1-r3, r12, pc}\n");
HOOK(".b", song_left, "push {r1-r3, r12, lr}\n mov r1, r6\n mov r2, #3\n bl extra\n"
                "str r0, [r6, #0x60]\n pop {r1-r3, r12, pc}\n");
HOOK(".b", counts_saved, "push {r0-r3, r12, lr}\n mov r2, #4\n bl extra\n pop {r0-r3, r12, lr}\n"
                   "push {r4-r11, lr}\n ldr pc, =0xf4d70\n .ltorg\n");

/* The songs are loaded before apps.sys, so this one is all here. r4 is the song and [sp, #0x414] says
 * which of its texts comes next: 4 the artist, 22 the album artist, which the OS doesn't know. An album
 * artist is read as the artist, and an artist (kept at 0x28) isn't read if there already is one. */
HOOK(".e", song_text, "ldr r0, [sp, #0x414]\n cmp r0, #22\n moveq r0, #4\n beq 1f\n"
                      "cmp r0, #4\n ldreq r1, [r4, #0x28]\n cmpeq r1, #0\n bxeq lr\n"
                      "cmp r0, #4\n moveq r0, #0\n"
                      "1: str r0, [sp, #0x414]\n bx lr\n");
