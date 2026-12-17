/*
 * game/world/worldcol.c (Xbox WORLDCOL.OBJ), .text 0x8000CF40-0x8000E8E8.
 * World collision probes: WorldCollide sweeps a sphere/line through the static
 * world grid and the dynamic objects; the small wrappers set col_flags and the
 * col_min_ny/col_max_ny normal-y range, then call it.
 *
 * Built with cflags_demo (-Cpp_exceptions on: each of the 13 non-leaf
 * functions has an extab entry; -str reuse,readonly) plus -inline noauto.
 */
/* Not types.h: this file declares its own primitives with s32 as `signed int`.
 * With `signed long`, 105 of WorldCollide's 472 instructions change (same
 * size). */
typedef signed char s8;
typedef signed short s16;
typedef signed int s32;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef float f32;
typedef double f64;
typedef int BOOL;
#define TRUE 1
#define FALSE 0
#define NULL 0
/* Mark types.h as included so game headers use the primitives above. */
#define TYPES_H

#include "game/world/worldcol.h"

/* View of this file's whole .bss from col_pos (0x8023CA40): hitPt is col_pos,
 * hit is gWallCollisionResult, and hitAlt..startV are gFloorCollisionInfo
 * +0x30..+0x74 (hitAlt/bestAlt/objAlt sit where a FloorCollisionResult has
 * mtx[3], hitScore and obj). */
typedef struct WorldCollisionResult {
    f32 hitPt[3];      /* 0x000 closest hit point */
    u8 _pad0c[0x4C];
    FloorCollisionResult hit; /* 0x058 result record (0x8023CA98) */
    u8 _padA0[0x78];
    f32 hitAlt[3];     /* 0x118 secondary-channel hit point */
    u8 _pad124[4];
    f32 bestAlt;       /* 0x128 secondary-channel best score */
    void* objAlt;      /* 0x12C secondary-channel object (flag 0x200 objects) */
    f32 dirV[4];       /* 0x130 query direction (normalised) */
    f32 endV[4];       /* 0x140 query end point */
    f32 startV[3];     /* 0x150 query start point */
} WorldCollisionResult;

/* Local view of struct worldobj (game/worldobj.h, Xbox worldobj): only the
 * fields used here. */
typedef struct worldobj {
    u8 _pad00[0x10];
    u32 flags;        /* 0x10 */
    u8 _pad14[4];
    struct worldobj* parent; /* 0x18 */
    f32 pos[3];       /* 0x1C */
    f32* mat;         /* 0x28 Xbox nodeptr; read as the node's matrix (mbnode.mat at +0) */
    u8 _pad2c[4];
    f32 radius;       /* 0x30 Xbox rad */
    u8 _pad34;
    u8 group;         /* 0x35 Xbox nocol: probe modes (WorldCollide's mode) that skip this object */
    u8 _pad36[2];
    s32 triBase;      /* 0x38 Xbox ctriidx */
} WObj;

typedef struct CollisionPoint {
    f32 x;
    f32 y;
    f32 z;
    f32 _unused;
} CollisionPoint;

/* Local view of coltri (game/worldinfo.h; stride 0x28) */
typedef struct coltri {
    s16 layerLo;  /* 0x00 Xbox miny */
    s16 layerHi;  /* 0x02 Xbox maxy */
    f32 scale;    /* 0x04 basis scale (inverse XZ length) */
    f32 nx;       /* 0x08 plane normal */
    f32 ny;       /* 0x0C */
    f32 nz;       /* 0x10 */
    u8  _pad14[20];
} WorldTri;

/* per-row column record of the static grid (stride 8) */
typedef struct WorldGridCol {
    u16 min;   /* 0x00 first occupied X cell   */
    u16 max;   /* 0x02 last occupied X cell    */
    u32 base;  /* 0x04 index into cell words   */
} WorldGridCol;

