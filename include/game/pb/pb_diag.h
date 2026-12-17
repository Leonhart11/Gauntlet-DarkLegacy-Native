#ifndef GAME_PB_PB_DIAG_H
#define GAME_PB_PB_DIAG_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* pbDiagDrawStrRow and pbDiagDrawTexLabel take a view (MODELHEADER) local
 * to pb_diag.c; pbDiagDrawMenuA/B, which take game/anim/atree.h's
 * atreeheader and atreelist, are declared there too. */
void pbDiagDrawColorBars(void);
void pbDiagDrawSoundRow(void);
void pbInitDiagMenu(void);
s32 pbDiagDrawObject(void);
s32 pbDiagDrawTexture(void);
s32 pbDiagDrawInfo(void);
s32 pbDiagDrawAudio(void);
s32 pbDiagDrawMenu(void);
void pbInitDiag(s32 menu);
f32 pbDiagCtrlFloat(s32 axis, s32 pad, f32 value, f32 step, f32 min, f32 max);
s32 pbDiagCtrlInt(s32 axis, s32 pad, s32 value, s32 step, s32 min, s32 max);

#ifdef __cplusplus
}
#endif

#endif
