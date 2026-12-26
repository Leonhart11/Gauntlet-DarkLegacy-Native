/* Pictures of the special items for the item bar and grid (itembar.c). They are the game's own 3D items: each is drawn once by
 * itself, on black and on white (what differs is how see-through it is), cut out and kept for as long as the game runs. */
#include "common.h"
#include "code/game/gamedefs.h"
#include "code/game/atree.h"
#include "code/game/items.h"
#include "code/game/gamemain.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_objects.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_window.h"
#include "code/mb/pb_objects.h"
#include "code/mb/pb_window.h"
#include "game/gamemode.h"
#include "game/pbwindow.h"
#include "items_pc.h"
#include "host.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern f32 unitmat[];

typedef struct { int type; u32 flags; char *model; const char* name; } ItemPic;
/* game.ini's ItemSlot numbers count these lines from 1 (the launcher's ui.c has them too): add new ones at the end only */
static const ItemPic s_pics[] = {
    {5, 0x00000001, "FIREICON", "Fire Amulet"},       {5, 0x00000002, "ELECICON", "Electric Amulet"},
    {5, 0x00000003, "LIGHTICON", "Light Amulet"},     {5, 0x00000004, "ACIDICON", "Acid Amulet"},
    {5, 0x00080000, "MULTIICON", "Three Way Shot"},   {5, 0x00100000, "XBOWICON", "Super Shot"},
    {5, 0x00200000, "REFLECTICON", "Reflective Shot"},{5, 0x00400000, "MULTI5ICON", "Five Way Shot"},
    {5, 0x10000000, "HAMMER_ICON", "Thunder Hammer"}, {5, 0x20000000, "RAPIDFIRE", "Rapid Fire"},
    {6, 0x00002008, "GASMASK", "Gas Mask"},           {6, 0x00010000, "INVULICON", "Invulnerable"},
    {6, 0x00020000, "RF_SHLD_ICON", "Reflective Shield"}, {6, 0x00080000, "HALOICON", "Halo"},
    {6, 0x00110000, "INVULGICON", "Gold Invulnerable"}, {6, 0x00200000, "FW_SHLD_ICON", "Fire Shield"},
    {6, 0x00400000, "L_SHLD_ICON", "Electric Shield"},{7, 0x00000000, "BOOSTICON", "Speed"},
    {9, 0x00000001, "LEVITICON", "Levitation"},       {9, 0x00000002, "XRAYICON", "X Ray"},
    {9, 0x00000004, "INVISICON", "Invisible"},        {9, 0x00000008, "TIMEICON", "Stop Time"},
    {9, 0x00000010, "BREATHEF_ICON", "Fire Breath"},  {9, 0x00000020, "BREATHEA_ICON", "Acid Breath"},
    {9, 0x00000040, "BREATHEE_ICON", "Electric Breath"}, {9, 0x00000080, "PHOENIX_ICON", "Phoenix"},
    {9, 0x00000100, "GROWPOT", "Growth"},             {9, 0x00000200, "SHRINKPOT", "Shrink Enemies"},
    {9, 0x00000400, "POJOEGG", "Pojo"},               {9, 0x00001000, "BHORN_IC", "Boss Horns"},
    {9, 0x00002000, "BMASK_IC", "Boss Mask"},         {9, 0x00004000, "BGNTR_IC", "Right Gauntlet"},
    {9, 0x00008000, "BGNTL_IC", "Left Gauntlet"},     {9, 0x00010000, "BOOSTICON", "Speed"},
    {9, 0x00080000, "TURBOPUP", "Turbo"},             {9, 0x00100000, "MIKEYPUP", "Mikey"},
    {9, 0x00200000, "HANDOFDEATHPUP", "Hand Of Death"}, {9, 0x00400000, "HEALTHVAMPPUP", "Health Vampire"},
};
#define NPICS (int)(sizeof s_pics / sizeof s_pics[0])
enum { P_NONE, P_ASKED, P_READY, P_FAILED };
static unsigned char s_state[NPICS], s_tries[NPICS], s_far[NPICS];
static int s_early;   /* one could not be made on the title (Try It Out): it is tried again in a level */

