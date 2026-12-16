#ifndef GAME_ENEMY_CRITTER_H
#define GAME_ENEMY_CRITTER_H

#include "types.h"
#include "game/atree.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Gauntlet Dark Legacy - critter/creature record (the "Critter" / CRITTER.OBJ
 * struct).  Critters are the large, scripted, multi-part creatures (golems,
 * bosses, generals, ...) distinct from the swarm-style Enemy record.
 *
 * CORRECTION (2026-09-11): the earlier banner claimed the Xbox debug PDB has no
 * CRITTER instance struct.  It does -- research/xbox_symbols/misc.h carries the
 * whole CRITTER family: crit_inst (Size=0xae0), crit_type (0x140), crit_move
 * (0x90), crit_pattern (0x50), crit_damage (0x50), crit_desc (0x30) and
 * crit_header (0x50).  crit_inst's first fields line up with this record
 * exactly (index@0, id@2, `struct crit_type *type`@4, state@8, OBJGRP objgrp@0xc
 * size 0x68, atree@0x74 size 0x48, addaniminst@0xbc, root@0xc0, shadow@0xc4,
 * headnode@0xc8, eyenode@0xcc, movenode@0xd0, dmgdbgnode@0xd4, coldbgnode@0xd8,
 * noskinfxnode@0xdc, skinfx@0xe0 size 0x18, then inityaw/curyaw/headyaw/eyeyaw/
 * headpitch/eyepitch, difficulty@0x110, invdifficulty@0x114), so the names below
 * can be corrected against it field by field.  One correction is already known
 * and NOT yet applied: `skinMatrix[12]` at 0x0E0 is crit_inst.skinfx (0x18)
 * followed by six separate f32 yaw/pitch fields, not one 3x4 matrix.
 * The layout itself is still reconstructed from the GameCube (GUNE5D) DOL asm -
 * the field boundaries below are byte-exact against the target objects, with
 * behavioural names.  Offsets that could not be pinned to a use are left as
 * reserved (_blkXXX / _resXXX) padding so the struct stays offset-exact (0xAE0).
 *
 * GameCube (GUNE5D) anchors (config/GUNE5D/symbols.txt):
 *   Critter instance size  0xAE0  (2784 bytes)
 *   gCritterPool[16]  @0x80241204  independent instance array (critter.c),
 *                                     16 * 0xAE0 == 0xAE00
 *   gCritterHeaders[9][6] @0x8024C004 independent CritterHeader* table
 *                                     indexed [type*0x18 + subtype*4]
 *   CritterNewID    @0x80343BE8  file-static u16 rolling unique-id counter
 *   MaxCritInsts @0x8034462C  s32 high-water active count
 *   NumCritterInsts @0x8034466C int occupied pool extent (NumCritterInsts)
 *   CritterInit     @0x8004229C  formerly misnamed/misowned sndSysInit;
 *    its complete PS2 counterpart initializes these same CRITTER objects.
 *
 * Offsets VERIFIED against the GC DOL asm (dtk-extracted, via
 * tools/gdl/fnasm.py) across CritterEmptyInst, CritterInitInst, CritterNewInst,
 * CritterDelInst, ProcessCritter, CritterAnimate and CritterGetNextMove:
 *   index      0x000  sth   (pool slot index, CritterEmptyInst)
 *   id         0x002  sth   (CritterNewID++, CritterEmptyInst)
 *   hdr        0x004  stw   (CritterHeader*; NULL == free slot; DelInst clears)
 *   state      0x008  lwz/stw (0/1/3 lifecycle; ProcessCritter)
 *   mtx        0x00C  arg   (GetWorldMat/CopyMat4 world matrix, 3x4)
 *   vel        0x03C  lfs   (per-frame delta added to pos in ProcessCritter)
 *   pos        0x05C  lfs   (world position; vel is accumulated into it)
 *   mbnode     0x06C  lwz   (scene/model node handle)
 *   anodes     0x0B4  lwz   (anode array base, stride 0x28; NewInst)
 *   anim       0x0C0  lwz   (anim-tree node; MBTreeClearFlags, CritterGetNextMove)
 *   curmove    0x118  lha   (current move index into hdr->moves[])
 *   nextmove   0x11A  lha   (next move index; CritterGetNextMove writes)
 *   rate       0x214  lfs   (move speed/timescale; CritterAnimate)
 *   healthmtr  0x44C  lha   (health-meter handle; >=0 -> HealthMeterUpdate)
 *   childcnt   0x44E  stb   (spawned child count; CritterNewInst)
 *   health     0x4B0  lfs   (current hp; hdr->maxhp * gCurLevel->0xAC on init)
 *   next       0xAD8  lwz   (sibling in active critter list)
 *   parent     0xADC  lwz   (parent critter; NULL for a root critter)
 * GC-vs-Xbox delta: crit_inst is 0xae0 on both, and every offset checked above
 * agrees. Xbox CRITTER.OBJ also identifies helpers inlined in GC; the emitted
 * function rosters are not necessarily identical. Xbox names remain
 * corroboration, not proof of GC layout: each one still has to be confirmed
 * against a GC access before it is adopted.
 */

