/* game/sfx/psfx.c: 0x80089120-0x8008bc50, merged from 13 single-function units. */
#include "types.h"
#include "game/effect.h"
#include "game/mbnode.h"

static const char psfx_str_psys[] = "Unable to generate psys";
static const char psfx_str_toolarge[] = "pdata file %s: file on disk go too large for buffer";
static const char psfx_str_nofile[] = "No player data file: %s";

/* Shared declarations (one per symbol for the whole file). */
/* Player-data state (Xbox PDB: tbuf, plyr_data_type). */
static char tbuf[0x20];
static s32 plyr_type[4];
static void *plyr_buf[4];
static s32 pdata_size[16];
void *gPlyrData[4];
extern Effect Effects[64];
u8 *partner_parent;
s32 weaptrail_dalpha = 32;
extern u32 gFrameTicks;
extern s32 pmissile_sfxidx[];
void *MBRemoveNode(void *node, s32 mode);
void MBTreeSetAlpha(void *node, s32 alpha, s32 mode);
void GetWorldMat(void *node, f32 *matrix, void *offset);
void *MBNewObject(s32 object, f32 *matrix, void *parent, u32 flags);
void MBTreeSetFlags(void *node, u32 flags, s32 recurse);
void MBTreeClearFlags(void *node, u32 flags, s32 recurse);
void YawVec3(f32 *src, f32 *out, f32 yaw);
void MulVecMat3(const f32 *vector, f32 *out, const f32 *matrix);
void MulVecMat4(const f32 *vector, f32 *out, const f32 *matrix);
void ClearCustomEffect(s32 index);

/* Player-data records (see plyr_sfx / plyr_damage in the Xbox PDB). */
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
    /* 0x54 */ s16 helpidx;     /* msgPost id */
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

/* View of the player struct (gPlayers[], Player, 0x335C) as the player-sfx code
 * uses it.  Names follow the Xbox `player` struct where the GC layout matches it
 * (GC = Xbox - 0x164 from weapnode on). */
typedef struct PlayerSfxView {
    /* 0x000 */ s32 index;
    /* 0x004 */ u8 plyr_color[4];    /* s32; class_color[] index */
    /* 0x008 */ s32 type;            /* plyr type: plight_color[] index */
    /* 0x00C */ u8 unkC[8];
    /* 0x014 */ f32 mtx[8];          /* objgrp.worldmat rows 0-1 */
    /* 0x034 */ f32 fwd[3];          /* objgrp.worldmat row 2: facing axis */
    /* 0x040 */ u8 unk40[0x14];
    /* 0x054 */ f32 pos[3];          /* objgrp.attn_pos */
    /* 0x060 */ u8 unk60[0x14];
    /* 0x074 */ struct mbnode *node; /* objgrp.node */
    /* 0x078 */ u8 unk78[4];
    /* 0x07C */ void *atree;
    /* 0x080 */ u8 unk80[0x84];
    /* 0x104 */ f32 fight;           /* atts.fight (damage stat) */
    /* 0x108 */ u8 unk108[0x14];
    /* 0x11C */ u32 atts_damagetype;     /* atts.damagetype */
    /* 0x120 */ u8 unk120[0x5A0];
    /* 0x6C0 */ char prefix[8];      /* model-name prefix */
    /* 0x6C8 */ u8 unk6C8[0x18];
    /* 0x6E0 */ struct mbnode *weapnode;
    /* 0x6E4 */ u8 unk6E4[0x110];
    /* 0x7F4 */ s32 model;
    /* 0x7F8 */ u8 unk7F8[4];        /* weap_texmod */
    /* 0x7FC */ f32 ambientadd;
    /* 0x800 */ s32 weap_trail_max;  /* highest live weap_trail_node index */
    /* 0x804 */ s32 weap_trail_flag;
    /* 0x808 */ struct mbnode *weap_trail_node[8];
    /* 0x828 */ f32 power;
    /* 0x82C */ u8 unk82C[0x90];
    /* 0x8BC */ f32 floorslope;
    /* 0x8C0 */ u32 floor_surf;
    /* 0x8C4 */ u8 unk8C4[0x4C];
    /* 0x910 */ f32 powsub;
} PlayerSfxView;

typedef struct PsfxVec {
    f32 x, y, z;
} PsfxVec;

