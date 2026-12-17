/* game/sfx/sfx.c: 0x800911C8-0x800988A4 (Xbox SFX.OBJ). */
#include "common.h"
#include "game/ps2/ml_error.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_poly.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/pb/pb_winglobals.h"
#include "game/anim/atree.h"
#include "game/sound/sounds.h"
#include "game/world/dyngrid.h"
#include "game/world/worldcol.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/enemy/critter.h"
#include "game/enemy/enemy.h"
#include "game/game/clock.h"
#include "game/game/combat.h"
#include "game/boss/boss.h"
#include "game/ui/tutorial.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "game/world/world.h"
/*
 * The effects engine: the Effects[64] live-fx pool (stride 0xF0, see
 * include/game/sfx/sfx.h), the EffectHeaders[218] def table, the Start* spawn
 * family, the SfxSet* property setters, the skin-FX flash system, the DmgFx*
 * collision-volume debug shapes, and the per-frame driver ProcessEffects.
 *
 * Sections (splits.txt): .text 0x800911C8..0x800988A4 (select.c before, shop.c
 * after), extab 0x80006D00..0x80006EB0, extabindex 0x8000ABD0..0x8000AE58,
 * .rodata 0x80114790.., .data 0x80122088.., .bss 0x80285018..0x802897D0,
 * .sdata2 0x80348058..0x803482F8.
 *
 * The GC function order is the reverse of the Xbox SFX.OBJ order with whole
 * blocks moved: the skin-FX/DmgFx/SfxSetLight block comes first, the AddHitCol
 * block follows the SfxSet* setters, StartFXMat and ProcessEffects follow
 * StartFXTree, and FindEffectIdx/ChangeEffect/DeleteEffect sit among the
 * pool-management functions. Xbox SFX.OBJ functions with no GC body:
 * InitEffect, SfxSetWebHit, SfxSetFade, StartFXLoop, StartFirework,
 * DmgFxNodeAdd, DmgFxUpdate (see the note at DmgFxUpdate).
 *
 * Data: light_color (7x3) 0x801220A0 follows fw_color 0x80122088; gOneVector
 * (ml_fmath.c, {1,1,1,0}) is SfxSetLight's default colour; "COLCYL", "COLCIR",
 * "COLARC" are the DmgFx object names in .sdata2; "Bad Effect type: %d" opens
 * .rodata (0x80114790).
 */

#include "game/sfx/sfx.h"
#include "game/game/player.h"

#ifndef offsetof
#define offsetof(type, member) ((u32)&(((type*)0)->member))
#endif


/* prefix of Xbox atreeseq (0x30), reached through animinfo.seqheader */
struct fxanimdef {
    /* 0x00 */ u8 _00[32];
    /* 0x20 */ s16 nframes;
    /* 0x22 */ s16 rate;
};

/* view of Effect.atree.animinfo (ProcessEffects); oneshot is Xbox animinfo.repeat */
struct fxanim {
    /* 0x00 */ struct fxanimdef* def; /* = Effect+0x1C */
    /* 0x04 */ u8 _04[48];
    /* 0x34 */ s16 oneshot;           /* = Effect+0x50 */
    /* 0x36 */ s16 _36;
};

/* Some functions address the live pool through the def table (the original
 * code addresses Effects as EffectHeaders+0xBA0): EffectHeaders[218] and the two
 * s32[45] per-enemy tables after it fill 0xBA0 bytes = 248 EffectHeader rows,
 * and Effects follows them in .bss. */
typedef struct EffectPage {
    EffectHeader info[248]; /* == EffectHeaders          */
    Effect fx[64];          /* == Effects (at +0xBA0)   */
} EffectPage;


/* Effect.atree is stored inline (0x48 bytes); root anode* is its first word */
#define ATREE_ROOT(e) ((e)->atree.root)

/* The TU's .bss. MWCC lays it out in order of first reference, not of
 * declaration: the (void) references at the top of SetSkinFX give the real
 * 0x80285018.. order (EffectHeaders, the two per-enemy tables, Effects); gDeathFx
 * ends up last either way. */
s32 gDeathFx[6];
Effect Effects[64];                     /* 0x80285BB8 */
s32 gWadGenHitFx[45];                   /* per-wad "GENHIT" custom fx type (InitEffects) */
s32 gWadGenDieFx[45];                   /* per-wad "GENDIE" custom fx type (InitEffects) */
EffectHeader EffectHeaders[218];        /* 0x80285018 */
/* ps2/ml_fmath.c, here and below: not via game/ps2/ml_fmath.h, because this file needs
 * its own Round, WYawMat3 and WPitchMat3 (see the notes there). */
extern f32 gOneVector[4];                     /* 0x80127D10 */
extern f32 gIdentityMatrix[16];

/* ps2/ml_fmath.c; see the note at gOneVector. */
extern f32 NormalVector(f32* v); /* normalizes v in place, returns its length */

/* ps2/ml_fmath.c; see the note at gOneVector. */
void CopyMat3(void *src, void *dst);
void CopyMat4(void *src, void *dst);
void WYawMat3(f32 ang, void *mat); /* arg order as the original's call sites evaluate it */
void WPitchMat3(f32 ang, void *mat);
void YawMat3(void *mat, f32 ang);
extern f32 gYAxis[3];
extern f32 gZAxis[3];
extern f32 gNegZAxis[3];
/* .data from 0x80122088, in Xbox SFX.OBJ's .data order: fw_color, light_color,
 * pclr_idx, mclr_idx, EffectInfo (see sfx.h). */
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
EffectInfoRow EffectInfo[80] = {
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
s32 gWallHitFx[5] = { 1, 10, 13, 16, 19 }; /* FX_*HIT by damage class (damagetype & 0xF) */
s32 gItemHitFx[5] = { 2, 11, 14, 17, 20 }; /* FX_*DMG by damage class (AddItemHitCol) */
s32 gItemHitFxAlt[5] = { 3, 12, 15, 18, 21 }; /* FX_*DIE by damage class (AddItemHitCol, die != 0) */
s32 gBloodHitFx[5] = { 4, 11, 14, 17, 20 }; /* fw_color+0xD4C: AddPlayerHitCol/AddEnemyHitCol default */
s32 gBloodHitFxAlt[5] = { 5, 12, 15, 18, 21 }; /* fw_color+0xD60: same, die variant */
s32 gAltHitFx[5] = { 84, 11, 14, 17, 20 }; /* fw_color+0xD74: AddEnemyHitCol, enemy types 11/21 */
s32 gAltHitFxAlt[5] = { 85, 12, 15, 18, 21 }; /* fw_color+0xD88: same, die variant */
s32 gMagicFx[5] = { 35, 35, 36, 37, 38 }; /* fw_color+0xD9C: StartMagicFX */
s32 gMagicThrowFx[5] = { 43, 43, 44, 45, 46 }; /* fw_color+0xDB0: StartThrowMagicFX */
s32 gShieldFx[5] = { 39, 39, 40, 41, 42 }; /* fw_color+0xDC4: StartShieldFX */
s32 gLevelUpFx[4] = { 57, 58, 59, 60 }; /* FX_LEVELUP_* by Player.class_id */
s32 gComboFx[5] = { 62, 63, 64, 65, 61 }; /* fw_color+0xDE8: StartComboFX */
s32 gFamiliarDmgType[5] = { 0, 0, 0, 0, 17 }; /* fw_color+0xDFC: StartFamiliarFireBall damage type */
f32 pyrvel[3] = { 31.415926f, 0.0f, 0.0f }; /* Xbox SFX.OBJ pyrvel; fw_color+0xE10: StartThrowMagicFX */
/* ps2/ml_fmath.c; see the note at gOneVector. */
void PitchVec3(void *v, void *out, f32 ang);
void YawVec3(void *v, void *out, f32 ang);
f32 Random(f32 range);
/* Not via game/ps2/ml_fmath.h: DmgFxAdd needs this three-argument view of
 * Round(f32) to reproduce the original's f2/f3 constant allocation. */
s32 Round(f32 x, f64 unused1, f64 unused2);
f32 acosf(f32 x);
f32 atan2(f32 y, f32 x);
int strcmp(const char *, const char *);
s32 StartFXSub(s32 type, f32 *pos, s32 fla, s32 flb, f32 vol);
s32 StartFXTree(void *hdr, f32 *pos, s32 fla, s32 flb, f32 vol);
void DmgFxNodeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d);
s32 DeleteEffect(s32 idx, s32 mode);
void ChangeEffect(s32 idx, s32 type, s32 newflags);
s32 SfxSkipItem(Item *p, u32 a, u32 b);
struct StreakUpdateEffect;
struct ParentedNode;
void UpdateFXStreak(struct StreakUpdateEffect *obj, f32 *off);
s32 SfxDeleteParentedSub(s32 idx, struct ParentedNode *node, s32 n, s32 mode);
void SfxSetPhysics(s32 idx, f32 *a, f32 *b, f32 x, f32 y);
s32 InitCustomEffectSub(void *hdr, char *name, s32 zmod, s32 alpha, s32 err);
s32 FindEffectIdx(void);
void ZeroEffect(s32 idx);

#include "common.h"

void SetSkinFX(skinfx *fx, s32 texidx, s32 nframes, s32 repeat, f32 rate) {
    /* discarded references: they fix the .bss order (see the definitions);
     * without them Effects is placed first and StartMagicHealFX, StartExplosion,
     * ProcessEffects and InitEffects change */
    (void)EffectHeaders;
    (void)gWadGenDieFx;
    (void)gWadGenHitFx;
    (void)Effects;
    fx->nframes = nframes;
    fx->frame = -rate;
    fx->rate = rate;
    fx->texidx = texidx;
    fx->repeat = repeat;
    fx->ambientadd = 999.0f;
}


s32 ProcessSkinFX(skinfx *fx, mbnode *node, mbnode *skip) {
    if (fx->nframes > 0.0f) {
        fx->frame += fx->rate * (f32)(gFrameTicks >> 1);
        if (fx->frame >= fx->nframes) {
            if (fx->repeat != 0) {
                fx->frame = 0.0f;
                fx->repeat--;
            } else {
                fx->nframes = 0.0f;
            }
        }
        DoProcessSkinFX(fx, node, skip);
        return 1;
    }
    return 0;
}

