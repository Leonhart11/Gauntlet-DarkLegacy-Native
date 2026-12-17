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
void BossActivate(Critter *c, s32 startMusic);
void BossDying(void);
void BossDeath(void);
void BossGenerateEnemy(f32 (*mat)[4]);
void BossSpewCoins(f32 *p, f32 *pos, f32 t);
s32 StartSpewItem(s32 a, s32 b, char *name, s32 d, s32 e, f32 *p, f32 *q, f32 f);
void ProcessSpewItems(void);

void HealthMeterInit(void);
s32 HealthMeterStart(char *name, s32 n, s32 size, s32 bordl, s32 bordr, s32 flag, f32 f);
void HealthMeterUpdate(s32 i, f32 target);

#ifdef __cplusplus
}
#endif

#endif
