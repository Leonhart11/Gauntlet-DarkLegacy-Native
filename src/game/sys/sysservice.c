/* game/sys/sysservice.c: 0x800dd180-0x800dde34, merged from 10 single-function units.
 * Per-frame system service: reset/eject handling, the assert message pump, the
 * system-flag word and the controller-pad manager. */
#include "common.h"

#pragma exceptions on

typedef struct PADStatus {
    u16 button;
    s8 stickX;
    s8 stickY;
    s8 substickX;
    s8 substickY;
    u8 triggerL;
    u8 triggerR;
    u8 analogA;
    u8 analogB;
    s8 err;
    u8 pad;
} PADStatus;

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

extern s32 OSGetResetButtonState(void);
extern void OSResetSystem(int, unsigned, int);
extern int DVDCheckDisk(void);
extern void VISetBlack(int);
extern void VIFlush(void);
extern void VIWaitForRetrace(void);
extern void DEMOSwapBuffers(void);
extern void DEMODoneRender(void);
extern void AISetStreamPlayState(int);
extern void PADRead(PADStatus *);
extern void PADClamp(PADStatus *);
extern void PADReset(u32);
extern void PADRecalibrate(u32);
extern void G3DReadControlPadStates(void);
extern void sndTestStopAll(void);
extern void vibrators_off(void);
extern void MBEndFrame(void);
int sprintf();
extern void *memset(void *, int, unsigned long);

extern u32 sSeconds;
extern s32 game_frame_count;

s32 sysPollResetButton(void);
void sysFadeToBlack(void);
u8 sysResetReady(void);
u8 padUpdate(void);
void sysResetService(void);

const SysServiceCardStrings gSysCardStrings = {
    "Card is corrupted, format it?",
    "The card is corrupted and unusable.",
    "RESET RELEASED.."
};
const SysServiceResetStrings gSysResetStrings = {
    "RESET INVOKED..",
    "%s Press RESET to continue.",
    "Assert Failed. File:%s Line:%d Press RESET to continue..."
};
const char gSysAssertFmt[0x1F] = "Assert Failed: File:%s Line:%d";
const char gSysMessageFmt[0x25] = "Message: %s Press RESET to continue.";

static void (*gSysResetCallback)(void);
static void (*gMsgCallback)(const char *);
static u32 gPadErrMask;
static s32 gLastResetBtnState;
static s32 gFrameDeltaTicks;
static s32 gResetState;
static u32 gSysFlags;
static u32 gLastFrameTicks;
static s32 gPadTimerA[2];
static s32 gPadTimerB[2];
static u8 gPadFlagsB[8];

static u8 gPadMgr[0x44];
static u32 gPadResetHoldTimer[4];
static u32 gPadStartHoldTimer[4];
static PADStatus gPadStatusA[4];
static PADStatus gPadStatusB[4];
static char gMsgLine1[0x48];
static char gMsgLine0[0x4C];

static char *gMsgLines[2] = { gMsgLine0, gMsgLine1 };
static s32 gMsgMaxLen = 70;
static PADStatus *gPadPrev = gPadStatusB;
static PADStatus *gPadCur = gPadStatusA;

static inline void sysFlagClear(s32 f) { gSysFlags &= ~f; }
static inline void sysFlagSet(s32 f) { gSysFlags |= f; }
static inline u8 sysFlagTest(s32 f) {
    if (gSysFlags & f) {
        return 1;
    }
    return 0;
}
static inline void sysMsgPrint(const char *s) {
    if (gMsgCallback != 0) {
        gMsgCallback(s);
    }
}

static inline void sysPadHold(void) {
    s32 i;
    PADStatus *pad;

    sysFlagClear(0x1000);
    pad = gPadCur;
    for (i = 0; i < 4; i++) {
        if (pad->err == 0 && gPadStartHoldTimer[i] > 3000) {
            sysFlagSet(0x1000);
        }
    }
}

