/* Toad Road. It's a wet spring night, and the pond is on the other side. Select hops forward, Previous and Next to the
 * sides, Play back. The tongue catches moths by itself. A friend can ride along: worth more, but hops are slower.
 * Every road is new, and each is busier than the last. */
#include "ipod.h"
#include "chip.h"

enum { CELL = 11, ROWS = SCREEN_H / CELL, TOP = (SCREEN_H - ROWS * CELL) / 2, LAST = ROWS - 1, HIGH = SCREEN_H };
enum { READY, PLAYING, HIT, ACROSS, OVER };
enum { POND, GRASS, ROAD };
enum { BIKE, CAR, VAN, TRACTOR, LORRY, KINDS };
enum { UP, RIGHTWARD, DOWN, LEFTWARD };
enum { HOP = 120, LADEN = 200, MOTHS = 2, MOST = 4, BUSHES = 3, FRAME = 40, TONGUE = 160, BONUS = 40 };   /* ms, and seconds */

static const u8 LONG[KINDS] = { 15, 21, 27, 22, 46 }, PACE[KINDS] = { 62, 40, 32, 17, 26 };                /* pixels a second */
typedef struct {
    int what, kind, way, speed, count, span;                   /* speed: 1024ths of a pixel each ms */
    int at[MOST];                                              /* where each one is along the span, in 1024ths */
    int bush[BUSHES];                                          /* on grass; -1: none */
} Row;
static Row rows[ROWS];
static struct { int x, row, from_x, from_row, face, next; u32 since; int hopping; } toad;
static struct { int x, row; } moths[MOTHS], buddy;               /* row 0: none */
static int state, level, lives, score, best, furthest, riding, tongue_x, tongue_y;
static u32 now, then, since, drawn, began, tongue_until;
static u8 picture[SCREEN_H * ROW_BYTES] __attribute__((aligned(4)));

/* shades in the picture: # black, + dark, - light, o white, . nothing */
static const char SIT[] =
    "..##...##.." ".#oo###oo#." ".##o---o##." ".#-------#." "##-------##" "#.#--#--#.#"
    "..#-----#.." ".##-#-#-##." "#.#-----#.#" "#..#####..#" "##.......##";
static const char LEAP[] =
    "#.##...##.#" "##oo###oo##" ".##o---o##." "..#-----#.." "..#--#--#.." "..#-----#.."
    "..#-#-#-#.." ".##-----##." ".#.#####.#." "#.........#" "##.......##";
static const char DIZZY[] =
    "#..#...#..#" ".#.......#." "..##...##.." "#.#+###+#.#" "##ooooooo##" ".#ooooooo#."
    ".#ooooooo#." "##ooooooo##" "#.#ooooo#.#" "##.#####.##" "...#...#...";
static const char LITTLE[] = "#...#" "#####" "#ooo#" "##o##" ".###.";
static const char MOTH[2][16] = { "#.#.#" "##+##" ".###.", ".#.#." ".#+#." "..#.." };

static void dot(int x, int y, int shade) {
    if ((u32)x >= SCREEN_W || (u32)y >= HIGH) return;
    int at = 6 - (x & 3) * 2;
    u8 *b = &picture[y * ROW_BYTES + (x >> 2)];
    *b = (*b & ~(3 << at)) | shade << at;
}
static void box(int x, int y, int w, int h, int shade) {
    if (x < 0) w += x, x = 0;
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) dot(i, j, shade);
}
static void art(const char *s, int x, int y, int w, int h, int face) {     /* turned to face that way; only squares turn sideways */
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        char c = s[j * w + i];
        if (c == '.') continue;
        int a = face == UP ? i : face == DOWN ? w - 1 - i : face == RIGHTWARD ? h - 1 - j : j;
        int b = face == UP ? j : face == DOWN ? h - 1 - j : face == RIGHTWARD ? i : w - 1 - i;
        dot(x + a, y + b, c == '#' ? 3 : c == '+' ? 2 : c == '-' ? 1 : 0);
    }
}
static int row_y(int row) { return TOP + row * CELL; }

