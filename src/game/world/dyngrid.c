/* game/world/dyngrid.c: 0x800433EC-0x80043A78. From sabishii-bit's Gauntlet decomp (game/world/dyngrid.c), names mapped to this project's symbols. */
#include "types.h"
#include "game/dyngrid.h"
#include "game/enemy.h"
#include "game/item.h"
#include "game/worldinfo.h"

/* game/world/dyngrid.c  (Xbox PDB module DYNGRID.OBJ)
 *
 * Fixed 64x64 spatial grid used to accelerate "what enemies / items are near
 * point P" queries.  Each cell holds the head index of a per-cell singly
 * linked list (one list of enemies, one of items); objects thread themselves
 * through their cell via a link field.  Rebuilt every frame by SetupDynGrid.
 *
 * This static enemy/item grid ("enegrid" here) is distinct from the dynamic
 * world-object grid in dynobjgrid.c (the authentic "dyngrid").
 *
 * .text range: 0x800433EC - 0x80043A78 (6 functions).
 *
 * Function map (GC addr -> DYNGRID.OBJ name; GC emits in reverse Xbox source
 * order).  Despite their names, the first pair walks sItems and the second
 * walks gEnemies; this is verified from both the link fields and callers:
 *   0x800433EC NextGridEnemy   - advance sItems iterator, return index/-1
 *   0x80043490 StartEnemyGrid  - seed sItems iterator from center + radius
 *   0x800435EC NextGridItem    - advance gEnemies iterator, return index/-1
 *   0x80043694 StartItemGrid   - seed gEnemies iterator from center + radius
 *   0x800437F0 SetupDynGrid    - clear grid, relink all enemies then items
 *                                (PlaceEnemyInGrid/PlaceItemInGrid inlined)
 *   0x80043A04 InitDynGrid     - derive grid origin/scale from world bounds
 *
 * DynGridX/DynGridZ and the two Place* helpers present in the Xbox build were
 * inlined by the GC compiler and have no standalone GC address.
 */

/* --- grid geometry --- */
typedef struct DynGridCell {
    s16 item;  /* head index into the item list for this cell (-1 == empty) */
    s16 enemy; /* head index into the enemy list for this cell (-1 == empty) */
} DynGridCell;

#define DYNGRID_DIM 64

/* External object pools / counts (owned by the enemy & item managers).
 * The Enemy-named iterators walk sItems; the Item-named ones walk gEnemies. */
extern Item* sItems;    /* sItems pool base (symbol still named lbl_ here) */
extern s32 sNumItems;         /* sItems pool count */

#define ene_pool sItems
#define ene_pool_num sNumItems
#define itm_pool gEnemies
#define itm_pool_num gNumEnemies
#define gWorldBounds gWorldInfo

/* Tuning constants that live in the module's read-only pool. */
extern const f32 sGridZero;   /* 0.0f */
extern const f32 sGridExtentMul;   /* grid extent multiplier */
extern const f64 sGridDim;   /* 1.0 */

#define kGridZero sGridZero
#define kGridExtentMul sGridExtentMul
#define kGridDim sGridDim

/* --- module state (DYNGRID.OBJ file-locals) --- */
extern DynGridCell enegrid[DYNGRID_DIM][DYNGRID_DIM]; /* enegrid */

extern s32 itm_x, itm_z;                 /* current item iterator cell */
extern s32 itm_min_x, itm_min_z;         /* item query bbox (cells) */
extern s32 itm_max_x, itm_max_z;
extern s32 itm_idx;                      /* current item list index */

extern s32 ene_x, ene_z;                 /* current enemy iterator cell */
extern s32 ene_min_x, ene_min_z;         /* enemy query bbox (cells) */
extern s32 ene_max_x, ene_max_z;
extern s32 ene_idx;                      /* current enemy list index */

extern f32 enegrid_ene_pad;              /* radius margin for enemy queries */
extern f32 enegrid_itm_pad;              /* radius margin for item queries */
extern f32 enegrid_z0;                   /* grid origin Z (world min Z) */
extern f32 enegrid_x0;                   /* grid origin X (world min X) */
extern f32 enegrid_invwidth;             /* cells per world unit */
extern f32 enegrid_width;                /* grid physical size */

static int clampcell(int v)
{
    if (v < 0)
        v = 0;
    if (v >= DYNGRID_DIM)
        v = DYNGRID_DIM - 1;
    return v;
}

/* Advance the historically Enemy-named iterator over sItems. */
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
        ene_idx = ene_pool[idx].gridnext;
        return idx;
    }
    return -1;
}

/* Seed the enemy iterator for a circular query at pos (x=pos[0], z=pos[2])
 * with radius r, then load the first candidate cell. */
void StartEnemyGrid(f32* pos, f32 r)
{
    int mnx, mnz;
    f32 pad;
    u8 unused[16];

    if (r > kGridZero)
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

/* Historically Item-named counterpart; this one walks gEnemies. */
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
        itm_idx = itm_pool[idx].gridnext;
        return idx;
    }
    return -1;
}

void StartItemGrid(f32* pos, f32 r)
{
    int mnx, mnz;
    f32 pad;
    u8 unused[16];

    if (r > kGridZero)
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
 * enemy and item onto the head of its cell's list.  (PlaceEnemyInGrid and
 * PlaceItemInGrid were inlined into this function by the GC compiler.) */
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

    for (i = 0; i < ene_pool_num; i++) {
        s16 old;
        s16* slot;
        Item* e = &ene_pool[i];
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
    for (i = 0; i < itm_pool_num; i++) {
        s16 old;
        s16* slot;
        Enemy* it = &itm_pool[i];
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

    enegrid_x0 = gWorldBounds.worldmin[0];
    enegrid_z0 = gWorldBounds.worldmin[2];

    ext_x = gWorldBounds.worldmax[0] - enegrid_x0;
    ext_z = gWorldBounds.worldmax[2] - enegrid_z0;
    ext = (ext_x > ext_z) ? ext_x : ext_z;

    enegrid_itm_pad = item_pad;
    enegrid_ene_pad = enemy_pad;
    enegrid_width = ext * kGridExtentMul;
    enegrid_invwidth = (f32)(kGridDim / enegrid_width);
}

/* grid constants (.sdata2 0x803466A0); defined after the code, which reads
 * them through the extern declarations above as memory loads */
const f32 sGridZero = 0.0f;
const f32 sGridExtentMul = 0.015625f; /* 1/64 of the larger world extent */
const f64 sGridDim = 1.0;

/* this module's state (.sbss 0x803446A0..0x803446F0, .bss enegrid); defined
 * after the code and in reverse address order (MWCC allocates in reverse) */
f32 enegrid_width;
f32 enegrid_invwidth;
f32 enegrid_x0;
f32 enegrid_z0;
f32 enegrid_itm_pad;
f32 enegrid_ene_pad;
s32 ene_idx;
s32 ene_max_z;
s32 ene_max_x;
s32 ene_min_z;
s32 ene_min_x;
s32 ene_z;
s32 ene_x;
s32 itm_idx;
s32 itm_max_z;
s32 itm_max_x;
s32 itm_min_z;
s32 itm_min_x;
s32 itm_z;
s32 itm_x;
DynGridCell enegrid[DYNGRID_DIM][DYNGRID_DIM];
