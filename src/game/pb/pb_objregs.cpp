/* game/pb/pb_objregs.cpp, .text 0x800C3F58-0x800C6AD4: per-object render state (Xbox OBJECTINFO
 * registers) and immediate-mode GX drawing of the PS2-style geometry. */
#include "common.h"
#include "game/pb/pb_objregs.h"
#include "game/ps2/mathfunc.h"
#include "game/ps2/ml_error.h"
#include "game/sys/main.h"
#include "game/mb/mb_tree.h"
#include "game/pb/pb_tree.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_window.h"
#include "game/pbwindow.h"
#include "game/mbnode.h"
#include "game/mb/mb_struct.h"
#include "game/pb/pb_frame.h"
/* this unit passes f32 arrays and matrices, not vec4/mat44 objects */
#define G3DMATH3D_C_VIEW
#include "game/g3d/g3dMath3D.h"
extern "C" {

/* GX */
typedef union {
    u8 u8;
    u16 u16;
    u32 u32;
    u64 u64;
    s8 s8;
    s16 s16;
    s32 s32;
    s64 s64;
    f32 f32;
    f64 f64;
} PPCWGPipe;

volatile PPCWGPipe GXWGFifo : 0xCC008000;

static inline void GXPosition3f32(f32 x, f32 y, f32 z) {
    GXWGFifo.f32 = x;
    GXWGFifo.f32 = y;
    GXWGFifo.f32 = z;
}

static inline void GXColor4u8(u8 r, u8 g, u8 b, u8 a) {
    GXWGFifo.u8 = r;
    GXWGFifo.u8 = g;
    GXWGFifo.u8 = b;
    GXWGFifo.u8 = a;
}

static inline void GXTexCoord2f32(f32 s, f32 t) {
    GXWGFifo.f32 = s;
    GXWGFifo.f32 = t;
}

void GXSetCullMode(s32);
void GXBegin(s32, s32, u16);
void GXSetAlphaCompare(u32 comp0, u8 ref0, u32 op, u32 comp1, u8 ref1);
void GXSetZCompLoc(u8 before_tex);
void GXSetZMode(u8, u32, u8);
void GXSetBlendMode(u8, u32, u32, u32);
void GXSetColorUpdate(u8);
void GXSetAlphaUpdate(u8);
void GXSetViewport(f32, f32, f32, f32, f32, f32);
void GXSetScissor(s32, s32, s32, s32);
void GXSetProjection(void *, s32);
void GXSetVtxDesc(s32,s32);
void GXSetChanCtrl(s32,s32,s32,s32,s32,s32,s32);
void GXSetNumTexGens(s32);
void GXSetTevOp(s32, s32);
void GXSetTevColorIn(s32, s32, s32, s32, s32);
void GXSetTevAlphaIn(s32, s32, s32, s32, s32);
void GXSetTevColorOp(s32, s32, s32, s32, s32, s32);
void GXSetTevAlphaOp(s32, s32, s32, s32, s32, s32);
void GXSetTevOrder(s32, s32, s32, s32);
void GXSetNumTevStages(s32);
void GXLoadTexObj(u8 *, u8);
s32 __cvt_fp2unsigned(f32);

/* module types */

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

/* GFX environment blob handed to sSetGFXEnv */
typedef struct GfxEnv {
    u32 m00;
    u8 blendOn;
    u8 colorUpd;
    u8 alphaUpd;
    u8 pad07;
    u32 srcFactor;
    u32 dstFactor;
    u8 alphaOn;
    u8 pad11[3];
    s32 alphaFunc;
    u8 alphaRef;
    u8 zCmpEn;
    u8 pad1A[2];
    u32 zFunc;
} GfxEnv;

/* 64-bit register value, accessed as words, double or s64 */
typedef union Reg64 {
    s64 q;
    f64 d;
    s32 w[2];
} Reg64;

typedef union Cmd {
    u64 q;
    struct {
        s32 hi;
        s32 lo;
    } w;
} Cmd;

/* draw-object register block (*spaddr_doregs): Xbox OBJECTINFO (0xF8), field
 * names from it. Its four leading blocks (LMPINFO lmap 0x00, PRMINFO prim 0x10,
 * TEXINFO tex 0x50, OBJINFO obj 0x70) are kept flat here. */
typedef struct DoRegs {
    Reg64 lm_test_alpha;
    Reg64 lm_tex0;
    f32 node_color[4];
    f32 tx_shift_muls;
    f32 tx_shift_mult;
    f32 tx_shift_adds;
    f32 tx_shift_addt;
    Reg64 alpha;
    f32 zmod;
    s32 prim_pad;
    u32 test;
    s32 prim;
    f32 ambient_add;
    f32 intensity;
    Reg64 tex1;
    s32 tex_nregs;
    s32 tex_pad;
    Reg64 tex0;
    u8 jumps[8];
    s32 nlights;
    PBPOSLIGHTVU *light_ptr;
    u32 ctrl;
    s32 dbmode;
    mbnode *mat;
    u8 __align0[4];
    Cmd regs[5];
    u8 reg_nums[8];
    s32 nregs;
    s32 send_prim;
    s32 o_zmod;
    u32 o_texidx;
    s32 o_lodk;
    s32 o_lm_m_idx;
    s32 o_zatr_flags;
    s32 o_clamp;
    Cmd *o_clamp_ptr;
    f32 o_ambient_add;
    s32 o_chrome_mtx;
    s32 o_alt_tex;
    s32 o_texshift;
    void *o_texsh_tex;
    void *o_texsh_obj;
} DoRegs;

typedef struct ObjRegsWork {
    DoRegs regs;              /* 0x000: rdb, *spaddr_doregs */
    f32 chromeS[4];           /* 0x0F8: sChromeS, chrome u = dot(chromeS, normal) */
    f32 chromeT[4];           /* 0x108: sChromeT, chrome v */
    f32 nodeColor[4];         /* 0x118: copy of regs.node_color */
    GfxEnv state;             /* 0x128 */
    GfxEnv defState;          /* 0x148: sDrawTexIds starts here */
    GfxEnv state2;
    GfxEnv defState2;
    DrawVtx verts[200];       /* 0x1A8: sVertBuffer */
    PBPOSLIGHTVU posLights[12]; /* 0x1DC8: sPosLightList[0..11] (pbSetupPosLights stops at 12) */
    f32 lightColor[12];       /* 0x1F48 (sPosLightList[12..]): gLightColorMtx[0] * diffuse (only [0..3] used) */
    f32 diffuse[4];           /* 0x1F78: nodeColor, then scaled by the ambient */
    f32 cameraMtx[4][4];      /* 0x1F88: gCameraMtx * inverse object matrix */
    f32 lightDirMtx[4][4];    /* 0x1FC8: gLightDirMtx * inverse object matrix */
} ObjRegsWork;

/* texture-shift / chrome context (*texsh) */
typedef struct TexShiftCtx {
    s32 unk00[5];       /* ordb's initialiser: 0, 0, 1, 1, 1 */
    s32 m14;
    s32 m18;
    s32 m1C;
    s32 m20;
    s32 m24;
    s32 unk28;          /* initialised 1 */
    f32 f2C;
    f32 f30;
    f32 f34;
    f32 f38;
    s32 m3C;
    s32 m40;
    s32 m44;
} TexShiftCtx;

/* Xbox struct OBJREGVALS (0xA8), field for field: GS register defaults and
 * masks. The initialiser's prim bits (0x4000 .. 0x400000) are the GIF tag's
 * PRE/IIP/TME/FGE/ABE/AA1 bits in the tag's high word; tex0_mask is TEX0's
 * TCC/TFX bits, tex1_mask TEX1's LCM/MMAG/MMIN. GC reads none of it. */
typedef struct OBJREGVALS {
    /* 0x00 */ s32 enable;
    /* 0x04 */ s32 grab;
    /* 0x08 */ s32 error;
    /* 0x0C */ u32 prim;
    /* 0x10 */ u32 prim_pre;
    /* 0x14 */ u32 prim_shade;
    /* 0x18 */ u32 prim_tex;
    /* 0x1C */ u32 prim_fog;
    /* 0x20 */ u32 prim_abe;
    /* 0x24 */ u32 prim_aa;
    /* 0x28 */ u64 clamp;
    /* 0x30 */ u64 zbuf;
    /* 0x38 */ u64 test;
    /* 0x40 */ u64 alpha;
    /* 0x48 */ u64 tex0;
    /* 0x50 */ u64 tex1;
    /* 0x58 */ u64 miptbp1;
    /* 0x60 */ u64 miptbp2;
    /* 0x68 */ u64 lm_test;
    /* 0x70 */ u64 lm_alpha;
    /* 0x78 */ u64 lm_tex0;
    /* 0x80 */ u64 lm_tex1;
    /* 0x88 */ u64 clamp_mask;
    /* 0x90 */ u64 tex0_mask;
    /* 0x98 */ u64 tex1_mask;
    /* 0xA0 */ u64 lm_disable;
} OBJREGVALS;

/* ordb: Xbox OBJREGVALS ordb, then the texture-shift block (*texsh) and the UV
 * transform (Xbox keeps the last two as the separate statics sTextureMult and
 * sTextureAdd, float[4] each; uv = uv * mult + add). */
typedef struct ObjRegsUv {
    /* 0x000 */ OBJREGVALS vals;
    /* 0x0A8 */ TexShiftCtx texsh;
    /* 0x0F0 */ f32 textureMult[4];
    /* 0x100 */ f32 textureAdd[4];
} ObjRegsUv;

typedef struct PBModelHeader {
    /* objects.ngc header (Xbox MODELHEADER, 0xA0), up to the fields read here */
    /* 0x00 */ char DirName[32];
    /* 0x20 */ char ModelName[32];
    /* 0x40 */ u32 Version;
    /* 0x44 */ u32 romobj_cnt;
    /* 0x48 */ u32 romtex_cnt;
    /* 0x4C */ u32 objdef_cnt;
    /* 0x50 */ u32 texdef_cnt;
    /* 0x54 */ void *romobjs;
    /* 0x58 */ MBRomTexture *romtexs;
    /* 0x5C */ void *objdefs;
    /* 0x60 */ void *texdefs;
    /* 0x64 */ u32 subobjs;
    /* 0x68 */ u32 geom;
    /* 0x6C */ u32 obj_end;
    /* 0x70 */ u32 tex_start;
    /* 0x74 */ u32 tex_end;
    /* 0x78 */ u8 *texbits;
    /* 0x7C */ u16 lmtex_first;
    /* 0x7E */ u16 lmtex_num;
    /* 0x80 */ u8 *texinfo;
} PBModelHeader;

/* data */


/* The .bss block below is addressed by the drawing code as one ObjRegsWork view based at rdb. */
u8 rdb[0xF8];
f32 sChromeS[4];
f32 sChromeT[16];
u32 sDrawTexIds[0x18];
DrawVtx sVertBuffer[200];
PBPOSLIGHTVU sPosLightList[18];
ObjRegsUv ordb = {
    {
        0, 1, 0, 0, 0x00004000, 0x00040000, 0x00080000, 0x00100000, 0x00200000, 0x00400000,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0x0000001C00000000ULL, 0x00000000000001E1ULL, 0,
    },
    {
        { 0, 0, 1, 1, 1 },
        0, 1, 1, 1, 0, 1,
        1.0f, 1.0f, -1.0f, -1.0f, 0, 0x280B, 1,
    },
    { 256.0f, 256.0f, 0.0f, 0.0f },
    { 0.0f, 0.0f, 1.0f, 0.0f },
};
f32 texsh_def[4] = { 1.0f, 0.0f, 1.0f, 0.0f };
s32 CullModes[4] = { 0, 2, 1, 0 };

s32 pb_lm_tex_alpha_reg = 0x44;
DoRegs *spaddr_doregs = (DoRegs *)rdb;
TexShiftCtx *texsh = &ordb.texsh;
f32 sIntensity = 1.0f;
u8 sZWriteEnable = 1;
DrawVtx *VertBufferLoc = sVertBuffer;
u8 clampval[4] = { 0, 1, 4, 5 };
u16 LowId = 1000;
u16 HighId = 1000;
u16 HighChunk = 0xFFFF;
u16 HighVert = 0xFFFF;

s32 pb_draw_marker;
s32 sNumTevStages;
s32 sVtxFormat;
s32 sCullMode;
u8 sLightMapOn;
u8 sDoChrome;
PBPOSLIGHTVU *sPointLights;
s32 sNumPointLights;
f32 sAmbientAdd;
u32 sCtrl;
f32 sTest;
s32 sPrim;
f64 sAlpha;
f32 sZMod;
f32 sZMod1;
s32 sLightMapTest;
s32 sLightMapAlpha;
f64 sLightMapTex0;
f64 sObjTex0;
f64 sObjTex1;
u32 sRegsObjId;
u32 sDrawObjId;
u32 sRegsTex;
u32 sDrawTex;
u16 sRegsMatId;
u16 sDrawMatId;
u16 LowChunk;
u16 LowVert;
s32 sPerspMode;
s8 sPerspModeInit;
f32 CurPercentage;
s8 CurPercentageInit;
s32 pb_global_render[2];
s32 pb_global_screen[2];
s32 pb_global_stats[2];
s32 pb_global_text[2];


/* functions */
f32 atan2(f32, f32);
f32 atan(f32);


void sFlushSubVertBuffer(s32, DrawVtx *);
void sSetGFXEnv(GfxEnv *);
void SetViewportHeight(f32);
void SetPerspectiveMode(s32);
void SetCullMode(s32);
void SetVertexFormat(s32);
void SetMultiPassTextureParams(s32);
void sDrawGeom(u32 *geom, void *mtx, DoRegs *oi, u32 jmp_idx);
void pbResetDORegs(void);
void setupKeepA(DoRegs *oi, s32 altidx);
s32 setChrome(DoRegs *oi, s32 unused, mbnode *node, f32 (*mtx)[4]);
void setPrimAlpha(DoRegs *oi, s32 zatr_flags, s32 mask, mbnode *node);
void setPrimColor(DoRegs *oi, u32 zatr_flags, mbnode *node);
void setTexShift(DoRegs *oi, f32 *t, f32 *o, s32 chrome);
void setTexInfo(DoRegs *oi, u32 texidx);
void setLmapInfo(DoRegs *oi, s32 model, s32 lmidx);

/* sFlushSubVertBuffer (0x800C3F58): Xbox static void(int, struct sVertInfo *),
 * the callee of sFlushVertBuffer (inlined below), which splits the buffer. */
void sFlushSubVertBuffer(s32 NumVerts, DrawVtx *Buffer) {
    s32 i;
    s32 tex;
    if (NumVerts >= 3) {
        tex = Buffer->tex + 1;
        if (tex != sCullMode) {
            sCullMode = tex;
            GXSetCullMode(CullModes[tex]);
        }
        GXBegin(0x98, 0, NumVerts);
        for (i = 0; i < NumVerts; i++) {
            GXPosition3f32(Buffer[i].pos[0], Buffer[i].pos[1], Buffer[i].pos[2]);
            GXColor4u8(Buffer[i].color[0], Buffer[i].color[1], Buffer[i].color[2], Buffer[i].color[3]);
            GXTexCoord2f32(Buffer[i].uv0[0], Buffer[i].uv0[1]);
            if (sVtxFormat == 1) {
                GXTexCoord2f32(Buffer[i].uv1[0], Buffer[i].uv1[1]);
            }
        }
    }
}

/* sSetGFXEnv (0x800C40B8) */
/* needs dont_inline on: stops sDrawGeom from inlining sSetGFXEnv ; no pragma-free source found */
#pragma push
#pragma dont_inline on
void sSetGFXEnv(GfxEnv *Env) {
    pbSetTexture(Env->m00, 0);
    GXSetZCompLoc(Env->alphaOn == 0 || Env->alphaFunc == 7);
    if (Env->alphaOn != 0) {
        GXSetAlphaCompare(Env->alphaFunc, Env->alphaRef, 0, 7, 0);
    } else {
        GXSetAlphaCompare(7, 0, 0, 7, 0);
    }
    GXSetZMode(Env->zCmpEn, Env->zFunc, sZWriteEnable);
    if (Env->blendOn != 0) {
        GXSetBlendMode(1, Env->srcFactor, Env->dstFactor, 0);
    } else {
        GXSetBlendMode(0, 0, 0, 0);
    }
    GXSetColorUpdate(Env->colorUpd);
    GXSetAlphaUpdate(Env->alphaUpd);
}
#pragma pop

/* SetViewportHeight (0x800C41A8) */
void SetViewportHeight(f32 PercentageOfFull) {
    f32 *p0;
    f32 *p1;
    f32 *p2;
    f32 *p3;

    if (CurPercentageInit == 0) {
        CurPercentageInit = 1;
        CurPercentage = 1.0f;
    }
    if (PercentageOfFull != CurPercentage) {
        CurPercentage = PercentageOfFull;
        p0 = &gScreenData[0];
        p1 = &gScreenData[1];
        p2 = &gScreenData[2];
        p3 = &gScreenData[3];
        GXSetViewport(*p0, *p1, *p2, PercentageOfFull * *p3, gScreenData[4], gScreenData[5]);
        GXSetScissor(__cvt_fp2unsigned(*p0), __cvt_fp2unsigned(*p1), __cvt_fp2unsigned(*p2), __cvt_fp2unsigned(PercentageOfFull * *p3));
    }
}

/* SetPerspectiveMode (0x800C4278) */
void SetPerspectiveMode(s32 Style) {
    if (!sPerspModeInit) {
        sPerspMode = 0;
        sPerspModeInit = 1;
    }
    if (Style != sPerspMode) {
        sPerspMode = Style;
        if (Style == 0) {
            GXSetProjection(orthoProjMtx, 1);
        } else {
            GXSetProjection(gPerspProjMtx, 0);
        }
    }
}

/* SetCullMode (0x800C42EC) */
void SetCullMode(s32 Style) {
    if (Style != sCullMode) {
        sCullMode = Style;
        GXSetCullMode(CullModes[Style]);
    }
}

/* SetVertexFormat (0x800C4330) */
void SetVertexFormat(s32 Style) {
    s32 a;
    s32 b;
    s32 c;
    s32 d;

    if (Style != sVtxFormat) {
        sVtxFormat = Style;
        a = 1;
        b = 1;
        c = 0;
        d = 1;
        switch (Style) {
        case 0:
            break;
        case 1:
            c = 1;
            break;
        case 2:
            a = 0;
            d = 0;
            break;
        case 3:
            a = 0;
            d = 0;
            b = 0;
            break;
        }
        GXSetChanCtrl(4, 0, 0, a, 0, 0, 2);
        GXSetVtxDesc(0xD, b);
        GXSetVtxDesc(0xE, c);
        GXSetVtxDesc(0xB, d);
    }
}

/* SetMultiPassTextureParams (0x800C43FC) */

void SetMultiPassTextureParams(s32 Style) {
    s32 mode;
    s32 prev;

    prev = sNumTevStages;
    if (Style != prev) {
        sNumTevStages = Style;
        mode = 1;
        switch (Style) {
        case 1:
            GXSetTevOrder(1, 1, 1, 0xFF);
            GXSetTevOp(1, 4);
            GXSetTevColorOp(1, 0, 0, 0, 1, 0);
            GXSetTevColorIn(1, 0xF, 0, 9, 0xF);
            GXSetNumTexGens(2);
            mode = 2;
            break;
        case 2:
            GXSetTevOrder(1, 0, 1, 4);
            GXSetTevAlphaIn(1, 0, 6, 4, 7);
            GXSetTevAlphaOp(1, 0xE, 0, 0, 1, 0);
            GXSetTevColorOp(1, 0, 0, 1, 1, 0);
            GXSetTevColorIn(1, 0xF, 0xA, 8, 0xF);
            mode = 3;
            break;
        case 3:
            GXSetTevOp(0, 4);
            break;
        }
        switch (prev) {
        case 1:
            GXSetNumTexGens(1);
            break;
        case 2:
            break;
        case 3:
            GXSetTevOp(0, 0);
            GXSetTevColorOp(0, 0, 0, 1, 1, 0);
            GXSetTevColorIn(0, 0xF, 0xA, 8, 0xF);
            break;
        }
        GXSetNumTevStages(mode);
    }
}

/* sDrawGeom (0x800C45C4) */

static inline void sFlushVertBuffer(ObjRegsWork *w, s32 count) {
    s32 start = 0;
    s32 k;

    for (k = start; k < count; k++) {
        if (((DrawVtx *)((u8 *)w->verts + k * 0x24))->restart && k - start > 1) {
            sFlushSubVertBuffer(k - start, (DrawVtx *)((u8 *)w->verts + start * 0x24));
            start = k - 1;
        }
    }
    sFlushSubVertBuffer(count - start, (DrawVtx *)((u8 *)w->verts + start * 0x24));
}

static inline u32 Swap32(u32 v) {
    u32 r;
    u8 *s = (u8 *)&v;
    u8 *d = (u8 *)&r;

    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return r;
}

static inline u16 Swap16(u16 v) {
    u8 *s = (u8 *)&v;

    return s[0] | (s[1] << 8);
}

static inline f32 SwapF32(f32 f) {
    u32 r = Swap32(*(u32 *)&f);

    return *(f32 *)&r;
}

void sDrawGeom(u32 *geom, void *mtx, DoRegs *oi, u32 jmp_idx) {
    f32 *diffuse;
    f32 d;
    u8 *nrmData;
    bool restart;
    u32 end;
    s32 posStride;
    s32 uvStride;
    bool inRange;
    bool hideStrip;
    ObjRegsWork *w = (ObjRegsWork *)rdb;
    ObjRegsUv *uvw = &ordb;
    bool blend;
    u32 i;
    s32 strip;
    u32 count;
    u32 tag;
    u32 n;
    f32 scale;
    bool flip;
    u32 posFmt;
    u32 nrmFmt;
    u32 colFmt;
    u32 uvFmt;
    u32 endTag;
    s32 posType;
    s32 uvType;
    u32 *hdr;
    u8 *posPtr;
    u8 *nrmPtr;
    u8 *posData;
    u16 *colPtr;
    u8 *uvPtr;
    u8 *uvData;
    u16 *colData;
    u32 j;
    s32 k;
    u8 unused[0x1c];
    f32 RGBA[4];
    s32 pad4;
    GfxEnv savedState;
    GfxEnv savedState2;
    f32 amb[5];
    f32 m[4][4];
    f32 pos[6];
    f32 uv[4];
    f32 vcol[4];
    f32 nrm[4];
    s32 icol[4];
    f32 a[4];
    f32 b[4];
    f32 in[4];
    f32 diff[4];
    f32 lit[4];

    sObjTex0 = oi->tex0.d;
    w->state.m00 = w->defState.m00;
    sObjTex1 = oi->tex1.d;
    blend = (oi->ctrl & 0x80) != 0;
    w->defState.blendOn = 1;
    w->defState.colorUpd = 1;
    w->defState.alphaUpd = 0;
    if (jmp_idx & 4) {
        sZMod = oi->zmod;
        sTest = oi->test;
        sAmbientAdd = oi->ambient_add;
        sIntensity = oi->intensity;
        uvw->textureAdd[0] = oi->tx_shift_adds;
        uvw->textureAdd[1] = oi->tx_shift_addt;
        sPrim = oi->prim;
        sAlpha = oi->alpha.d;
        __as__4vec4FRC4vec4(w->nodeColor, oi->node_color);
        uvw->textureMult[0] = oi->tx_shift_muls;
        uvw->textureMult[1] = oi->tx_shift_mult;
        w->state = w->defState;
    }
    if (jmp_idx & 8) {
        sLightMapTest = oi->lm_test_alpha.w[0];
        sLightMapAlpha = oi->lm_test_alpha.w[1];
        sLightMapTex0 = oi->lm_tex0.d;
        w->state2 = w->defState2;
    }
    if (mtx != NULL) {
        sceSamp0InversMatrix(m, (f32 (*)[4]) mtx);
        sceSamp0MulMatrix(w->cameraMtx, gCameraMtx, m);
        sceSamp0MulMatrix(w->lightDirMtx, gLightDirMtx, m);
        __as__4vec4FRC4vec4(w->lightColor, gLightColorMtx[0]);
        diffuse = w->diffuse;
        __as__4vec4FRC4vec4(diffuse, w->nodeColor);
        sPointLights = oi->light_ptr;
        sNumPointLights = oi->nlights;
        sDoChrome = (oi->ctrl & 0x20) != 0;
        sZMod1 = sZMod;
        sCtrl = oi->ctrl;
        __as__4vec4FRC4vec4(amb, gLightColorMtx[3]);
        vec4Mul__FR4vec4R4vec4R4vec4(w->lightColor, w->lightColor, diffuse);
        sLightMapOn = (oi->ctrl & 2) != 0;
        if (!sLightMapOn) {
            for (i = 0; i < 3; i++) {
                amb[i] += sAmbientAdd;
            }
            if (!(oi->ctrl & 1)) {
                vec3Mul__FR4vec3R4vec3R4vec3(diffuse, diffuse, amb);
            } else {
                vec3Scale__FR4vec3R4vec3f(diffuse, diffuse, sAmbientAdd);
                vec4Sub__FR4vec4R4vec4R4vec4(w->lightColor, w->lightColor, w->lightColor);
            }
        } else {
            vec3Scale__FR4vec3R4vec3f(diffuse, diffuse, sAmbientAdd);
            vec3Div__FR4vec3R4vec3f(diffuse, diffuse, 248.0f);
        }
    }
    sDrawObjId = sRegsObjId;
    sDrawTex = sRegsTex;
    sDrawMatId = sRegsMatId;
    if (blend || sLightMapOn) {
        savedState = w->state;
        savedState2 = w->state2;
    }
    if (sLightMapOn) {
        SetMultiPassTextureParams(1);
        SetVertexFormat(1);
    } else if (blend) {
        SetMultiPassTextureParams(2);
        SetVertexFormat(0);
    } else {
        SetMultiPassTextureParams(0);
        SetVertexFormat(0);
    }
    if (blend || sLightMapOn) {
        pbSetTexture(w->state2.m00, 1);
    }
    sSetGFXEnv(&w->state);
    i = 2;
    strip = 0;
    count = Swap32(geom[0]);
    inRange = 0;
    if (sDrawMatId >= LowId && sDrawMatId < HighId) {
        inRange = 1;
    }
    end = ((u16)count + 1) * 4;
    while (i < end) {
        hideStrip = inRange;
        if (strip < LowChunk || strip >= HighChunk) {
            hideStrip = 0;
        }
        tag = Swap32(geom[i]);
        if (tag == 0) {
            break;
        }
        hdr = &geom[i + 1];
        n = Swap32(hdr[0]);
        scale = SwapF32(*(f32 *)&hdr[2]);
        posPtr = (u8 *)&geom[i + 6];
        i += 5;
        flip = 1.0f == scale;
        posFmt = Swap32(geom[i]);
        posType = posFmt >> 24;
        if (posType == 0x69) {
            posStride = 6;
            i += (((n + 1) * 0x30 + 0x1F) >> 5) + 1;
        } else if (posType == 0x6A) {
            posStride = 3;
            i += (((n + 1) * 0x18 + 0x1F) >> 5) + 1;
        } else {
            posStride = 0xC;
            i += (n + 1) * 3 + 1;
        }
        nrmFmt = Swap32(geom[i]);
        nrmPtr = (u8 *)&geom[i + 1];
        i += ((n * 16 + 0x1F) >> 5) + 1;
        colPtr = 0;
        colFmt = Swap32(geom[i]);
        if ((colFmt & 0xFFF) == 3) {
            colPtr = (u16 *)&geom[i + 1];
            i += ((n * 16 + 0x1F) >> 5) + 1;
        }
        uvFmt = Swap32(geom[i]);
        uvType = uvFmt >> 24;
        uvPtr = (u8 *)&geom[i + 1];
        if (uvType == 0x6D) {
            uvStride = 8;
            i += n * 2 + 1;
        } else if (uvType == 0x66) {
            uvStride = 2;
            i += ((n * 16 + 0x1F) >> 5) + 1;
        } else {
            uvStride = 4;
            i += n + 1;
        }
        posData = posPtr;
        uvData = uvPtr;
        colData = colPtr;
        nrmData = nrmPtr;
        endTag = Swap32(geom[i]);
        i++;
        strip++;
        for (j = 0; j < n; j++) {
            u8 hide;
            u32 c;

            hide = hideStrip;
            if (j < LowVert || j >= HighVert) {
                hide = 0;
            }
            if (uvType == 0x6D) {
                uv[0] = Swap16(((u16 *)uvData)[0]);
                uv[1] = Swap16(((u16 *)uvData)[1]);
                uv[2] = Swap16(((u16 *)uvData)[2]);
                uv[3] = Swap16(((u16 *)uvData)[3]);
            } else if (uvType == 0x66) {
                uv[0] = uvData[0];
                uv[1] = uvData[1];
            } else {
                uv[0] = Swap16(((u16 *)uvData)[0]);
                uv[1] = Swap16(((u16 *)uvData)[1]);
            }
            vec4Div__FR4vec4R4vec4f(uv, uv, 32768.0f);
            c = Swap16(*(u16 *)nrmData);
            nrm[0] = ((s16)(c & 0x1F) - 15) / 15.0f;
            restart = ((c >> 15) & 1) != 0;
            nrm[1] = ((s16)((c >> 5) & 0x1F) - 15) / 15.0f;
            nrm[2] = ((s16)((c >> 10) & 0x1F) - 15) / 15.0f;
            nrm[3] = 0.0f;
            if (colData != NULL) {
                u32 col = Swap16(*colData++);

                vcol[0] = (col << 3) & 0xF8;
                vcol[1] = (col >> 2) & 0xF8;
                col = (col >> 7) & 0xF8;
                vcol[2] = col;
            }
            if (sDoChrome) {
                vec4Mul__FR4vec4R4vec4R4vec4(a, w->chromeS, nrm);
                vec4Mul__FR4vec4R4vec4R4vec4(b, w->chromeT, nrm);
                uv[0] = a[2] + (a[0] + a[1]);
                uv[1] = b[2] + (b[0] + b[1]);
                if (sCtrl & 0x40) {
                    uv[0] = 0.6f * uv[0] + 0.4f * (uv[0] * (uv[0] * uv[0]));
                    uv[1] = 0.6f * uv[1] + 0.4f * (uv[1] * (uv[1] * uv[1]));
                }
            }
            uv[0] = uv[0] * uvw->textureMult[0] + uvw->textureAdd[0];
            uv[1] = uv[1] * uvw->textureMult[1] + uvw->textureAdd[1];
            if (posType == 0x69) {
                in[0] = (s16)Swap16(((u16 *)posData)[0]);
                in[1] = (s16)Swap16(((u16 *)posData)[1]);
                in[2] = (s16)Swap16(((u16 *)posData)[2]);
            } else if (posType == 0x6A) {
                in[0] = (s8)posData[0];
                in[1] = (s8)posData[1];
                in[2] = (s8)posData[2];
            } else {
                in[0] = (s32)Swap32(((u32 *)posData)[0]);
                in[1] = (s32)Swap32(((u32 *)posData)[1]);
                in[2] = (s32)Swap32(((u32 *)posData)[2]);
            }
            vec3Div__FR4vec3R4vec3f(in, in, 128.0f);
            sceSamp0MultVec(pos, w->cameraMtx, in);
            pos[2] += sZMod1 / -8388735.0f;
            if (sLightMapOn) {
                diffuse = w->diffuse;
                __as__4vec4FRC4vec4(RGBA, diffuse);
                vec3Mul__FR4vec3R4vec3R4vec3(RGBA, RGBA, vcol);
            } else {
                d = DotProduct__8Math3D_BFR4vec3R4vec3(w->lightDirMtx, nrm);

                if (d < 0.0f) {
                    d = 0.0f;
                }
                if (d > 1.0f) {
                    d = 1.0f;
                }
                vec4Scale__FR4vec4R4vec4f(RGBA, w->lightColor, d);
                diffuse = w->diffuse;
                vec4Add__FR4vec4R4vec4R4vec4(RGBA, RGBA, diffuse);
            }
            vec3Clamp__FR4vec4R4vec4ff(RGBA, RGBA, 0.0f, 255.0f);
            if (hide) {
                RGBA[0] = RGBA[1] = RGBA[2] = 0.0f;
                RGBA[3] = 255.0f;
            }
            if (sPointLights != NULL) {
                for (k = 0; k < sNumPointLights; k++) {
                    PBPOSLIGHTVU *l = &sPointLights[k];
                    f32 dp;
                    f32 len;
                    f32 att;

                    vec4Sub__FR4vec4R4vec4R4vec4(diff, l, in);
                    dp = DotProduct__8Math3D_BFR4vec3R4vec3(diff, nrm);
                    len = DotProduct__8Math3D_BFR4vec3R4vec3(diff, diff);
                    att = -(l->k * len - 1.0f);
                    if (dp > 0.0f && att > 0.0f) {
                        d = dp * (l->intensity * att) / len;

                        if (d > 1.0f) {
                            d = 1.0f;
                        }
                        vec4Scale__FR4vec4R4vec4f(lit, l->color, d);
                        lit[3] = 0.0f;
                        vec4Add__FR4vec4R4vec4R4vec4(RGBA, RGBA, lit);
                    }
                }
                vec3Clamp__FR4vec4R4vec4ff(RGBA, RGBA, 0.0f, 255.0f);
            }
            vec4FTOI__FPlR4vec4(icol, RGBA);
            flip = !flip;
            w->verts[j].color[0] = icol[0];
            w->verts[j].color[1] = icol[1];
            posData += posStride;
            uvData += uvStride;
            w->verts[j].color[2] = icol[2];
            w->verts[j].color[3] = icol[3];
            w->verts[j].uv0[0] = uv[0];
            w->verts[j].uv0[1] = uv[1];
            w->verts[j].uv1[0] = uv[2];
            w->verts[j].uv1[1] = uv[3];
            w->verts[j].pos[0] = pos[0];
            w->verts[j].pos[1] = pos[1];
            w->verts[j].pos[2] = -pos[2];
            w->verts[j].restart = restart;
            w->verts[j].tex = flip;
            nrmData += 2;
        }
        sFlushVertBuffer(w, n);
    }
    if (blend || sLightMapOn) {
        w->state = savedState;
        w->state2 = savedState2;
    }
    if (pb_draw_count == 0) {
        pb_draw_marker = -1;
    }
    pb_draw_count++;
}

/* pbSetDORegs (0x800C5598) */
s32 pbSetDORegs(s32 base, u32 texidx, s32 lodk, u32 lmidx, u32 zatr_flags, u32 model, f32 (*mtx)[4], u32 *geom, mbnode *node) {
    PBGLOBAL *pbg_p = pbg;
    DoRegs *oi = spaddr_doregs;
    s32 count = 0;
    s32 n;
    u32 diff;
    s32 old;
    s32 hasList;
    s32 hasArg;
    u8 unused[0x18]; /* never referenced, but the original frame has room for it */

    oi->nregs = 0;
    oi->o_clamp_ptr = 0;
    sRegsObjId = model;
    sRegsTex = texidx;
    if (node != NULL) {
        sRegsMatId = node->id;
    }
    if (oi->o_texidx != texidx || oi->o_lodk != lodk) {
        oi->o_texidx = texidx;
        oi->o_lodk = lodk;
        setTexInfo(oi, texidx);
    }
    if (node != NULL) {
        oi->mat = node;
        if (pbg_p->attribute_p->chrome_acos_mode != 0) {
            oi->ctrl |= 0x40;
        } else {
            oi->ctrl &= ~0x40;
        }
        if (lmidx != 0 && !(zatr_flags & 0x4000)) {
            s32 key = (u16)lmidx | (model << 16);
            oi->ctrl |= 2;
            if (oi->o_lm_m_idx != key) {
                oi->o_lm_m_idx = key;
                setLmapInfo(oi, model, lmidx);
                count = 8;
            }
            zatr_flags |= 0x2000;
        } else {
            oi->ctrl &= ~2;
            oi->o_lm_m_idx = -1;
        }
        old = oi->o_zatr_flags;
        if (old == -1) {
            diff = 0x189AF7C0;
        } else {
            diff = zatr_flags ^ old;
            diff |= (zatr_flags | old) & 0x181A0700;
        }
        oi->o_zatr_flags = zatr_flags;
        if (oi->o_ambient_add != node->ambient_add || (diff & 0x7100)) {
            diff &= ~0x7100;
            oi->o_ambient_add = node->ambient_add;
            setPrimColor(oi, zatr_flags, node);
        }
        if (diff & 0x100600) {
            diff &= ~0x100600;
            if (zatr_flags & 0x100600) {
                oi->node_color[3] = node->alpha;
                oi->ctrl |= 0x10;
            } else {
                oi->node_color[3] = 255.0f;
                oi->ctrl &= ~0x10;
            }
            oi->send_prim = 4;
        }
        if (diff & 0x10000000) {
            diff &= ~0x10000000;
            if (zatr_flags & 0x10000000) {
                oi->o_texsh_obj = &MB_tex_shift_node[node->tex_shift_idx];
                oi->send_prim = 4;
            } else if (oi->o_texsh_obj != NULL) {
                oi->o_texsh_obj = NULL;
                oi->send_prim = 4;
            }
        }
        if (diff & 0xA0000) {
            diff &= ~0xA0000;
            if (zatr_flags & 0xA0000) {
                oi->o_chrome_mtx = 1;
                oi->ctrl |= 0x20;
                setChrome(oi, 0, node, mtx);
                oi->o_lm_m_idx = -1;
                oi->o_zatr_flags = -1;
            } else {
                oi->o_chrome_mtx = 0;
                oi->ctrl &= ~0x20;
            }
        }
        if (diff & 0x8000000) {
            diff &= ~0x8000000;
            if (zatr_flags & 0x8000000) {
                oi->o_alt_tex = node->texaltidx;
                setupKeepA(oi, oi->o_alt_tex);
                oi->o_lm_m_idx = -1;
                count = 8;
                oi->ctrl |= 0x80;
            } else {
                oi->ctrl &= ~0x80;
                oi->o_alt_tex = 0;
            }
        }
        if (oi->o_zmod != node->zmod) {
            oi->o_zmod = node->zmod;
            oi->zmod = node->zmod * pbg_p->attribute_p->zmod_multiplier;
            oi->send_prim = 4;
        }
        if (diff != 0) {
            setPrimAlpha(oi, zatr_flags, diff, node);
        }
    } else if (oi->o_alt_tex != 0) {
        setupKeepA(oi, oi->o_alt_tex);
        count = 8;
    } else if (lmidx != 0) {
        s32 key = (u16)lmidx | (model << 16);
        if (oi->o_lm_m_idx != key) {
            oi->o_lm_m_idx = key;
            setLmapInfo(oi, model, lmidx);
            count = 8;
        }
    }
    n = oi->nregs;
    if (oi->send_prim != 0) {
        setTexShift(oi, (f32*)oi->o_texsh_tex, (f32*)oi->o_texsh_obj, oi->ctrl & 0x20);
        count += oi->send_prim;
        oi->send_prim = 0;
    }
    hasList = n ? 1 : 0;
    hasArg = mtx ? 2 : 0;
    oi->tex_nregs = n;
    count = hasArg + hasList + count;
    SetPerspectiveMode(1);
    SetViewportHeight(gVpScaleY);
    sDrawGeom(geom, mtx, oi, count);
    return 0;
}

/* pbInitDORegs (0x800C5B1C) */
void pbInitDORegs(void) {
    pbResetDORegs();
}

/* pbResetDORegs (0x800C5B3C) */

void pbResetDORegs(void) {
    DoRegs *p = spaddr_doregs;
    p->o_texidx = -1;
    p->o_lodk = -0x100;
    p->o_lm_m_idx = -1;
    p->o_zatr_flags = -1;
    p->o_clamp = -1;
    p->o_clamp_ptr = 0;
    p->o_texshift = 1;
    p->o_ambient_add = 0.0f;
    p->o_zmod = 0;
    p->o_chrome_mtx = 0;
    p->o_alt_tex = 0;
    p->send_prim = 4;
    p->node_color[0] = 128.0f;
    p->node_color[2] = 128.0f;
    p->node_color[1] = 128.0f;
    p->node_color[3] = 255.0f;
    p->tx_shift_muls = 256.0f;
    p->tx_shift_mult = 256.0f;
    p->tx_shift_adds = 0.0f;
    p->tx_shift_addt = 0.0f;
    p->alpha.w[1] = -1;
    p->alpha.w[0] = -1;
    p->test = -1;
    p->prim = -1;
    p->zmod = 0.0f;
    p->prim_pad = 0;
    p->ambient_add = 0.0f;
    p->intensity = 1.0f;
    p->prim = 0x302C4000;
    p->nlights = 0;
    p->light_ptr = 0;
    p->ctrl = 0;
    p->dbmode = 0;
    p->mat = 0;
    p->lm_test_alpha.w[0] = -1;
    p->lm_test_alpha.w[1] = -1;
    p->lm_tex0.w[1] = -1;
    p->lm_tex0.w[0] = -1;
    p->tex0.w[1] = -1;
    p->tex0.w[0] = -1;
    p->tex1.w[1] = -1;
    p->tex1.w[0] = -1;
    p->tex_nregs = 0;
    p->tex_pad = 0;
}

/* pbSetupPosLights (0x800C5C24) */

s32 pbSetupPosLights(s32 ptr, s32 node, f32 (*mtx)[4], f32 bnd_rad) {
    PBPOSLIGHTVU *lights;
    PBPOSLIGHTVU *dst;
    PBGLOBAL *p = pbg;
    PBPOSLIGHTVU *src;
    s32 i;
    s32 cnt;
    f32 imtx[4][4];
    f32 r;

    mat44InvRigid__FR5mat44R5mat44(imtx, mtx);
    lights = sPosLightList;
    cnt = 0;
    for (i = 0; i < p->attribute_p->nplights; i++) {
        src = &p->attribute_p->plights_vu[i];
        dst = &lights[cnt];
        vec4ApplyTrans__FR4vec4R4vec4R5mat44(dst, src, imtx);
        if (vec3LengthSquared__FR4vec3(dst) < (r = bnd_rad + p->attribute_p->plights_radius[i]) * r) {
            __as__4vec4FRC4vec4(dst->color, src->color);
            cnt++;
            dst->k = src->k;
        }
        if (cnt >= 12) {
            break;
        }
    }
    if (cnt != 0) {
        spaddr_doregs->light_ptr = sPosLightList;
        spaddr_doregs->nlights = cnt;
        return 0;
    }
    spaddr_doregs->light_ptr = 0;
    spaddr_doregs->nlights = 0;
    return 0;
}

/* setupKeepA (0x800C5D44) */

void setupKeepA(DoRegs *oi, s32 altidx) {
    ObjRegsWork *p = (ObjRegsWork *)rdb;
    s32 val;

    oi->lm_test_alpha.w[0] = 0x5C000;
    oi->lm_test_alpha.w[1] = 0x44;
    val = (altidx >> 16) << 16;
    oi->lm_test_alpha.w[1] = 0x44;
    p->defState2.m00 = __rlwimi(val, altidx, 0, 16, 31);
    p->defState2.alphaOn = 0;
    p->defState2.alphaRef = 0;
    p->defState2.srcFactor = 4;
    p->defState2.dstFactor = 5;
    p->defState2.alphaFunc = 0;
    p->defState2.zCmpEn = 1;
    p->defState2.zFunc = 6;
}

/* setChrome (0x800C5DA8) */

static inline f32 chromeSqrtf(f32 x) {
    static const f64 _half = 0.5;
    static const f64 _three = 3.0;
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline void clearReg(DoRegs *obj, s32 i) {
    obj->regs[i].w.lo = 0;
    obj->regs[i].w.hi = 0;
}

static inline f32 chromeAtan2(f32 y, f32 x) {
    return atan2(y, x);
}

static inline f32 chromeAtan(f32 x) {
    return atan(x);
}

s32 setChrome(DoRegs *oi, s32 unused, mbnode *node, f32 (*mtx)[4]) {
    f32 imtx[4][4];
    f32 look[4];
    f32 right[4];
    f32 up[4];
    f32 world_look[4];
    f32 world_right[4];
    f32 world_up[4];
    PBGLOBAL *g = pbg;
    s32 flags = 0;

    mat44InvRigid__FR5mat44R5mat44(imtx, mtx);
    if (texsh->m3C != 0) {
        texsh->m44++;
        if (texsh->m44 > 20) {
            s32 request;

            texsh->m44 = 0;
            request = texsh->m40;
            flags = request;
            if (request != 0) {
                bulletproof_printf("\n");
            }
        }
    } else {
        texsh->m44 = 1;
    }
    if (texsh->m1C != 0) {
        vec4Sub__FR4vec4R4vec4R4vec4(look, g->cwin_p->cam_pos, mtx[3]);
        vec4Cross__FR4vec4R4vec4R4vec4(right, look, g->cwin_p->cam_up);
        vec4Cross__FR4vec4R4vec4R4vec4(up, right, look);
        if (flags != 0) {
            if (flags & 1) {
                bulletproof_printf("w look=<%6.3Lf %6.3Lf %6.3Lf>  ", look[0], look[1], look[2]);
            }
            if (flags & 0x40) {
                bulletproof_printf("w up=<%6.3Lf %6.3Lf %6.3Lf>  ", up[0], up[1], up[2]);
            }
            if (flags & 2) {
                bulletproof_printf("w right=<%6.3Lf %6.3Lf %6.3Lf>  ", right[0], right[1], right[2]);
            }
        }
    } else {
        right[0] = 1.0f;
        right[1] = 0.0f;
        right[2] = 0.0f;
        up[0] = 0.0f;
        up[1] = 1.0f;
        up[2] = 0.0f;
        if (texsh->m20 != 0) {
            vec4Apply__FR4vec4R4vec4R5mat44(right, right, g->cwin_p->icamera);
            vec4Apply__FR4vec4R4vec4R5mat44(up, up, g->cwin_p->icamera);
        } else {
            vec4Apply__FR4vec4R4vec4R5mat44(right, right, g->cwin_p->camera);
            vec4Apply__FR4vec4R4vec4R5mat44(up, up, g->cwin_p->camera);
        }
        if (flags != 0) {
            if (flags & 0x80) {
                bulletproof_printf("c up=<%6.3Lf %6.3Lf %6.3Lf>  ", up[0], up[1], up[2]);
            }
            if (flags & 4) {
                bulletproof_printf("c right=<%6.3Lf %6.3Lf %6.3Lf>  ", right[0], right[1], right[2]);
            }
        }
    }
    if (texsh->m24 != 0) {
        vec4Normalize__FR4vec4R4vec4(right, right);
        vec4Normalize__FR4vec4R4vec4(up, up);
        vec4Normalize__FR4vec4R4vec4(look, look);
    }
    if (texsh->m18 != 0) {
        __as__4vec4FRC4vec4(world_right, right);
        __as__4vec4FRC4vec4(world_up, up);
        __as__4vec4FRC4vec4(world_look, look);
    }
    if (texsh->m20 != 0) {
        vec4Apply__FR4vec4R4vec4R5mat44(right, right, imtx);
        vec4Apply__FR4vec4R4vec4R5mat44(up, up, imtx);
    } else {
        vec4Apply__FR4vec4R4vec4R5mat44(right, right, mtx);
        vec4Apply__FR4vec4R4vec4R5mat44(up, up, mtx);
    }
    if (flags != 0) {
        if (flags & 0x100) {
            bulletproof_printf("m up=<%6.3Lf %6.3Lf %6.3Lf>  ", up[0], up[1], up[2]);
        }
        if (flags & 8) {
            bulletproof_printf("m right=<%6.3Lf %6.3Lf %6.3Lf>  ", right[0], right[1], right[2]);
        }
    }
    vec4Normalize__FR4vec4R4vec4(right, right);
    vec4Normalize__FR4vec4R4vec4(up, up);
    if (flags != 0) {
        if (flags & 0x200) {
            bulletproof_printf("nm up=<%6.3Lf %6.3Lf %6.3Lf>  ", up[0], up[1], up[2]);
        }
        if (flags & 0x10) {
            bulletproof_printf("nm right=<%6.3Lf %6.3Lf %6.3Lf>  ", right[0], right[1], right[2]);
        }
    }
    if (flags != 0) {
        if (flags & 0x400) {
            bulletproof_printf("s up=<%6.3Lf %6.3Lf %6.3Lf>  ", up[0], up[1], up[2]);
        }
        if (flags & 0x20) {
            bulletproof_printf("s right=<%6.3Lf %6.3Lf %6.3Lf>  ", right[0], right[1], right[2]);
        }
    }
    __as__4vec4FRC4vec4(sChromeS, right);
    __as__4vec4FRC4vec4(sChromeT, up);
    if (oi->o_clamp != 0) {
        Cmd *pair = oi->o_clamp_ptr;

        if (pair != NULL) {
            pair->w.hi = pair->w.lo = 0;
        } else {
            oi->o_clamp_ptr = &oi->regs[oi->nregs];
            clearReg(oi, oi->nregs);
            oi->reg_nums[oi->nregs] = 8;
            oi->nregs++;
        }
        oi->o_clamp = 0;
    }
    oi->send_prim = 4;
    if (texsh->m18 != 0) {
        g->cwin_p->cam_pitch = chromeAtan(
            world_look[1] / chromeSqrtf(world_look[0] * world_look[0] + world_look[2] * world_look[2]));
        g->cwin_p->cam_yaw = chromeAtan2(world_look[0], world_look[2]);
        if (flags & 0x2000) {
            bulletproof_printf("yaw,pitch= %4d %4d", (s32)(180.0 * g->cwin_p->cam_yaw / 3.141592654),
                        (s32)(180.0 * g->cwin_p->cam_pitch / 3.141592654));
        }
        g->cwin_p->cam_pitch *= 1.0 / 3.141592654;
        g->cwin_p->cam_yaw *= 1.0 / 6.283185308;
    }
    return 0;
}

/* setPrimAlpha / setPrimColor (0x800C6350) */

static inline void setPrimBlend(DoRegs *obj, ObjRegsWork *s, s32 big) {
    s64 v = big ? 0x48 : 0x44;
    if (obj->alpha.q != v) {
        if (big) {
            s->defState.srcFactor = 4;
            s->defState.dstFactor = 1;
        } else {
            s->defState.srcFactor = 4;
            s->defState.dstFactor = 5;
        }
        obj->alpha.q = v;
        obj->send_prim = 4;
    }
}

void setPrimAlpha(DoRegs *oi, s32 zatr_flags, s32 mask, mbnode *node) {
    PBGLOBAL *g = pbg;
    ObjRegsWork *s = (ObjRegsWork *)rdb;
    s32 mode;

    if (mask & 0x80) {
        s32 on = 0;
        void *val = (void *)((PBFRAMEBUF *)g->cfrm_p)->c1_zbuf[0].w[0]; /* ZBUF_1 (0x4E) */
        s32 i;
        if (zatr_flags & 0x80) {
            on = 1;
        }
        sZWriteEnable = 1;
        if (zatr_flags & 0x80) {
            sZWriteEnable = 0;
        }
        i = oi->nregs;
        oi->regs[i].w.lo = (s32)val;
        oi->regs[i].w.hi = on;
        oi->reg_nums[oi->nregs] = 0x4E;
        oi->nregs++;
    }
    if (mask & 0x40) {
        if (zatr_flags & 0x40) {
            mode = 0x3001D;
        } else {
            mode = 0x5001D;
        }
        oi->test = mode;
        oi->send_prim = 4;
        s->defState.alphaOn = 1;
        s->defState.alphaRef = 2;
        s->defState.zCmpEn = 1;
        s->defState.alphaFunc = 4;
        if (zatr_flags & 0x40) {
            s->defState.zFunc = 7;
        } else {
            s->defState.zFunc = 6;
        }
    }
    if (!(oi->ctrl & 2)) {
        setPrimBlend(oi, s, zatr_flags & 0x800000);
    }
}

void setPrimColor(DoRegs *oi, u32 zatr_flags, mbnode *node) {
    PBGLOBAL *g = pbg;
    f32 ofs = 1.0f;
    PB_LIGHTMOD *p;
    f32 scale;

    if (zatr_flags & 0x2000) {
        p = &g->attribute_p->lmod_lmap;
    } else if (zatr_flags & 0x5000) {
        p = &g->attribute_p->lmod_noshade;
        oi->ctrl |= 1;
    } else {
        ofs = 0.0f;
        p = &g->attribute_p->lmod_dlights;
        oi->ctrl &= ~1;
    }
    oi->ambient_add = ofs + (p->ambient_add + node->ambient_add);
    if (zatr_flags & 0x100) {
        scale = 0.50196081f * p->scale;
        oi->node_color[0] = ((node->color >> 16) & 0xFF) * scale;
        oi->node_color[1] = ((node->color >> 8) & 0xFF) * scale;
        oi->node_color[2] = (node->color & 0xFF) * scale;
        oi->ctrl |= 8;
    } else {
        scale = 128.0f * p->scale;
        oi->node_color[0] = scale;
        oi->node_color[2] = scale;
        oi->node_color[1] = scale;
        oi->ctrl &= ~8;
    }
    oi->send_prim = 4;
}

/* setTexShift (0x800C65E8) */

void setTexShift(DoRegs *oi, f32 *t, f32 *o, s32 chrome)
{
    s32 flag = 1;
    s32 dbg = 0;
    PBGLOBAL *g = pbg;
    f32 x, y;

    if (texsh->m44 == 0) {
        dbg = texsh->m40;
    }
    if (t == NULL) {
        if (o == NULL) {
            if (chrome == 0) {
                if (oi->o_texshift == 0) {
                    return;
                }
                flag = 0;
            }
            t = texsh_def;
        } else {
            t = o;
        }
    }
    if (chrome != 0) {
        if (texsh->m14 == 0 && texsh->m18 == 0) {
            g->cwin_p->cam_yaw = 0.0f;
            g->cwin_p->cam_pitch = 0.0f;
        }
        x = 0.5f * t[0] * texsh->f34;
        y = 0.5f * t[2] * texsh->f38;
        oi->tx_shift_muls = x;
        oi->tx_shift_mult = y;
        oi->tx_shift_adds = x + t[1] + g->cwin_p->cam_yaw * texsh->f30;
        oi->tx_shift_addt = y + t[3] + g->cwin_p->cam_pitch * texsh->f2C;
        if (dbg & 0x800) {
            bulletproof_printf("txsh: %6.2Lf %6.2Lf  %6.3Lf %6.3Lf  ", oi->tx_shift_muls, oi->tx_shift_mult, oi->tx_shift_adds, oi->tx_shift_addt);
        }
        if (dbg & 0x1000) {
            bulletproof_printf("\n");
        }
    } else {
        oi->tx_shift_muls = 256.0f * t[0];
        oi->tx_shift_mult = 256.0f * t[2];
        oi->tx_shift_adds = t[1];
        oi->tx_shift_addt = t[3];
    }
    oi->o_texshift = flag;
}

/* setTexInfo (0x800C677C) */

void setTexInfo(DoRegs *oi, u32 texidx) {
    PBGLOBAL *pbg_p = pbg;
    s32 n = oi->nregs;
    PBGLOBAL_MODEL *model = pbg_p->model_p;
    PBModelHeader *set = (PBModelHeader *)model->info[texidx >> 16].header;
    MBRomTexture *ent = &set->romtexs[texidx & 0xFFFF];
    s32 v;

    if (ent->flags & 0x100) {
        PBModelHeader *def = (PBModelHeader *)model->info[0].header;
        s32 idx = pb_default_tex_idx;
        ent = &def->romtexs[idx];
        v = def->texbits[idx];
    } else {
        v = set->texbits[texidx & 0xFFFF];
    }
    if (!v) {
        FatalErrorC("pbSetDODrawRegs: Texture not loaded", 0x800000);
    }
    oi->reg_nums[n] = 0x3F;
    n++;
    sDrawTexIds[0] = texidx;
    v = clampval[(ent->flags >> 2) & 3];
    if (oi->o_clamp != v) {
        oi->o_clamp = v;
        oi->o_clamp_ptr = &oi->regs[n];
        oi->regs[n].q = (u32)v;
        oi->reg_nums[n] = 8;
        n++;
    }
    oi->tex1.w[0] = (pbg_p->texture_p->mip_magfilter << 5) | ((pbg_p->texture_p->mip_minfilter & 1) << 6);
    oi->nregs = n;
    if (ent->flags & 0x40) {
        oi->send_prim = 4;
        oi->o_texsh_tex = &MB_tex_shift_tex[ent->TexShiftIdx];
    } else if (oi->o_texsh_tex != NULL) {
        oi->send_prim = 4;
        oi->o_texsh_tex = NULL;
    }
}

/* setLmapInfo (0x800C68F4), then the pbResetX/pbInitX setters of pbg' render, screen, stats and text
 * pointers */

void setLmapInfo(DoRegs *oi, s32 model, s32 lmidx) {
    ObjRegsWork *p = (ObjRegsWork *)rdb;

    oi->lm_test_alpha.w[0] = 0x5C000;
    oi->lm_test_alpha.w[1] = 0x89;
    oi->alpha.w[0] = pb_lm_tex_alpha_reg;
    p->defState2.m00 = __rlwimi(model << 16, lmidx, 0, 16, 31);
    p->defState2.alphaOn = 0;
    p->defState2.alphaRef = 0;
    p->defState2.srcFactor = 0;
    p->defState2.dstFactor = 4;
    p->defState2.alphaFunc = 0;
    p->defState2.zCmpEn = 1;
    p->defState2.zFunc = 6;
    p->defState.srcFactor = 4;
    p->defState.dstFactor = 5;
}
void pbResetRender(void) {
    PBGLOBAL *p = pbg;
    if (p->render_p == NULL) {
        p->render_p = &pb_global_render;
    }
}

void pbInitRender(void) {
    pbg->render_p = &pb_global_render;
}

void pbResetScreen(void) {
    PBGLOBAL *p = pbg;
    if (p->screen_p == NULL) {
        p->screen_p = &pb_global_screen;
    }
}

void pbInitScreen(void) {
    pbg->screen_p = &pb_global_screen;
}

void pbResetStats(void) {
    PBGLOBAL *p = pbg;
    if (p->stats_p == NULL) {
        p->stats_p = &pb_global_stats;
    }
}

void pbInitStats(void) {
    pbg->stats_p = &pb_global_stats;
}

void pbResetText(void) {
    PBGLOBAL *p = pbg;
    if (p->text_p == NULL) {
        p->text_p = &pb_global_text;
    }
}

void pbInitText(void) {
    pbg->text_p = &pb_global_text;
}

/* sSetTexture (0x800C6A10) */

/* model_p is Xbox PBGLOBAL_MODEL { count; PBMODELINFO info[21] (0x10 each) }: tbl + hi * 16 + 4 is
 * info[hi]'s model header. grp and owner are model headers (romtexs at 0x58; at 0x80 the 0x30-byte
 * records whose start goes to GXLoadTexObj). */
void sSetTexture(s32 TexIndex, s32 Stage) {
    u8 *tbl = (u8 *)pbg->model_p;
    s16 hi = (u32)TexIndex >> 16;
    s16 lo = TexIndex & 0xFFFF;
    u8 *grp = *(u8 **)(tbl + hi * 16 + 4);
    MBRomTexture *e = (MBRomTexture *)(*(u8 **)(grp + 0x58) + lo * 16);
    u8 *obj;
    u8 *owner;
    s16 idx;

    idx = e->index;
    if (idx != -1) {
        owner = *(u8 **)(tbl + e->model * 16 + 4);
        obj = *(u8 **)(owner + 0x80);
        obj += idx * 0x30;
        pbLoadTex(TexIndex);
        GXLoadTexObj(obj, Stage);
        sCurrentWidth = e->width;
        sCurrentHeight = e->height;
    }
}

/* pbTextureFormatTextureCache (0x800C6AB4) */

void pbTextureFormatTextureCache(s32 Mode) {
    if ((s8) sTexCacheFormatted == 0) {
        sTexCacheLast = -1;
        sTexCacheFormatted = 1;
    }
}

}
