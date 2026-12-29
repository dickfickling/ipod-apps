/* Hard Drive. An open road, five stages, a clock. Next is the gas, Play the brake, and the wheel steers: the car
 * moves over by as much as the wheel turns, and bends push it outwards. Or steer with Previous and Menu.
 * Select pauses. Look: Simple is for the iPod's slow screen, where whatever is patterned and moves turns to a smear:
 * flat shades, steady lines and less at the roadside. Each stage ends in a fork, and the side you take decides where you go next.
 *
 * The road is a row of slices, each with a bend and a height. Places are in units of about a millimetre and a half:
 * a slice is SLICE long and the road goes from -HALF to HALF. The world runs in steps of 10 ms. */
#include "chip.h"
#include "drive_art.h"

#ifdef MINI
enum { LENS = 87, SKY = 43 };                                  /* pixels across for a slope of 45 degrees; where the horizon is */
#else
enum { LENS = 100, SKY = 50 };
#endif
enum { SLICE = 400, SEEN = 70, HALF = 1500, EYE = 1000, AHEAD = 1428 };   /* AHEAD: from the eye to the car */
enum { LENGTH = 1200, EASY = 70, GATE = LENGTH - 104, SPLIT = LENGTH - 84, APART = LENGTH - 12, SPREAD = 2350 };
enum { STEP = 10, TOP = 12000, STAGES = 5, CARS = 6 };
/* ---- things to adjust ---- */
enum { GRIP = 4600, PER_STEP = 94, PUSH = 330 };               /* sideways a second; for a step of the wheel; of a bend at top speed */
static const u8 SECONDS[STAGES] = { 66, 52, 50, 49, 48 };      /* at the start, then at each gate */
enum { COAST, DESERT, FOREST, CITY, ALPS };
static const u8 PLACES[STAGES][STAGES] = {                     /* left at a fork keeps the column, right moves one on */
    { COAST }, { FOREST, DESERT }, { ALPS, CITY, COAST }, { CITY, FOREST, DESERT, CITY }, { COAST, ALPS, CITY, DESERT, FOREST } };
static const char *const NAMES[] = { "Coast", "Desert", "Forest", "City", "Alps" };
typedef struct { u8 ground[2], road, edge[2], mark, night; } Look;                 /* darkness: 0 to 48 */
static const Look SIMPLE = { { 16, 16 }, 0, { 48, 48 }, 48, 0 }, LOOKS[] = {
    [COAST] = { { 0, 7 }, 16, { 48, 0 }, 0, 0 }, [DESERT] = { { 4, 11 }, 30, { 48, 0 }, 0, 0 },
    [FOREST] = { { 20, 27 }, 12, { 48, 0 }, 40, 0 }, [CITY] = { { 48, 42 }, 32, { 0, 48 }, 0, 1 },
    [ALPS] = { { 0, 4 }, 32, { 48, 0 }, 0, 0 } };
static const u8 PLANTS[][4] = {                                /* what stands beside the road */
    [COAST] = { PALM, PALM, BUSH, BOARD }, [DESERT] = { CACTUS, ROCK, CACTUS, BOARD }, [FOREST] = { PINE, PINE, BUSH, PINE },
    [CITY] = { TOWER, LAMP, LAMP, BOARD }, [ALPS] = { SNOWPINE, ROCK, SNOWPINE, SNOWPINE } };
static const short SOLID[PICTURES] = {                         /* half of what you can run into; 0: nothing */
    [PALM] = 130, [CACTUS] = 160, [PINE] = 150, [SNOWPINE] = 150, [ROCK] = 400, [TOWER] = 1250, [LAMP] = 90, [BEND] = 260, [BOARD] = 850, [FORK] = 650 };

typedef struct { short y; signed char bend; u8 thing[2], far[2]; } Slice;      /* thing: 1 + a picture, left and right; far: from the edge, in 16s */
static Slice road[LENGTH];
typedef struct { int z, x, v, kind, passed; } Car;             /* x is from the middle of its own side when the road is split */
enum { READY, DRIVE, CRASH, LATE, GOAL, OVER };                /* LATE: out of time but still rolling */
static struct {
    int state, timer, seed, stage, column, z, x, v, over, slide;     /* z: the eye, in 16ths; over: still to move sideways */
    int left, score, turn, gated, other, other_time, wipe, was, view, side, shake, told, cars_at, bonus;
    Car cars[CARS];
} G;
static struct { int buttons, always, sound, best, simple; } settings;       /* sound: 0 all, 1 no music, 2 none */
static int in_list, row, going, last, left_over, turned, keys, in_headphones, tone_ends, wait_release, news;
static u8 skies[2][50 * 64], picture[FULL_H * ROW_BYTES] __attribute__((aligned(4))), dither[49][4];
static char message[2][20];
static int message_until, clock;

/* ---- helpers ---- */
static int clamp(int n, int low, int high) { return n < low ? low : n > high ? high : n; }
static int size(int n) { return n < 0 ? -n : n; }
static u32 dice;
static int roll(int n) { dice = dice * 1103515245 + 12345; return (dice >> 16 & 0x7fff) * n >> 15; }
static int ease(int t) { return (int)((long long)t * t * (3 * 1024 - 2 * t) >> 20); }     /* 0 to 1024, softly */
static void say(const char *a, const char *b, int ms) {
    ipod->format(message[0], "%s", a), ipod->format(message[1], "%s", b);
    message_until = clock + ms;
}
enum { TICK, LIGHTS, GO, HIT, SCRAPE, BANG, PASS, GATE_IN, WHISTLE, CHEER };
static const struct { u8 shape, note, volume, fade; short ms, slide, hz, beep; } NOISES[] = {
    [TICK] = { SQUARE, 81, 60, 40, 80, 0, 1200, 20 }, [LIGHTS] = { SQUARE, 69, 90, 8, 300, 0, 440, 200 }, [GO] = { SQUARE, 81, 100, 6, 700, 0, 880, 400 },
    [HIT] = { NOISE, 60, 110, 25, 250, -10, 200, 60 }, [SCRAPE] = { NOISE, 52, 60, 60, 80, 0, 150, 15 }, [BANG] = { NOISE, 66, 127, 5, 1100, -4, 120, 300 },
    [PASS] = { NOISE, 96, 45, 14, 350, -9, 0, 0 }, [GATE_IN] = { THIN, 88, 100, 6, 800, 2, 1300, 150 }, [WHISTLE] = { TRIANGLE, 74, 120, 4, 1200, -3, 250, 400 },
    [CHEER] = { PULSE, 76, 100, 5, 1000, 2, 1500, 400 } };
