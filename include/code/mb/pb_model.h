#ifndef CODE_MB_PB_MODEL_H
#define CODE_MB_PB_MODEL_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct MODELHEADER; /* code/mb/mb_model.h */

/* Xbox PBMODELINFO (0x10) and PBGLOBAL_MODEL: the loaded-model table. */
typedef struct PBMODELINFO {
    struct MODELHEADER *header;
    u32 geo_size;
    u32 tex_size;
    s32 unready;
} PBMODELINFO;

typedef struct PBGLOBAL_MODEL {
    s32 count;
    PBMODELINFO info[MAX_MODELS];
} PBGLOBAL_MODEL;

extern PBGLOBAL_MODEL pb_global_model;

void pbResetModel(void);
void pbInitModel(void);

#ifdef __cplusplus
}
#endif

#endif
