/* Per-player columns with more than four players: see cols.h. */
#include "types.h"
#include "code/game/gamedefs.h"
#include "game/gamemode.h"
#include "cols.h"
#include "net_game.h"
#include "online.h"

extern u32 active_players;      /* bit n: player n + 1 is in the game */
extern s32 game_mode;           /* gamemain.h: MG_STATS is the final tally, two players to a double column */
float gfx_wide_factor(void);     /* the picture's width over its 4:3 part's */
extern s32 end_of_stage;        /* gamemain.h */
extern s32 BossType;            /* boss.h; 0x2C: the last boss, no picture then */
extern void* TransitionBlit;    /* ... the picture that comes in over a level as it ends */
extern f32 WorldEndTime, Time;  /* gauntworld.c do_world: when it began to */

int pc_join_waiting(int port);   /* controls.c: a new player who picks a hero in their panel, or after the shop */

static int s_kind;

int pc_cols_begin(int kind) {
    int before = s_kind;
    s_kind = kind;
    return before;
}
void pc_cols_end(int before) { s_kind = before; }
int pc_cols_now(void) { return s_kind; }

int pc_cols_count(void) {
    int i, n = 4;
    for (i = 4; i < MAX_PLAYERS; i++)
        if ((active_players & (1 << i)) || ((game_mode == MG_SHOP || game_mode == MG_PLAY) && pc_join_waiting(i)) || ((game_mode == MG_PLAYER_SELECT || game_mode == MG_PLAY) && net_on() && online_here(i))) n = i + 1;
    if (n > 4 && game_mode == MG_STATS) n = (n + 1) & ~1;
    return n;
}
float pc_side_cover(void) {
    float t;
    switch (game_mode) {
    case MG_MAPSCREEN: case MG_GAMEMOVIE: case MG_SHOP: case MG_PLAYER_SELECT: case MG_WORLD_SELECT: return 2;
    case MG_PLAY: break;
    default: return 0;
    }
    if (end_of_stage == 0 || WorldEndTime == 0 || TransitionBlit == NULL || BossType == 0x2C) return 0;
    t = (Time - WorldEndTime) * 0.5f;   /* the picture takes 2 s to come in, and the sides go black along with it */
    return t < 0 ? 0 : t > 1 ? 1 : t;
}

int pc_cols_mid(void) { return pc_cols_count() * 64; }
int pc_cols_compact(void) { return pc_cols_count() > 4; }

/* the screen is 512 wide, and as much more as the picture is wider than 4:3 */
static float cols_scale(int width) {
    float room = 512.0f * gfx_wide_factor() / width;
    return room < 1.0f ? room : 1.0f;
}

float pc_cols_panels(void) {
    int w = pc_cols_count() * PC_PANEL_W;
    return pc_cols_compact() ? w * cols_scale(w) / 512.0f : 1.0f;
}

/* corners come in clip space (-1 to 1); worked out in 2D screen coordinates: x 0-512 and on, y 0-384 downwards */
void pc_cols_place(unsigned flags, int letter, float* x0, float* y0, float* x1, float* y1) {
    int n = pc_cols_count(), kind = flags & PC_COLS_MASK, col;
    float l = (*x0 + 1) * 256, r = (*x1 + 1) * 256, t = (1 - *y0) * 192, b = (1 - *y1) * 192, k, mid, pitch;
    if (!kind) return;
    if (l > n * 128 - 0.5f) {   /* a column nobody uses: a wide picture would show it */
        *x0 = *x1 = 4;
        return;
    }
    if (n <= 4) return;
    if (kind == PC_COLS_SCREEN && t >= 0x140 - 0.5f) kind = PC_COLS_PANEL;   /* the name being entered, in the panel */
    if (kind == PC_COLS_SCREEN) {
        k = cols_scale(n * 128);
        mid = n * 64.0f;
        t = 192 + k * (t - 192);
        b = 192 + k * (b - 192);
    } else {
        if (!letter && game_mode == MG_MAPSCREEN) {   /* the level's picture covers the panels, but not all of a longer row */
            *x0 = *x1 = 4;
            return;
        }
        if (b <= 0) return;   /* put away above the screen: stays there */
        col = (int)((l + r) / 256);
        l -= col * 128;
        r -= col * 128;
        if (kind == PC_COLS_PANEL) {
            const float narrow = PC_PANEL_W / 128.0f;
            if (!letter && r - l <= 24) {   /* icons move but keep their shape */
                float half = (r - l) / 2, at = (l + half) * narrow;
                l = at - half;
                r = at + half;
            } else {
                l *= narrow;
                r *= narrow;
            }
        }
        k = cols_scale(n * PC_PANEL_W);
        /* the hero select screen and the shop have a column above each panel: each under its own */
        pitch = game_mode == MG_PLAYER_SELECT || game_mode == MG_SHOP ? 128 * cols_scale(n * 128) / k : PC_PANEL_W;
        l += col * pitch + (pitch - PC_PANEL_W) / 2;
        r += col * pitch + (pitch - PC_PANEL_W) / 2;
        mid = n * pitch / 2;
        t = 384 + k * (t - 384);
        b = 384 + k * (b - 384);
    }
    *x0 = k * (l - mid) / 256;
    *x1 = k * (r - mid) / 256;
    *y0 = 1 - t / 192;
    *y1 = 1 - b / 192;
}

void pc_cols_mouse(int* x, int* y, int* inside) {
    int n = pc_cols_count();
    float k;
    if (n <= 4 || !(s_kind & PC_COLS_SCREEN)) return;
    k = cols_scale(n * 128);
    *x = (int)__builtin_floorf((*x - 256) / k + n * 64);
    *y = (int)__builtin_floorf((*y - 192) / k + 192);
    *inside = *x >= 0 && *x < n * 128 && *y >= 0 && *y < 384;
}
