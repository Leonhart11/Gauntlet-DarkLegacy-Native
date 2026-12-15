/* MSL/ansi_fp.c: 0x800E555C-0x800E5910. From sabishii-bit's Gauntlet decomp (MSL/ansi_fp.c), names mapped to this project's symbols. */
/* ---- from ansi_fp.h ---- */
#ifndef _ANSI_FP
#define _ANSI_FP

#define SIGDIGLEN 36

typedef struct decimal {
    char sign;
    char unk1;
    short exp;
    struct {
        unsigned char length;
        unsigned char text[36];
        unsigned char unk41;
    } sig;
} decimal;

typedef struct decform {
    char style;
    char unk1;
    short digits;
} decform;

void __num2dec(const decform* f, double x, decimal* d);

#endif

/* ---- end ansi_fp.h ---- */

/* ---- from math.h ---- */
#ifndef MSL_MATH_H
#define MSL_MATH_H

/* ---- from platform.h ---- */
#ifndef RUNTIME_PLATFORM_H
#define RUNTIME_PLATFORM_H

/* ---- from stdbool.h ---- */
/// @file
/// @todo Assumes @c __PPCGEKKO__.
#ifndef STDBOOL_H
#define STDBOOL_H

/// A signed integer used to contain boolean values
/// @todo Maybe some versions of MetroWerks support @c _Bool?
typedef int bool;

/// #bool true
/// @todo Make this and #false part of an @c enum. Fake usages, such as
/// assigning to a @c u32, will need to be addressed.
#define true 1

/// #bool false
#define false 0

#endif

/* ---- end stdbool.h ---- */
/* ---- from stddef.h ---- */
#ifndef __STDDEF_H__
#define __STDDEF_H__

typedef unsigned short wchar_t;
typedef signed int ssize_t;

/// @deprecated Use #usize_t.
typedef unsigned long size_t;

/// @todo Rename to @c size_t when #size_t is deleted.
typedef unsigned int usize_t;

typedef signed int intptr_t;
typedef unsigned int uintptr_t;

#define offsetof(type, member) ((size_t) &(((type*) 0)->member))

#ifndef NULL
#define NULL 0L
#endif

#endif

/* ---- end stddef.h ---- */
/* ---- from dolphin/types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

/* ---- from types.h ---- */
#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
typedef signed long s32;
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;
typedef unsigned long long u64;

typedef volatile u8 vu8;
typedef volatile u16 vu16;
typedef volatile u32 vu32;
typedef volatile u64 vu64;
typedef volatile s8 vs8;
typedef volatile s16 vs16;
typedef volatile s32 vs32;
typedef volatile s64 vs64;

typedef float f32;
typedef double f64;
typedef volatile f32 vf32;
typedef volatile f64 vf64;

typedef int BOOL;
typedef unsigned int uint;
typedef unsigned long size_t;

#define TRUE 1
#define FALSE 0

#ifndef NULL
#define NULL 0
#endif

#ifdef __MWERKS__
#define DECL_SECT(name) __declspec(section name)
#define WEAKFUNC __declspec(weak)
#define ASM asm
#else
#define DECL_SECT(name)
#define WEAKFUNC
#define ASM
#endif

#define SECTION_INIT DECL_SECT(".init")

#ifdef __MWERKS__
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

#endif

/* ---- end types.h ---- */

#endif

/* ---- end dolphin/types.h ---- */

/// The underlying type of an @c enum, used as a placeholder
typedef int enum_t;

/// A @c void callback with no arguments.
typedef void (*Event)(void);

#if defined(__MWERKS__) && defined(__PPCGEKKO__)
#define MWERKS_GEKKO
#endif

#ifndef ATTRIBUTE_ALIGN
#if defined(__MWERKS__) || defined(__GNUC__)
#define ATTRIBUTE_ALIGN(num) __attribute__((aligned(num)))
#elif defined(_MSC_VER)
#define ATTRIBUTE_ALIGN(num)
#else
#error unknown compiler
#endif
#endif

#ifndef SECTION_INIT
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_INIT __declspec(section ".init")
#else
#define SECTION_INIT
#endif
#endif

#ifndef SECTION_CTORS
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_CTORS __declspec(section ".ctors")
#else
#define SECTION_CTORS
#endif
#endif

#ifndef SECTION_DTORS
#if defined(__MWERKS__) && !defined(M2CTX)
#define SECTION_DTORS __declspec(section ".dtors")
#else
#define SECTION_DTORS
#endif
#endif

#ifndef ATTRIBUTE_NORETURN
#if defined(__clang__) || defined(__GNUC__)
#define ATTRIBUTE_NORETURN __attribute__((noreturn))
#else
#define ATTRIBUTE_NORETURN
#endif
#endif