struct Critter;
struct mbnode;   /* include/game/mbnode.h; every handle
                    * below is Xbox crit_inst's `struct mbnode *` */
struct LookoutParam; /* game/item.h: original LOOKOUT waypoint */
struct Item;       /* include/game/item.h: the shipped tag is `Item` */
struct CritterColDescriptor;  /* one stride-0x50 NODE record of a loaded
                               * CRITTER wad; completed in critter.c, the only
                               * TU that dereferences it */
struct CritterHeader;   /* loaded type template; defined below */

/* -- CRITTER enumerations, verbatim from the Xbox debug PDB
 *    (research/xbox_symbols/misc.h: enum CRIT_STATE, MOVETYPE, COLNODE_FLAG,
 *    INTERRUPT).  Adopting a name at a call site still requires a GameCube
 *    access proving the operand is that field; the record strides that share
 *    these numeric ranges (0x30 CritterDescriptor/CritterAddAnim, 0x50
 *    CritterColDescriptor/CritterDamageDef/CritterPattern/CritterSfxRecord,
 *    0x90 CritterMove, 0x140 CritterHeader) are sizes, not enum values. -- */
typedef enum CritterState {
    CRIT_INIT   = 0,
    CRIT_DYING  = 1,
    CRIT_IDLE   = 2,
    CRIT_ACTIVE = 3
} CritterState;

/* CritterMove.type / CritterFindMoveType's `type` argument.  MOVE_STEPFIRST
 * and MOVE_STEPLAST bracket the walk moves, which is the range test
 * CritterInitMoves uses to set the expanded-move flag; MOVE_ATTACKS is the
 * threshold every "is this an attack" comparison uses. */
typedef enum CritterMoveType {
    MOVE_INIT       = 0x00,
    MOVE_SYNC       = 0x01,
    MOVE_START      = 0x10,
    MOVE_DEATH      = 0x11,
    MOVE_READY      = 0x20,
    MOVE_TAUNT      = 0x21,
    MOVE_ROAR       = 0x22,
    MOVE_BLOCK      = 0x23,
    MOVE_STEPFIRST  = 0x30,
    MOVE_PIVOT      = 0x31,
    MOVE_STEPL      = 0x32,
    MOVE_STEPR      = 0x33,
    MOVE_STEPF      = 0x34,
    MOVE_STEPB      = 0x35,
    MOVE_STEPFL     = 0x36,
    MOVE_STEPFR     = 0x37,
    MOVE_STEPTOWARD = 0x38,
    MOVE_STEPLAST   = 0x39,
    MOVE_HITREACT   = 0x40,
    MOVE_KNOCKBACK  = 0x41,
    MOVE_KNOCKDOWN  = 0x42,
    MOVE_ATTACKS    = 0x7F,
    MOVE_CLAW       = 0x80,
    MOVE_GRAB       = 0x81,
    MOVE_STOMP      = 0x82,
    MOVE_BREATH     = 0x83,
    MOVE_SHOOT      = 0x84,
    MOVE_SPRAY      = 0x85,
    MOVE_CHARGE     = 0x86,
    MOVE_SPOUT      = 0x87,
    MOVE_TARGETED   = 0x88,
    MOVE_FINISH     = 0xF0
} CritterMoveType;

/* CritterColDescriptor.flags bits (the NODE record's `flags` at +0x10). */
typedef enum CritterColnodeFlag {
    COLNODE_NOFX             = 1,
    COLNODE_DESTROY          = 2,
    COLNODE_DESTROY_CHILDREN = 4,
    COLNODE_MOVECOL          = 8
} CritterColnodeFlag;

/* CritterMove.interrupt (+0x56): how readily a running move yields. */
typedef enum CritterInterrupt {
    INTERRUPT_NEVER        = 0,
    INTERRUPT_MUCH_HIGHER  = 20,
    INTERRUPT_HIGHER       = 40,
    INTERRUPT_SAME         = 60,
    INTERRUPT_NONZERO      = 80,
    INTERRUPT_ANY          = 90
} CritterInterrupt;

/* -- CritterTargetCriteria (0x20): the shared 8-float target-selection
 *    constraint block embedded in both CritterMove (@0x60) and CritterPattern
 *    (@0x30) and, at the type level, in CritterHeader (@0x80).  Verified
 *    field-for-field against every consumer that walks the raw float array:
 *    CritterCalcTarget/CritterReCalcTarget/CritterGetTargetSub read it as
 *    moveTarget[0..7] (indices 0/1 distance, 2 yaw, 3 dot, 4/5 difficulty,
 *    6 idle-time gate vs Critter.moverad, 7 max vertical delta); every index
 *    is read by at least one of the three consumers. -- */
