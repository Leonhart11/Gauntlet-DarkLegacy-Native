#ifndef GAME_SYS_SYSSERVICE_H
#define GAME_SYS_SYSSERVICE_H

#include "types.h"
#include "dolphin/pad.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SysServiceCardStrings {
    char cardCorruptPrompt[0x20];
    char cardCorruptUnusable[0x24];
    char resetReleased[0x14];
} SysServiceCardStrings;

typedef struct SysServiceResetStrings {
    char resetInvoked[0x10];
    char pressReset[0x1C];
    char assertFailedPress[0x3C];
} SysServiceResetStrings;

/* Reset/card message strings and the assert formats. */
extern const SysServiceCardStrings gSysCardStrings;
extern const SysServiceResetStrings gSysResetStrings;
extern const char gSysAssertFmt[0x1F];
extern const char gSysMessageFmt[0x25];

void sysResetService(void);
void sysHandleReset(void);
void sysFadeToBlack(void);
void padInit(void);
s32 sysPollResetButton(void);
u8 sysResetReady(void);
u8 padUpdate(void);
s32 padMenuStickY(u32 mask);
s32 padButtonPressed(u32 mask, u32 buttons);
s32 padButtonReleased(u32 mask, u32 buttons);
PADStatus *G3DGetPadStatusBuffer(void);
void sysAssertFailed(const char *msg, const char *file, s32 line);
void sysClearFlags(s32 arg0);
void sysSetFlags(s32 arg0);
s32 sysTestFlags(s32 arg0);
void sysSetMsgCallback(void (*arg0)(const char *));
void sysSetResetCallback(void (*arg0)(char **, s32));

#ifdef __cplusplus
}
#endif

#endif
