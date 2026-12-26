/* Bind Controls: one list, an action on every line with the buttons it is on, and nothing else on it moves. From there "Try It Out" opens
 * a page with the hero in a large window (heroview.c) and the controller or keyboard below it, where every press lights up; the hero gets
 * everything until the pause button. And the page a new player sees once before the first game, with the same picture. They are pages of
 * the game's menus (options.c modes 56 and 57), but draw and steer themselves; everything to pick on them is an Item on a line: up and
 * down go from line to line, left and right along it. */
#include "common.h"
#include "code/game/btext.h"
#include "code/game/sounds.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_model.h"
#include "game/mbobject.h"
#include "bindview.h"
#include "gamepad.h"
#include "gfx.h"
#include "heroview.h"
#include "host.h"
#include "items_pc.h"
#include "menu_pc.h"
#include "padart.h"
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* pad.c */
int pc_pad_bind_count(int kind);
const char* pc_pad_bind_name(int port, int kind, int row);
int pc_pad_bind_slots(int kind);
unsigned pc_pad_bind_id(int who, int kind, int row, int slot);
void pc_pad_bind_capture(int port, int who, int kind, int row, int slot);
int pc_pad_bind_capturing(int port);
int pc_pad_bind_result(int* moved);
void pc_pad_bind_cancel(int port);
void pc_pad_bind_clear(int port);
void pc_pad_bind_reset(int who, int kind);
int pc_pad_bind_device(int port);
int pc_pad_layout(int who);
void pc_pad_set_layout(int who, int layout);
unsigned pc_pad_try_buttons(int port, float axes[4]);
int pc_pad_scheme(int chan);   /* controls.c: 2 = the right stick fires */
int pc_pad_cursor_aim(void);
int pc_pad_try_key(int vk);
void pc_pad_try_hold(int port);
int pc_pad_family(int port);
unsigned pc_pad_menu_buttons(void);
void pc_vk_name(int vk, char* out, int n);
s32 pc_font_has(s32 c);              /* options.c: the menu font has this letter */
int pc_menulog(void);

#define FONT 6
#define INK 0xF0E2BE                 /* light parchment */
#define DIM 0xA89A80
#define GOLD 0xE8B64C
#define PURPLE 0x6D34C4

/* ---- the rows, by action; the numbers are pad.c's ---- */
enum { ROW_MOVE = -1, ROW_END = -2 };
static const signed char s_pad_rows[] = {0, 3, 2, 1, 5, 4, 6, 8, 9, 10, 11, 7, ROW_END};
static const signed char s_key_rows[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 16, 17, 11, ROW_END};
/* the first-time page has the ones a new player needs */
static const signed char s_pad_first[2][7] = {{ROW_MOVE, 6, 5, 8, 11, ROW_END}, {0, 3, 2, 1, 4, 7, ROW_END}};
static const signed char s_key_first[2][7] = {{ROW_MOVE, 10, 8, 12, 15, ROW_END}, {4, 5, 6, 7, 9, 11, ROW_END}};
static const unsigned s_pad_hero[] = {HERO_ATTACK, HERO_TURBO, HERO_MAGIC, HERO_HEAVY, HERO_COMBO, HERO_CHARGE, HERO_STRAFE, 0, HERO_ITEM, HERO_ITEM_CLOSE, HERO_ITEM_PREV, HERO_ITEM_NEXT};
static const unsigned s_key_hero[] = {0, 0, 0, 0, HERO_ATTACK, HERO_HEAVY, HERO_MAGIC, HERO_TURBO, HERO_CHARGE, HERO_COMBO, HERO_STRAFE, 0,
                                      HERO_ITEM, HERO_ITEM_CLOSE, HERO_ITEM_PREV, HERO_ITEM_NEXT, 0, 0};
#define PAD_PAUSE 7
#define KEY_PAUSE 11

enum { I_TAB, I_SLOT, I_TRY, I_BACK, I_LAYOUT, I_RESET, I_REMOVE, I_CANCEL, I_PLAY, I_CHANGE };
typedef struct { f32 x, y, w, h; int what, a, b, line; } Item;   /* a, b: the row and its box, or which tab or layout */
#define ITEMS 90
#define ROWS 24

static struct {
    int pidx, who, first;
    int family;            /* padart.h: whose picture */
    int trying;            /* the hero has all buttons; 2: until what is held at the end is let go */
    int busy;              /* it listened for a button the frame before */
    int changed;
    int row, slot;         /* the box that is being set */
    int what, a, b;        /* where the player is, as in Item */
    int line;              /* the line that is being put on the page */
    int col;               /* the box in its row the player was on last: up and down stay in that column */
    int own;               /* the family the player picked, while Try It Out shows the device that is used */
    double shone;          /* when the lights below were worked out last */
    f32 glow[PADART_PARTS], lit[ROWS];   /* Try It Out: how much a button or a row still shines after its press, 0-1 */
    double since[PADART_PARTS];          /* ... and when it was pressed */
    char on[PADART_PARTS];
    Item item[ITEMS];
    int items;
    unsigned was;          /* the controller's buttons the frame before */
    char note[96];
    double noted;
    f32 in;
    unsigned press;        /* the buttons and arrow keys that were held the frame before */
    int pressed;           /* the frame one of them was held last */
    int repeat;            /* the frame a held direction moves on again */
    int late, due;         /* what a button asked for, and the frame it is done: the next menu must not hear that press too */
} v;
static int s_drawn = -1;   /* the family whose picture is there */

