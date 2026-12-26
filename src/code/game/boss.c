/* code/game/boss.c: 0x8001A960-0x8001BC88
 * Built with -inline auto,deferred (functions emitted in reverse source order).
 * SkorneSpewItems is a plain static defined after BossSpewCoins: its standalone copy
 * is generated first (pooling 2.0f/0.25f/0.5 first) and stripped by the linker. */
#include "common.h"
#include "code/game/boss.h"
#include "code/game/enemy.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/mb_blit.h"
#include "code/game/sounds.h"
#include "code/game/glue.h"
#include "code/game/worldcol.h"
#include "code/game/tower.h"
#include "code/game/camera.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#ifndef offsetof
#define offsetof(type, memb) ((u32) & ((type*)0)->memb)
#endif
#include "code/game/critter.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/player.h"
#include "code/game/auxscreen.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "game/libc.h"
#include "game/vec3f.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif


/* Xbox struct ITEMSPEW {item; vel[3]} */
typedef struct ITEMSPEW {
    Item *item;
    f32 vel[3];
} ITEMSPEW;


typedef struct CoinIconInfo {
    char name[0x10];
    s32 value;
    s32 properties;
    f32 duration;
} CoinIconInfo;


/* .data */
static s32 spew_tab[14][3] = {
    { 0, 0, 0 }, { 2, 1, 1 }, { 0, 5, 0 }, { 2, 1, 2 }, { 2, 0, 2 }, { 0, 0, 0 }, { 0, 0, 4 },
    { 4, 1, 0 }, { 0, 0, 0 }, { 0, 3, 2 }, { 0, 0, 3 }, { 0, 4, 1 }, { 0, 0, 0 }, { 0, 0, 0 },
};
static CoinIconInfo boss1_items[4] = {
    { "BGNTR_IC", 0, 0x4000, 240.0f },
    { "BMASK_IC", 0, 0x2000, 240.0f },
    { "BHORN_IC", 0, 0x1000, 240.0f },
    { "BGNTL_IC", 0, 0x8000, 240.0f },
};


/* .bss (HealthMeter*: Xbox BOSS.OBJ names; Xbox spacing gives the same shapes) */
static void *HealthMeterBG[3][2];
static void *HealthMeterFG[3][2];
static s32 HealthMeterNPieces[3];
static f32 HealthMeterValue[3];
static f32 HealthMeterMaxValue[3];
static s32 HealthMeterXL[3];
static s32 HealthMeterXR[3];
#ifdef PLATFORM_PC
#define MAX_SPEW 128        /* eight heroes' coins are 40 a time (up to 5 each) */
static ITEMSPEW SpewItems[MAX_SPEW];
#else
static ITEMSPEW SpewItems[32];
#define MAX_SPEW 0x20
#endif
f32 BossStartPos[3];

/* .sbss */
s32 gBoss3A4;
Critter *BossCritInst;
s32 BossType;
s32 BossIndex;
s32 BossKeySfx;
s32 NumSpewItems;
s32 HealthMeterNextX;
s32 HealthMeterX;
s32 HealthMeterNum;
s32 BossIsDying;
s32 BossIsDead;
s32 BossActive;

/* .sdata (Xbox BOSS.OBJ names) */
s32 HealthMeterY = 8;
f32 genang[2] = {0.7853982f, -0.7853982f};



void BossInit(void) {
    s32 i;
    s32 j;

    BossActive = 0;
    BossCritInst = 0;
    BossIsDead = 0;
    BossIsDying = 0;
    BossKeySfx = -1;
    NumSpewItems = 0;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            HealthMeterBG[i][j] = 0;
            HealthMeterFG[i][j] = 0;
        }
    }
}


void AddBoss(f32 (*mat)[4]) {
    BossCritInst = 0;
    BossStartPos[0] = mat[3][0];
    BossStartPos[1] = mat[3][1];
    BossStartPos[2] = mat[3][2];
    if (CritterTypeLoaded(4, 0) != 0) {
        BossCritInst = CritterNewInst(4, 0, mat);
    }
}

static inline f32 DirYaw(f32 *dir) {
    f32 z = dir[2];
    return atan2(dir[0], z);
}

