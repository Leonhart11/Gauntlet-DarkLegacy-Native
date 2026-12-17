/* game/world/lights.c: .text 0x80067904..0x80067B0C. */
#include "types.h"
#include "game/world/lights.h"
#include "game/leveldata.h"
#include "game/mb/mb_lights.h"
#include "game/pb/pb_attribute.h"
#include "game/world/gauntworld.h"
#include "game/game/clock.h"

#ifndef offsetof
#define offsetof(type, memb) ((u32)&((type*)0)->memb)
#endif

/* Xbox LIGHTS.OBJ: SetBackgroundColor, SetAmbientSpecial, DoLighting,
 * InitLighting; GC has the last three in reverse order (SetBackgroundColor is
 * not in the GC binary). Follows items.c in the image. */
/* sOne/sNegativeHalf sit in .sdata2 ahead of InitLighting's 0.0f literal and
 * are loaded from memory: declared const (with or without the section), the
 * code changes; as 1.0f/-0.5f literals the pool order becomes 1.0, 0.0, -0.5
 * and f0/f1 swap (tested). The Xbox PDB has no such data (LIGHTS.OBJ statics
 * are only the AmbientSpecial* floats), so the names are descriptive and the
 * original's declaration is not known; this one builds the same bytes. */
__declspec(section ".sdata2") f32 sOne = 1.0f;
__declspec(section ".sdata2") f32 sNegativeHalf = -0.5f;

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

static inline f32 absf(f32 x)
{
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

void DoLighting(s32 flag)
{
    u8 unused[16];
    f64 step;
    f64 lit;

    MBPosLightDeleteAll();
    if (gCurLevel != NULL && (gCurLevel->flags & 8)) {
        AmbientSpecialCurValue = sNegativeOne;
        AmbientSpecialValue = sNegativeOne;
    } else {
        if (sAmbientMinimum != AmbientSpecialValue && gGameTime > AmbientSpecialTime) {
            AmbientSpecialValue = (f32)(AmbientSpecialValue * sAmbientDecay);
            if (absf(AmbientSpecialValue) < sAmbientBrightenStep) {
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

/* Defined last: its 0.0333 literal follows sAmbientMaximum in .sdata2. */
void SetAmbientSpecial(f32 time, f32 value) {
    f32 endTime;

    endTime = (f32) (0.0333333333 + (f64) (gGameTime + time));
    if (endTime > AmbientSpecialTime) {
        AmbientSpecialTime = endTime;
        AmbientSpecialValue = value;
    }
}