#pragma push
/* needs #pragma optimize_for_size on: without it DoProcessSkinFX saves/restores r28-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void DoProcessSkinFX(skinfx *fx, mbnode *node, mbnode *skip) {
    s32 saved = 0;
    s32 v;
    s32 off;

    if (skip != NULL) {
        saved = skip->flags;
        skip->flags |= 0x10;
    }
    if (fx->nframes > 0.0f) {
        v = fx->texidx;
        if (v == gChromeSilverTex || v == gChromeGoldTex) {
            off = -3;
        } else {
            off = -4;
        }
        MBTreeSetAltTex(node, off, v + (s32)fx->frame, 1);
        MBTreeSetAmbientAdd(node, (s32)fx->ambientadd, 1);
    } else {
        MBTreeSetAltTex(node, -1, 0, 1);
        MBTreeSetAmbientAdd(node, 0, 1);
    }
    if (skip != NULL) {
        skip->flags = saved;
    }
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it DmgFxConeAdd saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r28-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
u8 *DmgFxConeAdd(f32 a, f32 b, f32 c, f32 d, void *parent, f32 *pos, s32 alpha) {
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
    obj = (u8 *)MBOX_NewObject((char *)"COLCYL", 0, parent, flags);
    ((mbnode *)obj)->mat[3][0] = pos[0];
    ((mbnode *)obj)->mat[3][1] = pos[1];
    ((mbnode *)obj)->mat[3][2] = pos[2];
    DmgFxNodeUpdate(obj, 1, va, vb, c, d);
    if (flags & 1) {
        MBTreeSetFlags((mbnode *)obj, 1, 0);
    }
    if (alpha > 0) {
        MBTreeSetAlpha((mbnode *)obj, alpha, 0);
    }
    return obj;
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it DmgFxCircleAdd saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r28-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
u8 *DmgFxCircleAdd(f32 a, f32 c, f32 d, void *parent, f32 *pos, s32 alpha) {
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
    obj = (u8 *)MBOX_NewObject((char *)"COLCIR", 0, parent, flags);
    ((mbnode *)obj)->mat[3][0] = pos[0];
    ((mbnode *)obj)->mat[3][1] = pos[1];
    ((mbnode *)obj)->mat[3][2] = pos[2];
    DmgFxNodeUpdate(obj, 1, va, vb, c, d);
    if (flags & 1) {
        MBTreeSetFlags((mbnode *)obj, 1, 0);
    }
    if (alpha > 0) {
        MBTreeSetAlpha((mbnode *)obj, alpha, 0);
    }
    return obj;
}
#pragma pop

void DmgFxConeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d) {
    DmgFxNodeUpdate(obj, flag, a, b, c, d);
}

void DmgFxCircleUpdate(u8 *obj, s32 flag, f32 r) {
    DmgFxNodeUpdate(obj, flag, r, r, 0.0f, 0.0f);
}

#pragma push
typedef struct DmgFxNode {
    f32 mtx[4][4];
    f32 scale[3];
    u8 pad4C[0x60 - 0x4C];
    s32 flags;
    u8 pad64[0x74 - 0x64];
    struct DmgFxNode *parent;
} DmgFxNode;

static inline void nodeSetScale(mbnode *obj, f32 x, f32 y, f32 z) {
    obj->scale[0] = x;
    obj->scale[1] = y;
    obj->scale[2] = z;
}


static inline void nodeSetScalePercent(u8 *obj, f32 xy, f32 z) {
    f32 s;
    f32 t;

    s = xy;
    t = z;
    s *= 0.01;
    t *= 0.01;
    nodeSetScale((mbnode *)obj, s, s, t);
}

static inline void nodeGetParentScale(mbnode *obj, f32 *x, f32 *y, f32 *z) {
    u8 *p;

    *x = 1.0f;
    *y = 1.0f;
    *z = 1.0f;
    for (p = (u8 *)obj->parent; p != NULL; p = (u8 *)((mbnode *)p)->parent) {
        if (((mbnode *)p)->flags & 8) {
            *x *= ((mbnode *)p)->scale[0];
            *y *= ((mbnode *)p)->scale[1];
            *z *= ((mbnode *)p)->scale[2];
        }
    }
}

#define gIdentityMatrix ((u8 *)gIdentityMatrix)
/* needs #pragma optimize_for_size on: without it DmgFxNodeUpdate saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr ; no pragma-free source found */
#pragma optimize_for_size on
/* obj is an mbnode; dividing scale[] through the type adds 3 instructions. */
void DmgFxNodeUpdate(u8 *obj, s32 flag, f32 a, f32 b, f32 c, f32 d) {
    f32 sx;
    f32 sy;
    f32 sz;

    if (obj != NULL) {
        nodeSetScalePercent(obj, a, b);
        if (flag != 0) {
            CopyMat3(gIdentityMatrix, obj);
            WYawMat3(d, obj);
            WPitchMat3(c, obj);
            nodeGetParentScale((mbnode *)obj, &sx, &sy, &sz);
            if (0.0 != sx) {
                *(f32 *)(obj + 0x40) /= sx;
            }
            if (0.0 != sy) {
                *(f32 *)(obj + 0x44) /= sy;
            }
            if (0.0 != sz) {
                *(f32 *)(obj + 0x48) /= sz;
            }
            MBTreeClearFlags((mbnode *)obj, 1, 0);
        } else {
            MBTreeSetFlags((mbnode *)obj, 1, 0);
        }
    }
}
#undef gIdentityMatrix
#pragma pop

/* DmgFxUpdate (Xbox SFX.OBJ, global, 0x5D bytes). The GameCube DOL has no body
 * for it; ProcessEffects has the same code inline. This uncalled copy is
 * compiled here (the linker strips it) because its -1.0 / 0.5 constants must
 * enter the .sdata2 pool between DmgFxNodeUpdate's and DmgFxAdd's: deleting it
 * changes the data. */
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

#pragma push
#define Effects ((u8 *)Effects)

/* needs #pragma optimize_for_size on: without it DmgFxAdd saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r29-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void DmgFxAdd(s32 idx) {
    Effect *p;
    mbnode *obj;
    s32 n;
    s32 flags;
    f32 scale;
    f32 angle;
    f32 r;
    f64 step;

    p = (Effect *)(Effects + idx * 0xF0);
    flags = 0x401808;
    if ((p->flags & 0x20) && p->mindp > (-1.0)) {
        r = acosf(p->mindp);
        n = Round(0.31830988614222805 * (180.0 * r) / 15.0, 180.0, 0.31830988614222805) * 2;
        scale = 0.01 * p->colrad;
        if (n & 1) {
            angle = 0.2617994f;
            p->dmgdebug = (struct mbnode *)MBOX_NewObject((char *)"COLARC", 0, p->node, flags);
            n--;
        } else {
            angle = 0.1308997f;
            p->dmgdebug = (struct mbnode *)MBOX_NewObject(NULL, 0, p->node, flags);
        }
        p->dmgdebug->scale[0] = scale;
        p->dmgdebug->scale[1] = 0.5 * scale;
        p->dmgdebug->scale[2] = scale;
        step = 0.26179938783333334;
        while (n != 0) {
            YawMat3(MBOX_NewObject((char *)"COLARC", 0, p->dmgdebug, flags), angle);
            YawMat3(MBOX_NewObject((char *)"COLARC", 0, p->dmgdebug, flags), -angle);
            n -= 2;
            angle += step;
        }
        return;
    }
    if (p->flags & 0x20) {
        scale = 0.0001f;
    } else {
        scale = 0.01 * p->colrad;
    }
    obj = (mbnode *)MBOX_NewObject((char *)"COLCIR", 0, p->node, flags);
    obj->scale[0] = scale;
    obj->scale[1] = scale;
    obj->scale[2] = scale;
    p->dmgdebug = obj;
}
#undef Effects
#pragma pop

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

#define EffectHeaders (*(LightFxPool *)EffectHeaders)
#define gOneVector (*(Vec3 *)gOneVector)

void SfxSetLight(s32 idx, f32 *color, f32 radius) {
    LightFxPool *data = &EffectHeaders;

    if (idx < 0) {
        return;
    }
    data->effects[idx].lightrad = radius;
    if (color != NULL) {
        data->effects[idx].lightcolor.x = color[0];
        data->effects[idx].lightcolor.y = color[1];
        data->effects[idx].lightcolor.z = color[2];
    } else {
        data->effects[idx].lightcolor.x = gOneVector.x;
        data->effects[idx].lightcolor.y = gOneVector.y;
        data->effects[idx].lightcolor.z = gOneVector.z;
    }
}
#undef EffectHeaders
#undef gOneVector

#pragma push
typedef struct HealFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0xF0 - 0x18];
} HealFxEffect;

#define Effects ((HealFxEffect *)Effects)
/* needs #pragma optimize_for_size on: without it StartHealFx saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartHealFx(u8 *mat, s32 type) {
    s32 ret;
    s32 idx;
    HealFxEffect *p;

    ret = -1;
    if (type >= 0) {
        idx = StartFXSub(type, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            p = &Effects[idx];
            if (mat != NULL) {
                CopyMat3((void *)((s32)mat), (void *)p->node);
            }
        }
    }
    return ret;
}
#undef Effects
#pragma pop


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

#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Death(DeathFxPool *t, s32 snd, s32 flags) {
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

static inline void SfxSetParent_Death(DeathFxPool *t, s32 idx, s32 parent) {
    if (idx >= 0) {
        DeathFxEffect *s = (DeathFxEffect *)((u8 *)&t->slots[0] + idx * sizeof(DeathFxEffect));
        MBNodeSetParent((void *)s->node, (void *)parent);
        if (s->atree != 0) {
            MBTreeSetFlags((void *)*s->atree, 0x10, 0);
        }
    }
}

s32 StartDeathFX(void *node, s32 mode, s32 treeflags) {
    s32 snd;
    s32 idx;
    DeathFxPool *t = (DeathFxPool *)EffectHeaders;

    snd = (mode == 2) ? 0x60 : 0x5F;
    idx = StartFXSub_Death(t, snd, treeflags);

    SfxSetParent_Death(t, idx, (s32)node);
    t->slots[idx].minendtime = 0.5 + gClockTime;
    return idx;
}
#undef EffectHeaders

#pragma push
typedef struct GenHitFxEffect {
    u8 pad_0x0[0x14];
    s32 node;
    u8 pad_0x18[0xF0 - 0x18];
} GenHitFxEffect;

#define EffectHeaders ((u8 *)EffectHeaders)
/* needs #pragma optimize_for_size on: without it StartGenHitFx saves/restores r29-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartGenHitFx(u8 *mat, s32 wad, s32 die) {
    u8 *t = EffectHeaders;
    s32 ret;
    s32 id;
    s32 idx;
    GenHitFxEffect *p;

    ret = -1;
    if (wad < 0) {
        wad = 0;
    }
    if (die != 0) {
        s32 v = ((s32 *)(t + 0xA38))[wad];
        id = v;
        if (v < 0 && (wad < 0 || wad == 1 || wad == 4)) {
            id = 0x1E;
        }
    } else {
        id = ((s32 *)(t + 0xAEC))[wad];
    }
    if (id >= 0) {
        idx = StartFXSub(id, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            p = &((GenHitFxEffect *)(t + 0xBA0))[idx];
            if (mat != NULL) {
                CopyMat3((void *)((s32)mat), (void *)p->node);
            }
        }
    }
    return ret;
}
#undef EffectHeaders
#pragma pop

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

#define EffectHeaders (*(EnemyDeathFxPool *)EffectHeaders)

static inline void SfxSetDamage_EnemyDeath(u8 *base, s32 idx, s32 tf) {
    if (idx >= 0) {
        Effect *mp = (Effect *)(base + idx * 240);
        mp = (Effect *)((u8 *)mp + 2976);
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

/* needs #pragma opt_propagation off: without it StartEnemyDeathFX grows its frame from 56 to 64 bytes, stores the 88 with stwx, swaps r30/r31 and comes out 4 instructions shorter (110 -> 106) ; no pragma-free source found */
#pragma opt_propagation off
s32 StartEnemyDeathFX(f32 *mtx) {
    u8 *base = (u8 *)&EffectHeaders;
    s32 idx;
    f32 *ep;
    EffectHeader *q = (EffectHeader *)base + 88;
    u8 *slot;
    u8 *fxp;
    s32 off;
    s32 node;
    f32 yaw;
    f32 v[5];
    f32 *vp = &v[2];
    u32 flags;

    ep = mtx;
    flags = 0x8C01;
    idx = -1;
    if (q->atree == 0) {
        goto done;
    }
    idx = -1;
    if (q->atree != 0 &&
        (idx = StartFXTree((void *)q->atree, ep + 12, flags, 0x20800, 0.0f)) >= 0) {
        off = idx * 240;
        fxp = base;
        fxp += off;
        /* Effects[idx].node; typed, the code changes (same length) */
        node = *(s32 *)(fxp += 2996);
        MBTreeSetZsortAdd((void *)node, q->zmod, 1);
        MBTreeSetAlpha((void *)(*(s32 *)fxp), q->alpha, 1);
        fxp = base + off;
        ((Effect *)(fxp + 2976))->type = 88;
    }
    v[2] = (f32)(20.0 * ep[8]);
    v[3] = (f32)(20.0 * ep[9]);
    v[4] = (f32)(20.0 * ep[10]);
    if (idx >= 0) {
        Effect *e;
        slot = base + idx * 240;
        slot += 2976;
        e = (Effect *)slot;
        yaw = vp[2];
        yaw = atan2(vp[0], yaw);
        e->vel[0] = vp[0];
        e->vel[1] = vp[1];
        e->vel[2] = vp[2];
        if (e->node != 0) {
            YawMat3(e->node, yaw);
        }
        e->weight = 0.0f;
        e->colrad = 3.0f;
    }
    SfxSetDamage_EnemyDeath(base, idx, 0x100020);
    if (idx >= 0) {
        u8 *r = base + idx * 240;
        ((Effect *)(r + 2976))->fxmorph = 89;
        ((Effect *)(r + 2976))->fxmorph2 = -1;
        ((Effect *)(r + 2976))->flags |= 0x4000;
        ((Effect *)(r + 2976))->morphtime = 3.0f;
    }
done:
    return idx;
}
#undef EffectHeaders
#pragma pop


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