void BossGenerateEnemy(f32 (*mat)[4]) {
    s32 i;
    f32 tpos[3];
    f32 tdir[3];
    Enemy *e;

#ifdef PLATFORM_PC
    if (net_follows()) {
        return;   /* online the host's enemies come by themselves */
    }
#endif
    switch (BossType) {
    case 0x2C:
        for (i = 0; i < 2; i++) {
            YawVec3(mat[2], tdir, genang[i]);
            tpos[0] = 3.0 * tdir[0] + mat[3][0];
            tpos[1] = 3.0 * tdir[1] + mat[3][1];
            tpos[2] = 3.0 * tdir[2] + mat[3][2];
            e = &enemies[generate_enemy(tpos, 0x1B, 3, tdir, -1, 0, 1, 1.0f)];
            e->ang = DirYaw(tdir);
            e->angbak = e->ang;
            e->pyr[0] = 0.0f;
            e->pyr[1] = e->ang;
            e->pyr[2] = 0.0f;
            e->birth_pos[0] = mat[3][0];
            e->birth_pos[1] = mat[3][1];
            e->birth_pos[2] = mat[3][2];
        }
        break;
    }
}

void BossDying(void) {
    BossIsDying = 1;
}

void BossDeath(void) {
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    Vec3f tpos;
    s32 unused[10];

    StartGoodWizard();
    BossIsDead = 1;
#ifdef PLATFORM_PC
    if (!net_follows())   /* online the host gives it to everybody who is there */
#endif
    for (i = 0; i < MAX_PLAYERS; i++) {
        s32 state = players[i].state;
        if (state == 1 || state == 8) {
            PlayerGiveShard(i, GetWorldOrder(CurWorld));
        }
    }
    tpos.x = BossCritInst->initpos[0];
    tpos.y = BossCritInst->initpos[1];
    tpos.z = BossCritInst->initpos[2];
    tpos.x = BossCritInst->hdr->keydest[0] + tpos.x;
    tpos.y = BossCritInst->hdr->keydest[1] + tpos.y;
    tpos.z = BossCritInst->hdr->keydest[2] + tpos.z;
    if (BossType < 42) {
        a = InitCustomEffect(item_anim2, "BOSSKEY", 0, 0);
        b = InitCustomEffect(item_anim2, "BOSSKEY2", 0, 0);
        BossKeySfx = StartFXSub(a, (f32 *)&tpos, 0x80000040, 0x880, 0.0f);
        SfxSetMorph(BossKeySfx, b, 0, 30.0f);
        AudioBossKey((f32 *)&tpos);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (HealthMeterBG[i][j] != NULL) {
                MBBlitSetHide(HealthMeterBG[i][j], 1);
            }
            if (HealthMeterFG[i][j] != NULL) {
                MBBlitSetHide(HealthMeterFG[i][j], 1);
            }
        }
    }
}

void BossActivate(Critter *critter, s32 aud) {
    BossActive = 1;
    if (BossCamMode == 0) {
        BossCamMode = 1;
        add_target(critter->mtx);
    }
    if (aud != 0) {
        attn_area = 1;
        attn_change_now = 1;
    }
}

void HealthMeterInit(void) {
    HealthMeterNum = 0;
    HealthMeterX = 0;
    HealthMeterNextX = 0;
}

