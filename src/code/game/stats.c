/* STATS.OBJ (file name from the Xbox build): two small flag objects and the
 * functions that clear them, at 0x800A1864..0x800A18AC.
 *
 * Evidence for the unit: every .sbss contribution in this game starts 8-byte
 * aligned, and StartSessionFlag sits at 0x80344C40 after a 4-byte hole that
 * ends sounds.c's .sbss, so this is a unit of its own after sounds.c (timing.c
 * follows in .text; tower.c's .sbss follows in .sbss). The Xbox link order has
 * STATS.OBJ in exactly that place (SOUNDS, STATS, TIMING, TOWER).
 * Names: Xbox PDB STATS.OBJ statics StartSessionFlag (u8) and StartGameFlag
 * (u8[4]). The retail Xbox XBE keeps only two STATS.OBJ functions, with the
 * same bodies as the two here: StatInitFlags (0xD bytes, clears the u8 and the
 * u8[4]; called from game_init_once) and StatCloseAll (0x11 bytes, clears
 * StartSessionFlag if set; called from game_main's soft reset). */
#include "common.h"
#include "code/game/stats.h"

u8 StartSessionFlag;
/* 4 bytes, so it would go to .sbss by default; the target has it in .bss
 * (0x8028BCB8). The ".data" section request does that (it is uninitialised;
 * MWCC rejects ".bss" as a section name here). */
__declspec(section ".data") static u8 StartGameFlag[4];

void StatCloseAll(void) {
    if ((u8) StartSessionFlag != 0) {
        StartSessionFlag = 0;
    }
}

#pragma optimize_for_size on
void StatInitFlags(void) {
    s32 i;

    StartSessionFlag = 0;
    for (i = 0; i < 4; i++) {
        StartGameFlag[i] = 0;
    }
}
#pragma optimize_for_size reset