static int kind(void) { return v.family != PADART_KEYS; }

/* ---- drawing: flat boxes, then pictures, then words (mb_blit.c) ---- */
static void box(f32 x, f32 y, f32 w, f32 h, u32 rgb, f32 alpha) {
    MBBlitLetter* q = MBNewTempQuad();
    int x0 = (int)floorf(x + 0.5f), y0 = (int)floorf(y + 0.5f);
    MBBlitSetPos((MBBlit*)q, x0, y0, 1.0f);
    MBBlitSetSize((MBBlit*)q, (int)floorf(x + w + 0.5f) - x0, (int)floorf(y + h + 0.5f) - y0);
    q->argb[0] = (u32)(128 * alpha * v.in) << 24 | rgb;
    q->tex_idx = PC_QUAD_UNDER_TEXT;
}
static void frame(f32 x, f32 y, f32 w, f32 h, u32 rgb) {
    box(x, y, w, 1, rgb, 1);
    box(x, y + h - 1, w, 1, rgb, 1);
    box(x, y + 1, 1, h - 2, rgb, 1);
    box(x + w - 1, y + 1, 1, h - 2, rgb, 1);
}
static void picture(int which, f32 x, f32 y, f32 w, f32 h, u32 rgb, f32 alpha) {
    int x0 = (int)floorf(x + 0.5f), y0 = (int)floorf(y + 0.5f), x1 = (int)floorf(x + w + 0.5f), y1 = (int)floorf(y + h + 0.5f);
    MBBlit* b;
    if (x1 <= x0 || y1 <= y0) return;
    b = MBNewTempBlit((s32)MBOX_FindTexture("KEY_ICON", 0), x0, y0, x1 - x0, y1 - y0);
    b->prompt_player = ICON_BASE + which;
    MBBlitSetColor(b, rgb);
    MBBlitSetAlpha(b, (u32)(255 - 255 * alpha * v.in));
}
/* side: 0 from x on, 1 in the middle of x */
static void words(f32 x, f32 y, f32 scale, u32 rgb, f32 room, int side, const char* text) {
    char t[100];
    int i;
    f32 wide;
    MBTextMsg* m;
    if (v.in < 0.5f) return;
    snprintf(t, sizeof t, "%s", text);
    for (i = 0; t[i]; i++)
        if (t[i] != ' ' && !pc_font_has((u8)t[i])) t[i] = ' ';
    wide = FontStringWidth(t, FONT, scale);
    if (wide > room) scale *= room / wide, wide = room;
    m = DrawTextScaled(1, (s32)(y + 0.5f), FONT, rgb, scale, t);
    if (m != NULL) m->x = (s16)floorf((side ? x - wide / 2 : x) + 0.5f);
}
static f32 middle(f32 y, f32 h, f32 scale) { return y + (h - FontHeight(FONT, scale)) / 2; }   /* where words stand in the middle */

/* what is written on a button; for the keyboard also keys that are not in the picture */
static const char* label(unsigned id, char* room, int n) {
    const char* t = padart_label(v.family, id);
    if (v.family == PADART_KEYS && (*t == 0 || (*t != 0 && t[1] == 0 && !pc_font_has((u8)*t)) || id < 8 || id > 255)) {
        pc_vk_name((int)id, room, n);
        return room;
    }
    return t;
}
/* a button in a box of this size */
static void button(unsigned id, f32 x, f32 y, f32 w, f32 h, int on) {
    unsigned back, ink;
    int sign = padart_sign(v.family, id);
    char room[48];
    padart_colours(v.family, id, &back, &ink);
    if (on) back = PURPLE, ink = 0xFFFFFF;
    if (padart_round(v.family, id)) {
        picture(ICON_ROUND, x + w / 2 - h / 2, y, h, h, back, 1);
        if (on) picture(ICON_ROUND, x + w / 2 - h / 2, y, h, h, 0xFFFFFF, 0.15f);
    } else {
        box(x, y, w, h, back, 1);
    }
    if (sign >= 0) picture(ICON_SIGN + sign, x + w / 2 - h * 0.36f, y + h * 0.14f, h * 0.72f, h * 0.72f, ink, 1);
    else words(x + w / 2, middle(y, h, 0.44f), 0.44f, ink, w - 7, 1, label(id, room, sizeof room));
}

static int down(unsigned id) {
    float axes[4];
    return id && (kind() ? (pc_pad_try_buttons(v.pidx, axes) & id) != 0 : pc_pad_try_key((int)id));
}
static int held(int row) {
    int k, n = pc_pad_bind_slots(kind());
    for (k = 0; k < n; k++)
        if (down(pc_pad_bind_id(v.who, kind(), row, k))) return 1;
    return 0;
}
static int row_has(int row, unsigned part) {
    int k, n = pc_pad_bind_slots(kind());
    for (k = 0; k < n; k++) {
        unsigned id = pc_pad_bind_id(v.who, kind(), row, k);
        if (id && (kind() ? id == part : padart_same_key(id, part))) return 1;
    }
    return 0;
}

