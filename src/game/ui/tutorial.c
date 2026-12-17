#include "types.h"
#include "game/ui/tutorial.h"
#include "game/sndid.h"
#include "game/gamemode.h"
#include "game/game/player.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_blit.h"
#include "game/sound/sounds.h"
#include "game/world/camera.h"
#include "game/game/clock.h"
#include "game/game/controls.h"
#include "game/boss/bosscam.h"
#include "game/ui/btext.h"
#include "game/ui/message.h"
#include "game/ui/options.h"
#include "game/ui/attract.h"
#include "game/game/gamemain.h"


/* game/ui/tutorial.c: .text 0x800A4870-0x800A5734 (6 functions). In-game
 * help messages: NewHelp starts a message from the 256-entry helptab
 * if its priority beats the current one and opens a box blit (one of the 4
 * help_border); write_text draws its text, with the localized player/world
 * variants. The Xbox
 * counterpart is TUTORIAL.OBJ. Its functions in reverse
 * (GC .text runs backwards here, as in btricol/dynobjgrid) line up with these
 * by size and scope, so all carry the Xbox names: DoHelp (G) 0x1C2 / GC 0x1C8,
 * NewHelp (G) 0x448 / 0x60C, write_text (L), InitHelp (G) 0x45 / 0x50,
 * msg_width (L), help_displayed (L; reads Player save.help_disp). */

/* Xbox HELPTAB (misc.h, 0x1C): reduce, pause, pri, freq, msg, idx, sound.
 * sound is a sound event ID. */
typedef struct HELPTAB {
    /* 0x00 */ int reduce;
    /* 0x04 */ int pause;
    /* 0x08 */ int pri;
    /* 0x0C */ int freq;
    /* 0x10 */ int msg;
    /* 0x14 */ int idx;
    /* 0x18 */ int sound;
} HELPTAB;


/* .bss */
void* help_border[4];