/* the line of the list with these flags, else one whose flags they contain */
static int find(int type, u32 flags) {
    int i;
    for (i = 0; i < NPICS; i++)
        if (s_pics[i].type == type && s_pics[i].flags == flags) return i;
    for (i = 0; i < NPICS; i++)
        if (s_pics[i].type == type && s_pics[i].flags != 0 && (s_pics[i].flags & flags) == s_pics[i].flags) return i;
    return type == 7 ? find(9, 0x10000) : -1;
}

const char* item_name(int type, u32 flags) {
    int i = find(type, flags);
    return i < 0 ? NULL : s_pics[i].name;
}

/* the items by number: of two with the same name the first */
int item_id(int type, u32 flags) {
    int i = find(type, flags), k;
    for (k = 0; k < i; k++)
        if (strcmp(s_pics[k].name, s_pics[i].name) == 0) return k + 1;
    return i + 1;
}
const char* item_id_name(int id) { return id >= 1 && id <= NPICS ? s_pics[id - 1].name : NULL; }
int item_id_icon(int id) { return id >= 1 && id <= NPICS ? item_icon(s_pics[id - 1].type, s_pics[id - 1].flags) : 0; }
/* the numbers in the order of the names; how many */
int item_ids(const unsigned char* P32* ids) {
    static unsigned char list[NPICS];
    static int n;
    int i, k;
    if (n == 0)
        for (i = 1; i <= NPICS; i++) {
            if (item_id(s_pics[i - 1].type, s_pics[i - 1].flags) != i) continue;
            for (k = n++; k > 0 && strcmp(s_pics[list[k - 1] - 1].name, s_pics[i - 1].name) > 0; k--) list[k] = list[k - 1];
            list[k] = (unsigned char)i;
        }
    *ids = list;
    return n;
}

/* ---- the boxes ---- */
static f32 rounded(f32 x, f32 y, f32 half, f32 r) {   /* how far outside a rounded square */
    f32 dx = fabsf(x) - half + r, dy = fabsf(y) - half + r, ax = dx > 0 ? dx : 0, ay = dy > 0 ? dy : 0;
    return __builtin_sqrtf(ax * ax + ay * ay) + (dx > dy ? (dx < 0 ? dx : 0) : (dy < 0 ? dy : 0)) - r;
}
static f32 part(f32 v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void over(f32* c, f32 r, f32 g, f32 b, f32 a) {
    f32 out = a + c[3] * (1 - a);
    if (out <= 0) return;
    c[0] = (r * a + c[0] * c[3] * (1 - a)) / out;
    c[1] = (g * a + c[1] * c[3] * (1 - a)) / out;
    c[2] = (b * a + c[2] * c[3] * (1 - a)) / out;
    c[3] = out;
}
static void make_box(int which) {
    static unsigned char px[ICON_SIZE * ICON_SIZE * 4];
    int i, x, y;
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 c[4] = {0, 0, 0, 0}, dx = x + 0.5f - ICON_SIZE / 2, dy = y + 0.5f - ICON_SIZE / 2;
            f32 d = which == ICON_DISC ? __builtin_sqrtf(dx * dx + dy * dy) - 56 : rounded(dx, dy, 56, 14), up = part(0.5f - dy / ICON_SIZE);
            switch (which) {
            case ICON_WHITE:
                over(c, 1, 1, 1, 1);
                break;
            case ICON_PICK:   /* the frame round the chosen one, and its glow */
                over(c, 1, 0.80f, 0.28f, 0.75f * part(1 - fabsf(d) / 8));
                over(c, 1, 0.86f + 0.1f * up, 0.45f + 0.3f * up, part(5.5f - fabsf(d + 5)));
                break;
            case ICON_BOX_ON:   /* in use: lit from inside */
                over(c, 0.06f, 0.20f + 0.10f * up, 0.34f + 0.16f * up, 0.88f * part(0.5f - d));
                over(c, 0.35f, 0.78f, 1, 0.55f * part(1 + d / 22) * part(0.5f - d));
                over(c, 0.55f, 0.88f, 1, part(3.5f - fabsf(d + 4)));
                break;
            default:   /* a dark box or disc with a steel edge */
                over(c, 0.05f + 0.05f * up, 0.05f + 0.045f * up, 0.05f + 0.04f * up, 0.78f * part(0.5f - d));
                over(c, 0.38f + 0.22f * up, 0.37f + 0.20f * up, 0.33f + 0.18f * up, part(3 - fabsf(d + 4)));
                break;
            }
            for (i = 0; i < 4; i++) px[(y * ICON_SIZE + x) * 4 + i] = (unsigned char)(part(c[i]) * 255 + 0.5f);
        }
    gfx_icon_picture(which, px);
}

