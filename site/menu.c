/* The Apps menu, for the page: system/system.c without the iPod under it. */
#include "../sdk/ipod.h"
enum { ROW = 18, ROWS = 6, NOTCH = 6, MANY = 32, NAME = 40 };
__attribute__((import_module("js"), import_name("launch"))) void launch(const char *path);
__attribute__((import_module("js"), import_name("slide"))) void slide(int forward);
static char names[MANY][NAME], folder[96];
static u8 is_folder[MANY];
static int count, chosen, top, turned, above, above_top;

static int size(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void find(void) {
    for (count = 0; count < MANY; count++) {
        int kind = ipod->list_folder(folder, count, names[count], NAME), n = size(names[count]);
        if (!kind) break;
        is_folder[count] = kind == 2;
        if (kind == 1) names[count][n - 4] = 0;              /* .app */
    }
    const char *title = folder;
    for (const char *p = folder; *p; p++) if (*p == '/') title = p + 1;
    ipod->title(title, "");
    ipod->redraw();
}
static void start(void) { ipod->format(folder, "Apps"); ipod->use_menu(1); find(); }
static void draw(void) {
    int w = count > ROWS ? 150 : 160;
    for (int i = 0; i < ROWS && top + i < count; i++) {
        int on = top + i == chosen, y = 1 + i * ROW, shade = on ? WHITE : BLACK;
        if (on) ipod->fill(0, y, w, ROW, BLACK);
        ipod->text(names[top + i], 6, y + 1, FONT_MENU, LEFT, shade);
        ipod->arrow(w, y, shade);
    }
    if (count > ROWS) {
        ipod->fill(151, 0, 9, LIST_H, BLACK);
        ipod->fill(152, 0, 7, LIST_H - 1, WHITE);
        int room = LIST_H - 3, bar = room * ROWS / count;
        ipod->fill(153, 1 + (room - bar) * top / (count - ROWS), 5, bar, BLACK);
    }
}
static void wheel(int n) {
    int was = chosen;
    for (turned += n; turned >= NOTCH; turned -= NOTCH) chosen += chosen < count - 1;
    for (; turned <= -NOTCH; turned += NOTCH) chosen -= chosen > 0;
    if (chosen < top) top = chosen;
    if (chosen >= top + ROWS) top = chosen - ROWS + 1;
    if (chosen != was) ipod->click(), ipod->redraw();
}
static int button(int b) {
    if (b == SELECT && is_folder[chosen]) {
        slide(1);
        int n = size(folder);
        ipod->format(folder + n, "/%s", names[chosen]);
        above = chosen, above_top = top, chosen = top = 0;
        find();
    } else if (b == SELECT) {
        char path[160];
        ipod->format(path, "%s/%s", folder, names[chosen]);
        launch(path);
    } else if (b == MENU && size(folder) > 4) {
        slide(0);
        folder[4] = 0;
        chosen = above, top = above_top;
        find();
    }
    return 1;
}
/* The page opens an app itself: show the folder it's in, with it chosen, for when it closes */
__attribute__((export_name("choose"))) void choose(int in_folder, int row) {
    folder[4] = 0, chosen = top = 0;
    if (in_folder) {
        find();
        for (int i = 0; i < count; i++) if (is_folder[i]) above = i;
        above_top = 0;
        ipod->format(folder + 4, "/%s", names[above]);
    }
    find();
    chosen = row;
    if (chosen >= ROWS) top = chosen - ROWS + 1;
}
APP(.start = start, .draw = draw, .wheel = wheel, .button = button);
