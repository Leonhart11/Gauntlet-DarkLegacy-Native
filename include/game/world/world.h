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
extern void* WorldHeader;
extern void* ColWorldHeader;
extern WorldObj* WorldBase;
extern WorldObj* ColWorldBase;
extern void* WorldRoot;
extern void* ColWorldRoot;
extern void* CurWorldRoot;
extern s32 world_mem_size;
extern s32 worldanim_mem_size;
extern s32 worldobj_mem_size;
extern float* WorldInitPos;
extern s32* WorldMBFlags;
extern s32 WorldDisplay;
extern s32 world_load_state;
/* world_finfo and atree_finfo (MLFILE *) are not declared here: only world.c
 * uses them, and critter.c, which includes this header, defines its own static
 * atree_finfo. */

/* worldanim (Xbox struct worldanim, 0x10): one keyframe-animated world object. */
struct worldanim {
    /* 0x00 */ s16   wobjidx;  /* index into gWorldInfo.wobjs                */
    /* 0x02 */ s16   nframes;  /* frame count                                */
    /* 0x04 */ u16   flags;    /* 0x8000 = seqinfo offset already relocated  */
    /* 0x06 */ s16   state;    /* bit 0 active, 1 reverse, 0x100 loop, 0x200 ping-pong */
    /* 0x08 */ f32   frame;    /* current frame position (advanced by 30*dt) */
    /* 0x0C */ void* seqinfo;  /* animseqinfo; kept little-endian, DoWorldAnimSub swaps on read */
};

WorldObj* InitWorldInfo(WorldInfo* winfo, void* whdr);
void* CreateWorldNode(WorldObj* wobj, WorldObj* parent);
WorldObj* FindWORLDOBJ(WorldObj* wobj, char* desc);
s32 DoWorldAnimSub(struct worldanim* wanim, void** animdata, u8* blocks);
struct mbnode* FindWorldAnimNode(f32* pos, f32 rad);
void InitWorlds(void);
void ResetWorlds(void* parent);
void NewWorld(void);
void WorldRestoreInitState(void);
void ToggleWorldDisplay(void);
s32 FinishLoadWorldAnim(void);
s32 StartLoadWorldAnim(void* dir);
s32 WorldLoadModelDone(void);
void WorldLoadModelStart(const char *dir);
s32 LoadWorldDone(s32 abort);
void BGLoadWorldFile(struct fileinfo* finfo);
s32 StartWorldLoad(char* dir);
WorldObj* FindWorldObject(char* desc);
u32 WorldObjGetAllFlags(WorldObj* wobj);
void NewWorldObject(WorldObj* root, WorldObj* wobj, void* parent);
s32 WorldPsysDeActivate(WorldObj* wobj);
s32 WorldPsysActivate(WorldObj* wobj);

#ifdef __cplusplus
}
#endif

#endif
