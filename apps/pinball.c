/* Pinball. One table that fits the screen, kept plain because the screen is slow: a solid ball on white,
 * and nothing else moves but the flippers.
 *
 * Previous and Next are the flippers, Select pulls the plunger, a flick of the wheel nudges the table.
 * Light all three lanes at the top for a higher multiplier. Knock down the three targets on the left to
 * light the hole on the right, which then pays the jackpot.
 *
 * The world runs in steps of 4 ms. Places are in 65536ths of a pixel, speeds in those per step. */
#include "ipod.h"

enum { ONE = 65536, STEP = 4, MID2 = 107 };                    /* MID2: twice the middle of the playfield */
#define PX(n) ((int)((n) * 65536.0))
#define SPEED(n) ((int)((n) * 65536.0 * STEP / 1000))          /* pixels a second */
#define MS(n) ((n) / STEP)
#define MUL(a, b) ((int)((long long)(a) * (b) >> 14))          /* by a fraction in 16384ths */

/* ---- things to adjust ---- */
#define GRAVITY    ((int)(62 * 65536.0 * STEP * STEP / 1000000))   /* pixels a second, a second */
#define TOP_SPEED  SPEED(185)
#define SWING      ((int)(0.036 * 65536))                      /* a flipper's turn in a step, in radians */
#define UP         ((int)(0.42 * 65536))
#define DOWN       ((int)(-0.47 * 65536))
enum { BALL = 7, FLIPPER = 18, BALLS = 3 };
static const u8 PACE[] = { 60, 80, 100, 120, 140 };            /* per cent */
static const u8 HELP[] = { 0, 20, 40, 60, 80, 100 };           /* ms by which a press counts as earlier */

typedef struct { int ax, ay, ux, uy, len; } Seg;               /* start; direction in 16384ths; length in 256ths */
/* the first WALLS are drawn as they are; the playfield's are given for the left and mirrored */
static const u8 OUTLINE[][4] = {                               /* x, y to x, y */
    { 2, 128, 2, 30 }, { 2, 30, 6, 16 }, { 6, 16, 16, 6 }, { 16, 6, 30, 2 }, { 30, 2, 90, 2 },
    { 90, 2, 103, 6 }, { 103, 6, 113, 16 }, { 113, 16, 117, 30 }, { 117, 30, 117, 128 }, { 105, 30, 105, 128 },
    { 47, 12, 47, 19 }, { 60, 12, 60, 19 }, { 34, 12, 34, 19 }, { 73, 12, 73, 19 },
    { 105, 72, 98, 79 }, { 2, 74, 8, 80 },
};
static const u8 SIDES[][4] = {
    { 12, 87, 12, 98 }, { 12, 98, 29, 109 }, { 25, 77, 25, 90 }, { 25, 90, 37, 96 }, { 37, 96, 25, 77 },   /* the last kicks */
};
enum { OUT = sizeof OUTLINE / 4, SIDE = sizeof SIDES / 4, WALLS = OUT + 2 * SIDE, GATE = WALLS, TARGET, SEGS = TARGET + 3 };
static const u8 BUMPERS[3][2] = { { 34, 38 }, { 73, 38 }, { 53, 58 } };
static const u8 LANES[3] = { 40, 53, 66 };
enum { BUMPER = 7, LANE_Y = 15, HOLE_X = 98, HOLE_Y = 56, PIVOT_X = 31, PIVOT_Y = 111, TARGET_X = 5, TARGET_Y = 40, REST_X = 111, REST_Y = 116 };

enum { READY, LIVE, HOLE, WAIT, OVER };                        /* WAIT: between balls */
typedef struct {
    int x, y, vx, vy;
    int angle[2], turn[2], keys;                               /* flippers: up is above 0 */
    int state, timer, now, launched, quiet, free_at;           /* free_at: when the hole works again */
    int score, ball, times, lanes, on_lane, targets, targets_back, lit, jackpots, saved;
    int tilt, tilted, stuck, stuck_x, stuck_y;
    int flash[5];                                              /* bumpers and kickers: dark until then */
    int pull;
    char say[2][10];
    int say_until;
} Game;
Game G;
static Game past[8];                                           /* one for each tick */
static int past_at;
int in_list, row, going, keys, wait_release, left_over, last, silent, tone_ends, flicked, flick_at, best;
static struct { int pace, help, best; } settings;
static Seg segs[SEGS];
static u8 base[FULL_H * 40], picture[FULL_H * 40];

