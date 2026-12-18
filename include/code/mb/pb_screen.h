#ifndef CODE_MB_PB_SCREEN_H
#define CODE_MB_PB_SCREEN_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 pb_global_screen[2];

void pbResetScreen(void);
void pbInitScreen(void);

#ifdef __cplusplus
}
#endif

#endif