/* ---- sounds, in the headphones or as beeps ---- */
static int heard;
static void sing(int voice, int shape, int note, int ms, int slide, int hz) {
    chip_note(voice, shape, note, 70, ms, 12);
    chip_slide(voice, slide);
    if (!heard && hz) ipod->tone(hz, ms > 80 ? 80 : ms);
}

static void show_score(void) {
    char left[24], right[12];
    if (state == READY && best) ipod->format(left, "Best %d", best);
    else if (state == READY) ipod->format(left, "Toad Road");
    else ipod->format(left, "Road %d", level);
    ipod->format(right, "%d", score);
    ipod->title(left, right);
}

/* ---- a new road ---- */
static int blocked(int x, int row) {
    if (rows[row].what == GRASS)
        for (int i = 0; i < BUSHES; i++) {
            int d = x - rows[row].bush[i];
            if (rows[row].bush[i] >= 0 && d > -8 && d < 8) return 1;
        }
    return 0;
}
static int free_x(int row) {
    int x;
    do x = 6 + ipod->random(SCREEN_W - 12 - CELL); while (blocked(x - 4, row) || blocked(x + 4, row));
    return x;
}
static void new_moth(int i) { moths[i].row = 1 + ipod->random(LAST - 1), moths[i].x = free_x(moths[i].row); }
static void new_road(void) {
    int island = LAST / 2 + ipod->random(2), second = level == 1 ? island > LAST / 2 ? island - 2 : island + 2 : 0;
    if (level > 5 && !ipod->random(3)) island = 0;             /* sometimes, no rest on the way */
    int way = ipod->random(2) ? 1 : -1, previous = -1;
    for (int r = 0; r < ROWS; r++) {
        Row *w = &rows[r];
        for (int i = 0; i < BUSHES; i++) w->bush[i] = -1;
        w->what = !r ? POND : r == LAST || r == island || (second && r == second) ? GRASS : ROAD;
        if (w->what == GRASS && r != LAST) {
            way = -way;
            for (int i = 0; i < BUSHES; i++) if (ipod->random(3)) w->bush[i] = i * SCREEN_W / BUSHES + ipod->random(SCREEN_W / BUSHES - 24) + 6;
        }
        if (w->what != ROAD) continue;
        do w->kind = ipod->random(level < 2 ? LORRY : KINDS); while (w->kind == previous || (level < 2 && w->kind == BIKE));
        previous = w->kind;
        w->way = way;
        int faster = level > 11 ? 10 : level - 1, length = LONG[w->kind];
        w->speed = PACE[w->kind] * (100 + faster * 9 + ipod->random(16)) * 1024 / 100000;
        int gap = (level < 4 ? 62 : level < 8 ? 52 : 46) + (w->kind == BIKE ? 40 : w->kind == TRACTOR ? -6 : 0);
        w->count = (SCREEN_W + length) / (length + gap);       /* as many as leave that gap, on average */
        if (w->count < 1) w->count = 1;
        if (w->count > MOST) w->count = MOST;
        w->span = SCREEN_W + length + 20;
        int each = w->span / w->count, loose = each - length - 34, start = ipod->random(w->span);
        for (int i = 0; i < w->count; i++) w->at[i] = (start + i * each + (loose > 0 ? ipod->random(loose) : 0)) % w->span * 1024;
    }
    for (int i = 0; i < MOTHS; i++) new_moth(i);
    buddy.row = 0;
    if (level > 1 && ipod->random(4)) buddy.row = island && ipod->random(2) ? island : LAST, buddy.x = buddy.row == LAST ? ipod->random(2) ? 8 : SCREEN_W / 2 + 18 : free_x(island);
}
static void to_start(void) {
    toad.x = toad.from_x = (SCREEN_W - CELL) / 2;
    toad.row = toad.from_row = furthest = LAST;
    toad.face = UP, toad.next = -1, toad.hopping = 0, riding = 0, tongue_until = 0;
    began = now;
}
static void enter(int s) { state = s, since = now, show_score(), ipod->redraw(); }
static void new_game(void) { level = 1, lives = 3, score = 0, new_road(), to_start(); }

