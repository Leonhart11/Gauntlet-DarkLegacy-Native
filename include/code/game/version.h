#ifndef CODE_GAME_VERSION_H
#define CODE_GAME_VERSION_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build version string "3.5" (version.c). Declared unsized: with a known
 * 4-byte size callers would address it as small data, which the original
 * code does not (tested: Version[4] changes main.dol). */
extern char Version[];

#ifdef __cplusplus
}
#endif

#endif
