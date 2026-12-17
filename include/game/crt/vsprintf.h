#ifndef GAME_CRT_VSPRINTF_H
#define GAME_CRT_VSPRINTF_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's own printf formatter. A va_list is an array of one
 * struct __va_list_struct, which each file that uses one defines for itself. */
struct __va_list_struct;

int sprintf(char *str, const char *fmt, ...);
int vsprintf(char *buf, const char *fmt, struct __va_list_struct *args);

#ifdef __cplusplus
}
#endif

#endif
