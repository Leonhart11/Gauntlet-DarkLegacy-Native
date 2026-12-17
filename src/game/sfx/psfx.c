/* Player effects and player data loading: Xbox PSFX.OBJ. .text
 * 0x80089120..0x8008BC50 (splits.txt). */
#include "types.h"
#include "game/sfx/sfx.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/game/combat.h"
#include "game/game/player.h"
#include "game/ui/tutorial.h"
#include "game/ui/options.h"
#include "game/crt/vsprintf.h"
#include "game/sfx/psfx.h"
#include "game/mbnode.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/ml_mem.h"
#include "game/sys/main.h"
#include "game/world/lights.h"
#include "game/mb/mb_util.h"
#include "game/mb/mb_poly.h"
#include "game/mb/mb_objects.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_particle.h"
#include "game/anim/atree.h"
#include "game/audio/audio.h"
#include "game/sound/sounds.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"

static const char psfx_str_psys[] = "Unable to generate psys";
static const char psfx_str_toolarge[] = "pdata file %s: file on disk go too large for buffer";
static const char psfx_str_nofile[] = "No player data file: %s";

/* tbuf, partner_parent and weaptrail_dalpha are Xbox PSFX.OBJ names; plyr_data_type,
 * plyr_data_copy, plyr_data_size, PlayerData and plyr_data_mem are PS2 psfx.c names (by
 * LoadPlyrData/LoadPdataFile/InitPlyrData use and sizes). */
static char tbuf[0x20];
static s32 plyr_data_type[4];
static void *plyr_data_copy[4];
static s32 plyr_data_size[16];
plyr_data *PlayerData[4];
u8 *partner_parent;
s32 weaptrail_dalpha = 32;

/* This file's copies of plyr_damage, plyr_sfx and plyr_data (psfx.h). */
typedef struct PlyrDamage { /* 0x58, Xbox plyr_damage */
    /* 0x00 */ s16 type;
    /* 0x02 */ s16 flags;
    /* 0x04 */ u32 dmgtype;     /* DMG_TYPE */
    /* 0x08 */ f32 hitrad;
    /* 0x0C */ f32 radius;
    /* 0x10 */ f32 minrad;
    /* 0x14 */ f32 delay;
    /* 0x18 */ f32 mintime;
    /* 0x1C */ f32 maxtime;
    /* 0x20 */ f32 angle;
    /* 0x24 */ f32 arc;
    /* 0x28 */ f32 pitch;
    /* 0x2C */ f32 offset[3];
    /* 0x38 */ f32 amount;
    /* 0x3C */ f32 speed_min;
    /* 0x40 */ f32 speed_max;
    /* 0x44 */ f32 weight;
    /* 0x48 */ s16 fxidx;       /* PlyrSfx index */
    /* 0x4A */ s16 hitfxidx;
    /* 0x4C */ s16 loopfxidx;
    /* 0x4E */ s16 next;
    /* 0x50 */ s16 startframe;
    /* 0x52 */ s16 endframe;
    /* 0x54 */ s16 helpidx;     /* NewHelp id */
    /* 0x56 */ s16 dummy;
} PlyrDamage;

typedef struct PlyrSfx { /* 0x50, Xbox plyr_sfx */
    /* 0x00 */ s32 flags;
    /* 0x04 */ s32 next;        /* nextfxidx */
    /* 0x08 */ s32 sfxidx;
    /* 0x0C */ s32 sndidx;
    /* 0x10 */ char fxdesc[0x10];
    /* 0x20 */ char snddesc[0x10];
    /* 0x30 */ s16 zmod;
    /* 0x32 */ s16 alphamod;
    /* 0x34 */ f32 offset[3];
    /* 0x40 */ f32 maxlen;
    /* 0x44 */ f32 radius;
    /* 0x48 */ f32 scale;
    /* 0x4C */ u32 color;
} PlyrSfx;

typedef struct PlyrData { /* 0x180, Xbox plyr_data (PDAT chunk of the pdata wad) */
    /* 0x000 */ s16 numsfx;
    /* 0x002 */ s16 numdamage;
    /* 0x004 */ PlyrSfx *sfx;
    /* 0x008 */ PlyrDamage *damage;
    /* 0x00C */ s16 turboAclose;
    /* 0x00E */ s16 turboAlow;
    /* 0x010 */ s16 turboAstep;
    /* 0x012 */ s16 turboA360;
    /* 0x014 */ s16 turboAthrow;
    /* 0x016 */ s16 turboB;
    /* 0x018 */ s16 turboC1;
    /* 0x01A */ s16 turboC2;
    /* 0x01C */ s16 combo1;
    /* 0x01E */ s16 combo2;
    /* 0x020 */ s16 combohit;
    /* 0x022 */ s16 victory;
    /* 0x024 */ s32 initflag;
    /* 0x028 */ f32 fight_min;
    /* 0x02C */ f32 fight_max;
    /* 0x030 */ f32 speed_min;
    /* 0x034 */ f32 speed_max;
    /* 0x038 */ f32 armor_min;
    /* 0x03C */ f32 armor_max;
    /* 0x040 */ f32 magic_min;
    /* 0x044 */ f32 magic_max;
    /* 0x048 */ f32 height;
    /* 0x04C */ f32 width;
    /* 0x050 */ f32 attny;
    /* 0x054 */ f32 coly;
    /* 0x058 */ f32 powerup_time;
    /* 0x05C */ f32 weapon_offset[3];
    /* 0x068 */ f32 weapon_fx_offset[10][3];
    /* 0x0E0 */ f32 weapon_fx_scale[10][3];
    /* 0x158 */ f32 turboa_offset[3];
    /* 0x164 */ f32 familiar_offset[3];
    /* 0x170 */ f32 fam_proj_offset[3];
    /* 0x17C */ f32 streakfwdmul;
} PlyrData;

