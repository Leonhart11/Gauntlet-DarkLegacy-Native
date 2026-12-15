/* game/world/world.c: 0x800A87C8-0x800AB8E0. From sabishii-bit's Gauntlet decomp (game/world/world.c), names mapped to this project's symbols. */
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

#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif

/* Gauntlet world-object/scene module (Xbox WORLD.OBJ), region
 * 0x800A87C8 - 0x800AB8E0. It manages the loaded "worlds/<name>" scene: a tree of
 * WorldObj nodes (0x3C stride), their g3d display nodes, particle systems
 * ("PSYS"-tagged objects), keyframe animation, and the save/restore of each
 * object's initial transform.
 *
 * === HEADERS ADOPTED / TYPEDEF RECONCILED ==========================
 * This TU used to carry its own local `struct WorldInfo` based at 0x8028C9A8,
 * i.e. 228 (0xE4) bytes BEFORE the real struct, with synthetic field names
 * (f64/f196/f232/...).  It also carried a bogus `AtreeCB` at 0x8028CA8C.  Both
 * are gone; the canonical headers include/game/worldinfo.h (WorldInfo 0xA4 @
 * gWorldInfo 0x8028CA8C) and include/game/worldobj.h (WorldObj 0x3C) are now
 * adopted.  The 0xE4 blob preceding gWorldInfo decomposes cleanly as
 *
 *   0x8028C9A8  char       gWorldName[64]   world directory name (strcpy target)
 *   0x8028C9E8  WorldInfo  gWorldInfo2      secondary / overlay world  (0xA4)
 *   0x8028CA8C  WorldInfo  gWorldInfo       primary world              (0xA4)
 *
 * so 64 + 0xA4 == 0xE4, and the two InitWorldInfo(base+64) / (base+228) calls
 * in WorldSaveInitState land exactly on gWorldInfo2 and gWorldInfo.  The old
 * "AtreeCB" at 0x8028CA8C was simply gWorldInfo viewed with wrong names:
 *   AtreeCB.finfo(+128) == gWorldInfo.atreelist (0x80)
 *   AtreeCB.buf  (+132) == gWorldInfo.model     (0x84)
 * Every f<N> access maps to gWorldInfo.<field> at offset N-228 (e.g. f232 ->
 * wobjs@0x04, f324 -> nwobjs@0x60, f360 -> model@0x84, f368 -> worldanims@0x8C,
 * f372 -> nworldanims@0x90, f380 -> animdata@0x98).
 *
 * === FUNCTION NAMES (Xbox shell3D.pdb, module WORLD.OBJ) =============
 * Real names recovered via tools/gdl/xbmod.py --module WORLD.OBJ:
 *   DoWorldAnimSub      advance one object's keyframe animation      (0x800A87C8)
 *   FindWorldAnimNode   nearest animated-object node to a point      (0x800A8CD8)
 *   ResetWorlds         reset both worlds' state (a.k.a. InitWorlds) (0x800A8E30)
 *   NewWorld            create the two scene-root display nodes      (0x800A8E6C)
 *   WorldSaveInitState  alloc + snapshot each object's init xform    (0x800A8ECC)
 *   WorldRestoreInitState  restore that snapshot                     (0x800A9088)
 *   ToggleWorldDisplay  show/hide scene roots per WorldDisplay       (0x800A91B0)
 *   FinishLoadWorldAnim / StartLoadWorldAnim  atree file read        (0x800A92xx)
 *   WorldLoadModelStart / WorldLoadModelDone  model-load wrappers    (0x800A93xx)
 *   StartWorldLoad      multi-file "worlds"/"anim" load machine      (0x800A93C4)
 *   BGLoadWorldFile     streamed-read progress callback              (0x800A95AC)
 *   LoadWorldDone       finish load: alloc, copy name, report mem    (0x800A95CC)
 *   sSetupWorldHeader   big-endian fixup of loaded world header      (0x800A971C)
 *   FindWORLDOBJ / FindWorldObject  by-name subtree search           (0x800A9Cxx)
 *   InitWorldInfo       build a world-data block ("World Data")      (0x800A9E1C)
 *   WorldObjGetAllFlags OR the flag word down a parent list          (0x800AB47C)
 *   CreateWorldNode     recursively build g3d nodes for the tree     (0x800AB4A0)
 *   WorldPsysDeActivate / WorldPsysActivate  particle systems        (0x800AB5xx)
 *   NewWorldObject      create one object's g3d node                 (0x800AB780)
 *
 * sSetupWorldHeader is 1 byte (an empty stub) in the little-endian Xbox build
 * and only becomes the 0x534-byte byte-swap here because the GameCube is
 * big-endian.  GetWorldPsysIdx (Xbox local) is inlined into WorldPsysActivate.
 *
 * Native validation (2026-09-13) covers all 23 bodies, positional bindings,
 * data and exception metadata, plus an exact source-selected DOL. This does
 * not establish original source identity: combined-global addressing and the
 * explicitly approved WorldNameRef wrapper remain reconstruction debt. */

#define WORLD_BSWAP16(v) \
    ((u16)((((u16)(v) & 0xFF) << 8) | (((u16)(v) >> 8) & 0xFF)))
#define WORLD_BSWAP32(v)                                                 \
    ((u32)((((u32)(v) & 0xFFu) << 24) | (((u32)(v) & 0xFF00u) << 8) |    \
           (((u32)(v) >> 8) & 0xFF00u) | (((u32)(v) >> 24) & 0xFFu)))

/* --- structs forward-declared in worldinfo.h, completed here as needed --- */

/* worldanim (Xbox 0x10): one active keyframe-animation track. */
struct worldanim {
    /* 0x00 */ s16   objidx;   /* index into gWorldInfo.wobjs                */
    /* 0x02 */ s16   nframes;  /* frame count                                */
    /* 0x04 */ u16   fixed;    /* 0x8000 = data offset already relocated     */
    /* 0x06 */ s16   state;    /* run-time state/direction flag bits         */
    /* 0x08 */ f32   curframe; /* current frame position (advanced by 30*dt) */
    /* 0x0C */ void* data;     /* keyframe stream (little-endian in file)    */
};

/* coltri (Xbox 0x28): a world collision triangle; +0x08 holds a reference
 * point used as the spawn position of a triangle-anchored particle system. */
struct coltri {
    /* 0x00 */ u8  _pad0[8];
    /* 0x08 */ f32 pos[3];
    /* 0x14 */ u8  _pad14[0x28 - 0x14];
};

/* WORLDPSYS (Xbox 0x138): a particle-system template; +0x06 is the id char
 * matched against the digit following "PSYS" in the object name. */
struct WORLDPSYS {
    /* 0x00 */ u8 _pad0[6];
    /* 0x06 */ s8 id;
    /* 0x07 */ u8 _pad7[0x138 - 7];
};

/* animdata (0xA0, PDB struct "animdata"/graphics.h): per-track keyframe
 * interpolation state, one entry per worldanim (InitWorldInfo allocates
 * nworldanims of these).  Every field offset below is confirmed by this
 * TU's own byte-swap loop (InitWorldInfo) and WorldRestoreInitState's reset
 * check landing exactly on these displacements; GC size 0xA0 matches the
 * allocation stride.  Each PYR/pos/scale slot is a 4-float group but only
 * the first 3 are byte-swapped/used here - the 4th is unswapped padding in
 * every access in this TU. */
struct animdata {
    /* 0x00 */ s32 seq;
    /* 0x04 */ s32 used;
    /* 0x08 */ s16 pidx;
    /* 0x0A */ s16 nidx;
    /* 0x0C */ s32 keycount;
    /* 0x10 */ f32 ppyr[4];
    /* 0x20 */ f32 npyr[4];
    /* 0x30 */ f32 xpyr[4];
    /* 0x40 */ f32 ppos[4];
    /* 0x50 */ f32 npos[4];
    /* 0x60 */ f32 xpos[4];
    /* 0x70 */ f32 pscale[4];
    /* 0x80 */ f32 nscale[4];
    /* 0x90 */ f32 xscale[4];
};

