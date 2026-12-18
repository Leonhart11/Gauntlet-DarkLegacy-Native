#ifndef GAME_WORLDINFO_H
#define GAME_WORLDINFO_H

#include "types.h"

/* WORLDINFO: the loaded world (worlds.ps2) descriptor, WorldInfo at
 * 0x8028CA8C (.bss, 0xA4).  Field names, offsets and size are those of Xbox
 * WORLDINFO (misc.h Id=2207, 0xA4).
 * world.c also addresses it from WorldDir (0x8028C9A8, 0xE4 bytes
 * earlier); see the note there.
 */

struct worldobj;   /* Xbox worldobj   0x3C */
struct iteminfo;   /* Xbox iteminfo   0x50 */
struct iteminst;   /* Xbox iteminst   0x3C */
struct locator;    /* Xbox locator    0x1C */
struct atreelist;  /* Xbox atreelist  0x18 */
struct worldanim;  /* Xbox worldanim  0x10 */
struct animheader; /* Xbox animheader 0x1C */
struct animdata;   /* Xbox animdata   0xA0 */
struct WORLDPSYS;  /* Xbox WORLDPSYS  0x138 */

/* One collision triangle (Xbox coltri). V1 is the origin of a local frame with
 * norm as its y axis; v2 and v3 are the other corners in that frame's xz plane,
 * in 1/64 units. */
typedef struct coltri {
    /* 0x00 */ s16 miny;
    /* 0x02 */ s16 maxy;
    /* 0x04 */ f32 scale;
    /* 0x08 */ f32 norm[3];
    /* 0x14 */ f32 V1[3];
    /* 0x20 */ s16 v2x;
    /* 0x22 */ s16 v2z;
    /* 0x24 */ s16 v3x;
    /* 0x26 */ s16 v3z;
} coltri; /* 0x28 */

/* One z row of the collision grid (Xbox GRIDROW). */
typedef struct GRIDROW {
    /* 0x00 */ u16 first;
    /* 0x02 */ u16 last;
    /* 0x04 */ u32 offset; /* index of the first cell in grid */
} GRIDROW; /* 0x08 */

typedef struct GRIDENTRY {
    /* 0x00 */ u32 count_offset; /* count << 22 | offset into gridobjlist */
} GRIDENTRY; /* 0x04 */

typedef struct WORLDINFO {
    /* 0x00 */ s32                inited;
    /* 0x04 */ struct worldobj*   wobjs;
    /* 0x08 */ struct coltri*     ctris;
    /* 0x0C */ struct GRIDROW*    gridrow;
    /* 0x10 */ struct GRIDENTRY*  grid;
    /* 0x14 */ char*              gridobjlist;
    /* 0x18 */ f32                worldmin[3];
    /* 0x24 */ f32                worldmax[3];
    /* 0x30 */ f32                worldsize[3];
    /* 0x3C */ f32                worldcenter[3];
    /* 0x48 */ f32                gridsize;
    /* 0x4C */ f32                invgridsize;
    /* 0x50 */ int                gridnumx;   /* int, not s32 (long): WorldCollide's grid clamp needs it */
    /* 0x54 */ int                gridnumz;
    /* 0x58 */ s32                checknum;
    /* 0x5C */ char*              coltrichecked;
    /* 0x60 */ s32                nwobjs;
    /* 0x64 */ s32                nctris;
    /* 0x68 */ struct iteminfo*   iteminfo;
    /* 0x6C */ struct iteminst*   iteminst;
    /* 0x70 */ struct locator*    locators;
    /* 0x74 */ s32                niteminfos;
    /* 0x78 */ s32                niteminsts;
    /* 0x7C */ s32                nlocators;
    /* 0x80 */ struct atreelist*  atreelist;
    /* 0x84 */ s32                model;
    /* 0x88 */ s32                whitetex;
    /* 0x8C */ struct worldanim*  worldanims;
    /* 0x90 */ s32                nworldanims;
    /* 0x94 */ struct animheader* animheader;
    /* 0x98 */ struct animdata*   animdata;
    /* 0x9C */ struct WORLDPSYS*  worldpsys;
    /* 0xA0 */ s32                nworldpsys;
} WORLDINFO; /* size 0xA4 */

extern WORLDINFO WorldInfo; /* 0x8028CA8C */

#endif /* GAME_WORLDINFO_H */