/* ---- playing ---- */
static int vehicle_x(const Row *w, int i) {
    int x = w->at[i] / 1024;
    return w->way > 0 ? x - LONG[w->kind] - 10 : SCREEN_W + 10 - x;
}
static int hit(void) {
    int late = (int)(now - toad.since) * 2 > (riding ? LADEN : HOP);
    const Row *w = &rows[toad.hopping && !late ? toad.from_row : toad.row];
    int x = toad.hopping && !late ? toad.from_x : toad.x;
    if (w->what != ROAD) return 0;
    for (int i = 0; i < w->count; i++) {
        int v = vehicle_x(w, i);
        if (x + 9 > v && x + 2 < v + LONG[w->kind]) return 1;
    }
    return 0;
}
static void hop(int way) {
    int x = toad.x + (way == RIGHTWARD ? CELL : way == LEFTWARD ? -CELL : 0), row = toad.row + (way == DOWN) - (way == UP);
    toad.face = way;
    ipod->redraw();
    if (x < 0) x = 0;
    if (x > SCREEN_W - CELL) x = SCREEN_W - CELL;
    if (row > LAST || blocked(x, row) || (x == toad.x && row == toad.row)) return;
    toad.from_x = toad.x, toad.from_row = toad.row;
    toad.x = x, toad.row = row, toad.since = now, toad.hopping = 1;
    sing(0, SQUARE, riding ? 48 : 55, 60, 12, 0);
}
static void landed(void) {
    toad.hopping = 0;
    if (toad.row < furthest) furthest = toad.row, score += 5, show_score();
    if (!toad.row) {
        int seconds = (now - began) / 1000;
        score += 50 + (riding ? 100 : 0) + (seconds < BONUS ? BONUS - seconds : 0);
        sing(1, PULSE, 67, 120, 0, 800), sing(2, PULSE, 76, 400, 0, 1200), sing(3, NOISE, 80, 250, -8, 0);
        enter(ACROSS);
        return;
    }
    if (buddy.row && buddy.row == toad.row && buddy.x - toad.x < 9 && toad.x - buddy.x < 9)
        buddy.row = 0, riding = 1, sing(1, TRIANGLE, 60, 150, 10, 500);
    for (int i = 0; i < MOTHS; i++) {                          /* within two hops ahead, or right here */
        int dx = moths[i].x - toad.x, dy = moths[i].row - toad.row, f = toad.face;
        int ahead = f == UP ? -dy * CELL : f == DOWN ? dy * CELL : f == RIGHTWARD ? dx : -dx, aside = f == UP || f == DOWN ? dx : dy * CELL;
        if (ahead < -6 || ahead > 2 * CELL + 5 || aside < -7 || aside > 7) continue;
        tongue_x = moths[i].x + 5, tongue_y = row_y(moths[i].row) + 5, tongue_until = now + TONGUE;
        score += 20, show_score(), new_moth(i);
        sing(1, THIN, 84, 60, 20, 1500);
        break;
    }
}
static void tick(void) {
    heard = ipod->sound(chip_fill);
    now = ipod->millis();
    int ms = now - then;
    then = now;
    if (ms > 60) ms = 60;
    if (state == PLAYING || state == READY || state == ACROSS)
        for (int r = 1; r < LAST; r++) if (rows[r].what == ROAD)
            for (int i = 0; i < rows[r].count; i++) {
                int *at = &rows[r].at[i];
                *at += rows[r].speed * ms;
                if (*at >= rows[r].span * 1024) *at -= rows[r].span * 1024;
            }
    if (state == PLAYING) {
        if (toad.hopping && (int)(now - toad.since) >= (riding ? LADEN : HOP)) landed();
        if (state == PLAYING && !toad.hopping && toad.next >= 0) { int way = toad.next; toad.next = -1; hop(way); }
        if (state == PLAYING && hit()) {
            lives--, riding = 0;
            sing(0, SAW, 50, 350, -10, 200), sing(3, NOISE, 60, 200, -4, 0);
            enter(HIT);
        }
    } else if (state == HIT && now - since > 1100) {
        if (lives) to_start(), enter(PLAYING);
        else {
            if (score > best) best = score, ipod->save("best", &best, sizeof best);
            enter(OVER);
        }
    } else if (state == ACROSS && now - since > 1300) level++, new_road(), to_start(), enter(PLAYING);
    if (state != OVER && now - drawn >= FRAME) ipod->redraw();
}
static int button(int b) {
    now = ipod->millis();
    if (state == READY || state == OVER) {
        if (b != SELECT || (state == OVER && now - since < 700)) return b != MENU;
        if (state == OVER) new_game();
        began = now;
        enter(PLAYING);
        return 1;
    }
    int way = b == SELECT ? UP : b == PREVIOUS ? LEFTWARD : b == NEXT ? RIGHTWARD : b == PLAY ? DOWN : -1;
    if (way < 0) return 0;
    if (state == PLAYING) { if (toad.hopping) toad.next = way; else hop(way); }
    return 1;
}