typedef struct PsfxVec {
    f32 x, y, z;
} PsfxVec;

typedef struct PsfxLightColors { /* SfxSetLight colour, indexed by char_type */
    PsfxVec vec[8];
} PsfxLightColors;

PsfxLightColors plight_color = { {
    { 2.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 0.0f, 2.0f, 2.0f }, { 0.0f, 2.0f, 0.0f },
    { 2.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 0.0f, 2.0f, 2.0f }, { 0.0f, 2.0f, 0.0f } } };
void *plyr_data_mem[16] = { NULL };


void PlayerSfxClearData(PlyrSfx *, s32);
void PlayerSfxInitData(Player *, PlyrSfx *, s32, void *);
#define PSFX_HDR(i) ((PlyrData *)PlayerData[i])
void PlayerSfxInit(Player *ctx, PlyrSfx *e, void *arg);

void PlayerDoWeapTrail(Player *pp) {
    f32 matrix[16];
    f32 d[3];
    mbnode **slot;
    s32 offset;
    s32 index;
    s32 maximumAlpha = 0;
    s32 maximumIndex = 0;
    s32 minimumAlpha = 255;
    s32 minimumIndex = 0;
    s32 lastIndex;
    s32 alpha;
    s32 chosenIndex;
    void *node;
    u32 object;

    lastIndex = pp->weap_trail_max;
    if (pp->node == NULL || vb_elapsed == 0) {
        return;
    }

    if (lastIndex >= 0 || pp->weap_trail_flag != 0) {
        index = 0;
        offset = 0;
        while (index <= lastIndex) {
            slot = &pp->weap_trail_node[index];
            if ((node = *slot) != NULL) {
                if ((((mbnode *)node)->flags & 0x200) != 0) {
                    alpha = 255 - ((mbnode *)node)->alpha;
                } else {
                    alpha = 0;
                }
                alpha += weaptrail_dalpha * vb_elapsed;
                if (alpha >= 255) {
                    alpha = 255;
                    *slot = MBRemoveNode(node, 1);
                }
                MBTreeSetAlpha(*slot, alpha, 1);
            } else {
                alpha = 255;
            }
            if (alpha > maximumAlpha) {
                maximumAlpha = alpha;
                maximumIndex = index;
            }
            if (alpha < minimumAlpha) {
                minimumAlpha = alpha;
                minimumIndex = index;
            }
            index++;
            offset += 4;
        }

        while (lastIndex >= 0 && pp->weap_trail_node[lastIndex] == NULL) {
            lastIndex--;
        }
        pp->weap_trail_max = lastIndex;

        if (pp->weap_trail_flag != 0) {
            if (maximumIndex <= lastIndex && lastIndex < 7) {
                chosenIndex = lastIndex + 1;
            } else {
                chosenIndex = maximumIndex;
            }
            GetWorldMat(pp->weaphold_node, matrix, 0);
            if (minimumIndex <= lastIndex) {
                node = pp->weap_trail_node[minimumIndex];
                if (node != NULL) {
                    d[0] = ((mbnode *)node)->mat[3][0] - matrix[12];
                    d[1] = ((mbnode *)node)->mat[3][1] - matrix[13];
                    d[2] = ((mbnode *)node)->mat[3][2] - matrix[14];
                    if ((f64)(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) < 0.01) {
                        return;
                    }
                }
            }

            node = pp->weaphold_node;
            slot = (mbnode **)((u8 *)pp + chosenIndex * 4);
            object = (((mbnode *)node)->index & 0xFFFF) | (pp->geo_handle << 16);
            if (*(slot += 0x202) != NULL) {
                MBRemoveNode(*slot, 1);
            }
            *slot = MBNewObject(object, matrix, 0, 0x800);
            if (chosenIndex > pp->weap_trail_max) {
                pp->weap_trail_max = chosenIndex;
            }
        }
    }
}

#pragma push

s32 PlyrSfxDoDamageSub(Player *, PlyrDamage *, s32, f32 *);

long long __cvt_dbl_usll(double);
f32 __cvt_sll_flt(long long);

static inline void flashAmbient(Player *obj, Player *other, f32 power) {
    SetAmbientSpecial(0.033333335f, power);
    obj->ambientadd = 2.0f;
    if (other != NULL) {
        other->ambientadd = 2.0f;
    }
}

static inline f32 fmodTrunc(f32 y, f32 x) {
    long long n;
    if (__fabs(y) > __fabs(x)) {
        return x;
    }
    n = __cvt_dbl_usll(x / y);
    return x - y * __cvt_sll_flt(n);
}

