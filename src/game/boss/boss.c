/* game/boss/boss.c: 0x8001A960-0x8001BC88
 * Built with -inline auto,deferred (functions emitted in reverse source order).
 * SpewIcons is a plain static defined after BossSpewCoins: its standalone copy
 * is generated first (pooling 2.0f/0.25f/0.5 first) and stripped by the linker. */
#include "common.h"
#include "game/boss/boss.h"
#include "game/enemy/enemy.h"
#include "game/ps2/ml_error.h"
#include "game/ps2/ml_fmath.h"
#include "game/mb/mb_blit.h"
#include "game/sound/sounds.h"
#include "game/world/glue.h"
#include "game/world/worldcol.h"
#include "game/world/tower.h"
#include "game/world/camera.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/enemy/critter.h"
#include "game/sfx/sfx.h"
#include "game/game/clock.h"
#include "game/game/player.h"
#include "game/ui/auxscreen.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"


typedef struct ItemSpew {
    Item *item;
    f32 vx;
    f32 vy;
    f32 vz;
} ItemSpew;

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

typedef struct CoinIconInfo {
    char name[0x10];
    s32 value;
    s32 properties;
    f32 duration;
} CoinIconInfo;


/* .data */
static s32 sCoinCounts[14][3] = {
    { 0, 0, 0 }, { 2, 1, 1 }, { 0, 5, 0 }, { 2, 1, 2 }, { 2, 0, 2 }, { 0, 0, 0 }, { 0, 0, 4 },
    { 4, 1, 0 }, { 0, 0, 0 }, { 0, 3, 2 }, { 0, 0, 3 }, { 0, 4, 1 }, { 0, 0, 0 }, { 0, 0, 0 },
};
static CoinIconInfo sCoinIcons[4] = {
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
static ItemSpew sSpewItems[32];
f32 gBossPos[3];

/* .sbss */
s32 gBoss3A4;
Critter *gBossObj;
s32 gBossType;
s32 gBoss398;
s32 gBossKeyBlit;
s32 gNumSpewItems;
s32 HealthMeterNextX;
s32 HealthMeterX;
s32 HealthMeterNum;
s32 gBossDying;
s32 gBossDead;
s32 gBossActive;

/* .sdata (Xbox BOSS.OBJ names) */
s32 HealthMeterY = 8;
f32 genang[2] = {0.7853982f, -0.7853982f};

extern f32 atan2(f32, f32);
s32 StartSpewItem(s32 a, s32 b, char *name, s32 d, s32 e, f32 *p, f32 *q, f32 f);


void BossInit(void) {
    s32 i;
    s32 j;

    gBossActive = 0;
    gBossObj = 0;
    gBossDead = 0;
    gBossDying = 0;
    gBossKeyBlit = -1;
    gNumSpewItems = 0;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            HealthMeterBG[i][j] = 0;
            HealthMeterFG[i][j] = 0;
        }
    }
}


void AddBoss(f32 (*mat)[4]) {
    gBossObj = 0;
    gBossPos[0] = mat[3][0];
    gBossPos[1] = mat[3][1];
    gBossPos[2] = mat[3][2];
    if (CritterTypeLoaded(4, 0) != 0) {
        gBossObj = CritterNewInst(4, 0, mat);
    }
}

static inline f32 DirYaw(f32 *dir) {
    f32 z = dir[2];
    return atan2(dir[0], z);
}

