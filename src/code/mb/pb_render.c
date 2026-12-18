/* code/mb/pb_render.c, .text 0x800C6960-0x800C698C: the pb render module's global block and the
 * pbResetRender/pbInitRender setters of pbg->render_p (Xbox PB_RENDER.OBJ, PS2 pb_render.c). */
#include "types.h"
#include "code/mb/pb_render.h"
#include "game/pbwindow.h"

s32 pb_global_render[2]; /* .sbss 0x803450B8 */

void pbResetRender(void) {
    PBGLOBAL *p = pbg;
    if (p->render_p == NULL) {
        p->render_p = &pb_global_render;
    }
}

void pbInitRender(void) {
    pbg->render_p = &pb_global_render;
}
