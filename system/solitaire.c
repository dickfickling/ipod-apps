/* In Apple's Solitaire, holding Select sends every card that can go up to the four piles at the top, from the columns and
 * the turned cards, as often as that lets another go. A card that was face down is turned up, as always, but stays: seeing
 * it is part of the game, and the next long press can take it. It uses the game's own functions and rules. Not while a card
 * is in the hand. */
#define GAME          ((u8 *)0x41fea8)
enum { G_TURNED = 0x5c, G_TOP = 0x90, G_COLUMNS = 0x160, G_HAND = 0x304, G_PLACES = 0x33c, G_PLACE_COUNT = 0x340,
       G_CHOSEN = 0x354, G_PLAYING = 0x360, PILE_SIZE = 0x34 };
#define pile_count    OS(0x043b30, int, u8 *pile)
#define pile_last     OS(0x08349c, u8 *, u8 *pile)            /* the last card, or the pile's place if it's empty */
#define pile_take     OS(0x062088, u8 *, u8 *pile)            /* that card, off the pile */
#define pile_put      OS(0x036788, void, u8 *pile, u8 *card)
#define pile_turn_up  OS(0x06b14c, void, u8 *pile, int)       /* its last card */
#define card_suit     OS(0x082cdc, int, u8 *card)             /* 0 for a pile's place */
#define card_rank     OS(0x080924, int, u8 *card)             /* 1 to 13 */
#define card_is_up    OS(0x077bfc, int, u8 *card)
#define card_mark     OS(0x0dc440, void, u8 *card, int on)    /* where the hand is */
enum { SOLITAIRE = 0x2002, SOLITAIRE_KEY = 0x1ffa };         /* the script that sets the screen up, and what its keys do */

/* The end of what the game does for a press: has it been won, draw it, and work out where the hand can go. That starts in the
 * middle of a function, with the game in r4 and the hand's pile in r6. */
void game_moved(u8 *game, u8 *hand);
__asm__(".section .text.game_moved,\"ax\",%progbits\n .global game_moved\ngame_moved: push {r3-r7, lr}\n mov r4, r0\n mov r6, r1\n"
        " ldr pc, =0x33cf0\n .ltorg\n .text\n");

static int goes_up(u8 *card) {
    for (int i = 0; i < 4; i++) {
        u8 *top = GAME + G_TOP + i * PILE_SIZE, *last = pile_last(top);
        int suit = card_suit(last);
        if (suit ? suit == card_suit(card) && card_rank(card) == card_rank(last) + 1 : card_rank(card) == 1)
            return top - GAME;
    }
    return 0;
}

static int all_up(void) {
    u8 *g = GAME;
    if (!g[G_PLAYING] || pile_count(g + G_HAND))
        return 0;
    u32 *places = (u32 *)(g + G_PLACES);
    u32 vt = places[0];
    u8 **(*place)(u32 *, int) = (void *)(vt + *(u32 *)(vt + 0x3c));
    u8 *marked = WORD(g, G_PLACE_COUNT) ? *place(places, WORD(g, G_CHOSEN)) : 0;
    int moved = 0, turned = 0;                                /* turned: columns that showed a new card */
    for (int again = 1; again;) {
        again = 0;
        for (int i = 0; i < 8; i++) {                         /* the last is the turned cards */
            u8 *from = g + (i < 7 ? G_COLUMNS + i * PILE_SIZE : G_TURNED);
            int to = pile_count(from) && !(turned >> i & 1) ? goes_up(pile_last(from)) : 0;
            if (!to)
                continue;
            if (!moved && marked)
                card_mark(marked, 0);
            pile_put(g + to, pile_take(from));
            if (i < 7 && pile_count(from) && !card_is_up(pile_last(from))) {
                pile_turn_up(from, 1);
                turned |= 1 << i;
            }
            moved = again = 1;
        }
    }
    if (moved) {
        os_click();
        game_moved(g, g + G_HAND);
    }
    return 1;
}

/* From on_script. The game does things when a button comes up, so that one must not reach it after a long press. */
static void solitaire(int id, Msg *m) {
    static int held KEEP = 0;
    u8 *nav;
    if (id == SOLITAIRE && (nav = navigator()))
        bind_key(nav, WHEN_HELD, K_SELECT, SOLITAIRE_KEY);
    if (id != SOLITAIRE_KEY || m->code >> 16 != K_SELECT)
        return;
    if (m->what == M_HELD) {
        held = held || all_up();
    } else if (m->what == M_UP) {
        if (held)
            m->what = M_HELD;                                 /* which it ignores */
        held = 0;
    }
}
