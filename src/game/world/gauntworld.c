/* game/world/gauntworld.c: 0x80055cb8-0x8005a1ec, merged from 21 single-function units. */
#include "common.h"
#include "types.h"
#include "game/worldinfo.h"
#include "game/leveldata.h"
#include "game/worlddata.h"
#include "game/worldobj.h"
#include "game/mbnode.h"

/* ---- world animation (worldinfo.h only forward-declares these) ---- */
struct worldanim {
    /* 0x00 */ s16 wobjidx;
    /* 0x02 */ u8 _pad02[0xA];
    /* 0x0C */ void *seqinfo;
};

struct animheader {
    /* 0x00 */ s32 CompressAng;
    /* 0x04 */ s32 CompressPos;
    /* 0x08 */ s32 CompressUnit;
    /* 0x0C */ u8 *blocks;
};

struct animdata {
    u8 pad0[0xA0];
};

/* ---- world data blob (gWorldData) ---- */
typedef struct enemy_data {
    s32 type;
    s32 subtype;
    u8 audname[0x10];
} enemy_data;

struct audio_data {
    u8 bank[0x10];
    u16 entersnd;
    u16 hitsnd;
    u32 namesnd;
    u8 stream[0x10];
    u16 nareas;
    u16 stereo;
    u16 nparts[8];
};

typedef struct sound_data {
    u8 desc[0x10];
    u32 idx;
    u16 vol;
    u16 pri;
} sound_data;

struct map_data {
    f32 offset[2];
    f32 dash[8][2];
};

typedef struct world_data {
    /* 0x00 */ s32 type;
    /* 0x04 */ char wavename[0x10];
    /* 0x14 */ u16 bosskey;
    /* 0x16 */ s16 curLevel;
    /* 0x18 */ s16 numLevels;
    /* 0x1A */ s16 numSounds;
    /* 0x1C */ level_data *levels;
    /* 0x20 */ enemy_data *enemies;
    /* 0x24 */ struct camera_data *cameras;
    /* 0x28 */ struct audio_data *audio;
    /* 0x2C */ sound_data *sounds;
    /* 0x30 */ struct map_data *maps;
    /* 0x34 */ struct bosscam_data *bosscams;
} world_data;

/* ---- world / level table (sWorldDataTypes) ---- */
typedef struct WorldTypeList {
    /* 0x00 */ s32 nlevels;
    /* 0x04 */ s32 difficulty;
    /* 0x08 */ char powerups[0xC];
    /* 0x14 */ s32 attlevel;
} WorldTypeList;

typedef struct WorldType {
    /* 0x00 */ s32 type;
    /* 0x04 */ char name[0xC];  /* name[0xB] is the level letter */
    /* 0x10 */ s32 exists;
    /* 0x14 */ WorldTypeList list;
} WorldType;

typedef struct FileInfoView {
    u8 _pad00[0x10];
    s32 done;
} FileInfoView;

typedef struct EffectHeaderView {
    void *atree;
    s32 zmod;
    s32 alpha;
} EffectHeaderView;

typedef struct BossCritterView_8005674C {
    u8 _pad00[8];
    s32 state;
    u8 _pad0C[0x40];
    s32 movevec[0x20];
    struct MBNodeView_8005674C *hitnode1;
    u8 _padD0[0x9F6];
    s16 unkAC6;
    f32 unkAC8;
} BossCritterView_8005674C;

typedef struct MBNodeView_8005674C {
    u8 _pad00[0x78];
    void *child;
} MBNodeView_8005674C;

typedef struct EffectView_8005674C {
    u8 _pad00[0x14];
    MBNodeView_8005674C *node;
    u8 _pad18[0x4C];
    u32 flags;
    f32 endtime;
    u8 _pad6C[0x84];
} EffectView_8005674C;

typedef struct PlayerView_80057024 {
    u8 pad0[0xE8];
    s32 state;
    u8 padEC[0x834 - 0xEC];
    s32 unk834;
    u8 pad838[0x335C - 0x838];
} PlayerView_80057024;

/* ---- .data (sWorldLevelTable is only referenced as the .data anchor) ---- */
s32 sWorldLevelTable[0x3A] = {
    0, 0x100, 0x101, 0x102, 0x103, 0x104,
    0x105, 0x200, 0x201, 0x202, 0x203, 0x204,
    0x205, 0x300, 0x301, 0x302, 0x303, 0x304,
    0x400, 0x401, 0x402, 0x403, 0x404, 0x500,
    0x501, 0x600, 0x601, 0x700, 0x701, 0x702,
    0x703, 0x704, 0x800, 0x801, 0x802, 0x803,
    0x804, 0x900, 0x901, 0x902, 0x903, 0x904,
    0xA00, 0xA01, 0xA02, 0xA03, 0xA04, 0xB00,
    0xB01, 0xB02, 0xB03, 0xB04, 0xC00, 0xC01,
    0xC02, 0xC03, 0xC04, 0,
};

WorldType sWorldDataTypes[14] = {
    { 1, "castle\0\0\0\0\0A", 0, { -1, 0, "powerups", 0 } },
    { 2, "mount\0\0\0\0\0\0B", 0, { -1, -1, "powerups", 0 } },
    { 3, "desert\0\0\0\0\0C", 0, { -1, 1, "powerups", 0 } },
    { 4, "forest\0\0\0\0\0D", 0, { -1, 0, "powerups", 0 } },
    { 5, "temple\0\0\0\0\0E", 0, { -1, 2, "powerups", 0 } },
    { 6, "hell\0\0\0\0\0\0\0F", 0, { -1, 2, "powerups", 0 } },
    { 7, "town\0\0\0\0\0\0\0G", 0, { -1, 0, "powerups", 0 } },
    { 8, "battle\0\0\0\0\0H", 0, { -1, 1, "powerups", 0 } },
    { 9, "ice\0\0\0\0\0\0\0\0I", 0, { -1, 0, "powerups", 0 } },
    { 10, "dream\0\0\0\0\0\0J", 0, { -1, 1, "powerups", 0 } },
    { 11, "sky\0\0\0\0\0\0\0\0K", 0, { -1, -1, "powerups", 0 } },
    { 13, "tower\0\0\0\0\0\0L", 0, { -1, 0, "powerups", 0 } },
    { 12, "secret\0\0\0\0\0S", 0, { -1, 0, "powerups", 0 } },
    { 0, "test\0\0\0\0\0\0\0T", 0, { -1, 0, "powerups", 0 } },
};

void *sWorldDataBufs[14] = { 0 };

f32 diff_mul_tab[3] = { 0.667f, 1.0f, 1.5f };

/* ---- .bss 0x80257680..0x802577F0 ----
 * The first seven are file statics (defined in this order they get this layout);
 * the last four are referenced by other units, so they are globals. */
static char sBuf[0x40];
static s32 world_data_wad[3];
static WorldObj *lightning_wobj[4];
static f32 lightning_time[4];
static char lightning_desc[0x20];
static s32 sMemUsed[8];
static char sPath[0x40];
enemy_data *gLevelEnemyDesc[8];
s32 gLevelEnemyVariant[8];
s32 gEnemyTypeToId[8];
s32 gLevelEnemyIds[9];

/* ---- externs ---- */
extern world_data *gWorldData;
extern level_data *gCurLevel;
extern level_data *gNextLevel;
extern FileInfoView *load_model_read;
extern BossCritterView_8005674C *gBossObj;
extern PlayerView_80057024 gPlayers[];
extern EffectView_8005674C Effects[];
extern EffectHeaderView EffectInfo[];
extern char *enemy_type_names[];
extern char *etype_model[];
extern f32 gClockTime;
extern f32 gDefaultPlayerPosition[3];
extern f32 gPlayerStartYaw;
extern f32 WorldStartTime;
extern f32 WorldEndTime;
extern f32 gWorldFloorMinY;
extern f32 gBossRuneTime;
extern f32 sLevelAmbientScale;
extern f32 gGameTime;
extern s32 *loaded_colworld;
extern s32 *loaded_world;
extern s32 dbgTextEnable;
extern s32 gBoss398;
extern s32 gBossDead;
extern s32 gBossType;
extern s32 gGameBusy;
extern s32 gGameMode;
/* this file's .sdata (0x80343C28..0x80343C38) */
s32 sCurWorldType = -1;
s32 sFirstWorldId = -1;
s32 load_model_state = -1;