/* needs #pragma opt_lifetimes off: without it PlyrSfxDoDamage gives `end` (frames[1]), reused as the counter of case 10's e->delay loop, f26 instead of f30, reshuffling f26-f31 there; no pragma-free source found */
#pragma opt_lifetimes off
void PlyrSfxDoDamage(Player *pp, s32 dmgidx, f32 pframe, f32 frame, Player *partner, f32 *loc) {
    PlyrDamage *e;
    f32 v[3];
    f32 frames[2]; /* start and end frame */

    if (dmgidx >= 0) {
        e = &PSFX_HDR(pp->index)->damage[dmgidx];
        frames[0] = e->startframe;
        frames[1] = e->endframe;
        if (frame >= e->startframe && (frames[1] < 0.0f || pframe < frames[1])) {
            if (e->flags & 0x2000) {
                flashAmbient(pp, partner, -0.8f);
            } else if (e->flags & 0x20) {
                flashAmbient(pp, partner, -0.6f);
            } else if (e->flags & 0x10) {
                flashAmbient(pp, partner, -0.4f);
            }
        }
        if (frames[1] < 0.0f) {
            frames[1] = frames[0];
        } else {
            frames[1] += 1.0f;
        }
        if (pframe < 1.0f && frame >= 1.0f && e->helpidx >= 0) {
            NewHelp(e->helpidx, pp->index, pp->col_pos);
        }
        if (e->flags & 0x400) {
            if (frame >= frames[0] && frame < frames[1]) {
                if (pp->weaphold_node != NULL) {
                    MBTreeSetFlags(pp->weaphold_node, 2, 0);
                }
            } else {
                if (pp->weaphold_node != NULL) {
                    MBTreeClearFlags(pp->weaphold_node, 2, 0);
                }
            }
        }
        if (e->flags & 0x80) {
            frames[1] = frames[0];
        }
        if (frame >= frames[0] && pframe < frames[1]) {
            if (0.0f != e->amount) {
                pp->power_target -= pp->powsub;
                pp->powsub = 0.0f;
            }
            partner_parent = (u8 *)partner;
            switch (e->type) {
            case 0:
            case 5:
                break;
            case 2:
                PlyrSfxDoDamageSub(pp, e, 0, loc);
                break;
            case 3:
            case 4:
                PlyrSfxDoDamageSub(pp, e, 1, loc);
                break;
            case 10: {
                s32 i;
                s32 count = 0;
                if (frame != pframe) {
                    u32 mask = pp->atts_damagetype & 0xFFB7FFFF;
                    if (frames[0] == frames[1]) {
                        if (0.0 == e->delay) {
                            YawVec3(&pp->mat[8], v, e->angle);
                            count = PlayerStartMissile(pp, v, mask, 0, -1.0f, 2.0f);
                        } else {
                            for (frames[1] = 0.0f; frames[1] < 1.0; frames[1] += 1.0 / e->delay) {
                                YawVec3(&pp->mat[8], v, e->angle * frames[1]);
                                v[0] *= 0.3;
                                v[1] *= 1.5;
                                v[2] *= 0.3;
                                count += PlayerStartMissile(pp, v, mask, 0, 5.0f, 2.0f);
                            }
                        }
                    } else {
                        if (e->delay > 0.0) {
                            if ((s32)fmodTrunc(e->delay, frame - frames[0]) != 0) {
                                break;
                            }
                        }
                        {
                            f32 angle = e->angle;
                            if (e->flags & 0x300) {
                                f32 scale;
                                if (frames[1] > frames[0]) {
                                    scale = (frame - frames[0]) / (frames[1] - frames[0]);
                                } else {
                                    scale = 1.0f;
                                }
                                if (e->flags & 0x200) {
                                    scale = 1.0 - scale;
                                }
                                angle *= scale;
                            }
                            YawVec3(&pp->mat[8], v, angle);
                        }
                        v[1] = 1.0f;
                        {
                            f32 *p = v;
                            p[0] *= e->offset[0];
                            p[1] *= e->offset[1];
                            *(p += 2) *= e->offset[2];
                        }
                        count = PlayerStartMissile(pp, v, mask, 0, -1.0f, 2.0f);
                        for (i = 0; i < count; i++) {
                            if (pmissile_sfxidx[i] >= 0) {
                                Effect *p = &Effects[pmissile_sfxidx[i]];
                                if (e->weight > 0.0f) {
                                    p->weight *= e->weight;
                                }
                                if (e->flags & 0x1000) {
                                    if (p->streak != NULL) {
                                        MBRemovePolyInst((PolyInstance *)p->streak);
                                        p->streak = NULL;
                                    }
                                }
                            }
                        }
                        if (frame > 1.0f + frames[0]) {
                            count = 0;
                        }
                    }
                    if (count > 0 && (pp->atts_damagetype & 0x100000)) {
                        PlayerUsePowerup(pp, 5, 0x100000, 1.0f);
                    }
                }
                break;
            }
            default:
                PlyrSfxDoDamageSub(pp, e, 1, loc);
                break;
            }
        }
        if (e->next >= 0) {
            PlyrSfxDoDamage(pp, e->next, pframe, frame, partner, loc);
        }
    }
}
#pragma pop