void BossGenerateEnemy(f32 (*mat)[4]) {
    s32 i;
    f32 pos[3];
    f32 dir[3];
    Enemy *e;

    switch (gBossType) {
    case 0x2C:
        for (i = 0; i < 2; i++) {
            YawVec3(mat[2], dir, genang[i]);
            pos[0] = 3.0 * dir[0] + mat[3][0];
            pos[1] = 3.0 * dir[1] + mat[3][1];
            pos[2] = 3.0 * dir[2] + mat[3][2];
            e = &gEnemies[generate_enemy(pos, 0x1B, 3, dir, -1, 0, 1, 1.0f)];
            e->ang = DirYaw(dir);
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
    gBossDying = 1;
}

void BossDeath(void) {
    s32 i;
    s32 j;
    s32 a;
    s32 b;
    Vec3f pos;
    s32 unused[10];

    StartGoodWizard();
    gBossDead = 1;
    for (i = 0; i < 4; i++) {
        s32 state = gPlayers[i].state;
        if (state == 1 || state == 8) {
            PlayerGiveRune(i, GetWorldOrder(gCurWorldIdx));
        }
    }
    pos.x = gBossObj->initpos[0];
    pos.y = gBossObj->initpos[1];
    pos.z = gBossObj->initpos[2];
    pos.x = gBossObj->hdr->keydest[0] + pos.x;
    pos.y = gBossObj->hdr->keydest[1] + pos.y;
    pos.z = gBossObj->hdr->keydest[2] + pos.z;
    if (gBossType < 42) {
        a = InitCustomEffect(sItemFile1Buf, "BOSSKEY", 0, 0);
        b = InitCustomEffect(sItemFile1Buf, "BOSSKEY2", 0, 0);
        gBossKeyBlit = StartFXSub(a, (f32 *)&pos, 0x80000040, 0x880, 0.0f);
        SfxSetMorph(gBossKeyBlit, b, 0, 30.0f);
        AudioBossKey((f32 *)&pos);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (HealthMeterBG[i][j] != NULL) {
                mbBlitInit3414(HealthMeterBG[i][j], 1);
            }
            if (HealthMeterFG[i][j] != NULL) {
                mbBlitInit3414(HealthMeterFG[i][j], 1);
            }
        }
    }
}

void BossActivate(Critter *c, s32 startMusic) {
    gBossActive = 1;
    if (boss_target_added == 0) {
        boss_target_added = 1;
        add_target(c->mtx);
    }
    if (startMusic != 0) {
        sMusicSubIndex = 1;
        sMusicSubState = 1;
    }
}

void HealthMeterInit(void) {
    HealthMeterNum = 0;
    HealthMeterX = 0;
    HealthMeterNextX = 0;
}

s32 HealthMeterStart(char *name, s32 n, s32 size, s32 bordl, s32 bordr, s32 flag, f32 f) {
    char buf[0x20];
    s32 idx;
    s32 i;

    idx = HealthMeterNum;
    if (HealthMeterNum >= 3) {
        ErrorPrintf("Too many health meters: %d", HealthMeterNum);
        return -1;
    }
    HealthMeterNum++;
    if (flag != 0) {
        HealthMeterX = HealthMeterNextX;
        HealthMeterNextX += size;
        for (i = 0; i < n; i++) {
            sprintf(buf, "%s%sMETER_BG%d", name, *name ? "_" : "", i + 1);
            HealthMeterBG[idx][i] = (void *)MBNewBlit(buf, HealthMeterX + i * 0x100, HealthMeterY);
            MBBlitSetAlpha((MBBlit *)HealthMeterBG[idx][i], 0x70);
        }
    }
    for (i = 0; i < n; i++) {
        sprintf(buf, "%s%sMETER_FG%d", name, *name ? "_" : "", i + 1);
        HealthMeterFG[idx][i] = (void *)MBNewBlit(buf, HealthMeterX + i * 0x100, HealthMeterY);
        MBBlitSetAlpha((MBBlit *)HealthMeterFG[idx][i], 0x70);
    }
    HealthMeterNPieces[idx] = n;
    HealthMeterMaxValue[idx] = f;
    HealthMeterValue[idx] = f;
    HealthMeterXL[idx] = bordl;
    HealthMeterXR[idx] = bordr;
    return idx;
}
void HealthMeterUpdate(s32 i, f32 target) {
    s32 j;
    s32 a;
    s32 b;
    s32 x;
    s32 y;
    f32 f;
    f32 v;

    if (target < 0.0f) {
        target = 0.0f;
    }
    if (HealthMeterValue[i] > target) {
        v = HealthMeterValue[i] - (f32)(gFrameTicks * 3);
        HealthMeterValue[i] = v;
        if (v < target) {
            HealthMeterValue[i] = target;
        }
    } else if (HealthMeterValue[i] < target) {
        v = HealthMeterValue[i] + (f32)(gFrameTicks * 3);
        HealthMeterValue[i] = v;
        if (v > target) {
            HealthMeterValue[i] = target;
        }
    }
    a = HealthMeterXL[i];
    b = HealthMeterXR[i];
    if (HealthMeterNPieces[i] == 2) {
        if (HealthMeterFG[i][0] == NULL || HealthMeterFG[i][1] == NULL) {
            return;
        }
        f = 2.0 * (HealthMeterValue[i] / HealthMeterMaxValue[i]);
        x = (f >= 1.0) ? -1.0f : f * (f32)(0x100 - a) + (f32)a;
        f -= 1.0;
        y = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - b);
        mbBlitProject(HealthMeterFG[i][0], x, 0);
        if (x < 0) {
            mbBlitSetupVerts(HealthMeterFG[i][0], -1.0f, 1.0f, -1.0f, -1.0f);
        } else {
            mbBlitSetupVerts(HealthMeterFG[i][0], -1.0f, 0.00390625 * (f32)x, -1.0f, -1.0f);
        }
        mbBlitProject(HealthMeterFG[i][1], y, 0);
        mbBlitSetupVerts(HealthMeterFG[i][1], -1.0f, 0.00390625 * y, -1.0f, -1.0f);
    } else {
        if (HealthMeterFG[i][0] == NULL) {
            return;
        }
        f = HealthMeterValue[i] / HealthMeterMaxValue[i];
        x = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - (a + b));
        mbBlitProject(HealthMeterFG[i][0], x, 0);
        mbBlitSetupVerts(HealthMeterFG[i][0], -1.0f, 0.00390625 * x, -1.0f, -1.0f);
    }
    for (j = 0; j < HealthMeterNPieces[i]; j++) {
        if (HealthMeterBG[i][j] != NULL) {
            if (gBossObj->freezetime > 0) {
                MBBlitSetColor(HealthMeterBG[i][j], 0xFF8080FF);
            } else {
                MBBlitSetColor(HealthMeterBG[i][j], -1);
            }
        }
    }
}


s32 StartSpewItem(s32 a, s32 b, char *name, s32 d, s32 e, f32 *p, f32 *q, f32 f) {
    f32 mtx[4][4];

    if (gNumSpewItems >= 0x20) {
        return -1;
    }
    CopyMat4(gIdentityMatrix, (f32 *)mtx);
    mtx[3][0] = p[0];
    mtx[3][1] = p[1];
    mtx[3][2] = p[2];
    sSpewItems[gNumSpewItems].item = PlaceItem(a, b, name, mtx);
    if (sSpewItems[gNumSpewItems].item == 0) {
        return -1;
    }
    sSpewItems[gNumSpewItems].vx = q[0];
    sSpewItems[gNumSpewItems].vy = q[1];
    sSpewItems[gNumSpewItems].vz = q[2];
    if (a == 1) {
        sSpewItems[gNumSpewItems].item->data.powerup.value = d;
        sSpewItems[gNumSpewItems].item->data.powerup.properties = e;
        sSpewItems[gNumSpewItems].item->data.powerup.duration = f;
        sSpewItems[gNumSpewItems].item->data.powerup.nograb = 0x78;
    }
    gNumSpewItems++;
    return gNumSpewItems - 1;
}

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
    f32 ground;
    f32 diff;

    for (i = 0; i < gNumSpewItems; i++) {
        obj = (Item *)((char *)sSpewItems[i].item);
        if (obj == NULL) continue;
        if (obj->active & 0x100) {
            sSpewItems[i].item = NULL;
            continue;
        }
        obj->objgrp.worldmat[3][0] += gClockFrameStep * sSpewItems[i].vx;
        obj->objgrp.worldmat[3][1] += gClockFrameStep * sSpewItems[i].vy;
        obj->objgrp.worldmat[3][2] += gClockFrameStep * sSpewItems[i].vz;
        fr = 0.5 * gClockFrameStep;
        y = obj->objgrp.worldmat[3][1];
        diff = 10.0f;
        if (sSpewItems[i].vy <= 0.0f) {
            ground = 1.0 + FloorPos(obj->objgrp.worldmat[3], 0, gWorldFloorMinY, 1.0f);
            diff = y - ground;
            if (diff < 0.1) {
                sSpewItems[i].vy = 0.4 * -sSpewItems[i].vy;
                if (sSpewItems[i].vy < 0.1) {
                    sSpewItems[i].vy = 0.0f;
                }
                obj->objgrp.worldmat[3][1] = ground;
                fr = 4.0 * gClockFrameStep;
            }
        }
        if (diff >= 0.1) {
            sSpewItems[i].vy -= 32.0f * gClockFrameStep;
        }
        damp(&sSpewItems[i].vx, fr);
        damp(&sSpewItems[i].vz, fr);
        UpdateObjWorldMat((OBJGRP*)((char *)sSpewItems[i].item + 4));
    }
}

