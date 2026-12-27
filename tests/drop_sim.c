/* The real Block Drop code, played by a bot through the buttons and the wheel:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/drop_sim.c -o work/drop && work/drop 20 [MISTAKES_IN_100 [MOST_PIECES]] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/Block Drop.c"
static void s_click(void) {}
static u32 T; static int H; const iPod *ipod;
static void s_none() {} static void s_int(int a) {} static u32 s_ms(void) { return T; } static int s_rand(int n) { return rand() % n; }
static int s_fmt(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsprintf(o, f, a); va_end(a); return n; }
static int s_save(const char *n, const void *d, int s) { return 1; } static int s_load(const char *n, void *d, int s) { return 0; }
static int s_sound(void (*f)(short *, int)) { return 0; } static int s_held(void) { return H; }
static double judge(int turn, int x) {                         /* how good it would be there */
    int y = -2, holes = 0, sum = 0, rough = 0, prev = -1, rows = 0; u8 c[TALL][WIDE];
    if (!fits(turn, x, G.y)) return -1e9;
    y = G.y; while (fits(turn, x, y + 1)) y++;
    memcpy(c, G.cell, sizeof c);
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if (part(G.kind, turn, i, j) && y + j >= 0) c[y + j][x + i] = 1;
    for (int j = 0; j < TALL; j++) { int n = 0; for (int i = 0; i < WIDE; i++) n += !!c[j][i]; if (n == WIDE) { rows++; memmove(c[1], c[0], j * WIDE); memset(c[0], 0, WIDE); } }
    for (int i = 0; i < WIDE; i++) { int top = 0; while (top < TALL && !c[top][i]) top++; for (int j = top; j < TALL; j++) holes += !c[j][i]; int h = TALL - top; sum += h; if (prev >= 0) rough += abs(h - prev); prev = h; }
    return rows * .76 - sum * .51 - holes * .36 * 3 - rough * .18;
}
int main(int c, char **v) {
    int games = c > 1 ? atoi(v[1]) : 10, wrong = c > 2 ? atoi(v[2]) : 0, most = c > 3 ? atoi(v[3]) : 2000; long lines = 0, score = 0, secs = 0, pieces = 0; int top = 0, shapes = 0;
    static iPod I = {.click = s_click,  .fill = (void *)s_none, .text = (void *)s_none, .image = (void *)s_none, .redraw = s_none, .title = (void *)s_none, .tone = (void *)s_none, .millis = s_ms, .random = s_rand,
        .format = s_fmt, .use_menu = s_int, .quit = s_none, .save = s_save, .load = s_load, .take_buttons = s_int, .screen = (void *)s_none, .held = s_held, .full_screen = s_int, .sound = s_sound, .text_width = (void *)s_none };
    ipod = &I; start();
    for (int k = 0; k < 7; k++) for (int t = 0; t < 4; t++) { int n = 0; for (int i = 0; i < 16; i++) n += part(k, t, i & 3, i >> 2); if (n != 4) printf("shape %d turn %d has %d parts\n", k, t, n); shapes += n; }
    for (int g = 0; g < games; g++) {
        srand(g); settings.level = g % 10; in_list = 0; row = 1; new_game(); u32 from = T; int n = 0;
        while (!G.over && n < most) {
            int bt = 0, bx = 3; double b = -1e10;
            for (int t = 0; t < 4; t++) for (int x = -2; x < WIDE; x++) { double q = judge(t, x); if (q > b) b = q, bt = t, bx = x; }
            if (rand() % 100 < wrong) bx += rand() % 3 - 1, bt += rand() % 2;
            for (int k = 0; k < (bt & 3); k++) { button(SELECT); T += 60; tick(); draw(); }
            for (int k = 0; k < 14 && G.x != bx && !G.flash && !G.over; k++) { wheel(bx > G.x ? PER_COLUMN : -PER_COLUMN); T += 30; tick(); draw(); }
            if (G.over) break;
            if (n & 1) { if (!G.flash) button(NEXT); } else { H = 0; T += 10; tick(); H = 1 << PLAY; int s = G.next[1], y = -9; for (int k = 0; k < 200 && !G.flash && G.y >= y && !G.over; k++) { y = G.y; T += 20; tick(); draw(); } H = 0; }
            while (G.flash) { T += 20; tick(); draw(); }
            for (int y = 0; y < TALL; y++) if (full(y)) { printf("a full row stayed\n"); return 1; }
            n++;
        }
        lines += G.lines; score += G.score; secs += (T - from) / 1000; pieces += n; if (G.level > top) top = G.level;
    }
    printf("%d games: %.0f pieces, %.0f lines, %.0f points, %.0f s each; highest level %d\n", games, (double)pieces / games, (double)lines / games, (double)score / games, (double)secs / games, top + 1);
}
