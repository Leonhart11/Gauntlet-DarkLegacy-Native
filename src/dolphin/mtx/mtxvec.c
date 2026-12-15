/* dolphin/mtx/mtxvec.c: 0x80103D60-0x80103DB4. From sabishii-bit's Gauntlet decomp (dolphin/mtx/mtxvec.c), names mapped to this project's symbols. */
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
/* ---- from dolphin/mtx.h ---- */
#ifndef DOLPHIN_MTX_H
#define DOLPHIN_MTX_H

/* ---- from types.h ---- */
#ifndef DOLPHIN_TYPES_H
#define DOLPHIN_TYPES_H

/* types.h: already included above */

#endif

/* ---- end types.h ---- */

typedef struct Vec {
    f32 x, y, z;
} Vec, *VecPtr;

typedef f32 Mtx[3][4];
typedef f32 (*MtxPtr)[4];
typedef f32 Mtx44[4][4];
typedef f32 (*Mtx44Ptr)[4];

void PSMTXIdentity(Mtx m);
void PSMTXCopy(Mtx src, Mtx dst);
void PSMTXConcat(Mtx a, Mtx b, Mtx ab);
void PSMTXTranspose(Mtx src, Mtx xPose);
void PSMTXMultVec(Mtx m, Vec* src, Vec* dst);
void C_MTXOrtho(Mtx44 m, f32 t, f32 b, f32 l, f32 r, f32 n, f32 f);
void PSVECNormalize(Vec* src, Vec* unit);
void PSVECCrossProduct(Vec* a, Vec* b, Vec* axb);

#endif

/* ---- end dolphin/mtx.h ---- */

#define qr0 0

asm void PSMTXMultVec(register Mtx m, register Vec* src, register Vec* dst) {
    nofralloc
    psq_l f0, 0(src), 0, qr0
    psq_l f2, 0(m), 0, qr0
    psq_l f1, 8(src), 1, qr0
    ps_mul f4, f2, f0
    psq_l f3, 8(m), 0, qr0
    ps_madd f5, f3, f1, f4
    psq_l f8, 16(m), 0, qr0
    ps_sum0 f6, f5, f6, f5
    psq_l f9, 24(m), 0, qr0
    ps_mul f10, f8, f0
    psq_st f6, 0(dst), 1, qr0
    ps_madd f11, f9, f1, f10
    psq_l f2, 32(m), 0, qr0
    ps_sum0 f12, f11, f12, f11
    psq_l f3, 40(m), 0, qr0
    ps_mul f4, f2, f0
    psq_st f12, 4(dst), 1, qr0
    ps_madd f5, f3, f1, f4
    ps_sum0 f6, f5, f6, f5
    psq_st f6, 8(dst), 1, qr0
    blr
}