/* the small pictures: a round button, the signs on buttons, plain white */
static void small_pictures(void) {
    static int made;
    unsigned char* px;
    int s;
    if (made || (px = (unsigned char*)malloc(ICON_SIZE * ICON_SIZE * 4)) == NULL) return;
    made = 1;
    padart_draw_disc(ICON_SIZE, px);
    gfx_icon_picture(ICON_ROUND, px);
    for (s = 0; s < SIGN_COUNT; s++) {
        padart_draw_sign(s, ICON_SIZE, px);
        gfx_icon_picture(ICON_SIGN + s, px);
    }
    memset(px, 255, ICON_SIZE * ICON_SIZE * 4);
    gfx_icon_picture(ICON_WHITE, px);
    free(px);
}

/* the picture; the buttons that are held light up, on the Try It Out page with a flash, and they fade when they are let go */
static void device(f32 x, f32 y, f32 w) {
    static unsigned char* px;
    PadPart p[PADART_PARTS];
    int i, r, n = padart_parts(v.family, p), rows = pc_pad_bind_count(kind());
    f32 k = w / PADART_W;
    float axes[4];
    unsigned b = kind() ? pc_pad_try_buttons(v.pidx, axes) : 0;
    char room[48];
    if (s_drawn != v.family) {
        if (px == NULL) px = (unsigned char*)malloc(PADART_W * 2 * PADART_H * 2 * 4);
        if (px == NULL) return;
        padart_draw(v.family, PADART_W * 2, PADART_H * 2, px);
        gfx_icon_picture_size(ICON_DEVICE, PADART_W * 2, PADART_H * 2, px);
        s_drawn = v.family;
    }
    picture(ICON_DEVICE, x, y, w, w * PADART_H / PADART_W, 0xFFFFFF, 1);
    for (i = 0; i < n; i++) {
        const PadPart* q = &p[i];
        f32 px0 = x + q->x * k, py0 = y + q->y * k, pw = q->w * k, ph = q->h * k, a = 0;
        unsigned back, ink, lit = 0xFFFFFF;
        int sign = padart_sign(v.family, q->id), used = 0, stick = kind() && (q->id & (GP_LS | GP_RS));
        int down = kind() ? (b & q->id) != 0 : pc_pad_try_key((int)q->id);
        if (stick && !down) {
            const float* t = q->id == GP_LS ? axes : axes + 2;
            if (fabsf(t[0]) + fabsf(t[1]) > 0.35f) px0 += t[0] * 3, py0 -= t[1] * 3, a = 0.45f;
        }
        for (r = 0; r < rows && !used; r++) used = row_has(r, q->id);
        if (v.trying) {
            if (down && !v.on[i]) v.since[i] = v.shone;
            v.on[i] = (char)down;
            v.glow[i] = down ? 1 : v.glow[i];
            if (v.glow[i] * 0.95f > a) a = v.glow[i] * 0.95f;
        } else if (down) {
            a = 0.95f;
        }
        {
            int shape = q->r >= q->w / 2 - 0.1f && q->w == q->h ? ICON_ROUND : ICON_WHITE;
            f32 flash = v.trying && v.since[i] > 0 ? 1 - (f32)(v.shone - v.since[i]) / 0.18f : 0;
            if (!kind() && used && a < 0.30f) picture(shape, px0, py0, pw, ph, GOLD, 0.30f);
            if (a > 0) picture(shape, px0, py0, pw, ph, 0x8A4CF0, a);
            if (flash > 0.4f) lit = PURPLE;
            if (flash > 0) picture(shape, px0 - 2 * flash, py0 - 2 * flash, pw + 4 * flash, ph + 4 * flash, 0xFFFFFF, flash * 0.8f);
        }
        padart_colours(v.family, q->id, &back, &ink);
        if (a > 0.5f) ink = lit;
        if (sign >= 0) picture(ICON_SIGN + sign, px0 + pw * 0.2f, py0 + ph * 0.2f, pw * 0.6f, ph * 0.6f, ink, 1);
        else if (!stick && (kind() ? w > 200 || pw < 13 || (q->id & (GP_LT | GP_RT | GP_LB | GP_RB)) : (used || down) && q->id >= 8 && q->id < 256))
            words(px0 + pw / 2, middle(py0, ph, kind() ? k * 0.95f : 0.26f), kind() ? k * 0.95f : 0.26f, ink, pw - 1, 1, label(q->id, room, sizeof room));
    }
}

