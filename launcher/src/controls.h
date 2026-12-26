/* Gauntlet Launcher: the game's controls file (controls.ini in the game folder; format in launcher/CONTROLS.md). */
#pragma once
#include "app.h"

#define CTL_SLOTS 3   /* keys per keyboard input; the controller rows use two */
typedef struct { const char *key, *label, *def; } CtlAction;   /* ini key, what the page shows, default value */
extern const CtlAction ctl_keys[], ctl_pad[];
extern const int ctl_nkeys, ctl_npad;
extern const char *const ctl_old_keys[5][2];   /* { GameCube button, the action that took its keyboard keys } */
const char *ctl_pad_name(unsigned bits);
unsigned ctl_pad_bit(const char *name);
const char *ctl_key_name(int vk, char *out, int cap);
#define CTL_WHEEL_UP 256   /* the mouse wheel, past the Windows key codes (port/sdk/pad.c WHEEL_UP, WHEEL_DOWN) */
#define CTL_WHEEL_DOWN 257
int ctl_split(const char *v, char out[CTL_SLOTS][24]);
