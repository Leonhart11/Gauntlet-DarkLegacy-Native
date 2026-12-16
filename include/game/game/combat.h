#ifndef GAME_GAME_COMBAT_H
#define GAME_GAME_COMBAT_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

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

/* combat.c's views of the enemy and item records, pointer types here */
struct EnemyView_StartMissile;
struct EnemyView_PlayerDamagedEnemy;
struct ItemView_PlayerDamagedItem;

/* missile tables and trees */
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern MissileDescription PlayerMissileDesc[16];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern char DmgTypeDesc[5][8];
extern char EnemyMissileDesc[3][8];
extern f32 combat_data_start[12];
extern f32 missile_start_offset[3];
extern f32 shot_light_color[3];
extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void *WeapHoldFxTree[4][5];
extern void *FamiliarSpit[5];
extern void *FamiliarTree[4][2];
extern void *EnemyMissileTree[28][3];
extern void *BreatheElecTree;
extern void *BreatheAcidTree;
extern void *BreatheFireTree;
extern void *PojoTree;
extern void *WingsTree;
extern void *PhoenixTree;
extern void *FireShieldTree;
extern void *BossAcidTree;
extern void *BossElecTree;
extern void *BallistaTree;
extern s32 WeaponStreakTex;
extern u32 class_color[4];
extern u32 class_color_alpha[8];

void InitPlayerMissiles(void *player);
void ResetPlayerMissiles(void);
void InitEnemyMissiles(s32 arg0);
s32 StartMissile(s32 player, f32 *arg1, f32 *dir, u32 flags, MissileInfo *def, void *arg5,
                 s32 arg6, u32 mode, f32 scale, f32 arg9);
s32 PlayerStartMissile(Player *o, f32 *dir, s32 flags, s32 mode, f32 fa, f32 fb);
s32 EnemyStartMissile(struct EnemyView_StartMissile *obj, f32 *target, f32 *pos, s32 kind);
void CalcTargetDir(f32 *v, f32 a, f32 b, f32 c, f32 d);

/* hits and damage */
s32 LineCylinderCollide(f32 *pos, f32 radius, f32 height, f32 *a, f32 *b, f32 *out, s32 check);
s32 MissileCollideEnemy(f32 r, f32 *arg0, f32 *arg1, f32 *arg2, s32 arg3, s32 arg4, s32 arg5);
Player *MissileCollidePlayer(f32 arg3, f32 *arg0, f32 *arg1, f32 *arg2);
void PlayerDamagedEnemy(Player *arg0, struct EnemyView_PlayerDamagedEnemy *arg1, s32 arg2, s32 arg3,
                        s32 arg4);
void PlayerDamagedItem(Player *arg0, struct ItemView_PlayerDamagedItem *arg1, s32 arg2);
void ModifyDamage(f32 *arg0, u32 *arg1, s32 arg2, f32 farg0);
s32 DamageColor(s32 arg0);

#ifdef __cplusplus
}
#endif

#endif
