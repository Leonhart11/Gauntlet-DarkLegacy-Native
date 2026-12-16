#ifndef GAME_WORLD_DYNGRID_H
#define GAME_WORLD_DYNGRID_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- grid geometry --- */
typedef struct DynGridCell {
    s16 item;  /* head index into the item list for this cell (-1 == empty) */
    s16 enemy; /* head index into the enemy list for this cell (-1 == empty) */
} DynGridCell;

#define DYNGRID_DIM 64

/*
 * Fixed-grid candidate iterators.  The retail names are historically
 * counterintuitive: the Enemy-named pair returns indices into sItems (0xF0
 * stride), while the Item-named pair returns indices into gEnemies (0x394
 * stride).  Callers must therefore index the pool documented below, not infer
 * a pool from the function name.
 */
extern DynGridCell enegrid[DYNGRID_DIM][DYNGRID_DIM];
extern s32 itm_idx;
extern s32 ene_idx;
extern f32 enegrid_ene_pad;
extern f32 enegrid_itm_pad;
extern f32 enegrid_z0;
extern f32 enegrid_x0;
extern f32 enegrid_invwidth;
extern f32 enegrid_width;
extern const f32 sGridZero;
extern const f32 sGridExtentMul;
extern const f64 sGridDim;
extern s32 ene_max_z;
extern s32 ene_max_x;
extern s32 ene_min_z;
extern s32 ene_min_x;
extern s32 ene_z;
extern s32 ene_x;
extern s32 itm_max_z;
extern s32 itm_max_x;
extern s32 itm_min_z;
extern s32 itm_min_x;
extern s32 itm_z;
extern s32 itm_x;

s32 NextGridEnemy(void);
void StartEnemyGrid(f32* pos, f32 r);
s32 NextGridItem(void);
void StartItemGrid(f32* pos, f32 r);
void SetupDynGrid(void);
void InitDynGrid(f32 item_pad, f32 enemy_pad);

#ifdef __cplusplus
}
#endif

#endif