#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_EnemyAtk(s32 type, s32 pos, s32 flags, s32 treeflags) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 idx = -1;
    GenFxHeader *entry;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->entries[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = type;
        }
    }
    return idx;
}

s32 StartEnemyAtkFX(f32 *pos, s32 index) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;

    if (t->entries[index + 0x56].atree == 0) {
        return -1;
    }
    return StartFXSub_EnemyAtk(index + 0x56, (s32)pos, 0, 0x800);
}
#undef EffectHeaders


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Gen(s32 type, s32 pos, s32 flags, s32 treeflags) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 idx = -1;
    GenFxHeader *entry;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->entries[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = type;
        }
    }
    return idx;
}

s32 StartGenFX(f32 *pos, s32 n) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 result;
    s32 i;

    if (n < 1 || n > 3) {
        return -1;
    }
    i = n - 1;
    if (t->entries[i + 0x51].atree == 0) {
        return -1;
    }
    result = StartFXSub_Gen(n + 0x50, (s32)pos, 0, 0x800);
    return result;
}
#undef EffectHeaders


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Gem(GenFxPool *t, s32 id, s32 pos, s32 flags, s32 treeflags) {
    s32 idx = -1;
    GenFxHeader *entry;

    if (id < 0 || id >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", id);
        return -1;
    }
    entry = (GenFxHeader *)t + id;
    if (entry->atree) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = id;
        }
    }
    return idx;
}

s32 StartGemFX(f32 *pos, s32 gem) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 flags = 0x80880;

    if (gem == 0x400) {
        return StartFXSub_Gem(t, 0x4F, (s32)pos, 0, flags);
    }
    if (gem == 0x100) {
        return StartFXSub_Gem(t, 0x4E, (s32)pos, 0, flags);
    }
    return StartFXSub_Gem(t, gem + 0x45, (s32)pos, 0, flags);
}
#undef EffectHeaders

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

#define EffectHeaders ((u8 *)EffectHeaders)
#define gYAxis (*(BagFxVec *)gYAxis)

typedef struct {
    u32 atree;
    s32 zmod;
    s32 alpha;
} BagFxHeader;

typedef struct {
    BagFxHeader info[0xDA]; /* EffectHeaders[] */
    u8 padA38[0xBA0 - 0xA38];
    BagFxEffect entries[1];
} BagFxPool;