s32 DoPlyrSfx(s32 *obj, s32 idx, f32 *pos, s32 flag, s32 effect);

static inline void vecSetScaled(f32 *v, f32 x, f32 y, f32 z, f32 s) {
    v[0] = x * s;
    v[1] = y * s;
    v[2] = z * s;
}

/* Xbox PSFX.OBJ static CalcPlayerSfxVel (0x72 bytes): it sits right before
 * PlyrSfxDoDamageSub, this helper's only caller, and its name and size fit
 * this launch-velocity body. Its speed parameter takes a frame slot. */
static inline void CalcPlayerSfxVel(Player *obj, f32 *vel, f32 speed) {
    f32 y = obj->floorslope;

    if (obj->floor_surf & 8) {
        if (y > 0.707) {
            y = 0.707f;
        }
        if (y > 0.0f && y < 0.5) {
            y = 0.5f;
        }
    }
    vecSetScaled(vel, obj->mat[8], y, obj->mat[10], speed);
}

s32 PlyrSfxDoDamageSub(Player *pp, PlyrDamage *damage, s32 attatch, f32 *loc) {
    f32 pos[4];
    f32 vel[3];
    f32 rot[3];
    u8 pad[12];
    s32 index;
    s32 handle;
    PlyrSfx *anim;
    u32 flags;

    index = pp->index;
    if (attatch != 0) {
        pos[0] = damage->offset[0];
        pos[1] = damage->offset[1];
        pos[2] = damage->offset[2];
        if (loc != NULL) {
            MulBodyVecMat4(loc, loc, pp->mat);
            pos[0] = loc[0] + pos[0];
            pos[1] = loc[1] + pos[1];
            pos[2] = loc[2] + pos[2];
        }
    } else if (loc != NULL) {
        MulVecMat3(damage->offset, pos, pp->mat);
        pos[0] = loc[0] + pos[0];
        pos[1] = loc[1] + pos[1];
        pos[2] = loc[2] + pos[2];
    } else {
        MulVecMat4(damage->offset, pos, pp->mat);
    }
    handle = DoPlyrSfx((s32 *)pp, damage->fxidx, pos, attatch, -1);
    if (handle >= 0) {
        anim = &PSFX_HDR(index)->sfx[damage->fxidx];
        flags = 0;
        switch (damage->type) {
        case 2:
            flags |= 0xE;
            break;
        case 3:
            flags |= 0x3A;
            break;
        case 4:
        case 6:
        case 7:
            flags |= 0x2A;
            break;
        case 9:
            flags |= 0x2A;
            break;
        }
        flags |= 0x100;
        if (GamePrefs.multiplayer == 2) {
            flags |= 1;
        } else {
            flags |= 0x200;
        }
        if (damage->flags & 0x40) {
            flags &= ~4;
        }
        if (damage->dmgtype & 0x20000) {
            flags |= 0x20000;
        }
        Effects[handle].flags |= flags;
        if ((anim->flags & 0x10) && damage->hitfxidx < 0) {
            PlaceEffectOnFloor(handle, Effects[handle].node);
        }
        if (0.0f != damage->angle) {
            YawMat3((f32 *)Effects[handle].node, damage->angle);
        }
        if (0.0f != damage->pitch) {
            PitchMat3((f32 *)Effects[handle].node, damage->pitch);
        }
        {
            f32 time = damage->amount;

            if (time < 0.0f) {
                time = pp->stat_damage * -time;
            }
            if (time > 0.0f) {
                Effects[handle].damage = time;
                Effects[handle].mindp = damage->arc;
                Effects[handle].damageradius = damage->radius;
                Effects[handle].damagetype = damage->dmgtype;
                Effects[handle].damagedelay = damage->delay;
                if (damage->mintime > 0.0) {
                    Effects[handle].minendtime = ATime + damage->mintime;
                }
                Effects[handle].owner = index + 1;
                if (damage->hitfxidx >= 0) {
                    PlyrSfx *next = &PSFX_HDR(index)->sfx[damage->hitfxidx];

                    SfxSetHit(handle, next->sfxidx, next->sndidx, next->sndidx);
                    if (next->flags & 0x10) {
                        Effects[handle].flags |= 0x200000;
                    }
                }
                if (damage->loopfxidx >= 0) {
                    SfxSetMorph(handle, PSFX_HDR(index)->sfx[damage->loopfxidx].sfxidx, 0, damage->maxtime);
                    if (damage->flags & 0x800) {
                        Effects[handle].flags |= 0x8000;
                    }
                }
                if (damage->radius) {
                    SfxSetLight(handle, (f32 *)&plight_color.vec[pp->char_type], 2.0 * damage->radius);
                } else if (damage->hitrad) {
                    SfxSetLight(handle, (f32 *)&plight_color.vec[pp->char_type], 2.0 * damage->hitrad);
                }
                if (damage->speed_min > 0.0f) {
                    f32 speed = 0.5f * (damage->speed_max - damage->speed_min) + damage->speed_min;

                    if (damage->flags & 4) {
                        vel[0] = pp->mat[8];
                        vel[1] = pp->mat[9];
                        vel[2] = pp->mat[10];
                    } else {
                        CalcPlayerSfxVel(pp, vel, speed);
                    }
                    if (damage->type == 2) {
                        if (0.0f != damage->angle) {
                            YawVec3(vel, vel, damage->angle);
                        }
                        if ((damage->flags & 8) && 0.0f != damage->pitch) {
                            PitchVec3(vel, vel, damage->pitch);
                        }
                    }
                    if (anim->flags & 8) {
                        rot[0] = Random(1.5707964f);
                        rot[1] = 0.0f;
                        rot[2] = Random(1.5707964f);
                        SfxSetPhysics(handle, vel, rot, damage->weight, damage->hitrad);
                    } else {
                        SfxSetPhysics(handle, vel, NULL, damage->weight, damage->hitrad);
                    }
                } else {
                    SfxSetPhysics(handle, NULL, NULL, damage->weight, damage->hitrad);
                }
                if ((AuxLevels & 0x10) && (AuxLevels & 1)) {
                    DmgFxAdd(handle);
                }
            } else if (damage->hitfxidx >= 0) {
                PlyrSfx *next = &PSFX_HDR(index)->sfx[damage->hitfxidx];

                SfxSetHit(handle, next->sfxidx, next->sndidx, next->sndidx);
            }
        }
    }
    return handle;
}


