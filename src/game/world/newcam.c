/* game/world/newcam.c: 0x8006dc2c-0x80070a60, merged from 23 single-function units. */
#include "common.h"
#include "game/camera.h"
#include "game/worlddata.h"
#include "game/ml_text.h"
#include "game/gamemode.h"

/* newcam.c -- NEWCAM.OBJ (Gauntlet Dark Legacy camera system), Matching.
 *
 * Function names recovered from shell3D.pdb (NEWCAM.OBJ) and confirmed
 * behaviorally (call-graph + string + data cross-reference).  NEWCAM is the
 * "new" camera module; the older camera lives in game/world/camera.c
 * (CAMERA.OBJ).  This TU covers .text 0x8006DC2C .. 0x80070A60 (23 GC
 * functions).  The Xbox PDB lists 34 NEWCAM functions; the GC build (-O4)
 * inlined the small local helpers (LimitYawPitch/LimitTranslate/LimitDist/
 * CalcLookdir/StdCamMoveAvgArrow/CalcDestination/CamInit/StdCamStartStage/...),
 * so function order does NOT map 1:1 and reverse-order positional mapping does
 * not hold here -- names below are anchored by behavior, not position.
 *
 * The NEWCAM camera object (Xbox StdCamera/DebugCamera instances) is a large
 * struct (>= 0x1B0), DISTINCT from the CAMERA.OBJ gCameras[] type (0x18C).  The
 * live debug-camera pointer is DebugCam (DebugCam) -> DebugCamera instance
 * (DebugCamera).  Yaw is field 0xEC, pitch is field 0x104, translate accum is
 * 0xA4/0xAC.
 *
 * NEWCAM strings (.rodata): "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f"
 * at 0x801137D0 (debug HUD), and "level_data or level_data->camera NULL" at
 * 0x80113808 (FatalError guard in CalcDist).
 *
 * -----------------------------------------------------------------------------
 * NAMING (this pass): 7 functions promoted from fn_ to shell3D.pdb names, with
 * confidence and the anchoring evidence.  Applied to config/GUNE5D/symbols.txt
 * so the names propagate to the whole disassembly and to cross-file callers.
 *
 *   0x8006ED44 StdCamFreeze          HIGH  0xC setter; sets the freeze flag
 *                                          (StdCamFrozen) to 1; CamReset clears
 *                                          it.  Size 0xC ~= Xbox 0xB. [bosscam]
 *   0x8006ED50 CalcDist              HIGH  calls CalcFrustrumNormals then loops
 *                                          the 4 players projecting each onto the
 *                                          frustum planes to find the camera-fit
 *                                          distance; FatalError "...camera NULL".
 *                                          Xbox CalcDist immediately follows
 *                                          CalcFrustrumNormals in source order.
 *   0x8006F678 GetPlayerAvgPos       MED   world-space player avg / min / max with
 *                                          a mode selector + default fallback;
 *                                          leaf, called by bosscam x4 / tower x2.
 *   0x8006F8F0 CamGetPlayerAvgPos    MED   player-center in camera space (matrix
 *                                          transform via MBWorldToScreen/B53B4),
 *                                          clamped to level camera bounds, returns
 *                                          found-bool; used by the mode-updaters
 *                                          + gamemain/boss (camera look-at target).
 *   0x800704EC DebugCamControlInputs HIGH  reads the input bitmask (debugcam_levels)
 *                                          and drives the debug camera yaw/pitch/
 *                                          translate via sin/cos * speed.  Size
 *                                          0x444 ~= Xbox 0x41F. [DebugCamUpdate]
 *   0x80070930 DebugCamInit          MED-HI sets DebugCam = &DebugCamera, CamReset,
 *                                          marks active (newcam_inited=1) [pb_diag]
 *   0x80070968 CamReset              HIGH  zeroes the whole camera working set
 *                                          (matrix/pos/vel/target/history) and
 *                                          restores defaults; global helper called
 *                                          by 9 objects (bosscam, pb, internal).
 *
 * .text map (addr / symbol / size / behavior / [callers]):
 *   0x8006DC2C StdCamLimitPlayerDpos          0x38  public wrapper: load global cam ptr
 *                                          (StdCam), tail into NewCamLimitPlayerDpos
 *                                          [bosscam]  (frustum-clip query)
 *   0x8006DC64 NewCamLimitPlayerDpos          0x2D0 frustum point-clip test: dot a point
 *                                          against 4 plane normals (cam+164/+224),
 *                                          3-iteration classify loop [bosscam,+wrapper]
 *   0x8006DF34 StdCamUpdate          0x5E8 shared core cam update; draws the "CAM Y:"
 *                                          debug HUD; calls CalcDist/LimitYawPitch/
 *                                          CamGetPlayerAvgPos/DoShake/MBWindowProjection
 *                                          (candidate: CamUpdate core)
 *   0x8006E51C UpdateCam            0x138 TOP-LEVEL camera-update dispatcher:
 *                                          branches to StdCamInit / StdCamStartUpdate /
 *                                          StdCamUpdate by camera mode [game/sys/main]
 *   0x8006E654 StdCamStartUpdate          0x5C4 mode-specific cam update; CamReset;
 *                                          pbUpdateMatricies/DoShake [dispatcher]
 *   0x8006EC18 CurTransmitterBlink          0xBC  toggle debug-overlay blit
 *                                          (handle CamAvgPosArrow) [game/world/items]
 *   0x8006ECD4 StdCamReturn          0x70  small projection helper
 *                                          (MBWindowProjection) [bosscam]
 *   0x8006ED44 StdCamFreeze         0xC   set freeze flag -> StdCamFrozen [bosscam]
 *   0x8006ED50 CalcDist             0x248 camera-fit distance from players+frustum;
 *                                          calls CalcFrustrumNormals [StdCamUpdate]
 *   0x8006EF98 CalcFrustrumNormals  0x1D4 build 4 frustum plane normals from the
 *                                          camera basis vectors scaled by tan(FOV)
 *                                          [bosscam, level-setup]
 *   0x8006F16C StdCamInit          0x2AC per-frame cam update (pbUpdateMatricies);
 *                                          calls StdCamUpdate/F418/CamGetPlayerAvgPos/
 *                                          FCDC/CamReset  (candidate: CamUpdate)
 *   0x8006F418 CamInit          0x260 cam sub-update (DoShake/MBWindowProjection)
 *   0x8006F678 GetPlayerAvgPos      0x278 world-space player avg/min/max [bosscam,tower]
 *   0x8006F8F0 CamGetPlayerAvgPos   0x2BC camera-space player center [gamemain,boss,int]
 *   0x8006FBAC GetTransmitter          0x130 calls fqdist [bosscam]
 *   0x8006FCDC GetTransmitter3D          0x154 calls MBTreeSetAlpha [internal]
 *   0x8006FE30 DebugCamExtract          0xEC  camera+projection setup (CamReset + proj
 *                                          params gMBCurWindow) [game/sys/main]
 *   0x8006FF1C DebugCamUpdate          0x228 debug-camera update path; "CAM Y" HUD;
 *                                          calls CamReset/DebugCamControlInputs;
 *                                          DoShake [game/sys/main x2]
 *                                          (candidate: DebugCamUpdate)
 *   0x80070144 LimitYawPitch          0x1FC pure matrix/vector math (no calls) [StdCamUpdate]
 *   0x80070340 CamLookInDir         0x1AC shared cam helper (SlowNormalVector/BE8C8);
 *                                          5 internal callers (all mode-updaters)
 *   0x800704EC DebugCamControlInputs 0x444 input -> debug cam motion (sin/cos) [DebugCamUpdate]
 *   0x80070930 DebugCamInit         0x38  DebugCam=&DebugCamera; CamReset [pb_diag]
 *   0x80070968 CamReset             0xF8  reset camera working set to defaults
 *                                          (highest caller: 9 objs)
 *
 * Status: all 23 functions are byte-identical to the retail code and the unit
 * is linked (Matching).  The .rodata (zero look template + two strings), .bss (the two
 * static cameras) and .sdata2 (literal pool) of this TU are produced by the
 * compiler from the definitions and literals in this file.
 */

/* types.h: already included above */
/* ---- from game/newcam.h ---- */
#ifndef GAME_NEWCAM_H
#define GAME_NEWCAM_H

/* types.h: already included above */

/* NEWCAM camera object - the Xbox StdCamera/DebugCamera CAMERA type, NOT the
 * 0x18C CAMERA.OBJ element that game/camera.h models as `Camera` and that
 * gCameras[] holds.
 *
 * The Xbox PDB does contain struct newcam: full type 0x4050, reached through
 * pointer type 0x4052 and forward type 0x4051, size 0x1B0. It corroborates
 * the attention/direction/history fields and supplies names for further
 * reconstruction. The partial layout below was independently read from
 * the GameCube target asm of src/game/world/newcam.c; do not substitute
 * cross-platform member types or nested array dimensions without checking
 * the GC accesses. This was a file-local view before its second consumer.
 * Ranges with no named field stay explicit `u8` runs rather than invented
 * members, so the 0x1B0 stride the target assumes is exact either way.
 *
 * The second consumer is src/game/world/gauntworld.c ProcessItems, which
 * reads the live camera `StdCam` at 0xA4/0xA8/0xAC as an f32 triple and
 * subtracts an item's OBJGRP.attn_pos from it - the same three words newcam.c
 * writes as the look-at point, which is what promotes `attention` from a
 * one-TU reading to a cross-TU one. */
