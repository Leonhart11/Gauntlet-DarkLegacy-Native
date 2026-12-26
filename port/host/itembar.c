/* The PC's own ways to pick special items (items_pc.h), each player's own choice for keyboard and controller (Controls page).
 * Both have the same twelve boxes. A box can be kept for one item (ItemSlot1-12 in game.ini, the Item Slots page) and shows it
 * faintly while the hero has none; the other items take the free boxes and stay there until they are used up. Both close after
 * a few seconds without a press, and the game goes on meanwhile.
 *
 * Bar: the boxes in a row that goes round, the chosen one in the middle and two on each side. Previous and Next Item turn it to the
 * next item, Use Item opens it, then turns the item on or off, Close Items closes it.
 *
 * Grid, for the D-pad: any direction opens the boxes in a diamond at the box on that side; the D-pad then moves from box to
 * box, A turns the chosen item on or off, B closes it. The hero does not attack with A and B while it is open. On the keyboard,
 * whose keys are the actions themselves, Previous and Next Item go through the boxes and Use Item and Close Items do what they say. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/clock.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "code/game/gamemain.h"
#include "code/game/gauntworld.h"
#include "code/game/btext.h"
#include "code/game/options.h"
#include "code/game/sounds.h"
#include "code/mb/mb_blit.h"
#include "code/mb/mb_model.h"
#include "code/mb/vsprintf.h"
#include "game/gamemode.h"
#include "game/mbobject.h"
#include "gamepad.h"
#include "heroview.h"
#include "items_pc.h"
#include "tryout.h"
#include "cols.h"
#include "net_game.h"
#include "party.h"
#include "host.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NPLAYERS 8
#define SLOTS 11
#define BOXES ITEM_BOXES
#define D_UP 0x40000000u
#define D_DOWN 0x80000000u
#define D_LEFT 0x10000000u
#define D_RIGHT 0x20000000u
#define D_ANY 0xF0000000u
#define B_A 0x02000200u    /* a face button's own bit and the action's (controls.c) */
#define B_B 0x08001800u
#define GRID_SECONDS 2.0f
#define BAR_SECONDS 2.5f
#define BAR_SIDE 2         /* boxes on each side of the middle one */
#define FONT 6

int pc_hero_pad(int num);              /* controls.c */
int pc_pad_bind_device(int port);      /* pad.c: 0 keyboard and mouse */
int pc_menulog(void);
s32 pc_cutscene(void);                 /* bosscam.c */
void pc_item_shown(int num, int slot, int on);   /* player.c: what the other PCs are told */
MBTextMsg* pc_draw_label(s32 cx, s32 y, s32 font, s32 color, f32 scale, const char* text, s32 keep);   /* btext.c */

typedef struct {
    int begun;                         /* it was open when this frame began: the press that closes it does nothing else */
    int open, pick;                    /* it is open; the chosen box, -1 none */
    f32 slide;                         /* the bar: how many boxes it still has to move */
    f32 lift;                          /* how far the windows of Party Cameras go up for it */
    f32 left, shown;                   /* seconds until it closes; 0-1 faded in */
    u32 eat, eaten;                    /* buttons kept from the hero, and those pressed this frame */
    struct { int slot, type; u32 flags; } box[BOXES];
    int keep[BOXES];                   /* pc_items_slots as it was */
    struct { int type; u32 flags; f32 most; } had[SLOTS];   /* the longest time an item had: its time line is full then */
} Items;
static Items s_it[NPLAYERS];
static int s_ready;

/* the four next to the middle first, then the corners, then the tips */
static const signed char s_at[BOXES][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}, {0, -2}, {2, 0}, {0, 2}, {-2, 0}};

static int has(const Player* p, int slot) { return slot >= 0 && slot < SLOTS && p->powerup[slot].timeleft != 0.0f; }
static int is_on(const Player* p, int slot) { return p->powerup_state[slot] == 2; }

/* ---- where ---- */
typedef struct { f32 cx, top, wide, k; } Spot;
static void spot(int num, Spot* s) {   /* the hero's panel on the 2D screen: its middle, upper edge, width and size */
    f32 k = gfx_panel_scale(), high = k;
    if (pc_cols_compact()) {
        int n = pc_cols_count();
        k *= pc_cols_panels() * 512.0f / (n * PC_PANEL_W);
        s->cx = 256 + k * (num * PC_PANEL_W + PC_PANEL_W / 2 - n * PC_PANEL_W / 2);
        s->wide = k * PC_PANEL_W;
        high = k;
        k *= PC_PANEL_W / 128.0f;
    } else {
        s->cx = 256 + k * (num * 128 + 64 - 256);
        s->wide = k * 128;
    }
    s->top = 384 - high * 78;
    if (s->top > 294) s->top = 294;    /* 2D wholly in the panels' band would be scaled with them (gfx_gl.c is_hud) */
    s->k = k;
}

