/* code/game/combat.c: missiles and damage, .text 0x8002F2D4..0x8003104C. */
#include "types.h"
#include "code/game/combat.h"

#include "code/game/player.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/game/atree.h"
#include "code/game/worldcol.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/enemy.h"
#include "code/game/psfx.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/boss.h"
#include "code/game/tutorial.h"
#include "code/game/options.h"
#include "code/game/gamemain.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"
#include "game/vec3f.h"
#ifdef PLATFORM_PC
#include "../../../port/host/coop.h"
#include "../../../port/host/net_game.h"
#endif


#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* ---- .rodata ---- */
/* PlayerStartMissile's 5-way spread: cosine and sine of 0, +/-15 and +/-30 degrees. */
typedef struct MissileSpread {
    f32 value[5];
} MissileSpread;
static const MissileSpread spread_cos = {{1.0f, 0.966f, 0.966f, 0.866f, 0.866f}};
static const MissileSpread spread_sin = {{0.0f, 0.259f, -0.259f, 0.5f, -0.5f}};

/* ---- .data ---- */
f32 wizlight_color[12] = {0.0f, 2.0f, 2.0f, 0.0f, 0.0f, 2.0f, 2.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f};
MissileDescription PlayerMissileDesc[16] = {
    {"AXE", "0000000000", 0, 0x0},
    {"SWD", "0000000000", 0, 0x0},
    {"STF", "1112223333", 0, 0x80},
    {"BOW", "1112223333", 0, 0x0},
    {"HAM", "0000000000", 0, 0x0},
    {"MAC", "0000000000", 0, 0x0},
    {"WND", "1112223333", 0, 0x80},
    {"BOM", "1111112233", 0, 0x0},
    {"MIN", "1111111111", 0, 0x0},
    {"FAL", "1111111111", 0, 0x0},
    {"STF", "1112223333", 0, 0x80},
    {"BOW", "1112223333", 0, 0x0},
    {"OGR", "1111111111", 0, 0x0},
    {"UNI", "1111111111", 0, 0x0},
    {"WND", "1112223333", 0, 0x80},
    {"BOM", "1111112233", 0, 0x0},
};
MissileInfo PlayerMissileInfo[8] = {
    {0x0, 10.0f, 25.0f, 1.0f, 0.0f, {18.849556f, 0.0f, 0.0f}, 12.0f, 0, 0, 5},
    {0x0, 10.0f, 30.0f, 1.0f, 0.0f, {18.849556f, 0.0f, 0.0f}, 8.0f, 0, 0, 5},
    {0x0, 12.0f, 40.0f, 1.2f, 0.0f, {0.0f, 0.0f, 0.0f}, 8.0f, 0, 0, 5},
    {0x0, 8.0f, 50.0f, 0.7f, 0.0f, {0.0f, 0.0f, 0.0f}, 8.0f, 0, 0, 5},
    {0x0, 10.0f, 25.0f, 1.0f, 0.0f, {18.849556f, 0.0f, 0.0f}, 20.0f, 0, 0, 5},
    {0x0, 10.0f, 30.0f, 1.0f, 0.0f, {18.849556f, 0.0f, 0.0f}, 8.0f, 0, 0, 5},
    {0x0, 12.0f, 40.0f, 1.2f, 0.0f, {0.0f, 0.0f, 0.0f}, 8.0f, 0, 0, 5},
    {0x0, 8.0f, 50.0f, 0.7f, 2.0f, {0.0f, 0.0f, 0.0f}, 8.0f, 23, 0, 5},
};
char DmgTypeDesc[5][8] = {"", "RED", "BLU", "YEL", "GRE"};
char EnemyMissileDesc[3][8] = {"ARROW", "BOMB", "FBALL"};
MissileInfo EnemyMissileInfo[28][3] = {
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x1, 15.0f, 25.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x3, 20.0f, 20.0f, 0.2f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 15.0f, 25.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 5.0f, 15.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
        {0x0, 10.0f, 20.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
        {0x0, 15.0f, 25.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x1, 15.0f, 25.0f, 0.3f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 10.0f, 25.0f, 0.5f, 0.0f, {0.0f, 0.0f, 0.0f}, 30.0f, 0, 0, 0},
        {0x10, 10.0f, 20.0f, 0.2f, 3.0f, {0.0f, 1.0f, 0.0f}, 35.0f, 23, 2, 2},
        {0x3, 20.0f, 20.0f, 0.2f, 0.0f, {0.0f, 0.0f, 0.0f}, 1.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
    {
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x0, 0.0f, 0.0f, 0.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
        {0x2, 25.0f, 80.0f, 2.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 0},
    },
};
MissileInfo BallistaMissileInfo =
{0x20, 50.0f, 40.0f, 5.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 5};
MissileInfo BossElecMissileInfo =
{0x2, 50.0f, 40.0f, 2.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 5};
MissileInfo BossAcidMissileInfo =
{0x4, 50.0f, 40.0f, 2.0f, 0.0f, {0.0f, 0.0f, 0.0f}, 0.0f, 0, 0, 5};
#ifdef PLATFORM_PC
u32 streak_color[NUM_COLORS] = {0x00FFFF00, 0x000000FF, 0x00FF0000, 0x0000FF00, 0x0000E0D0, 0x00A000FF, 0x00FF6000, 0x00FFFFFF};
#else
u32 streak_color[4] = {0x00FFFF00, 0x000000FF, 0x00FF0000, 0x0000FF00};
#endif
u32 streak_alpha[8] = {0x40, 0x40, 0xC0, 0x40, 0x40, 0x40, 0xC0, 0x40};
f32 pojo_offset[3] = {0.0f, -0.5f, -1.25f};
f32 color[3] = {2.0f, 0.0f, 0.0f};

/* ---- .bss ---- */
/* needs #pragma cplusplus on: without it (C mode, extern "C" block removed) the .bss block is laid out EnemyMissileTree, PlayerMissileTreeInfo, FamiliarSpit, ... instead of definition order, shifting the offsets InitPlayerMissiles and PlayerStartMissile use ; no pragma-free source found */
#pragma push
#pragma cplusplus on
#ifndef PLATFORM_PC
extern "C" {
#endif
s32 pmissile_sfxidx[5];
s32 WeapThrowFx[MAX_PLAYERS][5];
void* WeapHoldFxTree[MAX_PLAYERS][5];
void* FamiliarSpit[MAX_PLAYERS + 1]; /* per player; the last is the phoenix's fireball */
void* FamiliarTree[MAX_PLAYERS][2];
void* EnemyMissileTree[28][3];
MissileTreeInfo PlayerMissileTreeInfo[MAX_PLAYERS];

#ifndef PLATFORM_PC
}
#endif
#pragma pop

/* ---- .sbss ---- */
void* BallistaTree;
void* BossElecTree;
void* BossAcidTree;
void* FireShieldTree;
void* PhoenixTree;
void* WingsTree;
void* PojoTree;
void* BreatheFireTree;
void* BreatheAcidTree;
void* BreatheElecTree;
s32 WeaponStreakTex;


void PlayerDamagedEnemy(Player *pp, Enemy *ep, s32 e_oldstate, s32 kill, s32 close) {
    s32 idx;

    if (ep->type == BossType && BossActive == 0) {
        return;
    }
    if (e_oldstate != 1 && e_oldstate != 6) {
        return;
    }
    if (kill > 0 && ep->birth_style == 0) {
        if (++pp->hit_streak >= 10 && BossType < 0) {
            NewHelp(0x16, pp->index, pp->col_pos);
        }
    }
    idx = ep->type;
    if (idx == -2) {
        idx = 1;
    } else if (idx == -3) {
        idx = 2;
    } else if (idx < 0) {
        idx = 0;
    }
    if (close != 0) {
        if (kill != 0) {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_killed_by_attack[idx], 1, 1);
#else
            AddExp(pp->index, exp_killed_by_attack[idx], 1);
#endif
        } else {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_damaged_by_attack[idx], 1, 0);
#else
            AddExp(pp->index, exp_damaged_by_attack[idx], 1);
#endif
        }
    } else {
        if (kill != 0) {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_killed_by_weapon[idx], 0, 1);
#else
            AddExp(pp->index, exp_killed_by_weapon[idx], 0);
#endif
        } else {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_damaged_by_weapon[idx], 0, 0);
#else
            AddExp(pp->index, exp_damaged_by_weapon[idx], 0);
#endif
        }
    }
}




