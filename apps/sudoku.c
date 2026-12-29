/* Sudoku. The wheel moves between the squares you can fill in, and previous and next go up
 * and down a row. Select picks a number with the wheel; play does the same with small notes.
 * Menu goes back a step, and keeps the game.
 *
 * Puzzles are made on the iPod: fill a grid, then keep taking numbers away while the rest can
 * still be worked out by reasoning alone. That proves there is only one answer. */
#include "ipod.h"

enum { EASY, MEDIUM, HARD };
enum { LISTING, MAKING, BOARD, PICKING, SOLVED };
enum { NOTCH = 6, CLEAR = 10, ALL = 0x1ff };

typedef struct {
    u8 given[81], cell[81];
    u16 notes[81];              /* bit 0 is 1 */
    int seconds, level, going;
} Game;

static Game game;
static int best[3];             /* seconds; 0 is none yet */
static int state, row, at, pick, noting, wheel_left, dirty;
static u32 then, touched, part;
static char line[24];
static const char *const LEVELS[] = { "Easy", "Medium", "Hard" };

/* ---- which squares share a row, column or box ---- */
static u8 unit[27][9], in[81][3];

static void find_units(void) {
    for (int r = 0, i = 0; r < 9; r++)
        for (int c = 0; c < 9; c++, i++) {
            int b = r / 3 * 3 + c / 3;
            unit[in[i][0] = r][c] = i;
            unit[in[i][1] = 9 + c][r] = i;
            unit[in[i][2] = 18 + b][r % 3 * 3 + c % 3] = i;
        }
}
static int together(int a, int b) {
    return in[a][0] == in[b][0] || in[a][1] == in[b][1] || in[a][2] == in[b][2];
}
static int one(u32 set) { return set && !(set & (set - 1)); }

/* ---- solving the way a person does ---- */
static u16 can[81];
static int unsolved;

static void put(int i, u32 bit) {
    can[i] = 0;
    unsolved--;
    for (int k = 0; k < 3; k++)
        for (int j = 0; j < 9; j++)
            can[unit[in[i][k]][j]] &= ~bit;
}

/* a number with only one place left in a row, column or box */
static int only_place(void) {
    int did = 0;
    for (int u = 0; u < 27; u++) {
        u32 once = 0, more = 0;
        for (int j = 0; j < 9; j++) {
            u32 c = can[unit[u][j]];
            more |= once & c;
            once |= c;
        }
        once &= ~more;
        for (int j = 0; once && j < 9; j++) {
            u32 c = can[unit[u][j]] & once;
            if (one(c)) {
                put(unit[u][j], c);
                once &= ~c;
                did = 1;
            }
        }
    }
    return did;
}

/* a square with only one number left */
static int only_number(void) {
    int did = 0;
    for (int i = 0; i < 81; i++)
        if (one(can[i])) {
            put(i, can[i]);
            did = 1;
        }
    return did;
}

/* a number confined to where two units meet can't be elsewhere in either */
static int confined(void) {
    int did = 0;
    for (int u = 0; u < 27; u++)
        for (int v = u < 18 ? 18 : 0; v < (u < 18 ? 27 : 18); v++) {
            u32 both = 0, rest = 0;
            for (int j = 0; j < 9; j++) {
                int i = unit[u][j];
                if (in[i][v < 9 ? 0 : v < 18 ? 1 : 2] == v)
                    both |= can[i];
                else
                    rest |= can[i];
            }
            both &= ~rest;
            for (int j = 0; both && j < 9; j++) {
                int i = unit[v][j];
                if (in[i][u < 9 ? 0 : u < 18 ? 1 : 2] != u && can[i] & both) {
                    can[i] &= ~both;
                    did = 1;
                }
            }
        }
    return did;
}

/* two squares with the same two numbers use them up */
static int pairs(void) {
    int did = 0;
    for (int u = 0; u < 27; u++)
        for (int a = 0; a < 8; a++) {
            u32 c = can[unit[u][a]];
            if (!c || !one(c & (c - 1)))
                continue;
            for (int b = a + 1; b < 9; b++)
                if (can[unit[u][b]] == c)
                    for (int j = 0; j < 9; j++)
                        if (j != a && j != b && can[unit[u][j]] & c) {
                            can[unit[u][j]] &= ~c;
                            did = 1;
                        }
        }
    return did;
}

