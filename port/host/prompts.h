/* Button prompts that match the device in use (port/host/prompts.c). */
#ifndef PORT_PROMPTS_H
#define PORT_PROMPTS_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { PROMPT_A, PROMPT_B, PROMPT_X, PROMPT_Y, PROMPT_COUNT };

/* which picture the prompt for this GameCube button should show now: 0 = the game's own (GameCube), else a key
   that changes whenever the picture does. player: 1-8, whose device it is about; 0: the device player 1 used last */
int prompt_key(int which, int player);
/* that picture, PROMPT_SIZE square RGBA; 0 if the game's own should be drawn */
#define PROMPT_SIZE 128
int prompt_image(int which, int player, unsigned char* rgba);
/* the mouse pointer, or NULL; style = the Cursor setting; colour 0 no hero yet, 1-4 yellow, blue, red, green
   (class_id + 1); px = its size */
HCURSOR prompt_cursor(int style, int colour, int px);
const char* prompt_start_name(int player);      /* what the Start button is called on this player's device (as above), or NULL (GameCube) */

#ifdef __cplusplus
}
#endif
#endif
