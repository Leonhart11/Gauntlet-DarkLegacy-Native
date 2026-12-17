/*
 * game/world/worldcol.c (Xbox WORLDCOL.OBJ), .text 0x8000CF40-0x8000E8E8.
 * World collision probes: WorldCollide sweeps a sphere/line through the static
 * world grid and the dynamic objects; the small wrappers set CheckFlags and the
 * ColMinNormY/ColMaxNormY normal-y range, then call it.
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

/* View of this file's whole .bss from col_pos (0x8023CA40), in symbols.txt
 * order: hitPt is col_pos, camcol cam_col, hit wall_col, floor floor_col, and
 * mtxAlt..startV are water_col +0x00..+0x74 (hitAlt/bestAlt/objAlt sit where
 * a worldcol has mtx[3], hitScore and obj). */
typedef struct WorldCollisionResult {
    f32 hitPt[4];      /* 0x000 col_pos: closest hit point; [3] not accessed */
    worldcol camcol;   /* 0x010 cam_col */
    worldcol hit;      /* 0x058 wall_col: result record (0x8023CA98) */
    worldcol floor;    /* 0x0A0 floor_col */
    f32 mtxAlt[3][4];  /* 0x0E8 water_col: mtx rows 0-2, not accessed here */
    f32 hitAlt[4];     /* 0x118 secondary-channel hit point (mtx[3]); [3] not accessed */
    f32 bestAlt;       /* 0x128 secondary-channel best score */
    void* objAlt;      /* 0x12C secondary-channel object (flag 0x200 objects) */
    f32 dirV[4];       /* 0x130 query direction (normalised); PS2 ColDirVec */
    f32 endV[4];       /* 0x140 query end point; PS2 ColLastP */
    f32 startV[3];     /* 0x150 query start point; PS2 ColFirstP */
} WorldCollisionResult;

/* Local copy of struct worldobj (game/worldobj.h, Xbox worldobj), field names
 * as there; flags, nodeptr and nocol are typed as this file uses them. */
typedef struct worldobj {
    char desc[16];    /* 0x00 */
    u32 flags;        /* 0x10 */
    s16 triggertype;  /* 0x14 */
    s8 triggerstate;  /* 0x16 */
    s8 ptriggerstate; /* 0x17 */
    struct worldobj* parent; /* 0x18 */
    f32 pos[3];       /* 0x1C */
    f32* nodeptr;     /* 0x28 read as the node's matrix (mbnode.mat at +0) */
    s16 nextidx;      /* 0x2C */
    s16 childidx;     /* 0x2E */
    f32 rad;          /* 0x30 */
    s8 checked;       /* 0x34 */
    u8 nocol;         /* 0x35 probe modes (WorldCollide's mode) that skip this object */
    s16 nctris;       /* 0x36 */
    s32 ctriidx;      /* 0x38 */
} WObj;

typedef struct CollisionPoint {
    f32 x;
    f32 y;
    f32 z;
    f32 w;  /* PS2 qword vector; not accessed */
} CollisionPoint;

/* Local copy of coltri (game/worldinfo.h; stride 0x28) */
typedef struct coltri {
    s16 miny;     /* 0x00 */
    s16 maxy;     /* 0x02 */
    f32 scale;    /* 0x04 basis scale (inverse XZ length) */
    f32 nx;       /* 0x08 plane normal (Xbox norm[3]) */
    f32 ny;       /* 0x0C */
    f32 nz;       /* 0x10 */
    f32 V1[3];    /* 0x14 not accessed here (btricol.c) */
    s16 v2x;      /* 0x20 */
    s16 v2z;      /* 0x22 */
    s16 v3x;      /* 0x24 */
    s16 v3z;      /* 0x26 */
} WorldTri;

/* Local view of GRIDROW (game/worldinfo.h): per-row column record of the static grid */
typedef struct WorldGridCol {
    u16 first;  /* 0x00 first occupied X cell   */
    u16 last;   /* 0x02 last occupied X cell    */
    u32 offset; /* 0x04 index into cell words   */
} WorldGridCol;

/* Local copy of WORLDINFO (game/worldinfo.h; WorldInfo, world.c 0x8028CA8C),
 * field names as there; the pointers are typed as this file uses them. */
