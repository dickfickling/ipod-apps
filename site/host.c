/* The interface of sdk/ipod.h for a browser. Each app is compiled with this into a WebAssembly file of its own, from the
 * same source as on the iPod. site/player.js does the rest. There is nothing of Apple's in it: the title bar, the arrow and the
 * battery are drawn here, and the letters are X11's. */
#include "../sdk/ipod.h"
#include "fonts.h"
#define JS(name) __attribute__((import_module("js"), import_name(#name))) js_##name
#define WEB(name) __attribute__((export_name(#name))) web_##name
void JS(tone)(int hz, int ms);
void JS(click)(void);
u32 JS(millis)(void);                                         /* it goes on during a call, as Doom expects */
int JS(save)(const char *name, const void *data, int size);
int JS(load)(const char *name, void *data, int size);
int JS(read_file)(const char *path, int offset, void *data, int size);
int JS(list_folder)(const char *path, int index, char *name, int size);

enum { TOP = 19, ROWS = 128 };
extern const App app_main;
extern const int app_memory __attribute__((weak));
static u8 screen[ROWS * SCREEN_W];                          /* a shade a pixel: 0 black to 3 white */
static int drawing, full, dirty, menu_used, quitting, held_now, audible;
static char titles[2][32];
static u32 rng;
static u8 *spare;
static int spare_size;
static void (*fill_sound)(short *, int);

static void s_fill(int x, int y, int w, int h, int shade) {
    if (!drawing) return;
    if (!full) y += TOP;
    int x1 = x + w, y1 = y + h, y0 = full ? 0 : TOP;
    if (x < 0) x = 0;
    if (y < y0) y = y0;
    if (x1 > SCREEN_W) x1 = SCREEN_W;
    if (y1 > ROWS) y1 = ROWS;
    for (; y < y1; y++)
        for (int i = x; i < x1; i++) screen[y * SCREEN_W + i] = shade & 3;
}
static int next_letter(const char **s) {
    const u8 *p = (const u8 *)*s;
    int c = *p++;
    if (c >= 0xf0 && p[0] && p[1] && p[2]) c = 0xfffd, p += 3;
    else if (c >= 0xe0 && p[0] && p[1]) c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63), p += 2;
    else if (c >= 0xc0 && p[0]) c = (c & 31) << 6 | (*p++ & 63);
    *s = (const char *)p;
    return c;
}
static const Glyph *glyph(int font, int c) {
    int a = 0, b = FONTS[font].n;
    while (a < b) {
        int m = (a + b) / 2;
        if (FONTS[font].g[m].code < c) a = m + 1; else b = m;
    }
    return a < FONTS[font].n && FONTS[font].g[a].code == c ? &FONTS[font].g[a] : 0;
}
static int s_text_width(const char *s, int font) {
    int w = 0;
    while (*s) {
        const Glyph *g = glyph(font & 3, next_letter(&s));
        w += g ? g->wide : 0;
    }
    return w;
}
static void s_image(const u8 *bits, int x, int y, int w, int h, int shade) {
    for (int r = 0; r < h; r++, bits += (w + 7) / 8)
        for (int c = 0; c < w; c++)
            if (bits[c >> 3] >> (7 - (c & 7)) & 1) s_fill(x + c, y + r, 1, 1, shade);
}
static void s_text(const char *s, int x, int y, int font, int align, int shade) {
    if (!drawing || !s) return;
    font &= 3;
    if (align) x -= s_text_width(s, font) / (align == CENTER ? 2 : 1);
    while (*s) {
        const Glyph *g = glyph(font, next_letter(&s));
        if (!g) continue;
        s_image(FONTS[font].bits + g->bits, x + g->left, y + FONTS[font].base - g->up, g->w, g->h, shade);
        x += g->wide;
    }
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}
static void s_title(const char *left, const char *right) {
    const char *s[] = { left, right };
    for (int i = 0; i < 2; i++)
        if (s[i] && !same(s[i], titles[i])) {
            int n = 0;
            for (; s[i][n] && n < 31; n++) titles[i][n] = s[i][n];
            titles[i][n] = 0;
            dirty = 1;
        }
}
static void s_arrow(int right, int y, int shade) {
    for (int i = 0; i < 9; i++) s_fill(right - 11 + (i < 5 ? i : 8 - i), y + 5 + i, 2, 1, shade);
}
static void s_redraw(void) { dirty = 1; }
static int s_random(int n) {
    rng = rng * 1664525 + 1013904223;
    return n > 0 ? (int)((rng >> 8) % (u32)n) : 0;
}
static int s_format(char *out, const char *f, ...) {        /* as in system/system.c */
    __builtin_va_list a;
    __builtin_va_start(a, f);
    char *o = out;
    for (; *f; f++) {
        if (*f != '%') { *o++ = *f; continue; }
        char digits[12], *d = digits + sizeof digits;
        const char *s;
        int left = 0, zero = 0, width = 0, n = 0, minus = 0;
        for (f++; *f == '-' || *f == '0'; f++) *f == '-' ? (left = 1) : (zero = 1);
        for (; *f >= '0' && *f <= '9'; f++) width = width * 10 + *f - '0';
        if (!*f) break;
        *--d = 0;
        if (*f == 's') s = __builtin_va_arg(a, const char *);
        else if (*f == 'd' || *f == 'u' || *f == 'x') {
            u32 v = __builtin_va_arg(a, u32), base = *f == 'x' ? 16 : 10;
            if (*f == 'd' && (int)v < 0) minus = 1, v = -v;
            do *--d = "0123456789abcdef"[v % base]; while (v /= base);
            s = d;
        } else {
            *--d = *f == 'c' ? __builtin_va_arg(a, int) : *f;
            s = d;
        }
        while (s[n]) n++;
        n += minus;
        if (minus && zero) *o++ = '-';
        if (!left) for (int i = n; i < width; i++) *o++ = zero ? '0' : ' ';
        if (minus && !zero) *o++ = '-';
        while (*s) *o++ = *s++;
        if (left) for (int i = n; i < width; i++) *o++ = ' ';
    }
    *o = 0;
    __builtin_va_end(a);
    return o - out;
}
static void s_use_menu(int on) { menu_used = on; }
static void s_quit(void) { quitting = 1; }
static void s_take_buttons(int on) {}
static void *s_memory(int *size) { if (size) *size = spare_size; return spare; }
static void s_screen(const u8 *rows) {
    if (!drawing) return;
    for (int i = (full ? 0 : TOP) * SCREEN_W, end = (full ? FULL_H : TOP + SCREEN_H) * SCREEN_W; i < end; rows++)
        for (int k = 6; k >= 0; k -= 2) screen[i++] = 3 - (*rows >> k & 3);
}
static int s_held(void) { return held_now; }
static void s_full_screen(int on) { full = on; dirty = 1; }
static int s_sound(void (*fill)(short *, int)) { fill_sound = fill; return fill && audible; }

