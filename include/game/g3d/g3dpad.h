#ifndef GAME_G3D_G3DPAD_H
#define GAME_G3D_G3DPAD_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 sStickCurveInitialized;
extern u32 sPadConnectedMask;
extern u32 sPadRepeatRate;
extern u32 sPadRepeatDelay;
/* sStickCurve and sPadHardware are not declared here: their types are local
 * to g3dpad.c and no other file uses them. */

void G3DAnalogToStickXY(f32* outX, f32* outY, int rawX, int rawY);
void G3DInitStickCurve(void);
void G3DUpdatePadStatus(void);
void G3DInitPadStatus(u32 mask, s32 recalibrate);

#ifdef __cplusplus
}
#endif

#endif
