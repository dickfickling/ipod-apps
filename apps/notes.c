/* Notes: reads the text files in the iPod's Notes folder, like the original did, but up
 * to 20 KB of each rather than 4. Understands <title>, <br>, <p> and the common
 * entities; other tags are left out. Links are shown as plain text. */
#include "ipod.h"

enum { ROW = 18, ROWS = LIST_H / ROW, LINE = 14, LINES = LIST_H / LINE, WIDTH = SCREEN_W - 12, MAX = 100, SIZE = 40000, DEPTH = 5 };

typedef struct { char file[48], name[32]; u8 folder; } Item;
static Item items[MAX];
static char path[160], text[SIZE + 1];
static u16 lines[2000];                 /* where each line starts */
static int count, chosen, top, reading, first, line_count, turned;
static int depth, came_from[DEPTH];

static int length(const char *s) {
    int n = 0;
    while (s[n])
        n++;
    return n;
}
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int starts(const char *s, const char *with) {   /* ignoring case */
    for (; *with; s++, with++)
        if (lower(*s) != *with)
            return 0;
    return 1;
}
static int before(const Item *a, const Item *b) {
    const char *x = a->name, *y = b->name;
    while (*x && lower(*x) == lower(*y))
        x++, y++;
    return lower((u8)*x) < lower((u8)*y);
}
static void copy(char *to, const char *from, int size) {
    int i = 0;
    for (; from[i] && i < size - 1; i++)
        to[i] = from[i];
    while (from[i] && i && (from[i] & 0xc0) == 0x80)   /* keep characters whole */
        i--;
    to[i] = 0;
}

/* The note's own title, if it starts with one */
static void find_title(Item *it) {
    char head[96], full[210];
    ipod->format(full, "%s/%s", path, it->file);
    int n = ipod->read_file(full, 0, head, sizeof head - 1), i = 0;
    head[n > 0 ? n : 0] = 0;
    while (head[i] == ' ' || head[i] == '\n' || head[i] == '\r')
        i++;
    if (!starts(head + i, "<title>"))
        return;
    char *t = head + i + 7;
    for (i = 0; t[i] && t[i] != '<' && t[i] != '\n' && t[i] != '\r'; i++)
        ;
    t[i] = 0;
    if (i)
        copy(it->name, t, sizeof it->name);
}

static void show_title(void) {
    const char *t = path;
    for (const char *p = path; *p; p++)
        if (*p == '/')
            t = p + 1;
    ipod->title(reading ? items[chosen].name : t, 0);
}

static void open_folder(void) {
    char name[64];
    Item it;
    count = top = 0;
    for (int i = 0, kind; count < MAX && (kind = ipod->list_folder(path, i, name, sizeof name)); i++) {
        if (length(name) >= (int)sizeof it.file)
            continue;
        copy(it.file, name, sizeof it.file);
        copy(it.name, name, sizeof it.name);
        it.folder = kind == 2;
        if (!it.folder)
            find_title(&it);
        int j = count++;
        for (; j > 0 && before(&it, &items[j - 1]); j--)
            items[j] = items[j - 1];
        items[j] = it;
    }
}

/* Is it all well-formed UTF-8? If not it's taken to be Latin-1. */
static int is_utf8(const u8 *s) {
    while (*s) {
        int more = *s < 0x80 ? 0 : *s >= 0xc2 && *s < 0xe0 ? 1 : *s >= 0xe0 && *s < 0xf0 ? 2 : *s >= 0xf0 ? 3 : -1;
        if (more < 0)
            return 0;
        for (s++; more; more--)
            if ((*s++ & 0xc0) != 0x80)
                return 0;
    }
    return 1;
}