void PlayerDamagedItem(Player *pp, Item *ip, s32 kill) {
    iteminfo *info = ip->info;
    s32 idx;
    Vec3f pos;
    Vec3f pos2;

    switch (info->type) {
    case 3:
        if (kill != 0) {
            pp->hit_streak = 0;
        }
        if (kill != 0) {
            pp->save.stats[pp->character].generators_destroyed++;
        }
        idx = ip->data.container.index;
        if (idx == -2) {
            idx = 1;
        } else if (idx == -3) {
            idx = 2;
        } else if (idx < 0) {
            idx = 0;
        }
        if (kill != 0) {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_killed_by_weapon[idx] * 5, 0, 1);
#else
            AddExp(pp->index, exp_killed_by_weapon[idx] * 5, 0);
#endif
        } else {
#ifdef PLATFORM_PC
            coop_add_xp(pp->index, exp_damaged_by_weapon[idx] * 5, 0, 0);
#else
            AddExp(pp->index, exp_damaged_by_weapon[idx] * 5, 0);
#endif
        }
        break;
    case 1:
        if (ip->activetime > 0) {
            break;
        }
        switch (info->info.subtype) {
        case 4:
            idx = info->info.properties;
            pos.x = ip->objgrp.attn_pos[0];
            pos.y = ip->objgrp.attn_pos[1];
            pos.z = ip->objgrp.attn_pos[2];
            pos2.x = pp->col_pos[0];
            pos2.y = pp->col_pos[1];
            pos2.z = pp->col_pos[2];
            start_magic(0.8f, pp->index, (f32 *)&pos, idx, 0);
            NewHelp(0xE, pp->index, &pos2);
            DeleteItem(ip, 1);
            break;
        }
        break;
    }
}


