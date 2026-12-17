#ifndef GAME_ANIM_ANIM_PLAY_H
#define GAME_ANIM_ANIM_PLAY_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Per-node anim channel state. Xbox: struct animdata (0xA0): three channel
 * groups (PYR, position, scale), each with the p(revious) and n(ext) keyframe
 * values and an x vector used as the transition source by CalcAnimation.
 * The u32 after each f32[3] is the unused fourth lane of the Xbox f32[4].
 * game/anim/atree.h declares the same record as animdata, with Xbox's f32[4].
 */
typedef struct AnimData {
    u32 seq;          /* 0x00 */
    u32 used;          /* 0x04 */
    s16 pidx;         /* 0x08 */
    s16 nidx;        /* 0x0A */
    s32 keycount;         /* 0x0C */
    f32 ppyr[3];        /* 0x10 */
    u32 unk1C;          /* 0x1C */
    f32 npyr[3];        /* 0x20 */
    u32 unk2C;          /* 0x2C */
    f32 xpyr[3];       /* 0x30 */
    u32 unk3C;          /* 0x3C */
    f32 ppos[3];         /* 0x40 */
    u32 unk4C;          /* 0x4C */
    f32 npos[3];     /* 0x50 */
    u32 unk5C;          /* 0x5C */
    f32 xpos[3];       /* 0x60 */
    u32 unk6C;          /* 0x6C */
    f32 pscale[3];       /* 0x70 */
    u32 unk7C;          /* 0x7C */
    f32 nscale[3];   /* 0x80 */
    u32 unk8C;          /* 0x8C */
    f32 xscale[3];       /* 0x90 */
    u32 unk9C;          /* 0x9C */
} AnimData;

extern u32 TypeFlags[10];
extern f32* AnimPYRDeltas;
extern f32* AnimXYZDeltas;
extern f32* AnimScaleDeltas;
extern f32 invdelta[256];

s32 GetAnimAngXYZVal(f32 frame, AnimData* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
                     s32 numframes);
void ZeroAnimData(AnimData* data);
void InitAnimData(AnimData* data, u32 arg);
s32 CalcAnimData(f32 frame, AnimData* data, f32* pose, u32* keydata, s32 flags, s32 keysize,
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
