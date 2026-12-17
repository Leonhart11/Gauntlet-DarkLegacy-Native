/* game/game/timing.c: 0x800A18AC-0x800A18E8 (Xbox TIMING.OBJ). */
#include "game/game/timing.h"

/* The game's profiling timers: descriptors 0x80124458..0x80124C70 (.data),
 * blits 0x8028BCC0..0x8028BDE8 and samples 0x8028BDE8..0x8028C288 (.bss).
 * The count is Xbox GAME_TIMERS (74, misc.h) and TimerDesc has the layout of
 * Xbox TIMERDESCFYB {name[16], level, color, precision}.  Colors are packed
 * RGB. */
// lint-allow-next-line FM007: Descriptor colors are the retail packed RGB palette consumed by the timer renderer, not memory offsets or machine instructions.
TimerDesc timer_descs[74] = {
    {"GAME           ", 0, 0xffffff, 0},
    {"TEMP1          ", 1, 0xffff, 0},
    {"TEMP2          ", 1, 0xffff, 0},
    {"TEMP3          ", 1, 0xffff, 0},
    {"TEMP4          ", 1, 0xffff, 0},
    {"GAMELOOP       ", 1, 0xffff, 0},
    {"COLLIDE        ", 2, 0xffff00, 0},
    {"SETUP          ", 3, 0xff00, 0},
    {"WORLDCOL       ", 3, 0xff00, 0},
    {"OBJCOL         ", 4, 0xff6000, 0},
    {"BTRICOL        ", 5, 0x804040, 0},
    {"TRICOL         ", 5, 0x804040, 0},
    {"NEXTGRID       ", 4, 0xff6000, 0},
    {"DYNAMIC        ", 4, 0xff6000, 0},
    {"COLLIDE WALLS  ", -2, 0xffff00, 0},
    {"COLLIDE FLOORS ", -2, 0xffff00, 0},
    {"ITEMS          ", 2, 0xffff00, 1},
    {"ANIM           ", 3, 0xff00, 1},
    {"GENERATORS     ", 3, 0xff00, 1},
    {"ENEMIES        ", 2, 0xffff00, 0},
    {"AI             ", 3, 0xff00, 0},
    {"CHECK VACANCY  ", 4, 0xff6000, 0},
    {"AI 0           ", -4, 0xff6000, 0},
    {"AI 1           ", -4, 0xff6000, 0},
    {"AI 2           ", -4, 0xff6000, 0},
    {"AI 3           ", -4, 0xff6000, 0},
    {"AI 4           ", -4, 0xff6000, 0},
    {"AI 5           ", -4, 0xff6000, 0},
    {"AI 6           ", -4, 0xff6000, 0},
    {"AI 7           ", -4, 0xff6000, 0},
    {"AI 8           ", -4, 0xff6000, 0},
    {"AI 9           ", -4, 0xff6000, 0},
    {"AI 10          ", -4, 0xff6000, 0},
    {"AI 11          ", -4, 0xff6000, 0},
    {"AI 12          ", -4, 0xff6000, 0},
    {"AI 13          ", -4, 0xff6000, 0},
    {"AI 14          ", -4, 0xff6000, 0},
    {"AI 15          ", -4, 0xff6000, 0},
    {"AI 16          ", -4, 0xff6000, 0},
    {"AI 17          ", -4, 0xff6000, 0},
    {"AI 18          ", -4, 0xff6000, 0},
    {"AI 19          ", -4, 0xff6000, 0},
    {"AI 20          ", -4, 0xff6000, 0},
    {"AI 21          ", -4, 0xff6000, 0},
    {"AI 22          ", -4, 0xff6000, 0},
    {"AI 23          ", -4, 0xff6000, 0},
    {"AI 24          ", -4, 0xff6000, 0},
    {"AI 25          ", -4, 0xff6000, 0},
    {"AI 26          ", -4, 0xff6000, 0},
    {"AI 27          ", -4, 0xff6000, 0},
    {"AI 28          ", -4, 0xff6000, 0},
    {"AI 29          ", -4, 0xff6000, 0},
    {"AI 30          ", -4, 0xff6000, 0},
    {"ANIM           ", 3, 0xff00, 0},
    {"COL WALL/FLOOR ", 3, 0xff00, 0},
    {"COL PLAYERS    ", 3, 0xff00, 0},
    {"COL ENEMIES    ", 3, 0xff00, 0},
    {"COL ITEMS      ", 3, 0xff00, 0},
    {"PLAYERS        ", 2, 0xffff00, 0},
    {"PMOTION        ", 3, 0xff00, 0},
    {"COLLIDE        ", 4, 0xff6000, 0},
    {"COLPLAYER      ", -4, 0x804040, 0},
    {"COLENEMY       ", -4, 0x804040, 0},
    {"COLITEM        ", -5, 0xff00, 0},
    {"COLWALLS       ", -4, 0x804040, 0},
    {"ANIM           ", 4, 0xff6000, 0},
    {"GETTARGET      ", 4, 0xff6000, 0},
    {"SFX            ", 2, 0xffff00, 0},
    {"COLPLAYER      ", -4, 0xff00, 0},
    {"COLENEMY       ", -4, 0xff00, 0},
    {"COLITEM        ", -3, 0xff00, 0},
    {"COLWALLS       ", -4, 0xff00, 0},
    {"AUDIOQUE       ", 1, 0xffff, 0},
    {"CAMERA         ", 1, 0xffff, 0},
};

/* Xbox InitGameTimers: TIMING.OBJ's only function, 0x1A bytes on Xbox, which
 * is exactly one cdecl call with four immediate arguments. */
void InitGameTimers(void)
{
    TimersAddList(timer_samples, timer_descs, timer_blits, 74);
}

/* Defined after the function and in this order: moving them above it or
 * swapping them changes main.dol. */
TimerSample timer_samples[74];
struct MBBlit* timer_blits[74];