/* the window with the hero; black where there is no model */
static void window(f32 x, f32 y, f32 w, f32 h) {
    static const struct { unsigned bit; const char* name; } doing[] = {
        {HERO_COMBO, "Team Combo"}, {HERO_MAGIC, "Magic"}, {HERO_HEAVY, "Heavy Attack"}, {HERO_ATTACK, "Attack"},
        {HERO_ITEM, "Items"}, {HERO_CHARGE, "Charge"}, {HERO_TURBO, "Turbo and Block"}, {HERO_STRAFE, "Strafe"}};
    int i, now = hero_view_doing(), which = hero_view_picture();
    frame(x - 1, y - 1, w + 2, h + 2, v.trying ? 0xB58CFF : 0x9A7030);
    box(x, y, w, h, 0x100C0A, 1);
    if (which) picture(which, x, y, w, h, 0xFFFFFF, 1);
    for (i = 0; i < (int)(sizeof doing / sizeof doing[0]); i++) {
        if (!(now & doing[i].bit)) continue;
        words(x + w / 2, y + h - 14, 0.44f, 0xFFFFFF, w - 8, 1, doing[i].name);
        return;
    }
}

/* ---- the items ---- */
static Item* put(int what, int a, int b, f32 x, f32 y, f32 w, f32 h) {
    Item* t = &v.item[v.items < ITEMS - 1 ? v.items++ : ITEMS - 1];
    t->what = what; t->a = a; t->b = b;
    t->x = x; t->y = y; t->w = w; t->h = h;
    t->line = v.line;
    return t;
}
static int at(const Item* t) { return t->what == v.what && t->a == v.a && t->b == v.b; }
static void go(const Item* t) {
    v.what = t->what; v.a = t->a; v.b = t->b;
    if (t->what == I_SLOT) v.col = t->b;
}
static void go_to(int what, int a, int b) { v.what = what; v.a = a; v.b = b; }
static void plate(const Item* t, int chosen, const char* text) {   /* a button of the page */
    int on = at(t);
    box(t->x, t->y, t->w, t->h, on ? 0x5A2BA8 : chosen ? 0x4A3A22 : 0x2A1A10, 1);
    frame(t->x, t->y, t->w, t->h, on ? 0xD8BEFF : chosen ? GOLD : 0x6A5030);
    words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, on || chosen ? 0xFFFFFF : INK, t->w - 6, 1, text);
}
/* where the player comes to on a line: the same box as on the last row, what is chosen now, or the first one */
static int first_choice(const Item* t) {
    switch (t->what) {
    case I_SLOT: return t->b == v.col ? 100 : t->b < v.col ? t->b : -1;
    case I_TAB: return t->a == v.family;
    case I_LAYOUT: return t->a == pc_pad_layout(v.who);
    case I_TRY: return 1;
    }
    return 0;
}
static void move(int dx, int dy) {
    int i, from = 0, best = -1, line, last = 0;
    for (i = 0; i < v.items; i++) {
        if (at(&v.item[i])) from = i;
        if (v.item[i].line > last) last = v.item[i].line;
    }
    if (dx) {
        i = from + dx;   /* they were put from left to right */
        if (i >= 0 && i < v.items && v.item[i].line == v.item[from].line) go(&v.item[i]);
        return;
    }
    line = (v.item[from].line + dy + last + 1) % (last + 1);   /* from the last line on to the first */
    if (line == v.item[from].line) return;
    for (i = 0; i < v.items; i++)
        if (v.item[i].line == line && (best < 0 || first_choice(&v.item[i]) > first_choice(&v.item[best]))) best = i;
    if (best >= 0) {
        int col = v.col;
        go(&v.item[best]);
        v.col = col;
    }
}

static void note(const char* fmt, const char* a, const char* b, const char* c) {
    snprintf(v.note, sizeof v.note, fmt, a, b, c);
    v.noted = host_seconds();
}
static const char* row_name(int row) {
    return row == ROW_MOVE ? "Move" : pc_pad_bind_name(v.pidx, kind(), row);
}

/* the actions, one on a line, with their boxes */
#define LIST_X 72.0f
#define LIST_W 368.0f
static void list(const signed char* rows, f32 y, f32 pitch) {
    int k, i, n = pc_pad_bind_slots(kind());
    f32 h = pitch - 2, room = kind() ? 184 : 232, bw = room / n;
    for (i = 0; *rows != ROW_END; rows++, y += pitch, i++) {
        int row = *rows, asked = v.busy && v.row == row, mine = asked || (!v.busy && v.what == I_SLOT && v.a == row);
        box(LIST_X, y, LIST_W, h, mine ? 0x4A2390 : i % 2 ? 0x17100C : 0x211711, 1);
        words(LIST_X + 8, middle(y, h, 0.46f), 0.46f, mine ? 0xFFFFFF : v.busy ? DIM : INK, LIST_W - room - 14, 0, row_name(row));
        for (k = 0; k < n; k++) {
            unsigned id = pc_pad_bind_id(v.who, kind(), row, k);
            int asks = asked && v.slot == k;
            Item* t;
            if (!id && k > 0 && !pc_pad_bind_id(v.who, kind(), row, k - 1) && !asks) break;   /* one empty box is enough */
            t = put(I_SLOT, row, k, LIST_X + LIST_W - room + k * bw, y + 1, bw - 4, h - 2);
            if (asks) {
                box(t->x, t->y, t->w, t->h, host_frame_number() / 12 % 2 ? PURPLE : 0x8A4CF0, 1);
                words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, 0xFFFFFF, t->w, 1, "...");
            } else if (id) {
                button(id, t->x, t->y, t->w, t->h, 0);
            } else {
                box(t->x, t->y, t->w, t->h, 0x34281E, 1);
                words(t->x + t->w / 2, middle(t->y, t->h, 0.44f), 0.44f, DIM, t->w, 1, "+");
            }
            if (!v.busy && at(t)) {
                frame(t->x - 1, t->y - 1, t->w + 2, t->h + 2, 0xFFFFFF);
                frame(t->x - 2, t->y - 2, t->w + 4, t->h + 4, 0xE2CCFF);
            }
        }
        v.line++;
    }
}

