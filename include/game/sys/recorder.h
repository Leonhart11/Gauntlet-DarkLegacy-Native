#ifndef GAME_SYS_RECORDER_H
#define GAME_SYS_RECORDER_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 cam1;
extern s32 cam2;
extern s32 camc;
extern f32 yawbak;
extern f32 pitchbak;
extern s32 SupervisorModebak;
extern f32 HorzOffsetbak;
extern f32 VertOffsetbak;
extern s32 posbak_idx;
extern s32 sNumItemWobjsBak;
extern s32 sNumItemsBak;
extern s32 gSelMenuResetA;
extern s32 gSelMenuResetB;
extern s32 gRecordWorldLevel;
extern s32 gRecordArg[2];

void LoadStage(void);
void SaveStage(void);
void LoadAllRecords(void);
void SaveAllRecords(s32 excludedItem, s32 recordArg, f32* playerPos, u32 unused);

#ifdef __cplusplus
}
#endif

#endif