/* ---- helpers ---- */
static int root(u32 n) {
    u32 r = 0, b = 1u << 30;
    while (b > n) b >>= 2;
    for (; b; b >>= 2)
        if (n >= r + b) n -= r + b, r = (r >> 1) + b;
        else r >>= 1;
    return r;
}
static void beep(int hz, int ms) {
    int now = ipod->millis();
    if (silent || tone_ends - now > 40) return;                /* they queue, and late ones are worse than none */
    tone_ends = (tone_ends > now ? tone_ends : now) + ms;
    ipod->tone(hz, ms);
}
static void say(const char *a, const char *b) {
    ipod->format(G.say[0], "%s", a);
    ipod->format(G.say[1], "%s", b);
    G.say_until = G.now + MS(2500);
}
static void add(int n) { G.score += n * G.times; }

/* ---- the ball against one thing ---- */
static int nx, ny, along;                                      /* where it was touched: outward, and how far along */
static int touch(int ax, int ay, int ux, int uy, int len, int r) {     /* r in 256ths */
    int dx = (G.x - ax) >> 8, dy = (G.y - ay) >> 8, t, d;
    t = MUL(dx, ux) + MUL(dy, uy);
    if (t < 0) t = 0;
    if (t > len) t = len;
    dx -= MUL(ux, t), dy -= MUL(uy, t);
    if (dx >= r || dx <= -r || dy >= r || dy <= -r) return 0;
    d = root(dx * dx + dy * dy);
    if (d >= r) return 0;
    along = t;
    if (!d) nx = uy, ny = -ux;
    else nx = dx * 16384 / d, ny = dy * 16384 / d;
    G.x += MUL(nx, r - d) * 256;
    G.y += MUL(ny, r - d) * 256;
    return 1;
}
/* bounce off what moves at (sx, sy), keeping `spring` 16384ths; returns how hard it hit */
static int bounce(int spring, int sx, int sy) {
    int v = MUL(G.vx - sx, nx) + MUL(G.vy - sy, ny);
    if (v >= 0) return 0;
    G.vx -= MUL(nx, v + MUL(v, spring));
    G.vy -= MUL(ny, v + MUL(v, spring));
    return -v;
}
static void kick(int v) {                                      /* leave at least this fast */
    int out = MUL(G.vx, nx) + MUL(G.vy, ny);
    if (out < v) G.vx += MUL(nx, v - out), G.vy += MUL(ny, v - out);
}

