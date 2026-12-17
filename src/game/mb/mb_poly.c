/* Polygon instances: Xbox MB_POLY.OBJ. .text 0x800DDE34..0x800DE928. A pool of
 * 128 tri/quad instances whose vertices live in per-header arenas carved from
 * PolyVertPool. MBInitPolys creates the poly node MBPolyDefaultNode (mbnode type 10);
 * pb_tree.cpp draws it with MBDrawPolyInsts. sfx.c uses the instances for
 * effect streaks. */
#include "types.h"
#include "game/mb/mb_poly.h"
#include "game/pbwindow.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_struct.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_blit.h"
#include "game/pb/pb_texture.h"
#include "game/pb/pb_objregs.h"
/* ---- copy of the Dolphin SDK's dolphin/gx/GXVert.h ---- */
#ifndef _DOLPHIN_GX_GXVERT_H_
#define _DOLPHIN_GX_GXVERT_H_

#ifdef __cplusplus
extern "C" {
#endif

#define GXFIFO_ADDR 0xCC008000

typedef union
{
    u8  u8;
    u16 u16;
    u32 u32;
    u64 u64;
    s8  s8;
    s16 s16;
    s32 s32;
    s64 s64;
    f32 f32;
    f64 f64;
} PPCWGPipe;

#if defined(__MWERKS__) && !defined(M2CTX)
volatile PPCWGPipe GXWGFifo : GXFIFO_ADDR;
#else
#define GXWGFifo (*(volatile PPCWGPipe *)GXFIFO_ADDR)
#endif

#if DEBUG

// external functions

#define FUNC_1PARAM(name, T) void name##1##T(T x);
#define FUNC_2PARAM(name, T) void name##2##T(T x, T y);
#define FUNC_3PARAM(name, T) void name##3##T(T x, T y, T z);
#define FUNC_4PARAM(name, T) void name##4##T(T x, T y, T z, T w);
#define FUNC_INDEX8(name)    void name##1x8(u8 x);
#define FUNC_INDEX16(name)   void name##1x16(u16 x);

#else

// inline functions

#define FUNC_1PARAM(name, T) \
static inline void name##1##T(T x) { GXWGFifo.T = x; }

#define FUNC_2PARAM(name, T) \
static inline void name##2##T(T x, T y) { GXWGFifo.T = x; GXWGFifo.T = y; }

#define FUNC_3PARAM(name, T) \
static inline void name##3##T(T x, T y, T z) { GXWGFifo.T = x; GXWGFifo.T = y; GXWGFifo.T = z; }

#define FUNC_4PARAM(name, T) \
static inline void name##4##T(T x, T y, T z, T w) { GXWGFifo.T = x; GXWGFifo.T = y; GXWGFifo.T = z; GXWGFifo.T = w; }

#define FUNC_INDEX8(name) \
static inline void name##1x8(u8 x) { GXWGFifo.u8 = x; }

#define FUNC_INDEX16(name) \
static inline void name##1x16(u16 x) { GXWGFifo.u16 = x; }

#endif

// GXCmd
FUNC_1PARAM(GXCmd, u8)
FUNC_1PARAM(GXCmd, u16)
FUNC_1PARAM(GXCmd, u32)

// GXParam
FUNC_1PARAM(GXParam, u8)
FUNC_1PARAM(GXParam, u16)
FUNC_1PARAM(GXParam, u32)
FUNC_1PARAM(GXParam, s8)
FUNC_1PARAM(GXParam, s16)
FUNC_1PARAM(GXParam, s32)
FUNC_1PARAM(GXParam, f32)
FUNC_3PARAM(GXParam, f32)
FUNC_4PARAM(GXParam, f32)

// GXPosition
FUNC_3PARAM(GXPosition, f32)
FUNC_3PARAM(GXPosition, u8)
FUNC_3PARAM(GXPosition, s8)
FUNC_3PARAM(GXPosition, u16)
FUNC_3PARAM(GXPosition, s16)
FUNC_2PARAM(GXPosition, f32)
FUNC_2PARAM(GXPosition, u8)
FUNC_2PARAM(GXPosition, s8)
FUNC_2PARAM(GXPosition, u16)
FUNC_2PARAM(GXPosition, s16)
FUNC_INDEX16(GXPosition)
FUNC_INDEX8(GXPosition)

// GXNormal
FUNC_3PARAM(GXNormal, f32)
FUNC_3PARAM(GXNormal, s16)
FUNC_3PARAM(GXNormal, s8)
FUNC_INDEX16(GXNormal)
FUNC_INDEX8(GXNormal)

// GXColor
FUNC_4PARAM(GXColor, u8)
FUNC_1PARAM(GXColor, u32)
FUNC_3PARAM(GXColor, u8)
FUNC_1PARAM(GXColor, u16)
FUNC_INDEX16(GXColor)
FUNC_INDEX8(GXColor)

// GXTexCoord
FUNC_2PARAM(GXTexCoord, f32)
FUNC_2PARAM(GXTexCoord, s16)
FUNC_2PARAM(GXTexCoord, u16)
FUNC_2PARAM(GXTexCoord, s8)
FUNC_2PARAM(GXTexCoord, u8)
FUNC_1PARAM(GXTexCoord, f32)
FUNC_1PARAM(GXTexCoord, s16)
FUNC_1PARAM(GXTexCoord, u16)
FUNC_1PARAM(GXTexCoord, s8)
FUNC_1PARAM(GXTexCoord, u8)
FUNC_INDEX16(GXTexCoord)
FUNC_INDEX8(GXTexCoord)

// GXMatrixIndex
FUNC_1PARAM(GXMatrixIndex, u8)

#if !defined(M2CTX) // undef not supported
#undef FUNC_1PARAM
#undef FUNC_2PARAM
#undef FUNC_3PARAM
#undef FUNC_4PARAM
#undef FUNC_INDEX8
#undef FUNC_INDEX16
#endif

#ifdef __cplusplus
}
#endif

