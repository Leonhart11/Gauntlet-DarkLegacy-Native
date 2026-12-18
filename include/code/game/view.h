#ifndef CODE_GAME_VIEW_H
#define CODE_GAME_VIEW_H

#include "types.h"
#include "code/mb/mb_model.h"

#ifdef __cplusplus
extern "C" {
#endif

/* DispAnimMenu1/2, which take code/game/atree.h's atreeheader and
 * atreelist, are declared in view.c. */
void DispObjMenu(MODELHEADER *mh);
void DispTexMenu(MODELHEADER *mh, s32 model);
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
