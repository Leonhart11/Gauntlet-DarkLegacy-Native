/* game/pb/pb_objregs.c: 0x800c3f58-0x800c6ad4, merged from 20 single-function units. */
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
extern "C" {

/* ------------------------------------------------------------------ */
/* GX                                                                  */
/* ------------------------------------------------------------------ */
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

/* ------------------------------------------------------------------ */
/* module types                                                        */
/* ------------------------------------------------------------------ */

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

typedef struct PBPOSLIGHTVU {
    f32 pos[3];
    f32 k;
    f32 color[3];
    f32 intensity;
} PBPOSLIGHTVU;

/* material-state slice of the tree node (Xbox: struct mbnode) */
typedef struct Material {
    u8 pad0[0x50];
    u16 id;
    u8 pad52;
    u8 alpha;
    u8 pad54[4];
    s32 texaltidx;
    u8 pad5C[2];
    u8 tex_shift_idx;
    u8 pad5F[5];
    u32 color;
    s16 zmod;
    s16 ambient_add;
} Material;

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
 * TEXINFO tex 0x50, OBJINFO obj 0x70) are kept flat here. obj.node is a
 * struct mbnode * on Xbox; GC keeps a Material * there. */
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
    Material *mat;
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
    u8 pad0[0xF8];
    f32 unkF8[4];
    f32 unk108[4];
    f32 unk118[4];
    GfxEnv state;
    GfxEnv defState;
    GfxEnv state2;
    GfxEnv defState2;
    DrawVtx verts[(0x1F48 - 0x1A8) / 0x24];
    u8 pad1F30[0x1F48 - 0x1A8 - (0x1F48 - 0x1A8) / 0x24 * 0x24];
    f32 unk1F48[12];
    f32 unk1F78[4];
    f32 unk1F88[4][4];
    f32 unk1FC8[4][4];
} ObjRegsWork;

typedef struct ObjRegsUv {
    u32 words[0x3C];
    f32 scaleU;
    f32 scaleV;
    u32 padF8[2];
    f32 offU;
    f32 offV;
    f32 unk108;
    u32 unk10C;
} ObjRegsUv;

/* texture-shift / chrome context (*texsh) */
typedef struct TexShiftCtx {
    u8 pad0[0x14];
    s32 m14;
    s32 m18;
    s32 m1C;
    s32 m20;
    s32 m24;
    u8 pad28[4];
    f32 f2C;
    f32 f30;
    f32 f34;
    f32 f38;
    s32 m3C;
    s32 m40;
    s32 m44;
} TexShiftCtx;

typedef struct EnvBlk {
    u8 pad0[0x30];
    void *m30;
} EnvBlk;

/* gWinGlobals->attribute_p. Xbox: PBGLOBAL_ATTRIBUTE (GC env block 0x28 shorter) */
typedef struct PBGLOBAL_ATTRIBUTE {
    u8 pad0[0x78];
    f32 zmod_multiplier;
    s32 chrome_acos_mode;
    f32 lmod_noshade[2];
    f32 lmod_lmap[2];
    f32 lmod_dlights[2];
    u8 pad98[8];
    s32 nplights;
    u8 padA4[0x38];
    PBPOSLIGHTVU plights_vu[12];
    f32 plights_radius[12];
} PBGLOBAL_ATTRIBUTE;

typedef struct PBRomTex {
    u8 format;
    s8 model;
    u16 flags;
    u8 pad4[4];
    u16 tex_shift_idx;
    u16 width;
    u16 height;
    s16 index;
} PBRomTex;

typedef struct PBModelHeader {
    u8 pad0[0x58];
    PBRomTex *romtexs;
    u8 pad5C[0x1C];
    u8 *texbits;
    u8 pad7C[4];
    u8 *texinfo;
} PBModelHeader;

/* Xbox: PBMODELINFO (0x10) / PBGLOBAL_MODEL { count; info[21]; }. */
/* *gWinGlobals */
/* ------------------------------------------------------------------ */
/* data                                                                */
/* ------------------------------------------------------------------ */


/* The .bss block below is addressed by the drawing code as one ObjRegsWork view based at rdb. */
u8 rdb[0xF8];
f32 sChromeS[4];
f32 sChromeT[16];
u32 sDrawTexIds[0x18];
DrawVtx sVertBuffer[200];
PBPOSLIGHTVU sPosLightList[18];
ObjRegsUv ordb = {
    {
        0x00000000, 0x00000001, 0x00000000, 0x00000000, 0x00004000, 0x00040000,
        0x00080000, 0x00100000, 0x00200000, 0x00400000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        0x0000001C, 0x00000000, 0x00000000, 0x000001E1, 0x00000000, 0x00000000,
        0x00000000, 0x00000000, 0x00000001, 0x00000001, 0x00000001, 0x00000000,
        0x00000001, 0x00000001, 0x00000001, 0x00000000, 0x00000001, 0x3F800000,
        0x3F800000, 0xBF800000, 0xBF800000, 0x00000000, 0x0000280B, 0x00000001,
    },
    256.0f, 256.0f, { 0x0, 0x0 }, 0.0f, 0.0f, 1.0f, 0x0
};
f32 texsh_def[4] = { 1.0f, 0.0f, 1.0f, 0.0f };
s32 sCullModeTable[4] = { 0, 2, 1, 0 };