void ModifyDamage(f32 *dmgp, u32 *typep, s32 armortype, f32 armor) {
    f32 damage;
    f32 resist;
    f32 neutralScale;
    f32 vulnerable;
    s32 targetFlags;

    damage = *dmgp;
    targetFlags = *typep;
    if (armortype & 0x100000) {
        if (damage > 1.0) {
            *dmgp = 0.1 * -damage;
            return;
        }
        *dmgp = 0.0f;
        return;
    }
    if ((armortype & 0x10000) || ((armortype & 0x1000) && (targetFlags & 0x200)) || ((armortype & 0x2000) && (targetFlags & 0x800))) {
        *dmgp = 0.0f;
        return;
    }
    if (BossType >= 0) {
        resist = 0.75f;
        neutralScale = 1.25f;
        vulnerable = 1.5f;
    } else {
        resist = 0.5f;
        neutralScale = 1.5f;
        vulnerable = 2.0f;
    }
    if (armortype & 0x40000) {
        *typep &= 0xFFFEFE8F;
    }
    if ((armortype & 0x10) && (targetFlags & 0x200)) {
        damage *= resist;
    }
    if (!(targetFlags & 0xA00)) {
        if (damage >= 0.0f) {
            if (damage <= armor) {
                damage = 0.0f;
            } else {
                damage -= armor;
            }
        } else {
            damage = -damage;
        }
    }
    if (damage > 0.0) {
        switch (targetFlags & 0xF) {
        case 1:
            if (armortype & 1) {
                damage *= resist;
            } else if (armortype & 0x100) {
                damage = 0.0f;
            } else if ((armortype & 2) || (armortype & 0x200)) {
                damage *= vulnerable;
            } else {
                damage *= neutralScale;
            }
            break;
        case 2:
            if (armortype & 2) {
                damage *= resist;
            } else if (armortype & 0x200) {
                damage = 0.0f;
            } else if ((armortype & 1) || (armortype & 0x100)) {
                damage *= vulnerable;
            } else {
                damage *= neutralScale;
            }
            break;
        case 3:
            if (armortype & 4) {
                damage *= resist;
            } else if (armortype & 0x400) {
                damage = 0.0f;
            } else if ((armortype & 8) || (armortype & 0x800)) {
                damage *= vulnerable;
            } else {
                damage *= neutralScale;
            }
            break;
        case 4:
            if (armortype & 8) {
                damage *= resist;
            } else if (armortype & 0x800) {
                damage = 0.0f;
            } else if ((armortype & 4) || (armortype & 0x400)) {
                damage *= vulnerable;
            } else {
                damage *= neutralScale;
            }
            break;
        }
    }
    *dmgp = damage;
}

s32 DamageColor(s32 dmgtype) {
    s32 damageClass;

    damageClass = dmgtype & 0xF;
    switch (damageClass) {
    default:
        return -1;
    case 1:
        return 2;
    case 2:
        return 1;
    case 3:
        return 0;
    case 4:
        return 3;
    }
}


s32 MissileCollideEnemy(f32 weaprad, f32 *startp, f32 *endp, f32 *resp, s32 owner, s32 check, s32 first) {
    f32 dx, dy, dz;
    f32 sqspeedxz, sqspeedy;
    s32 i;
    Enemy *p;
    f32 ex, ez;
    f32 sz[2];
    f32 hheight;

    dz = endp[2] - startp[2];
    dx = endp[0] - startp[0];
    dy = endp[1] - startp[1];
    sqspeedxz = dx * dx + dz * dz;
    sqspeedy = dy * dy;
    for (i = first; i < ENEMY_SLOTS; i++) {
        p = &enemies[i];
        if (p->state != 1 && p->state != 6) {
            continue;
        }
        if (check != 0 && Time < p->fxhittime[owner]) {
            continue;
        }
        sz[0] = weaprad + p->rad;
        sz[1] = weaprad + p->hht;
        hheight = sz[1];
        ex = p->objgrp.coll_pos[0] - endp[0];
        ez = p->objgrp.coll_pos[2] - endp[2];
        if (ex * ex + ez * ez > sz[0] * sz[0] + sqspeedxz) {
            continue;
        }
        if (p->objgrp.coll_pos[1] - endp[1] > sqspeedy + sz[1]) {
            continue;
        }
        if (LineCylinderCollide(p->objgrp.coll_pos, sz[0], hheight, startp, endp, resp, 0) != 0) {
            return i;
        }
    }
    return -1;
}


static inline s32 LineHitsPlayer(Player *p, f32 *from, f32 *to, f32 *hitpos, f32 h) {
    f32 y = h + p->col_height;
    f32 x = h + p->col_radius;
    return LineCylinderCollide(p->effectpos, x, y, from, to, hitpos, 0);
}

