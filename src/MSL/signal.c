/* MSL/signal.c: 0x800E7D1C-0x800E7DD0. From sabishii-bit's Gauntlet decomp (MSL/signal.c), names mapped to this project's symbols. */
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

typedef void (*__signal_func_ptr)(int);

void exit(int code);

#define SIG_IGN ((__signal_func_ptr) 1)

static __signal_func_ptr sig_funcs[6];

int raise(int signal)
{
    __signal_func_ptr f;

    if (signal < 1 || signal > 6) {
        return -1;
    }
    f = sig_funcs[signal - 1];
    if (f != SIG_IGN) {
        sig_funcs[signal - 1] = 0;
    }
    if (f == SIG_IGN || (f == 0 && signal == 1)) {
        return 0;
    }
    if (f == 0) {
        exit(0);
    }
    f(signal);
    return 0;
}
