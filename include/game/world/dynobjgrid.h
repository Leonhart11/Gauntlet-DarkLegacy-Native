#ifndef GAME_WORLD_DYNOBJGRID_H
#define GAME_WORLD_DYNOBJGRID_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A per-object record tracked by the grid (0x44 bytes). */
typedef struct DynObj {
    f32 mat[4][4]; /* +0x00 world transform; translation at +0x30 */
    s16 obj_idx;   /* +0x40 index of the source world object */
    u16 mark;      /* +0x42 last ObjCheckNum that visited this entry */
} DynObj;

/* The object index is read signed and the next-entry index unsigned; either
 * other signedness changes main.dol. */
typedef struct DynGridEntry {
    s16 dynobj_idx;
    u16 next;
} DynGridEntry;

extern u16* dyngrid;
extern s32 dyngridsize;
extern s32 num_dyngridx;
extern s32 num_dyngridz;
extern s32 ObjCheckNum;
extern s32 dyngrid_index;
extern DynObj* dynobj_list;
extern s32 dynobj_count;
extern DynGridEntry* dyngrid_list;
extern s32 dyngrid_count;
extern f32 dyngrid_width;
extern f32 dyngrid_invwidth;

s32 NextDynGrid(s32* cellx, s32* cellz, f32 vx, f32 vy, f32 vz, f32 r,
                s32 ix, s32 iy, s32 iz, s32 iy2);
void WorldDynCollide(int objmask, int sidemask, f32 x, f32 y, f32 z, f32 f4,
                    f32 vx, f32 vy, f32 vz, f32 r);
void CreateDynobjGrid(void);
void InitDynobjGrid(void);

#ifdef __cplusplus
}
#endif

#endif
