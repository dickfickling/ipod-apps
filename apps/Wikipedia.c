/* Wikipedia, from files that tools/wikipedia.py makes (it says what's in them). Search by turning the wheel through
 * the letters; Next goes to the results. Reading: the wheel scrolls, Next and Previous go from link to link, Select
 * opens one, or shows the contents if none is marked. Menu goes back, and Play still plays and pauses the music. */
#include "ipod.h"

enum { ROOM = 32 * 1024, PAGE = 4096, KEPT = 4, PER_FILE = (64 << 20) / PAGE, LINES = 1900, TOC = 2900, RECENT = 12, DEEP = 24, NAME = 44 };
enum { LINE_H = 13, SHOWN = SCREEN_H / LINE_H, WIDTH = SCREEN_W - 6, HOME_ROWS = (SCREEN_H - 17) / 18, LIST_ROWS = LIST_H / 18, HEADING = 0x8000 };
#define FOLDER "Apps/Data/Wikipedia/"
typedef struct { int file, place, idx; } Spot;                 /* an article: which text file, where its block is, which part of it */
typedef struct { Spot spot; int part, at; char name[NAME]; } Visit;    /* and how far in */
typedef struct { Spot spot; char key[64], name[84]; } Entry;
enum { HOME, SEARCH, RESULTS, READ, CONTENTS, MISSING };

static struct { char magic[4]; u32 root, depth, leaves, articles, titles; char name[32], date[16]; } info;
static struct { int count; Visit seen[RECENT]; } past;         /* newest first */
static int screen, row, turned, from_search;
static char note[40];
static int note_until;

