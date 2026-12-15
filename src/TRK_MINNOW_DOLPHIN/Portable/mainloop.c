/* TRK_MINNOW_DOLPHIN/Portable/mainloop.c: 0x800DE928-0x800DEA90. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
typedef struct TRKEvent {
    /* 0x00 */ u8 eventType;
    /* 0x04 */ u32 eventID;
    /* 0x08 */ s32 msgBufID;
} TRKEvent;
extern volatile u8 *gTRKInputPendingPtr[];
void TRKGetInput(void);
s32 TRKGetNextEvent(TRKEvent *event);
void TRKDestructEvent(TRKEvent *event);
s32 TRKTargetInterrupt(TRKEvent *event);
void *TRKGetBuffer(s32 bufID);
s32 TRKDispatchMessage(void *buffer);
s32 TRKTargetSupportRequest(void);
s32 TRKTargetStopped(void);
s32 TRKTargetContinue(void);
#pragma scheduling off
void TRKHandleRequestEvent(TRKEvent *event) {
    TRKDispatchMessage(TRKGetBuffer(event->msgBufID));
}
#pragma scheduling reset
void TRKHandleSupportEvent(TRKEvent *event) {
    TRKTargetSupportRequest();
}
#pragma push
#pragma scheduling off
void TRKIdle(void) {
    if (TRKTargetStopped() == 0) {
        TRKTargetContinue();
    }
}
#pragma pop
#pragma push
#pragma dont_inline on
void TRKNubMainLoop(void) {
    TRKEvent event;
    BOOL isShutdownRequested;
    BOOL isNewInput;

    isShutdownRequested = FALSE;
    isNewInput = FALSE;
    while (isShutdownRequested == FALSE) {
        if (TRKGetNextEvent(&event) != FALSE) {
            isNewInput = FALSE;
            switch ((u8)event.eventType) {
            case 0:
                break;
            case 2:
                TRKHandleRequestEvent(&event);
                break;
            case 1:
                isShutdownRequested = TRUE;
                break;
            case 3:
            case 4:
                TRKTargetInterrupt(&event);
                break;
            case 5:
                TRKHandleSupportEvent(&event);
                break;
            }
            TRKDestructEvent(&event);
        } else if (isNewInput == FALSE || *gTRKInputPendingPtr[0] != 0) {
            isNewInput = TRUE;
            TRKGetInput();
        } else {
            TRKIdle();
            isNewInput = FALSE;
        }
    }
}