static int solvable(const u8 *g, int level) {
    unsolved = 81;
    for (int i = 0; i < 81; i++)
        can[i] = ALL;
    for (int i = 0; i < 81; i++)
        if (g[i])
            put(i, 1 << (g[i] - 1));
    while (unsolved)
        if (!only_place() && !(level >= MEDIUM && only_number()) &&
            !(level >= HARD && (confined() || pairs())))
            return 0;
    return 1;
}

/* ---- making a puzzle, a little at a time so the iPod stays responsive ---- */
static u8 making[81], order[81];
static int make_level, make_step, tries;

static int fill_grid(void) {
    static u16 left[81], used[27];
    int i = 0, steps = 0;
    for (int u = 0; u < 27; u++)
        used[u] = 0;
    left[0] = ALL;
    while (i < 81) {
        if (++steps > 4000)
            return 0;
        if (!left[i]) {                    /* nothing fits: go back and try another */
            i--;
            u32 bit = 1 << (making[i] - 1);
            for (int k = 0; k < 3; k++)
                used[in[i][k]] &= ~bit;
            continue;
        }
        int d = ipod->random(9);
        while (!(left[i] >> d & 1))
            d = d == 8 ? 0 : d + 1;
        left[i] &= ~(1 << d);
        making[i] = d + 1;
        for (int k = 0; k < 3; k++)
            used[in[i][k]] |= 1 << d;
        if (++i < 81)
            left[i] = ALL & ~(used[in[i][0]] | used[in[i][1]] | used[in[i][2]]);
    }
    return 1;
}

static int givens(const u8 *g) {
    int n = 0;
    for (int i = 0; i < 81; i++)
        n += !!g[i];
    return n;
}

/* 1 when the puzzle is finished */
static int make_more(void) {
    static const u8 ENOUGH[] = { 38, 32, 28 };
    int steps = make_level == HARD ? 81 : 41;
    if (!make_step) {
        if (!fill_grid())
            return 0;
        for (int i = 0; i < steps; i++) {
            int j = ipod->random(i + 1);
            order[i] = order[j];
            order[j] = i;
        }
    }
    /* each level should need reasoning that the one below doesn't have */
    int enough = givens(making) <= ENOUGH[make_level] &&
                 (!make_level || !solvable(making, make_level - 1));
    if (make_step < steps && !enough) {
        /* take two away, opposite each other, unless that leaves too little; one if it's hard */
        int i = order[make_step++], o = make_level == HARD ? i : 80 - i, a = making[i], b = making[o];
        making[i] = making[o] = 0;
        if (!solvable(making, make_level)) {
            making[i] = a;
            making[o] = b;
        }
        return 0;
    }
    make_step = 0;
    return enough || ++tries == 30;
}

/* ---- the game ---- */
static void save(void) {
    ipod->save("game", &game, sizeof game);
    dirty = 0;
}

static void clock_text(char *out, int s) {
    if (s > 5999)
        s = 5999;
    ipod->format(out, "%d:%02d", s / 60, s % 60);
}

static void show_title(void) {
    char right[12] = "";
#ifndef MINI
    if (state >= BOARD)
        clock_text(right, game.seconds);
#endif
    ipod->title("Sudoku", right);
}

static void go(int to) {
#ifdef MINI                              /* the board needs the rows of the title bar */
    if ((to >= BOARD) != (state >= BOARD))
        ipod->full_screen(to >= BOARD);
#endif
    state = to;
    wheel_left = 0;
    show_title();
    ipod->redraw();
}

static void open_list(void) {
    if (dirty)
        save();
    row = 0;
    go(LISTING);
}

static int clash(int i) {
    if (game.cell[i])
        for (int k = 0; k < 3; k++)
            for (int j = 0; j < 9; j++) {
                int o = unit[in[i][k]][j];
                if (o != i && game.cell[o] == game.cell[i])
                    return 1;
            }
    return 0;
}

static void begin(void) {
    for (int i = 0; i < 81; i++) {
        game.given[i] = game.cell[i] = making[i];
        game.notes[i] = 0;
    }
    game.seconds = part = 0;
    game.level = make_level;
    game.going = dirty = 1;
    for (at = 0; game.given[at]; at++)
        ;
    go(BOARD);
}