/* ---- drawing ---- */
static int base_tex(void) { return (int)MBOX_FindTexture("KEY_ICON", 0); }   /* any that is always there: the picture is ours */
static void picture(int which, f32 x, f32 y, f32 w, f32 h, u32 rgb, f32 alpha) {
    MBBlit* b;
    s32 x0 = (s32)(x + 4096.5f) - 4096, y0 = (s32)(y + 0.5f), x1 = (s32)(x + w + 4096.5f) - 4096, y1 = (s32)(y + h + 0.5f);
    if (alpha <= 0.02f || x1 <= x0 || y1 <= y0) return;
    b = MBNewTempBlit(base_tex(), x0, y0, x1 - x0, y1 - y0);
    b->prompt_player = ICON_BASE + which;
    MBBlitSetColor(b, rgb);
    MBBlitSetAlpha(b, (u32)(255 - 255 * (alpha > 1 ? 1 : alpha)));
}
static void words(f32 cx, f32 y, f32 scale, u32 rgb, f32 room, const char* text) {
    f32 wide = FontStringWidth((char*)text, FONT, scale);
    if (wide > room) scale *= room / wide;
    pc_draw_label((s32)cx, (s32)y, FONT, rgb, scale, text, 1);
}

/* how much is left: a time, or a number of uses; empty: until it is taken off */
static void left_text(const Player* p, int slot, char* out) {
    f32 t = p->powerup[slot].timeleft;
    int s = (int)(t + 0.99f);
    out[0] = 0;
    if (t > 0) sprintf(out, "%d", s);   /* the font has no colon */
    else if (p->powerup[slot].attributeadd > 0) sprintf(out, "x%d", (int)p->powerup[slot].attributeadd);
}
static const char* name_of(const Player* p, int slot) {
    const char* n = item_name(p->powerup[slot].type, p->powerup[slot].specialflags);
    return n != NULL ? n : "Item";
}

/* one item in its box, with a line for the time that is left */
static void item(int num, int slot, f32 x, f32 y, f32 size, int chosen, f32 alpha) {
    const Player* p = &players[num];
    int on = is_on(p, slot), icon = item_icon(p->powerup[slot].type, p->powerup[slot].specialflags);
    f32 in = size * 0.09f, part;
    char c[2] = {name_of(p, slot)[0], 0};
    picture(on ? ICON_BOX_ON : ICON_BOX, x, y, size, size, 0xFFFFFF, alpha);
    if (icon) picture(icon, x + in, y + in, size - 2 * in, size - 2 * in, 0xFFFFFF, alpha);
    else words(x + size / 2, y + size * 0.2f, size * 0.022f, 0xFFFFFF, size, c);   /* no picture of it: its first letter */
    if (p->powerup[slot].timeleft > 0 && s_it[num].had[slot].most > 0) {
        part = p->powerup[slot].timeleft / s_it[num].had[slot].most;
        picture(ICON_WHITE, x + in, y + size - in * 1.6f, size - 2 * in, size * 0.08f, 0x101010, alpha * 0.8f);
        picture(ICON_WHITE, x + in, y + size - in * 1.6f, (size - 2 * in) * part, size * 0.08f, part < 0.2f ? 0xFF6040 : on ? 0x80D8FF : 0xE0C060, alpha);
    }
    if (chosen) picture(ICON_PICK, x - size * 0.06f, y - size * 0.06f, size * 1.12f, size * 1.12f, 0xFFFFFF, alpha);
}

/* a box without one: the item it is kept for shows faintly */
static void empty_box(int keep, f32 x, f32 y, f32 size, f32 alpha) {
    int icon = item_id_icon(keep);
    f32 in = size * 0.09f;
    picture(ICON_BOX, x, y, size, size, 0xFFFFFF, alpha * 0.6f);
    if (icon) picture(icon, x + in, y + in, size - 2 * in, size - 2 * in, 0x909090, alpha * 0.35f);
}

