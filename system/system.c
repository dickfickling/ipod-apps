/* Apps\System\apps.sys: the Apps menu, and the interface apps are given.
 * Loaded by firmware/loader.c when the iPod starts, and kept. */
#include "os.h"
#include "../sdk/appfile.h"
#include "../sdk/ipod.h"

#define LOADED   ((AppHeader *)APP_BASE)
#define PROGRAM  ((u8 *)(APP_BASE + sizeof(AppHeader)))

enum { ROW = 18, ROWS = LIST_H / ROW, NOTCH = 6, MAX_APPS = 64, NAME = 40, PATH = 200, DEPTH = 8 };
enum { MIDDLE = LIST_H / 2 - 10 };          /* of the screen, for a line of text */
enum { LIST, RUNNING, MESSAGE, STOPPING };

extern char bss_start[], bss_end[];
/* on_open clears ordinary variables; these last until the iPod restarts */
#define KEEP __attribute__((section(".data.keep")))
#define LOW __attribute__((section(".low")))      /* below the system, for want of room in it */
static View *view;
static Port *port;                       /* set while drawing */
static int mode, count, chosen, top, wheel_left;
static int menu_used, menu_held, quitting;
static int buttons_taken, press_used;
static u32 clock_at, clock_us, clock_ms, rng;
static const App *app;
static const char *message;
static char names[MAX_APPS][NAME] LOW;   /* what is in the folder being shown; kept below the system, to save room */
static u8 is_folder[MAX_APPS];
static char folder[PATH];                /* its path, like Apps\\Games */
static int depth;                        /* 0 is Apps itself */
static struct { u8 chosen, top, cut; } above[DEPTH];   /* cut: how long the path was */
static char titles[2][32] KEEP = { "" };   /* the OS asks for them before on_open has cleared the rest */

enum { MAX_BLOCKS = 96 };
#if LEND
static u8 *lent;                         /* memory borrowed from the song cache, while an app has it */
static int lent_size, blocks;
static u32 between[MAX_BLOCKS] LOW;          /* the heap's own word in front of each block */
#endif
static u8 *spare;                        /* what's left of it for the app */
static int spare_size, waited;

/* ---- small helpers ---- */
static int length(const char *s) {
    int n = 0;
    while (s[n])
        n++;
    return n;
}
static void copy(char *to, const char *from, int size) {
    int i = 0;
    for (; from[i] && i < size - 1; i++)
        to[i] = from[i];
    /* don't cut a UTF-8 character in half */
    if (from[i])
        while (i && (from[i] & 0xc0) == 0x80)
            i--;
    to[i] = 0;
}
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int compare(const char *a, const char *b) {
    while (*a && lower(*a) == lower(*b))
        a++, b++;
    return lower((u8)*a) - lower((u8)*b);
}

/* ---- the interface ---- */
static void sys_fill(int x, int y, int w, int h, int shade) {
    if (!port || w <= 0 || h <= 0)
        return;
    Rect r = { y, x, y + h, x + w };
    port->mode = 0;
    port->rgb[0] = port->rgb[1] = port->rgb[2] = (shade & 3) * 85;
    fill_rect(port, &r);
}

/* where the OS's table of {character map, font} pairs mentions each font */
static const struct { const void **font; int ascent; } FONTS[] = FONT_TABLE;
static void set_font(Port *p, int font) {
    p->font = FONTS[font & 3].font[0];
    p->charmap = FONTS[font & 3].font[-1];
}

static void sys_text(const char *s, int x, int y, int font, int align, int shade) {
    if (!port || !s)
        return;
    set_font(port, font);
    port->rgb[0] = port->rgb[1] = port->rgb[2] = 0;
    port->mode = shade == WHITE ? 3 : 1;
    /* the OS aligns within a box; a wide one lets x mean what it does in ipod.h */
    int box = align == LEFT ? 0 : 1000;
    port->x = align == CENTER ? x - box / 2 : x - box;
    port->y = y + FONTS[font & 3].ascent;
    draw_text(port, s, 1000, align);
}

static int sys_text_width(const char *s, int font) {
    Port p;
    port_init(&p);
    set_font(&p, font);
    int w = measure_text(&p, s);
    port_free(&p, 0);
    return w;
}

static void sys_image(const u8 *bits, int x, int y, int w, int h, int shade) {
    int stride = (w + 7) / 8;
    for (int r = 0; r < h; r++, bits += stride)
        for (int c = 0; c < w; c++) {
            int n = 0;
            while (c + n < w && bits[(c + n) >> 3] >> (7 - ((c + n) & 7)) & 1)
                n++;
            if (n)
                sys_fill(x + c, y + r, n, 1, shade);
            c += n;
        }
}

static void sys_arrow(int right, int y, int shade) { sys_image(MENU_ARROW, right - 14, y + 5, 32, 9, shade); }

static void sys_redraw(void) { view_redraw(view); }

/* Ours is the part of the screen below the title bar. For the whole screen we draw in the window that
 * both are in, whatever the OS has marked for drawing, and send the top part to the screen ourselves. */
