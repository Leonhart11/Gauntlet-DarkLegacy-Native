#ifndef CODE_MB_MB_POLY_H
#define CODE_MB_MB_POLY_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox PDB records (misc.h): PolyVert (0x20), polyinst -> PolyInstance (0x24),
 * polyheader -> PolyHeader (0x10). PolyHeader and PolyInstance use the PDB
 * field names except tex_idx (PDB texidx); PolyVert's PDB fields are
 * f32 Pos[4]; u16 x, y; u32 z; u16 s, t, used, dummy. */
typedef struct PolyVert {
    f32 x;            /* +0x00 position, multiplied by world_screen */
    f32 y;            /* +0x04 */
    f32 z;            /* +0x08 */
    f32 sClip;        /* +0x0C w, set to 1 before the projection */
    u16 sx;           /* +0x10 projected screen x */
    u16 sy;           /* +0x12 projected screen y */
    s32 sz;           /* +0x14 projected screen z / clip flag */
    u16 u;            /* +0x18 texcoord u (x16 fixed point) */
    u16 v;            /* +0x1A texcoord v */
    u16 flags;        /* +0x1C 1 = used; PolyXfrmVerts skips 0 */
    u8  _1E[0x02];
} PolyVert;           /* 0x20 */

typedef struct PolyHeader {
    struct PolyInstance* polys; /* +0x00 instance list */
    PolyVert* vertlist;        /* +0x04 base into PolyVertPool */
    s32 maxverts;              /* +0x08 vertex capacity */
    s32 numverts;              /* +0x0C vertices handed out */
} PolyHeader;                  /* 0x10 */

typedef struct PolyInstance {
    s16 nverts;                /* +0x00 3 or 4; 0 = free slot */
    u16 hide;                  /* +0x02 nonzero = hidden */
    s32 tex_idx;               /* +0x04 texture id, -1 = none */
    u32 argb;                  /* +0x08 RGB; alpha stored as (255 - a) / 2 */
    s16 zmod;                  /* +0x0C cleared by MBNewPoly, never read */
    s16 dzmod;                 /* +0x0E added to PolyTypeZMod in pass 11 */
    s32 vertidx;               /* +0x10 first vertex index in the header's arena */
    PolyVert* verts;           /* +0x14 */
    struct PolyInstance* prev; /* +0x18 */
    struct PolyInstance* next; /* +0x1C */
    PolyHeader* header;        /* +0x20 */
} PolyInstance;                /* 0x24 = 36 */

/* view of mbnode (game/mbnode.h): type at 0x52, flags 0x60, zmod 0x68,
 * index 0x6C and data 0x70 read as poly-list fields. MBInitPolys creates it
 * as a type-10 node. */
typedef struct PolyContext {
    u8  _00[0x52];
    s8  pass;                  /* +0x52 mbnode.type */
    u8  _53[0x0D];
    u32 flags;                 /* +0x60 */
    u8  _64[0x04];
    s16 texBase;               /* +0x68 mbnode.zmod */
#ifdef PC_PTR8
    u8  _6A[0x06];
    PolyHeader* header;        /* mbnode.data */
    void* _links[3];           /* mbnode.parent, child, next */
    PolyInstance* node;        /* mbnode.polys */
#else
    u8  _6A[0x02];
    PolyInstance* node;        /* +0x6C mbnode.index */
    PolyHeader* header;        /* +0x70 mbnode.data */
#endif
} PolyContext;

typedef union PolyContextSlot {
    PolyContext* value;
    u64 storage;
} PolyContextSlot;

extern PolyContextSlot MBPolyDefaultNode;

PolyHeader* MBCreatePolyHeader(s32 maxverts);
void MBPolyInstUpdateTex(PolyInstance* poly, s32 texidx);
void DoPolyInst(PolyInstance* poly, s32 type, s32 border);
void PolyXfrmVerts(PolyVert* verts, s32 nverts);
void MBInitPolys(BOOL create);
PolyInstance* MBNewPoly(PolyContext* node, s32 nverts, s32 texidx, f32* xyz);
void MBRemovePolyInst(PolyInstance* poly);
void MBPolyInstSetColorAlpha(PolyInstance* poly, u32 color, s32 alpha);
void MBPolyInstUpdateVerts(PolyInstance* poly, s32 nverts, f32* xyz);
s32 MBDrawPolyInsts(PolyContext* node);
s32 DoPolyInstSub(PolyInstance* poly, s32 noregs);

#ifdef __cplusplus
}
#endif

#endif
