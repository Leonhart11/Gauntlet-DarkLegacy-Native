/* game/gcontrolpadmanager.h: the control-pad manager classes (names from the Xbox build's PDB).
 *
 * Included by code/mb/mb_blit.c, which owns the global gPadManager object. That unit is built with -sym on, so the
 * functions whose bodies come from this header (Initialize, the destructors and the gcontrolpad constructor) go to
 * a separate ".text" section that the linker places after the unit's main one, while their extab entries stay in
 * code-generation order.
 */
#ifndef GAME_GCONTROLPADMANAGER_H
#define GAME_GCONTROLPADMANAGER_H

#include "types.h"
#include "dolphin/pad.h"
#include "gc/sysservice.h"

/* Xbox gcontrolpad has no data members (an empty class, size 1). */
class gcontrolpad {
public:
    gcontrolpad() {}
    ~gcontrolpad() {}
};

class gcontrolpadmanager_c {
public:
    /* 0x00 */ int mNumActiveControlPads;
    /* 0x04 */ gcontrolpad pControllers[MAX_PLAYERS];

    gcontrolpadmanager_c() {}
    ~gcontrolpadmanager_c() {}
    void Initialize() { mNumActiveControlPads = 0; }
};

/* 0x00/0x04 are the Xbox gcontrolpadmanager_c fields; Xbox gcontrolpadmanager
 * has XBGAMEPAD data from 0x08, so status/map are GameCube-only (offsets from
 * Initialize and shell3d/gcontrolpads.c's GPADMANAGER view). */
class gcontrolpadmanager : public gcontrolpadmanager_c {
public:
    /* 0x08 */ PADStatus *status;
    /* 0x0C */ int map[MAX_PLAYERS];

    gcontrolpadmanager() {}
    ~gcontrolpadmanager() {}

    void Initialize() {
        u32 maskA;
        u32 maskB;
        s32 i;
        u32 bit;
        s32 pad[2];

        maskA = 0;
        maskB = 0;
        mNumActiveControlPads = 0;
        status = G3DGetPadStatusBuffer();
        for (i = 0; i < MAX_PLAYERS; i++) {
            bit = 0x80000000 >> i;
            switch (status[i].err) {
            case -1:
                maskA |= bit;
            case -3:
            case -2:
            case 0:
                maskB |= bit;
                map[mNumActiveControlPads] = i;
                mNumActiveControlPads++;
                break;
            }
        }
    }
};

#endif
