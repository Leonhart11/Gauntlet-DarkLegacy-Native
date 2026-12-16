#ifndef GAME_MB_MB_BLIT_H
#define GAME_MB_MB_BLIT_H

#include "types.h"
#include "game/mbobject.h"

#ifdef __cplusplus
extern "C" {
#endif

/* gPadManager (C++) is declared in game/gcontrolpadmanager.h.
 * pbBlitSetDrawRegs is not declared here: it is defined with two
 * parameters, every caller passes three, and a third parameter in the
 * definition moves its stack locals. Callers keep their own declaration. */

extern s32 blitPool[0x1500];
extern u8 tempBlitPool[0x700];
extern u8 tempQuadPool[0x2400];
extern s32 tempBlitCount;
extern s32 tempBlitsDrawn;
extern s32 tempQuadCount;
extern s32 tempQuadsDrawn;
extern s32 tempBlitHold;
extern mbnode * defaultBlitList;
extern mbnode * gDiag_DE8;
extern mbnode * gDiag_DEC;
extern f32 HILITE_FRAMES;
extern s32 blit_lasttex;
extern s32 blit_lastflags;
extern s32 blit_lastzflags;
extern f32 HILITE_FRAC;
extern f32 HILITE_END;
extern f32 HILITE_END_INV;
extern s32 blitCount;
extern const f32 mbFloatOne;

void DrawBlit(MBBlit* b);
void DrawBlitFlatQuad(void *arg0);
s32 MBBlitGetTex(MBBlit *arg0);
void MBBlitOrder(MBBlit *arg0, MBBlit *arg1);
void MBBlitSetAlpha(MBBlit *arg0, u32 arg1);
void MBBlitSetColor(MBBlit *arg0, u32 arg1);
void MBBlitSetColor4(MBBlit *arg0, u32 arg1, u32 arg2, u32 arg3, u32 arg4);
void MBBlitUpdateWindow(f32 sx, f32 sy);
MBBlit *MBCreateBlit(mbnode *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5);
s32 MBDrawBlits(mbnode *arg0);
void MBInitBlits(s32 arg0);
MBBlit *MBNewBlit(const char *name, s32 x, s32 y);
MBBlit *MBNewTempBlit(s32 arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4);
void *MBNewTempQuad(void);
/* Always returns NULL, so callers clear their handle: b = MBRemoveBlit(b). */
MBBlit *MBRemoveBlit(MBBlit *node);
void MBResetBlits(void);
void mbBlitCalcClip(MBBlit *arg0, f32 arg1, f32 arg2);
s32 mbBlitCalcLight(s32 arg0, s32 arg1);
void mbBlitCalcRect(MBBlit *arg0, s32 *arg1, s32 *arg2, f32 *arg3);
void mbBlitCalcWidth(MBBlit *arg0, s32 arg1, s32 arg2, f32 arg3);
void mbBlitCalcX(MBBlit *arg0, s32 *arg1, s32 *arg2);
void mbBlitCalcY(MBBlit *arg0, s32 arg1);
void mbBlitCvtCoord(MBBlit *arg0, f32 arg1);
void mbBlitGetPage(void);
void mbBlitInit3414(MBBlit *arg0, s32 arg1);
void mbBlitProject(MBBlit *arg0, s32 arg1, s32 arg2);
s32 mbBlitReset33F8(MBBlit *arg0);
void mbBlitSetPage(void);
void mbBlitSetupVerts(MBBlit *arg0, f32 u0, f32 u1, f32 v0, f32 v1);
s32 mbBlitStub343C(MBBlit *arg0);
void mbBlitStub51E0(void);
s32 mbBlitUpdateEntry(MBBlit *arg0, s32 arg1, s32 arg2);
s32 mbInitBlitEntry(MBBlit *arg0, s32 arg1, s32 arg2);
void mbInitControlPads(void);
MBBlit *mbNewBlitSized(const char *name, s32 x, s32 y, s32 width, s32 height);
void pbBlitSetTexture(u32 arg0);

#ifdef __cplusplus
}
#endif

#endif