/* the first-time page: an action, and the buttons it is on */
static void call_outs(const signed char* rows, f32 x, f32 y, f32 w) {
    for (; *rows != ROW_END; rows++, y += 39) {
        int row = *rows, k, n = 0, live = row >= 0 && held(row);
        unsigned id[4];
        box(x, y, w, 36, live ? 0x4A2390 : 0x1C130E, live ? 1 : 0.85f);
        words(x + w / 2, y + 2, 0.40f, live ? 0xFFFFFF : INK, w - 6, 1, row_name(row));
        if (row == ROW_MOVE && kind()) {
            words(x + w / 2, y + 18, 0.40f, DIM, w - 6, 1, "Left Stick");
            continue;
        }
        if (row == ROW_MOVE)
            for (k = 0; k < 4; k++) id[n++] = pc_pad_bind_id(v.who, 0, k, 0);
        else
            for (k = 0; k < 2; k++)
                if ((id[n] = pc_pad_bind_id(v.who, kind(), row, k)) != 0) n++;
        for (k = 0; k < n; k++)
            if (id[k]) button(id[k], x + w / 2 - n * (w - 6) / (n > 2 ? 4 : 2) / 2 + k * (w - 6) / (n > 2 ? 4 : 2) + 1, y + 17, (w - 6) / (n > 2 ? 4 : 2) - 2, 16, 0);
        if (n == 0) words(x + w / 2, y + 18, 0.40f, DIM, w - 6, 1, "None");
    }
}

/* ---- what happens ---- */
static void set_family(int f) {
    v.family = f;
    v.note[0] = 0;
    if (pc_menulog()) host_log("bind screen: %s\n", padart_family(f));
}
void bind_view_open(int pidx, int who, int first) {
    int was = v.changed;
    memset(&v, 0, sizeof v);
    v.changed = was;
    v.pidx = pidx < 0 ? 0 : pidx;
    v.who = who;
    v.first = first;
    v.press = ~0u;         /* what opened the page is let go first */
    v.row = v.slot = -1;
    set_family(pc_pad_bind_device(v.pidx) == 1 ? pc_pad_family(v.pidx) : PADART_KEYS);
    if (first) go_to(I_PLAY, 0, 0);
    else go_to(I_SLOT, kind() ? 0 : 4, 0);
}
int bind_view_busy(void) { return v.busy || v.trying; }
int bind_view_changed(void) {
    int c = v.changed;
    v.changed = 0;
    return c;
}
int bind_view_first_due(void) {
    static int test = -1;
    if (test < 0) test = getenv("GDL_FIRST") != NULL;   /* the scripted tests go straight on */
    if (g_host.headless && !test) return 0;
    return !g_game.controls_seen;
}

static void dark(void) {   /* no light is on */
    memset(v.glow, 0, sizeof v.glow);
    memset(v.lit, 0, sizeof v.lit);
    memset(v.since, 0, sizeof v.since);
    memset(v.on, 0, sizeof v.on);
}

static int select_item(const Item* t) {
    switch (t->what) {
    case I_TAB:
        set_family(t->a);
        break;
    case I_SLOT:
        v.row = t->a;
        v.slot = t->b;
        v.note[0] = 0;
        pc_pad_bind_capture(v.pidx, v.who, kind(), t->a, t->b);
        v.busy = pc_pad_bind_capturing(v.pidx);
        break;
    case I_TRY:
        v.trying = 1;
        v.own = v.family;
        v.shone = 0;
        dark();
        v.note[0] = 0;
        host_log("bind screen: the hero is played\n");
        break;
    case I_LAYOUT:
        pc_pad_set_layout(v.who, t->a);
        v.changed = 1;
        note(t->a ? "Attack and block without leaving the sticks%s%s%s" : "The buttons the game came with%s%s%s", "", "", "");
        break;
    case I_RESET:
        pc_pad_bind_reset(v.who, kind());
        v.changed = 1;
        note(v.who < 0 ? "Back to the controls the game came with%s%s%s" : "Back to the controls set in the main menu%s%s%s", "", "", "");
        break;
    case I_BACK:
        return BINDVIEW_BACK;
    case I_PLAY:
        return BINDVIEW_PLAY;
    case I_CHANGE:
        return BINDVIEW_CHANGE;
    }
    return BINDVIEW_STAY;
}

