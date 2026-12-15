/* game/anim/anim.c: 0x8000E8E8-0x8000F628. From sabishii-bit's Gauntlet decomp (game/anim/anim.c), names mapped to this project's symbols. */
/*
 * anim.c -- GCN ANIM.OBJ scaffold.
 *
 * The front seam is AnimInit calling anim_play's InitAnimInvDeltaTable.  The
 * back seam is the ZeroAnimData body at 0x8000F628, which starts anim_play.
 *
 * .text       0x8000E8E8..0x8000F628
 * extab       0x80005548..0x80005580
 * extabindex  0x8000883C..0x80008890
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
/* ---- from game/enemy.h ---- */
#ifndef GAME_ENEMY_H
#define GAME_ENEMY_H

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

f32 AnimTimeScale; /* Xbox ANIM.OBJ */
void InitAnimInvDeltaTable(void);
s32 InitAnim(f32 time, animinfo* info, s32 seq, s32 frame, s32 active);
s32 GetAnimAngXYZVal();                /* 0x8000F7F4 */
void InterpPYR();                      /* 0x8000F788 */
void InterpXYZ();                      /* 0x8000F74C */
extern u32 AnimPYRDeltas, AnimXYZDeltas, AnimScaleDeltas;
void ErrorPrintf(char* fmt, ...);      /* 0x800BC6E0 */
extern f32 gClockTime;                 /* 0x80344584 */
f32 floorf(f32 x);                     /* 0x800EAA1C */
f32 fabsf(f32 x);
void FatalErrorf(char* fmt, ...);      /* 0x800BC590 */
s32 CalcAnimInfo(animinfo* info);
void CopyMat3(void* src, void* dst);   /* 0x800BE8C8 */
void ZeroAnimData(int* node);          /* 0x8000F628 */
void CreateRYPMatrix(f32* matrix, const f32* angles); /* 0x800BD154 */
void CreatePYRMatrix(f32* matrix, const f32* angles); /* 0x800BD254 */
s32 CalcAnimation();                   /* 0x8000F534 */
extern f32 gIdentityMatrix[];

void AnimInit(void)
{
    AnimTimeScale = 0.033333335f;
    InitAnimInvDeltaTable();
}

#define STUB(address, name) void name(void) {}

void InitAnimInfo(animinfo* info, u8 flags)
{
    info->animseq = 0;
    info->numframes = 0;
    info->setpanim = 1;
    info->flags = flags;
    info->transfrac = 0.0f;
    info->frame = 0.0f;
    info->animseq0 = 0;
    info->active = 0;
    info->starttime = 0.0f;
    info->transtime = 0.0f;
    info->animscale = 1.0f;
    info->seqscale = 1.0f;
    info->atime = 0.0f;
    info->repeat = 0;
    info->stage = 0;
    if (info->animheader != NULL) {
        InitAnim(0.0f, info, 0, 0, 1);
    }
}

/* the sequence record completed for this TU; AnimateTree only needs fixpos,
 * the signed halfword at +0x26 tested at 8000ECD8 (PDB atreeseq.fixpos) */
typedef struct atreeseq {
    char name[0x20];
    s16 numframes;
    s16 framerate;
    s16 repeat;
    s16 fixpos;
    s16 ntexmods;
    s16 flags;
    void* texmods;
} SEQVIEW;

/* SetupAnimHeader @0x8000E994 -- byte-swap the animheader's first 7 words
 * (loaded little-endian), then relocate its 5 section pointers to absolute
 * addresses in `dst` (in place when dst is NULL). */
static inline u32 swapw(u32 w)
{
    u32 out;
    u8* s = (u8*)&w;
    u8* d = (u8*)&out;
    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return out;
}

int* SetupAnimHeader(int* hdr, int* dst)
{
    int* p = (int*)(int)hdr;
    p[0] = swapw(p[0]);
    p[1] = swapw(p[1]);
    p[2] = swapw(p[2]);
    p[3] = swapw(p[3]);
    p[4] = swapw(p[4]);
    p[5] = swapw(p[5]);
    p[6] = swapw(p[6]);
    if (dst == NULL) {
        dst = p;
    }
    dst[0] = p[0] + (int)hdr;
    dst[1] = p[1] + (int)hdr;
    dst[2] = p[2] + (int)hdr;
    dst[3] = p[3] + (int)hdr;
    dst[4] = p[4] + (int)hdr;
    dst[5] = p[5];
    dst[6] = p[6];
    return dst;
}

