/* TRK_MINNOW_DOLPHIN/Os/dolphin/targcont.c: 0x800E304C-0x800E3080. Split from src/auto/text_800DE928.c by address (file boundaries from sabishii-bit's Gauntlet decomp). */
#include "common.h"
void TRKSwapAndGo(void);
s32 TRKTargetContinue(void);
#pragma scheduling off
#pragma scheduling reset
#pragma push
#pragma scheduling off
#pragma pop
#pragma push
#pragma dont_inline on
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
#pragma scheduling 401
#pragma scheduling reset
#pragma push
#pragma scheduling 750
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
void TRKTargetSetStopped(s32 stop);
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
void TRKTargetSetStopped(s32 arg0);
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
#pragma push
#pragma peephole on
#pragma pop
#pragma push
#pragma scheduling 603
#pragma pop
#pragma scheduling 401
#pragma push
#pragma scheduling 750
#pragma pop
#pragma scheduling reset
#pragma peephole off
#pragma peephole reset
void ReserveEXI2Port(void);
#pragma pop
#pragma push
#pragma peephole off
void UnreserveEXI2Port(void);
#pragma pop
#pragma scheduling reset
void TRKSwapAndGo(void);
#pragma push
#pragma scheduling 603
s32 TRKTargetContinue(void) {
    TRKTargetSetStopped(0);
    UnreserveEXI2Port();
    TRKSwapAndGo();
    ReserveEXI2Port();
    return 0;
}
