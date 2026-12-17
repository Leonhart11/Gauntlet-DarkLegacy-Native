#include "types.h"
#include "game/world/dyngrid.h"
#include "game/enemy/enemy.h"
#include "game/world/items.h"
#include "game/worldinfo.h"

/* game/world/dyngrid.c: Xbox DYNGRID.OBJ, .text 0x800433EC-0x80043A78
 * (6 functions).
 *
 * Fixed 64x64 grid used to answer "which items / enemies are near point P".
 * Each cell holds the head index of two singly linked lists, one through
 * Items[].gridnext and one through enemies[].gridnext. Rebuilt every frame
 * by SetupDynGrid. dynobjgrid.c is a separate grid of world objects.
 *
 *   0x800433EC NextGridItem   - next Items index, or -1
 *   0x80043490 StartItemGrid  - start an Items query (cell box around pos)
 *   0x800435EC NextGridEnemy  - next enemies index, or -1
 *   0x80043694 StartEnemyGrid - start a enemies query
 *   0x800437F0 SetupDynGrid   - clear the grid, link all items then enemies
 *   0x80043A04 InitDynGrid    - grid origin and scale from the world bounds
 *
 * Xbox order: InitDynGrid, DynGridX, DynGridZ, PlaceItemInGrid,
 * PlaceEnemyInGrid, SetupDynGrid, StartEnemyGrid, NextGridEnemy,
 * StartItemGrid, NextGridItem. GC has the six global ones in exactly the
 * reverse order (InitDynGrid last, SetupDynGrid before it, each Next before
 * its Start), so the first pair, the Items one, is NextGridItem/
 * StartItemGrid. Xbox struct DYNGRID {s16 enemyidx; s16 itemidx;} agrees: the
 * halfword at +0 heads the enemies list here. The Xbox sizes (Start* both
 * 0x102, NextGridEnemy 0x8C, NextGridItem 0x93) do not tell them apart.
 * The ene_* / itm_* query state follows the same pairing. Xbox DynGridX,
 * DynGridZ, PlaceItemInGrid and PlaceEnemyInGrid have no GC symbol
 * (inlined). */





static int clampcell(int v)
{
    if (v < 0)
        v = 0;
    if (v >= DYNGRID_DIM)
        v = DYNGRID_DIM - 1;
    return v;
}

static inline int DynGridX(f32 x)
{
    int v = (int)((x - DynGridMinX) * InvDynGridSize);

    if (v < 0)
        v = 0;
    if (v >= DYNGRID_DIM)
        v = DYNGRID_DIM - 1;
    return v;
}

static inline int DynGridZ(f32 z)
{
    int v = (int)((z - DynGridMinZ) * InvDynGridSize);

    if (v < 0)
        v = 0;
    if (v >= DYNGRID_DIM)
        v = DYNGRID_DIM - 1;
    return v;
}

/* Next Items index in the query box, or -1. */
s32 NextGridItem(void)
{
    s32 idx;

    while ((idx = itm_idx) < 0) {
        itm_x++;
        if (itm_x > itm_max_x) {
            itm_z++;
            if (itm_z > itm_max_z)
                return -1;
            itm_x = itm_min_x;
        }
        itm_idx = DynGrid[itm_z][itm_x].itemidx;
    }
    if (idx >= 0) {
        itm_idx = Items[idx].gridnext;
        return idx;
    }
    return -1;
}

/* Start an Items query: the box of cells within r + MaxItemRad of pos
 * in X and Z (within -r if r <= 0), then load the first cell. */
void StartItemGrid(f32* pos, f32 rad)
{
    int mnx, mnz;
    f32 pad;

    if (rad > sGridZero)
        pad = MaxItemRad + rad;
    else
        pad = -rad;

    itm_min_x = mnx = DynGridX(pos[0] - pad);
    itm_min_z = mnz = DynGridZ(pos[2] - pad);
    itm_max_x = DynGridX(pos[0] + pad);
    itm_max_z = DynGridZ(pos[2] + pad);

    itm_x = mnx;
    itm_z = mnz;
    itm_idx = DynGrid[mnz][mnx].itemidx;
}

/* Next enemies index in the query box, or -1. */
s32 NextGridEnemy(void)
{
    s32 idx;

    while ((idx = ene_idx) < 0) {
        ene_x++;
        if (ene_x > ene_max_x) {
            ene_z++;
            if (ene_z > ene_max_z)
                return -1;
            ene_x = ene_min_x;
        }
        ene_idx = DynGrid[ene_z][ene_x].enemyidx;
    }
    if (idx >= 0) {
        ene_idx = enemies[idx].gridnext;
        return idx;
    }
    return -1;
}

