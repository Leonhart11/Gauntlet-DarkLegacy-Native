/* gc/sysservice.c: .text 0x800DD180..0x800DDE34.
 * Per-frame system service: reset/eject handling, the assert message pump, the
 * system-flag word and the controller-pad manager. */
#include "common.h"
#include "gc/sysservice.h"
#include "code/mb/mb_main.h"
#include "code/mb/pb_utils.h"
#include "shell3d/gcontrolpads.h"
#include "code/game/dcs_ps2.h"
#include "code/game/controls.h"
#include "code/game/gamemain.h"

#include "game/libc.h"
#include "dolphin/os.h"
#include "dolphin/dvd.h"
#include "dolphin/demo.h"
#include "dolphin/ai.h"
#include "dolphin/vi/vifuncs.h"

/* code/mb/vsprintf.c; unprototyped on purpose, not via code/mb/vsprintf.h: the
 * original sets no float-argument flag at these calls (the variadic prototype
 * adds two crclr). */
#ifdef PC_PTR8 /* Apple's ARM processors get a variadic function's arguments elsewhere */
int sprintf(char* out, const char* format, ...);
#else
int sprintf();
#endif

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

static void (*gSysResetCallback)(char **, s32);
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
static u32 gPadResetHoldTimer[MAX_PLAYERS];
static u32 gPadStartHoldTimer[MAX_PLAYERS];
static PADStatus gPadStatusA[MAX_PLAYERS];
static PADStatus gPadStatusB[MAX_PLAYERS];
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
    if (gMsgCallback != NULL) {
        gMsgCallback(s);
    }
}

static inline void sysPadHold(void) {
    s32 i;
    PADStatus *pad;

    sysFlagClear(0x1000);
    pad = gPadCur;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (pad->err == PAD_ERR_NONE && gPadStartHoldTimer[i] > 3000) {
            sysFlagSet(0x1000);
        }
    }
}

void sysResetService(void) {
    /* gSysResetStrings.resetInvoked is read as the bytes right after
     * gSysCardStrings, through this pointer: naming either string directly
     * makes MWCC address .rodata from a pooled base instead (changes the
     * code). */
    const SysServiceCardStrings *cs = &gSysCardStrings;
    char unused[32];

    sysMsgPrint(NULL);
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
                sysMsgPrint(cs->resetReleased);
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
                sysMsgPrint((const char *)(cs + 1));
                sysFadeToBlack();
                if (DVDCheckDisk() != 0) {
                    OSResetSystem(OS_RESET_RESTART, OS_RESETCODE_RESTART, FALSE);
                } else {
                    OSResetSystem(OS_RESET_HOTRESET, OS_RESETCODE_RESTART, FALSE);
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
                sysMsgPrint(cs->resetReleased);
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
                sysMsgPrint((const char *)(cs + 1));
                sysFadeToBlack();
                if (DVDCheckDisk() != 0) {
                    OSResetSystem(OS_RESET_RESTART, OS_RESETCODE_RESTART, FALSE);
                } else {
                    OSResetSystem(OS_RESET_HOTRESET, OS_RESETCODE_RESTART, FALSE);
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

void sysHandleReset(void) {
    int i;
    unsigned char a, b, c;
    a = sysFlagTest(0x40);
    if (a == 0) {
        sysPollResetButton();
        b = sysFlagTest(8);
        if (b == 0) {
            c = sysFlagTest(2);
            if (c == 0) return;
        }
        sysMsgPrint(gSysResetStrings.resetInvoked);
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
            OSResetSystem(OS_RESET_RESTART, OS_RESETCODE_RESTART, FALSE);
            return;
        }
        OSResetSystem(OS_RESET_HOTRESET, OS_RESETCODE_RESTART, FALSE);
    }
}

void sysFadeToBlack(void) {
    u8 unused[44];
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

void padInit(void) {
    s32 i;
    for (i = 0; i < 2; i++) {
        gPadFlagsB[i] = 0;
        gPadTimerB[i] = 0;
        gPadTimerA[i] = 0;
    }
    /* value and size are swapped, so these fill 0 bytes; memset(p, 0, 0x30)
     * changes the code */
    memset(gPadCur, 0x30, 0);
    memset(gPadPrev, 0x30, 0);
    for (i = 0; i < MAX_PLAYERS; i++) {
        gPadResetHoldTimer[i] = 0;
        gPadCur[i].err = PAD_ERR_NOT_READY;
        gPadPrev[i].err = PAD_ERR_NOT_READY;
    }
}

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
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (gPadCur->err == PAD_ERR_NONE && gPadResetHoldTimer[i] > 500) {
            ret = 1;
            sysFlagSet(2);
        }
    }
    return ret;
}

u8 sysResetReady(void) {
    return 1;
}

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
    for (i = 0; i < MAX_PLAYERS; i++) {
        p = &gPadCur[i];
        bit = PAD_CHAN0_BIT >> i;
        switch (p->err) {
        case PAD_ERR_NO_CONTROLLER:
            reset |= bit;
            break;
        case PAD_ERR_TRANSFER:
            gPadErrMask |= bit;
            break;
        case PAD_ERR_NONE:
            gPadErrMask |= bit;
            if (p->button == (PAD_BUTTON_START | PAD_BUTTON_Y | PAD_BUTTON_X)) {
                gPadStartHoldTimer[i] += gFrameDeltaTicks;
            } else {
                gPadStartHoldTimer[i] = 0;
            }
            if (p->button == (PAD_BUTTON_START | PAD_BUTTON_X | PAD_BUTTON_B)) {
                gPadResetHoldTimer[i] += gFrameDeltaTicks;
            } else {
                gPadResetHoldTimer[i] = 0;
            }
            break;
        }
    }
    if (sysFlagTest(0x1000)) {
        PADRecalibrate(PAD_CHAN0_BIT | PAD_CHAN1_BIT | PAD_CHAN2_BIT | PAD_CHAN3_BIT);
    } else if (reset != 0) {
        PADReset(reset);
    }
    if (gPadErrMask != 0) {
        return 1;
    }
    return 0;
}

