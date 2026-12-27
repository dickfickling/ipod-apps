/* The real Pinball code, played by a simple bot on this machine, checking that the ball never leaves the table or
 * sticks, and saying how a game goes:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/pinball_sim.c -o work/pinball -lm && work/pinball 100 [LATE_MS [HELP]] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/pinball.c"
static void s_click(void) {}
static int scores[100000]; static u32 T; static int H; const iPod *ipod;
static void s_none() {} static void s_int(int a) {} static void s_tone(int a, int b) {}
static u32 s_ms(void) { return T; } static int s_rand(int n) { return rand() % n; }
static int s_fmt(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsprintf(o, f, a); va_end(a); return n; }
static int s_save(const char *n, const void *d, int s) { return 1; } static int s_load(const char *n, void *d, int s) { return 0; }
static int s_sound(void (*f)(short *, int)) { return 0; }
static int s_held(void) { return H; }
static int cmp(const void *a, const void *b) { return *(int *)a - *(int *)b; }
int main(int c, char **v) {
    int games = c > 1 ? atoi(v[1]) : 100, late = c > 2 ? atoi(v[2]) / 20 : 0, jack = 0, drains[3] = {0}, pushes = 0;
    double seconds = 0, fast = 0; long ticks = 0; int balls = 0, mult = 0;
    static iPod I = {.click = s_click,  .fill = (void *)s_none, .text = (void *)s_none, .image = (void *)s_none, .redraw = s_none, .title = (void *)s_none,
        .tone = s_tone, .millis = s_ms, .random = s_rand, .format = s_fmt, .use_menu = s_int, .quit = s_none, .save = s_save, .load = s_load,
        .take_buttons = s_int, .screen = (void *)s_none, .held = s_held, .full_screen = s_int, .sound = s_sound };
    ipod = &I; start();
    settings.help = c > 3 ? atoi(v[3]) : 0;
    for (int g = 0; g < games; g++) {
        srand(g);
        in_list = 0; new_game(); going = 1; H = 0;
        int plan[2][32] = {{0}}, at = 0, hold = 5 + rand() % 40, t = 0;
        while (G.state != OVER) {
            T += 20; at = (at + 1) & 31; t++;
            int st = G.stuck, before = G.state;
            /* the bot: flip when the ball is over a flipper and coming down; it sees that now and acts `late` ticks after */
            for (int i = 0; i < 2; i++) {
                double x = G.x / 65536., y = G.y / 65536., fx = i ? 107 - x : x;
                plan[i][at] = G.state == LIVE && !G.quiet && fx > 33 && fx < 52 && y > 100 && y < 120 && G.vy > 0;
            }
            int d = (at - late) & 31;
            static int up[2]; for (int i = 0; i < 2; i++) { if (plan[i][d]) up[i] = 8; else if (up[i]) up[i]--; }
            H = (up[0] ? 1 << PREVIOUS : 0) | (up[1] ? 1 << NEXT : 0);
            if (G.state == READY && t % 100 > 50 && t % 100 < 50 + hold) H |= 1 << SELECT;
            if (rand() % 400 == 0) wheel(rand() % 2 ? 9 : -9);
            double px = G.x / 65536., py = G.y / 65536.;
            tick(); draw();
            if (G.state == LIVE) {
                ticks++;
                double q = sqrt((double)G.vx * G.vx + (double)G.vy * G.vy) / 65536 * 250; fast += q; if (q > 200) { printf("too fast %f\n", q); return 1; }
                if (G.x < PX(3) || G.x > PX(116) || G.y < PX(3)) { printf("game %d: ball out at %f %f\n", g, G.x / 65536., G.y / 65536.); return 1; }
            }
            if (before == LIVE && (G.state == WAIT || G.state == READY) && !G.quiet) { balls++; drains[px < 14 ? 0 : px > 93 ? 2 : 1]++; }
            if (t > 50 * 3600) { printf("game %d never ends: %f %f\n", g, px, py); return 1; }
        }
        scores[g] = G.score; jack += G.jackpots; mult += G.times;
    }
    qsort(scores, games, 4, cmp);
    printf("ball in play %.1f s on average, at %.0f pixels a second\n", ticks / 50. / balls, fast / ticks);
    printf("lost left %d, middle %d, right %d\n", drains[0], drains[1], drains[2]);
    printf("score: low %d, middle %d, high %d; jackpots a game %.2f; multiplier %.1f\n", scores[0], scores[games / 2], scores[games - 1], (double)jack / games, (double)mult / games);
}
