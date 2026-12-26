/* A small synthesizer to go with ipod->sound(): notes and noises like an old game console's.
 *
 *     #include "chip.h"
 *     static void tick(void) {
 *         if (!ipod->sound(chip_fill)) ...            // no headphones, or a song's playing: use tone()
 *     }
 *     chip_note(0, SQUARE, 69, 90, 200, 20);          // voice 0: A above middle C, for 0.2 s
 *
 * and for a tune in the background, chip_play(tune, parts, speed), below. */
#pragma once
#include "ipod.h"

enum { SQUARE, PULSE, THIN, SAW, TRIANGLE, NOISE };            /* PULSE is a quarter on, THIN an eighth */
#ifndef CHIP_VOICES
#define CHIP_VOICES 8
#endif
enum { CHIP_RATE = 22050, CHIP_BLOCK = 32 };                   /* changes happen every 32 samples, 1.45 ms */
typedef struct {
    u32 at, step;                                              /* a whole turn is 2^32 */
    int level;                                                 /* loudness in 256ths, up to 127 << 8 */
    int fade, slide, blocks;                                   /* per block; blocks < 0: until chip_off */
    int shape;
} ChipVoice;
static ChipVoice chip_voices[CHIP_VOICES];

/* notes are numbered as in MIDI: 60 is middle C, 69 the A above it */
static u32 chip_step(int note) {
    static const u32 TOP[12] = { 1630727614, 1727695724, 1830429858, 1939272882, 2054588048, 2176760211,
                                 2306197109, 2443330725, 2588618730, 2742546010, 2905626283, 3078403812u };   /* 120 to 131 */
    if (note < 0) note = 0;
    if (note > 119) note = 119;
    return TOP[note % 12] >> (10 - note / 12);
}
/* volume: 0 to 127. fade: how fast it dies away, 0 not at all, 20 like a piano, 100 like a click. ms < 0: until chip_off */
static void chip_note(int voice, int shape, int note, int volume, int ms, int fade) {
    ChipVoice *v = &chip_voices[voice];
    v->shape = shape;
    v->step = chip_step(note);
    v->level = volume << 8;
    v->fade = fade;
    v->slide = 0;
    v->blocks = ms < 0 ? -1 : ms * 11 / 16 + 1;
}
/* make the voice's note go up or down as it plays, by 1024ths each 1.45 ms */
static void chip_slide(int voice, int by) { chip_voices[voice].slide = by; }
static void chip_off(int voice) { chip_voices[voice].fade = 200, chip_voices[voice].blocks = 20; }

/* A tune: parts play at once, over and over, each on its own voice, counted from 0. A part's notes are bytes: a note
 * (0 is a rest) and its length in beats of `speed` ms, ending with 255. */
typedef struct { const u8 *notes; int shape, volume, fade; } ChipPart;
static const ChipPart *chip_tune;
static int chip_parts, chip_speed;
static struct { int at, left; } chip_places[CHIP_VOICES];
static void chip_play(const ChipPart *parts, int count, int speed) {
    for (int i = 0; i < chip_parts; i++) chip_off(i);
    chip_tune = parts, chip_parts = parts ? count : 0, chip_speed = speed * CHIP_RATE / 1000;
    for (int i = 0; i < CHIP_VOICES; i++) chip_places[i].at = chip_places[i].left = 0;
}
static void chip_next(void) {
    for (int i = 0; i < chip_parts; i++) {
        const ChipPart *p = &chip_tune[i];
        for (chip_places[i].left -= CHIP_BLOCK; chip_places[i].left <= 0;) {
            const u8 *n = p->notes + chip_places[i].at;
            if (n[0] == 255) { chip_places[i].at = 0; continue; }
            if (n[0]) chip_note(i, p->shape, n[0], p->volume, -1, p->fade);
            else chip_off(i);
            chip_places[i].left += n[1] * chip_speed;
            chip_places[i].at += 2;
        }
    }
}

/* add one voice's next block to the samples */
static void chip_add(ChipVoice *v, short *s) {
    u32 at = v->at, step = v->step;
    int up = v->level >> 5, down = -up;                        /* 1016 at most */
    switch (v->shape) {
    case SQUARE: for (int i = 0; i < CHIP_BLOCK; i++, at += step) s[i] += at >> 31 ? up : down; break;
    case PULSE: for (int i = 0; i < CHIP_BLOCK; i++, at += step) s[i] += at >> 30 ? down : up; break;
    case THIN: for (int i = 0; i < CHIP_BLOCK; i++, at += step) s[i] += at >> 29 ? down : up; break;
    case SAW: up = v->level >> 8; for (int i = 0; i < CHIP_BLOCK; i++, at += step) s[i] += ((int)at >> 24) * up >> 4; break;
    case TRIANGLE: up = v->level >> 8; for (int i = 0; i < CHIP_BLOCK; i++, at += step) s[i] += (((int)(at ^ (u32)((int)at >> 31)) - 0x40000000) >> 23) * up >> 4; break;
    default: {
        static u32 bits = 0x1ace5eed;
        for (int i = 0; i < CHIP_BLOCK; i++) {
            u32 was = at;
            at += step;
            if (at < was) bits = (bits >> 1) ^ (-(bits & 1) & 0xa3000000);
            s[i] += bits & 1 ? up : down;
        }
    } }
    v->at = at;
    v->level -= (v->level * v->fade >> 10) + (v->fade > 0);
    if (v->level < 0) v->level = 0;
    if (v->slide) v->step += (int)(v->step >> 10) * v->slide;
    if (v->blocks > 0 && !--v->blocks) {
        if (v->fade < 200 && v->level) v->fade = 200, v->blocks = 20;    /* let go of it softly */
        else v->level = 0;
    }
}
static void chip_fill(short *s, int n) {
    for (int i = 0; i < n; i++) s[i] = 0;
    for (; n >= CHIP_BLOCK; n -= CHIP_BLOCK, s += CHIP_BLOCK) {
        if (chip_tune) chip_next();
        for (int i = 0; i < CHIP_VOICES; i++)
            if (chip_voices[i].level) chip_add(&chip_voices[i], s);
        for (int i = 0; i < CHIP_BLOCK; i++) s[i] <<= 2;       /* eight voices at their loudest just fit */
    }
}
