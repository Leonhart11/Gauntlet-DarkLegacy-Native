/* Writable build-version text "3.5" (.data 0x80126A98, 4 bytes; the next 4
 * bytes of the split are alignment, not data). Read by main.c (boot printf),
 * attract.c do_credits and ml_error.c. GUESS: the Xbox unit VERSION.OBJ and a
 * char[4] Version there; functions_by_module.txt and misc.h do not list them. */
#include "game/sys/version.h"

char Version[] = "3.5";
