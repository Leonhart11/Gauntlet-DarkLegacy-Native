#ifndef GAME_PB_PB_OBJREGS_H
#define GAME_PB_PB_OBJREGS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct mbnode;

/* immediate-mode vertex, 0x24 bytes */
typedef struct DrawVtx {
    u8 color[4];
    f32 uv0[2];
    f32 uv1[2];
    f32 pos[3];
    u8 restart;
    u8 tex;
    u8 pad22[2];
} DrawVtx;

/* Not declared here: sFlushSubVertBuffer and sDrawGeom, whose types (DoRegs,
 * GfxEnv, TexShiftCtx) are local to pb_objregs.cpp; no other file uses them. */
extern DrawVtx *VertBufferLoc;
s32 pbSetDORegs(s32 base, u32 texidx, s32 lodk, u32 lmidx, u32 zatr_flags, u32 model, f32 (*mtx)[4], u32 *geom, struct mbnode *node);
extern u8 rdb[0xF8];
extern f32 sChromeS[4];
extern f32 sChromeT[16];
extern u32 sDrawTexIds[0x18];
extern f32 texsh_def[4];
extern s32 CullModes[4];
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
extern f32 sTest;
extern s32 sPrim;
extern f64 sAlpha;
extern f32 sZMod;
extern f32 sZMod1;
extern s32 sLightMapTest;
extern s32 sLightMapAlpha;
extern f64 sLightMapTex0;
extern f64 sObjTex0;
extern f64 sObjTex1;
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
extern f32 CurPercentage;
extern s8 CurPercentageInit;
extern s32 pb_global_render[2];
extern s32 pb_global_screen[2];
extern s32 pb_global_stats[2];
extern s32 pb_global_text[2];

void SetCullMode(s32 Style);
void SetMultiPassTextureParams(s32 Style);
void SetPerspectiveMode(s32 Style);
void SetVertexFormat(s32 Style);
void SetViewportHeight(f32 PercentageOfFull);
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
s32 pbSetupPosLights(s32 ptr, s32 node, f32 (*mtx)[4], f32 bnd_rad);
void pbTextureFormatTextureCache(s32 Mode);
void sSetTexture(s32 TexIndex, s32 Stage);

#ifdef __cplusplus
}
#endif

#endif
