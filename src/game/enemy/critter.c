/* game/enemy/critter.c: .text 0x80034CFC-0x80042394, 85 functions.
 *
 * Built with cflags_demo + `-inline auto,deferred` (configure.py).  With deferred
 * code generation the functions are emitted in reverse source order, so the
 * functions below appear last-address-first.
 *
 * CritterSetDifficulty and CritterReleasePlayer are plain statics on purpose:
 * compiled early they pool 4.5f/-0.1f in the original order, and mwld strips
 * them (making either `static inline`, or deleting CritterReleasePlayer,
 * fails the build).
 */
#include "common.h"
#include "game/world/items.h"
#include "game/world/worldcol.h"
#include "game/ps2/ml_error.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/anim/anim.h"
#include "game/anim/atree.h"
#include "game/audio/audio.h"
#include "game/sound/sounds.h"
#include "game/world/glue.h"
#include "game/world/dyngrid.h"
#include "game/world/world.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/combat.h"
#include "game/boss/boss.h"
#include "game/boss/bosscam.h"
#include "game/ui/btext.h"
#include "game/ui/tutorial.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
/* CritterTimedSlotActive, CritterNoHitSub, CritterFindMoveType,
 * CritterSetFxHitTime and CritterBossAI read Time through a volatile
 * cast at the marked sites: a plain read there changes the code. */
#include "game/game/gamedefs.h"
#include "game/enemy/critter.h"
#include "game/sfx/sfx.h"
#include "game/enemy/enemy.h"
#include "game/mbobject.h"
/* MLFILE, a copy of include/game/sys/ml_mem.h's: this file cannot include
 * that header (see the note at AllocFile). */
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

/* Xbox struct fileinfo (misc.h, 0x12C).  Xbox types `complete` as
 * void (*)(struct fileinfo *); GC only stores it (ml_mem.c StartFileRead). */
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
} MLFILE; /* size 0x12C */

#endif

#include "game/game/player.h"

/*
 * critter.c: Xbox CRITTER.OBJ.  Every GC function name but
 * CritterMoveNodeColSub appears in the Xbox CRITTER.OBJ function list
 * (research/xbox_symbols/functions_by_module.txt).  In the GC link order it
 * sits between controls.c and dbmodes.c (config/GUNE5D/splits.txt).
 */

#define offsetof(type, memb) ((u32) & ((type*)0)->memb)


/* CritterDamageDef (Xbox crit_damage, 0x50): one DAMG record, file->damage[]. */
typedef struct CritterDamageDef {
    s16 type;                /* 0x00 Xbox CRIT_DMG_*: 0 NODE, 1 FIREBALL, 4 CONE,
                              * 7 GRAB, 9 SPEWCOINS ... (CritterDoDamage's switch) */
    s16 flags;       /* 0x02 bit tests: 0x4000/0x1000/0x2000/0x800/0x40/8/4/1 */
    u32 dmgtype;               /* 0x04 DMG_* flags passed to damage_player and the
                               * effect (DMG_ARROW, DMG_STICKY tested in
                               * CritterDoDamageFX) */
    f32 hitrad;             /* 0x08 player hit radius; effect physics radius (x node scale) */
    f32 radius;         /* 0x0C reach: fire max distance, effect damage radius */
    f32 minrad;          /* 0x10 fire min distance */
    f32 angle;                    /* 0x14 fire direction yaw offset */
    f32 arc;                     /* 0x18 Effects[].mindp cosine; CritterDoDamage's
                                     * SPEWCOINS case passes acosf(arc) */
    f32 pitch;                    /* 0x1C fire direction pitch offset */
    f32 offset[3];                  /* 0x20 offset in critter or move-node space */
    f32 amount;                       /* 0x2C damage, x gCurLevel->ene_damage */
    f32 speed_min;                       /* 0x30 launch speed (lerp low end by difficulty) */
    f32 speed_max;                         /* 0x34 lerp high end */
    f32 weight;                            /* 0x38 CalcTargetDir/SfxSetPhysics weight argument */
    f32 duration;                           /* 0x3C SfxSetMorph time (15 if <= 0) */
    s16 fxidx;                               /* 0x40 file->sfx[] index of the effect started */
    s16 hitfxidx;                                      /* 0x42 file->sfx[] index played on hit */
    s16 loopfxidx;                            /* 0x44 file->sfx[] index: first SfxSetMorph texture */
    s16 endfxidx;                                    /* 0x46 file->sfx[] index: second SfxSetMorph texture */
    f32 dyaw;                                       /* 0x48 random yaw range for FIREBALL */
    f32 dummy2;                                             /* 0x4C no reader */
} CritterDamageDef;                  /* size 0x50 */

/* CritterColDescriptor (Xbox crit_colnode, 0x50): one NODE record,
 * file->colnodes[]; CritterHitNode.colnode points at it.  _pad48 is Xbox
 * dummy1/dummy2. */
typedef struct CritterColDescriptor {
    char node[0x10];   /* 0x00 atree node name (e.g. "NODE#00" in
                            * DRAGON.WAD); CritterDamage builds the broken-part
                            * name with sprintf("%sD%s", prefix, node)         */
    s16 flags;             /* 0x10 enum CritterColnodeFlag                    */
    s16 destroyidx;           /* 0x12 file->damage[] index (CritterInitColnodes) */
    s16 nodeidx;           /* 0x14 atree index of `node` (CritterInitMoves)    */
    s16 zmod;           /* 0x16 MBTreeSetZsortAdd priority                    */
    f32 maxdist;     /* 0x18 CritterLineRootColSub rejects the node past
                                * this range (<=0 == uncapped)                  */
    f32 priority;        /* 0x1C CritterLineRootColSub score is
                                  * dist / (priority * (dot - thresh))         */
    f32 offset[3];           /* 0x20 offset from the node (GetWorldMat)          */
    f32 rad;                 /* 0x2C collision radius                          */
    char flashnode[0x10];             /* 0x30 node to flash on hit: an atree node name,
                                  * or '+'/'-' and a digit: N child/parent links
                                  * up from mbnode (CritterInitColnodes)        */
    f32 damagemul;               /* 0x40 CritterDamage multiplies damage to this node */
    f32 maxdamage;               /* 0x44 node damage cap, x spawn health           */
    u8 _pad48[8];
} CritterColDescriptor;

/* CritterSfxRecord (Xbox crit_sfx, 0x50): one SFXX record, file->sfx[].
 * CritterInitSfx resolves its ids; CritterDoSfx plays it. */
typedef struct CritterSfxRecord {
    u32 flags;              /* 0x00 texture/effect kind bits (& 0x0F000100 branch)   */
    s32 nextfxidx;           /* 0x04 next linked sfx-record index (-1 == none)        */
    s32 sfxidx;            /* 0x08 texmod/texture or effect id (<0 == unresolved) */
    s32 sndidx;                /* 0x0C cached audio sound id (<0 == unresolved)         */
    char fxdesc[0x10];              /* 0x10 texmod/effect name                               */
    char snddesc[0x10];            /* 0x20 sound name, a sprintf format (CritterInitSfx) */
    f32 offset[3];                     /* 0x30 position offset, x node scale (CritterDoSfx) */
    f32 maxlen;                           /* 0x3C psys emit time / StartFXSub duration /
                                          * skin-fx length in seconds                    */
    f32 rate;                             /* 0x40 psys emit rate / SetSkinFX value       */
    s16 zmod;                      /* 0x44 InitCustomEffect argument 3; SetSkinFX argument 4 */
    s16 alphamod;                        /* 0x46 InitCustomEffect argument 4; psys speed x 0.01 */
    u32 color;                        /* 0x48 MBTreeSetColor RGBA (sentinel 0xFFFFFFFF == none) */
    f32 scale;                              /* 0x4C uniform Effects[].node scale (CritterDoSfxSub) */
} CritterSfxRecord;                      /* size 0x50 */

/* CritterPattern (Xbox crit_pattern, 0x50): one PTRN record.  _pad00 is
 * Xbox name[16], _pad18 dummy1/dummy2. */
typedef struct CritterPattern {
    u8 _pad00[0x10];
    s16 flags;
    s16 priority;              /* 0x12 only byte-swapped; no reader in src/game */
    f32 interval;
    u8 _pad18[8];
    s16 moveidx[8];         /* 0x20 the pattern's moves, -1 padded
                             * (CHIMERA.WAD: {6, 6, -1 x6}, {9, 10, -1 x6}) */
    CritterTargetCriteria vis; /* 0x30 */
} CritterPattern;



/* .sbss 0x80344628..0x8034463C.  crit_debug is an Xbox CRITTER.OBJ static;
 * the MaxCrit* names are Xbox CRITTER globals (public int) as the sibling
 * project read them from the PDB's global-symbol stream (its critter.c).  The
 * `= 0` initialisers keep them ahead of crit_load_desc: as tentative
 * definitions they move and the build fails. */
static s32 crit_debug;
s32 MaxCritInsts = 0;
s32 MaxCritMoves = 0;
s32 MaxCritPatterns = 0;
s32 MaxCritColnodes = 0;

/* Xbox CritterNewID: next Critter.id, 1..4095 (CritterEmptyInst). */
static u16 CritterNewID = 1;

/* sys/ml_mem.c and ps2/ml_fmath.c functions, here and below, are declared here
 * and not via game/sys/ml_mem.h and game/ps2/ml_fmath.h: this file was
 * compiled against other prototypes for MBSetupWad, SlowNormalVector and
 * YawMat3 (see the notes there), which would conflict with those headers. */
extern void *AllocFile(const char *wad, const char *name);
extern void *memset(void *dst, int c, u32 n);
extern void *memcpy(void *dst, const void *src, u32 n);
extern void  GetYawPitch(const f32 *vector, f32 *yaw, f32 *pitch);
extern void  ExtractPYR(void *matrix, f32 *angles);
extern void  CreatePYRMatrix(void *matrix, const f32 *angles);
extern u32   RandInt(u32 limit);
struct Item;
extern void  MulVecMat3(const f32 *vector, f32 *out, const f32 *matrix);
extern void  MulVecMat4(const f32 *vector, f32 *out, const f32 *matrix);
extern void  MulBodyVecMat4(const f32 *vector, f32 *out, const f32 *matrix);
extern f32   NormalVector(f32 *vector);
extern f32   NormalVector2D(f32 *vector);
/* ml_fmath.c defines it returning f64; CritterCalcTarget was compiled against
 * an f32 return (declaring f64 fails the build). */
extern f32   SlowNormalVector(f32 *vector);
extern f32   fqdist(f32 x, f32 z);
extern void  CopyMat3(const f32 *src, f32 *dst);
extern void  CopyMat4(const f32 *src, f32 *dst);
extern void  MulVec4Mat3(const f32 *src, f32 *dst, const f32 *matrix);
/* CritterSubnode (Xbox crit_animinst, 0x54): one extra animation tree of a
 * critter (CritterAddAnimInsts); _pad4C is Xbox seqblockidx. */
typedef struct CritterSubnode {
    /* 0x00 */ atree atree;
    /* 0x48 */ struct mbnode *root;
    /* 0x4C */ u8 _pad4C[4];
    /* 0x50 */ struct CritterSubnode *next;
} CritterSubnode;              /* size 0x54 */

/* Xbox crit_load_desc: the descriptor whose model CritterLoadStartNext is
 * loading. */
static struct CritterDescriptor *crit_load_desc;
/* Xbox atree_finfo: the anim file read CritterLoadDone started. */
static MLFILE *atree_finfo;
/* Xbox crit_colidx/crit_skipcol: the scan CritterCollideStart begins. */
static int crit_colidx;
static Critter *crit_skipcol;
/* sys/ml_mem.c; see the note at AllocFile.  The first argument is the
 * directory, the second the file name (ml_mem.c builds "%s/%s"). */
extern s32   FileSize(char *wad, const char *name);
extern MLFILE *StartFileRead(char *wad, char *name, int mode, int size,
                             char *dest, void *callback);

/* CritterFileHeader (Xbox crit_header, 0x50): one loaded CRITTER wad.
 * CritterInitHeader fills the eight (count, pointer) pairs with MBGetFromWad.
 * In all 18 CRITTER/*.WAD on the disc the wad is `u32 dirOffset;
 * u32 sectionCount; u32 0; u32 0;`, the sections back to back, then 16-byte
 * directory entries `char tag[4] (reversed); u32 offset; u32 count;
 * u32 count`, and every section's size is its count times its record size:
 *   SFXX 0x50 CritterSfxRecord      DAMG 0x50 CritterDamageDef
 *   DESC 0x30 CritterDescriptor     ADDA 0x30 CritterAddAnim
 *   NODE 0x50 CritterColDescriptor  MOVE 0x90 CritterMove
 *   PTRN 0x50 CritterPattern        TYPE 0x140 CritterPackedType */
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

/* CritterAddAnim (Xbox crit_addanim, 0x30): one ADDA record.  CritterInitHeader
 * links the records onto their type's CritterPackedType.addanim list;
 * CritterAddAnimInsts instantiates them.  _pad0C/_pad2C are Xbox
 * dummy1/dummy2. */
typedef struct CritterAddAnim {
    s16 addtoidx;    /* 0x00 owning type in file->crittypes[]          */
    s16 flags;        /* 0x02 bit 1: parent to `node` (else critter root); clear: EnemyRootNode */
    struct atreeheader *atreehdr; /* 0x04 AtreeMatch(desc) result (CritterLoadFinish) */
    struct CritterAddAnim *next; /* 0x08 next entry linked onto the same type      */
    u8 _pad0C[4];
    char desc[8];      /* 0x10 atree name (AtreeMatch)                 */
    char node[8]; /* 0x18 AtreeFindNode(&c->atree, node, 8)       */
    f32 offset[3];      /* 0x20 position of the new node in its parent */
    u8 _pad2C[4];
} CritterAddAnim;   /* size 0x30 */

extern f32   atan2(f32 y, f32 x);
/* ps2/ml_fmath.c; see the note at AllocFile.  ml_fmath.c defines
 * YawMat3(matrix, angle); this file's calls evaluate the angle first, and
 * declaring (matrix, angle) fails the build (P15). */
extern void  YawMat3(f32 angle, f32 *matrix);
extern void  WPitchMat3(f32 *matrix, f32 angle);
extern void  YawVec3(f32 *source, f32 *out, f32 angle);
extern void  PitchVec3(f32 *source, f32 *out, f32 angle);
extern f32   Random(f32 range);
extern s32   toupper(s32 c);
/* ml_mem.c defines it returning u8; CritterInitHeader was compiled against an
 * int return and truncates later (declaring u8 fails the build). */
extern s32   MBSetupWad(s32 *wad, s32 base);
extern s32   MBGetFromWad(s32 *wad, s32 key, s32 *sizeOut);
struct mbnode;
/* MWCC intrinsic: compiles to an inline fabs (no call). */
extern f64   __fabs(f64 x);
/* ps2/ml_fmath.c; see the note at AllocFile. */
extern f32   unitmat[12];
/* Xbox CRITTER.OBJ data (shadowdesc, crit_player_roar_damage_mul,
 * crit_player_damage_mul); GC .data 0x8011AEA0..0x8011AED4. */
static char *shadowdesc[3] = { "SHADOW1L1", "SHADOW2L1", "SHADOW3L1" };
static f32 crit_player_roar_damage_mul[5] = { 1.0f, 1.0f, 1.5f, 2.0f, 2.0f };
static f32 crit_player_damage_mul[5] = { 1.0f, 1.0f, 0.5f, 0.3f, 0.2f };
/* .sbss 0x8034464C..0x80344670, allocated in reverse declaration order after
 * crit_skipcol.  Xbox CRITTER globals: the sibling project gives these names
 * as the PDB's ("public SBSS objects, Xbox CRITTER names"), with widths
 * matching the GC accesses.  CritterInit sets SafeRockIdx to -1. */
s32 NumCritterInsts; /* used extent of CritterInsts, not a live count */
s32 NumCritterAnimInsts; /* used extent of CritterAnimInsts */
s16 CritterCounter; /* ProcessCritterList call count; CritterAllocType stamps it into desc->didcount */
s32 CritterFileNum; /* used entries of CritterMem/CritterHeader */
s32 CritterNActivePlayers; /* players in state 1 (CritterInitPlayerData) */
s32 SafeRockNum; /* SafeRockSetup count; -1 when there are none */
s32 SafeRockIdx; /* chosen entry of SafeRockItemIdx */
s32 SafeRockHide; /* SafeRockSetup argument 3; set by a type-6 damage */
f32 BossActivateTime; /* Time + 2 at first CritterBossAI; boss wakes after it */
extern char *strcpy(char *dst, const char *src);
extern f32   acosf(f32 value);

typedef struct Vec3_Process {
    f32 x, y, z;
} Vec3_Process;

typedef struct Glob { char pad[8]; char c; } Glob;

typedef struct {
    f32 x, y, z;
} CritterVec3;

/* Forward declarations of static helpers (needed: removing them fails to compile). */
static inline s32 Def3FC_Find(struct atreeheader *res, char *name);
static inline s32 Def3FC_FindSub(struct atreeheader *res, CritterMove *n);
static inline void Def3FC_InitNodeAt(CritterPackedType *def, CritterFileHeader *list, struct atreeheader *info, CritterMove *nodes, s32 i);
static inline s32 CritterGetNodeIdx(struct atreeheader *res, char *name);
static inline mbnode *Obj3EE_GetSlot(Critter *o, s32 i);
static inline s32 Obj3EE_Find(struct atreeheader *res, char *name);
static inline void *getLinkedEnt(u8 *obj, s32 idx);
static inline mbnode *Obj3E_GetSlot(Critter *o, s32 i);
static inline s32 CritterGetDmoveCopy(Critter *critter);
static inline void *GetModel(Critter *obj, s32 idx);
static inline f32 yaw2(f32 x, f32 z);
static inline void CritGetTgtPrintInfo(Critter *critter, f32 *angptr, f32 *distptr, char *mvstr);
static inline f32 CritterDifficultyFromHealth(f32 range, f32 value);
static inline void CritterAwardExpCopy(s32 pidx, f32 exp);
static inline void CritterColnodeUpdateMovesCopy(Critter *critter, void *node);
static inline s32 FindDamagedPartObject(Critter *obj, CritterHitNode *e);
static inline void CritterKillCopy(Critter *critter);

/* Forward declarations. */
struct CritterDamageDef;
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits);
void CritterWorldDamage(Critter *critter, void *wobj, f32 *epos,
                        f32 *colpos);
s32 CritterNodeEnemyCollide(Critter *critter, void *damage);
s32  SafeRockNearestTarget(s32 pidx);
void CritterLookAtPlayer(Critter *, s32 *);
void NodeLookAtPos(void *node, f32 *pos, f32 *pyaw, f32 *ppitch, f32 maxyaw, f32 inityaw,
                   f32 maxpitch, f32 initpitch);
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage);
s32 CritterNodePlayerCollide(Critter *critter, struct CritterDamageDef *damage,
                              s32 hurt);
void CritterAwardExp(int who, f32 amount);
struct CritterDamageDef;
s32 CritterDamagePlayer(s32 *, Critter *, CritterDamageDef *, s32, f32 *, f32, s32);
void CritterDamagedPlayer(s32 pidx, s32 id, f32 amount);
s32  CritterGetTarget(Critter *c, f32 *out);
s32  CritterGetTargetSub(Critter *, CritterTargetCriteria *, s32);
f32  CritterReCalcTarget(Critter *critter, CritterTargetCriteria *vis, s32 tgtidx);
void CritterGetSingleTargetPlayer(Critter *);
void CritterResolveMultipleTargets(Critter *);
void CritterGetTargetPlayers(Critter *critter);
void CritterInsertTarget(Critter *critter, CritterTargetInfo *tgt);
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
s32  CritterLineNodeColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 *delta, f32 radius, f32 dotThreshold);
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip);
s32  CritterNoHit(Critter *c, s32 id);
s32  CritterNoHitSub(Critter *critter, s32 fxid);
void CritterSetFxHitTime(f32 dtime, Critter *critter, s32 fxid);
s32 CritterDamage(Critter *, f32, s32, u32, f32 *, f32 *, s32);
s32  ProcessCritter(Critter *);
s32  ProcessCritterList(void);
void CritterDoKnockback(Critter *critter);
void CritterUpdateCounters(Critter *critter);
 s32 CritterGolemAI(Critter *c);
s32  CritterBossAI(Critter *critter);
void CritterProcessSafeRocks(void);
void CritterDropItem(Critter *);
s32  CritterTranslate(Critter *critter, CritterMove *move);
void CritterRotate(Critter *critter, CritterMove *move);
void CritterDoTransition(Critter *critter, CritterMove *move);
void CritterDoActions(Critter *critter, CritterMove *move, s32 frame);
void CritterGetNextMove(Critter *critter);
void CritterLookForTranslate(Critter *c);
void CritterLookForAttack(Critter *c);
void CritterLookForBlock(Critter *critter);
void CritterChildCriticalMove(Critter *critter);
void CritterLookForCriticalMove(Critter *c);
u32  CritterGetDoAction(Critter *critter, CritterMove *move, s32 frame);
void CritterAnimate(Critter *);
void CritterMoveDone(Critter *critter, s32 dmoveidx);
s32  CritterAnimInterrupt(CritterMove *curmove, CritterMove *dmove);
s32  CritterFindMoveType(Critter *critter, s32 movetype, s32 force);
void CritterDoDamage(Critter *critter, s32 dmgidx, s32 action, s32 dofx);
s32 CritterDoDamageFX(Critter *critter, s32 dmgidx, s32 parent, f32 *loc);
s32  CritterDoSfx(Critter *critter, s32 fxidx, f32 *fxpos, s32 parent, s32 psfxidx);
s32  CritterDoSfxSub(Critter *critter, CritterSfxRecord *sfx, f32 *tpos,
                    s32 parent, u32 fxflags);
void CritterDoParticle(Critter *critter, CritterSfxRecord *sfx, s32 pfxidx);
Critter *CritterNewInst(s32 etype, s32 subtype, f32 initmat[4][4]);
void CritterInitGeo(Critter *critter, f32 initmat[4][4], s32 subtype);
void CritterAddHealthMeter(Critter *c);
void CritterInitInst(Critter *critter, struct CritterHeader *crittype);
Critter *CritterEmptyInst(void);
void CritterDelInst(Critter *critter);
void CritterUpdateSkinfx(Critter *critter);
void CritterRemoveColnodeSub(Critter *critter, mbnode *node, s32 subtree);
void CritterInitColnodes(Critter *);
void CritterAddAnimInsts(Critter *critter, f32 *initmat);
s32  CritterLoadFile(const char *dir, const char *fname);
/* Background loader; CritterBGLoadFile is the StartFileRead callback. */
s32 CritterLoadDone(s32 blocksize);
void CritterBGLoadFile(MLFILE *finfo);
s32 CritterLoadStartNext(void);
void CritterLoadAllTypes(s32 load);
struct CritterHeader *CritterTypeLoaded(s32 etype, s32 subtype);
void CritterAllocType(void *header, void *crittype, s32 load);
void CritterLoadFinish(CritterPackedType *);
void CritterInitAllMoves(void);
void CritterInitMoves(CritterPackedType *);
void CritterInitSfx(CritterFileHeader *, int, int);
void CritterInitHeader(void *header, void *mem);


