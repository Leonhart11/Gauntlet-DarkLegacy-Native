/* game/game/combat.c: 0x8002f2d4-0x8003104c, merged from 13 single-function units. */
#include "types.h"

#include "game/player.h"

#pragma readonly_strings on

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif
#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))

/* Missile description: EnemyMissileInfo[type][kind] / PlayerMissileInfo[] row, 0x30 bytes. */
typedef struct MissileInfo {
    u32 damageType;
    f32 damage;
    f32 speed;
    f32 collisionRadius;
    f32 hitRadius;
    f32 angularVelocity[3];
    f32 weight;
    s32 hitEffect;
    s32 hitSound;
    s32 wallSound;
} MissileInfo;

typedef struct MissileTreeInfo {
    void* throwHeader;
    u32 throwFlags;
} MissileTreeInfo;

typedef struct MissileDescription {
    char throwDescription[4];
    char throwLevel[11];
    u8 _pad0F;
    u32 flags;
} MissileDescription;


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

extern Player gPlayers[4];
extern u8 *gPlyrData[];
extern s32 gBossType;
extern void *sWeaponsBuf, *sPowerupsBuf;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[34];
extern s32 ene_exp_kill_alt[34];
extern s32 ene_exp_hit[34];
extern s32 ene_exp_kill[34];


int msgPost(s32, s32, void *);
s32 AddExp(s32, s32, s32);
void start_magic(s32 player, f32 *position, u32 flags, s32 mode, f32 scale);
void DeleteItem(void *, s32);
s32 LineCylinderCollide(f32 *pos, f32 *a, f32 *b, f32 *out, s32 check, f32 radius, f32 height);
f32 PointLineColl(f32 *pos, f32 *a, f32 *b, f32 *out);
f32 fqdist(f32, f32);
f32 NormalVector(f32 *v);
f32 NormalVector2D(f32 *v);
f32 Random(f32);
void ErrorPrintf(const char *, ...);
void FatalError(char *, s32);
void *AtreeMatch(void *tree, char *name, s32 required);
void *EnemyTypeDesc(s32 id);
s32 sprintf(char *, const char *, ...);
s32 toupper(s32 c);
void *WeaponWallCollide(f32 *a, f32 *b, f32 *out, f32 radius);
void *WeaponItemCollide(f32 radius, f32 *a, f32 *b, f32 *hit, s32 x, s32 owner);
s32 StartMissile(s32 owner, f32 *position, f32 *velocity, u32 damageType, MissileInfo *desc,
                 void *missileTree, s32 variant, u32 extraFlags, f32 scale, f32 damageMag);
void ScaleFX(s32, f32, f32, f32);
void SfxSetLight(s32, void *, f32);
s32 StartFXTree(void *tree, f32 *pos, u32 mode, s32 flags, f32 scale);
void SfxSetPhysics(s32, f32 *, f32 *, f32, f32);
void SfxSetHit(s32, s32, s32, s32);
void SfxSetDamage(s32, u32, s32, f32, f32, f32);
void SfxSetStreak(s32, s32, s32, u32, f32, f32);
f32 DamageItem(void *item, u32 flags, s32 idx, f32 d);
void AddWallHitCol(f32 *pos, u32 flags);
void AddItemHitCol(f32 *pos, u32 idx, s32 which);
s32 StartFXSub(s32 effect, f32 *position, u32 flagsA, u32 flagsB, f32 scale);
s32 DeleteEffect(s32, s32);
void MBTreeSetFlags(void *, u32, s32);
void MBNodeSetParent(void *, void *);
void MulVecMat3(const f32 *vector, f32 *out, const f32 *matrix);
void *MBOX_FindTexture(char *name, void *arg);
s32 InitCustomEffect(void *tree, char *name, s32 zmod, s32 arg);
/* ===== auto/text_8002F2D4.c ===== */
#pragma push
#pragma exceptions on

typedef struct EnemyView_PlayerDamagedEnemy {
    s32 type;
    u8 pad4[0x2D8 - 0x4];
    s16 birth_style;
} EnemyView_PlayerDamagedEnemy;