/* View of gWorldInfo (world.c, 0x8028CA8C) */
typedef struct WorldGridInfo {
    u8  _pad00[4];
    u8* objs;        /* 0x04 world object array, stride 0x3C */
    WorldTri* tris;  /* 0x08 triangle records          */
    WorldGridCol* cols; /* 0x0C per-Z-row column records */
    u32* cells;      /* 0x10 packed cell words (off|cnt<<22) */
    u8* lists;       /* 0x14 per-cell object/tri lists */
    f32 originX;     /* 0x18 grid origin X             */
    u8  _pad1c[4];
    f32 originZ;     /* 0x20 grid origin Z             */
    u8  _pad24[0x24];
    f32 cellW;       /* 0x48 world units per grid cell */
    f32 invCell;     /* 0x4C 1 / cellW                 */
    s32 gridW;       /* 0x50 cells across (X)          */
    s32 gridD;       /* 0x54 cells deep (Z)            */
    s32 stamp;       /* 0x58 rolling visited stamp     */
    char* marks;     /* 0x5C per-tri visited stamps    */
    u8  _pad60[0x44];
} WorldGridInfo;

/* Defined at the end of the file: defining them here changes main.dol. */
extern u8 col_pos[0x10];
extern f32 gCameraCollisionResult[18];
/* Typed view of the .bss block. WorldCollide keeps `u8* wb = col_pos`:
 * initialising wb from WCHAN, typed or cast back to u8*, changes main.dol. */
#define WCHAN ((WorldCollisionResult*)col_pos)
extern WorldGridInfo gWorldInfo; /* world/world.c WorldInfo, through this file's grid view */
/* world/btricol.c. Not via game/world/btricol.h: it includes game/worldinfo.h,
 * whose coltri conflicts with the view above, and declares BTriLineCol with a
 * different parameter order. */
extern f32 col_end_local[4];   /* query end, in the object's space */
extern f32 col_start_local[4];   /* query origin, in the object's space */
extern f32 gIdentityMatrix[16];
extern f32 gFlipYZMatrix[16];

#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
void GetWorldMat(void* node, f32* mtx, s32 mode);
s32 TriLineCol(WorldTri* tri, f32* hit);
f32 BTriLineCol(f32 radius, WorldTri* tri, f32* hit);
void WorldDynCollide(s32 flags, s32 mode, f32 minx, f32 maxx, f32 minz,
                     f32 maxz, f32 dx, f32 dz, f32 slope, f32 rad);

u32 WorldCollide(f32 radius, void* from, void* to, f32* result, s32 flags, s32 mode);
void CreateMat3Norm(f32 scale, f32* mtx, f32* normal);
s32 NextGrid(s32* gx, s32* gz, f32 dx, f32 dz, f32 slope, f32 radius);
void WorldObjCollide(f32 rad, WObj* obj, s32 count, s16* list, f32* mtx);
f32 CTriListCollide(f32 radius, s32 base, s32 count, WorldTri** outTri,
                    s16* idxList, f32* outPt, s32 layerLo, s32 layerHi,
                    s32 noFilter);

/* This file's .sbss: MWCC allocates it in reverse order of definition, so these
 * are listed from the highest address (0x803441A0) down to 0x80344160. */
f32 col_seg_len;
f32 col_bottom_y;
f32 col_top_y;
f32 col_min_ny;       /* lower y limit for triangle normals */
f32 col_max_ny;       /* upper y limit for triangle normals */
char col_stamp;      /* current visited stamp */
s32 col_flags;       /* probe flags */
WorldTri* col_tri;
s32 col_tri_idx;
f32 worldminz;
f32 worldminx;
f32 endz;
f32 endx;
f32 startz;
f32 startx;
f32 col_dist;       /* closest hit score */
WObj* col_obj;     /* closest hit object */

BOOL CameraCollide(void* from, void* to) {
    col_flags = 3;
    col_min_ny = -2.0f;
    col_max_ny = 2.0f;
    if (WorldCollide(0.1f, from, to, gCameraCollisionResult, 0x3E, 0) != 0) {
        return TRUE;
    }
    return FALSE;
}