/* .data */
/* help_interval ladder (frames), the box blit per font, the colour per font */
static int announcer_interval_tab[6] = {0, 0x78, 0xF0, 0x1A4, 0x258, -1};
static char* border_names[5] = {"SCROLL_A", "SCROLL_A", "SCROLL_A", "SCROLL_A", "SCROLL_A"};
static u32 text_colors[5] = {0x001F1F00, 0x0000001F, 0x001F0000, 0x00001F00, 0x00160C03};
static HELPTAB helptab[256] = {
    {0, 0, 0x32, 3, 0x22, -1, S_USEMAGIC},
    {0, 0, 0x32, 3, 0x23, -1, S_USEKEY},
    {0, 0, 0x32, 3, 0x24, -1, S_USEKEY2},
    {0, 0, 0x32, 3, 0x25, -1, S_MAGICFULL},
    {0, 0, 0x32, 3, 0x26, -1, S_KEYFULL},
    {1, 0, 0x32, 3, 0x44, -1, S_TRAPSMAKE},
    {1, 0, 0x32, 3, 0x28, -1, S_COLLECTPOT},
    {1, 0, 0x32, 3, 0x29, -1, S_USEMAGIC2},
    {1, 0, 0x32, 3, 0x2A, -1, S_SAVEKEYS},
    {1, 0, 0x32, 3, 0x2B, -1, S_TRANSPORTER},
    {1, 0, 0x32, 3, -1, -1, 0},
    {0, 0, 0x32, 3, 0x2C, -1, S_SAMEEXIT},
    {0, 0, 0x32, 3, -1, -1, -1},
    {1, 0, 0x32, 3, -1, -1, -1},
    {1, 0, 0x32, 3, 0x2F, -1, S_SHOOTINGMAGIC},
    {0, 0, 0x32, 3, 0x8D, -1, S_MEATGIVES},
    {0, 0, 0x32, 3, 0x8E, -1, S_FRUITGIVES},
    {0, 0, 0x32, 3, 0x5B, -1, S_COLLECTGOLD},
    {1, 0, 0x32, 3, 0x30, -1, S_DONTWASTE},
    {1, 0, 0x32, 3, 0x31, -1, S_YOUNEED},
    {1, 0, 0x32, 3, 0x32, -1, S_MULTIPLEHITS},
    {1, 0, 0x32, 3, 0x33, -1, S_AVOID},
    {0, 0, 0x32, 3, 0x34, -1, S_DESTROY},
    {1, 0, 0x32, 3, 0x35, -1, S_SILVER},
    {0, 0, 0x32, 3, -1, -1, -1},
    {0, 0, 0x32, 3, -1, -1, -1},
    {0, 0, 0x32, 3, -1, -1, 0},
    {1, 0, 0x32, 3, 0x36, -1, S_SOMEBARRELS},
    {0, 0, 0x32, 3, 0x5C, -1, S_POISONEDFOOD},
    {0, 0, 0x32, 0, 0x37, -1, S_FOLLOW},
    {0, 0, 0x32, 3, -1, -1, S_XSTRENGTH},
    {0, 0, 0x32, 3, -1, -1, S_XARMORN},
    {0, 0, 0x32, 3, 0x5F, -1, S_XSPEED},
    {0, 0, 0x32, 3, 0x60, -1, S_XMAGIC},
    {0, 0, 0x32, 0, 0x61, -1, S_GAINEDLEVEL},
    {0, 0, 0x32, 3, 0x63, -1, S_INVULVOX},
    {0, 0, 0x32, 3, 0x62, -1, S_INVISVOX},
    {0, 0, 0x32, 3, 0x64, -1, S_3WAYSHOTVOX},
    {0, 0, 0x32, 3, 0x65, -1, S_REFLECTVOX},
    {0, 0, 0x32, 3, 0x66, -1, S_XRAYVOX},
    {0, 0, 0x32, 3, 0x67, -1, S_FIREAMVOX},
    {0, 0, 0x32, 3, 0x68, -1, S_LGHTNGAMVOX},
    {0, 0, 0x32, 3, 0x69, -1, S_LIGHTAMVOX},
    {0, 0, 0x32, 3, 0x6A, -1, S_ACIDAMVOX},
    {1, 0, 0x32, 3, 0x38, -1, S_SHOOTRED},
    {1, 0, 0x32, 3, 0x39, -1, S_SHOOTGREEN},
    {0, 0, 0x32, 2, 0x3A, -1, -1},
    {0, 0, 0x32, 3, 0x6B, -1, S_5WAYSHOTVOX},
    {0, 0, 0x32, 3, 0x6C, -1, S_SUPERVOX},
    {0, 0, 0x32, 3, 0x6D, -1, S_ANTIDEATHVOX},
    {0, 0, 0x28, 0, 0x6E, -1, S_NOWIT},
    {0, 0, 0x32, 3, 0x6F, -1, S_STOPPEDVOX},
    {0, 0, 0x32, 3, 0x70, -1, S_REFLECTSHVOX},
    {0, 0, 0x32, 3, 0x71, -1, S_LEVVOX},
    {0, 0, 0x32, 3, 0x63, -1, S_INVULVOX},
    {0, 0, 0x32, 3, -1, -1, -1},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x19, 1, S_FIREARC},
    {0, 0, 0x46, 1, 0x19, 2, S_PLASMATRAIL},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1A, 1, S_MULTIBLADE},
    {0, 0, 0x46, 1, 0x1A, 2, S_SKYLANCE},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1B, 1, S_ROCKSHOWER},
    {0, 0, 0x46, 1, 0x1B, 2, S_DEMONSKULL},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1C, 1, S_DOUBLEBOW},
    {0, 0, 0x46, 1, 0x1C, 2, S_BFG},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1D, 1, S_TURB_DWF},
    {0, 0, 0x46, 1, 0x1D, 2, S_TURC_DWF},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1E, 1, S_TURB_KNI},
    {0, 0, 0x46, 1, 0x1E, 2, S_TURC_KNI},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x1F, 1, S_TURB_SOR},
    {0, 0, 0x46, 1, 0x1F, 2, S_TURC_SOR},
    {0, 0, 0x32, 2, -1, 0, -1},
    {0, 0, 0x3C, 1, 0x20, 1, S_TURB_JES},
    {0, 0, 0x46, 1, 0x20, 2, S_TURC_JES},
    {0, 0, 0x5A, 3, -1, -1, 0},
    {0, 0, 0x32, 3, 0x72, -1, S_FIREBRVOX},
    {0, 0, 0x32, 3, 0x73, -1, S_ACIDBRVOX},
    {0, 0, 0x32, 3, 0x74, -1, S_LGHTNGBRVOX},
    {0, 0, 0x32, 3, 0x75, -1, S_PHOENIXVOX},
    {0, 0, 0x32, 3, 0x76, -1, S_LIGHTBRVOX},
    {0, 0, 0x32, 3, 0x77, -1, S_HAMMERVOX},
    {0, 0, 0x32, 3, 0x78, -1, S_RAPIDFIREVOX},
    {0, 0, 0x32, 3, 0x79, -1, S_GROWTHVOX},
    {0, 0, 0x32, 3, 0x7A, -1, S_SHRINKVOX},
    {0, 0, 0x32, 0, 0x3B, -1, S_ALREADYRUNE},
    {0, 0, 0x32, 3, 0x7B, -1, S_FIREWALLSHVOX},
    {0, 0, 0x32, 3, 0x7C, -1, S_LGHTNGSHVOX},
    {0, 0, 0x32, 0, 0x7D, -1, S_POJOVOX},
    {0, 0, 0x32, 3, 0x3D, -1, S_THROWMAGIC},
    {0, 0, 0x32, 3, 0x3E, -1, S_SHIELDMAGIC},
    {0, 0, 0x5A, 0, -1, -1, -1},
    {0, 0, 0x32, 3, 0x40, -1, -1},
    {0, 0, 0x32, 3, 0x7E, -1, S_MASKVOX},
    {0, 0, 0x32, 3, 0x7F, -1, S_HORNSVOX},
    {0, 0, 0x32, 3, 0x80, -1, S_GAUNTLETVOX},
    {0, 0, 0x32, 0, 0x18, -1, S_GAINEDLEVEL},
    {0, 0, 0x46, 2, 0x21, 0, S_PINBALL},
    {0, 0, 0x46, 2, 0x21, 1, S_SPINKICK},
    {0, 0, 0x46, 2, 0x21, 2, S_DOPPEL},
    {0, 0, 0x46, 2, 0x21, 3, S_AERIAL},
    {0, 0, 0x46, 2, 0x21, 4, S_SCHARGE},
    {0, 0, 0x46, 2, 0x21, 5, S_DBOMBER},
    {0, 0, 0x46, 2, 0x21, 6, S_BIGFOOT},
    {0, 0, 0x46, 2, 0x21, 7, S_CANNONBALL},
    {0, 0, 0x32, 3, 0x41, -1, S_USETURBO},
    {0, 0, 0x32, 3, 0x42, -1, S_USECOMBO},
    {0, 0, 0x32, 1, -1, -1, -1},
    {0, 0, 0x32, 3, 0x81, -1, S_TURBOBOOST},
    {0, 0, 0x32, 3, 0x82, -1, S_SCIMITARVOX},
    {0, 0, 0x32, 3, 0x83, -1, S_ICEAXEVOX},
    {0, 0, 0x32, 3, 0x84, -1, S_LAMPVOX},
    {0, 0, 0x32, 3, 0x85, -1, S_BELLOWSVOX},
    {0, 0, 0x32, 3, 0x86, -1, S_SAVIORVOX},
    {0, 0, 0x32, 3, 0x87, -1, S_SAVIORVOX},
    {0, 0, 0x32, 3, 0x88, -1, S_BOOKVOX},
    {0, 0, 0x32, 3, 0x89, -1, S_SAVIORVOX},
    {0, 0, 0x32, 3, 0x8A, -1, S_PARCHVOX},
    {0, 0, 0x32, 3, 0x8B, -1, S_LANTERNVOX},
    {0, 0, 0x32, 3, 0x8C, -1, S_JAVELINVOX},
    {0, 0, 0x32, 2, 0x45, -1, S_LEARNBLOCK},
    {0, 0, 0x32, 1, 0x46, -1, S_ALLPLATFRM},
    {0, 0, 0x32, 1, 0x47, -1, S_TRIGGERVOX},
    {0, 0, 0x32, 3, 0x48, -1, S_DEATHDRAINXP},
    {0, 0, 0x32, 3, 0x49, -1, S_DIESAFTERXP},
    {0, 0, 0x32, 3, 0x4A, -1, S_DEATHDRAINS},
    {0, 0, 0x32, 3, 0x4B, -1, S_DIESAFTER},
    {0, 0, 0x32, 3, 0x8F, -1, S_GASMASK},
    {0, 0, 0x32, 2, 0x4C, -1, S_HEALTHFULL},
    {0, 0, 0x32, 3, 0x4D, -1, S_GENSCARRY},
    {0, 0, 0x32, 3, 0x4E, -1, S_EXPDSTITMS},
    {0, 0, 0x32, 3, 0x4F, -1, S_GASFOODBAD},
    {0, 0, 0x32, 3, 0x50, -1, S_CHESTSEXPL},
    {0, 0, 0x32, 3, 0x51, -1, S_DEFGRG4GLD},
    {0, 0, 0x32, 2, 0x52, -1, S_MAGJNK2SILV},
    {0, 0, 0x32, 2, 0x53, -1, S_MAGJNK2GLD},
    {0, 0, 0x32, 2, 0x54, -1, S_MAGSTOPTRP},
    {0, 0, 0x32, 2, 0x55, -1, S_MAGDSTTRP},
    {0, 0, 0x32, 2, 0x56, -1, S_MAGCLFRUIT},
    {0, 0, 0x32, 2, 0x57, -1, S_MAGCLMEAT},
    {0, 0, 0x32, 2, 0x58, -1, S_MAGSHOWWALLS},
    {0, 0, 0x32, 2, 0x59, -1, S_MAGDSTWLLS},
    {0, 0, 0x32, 2, 0x5A, -1, S_MAGICHEAL},
    {0, 0, 0x32, 3, 0xCA, -1, S_PICKUPCRYST},
    {0, 0, 0x32, 3, 0xCB, -1, S_PICKUPCRYST},
    {0, 0, 0x32, 3, 0xCC, -1, S_PICKUPCRYST},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0},
};

