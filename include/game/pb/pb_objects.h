#ifndef GAME_PB_PB_OBJECTS_H
#define GAME_PB_PB_OBJECTS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* odb, odb_p, pbObjTexSub, pbSendObjTexturesSub and pbDebugObjSStep use
 * types local to pb_objects.c. pbSendObjTextures takes the object node
 * through PBObject, pb_objects.c's view of mbnode; callers cast their
 * mbnode pointer. pbDrawObject(f32 *, PBObject *) is not declared here:
 * mb_objects.c calls it with a third argument, and a third parameter in
 * the definition moves its stack locals. */
struct PBObject;

extern char* pb_odb_state_names[7];
extern s32 pb_win_setup_pending;
extern s32 pb_obj_pos_lights_on;

void pbObjectBsearch(s32 model, s32 obj);
void printSelObj(s32 m0, s32 m1, s32 o0, s32 o1, s32 sub, s32 nsub, s32 tri, s32 ntri);
s32 pbSendObjTextures(struct PBObject *obj);

#ifdef __cplusplus
}
#endif

#endif