#endif

/* ---- end dolphin/gx/GXVert.h ---- */

void* memset(void* p, int c, u32 n);
u32  __cvt_fp2unsigned(f64 x);
void PSMTXIdentity(void* m);
void GXLoadPosMtxImm(void* m, u32 id);
void GXBegin(s32 prim, s32 fmt, s32 count);

/* pb_objregs.cpp defines it as DrawVtx * (a type local to that file); here it
 * is scratch of 5 floats per vertex (u, v, x, y, z). */
extern f32* VertBufferLoc;
/* Unit texcoords of each vertex: [0] triangle, [1] quad (Xbox name). */
static const f32 stvals[2][4][2] = {
    { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.5f, 1.0f }, { 0.0f, 0.0f } },
    { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } },
};

static PolyInstance PolyInstanceList[128];   /* 0x80321C30 (0x1200) */
static PolyHeader   PolyHeaderList[16]; /* 0x80322E30 (0x100)  */
static PolyVert     PolyVertPool[512];  /* 0x80322F30 (0x4000) */
static s32          NumPolyInsts;       /* 0x80345300 high-water instance count */
static s32          NumPolyHeaders; /* 0x80345304 */
static s16          PolyTypeZMod;      /* 0x80345308 context zmod plus dzmods; never read */
static s32          NumPolyVerts;  /* 0x8034530C arena allocation cursor */
PolyContextSlot     MBPolyDefaultNode;         /* 0x80345310 default context storage */

/* Xbox MBNewPolyNode (0x4D bytes), inlined on GC. */
static inline PolyContext* MBNewPolyNode(s32 maxverts) {
    PolyContext* ctx = (void *)MBNewNode(0, unitmat, 10);

    if (ctx != NULL) {
        PolyHeader* h = MBCreatePolyHeader(maxverts);
        ctx->flags = 0;
        ctx->header = h;
        ctx->node = NULL;
    }
    return ctx;
}

