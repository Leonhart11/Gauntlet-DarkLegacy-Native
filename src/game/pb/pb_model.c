/* game/pb/pb_model.c: 0x800C3880-0x800C38C0.
 * Xbox PB_MODEL.OBJ (pbInitModel/pbResetModel/pbCloseModel). Split out of
 * pb_objects.c along the Xbox module boundary; its .bss model table starts
 * 8-aligned after pb_mem.c's pool block. */
#include "common.h"
#include "game/pb/pb_model.h"

typedef struct PBGlobal {
    u8 pad0[0x30];
    PBModelTable *model_p;
} PBGlobal;

/* This file's own view of *gWinGlobals; the shared one is PBWINGLOBALS in game/pbwindow.h. */
extern PBGlobal *gWinGlobals;

PBModelTable pb_global_model;

void pbResetModel(void) {
    PBGlobal *p = gWinGlobals;
    if (p->model_p == NULL) {
        p->model_p = &pb_global_model;
    }
}

void pbInitModel(void) {
    PBGlobal *p = gWinGlobals;
    p->model_p = &pb_global_model;
    p->model_p->count = 0;
}