s32 pb_lm_tex_alpha_reg = 0x44;
DoRegs *spaddr_doregs = (DoRegs *)rdb;
TexShiftCtx *texsh = (TexShiftCtx *)&ordb.words[0x2A];
f32 sIntensity = 1.0f;
u8 sZWriteEnable = 1;
DrawVtx *sVertBufferPtr = sVertBuffer;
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
f32 sObjRegM40;
s32 sObjRegM44;
f64 sObjRegR30;
f32 sZMod;
f32 sZMod1;
s32 sLmapRegR00Lo;
s32 sLmapRegR00Hi;
f64 sLmapRegR08;
f64 sObjRegR60;
f64 sObjRegR50;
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
f32 sVpHeightScale;
s8 sVpHeightInit;
s32 pb_global_render[2];
s32 pb_global_screen[2];
s32 pb_global_stats[2];
s32 pb_global_text[2];


/* ------------------------------------------------------------------ */
/* functions                                                           */
/* ------------------------------------------------------------------ */
f32 atan2(f32, f32);
f32 atan(f32);

/* g3d/g3dMath3D.cpp, by mangled C++ name; that unit has no header. */
f32 DotProduct__8Math3D_BFR4vec3R4vec3(void *, void *);
void vec3Div__FR4vec3R4vec3f(void *, void *, f32);
void vec4Div__FR4vec4R4vec4f(void *, void *, f32);
void vec3Mul__FR4vec3R4vec3R4vec3(void *, void *, void *);
void vec4Mul__FR4vec4R4vec4R4vec4(void *, void *, void *);
void vec4Sub__FR4vec4R4vec4R4vec4(void *, void *, void *);
void vec4Add__FR4vec4R4vec4R4vec4(void *, void *, void *);
void vec3Scale__FR4vec3R4vec3f(void *, void *, f32);
void vec4Scale__FR4vec4R4vec4f(void *, void *, f32);
void vec4FTOI__FPlR4vec4(void *, void *);
void __as__4vec4FRC4vec4(void *, const void *);
void vec3Clamp__FR4vec4R4vec4ff(f32 *, f32 *, f32, f32);
void vec4Cross__FR4vec4R4vec4R4vec4(void *, void *, void *);
void vec4Apply__FR4vec4R4vec4R5mat44(void *, void *, f32 (*)[4]);
void vec4Normalize__FR4vec4R4vec4(void *, void *);
void mat44InvRigid__FR5mat44R5mat44(f32 (*dst)[4], void *src);
void vec4ApplyTrans__FR4vec4R4vec4R5mat44(void *dst, void *src, f32 (*mtx)[4]);
f32 vec3LengthSquared__FR4vec3(void *arg0);

void pbDrawVerts(s32, DrawVtx *);
void sSetGFXEnv(GfxEnv *);
void SetViewportHeight(f32);
void SetPerspectiveMode(s32);
void SetCullMode(s32);
void SetVertexFormat(s32);
void SetMultiPassTextureParams(s32);
void sDrawGeom(u32 *dl, void *mtx, DoRegs *p, u32 mode);
void pbResetDORegs(void);
void setupKeepA(DoRegs *ctx, s32 arg1);
s32 setChrome(DoRegs *obj, s32 arg1, Material *mat, f32 (*mtx)[4]);
void setPrimAlpha(DoRegs *obj, s32 flags, s32 mask, Material *mat);
void setPrimColor(DoRegs *obj, u32 flags, Material *src);
void setTexShift(DoRegs *obj, f32 *a, f32 *b, s32 c);
void setTexInfo(DoRegs *ctx, u32 id);
void setLmapInfo(DoRegs *ctx, s32 arg1, s32 arg2);

/* pbDrawVerts (0x800C3F58) */
void pbDrawVerts(s32 n, DrawVtx *v) {
    s32 i;
    s32 tex;
    if (n >= 3) {
        tex = v->tex + 1;
        if (tex != sCullMode) {
            sCullMode = tex;
            GXSetCullMode(sCullModeTable[tex]);
        }
        GXBegin(0x98, 0, n);
        for (i = 0; i < n; i++) {
            GXPosition3f32(v[i].pos[0], v[i].pos[1], v[i].pos[2]);
            GXColor4u8(v[i].color[0], v[i].color[1], v[i].color[2], v[i].color[3]);
            GXTexCoord2f32(v[i].uv0[0], v[i].uv0[1]);
            if (sVtxFormat == 1) {
                GXTexCoord2f32(v[i].uv1[0], v[i].uv1[1]);
            }
        }
    }
}

