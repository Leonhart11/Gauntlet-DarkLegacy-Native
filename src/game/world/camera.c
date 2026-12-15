/* game/world/camera.c: 0x80022734-0x8002efe8, merged from 47 single-function units.
 *
 * Built with cflags_demo (-O4, -Cpp_exceptions on, -str reuse,readonly): the flag set the sabishii-derived
 * units already needed.  Compiling the whole TU with it (instead of the default -O4,p of the old
 * per-function units) is what makes 43 of the 48 functions byte-identical.
 *
 * Shared declarations (headers, gCameraState/gCameras/sTriggerCameras and the prototypes) come first; each
 * old unit follows as a push/pop section.  Per-unit partial struct "views" of gCameras/gPlayers/gCameraState
 * are kept as macros (`gCameras_<unit>`, ...) where they were needed to keep the original code shape.
 * Status: Matching (48 of 48 functions)
 */
#include "common.h"

/* ---- from game/ml_text.h ---- */
#ifndef GAME_ML_TEXT_H
#define GAME_ML_TEXT_H

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */

/* ML_TEXT entry points. Existing GC exports are retained until a coordinated
 * rename; in particular the color setter returns the previous signed color. */
void dbgTextInit(void);
void dbgTextPrintfCell(s32 color, s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfCol(s32 x, s32 line, const char* fmt, ...);
void dbgTextPrintfPx(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechofc(s32 color, s32 x, s32 line, const char* fmt, ...);
void xyechof(s32 x, s32 line, const char* fmt, ...);
s32 text_set_color(s32 color);
void text_clear(void);

#endif

/* ---- end game/ml_text.h ---- */
/* camera.c -- head of CAMERA.OBJ (game camera system), NonMatching.
 *
 * Function names recovered from shell3D.pdb (CAMERA.OBJ) where anchored by a
 * string or an unambiguous call signature, otherwise clear behavioral names
 * derived from the target asm (call-graph + string + data cross-reference).
 * CAMERA is a large, function-order-scrambled TU (the GC compiler did not emit
 * these in Xbox source order); this file covers only the head window
 * .text 0x80022734 .. 0x8002951C.  The remaining CAMERA functions
 * (0x8002951C onward, up to ~0x80031Exx) are still auto-split.
 *
 * Because this Object is registered NonMatching, the final DOL links the
 * ORIGINAL extracted bytes for this range; the C below is faithful
 * reconstruction for documentation / objdiff and does not need to byte-match.
 *
 * Window map (see config/GUNE5D/symbols.txt):
 *   0x80022734 get_screen_pos           world pos -> INT screen x,y            [global]  BODY
 *   0x80022794 get_actual_screen_pos_inline    per-camera projection -> FLOAT x,y     [global]  BODY
 *   0x80022824 LookInDirection          build camera basis from a look vector  [global]  giant, doc-only
 *   0x800229D0 do_camera                top-level per-frame camera update       [global]  BODY
 *   0x80022DAC camera_init_for_gamemode setup driven by game-mode g_800229D0    (local)   giant, doc-only
 *   0x800231D4 camera_run_mode          camera-mode state machine (2 jumptables)(local)   BODY
 *   0x80023ED0 camera_mode_follow       largest mode handler (MB blit, project) (local)   BODY
 *   0x80024F30 camera_mode_target       atan2 aiming toward a target            (local)   BODY
 *   0x80025640 debug_camera_pos         object-type + position debug overlay    (local)   BODY
 *   0x80025CEC camera_debug_supervisor  largest fn; drives debug_camera_pos      (local)   BODY
 *   0x80026CA4 camera_request_change    small request/priority latch            (local)   BODY
 *   0x80026CF0 camera_mode_level        per-level scripted camera               (local)   giant, doc-only
 *   0x80027608 DoShake                  apply active shake offset to a position [global]  BODY
 *   0x80027838 ShakeCamera              trigger a shake (priority-gated)        [global]  BODY
 *   0x80027870 camera_orbit_update      orbit helper (-> camera_collide_step)   (local)   doc-only
 *   0x80027CA4 camera_collide_step      collision step (PointLineColl)           (local)   doc-only
 *   0x80028394 camera_mode_spin         sin/cos mode (-> camera_approach_yaw)   (local)   doc-only
 *   0x80028560 camera_approach_yaw      rate-limit a cam yaw toward a target    (local)   BODY
 *   0x80028670 camera_mode_orbit        sin/cos orbit mode (-> camera_lerp_yaw) (local)   doc-only
 *   0x80028938 camera_lerp_yaw          rate-limit one angle toward another     (local)   BODY
 *   0x80028A74 camera_mode_dest         scripted move-to ("DEST P=%d, Y=%4.1f") (local)   BODY
 *
 * Data globals in the 0x80344xxx range (shake/state) are SHARED with other
 * TUs (attract.c, sndfx.c, auxscreen.c, ...) and are left under their existing
 * names; only the shake_* set carries confident PDB names.
 */

/* types.h: already included above */
/* ---- from game/options.h ---- */
#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H

/* types.h: already included above */

/* Debug/game option words (Xbox shell3D.pdb struct OPTIONS, type 0x3f45,
 * size 0x30; the Xbox global is `Options`). The GameCube object is
 * gGameOptions (.bss 0x80257590, 0x30 bytes). */
typedef struct OPTIONS {
    /* 0x00 */ s32 no_damage;
    /* 0x04 */ s32 unlimited;
    /* 0x08 */ s32 gen_active;
    /* 0x0C */ s32 players;
    /* 0x10 */ s32 items;
    /* 0x14 */ s32 showcam;
    /* 0x18 */ s32 fly;
    /* 0x1C */ s32 showfps;
    /* 0x20 */ s32 showpos;
    /* 0x24 */ s32 startwave;
    /* 0x28 */ s32 testai;
    /* 0x2C */ s32 skip;
} OPTIONS;

extern OPTIONS gGameOptions;

#endif

/* ---- end game/options.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H

/* types.h: already included above */

/* Per-player assembled control state (Xbox shell3D.pdb struct PLAYERCONTROL,
 * type 0x6187, size 0x3C; every offset is verified by controls.c's own
 * accesses on the GameCube). The four records are `PlayerControl`. */
typedef struct PLAYERCONTROL {
    /* 0x00 */ u32 inactive;     /* clear/hold-off countdown */
    /* 0x04 */ s32 levels;       /* held buttons */
    /* 0x08 */ s32 edges;        /* new presses (new_* family reads) */
    /* 0x0C */ s32 repedges;     /* auto-repeat edges */
    /* 0x10 */ s32 specialdelay; /* special-move cooldown */
    /* 0x14 */ s32 special;      /* CheckSpecials result this frame */
    /* 0x18 */ s32 lastspecial;  /* last special id */
    /* 0x1C */ f32 joyang;       /* analog stick state */
    /* 0x20 */ f32 joymag;
    /* 0x24 */ f32 fireang;
    /* 0x28 */ f32 firemag;
    /* 0x2C */ s32 scheme;       /* enum CTRL_SCHEME: control scheme (SpecialData row) */
    /* 0x30 */ s32 rumble;       /* abHasActuator */
    /* 0x34 */ s32 autoaim;
    /* 0x38 */ s32 autoattack;
} PLAYERCONTROL;

extern PLAYERCONTROL PlayerControl[4];

#endif

/* ---- end game/controls.h ---- */
/* ---- from game/camera.h ---- */
#ifndef GAME_CAMERA_H
#define GAME_CAMERA_H

/* types.h: already included above */

/*
 * Camera -- game camera / view descriptor.
 *
 * Source of field names + offsets: shell3D.pdb "struct CAMERA" (Id=2249,
 * Size=0x18c), see research/xbox_symbols/misc.h.  The GameCube (GUNE5D) port
 * kept the layout byte-identical: the global camera array
 *
 *     CAMERA gCameras[6];   // @0x8023F8D0, stride 0x18C (already named)
 *
 * has a 0x18C element stride, matching the Xbox struct size exactly.
 *
 * GC offsets verified against camera.c (CAMERA.OBJ) target disassembly:
 *   get_actual_screen_pos_inline: mulli r_,r_,396 (0x18C stride) + cam+4 -> mat
 *   field loads/stores on &gCameras[i]:
 *     0x04 mat   0x64 wpos  0xA4 pyr  0xC4 radius  0xC8 trans_mode
 *     0xD0 mode  0xE0 num1  0xE4 num2 0xE8 num3    0xEC c_mode
 *     0xF4 camobj (OBJGRP*)  0xF8 a_mode  0x100 pn 0x118 attnobj (OBJGRP*)
 *     0x12C attn 0x14C delta 0x16C attn_dest_no_offset
 *   Every offset < 0x18C matches the Xbox layout; no GC deltas found.
 *
 * The struct is naturally 4-byte packed to exactly 0x18C -- no padding needed.
 */

struct OBJGRP; /* forward decl -- game object group (defined elsewhere) */

/* Camera control mode (shell3D.pdb enum CAM_MODE). */
typedef enum CAM_MODE {
    CAM_OFF     = 0,
    CAM_FREE    = 1,
    CAM_LOCK    = 2,
    CAM_GAME    = 3,
    CAM_OBJEYE  = 4,
    CAM_VECDIST = 5,
    CAM_POINT   = 6,
    CAM_DRAGON  = 7,
    CAM_CHIMERA = 8,
    CAM_DJINN   = 9,
    CAM_DRIDER  = 10,
    CAM_DEMON   = 11,
    CAM_BOSS    = 12
} CAM_MODE;

/* Attention / look-at target mode (shell3D.pdb enum ATN_MODE). */
typedef enum ATN_MODE {
    ATN_FREE      = 0,
    ATN_LOCK      = 1,
    ATN_TARGET    = 2,
    ATN_OBJECT    = 3,
    ATN_POINT     = 4,
    ATN_PLAYER    = 5,
    ATN_ENEMY     = 6,
    ATN_ITEM      = 7,
    ATN_MILESTONE = 8,
    ATN_LOOKOUT   = 9,
    ATN_CAMERA    = 10
} ATN_MODE;

typedef struct Camera {
    /* 0x000 */ s32              state;         /* shell3D: enum state (INACTIVE/ACTIVE/...) */
    /* 0x004 */ f32              mat[4][4];     /* camera transform matrix */
    /* 0x044 */ f32              limit_pos[4];
    /* 0x054 */ f32              limit_vel[4];
    /* 0x064 */ f32              wpos[4];       /* world position */
    /* 0x074 */ f32              old_wpos[4];
    /* 0x084 */ f32              vel[4];        /* linear velocity */
    /* 0x094 */ f32              avel[4];       /* angular velocity */
    /* 0x0A4 */ f32              pyr[4];        /* pitch/yaw/roll */
    /* 0x0B4 */ f32              pyr_delta[4];
    /* 0x0C4 */ f32              radius;
    /* 0x0C8 */ s32              trans_mode;
    /* 0x0CC */ s32              timer;
    /* 0x0D0 */ s32              mode;
    /* 0x0D4 */ s32              flags;
    /* 0x0D8 */ s32              unvib;
    /* 0x0DC */ f32              value;
    /* 0x0E0 */ f32              num1;
    /* 0x0E4 */ f32              num2;
    /* 0x0E8 */ f32              num3;
    /* 0x0EC */ CAM_MODE         c_mode;        /* current camera mode */
    /* 0x0F0 */ CAM_MODE         pc_mode;       /* previous camera mode */
    /* 0x0F4 */ struct OBJGRP*   camobj;
    /* 0x0F8 */ ATN_MODE         a_mode;        /* current attention mode */
    /* 0x0FC */ ATN_MODE         pa_mode;       /* previous attention mode */
    /* 0x100 */ s32              pn;            /* player index */
    /* 0x104 */ s32              en;            /* enemy index */
    /* 0x108 */ s32              gn;
    /* 0x10C */ s32              mn;
    /* 0x110 */ s32              ln;
    /* 0x114 */ s32              cn;
    /* 0x118 */ struct OBJGRP*   attnobj;
    /* 0x11C */ f32              offset[4];
    /* 0x12C */ f32              attn[4];       /* current attention point */
    /* 0x13C */ f32              old_attn[4];
    /* 0x14C */ f32              delta[4];
    /* 0x15C */ f32              attn_dest[4];
    /* 0x16C */ f32              attn_dest_no_offset[4];
    /* 0x17C */ f32              cam_dest[4];
} Camera; /* sizeof == 0x18C */

/* The engine's camera array: 6 views, @0x8023F8D0 (GC). */
extern Camera gCameras[6];

#endif /* GAME_CAMERA_H */

/* ---- end game/camera.h ---- */
/* ---- from game/cameradata.h ---- */
#ifndef GAME_CAMERADATA_H
#define GAME_CAMERADATA_H

/* types.h: already included above */

/*
 * cameradata.h -- shared VIEW of the camera-supervisor .bss block that
 * src/game/game/combat.c and src/game/world/camera.c walk through the
 * `gCameraState` base symbol.
 *
 * WHY A VIEW AND NOT A TYPE FOR gCameraState
 * ------------------------------------------
 * `gCameraState` is NOT one object.  Per config/GUNE5D/symbols.txt its linked
 * symbol is only 0x34 bytes, yet both TUs address well past +0x97C off it.
 * The walk crosses five CONSECUTIVE .bss symbols that the linker happens to
 * lay out contiguously:
 *
 *   0x8023F808  gCameraState             size 0x34    -> view +0x00 .. +0x34
 *   0x8023F83C  gRecorderCameraPosition  size 0x0C    -> view +0x34 .. +0x40
 *   0x8023F848  gCameraTargetDepths             size 0x1C    -> view +0x40 .. +0x5C
 *   0x8023F864  gCameraTargetPositions   size 0x6C    -> view +0x5C .. +0xC8
 *   0x8023F8D0  gCameras                 size 0x948   -> view +0xC8 .. +0xA10
 *   0x80240218  gCameraTargets           size 0x348   -> view +0xA10 .. +0xD58
 *
 * (Each symbol's end address equals the next symbol's start, so the run is
 * gap-free; 0x8023F8D0 - 0x8023F808 == 0xC8 is where gCameras begins, and
 * 0x80240218 - 0x8023F808 == 0xA10 is where the target array begins.)
 *
 * Therefore this header does NOT retype gCameraState and MUST NOT be used to
 * re-base any access.  Per claim.law.walked-base-symbol-identity the symbol a
 * displacement belongs to is a per-function fact about the target's own
 * relocations, not something inferable from the offset.  That check was run
 * for this region and is recorded here as verified evidence:
 *
 *   tools/gdl/fnasm.py <unit> <fn>, reading the lis/addi relocation pair:
 *     combat.c   DiffRate_8002951C, cam_orient_to_80029E8C, init_game_cam,
 *                get_cam_wpos_8002ABE0, someone_will_be_off_screen,
 *                StandardCamera_8002B828, add_target, get_attn_pos_8002C9A8,
 *                InitCamera, ProcCamera_8002E548 ......... @gCameraState
 *     camera.c   do_camera, camera_init_for_gamemode, camera_mode_follow,
 *                camera_orbit_update, camera_mode_level, camera_mode_spin,
 *                debug_camera_pos, camera_debug_supervisor ... @gCameraState
 *     camera.c   camera_collide_step ......................... @gCameras
 *
 * Every one of those functions materialises exactly ONE base register and
 * reaches the whole block by displacement -- including the camera fields at
 * +0xC8 and beyond, which are NOT relocated against `gCameras`.  The single
 * exception is camera_collide_step, which really does relocate against
 * `gCameras`: its accesses must stay `&gCameras[i]`-derived and must NOT be
 * routed through this view.
 *
 * HOW TO USE IT
 * -------------
 * Only as an offsetof() addend on the ORIGINAL raw base expression, never as
 * a pointer cast and never as a replacement base:
 *
 *     *(f32*)(cs + offsetof(CameraStateData, attn_min[0]))          -- yes
 *     ((CameraStateData*)gCameraState)->attn_min[0]                 -- NO
 *
 * The cast form would change the alias/CSE web (claim.law.typed-global-member
 * -vs-view-cast-diverges) and re-attribute the address to the wrong symbol.
 *
 * Fields at +0xC8 and above belong to the `Camera` array and are spelled with
 * game/camera.h's already-verified `Camera` type instead, as
 *
 *     cs + CAMERA_STATE_CAMERAS_OFF + i * CAMERA_STATE_CAMERA_STRIDE
 *        + offsetof(Camera, field)
 *
 * so that no aggregate-typed member ever enters this header -- see
 * claim.law.embedded-struct-member-whole-tu-cascade, which showed that adding
 * a struct-typed member to a shared header can regress unrelated functions
 * across the whole including TU.  Everything below is a scalar or an array of
 * scalars for exactly that reason.
 *
 * camera.c keeps a FILE-LOCAL aggregate companion, `CameraStateView`, for the
 * two functions (do_camera, camera_init_for_gamemode) that really do use
 * member access on a cast pointer.  It draws its prefix size from
 * CAMERA_STATE_CAMERAS_OFF below, so these two descriptions cannot drift.
 * Keep any future aggregate view file-local for the same reason.
 */

/* gCameras - gCameraState.  Verified from symbols.txt addresses above. */
#define CAMERA_STATE_CAMERAS_OFF 0xC8

/* gCameraTargets - gCameraState (0xA10 == 2576), i.e. one element past the
 * end of the six-camera array.  Both TUs reconstruct the element type as a
 * 0x38-byte file-local `CameraTarget`; that type stays file-local here too,
 * because it is an aggregate (embedded-struct-member-whole-tu-cascade). */
#define CAMERA_STATE_TARGETS_OFF 0xA10

/* sizeof(Camera) == 0x18C.  Keep this spelled as the literal 396 in loop
 * strides: claim.law.sizeof-defeats-loop-stride-induction says a sizeof()
 * stride breaks MWCC's induction-variable form. */
#define CAMERA_STATE_CAMERA_STRIDE 396

/*
 * Scalar view of the 0xC8-byte prefix that precedes the camera array.
 *
 * Field-name evidence (behaviour-derived; no matching CAMERASTATE record
 * was found in the reference PDB material):
 *   +0x10 yaw_hist    zeroed as a 3-element run by InitCamera; camera_rotate
 *                     shifts cams[0].pyr[1] through it (newest first).
 *   +0x1C start_wpos  InitCamera seeds cameras[0].wpos from these three
 *                     (x scaled by sin, z by cos, y copied straight).
 *   +0x28 start_attn  same three-term seeding of cameras[0].attn.
 *   +0x34 recorder_wpos   IS gRecorderCameraPosition; recorder.c copies its
 *                     saved camera position in and out of it.
 *   +0x40 reticle_depth   IS gCameraTargetDepths[7]; recorder.c mirrors it to a
 *                     static named lenbak, one entry per reticle.
 *   +0x5C reticle_pos IS gCameraTargetPositions[0..20]; recorder.c mirrors it
 *                     to posbak[7][3].
 *   +0xB0 attn_max    get_attn_pos_8002C9A8 clamps a candidate attention point
 *   +0xBC attn_min    DOWN to attn_max and UP to attn_min, per component --
 *                     the comparison direction in that loop is what fixes
 *                     which of the two trailing vectors is which.
 *
 * WIDTH RECONCILIATION (recorded, not guessed): gCameraTargetPositions is
 * declared `[27]` in combat.c but `[7][3]` (== 21) in camera.c and
 * recorder.c.  symbols.txt gives size 0x6C == 108 bytes == 27 f32, so `[27]`
 * is the true extent and `[7][3]` is a partial under-declaration covering
 * only the reticle positions.  The 6 f32 it omits are exactly the attn_max /
 * attn_min pair above, which is why they read as "past the end" of the
 * target-position array.  The two declarations do not contradict each other
 * about any shared byte; neither was changed by this pass.
 */
typedef struct CameraStateData {
    /* 0x00 */ s32 dir_blocked[4];  /* per cam_dir quadrant: get_cam_wpos_8002ABE0 */
    /* 0x10 */ f32 yaw_hist[3];
    /* 0x1C */ f32 start_wpos[3];
    /* 0x28 */ f32 start_attn[3];
    /* 0x34 */ f32 recorder_wpos[3];
    /* 0x40 */ f32 reticle_depth[7];
    /* 0x5C */ f32 reticle_pos[21];
    /* 0xB0 */ f32 attn_max[3];
    /* 0xBC */ f32 attn_min[3];
} CameraStateData; /* 0xC8 == CAMERA_STATE_CAMERAS_OFF */

#endif /* GAME_CAMERADATA_H */

/* ---- end game/cameradata.h ---- */
/* ---- from game/gamemode.h ---- */
#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H

/*
 * e_mode -- the game-mode vocabulary held in the global `gGameMode`.
 *
 * Source of names + values: shell3D.pdb "enum e_mode", see
 * research/xbox_symbols/misc.h.  Every value below was re-verified against
 * that dump verbatim (the dump spells them in decimal; the hex spelling here
 * is the same value in the form the GC target disassembly compares against),
 * and the declaration order is the PDB's own -- note MG_WORLD_SELECT precedes
 * MG_ROUND_START there, which is why they appear out of numeric order.
 *
 * The mode id carries its group in the high bits: 0x8000 marks the
 * attract-loop modes (MA_*) and 0x4000 the in-game modes (MG_*), which is why
 * the code tests `gGameMode & 0x8000` / `& 0x4000` to classify a mode without
 * listing its members.  The bare M_* ids are the ungrouped/base modes and the
 * low byte of a grouped id is its M_* counterpart (MG_SHOP 0x4012 -> M_SHOP
 * 18), so the three families are one numbering scheme, not three.
 *
 * This header holds no prototypes and no aggregate types: it is pure enum
 * text, so adopting it is a value-identity respelling that constant-folds and
 * is byte-neutral by construction
 * (claim.law.raw-offset-form-supplies-value-identity-not-addressing-shape).
 * It is deliberately NOT the place for a gamemain.h with declarations -- see
 * claim.gamemode-enum-needs-a-header-owner.20260831.v1.
 */
enum e_mode {
    M_CREDITS         = 0,
    M_TITLEMOVIE      = 1,
    M_MOVIE           = 2,
    M_INSTRUCT        = 3,
    M_SCREEN2D        = 4,
    M_CONTEST         = 5,
    M_DEMO            = 6,
    M_HSTABLE         = 7,
    M_FLYBY           = 8,
    M_TITLESCREEN     = 9,
    M_VIEWMENU        = 10,
    M_PLAYER_SELECT   = 11,
    M_ROUND_START     = 12,
    M_WORLD_SELECT    = 13,
    M_GAMEMOVIE       = 14,
    M_MAPSCREEN       = 15,
    M_PLAY            = 16,
    M_VICTORY         = 17,
    M_SHOP            = 18,
    M_LEVEL_ADVANCE   = 19,
    M_OVER            = 20,
    M_ENDING          = 21,
    M_STATS           = 22,
    M_GWIZ_SPEECH     = 23,
    M_CHAR_MANAGEMENT = 24,

    MA_CREDITS        = 0x8000,
    MA_TITLEMOVIE     = 0x8001,
    MA_MOVIE          = 0x8002,
    MA_INSTRUCT       = 0x8003,
    MA_SCREEN2D       = 0x8004,
    MA_CONTEST        = 0x8005,
    MA_DEMO           = 0x8006,
    MA_HSTABLE        = 0x8007,
    MA_FLYBY          = 0x8008,
    MA_TITLESCREEN    = 0x8009,
    MA_VIEWMENU       = 0x800A,

    MG_PLAYER_SELECT  = 0x400B,
    MG_WORLD_SELECT   = 0x400D,
    MG_ROUND_START    = 0x400C,
    MG_GAMEMOVIE      = 0x400E,
    MG_MAPSCREEN      = 0x400F,
    MG_PLAY           = 0x4010,
    MG_VICTORY        = 0x4011,
    MG_SHOP           = 0x4012,
    MG_LEVEL_ADVANCE  = 0x4013,
    MG_OVER           = 0x4014,
    MG_ENDING         = 0x4015,
    MG_STATS          = 0x4016,
    MG_GWIZ_SPEECH    = 0x4017
};

/*
 * Family-bit masks for the groups described above.
 *
 * DERIVATION (from the enum values alone, then corroborated at every use
 * site).  Partitioning all 49 e_mode constants by their high bits gives a
 * clean, disjoint three-way split with no exceptions:
 *
 *   bit 0x8000 set : exactly the 11 MA_* ids, MA_CREDITS(0x8000) through
 *                    MA_VIEWMENU(0x800A) -- i.e. base ids 0..10.
 *   bit 0x4000 set : exactly the 13 MG_* ids, MG_PLAYER_SELECT(0x400B)
 *                    through MG_GWIZ_SPEECH(0x4017) -- i.e. base ids 11..23.
 *   neither set    : exactly the 25 bare M_* ids, 0..24.
 *   both set       : NO constant.  The two groups are disjoint, and no
 *                    grouped id's low bits collide with the other group's
 *                    (MA_* covers base 0..10, MG_* covers base 11..23), so
 *                    `& 0x8000` and `& 0x4000` each select one whole family
 *                    and nothing else.
 *
 * The names come from the enum's own prefixes -- MA_ = attract, MG_ = game --
 * not from an interpretation of behaviour; the use sites merely agree.  They
 * do: gamemain.c tests `& 0x8000` inside the attract-loop dispatch itself
 * (the MA_FLYBY arm's `attract_tail`) and to let a start press assign a
 * controller, and gauntworld.c writes `(gGameMode & 0x8000) && gGameMode !=
 * MA_DEMO && gGameMode != MA_INSTRUCT`, excluding two MA_* ids from the very
 * set the mask selects.  The `& 0x4000` sites are in-game-session work --
 * per-player display setup, shard checks, per-player timers.
 *
 * Spelled as macros rather than enumerators deliberately: an e_mode
 * enumerator would assert these masks are themselves modes (they are not),
 * and a macro expanding to the identical literal token keeps every converted
 * site byte-identical by construction rather than by constant folding.
 */
#define MODE_GROUP_ATTRACT 0x8000
#define MODE_GROUP_GAME    0x4000

#endif /* GAME_GAMEMODE_H */

/* ---- end game/gamemode.h ---- */
/* ---- from game/leveldata.h ---- */
#ifndef GAME_LEVELDATA_H
#define GAME_LEVELDATA_H

/* types.h: already included above */

/* level_data - the active level descriptor (gCurLevel @ 0x8034483C points
 * at one of these).
 *
 * Authoritative field names + offsets: Xbox shell3D.pdb dump,
 *   research/xbox_symbols/misc.h -> "struct level_data // Size=0x10c (Id=3267)".
 *
 * GC offset verification (2026-08-30), three independent anchors:
 *   +0x60 camera     matches newcam.c's documented "+0x60 = active CAMERA*"
 *   +0x9C plevel     matches DamageItem's gold-ramp f32 read (matched region)
 *   +0xCC..0xDC gen_health..trap_damage
 *                    match items.c's generator/trap tuning reads
 * GC offset verification (2026-08-30 secondary enemy.c de-fakematch pass),
 * four more anchors confirmed by fnasm.py displacement + byte-gate (two of
 * the five converting functions are byte-exact MATCHED, unchanged after):
 *   +0xAC ene_health do_enemy_attack(x0)/damage_enemy(fight-threshold)/
 *                    init_enemy(scale) - lfs ...,172(rN) in all three
 *   +0xB0 ene_speed  do_enemies per-type speed-table refresh -
 *                    lfs ...,176(rN)
 *   +0xBC ene_damage do_enemy_attack(x2, MATCHED fn unchanged)/damage_enemy(x3)
 *                    suicide-explosion scale - lfs ...,188(rN)
 *   +0xC0 ene_mrate  move_logic30 (MATCHED fn unchanged) dead-end timer -
 *                    lfs ...,192(rN)
 * See attempt.enemy-c-defakematch-tupass.20260830.v2.
 * GC offset verification (2026-08-30 gauntworld-defake2 pass), two more:
 *   +0xB4 ene_visrad ProcessEnemyItem (game/world/gauntworld.c) - fnasm.py on the
 *                    TARGET showed `lwz r3,0(0) @gCurLevel; lfs f0,180(r3)`
 *                    at both call sites; the pre-existing source had
 *                    `*(f32*)(gCurLevel + 180)` with NO `(u8*)` cast, so it
 *                    scaled by sizeof(level_data) instead of by 1 - a real
 *                    latent bug, not just an unnamed offset. Casting/naming
 *                    it fixed the bug and improved ProcessEnemyItem's real diff
 *                    (299 -> 293); see attempt.gauntworld-defake2-tupass.
 *   +0xA8..0xDC (difficulty..trap_damage, all 14 consecutive f32 fields)
 *                    ResolveWorldDataPointers's per-level float-normalise
 *                    loop (byte-exact MATCHED, unchanged after conversion)
 *                    touches offsets 168/172/.../220 in lockstep 4-byte
 *                    steps with zero gaps - independently confirms this
 *                    whole span's stride/order against the struct below
 *                    (does not by itself confirm the Xbox NAMES for the
 *                    still-unmarked fields in this span, only the layout).
 * Remaining fields carry the Xbox names unverified; verify a field's
 * displacement against GC target asm before relying on it in matching work.
 */

struct camera_data;   /* Xbox camera_data 0x6C (misc.h Id=3269) */
struct audio_data;
struct map_data;
struct bosscam_data;

typedef struct level_data {
    s32   flags;              /* 0x00 */
    s16   enabled;            /* 0x04 */
    s16   setup;              /* 0x06 */
    char  name[4];            /* 0x08 */
    s16   wavetime;           /* 0x0C */
    s16   dummy;              /* 0x0E */
    char  prep[4];            /* 0x10 */
    char  title[16];          /* 0x14 */
    char  audbank[16];        /* 0x24 */
    char  movie[16];          /* 0x34 */
    s32   bosstype;           /* 0x44 */
    s32   earlyenemies;       /* 0x48 */
    s16   enemytype[6];       /* 0x4C */
    s16   camidx;             /* 0x58 */
    s16   audidx;             /* 0x5A */
    s16   mapidx;             /* 0x5C */
    u8    align0[2];          /* 0x5E */
    struct camera_data*  camera;   /* 0x60 GC-VERIFIED (newcam bounds) */
    struct audio_data*   audio;    /* 0x64 */
    struct map_data*     mapdata;  /* 0x68 */
    struct bosscam_data* bosscam;  /* 0x6C */
    u8    fog[0x1C];          /* 0x70 fog_data (misc.h Id near 3267) */
    s16   bosscamidx;         /* 0x8C */
    s16   maxenemies;         /* 0x8E */
    s16   rune;               /* 0x90 */
    s16   legend;             /* 0x92 */
    f32   musicvol;           /* 0x94 */
    f32   soundvol;           /* 0x98 */
    f32   plevel;             /* 0x9C GC-VERIFIED (DamageItem gold ramp) */
    f32   xpmul;              /* 0xA0 */
    f32   damagemul;          /* 0xA4 */
    f32   difficulty;         /* 0xA8 */
    f32   ene_health;         /* 0xAC GC-VERIFIED (enemy.c fight threshold/scale) */
    f32   ene_speed;          /* 0xB0 GC-VERIFIED (do_enemies speed-table refresh) */
    f32   ene_visrad;         /* 0xB4 GC-VERIFIED (ProcessEnemyItem lfs 180(rN)) */
    f32   ene_attack;         /* 0xB8 */
    f32   ene_damage;         /* 0xBC GC-VERIFIED (enemy.c suicide-explosion scale) */
    f32   ene_mrate;          /* 0xC0 GC-VERIFIED (move_logic30 dead-end timer) */
    f32   ene_mspeed;         /* 0xC4 */
    f32   ene_macc;           /* 0xC8 */
    f32   gen_health;         /* 0xCC GC-VERIFIED (items generator tuning) */
    f32   gen_rate;           /* 0xD0 */
    f32   gen_max;            /* 0xD4 */
    f32   trap_rate;          /* 0xD8 */
    f32   trap_damage;        /* 0xDC */
    s32   shop_maxgold;       /* 0xE0 */
    s32   shop_maxkills;      /* 0xE4 */
    s32   shop_maxexp;        /* 0xE8 */
    f32   ambient;            /* 0xEC */
    f32   lightdir[3];        /* 0xF0 */
    f32   lightcolor_fp[3];   /* 0xFC */
    f32   lightinten;         /* 0x108 */
} level_data;                 /* size 0x10C */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _level_data_size_check[sizeof(level_data) == 0x10C ? 1 : -1];
#endif

#endif /* GAME_LEVELDATA_H */

/* ---- end game/leveldata.h ---- */
/* ---- from game/player.h ---- */
#include "game/player.h"

/* ---- end game/player.h ---- */
/* ---- from game/worldinfo.h ---- */
#ifndef GAME_WORLDINFO_H
#define GAME_WORLDINFO_H

/* types.h: already included above */

/* WorldInfo - the loaded world/level scene descriptor.
 *
 * GameCube global: gWorldInfo @ 0x8028CA8C, size 0xA4 (see config symbols.txt).
 *
 * Source of truth for the field names and offsets is the Xbox debug PDB:
 *   research/xbox_symbols/misc.h  ->  struct WORLDINFO  // Size=0xa4 (Id=2207)
 * The GameCube build uses this layout byte-for-byte; every offset below that
 * could be reached in the DOL was cross-checked against the GameCube
 * disassembly of the world/collision/item/camera consumers and matched the
 * Xbox layout exactly (no GC deltas).  Verified field offsets (base gWorldInfo):
 *   +0x04 wobjs   (obj array, stride 0x3C)   world.o, items.o
 *   +0x08 ctris                              WorldObjCollide
 *   +0x0C gridrow                            WorldCollide
 *   +0x18 worldmin[3] (lfs)                  camera.o, dyngrid.o, dynobjgrid.o
 *   +0x24 worldmax[3] (lfs)                  dyngrid.o, dynobjgrid.o
 *   +0x48 gridsize / +0x4C invgridsize (lfs) NextGrid
 *   +0x50 gridnumx / +0x54 gridnumz          NextGrid
 *   +0x58 checknum / +0x5C coltrichecked     WorldCollide / CTriListCollide
 *   +0x60 nwobjs                             items.o
 *   +0x68 iteminfo +0x6C iteminst +0x70 locators
 *   +0x74 niteminfos +0x78 niteminsts +0x7C nlocators   items.o
 *   +0x80 atreelist +0x84 model              world.o
 *
 * NOTE: the Xbox PDB struct tag is WORLDINFO; it is exposed here as WorldInfo
 * to match the GameCube global name gWorldInfo.  The world.c NonMatching model
 * treats a larger struct starting 0xE4 (228) bytes earlier at 0x8028C9A8 (a
 * separate preceding name/state buffer) so its documented offsets (obj@232,
 * count@324, ...) are (this struct's offset + 228): 232->+0x04, 324->+0x60.
 */

struct worldobj;   /* Xbox worldobj   0x3C */
struct coltri;     /* Xbox coltri     0x28 */
struct GRIDROW;    /* Xbox GRIDROW    0x08 */
struct GRIDENTRY;  /* Xbox GRIDENTRY  0x04 */
struct iteminfo;   /* Xbox iteminfo   0x50 */
struct iteminst;   /* Xbox iteminst   0x3C */
struct locator;    /* Xbox locator    0x1C */
struct atreelist;  /* Xbox atreelist  0x18 */
struct worldanim;  /* Xbox worldanim  0x10 */
struct animheader; /* Xbox animheader 0x1C */
struct animdata;   /* Xbox animdata   0xA0 */
struct WORLDPSYS;  /* Xbox WORLDPSYS  0x138 */

typedef struct WorldInfo {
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
    /* 0x50 */ s32                gridnumx;
    /* 0x54 */ s32                gridnumz;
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
} WorldInfo; /* size 0xA4 */

extern WorldInfo gWorldInfo; /* 0x8028CA8C */

#endif /* GAME_WORLDINFO_H */

/* ---- end game/worldinfo.h ---- */
/* ---- from game/plyrdata.h ---- */
#ifndef GAME_PLYRDATA_H
#define GAME_PLYRDATA_H

/* types.h: already included above */

/* plyr_data - the per-character record the PDATA WADs ship, one per class.
 *
 * PROVENANCE.  orig/GUNE5D/Gauntlet/PDATA holds 16 WADs (ARC DWF FAL HYE JAC
 * JES KNI MED MIN OGR SOR TIG UNI VAL WAR WIZ) in the same container the
 * CRITTER WADs use: `u32 dirOffset; u32 sectionCount; u32 0; u32 0;` then the
 * payloads, then `sectionCount` 16-byte directory entries `char tag[4]`
 * (stored reversed) `u32 offset; u32 count; u32 count`.  Reading the strides
 * from the directory's own start/count pairs - never from spacing - gives
 * SFXX 0x50, DAMG 0x58 (NOT critter's 0x50) and PDAT exactly ONE record of
 * 0x180 bytes, in all 16 files (build/d_lane/d_pdata.py).
 *
 * That 0x180 is the Xbox PDB's `struct plyr_data // Size=0x180 (Id=3433)`
 * (research/xbox_symbols/misc.h), field for field.  The payloads are PS2
 * little-endian and are byte-swapped at load, so the shipped values only read
 * as sane numbers little-endian; every value quoted below is LE.
 *
 * A field is TYPED here only where a GameCube access in src/game/game/player.c
 * proves its width, and the citation is on the member.  weapon_offset, turboa_offset and streakfwdmul are typed on
 * src/game/game/combat.c's accesses instead.  Fields whose only reader is
 * src/game/sfx/psfx.c stay sized raw runs naming the PDB field.
 *
 * The shipped values corroborate the PDB's names independently:
 *   fight/speed/armor/magic min-max are per-class 100..999 pairs with
 *   min < max in every file; height is 5.0 and width 1.5 in all 16, and
 *   player.c stores them into Player.col_height (halved) and col_radius;
 *   attny 4.4 and coly 2.5 go to Player.anchor_pos[1]/anchor_fwd[1];
 *   weapon_fx_offset[t] is an XYZ offset whose x is 0 in every file and
 *   whose y is negative and z positive (WAR tier 0: 0, -0.35, 0.75), while
 *   weapon_fx_scale[t] is a 0.45..0.9 scale triple, often uniform (WIZ tier
 *   0: 0.6, 0.6, 0.6).  player.c had these two as an invented `TierColor`
 *   with an `rgb[3]` member; they are not colours. */
/* One SFXX row, stride 0x50 from the PDATA directory, == the Xbox PDB
 * `struct plyr_sfx // Size=0x50 (Id=3434)`.  The shipped payloads corroborate
 * every field read little-endian (build/d_lane/d_sfxrec.py): WAR sfx[0] has
 * fxdesc "DRAGKEY_PART" and snddesc "R_WRIST" as NUL-terminated ASCII at 0x10
 * and 0x20, nextfxidx -1, zmod 200, alphamod 150, offset {0,0,2}, maxlen 0.5,
 * radius 5, scale 2, color 0x7FFFFFFF; WIZ sfx[0] chains nextfxidx 1 to
 * sfx[1].  psfx.c reads each of these at the width shown. */
typedef struct plyr_sfx {
    /* 0x00 */ u32 flags;
    /* 0x04 */ u32 nextfxidx;      /* chained record index, -1 = none */
    /* 0x08 */ s32 sfxidx;         /* resolved effect/texture handle  */
    /* 0x0C */ s32 sndidx;         /* resolved sound/mbox handle      */
    /* 0x10 */ char fxdesc[16];
    /* 0x20 */ char snddesc[16];
    /* 0x30 */ s16 zmod;
    /* 0x32 */ s16 alphamod;
    /* 0x34 */ f32 offset[3];
    /* 0x40 */ f32 maxlen;
    /* 0x44 */ f32 radius;
    /* 0x48 */ f32 scale;
    /* 0x4C */ u32 color;
} plyr_sfx;                        /* 0x50 == the SFXX stride */

/* One DAMG row, stride 0x58 from the directory, == the Xbox PDB
 * `struct plyr_damage // Size=0x58 (Id=3432)`.  Shipped corroboration: WAR
 * dmg[0] reads type 4, dmgtype 33, hitrad 3, radius 5, minrad 0, delay 0.25,
 * amount -0.5, fxidx 1, hitfxidx/loopfxidx/next -1, startframe 6 - all sane
 * only little-endian.  psfx.c's PlyrSfxDoDamage family walks `next` as the
 * chain link and indexes plyr_data.sfx with fxidx/hitfxidx/loopfxidx. */
typedef struct plyr_damage {
    /* 0x00 */ s16 type;
    /* 0x02 */ s16 flags;
    /* 0x04 */ u32 dmgtype;        /* PDB: enum DMG_TYPE */
    /* 0x08 */ f32 hitrad;
    /* 0x0C */ f32 radius;
    /* 0x10 */ f32 minrad;
    /* 0x14 */ f32 delay;
    /* 0x18 */ f32 mintime;
    /* 0x1C */ f32 maxtime;
    /* 0x20 */ f32 angle;
    /* 0x24 */ f32 arc;
    /* 0x28 */ f32 pitch;
    /* 0x2C */ f32 offset[3];
    /* 0x38 */ f32 amount;
    /* 0x3C */ f32 speed_min;
    /* 0x40 */ f32 speed_max;
    /* 0x44 */ f32 weight;
    /* 0x48 */ s16 fxidx;
    /* 0x4A */ s16 hitfxidx;
    /* 0x4C */ s16 loopfxidx;
    /* 0x4E */ s16 next;
    /* 0x50 */ s16 startframe;
    /* 0x52 */ s16 endframe;
    /* 0x54 */ s16 helpidx;
    /* 0x56 */ s16 dummy;
} plyr_damage;                     /* 0x58 == the DAMG stride */

typedef struct plyr_data {
    /* 0x000 */ s16 numsfx;        /* psfx.c LoadPdataFile byte-swaps it as a
                                   * u16 and uses it as the plyr_sfx count   */
    /* 0x002 */ s16 numdamage;     /* same swap; the plyr_damage row count    */
    /* 0x004 */ u8* sfx;           /* plyr_sfx[numsfx]; MBGetFromWad("SFXX")  */
    /* 0x008 */ u8* damage;        /* plyr_damage[numdamage]; "DAMG"          */
    /* 0x00C */ s16 turboAclose;   /* every s16 from here to victory is       */
    /* 0x00E */ s16 turboAlow;     /* byte-swapped one u16 at a time by       */
    /* 0x010 */ s16 turboAstep;    /* LoadPdataFile, which is what fixes      */
    /* 0x012 */ s16 turboA360;     /* their width and their boundaries        */
    /* 0x014 */ s16 turboAthrow;
    /* 0x016 */ s16 turboB;
    /* 0x018 */ s16 turboC1;
    /* 0x01A */ s16 turboC2;
    /* 0x01C */ s16 combo1;
    /* 0x01E */ s16 combo2;
    /* 0x020 */ s16 combohit;
    /* 0x022 */ s16 victory;
    /* 0x024 */ s32 initflag;      /* psfx.c clears it per level              */
    /* 0x028 */ f32 fight_min;     /* player_get_powerup_state base          */
    /* 0x02C */ f32 fight_max;     /* the cap it clamps against              */
    /* 0x030 */ f32 speed_min;
    /* 0x034 */ f32 speed_max;
    /* 0x038 */ f32 armor_min;
    /* 0x03C */ f32 armor_max;
    /* 0x040 */ f32 magic_min;
    /* 0x044 */ f32 magic_max;
    /* 0x048 */ f32 height;        /* load_player: Player.col_height = h*0.5 */
    /* 0x04C */ f32 width;         /* load_player: Player.col_radius         */
    /* 0x050 */ f32 attny;         /* load_player: Player.anchor_pos[1]      */
    /* 0x054 */ f32 coly;          /* load_player: Player.anchor_fwd[1]      */
    /* 0x058 */ f32 powerup_time;  /* scales the powerup strength            */
    /* 0x05C */ f32 weapon_offset[3];  /* combat.c aim_from_mode passes it to
                                       * MulVecMat3 as the f32 source vector  */
    /* 0x068 */ f32 weapon_fx_offset[10][3]; /* per weapon tier              */
    /* 0x0E0 */ f32 weapon_fx_scale[10][3];  /* per weapon tier              */
    /* 0x158 */ f32 turboa_offset[3];  /* combat.c, the mode-2 MulVecMat3 arm */
    /* 0x164 */ f32 familiar_offset[3];      /* familiar node placement      */
    /* 0x170 */ f32 fam_proj_offset[3];
    /* 0x17C */ f32 streakfwdmul;      /* combat.c SfxSetStreak's last f32 arg */
} plyr_data;                       /* 0x180 == the shipped PDAT stride */

#ifdef __MWERKS__
/* offset-exact size guard against the shipped record */
typedef char _plyr_data_size_check[sizeof(plyr_data) == 0x180 ? 1 : -1];
typedef char _plyr_sfx_size_check[sizeof(plyr_sfx) == 0x50 ? 1 : -1];
typedef char _plyr_damage_size_check[sizeof(plyr_damage) == 0x58 ? 1 : -1];
#endif

/* The loaded record for each active player lives at gPlyrData[4]; the
 * symbol keeps its address name until a rename is coordinated, so consumers
 * declare it themselves rather than this header inventing a name. */

#endif /* GAME_PLYRDATA_H */

/* ---- end game/plyrdata.h ---- */
/* ---- from game/item.h ---- */
#ifndef GAME_ITEM_H
#define GAME_ITEM_H

/* types.h: already included above */

/* Gauntlet Dark Legacy item / world-object system (Xbox ITEMS.OBJ).
 *
 * Struct layouts are taken from the Xbox shell3D.pdb debug build
 * (research/xbox_symbols/misc.h) and are byte-for-byte the retail GC layout
 * (item stride 0xF0 confirmed from the DOL: `mulli rX,idx,240`).
 */

struct iteminfo;
struct mbnode;
struct Player;
struct Item;
struct worldobj;

/* Camera/lookout waypoint record == the Xbox PDB record LOOKOUT (misc.h,
 * 0x6C): an OBJGRP-shaped prefix {worldmat/attn_pos/coll_pos/node/flags}
 * followed by {s16 next; s16 param}.  The former opaque data[0x30]/pos/pad
 * run is the world matrix -- add_arrow writes it via its matrix-out arg, and
 * the old pos[3]@0x30 was worldmat[3][0..2], its translation row.  The
 * OBJGRP correspondence is spelled with plain scalar arrays rather than an
 * embedded OBJGRP member: an aggregate-typed member in a widely-included
 * header regresses unrelated functions TU-wide (embedded-cascade law). */
typedef struct LookoutParam {
    /* 0x00 */ f32 worldmat[4][4]; /* == OBJGRP.worldmat; [3][0..2] = position */
    /* 0x40 */ f32 attn_pos[4];    /* == OBJGRP.attn_pos */
    /* 0x50 */ f32 coll_pos[4];    /* == OBJGRP.coll_pos */
    /* 0x60 */ struct mbnode* node;/* == OBJGRP.node */
    /* 0x64 */ s32 flags;          /* == OBJGRP.flags */
    /* 0x68 */ s16 next;
    /* 0x6A */ s16 param;
} LookoutParam; /* 0x6C */

/* An OBJGRP is the transform / node handle shared by every placed object.   */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef struct OBJGRP {
    /* 0x00 */ f32 worldmat[4][4];
    /* 0x40 */ f32 attn_pos[4];
    /* 0x50 */ f32 coll_pos[4];
    /* 0x60 */ struct mbnode* node;
    /* 0x64 */ s32 flags;
} OBJGRP; /* 0x68 */
#endif

/* Per-type static item description (loaded from the item-info resource).     */
typedef struct iteminfodata {
    /* 0x00 */ s32 subtype;      /* enum item_subtype */
    /* 0x04 */ s16 coltype;
    /* 0x06 */ s16 colflags;
    /* 0x08 */ f32 radius;
    /* 0x0C */ f32 height;
    /* 0x10 */ f32 xdim;
    /* 0x14 */ f32 zdim;
    /* 0x18 */ f32 coloffset[3];
    /* 0x24 */ char desc[16];
    /* 0x34 */ u32 mbflags;
    /* 0x38 */ u32 properties;
    /* 0x3C */ s16 value;
    /* 0x3E */ s16 armor;
    /* 0x40 */ s16 hitpoints;
    /* 0x42 */ s16 activetype;
    /* 0x44 */ s16 activeoff;
    /* 0x46 */ s16 activeon;
    /* 0x48 */ void* atreeheader;
} iteminfodata; /* 0x4C */

typedef struct iteminfo {
    /* 0x00 */ s32 type;        /* enum item_type */
    /* 0x04 */ iteminfodata item;
} iteminfo; /* 0x50 */

/* A placed item record embedded in WORLDINFO before it is expanded into an
 * Item.  This is the Xbox PDB layout and matches the GC loader byte-for-byte. */
typedef struct iteminst {
    /* 0x00 */ s16 index;
    /* 0x02 */ s8  minplayers;
    /* 0x03 */ s8  flags;
    /* 0x04 */ s16 ctriidx;
    /* 0x06 */ s16 nctris;
    /* 0x08 */ char desc[16];
    /* 0x18 */ f32 pos[3];
    /* 0x24 */ f32 pyr[3];
    /* 0x30 */ u8  params[12];
} iteminst; /* 0x3C */

/* Compact world-locator record consumed by AddLocatorInstList. */
typedef struct locator {
    /* 0x00 */ u8  type;
    /* 0x01 */ u8  subtype;
    /* 0x02 */ s16 index;
    /* 0x04 */ f32 pos[3];
    /* 0x10 */ f32 pyr[3];
} locator; /* 0x1C */


/* ==========================================================================
 * Item.data -- the per-item-type union
 *
 * The Xbox PDB declares Item.data as `union __unnamed data; // Offset=0xdc
 * Size=0x14` (research/xbox_symbols/misc.h line 27771, Id=3251) with eleven
 * variants, every one at offset 0x00 of the 0x14-byte member.  The variant is
 * selected by Item.info->type, and the GameCube code proves that selection
 * independently: ProcessItems (src/game/world/gauntworld.c) dispatches on
 * `type = it->info->type` and the case labels it uses -- 1, 2, 3, 5, 9, 0xA,
 * 0xC, 0xD -- reach exactly the field sets that the PDB's powerupdata,
 * containerdata, gendata, triggerdata, exitdata, obsticledata, rotdata and
 * sounddata name, matching the PDB's own `enum item_type` values
 * (ITEM_POWERUP=1, ITEM_CONTAINER=2, ITEM_GENERATOR=3, ITEM_TRIGGER=5,
 * ITEM_EXIT=9, ITEM_OBSTICLE=10, ITEM_TRANSPORTER=11, ITEM_ROTATOR=12,
 * ITEM_SOUND=13).
 *
 * A field below is TYPED only where a GameCube access proves its width and
 * signedness; the citation is on the member.  Everything else stays a sized
 * raw array naming the PDB field it stands for -- an unproven name is not a
 * recovery.  Byte offsets are relative to the start of the union (Item+0xDC).
 * ========================================================================== */

/* ITEM_POWERUP (info->type 1).  PDB powerupdata, misc.h Id=3317. */
typedef struct powerupdata {
    /* 0x00 */ u8  _pad00[4];   /* PDB: unsigned int properties - unproven   */
    /* 0x04 */ s32 value;       /* gold amount: gauntworld GrabPowerup reads
                                 * *(s32*)&b->data[4] for subtype ITEM_GOLD  */
    /* 0x08 */ u8  _pad08[4];   /* PDB: float duration - unproven            */
    /* 0x0C */ struct Item* container;  /* gauntworld DamageItem: guarded by
                                 * info->type == 1, passed to DeleteItem     */
    /* 0x10 */ s16 nograb;      /* gauntworld ProcessItems case 1: `> 0` then
                                 * `-= gFrameTicks`, a s16 countdown         */
    /* 0x12 */ u8  _pad12[2];   /* PDB: short dummy - unproven               */
} powerupdata; /* 0x14 */

/* ITEM_CONTAINER (info->type 2).  PDB containerdata, misc.h Id=3327. */
typedef struct containerdata {
    /* 0x00 */ s16 index;       /* gauntworld DamageItem case 2: indexes
                                 * gWorldInfo.iteminfo[] after a `>= 0` test */
    /* 0x02 */ s16 timer;       /* ProcessItems case 2: `- gFrameTicks`,
                                 * clamped at 0, then tested `& 8`           */
    /* 0x04 */ f32 yaw;         /* ProcessItems case 2: loaded into the yaw
                                 * slot of the CreateYPRMatrix argument      */
    /* 0x08 */ struct mbnode* attatch;  /* gauntworld EnemyPickupItem region:
                                 * passed to MBNodeSetParent as the parent   */
    /* 0x0C */ struct Item* contents;   /* same site stores the item it just
                                 * created here; ProcessItems case 2 walks it */
    /* 0x10 */ u8  _pad10[2];   /* PDB: short value - unproven               */
    /* 0x12 */ u8  _pad12[2];   /* PDB: short temp - unproven                */
} containerdata; /* 0x14 */

/* ITEM_GENERATOR (info->type 3).  PDB gendata, misc.h Id=3328.  Every field
 * is proven by ProcessItems's generator case in src/game/world/gauntworld.c. */
typedef struct gendata {
    /* 0x00 */ s16 etype;         /* `== -1` idle test; generate_enemy type  */
    /* 0x02 */ s8  numenemies;    /* compared against maxenemies, ++ per spawn*/
    /* 0x03 */ s8  maxenemies;
    /* 0x04 */ s8  num_generated; /* `& 1` alternation (ai 0x0E), `>= 3` (0x0C)*/
    /* 0x05 */ s8  tail;          /* previous spawn's gEnemies slot, linked
                                   * through Enemy.prev_enemy/next_enemy     */
    /* 0x06 */ s8  strength;      /* generate_enemy argument 3, sign-extended*/
    /* 0x07 */ s8  ai;            /* generate_enemy argument 5; 0x0C..0x0F   */
    /* 0x08 */ s16 counter;       /* stored from the wob scale as (s16)      */
    /* 0x0A */ u8  flags;         /* byte store of 0 on the ai 0x0C path     */
    /* 0x0B */ u8  interval;      /* read zero-extended into the wob scale   */
    /* 0x0C */ f32 genratio;      /* accumulated per spawn, wrapped at radius*/
    /* 0x10 */ f32 ang;           /* added to Enemy.genang_offset            */
} gendata; /* 0x14 */

/* ITEM_ENEMYINFO (info->type 4).  PDB enemydata, game.h Id=3325.  Proven by
 * ProcessEnemyItem in src/game/world/gauntworld.c. */
typedef struct enemydata {
    /* 0x00 */ s16 etype;       /* switch selector and generate_enemy type   */
    /* 0x02 */ s8  strength;    /* generate_enemy argument 3, sign-extended  */
    /* 0x03 */ s8  ai;          /* generate_enemy argument 5, sign-extended  */
    /* 0x04 */ u8  _pad04[4];   /* PDB: float ang - not read by any GC site  */
    /* 0x08 */ u32 flags;       /* the `& 1` spawn gate                      */
    /* 0x0C */ f32 rad;         /* scaled by gCurLevel->ene_visrad into
                                 * Enemy.sight and crit_inst+0xAD0           */
    /* 0x10 */ s16 interval;    /* scaled by sItemFloorYOffset into idle_time*/
    /* 0x12 */ s16 pickup;      /* sItems element index -> Enemy.gotitem     */
} enemydata; /* 0x14 */

/* ITEM_TRIGGER (info->type 5).  PDB triggerdata, misc.h Id=3294. */
typedef struct triggerdata {
    /* 0x00 */ struct worldobj* target;  /* ActivateSpecialTrigger drives its
                                 * flags/triggerstate/ptriggerstate/nodeptr  */
    /* 0x04 */ s16 flags;       /* ProcessItems case 5 tests 0x40/0x100/0x400 */
    /* 0x06 */ s8  id;          /* ActivateSpecialTrigger's `type` key; also
                                 * the tower level / garg argument           */
    /* 0x07 */ s8  nextid;      /* items.c LinkItemTriggers reads it as s8   */
    /* 0x08 */ struct Item* next;       /* items.c LinkItemTriggers stores the
                                 * successor here; case 5 fans playermask    */
    /* 0x0C */ u8  _pad0C[4];   /* PDB: float rad - unproven                 */
    /* 0x10 */ s16 idletime;    /* case 5: `> 0` then `-= gFrameTicks`       */
    /* 0x12 */ s16 camid;       /* case 5: `>= 0`, then indexes the camera
                                 * record array with stride 0x28             */
} triggerdata; /* 0x14 */

/* ITEM_TRAP (info->type 6).  PDB trapdata, misc.h Id=3333, size 0x8. No GC
 * access in the current source proves either field, so both stay raw. */
typedef struct trapdata {
    /* 0x00 */ u8 _pad00[4];    /* PDB: float damage                         */
    /* 0x04 */ u8 _pad04[2];    /* PDB: short interval                       */
} trapdata; /* 0x8 */

/* ITEM_EXIT (info->type 9).  PDB exitdata, misc.h Id=3329, size 0x8. */
typedef struct exitdata {
    /* 0x00 */ s16 wave;        /* ProcessItems case 9 reads it as s16 and
                                 * narrows it to u8 for a table index        */
    /* 0x02 */ u8  _align0[2];  /* PDB: unsigned char __align0[2]            */
    /* 0x04 */ s32 onexit;      /* case 9: a player bitmask, compared against
                                 * pmask and cleared with 0                  */
} exitdata; /* 0x8 */

/* ITEM_OBSTICLE (info->type 10).  PDB obsticledata, misc.h Id=3332. */
typedef struct obsticledata {
    /* 0x00 */ s16 subtype;    /* items.c ShowSafeRocks, guarded by
                                * info->type == 10, compares it as an s16
                                * against 0x29                              */
    /* 0x02 */ s16 strength;    /* EnemyItemCollision case 10 gates on `> 0`        */
    /* 0x04 */ s16 flash;       /* case 0xA: decremented, `== 1`, cleared    */
    /* 0x06 */ s16 timer;       /* case 0xA: `+= gFrameTicks`, wrapped 0x3C  */
    /* 0x08 */ f32 vel[3];      /* case 0xA writes three consecutive f32 from
                                 * dir[0..2] and integrates by gClockFrameStep*/
} obsticledata; /* 0x14 */

/* ITEM_TRANSPORTER (info->type 11).  PDB transdata, misc.h Id=3330, size 0xC.
 * All three fields are proven by MatchTransporters in src/game/world/items.c,
 * which is guarded by `info->type == 11` and addresses them as word indices
 * 0x37/0x38/0x39 off the Item (bytes 0xDC/0xE0/0xE4). */
typedef struct transdata {
    /* 0x00 */ s32 id;
    /* 0x04 */ s32 destid;
    /* 0x08 */ struct Item* dest;
} transdata; /* 0xC */

/* ITEM_ROTATOR (info->type 12).  PDB rotdata, misc.h Id=3290, size 0x10.
 * All four fields are proven by ProcessItems case 0xC. */
typedef struct rotdata {
    /* 0x00 */ struct worldobj* target;  /* YawMat3 is applied to its nodeptr*/
    /* 0x04 */ f32 speed;       /* multiplied by gFrameTicks into an angle   */
    /* 0x08 */ f32 delta;       /* the +/- limit curang is compared against  */
    /* 0x0C */ f32 curang;      /* accumulated by the per-frame angle        */
} rotdata; /* 0x10 */

/* ITEM_SOUND (info->type 13).  PDB sounddata, audio.h Id=3331. */
typedef struct sounddata {
    /* 0x00 */ f32 radius;      /* case 0xD: the attenuation range           */
    /* 0x04 */ s32 sound;       /* case 0xD: AudioSecretProc's sound argument*/
    /* 0x08 */ struct mbnode* parent;   /* case 0xD: GetWorldMat's node      */
    /* 0x0C */ s16 musicarea;   /* case 0xD: read as s16 into the sub select */
    /* 0x0E */ s16 active;      /* case 0xD: holds vmask / -vinst / 0 and is
                                 * tested both `< 0` and `> 0`               */
    /* 0x10 */ s16 fade;        /* case 0xD: AudioSecretProc's state argument*/
    /* 0x12 */ s16 flags;       /* PDB: short flags (no GC consumer)         */
} sounddata; /* 0x14 */

/* The union itself.  `raw` is NOT a PDB member: it is the byte view that the
 * not-yet-converted accesses in gauntworld.c, items.c and recorder.c still
 * use, kept so those sites stay byte-identical while their variants are
 * recovered one measured region at a time.  It is staged reconstruction debt,
 * not recovered source. */
typedef union itemdata {
    powerupdata   powerup;
    containerdata container;
    gendata       gen;
    enemydata     enemy;
    triggerdata   trigger;
    trapdata      trap;
    exitdata      exit;
    obsticledata  obsticle;
    transdata     trans;
    rotdata       rot;
    sounddata     sound;
    u8            raw[0x14];
} itemdata; /* 0x14 */

/* A live placed item instance.                                               */
typedef struct Item {
    /* 0x00 */ iteminfo* info;
    /* 0x04 */ OBJGRP objgrp;
    /* 0x6C */ u8 atree[0x48];
    /* 0xB4 */ f32 coll_offset[3];
    /* 0xC0 */ s16 ctriidx;
    /* 0xC2 */ s16 nctris;
    /* 0xC4 */ s16 active;
    /* 0xC6 */ s16 activetime;
    /* 0xC8 */ s8 action;
    /* 0xC9 */ s8 paction;
    /* 0xCA */ s8 daction;
    /* 0xCB */ s8 opener;
    /* 0xCC */ s8 minplayers;
    /* 0xCD */ s8 minoff;
    /* 0xCE */ u8 playermask;
    /* 0xCF */ s8 armor;
    /* 0xD0 */ s16 health;
    /* 0xD2 */ s16 gridnext;
    /* 0xD4 */ f32 visrad;
    /* 0xD8 */ f32 fxhittime;
    /* 0xDC */ itemdata data;   /* per-info->type union; see above */
} Item; /* 0xF0 */

/* ---- items.c globals (r13 / SDA-relative in the DOL) --------------------- */
extern Item* sItems;             /* pool base, alloc'd by ResetItems         */
extern s32   sWeaponsHandle;
extern void* sWeaponsBuf;
extern s32   sPowerupsHandle;
extern void* sPowerupsBuf;
extern s32   sItemFile0Handle;
extern void* sGoodWizObj;        /* level-zero item resource buffer */
#define sItemFile0Buf sGoodWizObj
extern s32   sItemFile1Handle;
extern void* sItemFile1Buf;
extern u32   sItemRandSeed;
/* NB: the "weapons"/"powerups" resource names are string literals in
 * LoadWeapons/LoadPowerups (-str readonly: <=8 bytes -> .sdata2/r2). */

/* ---- items.c public API ------------------------------------------------- */
void  InitItems(void);
void  ResetItems(void);
void  LoadItems(void);
void  SetupItemTexMods(void);
void  UnloadWeaponsPowerups(void);
void  LoadWeapons(void);
void  LoadPowerups(char* name);
void  SetupWeaponPowerupTexMods(void);
s32   RandItemIdx(s32 n, s32 mod, s32 advance);
void  InitItemInfoData(void);
struct mbnode* ItemGetNode(s32 idx);
Item* NewItemPtr(void);
Item* AddItem(void* a, void* b);
void  AddItemInstList(void);
Item* PlaceItem(s32 type, s32 level, char* name, void* matrix);
void  SetItem(Item* item, iteminst* instance, iteminfo* info, f32* matrix);
void  MatchTransporters(void);
void  AddLocatorInstList(void);
LookoutParam* FindLookoutParam(s32 id);
LookoutParam* FindClosestWaypoint(f32 maxDist, f32* pos, s32 all);
LookoutParam* NextWaypoint(LookoutParam* waypoint);
s32   ClosestStartPos(f32* pos);
s32   ShowCameras(s32 idx);
s32   ShowMilestones(s32 idx);
void  GetMilestonePos(s32 idx, f32* out);
void  update_player_milestone(struct Player* player);
void  RuneCamActivate(s32 idx);
void  WindowCamActivate(s32 idx);
void  SumnerCamActivate(s32 idx, s32 sub);
void  CrystalCamActivate(void);

#endif /* GAME_ITEM_H */

/* ---- end game/item.h ---- */
/* ---- from game/enemy.h ---- */
#ifndef GAME_ENEMY_H
#define GAME_ENEMY_H

/* types.h: already included above */
/* game/atree.h: already included above */

/* Gauntlet Dark Legacy - enemy record (the "Enemy" / ENEMY.OBJ struct).
 *
 * Reconstructed from the Xbox debug PDB (research/xbox_symbols/game.h,
 * `struct enemy` Size=0x394 Id=3245) with the sub-structs pulled from
 * research/xbox_symbols/{misc,graphics}.h.  Field names and offsets are the
 * real Midway source names.
 *
 * GameCube (GUNE5D) anchor:
 *   gEnemies    @0x80251C18  Enemy[25]  (stride 0x394, total size 0x5978)
 *   gNumEnemies @0x80344744  s32
 *
 * Offsets VERIFIED against the GC DOL asm (dtk-extracted game/enemy/enemy.o,
 * via tools/gdl/fnasm.py) in uncouple_enemy / do_enemies / generate_enemy:
 *   type        0x000  lwz  (== 0/E_SCORP, 29/E_GOLEM, gBossType compares)
 *   atree.root  0x06C  lwz  (non-null test before animate)
 *   state       0x0B4  lwz  (== 1/ACTIVE)
 *   action      0x0CC  stw  (result of AI dispatch)
 *   daction     0x0D0  stw  (0/1/3)
 *   coll_offset 0x230  lfs  (Y collision offset add)
 *   rad         0x238  lfs
 *   genang_off  0x258  stfs
 *   generator   0x290  lwz/stw (item*)
 *   algorithm   0x310  lha/sth (short)
 *   prev_enemy  0x334  lwz/stw (int)
 *   next_enemy  0x338  lwz/stw (int)
 * GC-vs-Xbox delta: NONE observed - the GC build uses the identical layout.
 * (On GC the array base is materialised as 0x80250E00 + 0xE18; 0x80250E00 is a
 * separate preceding global, and gEnemies == 0x80250E00 + 0xE18.)
 */

/* -- enemy type ids (research/xbox_symbols/misc.h enum e_e_tpye Id=... ) -- */
typedef enum e_e_tpye {
    E_SCORP = 0,   E_TROLL = 1,     E_DEMON = 2,      E_RAT = 3,
    E_GRUNT = 4,   E_KNIGHT = 5,    E_SNAKE = 6,      E_SORCERER = 7,
    E_MUMMY = 8,   E_SPIDER = 9,    E_LIZARDMAN = 10, E_TREEFOLK = 11,
    E_MAGGOT = 12, E_ZOMBIE = 13,   E_PLAGUE = 14,    E_WOLF = 15,
    E_ICE = 16,    E_WORM = 17,     E_DOG = 18,       E_SKELETON = 19,
    E_GHOST = 20,  E_ACID = 21,     E_HAND = 22,      E_IMP = 23,
    E_WARLOCK = 24, E_SKY = 25,     E_WHIRLWIND = 26, E_GARM2 = 27,
    E_NTYPES = 28, E_GOLEM = 29,    E_DEATH = 30,     E_IT = 31,
    E_GARGOYLE = 32, E_GENERAL = 33, E_DRAGON = 34,   E_CHIMERA = 35,
    E_DJINN = 36,  E_DRIDER = 37,   E_PBOSS = 38,     E_YETI = 39,
    E_WRAITH = 40, E_LICH = 41,     E_SKORNE1 = 42,   E_SKORNE2 = 43,
    E_GARM = 44,   E_MAXTYPES = 45
} e_e_tpye;

/* -- entity lifecycle state (research/xbox_symbols/misc.h enum state) -- */
typedef enum state {
    INACTIVE = 0, ACTIVE = 1,  SELECT = 2,        SELECTED = 3,
    ON_EXIT = 4,  ON_NEXT_LEVEL = 5, SLEEP = 6,   DECORATION = 7,
    DYING = 8,    ERROR = 9,   CONTINUE = 10,     INTOWER = 11
} state;

/* -- per-action animation entry (enemy_action_type indexes actionlist[]) -- */
typedef enum enemy_action_type {
    E_READY = 0,       E_START = 1,       E_TAUNT = 2,        E_WALK = 3,
    E_RUN = 4,         E_FLY = 5,         E_HOVER = 6,        E_LANDING = 7,
    E_WALKTOREADY = 8, E_READYTOWALK = 9, E_RUNTOREADY = 10,  E_READYTORUN = 11,
    E_ATTACK = 12,     E_ATTACK_R = 13,   E_ATTACK2 = 14,     E_ATTACK2_R = 15,
    E_ATTACK_PWR = 16, E_ATTACK_PWR_R = 17, E_ATTACK4 = 18,   E_ATTACK4_R = 19,
    E_ATTACK5 = 20,    E_ATTACK5_R = 21,  E_RUNATTACK = 22,   E_RUNATTACK2 = 23,
    E_THROW = 24,      E_THROW2 = 25,     E_THROW_FINISH = 26, E_THROWTOREADY = 27,
    E_HIT_REACT1 = 28, E_HIT_REACT2 = 29, E_HIT_REACT3 = 30,  E_GETUP = 31,
    E_DYING = 32,      E_NACTIONS = 33
} enemy_action_type;

/* forward decls for pointer-only members (defined by their own modules) */
struct mbnode;
struct Item;   /* include/game/item.h: the shipped tag is `Item` */
struct worldobj;
struct anode;
struct anodeinfo;
struct atreeseq;
struct animheader;
struct objanimheader;

/* -- OBJGRP (misc.h Id=2284, 0x68): world transform + collision block -- */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef struct OBJGRP {
    f32 worldmat[4][4];      /* 0x00 */
    f32 attn_pos[4];         /* 0x40 */
    f32 coll_pos[4];         /* 0x50 */
    struct mbnode *node;     /* 0x60 */
    s32 flags;               /* 0x64 */
} OBJGRP;                     /* size 0x68 */
#endif


/* -- E_ATTRIBUTES (misc.h Id=3246, 0x14): per-enemy combat attributes -- */
typedef struct E_ATTRIBUTES {
    f32 invspeed;            /* 0x00 */
    f32 fight;               /* 0x04 */
    f32 armor;               /* 0x08 */
    s32 damagetype;          /* 0x0C */
    s32 armortype;           /* 0x10 */
} E_ATTRIBUTES;              /* size 0x14 */

/* -- ACTIONANIM (graphics.h Id=3247, 0x08): anim range for one action -- */
typedef struct ACTIONANIM {
    s32 animidx;             /* 0x00 */
    s32 nframes;             /* 0x04 */
} ACTIONANIM;                /* size 0x08 */

/* -- skinfx (misc.h Id=3250, 0x18): skin/texture FX playback -- */
typedef struct skinfx {
    f32 nframes;             /* 0x00 */
    f32 frame;               /* 0x04 */
    f32 rate;                /* 0x08 */
    s32 texidx;              /* 0x0C */
    s32 repeat;              /* 0x10 */
    f32 ambientadd;          /* 0x14 */
} skinfx;                    /* size 0x18 */

/* ==================================================================== *
 *  Enemy - the active enemy record (0x394 / 916 bytes)                  *
 * ==================================================================== */
typedef struct Enemy {
    e_e_tpye type;                     /* 0x000 enemy type id            */
    OBJGRP objgrp;                     /* 0x004 world transform + coll   */
    atree atree;                       /* 0x06C animation tree instance  */
    state state;                       /* 0x0B4 lifecycle state          */
    E_ATTRIBUTES atts;                 /* 0x0B8 combat attributes        */
    s32 action;                        /* 0x0CC current action           */
    s32 daction;                       /* 0x0D0 desired/next action      */
    ACTIONANIM actionlist[33];         /* 0x0D4 per-action anim ranges   */
    struct mbnode *shadow;             /* 0x1DC shadow scene node        */
    s32 specialfx;                     /* 0x1E0                          */
    skinfx skinfx;                     /* 0x1E4 skin FX state            */
    s16 gridnext;                      /* 0x1FC spatial grid link        */
    s16 area;                          /* 0x1FE                          */
    f32 health;                        /* 0x200                          */
    s16 damage_count;                  /* 0x204                          */
    s16 org_lvl;                       /* 0x206 original level           */
    s32 attack_timer;                  /* 0x208                          */
    s32 stun_timer;                    /* 0x20C                          */
    f32 trans[3];                      /* 0x210 world position           */
    f32 flooroffset;                   /* 0x21C                          */
    f32 attn_offset[3];                /* 0x220                          */
    f32 coll_offset[3];                /* 0x22C                          */
    f32 rad;                           /* 0x238 collision radius         */
    f32 hht;                           /* 0x23C half height              */
    f32 pyr[3];                        /* 0x240 pitch/yaw/roll           */
    f32 ang;                           /* 0x24C facing angle             */
    f32 angbak;                        /* 0x250                          */
    f32 anghit;                        /* 0x254                          */
    f32 genang_offset;                 /* 0x258                          */
    f32 pushed[3];                     /* 0x25C knockback vector         */
    f32 pushang;                       /* 0x268                          */
    f32 pushmag2;                      /* 0x26C                          */
    s32 push_cnt;                      /* 0x270                          */
    s16 closest;                       /* 0x274 closest player index     */
    s16 prev_closest;                  /* 0x276                          */
    f32 close_dist;                    /* 0x278                          */
    f32 actual_dist;                   /* 0x27C                          */
    s16 moved;                         /* 0x280                          */
    s16 stopped;                       /* 0x282                          */
    s32 coll_pnum;                     /* 0x284 collided player number   */
    s32 coll_enenum;                   /* 0x288 collided enemy number    */
    struct Item *coll_ip;              /* 0x28C collided item            */
    struct Item *generator;            /* 0x290 owning generator/head    */
    f32 floory;                        /* 0x294                          */
    struct worldobj *floor_wobj;       /* 0x298                          */
    s32 floor_surf;                    /* 0x29C floor surface type       */
    f32 damage;                        /* 0x2A0 pending damage           */
    s32 damagetype;                    /* 0x2A4                          */
    f32 damagedir[3];                  /* 0x2A8                          */
    f32 fxhittime[5];                  /* 0x2B4                          */
    s32 fxhitidx;                      /* 0x2C8                          */
    s16 attack_index;                  /* 0x2CC                          */
    s16 attack_count;                  /* 0x2CE                          */
    s32 attack_flag;                   /* 0x2D0                          */
    s16 endurance;                     /* 0x2D4                          */
    s16 watchdog;                      /* 0x2D6                          */
    s16 birth_style;                   /* 0x2D8                          */
    s16 visible;                       /* 0x2DA                          */
    s16 visactive;                     /* 0x2DC                          */
    s16 recognized;                    /* 0x2DE                          */
    f32 dest[3];                       /* 0x2E0 AI destination           */
    f32 birth_pos[3];                  /* 0x2EC spawn position           */
    u32 sensor;                        /* 0x2F8                          */
    f32 view;                          /* 0x2FC view cone                */
    f32 sight;                         /* 0x300 sight range              */
    f32 xspd;                          /* 0x304                          */
    f32 zspd;                          /* 0x308                          */
    f32 prev_dir;                      /* 0x30C                          */
    s16 algorithm;                     /* 0x310 AI algorithm id          */
    s16 old_ai;                        /* 0x312                          */
    s16 prev_ai;                       /* 0x314                          */
    s16 mode1;                         /* 0x316                          */
    s16 mode2;                         /* 0x318                          */
    u8 pad0x31a[2];                    /* 0x31A alignment (Xbox __align0)*/
    s32 flag1;                         /* 0x31C                          */
    s32 flag2;                         /* 0x320                          */
    s32 counter1;                      /* 0x324                          */
    s32 counter2;                      /* 0x328                          */
    s32 skip_itemcol;                  /* 0x32C                          */
    u32 ai_flags;                      /* 0x330                          */
    s32 prev_enemy;                    /* 0x334 gen spawn-list prev      */
    s32 next_enemy;                    /* 0x338 gen spawn-list next      */
    s32 guard_mode;                    /* 0x33C                          */
    s32 guard_closest;                 /* 0x340                          */
    f32 guard_dist;                    /* 0x344                          */
    s32 plr_ms;                        /* 0x348                          */
    s32 ms_idx;                        /* 0x34C milestone index          */
    s32 max_msidx;                     /* 0x350                          */
    s32 route;                         /* 0x354                          */
    s32 dead_end;                      /* 0x358                          */
    s32 count;                         /* 0x35C                          */
    s32 lost;                          /* 0x360                          */
    s16 collided;                      /* 0x364                          */
    s16 stuck_count;                   /* 0x366                          */
    s32 operation_speed;               /* 0x368                          */
    s32 operation_count;               /* 0x36C                          */
    s32 lv;                            /* 0x370 level                    */
    s32 play;                          /* 0x374                          */
    f32 idle_time;                     /* 0x378                          */
    f32 idle_secs;                     /* 0x37C                          */
    f32 idle_frac;                     /* 0x380                          */
    struct Item *gotitem;              /* 0x384                          */
    s32 alpha;                         /* 0x388                          */
    f32 prev_frame;                    /* 0x38C                          */
    s32 anim_done;                     /* 0x390                          */
} Enemy;                               /* size 0x394 (916) */

/* -- module globals (GC GUNE5D) -- */
extern Enemy gEnemies[25];  /* 0x80251C18 active enemy records */
extern s32 gNumEnemies;     /* 0x80344744 number of active slots */

#endif /* GAME_ENEMY_H */

/* ---- end game/enemy.h ---- */


/* ===== shared declarations (from the camera_init_for_gamemode draft) ===== */
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct Vec3_80022DAC {
    f32 x;
    f32 y;
    f32 z;
} Vec3_80022DAC;

/* OBJGRP prefix used by camera projection.  The GC target accesses the
 * world-matrix translation row at +0x30 and the attention position at +0x40. */
typedef struct CameraObjectView {
    f32 worldmat[4][4];
    f32 attn_pos[4];
    f32 coll_pos[4];
    struct mbnode* node;
} CameraObjectView;

typedef struct CameraMilestone {
    f32 matrix[12];
    f32 position[3];
    u8 _pad3C[0x2C];
} CameraMilestone; /* 0x68 */

typedef struct CameraTarget {
    /* 0x00 */ s32 active;
    /* 0x04 */ CameraObjectView* object;
    /* 0x08 */ f32 position[3];
    /* 0x14 */ u8 _pad14[4];
    /* 0x18 */ f32 projectedTop[2];
    /* 0x20 */ f32 projectedBottom[2];
    /* 0x28 */ f32 limitedTop[2];
    /* 0x30 */ f32 limitedBottom[2];
} CameraTarget; /* 0x38 */

/* Aggregate companion to game/cameradata.h's CameraStateData.  It stays
 * FILE-LOCAL on purpose: it carries struct-typed members, which must never
 * enter a shared header (claim.law.embedded-struct-member-whole-tu-cascade).
 * Only do_camera and camera_init_for_gamemode still use it, and only through
 * genuine member access (state->cameras[i], state->targets) -- per
 * claim.law.typed-global-member-vs-view-cast-diverges that cast form is
 * evidence about the original source shape, not debt to remove.  Every other
 * site in this TU now spells the same addresses as offsetof() addends on the
 * raw base.  The layout constants come from the header so there is one
 * authority for them. */
typedef struct CameraStateView {
    u8 _pad00[CAMERA_STATE_CAMERAS_OFF];
    Camera cameras[6];
    CameraTarget targets[15];
} CameraStateView;

/* .bss: camera supervisor block (gCameraState) and the arrays laid out after it. */
typedef struct CameraStateHead {
    u8 _pad00[0x10];
    f32 yaw_hist[3];
    f32 start_wpos[3];
    f32 start_attn[3];
} CameraStateHead;
extern CameraStateHead gCameraState;
extern f32 gCameraTargetDepths[7];

/* .sdata */
s32 camera_change_enabled = 1;

/* .sbss */
s32 lbl_80344550;
s32 gCameraTargetPositionCount;
s32 gCameraTargetMode;
s32 gNumTransmitters;
s32 gCameraTargetCount;
s32 cur_cam_idx;
s32 cam_dir;
f32 supervisor_yaw;
f32 supervisor_pitch;
f32 cam_min_rad;
f32 cam_max_rad;
f32 cam_min_pitch;
s32 cam_screen_min_x;
s32 cam_screen_max_x;
s32 cam_screen_max_y;
s32 cam_screen_min_y;
s32 closest_trans1;
s32 closest_trans2;
s32 lock_transmitter;
f32 trans_ratio;
s32 camreset_mode;
s32 need_camreset;
s32 camreset_timer;
s32 lock_zoom_in;
s32 cam_start_event;
s32 cam_start_event_step;
f32 cam_spd;
s32 ignore_cam_limit;
s32 boss_target_added;
s32 SupervisorMode;
f32 HorzOffset;
f32 VertOffset;
s32 SupervisorTimer;
s32 supervisor_trans1;
s32 supervisor_trans2;
f32 gCameraWindowScaleX;
f32 gCameraWindowScaleY;
s32 WindowFudge;
s32 WindowBottom;
s32 WindowTop;
s32 WindowRight;
s32 WindowLeft;
s32 WindowBottomLim;
s32 WindowTopLim;
s32 WindowRightLim;
s32 WindowLeftLim;
s32 disp_find_exit;
s32 retarget_timer;
s32 stage_info_timer;
f32 shake_rad;
s32 shake_delay;
s32 shake_count;
s32 shake_priority;
s32 shaking;
s32 shake_type;
s32 lbl_80344474;
s32 trans_lock_timer;
s32 prev_transmitter;
f32 ld_max;
f32 trans_speed;
f32 ts_old;
f32 att_blend_ratio;
f32 att_unit_dp_old;
f32 att_unit_dy_old;
f32 att_unit_dp;
f32 att_unit_dy;
f32 ady;
f32 adp;
f32 att_move_yaw;
f32 att_move_pitch;
f32 att_move_yaw_vel;
f32 att_move_pitch_vel;
f32 att_face_yaw;
f32 att_face_pitch;
f32 att_face_yaw_vel;
f32 att_face_pitch_vel;
s32 attract_timer;
s32 attract_cam_mode;
s32 camhit_edge;
s32 camhit_edge_skip;
f32 stage_scale;
void* stageinst_blit;
f32 game_cam_pitch;
s32 pitch_dir;
s32 rot_dir;
s32 zoom_dir;
s32 yaw_timer;
s32 radius_changed;
s32 lbl_803443F0;


/* Address-taken workspace used by camera_mode_level.  Keeping both camera
 * matrices in one object reproduces the retail function's 0x198-byte frame. */
typedef struct CameraLevelScratch {
    u8 _pad00[0x0C];
    Vec3_80022DAC overheadDirection;        /* stack +0x18 */
    Vec3_80022DAC overheadPosition;         /* stack +0x24 */
    Vec3_80022DAC overheadAttention;        /* stack +0x30 */
    u8 _pad30[8];
    Vec3_80022DAC transmitterDirection;     /* stack +0x44 */
    Vec3_80022DAC transmitterPosition;      /* stack +0x50 */
    Vec3_80022DAC transmitterAttention;     /* stack +0x5C */
    u8 _pad5C[8];
    volatile f32 transmitterRoot;  /* stack +0x70 */
    u8 _pad68[8];
    Vec3_80022DAC levelDirection;           /* stack +0x7C */
    Vec3_80022DAC levelPosition;            /* stack +0x88 */
    Vec3_80022DAC levelAttention;           /* stack +0x94 */
    f32 normalizeLevel[3];         /* stack +0xA0 */
    u8 _padA0[0x14];
    f32 transmitterMatrix[16];     /* stack +0xC0 */
    u8 _padF4[0x0C];
    Vec3_80022DAC transformed;              /* stack +0x10C */
    u8 _pad10C[0x0C];
    Vec3_80022DAC offset;                   /* stack +0x124 */
    f32 overheadMatrix[16];        /* stack +0x130 */
    u8 _pad164[8];
} CameraLevelScratch; /* 0x16C; allocated at r1+0xC */

typedef struct CameraDebugScratch {
    f32 direction[3];              /* stack +0x18 */
    f32 position[3];               /* stack +0x24 */
    f32 attention[3];              /* stack +0x30 */
    f32 normalize[3];              /* stack +0x3C */
    volatile f32 root;             /* stack +0x48 */
    f32 desiredAttention[3];       /* stack +0x4C */
} CameraDebugScratch; /* 0x40; allocated above projected + pad */

/* Address-taken locals for camera_debug_supervisor.  The retail compiler
 * overlays the final saved player position on futurePosition. */
typedef struct CameraSupervisorScratch {
    u8 _pad00[0x14];
    volatile f32 movedRoot;          /* stack +0x44 */
    volatile f32 currentRoot;        /* stack +0x48 */
    f32 return4CurrentX;             /* stack +0x4C */
    f32 return4OldX;                 /* stack +0x50 */
    f32 return4CurrentY;             /* stack +0x54 */
    f32 return4OldY;                 /* stack +0x58 */
    f32 return3CurrentX;             /* stack +0x5C */
    f32 return3OldX;                 /* stack +0x60 */
    f32 return2CurrentY;             /* stack +0x64 */
    f32 return2OldY;                 /* stack +0x68 */
    s16 alternateProjected[2];       /* stack +0x6C */
    s16 projected[2];                /* stack +0x70 */
    u8 _pad68[0x30];
    f32 alternatePosition[3];        /* stack +0xA4 */
    u8 _padA4[8];
    f32 futurePosition[3];           /* stack +0xB8 */
} CameraSupervisorScratch; /* 0x94; allocated at r1+0x30 */

/* Partial view of mb_window.c's MBWINDOW (the live projection window; this
 * TU's .sbss pointer gMBCurWindow shares that global with game/world/newcam.c
 * (NcProjWindow: cam.mat/cam.pos at +0x64) and game/boss/bosscam.c (cam.pos
 * at +0x94/+0x98/+0x9C) -- only xcenter/ycenter (+0x008/+0x00C), the fields
 * this TU touches, per mb_window.c's own MBWINDOW typedef (the TU that owns
 * and types the full 0x1A8 struct); not invented. */
typedef struct CameraProjWindowView {
    u8  _pad00[0x008];
    f32 xcenter;   /* 0x008 */
    f32 ycenter;   /* 0x00C */
} CameraProjWindowView;

/* Local view of the "transmitter" record (extern gStartTransmitter; also
 * touched raw by game/boss/bosscam.c and game/anim/action.c, no shared
 * struct recovered project-wide yet).  Only the fields this TU reads/
 * writes: a s16 at +0x02 cleared before camera_collide_step (semantics
 * unconfirmed, left unk to avoid inventing a name), world position at
 * +0x04, and pitch/yaw/roll at +0x14 -- the 4-byte gap at +0x10 and the
 * leading 2 bytes are untouched by this TU. */
typedef struct CameraTransmitterView {
    u8  _pad00[2];
    s16 active;     /* 0x02; cleared before camera_collide_step */
    f32 wpos[3];   /* 0x04 world position */
    u8  _pad10[4];
    f32 pyr[3];    /* 0x14 pitch/yaw/roll */
} CameraTransmitterView;

/* (The former CameraLevelRecordView local view is gone: gCurLevel is now
 * declared with its real game/leveldata.h type, whose GC-verified `camera`
 * member sits at exactly the +0x60 the view reconstructed.) */

/* Address-taken roots and closest-point output used by camera_collide_step.
 * The gaps reproduce CAMERA.OBJ's 0x90-byte frame. */
typedef struct CameraCollideScratch {
    u8 _pad00[0x14];
    f32 finalAngle;                  /* stack +0x28 */
    volatile f32 closestRoot;        /* stack +0x2C */
    volatile f32 segmentRoot;        /* stack +0x30 */
    volatile f32 distanceRoot;       /* stack +0x34 */
    f32 verticalDifference;          /* stack +0x38 */
    u8 _pad2C[4];
    f32 closest[3];                  /* stack +0x40 */
    u8 _pad3C[12];
} CameraCollideScratch;

/* Camera field access (no full struct recovered; stride 0x18C). */
#define CAM_F32(c, off) (*(f32*)((u8*)(c) + (off)))
#define CAM_YAW_OFF 0xA8 /* yaw angle field used by camera_approach_yaw */

/* angle wrapping constants (double, to mirror the sdata2 pool)
 * The retail pool holds the 10-digit decimal literals, not full-precision
 * pi: 3.141592654 = 0x400921FB54524550 (3.141592654) against
 * 0x400921FB54442D18 (M_PI).  Nothing in the toolchain scores a pool
 * datum, so the wrong spelling was invisible. */
#define CAM_PI  3.141592654
#define CAM_2PI 6.283185308
/* per-frame turn/oscillation rates recovered from the sdata2 pool */
#define CAM_TURN_RATE_2DEG 0.03489724 /* 0.034906585044444445 (~2 deg) */
#define CAM_TURN_RATE_1DEG 0.017453292522222223 /* 0.017453292522222223 (~1 deg) */
#define SHAKE_FREQ         0.6632251158444444 /* 0.6632251158444444 = 38 deg at CAM_PI */

/* --- camera shake state (CAMERA.OBJ .sbss globals, names from PDB) --- */
extern s32 shake_type;      /* 0x80344478 */
extern s32 shaking;         /* 0x8034447C */
extern s32 shake_priority;  /* 0x80344480 */
extern s32 shake_count;     /* 0x80344484 */
extern s32 shake_delay;     /* 0x80344488 */
extern f32 shake_rad;       /* 0x8034448C */

/* --- shared globals referenced by this window (names kept from codebase) --- */
extern u32 gFrameTicks;    /* integer frame delta (shared w/ auxscreen.c) */
extern s32 gGameBusy;    /* shake pause flag A (shared w/ sndfx.c) */
extern s32 gGameplayPauseTimer;
extern s32 camera_change_enabled;    /* camera-active gate (checked by do_camera too) */

/* camera_request_change latch (camera-internal state, purpose unconfirmed) */
extern s32 camreset_timer;    /* running-max request value */
extern s32 need_camreset;    /* request-pending flag */
extern s32 camreset_mode;    /* request mode */
extern f32 cam_spd;    /* blend ratio (compared vs 0.9) */
extern CameraStateHead gCameraState;   /* camera supervisor state; gCameras begins at +0xC8 */
#define gCameraStateRaw ((u8 *)&gCameraState)
extern s32 gGameMode;
extern s32 gNumTransmitters;
extern s32 gScriptedCameraState;
extern s32 level_intro_state;
extern s32 gBossType;
extern s32 boss_target_added;
extern s32 ignore_cam_limit;
extern s32 rot_dir;
extern s32 cam_dir;
extern s32 cur_cam_idx;
extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 lock_transmitter;
extern s32 closest_trans2;
extern s32 closest_trans1;
extern s32 sNumTriggerCameras;
extern s32 flyby_cam_time;
extern s32 flyby_orbit;
extern s32 pitch_dir;
extern s32 prev_transmitter;
extern s32 trans_lock_timer;
extern s32 supervisor_trans2;
extern s32 supervisor_trans1;
extern s32 SupervisorMode;
extern s32 radius_changed;
extern s32 yaw_timer;
extern f32 supervisor_yaw;
extern f32 supervisor_pitch;
extern f32 cam_min_pitch;
extern f32 trans_ratio;
extern f32 game_cam_pitch;
extern f32 att_unit_dy;
extern f32 att_blend_ratio;
extern f32 att_unit_dy_old;
extern f32 att_unit_dp;
extern f32 att_unit_dp_old;
typedef struct CombatTriggerCamera {
    s8  attract;      /* 0x00 */
    u8  delay;      /* 0x01 */
    s16 active;       /* 0x02 */
    f32 x;           /* 0x04 */
    f32 y;           /* 0x08 */
    f32 z;           /* 0x0C */
    u8  _pad10[4];   /* 0x10 */
    f32 pitch;       /* 0x14 */
    f32 yaw;         /* 0x18 */
    u8  _pad1C[0xC]; /* 0x1C */
} CombatTriggerCamera; /* 0x28 */
extern CombatTriggerCamera sTriggerCameras[];
extern Player gPlayers[4];   /* game/player.h; stride 0x335C verified */
extern level_data* gCurLevel;
extern u8* gStartTransmitter;
/* gWorldInfo: see game/worldinfo.h (GC-verified WorldInfo, worldmin/worldmax
 * at +0x18/+0x24 confirmed against this TU's own target disassembly). */
extern s32 gNumEnemies;
extern s32 camhit_edge_skip;
extern s32 attract_cam_mode;
extern s32 attract_timer;
extern s32 cam_start_event_step;
extern s32 cam_start_event;
extern f32 gClockFrameStep;
extern s32 lock_zoom_in;
extern s32 retarget_timer;
extern s32 wave_end_state;
extern s32 level_intro_state;
extern s32 zoom_dir;
extern void* stageinst_blit;
extern f32 ts_old;
extern f32 att_face_pitch_vel;
extern f32 att_face_yaw_vel;
extern f32 att_face_pitch;
extern f32 att_face_yaw;
extern f32 adp;
extern f32 ady;
extern f32 trans_speed;
extern f32 ld_max;
extern f32 cam_max_rad;
extern s32 cam_screen_min_y;
extern s32 cam_screen_max_y;
extern s32 cam_screen_max_x;
extern s32 cam_screen_min_x;
extern s32 gCamTargetItemIdx;
extern s32 lbl_80344A28;
extern u8* gMBCurWindow;
extern f32 gCameraTargetPositions[9][3];
extern f32 gDefaultPlayerPosition[3];

/* --- external projection / math helpers (G3D / pb layer) --- */
void MBWorldToScreen(f32* out_xy, void* world_pos);                   /* screen projection (INT path) */
void MBWindowProject(f32* world_pos, f32* camera_matrix, f32* out_eye,
                     s16* out_xy);
f32  FixAngle(f32 rad);                                            /* angle wrap/reduce for sin/cos */
f32  SlowNormalVector(f32* vector);
void CopyMat3(const f32* src, f32* dst);
/* CAMERA.OBJ uses the PS2-facing float trig ABI despite the MSL symbol names. */
extern f32 sin(f32 x);
extern f32 cos(f32 x);
extern f64 __frsqrte(f64 x);
extern f64 __fabs(f64 x);
extern f32 atan2(f32 y, f32 x);
extern const f32 gYAxis[3];
extern const f32 gZAxis[3];
extern const f32 gNegZAxis[3];
extern const f32 gIdentityMatrix[];
extern CameraMilestone sMilestones[];

f32 FloorPos(f32* pos, s32 mode, f32 def, f32 radius);
f32 fqdist(f32 x, f32 y);
int find_next_milestone(int milestone, f32 turnLimit);
f32 get_yaw(f32* to, f32* from);
void CreateYPRMatrix(f32* matrix, const f32* angles);
void WorldVector(const f32* vector, f32* out, const f32* matrix);
void StandardCamera_8002B828(s32 camIdx);
f32 PointLineColl(f32* point, f32* from, f32* to, f32* closest);
f32 AddAngle(f32 angle, f32 amount);
f32 SubAngle(f32 angle, f32 amount);
f32 get_pitch(f32* from, f32* to);
void get_attn_pos_8002C9A8(s32 camIdx, f32* out);
s32 init_game_cam(s32 camIdx);
s32 MoveCam_walk_8002A024(s32 camIdx);
void cam_orient_to_80029E8C(s32 camIdx);
int PlayerOnMovingObject(void);
void ProcCamera_8002E548(s32 camIdx, s32 mode);
void screen_limitation(void);
void MBCameraUpdate(f32* position, f32* matrix);
void MBRemoveBlit(void* blit);
void AverageCameraTargetPosition_8002A890(f32* out);
void calc_cam_pyr_8002A97C(s32 camIdx, s32 resetDelta);
void get_cam_wpos_8002ABE0(s32 camIdx);
s32 adjust_radius_8002B2D4(s32 camIdx);
void CopyCam(void* source, void* destination);
void UpdatePlayerWorldMat(void* player, s32 anchor);
void init_stage_info(void);
void DiffRate_8002951C(s32 camIdx);
void UpdateObjAttnOffset(struct OBJGRP* group, f32* offset);
s32 MBScreenHeight(void);
s32 MBScreenWidth(void);

f32 camera_approach_yaw(void* cam, f32 target);
f32 camera_lerp_yaw(f32 current, f32 target);
void camera_orbit_update(s32 camIdx);
s32 camera_collide_step(s32 camIdx, f32 blendThreshold);
void LookInDirection(f32* dir, f32* matrix);
void DoShake(f32* position, f32* attention);
void* DrawTextKeepScale(s32 x, s32 y, s32 font, u32 color, f32 scale, char* str);
int DrawStringText(s32 x, s32 y, u32 flags, u32 color, s32 text, s32 param, ...);
BOOL CameraCollide(void* from, void* to);
void camera_init_for_gamemode(s32 camIdx);
void camera_run_mode(s32 camIdx);
void camera_mode_follow(s32 camIdx);
void camera_mode_target(s32 camIdx);
void camera_mode_dest(s32 camIdx);
void camera_mode_spin(s32 camIdx);
void camera_mode_orbit(s32 camIdx);
static inline void LevelBoundAdd(f32 *d, f32 *s, f32 x, f32 y, f32 z) {
    d[0] = s[0] + x;
    d[1] = s[1] + y;
    d[2] = s[2] + z;
}

void camera_mode_level(s32 reset);
s32 debug_camera_pos(s32 lastPlayer);
s32 camera_debug_supervisor(s32 playerIndex, f32* movementDelta);


/* gCameras[6] is declared in game/camera.h (@0x8023F8D0, stride 0x18C). */









/* .data (0x80118B60): yaw offsets per stage quadrant, then the debug name
 * tables screen_limitation prints, then the boss-type camera-mode map. */
static f32 yaw_off[4] = { 0.0f, 1.5707964f, 3.1415927f, -1.5707964f };
static char *obj_type_names[14] = {
    "RANDOM", "POWERUP", "CONTAINER", "GENERATOR", "ENEMYINFO", "TRIGGER", "TRAP",
    "DOOR", "DAMAGETILE", "EXIT", "OBSTACLE", "TRANSPORTER", "ROTATOR", "SOUND"
};
static char *obj_sub_names[59] = {
    "RANDOM", "GOLD", "KEY", "FOOD", "POTION", "WEAPON", "ARMOR", "SPEED", "MAGIC", "SPECIAL",
    "RUNESTONE", "", "", "", "", "", "", "", "", "",
    "BRIDGEPAD", "DOORPAD", "BRIDGESW", "DOORSW", "ACTIVESW", "ELEVPAD", "ELEVSW", "LIFTPAD", "LIFTSW", "LIFTEND",
    "", "", "", "", "", "", "", "", "", "",
    "FALLING", "SAFEROCK", "WALL", "BARREL", "EXP BARREL", "POI BARREL", "CHEST", "CHEST GOLD", "CHEST SLVR",
    "FALLING2SECRET", "", "", "", "", "", "", "", "", ""
};
static char *door_status[3] = { "CLOSED", "OPENING", "OPEN" };
static s32 obj_type_class[14] = { 5, 1, 2, 4, 0, 2, 1, 3, 5, 6, 7, 8, 9, 10 };
static s32 boss_cam_mode[8] = { 12, 12, 12, 10, 12, 12, 12, 12 };

/* ===== auto/text_80022734.c ===== */
#pragma push
typedef struct Vec4_80022734 {
    f32 x, y, z, w;
} Vec4_80022734;

void get_screen_pos(s32 arg0, s32 *arg1, s32 *arg2, void *arg3) {
    Vec4_80022734 sp18;

    MBWorldToScreen(&sp18.x, arg3);
    *arg1 = (s32) sp18.x;
    *arg2 = (s32) sp18.y;
}
#pragma pop

/* ===== auto/text_80022794.c ===== */
#pragma push

#pragma push
void get_actual_screen_pos(s32 arg0, f32 *arg1, f32 *arg2, s32 arg3) {
    s16 pos[2];

    MBWindowProject((f32 *)arg3, &gCameras[arg0].mat[0][0], 0, pos);
    *arg1 = pos[0];
    *arg2 = pos[1];
}
#pragma pop
#pragma pop

/* ===== auto/text_80022824.c ===== */
#pragma push
typedef struct Vec3 {
    f32 x, y, z;
} Vec3;

void LookInDirection(f32 *d, f32 *mtx) {
    Vec3 *dir = (Vec3 *)d;
    Vec3 *right = (Vec3 *)mtx;
    Vec3 *up = (Vec3 *)(mtx + 4);
    Vec3 *fwd = (Vec3 *)(mtx + 8);

    fwd->x = dir->x;
    fwd->y = dir->y;
    fwd->z = dir->z;
    if (SlowNormalVector((f32 *)fwd) < 0.001) {
        CopyMat3(gIdentityMatrix, mtx);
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

/* ===== auto/text_800229D0.c ===== */
#pragma push
extern s32 camera_change_enabled;
extern s32 radius_changed;
extern s32 yaw_timer;
extern s32 SupervisorMode;
extern s32 cur_cam_idx;
extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;

typedef struct CameraView_800229D0 {
    /* 0x000 */ s32 active;
    /* 0x004 */ f32 mtx[12];
    /* 0x034 */ f32 pos[3];
    /* 0x040 */ u8 _pad40[0xAC];
    /* 0x0EC */ s32 c_mode;
    /* 0x0F0 */ u8 _padF0[0x9C];
} CameraView_800229D0;

typedef struct CameraTargetView_800229D0 {
    /* 0x00 */ s32 state;
    /* 0x04 */ s32 obj;
    /* 0x08 */ u8 _pad08[0x10];
    /* 0x18 */ f32 scr[4][2];
} CameraTargetView_800229D0;

typedef struct CameraStateView_800229D0 {
    /* 0x000 */ u8 _pad00[0xC8];
    /* 0x0C8 */ CameraView_800229D0 cams[6];
    /* 0xA10 */ CameraTargetView_800229D0 ents[15];
} CameraStateView_800229D0;

static inline void updateCams_800229D0(CameraView_800229D0 *cam) {
    s32 i;
    for (i = 0; i < 6; i++, cam++) {
        if (cam->active == 1) {
            if ((gGameBusy | gGameplayPauseTimer) == 0) {
                radius_changed = 0;
                camera_init_for_gamemode(i);
                camera_run_mode(i);
            }
            if (cam->c_mode != 0) {
                ProcCamera_8002E548(i, SupervisorMode);
            }
        }
    }
}

void do_camera(void) {
    CameraStateView_800229D0 *mgr = (CameraStateView_800229D0 *)gCameraStateRaw;
    f32 *view;
    f32 unused[2];

    camera_change_enabled = PlayerOnMovingObject() ? 0 : 1;
    view = mgr->cams[0].mtx;
    {
        s32 i;
        CameraTargetView_800229D0 *ent;
        for (ent = mgr->ents, i = 0; i < 15; i++, ent++) {
            if (__abs(ent->state) == 1) {
                s16 a[2];
                s16 b[2];
                MBWindowProject((f32 *)(ent->obj + 0x40), view, 0, a);
                ent->scr[0][0] = a[0];
                ent->scr[0][1] = a[1];
                if (ent->scr[0][0] < -2000.0) {
                    ent->scr[0][0] = -2000.0f;
                } else if (ent->scr[0][0] > 2000.0) {
                    ent->scr[0][0] = 2000.0f;
                }
                if (ent->scr[0][1] < -2000.0) {
                    ent->scr[0][1] = -2000.0f;
                } else if (ent->scr[0][1] > 2000.0) {
                    ent->scr[0][1] = 2000.0f;
                }
                MBWindowProject((f32 *)(ent->obj + 0x30), view, 0, b);
                ent->scr[1][0] = b[0];
                ent->scr[1][1] = b[1];
                if (ent->scr[1][0] < -2000.0) {
                    ent->scr[1][0] = -2000.0f;
                } else if (ent->scr[1][0] > 2000.0) {
                    ent->scr[1][0] = 2000.0f;
                }
                if (ent->scr[1][1] < -2000.0) {
                    ent->scr[1][1] = -2000.0f;
                } else if (ent->scr[1][1] > 2000.0) {
                    ent->scr[1][1] = 2000.0f;
                }
            }
        }
    }
    radius_changed = 0;
    if ((gGameBusy | gGameplayPauseTimer) == 0 && yaw_timer > 0) {
        yaw_timer -= (s32)gFrameTicks;
    }
    updateCams_800229D0(mgr->cams);
    {
        CameraTargetView_800229D0 *ent;
        s32 i;
        for (ent = mgr->ents, i = 0; i < 15; i++, ent++) {
            if (__abs(ent->state) == 1) {
                s16 c[2];
                s16 d[2];
                MBWindowProject((f32 *)(ent->obj + 0x40), view, 0, c);
                ent->scr[2][0] = c[0];
                ent->scr[2][1] = c[1];
                if (ent->scr[2][0] < -2000.0) {
                    ent->scr[2][0] = -2000.0f;
                } else if (ent->scr[2][0] > 2000.0) {
                    ent->scr[2][0] = 2000.0f;
                }
                if (ent->scr[2][1] < -2000.0) {
                    ent->scr[2][1] = -2000.0f;
                } else if (ent->scr[2][1] > 2000.0) {
                    ent->scr[2][1] = 2000.0f;
                }
                MBWindowProject((f32 *)(ent->obj + 0x30), view, 0, d);
                ent->scr[3][0] = d[0];
                ent->scr[3][1] = d[1];
                if (ent->scr[3][0] < -2000.0) {
                    ent->scr[3][0] = -2000.0f;
                } else if (ent->scr[3][0] > 2000.0) {
                    ent->scr[3][0] = 2000.0f;
                }
                if (ent->scr[3][1] < -2000.0) {
                    ent->scr[3][1] = -2000.0f;
                } else if (ent->scr[3][1] > 2000.0) {
                    ent->scr[3][1] = 2000.0f;
                }
            }
        }
    }
    screen_limitation();
    MBCameraUpdate(mgr->cams[cur_cam_idx].pos, mgr->cams[cur_cam_idx].mtx);
}
#pragma pop

/* ===== auto/text_80022DAC.c ===== */
#pragma push
/* auto/text_80022DAC.c: camera_init_for_gamemode from sabishii-bit's draft of camera_init_for_gamemode (game/world/camera.c): their file with the other functions removed, names mapped to this project's symbols. */

#define CLAMP_PROJECTED(field_)                                                \
    do {                                                                       \
        if ((f64)(field_) < -2000.0) {                                        \
            (field_) = -2000.0f;                                               \
        } else if ((f64)(field_) > 2000.0) {                                  \
            (field_) = 2000.0f;                                                \
        }                                                                      \
    } while (0)



#undef CLAMP_PROJECTED

/* These setters are macro-expanded at each state-machine arm.  The retail
 * source did the same, which deliberately leaves duplicated blocks. */
#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam_mode[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) gScriptedCameraState = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (gGameMode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        gCameraTargetPositionCount = 0;                                       \
        gCameraTargetMode = (targetMode_);                                    \
        lock_transmitter = -1;                                                    \
        gScriptedCameraState = 0;                                             \
        return;                                                               \
    } while (0)

static inline s32 camera_set_modes(Camera* cam, s32 a, s32 c)
{
    s32 changed = 0;

    if (cam->c_mode != c) {
        cam->pc_mode = cam->c_mode;
        changed |= 1;
        cam->c_mode = (CAM_MODE)c;
    }
    if (a != cam->a_mode) {
        cam->pa_mode = cam->a_mode;
        changed |= 2;
        cam->a_mode = (ATN_MODE)a;
    }
    return changed;
}

static inline void camera_set_modes_idx(CameraStateView* state, s32 idx, s32 c, s32 a)
{
    Camera* cam = &state->cameras[idx];

    if (cam->c_mode != c) {
        cam->pc_mode = cam->c_mode;
        cam->c_mode = (CAM_MODE)c;
    }
    if (a != cam->a_mode) {
        cam->pa_mode = cam->a_mode;
        cam->a_mode = (ATN_MODE)a;
    }
    cam->state = 0;
}

/* Select the camera/attention modes required by the current game state. */
void camera_init_for_gamemode(s32 camIndex)
{
    CameraStateView* state = (CameraStateView*)gCameraStateRaw;
    Camera* cam = &state->cameras[camIndex];
    s32 changed;
    s32 bossType;
    s32 bossIndex;

    switch (gGameMode) {
    case MG_PLAYER_SELECT:
    case MG_WORLD_SELECT:
    case MG_SHOP:
    case MG_LEVEL_ADVANCE:
    case MG_ENDING:
    case MG_STATS:
    case MG_GWIZ_SPEECH:
    case MA_INSTRUCT:
    case MA_DEMO:
    case MA_HSTABLE:
    case MA_VIEWMENU:
        return;
    case MG_ROUND_START:
    case MG_PLAY:
    case MG_OVER:
        goto gameplay_mode;
    case MA_FLYBY:
        if (camIndex == 0) {
            switch (cam->mode) {
            case 0:
            case 1:
                gFrameTicks = 1;
                cam->mode++;
                break;
            default:
                break;
            }
            gScriptedCameraState = 0;
            return;
        }
        if (camIndex != 1) return;
        camera_set_modes_idx(state, 1, CAM_OFF, state->cameras[1].a_mode);
        cur_cam_idx = 0;
        return;
    default:
        goto general_mode;
    }

gameplay_mode:
    if (camIndex != 0) return;
    if (level_intro_state != 0) return;
    bossType = gBossType;
    if (bossType >= 0 && boss_target_added != 0) {
        bossIndex = bossType - 0x22;
        switch (bossType) {
        case 0x22:
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
        case 0x2A:
        case 0x2B:
            goto specialized_boss;
        default:
            goto normal_boss;
        }
normal_boss:
        CAMERA_SET_TABLE_MODE(cam);
specialized_boss:
        if (boss_target_added != 0 && gCameraTargetCount >= 2) {
            CAMERA_SET_TABLE_MODE(cam);
        }
        CAMERA_SET_GAME_MODE(cam, 8);
    }
    CAMERA_SET_GAME_MODE(cam, 5);

general_mode:
    if (camIndex == 0) {
        changed = 0;
        if (cam->c_mode != CAM_FREE) {
            cam->pc_mode = cam->c_mode;
            changed |= 1;
            cam->c_mode = CAM_FREE;
        }
        if (cam->a_mode != ATN_FREE) {
            cam->pa_mode = cam->a_mode;
            changed |= 2;
            cam->a_mode = ATN_FREE;
        }
        if (changed != 0) gScriptedCameraState = 0;
        return;
    }
    if (cam->c_mode != CAM_FREE) {
        cam->pc_mode = cam->c_mode;
        cam->c_mode = CAM_FREE;
    }
    if (cam->a_mode != ATN_FREE) {
        cam->pa_mode = cam->a_mode;
        cam->a_mode = ATN_FREE;
    }
}
#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE

/*
 * Run the active camera/attention mode.  The original source kept each
 * mode's scratch vectors separate, which is why the local arrays below are
 * intentionally not shared between the switch arms.
 */
#pragma opt_propagation off

#pragma opt_propagation reset

/* Keep the rendered view in sync with the simulation camera.  CAMERA.OBJ
 * expands this sequence at each early-out and transition arm. */
#define FOLLOW_RENDER(camIndex_, cam_, position_, attention_, direction_)      \
    do {                                                                       \
        (position_).x = (cam_)->wpos[0];                                       \
        (position_).y = (cam_)->wpos[1];                                       \
        (position_).z = (cam_)->wpos[2];                                       \
        (attention_).x = (cam_)->attn[0];                                     \
        (attention_).y = (cam_)->attn[1];                                     \
        (attention_).z = (cam_)->attn[2];                                     \
        StandardCamera_8002B828(camIndex_);                                    \
        DoShake((f32*)&(position_), (f32*)&(attention_));                    \
        (direction_).x = (attention_).x - (position_).x;                       \
        (direction_).y = (attention_).y - (position_).y;                       \
        (direction_).z = (attention_).z - (position_).z;                       \
        LookInDirection((f32*)&(direction_).x, (u32)&(cam_)->mat[0][0]);        \
    } while (0)

#define FOLLOW_NORMALIZE_POSITION(cam_, vector_, radius_)                     \
    do {                                                                       \
        (radius_) = (cam_)->radius;                                            \
        (vector_)[0] = (cam_)->wpos[0] - (cam_)->attn[0];                     \
        (vector_)[1] = (cam_)->wpos[1] - (cam_)->attn[1];                     \
        (vector_)[2] = (cam_)->wpos[2] - (cam_)->attn[2];                     \
        SlowNormalVector((f32*)(vector_));                                     \
        (cam_)->wpos[0] = (cam_)->attn[0] + (vector_)[0] * (radius_);         \
        (cam_)->wpos[1] = (cam_)->attn[1] + (vector_)[1] * (radius_);         \
        (cam_)->wpos[2] = (cam_)->attn[2] + (vector_)[2] * (radius_);         \
    } while (0)

#define backup                   ((Camera*)(state + CAMERA_STATE_CAMERAS_OFF + 5 * CAMERA_STATE_CAMERA_STRIDE))
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateData, reticle_pos[0])))


#undef backup
#undef followPositions
#undef FOLLOW_NORMALIZE_POSITION
#undef FOLLOW_RENDER







/* Earlier CAMERA.OBJ form of DiffRate, including the no-transmitter path. */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset




#pragma opt_common_subs off

#pragma opt_common_subs on





/*
 * camera_approach_yaw -- rate-limit the camera's yaw field (cam+0xA8) toward
 * `target`, wrapping through the shortest arc, at up to ~2 degrees per frame
 * step (scaled by the frame delta).  Returns the new yaw; the caller stores
 * it back.  Snaps to the target once within one step.
 */
#pragma opt_propagation off

#pragma opt_propagation reset



#pragma opt_common_subs off

#pragma opt_common_subs on

#pragma opt_common_subs off


#define CAMERA_LATCH_CHANGE()                                              \
    do {                                                                   \
        camreset_mode = 1;                                                  \
        need_camreset = 1;                                                  \
        if (camreset_timer < 60) {                                           \
            camreset_timer = 60;                                             \
        }                                                                  \
        if ((f64)cam_spd < 0.9) {                            \
            camreset_timer = 0;                                              \
        }                                                                  \
    } while (0)

#define CAMERA_SUPERVISOR_ABS(field, value)                                \
    (scratch.field = (value),                                              \
     *(u32*)&scratch.field &= 0x7FFFFFFF, scratch.field)



#undef CAMERA_LATCH_CHANGE
#undef CAMERA_SUPERVISOR_ABS
#pragma opt_common_subs on

/* ------------------------------------------------------------------ */
/* CAMERA.OBJ tail, 0x8002951C..0x8002EFE8 (previously carried by combat.c). */
/* ------------------------------------------------------------------ */

extern plyr_data* gPlyrData[];
extern CameraTarget gCameraTargets[15];
extern f32 gRecorderCameraPosition[3];

extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 gClockFrameNumber;
extern f32 gGameTime;
extern f32 gClockTime;
extern s32 InfFrame;
extern s32 sLastVBlankCounter;
extern f32 gClockFrameReciprocal;
extern f32 gClockFrameStep;
extern f32 gClockPreviousTime;
extern s32 sLastTimerCount;
extern u32 sLastFrameTime;
extern s32 sClockAccumulator;
extern u32 gClockElapsedTime;
extern u32 gClockCurrentTime;
extern s32 gClockStepTicks;

extern u32 pbLoad;
extern s32 gGameBusy;
extern s32 options_state;
extern s32 gGameplayPauseTimer;
extern s32 gModalRenderDepth;
extern s32 gGameMode;
extern s32 gNumEnemies;
extern s32 gBossType;

typedef struct ClockInputWords {
    s32 buttons;
    s32 flags;
} ClockInputWords;

typedef union ClockInputPair {
    u64 both;
    ClockInputWords word;
} ClockInputPair;

extern ClockInputPair gControllerButtons;
extern ClockInputPair sPreviousFlags;
extern s32 sFlags;
extern s32 sPreviousFlagsLo;
extern Player gPlayers[];

typedef struct MissileInfo {
    u32 damageType;
    f32 damage;
    f32 speed;
    f32 collisionRadius;
    f32 hitRadius;
    f32 angularVelocity[3];
    f32 weight;
    s32 hitEffect;
    s32 hitSound;
    s32 wallSound;
} MissileInfo;

typedef struct MissileTreeInfo {
    void* throwHeader;
    u32 throwFlags;
} MissileTreeInfo;

typedef struct MissileDescription {
    char throwDescription[4];
    char throwLevel[11];
    u8 _pad0F;
    u32 flags;
} MissileDescription;

extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void* WeapHoldFxTree[4][5];
extern void* FamiliarSpit[5];
extern void* FamiliarTree[4][2];
extern void* EnemyMissileTree[28][3];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern void* BallistaTree;
extern void* BossElecTree;
extern void* BossAcidTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* WingsTree;
extern void* PojoTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern s32 WeaponStreakTex;
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern char EnemyMissileDesc[3][8];
extern MissileDescription PlayerMissileDesc[16];
extern char DmgTypeDesc[5][8];

/* cross-TU references */
void CopyMat4(f32* src, f32* dst);
extern f64 __frsqrte(f64 x);
extern f32 atan2(f32 y, f32 x);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
f32 smallsqrt(f32 value);
f32 NormalVector2D(f32* v);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 depth);
u32 pbGetTime(void);
void MBWindowZoom(f32 zoom);
void ErrorPrintf(char* format, ...);
void FatalError(char* format, s32 code);
void* EnemyTypePrefix(s32 enemyType);
void* AtreeMatch(void* tree, char* name, s32 required);
void DeleteItem(void* item, s32 immediate);
extern void* memset(void* dst, int value, size_t size);

/* stage-info banner (combat.c title-card display) */
extern level_data* gCurLevel;
extern s32 gCurLevelIdx;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern void* stageinst_blit;
extern f32 stage_scale;
extern s32 StringTextWidth(s32 id, s32 a, f32 scale);
extern s32 StringTextHeight(s32 id, s32 a, s32 b, f32 scale);
extern void* MBNewBlit(void* tex, s32 x, s32 y);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void AudioStunPlayers(void);
extern void AudioGrabGold(void);
extern void AudioFindExit(void);

/* missile atree lookup */
extern void* gWadAtreeHeaders[];
extern char* EnemyTypeDesc(s32 type);
extern s32 toupper(s32 c);
extern s32 sprintf(char* dst, const char* fmt, ...);

/* shared camera math constants (.sdata2) */
extern s32 lock_transmitter;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern s32 level_intro_state;
extern s32 cur_cam_idx;
extern s32 gScriptedCameraState;
extern s32 wave_end_state;
extern s32 gNumTransmitters;
extern s32 zoom_dir;  /* wall-hug flag */
extern s32 gCamTargetItemIdx;
extern f32 cam_max_rad;
extern s32 radius_changed;  /* radius-moved flag */
extern s32 ignore_cam_limit;
extern s32 camhit_edge;
/* get_cam_dist: FOV/screen-fit constants + wall-hug state */
extern f32 cam_min_rad;
extern f32 cam_spd;
extern s32 cam_screen_max_x, cam_screen_min_x, cam_screen_max_y, cam_screen_min_y;
extern s32 lock_zoom_in, gCurWorldIdx;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[];  /* exp: hit+flag */
extern s32 ene_exp_kill_alt[];  /* exp: kill+flag */
extern s32 ene_exp_hit[];  /* exp: hit */
extern s32 ene_exp_kill[];  /* exp: kill */
extern void AddExp(s32 playerIdx, s32 exp, s32 award);
extern s32 msgPost();
s32 start_magic();

/* Low-level combat services recovered in other game TUs.  K&R declarations
 * retain the original vararg/floating-register call contracts. */
extern void damage_enemy();
extern s32 damage_player(s32 i, f32 dmg, s32 mode, u32 flags, f32* dir);
extern s32 StartFXTree();
extern void SfxSetDamage();
extern void SfxSetHit();
extern void SfxSetMat();
extern void SfxSetOwner();

/* in-TU forward references */
void recalc_lookat(s32 camIdx, s32 snap);
void init_targets(void);
s32 LineCylinderCollide(f32* center, f32 radius, f32 halfHeight,
                        f32* from, f32* to, f32* hit, s32 directional);
s32 StartMissile(s32 owner, f32* position, f32* velocity, u32 damageType,
                 MissileInfo* desc, void* missileTree, s32 variant,
                 u32 extraFlags, f32 scale, f32 damageMag);
/* StartMissile FX/vibration constants */
extern s32 optionsAudioAndPrefs30[8];
extern u32 class_color[], class_color_alpha[];
void SfxSetPhysics();
void SfxSetStreak();

#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))
#define PLAYER_STRIDE 0x335C
#define ENEMY_STRIDE  0x394

/*
 * DiffRate_8002951C -- rate-limit a camera angular value.  CameraSupervisor supplies
 * the destination and rate state; wrapping before the comparison is critical
 * because the shortest turn can cross +/-pi.
 */
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
extern s32 rot_dir;
void CameraSupervisor(s32 camIdx);



/*
 * CameraSupervisor -- integrate camera position, angle, and attention
 * velocities for one camera.  The GCN implementation also applies collision
 * limits; those limits are represented by the per-axis limit vectors.
 */
extern f32 att_blend_ratio, att_unit_dy_old, att_unit_dp, att_unit_dp_old;
extern f32 supervisor_pitch, game_cam_pitch;
extern s32 closest_trans1, closest_trans2, sNumTriggerCameras, flyby_cam_time, pitch_dir;

/* Trigger-camera (rail) marker record, stride 0x28.  Field boundaries are
 * confirmed by this TU's own accesses (active flag @0, an "armed this frame"
 * s16 test @2, world pos @4/8/0xC, pitch @0x14, yaw @0x18).  Same array as
 * game/world/newcam.c's NcMarker (node handle @0x24, confirmed there); the
 * +2 field is unnamed padding in NcMarker because that TU's own selectors
 * never test it, so it is named only here where CameraSupervisor reads it.
 * A view-only type: sTriggerCameras itself stays u8* and every access below
 * keeps its original raw-pointer-walk shape (offsetof spelling only) per
 * claim.law.pointer-walk-array-index-regression -- this loop accumulates
 * `offset` across iterations, so array-style [i] indexing is not attempted. */

#define TC_X(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, x)))
#define TC_Y(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, y)))
#define TC_Z(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, z)))

/* Address-taken roots, absolute-value temporaries, and closest-point output.
 * Their order is fixed by CameraSupervisor's target stack accesses. */
typedef struct CombatCameraSupervisorScratch {
    u8 _pad00[0x20];
    f32 pitchRateDelta;
    f32 pitchRate;
    f32 yawRateDelta;
    f32 yawRate;
    f32 selectedRoot;
    f32 projectedRoot;
    f32 segmentRoot;
    f32 candidateRoot;
    u8 _pad40[4];
    f32 closest[3];
    u8 _pad50[8];
} CombatCameraSupervisorScratch;







/* Initialize or advance the game camera's scripted transition. */
extern s32 gScriptedCameraState;
void write_stage_info(s32 mode);











/* calc_cam_pyr_8002A97C: derive camera pitch/yaw for the active look mode. */
extern s32 gNumTransmitters, cam_dir, gScriptedCameraState;
extern f32 supervisor_pitch, game_cam_pitch, supervisor_yaw;



/*
 * get_cam_wpos_8002ABE0 -- derive a collision-safe world position for the camera.
 * The target performs several world traces; retaining the radial placement
 * and last-good-position fallback makes this usable by a native port even
 * before the world-collision adapter is available.
 */
extern s32 yaw_timer;








/*
 * someone_will_be_off_screen -- project active target positions into the
 * current camera and report whether their normalized extents exceed a margin.
 * The GCN renderer's integer viewport conversion is folded into the matrix
 * multiply here.
 */



/*
 * StandardCamera_8002B828 -- multiplayer framing loop.  It updates the focus point,
 * radius and radial camera position, then derives the camera orientation.
 */
extern s32 SupervisorMode, supervisor_trans1, supervisor_trans2, camreset_mode;
extern s32 SupervisorTimer;
extern f32 HorzOffset, VertOffset;










#pragma opt_propagation off

#pragma opt_propagation reset

#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 gGameMode, active_player_mask, camhit_edge_skip;
/* This TU's former file-local `CombatItem` was a partial view of the shipped
 * Item (game/item.h): info@0x00, attn_pos@0x44 == objgrp.attn_pos,
 * activetime@0xC6 and data@0xDC all line up, so the real type is used. */



#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 disp_find_exit, boss_target_added, camreset_timer, trans_lock_timer, lbl_80344474;
extern s32 gCameraTargetPositionCount, gCameraTargetMode, prev_transmitter, retarget_timer, lbl_803443F0;
extern s32 lbl_80344550, shake_type, shaking, shake_count, shake_delay;
extern s32 shake_priority, wave_end_state, WindowFudge, WindowLeftLim;
extern s32 WindowRightLim, WindowTopLim, WindowBottomLim, cam_screen_min_y, cam_screen_max_y;
extern s32 cam_screen_min_x, gNumEnemies, lbl_803447F8;
extern s32 flyby_orbit, attract_cam_mode, attract_timer, lbl_80344A28;
extern u8* sSpecialTransmitter;
extern f32 cam_min_pitch;
extern f32 ts_old, trans_speed, shake_rad;
extern f32 gCameraWindowScaleY, gCameraWindowScaleX;
extern f32 att_face_yaw_vel, att_face_pitch_vel, att_move_yaw_vel, att_move_pitch_vel;
extern f32 att_move_pitch, att_move_yaw, adp, ady;
extern f32 att_face_pitch, att_face_yaw;
extern f32 gWorldFloorMinY;
extern f32 gDefaultPlayerPosition[];
extern u8* gMBCurWindow;
void ChangeWindow(void);
s32 find_closest_milestone(f32* pos);

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)(cs + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, c_mode)) != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }



extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;

extern s32 WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge;







/*
 * screen_limitation -- keep the active camera inside its configured world
 * limits.  The debug build also printed selectable object information here;
 * clamping is the runtime-relevant part of the routine.
 */
extern s32 EnemyDescType(char* desc);
extern char* enemy_type_names[];

typedef struct DebugNameTables {
    u8 pad00[0x10];
    char* type[14];
    char* subtype[59];
    char* action[17];
} DebugNameTables;
#pragma pop

/* ===== auto/text_800231D4.c ===== */
#pragma push

extern s32 flyby_orbit;
extern s32 radius_changed;
extern s32 cam_start_event;
extern f32 gClockFrameStep;
extern s32 gGameMode;
extern s32 level_intro_state;


static inline f32 sqrtf800231D4(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        x = y;
    }
    return x;
}

static inline void SetView800231D4(s32 arg0, Camera *cam) {
    f32 dir[3];
    f32 a[3];
    f32 b[3];

    a[0] = cam->wpos[0];
    a[1] = cam->wpos[1];
    a[2] = cam->wpos[2];
    b[0] = cam->attn[0];
    b[1] = cam->attn[1];
    b[2] = cam->attn[2];
    StandardCamera_8002B828(arg0);
    DoShake(a, b);
    dir[0] = b[0] - a[0];
    dir[1] = b[1] - a[1];
    dir[2] = b[2] - a[2];
    LookInDirection(dir, &cam->mat[0][0]);
}

static inline void SetDist800231D4(Camera *cam, f32 dist) {
    f32 d[3];

    d[0] = cam->wpos[0] - cam->attn[0];
    d[1] = cam->wpos[1] - cam->attn[1];
    d[2] = cam->wpos[2] - cam->attn[2];
    SlowNormalVector(d);
    cam->wpos[0] = d[0] * dist + cam->attn[0];
    cam->wpos[1] = d[1] * dist + cam->attn[1];
    cam->wpos[2] = d[2] * dist + cam->attn[2];
}

static inline void SetDistVec800231D4(f32 *pos, f32 *target, f32 dist) {
    f32 d[3];

    d[0] = pos[0] - target[0];
    d[1] = pos[1] - target[1];
    d[2] = pos[2] - target[2];
    SlowNormalVector(d);
    pos[0] = d[0] * dist + target[0];
    pos[1] = d[1] * dist + target[1];
    pos[2] = d[2] * dist + target[2];
}

static inline void PullBack800231D4(Camera *cam) {
    f32 *pos = &cam->wpos[0];
    f32 *target = &cam->attn[0];
    f32 dx = pos[0] - target[0];
    f32 dy = pos[1] - target[1];
    f32 dz = pos[2] - target[2];

    cam->radius = sqrtf800231D4(dx * dx + dy * dy + dz * dz) + 2.0 * gClockFrameStep;
    SetDistVec800231D4(pos, target, cam->radius);
}

static inline u8 *FindTarget800231D4(void) {
    s32 i;
    s32 idx = gCameras[0].pn;

    for (i = 0; i < 4; i++) {
        Player *p = &gPlayers[idx];

        if (p->state == 1 || p->state == 4) {
            gCameras[0].pn = idx;
            return (u8 *)p->mat;
        }
        idx++;
        if (idx >= 4) {
            idx = 0;
        }
    }
    return NULL;
}

static inline void SetAngles800231D4(Camera *cam) {
    cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
    cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
}

#pragma opt_propagation off
static f32 yaw_from_offset(f32 base, f32 d, f32 scale) {
    return FixAngle(base + d / (10.0 * scale));
}

void camera_run_mode(s32 camIdx) {
    typedef struct { f32 x, y, z; } V3_800231D4;
    Camera *cam = &gCameras[camIdx];
    s32 attentionMode = cam->a_mode;
    s32 playerIndex;
    s32 tries;
    u8 *playerObject;
    Player *players;
    Player *player;
    s32 *playerCursor;
    f32 distance;
    f32 scale;
    f32 rate;
    f32 cameraRadius;
    f32 dx;
    f32 dy;
    f32 dz;
    f64 stepDouble;
    f32 divisor;
    f32 *cameraAttention;
    f32 *cameraPosition;
    u8 framePad[8];
    f32 destination[3];
    u8 destinationPad[0x0C];
    volatile f32 rootVector;
    u8 rootVectorPad[8];
    f32 normalizeVector[3];
    V3_800231D4 vectorAttention;
    V3_800231D4 vectorPosition;
    V3_800231D4 vectorDirection;
    u8 vectorPad[0x18];
    volatile f32 rootGame;
    f32 normalizeGame[3];
    f32 gameAttention[3];
    f32 gamePosition[3];
    f32 gameDirection[3];
    volatile f32 rootObject;
    f32 objectAttention[3];
    f32 objectPosition[3];
    f32 objectDirection[3];
    u8 objectPad[0x0C];
    f32 normalizeFree[3];
    f32 freeAttention[3];
    f32 freePosition[3];
    f32 freeDirection[3];
    volatile f32 rootGameMode;
    f32 normalizeGameMode[3];
    u8 runModePad[0x1C];

    if (cam->camobj != 0 && *(u32 *)((u8 *)cam->camobj + 0x60) == 0) {
        cam->camobj = 0;
    }
    if (cam->attnobj != 0 && *(u32 *)((u8 *)cam->attnobj + 0x60) == 0) {
        cam->attnobj = 0;
    }

    if (attentionMode == 0) {
        goto free_attention;
    }
    if (attentionMode < 0) {
        return;
    }
    if (attentionMode >= 11) {
        return;
    }

    switch (cam->c_mode) {
    case 5:
        if (cam->trans_mode == 0) {
            if ((f64)cam->radius < 15.0) {
                stepDouble = 0.08333333 * (15.0 - (f64)cam->radius);
                rate = (f32)stepDouble;
                if ((f64)rate < 0.15) {
                    rate = 0.15f;
                }
                cam->radius += rate * (f32)gFrameTicks;
                if ((f64)cam->radius >= 15.0) {
                    cam->radius = 15.0f;
                }
                radius_changed = 1;
            }
            if ((f64)cam->radius >= 15.0) {
                cam->trans_mode = -1;
            }
        }

        get_attn_pos_8002C9A8(camIdx, destination);
        cam->delta[0] = destination[0] - cam->attn[0];
        cam->delta[1] = destination[1] - cam->attn[1];
        cam->delta[2] = destination[2] - cam->attn[2];
        distance = cam->delta[2] * cam->delta[2] +
                   (distance = cam->delta[0] * cam->delta[0] +
                               cam->delta[1] * cam->delta[1]);
        if (distance > 0.0f) {
            f64 guess = __frsqrte(distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            rootVector = (f32)(distance *
                (0.5 * guess * (3.0 - guess * guess * distance)));
            distance = rootVector;
        }
        stepDouble = 0.3 * (f64)gFrameTicks;
        divisor = distance;
        if ((f64)distance >= stepDouble) {
            if ((f64)distance > 12.0) {
                divisor = 12.0f;
            }
            scale = (f32)(stepDouble / divisor);
            cam->delta[0] *= scale;
            cam->delta[1] *= scale;
            cam->delta[2] *= scale;
            cam->wpos[0] += cam->delta[0];
            cam->wpos[1] += cam->delta[1];
            cam->wpos[2] += cam->delta[2];
            cam->attn[0] += cam->delta[0];
            cam->attn[1] += cam->delta[1];
            cam->attn[2] += cam->delta[2];
        } else {
            cam->wpos[0] += cam->delta[0];
            cam->wpos[1] += cam->delta[1];
            cam->wpos[2] += cam->delta[2];
            cam->attn[0] = destination[0];
            cam->attn[1] = destination[1];
            cam->attn[2] = destination[2];
        }
        if (gGameMode == 0x8008) {
            camera_mode_dest(camIdx);
        } else if (gGameMode == 0x4010) {
            cam_orient_to_80029E8C(camIdx);
        }
        if (radius_changed != 0) {
            cameraRadius = cam->radius;
            normalizeVector[0] = cam->wpos[0] - cam->attn[0];
            normalizeVector[1] = cam->wpos[1] - cam->attn[1];
            normalizeVector[2] = cam->wpos[2] - cam->attn[2];
            SlowNormalVector(normalizeVector);
            cam->wpos[0] = cam->attn[0] + normalizeVector[0] * cameraRadius;
            cam->wpos[1] = cam->attn[1] + normalizeVector[1] * cameraRadius;
            cam->wpos[2] = cam->attn[2] + normalizeVector[2] * cameraRadius;
        }
        cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[0] = -cam->pyr[0];
        vectorPosition.x = cam->wpos[0];
        vectorPosition.y = cam->wpos[1];
        vectorPosition.z = cam->wpos[2];
        vectorAttention.x = cam->attn[0];
        vectorAttention.y = cam->attn[1];
        vectorAttention.z = cam->attn[2];
        StandardCamera_8002B828(camIdx);
        DoShake(&vectorPosition.x, &vectorAttention.x);
        vectorDirection.x = vectorAttention.x - vectorPosition.x;
        vectorDirection.y = vectorAttention.y - vectorPosition.y;
        vectorDirection.z = vectorAttention.z - vectorPosition.z;
        LookInDirection(&vectorDirection.x, &cam->mat[0][0]);
        break;

    case 1:
    case 2:
    case 6:
        if (cam->trans_mode == 0) {
            cam->trans_mode = -1;
        }
        if (gGameMode == 0x8008) {
            camera_mode_dest(camIdx);
        } else if (gGameMode == 0x8007) {
            if (camIdx == 0) {
                dx = cam->wpos[0] - cam->attn[0];
                dy = cam->wpos[1] - cam->attn[1];
                dz = cam->wpos[2] - cam->attn[2];
                distance = dz * dz + (dx * dx + dy * dy);
                if (distance > 0.0f) {
                    f64 guess = __frsqrte(distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    guess = 0.5 * guess * (3.0 - guess * guess * distance);
                    rootGameMode = (f32)(distance *
                        (0.5 * guess * (3.0 - guess * guess * distance)));
                    distance = rootGameMode;
                }
                cam->radius = (f32)((f64)distance + 2.0 * (f64)gClockFrameStep);
                cameraRadius = cam->radius;
                cameraPosition = &cam->wpos[0];
                cameraAttention = &cam->attn[0];
                normalizeGameMode[0] = cameraPosition[0] - cameraAttention[0];
                normalizeGameMode[1] = cameraPosition[1] - cameraAttention[1];
                normalizeGameMode[2] = cameraPosition[2] - cameraAttention[2];
                SlowNormalVector(normalizeGameMode);
                cameraPosition[0] = cameraAttention[0] + normalizeGameMode[0] * cameraRadius;
                cameraPosition[1] = cameraAttention[1] + normalizeGameMode[1] * cameraRadius;
                cameraPosition[2] = cameraAttention[2] + normalizeGameMode[2] * cameraRadius;
            }
        } else if (gGameMode == 0x400D || gGameMode == 0x4013 ||
                   gGameMode == 0x4017) {
            camera_mode_spin(camIdx);
        }

        if (level_intro_state != 0) {
            if (cam_start_event >= 0) {
                if (MoveCam_walk_8002A024(camIdx) == 0) {
                    break;
                }
            } else {
                if (init_game_cam(camIdx) == 0) {
                    break;
                }
            }
        } else {
            get_attn_pos_8002C9A8(camIdx, &cam->attn[0]);
        }

        if (((gGameMode != 0x8008 && gGameMode != 0x400D &&
              gGameMode != 0x4013 && gGameMode != 0x4017)) ||
            cam->c_mode != 2) {
            dx = cam->wpos[0] - cam->attn[0];
            dy = cam->wpos[1] - cam->attn[1];
            dz = cam->wpos[2] - cam->attn[2];
            distance = dz * dz + (dx * dx + dy * dy);
            if (distance > 0.0f) {
                f64 guess = __frsqrte(distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                guess = 0.5 * guess * (3.0 - guess * guess * distance);
                rootGame = (f32)(distance *
                    (0.5 * guess * (3.0 - guess * guess * distance)));
                distance = rootGame;
            }
            cam->radius = distance;
            radius_changed = 1;
            cameraRadius = cam->radius;
            normalizeGame[0] = cam->wpos[0] - cam->attn[0];
            normalizeGame[1] = cam->wpos[1] - cam->attn[1];
            normalizeGame[2] = cam->wpos[2] - cam->attn[2];
            SlowNormalVector(normalizeGame);
            cam->wpos[0] = cam->attn[0] + normalizeGame[0] * cameraRadius;
            cam->wpos[1] = cam->attn[1] + normalizeGame[1] * cameraRadius;
            cam->wpos[2] = cam->attn[2] + normalizeGame[2] * cameraRadius;
            cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[0] = -cam->pyr[0];
        }
        gamePosition[0] = cam->wpos[0];
        gamePosition[1] = cam->wpos[1];
        gamePosition[2] = cam->wpos[2];
        gameAttention[0] = cam->attn[0];
        gameAttention[1] = cam->attn[1];
        gameAttention[2] = cam->attn[2];
        StandardCamera_8002B828(camIdx);
        DoShake(gamePosition, gameAttention);
        gameDirection[0] = gameAttention[0] - gamePosition[0];
        gameDirection[1] = gameAttention[1] - gamePosition[1];
        gameDirection[2] = gameAttention[2] - gamePosition[2];
        LookInDirection(gameDirection, &cam->mat[0][0]);
        break;

    case 4:
        if (cam->trans_mode == 0) {
            cam->trans_mode = -1;
        }
        players = gPlayers;
        playerCursor = &gCameras[0].pn;
        playerIndex = *playerCursor;
        for (tries = 0; tries < 4; tries++) {
            player = &players[playerIndex];
            if (player->state == 1 || player->state == 4) {
                playerObject = (u8 *)player->mat;
                *playerCursor = playerIndex;
                goto found_player_object;
            }
            playerIndex++;
            if (playerIndex >= 4) {
                playerIndex = 0;
            }
        }
        playerObject = 0;
found_player_object:
        cam->camobj = (struct OBJGRP *)playerObject;
        if (cam->camobj != 0 && *(u32 *)((u8 *)cam->camobj + 0x60) != 0) {
            cam->wpos[0] = *(f32 *)((u8 *)cam->camobj + 0x40);
            cam->wpos[1] = *(f32 *)((u8 *)cam->camobj + 0x44);
            cam->wpos[2] = *(f32 *)((u8 *)cam->camobj + 0x48);
        }
        if (attentionMode == 3 || (u32)(attentionMode - 5) <= 4) {
            if (cam->attnobj != 0) {
                cam->attn[0] = *(f32 *)((u8 *)cam->attnobj + 0x40);
                cam->attn[1] = *(f32 *)((u8 *)cam->attnobj + 0x44);
                cam->attn[2] = *(f32 *)((u8 *)cam->attnobj + 0x48);
            }
        } else if (attentionMode == 2) {
            get_attn_pos_8002C9A8(camIdx, &cam->attn[0]);
        }
        cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[1] = AddAngle(cam->pyr[1], (f32)3.141592654);
        dx = cam->wpos[0] - cam->attn[0];
        dy = cam->wpos[1] - cam->attn[1];
        dz = cam->wpos[2] - cam->attn[2];
        distance = dz * dz + (dx * dx + dy * dy);
        if (distance > 0.0f) {
            f64 guess = __frsqrte(distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            guess = 0.5 * guess * (3.0 - guess * guess * distance);
            rootObject = (f32)(distance *
                (0.5 * guess * (3.0 - guess * guess * distance)));
            distance = rootObject;
        }
        cam->radius = distance;
        objectPosition[0] = cam->wpos[0];
        objectPosition[1] = cam->wpos[1];
        objectPosition[2] = cam->wpos[2];
        objectAttention[0] = cam->attn[0];
        objectAttention[1] = cam->attn[1];
        objectAttention[2] = cam->attn[2];
        StandardCamera_8002B828(camIdx);
        DoShake(objectPosition, objectAttention);
        objectDirection[0] = objectAttention[0] - objectPosition[0];
        objectDirection[1] = objectAttention[1] - objectPosition[1];
        objectDirection[2] = objectAttention[2] - objectPosition[2];
        LookInDirection(objectDirection, &cam->mat[0][0]);
        break;

    case 3:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
    case 12:
        camera_mode_follow(camIdx);
        break;

    case 0:
        cam->state = 0;
        break;

    default:
        break;
    }
    return;

free_attention:
    switch (cam->c_mode) {
    case 1:
    case 2:
    case 6:
        if (cam->trans_mode == 0) {
            cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
            cam->pyr[1] = AddAngle(cam->pyr[1], (f32)3.141592654);
            cam->trans_mode = -1;
        }
        if (gGameMode == 0x8008 && flyby_orbit != 0) {
            camera_mode_orbit(camIdx);
        }
        break;

    case 5:
        if (cam->trans_mode == 0) {
            cam->trans_mode = -1;
        }
        dx = cam->wpos[0] - cam->wpos[0];
        dy = cam->wpos[1] - cam->wpos[1];
        dz = cam->wpos[2] - cam->wpos[2];
        cam->attn[0] += (dx = dx);
        cam->attn[1] += (dy = dy);
        cam->attn[2] += (dz = dz);
        if (gGameMode == 0x8008) {
            camera_mode_dest(camIdx);
        }
        if (radius_changed != 0) {
            cameraRadius = cam->radius;
            normalizeFree[0] = cam->wpos[0] - cam->attn[0];
            normalizeFree[1] = cam->wpos[1] - cam->attn[1];
            normalizeFree[2] = cam->wpos[2] - cam->attn[2];
            SlowNormalVector(normalizeFree);
            cam->wpos[0] = cam->attn[0] + normalizeFree[0] * cameraRadius;
            cam->wpos[1] = cam->attn[1] + normalizeFree[1] * cameraRadius;
            cam->wpos[2] = cam->attn[2] + normalizeFree[2] * cameraRadius;
        }
        cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
        cam->pyr[0] = -cam->pyr[0];
        freePosition[0] = cam->wpos[0];
        freePosition[1] = cam->wpos[1];
        freePosition[2] = cam->wpos[2];
        freeAttention[0] = cam->attn[0];
        freeAttention[1] = cam->attn[1];
        freeAttention[2] = cam->attn[2];
        StandardCamera_8002B828(camIdx);
        DoShake(freePosition, freeAttention);
        freeDirection[0] = freeAttention[0] - freePosition[0];
        freeDirection[1] = freeAttention[1] - freePosition[1];
        freeDirection[2] = freeAttention[2] - freePosition[2];
        LookInDirection(freeDirection, &cam->mat[0][0]);
        break;

    case 4:
        camera_mode_target(camIdx);
        break;

    case 0:
        cam->state = 0;
        break;

    case 3:
    case 7:
    case 8:
    case 9:
    case 10:
    case 11:
        break;

    default:
        break;
    }
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_80023ED0.c ===== */
#pragma push
/* auto/text_80023ED0.c: camera_mode_follow from sabishii-bit's draft of camera_mode_follow (game/world/camera.c): their file with the other functions removed, names mapped to this project's symbols. */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct Vec3_80023ED0 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_80023ED0;

/* Address-taken workspace used by camera_mode_level.  Keeping both camera
 * matrices in one object reproduces the retail function's 0x198-byte frame. */
typedef struct CameraLevelScratch_80023ED0 {
    u8 _pad00[0x0C];
    Vec3_80023ED0 overheadDirection;        /* stack +0x18 */
    Vec3_80023ED0 overheadPosition;         /* stack +0x24 */
    Vec3_80023ED0 overheadAttention;        /* stack +0x30 */
    u8 _pad30[8];
    Vec3_80023ED0 transmitterDirection;     /* stack +0x44 */
    Vec3_80023ED0 transmitterPosition;      /* stack +0x50 */
    Vec3_80023ED0 transmitterAttention;     /* stack +0x5C */
    u8 _pad5C[8];
    volatile f32 transmitterRoot;  /* stack +0x70 */
    u8 _pad68[8];
    Vec3_80023ED0 levelDirection;           /* stack +0x7C */
    Vec3_80023ED0 levelPosition;            /* stack +0x88 */
    Vec3_80023ED0 levelAttention;           /* stack +0x94 */
    f32 normalizeLevel[3];         /* stack +0xA0 */
    u8 _padA0[0x14];
    f32 transmitterMatrix[16];     /* stack +0xC0 */
    u8 _padF4[0x0C];
    Vec3_80023ED0 transformed;              /* stack +0x10C */
    u8 _pad10C[0x0C];
    Vec3_80023ED0 offset;                   /* stack +0x124 */
    f32 overheadMatrix[16];        /* stack +0x130 */
    u8 _pad164[8];
} CameraLevelScratch_80023ED0;



/* gCameras[6] is declared in game/camera.h (@0x8023F8D0, stride 0x18C). */

/* Normalize an angle into (-PI, PI] with a single fold (matches the asm). */







#define CLAMP_PROJECTED(field_)                                                \
    do {                                                                       \
        if ((f64)(field_) < -2000.0) {                                        \
            (field_) = -2000.0f;                                               \
        } else if ((f64)(field_) > 2000.0) {                                  \
            (field_) = 2000.0f;                                                \
        }                                                                      \
    } while (0)



#undef CLAMP_PROJECTED

/* These setters are macro-expanded at each state-machine arm.  The retail
 * source did the same, which deliberately leaves duplicated blocks. */
#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam_mode[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) gScriptedCameraState = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (gGameMode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        gCameraTargetPositionCount = 0;                                       \
        gCameraTargetMode = (targetMode_);                                    \
        lock_transmitter = -1;                                                    \
        gScriptedCameraState = 0;                                             \
        return;                                                               \
    } while (0)


#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE

/*
 * Run the active camera/attention mode.  The original source kept each
 * mode's scratch vectors separate, which is why the local arrays below are
 * intentionally not shared between the switch arms.
 */
#pragma opt_propagation off

#pragma opt_propagation reset

static inline f32 sqrtf(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

/* Keep the rendered view in sync with the simulation camera.  CAMERA.OBJ
 * expands this sequence at each early-out and transition arm. */
#define FOLLOW_RENDER(camIndex_, cam_, position_, attention_, direction_)      \
    do {                                                                       \
        (position_).x = (cam_)->wpos[0];                                       \
        (position_).y = (cam_)->wpos[1];                                       \
        (position_).z = (cam_)->wpos[2];                                       \
        (attention_).x = (cam_)->attn[0];                                     \
        (attention_).y = (cam_)->attn[1];                                     \
        (attention_).z = (cam_)->attn[2];                                     \
        StandardCamera_8002B828(camIndex_);                                    \
        DoShake((f32*)&(position_), (f32*)&(attention_));                    \
        (direction_).x = (attention_).x - (position_).x;                       \
        (direction_).y = (attention_).y - (position_).y;                       \
        (direction_).z = (attention_).z - (position_).z;                       \
        LookInDirection((f32*)&(direction_).x, (u32)&(cam_)->mat[0][0]);        \
    } while (0)

#define FOLLOW_NORMALIZE_POSITION(cam_, vector_, radius_)                     \
    do {                                                                       \
        (radius_) = (cam_)->radius;                                            \
        (vector_)[0] = (cam_)->wpos[0] - (cam_)->attn[0];                     \
        (vector_)[1] = (cam_)->wpos[1] - (cam_)->attn[1];                     \
        (vector_)[2] = (cam_)->wpos[2] - (cam_)->attn[2];                     \
        SlowNormalVector((f32*)(vector_));                                     \
        (cam_)->wpos[0] = (cam_)->attn[0] + (vector_)[0] * (radius_);         \
        (cam_)->wpos[1] = (cam_)->attn[1] + (vector_)[1] * (radius_);         \
        (cam_)->wpos[2] = (cam_)->attn[2] + (vector_)[2] * (radius_);         \
    } while (0)

static inline void FollowRender(s32 camIdx, Camera* cam) {
    Vec3_80023ED0 direction;
    Vec3_80023ED0 position;
    Vec3_80023ED0 attention;

    position.x = cam->wpos[0];
    position.y = cam->wpos[1];
    position.z = cam->wpos[2];
    attention.x = cam->attn[0];
    attention.y = cam->attn[1];
    attention.z = cam->attn[2];
    StandardCamera_8002B828(camIdx);
    DoShake(&position.x, &attention.x);
    direction.x = attention.x - position.x;
    direction.y = attention.y - position.y;
    direction.z = attention.z - position.z;
    LookInDirection(&direction.x, &cam->mat[0][0]);
}

static inline void FollowNormalizePosition(Camera* cam) {
    f32 radius = cam->radius;
    f32 offset[3];

    offset[0] = cam->wpos[0] - cam->attn[0];
    offset[1] = cam->wpos[1] - cam->attn[1];
    offset[2] = cam->wpos[2] - cam->attn[2];
    SlowNormalVector(offset);
    cam->wpos[0] = cam->attn[0] + offset[0] * radius;
    cam->wpos[1] = cam->attn[1] + offset[1] * radius;
    cam->wpos[2] = cam->attn[2] + offset[2] * radius;
}

/* Same body as get_actual_screen_pos, which sits earlier in the
 * original camera.c and is inlined into camera_mode_follow. */
static inline void get_actual_screen_pos_inline(s32 camIdx, f32* x, f32* y, f32* worldPos) {
    s16 pos[2];

    MBWindowProject(worldPos, &((Camera*)(gCameraStateRaw + CAMERA_STATE_CAMERAS_OFF))[camIdx].mat[0][0], 0, pos);
    *x = pos[0];
    *y = pos[1];
}

/* get_actual_screen_pos_inline with the camera array reached through the state base. */
static inline void FollowGetScreenPos(Camera* cameras, s32 camIdx, f32* x, f32* y, f32* worldPos) {
    s16 pos[2];

    MBWindowProject(worldPos, &cameras[camIdx].mat[0][0], 0, pos);
    *x = pos[0];
    *y = pos[1];
}

static inline void camera_set_modes_idx_80023ED0(CameraStateView* state, s32 idx, s32 c, s32 a)
{
    Camera* cam = &state->cameras[idx];
    s32 changed = 0;

    if (cam->c_mode != c) {
        cam->pc_mode = cam->c_mode;
        changed |= 1;
        cam->c_mode = (CAM_MODE)c;
    }
    if (a != cam->a_mode) {
        cam->pa_mode = cam->a_mode;
        changed |= 2;
        cam->a_mode = (ATN_MODE)a;
    }
    cam->state = 0;
}

#define backup                   ((Camera*)(state + CAMERA_STATE_CAMERAS_OFF + 5 * CAMERA_STATE_CAMERA_STRIDE))
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateData, reticle_pos[0])))

/* Main gameplay camera.  This is the retail transition supervisor: it keeps
 * a short focus history, blends scripted camera changes, controls camera
 * speed from the projected target extent, and rejects views which put a live
 * player outside the safe viewport. */
static f32 cam_turn_rate(f32 diff, f32 rate) {
    diff = diff > 3.141592654 ? diff - 6.283185308 : (diff <= -3.141592654 ? 6.283185308 + diff : diff);
    if (rate < 3.141592654 / 360.0 && diff > 0.0) {
        return rate;
    }
    return diff;
}

void camera_mode_follow(s32 camIdx)
{
    u8* state = gCameraStateRaw;
    Camera* cam = (Camera*)((u8*)((Camera*)(state + CAMERA_STATE_CAMERAS_OFF)) + camIdx * sizeof(Camera));
    f32 focus[3];
    u8 followPad[0x2C];
    f32 zeroValue;
    f32 oldPositionX;
    f32 oldPositionY;
    f32 oldPositionZ;
    f32 oldAttentionX;
    f32 oldAttentionY;
    f32 oldAttentionZ;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 distance;
    f32 desiredSpeed;
    f32 maximumStep;
    f32 scale;
    f32 previousSpeed;
    f32 targetExtent;
    f32 screenY;
    s32 scriptedPlayer;
    s32 resetPlayer;
    s32 offscreen;
    s32 transitionParts;
    Player* playerData;
    s32 viewportPlayer;
    s32 i;
    s32 positionCount;
    f32 savedPitch;
    f32 savedYaw;
    f32 savedTurn;

    if (camreset_mode != 0) {
        camreset_timer -= gFrameTicks;
        zeroValue = 0.0f;
        cam->delta[0] = zeroValue;
        cam->delta[1] = zeroValue;
        cam->delta[2] = zeroValue;
        cam->pyr_delta[0] = zeroValue;
        cam->pyr_delta[1] = zeroValue;
        cam->pyr_delta[2] = zeroValue;
        FollowRender(camIdx, cam);
        return;
    }

    if (gCameraTargetCount == 0) {
        zeroValue = 0.0f;
        cam->delta[0] = zeroValue;
        cam->delta[1] = zeroValue;
        cam->delta[2] = zeroValue;
        cam->pyr_delta[0] = zeroValue;
        cam->pyr_delta[1] = zeroValue;
        cam->pyr_delta[2] = zeroValue;
        FollowRender(camIdx, cam);
        return;
    }

    if (lock_zoom_in == 0 && camreset_mode == 0 &&
        level_intro_state == 0 && wave_end_state == 0 && camIdx == 0 &&
        cam->trans_mode < 0 && SupervisorMode == 0) {
        if (camIdx == 0) {
            retarget_timer += gFrameTicks;
        }
        if (retarget_timer >= 90) {
            cam->trans_mode = 1;
            gCameraTargetPositionCount = 0;
            gCameraTargetMode = 4;
            lock_transmitter = -1;
            retarget_timer = 0;
        }
    } else {
        retarget_timer = 0;
    }

    savedYaw = savedPitch = 0.0f;
    savedTurn = savedPitch;
    if (gNumTransmitters != 0) {
        { Camera* bk = backup; CopyCam((u8*)cam, (u8*)bk); }
        savedTurn = (f32)rot_dir;
        savedPitch = supervisor_pitch;
        savedYaw = supervisor_yaw;
    }

    camera_orbit_update(camIdx);
    if (cam->trans_mode >= 0) {
        transitionParts = 2;
        switch (cam->trans_mode) {
        case 0:
            cam->attn[0] = cam->wpos[0];
            cam->attn[1] = cam->wpos[1];
            cam->attn[2] = cam->wpos[2];
            cam->radius = 1.0f;
            calc_cam_pyr_8002A97C(camIdx, 1);
            get_cam_wpos_8002ABE0(camIdx);
            zeroValue = 0.0f;
            cam->vel[0] = zeroValue;
            cam->vel[1] = zeroValue;
            cam->vel[2] = zeroValue;
            cam->avel[0] = zeroValue;
            cam->avel[1] = zeroValue;
            cam->avel[2] = zeroValue;
            FollowNormalizePosition(cam);
            FollowRender(camIdx, cam);
            ProcCamera_8002E548(camIdx, 0);
            zoom_dir = 0;
            cam->trans_mode = -1;
            break;

        case 1:
            if (gScriptedCameraState <= 1) {
                oldPositionX = cam->wpos[0];
                oldPositionY = cam->wpos[1];
                oldPositionZ = cam->wpos[2];
                oldAttentionX = cam->attn[0];
                oldAttentionY = cam->attn[1];
                oldAttentionZ = cam->attn[2];

                calc_cam_pyr_8002A97C(camIdx, 1);
                get_attn_pos_8002C9A8(camIdx, cam->attn);
                zeroValue = 0.0f;
                cam->delta[0] = zeroValue;
                cam->delta[1] = zeroValue;
                cam->delta[2] = zeroValue;
                if (level_intro_state == 0) {
                    get_cam_wpos_8002ABE0(camIdx);
                }
                if (adjust_radius_8002B2D4(camIdx) == 0) {
                    return;
                }
                if (radius_changed != 0) {
                    FollowNormalizePosition(cam);
                }
                zeroValue = 0.0f;
                cam->vel[0] = zeroValue;
                cam->vel[1] = zeroValue;
                cam->vel[2] = zeroValue;
                cam->avel[0] = zeroValue;
                cam->avel[1] = zeroValue;
                cam->avel[2] = zeroValue;

                dx = cam->attn[0] - oldAttentionX;
                dy = cam->attn[1] - oldAttentionY;
                dz = cam->attn[2] - oldAttentionZ;
                distance = sqrtf(dz * dz + (dx * dx + dy * dy));
                if (distance < 0.3) {
                    transitionParts = 1;
                }
                dx *= 0.1;
                dy *= 0.1;
                dz *= 0.1;
                cam->attn[0] = oldAttentionX + dx;
                cam->attn[1] = oldAttentionY + dy;
                cam->attn[2] = oldAttentionZ + dz;

                dx = cam->wpos[0] - oldPositionX;
                dy = cam->wpos[1] - oldPositionY;
                dz = cam->wpos[2] - oldPositionZ;
                distance = sqrtf(dz * dz + (dx * dx + dy * dy));
                if (distance < 0.3) {
                    transitionParts--;
                }
                dx *= 0.1;
                dy *= 0.1;
                dz *= 0.1;
                cam->wpos[0] = oldPositionX + dx;
                cam->wpos[1] = oldPositionY + dy;
                cam->wpos[2] = oldPositionZ + dz;
                FollowRender(camIdx, cam);
            } else {
                gScriptedCameraState -= gFrameTicks;
                if (gScriptedCameraState <= 1) {
                    gScriptedCameraState = 1;
                }
                if (gScriptedCameraState < 45) {
                    for (scriptedPlayer = 0; scriptedPlayer < 4;
                         scriptedPlayer++) {
                        if (gPlayers[scriptedPlayer].state == 1 &&
                            (PlayerControl[scriptedPlayer].edges & 0x020000FF) != 0) {
                            gScriptedCameraState = 1;
                        }
                    }
                }
            }
            if (transitionParts == 0) {
                cam->trans_mode = -1;
                if (level_intro_state != 0) {
                    if (stageinst_blit != 0) {
                        MBRemoveBlit(stageinst_blit);
                        stageinst_blit = 0;
                    }
                    level_intro_state = 0;
                    gScriptedCameraState = 0;
                    for (resetPlayer = 0; resetPlayer < 4; resetPlayer++) {
                        if (gPlayers[resetPlayer].state == 1) {
                            gPlayers[resetPlayer].come_to_see = 4;
                        }
                    }
                }
            }
            break;

        default:
            calc_cam_pyr_8002A97C(camIdx, 1);
            if (gCameraTargetCount > 0) {
                get_attn_pos_8002C9A8(camIdx, cam->attn);
            } else {
                cam->attn[0] = gDefaultPlayerPosition[0];
                cam->attn[1] = gDefaultPlayerPosition[1];
                cam->attn[2] = gDefaultPlayerPosition[2];
                cam->attn_dest[0] = cam->attn[0];
                cam->attn_dest[1] = cam->attn[1];
                cam->attn_dest[2] = cam->attn[2];
                cam->attn_dest_no_offset[0] = cam->attn[0];
                cam->attn_dest_no_offset[1] = cam->attn[1];
                cam->attn_dest_no_offset[2] = cam->attn[2];
            }
            zeroValue = 0.0f;
            cam->delta[0] = zeroValue;
            cam->delta[1] = zeroValue;
            cam->delta[2] = zeroValue;
            calc_cam_pyr_8002A97C(camIdx, 1);
            get_cam_wpos_8002ABE0(camIdx);
            zeroValue = 0.0f;
            cam->vel[0] = zeroValue;
            cam->vel[1] = zeroValue;
            cam->vel[2] = zeroValue;
            cam->avel[0] = zeroValue;
            cam->avel[1] = zeroValue;
            cam->avel[2] = zeroValue;
            FollowNormalizePosition(cam);
            FollowRender(camIdx, cam);
            ProcCamera_8002E548(camIdx, 0);
            zoom_dir = 0;
            cam->trans_mode = -1;
            break;
        }
    }

    if (cam->trans_mode >= 0) {
        return;
    }

    offscreen = 0;
    get_attn_pos_8002C9A8(camIdx, focus);
    positionCount = gCameraTargetPositionCount;
    if (positionCount == 6) {
        for (i = 0; i < 6; i++) {
            followPositions[i][0] = followPositions[i + 1][0];
            followPositions[i][1] = followPositions[i + 1][1];
            followPositions[i][2] = followPositions[i + 1][2];
        }
    }
    followPositions[positionCount][0] = focus[0];
    followPositions[positionCount][1] = focus[1];
    followPositions[positionCount][2] = focus[2];
    if (positionCount < 6) {
        gCameraTargetPositionCount++;
    }

    AverageCameraTargetPosition_8002A890(focus);
    cam->delta[0] = focus[0] - cam->attn[0];
    cam->delta[1] = focus[1] - cam->attn[1];
    cam->delta[2] = focus[2] - cam->attn[2];
    if (adjust_radius_8002B2D4(camIdx) == 0) {
        return;
    }

    distance = sqrtf(cam->delta[0] * cam->delta[0] + cam->delta[1] * cam->delta[1] + cam->delta[2] * cam->delta[2]);

    targetExtent = cam_spd;
    ts_old = trans_speed;
    if (targetExtent < 0.6) {
        trans_speed = (f32)(0.7 * gFrameTicks);
        ld_max = 16.0f;
    } else if (targetExtent >= 0.9) {
        trans_speed = (f32)(0.25 * gFrameTicks);
        ld_max = 24.5f;
    } else {
        f64 extentDelta = 0.9 - targetExtent;
        f64 k = 8.5;
        trans_speed = (f32)(1.4999999999999996 * extentDelta + 0.25);
        ld_max = (f32)(24.5 - 3.33333333 * (extentDelta * k));
    }

    if (gCamTargetItemIdx < 0 && targetExtent >= 1.0) {
        trans_speed = targetExtent * (f32)gFrameTicks;
        ld_max = 10.0f;
    } else {
        previousSpeed = ts_old;
        desiredSpeed = trans_speed;
        if (previousSpeed < desiredSpeed) {
            if (desiredSpeed - previousSpeed > 0.6) {
                trans_speed = (f32)(0.6 + previousSpeed);
            }
        } else if (previousSpeed - desiredSpeed > 0.6) {
            trans_speed = (f32)(previousSpeed - 0.6);
        }
    }

    if (distance >= trans_speed) {
        maximumStep = ld_max;
        if (distance > maximumStep) {
            distance = maximumStep;
        }
        scale = trans_speed / distance;
        cam->delta[0] *= scale;
        cam->delta[1] *= scale;
        cam->delta[2] *= scale;
    }
    cam->attn[0] += cam->delta[0];
    cam->attn[1] += cam->delta[1];
    cam->attn[2] += cam->delta[2];

    calc_cam_pyr_8002A97C(camIdx, 0);
    get_cam_wpos_8002ABE0(camIdx);
    zeroValue = 0.0f;
    cam->vel[0] = zeroValue;
    cam->vel[1] = zeroValue;
    cam->vel[2] = zeroValue;
    cam->avel[0] = zeroValue;
    cam->avel[1] = zeroValue;
    cam->avel[2] = zeroValue;
    if (radius_changed != 0) {
        FollowNormalizePosition(cam);
    }
    FollowRender(camIdx, cam);

    if (camera_change_enabled != 0 && gNumTransmitters != 0 &&
        ((cam->radius >= cam_max_rad && gCamTargetItemIdx < 0) ||
         ((f64)cam->radius >= 80.0 && gCamTargetItemIdx >= 0)) &&
        (lock_zoom_in == 0 || supervisor_yaw != savedYaw)) {
        playerData = gPlayers;
        for (viewportPlayer = 0; viewportPlayer < 4;
             viewportPlayer++, playerData++) {
            if (playerData->state == 1) {
                FollowGetScreenPos((Camera*)(state + CAMERA_STATE_CAMERAS_OFF),
                                   0, &dx, &screenY,
                                   playerData->col_pos);
                if (dx < (f32)(cam_screen_min_x + 30) ||
                    dx > (f32)(cam_screen_max_x - 30) ||
                    screenY > (f32)(cam_screen_max_y - 20) ||
                    screenY < (f32)(cam_screen_min_y + 40)) {
                    offscreen = 1;
                }
            }
        }
        if (offscreen != 0) {
            CopyCam((u8*)backup, (u8*)cam);
            rot_dir = (s32)savedTurn;
            supervisor_pitch = savedPitch;
            supervisor_yaw = savedYaw;
        }
        camera_set_modes_idx_80023ED0((CameraStateView*)state, 5, CAM_OFF,
                             ((CameraStateView*)state)->cameras[5].a_mode);
    }
}
#undef backup
#undef followPositions
#undef FOLLOW_NORMALIZE_POSITION
#undef FOLLOW_RENDER







/* Earlier CAMERA.OBJ form of DiffRate, including the no-transmitter path. */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset




#pragma opt_common_subs off

#pragma opt_common_subs on





/*
 * camera_approach_yaw -- rate-limit the camera's yaw field (cam+0xA8) toward
 * `target`, wrapping through the shortest arc, at up to ~2 degrees per frame
 * step (scaled by the frame delta).  Returns the new yaw; the caller stores
 * it back.  Snaps to the target once within one step.
 */
#pragma opt_propagation off

#pragma opt_propagation reset



#pragma opt_common_subs off

#pragma opt_common_subs on

#pragma opt_common_subs off


#define CAMERA_LATCH_CHANGE()                                              \
    do {                                                                   \
        camreset_mode = 1;                                                  \
        need_camreset = 1;                                                  \
        if (camreset_timer < 60) {                                           \
            camreset_timer = 60;                                             \
        }                                                                  \
        if ((f64)cam_spd < 0.9) {                            \
            camreset_timer = 0;                                              \
        }                                                                  \
    } while (0)

#define CAMERA_SUPERVISOR_ABS(field, value)                                \
    (scratch.field = (value),                                              \
     *(u32*)&scratch.field &= 0x7FFFFFFF, scratch.field)



#undef CAMERA_LATCH_CHANGE
#undef CAMERA_SUPERVISOR_ABS
#pragma opt_common_subs on

/* ------------------------------------------------------------------ */
/* CAMERA.OBJ tail, 0x8002951C..0x8002EFE8 (previously carried by combat.c). */
/* ------------------------------------------------------------------ */

extern plyr_data* gPlyrData[];
extern CameraTarget gCameraTargets[15];
extern f32 gRecorderCameraPosition[3];

extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 gClockFrameNumber;
extern f32 gGameTime;
extern f32 gClockTime;
extern s32 InfFrame;
extern s32 sLastVBlankCounter;
extern f32 gClockFrameReciprocal;
extern f32 gClockFrameStep;
extern f32 gClockPreviousTime;
extern s32 sLastTimerCount;
extern u32 sLastFrameTime;
extern s32 sClockAccumulator;
extern u32 gClockElapsedTime;
extern u32 gClockCurrentTime;
extern s32 gClockStepTicks;

extern u32 pbLoad;
extern s32 gGameBusy;
extern s32 options_state;
extern s32 gGameplayPauseTimer;
extern s32 gModalRenderDepth;
extern s32 gGameMode;
extern s32 gNumEnemies;
extern s32 gBossType;

extern ClockInputPair gControllerButtons;
extern ClockInputPair sPreviousFlags;
extern s32 sFlags;
extern s32 sPreviousFlagsLo;
extern Player gPlayers[];

extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void* WeapHoldFxTree[4][5];
extern void* FamiliarSpit[5];
extern void* FamiliarTree[4][2];
extern void* EnemyMissileTree[28][3];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern void* BallistaTree;
extern void* BossElecTree;
extern void* BossAcidTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* WingsTree;
extern void* PojoTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern s32 WeaponStreakTex;
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern char EnemyMissileDesc[3][8];
extern MissileDescription PlayerMissileDesc[16];
extern char DmgTypeDesc[5][8];

/* cross-TU references */
void CopyMat4(f32* src, f32* dst);
extern f64 __frsqrte(f64 x);
extern f32 atan2(f32 y, f32 x);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
f32 smallsqrt(f32 value);
f32 NormalVector2D(f32* v);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 depth);
u32 pbGetTime(void);
void MBWindowZoom(f32 zoom);
void ErrorPrintf(char* format, ...);
void FatalError(char* format, s32 code);
void* EnemyTypePrefix(s32 enemyType);
void* AtreeMatch(void* tree, char* name, s32 required);
void DeleteItem(void* item, s32 immediate);
extern void* memset(void* dst, int value, size_t size);

/* stage-info banner (combat.c title-card display) */
extern level_data* gCurLevel;
extern s32 gCurLevelIdx;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern void* stageinst_blit;
extern f32 stage_scale;
extern s32 StringTextWidth(s32 id, s32 a, f32 scale);
extern s32 StringTextHeight(s32 id, s32 a, s32 b, f32 scale);
extern void* MBNewBlit(void* tex, s32 x, s32 y);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void AudioStunPlayers(void);
extern void AudioGrabGold(void);
extern void AudioFindExit(void);

/* missile atree lookup */
extern void* gWadAtreeHeaders[];
extern char* EnemyTypeDesc(s32 type);
extern s32 toupper(s32 c);
extern s32 sprintf(char* dst, const char* fmt, ...);

/* shared camera math constants (.sdata2) */
extern s32 lock_transmitter;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern s32 level_intro_state;
extern s32 cur_cam_idx;
extern s32 gScriptedCameraState;
extern s32 wave_end_state;
extern s32 gNumTransmitters;
extern s32 zoom_dir;  /* wall-hug flag */
extern s32 gCamTargetItemIdx;
extern f32 cam_max_rad;
extern s32 radius_changed;  /* radius-moved flag */
extern s32 ignore_cam_limit;
extern s32 camhit_edge;
/* get_cam_dist: FOV/screen-fit constants + wall-hug state */
extern f32 cam_min_rad;
extern f32 cam_spd;
extern s32 cam_screen_max_x, cam_screen_min_x, cam_screen_max_y, cam_screen_min_y;
extern s32 lock_zoom_in, gCurWorldIdx;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[];  /* exp: hit+flag */
extern s32 ene_exp_kill_alt[];  /* exp: kill+flag */
extern s32 ene_exp_hit[];  /* exp: hit */
extern s32 ene_exp_kill[];  /* exp: kill */
extern void AddExp(s32 playerIdx, s32 exp, s32 award);
extern s32 msgPost();
s32 start_magic();

/* Low-level combat services recovered in other game TUs.  K&R declarations
 * retain the original vararg/floating-register call contracts. */
extern void damage_enemy();
extern s32 damage_player(s32 i, f32 dmg, s32 mode, u32 flags, f32* dir);
extern s32 StartFXTree();
extern void SfxSetDamage();
extern void SfxSetHit();
extern void SfxSetMat();
extern void SfxSetOwner();

/* in-TU forward references */
void recalc_lookat(s32 camIdx, s32 snap);
void init_targets(void);
s32 LineCylinderCollide(f32* center, f32 radius, f32 halfHeight,
                        f32* from, f32* to, f32* hit, s32 directional);
s32 StartMissile(s32 owner, f32* position, f32* velocity, u32 damageType,
                 MissileInfo* desc, void* missileTree, s32 variant,
                 u32 extraFlags, f32 scale, f32 damageMag);
/* StartMissile FX/vibration constants */
extern s32 optionsAudioAndPrefs30[8];
extern u32 class_color[], class_color_alpha[];
void SfxSetPhysics();
void SfxSetStreak();

#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))
#define PLAYER_STRIDE 0x335C
#define ENEMY_STRIDE  0x394

/*
 * DiffRate_8002951C -- rate-limit a camera angular value.  CameraSupervisor supplies
 * the destination and rate state; wrapping before the comparison is critical
 * because the shortest turn can cross +/-pi.
 */
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
extern s32 rot_dir;
void CameraSupervisor(s32 camIdx);



/*
 * CameraSupervisor -- integrate camera position, angle, and attention
 * velocities for one camera.  The GCN implementation also applies collision
 * limits; those limits are represented by the per-axis limit vectors.
 */
extern f32 att_blend_ratio, att_unit_dy_old, att_unit_dp, att_unit_dp_old;
extern f32 supervisor_pitch, game_cam_pitch;
extern s32 closest_trans1, closest_trans2, sNumTriggerCameras, flyby_cam_time, pitch_dir; /* 0x28 */

#define TC_X(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, x)))
#define TC_Y(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, y)))
#define TC_Z(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, z)))








/* Initialize or advance the game camera's scripted transition. */
extern s32 gScriptedCameraState;
void write_stage_info(s32 mode);











/* calc_cam_pyr_8002A97C: derive camera pitch/yaw for the active look mode. */
extern s32 gNumTransmitters, cam_dir, gScriptedCameraState;
extern f32 supervisor_pitch, game_cam_pitch, supervisor_yaw;



/*
 * get_cam_wpos_8002ABE0 -- derive a collision-safe world position for the camera.
 * The target performs several world traces; retaining the radial placement
 * and last-good-position fallback makes this usable by a native port even
 * before the world-collision adapter is available.
 */
extern s32 yaw_timer;

/* Place the camera radially behind its attention point, rotating yaw to a
 * clear angle and lifting pitch until no tracked target blocks the view. */








/*
 * someone_will_be_off_screen -- project active target positions into the
 * current camera and report whether their normalized extents exceed a margin.
 * The GCN renderer's integer viewport conversion is folded into the matrix
 * multiply here.
 */



/*
 * StandardCamera_8002B828 -- multiplayer framing loop.  It updates the focus point,
 * radius and radial camera position, then derives the camera orientation.
 */
extern s32 SupervisorMode, supervisor_trans1, supervisor_trans2, camreset_mode;
extern s32 SupervisorTimer;
extern f32 HorzOffset, VertOffset;










#pragma opt_propagation off

#pragma opt_propagation reset

#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 gGameMode, active_player_mask, camhit_edge_skip;
/* This TU's former file-local `CombatItem` was a partial view of the shipped
 * Item (game/item.h): info@0x00, attn_pos@0x44 == objgrp.attn_pos,
 * activetime@0xC6 and data@0xDC all line up, so the real type is used. */



#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 disp_find_exit, boss_target_added, camreset_timer, trans_lock_timer, lbl_80344474;
extern s32 gCameraTargetPositionCount, gCameraTargetMode, prev_transmitter, retarget_timer, lbl_803443F0;
extern s32 lbl_80344550, shake_type, shaking, shake_count, shake_delay;
extern s32 shake_priority, wave_end_state, WindowFudge, WindowLeftLim;
extern s32 WindowRightLim, WindowTopLim, WindowBottomLim, cam_screen_min_y, cam_screen_max_y;
extern s32 cam_screen_min_x, gNumEnemies, lbl_803447F8;
extern s32 flyby_orbit, attract_cam_mode, attract_timer, lbl_80344A28;
extern u8* sSpecialTransmitter;
extern f32 cam_min_pitch;
extern f32 ts_old, trans_speed, shake_rad;
extern f32 gCameraWindowScaleY, gCameraWindowScaleX;
extern f32 att_face_yaw_vel, att_face_pitch_vel, att_move_yaw_vel, att_move_pitch_vel;
extern f32 att_move_pitch, att_move_yaw, adp, ady;
extern f32 att_face_pitch, att_face_yaw;
extern f32 gWorldFloorMinY;
extern f32 gDefaultPlayerPosition[];
extern u8* gMBCurWindow;
void ChangeWindow(void);
s32 find_closest_milestone(f32* pos);

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)(cs + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, c_mode)) != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }



extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;

extern s32 WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge;







/*
 * screen_limitation -- keep the active camera inside its configured world
 * limits.  The debug build also printed selectable object information here;
 * clamping is the runtime-relevant part of the routine.
 */
extern s32 EnemyDescType(char* desc);
extern char* enemy_type_names[];
#pragma pop

/* ===== auto/text_80024F30.c ===== */
#pragma push

extern s32 radius_changed;
f32 atan2(f32, f32);

static inline u8 *FindTarget_80024F30(void) {
    s32 i;
    s32 idx = gCameras[0].pn;
    for (i = 0; i < 4; i++) {
        Player *o = &gPlayers[idx];
        if (o->state == 1 || o->state == 4) {
            gCameras[0].pn = idx;
            return (u8 *)o->mat;
        }
        idx++;
        if (idx >= 4) {
            idx = 0;
        }
    }
    return NULL;
}

static inline f32 TargetAngle_80024F30(u8 *obj) {
    f32 z = *(f32 *)(obj + 0x28);
    f32 x = *(f32 *)(obj + 0x20);
    return atan2(x, z);
}

static inline void SetCamDist_80024F30(Camera *cam, f32 dist) {
    f32 d[3];
    d[0] = cam->attn[0] - cam->wpos[0];
    d[1] = cam->attn[1] - cam->wpos[1];
    d[2] = cam->attn[2] - cam->wpos[2];
    SlowNormalVector(d);
    cam->attn[0] = d[0] * dist + cam->wpos[0];
    cam->attn[1] = d[1] * dist + cam->wpos[1];
    cam->attn[2] = d[2] * dist + cam->wpos[2];
}

static inline void SetView_80024F30(s32 arg0, Camera *cam) {
    f32 dir[3];
    f32 a[3];
    f32 b[3];
    a[0] = cam->wpos[0];
    a[1] = cam->wpos[1];
    a[2] = cam->wpos[2];
    b[0] = cam->attn[0];
    b[1] = cam->attn[1];
    b[2] = cam->attn[2];
    StandardCamera_8002B828(arg0);
    DoShake(a, b);
    dir[0] = b[0] - a[0];
    dir[1] = b[1] - a[1];
    dir[2] = b[2] - a[2];
    LookInDirection(dir, &cam->mat[0][0]);
}

void camera_mode_target(s32 arg0) {
    Camera *cam = &gCameras[arg0];
    f32 unused[5];
    f32 v[3];
    f32 in[3];
    f32 m[16];
    s32 reset;
    f32 base;
    f32 x;
    f32 y;
    f32 z;
    f32 len;
    f32 spd;
    f32 s;
    f32 diff;
    f32 step;
    f32 turn;

    reset = (cam->camobj == NULL) ? -1 : 0;
    cam->camobj = (struct OBJGRP *)FindTarget_80024F30();
    if (cam->camobj != NULL && *(u32 *)((u8 *)cam->camobj + 0x60) != 0) {
        if (reset != 0) {
            cam->trans_mode = 0;
        }
        base = TargetAngle_80024F30((u8 *)cam->camobj);
        switch (cam->trans_mode) {
        case 0:
            cam->pyr[0] = 0.0f;
            cam->pyr[1] = base;
            cam->pyr[2] = 0.0f;
            cam->trans_mode++;
            /* fallthrough */
        case 1:
            cam->attn[0] = *(f32 *)((u8 *)cam->camobj + 0x40);
            cam->attn[1] = *(f32 *)((u8 *)cam->camobj + 0x44);
            cam->attn[2] = *(f32 *)((u8 *)cam->camobj + 0x48);
            x = cam->attn[0] - cam->wpos[0];
            y = cam->attn[1] - cam->wpos[1];
            z = cam->attn[2] - cam->wpos[2];
            if ((len = x * x + y * y + z * z) > 0.0f) {
                volatile f32 t;
                f64 guess = __frsqrte((f64)len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                guess = 0.5 * guess * (3.0 - guess * guess * len);
                t = (f32)(len * guess);
                len = t;
            }
            v[0] = x;
            v[1] = y;
            v[2] = z;
            spd = len;
            if (len >= 1.0) {
                if (len >= 15.0) {
                    spd = 15.0f;
                }
                s = 1.0 / spd;
                v[0] *= s;
                v[1] *= s;
                v[2] *= s;
                cam->wpos[0] += v[0];
                cam->wpos[1] += v[1];
                cam->wpos[2] += v[2];
                v[0] = cam->wpos[0] - cam->attn[0];
                v[1] = cam->wpos[1] - cam->attn[1];
                v[2] = cam->wpos[2] - cam->attn[2];
                cam->radius = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
                cam->pyr[0] = get_pitch(&cam->wpos[0], &cam->attn[0]);
                cam->pyr[1] = get_yaw(&cam->wpos[0], &cam->attn[0]);
                SetView_80024F30(arg0, cam);
            } else {
                cam->pyr[1] = AddAngle(cam->pyr[1], 3.141592654);
                cam->radius = 15.0f;
                radius_changed = 1;
                cam->trans_mode++;
            }
            break;
        case 2:
            turn = cam->pyr[0];
            if (0.0 != turn) {
                step = 0.05 * (u32)(s32)gFrameTicks;
                if (turn < 0.0f) {
                    cam->pyr[0] = AddAngle(turn, step);
                    if (cam->pyr[0] >= 0.0) {
                        cam->pyr[0] = 0.0f;
                    }
                } else {
                    cam->pyr[0] = SubAngle(turn, step);
                    if (cam->pyr[0] <= 0.0) {
                        cam->pyr[0] = 0.0f;
                    }
                }
            }
            diff = FixAngle(cam->pyr[1] - base);
            if (0.0 != diff) {
                step = (3.141592654 / 90.0) * (u32)(s32)gFrameTicks;
                if (diff < 0.0f) {
                    cam->pyr[1] = AddAngle(cam->pyr[1], step);
                    if (FixAngle(cam->pyr[1] - base) >= 0.0) {
                        cam->pyr[1] = base;
                    }
                } else {
                    cam->pyr[1] = SubAngle(cam->pyr[1], step);
                    if (FixAngle(cam->pyr[1] - base) <= 0.0) {
                        cam->pyr[1] = base;
                    }
                }
            }
            if (0.0 == cam->pyr[0] && cam->pyr[1] == base) {
                cam->trans_mode = -1;
            }
            break;
        default:
            cam->pyr[1] = base;
            cam->pyr[2] = 0.0f;
            break;
        }
        if (cam->trans_mode != 1) {
            cam->wpos[0] = *(f32 *)((u8 *)cam->camobj + 0x40);
            cam->wpos[1] = *(f32 *)((u8 *)cam->camobj + 0x44);
            cam->wpos[2] = *(f32 *)((u8 *)cam->camobj + 0x48);
            CreateYPRMatrix(m, &cam->pyr[0]);
            in[0] = 0.0f;
            in[1] = 0.0f;
            in[2] = cam->radius;
            WorldVector(in, v, m);
            cam->attn[0] = cam->wpos[0] + v[0];
            cam->attn[1] = cam->wpos[1] + v[1];
            cam->attn[2] = cam->wpos[2] + v[2];
            if (radius_changed != 0) {
                SetCamDist_80024F30(cam, cam->radius);
            }
            SetView_80024F30(arg0, cam);
        }
    }
}
#pragma pop

/* ===== auto/text_80025640.c ===== */
#pragma push
#define gPlayers_80025640 ((u8 *)gPlayers)
extern s32 radius_changed, gCamTargetItemIdx, lbl_80344A28, cam_screen_min_x, cam_screen_max_x, cam_screen_max_y, cam_screen_min_y, lock_zoom_in;
extern f32 cam_spd, ld_max, trans_speed, cam_max_rad, game_cam_pitch;
#define F(o) (*(f32 *)(b + (o)))

typedef struct CameraView_80025640 {
    /* 0x00 */ s32 active;
    /* 0x04 */ f32 mtx[12];
    /* 0x34 */ u8 _pad34[0x158];
} CameraView_80025640;

typedef struct CameraStateMatView_80025640 {
    /* 0x00 */ u8 _pad00[0xCC];
    /* 0xCC */ f32 mtx[12];
    /* 0xFC */ u8 _padFC[0x90];
} CameraStateMatView_80025640;

typedef struct CameraStateView_80025640 {
    /* 0x00 */ u8 _pad00[0xC8];
    /* 0xC8 */ CameraView_80025640 cams[6];
} CameraStateView_80025640;


static inline f32 sqrtf_80025640(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f64 speedRange(void) { return 24.5 - 16.0; }

static inline void getSpeedLimits(void) {
    f64 t;
    if (cam_spd < 0.6) {
        trans_speed = 0.7 * gFrameTicks;
        ld_max = 16.0f;
    } else if (cam_spd >= 0.9) {
        trans_speed = 0.25 * gFrameTicks;
        ld_max = 24.5f;
    } else {
        t = 0.9 - cam_spd;
        trans_speed = 1.4999999999999996 * t + 0.25;
        ld_max = 24.5 - 3.33333333 * (t * speedRange());
    }
    if (gCamTargetItemIdx < 0 && cam_spd >= 1.0) {
        trans_speed = cam_spd * gFrameTicks;
        ld_max = 10.0f;
    }
}

static inline void limitTarget(u8 *b) {
    f32 d[3];
    f32 k = F(0xC4);
    d[0] = F(0x64) - F(0x12C);
    d[1] = F(0x68) - F(0x130);
    d[2] = F(0x6C) - F(0x134);
    SlowNormalVector(d);
    F(0x64) = d[0] * k + F(0x12C);
    F(0x68) = d[1] * k + F(0x130);
    F(0x6C) = d[2] * k + F(0x134);
}

static inline void resetView(void) {
    f32 saved = game_cam_pitch;
    calc_cam_pyr_8002A97C(5, 0);
    game_cam_pitch = saved;
}

static inline void updateView(u8 *b) {
    f32 d[3];
    f32 from[3];
    f32 to[3];
    from[0] = F(0x64);
    from[1] = F(0x68);
    from[2] = F(0x6C);
    to[0] = F(0x12C);
    to[1] = F(0x130);
    to[2] = F(0x134);
    StandardCamera_8002B828(5);
    DoShake(from, to);
    d[0] = to[0] - from[0];
    d[1] = to[1] - from[1];
    d[2] = to[2] - from[2];
    LookInDirection(d, (f32 *)(b + 4));
}

static inline void checkOnScreen(u8 *p, f32 *mtx, s32 cam, s32 i, s32 *ret) {
    f32 v[2];
    s16 pos[2];
    MBWindowProject((f32 *)(p + 0x54), mtx, 0, pos);
    v[0] = pos[0];
    v[1] = pos[1];
    if (pos[0] < (f32)(cam_screen_min_x + 0x1E) || v[0] > (f32)(cam_screen_max_x - 0x1E) ||
        v[1] > (f32)(cam_screen_max_y - 0x14) || v[1] < (f32)(cam_screen_min_y + 0x28)) {
        lock_zoom_in = 0;
        *ret = 1;
        if (lbl_80344A28 == 0) {
            dbgTextPrintfCol(0xA, i + 0xB, "PLR %d WILL BE OUT", i);
        }
    } else if (lbl_80344A28 == 0) {
        dbgTextPrintfCol(0xA, i + 0xB, "                 ");
    }
    if (lbl_80344A28 == 0) {
        dbgTextPrintfCol(0x28, i + 0xB, "X=%3d, Y=%3d, C=%d  ", (s32)v[0], (s32)v[1], *ret);
    }
}

static inline void shiftState(u8 *b, s32 mode) {
    if (*(s32 *)(b + 0xEC) != 0) {
        *(s32 *)(b + 0xF0) = *(s32 *)(b + 0xEC);
        *(s32 *)(b + 0xEC) = 0;
    }
    if (mode != *(s32 *)(b + 0xF8)) {
        *(s32 *)(b + 0xFC) = *(s32 *)(b + 0xF8);
        *(s32 *)(b + 0xF8) = mode;
    }
    *(s32 *)b = 0;
}

#define sCamHead gCameraStateRaw
#define sCams (((CameraStateView_80025640 *)gCameraStateRaw)->cams)
s32 debug_camera_pos(s32 arg0) {
    u8 *base = sCamHead;
    u8 *b = (u8 *)&sCams[5];
    u8 *p;
    s32 i;
    s32 n = 5;
    s32 ret = 0;
    f32 cur[3];
    f32 len;
    f32 mx;
    f32 sc;
    CameraView_80025640 *cams = sCams;

    CopyCam((u8 *)cams, b);
    get_attn_pos_8002C9A8(5, cur);
    radius_changed = 0;
    adjust_radius_8002B2D4(5);
    F(0x14C) = cur[0] - F(0x12C);
    F(0x150) = cur[1] - F(0x130);
    F(0x154) = cur[2] - F(0x134);
    len = sqrtf_80025640(F(0x154) * F(0x154) + (F(0x14C) * F(0x14C) + F(0x150) * F(0x150)));
    getSpeedLimits();
    if (len >= trans_speed) {
        mx = ld_max;
        if (len > mx) len = mx;
        sc = trans_speed / len;
        F(0x14C) *= sc;
        F(0x150) *= sc;
        F(0x154) *= sc;
    }
    F(0x12C) += F(0x14C);
    F(0x130) += F(0x150);
    F(0x134) += F(0x154);
    resetView();
    get_cam_wpos_8002ABE0(5);
    F(0x84) = 0.0f;
    F(0x88) = 0.0f;
    F(0x8C) = 0.0f;
    F(0x94) = 0.0f;
    F(0x98) = 0.0f;
    F(0x9C) = 0.0f;
    if (radius_changed != 0) {
        limitTarget(b);
    }
    updateView(b);
    ProcCamera_8002E548(5, 0);
    if (lbl_80344A28 == 0) {
        dbgTextPrintfCol(0x28, 9, "PRE CAM=(%3d,%3d,%3d)", (s32)F(0x64), (s32)F(0x68), (s32)F(0x6C));
        dbgTextPrintfCol(0x28, 0xA, "PRE ATN=(%3d,%3d,%3d)", (s32)F(0x12C), (s32)F(0x130), (s32)F(0x134));
    }
    for (i = 0, p = gPlayers_80025640; i <= arg0; i++, p += 0x335C) {
        if (*(s32 *)(p + 0xE8) == 1) {
            checkOnScreen(p, &((Camera *)(base + CAMERA_STATE_CAMERAS_OFF))[n].mat[0][0], n, i, &ret);
        }
    }
    shiftState(b, *(s32 *)(base + 0x97C));
    if (F(0xC4) < cam_max_rad || (F(0xC4) < 80.0 && gCamTargetItemIdx != 0)) {
        ret = 0;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_80025CEC.c ===== */
#pragma push
typedef struct {
    /* 0x00 */ u8 pad0[4];
    /* 0x04 */ void *obj;
    /* 0x08 */ u8 pad8[0x24];
    /* 0x2C */ f32 adj_scrnHY;
    /* 0x30 */ u8 pad30[4];
    /* 0x34 */ f32 adj_scrnFY;
} CameraTargetView_80025CEC;

typedef struct {
    /* 0x000 */ u8 pad0[0xCC];
    /* 0x0CC */ f32 view[48];
    /* 0x18C */ f32 radius;
    /* 0x190 */ u8 pad190[0x64];
    /* 0x1F4 */ f32 attn[3];
    /* 0x200 */ u8 pad200[0xA10 - 0x200];
    /* 0xA10 */ CameraTargetView_80025CEC entries[15];
} CameraStateView_80025CEC;

typedef struct {
    /* 0x000 */ u8 pad0[0x14];
    /* 0x014 */ u8 obj[0x30];
    /* 0x044 */ f32 pos44[3];
    /* 0x050 */ u8 pad50[4];
    /* 0x054 */ f32 pos[3];
    /* 0x060 */ u8 pad60[0x204 - 0x60];
    /* 0x204 */ s32 state;
    /* 0x208 */ u8 pad208[0x838 - 0x208];
    /* 0x838 */ f32 offset[3];
    /* 0x844 */ u8 pad844[0x8A0 - 0x844];
    /* 0x8A0 */ f32 scrX;
    /* 0x8A4 */ f32 scrY;
    /* 0x8A8 */ u8 pad8A8[0x335C - 0x8A8];
} PlayerView_80025CEC;

typedef struct {
    u8 pad0[8];
    f32 hcenter;
    f32 vcenter;
} WindowView_80025CEC;

#define gCameraState_80025CEC (*(CameraStateView_80025CEC *)gCameraStateRaw)
#define gPlayers_80025CEC ((PlayerView_80025CEC *)gPlayers)
extern s32 camera_change_enabled;
extern s32 gBossType;
extern s32 ignore_cam_limit;
extern f32 cam_spd;
extern s32 camreset_timer;
extern s32 need_camreset;
extern s32 camreset_mode;
extern s32 cam_screen_min_y;
extern s32 cam_screen_max_y;
extern s32 cam_screen_max_x;
extern s32 cam_screen_min_x;
extern f32 cam_max_rad;
extern s32 gCameraTargetCount;
extern s32 gCamTargetItemIdx;
#define lbl_80344EE8_80025CEC ((WindowView_80025CEC *)gMBCurWindow)


static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 sqrtf80025CEC(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline void SetLock80025CEC(s32 time, s32 mode) {
    if (camera_change_enabled != 0) {
        camreset_mode = mode;
        need_camreset = 1;
        if (camreset_timer < time) {
            camreset_timer = time;
        }
        if (mode < 2 && cam_spd < 0.9) {
            camreset_timer = 0;
        }
    }
}

static inline f32 VecLen80025CEC(f32 *v) { return sqrtf80025CEC(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
#define MIN_X (cam_screen_min_x + 0x1E)
#define MAX_X (cam_screen_max_x - 0x1E)
#define MIN_Y (cam_screen_min_y + 0x28)
#define MAX_Y (cam_screen_max_y - 0x14)

s32 camera_debug_supervisor(s32 arg0, f32 *move) {
    CameraStateView *mgr = (CameraStateView *)gCameraStateRaw;
    PlayerView_80025CEC *p = &gPlayers_80025CEC[arg0];
    s32 h = MBScreenHeight();
    s32 w = MBScreenWidth();
    f32 pos[3];
    f32 unused1[2];
    f32 pos2[3];
    f32 rel[3];
    f32 relNew[3];
    f32 unused2[4];
    f32 len;
    f32 len2;
    s16 scr[2];
    s16 scr2[2];
    f32 prevX;
    f32 prevY;
    f32 x;
    f32 y;
    f32 *view;
    CameraTarget *e;
    s32 i;

    if (p->state == 0x1D) {
        return 0;
    }

    view = &mgr->cameras[0].mat[0][0];
    prevX = p->scrX;
    prevY = p->scrY;
    pos[0] = p->pos[0] + move[0];
    pos[1] = p->pos[1] + move[1];
    pos[2] = p->pos[2] + move[2];
    MBWindowProject(pos, view, 0, scr);
    x = scr[0];
    y = scr[1];

    for (i = 0, e = mgr->targets; i < 15; i++, e++) {
        if (e->object == (CameraObjectView *)p->obj) {
            break;
        }
    }
    if (i < 15) {
        if (e->limitedTop[1] - e->limitedBottom[1] >= 0.6 * (MAX_Y - MIN_Y)) {
            pos2[0] = p->pos44[0] + move[0];
            pos2[1] = p->pos44[1] + move[1];
            pos2[2] = p->pos44[2] + move[2];
            MBWindowProject(pos2, view, 0, scr2);
            if (e->limitedTop[1] - e->limitedBottom[1] <= y - scr2[1]) {
                move[0] = 0.0f;
                move[1] = 0.0f;
                move[2] = 0.0f;
            }
        }
    }

    if (x > MIN_X && x < MAX_X && y > MIN_Y && y < MAX_Y) {
        if (gCameraTargetCount > 1 && (prevX <= MIN_X || prevX >= MAX_X || prevY <= MIN_Y || prevY >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || gCamTargetItemIdx < 0)) {
            SetLock80025CEC(60, 1);
        }
        return 1;
    }

    if (prevX > MIN_X && prevX < MAX_X && x > MIN_X && x < MAX_X &&
        fabsf_inline(prevY - lbl_80344EE8_80025CEC->vcenter) > fabsf_inline(y - lbl_80344EE8_80025CEC->vcenter)) {
        if (gCameraTargetCount > 1 && (prevY <= MIN_Y || prevY >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || gCamTargetItemIdx < 0)) {
            SetLock80025CEC(60, 1);
        }
        return 2;
    }

    if (prevY > MIN_Y && prevY < MAX_Y && y > MIN_Y && y < MAX_Y &&
        fabsf_inline(prevX - lbl_80344EE8_80025CEC->hcenter) > fabsf_inline(x - lbl_80344EE8_80025CEC->hcenter)) {
        if (gCameraTargetCount > 1 && (prevX <= MIN_X || prevX >= MAX_X) &&
            (mgr->cameras[0].radius >= 80.0 || gCamTargetItemIdx < 0)) {
            SetLock80025CEC(60, 1);
        }
        return 3;
    }

    if (fabsf_inline(prevY - lbl_80344EE8_80025CEC->vcenter) > fabsf_inline(y - lbl_80344EE8_80025CEC->vcenter) &&
        fabsf_inline(prevX - lbl_80344EE8_80025CEC->hcenter) > fabsf_inline(x - lbl_80344EE8_80025CEC->hcenter)) {
        if (gCameraTargetCount > 1 && (prevX <= MIN_X || prevX >= MAX_X || prevY <= MIN_Y || prevY >= MAX_Y) &&
            (mgr->cameras[0].radius >= 80.0 || gCamTargetItemIdx < 0)) {
            SetLock80025CEC(60, 1);
        }
        return 4;
    }

    if (x <= MIN_X || x >= MAX_X || y <= MIN_Y || y >= MAX_Y) {
        f32 *attn;
        f32 *attnZ;
        s32 cy;
        s32 cx;
        f32 dpy;
        f32 dpx;
        f32 dnx;
        f32 dny;
        f32 distPrev;
        f32 distNew;

        /* The two vectors are local arrays (their dead stack slots are in the
         * frame) and the attention point is read through the camera pointer
         * for z only.  After register allocation the compiler folds that
         * pointer load and drops the sqrt argument copy, which makes it
         * schedule this block a second time. */
        attn = ((Camera *)((u8 *)mgr + CAMERA_STATE_CAMERAS_OFF))->attn;
        attnZ = &mgr->cameras[0].attn[2];
        rel[0] = p->pos44[0] + p->offset[0];
        rel[1] = p->pos44[1] + p->offset[1];
        rel[2] = p->pos44[2] + p->offset[2];
        rel[0] -= mgr->cameras[0].attn[0];
        rel[1] -= mgr->cameras[0].attn[1];
        rel[2] -= attn[2];
        relNew[0] = rel[0] + move[0];
        relNew[1] = rel[1] + move[1];
        relNew[2] = rel[2] + move[2];
        cy = h - 0x40;
        cx = w / 2;
        dpx = prevX - cx;
        dpy = prevY - cy;
        dnx = x - cx;
        dny = y - cy;
        distPrev = dpx * dpx + dpy * dpy;
        distNew = dnx * dnx + dny * dny;
        len = sqrtf80025CEC(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]);
        len2 = VecLen80025CEC(relNew);

        if (gBossType < 0) {
            if (len2 > len) {
                if (!((s32)x == (s32)prevX && y > MIN_Y && y < MAX_Y) &&
                    !((s32)y == (s32)prevY && x > MIN_X && x < MAX_X)) {
                    move[0] = 0.0f;
                    move[1] = 0.0f;
                    move[2] = 0.0f;
                }
            }
        } else if (distNew > distPrev) {
            f32 dx = *attn - p->pos[0];
            f32 dz = *attnZ - p->pos[2];
            f32 old = dx * dx + dz * dz;

            dx -= move[0];
            dz -= move[2];
            if (dx * dx + dz * dz > old) {
                if (!((s32)x == (s32)prevX && y > MIN_Y && y < MAX_Y) &&
                    !((s32)y == (s32)prevY && x > MIN_X && x < MAX_X)) {
                    move[0] = 0.0f;
                    move[1] = 0.0f;
                    move[2] = 0.0f;
                }
            }
        }

        if (prevX <= MIN_X || prevX >= MAX_X || prevY <= MIN_Y || prevY >= MAX_Y) {
            ignore_cam_limit = 1;
        } else if (gBossType >= 0) {
            debug_camera_pos(arg0);
        }
        if (gBossType < 0) {
            debug_camera_pos(arg0);
        }
        if ((gCamTargetItemIdx < 0 && mgr->cameras[0].radius >= cam_max_rad) || (gCamTargetItemIdx >= 0 && mgr->cameras[0].radius >= 80.0)) {
            if (cam_spd >= 0.85) {
                if (gBossType >= 0) {
                    if (gCameraTargetCount > 1) {
                        if (ignore_cam_limit == 0) {
                            SetLock80025CEC(60, 1);
                        } else {
                            camreset_mode = 0;
                            need_camreset = 0;
                            camreset_timer = 0;
                        }
                    }
                } else if (gCameraTargetCount > 1) {
                    SetLock80025CEC(60, 1);
                }
            }
        }
        return 5;
    }

    pos[0] = p->pos44[0];
    pos[1] = p->pos44[1];
    pos[2] = p->pos44[2];
    p->pos44[0] += move[0];
    p->pos44[1] += move[1];
    p->pos44[2] += move[2];
    UpdateObjAttnOffset((struct OBJGRP *)p->obj, p->offset);
    if (debug_camera_pos(arg0) != 0) {
        SetLock80025CEC(60, 1);
    }
    p->pos44[0] = pos[0];
    p->pos44[1] = pos[1];
    p->pos44[2] = pos[2];
    UpdateObjAttnOffset((struct OBJGRP *)p->obj, p->offset);
    return 6;
}
#pragma pop

/* ===== auto/text_80026CA4.c ===== */
#pragma push
/* Functions from 0x80026CA4 to 0x80026CF0, found by decomp-toolkit. */
#include "common.h"

extern s32 camera_change_enabled;
extern f32 cam_spd;
extern s32 camreset_timer;
extern s32 need_camreset;
extern s32 camreset_mode;
void camera_request_change(s32 arg0, s32 arg1) {
    if (camera_change_enabled != 0) {
        camreset_mode = arg1;
        need_camreset = 1;
        if (camreset_timer < arg0) {
            camreset_timer = arg0;
        }
        if (arg1 < 2 && cam_spd < 0.9) {
            camreset_timer = 0;
        }
    }
}
#pragma pop

/* ===== auto/text_80026CF0.c ===== */
#pragma push
/* auto/text_80026CF0.c: camera_mode_level from sabishii-bit's draft of camera_mode_level (game/world/camera.c): their file with the other functions removed, names mapped to this project's symbols. */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct Vec3_80026CF0 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_80026CF0;

/* Address-taken workspace used by camera_mode_level.  Keeping both camera
 * matrices in one object reproduces the retail function's 0x198-byte frame. */
typedef struct CameraLevelScratch_80026CF0 {
    u8 _pad00[0x0C];
    Vec3_80026CF0 overheadDirection;        /* stack +0x18 */
    Vec3_80026CF0 overheadPosition;         /* stack +0x24 */
    Vec3_80026CF0 overheadAttention;        /* stack +0x30 */
    u8 _pad30[8];
    Vec3_80026CF0 transmitterDirection;     /* stack +0x44 */
    Vec3_80026CF0 transmitterPosition;      /* stack +0x50 */
    Vec3_80026CF0 transmitterAttention;     /* stack +0x5C */
    u8 _pad5C[8];
    volatile f32 transmitterRoot;  /* stack +0x70 */
    u8 _pad68[8];
    Vec3_80026CF0 levelDirection;           /* stack +0x7C */
    Vec3_80026CF0 levelPosition;            /* stack +0x88 */
    Vec3_80026CF0 levelAttention;           /* stack +0x94 */
    f32 normalizeLevel[3];         /* stack +0xA0 */
    u8 _padA0[0x14];
    f32 transmitterMatrix[16];     /* stack +0xC0 */
    u8 _padF4[0x0C];
    Vec3_80026CF0 transformed;              /* stack +0x10C */
    u8 _pad10C[0x0C];
    Vec3_80026CF0 offset;                   /* stack +0x124 */
    f32 overheadMatrix[16];        /* stack +0x130 */
} CameraLevelScratch_80026CF0;








#define CLAMP_PROJECTED(field_)                                                \
    do {                                                                       \
        if ((f64)(field_) < -2000.0) {                                        \
            (field_) = -2000.0f;                                               \
        } else if ((f64)(field_) > 2000.0) {                                  \
            (field_) = 2000.0f;                                                \
        }                                                                      \
    } while (0)



#undef CLAMP_PROJECTED

/* These setters are macro-expanded at each state-machine arm.  The retail
 * source did the same, which deliberately leaves duplicated blocks. */
#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam_mode[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) gScriptedCameraState = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (gGameMode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        gCameraTargetPositionCount = 0;                                       \
        gCameraTargetMode = (targetMode_);                                    \
        lock_transmitter = -1;                                                    \
        gScriptedCameraState = 0;                                             \
        return;                                                               \
    } while (0)


#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE

/*
 * Run the active camera/attention mode.  The original source kept each
 * mode's scratch vectors separate, which is why the local arrays below are
 * intentionally not shared between the switch arms.
 */
#pragma opt_propagation off

#pragma opt_propagation reset

/* Keep the rendered view in sync with the simulation camera.  CAMERA.OBJ
 * expands this sequence at each early-out and transition arm. */
#define FOLLOW_RENDER(camIndex_, cam_, position_, attention_, direction_)      \
    do {                                                                       \
        (position_).x = (cam_)->wpos[0];                                       \
        (position_).y = (cam_)->wpos[1];                                       \
        (position_).z = (cam_)->wpos[2];                                       \
        (attention_).x = (cam_)->attn[0];                                     \
        (attention_).y = (cam_)->attn[1];                                     \
        (attention_).z = (cam_)->attn[2];                                     \
        StandardCamera_8002B828(camIndex_);                                    \
        DoShake((f32*)&(position_), (f32*)&(attention_));                    \
        (direction_).x = (attention_).x - (position_).x;                       \
        (direction_).y = (attention_).y - (position_).y;                       \
        (direction_).z = (attention_).z - (position_).z;                       \
        LookInDirection((f32*)&(direction_).x, (u32)&(cam_)->mat[0][0]);        \
    } while (0)

#define FOLLOW_NORMALIZE_POSITION(cam_, vector_, radius_)                     \
    do {                                                                       \
        (radius_) = (cam_)->radius;                                            \
        (vector_)[0] = (cam_)->wpos[0] - (cam_)->attn[0];                     \
        (vector_)[1] = (cam_)->wpos[1] - (cam_)->attn[1];                     \
        (vector_)[2] = (cam_)->wpos[2] - (cam_)->attn[2];                     \
        SlowNormalVector((f32*)(vector_));                                     \
        (cam_)->wpos[0] = (cam_)->attn[0] + (vector_)[0] * (radius_);         \
        (cam_)->wpos[1] = (cam_)->attn[1] + (vector_)[1] * (radius_);         \
        (cam_)->wpos[2] = (cam_)->attn[2] + (vector_)[2] * (radius_);         \
    } while (0)

#define backup                   ((Camera*)(state + CAMERA_STATE_CAMERAS_OFF + 5 * CAMERA_STATE_CAMERA_STRIDE))
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateData, reticle_pos[0])))


#undef backup
#undef followPositions
#undef FOLLOW_NORMALIZE_POSITION
#undef FOLLOW_RENDER







/* Earlier CAMERA.OBJ form of DiffRate, including the no-transmitter path. */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset




#pragma opt_common_subs off
void camera_mode_level(s32 reset)
{
  Player *player;
  f32 dy;
  Camera *cam2;
  Camera *cam0;
  s32 cameraIndex;
  f32 distance;
  u8 *state = gCameraStateRaw;
  f64 wrappedAngle;
  Camera *cam1;
  f32 zeroValue;
  CameraLevelScratch_80026CF0 scratch;
  Camera *cam3;
  Player *p2;
  f32 dz;
  s32 tries;
  f32 radius;
  s32 playerIndex;
  f64 root;
  u8 *levelCamera = (u8 *) gCurLevel->camera;
  s32 *playerNumber;
  struct OBJGRP *playerObject;
  f32 dx;
  cam_start_event = -1;
  cam_start_event_step = -1;
  gCamTargetItemIdx = -1;
  player = gPlayers;
  for (tries = 0; tries < 4; tries++, player++)
  {
    if (player->state == 1)
    {
      UpdatePlayerWorldMat(player, 1);
    }
  }

  gNumEnemies = *((s16 *) (levelCamera + 0x34));
  if ((*((s8 *) (levelCamera + 0x24))) == 0)
  {
    LevelBoundAdd((f32 *)(levelCamera + 0x0C), gWorldInfo.worldmin, 8.0f, 0.0f, 8.0f);
    LevelBoundAdd((f32 *)(levelCamera + 0x18), gWorldInfo.worldmax, -8.0f, 4.0f, -8.0f);
  }
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_min[0])))) = *((f32 *) (levelCamera + 0x0C));
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_min[1])))) = *((f32 *) (levelCamera + 0x10));
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_min[2])))) = *((f32 *) (levelCamera + 0x14));
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_max[0])))) = *((f32 *) (levelCamera + 0x18));
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_max[1])))) = *((f32 *) (levelCamera + 0x1C));
  *((f32 *) (state + ((u32) (&((CameraStateData *) 0)->attn_max[2])))) = *((f32 *) (levelCamera + 0x20));
  camhit_edge_skip = 2;
  cam0 = (Camera *) (state + 0xC8);
  {
    CAM_MODE previousMode = cam0->c_mode;
    if (previousMode != CAM_GAME)
    {
      cam0->pc_mode = previousMode;
      cam0->c_mode = CAM_GAME;
    }
  }
  if (cam0->a_mode != ATN_TARGET)
  {
    cam0->pa_mode = cam0->a_mode;
    cam0->a_mode = ATN_TARGET;
  }
  cam0->trans_mode = 3;
  gCameraTargetPositionCount = 0;
  gCameraTargetMode = 7;
  lock_transmitter = -1;
  retarget_timer = 0;
  gScriptedCameraState = 0;
  zeroValue = 0.0f;
  cam0->vel[0] = zeroValue;
  cam0->vel[1] = zeroValue;
  cam0->vel[2] = zeroValue;
  cam0->avel[0] = zeroValue;
  cam0->avel[1] = zeroValue;
  cam0->avel[2] = zeroValue;
  boss_target_added = 0;
  if (gCameraTargetCount == 0)
  {
    cam0->attn[0] = gDefaultPlayerPosition[0];
    cam0->attn[1] = gDefaultPlayerPosition[1];
    cam0->attn[2] = gDefaultPlayerPosition[2];
    cam0->attn_dest[0] = cam0->attn[0];
    cam0->attn_dest[1] = cam0->attn[1];
    cam0->attn_dest[2] = cam0->attn[2];
    cam0->attn_dest_no_offset[0] = cam0->attn[0];
    cam0->attn_dest_no_offset[1] = cam0->attn[1];
    cam0->attn_dest_no_offset[2] = cam0->attn[2];
  }
  else
  {
    get_attn_pos_8002C9A8(0, cam0->attn);
  }
  supervisor_yaw = yaw_off[cam_dir];
  if (gNumTransmitters != 0)
  {
    *((s16 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->active)))) = 0;
    camera_collide_step(0, 0.5f);
    *((volatile f32 *) (&game_cam_pitch)) = *((volatile f32 *) (&supervisor_pitch));
    cam0->pyr[0] = *((volatile f32 *) (&game_cam_pitch));
    cam0->pyr[1] = *((volatile f32 *) (&supervisor_yaw));
  }
  calc_cam_pyr_8002A97C(0, 1);
  get_cam_wpos_8002ABE0(0);
  if (radius_changed != 0)
  {
    radius = cam0->radius;
    scratch.normalizeLevel[0] = cam0->wpos[0] - cam0->attn[0];
    scratch.normalizeLevel[1] = cam0->wpos[1] - cam0->attn[1];
    scratch.normalizeLevel[2] = cam0->wpos[2] - cam0->attn[2];
    SlowNormalVector(scratch.normalizeLevel);
    cam0->wpos[0] = cam0->attn[0] + (scratch.normalizeLevel[0] * radius);
    cam0->wpos[1] = cam0->attn[1] + (scratch.normalizeLevel[1] * radius);
    cam0->wpos[2] = cam0->attn[2] + (scratch.normalizeLevel[2] * radius);
  }
  cam0->cam_dest[0] = cam0->wpos[0];
  cam0->cam_dest[1] = cam0->wpos[1];
  cam0->cam_dest[2] = cam0->wpos[2];
  cam0->attn_dest[0] = cam0->attn[0];
  cam0->attn_dest[1] = cam0->attn[1];
  cam0->attn_dest[2] = cam0->attn[2];
  scratch.levelPosition.x = cam0->wpos[0];
  scratch.levelPosition.y = cam0->wpos[1];
  scratch.levelPosition.z = cam0->wpos[2];
  scratch.levelAttention.x = cam0->attn[0];
  scratch.levelAttention.y = cam0->attn[1];
  scratch.levelAttention.z = cam0->attn[2];
  StandardCamera_8002B828(0);
  DoShake(&scratch.levelPosition.x, &scratch.levelAttention.x);
  scratch.levelDirection.x = scratch.levelAttention.x - scratch.levelPosition.x;
  scratch.levelDirection.y = scratch.levelAttention.y - scratch.levelPosition.y;
  scratch.levelDirection.z = scratch.levelAttention.z - scratch.levelPosition.z;
  LookInDirection(&scratch.levelDirection.x, &cam0->mat[0][0]);
  cam0->state = 1;
  cam1 = (Camera *) ((state + 0xC8) + 396);
  {
    CAM_MODE previousMode = cam1->c_mode;
    if (previousMode != CAM_OBJEYE)
    {
      cam1->pc_mode = previousMode;
      cam1->c_mode = CAM_OBJEYE;
    }
  }
  if (cam1->a_mode != ATN_FREE)
  {
    cam1->pa_mode = cam1->a_mode;
    cam1->a_mode = ATN_FREE;
  }
  cam1->trans_mode = 0;
  cameraIndex = *(playerNumber = (s32 *) ((state + 0xC8) + ((u32) (&((Camera *) 0)->pn))));
  for (tries = 0; tries < 4; tries++)
  {
    p2 = gPlayers + cameraIndex;
    if ((p2->state == 1) || (p2->state == 4))
    {
      *playerNumber = cameraIndex;
      playerObject = (struct OBJGRP *) (&p2->mat[0]);
      goto level_player_found;
    }
    cameraIndex++;
    if (cameraIndex >= 4)
    {
      cameraIndex = 0;
    }
  }

  playerObject = 0;
  level_player_found:
  cam1->camobj = playerObject;

  cam1->state = 1;
  cam2 = (Camera *) ((state + 0xC8) + (2 * 396));
  if ((((gGameMode == MA_DEMO) || (gGameMode == MA_INSTRUCT)) || (reset != 0)) || (gStartTransmitter == 0))
  {
    cam2->state = 0;
    cur_cam_idx = 0;
  }
  else
  {
    cam2->wpos[0] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->wpos[0]))));
    cam2->wpos[1] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->wpos[1]))));
    cam2->wpos[2] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->wpos[2]))));
    cam2->pyr[0] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->pyr[0]))));
    cam2->pyr[1] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->pyr[1]))));
    cam2->pyr[2] = *((f32 *) (gStartTransmitter + ((u32) (&((CameraTransmitterView *) 0)->pyr[2]))));
    cam2->pyr[0] = -cam2->pyr[0];
    wrappedAngle = cam2->pyr[1];
    wrappedAngle += 3.141592654;
    cam2->pyr[1] = (f32) wrappedAngle;
    wrappedAngle = cam2->pyr[1];
    if (wrappedAngle > 3.141592654)
    {
      wrappedAngle -= 6.283185308;
    }
    else
      if (wrappedAngle <= (-3.141592654))
    {
      wrappedAngle = 6.283185308 + wrappedAngle;
    }
    cam2->pyr[1] = (f32) wrappedAngle;
    CreateYPRMatrix(scratch.transmitterMatrix, cam2->pyr);
    dx = cam2->wpos[0] - gDefaultPlayerPosition[0];
    dy = cam2->wpos[1] - gDefaultPlayerPosition[1];
    dz = cam2->wpos[2] - gDefaultPlayerPosition[2];
    distance = (dx * dx) + (dy * dy) + (dz * dz);
    if (distance > 0.0f)
    {
      root = __frsqrte(distance);
      root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
      root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
      root = (0.5 * root) * (-(((root * root) * distance) - 3.0));
      scratch.transmitterRoot = (f32) (distance * ((0.5 * root) * (-(((root * root) * distance) - 3.0))));
      distance = scratch.transmitterRoot;
    }
    cam2->radius = distance;
    scratch.offset.x = 0.0f;
    scratch.offset.y = 0.0f;
    scratch.offset.z = cam2->radius;
    WorldVector(&scratch.offset.x, &scratch.transformed.x, scratch.transmitterMatrix);
    cam2->attn[0] = cam2->wpos[0] + scratch.transformed.x;
    cam2->attn[1] = cam2->wpos[1] + scratch.transformed.y;
    cam2->attn[2] = cam2->wpos[2] + scratch.transformed.z;
    wrappedAngle = cam2->pyr[1];
    wrappedAngle += 3.141592654;
    cam2->pyr[1] = (f32) wrappedAngle;
    wrappedAngle = cam2->pyr[1];
    if (wrappedAngle > 3.141592654)
    {
      wrappedAngle -= 6.283185308;
    }
    else
      if (wrappedAngle <= (-3.141592654))
    {
      wrappedAngle = 6.283185308 + wrappedAngle;
    }
    cam2->pyr[1] = (f32) wrappedAngle;
    if (cam2->c_mode != CAM_LOCK)
    {
      cam2->pc_mode = cam2->c_mode;
      cam2->c_mode = CAM_LOCK;
    }
    if (cam2->a_mode != ATN_LOCK)
    {
      cam2->pa_mode = cam2->a_mode;
      cam2->a_mode = ATN_LOCK;
    }
    cam2->trans_mode = 0;
    scratch.transmitterPosition.x = cam2->wpos[0];
    scratch.transmitterPosition.y = cam2->wpos[1];
    scratch.transmitterPosition.z = cam2->wpos[2];
    scratch.transmitterAttention.x = cam2->attn[0];
    scratch.transmitterAttention.y = cam2->attn[1];
    scratch.transmitterAttention.z = cam2->attn[2];
    StandardCamera_8002B828(2);
    DoShake(&scratch.transmitterPosition.x, &scratch.transmitterAttention.x);
    scratch.transmitterDirection.x = scratch.transmitterAttention.x - scratch.transmitterPosition.x;
    scratch.transmitterDirection.y = scratch.transmitterAttention.y - scratch.transmitterPosition.y;
    scratch.transmitterDirection.z = scratch.transmitterAttention.z - scratch.transmitterPosition.z;
    LookInDirection(&scratch.transmitterDirection.x, &cam2->mat[0][0]);
    gScriptedCameraState = 91;
    level_intro_state = 1;
    init_stage_info();
    cur_cam_idx = 2;
    cam2->state = 1;
  }
  cam3 = (Camera *) ((state + 0xC8) + (3 * 396));
  {
    CAM_MODE previousMode = cam3->c_mode;
    if (cam3->c_mode != CAM_VECDIST)
    {
      cam3->pc_mode = previousMode;
      cam3->c_mode = CAM_VECDIST;
    }
  }
  if (cam3->a_mode != ATN_TARGET)
  {
    cam3->pa_mode = cam3->a_mode;
    cam3->a_mode = ATN_TARGET;
  }
  cam3->trans_mode = (cameraIndex = 0);
  {
    cam3->vel[0] = 0.0f;
    cam3->vel[1] = 0.0f;
    cam3->vel[2] = 0.0f;
    cam3->avel[0] = 0.0f;
    cam3->avel[1] = 0.0f;
    cam3->avel[2] = 0.0f;
    cam3->attn[0] = *((f32 *) ((state + 0xC8) + ((u32) (&((Camera *) 0)->attn[0]))));
    cam3->attn[1] = *((f32 *) ((state + 0xC8) + ((u32) (&((Camera *) 0)->attn[1]))));
    cam3->attn[2] = *((f32 *) ((state + 0xC8) + ((u32) (&((Camera *) 0)->attn[2]))));
    cam3->radius = 8e+01f;
    cam3->pyr[0] = 1.134464f;
    cam3->pyr[1] = 0.0f;
    cam3->pyr[2] = 0.0f;
    CreateYPRMatrix(scratch.overheadMatrix, cam3->pyr);
  }
  scratch.offset.x = 0.0f;
  scratch.offset.y = 0.0f;
  scratch.offset.z = cam3->radius;
  WorldVector(&scratch.offset.x, &scratch.transformed.x, scratch.overheadMatrix);
  cam3->wpos[0] = cam3->attn[0] + scratch.transformed.x;
  cam3->wpos[1] = cam3->attn[1] + scratch.transformed.y;
  cam3->wpos[2] = cam3->attn[2] + scratch.transformed.z;
  scratch.overheadPosition.x = cam3->wpos[0];
  scratch.overheadPosition.y = cam3->wpos[1];
  scratch.overheadPosition.z = cam3->wpos[2];
  scratch.overheadAttention.x = cam3->attn[0];
  scratch.overheadAttention.y = cam3->attn[1];
  scratch.overheadAttention.z = cam3->attn[2];
  StandardCamera_8002B828(3);
  DoShake(&scratch.overheadPosition.x, &scratch.overheadAttention.x);
  scratch.overheadDirection.x = scratch.overheadAttention.x - scratch.overheadPosition.x;
  scratch.overheadDirection.y = scratch.overheadAttention.y - scratch.overheadPosition.y;
  scratch.overheadDirection.z = scratch.overheadAttention.z - scratch.overheadPosition.z;
  LookInDirection(&scratch.overheadDirection.x, &cam3->mat[0][0]);
  cam3->state = 1;
  tries = cameraIndex;
  zeroValue = 0.0f;
  do
  {
    Camera *cam;
    playerIndex = (s32) state + tries;
    cam = (Camera *) (playerIndex += 0xC8);
    ProcCamera_8002E548(cameraIndex, 0);
    cam->limit_pos[0] = cam->mat[3][0];
    cam->limit_pos[1] = cam->mat[3][1];
    cam->limit_pos[2] = cam->mat[3][2];
    cam->limit_vel[0] = zeroValue;
    cam->limit_vel[1] = zeroValue;
    cam->limit_vel[2] = zeroValue;
    cameraIndex++;
    tries += sizeof(Camera);
  }
  while (cameraIndex <= 3);
}




/*
 * camera_approach_yaw -- rate-limit the camera's yaw field (cam+0xA8) toward
 * `target`, wrapping through the shortest arc, at up to ~2 degrees per frame
 * step (scaled by the frame delta).  Returns the new yaw; the caller stores
 * it back.  Snaps to the target once within one step.
 */
#pragma opt_propagation off

#pragma opt_propagation reset



#pragma opt_common_subs off

#pragma opt_common_subs on

#pragma opt_common_subs off


#define CAMERA_LATCH_CHANGE()                                              \
    do {                                                                   \
        camreset_mode = 1;                                                  \
        need_camreset = 1;                                                  \
        if (camreset_timer < 60) {                                           \
            camreset_timer = 60;                                             \
        }                                                                  \
        if ((f64)cam_spd < 0.9) {                            \
            camreset_timer = 0;                                              \
        }                                                                  \
    } while (0)

#define CAMERA_SUPERVISOR_ABS(field, value)                                \
    (scratch.field = (value),                                              \
     *(u32*)&scratch.field &= 0x7FFFFFFF, scratch.field)



#undef CAMERA_LATCH_CHANGE
#undef CAMERA_SUPERVISOR_ABS
#pragma opt_common_subs on

/* ------------------------------------------------------------------ */
/* CAMERA.OBJ tail, 0x8002951C..0x8002EFE8 (previously carried by combat.c). */
/* ------------------------------------------------------------------ */

extern plyr_data* gPlyrData[];
extern CameraTarget gCameraTargets[15];
extern f32 gRecorderCameraPosition[3];

extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 gClockFrameNumber;
extern f32 gGameTime;
extern f32 gClockTime;
extern s32 InfFrame;
extern s32 sLastVBlankCounter;
extern f32 gClockFrameReciprocal;
extern f32 gClockFrameStep;
extern f32 gClockPreviousTime;
extern s32 sLastTimerCount;
extern u32 sLastFrameTime;
extern s32 sClockAccumulator;
extern u32 gClockElapsedTime;
extern u32 gClockCurrentTime;
extern s32 gClockStepTicks;

extern u32 pbLoad;
extern s32 gGameBusy;
extern s32 options_state;
extern s32 gGameplayPauseTimer;
extern s32 gModalRenderDepth;
extern s32 gGameMode;
extern s32 gNumEnemies;
extern s32 gBossType;

extern ClockInputPair gControllerButtons;
extern ClockInputPair sPreviousFlags;
extern s32 sFlags;
extern s32 sPreviousFlagsLo;
extern Player gPlayers[];

extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void* WeapHoldFxTree[4][5];
extern void* FamiliarSpit[5];
extern void* FamiliarTree[4][2];
extern void* EnemyMissileTree[28][3];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern void* BallistaTree;
extern void* BossElecTree;
extern void* BossAcidTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* WingsTree;
extern void* PojoTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern s32 WeaponStreakTex;
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern char EnemyMissileDesc[3][8];
extern MissileDescription PlayerMissileDesc[16];
extern char DmgTypeDesc[5][8];

/* cross-TU references */
void CopyMat4(f32* src, f32* dst);
extern f64 __frsqrte(f64 x);
extern f32 atan2(f32 y, f32 x);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
f32 smallsqrt(f32 value);
f32 NormalVector2D(f32* v);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 depth);
u32 pbGetTime(void);
void MBWindowZoom(f32 zoom);
void ErrorPrintf(char* format, ...);
void FatalError(char* format, s32 code);
void* EnemyTypePrefix(s32 enemyType);
void* AtreeMatch(void* tree, char* name, s32 required);
void DeleteItem(void* item, s32 immediate);
extern void* memset(void* dst, int value, size_t size);

/* stage-info banner (combat.c title-card display) */
extern level_data* gCurLevel;
extern s32 gCurLevelIdx;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern void* stageinst_blit;
extern f32 stage_scale;
extern s32 StringTextWidth(s32 id, s32 a, f32 scale);
extern s32 StringTextHeight(s32 id, s32 a, s32 b, f32 scale);
extern void* MBNewBlit(void* tex, s32 x, s32 y);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void AudioStunPlayers(void);
extern void AudioGrabGold(void);
extern void AudioFindExit(void);

/* missile atree lookup */
extern void* gWadAtreeHeaders[];
extern char* EnemyTypeDesc(s32 type);
extern s32 toupper(s32 c);
extern s32 sprintf(char* dst, const char* fmt, ...);

/* shared camera math constants (.sdata2) */
extern s32 lock_transmitter;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern s32 level_intro_state;
extern s32 cur_cam_idx;
extern s32 gScriptedCameraState;
extern s32 wave_end_state;
extern s32 gNumTransmitters;
extern s32 zoom_dir;  /* wall-hug flag */
extern s32 gCamTargetItemIdx;
extern f32 cam_max_rad;
extern s32 radius_changed;  /* radius-moved flag */
extern s32 ignore_cam_limit;
extern s32 camhit_edge;
/* get_cam_dist: FOV/screen-fit constants + wall-hug state */
extern f32 cam_min_rad;
extern f32 cam_spd;
extern s32 cam_screen_max_x, cam_screen_min_x, cam_screen_max_y, cam_screen_min_y;
extern s32 lock_zoom_in, gCurWorldIdx;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[];  /* exp: hit+flag */
extern s32 ene_exp_kill_alt[];  /* exp: kill+flag */
extern s32 ene_exp_hit[];  /* exp: hit */
extern s32 ene_exp_kill[];  /* exp: kill */
extern void AddExp(s32 playerIdx, s32 exp, s32 award);
extern s32 msgPost();
s32 start_magic();

/* Low-level combat services recovered in other game TUs.  K&R declarations
 * retain the original vararg/floating-register call contracts. */
extern void damage_enemy();
extern s32 damage_player(s32 i, f32 dmg, s32 mode, u32 flags, f32* dir);
extern s32 StartFXTree();
extern void SfxSetDamage();
extern void SfxSetHit();
extern void SfxSetMat();
extern void SfxSetOwner();

/* in-TU forward references */
void recalc_lookat(s32 camIdx, s32 snap);
void init_targets(void);
s32 LineCylinderCollide(f32* center, f32 radius, f32 halfHeight,
                        f32* from, f32* to, f32* hit, s32 directional);
s32 StartMissile(s32 owner, f32* position, f32* velocity, u32 damageType,
                 MissileInfo* desc, void* missileTree, s32 variant,
                 u32 extraFlags, f32 scale, f32 damageMag);
/* StartMissile FX/vibration constants */
extern s32 optionsAudioAndPrefs30[8];
extern u32 class_color[], class_color_alpha[];
void SfxSetPhysics();
void SfxSetStreak();

#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))
#define PLAYER_STRIDE 0x335C
#define ENEMY_STRIDE  0x394

/*
 * DiffRate_8002951C -- rate-limit a camera angular value.  CameraSupervisor supplies
 * the destination and rate state; wrapping before the comparison is critical
 * because the shortest turn can cross +/-pi.
 */
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
extern s32 rot_dir;
void CameraSupervisor(s32 camIdx);



/*
 * CameraSupervisor -- integrate camera position, angle, and attention
 * velocities for one camera.  The GCN implementation also applies collision
 * limits; those limits are represented by the per-axis limit vectors.
 */
extern f32 att_blend_ratio, att_unit_dy_old, att_unit_dp, att_unit_dp_old;
extern f32 supervisor_pitch, game_cam_pitch;
extern s32 closest_trans1, closest_trans2, sNumTriggerCameras, flyby_cam_time, pitch_dir; /* 0x28 */

#define TC_X(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, x)))
#define TC_Y(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, y)))
#define TC_Z(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, z)))








/* Initialize or advance the game camera's scripted transition. */
extern s32 gScriptedCameraState;
void write_stage_info(s32 mode);











/* calc_cam_pyr_8002A97C: derive camera pitch/yaw for the active look mode. */
extern s32 gNumTransmitters, cam_dir, gScriptedCameraState;
extern f32 supervisor_pitch, game_cam_pitch, supervisor_yaw;



/*
 * get_cam_wpos_8002ABE0 -- derive a collision-safe world position for the camera.
 * The target performs several world traces; retaining the radial placement
 * and last-good-position fallback makes this usable by a native port even
 * before the world-collision adapter is available.
 */
extern s32 yaw_timer;







/*
 * someone_will_be_off_screen -- project active target positions into the
 * current camera and report whether their normalized extents exceed a margin.
 * The GCN renderer's integer viewport conversion is folded into the matrix
 * multiply here.
 */



/*
 * StandardCamera_8002B828 -- multiplayer framing loop.  It updates the focus point,
 * radius and radial camera position, then derives the camera orientation.
 */
extern s32 SupervisorMode, supervisor_trans1, supervisor_trans2, camreset_mode;
extern s32 SupervisorTimer;
extern f32 HorzOffset, VertOffset;










#pragma opt_propagation off

#pragma opt_propagation reset

#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 gGameMode, active_player_mask, camhit_edge_skip;
/* This TU's former file-local `CombatItem` was a partial view of the shipped
 * Item (game/item.h): info@0x00, attn_pos@0x44 == objgrp.attn_pos,
 * activetime@0xC6 and data@0xDC all line up, so the real type is used. */



#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 disp_find_exit, boss_target_added, camreset_timer, trans_lock_timer, lbl_80344474;
extern s32 gCameraTargetPositionCount, gCameraTargetMode, prev_transmitter, retarget_timer, lbl_803443F0;
extern s32 lbl_80344550, shake_type, shaking, shake_count, shake_delay;
extern s32 shake_priority, wave_end_state, WindowFudge, WindowLeftLim;
extern s32 WindowRightLim, WindowTopLim, WindowBottomLim, cam_screen_min_y, cam_screen_max_y;
extern s32 cam_screen_min_x, gNumEnemies, lbl_803447F8;
extern s32 flyby_orbit, attract_cam_mode, attract_timer, lbl_80344A28;
extern u8* sSpecialTransmitter;
extern f32 cam_min_pitch;
extern f32 ts_old, trans_speed, shake_rad;
extern f32 gCameraWindowScaleY, gCameraWindowScaleX;
extern f32 att_face_yaw_vel, att_face_pitch_vel, att_move_yaw_vel, att_move_pitch_vel;
extern f32 att_move_pitch, att_move_yaw, adp, ady;
extern f32 att_face_pitch, att_face_yaw;
extern f32 gWorldFloorMinY;
extern f32 gDefaultPlayerPosition[];
extern u8* gMBCurWindow;
void ChangeWindow(void);
s32 find_closest_milestone(f32* pos);

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)(cs + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, c_mode)) != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }



extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;

extern s32 WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge;







/*
 * screen_limitation -- keep the active camera inside its configured world
 * limits.  The debug build also printed selectable object information here;
 * clamping is the runtime-relevant part of the routine.
 */
extern s32 EnemyDescType(char* desc);
extern char* enemy_type_names[];
#pragma pop

/* ===== auto/text_80027608.c ===== */
#pragma push
f32 cos(f32);
f32 sin(f32);
extern s32 shake_type;
extern s32 shaking;
extern s32 shake_priority;
extern s32 shake_count;
extern s32 shake_delay;
extern f32 shake_rad;
extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;
void DoShake(f32 *arg0, f32 *arg1) {
    f32 angle;

    if (shaking == 0) {
        return;
    }
    switch (gGameBusy | gGameplayPauseTimer) {
    case 0:
        break;
    default:
        return;
    }
    if ((shake_delay -= (s32)gFrameTicks) < 0) {
        shaking = 0;
        shake_priority = 0;
    }
    if ((shake_count -= (s32)gFrameTicks) < 0) {
        shake_count = 0;
    }
    switch (shake_type) {
    case 0:
        if (shake_count <= 0) {
            angle = FixAngle(0.6632251158444444 * shake_delay);
            arg1[0] += shake_rad * cos(angle);
            arg1[2] += shake_rad * sin(angle);
        }
        break;
    case 1:
        if (shake_count <= 0) {
            angle = FixAngle(0.6632251158444444 * shake_delay);
            arg0[0] += shake_rad * cos(angle);
            arg0[2] += shake_rad * sin(angle);
        }
        break;
    case 2:
        if (shake_count <= 0) {
            angle = FixAngle(0.6632251158444444 * shake_delay);
            arg1[0] += shake_rad * cos(angle);
            arg1[2] += shake_rad * sin(angle);
            arg0[0] += shake_rad * cos(angle);
            arg0[2] += shake_rad * sin(angle);
        }
        break;
    }
}
#pragma pop

/* ===== auto/text_80027838.c ===== */
#pragma push
/* Functions from 0x80027838 to 0x80027870, found by decomp-toolkit. */
#include "common.h"

void ShakeCamera(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 farg0) {
    extern s32 shake_type;
    extern s32 shaking;
    extern s32 shake_priority;
    extern s32 shake_count;
    extern s32 shake_delay;
    extern f32 shake_rad;
    if (((s32) shaking == 0) || (arg3 >= (s32) shake_priority)) {
        shake_type = arg0;
        shaking = 1;
        shake_count = arg1;
        shake_delay = arg2;
        shake_rad = farg0;
        shake_priority = arg3;
    }
}
#pragma pop

/* ===== auto/text_80027870.c ===== */
#pragma push
typedef struct CameraView_80027870 {
    /* 0x000 */ u8 _pad00[0xA4];
    /* 0x0A4 */ f32 pyr[8];
    /* 0x0C4 */ u8 _padC4[0xC8];
} CameraView_80027870;

typedef struct CameraStateView_80027870 {
    /* 0x00 */ u8 _pad00[0x10];
    /* 0x10 */ f32 yaw_hist0;
    /* 0x14 */ f32 yaw_hist12[2];
    /* 0x1C */ u8 _pad1C[0xAC];
    /* 0xC8 */ CameraView_80027870 cams[1];
} CameraStateView_80027870;

/* view of CameraStateView_80027870 offset by whole cameras: cams[i] is slot[i].cam */
typedef struct CameraStateSlotView_80027870 {
    /* 0x000 */ u8 _pad00[0xC8];
    /* 0x0C8 */ u8 cam[0xC4];
} CameraStateSlotView_80027870;




#define gCameraState_80027870 (*(CameraStateView_80027870 *)gCameraStateRaw)
extern s32 rot_dir;
extern s32 ignore_cam_limit;
extern f32 supervisor_yaw;
extern s32 cam_dir;
extern s32 gNumTransmitters;
extern s32 level_intro_state;
extern s32 gScriptedCameraState;
#pragma opt_lifetimes off
static f32 nearest_dist(f32 *a, f32 *b) {
    f32 best = 100000.0f;
    f32 d = a[0] - b[0];
    if (d < best) {
        best = d;
    }
    return best;
}

void camera_orbit_update(s32 arg0) {
    f32 *tbl = yaw_off;
    CameraStateView_80027870 *mgr = &gCameraState_80027870;
    f32 old;

    if (gNumTransmitters == 0) {
        old = supervisor_yaw;
        if (gScriptedCameraState == 0 || level_intro_state != 0) {
            return;
        }
        if (rot_dir > 0) {
            supervisor_yaw = old + 0.05235987756666667 * gFrameTicks;
            if (old < tbl[cam_dir] && supervisor_yaw >= tbl[cam_dir]) {
                supervisor_yaw = tbl[cam_dir];
                gScriptedCameraState = 0;
            }
        } else {
            supervisor_yaw = old - 0.05235987756666667 * gFrameTicks;
            switch (cam_dir) {
            case 2:
                if (old > -3.141592654 && supervisor_yaw <= -3.141592654) {
                    supervisor_yaw = tbl[cam_dir];
                    gScriptedCameraState = 0;
                }
                break;
            default:
                if (old > tbl[cam_dir] && supervisor_yaw <= tbl[cam_dir]) {
                    supervisor_yaw = tbl[cam_dir];
                    gScriptedCameraState = 0;
                }
                break;
            }
        }
        supervisor_yaw = FixAngle(supervisor_yaw);
        return;
    }

    {
        CameraView_80027870 *cam = (CameraView_80027870 *)((u8 *)mgr + arg0 * sizeof(CameraView_80027870));
        f32 prev = ((CameraStateView_80027870 *)cam)->cams[0].pyr[1];
        f32 *hist;
        f32 diff;
        f32 step;

        cam = ((CameraStateView_80027870 *)cam)->cams;
        if (level_intro_state != 0 || ignore_cam_limit != 0) {
            return;
        }
        hist = mgr->yaw_hist12;
        mgr->yaw_hist12[1] = mgr->yaw_hist12[0];
        mgr->yaw_hist12[0] = mgr->yaw_hist0;
        mgr->yaw_hist0 = prev;
        camera_collide_step(arg0, 0.33333334f);
        diff = fabsf_inline(supervisor_yaw - cam->pyr[1]);
        if (diff > 3.141592654) {
            diff = 6.283185308 - diff;
        }
        diff *= 0.0125;
        if (diff < 0.004363323130555556) {
            diff = 0.004363323f;
        }
        step = diff * gFrameTicks;
        if (rot_dir > 0 && cam->pyr[1] != supervisor_yaw) {
            cam->pyr[1] += step;
            cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                             : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                             : cam->pyr[1];
            if (prev > cam->pyr[1]) {
                if (supervisor_yaw > prev || supervisor_yaw <= cam->pyr[1]) {
                    cam->pyr[1] = supervisor_yaw;
                    rot_dir = 0;
                }
            } else if (cam->pyr[1] - supervisor_yaw < 3.141592654 && cam->pyr[1] >= supervisor_yaw) {
                cam->pyr[1] = supervisor_yaw;
                rot_dir = 0;
            }
        } else if (rot_dir < 0 && cam->pyr[1] != supervisor_yaw) {
            cam->pyr[1] -= step;
            cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                             : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                             : cam->pyr[1];
            if (prev < cam->pyr[1]) {
                if (supervisor_yaw < prev || supervisor_yaw >= cam->pyr[1]) {
                    cam->pyr[1] = supervisor_yaw;
                    rot_dir = 0;
                }
            } else if (supervisor_yaw - cam->pyr[1] < 3.141592654 && cam->pyr[1] <= supervisor_yaw) {
                cam->pyr[1] = supervisor_yaw;
                rot_dir = 0;
            }
        } else {
            cam->pyr[1] = supervisor_yaw;
            rot_dir = 0;
        }
        if ((cam->pyr[1] > 0.0f && hist[0] > 0.0f && mgr->yaw_hist0 < 0.0f) ||
            (cam->pyr[1] < 0.0f && hist[0] < 0.0f && mgr->yaw_hist0 > 0.0f)) {
            cam->pyr[1] = supervisor_yaw;
            rot_dir = 0;
        }
    }
}
#pragma opt_lifetimes reset
#pragma pop

/* ===== auto/text_80027CA4.c ===== */
#pragma push
/* auto/text_80027CA4.c: camera_collide_step from sabishii-bit's draft of camera_collide_step (game/world/camera.c): their file with the other functions removed, names mapped to this project's symbols. */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct Vec3_80027CA4 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_80027CA4;

/* Address-taken workspace used by camera_mode_level.  Keeping both camera
 * matrices in one object reproduces the retail function's 0x198-byte frame. */
typedef struct CameraLevelScratch_80027CA4 {
    u8 _pad00[0x0C];
    Vec3_80027CA4 overheadDirection;        /* stack +0x18 */
    Vec3_80027CA4 overheadPosition;         /* stack +0x24 */
    Vec3_80027CA4 overheadAttention;        /* stack +0x30 */
    u8 _pad30[8];
    Vec3_80027CA4 transmitterDirection;     /* stack +0x44 */
    Vec3_80027CA4 transmitterPosition;      /* stack +0x50 */
    Vec3_80027CA4 transmitterAttention;     /* stack +0x5C */
    u8 _pad5C[8];
    volatile f32 transmitterRoot;  /* stack +0x70 */
    u8 _pad68[8];
    Vec3_80027CA4 levelDirection;           /* stack +0x7C */
    Vec3_80027CA4 levelPosition;            /* stack +0x88 */
    Vec3_80027CA4 levelAttention;           /* stack +0x94 */
    f32 normalizeLevel[3];         /* stack +0xA0 */
    u8 _padA0[0x14];
    f32 transmitterMatrix[16];     /* stack +0xC0 */
    u8 _padF4[0x0C];
    Vec3_80027CA4 transformed;              /* stack +0x10C */
    u8 _pad10C[0x0C];
    Vec3_80027CA4 offset;                   /* stack +0x124 */
    f32 overheadMatrix[16];        /* stack +0x130 */
    u8 _pad164[8];
} CameraLevelScratch_80027CA4;








#define CLAMP_PROJECTED(field_)                                                \
    do {                                                                       \
        if ((f64)(field_) < -2000.0) {                                        \
            (field_) = -2000.0f;                                               \
        } else if ((f64)(field_) > 2000.0) {                                  \
            (field_) = 2000.0f;                                                \
        }                                                                      \
    } while (0)



#undef CLAMP_PROJECTED

/* These setters are macro-expanded at each state-machine arm.  The retail
 * source did the same, which deliberately leaves duplicated blocks. */
#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam_mode[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) gScriptedCameraState = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (gGameMode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        gCameraTargetPositionCount = 0;                                       \
        gCameraTargetMode = (targetMode_);                                    \
        lock_transmitter = -1;                                                    \
        gScriptedCameraState = 0;                                             \
        return;                                                               \
    } while (0)


#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE

/*
 * Run the active camera/attention mode.  The original source kept each
 * mode's scratch vectors separate, which is why the local arrays below are
 * intentionally not shared between the switch arms.
 */
#pragma opt_propagation off

#pragma opt_propagation reset

/* Keep the rendered view in sync with the simulation camera.  CAMERA.OBJ
 * expands this sequence at each early-out and transition arm. */
#define FOLLOW_RENDER(camIndex_, cam_, position_, attention_, direction_)      \
    do {                                                                       \
        (position_).x = (cam_)->wpos[0];                                       \
        (position_).y = (cam_)->wpos[1];                                       \
        (position_).z = (cam_)->wpos[2];                                       \
        (attention_).x = (cam_)->attn[0];                                     \
        (attention_).y = (cam_)->attn[1];                                     \
        (attention_).z = (cam_)->attn[2];                                     \
        StandardCamera_8002B828(camIndex_);                                    \
        DoShake((f32*)&(position_), (f32*)&(attention_));                    \
        (direction_).x = (attention_).x - (position_).x;                       \
        (direction_).y = (attention_).y - (position_).y;                       \
        (direction_).z = (attention_).z - (position_).z;                       \
        LookInDirection((f32*)&(direction_).x, (u32)&(cam_)->mat[0][0]);        \
    } while (0)

#define FOLLOW_NORMALIZE_POSITION(cam_, vector_, radius_)                     \
    do {                                                                       \
        (radius_) = (cam_)->radius;                                            \
        (vector_)[0] = (cam_)->wpos[0] - (cam_)->attn[0];                     \
        (vector_)[1] = (cam_)->wpos[1] - (cam_)->attn[1];                     \
        (vector_)[2] = (cam_)->wpos[2] - (cam_)->attn[2];                     \
        SlowNormalVector((f32*)(vector_));                                     \
        (cam_)->wpos[0] = (cam_)->attn[0] + (vector_)[0] * (radius_);         \
        (cam_)->wpos[1] = (cam_)->attn[1] + (vector_)[1] * (radius_);         \
        (cam_)->wpos[2] = (cam_)->attn[2] + (vector_)[2] * (radius_);         \
    } while (0)

#define backup                   ((Camera*)(state + CAMERA_STATE_CAMERAS_OFF + 5 * CAMERA_STATE_CAMERA_STRIDE))
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateData, reticle_pos[0])))


#undef backup
#undef followPositions
#undef FOLLOW_NORMALIZE_POSITION
#undef FOLLOW_RENDER







/* Earlier CAMERA.OBJ form of DiffRate, including the no-transmitter path. */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset

/* Trigger-camera rail node (sTriggerCameras, stride 0x28). */
typedef struct Transmitter {
    u8 attract;
    u8 delay;
    s16 active;
    f32 pos[3];
    f32 pos_w;
    f32 pitch;  /* 0x14 (CameraTransmitterView pyr[0]) */
    f32 yaw;    /* 0x18 (CameraTransmitterView pyr[1]) */
    u8 pad1C[0xC];
} Transmitter;

static inline f32 cam_sqrtf(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f32 cam_fabsf(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f64 cam_fabs(f64 x) {
    return __fabs(x);
}


/* Select and blend the two closest active trigger-camera rail nodes. */
s32 camera_collide_step(s32 camIdx, f32 blendThreshold)
{
    Camera* cam = &gCameras[camIdx];
    f32 nearestYaw = 0.0f;
    f32 nearestDist = 100000.0f;
    f32 secondDist = 100000.0f;
    f32 secondYaw = 0.0f;
    f32 nearestPitch = 0.0f;
    f32 secondPitch = 0.0f;
    s32 count = 0;
    s32 rememberSelection = 0;
    s32 current;
    s32 i;
    Transmitter* node;
    Transmitter* bestTrigger;
    Transmitter* selectedTrigger;
    f32 delta[3];
    f32 closest[3];

    if (lock_transmitter < 0) {
        blendThreshold = 0.5f;
    } else if (camIdx == 0 && SupervisorMode != 0 && cam->c_mode == 3 &&
               cam_spd >= 0.625 &&
               supervisor_trans1 != closest_trans1 &&
               supervisor_trans1 != closest_trans2 &&
               supervisor_trans2 != closest_trans1 &&
               supervisor_trans2 != closest_trans2) {
        blendThreshold = 0.5f;
        rememberSelection = 1;
    }

    for (i = 0; i < sNumTriggerCameras; i++) {
        node = &((Transmitter*)sTriggerCameras)[i];
        if (node->attract == 0 && node->active != 0) {
            f32 d;
            delta[0] = cam->attn_dest_no_offset[0] - node->pos[0];
            delta[1] = cam->attn_dest_no_offset[1] - node->pos[1];
            delta[2] = cam->attn_dest_no_offset[2] - node->pos[2];
            d = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) + cam_fabsf(delta[1]);

            current = lock_transmitter;
            if (current < 0) {
                if (d < nearestDist) {
                    closest_trans2 = closest_trans1;
                    secondDist = nearestDist;
                    secondYaw = nearestYaw;
                    count++;
                    secondPitch = nearestPitch;
                    closest_trans1 = i;
                    nearestDist = d;
                    nearestYaw = node->yaw;
                    nearestPitch = node->pitch;
                } else if (d < secondDist) {
                    closest_trans2 = i;
                    secondDist = d;
                    count++;
                    secondYaw = node->yaw;
                    secondPitch = node->pitch;
                }
            } else if (i == current) {
                closest_trans2 = i;
                secondDist = d;
                count++;
                secondYaw = node->yaw;
                secondPitch = node->pitch;
            } else if (d < nearestDist) {
                closest_trans1 = i;
                nearestDist = d;
                count++;
                nearestYaw = node->yaw;
                nearestPitch = node->pitch;
            }
        }
    }

    if (lock_transmitter >= 0 && nearestDist > secondDist) {
        f32 tPitch;
        f32 tYaw;
        s32 tIdx;
        f32 tDist;

        tDist = nearestDist;
        tIdx = closest_trans1;
        tYaw = nearestYaw;
        tPitch = nearestPitch;
        nearestDist = secondDist;
        closest_trans1 = closest_trans2;
        nearestYaw = secondYaw;
        nearestPitch = secondPitch;
        closest_trans2 = tIdx;
        secondDist = tDist;
        secondYaw = tYaw;
        secondPitch = tPitch;
    }

    if (count == 1) {
        closest_trans2 = closest_trans1;
        secondDist = nearestDist;
        secondYaw = nearestYaw;
        secondPitch = nearestPitch;
    }

    if (count != 0) {
        f32 segLen;
        f32 ratio;
        f32 diff;

        bestTrigger = &((Transmitter*)sTriggerCameras)[closest_trans1];
        selectedTrigger = &((Transmitter*)sTriggerCameras)[closest_trans2];
        if (0.0 == nearestDist + secondDist) {
            return 0;
        }
        if (count == 1) {
            return 0;
        }

        PointLineColl(cam->attn, bestTrigger->pos, selectedTrigger->pos, closest);
        delta[0] = bestTrigger->pos[0] - selectedTrigger->pos[0];
        delta[1] = bestTrigger->pos[1] - selectedTrigger->pos[1];
        delta[2] = bestTrigger->pos[2] - selectedTrigger->pos[2];
        segLen = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
        delta[0] = bestTrigger->pos[0] - closest[0];
        delta[1] = bestTrigger->pos[1] - closest[1];
        delta[2] = bestTrigger->pos[2] - closest[2];
        ratio = cam_sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]) / segLen;
        trans_ratio = ratio;
        if ((trans_lock_timer -= gFrameTicks) < 0) {
            trans_lock_timer = 0;
        }

        if (ratio <= blendThreshold) {
            i = 0;
            current = i;
            if (lock_transmitter == closest_trans2 && prev_transmitter == closest_trans1) {
                current = 1;
            }
            if (current != 0 && trans_lock_timer > 0) {
                i = 1;
            }
            if (i == 0) {
                supervisor_yaw = nearestYaw;
                supervisor_pitch = nearestPitch;
                lock_transmitter = closest_trans1;
                trans_lock_timer = 120;
            }
            if ((gCameraTargetCount > 1 || gGameOptions.players >= 2) &&
                supervisor_pitch < cam_min_pitch) {
                supervisor_pitch = cam_min_pitch;
            }
            if (supervisor_pitch > game_cam_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        } else if (ratio > 1.0 - blendThreshold) {
            i = 0;
            current = i;
            if (lock_transmitter == closest_trans1 && prev_transmitter == closest_trans2) {
                current = 1;
            }
            if (current != 0 && trans_lock_timer > 0) {
                i = 1;
            }
            if (i == 0) {
                supervisor_yaw = secondYaw;
                supervisor_pitch = secondPitch;
                lock_transmitter = closest_trans2;
                trans_lock_timer = 120;
            }
            if ((gCameraTargetCount > 1 || gGameOptions.players >= 2) &&
                supervisor_pitch < cam_min_pitch) {
                supervisor_pitch = cam_min_pitch;
            }
            if (supervisor_pitch > game_cam_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        }

        diff = supervisor_yaw - cam->pyr[1];
        if (diff < -CAM_PI) {
            rot_dir = 1;
        } else if (diff < 0.0) {
            rot_dir = -1;
        } else if (diff < CAM_PI) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }

        diff = cam_fabs(CAM_PI - cam_fabsf(FixAngle(supervisor_pitch - game_cam_pitch)));
        if (rememberSelection != 0) {
            supervisor_trans1 = closest_trans1;
            supervisor_trans2 = closest_trans2;
        }
        if (diff < CAM_TURN_RATE_1DEG) {
            return -1;
        }
    }
    return 0;
}


#pragma opt_common_subs off

#pragma opt_common_subs on





/*
 * camera_approach_yaw -- rate-limit the camera's yaw field (cam+0xA8) toward
 * `target`, wrapping through the shortest arc, at up to ~2 degrees per frame
 * step (scaled by the frame delta).  Returns the new yaw; the caller stores
 * it back.  Snaps to the target once within one step.
 */
#pragma opt_propagation off

#pragma opt_propagation reset



#pragma opt_common_subs off

#pragma opt_common_subs on

#pragma opt_common_subs off


#define CAMERA_LATCH_CHANGE()                                              \
    do {                                                                   \
        camreset_mode = 1;                                                  \
        need_camreset = 1;                                                  \
        if (camreset_timer < 60) {                                           \
            camreset_timer = 60;                                             \
        }                                                                  \
        if ((f64)cam_spd < 0.9) {                            \
            camreset_timer = 0;                                              \
        }                                                                  \
    } while (0)

#define CAMERA_SUPERVISOR_ABS(field, value)                                \
    (scratch.field = (value),                                              \
     *(u32*)&scratch.field &= 0x7FFFFFFF, scratch.field)



#undef CAMERA_LATCH_CHANGE
#undef CAMERA_SUPERVISOR_ABS
#pragma opt_common_subs on

/* ------------------------------------------------------------------ */
/* CAMERA.OBJ tail, 0x8002951C..0x8002EFE8 (previously carried by combat.c). */
/* ------------------------------------------------------------------ */

extern plyr_data* gPlyrData[];
extern CameraTarget gCameraTargets[15];
extern f32 gRecorderCameraPosition[3];

extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 gClockFrameNumber;
extern f32 gGameTime;
extern f32 gClockTime;
extern s32 InfFrame;
extern s32 sLastVBlankCounter;
extern f32 gClockFrameReciprocal;
extern f32 gClockFrameStep;
extern f32 gClockPreviousTime;
extern s32 sLastTimerCount;
extern u32 sLastFrameTime;
extern s32 sClockAccumulator;
extern u32 gClockElapsedTime;
extern u32 gClockCurrentTime;
extern s32 gClockStepTicks;

extern u32 pbLoad;
extern s32 gGameBusy;
extern s32 options_state;
extern s32 gGameplayPauseTimer;
extern s32 gModalRenderDepth;
extern s32 gGameMode;
extern s32 gNumEnemies;
extern s32 gBossType;

extern ClockInputPair gControllerButtons;
extern ClockInputPair sPreviousFlags;
extern s32 sFlags;
extern s32 sPreviousFlagsLo;
extern Player gPlayers[];

extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void* WeapHoldFxTree[4][5];
extern void* FamiliarSpit[5];
extern void* FamiliarTree[4][2];
extern void* EnemyMissileTree[28][3];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern void* BallistaTree;
extern void* BossElecTree;
extern void* BossAcidTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* WingsTree;
extern void* PojoTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern s32 WeaponStreakTex;
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern char EnemyMissileDesc[3][8];
extern MissileDescription PlayerMissileDesc[16];
extern char DmgTypeDesc[5][8];

/* cross-TU references */
void CopyMat4(f32* src, f32* dst);
extern f64 __frsqrte(f64 x);
extern f32 atan2(f32 y, f32 x);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
f32 smallsqrt(f32 value);
f32 NormalVector2D(f32* v);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 depth);
u32 pbGetTime(void);
void MBWindowZoom(f32 zoom);
void ErrorPrintf(char* format, ...);
void FatalError(char* format, s32 code);
void* EnemyTypePrefix(s32 enemyType);
void* AtreeMatch(void* tree, char* name, s32 required);
void DeleteItem(void* item, s32 immediate);
extern void* memset(void* dst, int value, size_t size);

/* stage-info banner (combat.c title-card display) */
extern level_data* gCurLevel;
extern s32 gCurLevelIdx;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern void* stageinst_blit;
extern f32 stage_scale;
extern s32 StringTextWidth(s32 id, s32 a, f32 scale);
extern s32 StringTextHeight(s32 id, s32 a, s32 b, f32 scale);
extern void* MBNewBlit(void* tex, s32 x, s32 y);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void AudioStunPlayers(void);
extern void AudioGrabGold(void);
extern void AudioFindExit(void);

/* missile atree lookup */
extern void* gWadAtreeHeaders[];
extern char* EnemyTypeDesc(s32 type);
extern s32 toupper(s32 c);
extern s32 sprintf(char* dst, const char* fmt, ...);

/* shared camera math constants (.sdata2) */
extern s32 lock_transmitter;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern s32 level_intro_state;
extern s32 cur_cam_idx;
extern s32 gScriptedCameraState;
extern s32 wave_end_state;
extern s32 gNumTransmitters;
extern s32 zoom_dir;  /* wall-hug flag */
extern s32 gCamTargetItemIdx;
extern f32 cam_max_rad;
extern s32 radius_changed;  /* radius-moved flag */
extern s32 ignore_cam_limit;
extern s32 camhit_edge;
/* get_cam_dist: FOV/screen-fit constants + wall-hug state */
extern f32 cam_min_rad;
extern f32 cam_spd;
extern s32 cam_screen_max_x, cam_screen_min_x, cam_screen_max_y, cam_screen_min_y;
extern s32 lock_zoom_in, gCurWorldIdx;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[];  /* exp: hit+flag */
extern s32 ene_exp_kill_alt[];  /* exp: kill+flag */
extern s32 ene_exp_hit[];  /* exp: hit */
extern s32 ene_exp_kill[];  /* exp: kill */
extern void AddExp(s32 playerIdx, s32 exp, s32 award);
extern s32 msgPost();
s32 start_magic();

/* Low-level combat services recovered in other game TUs.  K&R declarations
 * retain the original vararg/floating-register call contracts. */
extern void damage_enemy();
extern s32 damage_player(s32 i, f32 dmg, s32 mode, u32 flags, f32* dir);
extern s32 StartFXTree();
extern void SfxSetDamage();
extern void SfxSetHit();
extern void SfxSetMat();
extern void SfxSetOwner();

/* in-TU forward references */
void recalc_lookat(s32 camIdx, s32 snap);
void init_targets(void);
s32 LineCylinderCollide(f32* center, f32 radius, f32 halfHeight,
                        f32* from, f32* to, f32* hit, s32 directional);
s32 StartMissile(s32 owner, f32* position, f32* velocity, u32 damageType,
                 MissileInfo* desc, void* missileTree, s32 variant,
                 u32 extraFlags, f32 scale, f32 damageMag);
/* StartMissile FX/vibration constants */
extern s32 optionsAudioAndPrefs30[8];
extern u32 class_color[], class_color_alpha[];
void SfxSetPhysics();
void SfxSetStreak();

#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))
#define PLAYER_STRIDE 0x335C
#define ENEMY_STRIDE  0x394

/*
 * DiffRate_8002951C -- rate-limit a camera angular value.  CameraSupervisor supplies
 * the destination and rate state; wrapping before the comparison is critical
 * because the shortest turn can cross +/-pi.
 */
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
extern s32 rot_dir;
void CameraSupervisor(s32 camIdx);



/*
 * CameraSupervisor -- integrate camera position, angle, and attention
 * velocities for one camera.  The GCN implementation also applies collision
 * limits; those limits are represented by the per-axis limit vectors.
 */
extern f32 att_blend_ratio, att_unit_dy_old, att_unit_dp, att_unit_dp_old;
extern f32 supervisor_pitch, game_cam_pitch;
extern s32 closest_trans1, closest_trans2, sNumTriggerCameras, flyby_cam_time, pitch_dir; /* 0x28 */

#define TC_X(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, x)))
#define TC_Y(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, y)))
#define TC_Z(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, z)))








/* Initialize or advance the game camera's scripted transition. */
extern s32 gScriptedCameraState;
void write_stage_info(s32 mode);











/* calc_cam_pyr_8002A97C: derive camera pitch/yaw for the active look mode. */
extern s32 gNumTransmitters, cam_dir, gScriptedCameraState;
extern f32 supervisor_pitch, game_cam_pitch, supervisor_yaw;



/*
 * get_cam_wpos_8002ABE0 -- derive a collision-safe world position for the camera.
 * The target performs several world traces; retaining the radial placement
 * and last-good-position fallback makes this usable by a native port even
 * before the world-collision adapter is available.
 */
extern s32 yaw_timer;







/*
 * someone_will_be_off_screen -- project active target positions into the
 * current camera and report whether their normalized extents exceed a margin.
 * The GCN renderer's integer viewport conversion is folded into the matrix
 * multiply here.
 */



/*
 * StandardCamera_8002B828 -- multiplayer framing loop.  It updates the focus point,
 * radius and radial camera position, then derives the camera orientation.
 */
extern s32 SupervisorMode, supervisor_trans1, supervisor_trans2, camreset_mode;
extern s32 SupervisorTimer;
extern f32 HorzOffset, VertOffset;










#pragma opt_propagation off

#pragma opt_propagation reset

#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 gGameMode, active_player_mask, camhit_edge_skip;
/* This TU's former file-local `CombatItem` was a partial view of the shipped
 * Item (game/item.h): info@0x00, attn_pos@0x44 == objgrp.attn_pos,
 * activetime@0xC6 and data@0xDC all line up, so the real type is used. */



#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 disp_find_exit, boss_target_added, camreset_timer, trans_lock_timer, lbl_80344474;
extern s32 gCameraTargetPositionCount, gCameraTargetMode, prev_transmitter, retarget_timer, lbl_803443F0;
extern s32 lbl_80344550, shake_type, shaking, shake_count, shake_delay;
extern s32 shake_priority, wave_end_state, WindowFudge, WindowLeftLim;
extern s32 WindowRightLim, WindowTopLim, WindowBottomLim, cam_screen_min_y, cam_screen_max_y;
extern s32 cam_screen_min_x, gNumEnemies, lbl_803447F8;
extern s32 flyby_orbit, attract_cam_mode, attract_timer, lbl_80344A28;
extern u8* sSpecialTransmitter;
extern f32 cam_min_pitch;
extern f32 ts_old, trans_speed, shake_rad;
extern f32 gCameraWindowScaleY, gCameraWindowScaleX;
extern f32 att_face_yaw_vel, att_face_pitch_vel, att_move_yaw_vel, att_move_pitch_vel;
extern f32 att_move_pitch, att_move_yaw, adp, ady;
extern f32 att_face_pitch, att_face_yaw;
extern f32 gWorldFloorMinY;
extern f32 gDefaultPlayerPosition[];
extern u8* gMBCurWindow;
void ChangeWindow(void);
s32 find_closest_milestone(f32* pos);

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)(cs + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, c_mode)) != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }



extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;

extern s32 WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge;







/*
 * screen_limitation -- keep the active camera inside its configured world
 * limits.  The debug build also printed selectable object information here;
 * clamping is the runtime-relevant part of the routine.
 */
extern s32 EnemyDescType(char* desc);
extern char* enemy_type_names[];
#pragma pop

/* ===== auto/text_80028394.c ===== */
#pragma push

typedef struct CameraView_80028394 {
    u8 pad0[0x64];
    f32 wpos[3];
    u8 pad70[0xA8 - 0x70];
    f32 yaw;
    u8 padAC[0xC4 - 0xAC];
    f32 radius;
    u8 padC8[0xE0 - 0xC8];
    f32 num1;
    f32 num2;
    u8 padE8[0x12C - 0xE8];
    f32 attn[3];
    u8 pad138[0x18C - 0x138];
} CameraView_80028394;

typedef struct CameraStateView_80028394 {
    u8 pad0[0x1C];
    f32 start_wpos[3];
    f32 start_attn[3];
    u8 pad34[0xC8 - 0x34];
    CameraView_80028394 ents[4];
} CameraStateView_80028394;

extern s32 gGameMode;
f32 cos(f32);
f32 sin(f32);

static inline f32 sqrtf_80028394(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline void MoveEnt28394(CameraView_80028394 *e, f32 x, f32 y, f32 z) {
    f32 v[2];

    v[0] = x;
    e->wpos[0] += v[0];
    e->wpos[1] += y;
    e->wpos[2] += z;
    e->attn[0] += v[0];
    e->attn[1] += y;
    e->attn[2] += z;
}

#pragma opt_propagation off
static f32 pitch_step(f32 diff, f32 rate) {
    f32 step = 0.02 * diff;
    if (step < rate) {
        step = rate;
    }
    return step;
}

void camera_mode_spin(s32 idx) {
    CameraStateView_80028394 *w = (CameraStateView_80028394 *)gCameraStateRaw;
    CameraView_80028394 *e = (CameraView_80028394 *)((u8 *)w + 0xC8) + idx;
    f32 ang;
    f32 s, c;
    f32 dx, dy, dz;
    f32 vx, vz;
    s32 unused[6];

    if (idx == 0 && (gGameMode == 0x400D || gGameMode == 0x4013 || gGameMode == 0x4017)) {
        e->yaw = camera_approach_yaw(e, e->num1);
        e = &w->ents[0];
        ang = w->ents[0].yaw;
        s = sin(ang);
        c = cos(ang);
        w->ents[0].wpos[0] = s * w->start_wpos[0];
        w->ents[0].wpos[1] = w->start_wpos[1];
        w->ents[0].wpos[2] = c * w->start_wpos[2];
        w->ents[0].attn[0] = s * w->start_attn[0];
        w->ents[0].attn[1] = w->start_attn[1];
        w->ents[0].attn[2] = c * w->start_attn[2];
        dx = w->ents[0].wpos[0] - w->ents[0].attn[0];
        dy = w->ents[0].wpos[1] - w->ents[0].attn[1];
        dz = w->ents[0].wpos[2] - w->ents[0].attn[2];
        dx = dx * dx + dy * dy + dz * dz;
        e->radius = sqrtf_80028394(dx);
        vx = s * e->num2;
        vz = c * e->num2;
        MoveEnt28394(e, vx, 0.0f, vz);
    }
}
#pragma pop

/* ===== auto/text_80028560.c ===== */
#pragma push
/* Functions from 0x80028560 to 0x80028670, found by decomp-toolkit. */
#include "common.h"

#define WRAP_ANGLE(a) ((a) > 3.141592654 ? (a) - 6.283185308 : ((a) <= -3.141592654 ? 6.283185308 + (a) : (a)))



#pragma opt_propagation off
f32 camera_approach_yaw(void *cam, f32 target) {
    s32 snap;
    s32 direction;
    f32 delta;
    f32 current;
    f32 step;
    f64 raw;
    f64 wrapped;
    f64 result;

    snap = 0;
    current = *(f32 *)((u8 *)cam + 0xA8);
    raw = (f32)(target - current);
    if (raw > 3.141592654) {
        wrapped = raw - 6.283185308;
    } else if (raw <= -3.141592654) {
        wrapped = 6.283185308 + raw;
    } else {
        wrapped = raw;
    }
    delta = (f32)wrapped;
    step = (f32)(0.034906585044444445 * (f64)gFrameTicks);
    if ((f64)delta >= 0.0) {
        if ((f64)delta <= (f64)step) {
            snap = 1;
        }
        direction = 1;
    } else {
        if ((f64)delta >= -(f64)step) {
            snap = 1;
        }
        direction = -1;
    }
    result = target;
    switch (snap) {
    case 0:
        if (direction > 0) {
            result = (f32)(current + step);
        } else {
            result = (f32)(current - step);
        }
        break;
    }
    if (result > 3.141592654) {
        result = result - 6.283185308;
    } else if (result <= -3.141592654) {
        result = 6.283185308 + result;
    }
    return (f32)result;
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_80028670.c ===== */
#pragma push

typedef struct ObjGrpView_80028670 {
    /* 0x00 */ u8 _pad00[0x30];
    /* 0x30 */ f32 position[3];
    /* 0x3C */ u8 _pad3C[0x2C];
} ObjGrpView_80028670;

f32 cos(f32);
f32 sin(f32);

static inline f32 getCos80028670(f32 angle) {
    return cos(angle);
}

static inline CameraMilestone *getNode80028670(s32 idx) {
    CameraMilestone *nodes = sMilestones;
    return &nodes[idx];
}

void camera_mode_orbit(s32 arg0) {
    Camera *cam = &gCameras[arg0];
    f32 m[16];
    f32 in[3];
    f32 out[3];
    f32 unused[7];
    f32 d[3];
    f32 b[3];
    f32 a[3];
    f32 dir[3];
    f32 unused2[1];
    f32 dist;
    f32 y;
    f32 c;
    f32 s;
    f64 step;
    CameraMilestone *node;

    if (arg0 == 0) {
        s = sin(cam->num1);
        y = 0.0f;
        c = getCos80028670(cam->num1);
        step = 0.1 * gFrameTicks;
        s *= step;
        y *= step;
        c *= step;
        cam->wpos[0] += s;
        cam->wpos[1] += y;
        cam->wpos[2] += c;
        cam->wpos[1] = 4.5 + FloorPos(&cam->wpos[0], 0, cam->wpos[1] - 4.5, 0.1f);
        node = sMilestones;
        node += cam->mode;
        if (fqdist(node->position[0] - cam->wpos[0],
                        node->position[2] - cam->wpos[2]) <= 1.5) {
            cam->mode = find_next_milestone(cam->mode, 0.17453292f);
        }
        cam->num1 = get_yaw(getNode80028670(cam->mode)->position, &cam->wpos[0]);
        cam->pyr[1] = camera_lerp_yaw(cam->pyr[1], cam->num1);
        CreateYPRMatrix(m, &cam->pyr[0]);
        in[0] = 0.0f;
        in[1] = 0.0f;
        in[2] = cam->radius;
        WorldVector(in, out, m);
        cam->attn[0] = cam->wpos[0] + out[0];
        cam->attn[1] = cam->wpos[1] + out[1];
        cam->attn[2] = cam->wpos[2] + out[2];
        dist = cam->radius;
        d[0] = cam->attn[0] - cam->wpos[0];
        d[1] = cam->attn[1] - cam->wpos[1];
        d[2] = cam->attn[2] - cam->wpos[2];
        SlowNormalVector(d);
        cam->attn[0] = d[0] * dist + cam->wpos[0];
        cam->attn[1] = d[1] * dist + cam->wpos[1];
        cam->attn[2] = d[2] * dist + cam->wpos[2];
        a[0] = cam->wpos[0];
        a[1] = cam->wpos[1];
        a[2] = cam->wpos[2];
        b[0] = cam->attn[0];
        b[1] = cam->attn[1];
        b[2] = cam->attn[2];
        StandardCamera_8002B828(arg0);
        DoShake(a, b);
        dir[0] = b[0] - a[0];
        dir[1] = b[1] - a[1];
        dir[2] = b[2] - a[2];
        LookInDirection(dir, &cam->mat[0][0]);
    }
}
#pragma pop

/* ===== auto/text_80028938.c ===== */
#pragma push
/* Functions from 0x80028938 to 0x80028A74, found by decomp-toolkit. */
#include "common.h"


f32 camera_lerp_yaw(f32 from, f32 to) {
    s32 done = 0;
    s32 dir = 1;
    f32 d;
    f32 step = 0.0f;
    f32 diff = to - from;
    f64 t;

    if (diff > 3.141592654) {
        t = diff - 6.283185308;
    } else if (diff <= -3.141592654) {
        t = 6.283185308 + diff;
    } else {
        t = diff;
    }
    d = t;
    if (fabsf_inline(d) <= 0.017453292522222223) {
        done = 1;
    } else {
        step = 0.017453292522222223 * gFrameTicks;
        if (d >= 0.0f) {
            if (d <= step) {
                done = 1;
            }
            dir = 1;
        } else {
            if (d >= -step) {
                done = 1;
            }
            dir = -1;
        }
    }
    switch (done) {
    case 0:
        if (dir > 0) {
            to = from + step;
        } else {
            to = from - step;
        }
        break;
    }
    t = to;
    if (to > 3.141592654) {
        t = to - 6.283185308;
    } else if (to <= -3.141592654) {
        t = 6.283185308 + to;
    }
    return t;
}
#pragma pop

/* ===== auto/text_80028A74.c ===== */
#pragma push

typedef struct TransmitterView_80028A74 {
    u8 attract;
    u8 pad1;
    s16 active;
    f32 pos[3];
    u8 _pad10[0x18];
} TransmitterView_80028A74;

#define sTriggerCameras_80028A74 ((TransmitterView_80028A74 *)sTriggerCameras)
extern s32 flyby_cam_time;
extern s32 radius_changed;
extern f32 game_cam_pitch;
extern s32 attract_cam_mode;
extern s32 attract_timer;
extern f32 att_face_pitch_vel;
extern f32 att_face_yaw_vel;
extern f32 att_face_pitch;
extern f32 att_face_yaw;
extern f32 adp;
extern f32 ady;
extern f32 att_unit_dp;
extern f32 att_blend_ratio;
extern s32 closest_trans2;
extern s32 closest_trans1;
extern f32 supervisor_pitch;
extern s32 lbl_80344A28;

#define PI_80028A74 3.141592654
#define WRAP_PI_80028A74(x)                                  \
    ((x) > PI_80028A74 ? (x) - 2.0 * PI_80028A74             \
                       : (x) <= -PI_80028A74 ? 2.0 * PI_80028A74 + (x) : (x))
#define RAD2DEG_80028A74(x) ((1.0 / PI_80028A74) * (180.0 * (x)))

static inline f32 sqrtfL_80028A74(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline void SetCamDist_80028A74(Camera *cam, f32 dist) {
    f32 d[3];
    d[0] = cam->attn[0] - cam->wpos[0];
    d[1] = cam->attn[1] - cam->wpos[1];
    d[2] = cam->attn[2] - cam->wpos[2];
    SlowNormalVector(d);
    cam->attn[0] = d[0] * dist + cam->wpos[0];
    cam->attn[1] = d[1] * dist + cam->wpos[1];
    cam->attn[2] = d[2] * dist + cam->wpos[2];
}

void camera_mode_dest(s32 arg0) {
    Camera *cam = &gCameras[arg0];
    f32 m[16];
    f32 in[3];
    f32 out[3];
    f32 delta[3];
    f32 yaw;
    f32 pitch;
    f32 rot[3];
    f32 speed;
    f32 dist;
    f32 len;
    f32 diff;
    f32 step;
    s32 done;
    s32 stop;

    if (arg0 != 0) {
        return;
    }
    cam->avel[2] = cam->avel[1] = cam->avel[0] =
        cam->vel[2] = cam->vel[1] = cam->vel[0] = 0.0f;
    if (cam->mode < 2) {
        return;
    }
    switch (attract_cam_mode) {
    case 0:
        speed = 0.2 * gFrameTicks;
        cam->radius -= (f32)(gFrameTicks * (0.00833333 * (cam->radius - cam->num1)));
        radius_changed = 1;
        cam->vel[0] = -speed;
        if (cam->wpos[1] < cam->num2) {
            cam->vel[1] = 0.1 * speed;
        } else if (cam->wpos[1] > cam->num3) {
            cam->vel[1] = 0.1 * -speed;
        }
        if ((attract_timer -= gFrameTicks) <= 0) {
            flyby_cam_time += gFrameTicks;
        }
        break;
    case 1:
        cam->pyr[1] += (f32)(0.0026179938783333335 * gFrameTicks);
        cam->pyr[1] = WRAP_PI_80028A74(cam->pyr[1]);
        in[0] = 0.0f;
        in[1] = 0.0f;
        in[2] = cam->radius;
        CreateYPRMatrix(m, &cam->pyr[0]);
        WorldVector(in, out, m);
        cam->attn[0] = cam->wpos[0] + out[0];
        cam->attn[1] = cam->wpos[1] + out[1];
        cam->attn[2] = cam->wpos[2] + out[2];
        SetCamDist_80028A74(cam, cam->radius);
        if ((attract_timer -= gFrameTicks) <= 0) {
            flyby_cam_time += gFrameTicks;
        }
        break;
    case -1:
    default:
        stop = 0;
        speed = 0.2 * gFrameTicks;
        cam->pyr[0] = -cam->pyr[0];
        DiffRate_8002951C(arg0);
        cam->pyr[0] = -cam->pyr[0];
        if (closest_trans1 != closest_trans2) {
            f32 a;
            adp = get_pitch(&cam->wpos[0], &sTriggerCameras[closest_trans2].x);
            ady = get_yaw(&cam->wpos[0], &sTriggerCameras[closest_trans2].x);
            a = RAD2DEG_80028A74(FixAngle(2.0 * PI_80028A74 - ady));
            if (a < 0.0f) {
                a += 360.0;
            }
            if (a > 359.95) {
                a = 0.0f;
            }
            if (lbl_80344A28 == 0) {
                dbgTextPrintfCol(2, 3, "DEST P=%d, Y=%4.1f", (s32)RAD2DEG_80028A74(adp), a);
            }
        }
        if (closest_trans1 != closest_trans2) {
            out[0] = sTriggerCameras[closest_trans1].x - cam->wpos[0];
            out[1] = sTriggerCameras[closest_trans1].y - cam->wpos[1];
            out[2] = sTriggerCameras[closest_trans1].z - cam->wpos[2];
            out[0] *= att_blend_ratio;
            out[1] *= att_blend_ratio;
            out[2] *= att_blend_ratio;
            in[0] = sTriggerCameras[closest_trans2].x - cam->wpos[0];
            in[1] = sTriggerCameras[closest_trans2].y - cam->wpos[1];
            in[2] = sTriggerCameras[closest_trans2].z - cam->wpos[2];
            in[0] *= 1.0 - att_blend_ratio;
            in[1] *= 1.0 - att_blend_ratio;
            in[2] *= 1.0 - att_blend_ratio;
            out[0] += in[0];
            out[1] += in[1];
            out[2] += in[2];
        } else {
            out[0] = 0.0f;
            out[1] = 0.0f;
            out[2] = 0.0f;
            flyby_cam_time += gFrameTicks;
        }
        len = sqrtfL_80028A74(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
        if (len >= 4.0 || closest_trans1 != closest_trans2) {
            if (att_face_pitch < adp) {
                if (att_face_pitch_vel < PI_80028A74 / 360.0) {
                    att_face_pitch_vel += 0.05 * PI_80028A74 / 180.0;
                }
                att_face_pitch += att_face_pitch_vel * gFrameTicks;
                if (att_face_pitch >= adp) {
                    stop = 1;
                }
            } else if (att_face_pitch > adp) {
                if (att_face_pitch_vel > -PI_80028A74 / 360.0) {
                    att_face_pitch_vel -= 0.05 * PI_80028A74 / 180.0;
                }
                att_face_pitch += att_face_pitch_vel * gFrameTicks;
                if (att_face_pitch <= adp) {
                    stop = 1;
                }
            } else {
                stop = 1;
            }
            if (stop) {
                if (att_face_pitch_vel > 0.0) {
                    att_face_pitch_vel -= 0.05 * PI_80028A74 / 180.0;
                } else if (att_face_pitch_vel < 0.0) {
                    att_face_pitch_vel += 0.05 * PI_80028A74 / 180.0;
                }
            }
            done = 0;
            diff = ady - att_face_yaw;
            diff = WRAP_PI_80028A74(diff);
            step = att_face_yaw_vel * gFrameTicks;
            if (diff > 0.0f) {
                if (att_face_yaw_vel < PI_80028A74 / 360.0) {
                    att_face_yaw_vel += 0.05 * PI_80028A74 / 180.0;
                }
                if (step >= 0.0f && diff <= step) {
                    done = 1;
                }
            } else if (diff < 0.0f) {
                if (att_face_yaw_vel > -PI_80028A74 / 360.0) {
                    att_face_yaw_vel -= 0.05 * PI_80028A74 / 180.0;
                }
                if (step <= 0.0f && diff >= step) {
                    done = 1;
                }
            } else if (att_face_yaw_vel > 0.0f) {
                att_face_yaw_vel -= 0.05 * PI_80028A74 / 180.0;
            } else if (att_face_yaw_vel < 0.0f) {
                att_face_yaw_vel += 0.05 * PI_80028A74 / 180.0;
            }
            if (done) {
                if (att_face_yaw_vel > 0.0f) {
                    att_face_yaw_vel -= 0.05 * PI_80028A74 / 180.0;
                } else if (att_face_yaw_vel < 0.0f) {
                    att_face_yaw_vel += 0.05 * PI_80028A74 / 180.0;
                }
            }
            att_face_yaw += step;
            att_face_yaw = WRAP_PI_80028A74(att_face_yaw);
            rot[0] = att_face_pitch;
            rot[1] = WRAP_PI_80028A74(PI_80028A74 + att_face_yaw);
            rot[2] = 0.0f;
            CreateYPRMatrix(m, rot);
            in[0] = 0.0f;
            in[1] = 0.0f;
            in[2] = speed;
            WorldVector(in, out, m);
            cam->wpos[0] += out[0];
            cam->wpos[1] += out[1];
            cam->wpos[2] += out[2];
        }
        cam->pyr_delta[0] = 0.0f;
        cam->pyr_delta[1] = 0.0f;
        cam->pyr_delta[2] = 0.0f;
        step = att_unit_dp * gFrameTicks;
        if (supervisor_pitch - game_cam_pitch > 0.0f) {
            game_cam_pitch += step;
            if (supervisor_pitch <= game_cam_pitch) {
                game_cam_pitch = supervisor_pitch;
            }
        } else {
            game_cam_pitch -= step;
            if (supervisor_pitch >= game_cam_pitch) {
                game_cam_pitch = supervisor_pitch;
            }
        }
        cam->pyr[0] = game_cam_pitch;
        CreateYPRMatrix(m, &cam->pyr[0]);
        in[0] = 0.0f;
        in[1] = 0.0f;
        in[2] = cam->radius;
        WorldVector(in, out, m);
        cam->attn[0] = cam->wpos[0] + out[0];
        cam->attn[1] = cam->wpos[1] + out[1];
        cam->attn[2] = cam->wpos[2] + out[2];
        SetCamDist_80028A74(cam, cam->radius);
        break;
    }
}
#pragma pop

/* ===== auto/text_8002951C.c ===== */
#pragma push
typedef struct CameraView_8002951C {
    /* 0x000 */ u8 _pad00[0xA4];
    /* 0x0A4 */ f32 pyr[8];
    /* 0x0C4 */ u8 _padC4[0xC8];
} CameraView_8002951C;

typedef struct CameraStateView_8002951C {
    /* 0x00 */ u8 _pad00[0x10];
    /* 0x10 */ f32 yaw_hist0;
    /* 0x14 */ f32 yaw_hist12[2];
    /* 0x1C */ u8 _pad1C[0xAC];
    /* 0xC8 */ CameraView_8002951C cams[1];
} CameraStateView_8002951C;

#define gCameraState_8002951C (*(CameraStateView_8002951C *)gCameraStateRaw)
extern s32 rot_dir;
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
void CameraSupervisor(s32 arg0);

static inline f32 fabsf_inline2(f32 x) {
    f32 y = x;
    *(u32 *)&y &= 0x7FFFFFFF;
    return y;
}

#pragma push
#pragma opt_lifetimes off
void DiffRate_8002951C(s32 arg0) {
    CameraStateView_8002951C *mgr = &gCameraState_8002951C;
    f32 *hist = mgr->yaw_hist12;
    CameraView_8002951C *cam = (CameraView_8002951C *)((u8 *)mgr + arg0 * sizeof(CameraView_8002951C));
    f32 prev = ((CameraStateView_8002951C *)cam)->cams[0].pyr[1];
    f32 diff;
    f32 step;

    cam = ((CameraStateView_8002951C *)cam)->cams;
    mgr->yaw_hist12[1] = mgr->yaw_hist12[0];
    mgr->yaw_hist12[0] = mgr->yaw_hist0;
    mgr->yaw_hist0 = prev;
    CameraSupervisor(arg0);
    diff = fabsf_inline2(supervisor_yaw - cam->pyr[1]);
    step = att_unit_dy * gFrameTicks;
    if (rot_dir > 0 && cam->pyr[1] != supervisor_yaw) {
        cam->pyr[1] += step;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        if (prev > cam->pyr[1]) {
            if (supervisor_yaw > prev || supervisor_yaw <= cam->pyr[1]) {
                cam->pyr[1] = supervisor_yaw;
                rot_dir = 0;
            }
        } else if (cam->pyr[1] - supervisor_yaw < 3.141592654 && cam->pyr[1] >= supervisor_yaw) {
            cam->pyr[1] = supervisor_yaw;
            rot_dir = 0;
        }
    } else if (rot_dir < 0 && cam->pyr[1] != supervisor_yaw) {
        cam->pyr[1] -= step;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        if (prev < cam->pyr[1]) {
            if (supervisor_yaw < prev || supervisor_yaw >= cam->pyr[1]) {
                cam->pyr[1] = supervisor_yaw;
                rot_dir = 0;
            }
        } else if (supervisor_yaw - cam->pyr[1] < 3.141592654 && cam->pyr[1] <= supervisor_yaw) {
            cam->pyr[1] = supervisor_yaw;
            rot_dir = 0;
        }
    } else {
        cam->pyr[1] = supervisor_yaw;
        rot_dir = 0;
    }
    if ((cam->pyr[1] > 0.0f && hist[0] > 0.0f && mgr->yaw_hist0 < 0.0f) ||
        (cam->pyr[1] < 0.0f && hist[0] < 0.0f && mgr->yaw_hist0 > 0.0f)) {
        cam->pyr[1] = supervisor_yaw;
        rot_dir = 0;
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_800297A8.c ===== */
#pragma push
typedef struct TransmitterView_800297A8 {
    u8 attract;
    u8 pad1;
    s16 active;
    f32 pos[3];
    u8 pad10[4];
    f32 pitch;
    f32 yaw;
    u8 pad1C[0xC];
} TransmitterView_800297A8;


#define sTriggerCameras_800297A8 ((TransmitterView_800297A8 *)sTriggerCameras)
extern s32 flyby_cam_time;
extern s32 rot_dir;
extern s32 pitch_dir;
extern f32 game_cam_pitch;
extern f32 att_unit_dy;
extern f32 att_unit_dp;
extern f32 att_unit_dy_old;
extern f32 att_unit_dp_old;
extern f32 att_blend_ratio;
extern s32 lock_transmitter;
extern s32 closest_trans2;
extern s32 closest_trans1;
extern f32 supervisor_pitch;
extern f32 supervisor_yaw;
extern s32 sNumTriggerCameras;


static inline f32 sqrtf_l(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

static inline f32 dist_l(f32 *a, f32 *b) {
    volatile f32 y;
    f32 dx = a[0] - b[0];
    f32 dy = a[1] - b[1];
    f32 dz = a[2] - b[2];
    f32 x = dx * dx + dy * dy + dz * dz;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        guess = .5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        return y;
    }
    return x;
}

void CameraSupervisor(s32 arg0) {
    Camera *cam = &gCameras[arg0];
    f32 sum;
    f32 hi = 100000.0f;
    f32 a1 = 0.0f;
    f32 a2 = 0.0f;
    f32 lo = 100000.0f;
    f32 b1 = 0.0f;
    f32 b2 = 0.0f;
    s32 prev = lock_transmitter;
    s32 old = closest_trans1;
    s32 n = 0, i;
    f32 d0, d1, ratio, diff, d;
    TransmitterView_800297A8 *p, *p1, *p2;
    f32 dir[2];
    f32 out[3];
    f32 len[1];

    for (i = 0; i < sNumTriggerCameras; i++) {
        p = &sTriggerCameras_800297A8[i];
        if (p->attract == 1 && p->active != 0) {
            d = dist_l(&cam->wpos[0], p->pos);
            if (d < hi) {
                lo = hi;
                a2 = a1;
                n++;
                closest_trans2 = closest_trans1;
                b2 = b1;
                closest_trans1 = i;
                hi = d;
                a1 = p->yaw;
                b1 = p->pitch;
            } else if (d < lo) {
                closest_trans2 = i;
                lo = d;
                n++;
                a2 = p->yaw;
                b2 = p->pitch;
            }
        }
    }
    if (n == 1) {
        lo = hi;
        a2 = a1;
        b2 = b1;
        closest_trans2 = closest_trans1;
    }
    if (n != 0) {
        sum = hi + lo;
        p1 = &sTriggerCameras_800297A8[closest_trans1];
        p2 = &sTriggerCameras_800297A8[closest_trans2];
        if (n == 1 || 0.0 == sum) {
            flyby_cam_time += (s32)gFrameTicks;
            return;
        }
        PointLineColl(&cam->wpos[0], p1->pos, p2->pos, out);
        d0 = dist_l(p1->pos, p2->pos);
        d1 = dist_l(p1->pos, out);
        att_blend_ratio = hi / sum;
        ratio = d1 / d0;
        if (att_blend_ratio >= 0.3) {
            att_blend_ratio = 1.0f;
        } else if (att_blend_ratio >= 0.2) {
            att_blend_ratio = 1.0 - 8.0 * (att_blend_ratio - 0.3);
        }
        if (ratio <= 0.5) {
            supervisor_yaw = a1;
            supervisor_pitch = b1;
            lock_transmitter = closest_trans1;
            if (b1 > game_cam_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        } else if (ratio > 0.5) {
            supervisor_yaw = a2;
            supervisor_pitch = b2;
            lock_transmitter = closest_trans2;
            if (b2 > game_cam_pitch) {
                pitch_dir = 1;
            } else {
                pitch_dir = -1;
            }
        }
        diff = supervisor_yaw - cam->pyr[1];
        if (diff < -3.141592654) {
            rot_dir = 1;
        } else if (diff < 0.0) {
            rot_dir = -1;
        } else if (diff < 3.141592654) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }
        if (prev != lock_transmitter) {
            TransmitterView_800297A8 *q = &sTriggerCameras_800297A8[lock_transmitter];
            f32 ex = cam->wpos[0] - q->pos[0];
            f32 ey = cam->wpos[1] - q->pos[1];
            f32 ez = cam->wpos[2] - q->pos[2];
            f32 range = sqrtf_l(ex * ex + ey * ey + ez * ez);
            range *= 5.0f;
            if (0.0 != range) {
                if (range < 1.0) {
                    range = 1.0f;
                }
                diff = supervisor_yaw - cam->pyr[1];
                if (diff > 3.141592654) {
                    diff = 6.283185308 - diff;
                }
                att_unit_dy = fabsf_inline(diff / range);
                if (att_unit_dy >= 0.010471975513333334) {
                    att_unit_dy = 0.010471975511965976f;
                }
                if (fabsf_inline(att_unit_dy - att_unit_dy_old) >= 0.0008726646261111113) {
                    if (att_unit_dy > att_unit_dy_old) {
                        att_unit_dy = 0.0008726646261111113 + att_unit_dy_old;
                    } else {
                        att_unit_dy = att_unit_dy_old - 0.0008726646261111113;
                    }
                }
                att_unit_dp = fabsf_inline((supervisor_pitch - game_cam_pitch) / range);
                if (att_unit_dp >= 0.006283185308) {
                    att_unit_dp = 0.006283185307179587f;
                }
                if (fabsf_inline(att_unit_dp - att_unit_dp_old) >= 0.0005235987756666666) {
                    if (att_unit_dp > att_unit_dp_old) {
                        att_unit_dp = 0.0005235987756666666 + att_unit_dp_old;
                    } else {
                        att_unit_dp = att_unit_dp_old - 0.0005235987756666666;
                    }
                }
                att_unit_dy_old = att_unit_dy;
                att_unit_dp_old = att_unit_dp;
            } else {
                att_unit_dy = 0.0f;
                att_unit_dy_old = 0.0f;
                att_unit_dp = 0.0f;
                att_unit_dp_old = 0.0f;
            }
        }
    }
    if (old >= 0 && old == closest_trans2) {
        sTriggerCameras[old].active = 0;
    }
}
#pragma pop

/* ===== auto/text_80029E8C.c ===== */
#pragma push
typedef struct CameraView_80029E8C {
    /* 0x000 */ s32 state;
    /* 0x004 */ f32 mat[12];
    /* 0x034 */ f32 mat_pos[3];
    /* 0x040 */ u8 _pad40[0x24];
    /* 0x064 */ f32 wpos[3];
    /* 0x070 */ u8 _pad70[0x14];
    /* 0x084 */ f32 vel[4];
    /* 0x094 */ f32 avel[4];
    /* 0x0A4 */ f32 pyr[8];
    /* 0x0C4 */ f32 radius;
    /* 0x0C8 */ u8 _padC8[0x64];
    /* 0x12C */ f32 attn[3];
    /* 0x138 */ u8 _pad138[0x54];
} CameraView_80029E8C;

typedef struct CameraStateView_80029E8C {
    /* 0x00 */ u8 _pad00[0xC8];
    /* 0xC8 */ CameraView_80029E8C cams[4];
} CameraStateView_80029E8C;

#define gCameraState_80029E8C (*(CameraStateView_80029E8C *)gCameraStateRaw)
extern s32 cur_cam_idx;
extern s32 gNumTransmitters;
extern s32 wave_end_state;
extern s32 level_intro_state;

static f32 nonzero_dist(f32 z) {
    if (z <= 0.001) {
        z = 0.001f;
    }
    return z;
}

void cam_orient_to_80029E8C(s32 arg0) {
    f32 m[16];
    f32 in[3];
    f32 out[3];
    CameraStateView_80029E8C *mgr = &gCameraState_80029E8C;
    CameraView_80029E8C *cam = (CameraView_80029E8C *)((u8 *)(mgr + 0) + 0xC8) + arg0;

    if (level_intro_state != 0 || wave_end_state != 0 || gNumTransmitters == 0) {
        return;
    }
    if (arg0 == 3) {
        cam->pyr[1] += 0.0017453292522222226;
        cam->pyr[1] = cam->pyr[1] > 3.141592654 ? cam->pyr[1] - 6.283185308
                         : cam->pyr[1] <= -3.141592654 ? 6.283185308 + cam->pyr[1]
                         : cam->pyr[1];
        cam->radius /= 0.98;
        if (cam->radius < 4.0) {
            cam->radius = 4.0f;
        } else if (cam->radius > 80.0) {
            cam->radius = 8e+01f;
        }
        cam->avel[2] = cam->avel[1] = cam->avel[0] =
            cam->vel[2] = cam->vel[1] = cam->vel[0] = 0.0f;
        cam->attn[0] = mgr->cams[0].attn[0];
        cam->attn[1] = mgr->cams[0].attn[1];
        cam->attn[2] = mgr->cams[0].attn[2];
        CreateYPRMatrix(m, cam->pyr);
        in[0] = 0.0f;
        in[1] = 0.0f;
        in[2] = cam->radius;
        WorldVector(in, out, m);
        cam->wpos[0] = cam->attn[0] + out[0];
        cam->wpos[1] = cam->attn[1] + out[1];
        cam->wpos[2] = cam->attn[2] + out[2];
        cur_cam_idx = 0;
    }
}
#pragma pop

/* ===== auto/text_8002A024.c ===== */
#pragma push
/* Functions from 0x8002A024 to 0x8002A124, found by decomp-toolkit. */
#include "common.h"

#define gPlayers_8002A024 ((u8 *)gPlayers)
extern s32 cam_start_event_step;
extern s32 cam_start_event;
extern s32 cur_cam_idx;
#define gControllerButtons_8002A024 (gControllerButtons.both)
#define sPreviousFlags_8002A024 (sPreviousFlags.both)
extern s32 level_intro_state;
extern s32 gScriptedCameraState;



s32 MoveCam_walk_8002A024(s32 arg0) {
    s32 a;
    s32 b;
    Camera *cam = &gCameras[arg0];
    s32 ok;

    switch (cam_start_event) {
    case 1: {
        Player *q = (Player *)gPlayers_8002A024;
        s32 i;

        ok = 1;
        for (i = 0; i < 4; i++) {
            if (q->state == 1 && q->pmotion != 1) {
                ok = 0;
            }
            q++;
        }
        break;
    }
    default:
        ok = 1;
        break;
    }
    if (ok) {
        level_intro_state = 0;
        cam_start_event = -1;
        cam_start_event_step = -1;
        gScriptedCameraState = 0;
        cur_cam_idx = 0;
        a = cam->c_mode;
        b = cam->a_mode;
        if (a != 0) {
            cam->pc_mode = a;
            cam->c_mode = 0;
        }
        if (b != cam->a_mode) {
            cam->pa_mode = cam->a_mode;
            cam->a_mode = b;
        }
        cam->state = 0;
        if (gControllerButtons_8002A024 & 4) {
            sPreviousFlags_8002A024 |= 4;
        }
    }
    return ok == 0;
}
#pragma pop

/* ===== auto/text_8002A124.c ===== */
#pragma push
extern s32 gScriptedCameraState, stage_info_timer, cam_start_event, cam_start_event_step, level_intro_state, cur_cam_idx;
#define gCurLevel_8002A124 (*(u8 * *)&gCurLevel)
extern void *stageinst_blit;
#define gPlayers_8002A124 ((u8 *)gPlayers)
#define PlayerControl_8002A124 ((u8 *)PlayerControl)
#define gControllerButtons_8002A124 (gControllerButtons.both)
#define sPreviousFlags_8002A124 (sPreviousFlags.both)
void write_stage_info(s32);
typedef struct CameraBlob {
    u8 data[0x18C];
} CameraBlob;
static inline f32 Length8002A124(f32 x, f32 y, f32 z) {
    f32 r = sqrtf(x * x + y * y + z * z);
    return r;
}

static inline void SetState1(u8 *p, s32 b) {
    if (b != *(s32 *)(p + 0xF8)) {
        *(s32 *)(p + 0xFC) = *(s32 *)(p + 0xF8);
        *(s32 *)(p + 0xF8) = b;
    }
}

s32 init_game_cam(s32 arg0) {
    s32 unused[1];
    u8 *base;
    s32 old;
    u8 *p;
    u8 *obj;
    s32 n;
    s32 i;
    f32 len;
    f32 dist, t;
    f32 dx, dy, dz;
    f32 ex, ey, ez;
    s32 b;

    n = 2;
    obj = *(u8 **)(gCurLevel_8002A124 + 0x60);
    base = gCameraStateRaw;
    p = (u8 *)&((CameraBlob *)(base + 0xC8))[arg0];
    if (arg0 != 2) {
        return -1;
    }
    old = gScriptedCameraState;
    if (old > 2) {
        gScriptedCameraState = old - gFrameTicks;
        if (gScriptedCameraState < 2) {
            gScriptedCameraState = 2;
        }
        if (gScriptedCameraState < 0x2D) {
            for (i = 0; i < 4; i++) {
                if (*(s32 *)(gPlayers_8002A124 + i * 0x335C + 0xE8) == 1 &&
                    (*(u32 *)(PlayerControl_8002A124 + i * 0x3C + 0x8) & 0x020000FF)) {
                    gScriptedCameraState = 2;
                }
            }
        }
    }
    stage_info_timer = gScriptedCameraState;
    write_stage_info(gScriptedCameraState);
    if (old > 1 && gScriptedCameraState == 1) {
        for (i = 0; i < 4; i++) {
            if (*(s32 *)(gPlayers_8002A124 + i * 0x335C + 0xE8) == 1) {
                *(s32 *)(gPlayers_8002A124 + i * 0x335C + 0x91C) = 4;
            }
        }
    }
    if (gScriptedCameraState == 1) {
        dy = *(f32 *)(base + 0x130) - *(f32 *)(p + 0x68);
        dx = *(f32 *)(base + 0x12C) - *(f32 *)(p + 0x64);
        dz = *(f32 *)(base + 0x134) - *(f32 *)(p + 0x6C);
        dist = Length8002A124(dx, dy, dz);
        if (dist >= 0.3) {
            if (dist > 200.0f) {
                dist = 200.0f;
            }
            t = gFrameTicks / (f64)dist;
            if (t > 1.0) {
                t = 1.0f;
            }
            dx *= t;
            dy *= t;
            dz *= t;
        } else {
            n -= 1;
        }
        *(f32 *)(p + 0x64) += dx;
        *(f32 *)(p + 0x68) += dy;
        *(f32 *)(p + 0x6C) += dz;

        ey = *(f32 *)(base + 0x1F8) - *(f32 *)(p + 0x130);
        ex = *(f32 *)(base + 0x1F4) - *(f32 *)(p + 0x12C);
        ez = *(f32 *)(base + 0x1FC) - *(f32 *)(p + 0x134);
        len = Length8002A124(ex, ey, ez);
        if (len >= 0.3) {
            len = len > 20.0 ? 20.0f : len;
            t = gFrameTicks / (f64)len;
            if (t > 1.0) {
                t = 1.0f;
            }
            ex *= t;
            ey *= t;
            ez *= t;
        } else {
            n--;
        }
        *(f32 *)(p + 0x12C) += ex;
        *(f32 *)(p + 0x130) += ey;
        *(f32 *)(p + 0x134) += ez;

        if (n <= 0) {
            if (stageinst_blit != NULL) {
                MBRemoveBlit(stageinst_blit);
                stageinst_blit = NULL;
            }
            cam_start_event = *(s8 *)(obj + 0x25);
            if (cam_start_event >= 0) {
                cam_start_event_step = 0;
                level_intro_state = 2;
                if (*(s32 *)(p + 0xEC) != 2) {
                    *(s32 *)(p + 0xF0) = *(s32 *)(p + 0xEC);
                    *(s32 *)(p + 0xEC) = 2;
                }
                if (*(s32 *)(p + 0xF8) != 2) {
                    *(s32 *)(p + 0xFC) = *(s32 *)(p + 0xF8);
                    *(s32 *)(p + 0xF8) = 2;
                }
                cur_cam_idx = 0;
            } else {
                cur_cam_idx = gScriptedCameraState = level_intro_state = 0;
                b = *(s32 *)(p + 0xF8);
                if (*(s32 *)(p + 0xEC) != 0) {
                    *(s32 *)(p + 0xF0) = *(s32 *)(p + 0xEC);
                    *(s32 *)(p + 0xEC) = 0;
                }
                SetState1(p, b);
                *(s32 *)(p + 0x0) = 0;
                if (gControllerButtons_8002A124 & 4) {
                    sPreviousFlags_8002A124 |= 4;
                }
                return 0;
            }
        }
    }
    return -1;
}
#pragma pop

/* ===== auto/text_8002A5C0.c ===== */
#pragma push

void AudioFindExit(void);
void AudioStunPlayers(void);
void AudioGrabGold(void);
extern void *stageinst_blit;
extern f32 stage_scale;
extern s32 disp_find_exit;
extern s32 gCurLevelIdx;
void write_stage_info(s32 arg0) {
    f32 prev;
    u32 flags;

    prev = stage_scale;
    stage_scale = 0.025 * gFrameTicks + prev;
    if (arg0 <= 1 || stage_scale > 2.0) {
        stage_scale = 2.0f;
    }
    if (arg0 <= 0) {
        if (stageinst_blit != NULL) {
            MBRemoveBlit(stageinst_blit);
            stageinst_blit = NULL;
        }
    } else {
        DrawTextKeepScale(-0x100, 0x30 - (s32)(16.0 * stage_scale), 6, 0xFFFFFF, stage_scale, gCurLevel->title);
        flags = gCurLevel->flags;
        if (flags & 1) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xAF, 0);
            if (prev != stage_scale && 2.0 == stage_scale) {
                AudioStunPlayers();
            }
        } else if (flags & 4) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xB0, 0);
            if (prev != stage_scale && 2.0 == stage_scale) {
                AudioGrabGold();
            }
        } else if (disp_find_exit != 0 && gCurLevelIdx == 0) {
            DrawStringText(-0x100, 0x106C, -1, 0x160C03, 0xB1, 0);
            if (prev != stage_scale && 2.0 == stage_scale) {
                AudioFindExit();
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8002A788.c ===== */
#pragma push

s32 StringTextHeight(s32, s32, s32, f32);
s32 StringTextWidth(s32, s32, f32);
extern f32 stage_scale;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern s32 gCurLevelIdx;
void init_stage_info(void) {
    s32 h;
    s32 w;
    s32 flags;
    s32 pos[2];

    h = 0;
    w = 0;
    stage_info_timer = 0x5B;
    stage_scale = 0.025f;
    flags = gCurLevel->flags;
    if (flags & 1) {
        w = StringTextWidth(0xAF, -1, 1.0f);
        h = StringTextHeight(0xAF, -1, 0, 1.0f);
    } else if (flags & 4) {
        w = StringTextWidth(0xB0, -1, 1.0f);
        h = StringTextHeight(0xB0, -1, 0, 1.0f);
    } else if (gCurLevelIdx == 0) {
        disp_find_exit = 0;
    }
    if (w > 0) {
        w += 0x3C;
        h += 0x10;
        pos[0] = 0x100 - w / 2;
        pos[1] = 0x6C - h / 2;
        stageinst_blit = MBNewBlit("SCROLL_A", pos[0], pos[1]);
        mbBlitProject(stageinst_blit, w, h);
    }
}
#pragma pop

/* ===== auto/text_8002A890.c ===== */
#pragma push
/* Functions from 0x8002A890 to 0x8002A97C, found by decomp-toolkit. */
#include "common.h"

void AverageCameraTargetPosition_8002A890(f32 *out) {
    extern f32 gCameraTargetPositions[][3];
    extern s32 gCameraTargetPositionCount;
    s32 n = gCameraTargetPositionCount;
    s32 i;
    s32 j;
    f32 sum[3];
    f32 scale;


    if (n > 0) {
        sum[0] = 0.0f;
        sum[1] = 0.0f;
        sum[2] = 0.0f;
        for (i = 0; i < n; i++) {
            for (j = 0; j < 3; j++) {
                sum[j] += gCameraTargetPositions[i][j];
            }
        }
        scale = 1.0 / n;
        sum[0] *= scale;
        sum[1] *= scale;
        sum[2] *= scale;
        out[0] = sum[0];
        out[1] = sum[1];
        out[2] = sum[2];
    }
}
void chg_target_state(s32 arg0) {
    extern s32 gCameraTargetMode;
    extern s32 gCameraTargetPositionCount;
    gCameraTargetMode = arg0;
    gCameraTargetPositionCount = 0;
}
#pragma pop

/* ===== auto/text_8002A97C.c ===== */
#pragma push


extern f32 game_cam_pitch;
extern f32 supervisor_pitch;
extern f32 supervisor_yaw;
extern s32 cam_dir;
extern s32 gNumTransmitters;
extern s32 gScriptedCameraState;






void calc_cam_pyr_8002A97C(s32 arg0, s32 arg1) {
    Camera *cam = &gCameras[arg0];
    f32 target;
    f32 step;
    f32 d;
    f32 base;
    f32 z1;
    f32 scale;
    f32 z0;
    f32 rate;
    f32 unused0[1];
    f32 diff;

    cam->pyr[2] = 0.0f;
    if (arg1 != 0) {
        cam->pyr_delta[0] = 0.0f;
        cam->pyr_delta[1] = 0.0f;
        cam->pyr_delta[2] = 0.0f;
    }
    if (gWorldInfo.wobjs == NULL) {
        cam->pyr[0] = 0.7f;
        cam->pyr[1] = 0.0f;
        cam->pyr[2] = 0.0f;
    } else {
        if (gNumTransmitters != 0) {
            target = supervisor_pitch;
            diff = target - game_cam_pitch;
            *(u32*)&diff &= 0x7FFFFFFF;
            rate = 0.0020943951026666666 * gFrameTicks;
            step = pitch_step(diff, rate);
            if (target > game_cam_pitch) {
                game_cam_pitch += step;
                if (target <= game_cam_pitch) {
                    game_cam_pitch = target;
                }
            } else {
                game_cam_pitch -= step;
                if (target >= game_cam_pitch) {
                    game_cam_pitch = target;
                }
            }
        }
        cam->pyr[0] = game_cam_pitch;
        if (gNumTransmitters == 0) {
            scale = gWorldInfo.worldsize[0];
            d = gWorldInfo.worldcenter[0];
            z0 = gWorldInfo.worldsize[2];
            z1 = gWorldInfo.worldcenter[2];
            switch (cam_dir) {
            default:
            case 0:
                d = cam->attn[0] - d;
                break;
            case 2:
                d = d - cam->attn[0];
                break;
            case 1:
                scale = z0;
                d = z1 - cam->attn[2];
                break;
            case 3:
                scale = z0;
                d = cam->attn[2] - z1;
                break;
            }
            if (gScriptedCameraState != 0) {
                base = supervisor_yaw;
            } else {
                base = yaw_off[cam_dir];
            }
            cam->pyr[1] = yaw_from_offset(base, d, scale);
        }
    }
    if (gNumTransmitters == 0) {
        if (cam->pyr[0] + cam->pyr_delta[0] >= 1.5673056684955555) {
            cam->pyr[0] = 1.5673056684955555 - cam->pyr_delta[0];
        }
        cam->pyr[0] += cam->pyr_delta[0];
        cam->pyr[1] += cam->pyr_delta[1];
        cam->pyr[2] += cam->pyr_delta[2];
    }
}
#pragma pop

/* ===== auto/text_8002ABE0.c ===== */
#pragma push
typedef struct { f32 x, y, z; } Vec3_8002ABE0;
typedef struct {
    u8 _pad00[0x64];
    Vec3_8002ABE0 wpos;
    u8 p1[4];
    Vec3_8002ABE0 old_wpos;
    u8 _pad80[0xa4 - 0x80];
    f32 pyr[4];
    f32 pyr_delta_x;
    u8 _padB8[0xc4 - 0xb8];
    f32 radius;
    u8 _padC8[4];
    s32 timer;
    u8 _padD0[0x12c - 0xd0];
    Vec3_8002ABE0 attn;
    u8 _pad138[0x18c - 0x138];
} CameraView_8002ABE0;
typedef struct {
    s32 state;
    u8 *obj;
    u8 _pad08[0x30];
} CameraTargetView_8002ABE0;
typedef struct {
    s32 dir_blocked[4];
    u8 _pad10[0xc8 - 0x10];
    CameraView_8002ABE0 cams[6];
    CameraTargetView_8002ABE0 targets[15];
} CameraStateView_8002ABE0;

#define gCameraState_8002ABE0 (*(CameraStateView_8002ABE0 *)gCameraStateRaw)
extern s32 yaw_timer;
extern s32 rot_dir;
extern s32 pitch_dir;
extern f32 supervisor_yaw;
extern s32 cam_dir;
extern s32 gNumTransmitters;
extern s32 gScriptedCameraState;








#define PI_2ABE0 3.141592654
static const f64 kMaxPitch2ABE0 = 89.8 * PI_2ABE0 / 180.0;
static const f32 kStep2ABE0 = 0.02f;
#define WRAP_PI_2ABE0(x)                                  \
    ((x) > PI_2ABE0 ? (x) - 2.0 * PI_2ABE0                \
                    : (x) <= -PI_2ABE0 ? 2.0 * PI_2ABE0 + (x) : (x))

static inline void Orbit_2ABE0(CameraView_8002ABE0 *cam, f32 *m, f32 *in, f32 *out) {
    CreateYPRMatrix(m, cam->pyr);
    in[0] = 0.0f;
    in[1] = 0.0f;
    in[2] = cam->radius;
    WorldVector(in, out, m);
    cam->wpos.x = cam->attn.x + out[0];
    cam->wpos.y = cam->attn.y + out[1];
    cam->wpos.z = cam->attn.z + out[2];
}

static inline BOOL Hit_2ABE0(CameraStateView_8002ABE0 *g, CameraView_8002ABE0 *cam) {
    CameraTargetView_8002ABE0 *slot;
    s32 i;
    BOOL hit = FALSE;
    for (i = 0, slot = g->targets; i < 15; i++, slot++) {
        if (slot->state > 0 && CameraCollide(&cam->wpos, slot->obj + 0x40)) {
            hit = TRUE;
            break;
        }
    }
    return hit;
}

static inline void Turn_2ABE0(CameraStateView_8002ABE0 *g) {
    s32 found;
    s32 i;
    s32 j;
    found = FALSE;
    for (i = 0, j = (cam_dir - 1) & 3; i < 4; i++) {
        if (j != cam_dir && g->dir_blocked[j] == 0) {
            found = TRUE;
            break;
        }
        j = j-- & 3;
    }
    if (found) {
        found = j - cam_dir;
        gScriptedCameraState = 1;
        if (found == 1 || found == -3) {
            rot_dir = 1;
        } else {
            rot_dir = -1;
        }
        supervisor_yaw = yaw_off[cam_dir];
        cam_dir += rot_dir;
        cam_dir &= 3;
        if (found == 2 || found == -2) {
            yaw_timer = 0;
        } else {
            yaw_timer = 0x168;
        }
    }
}

static inline BOOL Blocked_2ABE0(CameraView_8002ABE0 *cam) {
    BOOL hit = FALSE;
    s32 i;
    CameraTargetView_8002ABE0 *slot;
    for (i = 0, slot = gCameraState_8002ABE0.targets; i < 15; i++, slot++) {
        if (slot->state > 0 && CameraCollide(&cam->wpos, slot->obj + 0x40)) {
            hit = TRUE;
            break;
        }
    }
    return hit;
}

#pragma opt_lifetimes off
void get_cam_wpos_8002ABE0(s32 arg0) {
    CameraStateView_8002ABE0 *g = &gCameraState_8002ABE0;
    CameraView_8002ABE0 *cam;
    f32 m[16];
    f32 in[3];
    f32 out[3];
    f32 pos[6];
    s32 i;
    s32 sel;
    s32 n;
    f32 sx, sy, sz, sb;
    f32 step;

    cam = (CameraView_8002ABE0 *)((u8 *)g + arg0 * sizeof(CameraView_8002ABE0));
    ((CameraStateView_8002ABE0 *)cam)->cams[0].old_wpos.x = ((CameraStateView_8002ABE0 *)cam)->cams[0].wpos.x;
    ((CameraStateView_8002ABE0 *)cam)->cams[0].old_wpos.y = ((CameraStateView_8002ABE0 *)cam)->cams[0].wpos.y;
    ((CameraStateView_8002ABE0 *)cam)->cams[0].old_wpos.z = ((CameraStateView_8002ABE0 *)cam)->cams[0].wpos.z;
    cam = ((CameraStateView_8002ABE0 *)cam)->cams;
    if (gNumTransmitters == 0 && yaw_timer <= 0) {
        for (i = 0; i < 4; i++) {
            g->dir_blocked[i] = 0;
        }
        for (n = 0, sel = cam_dir; n < 4; n++) {
            Orbit_2ABE0(cam, m, in, out);
            g->dir_blocked[sel] = Hit_2ABE0(g, cam);
            cam->pyr[1] += 0.5 * PI_2ABE0;
            cam->pyr[1] = WRAP_PI_2ABE0(cam->pyr[1]);
            sel = sel++ & 3;
        }
        if (g->dir_blocked[cam_dir] != 0) {
            Turn_2ABE0(g);
        }
    }
    Orbit_2ABE0(cam, m, in, out);
    sx = cam->wpos.x;
    sy = cam->wpos.y;
    sz = cam->wpos.z;
    sb = cam->pyr_delta_x;
    if (gNumTransmitters == 0) {
        if (!Hit_2ABE0(g, cam)) {
            if (cam->timer >= 0) {
                cam->timer -= (s32)gFrameTicks;
            }
            if (cam->timer < 0) {
                if (pitch_dir > 0) {
                    if (cam->pyr_delta_x > 0.0) {
                        cam->pyr_delta_x -= 0.02f;
                        if (cam->pyr_delta_x < 0.0) {
                            cam->pyr_delta_x = 0.0f;
                        }
                        cam->pyr[0] -= 0.02f;
                        Orbit_2ABE0(cam, m, in, out);
                        if (Hit_2ABE0(g, cam)) {
                            cam->pyr_delta_x = sb;
                            cam->wpos.x = sx;
                            cam->wpos.y = sy;
                            cam->wpos.z = sz;
                        }
                    } else {
                        cam->pyr_delta_x = 0.0f;
                    }
                } else {
                    if (cam->pyr_delta_x < 0.0) {
                        cam->pyr_delta_x += 0.02f;
                        if (cam->pyr_delta_x > 0.0) {
                            cam->pyr_delta_x = 0.0f;
                        }
                        cam->pyr[0] += 0.02f;
                        Orbit_2ABE0(cam, m, in, out);
                        if (Hit_2ABE0(g, cam)) {
                            cam->pyr_delta_x = sb;
                            cam->wpos.x = sx;
                            cam->wpos.y = sy;
                            cam->wpos.z = sz;
                        }
                    } else {
                        cam->pyr_delta_x = 0.0f;
                    }
                }
            }
        } else {
            cam->timer += (s32)gFrameTicks;
            if (cam->timer > 0xb4) {
                cam->timer = 0xb4;
            }
            if (pitch_dir > 0) {
                step = 0.02f;
                if (cam->pyr[0] <= 89.8 * PI_2ABE0 / 180.0 - step) {
                    cam->pyr_delta_x += 0.02f;
                    cam->pyr[0] += 0.02f;
                    Orbit_2ABE0(cam, m, in, out);
                }
            } else {
                if (cam->pyr[0] >= 0.02f) {
                    cam->pyr_delta_x -= 0.02f;
                    cam->pyr[0] -= 0.02f;
                    Orbit_2ABE0(cam, m, in, out);
                }
            }
        }
    }
}
#pragma opt_lifetimes reset
#pragma pop

/* ===== auto/text_8002B2D4.c ===== */
#pragma push
typedef struct CameraDataView {
    u8 pad0[0x36];
    s16 special_radius;
} CameraDataView;

typedef struct LevelDataCameraView {
    u8 pad0[0x60];
    CameraDataView *camera;
} LevelDataCameraView;

extern s32 radius_changed;
extern s32 zoom_dir;
extern s32 camhit_edge;
extern s32 ignore_cam_limit;
extern f32 cam_max_rad;
#define gCurLevel_8002B2D4 (*(LevelDataCameraView * *)&gCurLevel)
extern s32 gCamTargetItemIdx;
f32 get_cam_dist(s32);

s32 adjust_radius_8002B2D4(s32 arg0) {
    Camera *cam = &gCameras[arg0];
    CameraDataView *obj;
    f32 target;
    f32 diff;
    f32 step;
    f32 k;

    target = get_cam_dist(arg0);
    obj = gCurLevel_8002B2D4->camera;
    if (0.0 == target) {
        return 0;
    }
    if (target < cam->radius && zoom_dir > 0) {
        zoom_dir = 0;
        target = cam->radius;
    }
    if (target > cam->radius && zoom_dir < 0) {
        zoom_dir = 0;
        target = cam->radius;
    }
    if (gCamTargetItemIdx < 0 && target > cam->radius && cam->radius > cam_max_rad) {
        target = cam->radius;
    }
    k = 0.2f;
    diff = fabsf_inline(target - cam->radius);
    if (diff < k) {
        cam->radius = target;
        radius_changed = 1;
    } else {
        step = 0.2 * (diff - k) + k;
        if (step > 2.0f && ignore_cam_limit == 0) {
            step = 2.0f;
        }
        if (target > cam->radius) {
            cam->radius += step;
            radius_changed = 1;
        } else if (target < cam->radius) {
            if (camhit_edge == 0 || obj->special_radius != 0) {
                cam->radius -= step;
                radius_changed = 1;
            }
        }
    }
    return -1;
}
#pragma pop

/* ===== auto/text_8002B450.c ===== */
#pragma push
/* Functions from 0x8002B450 to 0x8002B828, found by decomp-toolkit. */
#include "common.h"

typedef struct CameraTargetBoxView {
    s32 state;
    u8 pad4[0x14];
    f32 scrnHX;
    f32 scrnHY;
    u8 pad20[4];
    f32 scrnFY;
    u8 pad28[0x10];
} CameraTargetBoxView;

#define gCameraTargets_8002B450 ((CameraTargetBoxView *)gCameraTargets)
extern s32 gBossType;
extern s32 zoom_dir;
extern s32 camhit_edge;
extern s32 ignore_cam_limit;
extern f32 cam_spd;
extern s32 lock_zoom_in;
extern s32 cam_screen_min_y;
extern s32 cam_screen_max_y;
extern s32 cam_screen_max_x;
extern s32 cam_screen_min_x;
extern f32 cam_max_rad;
extern f32 cam_min_rad;
extern s32 gCameraTargetCount;
extern s32 gCurWorldIdx;
extern s32 gCamTargetItemIdx;
f32 get_cam_dist(s32 idx) {
    Camera *obj;
    CameraTargetBoxView *box;
    s32 i;
    f32 result;
    f32 zoomOut;
    f32 scale;
    f32 zoomIn;
    f32 sx, sz;
    f32 z1, z0;
    f32 minX, maxX;
    f32 minZ, maxZ;
    f32 x;
    f32 hi;
    f32 lo;
    f32 ofs;
    s32 locked;

    obj = &gCameras[idx];
    ofs = (gBossType >= 0) ? 0.3 : 0.0;
    hi = 0.55 + ofs;
    if (gCamTargetItemIdx >= 0) {
        hi += 0.3;
    }
    lo = 0.6 + ofs;
    if (gCamTargetItemIdx >= 0) {
        lo += 0.3;
    }
    if (gCurWorldIdx < 0 || gCameraTargetCount == 0) {
        return 0.0f;
    }
    if (gCameraTargetCount == 1) {
        cam_spd = 0.55f;
        return cam_min_rad;
    }
    minX = minZ = 10000000.0f;
    maxX = maxZ = -10000000.0f;
    result = obj->radius;
    box = gCameraTargets_8002B450;
    for (i = 0; i < 15; i++, box++) {
        if (box->state > 0) {
            x = box->scrnHX;
            z1 = box->scrnHY;
            z0 = box->scrnFY;
            if (x < minX) {
                minX = x;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (z0 < minZ) {
                minZ = z0;
            }
            if (z1 > maxZ) {
                maxZ = z1;
            }
        }
    }
    sx = (maxX - minX) / (f32)((cam_screen_max_x - 30) - (cam_screen_min_x + 30));
    sz = (maxZ - minZ) / (f32)((cam_screen_max_y - 20) - (cam_screen_min_y + 40));
    scale = sx;
    if (sz > sx) {
        scale = sz;
    }
    if (scale < 0.4) {
        zoomIn = 0.93f;
    } else if (scale >= 0.5 + ofs) {
        zoomIn = 0.98f;
    } else {
        zoomIn = 5.0f;
        zoomIn = 0.93 + (0.5 + ofs - scale) / zoomIn;
    }
    if (scale > 0.8) {
        zoomOut = ignore_cam_limit ? 3.0 : 1.07;
    } else if (scale <= 0.6 + ofs) {
        zoomOut = 1.02f;
    } else {
        zoomOut = 4.0f;
        zoomOut = 1.07 - (scale - (0.6 + ofs)) / zoomOut;
    }
    cam_spd = scale;
    if (ignore_cam_limit && zoom_dir >= 0) {
        camhit_edge = 0;
    }
    locked = camhit_edge;
    if (locked && zoom_dir < 0) {
        zoom_dir = 0;
    } else if (zoom_dir != 0) {
        if ((zoom_dir < 0 && scale >= 0.55 + ofs) || (zoom_dir > 0 && scale <= hi)) {
            zoom_dir = 0;
        } else if (zoom_dir > 0) {
            result = obj->radius * zoomOut;
        } else {
            result = obj->radius * zoomIn;
        }
    } else {
        if (scale < 0.5 + ofs && !locked) {
            zoom_dir = -1;
            result = obj->radius * zoomIn;
        }
        if (scale > lo || (lock_zoom_in == 0 && ((gCamTargetItemIdx < 0 && obj->radius < cam_max_rad) || (gCamTargetItemIdx >= 0 && obj->radius < 80.0)))) {
            zoom_dir = 1;
            result = obj->radius * zoomOut;
        }
    }
    if (result < cam_min_rad) {
        return cam_min_rad;
    }
    if (gCamTargetItemIdx < 0) {
        if (result > cam_max_rad && !ignore_cam_limit) {
            return result - 0.1 * (result - cam_max_rad);
        }
        return result;
    }
    if (result > 80.0) {
        return obj->radius + 0.05 * (80.0 - obj->radius);
    }
    return result;
}
#pragma pop

/* ===== auto/text_8002B828.c ===== */
#pragma push
typedef struct CameraView_8002B828 {
    u8 pad0[0x64];
    f32 wpos_x, wpos_y, wpos_z;
    u8 pad70[0x38];
    f32 yaw;
    u8 padAC[0x18];
    f32 radius;
    u8 padC8[0x24];
    s32 c_mode;
    u8 padF0[0x3C];
    f32 attn_x, attn_y, attn_z;
    u8 pad138[0x28];
    f32 attn_dest_y;
    u8 pad164[0x28];
} CameraView_8002B828;

typedef struct CameraTargetView_8002B828 {
    s32 state;
    f32* obj;
    u8 pad8[0x20];
    f32 adj_scrnHX, adj_scrnHY;
    u8 pad30[4];
    f32 adj_scrnFY;
    u8 pad38[0];
} CameraTargetView_8002B828;

typedef struct CameraStateView_8002B828 {
    u8 pad0[0x34];
    f32 recorder_wpos_x, recorder_wpos_y, recorder_wpos_z;
    u8 pad40[0x88];
    CameraView_8002B828 cams[6];
    CameraTargetView_8002B828 ents[15];
} CameraStateView_8002B828;

extern f32 sin(f32);
extern f32 cos(f32);

static inline void decay_8002B828(f32* x, f32 step) {
    if (*x > 0.0) {
        if ((*x -= step) <= 0.0) *x = 0.0f;
    } else if (*x < 0.0) {
        if ((*x += step) >= 0.0) *x = 0.0f;
    }
    if (fabsf_inline(*x) < step) *x = 0.0f;
}

static inline f32 wrap_8002B828(f64 a) {
    if (a > 3.141592654) a -= 6.283185308;
    else if (a <= -3.141592654) a = 6.283185308 + a;
    return a;
}

static inline void wrapp_8002B828(f32* a) {
    *a = *a > 3.141592654 ? *a - 6.283185308 : (*a <= -3.141592654 ? 6.283185308 + *a : *a);
}

static inline void push_8002B828(f32 ang, f32* v, f32* ox, f32* oy) {
    f32 s;

    s = sin(ang);
    *ox += s * fabsf_inline(*v);
    s = cos(ang);
    *oy += s * fabsf_inline(*v);
}

extern s32 gBossType;
extern s32 supervisor_trans2, supervisor_trans1, SupervisorTimer, SupervisorMode;
extern f32 VertOffset, HorzOffset, cam_spd;
extern s32 lock_zoom_in, camreset_mode, closest_trans2, closest_trans1;
extern f32 cam_max_rad;
extern s32 cur_cam_idx, gCameraTargetCount;
#define gCurLevel_8002B828 (*(u8 * *)&gCurLevel)
extern f32 sin(f32);
extern f32 cos(f32);
extern f32 someone_will_be_off_screen(s32, f32*);

/* sets the distance of a point from (cx, cy, cz) to k times the normalised offset */
static inline void setDist_8002B828(f32* x, f32* y, f32* z, f32 cx, f32 cy, f32 cz, f32 k) {
    f32 v[3];

    v[0] = *x - cx;
    v[1] = *y - cy;
    v[2] = *z - cz;
    SlowNormalVector(v);
    *x = v[0] * k + cx;
    *y = v[1] * k + cy;
    *z = v[2] * k + cz;
}



/* CameraStateView_8002B828 is a view of the gCameraState block (see the cameradata.h comment above). */
#define gCameraState_8002B828 (*(CameraStateView_8002B828 *)gCameraStateRaw)


void StandardCamera_8002B828(s32 arg0) {
    CameraStateView_8002B828 *mgr = &gCameraState_8002B828;
    CameraView_8002B828* c = (CameraView_8002B828 *)((u8 *)mgr + 0xC8) + arg0;
    s32 prev = SupervisorMode;
    s32 h;
    s32 w;
    f32 tx;
    f32 ox;
    f32 oy;
    f32 oz;
    f32 dx;
    f32 dy;
    f32 maxX;
    f32 minX;
    f32 tz;
    f32 ang1;
    f32 ang2;
    f32 ty;
    f32 maxY;
    f32 minY;
    f32 pos[3];
    f32 tgt[3];

    h = (minX = 1000.0f, maxX = -1000.0f, dx = 0.0f, (0, minY = 1000.0f), maxY = -1000.0f, dy = 0.0f, MBScreenHeight());
    w = MBScreenWidth();
    if (gCurLevel_8002B828 != 0) {
        u8* p = *(u8**)(gCurLevel_8002B828 + 0x60);
        if (arg0 == 0 && cur_cam_idx == 0 && c->c_mode == 3) {
            if (gBossType >= 0) { (void)w; } else if (gBossType == 0x22) { } else {
                ox = 0.0f;
                oy = 0.0f;
                oz = 0.0f;
                if (0.0 != HorzOffset || 0.0 != VertOffset) {
                    SupervisorMode = 1;
                    SupervisorTimer += (s32)gFrameTicks;
                } else {
                    SupervisorMode = 0;
                    SupervisorTimer = 0;
                    cam_max_rad = *(f32*)(p + 0x30);
                }
                if (gCameraTargetCount > 0) {
                    CameraTargetView_8002B828* e;
                    s32 i;
                    for (e = mgr->ents, i = 0; i < 15; i++, e++) {
                        if (e->state != 0) {
                            if (minX > e->adj_scrnHX) minX = e->adj_scrnHX;
                            if (maxX < e->adj_scrnHX) maxX = e->adj_scrnHX;
                            if (maxY < e->adj_scrnHY) maxY = e->adj_scrnHY;
                            if (minY > e->adj_scrnFY) minY = e->adj_scrnFY;
                        }
                    }
                    if (gCameraTargetCount == 1) minY = maxY;
                    dx = (f32)(0.5 * (minX + maxX)) - (f32)(w / 2);
                    dy = (f32)(0.5 * (maxY + minY)) - (f32)(h - (h - 0x40) / 2);
                }
                if (gCameraTargetCount < 1 || c->radius <= *(f32*)(p + 0x30) || (camreset_mode == 0 && lock_zoom_in != 0 && SupervisorMode == 0) || cam_spd < 0.6) {
                    if (dx >= 6.0) {
                        decay_8002B828(&HorzOffset, 0.02f);
                    }
                    if (dy >= 6.0) {
                        decay_8002B828(&VertOffset, 0.02f);
                    }
                } else {
                    if ((fabsf_inline(dx) >= 16.0 && 0.0 == HorzOffset) || (fabsf_inline(dx) >= 6.0 && 0.0 != HorzOffset)) {
                        if (dx >= 0.0) HorzOffset += 0.02;
                        else HorzOffset -= 0.02;
                    } else if (fabsf_inline(dx) < 4.0) {
                        decay_8002B828(&HorzOffset, 0.01f);
                    }
                    if ((fabsf_inline(dy) >= 16.0 && 0.0 == VertOffset) || (fabsf_inline(dy) >= 6.0 && 0.0 != VertOffset)) {
                        if (dy >= 0.0) VertOffset -= 0.02;
                        else VertOffset += 0.02;
                    } else if (fabsf_inline(dy) < 4.0) {
                        decay_8002B828(&VertOffset, 0.01f);
                    }
                }
                if (0.0 != HorzOffset) {
                    f32 a = c->yaw;
                    f64 d;
                    if (HorzOffset > 0.0) a -= 1.570796327;
                    else a += 1.570796327;
                    d = a;
                    if (d > 3.141592654) d -= 6.283185308;
                    else if (d <= -3.141592654) d = 6.283185308 + d;
                    a = d;
                    ang1 = a;
                    push_8002B828(ang1, &HorzOffset, &ox, &oy);
                    SupervisorMode = 1;
                }
                if (0.0 != VertOffset) {
                    f32 a = c->yaw;
                    f64 d;
                    if (!(VertOffset > 0.0)) a += 3.141592654;
                    d = a;
                    if (d > 3.141592654) d -= 6.283185308;
                    else if (d <= -3.141592654) d = 6.283185308 + d;
                    a = d;
                    ang2 = a;
                    push_8002B828(ang2, &VertOffset, &ox, &oy);
                    SupervisorMode = 1;
                }
                if (0.0 == HorzOffset && 0.0 == VertOffset) {
                    SupervisorMode = 0;
                    SupervisorTimer = 0;
                } else {
                    f32 lo = 10000000.0f, hi = -10000000.0f;
                    CameraTargetView_8002B828* e;
                    s32 i;
                    f32* py;
                    f32* pz;
                    for (e = mgr->ents, i = 0; i < 15; i++, e++) {
                        if (e->state > 0) {
                            f32 z = e->obj[0x44 / 4];
                            if (z < lo) lo = z;
                            if (z > hi) hi = z;
                        }
                    }
                    py = &mgr->recorder_wpos_y;
                    pz = &mgr->recorder_wpos_z;
                    mgr->recorder_wpos_x = ox + c->wpos_x;
                    *py = oz + c->wpos_y;
                    *pz = oy + c->wpos_z;
                    tx = ox + c->attn_x;
                    ty = 0.5 * (hi + lo);
                    tz = oy + c->attn_z;
                    c->attn_y = ty;
                    c->attn_dest_y = ty;
                    setDist_8002B828(&mgr->recorder_wpos_x, py, pz, tx, ty, tz, c->radius);
                }
                if (SupervisorMode != 0) {
                    f32 a = someone_will_be_off_screen(arg0, &c->wpos_x);
                    if (a < someone_will_be_off_screen(arg0, &mgr->recorder_wpos_x)) {
                        SupervisorMode = 0;
                        SupervisorTimer = 0;
                        HorzOffset = 0.0f;
                        VertOffset = 0.0f;
                        mgr->recorder_wpos_x = c->wpos_x;
                        mgr->recorder_wpos_y = c->wpos_y;
                        mgr->recorder_wpos_z = c->wpos_z;
                    } else {
                        c->wpos_x = mgr->recorder_wpos_x;
                        c->wpos_y = mgr->recorder_wpos_y;
                        c->wpos_z = mgr->recorder_wpos_z;
                        c->attn_x += ox;
                        c->attn_y += oz;
                        c->attn_z += oy;
                    }
                }
                if (prev == 0 && SupervisorMode == 1) {
                    supervisor_trans1 = closest_trans1;
                    supervisor_trans2 = closest_trans2;
                }
            }
        }
    }
}
#pragma pop

/* ===== auto/text_8002C180.c ===== */
#pragma push

typedef struct CameraTargetView_8002C180 {
    /* 0x00 */ s32 state;
    /* 0x04 */ u8 *obj;
    /* 0x08 */ u8 _pad08[0x30];
} CameraTargetView_8002C180;



#define gCameraState_8002C180 (*(CameraStateView_8002C180 *)gCameraStateRaw)
typedef struct CameraView_8002C180 {
    /* 0x000 */ u8 _pad00[4];
    /* 0x004 */ f32 mtx[3][4];
    /* 0x034 */ f32 mat_pos_x;
    /* 0x038 */ f32 mat_pos_y;
    /* 0x03C */ f32 mat_pos_z;
    /* 0x040 */ u8 _pad40[0x14C];
} CameraView_8002C180;

typedef struct CameraStateView_8002C180 {
    /* 0x000 */ u8 _pad00[0xC8];
    /* 0x0C8 */ CameraView_8002C180 views[6];
    /* 0xA10 */ CameraTargetView_8002C180 entries[15];
} CameraStateView_8002C180;


#pragma opt_propagation on
f32 someone_will_be_off_screen(s32 arg0, f32 *pos) {
    s32 h;
    s32 w;
    CameraStateView_8002C180 *mgr = &gCameraState_8002C180;
    CameraTargetView_8002C180 *ent;
    s32 i;
    f32 oldX;
    f32 oldY;
    f32 oldZ;
    f32 minX;
    f32 maxX;
    f32 maxY;
    f32 minY;
    f32 x;
    f32 y;
    f32 cx;
    f32 cy;
    f32 mx;
    f32 my;
    f32 sx;
    f32 sy;
    s32 hw;
    s32 hh;
    f32 rect[3];
    s16 sc0[2];
    s16 sc1[2];

    minX = 1000.0f;
    maxX = -1000.0f;
    minY = minX;
    maxY = maxX;
    h = MBScreenHeight();
    w = MBScreenWidth();
    oldX = mgr->views[arg0].mat_pos_x;
    oldY = mgr->views[arg0].mat_pos_y;
    oldZ = mgr->views[arg0].mat_pos_z;
    mgr->views[arg0].mat_pos_x = pos[0];
    mgr->views[arg0].mat_pos_y = pos[1];
    mgr->views[arg0].mat_pos_z = pos[2];
    for (i = 0, ent = mgr->entries; i < 15; i++, ent++) {
        if (ent->state != 0) {
            MBWindowProject((f32 *)(ent->obj + 0x40), &((CameraStateView *)gCameraStateRaw)->cameras[arg0].mat[0][0], 0, sc0);
            x = sc0[0];
            y = sc0[1];
            if (x < minX) {
                minX = x;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (y < minY) {
                minY = y;
            }
            if (y > maxY) {
                maxY = y;
            }
            MBWindowProject((f32 *)(ent->obj + 0x30), &((CameraStateView *)gCameraStateRaw)->cameras[arg0].mat[0][0], 0, sc1);
            x = sc1[0];
            y = sc1[1];
            if (x < minX) {
                minX = x;
            }
            if (x > maxX) {
                maxX = x;
            }
            if (y < minY) {
                minY = y;
            }
            if (y > maxY) {
                maxY = y;
            }
        }
    }
    hw = w / 2;
    hh = (h - 0x40) / 2;
    cx = hw;
    cy = h - hh;
    mx = fabsf_inline(minX - cx);
    if (mx < fabsf_inline(maxX - cx)) {
        mx = fabsf_inline(maxX - cx);
    }
    sx = mx / hw;
    my = fabsf_inline(minY - cy);
    if (my < fabsf_inline(maxY - cy)) {
        my = fabsf_inline(maxY - cy);
    }
    sy = my / hh;
    if (sx < sy) {
        sx = sy;
    }
    mgr->views[arg0].mat_pos_x = oldX;
    mgr->views[arg0].mat_pos_y = oldY;
    mgr->views[arg0].mat_pos_z = oldZ;
    return sx;
}
#pragma pop

/* ===== auto/text_8002C49C.c ===== */
#pragma push

typedef struct CameraTargetView_8002C49C {
    /* 0x00 */ s32 state;
    /* 0x04 */ u32 obj;
    /* 0x08 */ f32 pos_x;
    /* 0x0C */ f32 pos_y;
    /* 0x10 */ f32 pos_z;
    /* 0x14 */ u8 _pad14[0x24];
} CameraTargetView_8002C49C;

#define gCameraTargets_8002C49C ((CameraTargetView_8002C49C *)gCameraTargets)
extern s32 gCameraTargetCount;
void recalc_lookat(s32, s32);

void del_target(u32 arg0) {
    CameraTargetView_8002C49C *p;
    s32 i;
    s32 found = 0;

    if (gCameraTargetCount != 0) {
        for (i = 0, p = gCameraTargets_8002C49C; i < 15; i++, p++) {
            if (p->state != 0 && arg0 == p->obj) {
                p->state = 0;
                found = 1;
                p->obj = 0;
                p->pos_x = 0.0f;
                p->pos_y = 0.0f;
                p->pos_z = 0.0f;
                gCameraTargetCount--;
                break;
            }
        }
        if (found) {
            recalc_lookat(0, 0);
        }
    }
}
#pragma pop

/* ===== auto/text_8002C53C.c ===== */
#pragma push


typedef struct CameraStateView_8002C53C {
    /* 0x000 */ u8 _pad00[0xA10];
    /* 0xA10 */ CameraTargetView_8002C49C targets[15];
} CameraStateView_8002C53C;

#define gCameraState_8002C53C (*(CameraStateView_8002C53C *)gCameraStateRaw)
extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
void recalc_lookat(s32, s32);

void add_target(u32 arg0) {
    CameraStateView_8002C53C *base = &gCameraState_8002C53C;
    CameraTargetView_8002C49C *p;
    s32 i;
    s32 found = 0;

    if (gCameraTargetCount < 15) {
        if (gCameraTargetCount == 0) {
            f32 zero = 0.0f;
            for (i = 0, p = base->targets; i < 15; i++, p++) {
                p->state = 0;
                p->obj = 0;
                p->pos_x = zero;
                p->pos_y = zero;
                p->pos_z = zero;
            }
            gCameraTargetCount = 0;
        }
        for (i = 0, p = base->targets; i < 15; i++, p++) {
            if (arg0 == p->obj) {
                return;
            }
        }
        for (i = 0, p = base->targets; i < 15; i++, p++) {
            if (p->state == 0) {
                p->state = 1;
                found = 1;
                p->obj = arg0;
                gCameraTargetCount++;
                break;
            }
        }
        if (found) {
            gCameraTargetPositionCount = 0;
            gCameraTargetMode = 3;
            recalc_lookat(0, gCameraTargetCount == 1);
        }
    }
}
#pragma pop

/* ===== auto/text_8002C640.c ===== */
#pragma push
/* Functions from 0x8002C640 to 0x8002C680, found by decomp-toolkit. */
#include "common.h"

typedef struct CameraTargetView_8002C640 {
    /* 0x00 */ s32 state;
    /* 0x04 */ s32 obj;
    /* 0x08 */ f32 pos_x;
    /* 0x0C */ f32 pos_y;
    /* 0x10 */ f32 pos_z;
    /* 0x14 */ u8 _pad14[0x24];
} CameraTargetView_8002C640;

#define gCameraTargets_8002C640 ((CameraTargetView_8002C640 *)gCameraTargets)
extern s32 gCameraTargetCount;

void init_targets(void) {
    CameraTargetView_8002C640 *p;
    s32 i;

    for (i = 0, p = gCameraTargets_8002C640; i < 15; i++, p++) {
        p->state = 0;
        p->obj = 0;
        p->pos_x = 0.0f;
        p->pos_y = 0.0f;
        p->pos_z = 0.0f;
    }
    gCameraTargetCount = 0;
}
#pragma pop

/* ===== auto/text_8002C680.c ===== */
#pragma push


extern s32 lock_transmitter;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;

static inline f32 sqrtf_8002C680(f32 x) {
    volatile f32 y;
    if (x > 0.0f) {
        f64 guess = __frsqrte((f64)x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        guess = 0.5 * guess * (3.0 - guess * guess * x);
        y = (f32)(x * guess);
        x = y;
    }
    return x;
}

void recalc_lookat(s32 idx, s32 flag) {
    Camera *cam = &gCameras[idx];
    f32 d[3];
    f32 v[3];
    f32 dx, dy, dz;

    if (cam->a_mode == 0 || cam->a_mode == 1 || cam->a_mode == 4) {
        return;
    }
    get_attn_pos_8002C9A8(idx, v);
    if (flag) {
        cam->attn[0] = v[0];
        cam->attn[1] = v[1];
        cam->attn[2] = v[2];
        cam->delta[0] = 0.0f;
        cam->delta[1] = 0.0f;
        cam->delta[2] = 0.0f;
        gCameraTargetPositionCount = 0;
        gCameraTargetMode = 2;
        lock_transmitter = -1;
    }
    dx = cam->wpos[0] - v[0];
    dy = cam->wpos[1] - v[1];
    dz = cam->wpos[2] - v[2];
    if (flag) {
        dx = dx * dx + dy * dy + dz * dz;
        dx = sqrtf_8002C680(dx);
        cam->radius = dx;
    }
}
#pragma pop

/* ===== auto/text_8002C7CC.c ===== */
#pragma push
f32 atan2(f32, f32);





static inline f32 quadrant_xz(f32 angle, f32 dx, f32 dz) {
    if (dz >= 0.0) {
        if (dx >= 0.0) {
            return angle;
        }
        return -angle;
    }
    if (dx >= 0.0) {
        return 3.141592654 - angle;
    }
    return 3.141592654 + angle;
}

static inline f32 nonzero_inline(f32 z) {
    if (z <= 0.001) {
        z = 0.001f;
    }
    return z;
}

static inline f32 angle_xz(f32 dx, f32 dz) {
    f32 z;
    f32 angle;

    z = fabsf_inline(dz);
    if (z <= 0.001) {
        z = 0.001f;
    }
    angle = atan2(fabsf_inline(dx), z);
    return quadrant_xz(angle, dx, dz);
}

static inline f32 angle_points(f32 *a, f32 *b) {
    f32 dz;
    f32 dx;
    f32 z;
    f32 t;
    f32 angle;

    dz = a[2] - b[2];
    dx = a[0] - b[0];
    t = fabsf_inline(dz);
    z = t;
    if (t <= 0.001) {
        z = 0.001f;
    }
    angle = atan2(fabsf_inline(dx), z);
    return quadrant_xz(angle, dx, dz);
}


f32 atan2(f32, f32);




static inline f32 dummy_unused_placeholder(void);
#pragma opt_propagation off
f32 get_yaw(f32 *to, f32 *from) {
    f32 dx = to[0] - from[0];
    f32 dz = to[2] - from[2];
    f32 adz;
    f32 adx;
    f32 atanX;
    f32 angle;
    u8 tail[16];
    union {
        f32 f;
        u32 i;
    } uz, ux;
    u8 unused[24];

    uz.f = dz;
    uz.i &= 0x7FFFFFFF;
    adz = uz.f;
    atanX = adz;
    if (adz <= 0.001) {
        atanX = 0.001f;
    }
    ux.f = dx;
    ux.i &= 0x7FFFFFFF;
    adx = ux.f;
    angle = atan2(adx, atanX);
    if (dz >= 0.0) {
        if (dx >= 0.0) {
            angle = angle;
            goto yaw_done;
        } else {
            angle = -angle;
            goto yaw_done;
        }
    } else if (dx >= 0.0) {
        angle = 3.141592654 - angle;
    } else {
        angle = 3.141592654 + angle;
    }
yaw_done:
    return FixAngle(angle);
}
#pragma opt_propagation reset
#pragma pop

/* ===== auto/text_8002C8A8.c ===== */
#pragma push




f32 atan2(f32, f32);

static inline f32 atan2f(f32 y, f32 x) {
    return atan2(y, x);
}
f32 get_pitch(f32 *a, f32 *b) {
    f32 d[3];
    volatile f32 y;
    f32 len;
    f32 x;

    d[0] = a[0] - b[0];
    d[1] = a[1] - b[1];
    d[2] = a[2] - b[2];

    if ((len = d[0] * d[0] + d[2] * d[2]) > 0.0f) {
        f64 guess = __frsqrte((f64)len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        guess = 0.5 * guess * (3.0 - guess * guess * len);
        y = (f32)(len * guess);
        len = y;
    }

    x = len;
    if (len <= 0.001) {
        x = 0.001f;
    }
    len = atan2f(fabsf_inline(d[1]), x);
    if (d[1] >= 0.0) {
        len = -len;
    }
    return FixAngle(len);
}
#pragma pop

/* ===== auto/text_8002C9A8.c ===== */
#pragma push

typedef struct {
    u8 _pad00[0x40];
    f32 attn_pos[3];
} ObjGrpView_8002C9A8;

typedef struct {
    /* 0x000 */ u8 _pad00[0xA4];
    /* 0x0A4 */ f32 pitch;
    /* 0x0A8 */ f32 yaw;
    /* 0x0AC */ u8 _padAC[0x2C];
    /* 0x0D8 */ s32 unvib;
    /* 0x0DC */ u8 _padDC[0x10];
    /* 0x0EC */ s32 c_mode;
    /* 0x0F0 */ u8 _padF0[8];
    /* 0x0F8 */ s32 a_mode;
    /* 0x0FC */ u8 _padFC[0x18];
    /* 0x114 */ s32 cn;
    /* 0x118 */ ObjGrpView_8002C9A8 *attnobj;
    /* 0x11C */ u8 _pad11C[0x10];
    /* 0x12C */ f32 attn[3];
    /* 0x138 */ u8 _pad138[4];
    /* 0x13C */ f32 old_attn[3];
    /* 0x148 */ u8 _pad148[0x14];
    /* 0x15C */ f32 attn_dest[3];
    /* 0x168 */ u8 _pad168[4];
    /* 0x16C */ f32 attn_dest_no_offset[3];
    /* 0x178 */ u8 _pad178[0x14];
} CameraView_8002C9A8;

typedef struct {
    s32 state;
    ObjGrpView_8002C9A8 *obj;
    u8 _pad08[0x30];
} CameraTargetView_8002C9A8;

typedef struct {
    /* 0x000 */ u8 _pad00[0xB0];
    /* 0x0B0 */ f32 attn_max[3];
    /* 0x0BC */ f32 attn_min[3];
    /* 0x0C8 */ CameraView_8002C9A8 cams[6];
    /* 0xA10 */ CameraTargetView_8002C9A8 ents[15];
} CameraStateView_8002C9A8;

typedef struct {
    u8 _pad00[2];
    s16 active;
    f32 pos[3];
    u8 _pad10[0x18];
} TransmitterView_8002C9A8;

typedef struct {
    u8 _pad00[0x30];
    f32 mat_pos[3];
} MBNodeView_8002C9A8;

typedef struct {
    u8 _pad00[0x28];
    MBNodeView_8002C9A8 *nodeptr;
} WorldObjView_8002C9A8;

typedef struct {
    u8 _pad00[0xDC];
    WorldObjView_8002C9A8 *trigger_target;
    u8 _padE0[0x10];
} ItemView_8002C9A8;

f32 cos(f32);
f32 sin(f32);
#define gCameraState_8002C9A8 (*(CameraStateView_8002C9A8 *)gCameraStateRaw)
#define sTriggerCameras_8002C9A8 ((TransmitterView_8002C9A8 *)sTriggerCameras)
extern s32 camhit_edge_skip;
extern s32 camhit_edge;
extern s32 lock_zoom_in;
extern s32 gNumTransmitters;
extern s32 gGameMode;
extern s32 level_intro_state;
#define lbl_80344824_8002C9A8 (*(void * *)&active_player_mask)
extern s32 gCurWorldIdx;
#define lbl_80344950_8002C9A8 (*(ItemView_8002C9A8 * *)&sItems)
extern s32 gCamTargetItemIdx;

static inline f32 CamSin_8002C9A8(f32 a) {
    return cos(a);
}

static inline f32 CamCos_8002C9A8(f32 a) {
    return sin(a);
}

static inline void CopyVec_8002C9A8(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}


#pragma push
void get_attn_pos_8002C9A8(s32 arg0, f32 *out)
{
  CameraStateView_8002C9A8 *mgr = &gCameraState_8002C9A8;
  CameraView_8002C9A8 *cam = (CameraView_8002C9A8 *)((u8 *)mgr + 0xC8) + arg0;
  CameraTargetView_8002C9A8 *ent;
  s32 i;
  s32 mode;
  f32 minX;
  f32 maxX;
  f32 minZ;
  f32 maxZ;
  f32 x;
  f32 y;
  f32 z;
  f32 minY;
  f32 maxY;
  f32 saveX;
  f32 saveY;
  f32 saveZ;
  f32 dx;
  f32 dy;
  f32 dz;
  u8 unused[0x50];

  CopyVec_8002C9A8(cam->old_attn, cam->attn);
  mode = cam->a_mode;
  if (gCurWorldIdx < 0)
  {
    if (mode != 1)
    {
      cam->attn[0] = 0.0f;
      cam->attn[1] = 0.0f;
      cam->attn[2] = 0.0f;
      CopyVec_8002C9A8(out, cam->attn);
    }
    CopyVec_8002C9A8(cam->attn_dest, out);
    CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
    return;
  }
  if ((mode == 1) || ((gGameMode & 0x4000) && (lbl_80344824_8002C9A8 == ((void *) 0))))
  {
    CopyVec_8002C9A8(out, cam->attn);
    CopyVec_8002C9A8(cam->attn_dest, out);
    CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
    return;
  }
  if ((mode == 3) || (((u32) (mode - 5)) <= 4))
  {
    if (cam->attnobj != ((void *) 0))
    {
      out[0] = cam->attnobj->attn_pos[0];
      out[1] = cam->attnobj->attn_pos[1];
      out[2] = cam->attnobj->attn_pos[2];
    }
    else
    {
      CopyVec_8002C9A8(out, cam->attn);
    }
    CopyVec_8002C9A8(cam->attn_dest, out);
    CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
    return;
  }
  if (mode == 10)
  {
    if (sTriggerCameras_8002C9A8[cam->cn].active != 0)
    {
      out[0] = sTriggerCameras_8002C9A8[cam->cn].pos[0];
      out[1] = sTriggerCameras_8002C9A8[cam->cn].pos[1];
      out[2] = sTriggerCameras_8002C9A8[cam->cn].pos[2];
    }
    else
    {
      CopyVec_8002C9A8(out, cam->attn);
    }
    CopyVec_8002C9A8(cam->attn_dest, out);
    CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
    return;
  }
  if (lock_zoom_in == 0)
  {
    cam->unvib = 0;
  }
  if ((cam->unvib >= 180) && (gCamTargetItemIdx >= 0))
  {
    out[0] = lbl_80344950_8002C9A8[gCamTargetItemIdx].trigger_target->nodeptr->mat_pos[0];
    out[1] = lbl_80344950_8002C9A8[gCamTargetItemIdx].trigger_target->nodeptr->mat_pos[1];
    out[2] = lbl_80344950_8002C9A8[gCamTargetItemIdx].trigger_target->nodeptr->mat_pos[2];
    CopyVec_8002C9A8(cam->attn_dest, out);
    CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
    return;
  }
  minX = (minY = (minZ = 10000000.0f));
  maxX = (maxY = (maxZ = -10000000.0f));
  for (i = 0, ent = mgr->ents; i < 15; i++, ent++)
  {
    if (ent->state > 0)
    {
      x = ent->obj->attn_pos[0];
      y = ent->obj->attn_pos[1];
      z = ent->obj->attn_pos[2];
      if (x < minX)
      {
        minX = x;
      }
      if (x > maxX)
      {
        maxX = x;
      }
      if (y < minY)
      {
        minY = y;
      }
      if (y > maxY)
      {
        maxY = y;
      }
      if (z < minZ)
      {
        minZ = z;
      }
      if (z > maxZ)
      {
        maxZ = z;
      }
    }
  }

  out[0] = 0.5 * (minX + maxX);
  out[1] = 0.5 * (minY + maxY);
  out[2] = 0.5 * (minZ + maxZ);
  CopyVec_8002C9A8(cam->attn_dest_no_offset, out);
  if (cam->c_mode == 3)
  {
    if (gNumTransmitters == 0)
    {
      out[2] += 0.5 * ((0.5 * (maxZ - minZ)) * cos(cam->pitch));
    }
    else
    {
      out[0] += (((f32) (0.75 * (0.5 * (maxX - minX)))) * CamSin_8002C9A8(cam->pitch)) * CamCos_8002C9A8(cam->yaw);
      out[2] += (((f32) (0.75 * (0.5 * (maxZ - minZ)))) * CamSin_8002C9A8(cam->pitch)) * CamSin_8002C9A8(cam->yaw);
    }
  }
  CopyVec_8002C9A8(cam->attn_dest, out);
  saveX = out[0];
  saveY = out[1];
  saveZ = out[2];
  camhit_edge = 0;
  if ((level_intro_state == 0) && (camhit_edge_skip < 2))
  {
    for (i = 0; i < 3; i++)
    {
      if (out[i] < ((f32 *)&mgr->attn_min)[i])
      {
        out[i] = ((f32 *)&mgr->attn_min)[i];
        camhit_edge = 1;
      }
      else if (out[i] > ((f32 *)&mgr->attn_max)[i])
      {
        out[i] = ((f32 *)&mgr->attn_max)[i];
        camhit_edge = 1;
      }
    }
  }
  if (camhit_edge_skip != 0)
  {
    dx = saveX - out[0];
    dy = saveY - out[1];
    dz = saveZ - out[2];
    if (((0.0f == dx) && (0.0f == dy)) && (0.0f == dz))
    {
      camhit_edge_skip = 0;
    }
    else
    {
      out[0] = saveX;
      out[1] = saveY;
      out[2] = saveZ;
    }
  }
  cam->unvib += (s32)gFrameTicks;
}
#pragma pop
#pragma pop

/* ===== auto/text_8002CF78.c ===== */
#pragma push
/* auto/text_8002CF78.c: InitCamera from sabishii-bit's draft of InitCamera (game/world/camera.c): their file with the other functions removed, names mapped to this project's symbols. */

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

typedef struct Vec3_8002CF78 {
    f32 x;
    f32 y;
    f32 z;
} Vec3_8002CF78;

/* Address-taken workspace used by camera_mode_level.  Keeping both camera
 * matrices in one object reproduces the retail function's 0x198-byte frame. */
typedef struct CameraLevelScratch_8002CF78 {
    u8 _pad00[0x0C];
    Vec3_8002CF78 overheadDirection;        /* stack +0x18 */
    Vec3_8002CF78 overheadPosition;         /* stack +0x24 */
    Vec3_8002CF78 overheadAttention;        /* stack +0x30 */
    u8 _pad30[8];
    Vec3_8002CF78 transmitterDirection;     /* stack +0x44 */
    Vec3_8002CF78 transmitterPosition;      /* stack +0x50 */
    Vec3_8002CF78 transmitterAttention;     /* stack +0x5C */
    u8 _pad5C[8];
    volatile f32 transmitterRoot;  /* stack +0x70 */
    u8 _pad68[8];
    Vec3_8002CF78 levelDirection;           /* stack +0x7C */
    Vec3_8002CF78 levelPosition;            /* stack +0x88 */
    Vec3_8002CF78 levelAttention;           /* stack +0x94 */
    f32 normalizeLevel[3];         /* stack +0xA0 */
    u8 _padA0[0x14];
    f32 transmitterMatrix[16];     /* stack +0xC0 */
    u8 _padF4[0x0C];
    Vec3_8002CF78 transformed;              /* stack +0x10C */
    u8 _pad10C[0x0C];
    Vec3_8002CF78 offset;                   /* stack +0x124 */
    f32 overheadMatrix[16];        /* stack +0x130 */
    u8 _pad164[8];
} CameraLevelScratch_8002CF78;








#define CLAMP_PROJECTED(field_)                                                \
    do {                                                                       \
        if ((f64)(field_) < -2000.0) {                                        \
            (field_) = -2000.0f;                                               \
        } else if ((f64)(field_) > 2000.0) {                                  \
            (field_) = 2000.0f;                                                \
        }                                                                      \
    } while (0)



#undef CLAMP_PROJECTED

/* These setters are macro-expanded at each state-machine arm.  The retail
 * source did the same, which deliberately leaves duplicated blocks. */
#define CAMERA_SET_TABLE_MODE(cam_)                                           \
    do {                                                                      \
        bossIndex = boss_cam_mode[bossIndex];                                  \
        bossType = 0;                                                         \
        if ((CAM_MODE)bossIndex != (cam_)->c_mode) {                          \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            bossType |= 1;                                                    \
            (cam_)->c_mode = (CAM_MODE)bossIndex;                             \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            bossType |= 2;                                                    \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (bossType != 0) gScriptedCameraState = 0;                          \
        return;                                                               \
    } while (0)

#define CAMERA_SET_GAME_MODE(cam_, targetMode_)                              \
    do {                                                                      \
        changed = 0;                                                          \
        if ((cam_)->c_mode != CAM_GAME) {                                     \
            (cam_)->pc_mode = (cam_)->c_mode;                                 \
            changed |= 1;                                                     \
            (cam_)->c_mode = CAM_GAME;                                        \
        }                                                                     \
        if ((cam_)->a_mode != ATN_TARGET) {                                   \
            (cam_)->pa_mode = (cam_)->a_mode;                                 \
            changed |= 2;                                                     \
            (cam_)->a_mode = ATN_TARGET;                                      \
        }                                                                     \
        if (changed == 0) return;                                             \
        if (gGameMode == MG_ROUND_START) (cam_)->trans_mode = 3;              \
        else if ((cam_)->pc_mode == CAM_OBJEYE) (cam_)->trans_mode = 0;       \
        else (cam_)->trans_mode = 1;                                          \
        gCameraTargetPositionCount = 0;                                       \
        gCameraTargetMode = (targetMode_);                                    \
        lock_transmitter = -1;                                                    \
        gScriptedCameraState = 0;                                             \
        return;                                                               \
    } while (0)


#undef CAMERA_SET_GAME_MODE
#undef CAMERA_SET_TABLE_MODE

/*
 * Run the active camera/attention mode.  The original source kept each
 * mode's scratch vectors separate, which is why the local arrays below are
 * intentionally not shared between the switch arms.
 */
#pragma opt_propagation off

#pragma opt_propagation reset

/* Keep the rendered view in sync with the simulation camera.  CAMERA.OBJ
 * expands this sequence at each early-out and transition arm. */
#define FOLLOW_RENDER(camIndex_, cam_, position_, attention_, direction_)      \
    do {                                                                       \
        (position_).x = (cam_)->wpos[0];                                       \
        (position_).y = (cam_)->wpos[1];                                       \
        (position_).z = (cam_)->wpos[2];                                       \
        (attention_).x = (cam_)->attn[0];                                     \
        (attention_).y = (cam_)->attn[1];                                     \
        (attention_).z = (cam_)->attn[2];                                     \
        StandardCamera_8002B828(camIndex_);                                    \
        DoShake((f32*)&(position_), (f32*)&(attention_));                    \
        (direction_).x = (attention_).x - (position_).x;                       \
        (direction_).y = (attention_).y - (position_).y;                       \
        (direction_).z = (attention_).z - (position_).z;                       \
        LookInDirection((f32*)&(direction_).x, (u32)&(cam_)->mat[0][0]);        \
    } while (0)

#define FOLLOW_NORMALIZE_POSITION(cam_, vector_, radius_)                     \
    do {                                                                       \
        (radius_) = (cam_)->radius;                                            \
        (vector_)[0] = (cam_)->wpos[0] - (cam_)->attn[0];                     \
        (vector_)[1] = (cam_)->wpos[1] - (cam_)->attn[1];                     \
        (vector_)[2] = (cam_)->wpos[2] - (cam_)->attn[2];                     \
        SlowNormalVector((f32*)(vector_));                                     \
        (cam_)->wpos[0] = (cam_)->attn[0] + (vector_)[0] * (radius_);         \
        (cam_)->wpos[1] = (cam_)->attn[1] + (vector_)[1] * (radius_);         \
        (cam_)->wpos[2] = (cam_)->attn[2] + (vector_)[2] * (radius_);         \
    } while (0)

#define backup                   ((Camera*)(state + CAMERA_STATE_CAMERAS_OFF + 5 * CAMERA_STATE_CAMERA_STRIDE))
#define followPositions          ((f32 (*)[3])(state + offsetof(CameraStateData, reticle_pos[0])))


#undef backup
#undef followPositions
#undef FOLLOW_NORMALIZE_POSITION
#undef FOLLOW_RENDER







/* Earlier CAMERA.OBJ form of DiffRate, including the no-transmitter path. */
#pragma opt_lifetimes off

#pragma opt_lifetimes reset




#pragma opt_common_subs off

#pragma opt_common_subs on





/*
 * camera_approach_yaw -- rate-limit the camera's yaw field (cam+0xA8) toward
 * `target`, wrapping through the shortest arc, at up to ~2 degrees per frame
 * step (scaled by the frame delta).  Returns the new yaw; the caller stores
 * it back.  Snaps to the target once within one step.
 */
#pragma opt_propagation off

#pragma opt_propagation reset



#pragma opt_common_subs off

#pragma opt_common_subs on

#pragma opt_common_subs off


#define CAMERA_LATCH_CHANGE()                                              \
    do {                                                                   \
        camreset_mode = 1;                                                  \
        need_camreset = 1;                                                  \
        if (camreset_timer < 60) {                                           \
            camreset_timer = 60;                                             \
        }                                                                  \
        if ((f64)cam_spd < 0.9) {                            \
            camreset_timer = 0;                                              \
        }                                                                  \
    } while (0)

#define CAMERA_SUPERVISOR_ABS(field, value)                                \
    (scratch.field = (value),                                              \
     *(u32*)&scratch.field &= 0x7FFFFFFF, scratch.field)



#undef CAMERA_LATCH_CHANGE
#undef CAMERA_SUPERVISOR_ABS
#pragma opt_common_subs on

/* ------------------------------------------------------------------ */
/* CAMERA.OBJ tail, 0x8002951C..0x8002EFE8 (previously carried by combat.c). */
/* ------------------------------------------------------------------ */

extern plyr_data* gPlyrData[];
extern CameraTarget gCameraTargets[15];
extern f32 gRecorderCameraPosition[3];

extern s32 gCameraTargetCount;
extern s32 gCameraTargetMode;
extern s32 gCameraTargetPositionCount;
extern s32 gClockFrameNumber;
extern f32 gGameTime;
extern f32 gClockTime;
extern s32 InfFrame;
extern s32 sLastVBlankCounter;
extern f32 gClockFrameReciprocal;
extern f32 gClockFrameStep;
extern f32 gClockPreviousTime;
extern s32 sLastTimerCount;
extern u32 sLastFrameTime;
extern s32 sClockAccumulator;
extern u32 gClockElapsedTime;
extern u32 gClockCurrentTime;
extern s32 gClockStepTicks;

extern u32 pbLoad;
extern s32 gGameBusy;
extern s32 options_state;
extern s32 gGameplayPauseTimer;
extern s32 gModalRenderDepth;
extern s32 gGameMode;
extern s32 gNumEnemies;
extern s32 gBossType;

extern ClockInputPair gControllerButtons;
extern ClockInputPair sPreviousFlags;
extern s32 sFlags;
extern s32 sPreviousFlagsLo;
extern Player gPlayers[];

extern s32 pmissile_sfxidx[5];
extern s32 WeapThrowFx[4][5];
extern void* WeapHoldFxTree[4][5];
extern void* FamiliarSpit[5];
extern void* FamiliarTree[4][2];
extern void* EnemyMissileTree[28][3];
extern MissileTreeInfo PlayerMissileTreeInfo[4];
extern void* BallistaTree;
extern void* BossElecTree;
extern void* BossAcidTree;
extern void* FireShieldTree;
extern void* PhoenixTree;
extern void* WingsTree;
extern void* PojoTree;
extern void* BreatheFireTree;
extern void* BreatheAcidTree;
extern void* BreatheElecTree;
extern s32 WeaponStreakTex;
extern MissileInfo PlayerMissileInfo[8];
extern MissileInfo EnemyMissileInfo[28][3];
extern MissileInfo BallistaMissileInfo;
extern MissileInfo BossElecMissileInfo;
extern MissileInfo BossAcidMissileInfo;
extern char EnemyMissileDesc[3][8];
extern MissileDescription PlayerMissileDesc[16];
extern char DmgTypeDesc[5][8];

/* cross-TU references */
void CopyMat4(f32* src, f32* dst);
extern f64 __frsqrte(f64 x);
extern f32 atan2(f32 y, f32 x);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
f32 smallsqrt(f32 value);
f32 NormalVector2D(f32* v);
void MBWindowSetRegion(f32 left, f32 right, f32 top, f32 bottom, f32 depth);
u32 pbGetTime(void);
void MBWindowZoom(f32 zoom);
void ErrorPrintf(char* format, ...);
void FatalError(char* format, s32 code);
void* EnemyTypePrefix(s32 enemyType);
void* AtreeMatch(void* tree, char* name, s32 required);
void DeleteItem(void* item, s32 immediate);
extern void* memset(void* dst, int value, size_t size);

/* stage-info banner (combat.c title-card display) */
extern level_data* gCurLevel;
extern s32 gCurLevelIdx;
extern s32 stage_info_timer;
extern s32 disp_find_exit;
extern void* stageinst_blit;
extern f32 stage_scale;
extern s32 StringTextWidth(s32 id, s32 a, f32 scale);
extern s32 StringTextHeight(s32 id, s32 a, s32 b, f32 scale);
extern void* MBNewBlit(void* tex, s32 x, s32 y);
extern void mbBlitProject(void* blit, s32 w, s32 h);
extern void AudioStunPlayers(void);
extern void AudioGrabGold(void);
extern void AudioFindExit(void);

/* missile atree lookup */
extern void* gWadAtreeHeaders[];
extern char* EnemyTypeDesc(s32 type);
extern s32 toupper(s32 c);
extern s32 sprintf(char* dst, const char* fmt, ...);

/* shared camera math constants (.sdata2) */
extern s32 lock_transmitter;
extern s32 cam_start_event;
extern s32 cam_start_event_step;
extern s32 level_intro_state;
extern s32 cur_cam_idx;
extern s32 gScriptedCameraState;
extern s32 wave_end_state;
extern s32 gNumTransmitters;
extern s32 zoom_dir;  /* wall-hug flag */
extern s32 gCamTargetItemIdx;
extern f32 cam_max_rad;
extern s32 radius_changed;  /* radius-moved flag */
extern s32 ignore_cam_limit;
extern s32 camhit_edge;
/* get_cam_dist: FOV/screen-fit constants + wall-hug state */
extern f32 cam_min_rad;
extern f32 cam_spd;
extern s32 cam_screen_max_x, cam_screen_min_x, cam_screen_max_y, cam_screen_min_y;
extern s32 lock_zoom_in, gCurWorldIdx;
extern s32 gBossActive;
extern s32 ene_exp_hit_alt[];  /* exp: hit+flag */
extern s32 ene_exp_kill_alt[];  /* exp: kill+flag */
extern s32 ene_exp_hit[];  /* exp: hit */
extern s32 ene_exp_kill[];  /* exp: kill */
extern void AddExp(s32 playerIdx, s32 exp, s32 award);
extern s32 msgPost();
s32 start_magic();

/* Low-level combat services recovered in other game TUs.  K&R declarations
 * retain the original vararg/floating-register call contracts. */
extern void damage_enemy();
extern s32 damage_player(s32 i, f32 dmg, s32 mode, u32 flags, f32* dir);
extern s32 StartFXTree();
extern void SfxSetDamage();
extern void SfxSetHit();
extern void SfxSetMat();
extern void SfxSetOwner();

/* in-TU forward references */
void recalc_lookat(s32 camIdx, s32 snap);
void init_targets(void);
s32 LineCylinderCollide(f32* center, f32 radius, f32 halfHeight,
                        f32* from, f32* to, f32* hit, s32 directional);
s32 StartMissile(s32 owner, f32* position, f32* velocity, u32 damageType,
                 MissileInfo* desc, void* missileTree, s32 variant,
                 u32 extraFlags, f32 scale, f32 damageMag);
/* StartMissile FX/vibration constants */
extern s32 optionsAudioAndPrefs30[8];
extern u32 class_color[], class_color_alpha[];
void SfxSetPhysics();
void SfxSetStreak();

#define PF(base, off, type) (*(type*)((u8*)(base) + (off)))
#define PLAYER_STRIDE 0x335C
#define ENEMY_STRIDE  0x394

/*
 * DiffRate_8002951C -- rate-limit a camera angular value.  CameraSupervisor supplies
 * the destination and rate state; wrapping before the comparison is critical
 * because the shortest turn can cross +/-pi.
 */
extern f32 att_unit_dy;
extern f32 supervisor_yaw;
extern s32 rot_dir;
void CameraSupervisor(s32 camIdx);



/*
 * CameraSupervisor -- integrate camera position, angle, and attention
 * velocities for one camera.  The GCN implementation also applies collision
 * limits; those limits are represented by the per-axis limit vectors.
 */
extern f32 att_blend_ratio, att_unit_dy_old, att_unit_dp, att_unit_dp_old;
extern f32 supervisor_pitch, game_cam_pitch;
extern s32 closest_trans1, closest_trans2, sNumTriggerCameras, flyby_cam_time, pitch_dir; /* 0x28 */

#define TC_X(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, x)))
#define TC_Y(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, y)))
#define TC_Z(i) (*(f32*)((u8 *)sTriggerCameras + (i) * 0x28 + offsetof(CombatTriggerCamera, z)))








/* Initialize or advance the game camera's scripted transition. */
extern s32 gScriptedCameraState;
void write_stage_info(s32 mode);











/* calc_cam_pyr_8002A97C: derive camera pitch/yaw for the active look mode. */
extern s32 gNumTransmitters, cam_dir, gScriptedCameraState;
extern f32 supervisor_pitch, game_cam_pitch, supervisor_yaw;



/*
 * get_cam_wpos_8002ABE0 -- derive a collision-safe world position for the camera.
 * The target performs several world traces; retaining the radial placement
 * and last-good-position fallback makes this usable by a native port even
 * before the world-collision adapter is available.
 */
extern s32 yaw_timer;







/*
 * someone_will_be_off_screen -- project active target positions into the
 * current camera and report whether their normalized extents exceed a margin.
 * The GCN renderer's integer viewport conversion is folded into the matrix
 * multiply here.
 */



/*
 * StandardCamera_8002B828 -- multiplayer framing loop.  It updates the focus point,
 * radius and radial camera position, then derives the camera orientation.
 */
extern s32 SupervisorMode, supervisor_trans1, supervisor_trans2, camreset_mode;
extern s32 SupervisorTimer;
extern f32 HorzOffset, VertOffset;










#pragma opt_propagation off

#pragma opt_propagation reset

#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 gGameMode, active_player_mask, camhit_edge_skip;
/* This TU's former file-local `CombatItem` was a partial view of the shipped
 * Item (game/item.h): info@0x00, attn_pos@0x44 == objgrp.attn_pos,
 * activetime@0xC6 and data@0xDC all line up, so the real type is used. */



#pragma opt_propagation off

#pragma opt_propagation reset

extern s32 disp_find_exit, boss_target_added, camreset_timer, trans_lock_timer, lbl_80344474;
extern s32 gCameraTargetPositionCount, gCameraTargetMode, prev_transmitter, retarget_timer, lbl_803443F0;
extern s32 lbl_80344550, shake_type, shaking, shake_count, shake_delay;
extern s32 shake_priority, wave_end_state, WindowFudge, WindowLeftLim;
extern s32 WindowRightLim, WindowTopLim, WindowBottomLim, cam_screen_min_y, cam_screen_max_y;
extern s32 cam_screen_min_x, gNumEnemies, lbl_803447F8;
extern s32 flyby_orbit, attract_cam_mode, attract_timer, lbl_80344A28;
extern u8* sSpecialTransmitter;
extern f32 cam_min_pitch;
extern f32 ts_old, trans_speed, shake_rad;
extern f32 gCameraWindowScaleY, gCameraWindowScaleX;
extern f32 att_face_yaw_vel, att_face_pitch_vel, att_move_yaw_vel, att_move_pitch_vel;
extern f32 att_move_pitch, att_move_yaw, adp, ady;
extern f32 att_face_pitch, att_face_yaw;
extern f32 gWorldFloorMinY;
extern f32 gDefaultPlayerPosition[];
extern u8* gMBCurWindow;
void ChangeWindow(void);
s32 find_closest_milestone(f32* pos);

static inline f32 Length3(f32 x, f32 y, f32 z) { f32 r = sqrtf80025CEC(x * x + y * y + z * z); return r; }
inline Camera* inline_fn(int arg0)
{
    return (Camera*)arg0;
}

#define CAM_SET_CMODE(camp, m)                                                \
    if (*(s32*)(cs + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, c_mode)) != (m)) {                                           \
        (camp)->pc_mode = (camp)->c_mode;                                     \
        (camp)->c_mode = (m);                                                 \
    }
#define CAM_SET_AMODE(camp, m)                                                \
    if ((camp)->a_mode != (m)) {                                              \
        (camp)->pa_mode = (camp)->a_mode;                                     \
        (camp)->a_mode = (m);                                                 \
    }

static inline Camera* GetCamN(u8* cs, s32 n) { return (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF) + n; }
void InitCamera(s32 resetAll)
{
    f32 mat[16];
    Camera* cam;
    Camera* c0;
    u8* cs = (u8*)gCameraStateRaw;
    s32 i;
    f32 in[3];
    s32 scrH = MBScreenHeight();
    f32 out[3];
    s32 scrW = MBScreenWidth();
    s32 uiFov = 0;
    CameraStateData* new_var = (CameraStateData*)0;
    f32 zero;
    s32 zi;
    f32 m2[16];
    f32 pitch;
    f32 z0;
    u8* row4;
    u8* win;
    f32 zf;
    f32 zv;
    Camera* dc;

    {
        disp_find_exit = 0;
        SupervisorMode = 0;
        SupervisorTimer = 0;
        VertOffset = 0.0f;
        HorzOffset = 0.0f;
        gCamTargetItemIdx = -1;
        cam_start_event = -1;
        cur_cam_idx = 0;
        boss_target_added = 0;
        camreset_mode = 0;
        camreset_timer = 0;
        lock_zoom_in = 1;
        ignore_cam_limit = 0;
        trans_lock_timer = 0;
        lbl_80344474 = 0;
        gCameraTargetPositionCount = 0;
        gCameraTargetMode = 0;
        lock_transmitter = -1;
        prev_transmitter = -1;
        retarget_timer = 0;
        ts_old = 0.0f;
        trans_speed = 0.0f;
        lbl_803443F0 = 0;
        yaw_timer = 600;
        cam_dir = 0;
        rot_dir = 1;
        gScriptedCameraState = 0;
        cam_min_rad = 26.0f;
        cam_max_rad = 32.0f;
        game_cam_pitch = 0.7f;
        supervisor_pitch = 0.7f;
        pitch_dir = 1;
        wave_end_state = 0;
        level_intro_state = 0;
        lbl_80344550 = 0;
        shake_type = 0;
        shaking = 0;
        shake_count = 0;
        shake_delay = 0;
        shake_rad = 0.0f;
        shake_priority = 0;

        cam = (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF);
        for (i = 0; i < 6; i++, cam++) {
            cam->state = 0;
            CopyMat4((f32*)gIdentityMatrix, &cam->mat[0][0]);
            cam->limit_pos[0] = 0.0f;
            cam->limit_pos[1] = 0.0f;
            cam->limit_pos[2] = 0.0f;
            cam->limit_vel[0] = 0.0f;
            cam->limit_vel[1] = 0.0f;
            cam->limit_vel[2] = 0.0f;
            cam->wpos[0] = 0.0f;
            cam->wpos[1] = 0.0f;
            cam->wpos[2] = 0.0f;
            cam->old_wpos[0] = 0.0f;
            cam->old_wpos[1] = 0.0f;
            cam->old_wpos[2] = 0.0f;
            cam->vel[0] = 0.0f;
            cam->vel[1] = 0.0f;
            cam->vel[2] = 0.0f;
            cam->avel[0] = 0.0f;
            cam->avel[1] = 0.0f;
            cam->avel[2] = 0.0f;
            cam->pyr[0] = 0.0f;
            cam->pyr[1] = 0.0f;
            cam->pyr[2] = 0.0f;
            cam->pyr_delta[0] = 0.0f;
            cam->pyr_delta[1] = 0.0f;
            cam->pyr_delta[2] = 0.0f;
            cam->offset[0] = 0.0f;
            cam->offset[1] = 0.0f;
            cam->offset[2] = 0.0f;
            cam->attn[0] = 0.0f;
            cam->attn[1] = 0.0f;
            cam->attn[2] = 0.0f;
            cam->old_attn[0] = 0.0f;
            cam->old_attn[1] = 0.0f;
            cam->old_attn[2] = 0.0f;
            cam->delta[0] = 0.0f;
            cam->delta[1] = 0.0f;
            cam->delta[2] = 0.0f;
            cam->attn_dest[0] = 0.0f;
            cam->attn_dest[1] = 0.0f;
            cam->attn_dest[2] = 0.0f;
            cam->attn_dest_no_offset[0] = 0.0f;
            cam->attn_dest_no_offset[1] = 0.0f;
            cam->attn_dest_no_offset[2] = 0.0f;
            cam->cam_dest[0] = 0.0f;
            cam->cam_dest[1] = 0.0f;
            cam->cam_dest[2] = 0.0f;
            cam->unvib = 0;
            cam->radius = 50.0f;
            cam->trans_mode = -1;
            cam->flags = 0;
            cam->mode = 0;
            cam->timer = 0;
            cam->num3 = 0.0f;
            cam->num2 = 0.0f;
            cam->num1 = 0.0f;
            cam->value = 0.0f;
            cam->pc_mode = (CAM_MODE)-1;
            cam->c_mode = (CAM_MODE)-1;
            cam->camobj = 0;
            cam->pa_mode = (ATN_MODE)-1;
            cam->a_mode = (ATN_MODE)-1;
            cam->attnobj = 0;
            cam->cn = 0;
            cam->ln = 0;
            cam->mn = 0;
            cam->gn = 0;
            cam->en = 0;
            cam->pn = 0;
        }
    }

    c0 = (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF);
    if (resetAll != 0) {
        CAM_SET_CMODE(c0, 2);
        CAM_SET_AMODE(c0, 1);
        c0->wpos[0] = 0.0f;
        c0->wpos[1] = 0.0f;
        c0->wpos[2] = 0.0f;
        c0->attn[0] = 0.0f;
        c0->attn[1] = 0.0f;
        c0->attn[2] = -1.0f;
        c0->state = 1;
    } else {
        s32 mode = gGameMode;
        if (mode == 0x400B) {
            f32 z;
            CAM_SET_CMODE(c0, 2);
            CAM_SET_AMODE(c0, 1);
            z = 0.0f;
            c0->wpos[0] = z;
            c0->wpos[1] = 6.0f;
            c0->wpos[2] = 2e+01f;
            c0->attn[0] = z;
            c0->attn[1] = 2.0f;
            c0->attn[2] = z;
            c0->state = 1;
        } else if (mode == 0x400D || mode == 0x4013 || mode == 0x4017) {
            f32 dy;
            f32 dx;
            f32 dz;
            Camera* k;
            f32 ang;
            Camera* cm = (Camera*)((void*)(cs + CAMERA_STATE_CAMERAS_OFF));
            f32 s;
            f32 wxz;
            f32 axz;
            f32 c;
            CAM_SET_CMODE(cm, 2);
            CAM_SET_AMODE(cm, 1);
            k = GetCamN(cs, 0);
            c0->num1 = 3.1415927f;
            c0->pyr[1] = c0->num1;
            c0->num2 = 0.0f;
            wxz = -22.6f;
            *(f32*)(cs + offsetof(CameraStateData, start_wpos[0])) = wxz;
            ((CameraStateData*)cs)->start_wpos[1] = 8.2f;
            ((CameraStateData*)cs)->start_wpos[2] = wxz;
            axz = 32.8f;
            *(f32*)(cs + offsetof(CameraStateData, start_attn[0])) = axz;
            ((CameraStateData*)cs)->start_attn[1] = 1.1f;
            ((CameraStateData*)cs)->start_attn[2] = axz;
            ang = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[1]));
            s = sin(ang);
            c = cos(ang);
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = s * *(f32*)(cs + ((u32)&new_var->start_wpos[0]));
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = ((CameraStateData*)cs)->start_wpos[1];
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = c * ((CameraStateData*)cs)->start_wpos[2];
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = s * *(f32*)(cs + offsetof(CameraStateData, start_attn[0]));
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = ((CameraStateData*)cs)->start_attn[1];
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = c * ((CameraStateData*)cs)->start_attn[2];
            dx = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0]));
            dy = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1]));
            dz = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2]));
            k->radius = Length3(dx, dy, dz);
            {
                f32 ox = s * k->num2;
                f32 oz = c * k->num2;
                LevelBoundAdd(k->wpos, k->wpos, ox, 0.0f, oz);
                LevelBoundAdd(k->attn, k->attn, ox, 0.0f, oz);
            }
            c0->mode = 0;
            c0->timer = 0;
            c0->state = 1;
        } else if (mode == 0x8007) {
            CAM_SET_CMODE(c0, 2);
            CAM_SET_AMODE(c0, 1);
            c0->wpos[0] = -28.74f;
            c0->wpos[1] = 53.01f;
            c0->wpos[2] = 79.0f;
            c0->attn[0] = -26.96f;
            c0->attn[1] = 48.56f;
            c0->attn[2] = 64.65f;
            c0->state = 1;
        } else if (mode == 0x8008) {
            if (flyby_orbit != 0) {
                Camera* k;
                f32 yaw;
                f32 d[3];
                f32 saveA[3];
                f32 saveW[3];
                f32 r;
                f32 look[3];
                f32* dpp;
                CAM_SET_CMODE(c0, 2);
                CAM_SET_AMODE(c0, 0);
                dpp = gDefaultPlayerPosition;
                c0->wpos[0] = dpp[0];
                c0->wpos[1] = dpp[1];
                c0->wpos[2] = dpp[2];
                c0->wpos[1] = (f32)(4.5 +
                    FloorPos(c0->wpos, 0, gWorldFloorMinY, 0.1f));
                c0->mode = find_closest_milestone(c0->wpos);
                c0->pyr[0] = 0.0f;
                yaw = get_yaw(sMilestones[c0->mode].position,
                              c0->wpos);
                c0->num1 = yaw;
                c0->pyr[1] = yaw;
                c0->pyr[2] = 0.0f;
                c0->radius = 15.0f;
                CreateYPRMatrix(mat, c0->pyr);
                in[0] = 0.0f;
                in[1] = 0.0f;
                in[2] = c0->radius;
                WorldVector(in, out, mat);
                c0->attn[0] = c0->wpos[0] + out[0];
                c0->attn[1] = c0->wpos[1] + out[1];
                c0->attn[2] = c0->wpos[2] + out[2];
                r = c0->radius;
                d[0] = c0->attn[0] - c0->wpos[0];
                d[1] = c0->attn[1] - c0->wpos[1];
                d[2] = c0->attn[2] - c0->wpos[2];
                SlowNormalVector(d);
                k = GetCamN(cs, 0);
                c0->attn[0] = d[0] * r + c0->wpos[0];
                c0->attn[1] = d[1] * r + c0->wpos[1];
                c0->attn[2] = d[2] * r + c0->wpos[2];
                saveW[0] = k->wpos[0];
                saveW[1] = k->wpos[1];
                saveW[2] = k->wpos[2];
                saveA[0] = c0->attn[0];
                saveA[1] = c0->attn[1];
                saveA[2] = c0->attn[2];
                StandardCamera_8002B828(0);
                DoShake((f32*)saveW, (f32*)saveA);
                look[0] = saveA[0] - saveW[0];
                look[1] = saveA[1] - saveW[1];
                look[2] = saveA[2] - saveW[2];
                LookInDirection(look, &k->mat[0][0]);
                c0->trans_mode = -1;
                c0->state = 1;
            } else {
                s16* hdr = (s16*)gCurLevel->camera;
                gNumEnemies = hdr[26];
                attract_cam_mode = hdr[19];
                if (attract_cam_mode < 0 && sSpecialTransmitter == 0) {
                    attract_cam_mode = 0;
                    hdr[19] = 0;
                }
                switch (attract_cam_mode) {
                case 0: {
                    Camera* cm = (Camera*)((void*)(cs + CAMERA_STATE_CAMERAS_OFF));
                    f32 d[3];
                    f32 g;
                    f32 r;
                    CAM_SET_CMODE(cm, 5);
                    CAM_SET_AMODE(cm, 1);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = gWorldInfo.worldcenter[0];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = gWorldInfo.worldcenter[1];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = gWorldInfo.worldcenter[2];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = gWorldInfo.worldmax[1];
                    {
                        do {
                            g = FloorPos((f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])), 0, gWorldFloorMinY, 0.1f);
                            if (g != gWorldFloorMinY) {
                                break;
                            }
                            if (g <= gWorldInfo.worldmin[1]) {
                                break;
                            }
                            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = (f32)(*(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) - 10.0);
                        } while (1);
                    }
                    if (g != gWorldFloorMinY) {
                        *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = (f32)(5.0 + g);
                    } else {
                        *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = gWorldInfo.worldcenter[1];
                    }
                    if (*(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) < gDefaultPlayerPosition[1]) {
                        *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = gDefaultPlayerPosition[1];
                    }
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius)) = *(f32*)((u8*)hdr + 40);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->num1)) = (f32)(0.666667 * *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius)));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->num2)) = (f32)(10.0 + gWorldInfo.worldcenter[1]);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->num3)) = (f32)(1.0 + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->num2)));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[0])) = 0.9075712f;
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[2])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[1])) = 0.0f;
                    CreateYPRMatrix(mat, (f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[0])));
                    in[0] = 0.0f;
                    in[1] = 0.0f;
                    in[2] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius));
                    WorldVector(in, out, mat);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) + out[0];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) + out[1];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) + out[2];
                    r = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius));
                    d[0] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0]));
                    d[1] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1]));
                    d[2] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2]));
                    SlowNormalVector(d);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = d[0] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0]));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = d[1] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1]));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = d[2] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2]));
                    *(s32*)(cs + CAMERA_STATE_CAMERAS_OFF) = 1;
                    attract_timer = 1800;
                    break;
                }
                case 1: {
                    f32 r;
                    f32* dpp;
                    Camera* cm = (Camera*)((void*)(cs + CAMERA_STATE_CAMERAS_OFF));
                    f32 d[3];
                    WorldInfo* wi;
                    CAM_SET_CMODE(cm, 2);
                    CAM_SET_AMODE(cm, 1);
                    wi = &gWorldInfo;
                    dpp = gDefaultPlayerPosition;
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = wi->worldcenter[0];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = wi->worldcenter[1];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = wi->worldcenter[2];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = (f32)(25.0 + dpp[1]);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius)) = 1e+02f;
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[0])) = *(f32*)((u8*)hdr + 40);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[2])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[1])) = 0.0f;
                    CreateYPRMatrix(mat, (f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[0])));
                    in[0] = 0.0f;
                    in[1] = 0.0f;
                    in[2] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius));
                    WorldVector(in, out, mat);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) + out[0];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) + out[1];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) + out[2];
                    r = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius));
                    d[0] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0]));
                    d[1] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1]));
                    d[2] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) - *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2]));
                    SlowNormalVector(d);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = d[0] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0]));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = d[1] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1]));
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = d[2] * r + *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2]));
                    *(s32*)(cs + CAMERA_STATE_CAMERAS_OFF) = 1;
                    attract_timer = 1500;
                    break;
                }
                case -1:
                default: {
                    void dbgTextPrintfCol(s32 x, s32 line, char* fmt, ...);
                    f32 saveA[3];
                    f32 saveW[3];
                    f32 d2[3];
                    u8* st = sSpecialTransmitter;
                    Camera* k;
                    dc = (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = *(f32*)(st + 4);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = *(f32*)(st + 8);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = *(f32*)(st + 12);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[0])) = *(f32*)(st + 20);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[1])) = *(f32*)(st + 24);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->pyr[2])) = *(f32*)(st + 28);
                    CreateYPRMatrix(m2, dc->pyr);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius)) = 2e+01f;
                    in[0] = 0.0f;
                    in[1] = 0.0f;
                    in[2] = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius));
                    WorldVector(in, out, m2);
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) + out[0];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) + out[1];
                    *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) + out[2];
                    CAM_SET_CMODE(dc, 2);
                    CAM_SET_AMODE(dc, 1);
                    dc->trans_mode = 0;
                    k = GetCamN(cs, 0);
                    saveW[0] = k->wpos[0];
                    saveW[1] = k->wpos[1];
                    saveW[2] = k->wpos[2];
                    saveA[0] = dc->attn[0];
                    saveA[1] = dc->attn[1];
                    saveA[2] = dc->attn[2];
                    StandardCamera_8002B828(0);
                    DoShake((f32*)saveW, (f32*)saveA);
                    d2[0] = saveA[0] - saveW[0];
                    d2[1] = saveA[1] - saveW[1];
                    d2[2] = saveA[2] - saveW[2];
                    LookInDirection(d2, &k->mat[0][0]);
                    dc->state = 1;
                    att_face_yaw_vel = 0.0f;
                    att_face_pitch_vel = 0.0f;
                    att_move_yaw_vel = 0.0f;
                    att_move_pitch_vel = 0.0f;
                    att_unit_dy_old = 0.0f;
                    att_unit_dy = 0.0f;
                    att_unit_dp_old = 0.0f;
                    att_unit_dp = 0.0f;
                    CameraSupervisor(0);
                    if (closest_trans1 != closest_trans2) {
                        f32 v;
                        CombatTriggerCamera* tp;
                        tp = &sTriggerCameras[closest_trans2];
                        adp = get_pitch(k->wpos, &tp->x);
                        tp = &sTriggerCameras[closest_trans2];
                        ady = get_yaw(k->wpos, &tp->x);
                        v = 0.31830988614222805 * (180.0 *
                            (f64)FixAngle((f32)(6.283185308 -
                                                (f64)ady)));
                        if (v < 0.0f) {
                            v += 360.0;
                        }
                        if (v > 359.95) {
                            v = 0.0f;
                        }
                        if (lbl_80344A28 == 0) {
                            dbgTextPrintfCol(2, 3, "DEST P=%d, Y=%4.1f",
                                (s32)(0.31830988614222805 * (180.0 *
                                                     (f64)adp)),
                                v);
                        }
                    }
                    att_face_pitch = adp;
                    att_face_yaw = ady;
                    {
                        att_move_pitch = supervisor_pitch = dc->pyr[0];
                        pitch = supervisor_pitch;
                        att_move_yaw = supervisor_yaw = dc->pyr[1];
                        game_cam_pitch = pitch;
                    }
                    break;
                }
                }
            }
        } else if (gCurLevel != 0) {
            s16* hdr = (s16*)gCurLevel->camera;
            zero = 0.0f;
            CAM_SET_CMODE(c0, 1);
            CAM_SET_AMODE(c0, 0);
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[0])) = 0.0f;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[1])) = zero;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->attn[2])) = zero;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->radius)) = 35.0f;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0])) = zero;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1])) = zero;
            *(f32*)(cs + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2])) = zero;
            cam_dir = hdr[0];
            {
                f32 t = *(f32*)((u8*)hdr + 4);
                game_cam_pitch = t;
                supervisor_pitch = t;
            }
            pitch_dir = hdr[1];
            cam_min_pitch = *(f32*)((u8*)hdr + 8);
            cam_min_rad = *(f32*)((u8*)hdr + 44);
            cam_max_rad = *(f32*)((u8*)hdr + 48);
            lbl_803447F8 = 18000;
            gNumEnemies = hdr[26];
            uiFov = scrH == 256 ? 42 : 64;
            *(s32*)(cs + CAMERA_STATE_CAMERAS_OFF) = 1;
        }
    }

    supervisor_yaw = yaw_off[cam_dir];
    for (i = 0; i < 6; i++) {
        u8* row = cs + i * 396;
        *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, mat[3][0])) = *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[0]));
        *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, mat[3][1])) = *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[1]));
        *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + offsetof(Camera, mat[3][2])) = *(f32*)(row + CAMERA_STATE_CAMERAS_OFF + ((u32)&inline_fn(0)->wpos[2]));
    }
    {
        z0 = 0.0f;
        for (i = 0; i < 3; i++) {
            row4 = cs + i * 4;
            *(f32*)(row4 + ((u32)&new_var->yaw_hist[0])) = z0;
        }
    }
    {
        f32* q20;
        CameraTarget* t;
        f32* q8;
        f32* q24;
        f32* q12;
        zi = 0;
        WindowLeftLim = zi;
        WindowRightLim = scrW;
        WindowTopLim = scrH;
        WindowBottomLim = uiFov;
        gCameraWindowScaleY = 1.0f;
        gCameraWindowScaleX = 1.0f;
        WindowFudge = zi;
        ChangeWindow();
        MBWindowZoom(1.0471976f);
        win = gMBCurWindow;
        q20 = (f32*)(win + 20);
        q8 = (f32*)(win + 8);
        q24 = (f32*)(win + 24);
        q12 = (f32*)(win + 12);
        zf = 0.0f;
        cam_screen_min_x = (s32)(*q8 - *q20 / 2.0f);
        cam_screen_max_x = (s32)(*q20 / 2.0f + *q8);
        cam_screen_max_y = (s32)(*q24 / 2.0f + *q12);
        cam_screen_min_y = (s32)(*q12 - *q24 / 2.0f);
        t = (CameraTarget*)(cs + CAMERA_STATE_TARGETS_OFF);
        for (i = 0; i < 15; i++, t++) {
            t->active = zi;
            t->object = NULL;
            t->position[0] = zf;
            t->position[1] = zf;
            t->position[2] = zf;
        }
    }
    gCameraTargetCount = 0;
    ProcCamera_8002E548(0, 0);
    {
        zv = 0.0f;
        cam = (Camera*)(cs + CAMERA_STATE_CAMERAS_OFF);
        for (i = 0; i < 6; i++, cam++) {
            cam->limit_pos[0] = cam->mat[3][0];
            cam->limit_pos[1] = cam->mat[3][1];
            cam->limit_pos[2] = cam->mat[3][2];
            cam->limit_vel[0] = zv;
            cam->limit_vel[1] = zv;
            cam->limit_vel[2] = zv;
        }
    }
}

extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;

extern s32 WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge;







/*
 * screen_limitation -- keep the active camera inside its configured world
 * limits.  The debug build also printed selectable object information here;
 * clamping is the runtime-relevant part of the routine.
 */
extern s32 EnemyDescType(char* desc);
extern char* enemy_type_names[];
#pragma pop

/* ===== auto/text_8002E0BC.c ===== */
#pragma push

extern s32 WindowLeftLim;
extern s32 WindowRightLim;
extern s32 WindowTopLim;
extern s32 WindowBottomLim;
extern s32 WindowLeft;
extern s32 WindowRight;
extern s32 WindowTop;
extern s32 WindowBottom;
extern s32 WindowFudge;
extern f32 gCameraWindowScaleY;
extern f32 gCameraWindowScaleX;
void MBWindowSetRegion(f32 a, f32 b, f32 c, f32 d, f32 e);
void ChangeWindow(void) {
    s32 w = 0.5 * (WindowRightLim - WindowLeftLim);
    s32 cx = 0.5 * (WindowRightLim + WindowLeftLim);
    s32 h = 0.5 * (WindowTopLim - WindowBottomLim);
    s32 cy = 0.5 * (WindowTopLim + WindowBottomLim);

    WindowLeft = cx - w * gCameraWindowScaleX;
    WindowRight = cx + w * gCameraWindowScaleX;
    WindowTop = cy + h * gCameraWindowScaleY;
    WindowBottom = cy - h * gCameraWindowScaleY;
    if (WindowLeft < WindowLeftLim) {
        WindowLeft = WindowLeftLim;
    }
    if (WindowRight > WindowRightLim) {
        WindowRight = WindowRightLim;
    }
    if (WindowTop > WindowTopLim) {
        WindowTop = WindowTopLim;
    }
    if (WindowBottom < WindowBottomLim) {
        WindowBottom = WindowBottomLim;
    }
    MBWindowSetRegion(WindowLeft, WindowRight, WindowTop, WindowBottom, WindowFudge);
}
#pragma pop

/* ===== auto/text_8002E328.c ===== */
#pragma push
typedef struct {
    f32 x;
    f32 y;
    f32 z;
    f32 w;
} Vec4_8002E328;

typedef struct {
    u8 _pad00[4];
    char mat[0x60];
    Vec4_8002E328 wpos[6];
    f32 radius;
    s32 trans_mode;
    s32 timer;
    s32 mode;
    s32 flags;
    s32 unvib;
    f32 value;
    f32 num1;
    f32 num2;
    f32 num3;
    s32 c_mode[12];
    Vec4_8002E328 offset[7];
} CameraCopyView;


void CopyCam(void *s, void *d) {
    CameraCopyView *src = s;
    CameraCopyView *dst = d;
    CopyMat4((f32 *)src->mat, (f32 *)dst->mat);
    dst->wpos[0].x = src->wpos[0].x;
    dst->wpos[0].y = src->wpos[0].y;
    dst->wpos[0].z = src->wpos[0].z;
    dst->wpos[1].x = src->wpos[1].x;
    dst->wpos[1].y = src->wpos[1].y;
    dst->wpos[1].z = src->wpos[1].z;
    dst->wpos[2].x = src->wpos[2].x;
    dst->wpos[2].y = src->wpos[2].y;
    dst->wpos[2].z = src->wpos[2].z;
    dst->wpos[3].x = src->wpos[3].x;
    dst->wpos[3].y = src->wpos[3].y;
    dst->wpos[3].z = src->wpos[3].z;
    dst->wpos[4].x = src->wpos[4].x;
    dst->wpos[4].y = src->wpos[4].y;
    dst->wpos[4].z = src->wpos[4].z;
    dst->wpos[5].x = src->wpos[5].x;
    dst->wpos[5].y = src->wpos[5].y;
    dst->wpos[5].z = src->wpos[5].z;
    dst->unvib = src->unvib;
    dst->radius = src->radius;
    dst->trans_mode = src->trans_mode;
    dst->timer = src->timer;
    dst->mode = src->mode;
    dst->flags = src->flags;
    dst->value = src->value;
    dst->num1 = src->num1;
    dst->num2 = src->num2;
    dst->num3 = src->num3;
    dst->c_mode[0] = src->c_mode[0];
    dst->c_mode[1] = src->c_mode[1];
    dst->c_mode[2] = src->c_mode[2];
    dst->c_mode[3] = src->c_mode[3];
    dst->c_mode[4] = src->c_mode[4];
    dst->c_mode[5] = src->c_mode[5];
    dst->c_mode[6] = src->c_mode[6];
    dst->c_mode[7] = src->c_mode[7];
    dst->c_mode[8] = src->c_mode[8];
    dst->c_mode[9] = src->c_mode[9];
    dst->c_mode[10] = src->c_mode[10];
    dst->c_mode[11] = src->c_mode[11];
    dst->offset[0].x = src->offset[0].x;
    dst->offset[0].y = src->offset[0].y;
    dst->offset[0].z = src->offset[0].z;
    dst->offset[1].x = src->offset[1].x;
    dst->offset[1].y = src->offset[1].y;
    dst->offset[1].z = src->offset[1].z;
    dst->offset[2].x = src->offset[2].x;
    dst->offset[2].y = src->offset[2].y;
    dst->offset[2].z = src->offset[2].z;
    dst->offset[3].x = src->offset[3].x;
    dst->offset[3].y = src->offset[3].y;
    dst->offset[3].z = src->offset[3].z;
    dst->offset[4].x = src->offset[4].x;
    dst->offset[4].y = src->offset[4].y;
    dst->offset[4].z = src->offset[4].z;
    dst->offset[5].x = src->offset[5].x;
    dst->offset[5].y = src->offset[5].y;
    dst->offset[5].z = src->offset[5].z;
    dst->offset[6].x = src->offset[6].x;
    dst->offset[6].y = src->offset[6].y;
    dst->offset[6].z = src->offset[6].z;
}
#pragma pop

/* ===== auto/text_8002E548.c ===== */
#pragma push
typedef struct CameraView_8002E548 {
    /* 0x000 */ s32 state;
    /* 0x004 */ f32 mat[12];
    /* 0x034 */ f32 mat_pos[3];
    /* 0x040 */ u8 _pad40[0x24];
    /* 0x064 */ f32 wpos[3];
    /* 0x070 */ u8 _pad70[0x14];
    /* 0x084 */ f32 vel[4];
    /* 0x094 */ f32 avel[4];
    /* 0x0A4 */ f32 pyr[18];
    /* 0x0EC */ s32 c_mode;
    /* 0x0F0 */ u8 _padF0[8];
    /* 0x0F8 */ s32 a_mode;
    /* 0x0FC */ u8 _padFC[0x30];
    /* 0x12C */ f32 attn[3];
    /* 0x138 */ u8 _pad138[0x54];
} CameraView_8002E548;

typedef struct CameraStateView_8002E548 {
    /* 0x00 */ u8 _pad00[0x34];
    /* 0x34 */ f32 recorder_wpos[3];
    /* 0x40 */ u8 _pad40[0x88];
    /* 0xC8 */ CameraView_8002E548 cams[1];
} CameraStateView_8002E548;

#define gCameraState_8002E548 (*(CameraStateView_8002E548 *)gCameraStateRaw)
extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;

static inline CameraView_8002E548 *fn_8002E548_getCam(CameraStateView_8002E548 *mgr, s32 i) {
    return &mgr->cams[i];
}

static inline void fn_8002E548_addVec(f32 *dst, f32 *a, f32 *b) {
    dst[0] = a[0] + b[0];
    dst[1] = a[1] + b[1];
    dst[2] = a[2] + b[2];
}

static inline void fn_8002E548_copy(f32 *dst, f32 *src) {
    dst[0] = src[0];
    dst[1] = src[1];
    dst[2] = src[2];
}

void ProcCamera_8002E548(s32 arg0, s32 arg1) {
    CameraStateView_8002E548 *mgr = &gCameraState_8002E548;
    u8 *p = (u8 *)&((CameraView_8002E548 *)mgr)[arg0];
    CameraView_8002E548 *cam;
    f32 m[4];
    f32 v[3];
    f32 v2[3];

    if (*(s32 *)(p += 0xC8) != 0) {
        cam = (CameraView_8002E548 *)p;
        if (cam->a_mode == 0 && cam->c_mode != 4 && cam->c_mode != 5) {
            CreateYPRMatrix(cam->mat, cam->pyr);
        }
        if ((gGameBusy | gGameplayPauseTimer) == 0) {
            WorldVector(cam->vel, v, cam->mat);
            fn_8002E548_addVec(cam->wpos, cam->wpos, v);
            WorldVector(cam->avel, v, cam->mat);
            fn_8002E548_addVec(cam->attn, cam->attn, v);
        }
        if (arg1 == 0 || arg0 != 0 || cam->c_mode != 3) {
            fn_8002E548_copy(cam->mat_pos, cam->wpos);
        } else {
            fn_8002E548_copy(cam->mat_pos, mgr->recorder_wpos);
        }
    }
}
#pragma pop

/* ===== auto/text_8002E69C.c ===== */
#pragma push



typedef struct {
    iteminfo *info;
    u8 pad4[0xC4];
    s8 action;
    u8 padC9[3];
    s8 minplayers;
    u8 padCD[2];
    s8 armor;
    s16 health;
    u8 padD2[0xA];
    union {
        s16 h;
        s32 i;
        f32 f;
        s8 b[4];
    } data;
    u8 padE0[2];
    s8 gen_strength;
    s8 gen_ai;
    u8 padE4[0xC];
} ItemView_8002E69C;


static inline int bottomRow_8002E69C(void) {
    s32 h = MBScreenHeight();
    int row;

    MBScreenWidth();
    row = h / 8;
    if (row != 32) {
        row -= 2;
    }
    return row;
}


static inline f64 radToDeg_8002E69C(f32 x) {
    return (1.0 / 3.141592654) * (180.0 * x);
}

#define gControllerButtons_8002E69C (gControllerButtons.both)
#define sPreviousFlags_8002E69C (sPreviousFlags.both)
extern s32 cur_cam_idx;
#define lbl_80344950_8002E69C (*(s32 *)&sItems)
extern char *enemy_type_names[];
#define gEnemies_8002E69C ((u8 *)gEnemies)
void screen_limitation(void) {

    if (gControllerButtons_8002E69C & 1) {
        ItemView_8002E69C *obj;
        Camera *cam;
        int n;
        int row;
        s32 h;
        f32 deg;

        cam = &gCameras[cur_cam_idx];
        h = MBScreenHeight();
        MBScreenWidth();
        row = h / 8;
        if (row != 32) {
            row -= 2;
        }
        deg = radToDeg_8002E69C(FixAngle(2.0 * 3.141592654 - cam->pyr[1]));
        if (deg < 0.0f) {
            deg += 360.0;
        }
        if (deg > 359.95) {
            deg = 0.0f;
        }
        text_set_color(0xFF00);
        dbgTextPrintfCol(1, row - 12, "CAM: %.2f %.2f %.2f    ", cam->wpos[0], cam->wpos[1], cam->wpos[2]);
        dbgTextPrintfCol(1, row - 11, "ATN: %.2f %.2f %.2f    ", cam->attn[0], cam->attn[1], cam->attn[2]);
        dbgTextPrintfCol(1, row - 10, "YAW=%.1f(%.2f)    ", deg, cam->pyr[1]);
        dbgTextPrintfCol(1, row - 9, "PITCH=%d    ", (s32)((1.0 / 3.141592654) * (180.0 * cam->pyr[0])));
        dbgTextPrintfCol(1, row - 8, "DISTANCE:  %.2f    ", cam->radius);
        dbgTextPrintfCol(1, row - 7, "CAM=");
        switch (cam->c_mode) {
        case 0: dbgTextPrintfCol(5, row - 7, "OFF    "); break;
        case 1: dbgTextPrintfCol(5, row - 7, "FREE   "); break;
        case 2: dbgTextPrintfCol(5, row - 7, "LOCK   "); break;
        case 3: dbgTextPrintfCol(5, row - 7, "GAME   "); break;
        case 4: dbgTextPrintfCol(5, row - 7, "OBJEYE "); break;
        case 5: dbgTextPrintfCol(5, row - 7, "VECDIST"); break;
        case 6: dbgTextPrintfCol(5, row - 7, "POINT  "); break;
        case 7: dbgTextPrintfCol(5, row - 7, "DRAGON "); break;
        case 8: dbgTextPrintfCol(5, row - 7, "CHIMERA"); break;
        case 9: dbgTextPrintfCol(5, row - 7, "GENIE  "); break;
        case 10: dbgTextPrintfCol(5, row - 7, "DRIDER "); break;
        case 11: dbgTextPrintfCol(5, row - 7, "DEMON  "); break;
        case 12: dbgTextPrintfCol(5, row - 7, "BOSS   "); break;
        default: dbgTextPrintfCol(5, row - 7, "UNKNOWN"); break;
        }
        dbgTextPrintfCol(14, row - 7, "ATN=");
        switch (cam->a_mode) {
        case 0:
            dbgTextPrintfCol(18, row - 7, "FREE        ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 1:
            dbgTextPrintfCol(18, row - 7, "LOCK        ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 3:
            dbgTextPrintfCol(18, row - 7, "OBJECT      ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 2:
            dbgTextPrintfCol(18, row - 7, "TARGET      ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 4:
            dbgTextPrintfCol(18, row - 7, "POINT       ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 5:
            dbgTextPrintfCol(18, row - 7, "PLAYER %02X   ", cam->pn);
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 6: {
            u8 *p = gEnemies_8002E69C + cam->en * 0x394;
            dbgTextPrintfCol(18, row - 7, "ENEMY %02X    ", cam->en);
            dbgTextPrintfCol(14, row - 6, "%s (AI=%d)                     ", enemy_type_names[*(s32 *)p], *(s16 *)(p + 0x310));
            break;
        }
        case 8:
            dbgTextPrintfCol(18, row - 7, "MILESTONE %02X", cam->mn);
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 9:
            dbgTextPrintfCol(18, row - 7, "LOOKOUT %02X  ", cam->ln);
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 10:
            dbgTextPrintfCol(18, row - 7, "CAMERA %02X   ", cam->cn);
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        case 7:
            obj = &((ItemView_8002E69C *)lbl_80344950_8002E69C)[cam->gn];
            dbgTextPrintfCol(18, row - 7, "ITEM %02X (%dP)", cam->gn, obj->minplayers);
            n = obj->info->type;
            if (n < 0) {
                n = 0;
            }
            switch (n) {
            case 2: {
                iteminfo *e = &gWorldInfo.iteminfo[obj->data.h];
                int k = e->type;
                if (k < 0) {
                    k = 0;
                }
                switch (k) {
                case 4: {
                    int item = EnemyDescType((char *)e->item.desc);
                    dbgTextPrintfCol(14, row - 6, "%s (%s)                        ", obj_type_names[n], enemy_type_names[item]);
                    break;
                }
                case 1: {
                    int sub = e->item.subtype;
                    dbgTextPrintfCol(14, row - 6, "%s (%s)                        ", obj_type_names[n], obj_sub_names[sub]);
                    break;
                }
                default:
                    if (obj->info->item.subtype == 0x30) {
                        dbgTextPrintfCol(14, row - 6, "%s (%s)                        ", obj_type_names[n], obj_type_names[k]);
                    } else {
                        int link = e->item.coltype;
                        dbgTextPrintfCol(14, row - 6, "%s (%s)                        ", obj_type_names[n],
                                    obj_sub_names[gWorldInfo.iteminfo[link].item.subtype]);
                    }
                    break;
                }
                break;
            }
            case 3: {
                char *name = obj_type_names[n];
                char *item = enemy_type_names[obj->data.h];
                int count = obj->gen_ai;
                dbgTextPrintfCol(14, row - 6, "%s (%s-%d) Lv%d Max=%d   ", name, item,
                            count, obj->gen_strength, obj->data.b[3]);
                break;
            }
            case 7:
                dbgTextPrintfCol(14, row - 6, "%s (%s)                      ", obj_type_names[n], door_status[obj->action]);
                break;
            case 11:
                dbgTextPrintfCol(14, row - 6, "%s (%d)                      ", obj_type_names[n], obj->data.i);
                break;
            case 8:
            case 9:
                dbgTextPrintfCol(14, row - 6, "%s                          ", obj_type_names[n]);
                break;
            case 10:
                if (obj->armor >= 0) {
                    dbgTextPrintfCol(14, row - 6, "%s (HP=%d)                    ", obj_type_names[n], obj->health);
                } else {
                    dbgTextPrintfCol(14, row - 6, "%s (%s)            ", obj_type_names[n], obj->info->item.desc);
                }
                break;
            case 12:
                dbgTextPrintfCol(14, row - 6, "%s (GRP=%d)                  ", obj_type_names[n], obj->info->item.subtype);
                break;
            case 13:
                dbgTextPrintfCol(14, row - 6, "%s (%s: RAD=%d)             ", obj_type_names[n], obj->info->item.desc, (s32)obj->data.f);
                break;
            case -1: {
                int k = obj->info->item.subtype;
                if (k < 0) {
                    k = 0;
                }
                dbgTextPrintfCol(14, row - 6, "%s (%s)                      ", obj_type_names[n], obj_sub_names[k]);
                break;
            }
            default: {
                int k = obj->info->item.subtype;
                if (k < 0) {
                    k = 0;
                }
                dbgTextPrintfCol(14, row - 6, "%s (%s)                      ", obj_type_names[n], obj_sub_names[k]);
                break;
            }
            }
            break;
        default:
            dbgTextPrintfCol(18, row - 7, "UNKNOWN     ");
            dbgTextPrintfCol(14, row - 6, "                               ");
            break;
        }
        dbgTextPrintfCol(1, row - 6, "MODE=%d ", cam->mode);
        text_set_color(-1);
    }
}
#pragma pop

/* .bss: camera supervisor block and the arrays laid out after it. */
CameraTarget gCameraTargets[15];
Camera gCameras[6];
f32 gCameraTargetPositions[9][3];
f32 gCameraTargetDepths[7];
f32 gRecorderCameraPosition[3];
CameraStateHead gCameraState;
