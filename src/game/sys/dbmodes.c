/* game/sys/dbmodes.c: .text 0x80042394..0x8004239C (Xbox DBMODES.OBJ). Both
 * hooks are empty (a blr each; on Xbox too, 1 byte each). GUESS: which is which.
 * The bodies are identical; the names follow main.c's call sites
 * (CheckFingerLoModes after PlayerControls, DoFingerLoModes before
 * MBEndFrame). Xbox has them in the other order (Check, then Do). */
#include "game/sys/dbmodes.h"

/* 0x80042394 */
void DoFingerLoModes(void) {}

/* 0x80042398 */
void CheckFingerLoModes(void) {}
