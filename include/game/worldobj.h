#ifndef GAME_WORLDOBJ_H
#define GAME_WORLDOBJ_H

#include "types.h"

/* WorldObj: one object of the world scene tree (worlds.ps2 worldobj, 0x3C).
 * Field names, types and offsets are Xbox misc.h `struct worldobj`
 * (Id=3253, Size=0x3C); world.c recurses into childidx with the node as
 * parent and walks nextidx at the same level. */

struct mbnode; /* g3d/mb display node (opaque here) */

typedef struct worldobj {
    char           desc[16];       /* 0x00 name; world.c looks for "PSYS" in it */
    s32            flags;          /* 0x10 object flag word                    */
    s16            triggertype;    /* 0x14                                     */
    s8             triggerstate;   /* 0x16                                     */
    s8             ptriggerstate;  /* 0x17 previous trigger state             */
    struct worldobj* parent;       /* 0x18 parent link (OR'd by GetAllFlags)  */
    f32            pos[3];         /* 0x1C x, y, z                            */
    struct mbnode* nodeptr;        /* 0x28 g3d display node                    */
    s16            nextidx;        /* 0x2C next-sibling index (-1 = none)      */
    s16            childidx;       /* 0x2E first-child index (-1 = none)       */
    f32            rad;            /* 0x30 bounding radius                     */
    s8             checked;        /* 0x34 Xbox name; no GC code reads it */
    s8             nocol;          /* 0x35 no-collision flag                   */
    s16            nctris;         /* 0x36 collision triangle count           */
    s32            ctriidx;        /* 0x38 collision triangle index           */
} WorldObj;                        /* sizeof == 0x3C                          */

#ifdef __MWERKS__
/* size guard: fails to compile unless sizeof(WorldObj) == 0x3C */
typedef char _worldobj_size_check[sizeof(WorldObj) == 0x3C ? 1 : -1];
#endif

#endif /* GAME_WORLDOBJ_H */
