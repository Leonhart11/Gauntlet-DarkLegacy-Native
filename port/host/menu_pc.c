/* The mouse in the game's menus: position, clicks and the wheel once per frame, who owns the mouse buttons
 * (a menu, or the player's bound actions), and when the pointer shows. The menus themselves hit-test with it
 * (options.c pc_optmenu_mouse). Headless runs can script it with -mouse. */
#include <windows.h>
#include <stdlib.h>
#include <string.h>
#include "gfx.h"
#include "host.h"
#include "menu_pc.h"
#include "cols.h"
#include "chat.h"
#include "tryout.h"

static PcMouse s_m;
static int s_polled = -1;           /* frame of the last poll */
static unsigned s_moves;            /* GfxMouse.moves at the last poll */
static int s_lb, s_rb;              /* buttons held at the last poll */
static int s_owned = -100;          /* last frame a menu read the mouse */
static int s_move_frame = -1000;    /* last frame it moved */
static int s_pad_frame = -1000;
static int s_ctrl_frame;   /* last frame a controller (not keys) was used */
static double s_move_time;     /* last frame a pad or key was used */
static int s_text_frame = -100;     /* last frame a text field was up */
static char s_typed[32];            /* characters typed this frame */
static int s_typed_n, s_typed_at;

static int s_click_frame = -100;    /* last frame something outside the menus could be clicked */

int pc_pad_pointer_aims(void);   /* pad.c: the player on keyboard and mouse uses cursor aim */
int pc_pad_waiting(void);        /* pad.c: a click takes the keyboard and mouse */
int pc_key_echo(int vk);    /* pad.c: a key or click that only repeats a button of a handheld */
static int phys_button(int right) {
    int vk = right ? VK_RBUTTON : VK_LBUTTON;
    if (GetSystemMetrics(SM_SWAPBUTTON)) vk = right ? VK_LBUTTON : VK_RBUTTON;
    return (GetAsyncKeyState(vk) & 0x8000) != 0 && !pc_key_echo(vk);
}

/* in play, outside menus: with cursor aim the pointer shows while the mouse is the latest thing used besides keys, gone
   once a controller is used. Without cursor aim nothing follows it, so it only shows where a click does something */
static int play_pointer_shows(int frame) {
    if (!pc_mouse_play_pointer()) return 0;
    return pc_pad_pointer_aims() || frame - s_click_frame <= 2 || pc_text_active() || pc_pad_waiting();
}

/* -mouse "300:256+200,310:L,320:U": at frame 300 move to (256,200), at 310 left click, at 320 wheel up;
 * P presses the left button and O lets it go */
static void scripted(int frame, PcMouse* m) {
    const char* p = g_host.mouse;
    while (*p) {
        char* end;
        int at = (int)strtol(p, &end, 10);
        if (end == p || *end != ':') break;
        p = end + 1;
        if (*p >= '0' && *p <= '9') {
            int x = (int)strtol(p, &end, 10), y = 0;
            p = end;
            if (*p == '+') y = (int)strtol(p + 1, &end, 10), p = end;
            if (at == frame) m->x = x, m->y = y, m->moved = 1;
            if (*p == '+') p++;
        }
        if (*p == 'T') { /* T<text>: typed this frame, '<' = backspace, '^' = Enter, '~' = Esc */
            for (p++; *p && *p != ','; p++)
                if (at == frame && s_typed_n < (int)sizeof s_typed) s_typed[s_typed_n++] = *p == '<' ? 8 : *p == '^' ? 13 : *p == '~' ? 27 : *p;
            if (*p == ',') p++;
            continue;
        }
        if (*p == 'L' || *p == 'R' || *p == 'U' || *p == 'D' || *p == 'P' || *p == 'O') {
            if (at == frame) {
                if (*p == 'L') m->lclick = 1;
                if (*p == 'P') m->lclick = m->ldown = 1;
                if (*p == 'O') m->ldown = 0;
                if (*p == 'R') m->rclick = 1;
                if (*p == 'U') m->wheel = 1;
                if (*p == 'D') m->wheel = -1;
            }
            p++;
        }
        while (*p && *p != ',') p++;
        if (*p == ',') p++;
    }
}

