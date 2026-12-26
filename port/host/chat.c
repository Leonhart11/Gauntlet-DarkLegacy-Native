/* The online chat (see chat.h). */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/controls.h"
#include "code/game/gamemain.h"
#include "code/game/player.h"
#include "code/game/options.h"
#include "code/game/btext.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "game/gamemode.h"
#include "chat.h"
#include "cols.h"
#include "gfx.h"
#include "host.h"
#include "menu_pc.h"
#include "net_game.h"
#include "online.h"
#include "settings.h"
#include <stdio.h>
#include <string.h>

#undef sprintf

__declspec(dllimport) int __stdcall GetTimeFormatA(unsigned long locale, unsigned long flags, const void* time, const char* format, char* out, int size);

float pc_plain_width(s32 font, s32 c, float scale);
extern int pc_text_plain;          /* mb_font.c: text drawn while it is set has no button pictures */
extern s32 view_mode;
int pc_pad_keyboard_player(void);  /* pad.c */
int pc_chat_key_down(void);
int pc_chat_key_types(void);
int pc_chat_keys_held(void);
void pc_chat_key_name(char* out, int size);

#define FONT 6            /* the menus' letters; mb_font.c has the signs they lack */
#define SIZE 0.31f
#define PITCH 10          /* from line to line */
#define KEPT 64
#define MAX_LINES 40
#define INDENT 6          /* a message's second line */
#define AFTER_SENT 2.0    /* seconds the window stays after a line was sent or the chat was closed ... */
#define AFTER_HEARD 6.0   /* ... and somebody else's line: it has to be noticed and read */
#define FADE 1.0          /* then it fades this long */
#define GRIP 12
#define MIN_W 130
#define MIN_H 44
#define TOP 4
#define BOTTOM 296        /* the status panels begin here */
#define PAPER 0xF0E2BE
#define DIM 0xB4AA96
#define GOLD 0x9A7030

typedef struct Said {
    char who[16], when[12], text[CHAT_TEXT];
    int slot;             /* -1: the player has left; the colour stays */
    int colour;
    double left;          /* seconds it is still seen while the chat is closed */
} Said;
static Said s_said[KEPT];
static int s_n;

static int s_open, s_key_was, s_skip, s_hold;
static int s_tick_frame = -100, s_room_frame = -100;
static char s_text[CHAT_TEXT];     /* the line being written; stays when a menu closes the chat */
static double s_all_left;          /* seconds all of them are still seen */
static double s_drawn_at;
static int s_from_room;            /* the waiting room was the last place that showed it */
static int s_room[4];              /* x, y, w, h there */
static int s_over;                 /* the mouse is over the open window in play, or drags it: its frame shows */
static int s_drag, s_grab_x, s_grab_y;   /* 1 moving, 2 resizing; the mouse from the window's corner */

/* players 1-8 until their hero is known: the colours the game gives them in this order */
static const u32 s_rgb[8] = {0xF4DA5C, 0x82AAFF, 0xFF6A5E, 0x6CE078, 0x4CDCD0, 0xCE82F0, 0xFF9648, 0xF4F4F4};

void chat_clear(void) {
    s_n = 0;
    s_open = 0;
    s_text[0] = 0;
    s_all_left = 0;
    s_from_room = 0;
}

/* the hero's colour, -1 while there is none */
static int hero_colour(int slot) {
    const Player* p = &players[slot];
    if (net_remote(slot)) return net_hero_colour(slot);
    if (p->state == 0) return -1;
    /* the first menu and the name come before the colour (controls.c pc_mouse_hero_colour) */
    if (p->state == 2 && p->motion_state != 4 && p->motion_state != 1 && p->motion_state_save != 1 && p->intower == 0) return -1;
    return p->class_id & 7;
}

static void now_text(char* out, int size) {   /* as Windows shows the time, without seconds */
    int i;
    if (!GetTimeFormatA(0x400 /* the user's */, 2 | 4 /* no seconds, no AM or PM */, NULL, NULL, out, size)) out[0] = 0;
    for (i = 0; out[i] != 0; i++)
        if ((unsigned char)out[i] < 32 || (unsigned char)out[i] > 126) out[i] = ' ';
}

