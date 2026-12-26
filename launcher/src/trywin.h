/* Gauntlet Launcher: "Try the controls" on the bind screen. The game itself runs without a window of its own and hands its pictures over
 * in shared memory (port/host/tryout.h); keys, mouse and controllers count once the player has taken control. */
#pragma once
#include "app.h"

enum { TRY_OFF, TRY_LOADING, TRY_LIVE, TRY_FAILED };
void try_start(Game *g);
void try_stop(void);                    /* ends the game at once: nothing in it is ever saved */
int try_state(void);
const char *try_error(void);
const Image *try_picture(void);         /* the newest one; NULL while there is none */
int try_shown(void);                    /* counts up with every picture the game finished */
void try_hold(int on);                  /* the player takes control, or lets go */
int try_held(void);
void try_reload(void);                  /* controls.ini was changed */
void try_wheel(float notches);
unsigned try_pad(void);                 /* the controller buttons the game hears: also of controllers the launcher can't */
void try_input(const unsigned char keys[256], float x, float y, int inside);   /* every frame; x, y: 0..1 in the picture */
