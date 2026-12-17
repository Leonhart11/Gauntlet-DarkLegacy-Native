/* game/game/combat.c: missiles and damage, .text 0x8002F2D4..0x8003104C. */
#include "types.h"
#include "game/game/combat.h"

#include "game/game/player.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/anim/atree.h"
#include "game/world/worldcol.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/enemy/enemy.h"
#include "game/sfx/psfx.h"
#include "game/sfx/sfx.h"
#include "game/game/clock.h"
#include "game/boss/boss.h"
#include "game/ui/tutorial.h"
#include "game/ui/options.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"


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
f32 combat_data_start[12] = {0.0f, 2.0f, 2.0f, 0.0f, 0.0f, 2.0f, 2.0f, 0.0f, 0.0f, 0.0f, 2.0f, 0.0f};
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
u32 class_color[4] = {0x00FFFF00, 0x000000FF, 0x00FF0000, 0x0000FF00};
u32 class_color_alpha[8] = {0x40, 0x40, 0xC0, 0x40, 0x40, 0x40, 0xC0, 0x40};
f32 missile_start_offset[3] = {0.0f, -0.5f, -1.25f};
f32 shot_light_color[3] = {2.0f, 0.0f, 0.0f};

/* ---- .bss ---- */
/* needs #pragma cplusplus on: without it (C mode, extern "C" block removed) the .bss block is laid out EnemyMissileTree, PlayerMissileTreeInfo, FamiliarSpit, ... instead of definition order, shifting the offsets InitPlayerMissiles and PlayerStartMissile use ; no pragma-free source found */
#pragma push
#pragma cplusplus on
extern "C" {
s32 pmissile_sfxidx[5];
s32 WeapThrowFx[4][5];
void* WeapHoldFxTree[4][5];
void* FamiliarSpit[5];
void* FamiliarTree[4][2];
void* EnemyMissileTree[28][3];
MissileTreeInfo PlayerMissileTreeInfo[4];

}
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



s32 toupper(s32 c);
s32 StartMissile(s32 player, f32 *pos, f32 *dir, u32 flags, MissileInfo *def, void *tree,
                 s32 spread, u32 mode, f32 scale, f32 damage);

void PlayerDamagedEnemy(Player *p, Enemy *e, s32 state, s32 damage, s32 alt) {
    s32 idx;

    if (e->type == gBossType && gBossActive == 0) {
        return;
    }
    if (state != 1 && state != 6) {
        return;
    }
    if (damage > 0 && e->birth_style == 0) {
        if (++p->hit_streak >= 10 && gBossType < 0) {
            NewHelp(0x16, p->index, p->col_pos);
        }
    }
    idx = e->type;
    if (idx == -2) {
        idx = 1;
    } else if (idx == -3) {
        idx = 2;
    } else if (idx < 0) {
        idx = 0;
    }
    if (alt != 0) {
        if (damage != 0) {
            AddExp(p->index, exp_killed_by_attack[idx], 1);
        } else {
            AddExp(p->index, exp_damaged_by_attack[idx], 1);
        }
    } else {
        if (damage != 0) {
            AddExp(p->index, exp_killed_by_weapon[idx], 0);
        } else {
            AddExp(p->index, exp_damaged_by_weapon[idx], 0);
        }
    }
}


typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;


void PlayerDamagedItem(Player *p, Item *item, s32 noDamage) {
    iteminfo *info = item->info;
    s32 idx;
    Vec3f pos;
    Vec3f pos2;

    switch (info->type) {
    case 3:
        if (noDamage != 0) {
            p->hit_streak = 0;
        }
        if (noDamage != 0) {
            p->save.stats[p->character].generators_destroyed++;
        }
        idx = item->data.container.index;
        if (idx == -2) {
            idx = 1;
        } else if (idx == -3) {
            idx = 2;
        } else if (idx < 0) {
            idx = 0;
        }
        if (noDamage != 0) {
            AddExp(p->index, exp_killed_by_weapon[idx] * 5, 0);
        } else {
            AddExp(p->index, exp_damaged_by_weapon[idx] * 5, 0);
        }
        break;
    case 1:
        if (item->activetime > 0) {
            break;
        }
        switch (info->item.subtype) {
        case 4:
            idx = info->item.properties;
            pos.x = item->objgrp.attn_pos[0];
            pos.y = item->objgrp.attn_pos[1];
            pos.z = item->objgrp.attn_pos[2];
            pos2.x = p->col_pos[0];
            pos2.y = p->col_pos[1];
            pos2.z = p->col_pos[2];
            start_magic(0.8f, p->index, (f32 *)&pos, idx, 0);
            NewHelp(0xE, p->index, &pos2);
            DeleteItem(item, 1);
            break;
        }
        break;
    }
}