typedef struct PsfxLightColors { /* plight_color: 8 RGB light colours */
    PsfxVec vec[8];
} PsfxLightColors;

PsfxLightColors plight_color = { {
    { 2.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 0.0f, 2.0f, 2.0f }, { 0.0f, 2.0f, 0.0f },
    { 2.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 2.0f }, { 0.0f, 2.0f, 2.0f }, { 0.0f, 2.0f, 0.0f } } };
void *plyr_data_type[16] = { NULL };


typedef struct PlayerModelSlot { /* player_model_slots[] (player.c), stride 0x4C; Xbox playermodelinfo */
    /* 0x00 */ u8 pad0[0x10];
    /* 0x10 */ s32 arena;        /* modelidx: texture arena */
    /* 0x14 */ u8 pad14[0x20];
    /* 0x34 */ s32 sfx_arena;    /* sfxmodelidx */
    /* 0x38 */ u8 pad38[0x10];
    /* 0x48 */ s32 sfx_buf;      /* sfxatreelist */
} PlayerModelSlot;

extern PlayerModelSlot player_model_slots[];
extern char player_desc[][4];
extern s32 mlmLastFileSize;
int sprintf(char *, const char *, ...);
s32 FileExists(char *, char *);
void *AllocFile(char *, char *);
s32 MLMReadFile(char *, char *, s32, void *);
void FatalErrorf(const char *, ...);
void ErrorPrintf(const char *, ...);
void *AllocMem(s32);
void PlayerSfxClearData(PlyrSfx *, s32);
void PlayerSfxInitData(PlayerSfxView *, PlyrSfx *, s32, void *);
#define PSFX_HDR(i) ((PlyrData *)gPlyrData[i])
void PlayerSfxInit(PlayerSfxView *ctx, PlyrSfx *e, void *arg);

/* ===== auto/text_80089120.c ===== */
#pragma push
static inline f32 TrailNodeDistSq(mbnode *e, f32 *pos) {
    f32 dx = e->mat[3][0] - pos[0];
    f32 dy = e->mat[3][1] - pos[1];
    f32 dz = e->mat[3][2] - pos[2];

    return dx * dx + dy * dy + dz * dz;
}

