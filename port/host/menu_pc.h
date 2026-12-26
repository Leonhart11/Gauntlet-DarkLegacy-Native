/* The mouse for the game's menus (port/host/menu_pc.c). Coordinates are the game's 512x384 2D screen. */
#ifndef PORT_MENU_PC_H
#define PORT_MENU_PC_H
#ifdef __cplusplus
extern "C" {
#endif

typedef struct PcMouse {
    int x, y;
    int inside;          /* over the game picture */
    int moved;           /* moved this frame */
    int lclick, rclick;  /* pressed this frame */
    int ldown;           /* the left button is held */
    int wheel;           /* notches this frame, + = up */
} PcMouse;

const PcMouse* pc_mouse(void);   /* this frame's mouse (read once per frame) */
int pc_wheel_notches(void);      /* notches since the last call, once per frame (pad.c: actions bound to the wheel) */
void pc_menu_owns_mouse(void);   /* a menu is on screen this frame: mouse buttons go to it, not to bound actions */
int pc_menu_mouse_owned(void);
void pc_mouse_clickable(void);   /* something outside the menus can be clicked this frame: the pointer shows also without cursor aim */
void pc_mouse_note_pad(void);
void pc_mouse_note_controller(void);   /* a controller (not keys) was used: hides the play pointer */    /* a pad or key was used (hides the pointer) */
int pc_mouse_active(void);
int pc_mouse_play_pointer(void);   /* the mouse was used after any controller: cursor aim follows it */
void pc_text_begin(void);        /* a text field is up this frame: keys type into it instead of pressing buttons */
int pc_text_active(void);
int pc_text_char(void);          /* next character typed this frame (8 = backspace), 0 when none */

#ifdef __cplusplus
}
#endif
#endif
