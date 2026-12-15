/* Functions from 0x800A1864 to 0x800A18AC, found by decomp-toolkit.
 *
 * A separate translation unit, not part of sounds.c: every .sbss contribution
 * in this game starts 8-byte aligned, and sInputFlag sits at 0x80344C40 after a
 * 4-byte hole that ends sounds.c's .sbss (0x80344C20..0x80344C3C). In the Xbox
 * build the module right before TIMING.OBJ is STATS.OBJ, which also owns two
 * small flag objects; the real file name of this unit is unknown. */
#include "common.h"

u8 sInputFlag;
/* 8 bytes but lives in .bss (not .sbss): force via the .data section. */
__declspec(section ".data") static u8 sInputFlags[8];

void AudioClearInputFlag(void) {
    if ((u8) sInputFlag != 0) {
        sInputFlag = 0;
    }
}

#pragma optimize_for_size on
void AudioResetInput(void) {
    s32 i;

    sInputFlag = 0;
    for (i = 0; i < 4; i++) {
        sInputFlags[i] = 0;
    }
}
#pragma optimize_for_size reset
