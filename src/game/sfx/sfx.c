/* game/sfx/sfx.c: 0x800911C8-0x800988A4 (Xbox SFX.OBJ). */
#include "common.h"
#include "game/ps2/ml_error.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_poly.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/pb/pb_attribute.h"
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
 * Data: light_color (7x3) 0x801220A0 follows fw_color 0x80122088; unitvector
 * (ml_fmath.c, {1,1,1,0}) is SfxSetLight's default colour; "COLCYL", "COLCIR",
 * "COLARC" are the DmgFx object names in .sdata2; "Bad Effect type: %d" opens
 * .rodata (0x80114790).
 */

#include "game/sfx/sfx.h"
#include "game/game/player.h"

#ifndef offsetof
#define offsetof(type, member) ((u32)&(((type*)0)->member))
#endif


/* The TU's .bss as one record: the original code addresses the per-enemy
 * tables and the live pool from EffectHeaders (Effects as EffectHeaders+0xBA0).
 * The order is the .bss order (see the definitions below). */
typedef struct EffectPage {
    EffectHeader info[MAXEFFECTTYPES]; /* 0x000 == EffectHeaders */
    s32 diefx[45];                     /* 0xA38 == GenDieEffects */
    s32 hitfx[45];                     /* 0xAEC == GenHitEffects */
    Effect fx[64];                     /* 0xBA0 == Effects       */
} EffectPage;

/* The TU's .data from fw_color (0x80122088) as one record, for the functions
 * that address these tables from fw_color, as the original code does. The
 * order is the .data order (see the definitions below). */
typedef struct SfxData {
    s32 fw_color[6];                 /* 0x000 */
    f32 light_color[7][3];           /* 0x018 */
    s32 pclr_idx[4];                 /* 0x06C */
    s32 mclr_idx[5];                 /* 0x07C */
    EffectInfoRow EffectInfo[80];    /* 0x090 */
    s32 WallHitEffects[5];           /* 0xD10 */
    s32 DamageHitEffects[5];         /* 0xD24 */
    s32 KillHitEffects[5];           /* 0xD38 */
    s32 DamageBloodEffects[5];       /* 0xD4C */
    s32 KillBloodEffects[5];         /* 0xD60 */
    s32 DamageAltEffects[5];         /* 0xD74 */
    s32 KillAltEffects[5];           /* 0xD88 */
    s32 MagicEffects[5];             /* 0xD9C */
    s32 ThrowMagicEffects[5];        /* 0xDB0 */
    s32 ShieldEffects[5];            /* 0xDC4 */
    s32 LevelUpEffects[4];           /* 0xDD8 */
    s32 ComboEffects[5];             /* 0xDE8 */
    s32 fam_dmg_type[5];             /* 0xDFC */
    f32 pyrvel[3];                   /* 0xE10 */
} SfxData;


/* Effect.atree is stored inline (0x48 bytes); root anode* is its first word */
#define ATREE_ROOT(e) ((e)->atree.root)

/* The TU's .bss. MWCC lays it out in order of first reference, not of
 * declaration: the (void) references at the top of SetSkinFX give the real
 * 0x80285018.. order (EffectHeaders, the two per-enemy tables, Effects); TextureDeath
 * ends up last either way. */
s32 TextureDeath[6];
Effect Effects[64];                     /* 0x80285BB8 */
s32 GenHitEffects[45];                   /* per-wad "GENHIT" custom fx type (InitEffects) */
s32 GenDieEffects[45];                   /* per-wad "GENDIE" custom fx type (InitEffects) */
EffectHeader EffectHeaders[218];        /* 0x80285018 */
/* ps2/ml_fmath.c, here and below: not via game/ps2/ml_fmath.h, because this file needs
 * its own Round, WYawMat3 and WPitchMat3 (see the notes there). */
extern f32 unitvector[4];                     /* 0x80127D10 */
extern f32 unitmat[16];

/* ps2/ml_fmath.c; see the note at unitvector. */
extern f32 NormalVector(f32* v); /* normalizes v in place, returns its length */

/* ps2/ml_fmath.c; see the note at unitvector. */
void CopyMat3(void *src, void *dst);
void CopyMat4(void *src, void *dst);
void WYawMat3(f32 ang, void *mat); /* arg order as the original's call sites evaluate it */
void WPitchMat3(f32 ang, void *mat);
void YawMat3(void *mat, f32 ang);
extern f32 uvector[3];
extern f32 fvector[3];
extern f32 bvector[3];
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
s32 WallHitEffects[5] = { 1, 10, 13, 16, 19 }; /* FX_*HIT by damage class (damagetype & 0xF) */
s32 DamageHitEffects[5] = { 2, 11, 14, 17, 20 }; /* FX_*DMG by damage class (AddItemHitCol) */
s32 KillHitEffects[5] = { 3, 12, 15, 18, 21 }; /* FX_*DIE by damage class (AddItemHitCol, die != 0) */
s32 DamageBloodEffects[5] = { 4, 11, 14, 17, 20 }; /* fw_color+0xD4C: AddPlayerHitCol/AddEnemyHitCol default */
s32 KillBloodEffects[5] = { 5, 12, 15, 18, 21 }; /* fw_color+0xD60: same, die variant */
s32 DamageAltEffects[5] = { 84, 11, 14, 17, 20 }; /* fw_color+0xD74: AddEnemyHitCol, enemy types 11/21 */
s32 KillAltEffects[5] = { 85, 12, 15, 18, 21 }; /* fw_color+0xD88: same, die variant */
s32 MagicEffects[5] = { 35, 35, 36, 37, 38 }; /* fw_color+0xD9C: StartMagicFX */
s32 ThrowMagicEffects[5] = { 43, 43, 44, 45, 46 }; /* fw_color+0xDB0: StartThrowMagicFX */
s32 ShieldEffects[5] = { 39, 39, 40, 41, 42 }; /* fw_color+0xDC4: StartShieldFX */
s32 LevelUpEffects[4] = { 57, 58, 59, 60 }; /* FX_LEVELUP_* by Player.class_id */
s32 ComboEffects[5] = { 62, 63, 64, 65, 61 }; /* fw_color+0xDE8: StartComboFX */
s32 fam_dmg_type[5] = { 0, 0, 0, 0, 17 }; /* fw_color+0xDFC: StartFamiliarFireBall damage type */
f32 pyrvel[3] = { 31.415926f, 0.0f, 0.0f }; /* Xbox SFX.OBJ pyrvel; fw_color+0xE10: StartThrowMagicFX */
/* ps2/ml_fmath.c; see the note at unitvector. */
void PitchVec3(void *v, void *out, f32 ang);
void YawVec3(void *v, void *out, f32 ang);
f32 Random(f32 range);
/* Not via game/ps2/ml_fmath.h: DmgFxAdd needs this three-argument view of
 * Round(f32) to reproduce the original's f2/f3 constant allocation. */
s32 Round(f32 x, f64 unused1, f64 unused2);
f32 acosf(f32 x);
f32 atan2(f32 y, f32 x);
int strcmp(const char *, const char *);
s32 StartFXSub(s32 type, f32 *pos, s32 flags, s32 mbflags, f32 maxlen);
s32 StartFXTree(void *atreehdr, f32 *pos, s32 flags, s32 mbflags, f32 maxlen);
void DmgFxNodeUpdate(u8 *obj, s32 vis, f32 rad, f32 range, f32 pitch, f32 yaw);
s32 DeleteEffect(s32 idx, s32 force);
void ChangeEffect(s32 idx, s32 hdridx, s32 mbflags);
s32 SfxSkipItem(Item *ip, u32 flags, u32 dmgtype);
void UpdateFXStreak(Effect *fx, f32 *fxpos);
s32 SfxDeleteParentedSub(s32 fxidx, mbnode *parent, s32 pidx, s32 subtree);
void SfxSetPhysics(s32 idx, f32 *vel, f32 *pyrvel, f32 weight, f32 colrad);
s32 InitCustomEffectSub(void *anim_list, char *fxdesc, s32 zmod, s32 alpha, s32 err);
s32 FindEffectIdx(void);
void ZeroEffect(s32 idx);

#include "common.h"

void SetSkinFX(skinfx *skinfx, s32 texidx, s32 nframes, s32 repeat, f32 rate) {
    /* discarded references: they fix the .bss order (see the definitions);
     * without them Effects is placed first and StartMagicHealFX, StartExplosion,
     * ProcessEffects and InitEffects change */
    (void)EffectHeaders;
    (void)GenDieEffects;
    (void)GenHitEffects;
    (void)Effects;
    skinfx->nframes = nframes;
    skinfx->frame = -rate;
    skinfx->rate = rate;
    skinfx->texidx = texidx;
    skinfx->repeat = repeat;
    skinfx->ambientadd = 999.0f;
}


s32 ProcessSkinFX(skinfx *skinfx, mbnode *node, mbnode *undo) {
    if (skinfx->nframes > 0.0f) {
        skinfx->frame += skinfx->rate * (f32)(vb_elapsed >> 1);
        if (skinfx->frame >= skinfx->nframes) {
            if (skinfx->repeat != 0) {
                skinfx->frame = 0.0f;
                skinfx->repeat--;
            } else {
                skinfx->nframes = 0.0f;
            }
        }
        DoProcessSkinFX(skinfx, node, undo);
        return 1;
    }
    return 0;
}

#pragma push
/* needs #pragma optimize_for_size on: without it DoProcessSkinFX saves/restores r28-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void DoProcessSkinFX(skinfx *skinfx, mbnode *node, mbnode *undo) {
    s32 oldflags = 0;
    s32 v;
    s32 off;

    if (undo != NULL) {
        oldflags = undo->flags;
        undo->flags |= 0x10;
    }
    if (skinfx->nframes > 0.0f) {
        v = skinfx->texidx;
        if (v == TextureSilver || v == TextureGold) {
            off = -3;
        } else {
            off = -4;
        }
        MBTreeSetAltTex(node, off, v + (s32)skinfx->frame, 1);
        MBTreeSetAmbientAdd(node, (s32)skinfx->ambientadd, 1);
    } else {
        MBTreeSetAltTex(node, -1, 0, 1);
        MBTreeSetAmbientAdd(node, 0, 1);
    }
    if (undo != NULL) {
        undo->flags = oldflags;
    }
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it DmgFxConeAdd saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r28-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
u8 *DmgFxConeAdd(f32 rad, f32 range, f32 pitch, f32 yaw, void *parent, f32 *offset, s32 alpha) {
    u8 *obj;
    s32 flags;
    f32 va;
    f32 vb;

    vb = range;
    flags = 0x401808;
    va = rad;
    if (0.0 == rad) {
        vb = va = 0.01f;
        flags |= 1;
    }
    obj = (u8 *)MBOX_NewObject((char *)"COLCYL", 0, parent, flags);
    ((mbnode *)obj)->mat[3][0] = offset[0];
    ((mbnode *)obj)->mat[3][1] = offset[1];
    ((mbnode *)obj)->mat[3][2] = offset[2];
    DmgFxNodeUpdate(obj, 1, va, vb, pitch, yaw);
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
u8 *DmgFxCircleAdd(f32 rad, f32 pitch, f32 yaw, void *parent, f32 *offset, s32 alpha) {
    u8 *obj;
    s32 flags;
    f32 va;
    f32 vb;

    vb = rad;
    flags = 0x401808;
    va = rad;
    if (0.0 == rad) {
        vb = va = 0.01f;
        flags |= 1;
    }
    obj = (u8 *)MBOX_NewObject((char *)"COLCIR", 0, parent, flags);
    ((mbnode *)obj)->mat[3][0] = offset[0];
    ((mbnode *)obj)->mat[3][1] = offset[1];
    ((mbnode *)obj)->mat[3][2] = offset[2];
    DmgFxNodeUpdate(obj, 1, va, vb, pitch, yaw);
    if (flags & 1) {
        MBTreeSetFlags((mbnode *)obj, 1, 0);
    }
    if (alpha > 0) {
        MBTreeSetAlpha((mbnode *)obj, alpha, 0);
    }
    return obj;
}
#pragma pop

void DmgFxConeUpdate(u8 *obj, s32 vis, f32 rad, f32 range, f32 pitch, f32 yaw) {
    DmgFxNodeUpdate(obj, vis, rad, range, pitch, yaw);
}

void DmgFxCircleUpdate(u8 *obj, s32 vis, f32 rad) {
    DmgFxNodeUpdate(obj, vis, rad, rad, 0.0f, 0.0f);
}

#pragma push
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

#define unitmat ((u8 *)unitmat)
/* needs #pragma optimize_for_size on: without it DmgFxNodeUpdate saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr ; no pragma-free source found */
#pragma optimize_for_size on
/* obj is an mbnode; dividing scale[] through the type adds 3 instructions. */
void DmgFxNodeUpdate(u8 *obj, s32 vis, f32 rad, f32 range, f32 pitch, f32 yaw) {
    f32 sx;
    f32 sy;
    f32 sz;

    if (obj != NULL) {
        nodeSetScalePercent(obj, rad, range);
        if (vis != 0) {
            CopyMat3(unitmat, obj);
            WYawMat3(yaw, obj);
            WPitchMat3(pitch, obj);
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
#undef unitmat
#pragma pop

/* DmgFxUpdate (Xbox SFX.OBJ, global, 0x5D bytes). The GameCube DOL has no body
 * for it; ProcessEffects has the same code inline. This uncalled copy is
 * compiled here (the linker strips it) because its -1.0 / 0.5 constants must
 * enter the .sdata2 pool between DmgFxNodeUpdate's and DmgFxAdd's: deleting it
 * changes the data. */
static void DmgFxUpdate(Effect *e, f32 rad)
{
    if (e->dmgdebug != NULL && (e->flags & 0x20)) {
        f32 scale = (f32)(0.01 * rad);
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
void SfxSetLight(s32 fxidx, f32 *color, f32 rad) {
    EffectPage *data = (EffectPage *)EffectHeaders;

    if (fxidx < 0) {
        return;
    }
    data->fx[fxidx].lightrad = rad;
    if (color != NULL) {
        data->fx[fxidx].lightcolor[0] = color[0];
        data->fx[fxidx].lightcolor[1] = color[1];
        data->fx[fxidx].lightcolor[2] = color[2];
    } else {
        data->fx[fxidx].lightcolor[0] = unitvector[0];
        data->fx[fxidx].lightcolor[1] = unitvector[1];
        data->fx[fxidx].lightcolor[2] = unitvector[2];
    }
}

#pragma push
/* needs #pragma optimize_for_size on: without it StartHealFx saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartHealFx(u8 *mat, s32 fx) {
    s32 ret;
    s32 idx;
    Effect *p;

    ret = -1;
    if (fx >= 0) {
        idx = StartFXSub(fx, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            p = &Effects[idx];
            if (mat != NULL) {
                CopyMat3((void *)((s32)mat), p->node);
            }
        }
    }
    return ret;
}
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Death(EffectPage *t, s32 snd, s32 flags) {
    s32 idx = -1;
    EffectHeader *entry;

    if (snd < 0 || snd >= 0xDA) {
        Errorf("Bad Effect type: %d", snd);
        return -1;
    }
    entry = &t->info[snd];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, 0, 0, flags | 0x800, 10.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = snd;
        }
    }
    return idx;
}

static inline void SfxSetParent_Death(EffectPage *t, s32 idx, s32 parent) {
    if (idx >= 0) {
        Effect *s = (Effect *)((u8 *)&t->fx[0] + idx * sizeof(Effect));
        MBNodeSetParent((void *)s->node, (void *)parent);
        if (s->atree.root != 0) {
            MBTreeSetFlags((void *)s->atree.root->node, 0x10, 0);
        }
    }
}

s32 StartDeathFX(void *parent, s32 lvl, s32 mbflags) {
    s32 snd;
    s32 idx;
    EffectPage *t = (EffectPage *)EffectHeaders;

    snd = (lvl == 2) ? 0x60 : 0x5F;
    idx = StartFXSub_Death(t, snd, mbflags);

    SfxSetParent_Death(t, idx, (s32)parent);
    t->fx[idx].minendtime = 0.5 + ATime;
    return idx;
}
#undef EffectHeaders

#pragma push
/* needs #pragma optimize_for_size on: without it StartGenHitFx saves/restores r29-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartGenHitFx(u8 *mat, s32 type, s32 die) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 ret;
    s32 id;
    s32 idx;
    Effect *p;

    ret = -1;
    if (type < 0) {
        type = 0;
    }
    if (die != 0) {
        s32 v = t->diefx[type];
        id = v;
        if (v < 0 && (type < 0 || type == 1 || type == 4)) {
            id = 0x1E;
        }
    } else {
        id = t->hitfx[type];
    }
    if (id >= 0) {
        idx = StartFXSub(id, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
        ret = idx;
        if (idx >= 0) {
            /* the cast to its own type makes MWCC add t first, as the original does */
            p = &((Effect *)t->fx)[idx];
            if (mat != NULL) {
                CopyMat3((void *)((s32)mat), p->node);
            }
        }
    }
    return ret;
}
#pragma pop

#pragma push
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
s32 StartEnemyDeathFX(f32 *mat) {
    u8 *base = (u8 *)EffectHeaders;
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

    ep = mat;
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
        MBTreeSetZMod((void *)node, q->zmod, 1);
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
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_EnemyAtk(s32 type, s32 pos, s32 flags, s32 treeflags) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *entry;

    if (type < 0 || type >= 0xDA) {
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->info[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = type;
        }
    }
    return idx;
}

s32 StartEnemyAtkFX(f32 *pos, s32 which) {
    EffectPage *t = (EffectPage *)EffectHeaders;

    if (t->info[which + 0x56].atree == 0) {
        return -1;
    }
    return StartFXSub_EnemyAtk(which + 0x56, (s32)pos, 0, 0x800);
}
#undef EffectHeaders


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Gen(s32 type, s32 pos, s32 flags, s32 treeflags) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *entry;

    if (type < 0 || type >= 0xDA) {
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->info[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = type;
        }
    }
    return idx;
}

s32 StartGenFX(f32 *pos, s32 lvl) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 result;
    s32 i;

    if (lvl < 1 || lvl > 3) {
        return -1;
    }
    i = lvl - 1;
    if (t->info[i + 0x51].atree == 0) {
        return -1;
    }
    result = StartFXSub_Gen(lvl + 0x50, (s32)pos, 0, 0x800);
    return result;
}
#undef EffectHeaders


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Gem(EffectPage *t, s32 id, s32 pos, s32 flags, s32 treeflags) {
    s32 idx = -1;
    EffectHeader *entry;

    if (id < 0 || id >= 0xDA) {
        Errorf("Bad Effect type: %d", id);
        return -1;
    }
    entry = (EffectHeader *)t + id;
    if (entry->atree) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = id;
        }
    }
    return idx;
}

