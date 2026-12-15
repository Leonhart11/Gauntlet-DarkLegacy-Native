/* game/enemy/critter.c: 0x80034cfc-0x80042394, merged from 82 single-function units.
 *
 * Built with cflags_demo + `-inline auto,deferred` (the sabishii draft flags).  With deferred
 * code generation the functions are emitted in reverse source order, so the functions
 * below appear last-address-first, after the shared types/declarations/BSS definitions.
 * Per-function pragmas are inert under deferred compilation and have been dropped.
 *
 * State: all functions byte-identical.  CritterSetDifficulty/ReleasePlayer are
 * plain statics on purpose: compiled early they pool 4.5f/-0.1f in the original order, and mwld strips them.
 */
#include "common.h"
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
/* ---- from game/critter.h ---- */
#ifndef GAME_CRITTER_H
#define GAME_CRITTER_H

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
struct MBObject;   /* include/game/mbobject.h; every handle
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
    struct MBObject *mbnode;  /* 0x06C OBJGRP.node -- the critter's model node */
    u8  _res070[4];           /* 0x070                                        */
    atree atree;              /* 0x074 crit_inst.atree (include/game/atree.h,
                               * 0x48): root@0x74, animinfo@0x78, nanodes@0xB0,
                               * firstanode@0xB4, anodeinfo@0xB8             */
    void *addaniminst;           /* 0x0BC aux node list head (node->next @0x50)   */
    struct MBObject *root;    /* 0x0C0 crit_inst.root -- animation root node   */
    struct MBObject *shadow;  /* 0x0C4 crit_inst.shadow                        */
    struct MBObject *headnode;/* 0x0C8 crit_inst.headnode (hdr->headidx)    */
    struct MBObject *eyenode;/* 0x0CC crit_inst.eyenode  (hdr->eyeidx)    */
    struct MBObject *movenode;  /* 0x0D0 crit_inst.movenode                      */
    struct MBObject *dmgdbgnode; /* 0x0D4 crit_inst.dmgdbgnode                    */
    u32  coldbgnode;          /* 0x0D8 emitter-present flag                    */
    struct MBObject *noskinfxnode;/* 0x0DC crit_inst.noskinfxnode (hdr->noskinfxidx) */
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
    struct MBObject *geometer_bar; /* 0x498 crit_inst.geometer_bar              */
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
void CritterInit(void);
extern s32 MaxCritInsts;                 /* 0x8034462C high-water count    */


/* Score one critter, or select the nearest eligible root/child target. */
f32 CritterLineRootColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 dotThresh, f32 limit, f32 *out);
Critter *CritterLineCollide(f32 *origin, f32 *forward, f32 dotThresh,
                           f32 limit, f32 *out, f32 *score);

#endif /* GAME_CRITTER_H */

/* ---- end game/critter.h ---- */
/* ---- from game/effect.h ---- */
#ifndef GAME_EFFECT_H
#define GAME_EFFECT_H

/* types.h: already included above */
/* game/atree.h: already included above */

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
/* ---- from game/mbobject.h ---- */
#ifndef GAME_MBOBJECT_H
#define GAME_MBOBJECT_H

/*
 * mbobject.h - Midway "MB" 2D/scene-graph record structs.
 *
 * The MB layer draws menu-board / HUD / billboard content through a small set
 * of fixed-pool record types: textured 2D sprites ("blits"), instanced screen
 * polygons ("poly instances" + their vertex arena), a deferred alpha-sort draw
 * queue, and the shared scene-graph node (mbnode) every drawable hangs off of.
 *
 * Layouts are the Xbox shell3D PDB structs (blitinst / polyinst / PolyVert /
 * polyheader / mbnode, in research/xbox_symbols/misc.h), each field verified
 * offset-for-offset against the GameCube DOL asm (dtk-extracted mb_blit.o /
 * mb_objects.o / mb_poly.o via tools/gdl/fnasm.py). The GC and Xbox record
 * layouts are identical; the one GC-only type is MBObjEntry (the 0x4C
 * alpha-sort queue entry, which has no Xbox PDB counterpart).
 *
 * Sources:
 *   research/xbox_symbols/misc.h:
 *     blitinst   Size=0x38 (Id=2170)   -> MBBlit
 *     polyinst   Size=0x24 (Id=3299)   -> PolyInstance
 *     PolyVert   Size=0x20 (Id=3336)   -> PolyVert
 *     polyheader Size=0x10 (Id=3339)   -> PolyHeader
 *     mbnode     Size=0x80 (Id=3249)   -> MBObject
 *     enum MBNODE_TYPE (Id near 15236) -> MBNodeType
 *   GC asm (offset verification, fnasm.py on the mb_* TUs):
 *     MBCreateBlit / MBNewObject / DrawSortObjectsSub / AddDistObject
 *     MBNewPoly / MBPolyInstUpdateTex / DoPolyInst
 *
 * NonMatching TUs that model these records inline today:
 *   src/game/mb/mb_blit.c    (MBBLIT / MBNODE)
 *   src/game/mb/mb_objects.c (MBObject / MBObjEntry)
 *   src/game/mb/mb_poly.c    (PolyVert / PolyInstance / PolyHeader / PolyContext)
 */

/* types.h: already included above */

struct MBBlit;
struct MBObject;
struct PolyVert;
struct PolyInstance;
struct PolyHeader;

/* Xbox: enum MBNODE_TYPE. The mbnode "type" byte (+0x52) selects both the
 * scene-graph behaviour and, for leaf nodes, which member of MBNodeData is
 * live. Verified in DrawSortObjectsSub (type read via lbz+extsb, compared to
 * 2 / 12 / 14) and in the MBNewNode(...) node-alloc calls across the MB TUs
 * (blit=13, object=2, poly=10). */
typedef enum MBNodeType {
    MB_EMPTY_NODE        = 0,
    MB_NULL_NODE         = 1,
    MB_OBJECT_NODE       = 2,
    MB_ALPHATREE_NODE    = 3,
    MB_NOALPHASORT_NODE  = 4,
    MB_DRAW_SPECIAL_NODE = 5,
    MB_MESH_OBJECT_NODE  = 6,
    MB_SORT_OBJECTS_NODE = 7,
    MB_DIST_OBJECTS_NODE = 8,
    MB_PSYS_DRAW_NODE    = 9,
    MB_POLY_NODE         = 10,
    MB_POLY_SHADOW_NODE  = 11,
    MB_OBJECT_BLIT_NODE  = 12,
    MB_BLIT_NODE         = 13,
    MB_PSYS_NODE         = 14,
    MB_FONT_NODE         = 15
} MBNodeType;

/*
 * One 2D blit (textured screen quad). Xbox: struct blitinst, Size=0x38.
 * GC-verified in MBCreateBlit: pool stride 56 (0x38), flags@0, tex@0x04=-1,
 * argb[4]@0x1C, prev@0x2C, next@0x30, node@0x34; the owning node's list head
 * lives in mbnode.data.blit (+0x70). flags bit1 (0x2) = live/removed marker
 * (tested via rlwinm.,30,30), bit6 (0x40) = hidden-from-window-reproject.
 */
typedef struct MBBlit {
    /* 0x00 */ u32 flags;
    /* 0x04 */ s32 tex_idx;          /* texture handle, init -1 */
    /* 0x08 */ s16 x;                /* screen x */
    /* 0x0A */ s16 y;                /* screen y */
    /* 0x0C */ u32 z;                /* depth / scale (fp -> u32) */
    /* 0x10 */ u16 width;
    /* 0x12 */ u16 height;
    /* 0x14 */ u16 s_left;           /* texcoord rect */
    /* 0x16 */ u16 s_right;
    /* 0x18 */ u16 t_top;
    /* 0x1A */ u16 t_bot;
    /* 0x1C */ u32 argb[4];          /* four corner colors, init 0x80808080 */
    /* 0x2C */ struct MBBlit* prev;
    /* 0x30 */ struct MBBlit* next;
    /* 0x34 */ struct MBObject* node;/* owning scene-graph (BLIT_NODE) */
} MBBlit;                            /* 0x38 */

/*
 * One screen-poly vertex. Xbox: struct PolyVert, Size=0x20.
 * GC-verified in MBNewPoly / MBPolyInstUpdateTex: arena stride 32 (0x20),
 * s@0x18 / t@0x1A written via sth, used@0x1C written via sth. pos[0..2] are
 * model-space x/y/z; pos[3] is the projection clip scratch (mb_poly's sClip).
 */
typedef struct PolyVert {
    /* 0x00 */ f32 pos[4];           /* model-space xyz + clip-w scratch */
    /* 0x10 */ u16 x;                /* projected screen x (12.4) */
    /* 0x12 */ u16 y;                /* projected screen y (12.4) */
    /* 0x14 */ u32 z;                /* projected screen z / clip flag */
    /* 0x18 */ u16 s;                /* texcoord s (fixed point) */
    /* 0x1A */ u16 t;                /* texcoord t (fixed point) */
    /* 0x1C */ u16 used;             /* 1 = active vertex */
    /* 0x1E */ u16 dummy;
} PolyVert;                          /* 0x20 */

/*
 * One poly instance (tri/quad). Xbox: struct polyinst, Size=0x24.
 * GC-verified in MBNewPoly / DoPolyInst: nverts@0 read via lha (signed),
 * hide@0x02 read via lhz (UNSIGNED - so u16, matching prior matching-work
 * notes), tex@0x04, argb@0x08, zmod@0x0C / dzmod@0x0E stored via sth,
 * vertidx@0x10, verts@0x14, prev@0x18, next@0x1C, header@0x20.
 * (mb_poly.c's reconstruction labelled 0x0C/0x0E "texW"/"span"; the
 *  authoritative PDB names are zmod/dzmod, and DoPolyInst uses dzmod as the
 *  running tex/z-offset advance.)
 */
typedef struct PolyInstance {
    /* 0x00 */ s16 nverts;           /* vertex count: 3=tri, 4=quad */
    /* 0x02 */ u16 hide;             /* nonzero = hidden */
    /* 0x04 */ s32 tex_idx;          /* texture id, -1 = none */
    /* 0x08 */ u32 argb;             /* packed color */
    /* 0x0C */ s16 zmod;             /* z-sort modifier */
    /* 0x0E */ s16 dzmod;            /* delta-z / draw advance */
    /* 0x10 */ s32 vertidx;          /* first vertex index in the arena */
    /* 0x14 */ struct PolyVert* verts;
    /* 0x18 */ struct PolyInstance* prev;
    /* 0x1C */ struct PolyInstance* next;
    /* 0x20 */ struct PolyHeader* header;
} PolyInstance;                      /* 0x24 */

/*
 * Poly-instance list header + its vertex arena. Xbox: struct polyheader,
 * Size=0x10. GC-verified in MBCreatePolyHeader / MBNewPoly: polys@0 (list
 * head), vertlist@0x04 (base into the shared vertex pool), maxverts@0x08,
 * numverts@0x0C.
 */
typedef struct PolyHeader {
    /* 0x00 */ struct PolyInstance* polys;
    /* 0x04 */ struct PolyVert* vertlist;
    /* 0x08 */ s32 maxverts;
    /* 0x0C */ s32 numverts;
} PolyHeader;                        /* 0x10 */

/*
 * Leaf-node payload union at mbnode+0x70. Xbox: mbnode.data is a union of
 * { polyheader* poly; blitinst* blit; PSYS* psys; }. On GC an OBJECT_NODE
 * stores its resolved rom-object/texture pointer in the same slot (mb_objects
 * derefs it at +4 / +8), so a generic member is included for that case.
 */
typedef union MBNodeData {
    struct PolyHeader* poly;         /* POLY_NODE / POLY_SHADOW_NODE */
    struct MBBlit*     blit;         /* BLIT_NODE / OBJECT_BLIT_NODE list head */
    void*              psys;         /* PSYS_NODE */
    void*              romobj;       /* OBJECT_NODE resolved rom object/texture */
} MBNodeData;

/*
 * The shared MB scene-graph node. Xbox: struct mbnode, Size=0x80.
 * Every drawable (object, blit list, poly list, particle system) is an mbnode;
 * mb_objects.c calls it "MBObject", mb_blit.c "MBNODE", mb_poly.c "PolyContext"
 * - they are the same 0x80 record viewed through different leaf payloads.
 * GC-verified in MBNewObject / DrawSortObjectsSub / AddDistObject:
 *   type@0x52 (signed byte: MBNodeType), zsort_add@0x54, flags@0x60,
 *   index@0x6C, data@0x70.
 */
typedef struct MBObject {
    /* 0x00 */ f32 mat[4][4];        /* local transform */
    /* 0x40 */ f32 scale[4];
    /* 0x50 */ u16 id;
    /* 0x52 */ s8  type;             /* MBNodeType */
    /* 0x53 */ u8  alpha;
    /* 0x54 */ f32 zsort_add;        /* per-node sort-key bias */
    /* 0x58 */ u32 texaltidx;
    /* 0x5C */ s16 texchangeidx;
    /* 0x5E */ u8  tex_shift_idx;
    /* 0x5F */ u8  extra_byte;
    /* 0x60 */ u32 flags;            /* draw / category flag bits */
    /* 0x64 */ u32 color;
    /* 0x68 */ s16 zmod;
    /* 0x6A */ s16 ambient_add;
    /* 0x6C */ u32 index;            /* rom object index / node index */
    /* 0x70 */ MBNodeData data;      /* leaf payload (poly/blit/psys/romobj) */
    /* 0x74 */ struct MBObject* parent;
    /* 0x78 */ struct MBObject* child;
    /* 0x7C */ struct MBObject* next;
} MBObject;                          /* 0x80 */

/*
 * One deferred alpha-sort draw-queue entry. GC-only (no Xbox PDB struct):
 * the psys/dist/sort queues in mb_objects.c are fixed arrays of this record.
 * GC-verified in AddDistObject: array stride 76 (0x4C); key@0x40 (float),
 * obj@0x44, page@0x48; CopyMat4(mtx, e) fills the 0x40-byte transform.
 */
typedef struct MBObjEntry {
    /* 0x00 */ f32 mtx[16];          /* 4x4 transform */
    /* 0x40 */ f32 key;              /* sort key (camera distance / explicit z) */
    /* 0x44 */ struct MBObject* obj;
    /* 0x48 */ u32 page;             /* blit / texture page */
} MBObjEntry;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */
/* ---- from game/ml_mem.h ---- */
#ifndef GAME_ML_MEM_H
#define GAME_ML_MEM_H

enum FinfoState {
    FINFO_FREE = -1,
    FINFO_IN_USE = 0,
    FINFO_READY = 1,
    FINFO_USER = 2
};

enum FileCmds {
    FILE_OPENING = 0,
    FILE_READING = 1
};

/* Xbox fileinfo field names and types, checked against StartFileRead's
 * stores and do_threaded_io's loads. The callback at +0 is only stored on
 * GC; keep the existing opaque callback API pending shared declaration
 * recovery, rather than claiming the Xbox function-pointer signature here. */
typedef struct fileinfo {
    /* 0x000 */ void* complete;
    /* 0x004 */ char* destbuf;
    /* 0x008 */ int destbufsize;
    /* 0x00C */ int bytes_read;
    /* 0x010 */ enum FinfoState done;
    /* 0x014 */ enum FileCmds cmd;
    /* 0x018 */ int file_len;
    /* 0x01C */ int fd;
    /* 0x020 */ char filename[256];
    /* 0x120 */ int compressed;
    /* 0x124 */ char* comp_buff;
    /* 0x128 */ int decomp_size;
} MLFILE; /* 0x12C */

#endif

/* ---- end game/ml_mem.h ---- */
/* ---- from game/player.h ---- */
#include "game/player.h"

/* ---- end game/player.h ---- */
/* ---- from game/worldobj.h ---- */
#ifndef GAME_WORLDOBJ_H
#define GAME_WORLDOBJ_H

/* types.h: already included above */

/* WorldObj - one node in the Gauntlet world scene-graph (Xbox "WORLD.OBJ").
 *
 * Authoritative field names + offsets come from the Xbox shell3D.pdb dump:
 *   research/xbox_symbols/misc.h  ->  "struct worldobj // Size=0x3c (Id=3253)".
 *
 * Every offset below was re-verified against the GameCube (GUNE5D) DOL asm of
 * src/game/world/world.c (WorldObjGetAllFlags, NewWorldObject, CreateWorldNode,
 * FindWORLDOBJ) via tools/gdl/fnasm.py.  The GC layout is identical to the Xbox
 * layout - same fields, same offsets, same 0x3C stride (CreateWorldNode/
 * FindWORLDOBJ index the array with `mulli ...,60`).
 *
 * GC vs Xbox notes:
 *   - flags lives at 0x10 on BOTH targets (an earlier work-order guess of
 *     "flags@0" was wrong; asm reads `lwz r0,16(r3)`).
 *   - src/game/world/world.c's local struct named 0x2C "child" and 0x2E
 *     "sibling"; that is inverted.  The asm shows 0x2E is recursed into with the
 *     current node passed as parent (= childidx) while 0x2C is iterated at the
 *     same tree level (= nextidx), matching the authoritative Xbox names used
 *     here: nextidx@0x2C, childidx@0x2E.
 *   - The struct is fully packed on both targets: every field is naturally
 *     aligned and contiguous, so no explicit padding members are required.
 */

struct mbnode; /* g3d/mb display node (opaque here) */

typedef struct worldobj {
    char           desc[16];       /* 0x00 name / strcmp key ("PSYS" etc.)    */
    s32            flags;          /* 0x10 object flag word                    */
    s16            triggertype;    /* 0x14                                     */
    s8             triggerstate;   /* 0x16                                     */
    s8             ptriggerstate;  /* 0x17 previous trigger state             */
    struct worldobj* parent;       /* 0x18 parent link (OR'd by GetAllFlags)  */
    f32            pos[3];         /* 0x1C x, y, z                            */
    struct mbnode* nodeptr;        /* 0x28 g3d display node                    */
    s16            nextidx;        /* 0x2C next-sibling index (-1 = none)      */
    s16            childidx;       /* 0x2E first-child index (-1 = none)       */
    f32            rad;            /* 0x30 bounding radius                     */
    s8             checked;        /* 0x34 traversal visited flag             */
    s8             nocol;          /* 0x35 no-collision flag                   */
    s16            nctris;         /* 0x36 collision triangle count           */
    s32            ctriidx;        /* 0x38 collision triangle index           */
} WorldObj;                        /* sizeof == 0x3C                          */

#ifdef __MWERKS__
/* offset-exact size guard (included by world.c and enemy.c) */
typedef char _worldobj_size_check[sizeof(WorldObj) == 0x3C ? 1 : -1];
#endif

#endif /* GAME_WORLDOBJ_H */

/* ---- end game/worldobj.h ---- */
/* ---- from game/worldcol.h ---- */
#ifndef GAME_WORLDCOL_H
#define GAME_WORLDCOL_H

/* Deliberately dependency-free: worldcol.c predates types.h and declares
 * its own primitives, and porting it onto types.h moves bytes (`s32` as
 * `signed long` instead of `signed int` rewrites 96 words of WorldCollide
 * with no size change).  So this header only names f32/s32 and takes the
 * surface object as an opaque `struct worldobj*`; every other includer
 * already pulls types.h and game/worldobj.h for the complete type. */
struct worldobj;

/*
 * worldcol.h -- the world-collision probe result record.
 *
 * FloorCollide()/FloorPos() (src/game/world/worldcol.c) fill this record and
 * every mover reads it out of the shared instance gFloorCollisionResult
 * (0x8023CAE0).  The layout below is established entirely from GameCube
 * accesses; no positional PDB match was found for it, so no PDB name is
 * claimed for the record or its fields.
 *
 * Proving accesses, owning TU first:
 *   worldcol.c FloorPos      passes `(f32*)&gFloorCollisionResult` straight to
 *                            WorldCollide as the output matrix, and returns
 *                            the f32 at +0x34 as the floor height.
 *   worldcol.c FloorCollide  clears the word at +0x44 before probing, and
 *                            takes the record by pointer (`FloorCollisionResult*
 *                            result`), so it is one record and not a bare array.
 *   worldcol.c WorldCollide  +0x738/+0x73C load col_dist with lfs and
 *                            store it at result+0x40 with stfs. WorldObjCollide
 *                            +0x364..+0x384 keeps the smaller CTriListCollide
 *                            return there. This is a float selection score,
 *                            not an integer: it can be a weighted squared
 *                            distance or the early-hit zero. hitScore is a
 *                            descriptive name, not a recovered original name.
 *   sfx.c                    CopyMat4(gFloorCollisionResult, mat) -- a full
 *                            0x40-byte 4x4 matrix starts at +0x00.
 *   critter.c                CopyMat3((f32*)gFloorCollisionResult, c->shadow)
 *                            copies the first three rows into a shadow node's
 *                            mat, then overwrites row 3 with the critter
 *                            position -- so rows 0..2 are the basis and row 3
 *                            is the contact point.
 *   pmotion.c                reads +0x30 as x and +0x38 as z beside +0x34 as y
 *                            (the same row 3), and dereferences +0x44 as an
 *                            object pointer: `*(u32*)(*(u32*)(base + 68) + 16)`
 *                            is worldobj.flags at +0x10.
 *   critter.c                reads +0x44 then `surface[0x16]` (s8) and
 *                            `*(u8**)(surface + 0x18)` -- worldobj.triggerstate
 *                            and worldobj.parent, at the right width and sign.
 *   pmotion.c                compares +0x44 against `(WorldObj*)motion->floor_obj`,
 *                            which fixes the pointee type independently.
 *
 * So the floor height is mtx[3][1]; `floorY` is kept as the spelling the movers
 * already use, via the row-3 member, rather than as a separate field.
 */

typedef struct FloorCollisionResult {
    /* 0x00 */ f32 mtx[4][4]; /* rows 0..2 surface basis, row 3 contact point */
    /* 0x40 */ f32 hitScore;  /* selected collision score; valid with obj    */
    /* 0x44 */ struct worldobj* obj; /* surface owner; NULL == no floor     */
} FloorCollisionResult;       /* size 0x48                                   */

#endif /* GAME_WORLDCOL_H */

/* ---- end game/worldcol.h ---- */

/* auto/text_80034F60.c: CritterCollideItems from sabishii-bit's draft of CritterCollideItems (game/enemy/critter.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * critter.c -- GCN CRITTER.OBJ.
 *
 * The critter behavior/load object between CONTROLS.OBJ and the sound-manager
 * object.  Critters are the large, scripted, multi-part creatures (golems,
 * bosses, generals) distinct from the swarm-style Enemy record.
 *
 * Bodies are transcribed from the GC (GUNE5D) DOL asm (tools/gdl/fnasm.py) with
 * Ghidra structure hints; function names are recovered from the Xbox
 * CRITTER.OBJ roster where cross-version behavior makes the mapping clear.
 * Deferred compilation plus definition order reproduces the native BSS
 * layout and pooled addressing. Physical source order is reconstructed,
 * not authenticated by an original GC source listing.
 * Every target function now has a translated body; remaining work is compiler
 * matching and replacing raw field offsets with recovered structures.
 *
 * .text       0x80034CFC..0x80042394
 * .rodata     0x801120E0..0x80112360
 * .data       0x8011AEA0..0x8011AF44
 * extab       0x80005CE0..0x80005F30
 * extabindex  0x800093A0..0x80009718
 */

#define offsetof(type, memb) ((u32) & ((type*)0)->memb)


/* -- atreeheader (misc.h, 0x38): the per-model animation-tree header that
 *    CritterPackedType.atree points at.  game/effect.h already forward-
 *    declares `struct atreeheader` (it types EffectHeader.atree) but never
 *    completes it, so the body is completed here, in the only TU that reaches
 *    into it.  GC-VERIFIED: CritterInitColnodes calls
 *    AtreeFindNodeIdx(atc+0xC, atc+0x10, name, 0x10) -- a find-node-by-name
 *    over a nodeinfo array of numnodes entries -- which pins nodeinfo@0x0C
 *    (pointer, lwz) and numnodes@0x10 (s32, lwz).  The remaining fields are
 *    Xbox-PDB reference only and are unreferenced by this TU. -- */
struct atreeheader {
    void *seq;               /* 0x00 atreeseq* sequence table  (PDB ref)   */
    void *animheader;        /* 0x04                           (PDB ref)   */
    void *oanimheader;       /* 0x08                           (PDB ref)   */
    void *nodeinfo;          /* 0x0C GC-verified: AtreeFindNodeIdx arg 0   */
    s32 numnodes;            /* 0x10 GC-verified: AtreeFindNodeIdx arg 1   */
    s32 numseqs;             /* 0x14                           (PDB ref)   */
    char prefix[30];         /* 0x18                           (PDB ref)   */
    s16 model;               /* 0x36                           (PDB ref)   */
};                           /* size 0x38 */

/* -- CritterDamageDef (0x50): the file->damage[] action-descriptor record,
 *    a type-tagged union read by CritterFirePlayerCollide/
 *    CritterNodePlayerCollide/CritterDamagePlayer (ray and melee damage
 *    delivery) and by CritterDoTexmodNode/CritterDoSfx's switch(desc->type)
 *    (visual/sound payload playback for the same table).  This reconciles
 *    two earlier partial reconstructions that disagreed at 0x2C ("damage" in
 *    one, "damageRadius" in the other, flagged 2026-08-30): three independent
 *    consumers (CritterDamagePlayer, CritterNodePlayerCollide, and
 *    CritterDoTexmodNode's coin-spawn path) all compute
 *    `field * gCurLevel->0xBC`, the project's standard damage-scale formula,
 *    from this offset -- "damage" is correct, "damageRadius" described only
 *    its secondary reuse as a node-collide proximity radius in
 *    CritterNodePlayerCollide.  flags@0x04/damage@0x2C/sfx@0x42 are the
 *    pre-existing, already-matched typed member names and keep their exact
 *    offset+type so CritterDamagePlayer's codegen is unaffected; every other
 *    field is new evidence from the CritterInitHeader swap loop plus its
 *    downstream readers (CritterFirePlayerCollide, CritterNodePlayerCollide,
 *    CritterDoTexmodNode, CritterDoSfx, CritterInitColnodes's
 *    ColDescriptor.sfxIndex indirection). -- */
typedef struct CritterDamageDef {
    s16 type;                /* 0x00 switch(desc->type) discriminant in CritterDoTexmodNode */
    s16 flags;       /* 0x02 bit tests: 0x4000/0x1000/0x2000/0x800/0x40/8/4/1 */
    u32 dmgtype;               /* 0x04 OR'd into damage_player's mode flags; also read as
                               * a DMG_TYPE-tagged bitfield (0x00020000/0x04000000) in
                               * CritterDoTexmodNode */
    f32 hitrad;             /* 0x08 hit cylinder radius (scaled by mbnode/body scale) */
    f32 radius;         /* 0x0C max fire distance / ray-collide extent   */
    f32 minrad;          /* 0x10 min fire distance   */
    f32 angle;                    /* 0x14 fire direction yaw offset */
    f32 arc;                     /* 0x18 Effects[].mindp min dot-product/cosine threshold
                                     * (also acosf'd directly at one CritterDoTexmodNode site) */
    f32 pitch;                    /* 0x1C fire direction pitch offset */
    f32 offset[3];                  /* 0x20 muzzle/node offset (MulVecMat3 input) */
    f32 amount;                       /* 0x2C damage amount, x gCurLevel->0xBC (see banner);
                                        * reused directly as a node-collide radius by
                                        * CritterNodePlayerCollide */
    f32 speed_min;                       /* 0x30 CritterDoTexmodNode coin-spawn speed lerp lo */
    f32 speed_max;                         /* 0x34 coin-spawn speed lerp hi */
    f32 weight;                            /* 0x38 CalcTargetDir/SfxSetPhysics gravity-or-weight arg */
    f32 duration;                           /* 0x3C SfxSetMorph time (fallback if <= 0) */
    s16 fxidx;                               /* 0x40 primary trigger index into file->sfx[]
                                                  * (CritterDoSfx(c, desc+0x40, ...)) */
    s16 hitfxidx;                                      /* 0x42 secondary/hit index into file->sfx[]
                                                     * (CritterDamagePlayer.sfx; also
                                                     * ColDescriptor.sfxIndex -> desc+0x40/42/44/46
                                                     * batch in CritterInitColnodes) */
    s16 loopfxidx;                            /* 0x44 index into file->sfx[]+8 (morph target) */
    s16 endfxidx;                                    /* 0x46 index into file->sfx[]+8 (morph shape) */
    f32 dyaw;                                       /* 0x48 random yaw jitter range (Random()) */
    f32 dummy2;                                             /* 0x4C crit_damage.dummy2 -- no GC consumer */
} CritterDamageDef;                  /* size 0x50 (== Xbox PDB crit_damage) */

/* -- CritterColDescriptor (0x50): the type-table record CritterHitNode's
 *    descriptor points at once resolved by CritterInitColnodes.  Verified
 *    against CritterInitColnodes, CritterCollideWorld and CritterCollideItems
 *    (flags@0x10 bit 8, radius@0x2C used identically in both). -- */
typedef struct CritterColDescriptor {
    char node[0x10];   /* 0x00 the node's model-object name, NUL-terminated.
                            * FILE EVIDENCE: DRAGON.WAD NODE records 1 and 2 hold
                            * "NODE#00" and "NODE#06" here (build/a_lane/a_dump.py
                            * DRAGON.WAD NODE), and CritterDamage passes this
                            * address straight to sprintf("%sD%s", desc->prefix,
                            * node->descriptor) to build the broken-part object
                            * name -- so offset 0 is text, not padding.        */
    s16 flags;             /* 0x10 bit 0x8 = enabled for wall/item collide checks */
    s16 destroyidx;           /* 0x12 index into file->damage[] (CritterInitColnodes) */
    s16 nodeidx;           /* 0x14 attach-node lookup index (>=0 == direct)      */
    s16 zmod;           /* 0x16 MBTreeSetZsortAdd priority                    */
    f32 maxdist;     /* 0x18 CritterLineRootColSub rejects the node past
                                * this range (<=0 == uncapped); shipped 0.0 / 20.0 */
    f32 priority;        /* 0x1C CritterLineRootColSub score denominator
                                  * `nd / (scale * (dot - thresh))`; shipped 1.0/10.0 */
    f32 offset[3];           /* 0x20 dmg-fx circle add position/offset            */
    f32 rad;                 /* 0x2C wall/item collide radius (DRAGON NODE#00
                                 * carries 4.0 next to its own " rad 4.0" note)     */
    char flashnode[0x10];             /* 0x30 attach spec: an atree node name, or '+'/'-'
                                  * plus a digit meaning "walk N child/parent links"
                                  * (shipped "-1", "-3")                             */
    f32 damagemul;               /* 0x40 per-node incoming-damage multiplier
                                    * (CritterDamage: `damage *= desc->damageScale`);
                                    * shipped 1.0                                     */
    f32 maxdamage;               /* 0x44 per-node health-decay multiplier             */
    u8 _pad48[8];
} CritterColDescriptor;

/* -- CritterSfxRecord (0x50): one entry of a loaded type's file->sfx[] table,
 *    resolved lazily and recursively by CritterInitSfx, then triggered by
 *    CritterDoSfx/CritterDoSfxSub/CritterDoParticle.  The 0x20-0x30 text run
 *    was over-claimed as one 0x24-byte snddesc by an earlier pass; the swap
 *    loop proves 0x30-0x44 are five real floats (CritterDoSfx reads
 *    entry+0x30/34/38 as a color[3] scaled by node scale), so snddesc is the
 *    16 bytes at 0x20 only. -- */
typedef struct CritterSfxRecord {
    u32 flags;              /* 0x00 texture/effect kind bits (& 0x0F000100 branch)   */
    s32 nextfxidx;           /* 0x04 next linked sfx-record index (-1 == none)        */
    s32 sfxidx;            /* 0x08 cached texmod/texture id (<0 == unresolved); also
                                * read as an effect id by CritterDoSfxSub               */
    s32 sndidx;                /* 0x0C cached audio sound id (<0 == unresolved)         */
    char fxdesc[0x10];              /* 0x10 texmod/effect name                               */
    char snddesc[0x10];            /* 0x20 sprintf format string keyed by level (CORRECTED
                                      * from 0x24: swap evidence puts real floats at 0x30) */
    f32 offset[3];                     /* 0x30 CritterDoSfx: RGB scaled by node scale        */
    f32 maxlen;                           /* 0x3C particle lifetime (CritterDoParticle etime)/
                                          * StartFXSub duration (CritterDoSfxSub)             */
    f32 rate;                             /* 0x40 particle emission rate scale (also read as
                                            * skinValue in the 0x100-flag SetSkinFX branch)   */
    s16 zmod;                      /* 0x44 InitCustomEffect param a                        */
    s16 alphamod;                        /* 0x46 InitCustomEffect param b                        */
    u32 color;                        /* 0x48 MBTreeSetColor RGBA (sentinel 0xFFFFFFFF == none) */
    f32 scale;                              /* 0x4C uniform Effects[].node scale (CritterDoSfxSub) */
} CritterSfxRecord;                      /* size 0x50 */

typedef struct CritterPattern {
    u8 _pad00[0x10];
    s16 flags;
    s16 priority;              /* 0x12 swapped s16, no consumer found in this TU */
    f32 interval;
    u8 _pad18[8];
    s16 moveidx[8];         /* 0x20 the pattern's move-index chain, -1 padded.
                             * FILE EVIDENCE (build/a_lane/a_dump.py CHIMERA.WAD
                             * PTRN): every shipped record holds eight halfwords
                             * here, e.g. {6, 6, -1, -1, -1, -1, -1, -1} and
                             * {9, 10, -1 x6}; CritterInitHeader's swap loop
                             * walks exactly 8 of them from 0x20, and the Xbox
                             * PDB crit_pattern carries s16 moveidx[8] at 0x20.
                             * The two readers index it as [patidx + 1], which
                             * is the same address the earlier `move` +
                             * `sequence[7]` split produced. */
    CritterTargetCriteria vis; /* 0x30 CritterChildCriticalMove's
                                    * CritterGetTargetSub(c, pattern+0x30, 0)
                                    * arg -- same block as CritterMove.target */
} CritterPattern;

/* (A second, partial reconstruction of the type header -- CritterWorldHeader,
 *  used by the collide family -- was reconciled into CritterPackedType below:
 *  flags->flags@0x5C, radius@0x78, rad@0x7C, y_offset@0xB0,
 *  damageScale@0xB8, hitNodeCount->ncolnodes@0x118 all agreed byte-for-byte,
 *  and CritterPackedType is the GC-evidence winner: self-consistent to 0x140,
 *  the container->types[] stride, and equal to the Xbox PDB crit_type size.) */

extern Player gPlayers[4];        /* 0x80275AE0 player records (gPlayerRecords) */

/* -- module-local sbss variables -- */
/* Five independent counters at 0x80344628..0x8034463C. GC word accesses
 * and the Xbox CRITTER records agree on int widths: private crit_debug,
 * then public MaxCritInsts/MaxCritMoves/MaxCritPatterns/MaxCritColnodes.
 * Explicit zero definitions retain this order before the private loader
 * pointer; tentative definitions are deferred behind private storage. */
static s32 crit_debug;
s32 MaxCritInsts = 0;
s32 MaxCritMoves = 0;
s32 MaxCritPatterns = 0;
s32 MaxCritColnodes = 0;

extern f32   gClockFrameStep;         /* 0x80344590 frame delta                     */
extern f32   shrink_scale;            /* boss/player damage scaling gate             */
extern s32   gCurWorldIdx;
extern void *gMBPostSceneRoot;
/* Original file-static rolling ID; GC stores a halfword at 0x80343BE8. */
static u16 CritterNewID = 1;
extern volatile f32 gGameTime;   /* 0x80344594 shared game-time / fade base   */
extern f32   gClockTime;
extern Effect Effects[];
extern void  MBPsysSetEVolume(void *psys, f32 a, f32 b);
extern void  MBPsysSetPParm(void *psys, s32 n, f32 a, f32 b, f32 c, f32 d);

/* -- external helpers -- */
extern void *AllocFile(const char *wad, const char *name);
extern s32   AddExp(s32 player, s32 amount, s32 kind);
extern void  HealthMeterUpdate(f32 value, s32 meter);
extern void *memset(void *dst, int c, u32 n);
extern void *memcpy(void *dst, const void *src, u32 n);
extern void  ErrorPrintf(const char *fmt, ...);
extern void  FatalError(const char *msg, int code);
extern void  MBRemoveNode(void *node, s32 kind);
extern void  MBSetObject(MBObject *node, s32 object);
extern s32   GetWorldMat(void *node, f32 *matrix, f32 *offset);
extern void  GetYawPitch(const f32 *vector, f32 *yaw, f32 *pitch);
extern void  ExtractPYR(void *matrix, f32 *angles);
extern void  CreatePYRMatrix(void *matrix, const f32 *angles);
extern s32   HealthMeterStart(void *header, s32 x, s32 y, s32 width,
                              s32 height, s32 style, f32 health);
extern void *AtreeMatch(void *header, const char *name, s32 report);
extern void *AtreeInit(void *header, void *tree, s32 flags, s32 size);
extern void  MBNodeSetParent(void *node, void *parent);
extern void  MBTreeSetFlags(void *node, u32 flags, s32 mode);
extern void  MBTreeSetAltTex(void *node, u32 mask, u32 texture, s32 mode);
extern void  MBTreeSetAmbientAdd(void *node, s32 value, s32 mode);
extern void  MBTreeSetZsortAdd(void *node, s32 value, s32 mode);
extern void *AtreeFindNode(void *tree, const char *name, s32 length);
extern s32   AtreeFindNodeIdx(void *tree, s32 count, const char *name,
                              s32 length);
extern void  AtreeNodeSetParent(void *node, void *parent, void *root,
                                s32 reparent);
extern void  SfxDeleteParented(void *sfx, s32 a, s32 b);
extern void  BossDeath(void);
extern void  del_target(void *mtx);
extern void  AtreeDelete(void *handle);
extern s32   CollectSafeRocks(s32 *out, s32 max, s32 flags);
extern void  SafeRockActivate(s32 index);
extern u32   RandInt(u32 limit);
extern s32   NextGridEnemy(void);
extern void  StartEnemyGrid(f32 *position, f32 radius);
extern s32   CritterColItem(Critter *c, Item *item);
extern f32   ItemCollSub(Item *item, f32 *nodepos, f32 *center, f32 *out,
                         f32 radius, f32 height);
struct Item;
extern f32   DamageItem(struct Item *item, f32 damage, s32 flags, s32 owner);
extern s32   NextGridItem(void);
extern void  StartItemGrid(f32 *position, f32 radius);
extern void  MulVecMat3(const f32 *vector, f32 *out, const f32 *matrix);
extern void  MulVecMat4(const f32 *vector, f32 *out, const f32 *matrix);
extern void  MulBodyVecMat4(const f32 *vector, f32 *out, const f32 *matrix);
extern s32   LineCylinderCollide(f32 *p1, f32 a, f32 b, f32 *p2, f32 *dest,
                                 f32 *contact, s32 flag);
extern void  damage_enemy(void *enemy, s32 a, s32 b, f32 radius, void *p1,
                          void *p2, s32 c);
extern s32   time_stop_active;
extern s32   damage_player(s32 player, f32 damage, s32 mode, u32 flags,
                           f32 *direction);