void DoHelp(void) {
    void **border;
    int i;
    int n;
    int state;

    border = help_border;
    if (gGameBusy == 0) {
        if ((help_interval -= gFrameTicks) < 0) {
            help_interval = 0;
        }
    }
    n = 0;
    for (i = 0; i < 4; i++) {
        state = gPlayers[i].state;
        if (state == 1) {
            break;
        }
        if (state == 2 || state == 3 || state == 5) {
            break;
        }
        n++;
    }
    if (n == 4) {
        help_time = 0;
    }
    if (help_flag == 0) {
        return;
    }
    if (optmenu_active != 0 || messagebox_state > 0 || gTriggerCameraState != 0) {
        if (border[help_lang] != NULL) {
            MBBlitSetHide(border[help_lang], 1);
        }
    } else if (gGameBusy != 0) {
        if (help_time > 0) {
            write_text();
            if (border[help_lang] != NULL) {
                MBBlitSetHide(border[help_lang], 0);
            }
        }
    } else {
        if ((gGameplayPauseTimer -= gFrameTicks) < 0) {
            gGameplayPauseTimer = 0;
        }
        if ((help_time -= gFrameTicks) > 0) {
            write_text();
            if (border[help_lang] != NULL) {
                MBBlitSetHide(border[help_lang], 0);
            }
        } else {
            for (i = 0; i < 3; i++) {
                if (border[i] != NULL) {
                    MBRemoveBlit(border[i]);
                    border[i] = NULL;
                }
            }
            help_flag = 0;
            gGameplayPauseTimer = 0;
            help_testflag = 0;
        }
    }
}