static int full;
static View *window(void) {
    u32 vt = *(u32 *)view;
    View *(*f)(View *) = (void *)(vt + *(u32 *)(vt + 0x50));
    return f(view);
}
static void sys_full_screen(int on) {
    if (full && !on)
        view_redraw(window());                   /* bring the title bar back */
    full = on;
    sys_redraw();
}

/* ---- sliding from one picture to the next, as the OS does between its screens ----
 * All of Apps is one screen to the OS, so it doesn't do it for us. Everything below the title
 * moves. The title changes at once. */
enum { SLIDE_TOP = 19, SLIDE_ROWS = PICTURE_H - SLIDE_TOP, SLIDE_US = 31000 };
enum { STILL, WAITING, SLIDING };                /* waiting for the new picture to be drawn */
#ifdef MINI
static const u8 SLID[] = { 0, 1, 4, 8, 13, 19, 24, 29, 33, 35, PICTURE_W };
#else
static const u8 SLID[] = { 0, 1, 4, 9, 15, 21, 27, 33, 37, 39, PICTURE_W };   /* bytes; the OS's own pace */
#endif
/* The old picture, and once that's back on the screen, the new one */
#ifdef os_alloc
static u8 (*other)[PICTURE_W] KEEP = 0;          /* from the OS the first time, and kept: 4 KB */
static int have_other(void) { return other || (other = os_alloc(SLIDE_ROWS * PICTURE_W)); }
#else
static u8 other[SLIDE_ROWS][PICTURE_W];
static int have_other(void) { return 1; }
#endif
static int slide, forward, slid, wheel_waiting;
static u32 slide_began;

static void start_slide(int is_forward) {
    if (!have_other())
        return;
    for (int i = 0; i < SLIDE_ROWS * PICTURE_W; i++)
        other[0][i] = PICTURE[SLIDE_TOP * PICTURE_W + i];
    forward = is_forward;
    slide = WAITING;
}

/* The new picture has just been drawn: put the old one back, to move it away bit by bit */
static void new_picture(void) {
    if (slide == WAITING) {
        for (int i = 0; i < SLIDE_ROWS * PICTURE_W; i++) {
            u8 *p = PICTURE + SLIDE_TOP * PICTURE_W + i, was = other[0][i];
            other[0][i] = *p;
            *p = was;
        }
        slide = SLIDING;
        slid = 0;
        slide_began = USEC;
    } else {
        slide = STILL;
    }
}

static void slide_to(int to) {
    int by = to - slid, rest = PICTURE_W - by;
    for (int y = 0; y < SLIDE_ROWS; y++) {
        u8 *row = PICTURE + (SLIDE_TOP + y) * PICTURE_W;
        if (forward) {
            for (int i = 0; i < rest; i++)
                row[i] = row[i + by];
            for (int i = 0; i < by; i++)
                row[rest + i] = other[y][slid + i];
        } else {
            for (int i = rest - 1; i >= 0; i--)
                row[i + by] = row[i];
            for (int i = 0; i < by; i++)
                row[i] = other[y][PICTURE_W - to + i];
        }
    }
    slid = to;
    Rect all = { full ? 0 : SLIDE_TOP, 0, PICTURE_H - 1, SCREEN_W };
    for (int i = 0; full && i < SLIDE_TOP * PICTURE_W; i++)
        PICTURE[i] = 0;                         /* or the app's name shows for a moment */
    show_picture(0, &all);
}

static void end_slide(void) {
    if (slide == SLIDING)
        slide_to(PICTURE_W);
    slide = STILL;
}

/* Titles go in the label Brick shows its lives in, which is small and to the left. While
 * Apps is open it gets the layout of an ordinary screen's title: centred, between x = 34
 * and 126, or on a mini what's left by the battery. */
#ifdef MINI
enum { TITLE_LEFT = 28, TITLE_RIGHT = 110, SCORE_RIGHT = 97 };
#else
enum { TITLE_LEFT = 34, TITLE_RIGHT = 126, SCORE_RIGHT = 123 };
#endif
static Label *label;
#define LIVES_WIDTH (*(int *)(SYSTEM_BASE - 12))    /* survives the system being loaded again */

static int is_label(const Label *l) {
    return l->vt == LABEL_VT && l->model == V_TITLE(view) && (l->id & 0xffff) == LIVES_ID;
}

/* It's low in memory if there's no music, and otherwise near the top */
static void find_label(void) {
    static Label *found KEEP = 0;
    u32 *p = (u32 *)HEAP_LOW, *q = (u32 *)(HEAP_TOP - sizeof(Label));
    if (!found || !is_label(found)) {
        /* only looks closer at what starts like a label: this is up to 32 MB, and the iPod stands still meanwhile */
        while (p < (u32 *)HEAP_MID && (*p != LABEL_VT || !is_label((Label *)p)))
            p++;
        if (p == (u32 *)HEAP_MID)
            for (p = q; p > (u32 *)HEAP_MID && (*p != LABEL_VT || !is_label((Label *)p)); p--)
                ;
        if (p == (u32 *)HEAP_MID)
            return;
        found = (Label *)p;
    }
    label = found;
    if (label->left.how == 0x400)
        LIVES_WIDTH = label->right.by;
}