s32 HealthMeterStart(char *desc, s32 npieces, s32 width, s32 xl, s32 xr, s32 bg, f32 maxhealth) {
    char tbuf[0x20];
    s32 idx;
    s32 i;

    idx = HealthMeterNum;
    if (HealthMeterNum >= 3) {
        Errorf("Too many health meters: %d", HealthMeterNum);
        return -1;
    }
    HealthMeterNum++;
    if (bg != 0) {
        HealthMeterX = HealthMeterNextX;
        HealthMeterNextX += width;
        for (i = 0; i < npieces; i++) {
            sprintf(tbuf, "%s%sMETER_BG%d", desc, *desc ? "_" : "", i + 1);
            HealthMeterBG[idx][i] = (void *)MBOX_NewBlit(tbuf, HealthMeterX + i * 0x100, HealthMeterY);
            MBBlitSetAlpha(HealthMeterBG[idx][i], 0x70);
        }
    }
    for (i = 0; i < npieces; i++) {
        sprintf(tbuf, "%s%sMETER_FG%d", desc, *desc ? "_" : "", i + 1);
        HealthMeterFG[idx][i] = (void *)MBOX_NewBlit(tbuf, HealthMeterX + i * 0x100, HealthMeterY);
        MBBlitSetAlpha(HealthMeterFG[idx][i], 0x70);
    }
    HealthMeterNPieces[idx] = npieces;
    HealthMeterMaxValue[idx] = maxhealth;
    HealthMeterValue[idx] = maxhealth;
    HealthMeterXL[idx] = xl;
    HealthMeterXR[idx] = xr;
    return idx;
}
void HealthMeterUpdate(s32 idx, f32 health) {
    s32 j;
    s32 bordl;
    s32 bordr;
    s32 widthl;
    s32 widthr;
    f32 f;
    f32 v;

    if (health < 0.0f) {
        health = 0.0f;
    }
    if (HealthMeterValue[idx] > health) {
        v = HealthMeterValue[idx] - (f32)(VB_SMOOTH(vb_elapsed) * 3);
        HealthMeterValue[idx] = v;
        if (v < health) {
            HealthMeterValue[idx] = health;
        }
    } else if (HealthMeterValue[idx] < health) {
        v = HealthMeterValue[idx] + (f32)(VB_SMOOTH(vb_elapsed) * 3);
        HealthMeterValue[idx] = v;
        if (v > health) {
            HealthMeterValue[idx] = health;
        }
    }
    bordl = HealthMeterXL[idx];
    bordr = HealthMeterXR[idx];
    if (HealthMeterNPieces[idx] == 2) {
        if (HealthMeterFG[idx][0] == NULL || HealthMeterFG[idx][1] == NULL) {
            return;
        }
        f = 2.0 * (HealthMeterValue[idx] / HealthMeterMaxValue[idx]);
        widthl = (f >= 1.0) ? -1.0f : f * (f32)(0x100 - bordl) + (f32)bordl;
        f -= 1.0;
        widthr = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - bordr);
        MBBlitSetSize(HealthMeterFG[idx][0], widthl, 0);
        if (widthl < 0) {
            MBBlitSetCrop(HealthMeterFG[idx][0], -1.0f, 1.0f, -1.0f, -1.0f);
        } else {
            MBBlitSetCrop(HealthMeterFG[idx][0], -1.0f, 0.00390625 * (f32)widthl, -1.0f, -1.0f);
        }
        MBBlitSetSize(HealthMeterFG[idx][1], widthr, 0);
        MBBlitSetCrop(HealthMeterFG[idx][1], -1.0f, 0.00390625 * widthr, -1.0f, -1.0f);
    } else {
        if (HealthMeterFG[idx][0] == NULL) {
            return;
        }
        f = HealthMeterValue[idx] / HealthMeterMaxValue[idx];
        widthl = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - (bordl + bordr));
        MBBlitSetSize(HealthMeterFG[idx][0], widthl, 0);
        MBBlitSetCrop(HealthMeterFG[idx][0], -1.0f, 0.00390625 * widthl, -1.0f, -1.0f);
    }
    for (j = 0; j < HealthMeterNPieces[idx]; j++) {
        if (HealthMeterBG[idx][j] != NULL) {
            if (BossCritInst->freezetime > 0) {
                MBBlitSetColor(HealthMeterBG[idx][j], 0xFF8080FF);
            } else {
                MBBlitSetColor(HealthMeterBG[idx][j], -1);
            }
        }
    }
}


s32 StartSpewItem(s32 type, s32 subtype, char *desc, s32 value, s32 prop, f32 *pos, f32 *vel, f32 time) {
    f32 mat[4][4];

    if (NumSpewItems >= MAX_SPEW) {
        return -1;
    }
    CopyMat4(unitmat, (f32 *)mat);
    mat[3][0] = pos[0];
    mat[3][1] = pos[1];
    mat[3][2] = pos[2];
    SpewItems[NumSpewItems].item = AddItem(type, subtype, desc, mat);
    if (SpewItems[NumSpewItems].item == 0) {
        return -1;
    }
    SpewItems[NumSpewItems].vel[0] = vel[0];
    SpewItems[NumSpewItems].vel[1] = vel[1];
    SpewItems[NumSpewItems].vel[2] = vel[2];
    if (type == 1) {
        SpewItems[NumSpewItems].item->data.powerup.value = value;
        SpewItems[NumSpewItems].item->data.powerup.properties = prop;
        SpewItems[NumSpewItems].item->data.powerup.duration = time;
        SpewItems[NumSpewItems].item->data.powerup.nograb = 0x78;
    }
#ifdef PLATFORM_PC
    net_item_thrown(SpewItems[NumSpewItems].item, vel);
#endif
    NumSpewItems++;
    return NumSpewItems - 1;
}