extern f32   NormalVector(f32 *vector);
extern f32   NormalVector2D(f32 *vector);
extern u32   WorldObjGetAllFlags(void *object);
extern f32   SlowNormalVector(f32 *vector);
extern f32   fqdist(f32 x, f32 z);
extern s32   ItemLineCollide(f32 radius, f32 *from, f32 *to,
                         f32 *limitPosition, s32 stopAtFirst);
extern void  ProcessSkinFX(f32 *state, void *root, void *node);
extern void *MBNewNode(void *parent, const f32 *matrix, s32 mode);
extern void  CopyMat3(const f32 *src, f32 *dst);
extern void  CopyMat4(const f32 *src, f32 *dst);
extern void  MulVec4Mat3(const f32 *src, f32 *dst, const f32 *matrix);
extern void  UnparentMatrix(void *node, f32 *matrix);
extern void *enemy_root_node;
extern s32   gBossType;
extern s32   gFrameTicks;
extern u32   gWhiteTex;
/* -- CritterSubnode (0x54): one auxiliary animation tree attached to a
 *    critter instance.  The record opens with a whole atree, which is why
 *    AtreeInit/AtreeDelete/AnimateATree are handed the record base. -- */
typedef struct CritterSubnode {
    /* 0x00 */ atree atree;
    /* 0x48 */ struct MBObject *root;
    /* 0x4C */ u8 _pad4C[4];
    /* 0x50 */ struct CritterSubnode *next;
} CritterSubnode;              /* size 0x54 */

/* CritterInit clears one 84-byte record; CritterAddAnimInsts rejects index 1. */
/* Original file-private descriptor for the in-flight model load. */
static struct CritterDescriptor *crit_load_desc;
/* File-private asynchronous animation request (Xbox CRITTER.OBJ atree_finfo). */
static MLFILE *atree_finfo;
/* Resumable collision scan: original private crit_colidx / crit_skipcol. */
static int crit_colidx;
static Critter *crit_skipcol;
extern s32  *gLevelEnemyDesc[8];         /* 0x8025776C item/def pointer table          */
extern void *gWorldData;              /* 0x80344838 world data record                */
extern s32   FileSize(char *name, const char *wad);
extern MLFILE *StartFileRead(char *name, char *wad, int mode, int size,
                             char *dest, void *callback);

/* -- CritterFileHeader: the runtime record for one loaded CRITTER wad.  The
 *    eight (count, pointer) pairs are the wad's eight sections, filled by
 *    MBGetFromWad from the file's own trailing directory.  FILE EVIDENCE
 *    (build/a_lane/a_wad.py over all 18 orig/GUNE5D/Gauntlet/CRITTER/*.wad):
 *    the container is `u32 dirOffset; u32 sectionCount; u32 0; u32 0;` then the
 *    payloads back to back, then sectionCount 16-byte directory entries
 *    `char tag[4] (stored reversed); u32 offset; u32 count; u32 count`.  Every
 *    file's section extents divide exactly by these strides, which is what
 *    types the pointers below:
 *      SFXX 0x50 CritterSfxRecord      DAMG 0x50 CritterDamageDef
 *      DESC 0x30 CritterDescriptor     ADDA 0x30 CritterAddAnim
 *      NODE 0x50 CritterColDescriptor  MOVE 0x90 CritterMove
 *      PTRN 0x50 CritterPattern        TYPE 0x140 CritterPackedType
 *    (e.g. DRAGON.WAD: SFXX@0x10 x21, DAMG@0x6A0 x17, DESC@0xBF0 x1,
 *    ADDA@0xC20 x0, NODE@0xC20 x8, MOVE@0xEA0 x41, PTRN@0x25B0 x0,
 *    TYPE@0x25B0 x1, directory at 0x26F0 -- each section ends exactly where
 *    the next begins.)  No stride is inferred from spacing alone: the
 *    directory states each section's start and count independently. -- */
typedef struct CritterFileHeader {
    s32 initialized;
    s32 wad[3];
    s32 ncrittypes;
    CritterPackedType *crittypes;
    s32 ncritdesc;
    CritterDescriptor *critdesc;
    s32 naddanim;
    struct CritterAddAnim *addanim;
    s32 nmoves;
    CritterMove *moves;
    s32 npatterns;
    CritterPattern *patterns;
    s32 ncolnodes;
    CritterColDescriptor *colnodes;
    s32 ndamage;
    CritterDamageDef *damage;
    s32 nsfx;
    CritterSfxRecord *sfx;
} CritterFileHeader;

/* Independent CRITTER arrays, corroborated by Xbox/PS2 records.
 * GC accesses determine each extent and binding; they are not one struct. */
extern struct CritterHeader *gCritterHeaders[9][6];
extern CritterSubnode CritterAnimInsts[1];
extern CritterFileHeader CritterFileHdrs[4];
extern void *CritterFiles[4];
extern s32 SafeRocks[16];
extern f32 SafeRockActiveCounter[16];
extern f32 CritterPlayerNTargets[4];

/* -- CritterAddAnim (0x30): one file->addanim[] entry, a singly-linked list
 *    node CritterInitHeader threads onto its owning type's
 *    CritterPackedType.attachments head (walking the existing tail+8 chain)
 *    and CritterAddAnimInsts (0x8003F1F0) later instantiates.  Every field
 *    below is read there: addtoidx/flags/atree/next drive the walk and
 *    AtreeInit call, name is passed to ErrorPrintf("%s") on a bad instance,
 *    node feeds AtreeFindNode(..., 8), and offset[3] seeds the new
 *    node's matrix translation row (mbnode+0x30/0x34/0x38). -- */
typedef struct CritterAddAnim {
    s16 addtoidx;    /* 0x00 owning CritterPackedType index (container->types[]) */
    s16 flags;        /* 0x02 bit 0x1 = has an attach-node name (else default parent) */
    void *atreehdr;      /* 0x04 secondary atree handle for AtreeInit                */
    struct CritterAddAnim *next; /* 0x08 next entry linked onto the same type      */
    u8 _pad0C[4];
    char desc[8];      /* 0x10 debug name (ErrorPrintf "Bad critter anim inst: %s") -- text, unswapped */
    char node[8]; /* 0x18 AtreeFindNode(&c->atree, name, 8) target -- text, unswapped */
    f32 offset[3];      /* 0x20 local position offset applied to the new node's matrix */
    u8 _pad2C[4];
} CritterAddAnim;   /* size 0x30 */

extern void  SetupAtreeList(s32 handle, s32 index, s32 flag);
extern void  InitTexMods(s32 handle, s32 index);
extern s32   LoadModel(char *name, void *out, s32 a, s32 b);
extern s32   AllocModel(char *name, void *out);
extern s32   MBOX_BGLoadModelDone(void);
extern void  MBOX_BGLoadModelStart(const char *name, s32 model);
extern s32   AtreeHeaderFindSeq(void *atree, const char *name);
extern s32   FindTexMod(void *atree, const char *name, void *unused);
extern s32   AudioFindSound(const char *name, s32 bank, s32 global);
extern s32   MBOX_FindTexture(const char *name, void *unused);
extern s32   MBOX_FindTexture_Sub(const char *name, void *unused,
                                  s32 model, s32 fallback, s32 mode);
extern s32   AtreeModel(void *atree);
extern s32   InitCustomEffect(void *atree, char *name, s32 zmod, s32 alpha);
extern s32   sprintf(char *dst, const char *fmt, ...);
extern f32   atan2(f32 y, f32 x);
extern void  YawMat3(f32 angle, f32 *matrix);
extern void  WPitchMat3(f32 *matrix, f32 angle);
extern void  YawVec3(f32 *source, f32 *out, f32 angle);
extern void  PitchVec3(f32 *source, f32 *out, f32 angle);
extern f32   Random(f32 range);
extern void  CalcTargetDir(f32 *velocity, f32 targetScale, f32 speed,
                           f32 gravity, f32 lift);
extern void  PlaceEffectOnFloor(s32 effect, f32 *matrix);
extern void  SfxSetHit(s32 effect, s32 hitEffect, s32 hitAudio,
                       s32 wallSound);
extern void  SfxSetMorph(f32 time, s32 effect, s32 morph1, s32 morph2);
extern void  SfxSetPhysics(s32 effect, f32 *velocity, f32 *angularVelocity,
                         f32 weight, f32 radius);
extern void  DmgFxAdd(s32 effect);
extern s32   AnimateATree(void *tree, s32 sequence, s32 transition);
extern s32   AnimDone(void *animation);
extern void  MBTreeClearFlags(void *node, u32 flags, s32 mode);
extern s32   StartFXSub(s32 effect, f32 *position, u32 flags,
                        u32 treeFlags, f32 time);
extern void  SfxSetOwner(s32 effect, s32 owner);
extern void  SfxSetParent(s32 effect, void *parent);
extern void  SfxSetMat(s32 effect, f32 *matrix, void *unused);
extern void  MBTreeSetColor(void *node, s32 color, s32 mode);
extern void  MBTreeSetScale(f32 x, f32 y, f32 z, void *node);
extern void *MBNewPsysDefault(const f32 *matrix, void *parent,
                              s32 localSpace, s32 active);
extern void  MBPsysSetPTex(void *psys, s32 texture);
extern void  MBPsysSetERate4(f32 a, f32 b, f32 c, f32 d, void *psys);
extern void  MBPsysSetETime(f32 life, f32 variance, void *psys);
extern void  MBPsysSetPSpeed(void *psys, f32 speed);
extern void  AddItemSub(Item *item);
extern void  StartBagFX(f32 *position, void *item, f32 scale);
extern void  msgPost(s32 message, s32 target, s32 value);
extern char *LevelEnemyDesc(s32 slot);
extern s32   toupper(s32 c);
extern void  DoTexMods(void *atree);
extern s32   MBSetupWad(s32 *wad, s32 base);
extern s32   MBGetFromWad(s32 *wad, s32 key, s32 *sizeOut);
extern s32   SafeRockActive(s32 idx);
struct mbnode;
extern s32   PlayerAttacking(s32 player, s32 mode);
extern s32   player_can_be_damaged(void *player);
extern void  GetPlayerColPos(s32 i, f32 *out);
extern f64   __fabs(f64 x);
extern f32   gIdentityMatrix[12];
extern level_data *gCurLevel;         /* current level record (game/leveldata.h)  */
extern s32   MBOX_ReallyFindObject(const char *name, s32 type1, s32 type2,
                                  s32 exact);
extern MBObject *MBNewObject(s32 object, void *matrix, void *parent, u32 flags);
extern void *FloorCollide(f32 *pos, void *out, s32 b, s32 mode, f32 x, f32 y,
                          f32 z);
extern FloorCollisionResult gFloorCollisionResult; /* 0x8023CAE0 */
extern FloorCollisionResult gWallCollisionResult; /* wall probe result */
extern void *EnemyWallCollide(f32 radius, f32 *from, f32 *to, f32 *normal);
extern s32   SlideAlongWall(f32 radius, f32 *pos, f32 *vel, f32 *wallpt,
                            f32 *normal);
/* CRITTER's file-static shadowdesc, roar_damage_mul and damage_mul tables.
 * PDB scopes and GC consumers agree; these were formerly claimed by CONTROLS. */
static char *shadowdesc[3] = { "SHADOW1L1", "SHADOW2L1", "SHADOW3L1" };
static f32 crit_player_roar_damage_mul[5] = { 1.0f, 1.0f, 1.5f, 2.0f, 2.0f };
static f32 crit_player_damage_mul[5] = { 1.0f, 1.0f, 0.5f, 0.3f, 0.2f };
extern void  BossActivate(void *obj, s32 flag);
extern s32   gTriggerCameraState;
extern void  MBTreeSetAlpha(void *node, s32 alpha, s32 propagate);
extern u64   gControllerButtons;      /* 0x803445C8 (low word aliases sFlags)     */
extern void  SetSkinFX(void *fx, s32 base, s32 frames, s32 loops, f32 rate);
extern void  AudioPlay3DSel(s32 sound, s32 volume, f32 *position, s32 selector);
extern void  ShakeCamera(s32 type, s32 count, s32 delay, f32 radius,
                         s32 priority);
extern void  SafeRockSetup(void);
extern s32   gDeathFx[];          /* 0x802897B8 skinfx palette table          */
/* Original public SBSS objects (Xbox CRITTER names below, GC widths/uses).
 * MWCC emits these tentative definitions in reverse declaration order after
 * the private scan state. The short's alignment gap is compiler-generated.
 * SafeRockIdx starts at zero in SBSS; CritterInit sets -1 at runtime. */
s32 NumCritterInsts; /* NumCritterInsts: occupied pool extent, not live count */
s32 NumCritterAnimInsts; /* NumCritterAnimInsts: occupied auxiliary-animation extent */
s16 CritterCounter; /* CritterCounter: signed rolling frame stamp */
s32 CritterFileNum; /* CritterFileNum: loaded file/header count */
s32 CritterNActivePlayers; /* CritterNActivePlayers */
s32 SafeRockNum; /* SafeRockNum: collected count, -1 when none */
s32 SafeRockIdx; /* SafeRockIdx: selected entry in the collected list */
s32 SafeRockHide; /* SafeRockHide: hide/collect mode */
f32 BossActivateTime; /* BossActivateTime: absolute activation deadline */
extern u32   sFlags;
extern s32   gBossDead;
extern char *strcpy(char *dst, const char *src);
extern f32   acosf(f32 value);
extern void  camera_request_change(s32 value, s32 mode);
extern s32   DoAnimateTreeFrame(void *tree, s32 sequence, s32 frame,
                                s32 recurse);
extern void  DrawText(s32 x, s32 y, s32 font, u32 color,
                      const char *format, ...);
extern void  ModifyDamage(f32 *damage, u32 *damageType, u32 shield,
                          f32 armor);
extern void  do_heal_players(f32 amount, Player *player, f32 (*matrix)[4]);
extern s32   AddEnemyHitCol(f32 *position, f32 *matrix, s32 damageType,
                         s32 alternate, s32 kind, f32 scale);
extern void  BossDying(void);

/* hoisted from uto/text_80035408.c  */
typedef struct WorldPolyView_CollideWorld {
    u8 pad0[0x10];
    u32 flags;
    u8 pad14[0x14];
    void *parent;
} WorldPolyView_CollideWorld;
typedef struct FloorResultView_CollideWorld {
    f32 mtx[3][4];
    f32 pos[3];
    u8 pad3C[0xC];
} FloorResultView_CollideWorld;
/* hoisted from uto/text_80036A58.c  */
/* hoisted from uto/text_80036E00.c  */
/* hoisted from uto/text_800371BC.c  */
/* hoisted from uto/text_80037734.c  */
/* hoisted from uto/text_800378C8.c  */
/* hoisted from uto/text_80037C08.c  */
/* hoisted from uto/text_80037D34.c  */
/* hoisted from uto/text_800383A8.c  */
/* hoisted from uto/text_80038DDC.c  */
typedef struct Vec3_Process {
    f32 x, y, z;
} Vec3_Process;
typedef struct MBObjectView_Process {
    u8 pad0[0x30];
    Vec3_Process pos;
    u8 pad3C[0x24];
    u32 flags;
    u8 pad64[0x10];
    void *parent;
} MBObjectView_Process;
typedef struct CritterHitNodeView_Process {
    u8 *colnode;
    void *mbnode;
    u8 pad8[4];
    u8 matrix[0x50];
} CritterHitNodeView_Process;
typedef struct CritterDescriptorView_Process {
    u8 pad0[0x20];
    s16 etype;
    u8 pad22[4];
    s16 didcount;
    void *atreelist;
} CritterDescriptorView_Process;
typedef struct CritterMoveView_Process {
    u32 type;
    u32 flags;
    u8 pad8[0x88];
} CritterMoveView_Process;
typedef struct CritterTypeView_Process {
    u8 pad0[0xB0];
    f32 y_offset;
    f32 y_attn;
    u8 padB8[8];
    u8 coll[0x24];
    f32 health;
    f32 base_exp;
    u8 padEC[0x118 - 0xEC];
    s16 ncolnodes;
    u8 pad11A[6];
    CritterDescriptorView_Process *desc;
    CritterMoveView_Process *parts;
} CritterTypeView_Process;
typedef struct CritterView_Process {
    u8 pad0[4];
    CritterTypeView_Process *hdr;
    s32 state;
    u8 mtx[0x30];
    Vec3_Process worldpos;
    u8 pad48[4];
    Vec3_Process attn_pos;
    u8 pad58[4];
    Vec3_Process coll_pos;
    u8 pad68[4];
    MBObjectView_Process *mbnode;
    u8 pad70[0xC0 - 0x70];
    MBObjectView_Process *root;
    MBObjectView_Process *shadow;
    u8 padC8[8];
    void *movenode;
    u8 padD4[0x118 - 0xD4];
    s16 part;
    u8 pad11A[0x398 - 0x11A];
    u8 worldMoveMatrix[0x30];
    Vec3_Process moveOrigin;
    u8 pad3D4[0x44C - 0x3D4];
    s16 meteridx;
    u8 pad44E;
    s8 activekids;
    u8 geometer[0x48];
    void *geometer_bar;
    u8 pad49C[0x14];
    f32 health;
    u8 pad4B4[0x44];
    CritterHitNodeView_Process colnodes[16];
    u8 padAB8[0xAD8 - 0xAB8];
    struct CritterView_Process *child;
    struct CritterView_Process *parent;
} CritterView_Process;
/* hoisted from uto/text_8003946C.c  */
/* hoisted from uto/text_8003A838.c  */
/* hoisted from uto/text_8003B300.c  */
/* hoisted from uto/text_8003B4CC.c  */
/* hoisted from uto/text_8003B7D8.c  */
/* hoisted from uto/text_8003C11C.c  */
/* hoisted from uto/text_8003C988.c  */
/* hoisted from uto/text_8003D0A4.c  */
/* hoisted from uto/text_8003EB8C.c  */
/* hoisted from uto/text_8003EEF8.c  */
/* hoisted from uto/text_8003F5B4.c  */
/* hoisted from uto/text_8003F9F4.c  */
/* hoisted from uto/text_8003FC4C.c  */
/* hoisted from uto/text_800400F0.c  */

/* hoisted from uto/text_8003BAFC.c  */
/* hoisted from uto/text_8003EDC4.c  */
/* hoisted from uto/text_8003FF98.c  */
typedef struct Glob { char pad[8]; char c; } Glob;

/* hoisted from uto/text_80034CFC.c  */
/* hoisted from uto/text_80035408.c  */
/* hoisted from uto/text_800358B0.c  */
/* hoisted from uto/text_800359F0.c  */
typedef struct {
    f32 x, y, z;
} Vec3_800359F0;
/* hoisted from uto/text_80035BC8.c  */
/* hoisted from uto/text_80036138.c  */
/* hoisted from uto/text_80036740.c  */
/* hoisted from uto/text_800367CC.c  */
/* hoisted from uto/text_800368DC.c  */
/* hoisted from uto/text_80036B5C.c  */
/* hoisted from uto/text_80036C70.c  */
/* hoisted from uto/text_80036FBC.c  */
extern f32 maxinvanger;
/* hoisted from uto/text_800374FC.c  */
/* hoisted from uto/text_80037734.c  */
/* hoisted from uto/text_80037A10.c  */
/* hoisted from uto/text_80037F84.c  */
/* hoisted from uto/text_80038D18.c  */
/* hoisted from uto/text_8003946C.c  */
/* hoisted from uto/text_800395C8.c  */
/* hoisted from uto/text_8003B67C.c  */
/* hoisted from uto/text_8003BC28.c  */
extern f32 crit_player_roar_damage_mul[];
/* hoisted from uto/text_8003BDF4.c  */
extern s32 crit_debug;
/* hoisted from uto/text_8003C40C.c  */
/* hoisted from uto/text_8003C6FC.c  */
/* hoisted from uto/text_8003C988.c  */
/* hoisted from uto/text_8003D7E0.c  */
/* hoisted from uto/text_8003DC64.c  */
/* hoisted from uto/text_8003DE70.c  */
/* hoisted from uto/text_8003E048.c  */
/* hoisted from uto/text_8003E2E8.c  */
/* hoisted from uto/text_8003E3E8.c  */
/* hoisted from uto/text_8003E7D0.c  */
/* hoisted from uto/text_8003F1F0.c  */
/* hoisted from uto/text_8003F414.c  */
/* hoisted from uto/text_8003F5D4.c  */
/* hoisted from uto/text_8003F9F4.c  */
/* hoisted from uto/text_8003FC4C.c  */
extern s32 MaxCritMoves;
extern s32 MaxCritPatterns;
extern s32 MaxCritColnodes;
/* hoisted from uto/text_800400F0.c  */
/* hoisted from uto/text_8004229C.c  */

/* unit-local static helpers (forward declarations for deferred compilation) */
static inline u32 SwapU32(u32 src);
static inline u16 SwapU16(u16 src);
static inline f32 SwapF32(f32 f);
static inline s32 Def3FC_Find(struct atreeheader *res, char *name);
static inline s32 Def3FC_FindSub(struct atreeheader *res, CritterMove *n);
static inline void Def3FC_InitNodeAt(CritterPackedType *def, CritterFileHeader *list, struct atreeheader *info, CritterMove *nodes, s32 i);
static inline s32 fn_8003F9F4_find(struct atreeheader *res, char *name);
static inline void fn_8003F5D4_name(char *buf, CritterDescriptor *p);
static inline void formatSlotName_8003F414(char *buf, CritterDescriptor *p);
static inline CritterSubnode *AllocSlot_8003F1F0(void);
static inline MBObject *Obj3EE_GetSlot(Critter *o, s32 i);
static inline s32 Obj3EE_Find(struct atreeheader *res, char *name);
static inline void clearSubRefs(Critter *ctx, s32 i);
static inline void *getLinkedEnt(u8 *obj, s32 idx);
static inline MBObject *Obj3E_GetSlot(Critter *o, s32 i);
static inline f32 SetArcScaled8003D0A4(Effect *entry, CritterDamageDef *e, f32 time, f32 scale);
static inline void CritterReleasePlayer_8003CA98(Critter *c, CritterDamageDef *damageDef, f32 *dir, s32 held);
static inline s32 fn_8003C40C_GetIdx(u8 *obj);
static inline u32 fn_8003C11C_check(Critter* a, CritterMove* p, s32 val);
static inline f64 fabsf_inline_8003C11C(f32 x);
static inline f32 fmodf_inline(f32 x, f32 y);
static inline void *GetModel(u8 *obj, s32 idx);
static inline f32 yaw2(f32 x, f32 z);
static inline void set_rot_y(void *m, f32 a);
static inline void initTimers(void);
static inline void CritGetTgtPrintInfo_80039AD8(Critter *c, f32 *angptr, f32 *distptr, char *mvstr);
static inline f32 SpeedScale800396A4(f32 range, f32 value);
static inline s16 PickMove800396A4(u8 *obj);
static inline f32 MaxEntry800396A4(u8 *obj);
static inline void expirePush395C8(f32* force, f32* time);
static inline void UpdatePos_80038DDC(CritterView_Process *obj);
static inline void UpdateElems_80038DDC(CritterView_Process *obj);
static inline void UpdateEffect_80038DDC(CritterView_Process *obj);
static inline s32 CountAlive_80038DDC(CritterView_Process *obj);
static inline BOOL CheckGround_80038DDC(Vec3_Process *pos);
static inline s32 CountDead_80038DDC(CritterView_Process *obj);
static inline void countPlayers_80038D18(void);
static inline void AddScore383(s32 player, f32 amount);
static inline void RemoveSlot383(Critter *obj, void *child);
static inline s32 LoadPartModel383(Critter *obj, CritterHitNode *e);
static inline void Kill383(Critter *obj);
static inline s32 HasActive(Critter *arg0, s32 arg1);
static inline s32 HasActiveChain_80037A10(Critter *e, s32 id);
static inline s32 InRange_80037A10(Critter *e, f32 *pos, f32 *dir, f32 *out, f32 range, f32 minDot);
static inline s32 HasActiveChain(Critter *e, s32 id);
static inline s32 InRange(Critter *e, f32 *a, f32 *b, f32 *arg2, s32 arg4, f32 r, f32 xz, f32 y);
static inline f32 fabsf_inline(f32 x);
static inline BOOL OverMax_800372A0(f32 v, f32 max);
static inline f32 clampRatio(f32 r, f64 lo);
static inline f32 calcFactor(f32 num, f32 den, f64 thresh, f64 lo);
static inline f32 vecLenSq(f32 *v);
static inline void hitPlayer_80036138(u8 *arg0, u8 *arg1, u8 *p, f32 *dir);
static inline void Vec3_800359F0_Add(Vec3_800359F0 *out, Vec3_800359F0 *a, Vec3_800359F0 *b);
static inline void Vec3_800359F0_Sub(Vec3_800359F0 *out, Vec3_800359F0 *a, Vec3_800359F0 *b);
static inline void Vec3_800359F0_Scale(Vec3_800359F0 *v, f64 s);

/* -- CRITTER.OBJ internal roster (forward declarations) -- */
struct CritterDamageDef;
s32 CritterCollideEnemies();
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits);
s32 CritterCollidePlayers();
s32 CritterCollideWorld();
void CritterWorldDamage(Critter *c, void *surface, f32 *origin,
                        f32 *contact);
s32 CritterNodeEnemyCollide(Critter *c, void *damageDef);
s32  SafeRockNearestTarget(s32 player);
void CritterLookAtPlayer(u8 *, s32 *);
void NodeLookAtPos(void *node, f32 *target, f32 *yaw, f32 *pitch, f32 maxYaw, f32 initialYaw,
                   f32 maxPitch, f32 initialPitch);
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage);
s32 CritterNodePlayerCollide(Critter *c, struct CritterDamageDef *damage,
                              s32 enabled);
void CritterAwardExp(int who, f32 amount);
struct CritterDamageDef;
s32 CritterDamagePlayer(s32 *, u8 *, u8 *, s32, f32 *, f32, s32);
void CritterDamagedPlayer(s32 slot, s32 id, f32 amount);
s32  CritterGetTarget(Critter *c, f32 *out);
s32  CritterGetTargetSub(Critter *, CritterTargetCriteria *, s32);
f32  CritterReCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, s32 target);
void CritterGetSingleTargetPlayer(Critter *);
void CritterResolveMultipleTargets(Critter *);
void CritterGetTargetPlayers(Critter *c);
void CritterInsertTarget(Critter *c, CritterTargetInfo *target);
f32  CritterCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, f32 *target,
                      CritterTargetInfo *record);
void *CritterMoveNodeCol(f32 radius, f32 height, f32 *origin,
                         f32 *destination, f32 *contact, s32 ignore,
                         s32 mode);
s32  CritterMoveNodeColSub(Critter *c, f32 radius, f32 height,
                          f32 *offsetVec, f32 *lineStart, f32 *contact,
                          s32 first);
s32  CritterExpNodeColSub(Critter *c, f32 radius, f32 squaredExpand,
                         f32 height, f32 *origin, f32 *destination,
                         f32 *contact, s32 mode);
Critter *CritterExpCollide(f32 *origin, f32 *forward, f32 radius,
                           f32 dot, f32 *contact, s32 timedId);
s32  CritterLineNodeColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 *delta, f32 radius, f32 dotThreshold);
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip);
s32  CritterNoHit(Critter *c, s32 id);
s32  CritterNoHitSub(Critter *c, s32 id);
void CritterSetFxHitTime(f32 add, Critter *c, s32 id);
s32 CritterDamage(Critter *, f32, s32, u32, f32 *, f32 *, s32);
s32  ProcessCritter(Critter *);
s32  ProcessCritterList(void);
void CritterDoKnockback(Critter *c);
void CritterUpdateCounters(Critter *c);
 s32 CritterGolemAI(Critter *c);
s32  CritterBossAI(Critter *c);
void CritterProcessSafeRocks(void);
void CritterDropItem(Critter *);
s32  CritterTranslate(Critter *c, CritterMove *move);
void CritterRotate(Critter *c, CritterMove *move);
void CritterMoveSetup(u8 *c, u8 *move);
void CritterActivate(Critter *c, CritterMove *move, s32 frame);
void CritterGetNextMove(Critter *c);
void CritterLookForReady(Critter *c);
void CritterChildCriticalMove(Critter *c);
void CritterLookForCriticalMove(Critter *c);
void CritterChildGetPattern(Critter *c);
void CritterGetDoAction(Critter *c);
u32  CritterCopyAnim(Critter *c, CritterMove *move, s32 frame);
void CritterAnimate(u8 *);
void CritterMoveDone(Critter *c, s32 moveIndex);
extern s32 gBossRuneState;
s32  CritterAnimInterrupt(CritterMove *a, CritterMove *b);
s32  CritterFindMoveType(Critter *c, s32 type, s32 mode);
void CritterDoDamage(Critter *c, s32 action, s32 phase, s32 active);
s32 CritterDoTexmodNode(Critter *c, s32 action, s32 local, f32 *position);
s32  CritterDoSfx(Critter *c, s32 sfx, f32 *position, s32 parented, s32 parentSfxIndex);
s32  CritterDoSfxSub(Critter *c, CritterSfxRecord *sfx, f32 *position,
                    s32 parented, u32 flags);
void CritterDoParticle(Critter *c, CritterSfxRecord *sfx, s32 node);
void DmgFxNodeUpdate(void *node, s32 absolute, f32 rx, f32 rz, f32 rotp, f32 roty);
Critter *CritterNewInst(s32 type, s32 subtype, f32 initmat[4][4]);
void CritterInitGeo(Critter *c, f32 initmat[4][4], s32 subtype);
void CritterAddHealthMeter(Critter *c);
void CritterInitInst(Critter *c, struct CritterHeader *hdr);
Critter *CritterEmptyInst(void);
void CritterDelInst(Critter *c);
void CritterUpdateSkinfx(Critter *c);
void CritterRemoveColnodeSub(Critter *c, MBObject *node, s32 mode);
void CritterInitColnodes(Critter *);
void CritterAddAnimInsts(Critter *c, f32 *matrix);
s32  CritterLoadFile(const char *wad, const char *name);
/* Background type-file loader callbacks. */
s32 CritterLoadDone(s32 maxBytes);
void CritterBGLoadFile(MLFILE *loader);
s32 CritterLoadStartNext(void);
void CritterLoadAllTypes(s32 arg);
struct CritterHeader *CritterTypeLoaded(s32 type, s32 subtype);
void CritterAllocType(void *hdr, void *move, s32 arg);
void CritterLoadFinish(CritterPackedType *);
void CritterInitAllMoves(void);
void CritterInitMoves(CritterPackedType *);
void CritterInitSfx(CritterFileHeader *, int, int);
void CritterInitHeader(void *hdr, void *file);


extern void  PlayerSetParent(Player *p, void *node, f32 *offset);
extern void  PlayerUnsetParent(Player *p);


/* -- externs used by CritterDoDamage -- */
extern void *SfxGetNode(s32 node);
extern void  PlayerSetParent(Player *p, void *node, f32 *offset);
extern void  PlayerUnsetParent(Player *p);
extern void  DmgFxCircleUpdate(void *fx, f32 radius, s32 flag);
extern void *DmgFxCircleAdd(f32 a, f32 b, f32 c, void *parent, f32 *v, s32 z);
extern void  DmgFxConeUpdate(void *fx, f32 a, f32 b, f32 c, f32 d, s32 flag);
extern void *DmgFxConeAdd(f32 a, f32 b, f32 c, f32 d, void *parent, f32 *v,
                          s32 z);
extern void  BossSpewCoins(f32 *origin, f32 *dir, f32 angle);
extern f32   acosf(f32 x);
extern f32   gZeroVector[];


#define CRITTER_SFX_TAG(s) \
    (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])


/* 0x8004229C -- CritterInit, formerly misowned/misnamed sndSysInit.
 * PS2/Xbox identify the independent arrays. With their GC BSS definitions
 * and deferred compilation, ordinary indexed stores reproduce the entire
 * native function without an address carrier or optimization override. */
extern void HealthMeterInit(void);


/* Deferred compilation allocates these BSS definitions in reverse order.
 * GC fixes the eight objects at +000, +010, +050, +090, +0A0, +1E0,
 * +234 and +B034. This is a target-validated reconstruction, not an
 * authenticated original declaration-order listing. */
struct CritterHeader *gCritterHeaders[9][6];
Critter gCritterPool[16];
CritterSubnode CritterAnimInsts[1];
CritterFileHeader CritterFileHdrs[4];
void *CritterFiles[4];
s32 SafeRocks[16];
f32 SafeRockActiveCounter[16];
f32 CritterPlayerNTargets[4];

/* Local helper and function declarations for deferred compilation. */
s32 SafeRockNearestTarget(s32 player);
static void CritterSetDifficulty(Critter *c);
static void CritterReleasePlayer(Critter *c, CritterDamageDef *damageDef, f32 *dir, s32 held);
static inline void CritterDamagePlayerInline(Player *player, Critter *c,
                                              u8 *damageDef, u32 flags,
                                              f32 *direction, s32 playSfx,
                                              f64 damageGate, f64 damageScale,
                                              f32 zero, f64 hitTimeBase);
static inline void CritterDamagePlayerInlineNode(Player *player, Critter *c,
                                                  u8 *damageDef, u32 flags,
                                                  f32 *direction, s32 playSfx,
                                                  f64 damageGate,
                                                  f64 damageScale, f32 zero,
                                                  f64 hitTimeBase,
                                                  f32 *damage);
static inline void CritterDamagedPlayerSub(s32 playerIndex, Critter *c, f32 amount);
s32 CritterGetTarget(Critter *c, f32 *out);
s32 CritterGetTargetSub(Critter *, CritterTargetCriteria *, s32);
f32 CritterReCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, s32 target);
static inline f32 CritterPlayerAnger(Critter *c, s32 player);
static inline f32 CritterCalcTargetScore(f32 distance, f32 dot, f32 *absolute);
f32 CritterCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, f32 *target,
                      CritterTargetInfo *record);
static inline s32 CritterMoveNoHit(Critter *c, s32 id);
s32 CritterMoveNodeColSub(Critter *c, f32 radius, f32 height,
                          f32 *offsetVec, f32 *lineStart, f32 *contact,
                          s32 first);
s32 CritterExpNodeColSub(Critter *c, f32 radius, f32 squaredExpand,
                         f32 height, f32 *origin, f32 *destination,
                         f32 *contact, s32 mode);
s32 CritterLineNodeColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 *delta, f32 radius, f32 dotThreshold);
static inline s32 CritterTimedSlotActive(Critter *c, s32 id);
s32 CritterNoHit(Critter *c, s32 id);
s32 CritterNoHitSub(Critter *c, s32 id);
static inline void CritterColnodeUpdateMoves(Critter *c, MBObject *node);
static inline void CritterKill(Critter *c);
static inline void CritterRemoveColnodeChildren(Critter *c, MBObject *node);
static inline void CritterInitPlayerData(void);
s32 ProcessCritterList(void);
static inline void CritterUpdateColnodes(Critter *c);
s32 ProcessCritter(Critter *);
static inline f32 MaxPlayerDist(Critter *c);
static inline void CritterActivateChain(Critter *c);
static inline void CritterResetMoveSelection(Critter *c);
static inline void CritterSelectReadyMove(Critter *c);
static inline void CritGetTgtPrintInfo(Critter *c, f32 *angptr, f32 *distptr,
                                      char *mvstr);
static inline void CritterCopyParentAnimation(Critter *parent, Critter *child);
s32 CritterBossAI(Critter *c);
static inline void GetVectorNormalXZ(f32 *v, f32 *x, f32 *z);
s32 CritterTranslate(Critter *c, CritterMove *move);
static inline MBObject *CritterGetNode(Critter *c, s32 idx, MBObject *defnode);
void CritterMoveSetup(u8 *c, u8 *move);
static inline f32 CritterAnimMod(s32 delta, f32 period);
u32 CritterCopyAnim(Critter *c, CritterMove *move, s32 frame);
static inline s32 CritterGetDmove(Critter *c);
s32 CritterAnimInterrupt(CritterMove *a, CritterMove *b);
s32 CritterFindMoveType(Critter *c, s32 type, s32 mode);
static inline s32 CritterGrabPlayer(Critter *c, CritterDamageDef *desc);
s32 CritterDoTexmodNode(Critter *c, s32 action, s32 local, f32 *position);
s32 CritterDoSfx(Critter *c, s32 sfx, f32 *position, s32 parented, s32 parentSfxIndex);
s32 CritterDoSfxSub(Critter *c, CritterSfxRecord *sfx, f32 *position,
                    s32 parented, u32 flags);
static inline CritterSubnode *CritterNewAnimInst(void);
s32 CritterLoadFile(const char *wad, const char *name);
static inline void GetCritterDesc(char *buf, CritterDescriptor *desc);
static inline s32 CritterWadTag(char *s);
static inline u16 CritterSwap16(u16 v);
static inline u32 CritterSwap32(u32 v);
static inline f32 CritterSwapF(f32 v);
void CritterInit(void);







static inline f32 CritterSwapF(f32 v)
{
    u32 r = CritterSwap32(*(u32 *)&v);
    return *(f32 *)&r;
}


static inline u32 CritterSwap32(u32 v)
{
    u32 r;
    u8 *s = (u8 *)&v;
    u8 *d = (u8 *)&r;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return r;
}


static inline u16 CritterSwap16(u16 v)
{
    u8 *p = (u8 *)&v;
    return (u16)(p[0] | (p[1] << 8));
}


static inline s32 CritterWadTag(char *s)
{
    return (s[0] << 24) | (s[1] << 16) | (s[2] << 8) | s[3];
}





















/* PS2 retains this helper in all three loaders; PDB confirms void(char *,
 * crit_desc *). GC inlines it into LoadDone, LoadStartNext and AllocType.
 * The filename and diagnostic literals form the GC string pool. The world
 * and enemy-description names retain GC-verified offsets in partial views. */
static inline void GetCritterDesc(char *buf, CritterDescriptor *desc)
{
    s32 i;

    switch (desc->etype) {
    case 3:
    case 8:
        sprintf(buf, "monsters/%s/%s", desc->name, (char *)(u8 *)gWorldData + 4);
        break;
    case 7:
        for (i = 0; i < 8; i++) {
            s32 *entry = gLevelEnemyDesc[i];
            if (*entry == 32) {
                sprintf(buf, "monsters/%s_%s", desc->name, (char *)entry + 16);
                break;
            }
        }
        break;
    default:
        sprintf(buf, "monsters/%s", desc->name);
        break;
    }
}






/* 0x8003F1F0 -- instantiate every auxiliary animation tree attached to a
 * critter type and link the allocated records into the instance. */
static inline CritterSubnode *CritterNewAnimInst(void)
{
    s32 i;
    s32 total = NumCritterAnimInsts;

    for (i = 0; i < total; i++) {
        if (CritterAnimInsts[i].root == NULL) {
            break;
        }
    }
    if (i >= 1) {
        ErrorPrintf("Too many Critter Anim Insts: %d", i);
        return NULL;
    }
    if (i == total) {
        NumCritterAnimInsts = NumCritterAnimInsts + 1;
    }
    return &CritterAnimInsts[i];
}





























/* The short held-field return and signed collision result are separate paths.
 * Xbox/PS2 retain this int-returning helper; only the stored index is narrowed. */
