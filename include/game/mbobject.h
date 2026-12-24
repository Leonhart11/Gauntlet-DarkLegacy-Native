#ifndef GAME_MBOBJECT_H
#define GAME_MBOBJECT_H

/*
 * MB records: the node-type enum, the 2D blit and the deferred-draw queue
 * entry. The scene-graph node is game/mbnode.h, the poly records
 * code/mb/mb_poly.h. Each matches its Xbox PDB record (misc.h) field for
 * field: enum MBNODE_TYPE, struct blitinst (0x38) -> MBBlit, struct
 * ViewObject (0x4C) -> MBObjEntry.
 */

#include "types.h"
#include "game/mbnode.h"
#include "code/mb/mb_poly.h"

struct MBBlit;

/* Xbox: enum MBNODE_TYPE, the values of the mbnode type byte (+0x52). GC uses
 * them as such: DrawSortObjectsSub tests 2, 12 and 14; blits, objects and
 * polys are created with MBNewNode types 13, 2 and 10. */
typedef enum MBNodeType {
    MB_EMPTY_NODE        = 0,
    MB_NULL_NODE         = 1,
    MB_OBJECT_NODE       = 2,
    MB_ALPHATREE_NODE    = 3,
    MB_NOALPHASORT_NODE  = 4,
    MB_DRAW_SPECIAL_NODE = 5,
    MB_MESH_OBJECT_NODE  = 6,
    MB_SORT_OBJECTS_NODE = 7,
    MB_DIST_OBJECTS_NODE = 8,
    MB_PSYS_DRAW_NODE    = 9,
    MB_POLY_NODE         = 10,
    MB_POLY_SHADOW_NODE  = 11,
    MB_OBJECT_BLIT_NODE  = 12,
    MB_BLIT_NODE         = 13,
    MB_PSYS_NODE         = 14,
    MB_FONT_NODE         = 15
} MBNodeType;

/*
 * One 2D blit (textured screen quad), Xbox struct blitinst. The owning node's
 * list head is mbnode.data.blit (+0x70). flags 0x2: free slot (set on
 * removal; the pool allocator takes the first such slot); 0x40: x/y are
 * pixels * 16 rather than scaled by blit_p, and MBBlitUpdateWindow does not
 * rescale the blit.
 */
typedef struct MBBlit {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;          /* texture handle, init -1 */
    /* 0x08 */ s16 x;                /* screen x */
    /* 0x0A */ s16 y;                /* screen y */
    /* 0x0C */ u32 z;                /* depth: 32 * z, unsigned */
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;           /* texcoord rect */
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];          /* four corner colors, init 0x80808080 */
    /* 0x2C */ struct MBBlit* prev;
    /* 0x30 */ struct MBBlit* next;
    /* 0x34 */ struct mbnode* node;/* owning node (type 13) */
#ifdef PLATFORM_PC
    s32 recolor;                   /* drawn in this player colour (port/host/recolor.h), 0: as it is */
    s32 prompt_player;             /* a button picture shows this player's (1-8) device (port/host/prompts.c), 0: player 1's */
#endif
} MBBlit;                            /* 0x38 */




/*
 * One deferred-draw queue entry, Xbox struct ViewObject {mat, distsq, node,
 * clipmask}. The psys/dist/sort queues in mb_objects.c are arrays of it.
 */
typedef struct MBObjEntry {
    /* 0x00 */ f32 mtx[16];          /* 4x4 transform */
    /* 0x40 */ f32 key;              /* sort key (distance or given z, + zsort_add) */
    /* 0x44 */ struct mbnode* obj;
    /* 0x48 */ u32 page;             /* MboxGlobal[1] when queued (Xbox: clipmask) */
} MBObjEntry;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */
