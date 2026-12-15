/* game/world/lights.c: 0x80067904-0x80067AE0. From sabishii-bit's Gauntlet decomp (game/world/lights.c), names mapped to this project's symbols. */
#include "types.h"
#include "game/leveldata.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32)&((type*)0)->memb)
#endif

/* LIGHTS.OBJ: the contiguous lighting text and exception records follow
 * ITEMS.OBJ in the GameCube image. Only the recovered zero literal is owned
 * here; surrounding constants and mutable state remain externally defined. */
extern level_data* gCurLevel;
extern f32 sLevelAmbient;
extern f32 sLevelAmbientScale;
extern f32 sLightingScratchY;
extern f32 sLightingScratchZ;
extern f32 sLightingScratchX;
extern f32 AmbientSpecialTime;
extern f32 AmbientSpecialValue;
extern f32 AmbientSpecialCurValue;
/* GUESS: sOne/sNegativeHalf sit in .sdata2 ahead of InitLighting's 0.0f
 * literal and are read as memory (not propagated), so they are written as
 * non-const objects placed in .sdata2 before the code */
__declspec(section ".sdata2") f32 sOne = 1.0f;
__declspec(section ".sdata2") f32 sNegativeHalf = -0.5f;
extern volatile f32 gGameTime;
extern const f32 sNegativeOne;
extern const f64 sAmbientMinimum;
extern const f64 sAmbientDecay;
extern const f64 sAmbientBrightenStep;
extern const f64 sAmbientDarkenStep;
extern const f64 sAmbientMaximum;

extern void MBInitLights(void);
extern int MBAddLight(f32* dir, f32* color, f32 intensity);
extern void MBSetAmbient(f32 val, f32* p);
extern void MBPosLightDeleteAll(void);
extern void MBLightmapMod(double a, double b);
extern void MBNoShadeMod(double a, double b);
void DoLighting(s32 flag);

void InitLighting(s32 flag)
{
    MBInitLights();
    if (flag != 0) {
        sLevelAmbient = gCurLevel->ambient;
        MBAddLight(gCurLevel->lightdir,
                   gCurLevel->lightcolor_fp,
                   gCurLevel->lightinten);
    } else {
        sLevelAmbient = sOne;
    }
    sLevelAmbientScale = sOne;
    MBSetAmbient(sLevelAmbient, NULL);
    DoLighting(1);
    sLightingScratchY = 0.0f;
    sLightingScratchZ = sNegativeHalf;
    sLightingScratchX = sNegativeHalf;
    AmbientSpecialTime = 0.0f;
    AmbientSpecialValue = 0.0f;
    AmbientSpecialCurValue = 0.0f;
}

void DoLighting(s32 flag)
{
    u8 unused[16];
    f32 a;
    u8 unused2[8];
    f64 step;
    f64 lit;

    MBPosLightDeleteAll();
    if (gCurLevel != NULL && (gCurLevel->flags & 8)) {
        AmbientSpecialCurValue = sNegativeOne;
        AmbientSpecialValue = sNegativeOne;
    } else {
        if (sAmbientMinimum != AmbientSpecialValue && gGameTime > AmbientSpecialTime) {
            AmbientSpecialValue = (f32)(AmbientSpecialValue * sAmbientDecay);
            a = AmbientSpecialValue;
            *(u32*)&a &= 0x7FFFFFFF;
            if (a < sAmbientBrightenStep) {
                AmbientSpecialValue = 0.0f;
            }
        }
    }
    if (AmbientSpecialValue != AmbientSpecialCurValue) {
        if (AmbientSpecialValue - AmbientSpecialCurValue < sAmbientDarkenStep) {
            step = sAmbientDarkenStep;
        } else if (AmbientSpecialValue - AmbientSpecialCurValue > sAmbientBrightenStep) {
            step = sAmbientBrightenStep;
        } else {
            step = AmbientSpecialValue - AmbientSpecialCurValue;
        }
        AmbientSpecialCurValue = AmbientSpecialCurValue + (f32)step;
    }
    lit = sLevelAmbient * sLevelAmbientScale + AmbientSpecialCurValue <
                  sAmbientMinimum ?
          sAmbientMinimum :
          (sLevelAmbient * sLevelAmbientScale + AmbientSpecialCurValue >
                   sAmbientMaximum ?
           sAmbientMaximum :
           sLevelAmbient * sLevelAmbientScale + AmbientSpecialCurValue);
    MBSetAmbient((f32)lit, NULL);
    MBLightmapMod(sOne, AmbientSpecialCurValue);
    MBNoShadeMod(sOne, AmbientSpecialCurValue);
}

/* rest of this file's .sdata2 (after the code's 0.0f literal) */
const f32 sNegativeOne = -1.0f;
const f64 sAmbientMinimum = 0.0;
const f64 sAmbientDecay = 0.6;
const f64 sAmbientBrightenStep = 0.05;
const f64 sAmbientDarkenStep = -0.25;
const f64 sAmbientMaximum = 1.0;

/* this file's .sbss (0x80344980..0x803449A0), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
f32 sLevelAmbientScale;
f32 sLevelAmbient;
f32 sLightingScratchZ;
f32 sLightingScratchY;
f32 sLightingScratchX;
f32 AmbientSpecialCurValue;
f32 AmbientSpecialValue;
f32 AmbientSpecialTime;