/* g3d display node (created by MBNewNode): translation @0x30, scale @0x40,
 * flags @0x60.  WorldObj.nodeptr points at one of these. */
typedef struct G3DNode {
    /* 0x00 */ u8  _pad0[48];
    /* 0x30 */ f32 x, y, z;      /* local translation                       */
    /* 0x3C */ u8  _pad3C[4];
    /* 0x40 */ f32 sx, sy, sz;   /* scale                                   */
    /* 0x4C */ u8  _pad4C[0x60 - 0x4C];
    /* 0x60 */ s32 dflags;       /* display flags                           */
} G3DNode;

/* streamed file-read handle: +16 status word. */
typedef struct FInfo {
    u8  _pad0[16];
    s32 status; /* +16 */
} FInfo;

/* --- .bss: the world name buffer and the secondary world record, then
 * gWorldInfo. The first two are only addressed from the sWorldNameAndInfo2 base. */
static char sWorldNameAndInfo2[64 + sizeof(WorldInfo)]; /* gWorldName, then gWorldInfo2 (0x8028C9E8) */
#define gWorldName sWorldNameAndInfo2
WorldInfo gWorldInfo;                   /* 0x8028CA8C */

/* --- .sbss (emitted in reverse definition order) --- */
s32    gWinPacketBase;     /* referenced by pb_window.c; placement inferred from address */
s32    gWinPacketEnd;     /* referenced by pb_window.c; placement inferred from address */
char   gDmaNullPacket[4];  /* referenced by main.c/mb_main.c; placement inferred from address */
void*  loaded_world;     /* primary loaded world block                  */
void*  loaded_colworld;     /* secondary loaded world block                */
WorldObj* world_objects; /* current world object array base             */
WorldObj* colworld_objects;  /* secondary world object array base           */
void*  world_root0;      /* scene root 1                                */
void*  world_root1;      /* scene root 2                                */
void*  world_default_root;     /* default parent node                         */
s32    worldcol_mem_size;
s32    worldanim_mem_size;
s32    worldobj_mem_size;
FInfo* world_finfo;     /* world file read handle                      */
float* world_init_pos;     /* saved x/y/z                                 */
s32*   world_init_parents;     /* saved parent (+0x18) fields                 */
s32    WorldDisplay;     /* display mode                                */
FInfo* atree_finfo;      /* anim-tree file read handle                  */
s32    world_load_state; /* load state machine (0..5)                   */
extern void*  gSceneRoot;     /* default parent node                         */
extern s32    time_stop_active;     /* global animation pause/step flag            */
extern float  gClockFrameStep;  /* per-frame delta time (seconds)              */

extern s32    mlmMemUsed;
extern u8     gIdentityMatrix[];   /* node template / name data (.data)           */

/* --- external API --- */
extern void  MBTreeSetFlags();          /* set node display flag / show           */
extern void  MBTreeClearFlags();          /* clear node display flag / hide         */
extern void  MBRemovePsys(void*);     /* free particle system                   */
extern void  MBOX_BGLoadModelDone(void);      /* model-load start                       */
extern void  MBOX_BGLoadModelStart(s32, s32);  /* model-load finish                      */
extern void  SetupAtreeList(void*, s32, s32); /* close/abort file read            */
extern void  MBOX_SetObject(void*, void*);
extern G3DNode* MBNewNode(void*, void*, s32); /* create child display node    */
extern void  GetWorldMat(void*, f32*, s32);     /* fetch node world state       */
extern void  MBTreeSetZsortAdd(void*, s32, s32);
extern void  MBTreeSetAltTex(void*, s32, s32, s32);
extern void  MBNewWorldPsys(s32, void*, void*, s32, void*, void*); /* spawn psys   */
extern void  CopyMat4(void*, void*);
extern void  ZeroAnimData(void*);
extern s32   CalcAnimData(void*, f32*, void*, s32, s32, s32, f32); /* sample anim */
extern void  CreatePYRMatrix(void*, f32*);  /* apply anim rotation (variant A)      */
extern void  CreateRYPMatrix(void*, f32*);  /* apply anim rotation (variant B)      */
extern void  WorldObjectExplode(WorldObj*, f32*);
extern void  ErrorPrintf(const char*, ...);
extern void  bulletproof_printf(const char*, ...);
extern int   strcmp(const char*, const char*);
extern char* strstr(const char*, const char*);
extern char* strcpy(char*, const char*);
extern s32   FileSize(void*, const char*);
extern s32   FileExists(const char*, const char*);
extern FInfo* StartFileRead(void*, const char*, s32, s32, void*, void*);
extern void* MBOX_FindTexture_Sub(void*, s32, s32, s32, s32);
extern s32   MBOX_AllocModel(const char*);
extern s32   BytesFree(void);
extern void* AllocMem(s32);

/* InitWorldInfo (0x800A9E1C): allocate + initialise one WorldInfo's runtime
 * data from a just-loaded world block, and return the wobjs array base. */
WorldObj* InitWorldInfo(WorldInfo* wi, void* data);
extern struct animheader* SetupAnimHeader(void* block, void* arg);
extern void InitAnimData(void* adata, void* stream);
extern void AtreeXlatPSys(void* psys);
extern void InitDynobjGrid(void);

/* forward declarations (same TU) */
static void sSetupWorldHeader(u32* w);
void  BGLoadWorldFile(s32* h);
void* NewWorldObject(WorldObj* obj, WorldObj* parent);
s32   WorldPsysActivate(WorldObj* obj);
void  CreateWorldNode(WorldObj* base, WorldObj* obj, void* parent);
void  ToggleWorldDisplay(void);
WorldObj* FindWorldObject(WorldObj* node, char* name);

static const float sWorldZeroF = 0.0f;
static const double sWorldZero = 0.0;  /* invgridsize fallback   */
static const double sWorldHalf = 0.5;  /* Newton half / center weight */
static const double sWorldThree = 3.0;  /* Newton three            */
static const double sWorldOne = 1.0;  /* invgridsize numerator  */
extern f64 __frsqrte(f64 x);

/* byte-swap helpers: written through memory so each takes its value's
 * address (matches the original's stack-slot swap sequences).  Defined
 * before DoWorldAnimSub so they inline into its stream-header fixup. */
static inline u16 sSwapU16(u16 v) {
    u8* b = (u8*)&v;
    return (u16)(b[0] | (b[1] << 8));
}

static inline u32 sSwapU32(u32 v) {
    u32 r;
    u8* s = (u8*)&v;
    u8* d = (u8*)&r;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return r;
}

static inline f32 sSwapF32(f32 v) {
    f32 r;
    *(u32*)&r = sSwapU32(*(u32*)&v);
    return r;
}

static inline int sWorldFloatEqual(f32 a, f32 b) {
    return a == b;
}

/* DoWorldAnimSub: advance one object's keyframe animation by one frame.
 * `wa` is the worldanim track; `panim` points at the object's animdata pointer
 * (panim[0] is the little-endian keyframe stream). `animBase` is the shared
 * animation-data block used by the stream's byte-swapped +4 offset. Returns
 * the swapped mode word from the stream header, or 0 when nothing animated. */
