/* MAC-MAN. A laptop clears a maze of dots, hunted by three spooky iPods.
 *
 * Next and previous turn right and left at the next opening on that side; at a wall the
 * laptop stops until it's told. Select turns it round. A battery overloads the iPods: their
 * screens go dark and they stumble about for a while, and a dark one can be bumped back
 * to the start. Every
 * level is a new maze. */
#include "ipod.h"

#ifdef MINI                                 /* cells of 12 by 12 leave the players a pixel shorter */
enum { W = 11, H = 7, CW = 12, CH = 12, X0 = 2, Y0 = 1, PODS = 3, POD_H = 10 };
#else
enum { W = 13, H = 8, CW = 12, CH = 13, X0 = 1, Y0 = 1, PODS = 3, POD_H = 11 };
#endif
enum { READY, PLAYING, CAUGHT, CLEARED, OVER };
enum { CELL = 12000 };                      /* how far it is from one cell to the next */
enum { DOT = 1, BATTERY };

/* A mover is p of the way from cell x, y to the next one in its direction */
typedef struct { int x, y, dir, p, moving; } Mover;
static Mover mac, pods[PODS];
static u32 wait_until[PODS];                /* when each one sets off */
static u8 recovered[PODS];                  /* bumped since the last battery, so lit again */
static u8 right[H][W], below[H][W];         /* is there a wall on that side of the cell? */
static u8 food[H][W];
static int pods_out;                        /* two on level 1, then three */
static int state, level, lives, score, best, left, turn, bump_bonus;
static u32 now, then, since, dark_until, drawn;

static const int DX[4] = { 0, 1, 0, -1 }, DY[4] = { -1, 0, 1, 0 };   /* up, right, down, left */

/* ---- the maze ---- */
static int open_to(int x, int y, int d) {
    d &= 3;
    if (d == 0) return y > 0 && !below[y - 1][x];
    if (d == 1) return x < W - 1 && !right[y][x];
    if (d == 2) return y < H - 1 && !below[y][x];
    return x > 0 && !right[y][x - 1];
}

static void set_wall(int x, int y, int d, int on) {
    if (d == 0) below[y - 1][x] = on;
    if (d == 1) right[y][x] = on;
    if (d == 2) below[y][x] = on;
    if (d == 3) right[y][x - 1] = on;
}

/* both halves at once, so the maze is symmetrical */
static void knock(int x, int y, int d) {
    set_wall(x, y, d, 0);
    set_wall(W - 1 - x, y, d & 1 ? 4 - d : d, 0);
}

static int inside(int x, int y, int wide) { return x >= 0 && y >= 0 && x < wide && y < H; }

static int exits(int x, int y) {
    return open_to(x, y, 0) + open_to(x, y, 1) + open_to(x, y, 2) + open_to(x, y, 3);
}

static void make_maze(void) {
    enum { HALF = W / 2 + 1 };
    static u8 seen[H][HALF], path[H * HALF];
    int n = 1, x, y;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            right[y][x] = below[y][x] = 1;
            if (x < HALF)
                seen[y][x] = 0;
        }
    path[0] = 0;
    seen[0][0] = 1;
    while (n) {                             /* wander, backing up when stuck */
        x = path[n - 1] % HALF;
        y = path[n - 1] / HALF;
        int d = ipod->random(4), k = 0;
        while (k < 4 && (!inside(x + DX[d], y + DY[d], HALF) || seen[y + DY[d]][x + DX[d]])) {
            d = (d + 1) & 3;
            k++;
        }
        if (k == 4) {
            n--;
            continue;
        }
        knock(x, y, d);
        x += DX[d];
        y += DY[d];
        seen[y][x] = 1;
        path[n++] = y * HALF + x;
    }
    /* no dead ends, and a few more ways round */
    for (y = 0; y < H; y++)
        for (x = 0; x < HALF; x++)
            while (exits(x, y) < 2) {
                int d = ipod->random(4);
                if (inside(x + DX[d], y + DY[d], HALF))
                    knock(x, y, d);
            }
    for (n = 0; n < 5; n++) {
        x = ipod->random(HALF);
        y = ipod->random(H);
        int d = ipod->random(4);
        if (inside(x + DX[d], y + DY[d], HALF))
            knock(x, y, d);
    }
}

