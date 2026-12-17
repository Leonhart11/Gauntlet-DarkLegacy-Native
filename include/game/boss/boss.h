#ifndef GAME_BOSS_BOSS_H
#define GAME_BOSS_BOSS_H

#include "types.h"
#include "game/enemy/critter.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Boss state, spew items and the boss health meter (BOSS.OBJ). */
extern Critter *BossCritInst;
extern s32 gBossType;
extern s32 BossActive;
extern s32 BossIsDying;
extern s32 BossIsDead;
extern f32 BossStartPos[3];
extern s32 BossKeySfx;
extern s32 BossIndex;
extern s32 gBoss3A4;
extern s32 NumSpewItems;
extern f32 genang[2];
extern s32 HealthMeterNum;
extern s32 HealthMeterX;
extern s32 HealthMeterNextX;
extern s32 HealthMeterY;

void BossInit(void);
void AddBoss(f32 (*mat)[4]);
void BossActivate(Critter *critter, s32 aud);
void BossDying(void);
void BossDeath(void);
void BossGenerateEnemy(f32 (*mat)[4]);
void BossSpewCoins(f32 *pos, f32 *vel, f32 yawrange);
s32 StartSpewItem(s32 type, s32 subtype, char *desc, s32 value, s32 prop, f32 *pos, f32 *vel, f32 time);
void ProcessSpewItems(void);

void HealthMeterInit(void);
s32 HealthMeterStart(char *desc, s32 npieces, s32 width, s32 xl, s32 xr, s32 bg, f32 maxhealth);
void HealthMeterUpdate(s32 idx, f32 health);

#ifdef __cplusplus
}
#endif

#endif