/* ---- what the hero has ---- */
static void look(int num) {
    Items* it = &s_it[num];
    const Player* p = &players[num];
    const int* keep = pc_items_slots(num);
    int b, i, round;
    if (memcmp(it->keep, keep, sizeof it->keep) != 0) {   /* changed on the Item Slots page: everything takes its place anew */
        memcpy(it->keep, keep, sizeof it->keep);
        for (b = 0; b < BOXES; b++) it->box[b].slot = -1;
        it->pick = -1;
    }
    for (i = 0; i < SLOTS; i++) {
        f32 t = p->powerup[i].timeleft;
        if (it->had[i].type != p->powerup[i].type || it->had[i].flags != p->powerup[i].specialflags || t == 0.0f) it->had[i].most = 0;
        it->had[i].type = p->powerup[i].type;
        it->had[i].flags = p->powerup[i].specialflags;
        if (t > it->had[i].most) it->had[i].most = t;
    }
    for (b = 0; b < BOXES; b++) {
        i = it->box[b].slot;
        if (i >= 0 && (!has(p, i) || it->box[b].type != p->powerup[i].type || it->box[b].flags != p->powerup[i].specialflags)) it->box[b].slot = -1;
    }
    for (round = 0; round < 2; round++)   /* twice: one that is sent out of a kept box looks for another */
        for (i = 0; i < SLOTS; i++) {
            int id, to = -1, best = 0;
            if (!has(p, i)) continue;
            item_icon(it->had[i].type, it->had[i].flags);   /* its picture is made before it is needed */
            id = item_id(it->had[i].type, it->had[i].flags);
            for (b = 0; b < BOXES && it->box[b].slot != i; b++) {
                int in = it->box[b].slot, mine = id != 0 && keep[b] == id, good;
                if (in >= 0 && (!mine || item_id(it->box[b].type, it->box[b].flags) == id)) continue;
                good = mine ? 3 : keep[b] == 0 ? 2 : 1;   /* its own, a free one, one kept for something the hero has not got */
                if (good > best) {
                    best = good;
                    to = b;
                }
            }
            if (b < BOXES || to < 0) continue;
            it->box[to].slot = i;
            it->box[to].type = p->powerup[i].type;
            it->box[to].flags = p->powerup[i].specialflags;
        }
}

static void use(int num, int slot) {
    Player* p = &players[num];
    AudioCursorSelect();
    p->powerup_state[slot] = is_on(p, slot) ? 3 : 2;
    if (pc_menulog()) host_log("items: hero %d turns %s %s\n", num + 1, name_of(p, slot), is_on(p, slot) ? "on" : "off");
}

static int next_box(const Items* it, int from, int by) {   /* the next one with an item; -1: none */
    int i, n = from < 0 ? (by > 0 ? -1 : BOXES) : from;
    for (i = 0; i < BOXES; i++) {
        n = (n + by + BOXES) % BOXES;
        if (it->box[n].slot >= 0) return n;
    }
    return -1;
}
static void close_items(int num) {
    s_it[num].open = 0;
    pc_item_shown(num, -1, 0);
}
static void fade(Items* it) {
    it->shown += it->open ? SPF * 10 : -SPF * 8;
    it->shown = it->shown > 1 ? 1 : it->shown < 0 ? 0 : it->shown;
}