/* what is held for the hero on one kind of device; the buttons in `not` don't count */
void bind_view_read(int pidx, int who, int pad, unsigned not, HeroInput* in) {
    float axes[4] = {0, 0, 0, 0}, x = 0, y = 0;
    unsigned b = pad ? pc_pad_try_buttons(pidx, axes) : 0;
    int r, k, n = pc_pad_bind_count(pad);
    for (r = 0; r < n; r++) {
        int on = 0;
        for (k = 0; k < pc_pad_bind_slots(pad); k++) {
            unsigned id = pc_pad_bind_id(who, pad, r, k);
            if (id && (pad ? (b & ~not & id) != 0 : pc_pad_try_key((int)id))) on = 1;
        }
        if (!on) continue;
        in->held |= pad ? s_pad_hero[r] : s_key_hero[r];
        if (!pad && r < 4) r < 2 ? (y += r == 0 ? 1.0f : -1.0f) : (x += r == 3 ? 1.0f : -1.0f);
    }
    if (pad) x = axes[0], y = axes[1];
    if (fabsf(x) + fabsf(y) > fabsf(in->move_x) + fabsf(in->move_y)) in->move_x = x, in->move_y = y;
    if (pad && pc_pad_scheme(pidx) == 2 && fabsf(axes[2]) + fabsf(axes[3]) > 0) in->aim_x = axes[2], in->aim_y = axes[3];
}

/* the hero's window on the Try It Out page: as wide as the screen */
#define WINDOW_H 256.0f
static f32 window_w(void) { return 512 * gfx_wide_factor(); }
/* what the player holds goes to the hero; on the first-time page only what does nothing in a menu */
static void play(void) {
    HeroInput in = {0, 0, 0, 0, 0};
    if (kind() || v.trying) {
        bind_view_read(v.pidx, v.who, kind(), v.trying ? pc_items_try_keep(v.pidx) : pc_pad_menu_buttons() | GP_A | GP_B | GP_DUP | GP_DDOWN | GP_DLEFT | GP_DRIGHT, &in);
        if (v.trying) pc_items_try(v.pidx, kind(), &in.held);
        if (!v.trying) in.move_x = in.move_y = 0;
        else if (!kind() && pc_pad_cursor_aim() && (in.held & (HERO_ATTACK | HERO_HEAVY))) {   /* toward the pointer, as in a level */
            const PcMouse* m = pc_mouse();
            float x, y, far;
            hero_view_where(&x, &y);
            x = (m->x - (256 - window_w() / 2) - x * window_w()) / WINDOW_H;
            y = (y * WINDOW_H - m->y) * 2 / WINDOW_H;   /* the floor is seen from above, but low */
            far = __builtin_sqrtf(x * x + y * y);
            if (far > 0.02f) in.aim_x = x / far, in.aim_y = y / far;
        }
    }
    hero_view_frame(v.pidx, &in);
}

static void listen(void) {   /* the press that was waited for is over */
    int moved, set = pc_pad_bind_result(&moved);
    char room[48], a[64], b[64], c[64];
    unsigned id = pc_pad_bind_id(v.who, kind(), v.row, v.slot);
    if (set == 1) {
        snprintf(a, sizeof a, "%s", row_name(v.row));
        snprintf(b, sizeof b, "%s", id && padart_sign(v.family, id) < 0 ? label(id, room, sizeof room) : "");
        if (moved >= 0) {
            snprintf(c, sizeof c, "%s", row_name(moved));
            if (pc_pad_bind_id(v.who, kind(), moved, 0)) note("%s is set. %s has the other button now%s", a, c, "");
            else note(kind() ? "%s is set. %s has no button now%s" : "%s is set. %s has no key now%s", a, c, "");
        } else {
            note(b[0] ? "%s is on %s now%s" : "%s is set%s%s", a, b, "");
        }
        v.changed = 1;
    } else if (set == 2) {
        note("%s has one button less now%s%s", row_name(v.row), "", "");
        v.changed = 1;
    }
    v.row = v.slot = -1;
}

static void bind_page(void) {
    static const char* const layouts[2] = {"Original", "Thumbs on Sticks"};
    f32 x, w;
    int i, busy = pc_pad_bind_capturing(v.pidx);
    char t[96];
    words(256, 4, 0.72f, GOLD, 300, 1, "Bind Controls");
    for (i = 0, x = 60; i < PADART_FAMILIES; i++, x += 79) {
        if (!busy) plate(put(I_TAB, i, 0, x, 28, 76, 16), i == v.family, padart_family(i));   /* nothing else can be picked now */
    }
    v.line++;
    if (kind()) {
        int now = pc_pad_layout(v.who);
        if (!busy) {
            words(LIST_X + 8, middle(50, 16, 0.46f), 0.46f, INK, 160, 0, "Layout");
            for (i = 0, x = LIST_X + LIST_W - 184, w = 70; i < 2; i++, x += w + 4, w = 106) plate(put(I_LAYOUT, i, 0, x, 50, w, 16), now == i, layouts[i]);
        }
        v.line++;
    }
    list(kind() ? s_pad_rows : s_key_rows, kind() ? 72 : 50, kind() ? 20 : 14.6f);
    if (busy) {
        v.items = 0;
        snprintf(t, sizeof t, kind() ? "Press a button for %s" : "Press a key or mouse button for %s", row_name(v.row));
        words(256, 317, 0.52f, 0xFFFFFF, 480, 1, t);
        plate(put(I_REMOVE, 0, 0, 176, 336, 76, 18), 0, "Remove");
        plate(put(I_CANCEL, 0, 0, 260, 336, 76, 18), 0, "Cancel");
        return;
    }
    words(256, 318, 0.42f, INK, 480, 1,
          v.note[0] && host_seconds() - v.noted < 6 ? v.note : v.what == I_TRY ? "Play your hero with these controls"
          : v.who < 0 ? "Pick a box to change it. Counts for every hero" : "Pick a box to change it. Only for this hero");
    plate(put(I_BACK, 0, 0, LIST_X, 336, 80, 18), 0, "Back");
    plate(put(I_TRY, 0, 0, 196, 334, 120, 22), 1, "Try It Out");
    plate(put(I_RESET, 0, 0, LIST_X + LIST_W - 80, 336, 80, 18), 0, "Reset");
}

