#ifndef CODE_GAME_ANIM_PLAY_H
#define CODE_GAME_ANIM_PLAY_H

#include "types.h"
#include "code/game/atree.h" /* animdata (Xbox struct animdata, 0xA0) */

#ifdef __cplusplus
extern "C" {
#endif


extern u32 TypeFlags[10];
extern f32* CompressAng;
extern f32* CompressPos;
extern f32* CompressUnit;
extern f32 invdelta[256];

s32 GetAnimAngXYZVal(f32 frame, animdata* data, f32* tdata, u32* anim, s32 type, s32 count,
                     s32 numframes);
void ZeroAnimData(animdata* data);
void InitAnimData(animdata* data, uptr animseq);
s32 CalcAnimData(f32 frame, animdata* data, f32* tdata, u32* anim, s32 type, s32 count,
                 s32 numframes);
void InterpXYZ(f32 frac, f32* xyz0, f32* xyz1, f32* res);
void InterpPYR(f32 frac, f32* pyr0, f32* pyr1, f32* res);
int PrevKey(u32* keys, s32 last, s32* keycount);
u32 NextKey(u32* keys, s32 first, s32 numframes);
void InitAnimInvDeltaTable(void);

#ifdef __cplusplus
}
#endif

#endif
