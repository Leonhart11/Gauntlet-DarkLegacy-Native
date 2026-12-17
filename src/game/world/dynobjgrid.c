/* game/world/dynobjgrid.c: 0x80043A78-0x800444C0 (Xbox dynobjgrid.obj). */

#include "types.h"
#include "game/world/dynobjgrid.h"
#include "game/mbobject.h"
#include "game/worldinfo.h"
#include "game/worldobj.h"
#include "game/ps2/ml_error.h"
#include "game/sys/ml_mem.h"
#include "game/mb/mb_util.h"
#include "game/world/worldcol.h"

/* Dynamic world-object collision grid.  Collidable world objects are bucketed
 * into a grid sized to the level bounds (cell size dyngrid_width) and rebuilt
 * every frame.  A rolling ObjCheckNum stamp keeps a single query from testing
 * an object twice even when it spans several cells.
 *
 * GC .text order is the reverse of Xbox dynobjgrid.obj's: WorldDynCollide,
 * NextDynGrid, CreateDynobjGrid, InitDynobjGrid.  The Xbox CalcMaxObjSize and
 * InitDynobjList have no GC symbol; their work is inside InitDynobjGrid.
 */

/* .sdata */
f32 dyngrid_width = 10.0f;   /* cell size */
f32 dyngrid_invwidth = 0.1f; /* 1.0 / cell size */

extern void* memset(void* p, s32 c, s32 n);

s32 NextDynGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad,
                s32 dstartx, s32 dendx, s32 dstartz, s32 dendz);

/* Grid clamps, inlined into WorldDynCollide and CreateDynobjGrid. The Xbox
 * PDB lists no such function in dynobjgrid.obj (macros or always inlined
 * there), so the names are descriptive, not original. WorldDynCollide
 * matches only with its X clamp through DynClampX and its Z clamp written
 * out (both inlined: frame 8 bytes too big; neither: 8 too small); the
 * original's spelling there is not known. */
static inline s32 DynClampX(s32 v)
{
    return (v < 0) ? 0 : (v > num_dyngridx - 1 ? num_dyngridx - 1 : v);
}

static inline s32 DynClampZ(s32 v)
{
    return (v < 0) ? 0 : (v > num_dyngridz - 1 ? num_dyngridz - 1 : v);
}

void WorldDynCollide(int mask, int nocol, f32 dstartx, f32 dendx, f32 dstartz, f32 dendz,
                    f32 dx, f32 dz, f32 slope, f32 rad)
{
    s32 x, z;
    GRID_DYN_ENTRY* e;
    DYNOBJ* d;
    WorldObj* o;
    s32 side;
    s32 head;
    s32 ret;

    ObjCheckNum = ObjCheckNum + 1;
    if (ObjCheckNum > 64000)
        ObjCheckNum = 1;

    x = (s32)((dstartx - gWorldInfo.worldmin[0]) * dyngrid_invwidth);
    z = (s32)((dstartz - gWorldInfo.worldmin[2]) * dyngrid_invwidth);
    /* only the X clamp through the inline: both inlined makes the frame 8
     * bytes too big, neither 8 bytes too small */
    x = DynClampX(x);
    z = (z < 0) ? 0 : (z > num_dyngridz - 1 ? num_dyngridz - 1 : z);

    for (;;) {
        head = dyngrid[z * num_dyngridx + x];
        while (head != 0) {
            e = &dyngrid_list[head];
            d = &dynobj_list[e->dynobj_idx];
            if (d->visited != ObjCheckNum) {
                d->visited = ObjCheckNum;
                o = &gWorldInfo.wobjs[d->wobjidx];
                side = o->nocol;
                if (o->parent)
                    side |= o->parent->nocol;
                if ((o->flags & mask) && !(side & nocol) &&
                    !(o->flags & 0x10000000) && o->ctriidx >= 0) {
                    WorldObjCollide(rad, o, o->nctris, NULL, &d->mat[0][0]);
                    ret = ExitCollisionEarly();
                    if (ret)
                        goto exit;
                }
            }
            head = e->next;
        }
        ret = ExitCollisionEarly();
        if (ret)
            break;
        ret = NextDynGrid(&x, &z, dx, dz, slope, rad, (s32)dstartx, (s32)dendx, (s32)dstartz, (s32)dendx);
        if (!ret)
            break;
    }
exit:
    return;
}

/* Grid row of a world z; inlined in NextDynGrid's candidate tests (using it
 * for the final edge row too makes the frame bigger). No Xbox PDB symbol;
 * descriptive name. */
static inline s32 DynRowOf(f32 v)
{
    return (s32)((v - gWorldInfo.worldmin[2]) * dyngrid_invwidth);
}

