/* game/sys/dbmodes.c: .text 0x80042394..0x8004239C (Xbox DBMODES.OBJ). Both
 * hooks are empty (a blr each; on Xbox too, 1 byte each). GUESS: which is which
 * (identical bodies). Two hints agree: main.c calls this second one right after
 * PlayerControls (a check of the button input) and the first one before
 * MBEndFrame; and Xbox has Check then Do, while GC .text runs in reverse Xbox
 * order in btricol.c, dynobjgrid.c, tutorial.c and mostly world.c. */
#include "game/sys/dbmodes.h"

/* 0x80042394 */
void DoFingerLoModes(void) {}

/* 0x80042398 */
void CheckFingerLoModes(void) {}
