/* game/boss/boss.c: 0x8001a960-0x8001bc88
 * Built with -inline auto,deferred (functions emitted in reverse source order).
 * SpewIcons is a plain static defined after BossSpewCoins: its standalone copy
 * is generated first (pooling 2.0f/0.25f/0.5 first) and stripped by the linker. */
#include "common.h"
#include "game/enemy.h"


typedef struct PowerupItemView {
    u8 _pad00[0xDC];
    s32 properties;
    s32 value;
    f32 duration;
    u8 container[4];
    s16 nograb;
} PowerupItemView;

typedef struct ItemSpew {
    PowerupItemView *item;
    f32 vx;
    f32 vy;
    f32 vz;
} ItemSpew;

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

typedef struct BossCritterView {
    /* 0x000 */ u8 _pad00[4];
    /* 0x004 */ u8 *hdr;
    /* 0x008 */ u8 _pad08[0x410];
    /* 0x418 */ Vec3f prevMovePathPos;
    /* 0x424 */ u8 _pad424[0xAC4 - 0x424];
    /* 0xAC4 */ s16 pausecnt;
} BossCritterView;

typedef struct CoinIconInfo {
    char name[0x10];
    s32 value;
    s32 properties;
    f32 duration;
} CoinIconInfo;


typedef struct SpawnMatrix {
    char rows01[0x20];
    f32 fwd[4];
    f32 pos_x, pos_y, pos_z;
} SpawnMatrix;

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


/* .bss */
static void *sMeterBG[3][2];
static void *sMeterFG[3][2];
static s32 sMeterNPieces[3];
static f32 sMeterValue[3];
static f32 sMeterMax[3];
static s32 sMeter65C[3];
static s32 sMeter668[3];
static ItemSpew sSpewItems[32];
f32 gBossPos[3];

/* .sbss */
s32 gBoss3A4;
BossCritterView *gBossObj;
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

/* externs */
extern u8 gIdentityMatrix[];
extern s32 num_joined_players;
extern s32 gCurWorldIdx;
extern s32 sMusicSubState;
extern s32 sMusicSubIndex;
extern s32 boss_target_added;
extern f32 gClockFrameStep;
extern f32 gWorldFloorMinY;
extern u32 gFrameTicks;
s32 HealthMeterY = 8;                              /* HealthMeterY? (Xbox BOSS.OBJ) */
f32 genang[2] = {0.7853982f, -0.7853982f}; /* genang? */
extern u8 gPlayers[];
extern s32 sItemFile1Buf;
extern Enemy gEnemies[];

PowerupItemView *PlaceItem(s32, s32, char *, void *);
void CopyMat4(void *, void *);
s32 StartFXSub(s32, void *, s32, s32, f32);
void SfxSetDamage(s32, s32, s32, f32, f32, f32);
void SfxSetMorph(s32, s32, s32, f32);
f32 Random(f32);
void YawVec3(f32 *, f32 *, f32);
f32 FloorPos(void *pos, s32, f32, f32);
void UpdateObjWorldMat(void *);
void ErrorPrintf(const char *fmt, ...);
int sprintf(char *, const char *, ...);
s32 MBNewBlit(void *, s32, s32);
void MBBlitSetAlpha(s32, s32);
void mbBlitProject(void *, s32, s32);
void mbBlitSetupVerts(void *, f32, f32, f32, f32);
void MBBlitSetColor(void *, s32);
void mbBlitInit3414(void *, s32);
void add_target(void *);
void StartGoodWizard(void);
s32 GetWorldOrder(s32);
void PlayerGiveRune(s32, s32);
s32 InitCustomEffect(s32, char *, s32, s32);
void AudioBossKey(Vec3f *);
extern u32 CritterTypeLoaded();
extern PowerupItemView *CritterNewInst(s32, s32, void *);
extern s32 generate_enemy(f32 *, int, int, f32 *, int, void *, int, f32);
extern f32 atan2(f32, f32);
s32 StartSpewItem(s32 a, s32 b, char *name, s32 d, s32 e, f32 *p, f32 *q, f32 f);


#pragma optimize_for_size on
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
            sMeterBG[i][j] = 0;
            sMeterFG[i][j] = 0;
        }
    }
}

#pragma optimize_for_size reset

void AddBoss(SpawnMatrix *arg0) {
    gBossObj = 0;
    gBossPos[0] = arg0->pos_x;
    gBossPos[1] = arg0->pos_y;
    gBossPos[2] = arg0->pos_z;
    if (CritterTypeLoaded(4, 0) != 0) {
        gBossObj = (BossCritterView *)CritterNewInst(4, 0, arg0);
    }
}

static inline f32 DirYaw(f32 *dir) {
    f32 z = dir[2];
    return atan2(dir[0], z);
}

