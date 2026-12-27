/* On a model where the changes to the music player haven't been done yet, this stands in for nowplaying.c and artists.c,
 * for music.c, and for borrowing memory and sound in the headphones. */
enum { held_in_now_playing = 0, actions = 0 };
static int select_down;
static int open_actions(void) { return 0; }
static int act_later(void) { return 0; }
static void act(void) {}
