#ifndef GAME_SFX_SFX_H
#define GAME_SFX_SFX_H

#include "types.h"
#include "game/atree.h"
#include "game/skinfx.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * SFX live-effect record and effect-definition tables.
 *
 * Types from the Xbox debug PDB (research/xbox_symbols/misc.h):
 *   struct effect       -> Effect        (Id=3298, Size=0xF0)
 *   struct EFFECTHEADER -> EffectHeader  (Id=3354, Size=0x0C)
 *   struct EFFECTINFO   -> (documented below; Id=3504, Size=0x28)
 *   enum   fx_type      (0..217, MAXEFFECTTYPES=218)
 *   enum   DMG_TYPE
 *
 * GameCube offsets checked against the built code:
 *   - stride 0xF0  (ZeroEffect/FindEffectIdx: mulli rX,rIdx,240)
 *   - node   +0x14 (ChangeEffect: lwz 20(effect))
 *   - atree  +0x18 (ChangeEffect: lwz 24(effect) loads atree.root, then derefs it)
 *   - type   +0x60 (FindEffectIdx: stw 0,96(effect) before DeleteEffect)
 *   - flags  +0x64 (FindEffectIdx: lwz 100 + andis.; ZeroEffect: lwz 100)
 *   - endtime+0x68 (FindEffectIdx: lfs 104(effect) life compare)
 *   - vel[3] +0x80, pyrvel[3] +0x8c, colrad +0x98, weight +0xa0, dragx +0xa4,
 *     dragz +0xa8, fxhit +0xbe, fxmorph +0xc0, fxmorph2 +0xc2, hit_audio +0xcc,
 *     wall_sound +0xd0, streak +0xd4, minendtime +0x70, damagedelay +0x7c,
 *     childfx +0xe8 (all stored by ZeroEffect).
 * The GC layout matches the Xbox `struct effect` byte for byte.
 *
 * Live effect array : Effects[64]    .bss  0x80285BB8 (64 * 0xF0 = 0x3C00)
 * Active-slot count : NumEffects     .sbss 0x80344BDC (high-water mark:
 *                     FindEffectIdx increments it when it takes slot NumEffects)
 * Effect def table  : EffectInfo[218] .bss 0x80285018 (218 * 0x0C = 0xA38),
 *                     followed by two s32[45] per-enemy fx tables (0x80285A50,
 *                     0x80285B04) and then Effects; see sfx.c.
 */

/* Shared engine types referenced only by pointer; defined by their own
 * subsystems. Forward declarations keep this header self-contained. */
struct mbnode;      /* MB scene node                   */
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
    f32 endtime;               /* 0x68 end time (gClockTime units)        */
    f32 maxtime;               /* 0x6c total lifetime                     */
    f32 minendtime;            /* 0x70 earliest allowed end time          */
    f32 morphtime;             /* 0x74 time to morph into fxmorph         */
    f32 webtime;               /* 0x78 sticky hold: on hit endtime = now + webtime */
    f32 damagedelay;           /* 0x7c delay before damage is applied     */
    f32 vel[3];                /* 0x80 linear velocity                    */
    f32 pyrvel[3];             /* 0x8c pitch/yaw/roll angular velocity    */
    f32 colrad;                /* 0x98 collision radius                   */
    f32 mindp;                 /* 0x9c min dot-product for facing tests   */
    f32 weight;                /* 0xa0 gravity weight                     */
    f32 dragx;                 /* 0xa4 drag subtracted from vel[0] (x)    */
    f32 dragz;                 /* 0xa8 drag subtracted from vel[2] (z)    */
    f32 damage;                /* 0xac damage dealt on hit                */
    f32 hitscale;              /* 0xb0 node scale set on hit              */
    DMG_TYPE damagetype;       /* 0xb4 damage class + modifier bitmask    */
    f32 damageradius;          /* 0xb8 splash/AoE radius                  */
    s16 owner;                 /* 0xbc owner; Start* store player index + 1 */
    s16 fxhit;                 /* 0xbe fx spawned on hit (fx_type)        */
    s16 fxmorph;               /* 0xc0 fx to morph into                   */
    s16 fxmorph2;              /* 0xc2 second morph fx                    */
    s16 hitcount;              /* 0xc4 hit counter (incremented per hit)  */
    s16 debugcount;            /* 0xc6 not used by GC code               */
    f32 fxfade;                /* 0xc8 fade-out time before endtime (s)   */
    s32 hit_audio;             /* 0xcc sound id played on hit             */
    s32 wall_sound;            /* 0xd0 sound id played on wall impact     */
    struct polyinst* streak;   /* 0xd4 trailing streak poly instance      */
    f32 streakfwdmul;          /* 0xd8 streak forward multiplier          */
    f32 streakscale;           /* 0xdc streak width scale                 */
    struct mbnode* dmgdebug;   /* 0xe0 damage debug node                  */
    struct mbnode* targetnode; /* 0xe4 homing / attach target node        */
    s16 childfx;               /* 0xe8 child fx slot index (-1 = none)    */
    s16 id;                    /* 0xea unique effect id                   */
    struct item* additem;      /* 0xec item added at the fx position when it ends */
} Effect; /* size 0xF0 */