typedef struct CritterTargetCriteria {
    f32 min;    /* 0x00 CritterCalcTarget: reject if closer          */
    f32 max;    /* 0x04 CritterCalcTarget: reject if farther (<=0 == no cap) */
    f32 ang;            /* 0x08 facing-cone yaw offset (YawVec3 -yaw)        */
    f32 arc;         /* 0x0C facing-alignment dot-product threshold       */
    f32 dif_min;   /* 0x10 reject if Critter.difficulty is lower         */
    f32 dif_max;   /* 0x14 reject if Critter.difficulty is >= (>0 == capped) */
    f32 maxrad;       /* 0x18 reject if Critter.moverad exceeds this (>0 == gated) */
    f32 maxdy;    /* 0x1C CritterCalcTarget: reject if |vertical delta| exceeds */
} CritterTargetCriteria;  /* size 0x20 */

/* -- CritterMove (0x90): one scripted move/state in hdr->moves[].  Scanned by
 *    CritterGetNextMove (mulli *,0x90) and dispatched by CritterAnimate. -- */
typedef struct CritterMove {
    s32 type;             /* 0x00 move opcode (1, 0x11, 0xF0, ...)             */
    u32 flags;            /* 0x04 flag bits (bit 3 tested in ProcessCritter)   */
    s32 priority;         /* 0x08 crit_move.priority (compared against 0xF00
                             * in CritterAnimate)                              */
    s16 seqidx;           /* 0x0C resolved animation-sequence index            */
    s16 nodeidx;          /* 0x0E resolved attach-node index                   */
    char name[0x10];      /* 0x10 crit_move.name    -- editor/debug move name  */
    char anim[0x10];      /* 0x20 crit_move.anim    -- AtreeHeaderFindSeq name */
    char colnode[0x10];   /* 0x30 crit_move.colnode -- AtreeFindNodeIdx name   */
    s32 actionframe;       /* 0x40 primary event window start frame (CopyAnim)  */
    s32 actionframe2;      /* 0x44 secondary event window start frame           */
    s16 damageidx;    /* 0x48 CritterDoDamage descriptor index (event 1) */
    s16 damageidx2;    /* 0x4A CritterDoDamage descriptor index (event 2) */
    f32 delay;      /* 0x4C repeat period for the 0x85 (looped) move type */
    s16 endframe;         /* 0x50 primary event window end frame               */
    s16 endframe2;        /* 0x52 secondary event window end frame             */
    s16 nextidx;             /* 0x54 chained/target move index (crit_move.nextidx) */
    s16 interrupt;        /* 0x56 crit_move.interrupt                          */
    s16 movefx;              /* 0x58 crit_move.movefx  -- file->sfx[] index       */
    s16 fxframe;         /* 0x5A crit_move.fxframe                            */
    s16 movefx2;             /* 0x5C crit_move.movefx2 -- file->sfx[] index       */
    s16 fxframe2;        /* 0x5E crit_move.fxframe2                           */
    CritterTargetCriteria vis; /* 0x60 CritterMoveSetup/CritterLookForReady/
                                    * CritterChildGetPattern's moveTarget arg  */
    f32 interval;         /* 0x80 move reuse delay                             */
    f32 speed;    /* 0x84 immediate-ready target threshold             */
    f32 turn;         /* 0x88 CritterRotate max turn rate (rad/tick, x frameStep) */
    f32 holdtime;     /* 0x8C CritterAnimate move-hold/fade duration        */
} CritterMove;            /* size 0x90 */

/* 0x30 == Xbox PDB crit_desc (name/prefix/etype/model/loaded/didcount/
 * atreelist/dummy1); GC behavioral names kept for the already-adopted tail. */
typedef struct CritterDescriptor {
    char name[0x10];    /* 0x00 crit_desc.name                                */
    char prefix[0x10];  /* 0x10 crit_desc.prefix -- ErrorPrintf id string     */
    s16 etype;
    s16 model;
    s16 loaded;
    s16 didcount;
    void *atreelist;
    u8 _pad2C[4];
} CritterDescriptor;

/* crit_type (Xbox PDB misc.h, Size=0x140): the GC-verified loaded
 * type template shared by Critter and its item-collision classifier. */