Player *MissileCollidePlayer(f32 weaprad, f32 *startp, f32 *endp, f32 *resp) {
    s32 i;
    u8 *base = (u8 *)players;

    for (i = 0; i < MAX_PLAYERS; i++) {
        Player *pp = (Player *)(base + i * sizeof(Player));
        if (pp->state == 1 && LineHitsPlayer(pp, startp, endp, resp, weaprad) != 0) {
            return pp;
        }
    }
    return NULL;
}


static inline f32 fabs_inline(f32 x) {
    f32 r;
    *(u32 *)&x &= 0x7FFFFFFF;
    r = x;
    return r;
}

s32 LineCylinderCollide(f32 *ppos, f32 rad, f32 hheight, f32 *startp, f32 *endp, f32 *resp, s32 towards) {
    f32 colp[3];
    f32 dpos[3];
    f32 dpos2[3];
    f32 lenA;
    f32 lenB;
    f32 horiz;
    f32 vert;

    if (PointLineColl(ppos, startp, endp, colp) > rad + hheight) {
        return 0;
    }
    dpos[0] = colp[0] - ppos[0];
    dpos[1] = colp[1] - ppos[1];
    dpos[2] = colp[2] - ppos[2];
    horiz = fqdist(dpos[0], dpos[2]);
    vert = fabs_inline(dpos[1]);
    if (horiz > rad || vert > hheight) {
        return 0;
    }
    if (towards) {
        dpos[0] = ppos[0] - startp[0];
        dpos[1] = 0.0f;
        dpos[2] = ppos[2] - startp[2];
        lenA = NormalVector2D(dpos);
        if (lenA <= rad) {
            dpos2[0] = endp[0] - startp[0];
            dpos2[1] = 0.0f;
            dpos2[2] = endp[2] - startp[2];
            lenB = NormalVector2D(dpos2);
            if (lenA < 0.001) {
                if (lenB < 0.001) {
                    if (resp != NULL) {
                        resp[0] = colp[0];
                        resp[1] = colp[1];
                        resp[2] = colp[2];
                    }
                    return 1;
                }
                return 0;
            }
            if (dpos2[0] * dpos[0] + dpos2[2] * dpos[2] < -0.01) {
                return 0;
            }
        }
    }
    if (resp != NULL) {
        resp[0] = colp[0];
        resp[1] = colp[1];
        resp[2] = colp[2];
    }
    return 1;
}


/* Inlined copies of safe_inv and CalcTargetDir (defined below); the copy's
 * locals take EnemyStartMissile's frame space. */
static inline f32 safe_invCopy(f32 len) {
    f32 inv;

    inv = (len > 0.001) ? 1.0 / len : 1.0;
    return inv;
}

static inline void CalcTargetDirCopy(f32 *v, f32 a, f32 b, f32 c, f32 d) {
    f32 len;
    f32 scale;

    len = fqdist(v[0], v[2]);
    scale = safe_invCopy(len);
    v[0] *= scale;
    v[2] *= scale;
    v[1] = b * (0.5 * c * (len * b) + (v[1] + d) * (a * scale));
}