/*
 * Effect definition source rows. The layout is Xbox `struct EFFECTINFO` (0x28:
 * char desc[32]; int zmod; int alpha). InitEffects resolves each row's name with
 * AtreeMatch into EffectInfo[i].atree and copies a/b into EffectInfo[i].zmod and
 * .alpha, so a = zmod, b = alpha.
 * This table is the Xbox .data object `EffectInfo`: SFX.OBJ .data runs fw_color,
 * light_color, pclr_idx, mclr_idx, EffectInfo, and the GC .data from 0x80122088
 * runs fw_color, light_color, pclr_idx, mclr_idx, gEffectTexDefs. So the GC names
 * are swapped against the Xbox ones (the GC `EffectInfo` is the resolved table).
 * The Xbox table is longer (0xF5C bytes to the next symbol; 80 rows here).
 */
typedef struct EffectTexDef {
    char name[0x20];
    s32 a;
    s32 b;
} EffectTexDef;

struct Item;
struct ThrowMagicFxVec;
struct StreakUpdateEffect;
struct ParentedNode;

/* -- module globals -- */
extern Effect Effects[64];              /* live effect pool */
extern EffectHeader EffectInfo[218];    /* resolved effect definitions */
extern EffectTexDef gEffectTexDefs[80];
extern s32 NumEffects;
extern s32 NumCustomEffects;
extern s32 gEffectIdCounter;
extern struct mbnode *gFxNodeRoot;
extern s32 gFxSoundToggle;
extern s32 gDeathFx[6];
extern s32 gDeathAltFx;
extern s32 gDeathGolemFx;
extern s32 gDeathLightFx;
extern s32 gWallHitFx[5];
extern s32 gItemHitFx[5];
extern s32 gItemHitFxAlt[5];
extern s32 gLevelUpFx[4];
extern s32 fw_color[6];
extern f32 light_color[7][3];
extern s32 pclr_idx[4];
extern s32 mclr_idx[5];
extern s32 gWhiteTex;
extern s32 gSplashTex;
extern s32 gChromeGoldTex;
extern s32 gChromeSilverTex;
extern f32 sfx_lightradmul;
extern f32 sfx_lightattn;

/* Left out: the unnamed lbl_ tables, used only in sfx.c. */

/* effect pool */
void InitEffects(void);
void ProcessEffects(void);
s32 FindEffectIdx(void);
s32 DeleteEffect(s32 arg0, s32 arg1);
void ZeroEffect(s32 arg0);
void ChangeEffect(s32 arg0, s32 arg1, s32 arg2);
void ClearCustomEffect(s32 arg0);
s32 InitCustomEffect(void *hdr, char *name, s32 zmod, s32 alpha);
s32 InitCustomEffectSub(void *arg0, char *arg1, s32 arg2, s32 arg3, s32 arg4);
void *SfxGetNode(s32 arg0);
void SfxDeleteParented(void *node, s32 arg1, s32 arg2);
s32 SfxDeleteParentedSub(s32 idx, struct ParentedNode *node, s32 n, s32 mode);
void PlaceEffectOnFloor(s32 arg0, struct mbnode *arg1);
void UpdateFXStreak(struct StreakUpdateEffect *obj, f32 *off);
s32 SfxSkipItem_80096FF4(struct Item *p, u32 a, u32 b);

