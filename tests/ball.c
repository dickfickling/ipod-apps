/* How well can a moving ball be seen on the real screen, and hit? For deciding on a pinball game.
 * Wheel: speed. Select: size. Play: background. Previous or Next, as the ball lands: how far off you were. */
#include "ipod.h"

enum { W = 104, H = SCREEN_H, FLOOR = H - 6, NEAR = 300 };
static const u8 sizes[] = { 3, 5, 7, 9, 11 };
/* half the width of each row, counted from the middle, for each size */
static const u8 half[5][6] = { { 1, 1 }, { 2, 2, 1 }, { 3, 3, 2, 1 }, { 4, 4, 3, 3, 1 }, { 5, 5, 4, 4, 3, 1 } };
static const signed char way[][2] = { { 28, 96 }, { 45, 89 }, { 60, 80 }, { 71, 71 } };   /* in hundredths, 1 long */
static const char *const grounds[] = { "White", "Grey", "Dots", "Black" };
int x = 5000, y = 5000, dx = 60, dy = -80;    /* place in hundredths of a pixel */
int speed = 100, size = 2, ground, frames, rate, down, turned;
int landed = -NEAR, pressed = -NEAR, off, tries, total;
static int last, second;
static u8 dots[H * 40];

static void start(void) {
    ipod->take_buttons(1);
    for (int i = 0; i < (int)sizeof dots; i++)
        dots[i] = i % 40 >= W / 4 ? 0 : i / 40 & 1 ? 0x33 : 0xcc;
}
static void score(int by) {                    /* above 0: late */
    off = by;
    total += by;
    tries++;
    landed = pressed = -NEAR;                  /* each landing and press counts once */
}
static void tick(void) {
    int now = ipod->millis(), passed = now - last, r = sizes[size] / 2, d;
    last = now;
    if (passed > 100) passed = 100;
    x += dx * speed * passed / 1000;
    y += dy * speed * passed / 1000;
    if (x < r * 100) x = r * 100, dx = -dx;
    if (x > (W - 1 - r) * 100) x = (W - 1 - r) * 100, dx = -dx;
    if (y < r * 100) {                         /* a new direction, so it can't be learned */
        const signed char *v = way[ipod->random(4)];
        y = r * 100;
        dx = dx < 0 ? -v[0] : v[0];
        dy = v[1];
    }
    if (y > (FLOOR - 1 - r) * 100) {
        y = (FLOOR - 1 - r) * 100;
        dy = -dy;
        landed = now;
        if (now - pressed < NEAR) score(pressed - now);
    }
    d = ipod->held() & (1 << PREVIOUS | 1 << NEXT);
    if (d & ~down) {
        pressed = now;
        if (now - landed < NEAR) score(now - landed);
    }
    down = d;
    if (now - second >= 1000) {
        rate = frames * 1000 / (now - second);
        frames = 0;
        second = now;
    }
    ipod->redraw();
}
static void line(const char *name, int n, int at) {
    char s[16];
    ipod->format(s, "%d", n);
    ipod->text(name, W + 4, at, FONT_TINY, LEFT, BLACK);
    ipod->text(s, SCREEN_W - 1, at, FONT_TINY, RIGHT, BLACK);
}
static void draw(void) {
    int ink = ground == 3 ? WHITE : BLACK, r = sizes[size] / 2, cx = x / 100, cy = y / 100;
    frames++;
    if (ground == 1) ipod->fill(0, 0, W, H, LIGHT);
    if (ground == 2) ipod->screen(dots);
    if (ground == 3) ipod->fill(0, 0, W, H, BLACK);
    for (int i = -r; i <= r; i++) {
        int h = half[size][i < 0 ? -i : i];
        ipod->fill(cx - h, cy + i, 2 * h + 1, 1, ink);
    }
    /* a flipper: a line that jumps up */
    ipod->fill(4, down & 1 << PREVIOUS ? FLOOR - 8 : FLOOR, 42, 4, ink);
    ipod->fill(W - 46, down & 1 << NEXT ? FLOOR - 8 : FLOOR, 42, 4, ink);
    ipod->fill(W, 0, 1, H, BLACK);
    line("Speed", speed, 1);
    line("Size", sizes[size], 13);
    line("FPS", rate, 25);
    ipod->text(grounds[ground], W + 4, 37, FONT_TINY, LEFT, BLACK);
    if (tries) {
        char s[16];
        ipod->format(s, "%d ms", off < 0 ? -off : off);
        ipod->text(s, W + 4, 57, FONT_TINY, LEFT, BLACK);
        ipod->text(off < 0 ? "early" : "late", W + 4, 68, FONT_TINY, LEFT, BLACK);
        line("Avg", total / tries, 84);
        line("Hits", tries, 95);
    }
}
static int button(int b) {
    if (b == SELECT) size = (size + 1) % 5;
    if (b == PLAY) ground = (ground + 1) % 4;
    if (b == SELECT || b == PLAY) tries = total = 0;
    return 1;
}
static void wheel(int n) {
    turned += n;
    while (turned >= 4 && speed < 400) turned -= 4, speed += 10, tries = total = 0;
    while (turned <= -4 && speed > 20) turned += 4, speed -= 10, tries = total = 0;
    if (turned > 4 || turned < -4) turned = 0;
}
APP(.start = start, .tick = tick, .draw = draw, .button = button, .wheel = wheel);