static inline s32 CritterGrabPlayer(Critter *c, CritterDamageDef *desc)
{
    s32 node;
    Player *pp;

    if (c->grabpidx >= 0) {
        return c->grabpidx;
    }
    node = CritterNodePlayerCollide((Critter *)((u8 *)c), (struct CritterDamageDef *)((u8 *)desc), 0);
    if (node < 0) {
        return node;
    }
    pp = &gPlayers[node];
    PlayerSetParent(pp, c->movenode, desc->offset);
    c->grabpidx = (s16)node;
    if (desc->hitfxidx >= 0) {
        SfxSetParent(CritterDoSfx((Critter *)((char *)c), desc->hitfxidx, NULL, 0, -1),
                     pp->node);
    }
    return node;
}









/* Original private desired-move lookup, corroborated by Xbox and PS2.
 * GC inlines its pattern lookup and fallback into CritterAnimate.
 * (A second pattern-row reconstruction that lived here -- CritterAnimPatternRow,
 *  s16 sequence[8] @0x22 -- and a later move@0x20 + sequence[7]@0x22 split are
 *  both superseded: CritterPattern now carries the Xbox PDB crit_pattern's
 *  s16 moveidx[8] at 0x20, which the shipped PTRN records and
 *  CritterInitHeader's 8-entry swap loop both confirm, and the readers here
 *  index it as moveidx[c->patidx + 1] -- the same addresses as before.) */
static inline s32 CritterGetDmove(Critter *c)
{
    s32 move;
    if (c->dpattern >= 0 && c->patidx >= 0 && c->patidx < 8) {
        move = c->hdr->patterns[c->dpattern].moveidx[c->patidx + 1];
        if (move >= 0) {
            return move;
        }
    }
    return c->dmove;
}




static inline f32 CritterAnimMod(s32 delta, f32 period)
{
    f64 absPeriod;
    f32 t = (f32)delta;
    absPeriod = __fabs(period);
    if (absPeriod > __fabs(t)) {
        return t;
    }
    return t - period * (f32)(s64)(t / period);
}


















/* 0x8003B1CC -- select the critter's current target/node and refresh the
 * world-space movement matrix used by the active move. */
/* Original local lookup: negative or missing nodes use the caller's default. */
static inline MBObject *CritterGetNode(Critter *c, s32 idx, MBObject *defnode)
{
    MBObject *node;

    if (idx < 0) {
        return defnode;
    }
    node = c->atree.firstanode[idx].obj;
    if (node == NULL) {
        node = defnode;
    }
    return node;
}





/* Original private normalizer (Xbox/PS2); GC inlines all three calls.
 * Output scalars hold only the normalized X/Z components. */
static inline void GetVectorNormalXZ(f32 *v, f32 *x, f32 *z)
{
    f32 xx = v[0];
    f32 zz = v[2];
    f32 dist = fqdist(xx, zz);
    if (dist > 0.0) {
        f32 scale = 1.0 / dist;
        xx *= scale;
        zz *= scale;
    }
    *x = xx;
    *z = zz;
}







/* Original CritterCopyAnim, distinguished from the provisionally named
 * frame-event classifier below. GC inlines this parent-to-child state copy. */
static inline void CritterCopyParentAnimation(Critter *parent, Critter *child)
{
    DoAnimateTreeFrame(&child->atree, parent->atree.animinfo.animseq,
                       (s32)(0.5 + (f64)parent->atree.animinfo.frame), 1);
    child->didtrans = parent->didtrans;
    child->move = -1;
    child->pattern = -1;
    child->patidx = -1;
}

/* Both BossAI display sites inline this helper in GC. Its name, four
 * arguments and float outputs are corroborated by the Xbox PDB and the PS2
 * implementation; retain GC's double-precision angle conversion. */
static inline void CritGetTgtPrintInfo(Critter *c, f32 *angptr, f32 *distptr,
                                      char *mvstr)
{
    f32 dist;
    f32 ang;

    ang = -1.0f;
    dist = ang;
    if (c->ntargets > 0) {
        dist = c->targets[0].dist;
        if ((f64)dist >= 1e21) {
            dist = ang;
        }
        ang = (f32)(0.31830988614222805 *
                    (180.0 * (f64)acosf((f32)(
                        (f64)c->targets[0].dp < -1.0
                            ? -1.0
                            : ((f64)c->targets[0].dp > 1.0
                                   ? 1.0
                                   : (f64)c->targets[0].dp)))));
    }
    if (c->pattern >= 0) {
        sprintf(mvstr, "P%d", c->pattern);
    } else {
        strcpy(mvstr, "MV");
    }
    *angptr = ang;
    *distptr = dist;
}



/* Original private CritterLookForReady (Xbox/PS2), distinguished from
 * the provisionally named attack-search function elsewhere in this file. */
static inline void CritterSelectReadyMove(Critter *c)
{
    s32 mt;

    mt = -1;
    if (c->difficulty < 0.8) {
        mt = CritterFindMoveType((Critter *)((Critter *)c), MOVE_TAUNT, 0);
    }
    if (mt < 0) {
        mt = CritterFindMoveType((Critter *)((Critter *)c), MOVE_READY, 1);
    }
    c->dmove = (s16)mt;
}

/* Original private CritterMoveSetup (Xbox/PS2), distinct from the
 * provisionally named two-argument move routine below. */
static inline void CritterResetMoveSelection(Critter *c)
{
    c->dmove = -1;
    c->dpattern = -1;
    c->dtgtpidx = -1;
}

/* Original private CritterActivate (Xbox/PS2), distinguished from the
 * provisionally named three-argument move-action routine below. */
static inline void CritterActivateChain(Critter *c)
{
    Critter *child;

    c->state = 3;
    for (child = c->child; child != NULL; child = child->child) {
        child->state = 3;
    }
    if (c->hdr->desc->etype == 4) {
        BossActivate(c, 1);
    }
}

/* Original private helper witnessed by Xbox and both PS2 AI callers. */
static inline f32 MaxPlayerDist(Critter *c)
{
    f32 best;
    s32 i;

    best = 0.0f;
    for (i = 0; i < c->ntargets; i++) {
        f32 candidate = c->targets[i].dist;
        if (candidate > best) {
            best = candidate;
        }
    }
    if (best <= 0.0f) {
        best = 1e21f;
    }
    return best;
}







/* PS2 CritterUpdateColnodes and both ProcessCritter call sites retain this
 * shared scan. GC uses the existing 0x5C hit-node stride rather than PS2's 0x60. */
static inline void CritterUpdateColnodes(Critter *c)
{
    s32 i;
    CritterHitNode *node;

    for (i = 0; i < c->hdr->ncolnodes; i++) {
        node = &c->colnodes[i];
        if (node->mbnode != NULL) {
            GetWorldMat(node->mbnode, node->matrix,
                        node->colnode->offset);
        } else {
            CopyMat4(&c->mtx[0][0], node->matrix);
        }
    }
}



/* Original local helper, also called by PS2 ProcessCritterList. The PS2
 * instructions retain the count locally and publish it only after the scan;
 * the decompiler's apparent per-iteration global writes are misleading. */
static inline void CritterInitPlayerData(void)
{
    s32 activePlayers;
    Player *player;
    s32 i;

    activePlayers = 0;
    player = gPlayers;
    for (i = 0; i < 4; i++, player++) {
        if (player->state == 1) {
            activePlayers++;
        }
        CritterPlayerNTargets[i] = 0.0f;
    }
    CritterNActivePlayers = activePlayers;
}



/* Original private child-removal helper; GC inlines its Damage call. */
static inline void CritterRemoveColnodeChildren(Critter *c, MBObject *node)
{
    if (node->child != NULL) {
        CritterRemoveColnodeSub((Critter *)((Critter *)c), (MBObject *)((MBObject *)node->child), 2);
    }
}

/* The original CritterKill helper calls CritterAwardExp; keeping that nested
 * boundary also preserves the GC caller's outlined experience-award call. */
static inline void CritterKill(Critter *c)
{
    Critter *child;
    s32 type;

    if (c->state == 1) {
        return;
    }
    c->state = 1;
    CritterAwardExp(
        -1, (f32)(0.2 *
                  (f64)c->hdr->base_exp));
    if (c->parent == NULL) {
        child = c->child;
        while (child != NULL) {
            child->health = 1.0f;
            child = child->child;
        }
    }
    type = c->hdr->desc->etype;
    switch (type) {
    case 4:
        if (c->parent == NULL) {
            BossDying();
        }
        break;
    }
}

/* Original helper, outlined on PS2 and expanded here in the GC caller.
 * Removing a scene node invalidates its animation node and attached moves. */
static inline void CritterColnodeUpdateMoves(Critter *c, MBObject *node)
{
    s32 i;
    s32 j;

    for (i = 0; i < c->atree.nanodes; i++) {
        if (c->atree.firstanode[i].obj == node) {
            c->atree.firstanode[i].type = 0;
            c->atree.firstanode[i].obj = NULL;
            for (j = 0; j < c->hdr->nmoves; j++) {
                if (c->hdr->moves[j].nodeidx == i) {
                    c->hdr->moves[j].nodeidx = -1;
                }
            }
        }
    }
}












static inline s32 CritterTimedSlotActive(Critter *c, s32 id)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (c->fxhitidx[i] == id) {
            if (gGameTime < c->fxhittime[i]) {
                return 1;
            }
        }
    }
    return 0;
}














static inline s32 CritterMoveNoHit(Critter *c, s32 id)
{
    Critter *relative;

    if (CritterNoHitSub((Critter *)((Critter *)c), id)) {
        return 1;
    }
    relative = c->parent;
    if (relative != NULL) {
        if (CritterNoHitSub((Critter *)((Critter *)relative), id)) {
            return 1;
        }
    } else {
        relative = c->child;
        while (relative != NULL) {
            if (CritterNoHitSub((Critter *)((Critter *)relative), id)) {
                return 1;
            }
            relative = relative->child;
        }
    }
    return 0;
}




static inline f32 CritterCalcTargetScore(f32 distance, f32 dot, f32 *absolute)
{
    if (dot > 0.5) {
        *absolute = dot;
        *(u32 *)absolute &= 0x7FFFFFFF;
        return distance / *absolute;
    }
    return 2.0f * distance;
}





/* Original helper, inlined into target selection.  Damage counters and the
 * quotient are single precision; the clamp bounds are double literals.  The
 * local static cap is one shared object, not part of each target record. */
static inline f32 CritterPlayerAnger(Critter *c, s32 player)
{
    static f32 maxinvanger = 10.0f;
    f32 damage = c->playerDamage[player].dealt;
    f32 received = c->playerDamage[player].received;
    f32 quotient;

    if (damage < 1.0) {
        return 1.0 + maxinvanger;
    }
    quotient = received / damage;
    return quotient < 0.01 ? 0.01 :
           quotient > maxinvanger ? maxinvanger : quotient;
}
















/* The original CritterDamagedPlayerSub is inlined into damage bookkeeping.
 * GC uses a 16-byte per-player record; the Xbox symbols and PS2 helper also
 * identify the received-damage accumulator and its last-update timestamp. */
static inline void CritterDamagedPlayerSub(s32 playerIndex, Critter *c, f32 amount)
{
    c->playerDamage[playerIndex].received += amount;
    c->playerDamage[playerIndex].receivedTime = gGameTime;
}








static inline void CritterDamagePlayerInlineNode(Player *player, Critter *c,
                                                  u8 *damageDef, u32 flags,
                                                  f32 *direction, s32 playSfx,
                                                  f64 damageGate,
                                                  f64 damageScale, f32 zero,
                                                  f64 hitTimeBase,
                                                  f32 *damage)
{
    u32 damageFlags;
    s32 playerIndex;
    CritterDescriptor *descriptor;
    u8 *hit;

    damageFlags = ((CritterDamageDef *)damageDef)->dmgtype | flags;
    playerIndex = player->index;
    *damage = ((CritterDamageDef *)damageDef)->amount *
              gCurLevel->ene_damage;
    if (playSfx != 0 && ((CritterDamageDef *)damageDef)->hitfxidx >= 0) {
        CritterDoSfx((Critter *)((char *)c), ((CritterDamageDef *)damageDef)->hitfxidx, &player->pos[0], 0, -1);
        damageFlags |= DMG_NOHITFX;
    }
    descriptor = c->hdr->desc;
    if (descriptor->etype != 4 &&
        (f64)shrink_scale < damageGate) {
        *damage *= damageScale;
    }
    damage_player(playerIndex, *damage, 1, damageFlags, direction);
    hit = (u8 *)gPlayers + playerIndex * sizeof(Player);
    ((Player *)hit)->bossdamage = zero;
    ((Player *)hit)->fxhittime =
        (f32)(hitTimeBase + (f64)gGameTime);
    c->playerDamage[playerIndex].received += *damage;
    c->playerDamage[playerIndex].receivedTime = gGameTime;
}


static inline void CritterDamagePlayerInline(Player *player, Critter *c,
                                              u8 *damageDef, u32 flags,
                                              f32 *direction, s32 playSfx,
                                              f64 damageGate, f64 damageScale,
                                              f32 zero, f64 hitTimeBase)
{
    u32 damageFlags;
    s32 playerIndex;
    f32 damage;
    CritterDescriptor *descriptor;
    u8 *hit;

    damageFlags = ((CritterDamageDef *)damageDef)->dmgtype | flags;
    playerIndex = player->index;
    damage = ((CritterDamageDef *)damageDef)->amount *
             gCurLevel->ene_damage;
    if (playSfx != 0 && ((CritterDamageDef *)damageDef)->hitfxidx >= 0) {
        CritterDoSfx((Critter *)((char *)c), ((CritterDamageDef *)damageDef)->hitfxidx, &player->pos[0], 0, -1);
        damageFlags |= DMG_NOHITFX;
    }
    descriptor = c->hdr->desc;
    if (descriptor->etype != 4 &&
        (f64)shrink_scale < damageGate) {
        damage *= damageScale;
    }
    damage_player(playerIndex, damage, 1, damageFlags, direction);
    hit = (u8 *)gPlayers + playerIndex * sizeof(Player);
    ((Player *)hit)->bossdamage = zero;
    ((Player *)hit)->fxhittime =
        (f32)(hitTimeBase + (f64)gGameTime);
    c->playerDamage[playerIndex].received += damage;
    c->playerDamage[playerIndex].receivedTime = gGameTime;
}

















/* ===== auto/text_8004229C.c ===== */

void HealthMeterInit(void);
void CritterInit(void)
{
    s32 i, j;

    i = 0;
    while (i < 9) {
        for (j = 0; j < 6; j++) {
            gCritterHeaders[i][j] = NULL;
        }
        i++;
    }
    NumCritterInsts = 0;
    memset(gCritterPool, 0, sizeof(gCritterPool));
    NumCritterAnimInsts = 0;
    memset(CritterAnimInsts, 0, sizeof(CritterAnimInsts));
    CritterCounter = 0;
    CritterFileNum = 0;
    for (i = 0; i < 4; i++) {
        CritterFileHdrs[i].initialized = 0;
        CritterFiles[i] = NULL;
    }
    CritterNActivePlayers = 0;
    SafeRockNum = 0;
    SafeRockIdx = -1;
    SafeRockHide = 0;
    BossActivateTime = 0.0f;
    gBossDead = 0;
    HealthMeterInit();
}
/* ===== auto/text_800400F0.c ===== */
#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])











static inline u32 SwapU32(u32 src) {
    u32 val;
    u8 *s = (u8 *)&src;
    u8 *d = (u8 *)&val;

    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return val;
}

static inline u16 SwapU16(u16 src) {
    u8 *s = (u8 *)&src;
    return s[0] | (s[1] << 8);
}

static inline f32 SwapF32(f32 f) {
    u32 r = SwapU32(*(u32 *)&f);
    return *(f32 *)&r;
}



/* 0x800400F0 -- open all CRITTER WAD sections, convert little-endian
 * serialized records in place, reset runtime-only fields, and build each
 * type's linked auxiliary-animation list. */
void CritterInitHeader(void *hdr, void *file)
{
    CritterFileHeader *header;
    s32 *wad;
    s32 swapped;
    s32 i;
    CritterAddAnim *anim;
    s32 j;
    CritterPackedType *owner;
    CritterAddAnim *tail;
    s32 typeIndex;

    header = (CritterFileHeader *)hdr;
    swapped = 0;
    if (header->initialized == 0) {
        wad = header->wad;
        swapped = MBSetupWad(wad, (s32)file);
        header->sfx = (CritterSfxRecord *)MBGetFromWad(wad,
                                         CRITTER_SFX_TAG("SFXX"),
                                         &header->nsfx);
        header->damage = (CritterDamageDef *)MBGetFromWad(wad,
                                            CritterWadTag("DAMG"),
                                            &header->ndamage);
        header->moves = (CritterMove *)MBGetFromWad(wad,
                                           CritterWadTag("MOVE"),
                                           &header->nmoves);
        header->patterns = (CritterPattern *)MBGetFromWad(wad,
                                              CritterWadTag("PTRN"),
                                              &header->npatterns);
        header->colnodes = (CritterColDescriptor *)MBGetFromWad(wad,
                                           CritterWadTag("NODE"),
                                           &header->ncolnodes);
        header->critdesc = (CritterDescriptor *)MBGetFromWad(wad,
                                                 CritterWadTag("DESC"),
                                                 &header->ncritdesc);
        header->crittypes = (CritterPackedType *)MBGetFromWad(wad,
                                           CritterWadTag("TYPE"),
                                           &header->ncrittypes);
        header->addanim = (struct CritterAddAnim *)MBGetFromWad(wad,
                                              CritterWadTag("ADDA"),
                                              &header->naddanim);
        if (header->crittypes == NULL) {
            /* lint-allow-next-line FM007: FatalError status code, passed to the API verbatim */
            FatalError("Critter Header has no types", 0x800000);
        }
        header->initialized = 1;
    }

    if ((u8)swapped) {
        for (i = 0; i < header->nsfx; i++) {
            CritterSfxRecord *rec = &header->sfx[i];
            rec->zmod = CritterSwap16(rec->zmod);
            rec->alphamod = CritterSwap16(rec->alphamod);
            rec->flags = CritterSwap32(rec->flags);
            rec->nextfxidx = CritterSwap32(rec->nextfxidx);
            rec->sfxidx = CritterSwap32(rec->sfxidx);
            rec->sndidx = CritterSwap32(rec->sndidx);
            rec->maxlen = CritterSwapF(rec->maxlen);
            rec->rate = CritterSwapF(rec->rate);
            rec->color = CritterSwap32(rec->color);
            rec->scale = CritterSwapF(rec->scale);
            for (j = 0; j < 3; j++) {
                rec->offset[j] = CritterSwapF(rec->offset[j]);
            }
        }

        for (i = 0; i < header->ndamage; i++) {
            CritterDamageDef *def = &header->damage[i];
            def->type = CritterSwap16(def->type);
            def->flags = CritterSwap16(def->flags);
            def->fxidx = CritterSwap16(def->fxidx);
            def->hitfxidx = CritterSwap16(def->hitfxidx);
            def->loopfxidx = CritterSwap16(def->loopfxidx);
            def->endfxidx = CritterSwap16(def->endfxidx);
            def->hitrad = CritterSwapF(def->hitrad);
            def->radius = CritterSwapF(def->radius);
            def->minrad = CritterSwapF(def->minrad);
            def->angle = CritterSwapF(def->angle);
            def->arc = CritterSwapF(def->arc);
            def->pitch = CritterSwapF(def->pitch);
            def->amount = CritterSwapF(def->amount);
            def->speed_min = CritterSwapF(def->speed_min);
            def->speed_max = CritterSwapF(def->speed_max);
            def->weight = CritterSwapF(def->weight);
            def->duration = CritterSwapF(def->duration);
            def->dyaw = CritterSwapF(def->dyaw);
            def->dmgtype = CritterSwap32(def->dmgtype);
            for (j = 0; j < 3; j++) {
                def->offset[j] =
                    CritterSwapF(def->offset[j]);
            }
        }

        for (i = 0; i < header->nmoves; i++) {
            CritterMove *mv = &header->moves[i];
            mv->seqidx = CritterSwap16(mv->seqidx);
            mv->nodeidx = CritterSwap16(mv->nodeidx);
            mv->damageidx = CritterSwap16(mv->damageidx);
            mv->damageidx2 = CritterSwap16(mv->damageidx2);
            mv->endframe = CritterSwap16(mv->endframe);
            mv->endframe2 = CritterSwap16(mv->endframe2);
            mv->nextidx = CritterSwap16(mv->nextidx);
            mv->interrupt = CritterSwap16(mv->interrupt);
            mv->movefx = CritterSwap16(mv->movefx);
            mv->fxframe = CritterSwap16(mv->fxframe);
            mv->movefx2 = CritterSwap16(mv->movefx2);
            mv->fxframe2 = CritterSwap16(mv->fxframe2);
            mv->flags = CritterSwap32(mv->flags);
            mv->priority = CritterSwap32(mv->priority);
            mv->actionframe = CritterSwap32(mv->actionframe);
            mv->actionframe2 = CritterSwap32(mv->actionframe2);
            mv->delay = CritterSwapF(mv->delay);
            mv->interval = CritterSwapF(mv->interval);
            mv->speed = CritterSwapF(mv->speed);
            mv->turn = CritterSwapF(mv->turn);
            mv->holdtime = CritterSwapF(mv->holdtime);
            mv->type = CritterSwap32(mv->type);
            mv->vis.min = CritterSwapF(mv->vis.min);
            mv->vis.max = CritterSwapF(mv->vis.max);
            mv->vis.ang = CritterSwapF(mv->vis.ang);
            mv->vis.arc = CritterSwapF(mv->vis.arc);
            mv->vis.dif_min = CritterSwapF(mv->vis.dif_min);
            mv->vis.dif_max = CritterSwapF(mv->vis.dif_max);
            mv->vis.maxrad = CritterSwapF(mv->vis.maxrad);
            mv->vis.maxdy = CritterSwapF(mv->vis.maxdy);
        }

        for (i = 0; i < header->npatterns; i++) {
            CritterPattern *pat = &header->patterns[i];
            pat->flags = CritterSwap16(pat->flags);
            pat->priority = CritterSwap16(pat->priority);
            pat->interval = CritterSwapF(pat->interval);
            pat->vis.min = CritterSwapF(pat->vis.min);
            pat->vis.max = CritterSwapF(pat->vis.max);
            pat->vis.ang = CritterSwapF(pat->vis.ang);
            pat->vis.arc = CritterSwapF(pat->vis.arc);
            pat->vis.dif_min = CritterSwapF(pat->vis.dif_min);
            pat->vis.dif_max = CritterSwapF(pat->vis.dif_max);
            pat->vis.maxrad = CritterSwapF(pat->vis.maxrad);
            pat->vis.maxdy = CritterSwapF(pat->vis.maxdy);
            for (j = 0; j < 8; j++) {
                pat->moveidx[j] = CritterSwap16(pat->moveidx[j]);
            }
        }

        for (i = 0; i < header->ncolnodes; i++) {
            CritterColDescriptor *nodeDef = &header->colnodes[i];
            nodeDef->flags = CritterSwap16(nodeDef->flags);
            nodeDef->destroyidx = CritterSwap16(nodeDef->destroyidx);
            nodeDef->nodeidx = CritterSwap16(nodeDef->nodeidx);
            nodeDef->zmod = CritterSwap16(nodeDef->zmod);
            nodeDef->maxdist = CritterSwapF(nodeDef->maxdist);
            nodeDef->priority = CritterSwapF(nodeDef->priority);
            nodeDef->rad = CritterSwapF(nodeDef->rad);
            nodeDef->damagemul = CritterSwapF(nodeDef->damagemul);
            nodeDef->maxdamage = CritterSwapF(nodeDef->maxdamage);
            for (j = 0; j < 3; j++) {
                nodeDef->offset[j] =
                    CritterSwapF(nodeDef->offset[j]);
            }
        }

        for (i = 0; i < header->ncritdesc; i++) {
            CritterDescriptor *desc = &header->critdesc[i];
            desc->etype = CritterSwap16(desc->etype);
            desc->loaded = CritterSwap16(desc->loaded);
            desc->didcount = CritterSwap16(desc->didcount);
            *(u32 *)&desc->atreelist = CritterSwap32(*(u32 *)&desc->atreelist);
        }

        for (i = 0; i < header->ncrittypes; i++) {
            CritterPackedType *type = &header->crittypes[i];
            type->descidx = CritterSwap16(type->descidx);
            type->subtype = CritterSwap16(type->subtype);
            type->headidx = CritterSwap16(type->headidx);
            type->eyeidx = CritterSwap16(type->eyeidx);
            type->noskinfxidx = CritterSwap16(type->noskinfxidx);
            type->hit1fxidx = CritterSwap16(type->hit1fxidx);
            type->hit2fxidx = CritterSwap16(type->hit2fxidx);
            type->meternpieces = CritterSwap16(type->meternpieces);
            type->meterwidth = CritterSwap16(type->meterwidth);
            type->meterbordl = CritterSwap16(type->meterbordl);
            type->meterbordr = CritterSwap16(type->meterbordr);
            type->nmoves = CritterSwap16(type->nmoves);
            type->moveidx = CritterSwap16(type->moveidx);
            type->npatterns = CritterSwap16(type->npatterns);
            type->patternidx = CritterSwap16(type->patternidx);
            type->ncolnodes = CritterSwap16(type->ncolnodes);
            type->colnodeidx = CritterSwap16(type->colnodeidx);
            type->childtype = CritterSwap16(type->childtype);
            type->parenttype = CritterSwap16(type->parenttype);
            type->flags = CritterSwap32(type->flags);
            type->maxheadyaw = CritterSwapF(type->maxheadyaw);
            type->maxeyeyaw = CritterSwapF(type->maxeyeyaw);
            type->maxheadpitch = CritterSwapF(type->maxheadpitch);
            type->maxeyepitch = CritterSwapF(type->maxeyepitch);
            type->initheadpitch = CritterSwapF(type->initheadpitch);
            type->initeyepitch = CritterSwapF(type->initeyepitch);
            type->hht = CritterSwapF(type->hht);
            type->rad = CritterSwapF(type->rad);
            type->moverad = CritterSwapF(type->moverad);
            type->y_offset = CritterSwapF(type->y_offset);
            type->y_attn = CritterSwapF(type->y_attn);
            type->fight = CritterSwapF(type->fight);
            type->armor = CritterSwapF(type->armor);
            type->maxyaw = CritterSwapF(type->maxyaw);
            type->coinarc = CritterSwapF(type->coinarc);
            type->resist = CritterSwap32(type->resist);
            type->health = CritterSwapF(type->health);
            type->base_exp = CritterSwapF(type->base_exp);
            type->activedist = CritterSwapF(type->activedist);
            type->tgtdamage = CritterSwapF(type->tgtdamage);
            *(u32 *)&type->desc = CritterSwap32(*(u32 *)&type->desc);
            *(u32 *)&type->moves = CritterSwap32(*(u32 *)&type->moves);
            *(u32 *)&type->patterns = CritterSwap32(*(u32 *)&type->patterns);
            *(u32 *)&type->colnodes = CritterSwap32(*(u32 *)&type->colnodes);
            *(u32 *)&type->header = CritterSwap32(*(u32 *)&type->header);
            *(u32 *)&type->atreehdr = CritterSwap32(*(u32 *)&type->atreehdr);
            type->vis.min = CritterSwapF(type->vis.min);
            type->vis.max = CritterSwapF(type->vis.max);
            type->vis.ang = CritterSwapF(type->vis.ang);
            type->vis.arc = CritterSwapF(type->vis.arc);
            type->vis.dif_min = CritterSwapF(type->vis.dif_min);
            type->vis.dif_max = CritterSwapF(type->vis.dif_max);
            type->vis.maxrad = CritterSwapF(type->vis.maxrad);
            type->vis.maxdy = CritterSwapF(type->vis.maxdy);
            for (j = 0; j < 3; j++) {
                type->movecenter[j] =
                    CritterSwapF(type->movecenter[j]);
                type->coll[j] =
                    CritterSwapF(type->coll[j]);
                type->keydest[j] =
                    CritterSwapF(type->keydest[j]);
                type->meterdelta[j] =
                    CritterSwapF(type->meterdelta[j]);
            }
        }

        for (i = 0; i < header->naddanim; i++) {
            CritterAddAnim *anim = &header->addanim[i];
            anim->addtoidx = CritterSwap16(anim->addtoidx);
            anim->flags = CritterSwap16(anim->flags);
            *(u32 *)&anim->atreehdr = CritterSwap32(*(u32 *)&anim->atreehdr);
            *(u32 *)&anim->next = CritterSwap32(*(u32 *)&anim->next);
            for (j = 0; j < 3; j++) {
                anim->offset[j] =
                    CritterSwapF(anim->offset[j]);
            }
        }
    }

    for (i = 0; i < header->ncritdesc; i++) {
        header->critdesc[i].model = -1;
    }
    for (i = 0; i < header->ncrittypes; i++) {
        header->crittypes[i].addanim = NULL;
    }
    for (i = 0; i < header->naddanim; i++) {
        anim = &header->addanim[i];
        if ((typeIndex = anim->addtoidx) > header->ncrittypes) {
            ErrorPrintf("CRITTER: AddAnim has addto idx %d > max %d",
                        typeIndex, header->ncrittypes);
        } else {
            owner = &header->crittypes[typeIndex];
            if (owner->addanim != NULL) {
                tail = owner->addanim;
                while (tail->next != NULL) {
                    tail = tail->next;
                }
                tail->next = anim;
            } else {
                owner->addanim = anim;
            }
        }
    }
}

/* ===== auto/text_8003FF98.c ===== */

void CritterInitSfx(CritterFileHeader *h, int idx, int arg) {
    char buf[0x20];
    CritterSfxRecord *e;
    int t;
    if (idx >= 0) {
        e = &h->sfx[idx];
        if (e->sfxidx < 0) {
            if (e->flags & 0x0F000100) {
                if (e->fxdesc[0] != 0) {
                    e->sfxidx = FindTexMod((void *)arg, e->fxdesc, 0);
                    if (e->sfxidx <= 0) {
                        t = AtreeModel((void *)arg);
                        e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, t, t, -1);
                    }
                    if (e->sfxidx <= 0) {
                        e->sfxidx = MBOX_FindTexture(e->fxdesc, 0);
                    }
                } else {
                    e->sfxidx = -1;
                }
            } else {
                e->sfxidx = InitCustomEffect((void *)arg, e->fxdesc, e->zmod, e->alphamod);
            }
        }
        if (e->sndidx < 0) {
            if (e->snddesc[0] != 0) {
                sprintf(buf, e->snddesc, ((Glob *)gCurLevel)->c);
                e->sndidx = AudioFindSound(buf, 0, 1);
            } else {
                e->sndidx = -1;
            }
        }
        CritterInitSfx((CritterFileHeader *)h, e->nextfxidx, (int)arg);
    }
}

/* ===== auto/text_8003FC4C.c ===== */