/* 0x800DDE34 - reset the pool; with useHash, create MBPolyDefaultNode: a type-10 node
 * with a 256-vertex header */
void MBInitPolys(BOOL create) {
    PolyContext* ctx;

    memset(PolyInstanceList, 0, sizeof(PolyInstanceList));
    PolyInstanceList[0].nverts = -1;
    NumPolyInsts = 0;
    NumPolyHeaders = 0;
    NumPolyVerts = 0;

    if (create) {
        ctx = MBNewPolyNode(256);
        MBPolyDefaultNode.value = ctx;
        ctx->flags |= 4;
    } else {
        MBPolyDefaultNode.value = NULL;
    }
}

/* 0x800DDEDC - carve a header + its vertex arena out of the shared pools */
PolyHeader* MBCreatePolyHeader(s32 maxverts) {
    PolyHeader* h;

    if (NumPolyHeaders >= 16) {
        Errorf("PolyHeaderList Full");
        return NULL;
    }
    h = &PolyHeaderList[NumPolyHeaders++];
    h->polys = NULL;
    h->vertlist = &PolyVertPool[NumPolyVerts];
    h->maxverts = maxverts;
    h->numverts = 0;
    NumPolyVerts += maxverts;
    return h;
}

/* 0x800DDF6C - allocate an instance, wire it into a header, seed its verts */
PolyInstance* MBNewPoly(PolyContext* node, s32 nverts, s32 texidx, f32* xyz) {
    PolyVert* dv;
    PolyHeader* header;
    PolyInstance* inst;
    PolyInstance* tail;
    s32 free;
    s32 i;
    u8 unused[8];

    if (nverts < 3 || nverts > 4) {
        return NULL;
    }
    if (node == NULL) {
        node = MBPolyDefaultNode.value;
    }
    header = node->header;

    /* find the first free hash slot */
    free = 0;
    for (i = 0; i < NumPolyInsts; i++) {
        if (PolyInstanceList[i].nverts <= 0) {
            break;
        }
        free++;
    }
    if (free >= 128) {
        Errorf("PolyInstanceList Full");
        return NULL;
    }
    if (free == NumPolyInsts) {
        NumPolyInsts++;
    }
    PolyInstanceList[NumPolyInsts].nverts = -1;
    inst = &PolyInstanceList[free];

    if (inst->verts == NULL && header->numverts + 4 > header->maxverts) {
        Errorf("PolyInstanceList Vertlist Full");
        return NULL;
    }

    inst->hide = 0;
    inst->tex_idx = -1;
    inst->argb = 0x80FFFFFF;
    inst->zmod = 0;
    inst->dzmod = 0;
    if (inst->verts == NULL) {
        inst->vertidx = header->numverts;
        inst->verts = &header->vertlist[inst->vertidx];
        header->numverts += 4;
    }
    for (i = 0; i < 4; i++) {
        inst->verts[i].x = 0.0f;
        inst->verts[i].y = 0.0f;
        inst->verts[i].z = 0.0f;
        inst->verts[i].flags = (free = 0);
    }

    /* append to the header's instance list */
    if (header->polys != NULL) {
        tail = header->polys;
        while (tail->next != NULL) {
            tail = tail->next;
        }
        tail->next = inst;
        inst->prev = tail;
    } else {
        header->polys = inst;
        inst->prev = NULL;
    }
    inst->next = NULL;
    inst->header = header;
    dv = inst->verts;
    inst->nverts = (s16)nverts;

    if (xyz != NULL) {
        for (i = 0; i < nverts; i++) {
            f32* in = &xyz[i * 3];
            PolyVert* out = &dv[i];
            out->x = in[0];
            out->y = in[1];
            out->z = in[2];
            out->flags = 1;
        }
    }
    MBPolyInstUpdateTex(inst, texidx);
    return inst;
}

