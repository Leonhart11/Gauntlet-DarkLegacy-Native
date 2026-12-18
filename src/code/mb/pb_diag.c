/* code/mb/pb_diag.c: .text 0x800C0FE4-0x800C1004 (Xbox PB_DIAG.OBJ, PS2
 * pb_diag.c): pbDiagMenu (a stub) and the default diag_p block. */

#include "types.h"
#include "code/mb/pb_diag.h"
#include "game/pbwindow.h"

u32 pb_global_diag[2];           /* default diag_p block (PBGLOBAL+0x28) */

void pbDiagMenu(void)
{
}

/* Install pb_global_diag if diag_p is unset. */
void pbResetDiag(void)
{
    PBGLOBAL* g = pbg;
    if (g->diag_p) {
        return;
    }
    g->diag_p = pb_global_diag;
}
