/* dolphin/os/__start.c: 0x800051BC-0x80005440 (.init). Startup code (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
#ifndef TRUE
#define TRUE 1
#endif
#ifndef DECL_SECT
#define DECL_SECT(name) __declspec(section name)
#endif
#ifndef SECTION_INIT
#define SECTION_INIT DECL_SECT(".init")
#endif
#define PAD3_BUTTON_ADDR 0x800030E4
#define EXCEPTIONMASK_ADDR 0x80000044
#define BOOTINFO2_ADDR 0x800000F4
#define OS_BI2_DEBUGFLAG_OFFSET 0xC
#define ARENAHI_ADDR 0x80000034
#define DVD_DEVICECODE_ADDR 0x800030E6

extern void InitMetroTRK();

extern int main(int argc, char* argv[]);
extern void exit(int);
extern void __init_user(void);
extern void OSInit(void);
extern void DBInit(void);
extern void __OSPSInit(void);
extern void __OSCacheInit(void);
extern void OSResetSystem(BOOL reset, u32 resetCode, BOOL forceMenu);
extern void* memset(void* dst, int val, u32 n);
extern void* memcpy(void* dst, const void* src, u32 n);

__declspec(section ".init") static void __check_pad3(void);
__declspec(section ".init") extern __declspec(weak) void __start(void);
__declspec(section ".init") static void __init_registers(void);
__declspec(section ".init") static void __init_data(void);
__declspec(section ".init") extern void __init_hardware(void);
__declspec(section ".init") extern void __flush_cache(void* addr, u32 size);

__declspec(section ".init") extern u8 _stack_addr[];
__declspec(section ".init") extern char _SDA_BASE_[];
__declspec(section ".init") extern char _SDA2_BASE_[];

typedef struct __rom_copy_info {
    char* rom;
    char* addr;
    u32 size;
} __rom_copy_info;

__declspec(section ".init") extern __rom_copy_info _rom_copy_info[];

typedef struct __bss_init_info {
    char* addr;
    u32 size;
} __bss_init_info;

__declspec(section ".init") extern __bss_init_info _bss_init_info[];



static SECTION_INIT void __check_pad3(void) {
    if ((*(u16*)PAD3_BUTTON_ADDR & 0xEEF) == 0xEEF) {
        OSResetSystem(0, 0, 0);
    }
}

__declspec(section ".init") asm void __start(void) {
    nofralloc

    bl __init_registers
    bl __init_hardware
    li r0, -1
    stwu r1, -8(r1)
    stw r0, 4(r1)
    stw r0, 0(r1)
    bl __init_data
    li r0, 0
    lis r6, 0x8000
    addi r6, r6, 0x0044
    stw r0, 0(r6)
    lis r6, 0x8000
    addi r6, r6, 0x00F4
    lwz r6, 0(r6)
    cmplwi r6, 0
    beq lbl_80005268
    lwz r7, 0xc(r6)
    li r5, 0
    cmplwi r7, 2
    beq lbl_80005258
    cmplwi r7, 3
    bne lbl_80005268
    li r5, 1

lbl_80005258:
    lis r6, InitMetroTRK@ha
    addi r6, r6, InitMetroTRK@l
    mtlr r6
    blrl

lbl_80005268:
    lis r6, 0x8000
    addi r6, r6, 0x00F4
    lwz r5, 0(r6)
    cmplwi r5, 0
    beq+ lbl_800052C8
    lwz r6, 8(r5)
    cmplwi r6, 0
    beq+ lbl_800052C8
    add r6, r5, r6
    lwz r14, 0(r6)
    cmplwi r14, 0
    beq lbl_800052C8
    addi r15, r6, 4
    mtctr r14

lbl_800052A0:
    addi r6, r6, 4
    lwz r7, 0(r6)
    add r7, r7, r5
    stw r7, 0(r6)
    bdnz lbl_800052A0
    lis r5, 0x8000
    addi r5, r5, 0x0034
    rlwinm r7, r15, 0, 0, 0x1a
    stw r7, 0(r5)
    b lbl_800052D0

lbl_800052C8:
    li r14, 0
    li r15, 0

lbl_800052D0:
    bl DBInit
    bl OSInit
    lis r4, 0x8000
    addi r4, r4, 0x30E6
    lhz r3, 0(r4)
    andi. r5, r3, 0x8000
    beq lbl_800052F8
    andi. r3, r3, 0x7fff
    cmplwi r3, 1
    bne lbl_800052FC

lbl_800052F8:
    bl __check_pad3

lbl_800052FC:
    bl __init_user
    mr r3, r14
    mr r4, r15
    bl main
    b exit
}

asm static void __init_registers(void) {
    nofralloc
    lis r1,  _stack_addr@h
    ori r1, r1,  _stack_addr@l
    lis r2, _SDA2_BASE_@h
    ori r2, r2, _SDA2_BASE_@l
    lis r13, _SDA_BASE_@h
    ori r13, r13, _SDA_BASE_@l
    blr
}

inline static void __copy_rom_section(void* dst, const void* src, u32 size) {
    if (size && (dst != src)) {
        memcpy(dst, src, size);
        __flush_cache(dst, size);
    }
}

inline static void __init_bss_section(void* dst, u32 size) {
    if (size) {
        memset(dst, 0, size);
    }
}

static void __init_data(void) {
    __rom_copy_info* dci;
    __bss_init_info* bii;

    dci = _rom_copy_info;
    while (TRUE) {
        if (dci->size == 0)
            break;
        __copy_rom_section(dci->addr, dci->rom, dci->size);
        dci++;
    }

    bii = _bss_init_info;
    while (TRUE) {
        if (bii->size == 0)
            break;
        __init_bss_section(bii->addr, bii->size);
        bii++;
    }
}

asm void __init_hardware(){
    nofralloc
    mfmsr r0
    ori r0,r0,0x2000
    mtmsr r0
    mflr r31
    bl __OSPSInit
    bl __OSCacheInit
    mtlr r31
    blr
}

asm void __flush_cache(void* addr, u32 size) {
    nofralloc
    lis r5, 0xFFFFFFF1@h
    ori r5, r5, 0xFFFFFFF1@l
    and r5, r5, r3
    subf r3, r5, r3
    add r4, r4, r3
loop:
    dcbst 0, r5
    sync
    icbi 0, r5
    addic r5, r5, 8
    addic. r4, r4, -8
    bge loop
    isync
    blr
}