void ModifyDamage(f32 *pDamage, u32 *pFlags, s32 resist, f32 armor) {
    f32 damage;
    f32 resistScale;
    f32 neutralScale;
    f32 weakScale;
    s32 targetFlags;

    damage = *pDamage;
    targetFlags = *pFlags;
    if (resist & 0x100000) {
        if (damage > 1.0) {
            *pDamage = 0.1 * -damage;
            return;
        }
        *pDamage = 0.0f;
        return;
    }
    if ((resist & 0x10000) || ((resist & 0x1000) && (targetFlags & 0x200)) || ((resist & 0x2000) && (targetFlags & 0x800))) {
        *pDamage = 0.0f;
        return;
    }
    if (gBossType >= 0) {
        resistScale = 0.75f;
        neutralScale = 1.25f;
        weakScale = 1.5f;
    } else {
        resistScale = 0.5f;
        neutralScale = 1.5f;
        weakScale = 2.0f;
    }
    if (resist & 0x40000) {
        *pFlags &= 0xFFFEFE8F;
    }
    if ((resist & 0x10) && (targetFlags & 0x200)) {
        damage *= resistScale;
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
            if (resist & 1) {
                damage *= resistScale;
            } else if (resist & 0x100) {
                damage = 0.0f;
            } else if ((resist & 2) || (resist & 0x200)) {
                damage *= weakScale;
            } else {
                damage *= neutralScale;
            }
            break;
        case 2:
            if (resist & 2) {
                damage *= resistScale;
            } else if (resist & 0x200) {
                damage = 0.0f;
            } else if ((resist & 1) || (resist & 0x100)) {
                damage *= weakScale;
            } else {
                damage *= neutralScale;
            }
            break;
        case 3:
            if (resist & 4) {
                damage *= resistScale;
            } else if (resist & 0x400) {
                damage = 0.0f;
            } else if ((resist & 8) || (resist & 0x800)) {
                damage *= weakScale;
            } else {
                damage *= neutralScale;
            }
            break;
        case 4:
            if (resist & 8) {
                damage *= resistScale;
            } else if (resist & 0x800) {
                damage = 0.0f;
            } else if ((resist & 4) || (resist & 0x400)) {
                damage *= weakScale;
            } else {
                damage *= neutralScale;
            }
            break;
        }
    }
    *pDamage = damage;
}