s32 DoWorldAnimSub(struct worldanim* wa, void** panim, u8* animBase) {
    s32 mode;
    WorldObj* obj;
    G3DNode* node;
    void* data;
    u8* d;
    u8* sequence;
    u32 f;
    s32 m1;
    s32 hdr2;
    f32 curframe;
    f32 xf[11]; /* sampled transform (pos @16, scale @32) from CalcAnimData */

    obj = &gWorldInfo.wobjs[wa->objidx];
    data = panim[0];

    if (data == NULL) {
        return 0;
    }
    if ((node = (G3DNode*)obj->nodeptr) == NULL) {
        return 0;
    }

    /* Derive the per-track direction/mode bits from the object flags. */
    f = obj->flags;
    m1 = f & 0x00100000;
    if (m1 && (f & 0x00200000)) {
        wa->state &= ~1;               /* both set -> disable this frame */
    } else if (m1) {
        wa->state |= 1;
        wa->state &= ~0x300;
        wa->state |= 2;
    } else if (f & 0x00200000) {
        wa->state |= 1;
        wa->state &= ~0x300;
        wa->state &= ~2;
    } else {
        wa->state |= 1;
        wa->state &= ~2;
        wa->state |= 0x100;
    }

    if (!(wa->state & 1)) {
        obj->flags &= ~0x08000000;
        return 0;
    }

    /* Read the stream header (stored little-endian).  Byte-swaps go through
     * memory (the sSwap* helpers), matching the original's stack-slot swaps. */
    d = (u8*)data;
    sequence = animBase + sSwapU32(*(u32*)(d + 4));
    mode = sSwapU16(*(u16*)(d + 0));
    hdr2 = sSwapU16(*(u16*)(d + 2));

    if ((mode & 0xFFF) == 0) {
        /* No keyframes: reset to the template pose. */
        CopyMat4(gIdentityMatrix, node);
        ZeroAnimData(panim);
    } else {
        curframe = wa->curframe;
        if (CalcAnimData(panim, xf, sequence, mode, hdr2, wa->nframes, curframe) != 0) {
            /* Rotation. */
            if (mode & 7) {
                if (mode & 0x8000) {
                    CreatePYRMatrix(node, xf);
                } else {
                    CreateRYPMatrix(node, xf);
                }
            }
            /* Translation = object origin + sampled offset. */
            if (mode & 0x70) {
                node->x = obj->pos[0] + xf[4];
                node->y = obj->pos[1] + xf[5];
                node->z = obj->pos[2] + xf[6];
            }
            /* Scale. */
            if (mode & 0x700) {
                node->dflags |= 8;
                node->sx = xf[8];
                node->sy = xf[9];
                node->sz = xf[10];
            }
        }
    }

    /* Time step, unless globally paused or dt has stalled. */
    if ((time_stop_active != 0 && (wa->state & 0x100)) || gClockFrameStep <= 0.0) {
        return mode;
    }

    obj->flags &= ~0x00C00000;
    obj->flags |= 0x08000000;

    if (wa->state & 2) {
        /* Reverse. */
        wa->curframe = wa->curframe - 30.0 * gClockFrameStep;
        if (wa->curframe < 0.0) {
            if (wa->state & 0x200) {          /* ping-pong */
                wa->curframe = 0.0f;
                wa->state ^= 2;
            } else if (wa->state & 0x100) {   /* loop */
                wa->curframe = (f32)(wa->nframes - 1);
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 m[16];
                    GetWorldMat(obj->nodeptr, m, 0);
                    WorldObjectExplode(obj, m + 12);
                }
            } else {                          /* one-shot: stop at start */
                wa->curframe = 0.0f;
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00400000;
        } else if ((s16)wa->curframe >= wa->nframes - 2) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    } else {
        /* Forward. */
        wa->curframe = wa->curframe + 30.0 * gClockFrameStep;
        if ((s16)wa->curframe >= wa->nframes - 1) {
            if (wa->state & 0x200) {          /* ping-pong */
                wa->curframe = (f32)(wa->nframes - 1);
                wa->state ^= 2;
            } else if (wa->state & 0x100) {   /* loop */
                wa->curframe = 0.0f;
                if ((obj->flags & 0x100F0000) == 0x00050000) {
                    f32 m[16];
                    GetWorldMat(obj->nodeptr, m, 0);
                    WorldObjectExplode(obj, m + 12);
                }
            } else {                          /* one-shot: clamp at end */
                wa->curframe = (f32)(wa->nframes - 1);
                obj->flags &= ~0x08000000;
            }
            obj->flags |= 0x00800000;
        } else if ((s16)wa->curframe <= 1) {
            if (obj->flags & 0x10000000) {
                obj->flags &= ~0x10000000;
                MBTreeClearFlags(obj->nodeptr, 2, 0);
            }
        }
    }
    return mode;
}

/* FindWorldAnimNode: return the display node of the animated world object
 * nearest to `point`, within `maxdist`.  (The original computes the true
 * distance via frsqrte+Newton; the squared-distance comparison used here
 * selects the identical object.) */
struct mbnode* FindWorldAnimNode(f32* point, f32 maxdist) {
    u8* base = (u8*)gWorldName;
    WorldObj* obj;
    WorldObj* best = NULL;
    f32 bestd = maxdist;
    s32 i;