s32 StartGemFX(f32 *pos, s32 idx) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 flags = 0x80880;

    if (idx == 0x400) {
        return StartFXSub_Gem(t, 0x4F, (s32)pos, 0, flags);
    }
    if (idx == 0x100) {
        return StartFXSub_Gem(t, 0x4E, (s32)pos, 0, flags);
    }
    return StartFXSub_Gem(t, idx + 0x45, (s32)pos, 0, flags);
}
#undef EffectHeaders

typedef struct {
    f32 x, y, z;
} BagFxVec;

#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_Bag(EffectPage *data, s32 sound, s32 pos, s32 flags, s32 treeflags, f32 vol) {
    EffectHeader *snd = &data->info[sound];
    s32 idx = -1;
    u32 handle = (u32)snd->atree;

    if (handle != 0) {
        idx = StartFXTree((void *)handle, (f32 *)pos, flags, treeflags, vol);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, snd->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, snd->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetPhysics_Bag(Effect *entries, s32 idx, f32 *pos, f32 *rot, f32 x, f32 y) {
    Effect *ent;
    s32 i;

    if (idx >= 0) {
        ent = &entries[idx];
        {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            for (i = 0; i < 3; i++) {
                ent->vel[i] = pos[i];
            }
            if (ent->node != 0) {
                YawMat3(ent->node, a);
            }
        }
        for (i = 0; i < 3; i++) {
            ent->pyrvel[i] = rot[i];
        }
        if (x >= 0.0) {
            ent->weight = x;
        }
        if (y >= 0.0) {
            ent->colrad = y;
        }
    }
}

s32 StartBagFX(f32 *pos, struct item *item, f32 speed) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    f32 spd = 50.0f;
    f32 tm = 1.0f;
    s32 idx;
    f32 unused[1];
    f32 vel[4];
    BagFxVec pyrvel;

    if (speed <= 0.0) {
        speed = 20.0f;
    }
    vel[0] = uvector[0] * speed;
    vel[1] = uvector[1] * speed;
    vel[2] = uvector[2] * speed;
    pyrvel.x = 0.26179938783333334 + Random(1.0471976f);
    pyrvel.y = 0.0f;
    pyrvel.z = 0.0f;
    idx = StartFXSub_Bag(data, 0x44, (s32)pos, 0x200004, 0, 3.0f);
    if (idx >= 0) {
        data->fx[idx].fxhit = 0x45;
        data->fx[idx].hit_audio = 0;
        data->fx[idx].wall_sound = 0;
    }
    SfxSetPhysics_Bag(data->fx, idx, vel, (f32 *)&pyrvel, spd, tm);
    data->fx[idx].additem = item;
    return idx;
}
#undef EffectHeaders


static inline s32 StartFXSub_Enter(s32 pos, s32 flags, s32 state) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    EffectHeader *sub = &data->info[FX_ENTER];
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = state;
        }
    }
    return idx;
}

s32 StartEnterFX(f32 *pos) {
    s32 flags = 0x80880;
    s32 idx = StartFXSub_Enter((s32)pos, flags, 0x43);
    return idx;
}



static inline void SfxSetParent_Block(EffectPage *t, s32 idx, s32 parent) {
    if (idx >= 0) {
        Effect *s = (Effect *)((u8 *)&t->fx[0] + idx * sizeof(Effect));
        MBNodeSetParent((void *)s->node, (void *)parent);
        if (s->atree.root != NULL) {
            MBTreeSetFlags((void *)s->atree.root->node, 0x10, 0);
        }
    }
}

static inline void blockFxAttachToPlayer(EffectPage *t, s32 idx, s32 player) {
    if (idx >= 0) {
        MBTreeSetColor((void *)t->fx[idx].node, streak_color[players[player].class_id], 1);
        MBTreeSetAlpha((void *)t->fx[idx].node, 0x40, 1);
        SfxSetParent_Block(t, idx, (s32)players[player].node);
    }
}

static inline s32 StartFXSubHeader_Block(EffectPage *t, EffectHeader *entry, s32 snd, s32 flags, f32 f) {
    s32 idx = -1;

    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, 0, 0, flags, f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = snd;
        }
    }
    return idx;
}

static inline s32 StartFXSub_Block(EffectPage *t, s32 snd, s32 flags, f32 f) {
    EffectHeader *entry;

    if (snd < 0 || snd >= 0xDA) {
        Errorf("Bad Effect type: %d", snd);
        return -1;
    }
    entry = (EffectHeader *)t + snd;
    return StartFXSubHeader_Block(t, entry, snd, flags, f);
}

s32 StartBlockFX(s32 idx, f32 maxlen) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 flags = 0x80980;
    s32 fxidx = StartFXSub_Block(data, 0x42, flags, maxlen);

    blockFxAttachToPlayer(data, fxidx, idx);
    return fxidx;
}

#define fw_color (*(SfxData *)fw_color)

static inline s32 StartFXSub_Combo(EffectPage *data, s32 pos, s32 sound, s32 flags) {
    s32 idx = -1;
    EffectHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetLight_Combo(EffectPage *data, s32 idx, f32 *pos) {
    if (idx >= 0) {
        data->fx[idx].lightrad = 10.0f;
        if (pos != NULL) {
            data->fx[idx].lightcolor[0] = pos[0];
            data->fx[idx].lightcolor[1] = pos[1];
            data->fx[idx].lightcolor[2] = pos[2];
        } else {
            data->fx[idx].lightcolor[0] = unitvector[0];
            data->fx[idx].lightcolor[1] = unitvector[1];
            data->fx[idx].lightcolor[2] = unitvector[2];
        }
    }
}

static inline s32 comboFxType(SfxData *t, s32 n) {
    return t->ComboEffects[n];
}

static inline f32 *comboFxLightColor(SfxData *t, s32 n) {
    /* the cast to its own type makes MWCC add t first, as the original does */
    return ((f32 (*)[3])t->light_color)[t->pclr_idx[n]];
}

s32 StartComboFX(f32 *pos, s32 idx1, s32 idx2) {
    s32 idx_b;
    s32 flags;
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx = -1;

    if (idx2 >= 0) {
        flags = 0x80980;
        idx = StartFXSub_Combo(data, (s32)pos, tbl->ComboEffects[4], flags);
        if (idx >= 0) {
            MBTreeSetColor((void *)data->fx[idx].node, streak_color[idx2], 1);
            MBTreeSetAmbientAdd((void *)data->fx[idx].node, 0x1FF, 1);
            SfxSetLight_Combo(data, idx, comboFxLightColor(tbl, idx2));
        }
    }
    if (idx1 >= 0) {
        flags = 0x400880;
        idx_b = StartFXSub_Combo(data, (s32)pos, comboFxType(tbl, idx1), flags);
        idx = idx_b;
        if (idx_b >= 0) {
            MBTreeSetAmbientAdd((void *)data->fx[idx].node, 0x1FF, 1);
        }
    }
    return idx;
}
#undef fw_color

static inline s32 StartFXSub_LevelUp(s32 pos, s32 sound, s32 flags) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}
s32 StartLevelUpFX(s32 pos, s32 idx) {
    s32 fxidx = StartFXSub_LevelUp(pos, LevelUpEffects[idx], 0x880800);
    return fxidx;
}

#pragma push
#define fw_color (*(SfxData *)fw_color)

static inline s32 StartFXMissile_Shield(EffectPage *data, s32 sound, s32 pos, s32 flags, f32 vol, s32 vel, s32 be,
                                s32 cc, s32 d0) {
    s32 idx = StartFXSub(sound, (f32 *)pos, flags, 0x800, vol);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, (f32 *)vel, 0, 0.0f, 0.0f);
        data->fx[idx].fxhit = be;
        data->fx[idx].hit_audio = cc;
        data->fx[idx].wall_sound = d0;
    }
    return idx;
}

static inline void SfxSetPhysicsEnt_Shield(Effect *ent, f32 vol) {
    ent->weight = 0.0f;
    if (vol >= 0.0) {
        ent->colrad = vol;
    }
}

static inline void SfxSetPhysics_Shield(EffectPage *data, s32 idx, f32 vol) {
    Effect *ent;

    if (idx >= 0) {
        ent = &((Effect *)data->fx)[idx];
        SfxSetPhysicsEnt_Shield(ent, vol);
    }
}

