#ifndef GAME_WORLD_LIGHTS_H
#define GAME_WORLD_LIGHTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 Ambient;
extern f32 GlobalInten;
extern f32 DLodBias;
extern f32 LodBias;
extern f32 CurLodBias;
extern f32 AmbientSpecialTime;
extern f32 AmbientSpecialValue;
extern f32 AmbientSpecialCurValue;
extern f32 sOne;
extern f32 sNegativeHalf;
extern const f32 sNegativeOne;
extern const f64 sAmbientMinimum;
extern const f64 sAmbientDecay;
extern const f64 sAmbientBrightenStep;
extern const f64 sAmbientDarkenStep;
extern const f64 sAmbientMaximum;

void DoLighting(s32 init);
void InitLighting(s32 inworld);
void SetAmbientSpecial(f32 dtime, f32 value);

#ifdef __cplusplus
}
#endif

#endif