static inline s32 Def3FC_Find(struct atreeheader *res, char *name) {
    s32 ret = -1;
    if (res != NULL && name != NULL && name[0] != 0 && name[1] != 0) {
        ret = AtreeFindNodeIdx(res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

static inline s32 Def3FC_FindSub(struct atreeheader *res, CritterMove *n) {
    s32 ret = -1;
    if (res != NULL && n->colnode != NULL && n->colnode[0] != 0 && n->colnode[1] != 0) {
        ret = AtreeFindNodeIdx(res->nodeinfo, res->numnodes, n->colnode, 0x10);
    }
    return ret;
}

static inline void Def3FC_InitNodeAt(CritterPackedType *def, CritterFileHeader *list, struct atreeheader *info, CritterMove *nodes, s32 i) {
    CritterMove *n = &nodes[i];
    if (n->type >= '0' && n->type <= '9') {
        def->flags |= 0x10000;
    }
    if (n->seqidx < 0) {
        if (n->anim[0] != 0) {
            n->seqidx = AtreeHeaderFindSeq(info, n->anim);
            if (n->seqidx < 0) {
                ErrorPrintf("Critter %s: unable to find anim %s", def->desc->prefix, n->anim);
                n->seqidx = 0;
            }
        }
        n->nodeidx = Def3FC_FindSub(def->atreehdr, n);
        {
            s32 idx = n->damageidx;
            CritterDamageDef *a;
            s32 k = (s32)def->desc->atreelist;
            if (idx >= 0) {
                a = &list->damage[idx];
                CritterInitSfx((CritterFileHeader *)list, a->fxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->loopfxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->endfxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->hitfxidx, (int)k);
                if (a->type == 6) {
                    SafeRockHide = 1;
                }
            }
        }
        {
            s32 idx = n->damageidx2;
            CritterDamageDef *a;
            s32 k = (s32)def->desc->atreelist;
            if (idx >= 0) {
                a = &list->damage[idx];
                CritterInitSfx((CritterFileHeader *)list, a->fxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->loopfxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->endfxidx, (int)k);
                CritterInitSfx((CritterFileHeader *)list, a->hitfxidx, (int)k);
                if (a->type == 6) {
                    SafeRockHide = 1;
                }
            }
        }
        CritterInitSfx((CritterFileHeader *)list, n->movefx, (int)def->desc->atreelist);
        CritterInitSfx((CritterFileHeader *)list, n->movefx2, (int)def->desc->atreelist);
    }
}

void CritterInitMoves(CritterPackedType *def) {
    CritterFileHeader *list;
    struct atreeheader *info;
    CritterMove *nodes;
    CritterColDescriptor *parts;
    s32 i;

    info = def->atreehdr;
    list = def->header;
    nodes = &list->moves[def->moveidx];
    parts = &list->colnodes[def->colnodeidx];
    if (info == NULL) {
        return;
    }
    if (def->nmoves > MaxCritMoves) {
        MaxCritMoves = def->nmoves;
    }
    if (def->npatterns > MaxCritPatterns) {
        MaxCritPatterns = def->npatterns;
    }
    if (def->ncolnodes > MaxCritColnodes) {
        MaxCritColnodes = def->ncolnodes;
    }
    for (i = 0; i < def->nmoves; i++) {
        Def3FC_InitNodeAt(def, list, info, nodes, i);
    }
    for (i = 0; i < def->ncolnodes; i++) {
        CritterColDescriptor *p = &parts[i];
        p->nodeidx = Def3FC_Find(def->atreehdr, p->node);
    }
    CritterInitSfx((CritterFileHeader *)list, def->hit1fxidx, (int)def->desc->atreelist);
    CritterInitSfx((CritterFileHeader *)list, def->hit2fxidx, (int)def->desc->atreelist);
    def->moves = nodes;
    def->colnodes = parts;
    def->patterns = &list->patterns[def->patternidx];
}

/* ===== auto/text_8003FBD0.c ===== */
/* 0x8003FBD0 -- initialize the move tables of every loaded type/subtype. */
void CritterInitAllMoves(void)
{
    s32 type;
    s32 sub;
    CritterFileHeader *hdr;

    for (type = 0; type < CritterFileNum; type++) {
        hdr = &CritterFileHdrs[type];
        for (sub = 0; sub < hdr->ncrittypes; sub++) {
            CritterInitMoves((CritterPackedType *)(&hdr->crittypes[sub]));
        }
    }
}

/* ===== auto/text_8003F9F4.c ===== */





static inline s32 fn_8003F9F4_find(struct atreeheader *res, char *name) {
    s32 ret = -1;
    if (res != NULL && name != NULL && name[0] != 0 && name[1] != 0) {
        ret = AtreeFindNodeIdx(res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

void CritterLoadFinish(CritterPackedType *arg0) {
    char buf[0x20];
    CritterAddAnim *n;

    if (arg0->atreehdr == NULL) {
        if (arg0->parenttype < 0) {
            sprintf(buf, "%s%s", arg0->desc->prefix, arg0->suffix);
            arg0->atreehdr = AtreeMatch(arg0->desc->atreelist, buf, 0);
            if (arg0->atreehdr == NULL) {
                ErrorPrintf("Critter can not find atree %s", buf);
            }
        } else {
            CritterPackedType *p = &arg0->header->crittypes[arg0->parenttype];
            arg0->atreehdr = p->atreehdr;
            if (p->atreehdr == NULL) {
                FatalError("Child critter defined before parent", 0x800000);
            }
        }
        for (n = arg0->addanim; n != NULL; n = n->next) {
            n->atreehdr = AtreeMatch(arg0->desc->atreelist, n->desc, 1);
        }
        arg0->headidx = fn_8003F9F4_find(arg0->atreehdr, arg0->headnode);
        arg0->eyeidx = fn_8003F9F4_find(arg0->atreehdr, arg0->eyenode);
        arg0->noskinfxidx = fn_8003F9F4_find(arg0->atreehdr, arg0->noskinfxnode);
    }
}

/* ===== auto/text_8003F83C.c ===== */
/* 0x8003F83C -- bind one type header to its container resource and publish
 * it in the type/subtype lookup table. */
void CritterAllocType(void *hdr, void *move, s32 arg)
{
    char buf[32];
    CritterDescriptor *desc;
#define M ((CritterPackedType *)move)

    M->header = (CritterFileHeader *)hdr;
    desc = &((CritterFileHeader *)hdr)->critdesc[M->descidx];
    M->desc = desc;
    if (desc->model < 0) {
        GetCritterDesc(buf, desc);
        if (arg != 0) {
            desc->model = LoadModel(buf, &desc->atreelist, 0, -1);
            desc->loaded = 2;
            if (desc->atreelist != NULL) {
                InitTexMods((s32)desc->atreelist, desc->model);
                desc->loaded = 3;
            }
        } else {
            desc->model = AllocModel(buf, &desc->atreelist);
            desc->loaded = 1;
        }
        desc->didcount = CritterCounter;
    }
    if (arg != 0) {
        CritterLoadFinish((CritterPackedType *)M);
    } else {
        M->atreehdr = NULL;
    }
    if (M->subtype >= 0) {
        gCritterHeaders[desc->etype][M->subtype] =
            (struct CritterHeader *)M;
    }
#undef M
}

/* ===== auto/text_8003F81C.c ===== */
/* Functions from 0x8003F81C to 0x8003F83C, found by decomp-toolkit. */

/* 0x8003F81C */
struct CritterHeader *CritterTypeLoaded(s32 type, s32 subtype)
{
    return gCritterHeaders[type][subtype];
}

/* ===== auto/text_8003F784.c ===== */

void CritterLoadAllTypes(s32 arg0) {
    s32 i;
    s32 j;

    for (i = 0; i < CritterFileNum; i++) {
        u8 *p = (u8 *)&CritterFileHdrs[i];
        if (*(s32 *)p != 0) {
            for (j = 0; j < *(s32 *)(p + 0x10); j++) {
                CritterAllocType(p, *(u8 **)(p + 0x14) + j * 0x140, arg0);
            }
        }
    }
}

/* ===== auto/text_8003F5D4.c ===== */



static inline void fn_8003F5D4_name(char *buf, CritterDescriptor *p) {
    s32 k;

    switch (p->etype) {
    case 3:
    case 8:
        sprintf(buf, "monsters/%s/%s", p->name, (u8 *)gWorldData + 4);
        break;
    case 7:
        for (k = 0; k < 8; k++) {
            s32 *e = gLevelEnemyDesc[k];
            if (*e == 0x20) {
                sprintf(buf, "monsters/%s_%s", p, e + 4);
                break;
            }
        }
        break;
    default:
        sprintf(buf, "monsters/%s", p);
        break;
    }
}


/* 0x8003F5D4 -- find the next unloaded critter resource and start its model
 * request.  Returns through the module globals consumed by CritterLoadDone. */
s32 CritterLoadStartNext(void)
{
    char buf[32];
    CritterFileHeader *tableBase;
    s32 i;
    s32 j;
    CritterFileHeader *entry;
    CritterPackedType *sub;
    CritterDescriptor *desc;

    tableBase = CritterFileHdrs;
    for (i = 0; i < CritterFileNum; i++) {
        entry = &tableBase[i];
        if (entry->initialized != 1) {
            continue;
        }
        for (j = 0; j < entry->ncrittypes; j++) {
            sub = &entry->crittypes[j];
            desc = sub->desc;
            if (desc == NULL) {
                continue;
            }
            switch (desc->loaded) {
            case 0:
                break;
            case 1:
                GetCritterDesc(buf, desc);
                MBOX_BGLoadModelStart(buf, desc->model);
                crit_load_desc = desc;
                atree_finfo = NULL;
                return 1;
            case 2:
                return 1;
            case 3:
                CritterLoadFinish((CritterPackedType *)sub);
                break;
            case 4:
                break;
            default:
                break;
            }
        }
        if (j == entry->ncrittypes) {
            entry->initialized = 2;
        }
    }
    return 0;
}

/* ===== auto/text_8003F5B4.c ===== */
/* Functions from 0x8003F5B4 to 0x8003F5D4, found by decomp-toolkit. */

/* 0x8003F5B4 -- advance the byte destination unless the loader is user-owned. */
void CritterBGLoadFile(MLFILE *loader)
{
    if (loader->done == FINFO_USER) {
        return;
    }
    loader->destbuf += loader->destbufsize;
}

/* ===== auto/text_8003F414.c ===== */



static inline void formatSlotName_8003F414(char *buf, CritterDescriptor *p) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (*gLevelEnemyDesc[i] == 0x20) {
            sprintf(buf, "monsters/%s_%s", p->name, gLevelEnemyDesc[i] + 4);
            break;
        }
    }
}

/* 0x8003F414 -- poll the active background model request and advance it to
 * the texture/model-finalization stage. */
s32 CritterLoadDone(s32 maxBytes)
{
    char buf[32];
    CritterDescriptor *desc;
    s32 result;
    MLFILE *handle;
    s32 size;

    result = 0;
    desc = crit_load_desc;
    if (desc->loaded == 1) {
        if (MBOX_BGLoadModelDone() != 0) {
            desc->loaded = 2;
            GetCritterDesc(buf, desc);
            size = FileSize(buf, "anim");
            if (maxBytes != 0 && size > maxBytes) {
                size = maxBytes;
            }
            atree_finfo = StartFileRead(buf, "anim", 0, size,
                                         (char *)desc->atreelist,
                                         (void *)CritterBGLoadFile);
        }
    } else {
        handle = atree_finfo;
        if (handle != NULL) {
            enum FinfoState *done = &handle->done;
            if (*done != FINFO_IN_USE) {
                *done = FINFO_FREE;
                desc->loaded = 3;
                SetupAtreeList((s32)desc->atreelist, desc->model, -1);
                InitTexMods((s32)desc->atreelist, desc->model);
                result = 1;
            }
        } else {
            result = 1;
        }
    }
    return result;
}

/* ===== auto/text_8003F3AC.c ===== */

/* 0x8003F3AC -- allocate a load slot, read the file, and build its header. */
s32 CritterLoadFile(const char *wad, const char *name)
{
    s32 idx;
    idx = CritterFileNum++;
    CritterFiles[idx] = AllocFile(wad, name);
    CritterInitHeader(&CritterFileHdrs[idx], CritterFiles[idx]);
    return idx;
}

/* ===== auto/text_8003F1F0.c ===== */




static inline CritterSubnode *AllocSlot_8003F1F0(void) {
    s32 i;

    for (i = 0; i < NumCritterAnimInsts; i++) {
        if (CritterAnimInsts[i].root == NULL) {
            break;
        }
    }
    if (i >= 1) {
        ErrorPrintf("Too many Critter Anim Insts: %d", i);
        return NULL;
    }
    if (i == NumCritterAnimInsts) {
        NumCritterAnimInsts++;
    }
    return (CritterSubnode *)&CritterAnimInsts[i];
}

void CritterAddAnimInsts(Critter *c, f32 *matrix)
{
    CritterAddAnim *node;
    CritterSubnode *record;
    CritterSubnode *tail;
    void *parent;

    node = c->hdr->addanim;
    while (node != NULL) {
        record = CritterNewAnimInst();
        if (record != NULL) {
            if (c->addaniminst != NULL) {
                tail = (CritterSubnode *)c->addaniminst;
                while (tail->next != NULL) {
                    tail = tail->next;
                }
                tail->next = record;
            } else {
                c->addaniminst = record;
            }
            if (node->atreehdr != NULL) {
                parent = enemy_root_node;
                if ((node->flags & 1) != 0) {
                    if ((s8)node->node[0] != 0) {
                        parent = AtreeFindNode(&c->atree,
                                               node->node, 8);
                        if (parent == NULL) {
                            parent = c->root;
                        }
                    } else {
                        parent = c->root;
                    }
                }
                record->root = MBNewNode(parent, matrix, 1);
                record->root->mat[3][0] = node->offset[0];
                record->root->mat[3][1] = node->offset[1];
                record->root->mat[3][2] = node->offset[2];
                record->atree.root =
                    AtreeInit(node->atreehdr, &record->atree, 0, 0x800);
                MBNodeSetParent(record->atree.root->obj, record->root);
            } else {
                ErrorPrintf("Bad critter anim inst: %s", node->desc);
            }
        }
        node = node->next;
    }
}

/* ===== auto/text_8003EEF8.c ===== */












static inline MBObject *Obj3EE_GetSlot(Critter *o, s32 i) {
    MBObject *d = o->root;
    MBObject *p;
    if (i < 0) {
        return d;
    }
    p = o->atree.firstanode[i].obj;
    if (p == NULL) {
        p = d;
    }
    return p;
}

static inline s32 Obj3EE_Find(struct atreeheader *res, char *name) {
    s32 ret = -1;
    if (res != NULL && name != NULL && name[0] != 0 && name[1] != 0) {
        ret = AtreeFindNodeIdx(res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

void CritterInitColnodes(Critter *obj) {
    s32 i;
    CritterColDescriptor *parts;
    CritterHitNode *e;
    s32 n;
    CritterDamageDef *a;
    CritterFileHeader *list;
    s32 k;
    s32 idx;
    f32 zero;

    if (obj->hdr->ncolnodes > 0) {
        parts = &obj->hdr->header->colnodes[obj->hdr->colnodeidx];
        obj->hitnodeidx = -1;
        zero = 0.0f;
        for (i = 0; i < obj->hdr->ncolnodes; i++) {
            e = &obj->colnodes[i];
            e->colnode = &parts[i];
            if (e->colnode->nodeidx >= 0) {
                e->mbnode = Obj3EE_GetSlot(obj, e->colnode->nodeidx);
            } else {
                e->mbnode = NULL;
            }
            e->flashnode = e->mbnode;
            if (e->mbnode != NULL) {
                if (e->colnode->flashnode[0] != 0) {
                    if (e->colnode->flashnode[0] == '-') {
                        for (n = e->colnode->flashnode[1] - '0'; n > 0; n--) {
                            e->flashnode = ((MBObject *)e->flashnode)->parent;
                        }
                    } else if (e->colnode->flashnode[0] == '+') {
                        for (n = e->colnode->flashnode[1] - '0'; n > 0; n--) {
                            e->flashnode = ((MBObject *)e->flashnode)->child;
                        }
                    } else {
                        e->flashnode = Obj3EE_GetSlot(obj, Obj3EE_Find(obj->hdr->atreehdr, e->colnode->flashnode));
                    }
                }
            }
            MBTreeSetZsortAdd(e->mbnode, e->colnode->zmod, 1);
            e->flashwhite = -1;
            e->damage = zero;
            e->maxdamage = e->colnode->maxdamage * obj->health;
            idx = e->colnode->destroyidx;
            list = obj->hdr->header;
            k = (s32)obj->hdr->desc->atreelist;
            if (idx >= 0) {
                a = &list->damage[idx];
                CritterInitSfx(list, a->fxidx, (int)k);
                CritterInitSfx(list, a->loopfxidx, (int)k);
                CritterInitSfx(list, a->endfxidx, (int)k);
                CritterInitSfx(list, a->hitfxidx, (int)k);
                if (a->type == 6) {
                    SafeRockHide = 1;
                }
            }
            if ((gControllerButtons & 0x10) && gGameOptions.showpos != 0) {
                e->dmgdbgnode = DmgFxCircleAdd(e->colnode->rad, 0.0f, 0.0f, e->mbnode, (f32 *)e->colnode->offset, (s32)0x7F);
            }
        }
    }
}

/* ===== auto/text_8003EDC4.c ===== */

static inline void clearSubRefs(Critter *ctx, s32 i) {
    s32 j;
    for (j = 0; j < ctx->hdr->nmoves; j++) {
        if (i == ctx->hdr->moves[j].nodeidx) {
            ctx->hdr->moves[j].nodeidx = -1;
        }
    }
}

/* 0x8003EDC4 -- recursively remove a collision-node chain and clear every
 * animation/move/hit-node reference that pointed at the removed nodes. */
void CritterRemoveColnodeSub(Critter *c, MBObject *node, s32 mode)
{
    MBObject *next;
    s32 i;

    while (node != NULL) {
        if (node->child != NULL) {
            CritterRemoveColnodeSub(c, node->child, 2);
        }
        next = node->next;
        MBRemoveNode(node, 0);

        CritterColnodeUpdateMoves(c, node);

        for (i = 0; i < c->hdr->ncolnodes; i++) {
            CritterHitNode *hit = &c->colnodes[i];
            if (hit->mbnode == node) {
                hit->mbnode = NULL;
            }
        }

        if (mode != 2) {
            break;
        }
        node = next;
    }
}

/* ===== auto/text_8003EB8C.c ===== */





/* 0x8003EB8C -- step skin effects and service the per-node flash/fade
 * counters without leaving temporary texture flags on the attachment node. */
void CritterUpdateSkinfx(Critter *c)
{
    s32 i;
    CritterHitNode *node;
    u32 savedFlags;

    savedFlags = 0;
    ProcessSkinFX((f32 *)&c->skinfx, c->root,
                  c->noskinfxnode);
    if (c->noskinfxnode != NULL) {
        u32 *flags = &c->noskinfxnode->flags;
        /* Save the original flags while enabling the temporary skin effect. */
        *flags = (savedFlags = *flags) | 0x10;
    }

    for (i = 0; i < c->hdr->ncolnodes; i++) {
        s32 counter = c->colnodes[i].flashwhite;
        node = &c->colnodes[i];
        if (counter > 0) {
            /* lint-allow-next-line FM007: MBTreeSetAltTex mask ~3: clears the low two texture-select bits the call then sets */
            MBTreeSetAltTex(node->flashnode, 0xFFFFFFFC, gWhiteTex, 1);
            MBTreeSetAmbientAdd(node->flashnode, 0xFF, 1);
            node->flashwhite--;
        } else if (node->flashwhite == 0) {
            /* lint-allow-next-line FM007: MBTreeSetAltTex all-ones mask: the API's "no alternate texture" argument */
            MBTreeSetAltTex(node->flashnode, 0xFFFFFFFF, 0, 1);
            MBTreeSetAmbientAdd(node->flashnode, 0, 1);
            node->flashwhite = -1;
        }
    }

    if (c->flashwhite > 0) {
        /* lint-allow-next-line FM007: MBTreeSetAltTex mask ~3: clears the low two texture-select bits the call then sets */
        MBTreeSetAltTex(c->root, 0xFFFFFFFC, gWhiteTex, 1);
        MBTreeSetAmbientAdd(c->root, 0xFF, 1);
        c->flashwhite--;
    } else if (c->flashwhite == 0) {
        /* lint-allow-next-line FM007: MBTreeSetAltTex all-ones mask: the API's "no alternate texture" argument */
        MBTreeSetAltTex(c->root, 0xFFFFFFFF, 0, 1);
        MBTreeSetAmbientAdd(c->root, 0, 1);
        c->flashwhite = -1;
    }
    if (c->freezetime > 0) {
        c->freezetime -= gFrameTicks;
        if (c->freezetime <= 0) {
            /* lint-allow-next-line FM007: MBTreeSetAltTex all-ones mask: the API's "no alternate texture" argument */
            MBTreeSetAltTex(c->root, 0xFFFFFFFF, 0, 1);
            c->freezetime = 0;
        } else if (c->freezetime < 180 && (c->freezetime & 8) != 0) {
            /* lint-allow-next-line FM007: MBTreeSetAltTex all-ones mask: the API's "no alternate texture" argument */
            MBTreeSetAltTex(c->root, 0xFFFFFFFF, 0, 1);
        } else {
            /* lint-allow-next-line FM007: MBTreeSetAltTex mask ~3: clears the low two texture-select bits the call then sets */
            MBTreeSetAltTex(c->root, 0xFFFFFFFC, (u32)c->freezetex, 1);
        }
    }
    if (c->addambient > 0) {
        s32 ambient = c->addambient;
        c->addambient -= 16;
        if (c->addambient < 0) {
            c->addambient = 0;
            ambient = 0;
        }
        MBTreeSetAmbientAdd(c->root, ambient, 1);
    }
    if (c->noskinfxnode != NULL) {
        c->noskinfxnode->flags = savedFlags;
    }
}

/* ===== auto/text_8003EA4C.c ===== */

/* 0x8003EA4C -- tear down a critter instance: detach scene nodes, kill sfx,
 * recurse into linked children, free colnode list, then clear the slot. */
void CritterDelInst(Critter *c)
{
    CritterSubnode *node;

    if (c->hdr->desc->etype == 4) {
        del_target(c->mtx);
        if (c->parent == NULL) {
            BossDeath();
        }
    }
    if (c->child != NULL) {
        CritterDelInst(c->child);
        c->child = NULL;
    }
    if (c->dmgdbgnode != NULL) {
        MBRemoveNode(c->dmgdbgnode, 1);
    }
    if (c->shadow != NULL) {
        MBRemoveNode(c->shadow, 0);
    }
    SfxDeleteParented(c->root, 1, -1);
    if (c->coldbgnode != 0) {
        MBRemoveNode(c->dmgdbgnode, 2);
    }
    if (c->atree.root != NULL) {
        AtreeDelete(&c->atree);
    }
    if (c->mbnode != NULL) {
        MBRemoveNode(c->mbnode, 0);
    }
    c->root = NULL;
    while ((node = c->addaniminst) != NULL) {
        if (node->atree.root != NULL) {
            AtreeDelete(&node->atree);
        }
        if (node->root != NULL) {
            MBRemoveNode(node->root, 1);
        }
        node->root = NULL;
        c->addaniminst = ((CritterSubnode *)c->addaniminst)->next;
    }
    c->hdr = NULL;
    c->state = 0;
}

/* ===== auto/text_8003E920.c ===== */
/* 0x8003E920 -- bind a fresh critter instance to its loaded header: reset move
 * bookkeeping, scale starting health by the level, and zero the per-move and
 * hit-node scratch tables. */
void CritterInitInst(Critter *c, struct CritterHeader *hdr)
{
    s32 i;
    u8 *h;

    h = (u8 *)hdr;
    c->hdr = hdr;
    c->state = 0;
    c->move = -1;
    c->dmove = 0;
    c->pattern = -1;
    c->dpattern = -1;
    c->patidx = -1;
    c->tgtpidx = -1;
    c->dtgtpidx = -1;
    c->grabpidx = -1;
    c->killfxidx = -1;
    c->flashwhite = -1;
    c->addambient = 0;
    c->freezetex = -1;
    c->freezetime = 0;
    c->blindtime = 0;
    c->maxfballtime = 0.0f;
    c->moverad = 0.0f;
    c->health = ((CritterPackedType *)h)->health * gCurLevel->ene_health;
    for (i = 0; i < 4; i++) {
        c->playerDamage[i].received = 0.0f;
        c->playerDamage[i].receivedTime = 0.0f;
        c->playerDamage[i].dealt = 0.0f;
        c->playerDamage[i].dealtTime = 0.0f;
    }
    for (i = 0; i < 4; i++) {
        c->fxhitidx[i] = -1;
    }
    if ((s16)((CritterPackedType *)h)->nmoves > 0) {
        memset(c->movetime, 0, ((CritterPackedType *)h)->nmoves * 4);
    }
    if ((s16)((CritterPackedType *)h)->npatterns > 0) {
        memset(c->patterntime, 0, ((CritterPackedType *)h)->npatterns * 4);
    }
    if ((s16)((CritterPackedType *)h)->ncolnodes > 0) {
        memset(c->colnodes, 0, ((CritterPackedType *)h)->ncolnodes * 92);
    }
}

/* ===== auto/text_8003E7D0.c ===== */

/* 0x8003E7D0 -- create the optional HUD meter and attach the optional
 * in-world red health-fill geometry described by the critter header. */
void CritterAddHealthMeter(Critter *c)
{
    CritterPackedType *header;
    s32 meter;
    s32 style;
    void *match;
    void *root;

    header = c->hdr;
    meter = -1;
    if ((header->flags & 4) != 0) {
        style = (header->flags & 8)
                != 0 ? 1 : 0;
        meter = HealthMeterStart(
            header, header->meternpieces,
            header->meterwidth,
            header->meterbordl,
            header->meterbordr,
            style, c->health);
    }
    c->meteridx = (s16)meter;

    if ((header->flags & 0x800)
        != 0) {
        match = AtreeMatch(
            c->hdr->desc->atreelist,
            "GMETER", 1);
        if (match != NULL) {
            c->geometer.root =
                AtreeInit(match, &c->geometer, 0, 0x800);
            MBNodeSetParent(c->geometer.root->obj, c->mbnode);
            MBTreeSetFlags(c->geometer.root->obj, 0x02000000, 0);

            root = c->geometer.root->obj;
            ((MBObject *)root)->mat[3][0] =
                ((MBObject *)root)->mat[3][0] +
                c->hdr->meterdelta[0];
            ((MBObject *)c->geometer.root->obj)->mat[3][1] +=
                c->hdr->meterdelta[1];
            ((MBObject *)c->geometer.root->obj)->mat[3][2] +=
                c->hdr->meterdelta[2];

            c->geometer_bar =
                AtreeFindNode(&c->geometer, "RED_FILLE", 9);
        }
    }
}

/* ===== auto/text_8003E3E8.c ===== */

static inline void *getLinkedEnt(u8 *obj, s32 idx) {
    void *p;
    if (idx < 0) {
        return NULL;
    }
    p = *(void **)(*(u8 **)(obj + 0xB4) + idx * 0x28);
    if (p == NULL) {
        return NULL;
    }
    return p;
}

void CritterInitGeo(Critter *arg0_, f32 (*arg1_)[4], s32 arg2) {
    u8 *arg0 = (u8 *)arg0_;
    u8 *arg1 = (u8 *)arg1_;
    s32 flags = 0;
    u8 *def = *(u8 **)(arg0 + 4);
    u8 *p;
    s32 hit;
    s32 id;

    *(void **)(arg0 + 0x6C) = MBNewNode(enemy_root_node, gIdentityMatrix, 1);
    *(f32 *)(arg0 + 0xF8) = yaw2(*(f32 *)(arg1 + 0x20), *(f32 *)(arg1 + 0x28));
    *(f32 *)(arg0 + 0xFC) = *(f32 *)(arg0 + 0xF8);
    CopyMat3((f32 *)gIdentityMatrix, (f32 *)(arg0 + 0xC));
    *(f32 *)(arg0 + 0x3C) = *(f32 *)(arg1 + 0x30);
    *(f32 *)(arg0 + 0x40) = *(f32 *)(arg1 + 0x34);
    *(f32 *)(arg0 + 0x44) = *(f32 *)(arg1 + 0x38);
    YawMat3(*(f32 *)(arg0 + 0xFC), (f32 *)(arg0 + 0xC));
    if (!(*(u32 *)(def + 0x5C) & 0x1000)) {
        flags |= 0x800;
    }
    *(void **)(arg0 + 0x74) = AtreeInit((void *)(*(s32 *)(def + 0x138)), arg0 + 0x74, 0, flags);
    *(s32 *)(arg0 + 0xC0) = **(s32 **)(arg0 + 0x74);
    MBNodeSetParent((void *)(**(s32 **)(arg0 + 0x74)), *(void **)(arg0 + 0x6C));
    if (*(u32 *)(def + 0x5C) & 1) {
        id = *(s16 *)(*(u8 **)(*(u8 **)(arg0 + 4) + 0x120) + 0x22);
        *(void **)(arg0 + 0xC4) = MBNewObject(
            MBOX_ReallyFindObject(shadowdesc[arg2 > 2 ? 1 : arg2], id, id, 1), gIdentityMatrix, 0, 0x880);
        *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x30) = *(f32 *)(arg0 + 0x3C);
        *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x34) = *(f32 *)(arg0 + 0x40);
        *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x38) = *(f32 *)(arg0 + 0x44);
        *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x54) = 3.0f;
        *(s16 *)(*(u8 **)(arg0 + 0xC4) + 0x68) = -0x20;
    }
    *(void **)(arg0 + 0xC8) = getLinkedEnt(arg0, *(s16 *)(def + 0x56));
    if (*(u32 *)(def + 0x5C) & 0x10) {
        p = *(u8 **)(arg0 + 0xC8);
        if (p != NULL && *(void **)(p + 0x74) != NULL) {
            *(void **)(arg0 + 0xC8) = *(void **)(p + 0x74);
        }
    }
    *(void **)(arg0 + 0xCC) = getLinkedEnt(arg0, *(s16 *)(def + 0x58));
    *(void **)(arg0 + 0xDC) = getLinkedEnt(arg0, *(s16 *)(def + 0x5A));
    hit = FloorCollide((f32 *)(arg0 + 0x3C), 0, 0, 2, 5.0f, 4.0f, -1e+03f) ? 1 : 0;
    if (hit) {
        *(f32 *)(arg0 + 0x40) = *(f32 *)((u8 *)&gFloorCollisionResult + 0x34) + *(f32 *)(def + 0xB0);
        if (*(u8 **)(arg0 + 0xC4) != NULL) {
            CopyMat3((f32 *)&gFloorCollisionResult, (f32 *)(*(u8 **)(arg0 + 0xC4)));
            *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x30) = *(f32 *)(arg0 + 0x3C);
            *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x34) = *(f32 *)(arg0 + 0x40);
            *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x38) = *(f32 *)(arg0 + 0x44);
            *(f32 *)(*(u8 **)(arg0 + 0xC4) + 0x34) = *(f32 *)((u8 *)&gFloorCollisionResult + 0x34);
        }
    } else {
        *(f32 *)(arg0 + 0x40) += *(f32 *)(def + 0xB0);
    }
    CopyMat4((f32 *)(arg0 + 0xC), *(void **)(arg0 + 0x6C));
    UnparentMatrix(*(void **)(arg0 + 0x6C), (f32 *)(*(s32 *)(*(u8 **)(arg0 + 0x6C) + 0x74)));
    CopyMat3((f32 *)(arg0 + 0xC), (f32 *)(arg0 + 0x3D8));
    *(f32 *)(arg0 + 0x418) = *(f32 *)(arg0 + 0x3C);
    *(f32 *)(arg0 + 0x41C) = *(f32 *)(arg0 + 0x40);
    *(f32 *)(arg0 + 0x420) = *(f32 *)(arg0 + 0x44);
    MulVec4Mat3((f32 *)(def + 0xC0), (f32 *)(arg0 + 0x5C), (f32 *)(arg0 + 0xC));
    *(f32 *)(arg0 + 0x5C) = *(f32 *)(arg0 + 0x3C) + *(f32 *)(arg0 + 0x5C);
    *(f32 *)(arg0 + 0x60) = *(f32 *)(arg0 + 0x40) + *(f32 *)(arg0 + 0x60);
    *(f32 *)(arg0 + 0x64) = *(f32 *)(arg0 + 0x44) + *(f32 *)(arg0 + 0x64);
    *(f32 *)(arg0 + 0x4C) = *(f32 *)(arg0 + 0x3C);
    *(f32 *)(arg0 + 0x50) = *(f32 *)(arg0 + 0x40) + *(f32 *)(def + 0xB4);
    *(f32 *)(arg0 + 0x54) = *(f32 *)(arg0 + 0x44);
    *(s32 *)(arg0 + 0xD0) = *(s32 *)(arg0 + 0xC0);
    GetWorldMat((void *)(*(s32 *)(arg0 + 0xD0)), (f32 *)(arg0 + 0x398), 0);
    if (*(f32 *)(*(u8 **)(arg0 + 4) + 0xA4) < 999.0f) {
        *(f32 *)(arg0 + 0x49C) = *(f32 *)(*(u8 **)(arg0 + 4) + 0xA0);
        *(f32 *)(arg0 + 0x4A0) = *(f32 *)(*(u8 **)(arg0 + 4) + 0xA4);
        *(f32 *)(arg0 + 0x4A4) = *(f32 *)(*(u8 **)(arg0 + 4) + 0xA8);
    } else {
        *(f32 *)(arg0 + 0x49C) = *(f32 *)(arg0 + 0x418);
        *(f32 *)(arg0 + 0x4A0) = *(f32 *)(arg0 + 0x41C);
        *(f32 *)(arg0 + 0x4A4) = *(f32 *)(arg0 + 0x420);
    }
}

/* ===== auto/text_8003E2E8.c ===== */
/* 0x8003E2E8 -- reserve the first free critter pool slot, wipe it, and stamp
 * it with a fresh index + rolling unique id. */
Critter *CritterEmptyInst(void)
{
    Critter *c;
    s32 i;
    s32 count;

    count = NumCritterInsts;
    for (i = 0; i < count; i++) {
        if (gCritterPool[i].hdr == NULL) {
            break;
        }
    }
    if (i >= 16) {
        ErrorPrintf("Too many Critter Insts: %d", i, count);
        return NULL;
    }
    if (i == count) {
        NumCritterInsts++;
        if (NumCritterInsts > MaxCritInsts) {
            MaxCritInsts = NumCritterInsts;
        }
    }
    c = &gCritterPool[i];
    memset(c, 0, sizeof(Critter));
    gCritterPool[i].index = (s16)i;
    gCritterPool[i].id = CritterNewID;
    if (++CritterNewID > 4095) {
        CritterNewID = 1;
    }
    return c;
}

/* ===== auto/text_8003E048.c ===== */









static inline MBObject *Obj3E_GetSlot(Critter *o, s32 i) {
    MBObject *p;
    if (i < 0) {
        return NULL;
    }
    p = o->atree.firstanode[i].obj;
    if (p == NULL) {
        return NULL;
    }
    return p;
}

Critter *CritterNewInst(s32 type, s32 sub, f32 (*arg2)[4]) {
    CritterPackedType *cdef;
    CritterPackedType *def;
    Critter *obj;
    Critter *prev;
    CritterPackedType *cur;
    Critter *child;
    struct atreeheader *info;
    MBObject *p;
    s32 idx;
    s32 n;

    def = gCritterHeaders[type][sub];
    if (def == NULL) {
        ErrorPrintf("No Critter type %d subtype %d loaded", type, sub);
        return NULL;
    }
    if (def->atreehdr == NULL) {
        return NULL;
    }
    obj = CritterEmptyInst();
    if (obj == NULL) {
        return NULL;
    }
    CritterInitInst(obj, def);
    CritterInitGeo(obj, arg2, sub);
    CritterAddAnimInsts(obj, (f32 *)obj->mtx);
    CritterInitColnodes(obj);
    CritterAddHealthMeter(obj);
    idx = def->childtype;
    prev = obj;
    obj->nkids = 0;
    while (idx >= 0) {
        cur = &def->header->crittypes[idx];
        child = CritterEmptyInst();
        CritterInitInst(child, cur);
        cdef = child->hdr;
        info = obj->hdr->atreehdr;
        child->atree = obj->atree;
        n = AtreeFindNodeIdx(info->nodeinfo, info->numnodes, child->hdr->rootnode, 0x10);
        child->atree.root = &obj->atree.firstanode[n];
        AtreeNodeSetParent(child->atree.root, 0, 0, 0);
        child->root = child->atree.root->obj;
        child->headnode = Obj3E_GetSlot(child, cdef->headidx);
        if (cdef->flags & 0x10) {
            p = child->headnode;
            if (p != NULL && p->parent != NULL) {
                child->headnode = p->parent;
            }
        }
        child->eyenode = Obj3E_GetSlot(child, cdef->eyeidx);
        child->noskinfxnode = Obj3E_GetSlot(child, cdef->noskinfxidx);
        CritterInitColnodes(child);
        CritterAddHealthMeter(child);
        prev->child = child;
        prev = child;
        child->parent = obj;
        idx = cur->childtype;
        obj->nkids++;
    }
    switch (obj->hdr->desc->etype) {
    case 8:
        obj->waypoint = (struct LookoutParam *)FindClosestWaypoint(1e+01f, obj->worldpos, 0);
        break;
    }
    return obj;
}

/* ===== auto/text_8003DE70.c ===== */


/* 0x8003DE70 -- create and configure a particle system from one descriptor. */
void CritterDoParticle(Critter *c, CritterSfxRecord *sfx, s32 node)
{
    f32 rate;
    f32 speed;
    f32 etime;
    s32 tex;
    u32 flags;
    u32 kind;
    void *parent;
    void *psys;

    rate = (f32)(30.0 * sfx->rate);
    flags = sfx->flags;
    tex = sfx->sfxidx;
    etime = sfx->maxlen;
    speed = (f32)(0.01 * (f64)sfx->alphamod);
    kind = flags & 0x0F000000;
    if ((flags & 0x4000) && node >= 0) {
        parent = Effects[node].node;
    } else if (c->movenode != NULL) {
        parent = c->movenode;
    } else {
        parent = c->mbnode;
    }
    switch (kind) {
    case 0x02000000:
        psys = MBNewPsysDefault(gIdentityMatrix, parent, 0, 1);
        if (psys != NULL) {
            MBPsysSetEVolume(psys, 0.2f, 0.2f);
            MBTreeSetFlags(psys, 0x880, 1);
            MBPsysSetPParm(psys, 3, 1.0f, 1.0f, 1.0f, 0.0f);
        }
        break;
    case 0x01000000:
    default:
        psys = MBNewPsysDefault(gIdentityMatrix, parent, 0, 1);
        MBPsysSetEVolume(psys, 0.5f, 0.5f);
        break;
    }
    if (psys == NULL) {
        ErrorPrintf("Critter unable to generate psys");
    } else {
        ((MBObject *)psys)->mat[3][0] = sfx->offset[0];
        ((MBObject *)psys)->mat[3][1] = sfx->offset[1];
        ((MBObject *)psys)->mat[3][2] = sfx->offset[2];
        MBPsysSetPTex(psys, tex);
        MBPsysSetERate4(rate, rate, rate, rate, psys);
        MBPsysSetETime(etime, 0.034f, psys);
        MBPsysSetPSpeed(psys, speed);
    }
}

/* ===== auto/text_8003DC64.c ===== */



/* 0x8003DC64 -- create one ordinary effect and apply owner, parent, color
 * and scale properties encoded by the critter sound descriptor. */
s32 CritterDoSfxSub(Critter *c, CritterSfxRecord *sfx, f32 *position,
                    s32 parented, u32 flags)
{
    u32 color;
    u32 treeFlags;
    u32 effectFlags;
    s32 useSceneRoot;
    s32 result;
    s32 effect;
    void *parent;
    f32 scale;

    effect = sfx->sfxidx;
    if (effect < 0) goto fail;
    treeFlags = 0x800;
    effectFlags = 0;
    if ((flags & 4) != 0) treeFlags |= 0x80080;
    if ((flags & 0x100000) != 0) treeFlags |= 0x80040;
    if ((flags & 0x1000) != 0) treeFlags |= 0x801000;
    if ((flags & 0x80000) != 0) treeFlags |= 0x40000000;
    useSceneRoot = flags & 0x2000;
    if (useSceneRoot != 0) treeFlags &= ~0x800;
    if ((flags & 0x10) != 0) effectFlags |= 0x200000;
    if ((flags & 0x8000) != 0) {
        effectFlags |= gCurWorldIdx == 8 ? 0x08000000 : 0x10000;
    }
    if ((flags & 0x10000) != 0) effectFlags |= 0x400000;
    if ((flags & 0x20000) != 0) effectFlags |= 0x02000000;
    if ((flags & 0x400000) != 0) effectFlags |= 0x04000000;
    if ((flags & 0x800000) != 0) effectFlags |= 0x20000000;

    result = StartFXSub(effect, position, effectFlags, treeFlags,
                        sfx->maxlen);
    SfxSetOwner(result, c->id | 0x1000);
    if (useSceneRoot != 0) {
        SfxSetParent(result, gMBPostSceneRoot);
    } else if ((flags & 0x40) != 0) {
        SfxSetMat(result, (f32 *)c->mbnode, NULL);
    } else if (parented) {
        if ((flags & 0x800) != 0) {
            parent = c->root->parent;
        } else if ((flags & 1) != 0) {
            parent = c->root;
        } else {
            parent = c->movenode;
        }
        SfxSetParent(result, parent);
    }
    color = sfx->color;
    if (color != 0xFFFFFFFF) {
        MBTreeSetColor(Effects[result].atree.root->obj, color, 1);
    }
    scale = sfx->scale;
    if (c->mbnode != NULL &&
        (c->mbnode->flags & 8) != 0) {
        scale *= c->mbnode->scale[1];
    }
    if (scale != 1.0) {
        MBTreeSetScale(scale, scale, scale, Effects[result].node);
    }
    goto done;

fail:
    result = -1;
done:
    return result;
}

/* ===== auto/text_8003D7E0.c ===== */

/* 0x8003D7E0 */
s32 CritterDoSfx(Critter *c, s32 sfx, f32 *position, s32 parented, s32 parentSfxIndex)
{
    CritterSfxRecord *entry;
    s32 result;
    u32 flags;
    f32 mtxTmp[16];
    u32 unusedHigh;
    f32 world[3];
    u32 unusedLow;
    f32 color[3];
    f32 scale;
    f32 skinValue;
    s32 nodeCount;
    s32 audio;
    s16 skinParam;

    result = -1;
    if (sfx < 0) {
        return -1;
    }
    entry = &c->hdr->header->sfx[sfx];
    flags = entry->flags;

    if ((flags & 0x400) != 0) {
        if ((gControllerButtons & 0x80) != 0) {
            return -1;
        }
        MBTreeSetFlags(c->root, 1, 0);
        MBTreeSetFlags(c->root->child, 2, 2);
    }

    if (c->mbnode != NULL &&
        (c->mbnode->flags & 8) != 0) {
        scale = c->mbnode->scale[1];
    } else {
        scale = 1.0f;
    }
    color[0] = entry->offset[0] * scale;
    color[1] = entry->offset[1] * scale;
    color[2] = entry->offset[2] * scale;

    if ((flags & 0x0F000000) != 0) {
        CritterDoParticle(c, entry, parentSfxIndex);
    } else if ((flags & 0x100) != 0) {
        skinValue = entry->rate;
        nodeCount = (s32)(30.0 * entry->maxlen);
        skinParam = entry->zmod;
        if (entry->sfxidx >= 0) {
            SetSkinFX((u8 *)&c->skinfx, entry->sfxidx,
                      nodeCount, skinParam, skinValue);
        } else {
            SetSkinFX((u8 *)&c->skinfx, gDeathFx[c->dmgtype & 0xF], 10,
                      0, 0.5f);
        }
    } else if ((flags & 0x200) != 0) {
        nodeCount = 0;
        parentSfxIndex = 0;
        /* The members are recovered, but reusing the consumed parentSfxIndex
         * as a byte-offset induction variable remains source-shape debt.
         * With the current deferred-inline edge, &c->hitnodes[ncolnodes]
         * preserves 289 instructions but changes +0x190 from li to addi.
         * The narrower named descriptor/flags access is whole-object neutral;
         * the earlier blanket claim that typing it loses an instruction no
         * longer applies in this source context (R115). */
        for (; nodeCount < c->hdr->ncolnodes;
             nodeCount++, parentSfxIndex += sizeof(CritterHitNode)) {
            u8 *node = (u8 *)c + offsetof(Critter, colnodes) + parentSfxIndex;
            if ((((CritterHitNode *)node)->colnode->flags & 1) == 0) {
                world[0] = ((CritterHitNode *)node)->position[0] + color[0];
                world[1] = ((CritterHitNode *)node)->position[1] + color[1];
                world[2] = ((CritterHitNode *)node)->position[2] + color[2];
                result = CritterDoSfxSub(c, entry, world, 0, flags);
            }
        }
    } else if (entry->sfxidx >= 0) {
        if ((flags & 0x801) != 0) {
            parented = 1;
            world[0] = color[0];
            world[1] = color[1];
            world[2] = color[2];
        } else if ((flags & 0x80) != 0) {
            parented = 0;
            world[0] = c->initpos[0] + color[0];
            world[1] = c->initpos[1] + color[1];
            world[2] = c->initpos[2] + color[2];
        } else if ((flags & 0x40) != 0) {
            if (c->movenode != NULL) {
                GetWorldMat(c->movenode, mtxTmp, color);
                world[0] = mtxTmp[12];
                world[1] = mtxTmp[13];
                world[2] = mtxTmp[14];
            } else {
                world[0] = c->worldpos[0];
                world[1] = c->worldpos[1];
                world[2] = c->worldpos[2];
            }
            if (position != NULL) {
                world[0] = position[0] + world[0];
                world[1] = position[1] + world[1];
                world[2] = position[2] + world[2];
            }
            parented = 0;
        } else if (position != NULL) {
            world[0] = position[0] + color[0];
            world[1] = position[1] + color[1];
            world[2] = position[2] + color[2];
        } else {
            world[0] = color[0];
            world[1] = color[1];
            world[2] = color[2];
        }
        result = CritterDoSfxSub(c, entry, world, parented, flags);
    } else {
        result = -1;
    }

    audio = entry->sndidx;
    if (audio >= 0) {
        if (c->move >= 0 &&
            (c->hdr->moves)[c->move].type == 17) {
            AudioPlay3DSel(audio, 224, c->worldpos, 0);
        } else {
            AudioPlay3DSel(audio, 224, c->worldpos, 1);
        }
    }
    if ((flags & 2) != 0) {
        ShakeCamera(0, 0, 90, 0.1f, 100);
    }
    if ((flags & 0x20) != 0) {
        SafeRockSetup();
    }
    if ((entry->flags & 0x40000) != 0) {
        if (c->killfxidx >= 0) {
            ErrorPrintf("Critter: > 1 killfx");
        } else {
            c->killfxidx = (s16)result;
        }
    }
    if (entry->nextfxidx >= 0) {
        CritterDoSfx(c, entry->nextfxidx, position, parented, result);
    }
    return result;
}

/* ===== auto/text_8003D0A4.c ===== */













