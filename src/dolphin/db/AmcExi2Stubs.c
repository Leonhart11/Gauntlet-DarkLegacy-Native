/* dolphin/db/AmcExi2Stubs.c: 0x8010D39C-0x8010D3CC. From sabishii-bit's Gauntlet decomp (dolphin/db/AmcExi2Stubs.c), names mapped to this project's symbols. */
/*
 * AmcExi2Stubs.c - AMC EXI2 stub library (Dolphin SDK).
 * Reference: melee extern/dolphin/src/dolphin/amcstubs/AmcExi2Stubs.c
 */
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

typedef int AmcExiError;
typedef void (*EXICallback)(int chan, void* context);

void EXI2_Init(volatile unsigned char** inputPendingPtrRef, EXICallback monitorCallback)
{
}

void EXI2_EnableInterrupts(void)
{
}

int EXI2_Poll(void)
{
    return 0;
}

AmcExiError EXI2_ReadN(void* bytes, unsigned long length)
{
    return 0;
}

AmcExiError EXI2_WriteN(const void* bytes, unsigned long length)
{
    return 0;
}

void EXI2_Reserve(void)
{
}

void EXI2_Unreserve(void)
{
}

int AMC_IsStub(void)
{
    return 1;
}
