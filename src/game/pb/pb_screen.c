/* game/pb/pb_screen.c, .text 0x800C698C-0x800C69B8: the pb screen module's global block and the
 * pbResetScreen/pbInitScreen setters of pbg->screen_p (Xbox PB_SCREEN.OBJ, PS2 pb_screen.c). */
#include "types.h"
#include "game/pb/pb_screen.h"
#include "game/pbwindow.h"

s32 pb_global_screen[2]; /* .sbss 0x803450C0 */

void pbResetScreen(void) {
    PBGLOBAL *p = pbg;
    if (p->screen_p == NULL) {
        p->screen_p = &pb_global_screen;
    }
}

void pbInitScreen(void) {
    pbg->screen_p = &pb_global_screen;
}