typedef struct WorldGridInfo {
    s32 inited;      /* 0x00 */
    u8* wobjs;       /* 0x04 world object array, stride 0x3C */
    WorldTri* ctris; /* 0x08 triangle records          */
    WorldGridCol* gridrow; /* 0x0C per-Z-row column records */
    u32* grid;       /* 0x10 packed cell words (off|cnt<<22) */
    u8* gridobjlist; /* 0x14 per-cell object/tri lists */
    f32 worldmin[3]; /* 0x18 grid origin: [0] X, [2] Z */
    f32 worldmax[3]; /* 0x24 */
    f32 worldsize[3]; /* 0x30 */
    f32 worldcenter[3]; /* 0x3C */
    f32 gridsize;    /* 0x48 world units per grid cell */
    f32 invgridsize; /* 0x4C 1 / gridsize                 */
    s32 gridnumx;    /* 0x50 cells across (X)          */
    s32 gridnumz;    /* 0x54 cells deep (Z)            */
    s32 checknum;    /* 0x58 rolling visited stamp     */
    char* coltrichecked; /* 0x5C per-tri visited stamps    */
    s32 nwobjs;      /* 0x60 */
    s32 nctris;      /* 0x64 */
    void* iteminfo;  /* 0x68 */
    void* iteminst;  /* 0x6C */
    void* locators;  /* 0x70 */
    s32 niteminfos;  /* 0x74 */
    s32 niteminsts;  /* 0x78 */
    s32 nlocators;   /* 0x7C */
    void* atreelist; /* 0x80 */
    s32 model;       /* 0x84 */
    s32 whitetex;    /* 0x88 */
    void* worldanims; /* 0x8C */
    s32 nworldanims; /* 0x90 */
    void* animheader; /* 0x94 */
    void* animdata;  /* 0x98 */
    void* worldpsys; /* 0x9C */
    s32 nworldpsys;  /* 0xA0 */
} WorldGridInfo;

/* Defined at the end of the file: defining them here changes main.dol. */
extern u8 col_pos[0x10];
extern f32 cam_col[18];
/* Typed view of the .bss block. WorldCollide keeps `u8* wb = col_pos`:
 * initialising wb from WCHAN, typed or cast back to u8*, changes main.dol. */
#define WCHAN ((WorldCollisionResult*)col_pos)
extern WorldGridInfo WorldInfo; /* world/world.c WORLDINFO, through this file's grid view */
/* world/btricol.c. Not via game/world/btricol.h: it includes game/worldinfo.h,
 * whose coltri conflicts with the view above, and declares BTriLineCol with a
 * different parameter order. */
extern f32 TColLastP[4];   /* query end, in the object's space */
extern f32 TColFirstP[4];   /* query origin, in the object's space */
extern f32 unitmat[16];
extern f32 downmat[16];

#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
void GetWorldMat(void* node, f32* mtx, s32 mode);
s32 TriLineCol(WorldTri* tri, f32 *col);
f32 BTriLineCol(f32 radius, WorldTri* tri, f32* hit);
void WorldDynCollide(s32 flags, s32 mode, f32 dstartx, f32 dendx, f32 dstartz, f32 dendz, f32 dx, f32 dz, f32 slope, f32 rad);

u32 WorldCollide(f32 rad, void* pstartp, void* pendp, f32* col, s32 mask, s32 nocol);
void CreateMat3Norm(f32 s, f32* m, f32* n);
s32 NextGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad);
void WorldObjCollide(f32 rad, WObj* wobj, s32 ntris, s16* trilist, f32* tmat);
f32 CTriListCollide(f32 rad, s32 ctriidx, s32 ntris, WorldTri** coltri, s16* trilist, f32* colpos, s32 tcolminy, s32 tcolmaxy, s32 ignorenorm);

/* This file's .sbss: MWCC allocates it in reverse order of definition, so these
 * are listed from the highest address (0x803441A0) down to 0x80344160. */
f32 ColVecLen;
f32 ColMinY;
f32 ColMaxY;
f32 ColMinNormY;       /* lower y limit for triangle normals */
f32 ColMaxNormY;       /* upper y limit for triangle normals */
char CheckNum;      /* current visited stamp */
s32 CheckFlags;       /* probe flags */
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

BOOL CameraCollide(void* startp, void* endp) {
    CheckFlags = 3;
    ColMinNormY = -2.0f;
    ColMaxNormY = 2.0f;
    if (WorldCollide(0.1f, startp, endp, cam_col, 0x3E, 0) != 0) {
        return TRUE;
    }
    return FALSE;
}

