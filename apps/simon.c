/* Simon. The four squares are the four buttons under the screen, or on a click wheel. Menu is
 * one of them during your turn, and closes the app the rest of the time. */
#include "ipod.h"

enum { READY, WATCH, TURN, DONE, OVER };
enum { NONE = 4, ALL = 5 };

static u8 seq[100];
static int state, len, pos, lit, best;
static u32 since, dark_at;      /* when this phase began; when to unlight the square */
static const int NOTE[4] = { 1008, 1245, 838, 1662 };

static void show_score(void) {
    char left[24], right[12];
    ipod->format(left, "Best %d", best);
    ipod->format(right, "%d", state == READY || state == OVER ? len : len - 1);
    ipod->title(best ? left : "Simon", right);
}

static void phase(int s) {
    state = s;
    pos = 0;
    since = ipod->millis();
    ipod->use_menu(s == TURN);
    ipod->redraw();
}

static void light(int pad, int ms) {
    lit = pad;
    dark_at = ipod->millis() + ms;
    if (pad < NONE)
        ipod->tone(NOTE[pad], ms);
    ipod->redraw();
}

static void grow(void) {
    seq[len++] = ipod->random(4);
    phase(WATCH);
    show_score();
}

static void lose(void) {
    len--;
    phase(OVER);
    light(ALL, 1200);
    ipod->tone(440, 1200);
    if (len > best) {
        best = len;
        ipod->save("best", &best, sizeof best);
    }
    show_score();
}

static void start(void) {
    ipod->take_buttons(1);
    lit = NONE;
    ipod->load("best", &best, sizeof best);
    show_score();
}

static void tick(void) {
    u32 now = ipod->millis();
    if (lit != NONE) {
        if ((int)(now - dark_at) < 0)
            return;
        lit = NONE;
        since = now;
        ipod->redraw();
    }
    u32 t = now - since;
    if (state == WATCH && t >= (pos ? 60 : 700)) {
        if (pos == len)
            phase(TURN);
        else
            light(seq[pos++], len > 13 ? 200 : len > 5 ? 300 : 420);
    } else if (state == TURN && t > 5000) {
        lose();
    } else if (state == DONE && t > 300) {
        if (len == sizeof seq)
            lose();
        else
            grow();
    }
}

static int button(int b) {
    if (b == SELECT) {
        if (state == READY || (state == OVER && lit == NONE)) {
            len = 0;
            grow();
        }
        return 1;
    }
    if (state != TURN)
        return b != PLAY;
    if (b != seq[pos]) {
        lose();
        return 1;
    }
    light(b, 250);
    if (++pos == len)
        phase(DONE);
    return 1;
}

/* / lines, \ lines, a grid, and a diagonal cross */
static void hatch(int x0, int y0, int size, int kind) {
    for (int y = 0; y < size; y++) {
        int run = 0;
        for (int x = 0; x <= size; x++) {
            int a = (x + y) & 7, b = (x - y) & 7;
            int on = kind == 0 ? a < 2 : kind == 1 ? b < 2
                   : kind == 2 ? (x & 7) == 3 || (y & 7) == 3 : !a || !b;
            if (on && x < size) {
                run++;
            } else if (run) {
                ipod->fill(x0 + x - run, y0 + y, run, 1, BLACK);
                run = 0;
            }
        }
    }
}

static void draw_square(int i, int x, int y, int size, int on) {
    ipod->fill(x, y, size, size, BLACK);
    if (!on) {
        ipod->fill(x + 2, y + 2, size - 4, size - 4, WHITE);
        hatch(x + 2, y + 2, size - 4, i);
    }
}

/* on a click wheel they are where the buttons are */
static void draw_wheel(void) {
    static const char *const SAY[][2] = { { "Press", "Select" }, { "Watch", "" }, { "Your", "Turn" }, { "Your", "Turn" }, { "Game", "Over" } };
#ifdef MINI
    enum { SIZE = 28 };
    static const u8 AT[4][2] = { { 50, 30 }, { 79, 1 }, { 79, 59 }, { 108, 30 } };
#else
    enum { SIZE = 34 };
    static const u8 AT[4][2] = { { 54, 36 }, { 89, 1 }, { 89, 71 }, { 124, 36 } };
#endif
    ipod->text(SAY[state][0], 5, 6, FONT_MENU, LEFT, BLACK);
    ipod->text(SAY[state][1], 5, 22, FONT_MENU, LEFT, BLACK);
    for (int i = 0; i < 4; i++)
        draw_square(i, AT[i][0], AT[i][1], SIZE, lit == i || lit == ALL);
}

static void draw(void) {
    if (CLICK_WHEEL) {
        draw_wheel();
        return;
    }
    static const char *const SAY[] = { "Press Select", "Watch", "Your Turn", "Your Turn", "Game Over" };
    ipod->text(SAY[state], SCREEN_W / 2, 8, FONT_BIG, CENTER, BLACK);
    for (int i = 0; i < 4; i++) {
        int x = 2 + 40 * i, on = lit == i || lit == ALL;
        draw_square(i, x, 33, 36, on);
        /* points at the button; filled when lit */
        for (int k = 0; k < 9; k++) {
            int w = 17 - 2 * k;
            ipod->fill(x + 10 + k, 84 + k, on || w <= 6 ? w : 3, 1, BLACK);
            ipod->fill(x + 10 + k + w - 3, 84 + k, w <= 6 ? 0 : 3, 1, BLACK);
        }
    }
}

APP(.start = start, .draw = draw, .tick = tick, .button = button);