void PsfxDoParticle(Player *, PlyrSfx *, s32);
s32 DoPlyrSfxSub(Player *, PlyrSfx *, f32 *, s32, u32, s32);
/* Xbox PSFX.OBJ order PsfxDoParticle, DoPlyrSfxSub (L 0x1F3), DoPlyrSfx
 * (0x1C5); this file is emitted in reverse, so 0x8008A0E4 (the per-entry
 * starter this function calls) is DoPlyrSfxSub and this chain walker is
 * DoPlyrSfx. */
s32 DoPlyrSfx(s32 *pp, s32 fxidx, f32 *fxpos, s32 attatch, s32 pfxidx) {
    f32 final[3];
    f32 pos[3];
    PlyrSfx *entry;
    s32 result;
    u32 flags;
    s32 type;

    type = pp[0];
    result = -1;
    if (fxidx < 0) {
        return -1;
    }
    entry = &PSFX_HDR(type)->sfx[fxidx];
    flags = entry->flags;
    if (flags & 0x400) {
        MBTreeSetFlags((void *)pp[0x74 / 4], 1, 0);
        MBTreeSetFlags(*(void **)(pp[0x74 / 4] + 0x78), 2, 2);
    }
    if (flags & 0x100) {
        s32 vol = entry->maxlen;
        f32 f40 = entry->radius;
        s16 s44 = entry->zmod;
        SetSkinFX(&((Player *)pp)->skinfx, entry->sfxidx, vol, s44, f40);
    } else if (flags & 0x0F000000) {
        PsfxDoParticle((Player *)pp, entry, pfxidx);
    } else if (!(flags & 0x200)) {
        if (attatch == 0) {
            MulVecMat3(entry->offset, pos, (f32 *)((u8 *)pp + 0x14));
        } else {
            pos[0] = entry->offset[0];
            pos[1] = entry->offset[1];
            pos[2] = entry->offset[2];
        }
        if (flags & 1) {
            attatch = 1;
            final[0] = pos[0];
            final[1] = pos[1];
            final[2] = pos[2];
        } else if (fxpos != NULL) {
            final[0] = fxpos[0] + pos[0];
            final[1] = fxpos[1] + pos[1];
            final[2] = fxpos[2] + pos[2];
        } else {
            final[0] = pos[0];
            final[1] = pos[1];
            final[2] = pos[2];
        }
        result = DoPlyrSfxSub((Player *)pp, entry, final, attatch, flags, pfxidx);
    }
    if (entry->sndidx >= 0 && !(flags & 0x0F000000)) {
        AudioPlaySound(entry->sndidx, 0xE0, (f32 *)((u8 *)pp + 0x44), 1);
    }
    if (flags & 2) {
        ShakeCamera(0, 0, 0x5A, 0x64, 0.1f);
    }
    if (flags & 0x20) {
        DoWorldEffects();
    }
    if (entry->next >= 0) {
        DoPlyrSfx(pp, entry->next, fxpos, attatch, result);
    }
    return result;
}

