#ifndef GAME_PB_PB_MODEL_H
#define GAME_PB_PB_MODEL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox PBMODELINFO (0x10) and PBGLOBAL_MODEL: the loaded-model table. */
typedef struct PBMODELINFO {
    void *header;
    u32 geo_size;
    u32 tex_size;
    s32 unready;
} PBMODELINFO;

typedef struct PBModelTable {
    s32 count;
    PBMODELINFO info[21];
} PBModelTable;

extern PBModelTable pb_global_model;

void pbResetModel(void);
void pbInitModel(void);

#ifdef __cplusplus
}
#endif

#endif
