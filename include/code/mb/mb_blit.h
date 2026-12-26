#ifndef CODE_MB_MB_BLIT_H
#define CODE_MB_MB_BLIT_H

#include "types.h"
#include "game/mbobject.h"

#ifdef __cplusplus
extern "C" {
#endif

/* gPadManager (a gcontrolpadmanager, game/gcontrolpadmanager.h) is defined in
 * mb_blit.c; shell3d/gcontrolpads.c declares it with its own view GPADMANAGER. */

void pbBlitSetDrawRegs(u32 flags, u32 zflags, u32 k);

/* One flat-colour quad of TempQuadList, Xbox struct blitinst_letter: MBBlit's
 * fields up to argb[0], then the letter size. Xbox x and y are unsigned; GC
 * DrawBlitFlatQuad reads them signed, as MBBlit's. */
typedef struct MBBlitLetter {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;
    /* 0x08 */ s16 x;
    /* 0x0A */ s16 y;
    /* 0x0C */ u32 z;
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[1];
    /* 0x20 */ u16 blitw;
    /* 0x22 */ u16 blith;
} MBBlitLetter;                      /* 0x24 */

#ifdef PLATFORM_PC
#define PC_BLIT_UNDER_TEXT 9999     /* prompt_player of an MBNewTempBlit that is drawn before the text */
#define PC_QUAD_UNDER_TEXT (-77)   /* tex_idx of an MBNewTempQuad that is drawn before the text */
extern MBBlit BlitInstanceList[];
extern MBBlit TempBlitList[];
#else
extern MBBlit BlitInstanceList[0x180];
extern MBBlit TempBlitList[0x20];
#endif
extern MBBlitLetter TempQuadList[0x100];
extern s32 NumTempBlits;
extern s32 DidTempBlits;
extern s32 NumTempQuads;
extern s32 DidTempQuads;
extern s32 MBKeepTempBlits;
extern mbnode * MBBlitDefaultNode;
extern mbnode * MBBlitLastNode;
extern mbnode * MBBlitFirstNode;
extern f32 HILITE_FRAMES;
extern s32 blit_lasttex;
extern s32 blit_lastflags;
extern s32 blit_lastzflags;
extern f32 HILITE_FRAC;
extern f32 HILITE_END;
extern f32 HILITE_END_INV;
extern s32 NumBlitInsts;
extern const f32 mbFloatOne;

void DrawBlit(MBBlit* blit);
void DrawBlitFlatQuad(void *quad);
s32 MBBlitGetTex(MBBlit *blit);
void MBBlitOrder(MBBlit *first, MBBlit *second);
void MBBlitSetAlpha(MBBlit *blit, u32 alpha);
void MBBlitSetColor(MBBlit *blit, u32 color);
void MBBlitSetColor4(MBBlit *blit, u32 color0, u32 color1, u32 color2, u32 color3);
void MBBlitUpdateWindow(f32 scalex, f32 scaley);
MBBlit *MBNewBlit(mbnode *node, s32 texidx, s32 x, s32 y, s32 width, s32 height);
s32 MBDrawBlits(mbnode *node);
void MBInitBlits(s32 create);
MBBlit *MBOX_NewBlit(const char *name, s32 x, s32 y);
MBBlit *MBNewTempBlit(s32 texidx, s32 x, s32 y, s32 w, s32 h);
void *MBNewTempQuad(void);
/* Always returns NULL, so callers clear their handle: b = MBRemoveBlit(b). */
MBBlit *MBRemoveBlit(MBBlit *blit);
void MBResetBlits(void);
void MBBlitScaleSize(MBBlit *blit, f32 scalex, f32 scaley);
s32 corner_hilite(s32 x, s32 y);
void MBBlitGetPos(MBBlit *blit, s32 *xp, s32 *yp, f32 *zp);
void MBBlitSetPos(MBBlit *blit, s32 x, s32 y, f32 z);
void MBBlitGetSize(MBBlit *blit, s32 *wp, s32 *hp);
void MBBlitSetY(MBBlit *blit, s32 y);
void MBBlitSetZ(MBBlit *blit, f32 z);
void MBStartBlits(void);
void MBBlitSetHide(MBBlit *blit, s32 hide);
void MBBlitSetSize(MBBlit *blit, s32 width, s32 height);
s32 MBBlitGetHide(MBBlit *blit);
void MBEndBlits(void);
void MBBlitSetCrop(MBBlit *blit, f32 left, f32 right, f32 top, f32 bot);
s32 MBBlitGetFlags(MBBlit *blit);
void pbBlitNewPage(void);
s32 MBBlitSetFlags(MBBlit *blit, s32 mask, s32 add);
s32 MBBlitSetTex(MBBlit *blit, s32 texidx, s32 texadd);
void mbInitControlPads(void);
MBBlit *MBOX_NewBlitSized(const char *name, s32 x, s32 y, s32 w, s32 h);
void pbBlitSetTexture(u32 texidx);

#ifdef __cplusplus
}
#endif

#endif