static inline f32 SetArcScaled8003D0A4(Effect *entry, CritterDamageDef *e, f32 time, f32 scale) {
    f32 dur = time * ((level_data *)gCurLevel)->ene_damage;
    f32 amp = e->radius * scale;
    f32 grav = e->hitrad * scale;

    entry->damage = dur;
    entry->mindp = e->arc;
    entry->damageradius = amp;
    entry->damagetype = e->dmgtype;
    return grav;
}


/* 0x8003D0A4 -- execute the visual/sound payload attached to an action
 * descriptor at either a supplied world position or the critter node.
 * Xbox/PS2 call this larger routine CritterDoDamageFX: attack amount and
 * physical hit radius are distinct locals, not successive uses of one
 * radius. The PDB also records speed before scale; that order agrees with
 * the GC saved-FPR lifetimes. Remaining local/frame provenance is partial. */
s32 CritterDoTexmodNode(Critter *c, s32 action, s32 local, f32 *position)
{
    /* PDB pos/vel/offset are float[4]; GC uses xyz only. This joint layout
     * reproduces the live GC stack slots without byte pads or a reserve. */
    f32 world[4];
    f32 velocity[4];
    f32 offset[4];
    f32 angularVelocity[3];
    CritterFileHeader *container;
    CritterDamageDef *desc;
    s32 result;
    u32 flags;
    CritterSfxRecord *sfxDesc;
    CritterSfxRecord *hitDesc;
    s32 morph;
    s32 morphTarget;
    f32 speed;
    f32 scale;
    f32 amount;
    f32 hitrad;
    f32 damage;
    f32 damageRadius;
    f32 yaw;

    container = c->hdr->header;
    desc = &container->damage[action];
    if ((desc->flags & 0x4000) != 0 &&
        (f64)c->maxfballtime > 0.0 && desc->type != 1) {
        return -1;
    }
    if (c->mbnode != NULL &&
        (c->mbnode->flags & 8) != 0) {
        scale = c->mbnode->scale[1];
    } else {
        scale = 1.0f;
    }
    offset[0] = desc->offset[0] * scale;
    offset[1] = desc->offset[1] * scale;
    offset[2] = desc->offset[2] * scale;
    if (local) {
        world[0] = offset[0];
        world[1] = offset[1];
        world[2] = offset[2];
        if (position != NULL) {
            MulBodyVecMat4(position, position, &c->mtx[0][0]);
            world[0] = position[0] + world[0];
            world[1] = position[1] + world[1];
            world[2] = position[2] + world[2];
        }
    } else if (position != NULL) {
        MulVecMat3(offset, world, &c->mtx[0][0]);
        world[0] = position[0] + world[0];
        world[1] = position[1] + world[1];
        world[2] = position[2] + world[2];
    } else {
        MulVecMat4(offset, world, &c->mtx[0][0]);
    }

    result = CritterDoSfx((Critter *)c, desc->fxidx, world, local, -1);
    if (result < 0) {
        goto done;
    }

    flags = 0x801;
    sfxDesc = &container->sfx[desc->fxidx];
    amount = desc->amount;
    if (c->hdr->desc->etype != 4) {
        flags |= 8;
        CritterSetFxHitTime(999.0f, c, Effects[result].id);
    }

    switch (desc->type) {
    case 1:
        flags |= 6;
        if ((desc->flags & 0x4000) != 0 &&
            (f64)c->maxfballtime > 0.0) {
            Effects[result].endtime = gClockTime + c->maxfballtime;
        }
        break;
    case 2:
        flags |= 0x30;
        break;
    case 3:
    case 5:
    case 6:
        flags |= 0x20;
        break;
    case 8:
        flags |= 0x20;
        break;
    case 4:
        amount = -1.0f;
        flags = 0;
        break;
    }

    if ((desc->dmgtype & DMG_ARROW) != 0) {
        flags |= DMG_ARROW;
    }
    if ((desc->flags & 0x40) != 0) {
        flags &= ~6;
    }
    if ((desc->flags & 0x1000) != 0) {
        flags &= ~1;
    }
    if ((desc->flags & 0x2000) != 0) {
        flags |= 0x400;
    }
    Effects[result].flags |= flags;

    if ((sfxDesc->flags & 0x10) != 0 && desc->hitfxidx < 0) {
        PlaceEffectOnFloor(result, (f32 *)Effects[result].node);
    }
    if (desc->type != 1) {
        if (0.0f != desc->angle) {
            YawMat3(desc->angle, (f32 *)Effects[result].node);
        }
        if (0.0f != desc->pitch) {
            WPitchMat3((f32 *)Effects[result].node, desc->pitch);
        }
    }

    if (amount >= 0.0f) {
        damageRadius = desc->radius * scale;
        damage = amount * gCurLevel->ene_damage;
        hitrad = desc->hitrad * scale;
        Effects[result].damage = damage;
        Effects[result].mindp = desc->arc;
        Effects[result].damageradius = damageRadius;
        Effects[result].damagetype = desc->dmgtype;

        if (desc->hitfxidx >= 0) {
            hitDesc = &container->sfx[desc->hitfxidx];
            SfxSetHit(result, hitDesc->sfxidx, hitDesc->sndidx,
                      hitDesc->sndidx);
            if ((hitDesc->flags & 0x10) != 0) {
                Effects[result].flags |= 0x200000;
            }
        }

        if (desc->loopfxidx >= 0) {
            morphTarget = container->sfx[desc->loopfxidx].sfxidx;
            morph = 0;
            if (desc->endfxidx >= 0) {
                morph = container->sfx[desc->endfxidx].sfxidx;
            }
            speed = desc->duration;
            if ((f64)speed <= 0.0) {
                speed = 15.0f;
            }
            SfxSetMorph(speed, result, morphTarget, morph);
            if ((desc->flags & 0x800) != 0) {
                Effects[result].flags |= 0x8000;
            }
            if ((desc->dmgtype & DMG_STICKY) != 0) {
                Effects[result].webtime = speed;
                Effects[result].flags &= ~0x20;
            }
        }

        if (desc->speed_min > 0.0f) {
            speed = (f32)(((f64)(damage = c->difficulty) < 0.5)
                              ? 0.5
                              : ((f64)damage > 1.5)
                                    ? 1.5
                                    : (f64)damage);
            speed = (f32)(0.75 * ((f64)speed - 0.5)) *
                        (desc->speed_max - desc->speed_min) +
                    desc->speed_min;

            if ((desc->flags & 4) != 0) {
                velocity[0] = c->mtx[2][0];
                velocity[1] = c->mtx[2][1];
                velocity[2] = c->mtx[2][2];
            } else if ((desc->flags & 1) != 0 && c->tgtpidx >= 0) {
                GetPlayerColPos(c->tgtpidx, velocity);
                velocity[0] -= ((MBObject *)Effects[result].node)->mat[3][0];
                velocity[1] -= ((MBObject *)Effects[result].node)->mat[3][1];
                velocity[2] -= ((MBObject *)Effects[result].node)->mat[3][2];
            } else {
                velocity[0] = c->mtx[2][0];
                velocity[1] = c->mtx[2][1];
                velocity[2] = c->mtx[2][2];
                velocity[1] = -0.5f;
            }

            if ((desc->flags & 8) == 0) {
                CalcTargetDir(velocity, speed,
                              (f32)(1.0 / (f64)speed),
                              desc->weight,
                              0.0f);
            } else {
                NormalVector(velocity);
            }

            if (desc->type == 1) {
                if (0.0f != desc->angle ||
                    0.0f != desc->dyaw) {
                    yaw = desc->angle;
                    if (desc->dyaw > 0.0f) {
                        yaw += 0.5 *
                                   -(f64)desc->dyaw +
                               (f64)Random(desc->dyaw);
                    }
                    YawVec3(velocity, velocity, yaw);
                }
                if ((desc->flags & 8) != 0 &&
                    0.0f != desc->pitch) {
                    PitchVec3(velocity, velocity, desc->pitch);
                }
            }
            velocity[0] *= speed;
            velocity[1] *= speed;
            velocity[2] *= speed;

            if ((sfxDesc->flags & 8) != 0) {
                angularVelocity[0] = Random(1.570796327f);
                angularVelocity[1] = 0.0f;
                angularVelocity[2] = Random(1.570796327f);
                SfxSetPhysics(result, velocity, angularVelocity,
                            desc->weight, hitrad);
            } else {
                SfxSetPhysics(result, velocity, NULL, desc->weight,
                            hitrad);
            }
        } else {
            SfxSetPhysics(result, NULL, NULL, desc->weight, hitrad);
        }

        if ((gControllerButtons & 0x10) != 0 && gGameOptions.showpos != 0) {
            DmgFxAdd(result);
        }
    }
done:
    return result;
}

/* ===== auto/text_8003CA98.c ===== */
static inline void CritterReleasePlayer_8003CA98(Critter *c, CritterDamageDef *damageDef, f32 *dir, s32 held);
/* 0x8003CA98 -- dispatch one move action descriptor on activation or release. */
void CritterDoDamage(Critter *c, s32 action, s32 phase, s32 active)
{
    CritterDamageDef *desc;
    s16 type;
    s32 i;
    s32 node;
    u8 unused0[4];
    /* Original coin-velocity local is float[4]; only xyz is consumed. */
    f32 vel[4];
    u8 unused1[8];
    f32 dir[3];
    u8 unused2[4];

    desc = &c->hdr->header->damage[action];
    type = desc->type;
    switch (type) {
    case 5:
        if (active) {
            for (i = 0; i < SafeRockNum; i++) {
                node = CritterDoTexmodNode((Critter *)c, action, 0, gZeroVector);
                if (node >= 0) {
                    MBNodeSetParent(SfxGetNode(node),
                                    ItemGetNode(SafeRocks[i]));
                }
            }
        }
        break;
    case 6:
        if (active) {
            if (SafeRockNum != 0) {
                SafeRockIdx = SafeRockNearestTarget(c->tgtpidx);
                if (SafeRockIdx >= 0) {
                    node = CritterDoTexmodNode((Critter *)c, action, 0, gZeroVector);
                    if (node >= 0) {
                        s32 frames;
                        MBNodeSetParent(
                            SfxGetNode(node),
                            ItemGetNode(
                                SafeRocks[SafeRockIdx]));
                        frames = -1;
                        if (node >= 0) {
                            frames = Effects[node].atree.animinfo.numframes;
                        }
                        frames = frames - 1;
                        SafeRockActiveCounter[SafeRockIdx] =
                            (f32)(0.0333333 * (f64)frames);
                    }
                }
            }
        }
        break;
    case 8:
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 0, c->tgtpos);
        }
        break;
    case 0:
        CritterNodePlayerCollide((Critter *)c, (struct CritterDamageDef *)desc, 1);
        CritterNodeEnemyCollide((Critter *)c, (u8 *)desc);
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 1, NULL);
        }
        if (c->dmgdbgnode != NULL) {
            DmgFxCircleUpdate(c->dmgdbgnode, desc->radius, 1);
        } else if ((gControllerButtons & 0x10) && gGameOptions.showpos) {
            c->dmgdbgnode = DmgFxCircleAdd(desc->radius,
                                        desc->pitch,
                                        desc->angle, c->movenode,
                                        desc->offset, 0);
        }
        break;
    case 4:
        CritterFirePlayerCollide((Critter *)c, (struct CritterDamageDef *)((u8 *)((u8 *)desc)));
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 1, NULL);
        }
        if (c->dmgdbgnode != NULL) {
            DmgFxConeUpdate(c->dmgdbgnode, desc->hitrad,
                            desc->radius, desc->pitch,
                            desc->angle, 1);
        } else if ((gControllerButtons & 0x10) && gGameOptions.showpos) {
            c->dmgdbgnode = DmgFxConeAdd(desc->hitrad,
                                      desc->radius,
                                      desc->pitch,
                                      desc->angle, c->movenode,
                                      desc->offset, 0);
        }
        break;
    case 1:
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 0, c->moveOrigin);
        }
        break;
    case 7:
        if (phase == 1) {
            CritterGrabPlayer(c, desc);
            if (active) {
                CritterDoTexmodNode((Critter *)c, action, 0, c->moveOrigin);
            }
            if (c->dmgdbgnode != NULL) {
                DmgFxCircleUpdate(c->dmgdbgnode, desc->radius, 1);
            } else if ((gControllerButtons & 0x10) && gGameOptions.showpos) {
                c->dmgdbgnode = DmgFxCircleAdd(desc->radius,
                                            desc->pitch,
                                            desc->angle, c->movenode,
                                            desc->offset, 0);
            }
        } else if (phase == 2) {
            node = c->grabpidx;
            if (node >= 0) {
                CritterReleasePlayer_8003CA98(c, desc, dir, node);
            }
        }
        break;
    case 2:
    case 3:
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 1, NULL);
        }
        break;
    case 9:
        if (active) {
            f32 angle = acosf(desc->arc);
            vel[0] = c->initmat[2][0];
            vel[1] = c->initmat[2][1];
            vel[2] = c->initmat[2][2];
            YawVec3(vel, vel, desc->angle);
            PitchVec3(vel, vel, desc->pitch);
            vel[0] = vel[0] * desc->speed_min;
            vel[1] = vel[1] * desc->speed_min;
            vel[2] = vel[2] * desc->speed_min;
            BossSpewCoins(c->moveOrigin, vel, angle);
        }
        break;
    default:
        if (active) {
            CritterDoTexmodNode((Critter *)c, action, 1, NULL);
        }
        break;
    }
}

/* Detach the grabbed player and throw it along the critter's forward axis.
   Inlined into CritterDoDamage's phase-2 grab release. */
static inline void CritterReleasePlayer_8003CA98(Critter *c, CritterDamageDef *damageDef, f32 *dir, s32 held)
{
        Player *pp;
    u32 flags;

    pp = &gPlayers[held];
    PlayerUnsetParent(pp);
    dir[0] = ((MBObject *)c->mbnode)->mat[2][0];
    dir[1] = ((MBObject *)c->mbnode)->mat[2][1];
    dir[2] = ((MBObject *)c->mbnode)->mat[2][2];
    dir[1] = -0.1f;
    NormalVector(dir);
    flags = DMG_THROWN | DMG_BLOWNAWAY | DMG_KNOCKBACK;
    dir[0] = dir[0] * damageDef->speed_min;
    dir[1] = dir[1] * damageDef->speed_min;
    dir[2] = dir[2] * damageDef->speed_min;
    CritterDamagePlayer((s32 *)pp, (u8 *)c, (u8 *)damageDef, flags, dir, 0.5f, 0);
    c->grabpidx = -1;
}

/* ===== auto/text_8003C988.c ===== */



/* 0x8003C988 -- select an available move of the requested type, preferring
 * the candidate whose cooldown expires first. */
s32 CritterFindMoveType(Critter *c, s32 type, s32 mode)
{
    CritterMove *move;
    CritterPackedType *hdr;
    s32 i;
    s32 result;
    f32 best;
    f32 remaining;

    hdr = c->hdr;
    i = 0;
    result = -1;
    best = 0.0f;

    for (; i < hdr->nmoves; i++) {
        move = &hdr->moves[i];
        if ((move->flags & 4) == 0 && move->type == type) {
            if ((f64)move->interval > 0.0) {
                remaining = c->movetime[i] + move->interval - gGameTime;
            } else {
                remaining = 0.0f;
            }
            if ((f64)remaining <= 0.0 || mode != 0) {
                if (result < 0 || remaining < best) {
                    best = remaining;
                    result = i;
                    if (mode == 2) {
                        break;
                    }
                }
            }
        }
    }

    if (result < 0 && mode != 0) {
        ErrorPrintf("Critter can not find move type: %d", type, mode);
        result = CritterFindMoveType(c, MOVE_READY, 1);
    }
    return result;
}

/* ===== auto/text_8003C8D4.c ===== */
/* Functions from 0x8003C8D4 to 0x8003C988, found by decomp-toolkit. */

/* 0x8003C8D4 -- classify the desired move against the current move's
 * interrupt policy and their priorities. */
s32 CritterAnimInterrupt(CritterMove *a, CritterMove *b)
{
    s32 av;
    s32 bv;
    s32 result;

    result = 1;
    av = a->priority;
    bv = b->priority;
    switch (a->interrupt) {
    case 0:
        result = 0;
        break;
    case 20:
        if ((bv & ~0xFF) > (av & ~0xFF)) {
            result = 2;
        }
        break;
    case 40:
    default:
        if (bv > av) {
            result = 2;
        }
        break;
    case 60:
        if (bv >= av) {
            result = 2;
        }
        break;
    case 80:
        if (bv > 0) {
            result = 2;
        }
        break;
    case 90:
        result = 2;
        break;
    }
    return result;
}

/* ===== auto/text_8003C6FC.c ===== */


s32 DeleteEffect(s32, s32);
/* 0x8003C6FC -- record cooldown/pattern progress and install the move that
 * just completed its blend. */
void CritterMoveDone(Critter *c, s32 moveIndex)
{
    CritterMove* move;
    Critter* child;
    s32 nextPatternMove;
    s32 currentMove;

    nextPatternMove = -1;
    move = NULL;
    currentMove = c->move;
    if (currentMove >= 0) {
        move = &(c->hdr->moves)[currentMove];
    }
    if (move != NULL) {
        switch (move->type) {
        case 16:
            if (move->nextidx < 0) {
                if (gBossRuneState == 1) {
                    gBossRuneState = 2;
                }
            }
            break;
        case 34:
            if (gBossRuneState == 3) {
                gBossRuneState = 4;
            }
            break;
        }
    }

    if (c->pattern >= 0) {
        if (c->parent == NULL || c->parent->pattern < 0) {
            c->patidx++;
            if (c->patidx < 8) {
                CritterPattern* patterns =
                    c->hdr->patterns;
                nextPatternMove =
                    patterns[c->pattern].moveidx[c->patidx];
            }
            if (nextPatternMove < 0) {
                c->pattern = -1;
                c->patidx = -1;
                for (child = c->child; child != NULL; child = child->child) {
                    child->pattern = -1;
                    child->patidx = -1;
                }
            }
        }
    } else {
        if (c->dpattern >= 0) {
            c->patterntime[c->dpattern] = gGameTime;
            c->pattern = c->dpattern;
            c->patidx = 0;
        } else {
            c->movetime[moveIndex] =
                (f32)(0.0333333333 * (f32)(c->atree.animinfo.numframes - 2) +
                      gGameTime);
        }
    }

    if (c->killfxidx >= 0) {
        c->killfxidx = DeleteEffect(c->killfxidx, 1);
    }
    c->move = (s16)moveIndex;
    c->holdtime = 0.0f;
}

/* ===== auto/text_8003C40C.c ===== */
static inline s32 fn_8003C40C_GetIdx(u8 *obj) {
    s16 a = *(s16 *)(obj + 0x11E);
    s16 b;
    s32 idx;

    if (a >= 0 && (b = *(s16 *)(obj + 0x120)) >= 0 && b < 8) {
        idx = (*(s16 (**)[0x28])(*(u8 **)(obj + 4) + 0x128))[a][b + 0x11];
        if (idx >= 0) {
            return idx;
        }
    }
    return *(s16 *)(obj + 0x11A);
}

void CritterAnimate(u8 *obj) {
    u8 *cur = NULL;
    u8 *next = NULL;
    s32 curIdx = *(s16 *)(obj + 0x118);
    s32 idx = fn_8003C40C_GetIdx(obj);
    s32 newIdx = idx;
    s32 anim;
    s32 mode;
    s32 res;
    u8 *p;

    if (curIdx >= 0) {
        cur = *(u8 **)(*(u8 **)(obj + 4) + 0x124) + curIdx * 0x90;
    }
    if (idx >= 0) {
        next = *(u8 **)(*(u8 **)(obj + 4) + 0x124) + idx * 0x90;
    }
    if (next == NULL) {
        anim = *(s16 *)(cur + 0xC);
        mode = 0;
    } else if (!(gControllerButtons & 0x80) && next != cur && *(s32 *)(next + 8) >= 0xF00 &&
               (cur == NULL || *(s16 *)(cur + 0x56) != 0)) {
        anim = *(s16 *)(next + 0xC);
        mode = 3;
    } else if (*(f32 *)(obj + 0x214) > gGameTime) {
        anim = cur != NULL ? *(s16 *)(cur + 0xC) : -1;
        newIdx = curIdx;
        mode = 0;
    } else if (gControllerButtons & 0x80) {
        anim = next != NULL ? *(s16 *)(next + 0xC) : 0;
        if (cur == NULL) {
            mode = 3;
        } else if (cur != next && *(s32 *)cur == 1) {
            mode = 3;
        } else {
            mode = 1;
        }
    } else {
        anim = *(s16 *)(next + 0xC);
        if (cur != NULL) {
            mode = CritterAnimInterrupt((CritterMove *)cur, (CritterMove *)next);
        } else {
            mode = 3;
        }
    }
    if (anim < 0) {
        FatalError("Critter has seq < 0 (shouldn't happen)", 0x800000);
    }
    if (cur != next && mode == 0 && gGameTime > *(f32 *)(obj + 0x214) && AnimDone(obj + 0x78) != 0) {
        mode = 1;
    }
    if (*(s16 *)(obj + 0xAC4) > 0) {
        res = 0;
        *(f32 *)(obj + 0x98) += gClockFrameStep;
    } else {
        res = AnimateATree(obj + 0x74, anim, mode);
    }
    if (cur != NULL && cur == next && *(s32 *)cur == 0) {
        res = 0;
    }
    for (p = *(u8 **)(obj + 0xBC); p != NULL; p = *(u8 **)(p + 0x50)) {
        if (anim >= *(s16 *)(p + 0x10)) {
            anim = 0;
        }
        AnimateATree(p, anim, mode);
    }
    res &= 3;
    if ((*(s16 *)(obj + 0x122) = res) != 0) {
        CritterMoveDone((Critter *)(obj), newIdx);
    } else if (newIdx < 0 && AnimDone(obj + 0x78) != 0) {
        *(s16 *)(obj + 0x118) = -1;
    }
}

/* ===== auto/text_8003C11C.c ===== */




static inline u32 fn_8003C11C_check(Critter* a, CritterMove* p, s32 val) {
    u32 r = 0;

    if (!(a->didaction & 1) && val >= p->actionframe) {
        r |= 1;
    }
    if (p->actionframe2 >= 0 && !(a->didaction & 2) && val >= p->actionframe2) {
        r |= 2;
    }
    return r;
}

static inline f64 fabsf_inline_8003C11C(f32 x) {
    return __fabs(x);
}

static inline f32 fmodf_inline(f32 x, f32 y) {
    if (fabsf_inline_8003C11C(y) > fabsf_inline_8003C11C(x)) {
        return x;
    }
    {
        long long i = x / y;
        return x - y * i;
    }
}

/* 0x8003C11C -- convert move frame windows into the two activation edges
 * consumed by CritterActivate. */
u32 CritterCopyAnim(Critter *c, CritterMove *move, s32 frame)
{
    u32 result;
    u8 unused[16];

    result = 0;
    switch (move->type) {
    case MOVE_CLAW:
    case MOVE_BREATH:
    case MOVE_CHARGE: {
        s32 second;
        if (frame >= move->actionframe &&
            frame <= move->endframe) {
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && frame >= second &&
            frame <= move->endframe2) {
            result |= 2;
        }
        break;
    }
    case MOVE_GRAB: {
        s32 second;
        if (frame >= move->actionframe &&
            frame <= move->endframe) {
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && (c->didaction & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    case MOVE_SHOOT: {
        s16 flags = c->didaction;
        s32 second;
        if ((flags & 1) == 0 && frame >= move->actionframe) {
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && (flags & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    case MOVE_SPRAY: {
        s32 first = move->actionframe;
        s32 second;
        f32 period;
        if (frame >= first && frame <= move->endframe) {
            period = move->delay;
            if (period <= 0.0 ||
                (s32)CritterAnimMod(frame - first, period) == 0) {
                result |= 1;
            }
        }
        second = move->actionframe2;
        if (second >= 0 && frame >= second &&
            frame <= move->endframe2) {
            period = move->delay;
            if (period <= 0.0 ||
                (s32)CritterAnimMod(frame - second, period) == 0) {
                result |= 2;
            }
        }
        break;
    }
    case MOVE_TARGETED: {
        s16 idx;
        s16 flags;
        s32 second;
        if ((c->didaction & 1) == 0 && frame >= move->actionframe &&
            (idx = c->tgtpidx) >= 0) {
            GetPlayerColPos(idx, c->tgtpos);
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && ((flags = c->didaction) & 1) != 0 &&
            (flags & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    default: {
        s16 flags = c->didaction;
        s32 second;
        if ((flags & 1) == 0 && frame >= move->actionframe) {
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && (flags & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    }
    return result;
}

/* ===== auto/text_8003BDF4.c ===== */

/* 0x8003BDF4 -- choose the root critter's next action from lifecycle,
 * explicit links, AI mode and pending damage reactions. */
void CritterGetDoAction(Critter *c)
{
    CritterMove *move;
    Critter *child;
    s32 aiType;

    move = &(c->hdr->moves)[c->move];
    aiType = c->hdr->desc->etype;
    if (c->move < 0 || c->state == 0) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, 0, 1);
    } else if (c->state == 2) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, 0, 1);
    } else if (move->type == 0) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_START, 0);
    } else if (c->state == 1) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_DEATH, 1);
    } else if (move->nextidx >= 0) {
        c->dmove = move->nextidx;
    } else if ((u32)(gBossRuneState - 1) <= 1) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_READY, 1);
    } else if (gBossRuneState == 3 && move->type != MOVE_ROAR) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_ROAR, 1);
    } else if (gBossRuneState >= 3 && gBossRuneState <= 5 && gBossType == 0x23) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_READY, 0);
    } else if (move->type == MOVE_START && aiType == 4) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_READY, 0);
    }

    if (c->dmove < 0 && (c->dmgtype & 0x120) != 0) {
        if ((c->dmgtype & 0x100) != 0) {
            c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_KNOCKDOWN, 0);
        }
        if (c->dmove < 0) {
            c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_KNOCKBACK, 0);
        }
    }
    if (c->dmove < 0 &&
        c->dmgtaken >=
            (f32)(s32)(50.0 * crit_player_roar_damage_mul[CritterNActivePlayers])) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_ROAR, 0);
    }
    if (c->dmove < 0 && (c->dmgtype & 0x10) != 0) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_HITREACT, 0);
    }
    if (c->dmove <= 1 && c->dmove >= 0) {
        crit_debug++;
    }
    if (c->dmove >= 0 && c->pattern >= 0) {
        c->pattern = -1;
        c->patidx = -1;
        for (child = c->child; child != NULL; child = child->child) {
            child->pattern = -1;
            child->patidx = -1;
        }
    }
    c->dmgtype &= ~0x130;
}

/* ===== auto/text_8003BC28.c ===== */

/* 0x8003BC28 -- select a child-pattern move, with damage reactions taking
 * precedence over the ordinary linked continuation. */
void CritterChildGetPattern(Critter *c)
{
    CritterMove *move;

    move = &(c->hdr->moves)[c->move];
    if (c->state == 1) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_DEATH, 1);
    } else if (gBossRuneState >= 3 && gBossRuneState <= 5 && gBossType == 35) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_READY, 0);
    } else if (move->nextidx >= 0) {
        c->dmove = move->nextidx;
    }
    if (c->dmove < 0 && (c->dmgtype & 0x120) != 0) {
        if ((c->dmgtype & 0x100) != 0) {
            c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_KNOCKDOWN, 0);
        }
        if (c->dmove < 0) {
            c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_KNOCKBACK, 0);
        }
    }
    if (c->dmove < 0 &&
        c->dmgtaken >=
            (f32)(s32)(50.0 * crit_player_roar_damage_mul[CritterNActivePlayers])) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_ROAR, 0);
    }
    if (c->dmove < 0 && (c->dmgtype & 0x10) != 0) {
        c->dmove = (s16)CritterFindMoveType((Critter *)c, MOVE_HITREACT, 0);
    }
    if (c->dmove >= 0) {
        c->dpattern = -2;
    }
}

/* ===== auto/text_8003BAFC.c ===== */

/* 0x8003BAFC -- select a ready critical move when its target player is
 * currently attacking. */
void CritterLookForCriticalMove(Critter *c)
{
    s32 i;
    CritterMove *moves;
    CritterMove *move;
    u32 flags;
    s32 player;

    i = 0;
    moves = c->hdr->moves;

    while (i < c->hdr->nmoves) {
        move = &moves[i];
        if (move->type != MOVE_BLOCK) {
            goto next;
        }
        flags = move->flags;
        if ((flags & 4) != 0) {
            goto next;
        }
        if ((flags & 2) != 0 && c->nkids != c->activekids) {
            goto next;
        }
        if ((flags & 0x10) != 0) {
            if (move->nodeidx < 0) {
                goto next;
            }
            if (move->nextidx >= 0 && moves[move->nextidx].nodeidx < 0) {
                goto next;
            }
        }
        if (move->interval > 0.0 &&
            gGameTime < c->movetime[i] + move->interval) {
            goto next;
        }
        player = CritterGetTargetSub((Critter *)c, &move->vis, 0);
        if (player < 0 || PlayerAttacking(player, 1) == 0) {
            goto next;
        }
        c->dmove = (s16)i;

    next:
        i++;
    }
}

/* ===== auto/text_8003B7D8.c ===== */


/* 0x8003B7D8 -- continue the current child-pattern sequence or choose the
 * oldest ready child pattern / critical move and its target. */
void CritterChildCriticalMove(Critter *c)
{
    s32 i;
    s32 playerChoice;
    s32 patternChoice;
    s32 moveChoice;
    CritterPattern *patterns;
    CritterPattern *pattern;
    CritterMove *moves;
    CritterMove *move;
    f32 *time;
    s32 player;
    u32 flags;
    f32 best;

    playerChoice = -1;
    patternChoice = -1;
    moveChoice = -1;
    best = 999999.0f;

    if (c->pattern >= 0 && c->patidx + 1 < 8) {
        patterns = c->hdr->patterns;
        c->dmove = patterns[c->pattern].moveidx[c->patidx + 1];
        if (c->dmove >= 0) {
            c->dpattern = c->pattern;
            return;
        }
    }

    i = 0;
    patterns = c->hdr->patterns;
    while (i < c->hdr->npatterns) {
        pattern = &patterns[i];
        if (i == c->pattern) {
            goto next_pattern;
        }
        if ((pattern->flags & 2) != 0 &&
            c->nkids != c->activekids) {
            goto next_pattern;
        }
        if ((pattern->flags & 0x1000) != 0) {
            goto next_pattern;
        }
        time = &c->patterntime[i];
        if (gGameTime < *time + pattern->interval) {
            goto next_pattern;
        }
        player = CritterGetTargetSub((Critter *)c, &pattern->vis, 0);
        if (player >= 0 && *time < best) {
            patternChoice = i;
            playerChoice = player;
            best = *time;
        }

    next_pattern:
        i++;
    }

    moves = c->hdr->moves;
    i = 0;
    while (i < c->hdr->nmoves) {
        if (i == c->move) {
            goto next_move;
        }
        move = &moves[i];
        if (move->type < MOVE_ATTACKS || move->type >= MOVE_FINISH) {
            goto next_move;
        }
        flags = move->flags;
        if ((flags & 4) != 0) {
            goto next_move;
        }
        if ((flags & 2) != 0 &&
            c->nkids != c->activekids) {
            goto next_move;
        }
        if ((flags & 0x10) != 0) {
            if (move->nodeidx < 0) {
                goto next_move;
            }
            if (move->nextidx >= 0 && moves[move->nextidx].nodeidx < 0) {
                goto next_move;
            }
        }

        if (c->grabpidx >= 0 && move->type == MOVE_GRAB) {
            patternChoice = -1;
            moveChoice = i;
            playerChoice = c->grabpidx;
            break;
        }

        if (move->interval > 0.0 &&
            gGameTime < c->movetime[i] + move->interval) {
            goto next_move;
        }
        player = CritterGetTargetSub((Critter *)c, &move->vis, 0);
        if (player >= 0) {
            time = &c->movetime[i];
            if (*time < best) {
                best = *time;
                patternChoice = -1;
                moveChoice = i;
                playerChoice = player;
            } else {
                if (patternChoice < 0 &&
                    (moveChoice < 0 ||
                     CritterAnimInterrupt(&moves[moveChoice], move) > 1)) {
                    best = *time;
                    patternChoice = -1;
                    moveChoice = i;
                    playerChoice = player;
                }
            }
        }

    next_move:
        i++;
    }

    if (patternChoice >= 0) {
        c->dpattern = (s16)patternChoice;
        c->dtgtpidx = (s16)playerChoice;
        pattern = c->hdr->patterns;
        c->dmove = pattern[patternChoice].moveidx[0];
    } else if (moveChoice >= 0) {
        c->dmove = (s16)moveChoice;
        c->dtgtpidx = (s16)playerChoice;
    }
}

/* ===== auto/text_8003B67C.c ===== */



/* 0x8003B67C -- choose the closest ready move in the 0x30..0x39 family. */
void CritterLookForReady(Critter *c)
{
    s32 i;
    CritterMove *moves;
    s32 result;
    s32 moveCount;
    CritterMove *move;
    s32 type;
    f32 best;
    f32 distance;

    moveCount = c->hdr->nmoves;
    moves = c->hdr->moves;
    result = -1;
    best = 1e21f;

    if ((c->hdr->flags & 0x10000) == 0) {
        return;
    }
    if (CritterGetTarget(c, c->tgtpos) == 0) {
        return;
    }

    i = 0;
    while (i < moveCount) {
        move = &moves[i];
        type = move->type;
        if (type < MOVE_STEPFIRST || type > MOVE_STEPLAST) {
            goto next;
        }
        if (type == MOVE_STEPTOWARD && c->tgtpidx < 0) {
            goto next;
        }
        if ((move->flags & 4) != 0) {
            goto next;
        }

        if (c->ntargets == 0 && c->waypoint != NULL) {
            if (c->ntargets == 0 &&
                move->speed > 0.0f) {
                result = i;
                break;
            }
        }

        if ((f64)move->interval > 0.0 &&
            gGameTime <
                c->movetime[i] +
                    move->interval) {
            goto next;
        }

        distance = CritterCalcTarget(c, &move->vis,
                                     c->tgtpos, 0);
        if (distance < best) {
            result = i;
            best = distance;
        }

    next:
        i++;
    }

    if (result >= 0) {
        c->dmove = (s16)result;
    }
}

/* ===== auto/text_8003B4CC.c ===== */





/* 0x8003B4CC -- follow an explicit move link or advance to the next legal
 * move while skipping pattern-marker entries. */
void CritterGetNextMove(Critter *c)
{
    s16 count;
    CritterMove *moves;
    CritterMove *move;
    Critter *child;
    s16 linked;
    s32 childrenDone;

    moves = c->hdr->moves;
    count = c->hdr->nmoves;
    move = &moves[c->move];
    if (c->move < 0) {
        c->dmove = 0;
        return;
    }
    linked = move->nextidx;
    if (linked >= 0) {
        c->dmove = linked;
        return;
    }

    if (move->type == 1) {
        childrenDone = 1;
        for (child = c->child; child != NULL; child = child->child) {
            if (child->move >= 0 || child->dmove >= 0) {
                child->dmove = child->move + 1;
                if (child->dmove < child->hdr->nmoves) {
                    childrenDone = 0;
                } else {
                    child->dmove = -1;
                    if (child->move >= 0) {
                        childrenDone = 0;
                    }
                }
            }
        }
        if (!childrenDone) {
            c->dmove = c->move;
            return;
        }
    }

    c->dmove = c->move + 1;
    for (;;) {
        move = &moves[c->dmove];
        if (c->dmove >= count) {
            c->dmove = 0;
            continue;
        }
        if (move->type == MOVE_FINISH) {
            c->dmove++;
            continue;
        }
        if (move->nextidx == c->move) {
            c->dmove++;
            continue;
        }
        break;
    }
    for (child = c->child; child != NULL; child = child->child) {
        child->dmove = -1;
    }
    if (c->move >= 0 && moves[c->move].type == 0x11) {
        MBTreeClearFlags(c->root, 1, 0);
        MBTreeClearFlags(c->root->child, 2, 2);
    }
}

/* ===== auto/text_8003B300.c ===== */



/* 0x8003B300 -- activate frame-gated move actions, sounds and particles. */
void CritterActivate(Critter *c, CritterMove *move, s32 frame)
{
    u32 events;
    s16 oldFlags;
    CritterDamageDef *entry;

    if (c->dmgdbgnode != NULL) {
        DmgFxNodeUpdate(c->dmgdbgnode, 0, 0.0f, 0.0f, 0.0f, 0.0f);
    }
    if (move->actionframe >= 0) {
        events = CritterCopyAnim((Critter *)c, (CritterMove *)move, frame);
        oldFlags = c->didaction;
        if ((events & 1) != 0) {
            if (move->type != MOVE_SPRAY) {
                c->didaction = oldFlags | 1;
            }
            if (move->damageidx >= 0) {
                CritterDoDamage(c, move->damageidx, 1,
                                     !(oldFlags & 1));
            }
        }
        if ((events & 2) != 0) {
            if (move->type != MOVE_SPRAY) {
                c->didaction |= 2;
            }
            if (move->damageidx2 >= 0) {
                CritterDoDamage(c, move->damageidx2, 2,
                                     !(oldFlags & 2));
            }
        }
    }
    if (move->damageidx >= 0) {
        entry = &c->hdr->header->damage[move->damageidx];
        if ((entry->flags & 0x4000) && c->maxfballtime > 0.0 &&
            entry->type != 1) {
            return;
        }
    }
    if ((c->didfx & 1) == 0 && move->movefx >= 0 && frame >= move->fxframe) {
        c->didfx |= 1;
        CritterDoSfx((Critter *)c, move->movefx, NULL, 1, -1);
    }
    if ((c->didfx & 2) == 0 && move->movefx2 >= 0 && frame >= move->fxframe2) {
        c->didfx |= 2;
        CritterDoSfx((Critter *)c, move->movefx2, NULL, 1, -1);
    }
}

/* ===== auto/text_8003B1CC.c ===== */

static inline void *GetModel(u8 *obj, s32 idx) {
    void *model = *(void **)(obj + 0xC0);
    void *m;
    if (idx < 0) {
        return model;
    }
    m = *(void **)(*(u8 **)(obj + 0xB4) + idx * 0x28);
    if (m == NULL) {
        m = model;
    }
    return m;
}

