/* Exercises the whole interface and shows what failed. Select: next page. Menu: quits by itself. */
#include "ipod.h"

static int page, zero[8], runs, menus, turned, lines;
static u32 began;
static char fails[8][28];
static u8 big[20000];
static int initialised = 7;
static const char *const words[] = { "one", "two" };   /* needs relocating */

static void check(int ok, const char *what) {
    if (!ok && lines < 8)
        ipod->format(fails[lines++], "%s", what);
}
static int same(const char *a, const char *b) {
    while (*a && *a == *b)
        a++, b++;
    return *a == *b;
}

static void start(void) {
    char s[64];
    ipod->take_buttons(1);
    volatile int seven = 7, minus = -100;
    for (int i = 0; i < 8; i++)
        check(zero[i] == 0, "zeroed memory");
    check(initialised++ == 7, "initialised data");
    check(same(words[seven / 7], "two"), "relocation");
    check(minus / seven == -14 && minus % seven == -2 && 1000000000u / (u32)seven == 142857142, "division");
    ipod->format(s, "%d %s %c %x", -5, "ab", 'z', 255);
    check(same(s, "-5 ab z ff"), "format");
    check(ipod->format(s, "[%4d|%-4d|%04d|%5s|%u|100%%]", -7, 42, -7, "ab", 4000000000u) == 38, "format length");
    check(same(s, "[  -7|42  |-007|   ab|4000000000|100%]"), "format widths");

    ipod->load("runs", &runs, sizeof runs);
    runs++;
    check(ipod->save("runs", &runs, sizeof runs), "save");
    check(!ipod->load("missing", s, 4), "missing save");
    check(!ipod->load("runs", s, 5), "wrong size");
    check(!ipod->save("../x", s, 4) && !ipod->save("", s, 4) && !ipod->save("a/b", s, 4), "bad names");

    for (int i = 0; i < (int)sizeof big; i++)
        big[i] = i * 7 + (i >> 8);
    check(ipod->save("big", big, sizeof big), "big save");
    for (int i = 0; i < (int)sizeof big; i++)
        big[i] = 0;
    check(ipod->load("big", big, sizeof big), "big load");
    check(big[19999] == (u8)(19999 * 7 + (19999 >> 8)) && big[300] == (u8)(2100 + 1), "big contents");
    check(ipod->save("big", "tiny", 5), "shorter save");
    check(ipod->load("big", s, 5) && same(s, "tiny"), "shorter load");

    check(ipod->read_file("Notes/check.txt", 0, s, 64) == 11, "read_file");
    check(ipod->read_file("/Notes/check.txt", 6, s, 5) == 5 && s[0] == 'w' && s[4] == 'd', "read_file offset");
    check(ipod->read_file("Notes/check.txt", 11, s, 5) == 0, "read past end");
    check(ipod->read_file("nope", 0, s, 5) == -1, "read missing");
    int n = 0, seen = 0, kind;
    while ((kind = ipod->list_folder("Apps", n, s, sizeof s))) {
        int dot = 0;                  /* in Apps, only files have one in their name */
        for (int i = 0; s[i]; i++)
            dot |= s[i] == '.';
        seen += kind == (dot ? 1 : 2);
        n++;
    }
    check(n >= 5 && seen == n, "list_folder");
    check(!ipod->list_folder("nope", 0, s, sizeof s), "list missing");
    for (int i = 0; i < 1000; i++)
        check(ipod->random(5) >= 0 && ipod->random(5) < 5, "random");
    int w = ipod->text_width("m", FONT_MENU);
    check(w > 4 && w < 16 && ipod->text_width("mm", FONT_MENU) == 2 * w, "text_width");
    began = ipod->millis();
    ipod->title(0, words[1]);
}

static void tick(void) {
    if (ipod->millis() - began > 500) {
        began += 500;
        ipod->redraw();
    }
}

static void draw(void) {
    char s[40];
    if (page == 0) {
        ipod->format(s, "Run %d  %us", runs, ipod->millis() / 1000);
        ipod->text(s, 2, 0, FONT_MENU, LEFT, BLACK);
        ipod->text(lines ? "FAILED:" : "All passed", 158, 0, FONT_MENU, RIGHT, BLACK);
        for (int i = 0; i < lines; i++)
            ipod->text(fails[i], 2, 16 + 11 * i, FONT_TINY, LEFT, BLACK);
        ipod->format(s, "wheel %d  menu %d", turned, menus);
        ipod->text(s, 80, 92, FONT_SMALL, CENTER, BLACK);
    } else {
        static const char *const F[] = { "Menu font gjpq", "Small font gjpq", "Tiny font gjpq", "Big font gjpq" };
        for (int i = 0, y = 2; i < 4; y += (const int[]){ 15, 13, 11, 19 }[i++] + 2) {
            ipod->fill(0, y, 118, (const int[]){ 15, 13, 11, 19 }[i], i & 1 ? BLACK : LIGHT);
            ipod->text(F[i], 2, y, i, LEFT, i & 1 ? WHITE : BLACK);
        }
        for (int i = 0; i < 4; i++)
            ipod->fill(122 + 9 * i, 4, 9, 30, i);
        static const u8 ARROW[] = { 0x08, 0x00, 0x0c, 0x00, 0xfe, 0x00, 0xff, 0x00, 0xff, 0x80, 0xff, 0x00, 0xfe, 0x00, 0x0c, 0x00, 0x08, 0x00 };
        ipod->image(ARROW, 125, 45, 9, 9, BLACK);
        ipod->fill(140, 40, 18, 18, DARK);
        ipod->image(ARROW, 144, 45, 9, 9, WHITE);
        ipod->text("caf\xc3\xa9 \xc3\xb1", 80, 80, FONT_MENU, CENTER, BLACK);
        ipod->fill(150, 100, 500, 500, BLACK);   /* clipped */
        ipod->fill(-20, 100, 30, 500, BLACK);
    }
}

static int button(int b) {
    if (b == SELECT)
        ipod->use_menu(page ^= 1);
    if (b == MENU && ++menus == 2)
        ipod->quit();
    ipod->redraw();
    return 1;
}
static void wheel(int n) { turned += n; ipod->redraw(); }
static void stop(void) { ipod->save("stopped", &menus, sizeof menus); }

APP(.start = start, .draw = draw, .tick = tick, .button = button, .wheel = wheel, .stop = stop);
