/* Block Drop. Pieces fall; fill a row and it goes. The wheel slides the piece, Select turns it and Previous turns it
 * back, Play held down hurries it, Next drops it, and Menu pauses.
 * What moves is solid black, for the iPod's slow screen; pieces get their shades once they have landed. */
#include "chip.h"

#ifdef MINI
enum { CELL = 6, LEFT_X = 40, NAMES_X = 18, NEXT_X = 120, APART = 26 };
#else
enum { CELL = 7, LEFT_X = 45, NAMES_X = 21, NEXT_X = 140, APART = 32 };
#endif
enum { WIDE = 10, TALL = 18, TOP_Y = 1 };
/* ---- things to adjust ---- */
enum { PER_COLUMN = 5, REST = 500, MOVES = 15, FLASH = 320, HURRY = 45 };   /* wheel steps a column; ms before a piece sticks, and how often moving it puts that off */
static const short FALL[] = { 800, 700, 610, 530, 450, 380, 310, 250, 200, 160, 130, 110, 90, 75, 60 };        /* ms a row, by level */

static const u16 SHAPES[7][4] = {                              /* four by four, from the top left, one hex digit a row */
    { 0x0f00, 0x2222, 0x00f0, 0x4444 }, { 0x6600, 0x6600, 0x6600, 0x6600 }, { 0x4e00, 0x4640, 0x0e40, 0x4c40 }, { 0x6c00, 0x4620, 0x06c0, 0x8c40 },
    { 0xc600, 0x2640, 0x0c60, 0x4c80 }, { 0x8e00, 0x6440, 0x0e20, 0x44c0 }, { 0x2e00, 0x4460, 0x0e80, 0xc440 } };

static struct {
    u8 cell[TALL][WIDE], bag[7], next[2];                      /* cell: 1 + a kind, or 0 */
    int bagged, kind, turn, x, y, score, lines, level, first;
    int fall, rest, moves, flash, over;                        /* ms since the last row; ms on the ground; ms left of a row going */
} G;
static struct { int best, sound, level; } settings;            /* sound: 0 all, 1 no music, 2 none */
static int in_list, row, going, last, turned, in_headphones, tone_ends, tune_on, hurry_ok, new_best;
static u8 picture[FULL_H * ROW_BYTES] __attribute__((aligned(4)));

/* ---- sound ---- */
enum { SPIN, STICK, SLAM, ROW, FOUR, LEVEL, END };
static const struct { u8 shape, note, volume, fade; short ms, slide, hz, beep; } NOISES[] = {
    [SPIN] = { THIN, 84, 45, 60, 40, 0, 0, 0 }, [STICK] = { NOISE, 70, 60, 60, 70, -8, 300, 10 }, [SLAM] = { NOISE, 58, 100, 30, 160, -10, 180, 25 },
    [ROW] = { SQUARE, 76, 85, 9, 400, 6, 900, 80 }, [FOUR] = { PULSE, 72, 110, 5, 900, 9, 1400, 250 }, [LEVEL] = { THIN, 88, 90, 7, 500, 3, 1200, 120 },
    [END] = { TRIANGLE, 64, 127, 4, 1300, -4, 200, 400 } };
static void beep(int what) {
    static int voice;
    int now = ipod->millis(), ms = NOISES[what].beep;
    if (settings.sound == 2) return;
    if (in_headphones) {
        voice ^= 1;                                            /* voices 6 and 7; the tune has 0 to 3 */
        chip_note(6 + voice, NOISES[what].shape, NOISES[what].note, NOISES[what].volume, NOISES[what].ms, NOISES[what].fade);
        chip_slide(6 + voice, NOISES[what].slide);
    } else if (ms && tone_ends - now <= 40) {
        tone_ends = (tone_ends > now ? tone_ends : now) + ms;
        ipod->tone(NOISES[what].hz, ms);
    }
}
/* the tune: sixteen bars of sixteen beats, in D minor */
static const u8 LEAD[] = {
    74, 6, 77, 2, 81, 4, 79, 4,   77, 3, 76, 3, 72, 2, 76, 8,   74, 6, 70, 2, 77, 4, 74, 4,   73, 3, 76, 3, 81, 2, 76, 8,
    74, 6, 77, 2, 81, 4, 84, 4,   82, 3, 81, 3, 79, 2, 76, 8,   77, 3, 79, 3, 77, 2, 74, 4, 70, 4,   73, 4, 76, 4, 74, 8,
    0, 4, 81, 4, 81, 2, 79, 2, 77, 4,   0, 4, 79, 4, 79, 2, 77, 2, 76, 4,   0, 4, 77, 4, 77, 2, 74, 2, 70, 4,   81, 12, 0, 4,
    0, 4, 86, 4, 84, 2, 82, 2, 81, 4,   79, 3, 81, 3, 82, 2, 79, 8,   77, 4, 74, 2, 77, 2, 76, 4, 73, 4,   74, 12, 0, 4,   255 };