/* ---- the game ---- */
static void show_score(void) {
    char a[24], b[12];
    ipod->format(a, "Best %d", best);
    ipod->format(b, "%d", score);
    ipod->title(best ? a : "MAC-MAN", b);
}

static void take_places(void) {
    mac = (Mover){ W / 2, H - 1, 1, 0, 0 };
    turn = 0;
    dark_until = now;
    for (int i = 0; i < pods_out; i++) {
        pods[i] = (Mover){ W / 2 - 1 + i, 1, 1, 0, 0 };
        wait_until[i] = now + 1000 + 1500 * i;
    }
}

static void new_level(void) {
    pods_out = level > 1 ? PODS : PODS - 1;
    make_maze();
    left = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            food[y][x] = DOT;
            left++;
        }
    food[H - 1][W / 2] = 0;                 /* the laptop is standing there */
    left--;
    food[1][0] = food[1][W - 1] = food[H - 2][0] = food[H - 2][W - 1] = BATTERY;
    take_places();
}

static void enter(int s) {
    state = s;
    since = now;
    ipod->redraw();
}

static void new_game(void) {
    level = 1;
    lives = 3;
    score = 0;
    new_level();
    show_score();
}

static void eat(void) {
    int f = food[mac.y][mac.x];
    if (!f)
        return;
    food[mac.y][mac.x] = 0;
    left--;
    if (f == BATTERY) {
        int dark = 8500 - 500 * level;
        dark_until = now + (dark < 3000 ? 3000 : dark);
        bump_bonus = 10;
        for (int i = 0; i < pods_out; i++)
            recovered[i] = 0;
        score += 5;
        ipod->tone(500, 60);
        ipod->tone(750, 60);
        ipod->tone(1000, 90);
    } else {
        score++;
        ipod->tone(left & 1 ? 1300 : 1100, 12);
    }
    show_score();
    if (!left)
        enter(CLEARED);
}

/* The laptop is exactly in a cell: which way now? */
static void steer(void) {
    if (turn && open_to(mac.x, mac.y, mac.dir + turn)) {
        mac.dir = (mac.dir + turn) & 3;
        turn = 0;
    }
    mac.moving = open_to(mac.x, mac.y, mac.dir);
}

/* Is this one's screen dark? */
static int is_dark(int i) { return (int)(dark_until - now) > 0 && !recovered[i]; }

static int far(int x, int y, int tx, int ty) {
    return (x > tx ? x - tx : tx - x) + (y > ty ? y - ty : ty - y);
}

/* One goes for the laptop, one for where it is heading, and one keeps losing interest */
static void prowl(int i) {
    Mover *q = &pods[i];
    int tx = mac.x, ty = mac.y, choice = -1, nearest = 1000;
    if (i == 1) {
        tx += 3 * DX[mac.dir];
        ty += 3 * DY[mac.dir];
    }
    /* now and then they all wander off for a while, and in the dark they
     * can't see where they're going */
    int bored = is_dark(i) || (now - since) % 16000 > 11000 || ipod->random(100) < (i == 2 ? 60 : 35);
    for (int k = 0, d = ipod->random(4); k < 4; k++, d = (d + 1) & 3) {
        if (!open_to(q->x, q->y, d) || (q->moving && d == ((q->dir + 2) & 3)))
            continue;                       /* they don't turn round */
        int f = bored ? 0 : far(q->x + DX[d], q->y + DY[d], tx, ty);
        if (f < nearest) {
            nearest = f;
            choice = d;
        }
    }
    if (choice >= 0) {
        q->dir = choice;
        q->moving = 1;
    }
}

/* Moves one along; returns 1 when it reaches a cell */
static int walk(Mover *a, int distance) {
    a->p += distance;
    if (a->p < CELL)
        return 0;
    a->p -= CELL;
    a->x += DX[a->dir];
    a->y += DY[a->dir];
    return 1;
}

static int px(const Mover *a) { return X0 + a->x * CW + DX[a->dir] * (a->p * CW / CELL); }
static int py(const Mover *a) { return Y0 + a->y * CH + DY[a->dir] * (a->p * CH / CELL); }

