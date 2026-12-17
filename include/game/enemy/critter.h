#ifndef GAME_ENEMY_CRITTER_H
#define GAME_ENEMY_CRITTER_H

#include "types.h"
#include "game/atree.h"
#include "game/skinfx.h"
#include "game/mbnode.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Critters: the large scripted multi-part creatures, separate from the Enemy
 * record.  ProcessCritter runs CritterGolemAI for descriptor etype 3, 7 and 8
 * (golem, gargoyle, general in the disc's CRITTER wads) and CritterBossAI for
 * etype 4 (the bosses).  These records match Xbox
 * CRITTER structs (research/xbox_symbols/misc.h, graphics.h) in size and
 * field offsets, and take their field names from them:
 *   Critter               crit_inst          0xAE0
 *   CritterHeader         crit_type          0x140
 *   CritterMove           crit_move          0x90
 *   CritterDescriptor     crit_desc          0x30
 *   CritterTargetCriteria crit_vis           0x20
 *   CritterTargetInfo     crit_target        0x24
 *   CritterHitNode        crit_colnode_inst  0x5C
 * GC addresses (config/GUNE5D/symbols.txt): CritterInsts 0x80241204 (16 *
 * 0xAE0), CritterETypes 0x8024C004 ([9][6], indexed [etype][subtype]),
 * CritterNewID 0x80343BE8 (.sdata u16), MaxCritInsts 0x8034462C,
 * NumCritterInsts 0x8034466C.
 */

struct Critter;
struct mbnode;   /* include/game/mbnode.h */
struct LOOKOUT; /* include/game/world/items.h (Xbox struct LOOKOUT) */
struct Item;       /* include/game/world/items.h; Xbox struct item */
struct CritterColDescriptor;  /* one 0x50-byte NODE record of a CRITTER wad
                               * (Xbox crit_colnode); defined in critter.c,
                               * the only TU that dereferences it */
struct CritterHeader;

/* CRITTER enumerations, verbatim from the Xbox PDB (misc.h: enum CRIT_STATE,
 * MOVETYPE, COLNODE_FLAG, INTERRUPT). */
typedef enum CritterState {
    CRIT_INIT   = 0,
    CRIT_DYING  = 1,
    CRIT_IDLE   = 2,
    CRIT_ACTIVE = 3
} CritterState;

/* CritterMove.type / CritterFindMoveType's `type` argument.  CritterInitMoves
 * sets CritterHeader.flags 0x10000 when a move's type is in '0'..'9'
 * (MOVE_STEPFIRST..MOVE_STEPLAST); MOVE_ATTACKS is the bound the attack tests
 * compare against. */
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

/* CritterTargetCriteria (Xbox crit_vis, 0x20): target-selection limits, in
 * CritterMove (+0x60), CritterPattern (+0x30) and CritterHeader (+0x80).
 * Read by CritterCalcTarget, CritterReCalcTarget and CritterGetTargetSub. */
typedef struct CritterTargetCriteria {
    f32 min;    /* 0x00 CritterCalcTarget: reject if closer          */
    f32 max;    /* 0x04 CritterCalcTarget: reject if farther (<=0 == no cap) */
    f32 ang;            /* 0x08 facing-cone yaw offset (YawVec3 -yaw)        */
    f32 arc;         /* 0x0C facing-alignment dot-product threshold       */
    f32 dif_min;   /* 0x10 reject if Critter.difficulty is lower         */
    f32 dif_max;   /* 0x14 reject if Critter.difficulty is >= (>0 == capped) */
    f32 maxrad;       /* 0x18 GetTargetSub: none if Critter.moverad exceeds (>0 == gated) */
    f32 maxdy;    /* 0x1C CritterCalcTarget: reject if |vertical delta| exceeds (>0) */
} CritterTargetCriteria;  /* size 0x20 */

/* CritterMove (Xbox crit_move, 0x90): one entry of a type's move table. */
typedef struct CritterMove {
    s32 type;             /* 0x00 enum CritterMoveType                         */
    u32 flags;            /* 0x04 flag bits (bit 3 tested in ProcessCritter)   */
    s32 priority;         /* 0x08 compared by CritterAnimInterrupt; CritterAnimate
                             * tests >= 0xF00                                  */
    s16 seqidx;           /* 0x0C sequence index of `anim` (CritterInitMoves)  */
    s16 nodeidx;          /* 0x0E atree node index of `colnode`                */
    char name[0x10];      /* 0x10 only read by CritterBossAI's debug text      */
    char anim[0x10];      /* 0x20 AtreeHeaderFindSeq name                      */
    char colnode[0x10];   /* 0x30 AtreeFindNodeIdx name                        */
    s32 actionframe;       /* 0x40 event 1 start frame (CritterGetDoAction)        */
    s32 actionframe2;      /* 0x44 event 2 start frame (<0 == none)             */
    s16 damageidx;    /* 0x48 file->damage[] index for event 1          */
    s16 damageidx2;    /* 0x4A file->damage[] index for event 2          */
    f32 delay;      /* 0x4C MOVE_SPRAY repeat period in frames         */
    s16 endframe;         /* 0x50 event 1 end frame                            */
    s16 endframe2;        /* 0x52 event 2 end frame                            */
    s16 nextidx;             /* 0x54 linked next move (<0 == none)               */
    s16 interrupt;        /* 0x56 enum CritterInterrupt                        */
    s16 movefx;              /* 0x58 file->sfx[] index played at fxframe          */
    s16 fxframe;         /* 0x5A                                              */
    s16 movefx2;             /* 0x5C file->sfx[] index played at fxframe2         */
    s16 fxframe2;        /* 0x5E                                              */
    CritterTargetCriteria vis; /* 0x60                                    */
    f32 interval;         /* 0x80 minimum time between uses (movetime[])      */
    f32 speed;    /* 0x84 CritterTranslate speed (x ene_speed, frame step) */
    f32 turn;         /* 0x88 CritterRotate turn rate                     */
    f32 holdtime;     /* 0x8C CritterAnimate: hold after the anim is done  */
} CritterMove;            /* size 0x90 */

/* CritterDescriptor (Xbox crit_desc, 0x30); _pad2C is crit_desc.dummy1. */
typedef struct CritterDescriptor {
    char name[0x10];    /* 0x00 model directory under monsters/ (GetCritterDesc) */
    char prefix[0x10];  /* 0x10 atree and part-name prefix                 */
    s16 etype;
    s16 model;
    s16 loaded;
    s16 didcount;
    void *atreelist;
    u8 _pad2C[4];
} CritterDescriptor;

/* CritterHeader (Xbox crit_type, 0x140): one TYPE record of a CRITTER wad;
 * _pad10C and _pad13C are crit_type.dummy1 and dummy2. */
typedef struct CritterHeader {
    char suffix[0x10];      /* 0x00 atree name is desc->prefix + suffix
                             * (CritterLoadFinish)                              */
    char rootnode[0x10];    /* 0x10 child root node name (CritterNewInst)       */
    char headnode[0x10];   /* 0x20 node name, resolved to headidx              */
    char eyenode[0x10];   /* 0x30 node name, resolved to eyeidx               */
    char noskinfxnode[0x10];   /* 0x40 node name, resolved to noskinfxidx          */
    s16 descidx;
    s16 subtype;
    s8 level;               /* 0x54                                              */
    s8 ai;                  /* 0x55                                              */
    s16 headidx;         /* 0x56 atree index of headnode (CritterLoadFinish) */
    s16 eyeidx;         /* 0x58 atree index of eyenode                     */
    s16 noskinfxidx;         /* 0x5A atree index of noskinfxnode                */
    u32 flags;         /* 0x5C 0x10000: has a step move (CritterInitMoves) */
    f32 maxheadyaw;       /* 0x60 0x60-0x74: CritterLookAtPlayer passes them  */
    f32 maxeyeyaw;        /* 0x64 to NodeLookAtPos as its limits and offsets */
    f32 maxheadpitch;       /* 0x68                                             */
    f32 maxeyepitch;        /* 0x6C                                             */
    f32 initheadpitch;         /* 0x70                                             */
    f32 initeyepitch;          /* 0x74                                             */
    f32 hht;                    /* 0x78 collision height (Critter*Collide*)        */
    f32 rad;                  /* 0x7C body collision radius (Critter*Collide*)   */
    CritterTargetCriteria vis;      /* 0x80 player-target limits (CritterGetTargetPlayers,
                                         * CritterGetSingleTargetPlayer) */
    f32 movecenter[3];        /* 0xA0 Critter.movecenter if y < 999 (CritterInitGeo) */
    f32 moverad;               /* 0xAC CritterTranslate: max distance from movecenter; <=0: no move */
    f32 y_offset;          /* 0xB0 height above the floor                       */
    f32 y_attn;             /* 0xB4 attn_pos[1] = worldpos[1] + y_attn              */
    f32 fight;             /* 0xB8 damage dealt (x gCurLevel->ene_damage)       */
    f32 armor;                     /* 0xBC ModifyDamage armor argument                 */
    f32 coll[3];             /* 0xC0 local offset of coll_pos (MulVec4Mat3)      */
    f32 maxyaw;                     /* 0xCC CritterRotate yaw limit                     */
    f32 keydest[3];                        /* 0xD0 read by boss.c                           */
    f32 coinarc;                             /* 0xDC only byte-swapped; no reader in src/game */
    u32 resist;                         /* 0xE0 ModifyDamage resist argument            */
    f32 health;                             /* 0xE4 x gCurLevel->ene_health = spawn health */
    f32 base_exp;                                /* 0xE8 base experience award, x hit ratio */
    f32 activedist;                             /* 0xEC CritterBossAI wakes when every target is nearer; <=0: always */
    f32 tgtdamage;                                       /* 0xF0 only byte-swapped; no reader in src/game */
    s16 hit1fxidx;          /* 0xF4 file->sfx[] index played when hit (CritterDamage) */
    s16 hit2fxidx;          /* 0xF6 the same, in place of hit1fxidx for mode 2 */
    s16 meternpieces;              /* 0xF8 HealthMeterStart argument 2               */
    s16 meterwidth;              /* 0xFA HealthMeterStart argument 3               */
    s16 meterbordl;              /* 0xFC HealthMeterStart argument 4               */
    s16 meterbordr;              /* 0xFE HealthMeterStart argument 5               */
    f32 meterdelta[3];  /* 0x100 GMETER root offset (CritterAddHealthMeter) */
    u8 _pad10C[4];
    s16 nmoves;          /* 0x110 move count                                 */
    s16 moveidx;          /* 0x112 first move in file->moves[]               */
    s16 npatterns;       /* 0x114 pattern count                              */
    s16 patternidx;       /* 0x116 first pattern in file->patterns[]         */
    s16 ncolnodes;           /* 0x118 collision-node count                       */
    s16 colnodeidx;            /* 0x11A first node in file->colnodes[]            */
    s16 childtype;         /* 0x11C first child type in file->crittypes[]
                              * (<0 == none; CritterNewInst's child walk) */
    s16 parenttype;        /* 0x11E parent type in file->crittypes[]; <0 == none */
    CritterDescriptor *desc;
    CritterMove *moves;      /* 0x124 set by CritterInitMoves                   */
    struct CritterPattern *patterns; /* 0x128 set by CritterInitMoves */
    struct CritterColDescriptor *colnodes; /* 0x12C set by CritterInitMoves */
    struct CritterFileHeader *header;
    struct CritterAddAnim *addanim; /* 0x134 this type's ADDA list, linked by
                              * CritterInitHeader                            */
    struct atreeheader *atreehdr;
    u8 _pad13C[4];
} CritterPackedType;

/* CritterTargetInfo (Xbox crit_target, 0x24): one entry of Critter.targets[]. */
typedef struct CritterTargetInfo {
    int pidx;                 /* 0x00 player index                            */
    f32 dp;                   /* 0x04 facing dot product                      */
    f32 dist;                 /* 0x08 horizontal distance                     */
    f32 testdist;             /* 0x0C CritterCalcTarget score x anger; sort key */
    f32 invanger;             /* 0x10                                         */
    f32 dpos[4];              /* 0x14 direction to the target (Xbox float[4]) */
} CritterTargetInfo;          /* size 0x24 */

/* CritterPlayerDamage (0x10): Critter.playerDamage[4]; Xbox crit_inst's
 * unnamed {received, received_time, dealt, dealt_time}. */
typedef struct CritterPlayerDamage {
    f32 received;             /* 0x00 damage the critter did to this player   */
    f32 receivedTime;         /* 0x04 timestamp of that damage                 */
    f32 dealt;                /* 0x08 damage this player did to the critter   */
    f32 dealtTime;            /* 0x0C timestamp of that damage                 */
} CritterPlayerDamage;        /* size 0x10 */

/* CritterHitNode (Xbox crit_colnode_inst, 0x5C): Critter.colnodes[16]; the
 * first hdr->ncolnodes are used.  No shipped type has more than 12
 * (CRITTER/GARM.WAD). */
typedef struct CritterHitNode {
    struct CritterColDescriptor *colnode;
                              /* 0x00 the type's NODE record (CritterInitColnodes) */
    void *mbnode;             /* 0x04 model node; NULL == none                  */
    void *flashnode;          /* 0x08 secondary node handle; walked via the
                                 * MBNode parent/child links in
                                 * CritterInitColnodes                          */
    f32 matrix[12];           /* 0x0C world matrix rows 0-2 (Xbox worldmat[4][4]) */
    f32 position[3];          /* 0x3C row 3: world position                    */
    u8 _pad48[4];             /* 0x48 row 3, w                                 */
    void *dmgdbgnode;              /* 0x4C debug DmgFxCircleAdd node                */
    s32 flashwhite;                /* 0x50 hit-flash countdown (2 on hit, -1 idle) */
    f32 maxdamage;          /* 0x54 colnode->maxdamage x spawn health        */
    f32 damage;           /* 0x58 damage taken; node is dead at maxdamage */
} CritterHitNode;             /* size 0x5C */

/* ==================================================================== *
 *  Critter - the active critter record (0xAE0 / 2784 bytes)            *
 * ==================================================================== */
typedef struct Critter {
    s16 index;                /* 0x000 pool slot index                        */
    s16 id;                   /* 0x002 unique id (from CritterNewID)          */
    struct CritterHeader *hdr;/* 0x004 loaded type template; NULL == free     */
    s32 state;                /* 0x008 enum CritterState                      */
    f32 mtx[3][4];            /* 0x00C objgrp.worldmat rows 0-2               */
    f32 worldpos[3];               /* 0x03C objgrp.worldmat[3]: world translation */
    u8  _res048[4];           /* 0x048 objgrp.worldmat[3][3]                  */
    f32 attn_pos[3];           /* 0x04C objgrp.attn_pos: worldpos + hdr->y_attn */
    u8  _res058[4];           /* 0x058 objgrp.attn_pos[3]                     */
    f32 coll_pos[3];               /* 0x05C objgrp.coll_pos: worldpos + hdr->coll   */
    u8  _res068[4];           /* 0x068 objgrp.coll_pos[3]                     */
    struct mbnode *mbnode;  /* 0x06C objgrp.node: the critter's model node  */
    u8  _res070[4];           /* 0x070 objgrp.flags                           */
    atree atree;              /* 0x074                                      */
    void *addaniminst;           /* 0x0BC CritterSubnode list (Xbox crit_animinst *) */
    struct mbnode *root;    /* 0x0C0 animation root node                    */
    struct mbnode *shadow;  /* 0x0C4                                        */
    struct mbnode *headnode;/* 0x0C8 atree node hdr->headidx             */
    struct mbnode *eyenode;/* 0x0CC atree node hdr->eyeidx              */
    struct mbnode *movenode;  /* 0x0D0                                        */
    struct mbnode *dmgdbgnode; /* 0x0D4                                        */
    u32  coldbgnode;          /* 0x0D8 Xbox mbnode *; GC only tests it before
                               * removing dmgdbgnode (CritterDelInst)        */
    struct mbnode *noskinfxnode;/* 0x0DC atree node hdr->noskinfxidx */
    struct skinfx skinfx;     /* 0x0E0 SetSkinFX/ProcessSkinFX state block    */
    f32 inityaw;              /* 0x0F8 spawn yaw                              */
    f32 curyaw;               /* 0x0FC current facing yaw (CritterRotate)     */
    f32 headyaw;              /* 0x100 NodeLookAtPos headnode yaw output      */
    f32 eyeyaw;               /* 0x104 NodeLookAtPos eyenode yaw output      */
    f32 headpitch;            /* 0x108 NodeLookAtPos headnode pitch output    */
    f32 eyepitch;             /* 0x10C NodeLookAtPos eyenode pitch output    */
    f32 difficulty;            /* 0x110 0.5..5.0, rises as health drops       */
    f32 invdifficulty;         /* 0x114 1.0 / difficulty                        */
    s16 move;              /* 0x118 current move index                     */
    s16 dmove;             /* 0x11A chosen next move (-1 == none)          */
    s16 pattern;               /* 0x11C current pattern (-1 == none)          */
    s16 dpattern;               /* 0x11E chosen next pattern                    */
    s16 patidx;               /* 0x120 step in the pattern's moveidx[8]      */
    s16 didtrans;             /* 0x122 CritterAnimate: nonzero when it switched moves */
    s16 tgtpidx;               /* 0x124 target player (-1 == none)            */
    s16 dtgtpidx;               /* 0x126 chosen next target player             */
    s16 grabpidx;               /* 0x128 grabbed player (-1 == none)           */
    s16 ntargets;          /* 0x12A used entries of targets[]              */
    CritterTargetInfo targets[4];      /* 0x12C sorted by CritterInsertTarget  */
    CritterPlayerDamage playerDamage[4]; /* 0x1BC per-player damage ledger    */
    f32 tgtpos[3];         /* 0x1FC target position                        */
    u8  _blk208[4];           /* 0x208 tgtpos[3] (Xbox float[4])            */
    s16 didaction;            /* 0x20C current move's events fired (1, 2)    */
    s16 didfx;         /* 0x20E current move's sfx played (1, 2)      */
    u8  _blk210[4];           /* 0x210 Xbox seqblockidx; no GC access found  */
    f32 holdtime;                 /* 0x214 game time the hold ends (CritterAnimate) */
    f32 movetime[0x40];      /* 0x218 game time each move was last used      */
    f32 patterntime[0x20];   /* 0x318 game time each pattern was last used   */
    f32 worldMoveMatrix[12];  /* 0x398 movenode matrix rows 0-2 (Xbox nodemat[4][4]) */
    f32 moveOrigin[3];        /* 0x3C8 row 3: movenode world position         */
    u8  _pad3D4[4];           /* 0x3D4 row 3, w                              */
    f32 initmat[4][4];        /* 0x3D8 spawn matrix                          */
    f32 initpos[3];   /* 0x418 spawn position (CritterInitGeo)       */
    u8  _blk424[4];           /* 0x424 initpos[3] (Xbox float[4])           */
    f32 prevpos[3];        /* 0x428 copy of moveOrigin (CritterDoTransition)  */
    u8  _blk434[4];           /* 0x434 prevpos[3] (Xbox float[4])           */
    f32 floorpos[3];      /* 0x438 last floor contact (CritterCollideWorld) */
    u8  _pad444[4];           /* 0x444 floorpos[3] (Xbox float[4])           */
    s32 hitwall;              /* 0x448 CritterCollideWorld's result          */
    s16 meteridx;            /* 0x44C HealthMeterStart handle (-1 == none)  */
    s8  nkids;             /* 0x44E spawned child count                    */
    s8  activekids;             /* 0x44F live child count                       */
    atree geometer;          /* 0x450 GMETER atree (CritterAddHealthMeter) */
    struct mbnode *geometer_bar; /* 0x498 its RED_FILLE node                  */
    f32 movecenter[3];       /* 0x49C CritterTranslate keeps a boss near it */
    u8  _res4A8[4];           /* 0x4A8 movecenter[3] (Xbox float[4])         */
    f32 moverad;               /* 0x4AC boss's distance from movecenter      */
    f32 health;               /* 0x4B0 current hp                             */
    f32 dmgtaken;         /* 0x4B4 recent damage (CritterUpdateCounters clears) */
    s32 dmgtype;         /* 0x4B8 damage flags OR-ed in by CritterDamage */
    f32 dmgdir[3];    /* 0x4BC summed hit directions (CritterDoKnockback) */
    u8  _res4C8[4];           /* 0x4C8 dmgdir[3] (Xbox float[4])             */
    f32 kbvel[3]; /* 0x4CC knockback velocity                     */
    u8  _res4D8[4];           /* 0x4D8 kbvel[3] (Xbox float[4])              */
    f32 dmgtime;          /* 0x4DC game time of the last damage           */
    s16 fxhitidx[4];            /* 0x4E0 timed hit ids (CritterSetFxHitTime)   */
    f32 fxhittime[4];              /* 0x4E8 game time each id expires              */
    CritterHitNode colnodes[16]; /* 0x4F8 first hdr->ncolnodes are used        */
    s16 hitnodeidx;               /* 0xAB8 colnode last hit (-1 == none)         */
    s16 killfxidx;               /* 0xABA effect handle (-1 == none)            */
    s16 flashwhite;               /* 0xABC hit-flash countdown (-1 idle)         */
    s16 addambient;               /* 0xABE ambient boost: 0xFF, -16 per frame    */
    s32 freezetex;               /* 0xAC0 MBTreeSetAltTex texture while frozen  */
    s16 freezetime;             /* 0xAC4 freeze ticks left; pauses CritterAnimate */
    s16 blindtime;               /* 0xAC6 blind ticks left (CritterLookAtPlayer) */
    f32 maxfballtime;               /* 0xAC8 >0: lifetime of its fireball effects  */
    struct Item *gotitem;     /* 0xACC item to drop; items.c's spawn path
                               * stores &Items[pickup] here                  */
    f32 visrad;               /* 0xAD0 items.c spawn: rad * ene_visrad; with a
                               * waypoint, players scoring above it are skipped
                               * (CritterGetTargetPlayers,
                               * CritterGetSingleTargetPlayer)                */
    struct LOOKOUT *waypoint; 
    struct Critter *child;     /* 0xAD8 next child: root -> child -> child ... */
    struct Critter *parent;   /* 0xADC parent critter (NULL if root)           */
} Critter;                    /* size 0xAE0 (2784) */

extern Critter CritterInsts[16];
extern struct CritterHeader *CritterETypes[9][6];
extern s32 MaxCritInsts;
extern s32 MaxCritMoves;
extern s32 MaxCritPatterns;
extern s32 MaxCritColnodes;
extern void *CritterMem[4];
extern s32 SafeRockItemIdx[16];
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

/* Left out: CritterAnimInsts, CritterHeader, CritterDoParticle,
 * CritterDoSfxSub, CritterInitSfx and CritterBGLoadFile are typed with
 * records critter.c defines for itself (CritterSubnode, CritterFileHeader,
 * CritterSfxRecord, its own MLFILE copy) and have no outside users. */
Critter *CritterExpCollide(f32 *origin, f32 *forward, f32 *contact, f32 radius,
                           f32 dot, f32 unused3, s32 timedId);

void CritterInit(void);

/* CritterLineRootColSub returns the distance along a line to one critter's
 * best-scoring live node (else its body; 2e21 if neither qualifies);
 * CritterLineCollide returns the nearest critter in state >= 2 (roots and
 * children). */
f32 CritterLineRootColSub(Critter *c, f32 *origin, f32 *forward,
                         f32 dotThresh, f32 limit, f32 *out);
Critter *CritterLineCollide(f32 *origin, f32 *forward, f32 dotThresh,
                           f32 limit, f32 *out, f32 *score);
s32 CritterCollideItems(Critter *c, f32 *delta, s32 hits);
void CritterWorldDamage(Critter *critter, void *wobj, f32 *epos, f32 *colpos);
s32 CritterNodeEnemyCollide(Critter *critter, void *damage);
void CritterFirePlayerCollide(Critter *c, struct CritterDamageDef *damage);
s32 CritterNodePlayerCollide(Critter *critter, struct CritterDamageDef *damage,
                             s32 hurt);
void CritterAwardExp(int who, f32 amount);
void CritterDamagedPlayer(s32 pidx, s32 id, f32 amount);
void CritterGetSingleTargetPlayer(Critter *critter);
void CritterResolveMultipleTargets(Critter *critter);
void CritterGetTargetPlayers(Critter *critter);
void CritterInsertTarget(Critter *critter, CritterTargetInfo *tgt);
void *CritterMoveNodeCol(f32 radius, f32 height, f32 *origin,
                         f32 *destination, f32 *contact, s32 ignore,
                         s32 mode);
void CritterCollideStart(f32 *pt, f32 rad, Critter *skip);
void CritterSetFxHitTime(f32 dtime, Critter *critter, s32 fxid);
void CritterDoKnockback(Critter *critter);
void CritterUpdateCounters(Critter *critter);
s32 CritterGolemAI(Critter *critter);
void CritterProcessSafeRocks(void);
void CritterDropItem(Critter *critter);
void CritterRotate(Critter *critter, CritterMove *move);
void CritterDoActions(Critter *critter, CritterMove *move, s32 frame);
void CritterGetNextMove(Critter *critter);
void CritterLookForTranslate(Critter *c);
void CritterLookForAttack(Critter *c);
void CritterLookForBlock(Critter *critter);
void CritterChildCriticalMove(Critter *critter);
void CritterLookForCriticalMove(Critter *c);
void CritterMoveDone(Critter *critter, s32 dmoveidx);
void CritterDoDamage(Critter *critter, s32 dmgidx, s32 action, s32 dofx);
s32 CritterDoDamageFX(Critter *critter, s32 dmgidx, s32 parent, f32 *loc);
Critter *CritterNewInst(s32 etype, s32 subtype, f32 (*initmat)[4]);
void CritterAddHealthMeter(Critter *c);
void CritterInitInst(Critter *critter, struct CritterHeader *crittype);
Critter *CritterEmptyInst(void);
void CritterDelInst(Critter *critter);
void CritterUpdateSkinfx(Critter *critter);
void CritterRemoveColnodeSub(Critter *critter, mbnode *node, s32 subtree);
void CritterInitColnodes(Critter *critter);
void CritterAddAnimInsts(Critter *critter, f32 *initmat);
s32 CritterLoadDone(s32 blocksize);
s32 CritterLoadStartNext(void);
void CritterLoadAllTypes(s32 load);
struct CritterHeader *CritterTypeLoaded(s32 etype, s32 subtype);
void CritterAllocType(void *header, void *crittype, s32 load);
void CritterLoadFinish(CritterPackedType *crittype);
void CritterInitAllMoves(void);
void CritterInitMoves(CritterPackedType *crittype);
void CritterInitHeader(void *header, void *mem);
s32 SafeRockNearestTarget(s32 pidx);
s32 CritterGetTarget(Critter *c, f32 *out);
s32 CritterGetTargetSub(Critter *c, CritterTargetCriteria *criteria, s32 fallback);
f32 CritterReCalcTarget(Critter *critter, CritterTargetCriteria *vis, s32 tgtidx);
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
s32 CritterNoHitSub(Critter *critter, s32 fxid);
s32 ProcessCritterList(void);
s32 CritterBossAI(Critter *critter);
s32 CritterTranslate(Critter *critter, CritterMove *move);
u32 CritterGetDoAction(Critter *critter, CritterMove *move, s32 frame);
s32 CritterAnimInterrupt(CritterMove *curmove, CritterMove *dmove);
s32 CritterFindMoveType(Critter *critter, s32 movetype, s32 force);
s32 CritterDoSfx(Critter *critter, s32 fxidx, f32 *fxpos, s32 parent, s32 psfxidx);
s32 CritterLoadFile(const char *dir, const char *fname);
void CritterInitGeo(Critter *critter, f32 (*initmat)[4], s32 subtype);
void NodeLookAtPos(void *node, f32 *pos, f32 *pyaw, f32 *ppitch, f32 maxyaw,
                   f32 inityaw, f32 maxpitch, f32 initpitch);
void CritterAnimate(struct Critter *critter);
void CritterDoTransition(struct Critter *critter, struct CritterMove *move);
s32 ProcessCritter(Critter *critter);
s32 CritterDamage(Critter *critter, f32 amt, s32 pidx, u32 type, f32 *hitpos, f32 *damagedir, s32 audio);
s32 CritterDamagePlayer(s32 *pp, struct Critter *critter, struct CritterDamageDef *damage, s32 dtype, f32 *damagedir, f32 hittime, s32 dohitfx);
void CritterLookAtPlayer(struct Critter *critter, s32 *move);
s32 CritterCollideWorld(Critter *critter, f32 *dpos, s32 hit);
s32 CritterCollidePlayers(struct Critter *critter, f32 *dpos, s32 hit);
s32 CritterCollideEnemies(struct Critter *critter, f32 *dpos, s32 hit);

#ifdef __cplusplus
}
#endif

#endif /* GAME_ENEMY_CRITTER_H */