/* sSetGFXEnv (0x800C40B8) */
/* needs dont_inline on: stops sDrawGeom from inlining sSetGFXEnv ; no pragma-free source found */
#pragma push
#pragma dont_inline on
void sSetGFXEnv(GfxEnv *arg0) {
    pbSetTexture(arg0->m00, 0);
    GXSetZCompLoc(arg0->alphaOn == 0 || arg0->alphaFunc == 7);
    if (arg0->alphaOn != 0) {
        GXSetAlphaCompare(arg0->alphaFunc, arg0->alphaRef, 0, 7, 0);
    } else {
        GXSetAlphaCompare(7, 0, 0, 7, 0);
    }
    GXSetZMode(arg0->zCmpEn, arg0->zFunc, sZWriteEnable);
    if (arg0->blendOn != 0) {
        GXSetBlendMode(1, arg0->srcFactor, arg0->dstFactor, 0);
    } else {
        GXSetBlendMode(0, 0, 0, 0);
    }
    GXSetColorUpdate(arg0->colorUpd);
    GXSetAlphaUpdate(arg0->alphaUpd);
}
#pragma pop

/* SetViewportHeight (0x800C41A8) */
void SetViewportHeight(f32 x) {
    f32 *p0;
    f32 *p1;
    f32 *p2;
    f32 *p3;

    if (sVpHeightInit == 0) {
        sVpHeightInit = 1;
        sVpHeightScale = 1.0f;
    }
    if (x != sVpHeightScale) {
        sVpHeightScale = x;
        p0 = &gScreenData[0];
        p1 = &gScreenData[1];
        p2 = &gScreenData[2];
        p3 = &gScreenData[3];
        GXSetViewport(*p0, *p1, *p2, x * *p3, gScreenData[4], gScreenData[5]);
        GXSetScissor(__cvt_fp2unsigned(*p0), __cvt_fp2unsigned(*p1), __cvt_fp2unsigned(*p2), __cvt_fp2unsigned(x * *p3));
    }
}

/* SetPerspectiveMode (0x800C4278) */
void SetPerspectiveMode(s32 arg0) {
    if (!sPerspModeInit) {
        sPerspMode = 0;
        sPerspModeInit = 1;
    }
    if (arg0 != sPerspMode) {
        sPerspMode = arg0;
        if (arg0 == 0) {
            GXSetProjection(orthoProjMtx, 1);
        } else {
            GXSetProjection(gPerspProjMtx, 0);
        }
    }
}

/* SetCullMode (0x800C42EC) */
void SetCullMode(s32 arg0) {
    if (arg0 != sCullMode) {
        sCullMode = arg0;
        GXSetCullMode(sCullModeTable[arg0]);
    }
}