static void check_solved(void) {
    for (int i = 0; i < 81; i++)
        if (!game.cell[i] || clash(i))
            return;
    game.going = 0;
    int *b = &best[game.level];
    if (!*b || game.seconds < *b) {
        *b = game.seconds;
        ipod->save("best", best, sizeof best);
    }
    save();
    go(SOLVED);
    static const u16 TUNE[] = { 523, 659, 784, 1047 };
    for (int i = 0; i < 4; i++)
        ipod->tone(TUNE[i], i == 3 ? 300 : 110);
}

static void open_picker(int notes) {
    noting = notes;
    if (notes && game.cell[at])         /* notes are for empty squares */
        return;
    if (!notes && game.cell[at])
        pick = game.cell[at];
    if (!pick || pick == CLEAR)
        pick = 1;
    go(PICKING);
}

static void place(void) {
    dirty = 1;
    if (noting) {
        if (pick == CLEAR)
            game.notes[at] = 0;
        else
            game.notes[at] ^= 1 << (pick - 1);
        ipod->redraw();
        return;
    }
    if (pick == CLEAR) {
        game.cell[at] = 0;
    } else {
        game.cell[at] = pick;
        game.notes[at] = 0;
        for (int i = 0; i < 81; i++)
            if (together(i, at))
                game.notes[i] &= ~(1 << (pick - 1));
    }
    go(BOARD);
    check_solved();
}

/* ---- what the iPod calls ---- */
static void start(void) {
    find_units();
    ipod->use_menu(1);
    ipod->take_buttons(1);
    ipod->load("best", best, sizeof best);
    ipod->load("game", &game, sizeof game);
    then = ipod->millis();
    go(LISTING);
}

static void stop(void) {
    if (dirty)
        save();
}

static void tick(void) {
    u32 now = ipod->millis(), ms = now - then;
    then = now;
    if (state == MAKING) {
        /* as much as fits before the next tick is due */
        while (ipod->millis() - now < 15)
            if (make_more()) {
                begin();
                touched = now;
                return;
            }
        return;
    }
    if (state != BOARD && state != PICKING)
        return;
    if (now - touched > 60000) {        /* gone for a while: stop the clock, and keep the game */
        if (dirty)
            save();
        return;
    }
    part += ms < 1000 ? ms : 0;
    if (part >= 1000) {
        part -= 1000;
        game.seconds++;
        show_title();
#ifdef MINI
        ipod->redraw();
#endif
    }
}

static int rows(void) { return 3 + !!game.going; }

static void move(int step) {
    do
        at = (at + step + 81) % 81;
    while (game.given[at]);
}

static void wheel(int n) {
    touched = then;
    wheel_left += n;
    int was = state == LISTING ? row : state == PICKING ? pick : at;
    for (int d; (d = wheel_left >= NOTCH ? 1 : wheel_left <= -NOTCH ? -1 : 0); wheel_left -= d * NOTCH) {
        if (state == LISTING)
            row += row + d >= 0 && row + d < rows() ? d : 0;
        else if (state == PICKING)
            pick = pick + d < 1 ? CLEAR : pick + d > CLEAR ? 1 : pick + d;
        else if (state == BOARD)
            move(d);
    }
    if (was != (state == LISTING ? row : state == PICKING ? pick : at)) {
        if (state != BOARD)
            ipod->click();
        ipod->redraw();
    }
}

/* the nearest square to fill in, a row or more up or down */
static void jump(int d) {
    int c = in[at][1] - 9, r = in[at][0];
    for (int n = 1; n < 9; n++) {
        int to = (r + d * n + 9) % 9;
        for (int k = 0; k < 9; k++) {
            int left = c - k, right = c + k;
            if (left >= 0 && !game.given[to * 9 + left]) {
                at = to * 9 + left;
                return;
            }
            if (right < 9 && !game.given[to * 9 + right]) {
                at = to * 9 + right;
                return;
            }
        }
    }
}

static int button(int b) {
    touched = then;
    switch (state) {
    case LISTING:
        if (b == MENU) {
            ipod->quit();
        } else if (b == SELECT) {
            if (game.going && !row) {
                for (at = 0; at < 80 && game.cell[at]; at++)
                    ;
                if (game.cell[at])          /* full, so something in it is wrong */
                    move(1);
                go(BOARD);
            } else {
                make_level = row - !!game.going;
                make_step = tries = 0;
                go(MAKING);
            }
        } else {
            return 0;
        }
        return 1;
    case MAKING:
        if (b == MENU)
            open_list();
        return 1;
    case BOARD:
        if (b == MENU)
            open_list();
        else if (b == SELECT || b == PLAY)
            open_picker(b == PLAY);
        else
            jump(b == NEXT ? 1 : -1);
        break;
    case PICKING:
        if (b == MENU)
            go(BOARD);
        else if (b == SELECT)
            place();
        else if (b == PLAY && !game.cell[at])
            noting = !noting;
        break;
    case SOLVED:
        if (b == MENU || b == SELECT)
            open_list();
        break;
    }
    ipod->redraw();
    return 1;
}

