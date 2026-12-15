/* game/sfx/sfx.c: 0x800911c8-0x800988a4, merged from 61 single-function units. */
#include "common.h"
/* ===== shared preamble (moved from auto/text_80092FC0.c) ===== */
/* auto/text_80092FC0.c: SuicideExplosion from sabishii-bit's draft of SuicideExplosion (game/sfx/sfx.c): their file with the other functions removed, names mapped to this project's symbols. */
/* sfx.c -- GCN SFX.OBJ (shell3D.pdb module .\Release\SFX.OBJ), NonMatching.
 *
 * The effects engine: the Effects[64] live-fx pool (stride 0xF0, see
 * include/game/effect.h), the EffectInfo[218] def table, the Start* spawn
 * family, the SfxSet* property setters, the skin-FX flash system, the DmgFx*
 * collision-volume debug visualizers, and the per-frame driver ProcessEffects.
 *
 * TU boundary evidence:
 *   .text      0x800911C8..0x800988A4 (select.c ends at 0x800911C8; the shop
 *              TU starts at 0x800988A4 with do_shop)
 *   extab      0x80006D00..0x80006EB0 (flush after select.c's claim)
 *   extabindex 0x8000ABD0..0x8000AE58 (contiguous entries 0x91210..0x986A0)
 *   sdata2     pool 0x80348058..~0x80348328 (shared constants: 0x80348060
 *              conversion magic + 0x80348068 zero referenced from both ends
 *              of the range -> single TU)
 *
 * GC emits the file roughly in REVERSE of the Xbox source order with local
 * moves (skin-FX + DmgFx first, Start* family, StartFXSub/Tree, then
 * ProcessEffects and the management/init code) -- names below are mapped
 * BEHAVIORALLY (Ghidra decompile vs the PDB roster), not by position.
 *
 * NOTE: BATCH-5 had placed the name StartFXMat on 0x800911C8 (TU-start
 * position guess). Decompile shows 0x800911C8 packs the 6-float skin-FX
 * record used by CritterDoSfx/PlayerKnockback (= SetSkinFX), while
 * 0x800948E8 starts an effect from a matrix (StartFXSub + CopyMat3)
 * = the real StartFXMat. symbols.txt updated accordingly.
 *
 * Function map (GCN addr -> shell3D name; confidence):
 *   0x800911C8 SetSkinFX          (G) pack skinfx {frames,-rate,rate,base,loops,999} [high] BODY
 *   0x80091210 ProcessSkinFX      (G) advance skinfx timer (CritterUpdateSkinfx)     [high] BODY
 *   0x800912B4 DoProcessSkinFX    (G) apply skinfx frame+alpha to a node             [high] BODY
 *   0x800913A0 DmgFxConeAdd       (G) new "COLCYL" debug node                        [med]
 *   0x80091488 DmgFxCircleAdd     (G) new "COLCIR" debug node                        [med]
 *   0x80091570 DmgFxConeUpdate    (G) -> DmgFxNodeUpdate(n, r, h)                    [med]  BODY
 *   0x80091590 DmgFxCircleUpdate  (G) -> DmgFxNodeUpdate(n, r, r)                    [med]  BODY
 *   0x800915BC DmgFxNodeUpdate    (G) scale debug node (parent-chain compensated)    [high] BODY (parked: 6-insn order residual)
 *   0x80091700 DmgFxAdd           (G) dmgdebug node: COLCIR sphere or COLARC fan
 *                                     (arcs = (int)(acosf(mindp)*180/pi/15))         [high]
 *   0x800918AC SfxSetLight        (G) lightrad + lightcolor (default gOneVector)     [high] BODY
 *   0x8009190C StartHealFx            typed spawn from matrix (attract caller)      [high] BODY (parked: sched tie 12)
 *   0x8009198C StartDeathFX       (G) FX_DEATH_HEALTH/EXP + reparent + minendtime   [high] BODY (parked: 1-insn fold)
 *   0x80091AC0 StartGenHitFx            per-enemy hit/death fx via page tables        [high] BODY (parked: assoc tie 6)
 *   0x80091B98 StartEnemyDeathFX  (G) FX_ENEDEATH1 + launch vel + morph->ENEDEATH2  [high]
 *   0x80091D50 StartEnemyAtkFX    (G) FX_ENEATK1+n                                  [high] BODY (parked: renum)
 *   0x80091E34 StartGenFX         (G) FX_GENFX1..3 (n=1..3)                         [high] BODY (parked: renum)
 *   0x80091F34 StartGemFX            Start* (gem family?)
 *   0x800920E0 StartBagFX            Start* + Random + atan2 (firework-like)
 *   0x800922A0 StartEnterFX       (G) FX_ENTER, flb 0x80880                         [high] BODY (parked: renum)
 *   0x8009233C StartBlockFX       (G) FX_BLOCK + per-class frame + player reparent  [high] BODY (parked: 1-insn fold)
 *   0x80092464 StartComboFX       (G) combo sphere/color pair + class light color   [high]
 *   0x800926BC StartLevelUpFX     (G) FX_LEVELUP_* via color table 0x80122E60       [high] BODY (parked: renum)
 *   0x80092794 StartShieldFX            Start* via Sub + launch helper SfxSetPhysics
 *   0x800929C8 StartMagicHealFX   (G) FX_MAGICHEAL + scale/32 clamp                 [high] BODY (parked: renum)
 *   0x80092AC0 StartMagicPlayerFX (G) FX_START_MAGIC, flb 0x880                     [high] BODY (parked: renum)
 *   0x80092B58 StartThrowMagicFX            Start* + atan2
 *   0x80092DF4 StartMagicFX            Start* via Sub + SfxSetPhysics
 *   0x80092FC0 SuicideExplosion   (G) big multi-part explosion (enemy.c caller)      [med-high]
 *   0x800933BC StartExplosion     (G) largest Start*: MBPsysFlame + debris + Random  [high]
 *   0x80093918 StartFamiliarFireBall            Start* + gPlayerRecords + atan2 (shield-like)
 *   0x80093B04 StartFXNoLoop            plain typed spawn (~StartFXNoLoop)            [high] BODY (parked: renum)
 *   0x80093BC0 StartFXMissile            Start* + atan2
 *   0x80093D08 SfxSetHitTarget    (G) targetnode + speed, flags|=0x40000000          [high] BODY
 *   0x80093D38 SfxSetOwner        (G) owner s16                                      [high] BODY
 *   0x80093D5C SfxSetMorph        (G) fxmorph/fxmorph2 + morphtime, flags|=0x4000    [high] BODY
 *   0x80093D98 SfxSetStreak            streak attach (MBNewPoly+SetColorAlpha) ~SfxSetStreak
 *   0x80093E50 SfxSetPhysics            launch-velocity helper (atan2 + node yaw)
 *   0x80093F30 SfxSetDamage       (G) damage/radius/delay/type/owner                 [high] BODY
 *   0x80093F74 SfxSetHit          (G) fxhit + hit_audio + wall_sound                 [high] BODY
 *   0x80093FA0 SfxSetMat          (G) CopyMat3 into node + pos                       [high] BODY
 *   0x80094020 SfxSetParent       (G) reparent node, show atree root                 [high] BODY
 *   0x80094080 AddWallHitCol            Start* + sounds_evt call (AudioEffect)
 *   0x80094164 AddPlayerHitCol            Start* (big)
 *   0x80094440 AddItemHitCol            Start* w/ string-name def lookup (0x80122DAC)
 *   0x800945D0 AddEnemyHitCol            Start* (big, CopyMat3)
 *   0x80094868 ScaleFX            (G) node flags|=8 + scale[3]                       [high] BODY
 *   0x800948E8 StartFXMat         (G) StartFXSub(type, mat+12, 0, 0x800) + CopyMat3  [high] BODY
 *   0x80094954 StartFXSub         (G) EffectInfo[type] -> StartFXTree + zmod/alpha   [high] BODY
 *   0x80094A04 StartFXTree        (G) core spawn: FindEffectIdx + atree build        [high] BODY
 *   0x80094BE0 ProcessEffects     (G) 0x2414 giant per-frame driver                        doc-only
 *   0x80096FF4 SfxSkipItem        (L) item-vs-effect skip policy switch(def->type)   [high] BODY
 *   0x8009716C UpdateFXStreak     (L) streak poly update                        [high] BODY (parked: quad sched tie)
 *   0x80097394 FindEffectIdx      (L) oldest-slot allocator                          [high] BODY
 *   0x80097474 SfxGetNode         (G) Effects[i].node                                [high] BODY
 *   0x8009748C PlaceEffectOnFloor (G) floor probe + snap matrix                      [high] BODY
 *   0x80097540 ChangeEffect       (G) swap live fx to a new def                      [high] BODY
 *   0x80097644 SfxDeleteParented  (G) delete fx parented under a node                [high] BODY
 *   0x800976C0 SfxDeleteParentedSub (L) recursive child/sibling walk                 [high] BODY
 *   0x80097790 DeleteEffect       (G) full teardown (msgPost, atree, childfx)   [high] BODY
 *   0x800979D4 ZeroEffect         (L) reset dynamics fields of a slot                [high] BODY
 *   0x80097AA4 InitEffects        (G) 0xBAC: parse fx defs, resolve atrees                 doc-only
 *   0x80098650 ClearCustomEffect  (G) EffectInfo[type].atree = 0                     [high] BODY
 *   0x8009867C InitCustomEffect   (G) -> InitCustomEffectSub(..., 1)                 [high] BODY
 *   0x800986A0 InitCustomEffectSub(L) register a custom fx def                  [high] BODY
 *
 * Xbox SFX.OBJ functions with no separate GC body (inlined or dropped):
 *   InitEffect, DmgFxNodeAdd (inlined into both Add twins), DmgFxUpdate,
 *   StartFXLoop/StartFXNoLoop/StartFXMissile (likely among the unnamed
 *   fn_ Start* bodies above -- kept fn_ until behaviorally pinned).
 *
 * Data:
 *   Effects[64]    .bss  0x80285BB8   live pool (effect.h verified)
 *   EffectInfo[218].bss  0x80285018   resolved def table (EffectHeader[218])
 *   NumEffects     .sbss 0x80344BDC   pool high-water mark
 *   gOneVector     .data 0x80127D10   {1,1,1,0} default SfxSetLight color (ml_fmath
 *                  unit-scale vector; Xbox light_color is the 7x3 table at 0x801220A0)
 *   gIdentityMatrix   .data              4x4 identity matrix (MB lib, shared)
 *   gFrameTicks   .sbss              integer frame delta (shared w/ camera.c etc)
 *   gChromeGoldTex/gChromeSilverTex .sbss          skinfx special frame-base values (InitEffects)
 *   "COLCYL"/"COLCIR"/"COLARC"        debug object names in the sdata2 pool
 *   "Bad Effect type: %d" 0x80114790  StartFXSub/Start* error format
 */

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
 *   get_actual_screen_pos: mulli r_,r_,396 (0x18C stride) + cam+4 -> mat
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
/* ---- from game/effect.h ---- */
#ifndef GAME_EFFECT_H
#define GAME_EFFECT_H

/* types.h: already included above */
/* ---- from game/atree.h ---- */
#ifndef GAME_ATREE_H
#define GAME_ATREE_H

/* types.h: already included above */

struct anodeinfo;     /* the node-description record, completed in atree.c */
struct atreeseq;      /* one animation sequence (PDB misc.h Id=3262, 0x30);
                       * defined in full by atree.c, which owns it, and
                       * completed per TU by anim.c with the one field it
                       * reads (fixpos @0x26, target 8000ECD8)            */

/*
 * atree.h -- the animation-tree instance record and the two sub-records every
 * animated game object embeds.
 *
 * These three types already existed, GC-verified, inside the OWNING TU
 * (src/game/anim/atree.c); they are moved here unchanged so the consumers that
 * currently reach into them through byte cursors can name the fields.  The
 * Xbox debug PDB corroborates all three field-for-field:
 *
 *   struct atree     misc.h     Id=2219  Size=0x48
 *   struct anode     misc.h     Id=3255  Size=0x28
 *   struct animinfo  graphics.h Id=3256  Size=0x38
 *
 * (An earlier lane note claimed `anode`/`animinfo` were "declared but never
 * defined in the PDB dump".  That was a search error: `anode` is in misc.h and
 * `animinfo` is in graphics.h, not misc.h.  Both are fully defined.)
 *
 * GameCube accesses that pin the layout, independent of the PDB:
 *   anode.obj     +0x00  atree.c AtreeNodeSetParent / critter.c and enemy.c
 *                        read `*(void**)anode` as the scene node handle
 *   anode.type    +0x20  critter.c CritterDamage clears `*(s32*)(anode+0x20)`
 *   anode stride  0x28   every consumer walks `anodes + i * 0x28`
 *   animinfo.animseq   +0x0E  enemy.c reads it s16 (`*(s16*)&c->sound[0x0E]`,
 *                             i.e. Critter+0x78+0x0E)
 *   animinfo.numframes +0x10  enemy.c reads Critter+0x88 as s16
 *   animinfo.frame     +0x18  enemy.c reads Critter+0x90 as f32 and truncates
 *                             it to a frame counter
 *   atree.nanodes      +0x3C  critter.c CritterNewInst / CritterInitGeo read
 *                             the node count beside `anodes`
 *   atree.firstanode   +0x40  the base those `+ i * 0x28` walks index from
 * Every one of those four Critter offsets falls exactly where this layout puts
 * the field, at the width and signedness the target load uses.
 */

/* -- anode (0x28): one node of a live animation tree. -- */
typedef struct anode {
    /* 0x00 */ void* obj;          /* scene node handle (PDB: struct mbnode*) */
    /* 0x04 */ struct anode* parent;
    /* 0x08 */ struct anode* child;
    /* 0x0C */ struct anode* next;
    /* 0x10 */ f32 x;              /* PDB: initpos[3]                        */
    /* 0x14 */ f32 y;
    /* 0x18 */ f32 z;
    /* 0x1C */ void* anim;         /* PDB: union data                        */
    /* 0x20 */ s32 type;
    /* 0x24 */ f32 frame;          /* PDB: int offset                        */
} anode;                           /* size 0x28 */

/* -- animinfo (0x38): atree playback state.  Embedded at atree+0x04, so an
 *    object that embeds an atree has its animinfo 4 bytes further in. -- */
typedef struct animinfo {
    /* 0x00 */ struct atreeseq* seqheader;
    /* 0x04 */ void* animheader;
    /* 0x08 */ void* oanimheader;
    /* 0x0C */ s16 numseqs;
    /* 0x0E */ s16 animseq;
    /* 0x10 */ s16 numframes;
    /* 0x12 */ s8  setpanim;
    /* 0x13 */ u8  flags;
    /* 0x14 */ f32 transfrac;
    /* 0x18 */ f32 frame;
    /* 0x1C */ s16 animseq0;
    /* 0x1E */ s16 active;
    /* 0x20 */ f32 starttime;
    /* 0x24 */ f32 transtime;
    /* 0x28 */ f32 animscale;
    /* 0x2C */ f32 seqscale;
    /* 0x30 */ f32 atime;
    /* 0x34 */ s16 repeat;
    /* 0x36 */ u16 stage;
} animinfo;                        /* size 0x38 */

/* -- atree (0x48): the instance an animated object embeds.  `anodeinfo` is
 *    left as an opaque pointer here: atree.c carries two different types for
 *    that record (a placeholder `char name[0x3C]` and the richer
 *    `AtreeNodeDef`, 0x3C), and picking one is a separate recovery. -- */
typedef struct atree {
    /* 0x00 */ anode* root;
    /* 0x04 */ animinfo animinfo;
    /* 0x3C */ s32 nanodes;
    /* 0x40 */ anode* firstanode;
    /* 0x44 */ struct anodeinfo* anodeinfo;
} atree;                           /* size 0x48 */

/* Serialized tree definition shared by AtreeInit and its callers. This is
 * the existing atree.c layout, not the unrelated match-table atreeheader.
 * Runtime identity is animinfo.animheader (+8 in an atree) versus this
 * record's animheader (+4); AtreeInitSub copies that pointer on creation. */
typedef struct AtreeDefinition {
    /* 0x00 */ struct atreeseq* seqheader;
    /* 0x04 */ void* animheader;
    /* 0x08 */ void* oanimheader;
    /* 0x0C */ struct AtreeNodeDef* nodes;
    /* 0x10 */ s32 nodeCount;
    /* 0x14 */ s32 sequenceCount;
    /* 0x18 */ char objectPrefix[0x1E];
    /* 0x36 */ s16 objectIndex;
} AtreeDefinition; /* 0x38 */

#endif /* GAME_ATREE_H */

/* ---- end game/atree.h ---- */

/*
 * SFX live-effect record and effect-definition tables for Gauntlet Dark Legacy.
 *
 * Reconstructed from the Xbox debug PDB (research/xbox_symbols/misc.h):
 *   struct effect       -> Effect        (Id=3298, Size=0xF0)
 *   struct EFFECTHEADER -> EffectHeader  (Id=3354, Size=0x0C)
 *   struct EFFECTINFO   -> (documented below; Id=3504, Size=0x28)
 *   enum   fx_type      (Id spanning 0..217, MAXEFFECTTYPES=218)
 *   enum   DMG_TYPE
 *
 * Every field offset below was VERIFIED against the GameCube (GUNE5D) target
 * asm of the SFX.OBJ effect routines (ZeroEffect@0x800979D4,
 * FindEffectIdx@0x80097394, ChangeEffect, DeleteEffect, ProcessEffects):
 *   - stride is 0xF0  (ZeroEffect/FindEffectIdx: "mulli rX,rIdx,240")
 *   - node   @+0x14   (ChangeEffect: lwz r,20(effect))
 *   - atree  @+0x18   (ChangeEffect: lwz r,24(effect); deref .root at +0)
 *   - type   @+0x60   (FindEffectIdx: stw 0,96(effect) before DeleteEffect)
 *   - flags  @+0x64   (FindEffectIdx: lwz 0,100; andis. ...; ZeroEffect same)
 *   - endtime@+0x68   (FindEffectIdx: lfs f,104(effect) life compare)
 *   - vel[3]@+0x80, pyrvel[3]@+0x8c, colrad@+0x98, weight@+0xa0,
 *     dragx@+0xa4, dragz@+0xa8, fxhit@+0xbe, fxmorph@+0xc0, fxmorph2@+0xc2,
 *     hit_audio@+0xcc, wall_sound@+0xd0, streak@+0xd4, minendtime@+0x70,
 *     damagedelay@+0x7c, childfx@+0xe8  (all confirmed in ZeroEffect stores).
 * The GC layout matches the Xbox `struct effect` byte-for-byte. (The earlier
 * hand notes of node@+0x04 / flags@+0x54 / timer@+0x58 were off by 0x10 and
 * are superseded by the asm above.)
 *
 * Live effect array : Effects[64]   @ .bss 0x80285BB8  (64 * 0xF0 = 0x3C00)
 * Active-slot count : NumEffects    @ .sbss 0x80344BDC (high-water mark)
 * Effect def table  : EffectInfo[]  @ .bss 0x80285018  (0xBA0 = 248 * 0x0C,
 *                     entries are EffectHeader: [atreeheader*, zmod, alpha])
 */

/* Shared engine types referenced only by pointer; defined by their own
 * subsystems. Forward declarations keep this header self-contained. */
struct mbnode;      /* MB (model-behaviour) scene node */
struct polyinst;    /* streak / poly instance          */
struct item;        /* pickup item spawned by an effect */
struct atreeheader; /* animation-tree header (def table) */

/* Effect / SFX kind. `Effect.type` selects the def-table row. */
typedef enum fx_type {
    FX_NONE = 0,
    FX_HIT = 1,
    FX_DMG = 2,
    FX_DIE = 3,
    FX_BLOODDMG = 4,
    FX_BLOODDIE = 5,
    FX_BLOOD1 = 6,
    FX_BLOOD2 = 7,
    FX_BLOOD3 = 8,
    FX_BLOOD4 = 9,
    FX_FIREHIT = 10,
    FX_FIREDMG = 11,
    FX_FIREDIE = 12,
    FX_ELECHIT = 13,
    FX_ELECDMG = 14,
    FX_ELECDIE = 15,
    FX_LIGHTHIT = 16,
    FX_LIGHTDMG = 17,
    FX_LIGHTDIE = 18,
    FX_ACIDHIT = 19,
    FX_ACIDDMG = 20,
    FX_ACIDDIE = 21,
    FX_EXPLODE = 22,
    FX_EXPSMALL = 23,
    FX_EXPBARREL = 24,
    FX_EXPPOISON = 25,
    FX_EXPPOISON2 = 26,
    FX_EXPPOISON3 = 27,
    FX_EXPRING = 28,
    FX_EXPCHEST = 29,
    FX_GENDEST = 30,
    FX_CHESTDEST = 31,
    FX_ITEMDEST = 32,
    FX_DESTSMOKE = 33,
    FX_START_MAGIC = 34,
    FX_MAGIC_FIRE = 35,
    FX_MAGIC_ELEC = 36,
    FX_MAGIC_LIGHT = 37,
    FX_MAGIC_ACID = 38,
    FX_SHIELD_FIRE = 39,
    FX_SHIELD_ELEC = 40,
    FX_SHIELD_LIGHT = 41,
    FX_SHIELD_ACID = 42,
    FX_MAGIC_THROW_FIRE = 43,
    FX_MAGIC_THROW_ELEC = 44,
    FX_MAGIC_THROW_LIGHT = 45,
    FX_MAGIC_THROW_ACID = 46,
    FX_HEALFOOD = 47,
    FX_HEALGOLD = 48,
    FX_HEALTRAP = 49,
    FX_HEALENEMY = 50,
    FX_MAGICHEAL = 51,
    FX_BREATHE_FIRE = 52,
    FX_BREATHE_ACID = 53,
    FX_BREATHE_ELEC = 54,
    FX_SHLDFX_ELEC = 55,
    FX_BOSS_BREATHE = 56,
    FX_LEVELUP_YEL = 57,
    FX_LEVELUP_BLU = 58,
    FX_LEVELUP_RED = 59,
    FX_LEVELUP_GRE = 60,
    FX_COMBO_SPHERE = 61,
    FX_COMBO_YEL = 62,
    FX_COMBO_BLU = 63,
    FX_COMBO_RED = 64,
    FX_COMBO_GRE = 65,
    FX_BLOCK = 66,
    FX_ENTER = 67,
    FX_BAG_THROW = 68,
    FX_BAG_HIT = 69,
    FX_GEM_ORANGE = 70,
    FX_GEM_RED = 71,
    FX_GEM_PURPLE = 72,
    FX_GEM_CYAN = 73,
    FX_GEM_GREEN = 74,
    FX_GEM_YELLOW = 75,
    FX_GEM_WHITE = 76,
    FX_GEM_BLACK = 77,
    FX_GET_GARG = 78,
    FX_GET_RUNE = 79,
    FX_SUICIDEEXP = 80,
    FX_GENFX1 = 81,
    FX_GENFX2 = 82,
    FX_GENFX3 = 83,
    FX_ALTHIT = 84,
    FX_ALTDIE = 85,
    FX_ENEATK1 = 86,
    FX_ENEATK2 = 87,
    FX_ENEDEATH1 = 88,
    FX_ENEDEATH2 = 89,
    FX_LEGEND1 = 90,
    FX_LEGEND2 = 91,
    FX_LEGENDHLD = 92,
    FX_LEGENDPRJ = 93,
    FX_WORLD_EXP = 94,
    FX_DEATH_HEALTH = 95,
    FX_DEATH_EXP = 96,
    FX_CUSTOM1 = 97,
    FX_CUSTOM_LAST = 217,
    MAXEFFECTTYPES = 218
} fx_type;

/* Damage class + modifier bitmask. `Effect.damagetype` combines a base class
 * (DMG_NORMAL..DMG_MAXTYPES) with modifier bits (DMG_KNOCKBACK and up). */
typedef enum DMG_TYPE {
    DMG_NORMAL = 0,
    DMG_FIRE = 1,
    DMG_ELEC = 2,
    DMG_LIGHT = 3,
    DMG_ACID = 4,
    DMG_MAXTYPES = 5,
    DMG_KNOCKBACK = 0x10,
    DMG_KNOCKDOWN = 0x20,
    DMG_BLOWNAWAY = 0x40,
    DMG_STUN = 0x80,
    DMG_KNOCKOVER = 0x100,
    DMG_MAGIC = 0x200,
    DMG_EXPLODE = 0x400,
    DMG_POISONGAS = 0x800,
    DMG_DEATHSTUN = 0x1000,
    DMG_SPIKE = 0x2000,
    DMG_GRABBED = 0x4000,
    DMG_THROWN = 0x8000,
    DMG_WHIRLWIND = 0x10000,
    DMG_ARROW = 0x20000,
    DMG_FBALL = 0x40000,
    DMG_3WAY = 0x80000,
    DMG_SUPER = 0x100000,
    DMG_REFLECT = 0x200000,
    DMG_5WAY = 0x400000,
    DMG_HEAL = 0x800000,
    DMG_NOHITFX = 0x1000000,
    DMG_TURBO = 0x2000000,
    DMG_STICKY = 0x4000000,
    DMG_BOSSHIT = 0x8000000,
    DMG_HAMMER = 0x10000000,
    DMG_RAPIDFIRE = 0x20000000,
    DMG_LOW = 0x40000000
} DMG_TYPE;

/*
 * Effect-definition table entry (Xbox `struct EFFECTHEADER`, 0x0C bytes).
 * This is the element type of the runtime EffectInfo[] table @0x80285018:
 * a resolved animation-tree pointer plus the per-def z-bias and alpha.
 */
typedef struct EffectHeader {
    struct atreeheader* atree; /* 0x00 resolved anim-tree for this def   */
    s32 zmod;                  /* 0x04 z-bias applied to the effect polys */
    s32 alpha;                 /* 0x08 base alpha / blend for the effect  */
} EffectHeader; /* size 0x0C */

/*
 * Live SFX effect record. One entry per active on-screen effect;
 * ProcessEffects walks the Effects[64] pool each frame.
 * Xbox `struct effect`, size 0xF0 -- GC layout verified identical.
 */
typedef struct Effect {
    f32 lightcolor[4];         /* 0x00 dynamic light RGBA emitted by fx   */
    f32 lightrad;              /* 0x10 dynamic light radius               */
    struct mbnode* node;       /* 0x14 owning scene node                  */
    atree atree;              /* 0x18 runtime animation tree (0x48)       */
    fx_type type;              /* 0x60 which effect kind (enum fx_type)   */
    s32 flags;                 /* 0x64 runtime state bits                 */
    f32 endtime;               /* 0x68 life timer / death time            */
    f32 maxtime;               /* 0x6c total lifetime                     */
    f32 minendtime;            /* 0x70 earliest allowed end time          */
    f32 morphtime;             /* 0x74 time to morph into fxmorph         */
    f32 webtime;               /* 0x78 web/link timer                     */
    f32 damagedelay;           /* 0x7c delay before damage is applied     */
    f32 vel[3];                /* 0x80 linear velocity                    */
    f32 pyrvel[3];             /* 0x8c pitch/yaw/roll angular velocity    */
    f32 colrad;                /* 0x98 collision radius                   */
    f32 mindp;                 /* 0x9c min dot-product for facing tests   */
    f32 weight;                /* 0xa0 gravity weight                     */
    f32 dragx;                 /* 0xa4 horizontal drag                    */
    f32 dragz;                 /* 0xa8 vertical drag                      */
    f32 damage;                /* 0xac damage dealt on hit                */
    f32 hitscale;              /* 0xb0 hit scaling factor                 */
    DMG_TYPE damagetype;       /* 0xb4 damage class + modifier bitmask    */
    f32 damageradius;          /* 0xb8 splash/AoE radius                  */
    s16 owner;                 /* 0xbc spawning entity index              */
    s16 fxhit;                 /* 0xbe fx spawned on hit (fx_type)        */
    s16 fxmorph;               /* 0xc0 fx to morph into                   */
    s16 fxmorph2;              /* 0xc2 second morph fx                    */
    s16 hitcount;              /* 0xc4 remaining hits                     */
    s16 debugcount;            /* 0xc6 debug counter                      */
    f32 fxfade;                /* 0xc8 fade rate                          */
    s32 hit_audio;             /* 0xcc sound id played on hit             */
    s32 wall_sound;            /* 0xd0 sound id played on wall impact     */
    struct polyinst* streak;   /* 0xd4 trailing streak poly instance      */
    f32 streakfwdmul;          /* 0xd8 streak forward multiplier          */
    f32 streakscale;           /* 0xdc streak width scale                 */
    struct mbnode* dmgdebug;   /* 0xe0 damage debug node                  */
    struct mbnode* targetnode; /* 0xe4 homing / attach target node        */
    s16 childfx;               /* 0xe8 child fx slot index (-1 = none)    */
    s16 id;                    /* 0xea unique effect id                   */
    struct item* additem;      /* 0xec item to spawn on completion        */
} Effect; /* size 0xF0 */

/*
 * Authoring/source effect-def struct (Xbox `struct EFFECTINFO`, 0x28 bytes):
 *   char desc[32];  int zmod;  int alpha;
 * The name string is resolved to an atree pointer at load time, producing the
 * runtime EffectHeader rows above; the GC EffectInfo[] global holds the
 * resolved EffectHeader form, so the source struct is documented here only.
 */

#endif /* GAME_EFFECT_H */

/* ---- end game/effect.h ---- */
/* ---- from game/player.h ---- */
#include "game/player.h"

/* ---- end game/player.h ---- */
/* ---- from game/mbnode.h ---- */
#ifndef GAME_MBNODE_H
#define GAME_MBNODE_H

/* types.h: already included above */

/* mbnode - one node of the MB scene graph (the handle every placed object,
 * player, enemy, critter and effect hangs its geometry from).
 *
 * The layout is the Xbox shell3D.pdb record `struct mbnode // Size=0x80
 * (Id=3249)` in research/xbox_symbols/misc.h, adopted here field for field.
 * Before this header the same record existed only as a partial file-local
 * view in src/game/sfx/sfx.c, so every other consumer addressed it with raw
 * byte offsets; those offsets are what pinned the layout on GameCube, and
 * each one below is annotated with the access that proves it:
 *
 *   mat[3][0..2]  0x30/0x34/0x38  the node's world translation row -
 *                 f32 stores in sfx.c (SfxSetNodePos), gauntworld.c
 *                 ProcessItemWobjs (WorldObj.nodeptr + 48/52/56) and player.c
 *                 do_players (PF(p->mbnode, 0x30..0x38, f32)).
 *   scale[0..2]   0x40/0x44/0x48  three consecutive f32 stores in sfx.c
 *                 (SfxScaleNode, which also divides by each parent's scale)
 *                 and gauntworld.c ProcessItems's see-thru overlay.
 *   alpha         0x53            gauntworld.c ProcessItemWobjs reads it as a u8
 *                 and feeds 255 - alpha to MBTreeSetAlpha.
 *   flags         0x60            u32 bit tests in sfx.c (`& 8`, `|= 0x10`),
 *                 gauntworld.c (`& 0x200`, `|= 2`).
 *   ambient_add   0x6A            s16; sfx.c's local view called this
 *                 `frame` from its own use as an animation counter - the
 *                 offset, width and signedness agree, only the name is the
 *                 PDB's rather than that reading.
 *   parent        0x74            gauntworld.c and player.c both load it as
 *                 the saved reparent target; sfx.c walks it.
 *   child         0x78            gauntworld.c EnemyPickupItem region.
 *   next          0x7C            sfx.c's recursive sibling walk called this
 *                 `sibling`; same offset and width.
 *
 * Fields with no GameCube access in this tree keep their PDB name and type
 * because the record is fully described by the PDB and its 0x80 stride is
 * what every consumer above assumes; they are not independently GC-verified.
 * `data` is the PDB's `union __unnamed` (Id=3248, a union of pointers to
 * ROMOBJECT, polyheader, blitinst and PSYS) and is left as a plain pointer
 * here: this tree has no declaration for any of those pointees. */
typedef struct mbnode {
    /* 0x00 */ f32 mat[4][4];      /* [3][0..2] is the world translation    */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;    /* sfx.c reads this as an anim frame     */
    /* 0x6C */ u32 index;
    /* 0x70 */ void* data;         /* PDB union: obj/poly/blit/psys         */
    /* 0x74 */ struct mbnode* parent;
    /* 0x78 */ struct mbnode* child;
    /* 0x7C */ struct mbnode* next;
} mbnode;                          /* sizeof == 0x80 */

#ifdef __MWERKS__
/* offset-exact size guard */
typedef char _mbnode_size_check[sizeof(struct mbnode) == 0x80 ? 1 : -1];
#endif

#endif /* GAME_MBNODE_H */

/* ---- end game/mbnode.h ---- */

#ifndef offsetof
#define offsetof(type, member) ((u32)&(((type*)0)->member))
#endif


