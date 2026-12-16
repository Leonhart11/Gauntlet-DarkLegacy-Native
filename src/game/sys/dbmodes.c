/* game/sys/dbmodes.c: 0x80042394-0x8004239C. From sabishii-bit's Gauntlet decomp (game/sys/dbmodes.c), names mapped to this project's symbols. */
/* DBMODES.OBJ: these two hooks are genuinely empty in the retail game.
 * Xbox's module records and the named PS2 implementations identify them;
 * the earlier/later calls in main distinguish Check from Do. */
#include "game/sys/dbmodes.h"

/* 0x80042394 */
void DoFingerLoModes(void) {}

/* 0x80042398 */
void CheckFingerLoModes(void) {}
