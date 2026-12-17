/* game/game/gamedefs.c: 0x8005207C-0x80052134 (Xbox GAMEDEFS.OBJ; its save_options and
 * UpdateDoPrint have no GC body). */
#include "types.h"
#include "game/game/gamedefs.h"
#include "game/game/gamemain.h"
#include "game/ui/options.h"

/* .bss 0x80257590 (0x30 bytes), the whole of this TU's .bss in splits.txt. */
OPTIONS gGameOptions;

void SetNumPlayers(s32 joined, s32 live, s32 playing)
{
    num_joined_players = joined;
    if (live < 0) {
        live = 0;
    } else if (live > 4) {
        live = 4;
    }
    num_live_players = live;
    if (gGameOptions.players == 0) {
        gNumPlayers = joined;
    } else {
        gNumPlayers = gGameOptions.players;
    }
    num_playing_players = playing;
}

/* Empty: 4 bytes on GC (blr), 1 byte on Xbox (GAMEDEFS.OBJ). game_main calls it
 * in its restart sequence. */
void load_options(void)
{
}

void default_options(void)
{
    gGameOptions.no_damage = 0;
    gGameOptions.unlimited = 0;
    gGameOptions.gen_active = 3;
    gGameOptions.fly = 0;
    gGameOptions.showfps = 1;
    gGameOptions.showpos = 0;
    gGameOptions.players = 0;
    gGameOptions.items = 0;
    gGameOptions.showcam = 0;
    gGameOptions.startwave = 512;
    gGameOptions.testai = 0;
    gGameOptions.skip = 0;
    init_prefs();
}

/* this file's .sbss (0x80344758..0x80344760), in reverse address order: MWCC
 * allocates .sbss in reverse order of definition (swapping them fails) */
s32 doprint;
s32 lbl_80344758;
