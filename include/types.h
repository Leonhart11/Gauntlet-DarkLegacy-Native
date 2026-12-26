#ifndef TYPES_H
#define TYPES_H

typedef signed char s8;
typedef signed short s16;
#ifdef PLATFORM_PC
typedef signed int s32; /* 32 bits as on the GameCube, and the same type the PC C library uses */
#else
typedef signed long s32;
#endif
typedef signed long long s64;
typedef unsigned char u8;
typedef unsigned short u16;
#ifdef PLATFORM_PC
typedef unsigned int u32;
#else
typedef unsigned long u32;
#endif
typedef unsigned long long u64;

/* an address kept as a number: 32 bits, except in the PC build whose pointers take 8 bytes (build_pc.py --pointers 8).
 * A cast from or to a pointer uses these, never s32/u32. */
#if defined(PLATFORM_PC) && defined(PC_PTR8)
#include <stdint.h>
typedef intptr_t sptr;
typedef uintptr_t uptr;
#include "pc_native.h" /* copies of the disc's records that hold pointers */
#else
typedef s32 sptr;
typedef u32 uptr;
#endif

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
#ifdef PLATFORM_PC
#include <stddef.h>
#else
typedef unsigned long size_t;
#endif

#define TRUE 1
#define FALSE 0

/* players in one party: four on the GameCube, eight on the PC. Tables indexed by a player's number (his place on the
 * screen, players[]) use it; tables indexed by a hero's color use NUM_COLORS, and BASE_COLOR gives the disc's color
 * that a new color's models, pictures and sounds come from (player.c). */
#ifdef PLATFORM_PC
#define MAX_PLAYERS 8
#define MAX_MODELS 40
#define MAX_ATREE_LISTS 40
#define NUM_COLORS 8
extern const u8 pc_base_color[NUM_COLORS];
#define BASE_COLOR(c) (pc_base_color[(c) & 7])
int pc_color_step(int color, int by);   /* the next (1) or previous (-1) color to choose from (player.c) */
#define PLAYER_PIC(i) (((i) & 3) + 1)   /* the disc has backgrounds for players 1 to 4 */
#else
#define MAX_PLAYERS 4
#define MAX_MODELS 21
#define MAX_ATREE_LISTS 24
#define NUM_COLORS 4
#define BASE_COLOR(c) (c)
#define PLAYER_PIC(i) ((i) + 1)
#endif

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

/* a variable at a fixed GameCube address (low memory, hardware registers); the PC version keeps it as a plain
 * variable. Spelled exactly as in include/platform.h, so the two definitions agree. */
#ifndef AT_ADDRESS
#if defined(__MWERKS__) && !defined(M2CTX)
#define AT_ADDRESS(x) : (x)
#else
#define AT_ADDRESS(x)
#endif
#endif

#if defined(__MWERKS__) || defined(PLATFORM_PC)
#define ATTRIBUTE_ALIGN(n) __attribute__((aligned(n)))
#else
#define ATTRIBUTE_ALIGN(n)
#endif

/* Zero-initialised globals that the code reaches as one block from the first.
 * CodeWarrior lays them out in a fixed order; on the PC, sections named
 * .bss$<group><nn> are sorted by name, which keeps them in order with no gaps
 * when sizes are multiples of 4. nn: two digits, from 01. */
#if defined(PC_PTR8) && defined(__APPLE__) /* the same; a Mac's sections have two names (port/build_unix.py macho_order) */
#define GC_ORDERED_BSS(group, nn) __attribute__((section("__DATA,.bss$" #group #nn), used))
#define GC_ORDERED_DATA(group, nn) __attribute__((section("__DATA,.data$" #group #nn), used))
#elif defined(PC_PTR8) /* the natural alignment (port/ptr32.py same_order sets it), as the members of the views have */
#define GC_ORDERED_BSS(group, nn) __attribute__((section(".bss$" #group #nn), used))
#define GC_ORDERED_DATA(group, nn) __attribute__((section(".data$" #group #nn), used))
#elif defined(PLATFORM_PC)
#define GC_ORDERED_BSS(group, nn) __attribute__((section(".bss$" #group #nn), aligned(4), used))
#define GC_ORDERED_DATA(group, nn) __attribute__((section(".data$" #group #nn), aligned(4), used))
#endif
#ifdef PLATFORM_PC
/* true when b sits off bytes after a; through volatile so the compiler cannot
 * fold it (it assumes separate objects never line up) */
#define GC_AT_OFFSET(a, off, b) \
    (*(volatile uptr *)&(uptr){ (uptr)(a) } + (off) == *(volatile uptr *)&(uptr){ (uptr)(b) })
#else
#define GC_ORDERED_BSS(group, nn)
#define GC_ORDERED_DATA(group, nn)
#endif

#endif
