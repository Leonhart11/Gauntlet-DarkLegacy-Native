/* dolphin/db/db.c: 0x800F69E8-0x800F6AD4. From sabishii-bit's Gauntlet decomp (dolphin/db/db.c), names mapped to this project's symbols. */
#include <dolphin/os.h>
#include <dolphin/base/PPCArch.h>
#include <dolphin/db.h>

// Tentative globals link in reverse declaration order (-common):
// __DBInterface ends up at 0x80345488, DBVerbose at 0x8034548C.
BOOL DBVerbose;
DBInterface* __DBInterface;

void DBInit(void) {
    __DBInterface = OSPhysicalToCached(0x40);
    __DBInterface->ExceptionDestination = OSCachedToPhysical(__DBExceptionDestination);
    DBVerbose = TRUE;
}

BOOL DBIsDebuggerPresent(void) {
    if (__DBInterface == NULL) {
        return FALSE;
    }
    return __DBInterface->bPresent;
}

void __DBExceptionDestinationAux(void) {
    u32* contextAddr;
    OSContext* context;

    contextAddr = (void*)0xC0;
    context = OSPhysicalToCached(*contextAddr);
    OSReport("DBExceptionDestination\n");
    OSDumpContext(context);
    PPCHalt();
}

asm void __DBExceptionDestination(void) {
    // clang-format off
    nofralloc
    mfmsr r3
    ori r3, r3, 0x30
    mtmsr r3
    b __DBExceptionDestinationAux
    // clang-format on
}

BOOL __DBIsExceptionMarked(__OSException exception) {
    u32 mask = (1 << exception);
    return __DBInterface->exceptionMask & mask;
}

void __DBMarkException(__OSException exception, BOOL value) {
    u32 mask = (1 << exception);

    if (value) {
        __DBInterface->exceptionMask |= mask;
    } else {
        __DBInterface->exceptionMask &= ~mask;
    }
}

void __DBSetPresent(u32 value) {
    __DBInterface->bPresent = value;
}

void DBPrintf(char* format, ...) {
}