s32 AnimDone(animinfo* anim)
{
    if ((anim->stage & 0xFF) != 0) {
        return 1;
    }
    return 0;
}

/* AnimateTree @0x8000EB70 -- per-frame drive of one animinfo: advance it, then
 * (re)start sequence `seq` if the `mode` policy calls for it, and report a bit
 * mask of what happened (1=restarted, 2=looped/finished, 4=holding, 8=event). */
u32 AnimateTree(f32 time, animinfo* info, s32 seq, s32 frame, s32 mode)
{
    s32 result = 0;
    s32 restart = 0;
    s32 status;
    s32 curseq;
    s32 done;
    s32 rep;
    u8 unused[8];

    AnimPYRDeltas = ((u32*)info->animheader)[0];
    AnimXYZDeltas = ((u32*)info->animheader)[1];
    AnimScaleDeltas = ((u32*)info->animheader)[2];
    status = CalcAnimInfo(info);
    curseq = info->animseq;
    done = ((info->stage & 0xFF) == 0xFF) ? 1 : 0;
    rep = info->repeat;
    switch (mode) {
    case 0:
        if (done && seq != curseq) {
            restart = 1;
        }
        break;
    case 1:
        if (done) {
            restart = 1;
        }
        break;
    case 2:
        if (done || seq != curseq) {
            restart = 1;
        }
        break;
    case 3:
    default:
        restart = 1;
        break;
    }
    if (restart) {
        s32 initret;

        if (!done ||
            (f64)info->starttime < (f64)info->atime - 0.0333333333) {
            info->starttime = (f32)((f64)info->atime - 0.0333333333);
        }
        if ((initret = InitAnim(time, info, seq, frame, 1)) <= 0) {
            FatalErrorf("Init Anim Failed: %d NEXT: %d MAX: %d", initret, seq, info->numseqs);
        }
        if ((info->seqheader[curseq].fixpos & 1) != 0) {
            result |= 8;
        }
        result |= 1;
    }
    if (((result & 1) != 0 || status == 0xF) && CalcAnimInfo(info) == 0xF) {
        CalcAnimInfo(info);
    }
    if (result != 0 && (done || (info->stage & 0xFF) == 0xFF)) {
        result |= 2;
    }
    if ((rep != 0 || seq == curseq) && done) {
        result |= 4;
    }
    return result;
}
/* InitAnim @0x8000ED70 -- start playback of sequence `seq` on `info`, seeding
 * scale, frame, start/trans times.  Returns 0 if the tree has no sequences. */
s32 InitAnim(f32 time, animinfo* info, s32 seq, s32 frame, s32 active)
{
    struct atreeseq* s;
    s16 nf;
    s16 rep;
    f32 sc;

    if (seq >= info->numseqs) {
        ErrorPrintf("Init Anim: seq %d > Max %d Using 0", seq, info->numseqs - 1);
        if (info->numseqs < 1) {
            return 0;
        }
        seq = 0;
    }
    info->atime = gClockTime;
    info->active = (s16)active;
    s = info->seqheader + seq;
    nf = s->numframes;
    rep = s->repeat;
    if (s->framerate > 0) {
        info->seqscale = (f32)((f64)s->framerate * 0.0333333333 *
                               (f64)info->animscale);
    } else {
        info->seqscale = info->animscale;
    }
    if (frame > nf) {
        frame = 0;
    }
    sc = info->seqscale * AnimTimeScale;
    info->frame = (f32)frame;
    if (time) {
        info->starttime =
            (f32)((f64)-(info->frame * sc - info->atime) - 0.0333333333);
        info->transtime =
            (f32)((f64)(info->atime + time) - 0.0333333333);
    } else {
        info->starttime = -(info->frame * sc - info->atime);
        info->transtime = 0.0f;
    }
    info->setpanim = 1;
    info->transfrac = 0.0f;
    info->animseq0 = info->animseq;
    info->animseq = seq;
    info->stage &= 0xFFFFF000;
    info->repeat = rep;
    info->numframes = nf;
    return 1;
}
/* CalcAnimInfo @0x8000EF18 -- advance one animinfo along the game clock:
 * step/quantize the frame, honour looping/one-shot, and cross-fade the
 * transition fraction while the trans window is open. */