void chat_add(int slot, const char* name, const char* text, int own) {
    Said* s;
    int c;
    if (s_n == KEPT) {
        memmove(&s_said[0], &s_said[1], sizeof s_said[0] * (KEPT - 1));
        s_n--;
    }
    s = &s_said[s_n++];
    snprintf(s->who, sizeof s->who, "%s", name);
    snprintf(s->text, sizeof s->text, "%s", text);
    now_text(s->when, sizeof s->when);
    s->slot = slot;
    c = hero_colour(slot);
    s->colour = c >= 0 ? c : slot & 7;
    s->left = (own ? AFTER_SENT : AFTER_HEARD) + FADE;
    if (g_host.headless) host_log("chat: %s %s: %s (color %d)\n", s->when, s->who, s->text, s->colour);
    else host_log("chat: a message from player %d\n", slot + 1);    /* players send their logs to others: not what was said */
}

/* ---- where it may be ---- */
static int clamp(int v, int lo, int hi) { return v > hi ? hi : v < lo ? lo : v; }
static int in_room(void) { return host_frame_number() - s_room_frame <= 1; }
static int in_play(void) { return net_on() && game_mode == MG_PLAY && optmenu_active == 0 && view_mode == 0; }

int chat_typing(void) { return s_open && host_frame_number() - s_tick_frame <= 2; }
int chat_takes_keys(void) { return (s_open || s_hold) && host_frame_number() - s_tick_frame <= 2; }

static int inside(const PcMouse* m, int x, int y, int w, int h) { return m->x >= x && m->x < x + w && m->y >= y && m->y < y + h; }
int chat_clicked_away(void) {
    const PcMouse* m = pc_mouse();
    return in_room() && m->lclick && !inside(m, s_room[0], s_room[1], s_room[2], s_room[3]);
}

/* the window in play, on the 512x384 screen; a wide picture goes on at both sides of it. It is kept from the picture's
   left edge, so another shape of picture leaves it in its corner */
static int left_edge(void) { return 256 - (int)(256 * gfx_wide_factor()); }
static void place(int* x, int* y, int* w, int* h) {
    int l = left_edge(), wide = 2 * (256 - l);
    *w = clamp(g_game.chat_w, MIN_W, wide - 8);
    *h = clamp(g_game.chat_h, MIN_H, BOTTOM - TOP);
    *x = l + clamp(g_game.chat_x, 4, wide - 4 - *w);
    *y = clamp(g_game.chat_y, TOP, BOTTOM - *h);
}

/* also while its lines have faded, so that the frame rate doesn't change sides with every message */
int chat_right_corner(float w, float h) {
    int x, y, cw, ch, half = 256 - left_edge();
    if (!in_play()) return 0;
    place(&x, &y, &cw, &ch);
    return x + cw > 256 + half - 2 * half * w && y < 384 * h;
}

/* ---- writing ---- */
static void open_chat(void) {
    s_open = 1;
    s_skip = 1;   /* the key that opened it types nothing */
    s_drag = s_over = 0;
    pc_text_begin();
    host_log("chat: open\n");
}
static void close_chat(void) {
    s_open = 0;
    s_hold = 1;   /* Enter and Esc are the game's again once they were let go */
    s_all_left = AFTER_SENT + FADE;
    if (s_drag) game_settings_save();
    s_drag = 0;
    gfx_cursor_shape(0);
    host_log("chat: closed\n");
}

static void type(int c) {
    int n = (int)strlen(s_text);
    if (c >= 32 && c < 127 && n < CHAT_TEXT - 1) {
        s_text[n] = (char)c;
        s_text[n + 1] = 0;
    }
}

static void send_line(void) {
    int n = (int)strlen(s_text), a = 0, slot = pc_pad_keyboard_player();
    while (n > 0 && s_text[n - 1] == ' ') s_text[--n] = 0;
    while (s_text[a] == ' ') a++;
    if (s_text[a] != 0 && !online_say(slot, s_text + a)) return;   /* too many at once: it stays to be sent in a moment */
    s_text[0] = 0;
    close_chat();
}

