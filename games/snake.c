/* Snake for the iPod 3G's own OS (software 2.3). Replaces Brick in place.
 *
 * Steering is relative: turn the wheel an eighth of a turn, or press next /
 * previous, to turn right / left. Eating speeds the snake up. The number on
 * the left of the title bar is the best score since the game was opened.
 */
#include "os.h"

#define V_TIMER(v) ((void *)((v) + 0x694))
#define V_SCORE(v) (*(u32 **)((v) + 0x6c4))
#define V_BEST(v)  (*(int *)((v) + 0x67c))   /* was Brick's level; starts at 0 */
#define left_number OS(0x0d871c, void, u32 *, u32)   /* was lives */
#define G(v) ((Game *)((v) + 0x80))   /* was the wall of bricks */

enum { W = 26, H = 17, CELLS = W * H, CELL = 6, NOTCH = 12 };
enum { TITLE, PLAY, OVER };

typedef struct { u8 x, y; } Pos;
typedef struct {
    u8 state, dir;             /* 0 up, 1 right, 2 down, 3 left */
    signed char turn[2];       /* queued turns: -1 left, 1 right, 0 none */
    Pos food;
    short head, len;           /* body[head] is the head; older cells follow it backwards */
    int wheel;
    u32 at, wheel_at, rng;
    Pos body[CELLS];           /* ring buffer */
} Game;
_Static_assert(sizeof(Game) <= 0x5f0, "overlaps the timer and score fields");

/* the i-th cell counting back from the head */
IN(".snake.a") static Pos *cell(Game *g, int i) {
    i = g->head - i;
    return &g->body[i < 0 ? i + CELLS : i];
}

IN(".snake.a") static int on_snake(Game *g, int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        Pos *c = cell(g, i);
        if (c->x == x && c->y == y)
            return 1;
    }
    return 0;
}

IN(".snake.c") static void place_food(Game *g) {
    do {
        g->rng = (g->rng ^ USEC) * 1664525 + 1013904223;
        g->food.x = (g->rng >> 16) * W >> 16;
        g->food.y = (g->rng & 0xffff) * H >> 16;
    } while (on_snake(g, g->food.x, g->food.y, g->len));
}

IN(".snake.b") void snake_reset(View *v) {
    Game *g = G(v);
    g->state = TITLE;
    g->dir = 1;
    g->turn[0] = g->turn[1] = 0;
    g->wheel = 0;
    g->len = 5;
    g->head = 4;
    for (int i = 0; i < 5; i++)
        g->body[i] = (Pos){ 6 + i, 12 };
    g->food = (Pos){ 18, 12 };
    V_RUN(v) = 0;
}

IN(".snake.b") static void start(View *v) {
    Game *g = G(v);
    snake_reset(v);
    show_score(V_SCORE(v), 0);
    place_food(g);
    g->state = PLAY;
    g->at = USEC;
    V_RUN(v) = 2;
}

IN(".snake.b") static void end(View *v) {
    Game *g = G(v);
    g->state = OVER;
    if (g->len - 5 > V_BEST(v))
        left_number(V_SCORE(v), V_BEST(v) = g->len - 5);
    tone(1700, 600000);
}

IN(".snake.b") static void steer(Game *g, int t) {
    if (!g->turn[0])
        g->turn[0] = t;
    else
        g->turn[1] = t;
}

IN(".snake.d") static void wheel(Game *g, int delta) {
    u32 now = USEC;
    if (now - g->wheel_at > 400000)
        g->wheel = 0;
    g->wheel_at = now;
    g->wheel += delta;
    if (g->wheel >= NOTCH || g->wheel <= -NOTCH) {
        steer(g, g->wheel > 0 ? 1 : -1);
        g->wheel = 0;
    }
}

