/* TRK_MINNOW_DOLPHIN/Portable/main_TRK.c: 0x800E2CA4-0x800E2CF4. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling off
#pragma pop
#pragma push
#pragma dont_inline on
void TRKNubMainLoop(void);
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma scheduling 401
#pragma pop
#pragma scheduling reset
s32 TRKInitializeNub(void);
#pragma scheduling 401
s32 TRKTerminateNub(void);
#pragma scheduling reset
#pragma push
#pragma scheduling 750
void TRKNubWelcome(void);
#pragma pop
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma scheduling 750
#pragma scheduling reset
#pragma push
#pragma dont_inline on
#pragma pop
#pragma push
#pragma exceptions on
#pragma scheduling 750
#pragma pop
#pragma scheduling 750
#pragma scheduling reset
#pragma scheduling 750
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 750
#pragma pop
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 7400
#pragma push
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma dont_inline on
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma scheduling reset
#pragma push
#pragma scheduling 401
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline off
#pragma scheduling 603
#pragma push
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma pop
#pragma dont_inline on
#pragma push
#pragma dont_inline on
#pragma push
#pragma dont_inline on
#pragma scheduling 603
#pragma pop
#pragma push
#pragma scheduling 750
#pragma pop
#pragma pop
#pragma dont_inline reset
#pragma dont_inline on
#pragma push
#pragma dont_inline off
#pragma optimize_for_size off
#pragma pop
#pragma push
#pragma dont_inline on
#pragma optimize_for_size on
#pragma pop
#pragma push
#pragma dont_inline off
#pragma dont_inline on
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma pop
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma pop
#pragma pop
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma pop
#pragma push
#pragma dont_inline on
#pragma scheduling 750
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma pop
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma optimize_for_size reset
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma push
#pragma scheduling 750
#pragma peephole off
#pragma optimize_for_size on
#pragma dont_inline on
#pragma optimize_for_size off
#pragma scheduling 603
#pragma optimize_for_size reset
#pragma scheduling reset
#pragma pop
#pragma pop
#pragma push
#pragma scheduling 750
#pragma peephole off
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma scheduling off
#pragma peephole off
#pragma dont_inline on
#pragma scheduling 603
#pragma scheduling reset
#pragma scheduling off
#pragma peephole off
#pragma dont_inline on
#pragma scheduling 603
#pragma scheduling reset
#pragma scheduling off
#pragma peephole off
#pragma dont_inline on
#pragma push
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma push
#pragma scheduling 750
#pragma dont_inline on
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma scheduling on
#pragma scheduling 750
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma scheduling off
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma scheduling reset
#pragma optimize_for_size reset
#pragma push
#pragma scheduling off
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma push
#pragma scheduling 7400
#pragma peephole off
#pragma pop
#pragma push
#pragma scheduling 603
#pragma push
#pragma peephole off
#pragma pop
#pragma pop
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma push
#pragma peephole off
#pragma scheduling 603
#pragma peephole reset
#pragma scheduling reset
#pragma pop
#pragma push
#pragma scheduling 603
#pragma peephole off
#pragma pop
#pragma dont_inline reset
#pragma peephole reset
#pragma scheduling reset
#pragma dont_inline reset
#pragma peephole reset
#pragma scheduling reset
#pragma push
#pragma optimization_level 1
#pragma scheduling 603
#pragma push
#pragma optimization_level 4
#pragma optimize_for_size off
#pragma scheduling off
#pragma peephole off
#pragma exceptions on
#pragma scheduling 603
#pragma scheduling reset
#pragma pop
#pragma pop
#pragma pop
#pragma scheduling 603
#pragma scheduling reset
s32 TRKTargetCPUMinorType(void) {
    return 0x54;
}
s32 TRKInitializeNub(void);
void TRKNubWelcome(void);
void TRKNubMainLoop(void);
s32 TRKTerminateNub(void);
static s32 TRK_mainError;
#pragma push
#pragma peephole on
s32 TRK_main(void) {
    TRK_mainError = TRKInitializeNub();

    if (!TRK_mainError) {
        TRKNubWelcome();
        TRKNubMainLoop();
    }

    return TRK_mainError = TRKTerminateNub();
}
