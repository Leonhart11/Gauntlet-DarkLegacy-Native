/* Writable build-version text "3.5" (.data 0x80126A98, 4 bytes; the next 4
 * bytes of the split are alignment, not data). Read by main.c (boot printf),
 * attract.c do_credits and ml_error.c. No Xbox counterpart: the Xbox lists
 * have no VERSION unit or Version object (ATTRACT.OBJ only has
 * did_show_version), so the file and variable names are descriptive, not
 * recovered. The game units' .data is in alphabetical object order, and this
 * one follows tutorial.c (Xbox TUTORIAL.OBJ), so its name sorts after
 * "tutorial". */
#include "code/game/version.h"

char Version[] = "3.5";