static void beep(int what) {
    static int voice;
    int now = ipod->millis(), ms = NOISES[what].beep;
    if (settings.sound == 2) return;
    if (in_headphones) {
        voice ^= 1;                                            /* voices 6 and 7; the tune has 0 to 3, the engine 4 and the tyres 5 */
        chip_note(6 + voice, NOISES[what].shape, NOISES[what].note, NOISES[what].volume, NOISES[what].ms, NOISES[what].fade);
        chip_slide(6 + voice, NOISES[what].slide);
    } else if (ms && tone_ends - now <= 40) {
        tone_ends = (tone_ends > now ? tone_ends : now) + ms;
        ipod->tone(NOISES[what].hz, ms);
    }
}

/* the tune: thirty-two bars of sixteen beats */
static const u8 LEAD[] = {
    76, 3, 73, 3, 69, 2, 73, 4, 76, 4,   78, 3, 75, 3, 71, 2, 75, 4, 78, 4,   80, 3, 78, 3, 75, 2, 71, 6, 0, 2,   76, 2, 78, 2, 80, 4, 76, 4, 73, 4,
    73, 3, 76, 3, 81, 2, 80, 4, 76, 4,   78, 3, 75, 3, 78, 2, 83, 4, 80, 4,   80, 6, 78, 2, 76, 8,                0, 4, 71, 2, 76, 2, 78, 2, 80, 2, 83, 4,
    81, 6, 80, 2, 78, 4, 73, 4,   80, 6, 78, 2, 75, 4, 71, 4,   76, 4, 78, 2, 80, 2, 81, 4, 80, 4,   78, 8, 75, 4, 78, 4,
    81, 3, 83, 3, 81, 2, 78, 8,   80, 3, 81, 3, 80, 2, 75, 8,   73, 2, 76, 2, 81, 2, 76, 2, 73, 2, 76, 2, 81, 4,   83, 8, 0, 8,
    0, 128,
    85, 6, 83, 2, 81, 4, 78, 4,   83, 6, 80, 2, 75, 8,   81, 3, 80, 3, 76, 2, 73, 4, 76, 4,   78, 6, 80, 2, 83, 8,
    85, 3, 86, 3, 85, 2, 81, 8,   83, 3, 85, 3, 83, 2, 80, 8,   81, 2, 83, 2, 85, 4, 88, 8,   87, 8, 83, 4, 0, 4,   255 };
static const u8 DRUMS[] = { 112, 2, 112, 2, 84, 2, 112, 1, 112, 1, 112, 2, 112, 1, 80, 1, 84, 2, 112, 2, 255 };
static u8 bass[16 * 16 + 1], runs[16 * 32 + 1];
static const ChipPart TUNE[] = { { bass, TRIANGLE, 127, 10 }, { runs, THIN, 38, 26 }, { LEAD, PULSE, 62, 5 }, { DRUMS, NOISE, 28, 100 } };
static void write_tune(void) {
    static const u8 CHORDS[16][2] = { { 45, 4 }, { 47, 4 }, { 44, 3 }, { 49, 3 }, { 45, 4 }, { 47, 4 }, { 40, 4 }, { 40, 4 },
                                      { 42, 3 }, { 44, 3 }, { 45, 4 }, { 47, 4 }, { 42, 3 }, { 44, 3 }, { 45, 4 }, { 47, 4 } };
    static const u8 STEPS[] = { 0, 0, 12, 0, 0, 12, 0, 12 }, RUN[] = { 0, 2, 3, 1, 2, 3, 1, 2 };
    u8 *b = bass, *r = runs;
    for (int i = 0; i < 16; i++) {
        for (int n = 0; n < 8; n++) *b++ = CHORDS[i][0] - 12 + STEPS[n], *b++ = 2;
        for (int n = 0; n < 16; n++) {
            int k = RUN[n & 7];
            *r++ = CHORDS[i][0] + 24 + (k == 1 ? CHORDS[i][1] : k == 2 ? 7 : k == 3 ? 12 : 0), *r++ = 1;
        }
    }
    *b = *r = 255;
}