#pragma optimize_for_size on
void BossGenerateEnemy(SpawnMatrix *obj) {
    s32 i;
    f32 pos[3];
    f32 dir[3];
    Enemy *e;

    switch (gBossType) {
    case 0x2C:
        for (i = 0; i < 2; i++) {
            YawVec3(obj->fwd, dir, genang[i]);
            pos[0] = 3.0 * dir[0] + obj->pos_x;
            pos[1] = 3.0 * dir[1] + obj->pos_y;
            pos[2] = 3.0 * dir[2] + obj->pos_z;
            e = &gEnemies[generate_enemy(pos, 0x1B, 3, dir, -1, 0, 1, 1.0f)];
            e->ang = DirYaw(dir);
            e->angbak = e->ang;
            e->pyr[0] = 0.0f;
            e->pyr[1] = e->ang;
            e->pyr[2] = 0.0f;
            e->birth_pos[0] = obj->pos_x;
            e->birth_pos[1] = obj->pos_y;
            e->birth_pos[2] = obj->pos_z;
        }
        break;
    }
}
#pragma optimize_for_size reset

void BossDying(void) {
    gBossDying = 1;
}

#pragma optimize_for_size on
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
        s32 state = *(s32*)(gPlayers + i * 0x335C + 0xE8);
        if (state == 1 || state == 8) {
            PlayerGiveRune(i, GetWorldOrder(gCurWorldIdx));
        }
    }
    pos.x = gBossObj->prevMovePathPos.x;
    pos.y = gBossObj->prevMovePathPos.y;
    pos.z = gBossObj->prevMovePathPos.z;
    pos.x = *(f32*)(gBossObj->hdr + 0xD0) + pos.x;
    pos.y = *(f32*)(gBossObj->hdr + 0xD4) + pos.y;
    pos.z = *(f32*)(gBossObj->hdr + 0xD8) + pos.z;
    if (gBossType < 42) {
        a = InitCustomEffect(sItemFile1Buf, "BOSSKEY", 0, 0);
        b = InitCustomEffect(sItemFile1Buf, "BOSSKEY2", 0, 0);
        gBossKeyBlit = StartFXSub(a, &pos, 0x80000040, 0x880, 0.0f);
        SfxSetMorph(gBossKeyBlit, b, 0, 30.0f);
        AudioBossKey(&pos);
    }
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 2; j++) {
            if (sMeterBG[i][j] != NULL) {
                mbBlitInit3414(sMeterBG[i][j], 1);
            }
            if (sMeterFG[i][j] != NULL) {
                mbBlitInit3414(sMeterFG[i][j], 1);
            }
        }
    }
}
#pragma optimize_for_size reset

void BossActivate(u8 *arg0, s32 arg1) {
    gBossActive = 1;
    if (boss_target_added == 0) {
        boss_target_added = 1;
        add_target(arg0 + 0xC);
    }
    if (arg1 != 0) {
        sMusicSubIndex = 1;
        sMusicSubState = 1;
    }
}

void HealthMeterInit(void) {
    HealthMeterNum = 0;
    HealthMeterX = 0;
    HealthMeterNextX = 0;
}

#pragma optimize_for_size on
s32 HealthMeterStart(char *name, s32 n, s32 size, s32 arg3, s32 arg4, s32 flag, f32 f) {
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
            sMeterBG[idx][i] = (void *)MBNewBlit(buf, HealthMeterX + i * 0x100, HealthMeterY);
            MBBlitSetAlpha((s32)sMeterBG[idx][i], 0x70);
        }
    }
    for (i = 0; i < n; i++) {
        sprintf(buf, "%s%sMETER_FG%d", name, *name ? "_" : "", i + 1);
        sMeterFG[idx][i] = (void *)MBNewBlit(buf, HealthMeterX + i * 0x100, HealthMeterY);
        MBBlitSetAlpha((s32)sMeterFG[idx][i], 0x70);
    }
    sMeterNPieces[idx] = n;
    sMeterMax[idx] = f;
    sMeterValue[idx] = f;
    sMeter65C[idx] = arg3;
    sMeter668[idx] = arg4;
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
    if (sMeterValue[i] > target) {
        v = sMeterValue[i] - (f32)(gFrameTicks * 3);
        sMeterValue[i] = v;
        if (v < target) {
            sMeterValue[i] = target;
        }
    } else if (sMeterValue[i] < target) {
        v = sMeterValue[i] + (f32)(gFrameTicks * 3);
        sMeterValue[i] = v;
        if (v > target) {
            sMeterValue[i] = target;
        }
    }
    a = sMeter65C[i];
    b = sMeter668[i];
    if (sMeterNPieces[i] == 2) {
        if (sMeterFG[i][0] == NULL || sMeterFG[i][1] == NULL) {
            return;
        }
        f = 2.0 * (sMeterValue[i] / sMeterMax[i]);
        x = (f >= 1.0) ? -1.0f : f * (f32)(0x100 - a) + (f32)a;
        f -= 1.0;
        y = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - b);
        mbBlitProject(sMeterFG[i][0], x, 0);
        if (x < 0) {
            mbBlitSetupVerts(sMeterFG[i][0], -1.0f, 1.0f, -1.0f, -1.0f);
        } else {
            mbBlitSetupVerts(sMeterFG[i][0], -1.0f, 0.00390625 * (f32)x, -1.0f, -1.0f);
        }
        mbBlitProject(sMeterFG[i][1], y, 0);
        mbBlitSetupVerts(sMeterFG[i][1], -1.0f, 0.00390625 * y, -1.0f, -1.0f);
    } else {
        if (sMeterFG[i][0] == NULL) {
            return;
        }
        f = sMeterValue[i] / sMeterMax[i];
        x = (f <= 0.0) ? 0.0f : f * (f32)(0x100 - (a + b));
        mbBlitProject(sMeterFG[i][0], x, 0);
        mbBlitSetupVerts(sMeterFG[i][0], -1.0f, 0.00390625 * x, -1.0f, -1.0f);
    }
    for (j = 0; j < sMeterNPieces[i]; j++) {
        if (sMeterBG[i][j] != NULL) {
            if (gBossObj->pausecnt > 0) {
                MBBlitSetColor(sMeterBG[i][j], 0xFF8080FF);
            } else {
                MBBlitSetColor(sMeterBG[i][j], -1);
            }
        }
    }
}

