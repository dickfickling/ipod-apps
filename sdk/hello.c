/* The smallest useful app: copy this to start your own. */
#include "ipod.h"

static int count;

static void draw(void) {
    char s[32];
    ipod->format(s, "%d", count);
    ipod->text("Turn the wheel", 80, 20, FONT_MENU, CENTER, BLACK);
    ipod->text(s, 80, 48, FONT_BIG, CENTER, BLACK);
}

static void wheel(int steps) {
    count += steps;
    ipod->redraw();
}

static int button(int b) {
    if (b != SELECT)
        return 0;
    count = 0;
    ipod->tone(1000, 80);
    ipod->redraw();
    return 1;
}

APP(.draw = draw, .wheel = wheel, .button = button);