s32 DamageColor(s32 flags) {
    s32 damageClass;

    damageClass = flags & 0xF;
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


s32 MissileCollideEnemy(f32 r, f32 *from, f32 *to, f32 *hitpos, s32 owner, s32 checkHitTime, s32 start) {
    f32 dx, dy, dz;
    f32 dxz2, dy2;
    s32 i;
    Enemy *p;
    f32 ex, ez;
    f32 sz[2];
    f32 h;

    dz = to[2] - from[2];
    dx = to[0] - from[0];
    dy = to[1] - from[1];
    dxz2 = dx * dx + dz * dz;
    dy2 = dy * dy;
    for (i = start; i < 25; i++) {
        p = &enemies[i];
        if (p->state != 1 && p->state != 6) {
            continue;
        }
        if (checkHitTime != 0 && gGameTime < p->fxhittime[owner]) {
            continue;
        }
        sz[0] = r + p->rad;
        sz[1] = r + p->hht;
        h = sz[1];
        ex = p->objgrp.coll_pos[0] - to[0];
        ez = p->objgrp.coll_pos[2] - to[2];
        if (ex * ex + ez * ez > sz[0] * sz[0] + dxz2) {
            continue;
        }
        if (p->objgrp.coll_pos[1] - to[1] > dy2 + sz[1]) {
            continue;
        }
        if (LineCylinderCollide(p->objgrp.coll_pos, sz[0], h, from, to, hitpos, 0) != 0) {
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

Player *MissileCollidePlayer(f32 r, f32 *from, f32 *to, f32 *hitpos) {
    s32 i;
    u8 *base = (u8 *)gPlayers;

    for (i = 0; i < 4; i++) {
        Player *p = (Player *)(base + i * sizeof(Player));
        if (p->state == 1 && LineHitsPlayer(p, from, to, hitpos, r) != 0) {
            return p;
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

s32 LineCylinderCollide(f32 *pos, f32 radius, f32 height, f32 *a, f32 *b, f32 *out, s32 check) {
    f32 hit[3];
    f32 d[3];
    f32 e[3];
    f32 lenA;
    f32 lenB;
    f32 horiz;
    f32 vert;

    if (PointLineColl(pos, a, b, hit) > radius + height) {
        return 0;
    }
    d[0] = hit[0] - pos[0];
    d[1] = hit[1] - pos[1];
    d[2] = hit[2] - pos[2];
    horiz = fqdist(d[0], d[2]);
    vert = fabs_inline(d[1]);
    if (horiz > radius || vert > height) {
        return 0;
    }
    if (check) {
        d[0] = pos[0] - a[0];
        d[1] = 0.0f;
        d[2] = pos[2] - a[2];
        lenA = NormalVector2D(d);
        if (lenA <= radius) {
            e[0] = b[0] - a[0];
            e[1] = 0.0f;
            e[2] = b[2] - a[2];
            lenB = NormalVector2D(e);
            if (lenA < 0.001) {
                if (lenB < 0.001) {
                    if (out != NULL) {
                        out[0] = hit[0];
                        out[1] = hit[1];
                        out[2] = hit[2];
                    }
                    return 1;
                }
                return 0;
            }
            if (e[0] * d[0] + e[2] * d[2] < -0.01) {
                return 0;
            }
        }
    }
    if (out != NULL) {
        out[0] = hit[0];
        out[1] = hit[1];
        out[2] = hit[2];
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

s32 EnemyStartMissile(Enemy *obj, f32 *target, f32 *pos, s32 kind) {
    f32 dir[3];
    f32 start[3];
    f32 end[3];
    f32 unit[3];
    MissileInfo *def = &EnemyMissileInfo[obj->type][kind];
    void *handle = EnemyMissileTree[obj->type][kind];
    s32 shot;
    u32 flags;
    u32 mode = 0;
    f32 speed;
    f32 inv;
    f32 height;
    f32 scale;

    if (handle == NULL) {
        ErrorPrintf("ENEMY %d HAS NO MISSILE TYPE %d", obj->type, kind);
        return 0;
    }
    speed = def->speed * gCurLevel->ene_mspeed;
    inv = 1.0 / speed;
    dir[0] = target[0] - pos[0];
    dir[1] = target[1] - pos[1];
    dir[2] = target[2] - pos[2];
    if (kind == 2) {
        NormalVector(dir);
    } else {
        f32 drop;

        if (kind == 1) {
            drop = -5.5f;
        } else {
            drop = -3.5f;
        }
        drop += gCurLevel->ene_macc * (-2.5 + Random(5.0f));
        CalcTargetDirCopy(dir, speed, inv, def->weight, drop);
    }
    if (dir[1] < 0.0) {
        dir[1] = 0.0f;
    }
    unit[0] = dir[0];
    unit[1] = dir[1];
    unit[2] = dir[2];
    NormalVector2D(unit);
    if (unit[0] * obj->objgrp.worldmat[2][0] + unit[2] * obj->objgrp.worldmat[2][2] < 0.707) {
        return 0;
    }
    flags = obj->atts.damagetype;
    start[0] = pos[0];
    start[1] = pos[1];
    start[2] = pos[2];
    if (kind == 2) {
        height = 0.0f;
    } else {
        height = 2.5f;
    }
    switch (obj->type) {
    case 4:
        if (kind == 0) {
            height = 1.5f;
        }
        break;
    case 13:
        if (kind == 0) {
            height = 1.0f;
        }
        break;
    case 7:
    case 24:
        if (kind == 2) {
            height = 1.5f;
        }
        break;
    case 14:
        if (kind == 2) {
            height = 1.0f;
        } else if (kind == 0) {
            height = 1.5f;
        }
        break;
    case 17:
        height = 2.0f;
        start[0] += 2.0 * dir[0];
        start[2] += 2.0 * dir[2];
        break;
    case 23:
        if (kind == 0) {
            height = 0.0f;
        } else if (kind == 1) {
            height = 0.0f;
            start[0] -= 2.5 * dir[0];
            start[2] -= 2.5 * dir[2];
        }
        break;
    case 27:
        height = 0.0f;
        mode |= 0x8000000;
        flags |= 0x100000;
        break;
    }
    start[1] += height;
    end[0] = 3.0 * dir[0] + start[0];
    end[1] = 3.0 * dir[1] + start[1];
    end[2] = 3.0 * dir[2] + start[2];
    if (WeaponWallCollide(def->collisionRadius, start, end, 0) != NULL) {
        return 0;
    }
    if (WeaponItemCollide(def->collisionRadius, start, end, 0, 0, -1) != NULL) {
        return 0;
    }
    scale = def->damage;
    if (shrink_scale < 1.0) {
        scale *= 0.5;
    }
    if (kind == 0) {
        flags |= 0x20000;
    }
    if (kind == 2) {
        flags |= 0x40000;
    }
    shot = StartMissile(0, end, dir, flags, def, handle, 0, mode, speed, scale);
    if (shrink_scale < 1.0) {
        ScaleFX(shot, shrink_scale, shrink_scale, shrink_scale);
    }
    if (kind == 1) {
        SfxSetLight(shot, shot_light_color, 5.0f);
    }
    return 1;
}

typedef struct { f32 x, y, z; } Vec3f_PlayerMissile;

s32 PlayerStartMissile(Player *o, f32 *dir, s32 flags, s32 mode, f32 fa, f32 fb) {
    u8 unused1[4];
    Vec3f_PlayerMissile a, b, c, e;
    Vec3f_PlayerMissile hitPos;
    MissileTreeInfo *snd = &PlayerMissileTreeInfo[o->index];
    s32 hitSound = snd->throwFlags;
    u8 *data = (u8 *)combat_data_start;
    s32 sub = flags & 0xF;
    s32 var24 = 0;
    s32 special = 0;
    void *sound;
    MissileInfo *cfg;
    s32 i;
    s32 shot;
    f32 power, weight, invWeight;

    if (o->flags & 0x8000) {
        cfg = (MissileInfo *)(data + 0x1320);
        special = 1;
    } else if (o->flags & 0x4000) {
        cfg = (MissileInfo *)(data + 0x1350);
        special = 1;
    } else if ((flags & 0x100000) && !(flags & 0x2000000)) {
        cfg = (MissileInfo *)(data + 0x12F0);
        special = 1;
    } else {
        cfg = &((MissileInfo *)(data + 0x170))[o->char_type];
    }
    power = o->stat_missile_dmg * fb;
    if (o->flags & 0x400) {
        MulVecMat3((f32 *)(data + 0x13B0), (f32 *)&a, o->mat);
    } else if (mode == 1) {
        MulVecMat3((f32 *)(((u8 *)gPlyrData[o->index]) + 0x5C), (f32 *)&a, o->mat);
    } else if (mode == 2) {
        MulVecMat3((f32 *)(((u8 *)gPlyrData[o->index]) + 0x158), (f32 *)&a, o->mat);
    } else {
        a.x = 0.0f;
        a.y = 0.0f;
        a.z = 0.0f;
    }
    a.x = o->effectpos[0] + a.x;
    a.y = o->effectpos[1] + a.y;
    a.z = o->effectpos[2] + a.z;
    b.x = -3.0 * dir[0] + a.x;
    b.y = -3.0 * dir[1] + a.y;
    b.z = -3.0 * dir[2] + a.z;
    c.x = 2.0 * dir[0] + a.x;
    c.y = 2.0 * dir[1] + a.y;
    c.z = 2.0 * dir[2] + a.z;
    if (!(flags & 0x100000) && WeaponWallCollide(cfg->collisionRadius, (f32 *)&b, (f32 *)&c, (f32 *)&hitPos)) {
        if (flags & 0x200000) {
            c.x = b.x;
            c.y = b.y;
            c.z = b.z;
        } else {
            AddWallHitCol((f32 *)&hitPos, flags);
            return -1;
        }
    }
    {
        void *hit = WeaponItemCollide(cfg->collisionRadius, (f32 *)&b, (f32 *)&c, (f32 *)&hitPos, 0, o->index);
        if (hit != 0) {
            f32 r = DamageItem(hit, power, flags, o->index);
            if (r >= 0.0) {
                shot = (0.0 == r) ? 1 : 0;
                PlayerDamagedItem(o, hit, shot);
                AddItemHitCol((f32 *)&hitPos, flags, shot);
            } else {
                AddWallHitCol((f32 *)&hitPos, flags);
            }
            if (!(flags & 0x100000)) {
                return -1;
            }
        }
    }
    weight = (o->stat_missile_spd < 1.0) ? 1.0 : (o->stat_missile_spd > 100.0) ? 100.0 : o->stat_missile_spd;
    invWeight = 1.0 / weight;
    if (!(flags & 0x100000) && fa > 0.0) {
        f32 grav, len, inv, t;
        f32 yoff = -0.5f;
        dir[0] *= fa;
        dir[1] *= fa;
        dir[2] *= fa;
        grav = cfg->weight;
        len = fqdist(dir[0], dir[2]);
        inv = (len > 0.001) ? 1.0 / len : 1.0;
        t = len * invWeight;
        dir[0] *= inv;
        dir[2] *= inv;
        dir[1] = invWeight * (0.5 * grav * t + (dir[1] + yoff) * (weight * inv));
    }
    if (o->flags & 0x8000) {
        sound = BossElecTree;
        var24 |= 0x10000;
    } else if (o->flags & 0x4000) {
        sound = BossAcidTree;
        var24 |= 0x10000;
    } else if (o->flags & 0x400) {
        sound = FamiliarSpit[4];
        var24 |= 0x10000;
    } else if ((flags & 0x100000) && !(flags & 0x2000000)) {
        sound = BallistaTree;
    } else {
        sound = snd->throwHeader;
    }
    for (i = 0; i < 5; i++) {
        MissileSpread cosTbl = spread_cos;
        MissileSpread sinTbl = spread_sin;
        Vec3f_PlayerMissile unused3;
        if (i > 0 && !(flags & 0x480000)) {
            break;
        }
        if (i > 2 && !(flags & 0x400000)) {
            break;
        }
        e.y = dir[1];
        e.x = dir[0] * cosTbl.value[i] + dir[2] * sinTbl.value[i];
        e.z = -dir[0] * sinTbl.value[i] + dir[2] * cosTbl.value[i];
        if ((o->char_type == 2 || o->char_type == 6) && WeapThrowFx[o->index][sub] >= 0 && !special) {
            sound = EffectHeaders[0].atree;
        }
        shot = StartMissile(o->index + 1, (f32 *)&c, (f32 *)&e, flags, cfg, sound, i, var24, weight, power);
        if (shot >= 0) {
            if (!special) {
                s32 owner = WeapThrowFx[o->index][sub];
                if (owner >= 0) {
                    s32 f = 0x81880;
                    s32 n;
                    if (sub == 1) {
                        f |= 0x800000;
                    }
                    if ((o->char_type == 2 || o->char_type == 6) && !special && sub == 0) {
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
                        MBNodeSetParent(Effects[n].atree.root->obj, Effects[shot].atree.root->obj);
                    }
                }
            }
            if (shot >= 0) {
                f32 scale = 1.0f;
                if (hitSound != 0) {
                    MBTreeSetFlags(Effects[shot].node->child, hitSound, 2);
                }
                if (fb > 1.0) {
                    scale *= fb;
                }
                if (o->level >= 99) {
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

s32 StartMissile(s32 player, f32 *pos, f32 *dir, u32 flags, MissileInfo *def, void *tree, s32 spread, u32 mode, f32 scale, f32 damage) {
    f32 v[3];
    f32 speed;
    s32 type;
    s32 h;
    s32 big;
    s32 color;
    u32 alpha;
    f32 size;
    s32 x;

    speed = 3.0f;
    type = def->wallSound;
    if (flags & 0x480000) {
        speed = 2.0f;
        if (type == 5) {
            if (spread == 0) {
                if (flags & 0x400000) {
                    type = 7;
                } else {
                    type = 6;
                }
            } else {
                type = 0;
            }
        }
    }
    v[0] = dir[0] * scale;
    v[1] = dir[1] * scale;
    v[2] = dir[2] * scale;
    if (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < 0.001) {
        FatalError("ERROR: ZERO LENGTH MISSILE VEL", 0x800000);
    }
    if (player > 0) {
        if (GamePrefs.multiplayer == 1) {
            mode |= 0x200F;
        } else if (GamePrefs.multiplayer == 2) {
            mode |= 0xF;
        } else {
            mode |= 0x20E;
        }
        if (flags & 0x100000) {
            mode &= ~4;
        }
    } else {
        mode |= 0x1107;
    }
    if (0.0 == def->angularVelocity[0] && 0.0 == def->angularVelocity[1] && 0.0 == def->angularVelocity[2]) {
        mode |= 0x20000;
    }
    mode |= 0x1000000;
    h = StartFXTree(tree, pos, mode, 0x80000, speed);
    big = flags & 0x2000000;
    size = def->collisionRadius;
    if (big) {
        size *= 1.8;
    }
    SfxSetPhysics(h, v, def->angularVelocity, def->weight, size);
    SfxSetHit(h, def->hitEffect, def->hitSound, type);
    SfxSetDamage(h, flags | def->damageType, player, damage, def->hitRadius, 0.0f);
    if (big) {
        ScaleFX(h, 1.8f, 1.8f, 1.8f);
    }
    if (player > 0) {
        x = WeaponStreakTex;
        if ((flags & 0x100000) && !big) {
            color = 0xFFFFFF;
            alpha = 0x40;
        } else {
            color = class_color[gPlayers[player - 1].class_id];
            alpha = class_color_alpha[gPlayers[player - 1].char_type];
            if (big) {
                alpha += 0x40;
                if (alpha >= 0xFF) {
                    alpha = 0xFF;
                }
            }
        }
        SfxSetStreak(h, x, color, alpha, 0.0f, *(f32 *)(((u8 *)gPlyrData[player - 1]) + 0x17C));
    }
    return h;
}



static inline f32 safe_inv(f32 len) {
    f32 inv;

    inv = (len > 0.001) ? 1.0 / len : 1.0;
    return inv;
}

void CalcTargetDir(f32 *v, f32 a, f32 b, f32 c, f32 d) {
    f32 len;
    f32 scale;

    len = fqdist(v[0], v[2]);
    scale = safe_inv(len);
    v[0] *= scale;
    v[2] *= scale;
    v[1] = b * (0.5 * c * (len * b) + (v[1] + d) * (a * scale));
}


void InitEnemyMissiles(s32 type) {
    char buf[32];
    s32 i;
    char *p;
    for (i = 0; i < 3; i++) {
        if (enemy_anim[type] != 0) {
            sprintf(buf, "%s_%s", EnemyTypeDesc(type), EnemyMissileDesc[i]);
            p = buf;
            while (*p != 0) {
                *p = toupper(*p);
                p++;
            }
            EnemyMissileTree[type][i] = AtreeMatch((atreelist *)(((u8 **)enemy_anim)[type]), buf, 0);
        } else {
            EnemyMissileTree[type][i] = 0;
        }
    }
}

void InitPlayerMissiles(void* player)
{
    u8* data = (u8*)combat_data_start;
    s32 idx = ((Player *)player)->index;
    s32 charType = ((Player *)player)->character;
    s32 throwLevel = ((Player *)player)->level / 10;
    MissileDescription* desc = (MissileDescription*)(data + 0x30) + charType;
    char* charName = desc->throwDescription;
    void* powerupWad;
    s32 missing = 0;
    void* weaponWad;
    char buf[32];
    s32 i;

    weaponWad = player_model_slots[idx].sfx_buf;
    powerupWad = player_model_slots[idx].anim_buf;
    if (desc->throwLevel[throwLevel] == '0') {
        sprintf(buf, "%s_THROW0", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch((atreelist *)powerupWad, buf, 0);
    } else {
        sprintf(buf, "%s_THROW%c", charName, desc->throwLevel[throwLevel]);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch((atreelist *)weaponWad, buf, 0);
    }
    if (PlayerMissileTreeInfo[idx].throwHeader == 0) {
        sprintf(buf, "%s_THROW1", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch((atreelist *)powerupWad, buf, 0);
    }
    if (PlayerMissileTreeInfo[idx].throwHeader == 0) {
        ErrorPrintf("Player Missile not found: %s", buf);
        missing = 1;
    }
    PlayerMissileTreeInfo[idx].throwFlags = ((MissileDescription*)(data + 0x30))[charType].flags;

    for (i = 0; i < 5; i++) {
        if (((char(*)[8])(data + 0x2F0))[i][0] != '\0') {
            sprintf(buf, "WEAP_HOLD_%s", ((char(*)[8])(data + 0x2F0))[i]);
            buf[15] = '\0';
            WeapHoldFxTree[idx][i] = AtreeMatch((atreelist *)weaponWad, buf, 1);
            sprintf(buf, "WEAP_TW_%c", ((char(*)[8])(data + 0x2F0))[i][0]);
            buf[15] = '\0';
            WeapThrowFx[idx][i] = InitCustomEffect(weaponWad, buf, 0, 0);
        } else {
            WeapHoldFxTree[idx][i] = 0;
            WeapThrowFx[idx][i] = -1;
        }
    }
    WeaponStreakTex = (s32)MBOX_FindTexture("WEP_STREAK", 0);
    BallistaTree = AtreeMatch((atreelist *)sWeaponsBuf, "SUPERARROW", 1);
    BossElecTree = AtreeMatch((atreelist *)sWeaponsBuf, "BOSSG_ELEC", 1);
    BossAcidTree = AtreeMatch((atreelist *)sWeaponsBuf, "BOSSG_ACID", 1);
    if (sPowerupsBuf != 0) {
        PhoenixTree = AtreeMatch((atreelist *)sPowerupsBuf, "PHOENIX", 1);
        WingsTree = AtreeMatch((atreelist *)sPowerupsBuf, "WINGS", 1);
        PojoTree = AtreeMatch((atreelist *)sPowerupsBuf, "POJO", 1);
        BreatheFireTree = AtreeMatch((atreelist *)sPowerupsBuf, "HEAD_BREATHEF", 1);
        BreatheElecTree = AtreeMatch((atreelist *)sPowerupsBuf, "HEAD_BREATHEE", 1);
        BreatheAcidTree = AtreeMatch((atreelist *)sPowerupsBuf, "HEAD_BREATHEA", 1);
    } else {
        PhoenixTree = 0;
        WingsTree = 0;
        PojoTree = 0;
        BreatheFireTree = 0;
        BreatheElecTree = 0;
        BreatheAcidTree = 0;
    }
    FireShieldTree = AtreeMatch((atreelist *)sWeaponsBuf, "FW_SHLD_ACTIVE", 1);
    FamiliarTree[idx][0] = AtreeMatch((atreelist *)weaponWad, "FAMILIAR1", 1);
    FamiliarTree[idx][1] = AtreeMatch((atreelist *)weaponWad, "FAMILIAR2", 1);
    FamiliarSpit[idx] = AtreeMatch((atreelist *)weaponWad, "FAMILIAR_SPIT", 1);
    FamiliarSpit[4] = AtreeMatch((atreelist *)sWeaponsBuf, "PHOENIX_FBALL", 1);
    if (missing) {
        FatalError("InitPlayerMissiles failed.", 0x800000);
    }
}


extern void* memset(void* dst, int val, u32 n);
void ResetPlayerMissiles(void) {
    memset(PlayerMissileTreeInfo, 0, 0x20);
}