/* SetVertexFormat (0x800C4330) */
void SetVertexFormat(s32 mode) {
    s32 a;
    s32 b;
    s32 c;
    s32 d;

    if (mode != sVtxFormat) {
        sVtxFormat = mode;
        a = 1;
        b = 1;
        c = 0;
        d = 1;
        switch (mode) {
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

void SetMultiPassTextureParams(s32 arg0) {
    s32 mode;
    s32 prev;

    prev = sNumTevStages;
    if (arg0 != prev) {
        sNumTevStages = arg0;
        mode = 1;
        switch (arg0) {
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
            pbDrawVerts(k - start, (DrawVtx *)((u8 *)w->verts + start * 0x24));
            start = k - 1;
        }
    }
    pbDrawVerts(count - start, (DrawVtx *)((u8 *)w->verts + start * 0x24));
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

void sDrawGeom(u32 *dl, void *mtx, DoRegs *p, u32 mode) {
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
    f32 color[4];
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

    sObjRegR60 = p->tex0.d;
    w->state.m00 = w->defState.m00;
    sObjRegR50 = p->tex1.d;
    blend = (p->ctrl & 0x80) != 0;
    w->defState.blendOn = 1;
    w->defState.colorUpd = 1;
    w->defState.alphaUpd = 0;
    if (mode & 4) {
        sZMod = p->zmod;
        sObjRegM40 = p->test;
        sAmbientAdd = p->ambient_add;
        sIntensity = p->intensity;
        uvw->offU = p->tx_shift_adds;
        uvw->offV = p->tx_shift_addt;
        sObjRegM44 = p->prim;
        sObjRegR30 = p->alpha.d;
        __as__4vec4FRC4vec4(w->unk118, p->node_color);
        uvw->scaleU = p->tx_shift_muls;
        uvw->scaleV = p->tx_shift_mult;
        w->state = w->defState;
    }
    if (mode & 8) {
        sLmapRegR00Lo = p->lm_test_alpha.w[0];
        sLmapRegR00Hi = p->lm_test_alpha.w[1];
        sLmapRegR08 = p->lm_tex0.d;
        w->state2 = w->defState2;
    }
    if (mtx != NULL) {
        sceSamp0InversMatrix(m, (f32 (*)[4]) mtx);
        sceSamp0MulMatrix(w->unk1F88, gCameraMtx, m);
        sceSamp0MulMatrix(w->unk1FC8, gLightDirMtx, m);
        __as__4vec4FRC4vec4(w->unk1F48, gLightColorMtx[0]);
        diffuse = w->unk1F78;
        __as__4vec4FRC4vec4(diffuse, w->unk118);
        sPointLights = p->light_ptr;
        sNumPointLights = p->nlights;
        sDoChrome = (p->ctrl & 0x20) != 0;
        sZMod1 = sZMod;
        sCtrl = p->ctrl;
        __as__4vec4FRC4vec4(amb, gLightColorMtx[3]);
        vec4Mul__FR4vec4R4vec4R4vec4(w->unk1F48, w->unk1F48, diffuse);
        sLightMapOn = (p->ctrl & 2) != 0;
        if (!sLightMapOn) {
            for (i = 0; i < 3; i++) {
                amb[i] += sAmbientAdd;
            }
            if (!(p->ctrl & 1)) {
                vec3Mul__FR4vec3R4vec3R4vec3(diffuse, diffuse, amb);
            } else {
                vec3Scale__FR4vec3R4vec3f(diffuse, diffuse, sAmbientAdd);
                vec4Sub__FR4vec4R4vec4R4vec4(w->unk1F48, w->unk1F48, w->unk1F48);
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
    count = Swap32(dl[0]);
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
        tag = Swap32(dl[i]);
        if (tag == 0) {
            break;
        }
        hdr = &dl[i + 1];
        n = Swap32(hdr[0]);
        scale = SwapF32(*(f32 *)&hdr[2]);
        posPtr = (u8 *)&dl[i + 6];
        i += 5;
        flip = 1.0f == scale;
        posFmt = Swap32(dl[i]);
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
        nrmFmt = Swap32(dl[i]);
        nrmPtr = (u8 *)&dl[i + 1];
        i += ((n * 16 + 0x1F) >> 5) + 1;
        colPtr = 0;
        colFmt = Swap32(dl[i]);
        if ((colFmt & 0xFFF) == 3) {
            colPtr = (u16 *)&dl[i + 1];
            i += ((n * 16 + 0x1F) >> 5) + 1;
        }
        uvFmt = Swap32(dl[i]);
        uvType = uvFmt >> 24;
        uvPtr = (u8 *)&dl[i + 1];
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
        endTag = Swap32(dl[i]);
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
                vec4Mul__FR4vec4R4vec4R4vec4(a, w->unkF8, nrm);
                vec4Mul__FR4vec4R4vec4R4vec4(b, w->unk108, nrm);
                uv[0] = a[2] + (a[0] + a[1]);
                uv[1] = b[2] + (b[0] + b[1]);
                if (sCtrl & 0x40) {
                    uv[0] = 0.6f * uv[0] + 0.4f * (uv[0] * (uv[0] * uv[0]));
                    uv[1] = 0.6f * uv[1] + 0.4f * (uv[1] * (uv[1] * uv[1]));
                }
            }
            uv[0] = uv[0] * uvw->scaleU + uvw->offU;
            uv[1] = uv[1] * uvw->scaleV + uvw->offV;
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
            sceSamp0MultVec(pos, w->unk1F88, in);
            pos[2] += sZMod1 / -8388735.0f;
            if (sLightMapOn) {
                diffuse = w->unk1F78;
                __as__4vec4FRC4vec4(color, diffuse);
                vec3Mul__FR4vec3R4vec3R4vec3(color, color, vcol);
            } else {
                d = DotProduct__8Math3D_BFR4vec3R4vec3(w->unk1FC8, nrm);

                if (d < 0.0f) {
                    d = 0.0f;
                }
                if (d > 1.0f) {
                    d = 1.0f;
                }
                vec4Scale__FR4vec4R4vec4f(color, w->unk1F48, d);
                diffuse = w->unk1F78;
                vec4Add__FR4vec4R4vec4R4vec4(color, color, diffuse);
            }
            vec3Clamp__FR4vec4R4vec4ff(color, color, 0.0f, 255.0f);
            if (hide) {
                color[0] = color[1] = color[2] = 0.0f;
                color[3] = 255.0f;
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
                        vec4Add__FR4vec4R4vec4R4vec4(color, color, lit);
                    }
                }
                vec3Clamp__FR4vec4R4vec4ff(color, color, 0.0f, 255.0f);
            }
            vec4FTOI__FPlR4vec4(icol, color);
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
s32 pbSetDORegs(s32 a, u32 b, s32 c, u32 d, u32 flags, u32 id, f32 (*g)[4], u32 *h, Material *mat) {
    PBGLOBAL *mgr = gWinGlobals;
    DoRegs *ctx = spaddr_doregs;
    s32 count = 0;
    s32 n;
    u32 diff;
    s32 old;
    s32 hasList;
    s32 hasArg;
    u8 unused[0x18]; /* never referenced, but the original frame has room for it */

    ctx->nregs = 0;
    ctx->o_clamp_ptr = 0;
    sRegsObjId = id;
    sRegsTex = b;
    if (mat != NULL) {
        sRegsMatId = mat->id;
    }
    if (ctx->o_texidx != b || ctx->o_lodk != c) {
        ctx->o_texidx = b;
        ctx->o_lodk = c;
        setTexInfo(ctx, b);
    }
    if (mat != NULL) {
        ctx->mat = mat;
        if (mgr->attribute_p->chrome_acos_mode != 0) {
            ctx->ctrl |= 0x40;
        } else {
            ctx->ctrl &= ~0x40;
        }
        if (d != 0 && !(flags & 0x4000)) {
            s32 key = (u16)d | (id << 16);
            ctx->ctrl |= 2;
            if (ctx->o_lm_m_idx != key) {
                ctx->o_lm_m_idx = key;
                setLmapInfo(ctx, id, d);
                count = 8;
            }
            flags |= 0x2000;
        } else {
            ctx->ctrl &= ~2;
            ctx->o_lm_m_idx = -1;
        }
        old = ctx->o_zatr_flags;
        if (old == -1) {
            diff = 0x189AF7C0;
        } else {
            diff = flags ^ old;
            diff |= (flags | old) & 0x181A0700;
        }
        ctx->o_zatr_flags = flags;
        if (ctx->o_ambient_add != mat->ambient_add || (diff & 0x7100)) {
            diff &= ~0x7100;
            ctx->o_ambient_add = mat->ambient_add;
            setPrimColor(ctx, flags, mat);
        }
        if (diff & 0x100600) {
            diff &= ~0x100600;
            if (flags & 0x100600) {
                ctx->node_color[3] = mat->alpha;
                ctx->ctrl |= 0x10;
            } else {
                ctx->node_color[3] = 255.0f;
                ctx->ctrl &= ~0x10;
            }
            ctx->send_prim = 4;
        }
        if (diff & 0x10000000) {
            diff &= ~0x10000000;
            if (flags & 0x10000000) {
                ctx->o_texsh_obj = &gMBUVScaleAdd[mat->tex_shift_idx];
                ctx->send_prim = 4;
            } else if (ctx->o_texsh_obj != NULL) {
                ctx->o_texsh_obj = NULL;
                ctx->send_prim = 4;
            }
        }
        if (diff & 0xA0000) {
            diff &= ~0xA0000;
            if (flags & 0xA0000) {
                ctx->o_chrome_mtx = 1;
                ctx->ctrl |= 0x20;
                setChrome(ctx, 0, mat, g);
                ctx->o_lm_m_idx = -1;
                ctx->o_zatr_flags = -1;
            } else {
                ctx->o_chrome_mtx = 0;
                ctx->ctrl &= ~0x20;
            }
        }
        if (diff & 0x8000000) {
            diff &= ~0x8000000;
            if (flags & 0x8000000) {
                ctx->o_alt_tex = mat->texaltidx;
                setupKeepA(ctx, ctx->o_alt_tex);
                ctx->o_lm_m_idx = -1;
                count = 8;
                ctx->ctrl |= 0x80;
            } else {
                ctx->ctrl &= ~0x80;
                ctx->o_alt_tex = 0;
            }
        }
        if (ctx->o_zmod != mat->zmod) {
            ctx->o_zmod = mat->zmod;
            ctx->zmod = mat->zmod * mgr->attribute_p->zmod_multiplier;
            ctx->send_prim = 4;
        }
        if (diff != 0) {
            setPrimAlpha(ctx, flags, diff, mat);
        }
    } else if (ctx->o_alt_tex != 0) {
        setupKeepA(ctx, ctx->o_alt_tex);
        count = 8;
    } else if (d != 0) {
        s32 key = (u16)d | (id << 16);
        if (ctx->o_lm_m_idx != key) {
            ctx->o_lm_m_idx = key;
            setLmapInfo(ctx, id, d);
            count = 8;
        }
    }
    n = ctx->nregs;
    if (ctx->send_prim != 0) {
        setTexShift(ctx, (f32*)ctx->o_texsh_tex, (f32*)ctx->o_texsh_obj, ctx->ctrl & 0x20);
        count += ctx->send_prim;
        ctx->send_prim = 0;
    }
    hasList = n ? 1 : 0;
    hasArg = g ? 2 : 0;
    ctx->tex_nregs = n;
    count = hasArg + hasList + count;
    SetPerspectiveMode(1);
    SetViewportHeight(gVpScaleY);
    sDrawGeom(h, g, ctx, count);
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

s32 pbSetupPosLights(s32 arg0, s32 arg1, f32 (*arg2)[4], f32 radius) {
    PBPOSLIGHTVU *lights;
    PBPOSLIGHTVU *dst;
    PBGLOBAL *p = gWinGlobals;
    PBPOSLIGHTVU *src;
    s32 i;
    s32 count;
    f32 mtx[4][4];
    f32 r;

    mat44InvRigid__FR5mat44R5mat44(mtx, arg2);
    lights = sPosLightList;
    count = 0;
    for (i = 0; i < p->attribute_p->nplights; i++) {
        src = &p->attribute_p->plights_vu[i];
        dst = &lights[count];
        vec4ApplyTrans__FR4vec4R4vec4R5mat44(dst, src, mtx);
        if (vec3LengthSquared__FR4vec3(dst) < (r = radius + p->attribute_p->plights_radius[i]) * r) {
            __as__4vec4FRC4vec4(dst->color, src->color);
            count++;
            dst->k = src->k;
        }
        if (count >= 12) {
            break;
        }
    }
    if (count != 0) {
        spaddr_doregs->light_ptr = sPosLightList;
        spaddr_doregs->nlights = count;
        return 0;
    }
    spaddr_doregs->light_ptr = 0;
    spaddr_doregs->nlights = 0;
    return 0;
}

/* setupKeepA (0x800C5D44) */

void setupKeepA(DoRegs *arg0, s32 arg1) {
    ObjRegsWork *p = (ObjRegsWork *)rdb;
    s32 val;

    arg0->lm_test_alpha.w[0] = 0x5C000;
    arg0->lm_test_alpha.w[1] = 0x44;
    val = (arg1 >> 16) << 16;
    arg0->lm_test_alpha.w[1] = 0x44;
    p->defState2.m00 = __rlwimi(val, arg1, 0, 16, 31);
    p->defState2.alphaOn = 0;
    p->defState2.alphaRef = 0;
    p->defState2.srcFactor = 4;
    p->defState2.dstFactor = 5;
    p->defState2.alphaFunc = 0;
    p->defState2.zCmpEn = 1;
    p->defState2.zFunc = 6;
}

/* setChrome (0x800C5DA8) */

static inline f32 sqrtf_800C5DA8(f32 x) {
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

static inline void ClearEntry_800C5DA8(DoRegs *obj, s32 i) {
    obj->regs[i].w.lo = 0;
    obj->regs[i].w.hi = 0;
}

static inline f32 Atan2_800C5DA8(f32 y, f32 x) {
    return atan2(y, x);
}

static inline f32 Atan_800C5DA8(f32 x) {
    return atan(x);
}

s32 setChrome(DoRegs *obj, s32 arg1, Material *mat, f32 (*mtx)[4]) {
    f32 inv[4][4];
    f32 look[4];
    f32 right[4];
    f32 up[4];
    f32 savedLook[4];
    f32 savedRight[4];
    f32 savedUp[4];
    PBGLOBAL *g = gWinGlobals;
    s32 flags = 0;

    mat44InvRigid__FR5mat44R5mat44(inv, mtx);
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
        __as__4vec4FRC4vec4(savedRight, right);
        __as__4vec4FRC4vec4(savedUp, up);
        __as__4vec4FRC4vec4(savedLook, look);
    }
    if (texsh->m20 != 0) {
        vec4Apply__FR4vec4R4vec4R5mat44(right, right, inv);
        vec4Apply__FR4vec4R4vec4R5mat44(up, up, inv);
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
    if (obj->o_clamp != 0) {
        Cmd *pair = obj->o_clamp_ptr;

        if (pair != NULL) {
            pair->w.hi = pair->w.lo = 0;
        } else {
            obj->o_clamp_ptr = &obj->regs[obj->nregs];
            ClearEntry_800C5DA8(obj, obj->nregs);
            obj->reg_nums[obj->nregs] = 8;
            obj->nregs++;
        }
        obj->o_clamp = 0;
    }
    obj->send_prim = 4;
    if (texsh->m18 != 0) {
        g->cwin_p->cam_pitch = Atan_800C5DA8(
            savedLook[1] / sqrtf_800C5DA8(savedLook[0] * savedLook[0] + savedLook[2] * savedLook[2]));
        g->cwin_p->cam_yaw = Atan2_800C5DA8(savedLook[0], savedLook[2]);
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

void setPrimAlpha(DoRegs *obj, s32 flags, s32 mask, Material *mat) {
    PBGLOBAL *g = gWinGlobals;
    ObjRegsWork *s = (ObjRegsWork *)rdb;
    s32 mode;

    if (mask & 0x80) {
        s32 on = 0;
        void *val = ((EnvBlk *)g->cfrm_p)->m30;
        s32 i;
        if (flags & 0x80) {
            on = 1;
        }
        sZWriteEnable = 1;
        if (flags & 0x80) {
            sZWriteEnable = 0;
        }
        i = obj->nregs;
        obj->regs[i].w.lo = (s32)val;
        obj->regs[i].w.hi = on;
        obj->reg_nums[obj->nregs] = 0x4E;
        obj->nregs++;
    }
    if (mask & 0x40) {
        if (flags & 0x40) {
            mode = 0x3001D;
        } else {
            mode = 0x5001D;
        }
        obj->test = mode;
        obj->send_prim = 4;
        s->defState.alphaOn = 1;
        s->defState.alphaRef = 2;
        s->defState.zCmpEn = 1;
        s->defState.alphaFunc = 4;
        if (flags & 0x40) {
            s->defState.zFunc = 7;
        } else {
            s->defState.zFunc = 6;
        }
    }
    if (!(obj->ctrl & 2)) {
        setPrimBlend(obj, s, flags & 0x800000);
    }
}

void setPrimColor(DoRegs *obj, u32 flags, Material *src) {
    PBGLOBAL *g = gWinGlobals;
    f32 ofs = 1.0f;
    f32 *p;
    f32 scale;

    if (flags & 0x2000) {
        p = g->attribute_p->lmod_lmap;
    } else if (flags & 0x5000) {
        p = g->attribute_p->lmod_noshade;
        obj->ctrl |= 1;
    } else {
        ofs = 0.0f;
        p = g->attribute_p->lmod_dlights;
        obj->ctrl &= ~1;
    }
    obj->ambient_add = ofs + (p[1] + src->ambient_add);
    if (flags & 0x100) {
        scale = 0.50196081f * p[0];
        obj->node_color[0] = ((src->color >> 16) & 0xFF) * scale;
        obj->node_color[1] = ((src->color >> 8) & 0xFF) * scale;
        obj->node_color[2] = (src->color & 0xFF) * scale;
        obj->ctrl |= 8;
    } else {
        scale = 128.0f * p[0];
        obj->node_color[0] = scale;
        obj->node_color[2] = scale;
        obj->node_color[1] = scale;
        obj->ctrl &= ~8;
    }
    obj->send_prim = 4;
}

/* setTexShift (0x800C65E8) */

void setTexShift(DoRegs *obj, f32 *a, f32 *b, s32 c)
{
    s32 flag = 1;
    s32 dbg = 0;
    PBGLOBAL *g = gWinGlobals;
    f32 x, y;

    if (texsh->m44 == 0) {
        dbg = texsh->m40;
    }
    if (a == NULL) {
        if (b == NULL) {
            if (c == 0) {
                if (obj->o_texshift == 0) {
                    return;
                }
                flag = 0;
            }
            a = texsh_def;
        } else {
            a = b;
        }
    }
    if (c != 0) {
        if (texsh->m14 == 0 && texsh->m18 == 0) {
            g->cwin_p->cam_yaw = 0.0f;
            g->cwin_p->cam_pitch = 0.0f;
        }
        x = 0.5f * a[0] * texsh->f34;
        y = 0.5f * a[2] * texsh->f38;
        obj->tx_shift_muls = x;
        obj->tx_shift_mult = y;
        obj->tx_shift_adds = x + a[1] + g->cwin_p->cam_yaw * texsh->f30;
        obj->tx_shift_addt = y + a[3] + g->cwin_p->cam_pitch * texsh->f2C;
        if (dbg & 0x800) {
            bulletproof_printf("txsh: %6.2Lf %6.2Lf  %6.3Lf %6.3Lf  ", obj->tx_shift_muls, obj->tx_shift_mult, obj->tx_shift_adds, obj->tx_shift_addt);
        }
        if (dbg & 0x1000) {
            bulletproof_printf("\n");
        }
    } else {
        obj->tx_shift_muls = 256.0f * a[0];
        obj->tx_shift_mult = 256.0f * a[2];
        obj->tx_shift_adds = a[1];
        obj->tx_shift_addt = a[3];
    }
    obj->o_texshift = flag;
}

/* setTexInfo (0x800C677C) */

void setTexInfo(DoRegs *ctx, u32 id) {
    PBGLOBAL *mgr = gWinGlobals;
    s32 n = ctx->nregs;
    PBGLOBAL_MODEL *model = mgr->model_p;
    PBModelHeader *set = (PBModelHeader *)model->info[id >> 16].header;
    PBRomTex *ent = &set->romtexs[id & 0xFFFF];
    s32 v;

    if (ent->flags & 0x100) {
        PBModelHeader *def = (PBModelHeader *)model->info[0].header;
        s32 idx = sDefaultTexIndex;
        ent = &def->romtexs[idx];
        v = def->texbits[idx];
    } else {
        v = set->texbits[id & 0xFFFF];
    }
    if (!v) {
        FatalError("pbSetDODrawRegs: Texture not loaded", 0x800000);
    }
    ctx->reg_nums[n] = 0x3F;
    n++;
    sDrawTexIds[0] = id;
    v = clampval[(ent->flags >> 2) & 3];
    if (ctx->o_clamp != v) {
        ctx->o_clamp = v;
        ctx->o_clamp_ptr = &ctx->regs[n];
        ctx->regs[n].q = (u32)v;
        ctx->reg_nums[n] = 8;
        n++;
    }
    ctx->tex1.w[0] = (mgr->texture_p->mip_magfilter << 5) | ((mgr->texture_p->mip_minfilter & 1) << 6);
    ctx->nregs = n;
    if (ent->flags & 0x40) {
        ctx->send_prim = 4;
        ctx->o_texsh_tex = &gMBTexScroll[ent->tex_shift_idx];
    } else if (ctx->o_texsh_tex != NULL) {
        ctx->send_prim = 4;
        ctx->o_texsh_tex = NULL;
    }
}

/* setLmapInfo and gWinGlobals hook setters (0x800C68F4) */

void setLmapInfo(DoRegs *arg0, s32 arg1, s32 arg2) {
    ObjRegsWork *p = (ObjRegsWork *)rdb;

    arg0->lm_test_alpha.w[0] = 0x5C000;
    arg0->lm_test_alpha.w[1] = 0x89;
    arg0->alpha.w[0] = pb_lm_tex_alpha_reg;
    p->defState2.m00 = __rlwimi(arg1 << 16, arg2, 0, 16, 31);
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
    PBGLOBAL *p = gWinGlobals;
    if (p->render_p == NULL) {
        p->render_p = &pb_global_render;
    }
}

void pbInitRender(void) {
    gWinGlobals->render_p = &pb_global_render;
}

void pbResetScreen(void) {
    PBGLOBAL *p = gWinGlobals;
    if (p->screen_p == NULL) {
        p->screen_p = &pb_global_screen;
    }
}

void pbInitScreen(void) {
    gWinGlobals->screen_p = &pb_global_screen;
}

void pbResetStats(void) {
    PBGLOBAL *p = gWinGlobals;
    if (p->stats_p == NULL) {
        p->stats_p = &pb_global_stats;
    }
}

void pbInitStats(void) {
    gWinGlobals->stats_p = &pb_global_stats;
}

void pbResetText(void) {
    PBGLOBAL *p = gWinGlobals;
    if (p->text_p == NULL) {
        p->text_p = &pb_global_text;
    }
}

void pbInitText(void) {
    gWinGlobals->text_p = &pb_global_text;
}

/* sSetTexture (0x800C6A10) */

/* grp and owner are MODELHEADERs (romtexs at 0x58, the GX texture objects at 0x80) */
void sSetTexture(s32 arg0, s32 arg1) {
    u8 *tbl = (u8 *)gWinGlobals->model_p;
    s16 hi = (u32)arg0 >> 16;
    s16 lo = arg0 & 0xFFFF;
    u8 *grp = *(u8 **)(tbl + hi * 16 + 4);
    PBRomTex *e = (PBRomTex *)(*(u8 **)(grp + 0x58) + lo * 16);
    u8 *obj;
    u8 *owner;
    s16 idx;

    idx = e->index;
    if (idx != -1) {
        owner = *(u8 **)(tbl + e->model * 16 + 4);
        obj = *(u8 **)(owner + 0x80);
        obj += idx * 0x30;
        pbLoadTex(arg0);
        GXLoadTexObj(obj, arg1);
        sCurrentWidth = e->width;
        sCurrentHeight = e->height;
    }
}

/* pbTextureFormatTextureCache (0x800C6AB4) */

void pbTextureFormatTextureCache(s32 unused) {
    if ((s8) sTexCacheFormatted == 0) {
        sTexCacheLast = -1;
        sTexCacheFormatted = 1;
    }
}

}