/* ---- pictures: 0 is white and 3 black, as in the buffer ---- */
static void dot(u8 *p, int wide, int x, int y, int shade) {    /* wide: bytes in a row */
    u8 *b = &p[y * wide + (x >> 2)];
    int at = 6 - (x & 3) * 2;
    *b = (*b & ~(3 << at)) | shade << at;
}
static void make_dither(void) {
    static const u8 ORDER[] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (int level = 0; level < 49; level++)
        for (int y = 0; y < 4; y++) {
            int b = 0;
            for (int x = 0; x < 4; x++) { int s = (level + ORDER[y * 4 + x]) >> 4; b = b << 2 | (s > 3 ? 3 : s); }
            dither[level][y] = b;
        }
}
static void span(int y, int a, int b, int level) {             /* from a up to b */
    static const u8 FIRST[] = { 255, 63, 15, 3 };
    if (a < 0) a = 0;
    if (b > SCREEN_W) b = SCREEN_W;
    if (a >= b) return;
    u8 *p = &picture[y * ROW_BYTES + (a >> 2)], *e = &picture[y * ROW_BYTES + (b >> 2)], v = dither[level][y & 3];
    int m = FIRST[a & 3], n = 255 & ~(b & 3 ? FIRST[b & 3] : 255);
    if (p == e) { m &= n; *p = (*p & ~m) | (v & m); return; }
    *p = (*p & ~m) | (v & m);
    while (++p < e) *p = v;
    if (n) *e = (*e & ~n) | (v & n);
}
static void stamp(int what, int x, int bottom, int wide, int cut, int flip) {      /* x: its middle; rows from `cut` down are hidden */
    int w = ART[what].w, h = ART[what].h, half = w >> 1;
    if (wide < 2) return;
    int step = (w << 16) / wide, tall = (h << 16) / step, left = x - (wide >> 1), a = left < 0 ? -left : 0, b = left + wide > SCREEN_W ? SCREEN_W - left : wide;
    int y = bottom - tall, v = step >> 1, end = bottom < cut ? bottom : cut;
    if (a >= b) return;
    if (y < 0) v -= y * step, y = 0;
    if (end > FULL_H) end = FULL_H;
    for (; y < end; y++, v += step) {
        const u8 *from = ART[what].bits + (v >> 16 < h ? v >> 16 : h - 1) * half;
        u8 *to = &picture[y * ROW_BYTES];
        int u = (step >> 1) + a * step, by = step;
        if (flip) u = (w << 16) - 1 - u, by = -step;
        for (int i = left + a, e = left + b; i < e; i++, u += by) {
            int k = u >> 16, s = from[k >> 1] >> ((k & 1) << 2) & 7;
            if (s > 3) continue;
            int at = 6 - ((i & 3) << 1);
            u8 *t = &to[i >> 2];
            *t = (*t & ~(3 << at)) | s << at;
        }
    }
}
/* the sky and what's far away: 256 wide, and it goes round */
static void far_dot(u8 *p, int x, int y, int level) { if (y >= 0 && y < SKY) dot(p, 64, x & 255, y, dither[level][y & 3] >> (6 - (x & 3) * 2) & 3); }
static void disc(u8 *p, int x, int y, int r, int level) {
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) far_dot(p, x + i, y + j, level);
}
static void block(u8 *p, int x, int y, int w, int h, int level) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) far_dot(p, x + i, y + j, level); }
static void peak(u8 *p, int x, int h, int lit, int dark, int snow) {
    for (int j = 0; j < h; j++) {
        int half = j * 5 / 4 + (j * 7 % 5) / 2, crack = (j * j * 3 % 7) - 3;
        for (int i = -half; i <= half; i++)
            far_dot(p, x + i, SKY - h + j, i == -half || i == half ? 48 : i < crack ? j < snow + (i * 5 & 3) ? 0 : lit : j < snow - (i * 3 & 3) ? 16 : dark);
    }
}
static void paint(u8 *p, int place) {
    u32 kept = dice;
    if (settings.simple) {                                     /* just an outline, filled in */
        for (int i = 0; i < SKY * 64; i++) p[i] = 0;
        for (int x = 0; x < 256; x++) {
            int a = size((x & 63) - 32), b = size((x * 3 & 255) - 128), h = place == COAST ? 3 + (x > 120 && x < 230 ? 7 - size(x - 175) / 8 : 0)
                : place == DESERT ? (x % 85 > 30 ? 3 : x % 85 < 26 ? 13 : 8) : place == FOREST ? 6 + b / 16 : place == CITY ? 7 + ((x >> 4) * 7 % 5) * 4 : 22 - a / 2 - b / 18;
            block(p, x, SKY - h, 1, h, 32);
        }
        return;
    }
    dice = place * 977 + 5;
    for (int y = 0; y < SKY; y++)
        for (int x = 0; x < 256; x++)
            far_dot(p, x, y, place == CITY ? 48 : y < 16 ? 0 : place == DESERT ? (y - 16) / 3 : place == FOREST ? (y - 16) / 4 : (32 - size(y - 32)) / 5);
    switch (place) {
    case COAST:
        disc(p, 70, 28, 10, 48), disc(p, 70, 28, 9, 0);
        for (int i = 0; i < 4; i++) { int x = i * 67 + 20, y = 20 + roll(8); for (int k = 0; k < 4; k++) disc(p, x + k * 6, y - (k & 1) * 2, 3 + (k & 1), 0); block(p, x - 4, y + 2, 28, 1, 16); }
        for (int y = 41; y < SKY; y++) for (int x = 0; x < 256; x++) far_dot(p, x, y, y == 41 ? 40 : (x * 5 + y * 37) % 23 < 5 && size(x - 70) < 60 ? 0 : 26);     /* the sea */
        for (int i = 0; i < 2; i++) for (int j = 0; j < 7; j++) block(p, 150 + i * 60 - j * 3, 35 + j, 12 + j * 6, 1, 38);
        for (int i = 0; i < 6; i++) block(p, 28 - i / 2, 33 + i, 1 + i / 2, 1, 48); block(p, 24, 40, 9, 2, 48);     /* a sail */
        break;
    case DESERT:
        disc(p, 190, 24, 7, 48), disc(p, 190, 24, 6, 0);
        for (int i = 0; i < 6; i++) {
            int x = i * 43 + roll(16), w = 12 + roll(22), h = 9 + roll(14);
            for (int j = 0; j < h; j++) { int a = j > h / 2 ? (j - h / 2) : 0; block(p, x - a, SKY - h + j, w + 2 * a, 1, j == 0 ? 48 : j % 5 == 3 ? 34 : 22); block(p, x + w * 2 / 3 + a / 2, SKY - h + j, w / 3 + a / 2 + 1, 1, 38); }
        }
        break;
    case FOREST:
        for (int x = 0; x < 256; x++) { int h = 15 + size((x * 3 & 127) - 64) / 9 + size((x * 7 & 255) - 128) / 22; block(p, x, SKY - h, 1, h, 18); far_dot(p, x, SKY - h, 40); }
        for (int x = 0; x < 256; x += 5) { int h = 8 + roll(6); for (int j = 0; j < h; j++) block(p, x - j / 3, SKY - h + j, 1 + j / 3 * 2, 1, 44); }
        break;
    case CITY:
        for (int i = 0; i < 60; i++) far_dot(p, roll(256), 14 + roll(24), roll(3) * 16);
        disc(p, 60, 24, 7, 0), disc(p, 63, 22, 6, 48);
        for (int i = 0, x = 0; x < 250; i++) {
            int w = 7 + roll(10), h = 10 + roll(20);
            if (x + w > 256) w = 256 - x;
            block(p, x, SKY - h, w, h, i & 1 ? 32 : 24);
            for (int b = 2; b < h - 1; b += 3) for (int a = 1; a < w - 1; a += 2) if (roll(5) < 2) far_dot(p, x + a, SKY - h + b, 0);
            if (roll(3) == 0) block(p, x + w / 2, SKY - h - 4, 1, 4, 24);
            x += w + (roll(3) == 0);
        }
        break;
    default:
        for (int i = 0; i < 7; i++) peak(p, i * 37 + roll(12), 18 + roll(8), 10, 34, 9);
        for (int i = 0; i < 9; i++) peak(p, i * 29 + roll(12), 7 + roll(6), 6, 26, 5);
    }
    dice = kept;
}