s32 EnemyStartMissile(Enemy *ep, f32 *target, f32 *startpos, s32 mtype) {
    f32 dir[3];
    f32 pos1[3];
    f32 pos2[3];
    f32 tdir[3];
    MissileInfo *def = &EnemyMissileInfo[ep->type][mtype];
    void *mtree = EnemyMissileTree[ep->type][mtype];
    s32 shot;
    u32 dmgtype;
    u32 fxflags = 0;
    f32 speed;
    f32 invspeed;
    f32 height;
    f32 damage;

    if (mtree == NULL) {
        Errorf("ENEMY %d HAS NO MISSILE TYPE %d", ep->type, mtype);
        return 0;
    }
#ifdef PLATFORM_PC
    net_enemy_shot(ep, mtype, target, startpos);
#endif
    speed = def->speed * level_data->ene_mspeed;
    invspeed = 1.0 / speed;
    dir[0] = target[0] - startpos[0];
    dir[1] = target[1] - startpos[1];
    dir[2] = target[2] - startpos[2];
    if (mtype == 2) {
        NormalVector(dir);
    } else {
        f32 deltay;

        if (mtype == 1) {
            deltay = -5.5f;
        } else {
            deltay = -3.5f;
        }
        deltay += level_data->ene_macc * (-2.5 + Random(5.0f));
        CalcTargetDirCopy(dir, speed, invspeed, def->weight, deltay);
    }
    if (dir[1] < 0.0) {
        dir[1] = 0.0f;
    }
    tdir[0] = dir[0];
    tdir[1] = dir[1];
    tdir[2] = dir[2];
    NormalVector2D(tdir);
    if (tdir[0] * ep->objgrp.worldmat[2][0] + tdir[2] * ep->objgrp.worldmat[2][2] < 0.707) {
        return 0;
    }
    dmgtype = ep->atts.damagetype;
    pos1[0] = startpos[0];
    pos1[1] = startpos[1];
    pos1[2] = startpos[2];
    if (mtype == 2) {
        height = 0.0f;
    } else {
        height = 2.5f;
    }
    switch (ep->type) {
    case 4:
        if (mtype == 0) {
            height = 1.5f;
        }
        break;
    case 13:
        if (mtype == 0) {
            height = 1.0f;
        }
        break;
    case 7:
    case 24:
        if (mtype == 2) {
            height = 1.5f;
        }
        break;
    case 14:
        if (mtype == 2) {
            height = 1.0f;
        } else if (mtype == 0) {
            height = 1.5f;
        }
        break;
    case 17:
        height = 2.0f;
        pos1[0] += 2.0 * dir[0];
        pos1[2] += 2.0 * dir[2];
        break;
    case 23:
        if (mtype == 0) {
            height = 0.0f;
        } else if (mtype == 1) {
            height = 0.0f;
            pos1[0] -= 2.5 * dir[0];
            pos1[2] -= 2.5 * dir[2];
        }
        break;
    case 27:
        height = 0.0f;
        fxflags |= 0x8000000;
        dmgtype |= 0x100000;
        break;
    }
    pos1[1] += height;
    pos2[0] = 3.0 * dir[0] + pos1[0];
    pos2[1] = 3.0 * dir[1] + pos1[1];
    pos2[2] = 3.0 * dir[2] + pos1[2];
    if (WeaponWallCollide(def->collisionRadius, pos1, pos2, 0) != NULL) {
        return 0;
    }
    if (WeaponItemCollide(def->collisionRadius, pos1, pos2, 0, 0, -1) != NULL) {
        return 0;
    }
    damage = def->damage;
#ifdef PLATFORM_PC
    damage *= coop_enemy_damage();
#endif
    if (EnemyShrink < 1.0) {
        damage *= 0.5;
    }
    if (mtype == 0) {
        dmgtype |= 0x20000;
    }
    if (mtype == 2) {
        dmgtype |= 0x40000;
    }
    shot = StartMissile(0, pos2, dir, dmgtype, def, mtree, 0, fxflags, speed, damage);
    if (EnemyShrink < 1.0) {
        ScaleFX(shot, EnemyShrink, EnemyShrink, EnemyShrink);
    }
    if (mtype == 1) {
        SfxSetLight(shot, color, 5.0f);
    }
    return 1;
}

typedef struct { f32 x, y, z; } Vec3f_PlayerMissile;

#ifdef PLATFORM_PC
/* The enemy the hero throws at (pmotion.c), or -1. The original aims every throw at a point 15 or more units away and halves
 * a downward aim, so on ground that falls by a unit or two the shot flew over low enemies (maggots, rats, scorpions), with the
 * Valkyrie, Archer and Jester most of all. A throw that would pass above or below its target now goes to its middle; all
 * others stay as they were. */
s32 pc_throw_target = -1;

static void pc_throw_at_target(f32 *from, f32 *dir, f32 speed, f32 weight, f32 rad) {
    const Enemy *e;
    f32 dx, dz, along, side, t, off;

    if (pc_throw_target < 0 || pc_throw_target >= ENEMY_SLOTS) {
        return;
    }
    e = &enemies[pc_throw_target];
    if (e->state != 1 && e->state != 6) {
        return;
    }
    dx = e->objgrp.coll_pos[0] - from[0];
    dz = e->objgrp.coll_pos[2] - from[2];
    along = dx * dir[0] + dz * dir[2];    /* dir's level part has length 1 here */
    side = dx * dir[2] - dz * dir[0];
    if (along < 1.0f || fabsf(side) > e->rad + rad) {
        return;
    }
    t = along / speed;
    off = from[1] + dir[1] * along - 0.5f * weight * t * t - e->objgrp.coll_pos[1];
    if (fabsf(off) > 0.8f * (e->hht + rad)) {
        dir[1] -= off / along;
    }
}
#endif