/* ---- one step ---- */
static void new_ball(void) {
    G.x = PX(REST_X), G.y = PX(REST_Y), G.vx = G.vy = 0;
    G.state = READY;
    G.pull = 0;
    G.tilt = G.tilted = 0;
}
static void new_game(void) {
    for (int i = 0; i < (int)sizeof G; i++) ((u8 *)&G)[i] = 0;
    G.times = G.ball = 1;
    G.angle[0] = G.angle[1] = DOWN;
    new_ball();
    say("Hold", "Select");
}
static void flippers(void) {
    int want = G.tilted || G.state == OVER ? 0 : G.keys;
    for (int i = 0; i < 2; i++) {
        int to = want >> i & 1 ? UP : DOWN, was = G.angle[i], a = was;
        if (a < to) a = a + SWING > to ? to : a + SWING;
        if (a > to) a = a - SWING < to ? to : a - SWING;
        G.angle[i] = a;
        G.turn[i] = a - was;
    }
}
static void aim(int side, int *ux, int *uy) {                  /* a flipper's direction */
    int a = G.angle[side] >> 2, q = MUL(a, a);                 /* series; the angle is small */
    int sine = a - MUL(a, q) / 6, cosine = 16384 - q / 2 + MUL(q, q) / 24;
    *ux = side ? -cosine : cosine;
    *uy = -sine;
}
static void lost(void) {
    if (!G.saved && G.now - G.launched < MS(12000) && !G.tilted) {
        G.saved = 1;
        new_ball();
        say("Ball", "saved");
        beep(660, 60);
        return;
    }
    G.state = WAIT;
    G.timer = G.now + MS(1200);
    beep(180, 150);
    if (G.ball < BALLS) say("Lost", "it");
}
static void rules(void) {
    int px = G.x >> 16, py = G.y >> 16, lane = 0;
    for (int i = 0; i < 3; i++) {
        int d = px - LANES[i];
        if (d > -6 && d < 6 && py > LANE_Y - 4 && py < LANE_Y + 4) lane = i + 1;
    }
    if (lane && lane != G.on_lane) {
        add(50);
        beep(1200, 30);
        G.lanes |= 1 << (lane - 1);
        if (G.lanes == 7) {
            G.lanes = 0;
            add(500);
            if (G.times < 5) G.times++;
            char s[10];
            ipod->format(s, "x%d", G.times);
            say("Scores", s);
            beep(1600, 80);
        }
    }
    G.on_lane = lane;
    if (G.targets_back && G.now >= G.targets_back) G.targets = G.targets_back = 0;
    if (G.now >= G.free_at && G.quiet == 0) {
        int dx = (G.x - PX(HOLE_X)) >> 8, dy = (G.y - PX(HOLE_Y)) >> 8;
        if (dx * dx + dy * dy < 900 * 900 && G.vx < SPEED(95) && G.vx > -SPEED(95) && G.vy < SPEED(95) && G.vy > -SPEED(95)) {
            G.state = HOLE;
            G.timer = G.now + MS(900);
            G.x = PX(HOLE_X), G.y = PX(HOLE_Y), G.vx = G.vy = 0;
            if (G.lit) {
                add(5000);
                G.lit = 0;
                say("Jackpot", "");
                beep(1000, 60), beep(1500, 60);
                if (++G.jackpots == 3) G.ball--, say("Extra", "ball");
            } else {
                add(250);
                beep(800, 60);
            }
        }
    }
}
static void slow_down(void) {
    int fast = root(((G.vx >> 4) * (G.vx >> 4)) + ((G.vy >> 4) * (G.vy >> 4))) << 4;
    if (fast > TOP_SPEED) {
        int k = (TOP_SPEED >> 4) * 16384 / (fast >> 4);
        G.vx = MUL(G.vx, k), G.vy = MUL(G.vy, k);
    }
}
static void step(void) {
    G.now++;
    flippers();
    if (G.tilt > 0) G.tilt--;
    if (G.state == WAIT && G.now >= G.timer) {
        G.lanes = 0;
        G.saved = 0;
        if (++G.ball > BALLS) {
            G.ball = BALLS;
            G.state = OVER;
            say("Game", "over");
        } else {
            new_ball();
            say("Hold", "Select");
        }
    }
    if (G.state == HOLE && G.now >= G.timer) {
        G.state = LIVE;
        G.free_at = G.now + MS(1500);
        G.vx = -SPEED(75), G.vy = -SPEED(35);
        beep(400, 40);
    }
    if (G.state != LIVE) return;

    G.vy += GRAVITY;
    slow_down();
    G.x += G.vx, G.y += G.vy;

    enum { R = BALL * 128 + 128, WALL = 7400, RUBBER = 9800 }; /* the ball's radius and half a line */
    for (int i = 0; i < SEGS; i++) {
        const Seg *s = &segs[i];
        int target = i - TARGET;
        if (i == GATE && G.quiet) continue;                    /* open while a new ball comes out */
        if (target >= 0 && G.targets >> target & 1) continue;
        if (!touch(s->ax, s->ay, s->ux, s->uy, s->len, R)) continue;
        int hard = bounce(target >= 0 ? RUBBER : WALL, 0, 0);
        for (int k = 0; k < 2; k++)
            if (i == OUT + SIDE - 1 + k * SIDE && hard > SPEED(12) && along > 400 && along < s->len - 400 && !G.tilted) {
                kick(SPEED(95));
                G.flash[3 + k] = G.now + MS(120);
                add(10);
                beep(500, 25);
            }
        if (target >= 0 && !G.quiet) {
            G.targets |= 1 << target;
            add(100);
            beep(900, 30);
            if (G.targets == 7) {
                G.targets_back = G.now + MS(1500);
                add(500);
                G.lit = 1;
                say("Hole", "is lit");
                beep(1400, 80);
            }
        }
    }
    for (int i = 0; i < 3; i++)
        if (touch(PX(BUMPERS[i][0]), PX(BUMPERS[i][1]), 16384, 0, 0, R + BUMPER * 256 - 64)) {
            bounce(RUBBER, 0, 0);
            if (G.tilted) continue;
            kick(SPEED(100));
            G.flash[i] = G.now + MS(120);
            add(20);
            beep(700 + 100 * i, 25);
        }
    for (int i = 0; i < 2; i++) {
        int ux, uy;
        aim(i, &ux, &uy);
        if (touch(i ? PX(MID2 - PIVOT_X) : PX(PIVOT_X), PX(PIVOT_Y), ux, uy, FLIPPER * 256, R + 384)) {
            int v = (along * G.turn[i]) >> 8;                  /* how fast the flipper moves there */
            bounce(G.turn[i] > 0 ? 4000 : 4600, i ? -MUL(uy, -v) : MUL(uy, v), i ? MUL(ux, v) : -MUL(ux, v));
        }
    }
    slow_down();
    if (G.quiet && G.x < PX(98)) G.quiet = 0;                  /* it's out: shut the gate */
    if (G.quiet && G.y > PX(REST_Y) && G.vy > 0) new_ball();       /* it came back down */
    rules();
    if (G.y > PX(134)) lost();
    /* a ball lying somewhere gets a push; on a raised flipper that's how it's caught */
    int mx = (G.x - G.stuck_x) >> 16, my = (G.y - G.stuck_y) >> 16;
    if (mx * mx + my * my > 9 || G.keys || G.state != LIVE)
        G.stuck = G.now, G.stuck_x = G.x, G.stuck_y = G.y;
    else if (G.now - G.stuck > MS(2000))
        G.vx = G.x > PX(MID2 / 2) ? -SPEED(50) : SPEED(50), G.vy = -SPEED(70), G.stuck = G.now;
}

