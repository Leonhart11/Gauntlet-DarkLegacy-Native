/* game/game/pmotion.c: 0x8008091c-0x80089120, merged from 24 single-function units. */
#include "common.h"

/* ===== auto/text_8008091C.c ===== */
#pragma push
/* auto/text_8008091C.c: get_player_pos from sabishii-bit's draft of get_player_pos (game/game/pmotion.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * pmotion.c -- GCN PMOTION.OBJ (player motion / collision / transporter).
 *
 * The object begins at get_player_pos immediately after PLAYER.OBJ.  The
 * boundary at 0x80089120 is the first PSFX.OBJ body; exception records also
 * change ownership there (0x80006BE8 / 0x8000AA2C).
 *
 * .text       0x8008091C..0x80089120
 * extab       0x80006B30..0x80006BE8
 * extabindex  0x8000A918..0x8000AA2C
 *
 * NonMatching TU: bodies are being filled from GC target asm + Ghidra.
 * Names anchored from the PMOTION.OBJ roster; unverified fns stay address
 * based.  Player struct: include/game/player.h (GC-verified offsets).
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
/* ---- from game/critter.h ---- */
#ifndef GAME_CRITTER_H
#define GAME_CRITTER_H

/* types.h: already included above */
/* game/atree.h: already included above */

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

/* ------------------------------------------------------------------ */
/* player records                                                      */
/* ------------------------------------------------------------------ */

extern Player gPlayers[]; /* gPlayerRecords[4], stride 0x335C */
#define gPlayerRecords gPlayers
#define PREC_STRIDE 0x335C
#define PF(p, off, T) (*(T*)((u8*)(p) + (off)))
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* Offset-only layout of Enemy fields read off an index-computed base (grid
 * scan, closest-target probes) throughout this TU (verified against
 * include/game/enemy.h's Enemy struct: type@0, objgrp.coll_pos@0x54,
 * state@0xB4, rad@0x238, hht@0x23C).  Never cast a live pointer to this type
 * -- it exists only to feed offsetof() so the raw walked/indexed base pointer
 * keeps its fused-immediate-displacement addressing (see
 * claim.law.multifield-alias-defeats-indexed-addressing / offsetof-fused-
 * immediate-counter): 3+ nearby fields are read off one index-computed base
 * in these call sites, and a typed alias measured worse in the sibling TUs
 * that hit this exact pattern. */
typedef struct PCollideEnemyLayout {
    s32 type;                /* 0x000 */
    u8  _004[0x50];
    f32 coll_pos[3];         /* 0x054 objgrp.coll_pos */
    u8  _060[0x54];
    s32 state;                /* 0x0B4 */
    u8  _0B8[0x148];
    f32 health;               /* 0x200 */
    u8  _204[0x34];
    f32 rad;                  /* 0x238 */
    f32 hht;                  /* 0x23C */
} PCollideEnemyLayout;

/* Same rationale as PCollideEnemyLayout, for the gCritterPool index-computed
 * scans in this TU (verified against include/game/critter.h's Critter
 * struct: hdr@4, pos@0x05C).  Never cast a live pointer to this type. */
typedef struct PCollideCritterLayout {
    u8   _000[4];
    void* hdr;                /* 0x004 */
    u8   _008[0x54];
    f32  pos[3];               /* 0x05C */
} PCollideCritterLayout;

/* Same rationale, for sItems index-computed scans in this TU (verified
 * against include/game/item.h's Item struct: active@0xC4, action@0xC8).
 * Never cast a live pointer to this type. */
typedef struct PCollideItemLayout {
    u8  _000[0xC4];
    s16 active;                /* 0x0C4 */
    s16 activetime;             /* 0x0C6 */
    s8  action;                  /* 0x0C8 */
} PCollideItemLayout;

/* ------------------------------------------------------------------ */
/* extern globals (.sbss/.sdata runtime state)                         */
/* ------------------------------------------------------------------ */

extern s32 gGameMode;   /* game state; see enum e_mode (MG_PLAY = in-game) */
extern f32 gClockFrameReciprocal; /* inverse frame delta */
extern s32 gFrameTicks;   /* frame delta (int) */
extern s32 level_intro_state;   /* pause/menu depth */
extern s32 show_path_cancel;   /* hit-something flag */
extern void* player_root_node; /* world root node */
extern s32 level_exit_code;
extern s32 players_must_stop;
extern s32 good_wiz_exit_now;
extern s32 gTriggerCameraState;
extern s32 gBossType;
extern s32 num_live_players;
extern s32 wave_end_state;
typedef struct PlayerActionMotionView {
    u8 pad_000[0x8F4];
    s32 heldHistory;
    s32 edgeHistory;
    u8 pad_8FC[0x5A];
    s16 actionFlags;
    s16 actionTicks;
} PlayerActionMotionView;
extern f32 gGameTime; /* gGameTime */
extern s64 gControllerButtons;
extern s32 sFlags;
extern f32 gClockFrameStep;
extern u8* gMBCurWindow;
extern s32 gBossRuneState;
extern s32 gBossActive;
extern s32 it_player;
extern u8* gPlyrData[4];
extern f32 shrink_scale;
extern s32 gInWorld12;
extern s32 num_visible_enemies;
extern s32 num_joined_players;
extern s32 gBoss398;
extern s32 good_wiz_state;
extern s32 gBossDead;
extern Effect Effects[]; /* live SFX pool, stride 0xF0 -- game/effect.h */
extern s32 gBossRuneBeamEffect;
extern s32 gBossRuneEffect;
extern s32 gSplashTex;
extern f32 gZeroVector[];

/* ------------------------------------------------------------------ */
/* extern functions                                                    */
/* ------------------------------------------------------------------ */

extern void* FloorCollide(f32* pos, void* out, s32 flag, s32 mode, f32 radius,
                          f32 dy1, f32 dy2);
extern void MBNodeSetParent(void* node, void* parent);
extern void MBTreeSetFlags(void* node, s32 flags, s32 mode);
extern void MBTreeClearFlags(void* node, s32 flags, s32 mode);
extern void DoPlayerAction(Player* p);
extern s32 OtherPlayerOnOtherMovingObject(s32 i, u8* obj);
extern s32 sumnerSpeechActive(void);
extern s32 player_collis_exit(void* p);
extern s32 msgPost(s32 code, s32 player, void* arg);
extern u32 WorldObjGetAllFlags(WorldObj* obj);
extern f32 NormalVector2D(f32* vec);
extern f32 NormalVector(f32* vec);
extern void CopyMat3(f32* src, f32* dst);
extern f32 fqdist(f32 x, f32 y);
extern f32 smallsqrt(f32 v);
extern void AudioWorldHitPlyr(void* p);
extern s32 damage_player(s32 i, f32 dmg, s32 mode, s32 flags, f32* dir);
extern f32 DamageItem(void* target, u32 flags, s32 pidx, f32 range); /* hit test -> priority */
extern void PlayerDamagedItem(Player* p, void* target, s32 exact); /* apply melee hit */
extern s32 LineCylinderCollide(f32* otherPos, f32* from, f32* to, f32* hitOut,
                               s32 flag, f32 r, f32 p3);
/* wall-collide context: PlayerWallCollide fills it; SlideAlongWall and the
 * floor probes reuse the FloorCollisionResult at +0x18 (size 0x60). */
static f32 wall_collp[3];
static f32 wall_normal[3];
static FloorCollisionResult floor_col;
static void* wall_colobj;
extern FloorCollisionResult gWallCollisionResult; /* live wall-collide result (normal @+0x10) */
extern s32 col_tri_idx;   /* per-cell wall-touch counter index */
/* gWorldInfo: WorldInfo (cell touch buffer @+0x5C) -- game/worldinfo.h */
extern void* PlayerWallCollide(f32* from, f32* to, void* ctx, f32 range);
extern void SlideAlongWall(f32* from, f32* dpos, void* ctx, f32* nrm, f32 range);
/* gCritterPool (stride 0xAE0) / gEnemies (stride 0x394): game/critter.h,
 * game/enemy.h.  Strides stay bare literals per
 * claim.law.sizeof-defeats-loop-stride-induction. */
extern s32 damage_enemy(void* enemy, f32 dmg, s32 pidx, s32 type, f32* pos,
                        f32* dir, s32 flag);
extern s32 CritterDamage(void* critter, f32 dmg, s32 pidx, u32 flags, f32* pos,
                       f32* dir, s32 mode);
extern s32 CritterNoHit(void* critter, s32 slot);
extern void PlayerDamagedEnemy(Player* p, void* enemy, s32 state, s32 hit, s32 a5);
extern void CritterSetFxHitTime(f32 priority, void* critter, s32 slot);
extern s32 gWhiteTex; /* skin-fx texture id */
extern f32 atan2(f32 y, f32 x);
extern void AddPlayerHitCol(void* pos, u32 flags, s32 a3);
extern void SetSkinFX(void* node, s32 tex, s32 a3, s32 a4, f32 dur);
extern void StartEnemyGrid(f32* pos, f32 range);
extern s32 NextGridEnemy(void);
extern void StartItemGrid(f32* position, f32 radius);
extern s32 NextGridItem(void);
extern s32 FastWallCollide(f32* from, f32* to, f32* normal, s32 mode);
extern void CritterCollideStart(f32 *pt, f32 rad, Critter *skip);
extern void* CritterMoveNodeCol(f32 radius, f32 zero, f32* from, f32* to,
                                f32* hit, s32 ignore, s32 mode);
extern s32 time_stop_active;
extern f32 ItemCollSub(void* item, f32* from, f32* pos, f32* hit, f32 range, f32 p2);
extern s32 PlayerItemCollision(Player* p, void* item);
/* sItems: Item* pool base (stride 0xF0) -- game/item.h */
extern void MBTreeSetAlpha(void* node, s32 alpha, s32 mode);
extern void* player_collis_trans(Player* p);
extern s32 PointVisible(f32 y, f32* pos);
extern void AudioTransport(f32* pos);
extern s32 combo_player(Player* p, f32 range, f32 minDot);
extern FloorCollisionResult gFloorCollisionResult; /* 0x8023CAE0 */
extern f32 gWorldFloorMinY;
extern s32 gBossCamActive;
extern s32 camreset_mode;
extern s32 cam_screen_min_y;
extern s32 cam_screen_max_y;
extern s32 cam_screen_max_x;
extern s32 cam_screen_min_x;
extern f32 FloorPos(f32* position, s32 mode, f32 fallback, f32 radius);
extern void UpdateObjOffsets(f32* dst, f32* src1, f32* src2);
extern void get_actual_screen_pos(s32 camera, f32* x, f32* y, f32* position);
extern void* ItemCollide(f32* from, f32* to, f32* out, s32 all, f32 radius);
extern u8* gBossObj;
extern s32 optionsAudioAndPrefs30[];
extern f32 closest_enemy(f32 a, f32 b, f32* pos, f32* dir, f32* out, s32* id,
                         s32 range);
extern f32 closest_generator(f32* pos, f32* dir, f32* hit, u8** obj, f32 a, f32 b);
extern void FatalError(const char* msg, s32 code);
extern s32 PlayerCollidePlayers(Player* p, f32* from, f32* to, f32* hit,
                                s32 stopFirst, f32 range, f32 height);
extern s32 gCurWorldIdx;
extern u8* gStartTransmitter;
static f32 startxz[4][2] = {
    { 2.0f, 0.0f }, { -1.0f, 0.0f }, { 3.0f, 2.0f }, { -2.0f, 2.0f },
};
/* per-player spawn spread around a partner */
static f32 new_offset_start[4][2] = {
    { 0.0f, 0.0f }, { 0.0f, 2.0f }, { -2.0f, 2.0f }, { -2.0f, 0.0f },
};
/* ring of probe directions around a partner */
static f32 new_offset[16][2] = {
    { -2.0f, -2.0f }, { -2.0f, 0.0f }, { -2.0f, 2.0f }, { 0.0f, -2.0f },
    { 0.0f, 2.0f },   { 2.0f, -2.0f }, { 2.0f, 0.0f },  { 2.0f, 2.0f },
    { -2.0f, -1.0f }, { -2.0f, 1.0f }, { -1.0f, -2.0f }, { -1.0f, 2.0f },
    { 1.0f, -2.0f },  { 1.0f, 2.0f },  { 2.0f, -1.0f }, { 2.0f, 1.0f },
};
extern f32 gDefaultPlayerPosition[];
extern f32 sPlayerStartPositions[];
extern f32 gPlayerStartYaw;
extern u8 gIdentityMatrix[];
extern void YawMat3(f32* mat, f32 yaw);
extern void CopyMat4(f32* src, f32* dst);
extern s32 RandInt(s32 limit);
extern void GetObjWorldMat(f32* mat, f32* fwd, f32* anchor);
extern void UpdatePlayerWorldMat(Player* p, s32 a2);
extern void ErrorPrintf(const char* fmt, ...);
extern f32 sin(f32 angle);
extern f32 cos(f32 angle);
WorldObj* last_floor_obj; /* last floor WorldObj hit (read by newcam.c) */
f32 last_floor_y;       /* its floor height */

extern s32 CheckMat4(f32* mat);
extern s32 GetPlayerDMotion(Player* p, f32 angle);
extern s32 PlayerCollideEnemies(Player* p, f32* from, f32* pos, f32* out,
                                s32 a5, u8** out2, f32 range, f32 height);
extern int PlayerMotion_ClipDpos(Player* p, s32 unused, f32* dpos, f32* from,
                              f32* to);
extern void PlayerMotion_FloorFX(Player* p, WorldObj* obj, f32* v1, f32* v2);
extern s32 PlayerCollideFloor(Player* p, f32* pos, f32* dpos, s32 mode, f32 rad,
                              f32 height);
extern int PlayerNewFloor(FloorCollisionResult* m, Player* p, f32* dpos);
extern s32 PlayerCollideWalls(f32 range, Player* p, f32* pos, f32* dpos);
extern void PlayerMotion_HitTarget(Player* p, void* target, f32 range, s32 arg);
extern s32 PlayerMotion_DamageTarget(Player* p, s32 targetId, s32 a3, f32* pos,
                                     s32 a5, f32 dmg, f32 priority);
extern void DoExit(Player* p);
extern s32 CameraLimitPlayerDpos(s32 player, f32* dpos, s32 arg);
extern void PlyrSfxDoDamage(u8* p, s32 idx, f32 t0, f32 t1, u8* other, f32* offset);
extern void AudioItSwap(s32 pos);
extern s32 PlayerKnockback(Player* p, f32* out, f32 angle);
extern f32 PlayerGetTarget(Player* p, f32* pos, f32* dir, f32* out,
                           int* outId, u8** outObj);
extern s32 StartFXNoLoop(s32 type, f32* pos);
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern s32 GetWorldMat(void* node, f32* matrix, f32* offset);
extern void AudioPlayEvt101IfIdle(s32 pos);
extern void AudioPlayerHalo(s32 player);
extern void AudioTurboDefense(s32 player);
extern void PlayerMotion_FindClosestPlayer(Player* p, f32* direction,
                                            s32 flags, f32 damage);
extern s32 StartFXSub(s32 type, f32* position, u32 flagsA, u32 flagsB,
                      f32 time);
extern s32 DeleteEffect(s32 effect, s32 mode);
extern s32 StartComboFX(f32* position, s32 type, s32 color);
extern void AudioLegendItem(s32 mode, f32* position);
extern void SfxSetParent(s32 effect, void* parent);
extern void MBTreeSetAmbientAdd(void* node, s32 value, s32 recurse);
extern void MBTreeSetAltTex(void* node, s32 index, s32 texture, s32 recurse);
extern s32 MBOX_FindTexture(const char* name, void** result);
extern void SfxSetMorph(s32 effect, s32 morph1, s32 morph2, f32 time);
extern void MBTreeSetColor(void* node, u32 color, s32 recurse);
extern void SfxSetPhysics(s32 effect, f32* velocity, f32* pyrVelocity,
                        f32 weight, f32 radius);
extern void SfxSetHitTarget(s32 effect, void* target, f32 speed);
extern void SfxSetDamage(f32 damage, f32 radius, f32 delay, s32 effect,
                         s32 type, s32 owner);
extern void* MBNewPsysDefault(f32* matrix, void* parent, s32 flags,
                              s32 arena);
extern void MBPsysSetEVolume(void* psys, f32 base, f32 range);
extern void MBPsysSetPParm(void* psys, s32 parameter, f32 a, f32 b, f32 c,
                           f32 d);
extern void MBPsysSetPTex(void* psys, s32 texture);
extern void MBPsysSetERate4(void* psys, f32 a, f32 b, f32 c, f32 d);
extern void MBPsysSetETime(void* psys, f32 duration, f32 repeat);
extern void MBPsysSetPSpeed(void* psys, f32 speed);
extern void CreateYPRMatrix(f32* matrix, f32* angles);
extern s32 player_get_powerup_state(void* p, s32 type, u32 mask, f32 amount);
extern void ShakeCamera(s32 type, s32 count, s32 delay, f32 radius,
                        s32 priority);
extern void AudioThunderHammer(s32 player);
extern void AudioHorn(s32 player);
extern void AudioMask(s32 player);
extern void AudioPlayerBreath(s32 player);
extern void AudioPlayerTurbo(s32 player, s32 a2, s32 a3);
extern s32 MBOX_ReallyFindObject(const char* name, s32 first, s32 last,
                                 s32 exact);
extern s32* AtreeFindMbidxNode(void* tree, s32 mbidx);
extern void MulVecMat4(f32* vector, f32* out, f32* matrix);
extern void CalcTargetDir(f32* velocity, f32 targetScale, f32 speed,
                          f32 gravity, f32 lift);
extern void StartFamiliarFireBall(s32 effect, s32 player, f32* position, f32* velocity,
                        f32 scale, f32 speed, f32 arg);
extern s32 PlayerStartMissile(u8* player, f32* direction, u32 flags, s32 mode,
                              f32 speed, f32 scale);
extern void AudioGauntletL(s32 player);
extern void AudioGauntletR(s32 player);
extern void AudioPlayerEatSFX(s32 player);
extern s32 StartMagicPlayerFX(f32* position);
extern void start_magic(s32 player, f32* position, u32 flags, s32 mode,
                        f32 scale);
extern f32 ModifyPlayerDpos(Player* p, f32* from, f32* dpos, f32 distance, f32 scale, u32 flags, s32 targetId, u32 target);
extern void ReflectVector2D(const f32* vector, const f32* normal, f32* out);
extern f64 SlowNormalVector(f32* vector);
extern void PlayerSetGrabbed(Player* player, void* parent, f32* position);
extern void PlayerUnsetGrabbed(Player* player, s32 restore);
extern void AudioWalk(s32 player, s32 variant, s32 kind);