/* starting effects */
s32 StartFXTree(void *arg0, f32 *arg1, s32 arg2, s32 arg3, f32 arg4);
s32 StartFXSub(s32 arg0, f32 *arg1, s32 arg2, s32 arg3, f32 arg4);
s32 StartFXMat(s32 arg0, u8 *arg1);
s32 StartFXNoLoop(s32 arg0, f32 *pos);
s32 StartFXMissile(s32 sound, s32 arg1, f32 *pos, s32 arg3, s32 arg4, s32 arg5, s32 arg6, f32 vol);
s32 StartHealFx(u8 *arg1, s32 arg0);
s32 StartDeathFX(void *node, s32 arg1, s32 arg2);
s32 StartGenHitFx(u8 *arg0, s32 arg1, s32 arg2);
s32 StartEnemyDeathFX(f32 *mtx);
s32 StartEnemyAtkFX(f32 *pos, s32 arg1);
s32 StartGenFX(f32 *pos, s32 arg1);
s32 StartGemFX(f32 *pos, s32 arg1);
s32 StartBagFX(f32 *origin, struct Item *item, f32 scale);
s32 StartEnterFX(f32 *pos);
s32 StartBlockFX(s32 arg0, f32 f);
s32 StartComboFX(f32 *pos, s32 arg1, s32 arg2);
s32 StartLevelUpFX(s32 arg0, s32 arg1);
s32 StartShieldFX(f32 *pos, s32 flags, s32 arg2, f32 arg3, f32 arg4);
s32 StartMagicHealFX(f32 *pos, f32 scale);
s32 StartMagicPlayerFX(f32 *pos);
s32 StartThrowMagicFX(f32 *src, struct ThrowMagicFxVec *pos, u32 flags, s32 arg3, s32 arg4,
                      f32 vol, f32 arg6, f32 arg7);
s32 StartMagicFX(f32 *origin, s32 flags, s32 arg2, f32 arg3, f32 arg4);
s32 StartFamiliarFireBall(s32 arg0, s32 arg1, f32 *origin, f32 *dir,
                          f32 scale, f32 arg5, f32 arg6);
s32 StartExplosion(u8 *obj, s32 type, f32 arg1);
s32 SuicideExplosion(f32 *pos, f32 dmg);

/* effect settings */
void SfxSetOwner(s32 arg0, s32 arg1);
void SfxSetMorph(s32 arg0, s32 arg1, s32 arg2, f32 arg3);
void SfxSetHit(s32 arg0, s32 arg1, s32 arg2, s32 arg3);
void SfxSetHitTarget(s32 arg0, struct mbnode *target, f32 arg2);
void SfxSetStreak(s32 arg0, s32 arg1, s32 arg2, s32 arg3, f32 arg4, f32 arg5);
void SfxSetPhysics(s32 arg0, f32 *arg1, f32 *arg2, f32 arg3, f32 arg4);
void SfxSetDamage(s32 arg0, s32 arg1, s32 arg2, f32 arg3, f32 arg4, f32 arg5);
void SfxSetMat(s32 arg0, u8 *arg1, f32 *arg2);
void SfxSetParent(s32 arg0, void *parent);
void SfxSetLight(s32 arg0, f32 *color, f32 arg2);
void ScaleFX(s32 arg0, f32 x, f32 y, f32 z);

/* hit effects */
s32 AddWallHitCol(f32 *pos, u32 arg1);
s32 AddPlayerHitCol(f32 *pos, u32 arg1, s32 arg2);
s32 AddItemHitCol(f32 *pos, s32 arg1, s32 arg2);
s32 AddEnemyHitCol(f32 *pos, f32 *mat, s32 arg2, s32 arg3, s32 arg4, f32 scale);

/* skin fx and damage debug shapes */
void SetSkinFX(skinfx *fx, s32 texidx, s32 nframes, s32 repeat, f32 rate);
s32 ProcessSkinFX(skinfx *fx, struct mbnode *node, struct mbnode *skip);
void DoProcessSkinFX(skinfx *fx, struct mbnode *node, struct mbnode *skip);
u8 *DmgFxConeAdd(f32 a, f32 b, f32 c, f32 d, void *parent, f32 *pos, s32 arg2);
u8 *DmgFxCircleAdd(f32 a, f32 c, f32 d, void *parent, f32 *pos, s32 arg2);
void DmgFxConeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d);
void DmgFxCircleUpdate(u8 *obj, s32 flag, f32 r);
void DmgFxNodeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d);
void DmgFxAdd(s32 arg0);

#ifdef __cplusplus
}
#endif

#endif /* GAME_SFX_SFX_H */