/* ---- the app ---- */
static void open_list(void) {
    in_list = 1, row = 0;
    ipod->full_screen(0);
}
static void start(void) {
    ipod->use_menu(1);
    ipod->take_buttons(1);
    settings.pace = 2;
    ipod->load("settings", &settings, sizeof settings);
    if (settings.pace < 0 || settings.pace > 4 || settings.help < 0 || settings.help > 5) settings.pace = 2, settings.help = 0;
    going = ipod->load("game", &G, sizeof G) && G.state != OVER;
    if (!going) new_game();
    for (int i = 0; i < SEGS; i++) {
        Seg *s = &segs[i];
        int x, y, x2, y2, side = i - OUT;
        if (side < 0) x = OUTLINE[i][0], y = OUTLINE[i][1], x2 = OUTLINE[i][2], y2 = OUTLINE[i][3];
        else if (i < WALLS) {
            const u8 *p = SIDES[side % SIDE];
            x = p[0], y = p[1], x2 = p[2], y2 = p[3];
            if (side >= SIDE) x = MID2 - x, x2 = MID2 - x2;
        } else if (i == GATE) x = 105, y = 30, x2 = 114, y2 = 17;
        else x = x2 = TARGET_X, y = TARGET_Y + (i - TARGET) * 8, y2 = y + 6;
        int dx = x2 - x, dy = y2 - y;
        s->ax = x * ONE, s->ay = y * ONE;
        s->len = root((dx * dx + dy * dy) << 16);
        s->ux = dx * 256 * 16384 / s->len, s->uy = dy * 256 * 16384 / s->len;
    }
    open_list();
}
static void keep(void) {
    if (G.score > settings.best) settings.best = G.score;
    ipod->save("settings", &settings, sizeof settings);
}
static void nudge(int way) {
    if (G.state != LIVE || G.tilted) return;
    G.vx += way * SPEED(28);
    G.vy -= SPEED(18);
    G.tilt += MS(1500);
    beep(150, 20);
    if (G.tilt > MS(3600)) {
        G.tilted = 1;
        say("Tilt", "");
        beep(120, 250);
    }
}
static void tick(void) {
    int now = ipod->millis(), passed = now - last, held = ipod->held(), was = keys, pace = PACE[settings.pace];
    last = now;
    keys = (held >> PREVIOUS & 1) | (held >> NEXT & 1) << 1 | (held >> SELECT & 1) << 2;
    if (wait_release && !(keys & 4)) wait_release = 0;
    if (wait_release) keys &= 3;
    if (in_list) return;
    if (passed > 60) passed = 60;
    if (passed < 0) passed = 0;

    int pressed = keys & ~was & 3;
    G.keys = keys & 3;
    if (pressed) {
        int l = G.lanes;
        const Game *p = &past[(past_at - HELP[settings.help] / 20) & 7];
        if (settings.help && G.state == LIVE && p->state == LIVE && p->ball == G.ball && !p->quiet && p->now < G.now && G.now - p->now < MS(200)) {
            int until = G.now;                                 /* as if it had been pressed back then */
            G = *p;
            G.keys = keys & 3;
            silent = 1;
            while (G.now < until && G.state == LIVE) step();
            silent = 0;
            l = G.lanes;
        }
        if (pressed & 1) l = (l >> 1 | l << 2) & 7;
        if (pressed & 2) l = (l << 1 | l >> 2) & 7;
        G.lanes = l;
        if (!G.tilted) beep(300, 10);
    }
    if (G.state == READY) {
        if (keys & 4) {
            G.pull += passed;
            if (G.pull > 900) G.pull = 900;
        } else if (G.pull) {                                   /* any pull gets it out; how hard decides where it goes */
            G.vy = -(SPEED(140) + G.pull * (SPEED(40) / 900));
            G.pull = 0;
            G.state = LIVE;
            G.quiet = 1;
            G.launched = G.now;
            G.say_until = 0;
            beep(250, 30);
        }
    }
    if (G.state == OVER) {
        if (going) going = 0, best = G.score > settings.best, keep(), ipod->save("game", &G, sizeof G);
        if (keys & ~was & 4) new_game(), going = 1, wait_release = 1, keys &= 3;
    }
    left_over += passed * pace;
    while (left_over >= STEP * 100) left_over -= STEP * 100, step();
    past_at = (past_at + 1) & 7;
    past[past_at] = G;
    ipod->redraw();
}
static int button(int b) {
    if (b == MENU) {
        if (in_list) ipod->quit();
        else open_list();
        ipod->redraw();
    }
    if (b == SELECT && in_list) {
        int what = row + !going;                               /* no Continue without a game */
        if (what < 2) {
            if (what) new_game(), going = 1;
            for (int i = 0; i < 8; i++) past[i] = G;
            in_list = 0;
            ipod->full_screen(1);
            wait_release = 1;
            left_over = what ? 0 : -1000 * 100;                /* a second to find the ball again */
        }
        if (what == 2) settings.pace = (settings.pace + 1) % 5;
        if (what == 3) settings.help = (settings.help + 1) % 6;
        if (what > 1) keep();
        ipod->redraw();
    }
    return 1;
}
static void wheel(int n) {
    int now = ipod->millis();
    if (now - flick_at > 200) flicked = 0;
    flick_at = now;
    flicked += n;
    if (in_list) {
        int rows = 3 + going;
        if (flicked >= 6 || flicked <= -6) {
            row += flicked > 0 ? 1 : -1;
            flicked = 0;
            if (row < 0) row = 0;
            if (row >= rows) row = rows - 1;
            ipod->redraw();
        }
    } else if (flicked >= 8 || flicked <= -8) {
        nudge(flicked > 0 ? 1 : -1);
        flicked = -10 * (flicked > 0 ? 1 : -1);                /* one flick, one nudge */
    }
}
static void stop(void) {
    keep();
    if (going) ipod->save("game", &G, sizeof G);
}

