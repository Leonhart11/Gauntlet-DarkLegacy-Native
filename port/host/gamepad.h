/* Game controllers for the PC host (gamepad.c): SDL2 when SDL2.dll is beside the program, else XInput. */
#ifndef PORT_GAMEPAD_H
#define PORT_GAMEPAD_H

#ifdef __cplusplus
extern "C" {
#endif

/* buttons, as XInput's masks; LT/RT are the triggers pressed past 160 of 255 (gamepad users set them) */
#define GP_DUP 0x0001
#define GP_DDOWN 0x0002
#define GP_DLEFT 0x0004
#define GP_DRIGHT 0x0008
#define GP_START 0x0010
#define GP_BACK 0x0020
#define GP_LS 0x0040
#define GP_RS 0x0080
#define GP_LB 0x0100
#define GP_RB 0x0200
#define GP_A 0x1000
#define GP_B 0x2000
#define GP_X 0x4000
#define GP_Y 0x8000
#define GP_LT 0x10000
#define GP_RT 0x20000

/* which button labels a device has, for the on-screen prompts */
enum { PAD_STYLE_GAMECUBE, PAD_STYLE_XBOX, PAD_STYLE_PLAYSTATION, PAD_STYLE_NINTENDO, PAD_STYLE_KEYBOARD };

typedef struct GamepadState {
    unsigned buttons;
    int lx, ly, rx, ry;   /* -32768..32767, up and right positive */
    int lt, rt;           /* 0..255 */
    int style;            /* PAD_STYLE_... */
} GamepadState;

void gamepad_init(void);
void gamepad_update(void);                        /* once per read of all pads */
int gamepad_get(int slot, GamepadState* out);     /* slot 1-8; 0 when nothing is there */
int gamepad_builtin(void);                         /* on a handheld: the slot of its own controls, 0 none (yet) */
void gamepad_rumble(int slot, float strength);   /* 0 stops; 0..1 how hard (the game's vibe level) */
void gamepad_rumble_all_off(void);              /* quitting: no pad left buzzing */

#ifdef __cplusplus
}
#endif
#endif
