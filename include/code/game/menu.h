#ifndef CODE_GAME_MENU_H
#define CODE_GAME_MENU_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Debug menu flags (PS2 menu.c, Xbox MENU.OBJ). Its functions (GeneralMenu, ...) are not in
 * the GC build; only these two globals are. */
extern s32 menu_on;                 /* read by camera.c, items.c, player.c, shop.c, tower.c; no GC code writes it */
extern s32 RestartReq;              /* read by gamemain.c and attract.c */

#ifdef __cplusplus
}
#endif

#endif
