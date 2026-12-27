/* The real Wikipedia app on this machine, over files from tools/wikipedia.py: finds every title, opens and reads every
 * article both ways, follows links, and presses things at random.
 *   cc -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover -I sdk tests/wiki_sim.c -o work/wiki && work/wiki work/wikipedia/enwiki [STEPS] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "../apps/Wikipedia.c"
static void s_click(void) {}
static u32 T; static const char *dir; const iPod *ipod; static int quits, reads;
static void s_none() {} static void s_int(int a) {} static u32 s_ms(void) { return T; } static int s_rand(int n) { return rand() % n; }
static int s_fmt(char *o, const char *f, ...) { va_list a; va_start(a, f); int n = vsprintf(o, f, a); va_end(a); return n; }
static int s_save(const char *n, const void *d, int s) { return 1; } static int s_load(const char *n, void *d, int s) { return 0; }
static int s_wide(const char *s, int f) { int n = 0; for (; *s; s++) n += (*s & 0xc0) != 0x80 ? 5 + (*s & 1) + f % 2 * 0 : 0; return n; }
static int s_read(const char *p, int at, void *d, int n) { char s[300]; sprintf(s, "%s/%s", dir, p + strlen(FOLDER)); FILE *f = fopen(s, "rb"); if (!f) return -1; reads++; fseek(f, at, 0); n = fread(d, 1, n, f); fclose(f); return n; }
static void s_quit(void) { quits++; }
#define MUST(x) do { if (!(x)) { printf("line %d: %s  (%s, part %d)\n", __LINE__, #x, title, part); exit(1); } } while (0)
int main(int c, char **v) {
    static iPod I = {.click = s_click,  .fill = (void *)s_none, .text = (void *)s_none, .image = (void *)s_none, .redraw = s_none, .title = (void *)s_none, .tone = (void *)s_none, .millis = s_ms, .random = s_rand, .format = s_fmt,
        .use_menu = s_int, .quit = s_quit, .save = s_save, .load = s_load, .read_file = s_read, .take_buttons = s_int, .text_width = s_wide };
    ipod = &I, dir = v[1]; start(); MUST(screen == HOME);
    Cursor k = { 0, 0 }; Entry e; char last[64] = ""; int titles = 0, links = 0, lost = 0; long letters = 0;
    for (; entry_at(&k, &e); k.n++, titles++) {
        char key[64]; make_key(e.name, key); if (strcmp(key, e.key)) { printf("%s: %s, not %s\n", e.name, key, e.key); return 1; }
        MUST(strcmp(last, e.key) <= 0); strcpy(last, e.key);
        Cursor f = find(e.key); Entry g; MUST(entry_at(&f, &g)); MUST(!strcmp(g.key, e.key));
        MUST(open(e.spot, 0, 0)); MUST(part == 0);
        int n = 1, sum = 0;
        for (;;) {
            MUST(line_count && line_count < LINES); letters += body_end - body;
            for (int i = 0; i + 1 < line_count; i++) MUST((lines[i] & ~HEADING) < (lines[i + 1] & ~HEADING));
            for (int i = body; i < body_end; i++) if (text[i] == 2) links++;
            for (top = 0; top < line_count; top += SHOWN) draw();
            top = 0; if (!next_part()) break; n++;
        }
        MUST(n == parts); while (last_part()) n--; MUST(n == 1 && part == 0);
        for (int i = 0; i < toc_count; i++) { const u8 *p = toc_at(i); go_part(p[0], get16(p + 1)); MUST(part == p[0]); MUST(text[body + get16(p + 1)] == 5 || text[body + get16(p + 1)] == 6); MUST((lines[top] & ~HEADING) == body + get16(p + 1)); }
    }
    MUST(titles == info.titles); printf("%d titles, %ld letters, %d links\n", titles, letters, links);
    screen = HOME; row = 0; srand(1); int seen[6] = {0}, followed = 0, steps = c > 2 ? atoi(v[2]) : 200000;
    for (int i = 0; i < steps; i++) {
        T += 17; tick(); int r = rand() % 12;
        if (r < 5) wheel(rand() % 41 - 20); else if (r < 11) { int d = deep; int b = (int[]){ SELECT, SELECT, NEXT, NEXT, PREVIOUS, MENU }[r - 5]; button(b); followed += deep > d; } else draw();
        MUST(screen != READ || (top >= 0 && top < line_count)); seen[screen]++; if (note[0] == 'N' && note[4] == 'i') lost++, note[0] = 0;
        MUST(note[0] != 'T');
    }
    printf("%d random steps: home %d, search %d, results %d, reading %d, contents %d; %d links followed, %d not there, %d reads\n", steps, seen[0], seen[1], seen[2], seen[3], seen[4], followed, lost, reads);
}