static void return_label(void) {
    if (!label)
        return;
    label->left = (Edge){ LEFT_OF_LIVES, 0x400, 5 };       /* 5 after the play symbol */
    label->right = (Edge){ 0, 0x80000014, LIVES_WIDTH };
    label->at.left = 37;
    label->at.right = 37 + LIVES_WIDTH;
    label->align = label->too_long = 0;
}

static int sys_text_width(const char *s, int font);

static void place_label(void) {
    if (!label)
        return;
    int w = sys_text_width(titles[0], FONT_MENU), end = TITLE_RIGHT, score = sys_text_width(titles[1], FONT_MENU);
    label->align = 1;
    label->too_long = 4;
    /* slide left if the text on the right needs the room */
    if (score && SCREEN_W / 2 + w / 2 > SCORE_RIGHT - score) {
        label->align = 2;
        end = SCORE_RIGHT - score;
    }
    label->left = (Edge){ 0, 0x80000002, TITLE_LEFT };
    label->right = (Edge){ 0, 0x80000002, end - SCREEN_W };
    label->at.left = TITLE_LEFT;
    label->at.right = end;
}

static void sys_title(const char *left, const char *right) {
    const char *s[2] = { left, right };
    int changed[2];
    for (int i = 0; i < 2; i++) {
        changed[i] = s[i] && compare(s[i], titles[i]);
        if (changed[i])
            copy(titles[i], s[i], sizeof titles[i]);
    }
    if (!changed[0] && !changed[1])
        return;
    place_label();
    u32 *t = V_TITLE(view), vt = t[0];
    void (*tell)(u32 *, u32, u32) = (void *)(vt + *(u32 *)(vt + 0x48));
    tell(t, 0x53747220, 0x4781);
    tell(t, 0x53747220, LIVES_ID);
}

static void sys_tone(int hz, int ms) {
    if (!(CLICKER & 1))
        return;
    if (hz < 20)
        hz = 20;
    if (ms > 0)
        os_tone(TONE_CLOCK / hz, ms * 1000);
}

static void sys_click(void) { os_click(); }

static void run_clock(void) {
    u32 now = USEC;
    clock_us += now - clock_at;
    clock_at = now;
    clock_ms += clock_us / 1000;
    clock_us %= 1000;
}
static u32 sys_millis(void) {
    run_clock();
    return clock_ms;
}

static int sys_random(int n) {
    rng = (rng ^ USEC) * 1664525 + 1013904223;
    return n > 0 ? (int)((rng >> 8) % (u32)n) : 0;
}

/* %d %u %x %s %c %%, each with an optional width: %5d %05d %-5d */
static int sys_format(char *out, const char *f, ...) {
    __builtin_va_list a;
    __builtin_va_start(a, f);
    char *o = out;
    for (; *f; f++) {
        if (*f != '%') {
            *o++ = *f;
            continue;
        }
        char digits[12], *d = digits + sizeof digits;
        const char *s;
        int left = 0, zero = 0, width = 0, n, minus = 0;
        for (f++; *f == '-' || *f == '0'; f++)
            *f == '-' ? (left = 1) : (zero = 1);
        for (; *f >= '0' && *f <= '9'; f++)
            width = width * 10 + *f - '0';
        if (!*f)
            break;
        *--d = 0;
        if (*f == 's') {
            s = __builtin_va_arg(a, const char *);
        } else if (*f == 'd' || *f == 'u' || *f == 'x') {
            u32 v = __builtin_va_arg(a, u32), base = *f == 'x' ? 16 : 10;
            if (*f == 'd' && (int)v < 0) {
                minus = 1;
                v = -v;
            }
            do
                *--d = "0123456789abcdef"[v % base];
            while (v /= base);
            s = d;
        } else {
            *--d = *f == 'c' ? __builtin_va_arg(a, int) : *f;
            s = d;
        }
        n = length(s) + minus;
        if (minus && zero)
            *o++ = '-';
        if (!left)
            for (int i = n; i < width; i++)
                *o++ = zero ? '0' : ' ';
        if (minus && !zero)
            *o++ = '-';
        while (*s)
            *o++ = *s++;
        if (left)
            for (int i = n; i < width; i++)
                *o++ = ' ';
    }
    *o = 0;
    __builtin_va_end(a);
    return o - out;
}

static void sys_use_menu(int on) { menu_used = on; }
static void sys_quit(void) { quitting = 1; }
static void sys_take_buttons(int on) { buttons_taken = on; }

/* Apps\Data\<app>\<name>, or 0 if the name is unsuitable */
static int data_path(char *out, const char *name, int size) {
    if (!name || !*name || length(name) > 32)
        return 0;
    for (const char *p = name; *p; p++)
        if (*p < ' ' || *p == '\\' || *p == '/' || *p == ':' || *p == '*' || *p == '?' || *p == '"' ||
            *p == '<' || *p == '>' || *p == '|' || (*p == '.' && p == name))
            return 0;
    copy(out, "Apps\\Data\\", size);
    copy(out + length(out), names[chosen], size - length(out));
    copy(out + length(out), "\\", size - length(out));
    copy(out + length(out), name, size - length(out));
    return 1;
}

