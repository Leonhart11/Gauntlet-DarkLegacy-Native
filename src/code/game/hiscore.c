/* Xbox HISCORE.OBJ: the per-player name-entry screen (.text 0x8005A738..0x8005ACE0). */
#include "types.h"
#include "code/game/hiscore.h"
#include "code/game/controls.h"
#include "game/gamemode.h"
#include "code/game/gamedefs.h"
#include "code/game/player.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/game/sounds.h"
#include "code/game/clock.h"
#include "code/game/btext.h"
#include "code/game/gamemain.h"
#include "game/libc.h"

s32 get_initials(s32 pnum);

/* default_names (the Xbox HISCORE.OBJ name; the only data symbol it lists)
 * and flash_pal are this unit's whole .data; DoGetName reaches both from
 * one ...data.0 base. */
static char* default_names[20] = {
    "LARRY",  "PELE",   "CHUCK", "TRENT", "SPENCR", "JOFFRY", "PABLO",
    "JUSTIN", "MAT",    "CHIP ", "FRED",  "SHAWN",  "JAKE",   "CJ",
    "ALEX",   "MARVIN", "WESLEY", "BRAND", "GORDON", "TRAVIS",
};
#ifdef PLATFORM_PC
static u32 flash_pal[MAX_PLAYERS] = { 0xFFFF00, 0x87CEEB, 0xFF0000, 0x00FF00, 0x40F0E0, 0xD070FF, 0xFF8030, 0xFFFFFF };
static s16 hs_name_column[MAX_PLAYERS] = { 42, 172, 300, 425, 554, 684, 812, 937 };
static s16 hs_name_cx[MAX_PLAYERS] = { 64, 192, 320, 448, 576, 704, 832, 960 };
#else
static u32 flash_pal[4] = { 0xFFFF00, 0x87CEEB, 0xFF0000, 0x00FF00 };
static s16 hs_name_column[4] = { 42, 172, 300, 425 };
static s16 hs_name_cx[4] = { 64, 192, 320, 448 };
#endif

#ifdef PLATFORM_PC
#include "../../../port/host/cols.h"
u32 host_seed(void); /* -seed N: the same name every time, other random numbers depend on the clock */
#define RandInt(n) (host_seed() != 0 ? (s32) (host_seed() % (n)) : RandInt(n))
#endif
/* Drive one player's name entry: -1 = skipped (random name), 0 = in
 * progress, 1 = done. */
#ifdef PLATFORM_PC
const char *pc_default_name(void) { return default_names[RandInt(20)]; }   /* latejoin.c */
#endif
s32 DoGetName(s32 player)
{
    Player* p = &players[player];
    s32 ret = 0;
    s16 t;
    u8 _spare[8]; /* without it the frame is 8 bytes smaller (0x20, not 0x28);
                   * what it held is not recovered */
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
#endif

    if (Options.skip & 1) {
        strcpy(p->save.name, default_names[RandInt(20)]);
        return -1;
    }
    if (p->world_text_active == 0) {
        if ((ret = get_initials(player)) <= 0) {
            goto out;
        }
        p->world_text_active = 1;
        p->name_timer = 60;
        ret = 0;
        if (p->save.name[0] == 0) {
            strcpy(p->save.name, default_names[RandInt(20)]);
        }
    } else {
        t = p->name_timer - vb_elapsed;
        p->name_timer = t;
        if (t < 0) {
            p->name_timer = 0;
            ret = 1;
        } else if (p->name_timer & 16) {
            DrawTextScaled(-hs_name_cx[player], 340, 7, flash_pal[player], 0.75f,
                              (char *)p->save.name);
        }
    }
out:
    return ret;
}

#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
void AudioClick(s32 pnum, s32 on);
void AudioCursorH(void);
/* Name entry on PC: typed letters and digits go straight in (space = _, Backspace deletes, Enter finishes as
   Accept does); over this player's quarter of the screen the wheel turns the letter wheel, a left click adds
   the letter (or finishes on the end mark) and a right click deletes, as B does. */