typedef struct CritterHeader {
    char suffix[0x10];      /* 0x00 crit_type.suffix -- appended to the descriptor
                             * prefix to build the atree name (CritterLoadFinish
                             * passes this address straight to sprintf "%s%s")  */
    char rootnode[0x10];    /* 0x10 crit_type.rootnode                          */
    char headnode[0x10];   /* 0x20 attach-node name (CritterLoadFinish -> 0x56 idx) */
    char eyenode[0x10];   /* 0x30 attach-node name (CritterLoadFinish -> 0x58 idx) */
    char noskinfxnode[0x10];   /* 0x40 attach-node name (CritterLoadFinish -> 0x5A idx) */
    s16 descidx;
    s16 subtype;
    s8 level;               /* 0x54 crit_type.level                             */
    s8 ai;                  /* 0x55 crit_type.ai                                */
    s16 headidx;         /* 0x56 resolved headnode atree index                  */
    s16 eyeidx;         /* 0x58 resolved eyenode atree index                  */
    s16 noskinfxidx;         /* 0x5A resolved noskinfxnode(0x40) atree index             */
    u32 flags;         /* 0x5C runtime flag bits (bit 0x10000 = expanded moves) */
    f32 maxheadyaw;       /* 0x60 CritterLookAtPlayer headnode max yaw turn/tick  */
    f32 maxeyeyaw;        /* 0x64 eyenode max yaw turn/tick                     */
    f32 maxheadpitch;       /* 0x68 headnode max pitch turn/tick                   */
    f32 maxeyepitch;        /* 0x6C eyenode max pitch turn/tick                  */
    f32 initheadpitch;         /* 0x70 headnode static pitch offset                 */
    f32 initeyepitch;          /* 0x74 eyenode static pitch offset                */
    f32 hht;                    /* 0x78 world/player collide radius (collide family) */
    f32 rad;                  /* 0x7C wall collide radius (collide family) */
    CritterTargetCriteria vis;      /* 0x80 CritterLookForReady/CritterGetSingleTargetPlayer's
                                         * default CritterCalcTarget(c, hdr+0x80, ...) constraints */
    f32 movecenter[3];        /* 0xA0 default movecenter seed (CritterInitInst) */
    f32 moverad;               /* 0xAC CritterTranslate move speed                    */
    f32 y_offset;          /* 0xB0 floor-contact Y offset (CritterCollideWorld)     */
    f32 y_attn;             /* 0xB4 constant Y addend folded into c->movevec before
                                 * MulVec4Mat3(hdr+0xC0, c->pos, ...) (ProcessCritter-family) */
    f32 fight;             /* 0xB8 per-type damage multiplier (x gCurLevel dmg scale) */
    f32 armor;                     /* 0xBC flat damage-reduction constant                 */
    f32 coll[3];             /* 0xC0 MulVec4Mat3 local-space body offset input     */
    f32 maxyaw;                     /* 0xCC CritterRotate max facing-correction angle    */
    f32 keydest[3];                        /* 0xD0 swapped f32 vec3, no consumer found in TU  */
    f32 coinarc;                             /* 0xDC swapped f32, no consumer found in TU     */
    u32 resist;                         /* 0xE0 tested by ModifyDamage-adjacent code   */
    f32 health;                             /* 0xE4 x gCurLevel->0xAC == starting/max hp */
    f32 base_exp;                                /* 0xE8 base experience award, x hit ratio */
    f32 activedist;                             /* 0xEC min best-target score to stay active */
    f32 tgtdamage;                                       /* 0xF0 swapped f32, no consumer found in TU */
    s16 hit1fxidx;          /* 0xF4 type-level sfx descriptor index (idle/ambient)  */
    s16 hit2fxidx;          /* 0xF6 type-level sfx descriptor index (idle/ambient)  */
    s16 meternpieces;              /* 0xF8 health-meter HealthMeterStart x                */
    s16 meterwidth;              /* 0xFA health-meter HealthMeterStart y                */
    s16 meterbordl;              /* 0xFC health-meter HealthMeterStart width            */
    s16 meterbordr;              /* 0xFE health-meter HealthMeterStart height           */
    f32 meterdelta[3];  /* 0x100 healthbar root-node position offset           */
    u8 _pad10C[4];
    s16 nmoves;          /* 0x110 move table entry count (CritterInitMoves)      */
    s16 moveidx;          /* 0x112 base index into container->moves[]             */
    s16 npatterns;       /* 0x114 secondary move count (high-water tracked)      */
    s16 patternidx;       /* 0x116 base index into container->patterns[]          */
    s16 ncolnodes;           /* 0x118 collision/hit-node entry count                 */
    s16 colnodeidx;            /* 0x11A base index into container->nodes[]             */
    s16 childtype;         /* 0x11C first child type index (container->types[]);
                              * < 0 == no child (CritterInitInst's child-spawn walk) */
    s16 parenttype;        /* 0x11E parent type index (container->types[]); < 0 == none */
    CritterDescriptor *desc;
    CritterMove *moves;      /* 0x124 resolved move table base (stride 0x90)     */
    struct CritterPattern *patterns; /* 0x128 resolved pattern table base (stride 0x50) */
    struct CritterColDescriptor *colnodes; /* 0x12C resolved NODE table base           */
    struct CritterFileHeader *header;
    struct CritterAddAnim *addanim; /* 0x134 head of this type's ADDA list,
                              * threaded by CritterInitHeader through
                              * CritterAddAnim.next                          */
    void *atreehdr;
    u8 _pad13C[4];
} CritterPackedType;

/* -- CritterSkinFx (0x18): the per-critter skin-effect state block at
 *    Critter+0x0E0.  Xbox crit_inst carries `struct skinfx skinfx` here and
 *    the GC passes its address straight to SetSkinFX/ProcessSkinFX. -- */
