/* Included first in every file of the PC build (-include pc_prelude.h).
 * CodeWarrior accepted calls to undeclared C library functions and has a few PowerPC intrinsics; this gives
 * the PC compiler the same names. */
#ifndef PC_PRELUDE_H
#define PC_PRELUDE_H
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>
#include <stdio.h>
/* P32: a pointer that takes 4 bytes where it is stored, also in the 64-bit build (port/ptr32.py puts it on the game's
   pointers; port/ writes it by hand where it shares something with the game). Nothing in the 32-bit build, and in the one with
   8-byte pointers (PC_PTR8). */
#if defined(_WIN64) && !defined(PC_PTR8)
#undef __ptr32          /* mingw makes it empty */
#define P32 __ptr32
#ifdef __cplusplus
template <class T> static inline T* PcWide(T* __ptr32 p) { return p; }
#endif
#else
#define P32
#endif

/* the game brings its own rand/srand (pb_utils.c) and sprintf/vsprintf (vsprintf.c); keep them apart from the C library's */
#define rand gdl_rand
#define srand gdl_srand
#define sprintf gdl_sprintf
#define vsprintf gdl_vsprintf
#define round gdl_round /* vsprintf.c's helper, not the C library's round */
/* the game's own float maths (controls.c's sqrtf and per-file inline copies), apart from math.h's */
#define sqrtf gdl_sqrtf
#define sinf gdl_sinf
#define cosf gdl_cosf
#define atan2f gdl_atan2f
/* the game's sin/cos/atan/atan2 are the float versions of its own C library (MSL trigf.c, atanf.c, game/libc.h),
   not math.h's double ones: on x86 a float argument to a double function arrives as garbage */
#define sin pc_sin_f32
#define cos pc_cos_f32
#define atan pc_atan_f32
#define atan2 pc_atan2_f32
#ifdef __cplusplus
extern "C" {
#endif
static inline float pc_sin_f32(float x) { return __builtin_sinf(x); }
static inline float pc_cos_f32(float x) { return __builtin_cosf(x); }
static inline float pc_atan_f32(float x) { return __builtin_atanf(x); }
static inline float pc_atan2_f32(float y, float x) { return __builtin_atan2f(y, x); }
#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif
/* PowerPC intrinsics of CodeWarrior */
static inline double __frsqrte(double x) { return 1.0 / sqrt(x); }   /* the hardware gives an estimate; the game refines it */
static inline double __fabs(double x) { return fabs(x); }
static inline int __abs(int x) { return x < 0 ? -x : x; }
#ifdef __cplusplus
}
#endif
#endif