/* ---- the bar ---- */
static void bar(int num) {
    Items* it = &s_it[num];
    const Player* p = &players[num];
    u32 e = PlayerControl[num].edges & D_ANY;
    int was = it->open, b, slot, by, to;
    f32 size, x, y, d, far;
    char left[16], text[64];
    Spot s;
    if (it->pick < 0 || it->box[it->pick].slot < 0) it->pick = next_box(it, it->pick, 1);
    if (it->pick < 0) {   /* nothing carried */
        if (it->open) close_items(num);
        it->shown = it->slide = 0;
        return;
    }
    if (e & (D_LEFT | D_RIGHT)) {
        by = (e & D_RIGHT) ? 1 : -1;
        to = next_box(it, it->pick, by);
        it->slide += by * (((to - it->pick) * by + BOXES) % BOXES);
        if (it->slide > 3 || it->slide < -3) it->slide = it->slide > 0 ? 3 : -3;
        it->pick = to;
        it->open = 1;
        AudioCursorH();
        if (pc_menulog()) host_log("items: hero %d bar box %d %s\n", num + 1, to, name_of(p, it->box[to].slot));
    } else if (e & D_UP) {
        if (was) use(num, it->box[it->pick].slot);
        else AudioCursorV();
        it->open = 1;
    } else if ((e & D_DOWN) && was) it->left = 0, e = 0;
    if (it->open && e) it->left = BAR_SECONDS;
    if (it->open) it->left -= SPF;
    if (it->open && it->left <= 0) {
        AudioCursorV();
        close_items(num);
        if (pc_menulog()) host_log("items: hero %d bar closes\n", num + 1);
    }
    fade(it);
    slot = it->box[it->pick].slot;
    if (it->open) pc_item_shown(num, slot, 1);
    it->slide -= it->slide * (SPF * 14 < 1 ? SPF * 14 : 1);
    if (it->shown <= 0 || (it->slide < 0.02f && it->slide > -0.02f)) it->slide = 0;
    if (it->shown <= 0) return;

    spot(num, &s);
    size = 23.5f * s.k;
    x = s.cx - size / 2;
    y = s.top - 3 - size;
    for (b = 0; b < BOXES; b++) {   /* the row goes round: a box leaves at one end and comes in at the other */
        d = b - it->pick + it->slide;
        while (d >= BOXES / 2) d -= BOXES;
        while (d < -BOXES / 2) d += BOXES;
        far = d < 0 ? -d : d;
        if (far >= BAR_SIDE + 1) continue;
        far = far <= BAR_SIDE ? 1 - 0.22f * far : (1 - 0.22f * BAR_SIDE) * (BAR_SIDE + 1 - far);
        if (it->box[b].slot >= 0) item(num, it->box[b].slot, x + d * size * 1.05f, y, size, 0, it->shown * far);
        else empty_box(it->keep[b], x + d * size * 1.05f, y, size, it->shown * far);
    }
    picture(ICON_PICK, x - size * 0.06f, y - size * 0.06f, size * 1.12f, size * 1.12f, 0xFFFFFF, it->shown);
    if (it->open) {
        left_text(p, slot, left);
        sprintf(text, "%s%s%s%s", name_of(p, slot), left[0] ? "  " : "", left, p->powerup[slot].timeleft > 0 ? " s" : "");
        words(s.cx, y - 15 * s.k, 0.5f * s.k, is_on(p, slot) ? 0x90DCFF : 0xFFFFFF, s.wide, text);
    }
}

/* ---- the grid ---- */
/* the filled box the D-pad goes to from (x, y): straight on if there is one, else the nearest on that side; -1 none */
static int box_to(const Items* it, int x, int y, int dx, int dy) {
    int b, best = -1, least = 1000;
    for (b = 0; b < BOXES; b++) {
        int ax = s_at[b][0] - x, ay = s_at[b][1] - y, on = ax * dx + ay * dy, off = ax * dy - ay * dx;
        if (it->box[b].slot < 0 || on <= 0) continue;
        on = on * 2 + (off < 0 ? -off : off) * 5;
        if (on < least) {
            least = on;
            best = b;
        }
    }
    return best;
}