static inline f32 fabsf_param(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 PlayerKnockbackFabs(f32 x) {
    f32 slots[4];

    slots[3] = x;
    *(u32*)&slots[3] &= 0x7FFFFFFF;
    return slots[3];
}

/* ================================================================== */

#define STUB(address, name) void name(void) {}

/* get_player_pos spawn view: kills the PF() address-CSE on the rotation
 * triple and the floor-object word (L7 -- struct-displacement view). */
typedef struct PSpawnView {
    u8  _000[0xC4];
    f32 rot[3];          /* 0xC4 euler rotation */
    u8  _0D0[0x7E4];
    f32 floor_y;         /* 0x8B4 last floor height */
    u8  _8B8[8];
    u32 floor_flags;     /* 0x8C0 */
    u32 floor_obj;       /* 0x8C4 */
    u8  _8C8[0x38];
    u32 act_bits;        /* 0x900 melee/effect pending bits */
} PSpawnView;
#define SV(p) ((PSpawnView*)(p))

/* 0x8008091C - compute the spawn position for player `playerIdx`: gate on the
 * music state, then (in attract/0x400C modes) first try to drop next to an
 * already-placed earlier player using the per-player spread pair; otherwise
 * rotate through the other players from a random start and try the 16-slot
 * direction ring around each candidate's collision position.  On total
 * failure fall back to the level's default start (ring-searched, then the
 * fixed start positions).  `mode` 1 forces the default-start fallback; mode 2
 * accepts a failed partner probe anyway. */
s32 try_location(u8* motion, Player* p, f32* position, f32* resultPosition,
                 s32* resultItem, s32 findFloor);
void get_player_pos(s32 playerIdx, s32 mode) {
    f32 pos2[3];
    f32 pos[3];
    f32 resultPos[3];
    u8 unused_74[12];
    f32 mat[16];
    s32 resultItem = -1;
    u8 unused_8[8];
    s32 i;
    s32 n;
    Player* p;
    s32 partner = -1;
    s32 found = -1;
    Player* other;
    PSpawnView* sv;
    PSpawnView* osv;
    f32 sx;
    f32 sz;
    f32 s;
    f32 c;
    f32 ang;
    f32 y;
    f64 halfR;
    s32 ok;
    s32 rand4;
    s32 k;
    Player* players;

    if (gCurWorldIdx < 0) {
        return;
    }
    p = &gPlayers[playerIdx];
    sv = SV(p);
    sv->floor_obj = 0;
    if (p->state != 1 && p->state != 4) {
        return;
    }
    GetObjWorldMat(p->mat, p->anchor_fwd, p->anchor_pos);
    rand4 = RandInt(4);

    if (gGameMode == MG_ROUND_START || level_intro_state != 0) {
        for (i = 0; i < 4; i++) {
            if (i >= playerIdx) {
                break;
            }
            other = &gPlayers[i];
            if (other->state == 1 || other->state == 4) {
                if ((other->hud_flags & 0x20) == 0) {
                    break;
                }
            }
        }
        if (mode == 1) {
            found = -2;
        }
        if (i != playerIdx && i < 4) {
            f32 r;
            Player* o = &gPlayers[i];
            o->floor_base = o->pos[1];
            CopyMat4(o->mat, p->mat);
            SV(p)->rot[0] = SV(o)->rot[0];
            SV(p)->rot[1] = SV(o)->rot[1];
            SV(p)->rot[2] = SV(o)->rot[2];
            r = 0.5 + o->col_radius;
            pos[0] = o->effectpos[0];
            pos[1] = o->effectpos[1];
            pos[2] = o->effectpos[2];
            sx = r * (new_offset_start[playerIdx][0] - new_offset_start[i][0]);
            sz = r * (new_offset_start[playerIdx][1] - new_offset_start[i][1]);
            ang = gStartTransmitter != NULL ? *(f32*)(gStartTransmitter + 24) : 0.0;
            s = sin(ang);
            c = cos(ang);
            pos[0] += sx * c + sz * s;
            c = cos(ang);
            s = sin(ang);
            pos[2] += -sx * s + sz * c;
            if (try_location((u8*)o, p, pos, resultPos, &resultItem, 1) != 0) {
                found = i;
            } else if (mode == 2) {
                CopyMat4(o->mat, p->mat);
                found = i;
            }
        }
    }

    if (found == -1) {
        players = gPlayers;
        for (n = 0; n < 4; n++) {
            i = (rand4 + n) % 4;
            if (i == playerIdx) {
                continue;
            }
            other = &players[i];
            osv = SV(other);
            if (other->state != 1 && other->state != 4 && other->state != 8) {
                continue;
            }
            if (other->node == NULL) {
                continue;
            }
            partner = i;
            if ((other->hud_flags & 0x20) != 0) {
                pos2[0] = other->saved_pos[0];
                pos2[1] = other->saved_pos[1];
                pos2[2] = other->saved_pos[2];
            } else {
                pos2[0] = other->pos[0];
                pos2[1] = other->pos[1];
                pos2[2] = other->pos[2];
            }
            osv->floor_obj = (u32)FloorCollide(pos2, &floor_col, 1, 1,
                0.5f, 4.0f, (-10.0f));
            SV(other)->floor_flags = (floor_col.obj != NULL)
                                         ? floor_col.obj->flags
                                         : 0;
            other->floor_base = floor_col.mtx[3][1];
            CopyMat3(other->mat, p->mat);
            p->pos[0] = pos2[0];
            p->pos[1] = pos2[1];
            p->pos[2] = pos2[2];
            SV(p)->rot[0] = SV(other)->rot[0];
            SV(p)->rot[1] = SV(other)->rot[1];
            SV(p)->rot[2] = SV(other)->rot[2];
            c = 0.5 + other->col_radius;
            k = 0;
            do {
                pos[0] = other->effectpos[0];
                pos[1] = other->effectpos[1];
                pos[2] = other->effectpos[2];
                pos[0] += c * new_offset[k][0];
                pos[2] += c * new_offset[k][1];
                if (try_location((u8*)other, p, pos, resultPos, &resultItem, 1) != 0) {
                    found = i;
                    break;
                }
                k++;
            } while (k < 16);
            if (found >= 0) {
                MBNodeSetParent(p->node, *(void**)(other->node + 0x74));
                sv->floor_obj = osv->floor_obj;
                break;
            }
        }
    }

    if (found < 0) {
        if (partner >= 0) {
            other = &gPlayers[partner];
            osv = SV(other);
            CopyMat4(other->mat, p->mat);
            SV(p)->rot[0] = SV(other)->rot[0];
            SV(p)->rot[1] = SV(other)->rot[1];
            SV(p)->rot[2] = SV(other)->rot[2];
            if (resultItem >= 0) {
                p->pos[0] = resultPos[0];
                p->pos[1] = resultPos[1];
                p->pos[2] = resultPos[2];
                if (resultItem >= 0x10000) {
                    CritterDamage((u8*)gCritterPool + (resultItem & 0xFFFF) * 2784,
                                  99999.0f, -2, 0, NULL, NULL, 1);
                } else {
                    damage_enemy((u8*)gEnemies + resultItem * 916,
                                 9999.0f, -2, 0, NULL, NULL, 1);
                }
            } else {
                p->floor_base = FloorPos(p->pos, 1, p->pos[1], 0.5f);
                p->pos[1] = p->floor_base;
                MBNodeSetParent(p->node, *(void**)(other->node + 0x74));
                sv->floor_obj = osv->floor_obj;
                ErrorPrintf("Can't find start near other player");
            }
        } else {
            f32 r;
            CopyMat4((f32*)gIdentityMatrix, mat);
            ang = gPlayerStartYaw;
            YawMat3(mat, ang);
            r = 0.5 + p->col_radius;
            pos[0] = gDefaultPlayerPosition[0];
            pos[1] = gDefaultPlayerPosition[1];
            pos[2] = gDefaultPlayerPosition[2];
            halfR = 0.5 * r;
            y = FloorPos(pos, 1, gWorldFloorMinY, halfR);
            if (gFloorCollisionResult.obj == NULL) {
                ok = 0;
            } else {
                f32 d = y - pos[1];
                *(u32*)&d &= 0x7FFFFFFF;
                if (d > 3.0) {
                    ok = 0;
                } else {
                    pos[1] = y;
                    ok = 1;
                }
            }
            i = 0;
            do {
                f32 d;
                u8 unused_i[16];
                if (ok != 0) {
                    break;
                }
                pos[0] = gDefaultPlayerPosition[0];
                pos[1] = gDefaultPlayerPosition[1];
                pos[2] = gDefaultPlayerPosition[2];
                pos[0] += r * new_offset[i][0];
                pos[2] += r * new_offset[i][1];
                y = FloorPos(pos, 1, gWorldFloorMinY, halfR);
                if (gFloorCollisionResult.obj == NULL) {
                    ok = 0;
                } else {
                    d = y - pos[1];
                    *(u32*)&d &= 0x7FFFFFFF;
                    if (d > 3.0) {
                        ok = 0;
                    } else {
                        pos[1] = y;
                        ok = 1;
                    }
                }
                i++;
            } while (i < 16);
            if (ok == 0) {
                pos[0] = sPlayerStartPositions[0];
                pos[1] = sPlayerStartPositions[1];
                pos[2] = sPlayerStartPositions[2];
            }
            mat[12] = pos[0];
            mat[13] = pos[1];
            mat[14] = pos[2];
            y = FloorPos(&mat[12], 1, pos[1], 0.5f);
            mat[13] = y;
            p->floor_base = y;
            CopyMat4(mat, p->mat);
            SV(p)->rot[0] = 0.0f;
            SV(p)->rot[1] = gPlayerStartYaw;
            SV(p)->rot[2] = 0.0f;
        }
    } else {
        if (gGameMode == MG_ROUND_START) {
            CopyMat4((f32*)gIdentityMatrix, mat);
            ang = gPlayerStartYaw;
            YawMat3(mat, ang);
            CopyMat3(mat, p->mat);
            SV(p)->rot[0] = 0.0f;
            SV(p)->rot[1] = gPlayerStartYaw;
            SV(p)->rot[2] = 0.0f;
        }
    }

    p->pmotion = 0;
    UpdatePlayerWorldMat(p, 0);
}
s32 PlayerCollideItems(Player* p, f32* from, f32* to, f32* hit, f32 range,
                       f32 height);



/*
 * PlayerMotion  0x80081504  (0x4A9C bytes -- the giant per-frame driver).
 *
 * Portable reconstruction from the complete target control flow.
 *
 * The master player-motion routine, called once per active player per frame
 * from do_players().  It reads the pad-derived desired velocity, resolves it
 * against the world, and commits the new transform.  Orchestrates (in rough
 * order): GetWorldMat/MulVecMat4 to build the motion frame; ModifyPlayerDpos
 * to shape the raw dpos (slope/gravity); FastWallCollide + PlayerMotion_ClipDpos
 * for wall sliding; PlayerNewFloor/PlayerCollideFloor for floor snap + moving
 * platforms (PlayerSetGrabbed/PlayerUnsetGrabbed reparenting); the collision
 * sweeps PlayerCollideEnemies / PlayerCollidePlayers / PlayerCollideItems;
 * PlayerGetTarget + PlayerMotion_HitTarget / _DamageTarget / _FindClosestPlayer
 * for melee/attack resolution (SfxSetHitTarget/SfxSetDamage/SfxSetMorph,
 * CritterDamage); DoTransporter / DoExit for level portals; PlayerKnockback
 * and ShakeCamera / CameraLimitPlayerDpos for hit reactions; the MBPsys
 * and MBTree calls for footstep/trail particle + tint effects; and finally
 * DoPlayerAction (via PlayerMotion_SetAnimState) to advance the anim state.
 * ReflectVector2D/NormalVector(2D) do the vector math; AudioPlayEvt101IfIdle
 * handles idle SFX.  Jump/switch tables live in this TU .data section.
 */


static inline s32 PlayerMotion_SfxIndex(Player* p) {
    Player* other = p->grab_partner;
    s32 sfx;

    if (other != NULL) {
        sfx = *(s16*)(gPlyrData[other->index] + 0x20);
    } else {
        sfx = -1;
    }
    return sfx;
}






static inline void PlayerMotion_FloorFXDamage(Player* p, u32 flags, f32* dv)
{
    switch (((flags >> 16) & 0xF) << 16) {
    case 0x10000:
    case 0x60000:
    default:
        p->floor_fx_time = 1.0 + gGameTime;
        damage_player(p->index, 5.0f, 1, 0, NULL);
        break;
    case 0x20000:
        damage_player(p->index, 10.0f, 1, 16, dv);
        p->floor_fx_time = 1.0 + gGameTime;
        break;
    case 0x30000:
    case 0x40000:
    case 0x50000:
        p->floor_fx_time = 1.0 + gGameTime;
        damage_player(p->index, 15.0f, 1, 32, dv);
        AudioWorldHitPlyr((u8*)p + 0x64);
        break;
    }
}


/* 0x80086470 - advance the player's queued knockback: dispatch on the hit-type
 * flag bits to a reaction code + velocity impulse, retarget the facing angle
 * for the strong reactions, spawn the skin FX, then clear the queue.  Returns
 * the reaction code the motion driver acts on. */
#pragma opt_propagation off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_propagation reset


typedef struct EnemyDamageView {
    u8 _000[0x2B8];
    f32 hitCooldown[4];
} EnemyDamageView;


/* 0x80086C78 - pick p's current melee target: start from the incoming
 * *outId/*outObj, validate/replace it through the critter/enemy/boss
 * eligibility probes (range + facing dot), run the closest_enemy /
 * CritterLineCollide / closest_generator sweeps, then the versus-mode player scan.
 * If nothing survived, fall back to the lunge-direction vector.  Returns the
 * winning distance (limit when no target).  The `flag` local is 0 on every
 * retail path; the boss-id block under it is dead but shipped. */
#pragma opt_lifetimes off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_lifetimes reset
/* NOTE: correct body; not yet byte-exact (far-field PF address-CSE parks an
 * extra nonvolatile -- needs a 0x93C..0x94C struct overlay; light-touch cap). */
typedef struct {
    u8  _pad[0x93C];
    s32 counter; /* 0x93C */
    s32 timer;   /* 0x940 */
} TransView;








extern FloorCollisionResult gFloorCollisionInfo;









#undef STUB
#pragma pop

/* ===== auto/text_80081104.c ===== */
#pragma push
#pragma exceptions on

static inline f32 fabsf_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

#pragma optimize_for_size on
s32 try_location(u8 *a, Player *b, f32 *pos, f32 *out, s32 *outRes, s32 flag) {
    f32 x;
    f32 y;
    f32 dy;
    f32 d;
    f32 from[3];
    f32 tmp[3];
    WorldObj *obj;
    s32 res;
    f32 radius;
    f32 height;
    s32 mask;

    mask = *(u32 *)(a + 0x8C0) & 0x38;
    radius = b->col_radius;
    height = b->col_height;
    from[0] = *(f32 *)(a + 0x64);
    from[1] = *(f32 *)(a + 0x68);
    from[2] = *(f32 *)(a + 0x6C);
    if (flag) {
        y = FloorPos(pos, 1, gWorldFloorMinY, 0.5 * radius);
        if (gFloorCollisionResult.obj == NULL) {
            return 0;
        }
        obj = *(WorldObj **)(a + 0x8C4);
        if (obj != NULL && (obj->flags & 0x1000) && obj != gFloorCollisionResult.obj) {
            return 0;
        }
        dy = y - *(f32 *)(a + 0x8B4);
        d = fabsf_inline(dy);
        if (d > 6.0 || (d > 3.0 && mask == 0)) {
            return 0;
        }
        pos[1] = y;
    } else {
        pos[1] = *(f32 *)(a + 0x8B4);
    }
    b->pos[0] = pos[0];
    b->pos[1] = pos[1];
    b->pos[2] = pos[2];
    UpdateObjOffsets(b->mat, b->anchor_fwd, b->anchor_pos);
    if (gGameMode != 0x400C && camreset_mode == 0 && gBossCamActive == 0) {
        get_actual_screen_pos(0, &x, &y, b->col_pos);
        if (x < (f32)(cam_screen_min_x + 0x1E) || x > (f32)(cam_screen_max_x - 0x1E) ||
            y > (f32)(cam_screen_max_y - 0x14) || y < (f32)(cam_screen_min_y + 0x28)) {
            return 0;
        }
    }
    pos[1] += b->anchor_fwd[1];
    if (PlayerWallCollide(from, pos, NULL, 1.0f) != NULL) {
        return 0;
    }
    if (PlayerCollidePlayers(b, pos, pos, tmp, 1, radius, height) >= 0) {
        return 0;
    }
    b->collision_item = ItemCollide(from, pos, NULL, 0, radius);
    if (b->collision_item != NULL && PlayerItemCollision(b, b->collision_item) != 0) {
        return 0;
    }
    res = PlayerCollideItems(b, pos, pos, tmp, radius, height);
    if (res >= 0) {
        out[0] = pos[0];
        out[1] = pos[1];
        out[2] = pos[2];
        *outRes = res;
        return 0;
    }
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80081434.c ===== */
#pragma push
#pragma exceptions on
static inline void *fn_80081434_get74(Player *obj) {
    void *p = obj->node;
    return p;
}

static inline void *fn_80081434_get6C8(Player *obj) {
    void *p = obj->shadow;
    return p;
}

static inline void fn_80081434_on(Player *obj, s32 a, s32 b) {
    void *p;
    MBTreeClearFlags(fn_80081434_get74(obj), a, b);
    p = fn_80081434_get6C8(obj);
    if (p != NULL) {
        MBTreeClearFlags(p, a, b);
    }
}

static inline void fn_80081434_off(Player *obj, s32 a, s32 b) {
    void *p;
    MBTreeSetFlags(fn_80081434_get74(obj), a, b);
    p = fn_80081434_get6C8(obj);
    if (p != NULL) {
        MBTreeSetFlags(p, a, b);
    }
}

void PlayerMotion_SetAnimState(Player *obj) {
    if (level_intro_state >= 2) {
        fn_80081434_on(obj, 2, 0);
        if (obj->action == 0x7C) {
            obj->hud_flags |= 0x1000;
        }
        if (!(obj->hud_flags & 0x1000)) {
            obj->daction = 0x7C;
        } else {
            obj->daction = 0;
        }
    } else {
        obj->daction = 0;
        fn_80081434_off(obj, 2, 0);
    }
    DoPlayerAction(obj);
}
#pragma pop

/* ===== auto/text_80081504.c ===== */
#pragma push
/* auto/text_80081504.c: PlayerMotion from sabishii-bit's draft of PlayerMotion (game/game/pmotion.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * pmotion.c -- GCN PMOTION.OBJ (player motion / collision / transporter).
 *
 * The object begins at get_player_pos immediately after PLAYER.OBJ.  The
 * boundary at 0x80089120 is the first PSFX.OBJ body; exception records also
 * change ownership there (0x80006BE8 / 0x8000AA2C).
 *
 * .text       0x8008091C..0x80089120
 * extab       0x80006B30..0x80006BE8
 * extabindex  0x8000A918..0x8000AA2C
 *
 * NonMatching TU: bodies are being filled from GC target asm + Ghidra.
 * Names anchored from the PMOTION.OBJ roster; unverified fns stay address
 * based.  Player struct: include/game/player.h (GC-verified offsets).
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
/* ---- from game/options.h ---- */
#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H



#endif

/* ---- end game/options.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H



#endif

/* ---- end game/controls.h ---- */
/* ---- from game/gamemode.h ---- */
#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H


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
/* ---- from game/player.h ---- */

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

struct mbnode;                        /* sizeof == 0x3C                          */

#ifdef __MWERKS__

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
struct worldobj;       /* size 0x48                                   */

#endif /* GAME_WORLDCOL_H */

/* ---- end game/worldcol.h ---- */
/* ---- from game/critter.h ---- */
#ifndef GAME_CRITTER_H
#define GAME_CRITTER_H

/* types.h: already included above */
/* game/atree.h: already included above */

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
struct CritterHeader;                    /* size 0xAE0 (2784) */

/* -- module globals (GC GUNE5D) -- */
extern struct CritterHeader *gCritterHeaders[9][6]; /* 0x8024C004 hdr table    */

/* Score one critter, or select the nearest eligible root/child target. */

#endif /* GAME_CRITTER_H */

/* ---- end game/critter.h ---- */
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
struct PolyHeader;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */
/* ---- from game/enemy.h ---- */
#ifndef GAME_ENEMY_H
#define GAME_ENEMY_H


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
/* OBJGRP_80081504: was a per-function partial view of OBJGRP */
#endif
                    /* size 0x18 */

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
struct worldobj; /* 0x6C */

/* An OBJGRP is the transform / node handle shared by every placed object.   */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef OBJGRP {
    /* 0x00 */ f32 worldmat[4][4];
    /* 0x40 */ f32 attn_pos[4];
    /* 0x50 */ f32 coll_pos[4];
    /* 0x60 */ struct mbnode* node;
    /* 0x64 */ s32 flags;
} OBJGRP; /* 0x68 */
#endif
 /* 0x14 */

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
#define sItemFile0Buf sGoodWizObj
/* NB: the "weapons"/"powerups" resource names are string literals in
 * LoadWeapons/LoadPowerups (-str readonly: <=8 bytes -> .sdata2/r2). */

/* ---- items.c public API ------------------------------------------------- */

#endif /* GAME_ITEM_H */

/* ---- end game/item.h ---- */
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
struct WORLDPSYS; /* size 0xA4 */


#endif /* GAME_WORLDINFO_H */

/* ---- end game/worldinfo.h ---- */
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

/* ------------------------------------------------------------------ */
/* player records                                                      */
/* ------------------------------------------------------------------ */

#define gPlayerRecords gPlayers
#define PREC_STRIDE 0x335C
#define PF(p, off, T) (*(T*)((u8*)(p) + (off)))
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif


/* ------------------------------------------------------------------ */
/* extern globals (.sbss/.sdata runtime state)                         */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* extern functions                                                    */
/* ------------------------------------------------------------------ */

/* gWorldInfo: WorldInfo (cell touch buffer @+0x5C) -- game/worldinfo.h */
/* gCritterPool (stride 0xAE0) / gEnemies (stride 0x394): game/critter.h,
 * game/enemy.h.  Strides stay bare literals per
 * claim.law.sizeof-defeats-loop-stride-induction. */
/* sItems: Item* pool base (stride 0xF0) -- game/item.h */



/* float magnitude via sign-bit clear (matches the inline fabs codegen). */
static inline f32 fabsf_(f32 x) {
    *(u32*)&x &= 0x7FFFFFFF;
    return x;
}

/* ================================================================== */

#define STUB(address, name) void name(void) {}

#define SV(p) ((PSpawnView*)(p))

/* 0x8008091C - compute the spawn position for player `playerIdx`: gate on the
 * music state, then (in attract/0x400C modes) first try to drop next to an
 * already-placed earlier player using the per-player spread pair; otherwise
 * rotate through the other players from a random start and try the 16-slot
 * direction ring around each candidate's collision position.  On total
 * failure fall back to the level's default start (ring-searched, then the
 * fixed start positions).  `mode` 1 forces the default-start fallback; mode 2
 * accepts a failed partner probe anyway. */




/*
 * PlayerMotion  0x80081504  (0x4A9C bytes -- the giant per-frame driver).
 *
 * Portable reconstruction from the complete target control flow.
 *
 * The master player-motion routine, called once per active player per frame
 * from do_players().  It reads the pad-derived desired velocity, resolves it
 * against the world, and commits the new transform.  Orchestrates (in rough
 * order): GetWorldMat/MulVecMat4 to build the motion frame; ModifyPlayerDpos
 * to shape the raw dpos (slope/gravity); FastWallCollide + PlayerMotion_ClipDpos
 * for wall sliding; PlayerNewFloor/PlayerCollideFloor for floor snap + moving
 * platforms (PlayerSetGrabbed/PlayerUnsetGrabbed reparenting); the collision
 * sweeps PlayerCollideEnemies / PlayerCollidePlayers / PlayerCollideItems;
 * PlayerGetTarget + PlayerMotion_HitTarget / _DamageTarget / _FindClosestPlayer
 * for melee/attack resolution (SfxSetHitTarget/SfxSetDamage/SfxSetMorph,
 * CritterDamage); DoTransporter / DoExit for level portals; PlayerKnockback
 * and ShakeCamera / CameraLimitPlayerDpos for hit reactions; the MBPsys
 * and MBTree calls for footstep/trail particle + tint effects; and finally
 * DoPlayerAction (via PlayerMotion_SetAnimState) to advance the anim state.
 * ReflectVector2D/NormalVector(2D) do the vector math; AudioPlayEvt101IfIdle
 * handles idle SFX.  Jump/switch tables live in this TU .data section.
 */
static inline f32 PlayerMotion_WrapAngle(f32 angle) {
    return (f32)((angle > 3.141592654)  ? angle - 6.283185308
                 : (angle <= (-3.141592654)) ? 6.283185308 + angle
                                           : angle);
}

static inline s32 PlayerMotion_FpClassify(f32 value) {
    const s32 expMask = 0x7F800000;
    const s32 mantissaMask = 0x007FFFFF;

    switch ((*(s32*)&value) & expMask) {
    case 0x7F800000:
        if (((*(s32*)&value) & mantissaMask) != 0) {
            return 1;
        } else {
            return 2;
        }
    case 0:
        if (((*(s32*)&value) & mantissaMask) != 0) {
            return 5;
        } else {
            return 3;
        }
    default:
        return 4;
    }
}

static inline f32 atan2_inline(f32 x, f32 z) {
    return atan2(x, z);
}
#define WRAPM(angle) ((f32)(((angle) > 3.141592654) ? (angle) - 6.283185308 : ((angle) <= (-3.141592654)) ? 6.283185308 + (angle) : (angle)))
extern void PlayerMotion_HitTarget(Player* p, void* target, f32 range, s32 arg);
typedef struct PMVec { f32 x, y, z; } PMVec;
static inline f32 Dot2D(f32 ax, f32 az, f32 bx, f32 bz) {
    return ax * bx + az * bz;
}
static inline void PlayerFacePlayer(Player* p, Player* partner) {
    f32 grabDir[3];
    f32 partnerYaw;
    grabDir[0] = p->pos[0] - PF(partner, 0x44, f32);
    grabDir[1] = p->pos[1] - PF(partner, 0x48, f32);
    grabDir[2] = p->pos[2] - PF(partner, 0x4C, f32);
    SlowNormalVector(grabDir);
    partnerYaw = PlayerMotion_WrapAngle(
        atan2_inline(grabDir[0], grabDir[2]) + 3.1415927f);
    YawMat3((f32*)((u8*)partner + 0x14),
            PlayerMotion_WrapAngle(partnerYaw -
               atan2_inline(PF(partner, 0x34, f32), PF(partner, 0x3C, f32))));
    PF(partner, 0x894, f32) = partnerYaw;
}

void PlayerMotion(Player* p) {
    /* The call passes the collision height as a fifth argument that the
     * 4-parameter definition (below, 0x80087280) never reads: the target
     * loads f2 for it with no CR6 setup, i.e. an old-style declaration. */
    extern s32 DoTransporter();
    PLAYERCONTROL* ctl = &PlayerControl[p->index];
    s32 index;
    u8* motion;
    f32 radius = p->col_radius;
    f32 height = p->col_height;
    f32 savedHeading;
    f32 unusedPos[3];
    f32 oldpos[3];
    f32 dpos[3];
    f32 unusedDir[3];
    f32 to[3];
    f32 hit[3];
    f32 targetDir[3];
    f32 attackDir[3];
    f32 effectMatrix[16];
    int item = -1;
    s32 unusedItems[2];
    u8* target;
    u8* firstEnemy;
    f32 reflection[3];
    f32 unusedMatrix[16];
    u8 unusedFlags[4];
    f32 effectVelocity[3];
    f32 bossColor[3];
    f32 localVector[3];
    f32 missileVelocity[3];
    s32 anim;
    f32 stickAngle;
    s32 motionType;
    s32 directionKind;
    s32 firstEnemyHits;
    s32 floorResult;
    s32 floorBlocked;
    s32 transporter;
    s32 wallResult;
    s32 closeTarget = 0;
    s32 hitKind = 0;
    s32 bossType;
    f32 controlYaw;
    f32 heading;
    f32 movement;
    f32 speedScale;
    f32 moveZ;
    f32 moveX;
    f32 camYaw;
    f32 facing;
    f32 moveAmount;
    f32 moveLimit;

    index = p->index;
    target = NULL;
    anim = p->action;
    motion = (u8*)p + 0x14;
    if (CheckMat4((f32*)((u8*)p + 0x14)) == 0) {
        /* lint-allow-next-line FM007: FatalError status code, passed to the API verbatim */
        FatalError("Bad Player Matrix", 0x800000);
        get_player_pos(index, 0);
    }

    p->hud_flags &= ~1;
    camYaw = (f32)(atan2_inline(*(f32*)(gMBCurWindow + 0x84), *(f32*)(gMBCurWindow + 0x8C)) + 3.141592654);
    motionType = GetPlayerDMotion(p, camYaw);
    if (motionType == 15) {
        directionKind = 1;
    } else if (motionType == 16) {
        directionKind = 2;
    } else {
        directionKind = 0;
    }

    controlYaw = atan2_inline(*(f32*)(motion + 0x20), *(f32*)(motion + 0x28));
    if (p->action == 143 && p->grab_partner != NULL &&
        PlayerControl[p->grab_partner->index].joymag > 0.0f) {
        PLAYERCONTROL* otherCtl =
            &PlayerControl[p->grab_partner->index];
        movement = otherCtl->joymag;
        stickAngle = otherCtl->joyang;
    } else if (p->action == 8) {
        if ((f64)ctl->joymag < 0.25) {
            stickAngle = p->move_yaw - camYaw;
        } else {
            stickAngle = ctl->joyang;
        }
        movement = 1.0f;
    } else if (!ctl->joymag && p->char_type == 0 &&
               (p->action == 35 || p->action == 37)) {
        movement = 0.5f;
        stickAngle = p->move_yaw - camYaw;
    } else {
        movement = ctl->joymag;
        stickAngle = ctl->joyang;
    }
    speedScale = movement * p->joy_mul;

    if (gBossRuneState == 2) {
        dpos[0] = *(f32*)(gBossObj + 0x3C) - *(f32*)(motion + 0x30);
        dpos[1] = *(f32*)(gBossObj + 0x40) - *(f32*)(motion + 0x34);
        dpos[2] = *(f32*)(gBossObj + 0x44) - *(f32*)(motion + 0x38);
        { f32 tz_ = dpos[2]; f32 tw_ = atan2(dpos[0], tz_); heading = tw_; }
        speedScale = 0.0f;
        facing = heading;
    } else if ((f64)ctl->firemag > 0.0) {
        heading = ctl->fireang + camYaw;
        stickAngle += camYaw;
        facing = PlayerMotion_WrapAngle(stickAngle);
    } else if ((motionType >= 2 && motionType <= 6) ||
               (motionType >= 9 && motionType <= 12) ||
               (motionType >= 17 && motionType <= 20)) {
        heading = p->move_yaw;
        facing = PlayerMotion_WrapAngle(stickAngle + camYaw);
    } else if ((f64)speedScale > 0.0) {
        {
            f64 a = stickAngle + camYaw;
            f64 w;
            if (a > 3.141592654) {
                w = a - 6.283185308;
            } else if (a <= (-3.141592654)) {
                w = 6.283185308 + a;
            } else {
                w = a;
            }
            heading = (f32)w;
        }
        facing = heading;
    } else {
        facing = heading = p->move_yaw;
        if (anim >= 62 && anim < 79) {
            speedScale = 0.5f;
        }
    }

    if (p->attack_type >= 11 &&
        (p->pdamagetype & 0x8000) == 0) {
        dpos[0] = 0.0f;
        dpos[1] = 0.0f;
        dpos[2] = 0.0f;
    } else {
        f32 angle;
        dpos[0] = p->vel[0] * gClockFrameStep;
        dpos[1] = p->vel[1] * gClockFrameStep;
        dpos[2] = p->vel[2] * gClockFrameStep;
        if (dpos[0] * dpos[0] + dpos[1] * dpos[1] +
                dpos[2] * dpos[2] >= 0.0025000000000000005) {
            angle = atan2(dpos[0], dpos[2]) - facing; angle = PlayerMotion_WrapAngle(angle);
            if ((f64)angle < (-2.0943951026666667) ||
                (f64)angle > 2.0943951026666667) {
                speedScale = 0.0f;
            }
        }
        dpos[0] += p->light_vec[0] * gClockFrameStep;
        dpos[2] += p->light_vec[2] * gClockFrameStep;
    }

    if (PlayerMotion_FpClassify(dpos[0]) == 1 ||
        PlayerMotion_FpClassify(dpos[1]) == 1 ||
        PlayerMotion_FpClassify(dpos[2]) == 1) {
        dpos[0] = dpos[1] = dpos[2] = p->light_vec[0] = p->light_vec[1] =
            p->light_vec[2] = p->light_vel[0] = p->light_vel[1] =
            p->light_vel[2] = 0.0f;
    }

    moveLimit = (f32)(1.5 *
                      (p->light_range * gClockFrameStep));
    if ((p->pdamagetype & 0x18160) != 0) {
        moveLimit = (f32)(40.0 * gClockFrameStep);
    }
    if (gBossRuneState >= 1 && gBossRuneState <= 4 && gBossType == 35 &&
        gBossActive != 0) {
        moveLimit = 2.0f * gClockFrameStep;
    }
    dpos[1] = dpos[1] < 0.0f
                  ? 0.0f
                  : (dpos[1] > moveLimit ? moveLimit : dpos[1]);

    if (anim == 137) {
        moveAmount = (f32)(30.0 * gClockFrameStep);
        dpos[0] = moveAmount * sin(facing);
        dpos[2] = moveAmount * cos(facing);
    } else if (motionType == 29) {
        moveAmount = (f32)(4.0 *
                           (gClockFrameStep *
                            (p->light_range * speedScale)));
        dpos[0] = moveAmount * sin(facing);
        dpos[1] = speedScale
                      ? 0.0
                      : 15.0 * gClockFrameStep;
        dpos[2] = moveAmount * cos(facing);
    } else {
        moveAmount = p->speed_mul *
                     (gClockFrameStep * (p->light_range * speedScale));
        dpos[0] += moveAmount * sin(facing);
        dpos[2] += moveAmount * cos(facing);
        dpos[0] = dpos[0] < -moveLimit
                      ? -moveLimit
                      : (dpos[0] > moveLimit ? moveLimit : dpos[0]);
        dpos[2] = dpos[2] < -moveLimit
                      ? -moveLimit
                      : (dpos[2] > moveLimit ? moveLimit : dpos[2]);
    }

    if (*(f32*)(motion + 0x34) <= gWorldFloorMinY) {
        get_player_pos(index, 0);
    }
    if (PlayerMotion_FpClassify(*(f32*)(motion + 0x24)) == 1) {
        /* lint-allow-next-line FM007: FatalError status code, passed to the API verbatim */
        FatalError("Bad Player Matrix", 0x800000);
        get_player_pos(index, 0);
    }

    moveX = ((PMVec*)dpos)->x;
    moveZ = ((PMVec*)dpos)->z;
    p->dpos[0] = dpos[0];
    p->dpos[1] = dpos[1];
    p->dpos[2] = dpos[2];
    oldpos[0] = p->effectpos[0];
    oldpos[1] = p->effectpos[1];
    oldpos[2] = p->effectpos[2];

    if ((p->hud_flags & 0x20) != 0) {
        GetObjWorldMat(p->mat, (f32*)((u8*)p + 0x844),
                    (f32*)((u8*)p + 0x838));
        if (level_exit_code != 0 &&
            (players_must_stop != 0 || good_wiz_exit_now != 0)) {
            p->state = 4;
            p->timer_exit = 0;
        }
        goto collision_done;
    }
    if (motionType == 29) {
        goto detach_floor;
    }

    to[0] = oldpos[0] + dpos[0];
    to[1] = oldpos[1] + dpos[1];
    to[2] = oldpos[2] + dpos[2];
    p->special_collision_item = 0;
    floorBlocked = 0;
    firstEnemyHits = PlayerCollideEnemies(
        p, oldpos, to, to, 0, &firstEnemy, radius, height);
    if (firstEnemyHits != 0) {
        u8* object = (u8*)firstEnemy;
        if ((s8)object[0xCF] >= 0 && *(s16*)(object + 0xD0) > 0 &&
            (directionKind != 0 || p->attack_type != 0)) {
            dpos[0] = 0.0f;
            dpos[2] = 0.0f;
        } else {
            dpos[0] = to[0] - oldpos[0];
            dpos[2] = to[2] - oldpos[2];
        }
        if (anim == 137 || anim == 143) {
            s32 sfx;
            PlayerMotion_HitTarget(p, firstEnemy, (f32)(anim == 137 ? 50.0 : 10.0), 32);
            {
                s32 sfxProbe = PlayerMotion_SfxIndex(p);
                sfx = sfxProbe;
                if (sfxProbe >= 0) {
                    PlyrSfxDoDamage((u8*)p->grab_partner, sfx, (-1.0f), 1.0f, (u8*)p, to);
                }
            }
            hitKind = 1;
        }
    }

    to[0] = oldpos[0] + dpos[0];
    to[1] = oldpos[1] + dpos[1];
    to[2] = oldpos[2] + dpos[2];
    {
        s32 otherIndex =
            PlayerCollidePlayers(p, oldpos, to, to, 0, radius, height);
        if (otherIndex >= 0 && anim == 137 &&
            p->grab_partner == &gPlayers[otherIndex] &&
            (f64)gGameTime <
                1.5 + p->combo_fade) {
            otherIndex = -1;
        }
        if (otherIndex >= 0) {
            Player* op = &gPlayers[otherIndex];
            if (op->idle_timer == 0) {
                if ((op->hud_flags & 4) == 0) {
                    op->light_vel[0] = 0.0f;
                    op->light_vel[1] = 0.0f;
                    op->light_vel[2] = 0.0f;
                }
                op->light_vel[0] = dpos[0] + op->light_vel[0];
                op->light_vel[1] = dpos[1] + op->light_vel[1];
                op->light_vel[2] = dpos[2] + op->light_vel[2];
                op->hud_flags = (s16)(op->hud_flags | 4);
            }
            dpos[0] = to[0] - oldpos[0];
            dpos[2] = to[2] - oldpos[2];
            if (anim == 137) {
                hitKind = 1;
            }
            if (p->is_it > 60) {
                it_player = otherIndex;
                gPlayers[otherIndex].is_it = 1;
                p->is_it = 0;
                msgPost(50, gPlayers[it_player].index,
                        &gPlayers[it_player].col_pos);
                AudioItSwap((s32)&gPlayers[it_player].col_pos);
            }
        }
    }
    if (p->is_it != 0) {
        p->is_it += gFrameTicks;
    }

    oldpos[1] += 1.0;
    wallResult = PlayerCollideWalls(radius, p, oldpos, dpos);
    if (wallResult != 0) {
        p->wall_wobj = (WorldObj*)wall_colobj;
        PlayerMotion_FloorFX(p, (WorldObj*)wall_colobj, oldpos,
                             wall_collp);
        if (anim == 137) {
            hitKind = 2;
            reflection[0] = wall_normal[0];
            reflection[1] = 0.0f;
            reflection[2] = wall_normal[2];
        }
    } else {
        p->wall_wobj = NULL;
    }

    oldpos[1] = (f32)((f64)oldpos[1] - 1.0);
    floorResult = PlayerCollideFloor(p, oldpos, dpos, wallResult,
                                     radius, height);
    if (last_floor_obj != 0) {
        hit[0] = oldpos[0];
        hit[1] = oldpos[1];
        hit[2] = oldpos[2];
        hit[1] = p->floor_base;
        PlayerMotion_FloorFX(p, last_floor_obj, oldpos, hit);
        p->floor_cur = last_floor_y;
    } else {
        p->floor_cur = p->floor_base;
    }
    if (SV(p)->floor_obj != 0) {
        PlayerMotion_FloorFX(p, (WorldObj*)SV(p)->floor_obj, oldpos,
                             floor_col.mtx[3]);
    }
    if ((floorResult >= 1) ||
        (floorResult >= 0 && (PF(p, 0x8C4, WorldObj*) == NULL ||
         (PF(p, 0x8C4, WorldObj*)->flags & 0x1000) == 0)) ||
        (floorResult == -2 && (PF(p, 0x8C4, u32) == 0 ||
         (p->damagetype & 0x8000) != 0))) {
        f32 rise = p->floor_base - *(f32*)(motion + 0x34);
        if ((f64)rise < (-16.0) * gClockFrameStep) {
            rise = (f32)((-16.0) * gClockFrameStep);
        }
        dpos[1] += rise;
    }
    if (floorResult != 1) {
        wallResult = 1;
    }

    if ((p->pdamagetype & 0x8000) == 0) {
        s32 cameraArg = wallResult != 0 ? 0 : 1;
        s32 camLimit;
        p->camera_limit = CameraLimitPlayerDpos(index, dpos, cameraArg);
        camLimit = p->camera_limit;
        if (!(camLimit < 5 || camLimit > 5) && anim == 137) {
            hitKind = 1;
        }
        if (wallResult != 0) {
            p->camera_limit = -camLimit;
        }
    } else {
        p->camera_limit = 0;
    }

    if ((f64)dpos[1] > 0.1 * moveAmount) {
        f32 horizontal = fqdist(moveAmount, dpos[1]);
        if ((f64)horizontal > 0.01) {
            f32 scale = moveAmount / horizontal;
            dpos[0] *= scale;
            dpos[2] *= scale;
        }
    }
    if (floorResult > 0) {
        floorBlocked = PlayerNewFloor(&floor_col,
                                      p, dpos);
    }

    if (floorBlocked == 0) {
        s32* savedFloor = p->speech_req;
        s32 collision;
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        collision = PlayerCollideEnemies(
            p, oldpos, to, hit, 1, &firstEnemy,
            (f32)(0.9 * radius), height);
        if (collision != 0) {
            collision = 1;
            if (**(s32**)firstEnemy != 7) {
                f32 dot = Dot2D(PF(firstEnemy, 0x54, f32) - oldpos[0], PF(firstEnemy, 0x5C, f32) - oldpos[2], moveX, moveZ);
                if (dot < 0.0f) {
                    collision = 0;
                }
            }
        }
        if (collision != 0) {
            if (directionKind == 0 && p->attack_type == 0 &&
                p->camera_limit == 0) {
                PlayerMotion_ClipDpos(p, (s32)oldpos, dpos, to, hit);
            } else {
                dpos[0] = 0.0f;
                dpos[2] = 0.0f;
            }
            if (anim == 137 || anim == 143) {
                s32 sfx;
                PlayerMotion_HitTarget(p, firstEnemy, (f32)(anim == 137 ? 50.0 : 10.0), 32);
                {
                    s32 sfxProbe = PlayerMotion_SfxIndex(p);
                    sfx = sfxProbe;
                    if (sfxProbe >= 0) {
                        PlyrSfxDoDamage((u8*)p->grab_partner, sfx, (-1.0f), 1.0f, (u8*)p, to);
                    }
                }
                hitKind = 1;
            }
        }
        if (firstEnemyHits != 0) {
            p->speech_req = savedFloor;
        }
    }

    transporter = DoTransporter(p, oldpos, dpos, radius, height);
    DoExit(p);
    if (floorBlocked == 0 && transporter != 1) {
        s32 otherIndex;
        if (transporter != 0) {
            oldpos[0] = p->effectpos[0] + dpos[0];
            oldpos[1] = p->effectpos[1] + dpos[1];
            oldpos[2] = p->effectpos[2] + dpos[2];
            to[0] = oldpos[0];
            to[1] = oldpos[1];
            to[2] = oldpos[2];
        } else {
            to[0] = oldpos[0] + dpos[0];
            to[1] = oldpos[1] + dpos[1];
            to[2] = oldpos[2] + dpos[2];
        }
        otherIndex = PlayerCollidePlayers(
            p, oldpos, to, hit, 1, (f32)(0.9 * radius), height);
        if (otherIndex >= 0) {
            if (transporter != 0) {
                dpos[0] = 0.0f;
                dpos[1] = 0.0f;
                dpos[2] = 0.0f;
            } else if (anim == 137) {
                if ((f64)gGameTime >
                    1.5 + p->combo_fade) {
                    hitKind = 1;
                    PlayerMotion_ClipDpos(p, (s32)oldpos, dpos, to, hit);
                }
            } else {
                PlayerMotion_ClipDpos(p, (s32)oldpos, dpos, to, hit);
            }
            transporter = 0;
        }
    }

    if (floorBlocked == 0 && transporter != 1) {
        f32 itemRadius = radius;
        s32 critterIndex;
        s32 specialCritter;
        if (anim == 137) {
            itemRadius = 4.0f;
        } else if (anim == 143) {
            itemRadius = 3.0f;
        }
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        item = PlayerCollideItems(p, oldpos, to, hit, itemRadius, height);
        if (item >= 0) {
            specialCritter = 0;
            if (item >= 0x10000) {
                critterIndex = item & 0xFFFF;
                if (*(s16*)(*(u8**)((u8*)gCritterPool[critterIndex].hdr + 0x120) +
                            0x20) == 4) {
                    specialCritter = 1;
                }
            } else {
                critterIndex = -1;
            }
            if (transporter != 0) {
                PlayerMotion_DamageTarget(p, item, 0, 0, 0,
                                          9999.0f, 0.0f);
            } else if (anim == 8 && specialCritter == 0 &&
                       critterIndex < 0) {
                dpos[0] *= 0.75;
                dpos[2] *= 0.75;
            } else if (anim == 137 || anim == 143) {
                s32 sfx;
                s32 damaged = PlayerMotion_DamageTarget(
                    p, item, 32, hit, 0,
                    (f32)(anim == 137 ? 50.0
                                  : 20.0),
                    1.0f);
                if (damaged >= 0) {
                    {
                        s32 sfxProbe = PlayerMotion_SfxIndex(p);
                        sfx = sfxProbe;
                        if (sfxProbe >= 0) {
                            PlyrSfxDoDamage((u8*)p->grab_partner, sfx, (-1.0f), 1.0f, (u8*)p, hit);
                        }
                    }
                }
                if (specialCritter != 0 || critterIndex >= 0) {
                    dpos[0] = 0.0f;
                    dpos[2] = 0.0f;
                    hitKind = 1;
                }
            } else if (ctl->autoattack != 0 || wallResult != 0) {
                dpos[0] = 0.0f;
                dpos[2] = 0.0f;
            } else {
                PlayerMotion_ClipDpos(p, (s32)oldpos, dpos, to, hit);
            }
        }
    } else {
        item = -1;
    }

    if (transporter == 2) {
        p->floor_base = gFloorCollisionResult.mtx[3][1];
        if (last_floor_obj != 0) {
            p->floor_cur = last_floor_y;
        } else {
            p->floor_cur = SV(p)->floor_y;
        }
    }
    goto collision_done;

detach_floor:
    SV(p)->floor_obj = 0;
    MBNodeSetParent(p->node, player_root_node);
    p->hud_flags |= 1;
    p->floor_base = gWorldFloorMinY;
    p->floor_cur = gWorldFloorMinY;

collision_done:
    *(s32*)&p->coll_flags = 0;

    {
        f32 targetAngle;
        f32 targetDistance;
        f32 contactRadius;
        f32 movingBias;
        s32 critterIndex;
        s32 reaction;
        s32 forceState;
        s32 specialCritter;
        u8* enemy;

        if ((p->hud_flags & 0x20) != 0 &&
            (p->damagetype & 0x4000) == 0) {
            contactRadius = 0.0f;
            movingBias = 0.0f;
            reaction = 0;
            targetDistance = 999999.0f;
            forceState = 0;
            goto store_motion_state;
        }
        targetAngle = heading;

        savedHeading = heading;
        p->vel[0] = (f32)(0.667 * p->vel[0]);
        p->vel[1] = (f32)(0.667 * p->vel[1]);
        p->vel[2] = (f32)(0.667 * p->vel[2]);
        reaction = PlayerKnockback(p, &savedHeading, controlYaw);

        if (reaction < 300) {
            if (anim == 131) {
                reaction = 20;
            } else if (anim == 133) {
                reaction = 11;
            } else if (reaction < 10 && anim == 130) {
                reaction = 10;
            } else if (gGameTime < p->stuntime &&
                       motionType == 1) {
                reaction = 100;
            } else if (reaction < 1 && anim == 129) {
                reaction = 3;
            } else if (reaction < 1 && anim == 127) {
                reaction = 2;
            }
        }

        contactRadius = radius;
        if (directionKind != 0) {
            movingBias = 1.0f;
        } else {
            movingBias = 0.0f;
        }
        forceState = 0;
        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];
        targetDistance = 999.0f;
        if (reaction >= 2) {
            attackDir[0] = *(f32*)(motion + 0x20);
            attackDir[1] = *(f32*)(motion + 0x24);
            attackDir[2] = *(f32*)(motion + 0x28);
        }

        if (reaction == 300) {
            motionType = 41;
            goto state_selected;
        }
        if (reaction == 301) {
            motionType = 35;
            goto state_selected;
        }
        if (reaction == 200) {
            if (motionType != 7) {
                motionType = 33;
            }
            goto state_selected;
        }
        if (reaction == 100) {
            motionType = 32;
            dpos[0] = 0.0f;
            dpos[1] = 0.0f;
            dpos[2] = 0.0f;
            goto state_selected;
        }
        if (reaction == 30 || reaction == 31) {
            heading = savedHeading;
            motionType = 37;
            goto state_selected;
        }
        if (reaction == 21) {
            heading = savedHeading;
            motionType = 35;
            goto state_selected;
        }
        if (reaction == 20) {
            heading = savedHeading;
            motionType = 36;
            goto state_selected;
        }
        if ((u32)(reaction - 10) <= 1) {
            heading = savedHeading;
            motionType = 34;
            goto state_selected;
        }
        if ((u32)(reaction - 2) <= 1) {
            dpos[0] = 0.0f;
            dpos[1] = 0.0f;
            dpos[2] = 0.0f;
            if (anim != 127 && anim != 129) {
                motionType = 31;
            } else {
                motionType = 1;
                reaction = 0;
            }
            goto state_selected;
        }

        specialCritter = 0;
        targetDir[0] = sin(heading);
        targetDir[1] = 0.0f;
        targetDir[2] = cos(heading);
        target = p->collision_item;
        targetDistance = PlayerGetTarget(p, to, targetDir, attackDir,
                                         &item, &target);
        if (item >= 0x10000) {
            critterIndex = item & 0xFFFF;
            enemy = NULL;
        } else if (item >= 0) {
            enemy = (u8*)gEnemies + item * 916;
            critterIndex = -1;
        } else {
            critterIndex = -1;
            enemy = NULL;
        }

        if ((p->hud_flags & 0xC000) != 0 ||
            (ctl->levels & 0x5000) != 0 ||
            ctl->autoaim == 0 ||
            (f64)ctl->firemag > 0.0) {
            attackDir[0] = targetDir[0];
            attackDir[2] = targetDir[2];
        }
        { f32 tz_ = attackDir[2]; targetAngle = atan2(attackDir[0], tz_); }
        p->melee_yaw = targetAngle - controlYaw;
        p->melee_yaw =
            WRAPM(p->melee_yaw);

        if (critterIndex >= 0) {
            p->coll_flags |= 0x10;
            if (*(s16*)(*(u8**)((u8*)gCritterPool[critterIndex].hdr + 0x120) + 0x20) ==
                4) {
                specialCritter = 1;
            }
        } else if (enemy != NULL) {
            p->coll_flags |= 0x10;
            if (((f64)PF(enemy, 0x23C, f32) <= 2.0 ||
                 (f64)shrink_scale < 1.0) &&
                (f64)targetDistance < 2.0 + radius) {
                p->coll_flags |= 2;
            }
        } else if (target != NULL) {
            p->coll_flags |= 0x20;
            if ((f64)*(f32*)(*(u8**)target + 0x10) <= 3.5 &&
                (f64)targetDistance < 2.0 + radius) {
                p->coll_flags |= 2;
            }
        }

        if ((gControllerButtons & 0x80) != 0) {
            p->coll_flags |= 2;
        }

        closeTarget = p->coll_flags & 2;
        if ((p->shield_flags & 0x80000) != 0 && enemy != NULL &&
            PF(enemy, 0, s32) == 30 &&
            (f64)fabsf_(p->melee_yaw) < 1.570796327) {
            heading = targetAngle;
            motionType = 1;
            damage_enemy(enemy, 1.0f, index, 0, NULL, NULL,
                         1);
            if (p->speak_done == 0) {
                AudioPlayerHalo(index);
                p->speak_done = 1;
            }
            AudioPlayEvt101IfIdle((s32)(enemy + 0x54));
            p->powerused |= 1;
            if (PF(enemy, 0x206, s16) == 2) {
                p->powerused |= 2;
            }
            p->speak_kind = 2;
            goto state_selected;
        }

        if ((f64)targetDistance < 1.0 + radius) {
            if ((p->shield_flags & 0x200000) != 0 && item >= 0) {
                if (motionType == 1) {
                    motionType = 8;
                }
                if (motionType == 8 || motionType == 13) {
                    PlayerMotion_DamageTarget(p, item, 1, to, 0,
                                              3.0f,
                                              0.0f);
                }
            } else if ((p->shield_flags & 0x400000) != 0 && item >= 0) {
                s32 damaged = PlayerMotion_DamageTarget(
                    p, item, 34, to, 0, 20.0f,
                    1.0f);
                if (damaged >= 0) {
                    s32 effect = StartFXNoLoop(55, NULL);
                    if (critterIndex >= 0) {
                        u8* critter =
                            (u8*)gCritterPool + critterIndex * 2784;
                        hit[0] = PF(critter, 0x3C, f32) -
                                 *(f32*)(motion + 0x30);
                        hit[1] = PF(critter, 0x40, f32) -
                                 *(f32*)(motion + 0x34);
                        hit[2] = PF(critter, 0x44, f32) -
                                 *(f32*)(motion + 0x38);
                    } else if (enemy != NULL) {
                        hit[0] = PF(enemy, 0x34, f32) -
                                 *(f32*)(motion + 0x30);
                        hit[1] = PF(enemy, 0x38, f32) -
                                 *(f32*)(motion + 0x34);
                        hit[2] = PF(enemy, 0x3C, f32) -
                                 *(f32*)(motion + 0x38);
                    } else {
                        hit[0] = to[0] - *(f32*)(motion + 0x30);
                        hit[1] = to[1] - *(f32*)(motion + 0x34);
                        hit[2] = to[2] - *(f32*)(motion + 0x38);
                    }
                    CreateDirMatrix((f32*)Effects[effect].node, hit, NULL);
                    GetWorldMat(p->lhand, effectMatrix, NULL);
                    PF(Effects[effect].node, 0x30, f32) = effectMatrix[12];
                    PF(Effects[effect].node, 0x34, f32) = effectMatrix[13];
                    PF(Effects[effect].node, 0x38, f32) = effectMatrix[14];
                }
            } else if (anim == 8 && item >= 0 && specialCritter == 0) {
                PlayerMotion_DamageTarget(p, item, 32, to, 0,
                                          3.0f,
                                          1.0f);
            } else if ((motionType == 8 || motionType == 13) &&
                p->attack_btn_hit == 0 &&
                (anim < 39 || anim > 114) && ctl->autoattack != 0) {
                if ((item >= 0 &&
                     (specialCritter == 0 || gBossType == 37 ||
                      gBossType == 41)) ||
                    (target != NULL && **(s32**)target == 3 &&
                     PF(target, 0xCF, s8) >= 0)) {
                    movingBias = 0.0f;
                    motionType = 15;
                    forceState = 1;
                }
            }
        }

state_selected:
        if (motionType < 31) {
            if (p->speak_kind == 2) {
                p->speak_kind = 0;
                motionType = 27;
            } else if (p->speak_kind == 3) {
                p->speak_kind = 0;
                motionType = 32;
            } else if (p->speak_kind == 1 && gInWorld12 == 0) {
                p->speak_kind = 0;
                motionType = 14;
            }
        }

        if (p->attack_type < 11) {
            if (anim == 8) {
                p->power_target =
                    (f32)(p->power_target -
                          20.0 * gClockFrameStep);
                if ((f64)p->power_target < 0.0) {
                    p->power_target = 0.0f;
                }
            } else if (anim < 120 || anim >= 8) {
                if ((f64)p->power_target < 100.0) {
                    if ((gControllerButtons & 0x10) != 0) {
                        p->power_target =
                            (f32)(p->power_target +
                                  15.0 * gClockFrameStep);
                    } else {
                        p->power_target =
                            (f32)(p->power_target +
                                  2.0 * gClockFrameStep);
                    }
                }
                if ((f64)p->power_target >= 100.0) {
                    if (num_visible_enemies >= 15) {
                        msgPost(110, index, &p->col_pos);
                    }
                    p->power_target = 100.0f;
                } else if ((f64)p->power_target >= 40.0 &&
                           num_joined_players > 1 && num_visible_enemies >= 15) {
                    msgPost(111, index, &p->col_pos);
                }
            }
        }

        if (motionType == 8) {
            p->movetime += gClockFrameStep;
        } else if (motionType == 13) {
            if ((f64)p->movetime < 0.1 &&
                gBossType < 0) {
                motionType = 8;
            }
            p->movetime += gClockFrameStep;
        } else {
            p->movetime = 0.0f;
        }

        if (gBossType >= 0 && gBoss398 >= 0 && good_wiz_state <= 1 &&
            gBossDead != 0 && (p->hud_flags & 0x800) == 0) {
            motionType = 28;
        }

store_motion_state:
        p->pmotion = motionType;

        if (p->quest_state >= 2) {
            motionType = 1;
        }
        if (motionType == 21) {
            movingBias = 0.0f;
        }
        if ((gControllerButtons & 0x40) != 0) {
            if (movement) {
                targetDistance =
                    (f32)(1.0 + contactRadius + movingBias);
            } else {
                targetDistance = 0.0f;
            }
        }
        if ((f64)targetDistance <
            1.0 + contactRadius + movingBias) {
            p->coll_flags |= 1;
        } else if ((f64)targetDistance <
                   2.0 + contactRadius + movingBias) {
            p->coll_flags |= 4;
        } else {
            p->coll_flags |= 8;
        }

        {
            s32 forcedAnim;
            if (forceState == 0 &&
                (p->flags & 0x1000) != 0) {
                forcedAnim = 110;
            } else if (forceState == 0 &&
                       (p->flags & 0x2000) != 0) {
                forcedAnim = 110;
            } else if (forceState == 0 &&
                       (p->flags & 0x8000) != 0) {
                forcedAnim = 103;
            } else if (forceState == 0 &&
                       (p->flags & 0x4000) != 0) {
                forcedAnim = 104;
            } else if (forceState == 0 &&
                       (p->atts_damagetype & 0x100000) != 0) {
                forcedAnim = 107;
            } else if (forceState == 0 &&
                       (p->atts_damagetype & 0x10000000) != 0) {
                forcedAnim = 112;
            } else if (forceState == 0 &&
                       (p->flags & 0x70) != 0) {
                forcedAnim = 110;
            } else {
                forcedAnim = 0;
            }

            switch (motionType) {
            case 28:
                p->daction = 123;
                break;
            case 41:
                p->daction = 148;
                break;
            case 33:
                p->daction = 128;
                break;
            case 14:
                p->daction = 28;
                break;
            case 27:
                p->daction = 29;
                break;
            case 7:
                p->daction = 8;
                break;
            case 2:
                p->daction = 119;
                break;
            case 3:
                p->daction = 4;
                break;
            case 4:
                p->daction = 5;
                break;
            case 5:
                p->daction = 6;
                break;
            case 6:
                p->daction = 7;
                break;
            case 9:
                p->daction = 9;
                break;
            case 10:
                p->daction = 11;
                break;
            case 11:
                p->daction = 13;
                break;
            case 12:
                p->daction = 15;
                break;
            case 17:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else {
                    p->daction = 71;
                }
                break;
            case 18:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else {
                    p->daction = 73;
                }
                break;
            case 19:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else {
                    p->daction = 75;
                }
                break;
            case 20:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else {
                    p->daction = 77;
                }
                break;
            case 38:
                if (p->grab_partner == NULL) {
                    p->daction = 0;
                } else {
                    switch (p->grab_partner->char_type) {
                    default: p->daction = 0; break;
                    case 2: p->daction = 140; break;
                    case 1: p->daction = 139; break;
                    case 3: p->daction = 141; break;
                    case 0: p->daction = 136; break;
                    case 6: p->daction = 146; break;
                    case 4: p->daction = 142; break;
                    case 5: p->daction = 145; break;
                    case 7: p->daction = 147; break;
                    }
                }
                break;
            case 39:
                if (p->grab_partner == NULL) {
                    p->daction = 0;
                } else {
                    switch (p->grab_partner->char_type) {
                    default: p->daction = 0; break;
                    case 0: p->daction = 137; break;
                    case 4: p->daction = 143; break;
                    }
                }
                break;
            case 22:
                p->daction = 88;
                p->powsub = 50.0f;
                break;
            case 23:
                p->daction = 89;
                break;
            case 21:
                if ((p->flags & 0x400) != 0) {
                    if ((f64)p->power_target >= 40.0) {
                        p->powsub = 40.0f;
                        p->daction = 110;
                    }
                } else if ((f64)p->power_target >= 100.0) {
                    p->daction = 87;
                    p->powsub = 100.0f;
                } else if ((f64)p->power_target >= 40.0) {
                    p->daction = 86;
                    p->powsub = 40.0f;
                }
                break;
            case 16:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else if (forceState == 0 &&
                           (p->atts_damagetype & 0x480000) != 0) {
                    p->daction = 92;
                } else if (p->attack_count != 0 && movement &&
                           (p->coll_flags & 5) != 0) {
                    p->daction = 32;
                } else if ((p->coll_flags & 4) != 0 &&
                           !closeTarget && movement) {
                    p->melee_yaw = heading - controlYaw;
                    p->melee_yaw =
                        WRAPM(p->melee_yaw);
                    p->daction = 62;
                } else if ((p->coll_flags & 1) != 0) {
                    if (closeTarget) {
                        p->daction = 79;
                    } else {
                        p->daction = 32;
                    }
                } else if (forceState != 0) {
                    if (closeTarget) {
                        p->daction = 79;
                    } else {
                        p->daction = 32;
                    }
                } else {
                    p->daction = 99;
                }
                break;
            case 15:
                if (forcedAnim != 0) {
                    p->daction = forcedAnim;
                } else if ((p->coll_flags & 4) != 0 &&
                           !closeTarget && movement) {
                    p->melee_yaw = heading - controlYaw;
                    p->melee_yaw =
                        PlayerMotion_WrapAngle(p->melee_yaw);
                    p->daction = 62;
                } else if ((p->coll_flags & 1) != 0) {
                    if (closeTarget) {
                        p->daction = 82;
                    } else {
                        p->daction = 39;
                    }
                } else if (forceState != 0) {
                    if (closeTarget) {
                        p->daction = 82;
                    } else {
                        p->daction = 39;
                    }
                } else {
                    p->daction = 92;
                }
                break;
            case 24:
            case 25:
            case 26:
                if (p->numpotions != 0 ||
                    (gGameOptions.unlimited & 2) != 0) {
                    if (motionType == 25) {
                        p->daction = 117;
                    } else if (motionType == 26) {
                        p->daction = 115;
                        p->start_magic |= 2;
                    } else {
                        p->daction = 115;
                    }
                    break;
                }
                msgPost(6, index, &p->col_pos);
                if ((f64)ctl->joymag > 0.75) {
                    motionType = 13;
                } else if ((f64)ctl->joymag > 0.0) {
                    motionType = 8;
                } else {
                    motionType = 1;
                }
                /* fall through */
            case 1:
            case 8:
            case 13:
                if ((f64)fqdist(dpos[0], dpos[2]) > 0.01 &&
                    (p->hud_flags & 8) != 0) {
                    p->daction = 26;
                    { f32 tz_ = dpos[2]; heading = atan2(dpos[0], tz_); }
                } else if (reaction == 3) {
                    p->daction = 129;
                    heading = savedHeading;
                } else if (reaction != 0) {
                    p->daction = 27;
                    heading = savedHeading;
                } else if (motionType == 13) {
                    p->daction = 19;
                } else if (motionType == 8) {
                    p->daction = 17;
                } else {
                    p->daction = 0;
                }
                break;
            case 31:
                if (reaction == 3) {
                    p->daction = 129;
                } else {
                    p->daction = 127;
                }
                break;
            case 32:
                p->daction = 122;
                break;
            case 34:
                p->daction = 130;
                heading = savedHeading;
                break;
            case 35:
                p->daction = 131;
                heading = savedHeading;
                break;
            case 36:
                p->daction = 133;
                heading = savedHeading;
                break;
            case 37:
                p->daction = 135;
                heading = savedHeading;
                break;
            default:
                p->daction = 0;
                break;
            }
        }
        /* Target +0x2624: boss intro state and the action update. */
        if (p->quest_state != 0 && (bossType = gBossType) >= 0) {
            if (gBossRuneEffect < 0 && p->quest_state < 4) {
                switch (bossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                    gBossRuneEffect = StartFXSub(92, NULL, 0, 0x800,
                                              999999.0f);
                    if (!(gBossRuneEffect < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[gBossRuneEffect].node,
                            0x1FF, 1);
                        SfxSetParent(gBossRuneEffect,
                                     p->hand_node);
                        p->shield_object =
                            Effects[gBossRuneEffect].node;
                    }
                    break;
                default: {
                                    hit[0] = 0.0f;
                hit[1] = 8.0f;
                hit[2] = 0.0f;
                gBossRuneEffect = StartFXSub(92, hit, 0, 0x880,
                                              999999.0f);
                    if (!(gBossRuneEffect < 0)) {
                        MBTreeSetAmbientAdd(
                            Effects[gBossRuneEffect].node,
                            0x1FF, 1);
                        SfxSetParent(gBossRuneEffect,
                                     p->node);
                    }
                    break;
                }
                }
            }

            if (p->quest_state == 2) {
                s32 combo = StartComboFX(p->col_pos,
                                         PF(p, 4, s32), PF(p, 4, s32));
                if (combo >= 0) {
                    Effects[combo].atree.animinfo.animscale =
                        0.333f;
                }
                p->quest_state = 3;
                p->timer_move = 60;
                AudioLegendItem(0, p->col_pos);
            }
            if (p->quest_state == 3 && p->timer_move <= 0) {
                p->quest_state = 4;
                AudioLegendItem(1, p->col_pos);
            }
            if (p->quest_state >= 4 &&
                (p->act_bits & ~1U) == 0) {
                switch (gBossType) {
                case 36:
                case 37:
                    if (p->action != 107) {
                        p->action = 0;
                        p->daction = 107;
                    }
                    break;
                case 34:
                case 35:
                case 38:
                case 39:
                    if (p->action != 99 &&
                        p->action != 100) {
                        p->action = 0;
                        p->daction = 99;
                    }
                    break;
                default:
                    if (p->action != 115 &&
                        p->action != 116) {
                        p->action = 0;
                        p->daction = 115;
                    }
                    break;
                }
            }
        }

        DoPlayerAction(p);

        /* Target +0x2870: completed-boss effects and damage table. */
        if (p->quest_state >= 4) {
            if (p->floor_cur > p->floor_base) {
                PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                PF(p->shadow, 0x34, f32) =
                    (f32)(0.1 + p->floor_cur);
                MBTreeSetAltTex(p->shadow, -2,
                                gSplashTex, 1);
                MBTreeClearFlags(p->shadow, 2, 0);
            } else {
                PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                PF(p->shadow, 0x34, f32) =
                    (f32)(0.1 + p->floor_base);
                MBTreeSetAltTex(p->shadow, -1, 0, 1);
                MBTreeClearFlags(p->shadow, 2, 0);
            }

            if ((p->act_bits & ~1U) != 0) {
                f32 bossDamage = 0.0f;
                f32 damageScale = 0.0f;
                f32 weight = 0.0f;
                f32 effectRadius = 2.0f;
                s32 effect = -1;
                s32 particleTexture = -1;
                u32 effectFlags = 0;
                void* hitNode = NULL;

                switch (gBossType) {
                case 34:
                case 35:
                case 36:
                case 37:
                case 38:
                case 39:
                case 41:
                    if (gBossRuneEffect >= 0) {
                        gBossRuneEffect = DeleteEffect(gBossRuneEffect, 1);
                        p->shield_object = 0;
                    }
                    break;
                default:
                    break;
                }
                p->quest_state = 0;
                p->act_bits = 0;
                AudioLegendItem(2, p->col_pos);

                bossColor[0] = 0.0f;
                bossColor[1] = 0.0f;
                bossColor[2] = 0.0f;

                switch (gBossType) {
                case 35: {
                    Critter** link = &((Critter *)gBossObj)->child;
                    hitNode = (*link)->child->headnode;
                    while (((MBObject *)hitNode)->child != NULL) {
                        hitNode = ((MBObject *)hitNode)->child;
                    }
                    bossColor[0] = 12.566371f;
                    bossDamage = 20.0f;
                    bossColor[1] = 0.0f;
                    bossColor[2] = 1.5707964f;
                    damageScale =
                        (f32)(1.5 * (*link)->child->health);
                    particleTexture =
                        MBOX_FindTexture("CHIMKEY_PART", NULL);
                    break;
                }
                case 38:
                    hitNode = ((Critter *)gBossObj)->eyenode;
                    effectFlags = 0x20000;
                    bossDamage = 20.0f;
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    particleTexture =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 34:
                    hitNode = ((Critter *)gBossObj)->root;
                    bossDamage = 20.0f;
                    bossColor[0] = 12.566371f;
                    bossColor[1] = 0.0f;
                    bossColor[2] = 1.5707964f;
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    particleTexture =
                        MBOX_FindTexture("PARTICLE1_A", NULL);
                    break;
                case 36:
                    weight = 5.0f;
                    hit[0] = PF(gBossObj, 0x4C, f32);
                    effectRadius = weight;
                    hit[1] = PF(gBossObj, 0x50, f32);
                    hit[2] = PF(gBossObj, 0x54, f32);
                    bossDamage = 20.0f;
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    break;
                case 41:
                    hit[0] = ((Critter *)gBossObj)->initpos[0];
                    hit[1] = ((Critter *)gBossObj)->initpos[1];
                    hit[2] = ((Critter *)gBossObj)->initpos[2];
                    effect = StartFXSub(93, hit, 0, 0x1000000,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 5.0f);
                    }
                    damageScale =
                        (f32)(0.25 * ((Critter *)gBossObj)->health);
                    CritterDamage(gBossObj, damageScale, p->index, 0, NULL,
                                  NULL, 0);
                    break;
                case 39:
                    hit[0] = ((Critter *)gBossObj)->initpos[0];
                    hit[1] = ((Critter *)gBossObj)->initpos[1];
                    hit[2] = ((Critter *)gBossObj)->initpos[2];
                    hit[2] += 85.0;
                    hit[1] = (f32)(hit[1] - 5.0);
                    hit[0] = (f32)(hit[0] - 7.0);
                    effect = StartFXSub(90, hit, 0, 0x80000,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 91, 0, 30.0f);
                        MBTreeSetAmbientAdd(
                            Effects[effect].node,
                            0x1FF, 1);
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    CritterDamage(gBossObj, damageScale, p->index, 0, NULL,
                                  NULL, 0);
                    ((Critter *)gBossObj)->maxfballtime = 0.5f;
                    hit[0] = ((Critter *)gBossObj)->initpos[0];
                    hit[1] = ((Critter *)gBossObj)->initpos[1];
                    hit[2] = ((Critter *)gBossObj)->initpos[2];
                    hit[1] += 10.0;
                    bossDamage = 20.0f;
                    weight = 10.0f;
                    break;
                case 40:
                    hit[0] = ((Critter *)gBossObj)->initpos[0];
                    hit[1] = ((Critter *)gBossObj)->initpos[1];
                    hit[2] = ((Critter *)gBossObj)->initpos[2];
                    hit[2] += 10.0;
                    hit[1] = (f32)(hit[1] - 5.0);
                    effect = StartFXSub(93, hit, 0, 0x880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 30.0f);
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    CritterDamage(gBossObj, 500.0f, p->index, 0, NULL,
                                  NULL, 0);
                    ((Critter *)gBossObj)->maxfballtime = 0.25f;
                    break;
                case 42:
                    hit[0] = ((Critter *)gBossObj)->initpos[0];
                    hit[1] = ((Critter *)gBossObj)->initpos[1];
                    hit[2] = ((Critter *)gBossObj)->initpos[2];
                    hit[2] += 3.0;
                    hit[1] += 17.0;
                    effect = StartFXSub(93, hit, 0, 0x880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetMorph(effect, 90, 0, 30.0f);
                        gBossRuneBeamEffect = effect;
                    }
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    CritterDamage(gBossObj, damageScale, p->index, 0, NULL,
                                  NULL, 0);
                    ((Critter *)gBossObj)->maxfballtime = 0.1f;
                    break;
                case 37:
                    hit[0] = 0.0f;
                    hit[1] = 0.0f;
                    hit[2] = 5.0f;
                    effect = StartFXSub(93, hit, 0, 0x80880,
                                        0.0f);
                    if (effect >= 0) {
                        SfxSetParent(effect, p->node);
                        SfxSetMorph(effect, 90, 0, 3.0f);
                    }
                    MBTreeSetColor(((Critter *)gBossObj)->mbnode, 0xFF40FF40, 1);
                    MBTreeSetFlags(((Critter *)gBossObj)->mbnode, 8, 1);
                    PF(((Critter *)gBossObj)->mbnode, 0x40, f32) =
                        0.800000011920929f;
                    PF(((Critter *)gBossObj)->mbnode, 0x44, f32) =
                        0.800000011920929f;
                    PF(((Critter *)gBossObj)->mbnode, 0x48, f32) =
                        0.800000011920929f;
                    damageScale =
                        (f32)(0.1 * ((Critter *)gBossObj)->health);
                    CritterDamage(gBossObj, damageScale, p->index, 0, NULL,
                                  NULL, 0);
                    ((Critter *)gBossObj)->maxfballtime = 0.5f;
                    break;
                }

                if ((f64)bossDamage > 0.0) {
                    if (hitNode == NULL) {
                        effectVelocity[0] = hit[0] - p->col_pos[0];
                        effectVelocity[1] = hit[1] - p->col_pos[1];
                        effectVelocity[2] = hit[2] - p->col_pos[2];
                        NormalVector(effectVelocity);
                        hit[0] = (f32)((f64)effectVelocity[0] + p->col_pos[0]);
                        hit[1] = (f32)((f64)effectVelocity[1] + p->col_pos[1]);
                        hit[2] = (f32)((f64)effectVelocity[2] + p->col_pos[2]);
                        hit[1] += 2.0;
                        effect = StartFXSub(93, hit, effectFlags | 8, 0,
                                            6.0f);
                        effectVelocity[0] *= bossDamage;
                        effectVelocity[1] *= bossDamage;
                        effectVelocity[2] *= bossDamage;
                        SfxSetPhysics(effect, effectVelocity, bossColor,
                                    weight, effectRadius);
                    } else {
                        hit[0] = (f32)(p->mat[8] + (f64)p->col_pos[0]);
                        hit[1] = (f32)(p->mat[9] + (f64)p->col_pos[1]);
                        hit[2] = (f32)(p->mat[10] + (f64)p->col_pos[2]);
                        hit[1] += 2.0;
                        effect = StartFXSub(93, hit, effectFlags | 8, 0,
                                            6.0f);
                        SfxSetPhysics(effect, NULL, bossColor, 0.0f,
                                    effectRadius);
                        SfxSetHitTarget(effect, hitNode, bossDamage);
                    }
                    SfxSetDamage(damageScale, 0.0f, 0.0f, effect, 0,
                                 p->index);
                }

                if (effect >= 0) {
                    MBTreeSetAmbientAdd(Effects[effect].node, 0x1FF, 1);
                    if (particleTexture >= 0) {
                        void* psys = MBNewPsysDefault(
                            (f32*)gIdentityMatrix,
                            Effects[effect].node, 0, 1);
                        if (psys != NULL) {
                            MBTreeSetFlags(psys, 0x880, 1);
                            MBPsysSetEVolume(psys, 0.5f, 0.5f);
                            MBPsysSetPParm(psys, 3, 1.0f, 1.0f, 1.0f, 0.0f);
                            MBPsysSetPParm(psys, 4, 2.0f, 2.0f, 2.0f, 2.0f);
                            MBPsysSetPTex(psys, particleTexture);
                            MBPsysSetERate4(psys, 30.0f, 30.0f, 30.0f, 30.0f);
                            MBPsysSetETime(psys, 3.0f, 0.034f);
                            MBPsysSetPSpeed(psys, 1.0f);
                        }
                    }
                }
            }

            p->move_yaw = heading;
            PF(p, 0xC8, f32) = heading;
            CreateYPRMatrix((f32*)((u8*)p + 0x14),
                            (f32*)((u8*)p + 0xC4));
            p->hud_flags |= 1;
            goto player_motion_grab_update;
        }

        /* Target +0x31D4: normal floor marker and powerup phases. */
        if ((p->hud_flags & 0x20) != 0) {
            if (p->floor_cur > p->floor_base) {
                PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                PF(p->shadow, 0x34, f32) =
                    (f32)(0.1 + p->floor_cur);
                MBTreeSetAltTex(p->shadow, -2,
                                gSplashTex, 1);
                MBTreeClearFlags(p->shadow, 2, 0);
            } else {
                PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                PF(p->shadow, 0x34, f32) =
                    (f32)(0.1 + p->floor_base);
                MBTreeSetAltTex(p->shadow, -1, 0, 1);
                MBTreeClearFlags(p->shadow, 2, 0);
            }
            goto player_motion_grab_update;
        }

        if (p->attack_type > 0 && p->attack_type < 11 &&
            p->attack_type != 7 &&
            (ctl->levels & 0x5000) == 0 && ctl->autoaim != 0 &&
            0.0 == speedScale &&
            0.0 == ctl->firemag) {
            { f32 tz_ = attackDir[2]; heading = atan2(attackDir[0], tz_); }
        }

        to[0] = oldpos[0] + dpos[0];
        to[1] = oldpos[1] + dpos[1];
        to[2] = oldpos[2] + dpos[2];

        if ((p->act_bits & 0x02000000) != 0) {
            s32 effect = StartFXSub(28, NULL, 42, 0x880, 0.0f);
            SfxSetParent(effect, p->node);
            SfxSetDamage(100.0f, 35.0f,
                         0.1f, effect, 32, index + 1);
            SV(p)->act_bits = p->act_bits & ~0x02000000;
            player_get_powerup_state(p, 5, 0x10000000, 1.0f);
            ShakeCamera(0, 0, 30, 0.3f, 200);
            AudioThunderHammer(p->index);
        }

        if ((p->act_bits & 0x01000000) != 0) {
            s32 effect = -1;
            if ((p->flags & 0x3000) != 0) {
                effect = StartFXSub(56, NULL, 42, 0x800, 0.0f);
                SfxSetDamage(50.0f, 20.0f, 0.0f,
                             effect, 33, index + 1);
                if ((p->flags & 0x1000) != 0) {
                    AudioHorn(index);
                } else {
                    AudioMask(index);
                }
            } else if ((p->flags & 0x410) != 0) {
                effect = StartFXSub(52, NULL, 42, 0x800, 0.0f);
                SfxSetDamage(40.0f, 20.0f, 0.0f,
                             effect, 33, index + 1);
                AudioPlayerBreath(index);
            } else if ((p->flags & 0x20) != 0) {
                effect = StartFXSub(53, NULL, 42, 0x800, 0.0f);
                SfxSetDamage(40.0f, 20.0f, 0.0f,
                             effect, 36, index + 1);
                AudioPlayerBreath(index);
            } else if ((p->flags & 0x40) != 0) {
                effect = StartFXSub(54, NULL, 42, 0x800, 0.0f);
                SfxSetDamage(40.0f, 20.0f, 0.0f,
                             effect, 34, index + 1);
                AudioPlayerBreath(index);
            }

            if (effect >= 0) {
                if ((p->flags & 0x400) != 0 &&
                    p->special_anim.root != NULL) {
                    s32 object = MBOX_ReallyFindObject(
                        "POJOBODY1_HE#1", sPowerupsHandle,
                        sPowerupsHandle, 1);
                    s32* found;
                    if ((found = AtreeFindMbidxNode(p->special_anim.root,
                                                    object)) != NULL) {
                        SfxSetParent(effect, (void*)*found);
                    }
                    p->power_target -= p->powsub;
                    p->powsub = 0.0f;
                    AudioPlayerTurbo(p->index, 0, 0);
                } else {
                    SfxSetParent(effect, p->weapon_node);
                }
                Effects[effect].mindp =
                    0.866f;
                player_get_powerup_state(p, 9, 0x70, 1.0f);
            }
            SV(p)->act_bits = p->act_bits & ~0x01000000;
        }

        targetDir[0] = sin(controlYaw);
        targetDir[1] = 0.0f;
        targetDir[2] = cos(controlYaw);

        /* Target +0x3600: weapon-node vector and one-shot projectile. */
        if ((p->act_bits & 0x10000000) != 0) {
            if ((p->flags & 0x80) != 0 ||
                PF(p, 0x748, void*) != NULL) {
                f32 projectileHeight;
                f32 adjusted;
                localVector[0] = PF(p->node, 0x40, f32) *
                                 PF(gPlyrData[p->index], 0x170, f32);
                localVector[1] = PF(p->node, 0x44, f32) *
                                 PF(gPlyrData[p->index], 0x174, f32);
                localVector[2] = PF(p->node, 0x48, f32) *
                                 PF(gPlyrData[p->index], 0x178, f32);
                MulVecMat4(localVector, hit, (f32*)((u8*)p + 0x14));
                localVector[0] = attackDir[0];
                localVector[1] = attackDir[1];
                localVector[2] = attackDir[2];

                if (gBossType >= 0) {
                    adjusted = ModifyPlayerDpos(p, targetDir, localVector, targetDistance, 0.03f, p->atts_damagetype, item, (u32)target);
                    projectileHeight = 0.0f;
                    missileVelocity[0] = localVector[0] * adjusted;
                    missileVelocity[1] = localVector[1] * adjusted;
                    missileVelocity[2] = localVector[2] * adjusted;
                    CalcTargetDir(missileVelocity, 50.0f,
                                  0.02f, projectileHeight,
                                  projectileHeight);
                } else {
                    adjusted = ModifyPlayerDpos(p, targetDir, localVector, targetDistance, 0.03f, p->atts_damagetype, item, (u32)target);
                    projectileHeight = 10.0f;
                    missileVelocity[0] = localVector[0] * adjusted;
                    missileVelocity[1] = localVector[1] * adjusted;
                    missileVelocity[2] = localVector[2] * adjusted;
                    CalcTargetDir(missileVelocity, 50.0f,
                                  0.02f, projectileHeight,
                                  (-0.5f));
                }

                if ((p->flags & 0x80) != 0) {
                    StartFamiliarFireBall(4, index, hit, missileVelocity,
                                35.0f, 10.0f,
                                projectileHeight);
                } else {
                    f32 shotSpeed =
                        (f32)(0.1 *
                              (f32)(p->level - 25) +
                              2.5);
                    StartFamiliarFireBall(index, index, hit,
                                missileVelocity, 35.0f,
                                shotSpeed, projectileHeight);
                }
            }
            SV(p)->act_bits = p->act_bits & ~0x10000000;
        }

        /* Target +0x3824: low-byte melee/target resolution. */
        if ((p->act_bits & 0xFF) != 0) {
            if ((p->act_bits & 0xFE) != 0) {
                f32 damage = p->stat_damage;
                u32 damageFlags = p->atts_damagetype;
                f32 hitRange;
                s32 critterIndex;
                u8* enemy;

                if (p->collision_item == NULL && !ctl->joymag) {
                    hit[0] = (f32)(targetDir[0] *
                                   (2.0 * p->col_radius) +
                                   oldpos[0]);
                    hit[1] = (f32)(targetDir[1] *
                                   (2.0 * p->col_radius) +
                                   oldpos[1]);
                    hit[2] = (f32)(targetDir[2] *
                                   (2.0 * p->col_radius) +
                                   oldpos[2]);
                    PlayerCollideEnemies(p, oldpos, hit, NULL, 0,
                                         NULL, radius, height);
                }

                targetDistance = PlayerGetTarget(
                    p, to, targetDir, attackDir, &item, &target);
                if (item >= 0x10000) {
                    critterIndex = item & 0xFFFF;
                    enemy = NULL;
                } else if (item >= 0) {
                    enemy = (u8*)gEnemies + item * 916;
                    critterIndex = -1;
                } else {
                    critterIndex = -1;
                    enemy = NULL;
                }

                if ((p->act_bits & 0xF0) != 0) {
                    damage *= 3.0;
                    p->power_target -= p->powsub;
                    p->powsub = 0.0f;
                    damageFlags |= 0x20;
                } else if ((p->act_bits & 4) != 0) {
                    damageFlags |= 0x10;
                    damage *= 2.0;
                } else if ((p->act_bits & 8) != 0 &&
                           enemy != NULL &&
                           (f64)PF(enemy, 0x23C, f32) <= 2.0) {
                    damageFlags |= 0x20;
                }

                if ((p->act_bits & 2) != 0) {
                    hitRange = (f32)(1.0 + (1.0 + radius));
                } else {
                    hitRange = (f32)(2.0 + radius);
                }
                to[0] = oldpos[0] + targetDir[0] *
                                      (f32)(2.0 + radius);
                to[1] = oldpos[1] + targetDir[1] *
                                      (f32)(2.0 + radius);
                to[2] = oldpos[2] + targetDir[2] *
                                      (f32)(2.0 + radius);

                if (targetDistance < hitRange) {
                    if (item >= 0) {
                        if (critterIndex >= 0) {
                            u8* critter =
                                (u8*)gCritterPool + critterIndex * 2784;
                            hit[0] = PF(critter, 0x5C, f32);
                            hit[1] = PF(critter, 0x60, f32);
                            hit[2] = PF(critter, 0x64, f32);
                        } else {
                            hit[0] = PF(enemy, 0x54, f32);
                            hit[1] = PF(enemy, 0x58, f32);
                            hit[2] = PF(enemy, 0x5C, f32);
                        }
                        if (FastWallCollide(oldpos, hit, NULL, 0) == 0) {
                            s32 damaged = PlayerMotion_DamageTarget(
                                p, item, damageFlags, to, 1,
                                damage, 0.0f);
                            if (enemy == NULL ||
                                (f64)PF(enemy, 0x23C, f32) >
                                    2.0) {
                                p->fall_frames +=
                                    damaged != 0 ? 3 : 1;
                                p->fall_time = gGameTime;
                            }
                        }
                    } else if (target != NULL) {
                        PlayerMotion_HitTarget(p, target, damage,
                                               damageFlags);
                    } else if (optionsAudioAndPrefs30[7] == 2) {
                        PlayerMotion_FindClosestPlayer(p, targetDir,
                                                       damageFlags,
                                                       damage);
                    }
                }
            }

            if ((p->act_bits & 1) != 0) {
                p->combo_fade = gGameTime;
                if ((p->flags & 0x400) != 0) {
                    SV(p)->act_bits = p->act_bits | 0x20000000;
                }
            }
            SV(p)->act_bits = p->act_bits & ~0xFFU;
        }

        /* Target +0x3B80: missile powerup byte. */
        if ((p->act_bits & 0xFF00) != 0) {
            s32 missileMode = 1;
            u32 missileFlags = p->atts_damagetype;
            f32 missileDamage;
            f32 missileScale;

            if ((p->act_bits & 0x6000) != 0) {
                missileDamage = 0.06f;
                missileMode = 0;
                missileScale = 1.0f;
            } else if ((p->act_bits & 0x1000) != 0) {
                missileFlags |= 0x02000010;
                missileDamage = 0.06f;
                missileScale = 2.0f;
                missileMode = 2;
            } else if ((p->act_bits & 0x800) != 0) {
                missileDamage = 0.0f;
                if (player_get_powerup_state(p, 5, 0x00100000, 1.0f) != 0) {
                    if (gBossType >= 0) {
                        missileScale = 1.5f;
                    } else {
                        missileScale = 2.0f;
                    }
                    missileFlags |= 0x00100000;
                } else {
                    missileScale = 1.0f;
                }
                missileMode = 0;
            } else {
                missileDamage = gGameTime - p->combo_fade;
                missileDamage = missileDamage - 0.27;
                if ((f64)missileDamage < 0.0) {
                    missileDamage = 0.0f;
                }
                if ((f64)missileDamage > 0.1) {
                    missileDamage = 0.1f;
                }
                missileScale = 1.0f;
            }

            {
                f32 adjusted = ModifyPlayerDpos(p, targetDir, attackDir, targetDistance, missileDamage, missileFlags, item, (u32)target);
                PlayerStartMissile((u8*)p, attackDir, missileFlags,
                                   missileMode, adjusted, missileScale);
            }
            if ((p->flags & 0x8000) != 0) {
                AudioGauntletL(index);
            } else if ((p->flags & 0x4000) != 0) {
                AudioGauntletR(index);
            } else {
                AudioPlayerEatSFX(index);
            }
            SV(p)->act_bits = p->act_bits & ~0xFF00U;
            SV(p)->act_bits = p->act_bits | 0x10000000;
        }

        /* Target +0x3CE4: magic-player and potion magic triggers. */
        if ((p->act_bits & 0x10000) != 0) {
            s32 effect;
            if ((effect = StartMagicPlayerFX(gZeroVector)) >= 0) {
                if (p->lhand != NULL) {
                    MBNodeSetParent(
                        Effects[effect].node,
                        p->lhand);
                }
                MBTreeSetFlags(Effects[effect].node,
                               0x04000000, 0);
            }
            SV(p)->act_bits = p->act_bits & ~0x10000U;
        }

        if ((p->act_bits & 0x60000) != 0) {
            if (p->quest_state == 0 &&
                (gBossRuneState <= 0 || gBossRuneState >= 5)) {
                s32 magicMode;
                if ((p->act_bits & 0x40000) != 0) {
                    magicMode = (ctl->levels & 0x10000) != 0 ? 3 : 2;
                } else if ((p->start_magic & 2) != 0) {
                    magicMode = 1;
                    AudioTurboDefense(p->index);
                } else {
                    magicMode = 0;
                }

                if (p->numpotions > 0) {
                    p->numpotions--;
                    start_magic(index, (f32*)(motion + 0x30),
                                p->potion_type[p->numpotions],
                                magicMode, 1.0f);
                } else {
                    start_magic(index, (f32*)(motion + 0x30),
                                0, magicMode, 1.0f);
                }
                p->start_magic = 128;
            }
            SV(p)->act_bits = p->act_bits & ~0x60000U;
        }

        {
            f32 newYaw;
            f32 deltaYaw;
            f32 turnStep;
            s32 grabKind;

            p->prev_pos[0] = *(f32*)(motion + 0x30);
            p->prev_pos[1] = *(f32*)(motion + 0x34);
            p->prev_pos[2] = *(f32*)(motion + 0x38);
            *(f32*)(motion + 0x30) += dpos[0];
            *(f32*)(motion + 0x34) += dpos[1];
            *(f32*)(motion + 0x38) += dpos[2];

            if ((f64)(dpos[0] * dpos[0] + dpos[1] * dpos[1] +
                      dpos[2] * dpos[2]) > 0.0001) {
                p->hud_flags |= 1;
            }

            if (hitKind != 0 && p->timer_reflect <= 0) {
                f32 yaw;
                if (hitKind == 2) {
                    NormalVector2D(reflection);
                    ReflectVector2D((f32*)(motion + 0x20), reflection, hit);
                    { f32 tz_ = hit[2]; yaw = atan2(hit[0], tz_); }
                } else {
                    yaw = (f32)(2.3561944905 + p->move_yaw);
                }
                newYaw = PlayerMotion_WrapAngle(yaw);
                p->move_yaw = newYaw;
                p->timer_reflect = 10;
            } else {
                turnStep = (f32)(15.70796327 * gClockFrameStep *
                                 p->turn_mul);
                {
                    f64 d = heading - controlYaw;
                    if (d > 3.141592654) {
                        d = d - 6.283185308;
                    } else if (d <= (-3.141592654)) {
                        d = 6.283185308 + d;
                    }
                    deltaYaw = (f32)d;
                }
                if (deltaYaw > turnStep) {
                    newYaw = controlYaw + turnStep;
                } else if (deltaYaw < -turnStep) {
                    newYaw = controlYaw - turnStep;
                } else {
                    newYaw = heading;
                }
                if ((u32)(motionType - 34) <= 1) {
                    p->move_yaw = heading;
                } else {
                    p->move_yaw = newYaw;
                }
            }

            {
                if ((f64)fabsf_param(p->angles[1] - newYaw) > 0.0001) {
                    p->hud_flags |= 1;
                }
            }
            p->angles[1] = newYaw;
            CreateYPRMatrix((f32*)((u8*)p + 0x14), p->angles);

            {
                if (p->floor_cur > p->floor_base) {
                    PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                    PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                    PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                    PF(p->shadow, 0x34, f32) =
                        (f32)(0.1 + p->floor_cur);
                    MBTreeSetAltTex(p->shadow, -2,
                                    gSplashTex, 1);
                    MBTreeClearFlags(p->shadow, 2, 0);
                } else {
                    PF(p->shadow, 0x30, f32) = *(f32*)(motion + 0x30);
                    PF(p->shadow, 0x34, f32) = *(f32*)(motion + 0x34);
                    PF(p->shadow, 0x38, f32) = *(f32*)(motion + 0x38);
                    PF(p->shadow, 0x34, f32) =
                        (f32)(0.1 + p->floor_base);
                    MBTreeSetAltTex(p->shadow, -1, 0, 1);
                    MBTreeClearFlags(p->shadow, 2, 0);
                }
            }

            if ((p->flags & 1) != 0) {
                u8* root = (u8*)p->atree_root;
                PF(PF(root, 0, void*), 0x34, f32) =
                    (f32)(1.5 + PF(PF(root, 0x1C, u8*), 0x64, f32));
            } else {
                u8* root = (u8*)p->atree_root;
                PF(PF(root, 0, void*), 0x34, f32) =
                    PF(PF(root, 0x1C, u8*), 0x64, f32);
            }

            if ((p->grab_flags & 3) != 0) {
                s32 kind;
                s32 variant;
                if (p->floor_cur > p->floor_base) {
                    kind = 4;
                } else if ((p->shield_flags & 0x10000) != 0) {
                    kind = 3;
                } else if ((SV(p)->floor_flags & 8) != 0) {
                    kind = 2;
                } else {
                    kind = 0;
                }
                variant = (p->grab_flags & 2) ? 1 : 0;
                if ((p->flags & 1) == 0) {
                    AudioWalk(index, variant, kind);
                }
                p->grab_flags &= ~3;
            }

player_motion_grab_update:
            if ((p->flags & 0x400) != 0 &&
                p->grab_partner == NULL) {
                grabKind = -1;
            } else {
                grabKind = p->char_type;
            }
            stickAngle = p->atree_frame;

            switch (p->action) {
            case 88:
            case 89:
                if (p->grab_pending != NULL) {
                    p->grab_partner = p->grab_pending;
                    PF(p->grab_partner, 0x964, s16) |= 0x10;
                    p->grab_partner->grab_partner = p;
                    p->grab_pending = NULL;
                    p->power_target -= p->powsub;
                    p->powsub = 0.0f;
                }
                break;
            default:
                p->grab_pending = NULL;
                break;
            }

            switch (grabKind) {
            case 2:
            case 5:
            case 6:
            case 7:
                switch (p->action) {
                case 88:
                case 89:
                    if (p->grab_partner != NULL &&
                        (PF(p->grab_partner, 0x964, s16) & 0x20) == 0) {
                        PlayerSetGrabbed(p->grab_partner,
                                         p->grab_node, NULL);
                        goto player_motion_grab_done;
                    }
                    if (grabKind != 7) {
                        goto player_motion_grab_done;
                    }
                    break;
                default:
                    break;
                }
                if (p->grab_partner != NULL &&
                    (PF(p->grab_partner, 0x964, s16) & 0x10) != 0) {
                    if ((PF(p->grab_partner, 0x964, s16) & 0x20) != 0) {
                        PlayerUnsetGrabbed(p->grab_partner, 1);
                    }
                    PF(p->grab_partner, 0x964, s16) &= ~0x10;
                    PF(p->grab_partner, 0x6B8, Player*) = NULL;
                    p->grab_partner = NULL;
                }
                break;

            case 1:
            case 3:
                switch (p->action) {
                case 88:
                case 89: {
                    Player* partner = p->grab_partner;
                    if (partner != NULL && (p->hud_flags & 0x20) == 0) {
                        PlayerFacePlayer(p, partner);
                        PlayerSetGrabbed(p, p->grab_partner->grab_node,
                                         NULL);
                    }
                    break;
                }
                default:
                    if (p->grab_partner != NULL &&
                        (PF(p->grab_partner, 0x964, s16) & 0x10) != 0) {
                        if ((p->hud_flags & 0x20) != 0) {
                            PlayerUnsetGrabbed(p, 1);
                        }
                        PF(p->grab_partner, 0x964, s16) &= ~0x10;
                        PF(p->grab_partner, 0x6B8, Player*) = NULL;
                        p->grab_partner = NULL;
                    }
                    break;
                }
                break;

            case 0:
                switch (p->action) {
                case 88:
                    if (stickAngle < 30.0f) {
                        if (p->grab_partner != NULL &&
                            (PF(p->grab_partner, 0x964, s16) & 0x20) == 0) {
                            PlayerSetGrabbed(p->grab_partner,
                                             p->grab_node, NULL);
                            PF(p->grab_partner, 0x8FC, f32) = gGameTime;
                        }
                        break;
                    }
                    /* fall through */
                case 89:
                default:
                    if (p->grab_partner != NULL) {
                        if ((PF(p->grab_partner, 0x964, s16) & 0x10) != 0) {
                            if ((PF(p->grab_partner, 0x964, s16) & 0x20) != 0) {
                                PlayerUnsetGrabbed(p->grab_partner, 0);
                            }
                            PF(p->grab_partner, 0x964, s16) &= ~0x10;
                            PF(p->grab_partner, 0x964, s16) |= 0x40;
                            p->timer_move = 240;
                        }
                        if ((PF(p->grab_partner, 0x964, s16) & 0x40) != 0 &&
                            p->timer_move <= 0) {
                            PF(p->grab_partner, 0x964, s16) &= ~0x40;
                            PF(p->grab_partner, 0x6B8, Player*) = NULL;
                            p->grab_partner = NULL;
                            p->hud_flags &= ~0x80;
                        }
                    }
                    break;
                }
                break;

            case 4:
                switch (p->action) {
                case 88: {
                    Player* partner = p->grab_partner;
                    if (partner != NULL && (p->hud_flags & 0x20) == 0) {
                        PlayerFacePlayer(p, partner);
                        PlayerSetGrabbed(p, p->grab_partner->grab_node,
                                         NULL);
                        p->hud_flags |= 0x80;
                        PF(p->grab_partner, 0x8FC, f32) = gGameTime;
                    }
                    p->timer_move = 240;
                    break;
                }
                case 89:
                case 90:
                default:
                    if (p->grab_partner != NULL) {
                        if ((PF(p->grab_partner, 0x964, s16) & 0x10) != 0) {
                            PF(p->grab_partner, 0x964, s16) &= ~0x10;
                            PF(p->grab_partner, 0x964, s16) |= 0x40;
                        } else if ((PF(p->grab_partner, 0x964, s16) & 0x40) != 0 &&
                                   p->timer_move <= 0) {
                            if ((p->hud_flags & 0x20) != 0) {
                                PlayerUnsetGrabbed(p, 0);
                            }
                            PF(p->grab_partner, 0x964, s16) &= ~0x40;
                            p->hud_flags &= ~0x80;
                            PF(p->grab_partner, 0x6B8, Player*) = NULL;
                            p->grab_partner = NULL;
                        }
                    }
                    break;
                }
                break;

            default:
                break;
            }

player_motion_grab_done:
            if (p->quest_state < 2) {
                s32 sfx1 = -1;
                s32 sfx2 = -1;
                s32 comboMode = 0;

                switch (p->action) {
                case 60:
                    sfx1 = *(s16*)(gPlyrData[index] + 18);
                    break;
                case 35:
                    sfx1 = *(s16*)(gPlyrData[index] + 12);
                    break;
                case 37:
                    sfx1 = *(s16*)(gPlyrData[index] + 16);
                    break;
                case 99:
                    sfx1 = *(s16*)(gPlyrData[index] + 20);
                    break;
                case 84:
                    sfx1 = *(s16*)(gPlyrData[index] + 14);
                    break;
                case 86:
                    sfx1 = *(s16*)(gPlyrData[index] + 22);
                    break;
                case 87:
                    sfx1 = *(s16*)(gPlyrData[index] + 24);
                    sfx2 = *(s16*)(gPlyrData[index] + 26);
                    break;
                case 88:
                    sfx1 = *(s16*)(gPlyrData[index] + 28);
                    comboMode = 1;
                    break;
                case 90:
                    sfx1 = *(s16*)(gPlyrData[index] + 30);
                    break;
                case 123:
                    sfx1 = *(s16*)(gPlyrData[index] + 34);
                    break;
                }

                if (comboMode == 1) {
                    if (stickAngle >= 0.0f && p->combo_cd < 0.0f) {
                        if (p->char_type == 4 || p->char_type == 7) {
                            hit[0] = p->beacon_pos[0] + p->anchor_pos[0];
                            hit[1] = p->beacon_pos[1] + p->anchor_pos[1];
                            hit[2] = p->beacon_pos[2] + p->anchor_pos[2];
                            StartComboFX(hit, PF(p, 4, s32),
                                         PF(p->grab_partner, 4, s32));
                        } else {
                            StartComboFX(p->col_pos, PF(p, 4, s32),
                                         PF(p->grab_partner, 4, s32));
                        }
                    }
                } else if (comboMode >= 2 && stickAngle >= 0.0f &&
                           p->combo_cd < 0.0f) {
                    f32 scale =
                        (f32)(1.0 + (f32)(comboMode - 2));
                    s32 effect = StartComboFX(p->col_pos, -1,
                                              PF(p, 4, s32));
                    Effects[effect].flags = 552;
                    SfxSetDamage(p->stat_damage * scale,
                                 (f32)(2.0 * scale), 0.0f,
                                 effect, 32, p->index + 1);
                }

                if (sfx1 >= 0) {
                    PlyrSfxDoDamage((u8*)p, sfx1, p->combo_cd, stickAngle, (u8*)p->grab_partner, NULL);
                }
                if (sfx2 >= 0) {
                    PlyrSfxDoDamage((u8*)p, sfx2, p->combo_cd, stickAngle, (u8*)p->grab_partner, NULL);
                }
            }
            p->combo_cd = stickAngle;
        }
    }
}


