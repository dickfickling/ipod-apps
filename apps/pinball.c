/* Pinball. One table that fits the screen, made for a slow one: whatever is shaded or patterned stays still, and
 * what moves is solid. The ball has a white edge to stand out from the picture behind it. Table: Plain has no picture.
 *
 * Previous and Next are the flippers, Select pulls the plunger, a flick of the wheel nudges the table.
 * Light all three lanes at the top for a higher multiplier. Knock down the three targets on the left to
 * light the hole on the right, which then pays the jackpot.
 *
 * The world runs in steps of 4 ms. Places are in 65536ths of a pixel, speeds in those per step. */
#include "chip.h"

enum { ONE = 65536, STEP = 4, MID2 = 107 };                    /* MID2: twice the middle of the playfield */
enum { TABLE_H = 128 };
#ifdef MINI
enum { X = 128 };                                              /* the middle of the scoreboard */
static int view, view_to;                                      /* the first row of the table that's on the screen, which is shorter */
#else
enum { X = 139 };
#endif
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
static struct { int pace, help, best, plain, sound; } settings;       /* sound: 0 all, 1 no music, 2 none */
static Seg segs[SEGS];
static int based;                                              /* once the still part of the picture is drawn */
static u8 base[TABLE_H * ROW_BYTES] __attribute__((aligned(4))), picture[TABLE_H * ROW_BYTES] __attribute__((aligned(4)));

/* ---- helpers ---- */
static int root(u32 n) {
    u32 r = 0, b = 1u << 30;
    while (b > n) b >>= 2;
    for (; b; b >>= 2)
        if (n >= r + b) n -= r + b, r = (r >> 1) + b;
        else r >>= 1;
    return r;
}
/* what each thing sounds like in the headphones, and on the beeper */
enum { FLIP, BUMP, BUMP2, BUMP3, SLING, TARGET_HIT, BANK, LANE, TIMES, HOLE_IN, JACKPOT, EJECT, LAUNCH, DRAIN, SAVED, NUDGE, TILT };
static const struct { u8 shape, note, volume, fade; short ms, slide, hz, beep; } NOISES[] = {
    [FLIP] = { NOISE, 88, 50, 130, 30, 0, 300, 10 },
    [BUMP] = { PULSE, 76, 95, 45, 160, -14, 700, 25 }, [BUMP2] = { PULSE, 79, 95, 45, 160, -14, 800, 25 },
    [BUMP3] = { PULSE, 83, 95, 45, 160, -14, 900, 25 },
    [SLING] = { SAW, 64, 95, 60, 120, 18, 500, 25 },
    [TARGET_HIT] = { SQUARE, 86, 80, 40, 150, 0, 900, 30 }, [BANK] = { SQUARE, 91, 90, 14, 500, 3, 1400, 80 },
    [LANE] = { THIN, 93, 85, 25, 250, 0, 1200, 30 }, [TIMES] = { SQUARE, 88, 90, 12, 600, 4, 1600, 80 },
    [HOLE_IN] = { TRIANGLE, 72, 127, 10, 500, -8, 800, 60 }, [JACKPOT] = { SQUARE, 84, 100, 6, 900, 5, 1500, 120 },
    [EJECT] = { SAW, 52, 100, 40, 200, 22, 400, 40 }, [LAUNCH] = { NOISE, 70, 80, 22, 400, 14, 250, 30 },
    [DRAIN] = { TRIANGLE, 60, 127, 6, 900, -7, 180, 150 }, [SAVED] = { THIN, 81, 90, 14, 500, 6, 660, 60 },
    [NUDGE] = { NOISE, 50, 70, 60, 90, 0, 150, 20 }, [TILT] = { SAW, 40, 110, 4, 1000, -3, 120, 250 },
};
static int in_headphones;
static void beep(int what) {
    static int voice;
    int now = ipod->millis(), ms = NOISES[what].beep;
    if (silent || settings.sound == 2) return;
    if (in_headphones) {
        voice = (voice + 1) & 3;                               /* voices 4 to 7; the tune has the others */
        chip_note(4 + voice, NOISES[what].shape, NOISES[what].note, NOISES[what].volume, NOISES[what].ms, NOISES[what].fade);
        chip_slide(4 + voice, NOISES[what].slide);
        return;
    }
    if (tone_ends - now > 40) return;                          /* they queue, and late ones are worse than none */
    tone_ends = (tone_ends > now ? tone_ends : now) + ms;
    ipod->tone(NOISES[what].hz, ms);
}