typedef struct CritterSkinFx {
    f32 nframes;              /* 0x00 */
    f32 frame;                /* 0x04 */
    f32 rate;                 /* 0x08 */
    s32 texidx;               /* 0x0C */
    s32 repeat;               /* 0x10 */
    f32 ambientadd;           /* 0x14 */
} CritterSkinFx;              /* size 0x18 */

/* -- CritterTargetInfo (0x24): one resolved target slot; Critter has four at
 *    +0x12C.  Xbox crit_target.  Every consumer in critter.c walks this array
 *    with an explicit 0x24 stride from `pidx` or `dist`. -- */
typedef struct CritterTargetInfo {
    int pidx;                 /* 0x00 player index (original crit_target int) */
    f32 dp;                   /* 0x04 facing dot product                      */
    f32 dist;                 /* 0x08 distance (the old `targetAngle`)        */
    f32 testdist;             /* 0x0C                                         */
    f32 invanger;             /* 0x10                                         */
    f32 dpos[4];              /* 0x14 delta to the target                     */
} CritterTargetInfo;          /* size 0x24 */

/* -- CritterPlayerDamage (0x10): per-player damage bookkeeping, four entries
 *    at Critter+0x1BC.  Xbox crit_inst.playerDamage. -- */
typedef struct CritterPlayerDamage {
    f32 received;             /* 0x00 damage this player took from the critter */
    f32 receivedTime;         /* 0x04 timestamp of that damage                 */
    f32 dealt;                /* 0x08 damage this player dealt to the critter  */
    f32 dealtTime;            /* 0x0C timestamp of that damage                 */
} CritterPlayerDamage;        /* size 0x10 */

/* -- CritterHitNode (0x5C): one runtime collision/attach node.  Critter has a
 *    fixed array of 16 of them at +0x4F8 (0x5C0 bytes == 16 * 0x5C); the live
 *    count is the owning type's CritterPackedType.ncolnodes (+0x118), which
 *    CritterInitInst uses as the memset length (`ncolnodes * 92`) and every
 *    collide/sfx walk uses as the loop bound.  Stride 0x5C is GC-verified
 *    (CritterUpdateSkinfx / CritterInitColnodes step by 0x5C; ProcessCritter
 *    indexes `c->hitnodeidx * 0x5C`).  The 16-entry bound is consistent with the
 *    shipped assets: the NODE section of every CRITTER/*.WAD is a stride-0x50
 *    CritterColDescriptor table and the largest per-type ncolnodes shipped is
 *    12 (GARM.WAD), with colnodeidx + ncolnodes within the file's NODE count for
 *    every type in all 18 files (build/a_lane/a_wad.py). -- */
typedef struct CritterHitNode {
    struct CritterColDescriptor *colnode;
                              /* 0x00 the owning type's NODE record; set by
                               * CritterInitColnodes to
                               * `file->nodes + (hdr->colnodeidx + i) * 0x50`,
                               * so the pointee is one stride-0x50 NODE entry
                               * (the WAD directory proves that stride) */
    void *mbnode;             /* 0x04 live atree/scene node; NULL == inactive  */
    void *flashnode;          /* 0x08 secondary node handle; walked via the
                                 * MBNode parent/child links in
                                 * CritterInitColnodes                          */
    f32 matrix[12];           /* 0x0C node world transform (3x4)                */
    f32 position[3];          /* 0x3C node world position                       */
    u8 _pad48[4];             /* 0x48                                           */
    void *dmgdbgnode;              /* 0x4C optional DmgFxCircleAdd handle            */
    s32 flashwhite;                /* 0x50 per-node hit state                        */
    f32 maxdamage;          /* 0x54 window end   (active while from < until)  */
    f32 damage;           /* 0x58 window start                              */
} CritterHitNode;             /* size 0x5C */

/* ==================================================================== *
 *  Critter - the active critter record (0xAE0 / 2784 bytes)            *
 * ==================================================================== */
