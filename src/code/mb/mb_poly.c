/* Polygon instances: Xbox MB_POLY.OBJ. .text 0x800DDE34..0x800DE928. A pool of
 * 128 tri/quad instances whose vertices live in per-header arenas carved from
 * PolyVertPool. MBInitPolys creates the poly node MBPolyDefaultNode (mbnode type 10);
 * pb_tree.cpp draws it with MBDrawPolyInsts. sfx.c uses the instances for
 * effect streaks. */
#include "types.h"
#include "code/mb/mb_poly.h"
#include "game/pbwindow.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_struct.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_blit.h"
#include "code/mb/pb_texture.h"
#include "code/mb/pb_objregs.h"
#include "game/libc.h"
#include "dolphin/gx.h"
#include "dolphin/mtx.h"

/* MWCC runtime float -> unsigned conversion (src/Runtime); no header declares it */
u32  __cvt_fp2unsigned(f64 x);

/* Unit texcoords of each vertex: [0] triangle, [1] quad (Xbox name). */
static const f32 stvals[2][4][2] = {
    { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 0.5f, 1.0f }, { 0.0f, 0.0f } },
    { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } },
};

#ifdef PLATFORM_PC /* a streak for every effect (MAX_EFFECTS); MBNewPoly marks the entry after the last one */
#define POLY_INSTS 1024
#define POLY_VERTS (POLY_INSTS * 4)
static PolyInstance PolyInstanceList[POLY_INSTS + 1];
static PolyHeader   PolyHeaderList[16];
static PolyVert     PolyVertPool[POLY_VERTS];
#else
#define POLY_INSTS 128
#define POLY_VERTS 256
static PolyInstance PolyInstanceList[128];   /* 0x80321C30 (0x1200) */
static PolyHeader   PolyHeaderList[16]; /* 0x80322E30 (0x100)  */
static PolyVert     PolyVertPool[512];  /* 0x80322F30 (0x4000) */
#endif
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
        ctx = MBNewPolyNode(POLY_VERTS);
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
    u8 unused[4];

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
    if (free >= POLY_INSTS) {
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
    u8 unused[4];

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
    s32 TexWidth;
    s32 TexHeight;
    s32 color;
    s32 a;
    s32 r;
    s32 g;
    s32 b;
    s32 z;
    s32 i;
    s32 j;
    f32* VertBuf;
    f32* out;
    f32 mtx[4][4];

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

    /* used here as scratch of 5 floats per vertex (u, v, x, y, z) */
    VertBuf = (f32 *)VertBufferLoc;
    if (noregs == 0) {
        pbBlitSetTexture(poly->tex_idx);
        pbBlitSetDrawRegs(0, 0, 0);
    }

    color = poly->argb;
    a = (color >> 23) & 0x1FE;
    r = (color >> 16) & 0xFF;
    g = (color >> 8) & 0xFF;
    b = color & 0xFF;
    if (a > 255) {
        a = 255;
    }

    pbGetCurrentTextureDim(&TexWidth, &TexHeight);

    for (i = 0; i < poly->nverts; i++) {
        PolyVert* vert = &poly->verts[i];
        if ((z = vert->sz) <= 0) {
            return 0;
        }
        out = &VertBuf[i * 5];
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
            (f32)((u32)(globals->frame_p->zmax - z) * 2) /
                (f32)globals->frame_p->zmax;
        out[0] = ((f32)vert->u / (f32)TexWidth) * mbPolyFactor();
        out[1] = ((f32)vert->v / (f32)TexWidth) * mbPolyFactor();
    }

    GXBegin(0xA0, 0, poly->nverts);
    for (j = 0; j < poly->nverts; j++) {
        out = &VertBuf[j * 5];
        GXPosition3f32(out[2], out[3], out[4]);
        GXColor4u8(r, g, b, a);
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
