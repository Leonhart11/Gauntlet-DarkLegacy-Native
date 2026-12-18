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

f32 sin(f32 x);
f32 cos(f32 x);
f32 atan2(f32 y, f32 x);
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
s32 toupper(s32 c);

#ifdef __cplusplus
}
#endif

#endif /* GAME_LIBC_H */
