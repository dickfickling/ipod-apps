/* What Doom needs from the machine, on an iPod: screen, buttons, sound, files, time.
 * It is part of a program made from Doom's source, so like that it is under the GNU GPL, version 2 or later.
 *
 * Next and previous walk forward and back, the wheel turns, Select fires, Play opens doors.
 * With Play held, next and previous sidestep, the wheel changes weapon, and Menu shows the map. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomstat.h"
#include "d_event.h"
#include "d_iwad.h"
#include "d_main.h"
#include "doomkeys.h"
#include "i_sound.h"
#include "sounds.h"
#include "i_swap.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_argv.h"
#include "m_controls.h"
#include "m_menu.h"
#include "r_main.h"
#include "r_state.h"
#include "v_video.h"
#include "w_file.h"
#include "w_wad.h"
#include "z_zone.h"
#include "ipod.h"

MEMORY(18 << 20);

enum { LOADING, STARTING, PLAYING, STOPPED, LEAVING };
enum { PIECE = 128 << 10, STACK = 48 << 10, KEEP = 256 << 10 };

static int state, wad_size, wad_got, heap_left;
static u8 *heap, *wad, *stack;
static const char *wad_path;
static char problem[120];
static u8 frame[VIEWH * 40] __attribute__((aligned(4)));

/* ---- memory ---- */
void *ipod_alloc(int n) {
    n = (n + 7) & ~7;
    if (n > heap_left)
        I_Error("Out of memory");
    void *p = heap;
    heap += n;
    heap_left -= n;
    return p;
}
byte *I_ZoneBase(int *size) {
    *size = (heap_left - KEEP - (64 << 10)) & ~7;       /* a little for strings and saves */
    return ipod_alloc(*size);
}

/* ---- running Doom on a stack of its own, which it can also be thrown off ---- */
#ifdef __arm__
static u32 outer __attribute__((used));
__attribute__((naked, noinline)) static void call_on(void (*f)(void), void *top) {
    __asm__("push {r4-r11, lr}\n ldr r2, =outer\n str sp, [r2]\n mov sp, r1\n mov lr, pc\n bx r0\n"
            "ldr r2, =outer\n ldr sp, [r2]\n pop {r4-r11, lr}\n bx lr\n .ltorg");
}
__attribute__((naked, noreturn)) static void leave(void) {
    __asm__("ldr r2, =outer\n ldr sp, [r2]\n pop {r4-r11, lr}\n bx lr\n .ltorg");
}
#elif defined __wasm__          /* the web page: site/player.js catches it */
__attribute__((import_module("js"), import_name("protect"))) void protect(void (*f)(void));
__attribute__((import_module("js"), import_name("leave"), noreturn)) void leave(void);
static void call_on(void (*f)(void), void *top) { protect(f); }
#else
#include <setjmp.h>
static jmp_buf outer;
static void call_on(void (*f)(void), void *top) { if (!setjmp(outer)) f(); }
static void leave(void) { longjmp(outer, 1); }
#endif

void I_Error(char *error, ...) {
    va_list a;
    va_start(a, error);
    vsnprintf(problem, sizeof problem, error, a);
    va_end(a);
    state = STOPPED;
    ipod->redraw();
    leave();
    for (;;)
        ;
}
void I_Quit(void) {
    state = LEAVING;
    ipod->redraw();
    leave();
}
void exit(int code) { I_Quit(); for (;;) ; }

/* ---- the data file, all in memory ---- */
static wad_file_class_t in_memory;
static wad_file_t wad_file;
wad_file_t *W_OpenFile(char *path) {
    wad_file.file_class = &in_memory;
    wad_file.mapped = wad;
    wad_file.length = wad_size;
    return &wad_file;
}
void W_CloseFile(wad_file_t *w) {}
size_t W_Read(wad_file_t *w, unsigned int at, void *to, size_t n) {
    if (at >= (unsigned)wad_size)
        return 0;
    if (n > wad_size - at)
        n = wad_size - at;
    memcpy(to, wad + at, n);
    return n;
}
void W_Checksum(void *digest) {}

static const char *const WADS[] = { "doom.wad", "doom2.wad", "doom1.wad" };
char *D_FindIWAD(int mask, GameMission_t *mission) {
    *mission = strstr(wad_path, "doom2") ? doom2 : doom;
    return (char *)wad_path;
}
char *D_FindWADByName(char *name) { return 0; }
char *D_TryFindWADByName(char *name) { return name; }
char *D_SuggestGameName(GameMission_t mission, GameMode_t mode) { return "Doom"; }
char *D_SaveGameIWADName(GameMission_t mission) { return "doom.wad"; }

/* ---- time ---- */
int I_GetTimeMS(void) { return ipod->millis(); }
int I_GetTicks(void) { return ipod->millis(); }
int I_GetTime(void) { return ipod->millis() * TICRATE / 1000; }
void I_Sleep(int ms) {
    for (u32 t = ipod->millis(); ipod->millis() - t < (u32)ms;)
        ;
}
void I_WaitVBL(int n) {}
void I_InitTimer(void) {}