/* -- externs used by CritterDoDamage -- */
extern f32   acosf(f32 x);
/* ps2/ml_fmath.c; see the note at AllocFile. */
extern f32   zerovector[];


#define CRITTER_SFX_TAG(s) \
    (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])


/* .bss, allocated in reverse definition order: from 0x80240FD0,
 * CritterPlayerNTargets +000, SafeRockActiveCounter +010, SafeRockItemIdx +050,
 * CritterMem +090, CritterHeader +0A0, CritterAnimInsts +1E0,
 * CritterInsts +234, CritterETypes +B034.  Reordering them fails the
 * build.  All eight are Xbox globals (PDB), matched by type and size:
 * float[4], float[16], int[16] (item indices), void *[4], crit_header[4]
 * (0x140; this CritterFileHeader), crit_animinst[1] (0x54), crit_inst[16]
 * (0xAE00), crit_type *[9][6].  The variable CritterHeader is Xbox's name;
 * the tag struct CritterHeader is Xbox crit_type, a different record. */
struct CritterHeader *CritterETypes[9][6];
Critter CritterInsts[16];
CritterSubnode CritterAnimInsts[1]; /* one entry: CritterNewAnimInst refuses a second */
CritterFileHeader CritterHeader[4];
void *CritterMem[4];
s32 SafeRockItemIdx[16];
f32 SafeRockActiveCounter[16];
f32 CritterPlayerNTargets[4];

/* Forward declarations. */
s32 SafeRockNearestTarget(s32 pidx);
static void CritterSetDifficulty(Critter *critter);
static void CritterReleasePlayer(Critter *critter, CritterDamageDef *damage, f32 *dir, s32 held);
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
s32 CritterGetTarget(Critter *c, f32 *out);
s32 CritterGetTargetSub(Critter *, CritterTargetCriteria *, s32);
f32 CritterReCalcTarget(Critter *critter, CritterTargetCriteria *vis, s32 tgtidx);
static inline f32 CritterPlayerAnger(Critter *critter, s32 pidx);
static inline f32 CritterCalcTargetScore(f32 distance, f32 dot);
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
s32 CritterNoHitSub(Critter *critter, s32 fxid);
static inline void CritterColnodeUpdateMoves(Critter *critter, mbnode *node);
static inline void CritterKill(Critter *critter);
static inline void CritterInitPlayerData(void);
s32 ProcessCritterList(void);
static inline void CritterUpdateColnodes(Critter *critter);
s32 ProcessCritter(Critter *);
static inline f32 MaxPlayerDist(Critter *critter);
static inline void CritterActivate(Critter *critter);
static inline void CritterMoveSetup(Critter *critter);
static inline void CritterLookForReady(Critter *critter);
static inline void CritterCopyAnim(Critter *parent, Critter *child);
s32 CritterBossAI(Critter *critter);
s32 CritterTranslate(Critter *critter, CritterMove *move);
void CritterDoTransition(Critter *critter, CritterMove *move);
static inline f32 CritterAnimMod(s32 delta, f32 period);
u32 CritterGetDoAction(Critter *critter, CritterMove *move, s32 frame);
s32 CritterAnimInterrupt(CritterMove *curmove, CritterMove *dmove);
s32 CritterFindMoveType(Critter *critter, s32 movetype, s32 force);
static inline s32 CritterGrabPlayer(Critter *critter, CritterDamageDef *damage);
s32 CritterDoDamageFX(Critter *critter, s32 dmgidx, s32 parent, f32 *loc);
s32 CritterDoSfx(Critter *critter, s32 fxidx, f32 *fxpos, s32 parent, s32 psfxidx);
s32 CritterDoSfxSub(Critter *critter, CritterSfxRecord *sfx, f32 *tpos,
                    s32 parent, u32 fxflags);
static inline CritterSubnode *CritterNewAnimInst(void);
s32 CritterLoadFile(const char *dir, const char *fname);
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


/* Xbox GetCritterDesc (0x7A bytes): the model directory of `desc`.  No GC
 * symbol: inlined into CritterLoadStartNext, CritterLoadDone and
 * CritterAllocType.  gWorldData + 4 is Xbox world_data.wavename; the + 16 into
 * gLevelEnemyDesc's entry is not identified. */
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
            s32 *entry = (s32 *)gLevelEnemyDesc[i];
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


/* Xbox CritterNewAnimInst (0x48 bytes); inlined into CritterAddAnimInsts. */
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
        Errorf("Too many Critter Anim Insts: %d", i);
        return NULL;
    }
    if (i == total) {
        NumCritterAnimInsts = NumCritterAnimInsts + 1;
    }
    return &CritterAnimInsts[i];
}


/* Xbox CritterGrabPlayer (0x80 bytes); inlined into CritterDoDamage. */
static inline s32 CritterGrabPlayer(Critter *critter, CritterDamageDef *damage)
{
    s32 node;
    Player *pp;

    if (critter->grabpidx >= 0) {
        return critter->grabpidx;
    }
    node = CritterNodePlayerCollide((Critter *)((u8 *)critter), (struct CritterDamageDef *)((u8 *)damage), 0);
    if (node < 0) {
        return node;
    }
    pp = &gPlayers[node];
    PlayerSetGrabbed(pp, critter->movenode, damage->offset);
    critter->grabpidx = (s16)node;
    if (damage->hitfxidx >= 0) {
        SfxSetParent(CritterDoSfx((Critter *)((char *)critter), damage->hitfxidx, NULL, 0, -1),
                     pp->node);
    }
    return node;
}


static inline f32 CritterAnimMod(s32 delta, f32 period)
{
    f32 t = (f32)delta;
    f64 absPeriod;
    f32 q;
    f32 r;
    absPeriod = __fabs(period);
    if (absPeriod > __fabs(t)) {
        return t;
    }
    q = t / period;
    r = t - period * (f32)(s64)q;
    return r;
}


/* Xbox CRITTER.OBJ runs, in link order, CritterAnimate, CopyAnim 0x4F,
 * GetDoAction 0x1C0, MoveSetup 0x19, LookForCriticalMove 0x1E4,
 * ChildCriticalMove 0x145, LookForReady 0x39, GetNextMove 0x187, ... Activate
 * 0x3B, ... LookForBlock 0xEA, LookForAttack 0x32C, LookForTranslate 0x156,
 * DoActions 0x178, DoTransition 0x112.  The GC functions between CritterRotate
 * and CritterAnimate take those names by body, size and call flow (DoActions
 * calls GetDoAction for its frame events; the AIs call LookForCriticalMove,
 * then LookForBlock/LookForAttack, then LookForTranslate); the four small ones
 * have no GC symbol and are these inlines, with matching bodies.
 *
 * Xbox CritterCopyAnim (0x4F): copy the parent's animation frame to a child;
 * inlined into CritterBossAI. */
static inline void CritterCopyAnim(Critter *parent, Critter *child)
{
    DoAnimateTreeFrame(&child->atree, parent->atree.animinfo.animseq,
                       (s32)(0.5 + (f64)parent->atree.animinfo.frame), 1);
    child->didtrans = parent->didtrans;
    child->move = -1;
    child->pattern = -1;
    child->patidx = -1;
}

/* Xbox CritterLookForReady (0x39): taunt below difficulty 0.8, else ready;
 * inlined into CritterGolemAI. */
static inline void CritterLookForReady(Critter *critter)
{
    s32 mt;

    mt = -1;
    if (critter->difficulty < 0.8) {
        mt = CritterFindMoveType((Critter *)((Critter *)critter), MOVE_TAUNT, 0);
    }
    if (mt < 0) {
        mt = CritterFindMoveType((Critter *)((Critter *)critter), MOVE_READY, 1);
    }
    critter->dmove = (s16)mt;
}

/* Xbox CritterMoveSetup (0x19): clear the chosen move, pattern and target
 * before the LookFor* searches; inlined into CritterBossAI. */
static inline void CritterMoveSetup(Critter *critter)
{
    critter->dmove = -1;
    critter->dpattern = -1;
    critter->dtgtpidx = -1;
}

/* Xbox CritterActivate (0x3B): state 3 for the critter and its children;
 * inlined into CritterBossAI and CritterGolemAI. */
static inline void CritterActivate(Critter *critter)
{
    Critter *child;

    critter->state = 3;
    for (child = critter->child; child != NULL; child = child->child) {
        child->state = 3;
    }
    if (critter->hdr->desc->etype == 4) {
        BossActivate(critter, 1);
    }
}

/* Xbox MaxPlayerDist (0x5A bytes); inlined into CritterBossAI and CritterGolemAI. */
static inline f32 MaxPlayerDist(Critter *critter)
{
    f32 best;
    s32 i;

    best = 0.0f;
    for (i = 0; i < critter->ntargets; i++) {
        f32 candidate = critter->targets[i].dist;
        if (candidate > best) {
            best = candidate;
        }
    }
    if (best <= 0.0f) {
        best = 1e21f;
    }
    return best;
}


/* Xbox CritterUpdateColnodes (0x52 bytes); inlined twice into ProcessCritter. */
static inline void CritterUpdateColnodes(Critter *critter)
{
    s32 i;
    CritterHitNode *node;

    for (i = 0; i < critter->hdr->ncolnodes; i++) {
        node = &critter->colnodes[i];
        if (node->mbnode != NULL) {
            GetWorldMat(node->mbnode, node->matrix,
                        node->colnode->offset);
        } else {
            CopyMat4(&critter->mtx[0][0], node->matrix);
        }
    }
}


/* Xbox CritterInitPlayerData (0x3B bytes); inlined into ProcessCritterList. */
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


/* Xbox CritterKill (0x80 bytes); inlined into ProcessCritter. */
static inline void CritterKill(Critter *critter)
{
    Critter *child;
    s32 type;

    if (critter->state == 1) {
        return;
    }
    critter->state = 1;
    CritterAwardExp(
        -1, (f32)(0.2 *
                  (f64)critter->hdr->base_exp));
    if (critter->parent == NULL) {
        child = critter->child;
        while (child != NULL) {
            child->health = 1.0f;
            child = child->child;
        }
    }
    type = critter->hdr->desc->etype;
    switch (type) {
    case 4:
        if (critter->parent == NULL) {
            BossDying();
        }
        break;
    }
}

/* Xbox CritterColnodeUpdateMoves (0x81 bytes); inlined into
 * CritterRemoveColnodeSub.  Clears the anode and the moves that use `node`. */
