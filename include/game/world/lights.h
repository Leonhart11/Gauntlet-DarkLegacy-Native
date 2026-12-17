#ifndef GAME_WORLD_LIGHTS_H
#define GAME_WORLD_LIGHTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern f32 sLevelAmbient;
extern f32 sLevelAmbientScale;
extern f32 sLightingScratchY;
extern f32 sLightingScratchZ;
extern f32 sLightingScratchX;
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

void DoLighting(s32 flag);
void InitLighting(s32 flag);
void SetAmbientSpecial(f32 time, f32 value);

#ifdef __cplusplus
}
#endif

#endif
