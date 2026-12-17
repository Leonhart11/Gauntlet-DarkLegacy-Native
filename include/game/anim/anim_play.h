#ifndef GAME_ANIM_ANIM_PLAY_H
#define GAME_ANIM_ANIM_PLAY_H

#include "types.h"
#include "game/anim/atree.h" /* animdata (Xbox struct animdata, 0xA0) */

#ifdef __cplusplus
extern "C" {
#endif


extern u32 TypeFlags[10];
extern f32* AnimPYRDeltas;
extern f32* AnimXYZDeltas;
extern f32* AnimScaleDeltas;
extern f32 invdelta[256];

s32 GetAnimAngXYZVal(f32 frame, animdata* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                     s32 numframes);
void ZeroAnimData(animdata* data);
void InitAnimData(animdata* data, u32 arg);
s32 CalcAnimData(f32 frame, animdata* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                 s32 numframes);
void InterpXYZ(f32 frac, f32* a, f32* b, f32* out);
void InterpPYR(f32 frac, f32* a, f32* b, f32* out);
int PrevKey(u32* bits, s32 n, s32* out);
u32 NextKey(u32* bits, s32 start, s32 total);
void InitAnimInvDeltaTable(void);

#ifdef __cplusplus
}
#endif

#endif