static void meet(int i) {
    int dx = px(&pods[i]) - px(&mac), dy = py(&pods[i]) - py(&mac);
    if (dx < -6 || dx > 6 || dy < -6 || dy > 6)
        return;
    if (is_dark(i) && now >= wait_until[i]) {
        score += bump_bonus;                 /* bumped: back to the start, after a rest */
        bump_bonus *= 2;
        pods[i] = (Mover){ W / 2, 1, 1, 0, 0 };
        wait_until[i] = now + 2500;
        recovered[i] = 1;
        ipod->tone(1500, 50);
        ipod->tone(2000, 80);
        show_score();
    } else if (!is_dark(i)) {
        lives--;
        ipod->tone(600, 120);
        ipod->tone(450, 120);
        ipod->tone(300, 250);
        enter(CAUGHT);
    }
}

static void play(int ms) {
    if (!mac.moving)
        steer();
    if (mac.moving && walk(&mac, ms * 60)) {     /* a cell in 200 ms */
        eat();
        if (state != PLAYING)
            return;
        steer();
        if (!mac.moving)
            mac.p = 0;
    }
    int pace = 29 + 4 * level;
    for (int i = 0; i < pods_out && state == PLAYING; i++) {
        if (now >= wait_until[i]) {
            int dark = is_dark(i);
            if (!pods[i].moving)
                prowl(i);
            if (pods[i].moving && walk(&pods[i], ms * (dark ? 18 : pace > 58 ? 58 : pace)))
                prowl(i);
        }
        meet(i);
    }
}

static void tick(void) {
    now = ipod->millis();
    int ms = now - then;
    then = now;
    if (state == PLAYING) {
        play(ms > 60 ? 60 : ms);            /* never jump far, whatever held us up */
        if (now - drawn >= 50) {
            drawn = now;
            ipod->redraw();
        }
    } else if (state == CAUGHT && now - since > 1300) {
        if (lives) {
            take_places();
            enter(READY);
        } else {
            if (score > best) {
                best = score;
                ipod->save("best", &best, sizeof best);
                show_score();
            }
            enter(OVER);
        }
    } else if (state == CLEARED && now - since > 1300) {
        level++;
        new_level();
        enter(READY);
    }
}

static void turn_round(void) {
    if (mac.p) {
        mac.x += DX[mac.dir];
        mac.y += DY[mac.dir];
        mac.p = CELL - mac.p;
    } else {
        mac.moving = 0;                     /* there may be a wall behind it */
    }
    mac.dir ^= 2;
    turn = 0;
}

static int button(int b) {
    now = ipod->millis();
    if (b == PREVIOUS || b == NEXT) {
        if (state != PLAYING)
            return 1;
        turn = b == NEXT ? 1 : -1;
        /* forgive a press that comes just after the opening */
        if (mac.p && mac.p < CELL / 3 && open_to(mac.x, mac.y, mac.dir + turn)) {
            mac.p = 0;
            steer();
        }
        return 1;
    }
    if (b != SELECT)
        return 0;
    if (state == PLAYING) {
        turn_round();
    } else if (state == READY || (state == OVER && now - since > 700)) {
        if (state == OVER)
            new_game();
        take_places();
        enter(PLAYING);
    }
    return 1;
}

static void start(void) {
    ipod->take_buttons(1);
    ipod->load("best", &best, sizeof best);
    new_game();
}

/* ---- drawing ---- */
/* 7 by 11: a cross-looking music player, and what's on it when its screen is on and off */
#ifdef MINI
static const u8 POD[] = { 0x7c, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0x7c };
static const u8 LIT[] = { 0x7c, 0x82, 0xc6, 0xaa, 0xfe, 0x82, 0x92, 0xaa, 0x92, 0x7c };
static const u8 UNLIT[] = { 0x7c, 0xfe, 0xfe, 0xfe, 0xfe, 0x82, 0x92, 0xaa, 0x92, 0x7c };
#else
static const u8 POD[] = { 0x7c, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0x7c };
static const u8 LIT[] = { 0x7c, 0x82, 0xc6, 0xaa, 0x82, 0xfe, 0x82, 0x92, 0xaa, 0x92, 0x7c };
static const u8 UNLIT[] = { 0x7c, 0xfe, 0xfe, 0xfe, 0xfe, 0xfe, 0x82, 0x92, 0xaa, 0x92, 0x7c };
#endif
static const u8 POWER[] = { 0x38, 0xfe, 0x82, 0xba, 0xba, 0x82, 0xfe };

