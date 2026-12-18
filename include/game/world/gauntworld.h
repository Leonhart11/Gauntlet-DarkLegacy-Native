#ifndef GAME_WORLD_GAUNTWORLD_H
#define GAME_WORLD_GAUNTWORLD_H

#include "types.h"
#include "game/leveldata.h"
#include "game/worldobj.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- world data blob (world_data) ---- */
typedef struct enemy_data {
    s32 type;
    s32 subtype;
    u8 audname[8];
    u8 desc[8];
} enemy_data; /* Xbox enemy_data (0x18) */


typedef struct sound_data { /* Xbox sound_data (0x18) */
    char desc[0x10];
    s32 idx;
    s16 vol;
    s16 pri;
} sound_data;


/* Xbox struct audio_data (0x3C), field for field: a level's sound setup
 * (WAD chunk AUDS, level_data->audio); LoadWorldData swaps it, sounds.c
 * reads it. */
struct audio_data {
    /* 0x00 */ u8 bank[16];
    /* 0x10 */ s16 entersnd;
    /* 0x12 */ s16 hitsnd;
    /* 0x14 */ s32 namesnd;
    /* 0x18 */ char stream[16]; /* stream name/prefix */
    /* 0x28 */ s16 nareas;
    /* 0x2A */ s16 stereo;
    /* 0x2C */ s16 nparts[8];
}; /* size 0x3C */

/* struct map_data stays in gauntworld.c: auxscreen.c reads the record
 * through its own view (MapPosList). */
struct world_data {
    /* 0x00 */ s32 type;
    /* 0x04 */ char wavename[0x10];
    /* 0x14 */ u16 bosskey;
    /* 0x16 */ s16 curlevel;
    /* 0x18 */ s16 numlevels;
    /* 0x1A */ s16 numsounds;
    /* 0x1C */ struct level_data *levels;
    /* 0x20 */ enemy_data *enemies;
    /* 0x24 */ struct camera_data *cameras;
    /* 0x28 */ struct audio_data *audio;
    /* 0x2C */ sound_data *sounds;
    /* 0x30 */ struct map_data *maps;
    /* 0x34 */ struct bosscam_data *bosscams;
};

/* ---- world / level table (worlddatas) ---- */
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

extern s32 new_waves[0x3A];
extern WorldType worlddatas[14];
extern void * sWorldDataBufs[14];
extern f32 diff_mul_tab[3];
extern enemy_data * gLevelEnemyDesc[8];
extern s32 gLevelEnemyVariant[8];
extern s32 gEnemyTypeToId[8];
extern s32 gLevelEnemyIds[9];
extern f32 WorldStartTime;
extern f32 WorldEndTime;
extern f32 WldBtm;
extern f32 QuestItemTimer;
extern s32 world_data_type;
extern s32 first_wave;
extern s32 load_model_state;
extern s32 WorldHasGates;
extern s32 lightning_num;
extern s32 print_world_mem_sizes;
extern s32 other_mem_size;
extern s32 weap_mem_size;
extern s32 item_mem_size;
extern s32 did_fog_init;
extern s32 fog_fadein_color;
extern s32 enemy_typeidx;
extern s32 load_model_time;
extern s32 world_data_num;
extern s32 GargoyleState;
extern s32 start_enemyinfo;
extern s32 QuestWallSfx;
extern s32 QuestWeaponSfx;
extern s32 QuestItemState;
extern s32 MaxPotionsPerPlayer;
extern s32 MaxKeysPerPlayer;
extern s32 SecretWorld;
extern s32 LastLevelPlayed;
extern s32 LastWorldPlayed;
extern s32 PrevLevel;
extern s32 PrevWorld;
extern s32 FirstLevel;
extern s32 world_data_idx;
extern s32 CurWorld;
extern s32 CurLevel;
extern s32 TowerWave;
extern s32 PrevGameWorld;
extern s32 PrevGameLevel;
extern s32 LastFinishedWorld;
extern s32 LastFinishedLevel;
extern void * powerup_desc;
extern struct level_data * next_level_data;
extern struct level_data * level_data;
extern struct world_data * world_data;
void world_update(void);
struct fileinfo; /* MLFILE, game/sys/ml_mem.h */
void BGLoadFile(struct fileinfo *finfo);
void GetEnemyTypes(void);
void ResolveWorldData(void);
void DoWorldAnimation(void);
void PrintWorldMemSizes(void);
struct worldanim *FindWobjWanim(s32 wobj);
void WorldObjectExplode(worldobj *wobj, f32 *colp);
s32 WorldExplosion(f32 *pos);
s32 LoadGauntWorldDone(s32 p, s32 abort);
s32 LoadGauntWorldStart(s32 wave);
s32 GauntLoadWorld(s32 wld, s32 preload_model);
void GauntWorldInit(void);
s32 GetEnemySubtype(u32 type);
s32 InLevel(char *desc);
char LevelLetter(s32 testok);
char *LevelItemDesc(void);
char *WorldItemDesc(void);
char *LevelEnemyDesc(s32 etype);
s32 FindWave(s8 *desc);
s32 WorldNumLevels(s32 type);
s32 NextAttractWave(s32 wave);
s32 PrevWorldLevel(s32 enabledonly);
s32 NextWorldLevel(s32 enabledonly);
s32 LoadValidWave(s32 wave, s32 enabledonly);
void LoadWorldData(s32 wave);
void GauntInitWorldData(void);

#ifdef __cplusplus
}
#endif

#endif