/* ---- the road ---- */
static int place(void) { return PLACES[G.stage][G.column]; }
static int split_at(int i) {                                   /* how far each side has moved from the middle */
    if (G.stage == STAGES - 1 || i <= SPLIT) return 0;
    return i >= APART ? SPREAD : SPREAD * ease((i - SPLIT) * 1024 / (APART - SPLIT)) >> 10;
}
static int split_near(int z) {
    int i = z / SLICE, a = z < 0 ? 0 : split_at(i);
    return z < 0 ? 0 : a + (split_at(i + 1) - a) * (z - i * SLICE) / SLICE;
}
static int height_at(int i) { return i < 0 ? 0 : road[i < LENGTH ? i : LENGTH - 1].y; }
static int height_near(int z) {
    int i = (z + SLICE * 100) / SLICE - 100, a = height_at(i);
    return a + (height_at(i + 1) - a) * (z - i * SLICE) / SLICE;
}
static void build_road(void) {
    int at = 0, y = 0, hard = 4 + G.stage * 3 / 2, where = place();
    dice = G.seed * 31 + G.stage * 7 + G.column;
    for (int i = 0; i < LENGTH; i++) road[i] = (Slice){ 0 };
    for (at = EASY; at < GATE - 60;) {
        int n = 50 + roll(70), bend = roll(4) ? (2 + roll(hard + 1)) * (roll(2) ? 1 : -1) : 0, climb = roll(4) ? roll(2 * 2600 + 1) - 2600 : 0, from = y;
        if (at + n > GATE - 30) n = GATE - 30 - at;
        if (y + climb > 5000 || y + climb < -5000) climb = -climb;
        climb = climb * n / 90;
        for (int i = 0; i < n; i++) {
            int near = i < n - 1 - i ? i : n - 1 - i;          /* bends start and end softly */
            road[at + i].bend = near >= 16 ? bend : bend * near / 16;
            road[at + i].y = y = from + (climb * ease(i * 1024 / (n - 1)) >> 10);
            if (size(bend) >= 5 && near >= 12 && i % 9 == 0) road[at + i].thing[bend < 0] = 1 + BEND, road[at + i].far[bend < 0] = 25;
        }
        at += n;
    }
    for (; at < LENGTH; at++) road[at].y = y;
    for (int i = 14; i < SPLIT - 2; i++)
        for (int s = 0; s < 2; s++) {
            int what = PLANTS[where][roll(4)], city = where == CITY;
            if (road[i].thing[s] || size(i - GATE) < 4) continue;
            if (city && i % 12 == (s ? 0 : 6)) what = LAMP;
            else if (city ? what == LAMP || roll(9) : roll(where == FOREST ? 5 : where == DESERT ? 11 : 8)) continue;
            if (what == BOARD && roll(3)) continue;
            if (settings.simple && i % 3 && what != LAMP) { roll(2); continue; }
            road[i].thing[s] = 1 + what;
            road[i].far[s] = what == LAMP ? 28 : what == TOWER ? 120 + roll(100) : what == BOARD ? 75 + roll(40) : what == ROCK ? 45 + roll(150) : 30 + roll(170);
        }
}
static int thing_x(int i, int s) { return (HALF + road[i].far[s] * 16) * (s ? 1 : -1); }
static void set_off(Car *c, int z) {
    for (int i = 0; i < CARS; i++)                             /* leave a way through */
        if (&G.cars[i] != c && G.cars[i].z > z - 2600 && G.cars[i].z < z + 100000 && G.cars[i].v) z = G.cars[i].z + 2600;
    c->z = z, c->x = (roll(3) - 1) * 950 + roll(200) - 100;
    c->v = 4600 + roll(2400) + G.stage * 150;
    c->kind = roll(4) == 0 ? TRUCK : roll(2) ? SALOON : BEETLE;
    if (c->kind == TRUCK) c->v -= 600;
    c->passed = 0;
}
static void enter(void) {                                      /* a stage begins; its road has to be the same after a pause */
    build_road();
    paint(skies[0], place());
    if (G.stage) paint(skies[1], G.was);
}
static void new_drive(void) {
    for (int i = 0; i < (int)sizeof G; i++) ((u8 *)&G)[i] = 0;
    G.seed = ipod->random(30000);
    G.z = -AHEAD * 16;
    G.left = SECONDS[0] * 1000;
    G.state = READY, G.timer = 3200;
    G.wipe = 1000;
    message_until = 0;
    enter();
    for (int i = 0; i < CARS; i++) set_off(&G.cars[i], SLICE * (26 + i * 14));
}

