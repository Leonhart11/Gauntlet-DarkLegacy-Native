#ifndef GAME_SYS_VERSION_H
#define GAME_SYS_VERSION_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build version string "3.5" (Xbox: char[4] Version). Declared unsized:
 * with a known 4-byte size callers would address it as small data, which
 * the original code does not. */
extern char Version[];

#ifdef __cplusplus
}
#endif

#endif
