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
 * sItems[].gridnext and one through gEnemies[].gridnext. Rebuilt every frame
 * by SetupDynGrid. dynobjgrid.c is a separate grid of world objects.
 *
 *   0x800433EC NextGridEnemy   - next sItems index, or -1
 *   0x80043490 StartEnemyGrid  - start an sItems query (cell box around pos)
 *   0x800435EC NextGridItem    - next gEnemies index, or -1
 *   0x80043694 StartItemGrid   - start a gEnemies query
 *   0x800437F0 SetupDynGrid    - clear the grid, link all items then enemies
 *   0x80043A04 InitDynGrid     - grid origin and scale from the world bounds
 *
 * The pools are certain (link fields, and the callers: items.c and player.c
 * use NextGridEnemy with sItems, enemy.c NextGridItem with gEnemies). GUESS:
 * which GC pair carries which Xbox name. GC lays the rest of this unit out in
 * reverse Xbox order, and that order would name the sItems pair
 * NextGridItem/StartItemGrid; settling it needs an Xbox caller of either pair.
 * Xbox DynGridX, DynGridZ, PlaceItemInGrid and PlaceEnemyInGrid have no GC
 * symbol (inlined). */





static int clampcell(int v)
{
    if (v < 0)
        v = 0;
    if (v >= DYNGRID_DIM)
        v = DYNGRID_DIM - 1;
    return v;
}

/* Next sItems index in the query box, or -1. */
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
        ene_idx = enegrid[ene_z][ene_x].enemy;
    }
    if (idx >= 0) {
        ene_idx = sItems[idx].gridnext;
        return idx;
    }
    return -1;
}

/* Start an sItems query: the box of cells within r + enegrid_ene_pad of pos
 * in X and Z (within -r if r <= 0), then load the first cell. */
void StartEnemyGrid(f32* pos, f32 r)
{
    int mnx, mnz;
    f32 pad;
    u8 unused[16];

    if (r > sGridZero)
        pad = enegrid_ene_pad + r;
    else
        pad = -r;

    ene_min_x = mnx = clampcell((int)((pos[0] - pad - enegrid_x0) * enegrid_invwidth));
    ene_min_z = mnz = clampcell((int)((pos[2] - pad - enegrid_z0) * enegrid_invwidth));
    ene_max_x = clampcell((int)((pos[0] + pad - enegrid_x0) * enegrid_invwidth));
    ene_max_z = clampcell((int)((pos[2] + pad - enegrid_z0) * enegrid_invwidth));

    ene_x = mnx;
    ene_z = mnz;
    ene_idx = enegrid[mnz][mnx].enemy;
}

/* Next gEnemies index in the query box, or -1. */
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
        itm_idx = enegrid[itm_z][itm_x].item;
    }
    if (idx >= 0) {
        itm_idx = gEnemies[idx].gridnext;
        return idx;
    }
    return -1;
}

void StartItemGrid(f32* pos, f32 r)
{
    int mnx, mnz;
    f32 pad;
    u8 unused[16];

    if (r > sGridZero)
        pad = enegrid_itm_pad + r;
    else
        pad = -r;

    itm_min_x = mnx = clampcell((int)((pos[0] - pad - enegrid_x0) * enegrid_invwidth));
    itm_min_z = mnz = clampcell((int)((pos[2] - pad - enegrid_z0) * enegrid_invwidth));
    itm_max_x = clampcell((int)((pos[0] + pad - enegrid_x0) * enegrid_invwidth));
    itm_max_z = clampcell((int)((pos[2] + pad - enegrid_z0) * enegrid_invwidth));

    itm_x = mnx;
    itm_z = mnz;
    itm_idx = enegrid[mnz][mnx].item;
}

/* Rebuild the whole grid for this frame: wipe all cells, then push every live
 * item, then every live enemy, onto the head of its cell's list. */