/* ---- one step ---- */
static void crash(void) {
    G.state = CRASH, G.timer = 1700, G.over = G.slide = 0;
    G.side = G.x > 0 ? 1 : -1;
    beep(BANG);
}
static void passed_gate(void) {
    char s[20];
    G.gated = 1;
    if (G.stage == STAGES - 1) {
        G.bonus = G.left / 100 * 100;
        G.score += G.bonus;
        G.state = GOAL, G.timer = 6000;
        ipod->format(s, "Goal %c", 'A' + G.column);
        say(s, "", 6000);
        beep(CHEER);
        return;
    }
    G.left += SECONDS[G.stage + 1] * 1000;
    ipod->format(s, "+%d seconds", SECONDS[G.stage + 1]);
    say("Checkpoint", s, 2500);
    beep(GATE_IN);
}
static void next_stage(void) {
    int side = G.x > 0;
    G.x -= side ? SPREAD : -SPREAD;
    G.other = side ? -1 : 1, G.other_time = 0;
    G.was = place(), G.wipe = 0;
    G.z -= LENGTH * SLICE * 16;
    G.stage++, G.column += side;
    G.gated = 0;
    for (int i = 0; i < CARS; i++) {
        Car *c = &G.cars[i];
        c->z -= LENGTH * SLICE;
        if ((c->x > 0) != side && c->z > AHEAD) c->z = -9999;  /* it went the other way */
    }
    enter();
    say(NAMES[place()], "", 2500);
}
static void step(void) {
    int driving = G.state == DRIVE, gas = driving && (settings.always || keys >> NEXT & 1), brake = driving && (keys >> PLAY & 1);
    int me = G.z / 16 + AHEAD, at = (me + SLICE * 100) / SLICE - 100, fast;
    if (G.wipe < 1000) G.wipe += STEP;
    if (G.other) G.other_time += STEP;
    if (G.state == READY) {
        int was = G.timer / 1000;
        G.timer -= STEP;
        if (G.timer / 1000 != was || G.timer == 2990) if (G.timer > 100) beep(LIGHTS);
        if (G.timer <= 200) G.state = DRIVE, say("Go!", "", 900), beep(GO);
        return;
    }
    if (driving) {
        int was = G.left / 1000;
        G.left -= STEP;
        if (G.left < 10000 && G.left / 1000 != was) beep(TICK);
        if (G.left <= 0) G.left = 0, G.state = LATE, say("Time up", "", 100000), beep(WHISTLE);
    }

    /* speed, in units a second */
    int side = G.x < 0 ? -1 : 1, apart = split_near(me), from_middle = size(G.x - side * apart), off = from_middle > HALF + 60;
    if (at < 0 || at > LENGTH) off = size(G.x) > HALF + 60 && at < 0;
    if (brake) G.v -= 95;
    else if (gas) G.v += 62 - G.v / 230;
    else G.v -= G.state == LATE || G.state == GOAL ? 45 : 16 + G.v / 600;
    if (off && G.v > 3200) G.v -= 100 + G.v / 200;
    if (G.state == CRASH) G.v -= 110;
    G.v = clamp(G.v, 0, TOP);

    /* sideways */
    fast = clamp(G.v, 0, 5000);
    if (driving && settings.buttons) {
        int want = ((keys >> MENU & 1) - (keys >> PREVIOUS & 1)) * GRIP;
        G.slide += clamp(want - G.slide, -330, 330);
        G.turn = G.slide;
        G.x += G.slide / 100 * fast / 5000;
    } else {
        int by = clamp(G.over / 8, -GRIP / 100, GRIP / 100);
        if (!by && G.over) by = G.over > 0 ? 1 : -1;
        G.over -= by;
        G.turn += (by * 100 - G.turn) / 8;
        G.x += by * fast / 5000;
        if (!driving) G.over = 0;
    }
    if (at >= 0 && at < LENGTH && G.state != CRASH) G.x -= road[at].bend * PUSH / 100 * (G.v / 100) * (G.v / 100) / 14400;
    if (at >= 0 && at < LENGTH) G.view += road[at].bend * G.v / 400;
    if (G.state != DRIVE && G.state != CRASH) G.x += clamp((side * apart - G.x) / 60, -20, 20);
    G.x = clamp(G.x, -HALF - 3500 - apart, HALF + 3500 + apart);
    G.shake = off && G.v > 500;

    /* forward, and what's there */
    int before = at;
    G.z += G.v * 4 / 25;
    me = G.z / 16 + AHEAD, at = (me + SLICE * 100) / SLICE - 100;
    if (driving) G.score += G.v / 2400;
    if (G.state == CRASH) {
        G.timer -= STEP;
        if (G.timer < 900) G.x += clamp((side * apart - G.x) / 20, -45, 45);
        if (G.timer <= 0) G.state = G.left > 0 ? DRIVE : LATE;
    }
    if (at != before && at > 0 && at < LENGTH) {
        if (at >= GATE && !G.gated && (driving || G.state == CRASH)) passed_gate();
        for (int s = 0; s < 2 && G.state != CRASH; s++) {
            int what = road[at].thing[s] - 1;
            if (what < 0 || !SOLID[what] || size(G.x - thing_x(at, s)) > SOLID[what] + 300) continue;
            if (G.v > 2600) crash();
            else G.v = 0, G.x -= s ? 60 : -60, beep(HIT);
        }
        if (G.stage < STAGES - 1 && at == APART - 14 && size(G.x) < SOLID[FORK] + 200) crash();
    }
    if (at >= LENGTH && G.stage < STAGES - 1) next_stage(), me = G.z / 16 + AHEAD;

    /* the others */
    for (int i = 0; i < CARS; i++) {
        Car *c = &G.cars[i];
        int cs = c->x < 0 ? -1 : 1, gap, x;
        c->z += c->v / 100;
        if (c->z < me - 5000 || c->z > me + SLICE * (SEEN + 60)) {
            int z = me + SLICE * (SEEN + 2) + G.cars_at % 5 * 1700 + roll(1500);
            G.cars_at++;
            if (G.stage == STAGES - 1 && z > GATE * SLICE) { c->z = me - 9000 - c->v; continue; }
            if (z < (GATE - 10) * SLICE || z > LENGTH * SLICE) { if (z < LENGTH * SLICE) set_off(c, z); }
            continue;
        }
        gap = c->z - me, x = c->x + cs * split_near(c->z);
        if (gap < -300 && !c->passed && driving) c->passed = 1, G.score += 250, size(x - G.x) < 1100 ? beep(PASS) : 0;
        if (gap > 0 && gap < 420 && size(x - G.x) < ART[c->kind].wide * 2 / 5 + 270 && G.v > c->v && G.state != CRASH) {
            G.v = c->v * 3 / 5;
            c->v += 900;
            G.over = (G.x > x ? 1 : -1) * 260;
            beep(HIT);
        }
        for (int k = 0; k < CARS; k++) {                       /* don't drive through each other */
            int d = G.cars[k].z - c->z;
            if (k != i && d > 0 && d < 1500 && size(G.cars[k].x - c->x) < 800 && c->v > G.cars[k].v) c->v = G.cars[k].v;
        }
    }
    if (G.state == LATE && G.v == 0) G.state = OVER;
    if (G.state == GOAL && (G.timer -= STEP) <= 0) G.state = OVER;
}

