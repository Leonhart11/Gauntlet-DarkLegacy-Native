#ifndef DOLPHIN_OS_OSBOOTINFO_H
#define DOLPHIN_OS_OSBOOTINFO_H

#include <dolphin/types.h>
#include <dolphin/dvd.h>

#ifdef __cplusplus
extern "C" {
#endif

/* boot information block at physical address 0 */
typedef struct OSBootInfo_s {
    /* 0x00 */ DVDDiskID DVDDiskID;
    /* 0x20 */ u32 magic;
    /* 0x24 */ u32 version;
    /* 0x28 */ u32 memorySize;
    /* 0x2C */ u32 consoleType;
    /* 0x30 */ void* arenaLo;
    /* 0x34 */ void* arenaHi;
    /* 0x38 */ void* FSTLocation;
    /* 0x3C */ u32 FSTMaxLength;
} OSBootInfo; // size 0x40

#ifdef __cplusplus
}
#endif

#endif /* DOLPHIN_OS_OSBOOTINFO_H */