typedef struct Critter {
    s16 index;                /* 0x000 pool slot index                        */
    s16 id;                   /* 0x002 unique id (CritterNewID)              */
    struct CritterHeader *hdr;/* 0x004 loaded type template; NULL == free     */
    s32 state;                /* 0x008 lifecycle state (0/1/3)                */
    f32 mtx[3][4];            /* 0x00C world transform (3x4 Mtx)              */
    f32 worldpos[3];               /* 0x03C objgrp.worldmat[3]: world translation */
    u8  _res048[4];           /* 0x048                                        */
    f32 attn_pos[3];           /* 0x04C objgrp.attn_pos: worldpos + hdr->y_attn */
    u8  _res058[4];           /* 0x058                                        */
    f32 coll_pos[3];               /* 0x05C objgrp.coll_pos: worldpos + hdr->coll   */
    u8  _res068[4];           /* 0x068                                        */
    struct mbnode *mbnode;  /* 0x06C OBJGRP.node -- the critter's model node */
    u8  _res070[4];           /* 0x070                                        */
    atree atree;              /* 0x074 crit_inst.atree (include/game/atree.h,
                               * 0x48): root@0x74, animinfo@0x78, nanodes@0xB0,
                               * firstanode@0xB4, anodeinfo@0xB8             */
    void *addaniminst;           /* 0x0BC aux node list head (node->next @0x50)   */
    struct mbnode *root;    /* 0x0C0 crit_inst.root -- animation root node   */
    struct mbnode *shadow;  /* 0x0C4 crit_inst.shadow                        */
    struct mbnode *headnode;/* 0x0C8 crit_inst.headnode (hdr->headidx)    */
    struct mbnode *eyenode;/* 0x0CC crit_inst.eyenode  (hdr->eyeidx)    */
    struct mbnode *movenode;  /* 0x0D0 crit_inst.movenode                      */
    struct mbnode *dmgdbgnode; /* 0x0D4 crit_inst.dmgdbgnode                    */
    u32  coldbgnode;          /* 0x0D8 emitter-present flag                    */
    struct mbnode *noskinfxnode;/* 0x0DC crit_inst.noskinfxnode (hdr->noskinfxidx) */
    CritterSkinFx skinfx;     /* 0x0E0 SetSkinFX/ProcessSkinFX state block    */
    f32 inityaw;              /* 0x0F8 facing yaw the critter spawned with    */
    f32 curyaw;               /* 0x0FC current facing yaw (CritterRotate)     */
    f32 headyaw;              /* 0x100 NodeLookAtPos headnode yaw output      */
    f32 eyeyaw;               /* 0x104 NodeLookAtPos eyenode yaw output      */
    f32 headpitch;            /* 0x108 NodeLookAtPos headnode pitch output    */
    f32 eyepitch;             /* 0x10C NodeLookAtPos eyenode pitch output    */
    f32 difficulty;            /* 0x110 move-rate scale (health-derived)       */
    f32 invdifficulty;         /* 0x114 1.0 / difficulty                        */
    s16 move;              /* 0x118 current move index                     */
    s16 dmove;             /* 0x11A next move index                        */
    s16 pattern;               /* 0x11C (init -1)                              */
    s16 dpattern;               /* 0x11E (init -1)                              */
    s16 patidx;               /* 0x120 (init -1; CritterAnimate, <8)          */
    s16 didtrans;             /* 0x122 move-complete flag (CritterAnimate)     */
    s16 tgtpidx;               /* 0x124 (init -1)                              */
    s16 dtgtpidx;               /* 0x126 (init -1)                              */
    s16 grabpidx;               /* 0x128 (init -1)                              */
    s16 ntargets;          /* 0x12A active target count                     */
    CritterTargetInfo targets[4];      /* 0x12C resolved target slots        */
    CritterPlayerDamage playerDamage[4]; /* 0x1BC per-player damage ledger    */
    f32 tgtpos[3];         /* 0x1FC resolved target position                */
    u8  _blk208[4];           /* 0x208 .. 0x20C                              */
    s16 didaction;            /* 0x20C per-move activation flags             */
    s16 didfx;         /* 0x20E per-move sound/particle flags          */
    u8  _blk210[4];           /* 0x210 .. 0x214                              */
    f32 holdtime;                 /* 0x214 move speed / timescale                 */
    f32 movetime[0x40];      /* 0x218 per-move last-use timestamps             */
    f32 patterntime[0x20];   /* 0x318 per-pattern last-use timestamps         */
    f32 worldMoveMatrix[12];  /* 0x398 move-node world transform              */
    f32 moveOrigin[3];        /* 0x3C8 cached move origin                      */
    u8  _pad3D4[4];           /* 0x3D4 worldMoveMatrix's unused fourth column */
    f32 initmat[4][4];        /* 0x3D8 spawn-time transform (crit_inst.initmat) */
    f32 initpos[3];   /* 0x418 prior-frame movecenter snapshot        */
    u8  _blk424[4];           /* 0x424 .. 0x428                              */
    f32 prevpos[3];        /* 0x428 current move-space position             */
    u8  _blk434[4];           /* 0x434 .. 0x438                              */
    f32 floorpos[3];      /* 0x438 last FloorCollide contact point (CollideWorld) */
    u8  _pad444[4];           /* 0x444                                        */
    s32 hitwall;              /* 0x448 crit_inst.hitwall -- CritterCollideWorld
                               * stores its wall-contact result here          */
    s16 meteridx;            /* 0x44C health-meter handle (>=0 == present)     */
    s8  nkids;             /* 0x44E spawned child count                    */
    s8  activekids;             /* 0x44F live child count (ProcessCritter)       */
    atree geometer;          /* 0x450 in-world health-fill animation tree   */
    struct mbnode *geometer_bar; /* 0x498 crit_inst.geometer_bar              */
    f32 movecenter[3];       /* 0x49C waypoint-move anchor position          */
    u8  _res4A8[4];           /* 0x4A8                                        */
    f32 moverad;               /* 0x4AC (init 0)                              */
    f32 health;               /* 0x4B0 current hp                             */
    f32 dmgtaken;         /* 0x4B4 transient move/event counter           */
    s32 dmgtype;         /* 0x4B8 state paired with dmgtaken          */
    f32 dmgdir[3];    /* 0x4BC pending knockback direction/force       */
    u8  _res4C8[4];           /* 0x4C8                                        */
    f32 kbvel[3]; /* 0x4CC accumulated knockback vector            */
    u8  _res4D8[4];           /* 0x4D8                                        */
    f32 dmgtime;          /* 0x4DC last counter-update timestamp           */
    s16 fxhitidx[4];            /* 0x4E0 four ids (init -1)                     */
    f32 fxhittime[4];              /* 0x4E8 expiry times paired with fxhitidx ids  */
    CritterHitNode colnodes[16]; /* 0x4F8 collision/sfx nodes; hdr->ncolnodes   */
                              /*       of them are live (0x5C0 bytes)          */
    s16 hitnodeidx;               /* 0xAB8                                        */
    s16 killfxidx;               /* 0xABA (init -1)                              */
    s16 flashwhite;               /* 0xABC (init -1)                              */
    s16 addambient;               /* 0xABE (init 0)                              */
    s32 freezetex;               /* 0xAC0 (init -1)                              */
    s16 freezetime;             /* 0xAC4 anim pause counter (CritterAnimate)     */
    s16 blindtime;               /* 0xAC6 (init 0)                              */
    f32 maxfballtime;               /* 0xAC8 (init 0)                              */
    struct Item *gotitem;     /* 0xACC crit_inst.gotitem -- the item this
                               * critter is carrying/will drop; gauntworld's
                               * spawn path stores &sItems[enemy.pickup] here */
    f32 visrad;               /* 0xAD0 crit_inst.visrad -- spawn writes
                               * `enemy.rad * gCurLevel->ene_visrad`; read as
                               * the target-score gate in CritterGetTarget    */
    struct LookoutParam *waypoint; /* 0xAD4 original crit_inst.waypoint */
    struct Critter *child;     /* 0xAD8 sibling in active critter list          */
    struct Critter *parent;   /* 0xADC parent critter (NULL if root)           */
} Critter;                    /* size 0xAE0 (2784) */