/* skin-FX record packed by SetSkinFX, driven by ProcessSkinFX */
typedef struct SkinFx {
    /* 0x00 */ f32 endframe; /* frame count; <=0 = inactive          */
    /* 0x04 */ f32 frame;    /* current frame (starts at -rate)      */
    /* 0x08 */ f32 rate;     /* frames per vsync-pair                */
    /* 0x0C */ s32 base;     /* base frame selector                  */
    /* 0x10 */ s32 loops;    /* replay count                         */
    /* 0x14 */ f32 alpha;    /* applied alpha (999 = untouched)      */
} SkinFx;

/* def record hanging off the inline atree's animinfo (frame counts) */
struct fxanimdef {
    /* 0x00 */ u8 _00[32];
    /* 0x20 */ s16 nframes;
    /* 0x22 */ s16 rate;
};

/* The first sequence in an effect definition supplies the expansion time for
 * ordinary hit effects.  This is the Xbox/retail atree-header prefix; the
 * complete resource owns more fields after the sequence pointer. */
struct fxatreeseq {
    /* 0x00 */ char name[32];
    /* 0x20 */ s16 numframes;
    /* 0x22 */ s16 framerate;
};
struct fxatreeheader {
    /* 0x00 */ struct fxatreeseq* seq;
};

/* animinfo view of Effect.atree+4 (StartFXTree play-state fields) */
struct fxanim {
    /* 0x00 */ struct fxanimdef* def; /* = Effect+0x1C */
    /* 0x04 */ u8 _04[48];
    /* 0x34 */ s16 oneshot;           /* = Effect+0x50 */
    /* 0x36 */ s16 _36;
};

/* Some functions address the live pool THROUGH the def table (the original
 * emits EffectInfo+0xBA0-anchored code there): EffectInfo[248] is directly
 * followed by Effects[] in .bss, and those functions treat the pair as one
 * page struct. */
typedef struct EffectPage {
    EffectHeader info[248]; /* == EffectInfo            */
    Effect fx[64];          /* == Effects (at +0xBA0)   */
} EffectPage;

/* Authoring row consumed by InitEffects before it becomes EffectHeader. */
typedef struct EffectSourceInfoView {
    char desc[32];
    s32 zmod;
    s32 alpha;
} EffectSourceInfoView;
#define EFFECTS_POOL ((Effect*)&EffectInfo[248])

/* view of the fx .bss page with the per-enemy fx-type tables that sit
 * between the 218 def rows and the live pool (the original addresses both
 * tables and the pool as EffectInfo-relative field offsets) */
typedef struct EnemyFxPage {
    EffectHeader info[218]; /* 0x000                  */
    s32 deathfx[45];        /* +0xA38 (2616) per-enemy death fx type */
    s32 hitfx[45];          /* +0xAEC (2796) per-enemy hit fx type   */
    Effect fx[64];          /* +0xBA0 == Effects      */
} EnemyFxPage;
#define EFFECT_HEADER_OFFSET(kind, member) \
    ((kind) * sizeof(EffectHeader) + offsetof(EffectHeader, member))
/* per-element form that keeps EffectInfo+idx*240 as the CSE base so the
 * +0xBA0 pool offset folds into each store displacement (target shape) */
#define EFFECTS_POOL_AT(i) ((Effect*)((u8*)EffectInfo + (i) * 240 + 2976))
/* fully-flat scalar view: keeps every +0xBA0-based constant inside the store
 * displacement (no CSE of the +2976 term) */
#define FX_POOL_F32(i, off) (*(f32*)((u8*)EffectInfo + (i) * 240 + (off)))

/* Effect.atree is stored inline (0x48 bytes); root anode* is its first word */
#define ATREE_ROOT(e) ((e)->atree.root)

/* --- TU data --- */
/* the TU's .bss: defined here, laid out by first reference */
/* .bss objects are laid out by mwcc in REVERSE declaration order, so declare them
 * from the highest address down: the .o then has the real 0x80285018.. layout
 * (EffectInfo, death/hit tables, Effects pool at EffectInfo+0xBA0, gDeathFx) */
s32 gDeathFx[6];
Effect Effects[64];                     /* 0x80285BB8 */
s32 lbl_80285B04[45];                   /* per-enemy hit fx type */
s32 lbl_80285A50[45];                   /* per-enemy death fx type */
EffectHeader EffectInfo[218];           /* 0x80285018 */
extern s32 NumEffects;                         /* 0x80344BDC */
extern f32 gOneVector[4];                     /* 0x80127D10 */
extern f32 gIdentityMatrix[16];                   /* identity matrix */
extern f32 gFloorCollisionResult[16];                   /* floor-probe result matrix */
extern u32 gFrameTicks;                       /* frame delta */
extern s32 gChromeGoldTex;                       /* skinfx frame base A */
extern s32 gChromeSilverTex;                       /* skinfx frame base B */

/* --- MB / engine externs (fn_ names = symbols.txt identities) --- */
extern f32 NormalVector(f32* v);                                      /* normalize, ret len */
extern struct mbnode* gMBPreSceneRoot; /* fx scene root (flag 0x2000)     */
extern struct mbnode* gFxNodeRoot; /* fx scene root (flag 0x800)      */
extern struct mbnode* gSceneRoot; /* default fx scene root           */
extern s32 gLevelUpFx[4]; /* levelup fx type by player color (.data) */
extern s32 class_color[];  /* block-fx frame by player class  (.data) */
extern s32 fw_color[];   /* combo/magic FX definition page (.data) */
extern s32 gWallHitFx[5]; /* fx type by index (.data)               */
extern s32 gItemHitFx[];  /* fx type table A by index (.data)       */
extern s32 gItemHitFxAlt[];  /* fx type table B by index (.data)       */

/* item-archive buffers searched by InitCustomEffectSub (owned by items.c) */
extern void* sWeaponsBuf;   /* 0x80344970 */
extern void* sPowerupsBuf;  /* 0x8034496C */
extern void* sGoodWizObj;   /* 0x80344978 */
extern void* sItemFile1Buf; /* 0x80344974 */
extern s32 gBossRuneState;    /* in-world flag gating the boss rename    */
extern s32 gBossType;       /* current boss id (35 = STUMPL 'Q' skin)  */
extern s32 NumCustomEffects;    /* count of registered custom fx defs      */
extern Player gPlayers[];   /* player-record array, stride 0x335C      */
extern s32 gEffectIdCounter;    /* running effect-id counter               */
extern s32 gBossRuneBeamEffect;    /* tracked live-fx slot A (cleared on del) */
extern s32 gBossRuneEffect;    /* tracked live-fx slot B (cleared on del) */
extern s32 sItemFile1Handle;

/* forward decls (GC address order puts users first) */
/* ===== end shared preamble ===== */
/* ===== canonical declarations shared by every function of the TU ===== */
typedef struct EffectTexDef {
    char name[0x20];
    s32 a;
    s32 b;
} EffectTexDef;
void ErrorPrintf(const char *fmt, ...);
void CopyMat3(void *src, void *dst);
void CopyMat4(void *src, void *dst);
void MBTreeSetFlags(void *node, u32 flags, s32 recurse);
void MBTreeClearFlags(void *node, u32 flags, s32 recurse);
void MBTreeSetAmbientAdd(void *node, s32 value, s32 recurse);
void MBTreeSetAltTex(void *node, s32 sel, s32 frame, s32 recurse);
void MBTreeSetAlpha(void *node, s32 alpha, s32 recurse);
void MBTreeSetZsortAdd(void *node, s32 zmod, s32 recurse);
void MBTreeSetColor(void *node, s32 frame, s32 recurse);
void MBNodeSetParent(void *node, void *parent);
void MBNodeOrder(void *node, void *sibling);
void MBRemoveNode(void *node, s32 flag);
void WYawMat3(f32 ang, void *mat); /* arg order as the original's call sites evaluate it */
void WPitchMat3(f32 ang, void *mat);
void YawMat3(void *mat, f32 ang);
extern f32 gYAxis[3];
extern f32 gZAxis[3];
extern f32 gNegZAxis[3];
/* .data (0x80122088..): PDB names fw_color, light_color, pclr_idx, mclr_idx, EffectInfo, pyrvel */
s32 fw_color[6] = { 0xFFFF0000, 0xFF00FF00, 0xFF0000FF, 0xFFFFFF00, 0xFFFF00FF, 0xFF00FFFF };
f32 light_color[7][3] = {
    { 2.0f, 0.0f, 0.0f },
    { 0.0f, 2.0f, 0.0f },
    { 0.0f, 0.0f, 2.0f },
    { 2.0f, 2.0f, 0.0f },
    { 2.0f, 0.0f, 2.0f },
    { 0.0f, 2.0f, 2.0f },
    { 1.0f, 1.0f, 1.0f },
};
s32 pclr_idx[4] = { 3, 2, 0, 1 };
s32 mclr_idx[5] = { 6, 0, 6, 3, 1 };
EffectTexDef gEffectTexDefs[80] = {
    { "NULLFX", 0, 0 },
    { "SPARKS", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "HITDIE", 0xFFFFFF80, 96 },
    { "BLOODHIT", 0xFFFFFF80, 96 },
    { "BLOODDIE", 0xFFFFFF80, 96 },
    { "BLOODFX1", 0xFFFFFF80, 96 },
    { "BLOODFX1", 0xFFFFFF80, 96 },
    { "BLOODFX2", 0xFFFFFF80, 96 },
    { "BLOODFX2", 0xFFFFFF80, 96 },
    { "FIREHIT", 0xFFFFFF80, 96 },
    { "FIREHIT", 0xFFFFFF80, 96 },
    { "FIREDIE", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "ELECDIE", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "LIGHTDIE", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "HITCOL", 0xFFFFFF80, 96 },
    { "ACIDDIE", 0xFFFFFF80, 96 },
    { "EXPLOSION", 0xFFFFFF80, 0 },
    { "EXPSMALL", 0xFFFFFF80, 0 },
    { "EXPLOSION", 0xFFFFFF80, 0 },
    { "POISONEXP1", 0xFFFFFF80, 0 },
    { "POISONEXP2", 0xFFFFFF80, 0 },
    { "POISONEXP3", 0xFFFFFF80, 0 },
    { "EXPRING", 0xFFFFFF80, 0 },
    { "EXPCHEST", 0xFFFFFF80, 0 },
    { "GENDEST", 0xFFFFFF80, 0 },
    { "CHESTDEST", 0xFFFFFF80, 0 },
    { "CHESTDEST", 0xFFFFFF80, 0 },
    { "DESTSMOKE", 0xFFFFFF80, 0 },
    { "MAGICFX", 0, 0 },
    { "MP_FIRE", 0xFFFFFF80, 0 },
    { "MP_ELEC", 0xFFFFFF80, 0 },
    { "MP_LIGHT", 0xFFFFFF80, 0 },
    { "MP_ACID", 0xFFFFFF80, 0 },
    { "MS_FIRE", 0xFFFFFF80, 0 },
    { "MS_ELEC", 0xFFFFFF80, 0 },
    { "MS_LIGHT", 0xFFFFFF80, 0 },
    { "MS_ACID", 0xFFFFFF80, 0 },
    { "POT_RED_TW", 0xFFFFFF80, 0 },
    { "POT_BLU_TW", 0xFFFFFF80, 0 },
    { "POT_YEL_TW", 0xFFFFFF80, 0 },
    { "POT_GRE_TW", 0xFFFFFF80, 0 },
    { "LEVELUP_RED", 0xFFFFFF80, 0 },
    { "LEVELUP_YEL", 0xFFFFFF80, 0 },
    { "LEVELUP_BLU", 0xFFFFFF80, 0 },
    { "LEVELUP_GRE", 0xFFFFFF80, 0 },
    { "MAGICHEALTH", 0xFFFFFF80, 0 },
    { "FIREBREATHE", 0, 0 },
    { "ACIDBREATHE", 0, 0 },
    { "ELECBREATHE", 0, 0 },
    { "L_SHLD_ACTIVE", 0, 0 },
    { "BOSS_BREATHE", 0, 0 },
    { "LEVELUP_YEL", 0xFFFFFE00, 0 },
    { "LEVELUP_BLU", 0xFFFFFE00, 0 },
    { "LEVELUP_RED", 0xFFFFFE00, 0 },
    { "LEVELUP_GRE", 0xFFFFFE00, 0 },
    { "COMBO_SPH", 0xFFFFFE00, 0 },
    { "COMBO_YEL", 0xFFFFFE00, 0 },
    { "COMBO_BLU", 0xFFFFFE00, 0 },
    { "COMBO_RED", 0xFFFFFE00, 0 },
    { "COMBO_GRN", 0xFFFFFE00, 0 },
    { "BLOCKFX", 0xFFFFFE00, 0 },
    { "STARTFX", 0xFFFFFE00, 0 },
    { "BAG_THROW", 0, 0 },
    { "BAG_HIT", 0, 0 },
    { "GETGEMORANGE", 0xFFFFFE00, 0 },
    { "GETGEMRED", 0xFFFFFE00, 0 },
    { "GETGEMPURPLE", 0xFFFFFE00, 0 },
    { "GETGEMBLUE", 0xFFFFFE00, 0 },
    { "GETGEMGREEN", 0xFFFFFE00, 0 },
    { "GETGEMYELLOW", 0xFFFFFE00, 0 },
    { "GETGEMWHITE", 0xFFFFFE00, 0 },
    { "GETGEMBLACK", 0xFFFFFE00, 0 },
    { "GETGARG", 0xFFFFFE00, 0 },
    { "GETRUNE", 0xFFFFFE00, 0 },
};
s32 gWallHitFx[5] = { 1, 10, 13, 16, 19 };
s32 gItemHitFx[5] = { 2, 11, 14, 17, 20 };
s32 gItemHitFxAlt[5] = { 3, 12, 15, 18, 21 };
s32 lbl_80122DD4[5] = { 4, 11, 14, 17, 20 };
s32 lbl_80122DE8[5] = { 5, 12, 15, 18, 21 };
s32 lbl_80122DFC[5] = { 84, 11, 14, 17, 20 };
s32 lbl_80122E10[5] = { 85, 12, 15, 18, 21 };
s32 lbl_80122E24[5] = { 35, 35, 36, 37, 38 };
s32 lbl_80122E38[5] = { 43, 43, 44, 45, 46 };
s32 lbl_80122E4C[5] = { 39, 39, 40, 41, 42 };
s32 gLevelUpFx[4] = { 57, 58, 59, 60 };
s32 lbl_80122E70[5] = { 62, 63, 64, 65, 61 };
s32 lbl_80122E84[5] = { 0, 0, 0, 0, 17 };
f32 lbl_80122E98[3] = { 31.415926f, 0.0f, 0.0f };
extern struct atreeheader *FamiliarSpit[];
void *MBNewNode(void *parent, void *mat, s32 flag);
void *MBNewPoly(void *ctx, s32 type, s32 tex, f32 *verts);
void MBPolyInstSetColorAlpha(void *p, u32 color, s32 alpha);
void MBPolyInstUpdateVerts(void *p, s32 nverts, f32 *verts);
void MBRemovePolyInst(void *p);
void *MBOX_NewObject(const char *name, void *matrix, void *parent, u32 flags);
s32 MBOX_FindTexture_Sub(char *name, void *out, s32 a, s32 b, s32 flag);
void *AtreeMatch(void *buf, char *name, s32 flag);
void AtreeDelete(void *atree);
s32 InLevel(char *name);
s32 FindTexMod(void *buf, char *name, s32 flag);
void PitchVec3(void *v, void *out, f32 ang);
void YawVec3(void *v, void *out, f32 ang);
f32 Random(f32 range);
s32 Round(f32 x, f64 unused1, f64 unused2); /* extra args: needed for the original's f2/f3 constant allocation */
f32 acosf(f32 x);
f32 atan2(f32 y, f32 x);
int msgPost(int idx, int param, void *str);
int strcmp(const char *, const char *);
int sprintf(char *, const char *, ...);
s32 StartFXSub(s32 type, f32 *pos, s32 fla, s32 flb, f32 vol);
s32 StartFXTree(void *hdr, f32 *pos, s32 fla, s32 flb, f32 vol);
void *AtreeInit(void *hdr, void *atree, s32 a, s32 b);
void *AtreeInitSub(void *hdr, void *atree, s32 a, u32 flb, s32 b);
void DmgFxNodeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d);
void DoProcessSkinFX(f32 *arg0, s32 arg1, u8 *arg2);
s32 DeleteEffect(s32 idx, s32 mode);
void ChangeEffect(s32 idx, s32 type, s32 newflags);
s32 SfxSkipItem_80096FF4(u8 *p, u32 a, u32 b);
struct StreakUpdateEffect;
struct ParentedNode;
void UpdateFXStreak(struct StreakUpdateEffect *obj, f32 *off);
s32 SfxDeleteParentedSub(s32 idx, struct ParentedNode *node, s32 n, s32 mode);
void SfxSetPhysics(s32 idx, f32 *a, f32 *b, f32 x, f32 y);
s32 InitCustomEffectSub(void *hdr, char *name, s32 zmod, s32 alpha, s32 err);
s32 FindEffectIdx(void);
void ZeroEffect(s32 idx);
u32 FloorCollide(void *pos, void *obj, s32 flag, s32 mode, f32 radius, f32 dy1, f32 dy2);
void AudioEffect(s32 evt, f32 *pos);
void MBPsysFlame(s32 a, void *node, f32 *dir, f32 t, f32 x, f32 y);
extern f32 gClockTime;
/* ===== end canonical declarations ===== */

/* ===== auto/text_800911C8.c ===== */
#pragma push
/* Functions from 0x800911C8 to 0x80091210, found by decomp-toolkit. */
#include "common.h"

void SetSkinFX(void *arg0, s32 arg1, s32 arg2, s32 arg3, f32 farg0) {
    (void)EffectInfo;
    (void)lbl_80285A50;
    (void)lbl_80285B04;
    (void)Effects;
    M2C_FIELD(arg0, f32 *, 0) = (f32) arg2;
    M2C_FIELD(arg0, f32 *, 4) = (f32) -farg0;
    M2C_FIELD(arg0, f32 *, 8) = farg0;
    M2C_FIELD(arg0, s32 *, 0xC) = arg1;
    M2C_FIELD(arg0, s32 *, 0x10) = arg3;
    M2C_FIELD(arg0, f32 *, 0x14) = (f32) 999.0f;
}
#pragma pop

/* ===== auto/text_80091210.c ===== */
#pragma push
#pragma exceptions on

extern u32 gFrameTicks;
s32 ProcessSkinFX(f32 *arg0, s32 arg1, s32 arg2) {
    if (arg0[0] > 0.0f) {
        arg0[1] += arg0[2] * (f32)(gFrameTicks >> 1);
        if (arg0[1] >= arg0[0]) {
            if (*(s32 *)&arg0[4] != 0) {
                arg0[1] = 0.0f;
                (*(s32 *)&arg0[4])--;
            } else {
                arg0[0] = 0.0f;
            }
        }
        DoProcessSkinFX((f32 *)arg0, arg1, (u8 *)arg2);
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_800912B4.c ===== */
#pragma push
extern s32 gChromeGoldTex;
extern s32 gChromeSilverTex;
#pragma exceptions on
#pragma optimize_for_size on
void DoProcessSkinFX(f32 *arg0, s32 arg1, u8 *arg2) {
    s32 saved = 0;
    s32 v;
    s32 off;

    if (arg2 != NULL) {
        saved = *(s32 *)(arg2 + 0x60);
        *(s32 *)(arg2 + 0x60) |= 0x10;
    }
    if (arg0[0] > 0.0f) {
        v = ((s32 *)arg0)[3];
        if (v == gChromeSilverTex || v == gChromeGoldTex) {
            off = -3;
        } else {
            off = -4;
        }
        MBTreeSetAltTex((void *)arg1, off, v + (s32)arg0[1], 1);
        MBTreeSetAmbientAdd((void *)arg1, (s32)arg0[5], 1);
    } else {
        MBTreeSetAltTex((void *)arg1, -1, 0, 1);
        MBTreeSetAmbientAdd((void *)arg1, 0, 1);
    }
    if (arg2 != NULL) {
        *(s32 *)(arg2 + 0x60) = saved;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800913A0.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
u8 *DmgFxConeAdd(s32 arg0, f32 *pos, s32 arg2, f32 a, f32 b, f32 c, f32 d) {
    u8 *obj;
    s32 flags;
    f32 va;
    f32 vb;

    vb = b;
    flags = 0x401808;
    va = a;
    if (0.0 == a) {
        vb = va = 0.01f;
        flags |= 1;
    }
    obj = MBOX_NewObject((char *)"COLCYL", 0, (void *)arg0, flags);
    *(f32 *)(obj + 0x30) = pos[0];
    *(f32 *)(obj + 0x34) = pos[1];
    *(f32 *)(obj + 0x38) = pos[2];
    DmgFxNodeUpdate(obj, 1, va, vb, c, d);
    if (flags & 1) {
        MBTreeSetFlags(obj, 1, 0);
    }
    if (arg2 > 0) {
        MBTreeSetAlpha(obj, arg2, 0);
    }
    return obj;
}
#pragma pop

/* ===== auto/text_80091488.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
u8 *DmgFxCircleAdd(s32 arg0, f32 *pos, s32 arg2, f32 a, f32 c, f32 d) {
    u8 *obj;
    s32 flags;
    f32 va;
    f32 vb;

    vb = a;
    flags = 0x401808;
    va = a;
    if (0.0 == a) {
        vb = va = 0.01f;
        flags |= 1;
    }
    obj = MBOX_NewObject((char *)"COLCIR", 0, (void *)arg0, flags);
    *(f32 *)(obj + 0x30) = pos[0];
    *(f32 *)(obj + 0x34) = pos[1];
    *(f32 *)(obj + 0x38) = pos[2];
    DmgFxNodeUpdate(obj, 1, va, vb, c, d);
    if (flags & 1) {
        MBTreeSetFlags(obj, 1, 0);
    }
    if (arg2 > 0) {
        MBTreeSetAlpha(obj, arg2, 0);
    }
    return obj;
}
#pragma pop

/* ===== auto/text_80091570.c ===== */
#pragma push
void DmgFxConeUpdate(void) {
    M2C_UNK DmgFxNodeUpdate();
    DmgFxNodeUpdate();
}
#pragma pop

/* ===== auto/text_80091590.c ===== */
#pragma push
void DmgFxCircleUpdate(u8 *obj, s32 flag, f32 r) {
    DmgFxNodeUpdate(obj, flag, r, r, 0.0f, 0.0f);
}
#pragma pop

/* ===== auto/text_800915BC.c ===== */
#pragma push
typedef struct DmgFxNode {
    f32 mtx[4][4];
    f32 scale[3];
    u8 pad4C[0x60 - 0x4C];
    s32 flags;
    u8 pad64[0x74 - 0x64];
    struct DmgFxNode *parent;
} DmgFxNode;

static inline void fn_800915BC_setScale(u8 *obj, f32 x, f32 y, f32 z) {
    *(f32 *)(obj + 0x40) = x;
    *(f32 *)(obj + 0x44) = y;
    *(f32 *)(obj + 0x48) = z;
}


static inline void fn_800915BC_setScaleXZ(u8 *obj, f32 xy, f32 z) {
    f32 s;
    f32 t;

    s = xy;
    t = z;
    s *= 0.01;
    t *= 0.01;
    fn_800915BC_setScale(obj, s, s, t);
}

static inline void fn_800915BC_getParentScale(u8 *obj, f32 *x, f32 *y, f32 *z) {
    u8 *p;

    *x = 1.0f;
    *y = 1.0f;
    *z = 1.0f;
    for (p = *(u8 **)(obj + 0x74); p != NULL; p = *(u8 **)(p + 0x74)) {
        if (*(s32 *)(p + 0x60) & 8) {
            *x *= *(f32 *)(p + 0x40);
            *y *= *(f32 *)(p + 0x44);
            *z *= *(f32 *)(p + 0x48);
        }
    }
}

#define gIdentityMatrix ((u8 *)gIdentityMatrix)
#pragma exceptions on
#pragma optimize_for_size on
void DmgFxNodeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d) {
    f32 sx;
    f32 sy;
    f32 sz;

    if (obj != NULL) {
        fn_800915BC_setScaleXZ(obj, a, b);
        if (flag != 0) {
            CopyMat3(gIdentityMatrix, obj);
            WYawMat3(d, obj);
            WPitchMat3(c, obj);
            fn_800915BC_getParentScale(obj, &sx, &sy, &sz);
            if (0.0 != sx) {
                *(f32 *)(obj + 0x40) /= sx;
            }
            if (0.0 != sy) {
                *(f32 *)(obj + 0x44) /= sy;
            }
            if (0.0 != sz) {
                *(f32 *)(obj + 0x48) /= sz;
            }
            MBTreeClearFlags(obj, 1, 0);
        } else {
            MBTreeSetFlags(obj, 1, 0);
        }
    }
}
#pragma optimize_for_size reset
#undef gIdentityMatrix
#pragma pop

/* DmgFxUpdate (PDB: SFX.OBJ, 0x5D bytes on Xbox): static in the original, only
 * ever inlined into ProcessEffects, so the GameCube DOL has no body for it (the
 * linker strips this copy). It is compiled here, between DmgFxNodeUpdate and
 * DmgFxAdd, which is where its -1.0 / 0.5 constants sit in the .sdata2 pool. */
static void DmgFxUpdate(Effect *e, f32 radius)
{
    if (e->dmgdebug != NULL && (e->flags & 0x20)) {
        f32 scale = (f32)(0.01 * radius);
        f32 mid = e->mindp <= -1.0 ? scale : 0.5 * scale;

        e->dmgdebug->scale[0] = scale;
        e->dmgdebug->scale[1] = mid;
        e->dmgdebug->scale[2] = scale;
    }
}

/* ===== auto/text_80091700.c ===== */
#pragma push
#pragma optimize_for_size on
#define Effects ((u8 *)Effects)

#pragma optimize_for_size on
void DmgFxAdd(s32 arg0) {
    u8 *p;
    u8 *obj;
    s32 n;
    s32 flags;
    f32 scale;
    f32 angle;
    f32 r;
    f64 step;

    p = Effects + arg0 * 0xF0;
    flags = 0x401808;
    if ((*(s32 *)(p + 0x64) & 0x20) && *(f32 *)(p + 0x9C) > (-1.0)) {
        r = acosf(*(f32 *)(p + 0x9C));
        n = Round(0.31830988614222805 * (180.0 * r) / 15.0, 180.0, 0.31830988614222805) * 2;
        scale = 0.01 * *(f32 *)(p + 0x98);
        if (n & 1) {
            angle = 0.2617994f;
            *(u8 **)(p + 0xE0) = MBOX_NewObject((char *)"COLARC", 0, (void *)(*(s32 *)(p + 0x14)), flags);
            n--;
        } else {
            angle = 0.1308997f;
            *(u8 **)(p + 0xE0) = MBOX_NewObject(NULL, 0, (void *)(*(s32 *)(p + 0x14)), flags);
        }
        *(f32 *)(*(u8 **)(p + 0xE0) + 0x40) = scale;
        *(f32 *)(*(u8 **)(p + 0xE0) + 0x44) = 0.5 * scale;
        *(f32 *)(*(u8 **)(p + 0xE0) + 0x48) = scale;
        step = 0.26179938783333334;
        while (n != 0) {
            YawMat3(MBOX_NewObject((char *)"COLARC", 0, (void *)(*(s32 *)(p + 0xE0)), flags), angle);
            YawMat3(MBOX_NewObject((char *)"COLARC", 0, (void *)(*(s32 *)(p + 0xE0)), flags), -angle);
            n -= 2;
            angle += step;
        }
        return;
    }
    if (*(s32 *)(p + 0x64) & 0x20) {
        scale = 0.0001f;
    } else {
        scale = 0.01 * *(f32 *)(p + 0x98);
    }
    obj = MBOX_NewObject((char *)"COLCIR", 0, (void *)(*(s32 *)(p + 0x14)), flags);
    *(f32 *)(obj + 0x40) = scale;
    *(f32 *)(obj + 0x44) = scale;
    *(f32 *)(obj + 0x48) = scale;
    *(u8 **)(p + 0xE0) = obj;
}
#pragma scheduling reset
#undef Effects
#pragma pop

/* ===== auto/text_800918AC.c ===== */
#pragma push
/* Functions from 0x800918AC to 0x8009190C, found by decomp-toolkit. */
#include "common.h"
typedef struct Vec3 {
    f32 x;
    f32 y;
    f32 z;
} Vec3;

typedef struct LightFxEffect {
    /* 0x00 */ u8 unk_0x0[0x60];
    /* 0x60 */ Vec3 lightcolor;
    /* 0x6C */ u8 unk_0x6C[4];
    /* 0x70 */ f32 lightrad;
    /* 0x74 */ u8 unk_0x74[0x7C];
} LightFxEffect;

typedef struct LightFxPool {
    /* 0x000 */ u8 unk_0x0[0xB40];
    /* 0xB40 */ LightFxEffect effects[1];
} LightFxPool;

#define EffectInfo (*(LightFxPool *)EffectInfo)
#define gOneVector (*(Vec3 *)gOneVector)

void SfxSetLight(s32 arg0, Vec3 *arg1, f32 arg2) {
    LightFxPool *data = &EffectInfo;

    if (arg0 < 0) {
        return;
    }
    data->effects[arg0].lightrad = arg2;
    if (arg1 != NULL) {
        data->effects[arg0].lightcolor.x = arg1->x;
        data->effects[arg0].lightcolor.y = arg1->y;
        data->effects[arg0].lightcolor.z = arg1->z;
    } else {
        data->effects[arg0].lightcolor.x = gOneVector.x;
        data->effects[arg0].lightcolor.y = gOneVector.y;
        data->effects[arg0].lightcolor.z = gOneVector.z;
    }
}
#undef EffectInfo
#undef gOneVector
#pragma pop

/* ===== auto/text_8009190C.c ===== */
#pragma push
#pragma exceptions on
typedef struct HealFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0xF0 - 0x18];
} HealFxEffect;

#define Effects ((HealFxEffect *)Effects)
#pragma optimize_for_size on
s32 StartHealFx(u8 *arg1, s32 arg0) {
    s32 ret;
    s32 idx;
    HealFxEffect *p;

    ret = -1;
    if (arg0 >= 0) {
        idx = StartFXSub(arg0, (f32 *)((s32)(arg1 + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            p = &Effects[idx];
            if (arg1 != NULL) {
                CopyMat3((void *)((s32)arg1), (void *)p->node);
            }
        }
    }
    return ret;
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_8009198C.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} DeathFxHeader;

typedef struct {
    u8 pad0[0x14];
    s32 node;
    s32 *atree;
    u8 pad1C[0x44];
    s32 type;
    u8 pad64[0xC];
    f32 minendtime;
    u8 pad74[0x7C];
} DeathFxEffect;

typedef struct {
    DeathFxHeader entries[0xDA];
    u8 padA38[0xBA0 - 0xA38];
    DeathFxEffect slots[1];
} DeathFxPool;

#define EffectInfo ((u8 *)EffectInfo)

static inline s32 SoundPlayInline(DeathFxPool *t, s32 snd, s32 flags) {
    s32 idx = -1;
    DeathFxHeader *entry;

    if (snd < 0 || snd >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", snd);
        return -1;
    }
    entry = &t->entries[snd];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, 0, 0, flags | 0x800, 10.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = snd;
        }
    }
    return idx;
}

static inline void SoundAttachInline(DeathFxPool *t, s32 idx, s32 arg0) {
    if (idx >= 0) {
        DeathFxEffect *s = (DeathFxEffect *)((u8 *)&t->slots[0] + idx * sizeof(DeathFxEffect));
        MBNodeSetParent((void *)s->node, (void *)arg0);
        if (s->atree != 0) {
            MBTreeSetFlags((void *)*s->atree, 0x10, 0);
        }
    }
}

s32 StartDeathFX(s32 arg0, s32 arg1, s32 arg2) {
    s32 snd;
    s32 idx;
    DeathFxPool *t = (DeathFxPool *)EffectInfo;

    snd = (arg1 == 2) ? 0x60 : 0x5F;
    idx = SoundPlayInline(t, snd, arg2);

    SoundAttachInline(t, idx, arg0);
    t->slots[idx].minendtime = 0.5 + gClockTime;
    return idx;
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_80091AC0.c ===== */
#pragma push
#pragma exceptions on
typedef struct GenHitFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0xF0 - 0x18];
} GenHitFxEffect;