s32 DoPlyrSfxSub(Player *pp, PlyrSfx* sfx, f32* tpos, s32 attatch, u32 fxflags, s32 pfxidx) {
    s32 id;
    s32 a;
    s32 b;
    s32 handle;

    id = sfx->sfxidx;
    if (id >= 0) {
        b = 0x800;
        a = 0;
        if (fxflags & 4) {
            b |= 0x80080;
        }
        if (fxflags & 0x1000) {
            b |= 0x800000;
        }
        if (fxflags & 0x4000) {
            b &= ~0x800;
            b |= 0x2000;
        }
        if (fxflags & 0x10) {
            a |= 0x200000;
        }
        if (fxflags & 0x8000) {
            a |= 0x10000;
        }
        if (fxflags & 0x10000) {
            a |= 0x400000;
        }
        handle = StartFXSub(id, tpos, a, b, sfx->maxlen);
        if (handle < 0) {
            return handle;
        }
        if (fxflags & 0x80) {
            SfxSetMat(handle, (u8 *)pp + 0x14, pp->node->mat[3]);
        } else if (fxflags & 0x40) {
            if ((fxflags & 0x2000) && partner_parent != NULL) {
                pp = (Player *)partner_parent;
            }
            if (attatch != 0) {
                MulVecMat4(tpos, tpos, pp->mat);
            }
            SfxSetMat(handle, (u8 *)pp + 0x14, tpos);
        } else if (attatch != 0) {
            void* v;
            if ((fxflags & 0x2000) && partner_parent != NULL) {
                pp = (Player *)partner_parent;
            }
            if ((fxflags & 0x40000) && pfxidx >= 0) {
                v = Effects[pfxidx].node;
            } else if (fxflags & 0x800) {
                v = pp->node->parent;
            } else if (fxflags & 1) {
                v = pp->node;
            } else {
                v = pp->node->child;
            }
            SfxSetParent(handle, v);
        } else if ((fxflags & 0x40000) && pfxidx >= 0) {
            SfxSetParent(handle, Effects[pfxidx].node);
        }
        if (fxflags & 0x20000) {
            SfxSetStreak(handle, WeaponStreakTex, streak_color[pp->class_id], 0x40, 2.0f, 1.0f);
        }
        if (*(u32*)Effects[handle].atree.root != 0) {
            MBTreeSetAmbientAdd(*(void**)Effects[handle].atree.root, 0x1FF, 1);
        }
        if (sfx->color != 0xFFFFFFFF) {
            MBTreeSetColor(*(void**)Effects[handle].atree.root, sfx->color, 1);
        }
    } else {
        handle = -1;
    }
    return handle;
}


static inline f32 AngleToRad(s16 angle) {
    return 0.01 * angle;
}

void PsfxDoParticle(Player *pp, PlyrSfx *sfx, s32 pfxidx) {
    f32 scale = 30.0 * sfx->radius;
    f32 rot = AngleToRad(sfx->alphamod);
    s32 flags = sfx->flags;
    s32 type;
    s32 sfxidx = sfx->sfxidx;
    s32 sndidx = sfx->sndidx;
    f32 f40 = sfx->maxlen;
    f32 f48 = sfx->scale;
    void *model;
    mbnode *p;

    type = flags & 0x0F000000;
    if ((flags & 0x40000) && pfxidx >= 0) {
        model = Effects[pfxidx].node;
    } else if ((flags & 0x2000) && partner_parent != NULL) {
        model = ((Player *)partner_parent)->node;
    } else if (sndidx == -1) {
        model = pp->node;
    } else {
        model = (void *)sndidx;
    }
    switch (type) {
    case 0x2000000:
        p = MBNewPsysDefault(unitmat, model, 0, 1);
        if (p != NULL) {
            MBPsysSetPTime(p, 0.2f, 0.0f);
            if (1.0 != f48) {
                MBPsysScalePParm(p, 4, f48);
            }
            MBPsysSetERate4(p, scale, scale, scale, scale);
            MBPsysSetETime(p, f40, 0.034f);
        }
        break;
    case 0x1000000:
    default:
        p = MBNewPsysDefault(unitmat, model, 0, 1);
        MBPsysSetEAngle(p, 360.0f);
        if (1.0 != f48) {
            MBPsysScalePParm(p, 4, f48);
        }
        MBPsysSetERate4(p, scale, scale, scale, scale);
        MBPsysSetETime(p, f40, 0.034f);
        MBPsysSetPTime(p, 0.5f, 0.5f);
        break;
    }
    if (p == NULL) {
        Errorf(psfx_str_psys);
        return;
    }
    p->mat[3][0] = sfx->offset[0];
    p->mat[3][1] = sfx->offset[1];
    p->mat[3][2] = sfx->offset[2];
    MBPsysSetPSpeed(p, rot);
    MBPsysSetPTex(p, sfxidx);
}

void PlayerSfxClearData(PlyrSfx *sfx, s32 num) {
    s32 i;

    for (i = 0; i < num; i++, sfx++) {
        if (!(sfx->flags & 0x0F000100) && sfx->sfxidx >= 0) {
            ClearCustomEffect(sfx->sfxidx);
            sfx->sfxidx = -1;
        }
    }
}

void PlayerSfxInitData(Player *pp, PlyrSfx *sfx, s32 num, void *atreelist) {
    s32 i;

    for (i = 0; i < num; i++) {
        sfx[i].sfxidx = -1;
        sfx[i].sndidx = -1;
    }
    for (i = 0; i < num; i++) {
        PlayerSfxInit(pp, sfx + i, atreelist);
    }
}