void CritterMoveSetup(u8 *arg0, u8 *arg1) {
    void *entry = NULL;

    if (*(s16 *)(arg0 + 0x118) >= 0) {
        entry = *(u8 **)(*(u8 **)(arg0 + 4) + 0x124) + *(s16 *)(arg0 + 0x118) * 0x90 + 0x60;
    }
    if (*(s16 *)(arg0 + 0x124) < 0 || *(s16 *)(arg0 + 0x122) != 0) {
        if (*(s16 *)(arg0 + 0xAC6) > 0) {
            *(s16 *)(arg0 + 0x124) = -1;
        } else if (*(s16 *)(arg0 + 0x126) >= 0) {
            *(s16 *)(arg0 + 0x124) = *(s16 *)(arg0 + 0x126);
        } else {
            *(s16 *)(arg0 + 0x124) = CritterGetTargetSub((Critter *)arg0, entry, 1);
        }
    }
    if (*(s16 *)(arg0 + 0x122) != 0) {
        *(s16 *)(arg0 + 0x20C) = 0;
        *(s16 *)(arg0 + 0x20E) = 0;
        if (*(void **)(arg0 + 0xD4) != NULL) {
            MBRemoveNode(*(void **)(arg0 + 0xD4), 1);
            *(void **)(arg0 + 0xD4) = NULL;
        }
        *(void **)(arg0 + 0xD0) = GetModel(arg0, *(s16 *)(arg1 + 0xE));
    }
    *(f32 *)(arg0 + 0x428) = *(f32 *)(arg0 + 0x3C8);
    *(f32 *)(arg0 + 0x42C) = *(f32 *)(arg0 + 0x3CC);
    *(f32 *)(arg0 + 0x430) = *(f32 *)(arg0 + 0x3D0);
    GetWorldMat(*(void **)(arg0 + 0xD0), (f32 *)(arg0 + 0x398), 0);
}

/* ===== auto/text_8003AF4C.c ===== */

static inline f32 yaw2(f32 x, f32 z) {
    return atan2(x, z);
}


static inline void set_rot_y(void *m, f32 a) {
    YawMat3(a, (f32 *)m);
}

/* 0x8003AF4C -- turn the critter toward the move-selected player, waypoint
 * or explicit facing, clamping angular speed by the move and header rates. */
void CritterRotate(Critter *c, CritterMove *move)
{
    f32 delta;
    f32 turn;
    f32 limit;
    f64 highPad;
    f32 target[3];
    u8 unused[8];

    turn = move->turn;
    limit = c->hdr->maxyaw;
    if ((move->flags & 0x20) != 0) {
        delta = c->inityaw - c->curyaw;
    } else if (c->grabpidx >= 0) {
        delta = 0.0f;
    } else {
        if (c->tgtpidx >= 0 && (f64)turn > 0.0) {
            GetPlayerColPos(c->tgtpidx, target);
            target[0] -= c->worldpos[0];
            target[1] -= c->worldpos[1];
            target[2] -= c->worldpos[2];
            if ((c->hdr->flags & 0x400) != 0) {
                register f32 z = target[2];
                delta = atan2(target[0], z) - c->curyaw;
            } else {
                register f32 z = target[2];
                f32 angle = atan2(target[0], z) - c->inityaw;
                f64 wideAngle;
                f32 clamped;
                if ((f64)angle > 3.141592654) {
                    wideAngle = (f64)angle - 6.283185308;
                } else if ((f64)angle <= -3.141592654) {
                    wideAngle = 6.283185308 + (f64)angle;
                } else {
                    wideAngle = angle;
                }
                angle = (f32)wideAngle;
                clamped = angle < -limit ? -limit :
                          angle > limit ? limit : angle;
                delta = (c->inityaw + clamped) -
                        c->curyaw;
            }
        } else if (c->waypoint != NULL && c->ntargets == 0) {
            target[0] = c->waypoint->worldmat[3][0] - c->worldpos[0];
            target[1] = c->waypoint->worldmat[3][1] - c->worldpos[1];
            target[2] = c->waypoint->worldmat[3][2] - c->worldpos[2];
            {
                register f32 z = target[2];
                delta = atan2(target[0], z) - c->curyaw;
            }
        } else {
            delta = 0.0f;
        }
    }

    if ((f64)delta != 0.0) {
        f64 wideDelta = delta;
        f32 wrapped;
        f32 turnStep;
        if (wideDelta > 3.141592654) {
            wideDelta -= 6.283185308;
        } else if (wideDelta <= -3.141592654) {
            wideDelta = 6.283185308 + wideDelta;
        }
        wrapped = (f32)wideDelta;
        turnStep = turn * gClockFrameStep;
        if (c->blindtime > 0) {
            turnStep *= 0.1;
        }
        if (wrapped < -turnStep) {
            delta = -turnStep;
        } else {
            if (wrapped > turnStep) {
                wrapped = turnStep;
            }
            delta = wrapped;
        }
        c->curyaw =
            c->curyaw + delta;
        CopyMat3((f32 *)gIdentityMatrix, &c->mtx[0][0]);
        YawMat3(c->curyaw, &c->mtx[0][0]);
    }
}

/* ===== auto/text_8003A9C4.c ===== */

s32 CritterTranslate(Critter *c_, CritterMove *move_) {
    u8 *obj = (u8 *)c_;
    u8 *move = (u8 *)move_;
    f32 unused[4];
    f32 delta[3];
    f32 dirZ;
    f32 dirX;
    f32 vx;
    f32 vz;
    f32 nx;
    f32 ny;
    f32 nz;
    f32 len;
    f32 range;
    f32 speed;
    union { f32 value; u32 bits; } t0;
    union { f32 value; u32 bits; } t1;
    union { f32 value; u32 bits; } t2;
    u8 pad4[4];
    f32 contact[3];
    f32 dest[3];
    s32 hits;
    s32 pr = 0;
    s32 tt;
    f32 rad;
    f32 *cpos;
    u8 pad24[24];
    s32 ret = 0;

    range = *(f32 *)(*(u8 **)(obj + 4) + 0xAC);
    speed = *(f32 *)((u8 *)gCurLevel + 0xB0) * (*(f32 *)(move + 0x84) * gClockFrameStep);
    if (range <= 0.0f) {
        return 0;
    }
    if (*(s32 *)move == 0x38) {
        delta[0] = *(f32 *)(obj + 0x1FC) - *(f32 *)(obj + 0x3C);
        delta[1] = *(f32 *)(obj + 0x200) - *(f32 *)(obj + 0x40);
        delta[2] = *(f32 *)(obj + 0x204) - *(f32 *)(obj + 0x44);
        dirX = delta[0];
        dirZ = delta[2];
        len = fqdist(dirX, dirZ);
        if (len > 0.0) {
            f32 inv = 1.0 / len;
            dirX *= inv;
            dirZ *= inv;
        }
        vx = dirX * speed;
        vz = dirZ * speed;
    } else {
        f32 fx;
        f32 fz;

        if (*(u32 *)(*(u8 **)(obj + 4) + 0x5C) & 0x40) {
            f32 z;
            f32 x;

            x = *(f32 *)(obj + 0x3F8);
            z = *(f32 *)(obj + 0x400);
            len = fqdist(x, z);
            if (len > 0.0) {
                f32 inv = 1.0 / len;
                x *= inv;
                z *= inv;
            }
            fx = x;
            fz = z;
        } else {
            f32 z;
            f32 x;

            x = *(f32 *)(obj + 0x2C);
            z = *(f32 *)(obj + 0x34);
            len = fqdist(x, z);
            if (len > 0.0) {
                f32 inv = 1.0 / len;
                x *= inv;
                z *= inv;
            }
            fx = x;
            fz = z;
        }
        switch (*(s32 *)move) {
        default:
            vx = speed * fx;
            vz = speed * fz;
            break;
        case 0x35:
            vx = -speed * fx;
            vz = -speed * fz;
            break;
        case 0x32:
            vz = speed * fx;
            vx = -speed * fz;
            break;
        case 0x33:
            vx = speed * fz;
            vz = -speed * fx;
            break;
        case 0x36:
            vx = speed * fx;
            vz = speed * fz;
            vz += vx;
            vx = -speed * fz + vx;
            break;
        case 0x37:
            vx = speed * fx;
            vz = speed * fz;
            break;
        }
    }
    delta[0] = vx;
    delta[1] = 0.0f;
    delta[2] = vz;
    delta[0] += *(f32 *)(obj + 0x4CC) * gClockFrameStep;
    delta[1] += *(f32 *)(obj + 0x4D0) * gClockFrameStep;
    delta[2] += *(f32 *)(obj + 0x4D4) * gClockFrameStep;
    nx = *(f32 *)(obj + 0x3C) + delta[0];
    ny = *(f32 *)(obj + 0x40) + delta[1];
    nz = *(f32 *)(obj + 0x44) + delta[2];
    *(f32 *)(obj + 0x4CC) = 0.8 * *(f32 *)(obj + 0x4CC);
    *(f32 *)(obj + 0x4D0) = 0.8 * *(f32 *)(obj + 0x4D0);
    *(f32 *)(obj + 0x4D4) = 0.8 * *(f32 *)(obj + 0x4D4);
    t0.value = *(f32 *)(obj + 0x4CC);
    t0.bits &= 0x7FFFFFFF;
    if (t0.value < 0.01) {
        *(f32 *)(obj + 0x4CC) = 0.0f;
    }
    t1.value = *(f32 *)(obj + 0x4D0);
    t1.bits &= 0x7FFFFFFF;
    if (t1.value < 0.01) {
        *(f32 *)(obj + 0x4D0) = 0.0f;
    }
    t2.value = *(f32 *)(obj + 0x4D4);
    t2.bits &= 0x7FFFFFFF;
    if (t2.value < 0.01) {
        *(f32 *)(obj + 0x4D4) = 0.0f;
    }
    if (*(f32 *)(obj + 0x4D0) > 0.0f) {
        *(f32 *)(obj + 0x4D0) -= 100.0f * gClockFrameStep;
        if (*(f32 *)(obj + 0x4D0) < 0.0f) {
            *(f32 *)(obj + 0x4D0) = 0.0f;
        }
    }
    if (*(s16 *)(*(u8 **)(*(u8 **)(obj + 4) + 0x120) + 0x20) == 4) {
        delta[0] = nx - *(f32 *)(obj + 0x49C);
        delta[1] = ny - *(f32 *)(obj + 0x4A0);
        delta[2] = nz - *(f32 *)(obj + 0x4A4);
        if (*(s32 *)(obj + 8) != 1) {
            len = fqdist(delta[0], delta[2]);
            *(f32 *)(obj + 0x4AC) = len;
            if (*(u32 *)(*(u8 **)(obj + 4) + 0x5C) & 0x20) {
                if (delta[0] > range) {
                    delta[0] = range;
                }
                if (delta[0] < -range) {
                    delta[0] = -range;
                }
                if (delta[2] > range) {
                    delta[2] = range;
                }
                if (delta[2] < -range) {
                    delta[2] = -range;
                }
            } else if (len > range) {
                len = range / len;
                delta[0] *= len;
                delta[2] *= len;
            }
        }
        *(f32 *)(obj + 0x3C) = *(f32 *)(obj + 0x49C) + delta[0];
        *(f32 *)(obj + 0x40) = *(f32 *)(obj + 0x4A0) + delta[1];
        *(f32 *)(obj + 0x44) = *(f32 *)(obj + 0x4A4) + delta[2];
    } else {
        delta[0] = nx - *(f32 *)(obj + 0x3C);
        delta[1] = ny - *(f32 *)(obj + 0x40);
        delta[2] = nz - *(f32 *)(obj + 0x44);
        hits = CritterCollideWorld((Critter *)c_, delta, 0);
        hits += CritterCollideItems(c_, delta, hits);
        tt = CritterCollidePlayers((u8 *)c_, delta, hits);
        hits += tt;
        pr += tt;
        CritterCollideEnemies((u8 *)c_, delta, hits);
        cpos = (f32 *)(obj + 0x5C);
        rad = *(f32 *)(*(u8 **)(obj + 4) + 0x7C);
        dest[0] = cpos[0] + delta[0];
        dest[1] = cpos[1] + delta[1];
        dest[2] = cpos[2] + delta[2];
        crit_colidx = 0;
        crit_skipcol = c_;
        if (CritterMoveNodeCol(rad, 0.0f, cpos, dest, contact, -1, 1) != NULL) {
            delta[2] = 0.0f;
            delta[0] = 0.0f;
        }
        *(f32 *)(obj + 0x3C) += delta[0];
        *(f32 *)(obj + 0x40) += delta[1];
        *(f32 *)(obj + 0x44) += delta[2];
        if (pr != 0) {
            ret = 1;
        }
    }
    return ret;
}

/* ===== auto/text_8003A838.c ===== */




void CritterDropItem(Critter *arg0) {
    char buf[0x20];
    Item *obj;
    s32 mode;
    char *p;

    obj = NULL;
    mode = 0;
    if (arg0->gotitem != NULL) {
        obj = arg0->gotitem;
        arg0->gotitem = NULL;
        mode = 1;
    } else {
        switch (arg0->hdr->desc->etype) {
        case 7:
            sprintf(buf, "GARG%s", LevelEnemyDesc(0x20));
            for (p = buf; *p != 0; p++) {
                *p = toupper(*p);
            }
            obj = (Item *)PlaceItem(1, 0x10, buf, 0);
            mode = 2;
            break;
        }
    }
    if (obj != NULL) {
        switch (arg0->hdr->desc->etype) {
        case 8:
            msgPost(0x86, -1, 0);
            break;
        case 7:
            msgPost(0x8A, -1, 0);
            break;
        }
        if (mode != 0) {
            obj->minoff = 10;
            StartBagFX(&arg0->floorpos[0], obj, 0.0f);
            return;
        }
        obj->minoff = 0;
        MBTreeClearFlags((void *)obj->objgrp.node, 2, 0);
        if (obj->info->type == 1) {
            obj->data.powerup.nograb = 0x3C;
        }
        obj->objgrp.worldmat[3][0] = arg0->floorpos[0];
        obj->objgrp.worldmat[3][1] = arg0->floorpos[1];
        obj->objgrp.worldmat[3][2] = arg0->floorpos[2];
        AddItemSub((Item *)obj);
    }
}

/* ===== auto/text_8003A73C.c ===== */


static inline void initTimers(void) {
    s32 count;
    s32 i;

    SafeRockNum = CollectSafeRocks(SafeRocks, 16, SafeRockHide);
    count = SafeRockNum;
    for (i = 0; i < count; i++) {
        SafeRockActiveCounter[i] = 0.0f;
    }
    if (count <= 0) {
        SafeRockNum = -1;
    } else {
        SafeRockIdx = RandInt(count);
    }
}

/* 0x8003A73C -- collect the level's safe rocks once, then count down each
 * reactivation timer and restore the corresponding item when it expires. */
void CritterProcessSafeRocks(void)
{
    s32 i;
    s32 count;

    if (SafeRockNum == 0) {
        SafeRockNum =
            CollectSafeRocks(SafeRocks, 16, SafeRockHide);
        count = SafeRockNum;
        for (i = 0; i < count; i++) {
            SafeRockActiveCounter[i] = 0.0f;
        }
        if (count <= 0) {
            SafeRockNum = -1;
        } else {
            SafeRockIdx = RandInt(count);
        }
    } else if (SafeRockNum > 0) {
        for (i = 0; i < SafeRockNum; i++) {
            f32 *timer = &SafeRockActiveCounter[i];
            if ((f64)*timer > 0.0) {
                *timer -= gClockFrameStep;
                if ((f64)*timer <= 0.0) {
                    SafeRockActivate(SafeRocks[i]);
                }
            }
        }
    }
}

/* ===== auto/text_80039AD8.c ===== */
static inline void CritGetTgtPrintInfo_80039AD8(Critter *c, f32 *angptr, f32 *distptr,
                                      char *mvstr);
/* 0x80039AD8 -- run boss target distribution, pattern selection and the
 * coordinated root/child animation pass. */
s32 CritterBossAI(Critter *c)
{
    char moveName[12];
    Critter *child;
    s32 linkedChildren;
    CritterMove *move;
    CritterPackedType *header;
    WorldObj *surface;
    f32 best;
    f32 wakeDistance;
    f32 duration;
    s32 printFrame;
    f32 targetDistance;
    f32 targetAngle;
    s32 floorHit;
    s32 unused; /* never referenced; the original frame has this 4-byte slot */
    f64 rateThreshold;
    s32 frame;
    s32 moveIndex;
    s32 selected;
    s32 done;
    s32 i;
    s32 y;

    CritterGetTargetPlayers((Critter *)c);
    CritterSetDifficulty(c);

    for (child = c->child; child != NULL; child = child->child) {
        CritterGetTargetPlayers((Critter *)child);
        CritterSetDifficulty(child);
    }

    CritterResolveMultipleTargets((Critter *)c);
    CritterProcessSafeRocks();

    if (c->state == 0) {
        if ((f64)BossActivateTime == 0.0) {
            if ((c->hdr->flags & 0x80) == 0) {
                BossActivateTime = (f32)(2.0 + (f64)gGameTime);
            }
        } else if ((f64)gGameTime >= (f64)BossActivateTime) {
            wakeDistance = c->hdr->activedist;
            best = MaxPlayerDist(c);
            if ((f64)wakeDistance <= 0.0 || best < wakeDistance) {
                CritterActivateChain(c);
            }
        }
    }

    if (c->grabpidx >= 0) {
        camera_request_change(30, 2);
    }

    moveIndex = c->move >= 0 ? c->move : 0;
    header = c->hdr;
    move = &header->moves[moveIndex];

    if ((gControllerButtons & 0x80) != 0) {
        CritterGetNextMove((Critter *)c);
    } else {
        CritterResetMoveSelection(c);
        CritterGetDoAction((Critter *)c);
        if (c->dmove < 0) {
            CritterLookForCriticalMove((Critter *)c);
        }
        if (c->dmove < 0) {
            CritterChildCriticalMove((Critter *)c);
            child = c->child;
            if (child != NULL) {
                rateThreshold = 0.8;
                linkedChildren = 0;
                for (; child != NULL; child = child->child) {
                    CritterResetMoveSelection(child);
                    if (c->pattern >= 0) {
                        if (c->pattern < child->hdr->npatterns) {
                            child->pattern = c->pattern;
                            child->patidx = c->patidx;
                            child->dmove =
                                child->hdr->patterns[child->pattern]
                                    .moveidx[child->patidx];
                        }
                    } else if (c->dmove < 0) {
                        CritterChildGetPattern((Critter *)child);
                        if (child->dmove < 0) {
                            CritterChildCriticalMove((Critter *)child);
                        }
                        selected = child->dmove;
                        if ((s16)selected < 0) {
                            selected = -1;
                            if ((f64)child->difficulty < rateThreshold) {
                                selected = CritterFindMoveType((Critter *)child, MOVE_TAUNT, 0);
                            }
                            if (selected < 0) {
                                selected = CritterFindMoveType((Critter *)child, MOVE_READY, 1);
                            }
                            child->dmove = (s16)selected;
                        } else if (child->pattern >= 0) {
                            linkedChildren++;
                        } else {
                            if (child->hdr->moves[selected].type >= MOVE_ATTACKS) {
                                linkedChildren++;
                            }
                        }
                    }
                }
                if (linkedChildren != 0) {
                    c->dmove = (s16)CritterFindMoveType((Critter *)c, 1, 1);
                }
            }
        }
        if (c->dmove < 0 && move->type < MOVE_ATTACKS) {
            CritterLookForReady((Critter *)c);
        }
        if (c->dmove < 0) {
            selected = -1;
            if ((f64)c->difficulty < 0.8) {
                selected = CritterFindMoveType((Critter *)c, MOVE_TAUNT, 0);
            }
            if (selected < 0) {
                selected = CritterFindMoveType((Critter *)c, MOVE_READY, 1);
            }
            c->dmove = (s16)selected;
        }
    }

    CritterAnimate((u8 *)c);
    if (c->move < 0) {
        c->move = 0;
    }
    move = &c->hdr->moves[c->move];
    for (child = c->child; child != NULL; child = child->child) {
        if (child->state == 1) {
            child->dmove = (s16)CritterFindMoveType((Critter *)child, MOVE_DEATH, 1);
            CritterAnimate((u8 *)child);
        } else if ((move->type == 1 || c->pattern >= 0) &&
                   (gBossRuneState < 2 || gBossRuneState > 3) &&
                   (child->move >= 0 || child->dmove >= 0)) {
            CritterAnimate((u8 *)child);
        } else {
            CritterCopyParentAnimation(c, child);
            if (move->type == 1) {
                child->dmove = 0;
            }
        }
    }

    frame = (s32)c->atree.animinfo.frame;
    duration = move->holdtime;
    done = AnimDone(&c->atree.animinfo);
    if ((f64)duration > 0.0) {
        switch (move->type) {
        case MOVE_DEATH:
            if (done == 0) {
                c->holdtime = gGameTime + duration;
            } else if ((f64)gGameTime >= (f64)c->holdtime) {
                if ((gControllerButtons & 0x80) == 0) {
                    CritterDelInst((Critter *)c);
                    return 0;
                }
            } else if ((gControllerButtons & 0x80) == 0) {
                f32 remaining = c->holdtime - gGameTime;
                gBossDead = 1;
                if ((f64)remaining < 0.5) {
                    s32 fade = 255 -
                        (s32)(2.0 * (255.0 * remaining));
                    MBTreeSetAlpha(c->root, fade, 1);
                }
            }
            break;
        default:
            if (done == 0 || (f64)c->holdtime == 0.0) {
                c->holdtime = gGameTime + duration;
            }
            break;
        }
    } else {
        c->holdtime = 0.0f;
    }

    switch (move->type) {
    case MOVE_START:
        if (move->nextidx < 0 && done != 0 && gBossRuneState == 1) {
            gBossRuneState = 2;
        }
        break;
    case MOVE_ROAR:
        if (done != 0 && gBossRuneState == 3) {
            gBossRuneState = 4;
        }
        break;
    }
    switch (gBossRuneState) {
    case 2:
    case 3:
        c->addambient = 0xFF;
        break;
    }

    CritterMoveSetup((u8 *)c, (u8 *)move);
    CritterActivate((Critter *)c, (CritterMove *)move, frame);
    CritterTranslate(c, move);
    CritterRotate((Critter *)c, (CritterMove *)move);
    CritterLookAtPlayer((u8 *)c, (s32 *)move);

    for (child = c->child; child != NULL; child = child->child) {
        s32 childFrame;
        CritterMove *childMove;

        childMove = NULL;
        if (child->move >= 0) {
            childFrame = (s32)child->atree.animinfo.frame;
            childMove = &child->hdr->moves[child->move];
            CritterMoveSetup((u8 *)child, (u8 *)childMove);
            CritterActivate((Critter *)child, (CritterMove *)childMove, childFrame);
            CritterTranslate(child, childMove);
            CritterRotate((Critter *)child, (CritterMove *)childMove);
        }
        CritterLookAtPlayer((u8 *)child, (s32 *)childMove);
    }

    floorHit = FloorCollide(c->worldpos, 0, 0, 2, 5.0f,
                            4.0f, -1000.0f) != NULL
                   ? 1
                   : 0;
    if (floorHit != 0) {
        c->worldpos[1] = gFloorCollisionResult.mtx[3][1] +
                    c->hdr->y_offset;
        if (c->state == 0 && (f64)BossActivateTime == 0.0 &&
            (c->hdr->flags & 0x80) != 0) {
            s32 surfaceFlags = 0;
            surface = gFloorCollisionResult.obj;
            if (surface != NULL) {
                surfaceFlags |= surface->triggerstate;
                if (surface->parent != NULL) {
                    surfaceFlags |= surface->parent->triggerstate;
                }
            }
            if ((surfaceFlags & 0x10) != 0) {
                BossActivateTime = (f32)(2.0 + (f64)gGameTime);
                BossActivate(c, 0);
            }
        }
        if (c->shadow != NULL) {
            CopyMat3((f32 *)&gFloorCollisionResult.mtx, (f32 *)c->shadow);
            ((MBObject *)c->shadow)->mat[3][0] = c->worldpos[0];
            ((MBObject *)c->shadow)->mat[3][1] = c->worldpos[1];
            ((MBObject *)c->shadow)->mat[3][2] = c->worldpos[2];
            ((MBObject *)c->shadow)->mat[3][1] =
                (f32)(0.1 +
                      (f64)gFloorCollisionResult.mtx[3][1]);
        }
    }

    if ((gControllerButtons & 0x10) != 0 && gGameOptions.showpos != 0) {
        CritGetTgtPrintInfo_80039AD8(c, &targetAngle, &targetDistance, moveName);
        /* lint-allow-next-line FM007: DrawText RGB colour word (white) */
        DrawText(8, 214, 0, 0xFFFFFF, "CRIT %s:%s HT:%d D:%d FR:%d TGT:%d DST:%d ANG:%d    ", moveName,
                 c->hdr->moves[c->move].name, (s32)c->health,
                 (s32)(10.0f * c->difficulty),
                 (s32)(0.5 + c->atree.animinfo.frame),
                 c->tgtpidx, (s32)(0.5 + targetDistance),
                 (s32)(0.5 + targetAngle));

        child = c->child;
        for (y = 224, i = 0; child != NULL; child = child->child, y += 10, i++) {
            CritGetTgtPrintInfo_80039AD8(child, &targetAngle, &targetDistance, moveName);
            printFrame = child->move >= 0
                             ? (s32)child->atree.animinfo.frame : -1;
            /* lint-allow-next-line FM007: DrawText RGB colour word (white) */
            DrawText(8, y, 0, 0xFFFFFF, "CHLD %d %s:%s HT:%d D:d FR:%d TGT:%d DST:%d ANG:%d    ", i,
                     moveName,
                     child->move >= 0
                         ? child->hdr->moves[child->move].name
                         : "-1",
                     (s32)child->health,
                     (s32)(10.0f * child->difficulty),
                     printFrame,
                     child->tgtpidx, (s32)(0.5 + targetDistance),
                     (s32)(0.5 + targetAngle));
        }
    }
    return 1;
}

/* Both BossAI display sites inline this helper in GC. Its name, four
 * arguments and float outputs are corroborated by the Xbox PDB and the PS2
 * implementation; retain GC's double-precision angle conversion. */
static inline void CritGetTgtPrintInfo_80039AD8(Critter *c, f32 *angptr, f32 *distptr,
                                      char *mvstr)
{
    f32 dist;
    f32 ang;
    f32 rad;
    f32 dp;

    ang = -1.0f;
    dist = ang;
    if (c->ntargets > 0) {
        dist = c->targets[0].dist;
        if ((f64)dist >= 1e21) {
            dist = ang;
        }
        dp = c->targets[0].dp;
        rad = acosf((f32)(
                        (f64)dp < -1.0
                            ? -1.0
                            : ((f64)dp > 1.0
                                   ? 1.0
                                   : (f64)dp)));
        ang = (f32)(0.31830988614222805 * (180.0 * (f64)rad));
    }
    if (c->pattern >= 0) {
        sprintf(mvstr, "P%d", c->pattern);
    } else {
        strcpy(mvstr, "MV");
    }
    *angptr = ang;
    *distptr = dist;
}

/* ===== auto/text_800396A4.c ===== */


static inline f32 SpeedScale800396A4(f32 range, f32 value) {
    f32 scale;
    f32 result;

    range = value / (1.0 + range);
    range = 1.0 - range;
    scale = 4.5f;
    result = range * scale + 0.5f;
    return result;
}

static inline s16 PickMove800396A4(u8 *obj) {
    s32 move = -1;

    if (*(f32 *)(obj + 0x110) < 0.8) {
        move = CritterFindMoveType((Critter *)(obj), 0x21, 0);
    }
    if (move < 0) {
        move = CritterFindMoveType((Critter *)(obj), 0x20, 1);
    }
    return move;
}

static inline f32 MaxEntry800396A4(u8 *obj) {
    f32 max = 0.0f;
    s32 i;

    for (i = 0; i < *(s16 *)(obj + 0x12A); i++) {
        if (*(f32 *)(obj + 0x134 + i * 0x24) > max) {
            max = *(f32 *)(obj + 0x134 + i * 0x24);
        }
    }
    return max;
}

/* 0x800396A4 -- run the compact golem/general AI path. */
s32 CritterGolemAI(Critter *c)
{
    s32 mt;
    CritterMove *move;
    CritterMove *nm;
    s32 anim32;

    CritterGetSingleTargetPlayer(c);
    {
        f32 sp = SpeedScale800396A4(c->hdr->health * gCurLevel->ene_health, c->health);
        c->invdifficulty = 1.0 / sp;
        c->difficulty = sp;
    }

    if (c->state == 0) {
        if (c->waypoint == NULL) {
            MaxPlayerDist(c);
        }
        CritterActivateChain(c);
    }

    move = &(c->hdr->moves)[
                c->move >= 0 ? c->move : 0];
    mt = -1;
    c->dmove = mt;
    c->dpattern = mt;
    c->dtgtpidx = mt;
    CritterGetDoAction(c);

    if (gTriggerCameraState != 0) {
        if (c->dmove < 0) {
            CritterSelectReadyMove(c);
        }
    } else if (time_stop_active == 0) {
        if (c->dmove < 0) {
            CritterLookForCriticalMove(c);
        }
        if (c->dmove < 0) {
            CritterChildCriticalMove(c);
        }
        if (c->dmove < 0) {
            CritterLookForReady(c);
        }
        if (c->dmove < 0) {
            CritterSelectReadyMove(c);
        }
    }

    if (c->dmove < 0) {
        c->dmove = c->move;
    }

    nm = &(c->hdr->moves)[c->dmove];
    if (time_stop_active == 0 || c->move < 0 ||
        move->type == MOVE_DEATH || nm->type == MOVE_DEATH ||
        move->type == MOVE_START || nm->type == MOVE_START) {
        CritterAnimate((u8 *)c);
    }

    if (c->move < 0) {
        c->move = 0;
    }
    anim32 = (s32)c->atree.animinfo.frame;
    move = &c->hdr->moves[c->move];
    switch (move->type) {
    case MOVE_DEATH:
        if (AnimDone(&c->atree.animinfo)) {
            CritterDropItem((Critter *)c);
            CritterDelInst(c);
            return 0;
        }
        {
            s32 dur = move->actionframe;
            if (dur > 0) {
                s32 elapsed = anim32 - dur;
                s32 total = c->atree.animinfo.numframes - dur;
                if (elapsed > 0 && total > 0) {
                    MBTreeSetAlpha(c->root, 255 - elapsed * 255 / total, 1);
                }
            }
        }
        break;
    }

    if (move->type == MOVE_DEATH || time_stop_active == 0) {
        CritterMoveSetup((u8 *)c, (u8 *)move);
        CritterActivate(c, move, anim32);
        if (!CritterTranslate(c, move)) {
            CritterRotate(c, move);
        }
        CritterLookAtPlayer((u8 *)c, (s32 *)move);
    }

    if (1.0 != shrink_scale) {
        if (c->mbnode != NULL) {
            MBTreeSetScale(shrink_scale, shrink_scale, shrink_scale, c->mbnode);
        }
        if (c->shadow != NULL) {
            MBTreeSetScale(shrink_scale, shrink_scale, shrink_scale, c->shadow);
        }
    } else {
        if (c->mbnode != NULL) {
            MBTreeClearFlags(c->mbnode, 8, 0);
        }
        if (c->shadow != NULL) {
            MBTreeClearFlags(c->shadow, 8, 0);
        }
    }
    return 1;
}

/* ===== auto/text_800395C8.c ===== */
/* Functions from 0x800395C8 to 0x800396A4, found by decomp-toolkit. */




static inline void expirePush395C8(f32* force, f32* time) {
    if (*time > 0.0 && gGameTime - *time > 15.0) {
        *force = 0.0f;
        *time = 0.0f;
    }
}
/* 0x800395C8 -- expire the critter's transient move counter and both timed
 * counter pairs for each of its four effect slots. */
void CritterUpdateCounters(Critter *c)
{
    s32 i;
    s32 moveType;
    f64 zero;
    f64 timeout;
    f32 clear;
    f32 current;

    moveType = c->hdr->moves[c->move].type;
    if ((((f64)c->dmgtime > 0.0) &&
         ((f64)(gGameTime - c->dmgtime) > 3.0)) ||
        moveType == MOVE_ROAR ||
        (moveType >= MOVE_HITREACT && moveType < MOVE_ATTACKS)) {
        c->dmgtaken = 0.0f;
        c->dmgtype = 0;
        c->dmgtime = 0.0f;
    }

    zero = 0.0;
    timeout = 15.0;
    clear = 0.0f;
    for (i = 0; i < 4; i++) {
        current = c->playerDamage[i].receivedTime;
        if ((f64)current > zero &&
            (f64)(gGameTime - current) > timeout) {
            c->playerDamage[i].received = clear;
            c->playerDamage[i].receivedTime = clear;
        }
        current = c->playerDamage[i].dealtTime;
        if ((f64)current > zero &&
            (f64)(gGameTime - current) > timeout) {
            c->playerDamage[i].dealt = clear;
            c->playerDamage[i].dealtTime = clear;
        }
    }
}

/* ===== auto/text_8003946C.c ===== */



/* 0x8003946C -- consume a critter's pending knockback vector, applying the
 * damage-class scale and clamping the accumulated velocity. */
void CritterDoKnockback(Critter *c)
{
    s16 type;
    f32 scale;
    f32 lengthSquared;

    scale = 0.0f;
    type = c->hdr->desc->etype;
    if (type == 4) {
        return;
    }

    if ((f64)c->health <= 0.0) {
        scale = 20.0f;
    } else if ((c->dmgtype & 0x10140) != 0) {
        scale = 10.0f;
    } else if ((c->dmgtype & 0x20) != 0) {
        scale = 7.5f;
    } else if ((c->dmgtype & 0x10) != 0) {
        scale = 5.0f;
    }

    if (type == 3) {
        scale = (f32)((f64)scale - 5.0);
    }
    if ((f64)scale > 0.0) {
        c->kbvel[0] += c->dmgdir[0] * scale;
        c->kbvel[1] += c->dmgdir[1] * scale;
        c->kbvel[2] += c->dmgdir[2] * scale;

        lengthSquared =
            c->kbvel[0] * c->kbvel[0] +
            c->kbvel[1] * c->kbvel[1] +
            c->kbvel[2] * c->kbvel[2];
        if ((f64)lengthSquared > 1600.0) {
            NormalVector(c->kbvel);
            c->kbvel[0] =
                (f32)(40.0 * (f64)c->kbvel[0]);
            c->kbvel[1] =
                (f32)(40.0 * (f64)c->kbvel[1]);
            c->kbvel[2] =
                (f32)(40.0 * (f64)c->kbvel[2]);
        }

        c->dmgdir[0] = 0.0f;
        c->dmgdir[1] = 0.0f;
        c->dmgdir[2] = 0.0f;
    }
}

/* ===== auto/text_80038DDC.c ===== */









static inline void UpdatePos_80038DDC(CritterView_Process *obj) {
    obj->attn_pos.x = obj->worldpos.x;
    obj->attn_pos.y = obj->worldpos.y + obj->hdr->y_attn;
    obj->attn_pos.z = obj->worldpos.z;
    MulVec4Mat3((f32 *)obj->hdr->coll, (f32 *)&obj->coll_pos, (f32 *)obj->mtx);
    obj->coll_pos.x = obj->worldpos.x + obj->coll_pos.x;
    obj->coll_pos.y = obj->worldpos.y + obj->coll_pos.y;
    obj->coll_pos.z = obj->worldpos.z + obj->coll_pos.z;
}

static inline void UpdateElems_80038DDC(CritterView_Process *obj) {
    s32 i;

    for (i = 0; i < obj->hdr->ncolnodes; i++) {
        CritterHitNodeView_Process *e = &obj->colnodes[i];
        if (e->mbnode != NULL) {
            GetWorldMat(e->mbnode, (f32 *)e->matrix, (f32 *)(e->colnode + 0x20));
        } else {
            CopyMat4((f32 *)obj->mtx, (f32 *)e->matrix);
        }
    }
}

static inline void UpdateEffect_80038DDC(CritterView_Process *obj) {
    if (obj->meteridx >= 0) {
        HealthMeterUpdate(obj->meteridx, obj->health);
    }
    if (obj->geometer_bar != NULL) {
        f32 r = obj->health / (obj->hdr->health * *(f32 *) ((u8 *)gCurLevel + 0xAC));
        if (obj->health <= 0.0) {
            AtreeDelete(obj->geometer);
            obj->geometer_bar = NULL;
        } else {
            MBTreeSetScale(r, 1.0f, 1.0f, obj->geometer_bar);
        }
    }
}

static inline s32 CountAlive_80038DDC(CritterView_Process *obj) {
    CritterView_Process *p;
    s32 count = 0;

    for (p = obj->child; p != NULL; p = p->child) {
        if (p->health > 0.0f) {
            count++;
        }
    }
    return count;
}

static inline BOOL CheckGround_80038DDC(Vec3_Process *pos) {
    void *hit = FloorCollide((f32 *)pos, 0, 0, 2, 5.0f, 4.0f, -1000.0f);
    return hit ? TRUE : FALSE;
}

static inline s32 CountDead_80038DDC(CritterView_Process *obj) {
    s32 n = 1;
    CritterView_Process *p;

    for (p = obj->child; p != NULL; p = p->child) {
        if (n > 0 && p->health <= 0.0f) {
            n++;
        } else {
            n = 0;
        }
    }
    return n;
}