/* ---- drawing ---- */
#ifdef MINI
enum { SIDE_X = 108, SIDE_MIDDLE = 122, NUMBER_W = 10, NUMBER_H = 12, NUMBERS_Y = 15, CLEAR_Y = 54, MODE_Y = 70, LEVEL_Y = 97, MINI_SIDE = 1, SIDE_FONT = FONT_TINY };
#else
enum { SIDE_X = 110, SIDE_MIDDLE = 133, NUMBER_W = 15, NUMBER_H = 15, NUMBERS_Y = 2, CLEAR_Y = 51, MODE_Y = 72, LEVEL_Y = 92, MINI_SIDE = 0, SIDE_FONT = FONT_SMALL };
#endif
static const u8 DIGITS[9][7] = {          /* 5 by 7 */
    { 0x20, 0x60, 0x20, 0x20, 0x20, 0x20, 0x70 }, { 0x70, 0x88, 0x08, 0x10, 0x20, 0x40, 0xf8 },
    { 0x70, 0x88, 0x08, 0x30, 0x08, 0x88, 0x70 }, { 0x10, 0x30, 0x50, 0x90, 0xf8, 0x10, 0x10 },
    { 0xf8, 0x80, 0xf0, 0x08, 0x08, 0x88, 0x70 }, { 0x30, 0x40, 0x80, 0xf0, 0x88, 0x88, 0x70 },
    { 0xf8, 0x08, 0x10, 0x10, 0x20, 0x20, 0x20 }, { 0x70, 0x88, 0x88, 0x70, 0x88, 0x88, 0x70 },
    { 0x70, 0x88, 0x88, 0x78, 0x08, 0x10, 0x60 },
};
static void digit(int d, int x, int y, int bold, int shade) {
    ipod->image(DIGITS[d - 1], x, y, 5, 7, shade);
    if (bold)
        ipod->image(DIGITS[d - 1], x + 1, y, 5, 7, shade);
}

static int place_of(int n) { return 3 + n * 11 + n / 3; }     /* 10 pixels, then a line */

static void draw_square(int i, int shown) {
    int x = place_of(in[i][1] - 9), y = place_of(in[i][0]), d = game.cell[i];
    int here = i == at && state != SOLVED, back = WHITE, front = BLACK;
    if (here)
        back = BLACK, front = WHITE;
    else if (clash(i))
        back = DARK, front = WHITE;
    else if (d && d == shown)
        back = LIGHT;
    if (back != WHITE)
        ipod->fill(x, y, 10, 10, back);
    if (d) {
        digit(d, x + 2, y + 2, game.given[i], front);
        return;
    }
    for (int n = 0; n < 9; n++)           /* notes: a dot where a phone has the number */
        if (game.notes[i] >> n & 1)
            ipod->fill(x + 1 + n % 3 * 3, y + 1 + n / 3 * 3, 2, 2, front);
}