#pragma optimize_for_size on
void PlayerDoWeapTrail(PlayerSfxView *player) {
    f32 matrix[16];
    u8 unused[12];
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
    f32 dx;
    f32 dy;
    f32 dz;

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
            GetWorldMat(player->weapnode, matrix, 0);
            if (minimumIndex <= lastIndex) {
                node = player->weap_trail_node[minimumIndex];
                if (node != NULL) {
                    dx = ((mbnode *)node)->mat[3][0] - matrix[12];
                    dy = ((mbnode *)node)->mat[3][1] - matrix[13];
                    dz = ((mbnode *)node)->mat[3][2] - matrix[14];
                    if ((f64)(dx * dx + dy * dy + dz * dz) < 0.01) {
                        return;
                    }
                }
            }

            node = player->weapnode;
            slot = (mbnode **)((u8 *)player + chosenIndex * 4);
            object = (((mbnode *)node)->index & 0xFFFF) | (player->model << 16);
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
#pragma pop

/* ===== auto/text_80089350.c ===== */
#pragma push

void SetAmbientSpecial(f32, f32);
void msgPost(s32, s32, void *);
s32 PlyrSfxDoDamageSub(PlayerSfxView *, PlyrDamage *, s32, f32 *);
s32 PlayerStartMissile(PlayerSfxView *, f32 *, u32, s32, f32, f32);

long long __cvt_dbl_usll(double);
f32 __cvt_sll_flt(long long);
void MBRemovePolyInst(void *);
s32 player_get_powerup_state(PlayerSfxView *, s32, s32, f32);

static inline void shake80089350(PlayerSfxView *obj, PlayerSfxView *other, f32 power) {
    SetAmbientSpecial(0.033333335f, power);
    obj->ambientadd = 2.0f;
    if (other != NULL) {
        other->ambientadd = 2.0f;
    }
}

static inline f32 *vecMul80089350(f32 *dst, f32 *scale) {
    dst[0] *= scale[0];
    dst[1] *= scale[1];
    dst[2] *= scale[2];
    return dst;
}

static inline f32 mod80089350(f32 y, f32 x) {
    long long n;
    if (__fabs(y) > __fabs(x)) {
        return x;
    }
    n = __cvt_dbl_usll(x / y);
    return x - y * __cvt_sll_flt(n);
}

#pragma exceptions on
#pragma optimize_for_size on
#pragma opt_lifetimes off
void PlyrSfxDoDamage(PlayerSfxView *obj, s32 idx, f32 t0, f32 t1, PlayerSfxView *other, f32 *offset) {
    PlyrDamage *e;
    f32 start;
    f32 end;
    f32 v[3];
    u8 pad[8];

    if (idx >= 0) {
        e = &PSFX_HDR(obj->index)->damage[idx];
        start = e->startframe;
        end = e->endframe;
        if (t1 >= e->startframe && (end < 0.0f || t0 < end)) {
            if (e->flags & 0x2000) {
                shake80089350(obj, other, -0.8f);
            } else if (e->flags & 0x20) {
                shake80089350(obj, other, -0.6f);
            } else if (e->flags & 0x10) {
                shake80089350(obj, other, -0.4f);
            }
        }
        if (end < 0.0f) {
            end = start;
        } else {
            end += 1.0f;
        }
        if (t0 < 1.0f && t1 >= 1.0f && e->helpidx >= 0) {
            msgPost(e->helpidx, obj->index, obj->pos);
        }
        if (e->flags & 0x400) {
            if (t1 >= start && t1 < end) {
                if (obj->weapnode != NULL) {
                    MBTreeSetFlags(obj->weapnode, 2, 0);
                }
            } else {
                if (obj->weapnode != NULL) {
                    MBTreeClearFlags(obj->weapnode, 2, 0);
                }
            }
        }
        if (e->flags & 0x80) {
            end = start;
        }
        if (t1 >= start && t0 < end) {
            if (0.0f != e->amount) {
                obj->power -= obj->powsub;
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
                    if (start == end) {
                        if (0.0 == e->delay) {
                            YawVec3(obj->fwd, v, e->angle);
                            count = PlayerStartMissile(obj, v, mask, 0, -1.0f, 2.0f);
                        } else {
                            for (end = 0.0f; end < 1.0; end += 1.0 / e->delay) {
                                YawVec3(obj->fwd, v, e->angle * end);
                                v[0] *= 0.3;
                                v[1] *= 1.5;
                                v[2] *= 0.3;
                                count += PlayerStartMissile(obj, v, mask, 0, 5.0f, 2.0f);
                            }
                        }
                    } else {
                        if (e->delay > 0.0) {
                            if ((s32)mod80089350(e->delay, t1 - start) != 0) {
                                break;
                            }
                        }
                        {
                            f32 angle = e->angle;
                            if (e->flags & 0x300) {
                                f32 scale;
                                if (end > start) {
                                    scale = (t1 - start) / (end - start);
                                } else {
                                    scale = 1.0f;
                                }
                                if (e->flags & 0x200) {
                                    scale = 1.0 - scale;
                                }
                                angle *= scale;
                            }
                            YawVec3(obj->fwd, v, angle);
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
                            if (*(s32 *)((u8 *)pmissile_sfxidx + i * 4) >= 0) {
                                Effect *p = &Effects[*(s32 *)((u8 *)pmissile_sfxidx + i * 4)];
                                if (e->weight > 0.0f) {
                                    p->weight *= e->weight;
                                }
                                if (e->flags & 0x1000) {
                                    if (p->streak != NULL) {
                                        MBRemovePolyInst(p->streak);
                                        p->streak = NULL;
                                    }
                                }
                            }
                        }
                        if (t1 > 1.0f + start) {
                            count = 0;
                        }
                    }
                    if (count > 0 && (obj->atts_damagetype & 0x100000)) {
                        player_get_powerup_state(obj, 5, 0x100000, 1.0f);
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

/* ===== auto/text_800898DC.c ===== */
#pragma push
#pragma exceptions on


typedef struct {
    u8 unk0[0x1C];
    s32 unk1C;
} OptionsPrefsView;

extern OptionsPrefsView optionsAudioAndPrefs30;
extern f32 gClockTime;
extern u64 gControllerButtons;

s32 DoPlyrSfxSub(s32 *obj, s32 idx, f32 *pos, s32 flag, s32 arg4);
void DmgFxAdd(s32 handle);
void SfxSetLight(s32 handle, PsfxVec *v, f32 scale);
void SfxSetMorph(s32 handle, s32 arg1, s32 arg2, f32 arg3);
void SfxSetPhysics(s32 handle, f32 *vel, f32 *rot, f32 arg3, f32 arg4);
void SfxSetHit(s32 handle, s32 arg1, s32 arg2, s32 arg3);
void PlaceEffectOnFloor(s32 handle, void *arg1);
void MulBodyVecMat4(f32 *in, f32 *out, f32 *mtx);
void PitchVec3(f32 *in, f32 *out, f32 angle);
void PitchMat3(void *obj, f32 angle);
void YawMat3(void *obj, f32 angle);
f32 Random(f32 range);

static inline void scale800898DC(f32 *v, f32 x, f32 y, f32 z, f32 s) {
    v[0] = x * s;
    v[1] = y * s;
    v[2] = z * s;
}

#pragma optimize_for_size on
s32 PlyrSfxDoDamageSub(PlayerSfxView *obj, PlyrDamage *e, s32 flag, f32 *offset) {
    u8 pad0[8];
    f32 pos[3];
    f32 vel[3];
    f32 rot[3];
    u8 pad[0x10];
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
            MulBodyVecMat4(offset, offset, obj->mtx);
            pos[0] = offset[0] + pos[0];
            pos[1] = offset[1] + pos[1];
            pos[2] = offset[2] + pos[2];
        }
    } else if (offset != NULL) {
        MulVecMat3(e->offset, pos, obj->mtx);
        pos[0] = offset[0] + pos[0];
        pos[1] = offset[1] + pos[1];
        pos[2] = offset[2] + pos[2];
    } else {
        MulVecMat4(e->offset, pos, obj->mtx);
    }
    handle = DoPlyrSfxSub((s32 *)obj, e->fxidx, pos, flag, -1);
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
        if (optionsAudioAndPrefs30.unk1C == 2) {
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
            YawMat3(Effects[handle].node, e->angle);
        }
        if (0.0f != e->pitch) {
            PitchMat3(Effects[handle].node, e->pitch);
        }
        {
            f32 time = e->amount;

            if (time < 0.0f) {
                time = obj->fight * -time;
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
                    SfxSetLight(handle, &plight_color.vec[obj->type], 2.0 * e->radius);
                } else if (e->hitrad) {
                    SfxSetLight(handle, &plight_color.vec[obj->type], 2.0 * e->hitrad);
                }
                if (e->speed_min > 0.0f) {
                    f32 speed = 0.5f * (e->speed_max - e->speed_min) + e->speed_min;

                    if (e->flags & 4) {
                        vel[0] = obj->fwd[0];
                        vel[1] = obj->fwd[1];
                        vel[2] = obj->fwd[2];
                    } else {
                        f32 y = obj->floorslope;

                        if (obj->floor_surf & 8) {
                            if (y > 0.707) {
                                y = 0.707f;
                            }
                            if (y > 0.0f && y < 0.5) {
                                y = 0.5f;
                            }
                        }
                        scale800898DC(vel, obj->fwd[0], y, obj->fwd[2], speed);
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
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80089EA8.c ===== */
#pragma push


void SetSkinFX(void *, s32, s32, s32, f32);
void PsfxDoParticle(u8 *, PlyrSfx *, s32);
s32 DoPlyrSfx(u8 *, PlyrSfx *, f32 *, s32, u32, s32);
void AudioPlay3DSel(s32, s32, f32 *, s32);
void ShakeCamera(s32, s32, s32, s32, f32);
void SafeRockSetup(void);
#pragma exceptions on
s32 DoPlyrSfxSub(s32 *obj, s32 index, f32 *offset, s32 local, s32 arg4) {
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
        SetSkinFX((u8 *)obj + 0x7DC, entry->sfxidx, vol, s44, f40);
    } else if (flags & 0x0F000000) {
        PsfxDoParticle((u8 *)obj, entry, arg4);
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
        result = DoPlyrSfx((u8 *)obj, entry, final, local, flags, arg4);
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
        DoPlyrSfxSub(obj, entry->next, offset, local, result);
    }
    return result;
}
#pragma pop

/* ===== auto/text_8008A0E4.c ===== */
#pragma push
#pragma exceptions on
extern s32 class_color[];
extern s32 WeaponStreakTex;
s32 StartFXSub(s32, f32*, u32, u32, f32);
void SfxSetMat(s32, u8*, f32*);
void SfxSetParent(s32, void*);
void SfxSetStreak(s32, s32, s32, s32, f32, f32);
s32 DoPlyrSfx(u8* obj, PlyrSfx* info, f32* pos, s32 flag, u32 flags, s32 idx) {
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
            SfxSetMat(handle, obj + 0x14, (f32*)(*(u8**)(obj + 0x74) + 0x30));
        } else if (flags & 0x40) {
            if ((flags & 0x2000) && partner_parent != NULL) {
                obj = partner_parent;
            }
            if (flag != 0) {
                MulVecMat4(pos, pos, (f32*)(obj + 0x14));
            }
            SfxSetMat(handle, obj + 0x14, pos);
        } else if (flag != 0) {
            void* v;
            if ((flags & 0x2000) && partner_parent != NULL) {
                obj = partner_parent;
            }
            if ((flags & 0x40000) && idx >= 0) {
                v = Effects[idx].node;
            } else if (flags & 0x800) {
                v = *(void**)(*(u8**)(obj + 0x74) + 0x74);
            } else if (flags & 1) {
                v = *(void**)(obj + 0x74);
            } else {
                v = *(void**)(*(u8**)(obj + 0x74) + 0x78);
            }
            SfxSetParent(handle, v);
        } else if ((flags & 0x40000) && idx >= 0) {
            SfxSetParent(handle, Effects[idx].node);
        }
        if (flags & 0x20000) {
            SfxSetStreak(handle, WeaponStreakTex, class_color[*(s32*)(obj + 0x4)], 0x40, 2.0f, 1.0f);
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
#pragma pop

/* ===== auto/text_8008A34C.c ===== */
#pragma push
extern char gIdentityMatrix[];
void *MBNewPsysDefault(void *, void *, s32, s32);
void MBPsysSetEVolume(void *, f32, f32);
void MBPsysScalePParm(void *, s32, f32);
void MBPsysSetPTime(void *, f32);
void MBPsysSetPTex(void *, s32);
void MBPsysSetERate4(void *, f32, f32, f32, f32);
void MBPsysSetETime(void *, f32, f32);
void MBPsysSetPSpeed(void *, f32);

static inline f32 AngleToRad(s16 angle) {
    return 0.01 * angle;
}

#pragma optimize_for_size on
void PsfxDoParticle(u8 *arg0, PlyrSfx *arg1, s32 arg2) {
    f32 scale = 30.0 * arg1->radius;
    f32 rot = AngleToRad(arg1->alphamod);
    s32 flags = arg1->flags;
    s32 type;
    s32 sfxidx = arg1->sfxidx;
    s32 sndidx = arg1->sndidx;
    f32 f40 = arg1->maxlen;
    f32 f48 = arg1->scale;
    void *model;
    char *p;

    type = flags & 0x0F000000;
    if ((flags & 0x40000) && arg2 >= 0) {
        model = Effects[arg2].node;
    } else if ((flags & 0x2000) && partner_parent != NULL) {
        model = *(void **)(partner_parent + 0x74);
    } else if (sndidx == -1) {
        model = *(void **)(arg0 + 0x74);
    } else {
        model = (void *)sndidx;
    }
    switch (type) {
    case 0x2000000:
        p = MBNewPsysDefault(gIdentityMatrix, model, 0, 1);
        if (p != NULL) {
            MBPsysSetEVolume(p, 0.2f, 0.0f);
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
        MBPsysSetPTime(p, 360.0f);
        if (1.0 != f48) {
            MBPsysScalePParm(p, 4, f48);
        }
        MBPsysSetERate4(p, scale, scale, scale, scale);
        MBPsysSetETime(p, f40, 0.034f);
        MBPsysSetEVolume(p, 0.5f, 0.5f);
        break;
    }
    if (p == NULL) {
        ErrorPrintf(psfx_str_psys);
        return;
    }
    *(f32 *)(p + 0x30) = arg1->offset[0];
    *(f32 *)(p + 0x34) = arg1->offset[1];
    *(f32 *)(p + 0x38) = arg1->offset[2];
    MBPsysSetPSpeed(p, rot);
    MBPsysSetPTex(p, sfxidx);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8008A584.c ===== */
#pragma push
#pragma optimize_for_size on
void PlayerSfxClearData(PlyrSfx *p, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, p++) {
        if (!(p->flags & 0x0F000100) && p->sfxidx >= 0) {
            ClearCustomEffect(p->sfxidx);
            p->sfxidx = -1;
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8008A5F4.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void PlayerSfxInitData(PlayerSfxView *arg0, PlyrSfx *arg1, s32 arg2, void *arg3) {
    s32 i;

    for (i = 0; i < arg2; i++) {
        arg1[i].sfxidx = -1;
        arg1[i].sndidx = -1;
    }
    for (i = 0; i < arg2; i++) {
        PlayerSfxInit(arg0, arg1 + i, arg3);
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8008A678.c ===== */
#pragma push
#pragma exceptions on
s32 *AtreeFindMbidxNode(void *, s32);
s32 AudioFindSound(char *, s32, s32);
s32 InitCustomEffect(void *, char *, s32, s32);
s32 MBOX_FindTexture_Sub(char *, s32, s32, s32, s32);
s32 MBOX_ReallyFindObject(char *, s32, s32, s32);
#pragma optimize_for_size on
void PlayerSfxInit(PlayerSfxView *ctx, PlyrSfx *e, void *arg) {
    s32 *node;
    s32 id;
    s32 t;

    if (e->sfxidx == -1) {
        if (e->flags & 0x0F000100) {
            t = player_model_slots[ctx->index].arena;
            e->sfxidx = MBOX_FindTexture_Sub(e->fxdesc, 0, t, t, 0);
            t = player_model_slots[ctx->index].sfx_arena;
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
                id = MBOX_ReallyFindObject(tbuf, ctx->model, ctx->model, 1);
                node = AtreeFindMbidxNode(ctx->atree, id);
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
#pragma pop

/* ===== auto/text_8008A82C.c ===== */
#pragma push

#pragma inline_depth(0)
#pragma optimize_for_size on
void ClearAllPlyrData(void) {
    s32 i;

    for (i = 0; i < 4; i++) {
        if (gPlyrData[i] != NULL) {
            PlayerSfxClearData(PSFX_HDR(i)->sfx, PSFX_HDR(i)->numsfx);
            PSFX_HDR(i)->initflag = 0;
        }
    }
}
#pragma inline_depth(smart)
#pragma pop

/* ===== auto/text_8008A898.c ===== */
#pragma push
#pragma exceptions on

#pragma push
#pragma optimize_for_size on
static inline void ClearItems(u8 *p, s32 n) {
    s32 i;

    for (i = 0; i < n; i++, p += 0x50) {
        if (!(*(u32 *)p & 0x0F000100) && *(s32 *)(p + 8) >= 0) {
            ClearCustomEffect(*(s32 *)(p + 8));
            *(s32 *)(p + 8) = -1;
        }
    }
}

void ClearPlyrData(s32 idx) {
    PlyrData **pp = (PlyrData **)&gPlyrData[idx];

    ClearItems((u8 *)(*pp)->sfx, (*pp)->numsfx);
    (*pp)->initflag = 0;
}
#pragma pop
#pragma pop

/* ===== auto/text_8008A928.c ===== */
#pragma push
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


typedef struct PlayerWork {
    u8 pad0[0xE8];
    s32 state;
    u8 padEC[0x335C - 0xEC];
} PlayerWork;

typedef struct ChunkTable {
    void *base; s32 count; void *entries;
} ChunkTable;

extern PlayerWork gPlayers[];
extern u64 gControllerButtons;

void *memcpy(void *dst, const void *src, unsigned long n);
s32 LoadGauntWorldDone(s32, s32);
u8 MBSetupWad(ChunkTable *, void *);
void *MBGetFromWad(ChunkTable *, u32, s32 *);

#define HDRP(p) ((PlyrData *) gPlyrData[p])
static inline void initEmitters(s32 player) {
    PlyrData *hdr = (PlyrData *) gPlyrData[player];

    PlayerSfxInitData((PlayerSfxView *) &gPlayers[player], (PlyrSfx *) hdr->sfx, *(s16 *) hdr, (void *) player_model_slots[player].sfx_buf);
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

#pragma push
#pragma optimize_for_size on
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
#pragma pop
#pragma pop
/* ===== auto/text_8008BAF0.c ===== */
#pragma push
#pragma optimize_for_size on

#pragma exceptions on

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
#pragma pop

/* ===== data ===== */