static const u8 DRUMS[] = { 112, 4, 84, 2, 112, 2, 112, 2, 112, 2, 84, 4, 255 };
static u8 bass[16 * 16 + 1], runs[16 * 16 + 1];
static const ChipPart TUNE[] = { { bass, TRIANGLE, 120, 12 }, { runs, THIN, 34, 22 }, { LEAD, SQUARE, 48, 6 }, { DRUMS, NOISE, 22, 100 } };
static void write_tune(void) {
    static const u8 CHORDS[16][2] = { { 38, 3 }, { 36, 4 }, { 34, 4 }, { 33, 4 }, { 38, 3 }, { 36, 4 }, { 34, 4 }, { 33, 4 },
                                      { 38, 3 }, { 36, 4 }, { 34, 4 }, { 33, 4 }, { 38, 3 }, { 43, 3 }, { 33, 4 }, { 38, 3 } };
    static const u8 STEPS[] = { 0, 12, 0, 7, 0, 12, 7, 12 }, RUN[] = { 0, 1, 2, 3, 2, 1, 2, 1 };
    u8 *b = bass, *r = runs;
    for (int i = 0; i < 16; i++)
        for (int n = 0; n < 8; n++) {
            int k = RUN[n];
            *b++ = CHORDS[i][0] + STEPS[n], *b++ = 2;
            *r++ = CHORDS[i][0] + 24 + (k == 1 ? CHORDS[i][1] : k == 2 ? 7 : k == 3 ? 12 : 0), *r++ = 2;
        }
    *b = *r = 255;
}

/* ---- the game ---- */
static int part(int kind, int turn, int x, int y) { return SHAPES[kind][turn & 3] >> (15 - y * 4 - x) & 1; }
static int fits(int turn, int px, int py) {
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (part(G.kind, turn, x, y)) {
        int a = px + x, b = py + y;
        if (a < 0 || a >= WIDE || b >= TALL || (b >= 0 && G.cell[b][a])) return 0;
    }
    return 1;
}
static int draw_kind(void) {                                   /* all seven come up before any comes again */
    if (!G.bagged) for (; G.bagged < 7; G.bagged++) G.bag[G.bagged] = G.bagged;
    int i = ipod->random(G.bagged), k = G.bag[i];
    G.bag[i] = G.bag[--G.bagged];
    return k;
}
static void end_game(void) {
    G.over = 1, going = 0, new_best = G.score > settings.best;
    if (new_best) settings.best = G.score;
    ipod->save("settings", &settings, sizeof settings);
    beep(END);
}
static void new_piece(void) {
    G.kind = G.next[0], G.next[0] = G.next[1], G.next[1] = draw_kind();
    G.turn = 0, G.x = 3, G.y = G.kind ? 0 : -1;
    G.fall = G.rest = G.moves = 0;
    hurry_ok = 0;                                              /* Play has to be pressed again for each piece */
    if (!fits(0, G.x, G.y) && !fits(0, G.x, --G.y)) end_game();
}
static void new_game(void) {
    for (int i = 0; i < (int)sizeof G; i++) ((u8 *)&G)[i] = 0;
    G.level = G.first = settings.level;
    G.next[0] = draw_kind(), G.next[1] = draw_kind();
    new_piece();
    going = 1, turned = 0;
}
static int full(int y) { for (int x = 0; x < WIDE; x++) if (!G.cell[y][x]) return 0; return 1; }
static void land(void) {
    int rows = 0, above = 1;
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (part(G.kind, G.turn, x, y) && G.y + y >= 0) G.cell[G.y + y][G.x + x] = 1 + G.kind, above = 0;
    if (above) { end_game(); return; }
    for (int y = 0; y < TALL; y++) rows += full(y);
    if (rows) G.flash = FLASH, beep(rows == 4 ? FOUR : ROW);
    else beep(STICK), new_piece();
}
static void clear_rows(void) {
    static const short WORTH[] = { 0, 100, 300, 500, 800 };
    int rows = 0, to = TALL - 1, level;
    for (int y = TALL - 1; y >= 0; y--) {
        if (full(y)) { rows++; continue; }
        for (int x = 0; x < WIDE; x++) G.cell[to][x] = G.cell[y][x];
        to--;
    }
    for (; to >= 0; to--) for (int x = 0; x < WIDE; x++) G.cell[to][x] = 0;
    G.score += WORTH[rows] * (G.level + 1);
    G.lines += rows;
    level = G.lines / 10 > G.first ? G.lines / 10 : G.first;
    if (level > G.level) G.level = level, beep(LEVEL);
    new_piece();
}
static void moved(void) { if (G.rest && G.moves < MOVES) G.rest = 0, G.moves++; }
static void slide(int by) { if (fits(G.turn, G.x + by, G.y)) G.x += by, moved(); }
static void spin(int by) {
    static const signed char TRY[][2] = { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 0, -1 }, { -1, -1 }, { 1, -1 }, { -2, 0 }, { 2, 0 }, { 0, -2 } };    /* or make room */
    for (int i = 0; i < 9; i++) if (fits(G.turn + by, G.x + TRY[i][0], G.y + TRY[i][1])) {
        if (TRY[i][1] && G.moves >= MOVES) continue;
        G.turn = (G.turn + by) & 3, G.x += TRY[i][0], G.y += TRY[i][1];
        moved(), beep(SPIN);
        return;
    }
}
static void slam(void) {
    while (fits(G.turn, G.x, G.y + 1)) G.y++, G.score += 2;
    beep(SLAM);
    land();
}
static int step(int ms) {                                      /* whether anything looks different */
    int before = G.y, hurry, each;
    if (G.over) return 0;
    if (G.flash) { if ((G.flash -= ms) <= 0) G.flash = 0, clear_rows(); return 1; }
    hurry = ipod->held() >> PLAY & 1;
    if (!hurry) hurry_ok = 1;
    hurry &= hurry_ok;
    each = FALL[G.level < 15 ? G.level : 14];
    if (hurry && each > HURRY) each = HURRY;
    if (!fits(G.turn, G.x, G.y + 1)) {
        G.fall = 0, G.rest += ms;
        if (G.rest >= REST || hurry) { land(); return 1; }
        return 0;
    }
    G.rest = 0;
    for (G.fall += ms; G.fall >= each && fits(G.turn, G.x, G.y + 1); G.fall -= each) G.y++, G.score += hurry;
    return G.y != before;
}

