#ifndef GAME_G3D_GCONTROLPADS_H
#define GAME_G3D_GCONTROLPADS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void G3DSetRumble(int pad, int rumble);
void G3DGetControlPadAnalogStick(f32* x, f32* y, int pad, int stick);
f32 G3DGetControlPadAnalog(int pad, int axis);
int G3DControlPadButtonPressed(int pad, int button);
void G3DReadControlPadStates(void);
int G3DGetActivePadCount(void);
int G3DIsPadEnabled(int pad);

#ifdef __cplusplus
}
#endif

#endif