/* returns 1 if the screen changed */
IN(".snake.a") static int step(View *v) {
    Game *g = G(v);
    /* 150 ms a cell, down to 70 */
    int wait = 150 - 2 * (g->len - 5);
    if (g->state != PLAY || USEC - g->at < (u32)(wait < 70 ? 70 : wait) * 1000)
        return 0;
    g->at = USEC;
    g->dir = (g->dir + g->turn[0]) & 3;
    g->turn[0] = g->turn[1];
    g->turn[1] = 0;

    Pos n = *cell(g, 0);
    n.x += g->dir == 1 ? 1 : g->dir == 3 ? -1 : 0;
    n.y += g->dir == 2 ? 1 : g->dir == 0 ? -1 : 0;
    int ate = n.x == g->food.x && n.y == g->food.y;
    /* the tail moves out of the way unless the snake is growing;
       going off the left or top wraps to 255, so one test does both */
    if (n.x >= W || n.y >= H || on_snake(g, n.x, n.y, g->len - !ate)) {
        end(v);
        return 1;
    }
    if (++g->head == CELLS)
        g->head = 0;
    g->body[g->head] = n;
    if (ate) {
        g->len++;
        show_score(V_SCORE(v), g->len - 5);
        tone(500, 50000);
        if (g->len == CELLS)
            end(v);
        else
            place_food(g);
    }
    return 1;
}

IN(".snake.ev") int snake_event(View *v, Msg *m) {
    Game *g = G(v);
    switch (m->what) {
    case M_TICK:
        if (V_VISIBLE(v)) {
            if (V_RUN(v) == 2 && step(v))
                view_redraw(v);
            timer_period(V_TIMER(v), 0x14);
            timer_start(V_TIMER(v));
        }
        return 1;
    case M_WHEEL:
        wheel(G(v), wheel_delta(m));
        return 1;
    case M_NEW:
        snake_reset(v);
        show_score(V_SCORE(v), 0);
        break;
    case M_PLAY:
        if (g->state == TITLE)
            start(v);
        V_RUN(v) = 2;
        g->at = USEC;
        break;
    case M_LEAVE:
        V_RUN(v) = 1;
        break;
    case M_KEY: {
        u32 k = m->code >> 16;
        if (V_RUN(v) != 2)
            break;
        if (k == K_PREV || k == K_NEXT) {
            steer(g, k == K_NEXT ? 1 : -1);
            return 1;
        }
        if (k == K_SELECT) {
            /* ignore presses left over from the last frantic second */
            if (g->state == OVER && USEC - g->at > 700000) {
                start(v);
                view_redraw(v);
            }
            return 1;
        }
    }
    }
    return view_event(v, m);
}

IN(".snake.c") static void banner(Port *p, const char *s, int x, int w) {
    ink(p, 0);
    box(p, x - 8, 34, w + 16, 30);
    ink(p, 255);
    box(p, x - 6, 36, w + 12, 26);
    ink(p, 0);
    text(p, s, x, 42, 2);
}

IN(".snake.a") void snake_draw(View *v) {
    Game *g = G(v);
    Port p;
    open_port(v, &p);
    ink(&p, 0);
    box(&p, 0, 1, 160, 106);
    ink(&p, 255);
    box(&p, 1, 2, 158, 104);
    ink(&p, 0);
    /* join each cell to the next so the body reads as one line */
    for (int i = 0; i < g->len; i++) {
        Pos a = *cell(g, i), b = i + 1 < g->len ? *cell(g, i + 1) : a;
        int x = a.x < b.x ? a.x : b.x, y = a.y < b.y ? a.y : b.y;
        box(&p, 2 + x * CELL, 3 + y * CELL, a.x == b.x ? 5 : 11, a.y == b.y ? 5 : 11);
    }
    int fx = 2 + g->food.x * CELL, fy = 3 + g->food.y * CELL;
    box(&p, fx + 1, fy, 3, 5);
    box(&p, fx, fy + 1, 5, 3);
    ink(&p, 255);
    box(&p, fx + 2, fy + 2, 1, 1);
    Pos h = *cell(g, 0);
    box(&p, 4 + h.x * CELL, 5 + h.y * CELL, 1, 1);
    if (g->state == TITLE)
        banner(&p, "PRESS SELECT", 9, 142);
    if (g->state == OVER)
        banner(&p, "GAME OVER", 27, 106);
    port_free(&p, 0);
}