struct worldobj* WeaponWallCollide(f32 rad, f32* startp, f32* endp, f32* collp) {
    u32 res;
    CheckFlags = 7;
    ColMinNormY = -2.0f;
    ColMaxNormY = 2.0f;
    res = WorldCollide(rad, startp, endp, (f32*)&WCHAN->hit, 0x23E, 4);
    if (collp != NULL) {
        if (res != 0) {
            collp[0] = WCHAN->hit.mtx[3][0];
            collp[1] = WCHAN->hit.mtx[3][1];
            collp[2] = WCHAN->hit.mtx[3][2];
        } else {
            collp[0] = 0.0f;
            collp[1] = 0.0f;
            collp[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

/* If ppos + dpos ends closer than `rad` to the wall plane (through `colp`,
 * unit `wallnorm`; XZ only), push dpos's X and Z back out along the normal.
 * The minor axis is pushed only when dpos moves the same way as the push. An
 * axis whose push is not smaller than 0.5 * rad + |dpos| is zeroed instead.
 * Returns 0 for no contact, 1 when slid, -1 when an axis was zeroed. */
s32 SlideAlongWall(f32 *ppos, f32 *dpos, f32 *colp, f32 *wallnorm, f32 rad) {
    s32 ret;
    s32 zMajor;
    f32 push;
    f32 vx;
    f32 vz;
    f32 d;
    f32 dx;
    f32 dz;

    dx = ppos[0] + dpos[0] - colp[0];
    dz = ppos[2] + dpos[2] - colp[2];
    d = dx * wallnorm[0] + dz * wallnorm[2] - rad;
    vz = dpos[2] < 0.0 ? -dpos[2] : dpos[2];
    vx = dpos[0];
    if ((vx < 0.0 ? -vx : vx) < vz) {
        zMajor = 1;
    } else {
        zMajor = 0;
    }
    if (d < 0.0f) {
        push = wallnorm[0] * d;
        ret = 1;
        if (zMajor || (vx > 0.0f && push > 0.0f) || (vx < 0.0f && push < 0.0f)) {
            if ((push < 0.0 ? -push : push) < 0.5 * rad + (vx < 0.0 ? -vx : vx)) {
                dpos[0] -= push;
            } else {
                ret = -1;
                dpos[0] = 0.0f;
            }
        }
        push = wallnorm[2] * d;
        if (!zMajor || (dpos[2] > 0.0f && push > 0.0f) || (dpos[2] < 0.0f && push < 0.0f)) {
            if ((push < 0.0 ? -push : push) < 0.5 * rad + (dpos[2] < 0.0 ? -dpos[2] : dpos[2])) {
                dpos[2] -= push;
            } else {
                ret = -1;
                dpos[2] = 0.0f;
            }
        }
        return ret;
    }
    return 0;
}

struct worldobj* EnemyWallCollide(f32 rad, f32* startp, f32* endp, f32* collp) {
    u32 res;
    CheckFlags = 7;
    ColMinNormY = -0.866f;
    ColMaxNormY = 0.866f;
    res = WorldCollide(rad, startp, endp, (f32*)&WCHAN->hit, 0x13A, 2);
    if (collp != NULL) {
        if (res != 0) {
            collp[0] = WCHAN->hit.mtx[3][0];
            collp[1] = WCHAN->hit.mtx[3][1];
            collp[2] = WCHAN->hit.mtx[3][2];
        } else {
            collp[0] = 0.0f;
            collp[1] = 0.0f;
            collp[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

struct worldobj* PlayerWallCollide(f32* startp, f32* endp, f32* collp, f32 rad) {
    u32 res;
    CheckFlags = 7;
    ColMinNormY = -0.866f;
    ColMaxNormY = 0.866f;
    res = WorldCollide(rad, startp, endp, (f32*)&WCHAN->hit, 0x13A, 1);
    if (collp != NULL) {
        if (res != 0) {
            collp[0] = WCHAN->hit.mtx[3][0];
            collp[1] = WCHAN->hit.mtx[3][1];
            collp[2] = WCHAN->hit.mtx[3][2];
        } else {
            collp[0] = 0.0f;
            collp[1] = 0.0f;
            collp[2] = 0.0f;
        }
    }
    return (struct worldobj*)res;
}

static inline void* WallProbe(f32* a, f32* b, f32* out, s32 flags, s32 mode, f32 r) {
    WorldCollisionResult* base = WCHAN;
    u32 res;
    CheckFlags = flags;
    if (out != NULL) {
        CheckFlags |= 2;
    }
    ColMinNormY = -0.866f;
    ColMaxNormY = 0.866f;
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

s32 FastWallCollide(f32* startp, f32* endp, f32* collp, s32 nocol) {
    s32 flags = 0x20;
    void* res;
    s32 hit;

    res = WallProbe(startp, endp, collp, flags, nocol, 0.1f);
    hit = res != NULL ? 1 : 0;
    return hit;
}

static inline s32 FloorProbe(f32* pos, s32 mode, f32 radius) {
    CollisionPoint from;
    CollisionPoint to;
    s32 hit = 0;
    floor_col.obj = (struct worldobj*)hit;
    from.x = pos[0];
    from.y = pos[1];
    from.z = pos[2];
    to.x = pos[0];
    to.y = pos[1];
    to.z = pos[2];
    from.y += 4.0f;
    to.y += -10.0f;
    CheckFlags = 7;
    ColMinNormY = 0.5f;
    CheckFlags |= 0x10;
    ColMaxNormY = 2.0f;
    if (WorldCollide(radius, &from, &to, (f32*)&floor_col, 0x23C, mode) != 0) {
        hit = 1;
    }
    return hit;
}

f32 FloorPos(f32* pos, s32 nocol, f32 defy, f32 rad) {
    if (FloorProbe(pos, nocol, rad) != 0) {
        return floor_col.mtx[3][1];
    }
    return defy;
}

struct worldobj* FloorCollide(f32* pos, worldcol* floorcol, s32 line, s32 nocol, f32 rad, f32 topdy, f32 botdy) {
    CollisionPoint* cpos = (CollisionPoint*)pos;
    CollisionPoint ltop;
    CollisionPoint lbot;

    if (floorcol == NULL) {
        floorcol = &floor_col;
    }
    floorcol->obj = NULL;
    ltop.x = cpos->x;
    ltop.y = cpos->y;
    ltop.z = cpos->z;
    lbot.x = cpos->x;
    lbot.y = cpos->y;
    lbot.z = cpos->z;
    ltop.y += topdy;
    lbot.y += botdy;
    CheckFlags = 7;
    if (line != 0) {
        CheckFlags |= 0x10;
    }
    ColMinNormY = 0.5f;
    ColMaxNormY = 2.0f;
    return (struct worldobj*)WorldCollide(rad, &ltop, &lbot, (f32*)floorcol, 0x23C, nocol);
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
 * On a hit with `col` given: CheckFlags 4 writes the hit basis and 2 the
 * hit point into it, then obj and hitScore. Returns the hit object (0 for none). */
#define colDirV (((WorldCollisionResult*)(s32)wb)->dirV)
#define colEndV (((WorldCollisionResult*)(s32)wb)->endV)
#define colStartV (((WorldCollisionResult*)(s32)wb)->startV)
u32 WorldCollide(f32 rad, void* pstartp, void* pendp, f32* col,
                 s32 mask, s32 nocol) {
    u8 _padTop[16];
    u8* wb = col_pos;

    f32* from = (f32*)pstartp;
    f32* to = (f32*)pendp;
    s32 i = 0;
    f32 originX;
    f32 oz;
    f32 dx;
    f32 dz;
    f32 slope;
    f32 t;
    f32 clipT;
    s32 x;
    s32 z;
    WObj* obj;
    u32 oflags;
    u8 _pad[24];
    f32 tdir[4];
    f32 tmat[16];
    WorldCollisionResult* wcEnd;

    copyVec(colStartV, from);
    copyVec(colEndV, to);
    wcEnd = (WorldCollisionResult*)((s32)wb);
    subVec(colDirV, to, from);
    ColVecLen = NormalVector(colDirV);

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
        ColMinY = from[1] - rad;
        ColMaxY = to[1] + rad;
    } else {
        ColMinY = to[1] - rad;
        ColMaxY = from[1] + rad;
    }

    dx = endx - startx;
    dz = endz - startz;
    originX = dx ? dz / dx : 0.0f;
    slope = originX;
    startx -= rad;
    endx += rad;
    if (dz >= 0.0f) {
        startz -= rad;
        endz += rad;
    } else {
        startz += rad;
        endz -= rad;
    }

    worldminx = WorldInfo.worldmin[0];
    worldminz = WorldInfo.worldmin[2];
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

    WorldInfo.checknum = WorldInfo.checknum + 1;
    if (WorldInfo.checknum > 0xFF) {
        WorldInfo.checknum = 1;
    }
    CheckNum = (char)WorldInfo.checknum;
    col_obj = 0;
    col_dist = 1e21f;
    ((WorldCollisionResult*)(s32)wb)->objAlt = 0;
    ((WorldCollisionResult*)(s32)wb)->bestAlt = 1e21f;

    if (i == 0) {
        x = (s32)(WorldInfo.invgridsize * (startx - originX));
        z = (s32)(WorldInfo.invgridsize * (startz - oz));
        x = x < 0 ? 0 :
             (x > WorldInfo.gridnumx - 1 ? WorldInfo.gridnumx - 1 : x);
        z = z < 0 ? 0 :
             (z > WorldInfo.gridnumz - 1 ? WorldInfo.gridnumz - 1 : z);
        do {
            WorldGridCol* gcol = &WorldInfo.gridrow[z];
            if (x >= gcol->first && x <= gcol->last) {
                u32 word = WorldInfo.grid[gcol->offset + (x - gcol->first)];
                s32 off = word & 0x3FFFFF;
                s32 cnt = word >> 22;
                for (i = 0; i < cnt; i++) {
                    s16* entry = (s16*)(WorldInfo.gridobjlist + off); /* object, triangle count, triangles */
                    s16 tcount = entry[1];
                    if (tcount != 0) {
                        s32 grp;
                        obj = (WObj*)(WorldInfo.wobjs + entry[0] * 0x3C);
                        grp = (s8)obj->nocol;
                        if (obj->parent != 0) {
                            grp |= (s8)obj->parent->nocol;
                        }
                        if ((obj->flags & mask) != 0 && (grp & nocol) == 0 &&
                            obj->ctriidx >= 0) {
                            WorldObjCollide(rad, obj, tcount,
                                            (s16*)(entry + 2), 0);
                        }
                        if ((CheckFlags & 0x20) != 0 &&
                            0.0 == col_dist) {
                            break;
                        }
                        off = ((tcount - 1) << 1) + off;
                        off += 6;
                    }
                }
            }
            if ((CheckFlags & 0x20) != 0 && 0.0 == col_dist) {
                break;
            }
        } while (NextGrid(&x, &z, dx, dz, slope, rad) != 0);
    }

    if ((CheckFlags & 0x20) == 0 || 0.0 != col_dist) {
        WorldDynCollide(mask, nocol, startx, endx, startz,
                        endz, dx, dz, slope, rad);
    }

    if (col != 0 && col_obj != 0) {
        obj = col_obj;
        if ((obj->flags & 0x1000000) != 0 && (CheckFlags & 6) != 0) {
            GetWorldMat(obj->nodeptr, tmat, 0);
        }
        if ((CheckFlags & 4) != 0) {
            obj = col_obj;
            oflags = obj->flags;
            if ((oflags & 0x1000000) != 0) {
                WorldVector(&col_tri->nx, tdir, tmat);
                CreateMat3Norm(col_tri->scale, col, tdir);
                NormalVector(col);
                NormalVector(col + 8);
            } else if ((oflags & 0x1000) != 0) {
                if ((oflags & 1) == 0) {
                    WorldVector(&col_tri->nx, tdir, obj->nodeptr);
                    CreateMat3Norm(col_tri->scale, col, tdir);
                    NormalVector(col);
                    NormalVector(col + 8);
                } else {
                    CreateMat3Norm(col_tri->scale, col,
                                   &col_tri->nx);
                }
            } else {
                CreateMat3Norm(col_tri->scale, col,
                               &col_tri->nx);
            }
        }
        if ((CheckFlags & 2) != 0) {
            oflags = col_obj->flags;
            if ((oflags & 0x1000000) != 0) {
                MulVec4Mat4(((WorldCollisionResult*)(s32)wb)->hitPt, col + 12, tmat);
            } else if ((oflags & 0x1000) != 0) {
                if ((oflags & 1) == 0) {
                    MulVec4Mat4(((WorldCollisionResult*)(s32)wb)->hitPt, col + 12,
                                col_obj->nodeptr);
                } else {
                    col[12] = ((WorldCollisionResult*)(s32)wb)->hitPt[0] + col_obj->nodeptr[12];
                    col[13] = ((WorldCollisionResult*)(s32)wb)->hitPt[1] + col_obj->nodeptr[13];
                    col[14] = ((WorldCollisionResult*)(s32)wb)->hitPt[2] + col_obj->nodeptr[14];
                    col[15] = 1.0f;
                }
            } else {
                col[12] = ((WorldCollisionResult*)(s32)wb)->hitPt[0];
                col[13] = ((WorldCollisionResult*)(s32)wb)->hitPt[1];
                col[14] = wcEnd->hitPt[2];
                col[15] = 1.0f;
            }
        }
        ((worldcol*)col)->obj = (struct worldobj*)col_obj;
        ((worldcol*)col)->hitScore = col_dist;
    }
    return (u32)col_obj;
}

#undef colDirV
#undef colEndV
#undef colStartV

s32 ExitCollisionEarly(void) {
    s32 ret = 0;
    if ((CheckFlags & 0x20) && (0.0 == col_dist)) {
        ret = 1;
    }
    return ret;
}

static inline s32 GridRow(f32 v) {
    return (s32)(WorldInfo.invgridsize * (v - worldminz));
}

s32 NextGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad) {
    s32 col = *gridx;
    s32 row = *gridz;
    s32 up;
    f32 s;
    f32 y;
    f32 t;
    f32 v;
    s32 newRow;

    if (dx == 0.0) {
        if (dz >= 0.0) {
            s = rad;
            up = 1;
            row++;
        } else {
            s = -rad;
            up = 0;
            row--;
        }
        y = (col + 1) * WorldInfo.gridsize + worldminx;
        t = dz;
    } else {
        if (slope >= 0.0) {
            s = rad;
            up = 1;
            row++;
        } else {
            s = -rad;
            up = 0;
            row--;
        }
        y = (col + 1) * WorldInfo.gridsize + worldminx;
        t = slope * (y - startx);
    }
    if (row >= 0 && row < WorldInfo.gridnumz) {
        v = 2.0f * s + (startz + t);
        if (up) {
            if (v > endz) {
                v = endz;
            }
            if (row <= GridRow(v)) {
                *gridz = row;
                return 1;
            }
        } else {
            if (v < endz) {
                v = endz;
            }
            if (row >= GridRow(v)) {
                *gridz = row;
                return 1;
            }
        }
    }
    if (y > endx) {
        return 0;
    }
    if (col + 1 >= WorldInfo.gridnumx) {
        return 0;
    }
    if (dx == 0.0 || y - startx < 2.0f * rad) {
        v = startz;
    } else {
        y += WorldInfo.gridsize;
        v = y - (startx + 2.0f * rad);
        if (v > 0.0) {
            v = v * slope + startz;
        } else {
            v = startz;
        }
    }
    if ((up && v > endz) || (!up && v < endz)) {
        v = endz;
    }
    v = WorldInfo.invgridsize * (v - worldminz);
    newRow = v;
    if ((s32)v >= WorldInfo.gridnumz || newRow < 0) {
        return 0;
    }
    *gridx = col + 1;
    *gridz = newRow;
    if (col + 1 < 0 || newRow < 0) {
        FatalErrorC("GRID ERROR", 0x800000);
    }
    return 1;
}

void WorldObjCollide(f32 rad, WObj* wobj, s32 ntris, s16* trilist, f32* tmat) {
    f32 start[3];
    f32 v[3];
    f32 mat[16];
    WorldTri* ent;
    WorldCollisionResult* cam = WCHAN;
    f32* p;
    f32 dx, dy, dz;
    f32 radius;
    f32 dp;
    f32 hi;
    f32 lo;
    f32 res;
    f32* best;
    f32* m;
    u32 flags;

    flags = wobj->flags;
    if (flags & 0x1000000) {
        if (tmat == NULL) {
            GetWorldMat(wobj->nodeptr, mat, 0);
            tmat = mat;
        }
        p = tmat + 12;
    } else if (flags & 0x1000) {
        p = wobj->nodeptr + 12;
    } else {
        p = wobj->pos;
    }
    v[0] = p[0] - (start[0] = cam->startV[0]);
    v[1] = p[1] - (start[1] = cam->startV[1]);
    v[2] = p[2] - (start[2] = cam->startV[2]);
    radius = wobj->rad + rad;
    dp = v[0] * (dx = cam->dirV[0]) + v[1] * (dy = cam->dirV[1]) + v[2] * (dz = cam->dirV[2]);
    if (dp > radius + ColVecLen || dp < -radius) {
        return;
    }
    v[0] = dx * dp + start[0];
    v[1] = dy * dp + start[1];
    v[2] = dz * dp + start[2];
    v[0] = p[0] - v[0];
    v[1] = p[1] - v[1];
    v[2] = p[2] - v[2];
    if (!(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < radius * radius)) {
        return;
    }
    flags = wobj->flags;
    if (flags & 0x1000000) {
        MulBodyVecMat4(cam->startV, TColFirstP, tmat);
        MulBodyVecMat4(cam->endV, TColLastP, tmat);
        hi = tmat[5] * (ColMinY - tmat[13]);
        lo = tmat[5] * (ColMaxY - tmat[13]);
    } else if (flags & 0x1000) {
        m = wobj->nodeptr;
        if (!(flags & 1)) {
            MulBodyVecMat4(cam->startV, TColFirstP, m);
            MulBodyVecMat4(cam->endV, TColLastP, m);
            hi = m[5] * (ColMinY - m[13]);
            lo = m[5] * (ColMaxY - m[13]);
        } else {
            TColFirstP[0] = start[0] - m[12];
            TColFirstP[1] = start[1] - m[13];
            TColFirstP[2] = start[2] - m[14];
            TColLastP[0] = cam->endV[0] - m[12];
            TColLastP[1] = cam->endV[1] - m[13];
            TColLastP[2] = cam->endV[2] - m[14];
            hi = ColMinY - m[13];
            lo = ColMaxY - m[13];
        }
    } else {
        TColFirstP[0] = start[0];
        TColFirstP[1] = start[1];
        TColFirstP[2] = start[2];
        TColLastP[0] = cam->endV[0];
        TColLastP[1] = cam->endV[1];
        TColLastP[2] = cam->endV[2];
        hi = ColMinY;
        lo = ColMaxY;
    }
    res = CTriListCollide(rad, wobj->ctriidx, ntris, &ent, trilist, v, 64.0 * hi, 64.0 * lo,
                          wobj->flags & 0x40);
    if (res >= 0.0) {
        if (wobj->flags & 0x200) {
            if (res < *(best = &cam->bestAlt)) {
                cam->objAlt = wobj;
                *best = res;
                cam->hitAlt[0] = v[0];
                cam->hitAlt[1] = v[1];
                cam->hitAlt[2] = v[2];
            }
        } else if (res < col_dist) {
            col_obj = wobj;
            col_dist = res;
            col_tri = ent;
            col_tri_idx = ent - WorldInfo.ctris;
            cam->hitPt[0] = v[0];
            cam->hitPt[1] = v[1];
            cam->hitPt[2] = v[2];
        }
    }
}

f32 CTriListCollide(f32 rad, s32 ctriidx, s32 ntris, WorldTri** coltri,
                    s16* trilist, f32* colpos, s32 tcolminy, s32 tcolmaxy,
                    s32 ignorenorm) {
    WorldCollisionResult* cam = WCHAN;
    s32 i;
    WorldTri* ent;
    s32 idx;
    f32 d;
    f32 dist;
    f32 dot;
    f32 dx, dy, dz;
    f32 mindist;
    f32 res;
    f32 tpos[9];

    res = -1.0f;
    mindist = 1e21f;
    for (i = 0; i < ntris; i++) {
        if (trilist != NULL) {
            idx = ctriidx + trilist[i];
        } else {
            idx = ctriidx + i;
        }
        if (CheckNum == WorldInfo.coltrichecked[idx]) {
            continue;
        }
        WorldInfo.coltrichecked[idx] = CheckNum;
        ent = &WorldInfo.ctris[idx];
        if (ignorenorm == 0) {
            if (ent->ny < ColMinNormY || ent->ny > ColMaxNormY) {
                continue;
            }
            if (ent->maxy < tcolminy || ent->miny > tcolmaxy) {
                continue;
            }
        }
        if (CheckFlags & 0x20) {
            d = TriLineCol(ent, tpos) ? 0.0 : -1.0;
        } else {
            d = BTriLineCol(rad, ent, tpos);
        }
        if (!(d >= 0.0)) {
            continue;
        }
        if (CheckFlags & 0x20) {
            res = d;
            if (coltri != NULL) {
                *coltri = ent;
            }
            if (colpos != NULL) {
                colpos[0] = tpos[0];
                colpos[1] = tpos[1];
                colpos[2] = tpos[2];
            }
            break;
        }
        if (CheckFlags & 0x10) {
            if (0.0 == d) {
                dx = tpos[0] - TColFirstP[0];
                dy = tpos[1] - TColFirstP[1];
                dz = tpos[2] - TColFirstP[2];
                dist = dx * dx + dy * dy + dz * dz;
            } else {
                dist = 10000.0 * d;
            }
        } else {
            dx = tpos[0] - TColFirstP[0];
            dy = tpos[1] - TColFirstP[1];
            dz = tpos[2] - TColFirstP[2];
            dist = dx * dx + dy * dy + dz * dz;
        }
        dot = cam->dirV[0] * ent->nx + cam->dirV[1] * ent->ny + cam->dirV[2] * ent->nz;
        if (dot < 0.0f) {
            dot = -dot;
        }
        if (dot < 0.25) {
            dist *= 0.95;
        }
        if (dist < mindist) {
            mindist = dist;
            res = dist;
            if (coltri != NULL) {
                *coltri = ent;
            }
            if (colpos != NULL) {
                colpos[0] = tpos[0];
                colpos[1] = tpos[1];
                colpos[2] = tpos[2];
            }
        }
    }
    return res;
}

void CreateMat3Norm(f32 s, f32* m, f32* n) {
    f32 y = n[1];
    f32 x;
    f32 xs;
    f32 z;
    f32 zs;

    if (y > 0.999) {
        CopyMat3(unitmat, m);
        return;
    }
    if (y < -0.999) {
        CopyMat3(downmat, m);
        return;
    }
    z = n[2];
    x = n[0];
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

f32 PointLineColl(f32 *pt, f32 *linea, f32 *lineb, f32 *colpt) {
    f32 linevec[3];
    f32 dvec[3];
    f32 tcolpt[3];
    f32 len;
    f32 t;
    f32 dx;
    f32 dy;
    f32 dz;

    linevec[0] = lineb[0] - linea[0];
    linevec[1] = lineb[1] - linea[1];
    linevec[2] = lineb[2] - linea[2];
    len = NormalVector(linevec);
    dvec[0] = pt[0] - linea[0];
    dvec[1] = pt[1] - linea[1];
    dvec[2] = pt[2] - linea[2];
    t = dvec[0] * linevec[0] + dvec[1] * linevec[1] + dvec[2] * linevec[2];
    if (t <= 0.0f) {
        len = fqdist(fqdist(dvec[0], dvec[2]), dvec[1]);
        if (colpt != NULL) {
            colpt[0] = linea[0];
            colpt[1] = linea[1];
            colpt[2] = linea[2];
        }
    } else if (t >= len) {
        dx = pt[0] - lineb[0];
        dy = pt[1] - lineb[1];
        dz = pt[2] - lineb[2];
        len = fqdist(fqdist(dx, dz), dy);
        if (colpt != NULL) {
            colpt[0] = lineb[0];
            colpt[1] = lineb[1];
            colpt[2] = lineb[2];
        }
    } else {
        if (colpt == NULL) {
            colpt = tcolpt;
        }
        colpt[0] = linevec[0] * t + linea[0];
        colpt[1] = linevec[1] * t + linea[1];
        colpt[2] = linevec[2] * t + linea[2];
        dx = pt[0] - colpt[0];
        dy = pt[1] - colpt[1];
        dz = pt[2] - colpt[2];
        len = fqdist(fqdist(dx, dz), dy);
    }
    return len;
}

/* This file's .bss (0x8023CA40..0x8023CBA0), in reverse address order (MWCC
 * allocates .bss in reverse order of definition). Defined after the code:
 * defining them before it changes main.dol. */
u8 water_col[0x78];
worldcol floor_col;
worldcol wall_col;
f32 cam_col[18];
u8 col_pos[0x10];