#pragma optimize_for_size reset

s32 StartSpewItem(s32 a, s32 b, char *name, s32 d, s32 e, f32 *p, f32 *q, f32 f) {
    f32 mtx[4][4];

    if (gNumSpewItems >= 0x20) {
        return -1;
    }
    CopyMat4(gIdentityMatrix, mtx);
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
        sSpewItems[gNumSpewItems].item->value = d;
        sSpewItems[gNumSpewItems].item->properties = e;
        sSpewItems[gNumSpewItems].item->duration = f;
        sSpewItems[gNumSpewItems].item->nograb = 0x78;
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

#pragma optimize_for_size on
void ProcessSpewItems(void) {
    char *obj;
    s32 i;
    f32 fr;
    f32 y;
    f32 ground;
    f32 diff;

    for (i = 0; i < gNumSpewItems; i++) {
        obj = (char *)sSpewItems[i].item;
        if (obj == NULL) continue;
        if (*(s16 *)(obj + 0xC4) & 0x100) {
            sSpewItems[i].item = NULL;
            continue;
        }
        *(f32 *)(obj + 0x34) += gClockFrameStep * sSpewItems[i].vx;
        *(f32 *)(obj + 0x38) += gClockFrameStep * sSpewItems[i].vy;
        *(f32 *)(obj + 0x3C) += gClockFrameStep * sSpewItems[i].vz;
        fr = 0.5 * gClockFrameStep;
        y = *(f32 *)(obj + 0x38);
        diff = 10.0f;
        if (sSpewItems[i].vy <= 0.0f) {
            ground = 1.0 + FloorPos(obj + 0x34, 0, gWorldFloorMinY, 1.0f);
            diff = y - ground;
            if (diff < 0.1) {
                sSpewItems[i].vy = 0.4 * -sSpewItems[i].vy;
                if (sSpewItems[i].vy < 0.1) {
                    sSpewItems[i].vy = 0.0f;
                }
                *(f32 *)(obj + 0x38) = ground;
                fr = 4.0 * gClockFrameStep;
            }
        }
        if (diff >= 0.1) {
            sSpewItems[i].vy -= 32.0f * gClockFrameStep;
        }
        damp(&sSpewItems[i].vx, fr);
        damp(&sSpewItems[i].vz, fr);
        UpdateObjWorldMat((char *)sSpewItems[i].item + 4);
    }
}
#pragma optimize_for_size reset

#pragma push
#pragma optimize_for_size on
#pragma always_inline on
static inline s32 AddCoin2(s32 a, s32 b, char *name, s32 value, s32 e, f32 *p, f32 *vel, f32 f) {
    f32 mtx[4][4];

    if (gNumSpewItems >= 0x20) {
        return -1;
    }
    CopyMat4(gIdentityMatrix, mtx);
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
        sSpewItems[gNumSpewItems].item->value = value;
        sSpewItems[gNumSpewItems].item->properties = e;
        sSpewItems[gNumSpewItems].item->duration = f;
        sSpewItems[gNumSpewItems].item->nograb = 0x78;
    }
    gNumSpewItems++;
    return gNumSpewItems - 1;
}

static void SpewIcons(f32 *p, f32 *pos, f32 t);

void BossSpewCoins(f32 *p, f32 *pos, f32 t) {
    s32 snd;
    s32 a;
    f32 v[3];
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

#pragma pop