s32 PlayerStartMissile(Player *pp, f32 *dir, s32 dmgtype, s32 offsetflag, f32 attdist, f32 power) {
    u8 unused1[4];
    Vec3f_PlayerMissile pos0, pos1, pos2, dir2;
    Vec3f_PlayerMissile colp;
    MissileTreeInfo *snd = &PlayerMissileTreeInfo[pp->index];
    s32 fxmbflags = snd->throwFlags;
    u8 *data = (u8 *)wizlight_color;
    s32 dmgidx = dmgtype & 0xF;
    s32 fxflags = 0;
    s32 weapspecial = 0;
    void *mtree;
    MissileInfo *minfo;
    s32 i;
    s32 shot;
    f32 damage, speed, invWeight;

    if (pp->flags & 0x8000) {
        minfo = (MissileInfo *)(data + 0x1320);
        weapspecial = 1;
    } else if (pp->flags & 0x4000) {
        minfo = (MissileInfo *)(data + 0x1350);
        weapspecial = 1;
    } else if ((dmgtype & 0x100000) && !(dmgtype & 0x2000000)) {
        minfo = (MissileInfo *)(data + 0x12F0);
        weapspecial = 1;
    } else {
        minfo = &((MissileInfo *)(data + 0x170))[pp->char_type];
    }
    damage = pp->stat_missile_dmg * power;
    if (pp->flags & 0x400) {
        MulVecMat3((f32 *)(data + 0x13B0), (f32 *)&pos0, pp->mat);
    } else if (offsetflag == 1) {
        MulVecMat3((f32 *)(((u8 *)PlayerData[pp->index]) + offsetof(plyr_data, weapon_offset)), (f32 *)&pos0, pp->mat);
    } else if (offsetflag == 2) {
        MulVecMat3((f32 *)(((u8 *)PlayerData[pp->index]) + offsetof(plyr_data, turboa_offset)), (f32 *)&pos0, pp->mat);
    } else {
        pos0.x = 0.0f;
        pos0.y = 0.0f;
        pos0.z = 0.0f;
    }
    pos0.x = pp->effectpos[0] + pos0.x;
    pos0.y = pp->effectpos[1] + pos0.y;
    pos0.z = pp->effectpos[2] + pos0.z;
    pos1.x = -3.0 * dir[0] + pos0.x;
    pos1.y = -3.0 * dir[1] + pos0.y;
    pos1.z = -3.0 * dir[2] + pos0.z;
    pos2.x = 2.0 * dir[0] + pos0.x;
    pos2.y = 2.0 * dir[1] + pos0.y;
    pos2.z = 2.0 * dir[2] + pos0.z;
    if (!(dmgtype & 0x100000) && WeaponWallCollide(minfo->collisionRadius, (f32 *)&pos1, (f32 *)&pos2, (f32 *)&colp)) {
        if (dmgtype & 0x200000) {
            pos2.x = pos1.x;
            pos2.y = pos1.y;
            pos2.z = pos1.z;
        } else {
            AddWallHitCol((f32 *)&colp, dmgtype);
            return -1;
        }
    }
    {
        void *hit = WeaponItemCollide(minfo->collisionRadius, (f32 *)&pos1, (f32 *)&pos2, (f32 *)&colp, 0, pp->index);
        if (hit != 0) {
            f32 r = DamageItem(hit, damage, dmgtype, pp->index);
            if (r >= 0.0) {
                shot = (0.0 == r) ? 1 : 0;
                PlayerDamagedItem(pp, hit, shot);
                AddItemHitCol((f32 *)&colp, dmgtype, shot);
            } else {
                AddWallHitCol((f32 *)&colp, dmgtype);
            }
            if (!(dmgtype & 0x100000)) {
                return -1;
            }
        }
    }
    speed = (pp->stat_missile_spd < 1.0) ? 1.0 : (pp->stat_missile_spd > 100.0) ? 100.0 : pp->stat_missile_spd;
    invWeight = 1.0 / speed;
    if (!(dmgtype & 0x100000) && attdist > 0.0) {
        f32 grav, len, inv, t;
        f32 yoff = -0.5f;
        dir[0] *= attdist;
        dir[1] *= attdist;
        dir[2] *= attdist;
        grav = minfo->weight;
        len = fqdist(dir[0], dir[2]);
        inv = (len > 0.001) ? 1.0 / len : 1.0;
        t = len * invWeight;
        dir[0] *= inv;
        dir[2] *= inv;
        dir[1] = invWeight * (0.5 * grav * t + (dir[1] + yoff) * (speed * inv));
#ifdef PLATFORM_PC
        pc_throw_at_target((f32 *)&pos2, dir, speed, grav, minfo->collisionRadius);
#endif
    }
    if (pp->flags & 0x8000) {
        mtree = BossElecTree;
        fxflags |= 0x10000;
    } else if (pp->flags & 0x4000) {
        mtree = BossAcidTree;
        fxflags |= 0x10000;
    } else if (pp->flags & 0x400) {
        mtree = FamiliarSpit[MAX_PLAYERS];
        fxflags |= 0x10000;
    } else if ((dmgtype & 0x100000) && !(dmgtype & 0x2000000)) {
        mtree = BallistaTree;
    } else {
        mtree = snd->throwHeader;
    }
    for (i = 0; i < 5; i++) {
        MissileSpread costab = spread_cos;
        MissileSpread sintab = spread_sin;
        Vec3f_PlayerMissile unused3;
        if (i > 0 && !(dmgtype & 0x480000)) {
            break;
        }
        if (i > 2 && !(dmgtype & 0x400000)) {
            break;
        }
        dir2.y = dir[1];
        dir2.x = dir[0] * costab.value[i] + dir[2] * sintab.value[i];
        dir2.z = -dir[0] * sintab.value[i] + dir[2] * costab.value[i];
        if ((pp->char_type == 2 || pp->char_type == 6) && WeapThrowFx[pp->index][dmgidx] >= 0 && !weapspecial) {
            mtree = EffectHeaders[0].atree;
        }
        shot = StartMissile(pp->index + 1, (f32 *)&pos2, (f32 *)&dir2, dmgtype, minfo, mtree, i, fxflags, speed, damage);
        if (shot >= 0) {
            if (!weapspecial) {
                s32 owner = WeapThrowFx[pp->index][dmgidx];
                if (owner >= 0) {
                    s32 f = 0x81880;
                    s32 n;
                    if (dmgidx == 1) {
                        f |= 0x800000;
                    }
                    if ((pp->char_type == 2 || pp->char_type == 6) && !weapspecial && dmgidx == 0) {
                        f |= 0x3000000;
                    }
                    n = StartFXSub(owner, 0, 0, f, 0.0f);
                    if (n == shot) {
                        DeleteEffect(n, 1);
                        shot = -1;
                    } else if (Effects[shot].endtime <= 0.0) {
                        DeleteEffect(shot, 1);
                        DeleteEffect(n, 1);
                        shot = -1;
                    } else if (n >= 0) {
                        Effects[shot].childfx = n;
                        MBNodeSetParent(Effects[n].atree.root->node, Effects[shot].atree.root->node);
                    }
                }
            }
            if (shot >= 0) {
                f32 scale = 1.0f;
                if (fxmbflags != 0) {
                    MBTreeSetFlags(Effects[shot].node->child, fxmbflags, 2);
                }
                if (power > 1.0) {
                    scale *= power;
                }
                if (pp->level >= 99) {
                    scale *= 1.2;
                }
                if (1.0 != scale) {
                    ScaleFX(shot, scale, scale, scale);
                }
            }
        }
        pmissile_sfxidx[i] = shot;
    }
    return i;
}