static inline f64 clamp_Shield(f64 x, f64 lo, f64 hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline void SfxSetDamage_Shield(EffectPage *data, s32 idx, u32 flags, s32 owner, f32 damage, f32 radius) {
    Effect *ent;

    if (idx >= 0) {
        ent = &((Effect *)data->fx)[idx];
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

static inline void ScaleFXEnt_Shield(Effect *ent, f32 scale, f32 y) {
    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale[0] = scale;
        ent->node->scale[1] = y;
        ent->node->scale[2] = scale;
    }
}

static inline void ScaleFX_Shield(EffectPage *data, s32 idx, f32 scale, f32 y) {
    Effect *ent = &((Effect *)data->fx)[idx];

    ScaleFXEnt_Shield(ent, scale, y);
}

static inline void setNodeFlags_Shield(EffectPage *data, s32 idx, s32 flag) {
    MBTreeSetFlags(data->fx[idx].node, flag, 1);
}

static inline void setLightColor_Shield(EffectPage *data, s32 idx, f32 *pos) {
    ((Effect *)data->fx)[idx].lightcolor[0] = pos[0];
    data->fx[idx].lightcolor[1] = pos[1];
    data->fx[idx].lightcolor[2] = pos[2];
}

static inline void SfxSetLight_Shield(EffectPage *data, s32 idx, f32 *pos, f32 v10) {
    if (idx >= 0) {
        data->fx[idx].lightrad = v10;
        if (pos != NULL) {
            setLightColor_Shield(data, idx, pos);
        } else {
            setLightColor_Shield(data, idx, unitvector);
        }
    }
}

/* needs #pragma optimize_for_size on: without it StartShieldFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and schedules the prologue differently ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartShieldFX(f32 *pos, s32 dmgtype, s32 owner, f32 amt, f32 rad) {
    f32 scale = (1.0 / 12.0) * rad;
    u32 type = dmgtype & 0xF;
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx;
    f32 (*vecs)[3];

    idx = StartFXMissile_Shield(data, tbl->ShieldEffects[dmgtype & 0xF], (s32)pos, 0x13A, 3.0f, 0, 0, 0, 0);
    SfxSetPhysics_Shield(data, idx, rad);
    SfxSetDamage_Shield(data, idx, dmgtype, owner, amt, rad);
    scale = clamp_Shield(scale, 0.33, 1.0);
    ScaleFX_Shield(data, idx, scale, 1.0f);
    setNodeFlags_Shield(data, idx, 0x90800);
    vecs = tbl->light_color;
    SfxSetLight_Shield(data, idx, vecs[tbl->mclr_idx[type]], 1.5 * rad);
    return idx;
}
#undef fw_color
#pragma pop

#pragma push
static inline s32 StartFXSub_MagicHeal(s32 pos, s32 flags, s32 state) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    EffectHeader *sub = &data->info[FX_MAGICHEAL];
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod(data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha(data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = state;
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
s32 StartMagicHealFX(f32 *pos, f32 rad) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    f32 scale = 0.03125 * rad;
    s32 idx = StartFXSub_MagicHeal((s32)pos, 0x880, 0x33);
    EffectPage *view;
    mbnode *obj;

    scale = clampScaleToOne(scale);
    view = (EffectPage *)((u8 *)data + idx * sizeof(Effect));
    obj = view->fx[0].node;
    view = (EffectPage *)view->fx;
    if (obj != NULL) {
        MBTreeSetFlags(obj, 8, 0);
        ((Effect *)view)->node->scale[0] = scale;
        ((Effect *)view)->node->scale[1] = scale;
        ((Effect *)view)->node->scale[2] = scale;
    }
    return idx;
}
#pragma pop


static inline s32 StartFXSub_MagicPlayer(s32 pos, s32 flags, s32 state) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    EffectHeader *sub = &data->info[FX_START_MAGIC];
    s32 idx = -1;

    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = state;
        }
    }
    return idx;
}

s32 StartMagicPlayerFX(f32 *pos) {
    s32 flags = 0x880;
    s32 idx = StartFXSub_MagicPlayer((s32)pos, flags, 0x22);
    return idx;
}

#pragma push
typedef struct ThrowMagicFxVec {
    f32 x, y, z;
} ThrowMagicFxVec;

#define fw_color (*(SfxData *)fw_color)

static inline s32 StartFXSub_ThrowMagic(EffectPage *data, s32 id, s32 pos) {
    s32 idx = -1;
    EffectHeader *def;

    if (id < 0 || id >= 0xDA) {
        Errorf("Bad Effect type: %d", id);
        idx = -1;
    } else {
        def = &data->info[id];
        if (def->atree != 0) {
            idx = StartFXTree((void *)def->atree, (f32 *)pos, 0x20010E, 0x800, 0.667f);
            if (idx >= 0) {
                MBTreeSetZMod(data->fx[idx].node, def->zmod, 1);
                MBTreeSetAlpha(data->fx[idx].node, def->alpha, 1);
                data->fx[idx].type = id;
            }
        }
    }
    return idx;
}

static inline void SfxSetPhysics_ThrowMagic(Effect *entries, s32 idx, ThrowMagicFxVec *pos, ThrowMagicFxVec *vel, f32 vol) {
    Effect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        if (pos != NULL) {
            f32 z = pos->z;
            f32 a = atan2(pos->x, z);
            ent->vel[0] = pos->x;
            ent->vel[1] = pos->y;
            ent->vel[2] = pos->z;
            if (ent->node != NULL) {
                YawMat3(ent->node, a);
            }
        }
        if (vel != NULL) {
            ent->pyrvel[0] = vel->x;
            ent->pyrvel[1] = vel->y;
            ent->pyrvel[2] = vel->z;
        }
        if (vol >= 0.0) {
            ent->weight = vol;
        }
        ent->colrad = 0.5f;
    }
}

static inline void SfxSetHit_ThrowMagic(Effect *entries, s32 idx, s32 sound, s32 hitAudio) {
    Effect *ent;
    if (idx >= 0) {
        ent = &entries[idx];
        ent->fxhit = sound;
        ent->hit_audio = hitAudio;
        ent->wall_sound = hitAudio;
    }
}

static inline void SfxSetDamage_ThrowMagic(Effect *entries, s32 idx, s32 flags, s32 owner, f32 damage, f32 radius) {
    Effect *ent;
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

static inline void SfxSetLight_ThrowMagic(EffectPage *data, s32 idx, ThrowMagicFxVec *pos, f32 scale) {
    if (idx >= 0) {
        data->fx[idx].lightrad = 1.5 * scale;
        if (pos != NULL) {
            data->fx[idx].lightcolor[0] = pos->x;
            data->fx[idx].lightcolor[1] = pos->y;
            data->fx[idx].lightcolor[2] = pos->z;
        } else {
            data->fx[idx].lightcolor[0] = unitvector[0];
            data->fx[idx].lightcolor[1] = unitvector[1];
            data->fx[idx].lightcolor[2] = unitvector[2];
        }
    }
}

/* needs #pragma optimize_for_size on: without it StartThrowMagicFX saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr (167 -> 171 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartThrowMagicFX(f32 *pos, ThrowMagicFxVec *vel, u32 dmgtype, s32 owner, s32 aud, f32 weight, f32 amt, f32 rad) {
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    int idx;
    f32 scale = (f32)(0.03125 * rad) > 1.0 ? 1.0f : (f32)(0.03125 * rad);
    s32 type;

    type = dmgtype & 0xF;
    idx = StartFXSub_ThrowMagic(data, tbl->ThrowMagicEffects[(u8)dmgtype & 0xF], (s32)pos);
    SfxSetPhysics_ThrowMagic(data->fx, idx, vel, (ThrowMagicFxVec *)tbl->pyrvel, weight);
    SfxSetHit_ThrowMagic(data->fx, idx, tbl->MagicEffects[type], aud);
    SfxSetDamage_ThrowMagic(data->fx, idx, dmgtype, owner, amt, rad);
    data->fx[idx].hitscale = scale;
    SfxSetLight_ThrowMagic(data, idx, &((ThrowMagicFxVec *)tbl->light_color)[tbl->mclr_idx[type]], rad);
    return idx;
}
#undef fw_color
#pragma pop

#pragma push
#define fw_color (*(SfxData *)fw_color)

static inline s32 StartFXMissile_Magic(EffectPage *data, s32 sound, s32 pos, s32 flags) {
    s32 idx = StartFXSub(sound, (f32 *)pos, flags, 0x800, 0.0f);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics(idx, 0, 0, 0.0f, 0.0f);
    data->fx[idx].fxhit = 0;
    data->fx[idx].hit_audio = 0;
    data->fx[idx].wall_sound = 0;
    return idx;
}

static inline void SfxSetDamage_Magic(EffectPage *data, s32 idx, u32 flags, s32 owner, f32 damage, f32 radius) {
    Effect *ent;

    if (idx >= 0) {
        ent = &((Effect *)data->fx)[idx];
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

static inline void ScaleFX_Magic(EffectPage *data, s32 idx, f32 scale, f32 y) {
    Effect *ent = &((Effect *)data->fx)[idx];

    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale[0] = scale;
        ent->node->scale[1] = y;
        ent->node->scale[2] = scale;
    }
}

static inline void setLightColor_Magic(EffectPage *data, s32 idx, f32 *pos) {
    ((Effect *)data->fx)[idx].lightcolor[0] = pos[0];
    data->fx[idx].lightcolor[1] = pos[1];
    data->fx[idx].lightcolor[2] = pos[2];
}

/* needs #pragma optimize_for_size on: without it StartMagicFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and schedules the prologue differently ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartMagicFX(f32 *pos, s32 dmgtype, s32 owner, f32 amt, f32 rad) {
    f32 scale = 0.03125 * rad;
    u32 type = dmgtype & 0xF;
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx;
    f32 (*vecs)[3];
    f32 *color;

    idx = StartFXMissile_Magic(data, tbl->MagicEffects[dmgtype & 0xF], (s32)pos, 0x12A);
    SfxSetDamage_Magic(data, idx, dmgtype, owner, amt, rad);
    if (scale > 1.0) {
        scale = 1.0f;
    }
    ScaleFX_Magic(data, idx, scale, scale);
    vecs = tbl->light_color;
    color = vecs[tbl->mclr_idx[type]];
    if (idx >= 0) {
        data->fx[idx].lightrad = 1.5 * rad;
        if (color != NULL) {
            setLightColor_Magic(data, idx, color);
        } else {
            setLightColor_Magic(data, idx, unitvector);
        }
    }
    return idx;
}
#undef fw_color
#pragma pop





static inline s32 StartFXMissile_Suicide(EffectPage* data, s32 sound, f32* pos, s32 flags, s32 be, s32 cc, s32 d0)
{
    s32 idx = StartFXSub(sound, pos, flags, 0x800, 0.0f);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, 0, 0, 0.0f, 0.0f);
        data->fx[idx].fxhit = be;
        data->fx[idx].hit_audio = cc;
        data->fx[idx].wall_sound = d0;
    }
    return idx;
}

static inline void ScaleFX_Suicide(EffectPage* data, s32 idx, f32 scale, f32 y)
{
    Effect* ent = &((Effect*)data->fx)[idx];

    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale[0] = scale;
        ent->node->scale[1] = y;
        ent->node->scale[2] = scale;
    }
}

static inline void setLightColor_Suicide(EffectPage* data, s32 idx, f32* pos)
{
    ((Effect*)data->fx)[idx].lightcolor[0] = pos[0];
    data->fx[idx].lightcolor[1] = pos[1];
    data->fx[idx].lightcolor[2] = pos[2];
}

static inline void SfxSetLight_Suicide(EffectPage* data, s32 idx, f32* pos, f32 v10)
{
    if (idx >= 0) {
        data->fx[idx].lightrad = v10;
        if (pos != NULL) {
            setLightColor_Suicide(data, idx, pos);
        } else {
            setLightColor_Suicide(data, idx, unitvector);
        }
    }
}

typedef enum SuicideDmgFlags { SUICIDE_DMGF_NONE = 0, SUICIDE_DMGF_ALL = 0x7FFFFFFF } SuicideDmgFlags;

static inline void SfxSetDamage_Suicide(EffectPage* data, s32 idx, SuicideDmgFlags flags, s32 owner, f32 damage, f32 radius)
{
    Effect* ent;

    if (idx >= 0) {
        ent = &((Effect*)data->fx)[idx];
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

static inline void ScaleFX_Suicide2(EffectPage* data, s32 idx, f32 scale, f32 y)
{
    Effect* ent = &((Effect*)data->fx)[idx];
    if (ent->node != NULL) {
        MBTreeSetFlags(ent->node, 8, 0);
        ent->node->scale[0] = scale;
        ent->node->scale[1] = y;
        ent->node->scale[2] = scale;
    }
}

static inline s32 StartFXSub_ExpRing(f32* pos)
{
    s32 idx = StartFXSub(28, pos, (0, 0), 0x800, 0.0f);
    return idx;
}

static inline s32 StartFXSub_Suicide(EffectPage* data, f32* pos)
{
    EffectPage* page = (EffectPage*)data;
    EffectHeader* hdr = &page->info[22];
    struct atreeheader* at;
    s32 ret = -1;
    if ((at = hdr->atree) != NULL) {
        ret = StartFXTree(at, pos, 41, 0x880, 0.0f);
        if (ret >= 0) {
            MBTreeSetZMod(page->fx[ret].node, hdr->zmod, 1);
            MBTreeSetAlpha(page->fx[ret].node, hdr->alpha, 1);
            page->fx[ret].type = (fx_type)22;
        }
    }
    return ret;
}

static inline void nodeMoveY_Suicide(EffectPage* data, s32 idx, f64 dy)
{
    data->fx[idx].node->mat[3][1] += dy;
}

static inline void SfxSetMorph_Suicide(EffectPage* data, s32 idx, s32 c0, s32 c2, f32 v74)
{
    EffectPage* view = (EffectPage*)((u8*)data + idx * 0xF0);
    Effect* ent;

    if (idx >= 0) {
        ent = view->fx;
        ent->fxmorph = c0;
        ent->fxmorph2 = c2;
        ent->flags |= 0x4000;
        ent->morphtime = v74;
    }
}

s32 SuicideExplosion(f32* pos, f32 amt)
{
    SfxData* tbl = (SfxData*)fw_color;
    EffectPage* data = (EffectPage*)EffectHeaders;
    s32 idx;
    s32 ret;
    u8* ha;
    u8* poolBytes;
    s32 ro;

    if (CurWorld == 11 || CurWorld == 7) {
        idx = StartFXMissile_Suicide(data, 25, pos, 43, 0, 4, 0);
        ret = idx;
        SfxSetDamage_Suicide(data, idx, 0x800, -1, amt, 7.5f);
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
        SfxSetDamage_Suicide(data, ret, 0x421, -1, amt, 6.0f);
        ScaleFX_Suicide(data, ret, 1.0f, 1.0f);
        idx = StartFXSub_ExpRing(pos);
        if (idx < 0) {
            idx = -1;
        } else {
            SfxSetPhysics(idx, (f32*)0, (f32*)0, 0.0f, 0.0f);
            data->fx[idx].fxhit = 0;
            *(s32*)(ha + idx * 240) = 0;
            data->fx[idx].wall_sound = 0;
        }
        ScaleFX_Suicide2(data, idx, 1.2f, 1.2f);
        SfxSetLight_Suicide(data, ret, tbl->light_color[0], 2.0 * rad);
    }
    idx = StartFXSub(80, pos, 0, 0x800, 0.0f);
    if (idx < 0) {
        idx = -1;
    } else {
        SfxSetPhysics(idx, (f32*)0, (f32*)0, 0.0f, 0.0f);
        data->fx[idx].fxhit = 0;
        data->fx[idx].hit_audio = 0;
        data->fx[idx].wall_sound = 0;
    }
    if (idx >= 0) {
        data->fx[idx].fxfade = 0.5f;
    }
    return ret;
}

#define FamiliarSpit ((struct atreeheader* *)FamiliarSpit)


/* ps2/ml_fmath.c; see the note at unitvector. */
extern void CreateDirMatrix(f32* matrix, f32* direction, f32* up);
extern void PitchMat3(f32* matrix, f32 angle);
extern void RollMat3(f32* matrix, f32 angle);
extern f32 NormalVector2D(f32* vector);
struct Critter;
extern void ReflectVector(f32* vector, f32* normal, f32* out);
extern s32 RandInt(s32 limit);

extern s32 sGoodWizObjHack;
#undef FamiliarSpit

#pragma push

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

static inline void SfxSetLight_i(s32 idx, f32 *color, f32 rad) {
    if (idx < 0) {
        return;
    }
    Effects[idx].lightrad = rad;
    if (color != NULL) {
        Effects[idx].lightcolor[0] = color[0];
        Effects[idx].lightcolor[1] = color[1];
        Effects[idx].lightcolor[2] = color[2];
    } else {
        Effects[idx].lightcolor[0] = unitvector[0];
        Effects[idx].lightcolor[1] = unitvector[1];
        Effects[idx].lightcolor[2] = unitvector[2];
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
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    h = &EffectHeaders[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, vol)) >= 0) {
        MBTreeSetZMod(Effects[idx].node, h->zmod, 1);
        MBTreeSetAlpha(Effects[idx].node, h->alpha, 1);
        Effects[idx].type = (fx_type)type;
    }
    return idx;
}
/* needs #pragma optimize_for_size on: without it StartExplosion saves f23-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr (343 -> 357 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartExplosion(u8 *mat, s32 type, f32 amt)
{
    s32 ret;
    s32 flags;
    f32 rad;
    s32 sound;
    s32 i;
    s32 idx;

    sound = type;
    if (type == 0x1D) {
        sound = 0x16;
    }
    ret = StartFXMissile_i(sound, (f32 *)(mat + 0x30), 0x2B, 0.0f, (f32 *)0, 0, 4, 0);
    switch (type) {
    case 0x1D:
        rad = 12.0f;
        flags = 0x421;
        ScaleFX_i(ret, 2.5f, 1.0f, 2.5f);
        Effects[ret].node->mat[3][1] += 3.0;
        idx = StartFXSubN(0x1D, (f32 *)(mat + 0x30), 0, 0, 0.0f);
        SfxSetMat_i(idx, mat, (f32 *)(mat + 0x30));
        break;
    case 0x18:
        rad = 12.0f;
        flags = 0x421;
        ScaleFX_i(ret, 1.75f, 1.0f, 1.75f);
        Effects[ret].node->mat[3][1] += 2.0;
        break;
    default:
        rad = 6.0f;
        flags = 0x421;
        ScaleFX_i(ret, 1.5f, 1.0f, 1.5f);
        break;
    case 0x17:
        rad = 4.0f;
        flags = 0x11;
        break;
    case 0x19:
        rad = 6.5f;
        flags = 0x800;
        SfxSetMorph_i(ret, 0x1A, 0x1B, 4.0f);
        ScaleFX_i(ret, 3.5f, 1.0f, 3.5f);
        break;
    }
    if (flags & 1) {
        SfxSetLight_i(ret, light_color[0], 2.0 * rad);
    }
    SfxSetDamage_i(ret, flags, 0, amt, rad, 0.0f);
    if (CurWorld == 0xA && type == 0x18) {
        f32 vel[4]; /* 4 floats like the engine's vectors; with vec[3] the stack layout changes */
        for (i = 0; i < 3; i++) {
            f32 maxlen;
            f32 yaw;
            f32 pitch;
            f32 speed;
            maxlen = 0.6 + Random(0.5f);
            speed = 6.0 + Random(3.0f);
            yaw = (-3.141592654) + Random(6.2831855f);
            pitch = 1.0471975513333334 + Random(0.5235988f);
            YawVec3(fvector, vel, yaw);
            PitchVec3(vel, vel, -pitch);
            vel[0] *= speed;
            vel[1] *= speed;
            vel[2] *= speed;
            idx = StartFXMissile_i(0, (f32 *)(mat + 0x30), 0x10020000, maxlen, vel, -1, -1, -1);
            if (idx >= 0) {
                Effects[idx].damageradius = 6.0f;
                Effects[idx].hitcount = 180;
                MBPsysFlame(0, (s32)Effects[idx].node, (f32 *)bvector, maxlen, 0.5f, 2.0f);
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

#define FamiliarSpit ((u32 *)FamiliarSpit)
#define fw_color (*(SfxData *)fw_color)

static inline void SfxSetPhysics_Familiar(Effect *entries, s32 idx, FamiliarFxVec *pos, f32 a0) {
    Effect *ent;

    if (idx >= 0) {
        ent = &entries[idx];
        {
            f32 z = pos->z;
            f32 a = atan2(pos->x, z);
            ent->vel[0] = pos->x;
            ent->vel[1] = pos->y;
            ent->vel[2] = pos->z;
            if (ent->node != NULL) {
                YawMat3(ent->node, a);
            }
        }
        if (a0 >= 0.0) {
            ent->weight = a0;
        }
        ent->colrad = 1.0f;
    }
}

static inline void SfxSetDamage_Familiar(Effect *entries, s32 idx, u32 flags, s32 owner, f32 damage) {
    Effect *ent;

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

static inline void SfxSetLight_Familiar(EffectPage *data, s32 idx, FamiliarFxVec *pos) {
    if (idx >= 0) {
        data->fx[idx].lightrad = 3.0f;
        if (pos != NULL) {
            data->fx[idx].lightcolor[0] = pos->x;
            data->fx[idx].lightcolor[1] = pos->y;
            data->fx[idx].lightcolor[2] = pos->z;
        } else {
            data->fx[idx].lightcolor[0] = unitvector[0];
            data->fx[idx].lightcolor[1] = unitvector[1];
            data->fx[idx].lightcolor[2] = unitvector[2];
        }
    }
}

/* needs #pragma optimize_for_size on: without it StartFamiliarFireBall saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and hoists the fw_color/EffectHeaders address loads into the prologue ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartFamiliarFireBall(s32 idx, s32 pidx, f32 *pos, f32 *dir, f32 speed, f32 amt, f32 weight) {
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 fxidx;
    f32 vel[3];
    FamiliarFxVec *vecs;

    fxidx = StartFXTree((void *)FamiliarSpit[idx], pos, 0x101000E, 0x880, 3.0f);
    if (fxidx < 0) {
        return -1;
    }
    vel[0] = dir[0] * speed;
    vel[1] = dir[1] * speed;
    vel[2] = dir[2] * speed;
    SfxSetPhysics_Familiar(data->fx, fxidx, (FamiliarFxVec *)vel, weight);
    SfxSetDamage_Familiar(data->fx, fxidx, tbl->fam_dmg_type[idx], pidx, amt);
    vecs = (FamiliarFxVec *)tbl->light_color;
    SfxSetLight_Familiar(data, idx, &vecs[tbl->pclr_idx[players[pidx].class_id]]);
    return fxidx;
}
#undef fw_color
#undef FamiliarSpit
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 playEntry(s32 type, s32 pos, s32 flags, s32 treeflags) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *entry;

    if (type < 0 || type >= 0xDA) {
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->info[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = type;
        }
    }
    return idx;
}

s32 StartFXNoLoop(s32 fx, f32 *pos) {
    return playEntry(fx, (s32)pos, 0, 0x800);
}
#undef EffectHeaders

static inline s32 StartFXSub_Missile(s32 sound, s32 pos, s32 flags, f32 vol) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, flags, 0x800, vol);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

static inline void SfxSetPhysics_Missile(EffectPage *data, s32 idx, f32 *pos) {
    if (idx >= 0) {
        Effect *ents = data->fx;
        Effect *ent = &ents[idx];
        if (pos != NULL) {
            f32 z = pos[2];
            f32 a = atan2(pos[0], z);
            ent->vel[0] = pos[0];
            ent->vel[1] = pos[1];
            ent->vel[2] = pos[2];
            if (ent->node != NULL) {
                YawMat3(ent->node, a);
            }
        }
        ent->colrad = ent->weight = 0.0f;
    }
}

static inline void SfxSetHit_Missile(EffectPage *data, s32 idx, s16 a, s32 b, s32 c) {
    data->fx[idx].fxhit = a;
    data->fx[idx].hit_audio = b;
    data->fx[idx].wall_sound = c;
}

s32 StartFXMissile(s32 fx, s32 pos, f32 *vel, s32 flags, s32 fxhit, s32 killsound, s32 wallsnd, f32 maxlen) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx = StartFXSub_Missile(fx, pos, flags, maxlen);
    if (idx < 0) {
        return -1;
    }
    SfxSetPhysics_Missile(data, idx, vel);
    SfxSetHit_Missile(data, idx, fxhit, killsound, wallsnd);
    return idx;
}

#include "common.h"


void SfxSetHitTarget(s32 idx, struct mbnode *tgt, f32 speed) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->targetnode = tgt;
    entry->weight = speed;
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

void SfxSetMorph(s32 idx, s32 fxmorph, s32 fxmorph2, f32 morphtime) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->fxmorph = (s16)fxmorph;
    entry->fxmorph2 = (s16)fxmorph2;
    entry->flags |= 0x4000;
    entry->morphtime = morphtime;
}

#pragma push


/* needs #pragma optimize_for_size on: without it SfxSetStreak saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r29-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetStreak(s32 idx, s32 texidx, s32 color, s32 alpha, f32 scale, f32 fwdmul) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->flags |= 0x40000;
    entry->streak = MBNewPoly(0, 4, texidx, 0);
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
#pragma pop

#pragma push


/* needs #pragma optimize_for_size on: without it SfxSetPhysics saves f30-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r29-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetPhysics(s32 idx, f32 *vel, f32 *pyrvel, f32 weight, f32 colrad) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    if (vel != NULL) {
        f32 z = vel[2];
        f32 yaw = atan2(vel[0], z);
        entry->vel[0] = vel[0];
        entry->vel[1] = vel[1];
        entry->vel[2] = vel[2];
        if (entry->node != NULL) {
            YawMat3(entry->node, yaw);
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
#pragma pop

#include "common.h"


void SfxSetDamage(s32 idx, s32 type, s32 owner, f32 damage, f32 radius, f32 delay) {
    Effect *entry;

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

void SfxSetHit(s32 idx, s32 fxhit, s32 hitaudio, s32 wallsnd) {
    Effect *entry;

    if (idx < 0) {
        return;
    }
    entry = &Effects[idx];
    entry->fxhit = (s16)fxhit;
    entry->hit_audio = hitaudio;
    entry->wall_sound = wallsnd;
}

#pragma push


/* needs #pragma optimize_for_size on: without it SfxSetMat saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void SfxSetMat(s32 fxidx, u8 *mat, f32 *pos) {
    Effect *entry;

    if (fxidx >= 0) {
        entry = &Effects[fxidx];
        if (mat != NULL) {
            CopyMat3((void *)((s32)mat), entry->node);
        }
        if (pos != NULL) {
            entry->node->mat[3][0] = pos[0];
            entry->node->mat[3][1] = pos[1];
            entry->node->mat[3][2] = pos[2];
        }
    }
}
#pragma pop


void SfxSetParent(s32 fxidx, void *parent) {
    Effect *entry;

    if (fxidx >= 0) {
        entry = &Effects[fxidx];
        MBNodeSetParent(entry->node, parent);
        if (entry->atree.root != NULL) {
            MBTreeSetFlags(entry->atree.root->node, 0x10, 0);
        }
    }
}


static inline s32 StartFXSub_WallHit(s32 pos, s32 sound, s32 flags) {
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

s32 AddWallHitCol(f32 *pos, u32 type) {
    s32 idx = StartFXSub_WallHit((s32)pos, WallHitEffects[type & 0xF], 0x880);
    AudioEffect(5, pos);
    return idx;
}

#define fw_color (*(SfxData *)fw_color)


static inline s32 StartFXSub_PlayerHit(EffectPage *data, s32 pos, s32 sound) {
    EffectHeader *sub;
    s32 idx = -1;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        if ((idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, 0x880, 0.0f)) >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

static inline s32 playerHitStartByType(EffectPage *data, s32 pos, s32 *sounds, s32 type) {
    s32 sound = sounds[type];
    return StartFXSub_PlayerHit(data, pos, sound);
}

s32 AddPlayerHitCol(f32 *pos, u32 type, s32 kill) {
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 kind = type & 0xF;

    if (gore_level != 0) {
        if (kill != 0) {
            return playerHitStartByType(data, (s32)pos, tbl->KillHitEffects, kind);
        }
        return playerHitStartByType(data, (s32)pos, tbl->DamageHitEffects, kind);
    }
    if (kill != 0) {
        return playerHitStartByType(data, (s32)pos, tbl->KillBloodEffects, kind);
    }
    return playerHitStartByType(data, (s32)pos, tbl->DamageBloodEffects, kind);
}
#undef fw_color

#define EffectHeaders ((u8 *)EffectHeaders)

static inline s32 StartFXSub_ItemHit(EffectPage *t, s32 type, s32 pos, s32 flags, s32 treeflags) {
    EffectHeader *entry;
    s32 idx = -1;

    if (type < 0 || type >= 0xDA) {
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->info[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, treeflags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = type;
        }
    }
    return idx;
}

static inline s32 SoundId(s32 n) {
    return DamageHitEffects[n];
}

static inline s32 SoundIdAlt(s32 n) {
    return KillHitEffects[n];
}

s32 AddItemHitCol(f32 *pos, s32 type, s32 kill) {
    EffectPage *t = (EffectPage *)EffectHeaders;

    type &= 0xF;
    if (kill != 0) {
        return StartFXSub_ItemHit(t, SoundIdAlt(type), (s32)pos, 0, 0x880);
    }
    return StartFXSub_ItemHit(t, SoundId(type), (s32)pos, 0, 0x880);
}
#undef EffectHeaders


#define fw_color (*(SfxData *)fw_color)

static inline s32 StartFXSub_EnemyHit(EffectPage *data, s32 pos, s32 sound, s32 flags) {
    s32 idx = -1;
    EffectHeader *sub;

    if (sound < 0 || sound >= 0xDA) {
        Errorf("Bad Effect type: %d", sound);
        return -1;
    }
    sub = &data->info[sound];
    if (sub->atree != 0) {
        idx = StartFXTree((void *)sub->atree, (f32 *)pos, 0, flags, 0.0f);
        if (idx >= 0) {
            MBTreeSetZMod((void *)data->fx[idx].node, sub->zmod, 1);
            MBTreeSetAlpha((void *)data->fx[idx].node, sub->alpha, 1);
            data->fx[idx].type = sound;
        }
    }
    return idx;
}

/* Inlined copy of SfxSetMat on the EffectHeaders/Effects view (PS2 AddEnemyHitCol calls
 * SfxSetMat here). */
static inline void SfxSetMat_EnemyHit(EffectPage *data, s32 fxidx, f32 *mat, f32 *pos) {
    Effect *entry;

    if (fxidx >= 0) {
        entry = &((Effect *)data->fx)[fxidx];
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

/* Inlined copy of ScaleFX (defined below) on the same view. */
static inline void ScaleFX_EnemyHit(EffectPage *data, s32 idx, f32 sx, f32 sy, f32 sz) {
    Effect *entry;

    entry = &((Effect *)data->fx)[idx];
    if (entry->node != NULL) {
        MBTreeSetFlags(entry->node, 8, 0);
        entry->node->scale[0] = sx;
        entry->node->scale[1] = sy;
        entry->node->scale[2] = sz;
    }
}

s32 AddEnemyHitCol(f32 *pos, f32 *mat, s32 dmgtype, s32 kill, s32 etype, f32 hht) {
    SfxData *tbl = &fw_color;
    EffectPage *data = (EffectPage *)EffectHeaders;
    s32 type = dmgtype & 0xF;
    s32 sound;
    s32 idx;
    f32 scale;
    Effect *ent;
    u8 unused[8];

    if (etype == 11 || etype == 21) {
        if (kill != 0) {
            sound = tbl->KillAltEffects[type];
        } else {
            sound = tbl->DamageAltEffects[type];
        }
        scale = 0.5 * hht;
    } else if (etype == 29 || etype == 5 || gore_level != 0) {
        if (kill != 0) {
            sound = tbl->KillHitEffects[type];
        } else {
            sound = tbl->DamageHitEffects[type];
        }
        scale = 1.0f;
    } else {
        if (kill != 0) {
            sound = tbl->KillBloodEffects[type];
        } else {
            sound = tbl->DamageBloodEffects[type];
        }
        scale = 0.5 * hht;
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
    if (mat != NULL) {
        SfxSetMat_EnemyHit(data, idx, mat, NULL);
    }
    ScaleFX_EnemyHit(data, idx, scale, scale, scale);
    ent = &((Effect *)data->fx)[idx];
    MBTreeSetZMod(ent->node, 0.5 + scale * data->info[type].zmod, 1);
    return idx;
}
#undef fw_color

#pragma push



/* needs #pragma optimize_for_size on: without it ScaleFX saves f29-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr ; no pragma-free source found */
#pragma optimize_for_size on
void ScaleFX(s32 idx, f32 sx, f32 sy, f32 sz) {
    Effect *entry;

    entry = &Effects[idx];
    if (entry->node != NULL) {
        MBTreeSetFlags(entry->node, 8, 0);
        entry->node->scale[0] = sx;
        entry->node->scale[1] = sy;
        entry->node->scale[2] = sz;
    }
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it StartFXMat saves/restores r30-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
s32 StartFXMat(s32 fxtype, u8 *mat) {
    s32 ret;
    Effect *p;
    s32 pad;

    pad = 0;
    ret = StartFXSub(fxtype, (f32 *)((s32)(mat + 0x30)), 0, 0x800, 0.0f);
    if (ret >= 0) {
        p = &Effects[ret];
        if (mat != NULL) {
            CopyMat3((void *)((s32)mat), p->node);
        }
    }
    return ret;
}
#pragma pop


#define EffectHeaders ((u8 *)EffectHeaders)
s32 StartFXSub(s32 type, f32 *pos, s32 flags, s32 mbflags, f32 maxlen) {
    EffectPage *t = (EffectPage *)EffectHeaders;
    s32 idx = -1;
    EffectHeader *entry;

    if (type < 0 || type >= 0xDA) {
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    entry = &t->info[type];
    if (entry->atree != 0) {
        idx = StartFXTree((void *)entry->atree, (f32 *)pos, flags, mbflags, maxlen);
        if (idx >= 0) {
            MBTreeSetZMod((void *)t->fx[idx].node, entry->zmod, 1);
            MBTreeSetAlpha((void *)t->fx[idx].node, entry->alpha, 1);
            t->fx[idx].type = type;
        }
    }
    return idx;
}
#undef EffectHeaders

#define unitmat ((char *)unitmat)
s32 StartFXTree(void *atreehdr, f32 *pos, s32 flags, s32 mbflags, f32 maxlen) {
    s32 idx;
    Effect *p;
    animinfo *sub;
    s32 nframes;
    struct mbnode *heap;

    if (atreehdr == 0) {
        return -1;
    }
    idx = FindEffectIdx();
    p = &Effects[idx];
    p->atree.root = AtreeInitSub(atreehdr, &p->atree, 0, mbflags, 0);
    if (p->atree.root == NULL) {
        return -1;
    }
    if (mbflags & 0x2000) {
        heap = MBFirstParentNode;
    } else if (mbflags & 0x800) {
        heap = SfxParentNode;
    } else {
        heap = MBObjectParentNode;
    }
    p->node = MBNewNode(heap, (const f32 *)unitmat, 1);
    if (p->node == NULL) {
        AtreeDelete(&p->atree);
        return -1;
    }
    MBNodeSetParent(p->atree.root->node, p->node);
    sub = &p->atree.animinfo;
    if (maxlen > 0.0) {
        p->endtime = ATime + maxlen;
        sub->repeat = 1;
    } else {
        nframes = sub->seqheader->numframes;
        if (nframes == 0) {
            sub->repeat = 1;
            nframes = 30;
        }
        p->endtime = 0.00111111 * ((f32)nframes * (f32)sub->seqheader->framerate) + ATime;
    }
    if (flags & 0x20000000) {
        sub->repeat = 0;
    }
    p->maxtime = p->endtime - ATime;
    p->flags = flags;
    if (pos != NULL) {
        p->node->mat[3][0] = pos[0];
        p->node->mat[3][1] = pos[1];
        p->node->mat[3][2] = pos[2];
    }
    return idx;
}
#undef unitmat

#pragma push
/* needs #pragma optimize_for_size on: without it ProcessEffects saves f14-f31 with inline stfd/lfd instead of _savefpr_14/_restfpr_14 and is scheduled differently (2309 -> 2350 instructions) ; no pragma-free source found */
#pragma optimize_for_size on
#define players ((u8 *)players)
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
        Errorf("Bad Effect type: %d", type);
        return -1;
    }
    h = &page->info[type];
    if (h->atree != NULL && (idx = StartFXTree(h->atree, pos, fla, flb, time)) >= 0) {
        ef = (Effect*)((char*)page->fx + idx * sizeof(Effect));
        np = &ef->node;
        MBTreeSetZMod(*np, h->zmod, 1);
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
        MBTreeSetZMod(*np, h->zmod, 1);
        MBTreeSetAlpha(*np, h->alpha, 1);
        ef->type = (fx_type)type;
    }
    return idx;
}

static inline f32 fabsf_pe(f32 x) { *(u32*)&x &= 0x7fffffff; return x; }

/* Per-frame walk of Effects[0..NumEffects): motion (vel/pyrvel/weight/drag),
 * floor and wall collision, damage to players, enemies, critters and items,
 * morphs (ChangeEffect), streaks (UpdateFXStreak), item spawning (AddItem,
 * additem) and boss hooks. Frame 0x2F0 bytes. */
void ProcessEffects(void)
{
    f32* m;
    f32* camz;
    f32* wn;
    EffectHeader* info90;
    s32 i;
    f32 mat[16];
    f32 tmat[16];
    f32 p1[3];
    f32 p2[3];
    f32 delta[3];
    f32 dir[3];
    f32 colp[4];
    f32 unused1[1];
    f32 bosspos[4];
    f32 unused2[3];
    f32 rad;
    f32 timeleft;
    f32 fade;
    f32 collisionDamage;

    if ((paused | help) != 0) {
        return;
    }

    camz = Cam[0].mat[2];
    info90 = &EffectHeaders[FX_LEGEND1];
    wn = wall_col.mtx[1];
    for (i = 0; i < NumEffects; i++) {
        Effect* e;
        s32 moved;
        s32 hit;
        s32 mode;
        s32 j;
        s32 fi = i;
        s32 collision;
        s32 oldhitcount;
        s32 super;
        s32 powner;
        s32 ow;
        Player* ownp;
        f32 hitdtime;
        f32 dmgfrac;

        e = &Effects[i];
        if (Effects[i].endtime <= 0.0 || e->node == NULL) {
            continue;
        }

        collision = 0;
        hit = 0;
        moved = 0;
        mode = 0;
        GetWorldMat(e->node, mat, NULL);
        p1[0] = mat[12];
        p1[1] = mat[13];
        p1[2] = mat[14];

        if ((e->flags & 0x40000000) && e->targetnode != NULL) {
            GetWorldMat(e->targetnode, tmat, NULL);
            delta[0] = tmat[12] - mat[12];
            delta[1] = tmat[13] - mat[13];
            delta[2] = tmat[14] - mat[14];
            NormalVector(delta);
            e->vel[0] = delta[0] * e->weight;
            e->vel[1] = delta[1] * e->weight;
            e->vel[2] = delta[2] * e->weight;
            p2[0] = p1[0] + e->vel[0] * SPF;
            p2[1] = p1[1] + e->vel[1] * SPF;
            p2[2] = p1[2] + e->vel[2] * SPF;
            moved = 1;
        } else if (!((e->flags & 0x4000) && (e->flags & 0x8000))) {
            if (e->vel[0] || e->vel[1] || e->vel[2]) {
                p2[0] = p1[0] + e->vel[0] * SPF;
                p2[1] = p1[1] + e->vel[1] * SPF;
                p2[2] = p1[2] + e->vel[2] * SPF;
                moved = 1;
            } else {
                p2[0] = p1[0];
                p2[1] = p1[1];
                p2[2] = p1[2];
            }
            e->vel[0] -= e->dragx * SPF;
            e->vel[1] -= e->weight * SPF;
            e->vel[2] -= e->dragz * SPF;
        } else {
            p2[0] = p1[0];
            p2[1] = p1[1];
            p2[2] = p1[2];
        }

        if (moved && p2[1] + 2.0 * e->colrad < WldBtm - 25.0) {
            e->type = FX_NONE;
            DeleteEffect(i, 1);
            continue;
        }

        if (e->flags & 0x20000) {
            CreateDirMatrix(mat, e->vel, camz);
            moved = 1;
        } else {
            if (e->pyrvel[0]) {
                PitchMat3(mat, -e->pyrvel[0] * SPF);
                moved = 1;
            }
            if (e->pyrvel[1]) {
                YawMat3((struct mbnode*)mat, e->pyrvel[1] * SPF);
                moved = 1;
            }
            if (e->pyrvel[2]) {
                RollMat3(mat, e->pyrvel[2] * SPF);
                moved = 1;
            }
        }

        timeleft = e->endtime - ATime;
        {
            f32 lightScale;
            atreeheader* hdr; /* fxhit definition; its first sequence's numframes sizes the hit radius */

            if (e->flags & 0x20) {
                if (e->flags & 0x10) {
                    mode = 2;
                    hitdtime = (f32)(1.0 < timeleft ? 1.0 : (f64)timeleft);
                } else {
                    mode = 1;
                    hitdtime = (f32)(timeleft + 0.066667);
                }
            } else if (e->webtime > 0.0f) {
                mode = 4;
                hitdtime = 0.0f;
            } else {
                mode = 0;
                hitdtime = 0.25f;
            }

            super = e->damagetype & DMG_SUPER;
            if (e->fxhit > 0 &&
                (hdr = EffectHeaders[e->fxhit].atree) != NULL &&
                !(e->flags & 0x20) && !super) {
                f32 fframes = hdr->seq->numframes;
                f32 mframes = hdr->seq->numframes;
                if (fframes > 0.0) {
                    hitdtime = (f32)(0.0333333333 * mframes);
                }
            }

            if (e->flags & 0x800000) {
                fade = 0.0f;
            } else if (super) {
                fade = (f32)(3.0 + hitdtime);
            } else if ((e->flags & 0x20) && hitdtime < 1.0) {
                fade = 1.0f;
            } else if (hitdtime < 0.2) {
                fade = 0.2f;
            } else {
                fade = hitdtime;
            }

            if (mode == 2 || mode == 4) {
                lightScale = 1.0f;
                rad = e->damageradius;
                dmgfrac = 1.0f;
            } else if (mode != 0) {
                f32 maxtime = e->maxtime - e->damagedelay;
                f32 phase;

                if (timeleft > maxtime) {
                    phase = 0.0f;
                } else if (maxtime <= 0.0333333333) {
                    phase = 1.0f;
                } else {
                    phase = timeleft / maxtime;
                }
                if (phase > 0.33) {
                    rad =
                        (f32)(e->damageradius *
                              (0.33 + (1.0 - phase)));
                    dmgfrac =
                        (f32)(1.5 * (phase - 0.33));
                } else {
                    rad = 0.0f;
                    dmgfrac = 0.0f;
                }

                if (maxtime <= 0.0333333333) {
                    lightScale = 1.0f;
                } else if (timeleft < maxtime) {
                    f32 phaseIn = (f32)(1.0 - timeleft / maxtime);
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
                rad = e->colrad;
                dmgfrac = 1.0f;
            }
            collisionDamage = e->damage * dmgfrac;

            if (e->lightrad > 0.0f) {
                colp[0] = p2[0];
                colp[1] = p2[1];
                colp[2] = p2[2];
                colp[1] += 1.0;
                MBPosLightNew(colp, e->lightcolor,
                            lightScale * (e->lightrad * sfx_lightradmul),
                            sfx_lightattn);
            }
        }
        if (e->dmgdebug != NULL && (e->flags & 0x20)) {
            f32 scale = (f32)(0.01 * rad);
            f32 mid = e->mindp <= -1.0 ? scale : 0.5 * scale;
            ((Effect*)(void*)e)->dmgdebug->scale[0] = scale;
            e->dmgdebug->scale[1] = mid;
            e->dmgdebug->scale[2] = scale;
        }
        if (e->fxfade > 0.0 && e->fxhit <= 0 && timeleft < e->fxfade) {
            MBTreeSetAlpha(
                e->node,
                (s32)(255.0 * (f32)(1.0 - timeleft / e->fxfade)), 1);
        }
        if (e->flags & 0x08410000) {
            MBTreeClearFlags(e->node, 8, 0);
        }
        if (e->flags & 0x08000000) {
            f32 elapsed = e->maxtime - timeleft;
            if (elapsed < 1.0 / e->maxtime) {
                f32 scale = 0.99 * elapsed * e->maxtime + 0.01;
                MBTreeSetFlags(e->node, 8, 0);
                e->node->scale[0] = scale;
                e->node->scale[1] = scale;
                e->node->scale[2] = scale;
            }
        } else if (e->flags & 0x10000) {
            f32 elapsed = e->maxtime - timeleft;
            if (elapsed < 0.1) {
                f32 scale = 5.0 * elapsed + 0.5;
                MBTreeSetFlags(e->node, 8, 0);
                e->node->scale[0] = scale;
                e->node->scale[1] = scale;
                e->node->scale[2] = scale;
            }
        }
        if ((e->flags & 0x400000) && e->fxhit == 0 && timeleft < 0.2) {
            f32 scale = 5.0 * timeleft + 0.001;
            MBTreeSetFlags(e->node, 8, 0);
            e->node->scale[0] = scale;
            e->node->scale[1] = scale;
            e->node->scale[2] = scale;
        }
        if (e->streak != NULL) {
            UpdateFXStreak(e, (f32 *)p2);
        }

        dir[0] = mat[8];
        dir[1] = mat[9];
        dir[2] = mat[10];
        NormalVector2D(dir);
        powner = ow = e->owner;
        if (ow < 0 || powner > 4) {
            powner = 0;
            ownp = NULL;
        } else {
            ownp =
                (Player*)(players + (powner - 1) * 13148);
        }
        oldhitcount = e->hitcount;

        /* Player hits (flags & 1). With a radius mode (expanding, flags & 0x20,
         * or sticky) every active player is tested; otherwise the swept
         * MissileCollidePlayer test is used. */
        if (e->flags & 1) {
            if (mode != 0) {
                if (rad > 0.0 && !(e->flags & 0x200)) {
                    s32 damagetype = e->damagetype;

                    if (collisionDamage < 5.0f) {
                        damagetype &= ~0x170;
                        damagetype |= DMG_NOHITFX;
                    }
                    for (j = 0; j < 4; j++) {
                        Player* player =
                            (Player*)(players + j * 13148);
                        f32* ppos;
                        f32 dist;
                        f32 mindp;
                        f32 sumr;
                        f32 dp;

                        if (player->state != 1 ||
                            Time < player->fxhittime ||
                            player->index == e->owner - 1) {
                            continue;
                        }
                        ppos = player->effectpos;
                        delta[0] = ppos[0] - p2[0];
                        delta[1] = ppos[1] - p2[1];
                        delta[2] = ppos[2] - p2[2];
                        if (fabsf_pe(delta[1]) > player->col_height + rad) {
                            continue;
                        }
                        dist = NormalVector2D(delta);
                        sumr = rad + player->col_radius;
                        if (dist > sumr) {
                            continue;
                        }
                        if (dist > 10.0 &&
                            ItemLineCollide(p2, ppos, ppos, 1, 0.1f) >= 0) {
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
                            player->fxhittime = Time + 0.5;
                        } else if (collisionDamage > 2.0f) {
                            player->fxhittime = Time + hitdtime;
                        }
                    }
                }
            } else {
                Player* player;
                f32 r = rad;

                if (e->flags & 0x200) {
                    r = 0.01f;
                }
                player = (Player*)MissileCollidePlayer(r, p1, p2, colp);
                if (player != NULL && player->index != e->owner - 1) {
                    if ((e->flags & 0x200) == 0) {
                        if (player->shield_flags & 0x01020000) {
                            AudioWeaponReflect(0, colp);
                            e->flags |= 8;
                            moved = 1;
                            e->flags &= ~0xc00;
                            e->vel[0] = -1.0 * e->vel[0];
                            e->vel[1] = -1.0 * e->vel[1];
                            e->vel[2] = -1.0 * e->vel[2];
                            p2[0] += e->vel[0] * SPF;
                            p2[1] += e->vel[1] * SPF;
                            p2[2] += e->vel[2] * SPF;
                            if (e->flags & 0x20000) {
                                CreateDirMatrix(mat, e->vel,
                                                camz);
                                moved = 1;
                            }
                            if (e->endtime > ATime + 10.0) {
                                e->endtime = ATime + 10.0;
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
                            if (Time >= player->fxhittime) {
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
                                    if (ownp != NULL &&
                                        super != 0 &&
                                        hitdtime < 1.0) {
                                        hitdtime = 1.0f;
                                    }
                                    player->fxhittime =
                                        Time + hitdtime;
                                }
                            } else {
                                playerHit = 0;
                            }
                            if (super != 0) {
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
                                            CopyMat4(floor_col.mtx,
                                                     impactMat);
                                            impactMat[13] += 0.1;
                                        } else {
                                            CopyMat3(unitmat,
                                                     impactMat);
                                        }
                                    }
                                    e->damagetype &= ~DMG_SUPER;
                                }
                            } else {
                                p2[0] = colp[0];
                                p2[1] = colp[1];
                                p2[2] = colp[2];
                                moved = 1;
                            }
                            hit = playerHit != 0 ? 3 : 2;
                        }
                    } else if (e->maxtime - timeleft > 0.1) {
                        hit = -1;
                    }
                } else if (player != NULL && e->maxtime - timeleft > 0.2) {
                    hit = -1;
                }
                if (super != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 8)) {
            s32 enemyIndex;
            if (mode != 0) {
                if (rad > 0.0 && !(e->flags & 0x400)) {
                StartEnemyGrid(p2, rad);
                while ((enemyIndex = NextGridEnemy()) >= 0) {
                    Enemy* enemy =
                        (Enemy*)((u8 *)enemies + enemyIndex * 916);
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
                        Time < enemy->fxhittime[powner]) {
                        continue;
                    }
                    delta[0] = enemy->objgrp.coll_pos[0] - p2[0];
                    delta[1] = enemy->objgrp.coll_pos[1] - p2[1];
                    delta[2] = enemy->objgrp.coll_pos[2] - p2[2];
                    enemyDist = NormalVector2D(delta);
                    if (enemyDist > rad + enemy->rad) {
                        continue;
                    }
                    if (e->mindp > -1.0) {
                        enemyMindp = e->mindp;
                        enemyDp = delta[0] * dir[0] + delta[2] * dir[2];
                        if (enemyDist < 0.2 * (rad + enemy->rad)) {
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
                        (Enemy *)enemy, collisionDamage, powner - 1,
                        e->damagetype, 0, delta, 2);
                    if (damage >= 0) {
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            enemy->fxhittime[powner] =
                                Time + fade;
                        }
                        enemy->fxhitidx = i;
                        if (powner > 0) {
                            PlayerDamagedEnemy(
                                ownp, enemy,
                                enemyState, damage, 0);
                        }
                        if (Effects[i].fxhit >= 0) {
                            StartFXSub_ProcessEffects(Effects[i].fxhit, enemy->objgrp.attn_pos, 0,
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
                    Enemy* enemy;

                    enemyIndex = MissileCollideEnemy(
                        rad, p1, p2, colp, powner, noHit, start);
                    if (enemyIndex < 0) {
                        break;
                    }
                    enemy = (Enemy*)((u8 *)enemies + enemyIndex * 916);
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
                            (Enemy *)enemy, collisionDamage, powner - 1,
                            e->damagetype, colp, delta, 2);
                        if (damage >= 0) {
                            if (collisionDamage > 2.0f &&
                                !(e->flags & 0x00800000)) {
                                enemy->fxhittime[powner] =
                                    Time + fade;
                                e->flags &= ~0x01000000;
                            }
                            if (powner > 0) {
                                PlayerDamagedEnemy(
                                    ownp, enemy,
                                    enemyState, damage, 0);
                            }
                            hit = damage != 0 ? 3 : 2;
                        } else {
                            hit = 2;
                        }
                        if (super == 0) {
                            p2[0] = colp[0];
                            p2[1] = colp[1];
                            p2[2] = colp[2];
                            moved = 1;
                        }
                    } else {
                        if (e->maxtime - timeleft > 0.0667) {
                            hit = -1;
                        }
                    }
                    if (super == 0) {
                        break;
                    }
                    start = enemyIndex + 1;
                } while (1);
                if (super != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 8) && NumCritterInsts != 0) {
            Critter* critter;
            if (mode != 0) {
                if (rad > 0.0 && !(e->flags & 0x400)) {
                CritterCollideStart(p2, rad, 0);
                for (;;) {
                    s32 damage;

                    critter = (void *)CritterExpCollide(
                        p2, dir, delta, rad, e->mindp, fade,
                        e->id);
                    if (critter == NULL) {
                        break;
                    }
                    CritterSetFxHitTime(fade, critter, e->id);
                    if (critter->hdr->desc->etype == 4 &&
                        (e->flags & 0x800)) {
                        continue;
                    }
                    e->hitcount++;
                    damage = CritterDamage(
                        critter, collisionDamage, powner - 1,
                        e->damagetype, 0, delta, 2);
                    if (damage >= 0 && e->fxhit >= 0) {
                        StartFXSub_ProcessEffects(e->fxhit, critter->attn_pos, 0,
                                       0x880, 0.0f);
                    }
                }
                }
            } else {
                CritterCollideStart(p2, rad, 0);
                critter = CritterLineCollide(rad, fade, p1, p2,
                                             colp, e->id, 0);
                if (critter != NULL) {
                    CritterSetFxHitTime(fade, critter, e->id);
                    if (critter->hdr->desc->etype == 4) {
                        super = 0;
                    }
                    if (!(e->flags & 0x400) &&
                        !(critter->hdr->desc->etype == 4 &&
                          (e->flags & 0x800))) {
                        s32 damage;

                        delta[0] = e->vel[0];
                        delta[1] = e->vel[1];
                        delta[2] = e->vel[2];
                        e->hitcount++;
                        NormalVector(delta);
                        damage = CritterDamage(
                            critter, collisionDamage, powner - 1,
                            e->damagetype, colp, delta, 2);
                        if (damage >= 0) {
                            hit = damage != 0 ? 3 : 2;
                        } else {
                            hit = 2;
                        }
                        if (super == 0) {
                            p2[0] = colp[0];
                            p2[1] = colp[1];
                            p2[2] = colp[2];
                            moved = 1;
                        }

                        if ((u32)(QuestItemState - 2) <= 1) {
                            switch (BossType) {
                            case 34:
                                critter->freezetex = MBOX_FindTexture_Sub(
                                    "SEETHROUGH", 0, item_model2,
                                    item_model2, 1);
                                critter->freezetime = 1200;
                                QuestItemState = 4;
                                break;
                            case 36:
                            {
                                s32 effect;

                                critter->blindtime = 1800;
                                bosspos[0] = 0.0f;
                                bosspos[1] = 6.0f;
                                bosspos[2] = 0.0f;
                                effect = StartFXSubGutsH(info90, FX_LEGEND1, bosspos,
                                                        0, 0x400880, 28.0f);
                                SfxSetParent(effect, critter->root);
                                QuestWallSfx = effect;
                                QuestItemState = 4;
                                break;
                            }
                            case 38:
                                MBSetObject(
                                    critter->eyenode->child,
                                    (s32)MBOX_FindObject("PBOSSQEYEBALL"));
                                critter->blindtime = 18000;
                                break;
                            }
                            AudioLegendItem(3, p2);
                            if (hit < 2) {
                                hit = 2;
                            }
                        }
                        if (QuestItemState == 5 && BossType == 35) {
                            QuestItemState = 6;
                        }
                    } else {
                        if (e->maxtime - timeleft > 0.0667) {
                            hit = -1;
                        }
                    }
                }
                if (super != 0) {
                    hit = 0;
                }
            }
        }

        if (hit == 0 && (e->flags & 2)) {
            Item* item;
            if (mode != 0) {
                f32 itemRadius = rad;
                s32 itemIndex;

                if (e->damagetype & DMG_EXPLODE) {
                    itemRadius -= 1.5;
                    if (itemRadius < 0.0f) {
                        itemRadius = 0.0f;
                    }
                }
                if (itemRadius > 0.0) {
                    StartItemGrid(p2, itemRadius);
                    ownp =
                        (Player*)(players + (powner - 1) * 13148);
                    while ((itemIndex = NextGridItem()) >= 0) {
                        f32 itemDist;
                        f32 itemHit;
                        f32 itemMindp;
                        f32 itemDp;
                        s32 skip;
                        s32 special;
                        s32 noDmg;

                        item = &Items[itemIndex];
                        special = 0;
                        if (item->info->type == 2) {
                            s32 dt = item->data.container.index;
                            if (dt >= 0 &&
                                WorldInfo.iteminfo[dt].type == 4) {
                                special = 1;
                            }
                        }
                        if (special == 0) {
                            skip = SfxSkipItem(
                                item, e->flags, (u32)e->damagetype);
                            if (skip == 1) {
                                continue;
                            }
                        } else {
                            skip = 0;
                        }
                        if (!(e->flags & DMG_NOHITFX) &&
                            Time < item->fxhittime) {
                            continue;
                        }

                        delta[0] = item->objgrp.coll_pos[0] - p2[0];
                        delta[1] = item->objgrp.coll_pos[1] - p2[1];
                        delta[2] = item->objgrp.coll_pos[2] - p2[2];
                        itemDist = NormalVector2D(delta);
                        if (itemDist > itemRadius + item->info->info.radius) {
                            continue;
                        }
                        if (e->mindp > -1.0) {
                            itemMindp = e->mindp;
                            itemDp = delta[0] * dir[0] + delta[2] * dir[2];
                            if (itemDist <
                                0.2 * (itemRadius + item->info->info.radius)) {
                                itemMindp *= 0.85;
                            }
                            if (itemDp < itemMindp) {
                                continue;
                            }
                        }
                        if (!(ItemCollSub(item, p1, p2, colp,
                                          itemRadius, itemRadius) >= 0.0)) {
                            continue;
                        }
                        if ((e->damagetype & DMG_HEAL) && powner > 0) {
                            HealItem(item, ownp, dmgfrac);
                        }
                        if (skip != 0) {
                            continue;
                        }
                        e->hitcount++;
                        itemHit = DamageItem(item, collisionDamage,
                                             (u32)e->damagetype,
                                             powner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && powner > 0) {
                            PlayerDamagedItem(ownp, (struct item *)item, noDmg);
                        }
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            item->fxhittime =
                                Time + hitdtime;
                        }
                    }
                }
            } else {
                item = WeaponItemCollide(
                    rad, p1, p2, colp, 1, powner - 1);
                if (item != NULL) {
                    s32 skip = SfxSkipItem(
                        item, e->flags, (u32)e->damagetype);
                    if (e->damagetype & DMG_POISONGAS) {
                        skip = 1;
                    }
                    if (skip == 0) {
                        f32 itemHit;
                        s32 noDmg;

                        if (super == 0) {
                            p2[0] = colp[0];
                            p2[1] = colp[1];
                            p2[2] = colp[2];
                            moved = 1;
                        }
                        e->hitcount++;
                        itemHit = DamageItem(item, collisionDamage,
                                             (u32)e->damagetype,
                                             powner - 1);
                        if (itemHit == 0.0) {
                            noDmg = 1;
                        } else {
                            noDmg = 0;
                        }
                        if (itemHit >= 0.0f && powner > 0) {
                            PlayerDamagedItem(
                                (Player *)(players + (powner - 1) * 13148),
                                (struct item *)item,
                                noDmg);
                        }
                        if (collisionDamage > 2.0f &&
                            !(e->flags & 0x00800000)) {
                            item->fxhittime =
                                Time + hitdtime;
                        }
                        hit = itemHit < -1.0 ? -1
                              : itemHit < 0.0 ? 1
                              : noDmg ? 3 : 2;
                    } else {
                        hit = 1;
                    }
                    if (super != 0) {
                        if (item->info->type == 10 &&
                            item->data.obsticle.subtype == 41 && item->health > 0) {
                            e->fxhit = -1;
                        } else {
                            hit = 0;
                        }
                    }
                }
            }
        }

        if (hit == 0 && (e->flags & 4)) {
            void* wall = WeaponWallCollide(0.5 * rad, p1, p2,
                                           colp);
            if (wall != NULL) {
                u32 wallFlags = WorldObjGetAllFlags(wall);

                if (((worldcol *)water_col)->obj != NULL) {
                    collision = 1;
                }
                p2[0] = colp[0];
                p2[1] = colp[1];
                p2[2] = colp[2];
                moved = 1;
                if (((worldobj*)wall)->flags & 4) {
                    p2[1] += 2.0;
                }
                if ((wallFlags & 0xF0000) == 0x40000 ||
                    (wallFlags & 0xF0000) == 0x50000) {
                    WorldObjectExplode(wall, colp);
                }
                if (e->damagetype & DMG_REFLECT) {
                    if (e->wall_sound != 0 && powner > 0) {
                        AudioWeaponReflect(0, colp);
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
                    if (e->endtime > ATime + 10.0) {
                        e->endtime = ATime + 10.0;
                    } else {
                        e->endtime -= 1.0;
                    }
                } else {
                    hit = 1;
                }
            }
        }

        if (hit == 0 && (e->flags & 0x40) && e->vel[1] < 0.1) {
            f32 floor = 0.1 + FloorPos(p2, 0, WldBtm, rad);
            if (p2[1] - floor < 0.1) {
                e->vel[0] = 0.0f;
                moved = 1;
                e->vel[1] = 0.0f;
                e->vel[2] = 0.0f;
                p2[1] = floor;
                e->weight = 0.0f;
            }
        }

        if (e->damageradius > 0.0 && !(e->flags & 0x4020) &&
            ATime >= e->endtime - 0.0667) {
            if (e->flags & 0x10000000) {
                s32 c0 = RandInt(6);
                s32 c1 = RandInt(6);
                s32 count = e->hitcount - (e->hitcount >> 2) +
                            RandInt(e->hitcount >> 1);
                struct mbnode* fireNode;
                /* result unused, but the call still advances the random sequence */
                Random(0.5f);
                fireNode = MBNewNode(SfxParentNode, mat, 1);
                MBPsysFirework(0, (s32)fireNode, e->damageradius, 0.0f, count,
                               fw_color[c0], fw_color[c1], 0xff000000,
                               0.01f, 0.2f, 0.1f);
                hit = -2;
            } else {
                hit = 1;
            }
        }
        if (super != 0 && (e->damagetype & DMG_TURBO) &&
            e->hitcount > oldhitcount) {
            e->damage *= 0.5;
            if (e->damage < 1.0) {
                e->damagetype &= ~DMG_SUPER;
            }
        }
        if (hit == -1 && e->fxhit > 0 && e->damageradius > 0.0f) {
            hit = 1;
        }
        if (e->minendtime > 0.0 && ATime < e->minendtime) {
            hit = 0;
        }

        if (hit < 0) {
            e->endtime = ATime;
            e->atree.animinfo.repeat = 0;
        } else if (hit != 0) {
            s32 morph;
            if (collision != 0) {
                AudioSplash(colp);
            } else if (hit == 1) {
                if (e->wall_sound != 0) {
                    AudioEffect(e->wall_sound, colp);
                }
            } else if (e->hit_audio != 0) {
                AudioEffect(e->hit_audio, colp);
            }
            morph = e->fxhit;
            if (morph <= 0 && hit == 1) {
                morph = WallHitEffects[e->damagetype & 0xf];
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
                    e->endtime = ATime + e->webtime;
                    e->maxtime = e->endtime - ATime;
                    e->atree.animinfo.repeat = 0;
                    e->flags &= 0xfe7dfbf9;
                    e->flags |= 0x00100000;
                } else {
                    animinfo* ai = &e->atree.animinfo;

                    e->endtime =
                        0.00111111 *
                            ((f32)ai->seqheader->numframes * (f32)ai->seqheader->framerate) +
                        ATime;
                    e->maxtime = e->endtime - ATime;
                    ai->repeat = 0;
                    if (e->damageradius > 0.0) {
                        e->flags &= 0xf67cfbfb;
                        if (!(e->damagetype & DMG_MAGIC)) {
                            e->flags &= ~2;
                        }
                        e->flags |= 0x28;
                        if (powner != 0) {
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
                    mat[12] = p2[0];
                    mat[13] = p2[1];
                    mat[14] = p2[2];
                    if (FloorCollide(m + 12, NULL, 1, 0, 1.0 + e->colrad,
                                     5.0 + e->colrad, -10.0f)) {
                        CopyMat4(floor_col.mtx, m);
                        mat[13] += 0.1;
                    } else {
                        CopyMat3(unitmat, m);
                    }
                    p2[0] = mat[12];
                    p2[1] = mat[13];
                    p2[2] = mat[14];
                    moved = 1;
                }
                if (e->flags & 0x04000000) {
                    BossGenerateEnemy((f32 (*)[4])mat);
                    e->flags &= ~0x04000000;
                    e->flags |= 0x400;
                }
            } else {
                e->endtime = ATime;
                e->atree.animinfo.repeat = 0;
            }
        }

        if (ATime >= e->endtime - 0.03332 &&
            !(e->flags & 0x80000)) {
            s32 morph = e->fxmorph;
            if ((e->flags & 0x4000) && morph > 0 &&
                morph < MAXEFFECTTYPES) {
                ChangeEffect(i, morph, 0);
                if (e->morphtime > 0.0) {
                    e->endtime = ATime + e->morphtime;
                } else {
                    animinfo* ai = &e->atree.animinfo;
                    e->endtime =
                        0.00111111 *
                            ((f32)ai->seqheader->numframes * (f32)ai->seqheader->framerate) +
                        ATime;
                }
                e->maxtime = e->endtime - ATime;
                if (e->fxmorph2 > 0) {
                    e->fxmorph = e->fxmorph2;
                    e->fxmorph2 = 0;
                    e->morphtime = 0.0f;
                } else {
                    e->flags &= ~0x4000;
                    e->damageradius = 0.0f;
                }
                e->atree.animinfo.repeat = 1;
            } else {
                Item* item;

                if (e->flags & 0x02000000) {
                    AddItem(3, 0, "BOSSGEN", mat);
                }
                if (e->flags & 0x04000000) {
                    BossGenerateEnemy((f32 (*)[4])mat);
                }
                if ((item = e->additem) != NULL) {
                    Item* spawned;
                    item->minoff = 0;
                    MBTreeClearFlags((spawned = item)->objgrp.node, 2, 0);
                    if (item->info->type == 1) {
                        item->data.powerup.nograb = 10;
                    }
                    item->objgrp.worldmat[3][0] = mat[12];
                    item->objgrp.worldmat[3][1] = mat[13];
                    item->objgrp.worldmat[3][2] = mat[14];
                    PlaceItem(spawned);
                }
                DeleteEffect(i, 1);
                continue;
            }
        }

        if (ATREE_ROOT(e) != NULL) {
            AnimateATree(&e->atree, 0, 0);
        }
        if (moved) {
            mat[12] = p2[0];
            mat[13] = p2[1];
            mat[14] = p2[2];
            CopyMat4(mat, e->node);
            UnparentMatrix((f32*)e->node, e->node->parent);
        }
    }
}


extern s32 sGoodWizObjHack;
#undef FamiliarSpit
#undef players
#pragma pop

#include "common.h"

s32 SfxSkipItem(Item *ip, u32 flags, u32 dmgtype) {
    u32 *info = (u32 *)ip->info;
    s32 r = 0;
    u32 type = info[0];
    s32 sub = info[1];

    switch (type) {
    case 3:
        if (flags & 0x1000) {
            r = 1;
        }
        break;
    case 10:
        if (sub != 0x29 && (flags & 0x1000)) {
            r = 1;
        }
        if (dmgtype & 0x200) {
            r = 1;
        }
        if (ip->armor == -1 && !(dmgtype & 0x400)) {
            r = 1;
        }
        if (r != 0 && (dmgtype & 0x800000)) {
            r = 2;
        }
        break;
    case 2:
        if (sub == 0x2B && (flags & 0x1000)) {
            r = 1;
        }
        if (ip->armor == -1 && !(dmgtype & 0x600)) {
            r = 1;
        }
        break;
    case 1:
        if (flags & 0x100) {
            if ((dmgtype & 0x800000) && (sub == 3 || sub == 1)) {
                r = 2;
            } else {
                r = 1;
            }
        }
        if (ip->armor == -1 && !(dmgtype & 0x600)) {
            r = 1;
        }
        break;
    case 8:
        if (dmgtype & 0x800000) {
            r = 2;
        } else {
            r = 1;
        }
        break;
    case 4:
        if (ip->active & 1) {
            r = 1;
            break;
        }
        if (dmgtype & 0x200) {
            break;
        }
    default:
        if (flags & 0x100) {
            r = 1;
        }
        if (ip->armor == -1 && !(dmgtype & 0x600)) {
            r = 1;
        }
        break;
    }
    return r;
}

#pragma push
static inline void vecScaleAdd(f32 *out, f32 *v, f32 s, f32 *base) {
    out[0] = v[0] * s + base[0];
    out[1] = v[1] * s + base[1];
    out[2] = v[2] * s + base[2];
}


/* needs #pragma optimize_for_size on: without it UpdateFXStreak saves f28-f31 with inline stfd/lfd instead of calling _savefpr/_restfpr and r30-r31 with stw instead of stmw ; no pragma-free source found */
#pragma optimize_for_size on
void UpdateFXStreak(Effect *fx, f32 *fxpos) {
    f32 xyz[4][3];
    f32 dir[3];
    f32 c[3];
    f32 f[3];
    f32 b[3];
    f32 fwd;
    f32 side;
    f32 back;
    f32 dtime;
    f32 max;
    f32 len;
    f64 h;

    fwd = 0.8 * fx->streakscale;
    max = 15 * 0.0333333333 * fx->streakscale;
    side = 0.1 * fx->streakscale;
    dtime = fx->maxtime - (fx->endtime - ATime);
    back = dtime;
    if (dtime > max) {
        back = max;
    }
    dir[0] = fx->vel[0];
    dir[1] = fx->vel[1];
    dir[2] = fx->vel[2];
    NormalVector(dir);
    c[0] = dir[1] * Cam[0].mat[2][2] - dir[2] * Cam[0].mat[2][1];
    c[1] = dir[2] * Cam[0].mat[2][0] - dir[0] * Cam[0].mat[2][2];
    c[2] = dir[0] * Cam[0].mat[2][1] - dir[1] * Cam[0].mat[2][0];
    len = NormalVector(c);
    if (len < 0.0f && len > -0.25) {
        len = -0.25f;
    } else if (len >= 0.0f && len < 0.25) {
        len = 0.25f;
    }
    c[0] *= len;
    c[1] *= len;
    c[2] *= len;
    h = 0.0333333333 * fx->streakfwdmul;
    f[0] = fx->vel[0] * h + fxpos[0];
    f[1] = fx->vel[1] * h + fxpos[1];
    f[2] = fx->vel[2] * h + fxpos[2];
    vecScaleAdd(b, fx->vel, -back, fxpos);
    vecScaleAdd(xyz[0], c, side, b);
    vecScaleAdd(xyz[1], c, fwd, f);
    vecScaleAdd(xyz[2], c, -fwd, f);
    vecScaleAdd(xyz[3], c, -side, b);
    MBPolyInstUpdateVerts(fx->streak, 4, (f32 *)xyz);
}
#pragma pop

#pragma push
/* needs #pragma optimize_for_size on: without it FindEffectIdx strength-reduces its Effects[i] loop to a moving pointer instead of base+offset and grows its frame from 16 to 24 bytes ; no pragma-free source found */
#pragma optimize_for_size on

s32 FindEffectIdx(void) {
    s32 best = 0;
    f32 mintime = 0.0f;
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        Effect *p = &Effects[i];
        f32 t = p->endtime;
        if (t <= 0.0) {
            break;
        }
        if (!(p->flags & 0x80080000)) {
            if (0.0 == mintime || t < mintime) {
                mintime = t;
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
void *SfxGetNode(s32 sfxidx) {
    return (void *)Effects[sfxidx].node;
}


#define Effects ((u8 *)Effects)
#define unitmat ((u8 *)unitmat)
void PlaceEffectOnFloor(s32 idx, mbnode *mat) {
    Effect *e = (Effect *)(Effects + idx * 0xF0);

    if (mat == NULL) {
        mat = (mbnode *)((u8 *)e->node);
    }
    if (FloorCollide(mat->mat[3], NULL, 1, 0, (f32)(1.0 + e->colrad),
                    (f32)(5.0 + e->colrad), (-10.0f)) != 0) {
        CopyMat4(floor_col.mtx, mat);
        mat->mat[3][1] += 0.1;
    } else {
        CopyMat3(unitmat, mat);
    }
}
#undef Effects
#undef unitmat

#pragma push

/* needs #pragma optimize_for_size on: without it ChangeEffect saves/restores r28-r31 with separate stw/lwz instead of stmw/lmw ; no pragma-free source found */
#pragma optimize_for_size on
void ChangeEffect(s32 idx, s32 hdridx, s32 mbflags) {
    EffectHeader *e = &EffectHeaders[hdridx];
    Effect *s = &Effects[idx];
    if (e != NULL && e->atree != 0) {
        mbnode *o;
        s32 v;
        if (s->childfx >= 0) {
            DeleteEffect(s->childfx, 1);
            s->childfx = -1;
        }
        o = s->atree.root->node;
        v = o->ambient_add;
        mbflags |= o->flags & 0x890;
        AtreeDelete(&s->atree);
        s->atree.root = AtreeInit(e->atree, &s->atree, 0, 0);
        MBNodeSetParent(s->atree.root->node, s->node);
        MBTreeSetZMod((void *)s->node, e->zmod, 1);
        MBTreeSetAlpha((void *)s->node, e->alpha, 1);
        if (v != 0) {
            MBTreeSetAmbientAdd((void *)s->node, v, 1);
        }
        MBTreeSetFlags((void *)s->node, mbflags, 1);
    }
}
#pragma pop

void SfxDeleteParented(void *parent, s32 subtree, s32 pidx) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (((Effect *)((u8 *)Effects + i * sizeof(Effect)))->node != NULL) {
            SfxDeleteParentedSub(i, parent, pidx, subtree);
        }
    }
}

static inline Effect *parentedEffectAt(s32 idx) {
    return &Effects[idx];
}

s32 SfxDeleteParentedSub(s32 fxidx, mbnode *parent, s32 pidx, s32 subtree) {
    Effect *slot = parentedEffectAt(fxidx);

    while (parent != NULL) {
        if (slot->node->parent == parent || (pidx >= 0 && pidx == slot->owner - 1)) {
            DeleteEffect(fxidx, 1);
            return 1;
        }
        if (subtree != 0 && parent->child != NULL && SfxDeleteParentedSub(fxidx, parent->child, pidx, 2) != 0) {
            return 1;
        }
        if (subtree != 2) {
            break;
        }
        parent = parent->next;
    }
    return 0;
}

/* inlined copy of SfxDeleteParented */
static inline void SfxDeleteParentedCopy(void *model, s32 mode, s32 owner) {
    s32 i;

    for (i = 0; i < NumEffects; i++) {
        if (((Effect *)((u8 *)Effects + i * sizeof(Effect)))->node != NULL) {
            SfxDeleteParentedSub(i, model, owner, mode);
        }
    }
}

s32 DeleteEffect(s32 idx, s32 force) {
    Effect *p;
    mbnode *model;
    s32 n;

    if (idx < 0 || idx >= 0x40) {
        return -1;
    }
    p = &Effects[idx];
    if (force == 0 && p->minendtime > 0.0 && ATime < p->minendtime) {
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
                NewHelp(0x12, n - 1, players[n - 1].col_pos);
            }
            break;
        }
    }
    if (idx == QuestWeaponSfx) {
        QuestWeaponSfx = -1;
    }
    if (idx == QuestWallSfx) {
        QuestWallSfx = -1;
    }
    if (p->endtime > 0.0f && p->childfx >= 0) {
        DeleteEffect(p->childfx, 1);
        p->childfx = -1;
    }
    if (p->atree.root != NULL) {
        AtreeDelete(&p->atree);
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
    p->id = SfxId++;
    if (SfxId >= 0x7F00) {
        SfxId = 0x100;
    }
    p->lightrad = 0.0f;
    ZeroEffect(idx);
    return -1;
}
#undef Effects


#define Effects ((u8 *)Effects)
#define unitmat ((u8 *)unitmat)
void ZeroEffect(s32 idx) {
    Effect *e = (Effect *)(Effects + idx * 0xF0);

    e->vel[0] = 0.0f;
    e->vel[1] = 0.0f;
    e->vel[2] = 0.0f;
    e->pyrvel[0] = 0.0f;
    e->pyrvel[1] = 0.0f;
    e->pyrvel[2] = 0.0f;
    if (e->node != NULL && !(e->flags & 0x20000)) {
        CopyMat3(unitmat, (u8 *)e->node);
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
        MBRemovePolyInst(e->streak);
    }
    e->streak = NULL;
    e->minendtime = 0.0f;
    e->childfx = -1;
}
#undef Effects
#undef unitmat

#pragma push


/* needs #pragma optimize_for_size on: without it InitEffects unrolls one more loop (an extra bdnz loop, 747 -> 816 instructions) and grows its frame from 448 to 456 bytes ; no pragma-free source found */
#pragma optimize_for_size on


static inline BOOL IsTexLoaded(s32 i) {
    return EffectHeaders[i].atree ? TRUE : FALSE;
}

static inline void *GetTex(s32 i) {
    return EffectHeaders[i].atree;
}

static inline void LoadTex(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name[0] == 0) {
        EffectHeaders[i].atree = 0;
    } else {
        EffectHeaders[i].atree = AtreeMatch((atreelist *)pak, name, 0);
    }
    EffectHeaders[i].zmod = a;
    EffectHeaders[i].alpha = b;
}

static inline void LoadTexDef(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        EffectHeaders[i].atree = 0;
    } else {
        EffectHeaders[i].atree = AtreeMatch((atreelist *)pak, name, 0);
    }
    EffectHeaders[i].zmod = a;
    EffectHeaders[i].alpha = b;
}

static inline void LoadTexDefChecked(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name == 0 || name[0] == 0) {
        EffectHeaders[i].atree = 0;
    } else {
        EffectHeaders[i].atree = AtreeMatch((atreelist *)pak, name, 0);
        if (EffectHeaders[i].atree == 0) {
            Errorf("Effect %s not found", name);
        }
    }
    EffectHeaders[i].zmod = a;
    EffectHeaders[i].alpha = b;
}

static inline void LoadTexChecked(s32 i, void *pak, char *name, s32 a, s32 b) {
    if (pak == 0 || name[0] == 0) {
        EffectHeaders[i].atree = 0;
    } else {
        EffectHeaders[i].atree = AtreeMatch((atreelist *)pak, name, 0);
        if (EffectHeaders[i].atree == 0) {
            Errorf("Effect %s not found", name);
        }
    }
    EffectHeaders[i].zmod = a;
    EffectHeaders[i].alpha = b;
}

#define unitmat ((u8 *)unitmat)
/* Clears the pool, creates SfxParentNode, resolves EffectInfo (weapons anim
 * first, then powerups) and the per-enemy-wad effects into EffectHeaders[] with
 * AtreeMatch, and looks up the skin-FX textures and texmods (TextureWhite,
 * TextureSilver, TextureGold, TextureSplash, gDeath*Fx). */
void InitEffects(void) {
    s32 i;
    char unused[0x154];

    for (i = 0; i < 0x40; i++) {
        Effects[i].node = NULL;
        Effects[i].atree.root = NULL;
        Effects[i].streak = NULL;
    }
    NumEffects = 0;
    NumCustomEffects = 0;
    SfxId = 0x100;
    SfxParentNode = MBNewNode(0, (const f32 *)unitmat, 4);
    MBTreeSetFlags(SfxParentNode, 4, 0);
    MBNodeOrder(MBSortObjParentNode, SfxParentNode);
    for (i = 0; i < 0x50U; i++) {
        LoadTexDef(i, weapon_anim, EffectInfo[i].name, EffectInfo[i].a, EffectInfo[i].b);
        if (!IsTexLoaded(i)) {
            LoadTexDefChecked(i, powerup_anim, EffectInfo[i].name, EffectInfo[i].a, EffectInfo[i].b);
        }
    }
    for (; i < 0xDA; i++) {
        EffectHeaders[i].atree = 0;
        EffectHeaders[i].zmod = 0;
        EffectHeaders[i].alpha = 0;
    }
    for (i = 0; i < 45; i++) {
        enemy_genfx[i] = 0;
        if (enemy_anim[i] != 0) {
            if (enemy_loaded[i] != 4 && GetTex(80) == 0) {
                LoadTex(80, (void *)enemy_anim[i], "SUICIDEEXP", -0x200, 0);
            }
            if (GetTex(81) == 0) {
                LoadTex(81, (void *)enemy_anim[i], "GENFX1", -0x200, 0);
                enemy_genfx[i] = 1;
            }
            if (GetTex(82) == 0) {
                LoadTex(82, (void *)enemy_anim[i], "GENFX2", -0x200, 0);
                enemy_genfx[i] = 1;
            }
            if (GetTex(83) == 0) {
                LoadTex(83, (void *)enemy_anim[i], "GENFX3", -0x200, 0);
                enemy_genfx[i] = 1;
            }
            if (i == 11 || i == 21) {
                LoadTexChecked(84, (void *)enemy_anim[i], "TREEHIT", -0x200, 0);
                LoadTexChecked(85, (void *)enemy_anim[i], "TREEDIE", -0x200, 0);
            }
            if (i == 27) {
                LoadTexChecked(86, (void *)enemy_anim[i], "ATK1FX", -0x200, 0);
                LoadTexChecked(87, (void *)enemy_anim[i], "ATK2FX", -0x200, 0);
                LoadTexChecked(88, (void *)enemy_anim[i], "DEATHFX1", -0x200, 0);
                LoadTexChecked(89, (void *)enemy_anim[i], "DEATHFX2", -0x200, 0);
            }
            if (i == 30) {
                LoadTexChecked(95, (void *)enemy_anim[i], "DEATH_ARC", -0x200, 0);
                LoadTexChecked(96, (void *)enemy_anim[i], "DEATH_EXP", -0x200, 0);
            }
            GenHitEffects[i] = InitCustomEffectSub((void *)enemy_anim[i], "GENHIT", 0, 0, 0);
            GenDieEffects[i] = InitCustomEffectSub((void *)enemy_anim[i], "GENDIE", 0, 0, 0);
        } else {
            GenHitEffects[i] = -1;
            GenDieEffects[i] = -1;
        }
    }
    if (CurWorld == 5 || CurWorld == 6) {
        GenHitEffects[0] = InitCustomEffectSub(item_anim, "GENHIT", 0, 0, 0);
        GenDieEffects[0] = InitCustomEffectSub(item_anim, "GENDIE", 0, 0, 0);
    }
    if (BossType >= 0) {
        LoadTex(90, item_anim2, "LEGENDFX", 0, 0);
        LoadTex(91, item_anim2, "LEGENDFX2", 0, 0);
        LoadTex(93, item_anim2, "LEGENDPRJ", 0, 0);
        LoadTex(92, item_anim2, "LEGENDHLD", 0, 0);
    }
    if (EffectHeaders[82].atree == 0) {
        EffectHeaders[82] = EffectHeaders[81];
    }
    if (EffectHeaders[83].atree == 0) {
        EffectHeaders[83] = EffectHeaders[81];
    }
    if (InLevel("B6") != 0 || InLevel("I5") != 0) {
        LoadTexChecked(30, item_anim2, "SAFEREXP", 0, 0);
    }
    LoadTex(94, item_anim, "WORLD_EXP", -0x200, 0);
    if (!IsTexLoaded(94)) {
        LoadTex(94, item_anim2, "WORLD_EXP", -0x200, 0);
    }
    TextureWhite = MBOX_FindTexture_Sub("AAAWHITE", 0, powerup_model, powerup_model, 1);
    TextureSilver = MBOX_FindTexture_Sub("CHROMESILVER", 0, weapon_model, weapon_model, 1);
    TextureGold = MBOX_FindTexture_Sub("CHROMEGOLD", 0, weapon_model, weapon_model, 1);
    TextureExit = FindTexMod(weapon_anim, "DEATHLIGHT", 0);
    TextureSplash = MBOX_FindTexture_Sub("SPLASH", 0, powerup_model, powerup_model, 0);
    if (gore_level != 0) {
        TextureDeath[0] = FindTexMod((void *)weapon_anim, "DEATHMAGIC", 0);
    } else {
        TextureDeath[0] = FindTexMod((void *)weapon_anim, "DEATHBLOOD", 0);
    }
    TextureDeath[1] = FindTexMod((void *)weapon_anim, "DEATHFIRE", 0);
    TextureDeath[2] = FindTexMod((void *)weapon_anim, "DEATHELEC", 0);
    TextureDeath[3] = FindTexMod((void *)weapon_anim, "DEATHLIGHT", 0);
    TextureDeath[4] = FindTexMod((void *)weapon_anim, "DEATHACID", 0);
    if (enemy_anim[29] != 0) {
        GolemTexDeath = FindTexMod((void *)enemy_anim[29], "DEATHGOLEM", 0);
    } else {
        GolemTexDeath = 0;
    }
    if (enemy_anim[11] != 0) {
        AltTexDeath = FindTexMod((void *)enemy_anim[11], "DEATHALT", 0);
    } else if (enemy_anim[5] != 0) {
        AltTexDeath = FindTexMod((void *)enemy_anim[5], "DEATHALT", 0);
    } else {
        AltTexDeath = -1;
    }
}
#undef unitmat
#pragma pop

#include "common.h"
void ClearCustomEffect(s32 idx) {
    if (idx < 0) {
        return;
    }
    if (idx >= 0xDA) {
        return;
    }
    EffectHeaders[idx].atree = NULL;
}

s32 InitCustomEffect(void *anim_list, char *fxdesc, s32 zmod, s32 alpha) {
    return InitCustomEffectSub(anim_list, fxdesc, zmod, alpha, 1);
}


s32 InitCustomEffectSub(void *anim_list, char *fxdesc, s32 zmod, s32 alpha, s32 err) {
    void *res = NULL;
    u8 *table = (u8 *)EffectHeaders;
    char tbuf[36];
    s32 handle;
    s32 n;
    s32 i;

    if (fxdesc == NULL || *fxdesc == 0) {
        return -1;
    }
    if (QuestItemState != 0 && BossType >= 0) {
        switch (BossType) {
        case 0x23:
            if (strcmp(fxdesc, "STUMPL") == 0) {
                sprintf(tbuf, "%sQ", fxdesc);
                fxdesc = tbuf;
            }
            break;
        }
    }
    if (anim_list != NULL) {
        res = AtreeMatch((atreelist *)anim_list, fxdesc, 0);
    }
    if (res == NULL && weapon_anim != NULL) {
        res = AtreeMatch((atreelist *)weapon_anim, fxdesc, 0);
    }
    if (res == NULL && powerup_anim != NULL) {
        res = AtreeMatch((atreelist *)powerup_anim, fxdesc, 0);
    }
    if (res == NULL && item_anim != NULL) {
        res = AtreeMatch((atreelist *)item_anim, fxdesc, 0);
    }
    if (res == NULL && item_anim2 != NULL) {
        res = AtreeMatch((atreelist *)item_anim2, fxdesc, 0);
    }
    if (res == NULL) {
        if (err != 0) {
            Errorf("Unable to find effect '%s'", fxdesc);
        }
        return -1;
    }
    n = NumCustomEffects;
    for (i = 0, handle = 0; i < n; i++, handle += 0xC) {
        if (((EffectHeader *)(table + handle))[0x61].atree == NULL) {
            break;
        }
    }
    if (i >= n) {
        if (n >= 0x79) {
            Errorf("> Max = %d custon effects");
            return -1;
        }
        NumCustomEffects++;
    }
    handle = i + 0x61;
    *(void **)(table + handle * 0xC) = res; /* EffectHeader.atree; typed, the code changes */
    ((EffectHeader *)table)[handle].zmod = zmod;
    ((EffectHeader *)table)[handle].alpha = alpha;
    return handle;
}

/* .sdata */
s32 SfxId = 0x100;              /* running effect-id counter */
f32 sfx_lightradmul = 1.0f;
f32 sfx_lightattn = 2.0f;

/* .sbss (MWCC emits it in reverse definition order; reordering changes the layout) */
s32 TextureWhite;
s32 TextureSilver;                      /* "CHROMESILVER" texture; DoProcessSkinFX special case */
s32 TextureGold;                      /* "CHROMEGOLD" texture; DoProcessSkinFX special case */
s32 TextureExit;
s32 TextureSplash;
s32 GolemTexDeath;
s32 AltTexDeath;
s32 NumEffects;                        /* pool high-water mark */
s32 NumCustomEffects;                      /* count of registered custom fx defs */
struct mbnode* SfxParentNode;           /* parent node of effects started with flag 0x800 (StartFXTree) */
s32 sfx_ene_bloodidx; /* Xbox SFX.OBJ's only .bss data name; alternates AddEnemyHitCol's effect 4/5 -> 6/7, 8/9 */
