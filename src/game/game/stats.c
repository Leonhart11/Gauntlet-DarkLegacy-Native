/* STATS.OBJ (file name from the Xbox build): two small flag objects and the
 * functions that clear them, at 0x800A1864..0x800A18AC.
 *
 * Evidence for the name: every .sbss contribution in this game starts 8-byte
 * aligned, and sInputFlag sits at 0x80344C40 after a 4-byte hole that ends
 * sounds.c's .sbss, so this is a unit of its own after sounds.c (timing.c
 * follows in .text; tower.c's .sbss follows in .sbss).
 * The Xbox link order has STATS.OBJ in exactly that place (SOUNDS, STATS,
 * TIMING, TOWER), and STATS.OBJ also owns two small flag objects
 * (StartSessionFlag, StartGameFlag). GUESS: which Xbox Stat* functions these
 * two are; their names here are the earlier descriptive ones. AudioResetInput
 * (from game_init_data) fits StatInitFlags (0xD bytes, clears both flags), but
 * the objects differ: Xbox flags are 4 bytes apart, sInputFlags is 8 bytes,
 * and no Xbox Stat* body is small enough for AudioClearInputFlag's test. */
#include "common.h"
#include "game/game/stats.h"

u8 sInputFlag;
/* 8 bytes, so it would go to .sbss by default; the target has it in .bss
 * (0x8028BCB8). The ".data" section request does that (it is uninitialised). */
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