static inline s32 AddCoin2(s32 a, s32 b, char *name, s32 value, s32 e, f32 *p, f32 *vel, f32 f) {
    f32 mtx[4][4];

    if (gNumSpewItems >= 0x20) {
        return -1;
    }
    CopyMat4(gIdentityMatrix, (f32 *)mtx);
    mtx[3][0] = p[0];
    mtx[3][1] = p[1];
    mtx[3][2] = p[2];
    sSpewItems[gNumSpewItems].item = PlaceItem(a, b, name, mtx);
    if (sSpewItems[gNumSpewItems].item == NULL) {
        return -1;
    }
    sSpewItems[gNumSpewItems].vx = vel[0];
    sSpewItems[gNumSpewItems].vy = vel[1];
    sSpewItems[gNumSpewItems].vz = vel[2];
    if (a == 1) {
        sSpewItems[gNumSpewItems].item->data.powerup.value = value;
        sSpewItems[gNumSpewItems].item->data.powerup.properties = e;
        sSpewItems[gNumSpewItems].item->data.powerup.duration = f;
        sSpewItems[gNumSpewItems].item->data.powerup.nograb = 0x78;
    }
    gNumSpewItems++;
    return gNumSpewItems - 1;
}

static void SpewIcons(f32 *p, f32 *pos, f32 t);

void BossSpewCoins(f32 *p, f32 *pos, f32 t) {
    s32 snd;
    f32 v[4];
    s32 m;
    s32 q;
    s32 j;
    s32 n;
    s32 i;
    s32 k;

    snd = StartFXSub(0, p, 0x22, 0, 5.0f);
    SfxSetDamage(snd, 0, 0, 1000.0f, 1000.0f, 0.0f);
    if (gBossType == 0x2A) {
        SpewIcons(p, pos, t);
    } else if (num_joined_players != 0) {
        n = num_joined_players * sCoinCounts[gCurWorldIdx][0];
        if (n != 0) {
            f32 step;
            f32 ang;
            step = 2.0f * t / n;
            ang = -t + 0.5 * step;
            for (i = 0; i < n; i++) {
                v[0] = pos[0] * (0.85 + Random(0.1f));
                v[1] = pos[1] * (0.85 + Random(0.1f));
                v[2] = pos[2] * (0.85 + Random(0.1f));
                YawVec3(pos, v, ang);
                AddCoin2(1, 1, "COIN_BRONZE", 500, 0, p, v, 0.0f);
                ang += step;
            }
        }
        m = num_joined_players * sCoinCounts[gCurWorldIdx][1];
        if (m != 0) {
            f32 step;
            f32 ang;
            step = 2.0f * t / m;
            ang = -t + 0.5 * step;
            for (k = 0; k < m; k++) {
                v[0] = pos[0] * (0.8 + Random(0.1f));
                v[1] = pos[1] * (0.8 + Random(0.1f));
                v[2] = pos[2] * (0.8 + Random(0.1f));
                YawVec3(pos, v, ang);
                AddCoin2(1, 1, "COIN_SILVER", 1000, 0, p, v, 0.0f);
                ang += step;
            }
        }
        q = num_joined_players * sCoinCounts[gCurWorldIdx][2];
        if (q != 0) {
            f32 step;
            f32 ang;
            step = 2.0f * t / q;
            ang = -t + 0.5 * step;
            for (j = 0; j < q; j++) {
                v[0] = pos[0] * (0.75 + Random(0.1f));
                v[1] = pos[1] * (0.75 + Random(0.1f));
                v[2] = pos[2] * (0.75 + Random(0.1f));
                YawVec3(v, v, ang);
                AddCoin2(1, 1, "COIN_GOLD", 5000, 0, p, v, 0.0f);
                ang += step;
            }
        }
    }
}

static void SpewIcons(f32 *p, f32 *pos, f32 t) {
    f32 w[3];
    f32 step;
    f32 ang;
    s32 i;

    step = 2.0f * t / 4.0f;
    ang = -t + 0.5 * step;
    for (i = 0; i < 4; i++) {
        YawVec3(pos, w, ang);
        StartSpewItem(1, 9, sCoinIcons[i].name, sCoinIcons[i].value, sCoinIcons[i].properties, p, w, sCoinIcons[i].duration);
        ang += step;
    }
}