/* Electric Breath: its model on the ground is a flicker with nothing to see most of the time, so a drawn flash of lightning */
static void make_bolt(void) {
    static const f32 at[7][2] = {{76, 6}, {32, 72}, {60, 72}, {44, 122}, {98, 50}, {68, 50}, {88, 6}};
    static unsigned char px[ICON_SIZE * ICON_SIZE * 4];
    int x, y, i, j, n;
    for (n = 0; n < NPICS && strcmp(s_pics[n].model, "BREATHEE_ICON") != 0; n++) {}
    if (n == NPICS) return;
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 d = 1e9f, X = x + 0.5f, Y = y + 0.5f, c[4] = {0, 0, 0, 0};
            int in = 0;
            for (i = 0, j = 6; i < 7; j = i++) {   /* the distance to the outline, negative inside */
                f32 ex = at[j][0] - at[i][0], ey = at[j][1] - at[i][1], wx = X - at[i][0], wy = Y - at[i][1];
                f32 t = part((wx * ex + wy * ey) / (ex * ex + ey * ey)), dx = wx - ex * t, dy = wy - ey * t;
                if (dx * dx + dy * dy < d) d = dx * dx + dy * dy;
                if ((at[i][1] > Y) != (at[j][1] > Y) && X < ex * wy / ey + at[i][0]) in = !in;
            }
            d = __builtin_sqrtf(d) * (in ? -1 : 1);
            over(c, 0.20f, 0.35f, 1, 0.6f * part(1 - d / 12) * part(1 - d / 12));
            over(c, 0.30f, 0.55f, 1, part(0.5f - d));
            over(c, 0.90f, 0.96f, 1, part(-d / 5));
            for (i = 0; i < 4; i++) px[(y * ICON_SIZE + x) * 4 + i] = (unsigned char)(part(c[i]) * 255 + 0.5f);
        }
    gfx_icon_picture(ICON_FIRST + n, px);
    s_state[n] = P_READY;
}

int item_icon(int type, u32 flags) {
    int i = find(type, flags);
    if (i < 0) return 0;
    if (s_state[i] == P_NONE) s_state[i] = P_ASKED;
    return s_state[i] == P_READY ? ICON_FIRST + i : 0;
}