typedef struct NcVec3 {
    f32 x;
    f32 y;
    f32 z;
} NcVec3;

typedef struct NcPlane {
    NcVec3 normal;
    f32 unused;
} NcPlane;

typedef struct NcCamera {
    /* 0x000 */ u8 _000[0x030];
    /* 0x030 */ NcVec3 position;      /* world position                      */
    /* 0x03C */ u8 _03C[0x040 - 0x03C];
    /* 0x040 */ NcPlane planes[4];    /* frustum plane normals (CalcDist)    */
    /* 0x080 */ u8 _080[0x0A4 - 0x080];
    /* 0x0A4 */ NcVec3 attention;     /* look-at point; gauntworld reads it  */
    /* 0x0B0 */ NcVec3 attn_prev;     /* previous attention (debug cam)      */
    /* 0x0BC */ NcVec3 velocity;      /* per-frame attention step            */
    /* 0x0C8 */ NcVec3 attn_vel_dir_vel;
    /* 0x0D4 */ f32 attn_dist;
    /* 0x0D8 */ f32 attn_dist_vel;
    /* 0x0DC */ f32 dist_current;     /* clamped working distance            */
    /* 0x0E0 */ NcVec3 direction;     /* forward vector                      */
    /* 0x0EC */ f32 yaw;
    /* 0x0F0 */ f32 yaw_rate;
    /* 0x0F4 */ f32 distance;         /* smoothed follow distance            */
    /* 0x0F8 */ f32 dist_rate;
    /* 0x0FC */ u8 _0FC[0x100 - 0x0FC];
    /* 0x100 */ f32 viewdist;        /* debug HUD "(%.2f)" value            */
    /* 0x104 */ f32 pitch;
    /* 0x108 */ f32 pitch_rate;
    /* 0x10C */ f32 zoom;
    /* 0x110 */ f32 aspect;
    /* 0x114 */ NcVec3 ring_pos[9];   /* attention history ring              */
    /* 0x180 */ f32 ring_dist[9];     /* distance history ring               */
    /* 0x1A4 */ s32 histIndex;        /* history ring index                  */
    /* 0x1A8 */ s32 lastTransmitter;        /* reset to -1                         */
    /* 0x1AC */ f32 frameCount;
} NcCamera;                           /* 0x1B0 */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _nccamera_size_check[sizeof(NcCamera) == 0x1B0 ? 1 : -1];
#endif

/* The live standard camera the frustum queries and gauntworld both read. */
extern NcCamera* StdCam;

#endif /* GAME_NEWCAM_H */

/* ---- end game/newcam.h ---- */

typedef NcVec3 Vec3;


/*
 * Player record view (subset the camera reads).  Full record is game/player.h
 * Player (0x335C, base gPlayers, stride 0x335C).  Local view keeps newcam
 * self-contained; offsets verified against the target asm.
 */
typedef struct NcPlayer {
    u8  _000[0x044];
    f32 pos[3];        /* 0x044 world position (x,y,z) */
    u8  _050[0x054 - 0x050];
    f32 campos[3];     /* 0x054 camera-follow target */
    u8  _060[0x064 - 0x060];
    Vec3 clip_pos;     /* 0x064 collision origin used by camera clipping */
    u8  _070[0x0DC - 0x070];
    f32 altpos[3];     /* 0x0DC alternate follow target (when flag 0x964 bit26 set) */
    s32 state;         /* 0x0E8 1=active 4=(also camera-tracked) */
    u8  _0EC[0x850 - 0x0EC];
    f32 collision_radius; /* 0x850 */
    f32 collision_height; /* 0x854 */
    u8  _858[0x8B4 - 0x858];
    f32 floor_y;       /* 0x8B4 */
    u8  _8B8[0x8CC - 0x8B8];
    f32 camera_floor_y; /* 0x8CC */
    u8  _8D0[0x964 - 0x8D0];
    s16 ncflags;       /* 0x964 bit26 selects altpos and excludes from GetPlayerAvgPos */
    u8  _966[0x335C - 0x966];
} NcPlayer;            /* 0x335C */

/* ----- module globals (NEWCAM.OBJ .bss/.data; label names from the disasm) --- */
extern NcPlayer  gPlayers[4];   /* the 4 player records (game/player.h Player[]) */
extern f32       gDefaultPlayerPosition[3];   /* default position when no player is valid */
/* PDB/PS2 file-static cameras; GC init references and adjacent 0x1B0 extents agree. */
static NcCamera  DebugCamera;      /* DebugCamera instance */
static NcCamera  StdCamera;      /* StdCamera instance */
extern NcCamera* DebugCam;      /* DebugCam: pointer to the live debug camera */
extern s32       ZOOM_FRAMES;
extern s32       newcam_inited;      /* debug-camera active flag */
extern s32       debugcam_mode;      /* debug-camera controls enable */
extern u32       debugcam_levels;      /* debug-camera input bitmask */
extern u32       oldlevels;      /* previous input bitmask (accel ramp) */
extern s32       camPerformanceTest;
extern s32       StdCamFrozen;      /* StdCam freeze flag */
extern s32       MAX_ZOOM_FRAMES;
extern f32       ZOOM_ADJUST;
extern f32       MAX_ZOOM_ADJUST;
extern f32       ADJUST_MAX_RAD;      /* max-distance scale (0.9375) */
extern f32       ADJUST_MAX_RAD_1PLAYER;      /* min-distance scale (0.8) */
extern f32       spfmul;      /* debug-camera speed ramp factor */
extern struct NcLevelData* gCurLevel;   /* level record; +0x60 = active CAMERA* (bounds) */


/*
 * NEWCAM projection-parameter block: the live MB window (mb_window.c's
 * MBWINDOW, .sbss pointer gMBCurWindow).  Partial LOCAL view carrying only
 * the fields this TU touches; field names come from mb_window.c's own
 * MBWINDOW/MBCamNode typedefs (the TU that owns and types the full struct),
 * not invented: half-FOV angles ang/hang at 0x1C/0x20 (newcam takes tan() of
 * them directly, not the struct's precomputed tanAng/tanHang), and the
 * default camera node's basis matrix + position (cam.mat/cam.pos) at 0x64.
 */
typedef struct NcProjCamNode {
    f32 mat[12];   /* 0x00 3x4 camera matrix */
    f32 pos[3];    /* 0x30 camera position */
} NcProjCamNode;    /* mb_window.c: MBCamNode */

typedef struct NcProjWindow {
    u8  pad_00[0x1C];
    f32 ang;            /* 0x1C */
    f32 hang;           /* 0x20 */
    u8  pad_24[0x64 - 0x24];
    NcProjCamNode cam;  /* 0x64 */
} NcProjWindow;          /* partial view of mb_window.c: MBWINDOW (0x1A8) */

extern NcProjWindow* gMBCurWindow;
/* seed vector for YawVec3 (a fixed unit direction). */
extern const f32 gNegXAxis[4];

/* ----- external helpers (G3D math layer) ----- */
extern double tan(double);
extern f32 cos(f32);
extern f32 sin(f32);
extern double __frsqrte(double);
/* rotate/derive a unit vector from a constant seed. */
extern void YawVec3(const void* seed, Vec3* out, f32 angle);
extern void PitchVec3(const f32* vector, f32* out, f32 angle);
extern void CopyMat4(const f32* src, f32* dst);
/* transform a point through the current matrix stack (dst <- M * src). */
extern void MBWorldToScreen(Vec3* dst, const Vec3* src);
extern void MBWorldToScreen3D(Vec3* dst, const Vec3* src);

/* frustum point-clip test core (NewCamLimitPlayerDpos); the public entry StdCamLimitPlayerDpos is
 * a thin wrapper that supplies the live standard-camera pointer. */
extern s32 NewCamLimitPlayerDpos(NcCamera* cam, NcPlayer* player, f32* vel, s32 slide);

/* MB window/camera projection layer (mb_camera.c / mb_window.c / pb_window.c). */
extern void MBCameraUpdate(f32* position, f32* matrix);
extern void MBWindowZoom(f32 zoom);
extern void MBWindowProjection(f32 angle, f32 aspect);
extern void pbUpdateMatricies(void);
extern void DoShake(Vec3* position, Vec3* attention);
extern void DebugCamControlInputs(void);

/* MB scene-tree node ops + the level-arrow blit factory (world/items.c). */
extern void* add_arrow(s32 kind, s32 refresh, s32 useAngles, f32* angles,
                      f32* look, f32* pos);
extern void MBTreeSetAlpha(void* node, s32 a, s32 b);
extern void MBTreeClearFlags(void* node, s32 a, s32 b);
extern void MBRemoveNode(void* node, s32 a);

extern void* CamAvgPosArrow;          /* the debug-overlay arrow node handle */
extern f32   gZAxis[4];       /* default arrow angle vector */
typedef struct NcBlk16 { u32 w[4]; } NcBlk16;
static const NcBlk16 sZeroLook = {{0, 0, 0, 0}};  /* 16-byte zero look template */

/* copy a 3x3 (row-major) basis; GetYawPitch derives a look basis from 3 vecs. */
extern void CopyMat3(f32* src, f32* dst);
extern void GetYawPitch(f32* a, f32* b, f32* c);
extern void FatalError(char* message, s32 code);