s32 padMenuStickY(u32 mask) {
    s32 i;

    for (i = 0; mask != 0 && i < MAX_PLAYERS; mask >>= 1, i++) {
        if ((mask & 1) && gPadCur[i].err == PAD_ERR_NONE && gPadPrev[i].err == PAD_ERR_NONE) {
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

    for (i = 0; mask != 0 && i < MAX_PLAYERS; mask >>= 1, i++) {
        if ((mask & 1) && gPadCur[i].err == PAD_ERR_NONE && gPadPrev[i].err == PAD_ERR_NONE) {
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

    /* mask and i advance only inside the bit-0 test (unlike
     * padButtonPressed); a for loop like padButtonPressed's changes the code */
    while (mask != 0 && i < MAX_PLAYERS) {
        if (mask & 1) {
            if (gPadCur[i].err == PAD_ERR_NONE && gPadPrev[i].err == PAD_ERR_NONE) {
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

void sysAssertFailed(const char *msg, const char *file, s32 line) {
    char buf[256];
    s32 flag;
    s32 flag2;

    flag = sysFlagTest(0x20);
    if (flag) {
        return;
    }
    sprintf(buf, gSysAssertFmt, file, line);
    sysAssertCopy(buf, 0);
    sprintf(buf, gSysMessageFmt, msg);
    sysAssertCopy(buf, 1);
    flag2 = sysFlagTest(0x20);
    if (flag2) {
        return;
    }
    sysFlagSet(0x20);
    while (sysFlagTest(0x20) == 1) {
        frame_main++;
        sysResetService();
        MBEndFrame();
    }
}

void sysClearFlags(s32 flags) {
    sysFlagClear(flags);
}

void sysSetFlags(s32 flags) {
    sysFlagSet(flags);
}

s32 sysTestFlags(s32 flags) {
    if (gSysFlags & flags) {
        return 1;
    }
    return 0;
}

void sysSetMsgCallback(void (*cb)(const char *)) {
    gMsgCallback = cb;
}

void sysSetResetCallback(void (*cb)(char **, s32)) {
    gSysResetCallback = cb;
}
