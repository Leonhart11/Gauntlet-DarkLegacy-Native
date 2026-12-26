/* Linux and Mac: included before pc_prelude.h in every file (build_unix.py). The few names of Windows' own C library
 * and compiler that the game's PC code uses without <windows.h>. */
#ifndef UNIX_PRELUDE_H
#define UNIX_PRELUDE_H
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <math.h>
/* these two are the C library's own here; pc_prelude.h makes the game's */
#define __fabs gdl_ppc_fabs
#define __abs gdl_ppc_abs
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _fileno fileno
#define _commit fsync
#define __declspec(x)
#define __stdcall
#define __cdecl
#ifdef __cplusplus
extern "C" {
#endif
void* _aligned_malloc(size_t size, size_t align);
void _aligned_free(void* p);
/* '\\' counts as '/', and a name that isn't there is looked up without regard to upper and lower case, as Windows does */
FILE* pc_unix_fopen(const char* path, const char* mode);
FILE* pc_unix_freopen(const char* path, const char* mode, FILE* f);
#ifdef __cplusplus
}
#endif
#define fopen pc_unix_fopen
#define freopen pc_unix_freopen
#endif