static void grid(int num) {
    Items* it = &s_it[num];
    const Player* p = &players[num];
    u32 e = PlayerControl[num].edges & D_ANY, took = it->eaten;
    int keys = pc_pad_bind_device(pc_hero_pad(num)) == 0, was = it->open, b, to;
    f32 size, pitch, cy, x, y;
    char left[16];
    Spot s;
    it->eaten = 0;
    if (it->pick >= 0 && it->box[it->pick].slot < 0) it->pick = -1;
    if (next_box(it, -1, 1) < 0) {   /* nothing carried */
        if (it->open) close_items(num);
        it->shown = 0;
        return;
    }
    if (keys) {
        if (e & (D_LEFT | D_RIGHT)) {
            it->pick = next_box(it, it->pick, (e & D_RIGHT) ? 1 : -1);
            it->open = 1;
        } else if (e & D_UP) {
            if (!was) {
                it->open = 1;
                if (it->pick < 0) it->pick = next_box(it, -1, 1);
            } else took |= B_A;
        } else if (e & D_DOWN) took |= B_B;
    } else if (e && (was || !(e & D_DOWN) || !pc_exit_offered(num))) {
        int dx = (e & D_RIGHT) ? 1 : (e & D_LEFT) ? -1 : 0, dy = dx ? 0 : (e & D_DOWN) ? 1 : -1;
        if (!was) it->pick = -1;
        to = it->pick < 0 ? box_to(it, 0, 0, dx, dy) : box_to(it, s_at[it->pick][0], s_at[it->pick][1], dx, dy);
        if (to < 0 && it->pick < 0) to = next_box(it, -1, 1);   /* opened towards an empty side */
        if (to >= 0) it->pick = to;
        it->open = 1;
    }
    if (it->open && (e || took)) it->left = GRID_SECONDS;
    if (it->open && !was) AudioCursorV();
    else if (e && it->open && !(keys && (e & (D_UP | D_DOWN)))) AudioCursorH();
    if (e && it->open && pc_menulog()) host_log("items: hero %d grid box %d %s\n", num + 1, it->pick, it->pick < 0 ? "-" : name_of(p, it->box[it->pick].slot));
    if (was && (took & B_A) && it->pick >= 0) use(num, it->box[it->pick].slot);
    if (it->open) it->left -= SPF;
    if (it->open && ((was && (took & B_B)) || it->left <= 0)) {
        AudioCursorV();
        close_items(num);
        if (pc_menulog()) host_log("items: hero %d grid closes\n", num + 1);
    }
    fade(it);
    if (it->open) pc_item_shown(num, it->pick < 0 ? -1 : it->box[it->pick].slot, 1);
    if (it->shown <= 0) return;

    spot(num, &s);
    size = 23.0f * s.k;
    pitch = size * 1.04f;
    cy = s.top - 3 - 2.5f * pitch;
    for (b = 0; b < BOXES; b++) {
        x = s.cx + s_at[b][0] * pitch - size / 2;
        y = cy + s_at[b][1] * pitch - size / 2;
        if (it->box[b].slot < 0) empty_box(it->keep[b], x, y, size, it->shown);
        else if (b != it->pick) item(num, it->box[b].slot, x, y, size, 0, it->shown);
    }
    picture(ICON_DISC, s.cx - size / 2, cy - size / 2, size, size, 0xFFFFFF, it->shown);
    if (it->pick >= 0) {   /* last: its frame lies over its neighbours */
        int slot = it->box[it->pick].slot;
        item(num, slot, s.cx + s_at[it->pick][0] * pitch - size / 2, cy + s_at[it->pick][1] * pitch - size / 2, size, 1, it->shown);
        if (it->open) {
            u32 rgb = is_on(p, slot) ? 0x90DCFF : 0xFFFFFF;
            left_text(p, slot, left);
            if (left[0]) words(s.cx, cy - 6 * s.k, 0.42f * s.k, rgb, size * 0.8f, left);
            words(s.cx, cy - 2.5f * pitch - 15 * s.k, 0.5f * s.k, rgb, s.wide, name_of(p, slot));
        }
    }
}

/* ---- the Item Slots page (options.c) ---- */
static void preview_box(const int* slots, int b, f32 x, f32 y, f32 size, f32 alpha, int numbers) {
    f32 in = size * 0.09f;
    char n[4];
    int icon = item_id_icon(slots[b]);   /* only made while playing: on the title the boxes have their numbers */
    picture(slots[b] ? ICON_BOX_ON : ICON_BOX, x, y, size, size, 0xFFFFFF, alpha);
    if (icon) picture(icon, x + in, y + in, size - 2 * in, size - 2 * in, 0xFFFFFF, alpha);
    else if (numbers) {
        sprintf(n, "%d", b + 1);
        words(x + size / 2, y + size * 0.22f, size * 0.02f, slots[b] ? 0x90DCFF : 0xB0A890, size, n);
    }
}
void pc_items_preview(const int* slots, int chosen, float cx, float cy, float size, float alpha) {
    f32 pitch = size * 1.04f;
    int b;
    for (b = 0; b < BOXES; b++)
        preview_box(slots, b, cx + s_at[b][0] * pitch - size / 2, cy + s_at[b][1] * pitch - size / 2, size, alpha, alpha >= 0.9f);
    picture(ICON_DISC, cx - size / 2, cy - size / 2, size, size, 0xFFFFFF, alpha);
    if (chosen >= 0 && chosen < BOXES)
        picture(ICON_PICK, cx + s_at[chosen][0] * pitch - size * 0.56f, cy + s_at[chosen][1] * pitch - size * 0.56f, size * 1.12f, size * 1.12f, 0xFFFFFF, alpha);
}
int pc_items_preview_at(float x, float y, float cx, float cy, float size) {
    f32 pitch = size * 1.04f;
    int b;
    for (b = 0; b < BOXES; b++)
        if (fabsf(x - cx - s_at[b][0] * pitch) < size / 2 && fabsf(y - cy - s_at[b][1] * pitch) < size / 2) return b;
    return -1;
}

