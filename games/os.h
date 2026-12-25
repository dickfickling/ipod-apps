/* The parts of Apple's OS that the games use, and helpers they share.
 * Addresses are for iPod 3G software 2.3 only. */
#pragma once
typedef unsigned char u8;
typedef unsigned int u32;
typedef struct { int top, left, bottom, right; } Rect;
typedef struct { u8 _0[16]; u8 mode, rgb[3]; u8 _14[0x30]; } Port;
typedef struct { void *vt; u32 what, a, b, code; } Msg;
typedef u8 View;

/* ---- Apple's code ---- */
#define OS(addr, ret, ...) ((ret(*)(__VA_ARGS__))(addr))
#define port_init     OS(0x100304, void, Port *)
#define port_attach   OS(0x071e04, void, View *, Port *)
#define view_bounds   OS(0x0a4bc4, void, View *, Rect *)
#define port_clip     OS(0x06ac70, void, Port *, Rect *)
#define port_free     OS(0x10a4e4, void, Port *, int)
#define fill_rect     OS(0x0b40c0, void, Port *, Rect *)
#define view_redraw   OS(0x09d680, void, View *)
#define view_event    OS(0x08ccb8, int, View *, Msg *)
#define timer_period  OS(0x0dca54, void, void *, u32)
#define timer_start   OS(0x0e3a3c, void, void *)
#define tone          OS(0x0b692c, int, u32 divisor, u32 usec)
#define wheel_delta   OS(0x09b3d8, int, Msg *)
#define key_class     OS(0x0ab574, int, void *, Msg *)
#define app           OS(0x0adb8c, u8 *, void)
#define USEC          (*(volatile u32 *)0xcf001110)

/* fields common to every game view */
#define V_FLAGS(v) (*(u32 *)((v) + 0x20))
#define V_RUN(v)   (*((v) + 0x68))   /* 0 new, 1 left, 2 playing */
#define V_VISIBLE(v) ((V_FLAGS(v) & 0x1800) == 0x800)

/* message types */
#define M_TICK  0x74696d65   /* 'time' */
#define M_WHEEL 0x5765656c   /* 'Weel' */
#define M_KEY   0x6b44776e   /* 'kDwn' */
#define M_NEW   0x47800001
#define M_PLAY  0x47800002   /* first press of Select, or resuming */
#define M_LEAVE 0x47800003

enum { K_PREV = 0x59, K_MENU = 0x6e, K_PLAY = 0x10, K_NEXT = 0x5a, K_SELECT = 0x6f };

#define IN(s) __attribute__((section(s), noinline))

void show_score(u32 *score_view, u32 n);
void ink(Port *p, u32 grey);
void box(Port *p, int x, int y, int w, int h);
void text(Port *p, const char *s, int x, int y, int scale);
void open_port(View *v, Port *p);
