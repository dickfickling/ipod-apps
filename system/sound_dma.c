/* Sound in the headphones on the click wheel iPods. The OS plays songs by DMA: when a piece has gone out, its driver tells an
 * object, which queues the next one. With no song loaded that sends silence, and after 7 s or so the driver switches itself off.
 * So this has Apple's own code switch everything on, waits until it sends silence, and then puts an object of its own in that
 * place. Taking it out again is all there is to stopping. */
enum { RING_SIZE = 0x8000, PIECE = 64, PIECE_SIZE = PIECE * 8 };      /* a sample is two frames of 4 bytes */
enum { MOST = 0x800, QUIET_SIZE = 0x200 };                            /* bytes to send at once */
#define UNCACHED      0x04000000                                       /* DMA doesn't see the caches */
#define RING_START    (SOUND_ROOM | UNCACHED)
#define RING_END      (RING_START + RING_SIZE)
#define NOTHING       RING_END                                         /* some silence */
#define OUTPUT        (*(u32 *)(AUDIO + AUDIO_OUTPUT))              /* objects in objects */
#define STREAM        ((volatile u8 *)*(u32 *)(OUTPUT + 0x18))
#define CHANNEL       (*(u32 **)(STREAM + 4))                          /* 0 before the first sound since the iPod started */
#define SILENT_FOR    STREAM[0x49]                                     /* pieces of silence in a row */
#define TELLS         (0x50 / 4)                                       /* where a channel has the object that it tells */
#define I2S           (*(volatile u32 *)0x70002800)
#define SAMPLES_GO    0x70002840
enum { I2S_READY = 0x200 };
enum { GO, STOP, PAUSE, GO_ON };                                      /* what to do, and then that's how it is */
#define HOW_IT_IS     (*(volatile u8 *)(OUTPUT + 0x39))
#define ON            (!(HOW_IT_IS % 3))

static void (*fill_sound)(short *, int);
static int sounding, ahead_by, starting, before;               /* before: how it was, when that was off */
static volatile u32 ring_read, ring_write;
static u32 was_told;
static u32 methods[1], me[1];                 /* the object. The OS's have tables of functions, counted from the table itself */

/* The next piece, when this one is done: one of the channel's own functions */
static void dma_start(u32 *channel, u32 from, u32 size) {
    u32 methods = channel[0];
    OS(methods + WORD(methods, 0x40), int, u32 *, u32 to, u32 from, u32 size)(channel, SAMPLES_GO, from, size);
}

/* In the interrupt */
static void next_piece(void *me, int what, u32 *channel) {
    u32 from = ring_read, to = ring_write, n = (to >= from ? to : RING_END) - from;
    if (!n) {
        dma_start(channel, NOTHING, QUIET_SIZE);
        return;
    }
    if (n > MOST)
        n = MOST;
    dma_start(channel, from, n);
    from += n;
    ring_read = from == RING_END ? RING_START : from;
}

/* Keep the ring filled a little way ahead: further each time it runs dry */
static void more_sound(void) {
    if (!sounding)
        return;
    u32 to = ring_write;
    int ahead = to - ring_read;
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
        ring_write = to;
    }
}

static void tell_audio(u32 vt, u32 what, u32 a, u32 b) {
    u32 m[8] = { vt, what, a, b };
    audio_message(AUDIO, m);
}

static void sound_off(void) {
    u32 *c = CHANNEL;
    if (sounding && c && c[TELLS] == (u32)me)
        c[TELLS] = was_told;
    if (before)                                                        /* the player expects to find it as it was */
        tell_audio(AUDIO_RUN, 11, before, 0);
    sounding = starting = before = 0;
}

/* As the OS does for a song, with silence for the first pieces: one to go and one to wait, or it's always a piece short */
static void switch_on(void) {
    u8 *music = (u8 *)WORD(WORD(LIBRARY, LIB_PREFS), PREFS_PLAYER);
    for (u32 *p = (u32 *)NOTHING; p < (u32 *)(NOTHING + QUIET_SIZE); p++)
        *p = 0;
    before = HOW_IT_IS;
    if (before == PAUSE) {
        tell_audio(AUDIO_RUN, 11, GO_ON, 0);
        return;
    }
    if (!(I2S & I2S_READY))
        set_volume(music, WORD(music, PLAYER_VOLUME), WORD(music, PLAYER_VOLUME + 4), 1);
    tell_audio(AUDIO_OPEN, 4, 0, 0x201);
    tell_audio(AUDIO_FORMAT, 5, 44100, 0);
    audio_write(AUDIO, NOTHING, QUIET_SIZE);
    audio_write(AUDIO, NOTHING, QUIET_SIZE);
    tell_audio(AUDIO_RUN, 11, GO, 0);
}

static int sys_sound(void (*fill)(short *, int)) {
    int music = player_state(player);
    u32 *c = CHANNEL;
    if (!fill || music == 1 || !(PORT_A & 0x80)) {
        sound_off();
        return 0;
    }
    fill_sound = fill;
    if (sounding && ON && c && c[TELLS] == (u32)me)
        return 1;
    sounding = 0;
    if (music) {
        player_stop(player);
        return 0;
    }
    if (!ON) {
        if (!starting)
            switch_on();
        starting = starting < 50 ? starting + 1 : 0;                    /* try again in a second */
        return 0;
    }
    if (!c || !SILENT_FOR)                                             /* the end of a song, perhaps */
        return 0;
    starting = 0;
    ring_read = ring_write = RING_START;
    for (u32 *p = (u32 *)NOTHING; p < (u32 *)(NOTHING + QUIET_SIZE); p++)
        *p = 0;
    sounding = 1;
    ahead_by = 20 * PIECE_SIZE;                                        /* 58 ms */
    more_sound();
    methods[0] = (u32)next_piece - (u32)methods;
    me[0] = (u32)methods;
    was_told = c[TELLS];
    c[TELLS] = (u32)me;
    return 1;
}
