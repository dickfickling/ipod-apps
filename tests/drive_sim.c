/* The real Hard Drive code, driven by a simple bot on this machine. Says how far it gets, and can save pictures:
 *   cc -O2 -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/drive_sim.c -o work/drive -lm && work/drive 50 [LATE_MS [FOLDER [BUTTONS [SIMPLE]]]] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/Hard Drive.c"
static void s_click(void) {}
static u32 T; static int H; const iPod *ipod;
static void s_none() {} static void s_int(int a) {} static void s_tone(int a, int b) {}
static u32 s_ms(void) { return T; } static int s_rand(int n) { return rand() % n; }
static int s_fmt(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsprintf(o, f, a); va_end(a); return n; }
static int s_save(const char *n, const void *d, int s) { return 1; } static int s_load(const char *n, void *d, int s) { return 0; }
static int s_sound(void (*f)(short *, int)) { return 0; }
static int s_held(void) { return H; }
static int s_wide(const char *s, int f) { return 8 * strlen(s); }
static void photo(const char *dir, int n) {
    char s[200]; sprintf(s, "%s/%05d.pgm", dir, n); FILE *f = fopen(s, "wb"); fprintf(f, "P5\n160 128\n3\n");
    for (int i = 0; i < 160 * 128; i++) fputc(3 - (picture[i / 160 * 40 + (i % 160 >> 2)] >> (6 - (i & 3) * 2) & 3), f); fclose(f);
}
int main(int c, char **v) {
    int games = c > 1 ? atoi(v[1]) : 20, late = c > 2 ? atoi(v[2]) / 20 : 0, reached[6] = {0}, crashes = 0, bumps = 0, offs = 0; const char *dir = c > 3 && v[3][0] ? v[3] : 0;
    double spare[5] = {0}; long ticks = 0, turning = 0; int gates[5] = {0};
    static iPod I = {.click = s_click,  .fill = (void *)s_none, .text = (void *)s_none, .image = (void *)s_none, .redraw = s_none, .title = (void *)s_none,
        .tone = s_tone, .millis = s_ms, .random = s_rand, .format = s_fmt, .use_menu = s_int, .quit = s_none, .save = s_save, .load = s_load,
        .take_buttons = s_int, .screen = (void *)s_none, .held = s_held, .full_screen = s_int, .sound = s_sound, .text_width = (void *)s_wide };
    ipod = &I; start(); settings.buttons = c > 4 && atoi(v[4]); settings.simple = c > 5;
    for (int g = 0; g < games; g++) {
        srand(g); in_list = 0; new_drive(); going = 1; int plan[64] = {0}, at = 0, t = 0, was = 0, gated = 0, fork = rand(); double carry = 0;
        while (G.state != OVER) {
            T += 20; t++; at = (at + 1) & 63; ticks++;
            int me = G.z / 16 + AHEAD, side = fork >> G.stage & 1 ? 1 : -1, want = side * split_near(me + 1500), i = me / SLICE;
            if (i > SPLIT - 60) want += side * 300;
            if (i > 0 && i < SPLIT - 60) {                       /* the lane that's clear for longest, and not across the road for little */
                double most = -1e9; int lane = 0;
                for (int l = -1; l < 2; l++) {
                    double clear = 16000 - abs(l * 950 - G.x) * 1.5;
                    for (int k = 0; k < CARS; k++) { Car *q = &G.cars[k]; int gap = q->z - me;
                        if (gap > -200 && gap < 16000 && abs(q->x - l * 950) < 760 && gap - abs(l * 950 - G.x) * 1.5 < clear) clear = gap - abs(l * 950 - G.x) * 1.5; }
                    if (clear > most) most = clear, lane = l;
                }
                want = lane * 950;
            }
            plan[at] = want - G.x + (i > 0 && i < LENGTH ? road[i].bend * PUSH * (G.v / 100) * (G.v / 100) / 14400 / 5 : 0);
            int need = plan[(at - late) & 63];
            H = 1 << NEXT;
            if (settings.buttons) H |= need > 250 ? 1 << MENU : need < -250 ? 1 << PREVIOUS : 0;
            else { carry += need / 94. * .12; if (carry > 3) carry = 3; if (carry < -3) carry = -3; int n = (int)carry; carry -= n; if (n) wheel(n); turning += abs(n); }
            int v0 = G.v, gone = G.state;
            tick(); draw();
            if (G.state == CRASH && gone != CRASH) crashes++; else if (v0 - G.v > 1500) bumps++;
            offs += G.shake;
            if (G.gated && !gated) spare[G.stage] += (G.left - (G.stage < 4 ? SECONDS[G.stage + 1] * 1000 : 0)) / 1000., gates[G.stage]++; gated = G.gated;
            if (dir && !g && t % 10 == 0) photo(dir, t / 10);
            if (t > 50 * 600) { printf("drive %d never ends\n", g); return 1; }
        }
        reached[G.gated ? 5 : G.stage]++;
    }
    printf("ended in stage 1 to 5: %d %d %d %d %d, reached the goal: %d\n", reached[0], reached[1], reached[2], reached[3], reached[4], reached[5]);
    for (int i = 0; i < 5; i++) if (gates[i]) printf("gate %d: %.1f s left on average\n", i + 1, spare[i] / gates[i]);
    printf("a drive: %.0f s, %.1f crashes, %.1f bumps, %.1f s off the road, %.0f turns of the wheel a minute\n", ticks / 50. / games, (double)crashes / games, (double)bumps / games, offs / 50. / games, turning / 96. / (ticks / 3000.));
}