static void draw_board(void) {
    int shown = state == PICKING ? pick : state == BOARD ? game.cell[at] : 0;
    int count[10] = { 0 };
    ipod->fill(1, 1, 105, 105, BLACK);
    for (int b = 0; b < 9; b++)
        ipod->fill(3 + b % 3 * 34, 3 + b / 3 * 34, 32, 32, WHITE);
    for (int n = 0; n < 9; n++)
        if (n % 3 != 2) {
            ipod->fill(place_of(n) + 10, 3, 1, 101, LIGHT);
            ipod->fill(3, place_of(n) + 10, 101, 1, LIGHT);
        }
    for (int b = 0; b < 2; b++) {
        ipod->fill(35 + b * 34, 1, 2, 105, BLACK);
        ipod->fill(1, 35 + b * 34, 105, 2, BLACK);
    }
    for (int i = 0; i < 81; i++) {
        draw_square(i, shown);
        count[game.cell[i]]++;
    }

#ifdef MINI                              /* there's no title bar to show it */
    clock_text(line, state == SOLVED ? best[game.level] : game.seconds);
    ipod->text(line, SIDE_MIDDLE, state == SOLVED ? 76 : 85, FONT_TINY, CENTER, BLACK);
    if (state == SOLVED) {
        ipod->text("Solved", SIDE_MIDDLE, 18, FONT_SMALL, CENTER, BLACK);
        clock_text(line, game.seconds);
        ipod->text(line, SIDE_MIDDLE, 36, FONT_SMALL, CENTER, BLACK);
        ipod->text("Best", SIDE_MIDDLE, 64, FONT_TINY, CENTER, BLACK);
        ipod->text(LEVELS[game.level], SIDE_MIDDLE, LEVEL_Y, FONT_TINY, CENTER, DARK);
        return;
    }
#endif
    if (state == SOLVED) {
        ipod->text("Solved!", 133, 14, FONT_MENU, CENTER, BLACK);
        clock_text(line, game.seconds);
        ipod->text(line, 133, 34, FONT_BIG, CENTER, BLACK);
        ipod->text(LEVELS[game.level], 133, 60, FONT_SMALL, CENTER, BLACK);
        if (best[game.level] == game.seconds) {
            ipod->text("Best yet", 133, 76, FONT_SMALL, CENTER, BLACK);
        } else {
            char t[12];
            clock_text(t, best[game.level]);
            ipod->format(line, "Best %s", t);
            ipod->text(line, 133, 76, FONT_SMALL, CENTER, BLACK);
        }
        return;
    }
    /* the numbers: the ones all placed are grey, and while noting, noted ones are boxed */
    for (int n = 1; n <= 9; n++) {
        int x = SIDE_X + (n - 1) % 3 * (NUMBER_W + !MINI_SIDE), y = NUMBERS_Y + (n - 1) / 3 * (NUMBER_H + 1);
        int on = state == PICKING && n == pick;
        int noted = state == PICKING && noting && game.notes[at] >> (n - 1) & 1;
        if (on || noted)
            ipod->fill(x, y, NUMBER_W, NUMBER_H, BLACK);
        if (noted)
            ipod->fill(x + (on ? 2 : 1), y + (on ? 2 : 1), NUMBER_W - (on ? 4 : 2), NUMBER_H - (on ? 4 : 2), WHITE);
        digit(n, x + NUMBER_W / 2 - 2, y + NUMBER_H / 2 - 3, 1, on && !noted ? WHITE : count[n] >= 9 ? LIGHT : BLACK);
    }
    if (state == PICKING) {
        if (pick == CLEAR)
            ipod->fill(SIDE_X, CLEAR_Y, 3 * NUMBER_W + 2 * !MINI_SIDE, 15, BLACK);
        ipod->text("Clear", SIDE_MIDDLE, CLEAR_Y + 1, FONT_SMALL, CENTER, pick == CLEAR ? WHITE : BLACK);
        ipod->text(noting ? "Notes" : MINI_SIDE ? "Digit" : "Number", SIDE_MIDDLE, MODE_Y, SIDE_FONT, CENTER, BLACK);
    }
    ipod->text(LEVELS[game.level], SIDE_MIDDLE, LEVEL_Y, SIDE_FONT, CENTER, DARK);
}

static void draw_list(void) {
    for (int i = 0; i < rows(); i++) {
        int y = 1 + i * 18, shade = i == row ? WHITE : BLACK, level = i - !!game.going, time;
        if (i == row)
            ipod->fill(0, y, SCREEN_W, 18, BLACK);
        ipod->text(level < 0 ? "Continue" : LEVELS[level], 6, y + 1, FONT_MENU, LEFT, shade);
        time = level < 0 ? game.seconds : best[level];
        if (time) {
            clock_text(line, time);
            ipod->text(line, SCREEN_W - 6, y + 1, FONT_MENU, RIGHT, shade);
        }
    }
}

static void draw(void) {
    if (state == LISTING)
        draw_list();
    else if (state == MAKING)
        ipod->text("Making a puzzle...", SCREEN_W / 2, SCREEN_H / 2 - 9, FONT_MENU, CENTER, BLACK);
    else
        draw_board();
}

APP(.start = start, .draw = draw, .tick = tick, .button = button, .wheel = wheel, .stop = stop);