/* 0x800DE1CC - unlink an instance from its header list, mark it and its verts
 * free (the slot keeps its verts) */
void MBRemovePolyInst(PolyInstance* poly) {
    PolyVert* v = poly->verts;
    s32 i;

    for (i = 0; i < 4; i++) {
        v[i].flags = 0;
    }
    poly->nverts = 0;
    if (poly->prev != NULL) {
        poly->prev->next = poly->next;
        if (poly->next != NULL) {
            poly->next->prev = poly->prev;
        }
    } else {
        poly->header->polys = poly->next;
        if (poly->next != NULL) {
            poly->next->prev = NULL;
        }
    }
    poly->next = NULL;
}

/* 0x800DE24C - pack an ARGB colour with a converted (inverted-half) alpha */
void MBPolyInstSetColorAlpha(PolyInstance* poly, u32 color, s32 alpha) {
    if (alpha < 0) {
        alpha = poly->argb >> 24;
    }
    alpha = (255 - alpha) >> 1;
    poly->argb = color | (alpha << 24);
}

/* 0x800DE274 - set the vertex count and copy in new positions */
void MBPolyInstUpdateVerts(PolyInstance* poly, s32 nverts, f32* xyz) {
    PolyVert* dst = poly->verts;
    s32 i;

    poly->nverts = (s16)nverts;
    if (xyz == NULL) {
        return;
    }
    for (i = 0; i < nverts; i++) {
        dst[i].x = xyz[i * 3 + 0];
        dst[i].y = xyz[i * 3 + 1];
        dst[i].z = xyz[i * 3 + 2];
        dst[i].flags = 1;
    }
}

/* 0x800DE2D4 - recompute per-vertex texcoords for the instance's texture */
void MBPolyInstUpdateTex(PolyInstance* poly, s32 texidx) {
    s32 n = poly->nverts;
    PolyVert* pverts = poly->verts;
    MBRomTexture* t;
    s32 i;
    u8 unused[8];

    if (texidx >= 0) {
        poly->tex_idx = texidx;
        t = MBRomTexPtr(texidx);
        /* map each vertex against the per-type UV template, scaled by the
           bound texture's dimensions into fixed-point texcoords. */
        for (i = 0; i < n; i++) {
            pverts[i].u = (s16)((f64)t->width * (16.0 * stvals[n - 3][i][0]) + 0.5);
            pverts[i].v = (s16)((f64)t->height * (16.0 * stvals[n - 3][i][1]) + 0.5);
        }
    } else {
        poly->tex_idx = -1;
        for (i = 0; i < n; i++) {
            pverts[i].u = 0;
            pverts[i].v = 0;
        }
    }
}

/* 0x800DE3F0 - project the header's vertices and draw its instances (a second
 * round for node type 11) */
s32 MBDrawPolyInsts(PolyContext* node) {
    PolyHeader* header = node->header;
    PolyInstance* inst;

    if (header->polys == NULL) {
        return 0;
    }
    MBStartBlits();
    PolyXfrmVerts(header->vertlist, header->numverts);
    PolyTypeZMod = node->texBase;

    for (inst = header->polys; inst != NULL; inst = inst->next) {
        DoPolyInst(inst, node->pass, 0);
    }
    if (node->pass == 11) {
        for (inst = header->polys; inst != NULL; inst = inst->next) {
            DoPolyInst(inst, node->pass, 1);
        }
    }
    MBEndBlits();
    return 0;
}

/* 0x800DE4AC - dispatch one instance to the GX submitter for a pass/phase */
void DoPolyInst(PolyInstance* poly, s32 type, s32 border) {
    if (poly->hide != 0 || poly->nverts < 3) {
        return;
    }
    if (border != 0) {
        if (type == 11) {
            DoPolyInstSub(poly, 0);
        }
    } else if (type == 11) {
        PolyTypeZMod = (s16)(PolyTypeZMod + poly->dzmod);
        DoPolyInstSub(poly, 0);
    } else {
        DoPolyInstSub(poly, 0);
    }
}

