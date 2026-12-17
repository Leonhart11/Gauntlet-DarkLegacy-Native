/* game/pb/pb_model.c: 0x800C3880-0x800C38C0 (Xbox PB_MODEL.OBJ: pbInitModel,
 * pbResetModel, pbCloseModel; pbCloseModel has no GC body). The .bss model table
 * (0x802C52D8, 0x158 bytes) directly follows pb_mem.c's pb_global_mem. */
#include "common.h"
#include "game/pb/pb_model.h"
#include "game/pbwindow.h"


PBGLOBAL_MODEL pb_global_model;

void pbResetModel(void) {
    PBGLOBAL *p = gWinGlobals;
    if (p->model_p == NULL) {
        p->model_p = &pb_global_model;
    }
}

void pbInitModel(void) {
    PBGLOBAL *p = gWinGlobals;
    p->model_p = &pb_global_model;
    p->model_p->count = 0;
}