/* Reads a note into text[], leaving out the tags */
static void read_note(const char *full) {
    static const struct { const char *name, *is; } E[] = {
        { "&amp;", "&" }, { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&nbsp;", " " },
    };
    static char raw[SIZE / 2 + 1];
    int n = ipod->read_file(full, 0, raw, sizeof raw - 1), out = 0;
    if (n < 0)
        n = 0;
    raw[n] = 0;
    int utf8 = is_utf8((u8 *)raw) || n == sizeof raw - 1;
    for (int i = raw[0] == '\xef' ? 3 : 0; i < n; i++) {
        char *s = raw + i;
        int c = (u8)*s;
        if (c == '<' && ((lower(s[1]) >= 'a' && lower(s[1]) <= 'z') || s[1] == '/' || s[1] == '!')) {
            if (starts(s, "<title>"))
                while (i < n && !starts(raw + i, "</title>"))
                    i++;
            if (starts(s, "<br") || starts(s, "<p>"))
                text[out++] = '\n';
            while (i < n && raw[i] != '>')
                i++;
            if (starts(s, "<title>") && raw[i + 1] == '\r')
                i++;
            if (starts(s, "<title>") && raw[i + 1] == '\n')
                i++;
            continue;
        }
        if (c == '&') {
            int k = 0;
            while (k < 5 && !starts(s, E[k].name))
                k++;
            if (k < 5) {
                text[out++] = E[k].is[0];
                i += length(E[k].name) - 1;
                continue;
            }
        }
        if (c == '\r') {
            if (s[1] == '\n')
                continue;
            c = '\n';
        }
        if (c == '\t')
            c = ' ';
        if (c >= 0x80 && !utf8) {
            text[out++] = 0xc0 | c >> 6;
            c = 0x80 | (c & 0x3f);
        }
        text[out++] = c;
    }
    text[out] = 0;
}

static int width_at(const char *s, int *bytes) {
    static u8 known[128];                /* width + 1 */
    char one[5];
    int n = 0;
    do
        one[n] = s[n];
    while (++n < 4 && (s[n] & 0xc0) == 0x80);
    one[n] = 0;
    *bytes = n;
    if (n > 1)
        return ipod->text_width(one, FONT_SMALL);
    if (!known[(int)*one])
        known[(int)*one] = ipod->text_width(one, FONT_SMALL) + 1;
    return known[(int)*one] - 1;
}

static void wrap(void) {
    int i = 0;
    line_count = 0;
    while (text[i] && line_count < 2000) {
        lines[line_count++] = i;
        int x = 0, space = 0, n;
        while (text[i] && text[i] != '\n') {
            x += width_at(text + i, &n);
            if (text[i] == ' ')
                space = i + 1;
            else if (x > WIDTH) {
                if (space)
                    i = space;
                break;
            }
            i += n;
        }
        if (text[i] == '\n' && !(space == i && x > WIDTH))
            i++;
    }
}

static void start(void) {
    copy(path, "Notes", sizeof path);
    open_folder();
    show_title();
}

static void draw_bar(int at, int shown, int total) {
    if (total <= shown)
        return;
    ipod->fill(SCREEN_W - 9, 0, 9, LIST_H, BLACK);
    ipod->fill(SCREEN_W - 8, 0, 7, LIST_H - 1, WHITE);
    int room = LIST_H - 3, bar = room * shown / total;
    if (bar < 6)
        bar = 6;
    ipod->fill(SCREEN_W - 7, 1 + (room - bar) * at / (total - shown), 5, bar, BLACK);
}

static void draw(void) {
    char s[120];
    if (reading) {
        for (int i = 0; i < LINES + 1 && first + i < line_count; i++) {
            int from = lines[first + i], n = 0;
            int to = first + i + 1 < line_count ? lines[first + i + 1] : from + 119;
            for (; from + n < to && n < 119 && text[from + n] && text[from + n] != '\n'; n++)
                s[n] = text[from + n];
            s[n] = 0;
            ipod->text(s, 2, 2 + i * LINE, FONT_SMALL, LEFT, BLACK);
        }
        draw_bar(first, LINES, line_count);
        return;
    }
    if (!count)
        ipod->text("No notes", SCREEN_W / 2, SCREEN_H / 2 - 9, FONT_MENU, CENTER, BLACK);
    int w = count > ROWS ? SCREEN_W - 10 : SCREEN_W;
    for (int i = 0; i < ROWS && top + i < count; i++) {
        Item *it = &items[top + i];
        int on = top + i == chosen, y = 1 + i * ROW, shade = on ? WHITE : BLACK;
        ipod->fill(0, y, w, ROW, on ? BLACK : WHITE);
        ipod->text(it->name, 6, y + 1, FONT_MENU, LEFT, shade);
        ipod->fill(w - 14, y, 14, ROW, on ? BLACK : WHITE);
        ipod->fill(w, y, SCREEN_W - w, ROW, WHITE);              /* long names run on into the gap before the bar */
        if (it->folder)
            ipod->arrow(w, y, shade);
    }
    draw_bar(top, ROWS, count);
}

static void wheel(int n) {
    int notch = reading ? 3 : 6, by, was = chosen;
    turned += n;
    by = turned / notch;
    turned -= by * notch;
    if (reading) {
        int last = line_count > LINES ? line_count - LINES : 0;
        first += by;
        first = first < 0 ? 0 : first > last ? last : first;
    } else {
        chosen += by;
        chosen = chosen > count - 1 ? count - 1 : chosen;
        chosen = chosen < 0 ? 0 : chosen;
        if (chosen < top)
            top = chosen;
        if (chosen >= top + ROWS)
            top = chosen - ROWS + 1;
    }
    if (chosen != was)
        ipod->click();
    if (by)
        ipod->redraw();
}

static int button(int b) {
    int end = length(path);
    turned = 0;
    if (b == SELECT && !reading && count) {
        Item *it = &items[chosen];
        if (end + length(it->file) + 2 > (int)sizeof path || (it->folder && depth == DEPTH))
            return 1;
        ipod->format(path + end, "/%s", it->file);
        if (it->folder) {
            came_from[depth++] = chosen;
            chosen = 0;
            open_folder();
        } else {
            read_note(path);
            path[end] = 0;
            wrap();
            first = 0;
            reading = 1;
        }
    } else if (b == MENU) {
        if (!reading) {
            while (path[--end] != '/')
                ;
            path[end] = 0;
            open_folder();
            chosen = came_from[--depth];
            top = chosen < ROWS ? 0 : chosen - ROWS + 1;
        }
        reading = 0;
    } else {
        return b == SELECT;
    }
    show_title();
    ipod->use_menu(reading || depth);
    ipod->redraw();
    return 1;
}

APP(.start = start, .draw = draw, .wheel = wheel, .button = button);