typedef struct { u32 magic, size, sum; } Saved;
static u32 add_up(const u8 *p, u32 n, u32 sum) {
    while (n--)
        sum = (sum << 5 | sum >> 27) + *p++;
    return sum;
}

static int sys_save(const char *name, const void *data, int size) {
    char path[128];
    u32 vol = main_volume();
    if (size < 0 || !data_path(path, name, sizeof path))
        return 0;
    fs_mkdir(vol, "Apps\\Data", 1);           /* these fail harmlessly if they exist */
    int cut = length(path) - length(name) - 1;
    path[cut] = 0;
    fs_mkdir(vol, path, 1);
    path[cut] = '\\';
    int f = fs_open(vol, path, 2);
    if (f < 0)
        return 0;
    Saved h = { 0x31564153, size, add_up(data, size, 1) };
    int ok = fs_write(f, &h, sizeof h) == sizeof h && (!size || fs_write(f, data, size) == size);
    fs_flush(f);
    return fs_close(f) == 0 && ok;
}

static int sys_load(const char *name, void *data, int size) {
    char path[128];
    Saved h;
    if (size < 0 || !data_path(path, name, sizeof path))
        return 0;
    int f = fs_open(main_volume(), path, 1);
    if (f < 0)
        return 0;
    int ok = fs_read(f, &h, sizeof h) == sizeof h && h.magic == 0x31564153 && h.size == (u32)size;
    if (ok && size) {
        ok = fs_read(f, data, size) == size && add_up(data, size, 1) == h.sum;
        if (!ok)
            for (int i = 0; i < size; i++)
                ((u8 *)data)[i] = 0;
    }
    fs_close(f);
    return ok;
}

static void os_path(char *out, const char *path, int size) {
    copy(out, *path == '/' ? path + 1 : path, size);
    for (; *out; out++)
        if (*out == '/')
            *out = '\\';
}
static int sys_read_file(const char *path, int offset, void *data, int size) {
    char p[200];
    os_path(p, path, sizeof p);
    int f = fs_open(main_volume(), p, 1);
    if (f < 0)
        return -1;
    int n = 0;
    if (offset >= 0 && (!offset || fs_seek(f, offset, -1) >= 0))
        n = fs_read(f, data, size);
    fs_close(f);
    return n < 0 ? 0 : n;      /* the OS calls reading at the end an error */
}
static int sys_list_folder(const char *path, int index, char *name, int size) {
    char p[200], entry[256];
    os_path(p, path, sizeof p);
    int d = dir_open(main_volume(), p, 0), found = 0;
    if (d < 0)
        return 0;
    while (!found && dir_read(d, entry, sizeof entry) >= 0)
        if (entry[0] != '.' && index-- == 0) {
            copy(name, entry, size);
            found = 1;
        }
    dir_close(d);
    int n = length(p);
    if (found && n + length(entry) + 1 < (int)sizeof p) {
        p[n] = '\\';
        copy(p + n + !!n, entry, sizeof p - n - 1);
        u32 info[STAT_SIZE / 4 + 1];
        if (!fs_stat(main_volume(), p, (u8 *)info) && STAT_FOLDER((u8 *)info))
            found = 2;
    }
    return found;
}

/* ---- borrowing the song cache ---- */
#if LEND
#define STRIDE (0x40000 + 4)             /* a block and the word in front of it */

static void give_back(void) {
    if (!lent)
        return;
    Pool *p = song_pool;
    u8 *first = lent - sizeof(Block);
    Block *chain = 0;
    for (int i = blocks - 1; i >= 0; i--) {
        Block *b = (Block *)(first + i * STRIDE);
        ((u32 *)b)[-1] = between[i];
        *b = (Block){ chain, p, p->size, p->size };
        chain = b;
    }
    pool_lock(POOL_LOCK);
    pool_return(chain);
    pool_unlock(POOL_LOCK);
    lent = 0;
}

/* Get the blocks that aren't in use, keep enough of them in a row, and return the others. */
static int borrow(int size) {
    if (!have_other())
        return 0;
    Block **got = (Block **)other;               /* no slide is on now */
    Pool *p = song_pool;
    int n = 0, need = (size + sizeof(Block) + STRIDE - 1) / STRIDE, start = -1;
    if (p->magic != POOL_MAGIC || p->stride + 4 != STRIDE)
        return 0;
    cache_purge(song_cache, 0);
    pool_lock(POOL_LOCK);
    while (n < MAX_BLOCKS) {
        Block *b = pool_take(p);
        if (!b)
            break;
        int i = n++;
        for (; i && got[i - 1] > b; i--)
            got[i] = got[i - 1];
        got[i] = b;
    }
    for (int i = 0, run = 0; i < n && start < 0; i++) {
        run = i && (u8 *)got[i] - (u8 *)got[i - 1] == STRIDE ? run + 1 : 1;
        if (run == need)
            start = i - need + 1;
    }
    Block *chain = 0;
    for (int i = n - 1; i >= 0; i--)
        if (start < 0 || i < start || i >= start + need) {
            got[i]->next = chain;
            chain = got[i];
        }
    pool_return(chain);
    pool_unlock(POOL_LOCK);
    if (start < 0)
        return 0;
    for (int i = 0; i < need; i++)
        between[i] = ((u32 *)got[start + i])[-1];
    blocks = need;
    lent = (u8 *)(got[start] + 1);
    lent_size = need * STRIDE - 4 - sizeof(Block);
    return 1;
}