void PlayerSfxInit(Player *pp, PlyrSfx *sfx, void *list) {
    s32 *node;
    s32 id;
    s32 t;

    if (sfx->sfxidx == -1) {
        if (sfx->flags & 0x0F000100) {
            t = (s32)PlayerModelData[pp->index].arena;
            sfx->sfxidx = MBOX_FindTexture_Sub(sfx->fxdesc, 0, t, t, 0);
            t = (s32)PlayerModelData[pp->index].sfx_arena;
            if (sfx->sfxidx == 0) {
                sfx->sfxidx = MBOX_FindTexture_Sub(sfx->fxdesc, 0, t, t, 0);
            }
            if (sfx->sfxidx == 0) {
                sfx->sfxidx = MBOX_FindTexture_Sub(sfx->fxdesc, 0, -1, -1, 0);
            }
        } else {
            sfx->sfxidx = InitCustomEffect(list, sfx->fxdesc, sfx->zmod, sfx->alphamod);
        }
    }
    if (sfx->sndidx == -1) {
        if (sfx->flags & 0x0F000000) {
            if (sfx->snddesc[0] != 0) {
                sprintf(tbuf, "%s%s", pp->prefix, sfx->snddesc);
                id = MBOX_ReallyFindObject(tbuf, pp->geo_handle, pp->geo_handle, 1);
                node = (s32 *)AtreeFindMbidxNode(pp->atree.root, id);
                if (node != NULL) {
                    sfx->sndidx = *node;
                } else {
                    sfx->sndidx = -1;
                }
            } else {
                sfx->sndidx = -1;
            }
        } else if (sfx->snddesc[0] != 0) {
            sfx->sndidx = AudioFindSound(sfx->snddesc, 0, 1);
        } else {
            sfx->sndidx = -1;
        }
    }
}

#pragma push

/* needs #pragma inline_depth(0): without it ClearAllPlyrData inlines PlayerSfxClearData instead of calling it (27 -> 43 instructions) ; no pragma-free source found */
#pragma inline_depth(0)
void ClearAllPlyrData(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (PlayerData[i] != NULL) {
            PlayerSfxClearData(PSFX_HDR(i)->sfx, PSFX_HDR(i)->numsfx);
            PSFX_HDR(i)->initflag = 0;
        }
    }
}
#pragma pop


static inline void ClearItems(PlyrSfx *p, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, p++) {
        if (!(p->flags & 0x0F000100) && p->sfxidx >= 0) {
            ClearCustomEffect(p->sfxidx);
            p->sfxidx = -1;
        }
    }
}

void ClearPlyrData(s32 index) {
    PlyrData **pp = (PlyrData **)&PlayerData[index];

    ClearItems((*pp)->sfx, (*pp)->numsfx);
    (*pp)->initflag = 0;
}

#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

static inline u32 swap32(u32 value) {
    u32 result;
    u8 *src = (u8 *) &value;
    u8 *dst = (u8 *) &result;

    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return result;
}

static inline u16 swap16(u16 value) {
    u8 *src = (u8 *) &value;

    return src[0] | (src[1] << 8);
}

static inline f32 swapF32(f32 value) {
    u32 result = swap32(*(u32 *) &value);

    return *(f32 *) &result;
}


typedef struct ChunkTable {
    void *base; s32 count; void *entries;
} ChunkTable;


void *memcpy(void *dst, const void *src, unsigned long n);

#define HDRP(p) ((PlyrData *) PlayerData[p])
static inline void initEmitters(s32 player) {
    PlyrData *hdr = (PlyrData *) PlayerData[player];

    PlayerSfxInitData(&gPlayers[player], (PlyrSfx *) hdr->sfx, *(s16 *) hdr, (void *) PlayerModelData[player].sfx_buf);
    ((PlyrData *) PlayerData[player])->initflag = 1;
}

static inline s32 LoadPdata(s32 i) {
    sprintf(tbuf, "%s.wad", player_desc[i]);
    if (FileExists("pdata", tbuf) != 0) {
        if (plyr_data_mem[i] == NULL) {
            plyr_data_mem[i] = AllocFile("pdata", tbuf);
            plyr_data_size[i] = last_allocfile_read_size;
        } else if (MLMReadFile("pdata", tbuf, plyr_data_size[i], plyr_data_mem[i]) == 0) {
            FatalErrorf(psfx_str_toolarge, tbuf);
        }
    } else {
        Errorf(psfx_str_nofile, tbuf);
        plyr_data_mem[i] = NULL;
        plyr_data_size[i] = 0;
    }
    return plyr_data_size[i];
}