#ifdef PLATFORM_PC
/* online: the host's boss threw it */
void pc_item_thrown(Item *item, f32 *vel) {
    if (NumSpewItems < MAX_SPEW) {
        SpewItems[NumSpewItems].item = item;
        SpewItems[NumSpewItems].vel[0] = vel[0];
        SpewItems[NumSpewItems].vel[1] = vel[1];
        SpewItems[NumSpewItems].vel[2] = vel[2];
        NumSpewItems++;
    }
}
#endif

static inline void damp(f32 *v, f32 fr) {
    if (*v > fr) {
        *v -= fr * *v;
    } else if (*v < -fr) {
        *v -= fr * *v;
    } else {
        *v = 0.0f;
    }
}

void ProcessSpewItems(void) {
    Item *obj;
    s32 i;
    f32 fr;
    f32 y;
    f32 floory;
    f32 diff;

    for (i = 0; i < NumSpewItems; i++) {
        obj = (Item *)((char *)SpewItems[i].item);
        if (obj == NULL) continue;
        if (obj->active & 0x100) {
            SpewItems[i].item = NULL;
            continue;
        }
        obj->objgrp.worldmat[3][0] += SPF * SpewItems[i].vel[0];
        obj->objgrp.worldmat[3][1] += SPF * SpewItems[i].vel[1];
        obj->objgrp.worldmat[3][2] += SPF * SpewItems[i].vel[2];
        fr = 0.5 * SPF;
        y = obj->objgrp.worldmat[3][1];
        diff = 10.0f;
        if (SpewItems[i].vel[1] <= 0.0f) {
            floory = 1.0 + FloorPos(obj->objgrp.worldmat[3], 0, WldBtm, 1.0f);
            diff = y - floory;
            if (diff < 0.1) {
                SpewItems[i].vel[1] = 0.4 * -SpewItems[i].vel[1];
                if (SpewItems[i].vel[1] < 0.1) {
                    SpewItems[i].vel[1] = 0.0f;
                }
                obj->objgrp.worldmat[3][1] = floory;
                fr = 4.0 * SPF;
            }
        }
        if (diff >= 0.1) {
            SpewItems[i].vel[1] -= 32.0f * SPF;
        }
        damp(&SpewItems[i].vel[0], fr);
        damp(&SpewItems[i].vel[2], fr);
        UpdateObjWorldMat((OBJGRP*)((char *)SpewItems[i].item + offsetof(Item, objgrp)));
    }
}

static inline s32 StartSpewItemCopy(s32 type, s32 subtype, char *desc, s32 value, s32 prop, f32 *pos, f32 *vel, f32 time) {
    f32 mat[4][4];

    if (NumSpewItems >= MAX_SPEW) {
        return -1;
    }
    CopyMat4(unitmat, (f32 *)mat);
    mat[3][0] = pos[0];
    mat[3][1] = pos[1];
    mat[3][2] = pos[2];
    SpewItems[NumSpewItems].item = AddItem(type, subtype, desc, mat);
    if (SpewItems[NumSpewItems].item == NULL) {
        return -1;
    }
    SpewItems[NumSpewItems].vel[0] = vel[0];
    SpewItems[NumSpewItems].vel[1] = vel[1];
    SpewItems[NumSpewItems].vel[2] = vel[2];
    if (type == 1) {
        SpewItems[NumSpewItems].item->data.powerup.value = value;
        SpewItems[NumSpewItems].item->data.powerup.properties = prop;
        SpewItems[NumSpewItems].item->data.powerup.duration = time;
        SpewItems[NumSpewItems].item->data.powerup.nograb = 0x78;
    }
#ifdef PLATFORM_PC
    net_item_thrown(SpewItems[NumSpewItems].item, vel);
#endif
    NumSpewItems++;
    return NumSpewItems - 1;
}

