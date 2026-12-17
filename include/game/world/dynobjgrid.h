#ifndef GAME_WORLD_DYNOBJGRID_H
#define GAME_WORLD_DYNOBJGRID_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A per-object record tracked by the grid (Xbox struct DYNOBJ, 0x44 bytes). */
typedef struct DYNOBJ {
    f32 mat[4][4]; /* +0x00 world transform; translation at +0x30 */
    s16 wobjidx;   /* +0x40 index of the source world object */
    u16 visited;   /* +0x42 last ObjCheckNum that visited this entry */
} DYNOBJ;

/* Xbox struct GRID_DYN_ENTRY.  The object index is read signed and the next-entry index unsigned; either
 * other signedness changes main.dol. */
typedef struct GRID_DYN_ENTRY {
    s16 dynobj_idx;
    u16 next;
} GRID_DYN_ENTRY;

extern u16* dyngrid;
extern s32 dyngridsize;
extern s32 num_dyngridx;
extern s32 num_dyngridz;
extern s32 ObjCheckNum;
extern s32 dyngrid_index;
extern DYNOBJ* dynobj_list;
extern s32 dynobj_count;
extern GRID_DYN_ENTRY* dyngrid_list;
extern s32 dyngrid_count;
extern f32 dyngrid_width;
extern f32 dyngrid_invwidth;

s32 NextDynGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad,
                s32 dstartx, s32 dendx, s32 dstartz, s32 dendz);
void WorldDynCollide(int mask, int nocol, f32 dstartx, f32 dendx, f32 dstartz, f32 dendz,
                    f32 dx, f32 dz, f32 slope, f32 rad);
void CreateDynobjGrid(void);
void InitDynobjGrid(void);

#ifdef __cplusplus
}
#endif

#endif