s32 ProcessCritter(Critter *c)
{
    s32 alive;
    Critter *skinChild;
    Critter *child;
    CritterMove *move;
    s32 type;
    s32 allDead;
    s32 collided;
    f32 scale;
    f32 childHealth;

    if (c->parent != NULL) {
        return 0;
    }
    alive = 0;
    for (child = c->child; child != NULL; child = child->child) {
        if (child->health > 0.0f) {
            alive++;
        }
    }
    c->activekids = (s8)alive;

    GetWorldMat(c->mbnode, &c->mtx[0][0], NULL);
    c->attn_pos[0] = c->worldpos[0];
    c->attn_pos[1] = c->worldpos[1] + c->hdr->y_attn;
    c->attn_pos[2] = c->worldpos[2];
    MulVec4Mat3(c->hdr->coll, c->coll_pos, &c->mtx[0][0]);
    c->coll_pos[0] = c->worldpos[0] + c->coll_pos[0];
    c->coll_pos[1] = c->worldpos[1] + c->coll_pos[1];
    c->coll_pos[2] = c->worldpos[2] + c->coll_pos[2];

    CritterUpdateColnodes(c);
    CritterDoKnockback((Critter *)c);
    CritterUpdateCounters((Critter *)c);
    if (c->meteridx >= 0) {
        HealthMeterUpdate(c->health, c->meteridx);
    }
    if (c->geometer_bar != NULL) {
        scale = c->health /
                (c->hdr->health *
                 gCurLevel->ene_health);
        if ((f64)c->health <= 0.0) {
            AtreeDelete(&c->geometer);
            c->geometer_bar = NULL;
        } else {
            MBTreeSetScale(scale, 1.0f, 1.0f,
                           c->geometer_bar);
        }
    }

    {
        Critter *current = c->child;
        while (current != NULL) {
            CopyMat4(&c->mtx[0][0], &current->mtx[0][0]);
            current->attn_pos[0] = c->attn_pos[0];
            current->attn_pos[1] = c->attn_pos[1];
            current->attn_pos[2] = c->attn_pos[2];
            current->coll_pos[0] = c->coll_pos[0];
            current->coll_pos[1] = c->coll_pos[1];
            current->coll_pos[2] = c->coll_pos[2];
            if (current->movenode != NULL) {
                GetWorldMat(current->movenode, current->worldMoveMatrix, NULL);
                current->worldpos[0] = current->moveOrigin[0];
                current->worldpos[1] = current->moveOrigin[1];
                current->worldpos[2] = current->moveOrigin[2];
            } else {
                CopyMat4(&c->mtx[0][0], current->worldMoveMatrix);
            }
            CritterUpdateColnodes(current);
            CritterUpdateCounters((Critter *)current);
            if (current->meteridx >= 0) {
                HealthMeterUpdate(current->health, current->meteridx);
            }
            if (current->geometer_bar != NULL) {
                scale = current->health /
                        (current->hdr->health *
                         gCurLevel->ene_health);
                if ((f64)current->health <= 0.0) {
                    AtreeDelete(&current->geometer);
                    current->geometer_bar = NULL;
                } else {
                    MBTreeSetScale(scale, 1.0f, 1.0f,
                                   current->geometer_bar);
                }
            }
            current = current->child;
        }
    }

    if (c->state == 3) {
        allDead = 1;
        for (child = c->child; child != NULL; child = child->child) {
            if (allDead > 0 &&
                (childHealth = child->health) <= 0.0f) {
                allDead++;
            } else {
                allDead = 0;
            }
        }
        if (allDead > 1) {
            c->health = -1.0f;
        }
        if (c->health <= 0.0f) {
            CritterKill(c);
        }
    }

    type = c->hdr->desc->etype;
    switch (type) {
    case 3:
    case 8:
        goto golem_ai_3_8;
    case 4:
        goto boss_ai;
    case 7:
        goto golem_ai_7;
    case 0:
    case 1:
    case 2:
    case 5:
    case 6:
        goto animate_ai;
    }
    goto ai_done;

golem_ai_3_8:
    if (!CritterGolemAI(c)) {
        return 0;
    }
    goto ai_done;

golem_ai_7:
    if (!CritterGolemAI(c)) {
        return 0;
    }
    goto ai_done;

boss_ai:
    if (!CritterBossAI(c)) {
        return 0;
    }
    goto ai_done;

animate_ai:
    CritterAnimate((u8 *)c);
    if (FloorCollide(c->worldpos, 0, 0, 2, 5.0f,
                     4.0f, -1000.0f) != NULL) {
        collided = 1;
    } else {
        collided = 0;
    }
    if (collided) {
        c->worldpos[1] =
            gFloorCollisionResult.mtx[3][1] +
            c->hdr->y_offset;
        if (c->shadow != NULL) {
            CopyMat3((f32 *)gFloorCollisionResult.mtx, (f32 *)c->shadow);
            ((MBObject *)c->shadow)->mat[3][0] = c->worldpos[0];
            ((MBObject *)c->shadow)->mat[3][1] = c->worldpos[1];
            ((MBObject *)c->shadow)->mat[3][2] = c->worldpos[2];
            ((MBObject *)c->shadow)->mat[3][1] =
                (f32)(0.1 +
                      (f64)gFloorCollisionResult.mtx[3][1]);
        }
    }

ai_done:

    move = c->hdr->moves;
    move += c->move;
    if ((move->flags & 8) != 0) {
        if ((c->root->flags & 0x40) == 0) {
            MBTreeSetFlags(c->root, 0x40, 1);
        }
    } else if ((c->root->flags & 0x40) != 0) {
        MBTreeClearFlags(c->root, 0x40, 1);
    }
    CritterUpdateSkinfx((Critter *)c);
    skinChild = c->child;
    while (skinChild != NULL) {
        CritterUpdateSkinfx((Critter *)skinChild);
        skinChild = skinChild->child;
    }
    if (c->hdr->desc->didcount !=
        CritterCounter) {
        if (c->hdr->desc->atreelist != NULL) {
            DoTexMods(c->hdr->desc->atreelist);
        }
        c->hdr->desc->didcount =
            CritterCounter;
    }
    CopyMat4(&c->mtx[0][0], (f32 *)c->mbnode);
    UnparentMatrix(c->mbnode, (f32 *)c->mbnode->parent);

    c->attn_pos[0] = c->worldpos[0];
    c->attn_pos[1] = c->worldpos[1] + c->hdr->y_attn;
    c->attn_pos[2] = c->worldpos[2];
    MulVec4Mat3(c->hdr->coll, c->coll_pos,
                &c->mtx[0][0]);
    c->coll_pos[0] = c->worldpos[0] + c->coll_pos[0];
    c->coll_pos[1] = c->worldpos[1] + c->coll_pos[1];
    c->coll_pos[2] = c->worldpos[2] + c->coll_pos[2];
    return 1;
}

/* ===== auto/text_80038D18.c ===== */

static inline void countPlayers_80038D18(void) {
    s32 count = 0;
    Player *p = (Player *)gPlayers;
    s32 i;

    for (i = 0; i < 4; i++, p++) {
        if (p->state == 1) {
            count++;
        }
        CritterPlayerNTargets[i] = 0.0f;
    }
    CritterNActivePlayers = count;
}

/* 0x80038D18 -- per-frame critter list step: reset per-player scratch, count
 * active players, then process every live critter, summing their results. */
s32 ProcessCritterList(void)
{
    s32 i;
    s32 total;

    total = 0;
    CritterCounter++;
    CritterInitPlayerData();

    for (i = 0; i < NumCritterInsts; i++) {
        if (gCritterPool[i].hdr != NULL) {
            total += ProcessCritter(&gCritterPool[i]);
        }
    }
    return total;
}

/* ===== auto/text_800383A8.c ===== */
















static inline void AddScore383(s32 player, f32 amount) {
    s32 i;
    s32 end;
    Player *p;

    i = player;
    if (player >= 0) {
        end = player + 1;
    } else {
        i = 0;
        end = 4;
    }
    for (p = (Player *)&gPlayers[i]; i < end; i++, p++) {
        if (p->state == 1) {
            AddExp(i, (s32)amount, 0);
        }
    }
}

static inline void RemoveSlot383(Critter *obj, void *child) {
    s32 i;
    s32 j;

    for (i = 0; i < obj->atree.nanodes; i++) {
        if (obj->atree.firstanode[i].obj == child) {
            obj->atree.firstanode[i].type = 0;
            obj->atree.firstanode[i].obj = 0;
            for (j = 0; j < obj->hdr->nmoves; j++) {
                if (i == obj->hdr->moves[j].nodeidx) {
                    obj->hdr->moves[j].nodeidx = -1;
                }
            }
        }
    }
}

static inline s32 LoadPartModel383(Critter *obj, CritterHitNode *e) {
    char buf[40];
    s32 s = obj->hdr->desc->model;

    sprintf(buf, "%sD%s", obj->hdr->desc->prefix, e->colnode->node);
    return MBOX_ReallyFindObject(buf, s, s, 1);
}

static inline void Kill383(Critter *obj) {
    Critter *p;

    if (obj->state != 1) {
        obj->state = 1;
        CritterAwardExp(-1, 0.2 * obj->hdr->base_exp);
        if (obj->parent == NULL) {
            for (p = obj->child; p != NULL; p = p->child) {
                p->health = 1.0f;
            }
        }
        switch (obj->hdr->desc->etype) {
        case 4:
            if (obj->parent == NULL) {
                BossDying();
            }
            break;
        }
    }
}

s32 CritterDamage(Critter *obj, f32 damage, s32 player, u32 flags, f32 *pos, f32 *dir, s32 mode) {
    s32 type;
    CritterHitNode *e;
    f32 amount;
    s32 n;
    CritterMove *item;
    Critter *c;
    Critter *q;

    if (obj->hdr == NULL) {
        return -1;
    }
    if (obj->state < 2) {
        return -1;
    }
    item = &obj->hdr->moves[obj->move];
    if (item->type == 0x23) {
        flags &= ~0x130;
        damage *= 0.25;
        if (item->fxframe >= 1000) {
            if (!(obj->didfx & 1) && item->movefx >= 0) {
                obj->didfx |= 1;
                CritterDoSfx((Critter *)(obj), item->movefx, 0, 1, -1);
            }
        }
    }
    ModifyDamage(&damage, &flags, obj->hdr->resist, obj->hdr->armor);
    type = obj->hdr->desc->etype;
    if (gGameOptions.no_damage == 3 && player >= 0) {
        damage = 10000.0f;
    }
    if (type != 4 && shrink_scale < 1.0) {
        damage *= 2.0;
    }
    obj->dmgtaken += damage;
    if (type == 4 && (gBossRuneState < 1 || gBossRuneState > 4)) {
        damage *= crit_player_damage_mul[CritterNActivePlayers];
    }
    if (player >= 0) {
        f32 frac;
        f32 max;

        max = obj->hdr->health * gCurLevel->ene_health;
        amount = (damage < 0.0f) ? 0.0f : ((damage > obj->health) ? obj->health : damage);
        frac = amount / (1.0 + max);
        if (frac > 1.0) {
            frac = 1.0f;
        }
        n = frac * obj->hdr->base_exp;
        if (type == 4) {
            n *= CritterNActivePlayers;
        }
        AddScore383(player, n);
        obj->playerDamage[player].dealt += amount;
        obj->playerDamage[player].dealtTime = gGameTime;
        if (flags & 0x800000) {
            do_heal_players(amount, &gPlayers[player], (f32 (*)[4])obj->mtx[0]);
        }
        if (type != 4) {
            if (gCurLevel->plevel > 0.0f) {
                f32 scale = 1.0f;
                f32 level = gPlayers[player].level;

                if (gPlayers[player].level < gCurLevel->plevel) {
                    scale = 1.0 - 0.02 * (gCurLevel->plevel - level);
                }
                if (scale < 0.1) {
                    scale = 0.1f;
                }
                damage *= scale;
            }
        }
    }
    if (!(flags & 0x100320) && obj->hitnodeidx >= 0) {
        e = &obj->colnodes[obj->hitnodeidx];
        if (e->damage >= e->maxdamage) {
            damage = 0.0f;
        } else {
            damage *= e->colnode->damagemul;
            if (e->damage + damage > e->maxdamage) {
                damage = e->maxdamage - e->damage;
                if (e->colnode->flags & 2) {
                    s32 id;

                    if (e->colnode->destroyidx >= 0) {
                        CritterDoTexmodNode((Critter *)(obj), e->colnode->destroyidx, 0, e->position);
                    }
                    id = LoadPartModel383(obj, e);
                    if (e->mbnode != NULL) {
                        if (id >= 0) {
                            MBSetObject((MBObject *)e->mbnode, id);
                        }
                        RemoveSlot383(obj, e->mbnode);
                        if ((e->colnode->flags & 4) && ((MBObject *)e->mbnode)->child != NULL) {
                            CritterRemoveColnodeSub((Critter *)(obj), ((MBObject *)e->mbnode)->child, 2);
                        }
                    }
                    if (e->dmgdbgnode != NULL) {
                        MBRemoveNode(e->dmgdbgnode, 1);
                        e->dmgdbgnode = NULL;
                    }
                }
            }
            e->damage += damage;
        }
    }
    if (damage <= 0.0) {
        return 0;
    }
    obj->dmgtype |= flags;
    if (dir != NULL) {
        obj->dmgdir[0] = dir[0] + obj->dmgdir[0];
        obj->dmgdir[1] = dir[1] + obj->dmgdir[1];
        obj->dmgdir[2] = dir[2] + obj->dmgdir[2];
    }
    obj->dmgtime = gGameTime;
    if (pos == NULL) {
        pos = obj->attn_pos;
    }
    obj->health -= damage;
    if (obj->health <= 0.0) {
        Kill383(obj);
        if (player >= 0) {
            gPlayers[player].save.stats[gPlayers[player].character].enemies_killed++;
        }
        return 1;
    }
    if (obj->parent != NULL) {
        obj->parent->health -= damage;
        c = (Critter *)obj->parent;
        if (c->health <= 0.0) {
            Kill383(c);
            return 1;
        }
    }
    if (obj->nkids > 0) {
        f32 count;

        c = obj->child;
        count = 0.0f;
        for (q = c; q != NULL; q = q->child) {
            if (q->state >= 2) {
                count += 1.0;
            }
        }
        if (count > 0.0) {
            f32 share = 0.5 * (damage / count);

            for (; c != NULL; c = c->child) {
                if (c->state >= 2) {
                    c->health -= share;
                    if (c->health <= 0.0) {
                        Kill383(c);
                    }
                }
            }
        }
    }
    if (!(flags & 0x01000000)) {
        CritterPackedType *def = obj->hdr;

        if (!(flags & 0xF)) {
            if (mode == 2 && def->hit2fxidx >= 0) {
                CritterDoSfx((Critter *)(obj), def->hit2fxidx, pos, 0, -1);
            } else {
                CritterDoSfx((Critter *)(obj), def->hit1fxidx, pos, 0, -1);
            }
        } else {
            AddEnemyHitCol(pos, obj->mtx[0], flags, 0, type, def->hht);
        }
        if (flags & 0x100320) {
            obj->flashwhite = 2;
        } else if (obj->hitnodeidx >= 0) {
            obj->colnodes[obj->hitnodeidx].flashwhite = 2;
        }
    }
    if (obj->waypoint != NULL) {
        obj->waypoint = NULL;
    }
    return 0;
}

/* ===== auto/text_800380F0.c ===== */






/* 0x800380F0 -- score a swept point against a critter's active hit nodes,
 * falling back to its body radius when it has no qualifying node. */
f32 CritterLineRootColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 dotThresh, f32 limit, f32 *out)
{
    /* Xbox GetTargetSub records a four-float direction; GC uses xyz. */
    f32 delta[4];
    CritterPackedType *hdr;
    s32 i;
    CritterHitNode *node;
    CritterColDescriptor *nodeDef;
    f32 best;
    f32 bestScore;
    f32 slope;
    f32 dist;
    f32 q;
    f32 dot;
    f32 thresh;
    f32 score;
    f32 nodeMax;

    best = 2.0e21f;
    hdr = c->hdr;
    bestScore = best;
    if (limit > 0.0) {
        slope = (1.0 - dotThresh) / limit;
    } else {
        slope = 0.0f;
    }
    if (c->health <= 0.0f) {
        return 2.0e21f;
    }
    if (c->state < 2) {
        return 2.0e21f;
    }
    if ((hdr->flags & 2) != 0) {
        for (i = 0; i < hdr->ncolnodes; i++) {
            node = &c->colnodes[i];
            if (node->mbnode == NULL) {
                continue;
            }
            if (node->damage >= node->maxdamage) {
                continue;
            }
            delta[0] = node->position[0] - origin[0];
            delta[1] = node->position[1] - origin[1];
            delta[2] = node->position[2] - origin[2];
            dist = NormalVector(delta);
            if (limit > 0.0 && dist > limit) {
                continue;
            }
            nodeDef = node->colnode;
            nodeMax = nodeDef->maxdist;
            if (nodeMax > 0.0 && dist > nodeMax) {
                continue;
            }
            dist = dist - nodeDef->rad;
            q = fqdist(delta[0], delta[2]);
            dot = delta[0] * forward[0] + delta[2] * forward[2];
            if (slope > 0.0) {
                thresh = q * (dist * slope + dotThresh);
            } else {
                thresh = dotThresh;
            }
            if (dot <= thresh) {
                continue;
            }
            score = dist / (node->colnode->priority * (dot - thresh));
            if (score < bestScore) {
                out[0] = delta[0];
                bestScore = score;
                best = dist;
                out[1] = delta[1];
                out[2] = delta[2];
            }
        }
        if (best < 2.0e21) {
            return best;
        }
    }
    delta[0] = c->coll_pos[0] - origin[0];
    delta[1] = c->coll_pos[1] - origin[1];
    delta[2] = c->coll_pos[2] - origin[2];
    dist = NormalVector(delta);
    if (limit > 0.0 && dist > limit) {
        return 2.0e21f;
    }
    dist = dist - c->hdr->rad;
    q = fqdist(delta[0], delta[2]);
    dot = delta[0] * forward[0] + delta[2] * forward[2];
    thresh = q * (dist * slope + dotThresh);
    if (dot <= thresh) {
        return 2.0e21f;
    }
    out[0] = delta[0];
    out[1] = delta[1];
    out[2] = delta[2];
    return dist;
}

/* ===== auto/text_80037F84.c ===== */





Critter *CritterLineCollide(f32 *arg0, f32 *arg1, f32 farg0, f32 farg1, f32 *arg2, f32 *arg3) {
    f32 x, y, z;
    f32 best;
    f32 pos[5];
    f32 d;
    Critter *p;
    Critter *found;
    s32 i;
    s32 n;
    f32 tmp[4];

    best = 2e+21f;
    p = NULL;
    found = NULL;
    i = -1;
    tmp[0] = 0;
    while ((n = NumCritterInsts) >= 0) {
        if (p != NULL && p->child != NULL) {
            p = p->child;
        } else {
            for (i++; i < n; i++) {
                u8 *q = (u8 *)&gCritterPool[i];

                p = (Critter *)q;
                if (*(s32 *)(q + 8) >= 2 && p->parent == NULL) {
                    break;
                }
            }
            if (i >= n) {
                break;
            }
        }
        d = CritterLineRootColSub((Critter *)(p), arg0, arg1, farg0, farg1, pos);
        if (d < best) {
            best = d;
            x = pos[0];
            y = pos[1];
            found = p;
            z = pos[2];
        }
    }
    if (arg2 != NULL) {
        if (best >= 2e+21) {
            if (arg2 != NULL) {
                arg2[0] = arg1[0];
                arg2[1] = arg1[1];
                arg2[2] = arg1[2];
            }
        } else {
            arg2[0] = x;
            arg2[1] = y;
            arg2[2] = z;
        }
    }
    if (arg3 != NULL) {
        *arg3 = best;
    }
    return (Critter *)found;
}

/* ===== auto/text_80037D34.c ===== */
/* Functions from 0x80037D34 to 0x80037F84, found by decomp-toolkit. */



/* 0x80037ED0 -- allocate or replace one of the four timed id slots. */
void CritterSetFxHitTime(f32 add, Critter *c, s32 id)
{
    s32 i;
    s32 oldest;
    f32 oldest_time;
    s32 offset;

    oldest = -1;
    oldest_time = -1.0f;
    if ((f64)add <= 0.0) {
        return;
    }

    for (i = 0, offset = 0; i < 4; i++, offset += sizeof(f32)) {
        if (gGameTime > c->fxhittime[i]) {
            c->fxhitidx[i] = id;
            c->fxhittime[i] = gGameTime + add;
            return;
        }
        if ((f64)oldest_time < 0.0 ||
            c->fxhittime[i] < oldest_time) {
            oldest_time = c->fxhittime[i];
            oldest = i;
        }
    }
    if (oldest < 0) {
        return;
    }
    c->fxhitidx[oldest] = id;
    c->fxhittime[oldest] = gGameTime + add;
}

/* 0x80037E80 -- test whether a timed per-player slot is active for `id`. */
s32 CritterNoHitSub(Critter *c, s32 id)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (c->fxhitidx[i] == id) {
            if (gGameTime < c->fxhittime[i]) {
                return 1;
            }
        }
    }
    return 0;
}

static inline s32 HasActive(Critter *arg0, s32 arg1) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (arg0->fxhitidx[i] == arg1 && gGameTime < arg0->fxhittime[i]) {
            return 1;
        }
    }
    return 0;
}

/* 0x80037D44 -- search this critter and its immediate family for an active
 * timed slot.  Children are searched only for a root critter. */
s32 CritterNoHit(Critter *c, s32 id)
{
    Critter *relative;

    if (CritterTimedSlotActive(c, id)) {
        return 1;
    }
    relative = c->parent;
    if (relative != NULL) {
        if (CritterTimedSlotActive(relative, id)) {
            return 1;
        }
    } else {
        relative = c->child;
        while (relative != NULL) {
            if (CritterTimedSlotActive(relative, id)) {
                return 1;
            }
            relative = relative->child;
        }
    }
    return 0;
}

/* 0x80037D34 -- begin a collision scan, excluding skip.
 * The original interface accepts position/radius even though GC does not
 * consume them; callers still pass them in r3/f1, with skip in r4. */
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip)
{
    crit_skipcol = skip;
    crit_colidx = 0;
}

/* ===== auto/text_80037C08.c ===== */




/* 0x80037C08 -- find an active collision node within `radius` and, when
 * requested, inside the caller's forward-facing half-space. */
s32 CritterLineNodeColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 *delta, f32 radius, f32 dotThreshold)
{
    s32 i;
    CritterHitNode *node;
    f32 distance;
    u8 unused[16];

    i = 0;
    while (i < c->hdr->ncolnodes) {
        node = &c->colnodes[i];
        if (node->mbnode == NULL) {
            goto next;
        }
        if (node->damage >= node->maxdamage) {
            goto next;
        }

        delta[0] = node->position[0] - origin[0];
        delta[1] = node->position[1] - origin[1];
        delta[2] = node->position[2] - origin[2];
        distance = NormalVector2D(delta);
        if (distance > radius + node->colnode->rad) {
            goto next;
        }
        if (dotThreshold > -1.0 &&
            delta[0] * forward[0] + delta[2] * forward[2] < dotThreshold) {
            goto next;
        }
        c->hitnodeidx = (s16)i;
        return 1;

    next:
        i++;
    }

    c->hitnodeidx = -1;
    return 0;
}

/* ===== auto/text_80037A10.c ===== */





static inline s32 HasActiveChain_80037A10(Critter *e, s32 id) {
    Critter *p;

    if (CritterNoHitSub((Critter *)(e), id)) {
        return 1;
    }
    if (e->parent != NULL) {
        if (CritterNoHitSub((Critter *)(e->parent), id)) {
            return 1;
        }
    } else {
        for (p = e->child; p != NULL; p = p->child) {
            if (CritterNoHitSub((Critter *)(p), id)) {
                return 1;
            }
        }
    }
    return 0;
}

static inline s32 InRange_80037A10(Critter *e, f32 *pos, f32 *dir, f32 *out, f32 range, f32 minDot) {
    f32 unused[3];

    out[0] = e->coll_pos[0] - pos[0];
    out[1] = e->coll_pos[1] - pos[1];
    out[2] = e->coll_pos[2] - pos[2];
    if (NormalVector2D(out) > range + e->hdr->rad) {
        return 0;
    }
    if (minDot > 0.0 && out[0] * dir[0] + out[2] * dir[2] < minDot) {
        return 0;
    }
    return 1;
}

/* 0x80037A10 -- expanded collision query across all critter roots, excluding
 * families that already own the supplied timed hit id. */
Critter *CritterExpCollide(f32 *origin, f32 *forward, f32 radius,
                           f32 dot, f32 *contact, s32 timedId)
{
    Critter *c;
    u8 unused2[8];
    f32 delta[3];
    u8 unused[16];
    f32 bodyRadius;
    f32 distance;
    s32 result;

    result = 0;
    if (contact == NULL) {
        contact = delta;
    }
    while (crit_colidx < NumCritterInsts) {
        c = &gCritterPool[crit_colidx++];
        if (c->hdr == NULL || c == crit_skipcol) {
            continue;
        }
        if (CritterMoveNoHit(c, timedId)) {
            continue;
        }
        if ((c->hdr->flags & 2) != 0) {
            result = CritterLineNodeColSub(c, origin, forward, contact,
                                           radius, dot);
        }
        if (!result) {
            s32 collided;

            contact[0] = c->coll_pos[0] - origin[0];
            contact[1] = c->coll_pos[1] - origin[1];
            contact[2] = c->coll_pos[2] - origin[2];
            distance = NormalVector2D(contact);
            bodyRadius = radius + c->hdr->rad;
            if (distance > bodyRadius) {
                collided = 0;
            } else if (dot > -1.0 &&
                       contact[0] * forward[0] +
                       contact[2] * forward[2] < dot) {
                collided = 0;
            } else {
                collided = 1;
            }
            result = collided;
        }
        if (result) {
            return c;
        }
    }
    return NULL;
}

/* ===== auto/text_800378C8.c ===== */






/* 0x800378C8 -- test an expanded sphere/capsule against one critter's active
 * hit nodes. */
s32 CritterExpNodeColSub(Critter *c, f32 radius, f32 squaredExpand,
                         f32 height, f32 *origin, f32 *destination,
                         f32 *contact, s32 mode)
{
    f32 dx;
    f32 dy;
    f32 dz;
    f32 nodeRadius;
    CritterHitNode *node;
    s32 offset;

    offset = 0;
    while (offset < c->hdr->ncolnodes) {
        node = &c->colnodes[offset];
        if (node->mbnode == NULL) {
            goto next;
        }
        if (node->damage >= node->maxdamage) {
            goto next;
        }
        if (mode != 2 || (node->colnode->flags & 8) != 0) {
            dz = node->position[2] - destination[2];
            nodeRadius = radius + node->colnode->rad;
            dx = node->position[0] - destination[0];
            if (dx * dx + dz * dz >
                nodeRadius * nodeRadius + squaredExpand) {
                goto next;
            }
            dy = node->position[1] - destination[1];
            if (dy > nodeRadius + height) {
                goto next;
            }
            if (LineCylinderCollide(node->position, nodeRadius,
                                    nodeRadius, origin, destination,
                                    contact, mode)) {
                c->hitnodeidx = (s16)offset;
                return 1;
            }
        }
    next:
        offset++;
    }
    c->hitnodeidx = -1;
    return 0;
}

/* ===== auto/text_80037734.c ===== */





/* 0x80037734 -- sweep against one critter's active collision nodes and keep
 * either the first or nearest contact. */
s32 CritterMoveNodeColSub(Critter *c, f32 radius, f32 height,
                          f32 *offsetVec, f32 *lineStart, f32 *contact,
                          s32 first)
{
    f32 nodePosition[3];
    u8 positionPad[20];
    f32 hit[3];
    f32 best;
    f32 distance;
    f32 nodeRadius;
    u8 *base;
    u8 *node;
    CritterColDescriptor *nodeDef;
    s32 byteOffset;
    s32 i;
    s32 resultIndex;

    resultIndex = -1;
    i = 0;
    byteOffset = 0;
    best = -1.0f;
    /* `node` is deliberately a byte cursor that is ADVANCED onto the node's
     * position vector and then passed to LineCylinderCollide: the target emits
     * `lfsu f3,60(r4)` at 0x80037734+0x80 and reuses r4 as the call's p2
     * argument, which only a pointer that is reassigned in place produces.
     * Three typed rewrites were measured against the banked object and all
     * three move bytes because the update-form load is lost:
     *   `node = &c->hitnodes[i]` + `node->position[k]`   404 -> 408 B, 74 words
     *   walking `CritterHitNode *node; node++`           404 -> 400 B, 88 words
     *   typed node off the byte offset + `f32 *npos`     404 -> 408 B, 75 words
     * (the last one still shows `opcode multiset DIFFERS target-only: +1 lfsu`
     * under `fndiff game/enemy/critter CritterMoveNodeColSub --ops`). */
    while (i < c->hdr->ncolnodes) {
        base = (u8 *)c + byteOffset;
        node = base + offsetof(Critter, colnodes);
        if (*(void **)(base + (offsetof(Critter, colnodes) + offsetof(CritterHitNode, mbnode))) == NULL ||
            ((CritterHitNode *)node)->damage >= ((CritterHitNode *)node)->maxdamage ||
            (((CritterHitNode *)node)->colnode->flags & 8) == 0) {
            goto next;
        }
        nodeDef = ((CritterHitNode *)node)->colnode;
        nodeRadius = nodeDef->rad;
        nodePosition[0] = *(f32 *)(node += offsetof(CritterHitNode, position)) + offsetVec[0];
        nodePosition[1] = *(f32 *)(node + 4) + offsetVec[1];
        nodePosition[2] = *(f32 *)(node + 8) + offsetVec[2];
        if (LineCylinderCollide(lineStart, radius + nodeRadius,
                                height + nodeRadius, (f32 *)node,
                                nodePosition, hit, 1)) {
            if (first) {
                contact[0] = hit[0];
                contact[1] = hit[1];
                contact[2] = hit[2];
                return i + 1;
            }
            distance = fqdist(lineStart[0] - nodePosition[0],
                              lineStart[2] - nodePosition[2]);
            if (resultIndex < 0 || distance < best) {
                best = distance;
                resultIndex = i;
                contact[0] = hit[0];
                contact[1] = hit[1];
                contact[2] = hit[2];
            }
        }
next:
        i++;
        byteOffset += sizeof(CritterHitNode);
    }
    if (resultIndex >= 0) {
        return resultIndex + 1;
    }
    return 0;
}

/* ===== auto/text_800374FC.c ===== */




static inline s32 HasActiveChain(Critter *e, s32 id) {
    Critter *p;

    if (CritterNoHitSub((Critter *)(e), id)) {
        return 1;
    }
    if (e->parent != NULL) {
        if (CritterNoHitSub((Critter *)(e->parent), id)) {
            return 1;
        }
    } else {
        for (p = e->child; p != NULL; p = p->child) {
            if (CritterNoHitSub((Critter *)(p), id)) {
                return 1;
            }
        }
    }
    return 0;
}

static inline s32 InRange(Critter *e, f32 *a, f32 *b, f32 *arg2, s32 arg4, f32 r, f32 xz, f32 y) {
    struct {
        f32 x;
        f32 y;
        f32 z;
    } d;
    f32 hh = r + e->hdr->hht;
    f32 rr = r + e->hdr->rad;

    d.z = e->coll_pos[2] - b[2];
    d.x = e->coll_pos[0] - b[0];
    if (d.x * d.x + d.z * d.z > rr * rr + xz) {
        return 0;
    }
    d.y = e->coll_pos[1] - b[1];
    if (d.y > hh + y) {
        return 0;
    }
    if (LineCylinderCollide(e->coll_pos, rr, hh, a, b, arg2, arg4)) {
        return 1;
    }
    return 0;
}

/* 0x800374FC -- sweep a movement segment against every other live critter. */
void *CritterMoveNodeCol(f32 radius, f32 height, f32 *origin,
                         f32 *destination, f32 *contact, s32 ignore,
                         s32 mode)
{
    Critter *c;
    f32 dz;
    f32 dx;
    f32 dy;
    f32 horizontalSquared;
    f32 verticalSquared;
    u8 unused[8];
    s32 result;

    dz = destination[2] - origin[2];
    dx = destination[0] - origin[0];
    dy = destination[1] - origin[1];
    horizontalSquared = dx * dx + dz * dz;
    verticalSquared = dy * dy;
    result = 0;
    while (crit_colidx < NumCritterInsts) {
        c = &gCritterPool[crit_colidx++];
        if (c->hdr == NULL || c == crit_skipcol) {
            continue;
        }
        if (ignore >= 0) {
            if (CritterMoveNoHit(c, ignore)) {
                continue;
            }
        }
        if ((c->hdr->flags & 2) != 0) {
            result = CritterExpNodeColSub(c, radius, horizontalSquared,
                                          verticalSquared, origin, destination,
                                          contact, mode);
        }
        if (!result) {
            f32 verticalRadius;
            f32 horizontalRadius;
            s32 collided;

            horizontalRadius = radius + c->hdr->rad;
            dz = c->coll_pos[2] - destination[2];
            verticalRadius = radius + c->hdr->hht;
            dx = c->coll_pos[0] - destination[0];
            if (dx * dx + dz * dz >
                horizontalRadius * horizontalRadius + horizontalSquared) {
                collided = 0;
            } else if (c->coll_pos[1] - destination[1] >
                       verticalRadius + verticalSquared) {
                collided = 0;
            } else if (LineCylinderCollide(c->coll_pos, horizontalRadius,
                                           verticalRadius, origin, destination,
                                           contact, mode)) {
                collided = 1;
            } else {
                collided = 0;
            }
            result = collided;
        }
        if (result) {
            return c;
        }
    }
    return NULL;
}

/* ===== auto/text_800372A0.c ===== */

static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}


static inline BOOL OverMax_800372A0(f32 v, f32 max) {
    return max > 0.0 && v > max;
}
/* 0x800372A0 -- calculate range, facing and score for a world-space target. */
f32 CritterCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, f32 *target,
                      CritterTargetInfo *record)
{
    f32 forward[3];
    u8 vectorGap[4];
    f32 delta[3];
    f32 distance;
    f32 vertical;
    f32 dot;
    f32 score;
    f32 absdot;
    f32 absdot2;
    u8 unused[16];

    if (moveTarget != NULL) {
        if (c->difficulty < moveTarget->dif_min) {
            return 1.2e21f;
        }
        if (moveTarget->dif_max > 0.0 &&
            c->difficulty >= moveTarget->dif_max) {
            return 1.2e21f;
        }
    }

    delta[0] = target[0] - c->coll_pos[0];
    delta[1] = target[1] - c->coll_pos[1];
    delta[2] = target[2] - c->coll_pos[2];
    vertical = delta[1];
    delta[1] = 0.0f;
    distance = SlowNormalVector(delta);

    if (moveTarget != NULL) {
        if (distance < moveTarget->min) {
            return 1.01e21f;
        }
        if (moveTarget->max > 0.0 && distance > moveTarget->max) {
            return 1.02e21f;
        }
        if (vertical < 0.0f) {
            vertical = -vertical;
        }
        if (moveTarget->maxdy > 0.0 &&
            vertical > moveTarget->maxdy) {
            return 1.03e21f;
        }
        YawVec3(c->mtx[2], forward, -moveTarget->ang);
        forward[1] = 0.0f;
        SlowNormalVector(forward);
        dot = delta[0] * forward[0] + delta[2] * forward[2];
        if (dot < moveTarget->arc) {
            return 1.1e21f;
        }
        score = CritterCalcTargetScore(distance, dot, &absdot);
    } else {
        forward[0] = c->mtx[2][0];
        forward[1] = 0.0f;
        forward[2] = c->mtx[2][2];
        SlowNormalVector(forward);
        dot = delta[0] * forward[0] + delta[2] * forward[2];
        score = CritterCalcTargetScore(distance, dot, &absdot2);
    }
    if (record != NULL) {
        record->dp = dot;
        record->dist = distance;
        record->testdist = score;
        record->dpos[0] = delta[0];
        record->dpos[1] = delta[1];
        record->dpos[2] = delta[2];
    }
    return score;
}

/* ===== auto/text_800371BC.c ===== */
/* Functions from 0x800371BC to 0x800372A0, found by decomp-toolkit. */


/* 0x800371BC -- insert a target record into the four-entry distance-sorted
 * target list. */
void CritterInsertTarget(Critter *c, CritterTargetInfo *target)
{
    s32 count;
    s32 insert;
    s32 shift;
    f32 distance;

    count = c->ntargets;
    insert = 0;
    distance = target->testdist;

    while (insert < count) {
        if (distance < c->targets[insert].testdist) {
            for (shift = count; shift > insert; shift--) {
                if (shift < 4) {
                    c->targets[shift] = c->targets[shift - 1];
                }
            }
            break;
        }
        insert++;
    }

    if (c->ntargets < 4) {
        c->ntargets++;
    }
    if (insert < 4) {
        c->targets[insert] = *target;
    }
}

/* ===== auto/text_80036FBC.c ===== */




static inline f32 clampRatio(f32 r, f64 lo) {
    return r < lo ? lo : (r > maxinvanger ? maxinvanger : r);
}

static inline f32 calcFactor(f32 num, f32 den, f64 thresh, f64 lo) {
    if (den < thresh) {
        return thresh + maxinvanger;
    }
    return clampRatio(num / den, lo);
}

/* 0x80036FBC -- collect and distance-sort all eligible player targets. */
void CritterGetTargetPlayers(Critter *c)
{
    u8 unused2[4];
    f32 targetpos[3];
    CritterTargetInfo record;
    u8 unused[4];
    Player *player;
    s32 i;
    f32 score;
    f32 thr;

    c->ntargets = 0;
    if (c->health <= 0.0f) {
        return;
    }
    player = gPlayers;
    for (i = 0; i < 4; i++, player++) {
        if (player->state != 1) {
            continue;
        }
        if ((player->flags & 4) && c->state != 0) {
            if (c->hdr->desc->etype != 4) {
                continue;
            }
        }
        targetpos[0] = player->effectpos[0];
        targetpos[1] = player->effectpos[1];
        targetpos[2] = player->effectpos[2];
        score = CritterCalcTarget(c, &c->hdr->vis, targetpos,
                                  &record);
        if (c->waypoint != NULL) {
            thr = c->visrad;
            if (thr > 0.0 && score > thr) {
                continue;
            }
        }
        if (gGameTime < player->fxhittime) {
            record.testdist *= 1000.0;
        }
        if (score < 1.0e21) {
            record.pidx = i;
            record.invanger = CritterPlayerAnger(c, i);
            record.testdist = record.testdist * record.invanger;
            CritterInsertTarget(c, &record);
        }
    }
    for (i = 0; i < c->ntargets; i++) {
        s32 index = c->targets[i].pidx;
        if (index >= 0) {
            CritterPlayerNTargets[index] += 1.0f;
        }
    }
}

/* ===== auto/text_80036E00.c ===== */
/* Functions from 0x80036E00 to 0x80036FBC, found by decomp-toolkit. */



void CritterResolveMultipleTargets(Critter *obj) {
    s32 i;
    CritterTargetInfo *ent;
    s32 id;
    s32 lim;
    s32 j;
    s32 bestIdx;
    Critter *q;
    f32 bestVal;
    Critter *best;

    if (obj->activekids > 0 && obj->pattern < 0) {
        for (i = 0; i < obj->ntargets; i++) {
            ent = &obj->targets[i];
            id = ent->pidx;
            if (ent->invanger > 1.0) {
                lim = 2;
            } else if (ent->invanger > 0.75) {
                lim = 3;
            } else {
                lim = 4;
            }
            while (CritterPlayerNTargets[id] > lim) {
                bestVal = 0.0f;
                best = NULL;
                bestIdx = 0;
                for (q = obj->child; q != NULL; q = q->child) {
                    if (q->pattern < 0) {
                        for (j = 0; j < q->ntargets; j++) {
                            ent = &q->targets[j];
                            if (ent->pidx == id && (best == NULL || ent->testdist > bestVal)) {
                                bestVal = ent->testdist;
                                best = q;
                                bestIdx = j;
                                break;
                            }
                        }
                    }
                }
                if (best == NULL) {
                    break;
                }
                for (j = bestIdx; j < best->ntargets - 1; j++) {
                    best->targets[j] = best->targets[j + 1];
                }
                best->ntargets--;
                CritterPlayerNTargets[id] -= 1.0f;
            }
        }
    }
}

/* ===== auto/text_80036C70.c ===== */



/* 0x80036C70 -- choose the single best live player target. */
void CritterGetSingleTargetPlayer(Critter *c)
{
    f32 targetpos[3];
    CritterTargetInfo candidate;
    Player *player;
    s32 i;
    f32 score;

    c->ntargets = 0;
    if (c->health <= 0.0f) {
        return;
    }
    player = gPlayers;
    for (i = 0; i < 4; i++, player++) {
        if (player->state != 1 || (player->flags & 4) != 0) {
            continue;
        }
        targetpos[0] = player->effectpos[0];
        targetpos[1] = player->effectpos[1];
        targetpos[2] = player->effectpos[2];
        score = CritterCalcTarget(c, &c->hdr->vis,
                                  targetpos,
                                  &candidate);
        if (c->waypoint != NULL && c->visrad > 0.0 && score > c->visrad) {
            continue;
        }
        if (gGameTime < player->fxhittime) {
            score *= 1000.0;
        }
        if (c->ntargets == 0 ||
            score < c->targets[0].testdist) {
            c->ntargets = 1;
            candidate.testdist = score;
            candidate.pidx = i;
            candidate.invanger = 1.0f;
            c->targets[0] = candidate;
        }
    }
    if (c->ntargets != 0) {
        c->waypoint = NULL;
        CritterPlayerNTargets[c->targets[0].pidx] += 1.0f;
    }
}