/* the hero, and below the device that is used, with every press on it */
static void try_page(void) {
    f32 w = window_w(), past = (f32)(host_seconds() - v.shone);
    int i, n = 0, rows = pc_pad_bind_count(kind());
    char t[96], name[48];
    unsigned id = pc_pad_bind_id(v.who, kind(), kind() ? PAD_PAUSE : KEY_PAUSE, 0);
    if (past < 0 || past > 0.1f) past = 0.1f;
    v.shone = host_seconds();
    for (i = 0; i < PADART_PARTS; i++) v.glow[i] = v.glow[i] > past * 4 ? v.glow[i] - past * 4 : 0;
    window(256 - w / 2, 0, w, WINDOW_H);
    pc_items_try_draw(256 + w / 2 - 8, 8, 1);
    words(256, 6, 0.72f, GOLD, 300, 1, "Try It Out");
    device(151, 264, 210);
    for (i = 0; i < rows && i < ROWS; i++) {
        int k, slots = pc_pad_bind_slots(kind());
        f32 y = 268 + n * 21;
        v.lit[i] = held(i) ? 1 : v.lit[i] > past * 2.5f ? v.lit[i] - past * 2.5f : 0;
        if (v.lit[i] <= 0 || n == 5) continue;
        for (k = 0, id = 0; k < slots; k++) {   /* the button of it that is held, or the last one that was */
            unsigned b = pc_pad_bind_id(v.who, kind(), i, k);
            if (b && (!id || down(b))) id = b;
        }
        if (id) button(id, 4, y, 44, 17, held(i));
        words(54, middle(y, 17, 0.46f), 0.46f, held(i) ? 0xFFFFFF : DIM, 92, 0, row_name(i));
        n++;
    }
    if (n == 0) words(4, 306, 0.46f, DIM, 142, 0, kind() ? "Press any button" : "Press any key");
    id = pc_pad_bind_id(v.who, kind(), kind() ? PAD_PAUSE : KEY_PAUSE, 0);
    snprintf(t, sizeof t, "%s", id && padart_sign(v.family, id) < 0 ? label(id, name, sizeof name) : "Esc");
    words(438, 296, 0.46f, INK, 140, 1, "To go back, press");
    words(438, 312, 0.56f, 0xFFFFFF, 140, 1, t);
}

static void first_page(void) {
    f32 in = v.family == PADART_DECK;
    words(256, 6, 0.80f, GOLD, 400, 1, "Your Controls");
    words(256, 30, 0.42f, INK, 480, 1, kind() ? "Press a button to see what it does" : "These are your keys and mouse buttons");
    device(in ? 92 : 126, 56, in ? 328 : 260);
    call_outs(kind() ? s_pad_first[0] : s_key_first[0], 4, 56, 84);
    call_outs(kind() ? s_pad_first[1] : s_key_first[1], 424, 56, 84);
    if (in) window(92 + 328 * (280 - 126) / 560.0f, 56 + 328 * 62 / 560.0f, 328 * 252 / 560.0f, 328 * 189 / 560.0f);
    else window(176, 194, 160, 120);
    plate(put(I_PLAY, 0, 0, 142, 328, 110, 20), 0, "Start Playing");
    plate(put(I_CHANGE, 0, 0, 260, 328, 110, 20), 0, "Change Controls");
}

/* The four directions, the button that selects and the one that goes back are always the same ones here, whatever they are bound to in
 * the game, so nobody can lock themselves out of this page. The menu's own answer to a press counts only when none of them is held */