/* DDA step: advance (*gridx,*gridz) to the next grid cell the swept segment
 * crosses, returning 1 while still inside the grid and 0 once it leaves.
 *
 * dstartx/dendx/dstartz/dendz are WorldDynCollide's coordinates truncated to int; the code
 * converts them back with the signed int-to-double sequence (14 xoris). */
s32 NextDynGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad,
                s32 dstartx, s32 dendx, s32 dstartz, s32 dendz)
{
    s32 x;
    s32 z;
    s32 forward;
    f32 xedge;
    f32 candidate;
    f32 step;
    f32 delta;

    x = *gridx;
    z = *gridz;

    if (dx == 0.0) {
        if (dz >= 0.0) {
            step = rad;
            forward = 1;
            z++;
        } else {
            step = -rad;
            forward = 0;
            z--;
        }
        xedge = (f32)(x + 1) * dyngrid_width + gWorldInfo.worldmin[0];
    } else {
        if (slope >= 0.0) {
            step = rad;
            forward = 1;
            z++;
        } else {
            step = -rad;
            forward = 0;
            z--;
        }
        xedge = (f32)(x + 1) * dyngrid_width + gWorldInfo.worldmin[0];
        dz = slope * (xedge - (f32)dstartx);
    }

    if (z >= 0 && z < num_dyngridz) {
        candidate = (f32)dstartz + dz + 2.0f * step;
        if (forward) {
            if (candidate > (f32)dendz)
                candidate = (f32)dendz;
            if (z <= DynRowOf(candidate)) {
                *gridz = z;
                return 1;
            }
        } else {
            if (candidate < (f32)dendz)
                candidate = (f32)dendz;
            if (z >= DynRowOf(candidate)) {
                *gridz = z;
                return 1;
            }
        }
    }

    if (xedge > (f32)dendx)
        return 0;
    if (x + 1 >= num_dyngridx)
        return 0;

    if (dx == 0.0 || xedge - (f32)dstartx < 2.0f * rad) {
        xedge = (f32)dstartz;
    } else {
        xedge += dyngrid_width;
        delta = (f32)dstartx + 2.0f * rad;
        delta = xedge - delta;
        if (delta > 0.0)
            xedge = delta * slope + (f32)dstartz;
        else
            xedge = (f32)dstartz;
    }

    if ((forward && xedge > (f32)dendz) ||
        (!forward && xedge < (f32)dendz)) {
        xedge = (f32)dendz;
    }

    z = (s32)((xedge - gWorldInfo.worldmin[2]) * dyngrid_invwidth);
    if (z >= num_dyngridz || z < 0)
        return 0;

    *gridx = x + 1;
    *gridz = z;
    if (x + 1 < 0 || z < 0)
        FatalErrorC("GRID ERROR", 0x800000);
    return 1;
}

/* Inlined into CreateDynobjGrid; no Xbox PDB symbol, descriptive name. */
static inline f32* DynObjPos(WorldObj* o, DYNOBJ* d)
{
    f32* p;

    if (o->flags & 0x01000000)
        p = d->mat[3];
    else if (o->flags & 0x00001000)
        p = ((mbnode*)o->nodeptr)->mat[3];
    else
        p = o->pos;
    return p;
}

/* Per-frame rebuild: clear the entry pool and grid, then rasterize each live
 * object's footprint bbox into every cell it overlaps. */
void CreateDynobjGrid(void)
{
    s32 i;
    s32 cx, cz;
    s32 minGx, maxGx, zlo, zhi;
    WorldObj* o;
    DYNOBJ* d;
    f32* p;

    memset(dyngrid_list, 0, (dyngrid_index + 1) * 4);
    memset(dyngrid, 0, dyngridsize * 2);
    dyngrid_index = 0;

    for (i = 0; i < dynobj_count; i++) {
        d = &dynobj_list[i];
        o = &gWorldInfo.wobjs[d->wobjidx];
        if (o->flags & 0x01000000)
            GetWorldMat(o->nodeptr, &d->mat[0][0], 0);
        d->visited = 0;
        p = DynObjPos(o, d);
        minGx = (s32)((p[0] - o->rad - gWorldInfo.worldmin[0]) * dyngrid_invwidth);
        maxGx = (s32)((p[0] + o->rad - gWorldInfo.worldmin[0]) * dyngrid_invwidth);
        zlo = (s32)((p[2] - o->rad - gWorldInfo.worldmin[2]) * dyngrid_invwidth);
        zhi = (s32)((p[2] + o->rad - gWorldInfo.worldmin[2]) * dyngrid_invwidth);
        /* The clamp inlines' parameter slots make lower X's fctiwz result
         * be stored twice (stfd at +0x10C and +0x120). */
        minGx = DynClampX(minGx);
        maxGx = DynClampX(maxGx);
        zlo = DynClampZ(zlo);
        zhi = DynClampZ(zhi);
        for (cz = zlo; cz <= zhi; cz++) {
            for (cx = minGx; cx <= maxGx; cx++) {
                u16* cell;
                dyngrid_index++;
                dyngrid_list[dyngrid_index].dynobj_idx = (s16)i;
                /* Link the written entry into its cell.  Computing this
                 * address before the store above changes main.dol. */
                cell = &dyngrid[cz * num_dyngridx + cx];
                dyngrid_list[dyngrid_index].next = *cell;
                *cell = dyngrid_index;
            }
        }
    }
}

