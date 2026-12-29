/* Snake. Next turns right, previous turns left; it speeds up as it eats. */
#include "ipod.h"

enum { CELL = 6, W = (SCREEN_W - 4) / CELL, H = (SCREEN_H - 5) / CELL, CELLS = W * H };
enum { WIDE = W * CELL + 4, TALL = H * CELL + 4, X0 = (SCREEN_W - WIDE) / 2 };      /* with its border */
enum { READY, PLAYING, OVER };
typedef struct { u8 x, y; } Pos;

static Pos body[CELLS], food;   /* body is a ring; head is the index of the head */
static int state, dir, head, len, best;
static int turns[2];            /* queued: -1 left, 1 right */
static u32 moved;

static Pos *cell(int i) { return &body[(head - i + CELLS) % CELLS]; }

static int on_snake(int x, int y, int n) {
    while (n--)
        if (cell(n)->x == x && cell(n)->y == y)
            return 1;
    return 0;
}

static void place_food(void) {
    do {
        food.x = ipod->random(W);
        food.y = ipod->random(H);
    } while (on_snake(food.x, food.y, len));
}

static void show_score(void) {
    char left[24], right[12];
    ipod->format(left, "Best %d", best);
    ipod->format(right, "%d", len - 5);
    ipod->title(best ? left : "Snake", right);
}

static void reset(void) {
    dir = 1;
    turns[0] = turns[1] = 0;
    len = 5;
    head = 4;
    for (int i = 0; i < 5; i++)
        body[i] = (Pos){ 6 + i, H - 5 };
    place_food();
    show_score();
}

static void start(void) {
    ipod->take_buttons(1);
    ipod->load("best", &best, sizeof best);
    reset();
}

static void end(void) {
    state = OVER;
    ipod->tone(440, 600);
    if (len - 5 > best) {
        best = len - 5;
        ipod->save("best", &best, sizeof best);
        show_score();
    }
}

static void tick(void) {
    u32 now = ipod->millis();
    int wait = 150 - 2 * (len - 5);
    if (state != PLAYING || now - moved < (u32)(wait < 70 ? 70 : wait))
        return;
    moved = now;
    ipod->redraw();
    dir = (dir + turns[0]) & 3;   /* up, right, down, left */
    turns[0] = turns[1];
    turns[1] = 0;

    int x = cell(0)->x + (dir == 1) - (dir == 3), y = cell(0)->y + (dir == 2) - (dir == 0);
    int ate = x == food.x && y == food.y;
    /* the tail moves out of the way unless the snake is growing */
    if (x < 0 || y < 0 || x >= W || y >= H || on_snake(x, y, len - !ate)) {
        end();
        return;
    }
    head = (head + 1) % CELLS;
    body[head] = (Pos){ x, y };
    if (ate) {
        len++;
        show_score();
        ipod->tone(1500, 50);
        if (len == CELLS)
            end();
        else
            place_food();
    }
}

static int button(int b) {
    if (b == PREVIOUS || b == NEXT) {
        turns[turns[0] != 0] = b == NEXT ? 1 : -1;
        return 1;
    }
    /* ignore presses left over from the last frantic second */
    if (b == SELECT && (state == READY || (state == OVER && ipod->millis() - moved > 700))) {
        if (state == OVER)
            reset();
        state = PLAYING;
        moved = ipod->millis();
        ipod->redraw();
    }
    return b == SELECT;
}

static void banner(const char *s) {
    ipod->fill(SCREEN_W / 2 - 56, SCREEN_H / 2 - 16, 112, 29, BLACK);
    ipod->fill(SCREEN_W / 2 - 54, SCREEN_H / 2 - 14, 108, 25, WHITE);
    ipod->text(s, SCREEN_W / 2, SCREEN_H / 2 - 9, FONT_MENU, CENTER, BLACK);
}

static void draw(void) {
    ipod->fill(X0, 1, WIDE, TALL, BLACK);
    ipod->fill(X0 + 1, 2, WIDE - 2, TALL - 2, WHITE);
    /* join each cell to the next so the body reads as one line */
    for (int i = 0; i < len; i++) {
        Pos a = *cell(i), b = i + 1 < len ? *cell(i + 1) : a;
        int x = a.x < b.x ? a.x : b.x, y = a.y < b.y ? a.y : b.y;
        ipod->fill(X0 + 2 + x * CELL, 3 + y * CELL, a.x == b.x ? 5 : 11, a.y == b.y ? 5 : 11, BLACK);
    }
    ipod->fill(X0 + 4 + cell(0)->x * CELL, 5 + cell(0)->y * CELL, 1, 1, WHITE);
    static const u8 APPLE[] = { 0x70, 0xf8, 0xd8, 0xf8, 0x70 };
    ipod->image(APPLE, X0 + 2 + food.x * CELL, 3 + food.y * CELL, 5, 5, BLACK);
    if (state != PLAYING)
        banner(state == READY ? "Press Select" : "Game Over");
}

APP(.start = start, .draw = draw, .tick = tick, .button = button);
