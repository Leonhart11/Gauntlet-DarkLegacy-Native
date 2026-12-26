#ifndef CODE_GAME_SFX_H
#define CODE_GAME_SFX_H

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
 * Effect def table  : EffectHeaders[218] .bss 0x80285018 (218 * 0x0C = 0xA38),
 *                     followed by two s32[45] per-enemy fx tables (0x80285A50,
 *                     0x80285B04) and then Effects; see sfx.c.
 */

/* Shared engine types referenced only by pointer; defined by their own
 * subsystems. Forward declarations keep this header self-contained. */
struct mbnode;      /* MB scene node                   */
struct PolyInstance; /* streak poly instance (Xbox polyinst, code/mb/mb_poly.h) */
struct item;        /* pickup item spawned by an effect */
struct atreeheader; /* Xbox atreeheader (0x38), defined in code/game/atree.h */

/* Effect / SFX kind. `Effect.type` selects the def-table row. */
#ifdef PLATFORM_PC
#define MAX_EFFECTS 1024 /* more than eight heroes, their enemies and a boss start at once */
#else
#define MAX_EFFECTS 64
#endif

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
#ifdef PLATFORM_PC /* each player has some of his own */
    FX_CUSTOM_LAST = 599,
    MAXEFFECTTYPES = 600
#else
    FX_CUSTOM_LAST = 217,
    MAXEFFECTTYPES = 218
#endif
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
 * This is the element type of the runtime EffectHeaders[] table @0x80285018:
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
    f32 endtime;               /* 0x68 end time (ATime units)        */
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
    struct PolyInstance* streak; /* 0xd4 trailing streak poly instance    */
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
 * AtreeMatch into EffectHeaders[i].atree and copies a/b into EffectHeaders[i].zmod and
 * .alpha, so a = zmod, b = alpha.
 * This table is the Xbox .data object `EffectInfo`: SFX.OBJ .data runs fw_color,
 * light_color, pclr_idx, mclr_idx, EffectInfo, as the GC .data from 0x80122088
 * does. The resolved .bss table has no Xbox global name; its element type is
 * Xbox EFFECTHEADER, hence EffectHeaders.
 * The Xbox table is longer (0xF5C bytes to the next symbol; 80 rows here).
 */
typedef struct EffectInfoRow {
    char name[0x20];
    s32 a;
    s32 b;
} EffectInfoRow;

struct item;
struct ThrowMagicFxVec;

/* -- module globals -- */
extern Effect Effects[MAX_EFFECTS];              /* live effect pool */
extern EffectHeader EffectHeaders[MAXEFFECTTYPES]; /* resolved effect definitions */
extern EffectInfoRow EffectInfo[80];
extern s32 NumEffects;
extern s32 NumCustomEffects;
extern s32 SfxId;
extern struct mbnode *SfxParentNode;
extern s32 sfx_ene_bloodidx;
extern s32 TextureDeath[6];
extern s32 AltTexDeath;
extern s32 GolemTexDeath;
extern s32 TextureExit;
extern s32 WallHitEffects[5];
extern s32 DamageHitEffects[5];
extern s32 KillHitEffects[5];
extern s32 LevelUpEffects[4];
extern s32 fw_color[6];
extern f32 light_color[7][3];
extern s32 pclr_idx[4];
extern s32 mclr_idx[5];
extern s32 TextureWhite;
extern s32 TextureSplash;
extern s32 TextureGold;
extern s32 TextureSilver;
extern f32 sfx_lightradmul;
extern f32 sfx_lightattn;

/* Left out: the unnamed lbl_ tables, used only in sfx.c. */

/* effect pool */
void InitEffects(void);
void ProcessEffects(void);
s32 FindEffectIdx(void);
s32 DeleteEffect(s32 idx, s32 force);
void ZeroEffect(s32 idx);
void ChangeEffect(s32 idx, s32 hdridx, s32 mbflags);
void ClearCustomEffect(s32 idx);
s32 InitCustomEffect(void *anim_list, char *fxdesc, s32 zmod, s32 alpha);
s32 InitCustomEffectSub(void *anim_list, char *fxdesc, s32 zmod, s32 alpha, s32 err);
void *SfxGetNode(s32 sfxidx);
void SfxDeleteParented(void *parent, s32 subtree, s32 pidx);
s32 SfxDeleteParentedSub(s32 fxidx, struct mbnode *parent, s32 pidx, s32 subtree);
void PlaceEffectOnFloor(s32 idx, struct mbnode *mat);
void UpdateFXStreak(Effect *fx, f32 *fxpos);
s32 SfxSkipItem(struct item *ip, u32 flags, u32 dmgtype);