#else
static void give_back(void) {}
#endif

static void *sys_memory(int *size) {
    if (size)
        *size = spare_size;
    return spare;
}

static void sys_screen(const u8 *rows) {
    if (!port)
        return;
    int top = full ? 0 : SLIDE_TOP;
    u32 *to = (u32 *)(PICTURE + top * PICTURE_W), *end = to + (full ? FULL_H : SCREEN_H) * (ROW_BYTES / 4);
    if ((u32)rows & 3)
        for (u8 *t = (u8 *)to; t < (u8 *)end;)
            *t++ = *rows++;
    else
        for (const u32 *from = (const u32 *)rows; to < end;)
            *to++ = *from++;
}

#ifndef BUTTONS
/* The buttons are on the wheel, which the OS reads: remember what it says */
static int held_down;
static void note_key(int code, int down) {
    static const u8 KEY[] = { K_PREV, K_MENU, K_PLAY, K_NEXT, K_SELECT };
    for (int i = 0; i < 5; i++)
        if (KEY[i] == code)
            held_down = down ? held_down | 1 << i : held_down & ~(1 << i);
}
static int sys_held(void) { return held_down; }
#else
static int sys_held(void) {
    static const u8 PIN[] = { 3, 4, 2, 0, 1 };        /* in the order of PREVIOUS, MENU, ... */
    u32 pins = BUTTONS;
    int down = 0;
    for (int i = 0; i < 5; i++)
        down |= !(pins >> PIN[i] & 1) << i;
    return down;
}
#endif

/* ---- sound in the headphones ---- */
#if SOUND == 1
enum { RING_SIZE = RING_END - RING_START, PIECE = 64, PIECE_SIZE = PIECE * 8 };    /* a sample is two frames of 4 bytes */
static void (*fill_sound)(short *, int);
static int sounding, ahead_by;

static void sound_off(void) {
    if (sounding)
        i2s_stop(1);
    sounding = 0;
}

/* Keep the ring filled a little way ahead: further each time it runs dry */
static void more_sound(void) {
    if (!sounding)
        return;
    u32 to = RING_WRITE;
    int ahead = to - RING_READ;
    if (ahead < 0)
        ahead += RING_SIZE;
    if (!ahead && ahead_by < RING_SIZE / 3)
        ahead_by += ahead_by / 2;
    for (; ahead < ahead_by; ahead += PIECE_SIZE) {
        short s[PIECE];
        fill_sound(s, PIECE);
        u32 *p = (u32 *)to;
        for (int i = 0; i < PIECE; i++, p += 2)
            p[0] = p[1] = (u16)s[i] | (u32)s[i] << 16;
        to = (u32)p == RING_END ? RING_START : (u32)p;
        RING_WRITE = to;
    }
}

static int clock_runs(void) {
    u32 from = USEC, was = PORT_D & 0x40;
    for (int changes = 0; USEC - from < 1000;)
        if ((PORT_D & 0x40) != was && (was ^= 0x40, ++changes == 4))
            return 1;
    return 0;
}

/* Where the ring ends is in r8 as only that interrupt sees it, and the OS doesn't set it until the first song.
 * So the first time it runs, it goes by way of three more instructions. */
static int start_sound(void) {
    static const u32 WAY[] = { 0xe59f8004, 0xe59fa004, 0xea000007, RING_END, 0x40017704 };
        /* ldr r8, =RING_END; ldr r10, =RING_READ, which is what the first one did; b to the second */
    u32 first = SOUND_IRQ[0], from;
    if (first >> 12 != 0xe59fa)
        return 0;
    for (int i = 0; i < 5; i++)
        SOUND_IRQ[i - 10] = WAY[i];
    SOUND_IRQ[0] = 0xeafffff4;
    i2s_start(1);
    for (from = USEC; RING_READ == RING_START && USEC - from < 3000;)
        ;
    SOUND_IRQ[0] = first;
    return RING_READ != RING_START;
}