int NewHelp(int msg, int player, void *pos) {
    int font;
    int lines;
    HELPTAB *e = &helptab[msg];
    int flags;
    int left;
    int top;
    int w;
    int h;
    int unused;
    int x;
    int y;
    int unused2[3];
    int mode;
    int i;
    int hi;
    int lo;

    if (msg < 0 || msg >= num_helps) return 0;
    if (e->msg < 0) return 0;
    if (gTriggerCameraState != 0) return 0;
    flags = lbl_803447C0 != 0 ? 0xC : 8;
    if (language == 1) flags = 0xE;
    switch (e->freq) {
    case 0:
        break;
    case 1:
        if (help_displayed(msg, -1) & 0xF) return 0;
        break;
    case 2:
        if (help_displayed(msg, player) != 0) return 0;
        break;
    case 3:
    default:
        if (help_displayed(msg, -1) & 0x100) return 0;
        break;
    }
    if (help_flag != 0) {
        if (helptab[help_num].pri >= helptab[msg].pri) return 0;
    }
    if ((msg <= 0x1C || (msg >= 0x2C && msg <= 0x2D) || msg == 0x37 || msg == 0x50)
        && gGameMode != 0x8006 && gGameMode != 0x8003 && help_interval > 0) return 0;
    font = player >= 0 ? player : 4;
    if (player < 0) player = 0;
    help_lang = 0;
    if (pos != 0) {
        get_screen_pos(0, (s32 *)&x, (s32 *)&y, pos);
        y -= 0x3E;
    } else if (player >= 0) {
        x = box_cx[player];
        y = 0xFA;
    } else {
        x = 0x100;
        y = 0xC0;
    }
    lines = e->idx >= 0 ? 1 : StringTextNum(e->msg);
    h = StringTextHeight(e->msg, e->idx, flags, 1.0f) + 0x10;
    top = y - (h >> 1);
    if (top < 2) {
        y += 2 - top;
        top = 2;
    } else if (top + h > 0x130) {
        y += 0x130 - (top + h);
        top = 0x130 - h;
    }
    help_y = y;
    w = msg_width(player, msg) + 0x40;
    left = x - (w >> 1);
    if (left < 0) {
        x -= left;
        left = 0;
    } else {
        int right = left + w;
        if (right > 0x1FF) {
            x -= right - 0x1FF;
            left = 0x1FF - w;
        }
    }
    help_x = x;
    if (help_border[help_lang] != NULL) {
        MBRemoveBlit(help_border[help_lang]);
        help_border[help_lang] = NULL;
    }
    help_border[help_lang] = MBOX_NewBlit(border_names[font], left, top);
    MBBlitSetSize(help_border[help_lang], w, h);
    MBBlitSetAlpha(help_border[help_lang], 0x40);
    MBBlitSetHide(help_border[help_lang], 0);
    help_font = 1;
    help_color = text_colors[font];
    help_player = player;
    help_num = msg;
    help_lv = gPlayers[player].level;
    help_flag = 1;
    write_text();
    help_time = lines * 0x3C + 0x1E;
    switch (e->freq) {
    case 0:
        break;
    case 2:
        if (player < 0) { lo = 0; hi = 3; } else { lo = player; hi = player; }
        for (i = lo; i <= hi; i++) {
            Player *p = &gPlayers[i];
            if (p->state != 0) p->save.help_disp[msg] |= 0x11;
        }
        break;
    case 3:
    default:
        for (i = 0; i < 4; i++) {
            Player *p = &gPlayers[i];
            if (p->state != 0) p->save.help_disp[msg] |= 0x11;
        }
        break;
    }
    mode = e->pause;
    if (gGameMode == 0x8003 || help_testflag != 0) mode = -1;
    switch (mode) {
    default:
    case 0: gGameplayPauseTimer = 0; break;
    case 1: gGameplayPauseTimer = 0x1E; break;
    case -1: gGameplayPauseTimer = 0x3C; break;
    }
    mode = e->sound;
    if (mode != 0) {
        if (msg == 0x65 && help_lv >= 10) {
            if (help_lv >= 0x63) AudioGainedLevel(player, 0, 0x63);
            else AudioGainedLevel(player, gPlayers[player].character, help_lv);
        } else {
            AudioHelp(player, mode, -1);
        }
        if ((AuxLevels & 0x10) == 0) {
            if (gGameMode == 0x8003 || gGameMode == 0x8006) {
                help_interval = 0x3C;
            } else {
                help_interval = announcer_interval_tab[help_interval_idx++];
                if (announcer_interval_tab[help_interval_idx] < 0) help_interval_idx--;
            }
        } else {
            help_interval = 0;
        }
    }
    return -1;
}