/* ---- the items ---- */
/* the picture from the two drawings; 0: nothing there, -1: it reaches past the edge */
static int cut_out(int i, const unsigned char* black, const unsigned char* white) {
    static unsigned char out[ICON_SIZE * ICON_SIZE * 4];
    int x, y, k, x0 = ICON_PX, x1 = -1, y0 = ICON_PX, y1 = -1, lit = 0, bright[256] = {0}, n = 0, sum;
    f32 size, left, low, gain;
    unsigned char* al = (unsigned char*)malloc(ICON_PX * ICON_PX);
    if (al == NULL) return 0;
    for (y = 0; y < ICON_PX; y++)
        for (x = 0; x < ICON_PX; x++) {
            const unsigned char *b = black + (y * ICON_PX + x) * 4, *w = white + (y * ICON_PX + x) * 4;
            int seen = 255 - (w[0] - b[0] + w[1] - b[1] + w[2] - b[2]) / 3, top = b[0] > b[1] ? b[0] : b[1];
            if (b[2] > top) top = b[2];
            if (seen < top) seen = top;   /* a glow only adds light */
            seen = seen < 0 ? 0 : seen > 255 ? 255 : seen;
            if (top < 12 && seen < 200) seen = 0;   /* a soft shadow */
            if (seen > 40 && top > 30) lit++;
            al[y * ICON_PX + x] = (unsigned char)seen;
            if (seen < 40) continue;
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
            if (seen > 200) bright[top]++, n++;
        }
    if (x1 < x0 || lit < (s_tries[i] < 60 ? 300 : 50)) {   /* the lightning flickers: it is not there in every frame */
        free(al);
        return 0;
    }
    if (x0 <= 1 || y0 <= ICON_PX / 6 || x1 >= ICON_PX - 2 || y1 >= ICON_PX * 5 / 6) {   /* the game's view is not as high as the picture */
        free(al);
        return -1;
    }
    for (k = 255, sum = 0; k > 0 && sum < n / 25; k--) sum += bright[k];   /* a dark level: as bright as elsewhere */
    gain = n == 0 || k < 1 ? 1.0f : 235.0f / k;
    gain = gain < 1 ? 1 : gain > 3.5f ? 3.5f : gain;
    size = (x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0) * 1.14f;
    left = (x0 + x1 + 1) * 0.5f - size / 2;
    low = (y0 + y1 + 1) * 0.5f - size / 2;
    for (y = 0; y < ICON_SIZE; y++)
        for (x = 0; x < ICON_SIZE; x++) {
            f32 s[4] = {0, 0, 0, 0}, step = size / ICON_SIZE;
            int a, b, m = 0;
            for (b = 0; b < 4; b++)
                for (a = 0; a < 4; a++, m++) {
                    int px = (int)floorf(left + (x + (a + 0.5f) / 4) * step), py = (int)floorf(low + (ICON_SIZE - 1 - y + (b + 0.5f) / 4) * step);
                    const unsigned char* c;
                    if (px < 0 || py < 0 || px >= ICON_PX || py >= ICON_PX) continue;
                    c = black + (py * ICON_PX + px) * 4;
                    for (k = 0; k < 3; k++) s[k] += c[k];
                    s[3] += al[py * ICON_PX + px];
                }
            for (k = 0; k < 3; k++) {
                f32 v = s[3] > 0 ? s[k] * 255 / s[3] * gain : 0;
                out[(y * ICON_SIZE + x) * 4 + k] = (unsigned char)(v > 255 ? 255 : v);
            }
            out[(y * ICON_SIZE + x) * 4 + 3] = (unsigned char)(s[3] / 16);
        }
    free(al);
    gfx_icon_picture(ICON_FIRST + i, out);
    return 1;
}

/* seen from a little above and to the side: many are thin from the front */
static void turn(f32 m[4][4], int below) {   /* the halo can only be seen from below */
    const f32 sy = 0.5f, cy = 0.866f, sp = below ? -0.30f : 0.30f, cp = 0.954f;
    m[0][0] = cy;  m[0][1] = -sy * sp; m[0][2] = sy * cp;
    m[1][0] = 0;   m[1][1] = cp;       m[1][2] = sp;
    m[2][0] = -sy; m[2][1] = -cy * sp; m[2][2] = cy * cp;
}

/* the dark spot under an item on the ground */
static void hide_shadow(anode* a) {
    for (; a != NULL; a = a->next) {
        mbnode* n = (mbnode*)a->node;
        if (n != NULL && n->type == 2 && n->data.romobj != NULL && n->data.romobj->ObjDef != NULL) {
            if (strstr(n->data.romobj->ObjDef->name, "SHADOW") != NULL || strcmp(n->data.romobj->ObjDef->name, "HALOICONHALO#0") == 0) n->flags |= 2;
        }
        hide_shadow(a->child);
    }
}

