#ifndef _DOLPHIN_HW_REGS_H_
#define _DOLPHIN_HW_REGS_H_

#include "common.h"

extern volatile u16 __DSPRegs[32] : 0xCC005000;
extern volatile u16 __MEMRegs[64] : 0xCC004000;
extern volatile u32 __AIRegs[8] : 0xCC006C00;
extern volatile u32 __EXIRegs[16] : 0xCC006800;

#endif