static int steer(int key) {
    static const struct { unsigned button; int vk, key; } steers[] = {
        {GP_DUP, 0x26, BINDVIEW_UP}, {GP_DDOWN, 0x28, BINDVIEW_DOWN}, {GP_DLEFT, 0x25, BINDVIEW_LEFT}, {GP_DRIGHT, 0x27, BINDVIEW_RIGHT},
        {GP_A, 0, BINDVIEW_SELECT}, {GP_B, 0, BINDVIEW_LEAVE}};
    float axes[4];
    unsigned pad = pc_pad_try_buttons(v.pidx, axes), now = pad, fresh;
    int i, frame = host_frame_number();
    for (i = 0; i < 4; i++)
        if (pc_pad_try_key(steers[i].vk)) now |= steers[i].button;
    fresh = now & ~v.press;
    v.press = now;
    if (now) v.pressed = frame;
    if (v.late && frame >= v.due) {
        i = v.late;
        v.late = 0;
        return i;
    }
    for (i = 0; i < 6; i++) {
        if (fresh & steers[i].button) {
            v.repeat = frame + 12;
            if (key == BINDVIEW_NONE && i < 5 && !v.trying && !v.busy) i < 4 ? AudioCursorH() : AudioCursorSelect();   /* else the menu made its own */
            if (i < 4) return steers[i].key;
            v.late = steers[i].key;
            v.due = frame + 2;
            return BINDVIEW_NONE;
        }
        if (i < 4 && (now & steers[i].button) && frame >= v.repeat) {
            v.repeat = frame + 4;
            return steers[i].key;
        }
    }
    return frame - v.pressed > 3 ? key : BINDVIEW_NONE;
}

/* Try It Out shows the device that is used, where a player may have both */
static void use_family(void) {
    PadPart p[PADART_PARTS];
    float axes[4];
    int i, n, now = v.family;
    if (v.who >= 0) return;
    if (!kind()) {
        if (pc_pad_try_buttons(v.pidx, axes) || fabsf(axes[0]) + fabsf(axes[1]) + fabsf(axes[2]) + fabsf(axes[3]) > 0.5f)
            now = v.own != PADART_KEYS ? v.own : pc_pad_family(v.pidx);
    } else {
        n = padart_parts(PADART_KEYS, p);
        for (i = 0; i < n; i++)
            if (pc_pad_try_key((int)p[i].id)) now = PADART_KEYS;
    }
    if (now == v.family) return;
    v.family = now;
    dark();
}

int bind_view_frame(int key, float in) {
    const PcMouse* m = pc_mouse();
    int i, busy = pc_pad_bind_capturing(v.pidx), out = BINDVIEW_STAY;
    f32 side = 256 * gfx_wide_factor();
    v.in = in < 0 ? 0 : in > 1 ? 1 : in;
    if (v.busy && !busy) listen();
    v.busy = busy;
    if (busy || v.trying) v.late = 0;
    key = steer(key);
    if (v.trying) {
        int stop;
        use_family();
        stop = held(kind() ? PAD_PAUSE : KEY_PAUSE) || pc_pad_try_key(0x1B);
        if (v.trying == 1) pc_pad_try_hold(v.pidx);
        if (v.trying == 1 && !stop && v.was == 0) v.was = 1;   /* the press that began it is over */
        if (v.trying == 1 && stop && v.was) {
            v.trying = 0;
            v.was = 0;
            v.family = v.own;
            host_log("bind screen: the hero stands again\n");
        }
        key = BINDVIEW_NONE;
    } else {
        v.was = 0;
    }
    small_pictures();
    box(256 - side - 2, -2, 2 * side + 4, 388, 0x0A0705, 0.94f);
    v.items = v.line = 0;
    g_view_h = v.trying ? 720 : 960;
    g_view_w = v.trying ? (int)(g_view_h * window_w() / WINDOW_H + 1) & ~1 : 1280;
    if (v.first) first_page();
    else if (v.trying) try_page();
    else bind_page();
    if (v.first || v.trying) play();
    if (v.trying) return out;
    if (m->inside && (m->moved || m->lclick))
        for (i = 0; i < v.items; i++) {
            const Item* t = &v.item[i];
            if (m->x < t->x || m->x >= t->x + t->w || m->y < t->y - 1 || m->y >= t->y + t->h + 1) continue;
            if (busy) {
                go(t);
                if (m->lclick && t->what == I_REMOVE) pc_pad_bind_clear(v.pidx);
                if (m->lclick && t->what == I_CANCEL) pc_pad_bind_cancel(v.pidx);
                break;
            }
            go(t);
            if (m->lclick) {
                AudioCursorSelect();
                return select_item(t);
            }
            break;
        }
    if (busy) return out;
    if (v.row < 0 && (v.what == I_REMOVE || v.what == I_CANCEL)) go_to(I_BACK, 0, 0);
    for (i = 0; i < v.items && !at(&v.item[i]); i++) {}
    if (i == v.items) go_to(v.first ? I_PLAY : I_SLOT, v.first ? 0 : kind() ? 0 : 4, 0);   /* the other device has other rows */
    switch (key) {
    case BINDVIEW_UP: move(0, -1); break;
    case BINDVIEW_DOWN: move(0, 1); break;
    case BINDVIEW_LEFT: move(-1, 0); AudioCursorH(); break;
    case BINDVIEW_RIGHT: move(1, 0); AudioCursorH(); break;
    case BINDVIEW_LEAVE: return BINDVIEW_BACK;
    case BINDVIEW_SELECT:
        for (i = 0; i < v.items; i++)
            if (at(&v.item[i])) {
                Item t = v.item[i];
                return select_item(&t);
            }
        break;
    }
    return out;
}