static void mouse_poll(void) {
    int frame = host_frame_number();
    if (frame == s_polled) return;
    s_polled = frame;
    s_m.moved = s_m.lclick = s_m.rclick = s_m.wheel = 0;
    s_typed_n = s_typed_at = 0;
    if (!g_host.headless) { /* keep what was typed only while a text field is up */
        int c, keep = frame - s_text_frame <= 2;
        while ((c = gfx_text_pop()) != 0)
            if (keep && s_typed_n < (int)sizeof s_typed) s_typed[s_typed_n++] = (char)c;
    }
    if (pc_tryout()) {   /* the launcher's small window (tryout.h) */
        float x, y;
        s_m.moved = tryout_mouse(&x, &y);
        s_m.x = (int)(256 + (x - 0.5f) * 512 * gfx_wide_factor());
        s_m.y = (int)(y * 384);
    } else if (g_host.headless) {
        scripted(frame, &s_m);
    } else {
        GfxMouse g;
        int lb, rb;
        gfx_mouse(&g);
        s_m.x = g.x;
        s_m.y = g.y;
        s_m.moved = g.moves != s_moves;
        s_moves = g.moves;
        s_m.wheel = gfx_focused() ? g.wheel : 0;
        lb = gfx_focused() && phys_button(0);
        rb = gfx_focused() && phys_button(1);
        s_m.lclick = lb && !s_lb;
        s_m.ldown = lb;
        s_m.rclick = rb && !s_rb;
        s_lb = lb;
        s_rb = rb;
    }
    s_m.inside = s_m.x >= 0 && s_m.x < 512 && s_m.y >= 0 && s_m.y < 384;
    if (s_m.moved || s_m.lclick || s_m.rclick || s_m.wheel) s_move_frame = frame;
    if (s_m.moved || s_m.lclick || s_m.rclick || s_m.wheel) s_move_time = host_seconds();
    /* the pointer: in menus after the mouse moved, gone after 5 s or as soon as a pad or key is used; in play see above */
    {
        static int shown = -1;
        int show;
        if (chat_typing())   /* the chat's window can be dragged */
            show = host_seconds() - s_move_time < 5.0;
        else if (frame - s_owned <= 2)
            show = host_seconds() - s_move_time < 5.0 && s_move_frame > s_pad_frame;
        else
            show = play_pointer_shows(frame);
        if (!g_host.headless)
            gfx_cursor_visible(show);
        else if (g_host.mouse[0] && show != shown)   /* no window: say it, for tests */
            host_log("frame %d: pointer %s\n", frame, show ? "shown" : "hidden");
        shown = show;
    }
}

const PcMouse* pc_mouse(void) {
    static PcMouse col;
    mouse_poll();
    if (!pc_cols_now() || pc_cols_count() <= 4) return &s_m;
    col = s_m;   /* with more than four players the columns are drawn smaller (cols.c) */
    pc_cols_mouse(&col.x, &col.y, &col.inside);
    return &col;
}

/* notches turned since the last call, + = up: for the actions bound to the wheel (pad.c). Counted apart from the menus' own,
   so that reading it never takes a notch from them */
int pc_wheel_notches(void) {
    static int last;
    int now, n;
    if (pc_tryout()) return tryout_wheel();
    if (g_host.headless) return g_host.mouse[0] ? pc_mouse()->wheel : 0;
    now = gfx_wheel_total();
    n = now - last;
    last = now;
    return gfx_focused() ? n : 0;
}

void pc_menu_owns_mouse(void) {
    s_owned = host_frame_number();
    pc_mouse();
}
void pc_mouse_clickable(void) { s_click_frame = host_frame_number(); }
int pc_menu_mouse_owned(void) { return host_frame_number() - s_owned <= 2; }
void pc_mouse_note_pad(void) { s_pad_frame = host_frame_number(); }
void pc_mouse_note_controller(void) { s_ctrl_frame = s_pad_frame = host_frame_number(); }
/* the mouse was used after any controller: cursor aim follows it (pad.c) */
int pc_mouse_play_pointer(void) { return s_move_frame > 0 && s_move_frame > s_ctrl_frame; }
/* the pointer is showing: the mouse, not a pad, is driving the menu */
int pc_mouse_active(void) { return pc_menu_mouse_owned() && s_move_frame > s_pad_frame; }

void pc_text_begin(void) {
    pc_mouse();
    s_text_frame = host_frame_number();
}
int pc_text_active(void) { return host_frame_number() - s_text_frame <= 2; }
int pc_text_char(void) {
    pc_mouse();
    return s_typed_at < s_typed_n ? (unsigned char)s_typed[s_typed_at++] : 0;
}