    /* base+228 is gWorldInfo; nworldanims/worldanims/wobjs are re-read from
     * memory every iteration below, matching target - do not hoist them. */
    for (i = 0; i < *(s32*)(base + 228 + offsetof(WorldInfo, nworldanims)); i++) {
        struct worldanim* wa =
            *(struct worldanim**)(base + 228 + offsetof(WorldInfo, worldanims)) + i;
        f32 m[16]; /* node world-state; translation at +0x30 (index 12..14) */
        u8 _pad[16];
        f32 dx, dy, dz;
        volatile f32 tmp;
        f32 d2;

        if (wa->data == 0) {
            continue;
        }
        obj = *(WorldObj**)(base + 228 + offsetof(WorldInfo, wobjs)) + wa->objidx;
        GetWorldMat(obj->nodeptr, m, 0);
        dy = m[12] - point[0];
        dx = m[13] - point[1];
        dz = m[14] - point[2];
        d2 = dz * dz + (d2 = dy * dy + dx * dx);
        if (d2 > sWorldZeroF) {
            f64 y = __frsqrte(d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            y = sWorldHalf * y * (sWorldThree - y * y * d2);
            tmp = (f32)(d2 * (sWorldHalf * y * (sWorldThree - y * y * d2)));
            d2 = tmp;
        }
        if (d2 < bestd) {
            best = obj;
            bestd = d2;
        }
    }
    if (best != NULL) {
        return (struct mbnode*)best->nodeptr;
    }
    return NULL;
}

/* ResetWorlds: clear both worlds' runtime state (Xbox PDB name; InitWorlds is
 * the sibling candidate for this slot - both zero the same fields). */
void ResetWorlds(void) {
    register s32 zero;
    register s32* world_blob;

    zero = 0;
    world_blob = (s32*)gWorldName;
    world_root0 = (void*)zero;
    world_root1 = (void*)zero;
    loaded_world = (void*)zero;
    loaded_colworld = (void*)zero;
    world_blob[(228 + (s32)offsetof(WorldInfo, model)) / 4] = -1;    /* gWorldInfo.model   */
    world_blob[(64 + (s32)offsetof(WorldInfo, model)) / 4] = -1;     /* gWorldInfo2.model  */
    world_blob[(228 + (s32)offsetof(WorldInfo, inited)) / 4] = zero; /* gWorldInfo.inited  */
    world_blob[(64 + (s32)offsetof(WorldInfo, inited)) / 4] = zero;  /* gWorldInfo2.inited */
    world_init_parents = (s32*)zero;
    world_init_pos = (float*)zero;
}

/* NewWorld: create the two scene-root display nodes. */
void NewWorld(void* parent) {
    if (parent == 0) {
        parent = gSceneRoot;
    }
    world_root0 = MBNewNode(parent, gIdentityMatrix, 1);
    world_root1 = MBNewNode(parent, gIdentityMatrix, 1);
}

/* A separate allocation/snapshot/report routine is corroborated by PS2
 * WorldSaveInitState (0x0011C900) and Xbox retail 0x0008D100. Inlining this
 * boundary reproduces the GameCube entry's native zero/index lifetimes.
 * sSaveWorldInitState is a local descriptive name; the original GameCube
 * helper name and linkage have not been recovered. */
static inline void sSaveWorldInitState(void) {
    s32 i;
    s32 memBase;
    char* base = gWorldName;
    WorldObj** wobjsp;

    memBase = mlmMemUsed;
    world_init_parents = AllocMem(*(s32*)loaded_world * 4);
    world_init_pos = AllocMem(*(s32*)loaded_world * 12);
    /* Keep the field address so each store is followed by a fresh array-base
     * read. In this inline context (2026-09-13), a WorldInfo* with &info->wobjs
     * and/or info->nwobjs changed the native body; the combined-global base
     * remains debt. Object fields and three-float snapshot rows are typed. */
    wobjsp = (WorldObj**)(base + 228 + offsetof(WorldInfo, wobjs));
    for (i = 0; i < *(s32*)(base + 228 + offsetof(WorldInfo, nwobjs)); i++) {
        ((s32*)world_init_parents)[i] =
            (s32)(*wobjsp)[i].parent;
        ((f32 (*)[3])world_init_pos)[i][0] = (*wobjsp)[i].pos[0];
        ((f32 (*)[3])world_init_pos)[i][1] = (*wobjsp)[i].pos[1];
        ((f32 (*)[3])world_init_pos)[i][2] = (*wobjsp)[i].pos[2];
    }
    bulletproof_printf("---- ALLOC World Save State [%dK]\n", (mlmMemUsed - memBase) >> 10);
}

/* WorldSaveInitState: init each world, snapshot every object's parent link and
 * position for later restore, and build the display-node trees. The existing
 * exported name is retained pending a complete caller/name audit. */
void WorldSaveInitState(void) {
    char* base;

    WorldDisplay = 0;
    base = gWorldName;
    if (loaded_world != 0) {
        world_objects = InitWorldInfo((WorldInfo*)(base + 228), loaded_world);
        sSaveWorldInitState();
        world_default_root = world_root0;
        CreateWorldNode(world_objects, world_objects, 0);
        MBTreeSetFlags(world_root0, 0x1000, 1);
        WorldDisplay = 1;
    } else {
        world_objects = 0;
    }

    if (loaded_colworld != 0) {
        colworld_objects = InitWorldInfo((WorldInfo*)(base + 64), loaded_colworld);
        world_default_root = world_root1;
        CreateWorldNode(colworld_objects, colworld_objects, 0);
        MBTreeSetAltTex(world_root1, -2,
                        *(s32*)(base + 228 + offsetof(WorldInfo, whitetex)), 1);
        WorldDisplay = 2;
    } else {
        colworld_objects = 0;
    }

    WorldDisplay = WorldDisplay - 1;
    ToggleWorldDisplay();
}

/* WorldRestoreInitState: restore each object's snapshotted parent + position
 * and re-arm each active animation track. */
void WorldRestoreInitState(void) {
    char* base = sWorldNameAndInfo2;

    if ((world_init_parents == 0) || (world_init_pos == 0)) {
        return;
    }
    {
        /* WorldObj array base (gWorldInfo.wobjs); strength-reduced i*60
         * indexed addressing is load-bearing for target's lwzx/lfsx shape
         * (see WorldSaveInitState) - base pointer stays raw, per-field
         * displacements are offsetof(WorldObj,...) on that same raw pointer
         * (claim.law.offsetof-rename-preserves-protected-web) - WorldObj
         * .flags@0x10, .parent@0x18, .pos@0x1C. */
        u8** wobjsp = (u8**)(base + 228 + offsetof(WorldInfo, wobjs));
        s32 i;
        for (i = 0; i < *(s32*)(base + 228 + offsetof(WorldInfo, nwobjs)); i++) {
            *(u32*)(*wobjsp + i * 60 + offsetof(WorldObj, flags)) &= 0xC31FFFFF;
            *(u32*)(*wobjsp + i * 60 + offsetof(WorldObj, parent)) =
                ((u32*)world_init_parents)[i];
            *(f32*)(*wobjsp + i * 60 + offsetof(WorldObj, pos)) =
                world_init_pos[i * 3];
            *(f32*)(*wobjsp + i * 60 + offsetof(WorldObj, pos) + 4) =
                world_init_pos[i * 3 + 1];
            *(f32*)(*wobjsp + i * 60 + offsetof(WorldObj, pos) + 8) =
                world_init_pos[i * 3 + 2];
        }
        for (i = 0; i < *(s32*)(base + 228 + offsetof(WorldInfo, nworldanims)); i++) {
            /* animdata[i].seq (offset 0, this TU's local struct animdata -
             * see InitWorldInfo) != 0; worldanims[i].curframe reset. */
            if (*(u32*)(*(u8**)(base + 228 + offsetof(WorldInfo, animdata)) +
                         i * 160 + offsetof(struct animdata, seq)) != 0) {
                *(f32*)(*(u8**)(base + 228 + offsetof(WorldInfo, worldanims)) +
                        i * 16 + offsetof(struct worldanim, curframe)) =
                    sWorldZeroF;
            }
        }
    }
}

/* ToggleWorldDisplay: advance the display mode and show/hide the two scene
 * roots according to its low two bits. */
void ToggleWorldDisplay(void) {
    if (loaded_colworld != 0) {
        switch (WorldDisplay) {
        default: WorldDisplay = 1; break;
        case 1:  WorldDisplay = 2; break;
        case 2:  WorldDisplay = 3; break;
        case 3:  WorldDisplay = 1; break;
        }
    } else {
        WorldDisplay = 1;
    }
    if (world_root0 != 0) {
        if (WorldDisplay & 1) {
            MBTreeClearFlags(world_root0, 2, 0);
        } else {
            MBTreeSetFlags(world_root0, 2, 0);
        }
    }
    if (world_root1 != 0) {
        if (WorldDisplay & 2) {
            MBTreeClearFlags(world_root1, 2, 0);
        } else {
            MBTreeSetFlags(world_root1, 2, 0);
        }
    }
}

/* FinishLoadWorldAnim: poll/close the anim-tree read. */
s32 FinishLoadWorldAnim(void) {
    if (atree_finfo->status != 0) {
        atree_finfo->status = -1;
        SetupAtreeList(gWorldInfo.atreelist, gWorldInfo.model, -1);
        return 1;
    }
    return 0;
}

/* StartLoadWorldAnim: begin reading the "anim" file into the atree buffer. */
s32 StartLoadWorldAnim(void* dir) {
    if (gWorldInfo.atreelist != 0) {
        s32 size = FileSize(dir, "anim");
        atree_finfo = StartFileRead(dir, "anim", 0, size,
                                    gWorldInfo.atreelist, BGLoadWorldFile);
        return 1;
    }
    return 0;
}

/* WorldLoadModelStart: kick off the world model load. */
void WorldLoadModelStart(void) {
    MBOX_BGLoadModelDone();
}

/* WorldLoadModelDone: finish the world model load using the loaded handle. */
void WorldLoadModelDone(s32 a) {
    MBOX_BGLoadModelStart(a, gWorldInfo.model);
}

/* StartWorldLoad: multi-file "worlds"/"anim" load state machine. */
/* Compiler-compatibility wrapper, explicitly approved 2026-09-04; this is not
 * a recovered game structure. MWCC promotes the member to a register and forms
 * its address directly in that register. A plain pointer local instead pays an
 * extra home copy in StartWorldLoad and LoadWorldDone. This uses ordinary C,
 * adds no runtime memory access, and imposes no fixed bytes on modified builds. */
typedef struct WorldNameRef {
    char* base;
} WorldNameRef;

s32 StartWorldLoad(s32 arg) {
    WorldNameRef load;
    load.base = gWorldName;

    if (world_load_state < 0)
        return 1;
    switch (world_load_state) {
    case 0:
        if (loaded_world != 0) {
            s32 size = FileSize(load.base, "worlds");
            world_finfo = StartFileRead(load.base, "worlds", 0, size,
                                         loaded_world, BGLoadWorldFile);
            world_load_state = 1;
        } else {
            world_load_state = 2;
        }
        break;
    case 1:
        if (world_finfo->status != 0) {
            if (arg == 0)
                sSetupWorldHeader(loaded_world);
            world_finfo->status = -1;
            world_load_state = arg ? 100 : 2;
        }
        break;
    case 2:
        if (loaded_colworld != 0) {
            s32 size = FileSize(load.base, "colworlds");
            world_finfo = StartFileRead(load.base, "colworlds", 0, size,
                                         loaded_colworld, BGLoadWorldFile);
            world_load_state = 3;
        } else {
            world_load_state = 4;
        }
        break;
    case 3:
        if (world_finfo->status != 0) {
            if (arg == 0)
                sSetupWorldHeader(loaded_colworld);
            world_finfo->status = -1;
            world_load_state = arg ? 100 : 4;
        }
        break;
    case 4: {
        s32 model = *(s32*)(load.base + 228 + offsetof(WorldInfo, model)); /* gWorldInfo.model */

        *(s32*)(load.base + 228 + offsetof(WorldInfo, whitetex)) = /* gWorldInfo.whitetex */
            (s32)MBOX_FindTexture_Sub("AAAWHITE", 0, model, model, 1);
        world_load_state = 5;
    }
        /* fall through */
    case 5:
    default:
        return 1;
    }
    return 0;
}

/* BGLoadWorldFile: streamed-read progress callback.  status(+16)==2 -> done;
 * otherwise advance the running offset (+4) by the last chunk size (+8). */
void BGLoadWorldFile(s32* h) {
    if (h[4] == 2) {
        return;
    }
    h[1] = h[1] + h[2];
}

/* LoadWorldDone: finish a world load - alloc buffers, copy name, report mem.
 * All gWorldName/gWorldInfo stores go through the single sWorldNameAndInfo2 base
 * (gWorldName buffer; gWorldInfo fields live at +356/+360/+364). */
s32 LoadWorldDone(char* name) {
    s32* modelp;
    s32 freeBefore;
    s32 memBase;
    WorldNameRef load;
    s32 size;
    load.base = gWorldName;
    worldcol_mem_size = 0;
    worldanim_mem_size = 0;
    worldobj_mem_size = 0;
    if (name != 0 && FileExists(name, "worlds") != 0) {
        freeBefore = BytesFree();
        *(modelp = (s32*)(load.base + 228 + offsetof(WorldInfo, model))) = /* gWorldInfo.model */
            MBOX_AllocModel(name);
        worldobj_mem_size += freeBefore - BytesFree();
        memBase = mlmMemUsed;
        bulletproof_printf("----- WORLD %s, MEM: %d -> ", name, memBase);
        size = FileSize(name, "worlds");
        loaded_world = AllocMem(size);
        world_load_state = 0;
        worldcol_mem_size += size;
    } else {
        world_load_state = -1;
        return -1;
    }
    *(s32*)(load.base + 228 + offsetof(WorldInfo, whitetex)) = 0; /* gWorldInfo.whitetex */
    loaded_colworld = 0;
    strcpy(load.base, name);
    if (FileExists(name, "anim") != 0) {
        size = FileSize(name, "anim");
        *(s32*)(load.base + 228 + offsetof(WorldInfo, atreelist)) = /* gWorldInfo.atreelist */
            (s32)AllocMem(size);
        worldanim_mem_size += size;
    } else {
        *(s32*)(load.base + 228 + offsetof(WorldInfo, atreelist)) = 0; /* gWorldInfo.atreelist */
    }
    bulletproof_printf("%d  [WORLD=%dK]\n", mlmMemUsed,
                       (mlmMemUsed - memBase) >> 10);
    return *modelp;
}

/* sSetupWorldHeader: byte-swap the loaded world-file header in place.  Xbox is
 * little-endian so the file needs no fixup there (the Xbox build compiles this
 * to a 1-byte stub); on the big-endian GameCube the 0x78-byte header is 30
 * consecutive 32-bit words - a mix of counts/offsets, floats and two vec3s at
 * +0x24 and +0x30 - each of which is byte-reversed.  (The byte-swap helpers
 * sSwapU16/sSwapU32/sSwapF32 are defined above, before DoWorldAnimSub.) */
static void sSetupWorldHeader(u32* w) {
    f32* f = (f32*)w;
    s32 i;

    w[0] = sSwapU32(w[0]);
    w[1] = sSwapU32(w[1]);
    w[2] = sSwapU32(w[2]);
    w[3] = sSwapU32(w[3]);
    w[4] = sSwapU32(w[4]);
    w[5] = sSwapU32(w[5]);
    w[6] = sSwapU32(w[6]);
    w[7] = sSwapU32(w[7]);
    w[8] = sSwapU32(w[8]);
    f[15] = sSwapF32(f[15]);
    w[16] = sSwapU32(w[16]);
    w[17] = sSwapU32(w[17]);
    w[18] = sSwapU32(w[18]);
    w[19] = sSwapU32(w[19]);
    w[20] = sSwapU32(w[20]);
    w[21] = sSwapU32(w[21]);
    w[22] = sSwapU32(w[22]);
    w[23] = sSwapU32(w[23]);
    w[24] = sSwapU32(w[24]);
    w[25] = sSwapU32(w[25]);
    w[26] = sSwapU32(w[26]);
    w[27] = sSwapU32(w[27]);
    w[28] = sSwapU32(w[28]);
    w[29] = sSwapU32(w[29]);
    for (i = 0; i < 3; i++) {
        f[9 + i] = sSwapF32(f[9 + i]);
        f[12 + i] = sSwapF32(f[12 + i]);
    }
}

/* sFindWorldObj: by-name subtree walk shared by FindWORLDOBJ and
 * FindWorldObject; both call sites inline it. */
static inline WorldObj* sFindWorldObj(WorldObj* node, char* name) {
    s16 index;

    while (node != 0) {
        if (strcmp(name, node->desc) == 0) {
            return node;
        }
        index = node->childidx;
        if (index >= 0) {
            WorldObj* r = FindWorldObject(&world_objects[index], name);
            if (r != 0) {
                return r;
            }
        }
        index = node->nextidx;
        if (index >= 0) {
            node = &world_objects[index];
        } else {
            return 0;
        }
    }
    return 0;
}

/* FindWORLDOBJ: find an object by name from the current world root. */
WorldObj* FindWORLDOBJ(char* name) {
    return sFindWorldObj(world_objects, name);
}

/* FindWorldObject: recursive by-name subtree search. */
WorldObj* FindWorldObject(WorldObj* node, char* name) {
    while (node != 0) {
        if (strcmp(name, node->desc) == 0)
            return node;
        if (node->childidx >= 0) {
            WorldObj* r = FindWorldObject(&world_objects[node->childidx], name);
            if (r != 0)
                return r;
        }
        if (node->nextidx >= 0) {
            node = &world_objects[node->nextidx];
        } else {
            return 0;
        }
    }
    return 0;
}

/* ---- InitWorldInfo (0x800A9E1C) ------------------------------------------
 * Build one WorldInfo's runtime block from the loaded (little-endian) world
 * file image: fix up every table's endianness on the FIRST init only
 * (gWorldInfo.inited gates the swap; restores reuse the already-swapped
 * data), resolve the embedded offsets into pointers, derive the world
 * bounds/grid constants, allocate the coltri-checked and animdata arrays,
 * and arm the animation and particle-system tables.  Returns wobjs. */


WorldObj* InitWorldInfo(WorldInfo* wi, void* data) {
    s32* blob = (s32*)data;
    u8* base = (u8*)data;
    f32* fblob = (f32*)data;
    s32 memBase = mlmMemUsed;
    char* wg = gWorldName; /* base ptr; gWorldInfo.inited is *(s32*)(wg+228) */
    s32 i;
    s32 k;
    s32 n;
    s32 version;
    u8* p;
    f64 inv;
    f32 gsz;

    wi->wobjs = (struct worldobj*)(base + blob[1]);
    wi->ctris = (struct coltri*)(base + blob[3]);
    wi->gridrow = (struct GRIDROW*)(base + blob[8]);
    wi->grid = (struct GRIDENTRY*)(base + blob[5]);
    wi->gridobjlist = (char*)(base + blob[7]);
    wi->iteminfo = (struct iteminfo*)(base + blob[0x13]);
    wi->iteminst = (struct iteminst*)(base + blob[0x15]);
    wi->locators = (struct locator*)(base + blob[0x17]);

    if (*(s32*)(wg + 228 + offsetof(WorldInfo, inited)) == 0) {
        /* world objects (stride 0x3C); field offsets are WorldObj's (raw
         * walked pointer kept - a typed WorldObj* alias regressed the
         * analogous coltri/wobjsp loops elsewhere in this TU, verified). */
        for (i = 0; i < blob[0]; i++) {
            p = (u8*)wi->wobjs + i * 0x3C;
            *(u16*)(p + offsetof(WorldObj, triggertype)) =
                sSwapU16(*(u16*)(p + offsetof(WorldObj, triggertype)));
            *(u16*)(p + offsetof(WorldObj, nextidx)) =
                sSwapU16(*(u16*)(p + offsetof(WorldObj, nextidx)));
            *(u16*)(p + offsetof(WorldObj, childidx)) =
                sSwapU16(*(u16*)(p + offsetof(WorldObj, childidx)));
            *(u16*)(p + offsetof(WorldObj, nctris)) =
                sSwapU16(*(u16*)(p + offsetof(WorldObj, nctris)));
            *(u32*)(p + offsetof(WorldObj, flags)) =
                sSwapU32(*(u32*)(p + offsetof(WorldObj, flags)));
            *(f32*)(p + offsetof(WorldObj, rad)) =
                sSwapF32(*(f32*)(p + offsetof(WorldObj, rad)));
            *(u32*)(p + offsetof(WorldObj, ctriidx)) =
                sSwapU32(*(u32*)(p + offsetof(WorldObj, ctriidx)));
            *(u32*)(p + offsetof(WorldObj, parent)) =
                sSwapU32(*(u32*)(p + offsetof(WorldObj, parent)));
            *(u32*)(p + offsetof(WorldObj, nodeptr)) =
                sSwapU32(*(u32*)(p + offsetof(WorldObj, nodeptr)));
            for (k = 0; k < 3; k++) {
                *(f32*)(p + offsetof(WorldObj, pos) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(WorldObj, pos) + k * 4));
            }
        }
        /* collision triangles (stride 0x28); only coltri.pos (+0x08, this
         * TU's own local struct) is a named field - the rest (+0x00/+0x02
         * header, +0x04 unknown f32, +0x14 second vec3, +0x20.. tail) have
         * no GC-verified names, left raw. */
        for (i = 0; i < blob[2]; i++) {
            p = (u8*)wi->ctris + i * 0x28;
            *(u16*)(p + 0x00) = sSwapU16(*(u16*)(p + 0x00));
            *(u16*)(p + 0x02) = sSwapU16(*(u16*)(p + 0x02));
            *(u16*)(p + 0x20) = sSwapU16(*(u16*)(p + 0x20));
            *(u16*)(p + 0x22) = sSwapU16(*(u16*)(p + 0x22));
            *(u16*)(p + 0x24) = sSwapU16(*(u16*)(p + 0x24));
            *(u16*)(p + 0x26) = sSwapU16(*(u16*)(p + 0x26));
            *(f32*)(p + 0x04) = sSwapF32(*(f32*)(p + 0x04));
            for (k = 0; k < 3; k++) {
                *(f32*)(p + offsetof(struct coltri, pos) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(struct coltri, pos) + k * 4));
                *(f32*)(p + 0x14 + k * 4) = sSwapF32(*(f32*)(p + 0x14 + k * 4));
            }
        }
        /* grid rows (stride 8) */
        for (i = 0; i < blob[0x11]; i++) {
            p = (u8*)wi->gridrow + i * 8;
            *(u16*)(p + 0x00) = sSwapU16(*(u16*)(p + 0x00));
            *(u16*)(p + 0x02) = sSwapU16(*(u16*)(p + 0x02));
            *(u32*)(p + 0x04) = sSwapU32(*(u32*)(p + 0x04));
        }
        /* grid object index list (halfwords) */
        n = (s32)((u32)(blob[5] - blob[7]) >> 1);
        for (i = 0; i < n; i++) {
            u16* hp = (u16*)wi->gridobjlist + i;
            *hp = sSwapU16(*hp);
        }
        /* grid entries (words) */
        n = (s32)((u32)(blob[8] - blob[5]) >> 2);
        for (i = 0; i < n; i++) {
            u32* wp = (u32*)wi->grid + i;
            *wp = sSwapU32(*wp);
        }
        /* item infos (stride 0x50); fields are iteminfo/iteminfodata
         * (game/item.h) - IOFF resolves an iteminfodata field's absolute
         * offset off the walked p (raw pointer kept, per the offsetof-
         * fused-immediate counter-form; see wobjs loop note above). */
#define IOFF(f) (offsetof(iteminfo, item) + offsetof(iteminfodata, f))
        for (i = 0; i < blob[0x12]; i++) {
            p = (u8*)wi->iteminfo + i * 0x50;
            *(u32*)(p + offsetof(iteminfo, type)) =
                sSwapU32(*(u32*)(p + offsetof(iteminfo, type)));
            if (*(s32*)(p + offsetof(iteminfo, type)) != -1) {
                *(u16*)(p + IOFF(coltype)) = sSwapU16(*(u16*)(p + IOFF(coltype)));
                *(u16*)(p + IOFF(colflags)) = sSwapU16(*(u16*)(p + IOFF(colflags)));
                *(u16*)(p + IOFF(value)) = sSwapU16(*(u16*)(p + IOFF(value)));
                *(u16*)(p + IOFF(armor)) = sSwapU16(*(u16*)(p + IOFF(armor)));
                *(u16*)(p + IOFF(hitpoints)) = sSwapU16(*(u16*)(p + IOFF(hitpoints)));
                *(u16*)(p + IOFF(activetype)) = sSwapU16(*(u16*)(p + IOFF(activetype)));
                *(u16*)(p + IOFF(activeoff)) = sSwapU16(*(u16*)(p + IOFF(activeoff)));
                *(u16*)(p + IOFF(activeon)) = sSwapU16(*(u16*)(p + IOFF(activeon)));
                *(f32*)(p + IOFF(radius)) = sSwapF32(*(f32*)(p + IOFF(radius)));
                *(f32*)(p + IOFF(height)) = sSwapF32(*(f32*)(p + IOFF(height)));
                *(f32*)(p + IOFF(xdim)) = sSwapF32(*(f32*)(p + IOFF(xdim)));
                *(f32*)(p + IOFF(zdim)) = sSwapF32(*(f32*)(p + IOFF(zdim)));
                *(u32*)(p + IOFF(mbflags)) = sSwapU32(*(u32*)(p + IOFF(mbflags)));
                *(u32*)(p + IOFF(properties)) = sSwapU32(*(u32*)(p + IOFF(properties)));
                *(u32*)(p + IOFF(subtype)) = sSwapU32(*(u32*)(p + IOFF(subtype)));
                *(u32*)(p + IOFF(atreeheader)) = sSwapU32(*(u32*)(p + IOFF(atreeheader)));
                for (k = 0; k < 3; k++) {
                    *(f32*)(p + IOFF(coloffset) + k * 4) =
                        sSwapF32(*(f32*)(p + IOFF(coloffset) + k * 4));
                }
            } else {
                *(u32*)(p + IOFF(subtype)) = sSwapU32(*(u32*)(p + IOFF(subtype)));
                for (k = 0; k < 16; k++) {
                    *(u16*)(p + IOFF(coltype) + k * 2) =
                        sSwapU16(*(u16*)(p + IOFF(coltype) + k * 2));
                }
            }
        }
#undef IOFF
        /* item instances (stride 0x3C); fields are iteminst (game/item.h).
         * The 0x30..0x3C switch-case payload is iteminst.params, an opaque
         * u8[12] union whose per-type breakdown has no header names - left
         * raw. */
        for (i = 0; i < blob[0x14]; i++) {
            p = (u8*)wi->iteminst + i * 0x3C;
            *(u16*)(p + offsetof(iteminst, index)) =
                sSwapU16(*(u16*)(p + offsetof(iteminst, index)));
            *(u16*)(p + offsetof(iteminst, ctriidx)) =
                sSwapU16(*(u16*)(p + offsetof(iteminst, ctriidx)));
            *(u16*)(p + offsetof(iteminst, nctris)) =
                sSwapU16(*(u16*)(p + offsetof(iteminst, nctris)));
            switch (wi->iteminfo[*(s16*)(p + offsetof(iteminst, index))].type) {
            case 2:
                *(u16*)(p + 0x34) = sSwapU16(*(u16*)(p + 0x34));
                *(u32*)(p + 0x30) = sSwapU32(*(u32*)(p + 0x30));
                break;
            case 5:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                *(u16*)(p + 0x32) = sSwapU16(*(u16*)(p + 0x32));
                *(u16*)(p + 0x38) = sSwapU16(*(u16*)(p + 0x38));
                *(u16*)(p + 0x3A) = sSwapU16(*(u16*)(p + 0x3A));
                break;
            case 4:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                *(u16*)(p + 0x32) = sSwapU16(*(u16*)(p + 0x32));
                *(u16*)(p + 0x38) = sSwapU16(*(u16*)(p + 0x38));
                *(f32*)(p + 0x34) = sSwapF32(*(f32*)(p + 0x34));
                break;
            case 3:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                *(u16*)(p + 0x32) = sSwapU16(*(u16*)(p + 0x32));
                *(u16*)(p + 0x34) = sSwapU16(*(u16*)(p + 0x34));
                *(u16*)(p + 0x36) = sSwapU16(*(u16*)(p + 0x36));
                break;
            case 9:
                *(u32*)(p + 0x30) = sSwapU32(*(u32*)(p + 0x30));
                break;
            case 11:
                *(u32*)(p + 0x30) = sSwapU32(*(u32*)(p + 0x30));
                *(u32*)(p + 0x34) = sSwapU32(*(u32*)(p + 0x34));
                break;
            case 12:
                *(u32*)(p + 0x30) = sSwapU32(*(u32*)(p + 0x30));
                *(f32*)(p + 0x34) = sSwapF32(*(f32*)(p + 0x34));
                *(f32*)(p + 0x38) = sSwapF32(*(f32*)(p + 0x38));
                break;
            case 13:
                *(u16*)(p + 0x38) = sSwapU16(*(u16*)(p + 0x38));
                *(u16*)(p + 0x3A) = sSwapU16(*(u16*)(p + 0x3A));
                *(f32*)(p + 0x30) = sSwapF32(*(f32*)(p + 0x30));
                *(u32*)(p + 0x34) = sSwapU32(*(u32*)(p + 0x34));
                break;
            case 10:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                *(u16*)(p + 0x32) = sSwapU16(*(u16*)(p + 0x32));
                break;
            case 1:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                break;
            case 6:
                *(u16*)(p + 0x30) = sSwapU16(*(u16*)(p + 0x30));
                *(u16*)(p + 0x32) = sSwapU16(*(u16*)(p + 0x32));
                break;
            }
            for (k = 0; k < 3; k++) {
                *(f32*)(p + offsetof(iteminst, pos) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(iteminst, pos) + k * 4));
                *(f32*)(p + offsetof(iteminst, pyr) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(iteminst, pyr) + k * 4));
            }
        }
        /* locators (stride 0x1C); fields are locator (game/item.h) */
        for (i = 0; i < blob[0x16]; i++) {
            p = (u8*)wi->locators + i * 0x1C;
            *(u16*)(p + offsetof(locator, index)) =
                sSwapU16(*(u16*)(p + offsetof(locator, index)));
            for (k = 0; k < 3; k++) {
                *(f32*)(p + offsetof(locator, pos) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(locator, pos) + k * 4));
                *(f32*)(p + offsetof(locator, pyr) + k * 4) =
                    sSwapF32(*(f32*)(p + offsetof(locator, pyr) + k * 4));
            }
        }
    }

    wi->nwobjs = blob[0];
    wi->nctris = blob[2];
    wi->niteminfos = blob[0x12];
    wi->niteminsts = blob[0x14];
    wi->nlocators = blob[0x16];
    wi->worldmin[0] = fblob[9];
    wi->worldmin[1] = fblob[10];
    wi->worldmin[2] = fblob[11];
    wi->worldmax[0] = fblob[12];
    wi->worldmax[1] = fblob[13];
    wi->worldmax[2] = fblob[14];
    wi->worldsize[0] = wi->worldmax[0] - wi->worldmin[0];
    wi->worldsize[1] = wi->worldmax[1] - wi->worldmin[1];
    wi->worldsize[2] = wi->worldmax[2] - wi->worldmin[2];
    for (i = 0; i < 3; i++) {
        wi->worldcenter[i] =
            (f32)(sWorldHalf * wi->worldsize[i] + wi->worldmin[i]);
    }
    wi->gridsize = fblob[0xF];
    gsz = fblob[0xF];
    if (!sWorldFloatEqual(gsz, sWorldZeroF)) {
        inv = sWorldOne / gsz;
    } else {
        inv = sWorldZero;
    }
    wi->invgridsize = (f32)inv;
    wi->gridnumx = blob[0x10];
    wi->gridnumz = blob[0x11];
    wi->checknum = 1;
    InitDynobjGrid();
    wi->coltrichecked = AllocMem(blob[2]);
    for (i = 0; i < blob[2]; i++) {
        wi->coltrichecked[i] = 0;
    }

    /* header magic: 0xF00BABvv, vv = format version */
    if (((u32)blob[0x18] & 0xF00BAB00) == 0xF00BAB00) {
        version = blob[0x18] & 0xFF;
    } else {
        version = 0;
    }

    if (version >= 1 && blob[0x19] != 0) {
        if (*(s32*)(wg + 228 + offsetof(WorldInfo, inited)) == 0) {
            wi->animheader = SetupAnimHeader(base + blob[0x19], 0);
        }
        wi->worldanims = (struct worldanim*)(base + blob[0x1B]);
        if (*(s32*)(wg + 228 + offsetof(WorldInfo, inited)) == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                /* fields are struct worldanim (this TU's own local struct,
                 * also used by DoWorldAnimSub) */
                p = (u8*)wi->worldanims + i * 0x10;
                *(u16*)(p + offsetof(struct worldanim, objidx)) =
                    sSwapU16(*(u16*)(p + offsetof(struct worldanim, objidx)));
                *(u16*)(p + offsetof(struct worldanim, nframes)) =
                    sSwapU16(*(u16*)(p + offsetof(struct worldanim, nframes)));
                *(u16*)(p + offsetof(struct worldanim, fixed)) =
                    sSwapU16(*(u16*)(p + offsetof(struct worldanim, fixed)));
                *(u16*)(p + offsetof(struct worldanim, state)) =
                    sSwapU16(*(u16*)(p + offsetof(struct worldanim, state)));
                *(f32*)(p + offsetof(struct worldanim, curframe)) =
                    sSwapF32(*(f32*)(p + offsetof(struct worldanim, curframe)));
                *(u32*)(p + offsetof(struct worldanim, data)) =
                    sSwapU32(*(u32*)(p + offsetof(struct worldanim, data)));
            }
        }
        wi->nworldanims = blob[0x1A];
        wi->animdata = AllocMem(blob[0x1A] * 0xA0);
        if (*(s32*)(wg + 228 + offsetof(WorldInfo, inited)) == 0) {
            for (i = 0; i < blob[0x1A]; i++) {
                /* fields are struct animdata (defined near the top of this
                 * TU, PDB-verified 0xA0) - offsetof on the same raw walked
                 * pointer, no typed alias (multi-field loop; see the
                 * offsetof-fused-immediate-counter / multifield-alias-
                 * defeats-indexed-addressing laws). */
                p = (u8*)wi->animdata + i * 0xA0;
                *(u16*)(p + offsetof(struct animdata, pidx)) =
                    sSwapU16(*(u16*)(p + offsetof(struct animdata, pidx)));
                *(u16*)(p + offsetof(struct animdata, nidx)) =
                    sSwapU16(*(u16*)(p + offsetof(struct animdata, nidx)));
                *(u32*)(p + offsetof(struct animdata, used)) =
                    sSwapU32(*(u32*)(p + offsetof(struct animdata, used)));
                *(u32*)(p + offsetof(struct animdata, keycount)) =
                    sSwapU32(*(u32*)(p + offsetof(struct animdata, keycount)));
                *(u32*)(p + offsetof(struct animdata, seq)) =
                    sSwapU32(*(u32*)(p + offsetof(struct animdata, seq)));
                for (k = 0; k < 3; k++) {
                    *(f32*)(p + offsetof(struct animdata, ppyr) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, ppyr) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, npyr) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, npyr) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, xpyr) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, xpyr) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, ppos) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, ppos) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, npos) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, npos) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, xpos) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, xpos) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, pscale) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, pscale) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, nscale) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, nscale) + k * 4));
                    *(f32*)(p + offsetof(struct animdata, xscale) + k * 4) =
                        sSwapF32(*(f32*)(p + offsetof(struct animdata, xscale) + k * 4));
                }
            }
        }
        for (i = 0; i < wi->nworldanims; i++) {
            if (!(wi->worldanims[i].fixed & 0x8000)) {
                wi->worldanims[i].data =
                    base + (s32)wi->worldanims[i].data;
                wi->worldanims[i].fixed |= 0x8000;
            }
            InitAnimData(&wi->animdata[i], wi->worldanims[i].data);
            wi->worldanims[i].state = 0x101;
            wi->wobjs[wi->worldanims[i].objidx].flags |=
                0x2000000;
        }
    } else {
        wi->animheader = 0;
        wi->worldanims = 0;
        wi->nworldanims = 0;
        wi->animdata = 0;
    }

    if (version >= 2 && blob[0x1D] != 0) {
        wi->worldpsys = (struct WORLDPSYS*)(base + blob[0x1D]);
        wi->nworldpsys = blob[0x1C];
        if (*(s32*)(wg + 228 + offsetof(WorldInfo, inited)) == 0) {
            for (i = 0; i < blob[0x1C]; i++) {
                AtreeXlatPSys((u8*)wi->worldpsys + i * 0x138);
            }
        }
    } else {
        wi->worldpsys = 0;
        wi->nworldpsys = 0;
    }

    wi->inited = 1;
    bulletproof_printf("---- ALLOC World Data [%dK]\n", (mlmMemUsed - memBase) >> 10);
    return wi->wobjs;
}

