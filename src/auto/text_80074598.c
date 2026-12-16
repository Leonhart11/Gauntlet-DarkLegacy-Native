/* Functions from 0x80074598 to 0x80074640, found by decomp-toolkit. */
#include "common.h"
#include "game/game/player.h"
#include "game/ui/options.h"

void init_prefs(void) {
    u8 *p = (u8 *)optglobals;
    *(s32 *)(p + 0x88) = 1;
    *(s32 *)(p + 0x80) = 0x80;
    *(s32 *)(p + 0x84) = 0x80;
    *(s32 *)(p + 0x8C) = 0;
    *(s32 *)(p + 0x90) = 0;
    *(s32 *)(p + 0x94) = 1;
    *(s32 *)(p + 0x98) = 0;
    *(s32 *)(p + 0x9C) = 0;
}

s32 PlayerAttacking(s32 arg0, s32 arg1) {
    u8 *p = ((u8 *)gPlayers) + arg0 * 0x335C;
    s32 v = *(s32 *)(p + 0x8F0);
    if (v >= 0xB) {
        return 1;
    }
    if (arg1 <= 1 && (v == 2 || v == 5 || v == 0xA)) {
        return 1;
    }
    if (arg1 <= 0 && *(s32 *)(p + 0x8F0) > 1) {
        return 1;
    }
    return 0;
}