void item_icons_render(void) {
    static int boxes;
    static unsigned char *black, *white;
    static PBWINDOW win;
    static MBWINDOW mbwin;
    struct atree tree;
    atreeheader* model;
    mbnode *holder, *next;
    f32 cam[4][4], pos[3];
    s32 lights = pb_do_poslights;
    int i, k, ok;
    for (i = 0; i < NPICS && s_state[i] != P_ASKED; i++) {}
    if (i == NPICS && boxes) return;
    if (!boxes) {
        boxes = 1;
        for (k = 0; k < ICON_FIRST; k++) make_box(k);
        make_bolt();
        black = (unsigned char*)malloc(ICON_PX * ICON_PX * 4);
        white = (unsigned char*)malloc(ICON_PX * ICON_PX * 4);
    }
    if (game_mode == MG_PLAY && s_early) {
        s_early = 0;
        for (k = 0; k < NPICS; k++)
            if (s_state[k] == P_FAILED) s_state[k] = P_NONE, s_tries[k] = s_far[k] = 0;
        return;
    }
    if (game_mode == MA_TITLESCREEN ? !pc_items_trying() : game_mode != MG_PLAY || end_of_stage != 0) return;   /* elsewhere the items' textures may be out */
    if (i == NPICS || powerup_anim == NULL || black == NULL || white == NULL) return;
    model = AtreeMatch(powerup_anim, s_pics[i].model, 0);
    if (model == NULL || !gfx_icon_begin(0)) {
        if (++s_tries[i] > 20) s_state[i] = P_FAILED, s_early |= game_mode != MG_PLAY;
        return;
    }
    win = *pbg->cwin_p;
    mbwin = *MboxWinPtr;
    holder = MBNewNode(NULL, unitmat, 1);
    memset(&tree, 0, sizeof tree);
    tree.root = AtreeInit(model, &tree, 0, 0);
    if (tree.root != NULL) hide_shadow(tree.root);
    turn(holder->mat, (s_tries[i] - s_far[i]) & 1);
    if (tree.root != NULL && tree.root->node != NULL) MBNodeSetParent((mbnode*)tree.root->node, holder);
    for (k = 0; k <= (s_tries[i] - s_far[i]) % 5 * 8; k++) AnimateATree(&tree, 0, 0);   /* nothing to see at first: a little later */
    memset(cam, 0, sizeof cam);
    cam[0][0] = cam[1][1] = cam[2][2] = cam[3][3] = 1.0f;
    pos[0] = 0.0f;
    pos[1] = 1.0f;
    pos[2] = -6.0f * (1 << s_far[i]);
    pb_do_poslights = 0;
    MBCameraUpdate(pos, (f32*)cam);
    pbWinSetup();
    InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    next = holder->next;
    holder->next = NULL;
    pc_tree_draw_alone(holder);
    gfx_icon_end(black);
    ok = 0;
    if (gfx_icon_begin(1)) {
        pc_tree_draw_alone(holder);
        gfx_icon_end(white);
        ok = cut_out(i, black, white);
    }
    holder->next = next;
    if (tree.root != NULL) AtreeDelete(&tree);
    MBRemoveNode(holder, 1);
    pb_do_poslights = lights;
    *MboxWinPtr = mbwin;   /* the game goes on with its own camera */
    *pbg->cwin_p = win;
    pbWinSetup();
    InitFrontFaceYaw(&MboxWinPtr->worldcammat.mat[8]);
    if (ok < 0) s_far[i]++;
    if (ok > 0) s_state[i] = P_READY;
    else if (++s_tries[i] > 90 || s_far[i] > 3) s_state[i] = P_FAILED, s_early |= game_mode != MG_PLAY;
    host_log("item picture: %s %s\n", s_pics[i].model, ok > 0 ? "made" : ok < 0 ? "too large, again from further away" : "empty");
}