/* starting effects */
s32 StartFXTree(void *atreehdr, f32 *pos, s32 flags, s32 mbflags, f32 maxlen);
s32 StartFXSub(s32 type, f32 *pos, s32 flags, s32 mbflags, f32 maxlen);
s32 StartFXMat(s32 fxtype, u8 *mat);
s32 StartFXNoLoop(s32 fx, f32 *pos);
s32 StartFXMissile(s32 fx, sptr pos, f32 *vel, s32 flags, s32 fxhit, s32 killsound, s32 wallsnd, f32 maxlen);
s32 StartHealFx(u8 *mat, s32 fx);
s32 StartDeathFX(void *parent, s32 lvl, s32 mbflags);
s32 StartGenHitFx(u8 *mat, s32 type, s32 die);
s32 StartEnemyDeathFX(f32 *mat);
s32 StartEnemyAtkFX(f32 *pos, s32 which);
s32 StartGenFX(f32 *pos, s32 lvl);
s32 StartGemFX(f32 *pos, s32 idx);
s32 StartBagFX(f32 *pos, struct item *item, f32 speed);
s32 StartEnterFX(f32 *pos);
s32 StartBlockFX(s32 idx, f32 maxlen);
s32 StartComboFX(f32 *pos, s32 idx1, s32 idx2);
s32 StartLevelUpFX(sptr pos, s32 idx);
s32 StartShieldFX(f32 *pos, s32 dmgtype, s32 owner, f32 amt, f32 rad);
s32 StartMagicHealFX(f32 *pos, f32 rad);
s32 StartMagicPlayerFX(f32 *pos);
s32 StartThrowMagicFX(f32 *pos, struct ThrowMagicFxVec *vel, u32 dmgtype, s32 owner, s32 aud,
                      f32 weight, f32 amt, f32 rad);
s32 StartMagicFX(f32 *pos, s32 dmgtype, s32 owner, f32 amt, f32 rad);
s32 StartFamiliarFireBall(s32 idx, s32 pidx, f32 *pos, f32 *dir,
                          f32 speed, f32 amt, f32 weight);
s32 StartExplosion(u8 *mat, s32 type, f32 amt);
s32 SuicideExplosion(f32 *pos, f32 amt);

/* effect settings */
void SfxSetOwner(s32 idx, s32 owner);
void SfxSetMorph(s32 idx, s32 fxmorph, s32 fxmorph2, f32 morphtime);
void SfxSetHit(s32 idx, s32 fxhit, s32 hitaudio, s32 wallsnd);
void SfxSetHitTarget(s32 idx, struct mbnode *tgt, f32 speed);
void SfxSetStreak(s32 idx, s32 texidx, s32 color, s32 alpha, f32 scale, f32 fwdmul);
void SfxSetPhysics(s32 idx, f32 *vel, f32 *pyrvel, f32 weight, f32 colrad);
void SfxSetDamage(s32 idx, s32 type, s32 owner, f32 damage, f32 radius, f32 delay);
void SfxSetMat(s32 fxidx, u8 *mat, f32 *pos);
void SfxSetParent(s32 fxidx, void *parent);
void SfxSetLight(s32 fxidx, f32 *color, f32 rad);
void ScaleFX(s32 idx, f32 sx, f32 sy, f32 sz);

/* hit effects */
s32 AddWallHitCol(f32 *pos, u32 type);
s32 AddPlayerHitCol(f32 *pos, u32 type, s32 kill);
s32 AddItemHitCol(f32 *pos, s32 type, s32 kill);
s32 AddEnemyHitCol(f32 *pos, f32 *mat, s32 dmgtype, s32 kill, s32 etype, f32 hht);

/* skin fx and damage debug shapes */
void SetSkinFX(skinfx *skinfx, s32 texidx, s32 nframes, s32 repeat, f32 rate);
s32 ProcessSkinFX(skinfx *skinfx, struct mbnode *node, struct mbnode *undo);
void DoProcessSkinFX(skinfx *skinfx, struct mbnode *node, struct mbnode *undo);
u8 *DmgFxConeAdd(f32 rad, f32 range, f32 pitch, f32 yaw, void *parent, f32 *offset, s32 alpha);
u8 *DmgFxCircleAdd(f32 rad, f32 pitch, f32 yaw, void *parent, f32 *offset, s32 alpha);
void DmgFxConeUpdate(u8 *obj, s32 vis, f32 rad, f32 range, f32 pitch, f32 yaw);
void DmgFxCircleUpdate(u8 *obj, s32 vis, f32 rad);
void DmgFxNodeUpdate(u8 *obj, s32 vis, f32 rad, f32 range, f32 pitch, f32 yaw);
void DmgFxAdd(s32 idx);

#ifdef __cplusplus
}
#endif

#endif /* CODE_GAME_SFX_H */
