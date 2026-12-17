#ifndef GAME_PB_VIEW_H
#define GAME_PB_VIEW_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* DispObjMenu and DispTexMenu take a view (MODELHEADER) local
 * to view.c; DispAnimMenu1/2, which take game/anim/atree.h's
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
f32 MenuModFP(s32 lrud, s32 joyidx, f32 value, f32 delta, f32 min, f32 max);
s32 MenuModD(s32 lrud, s32 joyidx, s32 value, s32 dval, s32 min, s32 max);

#ifdef __cplusplus
}
#endif

#endif
