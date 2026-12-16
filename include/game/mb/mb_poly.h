#ifndef GAME_MB_MB_POLY_H
#define GAME_MB_MB_POLY_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- vertex / instance / header layout --- */
typedef struct PolyVert {
    f32 x;            /* +0x00 model-space position */
    f32 y;            /* +0x04 */
    f32 z;            /* +0x08 */
    f32 sClip;        /* +0x0C projection scratch */
    u16 sx;           /* +0x10 projected screen x */
    u16 sy;           /* +0x12 projected screen y */
    s32 sz;           /* +0x14 projected screen z / clip flag */
    u16 u;            /* +0x18 texcoord u (fixed point) */
    u16 v;            /* +0x1A texcoord v */
    u16 flags;        /* +0x1C 1 = active vertex */
    u8  _1E[0x02];
} PolyVert;           /* 0x20 */

typedef struct PolyHeader {
    struct PolyInstance* head; /* +0x00 instance list */
    PolyVert* vertPool;        /* +0x04 base into gPolyVerts */
    s32 vertCap;               /* +0x08 vertex capacity */
    s32 vertUsed;              /* +0x0C vertices handed out */
} PolyHeader;                  /* 0x10 */

typedef struct PolyInstance {
    s16 type;                  /* +0x00 vertex count (3=tri, 4=quad) */
    u16 _02;                   /* +0x02 flags (nonzero = hidden) */
    s32 tex;                   /* +0x04 texture id, -1 = none */
    u32 color;                 /* +0x08 packed ARGB (low half = u scale) */
    u16 texW;                  /* +0x0C */
    s16 span;                  /* +0x0E draw-span advance */
    s32 vertBase;              /* +0x10 first vertex index in the arena */
    PolyVert* verts;           /* +0x14 */
    struct PolyInstance* prev; /* +0x18 */
    struct PolyInstance* next; /* +0x1C */
    PolyHeader* header;        /* +0x20 */
} PolyInstance;                /* 0x24 = 36 */

/* view of mbnode (game/mbnode.h): type at 0x52, flags 0x60, zmod 0x68,
 * index 0x6C and data 0x70 read as poly-list fields */
typedef struct PolyContext {
    u8  _00[0x52];
    s8  pass;                  /* +0x52 render pass id */
    u8  _53[0x0D];
    u32 flags;                 /* +0x60 */
    u8  _64[0x04];
    s16 texBase;               /* +0x68 */
    u8  _6A[0x02];
    PolyInstance* node;        /* +0x6C */
    PolyHeader* header;        /* +0x70 default header */
} PolyContext;

typedef union PolyContextSlot {
    PolyContext* value;
    u64 storage;
} PolyContextSlot;

extern PolyContextSlot gPolyCtx;

PolyHeader* MBCreatePolyHeader(s32 capacity);
void MBPolyInstUpdateTex(PolyInstance* inst, s32 tex);
void DoPolyInst(PolyInstance* inst, s32 mode, s32 phase);
void PolyXfrmVerts(PolyVert* verts, s32 count);
void MBInitPolys(BOOL useHash);
PolyInstance* MBNewPoly(PolyContext* ctx, s32 type, s32 tex, f32* verts);
void MBRemovePolyInst(PolyInstance* inst);
void MBPolyInstSetColorAlpha(PolyInstance* inst, u32 color, s32 alpha);
void MBPolyInstUpdateVerts(PolyInstance* inst, s32 count, f32* src);
s32 MBDrawPolyInsts(PolyContext* ctx);
s32 DoPolyInstSub(PolyInstance* inst, s32 useScratch);

#ifdef __cplusplus
}
#endif

#endif
