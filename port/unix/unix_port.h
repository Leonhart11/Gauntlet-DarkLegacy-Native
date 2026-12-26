/* Linux and Mac: what the files in port/unix share. */
#ifndef UNIX_PORT_H
#define UNIX_PORT_H
#include <windows.h>
const char* unix_exe_dir(void);                 /* the program's folder, with '/' at the end */
int unix_has_arg(const char* name);
const char* unix_arg_value(const char* name);
void unix_setup(void);                          /* unix_setup.c: the game's files from the player's disc image, before the game starts */
void* unix_sdl_symbol(const char* name);        /* win_media.c */
unsigned char* unix_bits(HBITMAP b);            /* win_image.c */
/* a plain picture on the screen before the game has its window (win_media.c) */
int unix_screen_open(int* w, int* h);           /* 0: there is no screen */
int unix_screen_show(const void* bgrx);         /* 0: the player wants to leave */
void unix_screen_close(void);
#endif