/* ---- the app ---- */
static void keep(void) {
    if (G.score > settings.best) settings.best = G.score, news = 1;
    ipod->save("settings", &settings, sizeof settings);
}
static void open_list(void) { in_list = 1, row = 0; ipod->full_screen(0); }
static void start(void) {
    ipod->use_menu(1);
    ipod->take_buttons(1);
    if (!ipod->load("settings", &settings, sizeof settings)) settings.always = CLICK_WHEEL;     /* no hand free for Next */
    make_dither();
    write_tune();
    going = ipod->load("drive", &G, sizeof G) && G.state != OVER && G.stage < STAGES && G.column < STAGES;
    if (going) enter();
    open_list();
}
static void engine(void) {
    int on = in_headphones && !in_list && G.state != OVER, gear = G.v / 2500, rev = G.v % 2500;
    if (!on) { chip_off(4), chip_off(5); return; }
    int hz = G.state == READY ? 70 + (keys >> NEXT & 1) * 60 : 62 + gear * 9 + rev * (70 - gear * 6) / 2500, was = chip_voices[4].step;
    chip_note(4, PULSE, 0, 34, -1, 0);
    chip_voices[4].step = was + (hz * 194783 - was) / 3;
    int squeal = G.v > 6000 && size(G.turn) > GRIP * 3 / 4 && G.state == DRIVE;
    if (G.shake) chip_note(5, NOISE, 58, 40, -1, 0);
    else if (squeal || (G.state == DRIVE && keys >> PLAY & 1 && G.v > 3000)) chip_note(5, SAW, 90 + (ipod->millis() >> 5 & 1), 14, -1, 0);
    else chip_off(5);
}
static void tick(void) {
    int now = ipod->millis(), passed = now - last;
    last = now;
    keys = ipod->held();
    if (wait_release && !(keys & 1 << SELECT)) wait_release = 0;
    in_headphones = settings.sound < 2 && ipod->sound(chip_fill);
    if (settings.sound == 2) ipod->sound(0);
    int play = !in_list && !settings.sound && G.state != OVER && G.state != READY;
    if (play != !!chip_tune) chip_play(play ? TUNE : 0, 4, 104);
    if (in_headphones) engine();
    if (in_list) return;
    passed = clamp(passed, 0, 100);
    clock += passed;
    if (!settings.buttons && G.state == DRIVE) G.over = clamp(G.over + turned * PER_STEP, -2600, 2600);
    turned = 0;
    left_over += passed;
    while (left_over >= STEP) left_over -= STEP, step();
    if (G.state == OVER && going) {
        char s[20];
        news = 0, going = 0;
        keep();
        ipod->save("drive", &G, sizeof G);
        ipod->format(s, news ? "Best: %d" : "%d points", G.score);
        if (message_until > clock && message[0][0] == 'G') ipod->format(message[1], "%s", s);
        else say(G.gated && G.stage == STAGES - 1 ? "The end" : "Time up", s, 1 << 30);
        message_until = clock + (1 << 28);
    }
    ipod->redraw();
}
static int button(int b) {
    if (in_list) {
        if (b == MENU) ipod->quit();
        if (b == SELECT) {
            int what = row + !going;                           /* no Continue without a drive */
            if (what < 2) {
                if (what) new_drive(), going = 1;
                else enter();                                  /* it may look different now */
                in_list = 0, wait_release = 1, turned = 0;
                left_over = what ? 0 : -1000;                  /* a second to get ready again */
                ipod->full_screen(1);
            }
            if (what == 2) settings.buttons = !settings.buttons;
            if (what == 3) settings.always = !settings.always;
            if (what == 4) settings.simple = !settings.simple;
            if (what == 5) settings.sound = (settings.sound + 1) % 3;
            if (what > 1) ipod->save("settings", &settings, sizeof settings);
        }
        ipod->redraw();
    } else if (b == SELECT && G.state == OVER) new_drive(), going = 1;
    else if (b == SELECT || (b == MENU && (!settings.buttons || G.state == OVER))) open_list(), ipod->redraw();
    return 1;
}
static void wheel(int n) {
    turned += n;
    if (!in_list) return;
    int was = row;
    while (turned >= 6 || turned <= -6) {
        row = clamp(row + (turned > 0 ? 1 : -1), 0, 4 + going);
        turned += turned > 0 ? -6 : 6;
        ipod->redraw();
    }
    if (row != was) ipod->click();
}
static void stop(void) { ipod->save("drive", &G, sizeof G); }