extern s32 gGameOptions[];
extern s32 gGameplayPauseTimer;
extern s32 gNumType7Items;
extern s32 gScriptedCameraState;
extern s32 good_wiz_state;
extern s32 etype_model_variant[];
extern s32 gen_model;
extern s32 num_live_players;
extern s32 AnimScaleDeltas;
extern s32 AnimXYZDeltas;
extern s32 AnimPYRDeltas;
extern s32 gTriggerCameraTimer;
extern s32 world_mem_used;
extern s32 wave_end_state;
extern s32 level_intro_state;
extern s32 lbl_803447F8;
extern s32 lbl_803447FC;
extern s32 lightning_num;
extern s32 print_world_mem_sizes;
extern s32 other_mem_size;
extern s32 weap_mem_size;
extern s32 item_mem_size;
extern s32 did_fog_init;
extern s32 fog_fadein_color;
extern s32 enemy_typeidx;
extern s32 load_model_time;
extern s32 world_data_idx;
extern s32 lbl_80344884;
extern s32 gEnemiesEnabled;
extern s32 gBossRuneBeamEffect;
extern s32 gBossRuneEffect;
extern s32 gBossRuneState;
extern s32 gItemBodyHiMax;
extern s32 gItemBodyLoMax;
extern s32 gInWorld12;
extern s32 gLastRealmLevel;
extern s32 gLastRealmWorld;
extern s32 gLoadedLevel;
extern s32 gLoadedWorld;
extern s32 worldobj_mem_size;
extern s32 worldanim_mem_size;
extern s32 worldcol_mem_size;
extern s32 mlmMemUsed;
extern s32 optionsAudioAndPrefs30[];
extern s32 pbLoad;
extern s32 sCurLevelHasCameras;
extern s32 sCurWorldIndex;
extern s32 sLastWorldLevel;
extern s32 gCurWorldIdx;
extern s32 gCurLevelIdx;
extern s32 sWorldDataConst;
extern u32 gWadAtreeHeaders[];
extern u64 gControllerButtons;
extern u8 gGoodWiz[];
extern void *transition_blit;
extern void *gLevelPowerups;

/* ---- functions defined in this file ---- */
s32 WorldExplosion(s32);
s32 LoadGauntWorldDone(s32, s32);
void BGLoadFile();
s32 LoadGauntWorldStart(s32);
void world_update(void);
void GetEnemyTypes(void);
s32 GetEnemySubtype(u32);
s32 NextWorldLevel(s32);
s32 LoadValidWave(s32, s32);
void ResolveWorldData(s32);
void ResolveWorldDataPointers(void);
void DoWorldAnimation(void);
void PrintWorldMemSizes(void);

/* ---- functions defined elsewhere ---- */
void DoTexMods(void *);
s32 DoWorldAnimSub(struct worldanim *, struct animdata *, u8 *);
void MBTreeSetFlags(mbnode *, s32, s32);
void MBTreeClearFlags(mbnode *, s32, s32);
void MBTreeSetAlpha(void *, s32, s32);
s32 StartFXMissile(s32 sound, s32 arg1, f32 *pos, s32 arg3, s32 arg4, s32 arg5, s32 arg6, f32 vol);
void SfxSetDamage(s32, s32, s32, f32, f32, f32);
void ScaleFX(s32, f32, f32, f32);
void AudioWorldExplosion(s32);
void WorldLoadModelDone(char *);
s32 WorldLoadModelStart(void);
s32 StartWorldLoad(s32);
s32 StartLoadWorldAnim(char *);
s32 FinishLoadWorldAnim(void);
void GetEnemyDir(char *, s32, s32);
void MBOX_BGLoadModelStart(char *, char *);
s32 MBOX_BGLoadModelDone(void);
s32 FileSize(char *, char *);
FileInfoView *StartFileRead(char *, char *, s32, s32, u32, void (*)());
void SetupAtreeList(u32, char *, s32);
void FinishEnemyLoad(s32);
s32 CritterLoadStartNext(void);
s32 CritterLoadDone(s32);
s32 LoadWorldDone(char *);
int sprintf(char *, const char *, ...);
s32 LoadModel(const char *, void *, s32, s32);
s32 CritterLoadFile(void *, char *);
s32 BytesFree(void);
void AllocEnemy(s32, s32);
void CritterLoadAllTypes(s32);
void InitItems(void);
void LockModels(s32);
void serve_busy(s32);
void SetupDynGrid(void);
void CreateDynobjGrid(void);
void DoGoodWizard(void);
void ProcessSpewItems(void);
void MBCompVertScaleAddUV(s32, s32, f32, f32, f32, f32, f32);
s32 CamGetPlayerAvgPos(f32 *, s32);
void StartEnterFX(f32 *);
void AudioPlayerEnter(f32 *);
WorldObj *FindWORLDOBJ(char *);
void ErrorPrintf(const char *, ...);
void SetAmbientSpecial(f32, f32);
f32 Random(f32);
void TransitionBlitShow(s32);
void MBBlitSetAlpha(void *, s32);
s32 sndFxQueUpdate(void);
s32 MBOX_FindObject(char *);
void MBSetObject(void *, s32);
s32 DeleteEffect(s32 handle, s32 arg1);
void AudioLegendItem(s32, s32 *);
s32 towerGetRuneNearStat(s32, s32);
void InitTexMods(void *, s32);
void CritterInitAllMoves(void);
void InitDynGrid(f32, f32);
void SetupEnemyTexMods(void);
void LoadEnemy(s32, s32);
void DoEnemyPickupItems(void);
void AddItemInstList(void);
void AddLocatorInstList(void);
void InitItemInfoData(void);
void SetupWeaponPowerupTexMods(void);
void LoadPowerups(void *);
void LoadWeapons(void);
void SetupItemTexMods(void);
void LoadItems(void);
void DoPlayerTexMods(s32);
void AppendBigapePowerupsToScene(void);
void mini_inventory_setup(void);
void InitEffects(void);
void SumnerInit(void);
void WorldSaveInitState(void);
char *strcpy(char *, const char *);
void bulletproof_printf(const char *, ...);
void AudioSetupBossStreams(s32, u8 *);
void AudioClearActiveTracks(void);
int toupper(int c);
u8 MBSetupWad(void *, char *);
void *MBGetFromWad(void *, u32, s32 *);
void FatalErrorf(const char *, ...);
void FatalError(const char *, s32);
s32 AudioFindSound(void *, s32, s32);
void *AllocMem(s32);
s32 FileExists(char *, char *);
void MLMReadFile(char *, char *, s32, void *);

/* ===== auto/text_80055CB8.c ===== */
#pragma push
#pragma optimize_for_size on
struct worldanim *FindWobjWanim(s32 arg0) {
    s32 i;
    struct worldanim *entry;
    s32 idx = (arg0 - (s32)gWorldInfo.wobjs) / 60;

