#ifndef GAME_WORLD_NEWCAM_H
#define GAME_WORLD_NEWCAM_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* NEWCAM camera object: Xbox misc.h `struct newcam` (size 0x1B0), the type of
 * the Xbox NEWCAM.OBJ statics StdCamera and DebugCamera (0x1B0 apart there and
 * here: .bss 0x80274AA0/0x80274C50). Not the 0x18C `Camera` of
 * game/world/camera.h that Cam[] holds. Field offsets agree with the Xbox
 * layout and the names are the Xbox ones.
 * Read outside newcam.c only by items.c ProcessItems (StdCam->attn). */
typedef struct NcVec3 {
    f32 x;
    f32 y;
    f32 z;
} NcVec3;

typedef struct NcPlane {
    NcVec3 normal;
    f32 unused;
} NcPlane;

struct newcam {
    /* 0x000 */ f32 mat[3][4];        /* no GC access                        */
    /* 0x030 */ NcVec3 pos;           /* world position (Xbox float pos[4])  */
    /* 0x03C */ u8 _03C[0x040 - 0x03C];
    /* 0x040 */ NcPlane normal[4];    /* frustum plane normals (CalcDist)    */
    /* 0x080 */ f32 vel[3];           /* no GC access                        */
    /* 0x08C */ f32 pyr[3];           /* no GC access                        */
    /* 0x098 */ f32 pyr_vel[3];       /* no GC access                        */
    /* 0x0A4 */ NcVec3 attn;          /* look-at point; items.c ProcessItems reads it */
    /* 0x0B0 */ NcVec3 attn_ref;      /* DebugCamControlInputs copies attn here */
    /* 0x0BC */ NcVec3 attn_vel_dir;  /* per-frame attention step (StdCamStartUpdate) */
    /* 0x0C8 */ NcVec3 attn_vel_dir_vel;
    /* 0x0D4 */ f32 attn_dist;
    /* 0x0D8 */ f32 attn_dist_vel;
    /* 0x0DC */ f32 cur_max_dist;     /* the radius CalcDist fits to         */
    /* 0x0E0 */ NcVec3 lookdir;       /* forward vector                      */
    /* 0x0EC */ f32 yaw;
    /* 0x0F0 */ f32 yaw_vel;
    /* 0x0F4 */ f32 dist;             /* smoothed follow distance            */
    /* 0x0F8 */ f32 dist_vel;
    /* 0x0FC */ f32 dist_frac;        /* no GC access                        */
    /* 0x100 */ f32 viewdist;        /* debug HUD "(%.2f)" value            */
    /* 0x104 */ f32 pitch;
    /* 0x108 */ f32 pitch_vel;
    /* 0x10C */ f32 hang;
    /* 0x110 */ f32 aspect;
    /* 0x114 */ NcVec3 histAttnPos[9]; /* attention history ring             */
    /* 0x180 */ f32 histDist[9];      /* distance history ring               */
    /* 0x1A4 */ s32 histIndex;        /* history ring index                  */
    /* 0x1A8 */ s32 lastTransmitter;        /* last Cur3DTransmitter seen by LimitYawPitch; CamReset sets -1 */
    /* 0x1AC */ f32 frameCount;
};                                         /* 0x1B0 */

#ifdef __MWERKS__
/* size guard: fails to compile unless sizeof(struct newcam) == 0x1B0 */
typedef char _nccamera_size_check[sizeof(struct newcam) == 0x1B0 ? 1 : -1];
#endif

struct TRANSMITTER; /* game/world/items.h */

extern struct newcam* StdCam;
extern struct newcam* DebugCam;
extern s32 ZOOM_FRAMES;
extern s32 newcam_inited;
extern s32 newcam_mode;
extern u32 joycam_levels;
extern u32 oldlevels;
extern s32 camPerformanceTest;
extern s32 resetStdCam;
extern s32 CAM_HIST_SIZE;
extern s32 MAX_ZOOM_FRAMES;
extern f32 ZOOM_ADJUST;
extern f32 MAX_ZOOM_ADJUST;
extern s32 ADJUST_SPF;
extern f32 ADJUST_MAX_RAD;
extern f32 ADJUST_MAX_RAD_1PLAYER;
extern s32 CAM_ROT_FRAMES;
extern f32 CAM_EPSILON;
extern s32 CurTransmitter;
extern s32 Cur3DTransmitter;
extern f32 spfmul;
extern void* CamAvgPosArrow;
extern u8 curTransAlpha;

void DebugCamControlInputs(void);
void StdCamStartUpdate(void);
s32 StdCamUpdate(void);
void DebugCamExtract(void);
s32 DebugCamUpdate(void);
void StdCamReturn(void);
void StdCamFreeze(void);
void DebugCamInit(void);
s32 UpdateCam(struct newcam *cam);
f32 CalcDist(NcVec3 *lookdir, NcVec3 *attn, NcPlane *normal, f32 yaw, f32 maxDist);
void CalcFrustrumNormals(NcVec3 *lookdir, NcVec3 *attn, NcPlane *normal, f32 yaw);
void StdCamInit(s32 comeback);
void CamInit(struct newcam *cam, struct TRANSMITTER *transmitter);
f32 GetPlayerAvgPos(f32 *avgpos, f32 *minp, f32 *maxp, s32 mode);
s32 CamGetPlayerAvgPos(f32 *avgpos, s32 flags);
struct TRANSMITTER *GetTransmitter(f32 *pos);
struct TRANSMITTER *GetTransmitter3D(f32 *pos);
s32 LimitYawPitch(f32 yaw, f32 pitch, struct newcam *cam);
void CamLookInDir(f32 *lookdir, struct newcam *mat);
void CamReset(struct newcam *cam);
void StdCamAddAvgArrow(s32 cam_arrows_on);

struct NcPlayer; /* newcam.c's view of Player */
s32 NewCamLimitPlayerDpos(struct newcam *cam, struct NcPlayer *pp, f32 *dpos, s32 slideok);
s32 StdCamLimitPlayerDpos(struct NcPlayer *pp, f32 *dpos, s32 slideok);

#ifdef __cplusplus
}
#endif

#endif