/* -- module globals (GC GUNE5D) -- */
extern Critter gCritterPool[16];             /* 0x80241204 instance pool      */
extern struct CritterHeader *gCritterHeaders[9][6]; /* 0x8024C004 hdr table    */
extern s32 MaxCritInsts;                 /* 0x8034462C high-water count    */
extern s32 MaxCritMoves;
extern s32 MaxCritPatterns;
extern s32 MaxCritColnodes;
extern void *CritterFiles[4];
extern s32 SafeRocks[16];
extern f32 SafeRockActiveCounter[16];
extern f32 CritterPlayerNTargets[4];
extern s32 NumCritterInsts;
extern s32 NumCritterAnimInsts;
extern s16 CritterCounter;
extern s32 CritterFileNum;
extern s32 CritterNActivePlayers;
extern s32 SafeRockNum;
extern s32 SafeRockIdx;
extern s32 SafeRockHide;
extern f32 BossActivateTime;

/* Left out: CritterAnimInsts, CritterFileHdrs, CritterDoParticle,
 * CritterDoSfxSub, CritterInitSfx and CritterBGLoadFile are typed with
 * records critter.c defines for itself (CritterSubnode, CritterFileHeader,
 * CritterSfxRecord, its own MLFILE copy) and have no outside users.
 * CritterExpCollide(f32 *origin, f32 *forward, f32 radius, f32 dot,
 * f32 *contact, s32 timedId) is left out too: its one caller, sfx.c, calls it
 * unprototyped with an extra float argument. */

void CritterInit(void);

/* Score one critter, or select the nearest eligible root/child target. */
f32 CritterLineRootColSub(Critter *c, f32 *origin, f32 *forward,
                         f32 dotThresh, f32 limit, f32 *out);
Critter *CritterLineCollide(f32 *origin, f32 *forward, f32 dotThresh,
                           f32 limit, f32 *out, f32 *score);
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits);
void CritterWorldDamage(Critter *c, void *arg1, f32 *arg2, f32 *arg3);
s32 CritterNodeEnemyCollide(Critter *c, void *damageDef);
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage);
s32 CritterNodePlayerCollide(Critter *c, struct CritterDamageDef *damage,
                             s32 enabled);