/* 0x80086470 - advance the player's queued knockback: dispatch on the hit-type
 * flag bits to a reaction code + velocity impulse, retarget the facing angle
 * for the strong reactions, spawn the skin FX, then clear the queue.  Returns
 * the reaction code the motion driver acts on. */
#pragma opt_propagation off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_propagation reset



/* 0x80086C78 - pick p's current melee target: start from the incoming
 * *outId/*outObj, validate/replace it through the critter/enemy/boss
 * eligibility probes (range + facing dot), run the closest_enemy /
 * CritterLineCollide / closest_generator sweeps, then the versus-mode player scan.
 * If nothing survived, fall back to the lunge-direction vector.  Returns the
 * winning distance (limit when no target).  The `flag` local is 0 on every
 * retail path; the boss-id block under it is dead but shipped. */
#pragma opt_lifetimes off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_lifetimes reset


















#undef STUB
#pragma pop

/* ===== auto/text_80085FA0.c ===== */
#pragma push
#pragma exceptions on


static inline f32 fabs_inline(f32 x) {
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

#pragma push
#pragma optimize_for_size on
f32 ModifyPlayerDpos(Player *arg0, f32 *a, f32 *b, f32 farg0, f32 farg1, u32 flags, s32 arg4, u32 arg5) {
    f32 dot;
    f32 len;
    f32 y;

    dot = a[0] * b[0] + a[2] * b[2];
    len = fqdist(b[0], b[2]);
    y = arg0->floorslope;
    if (y > 0.707) {
        y = 0.707f;
    }
    if ((arg0->floor_surf & 8) && y > 0.0f && y < 0.5) {
        y = 0.5f;
    }
    if (arg0->char_type == 4) {
        y += 0.2;
    }
    if (dot < 0.866 * len || (flags & 0x100000)) {
        b[0] = a[0];
        b[2] = a[2];
        b[1] = y;
    } else if (arg4 >= 0 || arg5 != 0) {
        if (b[1] > 0.0f) {
            b[1] *= 1.2;
        }
        if (fabs_inline(y) > fabs_inline(b[1])) {
            b[1] = 0.5 * (b[1] + y);
        }
    } else {
        f32 s = smallsqrt(1.0f - y * y);
        b[0] *= s;
        b[2] *= s;
        b[1] = y;
    }
    if (b[1] < 0.0f) {
        b[1] *= 0.5;
    }
    NormalVector(b);
    if (b[1] > 0.866) {
        b[0] = a[0];
        b[1] = a[1];
        b[2] = a[2];
    }
    return 200.0 * farg1 + 15.0;
}
#pragma pop
#pragma pop

/* ===== auto/text_8008619C.c ===== */
#pragma push
/* Functions from 0x8008619C to 0x800862DC, found by decomp-toolkit. */
#include "common.h"

int PlayerMotion_ClipDpos(Player *self, s32 unused, f32 *vel, f32 *a, f32 *b) {
    s32 n = 0;
    f32 dx = b[0] - a[0];
    f32 dz = b[2] - a[2];

    if (dx > 0.0f && vel[0] < 0.0f) {
        vel[0] += dx;
        if (vel[0] > 0.0f) {
            vel[0] = 0.0f;
        }
        n = 1;
    } else if (dx < 0.0f && vel[0] > 0.0f) {
        vel[0] += dx;
        if (vel[0] < 0.0f) {
            vel[0] = 0.0f;
        }
        n = 1;
    } else {
        self->light_vel[0] += gClockFrameReciprocal * dx;
        vel[0] = 0.0f;
    }
    if (dz > 0.0f && vel[2] < 0.0f) {
        vel[2] += dz;
        if (vel[2] > 0.0f) {
            vel[2] = 0.0f;
        }
        n++;
    } else if (dz < 0.0f && vel[2] > 0.0f) {
        vel[2] += dz;
        if (vel[2] < 0.0f) {
            vel[2] = 0.0f;
        }
        n++;
    } else {
        self->light_vel[2] += gClockFrameReciprocal * (b[2] - a[2]);
        vel[2] = 0.0f;
    }
    return n;
}
#pragma pop

/* ===== auto/text_800862DC.c ===== */
#pragma push
#pragma optimize_for_size on
void PlayerMotion_FloorFX(Player *arg0, WorldObj *arg1, f32 *arg2, f32 *arg3)
{
    f32 dir[3];
    u32 flags;

    flags = WorldObjGetAllFlags(arg1);
    if (!(flags & 0xF0000)) {
        return;
    }
    if ((flags & 0x02000000) && !(flags & 0x08000000)) {
        return;
    }
    if (arg0->pmotion >= 0x1F) {
        return;
    }
    if (gGameTime < arg0->floor_fx_time) {
        return;
    }
    dir[0] = arg2[0] - arg3[0];
    dir[1] = 0.0f;
    dir[2] = arg2[2] - arg3[2];
    NormalVector2D(dir);
    switch ((s32)flags & 0xF0000) {
    case 0x10000:
    case 0x60000:
    default:
        arg0->floor_fx_time = 1.0 + gGameTime;
        damage_player(arg0->index, 5.0f, 1, 0, NULL);
        break;
    case 0x20000:
        damage_player(arg0->index, 10.0f, 1, 0x10, dir);
        arg0->floor_fx_time = 1.0 + gGameTime;
        break;
    case 0x30000:
    case 0x40000:
    case 0x50000:
        arg0->floor_fx_time = 1.0 + gGameTime;
        damage_player(arg0->index, 15.0f, 1, 0x20, dir);
        AudioWorldHitPlyr(arg0->effectpos);
        break;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80086470.c ===== */
#pragma push
#pragma exceptions on





#pragma optimize_for_size on
s32 PlayerKnockback(Player *obj, f32 *out, f32 facing) {
    s32 ret = 0;
    u32 prev;
    u32 flags;
    f32 k;
    f32 angle;
    f32 diff;
    f64 d;

    if (obj->hit_force[1] > 0.0) {
        obj->hit_force[1] = 0.0f;
    }
    prev = obj->pdamagetype;
    obj->pdamagetype = obj->damagetype;
    if (obj->damagetype & 0x4000) {
        obj->damagetype &= 0x4000;
        return 0x12C;
    }
    if (obj->damagetype & 0x8000) {
        obj->damagetype &= 0x8000;
        if (!(prev & 0x8000)) {
            obj->vel[0] = obj->hit_force[0];
            obj->vel[1] = obj->hit_force[1];
            obj->vel[2] = obj->hit_force[2];
        }
        return 0x12D;
    }
    if (prev & 0x8000) {
        damage_player(obj->index, obj->hit_damage, 1, 0, NULL);
        obj->hit_damage = 0.0f;
    }
    if (obj->shield_flags & 0x10000) {
        obj->hit_damage = 0.0f;
        obj->damagetype = 0;
        return 0;
    }
    flags = obj->damagetype;
    if (flags & 0x4000000) {
        ret = 200;
    }
    if (obj->hit_damage > 1.0f) {
        if (flags & 0x10000) {
            ret = 30;
            k = 100.0f;
            obj->vel[0] += obj->hit_force[0] * k;
            obj->vel[1] += obj->hit_force[1] * k;
            obj->vel[2] += obj->hit_force[2] * k;
        } else if (flags & 0x40) {
            ret = 20;
            k = 100.0f;
            obj->vel[0] += obj->hit_force[0] * k;
            obj->vel[1] += obj->hit_force[1] * k;
            obj->vel[2] += obj->hit_force[2] * k;
        } else if (flags & 0x120) {
            ret = 20;
            k = (obj->flags & 0x400) ? 80.0 : 32.0;
            obj->vel[0] += obj->hit_force[0] * k;
            obj->vel[1] += obj->hit_force[1] * k;
            obj->vel[2] += obj->hit_force[2] * k;
        } else if (flags & 0x10) {
            ret = 10;
            k = 16.0f;
            obj->vel[0] += obj->hit_force[0] * k;
            obj->vel[1] += obj->hit_force[1] * k;
            obj->vel[2] += obj->hit_force[2] * k;
        } else if (flags & 0x2000) {
            ret = 3;
        } else if (flags & 0x80) {
            ret = 2;
        } else {
            ret = 1;
        }
        if (ret >= 10) {
            angle = atan2_inline(obj->hit_force[0], obj->hit_force[2]);
            diff = angle - facing;
            if (diff > 3.141592654) {
                d = diff - 6.283185308;
            } else if (diff <= (-3.141592654)) {
                d = 6.283185308 + diff;
            } else {
                d = diff;
            }
            if (fabsf_inline(d) > 1.570796327) {
                ret++;
                angle += 3.141592654;
            }
            if (angle > 3.141592654) {
                d = angle - 6.283185308;
            } else if (angle <= (-3.141592654)) {
                d = 6.283185308 + angle;
            } else {
                d = angle;
            }
            *out = d;
        }
        prev = obj->damagetype;
        if (!(prev & 0x1000000)) {
            AddPlayerHitCol(obj->col_pos, prev, 0);
        }
        SetSkinFX(&obj->skinfx_timer, gWhiteTex, 1, 1, 1.0f);
    } else if (flags & 0x80) {
        ret = 2;
    }
    obj->hit_force[0] = 0.0f;
    obj->hit_force[1] = 0.0f;
    obj->hit_force[2] = 0.0f;
    obj->hit_damage = 0.0f;
    obj->damagetype = 0;
    return ret;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800867F0.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void PlayerMotion_FindClosestPlayer(Player *self, f32 *dir, s32 arg2, f32 farg0) {
    f32 v[4];
    s32 i;
    s32 best_i;
    Player *p;
    f32 best;
    f32 d;
    f32 unused[1];

    best = 2.0 + self->col_radius;
    best_i = -1;
    for (i = 0; i < 4; i++) {
        p = &gPlayers[i];
        if (p != self && p->state == 1) {
            v[0] = p->pos[0] - self->pos[0];
            v[1] = p->pos[1] - self->pos[1];
            v[2] = p->pos[2] - self->pos[2];
            d = NormalVector(v);
            if (!(v[0] * dir[0] + v[1] * dir[1] + v[2] * dir[2] < 0.707)) {
                d = d - p->col_radius;
                if (!(d >= best)) {
                    best = d;
                    best_i = i;
                }
            }
        }
    }
    if (best_i >= 0) {
        damage_player(best_i, farg0, 2, arg2, v);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80086924.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void PlayerMotion_HitTarget(Player *arg0, void *arg1, f32 range, s32 arg2) {
    f32 pos[3];
    f32 dist;
    void *obj;
    s32 type;
    s32 exact;

    if (0.0f == range) {
        range = arg0->stat_damage;
    }
    if (arg1 != NULL) {
        pos[0] = *(f32 *)((u8 *)arg1 + 0x44);
        pos[1] = *(f32 *)((u8 *)arg1 + 0x48);
        pos[2] = *(f32 *)((u8 *)arg1 + 0x4C);
        pos[1] += 3.0;
        dist = DamageItem(arg1, arg2, arg0->index, range);
        exact = (dist == 0.0) ? 1 : 0;
        if (dist >= 0.0) {
            PlayerDamagedItem(arg0, arg1, exact);
            obj = *(void **)arg1;
            type = *(s32 *)obj;
            if (type == 3) {
                show_path_cancel = 1;
            } else if (type == 10) {
                if (*(s8 *)((u8 *)obj + 0x28) == 0) {
                    msgPost(0x14, arg0->index, pos);
                }
                show_path_cancel = 1;
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80086A24.c ===== */
#pragma push
#pragma exceptions on

typedef struct {
    u8 pad0[0xB4];
    s32 state;
    u8 padB8[0x200 - 0xB8];
    f32 health;
    u8 pad204[0x2B8 - 0x204];
    f32 fxhittime_player[1];
} EnemyDamageTargetView;



#pragma optimize_for_size on
s32 PlayerMotion_DamageTarget(Player *arg0, s32 arg1, s32 arg2, f32 *arg3, s32 arg4, f32 speed, f32 delay) {
    EnemyDamageTargetView *obj;
    EnemyDamageTargetView *ent;
    s32 ret = -1;
    s32 type;
    f32 vec[5];

    if (arg1 >= 0x10000) {
        obj = (EnemyDamageTargetView *)((u8 *)gCritterPool + (u16)arg1 * 0xAE0);
        ent = NULL;
    } else if (arg1 >= 0) {
        ent = (EnemyDamageTargetView *)((u8 *)gEnemies + arg1 * 0x394);
        obj = NULL;
    } else {
        return -1;
    }
    if (delay > 0.0) {
        if (ent != NULL) {
            if (gGameTime < ent->fxhittime_player[arg0->index]) {
                return -1;
            }
        } else if (obj != NULL) {
            if (CritterNoHit(obj, arg0->index + 1) != 0) {
                return -1;
            }
        }
    }
    if (0.0f == speed) {
        speed = arg0->stat_damage;
    }
    if (arg0->flags & 0x100) {
        speed *= 2.0;
    }
    vec[0] = arg0->mat[8];
    vec[1] = arg0->mat[9];
    vec[2] = arg0->mat[10];
    vec[1] = 0.05 * speed;
    if (vec[1] > 2.0) {
        vec[1] = 2.0f;
    }
    if (ent != NULL) {
        s32 t = ent->state;
        type = t;
        if (ent->health > 0.0 && (t == 1 || t == 6)) {
            ret = damage_enemy(ent, speed, arg0->index, arg2, arg3, vec, 1);
        }
        if (ret >= 0) {
            PlayerDamagedEnemy(arg0, ent, type, ret, arg4);
        }
        if (delay > 0.0) {
            ent->fxhittime_player[arg0->index] = gGameTime + delay;
        }
    } else if (obj != NULL) {
        ret = CritterDamage(obj, speed, arg0->index, arg2, arg3, vec, 1);
        if (delay > 0.0) {
            CritterSetFxHitTime(delay, obj, arg0->index + 1);
        }
    }
    return ret;
}
#pragma pop

/* ===== auto/text_80086C78.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
f32 PlayerGetTarget(Player *self, f32 *pos, f32 *dir, f32 *out, int *hitp, u8 **itemp) {
    s32 force;
    f32 best;
    f32 range;
    f32 cone;
    f32 dist;
    f32 pad[4];
    f32 vec[3];
    s32 hit;
    u8 *item;
    f32 tpos[3];
    u8 unused[0xC];
    u8 *e;
    u8 *p;
    s32 i;

    hit = *hitp;
    force = FALSE;
    item = itemp != NULL ? *itemp : NULL;
    range = 30.0f;
    best = range;
    if (gBossObj != NULL) {
        range = 200.0f;
        best = range;
    }
    if (hit >= 0x10000) {
        e = (u8 *)gCritterPool + (u16)hit * 0xAE0;
        tpos[0] = *(f32 *)(e + 0x5C);
        tpos[1] = *(f32 *)(e + 0x60);
        tpos[2] = *(f32 *)(e + 0x64);
        best = CritterLineRootColSub((Critter *)e, pos, dir, 0.707f, 0.0f, out);
    } else if (hit >= 0) {
        e = (u8 *)gEnemies + hit * 0x394;
        if (*(s32 *)e != 0x1F) {
            tpos[0] = *(f32 *)(e + 0x54);
            tpos[1] = *(f32 *)(e + 0x58);
            tpos[2] = *(f32 *)(e + 0x5C);
            out[0] = tpos[0] - pos[0];
            out[1] = tpos[1] - pos[1];
            out[2] = tpos[2] - pos[2];
            best = NormalVector(out) - *(f32 *)(e + 0x238);
            if (best > 0.0f || *(s32 *)e == 0x1E) {
                if (out[0] * dir[0] + out[1] * dir[1] + out[2] * dir[2] < 0.5f) {
                    best = range;
                } else {
                    force = FALSE;
                }
            } else {
                force = FALSE;
            }
        }
    }
    if (best >= range && item != NULL && *(s8 *)(item + 0xCF) >= 0) {
        out[0] = *(f32 *)(item + 0x54) - pos[0];
        out[1] = *(f32 *)(item + 0x58) - pos[1];
        out[2] = *(f32 *)(item + 0x5C) - pos[2];
        best = NormalVector2D(out) - *(f32 *)(*(u8 **)item + 0xC);
        if (out[0] * dir[0] + out[1] * dir[1] + out[2] * dir[2] < 0.707f) {
            best = range;
        } else {
            force = FALSE;
        }
    }
    if (best >= range) {
        if (optionsAudioAndPrefs30[5] >= 1) {
            cone = 0.707f;
        } else {
            cone = 0.5f;
        }
        best = closest_enemy(cone, range, pos, dir, out, &hit, (s32)self->stat_armor);
        p = (u8 *)CritterLineCollide(pos, dir, cone, range, vec, &dist);
        if (p != NULL && dist < best) {
            if (*(u32 *)(p + 4) == 0) {
                FatalError("Ack!", 0x800000);
            }
            best = dist;
            out[0] = vec[0];
            out[1] = vec[1];
            out[2] = vec[2];
            hit = *(s16 *)p | 0x10000;
        }
        dist = closest_generator(pos, dir, vec, &item, cone, range);
        if (dist < best) {
            best = dist;
            out[0] = vec[0];
            force = FALSE;
            out[1] = vec[1];
            out[2] = vec[2];
            hit = -1;
        }
    }
    if (optionsAudioAndPrefs30[7] == 2 && best >= range) {
        for (i = 0; i < 4; i++) {
            p = (u8 *)gPlayers + i * 0x335C;
            if (p != (u8 *)self && *(s32 *)(p + 0xE8) == 1) {
                out[0] = *(f32 *)(p + 0x44) - pos[0];
                out[1] = *(f32 *)(p + 0x48) - pos[1];
                out[2] = *(f32 *)(p + 0x4C) - pos[2];
                dist = NormalVector(out);
                if (out[0] * dir[0] + out[1] * dir[1] + out[2] * dir[2] < 0.707f) {
                    continue;
                }
                dist -= *(f32 *)(p + 0x850);
                if (dist >= best) {
                    continue;
                }
                best = dist;
            }
        }
    }
    if (force) {
        if (hit < 0) {
            hit = *(s16 *)gBossObj | 0x10000;
        }
    } else if (best >= range) {
        f32 dx;
        f32 dy;
        f32 dz;
        f32 len;

        hit = -1;
        dx = pos[0] - self->effectpos[0];
        dz = pos[2] - self->effectpos[2];
        dy = pos[1] - self->effectpos[1];
        len = fqdist(dx, dz);
        if (len < 0.05) {
            out[1] = 0.0f;
        } else {
            out[1] = dy / len;
        }
        out[0] = sin(self->angles[1]);
        out[2] = cos(self->angles[1]);
        NormalVector(out);
    }
    if (hit >= 0) {
        if (self->collision_item != NULL && **(s32 **)self->collision_item == 7) {
            vec[0] = tpos[0] - pos[0];
            vec[1] = tpos[1] - pos[1];
            vec[2] = tpos[2] - pos[2];
            NormalVector(vec);
            vec[0] = vec[0] * (2.0 * self->col_radius) + pos[0];
            vec[1] = vec[1] * (2.0 * self->col_radius) + pos[1];
            vec[2] = vec[2] * (2.0 * self->col_radius) + pos[2];
            dist = ItemCollSub(self->collision_item, pos, vec, NULL, self->col_radius,
                               self->col_height);
            if (dist >= 0.0) {
                hit = -1;
                best = range;
            }
        }
    }
    if (hitp != NULL) {
        *hitp = hit;
    }
    if (itemp != NULL) {
        *itemp = item;
    }
    return best;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80087280.c ===== */
#pragma push
#pragma exceptions on

typedef struct TransporterVec3 {
    f32 x, y, z;
} TransporterVec3;

static inline void TransporterVec3_Copy(TransporterVec3 *dst, TransporterVec3 *src) {
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
}

static inline void *fn_80087280_Ground(TransporterVec3 *pos, f32 radius) {

    return FloorCollide((f32 *)pos, NULL, 0, 1, radius, 4.0f, (-10.0f));
}

#pragma optimize_for_size on
s32 DoTransporter(Player *arg0, f32 *arg1, f32 *arg2, f32 farg0) {
    TransporterVec3 pos;
    f32 dx;
    f32 dz;
    s32 prev;
    u8 *target;

    prev = arg0->trans_count;
    if (prev > 0) {
        if ((arg0->trans_count = prev - gFrameTicks * 2) < 0) {
            arg0->trans_count = 0;
        }
        if (arg0->trans_count >= 30) {
            MBTreeSetAlpha(arg0->node, 255 - (arg0->trans_count - 30) * 255 / 30, 1);
        } else {
            MBTreeSetAlpha(arg0->node, arg0->trans_count * 255 / 29, 1);
        }
        if (prev >= 30 && arg0->trans_count < 30) {
            TransporterVec3_Copy(&pos, (TransporterVec3 *)arg0->transport_pos);
            fn_80087280_Ground(&pos, farg0);
            dx = pos.x - arg1[0];
            arg2[0] = dx;
            dz = pos.z - arg1[2];
            arg2[2] = dz;
            arg2[1] = gFloorCollisionResult.mtx[3][1] - arg0->pos[1];
            arg0->trans_away = 1;
            msgPost(9, arg0->index, arg0->col_pos);
            return 2;
        }
        return 1;
    }
    target = (u8 *)player_collis_trans(arg0);
    if (target != NULL) {
        if (arg0->trans_away <= 0) {
            TransporterVec3_Copy(&pos, (TransporterVec3 *)(target + 0x34));
            TransporterVec3_Copy((TransporterVec3 *)arg0->transport_pos, &pos);
            if (PointVisible(-farg0, (f32 *)&pos) != 0) {
                if (fn_80087280_Ground(&pos, farg0) != NULL) {
                    AudioTransport((f32 *)&pos);
                    arg0->trans_count = 60;
                }
                return 1;
            }
        }
    } else if (arg0->trans_away > 0) {
        arg0->trans_away -= 1;
    }
    return 0;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80087490.c ===== */
#pragma push
#pragma exceptions on

static inline s32 fn_80087490_check(Player *arg0) {
    if (level_exit_code != 0 && (players_must_stop != 0 || good_wiz_exit_now != 0)) {
        arg0->state = 4;
        arg0->timer_exit = 0;
        return 1;
    }
    return 0;
}

void DoExit(Player *arg0) {
    if (fn_80087490_check(arg0) || sumnerSpeechActive() || gTriggerCameraState != 0) {
        return;
    }
    if (good_wiz_exit_now != 0) {
        arg0->idle_timer += gFrameTicks;
    } else if (player_collis_exit(arg0) != 0) {
        if (players_must_stop != 0 || PlayerControl[arg0->index].joymag == 0.0) {
            arg0->idle_timer += gFrameTicks;
        }
    } else {
        arg0->idle_timer = 0;
    }
    if (arg0->idle_timer >= 6) {
        arg0->state = 4;
        arg0->timer_exit = 0;
        if (gBossType < 0 && num_live_players > 1 && wave_end_state == 0 && level_exit_code < 3) {
            msgPost(0xB, arg0->index, arg0->col_pos);
        }
    } else if (arg0->state == 4) {
        arg0->state = 1;
    }
}
#pragma pop

/* ===== auto/text_8008760C.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 PlayerCollideEnemies(Player *arg0, f32 *arg1, f32 *arg2, f32 *arg3, s32 arg4, u8 **arg5, f32 farg0, f32 farg1) {
    f32 pos[3];
    u8 *p;
    u8 *result;
    s32 resultHit;
    s32 count;
    f32 d;
    f32 best;
    s32 i;
    s32 skip;
    s32 hit;

    best = 0.0f;
    result = NULL;
    resultHit = 0;
    count = 0;
    if ((u32)(gBossType - 0x2A) <= 1) {
        StartEnemyGrid(arg2, 50.0 + farg0);
    } else {
        StartEnemyGrid(arg2, farg0);
    }
    while ((i = NextGridEnemy()) >= 0) {
        p = (u8 *)sItems + i * 0xF0;
        skip = 0;
        switch (**(s32 **)p) {
        case 1:
            if (*(u32 *)(p + 0xE8) != 0) {
                skip = 1;
            }
            break;
        case 8:
            if (!((*(s8 *)(p + 0xC8) == 2 || *(s8 *)(p + 0xC8) == 4) && (*(s16 *)(p + 0xC4) & 1))) {
                skip = 1;
            }
            break;
        }
        if (skip) {
            continue;
        }
        d = ItemCollSub(p, arg1, arg2, pos, farg0, farg1);
        if (!(d >= 0.0)) {
            continue;
        }
        hit = PlayerItemCollision(arg0, p);
        if (hit != 0) {
            if (hit == 1) {
                count++;
            }
            switch (**(s32 **)p) {
            case 10:
                break;
            case 9:
            case 11:
                arg0->special_collision_item = p;
                break;
            }
        }
        if (result == NULL || (hit != 0 && (d < best || resultHit == 0 || **(s32 **)p == 10))) {
            best = d;
            result = p;
            resultHit = hit;
            if (arg3 != NULL) {
                arg3[0] = pos[0];
                arg3[1] = pos[1];
                arg3[2] = pos[2];
            }
            if (arg4 != 0 && count != 0) {
                break;
            }
        }
    }
    if (arg4 == 0) {
        arg0->collision_item = result;
    }
    if (arg5 != NULL) {
        *arg5 = result;
    }
    return count;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80087830.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 PlayerCollidePlayers(Player *self, f32 *a, f32 *b, f32 *out, s32 first, f32 radius, f32 height) {
    f32 v1[3];
    f32 hit[3];
    f32 v2[4];
    f32 dir[3];
    Player *q;
    s32 i;
    s32 result;
    f32 best;
    f32 d;
    f32 t;

    best = 0.0f;
    result = -1;
    for (i = 0; i < 4; i++) {
        q = &gPlayers[i];
        if (i == self->index) {
            continue;
        }
        if (q->state != 1 && q->state != 4) {
            continue;
        }
        if (q->hud_flags & 0x20) {
            continue;
        }
        v1[0] = q->effectpos[0] - a[0];
        v1[1] = 0.0f;
        v1[2] = q->effectpos[2] - a[2];
        v2[0] = b[0] - a[0];
        v2[1] = 0.0f;
        v2[2] = b[2] - a[2];
        if (v1[0] * v2[0] + v1[2] * v2[2] < 0.0f) {
            continue;
        }
        if (LineCylinderCollide(q->effectpos, a, b, hit, 1, radius + q->col_radius, height) != 0) {
            d = fqdist(hit[0] - b[0], hit[2] - b[2]);
            if (result < 0 || d < best) {
                result = i;
                best = d;
            }
            if (first != 0) {
                break;
            }
        }
    }
    if (result >= 0) {
        q = &gPlayers[result];
        dir[0] = b[0] - q->effectpos[0];
        dir[1] = 0.0f;
        dir[2] = b[2] - q->effectpos[2];
        d = fqdist(dir[0], dir[2]);
        if (d > 0.001) {
            t = (radius + q->col_radius - d) / d;
            out[0] = dir[0] * t + b[0];
            out[1] = dir[1] * t + b[1];
            out[2] = dir[2] * t + b[2];
        } else {
            out[0] = a[0];
            out[1] = a[1];
            out[2] = a[2];
        }
    }
    return result;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80087A20.c ===== */
#pragma push
#pragma exceptions on


static inline f32 EntRadius(u8 *e) {
    return *(f32 *)(e + 0x238);
}

static inline f32 EntHeight(u8 *e) {
    return *(f32 *)(e + 0x23C);
}

#pragma optimize_for_size on
s32 PlayerCollideItems(Player *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 radius, f32 height) {
    f32 bestDist = 0.0f;
    s32 best = -1;
    s32 count = 0;
    s16 *obj;
    s32 idx;
    u8 *e;
    f32 d;
    f32 rad;
    f32 h;
    s32 r;
    f32 delta[3];
    f32 diff1[3];
    f32 diff2[3];
    f32 hit[3];
    f32 dir[3];

    StartItemGrid(arg2, radius);
    while ((idx = NextGridItem()) >= 0) {
        e = (u8 *)gEnemies + idx * 0x394;
        if (*(s32 *)(e + 0xB4) == 1 || *(s32 *)(e + 0xB4) == 6 ||
            (*(s32 *)(e + 0xB4) == 8 && time_stop_active != 0)) {
            if (*(s32 *)e != 0x1F) {
                rad = radius + EntRadius(e);
                h = height + EntHeight(e);
                delta[0] = *(f32 *)(e + 0x54) - arg2[0];
                delta[2] = *(f32 *)(e + 0x5C) - arg2[2];
                delta[1] = *(f32 *)(e + 0x58) - arg2[1];
                if (delta[0] * delta[0] + delta[2] * delta[2] < rad * rad &&
                    fabsf_inline(delta[1]) < *(f32 *)(e + 0x23C) &&
                    LineCylinderCollide((f32 *)(e + 0x54), arg1, arg2, hit, 1, rad, h) != 0) {
                    diff1[0] = hit[0] - arg2[0];
                    diff1[2] = hit[2] - arg2[2];
                    d = fqdist(diff1[0], diff1[2]);
                    if (best < 0 || d < bestDist) {
                        bestDist = d;
                        best = idx;
                        arg3[0] = hit[0];
                        arg3[1] = hit[1];
                        arg3[2] = hit[2];
                    }
                    count++;
                }
            }
        }
    }
    if (best >= 0 && FastWallCollide(arg1, (f32 *)((u8 *)gEnemies + best * 0x394 + 0x54), NULL, 0) != 0) {
        best = -1;
    }
    CritterCollideStart(arg2, radius, NULL);
    obj = CritterMoveNodeCol(radius, 0.0f, arg1, arg2, hit, -1, 2);
    if (obj != NULL && *(s16 *)(*(u8 **)(*(u8 **)((u8 *)obj + 4) + 0x120) + 0x20) == 4 &&
        (arg0->damagetype & 0x8000)) {
        obj = NULL;
    }
    if (obj != NULL) {
        diff2[0] = hit[0] - arg2[0];
        diff2[2] = hit[2] - arg2[2];
        d = fqdist(diff2[0], diff2[2]);
        if (best < 0 || d < bestDist) {
            best = *obj | 0x10000;
            arg3[0] = hit[0];
            arg3[1] = hit[1];
            arg3[2] = hit[2];
        }
        count++;
    }
    if (best < 0) {
        arg3[0] = arg1[0];
        arg3[1] = arg1[1];
        arg3[2] = arg1[2];
    } else if (PlayerControl[arg0->index].autoattack == 0) {
        if (count == 1) {
            if (best >= 0x10000) {
                e = (u8 *)gCritterPool + (u16)best * 0xAE0;
                dir[0] = arg2[0] - *(f32 *)(e + 0x5C);
                dir[1] = 0.0f;
                dir[2] = arg2[2] - *(f32 *)(e + 0x64);
                r = *(f32 *)(*(u8 **)(e + 4) + 0x7C);
            } else {
                e = (u8 *)gEnemies + best * 0x394;
                dir[0] = arg2[0] - *(f32 *)(e + 0x54);
                dir[1] = 0.0f;
                dir[2] = arg2[2] - *(f32 *)(e + 0x5C);
                r = *(f32 *)(e + 0x238);
            }
            d = fqdist(dir[0], dir[2]);
            if (d > 0.001) {
                d = (radius + r - d) / d;
                arg3[0] = dir[0] * d + arg2[0];
                arg3[1] = dir[1] * d + arg2[1];
                arg3[2] = dir[2] * d + arg2[2];
            } else {
                arg3[0] = arg1[0];
                arg3[1] = arg1[1];
                arg3[2] = arg1[2];
            }
        } else {
            arg3[0] = arg1[0];
            arg3[1] = arg1[1];
            arg3[2] = arg1[2];
        }
    }
    return best;
}
#pragma pop

/* ===== auto/text_80087E14.c ===== */
#pragma push
#pragma exceptions on


s32 PlayerCheckFloor(Player *p, WorldObj *obj, f32 *dpos);
#pragma optimize_for_size on
int PlayerNewFloor(FloorCollisionResult *a, Player *b, f32 *out) {
    WorldObj *obj;
    s32 ret;
    f32 h;
    f32 len;
    f32 cross[3];

    obj = b->floor_wobj;
    if (obj != NULL && (obj->flags & 0x0C000000) && (obj->flags & 0x20000000) && obj != a->obj) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        out[2] = 0.0f;
        return 0;
    }
    CopyMat3(a->mtx[0], b->shadow);
    ret = PlayerCheckFloor(b, a->obj, out);
    if (a->obj != NULL && (a->obj->flags & 8)) {
        h = fqdist(out[0], out[2]);
        len = fqdist(h, out[1]);
        if (h > 0.01 && len > 0.01) {
            if (!(b->floor_surf & 8) || fabsf_inline(out[1]) > 0.01) {
                b->floorslope = out[1] / len;
            }
        }
    } else {
        cross[0] = a->mtx[1][1] * b->mat[10] - a->mtx[1][2] * b->mat[9];
        cross[1] = a->mtx[1][2] * b->mat[8] - a->mtx[1][0] * b->mat[10];
        cross[2] = a->mtx[1][0] * b->mat[9] - a->mtx[1][1] * b->mat[8];
        b->floorslope = cross[2] * a->mtx[1][0] - cross[0] * a->mtx[1][2];
    }
    b->floor_surf = a->obj != NULL ? a->obj->flags : 0;
    return ret;
}
#pragma pop

/* ===== auto/text_80087F88.c ===== */
#pragma push
#pragma optimize_for_size on
#pragma exceptions on
#pragma cplusplus on
extern "C" s32 PlayerCheckFloor(Player *arg0, WorldObj *arg1, f32 *arg2) {
    s32 found;
    WorldObj *cur;

    found = 0;
    if (arg1 != NULL && arg1->nodeptr != NULL && (arg1->flags & 0x1000)) {
        if (OtherPlayerOnOtherMovingObject(arg0->index, (u8 *)arg1) != 0) {
            found = 1;
        } else {
            MBNodeSetParent(arg0->node, arg1->nodeptr);
        }
    }
    if (found != 0) {
        cur = arg0->floor_wobj;
    } else {
        cur = arg1;
    }
    if (cur == NULL || !(cur->flags & 0x1000)) {
        MBNodeSetParent(arg0->node, player_root_node);
    }
    if (arg1 != arg0->floor_wobj) {
        arg0->hud_flags |= 1;
    }
    arg0->floor_wobj = arg1;
    if (found != 0) {
        arg2[2] = arg2[0] = 0.0f;
    }
    return found;
}
#pragma pop

/* ===== auto/text_80088068.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
static inline f32 AbsF(f32 x) { *(u32 *)&x &= 0x7FFFFFFF; return x; }
static inline f32 VelAngle(f32 *v) { return fqdist(v[0], v[2]); }
static inline f32 AbsDiff(f32 a, f32 b) { f32 d = a - b; *(u32 *)&d &= 0x7FFFFFFF; return d; }

s32 PlayerCollideFloor(Player *arg0, f32 *arg1, f32 *arg2, s32 arg3, f32 farg0, f32 farg1)
{
  WorldObj *h;
  s32 temp_r29;
  f32 *py;
  s32 temp_r27;
  s32 t;
  f32 p[3];
  f32 d[3];
  f32 var_f31;
  f32 var_f30;
  f32 temp_f29;
  f32 temp_f28;
  f32 temp_f27;
  f32 temp_f2;
  f32 var_f1;
  f32 sp38;
  temp_f28 = -(3.0 + farg1);
  p[0] = arg1[0] + arg2[0];
  p[1] = arg1[1] + arg2[1];
  p[2] = arg1[2] + arg2[2];
  h = FloorCollide(p, &floor_col, 1, 1, farg0, 0.0f, temp_f28);
  last_floor_obj = gFloorCollisionInfo.obj;
  last_floor_y = gFloorCollisionInfo.mtx[3][1];
  temp_f27 = VelAngle(arg2);
  t = WorldObjGetAllFlags(arg0->floor_wobj);
  temp_r29 = t & 0x0C000000;
  temp_r27 = t & 0x20000000;
  if (((temp_r29 != 0) && (temp_r27 != 0)) && (arg0->floor_wobj != h))
  {
    arg2[0] = 0.0f;
    arg2[1] = 0.0f;
    arg2[2] = 0.0f;
    if (h != ((void *) 0))
    {
      return -1;
    }
    return -2;
  }
  if (h == ((void *) 0))
  {
    if (temp_f27 < 0.001)
    {
      arg0->floor_wobj = 0;
    }
    if (!(arg0->damagetype & 0x8000))
    {
      arg2[0] = 0.0f;
      arg2[2] = 0.0f;
    }
    arg0->floor_base = gWorldFloorMinY;
    return -2;
  }
  temp_f29 = *(py = &floor_col.mtx[3][1]);
  temp_f2 = AbsF(temp_f29 - arg0->floor_base);
  if (arg0->damagetype & 0x8000)
  {
    if ((arg0->pos[1] - temp_f29) < 0.2)
    {
      arg0->damagetype &= 0xFFFF7FFF;
    }
    else
    {
      return 0;
    }
  }
  if ((temp_f27 < 0.001) && (arg0->prev_state == 1))
  {
    if ((temp_f2 > 3.0) || (h->flags & 0x1000))
    {
      arg0->floor_base = temp_f29;
    }
    if (temp_f2 > 0.001)
    {
      return 1;
    }
    return 0;
  }
  var_f1 = 3.0f;
  if (floor_col.obj == arg0->floor_wobj)
  {
    var_f1 += 1.0;
  }
  if (temp_f2 > var_f1)
  {
    arg0->floor_base = arg0->pos[1];
    arg2[0] = 0.0f;
    arg2[2] = 0.0f;
    return 0;
  }
  if ((arg3 == 2) && (h != wall_colobj))
  {
    WorldObj *h2;
    SlideAlongWall(arg1, arg2, wall_collp, gWallCollisionResult.mtx[1], farg0);
    p[0] = arg1[0] + arg2[0];
    p[1] = arg1[1] + arg2[1];
    p[2] = arg1[2] + arg2[2];
    h2 = FloorCollide(p, &floor_col, 0, 1, farg0, 0.0f, temp_f28);
    if (((temp_r29 != 0) && (temp_r27 != 0)) && (arg0->floor_wobj != h2))
    {
      arg2[0] = 0.0f;
      arg2[1] = 0.0f;
      arg2[2] = 0.0f;
      return -1;
    }
    if (h2 != ((void *) 0))
    {
      arg0->floor_base = *py;
      return 2;
    }
    arg2[0] = 0.0f;
    arg2[2] = 0.0f;
    return 0;
  }
  {
    f32 var_f27;
    var_f31 = p[0] - floor_col.mtx[3][0];
    var_f30 = p[2] - floor_col.mtx[3][2];
    var_f27 = ((arg2[0] * var_f31) + (arg2[1] * (p[1] - (*py)))) + (arg2[2] * var_f30);
    var_f1 = fqdist(var_f31, var_f30);
    if ((var_f1 < 0.001) && (arg3 == 0))
    {
      WorldObj *h2;
      d[0] = arg2[0];
      d[1] = arg2[1];
      d[2] = arg2[2];
      NormalVector(d);
      d[0] *= farg0;
      d[1] *= farg0;
      d[2] *= farg0;
      p[0] += d[0];
      p[1] += d[1];
      p[2] += d[2];
      h2 = FloorCollide(p, (void *) 0, 1, 1, farg0, 0.0f, temp_f28);
      if (((temp_r29 != 0) && (temp_r27 != 0)) && (arg0->floor_wobj != h2))
      {
        arg2[0] = 0.0f;
        arg2[1] = 0.0f;
        arg2[2] = 0.0f;
        return -1;
      }
      if (h2 != ((void *) 0))
      {
        f32 *qy = &gFloorCollisionResult.mtx[3][1];
        f32 dy = AbsDiff(*qy, temp_f29);
        if ((gFloorCollisionResult.obj->flags & 8) && (dy < 4.0))
        {
          var_f1 = 0.0f;
        }
        else
        {
          var_f31 = p[0] - gFloorCollisionResult.mtx[3][0];
          var_f30 = p[2] - gFloorCollisionResult.mtx[3][2];
          var_f27 = ((arg2[0] * var_f31) + (arg2[1] * (p[1] - (*qy)))) + (arg2[2] * var_f30);
          var_f1 = fqdist(var_f31, var_f30);
        }
      }
      else
      {
        var_f1 = farg0;
        var_f31 = d[0];
        var_f30 = d[2];
        var_f27 = 0.0f;
      }
    }
    if ((var_f1 < 0.001) || (var_f27 < 0.0f))
    {
      arg0->floor_base = temp_f29;
      if ((var_f1 < 0.001) || (var_f27 < (-0.25)))
      {
        return 1;
      }
      return 2;
    }
    arg2[0] -= var_f31;
    arg2[2] -= var_f30;
  }
  {
    WorldObj *h2;
    p[0] = arg1[0] + arg2[0];
    p[1] = arg1[1] + arg2[1];
    p[2] = arg1[2] + arg2[2];
    h2 = FloorCollide(p, &floor_col, 0, 1, farg0, 0.0f, temp_f28);
    if (((temp_r29 != 0) && (temp_r27 != 0)) && (arg0->floor_wobj != h2))
    {
      arg2[0] = 0.0f;
      arg2[1] = 0.0f;
      arg2[2] = 0.0f;
      return -1;
    }
    if (h2 != ((void *) 0))
    {
      arg0->floor_base = *py;
      return 2;
    }
    arg2[0] = 0.0f;
    arg2[2] = 0.0f;
    return 0;
  }
}
#pragma pop

/* ===== auto/text_80088688.c ===== */
#pragma push
s32 PlayerCheckMovingFloor_80088688(Player *arg0) {
    f32 angle = -(3.0 + arg0->col_height);

    if (gGameMode == 0x4010) {
        arg0->floor_wobj = FloorCollide(arg0->pos, NULL, 1, 0, arg0->col_radius, 0.0f, angle);
        arg0->hud_flags |= 1;
    }
    if (arg0->floor_wobj != NULL) {
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_80088714.c ===== */
#pragma push
/* auto/text_80088714.c: PlayerCollideWalls from sabishii-bit's draft of PlayerCollideWalls (game/game/pmotion.c): their file with the other functions removed, names mapped to this project's symbols. */
/*
 * pmotion.c -- GCN PMOTION.OBJ (player motion / collision / transporter).
 *
 * The object begins at get_player_pos immediately after PLAYER.OBJ.  The
 * boundary at 0x80089120 is the first PSFX.OBJ body; exception records also
 * change ownership there (0x80006BE8 / 0x8000AA2C).
 *
 * .text       0x8008091C..0x80089120
 * extab       0x80006B30..0x80006BE8
 * extabindex  0x8000A918..0x8000AA2C
 *
 * NonMatching TU: bodies are being filled from GC target asm + Ghidra.
 * Names anchored from the PMOTION.OBJ roster; unverified fns stay address
 * based.  Player struct: include/game/player.h (GC-verified offsets).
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
/* ---- from game/options.h ---- */
#ifndef GAME_OPTIONS_H
#define GAME_OPTIONS_H



#endif

/* ---- end game/options.h ---- */
/* ---- from game/controls.h ---- */
#ifndef GAME_CONTROLS_H
#define GAME_CONTROLS_H



#endif

/* ---- end game/controls.h ---- */
/* ---- from game/gamemode.h ---- */
#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H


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
/* ---- from game/player.h ---- */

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

struct mbnode;                        /* sizeof == 0x3C                          */

#ifdef __MWERKS__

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
struct worldobj;       /* size 0x48                                   */

#endif /* GAME_WORLDCOL_H */

/* ---- end game/worldcol.h ---- */
/* ---- from game/critter.h ---- */
#ifndef GAME_CRITTER_H
#define GAME_CRITTER_H

/* types.h: already included above */
/* game/atree.h: already included above */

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
struct CritterHeader;                    /* size 0xAE0 (2784) */

/* -- module globals (GC GUNE5D) -- */
extern struct CritterHeader *gCritterHeaders[9][6]; /* 0x8024C004 hdr table    */

/* Score one critter, or select the nearest eligible root/child target. */

#endif /* GAME_CRITTER_H */

/* ---- end game/critter.h ---- */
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
struct PolyHeader;                        /* 0x4C */

#endif /* GAME_MBOBJECT_H */

/* ---- end game/mbobject.h ---- */
/* ---- from game/enemy.h ---- */
#ifndef GAME_ENEMY_H
#define GAME_ENEMY_H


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
/* OBJGRP_80088714: was a per-function partial view of OBJGRP */
#endif
                    /* size 0x18 */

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
struct worldobj; /* 0x6C */

/* An OBJGRP is the transform / node handle shared by every placed object.   */
#ifndef GAME_OBJGRP_DEFINED
#define GAME_OBJGRP_DEFINED
typedef OBJGRP {
    /* 0x00 */ f32 worldmat[4][4];
    /* 0x40 */ f32 attn_pos[4];
    /* 0x50 */ f32 coll_pos[4];
    /* 0x60 */ struct mbnode* node;
    /* 0x64 */ s32 flags;
} OBJGRP; /* 0x68 */
#endif
 /* 0x14 */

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
#define sItemFile0Buf sGoodWizObj
/* NB: the "weapons"/"powerups" resource names are string literals in
 * LoadWeapons/LoadPowerups (-str readonly: <=8 bytes -> .sdata2/r2). */

/* ---- items.c public API ------------------------------------------------- */

#endif /* GAME_ITEM_H */

/* ---- end game/item.h ---- */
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
struct WORLDPSYS; /* size 0xA4 */


#endif /* GAME_WORLDINFO_H */

/* ---- end game/worldinfo.h ---- */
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

/* ------------------------------------------------------------------ */
/* player records                                                      */
/* ------------------------------------------------------------------ */

#define gPlayerRecords gPlayers
#define PREC_STRIDE 0x335C
#define PF(p, off, T) (*(T*)((u8*)(p) + (off)))
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif


/* ------------------------------------------------------------------ */
/* extern globals (.sbss/.sdata runtime state)                         */
/* ------------------------------------------------------------------ */


/* ------------------------------------------------------------------ */
/* extern functions                                                    */
/* ------------------------------------------------------------------ */


/* gWorldInfo: WorldInfo (cell touch buffer @+0x5C) -- game/worldinfo.h */
/* gCritterPool (stride 0xAE0) / gEnemies (stride 0x394): game/critter.h,
 * game/enemy.h.  Strides stay bare literals per
 * claim.law.sizeof-defeats-loop-stride-induction. */
/* sItems: Item* pool base (stride 0xF0) -- game/item.h */



/* ================================================================== */

#define STUB(address, name) void name(void) {}

#define SV(p) ((PSpawnView*)(p))

/* 0x8008091C - compute the spawn position for player `playerIdx`: gate on the
 * music state, then (in attract/0x400C modes) first try to drop next to an
 * already-placed earlier player using the per-player spread pair; otherwise
 * rotate through the other players from a random start and try the 16-slot
 * direction ring around each candidate's collision position.  On total
 * failure fall back to the level's default start (ring-searched, then the
 * fixed start positions).  `mode` 1 forces the default-start fallback; mode 2
 * accepts a failed partner probe anyway. */



/* 0x80086470 - advance the player's queued knockback: dispatch on the hit-type
 * flag bits to a reaction code + velocity impulse, retarget the facing angle
 * for the strong reactions, spawn the skin FX, then clear the queue.  Returns
 * the reaction code the motion driver acts on. */
#pragma opt_propagation off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_propagation reset



/* 0x80086C78 - pick p's current melee target: start from the incoming
 * *outId/*outObj, validate/replace it through the critter/enemy/boss
 * eligibility probes (range + facing dot), run the closest_enemy /
 * CritterLineCollide / closest_generator sweeps, then the versus-mode player scan.
 * If nothing survived, fall back to the lunge-direction vector.  Returns the
 * winning distance (limit when no target).  The `flag` local is 0 on every
 * retail path; the boss-id block under it is dead but shipped. */
#pragma opt_lifetimes off
#pragma opt_common_subs off

#pragma opt_common_subs reset
#pragma opt_lifetimes reset














typedef struct { u8 pad[0x10]; f32 nx, ny, nz; } WallCollisionNormalView;
#define WN ((WallCollisionNormalView*)&gWallCollisionResult)


/* 0x80088714 - collide the motion segment pos->pos+dpos against the world
 * walls, slide `dpos` along the hit wall (or project it for one-way walls),
 * then re-test; if the second wall opposes the first (wedged), stop the move.
 * Returns 0 (no wall), 1 (slid / exit wall on the right anim), or 2. */
s32 PlayerCollideWalls(f32 range, Player* p, f32* pos, f32* dpos) {
    f32 to[3];
    u8 unused[20];
    WorldObj* wall;
    s32 result = 0;

    to[0] = pos[0] + dpos[0];
    to[1] = pos[1] + dpos[1];
    to[2] = pos[2] + dpos[2];
    wall_colobj = PlayerWallCollide(pos, to, wall_collp, range);
    wall = (WorldObj*)wall_colobj;
    if (wall != NULL) {
        wall_normal[0] = WN->nx;
        wall_normal[1] = WN->ny;
        wall_normal[2] = WN->nz;
        result = 1;

        if ((wall->flags & 0x38) != 0) {
            return p->action == 0x8F ? 1 : 2;
        } else {
            if ((wall->flags & 0x1000) != 0) {
                f32 d = -(dpos[0] * wall_normal[0] +
                          dpos[1] * wall_normal[1] +
                          dpos[2] * wall_normal[2]);
                dpos[0] = wall_normal[0] * d + dpos[0];
                dpos[1] = wall_normal[1] * d + dpos[1];
                dpos[2] = wall_normal[2] * d + dpos[2];
            } else {
                SlideAlongWall(pos, dpos, wall_collp, wall_normal, range);
            }

            to[0] = pos[0] + dpos[0];
            to[1] = pos[1] + dpos[1];
            to[2] = pos[2] + dpos[2];
            (*(u8**)((u8*)&gWorldInfo + 0x5C))[col_tri_idx]++;
            wall = (WorldObj*)PlayerWallCollide(
                pos, to, wall_collp, (f32)(0.95 * range));
            if (wall != NULL) {
                wall_colobj = wall;
                if (WN->nx * wall_normal[0] + WN->ny * wall_normal[1] +
                        WN->nz * wall_normal[2] < 0.5) {
                    dpos[0] = 0.0f;
                    dpos[1] = 0.0f;
                    dpos[2] = 0.0f;
                }
            }
        }
    }
    return result;
}



#undef STUB
#pragma pop

/* ===== auto/text_80088938.c ===== */
#pragma push
#define PI 3.141592654

#define WRAP_ANGLE(a) ((a) > PI ? (a) - 2 * PI : (a) <= -PI ? 2 * PI + (a) : (a))


#pragma exceptions on
#pragma optimize_for_size on
s32 GetPlayerDMotion(Player *obj, f32 dir) {
    PLAYERCONTROL *pad = &PlayerControl[obj->index];
    f32 angle = dir + pad->joyang - obj->move_yaw;
    s32 action;
    s32 target;

    angle = WRAP_ANGLE(angle);
    if (obj->quest_state != 0 && gBossType >= 0) {
        pad->edges &= ~0x900;
        pad->levels &= ~0x900;
    }
    if ((obj->flags & 0x400) && (pad->levels & 0x400)) {
        pad->levels &= ~0x400;
        pad->levels |= 0x200;
    }
    if (((gControllerButtons & 0x10) || gGameOptions.fly != 0) && (pad->edges & 0x2000)) {
        pad->edges &= ~0x2000;
        pad->edges |= 0x800;
    }
    action = 0;
    if (obj->hud_flags & 0x40) {
        action = 0x27;
    } else if (obj->hud_flags & 0x10) {
        action = 0x26;
    } else if (obj->hud_flags & 0x80) {
        action = 0x17;
    } else if (((gControllerButtons & 0x10) || gGameOptions.fly != 0) && (pad->levels & 0x08000000)) {
        action = 0x1D;
    }
    if (action <= 0) {
        if (pad->levels & 0x10000) {
            if (!(obj->start_magic & 0x80)) {
                action = 0x19;
            }
        } else if (pad->levels & 0x8000) {
            if (!(obj->start_magic & 0x80)) {
                action = 0x1A;
            }
        } else if (pad->levels & 0x100) {
            if (!(obj->start_magic & 0x80)) {
                action = 0x18;
            }
        } else if (obj->start_magic == 0x80) {
            obj->start_magic = 0;
        }
        if (action <= 0) {
            if ((pad->levels & 0x20000) && obj->power_target >= 50.0 && (target = combo_player(obj, 5.0f, 0.707f)) >= 0) {
                obj->grab_pending = &gPlayers[target];
                action = 0x16;
            } else if ((pad->levels & 0x800) && (pad->edges & 0x200) && obj->power_target >= 0.0) {
                action = 0x15;
            } else if (pad->edges & 0x1000) {
                action = 2;
            } else {
                if (pad->firemag > 0.0) {
                    if (pad->joymag > 0.0) {
                        f32 turn = WRAP_ANGLE(pad->fireang - pad->joyang);
                        if (turn > 0.75 * PI || turn < -0.75 * PI) {
                            action = 0x12;
                        } else if (turn > PI / 4) {
                            action = 0x14;
                        } else if (turn < -PI / 4) {
                            action = 0x13;
                        } else {
                            action = 0x11;
                        }
                    } else if (pad->levels & 0x400) {
                        action = 0x10;
                    } else {
                        action = 0xF;
                    }
                } else if ((pad->levels & 0x4000) && pad->joymag > 0.0) {
                    if (pad->levels & 0x600) {
                        if (angle > 0.75 * PI || angle < -0.75 * PI) {
                            action = 0x12;
                        } else if (angle > PI / 4) {
                            action = 0x14;
                        } else if (angle < -PI / 4) {
                            action = 0x13;
                        } else {
                            action = 0x11;
                        }
                    } else {
                        if (angle > 0.75 * PI || angle < -0.75 * PI) {
                            action = 0xA;
                        } else if (angle > PI / 4) {
                            action = 0xC;
                        } else if (angle < -PI / 4) {
                            action = 0xB;
                        } else {
                            action = 9;
                        }
                    }
                } else if ((pad->edges & 0x2000) && obj->power_target >= 5.0) {
                    action = 7;
                } else if (pad->levels & 0x200) {
                    action = 0xF;
                } else if (pad->levels & 0x400) {
                    action = 0x10;
                }
                if (action <= 0) {
                    if (pad->joymag > 0.75) {
                        action = 0xD;
                    } else if (pad->joymag > 0.0) {
                        action = 8;
                    } else {
                        action = 1;
                    }
                }
            }
        }
    }
    switch (obj->action) {
    case 0x73:
        if (action == 0x18) {
            if (obj->start_magic & 4) {
                obj->start_magic |= 2;
            }
        } else {
            obj->start_magic |= 4;
        }
        break;
    case 0x74:
        break;
    case 0x75:
        if (action == 0x18 || action == 0x19) {
            if (!(obj->start_magic & 8)) {
                obj->throw_str += gFrameTicks;
            }
        } else {
            obj->start_magic |= 8;
        }
        break;
    }
    if (pad->levels & 0x600) {
        obj->attack_btn_hit |= pad->levels ^ obj->attack_btn_held;
        obj->attack_btn_held |= pad->levels;
    } else if (obj->attack_btn_held != 0) {
        obj->attack_btn_held = 0;
    }
    return action;
}
#pragma optimize_for_size reset
#pragma exceptions reset
#pragma pop

/* ===== auto/text_80088EF4.c ===== */
#pragma push
static inline f32 fabsf_inline_80088EF4(f32 x) {
    f32 y;
    *(u32 *)&x &= 0x7FFFFFFF;
    y = x;
    return y;
}


#pragma exceptions on
#pragma optimize_for_size on
s32 combo_player(Player *p, f32 maxDist, f32 minDot) {
    f32 bestDist;
    s32 i;
    s32 best;
    Player *q;
    WorldObj *obj;
    s32 type;
    f32 dist;
    f32 d[3];
    f32 dir[3];

    bestDist = maxDist;
    best = -1;
    if (p->grab_partner != NULL || p->grab_pending != NULL || p->grab_node == NULL) {
        return -1;
    }
    if (p->flags & 0x400) {
        return -1;
    }
    if (p->state != 1) {
        return -1;
    }
    if (p->power_target < 50.0) {
        return -1;
    }
    obj = p->floor_wobj;
    if (obj == NULL || (obj->flags & 0x1000)) {
        return -1;
    }
    dir[0] = p->mat[8];
    dir[1] = p->mat[9];
    dir[2] = p->mat[10];
    NormalVector2D(dir);
    for (i = 0; i < 4; i++) {
        q = &gPlayers[i];
        if (i == p->index) {
            continue;
        }
        if (q->state != 1) {
            continue;
        }
        if (q->grab_partner != NULL) {
            continue;
        }
        if (q->hud_flags & 0x50) {
            continue;
        }
        type = q->action;
        if (type >= 0x54 && type < 0x5B) {
            continue;
        }
        if (type >= 0x6B) {
            continue;
        }
        if (q->flags & 0x400) {
            continue;
        }
        if (p->quest_state != 0 && gBossType >= 0) {
            continue;
        }
        obj = q->floor_wobj;
        if (obj == NULL || (obj->flags & 0x1000)) {
            continue;
        }
        d[0] = q->pos[0] - p->pos[0];
        d[1] = q->pos[1] - p->pos[1];
        d[2] = q->pos[2] - p->pos[2];
        if (fabsf_inline_80088EF4(d[1]) > 3.0) {
            continue;
        }
        dist = NormalVector2D(d);
        if (dist > bestDist) {
            continue;
        }
        if (d[0] * dir[0] + d[2] * dir[2] < minDot) {
            continue;
        }
        best = i;
        bestDist = dist;
    }
    return best;
}
#pragma optimize_for_size reset
#pragma pop