/* WorldObjGetAllFlags: OR the +0x10 flag word across the +0x18 parent list. */
u32 WorldObjGetAllFlags(WorldObj* o) {
    u32 acc = 0;
    while (o != 0) {
        acc |= o->flags;
        o = o->parent;
    }
    return acc;
}

/* CreateWorldNode: recursively build g3d display nodes for the object tree. */
void CreateWorldNode(WorldObj* base, WorldObj* obj, void* parent) {
    while (1) {
        if (obj->flags & 0x800) {
            obj->nodeptr = NewWorldObject(obj, parent);
            if (!(obj->flags & 0x10000000)) {
                WorldPsysActivate(obj);
            }
        } else if (obj->nodeptr == (struct mbnode*)1 ||
                   (obj->flags & 0x80000000)) {
            obj->nodeptr = NewWorldObject(obj, parent);
            MBOX_SetObject(obj->nodeptr, obj);
            obj->flags |= 0x80000000;
        } else {
            obj->nodeptr = NewWorldObject(obj, parent);
        }
        if (obj->flags & 0x100) {
            obj->flags &= -59;
        }
        if (obj->childidx >= 0) {
            CreateWorldNode(base, &base[obj->childidx], obj);
        }
        if (obj->nextidx < 0) {
            return;
        }
        obj = &base[obj->nextidx];
    }
}