void LoadPlyrData(s32 index, s32 alttype, s32 doresolve) {
    s32 mode = 0;
    ChunkTable table;
    s32 numData;
    s32 numEmitters;
    s32 numDamage;
    u8 ok;
    s32 i;
    s32 j;
    s32 k;

    if (index < 0 || alttype < 0) {
        return;
    }
    if (alttype != plyr_data_type[index] || (gPlayers[index].state != 0 && doresolve != 0)) {
        if ((AuxLevels & 0x10) && LoadGauntWorldDone(0, -1) != 0) {
            mode = 2;
        } else {
            mode = 1;
        }
    }
    if (mode != 0) {
        if (mode == 2) {
            LoadPdata(alttype);
        }
        if (plyr_data_mem[alttype] != NULL) {
            memcpy(plyr_data_copy[index], plyr_data_mem[alttype], plyr_data_size[alttype]);
            ok = MBSetupWad(&table, plyr_data_copy[index]);
            PlayerData[index] = MBGetFromWad(&table, TAG("PDAT"), &numData);
            HDRP(index)->sfx = MBGetFromWad(&table, TAG("SFXX"), &numEmitters);
            HDRP(index)->damage = MBGetFromWad(&table, TAG("DAMG"), &numDamage);
            HDRP(index)->initflag = 0;
            plyr_data_type[index] = alttype;
            if (ok) {
                for (i = 0; i < numData; i++) {
                    PlyrData *p = &HDRP(index)[i];

                    p->numsfx = swap16(p->numsfx);
                    p->numdamage = swap16(p->numdamage);
                    p->turboAclose = swap16(p->turboAclose);
                    p->turboAlow = swap16(p->turboAlow);
                    p->turboAstep = swap16(p->turboAstep);
                    p->turboA360 = swap16(p->turboA360);
                    p->turboAthrow = swap16(p->turboAthrow);
                    p->turboB = swap16(p->turboB);
                    p->turboC1 = swap16(p->turboC1);
                    p->turboC2 = swap16(p->turboC2);
                    p->combo1 = swap16(p->combo1);
                    p->combo2 = swap16(p->combo2);
                    p->combohit = swap16(p->combohit);
                    p->victory = swap16(p->victory);
                    p->initflag = swap32(p->initflag);
                    p->fight_min = swapF32(p->fight_min);
                    p->fight_max = swapF32(p->fight_max);
                    p->speed_min = swapF32(p->speed_min);
                    p->speed_max = swapF32(p->speed_max);
                    p->armor_min = swapF32(p->armor_min);
                    p->armor_max = swapF32(p->armor_max);
                    p->magic_min = swapF32(p->magic_min);
                    p->magic_max = swapF32(p->magic_max);
                    p->height = swapF32(p->height);
                    p->width = swapF32(p->width);
                    p->attny = swapF32(p->attny);
                    p->coly = swapF32(p->coly);
                    p->powerup_time = swapF32(p->powerup_time);
                    p->streakfwdmul = swapF32(p->streakfwdmul);
                    for (j = 0; j < 3; j++) {
                        p->weapon_offset[j] = swapF32(p->weapon_offset[j]);
                        p->turboa_offset[j] = swapF32(p->turboa_offset[j]);
                        p->familiar_offset[j] = swapF32(p->familiar_offset[j]);
                        p->fam_proj_offset[j] = swapF32(p->fam_proj_offset[j]);
                    }
                    for (j = 0; j < 10; j++) {
                        for (k = 0; k < 3; k++) {
                            p->weapon_fx_offset[j][k] = swapF32(p->weapon_fx_offset[j][k]);
                            p->weapon_fx_scale[j][k] = swapF32(p->weapon_fx_scale[j][k]);
                        }
                    }
                }
                for (i = 0; i < numEmitters; i++) {
                    PlyrSfx *e = &HDRP(index)->sfx[i];

                    e->zmod = swap16(e->zmod);
                    e->alphamod = swap16(e->alphamod);
                    e->flags = swap32(e->flags);
                    e->next = swap32(e->next);
                    e->sfxidx = swap32(e->sfxidx);
                    e->sndidx = swap32(e->sndidx);
                    e->maxlen = swapF32(e->maxlen);
                    e->radius = swapF32(e->radius);
                    e->scale = swapF32(e->scale);
                    e->color = swap32(e->color);
                    for (j = 0; j < 3; j++) {
                        e->offset[j] = swapF32(e->offset[j]);
                    }
                }
                for (i = 0; i < numDamage; i++) {
                    PlyrDamage *d = &HDRP(index)->damage[i];

                    d->type = swap16(d->type);
                    d->flags = swap16(d->flags);
                    d->fxidx = swap16(d->fxidx);
                    d->hitfxidx = swap16(d->hitfxidx);
                    d->loopfxidx = swap16(d->loopfxidx);
                    d->next = swap16(d->next);
                    d->startframe = swap16(d->startframe);
                    d->endframe = swap16(d->endframe);
                    d->helpidx = swap16(d->helpidx);
                    d->hitrad = swapF32(d->hitrad);
                    d->radius = swapF32(d->radius);
                    d->minrad = swapF32(d->minrad);
                    d->delay = swapF32(d->delay);
                    d->mintime = swapF32(d->mintime);
                    d->maxtime = swapF32(d->maxtime);
                    d->angle = swapF32(d->angle);
                    d->arc = swapF32(d->arc);
                    d->pitch = swapF32(d->pitch);
                    d->amount = swapF32(d->amount);
                    d->speed_min = swapF32(d->speed_min);
                    d->speed_max = swapF32(d->speed_max);
                    d->weight = swapF32(d->weight);
                    d->dmgtype = swap32(d->dmgtype);
                    for (j = 0; j < 3; j++) {
                        d->offset[j] = swapF32(d->offset[j]);
                    }
                }
            }
            if (doresolve != 0) {
                initEmitters(index);
            }
        } else {
            FatalErrorf(psfx_str_nofile, tbuf);
        }
    } else if (doresolve != 0) {
        if (((PlyrData *) PlayerData[index])->initflag == 0) {
            initEmitters(index);
        }
    }
}


void LoadPdataFile(void)
{
  s32 i;
  s32 max = 0;
  for (i = 0; i < 16; i++) {
    plyr_data_mem[i] = NULL;
    if (LoadPdata(i) > max) { max = plyr_data_size[i]; }
  }
  for (i = 0; i < 4; i++) {
    plyr_data_type[i] = -1;
    plyr_data_copy[i] = AllocMem(max);
    PlayerData[i] = NULL;
  }
}