#pragma optimize_for_size on
void PlayerDamagedEnemy(Player *arg0, EnemyView_PlayerDamagedEnemy *arg1, s32 arg2, s32 arg3, s32 arg4) {
    s32 idx;

    if (arg1->type == gBossType && gBossActive == 0) {
        return;
    }
    if (arg2 != 1 && arg2 != 6) {
        return;
    }
    if (arg3 > 0 && arg1->birth_style == 0) {
        if (++arg0->hit_streak >= 10 && gBossType < 0) {
            msgPost(0x16, arg0->index, arg0->col_pos);
        }
    }
    idx = arg1->type;
    if (idx == -2) {
        idx = 1;
    } else if (idx == -3) {
        idx = 2;
    } else if (idx < 0) {
        idx = 0;
    }
    if (arg4 != 0) {
        if (arg3 != 0) {
            AddExp(arg0->index, ene_exp_hit_alt[idx], 1);
        } else {
            AddExp(arg0->index, ene_exp_kill_alt[idx], 1);
        }
    } else {
        if (arg3 != 0) {
            AddExp(arg0->index, ene_exp_hit[idx], 0);
        } else {
            AddExp(arg0->index, ene_exp_kill[idx], 0);
        }
    }
}
#pragma pop

/* ===== auto/text_8002F44C.c ===== */
#pragma push
#pragma exceptions on

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

typedef struct ItemInfoView_PlayerDamagedItem {
    s32 type;
    s32 subtype;
    u8 pad8[0x3C - 0x8];
    s32 properties;
} ItemInfoView_PlayerDamagedItem;

typedef struct ItemView_PlayerDamagedItem {
    ItemInfoView_PlayerDamagedItem *info;
    u8 pad4[0x44 - 0x4];
    Vec3f attn_pos;
    u8 pad50[0xC6 - 0x50];
    s16 activetime;
    u8 padC8[0xDC - 0xC8];
    s16 unkDC;
} ItemView_PlayerDamagedItem;


#pragma optimize_for_size on
void PlayerDamagedItem(Player *arg0, ItemView_PlayerDamagedItem *arg1, s32 arg2) {
    ItemInfoView_PlayerDamagedItem *info = arg1->info;
    s32 idx;
    Vec3f pos;
    Vec3f pos2;

    switch (info->type) {
    case 3:
        if (arg2 != 0) {
            arg0->hit_streak = 0;
        }
        if (arg2 != 0) {
            arg0->save.stats[arg0->character].generators_destroyed++;
        }
        idx = arg1->unkDC;
        if (idx == -2) {
            idx = 1;
        } else if (idx == -3) {
            idx = 2;
        } else if (idx < 0) {
            idx = 0;
        }
        if (arg2 != 0) {
            AddExp(arg0->index, ene_exp_hit[idx] * 5, 0);
        } else {
            AddExp(arg0->index, ene_exp_kill[idx] * 5, 0);
        }
        break;
    case 1:
        if (arg1->activetime > 0) {
            break;
        }
        switch (info->subtype) {
        case 4:
            idx = info->properties;
            pos.x = arg1->attn_pos.x;
            pos.y = arg1->attn_pos.y;
            pos.z = arg1->attn_pos.z;
            pos2.x = arg0->col_pos[0];
            pos2.y = arg0->col_pos[1];
            pos2.z = arg0->col_pos[2];
            start_magic(arg0->index, (f32 *)&pos, idx, 0, 0.8f);
            msgPost(0xE, arg0->index, &pos2);
            DeleteItem(arg1, 1);
            break;
        }
        break;
    }
}
#pragma pop

/* ===== auto/text_8002F5D8.c ===== */
#pragma push
/* Functions from 0x8002F5D8 to 0x8002F86C, found by decomp-toolkit. */
#include "common.h"

