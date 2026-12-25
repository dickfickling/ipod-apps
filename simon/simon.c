/* Simon for the iPod 3G's own OS (software 2.3). Replaces Parachute in place.
 *
 * Pads are the four buttons under the screen: |<<  MENU  >||  >>|
 * Menu only counts as a pad while it is the player's turn, otherwise it exits.
 */
typedef unsigned char u8;
typedef unsigned int u32;
typedef struct { int top, left, bottom, right; } Rect;
typedef struct { u8 _0[16]; u8 mode, rgb[3]; u8 _14[0x30]; } Port;
typedef struct { void *vt; u32 what, a, b, code; } Msg;
typedef u8 View;

/* ---- Apple's code ---- */
#define OS(addr, ret, ...) ((ret(*)(__VA_ARGS__))(addr))
#define port_init     OS(0x100304, void, Port *)
#define port_attach   OS(0x071e04, void, View *, Port *)
#define view_bounds   OS(0x0a4bc4, void, View *, Rect *)
#define port_clip     OS(0x06ac70, void, Port *, Rect *)
#define port_free     OS(0x10a4e4, void, Port *, int)
#define fill_rect     OS(0x0b40c0, void, Port *, Rect *)
#define view_redraw   OS(0x09d680, void, View *)
#define view_event    OS(0x08ccb8, int, View *, Msg *)
#define timer_period  OS(0x0dca54, void, void *, u32)
#define timer_start   OS(0x0e3a3c, void, void *)
#define tone          OS(0x0b692c, int, u32 divisor, u32 usec)
#define key_class     OS(0x0ab574, int, void *, Msg *)
#define app           OS(0x0adb8c, u8 *, void)
#define GAME_VT       0x27ad0
#define USEC          (*(volatile u32 *)0xcf001110)

/* ---- fields of the original game object ---- */
#define V_FLAGS(v) (*(u32 *)((v) + 0x20))
#define V_RUN(v)   (*((v) + 0x68))
#define V_TIMER(v) ((void *)((v) + 0xbf0))
#define V_SCORE(v) (*(u32 **)((v) + 0xc20))

enum { TITLE, SHOW, TURN, NEXT, OVER };
typedef struct {
    u8 state, len, pos, lit;   /* lit: pad number, 4 = none, 5 = all */
    u32 at;                    /* when the current phase began */
    u32 off;                   /* when to unlight the pad */
    u32 rng;
    u8 menu;                   /* Menu is being held down as a pad */
    u8 seq[100];
} Game;
#define G(v) ((Game *)((v) + 0x7a8))   /* was the parachutist array */

#define IN(s) __attribute__((section(s), noinline))
#define TIMEOUT 5000000u

/* 24 MHz / 16 / 2 / divisor: the original toy's notes, two octaves up */
static const unsigned short NOTE[4] = { 744, 602, 895, 451 };

IN(".draw") static void set_score(View *v, u32 n) {
    u32 *s = V_SCORE(v), vt = s[0];
    ((void (*)(u32 *, u32))(vt + *(u32 *)(vt + 0xa0)))(s, n);
}

IN(".draw") static void light(Game *g, u32 pad, u32 usec) {
    g->lit = pad;
    g->off = USEC + usec;
    tone(NOTE[pad], usec);
}

IN(".draw") static void phase(Game *g, u32 state) {
    g->state = state;
    g->pos = 0;
    g->at = USEC;
}

IN(".draw") static void grow(View *v) {
    Game *g = G(v);
    g->rng = (g->rng ^ USEC) * 1664525 + 1013904223;
    g->seq[g->len++] = g->rng >> 30;
    phase(g, SHOW);
}

IN(".draw") static void lose(Game *g) {
    phase(g, OVER);
    g->lit = 5;
    g->off = USEC + 1200000;
    tone(1700, 1200000);
}

IN(".reset") void simon_reset(View *v) {
    Game *g = G(v);
    *(u32 *)(v + 0x6c) = 0;
    v[0x74] = 0;
    V_RUN(v) = 0;
    g->len = 0;
    g->lit = 4;
    phase(g, TITLE);
}