/* the tune: sixteen bars of sixteen beats, over the same four parts. The melody rests for the first eight. */
static const u8 LEAD[] = {
    0, 128,
    76, 4, 81, 2, 79, 2, 76, 4, 74, 2, 72, 2,    72, 2, 74, 2, 76, 4, 72, 4, 69, 4,
    67, 2, 72, 2, 76, 4, 79, 4, 76, 2, 74, 2,    74, 6, 71, 2, 74, 4, 0, 4,
    76, 4, 81, 2, 83, 2, 84, 4, 83, 2, 81, 2,    81, 2, 79, 2, 77, 4, 81, 4, 84, 4,
    83, 4, 79, 2, 74, 2, 79, 4, 83, 4,           80, 6, 83, 2, 76, 4, 0, 4,  255 };
static const u8 HATS[] = { 112, 2, 112, 2, 96, 2, 112, 1, 112, 1, 255 };
static u8 bass[8 * 16 + 1], runs[8 * 32 + 1];
static const ChipPart TUNE[] = { { bass, TRIANGLE, 127, 12 }, { runs, THIN, 42, 24 }, { LEAD, PULSE, 66, 5 }, { HATS, NOISE, 26, 110 } };
static void write_tune(void) {
    static const u8 CHORDS[8][3] = { { 45, 0, 3 }, { 41, 1, 4 }, { 48, 1, 4 }, { 43, 1, 4 }, { 45, 0, 3 }, { 41, 1, 4 }, { 43, 1, 4 }, { 40, 1, 4 } };
    static const u8 STEPS[] = { 0, 0, 12, 0, 0, 12, 7, 12 }, RUN[] = { 0, 1, 2, 3, 2, 1, 2, 3 };
    u8 *b = bass, *r = runs;
    for (int i = 0; i < 8; i++) {
        for (int n = 0; n < 8; n++) *b++ = CHORDS[i][0] + STEPS[n] - (CHORDS[i][0] > 45 ? 12 : 0), *b++ = 2;
        for (int n = 0; n < 16; n++) {
            int k = RUN[n & 7];
            *r++ = CHORDS[i][0] + 24 + (k == 1 ? CHORDS[i][2] : k == 2 ? 7 : k == 3 ? 12 : 0), *r++ = 1;
        }
    }
    *b = *r = 255;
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
        beep(SAVED);
        return;
    }
    G.state = WAIT;
    G.timer = G.now + MS(1200);
    beep(DRAIN);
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
        beep(LANE);
        G.lanes |= 1 << (lane - 1);
        if (G.lanes == 7) {
            G.lanes = 0;
            add(500);
            if (G.times < 5) G.times++;
            char s[10];
            ipod->format(s, "x%d", G.times);
            say("Scores", s);
            beep(TIMES);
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
                beep(JACKPOT);
                if (++G.jackpots == 3) G.ball--, say("Extra", "ball");
            } else {
                add(250);
                beep(HOLE_IN);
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
        beep(EJECT);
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
                beep(SLING);
            }
        if (target >= 0 && !G.quiet) {
            G.targets |= 1 << target;
            add(100);
            beep(TARGET_HIT);
            if (G.targets == 7) {
                G.targets_back = G.now + MS(1500);
                add(500);
                G.lit = 1;
                say("Hole", "is lit");
                beep(BANK);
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
            beep(BUMP + i);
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
    if (!ipod->load("settings", &settings, sizeof settings))
        ipod->load("settings", &settings, sizeof settings - 4);    /* from before there was sound */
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
    write_tune();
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
    beep(NUDGE);
    if (G.tilt > MS(3600)) {
        G.tilted = 1;
        say("Tilt", "");
        beep(TILT);
    }
}
static void tick(void) {
    int now = ipod->millis(), passed = now - last, held = ipod->held(), was = keys, pace = PACE[settings.pace];
    last = now;
    keys = (held >> PREVIOUS & 1) | (held >> NEXT & 1) << 1 | (held >> SELECT & 1) << 2;
    if (wait_release && !(keys & 4)) wait_release = 0;
    if (wait_release) keys &= 3;
    in_headphones = settings.sound < 2 && ipod->sound(chip_fill);
    if (settings.sound == 2) ipod->sound(0);
    int play = !in_list && !settings.sound && G.state != OVER;
    if (play != !!chip_tune) chip_play(play ? TUNE : 0, 4, 118);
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
        if (!G.tilted) beep(FLIP);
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
            beep(LAUNCH);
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
        if (what == 4) settings.plain = !settings.plain, based = 0;
        if (what == 5) settings.sound = (settings.sound + 1) % 3;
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
        int rows = 5 + going;
        if (flicked >= 6 || flicked <= -6) {
            int was = row;
            row += flicked > 0 ? 1 : -1;
            flicked = 0;
            if (row < 0) row = 0;
            if (row >= rows) row = rows - 1;
            if (row != was) ipod->click();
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

/* ---- pictures: 0 is white and 3 black, as in the buffer ---- */
static void dot(u8 *p, int x, int y, int shade) {
    if ((u32)x >= SCREEN_W || (u32)y >= TABLE_H) return;
    u8 *b = &p[y * ROW_BYTES + (x >> 2)];
    int at = 6 - (x & 3) * 2;
    *b = (*b & ~(3 << at)) | shade << at;
}
static int shade_at(const u8 *p, int x, int y) { return p[y * ROW_BYTES + (x >> 2)] >> (6 - (x & 3) * 2) & 3; }
static void mix(u8 *p, int x, int y, int level) {              /* 0 to 48, dithered */
    static const u8 ORDER[] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    int shade = (level + ORDER[(y & 3) * 4 + (x & 3)]) >> 4;
    dot(p, x, y, shade > 3 ? 3 : shade);
}
static void line(u8 *p, int x, int y, int x2, int y2, int shade) {
    int dx = x2 - x, dy = y2 - y, n = dx < 0 ? -dx : dx, m = dy < 0 ? -dy : dy;
    if (m > n) n = m;
    for (int i = 0; i <= n; i++)
        dot(p, x + (n ? (dx * i * 2 + (dx < 0 ? -n : n)) / (2 * n) : 0), y + (n ? (dy * i * 2 + (dy < 0 ? -n : n)) / (2 * n) : 0), shade);
}
static void box(u8 *p, int x, int y, int w, int h, int shade) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(p, x + i, y + j, shade);
}
static void disc(u8 *p, int x, int y, int r2, int shade) {     /* r2: the radius squared, for round edges */
    int r = 0;
    while ((r + 1) * (r + 1) <= r2) r++;
    for (int j = -r; j <= r; j++)
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r2) dot(p, x + i, y + j, shade);
}
static void kicker(u8 *p, int side, int solid) {
    for (int y = 78; y < 96; y++) {
        int b = 25 + (y - 77) * 12 / 19, a = y > 90 ? 25 + (y - 90) * 2 : 26;
        for (int x = a; x < b; x++) {
            int at = side ? MID2 - x : x;
            if (solid) dot(p, at, y, 3);
            else mix(p, at, y, 26);
        }
    }
}
static void bumper(u8 *p, int i, int hit) {
    int x = BUMPERS[i][0], y = BUMPERS[i][1];
    if (settings.plain) {
        disc(p, x, y, 52, 3);
        if (!hit) disc(p, x, y, 29, 0), disc(p, x, y, 5, 3);
        return;
    }
    disc(p, x, y, 52, 3);
    disc(p, x, y, 38, hit ? 3 : 0);
    disc(p, x, y, 21, hit ? 0 : 2);
    disc(p, x - 1, y - 1, 8, hit ? 0 : 1);
    if (!hit) disc(p, x - 2, y - 2, 1, 0);
}
static void draw_picture(u8 *p) {
    /* rays from between the flippers, fading towards them so that the ball is clear where it counts */
    static const signed char RAY[][2] = { { 100, 7 }, { 96, 27 }, { 88, 47 }, { 76, 65 }, { 60, 80 }, { 41, 91 }, { 21, 98 },
        { 0, 100 }, { -21, 98 }, { -41, 91 }, { -60, 80 }, { -76, 65 }, { -88, 47 }, { -96, 27 }, { -100, 7 } };
    for (int y = 0; y < TABLE_H; y++) {
        int strength = (112 - y) / 5, wall = 0;
        if (strength > 18) strength = 18;
        for (int x = 0; x < 118; x++) {
            int rays = 0, dx = x - 53, dy = 124 - y;
            for (int i = 0; i < (int)sizeof RAY / 2; i++) rays += dx * RAY[i][1] < dy * RAY[i][0];
            if (strength > 0 && x < 105 && !shade_at(p, x, y)) mix(p, x, y, rays & 1 ? strength : strength / 5);
        }
        /* outside the table, up to its wall, from both sides */
        for (int x = 0; x < 118 && !wall; x++) wall = y > 2 && shade_at(p, x, y) == 3, dot(p, x, y, 3);
        wall = 0;
        for (int x = 118; x >= 0 && !wall; x--) wall = y > 2 && shade_at(p, x, y) == 3, dot(p, x, y, 3);
        if (y > 30)                                            /* the launching lane */
            for (int x = 106; x < 117; x++) mix(p, x, y, 6);
        for (int x = 13; x < 31; x++)                          /* under the rails that lead to the flippers */
            if (y > 99 + (x - 12) * 11 / 17) mix(p, x, y, 34), mix(p, MID2 - x, y, 34);
    }
    for (int i = 0; i < 3; i++)                                /* shadows */
        for (int y = -9; y < 10; y++)
            for (int x = -9; x < 10; x++)
                if (x * x + y * y < 60) mix(p, BUMPERS[i][0] + x + 3, BUMPERS[i][1] + y + 3, 24);
    for (int k = 0; k < 2; k++) {
        static const u8 POSTS[][2] = { { 25, 77 }, { 25, 90 }, { 37, 96 }, { 12, 87 } };
        kicker(p, k, 0);
        for (int i = 0; i < 4; i++) disc(p, k ? MID2 - POSTS[i][0] : POSTS[i][0], POSTS[i][1], 2, 3);
        for (int i = 0; i < 6; i++) {                          /* ledges */
            int x = k ? 104 - i : 3 + i, y = k ? 73 + i : 75 + i;
            for (int d = 0; k ? x + d < 105 : x - d > 2; d++) dot(p, k ? x + d : x - d, y + 1, 3);
        }
    }
    for (int i = 0; i < 4; i++) {                              /* lane posts */
        int x = i < 2 ? 34 + 13 * i : 60 + 13 * (i - 2);
        box(p, x - 1, 13, 3, 6, 3), dot(p, x, 12, 3), dot(p, x, 19, 3);
        dot(p, x, 14, 0);
    }
    box(p, 118, 0, SCREEN_W - 118, TABLE_H, 3);                 /* the scoreboard */
    line(p, 119, 0, 119, TABLE_H - 1, 1);
#ifndef MINI
    for (int y = 98; y < 100; y++) for (int x = 122; x < 158; x += 2) dot(p, x + (y & 1), y, 1);
#endif
}
/* a lamp in the table, an arrow pointing left or right */
static void arrow(u8 *p, int x, int y, int way, int on) {
    for (int i = 0; i < 7; i++)
        for (int j = -i / 2; j <= i / 2; j++) dot(p, x + way * i, y + j, on || i == 6 || j == -i / 2 || j == i / 2 ? 3 : 0);
}
static void draw_list(void) {
    static const char *const names[] = { "Continue", "New Game", "Ball Speed", "Flipper Help", "Table", "Sound" };
    char s[24];
#ifdef MINI                                                    /* one row fewer than there can be */
    int from = row > 4 ? row - 4 : 0;
#else
    enum { from = 0 };
#endif
    for (int i = from; i < 5 + going; i++) {
        int what = i + !going, y = (i - from) * 18, ink = i == row ? WHITE : BLACK;
        if (i == row) ipod->fill(0, y, SCREEN_W, 18, BLACK);
        ipod->text(names[what], 6, y + 1, FONT_MENU, LEFT, ink);
        if (what == 2) ipod->format(s, "%d%%", PACE[settings.pace]);
        else if (what == 3) ipod->format(s, settings.help ? "%d ms" : "Off", HELP[settings.help]);
        else if (what == 4) ipod->format(s, settings.plain ? "Plain" : "Shaded");
        else if (what == 5) ipod->format(s, settings.sound == 0 ? "All" : settings.sound == 1 ? "No Music" : "Off");
        else if (what == 1 && settings.best) ipod->format(s, "%d", settings.best);
        else continue;
        ipod->text(s, SCREEN_W - 6, y + 1, FONT_MENU, RIGHT, ink);
    }
}
static void draw(void) {
#ifndef MINI
    static const signed char AROUND[][2] = { { 0, -10 }, { 7, -7 }, { 10, 0 }, { 7, 7 }, { 0, 10 }, { -7, 7 }, { -10, 0 }, { -7, -7 } };
#endif
    u8 *p = picture;
    char s[16];
    int plain = settings.plain, ink = plain ? BLACK : WHITE, pull = G.state == READY ? G.pull / 180 : 0;
    if (in_list) {
        draw_list();
        return;
    }
    if (!based) {
        for (int i = 0; i < (int)sizeof base; i++) base[i] = 0;
        for (int i = 0; i < WALLS; i++) {
            const Seg *g = &segs[i];
            int x = g->ax / ONE, y = g->ay / ONE;
            line(base, x, y, x + ((MUL(g->ux, g->len) + 128) >> 8), y + ((MUL(g->uy, g->len) + 128) >> 8), 3);
        }
        if (!plain) {
            draw_picture(base);
#ifndef MINI
            disc(base, X, 82, 190, 1);                         /* a click wheel, with lamps on it */
            disc(base, X, 82, 26, 3);
            disc(base, X, 82, 17, 0);
#endif
        }
        for (int i = 0; i < 3; i++) bumper(base, i, 0);
        based = 1;
    }
    for (int i = 0; i < (int)sizeof base / 4; i++) ((u32 *)p)[i] = ((u32 *)base)[i];
    for (int i = 0; i < 3; i++) {
        if (G.flash[i] > G.now) bumper(p, i, 1);
        disc(p, LANES[i], LANE_Y, 5, 3);
        if (!(G.lanes >> i & 1)) disc(p, LANES[i], LANE_Y, 2, 0);
        if (!(G.targets >> i & 1)) box(p, TARGET_X - 2, TARGET_Y + i * 8, 3, 7, 3);
        else if (!plain) box(p, TARGET_X - 2, TARGET_Y + i * 8, 2, 7, 1);
    }
    for (int k = 0; k < 2; k++)                                /* a kicker fills in when it kicks */
        if (G.flash[3 + k] > G.now) kicker(p, k, 1);
    if (!G.quiet && G.state != READY) line(p, 105, 30, 114, 17, 3);
    int blink = G.now / MS(300) & 1;
    disc(p, HOLE_X, HOLE_Y, 20, 3);
    if (!(G.lit && blink)) disc(p, HOLE_X, HOLE_Y, 11, plain ? 0 : 2);
    if (!plain) {
        arrow(p, 91, HOLE_Y, -1, G.lit && !blink);
        arrow(p, 10, TARGET_Y + 11, 1, !G.lit && !G.targets_back);
        for (int i = 0; i < 4; i++) {                          /* the multiplier, in lamps above the flippers */
            int x = 38 + i * 10 + (i > 1), y = i == 0 || i == 3 ? 84 : 81;
            disc(p, x, y, 10, 3);
            if (G.times < i + 2) disc(p, x, y, 5, 0);
        }
    }
    for (int i = 0; i < 2; i++) {
        int ux, uy, x = i ? MID2 - PIVOT_X : PIVOT_X;
        aim(i, &ux, &uy);
        for (int t = 0; t <= FLIPPER; t++)
            disc(p, x + ((ux * t + 8192) >> 14), PIVOT_Y + ((uy * t + 8192) >> 14), t < 12 ? 5 : 2, 3);
        dot(p, x, PIVOT_Y, 0);
    }
    if (G.state == READY || G.quiet) {                         /* the plunger, and its spring */
        box(p, 108, REST_Y + 5 + pull, 7, 2, 3);
        for (int y = REST_Y + 7 + pull; y < TABLE_H; y++) box(p, 109, y, 5, 1, y & 1 ? 3 : 0);
    }
    int bx = (G.x + ONE / 2) >> 16, by = ((G.y + ONE / 2) >> 16) + pull;
    if (G.state != WAIT && G.state != OVER) {
        if (!plain)
            for (int j = -4; j <= 4; j++)                      /* its edge, but not over the walls */
                for (int i = -4; i <= 4; i++)
                    if (i * i + j * j <= 21 && (u32)(by + j) < TABLE_H && bx + i < 118 && bx + i >= 0 && shade_at(p, bx + i, by + j) < 3) dot(p, bx + i, by + j, 0);
        disc(p, bx, by, 13, 3);
        if (!plain) dot(p, bx - 1, by - 2, 0), dot(p, bx - 2, by - 1, 0), dot(p, bx - 1, by - 1, 0);
    }
    int saying = G.say_until > G.now || G.state == OVER || (G.state == READY && !G.saved);
#ifdef MINI
    /* Up when the ball is high on the table, down when it's near the flippers, and in between as it was */
    if (G.state == READY || G.state == WAIT || G.state == OVER || by > 78) view_to = TABLE_H - FULL_H;
    else if (by < 44) view_to = 0;
    view += view_to > view ? 2 : view_to < view ? -2 : 0;
    for (int i = 0; i < BALLS; i++) {                          /* balls: played, this one, to come */
        disc(p, X, view + 86 + i * 9, 10, plain ? 3 : 1);
        disc(p, X, view + 86 + i * 9, 5, i + 1 < G.ball || G.state == OVER ? plain ? 0 : 3 : plain ? 3 : 0);
    }
    if (saying) box(p, 0, by - view < FULL_H / 2 ? view + FULL_H - 12 : view, 118, 12, 3);
    ipod->screen(p + view * ROW_BYTES);
    ipod->format(s, "%d", G.score);                            /* the score goes down the side, with a gap at the thousands */
    int digits = 0, y = 2;
    while (s[digits]) digits++;
    for (int i = 0; i < digits; i++) {
        char one[2] = { s[i], 0 };
        ipod->text(one, X + 1, y, FONT_TINY, CENTER, ink);
        y += (digits - i) % 3 == 1 ? 12 : 9;
    }
    if (G.times > 1 && digits < 7) ipod->format(s, "x%d", G.times), ipod->text(s, X + 1, 67, FONT_TINY, CENTER, ink);
    if (saying) {
        char all[48];
        ipod->format(all, "%s %s", G.say[0], G.say[1]);
        ipod->text(all, 59, by - view < FULL_H / 2 ? FULL_H - 11 : 1, FONT_TINY, CENTER, WHITE);
    }
#else
    if (!plain) {
        int chase = saying || G.lit ? G.now / MS(120) & 7 : 8;
        for (int i = 0; i < BALLS; i++) {                      /* balls: played, this one, to come */
            disc(p, X - 10 + i * 10, 26, 10, 1);
            disc(p, X - 10 + i * 10, 26, 5, i + 1 < G.ball || G.state == OVER ? 3 : 0);
        }
        for (int i = 0; i < 8; i++)
            disc(p, X + AROUND[i][0], 82 + AROUND[i][1], 2, chase == i || (chase < 8 && (chase ^ 4) == i) ? 3 : i & 1 ? 1 : 2);
    }
    ipod->screen(p);

    ipod->format(s, "%d", G.score);
    ipod->text(s, X, 3, G.score > 999999 ? FONT_TINY : FONT_SMALL, CENTER, ink);
    if (plain) {
        ipod->format(s, "Ball %d", G.ball);
        ipod->text(s, X, 20, FONT_TINY, CENTER, ink);
    }
    if (saying) {
        ipod->text(G.say[0], X, 41, FONT_TINY, CENTER, ink);
        ipod->text(G.say[1], X, 52, FONT_TINY, CENTER, ink);
    } else if (G.times > 1) {
        ipod->format(s, "x%d", G.times);
        ipod->text(s, X, 44, FONT_MENU, CENTER, ink);
    }
    ipod->text(G.state == OVER && best ? "New best" : "Best", X, 102, FONT_TINY, CENTER, ink);
    ipod->format(s, "%d", settings.best);
    ipod->text(s, X, 113, FONT_TINY, CENTER, ink);
#endif
}
APP(.start = start, .draw = draw, .tick = tick, .button = button, .wheel = wheel, .stop = stop);
