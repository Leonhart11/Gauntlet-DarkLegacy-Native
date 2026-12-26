#ifndef GAME_MBNODE_H
#define GAME_MBNODE_H

#include "types.h"

/* mbnode: one node of the MB scene graph; models, polys, blits and particle
 * systems hang from it. Xbox struct mbnode (misc.h, Size=0x80), field for field;
 * the GC code's accesses (mat[3], scale, alpha, flags, ambient_add, the links)
 * agree with its offsets. Node types: enum MBNODE_TYPE in game/mbobject.h. */
struct PolyHeader;
struct MBBlit;

/* mbnode.data: Xbox union __unnamed (Size=4) of ROMOBJECT *obj, polyheader *poly,
 * blitinst *blit and PSYS *psys. romobj is Xbox's obj (mb_objects.c points it at
 * the model's ROMOBJECT). */
struct Psys;
struct ROMOBJECT; /* code/mb/mb_model.h */

typedef union MBNodeData {
    struct PolyHeader* poly;         /* POLY_NODE / POLY_SHADOW_NODE */
    struct MBBlit*     blit;         /* BLIT_NODE / OBJECT_BLIT_NODE list head */
    struct Psys*       psys;         /* PSYS_NODE */
    struct ROMOBJECT*  romobj;       /* OBJECT_NODE (Xbox obj) */
} MBNodeData;

typedef struct mbnode {
    /* 0x00 */ f32 mat[4][4];      /* [3][0..2] is the world translation    */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;    /* MBTreeSetAmbientAdd */
    /* 0x6C */ u32 index;
    /* 0x70 */ MBNodeData data;
    /* 0x74 */ struct mbnode* parent;
    /* 0x78 */ struct mbnode* child;
    /* 0x7C */ struct mbnode* next;
#ifdef PC_PTR8
    void* polys;                    /* PolyContext.node: a pointer doesn't fit in index */
#endif
} mbnode;                          /* sizeof == 0x80 */

#ifdef __MWERKS__
/* compile-time check: sizeof(mbnode) == 0x80 */
typedef char _mbnode_size_check[sizeof(struct mbnode) == 0x80 ? 1 : -1];
#endif

#endif /* GAME_MBNODE_H */
