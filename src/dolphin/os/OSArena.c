/* dolphin/os/OSArena.c: 0x80105818-0x80105838. From sabishii-bit's Gauntlet decomp (dolphin/os/OSArena.c), names mapped to this project's symbols. */
#include <dolphin/types.h>

static void* __OSArenaHi;
static void* __OSArenaLo = (void*)-1;

void* OSGetArenaHi(void) {
    return __OSArenaHi;
}

void* OSGetArenaLo(void) {
    return __OSArenaLo;
}

void OSSetArenaHi(void* newHi) {
    __OSArenaHi = newHi;
}

void OSSetArenaLo(void* newLo) {
    __OSArenaLo = newLo;
}