/* ===== auto/text_80036B5C.c ===== */

/* 0x80036B5C -- score one entry in the critter's target list against the
 * optional move targeting constraints. */
f32 CritterReCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, s32 target)
{
    CritterTargetInfo *entry;
    f32 forward[3];
    f32 dot;
    f32 range;

    entry = &c->targets[target];
    if (moveTarget != NULL) {
        if (c->difficulty < moveTarget->dif_min) {
            return 1.2e21f;
        }
        if (moveTarget->dif_max > moveTarget->dif_min &&
            c->difficulty >= moveTarget->dif_max) {
            return 1.2e21f;
        }
    }

    range = entry->dist;
    if (moveTarget != NULL) {
        if (range < moveTarget->min) {
            return 1.01e21f;
        }
        if (moveTarget->max > 0.0 && range > moveTarget->max) {
            return 1.02e21f;
        }
        YawVec3(c->mtx[2], forward, -moveTarget->ang);
        forward[1] = 0.0f;
        SlowNormalVector(forward);
        dot = entry->dpos[0] * forward[0] + entry->dpos[2] * forward[2];
        if (dot < moveTarget->arc) {
            return 1.1e21f;
        }
    }
    range = range * entry->invanger;
    return range;
}

/* ===== auto/text_80036A58.c ===== */




s32 CritterGetTargetSub(Critter *arg0, CritterTargetCriteria *arg1, s32 arg2) {
    f32 best;
    f32 d;
    s32 i;
    s32 result;

    result = -1;
    best = 2e+21f;
    if (arg1 != NULL) {
        d = *(f32 *)((u8 *)arg1 + 0x18);
        if (d > 0.0 && arg0->moverad > d) {
            return -1;
        }
    }
    for (i = 0; i < arg0->ntargets; i++) {
        d = CritterReCalcTarget((Critter *)arg0, (CritterTargetCriteria *)arg1, i);
        if (result < 0 || d < best) {
            result = i;
            best = d;
        }
    }
    if (arg2 == 0 && best >= 1e+21) {
        result = -1;
    }
    if (result >= 0) {
        result = arg0->targets[result].pidx;
    } else if (arg2 != 0 && arg0->parent != NULL) {
        result = CritterGetTargetSub((Critter *)arg0->parent, arg1, arg2);
    }
    return result;
}

/* ===== auto/text_80036958.c ===== */


static inline f32 vecLenSq(f32 *v) {
    return v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
}
/* 0x80036958 -- resolve a critter target position from either its selected
 * player or the current waypoint chain. */
s32 CritterGetTarget(Critter *c, f32 *out)
{
    u8 unused[16];
    LookoutParam *waypoint;
    s32 result;

    if (c->ntargets <= 0) {
        goto init_waypoint_search;
    } else {
        s32 player = c->targets[0].pidx;
        Player *record = &gPlayers[player];

        out[0] = record->effectpos[0];
        out[1] = record->effectpos[1];
        out[2] = record->effectpos[2];
        result = 1;
        goto done;
    }

waypoint_body:
    {
        f32 dx;
        f32 dy;
        f32 x;
        f32 dz;
        f32 distance;

        dy = waypoint->worldmat[3][1] -
             c->worldpos[1];
        dx = (x = waypoint->worldmat[3][0]) - c->worldpos[0];
        dz = waypoint->worldmat[3][2] -
             c->worldpos[2];
        distance = dx * dx + dy * dy;
        distance = dz * dz + distance;

        if ((f64)distance < 1.0) {
            c->waypoint = NextWaypoint(waypoint);
            goto waypoint_test;
        } else {
            out[0] = x;
            out[1] = c->waypoint->worldmat[3][1];
            out[2] = c->waypoint->worldmat[3][2];
            result = 1;
            goto done;
        }
    }

init_waypoint_search:
waypoint_test:
    waypoint = c->waypoint;
    if (waypoint != NULL) {
        goto waypoint_body;
    }

    out[0] = 0.0f;
    out[1] = 0.0f;
    out[2] = 0.0f;
    result = 0;
done:
    return result;
}

/* ===== auto/text_800368DC.c ===== */
/* Functions from 0x800368DC to 0x80036958, found by decomp-toolkit. */





/* 0x800368DC -- add `amount` to a per-limb counter of the critter whose id
 * matches `id`, then stamp the companion slot with the current game time. */
void CritterDamagedPlayer(s32 slot, s32 id, f32 amount)
{
    s32 i;
    Critter *c;

    for (i = 0; i < NumCritterInsts; i++) {
        c = &gCritterPool[i];
        if (c->hdr != NULL && id == c->id) {
            break;
        }
    }
    if (i >= NumCritterInsts) {
        return;
    }
    gCritterPool[i].playerDamage[slot].received += amount;
    gCritterPool[i].playerDamage[slot].receivedTime = gGameTime;
}

/* ===== auto/text_800367CC.c ===== */

s32 CritterDamagePlayer(s32 *arg0, u8 *arg1, u8 *arg2, s32 arg3, f32 *arg4, f32 hitTime, s32 arg5) {
    s32 flags = *(s32 *)(arg2 + 4) | arg3;
    s32 idx = *arg0;
    f32 vol = *(f32 *)(arg2 + 0x2C) * *(f32 *)((u8 *)gCurLevel + 0xBC);
    s32 hit;
    Player *p;

    if (arg5 != 0 && *(s16 *)(arg2 + 0x42) >= 0) {
        CritterDoSfx((Critter *)arg1, *(s16 *)(arg2 + 0x42), (f32 *)(arg0 + 0x11), 0, -1);
        flags |= 0x01000000;
    }
    if (*(s16 *)(*(u8 **)(*(u8 **)(arg1 + 4) + 0x120) + 0x20) != 4 && shrink_scale < 1.0) {
        vol *= 0.5;
    }
    hit = damage_player(idx, vol, 1, flags, arg4);
    p = &((Player *)gPlayers)[idx];
    p->bossdamage = 0.0f;
    p->fxhittime = 0.25 + gGameTime;
    *(f32 *)(arg1 + idx * 0x10 + 0x1BC) += vol;
    *(f32 *)(arg1 + idx * 0x10 + 0x1C0) = gGameTime;
    return hit;
}

/* ===== auto/text_80036740.c ===== */


/* 0x80036740 -- award experience to one player (who >= 0) or all four active
 * players (who < 0), by the integer part of `amount`. */
void CritterAwardExp(int who, f32 amount)
{
    s32 end;
    Player *player;

    if (who >= 0) {
        end = who + 1;
    } else {
        who = 0;
        end = 4;
    }
    player = &gPlayers[who];
    for (; who < end; who++, player++) {
        if (player->state == 1) {
            AddExp(who, (s32)amount, 0);
        }
    }
}

/* ===== auto/text_80036424.c ===== */
/* 0x80036424 -- test an expanded critter node/body volume against players. */
s32 CritterNodePlayerCollide(Critter *c, struct CritterDamageDef *damage,
                              s32 enabled)
{
    u8 *dmg = (u8 *)damage;
    u8 framePad[16];
    f32 start[3];
    u8 startGap[20];
    f32 transformed[3];
    u8 transformedPad[4];
    f32 deltaFromNode[3];
    u8 nodePad[4];
    f32 deltaFromCritter[3];
    u8 critterPad[4];
    f32 playerPos[3];
    u8 unused[12];
    Player *player;
    f32 playerDamage;
    f32 distance;
    f32 nodeX;
    f32 nodeY;
    f32 nodeZ;
    f32 radius;
    f32 expansion;
    f32 bestDistance;
    s32 i;
    s32 bestPlayer;

    radius = (f32)(enabled != 0
                       ? (f64)(((CritterDamageDef *)dmg)->amount *
                               gCurLevel->ene_damage)
                       : 0.0);
    expansion = ((CritterDamageDef *)dmg)->radius;
    bestDistance = 2.0e21f;
    bestPlayer = -1;
    MulVecMat3(((CritterDamageDef *)dmg)->offset, transformed,
               c->worldMoveMatrix);
    nodeX = c->prevpos[0] + transformed[0];
    nodeY = c->prevpos[1] + transformed[1];
    nodeZ = c->prevpos[2] + transformed[2];
    start[0] = c->moveOrigin[0] + transformed[0];
    start[1] = c->moveOrigin[1] + transformed[1];
    start[2] = c->moveOrigin[2] + transformed[2];

    for (i = 0; i < 4; i++) {
        player = &gPlayers[i];
        if (player->state != 1 || player_can_be_damaged(player) == 0) {
            continue;
        }
        if (radius > 0.0 && gGameTime < player->fxhittime) {
            continue;
        }
        playerPos[0] = player->effectpos[0];
        playerPos[1] = player->effectpos[1];
        playerPos[2] = player->effectpos[2];
        if (!LineCylinderCollide(playerPos,
                                 player->col_radius + expansion,
                                 player->col_height + expansion,
                                 start, start, transformed, 0)) {
            continue;
        }
        deltaFromNode[0] = start[0] - nodeX;
        deltaFromNode[1] = start[1] - nodeY;
        deltaFromNode[2] = start[2] - nodeZ;
        deltaFromCritter[0] = playerPos[0] - c->coll_pos[0];
        *(volatile f32 *)&deltaFromCritter[1] =
            playerPos[1] - c->coll_pos[1];
        deltaFromCritter[2] = playerPos[2] - c->coll_pos[2];
        deltaFromCritter[1] = 1.0f;
        NormalVector(deltaFromNode);
        distance = NormalVector(deltaFromCritter);
        if (distance < bestDistance) {
            bestPlayer = i;
            bestDistance = distance;
        }
        if (radius > 0.0) {
            transformed[0] = deltaFromNode[0] + deltaFromCritter[0];
            transformed[1] = deltaFromNode[1] + deltaFromCritter[1];
            transformed[2] = deltaFromNode[2] + deltaFromCritter[2];
            transformed[0] = (f32)(2.0 * (f64)transformed[0]);
            transformed[1] = (f32)(2.0 * (f64)transformed[1]);
            transformed[2] = (f32)(2.0 * (f64)transformed[2]);
            CritterDamagePlayerInlineNode(player, c, dmg, 0, transformed, 1,
                                          1.0, 0.5, 0.0f,
                                          0.25, &playerDamage);
        }
    }
    return bestPlayer;
}

/* ===== auto/text_80036138.c ===== */


static inline void hitPlayer_80036138(u8 *arg0, u8 *arg1, u8 *p, f32 *dir) {
    s32 flags = *(s32 *)(arg1 + 0x4);
    f32 force = *(f32 *)(arg1 + 0x2C) * *(f32 *)((u8 *)gCurLevel + 0xBC);
    s32 idx = *(s32 *)p;
    u8 *q;

    if (*(s16 *)(arg1 + 0x42) >= 0) {
        CritterDoSfx((Critter *)(arg0), *(s16 *)(arg1 + 0x42), (f32 *)(p + 0x44), 0, -1);
        flags |= 0x01000000;
    }
    if (*(s16 *)(*(u8 **)(*(u8 **)(arg0 + 4) + 0x120) + 0x20) != 4 && shrink_scale < 1.0) {
        force *= 0.5;
    }
    damage_player(idx, force, 1, flags, dir);
    q = (u8 *)&gPlayers[idx];
    *(f32 *)(q + 0x914) = 0.0f;
    *(f32 *)(q + 0x8E8) = 0.25 + gGameTime;
    *(f32 *)(arg0 + idx * 0x10 + 0x1BC) += force;
    *(f32 *)(arg0 + idx * 0x10 + 0x1C0) = gGameTime;
}

/* 0x80036138 -- test the critter's forward fire segment against players. */
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage)
{
    u8 *dmg = (u8 *)damage;
    /* Original vectors have four components (Xbox locals; GC homes are
     * 16 bytes apart).  This path reads and writes only XYZ. */
    f32 start[4];
    f32 end[4];
    f32 delta[4];
    f32 transformed[4];
    f32 playerPos[4];
    /* Remaining reservation is not yet associated with an original local. */
    u8 unused[16];
    Player *player;
    f32 maxDistance;
    f32 radius;
    f32 minDistance;
    f32 distance;
    f32 halfForCollision;
    s32 i;

    maxDistance = ((CritterDamageDef *)dmg)->radius;
    radius = ((CritterDamageDef *)dmg)->hitrad;
    minDistance = ((CritterDamageDef *)dmg)->minrad;
    delta[0] = c->worldMoveMatrix[8];
    delta[1] = c->worldMoveMatrix[9];
    delta[2] = c->worldMoveMatrix[10];
    NormalVector(delta);
    YawVec3(delta, delta, ((CritterDamageDef *)dmg)->angle);
    PitchVec3(delta, delta, ((CritterDamageDef *)dmg)->pitch);
    MulVecMat3(((CritterDamageDef *)dmg)->offset, transformed,
               c->worldMoveMatrix);
    start[0] = c->moveOrigin[0] + transformed[0];
    start[1] = c->moveOrigin[1] + transformed[1];
    start[2] = c->moveOrigin[2] + transformed[2];
    end[0] = delta[0] * maxDistance + start[0];
    end[1] = delta[1] * maxDistance + start[1];
    end[2] = delta[2] * maxDistance + start[2];

    for (i = 0; i < 4; i++) {
        player = &gPlayers[i];
        if (player->state != 1 || gGameTime < player->fxhittime) {
            continue;
        }
        playerPos[0] = player->effectpos[0];
        playerPos[1] = player->effectpos[1];
        playerPos[2] = player->effectpos[2];
        delta[0] = playerPos[0] - start[0];
        delta[1] = playerPos[1] - start[1];
        delta[2] = playerPos[2] - start[2];
        distance = fqdist(delta[0], delta[2]);
        if (distance < minDistance || distance > maxDistance) {
            continue;
        }
        if (!LineCylinderCollide(playerPos,
                                 player->col_radius + radius,
                                 player->col_height + radius,
                                 start, end, transformed, 0)) {
            continue;
        }
        halfForCollision = 0.5f;
        if (ItemLineCollide(halfForCollision, start, playerPos, playerPos, 1) >= 0) {
            continue;
        }
        delta[0] = end[0] - start[0];
        delta[1] = end[1] - start[1];
        delta[2] = end[2] - start[2];
        NormalVector2D(delta);
        CritterDamagePlayerInline(player, c, dmg, 0, delta, 1, 1.0,
                                  0.5, 0.0f, 0.25);
    }
}

/* Detach the grabbed player and throw it along the critter's forward axis.
   Inlined into CritterDoDamage's phase-2 grab release. */
static void CritterReleasePlayer(Critter *c, CritterDamageDef *damageDef, f32 *dir, s32 held)
{
    Player *pp;

    pp = &gPlayers[held];
    PlayerUnsetParent(pp);
    dir[0] = ((MBObject *)c->mbnode)->mat[2][0];
    dir[1] = ((MBObject *)c->mbnode)->mat[2][1];
    dir[2] = ((MBObject *)c->mbnode)->mat[2][2];
    dir[1] = -0.1f;
    NormalVector(dir);
    dir[0] = dir[0] * damageDef->speed_min;
    dir[1] = dir[1] * damageDef->speed_min;
    dir[2] = dir[2] * damageDef->speed_min;
    CritterDamagePlayer((s32 *)pp, (u8 *)c, (u8 *)damageDef,
                        DMG_THROWN | DMG_BLOWNAWAY | DMG_KNOCKBACK, dir, 0.5f,
                        0);
    c->grabpidx = -1;
}

/* Scale the critter's animation rate by its remaining health and the level's
   enemy-health multiplier.  Inlined into CritterGolemAI and CritterBossAI. */
static void CritterSetDifficulty(Critter *c)
{
    f32 ratio;
    f32 speed;
    f32 rateBase;
    f32 rateScale;

    rateBase = 0.5f;
    rateScale = 4.5f;
    ratio = c->health /
            (1.0 + c->hdr->health *
                       gCurLevel->ene_health);
    speed = 1.0 - ratio;
    speed = rateBase + speed * rateScale;
    c->invdifficulty = 1.0 / speed;
    c->difficulty = speed;
}

/* ===== auto/text_80035E48.c ===== */

#define WRAP_ANGLE(a) ((a) > 3.141592654 ? (a) - 6.283185308 : ((a) <= -3.141592654 ? 6.283185308 + (a) : (a)))

void NodeLookAtPos(void *obj, f32 *target, f32 *yaw, f32 *pitch, f32 rotLimitY, f32 yawOfs, f32 rotLimitX, f32 pitchOfs) {
    f32 lim;
    f32 dyaw;
    f32 dpitch;
    f32 rot[4];
    f32 v[4];
    f32 yaw0;
    f32 pitch0;
    f32 tyaw;
    f32 tpitch;
    f32 m[16];

    if (target != NULL) {
        GetWorldMat(obj, m, 0);
        GetYawPitch(&m[8], &yaw0, &pitch0);
        v[0] = target[0] - m[12];
        v[1] = target[1] - m[13];
        v[2] = target[2] - m[14];
        GetYawPitch(v, &tyaw, &tpitch);
        tyaw -= yaw0;
        tpitch -= pitch0;
        tyaw += yawOfs;
        tpitch += pitchOfs;
    } else {
        tpitch = tyaw = 0.0f;
    }

    dyaw = tyaw - *yaw;
    dyaw = WRAP_ANGLE(dyaw);
    lim = 1.570796327 * gClockFrameStep;
    if (dyaw > lim) dyaw = lim;
    if (dyaw < -lim) dyaw = -lim;
    tyaw = *yaw + dyaw;
    *yaw = tyaw;

    dpitch = tpitch - *pitch;
    dpitch = WRAP_ANGLE(dpitch);
    lim = 1.570796327 * gClockFrameStep;
    if (dpitch > lim) dpitch = lim;
    if (dpitch < -lim) dpitch = -lim;
    tpitch = *pitch + dpitch;
    *pitch = tpitch;

    ExtractPYR(obj, rot);
    dyaw = tyaw - rot[1];
    dyaw = WRAP_ANGLE(dyaw);
    if (dyaw > rotLimitY) dyaw = rotLimitY;
    if (dyaw < -rotLimitY) dyaw = -rotLimitY;
    rot[1] += dyaw;
    dpitch = tpitch - rot[0];
    dpitch = WRAP_ANGLE(dpitch);
    if (dpitch > rotLimitX) dpitch = rotLimitX;
    if (dpitch < -rotLimitX) dpitch = -rotLimitX;
    rot[0] += dpitch;
    CreatePYRMatrix(obj, rot);
}

/* ===== auto/text_80035D08.c ===== */
void CritterLookAtPlayer(u8 *obj, s32 *msg) {
    f32 pos[3];
    u8 *data;
    f32 *p;
    s32 t;
    u8 *e;
    s32 flag = 0;

    data = *(u8 **)(obj + 4);
    if (msg != NULL && (msg[0] == 0x10 || msg[0] == 0)) {
        return;
    }
    if (msg != NULL && (msg[0] == 0x11 || (msg[1] & 1))) {
        flag = 1;
    }
    if (*(s16 *)(obj + 0xAC4) > 0) {
        flag = 1;
    }
    t = *(s16 *)(obj + 0xAC6);
    if (t > 0) {
        flag = 1;
        *(s16 *)(obj + 0xAC6) = t - gFrameTicks;
    }
    if (flag == 0 && *(s16 *)(obj + 0x124) >= 0) {
        e = (u8 *)&gPlayers[*(s16 *)(obj + 0x124)];
        p = pos;
        pos[0] = *(f32 *)(e + 0x54);
        pos[1] = *(f32 *)(e + 0x58);
        pos[2] = *(f32 *)(e + 0x5C);
    } else {
        p = NULL;
    }
    if (*(void **)(obj + 0xC8) != NULL) {
        NodeLookAtPos(*(void **)(obj + 0xC8), p, (f32 *)(obj + 0x100), (f32 *)(obj + 0x108),
                    *(f32 *)(data + 0x60), 0.0f, *(f32 *)(data + 0x68), *(f32 *)(data + 0x70));
    }
    if (*(void **)(obj + 0xCC) != NULL) {
        NodeLookAtPos(*(void **)(obj + 0xCC), p, (f32 *)(obj + 0x104), (f32 *)(obj + 0x10C),
                    *(f32 *)(data + 0x64), 0.0f, *(f32 *)(data + 0x6C), *(f32 *)(data + 0x74));
    }
}

/* ===== auto/text_80035BC8.c ===== */
/* 0x80035BC8 -- choose an available safe rock, or the available rock nearest
 * a requested player. */
s32 SafeRockNearestTarget(s32 player)
{
    f32 matrix[16];
    u8 unused[40];
    f32 playerX;
    f32 playerZ;
    f32 distance;
    f32 best;
    s32 i;
    s32 bestIndex;
    void *node;

    bestIndex = -1;
    best = 1e21f;
    if (player < 0) {
        s32 sum;
        for (i = 0; i < SafeRockNum; i++) {
            sum = *(volatile s32 *)&SafeRockIdx + i;
            sum++;
            bestIndex = sum % SafeRockNum;
            if (SafeRockActive(SafeRocks[i]) == 0) {
                return bestIndex;
            }
        }
        return -1;
    }
    playerX = gPlayers[player].pos[0];
    playerZ = gPlayers[player].pos[2];
    for (i = 0; i < SafeRockNum; i++) {
        if (SafeRockActive(SafeRocks[i]) != 0) {
            continue;
        }
        node = ItemGetNode(SafeRocks[i]);
        if (node == NULL) {
            continue;
        }
        GetWorldMat(node, matrix, NULL);
        distance = fqdist(matrix[12] - playerX, matrix[14] - playerZ);
        if (distance < best) {
            bestIndex = i;
            best = distance;
        }
    }
    return bestIndex;
}

/* ===== auto/text_800359F0.c ===== */

static inline void Vec3_800359F0_Add(Vec3_800359F0 *out, Vec3_800359F0 *a, Vec3_800359F0 *b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

static inline void Vec3_800359F0_Sub(Vec3_800359F0 *out, Vec3_800359F0 *a, Vec3_800359F0 *b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

static inline void Vec3_800359F0_Scale(Vec3_800359F0 *v, f64 s) {
    v->x *= s;
    v->y *= s;
    v->z *= s;
}

/* 0x800359F0 -- damage swarm enemies intersecting an active critter node. */
s32 CritterNodeEnemyCollide(Critter *c, void *damageDef)
{
    u8 unusedHigh[8];
    CritterDamageDef *dmg = (CritterDamageDef *)damageDef;
    f32 pos[3];
    u8 unusedMid[20];
    f32 out[3];
    u8 unusedLow[4];
    f32 delta[3];
    f32 bx;
    f32 by;
    f32 bz;
    f32 radius;
    f32 f26v;
    s32 count;
    s32 idx;
    Enemy *e;

    radius = dmg->amount * gCurLevel->ene_damage;
    f26v = dmg->radius;
    count = 0;
    MulVecMat3(dmg->offset, out, c->worldMoveMatrix);
    bx = c->prevpos[0] + out[0];
    by = c->prevpos[1] + out[1];
    bz = c->prevpos[2] + out[2];
    pos[0] = c->moveOrigin[0] + out[0];
    pos[1] = c->moveOrigin[1] + out[1];
    pos[2] = c->moveOrigin[2] + out[2];
    StartItemGrid(pos, f26v);
    while ((idx = NextGridItem()) >= 0) {
        s32 state;
        e = &gEnemies[idx];
        state = e->state;
        if (state != 1 && state != 6 && (state != 8 || time_stop_active == 0)) {
            continue;
        }
        if (e->type == 31) {
            continue;
        }
        if (radius > 0.0 && gGameTime < e->fxhittime[0]) {
            continue;
        }
        if (LineCylinderCollide(e->objgrp.coll_pos, e->rad + f26v,
                                e->hht + f26v, pos, pos, out, 0)) {
            delta[0] = pos[0] - bx;
            delta[1] = pos[1] - by;
            delta[2] = pos[2] - bz;
            delta[0] = (f32)(2.0 * delta[0]);
            delta[1] = (f32)(2.0 * delta[1]);
            delta[2] = (f32)(2.0 * delta[2]);
            damage_enemy(e, -1, 0, radius, out, delta, 1);
            count++;
        }
    }
    return count;
}

/* ===== auto/text_800358B0.c ===== */

void CritterWorldDamage(Critter *c, void *arg1, f32 *arg2, f32 *arg3) {
    f32 dir[3];
    s32 type;
    f32 scale;
    u32 flags;

    type = 0;
    scale = 0.0f;
    flags = WorldObjGetAllFlags(arg1);
    if (!(flags & 0xF0000)) {
        return;
    }
    if ((flags & 0x02000000) && !(flags & 0x08000000)) {
        return;
    }
    dir[0] = arg2[0] - arg3[0];
    dir[1] = 0.0f;
    dir[2] = arg2[2] - arg3[2];
    NormalVector2D(dir);
    switch ((s32)flags & 0xF0000) {
    case 0x10000:
        scale = 5.0f;
        break;
    case 0x20000:
        scale = 5.0f;
        type = 0x10;
        break;
    case 0x30000:
    case 0x40000:
    case 0x50000:
        scale = 15.0f;
        type = 0x20;
        break;
    case 0x60000:
        break;
    }
    if (scale > 0.0) {
        CritterDamage((Critter *)c, scale, -1, type, arg3, dir, 1);
    }
}

/* ===== auto/text_80035408.c ===== */









s32 CritterCollideWorld(Critter *c, f32 *delta) {
    f32 probe[3];
    f32 direction[3];
    FloorResultView_CollideWorld floorResult;
    f32 contact[3];
    u8 pad[4];
    f32 *cpos;
    f32 *from;
    f32 wallRadius;
    f32 radius;
    f64 bottom;
    f32 baseY;
    f32 floorY;
    f32 minRise;
    f32 reachLimit;
    f32 reach;
    f32 length;
    f32 difference;
    s32 i;
    u32 result;
    s32 grounded;
    WorldPolyView_CollideWorld *wallSurface;
    WorldPolyView_CollideWorld *surface;

    minRise = (f32)(-16.0 * (f64)gClockFrameStep);
    cpos = c->coll_pos;
    from = NULL;
    wallRadius = c->hdr->rad;
    radius = c->hdr->hht;
    wallSurface = NULL;
    if ((c->hdr->flags & 0x100) != 0) {
        for (i = 0; i < c->hdr->ncolnodes; i++) {
            CritterHitNode *hitNode = &c->colnodes[i];
            if (hitNode->mbnode == 0) {
                continue;
            }
            if (hitNode->damage >= hitNode->maxdamage) {
                continue;
            }
            if ((hitNode->colnode->flags & 8) == 0) {
                continue;
            }
            from = hitNode->position;
            probe[0] = from[0] + delta[0];
            probe[1] = from[1] + delta[1];
            probe[2] = from[2] + delta[2];
            wallSurface = EnemyWallCollide(hitNode->colnode->rad, from, probe, contact);
            if (wallSurface != NULL) {
                break;
            }
        }
    } else {
        probe[0] = cpos[0] + delta[0];
        probe[1] = cpos[1] + delta[1];
        probe[2] = cpos[2] + delta[2];
        from = cpos;
        wallSurface = EnemyWallCollide(wallRadius, from, probe, contact);
    }

    if (wallSurface != NULL) {
        CritterWorldDamage((Critter *)c, wallSurface, cpos, contact);
        if (((u32)wallSurface->flags & 0x38) != 0) {
            result = 0;
        } else if (SlideAlongWall(wallRadius, from, delta, contact, (f32 *)((u8 *)&gWallCollisionResult + 0x10)) < 0) {
            delta[0] = delta[2] = 0.0f;
            result = 2;
        } else {
            result = 0;
        }
    } else {
        result = 0;
    }

    direction[0] = delta[0];
    direction[1] = delta[1];
    direction[2] = delta[2];
    length = NormalVector(direction);
    reach = wallRadius + length;
    probe[0] = cpos[0] + direction[0] * reach;
    probe[1] = cpos[1] + direction[1] * reach;
    probe[2] = cpos[2] + direction[2] * reach;
    reachLimit = (f32)(2.0 * (f64)reach);
    bottom = -(f64)radius - 3.0;
    if ((surface = FloorCollide(probe, &floorResult, 0, 2, 1.0f, radius, bottom)) != NULL) {
        grounded = 1;
        CritterWorldDamage((Critter *)c, surface, cpos, floorResult.pos);
        baseY = c->worldpos[1] - c->hdr->y_offset;
        c->floorpos[0] = floorResult.pos[0];
        c->floorpos[1] = floorResult.pos[1];
        c->floorpos[2] = floorResult.pos[2];
        floorY = floorResult.pos[1];
        difference = floorY - baseY;
        if (difference < 0.0f) {
            difference = -difference;
        }
        if (difference > reachLimit) {
            grounded = 0;
        } else if ((f64)length > 0.0 && (f64)difference > 0.1 * (f64)length) {
            probe[0] = cpos[0] + delta[0];
            probe[1] = cpos[1] + delta[1];
            probe[2] = cpos[2] + delta[2];
            surface = FloorCollide(probe, &floorResult, 0, 2, 1.0f, radius, bottom);
            if (surface == NULL) {
                grounded = 0;
            } else {
                c->floorpos[0] = floorResult.pos[0];
                c->floorpos[1] = floorResult.pos[1];
                c->floorpos[2] = floorResult.pos[2];
                floorY = floorResult.pos[1];
            }
        }
        if (grounded == 0) {
            surface = FloorCollide(cpos, &floorResult, 0, 2, 1.0f, radius, bottom);
            if (surface == NULL) {
                floorY = baseY;
            } else {
                floorY = floorResult.pos[1];
                c->floorpos[0] = floorResult.pos[0];
                c->floorpos[1] = floorResult.pos[1];
                c->floorpos[2] = floorResult.pos[2];
            }
        }
        difference = floorY - baseY;
        if (difference < minRise) {
            difference = minRise;
        }
        delta[1] += difference;
    } else {
        grounded = 0;
    }
    if (grounded == 0) {
        result |= 0x10;
        delta[0] = delta[2] = 0.0f;
    }
    c->hitwall = result;
    if (surface != NULL) {
        if (surface->parent != NULL && ((u32)surface->flags & 0x1000) != 0) {
            MBNodeSetParent(c->mbnode, surface->parent);
        } else {
            MBNodeSetParent(c->mbnode, enemy_root_node);
        }
        if (c->shadow != NULL) {
            CopyMat3(&floorResult.mtx[0][0], (f32 *)c->shadow);
            c->shadow->mat[3][0] = c->worldpos[0];
            c->shadow->mat[3][1] = c->worldpos[1];
            c->shadow->mat[3][2] = c->worldpos[2];
            c->shadow->mat[3][1] = (f32)(0.1 + (f64)floorResult.pos[1]);
        }
    }
    return result;
}

/* ===== auto/text_800351B0.c ===== */

s32 CritterCollidePlayers(u8 *arg0, f32 *arg1) {
    s32 found;
    u8 *p;
    u8 *q;
    f32 *self;
    s32 i;
    s32 count;
    f32 r;
    f32 h;
    f32 rad;
    f32 h2;
    f32 d;
    f32 s;
    f32 diff[3];
    f32 pos[3];
    f32 hit[3];
    f32 unused;

    self = (f32 *)(arg0 + 0x5C);
    r = *(f32 *)(*(u8 **)(arg0 + 4) + 0x7C);
    h = *(f32 *)(*(u8 **)(arg0 + 4) + 0x78);
    pos[0] = self[0] + arg1[0];
    found = 0;
    count = 0;
    pos[1] = self[1] + arg1[1];
    pos[2] = self[2] + arg1[2];
    for (i = 0; i < 4; i++) {
        p = (u8 *)&gPlayers[i];
        if ((*(s32 *)(p + 0xE8) == 1 || *(s32 *)(p + 0xE8) == 4) && !(*(s16 *)(p + 0x964) & 0x20)) {
            rad = r + *(f32 *)(p + 0x850);
            h2 = h + *(f32 *)(p + 0x854);
            if (*(u32 *)(*(u8 **)(arg0 + 4) + 0x5C) & 0x100) {
                found = CritterMoveNodeColSub((Critter *)arg0, *(f32 *)(p + 0x850), *(f32 *)(p + 0x854), arg1, (f32 *)(p + 0x64), hit, 0);
                if (found != 0) {
                    q = arg0 + found * 0x5C;
                    diff[0] = *(f32 *)(p + 0x64) - *(f32 *)(q + 0x4D8);
                    diff[1] = *(f32 *)(p + 0x68) - *(f32 *)(q + 0x4DC);
                    diff[2] = *(f32 *)(p + 0x6C) - *(f32 *)(q + 0x4E0);
                }
            } else {
                found = LineCylinderCollide((f32 *)(p + 0x64), rad, h2, self, pos, hit, 1);
                if (found != 0) {
                    diff[0] = *(f32 *)(p + 0x64) - pos[0];
                    diff[1] = *(f32 *)(p + 0x68) - pos[1];
                    diff[2] = *(f32 *)(p + 0x6C) - pos[2];
                }
            }
            if (found != 0) {
                count++;
                d = rad - NormalVector(diff);
                s = d < 1.0 ? 1.0 : (d > 3.0 ? 3.0 : d);
                diff[0] *= s;
                diff[1] *= s;
                diff[2] *= s;
                *(f32 *)(p + 0x870) += 2.0 * diff[0];
                *(f32 *)(p + 0x874) += 2.0 * diff[1];
                *(f32 *)(p + 0x878) += 2.0 * diff[2];
            }
        }
    }
    if (found != 0) {
        arg1[2] = 0.0f;
        arg1[0] = 0.0f;
    }
    return count;
}

/* ===== auto/text_80034F60.c ===== */
/* 0x80034F60 -- stop translation against collidable item records returned by
 * the item grid. */
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits)
{
    u8 unusedHigh[12];
    f32 center[3];
    f32 out[3];
    s32 j;
    CritterHitNode *node;
    f32 new_var;
    CritterColDescriptor *desc;
    f32 result;
    f32 radius;
    f32 height;
    f32 damage;
    s32 index;
    f32 *new_var2;
    s32 type;
    f32 *cpos;
    Item *item;

    cpos = c->coll_pos;
    radius = c->hdr->rad;
    height = c->hdr->hht;
    result = -1.0f;
    center[0] = cpos[0] + delta[0];
    center[1] = cpos[1] + delta[1];
    center[2] = cpos[2] + delta[2];
    StartEnemyGrid(center, radius);
    while ((index = NextGridEnemy()) >= 0) {
        item = &sItems[index];
        type = CritterColItem(c, item);
        if (type == 0) {
            continue;
        }
        if ((c->hdr->flags & 0x100) != 0) {
            for (j = 0; j < c->hdr->ncolnodes; j++) {
                f32 *npos;
                node = &c->colnodes[j];
                if (node->mbnode == NULL) {
                    continue;
                }
                if (node->damage >= node->maxdamage) {
                    continue;
                }
                desc = node->colnode;
                if ((desc->flags & 8) == 0) {
                    continue;
                }
                npos = node->position;
                center[0] = npos[0] + delta[0];
                center[1] = npos[1] + delta[1];
                center[2] = npos[2] + delta[2];
                desc = node->colnode;
                new_var = desc->rad;
                result = ItemCollSub(
                    item, npos,
                    center, out, new_var, new_var);
                if (result >= 0.0) {
                    break;
                }
            }
        } else {
            center[0] = cpos[0] + delta[0];
            center[1] = cpos[1] + delta[1];
            center[2] = cpos[2] + delta[2];
            new_var2 = cpos;
            result = ItemCollSub(item, new_var2, center, out, radius, height);
        }
        hits = 0;
        if (result >= 0.0) {
            if (type != 2) {
                if (type == 3) {
                    damage = c->hdr->fight *
                             gCurLevel->ene_damage;
                    if (DamageItem(item, damage, 0, -1) != 0.0f) {
                        hits = 1;
                    }
                } else {
                    hits = 1;
                }
            }
        }
        if (hits) {
            delta[2] = 0.0f;
            delta[0] = 0.0f;
        }
    }
    return 0;
}
/* ==================================================================== */


/* ===== auto/text_80034CFC.c ===== */

s32 CritterCollideEnemies(u8 *arg0, f32 *arg1) {
    f32 unused[4];
    f32 hit[3];
    f32 unused2;
    f32 pos[3];
    f32 bestHit[3];
    f32 unused3[2];
    f32 bestDist;
    f32 radius;
    f32 height;
    f32 d;
    f32 r;
    f32 h;
    s32 idx;
    u8 *e;
    s32 ret;
    s32 best;
    f32 *apos;
    u8 *info;

    apos = (f32 *)(arg0 + 0x5C);
    radius = *(f32 *)(*(u8 **)(arg0 + 4) + 0x7C);
    height = *(f32 *)(*(u8 **)(arg0 + 4) + 0x78);
    bestDist = 0.0f;
    pos[0] = apos[0] + arg1[0];
    best = -1;
    pos[1] = apos[1] + arg1[1];
    pos[2] = apos[2] + arg1[2];
    StartItemGrid(pos, radius);
    while ((idx = NextGridItem()) >= 0) {
        e = (u8 *)&gEnemies[idx];
        if (*(s32 *)(e + 0xB4) != 1 && *(s32 *)(e + 0xB4) != 6) {
            if (*(s32 *)(e + 0xB4) != 8 || time_stop_active == 0) {
                continue;
            }
        }
        if (*(s32 *)(e + 0x0) == 0x1F) {
            continue;
        }
        r = radius + *(f32 *)(e + 0x238);
        h = height + *(f32 *)(e + 0x23C);
        if (*(u32 *)(*(u8 **)(arg0 + 4) + 0x5C) & 0x100) {
            ret = CritterMoveNodeColSub((Critter *)(arg0), r, h, arg1, (f32 *)(e + 0x54), hit, 1);
        } else {
            hit[0] = *(f32 *)(e + 0x54) - pos[0];
            hit[1] = *(f32 *)(e + 0x58) - pos[1];
            hit[2] = *(f32 *)(e + 0x5C) - pos[2];
            if (hit[0] * hit[0] + hit[2] * hit[2] > r * r) {
                continue;
            }
            ret = LineCylinderCollide((f32 *)(e + 0x54), r, h, apos, pos, hit, 1);
        }
        if (ret == 0) {
            continue;
        }
        d = fqdist(hit[0] - pos[0], hit[2] - pos[2]);
        if (best < 0 || d < bestDist) {
            bestDist = d;
            best = idx;
            bestHit[0] = hit[0];
            bestHit[1] = hit[1];
            bestHit[2] = hit[2];
        }
    }
    if (best >= 0) {
        info = *(u8 **)(arg0 + 4);
        if (*(s16 *)(*(u8 **)(info + 0x120) + 0x20) == 3 &&
            *(f32 *)((u8 *)&gEnemies[best] + 0x23C) <= 2.0) {
            damage_enemy(&gEnemies[best], -1, 0, *(f32 *)(info + 0xB8) * *(f32 *)((u8 *)gCurLevel + 0xBC), bestHit, NULL, 1);
            return 0;
        }
        arg1[2] = 0.0f;
        arg1[0] = 0.0f;
        return 1;
    }
    return 0;
}