static int sys_sound(void (*fill)(short *, int)) {
    int music = player_state(player);
    if (!fill || music == 1 || !(PORT_C & 1)) {
        sound_off();
        return 0;
    }
    fill_sound = fill;
    int asleep = !(CODEC[9] & 1) || CODEC[6] & 0x98 || (CODEC[8] & 0x1ff) != 0xe3;
    if (sounding && SECOND_IRQS & 0x20 && !asleep)
        return 1;
    sound_off();
    if (music) {
        player_stop(player);
        return 0;
    }
    if (I2S || SECOND_IRQS & 0x20)       /* still stopping */
        return 0;
    if (asleep) {
        int left = CODEC_LEVELS[0], right = CODEC_LEVELS[1];
        codec_open(8);
        codec_volume(2, left, right);
    }
    if (!clock_runs())
        return 0;
    RING_READ = RING_WRITE = RING_START;
    RING_NEXT = 0;
    sounding = 1;
    ahead_by = 20 * PIECE_SIZE;          /* 58 ms */
    more_sound();
    if (start_sound())
        return 1;
    sound_off();
    return 0;
}

#elif SOUND == 2
#include "sound_dma.c"
#else
static void sound_off(void) {}
static void more_sound(void) {}
static int sys_sound(void (*fill)(short *, int)) { return 0; }
#endif

static const iPod interface = {
    API_VERSION, sys_fill, sys_text, sys_image, sys_redraw, sys_title, sys_tone, sys_millis,
    sys_random, sys_format, sys_use_menu, sys_quit, sys_save,
    sys_load, sys_read_file, sys_list_folder, sys_text_width, sys_take_buttons,
    sys_memory, sys_screen, sys_held, sys_full_screen,
    sys_sound,
    sys_arrow, sys_click,
    MODEL != 3,
};

/* ---- the menu ---- */
#if MUSIC
#include "nowplaying.c"
#include "artists.c"
#else
#include "nomusic.c"
#endif

static int is_dir(const char *name) {
    char path[PATH + NAME + 1];
    u32 info[STAT_SIZE / 4 + 1];
    sys_format(path, "%s\\%s", folder, name);
    return !fs_stat(main_volume(), path, (u8 *)info) && STAT_FOLDER((u8 *)info);
}

static void find_apps(void) {
    char entry[256];
    count = 0;
    int d = dir_open(main_volume(), folder, 0);
    if (d < 0)
        return;
    while (count < MAX_APPS && dir_read(d, entry, sizeof entry) >= 0) {
        int n = length(entry), i;
        int program = n > 4 && !compare(entry + n - 4, ".app");
        if (program)
            entry[n -= 4] = 0;
        /* a Mac leaves files like ._Snake.app beside the real ones */
        if (entry[0] == '.' || n >= NAME)
            continue;
        if (!program && ((!depth && (!compare(entry, "System") || !compare(entry, "Data"))) || !is_dir(entry)))
            continue;
        for (i = count++; i > 0 && compare(names[i - 1], entry) > 0; i--) {
            copy(names[i], names[i - 1], NAME);
            is_folder[i] = is_folder[i - 1];
        }
        copy(names[i], entry, NAME);
        is_folder[i] = !program;
    }
    dir_close(d);
}

static void show_list(void) {
    mode = LIST;
    app = 0;
    wheel_left = 0;
    sys_title(depth ? folder + above[depth - 1].cut + 1 : folder, "");
    sys_redraw();
}

static void show_message(const char *s) {
    message = s;
    mode = MESSAGE;
    sys_redraw();
}

static void open_folder(void) {
    int n = length(folder);
    if (depth == DEPTH || n + length(names[chosen]) + 2 > PATH) {
        show_message("Too many folders");
        return;
    }
    start_slide(1);
    above[depth].chosen = chosen;
    above[depth].top = top;
    above[depth++].cut = n;
    sys_format(folder + n, "\\%s", names[chosen]);
    chosen = top = 0;
    find_apps();
    show_list();
}

static void leave_folder(void) {
    start_slide(0);
    depth--;
    folder[above[depth].cut] = 0;
    chosen = above[depth].chosen;
    top = above[depth].top;
    find_apps();
    show_list();
}

static void close_app(void) {
    if (mode != STOPPING)                /* then the list is still on the screen */
        start_slide(0);
    waited = 0;
    if (app && app->stop)
        app->stop();
    sound_off();
    give_back();
    if (full)
        sys_full_screen(0);
    show_list();
}

static const char STOP_FIRST[] = "";     /* not a problem yet: the music has to stop */