static inline void CritterColnodeUpdateMoves(Critter *critter, mbnode *node)
{
    s32 i;
    s32 j;

    for (i = 0; i < critter->atree.nanodes; i++) {
        if (critter->atree.firstanode[i].obj == node) {
            critter->atree.firstanode[i].type = 0;
            critter->atree.firstanode[i].obj = NULL;
            for (j = 0; j < critter->hdr->nmoves; j++) {
                if (critter->hdr->moves[j].nodeidx == i) {
                    critter->hdr->moves[j].nodeidx = -1;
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
            /* Time is read through a volatile cast here: a plain read changes the code */
            if ((*(volatile f32 *)&Time) < c->fxhittime[i]) {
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


static inline f32 fabsf_inline(f32 x)
{
    *(u32 *)&x &= 0x7FFFFFFF;
    return x;
}

static inline f32 CritterCalcTargetScore(f32 distance, f32 dot)
{
    if (dot > 0.5) {
        return distance / fabsf_inline(dot);
    }
    return 2.0f * distance;
}


/* Xbox CritterPlayerAnger (0x5A bytes); inlined into CritterGetTargetPlayers.
 * maxinvanger is .sdata 0x80343BEC (an Xbox CRITTER.OBJ data name). */
static inline f32 CritterPlayerAnger(Critter *critter, s32 pidx)
{
    static f32 maxinvanger = 10.0f;
    f32 damage = critter->playerDamage[pidx].dealt;
    f32 received = critter->playerDamage[pidx].received;
    f32 quotient;
    f32 anger;

    if (damage < 1.0) {
        anger = 1.0 + maxinvanger;
    } else {
        quotient = received / damage;
        anger = quotient < 0.01 ? 0.01 :
                quotient > maxinvanger ? maxinvanger : quotient;
    }
    return anger;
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
        (f64)EnemyShrink < damageGate) {
        *damage *= damageScale;
    }
    damage_player(playerIndex, *damage, 1, damageFlags, direction);
    hit = (u8 *)gPlayers + playerIndex * sizeof(Player);
    ((Player *)hit)->bossdamage = zero;
    ((Player *)hit)->fxhittime =
        (f32)(hitTimeBase + (f64)Time);
    c->playerDamage[playerIndex].received += *damage;
    c->playerDamage[playerIndex].receivedTime = Time;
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
        (f64)EnemyShrink < damageGate) {
        damage *= damageScale;
    }
    damage_player(playerIndex, damage, 1, damageFlags, direction);
    hit = (u8 *)gPlayers + playerIndex * sizeof(Player);
    ((Player *)hit)->bossdamage = zero;
    ((Player *)hit)->fxhittime =
        (f32)(hitTimeBase + (f64)Time);
    c->playerDamage[playerIndex].received += damage;
    c->playerDamage[playerIndex].receivedTime = Time;
}


void CritterInit(void)
{
    s32 i, j;

    i = 0;
    while (i < 9) {
        for (j = 0; j < 6; j++) {
            CritterETypes[i][j] = NULL;
        }
        i++;
    }
    NumCritterInsts = 0;
    memset(CritterInsts, 0, sizeof(CritterInsts));
    NumCritterAnimInsts = 0;
    memset(CritterAnimInsts, 0, sizeof(CritterAnimInsts));
    CritterCounter = 0;
    CritterFileNum = 0;
    for (i = 0; i < 4; i++) {
        CritterHeader[i].initialized = 0;
        CritterMem[i] = NULL;
    }
    CritterNActivePlayers = 0;
    SafeRockNum = 0;
    SafeRockIdx = -1;
    SafeRockHide = 0;
    BossActivateTime = 0.0f;
    BossIsDead = 0;
    HealthMeterInit();
}
#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])


/* 0x800400F0 -- on the first call for a wad (header->initialized == 0),
 * find its eight sections and, if MBSetupWad swapped it, byte-swap every
 * record.  Every call then sets critdesc[].model = -1 and rebuilds each
 * type's addanim list from the ADDA records. */
void CritterInitHeader(void *header, void *mem)
{
    CritterFileHeader *hdrp;
    s32 *wad;
    s32 swapped;
    s32 i;
    CritterAddAnim *anim;
    s32 j;
    CritterPackedType *owner;
    CritterAddAnim *tail;
    s32 typeIndex;

    hdrp = (CritterFileHeader *)header;
    swapped = 0;
    if (hdrp->initialized == 0) {
        wad = hdrp->wad;
        swapped = MBSetupWad(wad, (s32)mem);
        hdrp->sfx = (CritterSfxRecord *)MBGetFromWad(wad,
                                         CRITTER_SFX_TAG("SFXX"),
                                         &hdrp->nsfx);
        hdrp->damage = (CritterDamageDef *)MBGetFromWad(wad,
                                            CritterWadTag("DAMG"),
                                            &hdrp->ndamage);
        hdrp->moves = (CritterMove *)MBGetFromWad(wad,
                                           CritterWadTag("MOVE"),
                                           &hdrp->nmoves);
        hdrp->patterns = (CritterPattern *)MBGetFromWad(wad,
                                              CritterWadTag("PTRN"),
                                              &hdrp->npatterns);
        hdrp->colnodes = (CritterColDescriptor *)MBGetFromWad(wad,
                                           CritterWadTag("NODE"),
                                           &hdrp->ncolnodes);
        hdrp->critdesc = (CritterDescriptor *)MBGetFromWad(wad,
                                                 CritterWadTag("DESC"),
                                                 &hdrp->ncritdesc);
        hdrp->crittypes = (CritterPackedType *)MBGetFromWad(wad,
                                           CritterWadTag("TYPE"),
                                           &hdrp->ncrittypes);
        hdrp->addanim = (struct CritterAddAnim *)MBGetFromWad(wad,
                                              CritterWadTag("ADDA"),
                                              &hdrp->naddanim);
        if (hdrp->crittypes == NULL) {
            /* lint-allow-next-line FM007: FatalErrorC status code, passed to the API verbatim */
            FatalErrorC("Critter Header has no types", 0x800000);
        }
        hdrp->initialized = 1;
    }

    if ((u8)swapped) {
        for (i = 0; i < hdrp->nsfx; i++) {
            CritterSfxRecord *rec = &hdrp->sfx[i];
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

        for (i = 0; i < hdrp->ndamage; i++) {
            CritterDamageDef *def = &hdrp->damage[i];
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

        for (i = 0; i < hdrp->nmoves; i++) {
            CritterMove *mv = &hdrp->moves[i];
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

        for (i = 0; i < hdrp->npatterns; i++) {
            CritterPattern *pat = &hdrp->patterns[i];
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

        for (i = 0; i < hdrp->ncolnodes; i++) {
            CritterColDescriptor *nodeDef = &hdrp->colnodes[i];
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

        for (i = 0; i < hdrp->ncritdesc; i++) {
            CritterDescriptor *desc = &hdrp->critdesc[i];
            desc->etype = CritterSwap16(desc->etype);
            desc->loaded = CritterSwap16(desc->loaded);
            desc->didcount = CritterSwap16(desc->didcount);
            *(u32 *)&desc->atreelist = CritterSwap32(*(u32 *)&desc->atreelist);
        }

        for (i = 0; i < hdrp->ncrittypes; i++) {
            CritterPackedType *type = &hdrp->crittypes[i];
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

        for (i = 0; i < hdrp->naddanim; i++) {
            CritterAddAnim *anim = &hdrp->addanim[i];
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

    for (i = 0; i < hdrp->ncritdesc; i++) {
        hdrp->critdesc[i].model = -1;
    }
    for (i = 0; i < hdrp->ncrittypes; i++) {
        hdrp->crittypes[i].addanim = NULL;
    }
    for (i = 0; i < hdrp->naddanim; i++) {
        anim = &hdrp->addanim[i];
        if ((typeIndex = anim->addtoidx) > hdrp->ncrittypes) {
            Errorf("CRITTER: AddAnim has addto idx %d > max %d",
                        typeIndex, hdrp->ncrittypes);
        } else {
            owner = &hdrp->crittypes[typeIndex];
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


void CritterInitSfx(CritterFileHeader *header, int fxidx, int list) {
    char buf[0x20];
    CritterSfxRecord *e;
    int t;
    if (fxidx >= 0) {
        e = &header->sfx[fxidx];
        if (e->sfxidx < 0) {
            if (e->flags & 0x0F000100) {
                if (e->fxdesc[0] != 0) {
                    e->sfxidx = FindTexMod((void *)list, e->fxdesc, 0);
                    if (e->sfxidx <= 0) {
                        t = AtreeModel((void *)list);
                        e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, t, t, -1);
                    }
                    if (e->sfxidx <= 0) {
                        e->sfxidx = MBOX_FindTexture(e->fxdesc, 0);
                    }
                } else {
                    e->sfxidx = -1;
                }
            } else {
                e->sfxidx = InitCustomEffect((void *)list, e->fxdesc, e->zmod, e->alphamod);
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
        CritterInitSfx((CritterFileHeader *)header, e->nextfxidx, (int)list);
    }
}


static inline s32 Def3FC_Find(struct atreeheader *res, char *name) {
    s32 ret = -1;
    if (res != NULL && name != NULL && name[0] != 0 && name[1] != 0) {
        ret = AtreeFindNodeIdx((char *)res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

static inline s32 Def3FC_FindSub(struct atreeheader *res, CritterMove *n) {
    s32 ret = -1;
    if (res != NULL && n->colnode != NULL && n->colnode[0] != 0 && n->colnode[1] != 0) {
        ret = AtreeFindNodeIdx((char *)res->nodeinfo, res->numnodes, n->colnode, 0x10);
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
                Errorf("Critter %s: unable to find anim %s", def->desc->prefix, n->anim);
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

/* 0x8003FC4C -- resolve one type's moves (anim sequence, node index, damage
 * and move effects/sounds) and colnode node indices, raise the MaxCrit*
 * high-water marks, and point def->moves/colnodes/patterns into the file. */
void CritterInitMoves(CritterPackedType *crittype) {
    CritterFileHeader *list;
    struct atreeheader *info;
    CritterMove *nodes;
    CritterColDescriptor *parts;
    s32 i;

    info = crittype->atreehdr;
    list = crittype->header;
    nodes = &list->moves[crittype->moveidx];
    parts = &list->colnodes[crittype->colnodeidx];
    if (info == NULL) {
        return;
    }
    if (crittype->nmoves > MaxCritMoves) {
        MaxCritMoves = crittype->nmoves;
    }
    if (crittype->npatterns > MaxCritPatterns) {
        MaxCritPatterns = crittype->npatterns;
    }
    if (crittype->ncolnodes > MaxCritColnodes) {
        MaxCritColnodes = crittype->ncolnodes;
    }
    for (i = 0; i < crittype->nmoves; i++) {
        Def3FC_InitNodeAt(crittype, list, info, nodes, i);
    }
    for (i = 0; i < crittype->ncolnodes; i++) {
        CritterColDescriptor *p = &parts[i];
        p->nodeidx = Def3FC_Find(crittype->atreehdr, p->node);
    }
    CritterInitSfx((CritterFileHeader *)list, crittype->hit1fxidx, (int)crittype->desc->atreelist);
    CritterInitSfx((CritterFileHeader *)list, crittype->hit2fxidx, (int)crittype->desc->atreelist);
    crittype->moves = nodes;
    crittype->colnodes = parts;
    crittype->patterns = &list->patterns[crittype->patternidx];
}

/* 0x8003FBD0 -- CritterInitMoves for every type of every loaded critter file. */
void CritterInitAllMoves(void)
{
    s32 type;
    s32 sub;
    CritterFileHeader *hdr;

    for (type = 0; type < CritterFileNum; type++) {
        hdr = &CritterHeader[type];
        for (sub = 0; sub < hdr->ncrittypes; sub++) {
            CritterInitMoves((CritterPackedType *)(&hdr->crittypes[sub]));
        }
    }
}


static inline s32 CritterGetNodeIdx(struct atreeheader *res, char *name) {
    s32 ret = -1;
    if (res != NULL && name != NULL && name[0] != 0 && name[1] != 0) {
        ret = AtreeFindNodeIdx((char *)res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

void CritterLoadFinish(CritterPackedType *crittype) {
    char buf[0x20];
    CritterAddAnim *n;

    if (crittype->atreehdr == NULL) {
        if (crittype->parenttype < 0) {
            sprintf(buf, "%s%s", crittype->desc->prefix, crittype->suffix);
            crittype->atreehdr = AtreeMatch((atreelist *)crittype->desc->atreelist, buf, 0);
            if (crittype->atreehdr == NULL) {
                Errorf("Critter can not find atree %s", buf);
            }
        } else {
            CritterPackedType *p = &crittype->header->crittypes[crittype->parenttype];
            crittype->atreehdr = p->atreehdr;
            if (p->atreehdr == NULL) {
                FatalErrorC("Child critter defined before parent", 0x800000);
            }
        }
        for (n = crittype->addanim; n != NULL; n = n->next) {
            n->atreehdr = AtreeMatch((atreelist *)crittype->desc->atreelist, n->desc, 1);
        }
        crittype->headidx = CritterGetNodeIdx(crittype->atreehdr, crittype->headnode);
        crittype->eyeidx = CritterGetNodeIdx(crittype->atreehdr, crittype->eyenode);
        crittype->noskinfxidx = CritterGetNodeIdx(crittype->atreehdr, crittype->noskinfxnode);
    }
}

/* 0x8003F83C -- bind one type header to its container resource and publish
 * it in the type/subtype lookup table. */
void CritterAllocType(void *header, void *crittype, s32 load)
{
    char buf[32];
    CritterDescriptor *desc;
#define M ((CritterPackedType *)crittype)

    M->header = (CritterFileHeader *)header;
    desc = &((CritterFileHeader *)header)->critdesc[M->descidx];
    M->desc = desc;
    if (desc->model < 0) {
        GetCritterDesc(buf, desc);
        if (load != 0) {
            desc->model = LoadModel(buf, &desc->atreelist, 0, -1);
            desc->loaded = 2;
            if (desc->atreelist != NULL) {
                InitTexMods((atreelist *)(s32)desc->atreelist, desc->model);
                desc->loaded = 3;
            }
        } else {
            desc->model = AllocModel(buf, &desc->atreelist);
            desc->loaded = 1;
        }
        desc->didcount = CritterCounter;
    }
    if (load != 0) {
        CritterLoadFinish((CritterPackedType *)M);
    } else {
        M->atreehdr = NULL;
    }
    if (M->subtype >= 0) {
        CritterETypes[desc->etype][M->subtype] =
            (struct CritterHeader *)M;
    }
#undef M
}

/* 0x8003F81C */
struct CritterHeader *CritterTypeLoaded(s32 etype, s32 subtype)
{
    return CritterETypes[etype][subtype];
}


void CritterLoadAllTypes(s32 load) {
    s32 i;
    s32 j;

    for (i = 0; i < CritterFileNum; i++) {
        CritterFileHeader *p = (CritterFileHeader *)((u8 *)&CritterHeader[i]);
        if (p->initialized != 0) {
            for (j = 0; j < p->ncrittypes; j++) {
                CritterAllocType(p, (u8 *)p->crittypes + j * 0x140, load);
            }
        }
    }
}


/* 0x8003F5D4 -- start loading the next type whose model is not loaded
 * (sets crit_load_desc for CritterLoadDone) and finish types whose loads are
 * done.  Returns 1 while a load is in progress, 0 when all are done. */
s32 CritterLoadStartNext(void)
{
    char buf[32];
    CritterFileHeader *tableBase;
    s32 i;
    s32 j;
    CritterFileHeader *entry;
    CritterPackedType *sub;
    CritterDescriptor *desc;

    tableBase = CritterHeader;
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

/* 0x8003F5B4 -- advance the byte destination unless the loader is user-owned. */
void CritterBGLoadFile(MLFILE *finfo)
{
    if (finfo->done == FINFO_USER) {
        return;
    }
    finfo->destbuf += finfo->destbufsize;
}


/* 0x8003F414 -- advance crit_load_desc's load: once the model is in, start
 * reading its anim file; once that is in, SetupAtreeList/InitTexMods and
 * loaded = 3.  Returns 1 when the anim stage is done. */
s32 CritterLoadDone(s32 blocksize)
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
            if (blocksize != 0 && size > blocksize) {
                size = blocksize;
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
                SetupAtreeList((atreelist *)(s32)desc->atreelist, desc->model, -1);
                InitTexMods((atreelist *)(s32)desc->atreelist, desc->model);
                result = 1;
            }
        } else {
            result = 1;
        }
    }
    return result;
}


/* 0x8003F3AC -- allocate a load slot, read the file, and build its header. */
s32 CritterLoadFile(const char *dir, const char *fname)
{
    s32 idx;
    idx = CritterFileNum++;
    CritterMem[idx] = AllocFile(dir, fname);
    CritterInitHeader(&CritterHeader[idx], CritterMem[idx]);
    return idx;
}


/* 0x8003F1F0 -- instantiate the type's ADDA animation trees and link them
 * onto c->addaniminst. */
void CritterAddAnimInsts(Critter *critter, f32 *initmat)
{
    CritterAddAnim *node;
    CritterSubnode *record;
    CritterSubnode *tail;
    void *parent;

    node = critter->hdr->addanim;
    while (node != NULL) {
        record = CritterNewAnimInst();
        if (record != NULL) {
            if (critter->addaniminst != NULL) {
                tail = (CritterSubnode *)critter->addaniminst;
                while (tail->next != NULL) {
                    tail = tail->next;
                }
                tail->next = record;
            } else {
                critter->addaniminst = record;
            }
            if (node->atreehdr != NULL) {
                parent = EnemyRootNode;
                if ((node->flags & 1) != 0) {
                    if ((s8)node->node[0] != 0) {
                        parent = (void *)AtreeFindNode(&critter->atree,
                                               node->node, 8);
                        if (parent == NULL) {
                            parent = critter->root;
                        }
                    } else {
                        parent = critter->root;
                    }
                }
                record->root = MBNewNode(parent, initmat, 1);
                record->root->mat[3][0] = node->offset[0];
                record->root->mat[3][1] = node->offset[1];
                record->root->mat[3][2] = node->offset[2];
                record->atree.root =
                    AtreeInit(node->atreehdr, &record->atree, 0, 0x800);
                MBNodeSetParent(record->atree.root->obj, record->root);
            } else {
                Errorf("Bad critter anim inst: %s", node->desc);
            }
        }
        node = node->next;
    }
}


static inline mbnode *Obj3EE_GetSlot(Critter *o, s32 i) {
    mbnode *d = o->root;
    mbnode *p;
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
        ret = AtreeFindNodeIdx((char *)res->nodeinfo, res->numnodes, name, 0x10);
    }
    return ret;
}

void CritterInitColnodes(Critter *critter) {
    s32 i;
    CritterColDescriptor *parts;
    CritterHitNode *e;
    s32 n;
    CritterDamageDef *a;
    CritterFileHeader *list;
    s32 k;
    s32 idx;
    f32 zero;

    if (critter->hdr->ncolnodes > 0) {
        parts = &critter->hdr->header->colnodes[critter->hdr->colnodeidx];
        critter->hitnodeidx = -1;
        zero = 0.0f;
        for (i = 0; i < critter->hdr->ncolnodes; i++) {
            e = &critter->colnodes[i];
            e->colnode = &parts[i];
            if (e->colnode->nodeidx >= 0) {
                e->mbnode = Obj3EE_GetSlot(critter, e->colnode->nodeidx);
            } else {
                e->mbnode = NULL;
            }
            e->flashnode = e->mbnode;
            if (e->mbnode != NULL) {
                if (e->colnode->flashnode[0] != 0) {
                    if (e->colnode->flashnode[0] == '-') {
                        for (n = e->colnode->flashnode[1] - '0'; n > 0; n--) {
                            e->flashnode = ((mbnode *)e->flashnode)->parent;
                        }
                    } else if (e->colnode->flashnode[0] == '+') {
                        for (n = e->colnode->flashnode[1] - '0'; n > 0; n--) {
                            e->flashnode = ((mbnode *)e->flashnode)->child;
                        }
                    } else {
                        e->flashnode = Obj3EE_GetSlot(critter, Obj3EE_Find(critter->hdr->atreehdr, e->colnode->flashnode));
                    }
                }
            }
            MBTreeSetZsortAdd(e->mbnode, e->colnode->zmod, 1);
            e->flashwhite = -1;
            e->damage = zero;
            e->maxdamage = e->colnode->maxdamage * critter->health;
            idx = e->colnode->destroyidx;
            list = critter->hdr->header;
            k = (s32)critter->hdr->desc->atreelist;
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
            if ((AuxLevels & 0x10) && Options.showpos != 0) {
                e->dmgdbgnode = (struct mbnode *)DmgFxCircleAdd(
                    e->colnode->rad, 0.0f, 0.0f, e->mbnode,
                    (f32 *)e->colnode->offset, (s32)0x7F);
            }
        }
    }
}


/* 0x8003EDC4 -- recursively remove a collision-node chain and clear every
 * animation/move/hit-node reference that pointed at the removed nodes. */
void CritterRemoveColnodeSub(Critter *critter, mbnode *node, s32 subtree)
{
    mbnode *next;
    s32 i;

    while (node != NULL) {
        if (node->child != NULL) {
            CritterRemoveColnodeSub(critter, node->child, 2);
        }
        next = node->next;
        MBRemoveNode(node, 0);

        CritterColnodeUpdateMoves(critter, node);

        for (i = 0; i < critter->hdr->ncolnodes; i++) {
            CritterHitNode *hit = &critter->colnodes[i];
            if (hit->mbnode == node) {
                hit->mbnode = NULL;
            }
        }

        if (subtree != 2) {
            break;
        }
        node = next;
    }
}


/* 0x8003EB8C -- step skin effects and service the per-node flash/fade
 * counters without leaving temporary texture flags on the attachment node. */
void CritterUpdateSkinfx(Critter *critter)
{
    s32 i;
    CritterHitNode *node;
    u32 savedFlags;

    savedFlags = 0;
    ProcessSkinFX(&critter->skinfx, critter->root, critter->noskinfxnode);
    if (critter->noskinfxnode != NULL) {
        u32 *flags = &critter->noskinfxnode->flags;
        /* Set 0x10 on noskinfxnode until the end of this function: the
         * MBTree* recursion skips nodes with 0x10. */
        *flags = (savedFlags = *flags) | 0x10;
    }

    for (i = 0; i < critter->hdr->ncolnodes; i++) {
        s32 counter = critter->colnodes[i].flashwhite;
        node = &critter->colnodes[i];
        if (counter > 0) {
            /* MBTreeSetAltTex index -4: draw with `texture`; -1: own
             * textures (pb_objects.c's texchangeidx switch). */
            MBTreeSetAltTex(node->flashnode, -4, TextureWhite, 1);
            MBTreeSetAmbientAdd(node->flashnode, 0xFF, 1);
            node->flashwhite--;
        } else if (node->flashwhite == 0) {
            MBTreeSetAltTex(node->flashnode, -1, 0, 1);
            MBTreeSetAmbientAdd(node->flashnode, 0, 1);
            node->flashwhite = -1;
        }
    }

    if (critter->flashwhite > 0) {
        MBTreeSetAltTex(critter->root, -4, TextureWhite, 1);
        MBTreeSetAmbientAdd(critter->root, 0xFF, 1);
        critter->flashwhite--;
    } else if (critter->flashwhite == 0) {
        MBTreeSetAltTex(critter->root, -1, 0, 1);
        MBTreeSetAmbientAdd(critter->root, 0, 1);
        critter->flashwhite = -1;
    }
    if (critter->freezetime > 0) {
        critter->freezetime -= (s32)vb_elapsed;
        if (critter->freezetime <= 0) {
            MBTreeSetAltTex(critter->root, -1, 0, 1);
            critter->freezetime = 0;
        } else if (critter->freezetime < 180 && (critter->freezetime & 8) != 0) {
            MBTreeSetAltTex(critter->root, -1, 0, 1);
        } else {
            MBTreeSetAltTex(critter->root, -4, (u32)critter->freezetex, 1);
        }
    }
    if (critter->addambient > 0) {
        s32 ambient = critter->addambient;
        critter->addambient -= 16;
        if (critter->addambient < 0) {
            critter->addambient = 0;
            ambient = 0;
        }
        MBTreeSetAmbientAdd(critter->root, ambient, 1);
    }
    if (critter->noskinfxnode != NULL) {
        critter->noskinfxnode->flags = savedFlags;
    }
}


/* 0x8003EA4C -- tear down a critter: delete its children, remove its nodes
 * and effects and its addaniminst trees, then free the slot (hdr = NULL). */
void CritterDelInst(Critter *critter)
{
    CritterSubnode *node;

    if (critter->hdr->desc->etype == 4) {
        del_target(critter->mtx);
        if (critter->parent == NULL) {
            BossDeath();
        }
    }
    if (critter->child != NULL) {
        CritterDelInst(critter->child);
        critter->child = NULL;
    }
    if (critter->dmgdbgnode != NULL) {
        MBRemoveNode(critter->dmgdbgnode, 1);
    }
    if (critter->shadow != NULL) {
        MBRemoveNode(critter->shadow, 0);
    }
    SfxDeleteParented(critter->root, 1, -1);
    if (critter->coldbgnode != 0) {
        MBRemoveNode(critter->dmgdbgnode, 2);
    }
    if (critter->atree.root != NULL) {
        AtreeDelete(&critter->atree);
    }
    if (critter->mbnode != NULL) {
        MBRemoveNode(critter->mbnode, 0);
    }
    critter->root = NULL;
    while ((node = critter->addaniminst) != NULL) {
        if (node->atree.root != NULL) {
            AtreeDelete(&node->atree);
        }
        if (node->root != NULL) {
            MBRemoveNode(node->root, 1);
        }
        node->root = NULL;
        critter->addaniminst = ((CritterSubnode *)critter->addaniminst)->next;
    }
    critter->hdr = NULL;
    critter->state = 0;
}

/* 0x8003E920 -- bind a fresh critter to its type: reset move bookkeeping,
 * set health to hdr->health x gCurLevel->ene_health, and zero the per-move,
 * per-pattern and hit-node tables. */
void CritterInitInst(Critter *critter, struct CritterHeader *crittype)
{
    s32 i;
    u8 *h;

    h = (u8 *)crittype;
    critter->hdr = crittype;
    critter->state = 0;
    critter->move = -1;
    critter->dmove = 0;
    critter->pattern = -1;
    critter->dpattern = -1;
    critter->patidx = -1;
    critter->tgtpidx = -1;
    critter->dtgtpidx = -1;
    critter->grabpidx = -1;
    critter->killfxidx = -1;
    critter->flashwhite = -1;
    critter->addambient = 0;
    critter->freezetex = -1;
    critter->freezetime = 0;
    critter->blindtime = 0;
    critter->maxfballtime = 0.0f;
    critter->moverad = 0.0f;
    critter->health = ((CritterPackedType *)h)->health * gCurLevel->ene_health;
    for (i = 0; i < 4; i++) {
        critter->playerDamage[i].received = 0.0f;
        critter->playerDamage[i].receivedTime = 0.0f;
        critter->playerDamage[i].dealt = 0.0f;
        critter->playerDamage[i].dealtTime = 0.0f;
    }
    for (i = 0; i < 4; i++) {
        critter->fxhitidx[i] = -1;
    }
    if ((s16)((CritterPackedType *)h)->nmoves > 0) {
        memset(critter->movetime, 0, ((CritterPackedType *)h)->nmoves * 4);
    }
    if ((s16)((CritterPackedType *)h)->npatterns > 0) {
        memset(critter->patterntime, 0, ((CritterPackedType *)h)->npatterns * 4);
    }
    if ((s16)((CritterPackedType *)h)->ncolnodes > 0) {
        memset(critter->colnodes, 0, ((CritterPackedType *)h)->ncolnodes * 92);
    }
}


/* 0x8003E7D0 -- start a HUD health meter (hdr->flags 4) and attach the GMETER
 * health bar (hdr->flags 0x800). */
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
            (char *)header, header->meternpieces,
            header->meterwidth,
            header->meterbordl,
            header->meterbordr,
            style, c->health);
    }
    c->meteridx = (s16)meter;

    if ((header->flags & 0x800)
        != 0) {
        match = AtreeMatch(
            (atreelist *)c->hdr->desc->atreelist,
            "GMETER", 1);
        if (match != NULL) {
            c->geometer.root =
                AtreeInit(match, &c->geometer, 0, 0x800);
            MBNodeSetParent(c->geometer.root->obj, c->mbnode);
            MBTreeSetFlags(c->geometer.root->obj, 0x02000000, 0);

            root = c->geometer.root->obj;
            ((mbnode *)root)->mat[3][0] =
                ((mbnode *)root)->mat[3][0] +
                c->hdr->meterdelta[0];
            ((mbnode *)c->geometer.root->obj)->mat[3][1] +=
                c->hdr->meterdelta[1];
            ((mbnode *)c->geometer.root->obj)->mat[3][2] +=
                c->hdr->meterdelta[2];

            c->geometer_bar =
                (mbnode *)AtreeFindNode(&c->geometer, "RED_FILLE", 9);
        }
    }
}


static inline void *getLinkedEnt(u8 *obj, s32 idx) {
    void *p;
    if (idx < 0) {
        return NULL;
    }
    p = ((Critter *)obj)->atree.firstanode[idx].obj;
    if (p == NULL) {
        return NULL;
    }
    return p;
}

void CritterInitGeo(Critter *critter, f32 (*initmat)[4], s32 subtype) {
    s32 flags = 0;
    CritterPackedType *def = (CritterPackedType *)((u8 *)critter->hdr);
    mbnode *p;
    s32 hit;
    s32 id;

    critter->mbnode = (struct mbnode *)MBNewNode(EnemyRootNode, unitmat, 1);
    critter->inityaw = yaw2(initmat[2][0], initmat[2][2]);
    critter->curyaw = critter->inityaw;
    CopyMat3((f32 *)unitmat, critter->mtx[0]);
    critter->worldpos[0] = initmat[3][0];
    critter->worldpos[1] = initmat[3][1];
    critter->worldpos[2] = initmat[3][2];
    YawMat3(critter->curyaw, critter->mtx[0]);
    if (!(def->flags & 0x1000)) {
        flags |= 0x800;
    }
    critter->atree.root = (anode *)AtreeInit(def->atreehdr, &critter->atree, 0, flags);
    critter->root = (struct mbnode *)((s32)critter->atree.root->obj);
    MBNodeSetParent(critter->atree.root->obj, (void *)critter->mbnode);
    if (def->flags & 1) {
        id = critter->hdr->desc->model;
        critter->shadow = (struct mbnode *)MBNewObject(
            MBOX_ReallyFindObject(shadowdesc[subtype > 2 ? 1 : subtype], id, id, 1), unitmat, 0, 0x880);
        critter->shadow->mat[3][0] = critter->worldpos[0];
        critter->shadow->mat[3][1] = critter->worldpos[1];
        critter->shadow->mat[3][2] = critter->worldpos[2];
        critter->shadow->zsort_add = 3.0f;
        critter->shadow->zmod = -0x20;
    }
    critter->headnode = (struct mbnode *)getLinkedEnt((u8 *)critter, def->headidx);
    if (def->flags & 0x10) {
        p = critter->headnode;
        if (p != NULL && p->parent != NULL) {
            critter->headnode = (struct mbnode *)(p->parent);
        }
    }
    critter->eyenode = (struct mbnode *)getLinkedEnt((u8 *)critter, def->eyeidx);
    critter->noskinfxnode = (struct mbnode *)getLinkedEnt((u8 *)critter, def->noskinfxidx);
    hit = FloorCollide(critter->worldpos, 0, 0, 2, 5.0f, 4.0f, -1e+03f) ? 1 : 0;
    if (hit) {
        critter->worldpos[1] = gFloorCollisionResult.mtx[3][1] + def->y_offset;
        if (critter->shadow != NULL) {
            CopyMat3((f32 *)&gFloorCollisionResult, (f32 *)critter->shadow);
            critter->shadow->mat[3][0] = critter->worldpos[0];
            critter->shadow->mat[3][1] = critter->worldpos[1];
            critter->shadow->mat[3][2] = critter->worldpos[2];
            critter->shadow->mat[3][1] = gFloorCollisionResult.mtx[3][1];
        }
    } else {
        critter->worldpos[1] += def->y_offset;
    }
    CopyMat4(critter->mtx[0], (void *)critter->mbnode);
    UnparentMatrix((f32 *)critter->mbnode, (mbnode *)((s32)critter->mbnode->parent));
    CopyMat3(critter->mtx[0], critter->initmat[0]);
    critter->initpos[0] = critter->worldpos[0];
    critter->initpos[1] = critter->worldpos[1];
    critter->initpos[2] = critter->worldpos[2];
    MulVec4Mat3(def->coll, critter->coll_pos, critter->mtx[0]);
    critter->coll_pos[0] = critter->worldpos[0] + critter->coll_pos[0];
    critter->coll_pos[1] = critter->worldpos[1] + critter->coll_pos[1];
    critter->coll_pos[2] = critter->worldpos[2] + critter->coll_pos[2];
    critter->attn_pos[0] = critter->worldpos[0];
    critter->attn_pos[1] = critter->worldpos[1] + def->y_attn;
    critter->attn_pos[2] = critter->worldpos[2];
    critter->movenode = (struct mbnode *)((s32)critter->root);
    GetWorldMat(critter->movenode, critter->worldMoveMatrix, 0);
    if (critter->hdr->movecenter[1] < 999.0f) {
        critter->movecenter[0] = critter->hdr->movecenter[0];
        critter->movecenter[1] = critter->hdr->movecenter[1];
        critter->movecenter[2] = critter->hdr->movecenter[2];
    } else {
        critter->movecenter[0] = critter->initpos[0];
        critter->movecenter[1] = critter->initpos[1];
        critter->movecenter[2] = critter->initpos[2];
    }
}

/* 0x8003E2E8 -- reserve the first free critter pool slot, wipe it, and stamp
 * it with a fresh index + rolling unique id. */
Critter *CritterEmptyInst(void)
{
    Critter *c;
    s32 i;
    s32 count;

    count = NumCritterInsts;
    for (i = 0; i < count; i++) {
        if (CritterInsts[i].hdr == NULL) {
            break;
        }
    }
    if (i >= 16) {
        Errorf("Too many Critter Insts: %d", i, count);
        return NULL;
    }
    if (i == count) {
        NumCritterInsts++;
        if (NumCritterInsts > MaxCritInsts) {
            MaxCritInsts = NumCritterInsts;
        }
    }
    c = &CritterInsts[i];
    memset(c, 0, sizeof(Critter));
    CritterInsts[i].index = (s16)i;
    CritterInsts[i].id = CritterNewID;
    if (++CritterNewID > 4095) {
        CritterNewID = 1;
    }
    return c;
}


static inline mbnode *Obj3E_GetSlot(Critter *o, s32 i) {
    mbnode *p;
    if (i < 0) {
        return NULL;
    }
    p = o->atree.firstanode[i].obj;
    if (p == NULL) {
        return NULL;
    }
    return p;
}

Critter *CritterNewInst(s32 etype, s32 subtype, f32 (*initmat)[4]) {
    CritterPackedType *cdef;
    CritterPackedType *def;
    Critter *obj;
    Critter *prev;
    CritterPackedType *cur;
    Critter *child;
    struct atreeheader *info;
    mbnode *p;
    s32 idx;
    s32 n;

    def = CritterETypes[etype][subtype];
    if (def == NULL) {
        Errorf("No Critter type %d subtype %d loaded", etype, subtype);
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
    CritterInitGeo(obj, initmat, subtype);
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
        n = AtreeFindNodeIdx((char *)info->nodeinfo, info->numnodes, child->hdr->rootnode, 0x10);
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
        obj->waypoint = (struct LOOKOUT *)FindClosestWaypoint(1e+01f, obj->worldpos, 0);
        break;
    }
    return obj;
}


/* 0x8003DE70 -- create and configure a particle system from one descriptor. */
void CritterDoParticle(Critter *critter, CritterSfxRecord *sfx, s32 pfxidx)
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
    if ((flags & 0x4000) && pfxidx >= 0) {
        parent = Effects[pfxidx].node;
    } else if (critter->movenode != NULL) {
        parent = critter->movenode;
    } else {
        parent = critter->mbnode;
    }
    switch (kind) {
    case 0x02000000:
        psys = MBNewPsysDefault(unitmat, parent, 0, 1);
        if (psys != NULL) {
            MBPsysSetPTime(psys, 0.2f, 0.2f);
            MBTreeSetFlags(psys, 0x880, 1);
            MBPsysSetPParm(psys, 3, 1.0f, 1.0f, 1.0f, 0.0f);
        }
        break;
    case 0x01000000:
    default:
        psys = MBNewPsysDefault(unitmat, parent, 0, 1);
        MBPsysSetPTime(psys, 0.5f, 0.5f);
        break;
    }
    if (psys == NULL) {
        Errorf("Critter unable to generate psys");
    } else {
        ((mbnode *)psys)->mat[3][0] = sfx->offset[0];
        ((mbnode *)psys)->mat[3][1] = sfx->offset[1];
        ((mbnode *)psys)->mat[3][2] = sfx->offset[2];
        MBPsysSetPTex(psys, tex);
        MBPsysSetERate4(psys, rate, rate, rate, rate);
        MBPsysSetETime(psys, etime, 0.034f);
        MBPsysSetPSpeed(psys, speed);
    }
}


/* 0x8003DC64 -- start the record's effect and set its owner, parent, color
 * and scale. */
s32 CritterDoSfxSub(Critter *critter, CritterSfxRecord *sfx, f32 *tpos,
                    s32 parent, u32 fxflags)
{
    u32 color;
    u32 treeFlags;
    u32 effectFlags;
    s32 useSceneRoot;
    s32 result;
    s32 effect;
    void *parentnode;
    f32 scale;

    effect = sfx->sfxidx;
    if (effect < 0) goto fail;
    treeFlags = 0x800;
    effectFlags = 0;
    if ((fxflags & 4) != 0) treeFlags |= 0x80080;
    if ((fxflags & 0x100000) != 0) treeFlags |= 0x80040;
    if ((fxflags & 0x1000) != 0) treeFlags |= 0x801000;
    if ((fxflags & 0x80000) != 0) treeFlags |= 0x40000000;
    useSceneRoot = fxflags & 0x2000;
    if (useSceneRoot != 0) treeFlags &= ~0x800;
    if ((fxflags & 0x10) != 0) effectFlags |= 0x200000;
    if ((fxflags & 0x8000) != 0) {
        effectFlags |= gCurWorldIdx == 8 ? 0x08000000 : 0x10000;
    }
    if ((fxflags & 0x10000) != 0) effectFlags |= 0x400000;
    if ((fxflags & 0x20000) != 0) effectFlags |= 0x02000000;
    if ((fxflags & 0x400000) != 0) effectFlags |= 0x04000000;
    if ((fxflags & 0x800000) != 0) effectFlags |= 0x20000000;

    result = StartFXSub(effect, tpos, effectFlags, treeFlags,
                        sfx->maxlen);
    SfxSetOwner(result, critter->id | 0x1000);
    if (useSceneRoot != 0) {
        SfxSetParent(result, MBPreSortParentNode);
    } else if ((fxflags & 0x40) != 0) {
        SfxSetMat(result, (u8 *)critter->mbnode, NULL);
    } else if (parent) {
        if ((fxflags & 0x800) != 0) {
            parentnode = critter->root->parent;
        } else if ((fxflags & 1) != 0) {
            parentnode = critter->root;
        } else {
            parentnode = critter->movenode;
        }
        SfxSetParent(result, parentnode);
    }
    color = sfx->color;
    if (color != 0xFFFFFFFF) {
        MBTreeSetColor(Effects[result].atree.root->obj, color, 1);
    }
    scale = sfx->scale;
    if (critter->mbnode != NULL &&
        (critter->mbnode->flags & 8) != 0) {
        scale *= critter->mbnode->scale[1];
    }
    if (scale != 1.0) {
        MBTreeSetScale((mbnode *)Effects[result].node, scale, scale, scale);
    }
    goto done;

fail:
    result = -1;
done:
    return result;
}


/* 0x8003D7E0 */
s32 CritterDoSfx(Critter *critter, s32 fxidx, f32 *fxpos, s32 parent, s32 psfxidx)
{
    CritterSfxRecord *entry;
    s32 result;
    u32 flags;
    f32 mtxTmp[16];
    f32 world[4];
    f32 color[4];
    f32 scale;
    f32 skinValue;
    s32 nodeCount;
    s32 audio;
    s16 skinParam;

    result = -1;
    if (fxidx < 0) {
        return -1;
    }
    entry = &critter->hdr->header->sfx[fxidx];
    flags = entry->flags;

    if ((flags & 0x400) != 0) {
        if ((AuxLevels & 0x80) != 0) {
            return -1;
        }
        MBTreeSetFlags(critter->root, 1, 0);
        MBTreeSetFlags(critter->root->child, 2, 2);
    }

    if (critter->mbnode != NULL &&
        (critter->mbnode->flags & 8) != 0) {
        scale = critter->mbnode->scale[1];
    } else {
        scale = 1.0f;
    }
    color[0] = entry->offset[0] * scale;
    color[1] = entry->offset[1] * scale;
    color[2] = entry->offset[2] * scale;

    if ((flags & 0x0F000000) != 0) {
        CritterDoParticle(critter, entry, psfxidx);
    } else if ((flags & 0x100) != 0) {
        skinValue = entry->rate;
        nodeCount = (s32)(30.0 * entry->maxlen);
        skinParam = entry->zmod;
        if (entry->sfxidx >= 0) {
            SetSkinFX(&critter->skinfx, entry->sfxidx,
                      nodeCount, skinParam, skinValue);
        } else {
            SetSkinFX(&critter->skinfx, TextureDeath[critter->dmgtype & 0xF], 10,
                      0, 0.5f);
        }
    } else if ((flags & 0x200) != 0) {
        nodeCount = 0;
        psfxidx = 0;
        /* parentSfxIndex is reused as the byte offset of colnodes[nodeCount]:
         * indexing &critter->colnodes[nodeCount] instead turns `li r28,0` into
         * `addi r28,r24,0` (the only difference). */
        for (; nodeCount < critter->hdr->ncolnodes;
             nodeCount++, psfxidx += sizeof(CritterHitNode)) {
            u8 *node = (u8 *)critter + offsetof(Critter, colnodes) + psfxidx;
            if ((((CritterHitNode *)node)->colnode->flags & 1) == 0) {
                world[0] = ((CritterHitNode *)node)->position[0] + color[0];
                world[1] = ((CritterHitNode *)node)->position[1] + color[1];
                world[2] = ((CritterHitNode *)node)->position[2] + color[2];
                result = CritterDoSfxSub(critter, entry, world, 0, flags);
            }
        }
    } else if (entry->sfxidx >= 0) {
        if ((flags & 0x801) != 0) {
            parent = 1;
            world[0] = color[0];
            world[1] = color[1];
            world[2] = color[2];
        } else if ((flags & 0x80) != 0) {
            parent = 0;
            world[0] = critter->initpos[0] + color[0];
            world[1] = critter->initpos[1] + color[1];
            world[2] = critter->initpos[2] + color[2];
        } else if ((flags & 0x40) != 0) {
            if (critter->movenode != NULL) {
                GetWorldMat(critter->movenode, mtxTmp, color);
                world[0] = mtxTmp[12];
                world[1] = mtxTmp[13];
                world[2] = mtxTmp[14];
            } else {
                world[0] = critter->worldpos[0];
                world[1] = critter->worldpos[1];
                world[2] = critter->worldpos[2];
            }
            if (fxpos != NULL) {
                world[0] = fxpos[0] + world[0];
                world[1] = fxpos[1] + world[1];
                world[2] = fxpos[2] + world[2];
            }
            parent = 0;
        } else if (fxpos != NULL) {
            world[0] = fxpos[0] + color[0];
            world[1] = fxpos[1] + color[1];
            world[2] = fxpos[2] + color[2];
        } else {
            world[0] = color[0];
            world[1] = color[1];
            world[2] = color[2];
        }
        result = CritterDoSfxSub(critter, entry, world, parent, flags);
    } else {
        result = -1;
    }

    audio = entry->sndidx;
    if (audio >= 0) {
        if (critter->move >= 0 &&
            (critter->hdr->moves)[critter->move].type == 17) {
            AudioPlaySound(audio, 224, critter->worldpos, 0);
        } else {
            AudioPlaySound(audio, 224, critter->worldpos, 1);
        }
    }
    if ((flags & 2) != 0) {
        ShakeCamera(0, 0, 90, 100, 0.1f);
    }
    if ((flags & 0x20) != 0) {
        DoWorldEffects();
    }
    if ((entry->flags & 0x40000) != 0) {
        if (critter->killfxidx >= 0) {
            Errorf("Critter: > 1 killfx");
        } else {
            critter->killfxidx = (s16)result;
        }
    }
    if (entry->nextfxidx >= 0) {
        CritterDoSfx(critter, entry->nextfxidx, fxpos, parent, result);
    }
    return result;
}


/* 0x8003D0A4 -- start a damage descriptor's effect at `position` or the
 * critter, and give it its damage, hit sound, morph and launch velocity.
 * Returns the effect index or -1.  Xbox CritterDoDamageFX (0x694 bytes), next
 * to its only caller CritterDoDamage in both builds; this was named
 * CritterDoTexmodNode, an Xbox 0x65-byte function GC does not have. */
s32 CritterDoDamageFX(Critter *critter, s32 dmgidx, s32 parent, f32 *loc)
{
    /* float[4] though only xyz is used: [3] changes the frame and the
     * build fails. */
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

    container = critter->hdr->header;
    desc = &container->damage[dmgidx];
    if ((desc->flags & 0x4000) != 0 &&
        (f64)critter->maxfballtime > 0.0 && desc->type != 1) {
        return -1;
    }
    if (critter->mbnode != NULL &&
        (critter->mbnode->flags & 8) != 0) {
        scale = critter->mbnode->scale[1];
    } else {
        scale = 1.0f;
    }
    offset[0] = desc->offset[0] * scale;
    offset[1] = desc->offset[1] * scale;
    offset[2] = desc->offset[2] * scale;
    if (parent) {
        world[0] = offset[0];
        world[1] = offset[1];
        world[2] = offset[2];
        if (loc != NULL) {
            MulBodyVecMat4(loc, loc, &critter->mtx[0][0]);
            world[0] = loc[0] + world[0];
            world[1] = loc[1] + world[1];
            world[2] = loc[2] + world[2];
        }
    } else if (loc != NULL) {
        MulVecMat3(offset, world, &critter->mtx[0][0]);
        world[0] = loc[0] + world[0];
        world[1] = loc[1] + world[1];
        world[2] = loc[2] + world[2];
    } else {
        MulVecMat4(offset, world, &critter->mtx[0][0]);
    }

    result = CritterDoSfx(critter, desc->fxidx, world, parent, -1);
    if (result < 0) {
        goto done;
    }

    flags = 0x801;
    sfxDesc = &container->sfx[desc->fxidx];
    amount = desc->amount;
    if (critter->hdr->desc->etype != 4) {
        flags |= 8;
        CritterSetFxHitTime(999.0f, critter, Effects[result].id);
    }

    switch (desc->type) {
    case 1:
        flags |= 6;
        if ((desc->flags & 0x4000) != 0 &&
            (f64)critter->maxfballtime > 0.0) {
            Effects[result].endtime = ATime + critter->maxfballtime;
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
        PlaceEffectOnFloor(result, Effects[result].node);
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
            SfxSetMorph(result, morphTarget, morph, speed);
            if ((desc->flags & 0x800) != 0) {
                Effects[result].flags |= 0x8000;
            }
            if ((desc->dmgtype & DMG_STICKY) != 0) {
                Effects[result].webtime = speed;
                Effects[result].flags &= ~0x20;
            }
        }

        if (desc->speed_min > 0.0f) {
            speed = (f32)(((f64)(damage = critter->difficulty) < 0.5)
                              ? 0.5
                              : ((f64)damage > 1.5)
                                    ? 1.5
                                    : (f64)damage);
            speed = (f32)(0.75 * ((f64)speed - 0.5)) *
                        (desc->speed_max - desc->speed_min) +
                    desc->speed_min;

            if ((desc->flags & 4) != 0) {
                velocity[0] = critter->mtx[2][0];
                velocity[1] = critter->mtx[2][1];
                velocity[2] = critter->mtx[2][2];
            } else if ((desc->flags & 1) != 0 && critter->tgtpidx >= 0) {
                GetPlayerColPos(critter->tgtpidx, velocity);
                velocity[0] -= Effects[result].node->mat[3][0];
                velocity[1] -= Effects[result].node->mat[3][1];
                velocity[2] -= Effects[result].node->mat[3][2];
            } else {
                velocity[0] = critter->mtx[2][0];
                velocity[1] = critter->mtx[2][1];
                velocity[2] = critter->mtx[2][2];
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

        if ((AuxLevels & 0x10) != 0 && Options.showpos != 0) {
            DmgFxAdd(result);
        }
    }
done:
    return result;
}

/* Xbox CriterSfxNumFrames (0x15 bytes): frame count of effect `fx`, -1 if
 * none.  Inlined into CritterDoDamage. */
static inline s32 CriterSfxNumFrames(s32 sfxidx)
{
    s32 frames;

    frames = -1;
    if (sfxidx >= 0) {
        frames = Effects[sfxidx].atree.animinfo.numframes;
    }
    return frames;
}

/* 0x8003CA98 -- dispatch one move action descriptor on activation or release. */
void CritterDoDamage(Critter *critter, s32 dmgidx, s32 action, s32 dofx)
{
    CritterDamageDef *desc;
    s16 type;
    s32 i;
    s32 node;
    /* float[4] though only xyz is used: [3] fails the build. */
    f32 vel[4];
    u8 unused1[8];
    f32 dir[3];

    desc = &critter->hdr->header->damage[dmgidx];
    type = desc->type;
    switch (type) {
    case 5:
        if (dofx) {
            for (i = 0; i < SafeRockNum; i++) {
                node = CritterDoDamageFX((Critter *)critter, dmgidx, 0, zerovector);
                if (node >= 0) {
                    MBNodeSetParent(SfxGetNode(node),
                                    ItemGetNode(SafeRockItemIdx[i]));
                }
            }
        }
        break;
    case 6:
        if (dofx) {
            if (SafeRockNum != 0) {
                SafeRockIdx = SafeRockNearestTarget(critter->tgtpidx);
                if (SafeRockIdx >= 0) {
                    node = CritterDoDamageFX((Critter *)critter, dmgidx, 0, zerovector);
                    if (node >= 0) {
                        MBNodeSetParent(
                            SfxGetNode(node),
                            ItemGetNode(
                                SafeRockItemIdx[SafeRockIdx]));
                        SafeRockActiveCounter[SafeRockIdx] =
                            (f32)(0.0333333 * (f64)(CriterSfxNumFrames(node) - 1));
                    }
                }
            }
        }
        break;
    case 8:
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 0, critter->tgtpos);
        }
        break;
    case 0:
        CritterNodePlayerCollide((Critter *)critter, (struct CritterDamageDef *)desc, 1);
        CritterNodeEnemyCollide((Critter *)critter, (u8 *)desc);
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 1, NULL);
        }
        if (critter->dmgdbgnode != NULL) {
            DmgFxCircleUpdate((u8 *)critter->dmgdbgnode, 1, desc->radius);
        } else if ((AuxLevels & 0x10) && Options.showpos) {
            critter->dmgdbgnode = (struct mbnode *)DmgFxCircleAdd(
                desc->radius, desc->pitch, desc->angle, critter->movenode,
                desc->offset, 0);
        }
        break;
    case 4:
        CritterFirePlayerCollide((Critter *)critter, (struct CritterDamageDef *)((u8 *)((u8 *)desc)));
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 1, NULL);
        }
        if (critter->dmgdbgnode != NULL) {
            DmgFxConeUpdate((u8 *)critter->dmgdbgnode, 1, desc->hitrad,
                            desc->radius, desc->pitch, desc->angle);
        } else if ((AuxLevels & 0x10) && Options.showpos) {
            critter->dmgdbgnode = (struct mbnode *)DmgFxConeAdd(
                desc->hitrad, desc->radius, desc->pitch, desc->angle,
                critter->movenode, desc->offset, 0);
        }
        break;
    case 1:
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 0, critter->moveOrigin);
        }
        break;
    case 7:
        if (action == 1) {
            CritterGrabPlayer(critter, desc);
            if (dofx) {
                CritterDoDamageFX((Critter *)critter, dmgidx, 0, critter->moveOrigin);
            }
            if (critter->dmgdbgnode != NULL) {
                DmgFxCircleUpdate((u8 *)critter->dmgdbgnode, 1, desc->radius);
            } else if ((AuxLevels & 0x10) && Options.showpos) {
                critter->dmgdbgnode = (struct mbnode *)DmgFxCircleAdd(
                desc->radius, desc->pitch, desc->angle, critter->movenode,
                desc->offset, 0);
            }
        } else if (action == 2) {
            node = critter->grabpidx;
            if (node >= 0) {
                CritterReleasePlayer(critter, desc, dir, node);
            }
        }
        break;
    case 2:
    case 3:
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 1, NULL);
        }
        break;
    case 9:
        if (dofx) {
            f32 angle = acosf(desc->arc);
            vel[0] = critter->initmat[2][0];
            vel[1] = critter->initmat[2][1];
            vel[2] = critter->initmat[2][2];
            YawVec3(vel, vel, desc->angle);
            PitchVec3(vel, vel, desc->pitch);
            vel[0] = vel[0] * desc->speed_min;
            vel[1] = vel[1] * desc->speed_min;
            vel[2] = vel[2] * desc->speed_min;
            BossSpewCoins(critter->moveOrigin, vel, angle);
        }
        break;
    default:
        if (dofx) {
            CritterDoDamageFX((Critter *)critter, dmgidx, 1, NULL);
        }
        break;
    }
}



/* 0x8003C988 -- pick a move of `type` (not flagged 4): mode 0 only ready
 * ones, else the one ready soonest (mode 2: the first found); with no match
 * and mode != 0, fall back to MOVE_READY. */
s32 CritterFindMoveType(Critter *critter, s32 movetype, s32 force)
{
    CritterMove *move;
    CritterPackedType *hdr;
    s32 i;
    s32 result;
    f32 best;
    f32 remaining;

    hdr = critter->hdr;
    i = 0;
    result = -1;
    best = 0.0f;

    for (; i < hdr->nmoves; i++) {
        move = &hdr->moves[i];
        if ((move->flags & 4) == 0 && move->type == movetype) {
            if ((f64)move->interval > 0.0) {
                /* Time is read through a volatile cast here: a plain read changes the code */
                remaining = critter->movetime[i] + move->interval - (*(volatile f32 *)&Time);
            } else {
                remaining = 0.0f;
            }
            if ((f64)remaining <= 0.0 || force != 0) {
                if (result < 0 || remaining < best) {
                    best = remaining;
                    result = i;
                    if (force == 2) {
                        break;
                    }
                }
            }
        }
    }

    if (result < 0 && force != 0) {
        Errorf("Critter can not find move type: %d", movetype, force);
        result = CritterFindMoveType(critter, MOVE_READY, 1);
    }
    return result;
}

/* 0x8003C8D4 -- classify the desired move against the current move's
 * interrupt policy and their priorities. */
s32 CritterAnimInterrupt(CritterMove *curmove, CritterMove *dmove)
{
    s32 av;
    s32 bv;
    s32 result;

    result = 1;
    av = curmove->priority;
    bv = dmove->priority;
    switch (curmove->interrupt) {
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


/* 0x8003C6FC -- advance the pattern step or record the pattern/move use
 * time, then make moveIndex the current move. */
void CritterMoveDone(Critter *critter, s32 dmoveidx)
{
    CritterMove* move;
    Critter* child;
    s32 nextPatternMove;
    s32 currentMove;

    nextPatternMove = -1;
    move = NULL;
    currentMove = critter->move;
    if (currentMove >= 0) {
        move = &(critter->hdr->moves)[currentMove];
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

    if (critter->pattern >= 0) {
        if (critter->parent == NULL || critter->parent->pattern < 0) {
            critter->patidx++;
            if (critter->patidx < 8) {
                CritterPattern* patterns =
                    critter->hdr->patterns;
                nextPatternMove =
                    patterns[critter->pattern].moveidx[critter->patidx];
            }
            if (nextPatternMove < 0) {
                critter->pattern = -1;
                critter->patidx = -1;
                for (child = critter->child; child != NULL; child = child->child) {
                    child->pattern = -1;
                    child->patidx = -1;
                }
            }
        }
    } else {
        if (critter->dpattern >= 0) {
            critter->patterntime[critter->dpattern] = Time;
            critter->pattern = critter->dpattern;
            critter->patidx = 0;
        } else {
            critter->movetime[dmoveidx] =
                (f32)(0.0333333333 * (f32)(critter->atree.animinfo.numframes - 2) +
                      Time);
        }
    }

    if (critter->killfxidx >= 0) {
        critter->killfxidx = DeleteEffect(critter->killfxidx, 1);
    }
    critter->move = (s16)dmoveidx;
    critter->holdtime = 0.0f;
}

static inline s32 CritterGetDmoveCopy(Critter *critter) {
    s16 a = critter->dpattern;
    s16 b;
    s32 idx;

    if (a >= 0 && (b = critter->patidx) >= 0 && b < 8) {
        idx = (*(s16 (**)[0x28])((u8 *)critter->hdr + 0x128))[a][b + 0x11];
        if (idx >= 0) {
            return idx;
        }
    }
    return critter->dmove;
}

void CritterAnimate(Critter *critter) {
    u8 *cur = NULL;
    u8 *next = NULL;
    s32 curIdx = (critter)->move;
    s32 idx = CritterGetDmoveCopy(critter);
    s32 newIdx = idx;
    s32 anim;
    s32 mode;
    s32 res;
    u8 *p;

    if (curIdx >= 0) {
        cur = (u8 *)&(critter)->hdr->moves[curIdx];
    }
    if (idx >= 0) {
        next = (u8 *)&(critter)->hdr->moves[idx];
    }
    if (next == NULL) {
        anim = ((CritterMove *)cur)->seqidx;
        mode = 0;
    } else if (!(AuxLevels & 0x80) && next != cur && ((CritterMove *)next)->priority >= 0xF00 &&
               (cur == NULL || ((CritterMove *)cur)->interrupt != 0)) {
        anim = ((CritterMove *)next)->seqidx;
        mode = 3;
    } else if ((critter)->holdtime > Time) {
        anim = cur != NULL ? ((CritterMove *)cur)->seqidx : -1;
        newIdx = curIdx;
        mode = 0;
    } else if (AuxLevels & 0x80) {
        anim = next != NULL ? ((CritterMove *)next)->seqidx : 0;
        if (cur == NULL) {
            mode = 3;
        } else if (cur != next && ((CritterMove *)cur)->type == 1) {
            mode = 3;
        } else {
            mode = 1;
        }
    } else {
        anim = ((CritterMove *)next)->seqidx;
        if (cur != NULL) {
            mode = CritterAnimInterrupt((CritterMove *)cur, (CritterMove *)next);
        } else {
            mode = 3;
        }
    }
    if (anim < 0) {
        FatalErrorC("Critter has seq < 0 (shouldn't happen)", 0x800000);
    }
    if (cur != next && mode == 0 && Time > (critter)->holdtime && AnimDone(&(critter)->atree.animinfo) != 0) {
        mode = 1;
    }
    if ((critter)->freezetime > 0) {
        res = 0;
        (critter)->atree.animinfo.starttime += SPF;
    } else {
        res = AnimateATree(&(critter)->atree, anim, mode);
    }
    if (cur != NULL && cur == next && ((CritterMove *)cur)->type == 0) {
        res = 0;
    }
    for (p = (u8 *)(critter)->addaniminst; p != NULL; p = (u8 *)((CritterSubnode *)p)->next) {
        if (anim >= ((CritterSubnode *)p)->atree.animinfo.numseqs) {
            anim = 0;
        }
        AnimateATree((atree *)p, anim, mode);
    }
    res &= 3;
    if (((critter)->didtrans = res) != 0) {
        CritterMoveDone((Critter *)(critter), newIdx);
    } else if (newIdx < 0 && AnimDone(&(critter)->atree.animinfo) != 0) {
        critter->move = -1;
    }
}


/* 0x8003C11C Xbox CritterGetDoAction (0x1C0) -- convert move frame windows
 * into the two activation edges consumed by CritterDoActions. */
u32 CritterGetDoAction(Critter *critter, CritterMove *move, s32 frame)
{
    u32 result;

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
        if (second >= 0 && (critter->didaction & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    case MOVE_SHOOT: {
        s16 flags = critter->didaction;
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
        if ((critter->didaction & 1) == 0 && frame >= move->actionframe &&
            (idx = critter->tgtpidx) >= 0) {
            GetPlayerColPos(idx, critter->tgtpos);
            result |= 1;
        }
        second = move->actionframe2;
        if (second >= 0 && ((flags = critter->didaction) & 1) != 0 &&
            (flags & 2) == 0 && frame >= second) {
            result |= 2;
        }
        break;
    }
    default: {
        s16 flags = critter->didaction;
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


/* 0x8003BDF4 Xbox CritterLookForCriticalMove (0x1E4) -- pick the next move
 * from the critter state, the current move's link and the boss rune state,
 * then from damage reactions (knockdown/knockback, roar, hit reaction) if
 * none was picked. */
void CritterLookForCriticalMove(Critter *c)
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


/* 0x8003BC28 Xbox CritterChildCriticalMove (0x145) -- the child version of
 * CritterLookForCriticalMove: the death move, a boss-rune ready move or the
 * linked move; damage reactions only if none was picked. */
void CritterChildCriticalMove(Critter *critter)
{
    CritterMove *move;

    move = &(critter->hdr->moves)[critter->move];
    if (critter->state == 1) {
        critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_DEATH, 1);
    } else if (gBossRuneState >= 3 && gBossRuneState <= 5 && gBossType == 35) {
        critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_READY, 0);
    } else if (move->nextidx >= 0) {
        critter->dmove = move->nextidx;
    }
    if (critter->dmove < 0 && (critter->dmgtype & 0x120) != 0) {
        if ((critter->dmgtype & 0x100) != 0) {
            critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_KNOCKDOWN, 0);
        }
        if (critter->dmove < 0) {
            critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_KNOCKBACK, 0);
        }
    }
    if (critter->dmove < 0 &&
        critter->dmgtaken >=
            (f32)(s32)(50.0 * crit_player_roar_damage_mul[CritterNActivePlayers])) {
        critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_ROAR, 0);
    }
    if (critter->dmove < 0 && (critter->dmgtype & 0x10) != 0) {
        critter->dmove = (s16)CritterFindMoveType((Critter *)critter, MOVE_HITREACT, 0);
    }
    if (critter->dmove >= 0) {
        critter->dpattern = -2;
    }
}


/* 0x8003BAFC -- pick a ready MOVE_BLOCK move whose target player is attacking
 * (the last one that qualifies).  Xbox CritterLookForBlock (0xEA). */
void CritterLookForBlock(Critter *critter)
{
    s32 i;
    CritterMove *moves;
    CritterMove *move;
    u32 flags;
    s32 player;

    i = 0;
    moves = critter->hdr->moves;

    while (i < critter->hdr->nmoves) {
        move = &moves[i];
        if (move->type != MOVE_BLOCK) {
            goto next;
        }
        flags = move->flags;
        if ((flags & 4) != 0) {
            goto next;
        }
        if ((flags & 2) != 0 && critter->nkids != critter->activekids) {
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
            Time < critter->movetime[i] + move->interval) {
            goto next;
        }
        player = CritterGetTargetSub((Critter *)critter, &move->vis, 0);
        if (player < 0 || PlayerAttacking(player, 1) == 0) {
            goto next;
        }
        critter->dmove = (s16)i;

    next:
        i++;
    }
}


/* 0x8003B7D8 -- continue the current pattern, else pick the least recently
 * used ready pattern or attack move (MOVE_ATTACKS..MOVE_FINISH) and its
 * target.  Xbox CritterLookForAttack (0x32C). */
void CritterLookForAttack(Critter *c)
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
        if (Time < *time + pattern->interval) {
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
            Time < c->movetime[i] + move->interval) {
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


/* 0x8003B67C Xbox CritterLookForTranslate (0x156) -- pick the ready step
 * move (MOVE_STEPFIRST..MOVE_STEPLAST) that scores best for the current
 * target position. */
void CritterLookForTranslate(Critter *c)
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
            Time <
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


/* 0x8003B4CC -- follow the current move's link, else step to the next move,
 * skipping MOVE_FINISH moves and moves linking back to the current one. */
void CritterGetNextMove(Critter *critter)
{
    s16 count;
    CritterMove *moves;
    CritterMove *move;
    Critter *child;
    s16 linked;
    s32 childrenDone;

    moves = critter->hdr->moves;
    count = critter->hdr->nmoves;
    move = &moves[critter->move];
    if (critter->move < 0) {
        critter->dmove = 0;
        return;
    }
    linked = move->nextidx;
    if (linked >= 0) {
        critter->dmove = linked;
        return;
    }

    if (move->type == 1) {
        childrenDone = 1;
        for (child = critter->child; child != NULL; child = child->child) {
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
            critter->dmove = critter->move;
            return;
        }
    }

    critter->dmove = critter->move + 1;
    for (;;) {
        move = &moves[critter->dmove];
        if (critter->dmove >= count) {
            critter->dmove = 0;
            continue;
        }
        if (move->type == MOVE_FINISH) {
            critter->dmove++;
            continue;
        }
        if (move->nextidx == critter->move) {
            critter->dmove++;
            continue;
        }
        break;
    }
    for (child = critter->child; child != NULL; child = child->child) {
        child->dmove = -1;
    }
    if (critter->move >= 0 && moves[critter->move].type == 0x11) {
        MBTreeClearFlags(critter->root, 1, 0);
        MBTreeClearFlags(critter->root->child, 2, 2);
    }
}


/* 0x8003B300 Xbox CritterDoActions (0x178) -- activate frame-gated move
 * actions, sounds and particles. */
void CritterDoActions(Critter *critter, CritterMove *move, s32 frame)
{
    u32 events;
    s16 oldFlags;
    CritterDamageDef *entry;

    if (critter->dmgdbgnode != NULL) {
        DmgFxNodeUpdate((u8 *)critter->dmgdbgnode, 0, 0.0f, 0.0f, 0.0f, 0.0f);
    }
    if (move->actionframe >= 0) {
        events = CritterGetDoAction((Critter *)critter, (CritterMove *)move, frame);
        oldFlags = critter->didaction;
        if ((events & 1) != 0) {
            if (move->type != MOVE_SPRAY) {
                critter->didaction = oldFlags | 1;
            }
            if (move->damageidx >= 0) {
                CritterDoDamage(critter, move->damageidx, 1,
                                     !(oldFlags & 1));
            }
        }
        if ((events & 2) != 0) {
            if (move->type != MOVE_SPRAY) {
                critter->didaction |= 2;
            }
            if (move->damageidx2 >= 0) {
                CritterDoDamage(critter, move->damageidx2, 2,
                                     !(oldFlags & 2));
            }
        }
    }
    if (move->damageidx >= 0) {
        entry = &critter->hdr->header->damage[move->damageidx];
        if ((entry->flags & 0x4000) && critter->maxfballtime > 0.0 &&
            entry->type != 1) {
            return;
        }
    }
    if ((critter->didfx & 1) == 0 && move->movefx >= 0 && frame >= move->fxframe) {
        critter->didfx |= 1;
        CritterDoSfx((Critter *)critter, move->movefx, NULL, 1, -1);
    }
    if ((critter->didfx & 2) == 0 && move->movefx2 >= 0 && frame >= move->fxframe2) {
        critter->didfx |= 2;
        CritterDoSfx((Critter *)critter, move->movefx2, NULL, 1, -1);
    }
}


static inline void *GetModel(Critter *obj, s32 idx) {
    void *model = obj->root;
    void *m;
    if (idx < 0) {
        return model;
    }
    m = (obj)->atree.firstanode[idx].obj;
    if (m == NULL) {
        m = model;
    }
    return m;
}

/* 0x8003B1CC Xbox CritterDoTransition (0x112) -- refresh the target player
 * and, after a move change, the move node; snapshot moveOrigin and the move
 * node's world matrix. */
void CritterDoTransition(Critter *critter, CritterMove *move) {
    void *entry = NULL;

    if ((critter)->move >= 0) {
        entry = (u8 *)&(critter)->hdr->moves[(critter)->move] + 0x60;
    }
    if ((critter)->tgtpidx < 0 || (critter)->didtrans != 0) {
        if ((critter)->blindtime > 0) {
            critter->tgtpidx = -1;
        } else if (critter->dtgtpidx >= 0) {
            critter->tgtpidx = critter->dtgtpidx;
        } else {
            critter->tgtpidx = CritterGetTargetSub(critter, entry, 1);
        }
    }
    if ((critter)->didtrans != 0) {
        (critter)->didaction = 0;
        (critter)->didfx = 0;
        if ((critter)->dmgdbgnode != NULL) {
            MBRemoveNode((void *)(critter)->dmgdbgnode, 1);
            critter->dmgdbgnode = NULL;
        }
        (critter)->movenode = (struct mbnode *)GetModel(critter, move->nodeidx);
    }
    (critter)->prevpos[0] = (critter)->moveOrigin[0];
    (critter)->prevpos[1] = (critter)->moveOrigin[1];
    (critter)->prevpos[2] = (critter)->moveOrigin[2];
    GetWorldMat((void *)(critter)->movenode, (critter)->worldMoveMatrix, 0);
}


static inline f32 yaw2(f32 x, f32 z) {
    return atan2(x, z);
}


/* 0x8003AF4C -- turn the critter toward its target player, its waypoint or its
 * spawn yaw, limited by move->turn and hdr->maxyaw. */
void CritterRotate(Critter *critter, CritterMove *move)
{
    f32 delta;
    f32 turn;
    f32 limit;
    f32 target[4];

    turn = move->turn;
    limit = critter->hdr->maxyaw;
    if ((move->flags & 0x20) != 0) {
        delta = critter->inityaw - critter->curyaw;
    } else if (critter->grabpidx >= 0) {
        delta = 0.0f;
    } else {
        if (critter->tgtpidx >= 0 && (f64)turn > 0.0) {
            GetPlayerColPos(critter->tgtpidx, target);
            target[0] -= critter->worldpos[0];
            target[1] -= critter->worldpos[1];
            target[2] -= critter->worldpos[2];
            if ((critter->hdr->flags & 0x400) != 0) {
                delta = yaw2(target[0], target[2]) - critter->curyaw;
            } else {
                f32 angle = yaw2(target[0], target[2]) - critter->inityaw;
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
                delta = (critter->inityaw + clamped) -
                        critter->curyaw;
            }
        } else if (critter->waypoint != NULL && critter->ntargets == 0) {
            target[0] = critter->waypoint->worldmat[3][0] - critter->worldpos[0];
            target[1] = critter->waypoint->worldmat[3][1] - critter->worldpos[1];
            target[2] = critter->waypoint->worldmat[3][2] - critter->worldpos[2];
            {
                register f32 z = target[2];
                delta = atan2(target[0], z) - critter->curyaw;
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
        turnStep = turn * SPF;
        if (critter->blindtime > 0) {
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
        critter->curyaw =
            critter->curyaw + delta;
        CopyMat3((f32 *)unitmat, &critter->mtx[0][0]);
        YawMat3(critter->curyaw, &critter->mtx[0][0]);
    }
}


s32 CritterTranslate(Critter *critter, CritterMove *move) {
    CritterMove *mv = (CritterMove *)((u8 *)move);
    f32 n[3];
    f32 delta[4];
    f32 dirZ;
    f32 dirX;
    f32 len;
    f32 range;
    f32 speed;
    union { f32 value; u32 bits; } t0;
    union { f32 value; u32 bits; } t1;
    union { f32 value; u32 bits; } t2;
    f32 contact[4];
    f32 dest[3];
    s32 hits;
    s32 pr = 0;
    s32 tt;
    f32 rad;
    f32 *cpos;
    f32 vel[3];
    u8 pad24[12];
    s32 ret = 0;

    range = critter->hdr->moverad;
    speed = gCurLevel->ene_speed * (mv->speed * SPF);
    if (range <= 0.0f) {
        return 0;
    }
    if (mv->type == 0x38) {
        delta[0] = critter->tgtpos[0] - critter->worldpos[0];
        delta[1] = critter->tgtpos[1] - critter->worldpos[1];
        delta[2] = critter->tgtpos[2] - critter->worldpos[2];
        dirX = delta[0];
        dirZ = delta[2];
        len = fqdist(dirX, dirZ);
        if (len > 0.0) {
            f32 inv = 1.0 / len;
            dirX *= inv;
            dirZ *= inv;
        }
        vel[0] = dirX * speed;
        vel[2] = dirZ * speed;
    } else {
        f32 fx;
        f32 fz;

        if (critter->hdr->flags & 0x40) {
            f32 z;
            f32 x;

            x = critter->initmat[2][0];
            z = critter->initmat[2][2];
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

            x = critter->mtx[2][0];
            z = critter->mtx[2][2];
            len = fqdist(x, z);
            if (len > 0.0) {
                f32 inv = 1.0 / len;
                x *= inv;
                z *= inv;
            }
            fx = x;
            fz = z;
        }
        switch (mv->type) {
        default:
            vel[0] = speed * fx;
            vel[2] = speed * fz;
            break;
        case 0x35:
            vel[0] = -speed * fx;
            vel[2] = -speed * fz;
            break;
        case 0x32:
            vel[2] = speed * fx;
            vel[0] = -speed * fz;
            break;
        case 0x33:
            vel[0] = speed * fz;
            vel[2] = -speed * fx;
            break;
        case 0x36:
            vel[0] = speed * fx;
            vel[2] = speed * fz;
            vel[2] += vel[0];
            vel[0] = -speed * fz + vel[0];
            break;
        case 0x37:
            vel[0] = speed * fx;
            vel[2] = speed * fz;
            break;
        }
    }
    delta[0] = vel[0];
    delta[1] = 0.0f;
    delta[2] = vel[2];
    delta[0] += critter->kbvel[0] * SPF;
    delta[1] += critter->kbvel[1] * SPF;
    delta[2] += critter->kbvel[2] * SPF;
    n[0] = critter->worldpos[0] + delta[0];
    n[1] = critter->worldpos[1] + delta[1];
    n[2] = critter->worldpos[2] + delta[2];
    critter->kbvel[0] = 0.8 * critter->kbvel[0];
    critter->kbvel[1] = 0.8 * critter->kbvel[1];
    critter->kbvel[2] = 0.8 * critter->kbvel[2];
    t0.value = critter->kbvel[0];
    t0.bits &= 0x7FFFFFFF;
    if (t0.value < 0.01) {
        critter->kbvel[0] = 0.0f;
    }
    t1.value = critter->kbvel[1];
    t1.bits &= 0x7FFFFFFF;
    if (t1.value < 0.01) {
        critter->kbvel[1] = 0.0f;
    }
    t2.value = critter->kbvel[2];
    t2.bits &= 0x7FFFFFFF;
    if (t2.value < 0.01) {
        critter->kbvel[2] = 0.0f;
    }
    if (critter->kbvel[1] > 0.0f) {
        critter->kbvel[1] -= 100.0f * SPF;
        if (critter->kbvel[1] < 0.0f) {
            critter->kbvel[1] = 0.0f;
        }
    }
    if (critter->hdr->desc->etype == 4) {
        delta[0] = n[0] - critter->movecenter[0];
        delta[1] = n[1] - critter->movecenter[1];
        delta[2] = n[2] - critter->movecenter[2];
        if (critter->state != 1) {
            len = fqdist(delta[0], delta[2]);
            critter->moverad = len;
            if (critter->hdr->flags & 0x20) {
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
        critter->worldpos[0] = critter->movecenter[0] + delta[0];
        critter->worldpos[1] = critter->movecenter[1] + delta[1];
        critter->worldpos[2] = critter->movecenter[2] + delta[2];
    } else {
        delta[0] = n[0] - critter->worldpos[0];
        delta[1] = n[1] - critter->worldpos[1];
        delta[2] = n[2] - critter->worldpos[2];
        hits = CritterCollideWorld(critter, delta, 0);
        hits += CritterCollideItems(critter, delta, hits);
        tt = CritterCollidePlayers(critter, delta, hits);
        hits += tt;
        pr += tt;
        CritterCollideEnemies(critter, delta, hits);
        cpos = critter->coll_pos;
        rad = critter->hdr->rad;
        dest[0] = cpos[0] + delta[0];
        dest[1] = cpos[1] + delta[1];
        dest[2] = cpos[2] + delta[2];
        crit_colidx = 0;
        crit_skipcol = critter;
        if (CritterMoveNodeCol(rad, 0.0f, cpos, dest, contact, -1, 1) != NULL) {
            delta[2] = 0.0f;
            delta[0] = 0.0f;
        }
        critter->worldpos[0] += delta[0];
        critter->worldpos[1] += delta[1];
        critter->worldpos[2] += delta[2];
        if (pr != 0) {
            ret = 1;
        }
    }
    return ret;
}


void CritterDropItem(Critter *critter) {
    char buf[0x20];
    Item *obj;
    s32 mode;
    char *p;

    obj = NULL;
    mode = 0;
    if (critter->gotitem != NULL) {
        obj = critter->gotitem;
        critter->gotitem = NULL;
        mode = 1;
    } else {
        switch (critter->hdr->desc->etype) {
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
        switch (critter->hdr->desc->etype) {
        case 8:
            NewHelp(0x86, -1, 0);
            break;
        case 7:
            NewHelp(0x8A, -1, 0);
            break;
        }
        if (mode != 0) {
            obj->minoff = 10;
            StartBagFX(&critter->floorpos[0], obj, 0.0f);
            return;
        }
        obj->minoff = 0;
        MBTreeClearFlags((void *)obj->objgrp.node, 2, 0);
        if (obj->info->type == 1) {
            obj->data.powerup.nograb = 0x3C;
        }
        obj->objgrp.worldmat[3][0] = critter->floorpos[0];
        obj->objgrp.worldmat[3][1] = critter->floorpos[1];
        obj->objgrp.worldmat[3][2] = critter->floorpos[2];
        AddItemSub((Item *)obj);
    }
}


/* 0x8003A73C -- collect the level's safe rocks once, then count down each
 * rock's timer and SafeRockActivate it when it runs out. */
void CritterProcessSafeRocks(void)
{
    s32 i;
    s32 count;

    if (SafeRockNum == 0) {
        SafeRockNum =
            SafeRockSetup(SafeRockItemIdx, 16, SafeRockHide);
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
                *timer -= SPF;
                if ((f64)*timer <= 0.0) {
                    SafeRockActivate(SafeRockItemIdx[i]);
                }
            }
        }
    }
}

static inline void CritGetTgtPrintInfo(Critter *critter, f32 *angptr, f32 *distptr,
                                      char *mvstr);
/* 0x80039AD8 -- run boss target distribution, pattern selection and the
 * coordinated root/child animation pass. */
s32 CritterBossAI(Critter *critter)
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

    CritterGetTargetPlayers(critter);
    CritterSetDifficulty(critter);

    for (child = critter->child; child != NULL; child = child->child) {
        CritterGetTargetPlayers(child);
        CritterSetDifficulty(child);
    }

    CritterResolveMultipleTargets(critter);
    CritterProcessSafeRocks();

    if (critter->state == 0) {
        if ((f64)BossActivateTime == 0.0) {
            if ((critter->hdr->flags & 0x80) == 0) {
                BossActivateTime = (f32)(2.0 + (f64)Time);
            }
        } else if ((f64)Time >= (f64)BossActivateTime) {
            wakeDistance = critter->hdr->activedist;
            best = MaxPlayerDist(critter);
            if ((f64)wakeDistance <= 0.0 || best < wakeDistance) {
                CritterActivate(critter);
            }
        }
    }

    if (critter->grabpidx >= 0) {
        LockCamera(30, 2);
    }

    moveIndex = critter->move >= 0 ? critter->move : 0;
    header = critter->hdr;
    move = &header->moves[moveIndex];

    if ((AuxLevels & 0x80) != 0) {
        CritterGetNextMove(critter);
    } else {
        CritterMoveSetup(critter);
        CritterLookForCriticalMove(critter);
        if (critter->dmove < 0) {
            CritterLookForBlock(critter);
        }
        if (critter->dmove < 0) {
            CritterLookForAttack(critter);
            child = critter->child;
            if (child != NULL) {
                rateThreshold = 0.8;
                linkedChildren = 0;
                for (; child != NULL; child = child->child) {
                    CritterMoveSetup(child);
                    if (critter->pattern >= 0) {
                        if (critter->pattern < child->hdr->npatterns) {
                            child->pattern = critter->pattern;
                            child->patidx = critter->patidx;
                            child->dmove =
                                child->hdr->patterns[child->pattern]
                                    .moveidx[child->patidx];
                        }
                    } else if (critter->dmove < 0) {
                        CritterChildCriticalMove(child);
                        if (child->dmove < 0) {
                            CritterLookForAttack(child);
                        }
                        selected = child->dmove;
                        if ((s16)selected < 0) {
                            selected = -1;
                            if ((f64)child->difficulty < rateThreshold) {
                                selected = CritterFindMoveType(child, MOVE_TAUNT, 0);
                            }
                            if (selected < 0) {
                                selected = CritterFindMoveType(child, MOVE_READY, 1);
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
                    critter->dmove = (s16)CritterFindMoveType(critter, 1, 1);
                }
            }
        }
        if (critter->dmove < 0 && move->type < MOVE_ATTACKS) {
            CritterLookForTranslate(critter);
        }
        if (critter->dmove < 0) {
            selected = -1;
            if ((f64)critter->difficulty < 0.8) {
                selected = CritterFindMoveType(critter, MOVE_TAUNT, 0);
            }
            if (selected < 0) {
                selected = CritterFindMoveType(critter, MOVE_READY, 1);
            }
            critter->dmove = (s16)selected;
        }
    }

    CritterAnimate(critter);
    if (critter->move < 0) {
        critter->move = 0;
    }
    move = &critter->hdr->moves[critter->move];
    for (child = critter->child; child != NULL; child = child->child) {
        if (child->state == 1) {
            child->dmove = (s16)CritterFindMoveType(child, MOVE_DEATH, 1);
            CritterAnimate(child);
        } else if ((move->type == 1 || critter->pattern >= 0) &&
                   (gBossRuneState < 2 || gBossRuneState > 3) &&
                   (child->move >= 0 || child->dmove >= 0)) {
            CritterAnimate(child);
        } else {
            CritterCopyAnim(critter, child);
            if (move->type == 1) {
                child->dmove = 0;
            }
        }
    }

    frame = (s32)critter->atree.animinfo.frame;
    duration = move->holdtime;
    done = AnimDone(&critter->atree.animinfo);
    if ((f64)duration > 0.0) {
        switch (move->type) {
        case MOVE_DEATH:
            if (done == 0) {
                critter->holdtime = Time + duration;
            } else if ((f64)Time >= (f64)critter->holdtime) {
                if ((AuxLevels & 0x80) == 0) {
                    CritterDelInst(critter);
                    return 0;
                }
            } else if ((AuxLevels & 0x80) == 0) {
                /* Time is read through a volatile cast here: a plain read changes the code */
                f32 remaining = critter->holdtime - (*(volatile f32 *)&Time);
                BossIsDead = 1;
                if ((f64)remaining < 0.5) {
                    s32 fade = 255 -
                        (s32)(2.0 * (255.0 * remaining));
                    MBTreeSetAlpha(critter->root, fade, 1);
                }
            }
            break;
        default:
            if (done == 0 || (f64)critter->holdtime == 0.0) {
                critter->holdtime = Time + duration;
            }
            break;
        }
    } else {
        critter->holdtime = 0.0f;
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
        critter->addambient = 0xFF;
        break;
    }

    CritterDoTransition(critter, move);
    CritterDoActions(critter, move, frame);
    CritterTranslate(critter, move);
    CritterRotate(critter, move);
    CritterLookAtPlayer(critter, (s32 *)move);

    for (child = critter->child; child != NULL; child = child->child) {
        s32 childFrame;
        CritterMove *childMove;

        childMove = NULL;
        if (child->move >= 0) {
            childFrame = (s32)child->atree.animinfo.frame;
            childMove = &child->hdr->moves[child->move];
            CritterDoTransition(child, childMove);
            CritterDoActions(child, childMove, childFrame);
            CritterTranslate(child, childMove);
            CritterRotate(child, childMove);
        }
        CritterLookAtPlayer(child, (s32 *)childMove);
    }

    floorHit = FloorCollide(critter->worldpos, 0, 0, 2, 5.0f,
                            4.0f, -1000.0f) != NULL
                   ? 1
                   : 0;
    if (floorHit != 0) {
        critter->worldpos[1] = gFloorCollisionResult.mtx[3][1] +
                    critter->hdr->y_offset;
        if (critter->state == 0 && (f64)BossActivateTime == 0.0 &&
            (critter->hdr->flags & 0x80) != 0) {
            s32 surfaceFlags = 0;
            surface = gFloorCollisionResult.obj;
            if (surface != NULL) {
                surfaceFlags |= surface->triggerstate;
                if (surface->parent != NULL) {
                    surfaceFlags |= surface->parent->triggerstate;
                }
            }
            if ((surfaceFlags & 0x10) != 0) {
                BossActivateTime = (f32)(2.0 + (f64)Time);
                BossActivate(critter, 0);
            }
        }
        if (critter->shadow != NULL) {
            CopyMat3((f32 *)&gFloorCollisionResult.mtx, (f32 *)critter->shadow);
            critter->shadow->mat[3][0] = critter->worldpos[0];
            critter->shadow->mat[3][1] = critter->worldpos[1];
            critter->shadow->mat[3][2] = critter->worldpos[2];
            critter->shadow->mat[3][1] =
                (f32)(0.1 +
                      (f64)gFloorCollisionResult.mtx[3][1]);
        }
    }

    if ((AuxLevels & 0x10) != 0 && Options.showpos != 0) {
        CritGetTgtPrintInfo(critter, &targetAngle, &targetDistance, moveName);
        /* lint-allow-next-line FM007: DrawText RGB colour word (white) */
        DrawText(8, 214, 0, 0xFFFFFF, "CRIT %s:%s HT:%d D:%d FR:%d TGT:%d DST:%d ANG:%d    ", moveName,
                 critter->hdr->moves[critter->move].name, (s32)critter->health,
                 (s32)(10.0f * critter->difficulty),
                 (s32)(0.5 + critter->atree.animinfo.frame),
                 critter->tgtpidx, (s32)(0.5 + targetDistance),
                 (s32)(0.5 + targetAngle));

        child = critter->child;
        for (y = 224, i = 0; child != NULL; child = child->child, y += 10, i++) {
            CritGetTgtPrintInfo(child, &targetAngle, &targetDistance, moveName);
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

/* Xbox CritGetTgtPrintInfo (0xE0 bytes); inlined into both CritterBossAI
 * debug-text sites. */
static inline void CritGetTgtPrintInfo(Critter *critter, f32 *angptr, f32 *distptr,
                                      char *mvstr)
{
    f32 dist;
    f32 ang;
    f32 rad;
    f32 dp;

    ang = -1.0f;
    dist = ang;
    if (critter->ntargets > 0) {
        dist = critter->targets[0].dist;
        if ((f64)dist >= 1e21) {
            dist = ang;
        }
        dp = critter->targets[0].dp;
        rad = acosf((f32)(
                        (f64)dp < -1.0
                            ? -1.0
                            : ((f64)dp > 1.0
                                   ? 1.0
                                   : (f64)dp)));
        ang = (f32)(0.31830988614222805 * (180.0 * (f64)rad));
    }
    if (critter->pattern >= 0) {
        sprintf(mvstr, "P%d", critter->pattern);
    } else {
        strcpy(mvstr, "MV");
    }
    *angptr = ang;
    *distptr = dist;
}


static inline f32 CritterDifficultyFromHealth(f32 range, f32 value) {
    f32 scale;
    f32 result;

    range = value / (1.0 + range);
    range = 1.0 - range;
    scale = 4.5f;
    result = range * scale + 0.5f;
    return result;
}

/* 0x800396A4 -- AI for etype 3, 7 and 8 (golem, gargoyle and general in
 * the shipped CRITTER wads); ProcessCritter calls CritterBossAI for etype 4. */
s32 CritterGolemAI(Critter *critter)
{
    s32 mt;
    CritterMove *move;
    CritterMove *nm;
    s32 anim32;

    CritterGetSingleTargetPlayer(critter);
    {
        f32 sp = CritterDifficultyFromHealth(critter->hdr->health * gCurLevel->ene_health, critter->health);
        critter->invdifficulty = 1.0 / sp;
        critter->difficulty = sp;
    }

    if (critter->state == 0) {
        if (critter->waypoint == NULL) {
            MaxPlayerDist(critter);
        }
        CritterActivate(critter);
    }

    move = &(critter->hdr->moves)[
                critter->move >= 0 ? critter->move : 0];
    mt = -1;
    critter->dmove = mt;
    critter->dpattern = mt;
    critter->dtgtpidx = mt;
    CritterLookForCriticalMove(critter);

    if (trig_cam_active != 0) {
        if (critter->dmove < 0) {
            CritterLookForReady(critter);
        }
    } else if (StopTime == 0) {
        if (critter->dmove < 0) {
            CritterLookForBlock(critter);
        }
        if (critter->dmove < 0) {
            CritterLookForAttack(critter);
        }
        if (critter->dmove < 0) {
            CritterLookForTranslate(critter);
        }
        if (critter->dmove < 0) {
            CritterLookForReady(critter);
        }
    }

    if (critter->dmove < 0) {
        critter->dmove = critter->move;
    }

    nm = &(critter->hdr->moves)[critter->dmove];
    if (StopTime == 0 || critter->move < 0 ||
        move->type == MOVE_DEATH || nm->type == MOVE_DEATH ||
        move->type == MOVE_START || nm->type == MOVE_START) {
        CritterAnimate(critter);
    }

    if (critter->move < 0) {
        critter->move = 0;
    }
    anim32 = (s32)critter->atree.animinfo.frame;
    move = &critter->hdr->moves[critter->move];
    switch (move->type) {
    case MOVE_DEATH:
        if (AnimDone(&critter->atree.animinfo)) {
            CritterDropItem(critter);
            CritterDelInst(critter);
            return 0;
        }
        {
            s32 dur = move->actionframe;
            if (dur > 0) {
                s32 elapsed = anim32 - dur;
                s32 total = critter->atree.animinfo.numframes - dur;
                if (elapsed > 0 && total > 0) {
                    MBTreeSetAlpha(critter->root, 255 - elapsed * 255 / total, 1);
                }
            }
        }
        break;
    }

    if (move->type == MOVE_DEATH || StopTime == 0) {
        CritterDoTransition(critter, move);
        CritterDoActions(critter, move, anim32);
        if (!CritterTranslate(critter, move)) {
            CritterRotate(critter, move);
        }
        CritterLookAtPlayer(critter, (s32 *)move);
    }

    if (1.0 != EnemyShrink) {
        if (critter->mbnode != NULL) {
            MBTreeSetScale(critter->mbnode, EnemyShrink, EnemyShrink, EnemyShrink);
        }
        if (critter->shadow != NULL) {
            MBTreeSetScale(critter->shadow, EnemyShrink, EnemyShrink, EnemyShrink);
        }
    } else {
        if (critter->mbnode != NULL) {
            MBTreeClearFlags(critter->mbnode, 8, 0);
        }
        if (critter->shadow != NULL) {
            MBTreeClearFlags(critter->shadow, 8, 0);
        }
    }
    return 1;
}


/* 0x800395C8 -- clear dmgtaken/dmgtype/dmgtime 3 s after the last damage or
 * during a roar or hit-reaction move, and each playerDamage pair 15 s after
 * its time. */
void CritterUpdateCounters(Critter *critter)
{
    s32 i;
    s32 moveType;
    f64 zero;
    f64 timeout;
    f32 clear;
    f32 current;

    moveType = critter->hdr->moves[critter->move].type;
    if ((((f64)critter->dmgtime > 0.0) &&
         ((f64)(Time - critter->dmgtime) > 3.0)) ||
        moveType == MOVE_ROAR ||
        (moveType >= MOVE_HITREACT && moveType < MOVE_ATTACKS)) {
        critter->dmgtaken = 0.0f;
        critter->dmgtype = 0;
        critter->dmgtime = 0.0f;
    }

    zero = 0.0;
    timeout = 15.0;
    clear = 0.0f;
    for (i = 0; i < 4; i++) {
        current = critter->playerDamage[i].receivedTime;
        if ((f64)current > zero &&
            (f64)(Time - current) > timeout) {
            critter->playerDamage[i].received = clear;
            critter->playerDamage[i].receivedTime = clear;
        }
        current = critter->playerDamage[i].dealtTime;
        if ((f64)current > zero &&
            (f64)(Time - current) > timeout) {
            critter->playerDamage[i].dealt = clear;
            critter->playerDamage[i].dealtTime = clear;
        }
    }
}


/* 0x8003946C -- add dmgdir x scale to kbvel (scale 20 when dead, else 10 for
 * dmgtype 0x10140, 7.5 for 0x20, 5 for 0x10; 5 less for etype 3; never for
 * etype 4), limit kbvel to length 40, and clear dmgdir. */
void CritterDoKnockback(Critter *critter)
{
    s16 type;
    f32 scale;
    f32 lengthSquared;

    scale = 0.0f;
    type = critter->hdr->desc->etype;
    if (type == 4) {
        return;
    }

    if ((f64)critter->health <= 0.0) {
        scale = 20.0f;
    } else if ((critter->dmgtype & 0x10140) != 0) {
        scale = 10.0f;
    } else if ((critter->dmgtype & 0x20) != 0) {
        scale = 7.5f;
    } else if ((critter->dmgtype & 0x10) != 0) {
        scale = 5.0f;
    }

    if (type == 3) {
        scale = (f32)((f64)scale - 5.0);
    }
    if ((f64)scale > 0.0) {
        critter->kbvel[0] += critter->dmgdir[0] * scale;
        critter->kbvel[1] += critter->dmgdir[1] * scale;
        critter->kbvel[2] += critter->dmgdir[2] * scale;

        lengthSquared =
            critter->kbvel[0] * critter->kbvel[0] +
            critter->kbvel[1] * critter->kbvel[1] +
            critter->kbvel[2] * critter->kbvel[2];
        if ((f64)lengthSquared > 1600.0) {
            NormalVector(critter->kbvel);
            critter->kbvel[0] =
                (f32)(40.0 * (f64)critter->kbvel[0]);
            critter->kbvel[1] =
                (f32)(40.0 * (f64)critter->kbvel[1]);
            critter->kbvel[2] =
                (f32)(40.0 * (f64)critter->kbvel[2]);
        }

        critter->dmgdir[0] = 0.0f;
        critter->dmgdir[1] = 0.0f;
        critter->dmgdir[2] = 0.0f;
    }
}


s32 ProcessCritter(Critter *critter)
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

    if (critter->parent != NULL) {
        return 0;
    }
    alive = 0;
    for (child = critter->child; child != NULL; child = child->child) {
        if (child->health > 0.0f) {
            alive++;
        }
    }
    critter->activekids = (s8)alive;

    GetWorldMat(critter->mbnode, &critter->mtx[0][0], NULL);
    critter->attn_pos[0] = critter->worldpos[0];
    critter->attn_pos[1] = critter->worldpos[1] + critter->hdr->y_attn;
    critter->attn_pos[2] = critter->worldpos[2];
    MulVec4Mat3(critter->hdr->coll, critter->coll_pos, &critter->mtx[0][0]);
    critter->coll_pos[0] = critter->worldpos[0] + critter->coll_pos[0];
    critter->coll_pos[1] = critter->worldpos[1] + critter->coll_pos[1];
    critter->coll_pos[2] = critter->worldpos[2] + critter->coll_pos[2];

    CritterUpdateColnodes(critter);
    CritterDoKnockback(critter);
    CritterUpdateCounters(critter);
    if (critter->meteridx >= 0) {
        HealthMeterUpdate(critter->meteridx, critter->health);
    }
    if (critter->geometer_bar != NULL) {
        scale = critter->health /
                (critter->hdr->health *
                 gCurLevel->ene_health);
        if ((f64)critter->health <= 0.0) {
            AtreeDelete(&critter->geometer);
            critter->geometer_bar = NULL;
        } else {
            MBTreeSetScale(critter->geometer_bar, scale, 1.0f, 1.0f);
        }
    }

    {
        Critter *current = critter->child;
        while (current != NULL) {
            CopyMat4(&critter->mtx[0][0], &current->mtx[0][0]);
            current->attn_pos[0] = critter->attn_pos[0];
            current->attn_pos[1] = critter->attn_pos[1];
            current->attn_pos[2] = critter->attn_pos[2];
            current->coll_pos[0] = critter->coll_pos[0];
            current->coll_pos[1] = critter->coll_pos[1];
            current->coll_pos[2] = critter->coll_pos[2];
            if (current->movenode != NULL) {
                GetWorldMat(current->movenode, current->worldMoveMatrix, NULL);
                current->worldpos[0] = current->moveOrigin[0];
                current->worldpos[1] = current->moveOrigin[1];
                current->worldpos[2] = current->moveOrigin[2];
            } else {
                CopyMat4(&critter->mtx[0][0], current->worldMoveMatrix);
            }
            CritterUpdateColnodes(current);
            CritterUpdateCounters(current);
            if (current->meteridx >= 0) {
                HealthMeterUpdate(current->meteridx, current->health);
            }
            if (current->geometer_bar != NULL) {
                scale = current->health /
                        (current->hdr->health *
                         gCurLevel->ene_health);
                if ((f64)current->health <= 0.0) {
                    AtreeDelete(&current->geometer);
                    current->geometer_bar = NULL;
                } else {
                    MBTreeSetScale(current->geometer_bar, scale, 1.0f, 1.0f);
                }
            }
            current = current->child;
        }
    }

    if (critter->state == 3) {
        allDead = 1;
        for (child = critter->child; child != NULL; child = child->child) {
            if (allDead > 0 &&
                (childHealth = child->health) <= 0.0f) {
                allDead++;
            } else {
                allDead = 0;
            }
        }
        if (allDead > 1) {
            critter->health = -1.0f;
        }
        if (critter->health <= 0.0f) {
            CritterKill(critter);
        }
    }

    type = critter->hdr->desc->etype;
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
    if (!CritterGolemAI(critter)) {
        return 0;
    }
    goto ai_done;

golem_ai_7:
    if (!CritterGolemAI(critter)) {
        return 0;
    }
    goto ai_done;

boss_ai:
    if (!CritterBossAI(critter)) {
        return 0;
    }
    goto ai_done;

animate_ai:
    CritterAnimate(critter);
    if (FloorCollide(critter->worldpos, 0, 0, 2, 5.0f,
                     4.0f, -1000.0f) != NULL) {
        collided = 1;
    } else {
        collided = 0;
    }
    if (collided) {
        critter->worldpos[1] =
            gFloorCollisionResult.mtx[3][1] +
            critter->hdr->y_offset;
        if (critter->shadow != NULL) {
            CopyMat3((f32 *)gFloorCollisionResult.mtx, (f32 *)critter->shadow);
            critter->shadow->mat[3][0] = critter->worldpos[0];
            critter->shadow->mat[3][1] = critter->worldpos[1];
            critter->shadow->mat[3][2] = critter->worldpos[2];
            critter->shadow->mat[3][1] =
                (f32)(0.1 +
                      (f64)gFloorCollisionResult.mtx[3][1]);
        }
    }

ai_done:

    move = critter->hdr->moves;
    move += critter->move;
    if ((move->flags & 8) != 0) {
        if ((critter->root->flags & 0x40) == 0) {
            MBTreeSetFlags(critter->root, 0x40, 1);
        }
    } else if ((critter->root->flags & 0x40) != 0) {
        MBTreeClearFlags(critter->root, 0x40, 1);
    }
    CritterUpdateSkinfx(critter);
    skinChild = critter->child;
    while (skinChild != NULL) {
        CritterUpdateSkinfx(skinChild);
        skinChild = skinChild->child;
    }
    if (critter->hdr->desc->didcount !=
        CritterCounter) {
        if (critter->hdr->desc->atreelist != NULL) {
            DoTexMods(critter->hdr->desc->atreelist);
        }
        critter->hdr->desc->didcount =
            CritterCounter;
    }
    CopyMat4(&critter->mtx[0][0], (f32 *)critter->mbnode);
    UnparentMatrix((f32 *)critter->mbnode, critter->mbnode->parent);

    critter->attn_pos[0] = critter->worldpos[0];
    critter->attn_pos[1] = critter->worldpos[1] + critter->hdr->y_attn;
    critter->attn_pos[2] = critter->worldpos[2];
    MulVec4Mat3(critter->hdr->coll, critter->coll_pos,
                &critter->mtx[0][0]);
    critter->coll_pos[0] = critter->worldpos[0] + critter->coll_pos[0];
    critter->coll_pos[1] = critter->worldpos[1] + critter->coll_pos[1];
    critter->coll_pos[2] = critter->worldpos[2] + critter->coll_pos[2];
    return 1;
}


/* 0x80038D18 -- once per frame: bump CritterCounter, reset the per-player
 * target counts, then ProcessCritter every used slot and sum the results. */
s32 ProcessCritterList(void)
{
    s32 i;
    s32 total;

    total = 0;
    CritterCounter++;
    CritterInitPlayerData();

    for (i = 0; i < NumCritterInsts; i++) {
        if (CritterInsts[i].hdr != NULL) {
            total += ProcessCritter(&CritterInsts[i]);
        }
    }
    return total;
}


static inline void CritterAwardExpCopy(s32 pidx, f32 exp) {
    s32 i;
    s32 end;
    Player *p;

    i = pidx;
    if (pidx >= 0) {
        end = pidx + 1;
    } else {
        i = 0;
        end = 4;
    }
    for (p = (Player *)&gPlayers[i]; i < end; i++, p++) {
        if (p->state == 1) {
            AddExp(i, (s32)exp, 0);
        }
    }
}

static inline void CritterColnodeUpdateMovesCopy(Critter *critter, void *node) {
    s32 i;
    s32 j;

    for (i = 0; i < critter->atree.nanodes; i++) {
        if (critter->atree.firstanode[i].obj == node) {
            critter->atree.firstanode[i].type = 0;
            critter->atree.firstanode[i].obj = 0;
            for (j = 0; j < critter->hdr->nmoves; j++) {
                if (i == critter->hdr->moves[j].nodeidx) {
                    critter->hdr->moves[j].nodeidx = -1;
                }
            }
        }
    }
}

static inline s32 FindDamagedPartObject(Critter *obj, CritterHitNode *e) {
    char buf[40];
    s32 s = obj->hdr->desc->model;

    sprintf(buf, "%sD%s", obj->hdr->desc->prefix, e->colnode->node);
    return MBOX_ReallyFindObject(buf, s, s, 1);
}

static inline void CritterKillCopy(Critter *critter) {
    Critter *p;

    if (critter->state != 1) {
        critter->state = 1;
        CritterAwardExp(-1, 0.2 * critter->hdr->base_exp);
        if (critter->parent == NULL) {
            for (p = critter->child; p != NULL; p = p->child) {
                p->health = 1.0f;
            }
        }
        switch (critter->hdr->desc->etype) {
        case 4:
            if (critter->parent == NULL) {
                BossDying();
            }
            break;
        }
    }
}

s32 CritterDamage(Critter *critter, f32 amt, s32 pidx, u32 type, f32 *hitpos, f32 *damagedir, s32 audio) {
    s32 etype;
    CritterHitNode *e;
    f32 amount;
    s32 n;
    CritterMove *item;
    Critter *c;
    Critter *q;

    if (critter->hdr == NULL) {
        return -1;
    }
    if (critter->state < 2) {
        return -1;
    }
    item = &critter->hdr->moves[critter->move];
    if (item->type == 0x23) {
        type &= ~0x130;
        amt *= 0.25;
        if (item->fxframe >= 1000) {
            if (!(critter->didfx & 1) && item->movefx >= 0) {
                critter->didfx |= 1;
                CritterDoSfx((Critter *)(critter), item->movefx, 0, 1, -1);
            }
        }
    }
    ModifyDamage(&amt, &type, critter->hdr->resist, critter->hdr->armor);
    etype = critter->hdr->desc->etype;
    if (Options.no_damage == 3 && pidx >= 0) {
        amt = 10000.0f;
    }
    if (etype != 4 && EnemyShrink < 1.0) {
        amt *= 2.0;
    }
    critter->dmgtaken += amt;
    if (etype == 4 && (gBossRuneState < 1 || gBossRuneState > 4)) {
        amt *= crit_player_damage_mul[CritterNActivePlayers];
    }
    if (pidx >= 0) {
        f32 frac;
        f32 max;

        max = critter->hdr->health * gCurLevel->ene_health;
        amount = (amt < 0.0f) ? 0.0f : ((amt > critter->health) ? critter->health : amt);
        frac = amount / (1.0 + max);
        if (frac > 1.0) {
            frac = 1.0f;
        }
        n = frac * critter->hdr->base_exp;
        if (etype == 4) {
            n *= CritterNActivePlayers;
        }
        CritterAwardExpCopy(pidx, n);
        critter->playerDamage[pidx].dealt += amount;
        critter->playerDamage[pidx].dealtTime = Time;
        if (type & 0x800000) {
            do_heal_players(amount, &gPlayers[pidx], (f32 (*)[4])critter->mtx[0]);
        }
        if (etype != 4) {
            if (gCurLevel->plevel > 0.0f) {
                f32 scale = 1.0f;
                f32 level = gPlayers[pidx].level;

                if (gPlayers[pidx].level < gCurLevel->plevel) {
                    scale = 1.0 - 0.02 * (gCurLevel->plevel - level);
                }
                if (scale < 0.1) {
                    scale = 0.1f;
                }
                amt *= scale;
            }
        }
    }
    if (!(type & 0x100320) && critter->hitnodeidx >= 0) {
        e = &critter->colnodes[critter->hitnodeidx];
        if (e->damage >= e->maxdamage) {
            amt = 0.0f;
        } else {
            amt *= e->colnode->damagemul;
            if (e->damage + amt > e->maxdamage) {
                amt = e->maxdamage - e->damage;
                if (e->colnode->flags & 2) {
                    s32 id;

                    if (e->colnode->destroyidx >= 0) {
                        CritterDoDamageFX((Critter *)(critter), e->colnode->destroyidx, 0, e->position);
                    }
                    id = FindDamagedPartObject(critter, e);
                    if (e->mbnode != NULL) {
                        if (id >= 0) {
                            MBSetObject((mbnode *)e->mbnode, id);
                        }
                        CritterColnodeUpdateMovesCopy(critter, e->mbnode);
                        if ((e->colnode->flags & 4) && ((mbnode *)e->mbnode)->child != NULL) {
                            CritterRemoveColnodeSub((Critter *)(critter), ((mbnode *)e->mbnode)->child, 2);
                        }
                    }
                    if (e->dmgdbgnode != NULL) {
                        MBRemoveNode(e->dmgdbgnode, 1);
                        e->dmgdbgnode = NULL;
                    }
                }
            }
            e->damage += amt;
        }
    }
    if (amt <= 0.0) {
        return 0;
    }
    critter->dmgtype |= type;
    if (damagedir != NULL) {
        critter->dmgdir[0] = damagedir[0] + critter->dmgdir[0];
        critter->dmgdir[1] = damagedir[1] + critter->dmgdir[1];
        critter->dmgdir[2] = damagedir[2] + critter->dmgdir[2];
    }
    critter->dmgtime = Time;
    if (hitpos == NULL) {
        hitpos = critter->attn_pos;
    }
    critter->health -= amt;
    if (critter->health <= 0.0) {
        CritterKillCopy(critter);
        if (pidx >= 0) {
            gPlayers[pidx].save.stats[gPlayers[pidx].character].enemies_killed++;
        }
        return 1;
    }
    if (critter->parent != NULL) {
        critter->parent->health -= amt;
        c = (Critter *)critter->parent;
        if (c->health <= 0.0) {
            CritterKillCopy(c);
            return 1;
        }
    }
    if (critter->nkids > 0) {
        f32 count;

        c = critter->child;
        count = 0.0f;
        for (q = c; q != NULL; q = q->child) {
            if (q->state >= 2) {
                count += 1.0;
            }
        }
        if (count > 0.0) {
            f32 share = 0.5 * (amt / count);

            for (; c != NULL; c = c->child) {
                if (c->state >= 2) {
                    c->health -= share;
                    if (c->health <= 0.0) {
                        CritterKillCopy(c);
                    }
                }
            }
        }
    }
    if (!(type & 0x01000000)) {
        CritterPackedType *def = critter->hdr;

        if (!(type & 0xF)) {
            if (audio == 2 && def->hit2fxidx >= 0) {
                CritterDoSfx((Critter *)(critter), def->hit2fxidx, hitpos, 0, -1);
            } else {
                CritterDoSfx((Critter *)(critter), def->hit1fxidx, hitpos, 0, -1);
            }
        } else {
            AddEnemyHitCol(hitpos, critter->mtx[0], type, 0, etype, def->hht);
        }
        if (type & 0x100320) {
            critter->flashwhite = 2;
        } else if (critter->hitnodeidx >= 0) {
            critter->colnodes[critter->hitnodeidx].flashwhite = 2;
        }
    }
    if (critter->waypoint != NULL) {
        critter->waypoint = NULL;
    }
    return 0;
}


/* 0x800380F0 -- distance along a line to the critter's best-scoring live
 * node, else to its body; 2e21 when nothing qualifies. */
f32 CritterLineRootColSub(Critter *c, f32 *origin, f32 *forward,
                          f32 dotThresh, f32 limit, f32 *out)
{
    f32 delta[3];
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


Critter *CritterLineCollide(f32 *origin, f32 *forward, f32 dotThresh, f32 limit, f32 *out, f32 *score) {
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
                u8 *q = (u8 *)&CritterInsts[i];

                p = (Critter *)q;
                if (((Critter *)q)->state >= 2 && p->parent == NULL) {
                    break;
                }
            }
            if (i >= n) {
                break;
            }
        }
        d = CritterLineRootColSub((Critter *)(p), origin, forward, dotThresh, limit, pos);
        if (d < best) {
            best = d;
            x = pos[0];
            y = pos[1];
            found = p;
            z = pos[2];
        }
    }
    if (out != NULL) {
        if (best >= 2e+21) {
            if (out != NULL) {
                out[0] = forward[0];
                out[1] = forward[1];
                out[2] = forward[2];
            }
        } else {
            out[0] = x;
            out[1] = y;
            out[2] = z;
        }
    }
    if (score != NULL) {
        *score = best;
    }
    return found;
}


/* 0x80037ED0 -- give `id` an expired slot of fxhitidx[4], else the one that
 * expires first; it expires `add` from now. */
void CritterSetFxHitTime(f32 dtime, Critter *critter, s32 fxid)
{
    s32 i;
    s32 oldest;
    f32 oldest_time;
    s32 offset;

    oldest = -1;
    oldest_time = -1.0f;
    if ((f64)dtime <= 0.0) {
        return;
    }

    for (i = 0, offset = 0; i < 4; i++, offset += sizeof(f32)) {
        /* Time is read through a volatile cast in the test: a plain
         * read there changes the code (the store below needs none). */
        if ((*(volatile f32 *)&Time) > critter->fxhittime[i]) {
            critter->fxhitidx[i] = fxid;
            critter->fxhittime[i] = Time + dtime;
            return;
        }
        if ((f64)oldest_time < 0.0 ||
            critter->fxhittime[i] < oldest_time) {
            oldest_time = critter->fxhittime[i];
            oldest = i;
        }
    }
    if (oldest < 0) {
        return;
    }
    critter->fxhitidx[oldest] = fxid;
    critter->fxhittime[oldest] = Time + dtime;
}

/* 0x80037E80 -- 1 if `id` holds an unexpired fxhitidx slot. */
s32 CritterNoHitSub(Critter *critter, s32 fxid)
{
    s32 i;

    for (i = 0; i < 4; i++) {
        if (critter->fxhitidx[i] == fxid) {
            /* Time is read through a volatile cast here: a plain read changes the code */
            if ((*(volatile f32 *)&Time) < critter->fxhittime[i]) {
                return 1;
            }
        }
    }
    return 0;
}

/* 0x80037D44 -- 1 if `id` holds an unexpired fxhitidx slot in this critter,
 * its parent (for a child) or any of its children (for a root). */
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

/* 0x80037D34 -- begin a collision scan, excluding skip.  The callers
 * (sfx.c, pmotion.c, enemy.c) pass a position and radius that GC never reads. */
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip)
{
    crit_skipcol = skip;
    crit_colidx = 0;
}


/* 0x80037C08 -- find the first live node whose xz distance from `origin` is
 * within radius + its own radius and, if dotThreshold > -1, whose xz
 * direction dotted with `forward` reaches dotThreshold; set hitnodeidx
 * (-1 if none) and return whether one was found.  `delta` receives the
 * direction. */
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


/* Xbox CritterExpRootColSub (0x68 bytes): whether the critter's body lies
 * within `radius` of `origin` in xz and inside the `dot` cone; `contact`
 * gets the xz direction.  Inlined into CritterExpCollide. */
static inline s32 CritterExpRootColSub(Critter *critter, f32 *pos, f32 *zuv,
                                       f32 *dmgdir, f32 rad, f32 mindp)
{
    f32 distance;
    f32 bodyRadius;
    s32 collided;

    dmgdir[0] = critter->coll_pos[0] - pos[0];
    dmgdir[1] = critter->coll_pos[1] - pos[1];
    dmgdir[2] = critter->coll_pos[2] - pos[2];
    distance = NormalVector2D(dmgdir);
    bodyRadius = rad + critter->hdr->rad;
    if (distance > bodyRadius) {
        collided = 0;
    } else if (mindp > -1.0 &&
               dmgdir[0] * zuv[0] + dmgdir[2] * zuv[2] < mindp) {
        collided = 0;
    } else {
        collided = 1;
    }
    return collided;
}

/* 0x80037A10 -- continue the CritterCollideStart scan over every used pool
 * slot (roots and children): return the next critter, other than the skipped
 * one and families holding `timedId`, whose live nodes (hdr->flags 2) or body
 * lie within `radius` of `origin` in xz and inside the `dot` cone. */
Critter *CritterExpCollide(f32 *origin, f32 *forward, f32 *contact, f32 radius,
                           f32 dot, f32 unused3, s32 timedId) /* unused3: sfx.c passes its fade time */
{
    Critter *c;
    f32 delta[4];
    u8 unused[4];
    s32 result;

    result = 0;
    if (contact == NULL) {
        contact = delta;
    }
    while (crit_colidx < NumCritterInsts) {
        c = &CritterInsts[crit_colidx++];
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

            collided = CritterExpRootColSub(c, origin, forward, contact,
                                            radius, dot);
            result = collided;
        }
        if (result) {
            return c;
        }
    }
    return NULL;
}


/* 0x800378C8 -- find the first live node (mode 2: COLNODE_MOVECOL nodes
 * only) that passes a coarse test against `destination` and whose cylinder
 * the segment origin..destination hits (LineCylinderCollide); set hitnodeidx
 * (-1 if none) and return whether one was hit. */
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


/* 0x80037734 -- test each live COLNODE_MOVECOL node, moved by offsetVec,
 * against the cylinder at lineStart; return 1 + the first (`first` != 0) or
 * the nearest hit node's index, 0 if none, with its contact point. */
s32 CritterMoveNodeColSub(Critter *c, f32 radius, f32 height,
                          f32 *offsetVec, f32 *lineStart, f32 *contact,
                          s32 first)
{
    f32 nodePosition[3];
    u8 positionPad[16];
    f32 hit[4];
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
    /* `node` is a byte cursor advanced onto the node's position and then
     * passed to LineCylinderCollide: that gives `lfsu f3,60(r4)` (+0x80)
     * with r4 reused as the argument.  Typing it (node = &c->colnodes[i])
     * fails the build. */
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


/* 0x800374FC -- continue the CritterCollideStart scan: return the next
 * critter whose nodes or body the segment origin..destination hits. */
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
    s32 result;

    dz = destination[2] - origin[2];
    dx = destination[0] - origin[0];
    dy = destination[1] - origin[1];
    horizontalSquared = dx * dx + dz * dz;
    verticalSquared = dy * dy;
    result = 0;
    while (crit_colidx < NumCritterInsts) {
        c = &CritterInsts[crit_colidx++];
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
            f32 d[2];
            f32 verticalRadius;
            f32 horizontalRadius;
            s32 collided;

            horizontalRadius = radius + c->hdr->rad;
            d[1] = c->coll_pos[2] - destination[2];
            verticalRadius = radius + c->hdr->hht;
            d[0] = c->coll_pos[0] - destination[0];
            if (d[0] * d[0] + d[1] * d[1] >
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


/* 0x800372A0 -- score `target` (lower is better) from its xz distance and
 * facing (CritterCalcTargetScore).  With criteria, return ~1e21 instead when
 * difficulty, distance, height difference or arc rule it out.  Fills
 * `record` if given. */
f32 CritterCalcTarget(Critter *c, CritterTargetCriteria *moveTarget, f32 *target,
                      CritterTargetInfo *record)
{
    f32 forward[3];
    f32 delta[4];
    f32 distance;
    f32 vertical;
    f32 dot;
    f32 score;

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
        score = CritterCalcTargetScore(distance, dot);
    } else {
        forward[0] = c->mtx[2][0];
        forward[1] = 0.0f;
        forward[2] = c->mtx[2][2];
        SlowNormalVector(forward);
        dot = delta[0] * forward[0] + delta[2] * forward[2];
        score = CritterCalcTargetScore(distance, dot);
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


/* 0x800371BC -- insert a target into targets[4], kept sorted by testdist. */
void CritterInsertTarget(Critter *critter, CritterTargetInfo *tgt)
{
    s32 count;
    s32 insert;
    s32 shift;
    f32 distance;

    count = critter->ntargets;
    insert = 0;
    distance = tgt->testdist;

    while (insert < count) {
        if (distance < critter->targets[insert].testdist) {
            for (shift = count; shift > insert; shift--) {
                if (shift < 4) {
                    critter->targets[shift] = critter->targets[shift - 1];
                }
            }
            break;
        }
        insert++;
    }

    if (critter->ntargets < 4) {
        critter->ntargets++;
    }
    if (insert < 4) {
        critter->targets[insert] = *tgt;
    }
}


/* 0x80036FBC -- collect the eligible players into targets[], sorted by
 * score x anger, and count them in CritterPlayerNTargets. */
void CritterGetTargetPlayers(Critter *critter)
{
    f32 targetpos[4];
    CritterTargetInfo record;
    Player *player;
    s32 i;
    f32 score;
    f32 thr;

    critter->ntargets = 0;
    if (critter->health <= 0.0f) {
        return;
    }
    player = gPlayers;
    for (i = 0; i < 4; i++, player++) {
        if (player->state != 1) {
            continue;
        }
        if ((player->flags & 4) && critter->state != 0) {
            if (critter->hdr->desc->etype != 4) {
                continue;
            }
        }
        targetpos[0] = player->effectpos[0];
        targetpos[1] = player->effectpos[1];
        targetpos[2] = player->effectpos[2];
        score = CritterCalcTarget(critter, &critter->hdr->vis, targetpos,
                                  &record);
        if (critter->waypoint != NULL) {
            thr = critter->visrad;
            if (thr > 0.0 && score > thr) {
                continue;
            }
        }
        if (Time < player->fxhittime) {
            record.testdist *= 1000.0;
        }
        if (score < 1.0e21) {
            record.pidx = i;
            record.invanger = CritterPlayerAnger(critter, i);
            record.testdist = record.testdist * record.invanger;
            CritterInsertTarget(critter, &record);
        }
    }
    for (i = 0; i < critter->ntargets; i++) {
        s32 index = critter->targets[i].pidx;
        if (index >= 0) {
            CritterPlayerNTargets[index] += 1.0f;
        }
    }
}


void CritterResolveMultipleTargets(Critter *critter) {
    s32 i;
    CritterTargetInfo *ent;
    s32 id;
    s32 lim;
    s32 j;
    s32 bestIdx;
    Critter *q;
    f32 bestVal;
    Critter *best;

    if (critter->activekids > 0 && critter->pattern < 0) {
        for (i = 0; i < critter->ntargets; i++) {
            ent = &critter->targets[i];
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
                for (q = critter->child; q != NULL; q = q->child) {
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


/* 0x80036C70 -- set targets[0] to the lowest-scoring player in state 1
 * without flag 4 (score x1000 while the player's hit time runs; with a
 * waypoint, players scoring beyond visrad are skipped).  A found target drops
 * the waypoint and counts in CritterPlayerNTargets. */
void CritterGetSingleTargetPlayer(Critter *critter)
{
    f32 targetpos[3];
    CritterTargetInfo candidate;
    Player *player;
    s32 i;
    f32 score;

    critter->ntargets = 0;
    if (critter->health <= 0.0f) {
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
        score = CritterCalcTarget(critter, &critter->hdr->vis,
                                  targetpos,
                                  &candidate);
        if (critter->waypoint != NULL && critter->visrad > 0.0 && score > critter->visrad) {
            continue;
        }
        if (Time < player->fxhittime) {
            score *= 1000.0;
        }
        if (critter->ntargets == 0 ||
            score < critter->targets[0].testdist) {
            critter->ntargets = 1;
            candidate.testdist = score;
            candidate.pidx = i;
            candidate.invanger = 1.0f;
            critter->targets[0] = candidate;
        }
    }
    if (critter->ntargets != 0) {
        critter->waypoint = NULL;
        CritterPlayerNTargets[critter->targets[0].pidx] += 1.0f;
    }
}


/* 0x80036B5C -- score one entry in the critter's target list against the
 * optional move targeting constraints. */
f32 CritterReCalcTarget(Critter *critter, CritterTargetCriteria *vis, s32 tgtidx)
{
    CritterTargetInfo *entry;
    f32 forward[3];
    f32 dot;
    f32 range;

    entry = &critter->targets[tgtidx];
    if (vis != NULL) {
        if (critter->difficulty < vis->dif_min) {
            return 1.2e21f;
        }
        if (vis->dif_max > vis->dif_min &&
            critter->difficulty >= vis->dif_max) {
            return 1.2e21f;
        }
    }

    range = entry->dist;
    if (vis != NULL) {
        if (range < vis->min) {
            return 1.01e21f;
        }
        if (vis->max > 0.0 && range > vis->max) {
            return 1.02e21f;
        }
        YawVec3(critter->mtx[2], forward, -vis->ang);
        forward[1] = 0.0f;
        SlowNormalVector(forward);
        dot = entry->dpos[0] * forward[0] + entry->dpos[2] * forward[2];
        if (dot < vis->arc) {
            return 1.1e21f;
        }
    }
    range = range * entry->invanger;
    return range;
}


s32 CritterGetTargetSub(Critter *c, CritterTargetCriteria *criteria, s32 fallback) {
    f32 best;
    f32 d;
    s32 i;
    s32 result;

    result = -1;
    best = 2e+21f;
    if (criteria != NULL) {
        d = criteria->maxrad;
        if (d > 0.0 && c->moverad > d) {
            return -1;
        }
    }
    for (i = 0; i < c->ntargets; i++) {
        d = CritterReCalcTarget(c, criteria, i);
        if (result < 0 || d < best) {
            result = i;
            best = d;
        }
    }
    if (fallback == 0 && best >= 1e+21) {
        result = -1;
    }
    if (result >= 0) {
        result = c->targets[result].pidx;
    } else if (fallback != 0 && c->parent != NULL) {
        result = CritterGetTargetSub(c->parent, criteria, fallback);
    }
    return result;
}


/* 0x80036958 -- target position: the best target player (targets[0]), else
 * the current waypoint (advancing past reached ones).  0 if neither. */
s32 CritterGetTarget(Critter *c, f32 *out)
{
    f32 d[4];
    LOOKOUT *waypoint;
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
        f32 x;
        f32 distance;

        d[0] = (x = waypoint->worldmat[3][0]) - c->worldpos[0];
        d[1] = waypoint->worldmat[3][1] -
             c->worldpos[1];
        d[2] = waypoint->worldmat[3][2] -
             c->worldpos[2];
        distance = d[0] * d[0] + d[1] * d[1];
        distance = d[2] * d[2] + distance;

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


/* 0x800368DC -- add `amount` to playerDamage[slot].received of the critter
 * with this id, and stamp receivedTime. */
void CritterDamagedPlayer(s32 pidx, s32 id, f32 amount)
{
    s32 i;
    Critter *c;

    for (i = 0; i < NumCritterInsts; i++) {
        c = &CritterInsts[i];
        if (c->hdr != NULL && id == c->id) {
            break;
        }
    }
    if (i >= NumCritterInsts) {
        return;
    }
    CritterInsts[i].playerDamage[pidx].received += amount;
    CritterInsts[i].playerDamage[pidx].receivedTime = Time;
}


s32 CritterDamagePlayer(s32 *pp, Critter *critter, CritterDamageDef *damage, s32 dtype, f32 *damagedir, f32 hittime, s32 dohitfx) {
    s32 flags = (s32)damage->dmgtype | dtype;
    s32 idx = *pp;
    f32 vol = damage->amount * gCurLevel->ene_damage;
    s32 hit;
    Player *p;

    if (dohitfx != 0 && damage->hitfxidx >= 0) {
        CritterDoSfx(critter, damage->hitfxidx, (f32 *)(pp + 0x11), 0, -1);
        flags |= 0x01000000;
    }
    if (critter->hdr->desc->etype != 4 && EnemyShrink < 1.0) {
        vol *= 0.5;
    }
    hit = damage_player(idx, vol, 1, flags, damagedir);
    p = &((Player *)gPlayers)[idx];
    p->bossdamage = 0.0f;
    p->fxhittime = 0.25 + Time;
    critter->playerDamage[idx].received += vol;
    critter->playerDamage[idx].receivedTime = Time;
    return hit;
}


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

/* 0x80036424 -- test the point at damage->offset from the move node against
 * each damageable player's cylinder grown by damage->radius.  If `enabled`,
 * players outside their hit time are damaged, pushed along the node's motion
 * plus the direction away from the critter.  Returns the hit player nearest
 * coll_pos, or -1.  (The local `radius` holds the damage amount.) */
s32 CritterNodePlayerCollide(Critter *critter, struct CritterDamageDef *damage,
                              s32 hurt)
{
    u8 *dmg = (u8 *)damage;
    u8 framePad[16];
    f32 start[3];
    u8 startGap[16];
    f32 transformed[4];
    f32 deltaFromNode[4];
    f32 deltaFromCritter[4];
    f32 playerPos[4];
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

    radius = (f32)(hurt != 0
                       ? (f64)(((CritterDamageDef *)dmg)->amount *
                               gCurLevel->ene_damage)
                       : 0.0);
    expansion = ((CritterDamageDef *)dmg)->radius;
    bestDistance = 2.0e21f;
    bestPlayer = -1;
    MulVecMat3(((CritterDamageDef *)dmg)->offset, transformed,
               critter->worldMoveMatrix);
    nodeX = critter->prevpos[0] + transformed[0];
    nodeY = critter->prevpos[1] + transformed[1];
    nodeZ = critter->prevpos[2] + transformed[2];
    start[0] = critter->moveOrigin[0] + transformed[0];
    start[1] = critter->moveOrigin[1] + transformed[1];
    start[2] = critter->moveOrigin[2] + transformed[2];

    for (i = 0; i < 4; i++) {
        player = &gPlayers[i];
        if (player->state != 1 || player_can_be_damaged(player) == 0) {
            continue;
        }
        if (radius > 0.0 && Time < player->fxhittime) {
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
        deltaFromCritter[0] = playerPos[0] - critter->coll_pos[0];
        deltaFromCritter[1] =
            playerPos[1] - critter->coll_pos[1];
        deltaFromCritter[2] = playerPos[2] - critter->coll_pos[2];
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
            CritterDamagePlayerInlineNode(player, critter, dmg, 0, transformed, 1,
                                          1.0, 0.5, 0.0f,
                                          0.25, &playerDamage);
        }
    }
    return bestPlayer;
}


/* 0x80036138 -- damage the players the fire segment hits: from the move
 * node + offset, along its forward axis turned by angle/pitch, damage->radius
 * long; a player must be outside its hit time, minrad..radius away in xz,
 * hit by the segment (its cylinder grown by hitrad) and not behind an item. */
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage)
{
    u8 *dmg = (u8 *)damage;
    /* float[4] though only xyz is used: [3] fails the build. */
    f32 start[4];
    f32 end[4];
    f32 delta[4];
    f32 transformed[4];
    f32 playerPos[4];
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
        if (player->state != 1 || Time < player->fxhittime) {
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
        if (ItemLineCollide(start, playerPos, playerPos, 1, halfForCollision) >= 0) {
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

/* Xbox CritterReleasePlayer (0xA7 bytes): release the grabbed player and
 * throw it forward.  Auto-inlined into CritterDoDamage (GRAB, phase 2); the
 * out-of-line body pools -0.1f early (the .sdata2 order needs it) and mwld
 * strips it. */
static void CritterReleasePlayer(Critter *critter, CritterDamageDef *damage, f32 *dir, s32 held)
{
    Player *pp;
    u32 flags;

    pp = &gPlayers[held];
    PlayerUnsetGrabbed(pp);
    dir[0] = critter->mbnode->mat[2][0];
    dir[1] = critter->mbnode->mat[2][1];
    dir[2] = critter->mbnode->mat[2][2];
    dir[1] = -0.1f;
    NormalVector(dir);
    flags = DMG_THROWN | DMG_BLOWNAWAY | DMG_KNOCKBACK;
    dir[0] = dir[0] * damage->speed_min;
    dir[1] = dir[1] * damage->speed_min;
    dir[2] = dir[2] * damage->speed_min;
    CritterDamagePlayer((s32 *)pp, critter, damage, flags, dir, 0.5f, 0);
    critter->grabpidx = -1;
}

/* Xbox CritterSetDifficulty (0x4A bytes): difficulty = 0.5 + 4.5 x (1 -
 * health / (1 + max health)), and its reciprocal.  Called (and inlined) only
 * by CritterBossAI; CritterGolemAI has its own copy (CritterDifficultyFromHealth). */
static void CritterSetDifficulty(Critter *critter)
{
    f32 ratio;
    f32 speed;
    f32 rateBase;
    f32 rateScale;

    rateBase = 0.5f;
    rateScale = 4.5f;
    ratio = critter->health /
            (1.0 + critter->hdr->health *
                       gCurLevel->ene_health);
    speed = 1.0 - ratio;
    speed = rateBase + speed * rateScale;
    critter->invdifficulty = 1.0 / speed;
    critter->difficulty = speed;
}


#define WRAP_ANGLE(a) ((a) > 3.141592654 ? (a) - 6.283185308 : ((a) <= -3.141592654 ? 6.283185308 + (a) : (a)))

void NodeLookAtPos(void *node, f32 *pos, f32 *pyaw, f32 *ppitch, f32 maxyaw, f32 inityaw, f32 maxpitch, f32 initpitch) {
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

    if (pos != NULL) {
        GetWorldMat(node, m, 0);
        GetYawPitch(&m[8], &yaw0, &pitch0);
        v[0] = pos[0] - m[12];
        v[1] = pos[1] - m[13];
        v[2] = pos[2] - m[14];
        GetYawPitch(v, &tyaw, &tpitch);
        tyaw -= yaw0;
        tpitch -= pitch0;
        tyaw += inityaw;
        tpitch += initpitch;
    } else {
        tpitch = tyaw = 0.0f;
    }

    dyaw = tyaw - *pyaw;
    dyaw = WRAP_ANGLE(dyaw);
    lim = 1.570796327 * SPF;
    if (dyaw > lim) dyaw = lim;
    if (dyaw < -lim) dyaw = -lim;
    tyaw = *pyaw + dyaw;
    *pyaw = tyaw;

    dpitch = tpitch - *ppitch;
    dpitch = WRAP_ANGLE(dpitch);
    lim = 1.570796327 * SPF;
    if (dpitch > lim) dpitch = lim;
    if (dpitch < -lim) dpitch = -lim;
    tpitch = *ppitch + dpitch;
    *ppitch = tpitch;

    ExtractPYR(node, rot);
    dyaw = tyaw - rot[1];
    dyaw = WRAP_ANGLE(dyaw);
    if (dyaw > maxyaw) dyaw = maxyaw;
    if (dyaw < -maxyaw) dyaw = -maxyaw;
    rot[1] += dyaw;
    dpitch = tpitch - rot[0];
    dpitch = WRAP_ANGLE(dpitch);
    if (dpitch > maxpitch) dpitch = maxpitch;
    if (dpitch < -maxpitch) dpitch = -maxpitch;
    rot[0] += dpitch;
    CreatePYRMatrix(node, rot);
}

void CritterLookAtPlayer(Critter *critter, s32 *move) {
    f32 pos[3];
    CritterPackedType *data;
    f32 *p;
    s32 t;
    Player *e;
    s32 flag = 0;

    data = (CritterPackedType *)((u8 *)critter->hdr);
    if (move != NULL && (move[0] == 0x10 || move[0] == 0)) {
        return;
    }
    if (move != NULL && (move[0] == 0x11 || (move[1] & 1))) {
        flag = 1;
    }
    if (critter->freezetime > 0) {
        flag = 1;
    }
    t = critter->blindtime;
    if (t > 0) {
        flag = 1;
        critter->blindtime = t - (s32)vb_elapsed;
    }
    if (flag == 0 && critter->tgtpidx >= 0) {
        e = (Player *)((u8 *)&gPlayers[critter->tgtpidx]);
        p = pos;
        pos[0] = e->col_pos[0];
        pos[1] = e->col_pos[1];
        pos[2] = e->col_pos[2];
    } else {
        p = NULL;
    }
    if (critter->headnode != NULL) {
        NodeLookAtPos(critter->headnode, p, &critter->headyaw, &critter->headpitch,
                    data->maxheadyaw, 0.0f, data->maxheadpitch, data->initheadpitch);
    }
    if (critter->eyenode != NULL) {
        NodeLookAtPos(critter->eyenode, p, &critter->eyeyaw, &critter->eyepitch,
                    data->maxeyeyaw, 0.0f, data->maxeyepitch, data->initeyepitch);
    }
}

/* 0x80035BC8 -- player < 0: (SafeRockIdx + i + 1) % SafeRockNum for the
 * first inactive rock i; else the inactive rock nearest the player. */
s32 SafeRockNearestTarget(s32 pidx)
{
    f32 matrix[16];
    u8 unused[28];
    f32 pos[3];
    f32 distance;
    f32 best;
    s32 i;
    s32 bestIndex;
    void *node;

    bestIndex = -1;
    best = 1e21f;
    if (pidx < 0) {
        s32 sum;
        for (i = 0; i < SafeRockNum; i++) {
            /* SafeRockIdx is read through a volatile cast here: a plain read changes the code */
            sum = *(volatile s32 *)&SafeRockIdx + i;
            sum++;
            bestIndex = sum % SafeRockNum;
            if (SafeRockActive(SafeRockItemIdx[i]) == 0) {
                return bestIndex;
            }
        }
        return -1;
    }
    pos[0] = gPlayers[pidx].pos[0];
    pos[2] = gPlayers[pidx].pos[2];
    for (i = 0; i < SafeRockNum; i++) {
        if (SafeRockActive(SafeRockItemIdx[i]) != 0) {
            continue;
        }
        node = ItemGetNode(SafeRockItemIdx[i]);
        if (node == NULL) {
            continue;
        }
        GetWorldMat(node, matrix, NULL);
        distance = fqdist(matrix[12] - pos[0], matrix[14] - pos[2]);
        if (distance < best) {
            bestIndex = i;
            best = distance;
        }
    }
    return bestIndex;
}


/* 0x800359F0 -- damage enemies within the descriptor's reach of its offset
 * from the move node. */
s32 CritterNodeEnemyCollide(Critter *critter, void *damage)
{
    u8 unusedHigh[4];
    CritterDamageDef *dmg = (CritterDamageDef *)damage;
    f32 pos[4];
    f32 base[4];
    f32 out[4];
    f32 delta[4];
    f32 radius;
    f32 f26v;
    s32 count;
    s32 idx;
    Enemy *e;

    radius = dmg->amount * gCurLevel->ene_damage;
    f26v = dmg->radius;
    count = 0;
    MulVecMat3(dmg->offset, out, critter->worldMoveMatrix);
    base[0] = critter->prevpos[0] + out[0];
    base[1] = critter->prevpos[1] + out[1];
    base[2] = critter->prevpos[2] + out[2];
    pos[0] = critter->moveOrigin[0] + out[0];
    pos[1] = critter->moveOrigin[1] + out[1];
    pos[2] = critter->moveOrigin[2] + out[2];
    StartEnemyGrid(pos, f26v);
    while ((idx = NextGridEnemy()) >= 0) {
        s32 state;
        e = &enemies[idx];
        state = e->state;
        if (state != 1 && state != 6 && (state != 8 || StopTime == 0)) {
            continue;
        }
        if (e->type == 31) {
            continue;
        }
        if (radius > 0.0 && Time < e->fxhittime[0]) {
            continue;
        }
        if (LineCylinderCollide(e->objgrp.coll_pos, e->rad + f26v,
                                e->hht + f26v, pos, pos, out, 0)) {
            delta[0] = pos[0] - base[0];
            delta[1] = pos[1] - base[1];
            delta[2] = pos[2] - base[2];
            delta[0] = (f32)(2.0 * delta[0]);
            delta[1] = (f32)(2.0 * delta[1]);
            delta[2] = (f32)(2.0 * delta[2]);
            damage_enemy(e, radius, -1, 0, out, delta, 1);
            count++;
        }
    }
    return count;
}


void CritterWorldDamage(Critter *critter, void *wobj, f32 *epos, f32 *colpos) {
    f32 dir[3];
    s32 type;
    f32 scale;
    u32 flags;

    type = 0;
    scale = 0.0f;
    flags = WorldObjGetAllFlags(wobj);
    if (!(flags & 0xF0000)) {
        return;
    }
    if ((flags & 0x02000000) && !(flags & 0x08000000)) {
        return;
    }
    dir[0] = epos[0] - colpos[0];
    dir[1] = 0.0f;
    dir[2] = epos[2] - colpos[2];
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
        CritterDamage((Critter *)critter, scale, -1, type, colpos, dir, 1);
    }
}


s32 CritterCollideWorld(Critter *critter, f32 *dpos, s32 hit) {
    f32 probe[3];
    f32 direction[3];
    FloorCollisionResult floorResult;
    f32 contact[3];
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
    WorldObj *wallSurface;
    WorldObj *surface;

    minRise = (f32)(-16.0 * (f64)SPF);
    cpos = critter->coll_pos;
    from = NULL;
    wallRadius = critter->hdr->rad;
    radius = critter->hdr->hht;
    wallSurface = NULL;
    if ((critter->hdr->flags & 0x100) != 0) {
        for (i = 0; i < critter->hdr->ncolnodes; i++) {
            CritterHitNode *hitNode = &critter->colnodes[i];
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
            probe[0] = from[0] + dpos[0];
            probe[1] = from[1] + dpos[1];
            probe[2] = from[2] + dpos[2];
            wallSurface = EnemyWallCollide(hitNode->colnode->rad, from, probe, contact);
            if (wallSurface != NULL) {
                break;
            }
        }
    } else {
        probe[0] = cpos[0] + dpos[0];
        probe[1] = cpos[1] + dpos[1];
        probe[2] = cpos[2] + dpos[2];
        from = cpos;
        wallSurface = EnemyWallCollide(wallRadius, from, probe, contact);
    }

    if (wallSurface != NULL) {
        CritterWorldDamage((Critter *)critter, wallSurface, cpos, contact);
        if (((u32)wallSurface->flags & 0x38) != 0) {
            result = 0;
        } else if (SlideAlongWall(from, dpos, contact, (f32 *)((u8 *)&wall_col + 0x10), wallRadius) < 0) {
            dpos[0] = dpos[2] = 0.0f;
            result = 2;
        } else {
            result = 0;
        }
    } else {
        result = 0;
    }

    direction[0] = dpos[0];
    direction[1] = dpos[1];
    direction[2] = dpos[2];
    length = NormalVector(direction);
    reach = wallRadius + length;
    probe[0] = cpos[0] + direction[0] * reach;
    probe[1] = cpos[1] + direction[1] * reach;
    probe[2] = cpos[2] + direction[2] * reach;
    reachLimit = (f32)(2.0 * (f64)reach);
    bottom = -(f64)radius - 3.0;
    if ((surface = FloorCollide(probe, &floorResult, 0, 2, 1.0f, radius, bottom)) != NULL) {
        grounded = 1;
        CritterWorldDamage((Critter *)critter, surface, cpos, floorResult.mtx[3]);
        baseY = critter->worldpos[1] - critter->hdr->y_offset;
        critter->floorpos[0] = floorResult.mtx[3][0];
        critter->floorpos[1] = floorResult.mtx[3][1];
        critter->floorpos[2] = floorResult.mtx[3][2];
        floorY = floorResult.mtx[3][1];
        difference = floorY - baseY;
        if (difference < 0.0f) {
            difference = -difference;
        }
        if (difference > reachLimit) {
            grounded = 0;
        } else if ((f64)length > 0.0 && (f64)difference > 0.1 * (f64)length) {
            probe[0] = cpos[0] + dpos[0];
            probe[1] = cpos[1] + dpos[1];
            probe[2] = cpos[2] + dpos[2];
            surface = FloorCollide(probe, &floorResult, 0, 2, 1.0f, radius, bottom);
            if (surface == NULL) {
                grounded = 0;
            } else {
                critter->floorpos[0] = floorResult.mtx[3][0];
                critter->floorpos[1] = floorResult.mtx[3][1];
                critter->floorpos[2] = floorResult.mtx[3][2];
                floorY = floorResult.mtx[3][1];
            }
        }
        if (grounded == 0) {
            surface = FloorCollide(cpos, &floorResult, 0, 2, 1.0f, radius, bottom);
            if (surface == NULL) {
                floorY = baseY;
            } else {
                floorY = floorResult.mtx[3][1];
                critter->floorpos[0] = floorResult.mtx[3][0];
                critter->floorpos[1] = floorResult.mtx[3][1];
                critter->floorpos[2] = floorResult.mtx[3][2];
            }
        }
        difference = floorY - baseY;
        if (difference < minRise) {
            difference = minRise;
        }
        dpos[1] += difference;
    } else {
        grounded = 0;
    }
    if (grounded == 0) {
        result |= 0x10;
        dpos[0] = dpos[2] = 0.0f;
    }
    critter->hitwall = result;
    if (surface != NULL) {
        if (surface->nodeptr != NULL && ((u32)surface->flags & 0x1000) != 0) {
            MBNodeSetParent(critter->mbnode, surface->nodeptr);
        } else {
            MBNodeSetParent(critter->mbnode, EnemyRootNode);
        }
        if (critter->shadow != NULL) {
            CopyMat3(&floorResult.mtx[0][0], (f32 *)critter->shadow);
            critter->shadow->mat[3][0] = critter->worldpos[0];
            critter->shadow->mat[3][1] = critter->worldpos[1];
            critter->shadow->mat[3][2] = critter->worldpos[2];
            critter->shadow->mat[3][1] = (f32)(0.1 + (f64)floorResult.mtx[3][1]);
        }
    }
    return result;
}


s32 CritterCollidePlayers(Critter *critter, f32 *dpos, s32 hit) {
    s32 found;
    Player *p;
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
    f32 colp[3];

    self = critter->coll_pos;
    r = critter->hdr->rad;
    h = critter->hdr->hht;
    pos[0] = self[0] + dpos[0];
    found = 0;
    count = 0;
    pos[1] = self[1] + dpos[1];
    pos[2] = self[2] + dpos[2];
    for (i = 0; i < 4; i++) {
        p = (Player *)((u8 *)&gPlayers[i]);
        if ((p->state == 1 || p->state == 4) && !(p->hud_flags & 0x20)) {
            rad = r + p->col_radius;
            h2 = h + p->col_height;
            if (critter->hdr->flags & 0x100) {
                found = CritterMoveNodeColSub(critter, p->col_radius, p->col_height, dpos, p->effectpos, colp, 0);
                if (found != 0) {
                    q = (u8 *)critter + found * sizeof(CritterHitNode); /* found is the node number + 1 */
                    diff[0] = p->effectpos[0] - ((Critter *)q)->colnodes[-1].position[0];
                    diff[1] = p->effectpos[1] - ((Critter *)q)->colnodes[-1].position[1];
                    diff[2] = p->effectpos[2] - ((Critter *)q)->colnodes[-1].position[2];
                }
            } else {
                found = LineCylinderCollide(p->effectpos, rad, h2, self, pos, colp, 1);
                if (found != 0) {
                    diff[0] = p->effectpos[0] - pos[0];
                    diff[1] = p->effectpos[1] - pos[1];
                    diff[2] = p->effectpos[2] - pos[2];
                }
            }
            if (found != 0) {
                count++;
                d = rad - NormalVector(diff);
                s = d < 1.0 ? 1.0 : (d > 3.0 ? 3.0 : d);
                diff[0] *= s;
                diff[1] *= s;
                diff[2] *= s;
                p->vel[0] += 2.0 * diff[0];
                p->vel[1] += 2.0 * diff[1];
                p->vel[2] += 2.0 * diff[2];
            }
        }
    }
    if (found != 0) {
        dpos[2] = 0.0f;
        dpos[0] = 0.0f;
    }
    return count;
}

/* 0x80034F60 -- for each grid item CritterColItem accepts, test the critter's
 * body (hdr->flags 0x100: its COLNODE_MOVECOL nodes) moved by `delta`
 * (ItemCollSub).  On contact the x/z of delta are zeroed, except for items
 * of type 2, and type 3 items (given for etype 3/7) that DamageItem
 * (hdr->fight x ene_damage) does not damage.  Always returns 0. */
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits)
{
    u8 unusedHigh[8];
    f32 center[4];
    f32 out[3];
    s32 j;
    CritterHitNode *node;
    f32 nodeRadius;
    CritterColDescriptor *desc;
    f32 result;
    f32 radius;
    f32 height;
    f32 damage;
    s32 index;
    f32 *cposCopy;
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
    StartItemGrid(center, radius);
    while ((index = NextGridItem()) >= 0) {
        item = &Items[index];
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
                nodeRadius = desc->rad;
                result = ItemCollSub(
                    item, npos,
                    center, out, nodeRadius, nodeRadius);
                if (result >= 0.0) {
                    break;
                }
            }
        } else {
            center[0] = cpos[0] + delta[0];
            center[1] = cpos[1] + delta[1];
            center[2] = cpos[2] + delta[2];
            cposCopy = cpos;
            result = ItemCollSub(item, cposCopy, center, out, radius, height);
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


s32 CritterCollideEnemies(Critter *critter, f32 *dpos, s32 hit) {
    f32 unused[3];
    f32 colp[4];
    f32 pos[4];
    f32 bestHit[3];
    f32 unused3[1];
    f32 bestDist;
    f32 radius;
    f32 height;
    f32 d;
    f32 r;
    f32 h;
    s32 idx;
    Enemy *e;
    s32 ret;
    s32 best;
    f32 *apos;
    CritterPackedType *info;

    apos = critter->coll_pos;
    radius = critter->hdr->rad;
    height = critter->hdr->hht;
    bestDist = 0.0f;
    pos[0] = apos[0] + dpos[0];
    best = -1;
    pos[1] = apos[1] + dpos[1];
    pos[2] = apos[2] + dpos[2];
    StartEnemyGrid(pos, radius);
    while ((idx = NextGridEnemy()) >= 0) {
        e = (Enemy *)((u8 *)&enemies[idx]);
        if ((s32)e->state != 1 && (s32)e->state != 6) {
            if ((s32)e->state != 8 || StopTime == 0) {
                continue;
            }
        }
        if ((s32)e->type == 0x1F) {
            continue;
        }
        r = radius + e->rad;
        h = height + e->hht;
        if (critter->hdr->flags & 0x100) {
            ret = CritterMoveNodeColSub((Critter *)(critter), r, h, dpos, e->objgrp.coll_pos, colp, 1);
        } else {
            colp[0] = e->objgrp.coll_pos[0] - pos[0];
            colp[1] = e->objgrp.coll_pos[1] - pos[1];
            colp[2] = e->objgrp.coll_pos[2] - pos[2];
            if (colp[0] * colp[0] + colp[2] * colp[2] > r * r) {
                continue;
            }
            ret = LineCylinderCollide(e->objgrp.coll_pos, r, h, apos, pos, colp, 1);
        }
        if (ret == 0) {
            continue;
        }
        d = fqdist(colp[0] - pos[0], colp[2] - pos[2]);
        if (best < 0 || d < bestDist) {
            bestDist = d;
            best = idx;
            bestHit[0] = colp[0];
            bestHit[1] = colp[1];
            bestHit[2] = colp[2];
        }
    }
    if (best >= 0) {
        info = (CritterPackedType *)((u8 *)critter->hdr);
        if (info->desc->etype == 3 &&
            enemies[best].hht <= 2.0) {
            damage_enemy(&enemies[best], info->fight * gCurLevel->ene_damage, -1, 0, bestHit, NULL, 1);
            return 0;
        }
        dpos[2] = 0.0f;
        dpos[0] = 0.0f;
        return 1;
    }
    return 0;
}