static inline f32 mbPolyFactor(void) {
    return 0.0625f;
}

/* 0x800DE52C - set GX state and send the instance as a triangle fan; returns 0
 * without drawing if a vertex was clipped */
s32 DoPolyInstSub(PolyInstance* poly, s32 noregs) {
    u8 frameTail[16];
    PBGLOBAL* globals;
    s32 texScale;
    s32 unusedScale;
    s32 color;
    s32 alpha;
    s32 red;
    s32 green;
    s32 blue;
    s32 depth;
    s32 i;
    s32 j;
    f32* scratch;
    f32* out;
    u8 unused[16];
    u8 mtx[0x30];

    globals = pbg;
    if (poly->nverts < 3) {
        return 0;
    }
    SetMultiPassTextureParams(0);
    SetVertexFormat(0);
    SetCullMode(0);
    SetPerspectiveMode(0);
    SetViewportHeight(1.0f);
    PSMTXIdentity(mtx);
    GXLoadPosMtxImm(mtx, 0);

    scratch = VertBufferLoc;
    if (noregs == 0) {
        pbBlitSetTexture(poly->tex_idx);
        pbBlitSetDrawRegs(0, 0, 0);
    }

    color = poly->argb;
    alpha = (color >> 23) & 0x1FE;
    red = (color >> 16) & 0xFF;
    green = (color >> 8) & 0xFF;
    blue = color & 0xFF;
    if (alpha > 255) {
        alpha = 255;
    }

    pbGetCurrentTextureDim(&texScale, &unusedScale);

    for (i = 0; i < poly->nverts; i++) {
        PolyVert* vert = &poly->verts[i];
        if ((depth = vert->sz) <= 0) {
            return 0;
        }
        out = &scratch[i * 5];
        out[2] =
            (f32)((vert->sx - 0x6C00) * 2) /
                (f32)globals->blit_p->screen_width -
            1.0f;
        out[3] =
            1.0f -
            (f32)((vert->sy - 0x7200) * 2) /
                (f32)globals->blit_p->screen_height;
        out[4] =
            1.0f -
            (f32)((u32)(globals->frame_p->zmax - depth) * 2) /
                (f32)globals->frame_p->zmax;
        out[0] = ((f32)vert->u / (f32)texScale) * mbPolyFactor();
        out[1] = ((f32)vert->v / (f32)texScale) * mbPolyFactor();
    }

    GXBegin(0xA0, 0, poly->nverts);
    for (j = 0; j < poly->nverts; j++) {
        out = &scratch[j * 5];
        GXPosition3f32(out[2], out[3], out[4]);
        GXColor4u8(red, green, blue, alpha);
        GXTexCoord2f32(out[0], out[1]);
    }
    return 1;
}

/* 0x800DE804 - project a header's vertex arena to screen space */
void PolyXfrmVerts(PolyVert* verts, s32 nverts) {
    PolyVert* v;
    s32 i;
    PBGLOBAL* wg = pbg;
    f32 xpos[4];
    f32 invw;
    u32 sx;
    u32 sy;

    for (i = 0; i < nverts; i++) {
        if ((v = &verts[i])->flags == 0) {
            continue;
        }
        v->sClip = 1.0f;
        MulVec4Mat4((f32 *)v, xpos, (f32 *)wg->cwin_p->world_screen);
        if (xpos[3] <= 0.0) {
            v->sz = 0;
            continue;
        }
        invw = (f32)(1.0 / xpos[3]);
        sx = (u32)(16.0 * (xpos[0] * invw));
        sy = (u32)(16.0 * (xpos[1] * invw));
        if ((u32)(16.0 * (xpos[0] * invw)) >= 0x10000 || sy >= 0x10000) {
            v->sz = 0;
        } else {
            v->sx = sx;
            v->sy = sy;
            v->sz = (u32)(xpos[2] * invw);
        }
    }
}
