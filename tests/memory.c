/* Borrows 20 MB of the song cache, fills it with a pattern a little at a time, and checks it after.
 * Built with --big and -DBIG it is itself too big for the usual place. */
#include "ipod.h"
MEMORY(20 << 20);
#ifdef BIG
u8 ballast[200000] = { 1, 2, 3 };
#endif
static u32 *mem;
int words, at, phase, wrong, shots, down;
static char line[40];
static u8 grey[107 * 40];

static u32 pattern(int i) { return (u32)i * 2654435761u ^ 0x5a5a1234; }
static void start(void) {
    int size;
    mem = ipod->memory(&size);
    words = size / 4;
    for (int i = 0; i < (int)sizeof grey; i++)
        grey[i] = "\x00\x55\xaa\xff"[i % 40 / 10] ^ (i / 40 > 100 ? 0x1b : 0);
}
static void tick(void) {
    int was = down;
    down = ipod->held();
    if (phase < 2)
        for (int n = 0; n < 150000 && at < words; n++, at++) {
            if (!phase)
                mem[at] = pattern(at);
            else
                wrong += mem[at] != pattern(at);
        }
    if (words && phase < 2 && at == words)
        at = 0, phase++;
    if (phase < 2 || was != down)
        ipod->redraw();
    if (phase == 2 && !shots++)
        ipod->redraw();
}
static void draw(void) {
    if (down & 1 << NEXT) {
        ipod->screen(grey);
        return;
    }
    ipod->format(line, "%d KB at %x", words / 256, (u32)mem);
    ipod->text(line, 4, 4, FONT_SMALL, LEFT, BLACK);
    ipod->format(line, !words ? "NO MEMORY" : phase == 0 ? "Filling %d" : phase == 1 ? "Checking %d" : "%d wrong", phase == 2 ? wrong : at / 256);
    ipod->text(line, 4, 24, FONT_MENU, LEFT, BLACK);
    ipod->format(line, "Buttons %d", down);
    ipod->text(line, 4, 50, FONT_SMALL, LEFT, BLACK);
}
static int button(int b) { return 1; }
APP(.start = start, .tick = tick, .draw = draw, .button = button);
