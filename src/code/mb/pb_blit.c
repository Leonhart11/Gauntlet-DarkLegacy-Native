/* code/mb/pb_blit.c: .text 0x800C0F70-0x800C0FE4 (Xbox PB_BLIT.OBJ, PS2
 * pb_blit.c): the default blit_p block and its reset/init. */

#include "types.h"
#include "code/mb/pb_blit.h"
#include "code/mb/pb_frame.h"
#include "game/pbwindow.h"

PBGLOBAL_BLIT pb_global_blit;         /* default blit_p block */

/* Install pb_global_blit if blit_p is unset. */
void pbResetBlit(void)
{
    PBGLOBAL* g = pbg;
    if (g->blit_p) {
        return;
    }
    g->blit_p = &pb_global_blit;
}

/* Install pb_global_blit and set its defaults. */
void pbInitBlit(void)
{
    PBGLOBAL* g = pbg;
    g->blit_p = &pb_global_blit;
    g->blit_p->scale_x = 1.0f;
    g->blit_p->scale_y = 1.0f;
    g->blit_p->screen_left = 0x800;
    g->blit_p->screen_top = 0x800;
    g->blit_p->screen_width = pb_screen_width;
    g->blit_p->screen_height = pb_screen_height;
}