/* ---- pictures ---- */
static void dot(u8 *p, int x, int y, int black) {
    if ((u32)x >= SCREEN_W || (u32)y >= FULL_H) return;
    u8 *b = &p[y * 40 + (x >> 2)], m = 0xc0 >> (x & 3) * 2;
    *b = black ? *b | m : *b & ~m;
}
static void line(u8 *p, int x, int y, int x2, int y2) {
    int dx = x2 - x, dy = y2 - y, n = dx < 0 ? -dx : dx, m = dy < 0 ? -dy : dy;
    if (m > n) n = m;
    for (int i = 0; i <= n; i++)
        dot(p, x + (n ? (dx * i * 2 + (dx < 0 ? -n : n)) / (2 * n) : 0), y + (n ? (dy * i * 2 + (dy < 0 ? -n : n)) / (2 * n) : 0), 1);
}
/* black outside `hollow`; sizes are the square of the distance, for round edges */
static void disc(u8 *p, int x, int y, int r2, int hollow) {
    for (int j = -8; j <= 8; j++)
        for (int i = -8; i <= 8; i++) {
            int d = i * i + j * j;
            if (d <= r2) dot(p, x + i, y + j, d >= hollow);
        }
}
static void draw_list(void) {
    static const char *const names[] = { "Continue", "New Game", "Ball Speed", "Flipper Help" };
    char s[24];
    for (int i = 0; i < 3 + going; i++) {
        int what = i + !going, y = i * 18, ink = i == row ? WHITE : BLACK;
        if (i == row) ipod->fill(0, y, SCREEN_W, 18, BLACK);
        ipod->text(names[what], 6, y + 1, FONT_MENU, LEFT, ink);
        if (what == 2) ipod->format(s, "%d%%", PACE[settings.pace]);
        else if (what == 3) ipod->format(s, settings.help ? "%d ms" : "Off", HELP[settings.help]);
        else continue;
        ipod->text(s, SCREEN_W - 6, y + 1, FONT_MENU, RIGHT, ink);
    }
    ipod->format(s, "Best: %d", settings.best);
    ipod->text(s, SCREEN_W / 2, 74, FONT_SMALL, CENTER, BLACK);
    ipod->text("Previous and Next: flippers", SCREEN_W / 2, 87, FONT_TINY, CENTER, BLACK);
    ipod->text("Select: launch   Wheel: nudge", SCREEN_W / 2, 96, FONT_TINY, CENTER, BLACK);
}
static void draw(void) {
    u8 *p = picture;
    char s[16];
    if (in_list) {
        draw_list();
        return;
    }
    if (!base[2 * 40 + 10])
        for (int i = 0; i < WALLS; i++) {
            const Seg *g = &segs[i];
            int x = g->ax / ONE, y = g->ay / ONE;
            line(base, x, y, x + ((MUL(g->ux, g->len) + 128) >> 8), y + ((MUL(g->uy, g->len) + 128) >> 8));
        }
    for (int i = 0; i < (int)sizeof base / 4; i++) ((u32 *)p)[i] = ((u32 *)base)[i];
    for (int i = 0; i < 3; i++) {
        disc(p, BUMPERS[i][0], BUMPERS[i][1], 52, G.flash[i] > G.now ? 0 : 30);
        if (G.flash[i] <= G.now) disc(p, BUMPERS[i][0], BUMPERS[i][1], 5, 0);
        disc(p, LANES[i], LANE_Y, 5, G.lanes >> i & 1 ? 0 : 4);
        if (!(G.targets >> i & 1))
            for (int x = TARGET_X - 2; x <= TARGET_X; x++) line(p, x, TARGET_Y + i * 8, x, TARGET_Y + i * 8 + 6);
    }
    for (int k = 0; k < 2; k++)                                /* a kicker fills in when it kicks */
        if (G.flash[3 + k] > G.now)
            for (int y = 77; y < 96; y++) {
                int a = 25, b = 25 + (y - 77) * 12 / 19;
                if (k) line(p, MID2 - b, y, MID2 - a, y);
                else line(p, a, y, b, y);
            }
    if (!G.quiet && G.state != READY) line(p, 105, 30, 114, 17);
    disc(p, HOLE_X, HOLE_Y, 20, G.lit && G.now / MS(300) & 1 ? 0 : 12);
    for (int i = 0; i < 2; i++) {
        int ux, uy, x = i ? MID2 - PIVOT_X : PIVOT_X;
        aim(i, &ux, &uy);
        for (int t = 0; t <= FLIPPER; t++)
            disc(p, x + ((ux * t + 8192) >> 14), PIVOT_Y + ((uy * t + 8192) >> 14), t < 12 ? 5 : 2, 0);
    }
    int bx = (G.x + ONE / 2) >> 16, by = (G.y + ONE / 2) >> 16;
    if (G.state == READY) by += G.pull / 180;
    if (G.state != WAIT && G.state != OVER) disc(p, bx, by, 13, 0);
    if (G.state == READY || G.quiet)                           /* the plunger */
        for (int x = 108; x < 115; x++) line(p, x, REST_Y + 5 + (G.state == READY ? G.pull / 180 : 0), x, FULL_H);
    ipod->screen(p);

    enum { X = 139 };
    ipod->format(s, "%d", G.score);
    ipod->text(s, X, 3, G.score > 999999 ? FONT_TINY : FONT_SMALL, CENTER, BLACK);
    ipod->format(s, "Ball %d", G.ball);
    ipod->text(s, X, 20, FONT_TINY, CENTER, BLACK);
    if (G.times > 1) {
        ipod->format(s, "x%d", G.times);
        ipod->text(s, X, 33, FONT_TINY, CENTER, BLACK);
    }
    if (G.say_until > G.now || G.state == OVER || (G.state == READY && !G.saved)) {
        ipod->text(G.say[0], X, 55, FONT_TINY, CENTER, BLACK);
        ipod->text(G.say[1], X, 66, FONT_TINY, CENTER, BLACK);
    }
    ipod->text(G.state == OVER && best ? "New best" : "Best", X, 101, FONT_TINY, CENTER, BLACK);
    ipod->format(s, "%d", settings.best);
    ipod->text(s, X, 112, FONT_TINY, CENTER, BLACK);
}
APP(.start = start, .draw = draw, .tick = tick, .button = button, .wheel = wheel, .stop = stop);
