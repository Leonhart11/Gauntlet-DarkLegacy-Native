#ifndef GAME_PB_PB_WINGLOBALS_H
#define GAME_PB_PB_WINGLOBALS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared: pb_global_attribute (its type is local to pb_winglobals.c),
 * pb_global_blit, sPbBlitOne and sPbLightZFar; no other file uses them. */
extern s32 pos_light_id;
extern u32 pb_global_diag[2];

s32 MBPosLightDelete(u32 sel);
void MBPosLightDeleteAll(void);
void pbResetLights(void);
void pbNextTexPage(void);
s32 MBPosLightNew(f32* a, f32* b, f32 c, f32 d);
void MBNoShadeMod(f32 a, f32 b);
void MBLightmapMod(f32 a, f32 b);
void pbResetAttribute(void);
void pbInitAttribute(void);
void pbResetBlit(void);
void pbInitBlit(void);
void pbDiagMenu(void);
void pbResetDiag(void);
void pbPageEnd(s32 unused);
s32 pbGsSyncPath(s32 unused, s32 flags, const char *data);
void pbPathWait(s32 code, const char *file);
void pbDmaSchedule(s32 path, void *packet, s32 count);

#ifdef __cplusplus
}
#endif

#endif
