#ifndef GAME_PB_PB_OBJREGS_H
#define GAME_PB_PB_OBJREGS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared here: the render-state records and helpers whose types
 * (DrawVtx, DoRegs, Material, GfxEnv, PBPOSLIGHTVU, TexShiftCtx) are local
 * to pb_objregs.cpp, among them pbSetDORegs, pbSetupPosLights, pbDrawVerts,
 * sDrawGeom and sVertBufferPtr; pb_objects.c and mb_poly.c keep their own
 * declarations of the ones they use. */
extern u8 rdb[0xF8];
extern f32 sChromeS[4];
extern f32 sChromeT[16];
extern u32 sDrawTexIds[0x18];
extern f32 texsh_def[4];
extern s32 sCullModeTable[4];
extern s32 pb_lm_tex_alpha_reg;
extern f32 sIntensity;
extern u8 sZWriteEnable;
extern u8 clampval[4];
extern u16 LowId;
extern u16 HighId;
extern u16 HighChunk;
extern u16 HighVert;
extern s32 pb_draw_marker;
extern s32 sNumTevStages;
extern s32 sVtxFormat;
extern s32 sCullMode;
extern u8 sLightMapOn;
extern u8 sDoChrome;
extern s32 sNumPointLights;
extern f32 sAmbientAdd;
extern u32 sCtrl;
extern f32 sObjRegM40;
extern s32 sObjRegM44;
extern f64 sObjRegR30;
extern f32 sZMod;
extern f32 sZMod1;
extern s32 sLmapRegR00Lo;
extern s32 sLmapRegR00Hi;
extern f64 sLmapRegR08;
extern f64 sObjRegR60;
extern f64 sObjRegR50;
extern u32 sRegsObjId;
extern u32 sDrawObjId;
extern u32 sRegsTex;
extern u32 sDrawTex;
extern u16 sRegsMatId;
extern u16 sDrawMatId;
extern u16 LowChunk;
extern u16 LowVert;
extern s32 sPerspMode;
extern s8 sPerspModeInit;
extern f32 sVpHeightScale;
extern s8 sVpHeightInit;
extern s32 pb_global_render[2];
extern s32 pb_global_screen[2];
extern s32 pb_global_stats[2];
extern s32 pb_global_text[2];

void SetCullMode(s32 arg0);
void SetMultiPassTextureParams(s32 arg0);
void SetPerspectiveMode(s32 arg0);
void SetVertexFormat(s32 mode);
void SetViewportHeight(f32 x);
void pbInitDORegs(void);
void pbInitRender(void);
void pbInitScreen(void);
void pbInitStats(void);
void pbInitText(void);
void pbResetDORegs(void);
void pbResetRender(void);
void pbResetScreen(void);
void pbResetStats(void);
void pbResetText(void);
s32 pbSetupPosLights(s32 arg0, s32 arg1, f32 (*arg2)[4], f32 radius);
void pbTextureFormatTextureCache(s32 unused);
void sSetTexture(s32 arg0, s32 arg1);

#ifdef __cplusplus
}
#endif

#endif