s32 CalcAnimInfo(animinfo* info)
{
    f32 scf;
    f32 inv;
    f32 t;
    f32 fl;
    u8 unused1[16];
    f32 d;
    u8 unused2[8];
    s32 nf;

    if (info == NULL) {
        return 0;
    }
    info->atime = gClockTime;
    if (info->setpanim == 2) {
        info->setpanim = 0;
    }
    if ((info->stage & 0xFF) == 0xFF) {
        if ((info->stage & 0x100) != 0) {
            info->stage = info->stage & 0xFFFFFF00;
        } else {
            return 0;
        }
    }
    if (info->active == 0) {
        return 0;
    }
    nf = *(s16*)((u8*)info->seqheader + info->animseq * 0x30 + 0x20); /* cast view kept: typed form changes codegen */
    if (nf == 0) {
        info->active = 0;
        info->stage |= 0xFF;
        info->starttime = info->atime;
        return 0;
    }
    scf = info->seqscale * AnimTimeScale;
    inv = (f32)(1.0 / (f64)scf);
    if (info->transtime > info->atime) {
        info->transfrac = (info->atime - info->starttime) /
                          (info->transtime - info->starttime);
    } else {
    if (info->animseq0 != info->animseq) {
        info->starttime = -(info->frame * scf - info->atime);
        info->transtime = 0.0f;
        info->transfrac = 0.0f;
        info->animseq0 = info->animseq;
        info->setpanim = 1;
    }
    fl = info->atime - info->starttime;
    t = fl * inv;
    fl = floorf((f32)(0.5 + t));
    if ((info->flags & 2) == 0 ||
        (d = t - fl, *(u32*)&d &= 0x7FFFFFFF, (f64)d < 0.125) ||
        scf < AnimTimeScale) {
        t = fl;
    }
    if ((f64)t >= 0.5 + (f64)(f32)(nf - 1)) {
        info->stage |= 0xFF;
        info->frame = (f32)(nf - 1);
        if (info->repeat != 0) {
            info->starttime = info->atime;
            info->stage |= 0x100;
            info->setpanim = 1;
            return 15;
        }
        info->stage &= 0xFFFFFEFF;
        info->transfrac = 0.0f;
        return 0;
    }
    if (t < 0.0f) {
        t = 0.0f;
    }
    info->frame = t;
    }
    return 1;
}
/* SetupAnimHeader @0x8000F184 -- snap an animinfo to sequence `seq`, frame
 * interpolated across [lo,hi], and cache the animheader's first three words. */
#pragma opt_lifetimes off
#pragma opt_propagation off
s32 AnimateTreeFrame(f32 time, animinfo* info, s32 seq, s32 lo, s32 hi)
{
    if (seq >= info->numseqs) {
        return 0;
    }
    if (seq != info->animseq) {
        info->starttime = info->atime;
        info->animseq = seq;
    }
    info->numframes =
        *(s16*)((u8*)info->seqheader + info->animseq * 0x30 + 0x20); /* cast view kept: typed form changes codegen */
    info->transfrac = 0.0f;
    if (hi > lo) {
        info->frame = time * (f32)(hi - lo) + (f32)lo;
    } else {
        info->frame = (f32)lo;
    }
    if (info->frame > (f32)(info->numframes - 1)) {
        info->frame = (f32)(info->numframes - 1);
    }
    time = info->frame;
    if (time < 0.0f) {
        info->frame = 0.0f;
    }
    info->transtime = 0.0f;
    info->setpanim = 1;
    AnimPYRDeltas = ((u32*)info->animheader)[0];
    AnimXYZDeltas = ((u32*)info->animheader)[1];
    AnimScaleDeltas = ((u32*)info->animheader)[2];
    return 1;
}
#pragma opt_lifetimes reset
#pragma opt_propagation reset

/* DoAnimation @0x8000F2D8 -- evaluate one tree node's animation for this
 * frame: locate the (byte-swapped) key data, blend the pose, and build the
 * output transform (or the identity when the node has no animation). */