s32 StartMissile(s32 idx, f32 *pos, f32 *dir, u32 type, MissileInfo *minfo, void *mtree, s32 count, u32 fxflags, f32 speed, f32 damage) {
    f32 vel[3];
    f32 maxlen;
    s32 wallsnd;
    s32 h;
    s32 big;
    s32 color;
    u32 alpha;
    f32 colrad;
    s32 x;

    maxlen = 3.0f;
    wallsnd = minfo->wallSound;
    if (type & 0x480000) {
        maxlen = 2.0f;
        if (wallsnd == 5) {
            if (count == 0) {
                if (type & 0x400000) {
                    wallsnd = 7;
                } else {
                    wallsnd = 6;
                }
            } else {
                wallsnd = 0;
            }
        }
    }
    vel[0] = dir[0] * speed;
    vel[1] = dir[1] * speed;
    vel[2] = dir[2] * speed;
    if (vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2] < 0.001) {
        FatalErrorC("ERROR: ZERO LENGTH MISSILE VEL", 0x800000);
    }
    if (idx > 0) {
        if (GamePrefs.multiplayer == 1) {
            fxflags |= 0x200F;
        } else if (GamePrefs.multiplayer == 2) {
            fxflags |= 0xF;
        } else {
            fxflags |= 0x20E;
        }
        if (type & 0x100000) {
            fxflags &= ~4;
        }
    } else {
        fxflags |= 0x1107;
    }
    if (0.0 == minfo->angularVelocity[0] && 0.0 == minfo->angularVelocity[1] && 0.0 == minfo->angularVelocity[2]) {
        fxflags |= 0x20000;
    }
    fxflags |= 0x1000000;
    h = StartFXTree(mtree, pos, fxflags, 0x80000, maxlen);
    big = type & 0x2000000;
    colrad = minfo->collisionRadius;
    if (big) {
        colrad *= 1.8;
    }
    SfxSetPhysics(h, vel, minfo->angularVelocity, minfo->weight, colrad);
    SfxSetHit(h, minfo->hitEffect, minfo->hitSound, wallsnd);
    SfxSetDamage(h, type | minfo->damageType, idx, damage, minfo->hitRadius, 0.0f);
    if (big) {
        ScaleFX(h, 1.8f, 1.8f, 1.8f);
    }
    if (idx > 0) {
        x = WeaponStreakTex;
        if ((type & 0x100000) && !big) {
            color = 0xFFFFFF;
            alpha = 0x40;
        } else {
            color = streak_color[players[idx - 1].class_id];
            alpha = streak_alpha[players[idx - 1].char_type];
            if (big) {
                alpha += 0x40;
                if (alpha >= 0xFF) {
                    alpha = 0xFF;
                }
            }
        }
        SfxSetStreak(h, x, color, alpha, 0.0f, *(f32 *)(((u8 *)PlayerData[idx - 1]) + offsetof(plyr_data, streakfwdmul)));
    }
    return h;
}



static inline f32 safe_inv(f32 len) {
    f32 inv;

    inv = (len > 0.001) ? 1.0 / len : 1.0;
    return inv;
}

void CalcTargetDir(f32 *dvec, f32 speed, f32 invspeed, f32 weight, f32 deltay) {
    f32 len;
    f32 scale;

    len = fqdist(dvec[0], dvec[2]);
    scale = safe_inv(len);
    dvec[0] *= scale;
    dvec[2] *= scale;
    dvec[1] = invspeed * (0.5 * weight * (len * invspeed) + (dvec[1] + deltay) * (speed * scale));
}