/* normalize a Vec3 in place, returning its original length (ps2/ml_fmath.c). */
extern f32 SlowNormalVector(f32* vector);
extern f32 NormalVector(f32* vector);
extern u32 PlayerWallCollide(void* from, void* to, f32* out, f32 radius);
extern s32 PlayerCollideFloor(NcPlayer* player, f32* pos, f32* delta, s32 mode,
                              f32 radius, f32 height);

extern s32 ADJUST_SPF;   /* slow-motion / time-scaling enable */
extern s32 CAM_HIST_SIZE;   /* consecutive successful camera updates required */
extern f32 gClockFrameStep; /* time scale (frame delta) */
extern s32 CAM_ROT_FRAMES;   /* interpolation frame count (divisor) */
extern s32 Cur3DTransmitter;   /* active marker index (also the 3D selector) */
extern f32 CAM_EPSILON;   /* maximum camera-correction slope */
extern s32 num_live_players;
extern u8  curTransAlpha;
extern f32 last_floor_y;
extern void* last_floor_obj;
/* The low half of the 64-bit debug flag word is labeled sFlags in
 * the target. Use the same wide view as the other debug consumers. */
extern u64 gControllerButtons;

extern const f32 gYAxis[4];  /* up ref: general */
/* gZAxis (up ref: looking up) declared above for CurTransmitterBlink */
extern const f32 gNegZAxis[4];  /* up ref: looking down */
extern f32 gIdentityMatrix[16];   /* default identity-ish basis */

void CamReset(NcCamera* cam);   /* defined below; forward decl for early callers */

/* per-mode camera updaters + the combat camera-tick hook (game/game/combat.c). */
extern void StdCamInit(s32 arg);
extern s32 StdCamUpdate(NcCamera* cam);
extern void StdCamStartUpdate(void);
extern void write_stage_info(s32 mode);

extern s32       gGameBusy;   /* master camera-disable flag */
extern u32       gFrameTicks;   /* camera-enable gate (nonzero to run) */
extern s32       gGameMode;   /* game mode; see enum e_mode (MG_PLAY = scripted) */
extern s32       gScriptedCameraState;   /* scripted-path sub-state */
extern f32*      gStartTransmitter;  /* active transmitter marker record (f32 view) */
extern s32       level_intro_state;    /* scripted-path done flag (cleared on finish) */

/*
 * Marker/waypoint record (0x28 stride) scanned by the nearest-selectors below.
 * Only the fields the selectors touch are named.  Array base sTriggerCameras.
 */
typedef struct NcMarker {
    u8    attract;    /* 0x00 Xbox TRANSMITTER.attract; nonzero = skipped by the selectors */
    u8    dist;       /* 0x01 Xbox TRANSMITTER.delay; GC uses it as a fixed camera-distance override */
    u8    _02[2];
    f32   x;          /* 0x04 */
    f32   y;          /* 0x08 */
    f32   z;          /* 0x0C */
    u8    _10[0x14 - 0x10];
    f32   pitch;      /* 0x14 */
    f32   yaw;        /* 0x18 */
    u8    _1C[0x24 - 0x1C];
    void* node;       /* 0x24 scene node handle */
} NcMarker;           /* 0x28 */

/*
 * Level camera-bounds record (Xbox misc.h camera_data, Id=3269, size 0x6C;
 * research/xbox_symbols/misc.h:28176).  Only the fields this TU reads are
 * verified here; each field's byte offset was cross-checked against this
 * unit's own target displacements via fnasm.py before adoption (see the
 * de-fakematch attempt record for the per-field evidence):
 *   minpitch @0x08 -- GetPlayerAvgPos/CamGetPlayerAvgPos never touch it, but
 *                      StdCamInit/CamInit/StdCamUpdate read it at
 *                      lwz+lfs 8(r3) off gCurLevel->camera (0x60/0x60).
 *   min[3]   @0x0C, max[3] @0x18 -- GetPlayerAvgPos/CamGetPlayerAvgPos clamp
 *                      loops read lfs 12(r6)/24(r6) off camera+k*4.
 *   minrad   @0x2C, maxrad @0x30 -- StdCamInit/CamInit read
 *                      lfs 44(r4)/48(r4) off gCurLevel->camera; CalcDist's
 *                      already-matched body reads the same two fields.
 * The full layout now lives in game/worlddata.h (shared with gauntworld.c).
 */
/* The record itself is camera_data in game/worlddata.h (full Xbox layout). */

/* level_data (Xbox: level record); +0x60 = the active camera_data* (bounds).
 * Field verified via fnasm.py: `lwz r0,96(r5)` off gCurLevel in every
 * function below that dereferences it. */
typedef struct NcLevelData {
    u8 pad_00[0x60];
    camera_data* camera;    /* 0x60 */
} NcLevelData;

extern NcMarker sTriggerCameras[];  /* marker records */
extern s32 sNumTriggerCameras;         /* marker count */
extern s32 CurTransmitter;         /* current selection (2D XZ selector) */
extern s32 Cur3DTransmitter;         /* current selection (3D selector) */

/* .sdata (definition order) */
s32 CAM_HIST_SIZE = 9;
s32 MAX_ZOOM_FRAMES = 10;
f32 ZOOM_ADJUST = 10.0f;
f32 MAX_ZOOM_ADJUST = 4.0f;
s32 ADJUST_SPF = 1;
f32 ADJUST_MAX_RAD = 0.9375f;
f32 ADJUST_MAX_RAD_1PLAYER = 0.8f;
s32 CAM_ROT_FRAMES = 50;
f32 CAM_EPSILON = 0.0001f;
s32 CurTransmitter = -1;
s32 Cur3DTransmitter = -1;
f32 spfmul = 0.5f;

/* .sbss (emitted in reverse definition order) */
s32       StdCamFrozen;
s32       camPerformanceTest;
u32       oldlevels;
u32       debugcam_levels;
s32       debugcam_mode;
s32       newcam_inited;
void*     CamAvgPosArrow;
u8        curTransAlpha;
s32       ZOOM_FRAMES;
NcCamera* StdCam;
NcCamera* DebugCam;

/* fast 2D (XZ) distance approximation (ps2/ml_fmath.c). */
extern f32 fqdist(f32 x, f32 y);

static inline void NcCamMinMaxAvgPos(Vec3* vmin, Vec3* vmax, Vec3* point)
{
    s32 k;

    for (k = 0; k < 3; k++) {
        (&vmin->x)[k] = ((&vmin->x)[k] < (&point->x)[k]) ?
            (&vmin->x)[k] : (&point->x)[k];
        (&vmax->x)[k] = ((&vmax->x)[k] > (&point->x)[k]) ?
            (&vmax->x)[k] : (&point->x)[k];
    }
}

static inline f32 ClampPitchLow(f32 pitch, f32 bound)
{
    if (pitch < bound) {
        return pitch;
    }
    return bound;
}

/*
 * CalcFrustrumNormals -- given the camera look basis (fwd/right/up packed as a
 * Vec3 at *look) and a field-of-view angle, build the four view-frustum edge
 * directions (fwd +/- right*tanH +/- up*tanV) and store their pairwise cross
 * products (the inward plane normals) into out[0..3].
 *
 * Structural reconstruction (NonMatching): the shipped code fuses the scaling
 * and cross products with fmsubs and reads the two half-FOV tangents from the
 * NewCam projection block (gMBCurWindow +0x1C/+0x20).
 */

/* TU-local declarations; definitions follow retail code order. */
s32 LimitYawPitch(f32 targetYaw, f32 targetPitch, NcCamera* cam);
void CamLookInDir(f32* dir, NcCamera* camera);
s32 UpdateCam(void);
struct NcMarker* GetTransmitter(f32* pos);
struct NcMarker* GetTransmitter3D(f32* pos);
void DebugCamExtract(void);
s32 DebugCamUpdate(void);
void CurTransmitterBlink(s32 idx);
void StdCamReturn(void);
s32 StdCamLimitPlayerDpos(NcPlayer* player, f32* vel, s32 slide);
s32 NewCamLimitPlayerDpos(NcCamera* cam, NcPlayer* player, f32* vel, s32 slide);
void CamReset(NcCamera* cam);
void StdCamFreeze(void);
void DebugCamInit(void);
f32 GetPlayerAvgPos(f32* avg, f32* outMin, f32* outMax, s32 mode);
s32 CamGetPlayerAvgPos(f32* out, s32 flags);
void StdCamInit(s32 initialise);
void CamInit(NcCamera* cbase, NcMarker* target);
void CalcFrustrumNormals(Vec3* look, Vec3* unused, NcPlane* out, f32 fov);
f32 CalcDist(Vec3* look, Vec3* point, NcPlane* planes, f32 fov, f32 current);
s32 StdCamUpdate(NcCamera* cam);
void StdCamStartUpdate(void);
void DebugCamControlInputs(void);


/* ===== auto/text_8006DC2C.c ===== */
#pragma push
#pragma exceptions on

s32 StdCamLimitPlayerDpos(NcPlayer* player, f32* vel, s32 slide) {
    return NewCamLimitPlayerDpos(StdCam, player, vel, slide);
}
#pragma pop