/* ---- drawing ---- */
typedef struct { int at, x, y, scale, cut, i, split, other; } Row; /* a slice's near end, `at` in units and x, y on the screen; scale: pixels a unit, in 65536ths */
static Row rows[SEEN + 1];
#define PIXELS(n, scale) ((int)((long long)(n) * (scale) >> 16))
static void draw_slice(const Row *n, const Row *f, int from, int to) {       /* rows from `from` down to `to` */
    int d = n->y - f->y, stripe = (n->i + 300) / 3 & 1, dash = (n->i + 300) / 2 % 3 == 0;
    if (d <= 0) return;
    int xs = (f->x - n->x) * 4096 / d, ws = (PIXELS(HALF, f->scale) - PIXELS(HALF, n->scale)) * 4096 / d;
    int as = (PIXELS(f->split, f->scale) - PIXELS(n->split, n->scale)) * 4096 / d, os = (PIXELS(f->other, f->scale) - PIXELS(n->other, n->scale)) * 4096 / d;
    int t = n->y - to, x = n->x * 4096 + xs * t, w = PIXELS(HALF, n->scale) * 4096 + ws * t;
    int a = PIXELS(n->split, n->scale) * 4096 + as * t, o = PIXELS(n->other, n->scale) * 4096 + os * t;
    for (int y = to; y >= from; y--, x += xs, w += ws, a += as, o += os) {
        int c = x >> 12, h = w >> 12, e = 1 + h / 11, s = a >> 12, p = place();
        if (G.wipe < 1000 && (y * 5 & 7) * 125 >= G.wipe) p = G.was;
        const Look *l = settings.simple ? &SIMPLE : &LOOKS[p];
        int g = l->ground[stripe], r = l->road, edge = l->edge[stripe], mark = l->mark;
        span(y, 0, SCREEN_W, g);
        if (n->other || f->other) {
            int k = c + (o >> 12);
            span(y, k - h - e, k + h + e, edge), span(y, k - h, k + h, r);
        }
        if (s < 1) {
            span(y, c - h - e, c + h + e, edge), span(y, c - h, c + h, r);
            if (dash && h > 5) {
                int m = h / 40 + 1;
                span(y, c - h / 3 - m / 2, c - h / 3 - m / 2 + m, mark), span(y, c + h / 3 - m / 2, c + h / 3 - m / 2 + m, mark);
            }
        } else if (s <= h) span(y, c - s - h - e, c + s + h + e, edge), span(y, c - s - h, c + s + h, r);
        else {
            span(y, c - s - h - e, c - s + h + e, edge), span(y, c + s - h - e, c + s + h + e, edge);
            span(y, c - s - h, c - s + h, r), span(y, c + s - h, c + s + h, r);
        }
    }
}
static void gate(const Row *r) {
    int w = PIXELS(HALF + 300, r->scale), post = PIXELS(150, r->scale) + 1, top = r->y - PIXELS(2900, r->scale), low = r->y - PIXELS(2100, r->scale);
    int size_ = (low - top) / 3 + 1;
    for (int y = clamp(top, 0, FULL_H); y < r->y && y < r->cut && y < FULL_H; y++) {
        if (y < low) {
            span(y, r->x - w - 1, r->x + w + 1, 48);
            if (y > top && y < low - 1)
                for (int x = r->x - w, k = (y - top - 1) / size_; x < r->x + w; x += size_, k++) if (k & 1) span(y, x, x + size_ > r->x + w ? r->x + w : x + size_, 0);
        } else span(y, r->x - w, r->x - w + post, 48), span(y, r->x + w - post, r->x + w, 48);
    }
}
static void ours(void) {
    int bottom = SKY + LENS * EYE / AHEAD + 2, x = SCREEN_W / 2, lean = G.turn / 900, bump = G.v > 0 && (G.shake ? clock / 40 & 1 : (clock / 90 & 3) == 0);
    if (G.state == CRASH) {
        int t = 1700 - G.timer, hop = t < 900 ? (t % 450) * (450 - t % 450) / (t < 450 ? 1700 : 3400) : 0, over = t < 900 && (t / 150 & 1);
        stamp(over ? UNDER : CAR + (t / 120 & 1) * (t < 900) * 2, x + (t < 900 ? G.side * (t / 60) : G.side * (1700 - t) / 53), bottom - hop, ART[CAR].w, FULL_H, t / 240 & 1);
        return;
    }
    if (G.shake && !settings.simple) for (int s = -1; s < 2; s += 2) for (int i = 0; i < 9; i++) {      /* dust */
        int a = x + s * (14 + (i * 7 + clock / 20) % 18), b = bottom - (i * 5 + clock / 15) % 11;
        span(b, a, a + 4, 24), span(b - 1, a + 1, a + 3, 10);
    }
    int turn = size(lean) > 2 ? 2 : size(lean) > 0 ? 1 : 0;
    span(bottom, x - 23, x + 23, 44);
    stamp(CAR + turn, x, bottom - bump, ART[CAR].w, FULL_H, lean < 0);
    if (G.state == DRIVE && keys >> PLAY & 1)
        for (int y = bottom - bump - 12; y < bottom - bump - 8; y++) span(y, x - 18, x - 9, 0), span(y, x + 9, x + 18, 0);
}
static void label(const char *s, int y, int h, int font, int night) {          /* in the middle, on a plain ground */
    int w = ipod->text_width(s, font) + 8;
    ipod->fill((SCREEN_W - w) / 2, y - 1, w, h, night ? BLACK : WHITE);
    ipod->text(s, SCREEN_W / 2, y, font, CENTER, night ? WHITE : BLACK);
}
static void draw_list(void) {
    static const char *const names[] = { "Continue", "New Drive", "Steer With", "Gas", "Look", "Sound" };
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
        if (what == 2) ipod->format(s, settings.buttons ? "Buttons" : "Wheel");
        else if (what == 3) ipod->format(s, settings.always ? "Always" : "Button");
        else if (what == 4) ipod->format(s, settings.simple ? "Simple" : "Full");
        else if (what == 5) ipod->format(s, settings.sound == 0 ? "All" : settings.sound == 1 ? "No Music" : "Off");
        else if (what == 1 && settings.best) ipod->format(s, "%d", settings.best);
        else continue;
        ipod->text(s, SCREEN_W - 6, y + 1, FONT_MENU, RIGHT, ink);
    }
}
static void draw_world(void) {
    int eye = G.z / 16, base = (eye + SLICE * 100) / SLICE - 100, part = eye - base * SLICE, up = height_near(eye + AHEAD) + EYE;
    int low = FULL_H, seen = 0, mine, sum = 0, by;
    mine = (eye + AHEAD + SLICE * 100) / SLICE - 100 - base;
    /* the bends add up from the car on, starting from how far it is through its slice */
    by = base + mine >= 0 && base + mine < LENGTH ? -road[base + mine].bend * (eye + AHEAD - (base + mine) * SLICE) / SLICE : 0;
    for (int y = 0; y < SKY; y++) {
        const u8 *from = skies[!settings.simple && G.wipe < 1000 && (y * 5 & 7) * 125 >= G.wipe] + y * 64;
        int x = G.view / 128 & 255, sh = (x & 3) * 2, b = x >> 2;
        for (int i = 0; i < ROW_BYTES; i++, b++) picture[y * ROW_BYTES + i] = (from[b & 63] << 8 | from[(b + 1) & 63]) >> (8 - sh);
    }
    for (int n = 0; n <= SEEN; n++) {
        Row *r = &rows[n];
        int i = base + n, z = n * SLICE - part, k = 0;
        if (z < 500) k = 500 - z, z = 500;                     /* the slice we're in starts behind the eye */
        r->i = i;
        r->scale = (LENS << 16) / z;
        r->split = i < 0 ? 0 : split_at(i);
        r->other = G.other && G.other_time < 1500 ? G.other * (2 * SPREAD + (n + 4) * (n + 4) * (G.other_time / 10) / 60) : 0;
        r->y = SKY + PIXELS(up - height_at(i) - (k ? (height_at(i + 1) - height_at(i)) * k / SLICE : 0), r->scale);
        r->cut = low;
        if (n > mine) by += i - 1 >= 0 && i - 1 < LENGTH ? road[i - 1].bend : 0;
        if (n > mine) sum += by;
        r->at = sum - G.x;
        r->x = SCREEN_W / 2 + PIXELS(r->at, r->scale);
        if (n) {
            const Row *was = &rows[n - 1];
            int from = r->y, to = was->y - 1;
            if (to >= low) to = low - 1;
            if (from < 0) from = 0;
            if (from <= to) draw_slice(was, r, from, to), low = from;
        }
        seen = n;
    }
    for (int y = SKY; y < low; y++) span(y, 0, SCREEN_W, settings.simple ? 16 : LOOKS[place()].ground[1]);      /* what lies beyond a hilltop */
    for (int n = seen; n >= 0; n--) {
        const Row *r = &rows[n];
        int i = r->i;
        if (i >= 0 && i < LENGTH && n) {
            for (int s = 0; s < 2; s++) if (road[i].thing[s]) {
                int what = road[i].thing[s] - 1;
                stamp(what, r->x + PIXELS(thing_x(i, s) + (what == LAMP ? s ? -280 : 280 : 0), r->scale), r->y, PIXELS(ART[what].wide, r->scale), r->cut, what == BEND ? road[i].bend < 0 : what == LAMP ? !s : what == BOARD ? 0 : i & 1);
            }
            if (i == GATE) gate(r);
            if (G.stage < STAGES - 1 && i == APART - 14) stamp(FORK, r->x, r->y, PIXELS(ART[FORK].wide, r->scale), r->cut, 0);
        }
        for (int k = 0; k < CARS && n < seen; k++) {
            const Car *c = &G.cars[k];
            int z = c->z - eye, d = c->z - (base + n) * SLICE;
            if (d < 0 || d >= SLICE || z < 700) continue;
            const Row *f = &rows[n + 1];
            int scale = (LENS << 16) / z, y = SKY + PIXELS(up - height_near(c->z), scale);
            int x = SCREEN_W / 2 + PIXELS(r->at + (f->at - r->at) * d / SLICE + c->x + (c->x < 0 ? -1 : 1) * split_near(c->z), scale);
            stamp(c->kind, x, y, PIXELS(ART[c->kind].wide, scale), r->cut, 0);
        }
        if (n == mine) ours();
    }
}
static void draw(void) {
    char s[24];
    int night;
    if (in_list) { draw_list(); return; }
    draw_world();
    night = !settings.simple && LOOKS[G.wipe < 500 ? G.was : place()].night;
    ipod->screen(picture);
    ipod->fill(0, 0, SCREEN_W, 15, night ? BLACK : WHITE);
    ipod->format(s, "%d km/h", G.v / 43);
    ipod->text(s, 4, 1, FONT_SMALL, LEFT, night ? WHITE : BLACK);
    ipod->format(s, "%d", G.score);
    ipod->text(s, SCREEN_W - 4, 1, FONT_SMALL, RIGHT, night ? WHITE : BLACK);
    ipod->format(s, "%d", (G.left + 999) / 1000);
    if (G.left > 10000 || G.left % 500 < 350 || G.state != DRIVE) label(s, 0, 19, FONT_BIG, night);
    if (G.state == READY && G.timer > 200) {
        ipod->format(s, "%d", (G.timer - 200 + 999) / 1000);
        label(s, 32, 21, FONT_BIG, night);
    } else if (clock < message_until) {
        label(message[0], 24, 21, FONT_BIG, night);
        if (message[1][0]) label(message[1], 44, 17, FONT_MENU, night);
    }
}
APP(start, draw, tick, button, wheel, stop);
