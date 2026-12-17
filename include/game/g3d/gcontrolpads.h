#ifndef GAME_G3D_GCONTROLPADS_H
#define GAME_G3D_GCONTROLPADS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void G3DSetRumble(int padID, int rumble);
void G3DGetControlPadAnalogStick(f32* x, f32* y, int padID, int stickID);
f32 G3DGetControlPadAnalog(int padID, int axisID);
int G3DControlPadButtonPressed(int padID, int buttonID);
void G3DReadControlPadStates(void);
int G3DGetActivePadCount(void);
int G3DIsPadEnabled(int index);

#ifdef __cplusplus
}
#endif

#endif
