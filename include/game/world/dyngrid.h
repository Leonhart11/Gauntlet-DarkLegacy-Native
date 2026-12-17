#ifndef GAME_WORLD_DYNGRID_H
#define GAME_WORLD_DYNGRID_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- grid geometry --- */
typedef struct DYNGRID {
    s16 enemyidx; /* head of this cell's enemies list (-1 == empty) */
    s16 itemidx;  /* head of this cell's Items list (-1 == empty) */
} DYNGRID;

#define DYNGRID_DIM 64

/* Xbox DYNGRID; NextGridItem returns Items indices, NextGridEnemy enemies
 * indices (see dyngrid.c). */
extern DYNGRID DynGrid[DYNGRID_DIM][DYNGRID_DIM];
extern s32 ene_idx;
extern s32 itm_idx;
extern f32 MaxItemRad;
extern f32 MaxEnemyRad;
extern f32 DynGridMinZ;
extern f32 DynGridMinX;
extern f32 InvDynGridSize;
extern f32 DynGridSize;
extern const f32 sGridZero;
extern const f32 sGridExtentMul;
extern const f64 sGridDim;
extern s32 itm_max_z;
extern s32 itm_max_x;
extern s32 itm_min_z;
extern s32 itm_min_x;
extern s32 itm_z;
extern s32 itm_x;
extern s32 ene_max_z;
extern s32 ene_max_x;
extern s32 ene_min_z;
extern s32 ene_min_x;
extern s32 ene_z;
extern s32 ene_x;

s32 NextGridItem(void);
void StartItemGrid(f32* pos, f32 rad);
s32 NextGridEnemy(void);
void StartEnemyGrid(f32* pos, f32 rad);
void SetupDynGrid(void);
void InitDynGrid(f32 maxerad, f32 maxirad);

#ifdef __cplusplus
}
#endif

#endif
