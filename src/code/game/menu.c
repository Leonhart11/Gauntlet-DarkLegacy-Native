/* code/game/menu.c: .sbss 0x80344A28-0x80344A30 only.
 *
 * PS2 menu.c and Xbox MENU.OBJ: the debug menu (GeneralMenu and its MenuOptions table).
 * The GC build keeps only these two globals; the functions and the rest of the data are
 * not in the DOL. Link order (memcard < menu < message) places it here. */
#include "types.h"
#include "code/game/menu.h"

/* MWCC allocates .sbss in reverse order of definition: menu_on 0x80344A28, RestartReq
 * 0x80344A2C. PS2 menu.c lists them the other way round; swapping them here fails. */
s32 RestartReq;
s32 menu_on;                        /* PS2 write_health_and_items tests it; no GC code sets it */