#define EffectInfo ((u8 *)EffectInfo)
#pragma optimize_for_size on
s32 StartGenHitFx(u8 *arg0, s32 arg1, s32 arg2) {
    u8 *t = EffectInfo;
    s32 ret;
    s32 id;
    s32 idx;
    GenHitFxEffect *p;

    ret = -1;
    if (arg1 < 0) {
        arg1 = 0;
    }
    if (arg2 != 0) {
        s32 v = ((s32 *)(t + 0xA38))[arg1];
        id = v;
        if (v < 0 && (arg1 < 0 || arg1 == 1 || arg1 == 4)) {
            id = 0x1E;
        }
    } else {
        id = ((s32 *)(t + 0xAEC))[arg1];
    }
    if (id >= 0) {
        idx = StartFXSub(id, (f32 *)((s32)(arg0 + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            p = &((GenHitFxEffect *)(t + 0xBA0))[idx];
            if (arg0 != NULL) {
                CopyMat3((void *)((s32)arg0), (void *)p->node);
            }
        }
    }
    return ret;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80091B98.c ===== */
#pragma push
typedef struct EnemyDeathFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} EnemyDeathFxHeader;

typedef struct EnemyDeathFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0x60 - 0x18];
    s32 type;
    u32 flags;
    u8 pad_0x68[0x74 - 0x68];
    f32 morphtime;
    u8 pad_0x78[0x7C - 0x78];
    f32 damagedelay;
    f32 vel_x;
    f32 vel_y;
    f32 vel_z;
    u8 pad_0x8C[0x98 - 0x8C];
    f32 colrad;
    u8 pad_0x9C[0xA0 - 0x9C];
    f32 weight;
    u8 pad_0xA4[0xAC - 0xA4];
    f32 damage;
    u8 pad_0xB0[0xB4 - 0xB0];
    s32 damagetype;
    f32 damageradius;
    s16 owner;
    u8 pad_0xBE[0xC0 - 0xBE];
    s16 fxmorph;
    s16 fxmorph2;
    u8 pad_0xC4[0xF0 - 0xC4];
} EnemyDeathFxEffect;

typedef struct EnemyDeathFxVec {
    f32 x, y, z;
} EnemyDeathFxVec;

typedef struct EnemyDeathFxPool {
    EnemyDeathFxHeader subs[0xDA];
    u8 pad_0xA38[0xBA0 - 0xA38];
    EnemyDeathFxEffect ents[1];
} EnemyDeathFxPool;

#define EffectInfo (*(EnemyDeathFxPool *)EffectInfo)

static inline s32 fn_80091B98_play(s32 sound, s32 arg1, s32 arg2, s32 arg3) {
    EnemyDeathFxPool *data = &EffectInfo;
    s32 idx = -1;
    EnemyDeathFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_80091B98_setpos(EnemyDeathFxPool *data, s32 idx, f32 *pos) {
    EnemyDeathFxEffect *ent;
    if (idx >= 0) {
        ent = &data->ents[idx];
        {
            f32 a = atan2(pos[0], pos[2]);
            ent->vel_x = pos[0];
            ent->vel_y = pos[1];
            ent->vel_z = pos[2];
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->weight = 0.0f;
        ent->colrad = 3.0f;
    }
}


static inline void fn_80091B98_scale(EnemyDeathFxVec *dst, EnemyDeathFxVec *src, f64 s) {
    dst->x = s * src->x;
    dst->y = s * src->y;
    dst->z = s * src->z;
}

static inline EnemyDeathFxVec fn_80091B98_scaled(EnemyDeathFxVec *v, f64 s) {
    EnemyDeathFxVec r;
    r.x = s * v->x;
    r.y = s * v->y;
    r.z = s * v->z;
    return r;
}

static inline void fn_80091B98_setposv(EnemyDeathFxPool *data, s32 idx, EnemyDeathFxVec pos) {
    EnemyDeathFxEffect *ent;
    if (idx >= 0) {
        ent = &data->ents[idx];
        {
            f32 a = atan2(pos.x, pos.z);
            ent->vel_x = pos.x;
            ent->vel_y = pos.y;
            ent->vel_z = pos.z;
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->weight = 0.0f;
        ent->colrad = 3.0f;
    }
}

static inline void fn_80091B98_applyflags(EnemyDeathFxEffect *ent, s32 flags) {
    if ((flags & 0xF) >= 5) {
        flags &= ~0xC;
    }
    ent->damage = 50.0f;
    ent->damagetype = flags;
    ent->damageradius = 0.0f;
    ent->damagedelay = 0.0f;
    ent->owner = 0;
}

static inline void fn_80091B98_setflags(EnemyDeathFxPool *data, s32 idx, s32 flags) {
    if (idx >= 0) {
        fn_80091B98_applyflags(&data->ents[idx], flags);
    }
}



static inline s32 fn_80091B98_playd(EnemyDeathFxPool *data, s32 sound, s32 arg1, s32 arg2, s32 arg3, f32 vol) {
    EnemyDeathFxHeader *sub = &data->subs[sound];
    s32 idx = -1;
    u32 handle = sub->atree;

    if (handle != 0) {
        idx = StartFXTree((void *)handle, (f32 *)arg1, arg2, arg3, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_80091B98_move(EnemyDeathFxPool *data, s32 idx, f32 *pos) {
    EnemyDeathFxEffect *ent;
    s32 i;

    if (idx >= 0) {
        ent = &data->ents[idx];
        {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            for (i = 0; i < 3; i++) {
                (&ent->vel_x)[i] = pos[i];
            }
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->weight = 0.0f;
        ent->colrad = 3.0f;
    }
}

static inline void SetEnemyDeathParams_91B98(u8 *base, s32 idx, s32 tf) {
    if (idx >= 0) {
        u8 *mp = base + idx * 240;
        mp = mp + 2976;
        if ((tf & 15) >= 5) {
            tf &= ~0xC;
        }
        *(f32 *)(mp + 0xAC) = 50.0f;
        *(s32 *)(mp + 0xB4) = tf;
        *(f32 *)(mp + 0xB8) = 0.0f;
        *(f32 *)(mp + 0x7C) = 0.0f;
        *(s16 *)(mp + 0xBC) = 0;
    }
}

#pragma optimize_for_size on
#pragma opt_propagation off
s32 StartEnemyDeathFX(u8 *en) {
    u8 *base = (u8 *)&EffectInfo;
    s32 idx;
    u8 *ep;
    u8 *q = base + 1056;
    u8 *fxp;
    s32 off;
    s32 node;
    f32 yaw;
    f32 v[5];
    f32 *vp = &v[2];
    u32 flags;

    ep = en;
    flags = 0x8C01;
    idx = -1;
    if (*(void **)q == 0) {
        goto done;
    }
    idx = -1;
    if (*(void **)q != 0 &&
        (idx = StartFXTree((void *)(*(u32 *)q), (f32 *)((s32)(ep + 48)), flags, 0x20800, 0.0f)) >= 0) {
        off = idx * 240;
        fxp = base;
        fxp += off;
        node = *(s32 *)(fxp += 2996);
        MBTreeSetZsortAdd((void *)node, *(s32 *)(q + 4), 1);
        MBTreeSetAlpha((void *)(*(s32 *)fxp), *(s32 *)(q + 8), 1);
        fxp = base + off;
        *(s32 *)(fxp + 3072) = 88;
    }
    v[2] = (f32)(20.0 * *(f32 *)(ep + 32));
    v[3] = (f32)(20.0 * *(f32 *)(ep + 36));
    v[4] = (f32)(20.0 * *(f32 *)(ep + 40));
    if (idx >= 0) {
        u8 *e;
        q = base + idx * 240;
        q += 2976;
        e = q;
        yaw = vp[2];
        yaw = atan2(vp[0], yaw);
        *(f32 *)(e + 0x80) = vp[0];
        *(f32 *)(e + 0x84) = vp[1];
        *(f32 *)(e + 0x88) = vp[2];
        if (*(void **)(e + 0x14) != 0) {
            YawMat3((void *)(*(s32 *)(e + 0x14)), yaw);
        }
        *(f32 *)(e + 0xA0) = 0.0f;
        *(f32 *)(e + 0x98) = 3.0f;
    }
    SetEnemyDeathParams_91B98(base, idx, 0x100020);
    if (idx >= 0) {
        u8 *r = base + idx * 240;
        *(s16 *)(r + 2976 + 0xC0) = 89;
        *(s16 *)(r + 2976 + 0xC2) = -1;
        *(s32 *)(r + 2976 + 0x64) |= 0x4000;
        *(f32 *)(r + 2976 + 0x74) = 3.0f;
    }
done:
    return idx;
}
#pragma opt_propagation reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80091D50.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} GenFxHeader;

typedef struct {
    s32 node;
    u8 pad4[0x48];
    s32 type;
    u8 pad50[0xA0];
} GenFxEffect;

typedef struct {
    GenFxHeader entries[0xDA];
    u8 padA38[0xBB4 - 0xA38];
    GenFxEffect slots[1];
} GenFxPool;

#define EffectInfo ((u8 *)EffectInfo)

static inline s32 SoundPlayInline_80091D50(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 idx = -1;
    GenFxHeader *entry;

    if (arg0 < 0 || arg0 >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", arg0);
        return -1;
    }
    entry = &t->entries[arg0];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = arg0;
        }
    }
    return idx;
}

s32 StartEnemyAtkFX(s32 arg0, s32 arg1) {
    GenFxPool *t = (GenFxPool *)EffectInfo;

    if (t->entries[arg1 + 0x56].atree == 0) {
        return -1;
    }
    return SoundPlayInline_80091D50(arg1 + 0x56, arg0, 0, 0x800);
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_80091E34.c ===== */
#pragma push
#pragma exceptions on


#define EffectInfo ((u8 *)EffectInfo)

static inline s32 SoundPlayInline_80091E34(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 idx = -1;
    GenFxHeader *entry;

    if (arg0 < 0 || arg0 >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", arg0);
        return -1;
    }
    entry = &t->entries[arg0];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = arg0;
        }
    }
    return idx;
}

s32 StartGenFX(s32 arg0, s32 arg1) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 result;
    s32 i;

    if (arg1 < 1 || arg1 > 3) {
        return -1;
    }
    i = arg1 - 1;
    if (t->entries[i + 0x51].atree == 0) {
        return -1;
    }
    result = SoundPlayInline_80091E34(arg1 + 0x50, arg0, 0, 0x800);
    return result;
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_80091F34.c ===== */
#pragma push
#pragma exceptions on


#define EffectInfo ((u8 *)EffectInfo)

static inline s32 SoundPlayInline_80091F34(GenFxPool *t, s32 id, s32 arg1, s32 arg2, s32 arg3) {
    s32 idx = -1;
    GenFxHeader *entry;

    if (id < 0 || id >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", id);
        return -1;
    }
    entry = (GenFxHeader *)t + id;
    if (entry->atree) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = id;
        }
    }
    return idx;
}

s32 StartGemFX(s32 arg0, s32 arg1) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 flags = 0x80880;

    if (arg1 == 0x400) {
        return SoundPlayInline_80091F34(t, 0x4F, arg0, 0, flags);
    }
    if (arg1 == 0x100) {
        return SoundPlayInline_80091F34(t, 0x4E, arg0, 0, flags);
    }
    return SoundPlayInline_80091F34(t, arg1 + 0x45, arg0, 0, flags);
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_800920E0.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} BagFxVec;

typedef struct {
    u8 pad0[0x14];
    s32 node;
    u8 pad18[0x60 - 0x18];
    s32 type;
    u8 pad64[0x80 - 0x64];
    BagFxVec vel;
    BagFxVec pyrvel;
    f32 colrad;
    f32 mindp;
    f32 weight;
    u8 padA4[0xBE - 0xA4];
    s16 fxhit;
    u8 padC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xEC - 0xD4];
    s32 additem;
} BagFxEffect;

typedef struct {
    u8 pad0[0x330];
    s32 fx44_atree; /* EffectInfo[0x44] */
    s32 fx44_zmod;
    s32 fx44_alpha;
    u8 pad33C[0xBA0 - 0x33C];
    BagFxEffect entries[1];
} BagFxPoolAlt;

#define EffectInfo ((u8 *)EffectInfo)
#define gYAxis (*(BagFxVec *)gYAxis)

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} BagFxHeader;

typedef struct {
    BagFxHeader info[0xDA]; /* EffectInfo[] */
    u8 padA38[0xBA0 - 0xA38];
    BagFxEffect entries[1];
} BagFxPool;