/* ---- the app ---- */
static void open_list(void) { in_list = 1, row = 0; ipod->full_screen(0); }
static void start(void) {
    ipod->use_menu(1);
    ipod->take_buttons(1);
    ipod->load("settings", &settings, sizeof settings);
    write_tune();
    going = ipod->load("game", &G, sizeof G) && !G.over && G.kind < 7 && G.level >= 0;
    open_list();
}
static void tick(void) {
    int now = ipod->millis(), ms = now - last;
    last = now;
    in_headphones = settings.sound < 2 && ipod->sound(chip_fill);
    if (settings.sound == 2) ipod->sound(0);
    int play = !in_list && !settings.sound && !G.over;
    if (play != tune_on || (play && !chip_tune)) chip_play(play ? TUNE : 0, 4, 118), tune_on = play;
    if (!in_list && step(ms < 0 ? 0 : ms > 100 ? 100 : ms)) ipod->redraw();
}
static int button(int b) {
    if (in_list) {
        int what = row + !going;                               /* no Continue without a game */
        if (b == MENU) ipod->quit();
        if (b != SELECT) return 1;
        if (what < 2) {
            if (what) new_game();
            in_list = turned = 0;
            ipod->full_screen(1);
        } else {
            if (what == 2) settings.level = (settings.level + 1) % 10;
            else settings.sound = (settings.sound + 1) % 3;
            ipod->save("settings", &settings, sizeof settings);
        }
    } else if (b == MENU) open_list();
    else if (G.over) { if (b == SELECT) new_game(); }
    else if (!G.flash) {
        if (b == SELECT) spin(1);
        if (b == PREVIOUS) spin(-1);
        if (b == NEXT) slam();
    }
    ipod->redraw();
    return 1;
}
static void wheel(int n) {
    int each = in_list ? 6 : PER_COLUMN;
    if ((n > 0) != (turned > 0)) turned = 0;                   /* turning back counts from here */
    turned += n;
    for (; turned >= each || turned <= -each; turned += turned > 0 ? -each : each) {
        int by = turned > 0 ? 1 : -1;
        if (in_list) { if (row + by >= 0 && row + by < 3 + going) row += by, ipod->click(); }
        else if (!G.over && !G.flash) slide(by);
        ipod->redraw();
    }
}
static void stop(void) {
    if (G.flash) G.flash = 0, clear_rows();
    ipod->save("game", &G, sizeof G);
}