/* ===== auto/text_8006DC64.c ===== */
#pragma push
#pragma optimize_for_size on
s32 NewCamLimitPlayerDpos(NcCamera *cam, NcPlayer *obj, f32 *vel, s32 slide) {
    f32 a[3];
    f32 b[3];
    f32 c[3];
    f32 end[3];
    f32 hit[3];
    f32 n[3];
    f32 pl[3]; /* unused vector local (stack slot below n) */
    f32 *pos;
    f32 vy;
    s32 ret;
    s32 i;
    f32 *ap;

    /* camera eye = attention - direction * dist; cam is read directly so only
     * the first load keeps the incoming r3 (ap below reuses r3). */
    vy = vel[1];
    c[0] = cam->direction.x * -cam->dist_current + cam->attention.x;
    c[1] = cam->direction.y * -cam->dist_current + cam->attention.y;
    c[2] = cam->direction.z * -cam->dist_current + cam->attention.z;
    ap = obj->pos;
    a[0] = ap[0] + vel[0];
    a[1] = (ap[1] + vel[1]) - c[1];
    a[2] = (ap[2] + vel[2]) - c[2];
    a[0] -= c[0];
    pos = &obj->clip_pos.x;
    b[0] = pos[0] + vel[0];
    b[1] = (pos[1] + vel[1]) - c[1];
    b[0] -= c[0];
    b[2] = (pos[2] + vel[2]) - c[2];
    ret = 1;
    for (i = 0; i < 4; i++) {
        if (i == 3) {
            b[0] = a[0];
            b[1] = a[1];
            b[2] = a[2];
        }
        if (b[0] * cam->planes[i].normal.x + b[1] * cam->planes[i].normal.y + b[2] * cam->planes[i].normal.z > 0.0) {
            ret = 5;
            n[0] = cam->planes[i].normal.x;
            n[1] = 0.0f;
            n[2] = cam->planes[i].normal.z;
            NormalVector(n);
            if (vel[0] * cam->planes[i].normal.x + vel[1] * cam->planes[i].normal.y + vel[2] * cam->planes[i].normal.z > 0.0) {
                vy = 0.0f;
                if (slide == 0) {
                    vel[0] = vy;
                    vel[1] = vy;
                    vel[2] = vy;
                } else {
                    f32 t = -(vel[0] * n[0] + vel[1] * n[1] + vel[2] * n[2]);
                    vel[0] = n[0] * t + vel[0];
                    vel[1] = n[1] * t + vel[1];
                    vel[2] = n[2] * t + vel[2];
                    end[0] = pos[0] + vel[0];
                    end[1] = pos[1] + vel[1];
                    end[2] = pos[2] + vel[2];
                    if (PlayerWallCollide(pos, end, hit, obj->collision_radius) != 0 ||
                        PlayerCollideFloor(obj, pos, vel, 1, obj->collision_radius, obj->collision_height) <= 0) {
                        vel[0] = 0.0f;
                        vel[1] = 0.0f;
                        vel[2] = 0.0f;
                    }
                    {
                        f32 dot = vel[0] * cam->planes[i].normal.x + vel[1] * cam->planes[i].normal.y + vel[2] * cam->planes[i].normal.z;
                        if (dot * dot > CAM_EPSILON * CAM_EPSILON * (vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2])) {
                            vel[0] = 0.0f;
                            vel[1] = 0.0f;
                            vel[2] = 0.0f;
                        }
                    }
                    if (last_floor_obj != 0) {
                        obj->camera_floor_y = last_floor_y;
                    } else {
                        obj->camera_floor_y = obj->floor_y;
                    }
                }
            }
        }
    }
    vel[1] = vy;
    return ret;
}
#pragma pop

/* ===== auto/text_8006DF34.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on

static inline void fn_8006DF34_angles(NcMarker *src, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (src != NULL) {
        a = src->yaw;
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        *yaw = a;
    } else {
        *yaw = 0.0f;
    }
    if (src != NULL) {
        *pitch = -src->pitch;
    } else {
        *pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        *pitch = *pitch < lim ? *pitch : lim;
    }
}

static inline void fn_8006DF34_scale(f32 *v, f32 x, f32 y, f32 z, f64 s) {
    f32 b;
    f32 a;
    f32 c;

    a = x * s;
    b = y * s;
    c = z * s;
    v[0] = a;
    v[1] = b;
    v[2] = c;
}

static inline void fn_8006DF34_averageAt(NcCamera *cam, f32 *d) {
    f32 z;
    f32 y;
    f32 x;
    s8 i;

    x = 0.0f;
    y = 0.0f;
    z = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        x += cam->ring_pos[i % CAM_HIST_SIZE].x - cam->attention.x;
        y += cam->ring_pos[i % CAM_HIST_SIZE].y - cam->attention.y;
        z += cam->ring_pos[i % CAM_HIST_SIZE].z - cam->attention.z;
    }
    fn_8006DF34_scale(d, x, y, z, 1.0 / CAM_HIST_SIZE);
}

static inline f32 fn_8006DF34_averageDist(NcCamera *cam) {
    f32 sum;
    s8 i;

    sum = 0.0f;
    for (i = cam->histIndex; i < cam->histIndex + CAM_HIST_SIZE; i++) {
        sum += cam->ring_dist[i % CAM_HIST_SIZE] - cam->distance;
    }
    sum *= 1.0 / CAM_HIST_SIZE;
    return sum;
}

static inline void fn_8006DF34_setdir(f32 yaw, Vec3 *dir, f32 pitch) {
    YawVec3(gZAxis, dir, -yaw);
    PitchVec3((f32 *)dir, (f32 *)dir, -pitch);
}

static inline void fn_8006DF34_apply(NcCamera *cam) {
    fn_8006DF34_setdir(cam->yaw, &cam->direction, cam->pitch);
    DoShake(&cam->position, &cam->attention);
    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir(&cam->direction.x, cam);
    CopyMat4((f32 *)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    if (gControllerButtons & 1) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->distance, cam->viewdist, cam->attention.x, cam->attention.y, cam->attention.z);
    }
}

#pragma optimize_for_size reset

#pragma optimize_for_size on
s32 StdCamUpdate(NcCamera *cam) {
    f32 v[5];
    u8 unused[12];
    f32 d[3];
    NcMarker *src;
    f32 yaw;
    f32 pitch;
    s32 turning;
    s32 moved;
    s32 zoomed;
    f32 total;
    camera_data *inner;

    if (!CamGetPlayerAvgPos(v, 5)) {
        return 1;
    }
    cam->histIndex = (cam->histIndex + 1) % CAM_HIST_SIZE;
    cam->ring_pos[cam->histIndex].x = v[0];
    cam->ring_pos[cam->histIndex].y = v[1];
    cam->ring_pos[cam->histIndex].z = v[2];
    CamGetPlayerAvgPos(v, 2);
    src = GetTransmitter3D(v);
    MBTreeSetAlpha(sTriggerCameras[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    if (CamAvgPosArrow != NULL) {
        CopyMat4(gIdentityMatrix, CamAvgPosArrow);
        ((f32 *)CamAvgPosArrow)[12] = v[0];
        ((f32 *)CamAvgPosArrow)[13] = v[1];
        ((f32 *)CamAvgPosArrow)[14] = v[2];
    }
    fn_8006DF34_angles(src, &yaw, &pitch);
    turning = LimitYawPitch(yaw, pitch, cam);

    fn_8006DF34_averageAt(cam, d);
    cam->attention.x += d[0];
    cam->attention.y += d[1];
    cam->attention.z += d[2];
    moved = 0.0 != d[0] || 0.0 != d[1] || 0.0 != d[2];

    inner = gCurLevel->camera;
    if (inner->minrad >= inner->maxrad) {
        cam->dist_current = inner->minrad;
    } else if (num_live_players == 1 && camPerformanceTest == 0) {
        cam->dist_current = inner->minrad * ADJUST_MAX_RAD_1PLAYER;
    } else if (src->dist == 0) {
        cam->dist_current = inner->maxrad * ADJUST_MAX_RAD;
    } else {
        cam->dist_current = src->dist;
    }
    cam->ring_dist[cam->histIndex] =
        CalcDist(&cam->direction, &cam->ring_pos[cam->histIndex], cam->planes, cam->yaw, cam->dist_current);

    total = fn_8006DF34_averageDist(cam);
    cam->distance += total;
    zoomed = 0.0 != total;

    fn_8006DF34_apply(cam);
    return zoomed || turning || moved;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006E51C.c ===== */
#pragma push
#pragma exceptions on

s32 UpdateCam(void) {
    s32 var_r0;

    if (gGameBusy != 0 || gFrameTicks == 0) {
        return 1;
    }
    if (StdCam == NULL) {
        StdCamInit(0);
    }
    if (gGameMode != 0x4010) {
        var_r0 = 1;
    } else {
        if (gScriptedCameraState > 2) {
            gScriptedCameraState = 2;
        }
        write_stage_info(gScriptedCameraState);
        if (gScriptedCameraState == 1) {
            StdCamStartUpdate();
        }
        var_r0 = gScriptedCameraState > 0;
    }
    if (var_r0 != 0) {
        return 1;
    }
    if (StdCamFrozen != 0) {
        StdCamFrozen = 0;
        MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
        MBWindowZoom(StdCam->zoom);
        if (StdCam->aspect > 0.0) {
            MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / StdCam->aspect);
        }
        return 1;
    }
    StdCamUpdate(StdCam);
    return 1;
}
#pragma pop


/* ===== auto/text_8006E654.c ===== */
#pragma push
#pragma exceptions on

/* CalcLookdir is the original two-angle direction helper, preserved
 * as an outlined function by the PS2 and Xbox versions of NEWCAM. */
static inline void CalcLookdir(Vec3* direction, f32 yaw, f32 pitch)
{
    YawVec3(gZAxis, direction, -yaw);
    PitchVec3((f32*)direction, (f32*)direction, -pitch);
}