#ifndef ATTRIBUTE_RESTRICT
#if defined(__MWERKS__) && !defined(M2CTX)
#define ATTRIBUTE_RESTRICT __restrict
#else
#define ATTRIBUTE_RESTRICT
#endif
#endif

#ifdef PERMUTER
#define AT_ADDRESS(x) = FIXEDADDR(x)
#elif defined(__MWERKS__) && !defined(M2CTX)
#define AT_ADDRESS(x) : (x)
#else
#define AT_ADDRESS(x)
#endif

#ifdef __PPCGEKKO__
#define qr0 0
#define qr1 1
#define qr2 2
#define qr3 3
#define qr4 4
#define qr5 5
#define qr6 6
#define qr7 7
#endif

#define U8_MAX 0xFF
#define U16_MAX 0xFFFF
#define U32_MAX 0xFFFFFFFF
#define S8_MAX 0x7F
#define S16_MAX 0x7FFF
#define S32_MAX 0x7FFFFFFF
#define F32_MAX 3.4028235e38f

#define SQ(x) ((x) * (x))
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))

#ifdef __cplusplus
#ifndef _Static_assert
#define _Static_assert static_assert
#endif
#endif
#ifdef M2CTX
#define STATIC_ASSERT(cond)
#elif defined(__MWERKS__)
#define STATIC_ASSERT(cond)                                                   \
    struct {                                                                  \
        int x[1 - 2 * !(cond)];                                               \
    };
#else
#define STATIC_ASSERT(cond) _Static_assert((cond), "(" #cond ") failed")
#endif

#define RETURN_IF(cond)                                                       \
    do {                                                                      \
        if ((cond)) {                                                         \
            return;                                                           \
        }                                                                     \
    } while (0)

#if defined(__MWERKS__) && !defined(M2CTX)
#define SDATA __declspec(section ".sdata")
#define DATA __declspec(section ".data")
#define WEAK __declspec(weak)
#else
#define SDATA
#define DATA
#define WEAK
#endif

#endif

/* ---- end platform.h ---- */

#ifdef __MWERKS__
extern double __fabs(double);
#pragma cplusplus off
#endif

#define MSL_HI(x) *(int*) &x
#define MSL_LO(x) *(1 + (int*) &x)

#define M_PI 3.14159265358979323846
#define M_TAU 6.283185307179586
#define M_PI_2 (M_PI / 2)
#define M_PI_3 (M_PI / 3)

#define M_PI_F 3.14159265358979323846F
#define M_TAU_F 6.283185307179586F
#define M_PI_2_F (M_PI_F / 2.0F)
#define M_PI_3_F (M_PI_F / 3.0F)

#define M_PI_L 3.14159265358979323846L
#define M_TAU_L 6.283185307179586L
#define M_PI_2_L (M_PI_L / 2.0L)
#define M_PI_3_L (M_PI_L / 3.0L)

#define SIGNF(x) ((x) > 0.0f ? 1.0f : -1.0f)

static float const deg_to_rad = M_PI / 180;
static float const rad_to_deg = 180 / M_PI;

#ifdef __MWERKS__
#pragma push
#pragma cplusplus on
#endif

#define FLT_EPSILON 1.00000001335e-10F

#ifdef __MWERKS__
#pragma pop
#endif

enum FloatType {
    FP_NAN = 1,
    FP_INFINITE = 2,
    FP_ZERO = 3,
    FP_NORMAL = 4,
    FP_SUBNORMAL = 5
};

static inline s32 __fpclassifyf(float x)
{
    const s32 exp_mask = 0x7F800000;
    const s32 mantissa_mask = 0x007FFFFF;
    switch ((*(s32*) &x) & exp_mask) {
    case exp_mask:
        return ((*(s32*) &x) & mantissa_mask) ? FP_NAN : FP_INFINITE;
    case 0:
        return ((*(s32*) &x) & mantissa_mask) ? FP_SUBNORMAL : FP_ZERO;
    default:
        return FP_NORMAL;
    }
}

extern int __HI(double);
extern int __LO(double);

static inline s32 __fpclassifyd(double x)
{
    switch (__HI(x) & 0x7ff00000) {
    case 0x7ff00000:
        return ((__HI(x) & 0x000fffff) || (__LO(x) & 0xffffffff))
                   ? FP_NAN
                   : FP_INFINITE;
    case 0:
        return ((__HI(x) & 0x000fffff) || (__LO(x) & 0xffffffff))
                   ? FP_SUBNORMAL
                   : FP_ZERO;
    default:
        return FP_NORMAL;
    }
}

