/*
 * game/audio/err.c - Xbox ERR.OBJ; .text 0x800D5260-0x800D5264.
 */
#include "types.h"
#include "game/audio/err.h"

/* 0x800D5260  Xbox ERR.OBJ ErrorDie (PDB: void(), 1 byte); empty error stop,
 * called after every "DCSFATAL: " message (list_verify, readVags). Not ERR's
 * other empty function Assert (PDB: void(int true)): every call site
 * branches straight from printf with no argument set up in r3. */
void ErrorDie(void) {
}