static const iPod interface = {
    7, s_fill, s_text, s_image, s_redraw, s_title, js_tone, js_millis, s_random, s_format, s_use_menu, s_quit, js_save, js_load,
    js_read_file, js_list_folder, s_text_width, s_take_buttons, s_memory, s_screen, s_held, s_full_screen, s_sound, s_arrow,
    js_click, 0,
};

/* ---- called by player.js ---- */
void WEB(start)(u32 seed) {
    rng = seed;
    if (&app_memory && app_memory) {
        spare_size = app_memory;
        spare = (u8 *)(__builtin_wasm_memory_grow(0, (app_memory + 65535) >> 16) << 16);
    }
    *app_main.ipod = &interface;
    if (app_main.start) app_main.start();
    dirty = 1;
}
void WEB(tick)(int can_hear) {
    audible = can_hear;
    if (app_main.tick) app_main.tick();
}
int WEB(button)(int b) {
    held_now |= 1 << b;
    int used = (b != MENU || menu_used) && app_main.button && app_main.button(b);
    if (b == MENU && !used) quitting = 1;
    return used;
}
void WEB(release)(int b) { held_now &= ~(1 << b); }
void WEB(wheel)(int n) { if (app_main.wheel) app_main.wheel(n); }
void WEB(stop)(void) { if (app_main.stop) app_main.stop(); }
int WEB(quitting)(void) { return quitting; }
void WEB(back)(void) { quitting = 0, dirty = 1; }           /* for the menu, which stays */
char *WEB(name)(void) { return titles[0]; }                 /* room for player.js to write a title before start() */
const u8 *WEB(screen)(void) { return screen; }
int WEB(draw)(void) {
    if (!dirty) return 0;
    dirty = 0;
    drawing = 1;
    int was = full;
    full = 1;
    s_fill(0, 0, SCREEN_W, ROWS, WHITE);
    if (!was) {
        int w = s_text_width(titles[0], FONT_MENU), score = s_text_width(titles[1], FONT_MENU);
        if (score && 80 + w / 2 > 128 - score) s_text(titles[0], 126 - score, 1, FONT_MENU, RIGHT, BLACK);
        else s_text(titles[0], 80, 1, FONT_MENU, CENTER, BLACK);
        s_fill(130 - score, 0, 30 + score, TOP, WHITE);
        s_text(titles[1], 134, 1, FONT_MENU, RIGHT, BLACK);
        s_fill(138, 4, 17, 9, BLACK), s_fill(139, 5, 15, 7, WHITE), s_fill(140, 6, 13, 5, BLACK), s_fill(155, 6, 1, 5, BLACK);
        s_fill(0, TOP - 1, SCREEN_W, 1, BLACK);
    }
    full = was;
    if (app_main.draw) app_main.draw();
    drawing = 0;
    return 1;
}
static short samples[2048];
short *WEB(samples)(int n) {                                /* 0: silence */
    if (!fill_sound || n > 2048) return 0;
    for (int at = 0; at < n; at += 64) fill_sound(samples + at, 64);
    return samples;
}