void InitEnemyMissiles(s32 type) {
    char tbuf[32];
    s32 i;
    char *p;
    for (i = 0; i < 3; i++) {
        if (enemy_anim[type] != 0) {
            sprintf(tbuf, "%s_%s", EnemyTypeDesc(type), EnemyMissileDesc[i]);
            p = tbuf;
            while (*p != 0) {
                *p = toupper(*p);
                p++;
            }
            EnemyMissileTree[type][i] = AtreeMatch((atreelist *)(((u8 **)enemy_anim)[type]), tbuf, 0);
        } else {
            EnemyMissileTree[type][i] = 0;
        }
    }
}

void InitPlayerMissiles(void* pp)
{
    u8* data = (u8*)wizlight_color;
    s32 idx = ((Player *)pp)->index;
    s32 charType = ((Player *)pp)->character;
    s32 throwLevel = ((Player *)pp)->level / 10;
    MissileDescription* desc = (MissileDescription*)(data + 0x30) + charType;
    char* charName = desc->throwDescription;
    void* player_anim_geo;
    s32 err = 0;
    void* weaponWad;
    char tbuf[32];
    s32 i;

    weaponWad = PlayerModelData[idx].sfx_buf;
    player_anim_geo = PlayerModelData[idx].anim_buf;
    if (desc->throwLevel[throwLevel] == '0') {
        sprintf(tbuf, "%s_THROW0", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(player_anim_geo, tbuf, 0);
    } else {
        sprintf(tbuf, "%s_THROW%c", charName, desc->throwLevel[throwLevel]);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(weaponWad, tbuf, 0);
    }
    if (PlayerMissileTreeInfo[idx].throwHeader == 0) {
        sprintf(tbuf, "%s_THROW1", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(player_anim_geo, tbuf, 0);
    }
    if (PlayerMissileTreeInfo[idx].throwHeader == 0) {
        Errorf("Player Missile not found: %s", tbuf);
        err = 1;
    }
    PlayerMissileTreeInfo[idx].throwFlags = ((MissileDescription*)(data + 0x30))[charType].flags;

    for (i = 0; i < 5; i++) {
        if (((char(*)[8])(data + 0x2F0))[i][0] != '\0') {
            sprintf(tbuf, "WEAP_HOLD_%s", ((char(*)[8])(data + 0x2F0))[i]);
            tbuf[15] = '\0';
            WeapHoldFxTree[idx][i] = AtreeMatch(weaponWad, tbuf, 1);
            sprintf(tbuf, "WEAP_TW_%c", ((char(*)[8])(data + 0x2F0))[i][0]);
            tbuf[15] = '\0';
            WeapThrowFx[idx][i] = InitCustomEffect(weaponWad, tbuf, 0, 0);
        } else {
            WeapHoldFxTree[idx][i] = 0;
            WeapThrowFx[idx][i] = -1;
        }
    }
    WeaponStreakTex = (s32)MBOX_FindTexture("WEP_STREAK", 0);
    BallistaTree = AtreeMatch(weapon_anim, "SUPERARROW", 1);
    BossElecTree = AtreeMatch(weapon_anim, "BOSSG_ELEC", 1);
    BossAcidTree = AtreeMatch(weapon_anim, "BOSSG_ACID", 1);
    if (powerup_anim != 0) {
        PhoenixTree = AtreeMatch(powerup_anim, "PHOENIX", 1);
        WingsTree = AtreeMatch(powerup_anim, "WINGS", 1);
        PojoTree = AtreeMatch(powerup_anim, "POJO", 1);
        BreatheFireTree = AtreeMatch(powerup_anim, "HEAD_BREATHEF", 1);
        BreatheElecTree = AtreeMatch(powerup_anim, "HEAD_BREATHEE", 1);
        BreatheAcidTree = AtreeMatch(powerup_anim, "HEAD_BREATHEA", 1);
    } else {
        PhoenixTree = 0;
        WingsTree = 0;
        PojoTree = 0;
        BreatheFireTree = 0;
        BreatheElecTree = 0;
        BreatheAcidTree = 0;
    }
    FireShieldTree = AtreeMatch(weapon_anim, "FW_SHLD_ACTIVE", 1);
    FamiliarTree[idx][0] = AtreeMatch(weaponWad, "FAMILIAR1", 1);
    FamiliarTree[idx][1] = AtreeMatch(weaponWad, "FAMILIAR2", 1);
    FamiliarSpit[idx] = AtreeMatch(weaponWad, "FAMILIAR_SPIT", 1);
    FamiliarSpit[MAX_PLAYERS] = AtreeMatch(weapon_anim, "PHOENIX_FBALL", 1);
    if (err) {
        FatalErrorC("InitPlayerMissiles failed.", 0x800000);
    }
}


void ResetPlayerMissiles(void) {
#ifdef PLATFORM_PC
    memset(PlayerMissileTreeInfo, 0, sizeof(PlayerMissileTreeInfo));
#else
#ifdef PC_PTR8
    memset(PlayerMissileTreeInfo, 0, sizeof(PlayerMissileTreeInfo));
#else
    memset(PlayerMissileTreeInfo, 0, 0x20);
#endif
#endif
}