/* Render the active message, including the localized player/world variants. */
void write_text(void)
{
    HELPTAB* desc;
    int tens;
    int centerY;
    int lineHeight;
    int playerClass;
    int playerWorld;
    u32 oldFlags;
    char* text;
    char* classText;
    char* worldText;
    char* specialWorldText;
    int worldWidth;
    int classWidth;
    int labelWidth;
    int numberWidth;
    int x;
    int textMsg;
    int textIndex;
    int scratch[6];
    u32 color;
    u32 stackPad;

    desc = &helptab[help_num];
    centerY = help_y | 0x1000;
    playerClass = gPlayers[help_player].character;
    playerWorld = gPlayers[help_player].class_id;

    if (((gGameMode & MODE_GROUP_ATTRACT) == 0 || exit_attract == 0) && desc->msg >= 0) {
        oldFlags = MBSetFontFlags(0x02000000);
        if (help_num == 0x65 && help_lv >= 10) {
        tens = help_lv / 10;
        if (help_lv == 99) {
            text = GetStringText(0x15, 0, (s32 *)&color);
        } else {
            text = GetStringListText(0, playerClass, tens >> 1, (s32 *)&color);
        }
        worldText = GetStringText(2, playerWorld, (s32 *)scratch);
        classText = GetStringText(3, playerClass, 0);
        lineHeight = StringTextHeight(0x18, 0, 2, 1.0f) + 2;

        if (language == 1) {
            worldWidth = StringTextWidth(2, playerWorld, 1.0f);
            classWidth = StringTextWidth(3, playerClass, 1.0f);
            labelWidth = StringTextWidth(0x18, 0, 1.0f);
            x = help_x - (worldWidth + 10 + classWidth + 10 + labelWidth) / 2;
            labelWidth = centerY - lineHeight;
            DrawStringText(x, labelWidth, -1, help_color, 2, playerWorld);
            worldWidth = x + worldWidth;
            DrawStringText(worldWidth + 10, labelWidth, -1, help_color, 3, playerClass);
            DrawStringText(worldWidth + 10 + classWidth + 10, labelWidth, -1, help_color,
                           0x18, 0);
            DrawStringText(-help_x, centerY, -1, help_color,
                           0x18, 1, help_lv);

            if (help_lv == 99) {
                textMsg = 0x15;
                textIndex = 0;
            } else {
                textMsg = GetStringListMsg(0, playerClass);
                textIndex = tens >> 1;
            }
            numberWidth = StringTextWidth(textMsg, textIndex, 1.25f);
            labelWidth = StringTextWidth(0x18, 2, 1.0f);
            labelWidth = numberWidth + labelWidth;
            worldWidth = help_x - (labelWidth + 0x10) / 2;
            SetDrawStringScale(1.25f);
            x = centerY + lineHeight;
            DrawStringText(worldWidth, x + 2, color,
                           help_color, textMsg, textIndex);
            RestoreDrawStringScale();
            DrawStringText(worldWidth + numberWidth + 0x10, x, -1,
                           help_color, 0x18, 2);
        } else {
            DrawStringText(-help_x, centerY - lineHeight, -1,
                           help_color, 0x18, 0, worldText, classText);
            DrawStringText(-help_x, centerY, -1, help_color,
                           0x18, 1);
            DrawStringText(-help_x, centerY + lineHeight, -1,
                           help_color, 0x18, 2, help_lv, text);
        }
        } else if (help_num == 0x22) {
            DrawStringTextMLines(-help_x, centerY, 2, -1,
                                 help_color, desc->msg, help_lv);
        } else if (help_num == 0x32 || help_num == 0x59 ||
                   help_num == 0x5D) {
            specialWorldText = GetStringText(2, playerWorld, 0);
            text = GetStringText(3, playerClass, 0);
            lineHeight = StringTextHeight(desc->msg, 0, 2, 1.0f) + 2;
            lineHeight >>= 1;
            if ((gPlayers[help_player].flags & 0x400) != 0 &&
                help_num != 0x5D) {
                DrawStringText(-help_x, centerY - lineHeight, -1,
                               help_color, 4, 0);
            } else {
                DrawStringText(-help_x, centerY - lineHeight,
                               help_font, help_color, desc->msg, 0,
                               specialWorldText, text);
            }
            DrawStringText(-help_x, centerY + lineHeight,
                           help_font, help_color, desc->msg, 1);
        } else if (desc->idx >= 0) {
            DrawStringText(-help_x, centerY, -1, help_color,
                           desc->msg, desc->idx);
        } else {
            DrawStringTextMulti(-help_x, centerY, 2, -1,
                                help_color, desc->msg);
        }
        /* removing it moves lineHeight from r29 to r25 in write_text */
        (void)lineHeight;
        MBSetFontFlags(oldFlags);
    }
}

