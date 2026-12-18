/* code/mb/pb_geom.c, .text 0x800C33D0..0x800C33FC: the pb geom module's
 * global block and the pbResetGeom/pbInitGeom setters of pbg->geom_p
 * (Xbox PB_GEOM.OBJ, PS2 pb_geom.c). */
#include "types.h"
#include "code/mb/pb_geom.h"
#include "game/pbwindow.h"

u32 pb_global_geom; /* Xbox PBGLOBAL_GEOM: one dummy int */

/* pbResetGeom: point geom_p at pb_global_geom if unset. */
void pbResetGeom(void)
{
    PBGLOBAL* g = pbg;
    if (g->geom_p) {
        return;
    }
    g->geom_p = &pb_global_geom;
}

/* pbInitGeom: point geom_p at pb_global_geom. */
void pbInitGeom(void)
{
    pbg->geom_p = &pb_global_geom;
}
