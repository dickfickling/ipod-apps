/* The real Toad Road code, played by a bot through the buttons:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize=shift -fno-sanitize-recover -I sdk tests/toad_sim.c -o work/toad && work/toad 200 [SLOWNESS_MS]
 * and with -DMINI for a mini. A third number saves that many pictures in work/, one every 2.5 s. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/Toad Road.c"
static u32 T; const iPod *ipod;
static void s_none() {} static void s_int(int a) {} static u32 s_ms(void) { return T; } static int s_rand(int n) { return rand() % n; }
static int s_fmt(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsprintf(o, f, a); va_end(a); return n; }
static int s_save(const char *n, const void *d, int s) { return 1; } static int s_load(const char *n, void *d, int s) { return 0; }
static int s_sound(void (*f)(short *, int)) { short b[441]; f(b, 441); return 1; }
/* would x in this row be safe from now + a to now + b ms? */
static int safe(int row, int x, int a, int b) {
    const Row *w = &rows[row];
    if (row < 0 || row > LAST || blocked(x, row)) return 0;
    if (w->what != ROAD) return 1;
    for (int i = 0; i < w->count; i++) for (int t = a; t <= b; t += 15) {
        int at = (w->at[i] + w->speed * t) % (w->span * 1024) / 1024, v = w->way > 0 ? at - LONG[w->kind] - 10 : SCREEN_W + 10 - at;
        if (x + 11 > v && x < v + LONG[w->kind]) return 0;
    }
    return 1;
}
int main(int c, char **v) {
    int games = c > 1 ? atoi(v[1]) : 100, slow = c > 2 ? atoi(v[2]) : 0, pictures = c > 3 ? atoi(v[3]) : 0, taken = 0;
    static iPod I = {.fill = (void *)s_none, .text = (void *)s_none, .image = (void *)s_none, .redraw = s_none, .title = (void *)s_none, .tone = (void *)s_none, .millis = s_ms, .random = s_rand,
        .format = s_fmt, .quit = s_none, .save = s_save, .load = s_load, .take_buttons = s_int, .screen = (void *)s_none, .sound = s_sound};
    ipod = &I; start();
    long levels = 0, scores = 0, stuck = 0, rides = 0, crossed = 0, taken_ms = 0; int top = 0;
    for (int g = 0; g < games; g++) {
        T += 2000; tick(); button(SELECT);
        u32 think = T, from = T; int was = 1;
        while (state != OVER && level < 25) {
            T += 20; tick();
            if (state == ACROSS && since == T) crossed++, rides += riding, taken_ms += T - from;
            if (state == PLAYING && since == T) from = T;
            if (state == PLAYING && T - from > 90000) { stuck++; printf("stuck: road %d row %d x %d\n", level, toad.row, toad.x); lives = 1, state = HIT, since = T - 2000; continue; }
            if (T % 60 == 0) draw();
            if (taken < pictures && T % 2500 == 0) {
                char n[40]; sprintf(n, "work/toad%02d.pgm", taken++); draw(); FILE *f = fopen(n, "wb"); fprintf(f, "P5 %d %d 3\n", SCREEN_W, SCREEN_H);
                for (int y = 0; y < SCREEN_H; y++) for (int x = 0; x < SCREEN_W; x++) fputc(3 - (picture[y * ROW_BYTES + x / 4] >> (6 - x % 4 * 2) & 3), f); fclose(f);
            }
            if (state != PLAYING || toad.hopping || T < think) continue;
            int h = riding ? LADEN : HOP, x = toad.x, r = toad.row, stay = h * 2 + slow + 150;
            int l = x - CELL < 0 ? 0 : x - CELL, rt = x + CELL > SCREEN_W - CELL ? SCREEN_W - CELL : x + CELL, act = -1;
            if (safe(r, x, 0, h / 2) && safe(r - 1, x, h / 2, stay)) act = SELECT;
            else if (rows[r].what != ROAD ? blocked(x, r - 1) || rand() % 40 == 0 : !safe(r, x, 0, stay)) {
                int a = safe(r, l, 0, stay), b = safe(r, rt, 0, stay);
                act = a && (!b || rand() % 2) ? PREVIOUS : b ? NEXT : safe(r + 1, x, h / 2, stay) ? PLAY : -1;
            }
            if (act >= 0) button(act), think = T + slow;
        }
        levels += level, scores += score; if (level > top) top = level;
        if (state != OVER) state = OVER, since = T;
    }
    printf("%d games: road %.1f on average, %d at most; score %ld; %ld crossings of %.1f s, %ld with a friend, stuck %ld times\n", games, (double)levels / games, top, scores / games, crossed, crossed ? taken_ms / 1000. / crossed : 0, rides, stuck);
}