#pragma optimize_for_size on
void sysResetService(void) {
    const char *str = (const char *)&gSysCardStrings;
    char buf[32];

    sysMsgPrint(0);
    if (gLastFrameTicks == 0) {
        gLastFrameTicks = sSeconds;
    }
    gFrameDeltaTicks = sSeconds - gLastFrameTicks;
    gLastFrameTicks = sSeconds;
    switch (gResetState) {
    case 0:
        gResetState = 1;
        break;
    case 1:
        if (sysFlagTest(0x20)) {
            if (sysFlagTest(8)) {
                sysMsgPrint(str + 0x44);
                sysFlagClear(0x20);
                sysFlagClear(8);
            }
            if (sysFlagTest(0x20)) {
                sysMsgPrint(gMsgLines[0]);
                sysMsgPrint(gMsgLines[1]);
            }
        }
        if (!sysFlagTest(0x40)) {
            sysPollResetButton();
            if (sysFlagTest(8) || sysFlagTest(2)) {
                sysMsgPrint(str + 0x58);
                sysFadeToBlack();
                if (DVDCheckDisk() != 0) {
                    OSResetSystem(0, 0x80000000, 0);
                } else {
                    OSResetSystem(1, 0x80000000, 0);
                }
            }
        }
        if (!padUpdate()) {
            sysFlagSet(0x800);
            break;
        }
        sysFlagClear(0x800);
        if (sysResetReady()) {
            sysFlagSet(1);
            gResetState = 2;
        }
        break;
    case 2:
        if (sysFlagTest(0x20)) {
            if (sysFlagTest(8)) {
                sysMsgPrint(str + 0x44);
                sysFlagClear(0x20);
                sysFlagClear(8);
            }
            if (sysFlagTest(0x20)) {
                sysMsgPrint(gMsgLines[0]);
                sysMsgPrint(gMsgLines[1]);
            }
        }
        if (!sysFlagTest(0x40)) {
            sysPollResetButton();
            if (sysFlagTest(8) || sysFlagTest(2)) {
                sysMsgPrint(str + 0x58);
                sysFadeToBlack();
                if (DVDCheckDisk() != 0) {
                    OSResetSystem(0, 0x80000000, 0);
                } else {
                    OSResetSystem(1, 0x80000000, 0);
                }
            }
        }
        if (!padUpdate()) {
            sysFlagClear(1);
            sysFlagSet(0x800);
        } else if (!sysResetReady()) {
            sysFlagClear(1);
        }
        if (!sysFlagTest(1)) {
            gResetState = 1;
            break;
        }
        sysPadHold();
        break;
    }
}
#pragma optimize_for_size reset

void sysHandleReset(void) {
    int i;
    unsigned char a, b, c;
    unsigned char pad[8];
    if (gSysFlags & 0x40) { a = 1; } else { a = 0; }
    if (a == 0) {
        sysPollResetButton();
        if (gSysFlags & 8) { b = 1; } else { b = 0; }
        if (b == 0) {
            if (gSysFlags & 2) { c = 1; } else { c = 0; }
            if (c == 0) return;
        }
        if (gMsgCallback != 0) {
            gMsgCallback(gSysResetStrings.resetInvoked);
        }
        sndTestStopAll();
        vibrators_off();
        i = 3;
        VISetBlack(1);
        do {
            DEMOSwapBuffers();
            DEMODoneRender();
            VIFlush();
            VIWaitForRetrace();
        } while (--i != 0);
        AISetStreamPlayState(0);
        if (DVDCheckDisk() != 0) {
            OSResetSystem(0, 0x80000000, 0);
            return;
        }
        OSResetSystem(1, 0x80000000, 0);
    }
}

void sysFadeToBlack(void) {
    u8 unused[0x30];
    s32 i;

    sndTestStopAll();
    vibrators_off();
    i = 3;
    VISetBlack(1);
    do {
        DEMOSwapBuffers();
        DEMODoneRender();
        VIFlush();
        VIWaitForRetrace();
    } while (--i != 0);
    AISetStreamPlayState(0);
}

#pragma optimize_for_size on
void padInit(void) {
    s32 i;
    for (i = 0; i < 2; i++) {
        gPadFlagsB[i] = 0;
        gPadTimerB[i] = 0;
        gPadTimerA[i] = 0;
    }
    memset(gPadCur, 0x30, 0);
    memset(gPadPrev, 0x30, 0);
    for (i = 0; i < 4; i++) {
        gPadResetHoldTimer[i] = 0;
        gPadCur[i].err = -2;
        gPadPrev[i].err = -2;
    }
}
#pragma optimize_for_size reset

#pragma optimize_for_size on
s32 sysPollResetButton(void) {
    s32 ret = 0;
    s32 state;
    s32 i;
    u8 flag;

    state = OSGetResetButtonState();
    if (state != gLastResetBtnState) {
        if (state == 0) {
            sysFlagSet(8);
            sysFlagClear(4);
        } else {
            sysFlagSet(4);
        }
        gLastResetBtnState = state;
    }
    flag = sysFlagTest(8);
    if (flag == 1) {
        ret = 1;
    }
    sysFlagClear(2);
    for (i = 0; i < 4; i++) {
        if (gPadCur->err == 0 && gPadResetHoldTimer[i] > 500) {
            ret = 1;
            sysFlagSet(2);
        }
    }
    return ret;
}
#pragma optimize_for_size reset

u8 sysResetReady(void) {
    return 1;
}