/* ---- drawing ---- */
static void body(int x, int y, int w, int h, int shade) {      /* from above, with its corners off */
    box(x + 1, y, w - 2, h, 3), box(x, y + 1, w, h - 2, 3);
    box(x + 1, y + 1, w - 2, h - 2, shade);
}
/* x is from the back of the vehicle, whichever way it faces */
static void part(int v, int length, int way, int x, int y, int w, int h, int shade) { box(way > 0 ? v + x : v + length - x - w, y, w, h, shade); }
static void vehicle(const Row *w, int i, int y) {
    int v = vehicle_x(w, i), n = LONG[w->kind], d = w->way;
    #define PART(...) part(v, n, d, __VA_ARGS__)
    if (w->kind == BIKE) {
        PART(0, y + 4, 15, 3, 3), PART(4, y + 3, 5, 5, 3), PART(5, y + 4, 3, 3, 0), PART(10, y + 1, 1, 9, 3), PART(14, y + 5, 1, 1, 0);
    } else if (w->kind == CAR) {
        body(v, y + 1, n, 9, i & 1 ? 1 : 0);
        PART(13, y + 2, 3, 7, 3), PART(3, y + 2, 2, 7, 2), PART(6, y + 2, 6, 1, 2), PART(6, y + 8, 6, 1, 2);
    } else if (w->kind == VAN) {
        body(v, y + 1, n, 9, 0);
        PART(20, y + 2, 3, 7, 3), PART(4, y + 3, 13, 1, 1), PART(4, y + 5, 13, 1, 1), PART(4, y + 7, 13, 1, 1);
    } else if (w->kind == TRACTOR) {
        PART(0, y, 9, 3, 3), PART(0, y + 8, 9, 3, 3), PART(16, y + 1, 5, 2, 3), PART(16, y + 8, 5, 2, 3);
        PART(2, y + 3, 19, 5, 3), PART(11, y + 4, 9, 3, 1), PART(4, y + 3, 6, 5, 3), PART(5, y + 4, 4, 3, 0), PART(13, y + 5, 2, 1, 3);
    } else {
        body(d > 0 ? v : v + 12, y, 34, 11, 1);
        for (int k = 5; k < 32; k += 5) PART(k, y + 2, 1, 7, 2);
        body(d > 0 ? v + 35 : v, y + 1, 11, 9, 0);
        PART(33, y + 4, 3, 3, 3), PART(41, y + 2, 3, 7, 3);
    }
}
static void bush(int x, int y) {
    body(x, y + 1, 11, 9, 2), box(x + 3, y, 5, 11, 2), box(x + 3, y, 5, 1, 3), box(x + 3, y + 10, 5, 1, 3);
    dot(x + 3, y + 3, 0), dot(x + 7, y + 4, 0), dot(x + 4, y + 7, 0), dot(x + 8, y + 7, 3), dot(x + 5, y + 5, 3);
}
static void banner(const char *s) {
    ipod->fill(SCREEN_W / 2 - 56, SCREEN_H / 2 - 16, 112, 29, BLACK);
    ipod->fill(SCREEN_W / 2 - 54, SCREEN_H / 2 - 14, 108, 25, WHITE);
    ipod->text(s, SCREEN_W / 2, SCREEN_H / 2 - 9, FONT_MENU, CENTER, BLACK);
}
static void draw(void) {
    drawn = now;
    for (int i = 0; i < (int)sizeof picture; i++) picture[i] = 0;
    for (int r = 0; r < ROWS; r++) {
        int y = row_y(r), from = r ? y : 0, to = r == LAST ? HIGH : y + CELL;
        const Row *w = &rows[r];
        if (w->what == POND) {
            box(0, 0, SCREEN_W, to, 1);
            for (int x = -9 + now / 200 % 18; x < SCREEN_W; x += 18) box(x, y + 2, 6, 1, 2), box(x + 9, y + 6, 6, 1, 2);
            for (int x = 14; x < SCREEN_W; x += 41) body(x, y + 3, 9, 6, 0), box(x + 5, y + 3, 1, 3, 1);
            for (int x = 0; x < SCREEN_W; x += 4) box(x, to - 1, 2, 1, 3), dot(x + 1, to - 2, 3);   /* the edge */
        } else if (w->what == GRASS) {
            box(0, from, SCREEN_W, to - from, 0);
            for (int x = 3 + r % 3; x < SCREEN_W; x += 13) dot(x, y + 3, 2), dot(x + 1, y + 2, 2), dot(x + 2, y + 3, 2), dot(x + 6, y + 8, 2), dot(x + 7, y + 7, 2), dot(x + 8, y + 8, 2);
            box(0, from, SCREEN_W, 1, 3);
            if (r != LAST) box(0, to - 1, SCREEN_W, 1, 3);
            for (int i = 0; i < BUSHES; i++) if (w->bush[i] >= 0) bush(w->bush[i], y);
        } else if (rows[r + 1].what == ROAD)
            for (int x = r & 1 ? 0 : 8; x < SCREEN_W; x += 16) box(x, to, 7, 1, 1);
    }
    for (int i = 1; i < lives; i++) box(SCREEN_W - 8 * i - 2, row_y(LAST) + 2, 9, 8, 0), art(LITTLE, SCREEN_W - 8 * i, row_y(LAST) + 4, 5, 5, UP);     /* the toads still to come */
    if (buddy.row) art(LITTLE, buddy.x + 3, row_y(buddy.row) + 3 - (now / 300 % 4 == 0), 5, 5, UP);

    int length = riding ? LADEN : HOP, t = toad.hopping ? now - toad.since : length;
    if (t > length) t = length;
    int x = toad.from_x + (toad.x - toad.from_x) * t / length, y = row_y(toad.from_row) + (toad.row - toad.from_row) * CELL * t / length;
    if (state == HIT) {
        if (now - since < 800 || now / 100 % 2) art(DIZZY, toad.x, row_y(toad.row), CELL, CELL, UP);
    } else if (state == ACROSS && now - since > 200) {         /* in the pond: rings */
        int k = (now - since) / 60 % 9;
        art(SIT, x, y, CELL, CELL, UP);
        box(x - 2 - k, y + 9, 3, 1, 3), box(x + 10 + k, y + 9, 3, 1, 3);
    }
    for (int r = 1; r < LAST; r++) if (rows[r].what == ROAD) for (int i = 0; i < rows[r].count; i++) vehicle(&rows[r], i, row_y(r));
    if (state != HIT && !(state == ACROSS && now - since > 200) && state != OVER) {
        if ((int)(tongue_until - now) > 0) {
            int ax = x + 5, ay = y + 5;
            for (int k = 0; k <= 32; k++) box(ax + (tongue_x - ax) * k / 32, ay + (tongue_y - ay) * k / 32, 2, 2, 3);
        }
        art(toad.hopping && t < length * 3 / 4 ? LEAP : SIT, x, y, CELL, CELL, toad.face);
        if (riding) art(LITTLE, x + 3, y + 3, 5, 5, toad.face);
    }
    for (int i = 0; i < MOTHS; i++) {                          /* above everything */
        int k = now / 90 + i * 5;
        art(MOTH[k & 1], moths[i].x + 3 + (k % 8 < 4 ? k % 4 : 4 - k % 4), row_y(moths[i].row) + 4 + (k / 3 & 1), 5, 3, UP);
    }
    ipod->screen(picture);
    if (state == READY) banner("Press Select");
    if (state == OVER) banner("Game Over");
    if (state == ACROSS && now - since > 200) {
        char s[24];
        ipod->format(s, riding ? "Both across!" : "Made it!");
        banner(s);
    }
}
static void start(void) {
    ipod->take_buttons(1);
    ipod->load("best", &best, sizeof best);
    new_game();
    show_score();
}
APP(start, draw, tick, button);