void ModifyDamage(f32 *arg0, s32 *arg1, s32 arg2, f32 farg0) {
    extern s32 gBossType;
    f32 var_f2;
    f32 var_f3;
    f32 var_f4;
    f32 var_f5;
    s32 temp_r8;

    var_f2 = *arg0;
    temp_r8 = *arg1;
    if (arg2 & 0x100000) {
        if (var_f2 > 1.0) {
            *arg0 = 0.1 * -var_f2;
            return;
        }
        *arg0 = 0.0f;
        return;
    }
    if ((arg2 & 0x10000) || ((arg2 & 0x1000) && (temp_r8 & 0x200)) || ((arg2 & 0x2000) && (temp_r8 & 0x800))) {
        *arg0 = 0.0f;
        return;
    }
    if (gBossType >= 0) {
        var_f3 = 0.75f;
        var_f4 = 1.25f;
        var_f5 = 1.5f;
    } else {
        var_f3 = 0.5f;
        var_f4 = 1.5f;
        var_f5 = 2.0f;
    }
    if (arg2 & 0x40000) {
        *arg1 &= 0xFFFEFE8F;
    }
    if ((arg2 & 0x10) && (temp_r8 & 0x200)) {
        var_f2 *= var_f3;
    }
    if (!(temp_r8 & 0xA00)) {
        if (var_f2 >= 0.0f) {
            if (var_f2 <= farg0) {
                var_f2 = 0.0f;
            } else {
                var_f2 -= farg0;
            }
        } else {
            var_f2 = -var_f2;
        }
    }
    if (var_f2 > 0.0) {
        switch (temp_r8 & 0xF) {
        case 1:
            if (arg2 & 1) {
                var_f2 *= var_f3;
            } else if (arg2 & 0x100) {
                var_f2 = 0.0f;
            } else if ((arg2 & 2) || (arg2 & 0x200)) {
                var_f2 *= var_f5;
            } else {
                var_f2 *= var_f4;
            }
            break;
        case 2:
            if (arg2 & 2) {
                var_f2 *= var_f3;
            } else if (arg2 & 0x200) {
                var_f2 = 0.0f;
            } else if ((arg2 & 1) || (arg2 & 0x100)) {
                var_f2 *= var_f5;
            } else {
                var_f2 *= var_f4;
            }
            break;
        case 3:
            if (arg2 & 4) {
                var_f2 *= var_f3;
            } else if (arg2 & 0x400) {
                var_f2 = 0.0f;
            } else if ((arg2 & 8) || (arg2 & 0x800)) {
                var_f2 *= var_f5;
            } else {
                var_f2 *= var_f4;
            }
            break;
        case 4:
            if (arg2 & 8) {
                var_f2 *= var_f3;
            } else if (arg2 & 0x800) {
                var_f2 = 0.0f;
            } else if ((arg2 & 4) || (arg2 & 0x400)) {
                var_f2 *= var_f5;
            } else {
                var_f2 *= var_f4;
            }
            break;
        }
    }
    *arg0 = var_f2;
}