static void SkorneSpewItems(f32 *pos, f32 *vel, f32 yawrange);

void BossSpewCoins(f32 *pos, f32 *vel, f32 yawrange) {
    s32 snd;
    f32 tvel[4];
    s32 m;
    s32 q;
    s32 j;
    s32 n;
    s32 i;
    s32 k;

    snd = StartFXSub(0, pos, 0x22, 0, 5.0f);
    SfxSetDamage(snd, 0, 0, 1000.0f, 1000.0f, 0.0f);
    if (BossType == 0x2A) {
        SkorneSpewItems(pos, vel, yawrange);
    } else if (NumActivePlayers != 0) {
        n = NumActivePlayers * spew_tab[CurWorld][0];
        if (n != 0) {
            f32 dyaw;
            f32 yaw;
            dyaw = 2.0f * yawrange / n;
            yaw = -yawrange + 0.5 * dyaw;
            for (i = 0; i < n; i++) {
                tvel[0] = vel[0] * (0.85 + Random(0.1f));
                tvel[1] = vel[1] * (0.85 + Random(0.1f));
                tvel[2] = vel[2] * (0.85 + Random(0.1f));
                YawVec3(vel, tvel, yaw);
                StartSpewItemCopy(1, 1, "COIN_BRONZE", 500, 0, pos, tvel, 0.0f);
                yaw += dyaw;
            }
        }
        m = NumActivePlayers * spew_tab[CurWorld][1];
        if (m != 0) {
            f32 dyaw;
            f32 yaw;
            dyaw = 2.0f * yawrange / m;
            yaw = -yawrange + 0.5 * dyaw;
            for (k = 0; k < m; k++) {
                tvel[0] = vel[0] * (0.8 + Random(0.1f));
                tvel[1] = vel[1] * (0.8 + Random(0.1f));
                tvel[2] = vel[2] * (0.8 + Random(0.1f));
                YawVec3(vel, tvel, yaw);
                StartSpewItemCopy(1, 1, "COIN_SILVER", 1000, 0, pos, tvel, 0.0f);
                yaw += dyaw;
            }
        }
        q = NumActivePlayers * spew_tab[CurWorld][2];
        if (q != 0) {
            f32 dyaw;
            f32 yaw;
            dyaw = 2.0f * yawrange / q;
            yaw = -yawrange + 0.5 * dyaw;
            for (j = 0; j < q; j++) {
                tvel[0] = vel[0] * (0.75 + Random(0.1f));
                tvel[1] = vel[1] * (0.75 + Random(0.1f));
                tvel[2] = vel[2] * (0.75 + Random(0.1f));
                YawVec3(tvel, tvel, yaw);
                StartSpewItemCopy(1, 1, "COIN_GOLD", 5000, 0, pos, tvel, 0.0f);
                yaw += dyaw;
            }
        }
    }
}

static void SkorneSpewItems(f32 *pos, f32 *vel, f32 yawrange) {
    f32 tvel[3];
    f32 dyaw;
    f32 yaw;
    s32 i;

#ifdef PLATFORM_PC
    {   /* four pieces, as ever, or one for each hero */
        s32 n = NumActivePlayers > 4 ? NumActivePlayers : 4;
        dyaw = 2.0f * yawrange / n;
        yaw = -yawrange + 0.5 * dyaw;
        for (i = 0; i < n; i++) {
            CoinIconInfo *b = &boss1_items[i % 4];
            YawVec3(vel, tvel, yaw);
            StartSpewItem(1, 9, b->name, b->value, b->properties, pos, tvel, b->duration);
            yaw += dyaw;
        }
        return;
    }
#endif
    dyaw = 2.0f * yawrange / 4.0f;
    yaw = -yawrange + 0.5 * dyaw;
    for (i = 0; i < 4; i++) {
        YawVec3(vel, tvel, yaw);
        StartSpewItem(1, 9, boss1_items[i].name, boss1_items[i].value, boss1_items[i].properties, pos, tvel, boss1_items[i].duration);
        yaw += dyaw;
    }
}

