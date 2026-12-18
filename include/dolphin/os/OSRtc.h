#ifndef DOLPHIN_OS_OSRTC_H
#define DOLPHIN_OS_OSRTC_H

#include <dolphin/types.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OS_SOUND_MODE_MONO 0u
#define OS_SOUND_MODE_STEREO 1u

typedef struct OSSram {
    /* 0x00 */ u16 checkSum;
    /* 0x02 */ u16 checkSumInv;
    /* 0x04 */ u32 ead0;
    /* 0x08 */ u32 ead1;
    /* 0x0C */ u32 counterBias;
    /* 0x10 */ s8 displayOffsetH;
    /* 0x11 */ u8 ntd;
    /* 0x12 */ u8 language;
    /* 0x13 */ u8 flags;
} OSSram; // size 0x14

typedef struct OSSramEx {
    /* 0x00 */ u8 flashID[2][12];
    /* 0x18 */ u32 wirelessKeyboardID;
    /* 0x1C */ u16 wirelessPadID[4];
    /* 0x24 */ u8 dvdErrorCode;
    /* 0x25 */ u8 _padding0;
    /* 0x26 */ u8 flashIDCheckSum[2];
    /* 0x28 */ u8 _padding1[4];
} OSSramEx; // size 0x2C

void __OSInitSram(void);
OSSram* __OSLockSram(void);
OSSramEx* __OSLockSramEx(void);
BOOL __OSUnlockSram(BOOL commit);
BOOL __OSUnlockSramEx(BOOL commit);
BOOL __OSSyncSram(void);

u32 OSGetSoundMode(void);
void OSSetSoundMode(u32 mode);
u16 OSGetWirelessID(s32 chan);
void OSSetWirelessID(s32 chan, u16 id);

#ifdef __cplusplus
}
#endif

#endif /* DOLPHIN_OS_OSRTC_H */