static inline s32 StartFXSub_Bag(BagFxPool *data, s32 sound, s32 pos, s32 flags, s32 treeflags, f32 vol) {
    BagFxHeader *snd = &data->info[sound];
    s32 idx = -1;
    u32 handle = snd->atree;

    if (handle != 0) {
        idx = StartFXTree((void *)handle, (f32 *)pos, flags, treeflags, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, snd->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, snd->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetPhysics_Bag(BagFxEffect *entries, s32 idx, f32 *pos, f32 *rot, f32 x, f32 y) {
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

s32 StartBagFX(f32 *origin, struct Item *item, f32 scale) {
    BagFxPool *data = (BagFxPool *)EffectHeaders;
    f32 spd = 50.0f;
    f32 tm = 1.0f;
    s32 idx;
    f32 unused[1];
    f32 pos[4];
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
    idx = StartFXSub_Bag(data, 0x44, (s32)origin, 0x200004, 0, 3.0f);
    if (idx >= 0) {
        data->entries[idx].fxhit = 0x45;
        data->entries[idx].hit_audio = 0;
        data->entries[idx].wall_sound = 0;
    }
    SfxSetPhysics_Bag(data->entries, idx, pos, (f32 *)&rot, spd, tm);
    data->entries[idx].additem = (s32)item;
    return idx;
}
#undef EffectHeaders
#undef gYAxis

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

#define EffectHeaders (*(EnterFxPool *)EffectHeaders)

static inline s32 StartFXSub_Enter(s32 pos, s32 flags, s32 state) {
    EnterFxPool *data = &EffectHeaders;
    EnterFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}

s32 StartEnterFX(f32 *pos) {
    s32 flags = 0x80880;
    s32 idx = StartFXSub_Enter((s32)pos, flags, 0x43);
    return idx;
}
#undef EffectHeaders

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

#define EffectHeaders (*(BlockFxPool *)EffectHeaders)


static inline void SfxSetParent_Block(BlockFxPool *t, s32 idx, s32 parent) {
    if (idx >= 0) {
        BlockFxEffect *s = (BlockFxEffect *)((u8 *)&t->ents[0] + idx * sizeof(BlockFxEffect));
        MBNodeSetParent((void *)s->node, (void *)parent);
        if (s->atree != NULL) {
            MBTreeSetFlags((void *)s->atree->obj, 0x10, 0);
        }
    }
}

static inline void blockFxAttachToPlayer(BlockFxPool *t, s32 idx, s32 player) {
    if (idx >= 0) {
        MBTreeSetColor((void *)t->ents[idx].node, class_color[gPlayers[player].class_id], 1);
        MBTreeSetAlpha((void *)t->ents[idx].node, 0x40, 1);
        SfxSetParent_Block(t, idx, (s32)gPlayers[player].node);
    }
}

static inline s32 StartFXSubHeader_Block(BlockFxPool *t, BlockFxHeader *entry, s32 snd, s32 flags, f32 f) {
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

static inline s32 StartFXSub_Block(BlockFxPool *t, s32 snd, s32 flags, f32 f) {
    BlockFxHeader *entry;

    if (snd < 0 || snd >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", snd);
        return -1;
    }
    entry = (BlockFxHeader *)t + snd;
    return StartFXSubHeader_Block(t, entry, snd, flags, f);
}

s32 StartBlockFX(s32 player, f32 f) {
    BlockFxPool *data = &EffectHeaders;
    s32 flags = 0x80980;
    s32 idx = StartFXSub_Block(data, 0x42, flags, f);

    blockFxAttachToPlayer(data, idx, player);
    return idx;
}
#undef EffectHeaders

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
    s32 types[4];
    s32 mainType;
} ComboFxColorTable;

#define fw_color (*(ComboFxColorTable *)fw_color)
#define EffectHeaders (*(ComboFxPool *)EffectHeaders)
#define gOneVector (*(ComboFxVec *)gOneVector)


static inline s32 StartFXSub_Combo(ComboFxPool *data, s32 pos, s32 sound, s32 flags) {
    s32 idx = -1;
    ComboFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetLight_Combo(ComboFxPool *data, s32 idx, ComboFxVec *pos) {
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

static inline s32 comboFxType(ComboFxColorTable *t, s32 n) {
    return t->types[n];
}

static inline ComboFxVec *comboFxLightColor(ComboFxColorTable *t, s32 n) {
    return (ComboFxVec *)((f32 (*)[3])t->vecs)[t->vecIdx[n]];
}

s32 StartComboFX(f32 *pos, s32 classId, s32 partnerClass) {
    s32 idx2;
    s32 flags;
    ComboFxColorTable *tbl = &fw_color;
    ComboFxPool *data = &EffectHeaders;
    s32 idx = -1;

    if (partnerClass >= 0) {
        flags = 0x80980;
        idx = StartFXSub_Combo(data, (s32)pos, tbl->mainType, flags);
        if (idx >= 0) {
            MBTreeSetColor((void *)data->entries[idx].node, class_color[partnerClass], 1);
            MBTreeSetAmbientAdd((void *)data->entries[idx].node, 0x1FF, 1);
            SfxSetLight_Combo(data, idx, comboFxLightColor(tbl, partnerClass));
        }
    }
    if (classId >= 0) {
        flags = 0x400880;
        idx2 = StartFXSub_Combo(data, (s32)pos, comboFxType(tbl, classId), flags);
        idx = idx2;
        if (idx2 >= 0) {
            MBTreeSetAmbientAdd((void *)data->entries[idx].node, 0x1FF, 1);
        }
    }
    return idx;
}
#undef fw_color
#undef EffectHeaders
#undef gOneVector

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

#define EffectHeaders (*(LevelUpFxPool *)EffectHeaders)

static inline s32 StartFXSub_LevelUp(s32 pos, s32 sound, s32 flags) {
    LevelUpFxPool *data = &EffectHeaders;
    s32 idx = -1;
    LevelUpFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}
s32 StartLevelUpFX(s32 pos, s32 classId) {
    s32 idx = StartFXSub_LevelUp(pos, gLevelUpFx[classId], 0x880800);
    return idx;
}
#undef EffectHeaders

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
    s32 shieldid[16];  /* shield fx type per magic type */
} ShieldFxColorTable;

#define fw_color (*(ShieldFxColorTable *)fw_color)
#define gOneVector (*(ShieldFxVec *)gOneVector)
#define EffectHeaders (*(ShieldFxPool *)EffectHeaders)

typedef struct {
    u8 *node; /* Effect.node (view based at Effect+0x14) */
    u8 pad4[0xF0 - 0x4];
} ShieldFxNodeSlot;

#define SHIELD_ENTRIES(data) ((ShieldFxEffect *)((u8 *)(data) + 0xBA0))
#define SHIELD_NODES(data) ((ShieldFxNodeSlot *)((u8 *)(data) + 0xBB4))

static inline s32 StartFXMissile_Shield(ShieldFxPool *data, s32 sound, s32 pos, s32 flags, f32 vol, s32 vel, s32 be,
                                s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, (f32 *)pos, flags, 0x800, vol);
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

static inline void SfxSetPhysicsEnt_Shield(ShieldFxEffect *ent, f32 vol) {
    ent->weight = 0.0f;
    if (vol >= 0.0) {
        ent->colrad = vol;
    }
}

static inline void SfxSetPhysics_Shield(ShieldFxPool *data, s32 idx, f32 vol) {
    ShieldFxEffect *ent;

    if (idx >= 0) {
        ent = &((ShieldFxEffect *)((u32)data + 0xBA0))[idx];
        SfxSetPhysicsEnt_Shield(ent, vol);
    }
}

static inline f64 clamp_Shield(f64 x, f64 lo, f64 hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline void SfxSetDamage_Shield(ShieldFxPool *data, s32 idx, u32 flags, s32 owner, f32 damage, f32 radius) {
    ShieldFxEffect *ent;

    if (idx >= 0) {
        ent = &SHIELD_ENTRIES(data)[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = damage;
        ent->damagetype = flags;
        ent->damageradius = radius;
        ent->damagedelay = 0.0f;
        ent->owner = owner + 1;
    }
}

static inline void ScaleFXEnt_Shield(ShieldFxEffect *ent, f32 scale, f32 y) {
    if ((u32)ent->node != 0) {
        MBTreeSetFlags((mbnode *)ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = y;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void ScaleFX_Shield(ShieldFxPool *data, s32 idx, f32 scale, f32 y) {
    ShieldFxEffect *ent = &((ShieldFxEffect *)((u32)data + 0xBA0))[idx];

    ScaleFXEnt_Shield(ent, scale, y);
}

static inline void setNodeFlags_Shield(ShieldFxPool *data, s32 idx, s32 flag) {
    MBTreeSetFlags((mbnode *)SHIELD_NODES(data)[idx].node, flag, 1);
}

static inline void setLightColor_Shield(ShieldFxPool *data, s32 idx, ShieldFxVec *pos) {
    ((ShieldFxEffect *)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

static inline void SfxSetLight_Shield(ShieldFxPool *data, s32 idx, ShieldFxVec *pos, f32 v10) {
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            setLightColor_Shield(data, idx, pos);
        } else {
            setLightColor_Shield(data, idx, &gOneVector);
        }
    }
}

/* needs #pragma optimize_for_size on: without it StartShieldFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and schedules the prologue differently ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartShieldFX(f32 *pos, s32 flags, s32 owner, f32 damage, f32 radius) {
    f32 scale = (1.0 / 12.0) * radius;
    u32 type = flags & 0xF;
    ShieldFxColorTable *tbl = &fw_color;
    ShieldFxPool *data = &EffectHeaders;
    s32 idx;
    ShieldFxVec *vecs;

    idx = StartFXMissile_Shield(data, tbl->shieldid[flags & 0xF], (s32)pos, 0x13A, 3.0f, 0, 0, 0, 0);
    SfxSetPhysics_Shield(data, idx, radius);
    SfxSetDamage_Shield(data, idx, flags, owner, damage, radius);
    scale = clamp_Shield(scale, 0.33, 1.0);
    ScaleFX_Shield(data, idx, scale, 1.0f);
    setNodeFlags_Shield(data, idx, 0x90800);
    vecs = tbl->vecs;
    SfxSetLight_Shield(data, idx, &vecs[tbl->vecIdx[type]], 1.5 * radius);
    return idx;
}
#undef fw_color
#undef gOneVector
#undef EffectHeaders
#pragma pop

#pragma push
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

#define EffectHeaders (*(MagicHealFxPool *)EffectHeaders)

static inline s32 StartFXSub_MagicHeal(s32 pos, s32 flags, s32 state) {
    MagicHealFxPool *data = &EffectHeaders;
    MagicHealFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((mbnode *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((mbnode *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}

static inline f32 clampScaleToOne(f32 s) {
    if (s > 1.0) {
        s = 1.0f;
    }
    return s;
}

/* needs #pragma opt_lifetimes off: without it StartMagicHealFX computes the effect address in r4 and copies it to r27 instead of reusing r27 for both values of view ; no pragma-free source found */
#pragma opt_lifetimes off
s32 StartMagicHealFX(f32 *pos, f32 scale) {
    MagicHealFxPool *data = &EffectHeaders;
    f32 s = 0.03125 * scale;
    s32 idx = StartFXSub_MagicHeal((s32)pos, 0x880, 0x33);
    MagicHealFxPool *view;
    MagicHealFxNode *obj;

    s = clampScaleToOne(s);
    view = (MagicHealFxPool *)((u8 *)data + idx * sizeof(MagicHealFxEffect));
    obj = view->ents[0].node;
    view = (MagicHealFxPool *)view->ents;
    if (obj != NULL) {
        MBTreeSetFlags((mbnode *)obj, 8, 0);
        ((MagicHealFxEffect *)view)->node->scale_x = s;
        ((MagicHealFxEffect *)view)->node->scale_y = s;
        ((MagicHealFxEffect *)view)->node->scale_z = s;
    }
    return idx;
}
#undef EffectHeaders
#pragma pop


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

#define EffectHeaders (*(MagicPlayerFxPool *)EffectHeaders)

static inline s32 StartFXSub_MagicPlayer(s32 pos, s32 flags, s32 state) {
    MagicPlayerFxPool *data = &EffectHeaders;
    MagicPlayerFxHeader *sub = &data->sub;
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = state;
        }
    }
    return idx;
}

s32 StartMagicPlayerFX(f32 *pos) {
    s32 flags = 0x880;
    s32 idx = StartFXSub_MagicPlayer((s32)pos, flags, 0x22);
    return idx;
}
#undef EffectHeaders

#pragma push
typedef struct ThrowMagicFxVec {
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
    s32 magicid[5];
    s32 throwid[16];
    u8 padDF0[0xE10 - 0xDF0];
    ThrowMagicFxVec pyr;    /* +0xE10 throw pyr velocity */
} ThrowMagicFxColorTable;

#define fw_color (*(ThrowMagicFxColorTable *)fw_color)
#define gOneVector (*(ThrowMagicFxVec *)gOneVector)
#define EffectHeaders (*(ThrowMagicFxPool *)EffectHeaders)

static inline s32 StartFXSub_ThrowMagic(ThrowMagicFxPool *data, s32 id, s32 pos) {
    s32 idx = -1;
    ThrowMagicFxHeader *def;

    if (id < 0 || id >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", id);
        idx = -1;
    } else {
        def = &data->defs[id];
        if (def->atree != 0) {
            idx = StartFXTree((void *)def->atree, (f32 *)pos, 0x20010E, 0x800, 0.667f);
            if (idx >= 0) {
                MBTreeSetZsortAdd((mbnode *)data->entries[idx].node, def->zmod, 1);
                MBTreeSetAlpha((mbnode *)data->entries[idx].node, def->alpha, 1);
                data->entries[idx].type = id;
            }
        }
    }
    return idx;
}

static inline void SfxSetPhysics_ThrowMagic(ThrowMagicFxEffect *entries, s32 idx, ThrowMagicFxVec *pos, ThrowMagicFxVec *vel, f32 vol) {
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

static inline void SfxSetHit_ThrowMagic(ThrowMagicFxEffect *entries, s32 idx, s32 sound, s32 hitAudio) {
    ThrowMagicFxEffect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        ent->fxhit = sound;
        ent->hit_audio = hitAudio;
        ent->wall_sound = hitAudio;
    }
}

static inline void SfxSetDamage_ThrowMagic(ThrowMagicFxEffect *entries, s32 idx, s32 flags, s32 owner, f32 damage, f32 radius) {
    ThrowMagicFxEffect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        if ((flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = damage;
        ent->damagetype = flags;
        ent->damageradius = radius;
        ent->damagedelay = 0.0f;
        ent->owner = owner + 1;
    }
}

static inline void SfxSetLight_ThrowMagic(ThrowMagicFxPool *data, s32 idx, ThrowMagicFxVec *pos, f32 scale) {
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

/* needs #pragma optimize_for_size on: without it StartThrowMagicFX saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr (167 -> 171 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartThrowMagicFX(f32 *src, ThrowMagicFxVec *pos, u32 flags, s32 owner, s32 hitAudio, f32 vol, f32 damage, f32 radius) {
    ThrowMagicFxColorTable *tbl = &fw_color;
    ThrowMagicFxPool *data = &EffectHeaders;
    int idx;
    f32 scale = (f32)(0.03125 * radius) > 1.0 ? 1.0f : (f32)(0.03125 * radius);
    s32 type;

    type = flags & 0xF;
    idx = StartFXSub_ThrowMagic(data, tbl->throwid[(u8)flags & 0xF], (s32)src);
    SfxSetPhysics_ThrowMagic(data->entries, idx, pos, &tbl->pyr, vol);
    SfxSetHit_ThrowMagic(data->entries, idx, tbl->magicid[type], hitAudio);
    SfxSetDamage_ThrowMagic(data->entries, idx, flags, owner, damage, radius);
    data->entries[idx].hitscale = scale;
    SfxSetLight_ThrowMagic(data, idx, &(*(ThrowMagicFxVec (*)[8])tbl->vecs)[tbl->vecIdx[type]], radius);
    return idx;
}
#undef fw_color
#undef gOneVector
#undef EffectHeaders
#pragma pop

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
    s32 magicid[16];
} MagicFxColorTable;


#define gOneVector (*(MagicFxVec *)gOneVector)

#define fw_color (*(MagicFxColorTable *)fw_color)
#define gOneVector (*(MagicFxVec *)gOneVector)
#define EffectHeaders (*(MagicFxPool *)EffectHeaders)

static inline s32 StartFXMissile_Magic(MagicFxPool *data, s32 sound, s32 pos, s32 flags) {
    s32 idx = StartFXSub(sound, (f32 *)pos, flags, 0x800, 0.0f);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics(idx, 0, 0, 0.0f, 0.0f);
    data->entries[idx].fxhit = 0;
    data->entries[idx].hit_audio = 0;
    data->entries[idx].wall_sound = 0;
    return idx;
}

static inline void SfxSetDamage_Magic(MagicFxPool *data, s32 idx, u32 flags, s32 owner, f32 damage, f32 radius) {
    MagicFxEffect *ent;

    if (idx >= 0) {
        ent = &((MagicFxEffect *)((u8 *)(data) + 0xBA0))[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = damage;
        ent->damagetype = flags;
        ent->damageradius = radius;
        ent->damagedelay = 0.0f;
        ent->owner = owner + 1;
    }
}

static inline void ScaleFX_Magic(MagicFxPool *data, s32 idx, f32 scale, f32 y) {
    MagicFxEffect *ent = &((MagicFxEffect *)((u32)data + 0xBA0))[idx];

    if ((u32)ent->node != 0) {
        MBTreeSetFlags((mbnode *)ent->node, 8, 0);
        *(f32 *)(ent->node + 0x40) = scale;
        *(f32 *)(ent->node + 0x44) = y;
        *(f32 *)(ent->node + 0x48) = scale;
    }
}

static inline void setLightColor_Magic(MagicFxPool *data, s32 idx, MagicFxVec *pos) {
    ((MagicFxEffect *)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

/* needs #pragma optimize_for_size on: without it StartMagicFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and schedules the prologue differently ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartMagicFX(f32 *origin, s32 flags, s32 owner, f32 damage, f32 radius) {
    f32 scale = 0.03125 * radius;
    u32 type = flags & 0xF;
    MagicFxColorTable *tbl = &fw_color;
    MagicFxPool *data = &EffectHeaders;
    s32 idx;
    MagicFxVec *vecs;
    MagicFxVec *pos;

    idx = StartFXMissile_Magic(data, tbl->magicid[flags & 0xF], (s32)origin, 0x12A);
    SfxSetDamage_Magic(data, idx, flags, owner, damage, radius);
    if (scale > 1.0) {
        scale = 1.0f;
    }
    ScaleFX_Magic(data, idx, scale, scale);
    vecs = tbl->vecs;
    pos = &vecs[tbl->vecIdx[type]];
    if (idx >= 0) {
        data->entries[idx].lightrad = 1.5 * radius;
        if (pos != NULL) {
            setLightColor_Magic(data, idx, pos);
        } else {
            setLightColor_Magic(data, idx, &gOneVector);
        }
    }
    return idx;
}
#undef gOneVector
#undef fw_color
#undef gOneVector
#undef EffectHeaders
#pragma pop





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

static inline s32 StartFXMissile_Suicide(SuicideFxPool* data, s32 sound, f32* pos, s32 flags, s32 be, s32 cc, s32 d0)
{
    s32 idx = StartFXSub(sound, pos, flags, 0x800, 0.0f);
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

static inline void ScaleFX_Suicide(SuicideFxPool* data, s32 idx, f32 scale, f32 y)
{
    SuicideFxEffect* ent = &((SuicideFxEffect*)((u32)data + 0xBA0))[idx];

    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        ((mbnode *)ent->node)->scale[0] = scale;
        ((mbnode *)ent->node)->scale[1] = y;
        ((mbnode *)ent->node)->scale[2] = scale;
    }
}

static inline void setLightColor_Suicide(SuicideFxPool* data, s32 idx, SuicideFxVec* pos)
{
    ((SuicideFxEffect*)((u32)data + 0xBA0))[idx].lightcolor.x = pos->x;
    data->entries[idx].lightcolor.y = pos->y;
    data->entries[idx].lightcolor.z = pos->z;
}

static inline void SfxSetLight_Suicide(SuicideFxPool* data, s32 idx, SuicideFxVec* pos, f32 v10)
{
    if (idx >= 0) {
        data->entries[idx].lightrad = v10;
        if (pos != NULL) {
            setLightColor_Suicide(data, idx, pos);
        } else {
            setLightColor_Suicide(data, idx, (SuicideFxVec*)gOneVector);
        }
    }
}

typedef enum SuicideDmgFlags { SUICIDE_DMGF_NONE = 0, SUICIDE_DMGF_ALL = 0x7FFFFFFF } SuicideDmgFlags;

static inline void SfxSetDamage_Suicide(SuicideFxPool* data, s32 idx, SuicideDmgFlags flags, s32 owner, f32 damage, f32 radius)
{
    SuicideFxEffect* ent;

    if (idx >= 0) {
        ent = &((SuicideFxEffect*)((u8*)(data) + 0xBA0))[idx];
        if ((flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = damage;
        ent->damagetype = flags;
        ent->damageradius = radius;
        ent->damagedelay = 0.0f;
        ent->owner = owner + 1;
    }
}

static inline void ScaleFX_Suicide2(SuicideFxPool* data, s32 idx, f32 scale, f32 y)
{
    SuicideFxEffect* ent = &((SuicideFxEffect*)((u8*)data + 0xBA0))[idx];
    if ((u32)ent->node != 0) {
        MBTreeSetFlags(ent->node, 8, 0);
        ((mbnode *)ent->node)->scale[0] = scale;
        ((mbnode *)ent->node)->scale[1] = y;
        ((mbnode *)ent->node)->scale[2] = scale;
    }
}

static inline s32 StartFXSub_ExpRing(f32* pos)
{
    s32 idx = StartFXSub(28, pos, (0, 0), 0x800, 0.0f);
    return idx;
}

static inline s32 StartFXSub_Suicide(SuicideFxPool* data, f32* pos)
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

static inline void nodeMoveY_Suicide(SuicideFxPool* data, s32 idx, f64 dy)
{
    ((mbnode *)data->entries[idx].node)->mat[3][1] += dy;
}

static inline void SfxSetMorph_Suicide(SuicideFxPool* data, s32 idx, s32 c0, s32 c2, f32 v74)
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
    SuicideFxPool* data = (SuicideFxPool*)EffectHeaders;
    s32 idx;
    s32 ret;
    u8* ha;
    u8* poolBytes;
    s32 ro;

    if (gCurWorldIdx == 11 || gCurWorldIdx == 7) {
        idx = StartFXMissile_Suicide(data, 25, pos, 43, 0, 4, 0);
        ret = idx;
        SfxSetDamage_Suicide(data, idx, 0x800, -1, dmg, 7.5f);
        nodeMoveY_Suicide(data, idx, -1.0);
        SfxSetMorph_Suicide(data, idx, 26, 27, 2.0f);
        ScaleFX_Suicide(data, idx, 2.5f, 1.0f);
    } else {
        f32 rad = 10.0f;
        ret = StartFXSub_Suicide(data, pos);
        if (ret < 0) {
            return -1;
        }
        ro = ret * 240;
        /* ha + idx*240 is Effects[idx].hit_audio (EffectHeaders + 0xBA0 + 0xCC), also used
         * below; written through Effect, the code changes */
        ha = (poolBytes = (u8*)data) + 3180;
        *(s32*)(ha + ro) = 4;
        SfxSetDamage_Suicide(data, ret, 0x421, -1, dmg, 6.0f);
        ScaleFX_Suicide(data, ret, 1.0f, 1.0f);
        idx = StartFXSub_ExpRing(pos);
        if (idx < 0) {
            idx = -1;
        } else {
            SfxSetPhysics(idx, (f32*)0, (f32*)0, 0.0f, 0.0f);
            data->entries[idx].fxhit = 0;
            *(s32*)(ha + idx * 240) = 0;
            data->entries[idx].wall_sound = 0;
        }
        ScaleFX_Suicide2(data, idx, 1.2f, 1.2f);
        SfxSetLight_Suicide(data, ret, &tbl->vecs[0], 2.0 * rad);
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

#define FamiliarSpit ((struct atreeheader* *)FamiliarSpit)


/* ps2/ml_fmath.c; see the note at gOneVector. */
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern void PitchMat3(f32* matrix, f32 angle);
extern void RollMat3(f32* matrix, f32 angle);
extern f32 NormalVector2D(f32* vector);
struct Critter;
extern void ReflectVector(f32* vector, f32* normal, f32* out);
extern s32 RandInt(s32 limit);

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


extern s32 sGoodWizObjHack;
#undef FamiliarSpit

#pragma push
typedef struct {
    f32 x, y, z;
} ExplosionFxVec;

typedef struct {
    u8 pad0[0x18];
    ExplosionFxVec vecs[8];
} ExplosionFxColorTable;


static inline s32 StartFXMissile_i(s32 sound, f32 *pos, s32 flags, f32 vol, f32 *vel, s32 be, s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, pos, flags, 0x800, vol);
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
    EffectPage *view = (EffectPage *)((u8 *)EffectHeaders + idx * 240);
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
    h = &EffectHeaders[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, vol)) >= 0) {
        MBTreeSetZsortAdd(Effects[idx].node, h->zmod, 1);
        MBTreeSetAlpha(Effects[idx].node, h->alpha, 1);
        Effects[idx].type = (fx_type)type;
    }
    return idx;
}
/* needs #pragma optimize_for_size on: without it StartExplosion saves f23-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr (343 -> 357 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartExplosion(u8 *obj, s32 type, f32 damage)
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
    ret = StartFXMissile_i(sound, (f32 *)(obj + 0x30), 0x2B, 0.0f, (f32 *)0, 0, 4, 0);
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
    SfxSetDamage_i(ret, flags, 0, damage, scale, 0.0f);
    if (gCurWorldIdx == 0xA && type == 0x18) {
        f32 vec[4]; /* 4 floats like the engine's vectors; with vec[3] the stack layout changes */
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
            idx = StartFXMissile_i(0, (f32 *)(obj + 0x30), 0x10020000, vol, vec, -1, -1, -1);
            if (idx >= 0) {
                Effects[idx].damageradius = 6.0f;
                Effects[idx].hitcount = 180;
                MBPsysFlame(0, (s32)Effects[idx].node, (f32 *)gNegZAxis, vol, 0.5f, 2.0f);
            }
        }
    }
    return ret;
}
#pragma pop

#pragma push
typedef struct FamiliarFxVec {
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
#define EffectHeaders (*(FamiliarFxPool *)EffectHeaders)
typedef struct {
    s32 index;    /* Player.index */
    s32 class_id; /* Player.class_id */
    u8 pad8[0x335C - 8];
} FamiliarFxPlayer;

static inline void SfxSetPhysics_Familiar(FamiliarFxEffect *entries, s32 idx, FamiliarFxVec *pos, f32 a0) {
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

static inline void SfxSetDamage_Familiar(FamiliarFxEffect *entries, s32 idx, u32 flags, s32 owner, f32 damage) {
    FamiliarFxEffect *ent;

    if (idx >= 0) {
        ent = &entries[idx];
        if ((s32)(flags & 0xF) >= 5) {
            flags &= ~0xC;
        }
        ent->damage = damage;
        ent->damagetype = flags;
        ent->damagedelay = ent->damageradius = 0.0f;
        ent->owner = owner + 1;
    }
}

static inline void SfxSetLight_Familiar(FamiliarFxPool *data, s32 idx, FamiliarFxVec *pos) {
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

/* needs #pragma optimize_for_size on: without it StartFamiliarFireBall saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and hoists the fw_color/EffectHeaders address loads into the prologue ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartFamiliarFireBall(s32 type, s32 owner, f32 *origin, f32 *dir, f32 scale, f32 damage, f32 weight) {
    FamiliarFxColorTable *tbl = &fw_color;
    FamiliarFxPool *data = &EffectHeaders;
    s32 idx;
    f32 p[3];
    FamiliarFxVec *vecs;

    idx = StartFXTree((void *)FamiliarSpit[type], origin, 0x101000E, 0x880, 3.0f);
    if (idx < 0) {
        return -1;
    }
    p[0] = dir[0] * scale;
    p[1] = dir[1] * scale;
    p[2] = dir[2] * scale;
    SfxSetPhysics_Familiar(data->entries, idx, (FamiliarFxVec *)p, weight);
    SfxSetDamage_Familiar(data->entries, idx, tbl->flags[type], owner, damage);
    vecs = tbl->vecs;
    SfxSetLight_Familiar(data, type, &vecs[tbl->vecIdx[gPlayers[owner].class_id]]);
    return idx;
}
#undef fw_color
#undef gOneVector
#undef EffectHeaders
#undef FamiliarSpit
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 playEntry(s32 type, s32 pos, s32 flags, s32 treeflags) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 idx = -1;
    GenFxHeader *entry;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->entries[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = type;
        }
    }
    return idx;
}

s32 StartFXNoLoop(s32 type, f32 *pos) {
    return playEntry(type, (s32)pos, 0, 0x800);
}
#undef EffectHeaders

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

#define EffectHeaders (*(MissileFxPool *)EffectHeaders)

static inline s32 StartFXSub_Missile(s32 sound, s32 pos, s32 flags, f32 vol) {
    MissileFxPool *data = &EffectHeaders;
    s32 idx = -1;
    MissileFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, flags, 0x800, vol);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetPhysics_Missile(MissileFxPool *data, s32 idx, f32 *pos) {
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

static inline void SfxSetHit_Missile(MissileFxPool *data, s32 idx, s16 a, s32 b, s32 c) {
    data->ents[idx].fxhit = a;
    data->ents[idx].hit_audio = b;
    data->ents[idx].wall_sound = c;
}

s32 StartFXMissile(s32 sound, s32 origin, f32 *vel, s32 flags, s32 fxhit, s32 hitAudio, s32 wallSound, f32 vol) {
    MissileFxPool *data = &EffectHeaders;
    s32 idx = StartFXSub_Missile(sound, origin, flags, vol);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics_Missile(data, idx, vel);
    SfxSetHit_Missile(data, idx, fxhit, hitAudio, wallSound);
    return idx;
}
#undef EffectHeaders

#include "common.h"


void SfxSetHitTarget(s32 idx, struct mbnode *target, f32 weight) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->targetnode = target;
    entry->weight = weight;
    entry->flags |= 0x40000000;
}

void SfxSetOwner(s32 idx, s32 owner) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->owner = (s16)owner;
}

void SfxSetMorph(s32 idx, s32 morph, s32 morph2, f32 time) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->fxmorph = (s16)morph;
    entry->fxmorph2 = (s16)morph2;
    entry->flags |= 0x4000;
    entry->morphtime = time;
}

#pragma push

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

/* needs #pragma optimize_for_size on: without it SfxSetStreak saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r29-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetStreak(s32 idx, s32 tex, s32 color, s32 alpha, f32 scale, f32 fwdmul) {
    StreakSetEffect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->flags |= 0x40000;
    entry->streak = MBNewPoly(0, 4, tex, 0);
    if (entry->streak != NULL) {
        MBPolyInstSetColorAlpha(entry->streak, color, alpha);
    }
    entry->streakfwdmul = fwdmul;
    if (scale > 0.0) {
        entry->streakscale = scale;
    } else {
        entry->streakscale = entry->colrad;
    }
}
#undef Effects
#pragma pop

#pragma push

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

/* needs #pragma optimize_for_size on: without it SfxSetPhysics saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r29-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetPhysics(s32 idx, f32 *vel, f32 *pyrvel, f32 weight, f32 colrad) {
    PhysicsSetEffect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    if (vel != NULL) {
        f32 z = vel[2];
        f32 angle = atan2(vel[0], z);
        entry->vel[0] = vel[0];
        entry->vel[1] = vel[1];
        entry->vel[2] = vel[2];
        if (entry->node != NULL) {
            YawMat3(entry->node, angle);
        }
    }
    if (pyrvel != NULL) {
        entry->pyrvel[0] = pyrvel[0];
        entry->pyrvel[1] = pyrvel[1];
        entry->pyrvel[2] = pyrvel[2];
    }
    if (weight >= 0.0) {
        entry->weight = weight;
    }
    if (colrad >= 0.0) {
        entry->colrad = colrad;
    }
}
#undef Effects
#pragma pop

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

void SfxSetDamage(s32 idx, s32 type, s32 owner, f32 damage, f32 radius, f32 delay) {
    DamageSetEffect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    if ((type & 0xF) >= 5) {
        type &= ~0xC;
    }
    entry->damage = damage;
    entry->damagetype = type;
    entry->damageradius = radius;
    entry->damagedelay = delay;
    entry->owner = (s16)owner;
}

void SfxSetHit(s32 idx, s32 fxhit, s32 hitAudio, s32 wallSound) {
    DamageSetEffect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->fxhit = (s16)fxhit;
    entry->hit_audio = hitAudio;
    entry->wall_sound = wallSound;
}
#undef Effects

#pragma push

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


/* needs #pragma optimize_for_size on: without it SfxSetMat saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetMat(s32 idx, u8 *mat, f32 *pos) {
    MatSetEffect *entry;

    if (idx >= 0) {
        entry = &Effects[idx];
        if (mat != NULL) {
            CopyMat3((void *)((s32)mat), (void *)((s32)entry->node));
        }
        if (pos != NULL) {
            entry->node->pos_x = pos[0];
            entry->node->pos_y = pos[1];
            entry->node->pos_z = pos[2];
        }
    }
}
#undef Effects
#pragma pop

typedef struct ParentSetEffect {
    /* 0x00 */ u8 unk_0x0[0x14];
    /* 0x14 */ s32 node;
    /* 0x18 */ s32 *atree;
    /* 0x1C */ u8 unk_0x1C[0xD4];
} ParentSetEffect;

#define Effects ((ParentSetEffect *)Effects)


void SfxSetParent(s32 idx, void *parent) {
    ParentSetEffect *entry;

    if (idx >= 0) {
        entry = &Effects[idx];
        MBNodeSetParent((void *)entry->node, parent);
        if (entry->atree != NULL) {
            MBTreeSetFlags((void *)*entry->atree, 0x10, 0);
        }
    }
}
#undef Effects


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

#define EffectHeaders (*(WallHitFxPool *)EffectHeaders)
static inline s32 StartFXSub_WallHit(s32 pos, s32 sound, s32 flags) {
    WallHitFxPool *data = &EffectHeaders;
    s32 idx = -1;
    WallHitFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->ents[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->ents[idx].node, sub->alpha, 1);
            data->ents[idx].type = sound;
        }
    }
    return idx;
}

s32 AddWallHitCol(f32 *pos, u32 flags) {
    s32 idx = StartFXSub_WallHit((s32)pos, gWallHitFx[flags & 0xF], 0x880);
    AudioEffect(5, pos);
    return idx;
}
#undef EffectHeaders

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
#define EffectHeaders (*(PlayerHitFxPool *)EffectHeaders)


static inline s32 StartFXSub_PlayerHit(PlayerHitFxPool *data, s32 pos, s32 sound) {
    PlayerHitFxHeader *sub;
    s32 idx = -1;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        if ((idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, 0x880, 0.0f)) >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

static inline s32 playerHitStartByType(PlayerHitFxPool *data, s32 pos, s32 *sounds, s32 type) {
    s32 sound = sounds[type];
    return StartFXSub_PlayerHit(data, pos, sound);
}

s32 AddPlayerHitCol(f32 *pos, u32 flags, s32 die) {
    PlayerHitFxKindTable *tbl = &fw_color;
    PlayerHitFxPool *data = &EffectHeaders;
    s32 type = flags & 0xF;

    if (sfx_alt_sounds != 0) {
        if (die != 0) {
            return playerHitStartByType(data, (s32)pos, tbl->kindidB, type);
        }
        return playerHitStartByType(data, (s32)pos, tbl->kindidA, type);
    }
    if (die != 0) {
        return playerHitStartByType(data, (s32)pos, tbl->kindidD, type);
    }
    return playerHitStartByType(data, (s32)pos, tbl->kindidC, type);
}
#undef fw_color
#undef EffectHeaders

#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_ItemHit(GenFxPool *t, s32 type, s32 pos, s32 flags, s32 treeflags) {
    GenFxHeader *entry;
    s32 idx = -1;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->entries[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = type;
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

s32 AddItemHitCol(f32 *pos, s32 flags, s32 die) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;

    flags &= 0xF;
    if (die != 0) {
        return StartFXSub_ItemHit(t, SoundIdAlt(flags), (s32)pos, 0, 0x880);
    }
    return StartFXSub_ItemHit(t, SoundId(flags), (s32)pos, 0, 0x880);
}
#undef EffectHeaders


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
#define EffectHeaders (*(EnemyHitFxPool *)EffectHeaders)

static inline s32 StartFXSub_EnemyHit(EnemyHitFxPool *data, s32 pos, s32 sound, s32 flags) {
    s32 idx = -1;
    EnemyHitFxHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->subs[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)data->entries[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->entries[idx].node, sub->alpha, 1);
            data->entries[idx].type = sound;
        }
    }
    return idx;
}

s32 AddEnemyHitCol(f32 *pos, f32 *mat, s32 flags, s32 die, s32 enemyType, f32 scale) {
    EnemyHitFxKindTable *tbl = &fw_color;
    EnemyHitFxPool *data = &EffectHeaders;
    s32 type = flags & 0xF;
    s32 sound;
    s32 idx;
    f32 vol;
    EnemyHitFxEffect *ent;
    u8 unused[8];

    if (enemyType == 11 || enemyType == 21) {
        if (die != 0) {
            sound = tbl->kindidF[type];
        } else {
            sound = tbl->kindidE[type];
        }
        vol = 0.5 * scale;
    } else if (enemyType == 29 || enemyType == 5 || sfx_alt_sounds != 0) {
        if (die != 0) {
            sound = tbl->kindidB[type];
        } else {
            sound = tbl->kindidA[type];
        }
        vol = 1.0f;
    } else {
        if (die != 0) {
            sound = tbl->kindidD[type];
        } else {
            sound = tbl->kindidC[type];
        }
        vol = 0.5 * scale;
    }
    if (sound == 4) {
        sound = (sfx_ene_bloodidx & 1) + 6;
        sfx_ene_bloodidx++;
    }
    if (sound == 5) {
        sound = (sfx_ene_bloodidx & 1) + 8;
        sfx_ene_bloodidx++;
    }
    idx = StartFXSub_EnemyHit(data, (s32)pos, sound, 0x880);
    if (idx < 0) {
        return idx;
    }
    if (mat != NULL && idx >= 0) {
        ent = &((EnemyHitFxEffect *)((u8 *)data + 0xBA0))[idx];
        if (mat != NULL) {
            CopyMat3(mat, (void *)ent->node);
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
#undef fw_color
#undef EffectHeaders

#pragma push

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


/* needs #pragma optimize_for_size on: without it ScaleFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr ; no pragma-free source found */
#pragma optimize_for_size on
void ScaleFX(s32 idx, f32 x, f32 y, f32 z) {
    ScaleFxEffect *entry;

    entry = &Effects[idx];
    if (entry->node != NULL) {
        MBTreeSetFlags((void *)((s32)entry->node), 8, 0);
        entry->node->scale_x = x;
        entry->node->scale_y = y;
        entry->node->scale_z = z;
    }
}
#undef Effects
#pragma pop

#pragma push
#define Effects ((HealFxEffect *)Effects)

/* needs #pragma optimize_for_size on: without it StartFXMat saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartFXMat(s32 type, u8 *mat) {
    s32 ret;
    HealFxEffect *p;
    s32 pad;

    pad = 0;
    ret = StartFXSub(type, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
    if (ret >= 0) {
        p = &Effects[ret];
        if (mat != NULL) {
            CopyMat3((void *)((s32)mat), (void *)p->node);
        }
    }
    return ret;
}
#undef Effects
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)
s32 StartFXSub(s32 type, f32 *pos, s32 flags, s32 treeflags, f32 time) {
    GenFxPool *t = (GenFxPool *)EffectHeaders;
    s32 idx = -1;
    GenFxHeader *entry;

    if (type < 0 || type >= 0xDA) {
        ErrorPrintf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->entries[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, time);
        if (idx >= 0) {
            MBTreeSetZsortAdd((void *)t->slots[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->slots[idx].node, entry->alpha, 1);
            t->slots[idx].type = type;
        }
    }
    return idx;
}
#undef EffectHeaders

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
s32 StartFXTree(void *hdr, f32 *pos, s32 flags, s32 treeflags, f32 time) {
    s32 idx;
    FxTreeEffect *p;
    FxTreeAnimInfo *sub;
    s32 n;
    struct mbnode *heap;

    if (hdr == 0) {
        return -1;
    }
    idx = FindEffectIdx();
    p = &Effects[idx];
    p->atree = (s32 *)AtreeInitSub(hdr, (atree *)&p->atree, 0, treeflags, 0);
    if (p->atree == NULL) {
        return -1;
    }
    if (treeflags & 0x2000) {
        heap = gMBPreSceneRoot;
    } else if (treeflags & 0x800) {
        heap = gFxNodeRoot;
    } else {
        heap = gSceneRoot;
    }
    p->node = (void *)MBNewNode(heap, (const f32 *)gIdentityMatrix, 1);
    if (p->node == NULL) {
        AtreeDelete((atree *)&p->atree);
        return -1;
    }
    MBNodeSetParent((void *)*p->atree, (void *)p->node);
    sub = &p->animinfo;
    if (time > 0.0) {
        p->endtime = gClockTime + time;
        sub->repeat = 1;
    } else {
        n = sub->seqheader->numframes;
        if (n == 0) {
            sub->repeat = 1;
            n = 30;
        }
        p->endtime = 0.00111111 * ((f32)n * (f32)sub->seqheader->framerate) + gClockTime;
    }
    if (flags & 0x20000000) {
        sub->repeat = 0;
    }
    p->maxtime = p->endtime - gClockTime;
    p->flags = flags;
    if (pos != NULL) {
        *(f32 *)(p->node + 0x30) = pos[0];
        *(f32 *)(p->node + 0x34) = pos[1];
        *(f32 *)(p->node + 0x38) = pos[2];
    }
    return idx;
}
#undef Effects
#undef gIdentityMatrix

#pragma push
/* needs #pragma optimize_for_size on: without it ProcessEffects saves f14-f31 with inline stfd/lfd instead of _savefpr_14/_restfpr_14 and is scheduled differently (2309 -> 2350 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
#define gPlayers ((u8 *)gPlayers)
/* Inline copy of StartFXSub for ProcessEffects, which inlines it (it has no
 * StartFXSub calls). Writing the body out at a call site instead gives the same
 * instruction count with other nonvolatile registers. */
static inline s32 StartFXSub_ProcessEffects(s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    EffectPage* page = (EffectPage*)EffectHeaders;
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




#define FamiliarSpit ((struct atreeheader* *)FamiliarSpit)


struct Critter;

/* header-passed clone of StartFXSub_ProcessEffects for the constant-type (FX_LEGEND1) call */
static inline s32 StartFXSubGutsH(EffectHeader* h, s32 type, f32* pos, u32 fla, u32 flb, f32 time)
{
    EffectPage* page = (EffectPage*)EffectHeaders;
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

/* Per-frame walk of Effects[0..NumEffects): motion (vel/pyrvel/weight/drag),
 * floor and wall collision, damage to players, enemies, critters and items,
 * morphs (ChangeEffect), streaks (UpdateFXStreak), item spawning (PlaceItem,
 * additem) and boss hooks. Frame 0x2F0 bytes. */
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
    f32 hitpos[4];
    f32 unused1[1];
    f32 bosspos[4];
    f32 unused2[3];
    f32 radius;
    f32 remaining;
    f32 fade;
    f32 collisionDamage;

    if ((gGameBusy | gGameplayPauseTimer) != 0) {
        return;
    }

    camz = gCameras[0].mat[2];
    info90 = &EffectHeaders[FX_LEGEND1];
    wn = gWallCollisionResult.mtx[1];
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
            atreeheader* hdr; /* fxhit definition; its first sequence's numframes sizes the hit radius */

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
                (hdr = EffectHeaders[e->fxhit].atree) != NULL &&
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

        /* Player hits (flags & 1). With a radius mode (expanding, flags & 0x20,
         * or sticky) every active player is tested; otherwise the swept
         * MissileCollidePlayer test is used. */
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
                            ItemLineCollide(pos, ppos, ppos, 1, 0.1f) >= 0) {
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
                            CritterDamagedPlayer(player->index, e->owner & 0xfff,
                                               collisionDamage);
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
                                        player->index, e->owner & 0xfff,
                                        collisionDamage);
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
                                    s32 impact = StartFXSub_ProcessEffects(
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
                                            CopyMat4(gFloorCollisionResult.mtx,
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
                StartEnemyGrid(pos, radius);
                while ((enemyIndex = NextGridEnemy()) >= 0) {
                    struct fxenemy* enemy =
                        (struct fxenemy*)((u8 *)gEnemies + enemyIndex * 916);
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
                        (Enemy *)enemy, collisionDamage, owner - 1,
                        e->damagetype, 0, delta, 2);
                    if (damage >= 0) {
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            enemy->fxhittime[owner] =
                                gGameTime + fade;
                        }
                        enemy->fxhitidx = i;
                        if (owner > 0) {
                            PlayerDamagedEnemy(
                                (Player *)ownerPlayer, (struct Enemy *)enemy,
                                enemyState, damage, 0);
                        }
                        if (Effects[i].fxhit >= 0) {
                            StartFXSub_ProcessEffects(Effects[i].fxhit, enemy->effectpos, 0,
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
                    enemy = (struct fxenemy*)((u8 *)gEnemies + enemyIndex * 916);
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
                            (Enemy *)enemy, collisionDamage, owner - 1,
                            e->damagetype, hitpos, delta, 2);
                        if (damage >= 0) {
                            if (collisionDamage > 2.0f &&
                                !(e->flags & 0x00800000)) {
                                enemy->fxhittime[owner] =
                                    gGameTime + fade;
                                e->flags &= ~0x01000000;
                            }
                            if (owner > 0) {
                                PlayerDamagedEnemy(
                                    (Player *)ownerPlayer, (struct Enemy *)enemy,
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

                    critter = (void *)CritterExpCollide(
                        pos, dir, delta, radius, e->mindp, fade,
                        e->id);
                    if (critter == NULL) {
                        break;
                    }
                    CritterSetFxHitTime(fade, (Critter *)critter, e->id);
                    if (critter->header->desc->type == 4 &&
                        (e->flags & 0x800)) {
                        continue;
                    }
                    e->hitcount++;
                    damage = CritterDamage(
                        (Critter *)critter, collisionDamage, owner - 1,
                        e->damagetype, 0, delta, 2);
                    if (damage >= 0 && e->fxhit >= 0) {
                        StartFXSub_ProcessEffects(e->fxhit, critter->effectpos, 0,
                                       0x880, 0.0f);
                    }
                }
                }
            } else {
                CritterCollideStart(pos, radius, 0);
                critter = CritterMoveNodeCol(radius, fade, oldpos, pos,
                                             hitpos, e->id, 0);
                if (critter != NULL) {
                    CritterSetFxHitTime(fade, (Critter *)critter, e->id);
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
                            (Critter *)critter, collisionDamage, owner - 1,
                            e->damagetype, hitpos, delta, 2);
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
                                SfxSetParent(effect, (void *)critter->node);
                                gBossRuneBeamEffect = effect;
                                gBossRuneState = 4;
                                break;
                            }
                            case 38:
                                MBSetObject(
                                    critter->object->node,
                                    (s32)MBOX_FindObject("PBOSSQEYEBALL"));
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
                    StartItemGrid(pos, itemRadius);
                    ownerPlayer =
                        (struct fxplayer*)(gPlayers + (owner - 1) * 13148);
                    while ((itemIndex = NextGridItem()) >= 0) {
                        f32 itemDist;
                        f32 itemHit;
                        f32 itemMindp;
                        f32 itemDp;
                        s32 skip;
                        s32 special;
                        s32 noDmg;

                        item = (struct fxitem *)&sItems[itemIndex];
                        special = 0;
                        if (item->def->type == 2) {
                            s32 dt = item->data_type;
                            if (dt >= 0 &&
                                gWorldInfo.iteminfo[dt].type == 4) {
                                special = 1;
                            }
                        }
                        if (special == 0) {
                            skip = SfxSkipItem(
                                (Item *)item, e->flags, (u32)e->damagetype);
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
                        if (!(ItemCollSub((Item *)item, oldpos, pos, hitpos,
                                          itemRadius, itemRadius) >= 0.0)) {
                            continue;
                        }
                        if ((e->damagetype & DMG_HEAL) && owner > 0) {
                            HealItem((Item *)item, (Player *)ownerPlayer, damageScale);
                        }
                        if (skip != 0) {
                            continue;
                        }
                        e->hitcount++;
                        itemHit = DamageItem((Item *)item, collisionDamage,
                                             (u32)e->damagetype,
                                             owner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && owner > 0) {
                            PlayerDamagedItem((Player *)ownerPlayer, (struct Item *)item, noDmg);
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
                    s32 skip = SfxSkipItem(
                        (Item *)item, e->flags, (u32)e->damagetype);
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
                        itemHit = DamageItem((Item *)item, collisionDamage,
                                             (u32)e->damagetype,
                                             owner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && owner > 0) {
                            PlayerDamagedItem(
                                (Player *)(gPlayers + (owner - 1) * 13148),
                                (struct Item *)item,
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

                if (((FloorCollisionResult *)gFloorCollisionInfo)->obj != NULL) {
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
            f32 floor = 0.1 + FloorPos(pos, 0, gWorldFloorMinY, radius);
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
                /* result unused, but the call still advances the random sequence */
                Random(0.5f);
                fireNode = MBNewNode(gFxNodeRoot, mat, 1);
                MBPsysFirework(0, (s32)fireNode, e->damageradius, 0.0f, count,
                               fw_color[c0], fw_color[c1], 0xff000000,
                               0.01f, 0.2f, 0.1f);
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
                        CopyMat4(gFloorCollisionResult.mtx, m);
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
                    BossGenerateEnemy((f32 (*)[4])mat);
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
                    BossGenerateEnemy((f32 (*)[4])mat);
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
                    AddItemSub((Item *)((struct item*)spawned));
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
            UnparentMatrix((f32*)e->node, e->node->parent);
        }
    }
}


extern s32 sGoodWizObjHack;
#undef FamiliarSpit
#undef gPlayers
#pragma pop

#include "common.h"

s32 SfxSkipItem(Item *p, u32 a, u32 b) {
    u32 *info = (u32 *)p->info;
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
        if (p->armor == -1 && !(b & 0x400)) {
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
        if (p->armor == -1 && !(b & 0x600)) {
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
        if (p->armor == -1 && !(b & 0x600)) {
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
        if (p->active & 1) {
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
        if (p->armor == -1 && !(b & 0x600)) {
            r = 1;
        }
        break;
    }
    return r;
}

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

static inline void vecScaleAdd(f32 *out, f32 *v, f32 s, f32 *base) {
    out[0] = v[0] * s + base[0];
    out[1] = v[1] * s + base[1];
    out[2] = v[2] * s + base[2];
}


/* needs #pragma optimize_for_size on: without it UpdateFXStreak saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r30-r31 with stw instead of stmw ; no pragma-free source found */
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
    vecScaleAdd(b, obj->vel, -back, off);
    vecScaleAdd(pts[0], c, side, b);
    vecScaleAdd(pts[1], c, fwd, f);
    vecScaleAdd(pts[2], c, -fwd, f);
    vecScaleAdd(pts[3], c, -side, b);
    MBPolyInstUpdateVerts((void *)obj->streak, 4, (f32 *)pts);
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it FindEffectIdx strength-reduces its Effects[i] loop to a moving pointer instead of base+offset and grows its frame from 16 to 24 bytes ; no pragma-free source found */
#pragma optimize_for_size on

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

#include "common.h"
void *SfxGetNode(s32 idx) {
    return (void *)Effects[idx].node;
}


#define Effects ((u8 *)Effects)
#define gIdentityMatrix ((u8 *)gIdentityMatrix)
void PlaceEffectOnFloor(s32 idx, mbnode *node) {
    Effect *e = (Effect *)(Effects + idx * 0xF0);

    if (node == NULL) {
        node = (mbnode *)((u8 *)e->node);
    }
    if (FloorCollide(node->mat[3], NULL, 1, 0, (f32)(1.0 + e->colrad),
                    (f32)(5.0 + e->colrad), (-10.0f)) != 0) {
        CopyMat4(gFloorCollisionResult.mtx, node);
        node->mat[3][1] += 0.1;
    } else {
        CopyMat3(gIdentityMatrix, node);
    }
}
#undef Effects
#undef gIdentityMatrix

#pragma push
typedef struct { u32 atree; s32 zmod; s32 alpha; } ChangeFxHeader;
typedef struct { u8 pad0[0x14]; s32 node; void **atree; u8 pad1[0xE8-0x1C]; s16 childfx; u8 pad2[6]; } ChangeFxEffect;
typedef struct { u8 pad[0x60]; u32 flags; u8 pad2[6]; s16 ambient_add; } ChangeFxNode; /* mbnode */
#define EffectHeaders ((ChangeFxHeader *)EffectHeaders)
#define Effects ((ChangeFxEffect *)Effects)

/* needs #pragma optimize_for_size on: without it ChangeEffect saves/restores r28-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void ChangeEffect(s32 idx, s32 type, s32 flags) {
    ChangeFxHeader *e = &EffectHeaders[type];
    ChangeFxEffect *s = &Effects[idx];
    if (e != NULL && e->atree != 0) {
        ChangeFxNode *o;
        s32 v;
        if (s->childfx >= 0) {
            DeleteEffect(s->childfx, 1);
            s->childfx = -1;
        }
        o = (ChangeFxNode *)*s->atree;
        v = o->ambient_add;
        flags |= o->flags & 0x890;
        AtreeDelete((atree *)&s->atree);
        s->atree = (void **)AtreeInit((void *)e->atree, (void *)(&s->atree), 0, 0);
        MBNodeSetParent((void *)*s->atree, (void *)s->node);
        MBTreeSetZsortAdd((void *)s->node, e->zmod, 1);
        MBTreeSetAlpha((void *)s->node, e->alpha, 1);
        if (v != 0) {
            MBTreeSetAmbientAdd((void *)s->node, v, 1);
        }
        MBTreeSetFlags((void *)s->node, flags, 1);
    }
}
#undef EffectHeaders
#undef Effects
#pragma pop

typedef struct {
    u8 pad[0x14];
    u32 node;
    u8 pad2[0xF0 - 0x18];
} DeleteParentedEffect;

#define Effects ((DeleteParentedEffect *)Effects)
void SfxDeleteParented(void *node, s32 mode, s32 owner) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (((Effect *)((u8 *)Effects + i * sizeof(Effect)))->node != NULL) {
            SfxDeleteParentedSub(i, (struct ParentedNode *)node, owner, mode);
        }
    }
}
#undef Effects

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

static inline ParentedEffect *parentedEffectAt(s32 idx) {
    return &Effects[idx];
}

s32 SfxDeleteParentedSub(s32 idx, struct ParentedNode *node, s32 n, s32 mode) {
    ParentedEffect *slot = parentedEffectAt(idx);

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
#undef Effects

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

/* inlined copy of SfxDeleteParented */
static inline void SfxDeleteParentedCopy(void *model, s32 mode, s32 owner) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (((Effect *)((u8 *)Effects + i * sizeof(Effect)))->node != NULL) {
            SfxDeleteParentedSub(i, model, owner, mode);
        }
    }
}

#define Effects ((DeleteFxEffect *)Effects)
#define gPlayers ((DeleteFxPlayer *)gPlayers)
s32 DeleteEffect(s32 idx, s32 force) {
    DeleteFxEffect *p;
    mbnode *model;
    s32 n;

    if (idx < 0 || idx >= 0x40) {
        return -1;
    }
    p = &Effects[idx];
    if (force == 0 && p->minendtime > 0.0 && gClockTime < p->minendtime) {
        return idx;
    }
    if (p->hitcount == 0) {
        switch (p->type) {
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
            n = p->owner;
            if (n >= 1 && n <= 4) {
                NewHelp(0x12, n - 1, (u8 *)&gPlayers[n - 1] + 0x54);
            }
            break;
        }
    }
    if (idx == gBossRuneEffect) {
        gBossRuneEffect = -1;
    }
    if (idx == gBossRuneBeamEffect) {
        gBossRuneBeamEffect = -1;
    }
    if (p->endtime > 0.0f && p->childfx >= 0) {
        DeleteEffect(p->childfx, 1);
        p->childfx = -1;
    }
    if (p->atree != 0) {
        AtreeDelete((atree *)&p->atree);
    }
    if ((model = p->node) != NULL) {
        if (model->child != NULL) {
            SfxDeleteParentedCopy(model, 0, -1);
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
    ZeroEffect(idx);
    return -1;
}
#undef Effects
#undef Effects
#undef gPlayers


#define Effects ((u8 *)Effects)
#define gIdentityMatrix ((u8 *)gIdentityMatrix)
void ZeroEffect(s32 idx) {
    Effect *e = (Effect *)(Effects + idx * 0xF0);

    e->vel[0] = 0.0f;
    e->vel[1] = 0.0f;
    e->vel[2] = 0.0f;
    e->pyrvel[0] = 0.0f;
    e->pyrvel[1] = 0.0f;
    e->pyrvel[2] = 0.0f;
    if (e->node != NULL && !(e->flags & 0x20000)) {
        CopyMat3(gIdentityMatrix, (u8 *)e->node);
    }
    e->colrad = 1.0f;
    e->weight = 0.0f;
    e->dragx = 0.0f;
    e->dragz = 0.0f;
    e->fxhit = 0;
    e->fxmorph = 0;
    e->fxmorph2 = 0;
    e->hit_audio = 0;
    e->wall_sound = 0;
    e->damagedelay = 0.0f;
    if (e->streak != NULL) {
        MBRemovePolyInst((PolyInstance *)e->streak);
    }
    e->streak = NULL;
    e->minendtime = 0.0f;
    e->childfx = -1;
}
#undef Effects
#undef gIdentityMatrix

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
#define sEffectTex ((EffectTex *)EffectHeaders)
#define sEffects ((InitFxEffect *)Effects)


/* needs #pragma optimize_for_size on: without it InitEffects unrolls one more loop (an extra bdnz loop, 747 -> 816 instructions) and grows its frame from 448 to 456 bytes ; no pragma-free source found */
#pragma optimize_for_size on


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
        sEffectTex[i].tex = AtreeMatch((atreelist *)pak, name, 0);
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

static inline void LoadTexDef(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch((atreelist *)pak, name, 0);
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

static inline void LoadTexDefChecked(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        sEffectTex[i].tex = 0;
    } else {
        sEffectTex[i].tex = AtreeMatch((atreelist *)pak, name, 0);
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
        sEffectTex[i].tex = AtreeMatch((atreelist *)pak, name, 0);
        if (sEffectTex[i].tex == 0) {
            ErrorPrintf("Effect %s not found", name);
        }
    }
    sEffectTex[i].a = a;
    sEffectTex[i].b = b;
}

#define gIdentityMatrix ((u8 *)gIdentityMatrix)
/* Clears the pool, creates gFxNodeRoot, resolves EffectInfo (weapons anim
 * first, then powerups) and the per-enemy-wad effects into EffectHeaders[] with
 * AtreeMatch, and looks up the skin-FX textures and texmods (gWhiteTex,
 * gChromeSilverTex, gChromeGoldTex, gSplashTex, gDeath*Fx). */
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
    gFxNodeRoot = MBNewNode(0, (const f32 *)gIdentityMatrix, 4);
    MBTreeSetFlags(gFxNodeRoot, 4, 0);
    MBNodeOrder(gMBSortObjNode, gFxNodeRoot);
    for (i = 0; i < 0x50U; i++) {
        LoadTexDef(i, sWeaponsBuf, EffectInfo[i].name, EffectInfo[i].a, EffectInfo[i].b);
        if (!IsTexLoaded(i)) {
            LoadTexDefChecked(i, sPowerupsBuf, EffectInfo[i].name, EffectInfo[i].a, EffectInfo[i].b);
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
            gWadGenHitFx[i] = InitCustomEffectSub((void *)gWadAtreeHeaders[i], "GENHIT", 0, 0, 0);
            gWadGenDieFx[i] = InitCustomEffectSub((void *)gWadAtreeHeaders[i], "GENDIE", 0, 0, 0);
        } else {
            gWadGenHitFx[i] = -1;
            gWadGenDieFx[i] = -1;
        }
    }
    if (gCurWorldIdx == 5 || gCurWorldIdx == 6) {
        gWadGenHitFx[0] = InitCustomEffectSub(sGoodWizObj, "GENHIT", 0, 0, 0);
        gWadGenDieFx[0] = InitCustomEffectSub(sGoodWizObj, "GENDIE", 0, 0, 0);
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
        gDeathFx[0] = FindTexMod((void *)sWeaponsBuf, "DEATHMAGIC", 0);
    } else {
        gDeathFx[0] = FindTexMod((void *)sWeaponsBuf, "DEATHBLOOD", 0);
    }
    gDeathFx[1] = FindTexMod((void *)sWeaponsBuf, "DEATHFIRE", 0);
    gDeathFx[2] = FindTexMod((void *)sWeaponsBuf, "DEATHELEC", 0);
    gDeathFx[3] = FindTexMod((void *)sWeaponsBuf, "DEATHLIGHT", 0);
    gDeathFx[4] = FindTexMod((void *)sWeaponsBuf, "DEATHACID", 0);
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
#undef sEffects
#pragma pop

#include "common.h"
typedef struct {
    s32 atree;
    s32 zmod;
    s32 alpha;
} CustomFxHeader;

#define EffectHeaders ((CustomFxHeader *)EffectHeaders)

void ClearCustomEffect(s32 type) {
    if (type < 0) {
        return;
    }
    if (type >= 0xDA) {
        return;
    }
    EffectHeaders[type].atree = 0;
}
#undef EffectHeaders

s32 InitCustomEffect(void *hdr, char *name, s32 zmod, s32 alpha) {
    return InitCustomEffectSub(hdr, name, zmod, alpha, 1);
}


typedef struct {
    void *atree;
    s32 zmod;
    s32 alpha;
} CustomFxEntry;

typedef struct {
    u8 pad0[0x48C];
    CustomFxEntry entries[0x79];
} CustomFxPool;

#define EffectHeaders ((CustomFxEntry *)EffectHeaders)
s32 InitCustomEffectSub(void *hdr, char *name, s32 zmod, s32 alpha, s32 err) {
    void *res = NULL;
    u8 *table = (u8 *)EffectHeaders;
    char buf[36];
    s32 handle;
    s32 n;
    s32 i;

    if (name == NULL || *name == 0) {
        return -1;
    }
    if (gBossRuneState != 0 && gBossType >= 0) {
        switch (gBossType) {
        case 0x23:
            if (strcmp(name, "STUMPL") == 0) {
                sprintf(buf, "%sQ", name);
                name = buf;
            }
            break;
        }
    }
    if (hdr != NULL) {
        res = AtreeMatch((atreelist *)hdr, name, 0);
    }
    if (res == NULL && sWeaponsBuf != NULL) {
        res = AtreeMatch((atreelist *)sWeaponsBuf, name, 0);
    }
    if (res == NULL && sPowerupsBuf != NULL) {
        res = AtreeMatch((atreelist *)sPowerupsBuf, name, 0);
    }
    if (res == NULL && sGoodWizObj != NULL) {
        res = AtreeMatch((atreelist *)sGoodWizObj, name, 0);
    }
    if (res == NULL && sItemFile1Buf != NULL) {
        res = AtreeMatch((atreelist *)sItemFile1Buf, name, 0);
    }
    if (res == NULL) {
        if (err != 0) {
            ErrorPrintf("Unable to find effect '%s'", name);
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
    *(void **)(table + handle * 0xC) = res; /* CustomFxEntry.atree; typed, the code changes */
    ((CustomFxEntry *)table)[handle].zmod = zmod;
    ((CustomFxEntry *)table)[handle].alpha = alpha;
    return handle;
}
#undef EffectHeaders

/* .sdata */
s32 gEffectIdCounter = 0x100;              /* running effect-id counter */
f32 sfx_lightradmul = 1.0f;
f32 sfx_lightattn = 2.0f;

/* .sbss (MWCC emits it in reverse definition order; reordering changes the layout) */
s32 gWhiteTex;
s32 gChromeSilverTex;                      /* "CHROMESILVER" texture; DoProcessSkinFX special case */
s32 gChromeGoldTex;                      /* "CHROMEGOLD" texture; DoProcessSkinFX special case */
s32 gDeathLightFx;
s32 gSplashTex;
s32 gDeathGolemFx;
s32 gDeathAltFx;
s32 NumEffects;                        /* pool high-water mark */
s32 NumCustomEffects;                      /* count of registered custom fx defs */
struct mbnode* gFxNodeRoot;           /* parent node of effects started with flag 0x800 (StartFXTree) */
s32 sfx_ene_bloodidx; /* Xbox SFX.OBJ's only .bss data name; alternates AddEnemyHitCol's effect 4/5 -> 6/7, 8/9 */