struct worldobj* WeaponWallCollide(f32 radius, f32* from, f32* to, f32* out) {
    u32 res;
    col_flags = 7;
    col_min_ny = -2.0f;
    col_max_ny = 2.0f;
    res = WorldCollide(radius, from, to, (f32*)&WCHAN->hit, 0x23E, 4);
    if (out != NULL) {
        if (res != 0) {
            out[0] = WCHAN->hit.mtx[3][0];
            out[1] = WCHAN->hit.mtx[3][1];
            out[2] = WCHAN->hit.mtx[3][2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

/* If pos + vel ends closer than `dist` to the wall plane (through `point`,
 * unit `normal`; XZ only), push vel's X and Z back out along the normal.
 * The minor axis is pushed only when vel moves the same way as the push. An
 * axis whose push is not smaller than 0.5 * dist + |vel| is zeroed instead.
 * Returns 0 for no contact, 1 when slid, -1 when an axis was zeroed. */
s32 SlideAlongWall(f32 *pos, f32 *vel, f32 *point, f32 *normal, f32 dist) {
    s32 ret;
    s32 zMajor;
    f32 push;
    f32 vx;
    f32 vz;
    f32 d;
    f32 dx;
    f32 dz;

    dx = pos[0] + vel[0] - point[0];
    dz = pos[2] + vel[2] - point[2];
    d = dx * normal[0] + dz * normal[2] - dist;
    vz = vel[2] < 0.0 ? -vel[2] : vel[2];
    vx = vel[0];
    if ((vx < 0.0 ? -vx : vx) < vz) {
        zMajor = 1;
    } else {
        zMajor = 0;
    }
    if (d < 0.0f) {
        push = normal[0] * d;
        ret = 1;
        if (zMajor || (vx > 0.0f && push > 0.0f) || (vx < 0.0f && push < 0.0f)) {
            if ((push < 0.0 ? -push : push) < 0.5 * dist + (vx < 0.0 ? -vx : vx)) {
                vel[0] -= push;
            } else {
                ret = -1;
                vel[0] = 0.0f;
            }
        }
        push = normal[2] * d;
        if (!zMajor || (vel[2] > 0.0f && push > 0.0f) || (vel[2] < 0.0f && push < 0.0f)) {
            if ((push < 0.0 ? -push : push) < 0.5 * dist + (vel[2] < 0.0 ? -vel[2] : vel[2])) {
                vel[2] -= push;
            } else {
                ret = -1;
                vel[2] = 0.0f;
            }
        }
        return ret;
    }
    return 0;
}

struct worldobj* EnemyWallCollide(f32 radius, f32* from, f32* to, f32* out) {
    u32 res;
    col_flags = 7;
    col_min_ny = -0.866f;
    col_max_ny = 0.866f;
    res = WorldCollide(radius, from, to, (f32*)&WCHAN->hit, 0x13A, 2);
    if (out != NULL) {
        if (res != 0) {
            out[0] = WCHAN->hit.mtx[3][0];
            out[1] = WCHAN->hit.mtx[3][1];
            out[2] = WCHAN->hit.mtx[3][2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

struct worldobj* PlayerWallCollide(f32* from, f32* to, f32* out, f32 radius) {
    u32 res;
    col_flags = 7;
    col_min_ny = -0.866f;
    col_max_ny = 0.866f;
    res = WorldCollide(radius, from, to, (f32*)&WCHAN->hit, 0x13A, 1);
    if (out != NULL) {
        if (res != 0) {
            out[0] = WCHAN->hit.mtx[3][0];
            out[1] = WCHAN->hit.mtx[3][1];
            out[2] = WCHAN->hit.mtx[3][2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

static inline void* WallProbe(f32* a, f32* b, f32* out, s32 flags, s32 mode, f32 r) {
    WorldCollisionResult* base = WCHAN;
    u32 res;
    col_flags = flags;
    if (out != NULL) {
        col_flags |= 2;
    }
    col_min_ny = -0.866f;
    col_max_ny = 0.866f;
    res = WorldCollide(r, a, b, (f32*)&base->hit, 0x13A, mode);
    if (out != NULL) {
        if (res != 0) {
            out[0] = base->hit.mtx[3][0];
            out[1] = base->hit.mtx[3][1];
            out[2] = base->hit.mtx[3][2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
        }
    }
    return (void*)res;
}

s32 FastWallCollide(f32* a, f32* b, f32* out, s32 mode) {
    s32 flags = 0x20;
    void* res;
    s32 hit;

    res = WallProbe(a, b, out, flags, mode, 0.1f);
    hit = res != NULL ? 1 : 0;
    return hit;
}

static inline s32 FloorProbe(f32* pos, s32 mode, f32 radius) {
    CollisionPoint from;
    CollisionPoint to;
    s32 hit = 0;
    gFloorCollisionResult.obj = (struct worldobj*)hit;
    from.x = pos[0];
    from.y = pos[1];
    from.z = pos[2];
    to.x = pos[0];
    to.y = pos[1];
    to.z = pos[2];
    from.y += 4.0f;
    to.y += -10.0f;
    col_flags = 7;
    col_min_ny = 0.5f;
    col_flags |= 0x10;
    col_max_ny = 2.0f;
    if (WorldCollide(radius, &from, &to, (f32*)&gFloorCollisionResult, 0x23C, mode) != 0) {
        hit = 1;
    }
    return hit;
}

f32 FloorPos(f32* pos, s32 mode, f32 def, f32 radius) {
    if (FloorProbe(pos, mode, radius) != 0) {
        return gFloorCollisionResult.mtx[3][1];
    }
    return def;
}

struct worldobj* FloorCollide(f32* point, FloorCollisionResult* obj, s32 flag, s32 mode, f32 radius, f32 dy1, f32 dy2) {
    CollisionPoint* pos = (CollisionPoint*)point;
    CollisionPoint a;
    CollisionPoint b;

    if (obj == NULL) {
        obj = &gFloorCollisionResult;
    }
    obj->obj = NULL;
    a.x = pos->x;
    a.y = pos->y;
    a.z = pos->z;
    b.x = pos->x;
    b.y = pos->y;
    b.z = pos->z;
    a.y += dy1;
    b.y += dy2;
    col_flags = 7;
    if (flag != 0) {
        col_flags |= 0x10;
    }
    col_min_ny = 0.5f;
    col_max_ny = 2.0f;
    return (struct worldobj*)WorldCollide(radius, &a, &b, (f32*)obj, 0x23C, mode);
}

static inline void copyVec(f32* dst, f32* src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

static inline void subVec(f32* dst, f32* a, f32* b) {
    dst[0] = a[0] - b[0];
    dst[1] = a[1] - b[1];
    dst[2] = a[2] - b[2];
}

/* Sweep a sphere/line query from `from` to `to` through the static world grid
 * (then the dynamic objects), recording the closest hit in col_obj/col_dist.
 * On a hit with `result` given: col_flags 4 writes the hit basis and 2 the
 * hit point into it, then obj and hitScore. Returns the hit object (0 for none). */
#define colDirV (((WorldCollisionResult*)(s32)wb)->dirV)
#define colEndV (((WorldCollisionResult*)(s32)wb)->endV)
#define colStartV (((WorldCollisionResult*)(s32)wb)->startV)
u32 WorldCollide(f32 radius, void* fromv, void* tov, f32* result,
                 s32 flags, s32 mode) {
    u8 _padTop[16];
    u8* wb = col_pos;

    f32* from = (f32*)fromv;
    f32* to = (f32*)tov;
    s32 i = 0;
    f32 originX;
    f32 oz;
    f32 dx;
    f32 dz;
    f32 slope;
    f32 t;
    f32 clipT;
    s32 gx;
    s32 gz;
    WObj* obj;
    u32 oflags;
    u8 _pad[28];
    f32 vecBuf[3];
    f32 mtxBuf[16];
    WorldCollisionResult* wcEnd;

    copyVec(colStartV, from);
    copyVec(colEndV, to);
    wcEnd = (WorldCollisionResult*)((s32)wb);
    subVec(colDirV, to, from);
    col_seg_len = NormalVector(colDirV);

    if (from[0] <= to[0]) {
        startx = from[0];
        startz = from[2];
        endx = to[0];
        endz = to[2];
    } else {
        endx = from[0];
        endz = from[2];
        startx = to[0];
        startz = to[2];
    }
    if (from[1] < to[1]) {
        col_bottom_y = from[1] - radius;
        col_top_y = to[1] + radius;
    } else {
        col_bottom_y = to[1] - radius;
        col_top_y = from[1] + radius;
    }

    dx = endx - startx;
    dz = endz - startz;
    originX = dx ? dz / dx : 0.0f;
    slope = originX;
    startx -= radius;
    endx += radius;
    if (dz >= 0.0f) {
        startz -= radius;
        endz += radius;
    } else {
        startz += radius;
        endz -= radius;
    }

    worldminx = gWorldInfo.originX;
    worldminz = gWorldInfo.originZ;
    if (endx < (originX = worldminx)) {
        i = 1;
    }
    if (startx < originX) {
        if (0.0f != dx) {
            clipT = (originX - startx) / dx;
            t = clipT < 0.0 ? -clipT : clipT;
            startz += dz * t;
        }
        startx = originX;
    }
    if (endz < (oz = worldminz)) {
        if (0.0f == dz) {
            i = 1;
        } else {
            clipT = (worldminz - endz) / dz;
            if (clipT < 0.0) {
                clipT = -clipT;
            }
            endx -= dx * clipT;
            endz = 0.01 + worldminz;
        }
    }
    if (startz < oz) {
        if (0.0f != dz) {
            t = (oz - startz) / dz;
            if (t < 0.0) {
                t = -t;
            }
            startx += dx * t;
        }
        startz = oz;
    }

    gWorldInfo.stamp = gWorldInfo.stamp + 1;
    if (gWorldInfo.stamp > 0xFF) {
        gWorldInfo.stamp = 1;
    }
    col_stamp = (char)gWorldInfo.stamp;
    col_obj = 0;
    col_dist = 1e21f;
    ((WorldCollisionResult*)(s32)wb)->objAlt = 0;
    ((WorldCollisionResult*)(s32)wb)->bestAlt = 1e21f;

    if (i == 0) {
        gx = (s32)(gWorldInfo.invCell * (startx - originX));
        gz = (s32)(gWorldInfo.invCell * (startz - oz));
        gx = gx < 0 ? 0 :
             (gx > gWorldInfo.gridW - 1 ? gWorldInfo.gridW - 1 : gx);
        gz = gz < 0 ? 0 :
             (gz > gWorldInfo.gridD - 1 ? gWorldInfo.gridD - 1 : gz);
        do {
            WorldGridCol* col = &gWorldInfo.cols[gz];
            if (gx >= col->min && gx <= col->max) {
                u32 word = gWorldInfo.cells[col->base + (gx - col->min)];
                s32 off = word & 0x3FFFFF;
                s32 cnt = word >> 22;
                for (i = 0; i < cnt; i++) {
                    s16* entry = (s16*)(gWorldInfo.lists + off); /* object, triangle count, triangles */
                    s16 tcount = entry[1];
                    if (tcount != 0) {
                        s32 grp;
                        obj = (WObj*)(gWorldInfo.objs + entry[0] * 0x3C);
                        grp = (s8)obj->group;
                        if (obj->parent != 0) {
                            grp |= (s8)obj->parent->group;
                        }
                        if ((obj->flags & flags) != 0 && (grp & mode) == 0 &&
                            obj->triBase >= 0) {
                            WorldObjCollide(radius, obj, tcount,
                                            (s16*)(entry + 2), 0);
                        }
                        if ((col_flags & 0x20) != 0 &&
                            0.0 == col_dist) {
                            break;
                        }
                        off = ((tcount - 1) << 1) + off;
                        off += 6;
                    }
                }
            }
            if ((col_flags & 0x20) != 0 && 0.0 == col_dist) {
                break;
            }
        } while (NextGrid(&gx, &gz, dx, dz, slope, radius) != 0);
    }

    if ((col_flags & 0x20) == 0 || 0.0 != col_dist) {
        WorldDynCollide(flags, mode, startx, endx, startz,
                        endz, dx, dz, slope, radius);
    }

    if (result != 0 && col_obj != 0) {
        obj = col_obj;
        if ((obj->flags & 0x1000000) != 0 && (col_flags & 6) != 0) {
            GetWorldMat(obj->mat, mtxBuf, 0);
        }
        if ((col_flags & 4) != 0) {
            obj = col_obj;
            oflags = obj->flags;
            if ((oflags & 0x1000000) != 0) {
                WorldVector(&col_tri->nx, vecBuf, mtxBuf);
                CreateMat3Norm(col_tri->scale, result, vecBuf);
                NormalVector(result);
                NormalVector(result + 8);
            } else if ((oflags & 0x1000) != 0) {
                if ((oflags & 1) == 0) {
                    WorldVector(&col_tri->nx, vecBuf, obj->mat);
                    CreateMat3Norm(col_tri->scale, result, vecBuf);
                    NormalVector(result);
                    NormalVector(result + 8);
                } else {
                    CreateMat3Norm(col_tri->scale, result,
                                   &col_tri->nx);
                }
            } else {
                CreateMat3Norm(col_tri->scale, result,
                               &col_tri->nx);
            }
        }
        if ((col_flags & 2) != 0) {
            oflags = col_obj->flags;
            if ((oflags & 0x1000000) != 0) {
                MulVec4Mat4(((WorldCollisionResult*)(s32)wb)->hitPt, result + 12, mtxBuf);
            } else if ((oflags & 0x1000) != 0) {
                if ((oflags & 1) == 0) {
                    MulVec4Mat4(((WorldCollisionResult*)(s32)wb)->hitPt, result + 12,
                                col_obj->mat);
                } else {
                    result[12] = ((WorldCollisionResult*)(s32)wb)->hitPt[0] + col_obj->mat[12];
                    result[13] = ((WorldCollisionResult*)(s32)wb)->hitPt[1] + col_obj->mat[13];
                    result[14] = ((WorldCollisionResult*)(s32)wb)->hitPt[2] + col_obj->mat[14];
                    result[15] = 1.0f;
                }
            } else {
                result[12] = ((WorldCollisionResult*)(s32)wb)->hitPt[0];
                result[13] = ((WorldCollisionResult*)(s32)wb)->hitPt[1];
                result[14] = wcEnd->hitPt[2];
                result[15] = 1.0f;
            }
        }
        ((FloorCollisionResult*)result)->obj = (struct worldobj*)col_obj;
        ((FloorCollisionResult*)result)->hitScore = col_dist;
    }
    return (u32)col_obj;
}

#undef colDirV
#undef colEndV
#undef colStartV

s32 ExitCollisionEarly(void) {
    s32 ret = 0;
    if ((col_flags & 0x20) && (0.0 == col_dist)) {
        ret = 1;
    }
    return ret;
}

static inline s32 GridRow(f32 v) {
    return (s32)(gWorldInfo.invCell * (v - worldminz));
}

s32 NextGrid(s32* colp, s32* rowp, f32 a, f32 b, f32 c, f32 d) {
    s32 col = *colp;
    s32 row = *rowp;
    s32 up;
    f32 s;
    f32 y;
    f32 t;
    f32 v;
    s32 newRow;

    if (a == 0.0) {
        if (b >= 0.0) {
            s = d;
            up = 1;
            row++;
        } else {
            s = -d;
            up = 0;
            row--;
        }
        y = (col + 1) * gWorldInfo.cellW + worldminx;
        t = b;
    } else {
        if (c >= 0.0) {
            s = d;
            up = 1;
            row++;
        } else {
            s = -d;
            up = 0;
            row--;
        }
        y = (col + 1) * gWorldInfo.cellW + worldminx;
        t = c * (y - startx);
    }
    if (row >= 0 && row < gWorldInfo.gridD) {
        v = 2.0f * s + (startz + t);
        if (up) {
            if (v > endz) {
                v = endz;
            }
            if (row <= GridRow(v)) {
                *rowp = row;
                return 1;
            }
        } else {
            if (v < endz) {
                v = endz;
            }
            if (row >= GridRow(v)) {
                *rowp = row;
                return 1;
            }
        }
    }
    if (y > endx) {
        return 0;
    }
    if (col + 1 >= gWorldInfo.gridW) {
        return 0;
    }
    if (a == 0.0 || y - startx < 2.0f * d) {
        v = startz;
    } else {
        y += gWorldInfo.cellW;
        v = y - (startx + 2.0f * d);
        if (v > 0.0) {
            v = v * c + startz;
        } else {
            v = startz;
        }
    }
    if ((up && v > endz) || (!up && v < endz)) {
        v = endz;
    }
    v = gWorldInfo.invCell * (v - worldminz);
    newRow = v;
    if ((s32)v >= gWorldInfo.gridD || newRow < 0) {
        return 0;
    }
    *colp = col + 1;
    *rowp = newRow;
    if (col + 1 < 0 || newRow < 0) {
        FatalError("GRID ERROR", 0x800000);
    }
    return 1;
}

void WorldObjCollide(f32 radius, WObj* obj, s32 count, s16* indices, f32* mtx) {
    f32 start[3];
    f32 v[3];
    f32 buf[16];
    WorldTri* ent;
    WorldCollisionResult* cam = WCHAN;
    f32* p;
    f32 dx, dy, dz;
    f32 r;
    f32 dot;
    f32 hi;
    f32 lo;
    f32 res;
    f32* best;
    f32* m;
    u32 flags;

    flags = obj->flags;
    if (flags & 0x1000000) {
        if (mtx == NULL) {
            GetWorldMat(obj->mat, buf, 0);
            mtx = buf;
        }
        p = mtx + 12;
    } else if (flags & 0x1000) {
        p = obj->mat + 12;
    } else {
        p = obj->pos;
    }
    v[0] = p[0] - (start[0] = cam->startV[0]);
    v[1] = p[1] - (start[1] = cam->startV[1]);
    v[2] = p[2] - (start[2] = cam->startV[2]);
    r = obj->radius + radius;
    dot = v[0] * (dx = cam->dirV[0]) + v[1] * (dy = cam->dirV[1]) + v[2] * (dz = cam->dirV[2]);
    if (dot > r + col_seg_len || dot < -r) {
        return;
    }
    v[0] = dx * dot + start[0];
    v[1] = dy * dot + start[1];
    v[2] = dz * dot + start[2];
    v[0] = p[0] - v[0];
    v[1] = p[1] - v[1];
    v[2] = p[2] - v[2];
    if (!(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < r * r)) {
        return;
    }
    flags = obj->flags;
    if (flags & 0x1000000) {
        MulBodyVecMat4(cam->startV, col_start_local, mtx);
        MulBodyVecMat4(cam->endV, col_end_local, mtx);
        hi = mtx[5] * (col_bottom_y - mtx[13]);
        lo = mtx[5] * (col_top_y - mtx[13]);
    } else if (flags & 0x1000) {
        m = obj->mat;
        if (!(flags & 1)) {
            MulBodyVecMat4(cam->startV, col_start_local, m);
            MulBodyVecMat4(cam->endV, col_end_local, m);
            hi = m[5] * (col_bottom_y - m[13]);
            lo = m[5] * (col_top_y - m[13]);
        } else {
            col_start_local[0] = start[0] - m[12];
            col_start_local[1] = start[1] - m[13];
            col_start_local[2] = start[2] - m[14];
            col_end_local[0] = cam->endV[0] - m[12];
            col_end_local[1] = cam->endV[1] - m[13];
            col_end_local[2] = cam->endV[2] - m[14];
            hi = col_bottom_y - m[13];
            lo = col_top_y - m[13];
        }
    } else {
        col_start_local[0] = start[0];
        col_start_local[1] = start[1];
        col_start_local[2] = start[2];
        col_end_local[0] = cam->endV[0];
        col_end_local[1] = cam->endV[1];
        col_end_local[2] = cam->endV[2];
        hi = col_bottom_y;
        lo = col_top_y;
    }
    res = CTriListCollide(radius, obj->triBase, count, &ent, indices, v, 64.0 * hi, 64.0 * lo,
                          obj->flags & 0x40);
    if (res >= 0.0) {
        if (obj->flags & 0x200) {
            if (res < *(best = &cam->bestAlt)) {
                cam->objAlt = obj;
                *best = res;
                cam->hitAlt[0] = v[0];
                cam->hitAlt[1] = v[1];
                cam->hitAlt[2] = v[2];
            }
        } else if (res < col_dist) {
            col_obj = obj;
            col_dist = res;
            col_tri = ent;
            col_tri_idx = ent - gWorldInfo.tris;
            cam->hitPt[0] = v[0];
            cam->hitPt[1] = v[1];
            cam->hitPt[2] = v[2];
        }
    }
}

f32 CTriListCollide(f32 radius, s32 base, s32 count, WorldTri** outTri,
                    s16* indices, f32* outPos, s32 layerLo, s32 layerHi,
                    s32 noFilter) {
    WorldCollisionResult* cam = WCHAN;
    s32 i;
    WorldTri* ent;
    s32 idx;
    f32 d;
    f32 dist;
    f32 dot;
    f32 dx, dy, dz;
    f32 best;
    f32 result;
    f32 pos[9];

    result = -1.0f;
    best = 1e21f;
    for (i = 0; i < count; i++) {
        if (indices != NULL) {
            idx = base + indices[i];
        } else {
            idx = base + i;
        }
        if (col_stamp == gWorldInfo.marks[idx]) {
            continue;
        }
        gWorldInfo.marks[idx] = col_stamp;
        ent = &gWorldInfo.tris[idx];
        if (noFilter == 0) {
            if (ent->ny < col_min_ny || ent->ny > col_max_ny) {
                continue;
            }
            if (ent->layerHi < layerLo || ent->layerLo > layerHi) {
                continue;
            }
        }
        if (col_flags & 0x20) {
            d = TriLineCol(ent, pos) ? 0.0 : -1.0;
        } else {
            d = BTriLineCol(radius, ent, pos);
        }
        if (!(d >= 0.0)) {
            continue;
        }
        if (col_flags & 0x20) {
            result = d;
            if (outTri != NULL) {
                *outTri = ent;
            }
            if (outPos != NULL) {
                outPos[0] = pos[0];
                outPos[1] = pos[1];
                outPos[2] = pos[2];
            }
            break;
        }
        if (col_flags & 0x10) {
            if (0.0 == d) {
                dx = pos[0] - col_start_local[0];
                dy = pos[1] - col_start_local[1];
                dz = pos[2] - col_start_local[2];
                dist = dx * dx + dy * dy + dz * dz;
            } else {
                dist = 10000.0 * d;
            }
        } else {
            dx = pos[0] - col_start_local[0];
            dy = pos[1] - col_start_local[1];
            dz = pos[2] - col_start_local[2];
            dist = dx * dx + dy * dy + dz * dz;
        }
        dot = cam->dirV[0] * ent->nx + cam->dirV[1] * ent->ny + cam->dirV[2] * ent->nz;
        if (dot < 0.0f) {
            dot = -dot;
        }
        if (dot < 0.25) {
            dist *= 0.95;
        }
        if (dist < best) {
            best = dist;
            result = dist;
            if (outTri != NULL) {
                *outTri = ent;
            }
            if (outPos != NULL) {
                outPos[0] = pos[0];
                outPos[1] = pos[1];
                outPos[2] = pos[2];
            }
        }
    }
    return result;
}

void CreateMat3Norm(f32 s, f32* m, f32* v) {
    f32 y = v[1];
    f32 x;
    f32 xs;
    f32 z;
    f32 zs;

    if (y > 0.999) {
        CopyMat3(gIdentityMatrix, m);
        return;
    }
    if (y < -0.999) {
        CopyMat3(gFlipYZMatrix, m);
        return;
    }
    z = v[2];
    x = v[0];
    zs = z * s;
    xs = x * s;
    m[0] = -zs;
    m[1] = 0.0f;
    m[2] = xs;
    m[3] = 0.0f;
    m[4] = x;
    m[5] = y;
    m[6] = z;
    m[7] = 0.0f;
    m[8] = -xs * y;
    m[9] = s * (1.0f - y * y);
    m[10] = -y * zs;
    m[11] = 0.0f;
}

f32 PointLineColl(f32 *pos, f32 *a, f32 *b, f32 *out) {
    f32 dir[3];
    f32 d[3];
    f32 tmp[3];
    f32 len;
    f32 t;
    f32 dx;
    f32 dy;
    f32 dz;

    dir[0] = b[0] - a[0];
    dir[1] = b[1] - a[1];
    dir[2] = b[2] - a[2];
    len = NormalVector(dir);
    d[0] = pos[0] - a[0];
    d[1] = pos[1] - a[1];
    d[2] = pos[2] - a[2];
    t = d[0] * dir[0] + d[1] * dir[1] + d[2] * dir[2];
    if (t <= 0.0f) {
        len = fqdist(fqdist(d[0], d[2]), d[1]);
        if (out != NULL) {
            out[0] = a[0];
            out[1] = a[1];
            out[2] = a[2];
        }
    } else if (t >= len) {
        dx = pos[0] - b[0];
        dy = pos[1] - b[1];
        dz = pos[2] - b[2];
        len = fqdist(fqdist(dx, dz), dy);
        if (out != NULL) {
            out[0] = b[0];
            out[1] = b[1];
            out[2] = b[2];
        }
    } else {
        if (out == NULL) {
            out = tmp;
        }
        out[0] = dir[0] * t + a[0];
        out[1] = dir[1] * t + a[1];
        out[2] = dir[2] * t + a[2];
        dx = pos[0] - out[0];
        dy = pos[1] - out[1];
        dz = pos[2] - out[2];
        len = fqdist(fqdist(dx, dz), dy);
    }
    return len;
}

/* This file's .bss (0x8023CA40..0x8023CBA0), in reverse address order (MWCC
 * allocates .bss in reverse order of definition). Defined after the code:
 * defining them before it changes main.dol. */
u8 gFloorCollisionInfo[0x78];
FloorCollisionResult gFloorCollisionResult;
FloorCollisionResult gWallCollisionResult;
f32 gCameraCollisionResult[18];
u8 col_pos[0x10];