/* The laptop, from the side: a thin lid and a thicker base, hinged at the back. It flaps
 * open and shut as it goes, and shuts when it's caught. */
static void draw_mac(void) {
    static const u8 FLAP[] = { 0, 1, 2, 3, 4, 3, 2, 1 };
    int open = state == CAUGHT ? 0 : state == PLAYING && mac.moving ? FLAP[now / 45 % 8] : 3;
    u8 bits[20];
    for (int i = 0; i < 20; i++)
        bits[i] = 0;
    for (int i = 0; i < 10; i++)
        for (int k = 0; k < 5; k++) {
            /* i along from the hinge, j across: two rows of lid, a gap, three of base */
            int gap = (i * open + 4) / 9, j = k < 2 ? 4 - gap + k - 1 : 5 + gap + k - 2;
            if (i > 0 && open && gap == 0 && k == 1)
                continue;
            int x = mac.dir == 1 ? i : mac.dir == 3 ? 9 - i : j;
            int y = mac.dir == 0 ? 9 - i : mac.dir == 2 ? i : j;
            if (x >= 0 && x < 10 && y >= 0 && y < 10)
                bits[y * 2 + (x >> 3)] |= 0x80 >> (x & 7);
        }
    ipod->image(bits, px(&mac) + 2, py(&mac) + CH - 10, 10, 10, BLACK);
}

static void banner(const char *a, const char *b) {
    ipod->fill(SCREEN_W / 2 - 60, SCREEN_H / 2 - 21, 120, b ? 42 : 27, BLACK);
    ipod->fill(SCREEN_W / 2 - 58, SCREEN_H / 2 - 19, 116, b ? 38 : 23, WHITE);
    ipod->text(a, SCREEN_W / 2, SCREEN_H / 2 - 15, FONT_MENU, CENTER, BLACK);
    if (b)
        ipod->text(b, SCREEN_W / 2, SCREEN_H / 2 + 2, FONT_SMALL, CENTER, BLACK);
}

static void draw(void) {
    static const u8 COLOUR[PODS] = { WHITE, DARK, LIGHT };
    int x, y;
    /* walls, joined up into long lines */
    ipod->fill(X0, Y0, W * CW + 2, 2, BLACK);
    ipod->fill(X0, Y0, 2, H * CH + 2, BLACK);
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++)
            if (below[y][x]) {
                int from = x;
                while (x + 1 < W && below[y][x + 1])
                    x++;
                ipod->fill(X0 + from * CW, Y0 + (y + 1) * CH, (x + 1 - from) * CW + 2, 2, BLACK);
            }
    for (x = 0; x < W; x++)
        for (y = 0; y < H; y++)
            if (right[y][x]) {
                int from = y;
                while (y + 1 < H && right[y + 1][x])
                    y++;
                ipod->fill(X0 + (x + 1) * CW, Y0 + from * CH, 2, (y + 1 - from) * CH + 2, BLACK);
            }
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++)
            if (food[y][x] == DOT)
                ipod->fill(X0 + x * CW + 6, Y0 + y * CH + CH - 6, 2, 2, BLACK);
            else if (food[y][x])
                ipod->image(POWER, X0 + x * CW + 3, Y0 + y * CH + CH - 9, 7, 7, BLACK);
    if (state != CAUGHT || (now - since) / 160 % 2 == 0)
        draw_mac();
    int dark = dark_until - now;
    for (int i = 0; i < pods_out && state != CLEARED; i++) {
        int cx = px(&pods[i]) + 4, cy = py(&pods[i]) + 2;
        /* they flicker just before they come back */
        int off = is_dark(i) && (dark > 1200 || dark / 200 % 2);
        ipod->image(POD, cx, cy, 7, POD_H, COLOUR[i]);
        ipod->image(off ? UNLIT : LIT, cx, cy, 7, POD_H, BLACK);
    }
    char s[32];
    if (state == READY) {
        ipod->format(s, "Level %d, %d %s", level, lives, lives == 1 ? "life" : "lives");
        banner("Press Select", s);
    } else if (state == OVER) {
        banner("Game Over", 0);
    } else if (state == CLEARED) {
        banner("All clear!", 0);
    }
}

APP(.start = start, .draw = draw, .tick = tick, .button = button);
