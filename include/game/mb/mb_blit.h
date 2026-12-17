#ifndef GAME_MB_MB_BLIT_H
#define GAME_MB_MB_BLIT_H

#include "types.h"
#include "game/mbobject.h"

#ifdef __cplusplus
extern "C" {
#endif

/* gPadManager (a gcontrolpadmanager, game/gcontrolpadmanager.h) is defined in
 * mb_blit.c; g3d/gcontrolpads.c declares it with its own view GPADMANAGER. */

void pbBlitSetDrawRegs(u32 flags, u32 zflags, u32 unused);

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
void DrawBlitFlatQuad(void *quad);
s32 MBBlitGetTex(MBBlit *blit);
void MBBlitOrder(MBBlit *after, MBBlit *blit);
void MBBlitSetAlpha(MBBlit *blit, u32 alpha);
void MBBlitSetColor(MBBlit *blit, u32 color);
void MBBlitSetColor4(MBBlit *blit, u32 c0, u32 c1, u32 c2, u32 c3);
void MBBlitUpdateWindow(f32 sx, f32 sy);
MBBlit *MBCreateBlit(mbnode *node, s32 tex, s32 x, s32 y, s32 w, s32 h);
s32 MBDrawBlits(mbnode *list);
void MBInitBlits(s32 makeNodes);
MBBlit *MBNewBlit(const char *name, s32 x, s32 y);
MBBlit *MBNewTempBlit(s32 tex, s32 x, s32 y, s32 w, s32 h);
void *MBNewTempQuad(void);
/* Always returns NULL, so callers clear their handle: b = MBRemoveBlit(b). */
MBBlit *MBRemoveBlit(MBBlit *node);
void MBResetBlits(void);
void mbBlitCalcClip(MBBlit *blit, f32 sx, f32 sy);
s32 mbBlitCalcLight(s32 x, s32 y);
void mbBlitCalcRect(MBBlit *blit, s32 *x, s32 *y, f32 *z);
void mbBlitCalcWidth(MBBlit *blit, s32 x, s32 y, f32 z);
void mbBlitCalcX(MBBlit *blit, s32 *w, s32 *h);
void mbBlitCalcY(MBBlit *blit, s32 y);
void mbBlitCvtCoord(MBBlit *blit, f32 z);
void mbBlitGetPage(void);
void mbBlitInit3414(MBBlit *blit, s32 hide);
void mbBlitProject(MBBlit *blit, s32 w, s32 h);
s32 MBBlitGetHide(MBBlit *blit);
void mbBlitSetPage(void);
void mbBlitSetupVerts(MBBlit *blit, f32 u0, f32 u1, f32 v0, f32 v1);
s32 mbBlitStub343C(MBBlit *blit);
void mbBlitStub51E0(void);
s32 mbBlitUpdateEntry(MBBlit *blit, s32 mask, s32 bits);
s32 mbInitBlitEntry(MBBlit *blit, s32 tex, s32 delta);
void mbInitControlPads(void);
MBBlit *mbNewBlitSized(const char *name, s32 x, s32 y, s32 width, s32 height);
void pbBlitSetTexture(u32 tex);

#ifdef __cplusplus
}
#endif

#endif