IN(".reset") static void tick(View *v) {
    Game *g = G(v);
    u32 now = USEC;
    if (g->lit != 4 && (int)(now - g->off) >= 0) {
        g->lit = 4;
        g->at = now;
    }
    if (g->lit != 4)
        return;
    u32 t = now - g->at;
    if (g->state == SHOW) {
        if (t < (g->pos ? 60000u : 700000u))
            return;
        if (g->pos == g->len)
            phase(g, TURN);
        else
            light(g, g->seq[g->pos++], g->len > 13 ? 200000 : g->len > 5 ? 300000 : 420000);
    } else if (g->state == TURN) {
        if (t > TIMEOUT)
            lose(g);
    } else if (g->state == NEXT && t > 300000) {
        if (g->len == sizeof g->seq)
            lose(g);
        else
            grow(v);
    }
}

/* Returns 0 if the key isn't ours, so the OS handles it (Menu = exit) */
IN(".draw") static int press(View *v, u32 k) {
    Game *g = G(v);
    if (V_RUN(v) != 2)
        return 0;
    if (k == 0x6f) {
        if (g->state == OVER && g->lit == 4) {
            g->len = 0;
            set_score(v, 0);
            grow(v);
        }
        return 1;
    }
    if (g->state != TURN)
        return 0;
    u32 pad = k == 0x59 ? 0 : k == 0x6e ? 1 : k == 0x10 ? 2 : k == 0x5a ? 3 : 4;
    if (pad == 4)
        return 0;
    if (pad != g->seq[g->pos]) {
        lose(g);
        return 1;
    }
    light(g, pad, 250000);
    if (++g->pos == g->len) {
        set_score(v, g->len);
        g->state = NEXT;
    }
    return 1;
}

IN(".ev") int simon_event(View *v, Msg *m) {
    Game *g = G(v);
    switch (m->what) {
    case 0x74696d65: /* 'time' */
        if ((V_FLAGS(v) & 0x1800) == 0x800) {
            u32 before = *(u32 *)g; /* state, len, pos, lit */
            if (V_RUN(v) == 2)
                tick(v);
            timer_period(V_TIMER(v), 0x14);
            timer_start(V_TIMER(v));
            if (before != *(u32 *)g)
                view_redraw(v);
        }
        return 1;
    case 0x47800001: /* new game */
        simon_reset(v);
        set_score(v, 0);
        break;
    case 0x47800002: /* first press of Select, or resuming */
        V_RUN(v) = 2;
        if (g->state == TITLE)
            grow(v);
        else
            g->at = USEC;
        break;
    case 0x47800003: /* leaving */
        V_RUN(v) = 1;
        break;
    case 0x6b44776e: /* 'kDwn' */
        if (press(v, m->code >> 16)) {
            view_redraw(v);
            return 1;
        }
    }
    return view_event(v, m);
}

/* The OS sorts key events into 0/1/4 = Menu down/up/repeat, 2/3/5 = any other
 * key, and leaves the current screen when it sees 1. This wraps that function so
 * that Menu is just another key while it is being used as a pad. */
IN(".reset") int simon_classify(void *self, Msg *m) {
    int c = key_class(self, m);
    View *v = *(View **)(app() + 0x28);
    if (c != 2 && c != 3 && c <= 5 && v && *(u32 *)v == GAME_VT) {
        Game *g = G(v);
        if (c == 0)
            g->menu = g->state == TURN && V_RUN(v) == 2;
        if (g->menu) {
            /* a later stage looks for Menu's release by key code, so rename it */
            if (c)
                m->code = 0x590000 | (m->code & 0xffff);
            c = c == 0 ? 2 : c == 1 ? 3 : 5;
        }
    }
    return c;
}

/* ---- drawing ---- */
IN(".draw") static void ink(Port *p, u32 grey) {
    p->rgb[0] = p->rgb[1] = p->rgb[2] = grey;
}

IN(".draw") static void box(Port *p, int x, int y, int w, int h) {
    Rect r = { y, x, y + h, x + w };
    fill_rect(p, &r);
}

