#ifndef GAME_GAME_GAMEDEFS_H
#define GAME_GAME_GAMEDEFS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Debug/game option words: Xbox misc.h struct OPTIONS (Id=2246, size 0x30, same
 * fields). The GameCube object is Options (.bss 0x80257590, 0x30 bytes). */
typedef struct OPTIONS {
    /* 0x00 */ s32 no_damage;
    /* 0x04 */ s32 unlimited;
    /* 0x08 */ s32 gen_active;
    /* 0x0C */ s32 players;
    /* 0x10 */ s32 items;
    /* 0x14 */ s32 showcam;
    /* 0x18 */ s32 fly;
    /* 0x1C */ s32 showfps;
    /* 0x20 */ s32 showpos;
    /* 0x24 */ s32 startwave;
    /* 0x28 */ s32 testai;
    /* 0x2C */ s32 skip;
} OPTIONS;

extern OPTIONS Options;
extern s32 doprint;

extern s32 recording_now;          /* PS2 gamedefs.c global; game_init_once clears it, as on PS2 */

/* PS2 gamedefs.c globals (game_mode holds one of the M_* / MA_* / MG_* ids from
 * game/gamemode.h). */
extern s32 NumLivePlayers;
extern s32 NumVirtualPlayers;
extern s32 NumInGamePlayers;
extern s32 NumActivePlayers;
extern s32 help;
extern s32 timer2;
extern s32 timer1;
extern s32 game_mode;

void default_options(void);
void load_options(void);
void SetNumPlayers(s32 nplayers, s32 gameplayers, s32 liveplayers);

#ifdef __cplusplus
}
#endif

#endif
