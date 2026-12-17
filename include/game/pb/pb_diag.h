#ifndef GAME_PB_PB_DIAG_H
#define GAME_PB_PB_DIAG_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* DispObjMenu and DispTexMenu take a view (MODELHEADER) local
 * to pb_diag.c; DispAnimMenu1/2, which take game/anim/atree.h's
 * atreeheader and atreelist, are declared there too. */
void mod_objpos(void);
void DispAudioMenu(void);
void MenuGetModelInfo(void);
s32 ObjectMenu(void);
s32 TextureMenu(void);
s32 AnimMenu(void);
s32 AudioMenu(void);
s32 ExitMenu(void);
s32 MainMenu(void);
void InitMenu(s32 menu);
f32 MenuModFP(s32 axis, s32 pad, f32 value, f32 step, f32 min, f32 max);
s32 MenuModD(s32 axis, s32 pad, s32 value, s32 step, s32 min, s32 max);

#ifdef __cplusplus
}
#endif

#endif
