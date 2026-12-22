/* Button prompts that match the device in use (port/host/prompts.c). */
#ifndef PORT_PROMPTS_H
#define PORT_PROMPTS_H
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { PROMPT_A, PROMPT_B, PROMPT_X, PROMPT_Y, PROMPT_COUNT };

/* which picture the prompt for this GameCube button should show now: 0 = the game's own (GameCube), else a key
   that changes whenever the picture does */
int prompt_key(int which);
/* that picture, PROMPT_SIZE square RGBA; 0 if the game's own should be drawn */
#define PROMPT_SIZE 128
int prompt_image(int which, unsigned char* rgba);
HCURSOR prompt_cursor(void);              /* the menu pointer, or NULL */
const char* prompt_start_name(void);      /* what the Start button is called on this device, or NULL (GameCube) */

#ifdef __cplusplus
}
#endif
#endif