static inline s32 fn_800920E0_play(s32 sound, s32 arg1, s32 arg2, s32 arg3, f32 vol) {
    BagFxPool *data = (BagFxPool *)EffectInfo;
    BagFxHeader *snd = &data->info[sound];
    s32 idx = -1;

    if (snd->atree != 0) {
        idx = StartFXTree((void *)snd->atree, (f32 *)arg1, arg2, arg3, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, snd->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, snd->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline s32 fn_800920E0_playd(BagFxPool *data, s32 sound, s32 arg1, s32 arg2, s32 arg3, f32 vol) {
    BagFxHeader *snd = &data->info[sound];
    s32 idx = -1;

    if (snd->atree != 0) {
        idx = StartFXTree((void *)snd->atree, (f32 *)arg1, arg2, arg3, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, snd->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, snd->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_800920E0_setposf(BagFxPool *data, s32 idx, f32 *pos, f32 *rot, f32 a0, f32 v98) {
    BagFxEffect *ent;

    if (idx >= 0) {
        ent = &data->entries[idx];
        {
            f32 a = atan2(pos[0], pos[2]);
            ent->vel.x = pos[0];
            ent->vel.y = pos[1];
            ent->vel.z = pos[2];
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->pyrvel.x = rot[0];
        ent->pyrvel.y = rot[1];
        ent->pyrvel.z = rot[2];
        if (a0 >= 0.0) {
            ent->weight = a0;
        }
        if (v98 >= 0.0) {
            ent->colrad = v98;
        }
    }
}

static inline void fn_800920E0_setpos(BagFxPool *data, s32 idx, BagFxVec *pos, BagFxVec *rot, f32 a0, f32 v98) {
    BagFxEffect *ent;

    if (idx >= 0) {
        ent = &data->entries[idx];
        {
            f32 z = pos->z;
            f32 a = atan2(pos->x, z);
            ent->vel.x = pos->x;
            ent->vel.y = pos->y;
            ent->vel.z = pos->z;
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->pyrvel = *rot;
        if (a0 >= 0.0) {
            ent->weight = a0;
        }
        if (v98 >= 0.0) {
            ent->colrad = v98;
        }
    }
}

static inline s32 fn_800920E0_playh(BagFxPool *data, s32 sound, s32 arg1, s32 arg2, s32 arg3, f32 vol) {
    BagFxHeader *snd = &data->info[sound];
    s32 idx = -1;
    u32 handle = snd->atree;

    if (handle != 0) {
        idx = StartFXTree((void *)handle, (f32 *)arg1, arg2, arg3, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, snd->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, snd->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_800920E0_move(BagFxPool *data, s32 idx, f32 *pos, f32 *rot) {
    BagFxEffect *ent;
    s32 i;

    if (idx >= 0) {
        ent = &data->entries[idx];
        {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            for (i = 0; i < 3; i++) {
                ((f32 *)&ent->vel)[i] = pos[i];
            }
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        for (i = 0; i < 3; i++) {
            ((f32 *)&ent->pyrvel)[i] = rot[i];
        }
        if (50.0f >= 0.0) {
            ent->weight = 50.0f;
        }
        if (1.0f >= 0.0) {
            ent->colrad = 1.0f;
        }
    }
}

static inline void fn_800920E0_move2(BagFxEffect *entries, s32 idx, f32 *pos, f32 *rot, f32 x, f32 y) {
    BagFxEffect *ent;
    s32 i;

    if (idx >= 0) {
        ent = &entries[idx];
        {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            for (i = 0; i < 3; i++) {
                ((f32 *)&ent->vel)[i] = pos[i];
            }
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        for (i = 0; i < 3; i++) {
            ((f32 *)&ent->pyrvel)[i] = rot[i];
        }
        if (x >= 0.0) {
            ent->weight = x;
        }
        if (y >= 0.0) {
            ent->colrad = y;
        }
    }
}

#pragma use_lmw_stmw on
s32 StartBagFX(s32 arg0, s32 arg1, f32 scale) {
    BagFxPool *data = (BagFxPool *)EffectInfo;
    f32 spd = 50.0f;
    f32 tm = 1.0f;
    s32 idx;
    f32 unused[2];
    f32 pos[3];
    BagFxVec rot;

    if (scale <= 0.0) {
        scale = 20.0f;
    }
    pos[0] = gYAxis.x * scale;
    pos[1] = gYAxis.y * scale;
    pos[2] = gYAxis.z * scale;
    rot.x = 0.26179938783333334 + Random(1.0471976f);
    rot.y = 0.0f;
    rot.z = 0.0f;
    idx = fn_800920E0_playh(data, 0x44, arg0, 0x200004, 0, 3.0f);
    if (idx >= 0) {
        data->entries[idx].fxhit = 0x45;
        data->entries[idx].hit_audio = 0;
        data->entries[idx].wall_sound = 0;
    }
    fn_800920E0_move2(data->entries, idx, pos, (f32 *)&rot, spd, tm);
    data->entries[idx].additem = arg1;
    return idx;
}
#pragma use_lmw_stmw reset
#undef EffectInfo
#undef gYAxis
#pragma pop

/* ===== auto/text_800922A0.c ===== */
#pragma push
#pragma exceptions on
typedef struct EnterFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} EnterFxHeader;

typedef struct EnterFxEffect {
    s32 node;
    u8 pad_0x4[0x4C - 0x4];
    s32 type;
    u8 pad_0x50[0xF0 - 0x50];
} EnterFxEffect;

typedef struct EnterFxPool {
    u8 pad_0x0[0x324];
    EnterFxHeader sub;
    u8 pad_0x330[0xBB4 - 0x330];
    EnterFxEffect ents[1];
} EnterFxPool;

#define EffectInfo (*(EnterFxPool *)EffectInfo)

#pragma optimize_for_size on
static inline s32 fn_800922A0_inline(s32 arg0, s32 flags, s32 state) {
    EnterFxPool *data = &EffectInfo;
    EnterFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}
#pragma optimize_for_size reset

#pragma optimize_for_size on
s32 StartEnterFX(s32 arg0) {
    s32 flags = 0x80880;
    s32 idx = fn_800922A0_inline(arg0, flags, 0x43);
    return idx;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_8009233C.c ===== */
#pragma push
typedef struct BlockFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} BlockFxHeader;

typedef struct BlockFxAnode { /* anode (atree root) */
    s32 obj; /* anode.obj: scene node */
} BlockFxAnode;

typedef struct BlockFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    BlockFxAnode *atree;
    u8 pad_0x1C[0x60 - 0x1C];
    s32 type;
    u8 pad_0x64[0xF0 - 0x64];
} BlockFxEffect;

typedef struct BlockFxPool {
    u8 pad_0x0[0x318];
    BlockFxHeader sub;
    u8 pad_0x324[0xBA0 - 0x324];
    BlockFxEffect ents[1];
} BlockFxPool;

typedef struct BlockFxPlayer {
    s32 index;    /* Player.index */
    s32 class_id; /* Player.class_id */
    u8 pad_0x8[0x74 - 0x8];
    s32 node;     /* Player.node */
    u8 pad_0x78[0x335C - 0x78];
} BlockFxPlayer;

#define EffectInfo (*(BlockFxPool *)EffectInfo)
extern s32 class_color[];


static inline void fn_8009233C_attachSound(BlockFxPool *t, s32 idx, s32 parent) {
    if (idx >= 0) {
        BlockFxEffect *s = (BlockFxEffect *)((u8 *)&t->ents[0] + idx * sizeof(BlockFxEffect));
        MBNodeSetParent((void *)s->node, (void *)parent);
        if (s->atree != NULL) {
            MBTreeSetFlags((void *)s->atree->obj, 0x10, 0);
        }
    }
}

static inline void fn_8009233C_setupSound(BlockFxPool *t, s32 idx, s32 player) {
    if (idx >= 0) {
        MBTreeSetColor((void *)t->ents[idx].node, class_color[gPlayers[player].class_id], 1);
        MBTreeSetAlpha((void *)t->ents[idx].node, 0x40, 1);
        fn_8009233C_attachSound(t, idx, (s32)gPlayers[player].node);
    }
}

static inline s32 fn_8009233C_playEntry(BlockFxPool *t, BlockFxHeader *entry, s32 snd, s32 flags, f32 f) {
    s32 idx = -1;

    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, 0, 0, flags, f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->ents[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->ents[idx].node, entry->alpha, 1);
            t->ents[idx].type = snd;
        }
    }
    return idx;
}

static inline s32 fn_8009233C_play(BlockFxPool *t, s32 snd, s32 flags, f32 f) {
    BlockFxHeader *entry;

    if (snd < 0 || snd >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", snd);
        return -1;
    }
    entry = (BlockFxHeader *)t + snd;
    return fn_8009233C_playEntry(t, entry, snd, flags, f);
}

#pragma exceptions on
s32 StartBlockFX(s32 arg0, f32 f) {
    BlockFxPool *data = &EffectInfo;
    s32 flags = 0x80980;
    s32 idx = fn_8009233C_play(data, 0x42, flags, f);

    fn_8009233C_setupSound(data, idx, arg0);
    return idx;
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092464.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} ComboFxVec;

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} ComboFxHeader;

typedef struct {
    ComboFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    s32 node;
    u8 pad18[0x60 - 0x18];
    s32 type;
    u8 pad64[0xF0 - 0x64];
} ComboFxEffect;

typedef struct {
    ComboFxHeader subs[0xDA];
    u8 padA38[0xBA0 - 0xA38];
    ComboFxEffect entries[1];
} ComboFxPool;

typedef struct {
    u8 pad0[0x18];
    ComboFxVec vecs[7];
    s32 vecIdx[16];
    u8 padAC[0xDE8 - 0xAC];
    s32 types[4];     /* ComboFxView.types */
    s32 mainType;    /* ComboFxView.mainType */
} ComboFxColorTable;

#define fw_color (*(ComboFxColorTable *)fw_color)
#define EffectInfo (*(ComboFxPool *)EffectInfo)
#define gOneVector (*(ComboFxVec *)gOneVector)
extern s32 class_color[];


static inline s32 fn_80092464_spawnData(ComboFxPool *data, s32 arg0, s32 sound, s32 flags) {
    s32 idx = -1;
    ComboFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_80092464_place2(ComboFxPool *data, s32 idx, ComboFxVec *pos) {
    if (idx >= 0) {
        data->entries[idx].lightrad = 10.0f;
        if (pos != NULL) {
            data->entries[idx].lightcolor.x = pos->x;
            data->entries[idx].lightcolor.y = pos->y;
            data->entries[idx].lightcolor.z = pos->z;
        } else {
            data->entries[idx].lightcolor.x = gOneVector.x;
            data->entries[idx].lightcolor.y = gOneVector.y;
            data->entries[idx].lightcolor.z = gOneVector.z;
        }
    }
}

static inline s32 fn_80092464_getSound(ComboFxColorTable *t, s32 n) {
    return t->types[n];
}

static inline ComboFxVec *fn_80092464_getVec(ComboFxColorTable *t, s32 n) {
    return (ComboFxVec *)((f32 (*)[3])t->vecs)[t->vecIdx[n]];
}

#pragma exceptions on
s32 StartComboFX(s32 arg0, s32 arg1, s32 arg2) {
    s32 idx2;
    s32 flags;
    ComboFxColorTable *tbl = &fw_color;
    ComboFxPool *data = &EffectInfo;
    s32 idx = -1;

    if (arg2 >= 0) {
        flags = 0x80980;
        idx = fn_80092464_spawnData(data, arg0, tbl->mainType, flags);
        if (idx >= 0) {
            MBTreeSetColor((void *)data->entries[idx].node, class_color[arg2], 1);
            MBTreeSetAmbientAdd((void *)data->entries[idx].node, 0x1FF, 1);
            fn_80092464_place2(data, idx, fn_80092464_getVec(tbl, arg2));
        }
    }
    if (arg1 >= 0) {
        flags = 0x400880;
        idx2 = fn_80092464_spawnData(data, arg0, fn_80092464_getSound(tbl, arg1), flags);
        idx = idx2;
        if (idx2 >= 0) {
            MBTreeSetAmbientAdd((void *)data->entries[idx].node, 0x1FF, 1);
        }
    }
    return idx;
}
#undef fw_color
#undef EffectInfo
#undef gOneVector
#pragma pop

/* ===== auto/text_800926BC.c ===== */
#pragma push
#pragma exceptions on

extern s32 gLevelUpFx[];
typedef struct LevelUpFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} LevelUpFxHeader;

typedef struct LevelUpFxEffect {
    s32 node;
    u8 pad_0x4[0x4C - 0x4];
    s32 type;
    u8 pad_0x50[0xF0 - 0x50];
} LevelUpFxEffect;

typedef struct LevelUpFxPool {
    LevelUpFxHeader subs[0xDA];
    u8 pad_0xA38[0xBB4 - 0xA38];
    LevelUpFxEffect ents[1];
} LevelUpFxPool;

#define EffectInfo (*(LevelUpFxPool *)EffectInfo)

#pragma optimize_for_size on
static inline s32 fn_800926BC_inline(s32 arg0, s32 sound, s32 flags) {
    LevelUpFxPool *data = &EffectInfo;
    s32 idx = -1;
    LevelUpFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}
#pragma optimize_for_size on
s32 StartLevelUpFX(s32 arg0, s32 arg1) {
    s32 idx = fn_800926BC_inline(arg0, gLevelUpFx[arg1], 0x880800);
    return idx;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092794.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} ShieldFxVec;

typedef struct {
    ShieldFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    u8 *node;
    u8 pad18[0x7C - 0x18];
    f32 damagedelay;
    u8 pad80[0x98 - 0x80];
    f32 colrad;
    u8 pad9C[0xA0 - 0x9C];
    f32 weight;
    u8 padA4[0xAC - 0xA4];
    f32 damage;
    u8 padB0[0xB4 - 0xB0];
    u32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    u8 padC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xF0 - 0xD4];
} ShieldFxEffect;

typedef struct {
    u8 pad0[0xBA0];
    ShieldFxEffect entries[1];
} ShieldFxPool;

typedef struct {
    u8 pad0[0x18];
    ShieldFxVec vecs[8];
    u8 pad78[0x7C - 0x78];
    s32 vecIdx[16];
    u8 padBC[0xDC4 - 0xBC];
    s32 shieldid[16];  /* MagicView.shieldid: shield fx type per magic type */
} ShieldFxColorTable;

#define fw_color (*(ShieldFxColorTable *)fw_color)
#define gOneVector (*(ShieldFxVec *)gOneVector)
#define EffectInfo (*(ShieldFxPool *)EffectInfo)

typedef struct {
    u8 *node; /* Effect.node (view based at Effect+0x14) */
    u8 pad4[0xF0 - 0x4];
} ShieldFxNodeSlot;

#define ENTRIES_80092794(data) ((ShieldFxEffect *)((u8 *)(data) + 0xBA0))
#define OBJS_80092794(data) ((ShieldFxNodeSlot *)((u8 *)(data) + 0xBB4))

static inline s32 play_80092794(ShieldFxPool *data, s32 sound, s32 pos, s32 arg2, f32 vol, s32 vel, s32 be,
                                s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, (f32 *)pos, arg2, 0x800, vol);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, (f32 *)vel, 0, 0.0f, 0.0f);
        data->entries[idx].fxhit = be;
        data->entries[idx].hit_audio = cc;
        data->entries[idx].wall_sound = d0;
    }
    return idx;
}

static inline void setEntVol_80092794(ShieldFxEffect *ent, f32 vol) {
    ent->weight = 0.0f;
    if (vol >= 0.0) {
        ent->colrad = vol;
    }
}

static inline void setVol_80092794(ShieldFxPool *data, s32 idx, f32 vol) {
    ShieldFxEffect *ent;

    if (idx >= 0) {
        ent = &((ShieldFxEffect *)((u32)data + 0xBA0))[idx];
        setEntVol_80092794(ent, vol);
    }
}

static inline f64 clamp_80092794(f64 x, f64 lo, f64 hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline void setFlags_80092794(ShieldFxPool *data, s32 idx, u32 flags, s32 arg2, f32 arg3, f32 arg4) {
    ShieldFxEffect *ent;

    if (idx >= 0) {
        ent = &ENTRIES_80092794(data)[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void setScale_80092794(ShieldFxEffect *ent, f32 scale, f32 y) {
    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = y;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void setScaleAt_80092794(ShieldFxPool *data, s32 idx, f32 scale, f32 y) {
    ShieldFxEffect *ent = &((ShieldFxEffect *)((u32)data + 0xBA0))[idx];

    setScale_80092794(ent, scale, y);
}

static inline void setObjFlag_80092794(ShieldFxPool *data, s32 idx, s32 flag) {
    MBTreeSetFlags(OBJS_80092794(data)[idx].node, flag, 1);
}

static inline void setPos_80092794(ShieldFxPool *data, s32 idx, ShieldFxVec *pos) {
    ((ShieldFxEffect *)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

static inline void setSrc_80092794(ShieldFxPool *data, s32 idx, ShieldFxVec *pos, f32 v10) {
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            setPos_80092794(data, idx, pos);
        } else {
            setPos_80092794(data, idx, &gOneVector);
        }
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 StartShieldFX(s32 arg0, s32 flags, s32 arg2, f32 arg3, f32 arg4) {
    f32 scale = (1.0 / 12.0) * arg4;
    u32 type = flags & 0xF;
    ShieldFxColorTable *tbl = &fw_color;
    ShieldFxPool *data = &EffectInfo;
    s32 idx;
    ShieldFxVec *vecs;

    idx = play_80092794(data, tbl->shieldid[flags & 0xF], arg0, 0x13A, 3.0f, 0, 0, 0, 0);
    setVol_80092794(data, idx, arg4);
    setFlags_80092794(data, idx, flags, arg2, arg3, arg4);
    scale = clamp_80092794(scale, 0.33, 1.0);
    setScaleAt_80092794(data, idx, scale, 1.0f);
    setObjFlag_80092794(data, idx, 0x90800);
    vecs = tbl->vecs;
    setSrc_80092794(data, idx, &vecs[tbl->vecIdx[type]], 1.5 * arg4);
    return idx;
}
#pragma optimize_for_size reset
#undef fw_color
#undef gOneVector
#undef EffectInfo
#pragma pop

/* ===== auto/text_800929C8.c ===== */
#pragma push
#pragma exceptions on
typedef struct MagicHealFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} MagicHealFxHeader;

typedef struct MagicHealFxNode { /* mbnode */
    u8 pad_0x0[0x40];
    f32 scale_x; /* mbnode.scale[0..2] */
    f32 scale_y;
    f32 scale_z;
} MagicHealFxNode;

typedef struct MagicHealFxEffect {
    u8 pad_0x0[0x14];
    MagicHealFxNode *node;
    u8 pad_0x18[0x60 - 0x18];
    s32 type;
    u8 pad_0x64[0xF0 - 0x64];
} MagicHealFxEffect;

typedef struct MagicHealFxPool {
    u8 pad_0x0[0x264];
    MagicHealFxHeader sub;
    u8 pad_0x270[0xBA0 - 0x270];
    MagicHealFxEffect ents[1];
} MagicHealFxPool;

#define EffectInfo (*(MagicHealFxPool *)EffectInfo)

static inline s32 fn_800929C8_inline(s32 arg0, s32 flags, s32 state) {
    MagicHealFxPool *data = &EffectInfo;
    MagicHealFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd(data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha(data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}

static inline void fn_800929C8_setScaleIdx(s32 idx, f32 s) {
    MagicHealFxPool *data = &EffectInfo;
    MagicHealFxEffect *ent = &data->ents[idx];

    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale_x = s;
        ent->node->scale_y = s;
        ent->node->scale_z = s;
    }
}

static inline void fn_800929C8_setScale(MagicHealFxEffect *ent, f32 s) {
    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale_x = s;
        ent->node->scale_y = s;
        ent->node->scale_z = s;
    }
}

static inline f32 fn_800929C8_clampScale(f32 s) {
    if (s > 1.0) {
        s = 1.0f;
    }
    return s;
}

#pragma opt_lifetimes off
s32 StartMagicHealFX(s32 arg0, f32 scale) {
    MagicHealFxPool *data = &EffectInfo;
    f32 s = 0.03125 * scale;
    s32 idx = fn_800929C8_inline(arg0, 0x880, 0x33);
    MagicHealFxPool *view;
    MagicHealFxNode *obj;

    s = fn_800929C8_clampScale(s);
    view = (MagicHealFxPool *)((u8 *)data + idx * sizeof(MagicHealFxEffect));
    obj = view->ents[0].node;
    view = (MagicHealFxPool *)view->ents;
    if (obj != NULL) {
        MBTreeSetFlags(obj, 8, 0);
        ((MagicHealFxEffect *)view)->node->scale_x = s;
        ((MagicHealFxEffect *)view)->node->scale_y = s;
        ((MagicHealFxEffect *)view)->node->scale_z = s;
    }
    return idx;
}
#pragma opt_lifetimes reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092AC0.c ===== */
#pragma push
#pragma exceptions on

typedef struct MagicPlayerFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} MagicPlayerFxHeader;

typedef struct MagicPlayerFxEffect {
    s32 node;
    u8 pad_0x4[0x4C - 0x4];
    s32 type;
    u8 pad_0x50[0xF0 - 0x50];
} MagicPlayerFxEffect;

typedef struct MagicPlayerFxPool {
    u8 pad_0x0[0x198];
    MagicPlayerFxHeader sub;
    u8 pad_0x1A4[0xBB4 - 0x1A4];
    MagicPlayerFxEffect ents[1];
} MagicPlayerFxPool;

#define EffectInfo (*(MagicPlayerFxPool *)EffectInfo)

#pragma optimize_for_size on
static inline s32 fn_80092AC0_inline(s32 arg0, s32 flags, s32 state) {
    MagicPlayerFxPool *data = &EffectInfo;
    MagicPlayerFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}

s32 StartMagicPlayerFX(s32 arg0) {
    s32 flags = 0x880;
    s32 idx = fn_80092AC0_inline(arg0, flags, 0x22);
    return idx;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092B58.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} ThrowMagicFxVec;

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} ThrowMagicFxHeader;

typedef struct {
    ThrowMagicFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    u8 *node;
    u8 pad18[0x60 - 0x18];
    s32 type;
    u8 pad64[0x7C - 0x64];
    f32 damagedelay;
    ThrowMagicFxVec vel;
    ThrowMagicFxVec pyrvel;
    f32 colrad;
    u8 pad9C[0xA0 - 0x9C];
    f32 weight;
    u8 padA4[0xAC - 0xA4];
    f32 damage;
    f32 hitscale;
    u32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    u8 padC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xF0 - 0xD4];
} ThrowMagicFxEffect;

typedef struct {
    ThrowMagicFxHeader defs[0xDA];
    u8 padA38[0xBA0 - 0xA38];
    ThrowMagicFxEffect entries[1];
} ThrowMagicFxPool;

typedef struct {
    u8 pad0[0x18];
    ThrowMagicFxVec vecs[8];
    u8 pad78[0x7C - 0x78];
    s32 vecIdx[16];
    u8 padBC[0xD9C - 0xBC];
    s32 magicid[5];   /* MagicView.magicid */
    s32 throwid[16];  /* MagicView.throwid */
    u8 padDF0[0xE10 - 0xDF0];
    ThrowMagicFxVec pyr;    /* +0xE10 throw pyr velocity (MagicView.pyr) */
} ThrowMagicFxColorTable;

#define fw_color (*(ThrowMagicFxColorTable *)fw_color)
#define gOneVector (*(ThrowMagicFxVec *)gOneVector)
#define EffectInfo (*(ThrowMagicFxPool *)EffectInfo)

static inline s32 fn_80092B58_alloc(ThrowMagicFxPool *data, s32 id, s32 arg0) {
    s32 idx = -1;
    ThrowMagicFxHeader *def;

    if (id < 0 || id >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", id);
        idx = -1;
    } else {
        def = &data->defs[id];
        if (def->atree != 0) {
            idx = StartFXTree((void *)def->atree, (f32 *)arg0, 0x20010E, 0x800, 0.667f);
            if (idx >= 0) {
                MBTreeSetZsortAdd(data->entries[idx].node, def->zmod, 1);
                MBTreeSetAlpha(data->entries[idx].node, def->alpha, 1);
                data->entries[idx].type = id;
            }
        }
    }
    return idx;
}

static inline void fn_80092B58_setsrc(ThrowMagicFxEffect *entries, s32 idx, ThrowMagicFxVec *pos, ThrowMagicFxVec *vel, f32 vol) {
    ThrowMagicFxEffect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        if (pos != NULL) {
            f32 z = pos->z;
            f32 a = atan2(pos->x, z);
            ent->vel.x = pos->x;
            ent->vel.y = pos->y;
            ent->vel.z = pos->z;
            if ((u32)ent->node != 0) {
                YawMat3(ent->node, a);
            }
        }
        if (vel != NULL) {
            ent->pyrvel.x = vel->x;
            ent->pyrvel.y = vel->y;
            ent->pyrvel.z = vel->z;
        }
        if (vol >= 0.0) {
            ent->weight = vol;
        }
        ent->colrad = 0.5f;
    }
}

static inline void fn_80092B58_setsound2(ThrowMagicFxEffect *entries, s32 idx, s32 sound, s32 arg4) {
    ThrowMagicFxEffect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        ent->fxhit = sound;
        ent->hit_audio = arg4;
        ent->wall_sound = arg4;
    }
}

static inline void fn_80092B58_setup(ThrowMagicFxEffect *entries, s32 idx, s32 flags, s32 arg2, f32 arg3, f32 arg4) {
    ThrowMagicFxEffect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        if ((flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void fn_80092B58_setpos(ThrowMagicFxPool *data, s32 idx, ThrowMagicFxVec *pos, f32 scale) {
    if (idx >= 0) {
        data->entries[idx].lightrad = 1.5 * scale;
        if (pos != NULL) {
            data->entries[idx].lightcolor.x = pos->x;
            data->entries[idx].lightcolor.y = pos->y;
            data->entries[idx].lightcolor.z = pos->z;
        } else {
            data->entries[idx].lightcolor.x = gOneVector.x;
            data->entries[idx].lightcolor.y = gOneVector.y;
            data->entries[idx].lightcolor.z = gOneVector.z;
        }
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 StartThrowMagicFX(s32 arg0, ThrowMagicFxVec *pos, u32 flags, s32 arg3, s32 arg4, f32 vol, f32 arg6, f32 arg7) {
    ThrowMagicFxColorTable *tbl = &fw_color;
    ThrowMagicFxPool *data = &EffectInfo;
    int idx;
    f32 scale = (f32)(0.03125 * arg7) > 1.0 ? 1.0f : (f32)(0.03125 * arg7);
    s32 type;

    type = flags & 0xF;
    idx = fn_80092B58_alloc(data, tbl->throwid[(u8)flags & 0xF], arg0);
    fn_80092B58_setsrc(data->entries, idx, pos, &tbl->pyr, vol);
    fn_80092B58_setsound2(data->entries, idx, tbl->magicid[type], arg4);
    fn_80092B58_setup(data->entries, idx, flags, arg3, arg6, arg7);
    data->entries[idx].hitscale = scale;
    fn_80092B58_setpos(data, idx, &(*(ThrowMagicFxVec (*)[8])tbl->vecs)[tbl->vecIdx[type]], arg7);
    return idx;
}
#undef fw_color
#undef gOneVector
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092DF4.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} MagicFxVec;

typedef struct {
    MagicFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    u8 *node;
    u8 pad18[0x7C - 0x18];
    f32 damagedelay;
    u8 pad80[0xAC - 0x80];
    f32 damage;
    u8 padB0[0xB4 - 0xB0];
    u32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    u8 padC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xF0 - 0xD4];
} MagicFxEffect;

typedef struct {
    u8 pad0[0xBA0];
    MagicFxEffect entries[1];
} MagicFxPool;

typedef struct {
    u8 pad0[0x18];
    MagicFxVec vecs[8];
    u8 pad78[0x7C - 0x78];
    s32 vecIdx[16];
    u8 padBC[0xD9C - 0xBC];
    s32 magicid[16];  /* MagicView.magicid */
} MagicFxColorTable;


#define gOneVector (*(MagicFxVec *)gOneVector)

static inline void fn_80092DF4_applyflags(MagicFxEffect *ent, s32 flags, s32 arg2, f32 arg3, f32 arg4) {
    if ((flags & 0xF) >= 5) {
        flags &= ~0xC;
    }
    ent->damage = arg3;
    ent->damagetype = flags;
    ent->damageradius = arg4;
    ent->damagedelay = 0.0f;
    ent->owner = arg2 + 1;
}

static inline void fn_80092DF4_setup(MagicFxPool *data, s32 idx, s32 flags, s32 arg2, f32 arg3, f32 arg4) {
    MagicFxEffect *ent;
    if (idx >= 0) {
        ent = &data->entries[idx];
        if ((flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void fn_80092DF4_setscale(MagicFxEffect *ent, f32 scale) {
    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = scale;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void fn_80092DF4_setpos(MagicFxPool *data, s32 idx, MagicFxVec *pos, f32 v10) {
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            data->entries[idx].lightcolor = *pos;
        } else {
            data->entries[idx].lightcolor = gOneVector;
        }
    }
}

#define fw_color (*(MagicFxColorTable *)fw_color)
#define gOneVector (*(MagicFxVec *)gOneVector)
#define EffectInfo (*(MagicFxPool *)EffectInfo)

static inline s32 play_80092DF4(MagicFxPool *data, s32 sound, s32 pos, s32 arg2, f32 vol, s32 vel, s32 be,
                                s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, (f32 *)pos, arg2, 0x800, vol);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, (f32 *)vel, 0, 0.0f, 0.0f);
        data->entries[idx].fxhit = be;
        data->entries[idx].hit_audio = cc;
        data->entries[idx].wall_sound = d0;
    }
    return idx;
}

static inline s32 playQuiet_80092DF4(MagicFxPool *data, s32 sound, s32 pos, s32 arg2) {
    s32 idx = StartFXSub(sound, (f32 *)pos, arg2, 0x800, 0.0f);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics(idx, 0, 0, 0.0f, 0.0f);
    data->entries[idx].fxhit = 0;
    data->entries[idx].hit_audio = 0;
    data->entries[idx].wall_sound = 0;
    return idx;
}

static inline void setFlags_80092DF4(MagicFxPool *data, s32 idx, u32 flags, s32 arg2, f32 arg3, f32 arg4) {
    MagicFxEffect *ent;

    if (idx >= 0) {
        ent = &((MagicFxEffect *)((u8 *)(data) + 0xBA0))[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void setScale_80092DF4(MagicFxEffect *ent, f32 scale, f32 y) {
    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = y;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void setScaleAt_80092DF4(MagicFxPool *data, s32 idx, f32 scale, f32 y) {
    MagicFxEffect *ent = &((MagicFxEffect *)((u32)data + 0xBA0))[idx];

    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = y;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void setPos_80092DF4(MagicFxPool *data, s32 idx, MagicFxVec *pos) {
    ((MagicFxEffect *)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

static inline void setSrc_80092DF4(MagicFxPool *data, s32 idx, MagicFxVec *pos, f32 v10) {
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            setPos_80092DF4(data, idx, pos);
        } else {
            setPos_80092DF4(data, idx, &gOneVector);
        }
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 StartMagicFX(s32 arg0, s32 flags, s32 arg2, f32 arg3, f32 arg4) {
    f32 scale = 0.03125 * arg4;
    u32 type = flags & 0xF;
    MagicFxColorTable *tbl = &fw_color;
    MagicFxPool *data = &EffectInfo;
    s32 idx;
    MagicFxVec *vecs;
    MagicFxVec *pos;

    idx = playQuiet_80092DF4(data, tbl->magicid[flags & 0xF], arg0, 0x12A);
    setFlags_80092DF4(data, idx, flags, arg2, arg3, arg4);
    if (scale > 1.0) {
        scale = 1.0f;
    }
    setScaleAt_80092DF4(data, idx, scale, scale);
    vecs = tbl->vecs;
    pos = &vecs[tbl->vecIdx[type]];
    if (idx >= 0) {
        data->entries[idx].lightrad = 1.5 * arg4;
        if (pos != NULL) {
            setPos_80092DF4(data, idx, pos);
        } else {
            setPos_80092DF4(data, idx, &gOneVector);
        }
    }
    return idx;
}
#pragma optimize_for_size reset
#undef gOneVector
#undef fw_color
#undef gOneVector
#undef EffectInfo
#pragma pop

/* ===== auto/text_80092FC0.c ===== */
#pragma push

















/* 0x80091700 DmgFxAdd - dmgdebug node: COLCIR sphere or COLARC fan */
extern Effect Effects[64];








/* 0x80091B98 StartEnemyDeathFX -- body below the small clones (bigger). */

/* Shared guts of the Start*FX family and StartFXSub. Defined before all of
 * them so -inline auto folds it into each caller (the standalone copy is
 * deadstripped by mwld). The inlinee's param/retval webs are what give the
 * clones their target register coloring; open-coding the body compiles to
 * the identical opcode stream but rotates the nonvolatile colors. */
static inline s32 StartFXSubGuts(s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    EffectPage* page = (EffectPage*)EffectInfo;
    s32 idx = -1;
    EffectHeader* h;

    if (type < 0 || type >= MAXEFFECTTYPES) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    h = &page->info[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, time)) >= 0) {
        MBTreeSetZsortAdd(page->fx[idx].node, h->zmod, 1);
        MBTreeSetAlpha(page->fx[idx].node, h->alpha, 1);
        page->fx[idx].type = (fx_type)type;
    }
    return idx;
}


/* page-explicit clone of StartFXSubGuts: taking the page as a param lets the
 * caller compute EffectInfo once in its prologue (target hoists it to r31). */
static inline s32 StartFXSubGutsP(EffectPage* page, s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    s32 idx = -1;
    EffectHeader* h;
    struct atreeheader* at;

    if (type < 0 || type >= MAXEFFECTTYPES) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    h = &page->info[type];
    if ((at = h->atree) != NULL && (idx = StartFXTree(at, pos, fla, flb, time)) >= 0) {
        MBTreeSetZsortAdd(page->fx[idx].node, h->zmod, 1);
        MBTreeSetAlpha(page->fx[idx].node, h->alpha, 1);
        page->fx[idx].type = (fx_type)type;
    }
    return idx;
}















typedef struct ComboFxView {
    u8 _0000[24];
    f32 colors[7][3];
    s32 colorpick[4];
    u8 _007C[3436];
    s32 types[4];
    s32 mainType;
} ComboFxView;





/* typed view of the magic FX def table at fw_color: MWCC emits the
 * member-array accesses as add(base,scaled-index) + member-offset
 * displacement, which raw byte math refuses to produce */
typedef struct MagicView {
    u8 _p0[24];
    f32 colors[1][3];   /* +24  color triplets, stride 12  */
    u8 _p1[72];
    s32 colorpick[1];   /* +108 per-player-class color idx */
    u8 _p2[12];
    s32 coloridx[1];    /* +124 per-magic-type color idx   */
    u8 _p3a[3216];
    s32 hitmorph[5];    /* +3344 default hit fx by damage type */
    s32 kindidA[1];     /* +3364 base fx id per element    */
    u8 _q0[16];
    s32 kindidB[1];     /* +3384 alt fx id per element     */
    u8 _q1[16];
    s32 kindidC[1];     /* +3404 base big fx id            */
    u8 _q2[16];
    s32 kindidD[1];     /* +3424 alt big fx id             */
    u8 _q3[16];
    s32 kindidE[1];     /* +3444 base beam fx id           */
    u8 _q4[16];
    s32 kindidF[1];     /* +3464 alt beam fx id            */
    u8 _q5[16];
    s32 magicid[1];     /* +3484 magic fx id per type      */
    u8 _p3b[16];
    s32 throwid[1];     /* +3504 throw fx id per type      */
    u8 _p3c[16];
    s32 shieldid[1];    /* +3524 shield fx id per type     */
    u8 _p4[52];
    s32 fxflags[1];     /* +3580 damage-type flags per fx  */
    u8 _p5[16];
    f32 pyr[3];         /* +3600 throw pyr velocity        */
} MagicView;




#pragma opt_lifetimes off

#pragma opt_lifetimes reset



/* 0x80092DF4 StartMagicFX -- bodied below (older pass). */






/* pool-entry view for the magic-FX param block */
typedef struct MagicFxView {
    u8  _pad00[124];
    f32 damagedelay;              /* 0x7C */
    u8  _pad80[44];
    f32 damage;              /* 0xAC */
    u8  _padB0[4];
    s32 damagetype;              /* 0xB4 */
    f32 damageradius;              /* 0xB8 */
    u16 owner;              /* 0xBC */
} MagicFxView;

/* shared magic-FX param seeding (auto-inlined at each Start* site) */
static inline void SetMagicParams(u8* base, s32 idx, s32 tf, f32 power, f32 scale,
                           s32 owner)
{
    if (idx >= 0) {
        u8* mp = base;
        MagicFxView* fx;
        mp += idx * 240;
        fx = (MagicFxView*)(mp + 2976);
        if ((tf & 15) >= 5) {
            tf = tf & ~0xC;
        }
        fx->damage = power;
        fx->damagetype = tf;
        fx->damageradius = scale;
        fx->damagedelay = 0.0f;
        fx->owner = owner + 1;
    }
}

extern s32 gCurWorldIdx;

/* 0x80092FC0 SuicideExplosion -- the potion/suicide blast: main explosion,
 * smoke, flash, plus a deathmatch-mode variant.
 * STRUCTURAL MATCH 255/255, opcode streams identical. KEY DEVICES: scoped
 * #pragma opt_propagation off around the fn keeps the inlined (tf&15)>=5
 * test on constant tf (folds otherwise); SetSuicideParamsA/B clones keep
 * the scale-constant lfs under the idx guard; cast-transit e4; direct
 * tbl->colors[0][i]; _spare[16] frame pad. PARKED: renum only (ret r29
 * vs r28, y-block r3/r5, r24/r26). */
/* per-branch SetMagicParams clones for SuicideExplosion: the scale constant
 * lives inside the body so its lfs stays under the idx guard (a global-load
 * argument is evaluated at the inline boundary), and the caller's scoped
 * opt_propagation off keeps the (tf&15)>=5 test on a constant tf. */
static inline void SetSuicideParamsA(u8* base, s32 idx, s32 tf, f32 power)
{
    if (idx >= 0) {
        u8* mp = base;
        MagicFxView* fx;
        mp += idx * 240;
        fx = (MagicFxView*)(mp + 2976);
        if ((tf & 15) >= 5) {
            tf = tf & ~0xC;
        }
        fx->damage = power;
        fx->damagetype = tf;
        fx->damageradius = 7.5f;
        fx->damagedelay = 0.0f;
        fx->owner = 0;
    }
}

static inline void SetSuicideParamsB(u8* base, s32 idx, s32 tf, f32 power)
{
    if (idx >= 0) {
        u8* mp = base;
        MagicFxView* fx;
        mp += idx * 240;
        fx = (MagicFxView*)(mp + 2976);
        if ((tf & 15) >= 5) {
            tf = tf & ~0xC;
        }
        fx->damage = power;
        fx->damagetype = tf;
                    fx->damageradius = 6.0f;
            fx->damagedelay = 0.0f;
            fx->owner = 0;
        }
}

typedef struct {
    f32 x, y, z;
} SuicideFxVec;

typedef struct {
    struct atreeheader* atree;
    s32 zmod;
    s32 alpha;
} SuicideFxHeader;

typedef struct {
    SuicideFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    struct mbnode* node;
    u8 pad18[0x60 - 0x18];
    s32 type;
    u32 flags;
    u8 pad68[0x74 - 0x68];
    f32 morphtime;
    u8 pad78[0x7C - 0x78];
    f32 damagedelay;
    u8 pad80[0xAC - 0x80];
    f32 damage;
    u8 padB0[0xB4 - 0xB0];
    u32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    s16 fxmorph;
    s16 fxmorph2;
    u8 padC4[0xC8 - 0xC4];
    f32 fxfade;
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xF0 - 0xD4];
} SuicideFxEffect;

typedef struct {
    SuicideFxHeader subs[0xDA];
    u8 padA38[0xBA0 - 0xA38];
    SuicideFxEffect entries[1];
} SuicideFxPool;

typedef struct {
    u8 pad0[0x18];
    SuicideFxVec vecs[8];
} SuicideFxColorTable;

static inline s32 play_80092FC0(SuicideFxPool* data, s32 sound, f32* pos, s32 arg2, s32 be, s32 cc, s32 d0)
{
    s32 idx = StartFXSub(sound, pos, arg2, 0x800, 0.0f);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, 0, 0, 0.0f, 0.0f);
        data->entries[idx].fxhit = be;
        data->entries[idx].hit_audio = cc;
        data->entries[idx].wall_sound = d0;
    }
    return idx;
}

static inline s32 spawn_80092FC0(SuicideFxPool* data, f32* pos, s32 sound, s32 arg2, s32 flags)
{
    s32 idx = -1;
    SuicideFxHeader* sub = &data->subs[sound];

    if (sub->atree != 0) {
        idx = StartFXTree(sub->atree, pos, arg2, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd(data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha(data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void setFlags_80092FC0(SuicideFxPool* data, s32 idx, u32 flags, s32 arg2, f32 arg3, f32 arg4)
{
    SuicideFxEffect* ent;

    if (idx >= 0) {
        ent = &((SuicideFxEffect*)((u8*)(data) + 0xBA0))[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void setScaleAt_80092FC0(SuicideFxPool* data, s32 idx, f32 scale, f32 y)
{
    SuicideFxEffect* ent = &((SuicideFxEffect*)((u32)data + 0xBA0))[idx];

    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32*)((u8*)ent->node + 0x40) = scale;
        *(f32*)((u8*)ent->node + 0x44) = y;
        *(f32*)((u8*)ent->node + 0x48) = scale;
    }
}

static inline void setPos_80092FC0(SuicideFxPool* data, s32 idx, SuicideFxVec* pos)
{
    ((SuicideFxEffect*)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

static inline void setSrc_80092FC0(SuicideFxPool* data, s32 idx, SuicideFxVec* pos, f32 v10)
{
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            setPos_80092FC0(data, idx, pos);
        } else {
            setPos_80092FC0(data, idx, (SuicideFxVec*)gOneVector);
        }
    }
}

typedef enum DmgFlags_80092FC0 { DMGF_NONE_80092FC0 = 0, DMGF_ALL_80092FC0 = 0x7FFFFFFF } DmgFlags_80092FC0;

static inline void setDamage_80092FC0(SuicideFxPool* data, s32 idx, DmgFlags_80092FC0 flags, s32 arg2, f32 arg3, f32 arg4)
{
    SuicideFxEffect* ent;

    if (idx >= 0) {
        ent = &((SuicideFxEffect*)((u8*)(data) + 0xBA0))[idx];
        if ((flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damageradius = arg4;
        ent->damagedelay = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline s32 play3d_80092FC0(SuicideFxPool* data, s32 sound, f32* pos, s32 arg2, s32 flags)
{
    SuicideFxHeader* sub = &data->subs[sound];
    struct atreeheader* handle;
    s32 idx;

    idx = -1;
    if ((handle = sub->atree) != 0) {
        idx = StartFXTree(handle, pos, arg2, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd(data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha(data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline s32 play3b_80092FC0(SuicideFxPool* data, SuicideFxHeader* sub, s32 sound, f32* pos, s32 arg2, s32 flags)
{
    struct atreeheader* handle;
    s32 idx;

    idx = -1;
    if ((handle = sub->atree) != 0) {
        idx = StartFXTree(handle, pos, arg2, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd(data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha(data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void setScaleB_80092FC0(SuicideFxPool* data, s32 idx, f32 scale, f32 y)
{
    SuicideFxEffect* ent = &((SuicideFxEffect*)((u8*)data + 0xBA0))[idx];
    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        *(f32*)((u8*)ent->node + 0x40) = scale;
        *(f32*)((u8*)ent->node + 0x44) = y;
        *(f32*)((u8*)ent->node + 0x48) = scale;
    }
}

static inline s32 inline_fn(f32* arg0)
{
    return StartFXSub(28, arg0, (0, 0), 0x800, 0.0f);
}

static inline SuicideFxHeader* inline_fn2(SuicideFxPool* arg0, int arg1)
{
    return &arg0->subs[arg1];
}

static inline s32 play3p_80092FC0(SuicideFxPool* data, f32* pos)
{
    EffectPage* page = (EffectPage*)data;
    EffectHeader* hdr = &page->info[22];
    struct atreeheader* at;
    s32 ret = -1;
    if ((at = hdr->atree) != NULL) {
        ret = StartFXTree(at, pos, 41, 0x880, 0.0f);
        if (ret >= 0) {
            MBTreeSetZsortAdd(page->fx[ret].node, hdr->zmod, 1);
            MBTreeSetAlpha(page->fx[ret].node, hdr->alpha, 1);
            page->fx[ret].type = (fx_type)22;
        }
    }
    return ret;
}

static inline void moveY_80092FC0(SuicideFxPool* data, s32 idx, f64 dy)
{
    *(f32*)((u8*)data->entries[idx].node + 0x34) += dy;
}

static inline void setAnim_80092FC0(SuicideFxPool* data, s32 idx, s32 c0, s32 c2, f32 v74)
{
    SuicideFxPool* view = (SuicideFxPool*)((u8*)data + idx * 0xF0);
    SuicideFxEffect* ent;

    if (idx >= 0) {
        ent = view->entries;
        ent->fxmorph = c0;
        ent->fxmorph2 = c2;
        ent->flags |= 0x4000;
        ent->morphtime = v74;
    }
}

s32 SuicideExplosion(f32* pos, f32 dmg)
{
    SuicideFxColorTable* tbl = (SuicideFxColorTable*)fw_color;
    SuicideFxPool* data = (SuicideFxPool*)EffectInfo;
    s32 idx;
    s32 ret;
    u8* ha;
    u8* new_var;
    SuicideFxHeader* sub;
    SuicideFxHeader* new_var2;
    s32 ro;

    if (gCurWorldIdx == 11 || gCurWorldIdx == 7) {
        idx = play_80092FC0(data, 25, pos, 43, 0, 4, 0);
        ret = idx;
        setDamage_80092FC0(data, idx, 0x800, -1, dmg, 7.5f);
        moveY_80092FC0(data, idx, -1.0);
        setAnim_80092FC0(data, idx, 26, 27, 2.0f);
        setScaleAt_80092FC0(data, idx, 2.5f, 1.0f);
    } else {
        f32 rad = 10.0f;
        ret = play3p_80092FC0(data, pos);
        if (ret < 0) {
            return -1;
        }
        ro = ret * 240;
        ha = (new_var = (u8*)data) + 3180;
        *(s32*)(ha + ro) = 4;
        setDamage_80092FC0(data, ret, 0x421, -1, dmg, 6.0f);
        setScaleAt_80092FC0(data, ret, 1.0f, 1.0f);
        idx = inline_fn(pos);
        if (idx < 0) {
            idx = -1;
        } else {
            SfxSetPhysics(idx, (f32*)0, (f32*)0, 0.0f, 0.0f);
            data->entries[idx].fxhit = 0;
            *(s32*)(ha + idx * 240) = 0;
            data->entries[idx].wall_sound = 0;
        }
        setScaleB_80092FC0(data, idx, 1.2f, 1.2f);
        setSrc_80092FC0(data, ret, &tbl->vecs[0], 2.0 * rad);
    }
    idx = StartFXSub(80, pos, 0, 0x800, 0.0f);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, (f32*)0, (f32*)0, 0.0f, 0.0f);
        data->entries[idx].fxhit = 0;
        data->entries[idx].hit_audio = 0;
        data->entries[idx].wall_sound = 0;
    }
    if (idx >= 0) {
        data->entries[idx].fxfade = 0.5f;
    }
    return ret;
}

static inline void SetEnemyDeathParams(u8* base, s32 idx, s32 tf)
{
    if (idx >= 0) {
        MagicFxView* mp = (MagicFxView*)(base + idx * 240);
        mp = (MagicFxView*)((u8*)mp + 2976);
        if ((tf & 15) >= 5) {
            tf &= ~0xC;
        }
        mp->damage = 50.0f;
        mp->damagetype = tf;
        mp->damageradius = 0.0f;
        mp->damagedelay = 0.0f;
        mp->owner = 0;
    }
}

#pragma opt_propagation off

#pragma opt_propagation reset





extern f32 gZAxis[3];
extern f32 gNegZAxis[3];






#define FamiliarSpit ((struct atreeheader* *)FamiliarSpit)



























extern s32 sfx_alt_sounds;


extern s32 sfx_alt_sounds;
extern s32 gFxSoundToggle;












/* 0x80094BE0 ProcessEffects -- 0x2414 doc-only giant: per-frame walk of
 * Effects[0..NumEffects): motion integration (vel/pyrvel/weight/drag), floor
 * + wall collision (wall_sound), damage application (damage_enemy /
 * CritterDamage / grids), morphs (ChangeEffect), streaks (UpdateFXStreak),
 * skinfx, child/parent bookkeeping, item spawning (PlaceItem), boss hooks. */

extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;
extern f32 gClockFrameStep;
extern f32 gWorldFloorMinY;
extern void GetWorldMat(struct mbnode* node, f32* matrix, f32* offset);
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern void PitchMat3(f32* matrix, f32 angle);
extern void RollMat3(f32* matrix, f32 angle);
extern void UnparentMatrix(struct mbnode* node, f32* matrix);
extern f32 NormalVector2D(f32* vector);
extern s32 AnimateATree(void* tree, s32 sequence, s32 transition);
extern s32 damage_player(s32 player, f32 damage, s32 c, u32 damagetype,
                         f32* dir);
extern s32 damage_enemy();
extern s32 CritterDamage();
extern void CritterDamagedPlayer(f32 damage, s32 player, s32 owner);
extern void PlayerDamagedEnemy();
extern void StartEnemyGrid(f32* pos, f32 radius);
extern s32 NextGridEnemy(void);
extern void StartItemGrid(f32* pos, f32 radius);
extern s32 NextGridItem(void);
struct Critter;
extern void CritterCollideStart(f32 *pt, f32 rad, struct Critter *skip);
extern void* CritterExpCollide();
extern void* CritterMoveNodeCol();
extern void* MissileCollidePlayer(f32 radius, f32* oldpos, f32* newpos,
                                  f32* hitpos);
extern s32 MissileCollideEnemy();
extern s32 ItemLineCollide(f32 radius, f32* from, f32* to,
                       f32* limitPosition, s32 stopAtFirst);
extern void* WeaponWallCollide(f32 radius, f32* oldpos, f32* newpos,
                               f32* hitpos);
extern u32 WorldObjGetAllFlags(void* object);
extern void WorldObjectExplode(void* object, f32* hitpos);
extern f32 FloorPos(f32 fallback, f32 radius, f32* position, s32 mode);
extern void ReflectVector(f32* vector, f32* normal, f32* out);
extern void BossGenerateEnemy(f32* matrix);
extern struct item* PlaceItem(s32 type, s32 subtype, char* name, f32* matrix);
extern void AddItemSub(struct item* item);
extern void AudioSplash(f32* pos);
extern void AudioWeaponReflect();
extern s32 MBPosLightNew(f32* pos, f32* color, f32 radius, f32 intensity);
extern f32 ItemCollSub();
extern void HealItem();
extern f32 DamageItem();
extern void* WeaponItemCollide();
extern void PlayerDamagedItem();
extern void CritterSetFxHitTime();
extern s32 RandInt(s32 limit);
extern void* MBPsysFirework(s32 a, struct mbnode* node, s32 count, s32 m0,
                            s32 m1, s32 m2, f32 rate, f32 power, f32 sc0,
                            f32 sc1, f32 sc2);
extern void DmgFxAdd(s32 idx);
extern void* MBOX_FindObject(char* name);
extern void MBSetObject(struct mbnode* node, void* object);
extern void AudioLegendItem(s32 mode, f32* position);
extern u8 gEnemies[];
extern int NumCritterInsts;
extern f32 gGameTime;
extern f32 sfx_lightradmul;
extern f32 sfx_lightattn;
extern u8 gWallCollisionResult[];
extern u8 gFloorCollisionInfo[];

struct fxworldobj {
    /* 0x00 */ u8 _00[0x10];
    /* 0x10 */ u32 flags;
};

struct fxcritterdesc {
    /* 0x00 */ u8 _00[0x20];
    /* 0x20 */ s16 type;
};
struct fxcritterheader {
    /* 0x000 */ u8 _000[0x120];
    /* 0x120 */ struct fxcritterdesc* desc;
};
struct fxcritter {
    /* 0x00 */ u8 _00[4];
    /* 0x04 */ struct fxcritterheader* header;
    /* 0x08 */ u8 _08[0x44];
    /* 0x4C */ f32 effectpos[3];
    /* 0x58 */ u8 _58[0x68];
    /* 0xC0 */ struct mbnode* node;
    /* 0xC4 */ u8 _c4[8];
    /* 0xCC */ struct fxcritterobject* object;
    /* 0xD0 */ u8 _d0[0x9F0];
    /* 0xAC0 */ s32 boss_texture;
    /* 0xAC4 */ s16 boss_timer_a;
    /* 0xAC6 */ s16 boss_timer_b;
};

struct fxcritterobject {
    /* 0x00 */ u8 _00[0x78];
    /* 0x78 */ struct mbnode* node;
};

struct fxenemy {
    /* 0x000 */ u8 _000[0x44];
    /* 0x044 */ f32 effectpos[4];
    /* 0x054 */ f32 pos[3];
    /* 0x060 */ u8 _060[0x54];
    /* 0x0B4 */ s32 state;
    /* 0x0B8 */ u8 _0b8[0x148];
    /* 0x200 */ f32 health;
    /* 0x204 */ u8 _204[0x34];
    /* 0x238 */ f32 radius;
    /* 0x23C */ u8 _23c[0x78];
    /* 0x2B4 */ f32 fxhittime[5];
    /* 0x2C8 */ s32 fxhitidx;
};

struct fxplayer {
    /* 0x000 */ s32 index;
    /* 0x004 */ u8 _004[0x50];
    /* 0x054 */ f32 col_pos[3];
    /* 0x060 */ u8 _060[4];
    /* 0x064 */ f32 effectpos[3];
    /* 0x070 */ u8 _070[0x78];
    /* 0x0E8 */ s32 state;
    /* 0x0EC */ u8 _0ec[0x34];
    /* 0x120 */ u32 shield_flags;
    /* 0x124 */ u8 _124[0x72c];
    /* 0x850 */ f32 radius;
    /* 0x854 */ f32 halfheight;
    /* 0x858 */ u8 _858[0x90];
    /* 0x8E8 */ f32 fxhittime;
};

/* The item pool is a fixed array of 0xF0-byte records.  Keep this local view
 * complete enough for ProcessEffects' direct item-grid collision pass and the
 * following SfxSkipItem policy helper. */
struct fxitemdef {
    /* 0x00 */ s32 type;
    /* 0x04 */ s32 subtype;
    /* 0x08 */ s16 coltype;
    /* 0x0A */ s16 colflags;
    /* 0x0C */ f32 radius;
    /* 0x10 */ u8 _10[0x40];
};
struct fxworldinfo {
    /* 0x00 */ u8 _00[0x68];
    /* 0x68 */ struct fxitemdef* itemdefs;
    /* 0x6C */ u8 _6c[0x38];
};
struct fxitem {
    /* 0x00 */ struct fxitemdef* def;
    /* 0x04 */ f32 worldmat[16];
    /* 0x44 */ f32 attn_pos[4];
    /* 0x54 */ f32 pos[4];
    /* 0x64 */ struct mbnode* node;
    /* 0x68 */ u32 objflags;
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
    /* 0xDC */ s16 data_type;
    /* 0xDE */ u8 data_mid[0xE];
    /* 0xEC */ s16 data_value;
    /* 0xEE */ u8 data_tail[2];
};
extern struct fxworldinfo gWorldInfo;
extern struct fxitem* sItems;


/* Advance every live effect.  The Xbox names for the principal locals are
 * `mat`, `omat`, `pos`, `opos`, `dir`, `hitpos`, `hit`, `moved`, and
 * `collision`.  The GC target keeps those same values in a 0x2f0-byte frame. */























/* 0x80097AA4 InitEffects -- doc-only 0xBAC giant: reads the fx def script,
 * resolves atree names (AtreeMatch/FindTexMod), fills EffectInfo[], stores
 * the skinfx frame bases (gDeathAltFx..gWhiteTex) and weapon/powerup buffers. */

extern struct mbnode* gMBSortObjNode;
extern u32 gWadAtreeHeaders[];
extern s32 etype_has_genfx[];
extern s32 etype_model_variant[];
extern s32 sGoodWizObjHack;
extern s32 sPowerupsHandle;
extern s32 sWeaponsHandle;
extern s32 gWhiteTex;
extern s32 gChromeSilverTex;
extern s32 gChromeGoldTex;
extern s32 gDeathLightFx;
extern s32 gSplashTex;
extern s32 gDeathGolemFx;
extern s32 gDeathAltFx;
#undef FamiliarSpit
#pragma pop

/* ===== auto/text_800933BC.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} ExplosionFxVec;

typedef struct {
    u8 pad0[0x18];
    ExplosionFxVec vecs[8];
} ExplosionFxColorTable;

extern s32 gCurWorldIdx;

static inline s32 play_800933BC(s32 sound, f32 *pos, s32 arg2, f32 vol, f32 *vel, s32 be, s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, pos, arg2, 0x800, vol);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics(idx, vel, 0, 0.0f, 0.0f);
    Effects[idx].fxhit = be;
    Effects[idx].hit_audio = cc;
    Effects[idx].wall_sound = d0;
    return idx;
}

static inline void ScaleFX_i(s32 idx, f32 x, f32 y, f32 z) {
    Effect *entry = &Effects[idx];
    if (entry->node != NULL) {
        MBTreeSetFlags(entry->node, 8, 0);
        entry->node->scale[0] = x;
        entry->node->scale[1] = y;
        entry->node->scale[2] = z;
    }
}

static inline void SfxSetMorph_i(s32 idx, s32 a, s32 b, f32 t) {
    EffectPage *view = (EffectPage *)((u8 *)EffectInfo + idx * 240);
    Effect *entry;
    if (idx < 0) {
        return;
    }
    entry = view->fx;
    entry->fxmorph = (s16)a;
    entry->fxmorph2 = (s16)b;
    entry->flags |= 0x4000;
    entry->morphtime = t;
}

static inline void SfxSetMat_i(s32 idx, u8 *mat, f32 *pos) {
    Effect *entry;
    if (idx >= 0) {
        entry = &Effects[idx];
        if (mat != NULL) {
            CopyMat3(mat, entry->node);
        }
        if (pos != NULL) {
            entry->node->mat[3][0] = pos[0];
            entry->node->mat[3][1] = pos[1];
            entry->node->mat[3][2] = pos[2];
        }
    }
}

static inline void SfxSetLight_i(s32 idx, ExplosionFxVec *color, f32 rad) {
    if (idx < 0) {
        return;
    }
    Effects[idx].lightrad = rad;
    if (color != NULL) {
        Effects[idx].lightcolor[0] = color->x;
        Effects[idx].lightcolor[1] = color->y;
        Effects[idx].lightcolor[2] = color->z;
    } else {
        Effects[idx].lightcolor[0] = gOneVector[0];
        Effects[idx].lightcolor[1] = gOneVector[1];
        Effects[idx].lightcolor[2] = gOneVector[2];
    }
}

static inline void SfxSetDamage_i(s32 idx, u32 type, s32 owner, f32 dmg, f32 rad, f32 delay) {
    Effect *entry;
    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    if ((s32)(type & 0xF) >= 5) {
        type &= ~0xC;
    }
    entry->damage = dmg;
    entry->damagetype = (DMG_TYPE)type;
    entry->damageradius = rad;
    entry->damagedelay = delay;
    entry->owner = (s16)owner;
}

static inline s32 StartFXSubN(s32 type, f32 *pos, u32 fla, u32 flb, f32 vol) {
    EffectHeader *h;
    s32 idx = -1;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    h = &EffectInfo[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, vol)) >= 0) {
        MBTreeSetZsortAdd(Effects[idx].node, h->zmod, 1);
        MBTreeSetAlpha(Effects[idx].node, h->alpha, 1);
        Effects[idx].type = (fx_type)type;
    }
    return idx;
}
/* StartExplosion: natural form. Effects[] and the light-colour table are reached
 * through the file's own .bss and .data anchors (both objects are defined in this
 * file), which is what gives the target's r30 (.data) / r31 (.bss) base registers.
 * vec[5] (not Vec3) is what puts vec at r1+0x18 with the 0xa0 frame. */
#pragma optimize_for_size on
s32 StartExplosion(u8 *obj, s32 type, f32 arg1)
{
    s32 ret;
    s32 flags;
    f32 scale;
    s32 sound;
    s32 i;
    s32 idx;

    sound = type;
    if (type == 0x1D) {
        sound = 0x16;
    }
    ret = play_800933BC(sound, (f32 *)(obj + 0x30), 0x2B, 0.0f, (f32 *)0, 0, 4, 0);
    switch (type) {
    case 0x1D:
        scale = 12.0f;
        flags = 0x421;
        ScaleFX_i(ret, 2.5f, 1.0f, 2.5f);
        Effects[ret].node->mat[3][1] += 3.0;
        idx = StartFXSubN(0x1D, (f32 *)(obj + 0x30), 0, 0, 0.0f);
        SfxSetMat_i(idx, obj, (f32 *)(obj + 0x30));
        break;
    case 0x18:
        scale = 12.0f;
        flags = 0x421;
        ScaleFX_i(ret, 1.75f, 1.0f, 1.75f);
        Effects[ret].node->mat[3][1] += 2.0;
        break;
    default:
        scale = 6.0f;
        flags = 0x421;
        ScaleFX_i(ret, 1.5f, 1.0f, 1.5f);
        break;
    case 0x17:
        scale = 4.0f;
        flags = 0x11;
        break;
    case 0x19:
        scale = 6.5f;
        flags = 0x800;
        SfxSetMorph_i(ret, 0x1A, 0x1B, 4.0f);
        ScaleFX_i(ret, 3.5f, 1.0f, 3.5f);
        break;
    }
    if (flags & 1) {
        SfxSetLight_i(ret, (ExplosionFxVec *)light_color[0], 2.0 * scale);
    }
    SfxSetDamage_i(ret, flags, 0, arg1, scale, 0.0f);
    if (gCurWorldIdx == 0xA && type == 0x18) {
        f32 vec[5];
        for (i = 0; i < 3; i++) {
            f32 vol;
            f32 yaw;
            f32 pitch;
            f32 speed;
            vol = 0.6 + Random(0.5f);
            speed = 6.0 + Random(3.0f);
            yaw = (-3.141592654) + Random(6.2831855f);
            pitch = 1.0471975513333334 + Random(0.5235988f);
            YawVec3(gZAxis, vec, yaw);
            PitchVec3(vec, vec, -pitch);
            vec[0] *= speed;
            vec[1] *= speed;
            vec[2] *= speed;
            idx = play_800933BC(0, (f32 *)(obj + 0x30), 0x10020000, vol, vec, -1, -1, -1);
            if (idx >= 0) {
                Effects[idx].damageradius = 6.0f;
                Effects[idx].hitcount = 180;
                MBPsysFlame(0, Effects[idx].node, (f32 *)gNegZAxis, vol, 0.5f, 2.0f);
            }
        }
    }
    return ret;
}
#pragma pop

/* ===== auto/text_80093918.c ===== */
#pragma push
typedef struct {
    f32 x, y, z;
} FamiliarFxVec;

typedef struct {
    FamiliarFxVec lightcolor;
    u8 padC[0x10 - 0xC];
    f32 lightrad;
    s32 node;
    u8 pad18[0x7C - 0x18];
    f32 damagedelay;
    FamiliarFxVec vel;
    u8 pad8C[0x98 - 0x8C];
    f32 colrad;
    u8 pad9C[0xA0 - 0x9C];
    f32 weight;
    u8 padA4[0xAC - 0xA4];
    f32 damage;
    u8 padB0[0xB4 - 0xB0];
    u32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    u8 padC0[0xF0 - 0xC0];
} FamiliarFxEffect;

typedef struct {
    u8 pad0[0xBA0];
    FamiliarFxEffect entries[1];
} FamiliarFxPool;

typedef struct {
    u8 pad0[0x18];
    FamiliarFxVec vecs[7];
    s32 vecIdx[16];
    u8 padAC[0xDFC - 0xAC];
    u32 flags[16];
} FamiliarFxColorTable;

#define FamiliarSpit ((u32 *)FamiliarSpit)
#define fw_color (*(FamiliarFxColorTable *)fw_color)
#define gOneVector (*(FamiliarFxVec *)gOneVector)
#define EffectInfo (*(FamiliarFxPool *)EffectInfo)
typedef struct {
    s32 index;    /* Player.index */
    s32 class_id; /* Player.class_id */
    u8 pad8[0x335C - 8];
} FamiliarFxPlayer;

static inline void fn_80093918_setvel(FamiliarFxEffect *entries, s32 idx, FamiliarFxVec *pos, f32 a0) {
    FamiliarFxEffect *ent;

    if (idx >= 0) {
        ent = &entries[idx];
        {
            f32 z = pos->z;
            f32 a = atan2(pos->x, z);
            ent->vel.x = pos->x;
            ent->vel.y = pos->y;
            ent->vel.z = pos->z;
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        if (a0 >= 0.0) {
            ent->weight = a0;
        }
        ent->colrad = 1.0f;
    }
}

static inline void fn_80093918_setflags(FamiliarFxEffect *entries, s32 idx, u32 flags, s32 arg2, f32 arg3) {
    FamiliarFxEffect *ent;

    if (idx >= 0) {
        ent = &entries[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = arg3;
        ent->damagetype = flags;
        ent->damagedelay = ent->damageradius = 0.0f;
        ent->owner = arg2 + 1;
    }
}

static inline void fn_80093918_setorigin(FamiliarFxPool *data, s32 idx, FamiliarFxVec *pos) {
    if (idx >= 0) {
        data->entries[idx].lightrad = 3.0f;
        if (pos != NULL) {
            data->entries[idx].lightcolor.x = pos->x;
            data->entries[idx].lightcolor.y = pos->y;
            data->entries[idx].lightcolor.z = pos->z;
        } else {
            data->entries[idx].lightcolor.x = gOneVector.x;
            data->entries[idx].lightcolor.y = gOneVector.y;
            data->entries[idx].lightcolor.z = gOneVector.z;
        }
    }
}

#pragma exceptions on
#pragma optimize_for_size on
s32 StartFamiliarFireBall(s32 arg0, s32 arg1, s32 arg2, FamiliarFxVec *pos, f32 scale, f32 arg5, f32 arg6) {
    FamiliarFxColorTable *tbl = &fw_color;
    FamiliarFxPool *data = &EffectInfo;
    s32 idx;
    f32 p[3];
    FamiliarFxVec *vecs;

    idx = StartFXTree((void *)FamiliarSpit[arg0], (f32 *)arg2, 0x101000E, 0x880, 3.0f);
    if (idx < 0) {
        return -1;
    }
    p[0] = pos->x * scale;
    p[1] = pos->y * scale;
    p[2] = pos->z * scale;
    fn_80093918_setvel(data->entries, idx, (FamiliarFxVec *)p, arg6);
    fn_80093918_setflags(data->entries, idx, tbl->flags[arg0], arg1, arg5);
    vecs = tbl->vecs;
    fn_80093918_setorigin(data, arg0, &vecs[tbl->vecIdx[gPlayers[arg1].class_id]]);
    return idx;
}
#pragma optimize_for_size reset
#undef fw_color
#undef gOneVector
#undef EffectInfo
#undef FamiliarSpit
#pragma pop

/* ===== auto/text_80093B04.c ===== */
#pragma push
#pragma exceptions on


#define EffectInfo ((u8 *)EffectInfo)

static inline s32 playEntry(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 idx = -1;
    GenFxHeader *entry;

    if (arg0 < 0 || arg0 >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", arg0);
        return -1;
    }
    entry = &t->entries[arg0];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = arg0;
        }
    }
    return idx;
}

#pragma optimize_for_size on
s32 StartFXNoLoop(s32 arg0, s32 arg1) {
    return playEntry(arg0, arg1, 0, 0x800);
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80093BC0.c ===== */
#pragma push
typedef struct MissileFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} MissileFxHeader;

typedef struct MissileFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0x60 - 0x18];
    s32 type;
    u8 pad_0x64[0x80 - 0x64];
    f32 vel_x;
    f32 vel_y;
    f32 vel_z;
    u8 pad_0x8C[0x98 - 0x8C];
    f32 colrad;
    u8 pad_0x9C[0xA0 - 0x9C];
    f32 weight;
    u8 pad_0xA4[0xBE - 0xA4];
    s16 fxhit;
    u8 pad_0xC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 pad_0xD4[0xF0 - 0xD4];
} MissileFxEffect;

typedef struct MissileFxPool {
    MissileFxHeader subs[0xDA];
    u8 pad_0xA38[0xBA0 - 0xA38];
    MissileFxEffect ents[1];
} MissileFxPool;

#define EffectInfo (*(MissileFxPool *)EffectInfo)

static inline s32 fn_80093BC0_play(s32 sound, s32 arg1, s32 arg3, f32 vol) {
    MissileFxPool *data = &EffectInfo;
    s32 idx = -1;
    MissileFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg1, arg3, 0x800, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}

static inline void fn_80093BC0_setpos(MissileFxPool *data, s32 idx, f32 *pos) {
    if (idx >= 0) {
        MissileFxEffect *ents = data->ents;
        MissileFxEffect *ent = &ents[idx];
        if (pos != NULL) {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            ent->vel_x = pos[0];
            ent->vel_y = pos[1];
            ent->vel_z = pos[2];
            if ((u32)ent->node != 0) {
                YawMat3((void *)ent->node, a);
            }
        }
        ent->colrad = ent->weight = 0.0f;
    }
}

static inline void fn_80093BC0_set(MissileFxPool *data, s32 idx, s16 a, s32 b, s32 c) {
    data->ents[idx].fxhit = a;
    data->ents[idx].hit_audio = b;
    data->ents[idx].wall_sound = c;
}

#pragma exceptions on
#pragma optimize_for_size on
s32 StartFXMissile(s32 sound, s32 arg1, f32 *pos, s32 arg3, s32 arg4, s32 arg5, s32 arg6, f32 vol) {
    MissileFxPool *data = &EffectInfo;
    s32 idx = fn_80093BC0_play(sound, arg1, arg3, vol);
    if (idx < 0) {
        return -1;
    }
    fn_80093BC0_setpos(data, idx, pos);
    fn_80093BC0_set(data, idx, arg4, arg5, arg6);
    return idx;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80093D08.c ===== */
#pragma push
/* Functions from 0x80093D08 to 0x80093D98, found by decomp-toolkit. */
#include "common.h"

typedef struct EffectView_SfxSet {
    u8 pad_0x0[0x64];
    s32 flags;
    u8 pad_0x68[0x74 - 0x68];
    f32 morphtime;
    u8 pad_0x78[0xA0 - 0x78];
    f32 weight;
    u8 pad_0xA4[0xBC - 0xA4];
    s16 owner;
    u8 pad_0xBE[0xC0 - 0xBE];
    s16 fxmorph;
    s16 fxmorph2;
    u8 pad_0xC4[0xE4 - 0xC4];
    s32 targetnode;
    u8 pad_0xE8[0xF0 - 0xE8];
} EffectView_SfxSet;

#define Effects ((EffectView_SfxSet *)Effects)

void SfxSetHitTarget(s32 arg0, s32 arg1, f32 arg2) {
    EffectView_SfxSet *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    entry->targetnode = arg1;
    entry->weight = arg2;
    entry->flags |= 0x40000000;
}

void SfxSetOwner(s32 arg0, s32 arg1) {
    EffectView_SfxSet *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    entry->owner = (s16)arg1;
}

void SfxSetMorph(s32 arg0, s32 arg1, s32 arg2, f32 arg3) {
    EffectView_SfxSet *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    entry->fxmorph = (s16)arg1;
    entry->fxmorph2 = (s16)arg2;
    entry->flags |= 0x4000;
    entry->morphtime = arg3;
}
#undef Effects
#pragma pop

/* ===== auto/text_80093D98.c ===== */
#pragma push
#pragma exceptions on

typedef struct StreakSetEffect {
    u8 pad_0x0[0x64];
    s32 flags;
    u8 pad_0x68[0x98 - 0x68];
    f32 colrad;
    u8 pad_0x9C[0xD4 - 0x9C];
    void *streak;
    f32 streakfwdmul;
    f32 streakscale;
    u8 pad_0xE0[0xF0 - 0xE0];
} StreakSetEffect;

#define Effects ((StreakSetEffect *)Effects)

#pragma optimize_for_size on
void SfxSetStreak(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 arg4, f32 arg5) {
    StreakSetEffect *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    entry->flags |= 0x40000;
    entry->streak = MBNewPoly(0, 4, arg1, 0);
    if (entry->streak != NULL) {
        MBPolyInstSetColorAlpha(entry->streak, arg2, arg3);
    }
    entry->streakfwdmul = arg5;
    if (arg4 > 0.0) {
        entry->streakscale = arg4;
    } else {
        entry->streakscale = entry->colrad;
    }
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_80093E50.c ===== */
#pragma push
#pragma exceptions on

typedef struct PhysicsSetEffect {
    u8 pad_0x0[0x14];
    void *node;
    u8 pad_0x18[0x80 - 0x18];
    f32 vel[3];
    f32 pyrvel[3];
    f32 colrad;
    u8 pad_0x9C[0xA0 - 0x9C];
    f32 weight;
    u8 pad_0xA4[0xF0 - 0xA4];
} PhysicsSetEffect;

#define Effects ((PhysicsSetEffect *)Effects)

#pragma optimize_for_size on
void SfxSetPhysics(s32 arg0, f32 *arg1, f32 *arg2, f32 arg3, f32 arg4) {
    PhysicsSetEffect *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    if (arg1 != NULL) {
        f32 z = arg1[2];
        f32 angle = atan2(arg1[0], z);
        entry->vel[0] = arg1[0];
        entry->vel[1] = arg1[1];
        entry->vel[2] = arg1[2];
        if (entry->node != NULL) {
            YawMat3(entry->node, angle);
        }
    }
    if (arg2 != NULL) {
        entry->pyrvel[0] = arg2[0];
        entry->pyrvel[1] = arg2[1];
        entry->pyrvel[2] = arg2[2];
    }
    if (arg3 >= 0.0) {
        entry->weight = arg3;
    }
    if (arg4 >= 0.0) {
        entry->colrad = arg4;
    }
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_80093F30.c ===== */
#pragma push
/* Functions from 0x80093F30 to 0x80093FA0, found by decomp-toolkit. */
#include "common.h"

typedef struct DamageSetEffect {
    u8 pad0[0x7C];
    f32 damagedelay;
    u8 pad80[0xAC - 0x80];
    f32 damage;
    u8 padB0[4];
    s32 damagetype;
    f32 damageradius;
    s16 owner;
    s16 fxhit;
    u8 padC0[0xCC - 0xC0];
    s32 hit_audio;
    s32 wall_sound;
    u8 padD4[0xF0 - 0xD4];
} DamageSetEffect;

#define Effects ((DamageSetEffect *)Effects)

void SfxSetDamage(s32 arg0, s32 arg1, s32 arg2, f32 arg3, f32 arg4, f32 arg5) {
    DamageSetEffect *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    if ((arg1 & 0xF) >= 5) {
        arg1 &= ~0xC;
    }
    entry->damage = arg3;
    entry->damagetype = arg1;
    entry->damageradius = arg4;
    entry->damagedelay = arg5;
    entry->owner = (s16)arg2;
}

void SfxSetHit(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    DamageSetEffect *entry;

    if (arg0 < 0) {
        return;
    }
    entry = &Effects[arg0];
    entry->fxhit = (s16)arg1;
    entry->hit_audio = arg2;
    entry->wall_sound = arg3;
}
#undef Effects
#pragma pop

/* ===== auto/text_80093FA0.c ===== */
#pragma push
#pragma exceptions on

typedef struct MatSetNode {
    /* 0x00 */ u8 unk_0x0[0x30];
    /* 0x30 */ f32 pos_x; /* mbnode.mat[3][0..2]: world translation */
    /* 0x34 */ f32 pos_y;
    /* 0x38 */ f32 pos_z;
} MatSetNode;

typedef struct MatSetEffect {
    /* 0x00 */ u8 unk_0x0[0x14];
    /* 0x14 */ MatSetNode *node;
    /* 0x18 */ u8 unk_0x18[0xD8];
} MatSetEffect;

#define Effects ((MatSetEffect *)Effects)


#pragma optimize_for_size on
void SfxSetMat(s32 arg0, u8 *arg1, f32 *arg2) {
    MatSetEffect *entry;

    if (arg0 >= 0) {
        entry = &Effects[arg0];
        if (arg1 != NULL) {
            CopyMat3((void *)((s32)arg1), (void *)((s32)entry->node));
        }
        if (arg2 != NULL) {
            entry->node->pos_x = arg2[0];
            entry->node->pos_y = arg2[1];
            entry->node->pos_z = arg2[2];
        }
    }
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_80094020.c ===== */
#pragma push
typedef struct ParentSetEffect {
    /* 0x00 */ u8 unk_0x0[0x14];
    /* 0x14 */ s32 node;
    /* 0x18 */ s32 *atree;
    /* 0x1C */ u8 unk_0x1C[0xD4];
} ParentSetEffect;

#define Effects ((ParentSetEffect *)Effects)


void SfxSetParent(s32 arg0, s32 arg1) {
    ParentSetEffect *entry;

    if (arg0 >= 0) {
        entry = &Effects[arg0];
        MBNodeSetParent((void *)entry->node, (void *)arg1);
        if (entry->atree != NULL) {
            MBTreeSetFlags((void *)*entry->atree, 0x10, 0);
        }
    }
}
#undef Effects
#pragma pop

/* ===== auto/text_80094080.c ===== */
#pragma push
#pragma exceptions on

typedef struct WallHitFxHeader {
    u32 atree;
    s32 zmod;
    s32 alpha;
} WallHitFxHeader;

typedef struct WallHitFxEffect {
    s32 node;
    u8 pad_0x4[0x4C - 0x4];
    s32 type;
    u8 pad_0x50[0xF0 - 0x50];
} WallHitFxEffect;

typedef struct WallHitFxPool {
    WallHitFxHeader subs[0xDA];
    u8 pad_0xA38[0xBB4 - 0xA38];
    WallHitFxEffect ents[1];
} WallHitFxPool;

extern s32 gWallHitFx[];
#define EffectInfo (*(WallHitFxPool *)EffectInfo)
#pragma optimize_for_size on
static inline s32 fn_80094080_inline(s32 arg0, s32 sound, s32 flags) {
    WallHitFxPool *data = &EffectInfo;
    s32 idx = -1;
    WallHitFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}
#pragma optimize_for_size reset

#pragma optimize_for_size on
s32 AddWallHitCol(s32 arg0, u32 arg1) {
    s32 idx = fn_80094080_inline(arg0, gWallHitFx[arg1 & 0xF], 0x880);
    AudioEffect(5, (f32 *)arg0);
    return idx;
}
#pragma optimize_for_size reset
#undef EffectInfo
#pragma pop

/* ===== auto/text_80094164.c ===== */
#pragma push
typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} PlayerHitFxHeader;

typedef struct {
    s32 node;
    u8 pad4[0x4C - 0x4];
    s32 type;
    u8 pad50[0xF0 - 0x50];
} PlayerHitFxEffect;

typedef struct {
    PlayerHitFxHeader subs[0xDA];
    u8 padA38[0xBB4 - 0xA38];
    PlayerHitFxEffect entries[1];
} PlayerHitFxPool;

typedef struct {
    u8 pad0[0xD24];
    s32 kindidA[5];
    s32 kindidB[5];
    s32 kindidC[5];
    s32 kindidD[5];
} PlayerHitFxKindTable;

#define fw_color (*(PlayerHitFxKindTable *)fw_color)
#define EffectInfo (*(PlayerHitFxPool *)EffectInfo)
extern s32 sfx_alt_sounds;


static inline s32 fn_80094164_spawn3(PlayerHitFxPool *data, s32 arg0, s32 sound) {
    PlayerHitFxHeader *sub;
    s32 idx = -1;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        if ((idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, 0x880, 0.0f)) >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline s32 fn_80094164_play3(PlayerHitFxPool *data, s32 arg0, s32 *sounds, s32 type) {
    s32 sound = sounds[type];
    return fn_80094164_spawn3(data, arg0, sound);
}

#pragma exceptions on
#pragma inline_depth(4)
s32 AddPlayerHitCol(s32 arg0, u32 arg1, s32 arg2) {
    PlayerHitFxKindTable *tbl = &fw_color;
    PlayerHitFxPool *data = &EffectInfo;
    s32 type = arg1 & 0xF;

    if (sfx_alt_sounds != 0) {
        if (arg2 != 0) {
            return fn_80094164_play3(data, arg0, tbl->kindidB, type);
        }
        return fn_80094164_play3(data, arg0, tbl->kindidA, type);
    }
    if (arg2 != 0) {
        return fn_80094164_play3(data, arg0, tbl->kindidD, type);
    }
    return fn_80094164_play3(data, arg0, tbl->kindidC, type);
}
#undef fw_color
#undef EffectInfo
#pragma pop

/* ===== auto/text_80094440.c ===== */
#pragma push
#define EffectInfo ((u8 *)EffectInfo)
extern s32 gItemHitFx[];
extern s32 gItemHitFxAlt[];

static inline s32 SoundPlayInline_80094440(GenFxPool *t, s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    GenFxHeader *entry;
    s32 idx = -1;

    if (arg0 < 0 || arg0 >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", arg0);
        return -1;
    }
    entry = &t->entries[arg0];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = arg0;
        }
    }
    return idx;
}

static inline s32 SoundId(s32 n) {
    return gItemHitFx[n];
}

static inline s32 SoundIdAlt(s32 n) {
    return gItemHitFxAlt[n];
}

extern const s32 lbl_80122DAC_c[];
#pragma exceptions on
s32 AddItemHitCol(s32 arg0, s32 arg1, s32 arg2) {
    GenFxPool *t = (GenFxPool *)EffectInfo;

    arg1 &= 0xF;
    if (arg2 != 0) {
        return SoundPlayInline_80094440(t, SoundIdAlt(arg1), arg0, 0, 0x880);
    }
    return SoundPlayInline_80094440(t, SoundId(arg1), arg0, 0, 0x880);
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_800945D0.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} EnemyHitFxHeader;

typedef struct {
    u8 pad0[0x14];
    s32 node;
    u8 pad18[0x60 - 0x18];
    s32 type;
    u8 pad64[0xF0 - 0x64];
} EnemyHitFxEffect;

typedef struct {
    EnemyHitFxHeader subs[0xDA];
    u8 padA38[0xBA0 - 0xA38];
    EnemyHitFxEffect entries[1];
} EnemyHitFxPool;

typedef struct {
    u8 pad0[0xD24];
    s32 kindidA[5];
    s32 kindidB[5];
    s32 kindidC[5];
    s32 kindidD[5];
    s32 kindidE[5];
    s32 kindidF[5];
} EnemyHitFxKindTable;

#define fw_color (*(EnemyHitFxKindTable *)fw_color)
#define EffectInfo (*(EnemyHitFxPool *)EffectInfo)
extern s32 sfx_alt_sounds;
extern s32 gFxSoundToggle;


static inline s32 fn_800945D0_spawn(EnemyHitFxPool *data, s32 arg0, s32 sound, s32 flags) {
    s32 idx = -1;
    EnemyHitFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)arg0, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

#pragma optimize_for_size on
s32 AddEnemyHitCol(s32 arg0, u32 arg1, s32 arg2, s32 arg3, s32 arg4, f32 scale) {
    EnemyHitFxKindTable *tbl = &fw_color;
    EnemyHitFxPool *data = &EffectInfo;
    s32 type = arg2 & 0xF;
    s32 sound;
    s32 idx;
    f32 vol;
    EnemyHitFxEffect *ent;
    u8 unused[8];

    if (arg4 == 11 || arg4 == 21) {
        if (arg3 != 0) {
            sound = tbl->kindidF[type];
        } else {
            sound = tbl->kindidE[type];
        }
        vol = 0.5 * scale;
    } else if (arg4 == 29 || arg4 == 5 || sfx_alt_sounds != 0) {
        if (arg3 != 0) {
            sound = tbl->kindidB[type];
        } else {
            sound = tbl->kindidA[type];
        }
        vol = 1.0f;
    } else {
        if (arg3 != 0) {
            sound = tbl->kindidD[type];
        } else {
            sound = tbl->kindidC[type];
        }
        vol = 0.5 * scale;
    }
    if (sound == 4) {
        sound = (gFxSoundToggle & 1) + 6;
        gFxSoundToggle++;
    }
    if (sound == 5) {
        sound = (gFxSoundToggle & 1) + 8;
        gFxSoundToggle++;
    }
    idx = fn_800945D0_spawn(data, arg0, sound, 0x880);
    if (idx < 0) {
        return idx;
    }
    if (arg1 != 0 && idx >= 0) {
        ent = &((EnemyHitFxEffect *)((u8 *)data + 0xBA0))[idx];
        if (arg1 != 0) {
            CopyMat3((void *)arg1, (void *)ent->node);
        }
    }
    ent = &((EnemyHitFxEffect *)((u8 *)data + 0xBA0))[idx];
    if ((u32)ent->node != 0) {
        MBTreeSetFlags((void *)ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = vol;
        *(f32 *)(ent->node + 0x44) = vol;
        *(f32 *)(ent->node + 0x48) = vol;
    }
    MBTreeSetZsortAdd((void *)ent->node, 0.5 + vol * data->subs[type].zmod, 1);
    return idx;
}
#pragma optimize_for_size reset
#undef fw_color
#undef EffectInfo
#pragma pop

/* ===== auto/text_80094868.c ===== */
#pragma push
#pragma exceptions on

typedef struct ScaleFxNode {
    /* 0x00 */ u8 unk_0x0[0x40];
    /* 0x40 */ f32 scale_x; /* mbnode.scale[0..2] */
    /* 0x44 */ f32 scale_y;
    /* 0x48 */ f32 scale_z;
} ScaleFxNode;

typedef struct ScaleFxEffect {
    /* 0x00 */ u8 unk_0x0[0x14];
    /* 0x14 */ ScaleFxNode *node;
    /* 0x18 */ u8 unk_0x18[0xD8];
} ScaleFxEffect;

#define Effects ((ScaleFxEffect *)Effects)


#pragma optimize_for_size on
void ScaleFX(s32 arg0, f32 x, f32 y, f32 z) {
    ScaleFxEffect *entry;

    entry = &Effects[arg0];
    if (entry->node != NULL) {
        MBTreeSetFlags((void *)((s32)entry->node), 8, 0);
        entry->node->scale_x = x;
        entry->node->scale_y = y;
        entry->node->scale_z = z;
    }
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_800948E8.c ===== */
#pragma push
#define Effects ((HealFxEffect *)Effects)

#pragma optimize_for_size on
s32 StartFXMat(s32 arg0, u8 *arg1) {
    s32 ret;
    HealFxEffect *p;
    s32 pad;

    pad = 0;
    ret = StartFXSub(arg0, (f32 *)((s32)(arg1 + 0x30)), 0, 0x800, 0.0f);
    if (ret >= 0) {
        p = &Effects[ret];
        if (arg1 != NULL) {
            CopyMat3((void *)((s32)arg1), (void *)p->node);
        }
    }
    return ret;
}
#undef Effects
#pragma pop

/* ===== auto/text_80094954.c ===== */
#pragma push
#pragma exceptions on


#define EffectInfo ((u8 *)EffectInfo)
s32 StartFXSub(s32 arg0, f32 *arg1, s32 arg2, s32 arg3, f32 arg4) {
    GenFxPool *t = (GenFxPool *)EffectInfo;
    s32 idx = -1;
    GenFxHeader *entry;

    if (arg0 < 0 || arg0 >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", arg0);
        return -1;
    }
    entry = &t->entries[arg0];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)arg1, arg2, arg3, arg4);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = arg0;
        }
    }
    return idx;
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_80094A04.c ===== */
#pragma push
#pragma exceptions on
typedef struct FxTreeSeq { /* atreeseq */
    u8 pad_0x0[0x20];
    s16 numframes;
    s16 framerate;
} FxTreeSeq;

typedef struct FxTreeAnimInfo { /* animinfo (atree + 4) */
    FxTreeSeq *seqheader;
    u8 pad_0x4[0x30];
    s16 repeat;
} FxTreeAnimInfo;

typedef struct FxTreeEffect {
    u8 pad_0x0[0x14];
    u8 *node;
    s32 *atree;
    FxTreeAnimInfo animinfo;
    u8 pad_0x54[0x64 - 0x54];
    s32 flags;
    f32 endtime;
    f32 maxtime;
    u8 pad_0x70[0xF0 - 0x70];
} FxTreeEffect;

#define Effects ((FxTreeEffect *)Effects)
#define gIdentityMatrix ((char *)gIdentityMatrix)
#pragma optimize_for_size on
s32 StartFXTree(void *arg0, f32 *arg1, s32 arg2, s32 arg3, f32 arg4) {
    s32 idx;
    FxTreeEffect *p;
    FxTreeAnimInfo *sub;
    s32 n;
    struct mbnode *heap;

    if (arg0 == 0) {
        return -1;
    }
    idx = FindEffectIdx();
    p = &Effects[idx];
    p->atree = AtreeInitSub(arg0, &p->atree, 0, arg3, 0);
    if (p->atree == NULL) {
        return -1;
    }
    if (arg3 & 0x2000) {
        heap = gMBPreSceneRoot;
    } else if (arg3 & 0x800) {
        heap = gFxNodeRoot;
    } else {
        heap = gSceneRoot;
    }
    p->node = MBNewNode(heap, gIdentityMatrix, 1);
    if (p->node == NULL) {
        AtreeDelete(&p->atree);
        return -1;
    }
    MBNodeSetParent((void *)*p->atree, (void *)p->node);
    sub = &p->animinfo;
    if (arg4 > 0.0) {
        p->endtime = gClockTime + arg4;
        sub->repeat = 1;
    } else {
        n = sub->seqheader->numframes;
        if (n == 0) {
            sub->repeat = 1;
            n = 30;
        }
        p->endtime = 0.00111111 * ((f32)n * (f32)sub->seqheader->framerate) + gClockTime;
    }
    if (arg2 & 0x20000000) {
        sub->repeat = 0;
    }
    p->maxtime = p->endtime - gClockTime;
    p->flags = arg2;
    if (arg1 != NULL) {
        *(f32 *)(p->node + 0x30) = arg1[0];
        *(f32 *)(p->node + 0x34) = arg1[1];
        *(f32 *)(p->node + 0x38) = arg1[2];
    }
    return idx;
}
#pragma optimize_for_size reset
#undef Effects
#undef gIdentityMatrix
#pragma pop

/* ===== auto/text_80094BE0.c ===== */
#pragma push
#pragma optimize_for_size on
#define gPlayers ((u8 *)gPlayers)
/* auto/text_80094BE0.c: ProcessEffects from sabishii-bit's draft of ProcessEffects (game/sfx/sfx.c): their file with the other functions removed, names mapped to this project's symbols. */
/* sfx.c -- GCN SFX.OBJ (shell3D.pdb module .\Release\SFX.OBJ), NonMatching.
 *
 * The effects engine: the Effects[64] live-fx pool (stride 0xF0, see
 * include/game/effect.h), the EffectInfo[218] def table, the Start* spawn
 * family, the SfxSet* property setters, the skin-FX flash system, the DmgFx*
 * collision-volume debug visualizers, and the per-frame driver ProcessEffects.
 *
 * TU boundary evidence:
 *   .text      0x800911C8..0x800988A4 (select.c ends at 0x800911C8; the shop
 *              TU starts at 0x800988A4 with do_shop)
 *   extab      0x80006D00..0x80006EB0 (flush after select.c's claim)
 *   extabindex 0x8000ABD0..0x8000AE58 (contiguous entries 0x91210..0x986A0)
 *   sdata2     pool 0x80348058..~0x80348328 (shared constants: 0x80348060
 *              conversion magic + 0x80348068 zero referenced from both ends
 *              of the range -> single TU)
 *
 * GC emits the file roughly in REVERSE of the Xbox source order with local
 * moves (skin-FX + DmgFx first, Start* family, StartFXSub/Tree, then
 * ProcessEffects and the management/init code) -- names below are mapped
 * BEHAVIORALLY (Ghidra decompile vs the PDB roster), not by position.
 *
 * NOTE: BATCH-5 had placed the name StartFXMat on 0x800911C8 (TU-start
 * position guess). Decompile shows 0x800911C8 packs the 6-float skin-FX
 * record used by CritterDoSfx/PlayerKnockback (= SetSkinFX), while
 * 0x800948E8 starts an effect from a matrix (StartFXSub + CopyMat3)
 * = the real StartFXMat. symbols.txt updated accordingly.
 *
 * Function map (GCN addr -> shell3D name; confidence):
 *   0x800911C8 SetSkinFX          (G) pack skinfx {frames,-rate,rate,base,loops,999} [high] BODY
 *   0x80091210 ProcessSkinFX      (G) advance skinfx timer (CritterUpdateSkinfx)     [high] BODY
 *   0x800912B4 DoProcessSkinFX    (G) apply skinfx frame+alpha to a node             [high] BODY
 *   0x800913A0 DmgFxConeAdd       (G) new "COLCYL" debug node                        [med]
 *   0x80091488 DmgFxCircleAdd     (G) new "COLCIR" debug node                        [med]
 *   0x80091570 DmgFxConeUpdate    (G) -> DmgFxNodeUpdate(n, r, h)                    [med]  BODY
 *   0x80091590 DmgFxCircleUpdate  (G) -> DmgFxNodeUpdate(n, r, r)                    [med]  BODY
 *   0x800915BC DmgFxNodeUpdate    (G) scale debug node (parent-chain compensated)    [high] BODY (parked: 6-insn order residual)
 *   0x80091700 DmgFxAdd           (G) dmgdebug node: COLCIR sphere or COLARC fan
 *                                     (arcs = (int)(acosf(mindp)*180/pi/15))         [high]
 *   0x800918AC SfxSetLight        (G) lightrad + lightcolor (default gOneVector)     [high] BODY
 *   0x8009190C StartHealFx            typed spawn from matrix (attract caller)      [high] BODY (parked: sched tie 12)
 *   0x8009198C StartDeathFX       (G) FX_DEATH_HEALTH/EXP + reparent + minendtime   [high] BODY (parked: 1-insn fold)
 *   0x80091AC0 StartGenHitFx            per-enemy hit/death fx via page tables        [high] BODY (parked: assoc tie 6)
 *   0x80091B98 StartEnemyDeathFX  (G) FX_ENEDEATH1 + launch vel + morph->ENEDEATH2  [high]
 *   0x80091D50 StartEnemyAtkFX    (G) FX_ENEATK1+n                                  [high] BODY (parked: renum)
 *   0x80091E34 StartGenFX         (G) FX_GENFX1..3 (n=1..3)                         [high] BODY (parked: renum)
 *   0x80091F34 StartGemFX            Start* (gem family?)
 *   0x800920E0 StartBagFX            Start* + Random + atan2 (firework-like)
 *   0x800922A0 StartEnterFX       (G) FX_ENTER, flb 0x80880                         [high] BODY (parked: renum)
 *   0x8009233C StartBlockFX       (G) FX_BLOCK + per-class frame + player reparent  [high] BODY (parked: 1-insn fold)
 *   0x80092464 StartComboFX       (G) combo sphere/color pair + class light color   [high]
 *   0x800926BC StartLevelUpFX     (G) FX_LEVELUP_* via color table 0x80122E60       [high] BODY (parked: renum)
 *   0x80092794 StartShieldFX            Start* via Sub + launch helper SfxSetPhysics
 *   0x800929C8 StartMagicHealFX   (G) FX_MAGICHEAL + scale/32 clamp                 [high] BODY (parked: renum)
 *   0x80092AC0 StartMagicPlayerFX (G) FX_START_MAGIC, flb 0x880                     [high] BODY (parked: renum)
 *   0x80092B58 StartThrowMagicFX            Start* + atan2
 *   0x80092DF4 StartMagicFX            Start* via Sub + SfxSetPhysics
 *   0x80092FC0 SuicideExplosion   (G) big multi-part explosion (enemy.c caller)      [med-high]
 *   0x800933BC StartExplosion     (G) largest Start*: MBPsysFlame + debris + Random  [high]
 *   0x80093918 StartFamiliarFireBall            Start* + gPlayerRecords + atan2 (shield-like)
 *   0x80093B04 StartFXNoLoop            plain typed spawn (~StartFXNoLoop)            [high] BODY (parked: renum)
 *   0x80093BC0 StartFXMissile            Start* + atan2
 *   0x80093D08 SfxSetHitTarget    (G) targetnode + speed, flags|=0x40000000          [high] BODY
 *   0x80093D38 SfxSetOwner        (G) owner s16                                      [high] BODY
 *   0x80093D5C SfxSetMorph        (G) fxmorph/fxmorph2 + morphtime, flags|=0x4000    [high] BODY
 *   0x80093D98 SfxSetStreak            streak attach (MBNewPoly+SetColorAlpha) ~SfxSetStreak
 *   0x80093E50 SfxSetPhysics            launch-velocity helper (atan2 + node yaw)
 *   0x80093F30 SfxSetDamage       (G) damage/radius/delay/type/owner                 [high] BODY
 *   0x80093F74 SfxSetHit          (G) fxhit + hit_audio + wall_sound                 [high] BODY
 *   0x80093FA0 SfxSetMat          (G) CopyMat3 into node + pos                       [high] BODY
 *   0x80094020 SfxSetParent       (G) reparent node, show atree root                 [high] BODY
 *   0x80094080 AddWallHitCol            Start* + sounds_evt call (AudioEffect)
 *   0x80094164 AddPlayerHitCol            Start* (big)
 *   0x80094440 AddItemHitCol            Start* w/ string-name def lookup (0x80122DAC)
 *   0x800945D0 AddEnemyHitCol            Start* (big, CopyMat3)
 *   0x80094868 ScaleFX            (G) node flags|=8 + scale[3]                       [high] BODY
 *   0x800948E8 StartFXMat         (G) StartFXSub(type, mat+12, 0, 0x800) + CopyMat3  [high] BODY
 *   0x80094954 StartFXSub         (G) EffectInfo[type] -> StartFXTree + zmod/alpha   [high] BODY
 *   0x80094A04 StartFXTree        (G) core spawn: FindEffectIdx + atree build        [high] BODY
 *   0x80094BE0 ProcessEffects     (G) 0x2414 giant per-frame driver                        doc-only
 *   0x80096FF4 SfxSkipItem        (L) item-vs-effect skip policy switch(def->type)   [high] BODY
 *   0x8009716C UpdateFXStreak     (L) streak poly update                        [high] BODY (parked: quad sched tie)
 *   0x80097394 FindEffectIdx      (L) oldest-slot allocator                          [high] BODY
 *   0x80097474 SfxGetNode         (G) Effects[i].node                                [high] BODY
 *   0x8009748C PlaceEffectOnFloor (G) floor probe + snap matrix                      [high] BODY
 *   0x80097540 ChangeEffect       (G) swap live fx to a new def                      [high] BODY
 *   0x80097644 SfxDeleteParented  (G) delete fx parented under a node                [high] BODY
 *   0x800976C0 SfxDeleteParentedSub (L) recursive child/sibling walk                 [high] BODY
 *   0x80097790 DeleteEffect       (G) full teardown (msgPost, atree, childfx)   [high] BODY
 *   0x800979D4 ZeroEffect         (L) reset dynamics fields of a slot                [high] BODY
 *   0x80097AA4 InitEffects        (G) 0xBAC: parse fx defs, resolve atrees                 doc-only
 *   0x80098650 ClearCustomEffect  (G) EffectInfo[type].atree = 0                     [high] BODY
 *   0x8009867C InitCustomEffect   (G) -> InitCustomEffectSub(..., 1)                 [high] BODY
 *   0x800986A0 InitCustomEffectSub(L) register a custom fx def                  [high] BODY
 *
 * Xbox SFX.OBJ functions with no separate GC body (inlined or dropped):
 *   InitEffect, DmgFxNodeAdd (inlined into both Add twins), DmgFxUpdate,
 *   StartFXLoop/StartFXNoLoop/StartFXMissile (likely among the unnamed
 *   fn_ Start* bodies above -- kept fn_ until behaviorally pinned).
 *
 * Data:
 *   Effects[64]    .bss  0x80285BB8   live pool (effect.h verified)
 *   EffectInfo[218].bss  0x80285018   resolved def table (EffectHeader[218])
 *   NumEffects     .sbss 0x80344BDC   pool high-water mark
 *   gOneVector     .data 0x80127D10   {1,1,1,0} default SfxSetLight color (ml_fmath
 *                  unit-scale vector; Xbox light_color is the 7x3 table at 0x801220A0)
 *   gIdentityMatrix   .data              4x4 identity matrix (MB lib, shared)
 *   gFrameTicks   .sbss              integer frame delta (shared w/ camera.c etc)
 *   gChromeGoldTex/gChromeSilverTex .sbss          skinfx special frame-base values (InitEffects)
 *   "COLCYL"/"COLCIR"/"COLARC"        debug object names in the sdata2 pool
 *   "Bad Effect type: %d" 0x80114790  StartFXSub/Start* error format
 */

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H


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
 *   get_actual_screen_pos: mulli r_,r_,396 (0x18C stride) + cam+4 -> mat
 *   field loads/stores on &gCameras[i]:
 *     0x04 mat   0x64 wpos  0xA4 pyr  0xC4 radius  0xC8 trans_mode
 *     0xD0 mode  0xE0 num1  0xE4 num2 0xE8 num3    0xEC c_mode
 *     0xF4 camobj (OBJGRP*)  0xF8 a_mode  0x100 pn 0x118 attnobj (OBJGRP*)
 *     0x12C attn 0x14C delta 0x16C attn_dest_no_offset
 *   Every offset < 0x18C matches the Xbox layout; no GC deltas found.
 *
 * The struct is naturally 4-byte packed to exactly 0x18C -- no padding needed.
 */

struct OBJGRP; /* sizeof == 0x18C */

/* The engine's camera array: 6 views, @0x8023F8D0 (GC). */
extern Camera gCameras[6];

#endif /* GAME_CAMERA_H */

/* ---- end game/camera.h ---- */
/* ---- from game/effect.h ---- */
#ifndef GAME_EFFECT_H
#define GAME_EFFECT_H

/* types.h: already included above */
/* ---- from game/atree.h ---- */
#ifndef GAME_ATREE_H
#define GAME_ATREE_H

/* types.h: already included above */

struct anodeinfo;     /* the node-description record, completed in atree.c */
struct atreeseq; /* 0x38 */

#endif /* GAME_ATREE_H */

/* ---- end game/atree.h ---- */

/*
 * SFX live-effect record and effect-definition tables for Gauntlet Dark Legacy.
 *
 * Reconstructed from the Xbox debug PDB (research/xbox_symbols/misc.h):
 *   struct effect       -> Effect        (Id=3298, Size=0xF0)
 *   struct EFFECTHEADER -> EffectHeader  (Id=3354, Size=0x0C)
 *   struct EFFECTINFO   -> (documented below; Id=3504, Size=0x28)
 *   enum   fx_type      (Id spanning 0..217, MAXEFFECTTYPES=218)
 *   enum   DMG_TYPE
 *
 * Every field offset below was VERIFIED against the GameCube (GUNE5D) target
 * asm of the SFX.OBJ effect routines (ZeroEffect@0x800979D4,
 * FindEffectIdx@0x80097394, ChangeEffect, DeleteEffect, ProcessEffects):
 *   - stride is 0xF0  (ZeroEffect/FindEffectIdx: "mulli rX,rIdx,240")
 *   - node   @+0x14   (ChangeEffect: lwz r,20(effect))
 *   - atree  @+0x18   (ChangeEffect: lwz r,24(effect); deref .root at +0)
 *   - type   @+0x60   (FindEffectIdx: stw 0,96(effect) before DeleteEffect)
 *   - flags  @+0x64   (FindEffectIdx: lwz 0,100; andis. ...; ZeroEffect same)
 *   - endtime@+0x68   (FindEffectIdx: lfs f,104(effect) life compare)
 *   - vel[3]@+0x80, pyrvel[3]@+0x8c, colrad@+0x98, weight@+0xa0,
 *     dragx@+0xa4, dragz@+0xa8, fxhit@+0xbe, fxmorph@+0xc0, fxmorph2@+0xc2,
 *     hit_audio@+0xcc, wall_sound@+0xd0, streak@+0xd4, minendtime@+0x70,
 *     damagedelay@+0x7c, childfx@+0xe8  (all confirmed in ZeroEffect stores).
 * The GC layout matches the Xbox `struct effect` byte-for-byte. (The earlier
 * hand notes of node@+0x04 / flags@+0x54 / timer@+0x58 were off by 0x10 and
 * are superseded by the asm above.)
 *
 * Live effect array : Effects[64]   @ .bss 0x80285BB8  (64 * 0xF0 = 0x3C00)
 * Active-slot count : NumEffects    @ .sbss 0x80344BDC (high-water mark)
 * Effect def table  : EffectInfo[]  @ .bss 0x80285018  (0xBA0 = 248 * 0x0C,
 *                     entries are EffectHeader: [atreeheader*, zmod, alpha])
 */

/* Shared engine types referenced only by pointer; defined by their own
 * subsystems. Forward declarations keep this header self-contained. */
struct mbnode;      /* MB (model-behaviour) scene node */
struct polyinst;    /* streak / poly instance          */
struct item;        /* pickup item spawned by an effect */
struct atreeheader; /* size 0xF0 */

/*
 * Authoring/source effect-def struct (Xbox `struct EFFECTINFO`, 0x28 bytes):
 *   char desc[32];  int zmod;  int alpha;
 * The name string is resolved to an atree pointer at load time, producing the
 * runtime EffectHeader rows above; the GC EffectInfo[] global holds the
 * resolved EffectHeader form, so the source struct is documented here only.
 */

#endif /* GAME_EFFECT_H */

/* ---- end game/effect.h ---- */
/* ---- from game/player.h ---- */

/* ---- end game/player.h ---- */
/* ---- from game/mbnode.h ---- */
#ifndef GAME_MBNODE_H
#define GAME_MBNODE_H

/* types.h: already included above */

/* mbnode - one node of the MB scene graph (the handle every placed object,
 * player, enemy, critter and effect hangs its geometry from).
 *
 * The layout is the Xbox shell3D.pdb record `struct mbnode // Size=0x80
 * (Id=3249)` in research/xbox_symbols/misc.h, adopted here field for field.
 * Before this header the same record existed only as a partial file-local
 * view in src/game/sfx/sfx.c, so every other consumer addressed it with raw
 * byte offsets; those offsets are what pinned the layout on GameCube, and
 * each one below is annotated with the access that proves it:
 *
 *   mat[3][0..2]  0x30/0x34/0x38  the node's world translation row -
 *                 f32 stores in sfx.c (SfxSetNodePos), gauntworld.c
 *                 ProcessItemWobjs (WorldObj.nodeptr + 48/52/56) and player.c
 *                 do_players (PF(p->mbnode, 0x30..0x38, f32)).
 *   scale[0..2]   0x40/0x44/0x48  three consecutive f32 stores in sfx.c
 *                 (SfxScaleNode, which also divides by each parent's scale)
 *                 and gauntworld.c ProcessItems's see-thru overlay.
 *   alpha         0x53            gauntworld.c ProcessItemWobjs reads it as a u8
 *                 and feeds 255 - alpha to MBTreeSetAlpha.
 *   flags         0x60            u32 bit tests in sfx.c (`& 8`, `|= 0x10`),
 *                 gauntworld.c (`& 0x200`, `|= 2`).
 *   ambient_add   0x6A            s16; sfx.c's local view called this
 *                 `frame` from its own use as an animation counter - the
 *                 offset, width and signedness agree, only the name is the
 *                 PDB's rather than that reading.
 *   parent        0x74            gauntworld.c and player.c both load it as
 *                 the saved reparent target; sfx.c walks it.
 *   child         0x78            gauntworld.c EnemyPickupItem region.
 *   next          0x7C            sfx.c's recursive sibling walk called this
 *                 `sibling`; same offset and width.
 *
 * Fields with no GameCube access in this tree keep their PDB name and type
 * because the record is fully described by the PDB and its 0x80 stride is
 * what every consumer above assumes; they are not independently GC-verified.
 * `data` is the PDB's `union __unnamed` (Id=3248, a union of pointers to
 * ROMOBJECT, polyheader, blitinst and PSYS) and is left as a plain pointer
 * here: this tree has no declaration for any of those pointees. */
typedef struct mbnode {
    /* 0x00 */ f32 mat[4][4];      /* [3][0..2] is the world translation    */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;    /* sfx.c reads this as an anim frame     */
    /* 0x6C */ u32 index;
    /* 0x70 */ void* data;         /* PDB union: obj/poly/blit/psys         */
    /* 0x74 */ struct mbnode* parent;
    /* 0x78 */ struct mbnode* child;
    /* 0x7C */ struct mbnode* next;
} mbnode;                          /* sizeof == 0x80 */

#ifdef __MWERKS__

#endif

#endif /* GAME_MBNODE_H */

/* ---- end game/mbnode.h ---- */

#ifndef offsetof
#define offsetof(type, member) ((u32)&(((type*)0)->member))
#endif

#define EFFECTS_POOL ((Effect*)&EffectInfo[248])

#define EFFECT_HEADER_OFFSET(kind, member) \
    ((kind) * sizeof(EffectHeader) + offsetof(EffectHeader, member))
/* per-element form that keeps EffectInfo+idx*240 as the CSE base so the
 * +0xBA0 pool offset folds into each store displacement (target shape) */
#define EFFECTS_POOL_AT(i) ((Effect*)((u8*)EffectInfo + (i) * 240 + 2976))
/* fully-flat scalar view: keeps every +0xBA0-based constant inside the store
 * displacement (no CSE of the +2976 term) */
#define FX_POOL_F32(i, off) (*(f32*)((u8*)EffectInfo + (i) * 240 + (off)))

/* Effect.atree is stored inline (0x48 bytes); root anode* is its first word */
#define ATREE_ROOT(e) ((e)->atree.root)

/* --- TU data --- */
extern Effect Effects[64];                     /* 0x80285BB8 */
extern EffectHeader EffectInfo[218];
extern s32 NumEffects;                         /* 0x80344BDC */
extern f32 gOneVector[4];                     /* 0x80127D10 */
extern f32 gIdentityMatrix[16];                   /* identity matrix */
extern f32 gFloorCollisionResult[16];                   /* floor-probe result matrix */
extern u32 gFrameTicks;                       /* frame delta */
extern s32 gChromeGoldTex;                       /* skinfx frame base A */
extern s32 gChromeSilverTex;                       /* skinfx frame base B */

/* --- MB / engine externs (fn_ names = symbols.txt identities) --- */
extern f32 NormalVector(f32* v);                                      /* normalize, ret len */
extern struct mbnode* gMBPreSceneRoot; /* fx scene root (flag 0x2000)     */
extern struct mbnode* gFxNodeRoot; /* fx scene root (flag 0x800)      */
extern struct mbnode* gSceneRoot; /* default fx scene root           */
extern s32 gLevelUpFx[4]; /* levelup fx type by player color (.data) */
extern s32 class_color[];  /* block-fx frame by player class  (.data) */
extern s32 fw_color[];   /* combo/magic FX definition page (.data) */
extern s32 gWallHitFx[5]; /* fx type by index (.data)               */
extern s32 gItemHitFx[];  /* fx type table A by index (.data)       */
extern s32 gItemHitFxAlt[];  /* fx type table B by index (.data)       */

/* item-archive buffers searched by InitCustomEffectSub (owned by items.c) */
extern void* sWeaponsBuf;   /* 0x80344970 */
extern void* sPowerupsBuf;  /* 0x8034496C */
extern void* sGoodWizObj;   /* 0x80344978 */
extern void* sItemFile1Buf; /* 0x80344974 */
extern s32 gBossRuneState;    /* in-world flag gating the boss rename    */
extern s32 gBossType;       /* current boss id (35 = STUMPL 'Q' skin)  */
extern s32 NumCustomEffects;    /* count of registered custom fx defs      */
extern s32 gEffectIdCounter;    /* running effect-id counter               */
extern s32 gBossRuneBeamEffect;    /* tracked live-fx slot A (cleared on del) */
extern s32 gBossRuneEffect;    /* tracked live-fx slot B (cleared on del) */
extern s32 sItemFile1Handle;

/* forward decls (GC address order puts users first) */

















/* 0x80091700 DmgFxAdd - dmgdebug node: COLCIR sphere or COLARC fan */
extern Effect Effects[64];








/* 0x80091B98 StartEnemyDeathFX -- body below the small clones (bigger). */

/* Shared guts of the Start*FX family and StartFXSub. Defined before all of
 * them so -inline auto folds it into each caller (the standalone copy is
 * deadstripped by mwld). The inlinee's param/retval webs are what give the
 * clones their target register coloring; open-coding the body compiles to
 * the identical opcode stream but rotates the nonvolatile colors. */
static inline s32 StartFXSubGuts_80094BE0(s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    EffectPage* page = (EffectPage*)EffectInfo;
    s32 idx = -1;
    EffectHeader* h;
    Effect* ef;
    struct mbnode** np;

    if (type < 0 || type >= MAXEFFECTTYPES) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    h = &page->info[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, time)) >= 0) {
        ef = (Effect*)((char*)page->fx + idx * sizeof(Effect));
        np = &ef->node;
        MBTreeSetZsortAdd(*np, h->zmod, 1);
        MBTreeSetAlpha(*np, h->alpha, 1);
        ef->type = (fx_type)type;
    }
    return idx;
}












#pragma opt_lifetimes off

#pragma opt_lifetimes reset



/* 0x80092DF4 StartMagicFX -- bodied below (older pass). */



extern s32 gCurWorldIdx;

#pragma opt_propagation off

#pragma opt_propagation reset


#pragma opt_propagation off

#pragma opt_propagation reset





extern f32 gZAxis[3];
extern f32 gNegZAxis[3];






#define FamiliarSpit ((struct atreeheader* *)FamiliarSpit)



























extern s32 sfx_alt_sounds;


extern s32 sfx_alt_sounds;
extern s32 gFxSoundToggle;












/* 0x80094BE0 ProcessEffects -- 0x2414 doc-only giant: per-frame walk of
 * Effects[0..NumEffects): motion integration (vel/pyrvel/weight/drag), floor
 * + wall collision (wall_sound), damage application (damage_enemy /
 * CritterDamage / grids), morphs (ChangeEffect), streaks (UpdateFXStreak),
 * skinfx, child/parent bookkeeping, item spawning (PlaceItem), boss hooks. */

extern s32 gGameBusy;
extern s32 gGameplayPauseTimer;
extern f32 gClockFrameStep;
extern f32 gWorldFloorMinY;
extern void GetWorldMat(struct mbnode* node, f32* matrix, f32* offset);
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern void PitchMat3(f32* matrix, f32 angle);
extern void RollMat3(f32* matrix, f32 angle);
extern void UnparentMatrix(struct mbnode* node, f32* matrix);
extern f32 NormalVector2D(f32* vector);
extern s32 AnimateATree(void* tree, s32 sequence, s32 transition);
extern s32 damage_player(s32 player, f32 damage, s32 c, u32 damagetype,
                         f32* dir);
extern s32 damage_enemy();
extern s32 CritterDamage();
extern void CritterDamagedPlayer(f32 damage, s32 player, s32 owner);
extern void PlayerDamagedEnemy();
extern void StartEnemyGrid(f32* pos, f32 radius);
extern s32 NextGridEnemy(void);
extern void StartItemGrid(f32* pos, f32 radius);
extern s32 NextGridItem(void);
struct Critter;
extern void CritterCollideStart(f32 *pt, f32 rad, struct Critter *skip);
extern void* CritterExpCollide();
extern void* CritterMoveNodeCol();
extern void* MissileCollidePlayer(f32 radius, f32* oldpos, f32* newpos,
                                  f32* hitpos);
extern s32 MissileCollideEnemy();
extern s32 ItemLineCollide(f32 radius, f32* from, f32* to,
                       f32* limitPosition, s32 stopAtFirst);
extern void* WeaponWallCollide(f32 radius, f32* oldpos, f32* newpos,
                               f32* hitpos);
extern u32 WorldObjGetAllFlags(void* object);
extern void WorldObjectExplode(void* object, f32* hitpos);
extern f32 FloorPos(f32 fallback, f32 radius, f32* position, s32 mode);
extern void ReflectVector(f32* vector, f32* normal, f32* out);
extern void BossGenerateEnemy(f32* matrix);
extern struct item* PlaceItem(s32 type, s32 subtype, char* name, f32* matrix);
extern void AddItemSub(struct item* item);
extern void AudioSplash(f32* pos);
extern void AudioWeaponReflect();
extern s32 MBPosLightNew(f32* pos, f32* color, f32 radius, f32 intensity);
extern f32 ItemCollSub();
extern void HealItem();
extern f32 DamageItem();
extern void* WeaponItemCollide();
extern void PlayerDamagedItem();
extern void CritterSetFxHitTime();
extern s32 RandInt(s32 limit);
extern void* MBPsysFirework(s32 a, struct mbnode* node, s32 count, s32 m0,
                            s32 m1, s32 m2, f32 rate, f32 power, f32 sc0,
                            f32 sc1, f32 sc2);
extern void DmgFxAdd(s32 idx);
extern void* MBOX_FindObject(char* name);
extern void MBSetObject(struct mbnode* node, void* object);
extern void AudioLegendItem(s32 mode, f32* position);
extern u8 gEnemies[];
extern int NumCritterInsts;
extern f32 gGameTime;
extern f32 sfx_lightradmul;
extern f32 sfx_lightattn;
extern u8 gWallCollisionResult[];
extern u8 gFloorCollisionInfo[];
struct fxcolinfo {
    /* 0x00 */ u8 _00[0x44];
    /* 0x44 */ u32 obj; /* FloorCollisionResult.obj */
};
extern struct fxworldinfo gWorldInfo;
extern struct fxitem* sItems;



/* header-passed clone of StartFXSubGuts_80094BE0 for the constant-type (FX_LEGEND1) call */
static inline s32 StartFXSubGutsH(EffectHeader* h, s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    EffectPage* page = (EffectPage*)EffectInfo;
    s32 idx = -1;
    Effect* ef;
    struct mbnode** np;

    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, time)) >= 0) {
        ef = (Effect*)((char*)page->fx + idx * sizeof(Effect));
        np = &ef->node;
        MBTreeSetZsortAdd(*np, h->zmod, 1);
        MBTreeSetAlpha(*np, h->alpha, 1);
        ef->type = (fx_type)type;
    }
    return idx;
}

static inline f32 fabsf_pe(f32 x) { *(u32*)&x &= 0x7fffffff; return x; }
void ProcessEffects(void)
{
    f32* m;
    f32* camz;
    f32* wn;
    EffectHeader* info90;
    s32 i;
    f32 mat[16];
    f32 targetmat[16];
    f32 oldpos[3];
    f32 pos[3];
    f32 delta[3];
    f32 dir[3];
    f32 unused0;
    f32 hitpos[3];
    f32 unused1[2];
    f32 bosspos[3];
    f32 unused2[3];
    f32 radius;
    f32 remaining;
    f32 fade;
    f32 collisionDamage;

    if ((gGameBusy | gGameplayPauseTimer) != 0) {
        return;
    }

    camz = gCameras[0].mat[2];
    info90 = &EffectInfo[FX_LEGEND1];
    wn = (f32*)(gWallCollisionResult + 16);
    for (i = 0; i < NumEffects; i++) {
        Effect* e;
        s32 moved;
        s32 hit;
        s32 mode;
        s32 j;
        s32 fi = i;
        s32 collision;
        s32 oldHitCount;
        s32 passThrough;
        s32 owner;
        s32 ow;
        struct fxplayer* ownerPlayer;
        f32 ageRadius;
        f32 damageScale;

        e = &Effects[i];
        if (Effects[i].endtime <= 0.0 || e->node == NULL) {
            continue;
        }

        collision = 0;
        hit = 0;
        moved = 0;
        mode = 0;
        GetWorldMat(e->node, mat, NULL);
        oldpos[0] = mat[12];
        oldpos[1] = mat[13];
        oldpos[2] = mat[14];

        if ((e->flags & 0x40000000) && e->targetnode != NULL) {
            GetWorldMat(e->targetnode, targetmat, NULL);
            delta[0] = targetmat[12] - mat[12];
            delta[1] = targetmat[13] - mat[13];
            delta[2] = targetmat[14] - mat[14];
            NormalVector(delta);
            e->vel[0] = delta[0] * e->weight;
            e->vel[1] = delta[1] * e->weight;
            e->vel[2] = delta[2] * e->weight;
            pos[0] = oldpos[0] + e->vel[0] * gClockFrameStep;
            pos[1] = oldpos[1] + e->vel[1] * gClockFrameStep;
            pos[2] = oldpos[2] + e->vel[2] * gClockFrameStep;
            moved = 1;
        } else if (!((e->flags & 0x4000) && (e->flags & 0x8000))) {
            if (e->vel[0] || e->vel[1] || e->vel[2]) {
                pos[0] = oldpos[0] + e->vel[0] * gClockFrameStep;
                pos[1] = oldpos[1] + e->vel[1] * gClockFrameStep;
                pos[2] = oldpos[2] + e->vel[2] * gClockFrameStep;
                moved = 1;
            } else {
                pos[0] = oldpos[0];
                pos[1] = oldpos[1];
                pos[2] = oldpos[2];
            }
            e->vel[0] -= e->dragx * gClockFrameStep;
            e->vel[1] -= e->weight * gClockFrameStep;
            e->vel[2] -= e->dragz * gClockFrameStep;
        } else {
            pos[0] = oldpos[0];
            pos[1] = oldpos[1];
            pos[2] = oldpos[2];
        }

        if (moved && pos[1] + 2.0 * e->colrad < gWorldFloorMinY - 25.0) {
            e->type = FX_NONE;
            DeleteEffect(i, 1);
            continue;
        }

        if (e->flags & 0x20000) {
            CreateDirMatrix(mat, e->vel, camz);
            moved = 1;
        } else {
            if (e->pyrvel[0]) {
                PitchMat3(mat, -e->pyrvel[0] * gClockFrameStep);
                moved = 1;
            }
            if (e->pyrvel[1]) {
                YawMat3((struct mbnode*)mat, e->pyrvel[1] * gClockFrameStep);
                moved = 1;
            }
            if (e->pyrvel[2]) {
                RollMat3(mat, e->pyrvel[2] * gClockFrameStep);
                moved = 1;
            }
        }

        remaining = e->endtime - gClockTime;
        {
            f32 lightScale;
            struct fxatreeheader* hdr;

            if (e->flags & 0x20) {
                if (e->flags & 0x10) {
                    mode = 2;
                    ageRadius = (f32)(1.0 < remaining ? 1.0 : (f64)remaining);
                } else {
                    mode = 1;
                    ageRadius = (f32)(remaining + 0.066667);
                }
            } else if (e->webtime > 0.0f) {
                mode = 4;
                ageRadius = 0.0f;
            } else {
                mode = 0;
                ageRadius = 0.25f;
            }

            passThrough = e->damagetype & DMG_SUPER;
            if (e->fxhit > 0 &&
                (hdr = (struct fxatreeheader*)EffectInfo[e->fxhit].atree) != NULL &&
                !(e->flags & 0x20) && !passThrough) {
                f32 fframes = hdr->seq->numframes;
                f32 mframes = hdr->seq->numframes;
                if (fframes > 0.0) {
                    ageRadius = (f32)(0.0333333333 * mframes);
                }
            }

            if (e->flags & 0x800000) {
                fade = 0.0f;
            } else if (passThrough) {
                fade = (f32)(3.0 + ageRadius);
            } else if ((e->flags & 0x20) && ageRadius < 1.0) {
                fade = 1.0f;
            } else if (ageRadius < 0.2) {
                fade = 0.2f;
            } else {
                fade = ageRadius;
            }

            if (mode == 2 || mode == 4) {
                lightScale = 1.0f;
                radius = e->damageradius;
                damageScale = 1.0f;
            } else if (mode != 0) {
                f32 damageTime = e->maxtime - e->damagedelay;
                f32 phase;

                if (remaining > damageTime) {
                    phase = 0.0f;
                } else if (damageTime <= 0.0333333333) {
                    phase = 1.0f;
                } else {
                    phase = remaining / damageTime;
                }
                if (phase > 0.33) {
                    radius =
                        (f32)(e->damageradius *
                              (0.33 + (1.0 - phase)));
                    damageScale =
                        (f32)(1.5 * (phase - 0.33));
                } else {
                    radius = 0.0f;
                    damageScale = 0.0f;
                }

                if (damageTime <= 0.0333333333) {
                    lightScale = 1.0f;
                } else if (remaining < damageTime) {
                    f32 phaseIn = (f32)(1.0 - remaining / damageTime);
                    if (phaseIn < 0.5) {
                        lightScale = 2.0f * phaseIn;
                    } else {
                        lightScale =
                            (f32)(2.0 * (1.0 - phaseIn));
                    }
                } else {
                    lightScale = 0.0f;
                }
            } else {
                lightScale = 1.0f;
                radius = e->colrad;
                damageScale = 1.0f;
            }
            collisionDamage = e->damage * damageScale;

            if (e->lightrad > 0.0f) {
                hitpos[0] = pos[0];
                hitpos[1] = pos[1];
                hitpos[2] = pos[2];
                hitpos[1] += 1.0;
                MBPosLightNew(hitpos, e->lightcolor,
                            lightScale * (e->lightrad * sfx_lightradmul),
                            sfx_lightattn);
            }
        }
        if (e->dmgdebug != NULL && (e->flags & 0x20)) {
            f32 scale = (f32)(0.01 * radius);
            f32 mid = e->mindp <= -1.0 ? scale : 0.5 * scale;
            ((Effect*)(void*)e)->dmgdebug->scale[0] = scale;
            e->dmgdebug->scale[1] = mid;
            e->dmgdebug->scale[2] = scale;
        }
        if (e->fxfade > 0.0 && e->fxhit <= 0 && remaining < e->fxfade) {
            MBTreeSetAlpha(
                e->node,
                (s32)(255.0 * (f32)(1.0 - remaining / e->fxfade)), 1);
        }
        if (e->flags & 0x08410000) {
            MBTreeClearFlags(e->node, 8, 0);
        }
        if (e->flags & 0x08000000) {
            f32 elapsed = e->maxtime - remaining;
            if (elapsed < 1.0 / e->maxtime) {
                f32 scale = 0.99 * elapsed * e->maxtime + 0.01;
                MBTreeSetFlags(e->node, 8, 0);
                e->node->scale[0] = scale;
                e->node->scale[1] = scale;
                e->node->scale[2] = scale;
            }
        } else if (e->flags & 0x10000) {
            f32 elapsed = e->maxtime - remaining;
            if (elapsed < 0.1) {
                f32 scale = 5.0 * elapsed + 0.5;
                MBTreeSetFlags(e->node, 8, 0);
                e->node->scale[0] = scale;
                e->node->scale[1] = scale;
                e->node->scale[2] = scale;
            }
        }
        if ((e->flags & 0x400000) && e->fxhit == 0 && remaining < 0.2) {
            f32 scale = 5.0 * remaining + 0.001;
            MBTreeSetFlags(e->node, 8, 0);
            e->node->scale[0] = scale;
            e->node->scale[1] = scale;
            e->node->scale[2] = scale;
        }
        if (e->streak != NULL) {
            UpdateFXStreak((struct StreakUpdateEffect *)e, (f32 *)pos);
        }

        dir[0] = mat[8];
        dir[1] = mat[9];
        dir[2] = mat[10];
        NormalVector2D(dir);
        owner = ow = e->owner;
        if (ow < 0 || owner > 4) {
            owner = 0;
            ownerPlayer = NULL;
        } else {
            ownerPlayer =
                (struct fxplayer*)(gPlayers + (owner - 1) * 13148);
        }
        oldHitCount = e->hitcount;

        /* Direct player hits.  Expanding effects scan every active player;
         * point effects use the separate swept-missile state machine. */
        if (e->flags & 1) {
            if (mode != 0) {
                if (radius > 0.0 && !(e->flags & 0x200)) {
                    s32 damagetype = e->damagetype;

                    if (collisionDamage < 5.0f) {
                        damagetype &= ~0x170;
                        damagetype |= DMG_NOHITFX;
                    }
                    for (j = 0; j < 4; j++) {
                        struct fxplayer* player =
                            (struct fxplayer*)(gPlayers + j * 13148);
                        f32* ppos;
                        f32 dist;
                        f32 mindp;
                        f32 sumr;
                        f32 dp;

                        if (player->state != 1 ||
                            gGameTime < player->fxhittime ||
                            player->index == e->owner - 1) {
                            continue;
                        }
                        ppos = player->effectpos;
                        delta[0] = ppos[0] - pos[0];
                        delta[1] = ppos[1] - pos[1];
                        delta[2] = ppos[2] - pos[2];
                        if (fabsf_pe(delta[1]) > player->halfheight + radius) {
                            continue;
                        }
                        dist = NormalVector2D(delta);
                        sumr = radius + player->radius;
                        if (dist > sumr) {
                            continue;
                        }
                        if (dist > 10.0 &&
                            ItemLineCollide(0.1f, pos, ppos, ppos, 1) >= 0) {
                            continue;
                        }
                        if (e->mindp > -1.0) {
                            mindp = e->mindp;
                            dp = delta[0] * dir[0] + delta[2] * dir[2];
                            if (dist < 0.3 * sumr) {
                                mindp *= 0.85;
                            }
                            if (dp < mindp) {
                                continue;
                            }
                        }
                        delta[0] = 0.25 * delta[0];
                        delta[1] = 0.0f;
                        delta[2] = 0.25 * delta[2];
                        damage_player(player->index, collisionDamage, 1,
                                      damagetype, delta);
                        if (e->owner >= 4096) {
                            CritterDamagedPlayer(collisionDamage, player->index,
                                               e->owner & 0xfff);
                        }
                        if (e->damagetype & 0x800) {
                            player->fxhittime = gGameTime + 0.5;
                        } else if (collisionDamage > 2.0f) {
                            player->fxhittime = gGameTime + ageRadius;
                        }
                    }
                }
            } else {
                struct fxplayer* player;
                f32 r = radius;

                if (e->flags & 0x200) {
                    r = 0.01f;
                }
                player = (struct fxplayer*)MissileCollidePlayer(r, oldpos, pos, hitpos);
                if (player != NULL && player->index != e->owner - 1) {
                    if ((e->flags & 0x200) == 0) {
                        if (player->shield_flags & 0x01020000) {
                            AudioWeaponReflect(0, hitpos);
                            e->flags |= 8;
                            moved = 1;
                            e->flags &= ~0xc00;
                            e->vel[0] = -1.0 * e->vel[0];
                            e->vel[1] = -1.0 * e->vel[1];
                            e->vel[2] = -1.0 * e->vel[2];
                            pos[0] += e->vel[0] * gClockFrameStep;
                            pos[1] += e->vel[1] * gClockFrameStep;
                            pos[2] += e->vel[2] * gClockFrameStep;
                            if (e->flags & 0x20000) {
                                CreateDirMatrix(mat, e->vel,
                                                camz);
                                moved = 1;
                            }
                            if (e->endtime > gClockTime + 10.0) {
                                e->endtime = gClockTime + 10.0;
                            } else {
                                e->endtime -= 1.0;
                            }
                            if (e->damage > 15.0f) {
                                e->damage = 15.0f;
                            }
                        } else {
                            s32 playerHit;

                            delta[0] = e->vel[0];
                            delta[1] = e->vel[1];
                            delta[2] = e->vel[2];
                            NormalVector(delta);
                            if (gGameTime >= player->fxhittime) {
                                if (e->flags & 0x2000) {
                                    playerHit = damage_player(
                                        player->index, 0.0f, 0,
                                        e->damagetype | DMG_STUN, delta);
                                } else {
                                    playerHit = damage_player(
                                        player->index, collisionDamage, 1,
                                        e->damagetype, delta);
                                }
                                if (e->owner >= 4096) {
                                    CritterDamagedPlayer(
                                        collisionDamage, player->index,
                                        e->owner & 0xfff);
                                }
                                if (collisionDamage > 2.0f) {
                                    if (ownerPlayer != NULL &&
                                        passThrough != 0 &&
                                        ageRadius < 1.0) {
                                        ageRadius = 1.0f;
                                    }
                                    player->fxhittime =
                                        gGameTime + ageRadius;
                                }
                            } else {
                                playerHit = 0;
                            }
                            if (passThrough != 0) {
                                if ((e->damagetype & DMG_REFLECT) &&
                                    e->fxhit >= 0 &&
                                    collisionDamage > 2.0f) {
                                    s32 impact = StartFXSubGuts_80094BE0(
                                        e->fxhit, player->col_pos, 0,
                                        0x880, 0.0f);

                                    if (e->flags & 0x00300000) {
                                        f32 colrad = Effects[impact].colrad;
                                        f32* impactMat =
                                            (f32*)Effects[impact].node;

                                        if (FloorCollide(
                                                impactMat + 12, NULL, 1, 0,
                                                1.0 + colrad,
                                                5.0 + colrad,
                                                -10.0f)) {
                                            CopyMat4(gFloorCollisionResult,
                                                     impactMat);
                                            impactMat[13] += 0.1;
                                        } else {
                                            CopyMat3(gIdentityMatrix,
                                                     impactMat);
                                        }
                                    }
                                    e->damagetype &= ~DMG_SUPER;
                                }
                            } else {
                                pos[0] = hitpos[0];
                                pos[1] = hitpos[1];
                                pos[2] = hitpos[2];
                                moved = 1;
                            }
                            hit = playerHit != 0 ? 3 : 2;
                        }
                    } else if (e->maxtime - remaining > 0.1) {
                        hit = -1;
                    }
                } else if (player != NULL && e->maxtime - remaining > 0.2) {
                    hit = -1;
                }
                if (passThrough != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 8)) {
            s32 enemyIndex;
            if (mode != 0) {
                if (radius > 0.0 && !(e->flags & 0x400)) {
                StartItemGrid(pos, radius);
                while ((enemyIndex = NextGridItem()) >= 0) {
                    struct fxenemy* enemy =
                        (struct fxenemy*)(gEnemies + enemyIndex * 916);
                    f32 enemyDist;
                    f32 enemyMindp;
                    f32 enemyDp;
                    s32 enemyState;
                    s32 damage;

                    if (enemy->state != 1 && enemy->state != 6) {
                        continue;
                    }
                    if (enemy->state == 6 && (e->flags & 0x100)) {
                        continue;
                    }
                    if (!(e->flags & 0x01000000) &&
                        gGameTime < enemy->fxhittime[owner]) {
                        continue;
                    }
                    delta[0] = enemy->pos[0] - pos[0];
                    delta[1] = enemy->pos[1] - pos[1];
                    delta[2] = enemy->pos[2] - pos[2];
                    enemyDist = NormalVector2D(delta);
                    if (enemyDist > radius + enemy->radius) {
                        continue;
                    }
                    if (e->mindp > -1.0) {
                        enemyMindp = e->mindp;
                        enemyDp = delta[0] * dir[0] + delta[2] * dir[2];
                        if (enemyDist < 0.2 * (radius + enemy->radius)) {
                            enemyMindp *= 0.85;
                        }
                        if (enemyDp < enemyMindp) {
                            continue;
                        }
                    }
                    e->hitcount++;
                    enemyState = enemy->state;
                    if (enemy->health <= 0.0) {
                        enemyState = 0;
                    }
                    damage = damage_enemy(
                        enemy, owner - 1, e->damagetype, 0, delta,
                        collisionDamage, 2);
                    if (damage >= 0) {
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            enemy->fxhittime[owner] =
                                gGameTime + fade;
                        }
                        enemy->fxhitidx = i;
                        if (owner > 0) {
                            PlayerDamagedEnemy(
                                ownerPlayer, enemy,
                                enemyState, damage, 0);
                        }
                        if (Effects[i].fxhit >= 0) {
                            StartFXSubGuts_80094BE0(Effects[i].fxhit, enemy->effectpos, 0,
                                           0x880, 0.0f);
                        }
                    }
                }
                }
            } else {
                s32 noHit = (e->flags & 0x01000000) ? 0 : 1;
                s32 start = 0;
                do {
                    s32 damage;
                    s32 enemyState;
                    struct fxenemy* enemy;

                    enemyIndex = MissileCollideEnemy(
                        radius, oldpos, pos, hitpos, owner, noHit, start);
                    if (enemyIndex < 0) {
                        break;
                    }
                    enemy = (struct fxenemy*)(gEnemies + enemyIndex * 916);
                    if (!(e->flags & 0x400)) {
                        delta[0] = e->vel[0];
                        delta[1] = e->vel[1];
                        delta[2] = e->vel[2];
                        e->hitcount++;
                        NormalVector(delta);
                        enemyState = enemy->state;
                        if (enemy->health <= 0.0) {
                            enemyState = 0;
                        }
                        damage = damage_enemy(
                            enemy, owner - 1, e->damagetype, hitpos, delta,
                            collisionDamage, 2);
                        if (damage >= 0) {
                            if (collisionDamage > 2.0f &&
                                !(e->flags & 0x00800000)) {
                                enemy->fxhittime[owner] =
                                    gGameTime + fade;
                                e->flags &= ~0x01000000;
                            }
                            if (owner > 0) {
                                PlayerDamagedEnemy(
                                    ownerPlayer, enemy,
                                    enemyState, damage, 0);
                            }
                            hit = damage != 0 ? 3 : 2;
                        } else {
                            hit = 2;
                        }
                        if (passThrough == 0) {
                            pos[0] = hitpos[0];
                            pos[1] = hitpos[1];
                            pos[2] = hitpos[2];
                            moved = 1;
                        }
                    } else {
                        if (e->maxtime - remaining > 0.0667) {
                            hit = -1;
                        }
                    }
                    if (passThrough == 0) {
                        break;
                    }
                    start = enemyIndex + 1;
                } while (1);
                if (passThrough != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 8) && NumCritterInsts != 0) {
            struct fxcritter* critter;
            if (mode != 0) {
                if (radius > 0.0 && !(e->flags & 0x400)) {
                CritterCollideStart(pos, radius, 0);
                for (;;) {
                    s32 damage;

                    critter = CritterExpCollide(
                        pos, dir, delta, radius, e->mindp, fade,
                        e->id);
                    if (critter == NULL) {
                        break;
                    }
                    CritterSetFxHitTime(critter, e->id, fade);
                    if (critter->header->desc->type == 4 &&
                        (e->flags & 0x800)) {
                        continue;
                    }
                    e->hitcount++;
                    damage = CritterDamage(
                        critter, owner - 1, e->damagetype, 0, delta,
                        collisionDamage, 2);
                    if (damage >= 0 && e->fxhit >= 0) {
                        StartFXSubGuts_80094BE0(e->fxhit, critter->effectpos, 0,
                                       0x880, 0.0f);
                    }
                }
                }
            } else {
                CritterCollideStart(pos, radius, 0);
                critter = CritterMoveNodeCol(radius, fade, oldpos, pos,
                                             hitpos, e->id, 0);
                if (critter != NULL) {
                    CritterSetFxHitTime(critter, e->id, fade);
                    if (critter->header->desc->type == 4) {
                        passThrough = 0;
                    }
                    if (!(e->flags & 0x400) &&
                        !(critter->header->desc->type == 4 &&
                          (e->flags & 0x800))) {
                        s32 damage;

                        delta[0] = e->vel[0];
                        delta[1] = e->vel[1];
                        delta[2] = e->vel[2];
                        e->hitcount++;
                        NormalVector(delta);
                        damage = CritterDamage(
                            critter, owner - 1, e->damagetype, hitpos,
                            delta, collisionDamage, 2);
                        if (damage >= 0) {
                            hit = damage != 0 ? 3 : 2;
                        } else {
                            hit = 2;
                        }
                        if (passThrough == 0) {
                            pos[0] = hitpos[0];
                            pos[1] = hitpos[1];
                            pos[2] = hitpos[2];
                            moved = 1;
                        }

                        if ((u32)(gBossRuneState - 2) <= 1) {
                            switch (gBossType) {
                            case 34:
                                critter->boss_texture = MBOX_FindTexture_Sub(
                                    "SEETHROUGH", 0, sItemFile1Handle,
                                    sItemFile1Handle, 1);
                                critter->boss_timer_a = 1200;
                                gBossRuneState = 4;
                                break;
                            case 36:
                            {
                                s32 effect;

                                critter->boss_timer_b = 1800;
                                bosspos[0] = 0.0f;
                                bosspos[1] = 6.0f;
                                bosspos[2] = 0.0f;
                                effect = StartFXSubGutsH(info90, FX_LEGEND1, bosspos,
                                                        0, 0x400880, 28.0f);
                                SfxSetParent(effect, (s32)critter->node);
                                gBossRuneBeamEffect = effect;
                                gBossRuneState = 4;
                                break;
                            }
                            case 38:
                                MBSetObject(
                                    critter->object->node,
                                    MBOX_FindObject("PBOSSQEYEBALL"));
                                critter->boss_timer_b = 18000;
                                break;
                            }
                            AudioLegendItem(3, pos);
                            if (hit < 2) {
                                hit = 2;
                            }
                        }
                        if (gBossRuneState == 5 && gBossType == 35) {
                            gBossRuneState = 6;
                        }
                    } else {
                        if (e->maxtime - remaining > 0.0667) {
                            hit = -1;
                        }
                    }
                }
                if (passThrough != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 2)) {
            struct fxitem* item;
            if (mode != 0) {
                f32 itemRadius = radius;
                s32 itemIndex;

                if (e->damagetype & DMG_EXPLODE) {
                    itemRadius -= 1.5;
                    if (itemRadius < 0.0f) {
                        itemRadius = 0.0f;
                    }
                }
                if (itemRadius > 0.0) {
                    StartEnemyGrid(pos, itemRadius);
                    ownerPlayer =
                        (struct fxplayer*)(gPlayers + (owner - 1) * 13148);
                    while ((itemIndex = NextGridEnemy()) >= 0) {
                        f32 itemDist;
                        f32 itemHit;
                        f32 itemMindp;
                        f32 itemDp;
                        s32 skip;
                        s32 special;
                        s32 noDmg;

                        item = &sItems[itemIndex];
                        special = 0;
                        if (item->def->type == 2) {
                            s32 dt = item->data_type;
                            if (dt >= 0 &&
                                gWorldInfo.itemdefs[dt].type == 4) {
                                special = 1;
                            }
                        }
                        if (special == 0) {
                            skip = SfxSkipItem_80096FF4(
                                (u8 *)item, e->flags, (u32)e->damagetype);
                            if (skip == 1) {
                                continue;
                            }
                        } else {
                            skip = 0;
                        }
                        if (!(e->flags & DMG_NOHITFX) &&
                            gGameTime < item->fxhittime) {
                            continue;
                        }

                        delta[0] = item->pos[0] - pos[0];
                        delta[1] = item->pos[1] - pos[1];
                        delta[2] = item->pos[2] - pos[2];
                        itemDist = NormalVector2D(delta);
                        if (itemDist > itemRadius + item->def->radius) {
                            continue;
                        }
                        if (e->mindp > -1.0) {
                            itemMindp = e->mindp;
                            itemDp = delta[0] * dir[0] + delta[2] * dir[2];
                            if (itemDist <
                                0.2 * (itemRadius + item->def->radius)) {
                                itemMindp *= 0.85;
                            }
                            if (itemDp < itemMindp) {
                                continue;
                            }
                        }
                        if (!(ItemCollSub(item, oldpos, pos, hitpos,
                                          itemRadius, itemRadius) >= 0.0)) {
                            continue;
                        }
                        if ((e->damagetype & DMG_HEAL) && owner > 0) {
                            HealItem(item, ownerPlayer, damageScale);
                        }
                        if (skip != 0) {
                            continue;
                        }
                        e->hitcount++;
                        itemHit = DamageItem(item, collisionDamage,
                                             (u32)e->damagetype,
                                             owner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && owner > 0) {
                            PlayerDamagedItem(ownerPlayer, item, noDmg);
                        }
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            item->fxhittime =
                                gGameTime + ageRadius;
                        }
                    }
                }
            } else {
                item = (struct fxitem*)WeaponItemCollide(
                    radius, oldpos, pos, hitpos, 1, owner - 1);
                if (item != NULL) {
                    s32 skip = SfxSkipItem_80096FF4(
                        (u8 *)item, e->flags, (u32)e->damagetype);
                    if (e->damagetype & DMG_POISONGAS) {
                        skip = 1;
                    }
                    if (skip == 0) {
                        f32 itemHit;
                        s32 noDmg;

                        if (passThrough == 0) {
                            pos[0] = hitpos[0];
                            pos[1] = hitpos[1];
                            pos[2] = hitpos[2];
                            moved = 1;
                        }
                        e->hitcount++;
                        itemHit = DamageItem(item, collisionDamage,
                                             (u32)e->damagetype,
                                             owner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && owner > 0) {
                            PlayerDamagedItem(
                                gPlayers + (owner - 1) * 13148, item,
                                noDmg);
                        }
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            item->fxhittime =
                                gGameTime + ageRadius;
                        }
                        hit = itemHit < -1.0 ? -1
                              : itemHit < 0.0 ? 1
                              : noDmg ? 3 : 2;
                    } else {
                        hit = 1;
                    }
                    if (passThrough != 0) {
                        if (item->def->type == 10 &&
                            item->data_type == 41 && item->health > 0) {
                            e->fxhit = -1;
                        } else {
                            hit = 0;
                        }
                    }
                }
            }
        }

        if (hit == 0 && (e->flags & 4)) {
            void* wall = WeaponWallCollide(0.5 * radius, oldpos, pos,
                                           hitpos);
            if (wall != NULL) {
                u32 wallFlags = WorldObjGetAllFlags(wall);

                if (((struct fxcolinfo*)gFloorCollisionInfo)->obj != 0) {
                    collision = 1;
                }
                pos[0] = hitpos[0];
                pos[1] = hitpos[1];
                pos[2] = hitpos[2];
                moved = 1;
                if (((struct fxworldobj*)wall)->flags & 4) {
                    pos[1] += 2.0;
                }
                if ((wallFlags & 0xF0000) == 0x40000 ||
                    (wallFlags & 0xF0000) == 0x50000) {
                    WorldObjectExplode(wall, hitpos);
                }
                if (e->damagetype & DMG_REFLECT) {
                    if (e->wall_sound != 0 && owner > 0) {
                        AudioWeaponReflect(0, hitpos);
                    }
                    ReflectVector(e->vel, wn,
                                  e->vel);
                    if (e->vel[1] > 0.0) {
                        e->vel[1] *= 0.4;
                    }
                    if (e->flags & 0x20000) {
                        CreateDirMatrix(mat, e->vel, camz);
                        moved = 1;
                    }
                    if (e->endtime > gClockTime + 10.0) {
                        e->endtime = gClockTime + 10.0;
                    } else {
                        e->endtime -= 1.0;
                    }
                } else {
                    hit = 1;
                }
            }
        }

        if (hit == 0 && (e->flags & 0x40) && e->vel[1] < 0.1) {
            f32 floor = 0.1 + FloorPos(gWorldFloorMinY, radius, pos, 0);
            if (pos[1] - floor < 0.1) {
                e->vel[0] = 0.0f;
                moved = 1;
                e->vel[1] = 0.0f;
                e->vel[2] = 0.0f;
                pos[1] = floor;
                e->weight = 0.0f;
            }
        }

        if (e->damageradius > 0.0 && !(e->flags & 0x4020) &&
            gClockTime >= e->endtime - 0.0667) {
            if (e->flags & 0x10000000) {
                s32 c0 = RandInt(6);
                s32 c1 = RandInt(6);
                s32 count = e->hitcount - (e->hitcount >> 2) +
                            RandInt(e->hitcount >> 1);
                struct mbnode* fireNode;
                (void)Random(0.5f);
                fireNode = MBNewNode(gFxNodeRoot, mat, 1);
                MBPsysFirework(0, fireNode, count, fw_color[c0],
                               fw_color[c1], 0xff000000, e->damageradius,
                               0.0f, 0.01f, 0.2f, 0.1f);
                hit = -2;
            } else {
                hit = 1;
            }
        }
        if (passThrough != 0 && (e->damagetype & DMG_TURBO) &&
            e->hitcount > oldHitCount) {
            e->damage *= 0.5;
            if (e->damage < 1.0) {
                e->damagetype &= ~DMG_SUPER;
            }
        }
        if (hit == -1 && e->fxhit > 0 && e->damageradius > 0.0f) {
            hit = 1;
        }
        if (e->minendtime > 0.0 && gClockTime < e->minendtime) {
            hit = 0;
        }

        if (hit < 0) {
            e->endtime = gClockTime;
            ((struct fxanim*)&e->atree.animinfo)->oneshot = 0;
        } else if (hit != 0) {
            s32 morph;
            if (collision != 0) {
                AudioSplash(hitpos);
            } else if (hit == 1) {
                if (e->wall_sound != 0) {
                    AudioEffect(e->wall_sound, hitpos);
                }
            } else if (e->hit_audio != 0) {
                AudioEffect(e->hit_audio, hitpos);
            }
            morph = e->fxhit;
            if (morph <= 0 && hit == 1) {
                morph = gWallHitFx[e->damagetype & 0xf];
                e->flags &= ~0xf;
            }
            if (morph > 0 && morph < MAXEFFECTTYPES) {
                u32 newflags = 0;
                if (e->damageradius > 0.0) {
                    newflags |= 0x880;
                }
                ChangeEffect(fi, morph, newflags);
                ZeroEffect(fi);
                GetWorldMat(e->node, mat, NULL);
                if (e->hitscale != 1.0) {
                    MBTreeSetFlags(e->node, 8, 0);
                    e->node->scale[0] = e->hitscale;
                    e->node->scale[1] = e->hitscale;
                    e->node->scale[2] = e->hitscale;
                }
                if ((e->damagetype & DMG_STICKY) && e->webtime == 0.0) {
                    e->webtime = 20.0f;
                }
                if (e->webtime > 0.0) {
                    e->endtime = gClockTime + e->webtime;
                    e->maxtime = e->endtime - gClockTime;
                    ((struct fxanim*)&e->atree.animinfo)->oneshot = 0;
                    e->flags &= 0xfe7dfbf9;
                    e->flags |= 0x00100000;
                } else {
                    struct fxanim* ai = (struct fxanim*)&e->atree.animinfo;

                    e->endtime =
                        0.00111111 *
                            ((f32)ai->def->nframes * (f32)ai->def->rate) +
                        gClockTime;
                    e->maxtime = e->endtime - gClockTime;
                    ai->oneshot = 0;
                    if (e->damageradius > 0.0) {
                        e->flags &= 0xf67cfbfb;
                        if (!(e->damagetype & DMG_MAGIC)) {
                            e->flags &= ~2;
                        }
                        e->flags |= 0x28;
                        if (owner != 0) {
                            e->flags |= 1;
                        }
                        if (e->dmgdebug != NULL) {
                            MBRemoveNode(e->dmgdebug, 1);
                            DmgFxAdd(i);
                        }
                    } else {
                        e->flags &= ~0xf;
                    }
                }

                if ((e->flags & 0x300000) != 0) {
                    m = mat;
                    mat[12] = pos[0];
                    mat[13] = pos[1];
                    mat[14] = pos[2];
                    if (FloorCollide(m + 12, NULL, 1, 0, 1.0 + e->colrad,
                                     5.0 + e->colrad, -10.0f)) {
                        CopyMat4(gFloorCollisionResult, m);
                        mat[13] += 0.1;
                    } else {
                        CopyMat3(gIdentityMatrix, m);
                    }
                    pos[0] = mat[12];
                    pos[1] = mat[13];
                    pos[2] = mat[14];
                    moved = 1;
                }
                if (e->flags & 0x04000000) {
                    BossGenerateEnemy(mat);
                    e->flags &= ~0x04000000;
                    e->flags |= 0x400;
                }
            } else {
                e->endtime = gClockTime;
                ((struct fxanim*)&e->atree.animinfo)->oneshot = 0;
            }
        }

        if (gClockTime >= e->endtime - 0.03332 &&
            !(e->flags & 0x80000)) {
            s32 morph = e->fxmorph;
            if ((e->flags & 0x4000) && morph > 0 &&
                morph < MAXEFFECTTYPES) {
                ChangeEffect(i, morph, 0);
                if (e->morphtime > 0.0) {
                    e->endtime = gClockTime + e->morphtime;
                } else {
                    struct fxanim* ai = (struct fxanim*)&e->atree.animinfo;
                    e->endtime =
                        0.00111111 *
                            ((f32)ai->def->nframes * (f32)ai->def->rate) +
                        gClockTime;
                }
                e->maxtime = e->endtime - gClockTime;
                if (e->fxmorph2 > 0) {
                    e->fxmorph = e->fxmorph2;
                    e->fxmorph2 = 0;
                    e->morphtime = 0.0f;
                } else {
                    e->flags &= ~0x4000;
                    e->damageradius = 0.0f;
                }
                ((struct fxanim*)&e->atree.animinfo)->oneshot = 1;
            } else {
                struct fxitem* item;

                if (e->flags & 0x02000000) {
                    PlaceItem(3, 0, "BOSSGEN", mat);
                }
                if (e->flags & 0x04000000) {
                    BossGenerateEnemy(mat);
                }
                if ((item = (struct fxitem*)e->additem) != NULL) {
                    struct fxitem* spawned;
                    item->minoff = 0;
                    MBTreeClearFlags((spawned = item)->node, 2, 0);
                    if (item->def->type == 1) {
                        item->data_value = 10;
                    }
                    item->worldmat[12] = mat[12];
                    item->worldmat[13] = mat[13];
                    item->worldmat[14] = mat[14];
                    AddItemSub((struct item*)spawned);
                }
                DeleteEffect(i, 1);
                continue;
            }
        }

        if (ATREE_ROOT(e) != NULL) {
            AnimateATree(&e->atree, 0, 0);
        }
        if (moved) {
            mat[12] = pos[0];
            mat[13] = pos[1];
            mat[14] = pos[2];
            CopyMat4(mat, e->node);
            UnparentMatrix(e->node, (f32*)e->node->parent);
        }
    }
}





















/* 0x80097AA4 InitEffects -- doc-only 0xBAC giant: reads the fx def script,
 * resolves atree names (AtreeMatch/FindTexMod), fills EffectInfo[], stores
 * the skinfx frame bases (gDeathAltFx..gWhiteTex) and weapon/powerup buffers. */

extern struct mbnode* gMBSortObjNode;
extern u32 gWadAtreeHeaders[];
extern s32 etype_has_genfx[];
extern s32 etype_model_variant[];
extern s32 sGoodWizObjHack;
extern s32 sPowerupsHandle;
extern s32 sWeaponsHandle;
extern s32 gWhiteTex;
extern s32 gChromeSilverTex;
extern s32 gChromeGoldTex;
extern s32 gDeathLightFx;
extern s32 gSplashTex;
extern s32 gDeathGolemFx;
extern s32 gDeathAltFx;
#undef FamiliarSpit
#undef gPlayers
#pragma pop

/* ===== auto/text_80096FF4.c ===== */
#pragma push
/* Functions from 0x80096FF4 to 0x8009716C, found by decomp-toolkit. */
#include "common.h"

s32 SfxSkipItem_80096FF4(u8 *p, u32 a, u32 b) {
    u32 *info = *(u32 **)p;
    s32 r = 0;
    u32 type = info[0];
    s32 sub = info[1];

    switch (type) {
    case 3:
        if (a & 0x1000) {
            r = 1;
        }
        break;
    case 10:
        if (sub != 0x29 && (a & 0x1000)) {
            r = 1;
        }
        if (b & 0x200) {
            r = 1;
        }
        if (*(s8 *)(p + 0xCF) == -1 && !(b & 0x400)) {
            r = 1;
        }
        if (r != 0 && (b & 0x800000)) {
            r = 2;
        }
        break;
    case 2:
        if (sub == 0x2B && (a & 0x1000)) {
            r = 1;
        }
        if (*(s8 *)(p + 0xCF) == -1 && !(b & 0x600)) {
            r = 1;
        }
        break;
    case 1:
        if (a & 0x100) {
            if ((b & 0x800000) && (sub == 3 || sub == 1)) {
                r = 2;
            } else {
                r = 1;
            }
        }
        if (*(s8 *)(p + 0xCF) == -1 && !(b & 0x600)) {
            r = 1;
        }
        break;
    case 8:
        if (b & 0x800000) {
            r = 2;
        } else {
            r = 1;
        }
        break;
    case 4:
        if (*(s16 *)(p + 0xC4) & 1) {
            r = 1;
            break;
        }
        if (b & 0x200) {
            break;
        }
    default:
        if (a & 0x100) {
            r = 1;
        }
        if (*(s8 *)(p + 0xCF) == -1 && !(b & 0x600)) {
            r = 1;
        }
        break;
    }
    return r;
}
#pragma pop

/* ===== auto/text_8009716C.c ===== */
#pragma push
typedef struct StreakUpdateEffect {
    u8 pad0[0x68];
    f32 endtime;
    f32 maxtime;
    u8 pad70[0x10];
    f32 vel[3];
    u8 pad8C[0x48];
    void *streak;
    f32 streakfwdmul;
    f32 streakscale;
} StreakUpdateEffect;

static inline void scaleAdd_8009716C(f32 *out, f32 *v, f32 s, f32 *base) {
    out[0] = v[0] * s + base[0];
    out[1] = v[1] * s + base[1];
    out[2] = v[2] * s + base[2];
}

#pragma exceptions on

f32 NormalVector(f32 *v);
#pragma optimize_for_size on
void UpdateFXStreak(struct StreakUpdateEffect *obj, f32 *off) {
    f32 pts[4][3];
    f32 dir[3];
    f32 c[3];
    f32 f[3];
    f32 b[3];
    f32 fwd;
    f32 side;
    f32 back;
    f32 t;
    f32 max;
    f32 len;
    f64 h;

    fwd = 0.8 * obj->streakscale;
    max = 15 * 0.0333333333 * obj->streakscale;
    side = 0.1 * obj->streakscale;
    t = obj->maxtime - (obj->endtime - gClockTime);
    back = t;
    if (t > max) {
        back = max;
    }
    dir[0] = obj->vel[0];
    dir[1] = obj->vel[1];
    dir[2] = obj->vel[2];
    NormalVector(dir);
    c[0] = dir[1] * gCameras[0].mat[2][2] - dir[2] * gCameras[0].mat[2][1];
    c[1] = dir[2] * gCameras[0].mat[2][0] - dir[0] * gCameras[0].mat[2][2];
    c[2] = dir[0] * gCameras[0].mat[2][1] - dir[1] * gCameras[0].mat[2][0];
    len = NormalVector(c);
    if (len < 0.0f && len > -0.25) {
        len = -0.25f;
    } else if (len >= 0.0f && len < 0.25) {
        len = 0.25f;
    }
    c[0] *= len;
    c[1] *= len;
    c[2] *= len;
    h = 0.0333333333 * obj->streakfwdmul;
    f[0] = obj->vel[0] * h + off[0];
    f[1] = obj->vel[1] * h + off[1];
    f[2] = obj->vel[2] * h + off[2];
    scaleAdd_8009716C(b, obj->vel, -back, off);
    scaleAdd_8009716C(pts[0], c, side, b);
    scaleAdd_8009716C(pts[1], c, fwd, f);
    scaleAdd_8009716C(pts[2], c, -fwd, f);
    scaleAdd_8009716C(pts[3], c, -side, b);
    MBPolyInstUpdateVerts((void *)obj->streak, 4, (f32 *)pts);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80097394.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
extern s32 NumEffects;

s32 FindEffectIdx(void) {
    s32 best = 0;
    f32 min = 0.0f;
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        Effect *p = &Effects[i];
        f32 t = p->endtime;
        if (t <= 0.0) {
            break;
        }
        if (!(p->flags & 0x80080000)) {
            if (0.0 == min || t < min) {
                min = t;
                best = i;
            }
        }
    }
    if (i >= 0x40) {
        i = best;
    } else if (i == NumEffects) {
        NumEffects++;
    }
    Effects[i].type = 0;
    DeleteEffect(i, 1);
    return i;
}
#pragma pop

/* ===== auto/text_80097474.c ===== */
#pragma push
/* Functions from 0x80097474 to 0x8009748C, found by decomp-toolkit. */
#include "common.h"
s32 SfxGetNode(s32 arg0) {
    return (s32)Effects[arg0].node;
}
#pragma pop

/* ===== auto/text_8009748C.c ===== */
#pragma push
#pragma exceptions on

#define Effects ((u8 *)Effects)
#define gFloorCollisionResult ((u8 *)gFloorCollisionResult)
#define gIdentityMatrix ((u8 *)gIdentityMatrix)
void PlaceEffectOnFloor(s32 arg0, u8 *arg1) {
    u8 *e = Effects + arg0 * 0xF0;

    if (arg1 == NULL) {
        arg1 = *(u8 **)(e + 0x14);
    }
    if (FloorCollide(arg1 + 0x30, 0, 1, 0, (f32)(1.0 + *(f32 *)(e + 0x98)),
                    (f32)(5.0 + *(f32 *)(e + 0x98)), (-10.0f)) != 0) {
        CopyMat4(gFloorCollisionResult, arg1);
        *(f32 *)(arg1 + 0x34) += 0.1;
    } else {
        CopyMat3(gIdentityMatrix, arg1);
    }
}
#undef Effects
#undef gFloorCollisionResult
#undef gIdentityMatrix
#pragma pop

/* ===== auto/text_80097540.c ===== */
#pragma push
#pragma exceptions on
typedef struct { u32 atree; s32 zmod; s32 alpha; } ChangeFxHeader;
typedef struct { u8 pad0[0x14]; s32 node; void **atree; u8 pad1[0xE8-0x1C]; s16 childfx; u8 pad2[6]; } ChangeFxEffect;
typedef struct { u8 pad[0x60]; u32 flags; u8 pad2[6]; s16 ambient_add; } ChangeFxNode; /* mbnode */
#define EffectInfo ((ChangeFxHeader *)EffectInfo)
#define Effects ((ChangeFxEffect *)Effects)

#pragma optimize_for_size on
void ChangeEffect(s32 arg0, s32 arg1, s32 arg2) {
    ChangeFxHeader *e = &EffectInfo[arg1];
    ChangeFxEffect *s = &Effects[arg0];
    if (e != NULL && e->atree != 0) {
        ChangeFxNode *o;
        s32 v;
        if (s->childfx >= 0) {
            DeleteEffect(s->childfx, 1);
            s->childfx = -1;
        }
        o = (ChangeFxNode *)*s->atree;
        v = o->ambient_add;
        arg2 |= o->flags & 0x890;
        AtreeDelete(&s->atree);
        s->atree = AtreeInit((void *)e->atree, (void *)(&s->atree), 0, 0);
        MBNodeSetParent((void *)*s->atree, (void *)s->node);
        MBTreeSetZsortAdd((void *)s->node, e->zmod, 1);
        MBTreeSetAlpha((void *)s->node, e->alpha, 1);
        if (v != 0) {
            MBTreeSetAmbientAdd((void *)s->node, v, 1);
        }
        MBTreeSetFlags((void *)s->node, arg2, 1);
    }
}
#undef EffectInfo
#undef Effects
#pragma pop

/* ===== auto/text_80097644.c ===== */
#pragma push
typedef struct {
    u8 pad[0x14];
    u32 node;
    u8 pad2[0xF0 - 0x18];
} DeleteParentedEffect;

#define Effects ((DeleteParentedEffect *)Effects)
extern s32 NumEffects;
void SfxDeleteParented(s32 arg0, s32 arg1, s32 arg2) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (*(u32 *)((u8 *)Effects + i * sizeof(DeleteParentedEffect) + 0x14) != 0) {
            SfxDeleteParentedSub(i, (struct ParentedNode *)arg0, arg2, arg1);
        }
    }
}
#undef Effects
#pragma pop

/* ===== auto/text_800976C0.c ===== */
#pragma push
#pragma exceptions on
typedef struct ParentedNode {
    u8 pad0[0x78];
    struct ParentedNode *child; /* mbnode.child */
    struct ParentedNode *next;  /* mbnode.next */
} ParentedNode;

typedef struct {
    u8 pad0[0x74];
    ParentedNode *parent; /* mbnode.parent */
} ParentedOwnerNode;

typedef struct {
    u8 pad0[0x14];
    ParentedOwnerNode *node;
    u8 pad18[0xBC - 0x18];
    s16 owner;
    u8 padBE[0xF0 - 0xBE];
} ParentedEffect;

#define Effects ((ParentedEffect *)Effects)

static inline ParentedEffect *fn_800976C0_GetSlot(s32 idx) {
    return &Effects[idx];
}

#pragma optimize_for_size on
s32 SfxDeleteParentedSub(s32 idx, struct ParentedNode *node, s32 n, s32 mode) {
    ParentedEffect *slot = fn_800976C0_GetSlot(idx);

    while (node != NULL) {
        if (slot->node->parent == node || (n >= 0 && n == slot->owner - 1)) {
            DeleteEffect(idx, 1);
            return 1;
        }
        if (mode != 0 && node->child != NULL && SfxDeleteParentedSub(idx, node->child, n, 2) != 0) {
            return 1;
        }
        if (mode != 2) {
            break;
        }
        node = node->next;
    }
    return 0;
}
#pragma optimize_for_size reset
#undef Effects
#pragma pop

/* ===== auto/text_80097790.c ===== */
#pragma push
#pragma exceptions on
typedef struct {
    u8 pad0[0x10];
    f32 lightrad;
    void *node;
    u32 atree;
    u8 pad1C[0x60 - 0x1C];
    s32 type;
    s32 flags;
    f32 endtime;
    f32 maxtime;
    f32 minendtime;
    f32 morphtime;
    f32 webtime;
    u8 pad7C[0x9C - 0x7C];
    f32 mindp;
    u8 padA0[0xAC - 0xA0];
    f32 damage;
    f32 hitscale;
    s32 damagetype;
    f32 damageradius;
    s16 owner;
    u8 padBE[0xC4 - 0xBE];
    s16 hitcount;
    f32 fxfade;
    u8 padCC[0xE0 - 0xCC];
    s32 dmgdebug;
    s32 targetnode;
    s16 childfx;
    s16 id;
    s32 additem;
} DeleteFxEffect;

typedef struct {
    u8 pad[0x335C];
} DeleteFxPlayer;

#define Effects ((DeleteFxEffect *)Effects)
extern s32 NumEffects;

/* inlined copy of SfxDeleteParented */
static inline void ClearRefs80097790(void *model, s32 arg1, s32 arg2) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (*(u32 *)((u8 *)Effects + i * sizeof(DeleteFxEffect) + 0x14) != 0) {
            SfxDeleteParentedSub(i, model, arg2, arg1);
        }
    }
}

#define Effects ((DeleteFxEffect *)Effects)
#define gPlayers ((DeleteFxPlayer *)gPlayers)
extern s32 gEffectIdCounter;
extern s32 gBossRuneBeamEffect;
extern s32 gBossRuneEffect;
extern s32 NumEffects;
s32 DeleteEffect(s32 arg0, s32 arg1) {
    DeleteFxEffect *p;
    void *model;
    s32 n;

    if (arg0 < 0 || arg0 >= 0x40) {
        return -1;
    }
    p = &Effects[arg0];
    if (arg1 == 0 && p->minendtime > 0.0 && gClockTime < p->minendtime) {
        return arg0;
    }
    if (p->hitcount == 0) {
        switch (p->type) {
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
            n = p->owner;
            if (n >= 1 && n <= 4) {
                msgPost(0x12, n - 1, (u8 *)&gPlayers[n - 1] + 0x54);
            }
            break;
        }
    }
    if (arg0 == gBossRuneEffect) {
        gBossRuneEffect = -1;
    }
    if (arg0 == gBossRuneBeamEffect) {
        gBossRuneBeamEffect = -1;
    }
    if (p->endtime > 0.0f && p->childfx >= 0) {
        DeleteEffect(p->childfx, 1);
        p->childfx = -1;
    }
    if (p->atree != 0) {
        AtreeDelete(&p->atree);
    }
    if ((model = p->node) != NULL) {
        if (*(u32 *)((u8 *)model + 0x78) != 0) {
            ClearRefs80097790(model, 0, -1);
        }
        MBRemoveNode(p->node, 1);
    }
    p->type = 0;
    p->hitcount = 0;
    p->node = NULL;
    p->childfx = -1;
    p->endtime = 0.0f;
    p->fxfade = 0.0f;
    p->morphtime = 0.0f;
    p->webtime = 0.0f;
    p->maxtime = 0.0f;
    p->flags = 0;
    p->damagetype = 0;
    p->damageradius = 0.0f;
    p->damage = 0.0f;
    p->hitscale = 1.0f;
    p->mindp = (-1.0f);
    p->owner = 0;
    p->dmgdebug = 0;
    p->targetnode = 0;
    p->additem = 0;
    p->id = gEffectIdCounter++;
    if (gEffectIdCounter >= 0x7F00) {
        gEffectIdCounter = 0x100;
    }
    p->lightrad = 0.0f;
    ZeroEffect(arg0);
    return -1;
}
#undef Effects
#undef Effects
#undef gPlayers
#pragma pop

/* ===== auto/text_800979D4.c ===== */
#pragma push
#pragma exceptions on

#define Effects ((u8 *)Effects)
#define gIdentityMatrix ((u8 *)gIdentityMatrix)
void ZeroEffect(s32 arg0) {
    u8 *e = Effects + arg0 * 0xF0;

    *(f32 *)(e + 0x80) = 0.0f;
    *(f32 *)(e + 0x84) = 0.0f;
    *(f32 *)(e + 0x88) = 0.0f;
    *(f32 *)(e + 0x8C) = 0.0f;
    *(f32 *)(e + 0x90) = 0.0f;
    *(f32 *)(e + 0x94) = 0.0f;
    if (*(u8 **)(e + 0x14) != NULL && !(*(u32 *)(e + 0x64) & 0x20000)) {
        CopyMat3(gIdentityMatrix, *(u8 **)(e + 0x14));
    }
    *(f32 *)(e + 0x98) = 1.0f;
    *(f32 *)(e + 0xA0) = 0.0f;
    *(f32 *)(e + 0xA4) = 0.0f;
    *(f32 *)(e + 0xA8) = 0.0f;
    *(s16 *)(e + 0xBE) = 0;
    *(s16 *)(e + 0xC0) = 0;
    *(s16 *)(e + 0xC2) = 0;
    *(s32 *)(e + 0xCC) = 0;
    *(s32 *)(e + 0xD0) = 0;
    *(f32 *)(e + 0x7C) = 0.0f;
    if (*(u8 **)(e + 0xD4) != NULL) {
        MBRemovePolyInst(*(u8 **)(e + 0xD4));
    }
    *(u8 **)(e + 0xD4) = NULL;
    *(f32 *)(e + 0x70) = 0.0f;
    *(s16 *)(e + 0xE8) = -1;
}
#undef Effects
#undef gIdentityMatrix
#pragma pop

/* ===== auto/text_80097AA4.c ===== */
#pragma push
typedef struct EffectTex {
    void *tex;
    s32 a;
    s32 b;
} EffectTex;


typedef struct InitFxEffect {
    u8 pad0[0x14];
    s32 node;
    s32 atree;
    u8 pad1C[0xB8];
    s32 streak;
    u8 padD8[0x18];
} InitFxEffect;

/* InitEffects views of the fx .bss block */
#define sEffectTex ((EffectTex *)EffectInfo)
#define sEffectAnimA lbl_80285A50
#define sEffectAnimB lbl_80285B04
#define sEffects ((InitFxEffect *)Effects)
#define sDeathFx gDeathFx


#pragma optimize_for_size on
#pragma readonly_strings on


static inline BOOL IsTexLoaded(s32 i) {
    return sEffectTex[i].tex ? TRUE : FALSE;
}

static inline void *GetTex(s32 i) {
    return sEffectTex[i].tex;
}

static inline void LoadTex(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch(pak, name, 0);
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

static inline void LoadTexDef(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch(pak, name, 0);
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

static inline void LoadTexDefChecked(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch(pak, name, 0);
        if (sEffectTex[i].tex == 0) {
            ErrorPrintf("Effect %s not found", name);
        }
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

static inline void LoadTexChecked(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch(pak, name, 0);
        if (sEffectTex[i].tex == 0) {
            ErrorPrintf("Effect %s not found", name);
        }
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

#define gIdentityMatrix ((u8 *)gIdentityMatrix)
extern s32 etype_has_genfx[];
extern u32 gWadAtreeHeaders[];
extern s32 etype_model_variant[];
extern s32 sWeaponsHandle, sPowerupsHandle, gEffectIdCounter, gBossType, sfx_alt_sounds, gCurWorldIdx;
extern void *sPowerupsBuf, *sWeaponsBuf, *sItemFile1Buf, *sGoodWizObj;
extern s32 NumCustomEffects, NumEffects, gDeathAltFx, gDeathGolemFx, gSplashTex, gDeathLightFx, gChromeGoldTex, gChromeSilverTex, gWhiteTex;
void InitEffects(void) {
    s32 i;
    char unused[0x154];

    for (i = 0; i < 0x40; i++) {
        sEffects[i].node = 0;
        sEffects[i].atree = 0;
        sEffects[i].streak = 0;
    }
    NumEffects = 0;
    NumCustomEffects = 0;
    gEffectIdCounter = 0x100;
    gFxNodeRoot = MBNewNode(0, gIdentityMatrix, 4);
    MBTreeSetFlags(gFxNodeRoot, 4, 0);
    MBNodeOrder(gMBSortObjNode, gFxNodeRoot);
    for (i = 0; i < 0x50U; i++) {
        LoadTexDef(i, sWeaponsBuf, gEffectTexDefs[i].name, gEffectTexDefs[i].a, gEffectTexDefs[i].b);
        if (!IsTexLoaded(i)) {
            LoadTexDefChecked(i, sPowerupsBuf, gEffectTexDefs[i].name, gEffectTexDefs[i].a, gEffectTexDefs[i].b);
        }
    }
    for (; i < 0xDA; i++) {
        sEffectTex[i].tex = 0;
        sEffectTex[i].a = 0;
        sEffectTex[i].b = 0;
    }
    for (i = 0; i < 45; i++) {
        etype_has_genfx[i] = 0;
        if (gWadAtreeHeaders[i] != 0) {
            if (etype_model_variant[i] != 4 && GetTex(80) == 0) {
                LoadTex(80, (void *)gWadAtreeHeaders[i], "SUICIDEEXP", -0x200, 0);
            }
            if (GetTex(81) == 0) {
                LoadTex(81, (void *)gWadAtreeHeaders[i], "GENFX1", -0x200, 0);
                etype_has_genfx[i] = 1;
            }
            if (GetTex(82) == 0) {
                LoadTex(82, (void *)gWadAtreeHeaders[i], "GENFX2", -0x200, 0);
                etype_has_genfx[i] = 1;
            }
            if (GetTex(83) == 0) {
                LoadTex(83, (void *)gWadAtreeHeaders[i], "GENFX3", -0x200, 0);
                etype_has_genfx[i] = 1;
            }
            if (i == 11 || i == 21) {
                LoadTexChecked(84, (void *)gWadAtreeHeaders[i], "TREEHIT", -0x200, 0);
                LoadTexChecked(85, (void *)gWadAtreeHeaders[i], "TREEDIE", -0x200, 0);
            }
            if (i == 27) {
                LoadTexChecked(86, (void *)gWadAtreeHeaders[i], "ATK1FX", -0x200, 0);
                LoadTexChecked(87, (void *)gWadAtreeHeaders[i], "ATK2FX", -0x200, 0);
                LoadTexChecked(88, (void *)gWadAtreeHeaders[i], "DEATHFX1", -0x200, 0);
                LoadTexChecked(89, (void *)gWadAtreeHeaders[i], "DEATHFX2", -0x200, 0);
            }
            if (i == 30) {
                LoadTexChecked(95, (void *)gWadAtreeHeaders[i], "DEATH_ARC", -0x200, 0);
                LoadTexChecked(96, (void *)gWadAtreeHeaders[i], "DEATH_EXP", -0x200, 0);
            }
            sEffectAnimB[i] = InitCustomEffectSub((void *)gWadAtreeHeaders[i], "GENHIT", 0, 0, 0);
            sEffectAnimA[i] = InitCustomEffectSub((void *)gWadAtreeHeaders[i], "GENDIE", 0, 0, 0);
        } else {
            sEffectAnimB[i] = -1;
            sEffectAnimA[i] = -1;
        }
    }
    if (gCurWorldIdx == 5 || gCurWorldIdx == 6) {
        sEffectAnimB[0] = InitCustomEffectSub(sGoodWizObj, "GENHIT", 0, 0, 0);
        sEffectAnimA[0] = InitCustomEffectSub(sGoodWizObj, "GENDIE", 0, 0, 0);
    }
    if (gBossType >= 0) {
        LoadTex(90, sItemFile1Buf, "LEGENDFX", 0, 0);
        LoadTex(91, sItemFile1Buf, "LEGENDFX2", 0, 0);
        LoadTex(93, sItemFile1Buf, "LEGENDPRJ", 0, 0);
        LoadTex(92, sItemFile1Buf, "LEGENDHLD", 0, 0);
    }
    if (sEffectTex[82].tex == 0) {
        sEffectTex[82] = sEffectTex[81];
    }
    if (sEffectTex[83].tex == 0) {
        sEffectTex[83] = sEffectTex[81];
    }
    if (InLevel("B6") != 0 || InLevel("I5") != 0) {
        LoadTexChecked(30, sItemFile1Buf, "SAFEREXP", 0, 0);
    }
    LoadTex(94, sGoodWizObj, "WORLD_EXP", -0x200, 0);
    if (!IsTexLoaded(94)) {
        LoadTex(94, sItemFile1Buf, "WORLD_EXP", -0x200, 0);
    }
    gWhiteTex = MBOX_FindTexture_Sub("AAAWHITE", 0, sPowerupsHandle, sPowerupsHandle, 1);
    gChromeSilverTex = MBOX_FindTexture_Sub("CHROMESILVER", 0, sWeaponsHandle, sWeaponsHandle, 1);
    gChromeGoldTex = MBOX_FindTexture_Sub("CHROMEGOLD", 0, sWeaponsHandle, sWeaponsHandle, 1);
    gDeathLightFx = FindTexMod(sWeaponsBuf, "DEATHLIGHT", 0);
    gSplashTex = MBOX_FindTexture_Sub("SPLASH", 0, sPowerupsHandle, sPowerupsHandle, 0);
    if (sfx_alt_sounds != 0) {
        sDeathFx[0] = FindTexMod((void *)sWeaponsBuf, "DEATHMAGIC", 0);
    } else {
        sDeathFx[0] = FindTexMod((void *)sWeaponsBuf, "DEATHBLOOD", 0);
    }
    sDeathFx[1] = FindTexMod((void *)sWeaponsBuf, "DEATHFIRE", 0);
    sDeathFx[2] = FindTexMod((void *)sWeaponsBuf, "DEATHELEC", 0);
    sDeathFx[3] = FindTexMod((void *)sWeaponsBuf, "DEATHLIGHT", 0);
    sDeathFx[4] = FindTexMod((void *)sWeaponsBuf, "DEATHACID", 0);
    if (gWadAtreeHeaders[29] != 0) {
        gDeathGolemFx = FindTexMod((void *)gWadAtreeHeaders[29], "DEATHGOLEM", 0);
    } else {
        gDeathGolemFx = 0;
    }
    if (gWadAtreeHeaders[11] != 0) {
        gDeathAltFx = FindTexMod((void *)gWadAtreeHeaders[11], "DEATHALT", 0);
    } else if (gWadAtreeHeaders[5] != 0) {
        gDeathAltFx = FindTexMod((void *)gWadAtreeHeaders[5], "DEATHALT", 0);
    } else {
        gDeathAltFx = -1;
    }
}
#undef gIdentityMatrix
#undef sEffectTex
#undef sEffectAnimA
#undef sEffectAnimB
#undef sEffects
#undef sDeathFx
#pragma pop

/* ===== auto/text_80098650.c ===== */
#pragma push
/* Functions from 0x80098650 to 0x8009867C, found by decomp-toolkit. */
#include "common.h"
typedef struct {
    s32 atree;
    s32 zmod;
    s32 alpha;
} CustomFxHeader;

#define EffectInfo ((CustomFxHeader *)EffectInfo)

void ClearCustomEffect(s32 arg0) {
    if (arg0 < 0) {
        return;
    }
    if (arg0 >= 0xDA) {
        return;
    }
    EffectInfo[arg0].atree = 0;
}
#undef EffectInfo
#pragma pop

/* ===== auto/text_8009867C.c ===== */
#pragma push
void InitCustomEffect(s32 arg0, s32 arg1, s32 arg2, s32 arg3) {
    InitCustomEffectSub((void *)arg0, (char *)arg1, arg2, arg3, 1);
}
#pragma pop

/* ===== auto/text_800986A0.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    void *atree;
    s32 zmod;
    s32 alpha;
} CustomFxEntry;

typedef struct {
    u8 pad0[0x48C];
    CustomFxEntry entries[0x79];
} CustomFxPool;

#define EffectInfo ((CustomFxEntry *)EffectInfo)
extern s32 gBossType;
extern s32 gBossRuneState;
extern void *sPowerupsBuf;
extern void *sWeaponsBuf;
extern void *sItemFile1Buf;
extern void *sGoodWizObj;
extern s32 NumCustomEffects;
s32 InitCustomEffectSub(void *arg0, char *arg1, s32 arg2, s32 arg3, s32 arg4) {
    void *res = NULL;
    u8 *table = (u8 *)EffectInfo;
    char buf[36];
    s32 handle;
    s32 n;
    s32 i;

    if (arg1 == NULL || *arg1 == 0) {
        return -1;
    }
    if (gBossRuneState != 0 && gBossType >= 0) {
        switch (gBossType) {
        case 0x23:
            if (strcmp(arg1, "STUMPL") == 0) {
                sprintf(buf, "%sQ", arg1);
                arg1 = buf;
            }
            break;
        }
    }
    if (arg0 != NULL) {
        res = AtreeMatch(arg0, arg1, 0);
    }
    if (res == NULL && sWeaponsBuf != NULL) {
        res = AtreeMatch(sWeaponsBuf, arg1, 0);
    }
    if (res == NULL && sPowerupsBuf != NULL) {
        res = AtreeMatch(sPowerupsBuf, arg1, 0);
    }
    if (res == NULL && sGoodWizObj != NULL) {
        res = AtreeMatch(sGoodWizObj, arg1, 0);
    }
    if (res == NULL && sItemFile1Buf != NULL) {
        res = AtreeMatch(sItemFile1Buf, arg1, 0);
    }
    if (res == NULL) {
        if (arg4 != 0) {
            ErrorPrintf("Unable to find effect '%s'", arg1);
        }
        return -1;
    }
    n = NumCustomEffects;
    for (i = 0, handle = 0; i < n; i++, handle += 0xC) {
        if (((CustomFxEntry *)(table + handle))[0x61].atree == NULL) {
            break;
        }
    }
    if (i >= n) {
        if (n >= 0x79) {
            ErrorPrintf("> Max = %d custon effects");
            return -1;
        }
        NumCustomEffects++;
    }
    handle = i + 0x61;
    *(void **)(table + handle * 0xC) = res;
    ((CustomFxEntry *)table)[handle].zmod = arg2;
    ((CustomFxEntry *)table)[handle].alpha = arg3;
    return handle;
}
#undef EffectInfo
#pragma pop

/* .sdata */
s32 gEffectIdCounter = 0x100;              /* running effect-id counter */
f32 sfx_lightradmul = 1.0f;
f32 sfx_lightattn = 2.0f;

/* .sbss (emitted in reverse definition order) */
s32 gWhiteTex;
s32 gChromeSilverTex;                      /* skinfx frame base B */
s32 gChromeGoldTex;                      /* skinfx frame base A */
s32 gDeathLightFx;
s32 gSplashTex;
s32 gDeathGolemFx;
s32 gDeathAltFx;
s32 NumEffects;                        /* pool high-water mark */
s32 NumCustomEffects;                      /* count of registered custom fx defs */
struct mbnode* gFxNodeRoot;           /* fx scene root (flag 0x800) */
s32 gFxSoundToggle;