/* 5x7 glyphs, one byte per column, top row in bit 0 */
static const char LETTERS[] = "ACEGHLMNOPRSTUVWY";
static const u8 FONT[][5] = {
    { 0x7e, 0x09, 0x09, 0x09, 0x7e }, /* A */
    { 0x3e, 0x41, 0x41, 0x41, 0x22 }, /* C */
    { 0x7f, 0x49, 0x49, 0x49, 0x41 }, /* E */
    { 0x3e, 0x41, 0x49, 0x51, 0x32 }, /* G */
    { 0x7f, 0x08, 0x08, 0x08, 0x7f }, /* H */
    { 0x7f, 0x40, 0x40, 0x40, 0x40 }, /* L */
    { 0x7f, 0x02, 0x0c, 0x02, 0x7f }, /* M */
    { 0x7f, 0x04, 0x08, 0x10, 0x7f }, /* N */
    { 0x3e, 0x41, 0x41, 0x41, 0x3e }, /* O */
    { 0x7f, 0x09, 0x09, 0x09, 0x06 }, /* P */
    { 0x7f, 0x09, 0x19, 0x29, 0x46 }, /* R */
    { 0x26, 0x49, 0x49, 0x49, 0x32 }, /* S */
    { 0x01, 0x01, 0x7f, 0x01, 0x01 }, /* T */
    { 0x3f, 0x40, 0x40, 0x40, 0x3f }, /* U */
    { 0x1f, 0x20, 0x40, 0x20, 0x1f }, /* V */
    { 0x3f, 0x40, 0x38, 0x40, 0x3f }, /* W */
    { 0x07, 0x08, 0x70, 0x08, 0x07 }, /* Y */
};

IN(".draw2") static void text(Port *p, const char *s, int x, int y, int z) {
    for (; *s; s++, x += 6 * z) {
        const u8 *f = 0;
        for (int i = 0; LETTERS[i]; i++)
            if (LETTERS[i] == *s)
                f = FONT[i];
        if (!f)
            continue;
        for (int c = 0; c < 5; c++)
            for (int r = 0; r < 7; r++) {
                int n = 0;
                while (f[c] >> (r + n) & 1)
                    n++;
                if (n)
                    box(p, x + c * z, y + r * z, z, n * z);
                r += n;
            }
    }
}

/* hatching inside a 32x32 square: / lines, \\ lines, a grid, diagonal cross */
IN(".draw2") static void hatch(Port *p, int x0, int y0, int kind) {
    for (int y = 0; y < 32; y++) {
        int run = 0;
        for (int x = 0; x <= 32; x++) {
            int a = (x + y) & 7, b = (x - y) & 7, on;
            on = kind == 0 ? a < 2 : kind == 1 ? b < 2
               : kind == 2 ? (x & 7) == 3 || (y & 7) == 3 : !a || !b;
            if (on && x < 32) {
                run++;
            } else if (run) {
                box(p, x0 + x - run, y0 + y, run, 1);
                run = 0;
            }
        }
    }
}

/* points down at the button under the screen; filled when lit */
IN(".draw2") static void chevron(Port *p, int x, int y, int on) {
    for (int i = 0; i < 9; i++) {
        int w = 17 - 2 * i;
        if (on || w <= 6) {
            box(p, x + i, y + i, w, 1);
        } else {
            box(p, x + i, y + i, 3, 1);
            box(p, x + i + w - 3, y + i, 3, 1);
        }
    }
}

static const char MSG[5][14] = { "PRESS SELECT", "WATCH", "YOUR TURN", "YOUR TURN", "GAME OVER" };
static const u8 MSG_X[5] = { 9, 51, 27, 27, 27 };

IN(".draw2") void simon_draw(View *v) {
    Game *g = G(v);
    Port port;
    Rect r;
    port_init(&port);
    port_attach(v, &port);
    view_bounds(v, &r);
    port_clip(&port, &r);
    port.mode = 0;
    text(&port, MSG[g->state], MSG_X[g->state], 8, 2);
    for (int i = 0; i < 4; i++) {
        int x = 2 + 40 * i, on = g->lit == i || g->lit == 5;
        ink(&port, 0);
        box(&port, x, 33, 36, 36);
        if (!on) {
            ink(&port, 255);
            box(&port, x + 2, 35, 32, 32);
            ink(&port, 0);
            hatch(&port, x + 2, 35, i);
        }
        chevron(&port, x + 10, 84, on);
    }
    port_free(&port, 0);
}
