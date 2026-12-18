#ifndef GAME_PB_PB_OBJECTS_H
#define GAME_PB_PB_OBJECTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* odb, pb_obj_debug, pbObjTexSub, pbSendObjTexturesSub and pbDebugObjSStep use
 * types local to pb_objects.c. pbSendObjTextures takes the object node
 * through PBObject, pb_objects.c's view of mbnode; callers cast their
 * mbnode pointer. */
struct PBObject;

s32 pbDrawObject(f32 *mtx, struct PBObject *node, u32 *buffer);

extern char* pbobjstatStr[7];
extern s32 pb_win_setup_pending;
extern s32 pb_use_dma_scheduler_obj_safe;
extern s32 pb_do_poslights;

void pbObjectBsearch(void);
void printSelObj(void);
s32 pbSendObjTextures(struct PBObject *node);

#ifdef __cplusplus
}
#endif

#endif