/* ---- called by the game ---- */
static void ready(void) {
    int i, b;
    if (s_ready) return;
    s_ready = 1;
    for (i = 0; i < NPLAYERS; i++) {
        s_it[i].pick = -1;
        for (b = 0; b < BOXES; b++) s_it[i].box[b].slot = -1;
    }
}

static int may(int num) {
    return game_mode == MG_PLAY && optmenu_active == 0 && (paused | help) == 0 && players[num].state == 1 && !pc_cutscene() && end_of_stage == 0;
}

/* before the hero gets the buttons: an open grid keeps A and B, and keeps them until they are let go */
void pc_items_input(int num) {
    PLAYERCONTROL* c = &PlayerControl[num];
    Items* it = &s_it[num];
    if (it->open && pc_items_style(num) == 2 && may(num) && pc_pad_bind_device(pc_hero_pad(num)) != 0) {
        it->eaten |= c->edges & (B_A | B_B);
        it->eat = B_A | B_B;
    } else {
        it->eat &= c->levels;
        if (it->eat & B_A) it->eat |= B_A;
        if (it->eat & B_B) it->eat |= B_B;
    }
    c->levels &= ~it->eat;
    c->edges &= ~it->eat;
    c->repedges &= ~it->eat;
}

/* screen lines (of 480, at UI Scale 100) that bars and grids take above the panels: Party Cameras' windows stand on them */
float pc_items_lift(void) {
    f32 most = 0;
    int i;
    for (i = 0; i < NPLAYERS; i++)
        if (players[i].state == 1 && s_it[i].lift > most) most = s_it[i].lift;
    return most;
}
static void lift(Items* it, f32 to) {
    f32 by = SPF * 700;
    if (it->lift < to) it->lift = it->lift + by > to ? to : it->lift + by;
    else it->lift = it->lift - by < to ? to : it->lift - by;
}

void pc_items_frame(int num, int style) {
    static int was[NPLAYERS];
    int kind;
    Items* it = &s_it[num];
    ready();
    it->begun = it->open;
    if (was[num] != style) {   /* changed in the options, or the hero took another device */
        was[num] = style;
        it->left = it->shown = it->slide = 0;
        close_items(num);
    }
    if (style == 0) {
        it->lift = 0;
        return;
    }
    look(num);
    if (!may(num)) {
        if (it->open || it->left > 0) close_items(num);
        it->left = it->shown = 0;
        it->eaten = 0;
        return;
    }
    kind = pc_cols_now();
    pc_cols_end(0);   /* spot() places it: not moved into the hero's column once more */
    if (style == 1) bar(num);
    else grid(num);
    pc_cols_end(kind);
    lift(it, !it->open ? 0 : style == 1 ? 52 : 172);
}

int pc_items_grid_open(int num) { return s_it[num].open || s_it[num].begun; }   /* player.c pc_items_open */
/* the bar: slot mid with the two before it and the two after it, as it stands above the panel; 1 comes after 12 */
void pc_items_preview_bar(const int* slots, int mid, int chosen, float cx, float cy, float size, float alpha) {
    f32 pitch = size * 1.12f;
    int i;
    for (i = -2; i <= 2; i++)
        preview_box(slots, (mid + i + BOXES) % BOXES, cx + i * pitch - size / 2, cy - size / 2, size,
                    alpha * (i == 0 ? 1.0f : i == 1 || i == -1 ? 0.85f : 0.6f), alpha >= 0.9f);
    if (chosen) picture(ICON_PICK, cx - size * 0.56f, cy - size * 0.56f, size * 1.12f, size * 1.12f, 0xFFFFFF, alpha);
}
int pc_items_preview_bar_at(int mid, float x, float y, float cx, float cy, float size) {
    int i;
    for (i = -2; i <= 2; i++)
        if (fabsf(x - cx - i * size * 1.12f) < size / 2 && fabsf(y - cy) < size / 2) return (mid + i + BOXES) % BOXES;
    return -1;
}

/* ---- Try It Out (bindview.c, tryout.c) ----
 * The same bar or grid beside the hero, with something in every box, so all of it can be tried without having found an item. It is
 * always on the screen, and bright while it is open. */