/* ---- the screen: a 3D view of 160 by 112 or 128, with a 320 by 200 one shrunk over it ---- */
enum { CLEAR = 255 };               /* the colour in the big one that lets the view show through */
byte *I_VideoBuffer;
byte ipod_view[VIEWW * VIEWH];
int ipod_dirty_top = SCREENHEIGHT, ipod_dirty_bottom;
boolean screenvisible = true, screensaver_mode;
int usegamma, usemouse = 1, mouse_threshold;
static u8 grey[256];
static u8 dots[4][4][256];          /* [row][column][colour]: two bits, in place */
static u8 dots_of_grey[4][4][64];
static const u8 ORDER[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

static u32 root(u32 n) {
    u32 r = 0;
    for (u32 b = 1 << 14; b; b >>= 2)
        if (n >= r + b)
            n -= r + b, r = r >> 1 | b;
        else
            r >>= 1;
    return r;
}
/* Less dither than would be exact, as fine patterns are hard to read, and hard on an old screen. */
static int shade_of(int g, int y, int x) {
    return 3 - ((g * 3 + 128 + (ORDER[y][x] * 2 - 15) * 5) >> 8);
}
void I_SetPalette(byte *p) {
    for (int i = 0; i < 256; i++, p += 3) {
        int g = (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8;
        g = ((int)root(g * 255) - 60 + usegamma * 12) * 17 / 10;    /* Doom is dark, and there are only four shades */
        grey[i] = g < 0 ? 0 : g > 255 ? 255 : g;
    }
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) {
            for (int i = 0; i < 256; i++)
                dots[y][x][i] = shade_of(grey[i], y, x) << (6 - 2 * x);
            for (int i = 0; i < 64; i++)
                dots_of_grey[y][x][i] = shade_of(i * 4 + 2, y, x) << (6 - 2 * x);
        }
}
int I_GetPaletteIndex(int r, int g, int b) { return 0; }

void I_ClearOverlay(void) {
    int bottom = viewheight == VIEWH ? SCREENHEIGHT : SCREENHEIGHT - 32;
    if (automapactive)
        return;
    if (ipod_dirty_bottom > bottom)
        ipod_dirty_bottom = bottom;
    if (ipod_dirty_top < ipod_dirty_bottom)
        memset(I_VideoBuffer + ipod_dirty_top * SCREENWIDTH, CLEAR, (ipod_dirty_bottom - ipod_dirty_top) * SCREENWIDTH);
    ipod_dirty_top = SCREENHEIGHT;
    ipod_dirty_bottom = 0;
}

static void view_row(int y) {
    const u8 *p = ipod_view + y * VIEWW;
    u8 *to = frame + y * 40;
    const u8 (*d)[256] = dots[y & 3];
    for (int i = 0; i < 40; i++, p += 4)
        to[i] = d[0][p[0]] | d[1][p[1]] | d[2][p[2]] | d[3][p[3]];
}
/* rows from and from + 1 of the big one, averaged, at row y; clear parts show the view if there is one */
static void shrunk_row(int y, int from, const u8 *under) {
    const u8 *p = I_VideoBuffer + from * SCREENWIDTH;
    u8 *to = frame + y * 40;
    const u8 (*d)[64] = dots_of_grey[y & 3];
    for (int i = 0; i < 40; i++) {
        int byte = 0;
        for (int x = 0; x < 4; x++, p += 2) {
            const u8 *q = p + SCREENWIDTH;
            int g;
            if (under) {
                int b = grey[*under++];
                g = (p[0] == CLEAR ? b : grey[p[0]]) + (p[1] == CLEAR ? b : grey[p[1]]) +
                    (q[0] == CLEAR ? b : grey[q[0]]) + (q[1] == CLEAR ? b : grey[q[1]]);
            } else {
                g = grey[p[0]] + grey[p[1]] + grey[q[0]] + grey[q[1]];
            }
            byte |= d[x][g >> 4];
        }
        to[i] = byte;
    }
}
void I_FinishUpdate(void) {
    if (gamestate != GS_LEVEL || !gametic) {
        memset(frame, 0xff, sizeof frame);
        for (int y = 0; y < 120; y++)           /* Doom's pixels were taller than wide, by this much */
            shrunk_row(y + 4, y * 5 / 3, 0);
    } else {
        int bar = automapactive || viewheight != VIEWH;
        for (int y = 0; y < (bar ? VIEWH - BAR_ROWS : VIEWH); y++) {
            if (automapactive)
                shrunk_row(y, y * 3 / 2, 0);
            else if (y * 2 + 1 >= ipod_dirty_top && y * 2 < ipod_dirty_bottom && y < (bar ? 84 : 100))
                shrunk_row(y, y * 2, ipod_view + y * VIEWW);
            else
                view_row(y);
        }
        if (bar)                /* mostly drawn over by draw_bar, but the face is Doom's */
            for (int y = 0; y < BAR_ROWS; y++)
                shrunk_row(VIEWH - BAR_ROWS + y, SCREENHEIGHT - 32 + y * 2, 0);
    }
    ipod->redraw();
}
void I_InitGraphics(void) {
    I_VideoBuffer = Z_Malloc(SCREENWIDTH * SCREENHEIGHT, PU_STATIC, NULL);
    memset(I_VideoBuffer, 0, SCREENWIDTH * SCREENHEIGHT);
    I_SetPalette(W_CacheLumpName("PLAYPAL", PU_CACHE));
}
void I_ReadScreen(byte *to) { memcpy(to, I_VideoBuffer, SCREENWIDTH * SCREENHEIGHT); }
void I_ShutdownGraphics(void) {}
void I_StartFrame(void) {}
void I_UpdateNoBlit(void) {}
void I_BeginRead(void) {}
void I_EndRead(void) {}
void I_SetWindowTitle(char *title) {}
void I_GraphicsCheckCommandLine(void) {}
void I_SetGrabMouseCallback(grabmouse_callback_t f) {}
void I_EnableLoadingDisk(void) {}
void I_BindVideoVariables(void) {}
void I_DisplayFPSDots(boolean on) {}
void I_CheckIsScreensaver(void) {}

/* ---- buttons and wheel ---- */
static int tapped, was_down, turned, weapon_turn, key_of[5];

static void key(int down, int k) {
    event_t e = { down ? ev_keydown : ev_keyup, k, down ? k : 0, 0, 0 };
    if (k)
        D_PostEvent(&e);
}
static void tap(int k) { key(1, k); key(0, k); }

void I_StartTic(void) {
    int now = ipod->held() | tapped, sideways = now >> PLAY & 1;
    tapped = 0;
    for (int b = 0; b < 5; b++) {
        int down = now >> b & 1;
        if (down == (was_down >> b & 1))
            continue;
        if (down) {
            int k = 0;
            if (M_Question())
                k = b == SELECT ? 'y' : b == MENU ? 'n' : 0;
            else if (menuactive)
                k = b == SELECT ? KEY_ENTER : b == MENU ? (M_HasPrevious() ? KEY_BACKSPACE : KEY_ESCAPE) :
                    b == PREVIOUS ? KEY_LEFTARROW : b == NEXT ? KEY_RIGHTARROW : 0;
            else if (b == MENU)
                k = sideways && gamestate == GS_LEVEL ? key_map_toggle : KEY_ESCAPE;
            else
                k = b == SELECT ? key_fire : b == PLAY ? key_use :
                    b == NEXT ? (sideways ? key_straferight : key_up) : (sideways ? key_strafeleft : key_down);
            key_of[b] = k;
        }
        key(down, key_of[b]);
    }
    was_down = now;

    int d = turned;
    turned = 0;
    if (menuactive) {
        static int left;
        left += d;
        for (; left >= 8; left -= 8)
            tap(KEY_DOWNARROW);
        for (; left <= -8; left += 8)
            tap(KEY_UPARROW);
    } else if (d && sideways) {
        weapon_turn += d;
        if (weapon_turn >= 10 || weapon_turn <= -10) {
            tap(weapon_turn > 0 ? key_nextweapon : key_prevweapon);
            weapon_turn = 0;
        }
    } else if (d) {
        event_t e = { ev_mouse, 0, d * 64, 0, 0 };     /* half a turn of the wheel is about half a turn */
        D_PostEvent(&e);
    }
}
void I_InitJoystick(void) {}
void I_BindJoystickVariables(void) {}

/* ---- sound: in the headphones, Doom's own effects, and its music on the synthesizer. Without them, its
 * effects for the PC's beeper, which suit the iPod's, one note every 1/140 s ---- */
#define CHIP_VOICES 9
#include "chip.h"
int snd_sfxdevice, snd_musicdevice, snd_samplerate, snd_cachesize, snd_maxslicetime_ms;
char *snd_musiccmd = "";
static const u8 *notes;
static int notes_left, notes_priority, in_headphones;
static u32 sung_until;
static u16 pitch[128];
static struct { const u8 *at, *end; int volume; } effects[8];
static short sampled[NUMSFX];                           /* lumps, plus 1 */

void I_InitSound(boolean prefix) {
    u32 f = 175 << 16;
    for (int i = 1; i < 128; i++) {
        pitch[i] = f >> 16;
        f += (f >> 10) * 30;                            /* 24 steps to an octave */
    }
}
static int sound_lump(const char *kind, sfxinfo_t *s) {
    char name[9];
    snprintf(name, sizeof name, "%s%s", kind, s->link ? s->link->name : s->name);
    return W_CheckNumForName(name);
}
int I_GetSfxLumpNum(sfxinfo_t *s) {
    sampled[s - S_sfx] = sound_lump("ds", s) + 1;
    return sound_lump("dp", s);
}
int I_StartSound(sfxinfo_t *s, int channel, int volume, int side) {
    if (in_headphones) {
        int lump = sampled[s - S_sfx] - 1;
        if (lump < 0 || channel < 0 || channel >= 8)
            return channel;
        const u8 *p = W_CacheLumpNum(lump, PU_STATIC);
        int n = p[4] | p[5] << 8 | p[6] << 16;
        if (n > W_LumpLength(lump) - 8)
            n = W_LumpLength(lump) - 8;
        effects[channel].at = p + 8;
        effects[channel].end = p + 8 + n;
        effects[channel].volume = volume;
        return channel;
    }
    if (volume < 24 || s->lumpnum < 0 || (notes_left && s->priority > notes_priority))
        return channel;
    const u8 *p = W_CacheLumpNum(s->lumpnum, PU_STATIC);
    notes = p + 4;
    notes_left = p[2] | p[3] << 8;
    notes_priority = s->priority;
    return channel;
}
static void beeps(void) {
    u32 now = ipod->millis();
    if ((int)(sung_until - now) < 0)
        sung_until = now;
    while (notes_left && sung_until - now < 120) {
        int n = 1;
        while (n < notes_left && notes[n] == notes[0] && n < 14)
            n++;
        int ms = n * 50 / 7;
        ipod->tone(notes[0] ? pitch[notes[0] & 127] : 0, ms);
        sung_until += ms;
        notes += n;
        notes_left -= n;
    }
}
void I_ShutdownSound(void) {}
void I_UpdateSoundParams(int c, int volume, int side) {
    if (c >= 0 && c < 8)
        effects[c].volume = volume;
}
void I_StopSound(int c) {
    if (c >= 0 && c < 8)
        effects[c].at = effects[c].end = 0;
}
boolean I_SoundIsPlaying(int c) {
    return in_headphones && c >= 0 && c < 8 ? effects[c].at < effects[c].end : notes_left > 0;
}
void I_PrecacheSounds(sfxinfo_t *s, int n) {}
void I_BindSoundVariables(void) {}

/* Doom's music is a list of notes, much like MIDI: 16 channels, the last for drums, in 1/140 s. */
static const u8 *song, *song_at;
static int song_left, song_loops, song_paused, song_volume = 64;
static struct { u8 patch, volume, bend, last; } parts[16];
static struct { u8 part, note, going; u32 since; u32 step; } playing[CHIP_VOICES];
static u32 song_clock;

/* a shape and a way of fading for each family of eight instruments */
static const u8 FAMILY[16][3] = {                       /* shape, loudness in 16ths, fade */
    { PULSE, 12, 14 }, { TRIANGLE, 16, 22 }, { SQUARE, 8, 0 }, { SAW, 11, 5 }, { TRIANGLE, 20, 6 }, { SAW, 8, 1 }, { SAW, 7, 0 },
    { PULSE, 11, 2 }, { PULSE, 9, 1 }, { TRIANGLE, 15, 0 }, { SQUARE, 9, 2 }, { SAW, 7, 1 }, { THIN, 9, 2 }, { PULSE, 10, 14 },
    { TRIANGLE, 14, 20 }, { NOISE, 5, 6 },
};
static u32 bent(u32 step, int bend) { return step + ((int)(step >> 10) * (bend - 128) * 123 >> 7); }   /* two semitones each way */
static void play_note(int part, int note, int volume) {
    int best = 0, loud = volume * parts[part].volume * song_volume >> 14;       /* 120 at most */
    u32 oldest = ~0u;
    for (int i = 0; i < CHIP_VOICES; i++) {             /* a quiet one, or else the one that began first */
        u32 age = chip_voices[i].level < 256 ? 0 : playing[i].since + (playing[i].going ? 1 << 30 : 0);
        if (age < oldest)
            oldest = age, best = i;
    }
    if (part == 15) {
        if (note == 35 || note == 36)
            chip_note(best, TRIANGLE, 45, loud, 140, 40), chip_slide(best, -28);
        else if (note == 38 || note == 40 || note == 39)
            chip_note(best, NOISE, 100, loud * 5 / 8, 160, 45);
        else if (note == 42 || note == 44 || note == 54 || note == 69 || note == 70)
            chip_note(best, NOISE, 118, loud / 4, 50, 110);
        else if (note == 46 || note == 49 || note == 51 || note == 52 || note == 55 || note == 57 || note == 59)
            chip_note(best, NOISE, 114, loud * 3 / 8, 700, 12);
        else if (note >= 41 && note <= 50)
            chip_note(best, TRIANGLE, note + 6, loud, 200, 26), chip_slide(best, -10);
        else
            chip_note(best, NOISE, 108, loud / 3, 60, 90);
    } else {
        const u8 *f = FAMILY[parts[part].patch >> 3 & 15];
        chip_note(best, f[0], note, loud * f[1] >> 4 > 110 ? 110 : loud * f[1] >> 4, -1, f[2]);
        playing[best].step = chip_voices[best].step;
        chip_voices[best].step = bent(playing[best].step, parts[part].bend);
    }
    playing[best].part = part;
    playing[best].note = note;
    playing[best].going = part != 15;
    playing[best].since = ++song_clock;
}
static void let_go(int part, int note) {                /* note < 0: all of them */
    for (int i = 0; i < CHIP_VOICES; i++)
        if (playing[i].going && playing[i].part == part && (note < 0 || playing[i].note == note)) {
            playing[i].going = 0;
            chip_voices[i].fade = 60;
            chip_voices[i].blocks = 60;
        }
}
static void song_events(void) {                         /* until the next wait */
    for (int most = 0; most < 400; most++) {
        int e = *song_at++, part = e & 15, a, b;
        switch (e >> 4 & 7) {
        case 0:
            let_go(part, *song_at++ & 127);
            break;
        case 1:
            a = *song_at++;
            if (a & 128)
                parts[part].last = *song_at++ & 127;
            play_note(part, a & 127, parts[part].last);
            break;
        case 2:
            parts[part].bend = *song_at++;
            for (int i = 0; i < CHIP_VOICES; i++)
                if (playing[i].going && playing[i].part == part)
                    chip_voices[i].step = bent(playing[i].step, parts[part].bend);
            break;
        case 3:
            a = *song_at++;
            if (a == 10 || a == 11)
                let_go(part, -1);
            break;
        case 4:
            a = *song_at++, b = *song_at++;
            if (a == 0)
                parts[part].patch = b;
            if (a == 3)
                parts[part].volume = b & 127;
            break;
        case 6:
            for (int i = 0; i < 16; i++)
                let_go(i, -1);
            if (!song_loops) {
                song = 0;
                return;
            }
            song_at = song + (song[6] | song[7] << 8);
            song_left += 157;                           /* never two in no time */
            return;
        }
        if (e & 128) {
            u32 wait = 0;
            do
                wait = wait << 7 | (*song_at & 127);
            while (*song_at++ & 128);
            song_left += wait * 315 / 2;                /* samples: 22050 / 140 */
            if (wait)
                return;
        }
    }
}
/* called by the system, between frames and during loading: 64 samples at a time */
static void fill_in(short *s, int n) {
    if (song && !song_paused)
        for (song_left -= n; song && song_left <= 0;)
            song_events();
    chip_fill(s, n);
    for (int c = 0; c < 8; c++) {
        const u8 *p = effects[c].at, *end = effects[c].end;
        int v = effects[c].volume;
        if (p >= end)
            continue;
        for (int i = 0; i < n && p < end; i += 2, p++) {        /* half our rate */
            int x = (*p - 128) * v;                     /* 16256 at most */
            int y = s[i] + x, z = s[i + 1] + x;
            s[i] = y > 32767 ? 32767 : y < -32768 ? -32768 : y;
            s[i + 1] = z > 32767 ? 32767 : z < -32768 ? -32768 : z;
        }
        effects[c].at = p;
    }
}
void I_UpdateSound(void) {
    int now = ipod->sound(fill_in);
    if (now != in_headphones)
        for (int c = 0; c < 8; c++)
            effects[c].at = effects[c].end = 0;
    in_headphones = now;
    if (!in_headphones)
        beeps();
}
void I_InitMusic(void) {}
void I_ShutdownMusic(void) {}
void I_SetMusicVolume(int v) { song_volume = v; }
void I_PauseSong(void) {
    song_paused = 1;
    for (int i = 0; i < 16; i++)
        let_go(i, -1);
}
void I_ResumeSong(void) { song_paused = 0; }
void *I_RegisterSong(void *data, int n) { return data; }
void I_UnRegisterSong(void *h) {}
void I_StopSong(void) {
    song = 0;
    for (int i = 0; i < 16; i++)
        let_go(i, -1);
}
void I_PlaySong(void *h, boolean loop) {
    const u8 *p = h;
    I_StopSong();
    if (memcmp(p, "MUS\x1a", 4))
        return;
    for (int i = 0; i < 16; i++)
        parts[i].patch = 0, parts[i].volume = 100, parts[i].bend = 128, parts[i].last = 100;
    song_at = p + (p[6] | p[7] << 8);
    song_left = song_paused = 0;
    song_loops = loop;
    song = p;
}
boolean I_MusicIsPlaying(void) { return song != 0; }

/* ---- saved games: one file at a time, in memory, kept with ipod->save ---- */
struct FILE { int writing, at, size; };
static struct FILE the_file;
static u8 *file_data;
static char size_name[24];
static const char *base(const char *path) {
    const char *b = path;
    for (; *path; path++)
        if (*path == '/')
            b = path + 1;
    return b;
}
static const char *with_size(const char *name) {
    /* not the same name with something added: the iPod can take those for the same file */
    snprintf(size_name, sizeof size_name, "size%c.dsg", name[7]);
    return size_name;
}
FILE *fopen(const char *path, const char *how) {
    const char *name = base(path);
    if (!strstr(name, ".dsg") || !file_data)
        return 0;
    the_file.writing = how[0] == 'w';
    the_file.at = the_file.size = 0;
    if (!the_file.writing && (!ipod->load(with_size(name), &the_file.size, sizeof(int)) ||
                              the_file.size > KEEP || !ipod->load(name, file_data, the_file.size)))
        return 0;
    return &the_file;
}
size_t fread(void *to, size_t size, size_t n, FILE *f) {
    int want = size * n, have = f->size - f->at;
    if (want > have)
        want = have;
    memcpy(to, file_data + f->at, want);
    f->at += want;
    return size ? want / size : 0;
}
size_t fwrite(const void *from, size_t size, size_t n, FILE *f) {
    int want = size * n;
    if (f != &the_file || f->at + want > KEEP)
        return 0;
    memcpy(file_data + f->at, from, want);
    f->at += want;
    if (f->at > f->size)
        f->size = f->at;
    return n;
}
int fseek(FILE *f, long at, int from) { f->at = from == SEEK_END ? f->size + at : from == SEEK_CUR ? f->at + at : at; return 0; }
long ftell(FILE *f) { return f->at; }
int fclose(FILE *f) { return 0; }
int remove(const char *path) { return 0; }
int rename(const char *from, const char *to) {         /* Doom writes a temporary file, then renames it */
    const char *name = base(to);
    return ipod->save(name, file_data, the_file.size) && ipod->save(with_size(name), &the_file.size, sizeof(int)) ? 0 : -1;
}

/* ---- settings, which are the few that the menu has ---- */
extern int key_speed, screenblocks, showMessages, mouseSensitivity, sfxVolume, musicVolume;
static int settings[6];
static int *const SETTING[] = { &screenblocks, &showMessages, &mouseSensitivity, &sfxVolume, &usegamma, &musicVolume };
void M_LoadDefaults(void) {
    key_speed = 1000;                                   /* always run */
    key_prevweapon = '[';
    key_nextweapon = ']';
    int n = ipod->load("settings", settings, sizeof settings) ? 6 : ipod->load("settings", settings, 20) ? 5 : 0;
    for (int i = 0; i < n; i++)                         /* there was no music volume at first */
        *SETTING[i] = settings[i];
}
void M_SaveDefaults(void) {
    int changed = 0;
    for (int i = 0; i < 6; i++) {
        changed |= settings[i] != *SETTING[i];
        settings[i] = *SETTING[i];
    }
    if (changed)
        ipod->save("settings", settings, sizeof settings);
}
void M_BindVariable(char *name, void *at) {}
void M_SetConfigDir(char *dir) {}
void M_SetConfigFilenames(char *a, char *b) {}
char *M_GetSaveGameDir(char *wad) { return "save/"; }

/* ---- the rest of what Doom calls ---- */
boolean net_client_connected, drone;
int vanilla_keyboard_mapping;
void I_AtExit(atexit_func_t f, boolean on_error) {}
void I_Tactile(int a, int b, int c) {}
void I_PrintBanner(char *s) {}
void I_PrintDivider(void) {}
void I_PrintStartupBanner(char *s) {}
boolean I_ConsoleStdout(void) { return false; }
void I_BindVariables(void) {}
boolean I_GetMemoryValue(unsigned int at, void *value, int size) { return false; }
void I_Endoom(byte *data) {}
void I_Init(void) {}
void StatCopy(void *stats) {}
void StatDump(void) {}

/* ---- the app ---- */
void doomgeneric_Tick(void);
void D_DoomMain(void);
static void run_start(void) {
    static char *args[] = { "doom", 0 };
    myargc = sizeof args / sizeof *args - 1;
    myargv = args;
    D_DoomMain();
    state = PLAYING;
}
int frames;                         /* for timing it from the emulator */
static void run_frame(void) {
    doomgeneric_Tick();
    frames++;
}

static void start(void) {
    int size, n;
    static u8 test[4];
    static char path[40];
    ipod->use_menu(1);
    ipod->take_buttons(1);
    heap = ipod->memory(&size);
    heap = (u8 *)(((unsigned long)heap + 7) & ~7ul);
    heap_left = size - 8;
    for (int i = 0; i < 3 && !wad_path; i++) {
        ipod->format(path, "Apps/Data/Doom/%s", WADS[i]);
        if (ipod->read_file(path, 0, test, 4) == 4)
            wad_path = path;
    }
    if (!wad_path) {
        strcpy(problem, "Put doom1.wad in Apps/Data/Doom");
        state = STOPPED;
        return;
    }
    /* the header says where the list of contents is, which is the last thing in the file */
    u8 h[12];
    ipod->read_file(path, 0, h, 12);
    n = *(int *)(h + 4);
    wad_size = *(int *)(h + 8) + n * 16;
    stack = heap;
    heap += STACK;
    file_data = heap;
    heap += KEEP;
    wad = heap;
    n = (wad_size + 7) & ~7;
    heap += n;
    heap_left -= STACK + KEEP + n;
    if (n < 0 || heap_left < (3 << 20)) {
        strcpy(problem, "This doom.wad is too big");
        state = STOPPED;
    }
}
const char *F_Text(void);
static void tick(void) {
    if (state == LOADING) {
        int n = wad_size - wad_got;
        n = ipod->read_file(wad_path, wad_got, wad + wad_got, n > PIECE ? PIECE : n);
        wad_got += n;
        if (n <= 0) {
            strcpy(problem, "Couldn't read the data file");
            state = STOPPED;
        } else if (wad_got == wad_size) {
            state = STARTING;
        }
        ipod->redraw();
    } else if (state == STARTING) {
        call_on(run_start, stack + STACK);
    } else if (state == PLAYING) {
        call_on(run_frame, stack + STACK);
        I_UpdateSound();
        /* the menus and scores keep the title bar */
        static int full;
        int want = state == PLAYING && !menuactive && !M_Question() && gamestate != GS_INTERMISSION &&
            !(gamestate == GS_FINALE && F_Text());
        if (want != full)
            ipod->full_screen(full = want);
    } else if (state == LEAVING) {
        /* wait for the button to be let go, or its press, still on the way, would open Doom again */
        static int quiet;
        quiet = ipod->held() ? 0 : quiet + 1;
        if (quiet == 5)
            ipod->quit();
    }
}
static int button(int b) {
    if (state == PLAYING)
        tapped |= 1 << b;
    else if (b == MENU && state != LEAVING)
        ipod->quit();
    return 1;
}
static void wheel(int n) { turned += n; }
/* Text that's readable at this size: the menus, the status bar and messages, in the iPod's fonts */
const char *HU_Message(void);
static int wrapped(const char *s, int x, int y, int font, int step, int align, int shade) {
    char line[44];
    while (*s && y < SCREEN_H) {
        int n = 0, fits = 0;
        for (;; n++) {
            if (!s[n] || s[n] == ' ' || s[n] == '\n') {
                line[n] = 0;
                if (fits && ipod->text_width(line, font) > 152)
                    break;
                fits = n;
                if (s[n] != ' ')
                    break;
            }
            if (n == 43) {
                fits = fits ? fits : n;
                break;
            }
            line[n] = s[n];
        }
        line[fits] = 0;
        if (y > -step)
            ipod->text(line, x, y, font, align, shade);
        s += fits + (s[fits] == ' ' || s[fits] == '\n');
        y += step;
    }
    return y;
}
/* Doom's font has only capitals, so its text is in any old case */
static const char *tidy(const char *s) {
    static char out[160];
    int n = 0, begin = 1;
    for (; *s && n < (int)sizeof out - 1; s++) {
        if (!strncasecmp(s, "press y", 7) || !strncasecmp(s, "(press y", 8))
            break;                      /* the buttons are named below */
        out[n++] = begin ? toupper(*s) : *s;
        if (*s == '.' || *s == '!' || *s == '?')
            begin = 1;
        else if (*s != ' ' && *s != '\n')
            begin = 0;
    }
    out[n] = 0;
    return out;
}
static void draw_menu(void) {
    static const char *const HELP[] = {
        "Wheel", "turn", "Next, Previous", "walk", "Select", "fire", "Play", "open, use",
        "Play + wheel", "weapon", "Play + Next, Prev.", "sidestep", "Play + Menu", "map",
    };
    const char *text = M_Question();
    char value[8];
    int kind;
    ipod->fill(0, 0, SCREEN_W, SCREEN_H, WHITE);
    if (text) {
        wrapped(tidy(text), 4, 4, FONT_SMALL, 14, LEFT, BLACK);
        ipod->text("Menu: no", 4, 90, FONT_MENU, LEFT, BLACK);
        ipod->text("Select: yes", 156, 90, FONT_MENU, RIGHT, BLACK);
        return;
    }
    for (int i = 0; (kind = M_Describe(i, &text, value)); i++) {
        int y = 1 + i * 18, shade = kind == 2 ? WHITE : BLACK;
        if (kind == 2)
            ipod->fill(0, y, SCREEN_W, 18, BLACK);
        ipod->text(tidy(text), 6, y + 1, FONT_MENU, LEFT, shade);
        ipod->text(value, 154, y + 1, FONT_MENU, RIGHT, shade);
        if (i == 5)
            return;
    }
    if (!M_Describe(0, &text, value))
        for (int i = 0; i < 7; i++) {
            ipod->text(HELP[i * 2], 6, 4 + i * 14, FONT_SMALL, LEFT, BLACK);
            ipod->text(HELP[i * 2 + 1], 154, 4 + i * 14, FONT_SMALL, RIGHT, BLACK);
        }
}
/* after a level: how it went; after an episode: the story, rolling up the screen */
const char *HU_LevelName(int episode, int map);
extern unsigned int finalecount;
static void draw_between(void) {
    char s[24];
    if (gamestate == GS_FINALE) {
        /* it comes in lines for a wider screen: keep only the paragraphs */
        static char story[1200];
        const char *t = F_Text();
        int n = 0;
        for (; t[n] && n < (int)sizeof story - 1; n++)
            story[n] = t[n] == '\n' && t[n + 1] != '\n' && (!n || t[n - 1] != '\n') ? ' ' : t[n];
        story[n] = 0;
        ipod->fill(0, 0, SCREEN_W, SCREEN_H, BLACK);
        wrapped(story, 4, 100 - (int)finalecount / 3, FONT_SMALL, 14, LEFT, WHITE);
        return;
    }
    wbplayerstruct_t *p = &wminfo.plyr[consoleplayer];
    const int got[] = { p->skills, p->sitems, p->ssecret }, of[] = { wminfo.maxkills, wminfo.maxitems, wminfo.maxsecret };
    static const char *const WHAT[] = { "Kills", "Items", "Secrets", "Time", "Par" };
    ipod->fill(0, 0, SCREEN_W, SCREEN_H, WHITE);
    ipod->text(HU_LevelName(wminfo.epsd + 1, wminfo.last + 1), 80, 2, FONT_MENU, CENTER, BLACK);
    ipod->fill(6, 20, 148, 1, BLACK);
    for (int i = 0; i < 5; i++) {
        int t = (i == 3 ? p->stime : wminfo.partime) / TICRATE;
        if (i < 3)
            ipod->format(s, "%d of %d", got[i], of[i]);
        else
            ipod->format(s, "%d:%02d", t / 60, t % 60);
        ipod->text(WHAT[i], 20, 24 + i * 16, FONT_MENU, LEFT, BLACK);
        ipod->text(s, 140, 24 + i * 16, FONT_MENU, RIGHT, BLACK);
    }
}
static void draw_bar(void) {
    static const u8 BULLET[] = { 0x10, 0x38, 0x38, 0x7c, 0x7c, 0x7c, 0x00, 0x7c, 0x7c },
                    CROSS[] = { 0x38, 0x38, 0xfe, 0xfe, 0xfe, 0x38, 0x38 },
                    SHIELD[] = { 0xfe, 0xfe, 0xfe, 0xfe, 0x7c, 0x7c, 0x38, 0x10 };
    enum { Y = VIEWH - BAR_ROWS };
    player_t *p = &players[consoleplayer];
    ammotype_t ammo = weaponinfo[p->readyweapon].ammo;
    char s[8], keys[4], *k = keys;
    ipod->fill(0, Y, 71, BAR_ROWS, BLACK);
    ipod->fill(89, Y, 71, BAR_ROWS, BLACK);
    if (ammo != am_noammo) {
        ipod->image(BULLET, 2, Y + 4, 7, 9, WHITE);
        ipod->format(s, "%d", p->ammo[ammo]);
        ipod->text(s, 11, Y, FONT_MENU, LEFT, WHITE);
    }
    ipod->image(CROSS, 38, Y + 5, 7, 7, WHITE);
    ipod->format(s, "%d", p->health);
    ipod->text(s, 47, Y, FONT_MENU, LEFT, WHITE);
    ipod->image(SHIELD, 92, Y + 5, 7, 8, WHITE);
    ipod->format(s, "%d", p->armorpoints);
    ipod->text(s, 101, Y, FONT_MENU, LEFT, WHITE);
    for (int i = 0; i < 3; i++)
        if (p->cards[i] || p->cards[i + 3])
            *k++ = "BYR"[i];                /* blue, yellow and red keys */
    *k = 0;
    ipod->text(keys, 157, Y, FONT_MENU, RIGHT, WHITE);
}

static void draw(void) {
    if (state == PLAYING) {
        const char *s;
        if (menuactive || M_Question()) {
            draw_menu();
            return;
        }
        if (gamestate == GS_INTERMISSION || (gamestate == GS_FINALE && F_Text())) {
            draw_between();
            return;
        }
        ipod->screen(frame);
        if (gamestate == GS_LEVEL && gametic) {
            if (automapactive || viewheight != VIEWH)
                draw_bar();
            if ((s = HU_Message())) {
                ipod->fill(0, 0, SCREEN_W, 13, BLACK);
                ipod->text(tidy(s), 3, 0, FONT_SMALL, LEFT, WHITE);
            }
        }
    } else if (state == STOPPED) {
        wrapped(problem, 80, 20, FONT_SMALL, 14, CENTER, BLACK);
    } else if (state != LEAVING) {
        ipod->text("Loading...", 80, 34, FONT_MENU, CENTER, BLACK);
        ipod->fill(29, 59, 102, 9, BLACK);
        ipod->fill(30, 60, 100, 7, WHITE);
        ipod->fill(30, 60, wad_got / (wad_size / 100 + 1), 7, BLACK);
    }
}
static void stop(void) {
    if (wad_got == wad_size && wad_size)
        M_SaveDefaults();
}
APP(.start = start, .draw = draw, .tick = tick, .button = button, .wheel = wheel, .stop = stop);
