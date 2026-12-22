#ifndef GAME_LIBC_H
#define GAME_LIBC_H

/*
 * C library, math and MWCC intrinsic functions as the game code calls them.
 * The game does not include MSL's headers: sin, cos and atan2 take and
 * return float here (MSL math.h has double), and the float prototypes are
 * what the code was compiled against; the MSL ones change the calls.
 */

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef PLATFORM_PC
/* PC version: the C library's own declarations (port/include/pc_prelude.h) */
#else
f32 sin(f32 x);
f32 cos(f32 x);
f32 atan2(f32 y, f32 x);
f32 acosf(f32 x);
f32 floorf(f32 x);
f64 sqrt(f64 x);
f64 tan(f64 x);
int abs(int x);

/* MWCC PowerPC intrinsics */
f64 __frsqrte(f64 x);
f64 __fabs(f64 x);

void *memset(void *dst, int value, size_t size);
void *memcpy(void *dst, const void *src, size_t size);
char *strcpy(char *dst, const char *src);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strncpy(char *dst, const char *src, size_t n);
char *strcat(char *dst, const char *src);
char *strncat(char *dst, const char *src, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *s, const char *find);
int memcmp(const void *a, const void *b, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memchr(const void *s, int c, size_t n);
void *bsearch(const void *key, const void *base, size_t num, size_t size,
              int (*cmp)(const void *, const void *));
int printf(const char *fmt, ...);
s32 toupper(s32 c);
#endif

#ifdef __cplusplus
}
#endif

#endif /* GAME_LIBC_H */