/* WorldPsysDeActivate: if the object's psys-active bit (0x00800000) is set,
 * free the particle system, clear that bit and set the "was-active" bit
 * (0x00400000). */
s32 WorldPsysDeActivate(WorldObj* o) {
    if (o->flags & 0x00800000) {
        MBRemovePsys(o->nodeptr);
        o->flags &= ~0x00800000;
        o->flags |= 0x00400000;
    }
    return 1;
}

/* WorldPsysActivate: look up the "PSYS<id>" template in gWorldInfo.worldpsys
 * and spawn the particle system for this object (with GetWorldPsysIdx inlined
 * as the id search). */
/* GetWorldPsysIdx (Xbox local fn, inlined here): find template by id char. */
static inline s32 GetWorldPsysIdx(s8 id, char* base, u8* tbl) {
    s32 i;

    i = 0;

    for (; i < *(s32*)(base + 228 + offsetof(WorldInfo, nworldpsys)); i++) {
        if ((s8)tbl[i * 312 + offsetof(struct WORLDPSYS, id)] == id) {
            return i;
        }
    }
    ErrorPrintf("Unable to find world psys '%c'", id);
    return -1;
}

s32 WorldPsysActivate(WorldObj* obj) {
    char* base = gWorldName;
    char* tag;
    s32 i;
    f32 pos[3];
    f32* posp;
    u8** wpsp;

    if (obj->flags & 0x00800000) {
        goto done;
    }

    tag = strstr((char*)obj, "PSYS");
    if (tag == NULL) {
        ErrorPrintf("World psys: bad name: %s", obj);
        return 0;
    }

    i = GetWorldPsysIdx((s8)tag[4], base,
                        *(wpsp = (u8**)(base + 228 + offsetof(WorldInfo, worldpsys))));
    if (i < 0) {
        goto done;
    }

    posp = NULL;
    if (obj->nctris > 0) {
        /* &coltri[ctriidx].pos[0] (coltri.pos @0x08); pre-folding the +8
         * into ct itself (instead of a typed coltri* with ->pos[k]) is
         * load-bearing for target's lfs 0/4/8(r3) shape - a typed alias
         * regressed real 0->21 (verified). */
        u8* ct = *(u8**)(base + 228 + offsetof(WorldInfo, ctris)) +
                 obj->ctriidx * 40 + offsetof(struct coltri, pos);
        pos[0] = (f32)(-1.0 * *(f32*)ct);
        pos[1] = (f32)(-1.0 * *(f32*)(ct + sizeof(f32)));
        pos[2] = (f32)(-1.0 * *(f32*)(ct + 2 * sizeof(f32)));
        posp = pos;
    }
    MBNewWorldPsys(0, obj->nodeptr,
                   *wpsp + i * 312,
                   obj->flags & 0x1000, obj, posp);
    obj->flags &= ~0x00400000;
    obj->flags |= 0x00800000;

done:
    ((G3DNode*)obj->nodeptr)->dflags &= ~2;
    return 1;
}

