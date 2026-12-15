#include "types.h"
#include "game/sndid.h"
#include "game/gamemode.h"
#include "game/player.h"


/* GDL in-game message / notification queue (GCN MESSAGE.OBJ region,
 * 0x800A4870-0x800A573C). Names are provisional (no clean PDB anchor on GCN).
 * The system holds up to 4 active message boxes, posts messages by priority
 * from a 256-entry descriptor table, and renders localized messages with the
 * game's text library. */

/* The pause selector and announcer sound ID agree with Xbox HELPTAB and
 * the GC consumers below; sound is an event ID, not a bitfield. */
typedef struct MsgDesc {
    /* 0x00 */ int f0;
    /* 0x04 */ int pause;
    /* 0x08 */ int priority;
    /* 0x0C */ int category;
    /* 0x10 */ int type;
    /* 0x14 */ int param;
    /* 0x18 */ int sound;
} MsgDesc;

typedef struct MsgData {
    int levels[6];
    char* fonts[5];
    u32 cfg[5];
    MsgDesc desc[256];
} MsgData;

/* Header block of MsgData: the message-delay ladder, the blit font names and
 * the per-font colour words live in one 0x40-byte read/write object, ahead of
 * the descriptor table. */
typedef struct MsgCfgBlock {
    int levels[6];
    char* fonts[5];
    u32 cfg[5];
} MsgCfgBlock;

/* --- shared externs (owned by other TUs) --- */
extern Player gPlayers[];               /* stride 0x335C */
void* gMsgBoxes[4];
extern u16 box_cx[];

/* small-data (sda/sbss) globals */
extern int gCurWorld;
extern int gLanguageId;
extern s32 gGameMode;   /* game mode; see enum e_mode */
extern int gGameBusy;
extern int gFrameTicks;
extern int gGameplayPauseTimer;
extern int gMsgIndex;
extern int gTriggerCameraState;
extern int lbl_803447C0;                        /* lbl_803447C0 */
extern int gModalRenderDepth;
extern int options_state;
extern int gMessageState;
extern int gMessageDelayIndex;
extern int gMessageDelay;
extern int gMessageValue;
extern int gMessageTextArg;
extern int gMessageFontFlags;
extern int gMessageCenterY;
extern int gMessageCenterX;
extern int gCurrentMessage;
extern int gMessageActive;
extern int gMsgDescCount;
extern int gMessageTimer;
extern int attract_exit;
extern u64 gControllerButtons;
extern int sFlags;

/* --- text library --- */
int  StringTextNum(int text);
int  StringTextHeight(int text, int param, int lines, float scale);
int  StringTextWidth(int text, int param, float scale);
int  DrawStringTextMLines(int x, int y, int spacing, int font, u32 color,
                          int text, ...);
int  DrawStringTextMulti(int x, int y, int spacing, int font, int color,
                         int text);
int  DrawStringText(int x, int y, u32 flags, u32 color, int text, int param,
                    ...);
float RestoreDrawStringScale(void);
float SetDrawStringScale(float scale);
char* GetStringListText(int a, int b, int c, u32* d);
int  GetStringListMsg(int a, int b);
char* GetStringText(int a, int b, u32* c);
u32  MBSetFontFlags(u32 a);
void mbBlitInit3414(void* box, int flag);
void MBRemoveBlit(void* box);
void* MBNewBlit(char* name, int x, int y);
void mbBlitProject(void* box, int width, int height);
void MBBlitSetAlpha(void* box, u32 alpha);
void get_screen_pos(int camera, int* x, int* y, void* position);
void AudioGainedLevel(int player, int value, int count);
void AudioHelp(int player, u32 flags, int arg);

/* --- forward decls (address order) --- */
void msgUpdate(void);
int  msgPost(int idx, int param, void* position);
void msgDraw(void);
void msgInit(void);
int  msgWidth(int p0, int idx);
int  msgWorldFlags(int who, int worldMask);
int  pbDiagExit(void);

