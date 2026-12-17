#ifndef GAME_PB_PB_ATTRIBUTE_H
#define GAME_PB_PB_ATTRIBUTE_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared: pb_global_attribute (its type is local to pb_attribute.c),
 * pb_global_blit, sPbBlitOne and sPbLightZFar; no other file uses them. */
extern s32 seq;
extern u32 pb_global_diag[2];

s32 MBPosLightDelete(u32 id);
void MBPosLightDeleteAll(void);
void pbResetLights(void);
void pbNextTexPage(void);
s32 MBPosLightNew(f32* pos, f32* color, f32 radius, f32 atten);
void MBNoShadeMod(f32 scale, f32 ambient_add);
void MBLightmapMod(f32 scale, f32 ambient_add);
void pbResetAttribute(void);
void pbInitAttribute(void);
void pbResetBlit(void);
void pbInitBlit(void);
void pbDiagMenu(void);
void pbResetDiag(void);
void pbPageEnd(s32 framedone);
s32 pbGsSyncPath(s32 no_block, s32 timeout, const char *from);
void pbPathWait(s32 units, const char *from);
void pbDmaSchedule(s32 path, void *packet, s32 count);

#ifdef __cplusplus
}
#endif

#endif