/* ---- drawing: 0 is white and 3 black, as in the buffer ---- */
static void box(int x, int y, int w, int h, int shade) {
    for (int j = y < 0 ? 0 : y; j < y + h && j < FULL_H; j++)
        for (int i = x; i < x + w; i++) {
            int at = 6 - (i & 3) * 2;
            u8 *b = &picture[j * ROW_BYTES + (i >> 2)];
            *b = (*b & ~(3 << at)) | shade << at;
        }
}
static void block(int x, int y, int kind) {                    /* a landed one */
    static const u8 INSIDE[7] = { 0, 1, 2, 1, 2, 0, 3 }, HEART[7] = { 3, 0, 0, 1, 2, 0, 3 };
    box(x, y, CELL - 1, CELL - 1, 3);
    box(x + 1, y + 1, CELL - 3, CELL - 3, INSIDE[kind]);
    box(x + 2, y + 2, CELL - 5, CELL - 5, HEART[kind]);
}
static void piece(int kind, int turn, int px, int py, int ghost) {
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) if (part(kind, turn, x, y)) {
        int a = px + x * CELL, b = py + y * CELL;
        if (b < 0) continue;
        box(a, b, CELL - 1, CELL - 1, ghost ? 1 : 3);
        if (ghost) box(a + 1, b + 1, CELL - 3, CELL - 3, 0);
    }
}
static void number(const char *name, int n, int y) {
    char s[12];
    ipod->text(name, NAMES_X, y, FONT_TINY, CENTER, BLACK);
    ipod->format(s, "%d", n);
    ipod->text(s, NAMES_X, y + 10, FONT_SMALL, CENTER, BLACK);
}
static void draw(void) {
    char s[24];
    if (in_list) {
        static const char *const names[] = { "Continue", "New Game", "Start Level", "Sound" };
        for (int i = 0; i < 3 + going; i++) {
            int what = i + !going, y = i * 18, ink = i == row ? WHITE : BLACK;
            if (i == row) ipod->fill(0, y, SCREEN_W, 18, BLACK);
            ipod->text(names[what], 6, y + 1, FONT_MENU, LEFT, ink);
            if (what == 1 && settings.best) ipod->format(s, "%d", settings.best);
            else if (what == 2) ipod->format(s, "%d", settings.level + 1);
            else if (what == 3) ipod->format(s, settings.sound == 0 ? "All" : settings.sound == 1 ? "No Music" : "Off");
            else continue;
            ipod->text(s, SCREEN_W - 6, y + 1, FONT_MENU, RIGHT, ink);
        }
        return;
    }
    for (int i = 0; i < (int)sizeof picture; i++) picture[i] = 0;
    box(LEFT_X - 3, 0, 2, FULL_H, 3), box(LEFT_X + WIDE * CELL, 0, 2, FULL_H, 3);
    box(LEFT_X - 3, TOP_Y + TALL * CELL, WIDE * CELL + 5, 1, 3);
    for (int y = 0; y < TALL; y++) {
        int going_row = G.flash && full(y);
        if (going_row) {                                       /* closes from both ends */
            int w = WIDE * CELL * G.flash / FLASH;
            box(LEFT_X + (WIDE * CELL - w) / 2, TOP_Y + y * CELL, w, CELL - 1, 3);
        } else for (int x = 0; x < WIDE; x++) if (G.cell[y][x]) block(LEFT_X + x * CELL, TOP_Y + y * CELL, G.cell[y][x] - 1);
    }
    if (!G.flash && !G.over) {
        int y = G.y;
        while (fits(G.turn, G.x, y + 1)) y++;
        piece(G.kind, G.turn, LEFT_X + G.x * CELL, TOP_Y + y * CELL, 1);
        piece(G.kind, G.turn, LEFT_X + G.x * CELL, TOP_Y + G.y * CELL, 0);
    }
    for (int i = 0; i < 2; i++) {
        int k = G.next[i], w = k == 0 ? 4 : k == 1 ? 2 : 3;
        piece(k, 0, NEXT_X - w * CELL / 2 - (k == 1 ? CELL : 0), 20 + i * 24 - (k == 0 ? 4 : 0), 0);
    }
    ipod->screen(picture);
    ipod->text("Next", NEXT_X, 4, FONT_TINY, CENTER, BLACK);
    number("Score", G.score, 4);
    number("Level", G.level + 1, 4 + APART);
    number("Lines", G.lines, 4 + 2 * APART);
    if (G.over) {
        ipod->fill(SCREEN_W / 2 - 60, FULL_H / 2 - 22, 120, 44, BLACK), ipod->fill(SCREEN_W / 2 - 58, FULL_H / 2 - 20, 116, 40, WHITE);
        ipod->text("Game Over", SCREEN_W / 2, FULL_H / 2 - 18, FONT_MENU, CENTER, BLACK);
        ipod->format(s, new_best ? "New best: %d" : "%d points", G.score);
        ipod->text(s, SCREEN_W / 2, FULL_H / 2 + 1, FONT_SMALL, CENTER, BLACK);
    }
}
APP(start, draw, tick, button, wheel, stop);
