/*
 * game/audio/err.c - Xbox ERR.OBJ; .text 0x800D5260-0x800D5264.
 */
#include "types.h"
#include "game/audio/err.h"

/* 0x800D5260  empty error stop, called after every "DCSFATAL: " message
 * (list_verify, bank.c). Xbox ERR.OBJ has two empty functions, ErrorDie and
 * Assert (1 byte each); GC keeps one, alone in this unit, so its position
 * cannot tell which. GUESS: ErrorDie rather than Assert, because it ends
 * fatal messages and takes no condition. */
void ErrorDie(void) {
}
