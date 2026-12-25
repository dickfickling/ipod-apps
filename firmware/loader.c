/* The only new code in the firmware: the Apps menu, and pausing when headphones are
 * unplugged.
 *
 * Choosing Notes in a menu now opens the screen that belongs to Brick, in a mode where
 * everything that happens to it is passed on to Apps\System\apps.sys, loaded from the
 * main partition. Opened from the Games menu, that screen is still Brick. This code sits
 * where the Notes screen's own code was. */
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

IN(".c") static void load(void) {
    SYS->magic = 0;
    int f = fs_open(main_volume(), "Apps\\System\\apps.sys", 1);
    if (f < 0)
        return;
    int n = fs_read(f, SYS, SYSTEM_ROOM);
    fs_close(f);
    if (n < (int)sizeof(System) || SYS->file_size != (u32)n)
        SYS->magic = 0;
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
