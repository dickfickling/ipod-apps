/* Spin. Turn the wheel the way the arrow points: a point for each whole turn. Now and then the arrow flips, and
 * turns the wrong way cost a point each. Nothing happens if you stop. The score is kept; hold Select to start over. */
#include "ipod.h"

#ifdef MINI
enum { INNER = 34, OUTER = 42, MARK = 28, TIP = 22, HEAD = 16, SHAFT = 5, MIDDLE = 44, SIDE = 113, UP = 9 };
#else
enum { INNER = 41, OUTER = 50, MARK = 34, TIP = 27, HEAD = 20, SHAFT = 6, MIDDLE = 53, SIDE = 132, UP = 0 };
#endif
enum { TURN = 96, MIDDLE_X = MIDDLE, MIDDLE_Y = MIDDLE, SOONEST = 30000, LATEST = 60000 };      /* ms between flips */
static struct { int score, best, part; } S;                    /* part: steps towards the next point, or away from it */
static int way, flip_at, held_since, spun;                     /* way: 1 right, -1 left; spun: where the finger's mark is */
static const u8 SINE[25] = { 0, 7, 13, 20, 26, 33, 39, 45, 51, 56, 62, 67, 72, 77, 81, 85, 88, 92, 94, 97, 98, 100, 100, 100, 100 };
static u8 picture[SCREEN_H * ROW_BYTES] __attribute__((aligned(4)));

static int sine(int k) {                                       /* k in steps, from the top; hundredths */
    k = (k % TURN + TURN) % TURN;
    return k < 24 ? SINE[k] : k < 48 ? SINE[48 - k] : k < 72 ? -SINE[k - 48] : -SINE[TURN - k];
}
static void dot(int x, int y, int shade) {
    if ((u32)x >= SCREEN_W || (u32)y >= SCREEN_H) return;
    int at = 6 - (x & 3) * 2;
    u8 *b = &picture[y * ROW_BYTES + (x >> 2)];
    *b = (*b & ~(3 << at)) | shade << at;
}
static void next_flip(void) { flip_at = ipod->millis() + SOONEST + ipod->random(LATEST - SOONEST); }
static void start(void) {
    ipod->take_buttons(1);
    ipod->load("score", &S, sizeof S);
    way = ipod->random(2) ? 1 : -1;
    next_flip();
}
static void tick(void) {
    int now = ipod->millis();
    if (now >= flip_at) way = -way, next_flip(), ipod->redraw();
    if (!(ipod->held() >> SELECT & 1)) held_since = now;
    else if (now - held_since > 1500 && (S.score || S.part)) S.score = S.part = 0, ipod->tone(300, 150), ipod->redraw();
}
static void wheel(int n) {
    S.part += n * way;
    spun += n;
    if (S.part >= TURN) S.part -= TURN, S.score++, ipod->tone(1200, 12);
    if (S.part <= -TURN) S.part += TURN, S.score--, ipod->tone(250, 60);
    if (S.score > S.best) S.best = S.score;
    ipod->redraw();
}
static void draw(void) {
    char s[16];
    for (int i = 0; i < (int)sizeof picture; i++) picture[i] = 0;
    for (int k = 0; k < TURN; k++) {                           /* the turn so far fills the ring; dark is towards a point */
        int done = S.part * way > 0 ? k < S.part * way : S.part && k >= TURN + S.part * way;
        for (int r = INNER * 2; r < OUTER * 2; r++)
            dot(MIDDLE_X + (sine(k) * r + 10100) / 200 - 50, MIDDLE_Y - (sine(k + 24) * r - 10100) / 200 + 50 - 101 + 1, done ? S.part > 0 ? 3 : 1 : r == INNER * 2 || r == OUTER * 2 - 1 ? 2 : 0);
    }
    int mx = MIDDLE_X + sine(spun) * MARK / 100, my = MIDDLE_Y - sine(spun + 24) * MARK / 100;
    for (int y = -3; y < 4; y++) for (int x = -3; x < 4; x++) if (x * x + y * y < 12) dot(mx + x, my + y, 2);
    for (int x = -TIP; x <= TIP; x++) {                           /* the arrow */
        int h = x < TIP + 1 - HEAD - 5 ? SHAFT : TIP - x > HEAD ? HEAD : TIP - x;
        for (int y = -h; y <= h; y++) dot(MIDDLE_X + x * way, MIDDLE_Y + y, 3);
    }
    ipod->screen(picture);
    ipod->format(s, "%d", S.score);
    ipod->text(s, SIDE, 28 - UP, FONT_BIG, CENTER, BLACK);
    ipod->text(S.score == 1 ? "spin" : "spins", SIDE, 48 - UP, FONT_SMALL, CENTER, BLACK);
    ipod->format(s, "Best %d", S.best);
    ipod->text(s, SIDE, 72 - UP, FONT_TINY, CENTER, BLACK);
}
static void stop(void) { ipod->save("score", &S, sizeof S); }
APP(start, draw, tick, 0, wheel, stop);
