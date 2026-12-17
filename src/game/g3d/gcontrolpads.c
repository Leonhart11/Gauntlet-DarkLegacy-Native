/* game/g3d/gcontrolpads.c: .text 0x800CB060-0x800CB600. */
#include "types.h"
#include "game/g3d/gcontrolpads.h"
#include "dolphin/pad.h"
#include "game/g3d/g3dpad.h"
#include "game/sys/sysservice.h"

/* GameCube control-pad query layer. All seven function names are in the
 * Xbox build's gcontrolpads.obj, where they are C wrappers over
 * gcontrolpadmanager methods. */

typedef struct GPADMANAGER {
    /* 0x00 */ int count;
    /* 0x04 */ int pControllers;
    /* 0x08 */ PADStatus* status;
    /* 0x0C */ int map[4];
} GPADMANAGER;

/* Defined in mb/mb_blit.c as a C++ gcontrolpadmanager (game/gcontrolpadmanager.h);
 * this is its layout seen from C (pControllers = the four 1-byte gcontrolpad objects). */
extern GPADMANAGER gPadManager;


void G3DSetRumble(int padID, int rumble)
{
}

void G3DGetControlPadAnalogStick(f32* x, f32* y, int padID, int stickID)
{
    PADStatus* s = &gPadManager.status[gPadManager.map[padID]];

    switch (stickID) {
    case 0:
        G3DAnalogToStickXY(x, y, s->stickX, s->stickY);
        break;
    }
}

f32 G3DGetControlPadAnalog(int padID, int axisID)
{
    PADStatus* s = &gPadManager.status[gPadManager.map[padID]];
    f32 v;
    u8 unused[0x20];

    switch (axisID) {
    case 0:
        v = s->stickX / 70.0F;
        if (v < -1.0F) {
            v = -1.0F;
        }
        if (v > 1.0F) {
            v = 1.0F;
        }
        break;
    case 1:
        v = s->stickY / 70.0F;
        if (v < -1.0F) {
            v = -1.0F;
        }
        if (v > 1.0F) {
            v = 1.0F;
        }
        break;
    case 2:
        v = s->substickX / 70.0F;
        if (v < -1.0F) {
            v = -1.0F;
        }
        if (v > 1.0F) {
            v = 1.0F;
        }
        v = -1.0F * v;
        break;
    case 3:
        v = s->substickY / 70.0F;
        if (v < -1.0F) {
            v = -1.0F;
        }
        if (v > 1.0F) {
            v = 1.0F;
        }
        break;
    case 4:
        v = s->triggerLeft / 255.0F;
        break;
    case 5:
        v = s->triggerRight / 255.0F;
        break;
    case 6:
        v = s->analogA / 255.0F;
        break;
    case 7:
        v = s->analogB / 255.0F;
        break;
    default:
        v = 0.0F;
        break;
    }
    return v;
}

int G3DControlPadButtonPressed(int padID, int buttonID)
{
    PADStatus* s = &gPadManager.status[gPadManager.map[padID]];

    switch (buttonID) {
    case 0:
        if (s->button & 0x0001) {
            return 1;
        }
        return 0;
    case 1:
        if (s->button & 0x0002) {
            return 1;
        }
        return 0;
    case 2:
        if (s->button & 0x0008) {
            return 1;
        }
        return 0;
    case 3:
        if (s->button & 0x0004) {
            return 1;
        }
        return 0;
    case 4:
        if (s->button & 0x0100) {
            return 1;
        }
        return 0;
    case 5:
        if (s->button & 0x0800) {
            return 1;
        }
        return 0;
    case 6:
        if (s->button & 0x0400) {
            return 1;
        }
        return 0;
    case 7:
        if (s->button & 0x0200) {
            return 1;
        }
        return 0;
    case 8:
        if (s->button & 0x0010) {
            return 1;
        }
        return 0;
    case 9:
        if (s->button & 0x1000) {
            return 1;
        }
        return 0;
    case 10:
        if (s->substickX < -64) {
            return 1;
        }
        return 0;
    case 11:
        if (s->substickX > 64) {
            return 1;
        }
        return 0;
    case 12:
        if (s->substickY < -64) {
            return 1;
        }
        return 0;
    case 13:
        if (s->substickY > 64) {
            return 1;
        }
        return 0;
    case 14:
        if (s->button & 0x0020) {
            return 1;
        }
        return 0;
    case 15:
        if (s->button & 0x0040) {
            return 1;
        }
        return 0;
    default:
        return 0;
    }
}

/*
 * Same body as gcontrolpadmanager::Initialize (game/gcontrolpadmanager.h),
 * which this C unit cannot call (the method is C++; mb_blit.c uses it).
 * Xbox G3DReadControlPadStates is a 10-byte wrapper around the manager; here
 * the body must stay a separate inline: written directly in
 * G3DReadControlPadStates the code changes. maskA/maskB are never read, but
 * removing them changes the code.
 */
static inline void gPadManagerReadStates(GPADMANAGER* manager)
{
    u32 maskA = 0;
    u32 maskB = 0;
    int i;
    s8 err;
    u32 bit;

    manager->count = 0;
    manager->status = G3DGetPadStatusBuffer();
    for (i = 0; i < 4; i++) {
        bit = PAD_CHAN0_BIT >> i;
        err = manager->status[i].err;

        switch (err) {
        case PAD_ERR_NO_CONTROLLER:
            maskA |= bit;
            /* fallthrough */
        case PAD_ERR_TRANSFER:
        case PAD_ERR_NOT_READY:
        case PAD_ERR_NONE:
            maskB |= bit;
            manager->map[manager->count] = i;
            manager->count++;
            break;
        }
    }
}

void G3DReadControlPadStates(void)
{
    gPadManagerReadStates(&gPadManager);
}

int G3DGetActivePadCount(void)
{
    return gPadManager.count;
}

int G3DIsPadEnabled(int index)
{
    if (index >= gPadManager.count) {
        return 0;
    }
    return 1;
}