#pragma optimize_for_size on
u8 padUpdate(void) {
    u32 reset = 0;
    s32 i;
    u32 bit;
    PADStatus *p;

    gPadErrMask = 0;
    if (gPadCur == gPadStatusB) {
        gPadPrev = gPadStatusB;
        gPadCur = gPadStatusA;
    } else {
        gPadCur = gPadStatusB;
        gPadPrev = gPadStatusA;
    }
    PADRead(gPadCur);
    PADClamp(gPadCur);
    G3DReadControlPadStates();
    for (i = 0; i < 4; i++) {
        p = &gPadCur[i];
        bit = 0x80000000 >> i;
        switch (p->err) {
        case -1:
            reset |= bit;
            break;
        case -3:
            gPadErrMask |= bit;
            break;
        case 0:
            gPadErrMask |= bit;
            if (p->button == 0x1C00) {
                gPadStartHoldTimer[i] += gFrameDeltaTicks;
            } else {
                gPadStartHoldTimer[i] = 0;
            }
            if (p->button == 0x1600) {
                gPadResetHoldTimer[i] += gFrameDeltaTicks;
            } else {
                gPadResetHoldTimer[i] = 0;
            }
            break;
        }
    }
    if (sysFlagTest(0x1000)) {
        PADRecalibrate(0xF0000000);
    } else if (reset != 0) {
        PADReset(reset);
    }
    if (gPadErrMask != 0) {
        return 1;
    }
    return 0;
}
#pragma optimize_for_size reset

#pragma optimize_for_size on
s32 padMenuStickY(u32 mask) {
    s32 i;

    for (i = 0; mask != 0 && i < 4; mask >>= 1, i++) {
        if ((mask & 1) && gPadCur[i].err == 0 && gPadPrev[i].err == 0) {
            if (gPadCur[i].stickY > 50 && gPadPrev[i].stickY < 50) {
                return -1;
            }
            if (gPadCur[i].stickY < -50 && gPadPrev[i].stickY > -50) {
                return 1;
            }
        }
    }
    return 0;
}
s32 padButtonPressed(u32 mask, u32 buttons) {
    s32 result = 0;
    s32 i;

    for (i = 0; mask != 0 && i < 4; mask >>= 1, i++) {
        if ((mask & 1) && gPadCur[i].err == 0 && gPadPrev[i].err == 0) {
            if (buttons & (u16)(gPadCur[i].button & (gPadPrev[i].button ^ gPadCur[i].button))) {
                result = 1;
                break;
            }
        }
    }
    return result;
}
s32 padButtonReleased(u32 mask, u32 buttons) {
    s32 result = 0;
    s32 i = 0;

    while (mask != 0 && i < 4) {
        if (mask & 1) {
            if (gPadCur[i].err == 0 && gPadPrev[i].err == 0) {
                if (buttons & (u16)(gPadPrev[i].button & (gPadPrev[i].button ^ gPadCur[i].button))) {
                    result = 1;
                    break;
                }
            }
            mask >>= 1;
            i++;
        }
    }
    return result;
}
#pragma optimize_for_size reset
PADStatus *G3DGetPadStatusBuffer(void) {
    return gPadCur;
}

static inline void sysAssertCopy(char *src, s32 which) {
    s32 i;
    char *dst = gMsgLines[which];
    for (i = 0; i < gMsgMaxLen - 1; i++) {
        dst[i] = src[i];
        if (src[i] == 0) {
            i = gMsgMaxLen;
        }
    }
    dst[i] = 0;
}

#pragma optimize_for_size on
void sysAssertFailed(s32 arg0, s32 arg1, s32 arg2) {
    char buf[256];
    s32 flag;
    s32 flag2;

    flag = sysFlagTest(0x20);
    if (flag) {
        return;
    }
    sprintf(buf, gSysAssertFmt, arg1, arg2);
    sysAssertCopy(buf, 0);
    sprintf(buf, gSysMessageFmt, arg0);
    sysAssertCopy(buf, 1);
    flag2 = sysFlagTest(0x20);
    if (flag2) {
        return;
    }
    gSysFlags |= 0x20;
    while (sysFlagTest(0x20) == 1) {
        game_frame_count++;
        sysResetService();
        MBEndFrame();
    }
}

void sysClearFlags(s32 arg0) {
    gSysFlags &= ~arg0;
}

void sysSetFlags(s32 arg0) {
    gSysFlags |= arg0;
}

s32 sysTestFlags(s32 arg0) {
    if (gSysFlags & arg0) {
        return 1;
    }
    return 0;
}

void sysSetMsgCallback(void (*arg0)(const char *)) {
    gMsgCallback = arg0;
}

void sysSetResetCallback(void (*arg0)(void)) {
    gSysResetCallback = arg0;
}
