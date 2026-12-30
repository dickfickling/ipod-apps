/* The album in Now Playing on the minis. Their OS fetches it, and has the 4G's code to show it, but the screen's layout
 * has two lines of text and not three. Change the layout in the resources: the text goes
 * up 3 pixels and gets a third line, and the block with the progress bar starts below that instead of behind it, with
 * what's in it moved up as much, so that it stays where it was. The OS makes the lines once, about 2 s after it
 * starts, and only moves them later, so this has to run before that: when the first song is read. */
enum { VIEW = 'V' << 24 | 'i' << 16 | 'e' << 8 | 'w', ALBUM_LINE = 0x3322, CHAPTER_LINE = 0x5005, LINE = 0x58, TITLE = 0x68,
       PLACE = 9, HEIGHT = 15 };                                /* the words that say how far down, and how high */

static u32 texts[2][(4 + TITLE + 2 * LINE) / 4] KEEP = { { 1 } };

/* where a layout's place is in the resources: { id, offset, size } */
static u32 *layout(u32 id) {
    u32 *type = (u32 *)(RESOURCES + 12);
    while (type[0] != VIEW)
        type += 4;
    u32 *found = (u32 *)(RESOURCES + type[3]);
    while (found[0] != id)
        found += 3;
    return found;
}
/* the nth part of a layout, as words: its size, type, 'Str ' or so, id, ... */
static u32 *part(u32 id, int n) {
    u32 *p = (u32 *)(RESOURCES + WORD(RESOURCES, 4) + layout(id)[1]) + 1;
    while (n--)
        p += p[0] / 4 + 1;
    return p;
}

/* a third line for a layout with two, like the second and below it */
static int add_line(u32 id, u32 *to, u32 text) {
    u32 *entry = layout(id), *old = part(id, 0) - 1, n = entry[2] / 4;
    if (old[0] != 2 || entry[2] != 4 + TITLE + LINE)            /* not as it should be: leave it alone */
        return 0;
    for (u32 i = 0; i < n + LINE / 4; i++)
        to[i] = i < n ? old[i] : to[i - LINE / 4];
    to[n + 3] = text;
    to[0] = 3;
    entry[1] = (u32)to - RESOURCES - WORD(RESOURCES, 4);
    entry[2] += LINE;
    return 1;
}

static void add_album(void) {
    if (texts[0][0] == 3 || !add_line(0x3312, texts[0], ALBUM_LINE) || !add_line(0x3313, texts[1], CHAPTER_LINE))
        return;
    part(0x3308, 6)[PLACE] = 17;                                /* the text, from 20, and down to the next */
    part(0x3308, 5)[PLACE] = 26;                                /* the bar's block: so high, at the bottom. It was 41 */
    part(0x2634, 0)[PLACE] = 0;                                 /* the bar and times, from 15 */
    part(0x2637, 0)[PLACE] = part(0x2637, 2)[PLACE] = 0;        /* volume, from 13 */
    part(0x2639, 0)[HEIGHT] = 0;                                /* the line over the bar for chapters, now with the text */
    part(0x2639, 1)[PLACE] = 0;
    part(0x263a, 0)[PLACE] = 2;                                 /* stars, from 8 */
    part(0x263b, 0)[PLACE] = -26;                               /* from the bottom; was -28 */
}