s32 DamageColor(s32 arg0) {
    s32 temp_r0;

    temp_r0 = arg0 & 0xF;
    switch (temp_r0) {                              /* irregular */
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
#pragma pop

/* ===== auto/text_8002F86C.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u8 pad0[0x54];
    f32 coll_pos[3];
    u8 pad60[0xB4 - 0x60];
    s32 state;
    u8 padB8[0x238 - 0xB8];
    f32 rad;
    f32 hht;
    u8 pad240[0x2B4 - 0x240];
    f32 fxhittime[4];
    u8 pad2C4[0x394 - 0x2C4];
} EnemyView_MissileCollide; /* size 0x394 */

extern u8 gEnemies[];
extern f32 gGameTime;
#pragma optimize_for_size on
s32 MissileCollideEnemy(f32 *arg0, f32 *arg1, f32 *arg2, s32 arg3, s32 arg4, s32 arg5, f32 r) {
    f32 dx, dy, dz;
    f32 dxz2, dy2;
    s32 i;
    EnemyView_MissileCollide *p;
    f32 ex, ez;
    f32 sz[2];
    f32 h;

    dz = arg1[2] - arg0[2];
    dx = arg1[0] - arg0[0];
    dy = arg1[1] - arg0[1];
    dxz2 = dx * dx + dz * dz;
    dy2 = dy * dy;
    for (i = arg5; i < 25; i++) {
        p = &((EnemyView_MissileCollide *)gEnemies)[i];
        if (p->state != 1 && p->state != 6) {
            continue;
        }
        if (arg4 != 0 && gGameTime < p->fxhittime[arg3]) {
            continue;
        }
        sz[0] = r + p->rad;
        sz[1] = r + p->hht;
        h = sz[1];
        ex = p->coll_pos[0] - arg1[0];
        ez = p->coll_pos[2] - arg1[2];
        if (ex * ex + ez * ez > sz[0] * sz[0] + dxz2) {
            continue;
        }
        if (p->coll_pos[1] - arg1[1] > dy2 + sz[1]) {
            continue;
        }
        if (LineCylinderCollide(p->coll_pos, arg0, arg1, arg2, 0, sz[0], h) != 0) {
            return i;
        }
    }
    return -1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8002F9C4.c ===== */
#pragma push
#pragma exceptions on

static inline s32 fn_8002F9C4_check(Player *p, f32 *arg0, f32 *arg1, f32 *arg2, f32 h) {
    f32 y = h + p->col_height;
    f32 x = h + p->col_radius;
    return LineCylinderCollide(p->effectpos, arg0, arg1, arg2, 0, x, y);
}

Player *MissileCollidePlayer(f32 *arg0, f32 *arg1, f32 *arg2, f32 arg3) {
    s32 i;
    u8 *base = (u8 *)gPlayers;

    for (i = 0; i < 4; i++) {
        Player *p = (Player *)(base + i * sizeof(Player));
        if (p->state == 1 && fn_8002F9C4_check(p, arg0, arg1, arg2, arg3) != 0) {
            return p;
        }
    }
    return NULL;
}
#pragma pop

/* ===== auto/text_8002FA70.c ===== */
#pragma push
#pragma exceptions on

static inline f32 fabs_inline(f32 x) {
    f32 r;
    *(u32 *)&x &= 0x7FFFFFFF;
    r = x;
    return r;
}

#pragma optimize_for_size on
s32 LineCylinderCollide(f32 *pos, f32 *a, f32 *b, f32 *out, s32 check, f32 radius, f32 height) {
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
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8002FC54.c ===== */
#pragma push
typedef struct {
    s32 type;
    u8 pad4[0x24 - 0x4];
    f32 facing[3];
    u8 pad30[0xC4 - 0x30];
    u32 flags;
} EnemyView_StartMissile;

typedef struct {
    u8 pad0[0xC4];
    f32 ene_mspeed;
    f32 ene_macc;
} LevelDataView_StartMissile;

extern LevelDataView_StartMissile *gCurLevel;
extern f32 shrink_scale;

#pragma exceptions on
#pragma optimize_for_size on
s32 EnemyStartMissile(EnemyView_StartMissile *obj, f32 *target, f32 *pos, s32 kind) {
    f32 dir[3];
    f32 start[3];
    f32 end[3];
    f32 unit[3];
    f32 tmp[3];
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
        f32 gravity;
        f32 drop = (kind == 1) ? -5.5f : -3.5f;
        f32 dist;
        f32 rdist;
        f32 time;

        drop += gCurLevel->ene_macc * (-2.5 + Random(5.0f));
        gravity = def->weight;
        dist = fqdist(dir[0], dir[2]);
        rdist = (dist > 0.001) ? 1.0 / dist : 1.0;
        time = dist * inv;
        dir[0] *= rdist;
        dir[2] *= rdist;
        dir[1] = inv * (0.5 * gravity * time + (dir[1] + drop) * (speed * rdist));
    }
    if (dir[1] < 0.0) {
        dir[1] = 0.0f;
    }
    unit[0] = dir[0];
    unit[1] = dir[1];
    unit[2] = dir[2];
    NormalVector2D(unit);
    if (unit[0] * obj->facing[0] + unit[2] * obj->facing[2] < 0.707) {
        return 0;
    }
    flags = obj->flags;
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
    if (WeaponWallCollide(start, end, 0, def->collisionRadius) != NULL) {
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
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800300E0.c ===== */
#pragma push
#pragma exceptions on
typedef struct { f32 x, y, z; } Vec3f_PlayerMissile;
typedef struct { u8 p0[0x78]; void *child; } MBObjectView_Combat;
typedef struct { u8 p0[0x14]; MBObjectView_Combat *node; void **atree_root; u8 p1C[0x4C]; f32 endtime; u8 p6C[0x7C]; s16 childfx; u8 pEA[6]; } EffectView_Combat;
extern EffectView_Combat Effects[];
extern void *EffectInfo[];
#pragma optimize_for_size reset

#pragma optimize_for_size on
#pragma optimize_for_size on
s32 PlayerStartMissile(Player *o, Vec3f_PlayerMissile *dir, s32 flags, s32 mode, f32 fa, f32 fb) {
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
        MulVecMat3((f32 *)(gPlyrData[o->index] + 0x5C), (f32 *)&a, o->mat);
    } else if (mode == 2) {
        MulVecMat3((f32 *)(gPlyrData[o->index] + 0x158), (f32 *)&a, o->mat);
    } else {
        a.x = 0.0f;
        a.y = 0.0f;
        a.z = 0.0f;
    }
    a.x = o->effectpos[0] + a.x;
    a.y = o->effectpos[1] + a.y;
    a.z = o->effectpos[2] + a.z;
    b.x = -3.0 * dir->x + a.x;
    b.y = -3.0 * dir->y + a.y;
    b.z = -3.0 * dir->z + a.z;
    c.x = 2.0 * dir->x + a.x;
    c.y = 2.0 * dir->y + a.y;
    c.z = 2.0 * dir->z + a.z;
    if (!(flags & 0x100000) && WeaponWallCollide((f32 *)&b, (f32 *)&c, (f32 *)&hitPos, cfg->collisionRadius)) {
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
            f32 r = DamageItem(hit, flags, o->index, power);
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
        dir->x *= fa;
        dir->y *= fa;
        dir->z *= fa;
        grav = cfg->weight;
        len = fqdist(dir->x, dir->z);
        inv = (len > 0.001) ? 1.0 / len : 1.0;
        t = len * invWeight;
        dir->x *= inv;
        dir->z *= inv;
        dir->y = invWeight * (0.5 * grav * t + (dir->y + yoff) * (weight * inv));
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
        e.y = dir->y;
        e.x = dir->x * cosTbl.value[i] + dir->z * sinTbl.value[i];
        e.z = -dir->x * sinTbl.value[i] + dir->z * cosTbl.value[i];
        if ((o->char_type == 2 || o->char_type == 6) && WeapThrowFx[o->index][sub] >= 0 && !special) {
            sound = EffectInfo[0];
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
                        MBNodeSetParent(*Effects[n].atree_root, *Effects[shot].atree_root);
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
#pragma pop

/* ===== auto/text_80030838.c ===== */
#pragma push
typedef struct {
    u8 pad0[4];
    s32 class_id;
    s32 char_type;
    u8 padC[0x335C - 0xC];
} PlayerView_StartMissile;

extern u8 optionsAudioAndPrefs30[];
#pragma optimize_for_size on
s32 StartMissile(s32 player, f32 *arg1, f32 *dir, u32 flags, MissileInfo *def, void *arg5, s32 arg6, u32 mode, f32 scale, f32 arg9) {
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
            if (arg6 == 0) {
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
        if (*(s32 *)(optionsAudioAndPrefs30 + 0x1C) == 1) {
            mode |= 0x200F;
        } else if (*(s32 *)(optionsAudioAndPrefs30 + 0x1C) == 2) {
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
    h = StartFXTree(arg5, arg1, mode, 0x80000, speed);
    big = flags & 0x2000000;
    size = def->collisionRadius;
    if (big) {
        size *= 1.8;
    }
    SfxSetPhysics(h, v, def->angularVelocity, def->weight, size);
    SfxSetHit(h, def->hitEffect, def->hitSound, type);
    SfxSetDamage(h, flags | def->damageType, player, arg9, def->hitRadius, 0.0f);
    if (big) {
        ScaleFX(h, 1.8f, 1.8f, 1.8f);
    }
    if (player > 0) {
        x = WeaponStreakTex;
        if ((flags & 0x100000) && !big) {
            color = 0xFFFFFF;
            alpha = 0x40;
        } else {
            color = class_color[((PlayerView_StartMissile *)gPlayers)[player - 1].class_id];
            alpha = class_color_alpha[((PlayerView_StartMissile *)gPlayers)[player - 1].char_type];
            if (big) {
                alpha += 0x40;
                if (alpha >= 0xFF) {
                    alpha = 0xFF;
                }
            }
        }
        SfxSetStreak(h, x, color, alpha, 0.0f, *(f32 *)(gPlyrData[player - 1] + 0x17C));
    }
    return h;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80030AE8.c ===== */
#pragma push
#pragma exceptions on

f32 fqdist(f32, f32);

static inline f32 safe_inv(f32 len) {
    f32 inv;

    inv = (len > 0.001) ? 1.0 / len : 1.0;
    return inv;
}

#pragma optimize_for_size on
void CalcTargetDir(f32 *v, f32 a, f32 b, f32 c, f32 d) {
    f32 len;
    f32 scale;

    len = fqdist(v[0], v[2]);
    scale = safe_inv(len);
    v[0] *= scale;
    v[2] *= scale;
    v[1] = b * (0.5 * c * (len * b) + (v[1] + d) * (a * scale));
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80030BA0.c ===== */
#pragma push
#pragma exceptions on
#pragma cplusplus on

extern "C" {
extern void *gWadAtreeHeaders[];
}

#pragma push
#pragma optimize_for_size on
extern "C" void InitEnemyMissiles(s32 arg0) {
    char buf[32];
    s32 i;
    char *p;
    for (i = 0; i < 3; i++) {
        if (gWadAtreeHeaders[arg0] != 0) {
            sprintf(buf, "%s_%s", EnemyTypeDesc(arg0), EnemyMissileDesc[i]);
            p = buf;
            while (*p != 0) {
                *p = toupper(*p);
                p++;
            }
            EnemyMissileTree[arg0][i] = AtreeMatch(gWadAtreeHeaders[arg0], buf, 0);
        } else {
            EnemyMissileTree[arg0][i] = 0;
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_80030C84.c ===== */
#pragma push
#pragma exceptions on
typedef struct CombatPlayerModelSlot {
    u8 _pad00[0x30];
    void* powerupWad;
    u8 _pad34[0x14];
    void* weaponWad;
} CombatPlayerModelSlot;

extern CombatPlayerModelSlot player_model_slots[4];

void InitPlayerMissiles(void* player)
{
    u8* data = (u8*)combat_data_start;
    s32 idx = PF(player, offsetof(Player, index), s32);
    s32 charType = PF(player, offsetof(Player, character), s32);
    s32 throwLevel = PF(player, offsetof(Player, level), s32) / 10;
    MissileDescription* desc = (MissileDescription*)(data + 0x30) + charType;
    char* charName = desc->throwDescription;
    void* powerupWad;
    s32 missing = 0;
    void* weaponWad;
    char buf[32];
    s32 i;

    weaponWad = player_model_slots[idx].weaponWad;
    powerupWad = player_model_slots[idx].powerupWad;
    if (desc->throwLevel[throwLevel] == '0') {
        sprintf(buf, "%s_THROW0", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(powerupWad, buf, 0);
    } else {
        sprintf(buf, "%s_THROW%c", charName, desc->throwLevel[throwLevel]);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(weaponWad, buf, 0);
    }
    if (PlayerMissileTreeInfo[idx].throwHeader == 0) {
        sprintf(buf, "%s_THROW1", charName);
        PlayerMissileTreeInfo[idx].throwHeader = AtreeMatch(powerupWad, buf, 0);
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
            WeapHoldFxTree[idx][i] = AtreeMatch(weaponWad, buf, 1);
            sprintf(buf, "WEAP_TW_%c", ((char(*)[8])(data + 0x2F0))[i][0]);
            buf[15] = '\0';
            WeapThrowFx[idx][i] = InitCustomEffect(weaponWad, buf, 0, 0);
        } else {
            WeapHoldFxTree[idx][i] = 0;
            WeapThrowFx[idx][i] = -1;
        }
    }
    WeaponStreakTex = (s32)MBOX_FindTexture("WEP_STREAK", 0);
    BallistaTree = AtreeMatch(sWeaponsBuf, "SUPERARROW", 1);
    BossElecTree = AtreeMatch(sWeaponsBuf, "BOSSG_ELEC", 1);
    BossAcidTree = AtreeMatch(sWeaponsBuf, "BOSSG_ACID", 1);
    if (sPowerupsBuf != 0) {
        PhoenixTree = AtreeMatch(sPowerupsBuf, "PHOENIX", 1);
        WingsTree = AtreeMatch(sPowerupsBuf, "WINGS", 1);
        PojoTree = AtreeMatch(sPowerupsBuf, "POJO", 1);
        BreatheFireTree = AtreeMatch(sPowerupsBuf, "HEAD_BREATHEF", 1);
        BreatheElecTree = AtreeMatch(sPowerupsBuf, "HEAD_BREATHEE", 1);
        BreatheAcidTree = AtreeMatch(sPowerupsBuf, "HEAD_BREATHEA", 1);
    } else {
        PhoenixTree = 0;
        WingsTree = 0;
        PojoTree = 0;
        BreatheFireTree = 0;
        BreatheElecTree = 0;
        BreatheAcidTree = 0;
    }
    FireShieldTree = AtreeMatch(sWeaponsBuf, "FW_SHLD_ACTIVE", 1);
    FamiliarTree[idx][0] = AtreeMatch(weaponWad, "FAMILIAR1", 1);
    FamiliarTree[idx][1] = AtreeMatch(weaponWad, "FAMILIAR2", 1);
    FamiliarSpit[idx] = AtreeMatch(weaponWad, "FAMILIAR_SPIT", 1);
    FamiliarSpit[4] = AtreeMatch(sWeaponsBuf, "PHOENIX_FBALL", 1);
    if (missing) {
        FatalError("InitPlayerMissiles failed.", 0x800000);
    }
}
#pragma pop

/* ===== auto/text_8003101C.c ===== */
#pragma push
#pragma exceptions on

extern void* memset(void* dst, int val, u32 n);
void ResetPlayerMissiles(void) {
    memset(PlayerMissileTreeInfo, 0, 0x20);
}
#pragma pop