/* NEWCAM's convergence helper is outlined on PS2/Xbox and inlined
 * into both GC startup paths. Stop after enough stationary updates or 100
 * total attempts, updating the projection matrices after each camera tick. */
#pragma opt_propagation off
static inline void CalcDestination(NcCamera* camera)
{
    s32 result;
    s32 iterations;
    s32 successes;

    iterations = 0;
    successes = 0;

    while (successes < CAM_HIST_SIZE && iterations < 100) {
        result = StdCamUpdate(camera);
        pbUpdateMatricies();
        if (result != 0) {
            successes = 0;
        } else {
            successes++;
        }
        iterations++;
    }
}





#pragma opt_propagation off

/* LimitTranslate is a real NEWCAM helper on PS2/Xbox. Its PDB locals vel
 * and desiredVel are both float[3]; these replace the old caller's 8- and
 * 16-byte unexplained reservations. Preserve the GC signed-byte history
 * cursor and double averaging intermediate. The remaining 40-byte caller
 * reservation is still unrecovered source debt. */
static inline s32 LimitTranslate(NcCamera* cam)
{
    f32 vel[3];
    f32 desiredVel[3];
    f64 inv;
    s32 count, end, idx;
    s8 i;

    count = CAM_HIST_SIZE;
    desiredVel[0] = 0.0f;
    desiredVel[1] = 0.0f;
    desiredVel[2] = 0.0f;
    i = cam->histIndex;
    end = cam->histIndex + count;
    for (; i < end; i++) {
        idx = i % count;
        desiredVel[0] += cam->ring_pos[idx].x - cam->attention.x;
        desiredVel[1] += cam->ring_pos[idx].y - cam->attention.y;
        desiredVel[2] += cam->ring_pos[idx].z - cam->attention.z;
    }
    inv = 1.0 / count;
    vel[0] = desiredVel[0] * inv;
    vel[1] = desiredVel[1] * inv;
    vel[2] = desiredVel[2] * inv;
    cam->attention.x += vel[0];
    cam->attention.y += vel[1];
    cam->attention.z += vel[2];

    return vel[0] != 0.0 || vel[1] != 0.0 || vel[2] != 0.0;
}



#pragma opt_propagation reset



#pragma opt_propagation off

/*
 * StdCamStartUpdate -- scripted-camera-path update (UpdateCam's gGameMode 0x4010
 * sub-state 1).  On the first frame (ZOOM_FRAMES == MAX_ZOOM_FRAMES) it builds a
 * scratch camera at the active transmitter, converges it, and derives the
 * per-frame yaw/pitch/distance/attention rates to walk the live camera over
 * MAX_ZOOM_FRAMES frames; every frame it integrates those rates, re-rings the
 * history, and pushes the result out.  When the countdown expires it
 * re-converges (9 ticks), clears the scripted state, and stops the path.
 * [caller: UpdateCam]
 */
