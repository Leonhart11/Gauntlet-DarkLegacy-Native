#ifndef CODE_MB_MB_LIGHTS_H
#define CODE_MB_MB_LIGHTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

void MBSetAmbient(f32 inten, f32* color);
void MBSetBGColor(int r, int g, int b);
void MBInitLights(void);
int MBAddLight(f32* dir, f32* color, f32 inten);

#ifdef __cplusplus
}
#endif

#endif
