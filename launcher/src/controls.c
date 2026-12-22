/* The controls file the game reads at start: controls.ini in the game folder (format in launcher/CONTROLS.md).
 * The defaults here are the port's own (port/sdk/pad.c), so a missing file or key plays as before. */
#include "controls.h"
#include <stdio.h>
#include <string.h>

/* The game's inputs, in the order the Controls page lists them. The ini keys keep the GameCube names the game
 * reads (controls.ini stays as it was); the labels say what each one does, as the game's code has it
 * (src/code/game/controls.c special_btn_masks, pmotion.c, player.c mini_inventory_update). The button jobs are
 * those of the Default control style; the in-game Options > Controls styles move some of them. */
const CtlAction ctl_keys[] = {
    { "StickUp", "Move up", "87" }, { "StickDown", "Move down", "83" }, { "StickLeft", "Move left", "65" }, { "StickRight", "Move right", "68" },
    /* the actions: each presses whichever GameCube button the player's in-game control style gives it, so one row
     * does the same job in every style (QuickAttack presses A, which is also accept in menus) */
    { "QuickAttack", "Attack / accept", "74,32,1" }, { "HeavyAttack", "Heavy attack", "73,2" }, { "Magic", "Magic", "76,4" },
    { "Turbo", "Turbo / block", "75,5" }, { "Charge", "Charge", "81,6" },
    { "Z", "Team combo", "85" }, { "R", "Strafe", "69" }, { "Start", "Pause menu", "13,27" },
    { "DUp", "Item bar: open / use", "38" }, { "DDown", "Item bar: close", "40" }, { "DLeft", "Previous item", "37" }, { "DRight", "Next item", "39" },
    /* keyboard and mouse only: flips [Keyboard] CursorAim (1 cursor aim, 0 movement aim), which the game writes too */
    { "AimMode", "Switch aim mode", "84" },
};
/* GameCube buttons the keyboard no longer binds directly (their actions above do it): kept empty in the file so the
 * game's own defaults for them don't come back; older files have their keys moved into the action (ctl_migrate) */
const char *const ctl_old_keys[5][2] = { { "A", "QuickAttack" }, { "Y", "HeavyAttack" }, { "X", "Magic" }, { "B", "Turbo" }, { "L", "Charge" } };
const int ctl_nkeys = sizeof ctl_keys / sizeof ctl_keys[0];
const CtlAction ctl_pad[] = {
    { "A", "Attack / accept", "A" }, { "B", "Turbo, block / back", "B" }, { "X", "Magic", "X" }, { "Y", "Heavy attack", "Y" },
    { "Z", "Team combo", "RB,Back" }, { "L", "Charge", "LT" }, { "R", "Strafe", "RT" }, { "Start", "Pause menu", "Start" },
    { "DUp", "Item bar: open / use", "DUp" }, { "DDown", "Item bar: close", "DDown" }, { "DLeft", "Previous item", "DLeft" }, { "DRight", "Next item", "DRight" },
};
const int ctl_npad = sizeof ctl_pad / sizeof ctl_pad[0];

/* XInput buttons by the names the file uses */
static const struct { const char *name, *shown; unsigned bit; } xbtn[] = {
    { "A", "A", 0x1000 }, { "B", "B", 0x2000 }, { "X", "X", 0x4000 }, { "Y", "Y", 0x8000 },
    { "LB", "LB", 0x0100 }, { "RB", "RB", 0x0200 }, { "LT", "LT", PADB_LT }, { "RT", "RT", PADB_RT },
    { "Back", "Back / View", 0x0020 }, { "Start", "Start / Menu", 0x0010 }, { "LS", "Left stick click", 0x0040 }, { "RS", "Right stick click", 0x0080 },
    { "DUp", "D-pad up", 0x0001 }, { "DDown", "D-pad down", 0x0002 }, { "DLeft", "D-pad left", 0x0004 }, { "DRight", "D-pad right", 0x0008 },
};
const char *ctl_pad_name(unsigned bits) {   /* the first button held, as the file names it */
    for (int i = 0; i < (int)(sizeof xbtn / sizeof xbtn[0]); i++) if (bits & xbtn[i].bit) return xbtn[i].name;
    return NULL;
}
const char *ctl_pad_list(int i) { return i >= 0 && i < (int)(sizeof xbtn / sizeof xbtn[0]) ? xbtn[i].name : NULL; }
const char *ctl_pad_shown(const char *name) {
    for (int i = 0; i < (int)(sizeof xbtn / sizeof xbtn[0]); i++) if (!strcmp(xbtn[i].name, name)) return xbtn[i].shown;
    return name;
}

/* a key's name, as a keyboard shows it */
const char *ctl_key_name(int vk, char *out, int cap) {
    static const struct { int vk; const char *name; } k[] = {
        { 1, "Left mouse" }, { 2, "Right mouse" }, { 4, "Middle mouse" }, { 5, "Mouse back" }, { 6, "Mouse forward" }, { 8, "Backspace" }, { 9, "Tab" }, { 13, "Enter" }, { 16, "Shift" }, { 17, "Ctrl" }, { 18, "Alt" }, { 19, "Pause" }, { 20, "Caps Lock" },
        { 27, "Esc" }, { 32, "Space" }, { 33, "Page Up" }, { 34, "Page Down" }, { 35, "End" }, { 36, "Home" },
        { 37, "Left" }, { 38, "Up" }, { 39, "Right" }, { 40, "Down" }, { 45, "Insert" }, { 46, "Delete" },
        { 91, "Windows" }, { 93, "Menu" }, { 106, "Num *" }, { 107, "Num +" }, { 109, "Num -" }, { 110, "Num ." }, { 111, "Num /" },
        { 144, "Num Lock" }, { 145, "Scroll Lock" }, { 160, "Left Shift" }, { 161, "Right Shift" }, { 162, "Left Ctrl" }, { 163, "Right Ctrl" },
        { 164, "Left Alt" }, { 165, "Right Alt" }, { 186, ";" }, { 187, "=" }, { 188, "," }, { 189, "-" }, { 190, "." }, { 191, "/" },
        { 192, "`" }, { 219, "[" }, { 220, "\\" }, { 221, "]" }, { 222, "'" },
    };
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) { snprintf(out, cap, "%c", vk); return out; }
    if (vk >= 96 && vk <= 105) { snprintf(out, cap, "Num %d", vk - 96); return out; }
    if (vk >= 112 && vk <= 135) { snprintf(out, cap, "F%d", vk - 111); return out; }
    for (int i = 0; i < (int)(sizeof k / sizeof k[0]); i++) if (k[i].vk == vk) { snprintf(out, cap, "%s", k[i].name); return out; }
    snprintf(out, cap, "Key %d", vk); return out;
}

/* "74,32" -> { "74", "32" }: up to CTL_SLOTS values */
int ctl_split(const char *v, char out[CTL_SLOTS][24]) {
    int n = 0; for (int i = 0; i < CTL_SLOTS; i++) out[i][0] = 0;
    while (*v && n < CTL_SLOTS) {
        while (*v == ' ' || *v == ',') v++;
        int L = 0; while (v[L] && v[L] != ',') L++;
        while (L && v[L - 1] == ' ') L--;
        if (L) { snprintf(out[n], 24, "%.*s", L, v); n++; }
        v += L; while (*v && *v != ',') v++;
    }
    return n;
}