static void write_step(void) {
    int c, k;
    pc_text_begin();
    if (s_skip && !pc_chat_key_down()) s_skip = 0;
    while (s_open && (c = pc_text_char()) != 0) {
        if (s_skip && pc_chat_key_types()) continue;
        if (c == 13) {
            send_line();
        } else if (c == 27) {
            s_text[0] = 0;
            close_chat();
        } else if (c == 8) {
            int n = (int)strlen(s_text);
            if (n > 0) s_text[n - 1] = 0;
        } else if (c == 22) {   /* Ctrl+V */
            char clip[CHAT_TEXT];
            online_paste(clip, sizeof clip);
            for (k = 0; clip[k] != 0; k++) type(clip[k] == '\r' || clip[k] == '\n' || clip[k] == '\t' ? ' ' : clip[k]);
        } else {
            type(c);
        }
    }
}

/* the mouse in play while the chat is open: drags the window, or its corner */
static void mouse_step(void) {
    const PcMouse* m = pc_mouse();
    int x, y, w, h, grip;
    place(&x, &y, &w, &h);
    grip = inside(m, x + w - GRIP, y + h - GRIP, GRIP + 4, GRIP + 4);
    if (m->lclick && (grip || inside(m, x, y, w, h))) {
        s_drag = grip ? 2 : 1;
        s_grab_x = grip ? x + w - m->x : m->x - x;
        s_grab_y = grip ? y + h - m->y : m->y - y;
    }
    if (s_drag && !m->ldown) {
        s_drag = 0;
        game_settings_save();
        host_log("chat: window at %d,%d size %dx%d\n", g_game.chat_x, g_game.chat_y, g_game.chat_w, g_game.chat_h);
    }
    if (s_drag == 1) {
        g_game.chat_x = m->x - s_grab_x - left_edge();
        g_game.chat_y = m->y - s_grab_y;
    } else if (s_drag == 2) {   /* the upper left corner stays */
        g_game.chat_w = clamp(m->x + s_grab_x - x, MIN_W, 512 - left_edge() - 4 - x);
        g_game.chat_h = clamp(m->y + s_grab_y - y, MIN_H, BOTTOM - y);
    }
    if (s_drag) {   /* what is kept is where it really stands */
        place(&x, &y, &w, &h);
        g_game.chat_x = x - left_edge();
        g_game.chat_y = y;
        g_game.chat_w = w;
        g_game.chat_h = h;
    }
    s_over = s_drag || grip || inside(m, x, y, w, h);
    gfx_cursor_shape(s_drag ? s_drag : grip ? 2 : 0);
}

void chat_tick(void) {
    int i, down = pc_chat_key_down(), pressed = down && !s_key_was, room = in_room(), play = in_play();
    s_key_was = down;
    s_tick_frame = host_frame_number();
    if (s_hold && !pc_chat_keys_held()) s_hold = 0;
    for (i = 0; i < s_n; i++) {   /* the colour follows the hero */
        Said* s = &s_said[i];
        int c;
        if (s->slot < 0) continue;
        if (!net_on() || !online_here(s->slot)) {
            s->slot = -1;
            continue;
        }
        c = hero_colour(s->slot);
        if (c >= 0) s->colour = c;
    }
    if (!net_on() || (!room && !play)) {
        if (s_open) close_chat();
        return;
    }
    if (s_open) {
        write_step();
        if (s_open && pressed && !pc_chat_key_types()) close_chat();   /* what was written stays for the next time */
        if (s_open && room && chat_clicked_away()) close_chat();
        if (s_open && play) mouse_step();
    } else if (pressed || (room && pc_mouse()->lclick && !chat_clicked_away())) {
        open_chat();
    }
}

/* ---- drawing ---- */
static float char_width(int c) { return c < 32 || c > 126 ? 0 : pc_plain_width(FONT, c, SIZE); }
static int text_width(const char* t) {
    float w = 0;
    for (; *t != 0; t++) w += char_width(*t);
    return (int)(w + 0.99f);
}