    for (i = 0; i < gWorldInfo.nworldanims; i++) {
        entry = &gWorldInfo.worldanims[i];
        if (entry->wobjidx == idx) {
            return entry;
        }
    }
    return NULL;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80055D08.c ===== */
#pragma push
#pragma optimize_for_size on
void DoWorldAnimation(void) {
    WorldInfo *p;
    s32 *count;
    struct animheader *hdr;
    s32 i;
    u8 *arg;

    if (gWorldInfo.atreelist != NULL) {
        DoTexMods(gWorldInfo.atreelist);
    }
    if ((num_live_players > 0 || (gGameMode & 0x8000)) &&
        (gTriggerCameraTimer <= 10 || gTriggerCameraTimer >= 100000)) {
        p = &gWorldInfo;
        count = &p->nworldanims;
        if (*count != 0 && (hdr = p->animheader) != NULL) {
            arg = hdr->blocks;
            AnimPYRDeltas = hdr->CompressAng;
            AnimXYZDeltas = hdr->CompressPos;
            AnimScaleDeltas = hdr->CompressUnit;
            for (i = 0; i < *count; i++) {
                if (p->worldanims[i].seqinfo != NULL) {
                    DoWorldAnimSub(&p->worldanims[i], p->animdata + i, arg);
                }
            }
        }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80055E04.c ===== */
#pragma push
void WorldObjectExplode(WorldObj *arg0, s32 arg1) {
    WorldExplosion(arg1);
    while (arg0 != NULL) {
        MBTreeSetFlags(arg0->nodeptr, 2, 0);
        arg0->flags |= 0x10000000;
        arg0 = arg0->parent;
    }
}
#pragma pop

/* ===== auto/text_80055E60.c ===== */
#pragma push
#pragma optimize_for_size on
s32 WorldExplosion(s32 arg0) {
    s32 handle;
    s32 flags;
    f32 rate;
    f32 scale;
    s32 sound;

    scale = 1.0f;
    switch (gCurWorldIdx) {
    case 9:
    case 11:
        rate = 6.0f;
        sound = 0x5E;
        flags = 0x800;
        break;
    case 10:
    default:
        rate = 5.0f;
        sound = -1;
        scale = 1.5f;
        flags = 0;
        break;
    }
    if (sound < 0 || EffectInfo[sound].atree == NULL) {
        sound = 0x16;
        flags = 0x21;
    }
    handle = StartFXMissile(sound, arg0, NULL, 0x2B, 0, 4, 0, 0.0f);
    SfxSetDamage(handle, flags, 0, 50.0f, rate, 0.0f);
    ScaleFX(handle, scale, 1.0f, scale);
    AudioWorldExplosion(arg0);
    return handle;
}
#pragma pop

/* ===== auto/text_80055F68.c ===== */
#pragma push
s32 LoadGauntWorldDone(s32 arg0, s32 arg1) {
    s32 id;
    char buf[0x108];
    s32 slot;
    s32 ret;

    /* Layout only: MWCC places uninitialised globals in .bss in order of first
     * reference, and these four (referenced by other units) must follow the
     * statics in the original order. */
    (void)gLevelEnemyDesc;
    (void)gLevelEnemyVariant;
    (void)gEnemyTypeToId;
    (void)gLevelEnemyIds;

    if (load_model_state < 0) {
        return -1;
    }
    if (arg1 < 0) {
        if (load_model_state != 0) {
            return 0;
        }
        return 1;
    }
    switch (load_model_state) {
    case 0:
        WorldLoadModelDone(sPath);
        load_model_state = 1;
        break;
    case 1:
        if (WorldLoadModelStart() != 0) {
            load_model_state = arg1 ? 100 : 2;
            load_model_time = pbLoad;
        }
        break;
    case 2:
        if (StartWorldLoad(arg1) != 0) {
            load_model_state = arg1 ? 100 : 3;
            load_model_time = pbLoad;
        }
        break;
    case 3:
        if (StartLoadWorldAnim(sPath) != 0) {
            load_model_state = 4;
        } else {
            load_model_state = 5;
        }
        break;
    case 4:
        if (FinishLoadWorldAnim() != 0) {
            load_model_state = 5;
            load_model_time = pbLoad;
        }
        break;
    case 5:
        load_model_state = 10;
    case 10:
        slot = gLevelEnemyIds[enemy_typeidx];
        id = slot;
        if (slot >= 0) {
            GetEnemyDir(buf, id, gLevelEnemyVariant[enemy_typeidx]);
            MBOX_BGLoadModelStart(buf, etype_model[id]);
            load_model_state = 11;
        } else {
            load_model_state = 14;
        }
        break;
    case 11:
        if (MBOX_BGLoadModelDone() != 0) {
            load_model_state = arg1 ? 100 : 12;
            load_model_time = pbLoad;
        }
        break;
    case 12: {
        u32 *res = &gWadAtreeHeaders[gLevelEnemyIds[enemy_typeidx]];
        if (*res != 0) {
            GetEnemyDir(buf, gLevelEnemyIds[enemy_typeidx], gLevelEnemyVariant[enemy_typeidx]);
            load_model_read = StartFileRead(buf, "anim", 0, FileSize(buf, "anim"), *res, BGLoadFile);
            load_model_state = 13;
        } else {
            load_model_state = 14;
        }
        break;
    }
    case 13:
        if (load_model_read->done != 0) {
            load_model_read->done = -1;
            id = gLevelEnemyIds[enemy_typeidx];
            SetupAtreeList(gWadAtreeHeaders[id], etype_model[id], -1);
            load_model_state = arg1 ? 100 : 14;
            load_model_time = pbLoad;
        }
        break;
    case 14:
        if (gLevelEnemyIds[enemy_typeidx] >= 0) {
            FinishEnemyLoad(gLevelEnemyIds[enemy_typeidx]);
        }
        if (++enemy_typeidx >= 8) {
            load_model_state = 20;
        } else {
            load_model_state = 10;
        }
        break;
    case 20:
        if (CritterLoadStartNext() != 0) {
            load_model_state = 21;
        } else {
            load_model_state = 30;
        }
        break;
    case 21:
        if (CritterLoadDone(0) != 0) {
            load_model_state = arg1 ? 100 : 20;
            load_model_time = pbLoad;
        }
        break;
    case 30:
        load_model_state = 100;
        break;
    case 100:
    default:
        load_model_state = -1;
        return 1;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_8005636C.c ===== */
#pragma push
typedef struct MLFILEView {
    /* 0x00 */ s32 complete;
    /* 0x04 */ s32 destbuf;
    /* 0x08 */ s32 destbufsize;
    /* 0x0C */ s32 bytes_read;
    /* 0x10 */ s32 done;
} MLFILEView;

void BGLoadFile(MLFILEView *arg0) {
    if (arg0->done != 2) {
        arg0->destbuf += arg0->destbufsize;
    }
}
#pragma pop

/* ===== auto/text_8005638C.c ===== */
#pragma push
#pragma optimize_for_size on

#pragma optimize_for_size on
s32 LoadGauntWorldStart(s32 level) {
    s32 i;
    s32 ret;
    s32 clear;
    s32 id;
    char buf[0x10];

    load_model_time = pbLoad;
    if (level < 0) {
        LoadWorldDone(0);
        load_model_state = -1;
        return -1;
    }
    ResolveWorldData(level);
    gLoadedWorld = gCurWorldIdx;
    gLoadedLevel = gCurLevelIdx;
    if (gCurWorldIdx != 0xD) {
        gLastRealmWorld = gCurWorldIdx;
        gLastRealmLevel = gCurLevelIdx;
    }
    sprintf(sPath, "levels/level%s", gCurLevel->name);
    load_model_state = 0;
    other_mem_size = mlmMemUsed;
    ret = LoadWorldDone(sPath);
    GetEnemyTypes();
    if (gGameOptions[2] < 2 && gBossType < 0 && level != sWorldDataConst && gen_model < 0) {
        gen_model = LoadModel("gen", 0, 0, -1);
    }
    for (i = 0; i < 8; i++) {
        id = gLevelEnemyIds[i];
        sMemUsed[i] = 0;
        clear = 1;
        switch (id) {
        case 0x22:
            CritterLoadFile("critter", "dragon.wad");
            break;
        case 0x23:
            CritterLoadFile("critter", "chimera.wad");
            break;
        case 0x24:
            CritterLoadFile("critter", "djinn.wad");
            break;
        case 0x25:
            CritterLoadFile("critter", "drider.wad");
            break;
        case 0x26:
            CritterLoadFile("critter", "pboss.wad");
            break;
        case 0x27:
            CritterLoadFile("critter", "yeti.wad");
            break;
        case 0x29:
            CritterLoadFile("critter", "lich.wad");
            break;
        case 0x28:
            CritterLoadFile("critter", "wraith.wad");
            break;
        case 0x2A:
            CritterLoadFile("critter", "skorne1.wad");
            break;
        case 0x2B:
            CritterLoadFile("critter", "skorne2.wad");
            break;
        case 0x2C:
            CritterLoadFile("critter", "garm.wad");
            break;
        case 0x1D:
            if (gCurWorldIdx == 9) {
                CritterLoadFile("critter", "golemI.wad");
            } else if (gCurWorldIdx == 6) {
                CritterLoadFile("critter", "golemF.wad");
            } else {
                CritterLoadFile("critter", "golem.wad");
            }
            break;
        case 0x21:
            CritterLoadFile("critter", "general.wad");
            break;
        case 0x20:
            sprintf(buf, "gar_%s.wad", (char *)gLevelEnemyDesc[i] + 0x10);
            CritterLoadFile("critter", buf);
            break;
        default:
            clear = 0;
            if (id >= 0) {
                sMemUsed[i] = BytesFree();
                AllocEnemy(id, gLevelEnemyVariant[i]);
                sMemUsed[i] -= BytesFree();
            }
            break;
        }
        if (clear) {
            gLevelEnemyIds[i] = -1;
        }
    }
    CritterLoadAllTypes(0);
    enemy_typeidx = 0;
    if (level != sWorldDataConst) {
        InitItems();
    }
    weap_mem_size = 0;
    LockModels(2);
    return ret;
}
#pragma pop

/* ===== auto/text_80056698.c ===== */
#pragma push
#pragma optimize_for_size on
s32 GauntLoadWorld(s32 arg0, s32 arg1) {
    s32 total = 0;

    ResolveWorldData(arg0);
    if (arg1 < 0) {
        LoadGauntWorldStart(arg0);
        while (LoadGauntWorldDone(0, 0) == 0) {
            serve_busy(-1);
        }
    }
    if (loaded_world != NULL) {
        total += loaded_world[0] + loaded_world[0x50 / 4] * 3;
        total += loaded_world[0x58 / 4];
    }
    if (loaded_colworld != NULL) {
        total += loaded_colworld[0];
        total += loaded_colworld[0x50 / 4] * 2;
        total += loaded_colworld[0x58 / 4];
    }
    return total;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8005674C.c ===== */
#pragma push

static inline s32 matchName_8005674C(level_data *level, const char *b) {
    if (level->name[0] == b[0] && (level->name[1] == 0 || level->name[1] == b[1]) &&
        (level->name[2] == 0 || level->name[2] == b[2]) && (level->name[3] == 0 || level->name[3] == b[3])) {
        return 1;
    }
    return 0;
}

#pragma optimize_for_size on
void world_update(void) {
    f32 pos[4];
    s32 i;
    f32 t;
    s32 gate = 1;

    if (level_intro_state != 0 && gCurLevel->earlyenemies == 0) {
        gate = 0;
    }
    gEnemiesEnabled = gate ? 1 : 0;
    if ((gGameBusy | gGameplayPauseTimer) != 0) {
        return;
    }
    DoWorldAnimation();
    SetupDynGrid();
    CreateDynobjGrid();
    if (gBossType >= 0 && gGameMode == 0x4010) {
        if (good_wiz_state != 0) {
            DoGoodWizard();
        }
        ProcessSpewItems();
    }
    if (gGameMode == 0x4010 || gGameMode == 0x400C) {
        if (level_intro_state != 0) {
            t = gGameTime - WorldStartTime;
            if (t < 0.1) {
                f32 a = 0.5 * t;
                f32 v = 255.0 * (1.0 - a);
                MBCompVertScaleAddUV(fog_fadein_color, 0, v, v, 32.0f, 0.0f, 0.0f);
            } else {
                if (did_fog_init == 0) {
                    struct fog_data *f = &gCurLevel->fog;
                    u32 color = 0;

                    if (f->max > 0.0f) {
                        color = (f->color[0] << 16) | (f->color[1] << 8) | f->color[2];
                    }
                    MBCompVertScaleAddUV(color, f->type, f->min, f->max, 0.1 * f->nearw, 0.1 * f->farw, 0.01 * f->density);
                    did_fog_init = 1;
                }
                if (level_intro_state == 1) {
                    level_intro_state = 2;
                    if (CamGetPlayerAvgPos(pos, 2) != 0) {
                        StartEnterFX(pos);
                        AudioPlayerEnter(pos);
                    } else {
                        StartEnterFX(gDefaultPlayerPosition);
                        AudioPlayerEnter(gDefaultPlayerPosition);
                    }
                }
                if (t >= 3.0 && gScriptedCameraState > 1) {
                    gScriptedCameraState = 1;
                }
            }
        } else {
            if (did_fog_init == 0) {
                struct fog_data *f = &gCurLevel->fog;
                u32 color = 0;

                if (f->max > 0.0f) {
                    color = (f->color[0] << 16) | (f->color[1] << 8) | f->color[2];
                }
                MBCompVertScaleAddUV(color, f->type, f->min, f->max, 0.1 * f->nearw, 0.1 * f->farw, 0.01 * f->density);
                did_fog_init = 1;
            }
        }
    }
    if (matchName_8005674C(gCurLevel, "C5") && gGameMode == 0x4010 && gBossObj != NULL &&
        gBossObj->state != 0) {
        WorldObj *node = FindWORLDOBJ("C5XCNODE#0");

        if (node != NULL && node->nodeptr != NULL) {
            node->nodeptr->flags |= 2;
        } else {
            ErrorPrintf("Can't find WORLDOBJ: C5XCNODE#0");
        }
        node = FindWORLDOBJ("C5XCNODE#1");
        if (node != NULL && node->nodeptr != NULL) {
            node->nodeptr->flags |= 2;
        } else {
            ErrorPrintf("Can't find WORLDOBJ: C5XCNODE#1");
        }
    }
    for (i = 0; i < lightning_num; i++) {
        WorldObj *node = lightning_wobj[i];

        if (node != NULL && node->nodeptr != NULL) {
            if (node->nodeptr->flags & 2) {
                if (gGameTime >= lightning_time[i]) {
                    SetAmbientSpecial(0.1f, 0.5f);
                    MBTreeClearFlags(node->nodeptr, 2, 0);
                    lightning_time[i] = 0.2 + gGameTime;
                }
            } else {
                if (gGameTime >= lightning_time[i]) {
                    MBTreeSetFlags(node->nodeptr, 2, 0);
                    lightning_time[i] = 5.0 + gGameTime + Random(10.0f);
                }
            }
        }
    }
    if (gGameMode == 0x4010 && wave_end_state != 0) {
        if (0.0 == WorldEndTime) {
            WorldEndTime = gGameTime;
            if (gBossType != 0x2C) {
                TransitionBlitShow(0);
            }
            if (transition_blit != NULL) {
                MBBlitSetAlpha(transition_blit, 0xFF);
            }
            MBCompVertScaleAddUV(0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        } else {
            t = gGameTime - WorldEndTime;
            if (t < 2.0) {
                if (transition_blit != NULL) {
                    MBBlitSetAlpha(transition_blit, 255.0 * (1.0 - 0.5 * t));
                }
                sLevelAmbientScale = 1.0 - t;
            } else {
                if (transition_blit != NULL) {
                    MBBlitSetAlpha(transition_blit, 0);
                }
                sLevelAmbientScale = -1.0f;
                if (sndFxQueUpdate() == 0) {
                    wave_end_state = 2;
                }
            }
        }
    }
    PrintWorldMemSizes();
    if (gBossDead != 0) {
        gBossRuneState = 0x63;
    }
    switch (gBossRuneState) {
    case 2:
        if (0.0 == gBossRuneTime) {
            switch (gBossType) {
            case 0x29:
            case 0x2A:
                gBossRuneTime = 1.0 + gGameTime;
                break;
            case 0x23:
                gBossRuneTime = 1.0 + gGameTime;
                break;
            default:
                gBossRuneTime = 3.0 + gGameTime;
                break;
            }
        } else if (gGameTime >= gBossRuneTime) {
            gBossRuneState = 3;
            gBossRuneTime = 0.0f;
        }
        SetAmbientSpecial(0.1f, -0.8f);
        break;
    case 3:
        SetAmbientSpecial(0.1f, -0.8f);
        break;
    case 4:
        gBossRuneState = 5;
        gBossRuneTime = gGameTime;
        break;
    case 5: {
        s32 done = 0;
        f32 elapsed = gGameTime - gBossRuneTime;

        switch (gBossType) {
        case 0x27:
        case 0x28:
            if ((f32)(29.0 - elapsed) <= 0.0) {
                done = 1;
                gBossObj->unkAC8 = 0.0f;
            }
            break;
        case 0x2A:
            if ((f32)(29.0 - elapsed) <= 0.0) {
                done = 1;
                gBossObj->unkAC8 = 0.0f;
            }
            break;
        case 0x24:
            if ((f32)(29.0 - elapsed) <= 0.0) {
                done = 1;
            }
            break;
        case 0x26:
            if ((f32)(29.0 - elapsed) <= 0.0) {
                s32 anim = MBOX_FindObject("PBOSSEYEBALL");

                if (gBossObj->hitnode1 != NULL && gBossObj->hitnode1->child != NULL) {
                    MBSetObject(gBossObj->hitnode1->child, anim);
                }
                gBossObj->unkAC6 = 0;
                gBossRuneState = 6;
            }
            break;
        }
        if (done) {
            if (gBossRuneEffect >= 0) {
                gBossRuneEffect = DeleteEffect(gBossRuneEffect, 1);
                AudioLegendItem(3, gBossObj->movevec);
                AudioLegendItem(4, gBossObj->movevec);
            }
            gBossRuneState = 6;
        }
        if (gBossRuneBeamEffect >= 0) {
            EffectView_8005674C *shot = &Effects[gBossRuneBeamEffect];
            f32 left = shot->endtime - gClockTime;

            if (left < 3.0 && !(shot->flags & 0x4020)) {
                if (shot->node != NULL) {
                    s32 n = 255.0f * left;

                    while (n > 0xFF) {
                        n -= 0xFF;
                    }
                    MBTreeSetAlpha(((MBNodeView_8005674C *)shot->node->child)->child, n, 2);
                }
            }
        }
        break;
    }
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80057024.c ===== */
#pragma push
static inline int IsLevel80057024(const level_data *level, const char *world) {
    if (level->name[0] == world[0] && (level->name[1] == 0 || level->name[1] == world[1]) &&
        (level->name[2] == 0 || level->name[2] == world[2]) && (level->name[3] == 0 || level->name[3] == world[3])) {
        return 1;
    }
    return 0;
}

static inline void CheckPlayer80057024(s32 i) {
    PlayerView_80057024 *p = &gPlayers[i];

    if (p->state == 1 || p->state == 5 || p->state == 3) {
        if (gBossRuneState != 0) {
            p->unk834 = 0;
        } else if (towerGetRuneNearStat(i, gCurWorldIdx) != 0) {
            p->unk834 = 1;
            gBossRuneState = 1;
            gBossRuneTime = 0.0f;
        } else {
            p->unk834 = 0;
        }
    }
}



#pragma optimize_for_size on
void GauntWorldInit(void) {
    s32 i;
    s32 start;

    WorldStartTime = gGameTime;
    WorldEndTime = 0.0f;
    did_fog_init = 0;
    gWorldFloorMinY = -100.0f;
    lbl_803447F8 = lbl_803447FC = 18000;
    gDefaultPlayerPosition[0] = 0.0f;
    gDefaultPlayerPosition[1] = 0.0f;
    gDefaultPlayerPosition[2] = 0.0f;
    gPlayerStartYaw = 0.0f;
    gBoss398 = -1;
    gBossRuneState = 0;
    gBossRuneTime = 0.0f;
    gBossRuneEffect = -1;
    gBossRuneBeamEffect = -1;
    gNumType7Items = 0;
    gEnemiesEnabled = 0;
    if (gBossType >= 0 && gBossType < 0x2B) {
        gBossRuneState = 0;
        for (i = 0; i < 4; i++) {
            CheckPlayer80057024(i);
        }
    }
    WorldSaveInitState();
    gWorldFloorMinY = gWorldInfo.worldmin[1] - 4.5;
    GetEnemyTypes();
    if (gGameOptions[2] < 2 && gBossType < 0 && gCurWorldIdx != 0xD && gen_model < 0) {
        gen_model = LoadModel("gen", 0, 0, -1);
    }
    for (i = 0; i < 8; i++) {
        s32 id = gLevelEnemyIds[i];
        switch (id) {
        case 0x1D:
        case 0x20:
        case 0x21:
        case 0x22:
        case 0x23:
        case 0x24:
        case 0x25:
        case 0x26:
        case 0x27:
        case 0x28:
        case 0x29:
        case 0x2A:
        case 0x2B:
        case 0x2C:
            break;
        default:
            if (id >= 0 && etype_model_variant[id] == 0) {
                LoadEnemy(id, gLevelEnemyVariant[i]);
            }
            break;
        }
    }
    start = BytesFree();
    if (!(gGameMode & 0x8000)) {
        LoadWeapons();
    }
    LoadPowerups(gLevelPowerups);
    weap_mem_size += start - BytesFree();
    start = BytesFree();
    LoadItems();
    item_mem_size = start - BytesFree();
    if (gWorldInfo.atreelist != NULL) {
        InitTexMods(gWorldInfo.atreelist, gWorldInfo.model);
    }
    SetupEnemyTexMods();
    SetupWeaponPowerupTexMods();
    SetupItemTexMods();
    for (i = 0; i < 4; i++) {
        DoPlayerTexMods(i);
    }
    InitEffects();
    InitItemInfoData();
    CritterInitAllMoves();
    if (IsLevel80057024(gCurLevel, "A5")) {
        lightning_num = 4;
        strcpy(lightning_desc, "A5XPXLNC_LNING");
    } else if (IsLevel80057024(gCurLevel, "F2")) {
        lightning_num = 4;
        strcpy(lightning_desc, "F2XPNC_LNING");
    } else {
        lightning_num = 0;
    }
    for (i = 0; i < lightning_num; i++) {
        sprintf(sBuf, "%s%d", lightning_desc, i + 1);
        lightning_wobj[i] = FindWORLDOBJ(sBuf);
        if (lightning_wobj[i] != NULL && lightning_wobj[i]->nodeptr != NULL) {
            MBTreeSetFlags(lightning_wobj[i]->nodeptr, 2, 0);
        } else {
            ErrorPrintf("Can't find WORLDOBJ: %s", sBuf);
        }
        lightning_time[i] = 5.0 + gGameTime + Random(10.0f);
    }
    world_update();
    AddItemInstList();
    AddLocatorInstList();
    if (gBossType >= 0) {
        InitDynGrid(10.0f, 15.0f);
    } else {
        InitDynGrid(3.0f, 15.0f);
    }
    SetupDynGrid();
    CreateDynobjGrid();
    DoEnemyPickupItems();
    good_wiz_state = 0;
    *(s32 *)(gGoodWiz + 0x60) = 0;
    lbl_80344884 = 0;
    if (gCurWorldIdx == 0xD) {
        SumnerInit();
    }
    if (gGameMode == 0x4010 || gGameMode == 0x400C) {
        MBCompVertScaleAddUV(fog_fadein_color, 0, 255.0f, 255.0f, 32.0f, 0.0f, 0.0f);
    } else {
        MBCompVertScaleAddUV(0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        sLevelAmbientScale = 1.0f;
    }
    if (!(gGameMode & 0x8000)) {
        print_world_mem_sizes = 1;
    }
    mini_inventory_setup();
    AppendBigapePowerupsToScene();
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800575CC.c ===== */
#pragma push

#pragma optimize_for_size on
void PrintWorldMemSizes(void) {
    typedef struct {
        char pad0[0x8C];
        s32 memUsed[8];
        char padAC[0xA0];
        s32 id[8];
    } ScratchView;
    ScratchView *p = (ScratchView *)sBuf;
    s32 i;
    s32 total;

    if (print_world_mem_sizes != 0) {
        total = 0;
        if (dbgTextEnable == 0) {
            print_world_mem_sizes = 0;
        }
        bulletproof_printf("OTHER:         %8d\n", other_mem_size);
        bulletproof_printf("WORLD (COL):   %8d\n", worldcol_mem_size);
        bulletproof_printf("WORLDNODES:    %8d\n", world_mem_used);
        bulletproof_printf("WORLDOBJECTS:  %8d\n", worldobj_mem_size);
        bulletproof_printf("WORLDANIM:     %8d\n", worldanim_mem_size);
        bulletproof_printf("ITEMS:         %8d\n", item_mem_size);
        bulletproof_printf("WEAPONS:       %8d\n", weap_mem_size);
        for (i = 0; i < 8; i++) {
            s32 *counts = p->memUsed;
            total += *(s32 *)((char *)counts + i * sizeof(s32));
        }
        bulletproof_printf("ENEMIES:       %8d\n", total);
        for (i = 0; i < 8; i++) {
            if (p->id[i] >= 0 && p->memUsed[i] >= 0) {
                bulletproof_printf("  %-8s %8d\n", enemy_type_names[p->id[i]], p->memUsed[i]);
            }
        }
        bulletproof_printf("               --------\n");
        bulletproof_printf("TOTAL:         %8d\n", mlmMemUsed);
        print_world_mem_sizes = 0;
    }
}
#pragma pop

/* ===== auto/text_8005773C.c ===== */
#pragma push
#pragma push
#pragma optimize_for_size on
void GetEnemyTypes(void) {
    s32 i;
    s32 found = 0;
    enemy_data *ents = gWorldData->enemies;
    s32 id;
    s32 idx;
    s32 type;

    AudioClearActiveTracks();
    for (i = 0; i < 8; i++) {
        idx = (i < 6) ? gCurLevel->enemytype[i] : -1;
        if (idx >= 0) {
            gLevelEnemyIds[i] = ents[idx].type;
            gLevelEnemyVariant[i] = ents[idx].subtype;
            if (ents[idx].subtype != 9 && ents[idx].subtype != 5) {
                AudioSetupBossStreams(i, ents[idx].audname);
            }
            gLevelEnemyDesc[i] = &ents[idx];
        } else if (gCurLevel->bosstype < 0 && gWorldData->type != 0xD && found == 0) {
            gLevelEnemyIds[i] = 0x1E;
            gLevelEnemyVariant[i] = 0;
            gLevelEnemyDesc[i] = 0;
        } else {
            gLevelEnemyIds[i] = -1;
            gLevelEnemyVariant[i] = 0;
            gLevelEnemyDesc[i] = 0;
        }
        id = gLevelEnemyIds[i];
        if (id == 0x1E) {
            found = 1;
        }
        if (id >= 0) {
            if (gLevelEnemyVariant[i] == 0) {
                gLevelEnemyVariant[i] = GetEnemySubtype(id);
            }
            if (gLevelEnemyVariant[i] <= 0) {
                ErrorPrintf("Enemy type %d has bad subtype %d", gLevelEnemyIds[i], gLevelEnemyVariant[i]);
            }
        }
    }
    for (i = 0; i < 8; i++) {
        gEnemyTypeToId[i] = -1;
    }
    for (i = 0; i < 8; i++) {
        type = gLevelEnemyVariant[i];
        if (type < 6) {
            gEnemyTypeToId[type] = gLevelEnemyIds[i];
        }
    }
    if (gGameOptions[2] < 2) {
        for (i = 0; i < 8; i++) {
            if (gLevelEnemyVariant[i] == 2) {
                gLevelEnemyVariant[i] = 4;
            } else if (gLevelEnemyIds[i] >= 0 && gLevelEnemyIds[i] < 0x1C) {
                gLevelEnemyIds[i] = -1;
            } else {
                gLevelEnemyIds[i] = -1;
            }
        }
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_80057978.c ===== */
#pragma push
/* Functions from 0x80057978 to 0x80057B30, found by decomp-toolkit. */
#include "common.h"

s32 GetEnemySubtype(u32 arg0) {
    s32 r = 0;
    switch (arg0) {
    case 0: case 3: case 6: case 9: case 12: case 15: case 18: case 21: case 22:
        r = 1;
        break;
    case 1: case 4: case 7: case 10: case 13: case 19: case 23:
        r = 3;
        break;
    case 2: case 5: case 8: case 11: case 14: case 16: case 17: case 20: case 24: case 25: case 27:
        r = 4;
        break;
    case 29: case 33:
        r = 5;
        break;
    case 30:
        r = 6;
        break;
    case 31:
        r = 7;
        break;
    case 32:
        r = 8;
        break;
    case 34: case 35: case 36: case 37: case 38: case 39: case 40: case 41: case 42: case 43: case 44:
        r = 9;
        break;
    }
    return r;
}

s32 InLevel(char *arg0) {
    level_data *p = gCurLevel;
    if (p->name[0] == arg0[0] && (p->name[1] == 0 || p->name[1] == arg0[1]) &&
        (p->name[2] == 0 || p->name[2] == arg0[2]) && (p->name[3] == 0 || p->name[3] == arg0[3])) {
        return 1;
    }
    return 0;
}

char LevelLetter(s32 arg0) {
    char c;

    if (sCurWorldIndex < 0) {
        c = 'A';
    } else {
        c = sWorldDataTypes[sCurWorldIndex].name[0xB];
    }
    if (c == 'T' && arg0 == 0) {
        c = 'G';
    }
    return c;
}

char *LevelItemDesc(void) {
    return gCurLevel->name;
}

char *WorldItemDesc(void) {
    return gWorldData->wavename;
}

#pragma optimize_for_size on
char *LevelEnemyDesc(s32 arg0) {
    s32 i;

    for (i = 0; i < 8; i++) {
        if (arg0 == gLevelEnemyIds[i] && gLevelEnemyDesc[i] != NULL && ((char *)gLevelEnemyDesc[i])[0x10] != 0) {
            return (char *)gLevelEnemyDesc[i] + 0x10;
        }
    }
    return gWorldData->wavename;
}
#pragma pop

/* ===== auto/text_80057B30.c ===== */
#pragma push

#pragma optimize_for_size on
s32 FindWave(s8 *str) {
    s32 id = -1;
    s32 i;
    s8 c = toupper(str[0]);

    for (i = 0; i < 14; i++) {
        if (c == sWorldDataTypes[i].name[0xB]) {
            id = sWorldDataTypes[i].type;
            break;
        }
    }
    if (id < 0) {
        return -1;
    }
    return (id << 8) | ((str[1] - '1') & 0xFF);
}
#pragma pop

/* ===== auto/text_80057BC8.c ===== */
#pragma push
/* Functions from 0x80057BC8 to 0x80057C14, found by decomp-toolkit. */
#include "common.h"
#pragma optimize_for_size on
s32 WorldNumLevels(s32 arg0) {
    s32 i;

    for (i = 0; i < 14; i++) {
        if (arg0 == sWorldDataTypes[i].type) {
            break;
        }
    }
    return sWorldDataTypes[i].list.nlevels;
}
#pragma pop

/* ===== auto/text_80057C14.c ===== */
#pragma push
#pragma optimize_for_size on
s32 NextAttractWave(s32 arg0) {
    s32 bank = arg0 >> 8;
    s32 id;
    s32 i;
    s32 startj;
    s32 j;

    for (j = 0; (u32)j < 14; j++) {
        if (bank == sWorldDataTypes[j].type) {
            break;
        }
    }
    if ((u32)j == 14) {
        j = 0;
    }
again:
    startj = j;
    do {
        if ((u32)++j >= 14) {
            j = 0;
        }
    } while (sWorldDataTypes[j].exists == 0 && j != startj);
    i = sWorldDataTypes[j].list.attlevel;
    bank = sWorldDataTypes[j].type;
    if (i >= sWorldDataTypes[j].list.nlevels) {
        i = 0;
    }
    id = (bank << 8) | (u8)i;
    ResolveWorldData(id);
    if (!(gControllerButtons & 0x10)) {
        s32 n = sWorldDataTypes[j].list.nlevels;
        level_data *ents = gWorldData->levels;
        s32 start = i;

        while (!(ents[i].enabled & 2)) {
            if (++i >= n) {
                i = 0;
            }
            if (i == start) {
                break;
            }
        }
        if (!(ents[i].enabled & 2)) {
            goto again;
        }
    }
    id = (bank << 8) | (u8)i;
    ResolveWorldData(id);
    if (++i >= sWorldDataTypes[j].list.nlevels) {
        i = 0;
    }
    sWorldDataTypes[j].list.attlevel = i;
    return id;
}
#pragma pop

/* ===== auto/text_80057D94.c ===== */
#pragma push
/* Functions from 0x80057D94 to 0x80057F44, found by decomp-toolkit. */
#include "common.h"


#pragma push
#pragma optimize_for_size on
s32 PrevWorldLevel(s32 mask) {
    s32 j = sCurWorldIndex;
    s32 i;
    s32 v;

    if (gWorldData == NULL) {
        return gGameOptions[9];
    }
    if (mask == -1) {
        i = -1;
    } else {
        i = gWorldData->curLevel - 1;
        if (mask != 0) {
            while (i >= 0 && !(mask & gWorldData->levels[i].enabled)) {
                i--;
            }
        }
    }
    if (i < 0) {
        i = 0;
        while (1) {
            if (--j < 0) {
                j = 13;
            }
            if (sWorldDataTypes[j].exists != 0 || j == sCurWorldIndex) {
                break;
            }
        }
        v = sWorldDataTypes[j].list.nlevels;
        if (v >= 0) {
            i = v - 1;
        }
    }
    return (sWorldDataTypes[j].type << 8) | (i & 0xFF);
}
#pragma pop

#pragma optimize_for_size on
s32 NextWorldLevel(s32 mask) {
    s32 j = sCurWorldIndex;
    s32 i;

    if (gWorldData == NULL) {
        return gGameOptions[9];
    }
    if (mask == -1) {
        i = 99;
    } else {
        i = gWorldData->curLevel + 1;
        if (mask != 0) {
            while (i < gWorldData->numLevels && !(mask & gWorldData->levels[i].enabled)) {
                i++;
            }
        }
    }
    if (i >= gWorldData->numLevels) {
        i = 0;
        while (1) {
            if ((u32)++j >= 14) {
                j = 0;
            }
            if (sWorldDataTypes[j].exists != 0 || j == sCurWorldIndex) {
                break;
            }
        }
    }
    return (sWorldDataTypes[j].type << 8) | (i & 0xFF);
}
#pragma pop

/* ===== auto/text_80057F44.c ===== */
#pragma push
#pragma optimize_for_size on
#pragma optimize_for_size on
s32 LoadValidWave(s32 arg0, s32 arg1) {
    s32 result;
    u32 i;
    s32 id;
    while (1) {
        result = arg0 & 0xFF;
        if (sCurWorldType != (id = arg0 >> 8)) {
            for (i = 0; i < 14; i++) {
                if (id == sWorldDataTypes[i].type && sWorldDataTypes[i].exists != 0) break;
            }
            if (i == 14) {
                for (i = 0; i < 14; i++) {
                    if (sWorldDataTypes[i].exists != 0) { id = sWorldDataTypes[i].type; break; }
                }
            }
            if (i == 14) {
                FatalError("No valid worlds", 0x800000);
            }
        } else if (gWorldData != 0) {
            if (result >= gWorldData->numLevels) result = 0;
        } else {
            result = 0;
        }
        result = (id << 8) | (u8)result;
        ResolveWorldData(result);
        if (arg1 != 0 && !(gCurLevel->enabled & arg1)) {
            arg0 = NextWorldLevel(arg1);
            continue;
        }
        return result;
    }
}
#pragma pop

/* ===== auto/text_80058078.c ===== */
#pragma push
#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

static inline u32 SwapU32(u32 src) {
    u32 val;
    u8 *s = (u8 *)&src;
    u8 *d = (u8 *)&val;

    d[0] = s[3];
    d[1] = s[2];
    d[2] = s[1];
    d[3] = s[0];
    return val;
}

static inline u16 SwapU16(u16 src) {
    u8 *s = (u8 *)&src;
    return s[0] | (s[1] << 8);
}

static inline f32 SwapF32(f32 f) {
    u32 r = SwapU32(*(u32 *)&f);
    return *(f32 *)&r;
}

#pragma optimize_for_size on
void ResolveWorldData(s32 idx) {
    s32 id;
    WorldType *level;
    s32 i;
    s32 sub;

    if (idx >= 0) {
        sub = idx & 0xFF;
        if (sCurWorldType != (id = idx >> 8)) {
            for (i = 0; i < 14u; i++) {
                level = &sWorldDataTypes[i];
                if (id == level->type) {
                    if (level->exists != 0) {
                        void *table = world_data_wad;
                        u8 ok = MBSetupWad(table, sWorldDataBufs[i]);

                        gWorldData = MBGetFromWad(table, TAG("WRLD"), &world_data_idx);
                        if (ok) {
                            gWorldData->type = SwapU32(gWorldData->type);
                            gWorldData->bosskey = SwapU16(gWorldData->bosskey);
                            gWorldData->curLevel = SwapU16(gWorldData->curLevel);
                            gWorldData->numLevels = SwapU16(gWorldData->numLevels);
                            gWorldData->numSounds = SwapU16(gWorldData->numSounds);
                        }
                        if (world_data_idx == 0) {
                            FatalErrorf("Worlddata with no worlds: %d", i);
                        }
                        gWorldData->levels = MBGetFromWad(table, TAG("LEVL"), NULL);
                        gWorldData->enemies = MBGetFromWad(table, TAG("ENMY"), NULL);
                        gWorldData->cameras = MBGetFromWad(table, TAG("CAMS"), NULL);
                        gWorldData->audio = MBGetFromWad(table, TAG("AUDS"), NULL);
                        gWorldData->sounds = MBGetFromWad(table, TAG("SNDS"), NULL);
                        gWorldData->maps = MBGetFromWad(table, TAG("MAPS"), NULL);
                        gWorldData->bosscams = MBGetFromWad(table, TAG("BCAM"), NULL);
                        sCurWorldType = id;
                        sCurWorldIndex = i;
                        if (ok) {
                            s32 n;
                            s32 j;
                            s32 k;
                            s32 count;

                            for (n = 0; n < gWorldData->numLevels; n++) {
                                level_data *a = &gWorldData->levels[n];

                                a->camera = (struct camera_data *)SwapU32((u32)a->camera);
                                a->audio = (struct audio_data *)SwapU32((u32)a->audio);
                                a->mapdata = (struct map_data *)SwapU32((u32)a->mapdata);
                                a->bosscam = (struct bosscam_data *)SwapU32((u32)a->bosscam);
                                a->flags = SwapU32(a->flags);
                                a->enabled = SwapU16(a->enabled);
                                a->setup = SwapU16(a->setup);
                                a->wavetime = SwapU16(a->wavetime);
                                a->dummy = SwapU16(a->dummy);
                                a->bosstype = SwapU32(a->bosstype);
                                a->earlyenemies = SwapU32(a->earlyenemies);
                                a->camidx = SwapU16(a->camidx);
                                a->audidx = SwapU16(a->audidx);
                                a->bosscamidx = SwapU16(a->bosscamidx);
                                a->maxenemies = SwapU16(a->maxenemies);
                                a->rune = SwapU16(a->rune);
                                a->legend = SwapU16(a->legend);
                                a->musicvol = SwapF32(a->musicvol);
                                a->soundvol = SwapF32(a->soundvol);
                                a->plevel = SwapF32(a->plevel);
                                a->xpmul = SwapF32(a->xpmul);
                                a->damagemul = SwapF32(a->damagemul);
                                a->difficulty = SwapF32(a->difficulty);
                                a->ene_health = SwapF32(a->ene_health);
                                a->ene_speed = SwapF32(a->ene_speed);
                                a->ene_visrad = SwapF32(a->ene_visrad);
                                a->ene_attack = SwapF32(a->ene_attack);
                                a->ene_damage = SwapF32(a->ene_damage);
                                a->ene_mrate = SwapF32(a->ene_mrate);
                                a->ene_mspeed = SwapF32(a->ene_mspeed);
                                a->ene_macc = SwapF32(a->ene_macc);
                                a->gen_health = SwapF32(a->gen_health);
                                a->gen_rate = SwapF32(a->gen_rate);
                                a->gen_max = SwapF32(a->gen_max);
                                a->trap_rate = SwapF32(a->trap_rate);
                                a->trap_damage = SwapF32(a->trap_damage);
                                a->shop_maxgold = SwapU32(a->shop_maxgold);
                                a->shop_maxkills = SwapU32(a->shop_maxkills);
                                a->shop_maxexp = SwapU32(a->shop_maxexp);
                                a->ambient = SwapF32(a->ambient);
                                a->lightinten = SwapF32(a->lightinten);
                                a->mapidx = SwapU16(a->mapidx);
                                for (j = 0; j < 3; j++) {
                                    a->lightcolor_fp[j] = SwapF32(a->lightcolor_fp[j]);
                                    a->lightdir[j] = SwapF32(a->lightdir[j]);
                                }
                                for (j = 0; j < 6; j++) {
                                    a->enemytype[j] = SwapU16(a->enemytype[j]);
                                }
                                a->fog.intensity = SwapF32(a->fog.intensity);
                                a->fog.density = SwapF32(a->fog.density);
                                a->fog.min = SwapF32(a->fog.min);
                                a->fog.max = SwapF32(a->fog.max);
                                a->fog.nearw = SwapF32(a->fog.nearw);
                                a->fog.farw = SwapF32(a->fog.farw);
                            }
                            for (n = 0; n < gWorldData->numSounds; n++) {
                                sound_data *p = &gWorldData->sounds[n];

                                p->idx = SwapU32(p->idx);
                                p->vol = SwapU16(p->vol);
                                p->pri = SwapU16(p->pri);
                            }
                            count = ((u32)gWorldData->bosscams - (u32)gWorldData->enemies) / sizeof(enemy_data);
                            for (n = 0; n < count; n++) {
                                enemy_data *q = &gWorldData->enemies[n];

                                q->type = SwapU32(q->type);
                                q->subtype = SwapU32(q->subtype);
                            }
                            count = ((u32)gWorldData->sounds - (u32)gWorldData->cameras) / sizeof(struct camera_data);
                            for (n = 0; n < count; n++) {
                                struct camera_data *r = &gWorldData->cameras[n];

                                r->dir = SwapU16(r->dir);
                                r->pitch_dir = SwapU16(r->pitch_dir);
                                r->dp = SwapF32(r->dp);
                                r->minpitch = SwapF32(r->minpitch);
                                r->attcam = SwapU16(r->attcam);
                                r->att_data = SwapF32(r->att_data);
                                r->minrad = SwapF32(r->minrad);
                                r->maxrad = SwapF32(r->maxrad);
                                r->enemax = SwapU16(r->enemax);
                                r->special_radius = SwapU16(r->special_radius);
                                r->maxpitch = SwapF32(r->maxpitch);
                                r->pitchsub = SwapF32(r->pitchsub);
                                r->pitchmul = SwapF32(r->pitchmul);
                                r->pitchadd = SwapF32(r->pitchadd);
                                r->distmuladd = SwapF32(r->distmuladd);
                                r->distmulfac = SwapF32(r->distmulfac);
                                r->distmulmin = SwapF32(r->distmulmin);
                                r->distmulmax = SwapF32(r->distmulmax);
                                r->smooth = SwapF32(r->smooth);
                                r->minyaw = SwapF32(r->minyaw);
                                r->maxyaw = SwapF32(r->maxyaw);
                                r->bossminrad = SwapF32(r->bossminrad);
                                r->bossmaxrad = SwapF32(r->bossmaxrad);
                                for (j = 0; j < 3; j++) {
                                    r->min[j] = SwapF32(r->min[j]);
                                    r->max[j] = SwapF32(r->max[j]);
                                }
                            }
                            count = ((u32)gWorldData->maps - (u32)gWorldData->audio) / sizeof(struct audio_data);
                            for (n = 0; n < count; n++) {
                                struct audio_data *s = &gWorldData->audio[n];

                                s->entersnd = SwapU16(s->entersnd);
                                s->hitsnd = SwapU16(s->hitsnd);
                                s->namesnd = SwapU32(s->namesnd);
                                s->nareas = SwapU16(s->nareas);
                                s->stereo = SwapU16(s->stereo);
                                for (j = 0; j < 8; j++) {
                                    s->nparts[j] = SwapU16(s->nparts[j]);
                                }
                            }
                            count = ((u32)gWorldData->levels - (u32)gWorldData->maps) / sizeof(struct map_data);
                            for (n = 0; n < count; n++) {
                                struct map_data *t = &gWorldData->maps[n];

                                for (j = 0; j < 2; j++) {
                                    t->offset[j] = SwapF32(t->offset[j]);
                                }
                                for (j = 0; j < 8; j++) {
                                    for (k = 0; k < 2; k++) {
                                        t->dash[j][k] = SwapF32(t->dash[j][k]);
                                    }
                                }
                            }
                            count = ((u32)gWorldData->cameras - (u32)gWorldData->bosscams) / sizeof(struct bosscam_data);
                            for (n = 0; n < count; n++) {
                                struct bosscam_data *u = &gWorldData->bosscams[n];

                                u->flags = SwapU32(u->flags);
                                u->maxyaw = SwapF32(u->maxyaw);
                                u->cosmaxyaw = SwapF32(u->cosmaxyaw);
                                u->mindist = SwapF32(u->mindist);
                                u->minpdist = SwapF32(u->minpdist);
                                u->maxdist = SwapF32(u->maxdist);
                                u->maxpdist = SwapF32(u->maxpdist);
                                u->minpitch = SwapF32(u->minpitch);
                                u->maxpitch = SwapF32(u->maxpitch);
                                for (j = 0; j < 3; j++) {
                                    u->minattn[j] = SwapF32(u->minattn[j]);
                                    u->maxattn[j] = SwapF32(u->maxattn[j]);
                                    u->keyattn[j] = SwapF32(u->keyattn[j]);
                                    u->wizattn[j] = SwapF32(u->wizattn[j]);
                                }
                            }
                        }
                        if (sWorldDataTypes[i].list.nlevels < 0) {
                            sWorldDataTypes[i].list.nlevels = gWorldData->numLevels;
                        }
                        ResolveWorldDataPointers();
                        gLevelPowerups = level->list.powerups;
                        break;
                    }
                    FatalErrorf("No world data: %s", level->name);
                }
            }
            if (i == 14u) {
                FatalErrorf("No world data type %d", id);
            }
        }
        if (sub < 0 || sub >= gWorldData->numLevels) {
            sub = 0;
        }
        gWorldData->curLevel = (s16)sub;
        gCurLevel = &gWorldData->levels[sub];
        gCurLevelIdx = sub;
        sub++;
        gCurWorldIdx = id;
        gInWorld12 = id == 0xC;
        sLastWorldLevel = idx;
        gBossType = gCurLevel->bosstype;
        while (sub < gWorldData->numLevels && !((s16)gWorldData->levels[sub].enabled & 1)) {
            sub++;
        }
        if (sub < gWorldData->numLevels) {
            gNextLevel = &gWorldData->levels[sub];
        }
        gItemBodyHiMax = gItemBodyLoMax = 9;
    }
}
#pragma pop

/* ===== auto/text_80059CB4.c ===== */
#pragma push
#pragma optimize_for_size on
void ResolveWorldDataPointers(void) {
    level_data *e;
    sound_data *e2;
    s32 i;
    f32 def;
    f32 scale;
    char buf[0x10];

    if (gWorldData->cameras == NULL) {
        FatalErrorf("World Data %s has no cameras", buf);
    }
    if (gWorldData->audio == NULL) {
        FatalErrorf("World Data %s has no audio", buf);
    }
    sCurLevelHasCameras = -1;
    for (i = 0; i < gWorldData->numLevels; i++) {
        e = &gWorldData->levels[i];
        if (e->camidx < 0) {
            e->camidx = 0;
        }
        e->camera = &gWorldData->cameras[e->camidx];
        if (e->bosscamidx < 0) {
            e->bosscam = NULL;
        } else {
            e->bosscam = &gWorldData->bosscams[e->bosscamidx];
        }
        if (e->audidx < 0) {
            e->audidx = 0;
        }
        e->audio = &gWorldData->audio[e->audidx];
        if (e->mapidx < 0) {
            e->mapdata = NULL;
        } else {
            e->mapdata = &gWorldData->maps[e->mapidx];
        }
        if (e->enabled != 0 && sCurLevelHasCameras < 0) {
            sCurLevelHasCameras = i;
        }
        if (e->enabled != 0 && gCurWorldIdx != 12) {
            sprintf(buf, "S_%sNAME", e->name);
            e->audio->namesnd = AudioFindSound(buf, 0, 1);
        } else {
            e->audio->namesnd = -1;
        }
        e->flags &= ~1;
        if (e->setup == 0) {
            e->setup = 1;
            if (0.0 == e->difficulty) {
                e->difficulty = 1.0f;
            }
            def = e->difficulty;
            if (0.0 == e->ene_health) {
                e->ene_health = def;
            }
            if (0.0 == e->ene_speed) {
                e->ene_speed = def;
            }
            if (0.0 == e->ene_visrad) {
                e->ene_visrad = def;
            }
            if (0.0 == e->ene_attack) {
                e->ene_attack = def;
            }
            if (0.0 == e->ene_damage) {
                e->ene_damage = def;
            }
            if (0.0 == e->ene_mrate) {
                e->ene_mrate = def;
            }
            if (0.0 == e->ene_mspeed) {
                e->ene_mspeed = 1.0f;
            }
            if (0.0 == e->ene_macc) {
                e->ene_macc = def;
            }
            if (0.0 == e->gen_health) {
                e->gen_health = def;
            }
            if (0.0 == e->gen_rate) {
                e->gen_rate = def;
            }
            if (0.0 == e->gen_max) {
                e->gen_max = def;
            }
            if (0.0 == e->trap_rate) {
                e->trap_rate = def;
            }
            if (0.0 == e->trap_damage) {
                e->trap_damage = def;
            }
            scale = diff_mul_tab[optionsAudioAndPrefs30[5]];
            e->difficulty *= scale;
            e->ene_speed *= scale;
            e->ene_visrad *= scale;
            e->ene_attack *= scale;
            e->ene_mrate *= scale;
            e->ene_macc *= scale;
            e->gen_rate *= scale;
            e->gen_max *= scale;
            e->trap_rate *= scale;
            e->trap_damage *= scale;
            e->ene_attack = 1.0f / e->ene_attack;
            e->ene_macc = 1.0f / e->ene_macc;
            e->ene_mrate = 1.0f / e->ene_mrate;
            e->trap_rate = 1.0f / e->trap_rate;
        }
    }
    for (i = 0; i < gWorldData->numSounds; i++) {
        e2 = &gWorldData->sounds[i];
        e2->idx = AudioFindSound(e2, 0, 1);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_8005A098.c ===== */
#pragma push
#pragma opt_propagation off
#pragma opt_strength_reduction off
void LoadWorldData(void) {
    u32 i;
    WorldType *e;
    s32 size;

    for (i = 0; i < 14; i++) {
        e = &sWorldDataTypes[i];
        sprintf(sBuf, "%s.wad", e->name);
        if (FileExists("wdata", sBuf) != 0) {
            size = FileSize("wdata", sBuf);
            e->exists = 1;
            if (sFirstWorldId < 0) {
                sFirstWorldId = e->type << 8;
            }
            if (sWorldDataBufs[i] == NULL) {
                sWorldDataBufs[i] = AllocMem(size);
            }
            MLMReadFile("wdata", sBuf, size, sWorldDataBufs[i]);
        } else {
            ErrorPrintf("No world data file: %s", sBuf);
            sWorldDataBufs[i] = NULL;
        }
    }
    sCurWorldType = -1;
    sCurWorldIndex = -1;
    gCurWorldIdx = -1;
    gCurLevelIdx = -1;
    sCurLevelHasCameras = -1;
    gWorldData = 0;
    gCurLevel = 0;
    gGameOptions[9] = LoadValidWave(gGameOptions[9], 1);
    sWorldDataConst = 0xD00;
}
#pragma opt_strength_reduction reset
#pragma pop

/* this file's .sbss (0x80344838..0x803448E0), defined after the code and in
 * reverse address order (MWCC allocates .sbss in reverse order of definition) */
s32 gCurWorldIdx;
s32 gCurLevelIdx;
s32 gLoadedWorld;
s32 gLoadedLevel;
s32 gLastRealmWorld;
s32 gLastRealmLevel;
s32 sCurLevelHasCameras;
s32 gNumType7Items;
s32 gInWorld12;
s32 gNextLevelWorld;
s32 gNextLevelLevel;
s32 gLevelBeatenWorld;
s32 gLevelBeatenLevel;
s32 gItemBodyLoMax;
s32 gItemBodyHiMax;
s32 gBossRuneState;
f32 gBossRuneTime;
s32 gBossRuneEffect;
s32 gBossRuneBeamEffect;
s32 gEnemiesEnabled;
void * gLevelPowerups;
s32 lbl_80344884;
f32 gWorldFloorMinY;
s32 world_data_idx;
FileInfoView * load_model_read;
s32 load_model_time;
s32 enemy_typeidx;
s32 fog_fadein_color;
s32 did_fog_init;
f32 WorldEndTime;
f32 WorldStartTime;
s32 item_mem_size;
s32 weap_mem_size;
s32 other_mem_size;
s32 print_world_mem_sizes;
s32 lightning_num;
s32 sWorldDataConst;
s32 sCurWorldIndex;
level_data * gNextLevel;
level_data * gCurLevel;
world_data * gWorldData;
