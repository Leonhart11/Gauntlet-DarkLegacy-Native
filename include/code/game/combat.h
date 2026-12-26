#ifndef CODE_GAME_COMBAT_H
#define CODE_GAME_COMBAT_H

#include "types.h"
#include "code/game/player.h"

struct Enemy;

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

/* missile tables and trees */
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern MissileDescription PlayerMissileDesc[16];
extern MissileTreeInfo PlayerMissileTreeInfo[MAX_PLAYERS];
extern char DmgTypeDesc[5][8];
extern char EnemyMissileDesc[3][8];
extern f32 wizlight_color[12];
extern f32 pojo_offset[3];
extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[MAX_PLAYERS][5];
extern void *WeapHoldFxTree[MAX_PLAYERS][5];
extern void *FamiliarSpit[MAX_PLAYERS + 1];
extern void *FamiliarTree[MAX_PLAYERS][2];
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
extern u32 streak_color[MAX_PLAYERS];
extern u32 streak_alpha[8];

void InitPlayerMissiles(void *pp);
void ResetPlayerMissiles(void);
void InitEnemyMissiles(s32 type);
s32 StartMissile(s32 idx, f32 *pos, f32 *dir, u32 type, MissileInfo *minfo, void *mtree,
                 s32 count, u32 fxflags, f32 speed, f32 damage);
s32 PlayerStartMissile(Player *pp, f32 *dir, s32 dmgtype, s32 offsetflag, f32 attdist, f32 power);
#ifdef PLATFORM_PC
extern s32 pc_throw_target;
#endif
s32 EnemyStartMissile(struct Enemy *ep, f32 *target, f32 *startpos, s32 mtype);
void CalcTargetDir(f32 *dvec, f32 speed, f32 invspeed, f32 weight, f32 deltay);

/* hits and damage */
s32 LineCylinderCollide(f32 *ppos, f32 rad, f32 hheight, f32 *startp, f32 *endp, f32 *resp, s32 towards);
s32 MissileCollideEnemy(f32 weaprad, f32 *startp, f32 *endp, f32 *resp, s32 owner, s32 check, s32 first);
Player *MissileCollidePlayer(f32 weaprad, f32 *startp, f32 *endp, f32 *resp);
void PlayerDamagedEnemy(Player *pp, struct Enemy *ep, s32 e_oldstate, s32 kill,
                        s32 close);
void PlayerDamagedItem(Player *pp, struct item *ip, s32 kill);
void ModifyDamage(f32 *dmgp, u32 *typep, s32 armortype, f32 armor);
s32 DamageColor(s32 dmgtype);

#ifdef __cplusplus
}
#endif

#endif