/* ---- letters ---- */
static int length(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void copy(char *to, const char *from, int size) {       /* whole letters only */
    int n = 0;
    while (from[n] && n < size - 1) n++;
    if (from[n]) while (n && (from[n] & 0xc0) == 0x80) n--;
    for (int i = 0; i < n; i++) to[i] = from[i];
    to[n] = 0;
}
static int compare(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (u8)*a - (u8)*b; }
static int begins(const char *s, const char *with) { while (*with) if (*s++ != *with++) return 0; return 1; }
static int get16(const u8 *p) { return p[0] | p[1] << 8; }
static u32 get32(const u8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static void make_key(const char *s, char *to) {                /* as key() in tools/wikipedia.py */
    static const char FOLD[] = "aaaaaa\0ceeeeiiiidnooooo ouuuuy\0\0aaaaaa\0ceeeeiiiidnooooo ouuuuy\0y";
    int n = 0, gap = 0;
    while (*s && n < 60) {
        int c = (u8)*s++, more = 0;
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (c == 0xc3) {
            int k = *s++ & 63;
            c = FOLD[k];
            if (k == 6 || k == 38) c = 'a', more = 'e';
            if (k == 30 || k == 62) c = 't', more = 'h';
            if (k == 31) c = 's', more = 's';
        } else if (c == 0xe2 && (u8)s[0] == 0x80 && (u8)s[1] == 0x99) { s += 2; continue; }
        else if (c >= 0x80) { while ((*s & 0xc0) == 0x80) s++; c = ' '; }
        else if (c == '\'') continue;
        else if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) c = ' ';
        if (c == ' ') { gap = n > 0; continue; }
        if (gap) to[n++] = ' ', gap = 0;
        if (n < 60) to[n++] = c;
        if (more && n < 60) to[n++] = more;
    }
    while (n && to[n - 1] == ' ') n--;
    to[n] = 0;
}

/* ---- the index ---- */
static u8 kept[KEPT][PAGE];
static int kept_n[KEPT] = { -1, -1, -1, -1 }, kept_at[KEPT], uses;
static const u8 *index_block(int n) {
    int old = 0;
    char path[48];
    for (int i = 0; i < KEPT; i++) {
        if (kept_n[i] == n) { kept_at[i] = ++uses; return kept[i]; }
        if (kept_at[i] < kept_at[old]) old = i;
    }
    ipod->format(path, FOLDER "index%02d", n / PER_FILE);
    kept_n[old] = n, kept_at[old] = ++uses;
    if (ipod->read_file(path, n % PER_FILE * PAGE, kept[old], PAGE) != PAGE) kept[old][0] = kept[old][1] = 0;
    return kept[old];
}
/* the next entry of a block: its key goes on from the last one's */
static const u8 *read_entry(const u8 *p, Entry *e, int leaf, int *child) {
    int same = p[0], n = p[1];
    p += 2;
    for (int i = 0; i < n && same + i < 63; i++) e->key[same + i] = p[i];
    e->key[same + n < 63 ? same + n : 63] = 0;
    p += n;
    if (!leaf) { *child = get32(p); return p + 4; }
    n = *p++;
    if (n == 0 || n == 255) {
        copy(e->name, e->key, sizeof e->name);
        for (int i = 0; e->name[i] && (!i || n); i++) if ((!i || e->name[i - 1] == ' ') && e->name[i] >= 'a' && e->name[i] <= 'z') e->name[i] -= 32;
    } else {
        for (int i = 0; i < n; i++) e->name[i] = p[i];
        e->name[n] = 0;
        p += n;
    }
    e->spot = (Spot){ get16(p), get32(p + 2), p[6] };
    return p + 7;
}
typedef struct { int leaf, n; } Cursor;
static int entry_at(Cursor *c, Entry *e) {                     /* 0 past either end */
    while (c->n < 0) {
        if (c->leaf <= 0) return 0;
        c->n += get16(index_block(--c->leaf));
    }
    for (;;) {
        if (c->leaf >= (int)info.leaves) return 0;
        int count = get16(index_block(c->leaf));
        if (c->n < count) break;
        c->n -= count, c->leaf++;
    }
    const u8 *p = index_block(c->leaf) + 2;
    for (int i = 0; i <= c->n; i++) p = read_entry(p, e, 1, 0);
    return 1;
}
static Cursor find(const char *key) {                          /* the first title that isn't before it */
    static Entry e;
    int at = info.root;
    Cursor c;
    for (u32 d = 0; d < info.depth; d++) {
        const u8 *p = index_block(at);
        int count = get16(p), to = 0, child = 0;
        p += 2;
        for (int i = 0; i < count; i++) {
            p = read_entry(p, &e, 0, &child);
            if (i && compare(e.key, key) >= 0) break;
            to = child;
        }
        at = to;
    }
    c.leaf = at, c.n = 0;
    const u8 *p = index_block(at);
    int count = get16(p);
    p += 2;
    for (; c.n < count; c.n++) {
        p = read_entry(p, &e, 1, 0);
        if (compare(e.key, key) >= 0) break;
    }
    return c;
}

/* ---- unpacking: raw deflate, whole blocks. The packed bytes sit at the end of the same room. ---- */
static u8 text[ROOM];
static const u8 *in;
static u32 bits;
static int held_bits;
typedef struct { u16 count[16], symbol[288]; } Codes;
static int take(int n) {
    while (held_bits < n) bits |= (u32)(in < text + ROOM ? *in++ : 0) << held_bits, held_bits += 8;
    int v = bits & ((1u << n) - 1);
    bits >>= n, held_bits -= n;
    return v;
}
static int decode(const Codes *c) {
    int code = 0, first = 0, at = 0;
    for (int n = 1; n < 16; n++) {
        if (!held_bits) bits = in < text + ROOM ? *in++ : 0, held_bits = 8;
        code |= bits & 1, bits >>= 1, held_bits--;
        int k = c->count[n];
        if (code - k < first) return c->symbol[at + code - first];
        at += k, first = (first + k) << 1, code <<= 1;
    }
    return -1;
}
static void make_codes(Codes *c, const u8 *sizes, int n) {
    u16 at[16];
    for (int i = 0; i < 16; i++) c->count[i] = 0;
    for (int i = 0; i < n; i++) c->count[sizes[i]]++;
    c->count[0] = 0, at[1] = 0;
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + c->count[i];
    for (int i = 0; i < n; i++) if (sizes[i]) c->symbol[at[sizes[i]]++] = i;
}
static int unpack(void) {                                      /* how many bytes come out; 0 if something's wrong */
    static const u16 LEN[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const u16 FAR[] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const u8 ORDER[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    static Codes words, places;
    static u8 sizes[320];
    int out = 0, last;
    bits = held_bits = 0;
    do {
        last = take(1);
        int kind = take(2);
        if (kind == 0) {
            bits = held_bits = 0;
            int n = in + 4 <= text + ROOM ? get16(in) : 0;
            in += 4;
            while (n-- && in < text + ROOM && text + out < in) text[out++] = *in++;
            continue;
        }
        if (kind == 3) return 0;
        if (kind == 1) {
            for (int i = 0; i < 288; i++) sizes[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            for (int i = 0; i < 30; i++) sizes[288 + i] = 5;
            make_codes(&words, sizes, 288), make_codes(&places, sizes + 288, 30);
        } else {
            int a = take(5) + 257, b = take(5) + 1, n = take(4) + 4, i;
            if (a > 286 || b > 30) return 0;
            for (i = 0; i < 19; i++) sizes[ORDER[i]] = i < n ? take(3) : 0;
            make_codes(&words, sizes, 19);
            for (i = 0; i < a + b;) {
                int s = decode(&words), with = 0, times;
                if (s < 0) return 0;
                if (s < 16) { sizes[i++] = s; continue; }
                if (s == 16) { if (!i) return 0; with = sizes[i - 1], times = 3 + take(2); }
                else times = s == 17 ? 3 + take(3) : 11 + take(7);
                if (i + times > a + b) return 0;
                while (times--) sizes[i++] = with;
            }
            make_codes(&places, sizes + a, b), make_codes(&words, sizes, a);
        }
        for (;;) {
            int s = decode(&words);
            if (s < 0) return 0;
            if (s == 256) break;
            if (s < 256) { if (text + out >= in) return 0; text[out++] = s; continue; }
            if ((s -= 257) > 28) return 0;
            int n = LEN[s] + take(s < 8 || s == 28 ? 0 : (s - 4) >> 2), d = decode(&places);
            if (d < 0 || d > 29) return 0;
            d = FAR[d] + take(d < 4 ? 0 : (d - 2) >> 1);
            if (d > out || text + out + n > in) return 0;
            for (; n--; out++) text[out] = text[out - d];
        }
    } while (!last);
    return out;
}

/* ---- an article ---- */
static Spot here, top_spot;                                    /* the part that's open, and the article's first */
static int loaded_file = -1, loaded_place, packed, packed_before, part, parts, body, body_end, line_count, top, mark, toc_count, toc_size;
static char title[84];
static u16 lines[LINES + 1];                                   /* where each begins in `text`; HEADING: in big letters */
static u8 toc[TOC];                                            /* the headings, as in the file */
static u8 wide[3][96], accents[3][96];                         /* letters' widths */
static int is_mark(int c) { return c == 2 || c == 4; }

static int letter(const u8 *p, int font, int *size) {          /* its width, and its bytes */
    int c = *p;
    char s[5];
    if (c < 0x80) { *size = 1; return c < 32 ? 0 : wide[font][c - 32]; }
    int n = c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4, k = n == 2 ? ((c & 31) << 6 | (p[1] & 63)) - 0xa0 : -1;
    *size = n;
    if (k >= 0 && k < 96 && accents[font][k]) return accents[font][k];
    for (int i = 0; i < n; i++) s[i] = p[i];
    s[n] = 0;
    int w = ipod->text_width(s, font);
    if (k >= 0 && k < 96) accents[font][k] = w;
    return w;
}
static int over_target(int i) {                                /* at a link's start: where its words begin */
    for (int j = i + 1; j < body_end && text[j] >= 32; j++) if (text[j + 1] == 3) return j + 2;
    return i + 1;
}
static void lay_out(void) {
    int i = body;
    line_count = 0;
    while (i < body_end && line_count < LINES) {
        int font = FONT_SMALL, x = 0, good = 0, size, start = i;
        if (text[i] == 5 || text[i] == 6 || (line_count && lines[line_count - 1] & HEADING && text[i - 1] != '\n')) font = FONT_MENU;
        lines[line_count++] = i | (font == FONT_MENU ? HEADING : 0);
        while (i < body_end && text[i] != '\n') {
            if (text[i] == 2) { i = over_target(i); continue; }
            int w = letter(text + i, font, &size);
            if (x + w > WIDTH && i > start && text[i] != ' ') { i = good ? good : i; break; }
            x += w;
            if (text[i] == ' ' || (text[i] == '-' && x < WIDTH) || (size == 3 && (text[i + 2] == 0x93 || text[i + 2] == 0x94) && text[i + 1] == 0x80 && x < WIDTH)) good = i + size;
            i += size;
        }
        if (i < body_end && text[i] == '\n') i++;
    }
    lines[line_count] = body_end;
}
static int line_of(int at) {                                   /* the line with this place in the text */
    int a = 0, b = line_count - 1;
    while (a < b) { int m = (a + b + 1) / 2; if ((lines[m] & ~HEADING) <= at) a = m; else b = m - 1; }
    return a;
}
static int load(Spot s, int idx_from_end) {
    char path[48];
    u8 head[8];
    if (s.file != loaded_file || s.place != loaded_place) {
        ipod->format(path, FOLDER "text%03d", s.file);
        loaded_file = -1;
        if (ipod->read_file(path, s.place, head, 8) != 8) return 0;
        packed = get32(head), packed_before = get32(head + 4);
        if (packed <= 0 || packed > ROOM - 1024) return 0;
        in = text + ROOM - packed;
        if (ipod->read_file(path, s.place + 8, text + ROOM - packed, packed) != packed || !unpack()) return 0;
        loaded_file = s.file, loaded_place = s.place;
    }
    if (idx_from_end) s.idx = text[0] - 1;
    if (s.idx >= text[0]) return 0;
    const u8 *p = text + get16(text + 1 + s.idx * 2);
    body_end = get16(text + 3 + s.idx * 2);
    here = s, part = p[0], parts = p[1];
    int n = p[2];
    for (int i = 0; i < n && i < 83; i++) title[i] = p[3 + i];
    title[n] = 0;
    p += 3 + n;
    int count = *p++;
    const u8 *from = p;
    for (int i = 0; i < count; i++) p += 4 + p[3];
    if (!part) {
        top_spot = s, toc_count = count, toc_size = p - from;
        if (toc_size > TOC) toc_count = 0;
        else for (int i = 0; i < toc_size; i++) toc[i] = from[i];
    }
    body = p - text;
    mark = -1, top = 0;
    lay_out();
    return 1;
}
static int next_part(void) {
    Spot s = here;
    if (part + 1 >= parts) return 0;
    if (++s.idx >= text[0]) s.idx = 0, s.place += packed + 8;
    return load(s, 0);
}
static int last_part(void) {
    Spot s = here;
    if (!part) return 0;
    if (s.idx) { s.idx--; return load(s, 0); }
    s.place -= packed_before + 8;
    return load(s, 1);
}
static void go_part(int n, int at) {                           /* `at` counts from where the part's words begin */
    while (part < n && next_part()) { }
    while (part > n && last_part()) { }
    top = line_of(body + at);
}
static void name_it(void) {
    static char s[84];
    int size, w = 0, i = 0;
    while (title[i]) {
        w += letter((const u8 *)title + i, FONT_MENU, &size);
        if (w > 118) break;
        i += size;
    }
    copy(s, title, i + 1);
    if (title[i]) copy(s + length(s), "…", 8);
    ipod->title(s, "");
}
static Visit now_at(void) {
    Visit v = { top_spot, part, line_count ? (lines[top] & ~HEADING) - body : 0, "" };
    copy(v.name, title, NAME);
    return v;
}
static void remember(void) {
    Visit v = now_at();
    int i = 0;
    while (i < past.count && (past.seen[i].spot.file != v.spot.file || past.seen[i].spot.place != v.spot.place || past.seen[i].spot.idx != v.spot.idx)) i++;
    if (i == past.count && past.count < RECENT) past.count++;
    if (i == RECENT) i--;
    for (; i > 0; i--) past.seen[i] = past.seen[i - 1];
    past.seen[0] = v;
}
static void say(const char *s) { copy(note, s, sizeof note); note_until = ipod->millis() + 1500; }
static int open(Spot s, int to_part, int at) {
    if (!load(s, 0)) { say("That can't be read"); return 0; }
    go_part(to_part, at);
    screen = READ, turned = 0;
    name_it(), remember();
    return 1;
}
static struct { Spot spot; int part, at, mark; } trail[DEEP];
static int deep;
static void push(void) {
    Visit v = now_at();
    if (deep == DEEP) { for (int i = 1; i < DEEP; i++) trail[i - 1] = trail[i]; deep--; }
    trail[deep].spot = v.spot, trail[deep].part = v.part, trail[deep].at = v.at, trail[deep++].mark = mark;
}
static void go_home(void) { screen = HOME, row = turned = 0; ipod->title("Wikipedia", ""); }

/* ---- links ---- */
static int in_view(int i) { int l = line_of(i); return l >= top && l < top + SHOWN; }
static void next_link(void) {
    int i = mark >= 0 && in_view(mark) ? mark + 1 : lines[top] & ~HEADING, bottom = top + SHOWN < line_count ? top + SHOWN : line_count;
    for (; i < body_end; i++) if (text[i] == 2) break;
    if (i < body_end && line_of(i) < bottom + 3) {
        mark = i;
        while (!in_view(over_target(i))) top++;
        return;
    }
    mark = -1;
    if (bottom < line_count) top = bottom - 1;                 /* none near: a page on */
    else next_part();
}
static void last_link(void) {
    int i = mark >= 0 && in_view(mark) ? mark - 1 : (top + SHOWN < line_count ? lines[top + SHOWN] & ~HEADING : body_end) - 1;
    for (; i >= body; i--) if (text[i] == 2) break;
    if (i >= body && line_of(i) >= top - 3) {
        mark = i;
        while (!in_view(over_target(i))) top--;
        return;
    }
    mark = -1;
    if (top) top = top > SHOWN - 1 ? top - SHOWN + 1 : 0;
    else if (last_part()) top = line_count > SHOWN ? line_count - SHOWN : 0;
}
static void follow(void) {
    static Entry e, found;
    char want[84], key[64];
    int n = 0, i = mark + 1, have = 0;
    for (; i < body_end && text[i] >= 32 && n < 83; i++) want[n++] = text[i];
    want[n] = 0;
    if (want[0] >= 'a' && want[0] <= 'z') want[0] -= 32;
    else if ((u8)want[0] == 0xc3 && (u8)want[1] >= 0xa0 && (u8)want[1] != 0xb7) want[1] -= 32;
    make_key(want, key);
    Cursor c = find(key);
    for (; entry_at(&c, &e) && !compare(e.key, key); c.n++) {  /* several can differ only in capitals */
        if (!have) found = e, have = 1;
        if (!compare(e.name, want)) { found = e; break; }
    }
    if (!have) { say("Not in this copy"); return; }
    push();
    if (!open(found.spot, 0, 0)) deep--;
}

/* ---- search ---- */
static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyz 0123456789";
enum { CHOICES = sizeof LETTERS - 1, ROWS = (SCREEN_H - 42) / 13 };
static char typed[28];
static int choice, asked;                                      /* asked: how many letters we've looked up */
static u8 useless[CHOICES];                                    /* 1: no title goes on with it */
static Cursor first_hit;
static struct { Spot spot; char name[NAME]; } hits[ROWS + 1];
static int hit_count, picked;
static void fill_hits(int check) {                             /* check: only titles that begin with what's typed */
    static Entry e;
    Cursor c = first_hit;
    hit_count = 0;
    while (hit_count < ROWS + (screen == RESULTS) && entry_at(&c, &e) && (!check || begins(e.key, typed))) {
        hits[hit_count].spot = e.spot;
        copy(hits[hit_count++].name, e.name, NAME);
        c.n++;
    }
}
static void look(void) {
    for (int i = 0; i < CHOICES; i++) useless[i] = 0;
    asked = typed[0] ? 0 : CHOICES;
    first_hit = find(typed), picked = 0;
    fill_hits(1);
}
static void ask_letter(void) {                                 /* one at a time, between ticks */
    static Entry e;
    char s[30];
    int n = length(typed), i = (choice + (asked & 1 ? -(asked + 1) / 2 : asked / 2) + CHOICES * 2) % CHOICES;
    copy(s, typed, sizeof s);
    s[n] = LETTERS[i], s[n + 1] = 0;
    if (LETTERS[i] == ' ' && (!n || typed[n - 1] == ' ')) useless[i] = 1;
    else {
        Cursor c = find(s);
        useless[i] = !(entry_at(&c, &e) && begins(e.key, s));
    }
    asked++;
}
static void turn_letters(int by) {
    int i = choice;
    for (int n = 0; n < CHOICES; n++) { i = (i + by + CHOICES) % CHOICES; if (!useless[i]) { choice = i; return; } }
}
static void open_search(void) { screen = SEARCH, turned = 0; ipod->title("Search", ""); look(); }

/* ---- the app ---- */
static int home_rows(void) { return 2 + past.count; }
static void random_one(void) {
    static Entry e;
    Cursor c = { ipod->random(info.leaves), 0 };
    c.n = ipod->random(get16(index_block(c.leaf)));
    if (entry_at(&c, &e)) deep = 0, from_search = 0, open(e.spot, 0, 0);
}
static void start(void) {
    char s[2] = { 0, 0 };
    ipod->use_menu(1);
    for (int f = 0; f < 3; f++) for (int i = 0; i < 96; i++) s[0] = 32 + i, wide[f][i] = i == 95 ? 0 : ipod->text_width(s, f);
    if (!ipod->load("recent", &past, sizeof past) || past.count < 0 || past.count > RECENT) past.count = 0;
    go_home();
    if (ipod->read_file(FOLDER "info", 0, &info, sizeof info) != sizeof info || info.magic[0] != 'I' || info.magic[3] != '1') screen = MISSING;
    info.name[31] = info.date[15] = 0;
}
static void stop(void) {
    if (screen == READ || screen == CONTENTS) remember();
    ipod->save("recent", &past, sizeof past);
}
static void tick(void) {
    if (note[0] && (int)ipod->millis() > note_until) note[0] = 0, ipod->redraw();
    if (screen == SEARCH && asked < CHOICES) { ask_letter(); if (asked == CHOICES || useless[choice]) { if (useless[choice]) turn_letters(1); ipod->redraw(); } }
}
static int toc_rows(void) { return toc_count + 1; }
static const u8 *toc_at(int n) { const u8 *p = toc; while (n--) p += 4 + p[3]; return p; }
static int button(int b) {
    int used = 1;
    if (b == PLAY && screen != SEARCH) return 0;               /* the music's */
    switch (screen) {
    case MISSING:
        if (b == MENU) ipod->quit(); else used = 0;
        break;
    case HOME:
        if (b == MENU) ipod->quit();
        else if (b != SELECT) used = 0;
        else if (row == 0) choice = typed[0] = 0, open_search();
        else if (row == 1) random_one();
        else { Visit v = past.seen[row - 2]; deep = from_search = 0; open(v.spot, v.part, v.at); }
        break;
    case SEARCH: {
        int n = length(typed);
        if (b == SELECT && n < (int)sizeof typed - 1 && !useless[choice]) {
            typed[n] = LETTERS[choice], typed[n + 1] = 0;
            look();
        } else if (b == PREVIOUS && n) {
            for (int i = 0; i < CHOICES; i++) if (LETTERS[i] == typed[n - 1]) choice = i;
            typed[n - 1] = 0;
            look();
        } else if ((b == NEXT || b == PLAY) && hit_count) screen = RESULTS, picked = turned = 0, fill_hits(0);
        else if (b == MENU) go_home();
        break;
    }
    case RESULTS:
        if (b == MENU || b == PREVIOUS) open_search();
        else if (b == SELECT && hit_count) deep = 0, from_search = 1, open(hits[picked].spot, 0, 0);
        break;
    case READ:
        if (b == NEXT) next_link();
        else if (b == PREVIOUS) last_link();
        else if (b == SELECT) {
            if (mark >= 0 && in_view(mark)) follow();
            else if (toc_count) {
                screen = CONTENTS, turned = row = 0;           /* on the heading we're under */
                for (int i = 0; i < toc_count; i++) { const u8 *p = toc_at(i); if (p[0] < part || (p[0] == part && body + get16(p + 1) <= (lines[top] & ~HEADING))) row = i + 1; }
            } else say("No headings here");
        } else if (b == MENU) {
            remember();
            if (deep) {
                int m;
                deep--, m = trail[deep].mark;
                if (open(trail[deep].spot, trail[deep].part, trail[deep].at)) mark = m;
            } else if (from_search) { screen = RESULTS, turned = 0; ipod->title("Search", ""); }
            else go_home();
        }
        break;
    case CONTENTS:
        if (b == SELECT) {
            if (row) { const u8 *p = toc_at(row - 1); go_part(p[0], get16(p + 1)); } else go_part(0, 0);
            screen = READ, turned = 0;
        } else if (b == MENU) screen = READ, turned = 0;
        else used = 0;
        break;
    }
    ipod->redraw();
    return used;
}
static void scroll(int by) {
    int most = line_count > SHOWN ? line_count - SHOWN : 0;
    if (by > 0 && top >= most) { if (next_part()) top = 0; return; }
    if (by < 0 && !top) { if (last_part()) top = line_count > SHOWN ? line_count - SHOWN : 0; return; }
    top = top + by < 0 ? 0 : top + by > most ? most : top + by;
}
static void wheel(int n) {
    int each = screen == READ ? 3 : screen == SEARCH ? 4 : 5, rows = screen == HOME ? home_rows() : screen == CONTENTS ? toc_rows() : 0;
    if ((n > 0) != (turned > 0)) turned = 0;
    turned += n;
    int was = picked + row, first = first_hit.n;
    while (turned >= each || turned <= -each) {
        int by = turned > 0 ? 1 : -1;
        turned -= by * each;
        if (screen == READ) scroll(by);
        else if (screen == SEARCH) turn_letters(by);
        else if (screen == RESULTS) {
            if (picked + by >= 0 && picked + by < hit_count) picked += by;
            else {                                             /* the list goes on, past what was typed */
                static Entry e;
                Cursor was = first_hit, c = first_hit;
                c.n += by;
                if ((by > 0 && hit_count <= ROWS) || !entry_at(&c, &e)) { first_hit = was; continue; }
                first_hit = c, fill_hits(0);
                if (picked >= hit_count) picked = hit_count - 1;
            }
        } else if (row + by >= 0 && row + by < rows) row += by;
    }
    if (picked + row != was || first_hit.n != first) ipod->click();
    ipod->redraw();
}

/* ---- drawing ---- */
static void list_row(int y, const char *s, int inset, int on, int arrow) {
    if (on) ipod->fill(0, y, SCREEN_W, 18, BLACK);
    ipod->text(s, 6 + inset, y + 1, FONT_MENU, LEFT, on ? WHITE : BLACK);
    if (arrow) {
        ipod->fill(SCREEN_W - 12, y, 12, 18, on ? BLACK : WHITE);
        ipod->arrow(SCREEN_W, y, on ? WHITE : BLACK);
    }
}
static int first_shown(int rows, int shown) { int f = row - shown / 2; return rows <= shown || f < 0 ? 0 : f > rows - shown ? rows - shown : f; }
static void draw_line(int n, int y) {
    char s[96];
    int i = lines[n] & ~HEADING, end = lines[n + 1] & ~HEADING, font = lines[n] & HEADING ? FONT_MENU : FONT_SMALL, x = 1, w = 0, k = 0, link = 0, size, on = 0;
    for (int j = i - 1; j >= body && text[j] != '\n' && text[j] != 4; j--) if (text[j] == 2) { link = 1, on = j == mark; break; }    /* a link goes on from the line above */
    for (;;) {
        int c = i < end ? text[i] : 0;
        if (!c || c == '\n' || is_mark(c) || k > 88) {
            s[k] = 0;
            if (k) {
                if (on) ipod->fill(x - 1, y, w + 1, LINE_H, BLACK);
                ipod->text(s, x, font == FONT_MENU ? y - 1 : y, font, LEFT, on ? WHITE : BLACK);
                if (link && !on) ipod->fill(x, y + 11, w - 1, 1, DARK);
            }
            x += w, w = k = 0;
            if (!c || c == '\n') return;
            if (c == 2) { link = 1, on = i == mark; i = over_target(i); continue; }
            if (c == 4) { link = on = 0; i++; continue; }
        }
        w += letter(text + i, font, &size);
        while (size--) { if (text[i] >= 32) s[k++] = text[i]; i++; }
    }
}
static void draw(void) {
    char s[64];
    if (screen == MISSING) {
        ipod->text("There's no Wikipedia yet.", SCREEN_W / 2, 18, FONT_SMALL, CENTER, BLACK);
        ipod->text("On your computer, run", SCREEN_W / 2, 40, FONT_SMALL, CENTER, BLACK);
        ipod->text("tools/wikipedia.py", SCREEN_W / 2, 56, FONT_SMALL, CENTER, BLACK);
        ipod->text("from ipod-apps", SCREEN_W / 2, 72, FONT_SMALL, CENTER, BLACK);
    } else if (screen == HOME) {
        int from = first_shown(home_rows(), HOME_ROWS);
        for (int i = from; i < home_rows() && i < from + HOME_ROWS; i++) list_row((i - from) * 18, i == 0 ? "Search" : i == 1 ? "Random Article" : past.seen[i - 2].name, 0, i == row, i < 2);
        ipod->fill(0, HOME_ROWS * 18 + 1, SCREEN_W, 1, LIGHT);
        ipod->format(s, "%s, %s. CC BY-SA", info.name, info.date);
        if (ipod->text_width(s, FONT_TINY) > SCREEN_W - 4) ipod->format(s, "%s. CC BY-SA", info.name);
        ipod->text(s, SCREEN_W / 2, HOME_ROWS * 18 + 5, FONT_TINY, CENTER, BLACK);
    } else if (screen == CONTENTS) {
        int from = first_shown(toc_rows(), LIST_ROWS);
        for (int i = from; i < toc_rows() && i < from + LIST_ROWS; i++) {
            int inset = 0;
            if (i) {
                const u8 *p = toc_at(i - 1);
                int n = p[3], k = 0;
                for (int j = 0; j < n; j++) if (k || p[4 + j] != ' ') s[k++] = p[4 + j]; else inset += 5;
                s[k] = 0;
            } else copy(s, "Beginning", sizeof s);
            list_row((i - from) * 18, s, inset, i == row, 0);
        }
    } else if (screen == SEARCH || screen == RESULTS) {
        int w = ipod->text_width(typed, FONT_MENU), y = 21;
        ipod->text(typed, 6, 1, FONT_MENU, LEFT, BLACK);
        if (screen == SEARCH) {
            s[0] = LETTERS[choice], s[1] = 0;
            if (LETTERS[choice] != ' ') ipod->text(s, 7 + w, 1, FONT_MENU, LEFT, BLACK);
            ipod->fill(7 + w, 16, 8, 2, BLACK);
            y = 42;
            ipod->fill(0, 20, SCREEN_W, 19, BLACK);
            int left = 0;
            for (int i = 0; i < CHOICES; i++) left += !useless[i];
            for (int side = -1; side < 2; side += 2)       /* each only once, when there are few */
                for (int n = 1, i = choice; n < 6 && n <= (left - (side < 0)) / 2; n++) {
                    int tries = 0;
                    do i = (i + side + CHOICES) % CHOICES; while (useless[i] && ++tries < CHOICES);
                    if (i == choice || tries >= CHOICES) break;
                    s[0] = LETTERS[i] == ' ' ? '_' : LETTERS[i];
                    ipod->text(s, SCREEN_W / 2 + side * (4 + n * 14), 22, FONT_MENU, CENTER, WHITE);
                }
            ipod->fill(SCREEN_W / 2 - 9, 20, 18, 19, WHITE), ipod->fill(SCREEN_W / 2 - 9, 20, 18, 1, BLACK), ipod->fill(SCREEN_W / 2 - 9, 38, 18, 1, BLACK);
            s[0] = LETTERS[choice] == ' ' ? '_' : LETTERS[choice];
            ipod->text(s, SCREEN_W / 2, 22, FONT_MENU, CENTER, BLACK);
        } else ipod->fill(0, 18, SCREEN_W, 1, BLACK);
        if (!hit_count) ipod->text("No such title", SCREEN_W / 2, SCREEN_H / 2 + 7, FONT_SMALL, CENTER, BLACK);
        for (int i = 0; i < hit_count && i < (screen == SEARCH ? ROWS : ROWS + 1); i++, y += screen == SEARCH ? 13 : 14) {
            int on = screen == RESULTS && i == picked;
            if (on) ipod->fill(0, y, SCREEN_W, 14, BLACK);
            ipod->text(hits[i].name, 6, y, FONT_SMALL, LEFT, on ? WHITE : BLACK);
        }
    } else {
        for (int i = 0; i < SHOWN && top + i < line_count; i++) draw_line(top + i, i * LINE_H + 1);
        /* how far through all of it */
        int all = parts * 64, at = part * 64 + (line_count > SHOWN ? top * 64 / line_count : 0), size = line_count > SHOWN ? 64 * SHOWN / line_count : 64;
        if (parts > 1 || line_count > SHOWN) ipod->fill(SCREEN_W - 3, 0, 1, SCREEN_H, LIGHT), ipod->fill(SCREEN_W - 4, at * SCREEN_H / all, 3, size * SCREEN_H / all + 4, BLACK);
    }
    if (note[0]) {
        int w = ipod->text_width(note, FONT_SMALL) + 16;
        ipod->fill((SCREEN_W - w) / 2, 42, w, 22, BLACK);
        ipod->text(note, SCREEN_W / 2, 46, FONT_SMALL, CENTER, WHITE);
    }
}
APP(start, draw, tick, button, wheel, stop);