/* smaller is nearer: the letters lie over their dark edge, and both over windows and the heroes' names (0.25) */
#define Z_TEXT 0.1875f
#define Z_EDGE 0.21875f
static void letters(int x, int y, float z, u32 rgb, int clear, const char* t) {
    MBTextMsg* m = DrawTextScaled(1, y, FONT, rgb, SIZE, (char*)t);
    if (m == NULL) return;
    m->x = (s16)x;   /* also left of the 4:3 part, where MBDrawText would centre it */
    m->z = z;
    MBFontMsgSetAlpha(m, clear);
}
/* text with a dark edge, so it can be read over anything; alpha 0-1 */
static void words(int x, int y, u32 rgb, float alpha, const char* t) {
    int clear = 255 - (int)(255 * alpha);
    if (t[0] == 0 || alpha <= 0) return;
    letters(x - 1, y - 1, Z_EDGE, 0, clear, t);
    letters(x + 1, y + 1, Z_EDGE, 0, clear, t);
    letters(x, y, Z_TEXT, rgb, clear, t);
}

static MBBlitLetter* quad_at(int x, int y, float z, int w, int h, u32 rgb, int alpha) {
    MBBlitLetter* q = (MBBlitLetter*)MBNewTempQuad();
    MBBlitSetPos((MBBlit*)q, x, y, z);
    MBBlitSetSize((MBBlit*)q, w, h);
    q->argb[0] = (u32)alpha << 24 | rgb;
    return q;
}
static void quad(int x, int y, int w, int h, u32 rgb, int alpha) {
    quad_at(x, y, 1.0f, w, h, rgb, alpha)->tex_idx = PC_QUAD_UNDER_TEXT;
}

/* breaks a text into lines at the spaces: the first begins at `first`, the others at INDENT */
typedef struct Line { int from, n; } Line;
static int wrap(const char* t, int first, int width, Line* out, int max) {
    int at = 0, n = 0;
    do {
        int room = width - (n == 0 ? first : INDENT), k = at, cut = -1;
        float w = 0;
        while (t[k] != 0 && w + char_width(t[k]) <= room) {
            w += char_width(t[k]);
            if (t[k] == ' ') cut = k;
            k++;
        }
        if (t[k] != 0) {
            if (cut >= at && t[k] != ' ') k = cut + 1;
            else if (n == 0 && first > INDENT && t[k] != ' ') k = at;   /* a long word: from the next line on */
            else if (k == at) k = at + 1;
        }
        out[n].from = at;
        out[n].n = k - at;
        n++;
        at = k;
        while (t[at] == ' ' && t[k] != 0) at++;
    } while (t[at] != 0 && n < max);
    return n;
}
static const char* part(const char* t, const Line* l) {
    static char out[CHAT_TEXT];
    snprintf(out, sizeof out, "%.*s", l->n, t + l->from);
    return out;
}

/* the line being written, from the bottom up; returns the height it takes */
static int draw_input(int x, int bottom, int w, int most) {
    Line l[MAX_LINES];
    char shown[CHAT_TEXT];
    int n, i, skip, cx = 0;
    snprintf(shown, sizeof shown, "%s", s_text);
    n = wrap(shown, INDENT, w - 2, l, MAX_LINES);
    skip = n > most ? n - most : 0;   /* the end is what is being written */
    for (i = skip; i < n; i++) {
        const char* t = part(shown, &l[i]);
        words(x + INDENT, bottom - (n - i) * PITCH, 0xFFFFFF, 1, t);
        cx = x + INDENT + text_width(t);
    }
    words(x, bottom - (n - skip) * PITCH, DIM, 1, ">");
    if ((int)(host_seconds() * 2) % 2 == 0) {
        quad_at(cx + 2, bottom - PITCH + 1, Z_EDGE, 1, PITCH - 1, 0, 0x80);
        quad_at(cx + 1, bottom - PITCH, Z_TEXT, 1, PITCH - 1, 0xFFFFFF, 0x80);
    }
    return (n - skip) * PITCH;
}