void InitHelp(void) {
    int i;

    help_testflag = 0;
    for (i = 0; i < 4; i++) {
        help_border[i] = 0;
    }
    gGameplayPauseTimer = 0;
    help_flag = 0;
    help_interval = 0;
    help_interval_idx = 0;
    help_lang = 0;
    num_helps = 0x100;
}

/* needs opt_lifetimes off, opt_propagation off: without them msg_width computes (name1 + name2) + 12 in r3 instead of name2 + (name1 + 12) in r4 ; no pragma-free source found */
#pragma push
#pragma opt_lifetimes off
#pragma opt_propagation off
int msg_width(int unused, int msg) {
    int name1;
    int name2;
    int w;
    int id2;
    int w1;
    int w2;
    int total;
    int max;

    max = StringTextWidth(helptab[msg].msg, helptab[msg].idx, 1.0f);
    if (msg == 0x32 || msg == 0x59 || msg == 0x5D) {
        name1 = StringTextWidth(3, gPlayers[help_player].character, 1.0f);
        name2 = StringTextWidth(2, help_player, 1.0f);
        w = name1 + 12;
        w = name2 + w;
        if (language == 1) {
            w += 20;
        }
        if (w > max) {
            max = w;
        }
    } else if (msg == 0x65) {
        if (language == 1) {
            id2 = gPlayers[help_player].character;
            w1 = StringTextWidth(2, help_player, 1.0f);
            w2 = StringTextWidth(3, id2, 1.0f);
            total = w1 + 10 + w2 + 10 + StringTextWidth(0x18, 1, 1.0f);
            if (total > max) {
                max = total;
            }
        }
    }
    return max;
}
#pragma pop

int help_displayed(int msg, int player) {
    int end;
    u32 result = 0x100;
    Player *p;
    if (player < 0) {
        player = 0;
        end = 3;
    } else {
        end = player;
    }
    for (; player <= end; player++) {
        p = &gPlayers[player];
        if (p->state != 0) {
            u8 v = p->save.help_disp[msg];
            if (v != 0) {
                result |= v;
            } else {
                result &= 0xFF;
            }
        }
    }
    return result;
}

/* .sbss (emitted in reverse definition order) */
int help_time;
int num_helps;
int help_flag;
int help_num;
int help_player;
int help_x;
int help_y;
int help_color;
int help_font;
int help_lv;
int help_interval;
int help_interval_idx;
int help_testflag;
int help_lang;
