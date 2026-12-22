#ifndef CODE_MB_VSPRINTF_H
#define CODE_MB_VSPRINTF_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The game's own printf formatter. A va_list is an array of one
 * struct __va_list_struct (include/__va_arg.h). */
#ifdef PLATFORM_PC /* the C library's va_list (port/include/__va_arg.h) */
#include <stdarg.h>
int sprintf(char *str, const char *fmt, ...);
int vsprintf(char *outp, const char *fmt0, va_list ap);
#else
struct __va_list_struct;

int sprintf(char *str, const char *fmt, ...);
int vsprintf(char *outp, const char *fmt0, struct __va_list_struct *ap);
#endif

#ifdef __cplusplus
}
#endif

#endif