void CritterAwardExp(int who, f32 amount);
void CritterDamagedPlayer(s32 slot, s32 id, f32 amount);
void CritterGetSingleTargetPlayer(Critter *c);
void CritterResolveMultipleTargets(Critter *obj);
void CritterGetTargetPlayers(Critter *c);
void CritterInsertTarget(Critter *c, CritterTargetInfo *target);
void *CritterMoveNodeCol(f32 radius, f32 height, f32 *origin,
                         f32 *destination, f32 *contact, s32 ignore,
                         s32 mode);
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip);
void CritterSetFxHitTime(f32 add, Critter *c, s32 id);
void CritterDoKnockback(Critter *c);
void CritterUpdateCounters(Critter *c);
s32 CritterGolemAI(Critter *c);
void CritterProcessSafeRocks(void);
void CritterDropItem(Critter *c);
void CritterRotate(Critter *c, CritterMove *move);
void CritterActivate(Critter *c, CritterMove *move, s32 frame);
void CritterGetNextMove(Critter *c);
void CritterLookForReady(Critter *c);
void CritterChildCriticalMove(Critter *c);
void CritterLookForCriticalMove(Critter *c);
void CritterChildGetPattern(Critter *c);
void CritterGetDoAction(Critter *c);
void CritterMoveDone(Critter *c, s32 moveIndex);
void CritterDoDamage(Critter *c, s32 action, s32 phase, s32 active);
s32 CritterDoTexmodNode(Critter *c, s32 action, s32 local, f32 *position);
Critter *CritterNewInst(s32 type, s32 sub, f32 (*mat)[4]);
void CritterAddHealthMeter(Critter *c);
void CritterInitInst(Critter *c, struct CritterHeader *hdr);
Critter *CritterEmptyInst(void);
void CritterDelInst(Critter *c);
void CritterUpdateSkinfx(Critter *c);
void CritterRemoveColnodeSub(Critter *c, mbnode *node, s32 mode);
void CritterInitColnodes(Critter *obj);
void CritterAddAnimInsts(Critter *c, f32 *matrix);
s32 CritterLoadDone(s32 maxBytes);
s32 CritterLoadStartNext(void);
void CritterLoadAllTypes(s32 arg0);
struct CritterHeader *CritterTypeLoaded(s32 type, s32 subtype);
void CritterAllocType(void *hdr, void *move, s32 arg);
void CritterLoadFinish(CritterPackedType *type);
void CritterInitAllMoves(void);
void CritterInitMoves(CritterPackedType *def);
void CritterInitHeader(void *hdr, void *file);
s32 SafeRockNearestTarget(s32 player);
s32 CritterGetTarget(Critter *c, f32 *out);
s32 CritterGetTargetSub(Critter *c, CritterTargetCriteria *criteria, s32 mode);
f32 CritterReCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, s32 target);
f32 CritterCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, f32 *target,
                      CritterTargetInfo *record);
s32 CritterMoveNodeColSub(Critter *c, f32 radius, f32 height,
                          f32 *offsetVec, f32 *lineStart, f32 *contact,
                          s32 first);
s32 CritterExpNodeColSub(Critter *c, f32 radius, f32 squaredExpand,
                         f32 height, f32 *origin, f32 *destination,
                         f32 *contact, s32 mode);
s32 CritterLineNodeColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 *delta, f32 radius, f32 dotThreshold);
s32 CritterNoHit(Critter *c, s32 id);
s32 CritterNoHitSub(Critter *c, s32 id);
s32 ProcessCritterList(void);
s32 CritterBossAI(Critter *c);
s32 CritterTranslate(Critter *c, CritterMove *move);
u32 CritterCopyAnim(Critter *c, CritterMove *move, s32 frame);
s32 CritterAnimInterrupt(CritterMove *a, CritterMove *b);
s32 CritterFindMoveType(Critter *c, s32 type, s32 mode);
s32 CritterDoSfx(Critter *c, s32 sfx, f32 *position, s32 parented, s32 parentSfxIndex);
s32 CritterLoadFile(const char *wad, const char *name);
void CritterInitGeo(Critter *c, f32 (*mat)[4], s32 arg2);
void NodeLookAtPos(void *obj, f32 *target, f32 *yaw, f32 *pitch, f32 rotLimitY,
                   f32 yawOfs, f32 rotLimitX, f32 pitchOfs);
void CritterAnimate(u8 *obj);
void CritterMoveSetup(u8 *arg0, u8 *arg1);
s32 ProcessCritter(Critter *c);
s32 CritterDamage(Critter *obj, f32 damage, s32 player, u32 flags, f32 *pos, f32 *dir, s32 mode);
s32 CritterDamagePlayer(s32 *arg0, u8 *arg1, u8 *arg2, s32 arg3, f32 *arg4, f32 hitTime, s32 arg5);
void CritterLookAtPlayer(u8 *obj, s32 *msg);
s32 CritterCollideWorld(Critter *c, f32 *delta);
s32 CritterCollidePlayers(u8 *arg0, f32 *arg1);
s32 CritterCollideEnemies(u8 *arg0, f32 *arg1);

#ifdef __cplusplus
}
#endif

#endif /* GAME_ENEMY_CRITTER_H */