/* Xbox dynobjgrid.obj statics CalcMaxObjSize (0x37) and InitDynobjList
 * (0x1AD), no GC symbols: inlined. Signatures from the Xbox PDB:
 * int CalcMaxObjSize(struct worldobj *wobj, float gridHeight, float
 * gridWidth), int InitDynobjList(void). With the two float parameters (both
 * passed dyngrid_width, so the divisions merge) InitDynobjGrid's frame pad
 * shrinks from 24 to 8 bytes (two int locals: 8; one: 16).
 * CalcMaxObjSize: entry-pool cells an object of this radius can cover.
 * InitDynobjList: fill dynobj_list[].wobjidx from the grid header's object
 * list and return the entry-pool size. Where InitDynobjGrid's own code ends
 * and InitDynobjList's begins is not known: moving the dynobj_list
 * allocation into InitDynobjList builds the same, and the Xbox sizes
 * (InitDynobjGrid 0xAD, InitDynobjList 0x1AD) say the list function did more
 * than this loop. */
static inline s32 CalcMaxObjSize(WorldObj* wobj, f32 gridHeight, f32 gridWidth)
{
    s32 nx = (s32)(2.0 * wobj->rad / gridWidth) + 2;
    s32 nz = (s32)(2.0 * wobj->rad / gridHeight) + 2;

    return nx * nz;
}

static inline s32 InitDynobjList(void)
{
    s32 i;
    u32 hdr;
    s32 count;
    s32 total;
    s32 ofs;
    s16 objidx;

    hdr = *(u32*)gWorldInfo.grid;
    count = hdr >> 22;
    ofs = hdr & 0x3FFFFF;
    total = 0;
    for (i = total; i < count; i++) {
        objidx = *(s16*)(gWorldInfo.gridobjlist + ofs);
        ofs += 2;
        dynobj_list[i].wobjidx = objidx;
        total += CalcMaxObjSize(&gWorldInfo.wobjs[objidx], dyngrid_width, dyngrid_width);
    }
    return total;
}

/* Load-time init: derive the grid dimensions from the level bounds, then
 * allocate the grid array, the per-object record list and the entry pool. */
void InitDynobjGrid(void)
{
    s32 total;
    u8 unused[8];

    num_dyngridx = (s32)((gWorldInfo.worldmax[0] - gWorldInfo.worldmin[0]) / dyngrid_width) + 1;
    num_dyngridz = (s32)((gWorldInfo.worldmax[2] - gWorldInfo.worldmin[2]) / dyngrid_width) + 1;
    dyngridsize = num_dyngridx * num_dyngridz;
    dyngrid = (u16*)AllocMem(dyngridsize * 2);

    dynobj_count = *(u32*)gWorldInfo.grid >> 22;
    dynobj_list = (DYNOBJ*)AllocMem(dynobj_count * 68);

    total = InitDynobjList();
    dyngrid_count = total + 1;
    dyngrid_list = (GRID_DYN_ENTRY*)AllocMem(dyngrid_count * 4);
    memset(dyngrid_list, 0, dyngrid_count * 4);
    dyngrid_index = 0;
}

/* this module's .sbss (0x803446F0..0x80344718), defined in reverse address
 * order (MWCC allocates .sbss in reverse order of definition) */
s32 ObjCheckNum; /* rolling per-query stamp */
s32 num_dyngridz;
s32 num_dyngridx;
s32 dyngridsize; /* num_dyngridx * num_dyngridz */
u16* dyngrid; /* cell -> head entry index */
s32 dyngrid_index; /* write cursor into dyngrid_list */
s32 dyngrid_count;
GRID_DYN_ENTRY* dyngrid_list; /* pool of object/next-entry pairs */
s32 dynobj_count;
DYNOBJ* dynobj_list; /* per-object records */
