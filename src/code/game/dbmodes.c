/* code/game/dbmodes.c: .text 0x80042394..0x8004239C (Xbox DBMODES.OBJ). Both
 * hooks are empty (a blr each); the PDB has CheckFingerLoModes then
 * DoFingerLoModes, both void() and 1 byte, and the retail XBE folds every
 * empty function into one address, so neither binary tells them apart. The
 * names are assigned by order: the GC functions run in reverse Xbox order in
 * the neighbouring units whose mapping is proven by body (dcs_ps2.c by request
 * number, intq.c, btricol.c, dynobjgrid.c, tutorial.c; all built without
 * deferred inlining, as this one). main.c calls the second one right after
 * PlayerControls (a check of the input) and the first before MBEndFrame. */
#include "code/game/dbmodes.h"

/* 0x80042394 */
void DoFingerLoModes(void) {}

/* 0x80042398 */
void CheckFingerLoModes(void) {}
