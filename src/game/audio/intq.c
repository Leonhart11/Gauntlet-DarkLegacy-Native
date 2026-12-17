/*
 * game/audio/intq.c - Xbox INTQ.OBJ (PS2 SPU interrupt and key-off shims);
 * .text 0x800D5264-0x800D52C4. GC keeps the Xbox functions in reverse order.
 */
#include "types.h"
#include "game/audio/intq.h"
#include "game/g3d/g3dMath3D.h"

/* Xbox lists ERR.OBJ, INTQ.OBJ and MEMPOOL.OBJ as separate objects after DCS,
 * and INTQ's data include ap and sIntEnable. As a unit of its own between
 * dcsdrv.o and mempool.o, this .bss (ap) and .sbss (sIntEnable, padded to 8)
 * fill the gaps that dcsdrv.c and mempool.c leave; main.dol matches. */
alarm_param_s ap; /* Xbox INTQ ap (alarm_param_s), written by spuSetKOFF */
/* GUESS: sIntEnable rather than INTQ's other words bIRQ/sNumActiveEndFuncs;
 * GC keeps one word, read only by spuIntEnable. Xbox spuIntEnable is 6 bytes,
 * which fits a load of a global and ret, but also the stubs' mov eax,1; ret. */
s32 sIntEnable;

/* 0x800D5264  Xbox INTQ spuIntRemoveMany: stub, returns 1. Called with a
 * voice bit mask (update_chinfo). */
s32 spuIntRemoveMany(s32 bits) {
    return 1;
}

/* 0x800D526C  Xbox INTQ spuIntRemoveOne: stub, returns 1. Called with one
 * voice index (dcs.c). */
s32 spuIntRemoveOne(s32 voice) {
    return 1;
}

/* 0x800D5274  Xbox INTQ spuIntAdd: stub, returns 1. adstream.c registers an
 * SPU address interrupt for a voice with a callback. */
s32 spuIntAdd(u32 address, s32 voice, void* callback, s32 arg) {
    return 1;
}

/* 0x800D527C  Xbox INTQ spuIntEnable: returns sIntEnable and ignores both
 * arguments. adstream.c calls it as r = spuIntEnable(0, 0) ...
 * spuIntEnable(0, r), the save/restore pattern of an interrupt enable. */
s32 spuIntEnable(s32 core, s32 enable) {
    return sIntEnable;
}

/* 0x800D5284  Xbox INTQ spuSetKOFF: OR the voice bits into ap.koff[core],
 * then call the empty g3dMath3D stub mathStub1 with core | 0x1600 (the PS2
 * libsd SD_S_KOFF switch, as in sceSdSetSwitch(core | SD_S_KOFF, bits)). */
void spuSetKOFF(s32 core, u32 bits) {
    ap.koff[core] |= bits;
    mathStub1__Fv(core | 0x1600);
}