/* the newest messages, from the bottom up. all: how visible every one is at least */
static void draw_said(int x, int top, int bottom, int w, float all) {
    int i, k, y = bottom;
    for (i = s_n - 1; i >= 0 && y - PITCH >= top; i--) {
        const Said* s = &s_said[i];
        Line l[MAX_LINES];
        char who[24];
        float a = s->left >= FADE ? 1 : s->left <= 0 ? 0 : (float)(s->left / FADE);
        int tw = text_width(s->when) + 4, first, n;
        if (a < all) a = all;
        if (a <= 0) break;
        snprintf(who, sizeof who, "%s:", s->who);
        while ((k = (int)strlen(who)) > 5 && tw + text_width(who) > w) strcpy(who + k - 2, ":");   /* a wide name in a narrow window */
        first = tw + text_width(who) + (int)(char_width(' ') + 0.5f);
        n = wrap(s->text, first, w, l, MAX_LINES);
        y -= n * PITCH;
        for (k = 0; k < n; k++)
            if (y + k * PITCH >= top) words(x + (k == 0 ? first : INDENT), y + k * PITCH, s_rgb[s->colour & 7], a, part(s->text, &l[k]));
        if (y >= top) {
            words(x, y, DIM, a, s->when);
            words(x + tw, y, s_rgb[s->colour & 7], a, who);
        }
    }
}

static void pass_time(void) {
    double now = host_seconds(), dt = now - s_drawn_at;
    int i;
    s_drawn_at = now;
    if (dt > 0.1) dt = 0.1;   /* it was not on screen: a menu, a level loading */
    for (i = 0; i < s_n; i++)
        if (s_said[i].left > 0) s_said[i].left -= dt;
    if (!s_open && s_all_left > 0) s_all_left -= dt;
}

void chat_room(int x, int y, int w, int h) {
    int in = 0;
    s_room_frame = host_frame_number();
    s_room[0] = x;
    s_room[1] = y;
    s_room[2] = w;
    s_room[3] = h;
    s_from_room = 1;
    pass_time();
    pc_text_plain = 1;
    x += 6;
    w -= 12;
    y += 4;
    h -= 6;
    if (s_open) {
        in = draw_input(x, y + h, w, 2);
    } else {
        char key[40], t[80];
        pc_chat_key_name(key, sizeof key);
        if (s_text[0] != 0) snprintf(t, sizeof t, "> %.60s", s_text);
        else if (key[0] != 0) snprintf(t, sizeof t, "Press %s to chat", key);
        else snprintf(t, sizeof t, "Click here to chat");
        while (text_width(t) > w) t[strlen(t) - 1] = 0;
        words(x, y + h - PITCH, DIM, 0.8f, t);
        in = PITCH;
    }
    draw_said(x, y, y + h - in - 2, w, 1);
    pc_text_plain = 0;
}

void chat_draw(void) {
    int x, y, w, h, in = PITCH;
    float all;
    if (!in_play()) return;
    if (s_from_room) {   /* the waiting room's messages come along into the game */
        s_from_room = 0;
        if (s_n > 0) s_all_left = AFTER_HEARD + FADE;
    }
    pass_time();
    place(&x, &y, &w, &h);
    pc_text_plain = 1;
    if (s_open) {
        int k;
        if (s_over) {   /* only then: else it is bare text */
            quad(x, y, w, h, 0x0C0703, 0x60);
            quad(x, y, w, 1, GOLD, 0x80);
            quad(x, y + h - 1, w, 1, GOLD, 0x80);
            quad(x, y + 1, 1, h - 2, GOLD, 0x80);
            quad(x + w - 1, y + 1, 1, h - 2, GOLD, 0x80);
            for (k = 0; k < 3; k++)   /* the corner to pull */
                quad(x + w - 3 - 3 * k, y + h - 3, 2, 2, PAPER, 0x60), quad(x + w - 3, y + h - 3 - 3 * k, 2, 2, PAPER, 0x60);
        }
        in = draw_input(x + 4, y + h - 2, w - 16, (h - 4) / PITCH - 1);
    }
    all = s_open || s_all_left >= FADE ? 1 : s_all_left <= 0 ? 0 : (float)(s_all_left / FADE);
    draw_said(x + 4, y + 2, y + h - in - 3, w - 8, all);
    pc_text_plain = 0;
}