void SetupDynGrid(void)
{
    s32 i, cx;
    u8 unused[32];
    register DynGridCell (*grid)[DYNGRID_DIM] = enegrid;
    DynGridCell* row;
    DynGridCell* cell;
    register s32 cz;

    cz = 0;
    while (cz < DYNGRID_DIM) {
        row = grid[cz];
        for (cx = 0; cx < DYNGRID_DIM; cx++) {
            cell = &row[cx];
            cell->item = -1;
            cell->enemy = -1;
        }
        cz++;
    }

    for (i = 0; i < sNumItems; i++) {
        s16 old;
        s16* slot;
        Item* e = &sItems[i];
        if (e->active == -1)
            continue;
        if (e->info->type == -1)
            continue;
        cx = clampcell((int)((e->objgrp.worldmat[3][0] - enegrid_x0) * enegrid_invwidth));
        cz = clampcell((int)((e->objgrp.worldmat[3][2] - enegrid_z0) * enegrid_invwidth));
        slot = &grid[cz][cx].enemy;
        old = *slot;
        *slot = (s16)i;
        e->gridnext = old;
    }

    {
    f32 itemX0 = enegrid_x0;
    f32 itemInv = enegrid_invwidth;
    f32 itemZ0 = enegrid_z0;
    for (i = 0; i < gNumEnemies; i++) {
        s16 old;
        s16* slot;
        Enemy* it = &gEnemies[i];
        if (!it->state)
            continue;
        cx = clampcell((int)((it->objgrp.worldmat[3][0] - itemX0) * itemInv));
        cz = clampcell((int)((it->objgrp.worldmat[3][2] - itemZ0) * itemInv));
        slot = &grid[cz][cx].item;
        old = *slot;
        *slot = (s16)i;
        it->gridnext = old;
    }
    }
}

/* Derive grid origin and world->cell scale from the current world bounds.
 * pads are the per-object-class query margins. */
void InitDynGrid(f32 item_pad, f32 enemy_pad)
{
    f32 ext_x, ext_z, ext;

    enegrid_x0 = gWorldInfo.worldmin[0];
    enegrid_z0 = gWorldInfo.worldmin[2];

    ext_x = gWorldInfo.worldmax[0] - enegrid_x0;
    ext_z = gWorldInfo.worldmax[2] - enegrid_z0;
    ext = (ext_x > ext_z) ? ext_x : ext_z;

    enegrid_itm_pad = item_pad;
    enegrid_ene_pad = enemy_pad;
    enegrid_width = ext * sGridExtentMul;
    enegrid_invwidth = (f32)(sGridDim / enegrid_width);
}

/* grid constants (.sdata2 0x803466A0). Defined after the code: defined
 * before it, the loads go to anonymous pool constants and one fmuls swaps
 * its operands. */
const f32 sGridZero = 0.0f;
const f32 sGridExtentMul = 0.015625f; /* 1/64 of the larger world extent */
const f64 sGridDim = 1.0;

/* this module's state (.sbss 0x803446A0..0x803446F0, .bss enegrid),
 * emitted in reverse definition order */
f32 enegrid_width; /* cell size: 1/64 of the larger world extent */
f32 enegrid_invwidth; /* cells per world unit */
f32 enegrid_x0; /* grid origin X (world min X) */
f32 enegrid_z0; /* grid origin Z (world min Z) */
f32 enegrid_itm_pad; /* StartItemGrid radius margin */
f32 enegrid_ene_pad; /* StartEnemyGrid radius margin */
s32 ene_idx; /* NextGridEnemy: next sItems index */
s32 ene_max_z;
s32 ene_max_x;
s32 ene_min_z;
s32 ene_min_x; /* NextGridEnemy query box (cells) */
s32 ene_z;
s32 ene_x; /* NextGridEnemy current cell */
s32 itm_idx; /* NextGridItem: next gEnemies index */
s32 itm_max_z;
s32 itm_max_x;
s32 itm_min_z;
s32 itm_min_x; /* NextGridItem query box (cells) */
s32 itm_z;
s32 itm_x; /* NextGridItem current cell */
DynGridCell enegrid[DYNGRID_DIM][DYNGRID_DIM];