/* --- data --- */
static MsgCfgBlock sMsgCfg = {
    {0, 0x78, 0xF0, 0x1A4, 0x258, -1},
    {"SCROLL_A", "SCROLL_A", "SCROLL_A", "SCROLL_A", "SCROLL_A"},
    {0x001F1F00, 0x0000001F, 0x001F0000, 0x00001F00, 0x00160C03},
};
static MsgDesc gMsgDescTable[256] = {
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

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void msgUpdate(void) {
    void **snd;
    int i;
    int n;
    int state;

    snd = gMsgBoxes;
    if (gGameBusy == 0) {
        if ((gMessageDelay -= gFrameTicks) < 0) {
            gMessageDelay = 0;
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
        gMessageTimer = 0;
    }
    if (gMessageActive == 0) {
        return;
    }
    if (options_state != 0 || gModalRenderDepth > 0 || gTriggerCameraState != 0) {
        if (snd[gMsgIndex] != NULL) {
            mbBlitInit3414(snd[gMsgIndex], 1);
        }
    } else if (gGameBusy != 0) {
        if (gMessageTimer > 0) {
            msgDraw();
            if (snd[gMsgIndex] != NULL) {
                mbBlitInit3414(snd[gMsgIndex], 0);
            }
        }
    } else {
        if ((gGameplayPauseTimer -= gFrameTicks) < 0) {
            gGameplayPauseTimer = 0;
        }
        if ((gMessageTimer -= gFrameTicks) > 0) {
            msgDraw();
            if (snd[gMsgIndex] != NULL) {
                mbBlitInit3414(snd[gMsgIndex], 0);
            }
        } else {
            for (i = 0; i < 3; i++) {
                if (snd[i] != NULL) {
                    MBRemoveBlit(snd[i]);
                    snd[i] = NULL;
                }
            }
            gMessageActive = 0;
            gGameplayPauseTimer = 0;
            gMessageState = 0;
        }
    }
}
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
int msgPost(int arg0, int arg1, void *arg2) {
    int font;
    int lines;
    MsgDesc *e = &gMsgDescTable[arg0];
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

    if (arg0 < 0 || arg0 >= gMsgDescCount) return 0;
    if (e->type < 0) return 0;
    if (gTriggerCameraState != 0) return 0;
    flags = lbl_803447C0 != 0 ? 0xC : 8;
    if (gLanguageId == 1) flags = 0xE;
    switch (e->category) {
    case 0:
        break;
    case 1:
        if (msgWorldFlags(arg0, -1) & 0xF) return 0;
        break;
    case 2:
        if (msgWorldFlags(arg0, arg1) != 0) return 0;
        break;
    case 3:
    default:
        if (msgWorldFlags(arg0, -1) & 0x100) return 0;
        break;
    }
    if (gMessageActive != 0) {
        if (gMsgDescTable[gCurrentMessage].priority >= gMsgDescTable[arg0].priority) return 0;
    }
    if ((arg0 <= 0x1C || (arg0 >= 0x2C && arg0 <= 0x2D) || arg0 == 0x37 || arg0 == 0x50)
        && gGameMode != 0x8006 && gGameMode != 0x8003 && gMessageDelay > 0) return 0;
    font = arg1 >= 0 ? arg1 : 4;
    if (arg1 < 0) arg1 = 0;
    gMsgIndex = 0;
    if (arg2 != 0) {
        get_screen_pos(0, &x, &y, arg2);
        y -= 0x3E;
    } else if (arg1 >= 0) {
        x = box_cx[arg1];
        y = 0xFA;
    } else {
        x = 0x100;
        y = 0xC0;
    }
    lines = e->param >= 0 ? 1 : StringTextNum(e->type);
    h = StringTextHeight(e->type, e->param, flags, 1.0f) + 0x10;
    top = y - (h >> 1);
    if (top < 2) {
        y += 2 - top;
        top = 2;
    } else if (top + h > 0x130) {
        y += 0x130 - (top + h);
        top = 0x130 - h;
    }
    gMessageCenterY = y;
    w = msgWidth(arg1, arg0) + 0x40;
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
    gMessageCenterX = x;
    if (gMsgBoxes[gMsgIndex] != NULL) {
        MBRemoveBlit(gMsgBoxes[gMsgIndex]);
        gMsgBoxes[gMsgIndex] = NULL;
    }
    gMsgBoxes[gMsgIndex] = MBNewBlit(sMsgCfg.fonts[font], left, top);
    mbBlitProject(gMsgBoxes[gMsgIndex], w, h);
    MBBlitSetAlpha(gMsgBoxes[gMsgIndex], 0x40);
    mbBlitInit3414(gMsgBoxes[gMsgIndex], 0);
    gMessageTextArg = 1;
    gMessageFontFlags = sMsgCfg.cfg[font];
    gCurWorld = arg1;
    gCurrentMessage = arg0;
    gMessageValue = gPlayers[arg1].level;
    gMessageActive = 1;
    msgDraw();
    gMessageTimer = lines * 0x3C + 0x1E;
    switch (e->category) {
    case 0:
        break;
    case 2:
        if (arg1 < 0) { lo = 0; hi = 3; } else { lo = arg1; hi = arg1; }
        for (i = lo; i <= hi; i++) {
            Player *p = &gPlayers[i];
            if (p->state != 0) p->save.help_disp[arg0] |= 0x11;
        }
        break;
    case 3:
    default:
        for (i = 0; i < 4; i++) {
            Player *p = &gPlayers[i];
            if (p->state != 0) p->save.help_disp[arg0] |= 0x11;
        }
        break;
    }
    mode = e->pause;
    if (gGameMode == 0x8003 || gMessageState != 0) mode = -1;
    switch (mode) {
    default:
    case 0: gGameplayPauseTimer = 0; break;
    case 1: gGameplayPauseTimer = 0x1E; break;
    case -1: gGameplayPauseTimer = 0x3C; break;
    }
    mode = e->sound;
    if (mode != 0) {
        if (arg0 == 0x65 && gMessageValue >= 10) {
            if (gMessageValue >= 0x63) AudioGainedLevel(arg1, 0, 0x63);
            else AudioGainedLevel(arg1, gPlayers[arg1].character, gMessageValue);
        } else {
            AudioHelp(arg1, mode, -1);
        }
        if ((gControllerButtons & 0x10) == 0) {
            if (gGameMode == 0x8003 || gGameMode == 0x8006) {
                gMessageDelay = 0x3C;
            } else {
                gMessageDelay = sMsgCfg.levels[gMessageDelayIndex++];
                if (sMsgCfg.levels[gMessageDelayIndex] < 0) gMessageDelayIndex--;
            }
        } else {
            gMessageDelay = 0;
        }
    }
    return -1;
}
#pragma pop

#pragma push
/* Render the active message, including the localized player/world variants. */
void msgDraw(void)
{
    MsgDesc* desc;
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

    desc = &gMsgDescTable[gCurrentMessage];
    centerY = gMessageCenterY | 0x1000;
    playerClass = gPlayers[gCurWorld].character;
    playerWorld = gPlayers[gCurWorld].class_id;

    if (((gGameMode & MODE_GROUP_ATTRACT) == 0 || attract_exit == 0) && desc->type >= 0) {
        oldFlags = MBSetFontFlags(0x02000000);
        if (gCurrentMessage == 0x65 && gMessageValue >= 10) {
        tens = gMessageValue / 10;
        if (gMessageValue == 99) {
            text = GetStringText(0x15, 0, &color);
        } else {
            text = GetStringListText(0, playerClass, tens >> 1, &color);
        }
        worldText = GetStringText(2, playerWorld, (u32*)scratch);
        classText = GetStringText(3, playerClass, 0);
        lineHeight = StringTextHeight(0x18, 0, 2, 1.0f) + 2;

        if (gLanguageId == 1) {
            worldWidth = StringTextWidth(2, playerWorld, 1.0f);
            classWidth = StringTextWidth(3, playerClass, 1.0f);
            labelWidth = StringTextWidth(0x18, 0, 1.0f);
            x = gMessageCenterX - (worldWidth + 10 + classWidth + 10 + labelWidth) / 2;
            labelWidth = centerY - lineHeight;
            DrawStringText(x, labelWidth, -1, gMessageFontFlags, 2, playerWorld);
            worldWidth = x + worldWidth;
            DrawStringText(worldWidth + 10, labelWidth, -1, gMessageFontFlags, 3, playerClass);
            DrawStringText(worldWidth + 10 + classWidth + 10, labelWidth, -1, gMessageFontFlags,
                           0x18, 0);
            DrawStringText(-gMessageCenterX, centerY, -1, gMessageFontFlags,
                           0x18, 1, gMessageValue);

            if (gMessageValue == 99) {
                textMsg = 0x15;
                textIndex = 0;
            } else {
                textMsg = GetStringListMsg(0, playerClass);
                textIndex = tens >> 1;
            }
            numberWidth = StringTextWidth(textMsg, textIndex, 1.25f);
            labelWidth = StringTextWidth(0x18, 2, 1.0f);
            labelWidth = numberWidth + labelWidth;
            worldWidth = gMessageCenterX - (labelWidth + 0x10) / 2;
            SetDrawStringScale(1.25f);
            x = centerY + lineHeight;
            DrawStringText(worldWidth, x + 2, color,
                           gMessageFontFlags, textMsg, textIndex);
            RestoreDrawStringScale();
            DrawStringText(worldWidth + numberWidth + 0x10, x, -1,
                           gMessageFontFlags, 0x18, 2);
        } else {
            DrawStringText(-gMessageCenterX, centerY - lineHeight, -1,
                           gMessageFontFlags, 0x18, 0, worldText, classText);
            DrawStringText(-gMessageCenterX, centerY, -1, gMessageFontFlags,
                           0x18, 1);
            DrawStringText(-gMessageCenterX, centerY + lineHeight, -1,
                           gMessageFontFlags, 0x18, 2, gMessageValue, text);
        }
        } else if (gCurrentMessage == 0x22) {
            DrawStringTextMLines(-gMessageCenterX, centerY, 2, -1,
                                 gMessageFontFlags, desc->type, gMessageValue);
        } else if (gCurrentMessage == 0x32 || gCurrentMessage == 0x59 ||
                   gCurrentMessage == 0x5D) {
            specialWorldText = GetStringText(2, playerWorld, 0);
            text = GetStringText(3, playerClass, 0);
            lineHeight = StringTextHeight(desc->type, 0, 2, 1.0f) + 2;
            lineHeight >>= 1;
            if ((gPlayers[gCurWorld].flags & 0x400) != 0 &&
                gCurrentMessage != 0x5D) {
                DrawStringText(-gMessageCenterX, centerY - lineHeight, -1,
                               gMessageFontFlags, 4, 0);
            } else {
                DrawStringText(-gMessageCenterX, centerY - lineHeight,
                               gMessageTextArg, gMessageFontFlags, desc->type, 0,
                               specialWorldText, text);
            }
            DrawStringText(-gMessageCenterX, centerY + lineHeight,
                           gMessageTextArg, gMessageFontFlags, desc->type, 1);
        } else if (desc->param >= 0) {
            DrawStringText(-gMessageCenterX, centerY, -1, gMessageFontFlags,
                           desc->type, desc->param);
        } else {
            DrawStringTextMulti(-gMessageCenterX, centerY, 2, -1,
                                gMessageFontFlags, desc->type);
        }
        (void)lineHeight;
        MBSetFontFlags(oldFlags);
    }
}
#pragma pop

#pragma push
#pragma optimize_for_size on
void msgInit(void) {
    int i;

    gMessageState = 0;
    for (i = 0; i < 4; i++) {
        gMsgBoxes[i] = 0;
    }
    gGameplayPauseTimer = 0;
    gMessageActive = 0;
    gMessageDelay = 0;
    gMessageDelayIndex = 0;
    gMsgIndex = 0;
    gMsgDescCount = 0x100;
}
#pragma optimize_for_size reset
#pragma pop

#pragma push
#pragma exceptions on
#pragma optimize_for_size on
#pragma opt_lifetimes off
#pragma opt_propagation off
int msgWidth(int unused, int arg1) {
    int name1;
    int name2;
    int w;
    int id2;
    int w1;
    int w2;
    int total;
    int max;

    max = StringTextWidth(gMsgDescTable[arg1].type, gMsgDescTable[arg1].param, 1.0f);
    if (arg1 == 0x32 || arg1 == 0x59 || arg1 == 0x5D) {
        name1 = StringTextWidth(3, gPlayers[gCurWorld].character, 1.0f);
        name2 = StringTextWidth(2, gCurWorld, 1.0f);
        w = name1 + 12;
        w = name2 + w;
        if (gLanguageId == 1) {
            w += 20;
        }
        if (w > max) {
            max = w;
        }
    } else if (arg1 == 0x65) {
        if (gLanguageId == 1) {
            id2 = gPlayers[gCurWorld].character;
            w1 = StringTextWidth(2, gCurWorld, 1.0f);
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

#pragma push
int msgWorldFlags(int arg0, int arg1) {
    int end;
    u32 result = 0x100;
    Player *p;
    if (arg1 < 0) {
        arg1 = 0;
        end = 3;
    } else {
        end = arg1;
    }
    for (; arg1 <= end; arg1++) {
        p = &gPlayers[arg1];
        if (p->state != 0) {
            u8 v = p->save.help_disp[arg0];
            if (v != 0) {
                result |= v;
            } else {
                result &= 0xFF;
            }
        }
    }
    return result;
}

int pbDiagExit(void) {
    return 2;
}
#pragma pop

/* .sbss (emitted in reverse definition order) */
int gMessageTimer;
int gMsgDescCount;
int gMessageActive;
int gCurrentMessage;
int gCurWorld;
int gMessageCenterX;
int gMessageCenterY;
int gMessageFontFlags;
int gMessageTextArg;
int gMessageValue;
int gMessageDelay;
int gMessageDelayIndex;
int gMessageState;
int gMsgIndex;
