/* code/game/gamedefs.c: 0x8005207C-0x80052134 (Xbox GAMEDEFS.OBJ; its save_options and
 * UpdateDoPrint have no GC body). */
#include "types.h"
#include "code/game/gamedefs.h"
#include "code/game/gamemain.h"
#include "code/game/options.h"
#ifdef PLATFORM_PC
#include "../../../port/host/net_game.h"
#endif

/* .bss 0x80257590 (0x30 bytes), the whole of this TU's .bss in splits.txt. */
OPTIONS Options;

void SetNumPlayers(s32 nplayers, s32 gameplayers, s32 liveplayers)
{
    NumActivePlayers = nplayers;
    if (gameplayers < 0) {
        gameplayers = 0;
    } else if (gameplayers > 4) {
        gameplayers = 4;
    }
    NumInGamePlayers = gameplayers;
#ifdef PLATFORM_PC
    nplayers = net_party(nplayers);   /* online: the level is made for the host's party */
#endif
    if (Options.players == 0) {
        NumVirtualPlayers = nplayers;
    } else {
        NumVirtualPlayers = Options.players;
    }
    NumLivePlayers = liveplayers;
}

/* Empty: 4 bytes on GC (blr), 1 byte on Xbox (GAMEDEFS.OBJ). game_main calls it
 * in its restart sequence. */
void load_options(void)
{
}

void default_options(void)
{
    Options.no_damage = 0;
    Options.unlimited = 0;
    Options.gen_active = 3;
    Options.fly = 0;
    Options.showfps = 1;
    Options.showpos = 0;
    Options.players = 0;
    Options.items = 0;
    Options.showcam = 0;
    Options.startwave = 512;
    Options.testai = 0;
    Options.skip = 0;
    init_prefs();
}

/* this file's .sbss (0x80344758..0x80344780), in reverse address order: MWCC
 * allocates .sbss in reverse order of definition (swapping doprint and recording_now
 * fails). PS2 gamedefs.c lists these globals in the same order. */
s32 game_mode;
s32 timer1;
s32 timer2;
s32 help;
s32 NumActivePlayers;
s32 NumInGamePlayers;
s32 NumVirtualPlayers;
s32 NumLivePlayers;
s32 doprint;
s32 recording_now;