void StartEnemyGrid(f32* pos, f32 rad)
{
    int mnx, mnz;
    f32 pad;

    if (rad > sGridZero)
        pad = MaxEnemyRad + rad;
    else
        pad = -rad;

    ene_min_x = mnx = DynGridX(pos[0] - pad);
    ene_min_z = mnz = DynGridZ(pos[2] - pad);
    ene_max_x = DynGridX(pos[0] + pad);
    ene_max_z = DynGridZ(pos[2] + pad);

    ene_x = mnx;
    ene_z = mnz;
    ene_idx = DynGrid[mnz][mnx].enemyidx;
}

/* Rebuild the whole grid for this frame: wipe all cells, then push every live
 * item, then every live enemy, onto the head of its cell's list. */
void SetupDynGrid(void)
{
    s32 i, cx;
    u8 unused[24];
    register DYNGRID (*grid)[DYNGRID_DIM] = DynGrid;
    DYNGRID* row;
    DYNGRID* cell;
    register s32 cz;

    cz = 0;
    while (cz < DYNGRID_DIM) {
        row = grid[cz];
        for (cx = 0; cx < DYNGRID_DIM; cx++) {
            cell = &row[cx];
            cell->enemyidx = -1;
            cell->itemidx = -1;
        }
        cz++;
    }

    for (i = 0; i < NumItems; i++) {
        s16 old;
        s16* slot;
        Item* item = &Items[i];
        if (item->active == -1)
            continue;
        if (item->info->type == -1)
            continue;
        cx = DynGridX(item->objgrp.worldmat[3][0]);
        cz = DynGridZ(item->objgrp.worldmat[3][2]);
        slot = &grid[cz][cx].itemidx;
        old = *slot;
        *slot = (s16)i;
        item->gridnext = old;
    }

    {
    f32 x0 = DynGridMinX;
    f32 inv = InvDynGridSize;
    f32 z0 = DynGridMinZ;
    for (i = 0; i < NumEnemies; i++) {
        s16 old;
        s16* slot;
        Enemy* enemy = &enemies[i];
        if (!enemy->state)
            continue;
        cx = clampcell((int)((enemy->objgrp.worldmat[3][0] - x0) * inv));
        cz = clampcell((int)((enemy->objgrp.worldmat[3][2] - z0) * inv));
        slot = &grid[cz][cx].enemyidx;
        old = *slot;
        *slot = (s16)i;
        enemy->gridnext = old;
    }
    }
}

/* Derive grid origin and world->cell scale from the current world bounds.
 * pads are the per-object-class query margins. */
void InitDynGrid(f32 maxerad, f32 maxirad)
{
    f32 ext_x, ext_z, ext;

    DynGridMinX = gWorldInfo.worldmin[0];
    DynGridMinZ = gWorldInfo.worldmin[2];

    ext_x = gWorldInfo.worldmax[0] - DynGridMinX;
    ext_z = gWorldInfo.worldmax[2] - DynGridMinZ;
    ext = (ext_x > ext_z) ? ext_x : ext_z;

    MaxEnemyRad = maxerad;
    MaxItemRad = maxirad;
    DynGridSize = ext * sGridExtentMul;
    InvDynGridSize = (f32)(sGridDim / DynGridSize);
}

/* grid constants (.sdata2 0x803466A0). Defined after the code: defined
 * before it, the loads go to anonymous pool constants and one fmuls swaps
 * its operands. */
const f32 sGridZero = 0.0f;
const f32 sGridExtentMul = 0.015625f; /* 1/64 of the larger world extent */
const f64 sGridDim = 1.0;

/* this module's state (.sbss 0x803446A0..0x803446F0, .bss DynGrid),
 * emitted in reverse definition order */
f32 DynGridSize; /* cell size: 1/64 of the larger world extent */
f32 InvDynGridSize; /* cells per world unit */
f32 DynGridMinX; /* grid origin X (world min X) */
f32 DynGridMinZ; /* grid origin Z (world min Z) */
f32 MaxEnemyRad; /* StartEnemyGrid radius margin */
f32 MaxItemRad; /* StartItemGrid radius margin */
s32 itm_idx; /* NextGridItem: next Items index */
s32 itm_max_z;
s32 itm_max_x;
s32 itm_min_z;
s32 itm_min_x; /* NextGridItem query box (cells) */
s32 itm_z;
s32 itm_x; /* NextGridItem current cell */
s32 ene_idx; /* NextGridEnemy: next enemies index */
s32 ene_max_z;
s32 ene_max_x;
s32 ene_min_z;
s32 ene_min_x; /* NextGridEnemy query box (cells) */
s32 ene_z;
s32 ene_x; /* NextGridEnemy current cell */
DYNGRID DynGrid[DYNGRID_DIM][DYNGRID_DIM];