static s32 pc_name_up, pc_name_down, pc_name_add, pc_name_del;
static void pc_name_input(s32 pnum, Player* p) {
    const PcMouse* m;
    s32 c;
    pc_text_begin();
    while ((c = pc_text_char()) != 0) {
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (c == ' ') c = '_';
        if (c == 8) {
            if (p->world_name_tail != '@') {
                p->world_name_tail = '@'; /* a typed sixth letter waits in the cursor slot: drop it first */
                AudioCursorH();
            } else if (p->world_name_len > 0) {
                p->world_name_len--;
                p->save.name[p->world_name_len] = 0;
                AudioCursorH();
            }
            p->world_name_tail = '@';
        } else if (((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') && p->world_name_len >= 5) {
            p->world_name_tail = (s8)c; /* the sixth letter waits for Enter, so a typo can still be fixed */
            AudioCursorV();
        } else if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_') {
            p->save.name[p->world_name_len] = (s8)c;
            p->save.name[p->world_name_len + 1] = 0;
            p->world_name_len++;
            p->world_name_tail = '@';
            AudioClick(pnum, 1);
        }
    }
    m = pc_mouse();
    pc_name_up = pc_name_down = pc_name_add = pc_name_del = 0;
    if (m->inside && m->x >= pnum * 128 && m->x < pnum * 128 + 128) {
        pc_name_up = m->wheel > 0;
        pc_name_down = m->wheel < 0;
        pc_name_add = m->lclick;
        pc_name_del = m->rclick;
    }
}
#endif

s32 get_initials(s32 pnum)
{
    s32 accept;
    s32 skip;
    s32 i;
    u16 x;
    u32 color;
    u32 white;
    char chr[2];
    Player* p;
    u32* rep;

    p = &players[pnum];
#ifdef PLATFORM_PC
    pc_name_input(pnum, p);
    if (p->world_name_len >= 6) {
        return 1;
    }
    accept = new_menu_accept(pnum, 0) || pc_name_add;
#else
    accept = new_menu_accept(pnum, 0);
#endif
    if (accept == 0) {
        /* repedges (+0xC) through a bumped word pointer: written as
         * PlayerControl[pnum].repedges the frame grows from 0x28 to 0x30 */
        rep = (u32*)PlayerControl;
        rep += pnum * (sizeof(PLAYERCONTROL) / sizeof(u32));
#ifdef PLATFORM_PC
        if ((*(rep += 3) & 0x40000030) != 0 || pc_name_up) {
#else
        if ((*(rep += 3) & 0x40000030) != 0) {
#endif
            switch (p->world_name_tail) {
            default:
                p->world_name_tail++;
                break;
            case 'Z':
                p->world_name_tail = '_';
                break;
            case '_':
                p->world_name_tail = '0';
                break;
            case '9':
                p->world_name_tail = '@';
                break;
            case '@':
                p->world_name_tail = 'A';
                break;
            }
            AudioCursorV();
        }
#ifdef PLATFORM_PC
        if ((*rep & 0x800000C0) != 0 || pc_name_down) {
#else
        if ((*rep & 0x800000C0) != 0) {
#endif
            switch (p->world_name_tail) {
            default:
                p->world_name_tail--;
                break;
            case 'A':
                p->world_name_tail = '@';
                break;
            case '@':
                p->world_name_tail = '9';
                break;
            case '0':
                p->world_name_tail = '_';
                break;
            case '_':
                p->world_name_tail = 'Z';
                break;
            }
            AudioCursorV();
        }
    }

#ifdef PLATFORM_PC
    if ((new_left(pnum) != 0 || new_menu_back(pnum) != 0 || pc_name_del) &&
#else
    if ((new_left(pnum) != 0 || new_menu_back(pnum) != 0) &&
#endif
        p->world_name_len > 0) {
        p->world_name_len--;
        p->world_name_tail = (s8)p->save.name[p->world_name_len];
        p->save.name[p->world_name_len] = 0;
        AudioCursorH();
    }

    if (accept != 0 || new_right(pnum) != 0) {
        skip = 0;
        if (p->world_name_tail == '@') {
            if (accept != 0) {
                p->world_name_len = 6;
            } else {
                skip = 1;
            }
        } else if (p->world_name_tail == '<') {
            if (p->world_name_len > 0) {
                p->world_name_len--;
                p->save.name[p->world_name_len] = 0;
            }
        } else {
            if (p->world_name_len + 1 < 7) {
                p->save.name[p->world_name_len] = (s8)p->world_name_tail;
                p->save.name[p->world_name_len + 1] = 0;
            }
            p->world_name_len++;
        }
        if (skip == 0) {
            p->world_name_tail = '@';
            AudioClick(pnum, 1);
        }
    }

    white = 0xFFFFFF;
    x = hs_name_column[pnum] - 30;
    chr[1] = 0;
    for (i = 0; i < p->world_name_len; i++, x += 18) {
        chr[0] = p->save.name[i];
        DrawTextScaled((u16)x - 4, 340, 7, flash_pal[pnum], 0.9f, chr);
    }
    if (i < 6) {
        color = (pbLoad & 0x10) ? white : 0x404040;
        chr[0] = (s8)p->world_name_tail;
        DrawTextScaled((u16)x - 4, 340, 7, color, 0.9f, chr);
        x += 18;
    }
    i++;
    while (i < 6) {
        DrawTextScaled((u16)x - 4, 340, 7, white, 0.9f, "_");
        i++;
        x += 18;
    }
    if (p->world_name_len >= 6) {
        return 1;
    }
    return 0;
}

void InitGetName(s32 player)
{
    Player* p = &players[player];
    s32 i;

    p->world_text_active = 0;
    p->world_name_len = 0;
    for (i = 0; i < 7; i++) {
        if (p->save.name[i] != 0) {
            p->world_name_len++;
        }
    }

    if (p->world_name_len >= 5) {
        p->world_name_len = 5;
        p->world_name_tail = (s8)p->save.name[p->world_name_len];
        p->save.name[p->world_name_len] = 0;
    } else {
        p->world_name_tail = 0x40;
    }

    if (game_mode == MG_PLAYER_SELECT && (AuxLevels & 4) != 0) {
        p->state = 1;
    }
}