u32 DoAnimation(int* node, animinfo* info, f32* outmtx, s32* outrot,
                f32* posoff)
{
    u16* key;
    void* data;
    u32 flags;
    u32 next;
    s32 pose[12];
    union WordBytes {
        u32 w;
        u8 b[4];
    };
    volatile union WordBytes sd;
    volatile union WordBytes so;
    u16 flagRaw;
    u16 nextRaw;
    u8* bytes;
    u8 unused[16];

    if (*(u32*)node == 0) {
        return 0;
    }
    key = (u16*)(*node + info->animseq * 8);
    so.w = *(u32*)(key + 2);
    sd.b[0] = so.b[3];
    sd.b[1] = so.b[2];
    sd.b[2] = so.b[1];
    sd.b[3] = so.b[0];
    data = (void*)(((s32*)info->animheader)[3] + sd.w);
    flagRaw = key[0];
    bytes = (u8*)&flagRaw;
    flags = (u16)(bytes[0] | (bytes[1] << 8));
    nextRaw = key[1];
    bytes = (u8*)&nextRaw;
    next = (u16)(bytes[0] | (bytes[1] << 8));
    if (info->setpanim != 0) {
        *(s16*)((u8*)node + 8) = -1;
        *(u16*)((u8*)node + 10) = 0;
        info->setpanim = 2;
    }
    if ((flags & 0xFFF) == 0) {
        if (outmtx != NULL) {
            CopyMat3(gIdentityMatrix, outmtx);
            if (posoff != NULL) {
                outmtx[0xC] = posoff[0];
                outmtx[0xD] = posoff[1];
                outmtx[0xE] = posoff[2];
            } else {
                outmtx[0xC] = 0.0f;
                outmtx[0xD] = 0.0f;
                outmtx[0xE] = 0.0f;
            }
        }
        ZeroAnimData(node);
    } else if (CalcAnimation(node, pose, data, info, flags, next) != 0) {
        if (outmtx != NULL) {
            if ((flags & 0x8000) != 0) {
                CreatePYRMatrix(outmtx, (f32*)pose);
            } else {
                CreateRYPMatrix(outmtx, (f32*)pose);
            }
            if (posoff != NULL) {
                outmtx[0xC] = *(f32*)&pose[4] + posoff[0];
                outmtx[0xD] = *(f32*)&pose[5] + posoff[1];
                outmtx[0xE] = *(f32*)&pose[6] + posoff[2];
            } else {
                outmtx[0xC] = *(f32*)&pose[4];
                outmtx[0xD] = *(f32*)&pose[5];
                outmtx[0xE] = *(f32*)&pose[6];
            }
            if (outrot != NULL) {
                *(f32*)&outrot[0] = *(f32*)&pose[8];
                *(f32*)&outrot[1] = *(f32*)&pose[9];
                *(f32*)&outrot[2] = *(f32*)&pose[10];
            }
        }
        if (!info->transfrac) {
            *(f32*)&node[0xC] = *(f32*)&pose[0];
            *(f32*)&node[0xD] = *(f32*)&pose[1];
            *(f32*)&node[0xE] = *(f32*)&pose[2];
            *(f32*)&node[0x18] = *(f32*)&pose[4];
            *(f32*)&node[0x19] = *(f32*)&pose[5];
            *(f32*)&node[0x1A] = *(f32*)&pose[6];
            *(f32*)&node[0x24] = *(f32*)&pose[8];
            *(f32*)&node[0x25] = *(f32*)&pose[9];
            *(f32*)&node[0x26] = *(f32*)&pose[10];
        }
    }
    return flags;
}

/* CalcAnimation @0x8000F534 -- evaluate the atree pose, blending the three
 * transform channels by transfrac, then mirror if the seq's flag bit is set. */
s32 CalcAnimation(register u8* mtx, register u8* pose, u32* p3,
                  register animinfo* info, u32 p5, s32 p6)
{
    s32 ok;
    register u8* poseLocal = pose;
    register u8* pyrMtx = mtx + 48;
    register f32* pyr = (f32*)(pose + 16);
    register u8* xyzMtx = mtx + 96;
    register f32* xyz = (f32*)(pose + 32);
    register u8* xyzMtx2 = mtx + 144;
    f32 tf;

    tf = info->transfrac;
    ok = GetAnimAngXYZVal(info->frame, mtx, pose, p3, p5, p6,
                          info->numframes);
    if (ok != 0) {
        if (0.0 != (f64)tf) {
            InterpPYR(tf, pyrMtx, poseLocal, poseLocal);
            InterpXYZ(tf, xyzMtx, pyr, pyr);
            InterpXYZ(tf, xyzMtx2, xyz, xyz);
        }
        if ((info->flags & 1) != 0) {
            *(f32*)(poseLocal + 4) = -*(f32*)(poseLocal + 4);
            *(f32*)(poseLocal + 8) = -*(f32*)(poseLocal + 8);
            *pyr = -*pyr;
            *xyz = -*xyz;
        }
    }
    return ok;
}

#undef STUB
