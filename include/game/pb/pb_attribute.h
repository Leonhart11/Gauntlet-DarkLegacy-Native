#ifndef GAME_PB_PB_ATTRIBUTE_H
#define GAME_PB_PB_ATTRIBUTE_H

#include "types.h"
/* Forwarding include: main.c, mb_blit.c and mb_objects.c take the pb_dma.c
 * prototypes from this header; remove once they include pb_dma.h. */
#include "game/pb/pb_dma.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Not declared: pb_global_attribute; no other file uses it. */
extern s32 seq;

s32 MBPosLightDelete(u32 id);
void MBPosLightDeleteAll(void);
void pbResetLights(void);
s32 MBPosLightNew(f32* pos, f32* color, f32 radius, f32 atten);
void MBNoShadeMod(f32 scale, f32 ambient_add);
void MBLightmapMod(f32 scale, f32 ambient_add);
void pbResetAttribute(void);
void pbInitAttribute(void);

#ifdef __cplusplus
}
#endif

#endif
