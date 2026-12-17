#ifndef GAME_WORLD_WORLD_H
#define GAME_WORLD_WORLD_H

#include "types.h"
#include "game/worldinfo.h"
#include "game/worldobj.h"

#ifdef __cplusplus
extern "C" {
#endif

struct fileinfo; /* MLFILE, sys/ml_mem.h */

extern WorldInfo gWorldInfo;
extern s32 gWinPacketBase;
extern s32 gWinPacketEnd;
extern char gDmaNullPacket[4];
extern void* loaded_world;
extern void* loaded_colworld;
extern WorldObj* world_objects;
extern WorldObj* colworld_objects;
extern void* world_root0;
extern void* world_root1;
extern void* world_default_root;
extern s32 worldcol_mem_size;
extern s32 worldanim_mem_size;
extern s32 worldobj_mem_size;
extern float* world_init_pos;
extern s32* world_init_parents;
extern s32 WorldDisplay;
extern s32 world_load_state;
/* world_finfo and atree_finfo (MLFILE *) are not declared here: only world.c
 * uses them, and critter.c, which includes this header, defines its own static
 * atree_finfo. */

/* worldanim (Xbox struct worldanim, 0x10): one keyframe-animated world object. */
struct worldanim {
    /* 0x00 */ s16   objidx;   /* index into gWorldInfo.wobjs                */
    /* 0x02 */ s16   nframes;  /* frame count                                */
    /* 0x04 */ u16   fixed;    /* 0x8000 = data offset already relocated     */
    /* 0x06 */ s16   state;    /* bit 0 active, 1 reverse, 0x100 loop, 0x200 ping-pong */
    /* 0x08 */ f32   curframe; /* current frame position (advanced by 30*dt) */
    /* 0x0C */ void* data;     /* animseqinfo (Xbox seqinfo); kept little-endian, DoWorldAnimSub swaps on read */
};

WorldObj* InitWorldInfo(WorldInfo* wi, void* data);
void* NewWorldObject(WorldObj* obj, WorldObj* parent);
WorldObj* FindWorldObject(WorldObj* node, char* name);
s32 DoWorldAnimSub(struct worldanim* wa, void** panim, u8* animBase);
struct mbnode* FindWorldAnimNode(f32* point, f32 maxdist);
void ResetWorlds(void);
void NewWorld(void* parent);
void WorldSaveInitState(void);
void WorldRestoreInitState(void);
void ToggleWorldDisplay(void);
s32 FinishLoadWorldAnim(void);
s32 StartLoadWorldAnim(void* dir);
s32 WorldLoadModelStart(void);
void WorldLoadModelDone(const char *name);
s32 StartWorldLoad(s32 arg);
void BGLoadWorldFile(struct fileinfo* f);
s32 LoadWorldDone(char* name);
WorldObj* FindWORLDOBJ(char* name);
u32 WorldObjGetAllFlags(WorldObj* o);
void CreateWorldNode(WorldObj* base, WorldObj* obj, void* parent);
s32 WorldPsysDeActivate(WorldObj* o);
s32 WorldPsysActivate(WorldObj* obj);

#ifdef __cplusplus
}
#endif

#endif
