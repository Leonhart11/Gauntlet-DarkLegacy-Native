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
#include "game/audio/sndfx.h"
#include "game/sound/sounds.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"

static const char psfx_str_psys[] = "Unable to generate psys";
static const char psfx_str_toolarge[] = "pdata file %s: file on disk go too large for buffer";
static const char psfx_str_nofile[] = "No player data file: %s";

/* tbuf, partner_parent and weaptrail_dalpha are Xbox PSFX.OBJ names;
 * plyr_type, plyr_buf, pdata_size and gPlyrData are not in the Xbox lists. */
static char tbuf[0x20];
static s32 plyr_type[4];
static void *plyr_buf[4];
static s32 pdata_size[16];
plyr_data *gPlyrData[4];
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
void *plyr_data_type[16] = { NULL };


void PlayerSfxClearData(PlyrSfx *, s32);
void PlayerSfxInitData(Player *, PlyrSfx *, s32, void *);
#define PSFX_HDR(i) ((PlyrData *)gPlyrData[i])
void PlayerSfxInit(Player *ctx, PlyrSfx *e, void *arg);

void PlayerDoWeapTrail(Player *player) {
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

    lastIndex = player->weap_trail_max;
    if (player->node == NULL || gFrameTicks == 0) {
        return;
    }

    if (lastIndex >= 0 || player->weap_trail_flag != 0) {
        index = 0;
        offset = 0;
        while (index <= lastIndex) {
            slot = &player->weap_trail_node[index];
            if ((node = *slot) != NULL) {
                if ((((mbnode *)node)->flags & 0x200) != 0) {
                    alpha = 255 - ((mbnode *)node)->alpha;
                } else {
                    alpha = 0;
                }
                alpha += weaptrail_dalpha * gFrameTicks;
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

        while (lastIndex >= 0 && player->weap_trail_node[lastIndex] == NULL) {
            lastIndex--;
        }
        player->weap_trail_max = lastIndex;

        if (player->weap_trail_flag != 0) {
            if (maximumIndex <= lastIndex && lastIndex < 7) {
                chosenIndex = lastIndex + 1;
            } else {
                chosenIndex = maximumIndex;
            }
            GetWorldMat(player->weaphold_node, matrix, 0);
            if (minimumIndex <= lastIndex) {
                node = player->weap_trail_node[minimumIndex];
                if (node != NULL) {
                    d[0] = ((mbnode *)node)->mat[3][0] - matrix[12];
                    d[1] = ((mbnode *)node)->mat[3][1] - matrix[13];
                    d[2] = ((mbnode *)node)->mat[3][2] - matrix[14];
                    if ((f64)(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) < 0.01) {
                        return;
                    }
                }
            }

            node = player->weaphold_node;
            slot = (mbnode **)((u8 *)player + chosenIndex * 4);
            object = (((mbnode *)node)->index & 0xFFFF) | (player->geo_handle << 16);
            if (*(slot += 0x202) != NULL) {
                MBRemoveNode(*slot, 1);
            }
            *slot = MBNewObject(object, matrix, 0, 0x800);
            if (chosenIndex > player->weap_trail_max) {
                player->weap_trail_max = chosenIndex;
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
void PlyrSfxDoDamage(Player *obj, s32 idx, f32 t0, f32 t1, Player *other, f32 *offset) {
    PlyrDamage *e;
    f32 v[3];
    f32 frames[2]; /* start and end frame */

    if (idx >= 0) {
        e = &PSFX_HDR(obj->index)->damage[idx];
        frames[0] = e->startframe;
        frames[1] = e->endframe;
        if (t1 >= e->startframe && (frames[1] < 0.0f || t0 < frames[1])) {
            if (e->flags & 0x2000) {
                flashAmbient(obj, other, -0.8f);
            } else if (e->flags & 0x20) {
                flashAmbient(obj, other, -0.6f);
            } else if (e->flags & 0x10) {
                flashAmbient(obj, other, -0.4f);
            }
        }
        if (frames[1] < 0.0f) {
            frames[1] = frames[0];
        } else {
            frames[1] += 1.0f;
        }
        if (t0 < 1.0f && t1 >= 1.0f && e->helpidx >= 0) {
            NewHelp(e->helpidx, obj->index, obj->col_pos);
        }
        if (e->flags & 0x400) {
            if (t1 >= frames[0] && t1 < frames[1]) {
                if (obj->weaphold_node != NULL) {
                    MBTreeSetFlags(obj->weaphold_node, 2, 0);
                }
            } else {
                if (obj->weaphold_node != NULL) {
                    MBTreeClearFlags(obj->weaphold_node, 2, 0);
                }
            }
        }
        if (e->flags & 0x80) {
            frames[1] = frames[0];
        }
        if (t1 >= frames[0] && t0 < frames[1]) {
            if (0.0f != e->amount) {
                obj->power_target -= obj->powsub;
                obj->powsub = 0.0f;
            }
            partner_parent = (u8 *)other;
            switch (e->type) {
            case 0:
            case 5:
                break;
            case 2:
                PlyrSfxDoDamageSub(obj, e, 0, offset);
                break;
            case 3:
            case 4:
                PlyrSfxDoDamageSub(obj, e, 1, offset);
                break;
            case 10: {
                s32 i;
                s32 count = 0;
                if (t1 != t0) {
                    u32 mask = obj->atts_damagetype & 0xFFB7FFFF;
                    if (frames[0] == frames[1]) {
                        if (0.0 == e->delay) {
                            YawVec3(&obj->mat[8], v, e->angle);
                            count = PlayerStartMissile(obj, v, mask, 0, -1.0f, 2.0f);
                        } else {
                            for (frames[1] = 0.0f; frames[1] < 1.0; frames[1] += 1.0 / e->delay) {
                                YawVec3(&obj->mat[8], v, e->angle * frames[1]);
                                v[0] *= 0.3;
                                v[1] *= 1.5;
                                v[2] *= 0.3;
                                count += PlayerStartMissile(obj, v, mask, 0, 5.0f, 2.0f);
                            }
                        }
                    } else {
                        if (e->delay > 0.0) {
                            if ((s32)fmodTrunc(e->delay, t1 - frames[0]) != 0) {
                                break;
                            }
                        }
                        {
                            f32 angle = e->angle;
                            if (e->flags & 0x300) {
                                f32 scale;
                                if (frames[1] > frames[0]) {
                                    scale = (t1 - frames[0]) / (frames[1] - frames[0]);
                                } else {
                                    scale = 1.0f;
                                }
                                if (e->flags & 0x200) {
                                    scale = 1.0 - scale;
                                }
                                angle *= scale;
                            }
                            YawVec3(&obj->mat[8], v, angle);
                        }
                        v[1] = 1.0f;
                        {
                            f32 *p = v;
                            p[0] *= e->offset[0];
                            p[1] *= e->offset[1];
                            *(p += 2) *= e->offset[2];
                        }
                        count = PlayerStartMissile(obj, v, mask, 0, -1.0f, 2.0f);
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
                        if (t1 > 1.0f + frames[0]) {
                            count = 0;
                        }
                    }
                    if (count > 0 && (obj->atts_damagetype & 0x100000)) {
                        PlayerUsePowerup(obj, 5, 0x100000, 1.0f);
                    }
                }
                break;
            }
            default:
                PlyrSfxDoDamageSub(obj, e, 1, offset);
                break;
            }
        }
        if (e->next >= 0) {
            PlyrSfxDoDamage(obj, e->next, t0, t1, other, offset);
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

s32 PlyrSfxDoDamageSub(Player *obj, PlyrDamage *e, s32 flag, f32 *offset) {
    f32 pos[4];
    f32 vel[3];
    f32 rot[3];
    u8 pad[12];
    s32 index;
    s32 handle;
    PlyrSfx *anim;
    u32 flags;

    index = obj->index;
    if (flag != 0) {
        pos[0] = e->offset[0];
        pos[1] = e->offset[1];
        pos[2] = e->offset[2];
        if (offset != NULL) {
            MulBodyVecMat4(offset, offset, obj->mat);
            pos[0] = offset[0] + pos[0];
            pos[1] = offset[1] + pos[1];
            pos[2] = offset[2] + pos[2];
        }
    } else if (offset != NULL) {
        MulVecMat3(e->offset, pos, obj->mat);
        pos[0] = offset[0] + pos[0];
        pos[1] = offset[1] + pos[1];
        pos[2] = offset[2] + pos[2];
    } else {
        MulVecMat4(e->offset, pos, obj->mat);
    }
    handle = DoPlyrSfx((s32 *)obj, e->fxidx, pos, flag, -1);
    if (handle >= 0) {
        anim = &PSFX_HDR(index)->sfx[e->fxidx];
        flags = 0;
        switch (e->type) {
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
        if (optionsAudioAndPrefs30.multiplayer == 2) {
            flags |= 1;
        } else {
            flags |= 0x200;
        }
        if (e->flags & 0x40) {
            flags &= ~4;
        }
        if (e->dmgtype & 0x20000) {
            flags |= 0x20000;
        }
        Effects[handle].flags |= flags;
        if ((anim->flags & 0x10) && e->hitfxidx < 0) {
            PlaceEffectOnFloor(handle, Effects[handle].node);
        }
        if (0.0f != e->angle) {
            YawMat3((f32 *)Effects[handle].node, e->angle);
        }
        if (0.0f != e->pitch) {
            PitchMat3((f32 *)Effects[handle].node, e->pitch);
        }
        {
            f32 time = e->amount;

            if (time < 0.0f) {
                time = obj->stat_damage * -time;
            }
            if (time > 0.0f) {
                Effects[handle].damage = time;
                Effects[handle].mindp = e->arc;
                Effects[handle].damageradius = e->radius;
                Effects[handle].damagetype = e->dmgtype;
                Effects[handle].damagedelay = e->delay;
                if (e->mintime > 0.0) {
                    Effects[handle].minendtime = gClockTime + e->mintime;
                }
                Effects[handle].owner = index + 1;
                if (e->hitfxidx >= 0) {
                    PlyrSfx *next = &PSFX_HDR(index)->sfx[e->hitfxidx];

                    SfxSetHit(handle, next->sfxidx, next->sndidx, next->sndidx);
                    if (next->flags & 0x10) {
                        Effects[handle].flags |= 0x200000;
                    }
                }
                if (e->loopfxidx >= 0) {
                    SfxSetMorph(handle, PSFX_HDR(index)->sfx[e->loopfxidx].sfxidx, 0, e->maxtime);
                    if (e->flags & 0x800) {
                        Effects[handle].flags |= 0x8000;
                    }
                }
                if (e->radius) {
                    SfxSetLight(handle, (f32 *)&plight_color.vec[obj->char_type], 2.0 * e->radius);
                } else if (e->hitrad) {
                    SfxSetLight(handle, (f32 *)&plight_color.vec[obj->char_type], 2.0 * e->hitrad);
                }
                if (e->speed_min > 0.0f) {
                    f32 speed = 0.5f * (e->speed_max - e->speed_min) + e->speed_min;

                    if (e->flags & 4) {
                        vel[0] = obj->mat[8];
                        vel[1] = obj->mat[9];
                        vel[2] = obj->mat[10];
                    } else {
                        CalcPlayerSfxVel(obj, vel, speed);
                    }
                    if (e->type == 2) {
                        if (0.0f != e->angle) {
                            YawVec3(vel, vel, e->angle);
                        }
                        if ((e->flags & 8) && 0.0f != e->pitch) {
                            PitchVec3(vel, vel, e->pitch);
                        }
                    }
                    if (anim->flags & 8) {
                        rot[0] = Random(1.5707964f);
                        rot[1] = 0.0f;
                        rot[2] = Random(1.5707964f);
                        SfxSetPhysics(handle, vel, rot, e->weight, e->hitrad);
                    } else {
                        SfxSetPhysics(handle, vel, NULL, e->weight, e->hitrad);
                    }
                } else {
                    SfxSetPhysics(handle, NULL, NULL, e->weight, e->hitrad);
                }
                if ((gControllerButtons & 0x10) && (gControllerButtons & 1)) {
                    DmgFxAdd(handle);
                }
            } else if (e->hitfxidx >= 0) {
                PlyrSfx *next = &PSFX_HDR(index)->sfx[e->hitfxidx];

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
s32 DoPlyrSfx(s32 *obj, s32 index, f32 *offset, s32 local, s32 effect) {
    f32 final[3];
    f32 pos[3];
    PlyrSfx *entry;
    s32 result;
    u32 flags;
    s32 type;

    type = obj[0];
    result = -1;
    if (index < 0) {
        return -1;
    }
    entry = &PSFX_HDR(type)->sfx[index];
    flags = entry->flags;
    if (flags & 0x400) {
        MBTreeSetFlags((void *)obj[0x74 / 4], 1, 0);
        MBTreeSetFlags(*(void **)(obj[0x74 / 4] + 0x78), 2, 2);
    }
    if (flags & 0x100) {
        s32 vol = entry->maxlen;
        f32 f40 = entry->radius;
        s16 s44 = entry->zmod;
        SetSkinFX(&((Player *)obj)->skinfx, entry->sfxidx, vol, s44, f40);
    } else if (flags & 0x0F000000) {
        PsfxDoParticle((Player *)obj, entry, effect);
    } else if (!(flags & 0x200)) {
        if (local == 0) {
            MulVecMat3(entry->offset, pos, (f32 *)((u8 *)obj + 0x14));
        } else {
            pos[0] = entry->offset[0];
            pos[1] = entry->offset[1];
            pos[2] = entry->offset[2];
        }
        if (flags & 1) {
            local = 1;
            final[0] = pos[0];
            final[1] = pos[1];
            final[2] = pos[2];
        } else if (offset != NULL) {
            final[0] = offset[0] + pos[0];
            final[1] = offset[1] + pos[1];
            final[2] = offset[2] + pos[2];
        } else {
            final[0] = pos[0];
            final[1] = pos[1];
            final[2] = pos[2];
        }
        result = DoPlyrSfxSub((Player *)obj, entry, final, local, flags, effect);
    }
    if (entry->sndidx >= 0 && !(flags & 0x0F000000)) {
        AudioPlay3DSel(entry->sndidx, 0xE0, (f32 *)((u8 *)obj + 0x44), 1);
    }
    if (flags & 2) {
        ShakeCamera(0, 0, 0x5A, 0x64, 0.1f);
    }
    if (flags & 0x20) {
        SafeRockSetup();
    }
    if (entry->next >= 0) {
        DoPlyrSfx(obj, entry->next, offset, local, result);
    }
    return result;
}

s32 DoPlyrSfxSub(Player *obj, PlyrSfx* info, f32* pos, s32 flag, u32 flags, s32 idx) {
    s32 id;
    s32 a;
    s32 b;
    s32 handle;

    id = info->sfxidx;
    if (id >= 0) {
        b = 0x800;
        a = 0;
        if (flags & 4) {
            b |= 0x80080;
        }
        if (flags & 0x1000) {
            b |= 0x800000;
        }
        if (flags & 0x4000) {
            b &= ~0x800;
            b |= 0x2000;
        }
        if (flags & 0x10) {
            a |= 0x200000;
        }
        if (flags & 0x8000) {
            a |= 0x10000;
        }
        if (flags & 0x10000) {
            a |= 0x400000;
        }
        handle = StartFXSub(id, pos, a, b, info->maxlen);
        if (handle < 0) {
            return handle;
        }
        if (flags & 0x80) {
            SfxSetMat(handle, (u8 *)obj + 0x14, obj->node->mat[3]);
        } else if (flags & 0x40) {
            if ((flags & 0x2000) && partner_parent != NULL) {
                obj = (Player *)partner_parent;
            }
            if (flag != 0) {
                MulVecMat4(pos, pos, obj->mat);
            }
            SfxSetMat(handle, (u8 *)obj + 0x14, pos);
        } else if (flag != 0) {
            void* v;
            if ((flags & 0x2000) && partner_parent != NULL) {
                obj = (Player *)partner_parent;
            }
            if ((flags & 0x40000) && idx >= 0) {
                v = Effects[idx].node;
            } else if (flags & 0x800) {
                v = obj->node->parent;
            } else if (flags & 1) {
                v = obj->node;
            } else {
                v = obj->node->child;
            }
            SfxSetParent(handle, v);
        } else if ((flags & 0x40000) && idx >= 0) {
            SfxSetParent(handle, Effects[idx].node);
        }
        if (flags & 0x20000) {
            SfxSetStreak(handle, WeaponStreakTex, class_color[obj->class_id], 0x40, 2.0f, 1.0f);
        }
        if (*(u32*)Effects[handle].atree.root != 0) {
            MBTreeSetAmbientAdd(*(void**)Effects[handle].atree.root, 0x1FF, 1);
        }
        if (info->color != 0xFFFFFFFF) {
            MBTreeSetColor(*(void**)Effects[handle].atree.root, info->color, 1);
        }
    } else {
        handle = -1;
    }
    return handle;
}


static inline f32 AngleToRad(s16 angle) {
    return 0.01 * angle;
}

void PsfxDoParticle(Player *player, PlyrSfx *sfx, s32 effect) {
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
    if ((flags & 0x40000) && effect >= 0) {
        model = Effects[effect].node;
    } else if ((flags & 0x2000) && partner_parent != NULL) {
        model = ((Player *)partner_parent)->node;
    } else if (sndidx == -1) {
        model = player->node;
    } else {
        model = (void *)sndidx;
    }
    switch (type) {
    case 0x2000000:
        p = MBNewPsysDefault(gIdentityMatrix, model, 0, 1);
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
        p = MBNewPsysDefault(gIdentityMatrix, model, 0, 1);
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
        ErrorPrintf(psfx_str_psys);
        return;
    }
    p->mat[3][0] = sfx->offset[0];
    p->mat[3][1] = sfx->offset[1];
    p->mat[3][2] = sfx->offset[2];
    MBPsysSetPSpeed(p, rot);
    MBPsysSetPTex(p, sfxidx);
}

void PlayerSfxClearData(PlyrSfx *p, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, p++) {
        if (!(p->flags & 0x0F000100) && p->sfxidx >= 0) {
            ClearCustomEffect(p->sfxidx);
            p->sfxidx = -1;
        }
    }
}

void PlayerSfxInitData(Player *player, PlyrSfx *sfx, s32 count, void *hdr) {
    s32 i;

    for (i = 0; i < count; i++) {
        sfx[i].sfxidx = -1;
        sfx[i].sndidx = -1;
    }
    for (i = 0; i < count; i++) {
        PlayerSfxInit(player, sfx + i, hdr);
    }
}

void PlayerSfxInit(Player *ctx, PlyrSfx *e, void *arg) {
    s32 *node;
    s32 id;
    s32 t;

    if (e->sfxidx == -1) {
        if (e->flags & 0x0F000100) {
            t = (s32)player_model_slots[ctx->index].arena;
            e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, t, t, 0);
            t = (s32)player_model_slots[ctx->index].sfx_arena;
            if (e->sfxidx == 0) {
                e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, t, t, 0);
            }
            if (e->sfxidx == 0) {
                e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, -1, -1, 0);
            }
        } else {
            e->sfxidx = InitCustomEffect(arg, e->fxdesc, e->zmod, e->alphamod);
        }
    }
    if (e->sndidx == -1) {
        if (e->flags & 0x0F000000) {
            if (e->snddesc[0] != 0) {
                sprintf(tbuf, "%s%s", ctx->prefix, e->snddesc);
                id = MBOX_ReallyFindObject(tbuf, ctx->geo_handle, ctx->geo_handle, 1);
                node = (s32 *)AtreeFindMbidxNode(ctx->atree.root, id);
                if (node != NULL) {
                    e->sndidx = *node;
                } else {
                    e->sndidx = -1;
                }
            } else {
                e->sndidx = -1;
            }
        } else if (e->snddesc[0] != 0) {
            e->sndidx = AudioFindSound(e->snddesc, 0, 1);
        } else {
            e->sndidx = -1;
        }
    }
}

#pragma push

/* needs #pragma inline_depth(0): without it ClearAllPlyrData inlines PlayerSfxClearData instead of calling it (27 -> 43 instructions) ; no pragma-free source found */
#pragma inline_depth(0)
void ClearAllPlyrData(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (gPlyrData[i] != NULL) {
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

void ClearPlyrData(s32 idx) {
    PlyrData **pp = (PlyrData **)&gPlyrData[idx];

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

#define HDRP(p) ((PlyrData *) gPlyrData[p])
static inline void initEmitters(s32 player) {
    PlyrData *hdr = (PlyrData *) gPlyrData[player];

    PlayerSfxInitData(&gPlayers[player], (PlyrSfx *) hdr->sfx, *(s16 *) hdr, (void *) player_model_slots[player].sfx_buf);
    ((PlyrData *) gPlyrData[player])->initflag = 1;
}

static inline s32 LoadPdata(s32 i) {
    sprintf(tbuf, "%s.wad", player_desc[i]);
    if (FileExists("pdata", tbuf) != 0) {
        if (plyr_data_type[i] == NULL) {
            plyr_data_type[i] = AllocFile("pdata", tbuf);
            pdata_size[i] = mlmLastFileSize;
        } else if (MLMReadFile("pdata", tbuf, pdata_size[i], plyr_data_type[i]) == 0) {
            FatalErrorf(psfx_str_toolarge, tbuf);
        }
    } else {
        ErrorPrintf(psfx_str_nofile, tbuf);
        plyr_data_type[i] = NULL;
        pdata_size[i] = 0;
    }
    return pdata_size[i];
}

void LoadPlyrData(s32 player, s32 type, s32 init) {
    s32 mode = 0;
    ChunkTable table;
    s32 numData;
    s32 numEmitters;
    s32 numDamage;
    u8 ok;
    s32 i;
    s32 j;
    s32 k;

    if (player < 0 || type < 0) {
        return;
    }
    if (type != plyr_type[player] || (gPlayers[player].state != 0 && init != 0)) {
        if ((gControllerButtons & 0x10) && LoadGauntWorldDone(0, -1) != 0) {
            mode = 2;
        } else {
            mode = 1;
        }
    }
    if (mode != 0) {
        if (mode == 2) {
            LoadPdata(type);
        }
        if (plyr_data_type[type] != NULL) {
            memcpy(plyr_buf[player], plyr_data_type[type], pdata_size[type]);
            ok = MBSetupWad(&table, plyr_buf[player]);
            gPlyrData[player] = MBGetFromWad(&table, TAG("PDAT"), &numData);
            HDRP(player)->sfx = MBGetFromWad(&table, TAG("SFXX"), &numEmitters);
            HDRP(player)->damage = MBGetFromWad(&table, TAG("DAMG"), &numDamage);
            HDRP(player)->initflag = 0;
            plyr_type[player] = type;
            if (ok) {
                for (i = 0; i < numData; i++) {
                    PlyrData *p = &HDRP(player)[i];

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
                    PlyrSfx *e = &HDRP(player)->sfx[i];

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
                    PlyrDamage *d = &HDRP(player)->damage[i];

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
            if (init != 0) {
                initEmitters(player);
            }
        } else {
            FatalErrorf(psfx_str_nofile, tbuf);
        }
    } else if (init != 0) {
        if (((PlyrData *) gPlyrData[player])->initflag == 0) {
            initEmitters(player);
        }
    }
}


void LoadPdataFile(void)
{
  s32 i;
  s32 max = 0;
  for (i = 0; i < 16; i++) {
    plyr_data_type[i] = NULL;
    if (LoadPdata(i) > max) { max = pdata_size[i]; }
  }
  for (i = 0; i < 4; i++) {
    plyr_type[i] = -1;
    plyr_buf[i] = AllocMem(max);
    gPlyrData[i] = NULL;
  }
}