unsigned pc_pad_try_buttons(int port, float axes[4]);   /* pad.c */
static struct {
    int num, frame, seen;      /* whose; the frame it was asked for last; it was open once */
    int style, open, pick;
    int id[BOXES], on[BOXES];
    unsigned was, eat;         /* the item actions held the frame before; controller buttons kept until they are let go */
    f32 slide, shown;
    double last, press;
} t;

int pc_items_trying(void) { return t.seen && host_frame_number() - t.frame <= 1; }
int pc_items_try_on(int id) {
    int b;
    if (!pc_items_trying()) return 0;
    for (b = 0; b < BOXES; b++)
        if (t.on[b] && t.id[b] == id) return 1;
    return 0;
}
/* the player's own items, and any others in the boxes between them, none twice */
static void try_begin(int num) {
    const int* keep = pc_items_slots(num);
    const unsigned char* P32 ids;
    int n = item_ids(&ids), b, i, k, from;
    static unsigned seed;
    if (seed == 0) seed = (unsigned)(host_seconds() * 1000003.0) | 1;
    memset(&t, 0, sizeof t);
    t.num = num;
    t.seen = 1;
    t.last = host_seconds();
    t.shown = 0.6f;
    for (b = 0; b < BOXES; b++) t.id[b] = item_id_name(keep[b]) != NULL ? keep[b] : 0;
    for (b = 0; b < BOXES; b++) {
        if (t.id[b]) continue;
        seed = seed * 1103515245u + 12345u + (unsigned)(host_seconds() * 1000003.0);
        from = (int)((seed >> 16) % (unsigned)n);
        for (k = 0; k < n && !t.id[b]; k++) {
            int id = ids[(from + k) % n];
            for (i = 0; i < BOXES && t.id[i] != id; i++) {}
            if (i == BOXES) t.id[b] = id;
        }
    }
}
unsigned pc_items_try_keep(int num) {
    float axes[4];
    if (!pc_items_trying() || num != t.num) return 0;
    if (t.open && t.style == 2) t.eat = GP_A | GP_B;
    else if (t.eat) t.eat &= pc_pad_try_buttons(num, axes);
    return t.eat;
}
static int try_box_to(int x, int y, int dx, int dy) {   /* as box_to */
    int b, best = -1, least = 1000;
    for (b = 0; b < BOXES; b++) {
        int ax = s_at[b][0] - x, ay = s_at[b][1] - y, on = ax * dx + ay * dy, off = ax * dy - ay * dx;
        if (on <= 0) continue;
        on = on * 2 + (off < 0 ? -off : off) * 5;
        if (on < least) least = on, best = b;
    }
    return best;
}
void pc_items_try(int num, int pad, unsigned* held) {
    static unsigned raw_was;
    const unsigned all = HERO_ITEM | HERO_ITEM_CLOSE | HERO_ITEM_PREV | HERO_ITEM_NEXT;
    unsigned e, raw = 0;
    int was, use = 0, close = 0, turned = 0, to;
    double now = host_seconds();
    f32 dt;
    if (!t.seen || num != t.num || host_frame_number() - t.frame > 2) {
        try_begin(num);
        t.was = *held & all;   /* what is still held from the menu */
        raw_was = ~0u;
    }
    t.frame = host_frame_number();
    dt = (f32)(now - t.last);
    t.last = now;
    if (dt > 0.1f) dt = 0.1f;
    if (pc_items_style_on(num, pad) != t.style) t.style = pc_items_style_on(num, pad), t.open = 0;
    e = *held & all & ~t.was;
    t.was = *held & all;
    was = t.open;
    if (t.style == 2 && pad) {   /* the D-pad's four actions are directions, A and B do the rest */
        float axes[4];
        unsigned b = pc_pad_try_buttons(num, axes);
        raw = b & ~raw_was;
        raw_was = b;
        if (was) {
            use = (raw & GP_A) != 0;
            close = (raw & GP_B) != 0;
        }
        if (e) {
            int dx = (e & HERO_ITEM_NEXT) ? 1 : (e & HERO_ITEM_PREV) ? -1 : 0, dy = dx ? 0 : (e & HERO_ITEM_CLOSE) ? 1 : -1;
            to = was ? try_box_to(s_at[t.pick][0], s_at[t.pick][1], dx, dy) : try_box_to(0, 0, dx, dy);
            if (to >= 0) t.pick = to;
            t.open = turned = 1;
        }
    } else {
        raw_was = ~0u;
        if (e & (HERO_ITEM_PREV | HERO_ITEM_NEXT)) {
            to = (e & HERO_ITEM_NEXT) ? 1 : -1;
            t.pick = (t.pick + to + BOXES) % BOXES;
            t.slide += to;
            t.slide = t.slide > 3 ? 3 : t.slide < -3 ? -3 : t.slide;
            t.open = turned = 1;
        } else if (e & HERO_ITEM) {
            if (was) use = 1;
            else t.open = turned = 1;
        } else if (e & HERO_ITEM_CLOSE) close = was;
    }
    if (use) {
        t.on[t.pick] = !t.on[t.pick];
        host_log("try: %s %s\n", item_id_name(t.id[t.pick]), t.on[t.pick] ? "on" : "off");
    }
    if (e || use) t.press = now;
    if (close || (t.open && now - t.press > (t.style == 2 ? GRID_SECONDS : BAR_SECONDS) + 1)) t.open = 0, close = 1;
    if (!pc_tryout()) {
        if (use) AudioCursorSelect();
        else if (turned) AudioCursorH();
        else if (close) AudioCursorV();
    }
    t.shown += t.open ? dt * 6 : -dt * 3;
    t.shown = t.shown > 1 ? 1 : t.shown < 0.6f ? 0.6f : t.shown;
    t.slide -= t.slide * (dt * 14 < 1 ? dt * 14 : 1);
    if (t.slide < 0.02f && t.slide > -0.02f) t.slide = 0;
    *held &= ~all;
}
static void try_box(int b, f32 x, f32 y, f32 size, f32 alpha) {
    int icon = item_id_icon(t.id[b]);
    f32 in = size * 0.09f;
    char c[2] = {item_id_name(t.id[b])[0], 0};
    picture(t.on[b] ? ICON_BOX_ON : ICON_BOX, x, y, size, size, 0xFFFFFF, alpha);
    if (icon) picture(icon, x + in, y + in, size - 2 * in, size - 2 * in, 0xFFFFFF, alpha);
    else words(x + size / 2, y + size * 0.2f, size * 0.022f, 0xFFFFFF, size, c);
}
void pc_items_try_draw(float right, float top, float k) {
    f32 size, pitch, wide = 128 * k, cx = right - wide / 2, cy, y, d, far, low;
    char text[64];
    int b;
    if (!pc_items_trying()) return;
    y = top + 14 * k;
    words(cx, top, 0.44f * k, 0xD0B070, wide, "Special Items");
    if (t.style == 2) {
        size = 23 * k;
        pitch = size * 1.04f;
        cy = y + 2.5f * pitch;
        for (b = 0; b < BOXES; b++)
            if (b != t.pick || !t.open) try_box(b, cx + s_at[b][0] * pitch - size / 2, cy + s_at[b][1] * pitch - size / 2, size, t.shown);
        picture(ICON_DISC, cx - size / 2, cy - size / 2, size, size, 0xFFFFFF, t.shown);
        if (t.open) {
            f32 px = cx + s_at[t.pick][0] * pitch - size / 2, py = cy + s_at[t.pick][1] * pitch - size / 2;
            try_box(t.pick, px, py, size, t.shown);
            picture(ICON_PICK, px - size * 0.06f, py - size * 0.06f, size * 1.12f, size * 1.12f, 0xFFFFFF, t.shown);
        }
        low = cy + 2.5f * pitch + 3 * k;
    } else {
        size = 25 * k;
        for (b = 0; b < BOXES; b++) {   /* as bar() */
            d = b - t.pick + t.slide;
            while (d >= BOXES / 2) d -= BOXES;
            while (d < -BOXES / 2) d += BOXES;
            far = d < 0 ? -d : d;
            if (far >= BAR_SIDE + 1) continue;
            far = far <= BAR_SIDE ? 1 - 0.22f * far : (1 - 0.22f * BAR_SIDE) * (BAR_SIDE + 1 - far);
            try_box(b, cx - size / 2 + d * size * 1.05f, y, size, t.shown * far);
        }
        picture(ICON_PICK, cx - size * 0.56f, y - size * 0.06f, size * 1.12f, size * 1.12f, 0xFFFFFF, t.shown);
        low = y + size + 4 * k;
    }
    sprintf(text, "%s%s", item_id_name(t.id[t.pick]), t.on[t.pick] ? "  On" : "");
    if (t.open || t.style != 2) words(cx, low, 0.46f * k, t.on[t.pick] ? 0x90DCFF : 0xFFFFFF, wide, text);
}
