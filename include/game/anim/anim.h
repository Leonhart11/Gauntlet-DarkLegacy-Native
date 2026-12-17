#ifndef GAME_ANIM_ANIM_H
#define GAME_ANIM_ANIM_H

#include "types.h"
#include "game/atree.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 AnimTimeScale;

s32 InitAnim(f32 transtime, animinfo* info, s32 seq, s32 transframe, s32 active);
s32 CalcAnimInfo(animinfo* info);
void AnimInit(void);
void InitAnimInfo(animinfo* info, u8 flags);
int* SetupAnimHeader(int* hdr, int* dst);
s32 AnimDone(animinfo* info);
u32 AnimateTree(f32 time, animinfo* info, s32 nextseq, s32 frame, s32 interrupt);
s32 AnimateTreeFrame(f32 time, animinfo* info, s32 seq, s32 lo, s32 hi);
u32 DoAnimation(int* node, animinfo* info, f32* outmtx, s32* outrot,
                f32* posoff);
s32 CalcAnimation(register u8* data, register u8* tdata, u32* anim,
                  register animinfo* info, u32 type, s32 count);

#ifdef __cplusplus
}
#endif

#endif