/* NewWorldObject: create one object's g3d display node. */
void* NewWorldObject(WorldObj* obj, WorldObj* parent) {
    G3DNode* node;
    void* p;
    WorldObj* tmp;
    if (parent == 0)
        p = world_default_root;
    else
        p = parent->nodeptr;
    node = MBNewNode(p, 0, 1);
    node->x = obj->pos[0];
    node->y = obj->pos[1];
    node->z = obj->pos[2];
    if (parent != 0) {
        if (!(obj->flags & 0x01001000)) {
            if (parent->flags & 0x01001000) {
                ErrorPrintf("World obj with dynamic parent");
            }
            obj->pos[0] = parent->pos[0] + obj->pos[0];
            obj->pos[1] = parent->pos[1] + obj->pos[1];
            obj->pos[2] = parent->pos[2] + obj->pos[2];
        }
    }
    tmp = obj->parent;
    obj->parent = parent;
    MBTreeSetFlags(node, tmp, 0);
    if (parent != 0) {
        if (parent->flags & 0x02000000) {
            obj->flags |= 0x02000000;
        }
    }
    if ((obj->flags & 1) && !(obj->flags & 0x1000)) {
        MBTreeSetFlags(node, 4, 0);
    }
    if (obj->flags & 0x8000) {
        MBTreeSetFlags(node, 1, 0);
    }
    if (obj->flags & 0x400) {
        MBTreeSetZsortAdd(node, -2, 1);
    }
    return node;
}
