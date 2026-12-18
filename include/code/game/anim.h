#ifndef CODE_GAME_ANIM_H
#define CODE_GAME_ANIM_H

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
int* SetupAnimHeader(int* addr, int* newheader);
s32 AnimDone(animinfo* info);
u32 AnimateTree(f32 time, animinfo* info, s32 nextseq, s32 frame, s32 interrupt);
s32 AnimateTreeFrameInterp(f32 frac, animinfo* info, s32 seq, s32 frame0, s32 frame1);
u32 DoAnimation(int* animdata, animinfo* info, f32* mat, s32* scale,
                f32* initpos);
s32 CalcAnimation(register u8* data, register u8* tdata, u32* anim,
                  register animinfo* info, u32 type, s32 count);

#ifdef __cplusplus
}
#endif

#endif
