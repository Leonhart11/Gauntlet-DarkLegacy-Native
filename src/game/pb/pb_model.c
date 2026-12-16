/* game/pb/pb_model.c: 0x800C3880-0x800C38C0.
 * Xbox PB_MODEL.OBJ (pbInitModel/pbResetModel/pbCloseModel). Split out of
 * pb_objects.c along the Xbox module boundary; its .bss model table starts
 * 8-aligned after pb_mem.c's pool block. */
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