static const char *load_app(void) {
    char path[PATH + NAME + 5];
    AppHeader head, *h = &head;
    u8 *to = PROGRAM;
    sys_format(path, "%s\\%s.app", folder, names[chosen]);
    int f = fs_open(main_volume(), path, 1);
    if (f < 0)
        return "Can't open this app";
    const char *problem = 0;
    if (fs_read(f, h, sizeof *h) != sizeof *h || h->magic != APP_MAGIC)
        problem = "This isn't an app";
    else if (h->api > API_VERSION)
        problem = "Needs a newer system";
    else if (h->memory && h->api < 3)    /* made on 26 December 2026, when version 2 was two things */
        problem = "Needs building again";
    else if (h->program > 0x1000000 || h->zeroed > 0x1000000 || h->relocs > 0x400000 || h->memory > 0x2000000)
        problem = "This app is damaged";
    if (problem) {
        fs_close(f);
        return problem;
    }
    u32 body = h->program + h->relocs * 4, all = h->program + h->zeroed;
    all = ((all > body ? all : body) + 31) & ~31;
    int big = all + sizeof *h > APP_ROOM;
#if LEND
    if (h->memory || big) {
        int busy = player_state(player) || song_pool->in_use;
        if (busy && waited < 150) {
            if (!waited && player_state(player))
                player_stop(player);
            cache_purge(song_cache, 0);
            fs_close(f);
            return STOP_FIRST;
        }
        if (!borrow(h->memory + (big ? all : 0))) {
            fs_close(f);
            return "Not enough memory";
        }
        spare = lent;
        spare_size = lent_size;
        if (big) {
            to = lent;
            spare += all;
            spare_size -= all;
        }
    }
#else
    if (h->memory || big) {
        fs_close(f);
        return "Not on this iPod yet";
    }
#endif
    int n = fs_read(f, to, body);
    fs_close(f);
    if (n != (int)body || h->main > body || add_up(to, body, 1) != h->sum) {
        give_back();
        return "This app is damaged";
    }
    u32 *at = (u32 *)(to + h->program);
    for (u32 i = 0; i < h->relocs; i++)
        *(u32 *)(to + at[i]) += (u32)to;
    for (u32 i = 0; i < h->zeroed; i++)
        to[h->program + i] = 0;
    app = (const App *)(to + h->main);
    return 0;
}

static void after_app(void) {
    if (quitting && mode == RUNNING) {
        quitting = 0;
        close_app();
    }
}

static void open_app(void) {
    const char *problem = load_app();
    sys_title(names[chosen], "");
    if (problem == STOP_FIRST) {
        waited++;
        mode = STOPPING;
        return;
    }
    waited = 0;
    start_slide(1);
    if (problem) {
        show_message(problem);
    } else {
        mode = RUNNING;
        menu_used = quitting = buttons_taken = 0;
        clock_at = USEC;
        clock_us = clock_ms = 0;
        *app->ipod = &interface;
        if (app->start)
            app->start();
        after_app();
    }
    sys_redraw();
}

static void scroll(int delta) {
    int was = chosen;
    wheel_left += delta;
    for (; wheel_left >= NOTCH; wheel_left -= NOTCH)
        chosen += chosen < count - 1;
    for (; wheel_left <= -NOTCH; wheel_left += NOTCH)
        chosen -= chosen > 0;
    if (chosen < top)
        top = chosen;
    if (chosen >= top + ROWS)
        top = chosen - ROWS + 1;
    if (chosen != was) {
        os_click();
        sys_redraw();
    }
}

static void draw_list(void) {
    if (!count && depth) {
        sys_text("Nothing in here", SCREEN_W / 2, MIDDLE, FONT_MENU, CENTER, BLACK);
        return;
    }
    if (!count) {
        sys_text("No apps yet", SCREEN_W / 2, MIDDLE - 8, FONT_MENU, CENTER, BLACK);
        sys_text("Copy some into the Apps folder", SCREEN_W / 2, MIDDLE + 12, FONT_SMALL, CENTER, BLACK);
        return;
    }
    int w = count > ROWS ? SCREEN_W - 10 : SCREEN_W;
    for (int i = 0; i < ROWS && top + i < count; i++) {
        int on = top + i == chosen, y = 1 + i * ROW, shade = on ? WHITE : BLACK;
        if (on)
            sys_fill(0, y, w, ROW, BLACK);
        sys_text(names[top + i], 6, y + 1, FONT_MENU, LEFT, shade);
        sys_fill(w - 14, y, 14, ROW, on ? BLACK : WHITE);
        sys_fill(w, y, SCREEN_W - w, ROW, WHITE);              /* long names run on into the gap before the bar */
        sys_arrow(w, y, shade);
    }
    if (count > ROWS) {
        /* as Apple's: down to the last row, and the line under the title is its top */
        sys_fill(SCREEN_W - 9, 0, 9, LIST_H, BLACK);
        sys_fill(SCREEN_W - 8, 0, 7, LIST_H - 1, WHITE);
        int room = LIST_H - 3, bar = room * ROWS / count;
        sys_fill(SCREEN_W - 7, 1 + (room - bar) * top / (count - ROWS), 5, bar, BLACK);
    }
}

/* ---- called by the loader ---- */
static void on_open(View *v) {
    int from_song = held_in_now_playing;
#if MUSIC
    held_in_now_playing = 0;
#endif
    for (char *p = bss_start; p < bss_end; p++)
        *p = 0;
    titles[0][0] = titles[1][0] = 0;
    view = v;
    rng = USEC;
    find_label();
    if (from_song && open_actions()) {
        press_used = 1;                  /* Select is still down */
        return;
    }
    copy(folder, "Apps", PATH);
    find_apps();
    show_list();
}