#pragma opt_propagation off
void StdCamStartUpdate(void) {
    NcCamera tmp;
    u8 unused[52];
    f64 d;
    f32 pitch;
    s32 result;
    s32 i;
    NcCamera* cam;

    if (ZOOM_FRAMES == MAX_ZOOM_FRAMES) {
        CamReset(&tmp);
        CamInit(&tmp, (NcMarker*)gStartTransmitter);

        CalcDestination(&tmp);

        if ((d = tmp.yaw - StdCam->yaw) > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->yaw_rate = d / MAX_ZOOM_FRAMES;

        d = tmp.pitch - StdCam->pitch;
        if (d > 3.141592654) {
            d -= 6.283185308;
        } else if (d <= -3.141592654) {
            d = 6.283185308 + d;
        }
        StdCam->pitch_rate = d / MAX_ZOOM_FRAMES;

        StdCam->dist_rate =
            (tmp.distance - StdCam->distance) / MAX_ZOOM_FRAMES;

        StdCam->velocity.x =
            tmp.attention.x - StdCam->attention.x;
        StdCam->velocity.y =
            tmp.attention.y - StdCam->attention.y;
        StdCam->velocity.z =
            tmp.attention.z - StdCam->attention.z;
        StdCam->velocity.x =
            StdCam->velocity.x * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->velocity.y =
            StdCam->velocity.y * (1.0 / MAX_ZOOM_FRAMES);
        StdCam->velocity.z =
            StdCam->velocity.z * (1.0 / MAX_ZOOM_FRAMES);
    }

    d = StdCam->yaw + StdCam->yaw_rate;
    if (d > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->yaw = d;

    d = StdCam->pitch + StdCam->pitch_rate;
    if (d > 3.141592654) {
        d -= 6.283185308;
    } else if (d <= -3.141592654) {
        d = 6.283185308 + d;
    }
    StdCam->pitch = d;

    StdCam->distance += StdCam->dist_rate;
    StdCam->attention.x =
        StdCam->attention.x + StdCam->velocity.x;
    StdCam->attention.y =
        StdCam->attention.y + StdCam->velocity.y;
    StdCam->attention.z =
        StdCam->attention.z + StdCam->velocity.z;

    StdCam->histIndex =
        (StdCam->histIndex + 1) % CAM_HIST_SIZE;
    StdCam->ring_pos[StdCam->histIndex].x =
        StdCam->attention.x;
    StdCam->ring_pos[StdCam->histIndex].y =
        StdCam->attention.y;
    StdCam->ring_pos[StdCam->histIndex].z =
        StdCam->attention.z;
    StdCam->ring_dist[StdCam->histIndex] =
        StdCam->distance;

    cam = StdCam;
    pitch = cam->pitch;
    YawVec3(gZAxis, &cam->direction, -cam->yaw);
    PitchVec3((f32*)&cam->direction, (f32*)&cam->direction, -pitch);
    DoShake(&cam->position, &cam->attention);

    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir((f32*)&cam->direction, cam);

    CopyMat4((f32*)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate((f32*)&cam->position, (f32*)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(
            0.31830988614222805 * (180.0 * cam->zoom),
            1.0 / cam->aspect);
    }

    if ((gControllerButtons & 1) != 0) {
        dbgTextPrintfCell(
            0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
            0.31830988614222805 * (180.0 * cam->yaw),
            0.31830988614222805 * (180.0 * cam->pitch),
            cam->distance, cam->viewdist,
            cam->attention.x, cam->attention.y, cam->attention.z);
    }

    if (ZOOM_FRAMES <= 0) {
        for (i = 0; i < 9; i++) {
            StdCamUpdate(StdCam);
            pbUpdateMatricies();
        }
        result = ZOOM_FRAMES;
        level_intro_state = 0;
        result--;
        ZOOM_FRAMES = result;
        gScriptedCameraState = 0;
    }
    ZOOM_FRAMES--;
}





#define NC_DOT(a, b) \
    ((a)->x * (b)->x + (a)->y * (b)->y + (a)->z * (b)->z)



#undef NC_DOT







#pragma opt_propagation off



#pragma opt_propagation reset









#pragma opt_propagation off



#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_8006EC18.c ===== */
#pragma push
#pragma exceptions on

void CurTransmitterBlink(s32 arg0) {
    u8 buf[0x40];
    NcBlk16 sp;

    sp = sZeroLook;
    if (arg0 != 0) {
        if (CamAvgPosArrow == NULL) {
            CamAvgPosArrow = add_arrow(2, 1, 0, gZAxis, (f32 *)&sp, (f32 *)buf);
            MBTreeSetAlpha(CamAvgPosArrow, 0, 0);
        }
        MBTreeClearFlags(CamAvgPosArrow, 2, 0);
    } else if (CamAvgPosArrow != NULL) {
        MBRemoveNode(CamAvgPosArrow, 1);
        CamAvgPosArrow = NULL;
    }
}
#pragma pop

/* ===== auto/text_8006ECD4.c ===== */
#pragma push
void StdCamReturn(void) {
    f32 t;
    MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->zoom);
    t = StdCam->aspect;
    if (t > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / t);
    }
}
#pragma pop

/* ===== auto/text_8006ED44.c ===== */
#pragma push
/* Functions from 0x8006ED44 to 0x8006ED50, found by decomp-toolkit. */
void StdCamFreeze(void) {
    StdCamFrozen = 1;
}
#pragma pop

/* ===== auto/text_8006ED50.c ===== */
#pragma push
#pragma exceptions on

#define fn_8006ED50_Dot(p, n) ((p)[0] * (n).x + (p)[1] * (n).y + (p)[2] * (n).z)
#define fn_8006ED50_DotV(a, n) ((a).x * (n).x + (a).y * (n).y + (a).z * (n).z)

inline s32 fn_8006ED50_IsType(NcPlayer *p) {
    return p->state == 1 || p->state == 4;
}

inline f32 fn_8006ED50_PlaneDist(f32 *p, NcVec3 *n, f32 bd, f32 inv) {
    return inv * (bd - fn_8006ED50_Dot(p, *n));
}

inline s32 fn_8006ED50_IsActive(NcPlayer *p) {
    s32 ok = 0;
    if (!(p->ncflags & 0x20) && fn_8006ED50_IsType(p)) {
        ok = 1;
    }
    return ok;
}

#pragma optimize_for_size on
f32 CalcDist(Vec3 *a, Vec3 *b, NcPlane *planes, f32 angle, f32 z) {
    f32 best;
    f32 inv;
    f32 bd;
    f32 c;
    f32 t;
    f32 u;
    f32 *hi;
    f32 *lo;
    NcPlayer *e;
    s32 i;
    s32 j;

    CalcFrustrumNormals(a, b, planes, angle);
    if (gCurLevel->camera->minrad == gCurLevel->camera->maxrad) {
        return gCurLevel->camera->minrad;
    }
    if (num_live_players == 1) {
        if (camPerformanceTest != 0) {
            return z + MAX_ZOOM_ADJUST;
        }
        return gCurLevel->camera->minrad;
    }
    best = 0.0f;
    for (i = 0; i < 4; i++) {
        inv = 1.0f / fn_8006ED50_DotV(*a, planes[i].normal);
        bd = fn_8006ED50_DotV(*b, planes[i].normal);
        for (j = 0; j < 4; j++) {
            e = &gPlayers[j];
            if (fn_8006ED50_IsActive(e)) {
                hi = e->campos;
                lo = e->pos;
                t = fn_8006ED50_PlaneDist(hi, &planes[i].normal, bd, inv);
                t = best > t ? best : t;
                u = inv * (bd - fn_8006ED50_Dot(lo, planes[i].normal));
                t = t > u ? t : u;
                best = t;
            }
        }
    }
    if (gCurLevel == NULL || gCurLevel->camera == NULL) {
        FatalError("level_data or level_data->camera NULL", 0x800000);
    }
    c = gCurLevel->camera->minrad;
    if (best <= c - ZOOM_ADJUST && c < z) {
        return c;
    }
    if (best <= z - ZOOM_ADJUST) {
        return best + ZOOM_ADJUST;
    }
    if (best <= z - MAX_ZOOM_ADJUST) {
        return z;
    }
    return best + MAX_ZOOM_ADJUST;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006EF98.c ===== */
#pragma push
#pragma optimize_for_size on
void CalcFrustrumNormals(Vec3 *pos, Vec3 *unused, NcPlane *out, f32 angle) {
    Vec3 v;
    Vec3 c;
    Vec3 a;
    Vec3 b;
    Vec3 d;
    Vec3 e;
    f32 sx, sy;

    YawVec3(gNegXAxis, &v, -angle);
    c.x = pos->y * v.z - pos->z * v.y;
    c.y = pos->z * v.x - pos->x * v.z;
    c.z = pos->x * v.y - pos->y * v.x;
    sx = tan(gMBCurWindow->ang / 2.0);
    sy = tan(gMBCurWindow->hang / 2.0);
    v.x *= sx;
    v.y *= sx;
    v.z *= sx;
    c.x *= sy;
    c.y *= sy;
    c.z *= sy;

    a.x = pos->x + v.x;
    a.y = pos->y + v.y;
    a.z = pos->z + v.z;
    a.x += c.x;
    a.y += c.y;
    a.z += c.z;
    b.x = pos->x - v.x;
    b.y = pos->y - v.y;
    b.z = pos->z - v.z;
    b.x += c.x;
    b.y += c.y;
    b.z += c.z;
    d.x = pos->x + v.x;
    d.y = pos->y + v.y;
    d.z = pos->z + v.z;
    d.x -= c.x;
    d.y -= c.y;
    d.z -= c.z;
    e.x = pos->x - v.x;
    e.y = pos->y - v.y;
    e.z = pos->z - v.z;
    e.x -= c.x;
    e.y -= c.y;
    e.z -= c.z;

    out[0].normal.x = b.y * a.z - b.z * a.y;
    out[0].normal.y = b.z * a.x - b.x * a.z;
    out[0].normal.z = b.x * a.y - b.y * a.x;
    out[1].normal.x = a.y * d.z - a.z * d.y;
    out[1].normal.y = a.z * d.x - a.x * d.z;
    out[1].normal.z = a.x * d.y - a.y * d.x;
    out[2].normal.x = e.y * b.z - e.z * b.y;
    out[2].normal.y = e.z * b.x - e.x * b.z;
    out[2].normal.z = e.x * b.y - e.y * b.x;
    out[3].normal.x = d.y * e.z - d.z * e.y;
    out[3].normal.y = d.z * e.x - d.x * e.z;
    out[3].normal.z = d.x * e.y - d.y * e.x;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006F16C.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on

static inline void fn_8006F16C_angles(NcMarker *src, f32 *yaw, f32 *pitch) {
    f64 a;
    f32 lim;

    if (src != NULL) {
        a = src->yaw;
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        *yaw = a;
    } else {
        *yaw = 0.0f;
    }
    if (src != NULL) {
        *pitch = -src->pitch;
    } else {
        *pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        *pitch = *pitch < lim ? *pitch : lim;
    }
}

static inline void fn_8006F16C_setdir(f32 yaw, Vec3 *dir, f32 pitch) {
    YawVec3(gZAxis, dir, -yaw);
    PitchVec3((f32 *)dir, (f32 *)dir, -pitch);
}

static inline void fn_8006F16C_update(void) {
    MBCameraUpdate(&StdCam->position.x, (f32 *)StdCam);
    MBWindowZoom(StdCam->zoom);
    if (StdCam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * StdCam->zoom), 1.0 / StdCam->aspect);
    }
}

static inline void fn_8006F16C_settle(NcCamera *cam) {
    s32 i;
    s32 n;
    s32 r;

    i = 0;
    n = 0;
    while (n < CAM_HIST_SIZE && i < 100) {
        r = StdCamUpdate(cam);
        pbUpdateMatricies();
        if (r != 0) {
            n = 0;
        } else {
            n++;
        }
        i++;
    }
}

void StdCamInit(s32 arg0) {
    f32 v[5];
    NcMarker *src;

    StdCam = &StdCamera;
    if (arg0 != 0) {
        CamReset(StdCam);
        CamGetPlayerAvgPos(v, 2);
        src = GetTransmitter3D(v);
        fn_8006F16C_angles(src, &StdCam->yaw, &StdCam->pitch);
        fn_8006F16C_setdir(StdCam->yaw, &StdCam->direction, StdCam->pitch);
        StdCam->attention.x = v[0];
        StdCam->attention.y = v[1];
        StdCam->attention.z = v[2];
        StdCam->distance = gCurLevel->camera->minrad;
        StdCam->dist_current = gCurLevel->camera->maxrad;
        StdCam->position.x = StdCam->direction.x * -StdCam->distance + StdCam->attention.x;
        StdCam->position.y = StdCam->direction.y * -StdCam->distance + StdCam->attention.y;
        StdCam->position.z = StdCam->direction.z * -StdCam->distance + StdCam->attention.z;
        CamLookInDir(&StdCam->direction.x, StdCam);
        fn_8006F16C_update();
        pbUpdateMatricies();
        fn_8006F16C_settle(StdCam);
    } else {
        CamReset(StdCam);
        CamInit(StdCam, (NcMarker *)gStartTransmitter);
    }
}
#pragma pop

/* ===== auto/text_8006F418.c ===== */
#pragma push
#pragma exceptions on

static inline f32 sqrtf(f32 x) {
    static const f64 _half = .5;
    static const f64 _three = 3.0;
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        guess = _half * guess * (_three - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

#pragma optimize_for_size on
void CamInit(NcCamera *cam, NcMarker *src) {
    f32 yaw;
    f32 pitch;
    f32 v[10];
    f32 dx, dy, dz;
    f32 lim;
    camera_data *inner;

    if (src != NULL) {
        f64 a = src->yaw;
        a -= 3.141592654;
        if (a > 3.141592654) {
            a -= 6.283185308;
        } else if (a <= -3.141592654) {
            a = 6.283185308 + a;
        }
        yaw = a;
    } else {
        yaw = 0.0f;
    }
    if (src != NULL) {
        pitch = -src->pitch;
    } else {
        pitch = 0.0f;
    }
    if (num_live_players > 1) {
        lim = -gCurLevel->camera->minpitch;
        pitch = pitch < lim ? pitch : lim;
    }
    YawVec3(gZAxis, &cam->direction, -yaw);
    PitchVec3(&cam->direction.x, &cam->direction.x, -pitch);
    cam->yaw = yaw;
    cam->pitch = pitch;
    if (src != NULL) {
        cam->position.x = src->x;
        cam->position.y = src->y;
        cam->position.z = src->z;
    }
    inner = gCurLevel->camera;
    cam->dist_current = inner->maxrad;
    CamLookInDir(&cam->direction.x, cam);
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    CamGetPlayerAvgPos(v, 4);
    dx = cam->position.x - v[0];
    dy = cam->position.y - v[1];
    dz = cam->position.z - v[2];
    cam->distance = sqrtf(dx * dx + dy * dy + dz * dz);
    cam->attention.x = cam->direction.x * cam->distance + cam->position.x;
    cam->attention.y = cam->direction.y * cam->distance + cam->position.y;
    cam->attention.z = cam->direction.z * cam->distance + cam->position.z;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006F678.c ===== */
#pragma push
/* Functions from 0x8006F678 to 0x8006F8F0, found by decomp-toolkit. */
#pragma optimize_for_size on
f32 GetPlayerAvgPos(f32 *out, f32 *outMin, f32 *outMax, s32 mode) {
    f32 count;
    f32 min[3];
    f32 max[3];
    s32 i;
    s32 j;
    f32 *pos;

    out[2] = out[1] = out[0] = count = 0.0f;
    max[0] = -1e20f;
    max[1] = -1e20f;
    max[2] = -1e20f;
    min[0] = 1e20f;
    min[1] = 1e20f;
    min[2] = 1e20f;
    for (i = 0; i < 4; i++) {
        if (gPlayers[i].state == 1) {
            if (gPlayers[i].ncflags & 0x20) {
                pos = gPlayers[i].altpos;
            } else {
                pos = gPlayers[i].campos;
            }
            if (mode == 0) {
                out[0] = pos[0] + out[0];
                out[1] = pos[1] + out[1];
                out[2] = pos[2] + out[2];
            } else {
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < pos[j] ? min[j] : pos[j];
                    max[j] = max[j] > pos[j] ? max[j] : pos[j];
                }
            }
            count += 1.0;
        }
    }
    if (0.0 == count) {
        out[0] = gDefaultPlayerPosition[0];
        out[1] = gDefaultPlayerPosition[1];
        out[2] = gDefaultPlayerPosition[2];
    } else {
        count = 1.0 / count;
        if (mode == 0) {
            out[0] *= count;
            out[1] *= count;
            out[2] *= count;
        } else {
            for (j = 0; j < 3; j++) {
                out[j] = 0.5 * (min[j] + max[j]);
            }
        }
    }
    if (outMin != NULL) {
        outMin[0] = min[0];
        outMin[1] = min[1];
        outMin[2] = min[2];
    }
    if (outMax != NULL) {
        outMax[0] = max[0];
        outMax[1] = max[1];
        outMax[2] = max[2];
    }
    if (mode == 2 && gCurLevel != NULL && gCurLevel->camera != NULL) {
        for (j = 0; j < 3; j++) {
            out[j] = out[j] < gCurLevel->camera->min[j] ? gCurLevel->camera->min[j]
                   : (out[j] > gCurLevel->camera->max[j] ? gCurLevel->camera->max[j] : out[j]);
        }
    }
    return count;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006F8F0.c ===== */
#pragma push
#pragma exceptions on

inline s32 fn_8006F8F0_IsType(s32 t) {
    s32 r = 1;
    if (t != 1 && t != 4) {
        r = 0;
    }
    return r;
}

inline s32 fn_8006F8F0_IsActive(NcPlayer *e) {
    s32 ok = 0;
    if (!(e->ncflags & 0x20) && fn_8006F8F0_IsType(e->state)) {
        ok = 1;
    }
    return ok;
}

inline s32 fn_8006F8F0_IsPlayerActive(s32 i) {
    return fn_8006F8F0_IsActive(&gPlayers[i]);
}

#pragma optimize_for_size on
s32 CamGetPlayerAvgPos(f32 *out, s32 flags) {
    f32 mid[4];
    f32 min[4];
    f32 max[4];
    f32 a[4];
    f32 b[4];
    NcPlayer *e;
    s32 i;
    s32 count;
    s32 j;

    count = 0;
    max[0] = -1e20f;
    min[0] = 1e20f;
    max[1] = -1e20f;
    min[1] = 1e20f;
    max[2] = -1e20f;
    min[2] = 1e20f;
    for (i = 0; i < 4; i++) {
        e = &gPlayers[i];
        if (fn_8006F8F0_IsPlayerActive(i)) {
            count++;
            if (flags & 2) {
                if (flags & 1) {
                    MBWorldToScreen((Vec3 *)a, (Vec3 *)e->pos);
                } else {
                    a[0] = e->pos[0];
                    a[1] = e->pos[1];
                    a[2] = e->pos[2];
                }
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < a[j] ? min[j] : a[j];
                    max[j] = max[j] > a[j] ? max[j] : a[j];
                }
            }
            if (flags & 4) {
                if (flags & 1) {
                    MBWorldToScreen((Vec3 *)b, (Vec3 *)e->campos);
                } else {
                    b[0] = e->campos[0];
                    b[1] = e->campos[1];
                    b[2] = e->campos[2];
                }
                for (j = 0; j < 3; j++) {
                    min[j] = min[j] < b[j] ? min[j] : b[j];
                    max[j] = max[j] > b[j] ? max[j] : b[j];
                }
            }
        }
    }
    for (j = 0; j < 3; j++) {
        mid[j] = 0.5 * (min[j] + max[j]);
    }
    if (flags & 1) {
        MBWorldToScreen3D((Vec3 *)out, (Vec3 *)mid);
    } else {
        out[0] = mid[0];
        out[1] = mid[1];
        out[2] = mid[2];
    }
    for (j = 0; j < 3; j++) {
        out[j] = out[j] < gCurLevel->camera->min[j] ? gCurLevel->camera->min[j]
               : (out[j] > gCurLevel->camera->max[j] ? gCurLevel->camera->max[j] : out[j]);
    }
    return count > 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006FBAC.c ===== */
#pragma push
#pragma exceptions on

static inline f32 EntDist(f32 *pos, NcMarker *e) {
    f32 dx = pos[0] - e->x;
    f32 dz = pos[2] - e->z;
    f32 dist = fqdist(dx, dz);

    return dist;
}

#pragma optimize_for_size on
NcMarker *GetTransmitter(f32 *pos) {
    s32 i;
    s32 best = -1;
    f32 bestDist = 0.0f;
    if (sNumTriggerCameras <= 0) return NULL;
    for (i = 0; i < sNumTriggerCameras; i++) {
        if (sTriggerCameras[i].attract == 0 && i != CurTransmitter) {
            f32 d = EntDist(pos, &sTriggerCameras[i]);
            if (best < 0 || d < bestDist) {
                bestDist = d;
                best = i;
            }
        }
    }
    if (CurTransmitter < 0) {
        CurTransmitter = best;
    } else {
        if (bestDist <= 0.667 * EntDist(pos, &sTriggerCameras[CurTransmitter])) {
            CurTransmitter = best;
        }
    }
    return &sTriggerCameras[CurTransmitter];
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8006FCDC.c ===== */
#pragma push
#pragma exceptions on

static inline f32 EntDistSq(f32 *p, NcMarker *e) {
    f32 dx = p[0] - e->x;
    f32 dy = p[1] - e->y;
    f32 dz = p[2] - e->z;
    return dx * dx + dy * dy + dz * dz;
}


#pragma push
#pragma optimize_for_size on
NcMarker *GetTransmitter3D(f32 *p) {
    f32 dx, dy, dz;
    s32 best = -1;
    f32 bestd = 0.0f;
    s32 cur;
    s32 i;
    if (sNumTriggerCameras <= 0) {
        return NULL;
    }
    cur = Cur3DTransmitter;
    for (i = 0; i < sNumTriggerCameras; i++) {
        if (sTriggerCameras[i].attract == 0 && i != cur) {
            f32 d = EntDistSq(p, &sTriggerCameras[i]);
            if (best < 0 || d < bestd) {
                bestd = d;
                best = i;
            }
        }
    }
    if (cur < 0) {
        Cur3DTransmitter = best;
    } else {
        NcMarker *c = &sTriggerCameras[cur];
        dx = p[0] - c->x;
        dy = p[1] - c->y;
        dz = p[2] - c->z;
        if (bestd <= 0.4444444444444444 * (dx * dx + dy * dy + dz * dz)) {
            MBTreeSetAlpha(c->node, 100, 0);
            Cur3DTransmitter = best;
        }
    }
    return &sTriggerCameras[Cur3DTransmitter];
}
#pragma pop
#pragma pop

/* ===== auto/text_8006FE30.c ===== */
#pragma push
#pragma exceptions on

void DebugCamExtract(void) {
    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    CopyMat3(gMBCurWindow->cam.mat, (f32 *)DebugCam);
    DebugCam->position.x = gMBCurWindow->cam.pos[0];
    DebugCam->position.y = gMBCurWindow->cam.pos[1];
    DebugCam->position.z = gMBCurWindow->cam.pos[2];
    DebugCam->direction.x = ((f32 *)DebugCam)[8];
    DebugCam->direction.y = ((f32 *)DebugCam)[9];
    DebugCam->direction.z = ((f32 *)DebugCam)[10];
    DebugCam->attention.x = DebugCam->position.x;
    DebugCam->attention.y = DebugCam->position.y;
    DebugCam->attention.z = DebugCam->position.z;
    DebugCam->distance = 0.0f;
    GetYawPitch(&DebugCam->direction.x, &DebugCam->yaw, &DebugCam->pitch);
}
#pragma pop

/* ===== auto/text_8006FF1C.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
s32 DebugCamUpdate(void) {
    NcCamera *cam;
    f32 pitch;

    if (newcam_inited == 0) {
        DebugCam = &DebugCamera;
        CamReset(DebugCam);
        newcam_inited = 1;
    }
    MBTreeSetAlpha(sTriggerCameras[Cur3DTransmitter].node, curTransAlpha, 0);
    curTransAlpha += 8;
    DebugCamControlInputs();
    pitch = (cam = DebugCam)->pitch;
    YawVec3(gZAxis, &cam->direction, -cam->yaw);
    PitchVec3(&cam->direction.x, &cam->direction.x, -pitch);
    DoShake(&cam->position, &cam->attention);
    cam->position.x = cam->direction.x * -cam->distance + cam->attention.x;
    cam->position.y = cam->direction.y * -cam->distance + cam->attention.y;
    cam->position.z = cam->direction.z * -cam->distance + cam->attention.z;
    CamLookInDir(&cam->direction.x, cam);
    CopyMat4((f32 *)cam, &gCameras[0].mat[0][0]);
    gCameras[0].wpos[0] = cam->position.x;
    gCameras[0].wpos[1] = cam->position.y;
    gCameras[0].wpos[2] = cam->position.z;
    gCameras[0].attn[0] = cam->attention.x;
    gCameras[0].attn[1] = cam->attention.y;
    gCameras[0].attn[2] = cam->attention.z;
    MBCameraUpdate(&cam->position.x, (f32 *)cam);
    MBWindowZoom(cam->zoom);
    if (cam->aspect > 0.0) {
        MBWindowProjection(0.31830988614222805 * (180.0 * cam->zoom), 1.0 / cam->aspect);
    }
    if (gControllerButtons & 1) {
        dbgTextPrintfCell(0xFFFF00, 1, 0x20, "CAM Y:%.0f P:%.0f D:%.2f(%.2f)  ATN:%.1f %.1f %.1f  ",
                    0.31830988614222805 * (180.0 * cam->yaw),
                    0.31830988614222805 * (180.0 * cam->pitch),
                    cam->distance, cam->viewdist, cam->attention.x, cam->attention.y, cam->attention.z);
    }
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80070144.c ===== */
#pragma push
/* Functions from 0x80070144 to 0x80070340, found by decomp-toolkit. */

static inline f64 wrapAngle(f64 a) {
    if (a > 3.141592654) {
        return a - 6.283185308;
    } else if (a <= -3.141592654) {
        return 6.283185308 + a;
    }
    return a;
}

s32 LimitYawPitch(f32 farg0, f32 farg1, NcCamera *arg0) {
    f32 step;

    if (ADJUST_SPF != 0) {
        if (gClockFrameStep <= 0.0) {
            step = 1.0f;
        } else {
            step = 30.0 * gClockFrameStep;
        }
    } else {
        step = 1.0f;
    }
    if (Cur3DTransmitter != arg0->lastTransmitter) {
        arg0->lastTransmitter = Cur3DTransmitter;
        arg0->yaw_rate = wrapAngle(farg0 - arg0->yaw) / CAM_ROT_FRAMES;
        arg0->pitch_rate = wrapAngle(farg1 - arg0->pitch) / CAM_ROT_FRAMES;
        arg0->frameCount = 0.0f;
    }
    if (arg0->frameCount < (f32)CAM_ROT_FRAMES) {
        arg0->yaw = wrapAngle(arg0->yaw_rate * step + arg0->yaw);
        arg0->pitch = wrapAngle(arg0->pitch_rate * step + arg0->pitch);
    } else {
        return 0;
    }
    arg0->frameCount += step;
    return 1;
}
#pragma pop

/* ===== auto/text_80070340.c ===== */
#pragma push
#pragma optimize_for_size on
void CamLookInDir(f32 *dir, NcCamera *camera) {
    Vec3 *right = (Vec3 *)camera;
    Vec3 *up = (Vec3 *)((f32 *)camera + 4);
    Vec3 *fwd = (Vec3 *)((f32 *)camera + 8);

    fwd->x = dir[0];
    fwd->y = dir[1];
    fwd->z = dir[2];
    if (SlowNormalVector((f32 *)fwd) < 0.001) {
        CopyMat3(gIdentityMatrix, (f32 *)camera);
        return;
    }
    if (fwd->x * fwd->x + fwd->z * fwd->z < 0.0001) {
        if (fwd->y > 0.0f) {
            up->x = gZAxis[0];
            up->y = gZAxis[1];
            up->z = gZAxis[2];
        } else {
            up->x = gNegZAxis[0];
            up->y = gNegZAxis[1];
            up->z = gNegZAxis[2];
        }
    } else {
        up->x = gYAxis[0];
        up->y = gYAxis[1];
        up->z = gYAxis[2];
    }
    right->x = up->y * fwd->z - up->z * fwd->y;
    right->y = up->z * fwd->x - up->x * fwd->z;
    right->z = up->x * fwd->y - up->y * fwd->x;
    SlowNormalVector((f32 *)right);
    up->x = fwd->y * right->z - fwd->z * right->y;
    up->y = fwd->z * right->x - fwd->x * right->z;
    up->z = fwd->x * right->y - fwd->y * right->x;
}
#pragma pop

/* ===== auto/text_800704EC.c ===== */
#pragma push
#pragma optimize_for_size on
void DebugCamControlInputs(void) {
    f32 t;
    f32 s0, c0, s1, c1;
    f32 move[4]; /* unused, but the original frame has room for them */
    f32 rot[4];

    t = (gClockFrameStep > 0.0333) ? gClockFrameStep : 0.0333;
    s0 = cos(DebugCam->yaw);
    c0 = sin(DebugCam->yaw);
    s1 = cos(DebugCam->pitch);
    c1 = sin(DebugCam->pitch);
    if (debugcam_mode != 0) {
        if (debugcam_levels & 0x40000) {
            CamReset(DebugCam);
        }
        if (debugcam_levels == oldlevels) {
            spfmul += 0.05;
        } else {
            spfmul = 0.5f;
        }
        oldlevels = debugcam_levels;
        t *= spfmul;
        if (debugcam_levels & 0xC) {
            DebugCam->yaw += 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x3) {
            DebugCam->yaw -= 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0xC0) {
            DebugCam->pitch += 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x30) {
            DebugCam->pitch -= 0.3490658504444445 * t;
        }
        if (debugcam_levels & 0x4000000) {
            DebugCam->attention.x -= 10.0 * s0 * t;
            DebugCam->attention.z += 10.0 * c0 * t;
        }
        if (debugcam_levels & 0x1000000) {
            DebugCam->attention.x += 10.0 * s0 * t;
            DebugCam->attention.z -= 10.0 * c0 * t;
        }
        if (debugcam_levels & 0x8000000) {
            DebugCam->attention.x += 10.0 * c0 * t;
            DebugCam->attention.y += 10.0 * c1 * t;
            DebugCam->attention.z += 10.0 * s0 * t;
        }
        if (debugcam_levels & 0x2000000) {
            DebugCam->attention.x -= 10.0 * c0 * t;
            DebugCam->attention.y -= 10.0 * c1 * t;
            DebugCam->attention.z -= 10.0 * s0 * t;
        }
        if (debugcam_levels & 0x400000) {
            DebugCam->attention.x -= t * (10.0 * c0 * c1);
            DebugCam->attention.y += 10.0 * s1 * t;
            DebugCam->attention.z -= t * (10.0 * s0 * c1);
        }
        if (debugcam_levels & 0x800000) {
            DebugCam->attention.x += t * (10.0 * c0 * c1);
            DebugCam->attention.y -= 10.0 * s1 * t;
            DebugCam->attention.z += t * (10.0 * s0 * c1);
        }
        if (debugcam_levels & 0x100000) {
            DebugCam->zoom += 1.0 * t;
        }
        if (debugcam_levels & 0x200000) {
            DebugCam->zoom -= 1.0 * t;
        }
        DebugCam->attn_prev.x = DebugCam->attention.x;
        DebugCam->attn_prev.y = DebugCam->attention.y;
        DebugCam->attn_prev.z = DebugCam->attention.z;
        DebugCam->yaw = wrapAngle(DebugCam->yaw);
        DebugCam->pitch = wrapAngle(DebugCam->pitch);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80070930.c ===== */
#pragma push
#pragma exceptions on

void DebugCamInit(void) {
    DebugCam = &DebugCamera;
    CamReset(DebugCam);
    newcam_inited = 1;
}
#pragma pop

/* ===== auto/text_80070968.c ===== */
#pragma push
/* Functions from 0x80070968 to 0x80070A60, found by decomp-toolkit. */

#pragma optimize_for_size on
void CamReset(NcCamera *p) {
    s32 i;
    f32 zero;

    p->yaw = 3.1415927f;
    zero = 0.0f;
    p->yaw_rate = zero;
    p->pitch = zero;
    p->pitch_rate = zero;
    p->distance = zero;
    p->dist_rate = zero;
    p->direction.x = zero;
    p->direction.y = zero;
    p->direction.z = zero;
    p->attention.x = zero;
    p->attention.y = zero;
    p->attention.z = zero;
    p->velocity.x = zero;
    p->velocity.y = zero;
    p->velocity.z = zero;
    p->attn_vel_dir_vel.x = zero;
    p->attn_vel_dir_vel.y = zero;
    p->attn_vel_dir_vel.z = zero;
    p->planes[0].normal.x = zero;
    p->planes[0].normal.y = zero;
    p->planes[0].normal.z = zero;
    p->planes[1].normal.x = zero;
    p->planes[1].normal.y = zero;
    p->planes[1].normal.z = zero;
    p->planes[2].normal.x = zero;
    p->planes[2].normal.y = zero;
    p->planes[2].normal.z = zero;
    p->planes[3].normal.x = zero;
    p->planes[3].normal.y = zero;
    p->planes[3].normal.z = zero;
    for (i = 0; i < 9; i++) {
        p->ring_pos[i].x = zero;
        p->ring_pos[i].y = zero;
        p->ring_pos[i].z = zero;
        p->ring_dist[i] = zero;
    }
    p->histIndex = 0;
    zero = 0.0f;
    p->attn_dist = zero;
    p->attn_dist_vel = zero;
    p->viewdist = zero;
    p->zoom = 1.0471976f;
    p->aspect = zero;
    StdCamFrozen = 0;
    ZOOM_FRAMES = MAX_ZOOM_FRAMES;
    p->lastTransmitter = -1;
    p->frameCount = zero;
    CamAvgPosArrow = NULL;
}
#pragma pop
