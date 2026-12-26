#ifndef CODE_GAME_WORLDCOL_H
#define CODE_GAME_WORLDCOL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The surface object is the opaque `struct worldobj*`; includers that need
 * its fields include game/worldobj.h. */
struct worldobj;
struct coltri;

/*
 * Probe result record. FloorCollide/FloorPos fill it (floor_col,
 * 0x8023CAE0, unless FloorCollide is given another record); the wall probes
 * fill wall_col. Xbox/PS2 struct worldcol (0x48), field names from the Xbox
 * PDB, and globals floor_col, wall_col, enemy_floor_col, player_floor_col
 * (PS2 worldcol.c, enemy.c, pmotion.c).
 *   - mat: WorldCollide writes the hit basis (CreateMat3Norm) into rows 0..2
 *     when CheckFlags & 4 and the hit point into row 3 when CheckFlags & 2;
 *     FloorPos returns mat[3][1] as the floor height. sfx.c copies all of it
 *     (CopyMat4), critter.c rows 0..2 (CopyMat3) for shadow nodes.
 *   - sqdist: WorldCollide stores col_dist (lfs/stfs at +0x738/+0x73C),
 *     the smallest CTriListCollide result WorldObjCollide kept; 0 for an
 *     early hit.
 *   - wobj: the hit worldobj or NULL; FloorCollide clears it first. pmotion.c
 *     and critter.c read its fields (flags, triggerstate, parent).
 */

typedef struct worldcol {
    /* 0x00 */ f32 mat[4][4]; /* rows 0..2 surface basis, row 3 contact point */
    /* 0x40 */ f32 sqdist;    /* selected collision score; valid with wobj    */
    /* 0x44 */ struct worldobj* wobj; /* surface owner; NULL == no floor    */
} worldcol;       /* size 0x48                                   */

extern f32 ColVecLen;
extern f32 ColMinY;
extern f32 ColMaxY;
extern f32 ColMinNormY;
extern f32 ColMaxNormY;
extern char CheckNum;
extern s32 CheckFlags;
extern s32 col_tri_idx;
extern f32 worldminz;
extern f32 worldminx;
extern f32 endz;
extern f32 endx;
extern f32 startz;
extern f32 startx;
extern f32 col_dist;

/* Probe results: the floor record, the wall record (pmotion.c and sfx.c read
 * its mat[1] as the wall normal), and water_col: a worldcol-shaped
 * record (Xbox/PS2 global water_col, struct worldcol) followed by 0x30 bytes
 * that hold the PS2 globals ColDirVec, ColLastP and ColFirstP (the query
 * direction, end and start), defined here as one object. WorldCollide and
 * WorldObjCollide write it only through worldcol.c's col_pos view (mat[3],
 * sqdist and wobj for objects with flag 0x200; the query vectors after it). */
extern worldcol floor_col;
extern worldcol wall_col;
extern u8 water_col[0x78];
#ifdef PLATFORM_PC
/* PC: worldcol.c reaches these through one block (WorldCollisionResult from
 * col_pos), so they live at fixed offsets in gWorldColBlock. */
extern u8 gWorldColBlock[];
#ifdef PC_PTR8 /* worldcol is 0x50 bytes there */
#define wall_col (*(worldcol *)(gWorldColBlock + 0x060))
#define floor_col (*(worldcol *)(gWorldColBlock + 0x0B0))
#define water_col (*(u8(*)[0x80])(gWorldColBlock + 0x100))
#else
#define wall_col (*(worldcol *)(gWorldColBlock + 0x058))
#define floor_col (*(worldcol *)(gWorldColBlock + 0x0A0))
#define water_col (*(u8(*)[0x78])(gWorldColBlock + 0x0E8))
#endif
#endif

BOOL CameraCollide(void* startp, void* endp);
s32 SlideAlongWall(f32 *ppos, f32 *dpos, f32 *colp, f32 *wallnorm, f32 rad);
s32 FastWallCollide(f32* startp, f32* endp, f32* collp, s32 nocol);
f32 FloorPos(f32* pos, s32 nocol, f32 defy, f32 rad);
s32 ExitCollisionEarly(void);
s32 NextGrid(s32* gridx, s32* gridz, f32 dx, f32 dz, f32 slope, f32 rad);
void CreateMat3Norm(f32 s, f32* m, f32* n);
f32 PointLineColl(f32 *pt, f32 *linea, f32 *lineb, f32 *colpt);
uptr WorldCollide(f32 rad, void* pstartp, void* pendp, f32* col, s32 mask, s32 nocol);

/* Surface probes: each returns the surface hit (NULL for none) and fills the
 * matching record above. EnemyWallCollide and WeaponWallCollide take the radius
 * first, PlayerWallCollide last; moving it (definition and all callers) leaves
 * main.dol unchanged for each of the three, so the order is not evidence. */
struct worldobj* FloorCollide(f32* pos, worldcol* floorcol, s32 line, s32 nocol, f32 rad, f32 topdy, f32 botdy);
struct worldobj* PlayerWallCollide(f32* startp, f32* endp, f32* collp, f32 rad);
struct worldobj* EnemyWallCollide(f32 rad, f32* startp, f32* endp, f32* collp);
struct worldobj* WeaponWallCollide(f32 rad, f32* startp, f32* endp, f32* collp);
void WorldObjCollide(f32 rad, struct worldobj* wobj, s32 ntris, s16* trilist, f32* tmat);
f32 CTriListCollide(f32 rad, s32 ctriidx, s32 ntris, struct coltri** coltri, s16* trilist, f32* colpos, s32 tcolminy, s32 tcolmaxy, s32 ignorenorm);

/* Left out, used only by worldcol.c: col_tri, col_obj, and cam_col and
 * col_pos (read through its WorldCollisionResult view). */

#ifdef __cplusplus
}
#endif

#endif