static void on_draw(View *v) {
    Port p;
    Rect r;
    port_init(&p);
    port_attach(v, &p);
    view_bounds(v, &r);
    if (full) {
        port_attach(window(), &p);
        r = (Rect){ 0, 0, PICTURE_H, SCREEN_W };
        port_target(&p, SCREEN_BITS, &r);
    }
    port_clip(&p, &r);
    port = &p;
    if (mode == LIST || mode == STOPPING)
        draw_list();
    else if (mode == MESSAGE)
        sys_text(message, SCREEN_W / 2, MIDDLE, FONT_MENU, CENTER, BLACK);
    else if (mode == RUNNING && app->draw)
        app->draw();
    port = 0;
    port_free(&p, 0);
    if (full) {
        r.bottom = SLIDE_TOP;
        show_picture(0, &r);
    }
    new_picture();
}

static int press(int k) {
    static const u8 KEY[] = { K_PREV, K_MENU, K_PLAY, K_NEXT, K_SELECT };
    int b = 0;
    while (b < 5 && KEY[b] != k)
        b++;
    if (mode == RUNNING) {
        int used = b < 5 && (b != MENU || menu_used) && app->button && app->button(b);
        after_app();
        if (used || mode != RUNNING || b != MENU)
            return used || b == SELECT || (b < 5 && buttons_taken);
    }
    if (mode != LIST && (b == MENU || (mode == MESSAGE && b == SELECT))) {
        close_app();
        return 1;
    }
    if (mode == LIST && b == SELECT) {
        if (actions)
            act();
        else if (count && is_folder[chosen])
            open_folder();
        else if (count)
            open_app();
        return 1;
    }
    if (mode == LIST && b == MENU && depth) {
        leave_folder();
        return 1;
    }
    return 0;
}

static void on_wheel(int d) {
    if (mode == LIST)
        scroll(d);
    else if (mode == RUNNING && app->wheel)
        app->wheel(d);
    after_app();
}

/* Apps stand still meanwhile, and so does their clock */
static void on_slide(void) {
    u32 step = (USEC - slide_began) / SLIDE_US;
    if (step >= sizeof SLID)
        step = sizeof SLID - 1;
    if (SLID[step] != slid)
        slide_to(SLID[step]);
    clock_at = USEC;
    if (slid == PICTURE_W) {
        slide = STILL;
        if (wheel_waiting)
            on_wheel(wheel_waiting);
        wheel_waiting = 0;
    }
}

static int on_event(View *v, Msg *m) {
    if (m->what == M_KEY || m->what == M_PLAY || m->what == M_LEAVE)
        end_slide();
    switch (m->what) {
    case M_TICK:
        if (V_VISIBLE(v) && (!actions || !act_later())) {
            /* The OS counts in 10 ms, from here, so asking for 20 makes a busy app wait 30. Ask twice as often,
             * and leave out those that come early. */
            static u32 ticked;
            u32 now = USEC;
            more_sound();
            if (now - ticked < 17000) {
                ;
            } else if (ticked = now, slide == SLIDING) {
                on_slide();
            } else if (mode == STOPPING) {
                open_app();
            } else if (mode == RUNNING) {
                run_clock();
                if (app->tick)
                    app->tick();
                after_app();
            }
            timer_period(V_TIMER(v), 0x0a);
            timer_start(V_TIMER(v));
        }
        return 1;
    case M_WHEEL: {
        int d = wheel_delta(m);
        if (slide == SLIDING)
            wheel_waiting += d;
        else
            on_wheel(d);
        return 1;
    }
    case M_PLAY:
        if (V_RUN(v) != 2) {
            V_RUN(v) = 2;
            press(K_SELECT);
        }
        break;
    case M_LEAVE:
        if (mode == RUNNING)
            close_app();
        slide = STILL;
        return_label();
        break;
    case M_KEY:
        press_used = press(m->code >> 16);
        if (press_used) {
            if (m->code >> 16 != K_MENU)
                cancel_hold();
            return 1;
        }
    }
    return view_event(v, m);
}

static const char *on_title(int right) { return titles[right != 0]; }

/* Menu leaves Apps only from the top of the list. Elsewhere it is passed on as an ordinary key.
 * The OS looks up what to do by key code when a button is let go: skip a track, pause, or go back
 * for Menu. If the press was used, the code is blanked so that it finds nothing. */
static int on_key(View *v, int c, Msg *m) {
    if (c == 0)
        menu_held = mode != LIST || depth;
    int is_menu = c == 0 || c == 1 || c == 4, down = c == 0 || c == 2;
    if (c != 5)
        select_down = c == 2;
#ifndef BUTTONS
    if (c < 4)
        note_key(m->code >> 16, down);
#endif
    if (!down && (is_menu ? menu_held : press_used))
        m->code &= 0xff00ffff;
    if (!is_menu || !menu_held)
        return c;
    return c == 0 ? 2 : c == 1 ? 3 : 5;
}

extern char file_size[];
__attribute__((section(".header"), used)) const System header = {
    SYSTEM_MAGIC, (u32)file_size, on_open, on_draw, on_event, on_title, on_key,
};

#if MUSIC
#include "music.c"
#endif
