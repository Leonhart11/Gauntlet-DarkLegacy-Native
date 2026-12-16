#ifndef GAME_WORLD_GAUNTWORLD_H
#define GAME_WORLD_GAUNTWORLD_H

#include "types.h"
#include "game/leveldata.h"
#include "game/worldobj.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- world data blob (gWorldData) ---- */
typedef struct enemy_data {
    s32 type;
    s32 subtype;
    u8 audname[0x10];
} enemy_data;


typedef struct sound_data {
    u8 desc[0x10];
    u32 idx;
    u16 vol;
    u16 pri;
} sound_data;


/* struct audio_data and struct map_data stay in gauntworld.c: sounds.c and
 * auxscreen.c read those records through their own views. */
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

extern s32 sWorldLevelTable[0x3A];
extern WorldType sWorldDataTypes[14];
extern void * sWorldDataBufs[14];
extern f32 diff_mul_tab[3];
extern enemy_data * gLevelEnemyDesc[8];
extern s32 gLevelEnemyVariant[8];
extern s32 gEnemyTypeToId[8];
extern s32 gLevelEnemyIds[9];
extern f32 WorldStartTime;
extern f32 WorldEndTime;
extern f32 gWorldFloorMinY;
extern f32 gBossRuneTime;
extern s32 sCurWorldType;
extern s32 sFirstWorldId;
extern s32 load_model_state;
extern s32 gNumType7Items;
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
extern s32 sCurLevelHasCameras;
extern s32 sCurWorldIndex;
extern s32 gCurWorldIdx;
extern s32 gCurLevelIdx;
extern s32 sWorldDataConst;
extern s32 gNextLevelWorld;
extern s32 gNextLevelLevel;
extern s32 gLevelBeatenWorld;
extern s32 gLevelBeatenLevel;
extern void * gLevelPowerups;
extern level_data * gNextLevel;
extern level_data * gCurLevel;
extern world_data * gWorldData;
/* load_model_read and BGLoadFile are left out: gauntworld.c types them
 * with its local views of MLFILE. */

void world_update(void);
void GetEnemyTypes(void);
void ResolveWorldDataPointers(void);
void DoWorldAnimation(void);
void PrintWorldMemSizes(void);
struct worldanim *FindWobjWanim(s32 arg0);
void WorldObjectExplode(WorldObj *arg0, f32 *arg1);
s32 WorldExplosion(f32 *arg0);
s32 LoadGauntWorldDone(s32 arg0, s32 arg1);
s32 LoadGauntWorldStart(s32 level);
s32 GauntLoadWorld(s32 arg0, s32 arg1);
void GauntWorldInit(void);
s32 GetEnemySubtype(u32 arg0);
s32 InLevel(char *arg0);
char LevelLetter(s32 arg0);
char *LevelItemDesc(void);
char *WorldItemDesc(void);
char *LevelEnemyDesc(s32 arg0);
s32 FindWave(s8 *str);
s32 WorldNumLevels(s32 arg0);
s32 NextAttractWave(s32 arg0);
s32 PrevWorldLevel(s32 mask);
s32 NextWorldLevel(s32 mask);
s32 LoadValidWave(s32 arg0, s32 arg1);
void ResolveWorldData(s32 idx);
void LoadWorldData(void);

#ifdef __cplusplus
}
#endif

#endif
