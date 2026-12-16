#ifndef GAME_MB_MB_LIGHTS_H
#define GAME_MB_MB_LIGHTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void MBSetAmbient(f32 intensity, f32* rgb);
void MBSetBGColor(int r, int g, int b);
void MBInitLights(void);
int MBAddLight(f32* dir, f32* color, f32 intensity);

#ifdef __cplusplus
}
#endif

#endif