#define fpclassify(x)                                                         \
    ((sizeof(x) == sizeof(float)) ? __fpclassifyf((float) (x))                \
                                  : __fpclassifyd((double) (x)))

#define ABS(x) ((x) < 0 ? -(x) : (x))

static inline double fabs(double f)
{
    return __fabs(f);
}

double frexp(double x, int* exponent);
float fabsf__Ff(float);
float tanf(float x);
float cos__Ff(float x);
float sin__Ff(float x);
float cosf(float x);
float sinf(float x);
void __sinit_trigf_c(void);
float logf(float);

#endif

/* ---- end math.h ---- */

#define __HI(x) (((s32*) &x)[0])
#define __LO(x) (((s32*) &x)[1])

/// @todo somehow make this work with math.h
inline int _fpclassify(double x)
{
    switch (__HI(x) & 0x7FF00000) {
    case 0x7FF00000: {
        if ((__HI(x) & 0x000FFFFF) || (__LO(x) & 0xFFFFFFFF)) {
            return FP_NAN;
        } else {
            return FP_INFINITE;
        }
        break;
    }
    case 0: {
        if ((__HI(x) & 0x000FFFFF) || (__LO(x) & 0xFFFFFFFF)) {
            return FP_SUBNORMAL;
        } else {
            return FP_ZERO;
        }
        break;
    }
    }
    return FP_NORMAL;
}

#define _isnormal(x) (_fpclassify(x) == FP_NORMAL)
#define _isnan(x) (_fpclassify(x) == FP_NAN)
#define _isinf(x) (_fpclassify(x) == FP_INFINITE)
#define _isfinite(x) (_fpclassify(x) > FP_INFINITE)

const double bit_values[] = {
    1e1, 1e2, 1e4, 1e8, 1e16, 1e32, 1e64, 1e128, 1e256,
};

const double digit_values[] = {
    1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8,
};

void __num2dec(const decform* f, double x, decimal* d)
{
    int sp30;
    int exp;
    unsigned char* p;
    int digits;
    int var_r4;
    double var_f1;
    int var_r11;
    int var_r12;
    int temp_r5;
    int var_r6;
    int var_r6_2;
    const double* var_r5;

    // fixes float ordering issue
    (void) 0.0;
    (void) 1.0;
    (void) 4503601774854144.0;

    digits = f->digits;
    if (digits > 16) {
        digits = 16;
    }

    d->sign = 0;
    d->exp = 0;
    d->sig.length = 1;

    if (x == 0.0) {
        d->sig.text[0] = '0';
        return;
    }

    if (!_isfinite(x)) {
        d->sig.text[0] = _isnan(x) ? 'N' : 'I';
        return;
    }

    d->sig.length = 0;
    if (x < 0.0) {
        x = -x;
        d->sign = 1;
    }

    frexp(x, &sp30);
    var_r4 = (sp30 * 301029) / 1000000; // log_10(2)
    exp = var_r4;
    var_r5 = bit_values;
    if (var_r4 < 0) {
        var_r4 = -var_r4;
        while (var_r4 != 0) {
            if (var_r4 & 1) {
                x *= *var_r5;
            }
            var_r4 >>= 1;
            var_r5++;
        }
    } else if (var_r4 > 0) {
        var_f1 = 1.0f;
        while (var_r4 != 0) {
            if (var_r4 & 1) {
                var_f1 *= *var_r5;
            }
            var_r4 >>= 1;
            var_r5++;
        }
        x /= var_f1;
    }

    while (x >= 1.0) {
        x *= 0.1;
        exp += 1;
    }

    while (x < 0.1) {
        x *= 10.0;
        exp -= 1;
    }

    p = d->sig.text;
    while (digits != 0) {
        var_r12 = digits;
        if (digits > 8) {
            var_r12 = 8;
        }
        d->sig.length += var_r12;
        digits -= var_r12;
        exp -= var_r12;
        p += var_r12;
        x *= digit_values[var_r12 - 1];
        var_r6 = (int) x;
        x = x - var_r6;

        var_r11 = var_r12 + 1;
        while (--var_r11 != 0) {
            *--p = '0' + (var_r6 % 10);
            var_r6 /= 10;
        }
        p += var_r12;
    }

    digits = f->digits;
    if (f->digits > 36) {
        digits = 36;
    }

    temp_r5 = digits - d->sig.length;
    if (temp_r5 > 0) {
        var_r6_2 = temp_r5 + 1;
        while (--var_r6_2 != 0) {
            *p++ = '0';
        }
        exp -= temp_r5;
        d->sig.length += temp_r5;
    }

    d->exp = exp;
}
