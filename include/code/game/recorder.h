#ifndef CODE_GAME_RECORDER_H
#define CODE_GAME_RECORDER_H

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
extern s32 numwobjbak;
extern s32 numitembak;
extern s32 CurDemoIdx;
extern s32 NumDemos;
extern s32 recorded_wave;
extern s32 secret_leader[2];

void LoadAllRecords(void);
void SaveAllRecords(void);
void CountNumDemos(void);
void LoadStage(void);
void SaveStage(s32 exitidx, s32 player, f32* pos, u32 unused);

#ifdef __cplusplus
}
#endif

#endif
