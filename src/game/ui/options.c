/* game/ui/options.c: 0x80070a60-0x800745d0, merged from 26 single-function units. */
#include "common.h"

/* ------------------------------------------------------------------ */
/* menu structures                                                     */
/* ------------------------------------------------------------------ */

typedef struct OPTITEM {
    char *text;    /* 0x00 item label (NULL terminates the array) */
    s32 code;      /* 0x04 selection code returned by do_optmenu */
    s32 dy;        /* 0x08 extra line spacing */
    char *text2;   /* 0x0C second label part (drawn after " ~ ") */
    u32 rgb;       /* 0x10 per-item color (flags & 0x200) */
    s32 draw_y;    /* 0x14 last drawn y */
    s32 draw_xend; /* 0x18 last drawn end x */
    s32 on;        /* 0x1C radio/checked state */
    s32 value;     /* 0x20 item value; < 0 = disabled (greyed) */
} OPTITEM;         /* 0x24 */

/* scene node (the part of struct mbnode that the menu icon touches) */
typedef struct OPTNODE {
    u8 pad0[0x30];
    f32 pos[3];
    u8 pad3C[4];
    f32 scale[3];
} OPTNODE;

typedef struct OPTMENU {
    s32 state;         /* 0x00 menu state id, copied to options_state */
    f32 title_scale;   /* 0x04 */
    char *title;       /* 0x08 */
    s32 x;             /* 0x0C */
    s32 y;             /* 0x10 */
    s32 w;             /* 0x14 */
    s32 h;             /* 0x18 */
    OPTITEM *items;    /* 0x1C */
    s32 flags;         /* 0x20 1=Back 2=Select 4=Change 8=Center ... */
    s32 prompt_y;      /* 0x24 */
    s32 *rgb_off;      /* 0x28 */
    s32 *rgb_on;       /* 0x2C */
    s32 *rgb_hi;       /* 0x30 */
    f32 scale;         /* 0x34 */
    char *icon;        /* 0x38 */
    f32 icon_scale;    /* 0x3C */
    s32 icon_dx;       /* 0x40 */
    char *blit_name;   /* 0x44 */
    s32 bx;            /* 0x48 */
    s32 by;            /* 0x4C */
    s32 bw;            /* 0x50 */
    s32 bh;            /* 0x54 */
    char *burn_name;   /* 0x58 */
    s32 ux;            /* 0x5C */
    s32 uy;            /* 0x60 */
    s32 uw;            /* 0x64 */
    s32 uh;            /* 0x68 */
    s32 active;        /* 0x6C */
    s32 finish_timer;  /* 0x70 */
    s32 sel;           /* 0x74 */
    s32 player;        /* 0x78 */
    s32 time;          /* 0x7C */
    s32 font;          /* 0x80 */
    s32 num_items;     /* 0x84 */
    OPTNODE *icon_node;/* 0x88 */
    u32 *anim;         /* 0x8C message/anim block: first word is the node */
    u8 anim_rest[0x44];
    s32 icon_y;        /* 0xD4 */
    s32 icon_t;        /* 0xD8 */
    void *title_blit;  /* 0xDC */
    void *burn_blit;   /* 0xE0 */
    s32 burn_frames;   /* 0xE4 */
} OPTMENU;             /* 0xE8 */

typedef struct VolumeBar {
    s32 value;
    void *win[5];
} VolumeBar;

/* .bss 0x80274E00: audio sliders / preference block, and the menu stack */
#define OPTG (*(OPTGLOBALS *)optglobals)

typedef struct OPTGLOBALS {
    u8 pad0[0x40];
    OPTMENU *stack[4];
    VolumeBar bar[2];
    s32 sfx_vol;       /* 0x80 */
    s32 music_vol;     /* 0x84 */
    s32 sound_mode;    /* 0x88 */
    s32 screen_dx;     /* 0x8C */
    s32 screen_dy;     /* 0x90 */
    s32 sel94;
    s32 sel98;
    s32 sel9C;
} OPTGLOBALS;

typedef struct CTLBLIT {
    char *name;
    s32 x;
    s32 y;
    s32 w;
    s32 h;
    void *win;
} CTLBLIT;

typedef struct CTLLABEL {
    s32 type;
    s32 x;
    s32 y;
} CTLLABEL;

typedef struct PADREC {
    u8 pad0[4];
    u32 pressed;
    u32 held;
    u8 padC[0x20];
    s32 style;
    s32 rumble;
    s32 autoaim;
    s32 autoattack;
} PADREC;

typedef struct TextObj {
    u8 pad0[0x26];
    s16 z;
} TextObj;

/* per-character save slot: saved level masks (rune / legend / boss hints) */
typedef struct CHARSAVE {
    u16 rune[2];
    u16 legend[2];
    u16 boss[2];
    u8 pad_c[0xF0 - 0xC];
} CHARSAVE;

typedef struct PLAYERREC {
    u8 pad0[0xC];
    s32 character;
    u8 pad10[0xE8 - 0x10];
    s32 state;
    u8 padEC[0xDDC - 0xEC];
    CHARSAVE save[39];
    u8 pad326C[0x3338 - 0x326C];
    s32 unk3338;
    u8 pad333C[0x335C - 0x333C];
} PLAYERREC;

/* ------------------------------------------------------------------ */
/* data                                                                */
/* ------------------------------------------------------------------ */

extern const s32 crystal_order[];
extern PADREC PlayerControl[];
extern PLAYERREC gPlayers[];
extern u32 pad_edges[];
extern u32 pad_levels[];
extern f32 glow_scale;
extern s32 glow_tex;
extern s32 pad_lost_mask;
extern u32 all_edges;
extern u32 all_levels;
extern s32 level_intro_state;
extern s32 active_player_mask;
extern s32 gInventoryPanelsShown;
extern s32 button_d_tex;
extern s32 button_u_tex;
extern s32 button_r_tex;
extern s32 button_l_tex;
extern s32 button_o_tex;
extern s32 button_tri_tex;
extern s32 button_x_tex;
extern s32 gClockStepTicks;
extern u64 gControllerButtons;
extern s32 gDrawTextY;
extern s32 gLineSpacing;
extern s32 gGameMode;
extern s32 sLastWorldLevel;
extern s32 sWorldDataConst;
extern s32 gCurWorldIdx;
extern void *sPowerupsBuf;
extern u8 *gWinGlobals;

extern s32 OPTMENU_FADE;
extern s32 OPTMENU_FADE_HOLD;
extern s32 OPTMENU_FONT;
extern s32 OPTMENU_MARGIN_X;
extern s32 OPTMENU_MARGIN_Y;
extern s32 OPTMENU_MARGIN_TITLE;
extern s32 OPTMENU_MARGIN_PLAYER;
extern f32 OPTMENU_SCROLLZ;
extern s32 OPTMENU_ICON_TIME;
extern s32 general_hint_index;
extern s32 boss_hint_index;
extern s32 legend_hint_index;
extern s32 rune_hint_index;
extern s32 options_level;
extern s32 OPTMENU_FINISH_FRAMES;
extern s32 optmenu_choice_twice;
extern f32 optmenu_icon_z;
extern f32 msg_scale;
extern f32 optplyr_scale;
extern s32 slider_dxl;
extern s32 slider_dxr;
extern s32 OPTAUDIO_VOL_WIDTH;
extern s32 OPTAUDIO_VOL_HEIGHT;
extern s32 OPTCTL_FONT;
extern f32 OPTCTL_SCALE;
extern s32 OPTCTL_DY;

extern s32 options_state;
extern s32 good_wiz_enabled;
extern s32 optmenu_nochoice;
extern s32 vb_elapsed_menu;
extern s32 screen_dx;
extern s32 screen_dy;
extern s32 control_style;
extern s32 OPTMENU_SHADOW;
extern s32 OPTMSG_SHADOW;
extern s32 hint_submenu;
extern s32 general_hint_num;
extern s32 boss_hint_pass;
extern s32 boss_hint_num;
extern s32 legend_hint_pass;
extern s32 legend_hint_num;
extern s32 rune_hint_pass;
extern s32 rune_hint_num;
extern s32 sfx_sound_count;
extern s32 OPTMENU_VOL_DY;
extern s32 optmenu_abortall;
extern s32 title_choice;
extern s32 hints_inited;
extern s32 opt_restart_request;
extern s32 opt_quit_request;
extern s32 opt_force_player;

/* ------------------------------------------------------------------ */
/* functions                                                           */
/* ------------------------------------------------------------------ */

s32 AudioSetEnabled(s32);
s32 AudioSetVolSfx(s32);
s32 AudioSetVolMusic(s32);
s32 ScrollTextListNum(s32, s32);
void DrawScrollListText(s32, s32, s32, s32, s32, s32, s32, s32, s32);
f32 RestoreDrawStringScale(void);
f32 SetDrawStringScale(f32);
char *GetScrollText(s32, s32, s32, s32 *);
void controls_remove_active_player(s32);
void draw_fullscreen_inventory(void);
void draw_panels(void);
s32 ServeFireScroll(void);
s32 FireScrollActive(void);
void ticks_for_firescroll(void);
void player_save_controls(s32);
void init_player_select(s32);
void init_shop(s32);
void ClearAllPlayerControls(s32);
void AudioPlayerStart(s32);
void AudioMenuExit(void);
void AudioCursorSelect(void);
void AudioCursorH(void);
void AudioCursorV(void);
void AudioBuzzer(void);
void AudioSelectReset(void);
void AudioVolSfx(s32);
void AudioClampMusicVol(f32, f32);
void AudioSetEvt1(s32);
void SumnerHintsActivate(s32);
void pbScreenSetAdjust(s32, s32);
void OSSetSoundMode(u32);
s32 WorldOpen(s32);
s32 towerGetRuneNearStat(s32, s32);
s32 towerAllPlayersMetLevelReq(s32);
s32 PlayerHasShard(s32, s32);
s32 PlayerHasRune(s32, s32);
s32 GetScrollListMsg(s32, s32, s32, s32);
void FatalError(char *, s32);
void *StartFireScroll(char *, s32, s32, s32, s32, s32, s32, f32);

void mbBlitProject(void *, s32, s32);
void mbBlitInit3414(void *, s32);
void mbBlitCvtCoord(void *, f32);
void mbBlitCalcWidth(void *, s32, s32, f32);
void MBBlitSetAlpha(void *, s32);
s32 MBBlitGetTex(void *);
void mbInitBlitEntry(void *, s32, s32);
void *MBNewBlit(char *, s32, s32);
void *MBNewTempBlit(s32, s32, s32, s32, s32);
void *mbNewBlitSized(char *, s32, s32, s32, s32);
void *MBRemoveBlit(void *);
void MBBlitOrder(void *, void *);
s32 MBOX_FindTexture(char *, s32);
void MBTreeSetFlags(void *, s32, s32);
void MBTreeClearFlags(void *, s32, s32);
OPTNODE *MBNewNode(s32, s32, s32);
void MBNodeSetParent(u32, OPTNODE *);
void *MBRemoveNode(void *, s32);
void *AtreeMatch(void *, char *, s32);
u32 *AtreeInit(void *, u32 **, s32, s32);
void AtreeDelete(void *);
void AnimateATree(void *, s32, s32);
void CopyMat3(void *, void *);
void PitchMat3(void *, f32);
void MBWorldToScreen3D(f32 *, f32 *);
s32 FontHeight(s32, f32);
s32 MBFontStringWidth(char *);
void MBSetFont(s32);
void MBSetFontColor(u32);
s32 MBSetFontFlags(s32);
void MBSetFontAlpha(s32);
void MBSetFontScale(f32, f32);
void MBSetFontScaleSpace(f32, f32);
TextObj *MBDrawText(s32, s32, char *);
TextObj *DrawTextKeepScale(s32, s32, s32, u32, f32, char *);
s32 DrawNormalText(char *, s32, f32);
s32 DrawStringText(s32, s32, s32, s32, s32, s32, ...);
s32 GetStringListMsg(s32, s32);
s32 StringTextWidth(s32, s32, f32);
s32 StringTextHeight(s32, s32, s32, f32);
s32 sprintf(char *, const char *, ...);

s32 OptionsStart(s32);
void do_screenmenu(void);
void do_controlsmenu(OPTMENU *, s32);
void do_audiomenu(OPTMENU *);
void position_audioslider(VolumeBar *, s32, s32, s32, s32, s32);
void start_audioslider(VolumeBar *);
s32 do_optmenu(OPTMENU *, s32);
void show_optmenu(OPTMENU *);
void end_optmenu(s32, s32);
s32 finish_optmenu(OPTMENU *, s32);
void remove_optmenu(OPTMENU *);
void end_all_optmenus(void);
void start_optmenu(OPTMENU *, s32);
void start_optmenu_nostack(OPTMENU *, s32);
void next_rune_hint(s32);
void next_legend_hint(s32);
void next_boss_hint(s32);
void next_general_hint(s32);

/* ---- .data: option menus (0x8011DD20) ---- */
extern OPTITEM optitems_audio[4];
extern s32 titlemenu_rgb_off[3];
extern s32 titlemenu_rgb_on[3];
extern s32 titlemenu_rgb_hi[3];
extern s32 optmenu_rgb_off[3];
extern s32 optmenu_rgb_on[3];
extern s32 optmenu_rgb_hi[3];
extern s32 optmenu_rgb_text[3];
extern s32 optmenu_rgb_ctls[3];
extern char optstr_icon_arrow[11];
extern char optstr_scroll_a1[9];
extern char optstr_logo_burn1[11];
extern char optstr_scroll_a2[9];
extern char optstr_yesno[2][8];
extern OPTITEM optitems_8011DE50[3];
extern OPTMENU titlemenu_menu;
extern OPTITEM optitems_8011DFA4[5];
extern OPTMENU optmenu_8011E058;
extern OPTITEM optitems_8011E140[6];
extern OPTMENU optmenu_8011E218;
extern OPTITEM optitems_8011E300[4];
extern OPTMENU optmenu_8011E390;
extern OPTITEM optitems_8011E478[3];
extern OPTMENU optmenu_8011E4E4;
extern OPTITEM optitems_8011E5CC[3];
extern OPTMENU optmenu_8011E638;
extern OPTITEM optitems_8011E720[3];
extern OPTMENU optmenu_8011E78C;
extern OPTITEM optitems_8011E874[3];
extern OPTMENU optmenu_8011E8E0;
extern OPTMENU optmenu_8011E9C8;
extern OPTITEM optitems_8011EAB0[3];
extern OPTMENU optmenu_8011EB1C;
extern OPTITEM optitems_8011EC04[4];
extern OPTMENU optmenu_8011EC94;
extern OPTITEM optitems_8011ED7C[4];
extern OPTMENU optmenu_8011EE0C;
extern OPTITEM optitems_8011EEF4[3];
extern OPTMENU optmenu_8011EF60;
extern char optstr_styles[4][16];
extern OPTITEM optitems_8011F088[5];
extern OPTMENU optmenu_8011F13C;
extern OPTITEM optitems_8011F224[2];
extern OPTMENU optmenu_8011F26C;
extern OPTITEM optitems_8011F354[3];
extern OPTMENU optmenu_8011F3C0;
extern OPTITEM optitems_8011F4A8[3];
extern OPTMENU optmenu_8011F514;
extern OPTITEM optitems_8011F5FC[3];
extern OPTMENU optmenu_8011F668;
extern OPTITEM optitems_8011F750[5];
extern OPTMENU hintmenu_menu;
extern OPTITEM optitems_8011F8EC[1];
extern OPTMENU optmenu_8011F910;
extern s32 rune_idx_table[13];
extern f32 opt_vec_8011FA2C[3];
extern CTLLABEL ctl_label_pos[16];
extern CTLBLIT ctl_blits[3];

OPTITEM optitems_audio[4] = {
    {"Music Volume", 23, 52, 0, 0x0, 0, 0, 0, 0},
    {"Sfx Volume", 24, 52, 0, 0x0, 0, 0, 0, 0},
    {"Mono", 25, 0, "Stereo", 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
s32 titlemenu_rgb_off[3] = {180, 50, 10};
s32 titlemenu_rgb_on[3] = {255, 255, 255};
s32 titlemenu_rgb_hi[3] = {130, 0, 234};
s32 optmenu_rgb_off[3] = {92, 26, 3};
s32 optmenu_rgb_on[3] = {255, 255, 255};
s32 optmenu_rgb_hi[3] = {130, 0, 234};
s32 optmenu_rgb_text[3] = {255, 255, 255};
s32 optmenu_rgb_ctls[3] = {0, 0, 0};
char optstr_icon_arrow[11] = "ICON_ARROW";
char optstr_scroll_a1[9] = "SCROLL_A";
char optstr_logo_burn1[11] = "LOGO_BURN1";
char optstr_scroll_a2[9] = "SCROLL_A";
char optstr_yesno[2][8] = {"No", "Yes"};
OPTITEM optitems_8011DE50[3] = {
    {"Start", 11, 0, 0, 0x0, 0, 0, 0, 0},
    {"Options", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU titlemenu_menu = {2, 1.2f, 0, -256, 304, -1, -1, optitems_8011DE50, 0, 0, titlemenu_rgb_off, titlemenu_rgb_on, titlemenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, 0, -1, -1, 0, 0, 0, -1, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011DFA4[5] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Game Options", 16, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E058 = {5, 1.2f, "Options", 128, -1, -1, -1, optitems_8011DFA4, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E140[6] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Manage Character", 13, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shop", 14, 0, 0, 0x0, 0, 0, 0, 0},
    {"Inventory", 15, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Game", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E218 = {3, 1.2f, "Tower Menu", 128, -1, -1, -1, optitems_8011E140, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E300[4] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Compass", 20, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E390 = {6, 1.2f, "Settings", 128, -1, -1, -1, optitems_8011E300, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E478[3] = {
    {"Settings", 12, 0, 0, 0x0, 0, 0, 0, 0},
    {"Quit Level", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E4E4 = {4, 1.2f, "Game Menu", 128, -1, -1, -1, optitems_8011E478, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E5CC[3] = {
    {"Audio", 17, 0, 0, 0x0, 0, 0, 0, 0},
    {"Controls", 21, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E638 = {7, 1.2f, "Settings", 128, -1, -1, -1, optitems_8011E5CC, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E720[3] = {
    {"Difficulty", 18, 0, 0, 0x0, 0, 0, 0, 0},
    {"Multiplayer Mode", 19, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E78C = {9, 1.2f, "Game Options", 128, -1, -1, -1, optitems_8011E720, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011E874[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 38, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011E8E0 = {20, 1.2f, "Abort Level?", -256, -1, -1, -1, optitems_8011E874, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTMENU optmenu_8011E9C8 = {8, 1.2f, "Audio", 128, 108, -1, -1, optitems_audio, 245, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.8f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011EAB0[3] = {
    {"No", -1, 0, 0, 0x0, 0, 0, 0, 0},
    {"Yes", 37, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011EB1C = {19, 1.2f, "Quit Game?", -256, -1, -1, -1, optitems_8011EAB0, 96, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 64, 320, 220, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011EC04[4] = {
    {"Easy", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Medium", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Hard", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011EC94 = {10, 1.2f, "Difficulty", 128, -1, -1, -1, optitems_8011EC04, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011ED7C[4] = {
    {"Normal", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Stun Other Players", 29, 0, 0, 0x0, 0, 0, 0, 0},
    {"Shots Hurt Other Players", 30, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011EE0C = {11, 1.2f, "Multiplayer Mode", 128, -1, -1, -1, optitems_8011ED7C, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011EEF4[3] = {
    {"Hide", 32, 0, 0, 0x0, 0, 0, 0, 0},
    {"Show", 31, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011EF60 = {12, 1.2f, "Compass", 128, -1, -1, -1, optitems_8011EEF4, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
char optstr_styles[4][16] = {"Default", "Arcade", "Robotron", "One Handed"};
OPTITEM optitems_8011F088[5] = {
    {"Style ", 33, 0, 0, 0x0, 0, 0, 0, 0},
    {"Rumble Feature ", 34, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Aim ", 35, 0, 0, 0x0, 0, 0, 0, 0},
    {"Auto Attack ", 36, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F13C = {13, 1.2f, "Controls", 128, -1, -1, -1, optitems_8011F088, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F224[2] = {
    {optstr_styles[0], 33, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F26C = {14, 1.2f, "Control Style", -256, 265, -1, -1, optitems_8011F224, 502, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -48, optstr_scroll_a2, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F354[3] = {
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {"On", 28, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F3C0 = {15, 1.2f, "Rumble Feature", 128, -1, -1, -1, optitems_8011F354, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F4A8[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F514 = {16, 1.2f, "Auto Aim", 128, -1, -1, -1, optitems_8011F4A8, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F5FC[3] = {
    {"On", 27, 0, 0, 0x0, 0, 0, 0, 0},
    {"Off", 26, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F668 = {17, 1.2f, "Auto Attack", 128, -1, -1, -1, optitems_8011F5FC, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, optstr_logo_burn1, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F750[5] = {
    {"General Hints", 39, 0, 0, 0x0, 0, 0, 0, 0},
    {"Guardians", 40, 0, 0, 0x0, 0, 0, 0, 0},
    {"Items of Legend", 41, 0, 0, 0x0, 0, 0, 0, 0},
    {"Runestones", 42, 0, 0, 0x0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU hintmenu_menu = {22, 1.2f, "How Can I Help You?", 128, -1, -1, -1, optitems_8011F750, 1267, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 1.0f, optstr_icon_arrow, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
OPTITEM optitems_8011F8EC[1] = {
    {0, 0, 0, 0, 0x0, 0, 0, 0, 0},
};
OPTMENU optmenu_8011F910 = {23, 0.8f, "", 192, -1, -1, -1, optitems_8011F8EC, 113, 304, optmenu_rgb_off, optmenu_rgb_on, optmenu_rgb_hi, 0.667f, 0, 0.05f, -16, optstr_scroll_a1, -1, 8, 480, 360, 0, 290, 142, 224, 172, 0, 0, 0, 0, 0, 0, 0, 0, 0, {0}, 0, 0, 0, 0, 0};
s32 rune_idx_table[13] = {8, 9, 4, 1, 2, 3, 10, 7, 5, 6, 11, 12, 13};
f32 opt_vec_8011FA2C[3] = {1.0f, 1.0f, 1.0f};
CTLLABEL ctl_label_pos[16] = {{2, -125, 108}, {2, -142, 128}, {2, -155, 145}, {2, -155, 174}, {2, -152, 200}, {2, -136, 223}, {1, -26, 256}, {1, 30, 256}, {2, -72, 245}, {0, 72, 245}, {0, 127, 110}, {0, 140, 128}, {0, 136, 148}, {0, 156, 168}, {0, 136, 191}, {0, 160, 222}};
CTLBLIT ctl_blits[3] = {{"CONTROLER_1", 96, 104, -1, -1, 0}, {"CONTROLER_2", 352, 104, -1, -1, 0}, {"CONTROLER_3", 128, 232, -1, -1, 0}};
/* ---- .sdata ---- */
s32 OPTMENU_FADE = 40;
s32 OPTMENU_FADE_HOLD = 5;
s32 OPTMENU_FONT = 6;
s32 OPTMENU_MARGIN_X = 64;
s32 OPTMENU_MARGIN_Y = 64;
s32 OPTMENU_MARGIN_TITLE = 58;
s32 OPTMENU_MARGIN_PLAYER = 34;
f32 OPTMENU_SCROLLZ = 63900.0f;
s32 OPTMENU_ICON_TIME = 15;
s32 general_hint_index = -1;
s32 boss_hint_index = -1;
s32 legend_hint_index = -1;
s32 rune_hint_index = -1;
s32 options_level = -1;
s32 OPTMENU_FINISH_FRAMES = 30;
s32 optmenu_choice_twice = 1;
f32 optmenu_icon_z = 1.1f;
f32 msg_scale = 0.667f;
f32 optplyr_scale = 0.667f;
s32 slider_dxl = -52;
s32 slider_dxr = -24;
s32 OPTAUDIO_VOL_WIDTH = 264;
s32 OPTAUDIO_VOL_HEIGHT = 64;
s32 OPTCTL_FONT = -1;
f32 OPTCTL_SCALE = 1.0f;
s32 OPTCTL_DY = 2;

/* ---- .sbss (reverse definition order) ---- */
/* opt_force_player (0x80344AF8) is defined in player.c: do_players drives it. */
extern s32 opt_force_player;
s32 opt_quit_request;
s32 opt_restart_request;
s32 hints_inited;
s32 title_choice;
s32 optmenu_abortall;
s32 OPTMENU_VOL_DY;
s32 sfx_sound_count;
s32 rune_hint_num;
s32 rune_hint_pass;
s32 legend_hint_num;
s32 legend_hint_pass;
s32 boss_hint_num;
s32 boss_hint_pass;
s32 general_hint_num;
s32 hint_submenu;
s32 OPTMSG_SHADOW;
s32 OPTMENU_SHADOW;
s32 control_style;
s32 screen_dy;
s32 screen_dx;
s32 vb_elapsed_menu;
s32 optmenu_nochoice;
s32 good_wiz_enabled;
s32 options_state;

/* ---- .bss ---- */
char optglobals[0x40];
OPTMENU *optionsStack[16];
s32 optionsAudioAndPrefs30[8];
/* ===== auto/text_80070A60.c ===== */
#pragma push
#pragma exceptions on

s32 HintMenu(s32 arg0) {
    if (arg0 < 0) {
        hints_inited = 0;
        return 0;
    }
    if (options_state != 0) {
        return 0;
    }
    if (hints_inited == 0) {
        hints_inited = 1;
        next_general_hint(0);
    }
    next_boss_hint(0);
    next_legend_hint(0);
    next_rune_hint(0);
    optmenu_nochoice = 0;
    start_optmenu(&hintmenu_menu, arg0);
    return 1;
}
#pragma pop

/* ===== auto/text_80070B00.c ===== */
#pragma push
#pragma exceptions on

void TitleMenuEnd(void) {
    if (options_state != 0) {
        end_optmenu(-1, 1);
    }
    optmenu_abortall = 0;
}
#pragma pop

/* ===== auto/text_80070B3C.c ===== */
#pragma push
/* Functions from 0x80070B3C to 0x80070BA4, found by decomp-toolkit. */
s32 TitleMenu(s32 arg0) {
    s32 ret;

    titlemenu_menu.y = arg0;
    ret = 0;
    if (optmenu_abortall != 0 && options_state == 0) {
        return 2;
    }
    if (options_state == 2) {
        if (title_choice != 0) {
            title_choice = 0;
            ret = 1;
        }
    } else if (options_state != 0) {
        ret = 1;
    }
    return ret;
}
#pragma pop

/* ===== auto/text_80070BA4.c ===== */
#pragma push
#pragma exceptions on

void TitleMenuInit(s32 arg0) {
    optmenu_nochoice = 0;
    start_optmenu(&titlemenu_menu, arg0);
}
#pragma pop

/* ===== auto/text_80070BD8.c ===== */
#pragma push
/* Functions from 0x80070BD8 to 0x80070BDC, found by decomp-toolkit. */

void DeleteOptionBlits(void) {

}
#pragma pop

/* ===== auto/text_80070BDC.c ===== */
#pragma push
BOOL OptionsDone(void) {
    if (FireScrollActive() != 0) {
        return FALSE;
    }
    if (options_state != 0) {
        return FALSE;
    }
    return TRUE;
}
#pragma pop

/* ===== auto/text_80070C24.c ===== */
#pragma push
#pragma exceptions on

#define HELD64 gControllerButtons

static inline u32 PackColor(s32 *c) {
    return ((c[0] & 0xFF) << 16) | ((c[1] & 0xFF) << 8) | (c[2] & 0xFF);
}

static inline s32 IsHeld64(u64 mask) {
    return (HELD64 & mask) != 0;
}

static inline s32 ClampInt(s32 v, s32 lo, s32 hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline void FreeWin(void **win) {
    *win = MBRemoveBlit(*win);
}

static inline void FreeVolumeBar(VolumeBar *bar) {
    FreeWin(&bar->win[1]);
    FreeWin(&bar->win[2]);
    FreeWin(&bar->win[0]);
    FreeWin(&bar->win[4]);
    FreeWin(&bar->win[3]);
}

static inline void FreeWinChecked(void **win) {
    if (*win != NULL) {
        *win = MBRemoveBlit(*win);
    }
}

static inline void MarkSelected(OPTMENU *menu, s32 *selected) {
    s32 i;

    for (i = 0; i < menu->num_items; i++) {
        if (i == *selected) {
            menu->items[i].on = 1;
        } else {
            menu->items[i].on = 0;
        }
    }
}

static inline void MarkToggle(OPTMENU *menu, s32 *flag) {
    s32 i;

    for (i = 0; i < menu->num_items; i++) {
        if (i == !*flag) {
            menu->items[i].on = 1;
        } else {
            menu->items[i].on = 0;
        }
    }
}

static inline void LoadSprite(CTLBLIT *s) {
    s->win = MBNewBlit(s->name, s->x, s->y);
    mbBlitProject(s->win, s->w, s->h);
}

#pragma optimize_for_size on
s32 DoOptions(void) {
    s32 act;
    s32 player;
    s32 freed = 0;
    u8 *data = (u8 *)optitems_audio;
    OPTGLOBALS *g = &OPTG;
    s32 state;
    OPTITEM *entry;
    OPTMENU *menu;
    s32 *mode;
    void **p;
    s32 j;
    void **q;
    s32 i;

    if ((gControllerButtons & 8) != ((u32)(act = 0) | (u32)(act = 0))) {
        if ((pad_edges[0] & 0x02000000) || (pad_levels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = gClockStepTicks;
    }
    state = ServeFireScroll();
    if (options_state == 0 && good_wiz_enabled == 0 && opt_force_player < 0 &&
        !(gGameMode == 0x4010 && level_intro_state != 0)) {
        for (i = 0; i < 4; i++) {
            if (gPlayers[i].state == 1 && (PlayerControl[i].held & 0x40000) && OptionsStart(i) != 0) {
                break;
            }
        }
    }
    if (pad_lost_mask != 0 && ((gGameMode != 0x4010 && gGameMode != 0x400C) || options_state != 0)) {
        ticks_for_firescroll();
    }
    if (options_state == 0) {
        return state;
    }
    if (options_state == 1) {
        return finish_optmenu(g->stack[0], 0);
    }
    if (options_level > 0 && g->stack[options_level - 1] != NULL) {
        finish_optmenu(g->stack[options_level - 1], 0);
    }
    if (options_level < 3 && g->stack[options_level + 1] != NULL) {
        finish_optmenu(g->stack[options_level + 1], 0);
    }
    menu = g->stack[options_level];
    player = menu->player;
    if (gInventoryPanelsShown != 0) {
        s32 res;

        draw_panels();
        res = do_optmenu(menu, 0);
        if (menu->icon_node != NULL) {
            MBTreeSetFlags(menu->icon_node, 2, 0);
        }
        if (menu->burn_blit != NULL) {
            mbBlitInit3414(menu->burn_blit, 1);
        }
        if (menu->title_blit != NULL) {
            mbBlitInit3414(menu->title_blit, 1);
        }
        if (res == -2 || res == -1 || res == 0xF) {
            draw_fullscreen_inventory();
        }
        return 1;
    }
    if (options_state != 2 || state == 0) {
        show_optmenu(menu);
        act = do_optmenu(menu, 1);
    }
    entry = &menu->items[menu->sel];
    AudioClampMusicVol(0.1f, -1.0f);
    switch (options_state) {
    case 2:
        if (gControllerButtons & 4) {
            act = 0xB;
        }
        switch (act) {
        case 1:
            title_choice = 1;
            break;
        case 0xC:
            AudioCursorSelect();
            start_optmenu((OPTMENU *)(data + 0x338), player);
            break;
        case 0xB:
            optmenu_abortall = 1;
            end_optmenu(-1, 0);
            break;
        case -1:
        case -2:
            start_optmenu(0, player);
            controls_remove_active_player(player);
            return 1;
        }
        break;
    case 3:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x670), player);
            break;
        case 0xD:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_player_select(1);
            if (player >= 0) {
                gPlayers[player].state = 2;
                gPlayers[player].unk3338 = 1;
            }
            break;
        case 0xE:
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            AudioCursorSelect();
            init_shop(1);
            break;
        case 0xF:
            AudioCursorSelect();
            while (options_level >= 0) {
                end_optmenu(-1, 1);
            }
            init_shop(2);
            break;
        case 0x25:
            start_optmenu((OPTMENU *)(data + 0xDFC), player);
            ((OPTMENU *)(data + 0xDFC))->sel = 0;
            break;
        }
        break;
    case 4:
        switch (act) {
        case 0xC:
            start_optmenu((OPTMENU *)(data + 0x918), player);
            break;
        case 0x26:
            start_optmenu((OPTMENU *)(data + 0xBC0), player);
            ((OPTMENU *)(data + 0xBC0))->sel = 0;
            break;
        }
        break;
    case 5:
    case 6:
    case 7:
        switch (act) {
        case 0x11:
            start_optmenu((OPTMENU *)(data + 0xCA8), player);
            g->bar[0].value = g->music_vol;
            g->bar[1].value = g->sfx_vol;
            start_audioslider(&g->bar[0]);
            start_audioslider(&g->bar[1]);
            sfx_sound_count = 0;
            break;
        case 0x10:
            start_optmenu((OPTMENU *)(data + 0xA6C), player);
            break;
        case 0x14:
            start_optmenu((OPTMENU *)(data + 0x1240), player);
            ((OPTMENU *)(data + 0x1240))->sel = g->sel98;
            break;
        case 0x15:
            start_optmenu((OPTMENU *)(data + 0x141C), player);
            break;
        }
        break;
    case 9:
        switch (act) {
        case 0x12:
            start_optmenu((OPTMENU *)(data + 0xF74), player);
            ((OPTMENU *)(data + 0xF74))->sel = g->sel94;
            break;
        case 0x13:
            start_optmenu((OPTMENU *)(data + 0x10EC), player);
            ((OPTMENU *)(data + 0x10EC))->sel = g->sel9C;
            break;
        }
        break;
    case 19:
        switch (act) {
        case 0x25:
            opt_quit_request = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 20:
        switch (act) {
        case 0x26:
            opt_restart_request = 1;
            end_optmenu(-1, -1);
            break;
        }
        break;
    case 8: {
        s32 dir = 0;

        AudioClampMusicVol(0.0f, 1.0f);
        do_audiomenu(menu);
        switch (act) {
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            switch (entry->code) {
            case 0x18:
                g->bar[1].value += (dir + 1) * vb_elapsed_menu;
                g->bar[1].value = ClampInt(g->bar[1].value, 0, 0xFF);
                if (g->sfx_vol != g->bar[1].value) {
                    AudioSetVolSfx(g->bar[1].value);
                    g->sfx_vol = g->bar[1].value;
                } else if (sfx_sound_count > 0xF) {
                    AudioVolSfx(1);
                    sfx_sound_count = 0;
                }
                break;
            case 0x17:
                g->bar[0].value += (dir + 1) * vb_elapsed_menu;
                g->bar[0].value = ClampInt(g->bar[0].value, 0, 0xFF);
                AudioSetVolMusic(g->bar[0].value);
                AudioSetEvt1(0x80);
                g->music_vol = g->bar[0].value;
                break;
            case 0x19:
                if (act == 3 || act == 4) {
                    AudioCursorH();
                    mode = &g->sound_mode;
                    entry->value ^= 1;
                    *mode = entry->value;
                    OSSetSoundMode(*mode == 1 ? 1 : 0);
                    AudioSetEnabled(*mode);
                }
                break;
            }
            break;
        case -2:
        case -1:
            p = &g->bar[0].win[1];
            *p = MBRemoveBlit(*p);
            p = &g->bar[0].win[2];
            *p = MBRemoveBlit(*p);
            p = &g->bar[0].win[0];
            *p = MBRemoveBlit(*p);
            p = &g->bar[0].win[4];
            *p = MBRemoveBlit(*p);
            p = &g->bar[0].win[3];
            *p = MBRemoveBlit(*p);
            p = &g->bar[1].win[1];
            *p = MBRemoveBlit(*p);
            p = &g->bar[1].win[2];
            *p = MBRemoveBlit(*p);
            p = &g->bar[1].win[0];
            *p = MBRemoveBlit(*p);
            p = &g->bar[1].win[4];
            *p = MBRemoveBlit(*p);
            p = &g->bar[1].win[3];
            *p = MBRemoveBlit(*p);
            AudioPlayerStart(player);
            freed = 1;
            break;
        case 23:
        case 24:
        case 25:
            break;
        default:
            switch (entry->code) {
            case 0x18:
                if (sfx_sound_count > 0x3C) {
                    AudioVolSfx(0);
                    sfx_sound_count = 0;
                }
                break;
            }
            break;
        }
        break;
    }
    case 10: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->sel94) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->sel94 = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 11: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->sel9C) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1C:
        case 0x1D:
        case 0x1E:
            g->sel9C = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 12: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == g->sel98) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 1:
            break;
        case 0x1F:
            g->sel98 = 1;
            AudioPlayerStart(player);
            break;
        case 0x20:
            g->sel98 = 0;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 18: {
        s32 dir = 0;

        do_screenmenu();
        switch (act) {
        case 2:
            screen_dx = 0;
            screen_dy = 0;
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 3:
        case 5:
            dir = -2;
        case 4:
        case 6:
            screen_dx += (dir + 1) * 4;
            screen_dx = ClampInt(screen_dx, -0x80, 0x80);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case 7:
        case 9:
            dir = -2;
        case 8:
        case 10:
            screen_dy += dir + 1;
            screen_dy = (screen_dy < -0x28) ? -0x28 : ((screen_dy > 0x28) ? 0x28 : screen_dy);
            pbScreenSetAdjust(screen_dx, screen_dy);
            break;
        case -2:
        case -1:
            pbScreenSetAdjust(g->screen_dx, g->screen_dy);
            break;
        }
        break;
    }
    case 13:
        switch (act) {
        case 0x21:
            control_style = PlayerControl[player].style;
            start_optmenu((OPTMENU *)(data + 0x154C), player);
            for (i = 0; i < 3; i++) {
                LoadSprite(&((CTLBLIT *)(data + 0x1DD8))[i]);
            }
            AudioPlayerStart(player);
            break;
        case 0x22:
            start_optmenu((OPTMENU *)(data + 0x16A0), player);
            break;
        case 0x23:
            start_optmenu((OPTMENU *)(data + 0x17F4), player);
            break;
        case 0x24:
            start_optmenu((OPTMENU *)(data + 0x1948), player);
            break;
        case -1:
            player_save_controls(player);
            break;
        }
        break;
    case 14: {
        s32 pl = player;
        s32 dir = 0;

        if (player >= 0) {
            menu->items->text = ((char (*)[16])(data + 0x1328))[control_style];
            do_controlsmenu(menu, pl);
        }
        switch (act) {
        case 3:
            dir = -2;
        case 4:
            switch (entry->code) {
            case 0x21:
                if (player >= 0) {
                    control_style += dir + 1;
                    if (control_style < 0) {
                        control_style += 3;
                    }
                    control_style %= 3;
                    AudioCursorH();
                }
                break;
            }
            break;
        case -1:
            act = 0;
            break;
        case -2:
        case 0x21:
            PlayerControl[player].style = control_style;
            for (j = 0; j < 3; j++) {
                q = &((CTLBLIT *)(data + 0x1DD8))[j].win;
                p = q;
                if (*p != NULL) {
                    *p = MBRemoveBlit(*p);
                }
            }
            AudioPlayerStart(player);
            start_optmenu(0, player);
            break;
        }
        break;
    }
    case 15: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == PlayerControl[player].rumble) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1B:
            break;
        case 0x1A:
        case 0x1C:
        case 0x1D:
        case 0x1E:
            PlayerControl[player].rumble = menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 16: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == !PlayerControl[player].autoaim) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[player].autoaim = !menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 17: {
        s32 n = 0;

        for (; n < menu->num_items; n++) {
            if (n == !PlayerControl[player].autoattack) {
                menu->items[n].on = 1;
            } else {
                menu->items[n].on = 0;
            }
        }
        switch (act) {
        case 0x1A:
        case 0x1B:
            PlayerControl[player].autoattack = !menu->sel;
            AudioPlayerStart(player);
            break;
        }
        break;
    }
    case 22:
        hint_submenu = act;
        switch (act) {
        case 0x27:
            next_general_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = "A Hint for You";
            ScrollTextListNum(1, 3);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x28:
            next_boss_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0xC, boss_hint_index, NULL);
            ScrollTextListNum(1, 0);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x29:
            next_legend_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title = GetScrollText(1, 0x28, legend_hint_index, NULL);
            ScrollTextListNum(1, 2);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case 0x2A:
            next_rune_hint(1);
            ((OPTMENU *)(data + 0x1BF0))->title =
                GetScrollText(1, 0x1B, ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1, NULL);
            ScrollTextListNum(1, 1);
            start_optmenu((OPTMENU *)(data + 0x1BF0), player);
            break;
        case -2:
        case -1:
            SumnerHintsActivate(player);
            break;
        }
        break;
    case 23: {
        u32 color = PackColor(menu->rgb_off);
        s32 y;

        SetDrawStringScale(menu->scale);
        switch (hint_submenu) {
        case 0x27:
            DrawScrollListText(1, -0x100, -((OPTMENU *)(data + 0x1BF0))->y, 0, 6, color, 3, general_hint_index, general_hint_num);
            break;
        case 0x28: {
            s32 k;

            y = 0x70;
            for (k = 0; k < boss_hint_pass; k++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 0, boss_hint_index, k);
                y = gDrawTextY + 0x10;
            }
            break;
        }
        case 0x29:
            y = 0x70;
            for (j = 0; j < legend_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 2, legend_hint_index, j);
                y = gDrawTextY + 0x10;
            }
            break;
        case 0x2A: {
            s32 n = ((s32 *)(data + 0x1CD8))[rune_hint_index] - 1;

            y = 0x70;
            for (j = 0; j < rune_hint_pass; j++) {
                DrawScrollListText(1, -0x100, y, 0, 6, color, 1, n, j);
                y = gDrawTextY;
            }
            break;
        }
        }
        RestoreDrawStringScale();
        break;
    }
    }
    if (act == -2 || act == -1) {
        start_optmenu(0, player);
        if (!freed) {
            AudioMenuExit();
        }
    }
    return 1;
}
#pragma pop

/* ===== auto/text_80071E1C.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 OptionsStart(s32 arg0) {
    u8 *base = (u8 *)optitems_audio;
    OPTITEM *e;
    s32 i;

    if (options_state != 0) {
        return options_state;
    }
    optmenu_nochoice = 0;
    switch (gGameMode) {
    case 0x8009:
        start_optmenu((OPTMENU *)(base + 0x338), arg0);
        break;
    case 0x4010:
        if (sLastWorldLevel == sWorldDataConst) {
            start_optmenu((OPTMENU *)(base + 0x4F8), arg0);
        } else {
            start_optmenu((OPTMENU *)(base + 0x7C4), arg0);
            i = 0;
            while (1) {
                e = &(*(OPTITEM **)(base + 0x7E0))[i];
                if (e->text == NULL) {
                    break;
                }
                switch (e->code) {
                case 0x26:
                    if (gCurWorldIdx == 0xC) {
                        e->value = -1;
                    } else {
                        e->value = 0;
                    }
                    break;
                }
                i++;
            }
        }
        AudioSelectReset();
        break;
    }
    if (options_state != 0) {
        AudioCursorSelect();
    }
    return options_state;
}
#pragma pop

/* ===== auto/text_80071F20.c ===== */
#pragma push
#pragma exceptions on


static inline void DrawSprite(s32 tex, s32 x, s32 y, s32 w, s32 h, f32 scale) {
    void *p = MBNewTempBlit(tex, x, y, w, h);
    if (p != NULL) {
        mbBlitCvtCoord(p, scale);
    }
}

void do_screenmenu(void) {
    char buf[64];
    s32 len = 0x10;
    s32 w = 2;
    f32 scale = 1.0f;
    s32 tex;

    tex = MBOX_FindTexture("AAAWHITE", 0);
    DrawSprite(tex, 1, 1, len, w, scale);
    DrawSprite(tex, 1, 1, w, len, scale);
    DrawSprite(tex, 0x1FF - len, 1, len, w, scale);
    DrawSprite(tex, 0x1FF - w, 1, w, len, scale);
    DrawSprite(tex, 1, 0x17F - w, len, w, scale);
    DrawSprite(tex, 1, 0x17F - len, w, len, scale);
    DrawSprite(tex, 0x1FF - len, 0x17F - w, len, w, scale);
    DrawSprite(tex, 0x1FF - w, 0x17F - len, w, len, scale);
    DrawSprite(tex, 0x100 - len, 0xC0 - w / 2, len * 2, w, scale);
    DrawSprite(tex, 0x100 - w / 2, 0xC0 - len, w, len * 2, scale);
    w = 0x20;
    DrawSprite(button_u_tex, 0x100 - w / 2, 0x90, w, w, scale);
    DrawSprite(button_l_tex, 0x100 - w - w / 2, 0xB0, w, w, scale);
    DrawSprite(button_r_tex, 0x120 - w / 2, 0xB0, w, w, scale);
    DrawSprite(button_d_tex, 0x100 - w / 2, 0xD0, w, w, scale);
}
#pragma pop

/* ===== auto/text_800721C8.c ===== */
#pragma push
#define CTL_RGB(d) ((u8)((s32 *)((d) + 0xE4))[2] | ((u8)((s32 *)((d) + 0xE4))[0] << 16 | (u8)((s32 *)((d) + 0xE4))[1] << 8))

#pragma push
#pragma opt_strength_reduction off
#pragma opt_propagation off
void do_controlsmenu(OPTMENU *menu, s32 arg1) {
    u8 *d = (u8 *)optitems_audio;
    s32 j;
    s32 font;
    s32 str;
    s32 w;
    s32 i;
    s32 h;
    u8 *s;
    u8 *t;
    s32 x;
    s32 y;
    u32 color;

    if (arg1 >= 0) {
        font = control_style;
        for (i = 0; i < 3; i++) {
            s = d + i * sizeof(CTLBLIT);
            s += 0x1DD8;
            mbBlitCalcWidth(*(void **)(s + 0x14), *(s32 *)(s + 4), *(s32 *)(s + 8), -1.0f);
            mbBlitProject(((CTLBLIT *)s)->win, ((CTLBLIT *)s)->w, ((CTLBLIT *)s)->h);
        }
        SetDrawStringScale(OPTCTL_SCALE);
        gLineSpacing = OPTCTL_DY;
        for (j = 0; j < 16; j++) {
            str = GetStringListMsg(3, font);
            w = StringTextWidth(str, j, OPTCTL_SCALE);
            h = StringTextHeight(str, j, -1, OPTCTL_SCALE);
            t = d + j * sizeof(CTLLABEL);
            t += 0x1D18;
            if (((CTLLABEL *)t)->type == 1) {
                x = -(((CTLLABEL *)t)->x + 0x100);
            } else if (((CTLLABEL *)t)->type == 2) {
                x = -(((CTLLABEL *)t)->x + 0x100 - w / 2);
            } else {
                y = w / 2;
                y = ((CTLLABEL *)t)->x + y;
                x = -(y + 0x100);
            }
            y = ((CTLLABEL *)t)->y - h / 2;
            color = CTL_RGB(d);
            DrawStringText(x, y, OPTCTL_FONT, color, str, j);
        }
        RestoreDrawStringScale();
        gLineSpacing = 0;
    }
}
#pragma pop
#pragma pop

/* ===== auto/text_8007234C.c ===== */
#pragma push
#pragma exceptions on
static inline void fn_8007234C_draw(VolumeBar *bar, OPTMENU *obj, OPTITEM *e, s32 t, s32 sel) {
    s32 x = t + OPTMENU_VOL_DY;
    position_audioslider(bar, obj->x, e->draw_y + x, OPTAUDIO_VOL_WIDTH, OPTAUDIO_VOL_HEIGHT, sel);
}

void do_audiomenu(OPTMENU *obj) {
    s32 t;
    u8 *base;
    s32 *p;
    s32 i;
    s32 sel;
    OPTITEM *e;
    s32 unused[2];

    base = (u8 *)optglobals;
    i = 0;
    t = FontHeight(OPTMENU_FONT, obj->scale);
    p = (s32 *)(base + 0x88);
    sfx_sound_count += vb_elapsed_menu;
    for (;;) {
        s32 off = i * sizeof(OPTITEM);
        e = (OPTITEM *)((u8 *)obj->items + off);
        if ((u32)e->text == 0) {
            break;
        }
        sel = (i == obj->sel) ? 0 : 1;
        switch (e->code) {
        case 23:
            fn_8007234C_draw((VolumeBar *)(base + 0x50), obj, e, t, sel);
            break;
        case 24:
            fn_8007234C_draw((VolumeBar *)(base + 0x68), obj, e, t, sel);
            break;
        case 25:
            e->on = *p + 1;
            e->value = *p;
            break;
        }
        i++;
    }
}
#pragma pop

/* ===== auto/text_80072470.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on


static const char sFontParch[] = "FONT32_PARCH";

#pragma optimize_for_size on
void position_audioslider(VolumeBar *arg0, s32 arg1, s32 arg2, s32 arg3, s32 arg4, s32 arg5) {
    s32 temp;
    s32 var_r31;
    s32 temp_r31;
    s32 pos[2];

    temp = (arg3 * arg0->value) / 255;
    var_r31 = temp;
    if (temp < 1) {
        var_r31 = 1;
    }
    mbBlitInit3414(arg0->win[0], 0);
    mbBlitInit3414(arg0->win[4], 0);
    mbBlitInit3414(arg0->win[1], 0);
    mbBlitInit3414(arg0->win[2], 0);
    mbBlitInit3414(arg0->win[3], 0);
    mbBlitCalcWidth(arg0->win[0], arg1 + slider_dxl, arg2, -1.0f);
    mbBlitCalcWidth(arg0->win[4], arg1 + arg3 + slider_dxr, arg2, -1.0f);
    mbBlitCalcWidth(arg0->win[1], arg1, arg2 + 0xB, -1.0f);
    mbBlitProject(arg0->win[1], arg3, 0x20);
    mbBlitCalcWidth(arg0->win[2], arg1, arg2 + 0xF, -1.0f);
    mbBlitProject(arg0->win[2], var_r31, 0x20);
    mbBlitCalcWidth(arg0->win[3], arg1 + var_r31 - 0x14, arg2 + 2, -1.0f);
    temp_r31 = arg5 * 100;
    MBBlitSetAlpha(arg0->win[0], temp_r31);
    MBBlitSetAlpha(arg0->win[4], temp_r31);
    MBBlitSetAlpha(arg0->win[1], arg5 * 150);
    MBBlitSetAlpha(arg0->win[2], arg5 * 160);
    MBBlitSetAlpha(arg0->win[3], temp_r31);
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800725D8.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on

void start_audioslider(VolumeBar *arg0) {
    arg0->win[1] = MBNewBlit("empty_bar", 0, 0);
    arg0->win[2] = MBNewBlit("pink_bar", 0, 0);
    arg0->win[0] = MBNewBlit("marker_left", 0, 0);
    arg0->win[4] = MBNewBlit("marker_right", 0, 0);
    arg0->win[3] = MBNewBlit("slider", 0, 0);
    mbBlitInit3414(arg0->win[0], 1);
    mbBlitInit3414(arg0->win[4], 1);
    mbBlitInit3414(arg0->win[1], 1);
    mbBlitInit3414(arg0->win[2], 1);
    mbBlitInit3414(arg0->win[3], 1);
}

#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_800726A8.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
s32 do_optmenu(OPTMENU *obj, s32 arg1) {
    u32 held;
    u32 pressed;
    s32 n;
    s32 start;

    if (gControllerButtons & 8) {
        if ((pad_edges[0] & 0x02000000) || (pad_levels[0] & 0x01000000)) {
            vb_elapsed_menu = 2;
        } else {
            vb_elapsed_menu = 0;
        }
    } else {
        vb_elapsed_menu = gClockStepTicks;
    }
    obj->time += vb_elapsed_menu;
    if (obj->player >= 0) {
        held = PlayerControl[obj->player].held;
        pressed = PlayerControl[obj->player].pressed;
    } else {
        held = all_edges;
        pressed = all_levels;
    }
    if (obj->num_items == 0) {
        for (n = 0; obj->items[n].text != 0; n++) {
        }
        obj->num_items = n;
    }
    while (obj->items[obj->sel].value < 0) {
        obj->sel++;
    }
    if (obj->sel >= obj->num_items) {
        obj->sel = 0;
    }
    if (obj->player >= 0 && !(active_player_mask & (1 << obj->player))) {
        optmenu_nochoice = 1;
    } else if (obj->state == 2) {
        if (held & 0x40000) {
            held |= 0x02000000;
        }
        optmenu_nochoice = 0;
    } else if (obj->title != 0) {
        if (held & 0x40000) {
            optmenu_nochoice = 1;
        }
    } else {
        optmenu_nochoice = 0;
    }
    if (optmenu_nochoice != 0) {
        return -2;
    }
    if (held & 0x02000000) {
        if (obj->items[obj->sel].value >= 0) {
            if (obj->flags & 0x400) {
                AudioCursorSelect();
            }
            return obj->items[obj->sel].code;
        }
        AudioBuzzer();
        return 0;
    }
    if (held & 0x08000000) {
        if (obj->flags & 0x800) {
            AudioMenuExit();
        }
        return -1;
    }
    if (held & 0x01000000) {
        return 2;
    }
    if (held & 0x10000003) {
        return 3;
    }
    if (held & 0x2000000C) {
        return 4;
    }
    if (arg1 != 0 && obj->items[0].text != 0) {
        if (held & 0x800000C0) {
            start = obj->sel;
            do {
                obj->sel++;
                if (obj->sel >= obj->num_items) {
                    obj->sel = 0;
                }
            } while (obj->sel != start && obj->items[obj->sel].value < 0);
            AudioCursorV();
            return 1;
        }
        if (held & 0x40000030) {
            start = obj->sel;
            do {
                obj->sel--;
                if (obj->sel < 0) {
                    obj->sel = obj->num_items - 1;
                }
            } while (obj->sel != start && obj->items[obj->sel].value < 0);
            AudioCursorV();
            return 1;
        }
    } else {
        if (held & 0x40000030) {
            return 7;
        }
        if (held & 0x800000C0) {
            return 8;
        }
    }
    if (pressed & 0x10000003) {
        return 5;
    }
    if (pressed & 0x2000000C) {
        return 6;
    }
    if (pressed & 0x40000030) {
        return 9;
    }
    if (pressed & 0x800000C0) {
        return 10;
    }
    return 0;
}
#pragma pop

/* ===== auto/text_80072AA4.c ===== */
#pragma push
typedef struct OPTCOLORS {
    u8 pad0[0xD8];
    s32 color[3];
} OPTCOLORS;

#define PACK_COLOR(c) ((((c)[0] & 0xFF) << 16) | (((c)[1] & 0xFF) << 8) | ((c)[2] & 0xFF))

static inline s32 PulsePhase(s32 time, s32 ramp) {
    s32 period = ramp * 2;
    s32 m = time % (OPTMENU_FADE_HOLD + period);
    s32 t = m;

    if (m > period) {
        t = 0;
    } else if (t > ramp) {
        t = period - t;
    }
    m == 2;
    return t;
}

static inline s32 PulseLerpR(s32 t, s32 range, s32 r) {
    s32 n = t * range - 1;
    return (r + n) / r;
}

static inline void SetTextZ(TextObj *obj, s32 z) {
    if (z != 0) {
        obj->z = (s16)z;
    }
}

static inline void DrawButtonText(s32 x, s32 y, u32 color, char *str, s32 z) {
    TextObj *obj;

    if (OPTMSG_SHADOW != 0) {
        DrawTextKeepScale(-(x + OPTMSG_SHADOW), y + OPTMSG_SHADOW, OPTMENU_FONT, 0, msg_scale, str);
    }
    obj = DrawTextKeepScale(-x, y, OPTMENU_FONT, color, msg_scale, str);
    SetTextZ(obj, z);
}

#pragma optimize_for_size on
#pragma exceptions on
#pragma opt_propagation off
void show_optmenu(OPTMENU *menu) {
    u8 *game = gWinGlobals;
    OPTCOLORS *colors = (OPTCOLORS *)optitems_audio;
    s32 i = 0;
    s32 sel;
    s32 z = 0;
    s32 tex = 0;
    s32 arrow = 0;
    s32 fade = 0;
    s32 y;
    s32 saved;
    s32 lineH;
    s32 baseZ;

    if (menu->icon_node != NULL) {
        MBTreeClearFlags(menu->icon_node, 2, 0);
    }
    if (menu->burn_blit != NULL) {
        mbBlitInit3414(menu->burn_blit, 0);
    }
    if (menu->title_blit != NULL) {
        mbBlitInit3414(menu->title_blit, 0);
    }
    if (menu->flags & 0x40) {
        tex = MBOX_FindTexture((char *)sFontParch, 0);
    }
    if (menu->flags & 0x20) {
        if (menu->finish_timer != 0) {
            fade = menu->finish_timer * 0xFF / OPTMENU_FINISH_FRAMES;
        } else if (menu->time < OPTMENU_FINISH_FRAMES) {
            fade = (OPTMENU_FINISH_FRAMES - menu->time) * 0xFF / OPTMENU_FINISH_FRAMES;
        }
    } else if (menu->finish_timer != 0) {
        return;
    }
    baseZ = menu->font;
    if (baseZ != 0) {
        s32 step;

        if (menu->finish_timer != 0) {
            step = 6 - menu->finish_timer * 6 / OPTMENU_FINISH_FRAMES;
        } else {
            step = (menu->time - 10) / 2;
        }
        if (step < 0) {
            z = baseZ;
        } else if (step < 6) {
            z = baseZ + step;
        }
    }
    if (menu->title != NULL && menu->title_blit != NULL) {
        s32 tx = -(menu->bx + menu->bw / 2);
        s32 ty = menu->by + OPTMENU_MARGIN_TITLE;
        TextObj *obj;
        u32 c;

        if (OPTMENU_SHADOW != 0) {
            DrawTextKeepScale(tx + OPTMENU_SHADOW, ty + OPTMENU_SHADOW, OPTMENU_FONT, 0, menu->title_scale, menu->title);
        }
        c = PACK_COLOR(colors->color);
        obj = DrawTextKeepScale(tx, ty, OPTMENU_FONT, c, menu->title_scale, menu->title);
        SetTextZ(obj, tex);
    }
    if (menu->flags & 0x200) {
        tex = 0;
    }
    saved = MBSetFontFlags(0);
    y = menu->y;
    lineH = FontHeight(OPTMENU_FONT, menu->scale);
    MBSetFont(OPTMENU_FONT);
    sel = menu->sel;
    while (1) {
        s32 alpha = fade;
        s32 flags = menu->flags;
        OPTITEM *entry = &menu->items[i];
        s32 entryZ;
        s32 entryTex;
        f32 scale;
        s32 selected;
        s32 col[3];
        s32 diff[3];
        s32 j;
        s32 x;
        s32 tm;
        char *str;
        TextObj *obj;

        if (entry->text == NULL) {
            break;
        }
        entryZ = z;
        scale = menu->scale;
        entryTex = tex;
        selected = 0;
        if (entry->value < 0 && fade < 0x80) {
            alpha = 0x80;
        }
        MBSetFontFlags(0);
        if (i == sel && entry->value >= 0) {
            s32 r = OPTMENU_FADE;
            s32 period = r * 2;
            s32 m = (tm = menu->time) % (OPTMENU_FADE_HOLD + period);
            s32 t = m;

            selected = 1;
            if (m > period) {
                t = 0;
            } else if (t > r) {
                t = period - t;
            }
            m == 2;
            if (optmenu_choice_twice != 0) {
                alpha += 0x7F - PulseLerpR(t, 0xFF, r) / 2;
                if (alpha > 0xFF) {
                    alpha = 0xFF;
                }
                if (glow_tex > 0) {
                    entryZ = glow_tex;
                }
                entryTex = 0;
                for (j = 0; j < 3; j++) {
                    col[j] = menu->rgb_hi[j];
                }
                MBSetFontFlags(0x4000);
            } else {
                for (j = 0; j < 3; j++) {
                    s32 from = menu->rgb_on[j];
                    s32 n;

                    diff[j] = menu->rgb_hi[j] - from;
                    n = t * diff[j] - 1;
                    col[j] = from + (r + n) / r;
                    col[j] = col[j] < 0 ? 0 : col[j] > 0xFF ? 0xFF : col[j];
                }
                entryTex = 0;
                scale *= menu->scale * (1.0 + glow_scale * ((f32)t / (f32)r));
            }
            flags &= ~0x200;
        } else if (-1 - i == sel && arrow == entry->value) {
            for (j = 0; j < 3; j++) {
                col[j] = menu->rgb_on[j];
            }
            entryTex = 0;
        } else {
            for (j = 0; j < 3; j++) {
                if (tex != 0 && z == 0) {
                    col[j] = 0xFF;
                } else {
                    col[j] = menu->rgb_off[j];
                }
            }
        }
        if ((entryTex == 0 || entryZ != 0) && (flags & 0x200)) {
            flags = entry->rgb;
        } else {
            flags = PACK_COLOR(col);
        }
        MBSetFontAlpha(alpha);
        MBSetFontColor(flags);
        MBSetFontScaleSpace(scale, scale);
        MBSetFontScale(menu->scale, menu->scale);
        if (arrow != 0 || (selected && entry->value > 0)) {
            x = menu->x + DrawNormalText(entry->text, OPTMENU_FONT, menu->scale);
            x += DrawNormalText(" ~ ", OPTMENU_FONT, menu->scale);
            str = entry->text2;
        } else {
            x = menu->x;
            str = entry->text;
        }
        obj = MBDrawText(x, y, str);
        if (entryZ != 0) {
            obj->z = (s16)entryZ;
        } else if (entryTex != 0) {
            obj->z = (s16)entryTex;
        }
        x += DrawNormalText(str, OPTMENU_FONT, menu->scale);
        if (entry->on > 0 && entry->on == arrow + 1) {
            obj = MBDrawText(x, y, " ~");
            x += DrawNormalText(" ~", OPTMENU_FONT, menu->scale);
            if (entryZ != 0) {
                obj->z = (s16)entryZ;
            } else if (entryTex != 0) {
                obj->z = (s16)entryTex;
            }
        }
        entry->draw_y = y;
        entry->draw_xend = x;
        MBSetFontAlpha(0);
        if (i == sel && optmenu_choice_twice != 0) {
            sel = -1 - sel;
        } else if (entry->text2 != NULL && arrow == 0) {
            arrow = 1;
        } else {
            if (obj != NULL) {
                y = lineH + entry->dy + y;
            }
            arrow = 0;
            i++;
        }
    }
    MBSetFontScaleSpace(1.0f, 1.0f);
    MBSetFontFlags(saved);
    if (menu->flags & 0x10) {
        s32 player = menu->player;

        if (player >= 0) {
            s32 px = player * 100 + 0x6A;
            s32 py = menu->by + OPTMENU_MARGIN_PLAYER;
            TextObj *obj;

            sprintf(optglobals, "Player %d", player + 1);
            obj = DrawTextKeepScale(-px, py, OPTMENU_FONT, PackColor(colors->color), optplyr_scale, optglobals);
            SetTextZ(obj, tex);
        }
    }
    if (menu->icon_node != NULL) {
        f32 angle = (menu->sel & 1) ? 3.141592654 : 0.0;
        s32 mx = menu->x;
        s32 my;
        s32 oy;
        s32 dy;
        f32 gap1[4];
        f32 pos[3];
        f32 gap2[5];

        if (mx < 0) {
            mx = -(mx + menu->w / 2);
        }
        my = lineH / 2 + menu->items[menu->sel].draw_y;
        if (!menu->icon_t) {
            oy = menu->icon_y;
            if (my != oy) {
                menu->icon_t = 1;
                my = oy;
            }
        } else if (menu->icon_t < OPTMENU_ICON_TIME) {
            menu->icon_t += vb_elapsed_menu;
            dy = my - menu->icon_y;
            my = menu->icon_y + dy * menu->icon_t / OPTMENU_ICON_TIME;
            angle += 3.141592654 * menu->icon_t / OPTMENU_ICON_TIME;
        } else {
            menu->icon_y = my;
            menu->icon_t = 0;
        }
        pos[0] = mx + menu->icon_dx;
        pos[1] = my;
        pos[2] = optmenu_icon_z;
        MBWorldToScreen3D(menu->icon_node->pos, pos);
        menu->icon_node->scale[2] = menu->icon_node->scale[1] = menu->icon_node->scale[0] = menu->icon_scale;
        CopyMat3(*(u8 **)(game + 4) + 0x240, menu->icon_node);
        {
            f32 a = angle;
            PitchMat3(menu->icon_node, a);
        }
        AnimateATree(&menu->anim, 0, 0);
    }
    if (menu->burn_blit != NULL) {
        mbInitBlitEntry(menu->burn_blit, (u32)menu->burn_frames, (menu->time >> 3) % 5);
    }
    if ((menu->flags & 0xF) && menu->finish_timer == 0) {
        s32 step;
        s32 bx;
        s32 k;
        s32 count = 0;
        char *label;
        s32 ix;
        s32 color;
        s32 by;
        s32 bh;
        s32 bw;
        OPTMENU *nv;
        s32 big;
        s32 fl;

        fl = menu->flags;
        for (k = 0; k < 4; k++) {
            if (fl & (1 << k)) {
                count++;
            }
        }
        color = count + 1;
        big = 0x200;
        step = big / color;
        bw = 32.0f * msg_scale;
        bh = 32.0f * msg_scale;
        nv = menu;
        by = nv->prompt_y;
        color = PACK_COLOR(colors->color);
        bx = 0;
        if (fl & 1) {
            bx += step;
            DrawButtonText(bx, by, color, "Back", tex);
            ix = bx - DrawNormalText("Back", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_tri_tex, ix, by, bw, bh);
        }
        if (menu->flags & 4) {
            bx += step;
            DrawButtonText(bx, by, color, "Change", tex);
            ix = bx - DrawNormalText("Change", OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_l_tex, ix - bw, by, bw, bh);
            MBNewTempBlit(button_r_tex, ix, by, bw, bh);
        }
        if (menu->flags & 2) {
            label = (menu->flags & 0x102) == 0x102 ? "Accept" : "Select";
            bx += step;
            DrawButtonText(bx, by, color, label, tex);
            ix = bx - DrawNormalText(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_x_tex, ix, by, bw, bh);
        }
        if (menu->flags & 8) {
            label = "Center";
            bx += step;
            DrawButtonText(bx, by, color, label, tex);
            ix = bx - DrawNormalText(label, OPTMENU_FONT, msg_scale) / 2 - bw - 4;
            MBNewTempBlit(button_o_tex, ix, by, bw, bh);
        }
    }
}
#pragma opt_propagation reset
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80073718.c ===== */
#pragma push
/* same as remove_optmenu */
inline void fn_80073718_reset(OPTMENU *arg0) {
    AtreeDelete(&arg0->anim);
    if (arg0->icon_node != NULL) {
        arg0->icon_node = MBRemoveNode(arg0->icon_node, 1);
    }
    if (arg0->title_blit != NULL) {
        arg0->title_blit = MBRemoveBlit(arg0->title_blit);
    }
    if (arg0->burn_blit != NULL) {
        arg0->burn_blit = MBRemoveBlit(arg0->burn_blit);
    }
    arg0->active = 0;
    arg0->finish_timer = 0;
}

#pragma exceptions on
#pragma optimize_for_size on
void end_optmenu(s32 arg0, s32 arg1) {
    OPTMENU *obj;
    s32 release = 1;
    OPTMENU *top;
    s32 i;
    void *ret;

    if (options_level < 0 || optionsStack[options_level] == NULL) {
        FatalError("end_optmenu called with bad options_level", 0x800000);
    }
    if (arg1 < 0) {
        for (i = 0; i < options_level; i++) {
            if (optionsStack[i] != NULL) {
                fn_80073718_reset(optionsStack[i]);
            }
        }
        optionsStack[0] = optionsStack[options_level];
        options_level = 0;
    }
    obj = optionsStack[options_level];
    AtreeDelete(&obj->anim);
    if (obj->icon_node != NULL) {
        obj->icon_node = MBRemoveNode(obj->icon_node, 1);
    }
    if (obj->burn_blit != NULL) {
        obj->burn_blit = MBRemoveBlit(obj->burn_blit);
    }
    if (arg1 <= 0 && (obj->flags & 0x20)) {
        obj->finish_timer = 1;
    } else {
        fn_80073718_reset(obj);
    }
    if (arg0 < 0) {
        options_level--;
        top = optionsStack[options_level];
        if (options_level >= 0) {
            options_state = top->state;
        } else {
            options_state = 1;
        }
        if (arg1 <= 0 && obj->title_blit != NULL &&
            (arg1 < 0 || options_level < 0 || top->blit_name == 0)) {
            ret = StartFireScroll(obj->blit_name, -1, obj->bx, obj->by, obj->bw, obj->bh, 0, 0.0f);
            MBBlitOrder(ret, obj->title_blit);
            release = 0;
        }
    }
    if (release && obj->title_blit != NULL) {
        obj->title_blit = MBRemoveBlit(obj->title_blit);
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80073998.c ===== */
#pragma push


static inline s32 fn_80073998_clear(void) {
    s32 i;
    if (options_state == 1) {
        options_state = 0;
        for (i = 0; i < 4; i++) {
            optionsStack[i] = NULL;
        }
    }
    return 0;
}

#pragma optimize_for_size on
s32 finish_optmenu(OPTMENU *obj, s32 force) {
    if (obj->active == 0 || obj->finish_timer == 0) {
        return fn_80073998_clear();
    }
    obj->finish_timer += vb_elapsed_menu;
    if (obj->finish_timer > OPTMENU_FINISH_FRAMES || force != 0) {
        AtreeDelete(&obj->anim);
        if (obj->icon_node != NULL) {
            obj->icon_node = MBRemoveNode(obj->icon_node, 1);
        }
        if (obj->title_blit != NULL) {
            obj->title_blit = MBRemoveBlit(obj->title_blit);
        }
        if (obj->burn_blit != NULL) {
            obj->burn_blit = MBRemoveBlit(obj->burn_blit);
        }
        obj->active = 0;
        obj->finish_timer = 0;
        {
            s32 ret = fn_80073998_clear();
            return ret;
        }
    }
    show_optmenu(obj);
    return 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80073AD8.c ===== */
#pragma push
void remove_optmenu(OPTMENU *arg0) {
    AtreeDelete(&arg0->anim);
    if (arg0->icon_node != NULL) {
        arg0->icon_node = MBRemoveNode(arg0->icon_node, 1);
    }
    if (arg0->title_blit != NULL) {
        arg0->title_blit = MBRemoveBlit(arg0->title_blit);
    }
    if (arg0->burn_blit != NULL) {
        arg0->burn_blit = MBRemoveBlit(arg0->burn_blit);
    }
    arg0->active = 0;
    arg0->finish_timer = 0;
}
#pragma pop

/* ===== auto/text_80073B54.c ===== */
#pragma push
#pragma exceptions on

void end_all_optmenus(void) {
    while (options_level >= 0) {
        end_optmenu(-1, 1);
    }
}
#pragma pop

/* ===== auto/text_80073B8C.c ===== */
#pragma push
#pragma exceptions on

#pragma optimize_for_size on
void start_optmenu(OPTMENU *arg0, s32 arg1) {
    ClearAllPlayerControls(2);
    if (arg0 != NULL) {
        if (options_level >= 0) {
            end_optmenu(1, 0);
        }
        options_level++;
    } else {
        end_optmenu(-1, 0);
        if (options_level >= 0) {
            arg0 = optionsStack[options_level];
        } else {
            return;
        }
    }
    if (options_level >= 4) {
        FatalError("OPTONS_MAXLEVEL EXCEEDED MAX", 0x800000);
    }
    optionsStack[options_level] = arg0;
    options_state = arg0->state;
    start_optmenu_nostack(arg0, arg1);
    arg0->active = options_level + 1;
}
#pragma pop

/* ===== auto/text_80073C78.c ===== */
#pragma push
#pragma exceptions on

static inline s32 fn_80073C78_lineHeight(OPTMENU *obj) {
    return FontHeight(OPTMENU_FONT, obj->scale);
}

#pragma optimize_for_size on
void start_optmenu_nostack(OPTMENU *obj, s32 id) {
    s32 total = 0;
    s32 i;
    s32 h;
    s32 w;
    s32 max;
    s32 n;

    if (id >= -1) {
        obj->player = id;
    }
    obj->font = (obj->flags & 0x80) ? MBOX_FindTexture("FONT32GAR0", 0) : 0;
    if (obj->num_items == 0) {
        for (n = 0; obj->items[n].text != 0; n++) {
        }
        obj->num_items = n;
    }
    if (obj->icon != 0) {
        obj->icon_node = MBNewNode(0, 0, 0);
        MBTreeSetFlags(obj->icon_node, 8, 0);
        obj->anim = AtreeInit(AtreeMatch(sPowerupsBuf, "ICON_ARROW", 0), &obj->anim, 0, 0);
        if (obj->anim != NULL && *obj->anim != 0) {
            MBNodeSetParent(*obj->anim, obj->icon_node);
        }
    } else {
        obj->icon_node = NULL;
    }
    if (obj->icon_node != NULL) {
        obj->icon_node->scale[0] = 1.0f;
        obj->icon_node->scale[1] = 1.0f;
        obj->icon_node->scale[2] = 1.0f;
    }
    obj->icon_y = 0;
    obj->icon_t = OPTMENU_ICON_TIME;
    obj->active = -1;
    obj->finish_timer = 0;
    obj->time = 0;
    if (obj->h <= 0) {
        h = fn_80073C78_lineHeight(obj);
        for (i = 0; i < obj->num_items; i++) {
            total += obj->items[i].dy + h;
        }
        obj->h = total;
    }
    if (obj->w <= 0) {
        max = 0;
        MBSetFont(OPTMENU_FONT);
        MBSetFontScale(obj->scale, obj->scale);
        for (i = 0; i < obj->num_items; i++) {
            w = MBFontStringWidth(obj->items[i].text);
            if (w > max) {
                max = w;
            }
        }
        MBSetFontScale(1.0f, 1.0f);
        obj->w = max;
    }
    if (obj->y == -1) {
        obj->y = 0xC0 - obj->h / 2;
    } else if (obj->y < 0) {
        obj->y = -(obj->y + obj->h / 2);
    }
    if (obj->blit_name != 0) {
        if (obj->bw < 0) {
            obj->bw = obj->w + OPTMENU_MARGIN_X * 2;
        }
        if (obj->bh < 0) {
            obj->bh = obj->h + OPTMENU_MARGIN_Y * 2;
        }
        if (obj->bx < 0) {
            obj->bx = 0x100 - obj->bw / 2;
        }
        if (obj->by < 0) {
            obj->by = 0xC0 - obj->bh / 2;
        }
        obj->title_blit = mbNewBlitSized(obj->blit_name, obj->bx, obj->by, obj->bw, obj->bh);
        mbBlitCvtCoord(obj->title_blit, OPTMENU_SCROLLZ);
    } else {
        obj->title_blit = 0;
    }
    if (obj->burn_name != 0) {
        obj->burn_blit = mbNewBlitSized(obj->burn_name, obj->ux, obj->uy, obj->uw, obj->uh);
        obj->burn_frames = MBBlitGetTex(obj->burn_blit);
        mbBlitCvtCoord(obj->title_blit, OPTMENU_SCROLLZ - 1.0);
    } else {
        obj->burn_blit = 0;
    }
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80073FE4.c ===== */
#pragma push
#pragma exceptions on
#pragma optimize_for_size on
void next_rune_hint(s32 arg0)
{
  s32 ret = 0;
  s32 i;
  s32 k;
  s32 id;
  s32 mask;
  PLAYERREC *base;
  PLAYERREC *p;
  if (arg0 == 0)
  {
    k = -1;
    rune_hint_index = k;
    rune_hint_num = 0;
    return;
  }
  k = rune_hint_index + 1;
  for (;;)
  {
    if (k >= 13)
    {
      k %= 13;
      rune_hint_num = 1;
    }
    for (i = k; i < 13; i++)
    {
      id = rune_idx_table[i] - 1;
      if ((rune_hint_num != 0) || (PlayerHasShard(-1, id) == 0))
      {
        break;
      }
    }

    if (i == 13)
    {
      if (rune_hint_num > 1)
      {
        rune_hint_num = 1;
        rune_hint_index = 0;
        break;
      }
      rune_hint_num++;
      k = 1;
    }
    else
    {
      rune_hint_index = i;
      break;
    }
  }

  id = rune_idx_table[rune_hint_index];
  base = gPlayers;
  mask = (unsigned long long) (1 << (--id));
  for (i = 0; i < 4; i++)
  {
    p = &base[i];
    if ((ret == 0) && (p->save[p->character].rune[0] & mask))
    {
      ret = 1;
    }
    if (p->save[p->character].rune[1] & mask)
    {
      ret = 2;
    }
  }

  rune_hint_pass = ret + 1;
}
#pragma pop

/* ===== auto/text_80074164.c ===== */
#pragma push
#pragma optimize_for_size on
void next_legend_hint(s32 arg0) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg0 == 0) {
        legend_hint_index = 0;
        legend_hint_num = 0;
        return;
    }
    next = legend_hint_index + 1;
retry:
    if (next >= 10) {
        next %= 10;
        legend_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 10; i++) {
        id = crystal_order[i];
        if (WorldOpen(id) != 0 && (legend_hint_num != 0 || towerGetRuneNearStat(-1, id) == 0)) {
            break;
        }
    }
    if (i == 10) {
        if (legend_hint_num > 1) {
            legend_hint_num = 1;
            legend_hint_index = 1;
        } else {
            legend_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        legend_hint_index = i;
    }
    for (j = 0; j < 4; j++) {
        PLAYERREC *p = &gPlayers[j];
        s32 mask = (long long)(1 << (id = crystal_order[legend_hint_index]));
        if (result == 0 && (p->save[p->character].legend[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].legend[1] & mask) {
            result = 2;
        }
    }
    legend_hint_pass = result + 1;
}
#pragma pop

/* ===== auto/text_800742F4.c ===== */
#pragma push
#pragma optimize_for_size on
void next_boss_hint(s32 arg0) {
    s32 result = 0;
    s32 i;
    s32 id;
    s32 next;
    s32 j;

    if (arg0 == 0) {
        boss_hint_index = 0;
        boss_hint_num = 0;
        return;
    }
    next = boss_hint_index + 1;
retry:
    if (next >= 11) {
        next %= 11;
        boss_hint_num = 1;
    }
    if (next == 0) {
        next = 1;
    }
    for (i = next; i < 11; i++) {
        id = crystal_order[i];
        if (WorldOpen(id) != 0 && (boss_hint_num != 0 || PlayerHasRune(-1, id) == 0)) {
            break;
        }
    }
    if (i == 11) {
        if (boss_hint_num > 1) {
            boss_hint_num = 1;
            boss_hint_index = 1;
        } else {
            boss_hint_num++;
            next = 1;
            goto retry;
        }
    } else {
        boss_hint_index = i;
    }
    for (j = 0; j < 4; j++) {
        PLAYERREC *p = &gPlayers[j];
        s32 mask = (long long)(1 << (id = crystal_order[boss_hint_index]));
        if (result == 0 && (p->save[p->character].boss[0] & mask)) {
            result = 1;
        }
        if (p->save[p->character].boss[1] & mask) {
            result = 2;
        }
    }
    boss_hint_pass = result + 1;
}
#pragma optimize_for_size reset
#pragma pop

/* ===== auto/text_80074484.c ===== */
#pragma push
#pragma exceptions on

void next_general_hint(s32 arg0) {
    s32 count;

    if (arg0 == 0) {
        general_hint_index = -1;
        general_hint_num = -1;
        return;
    }
    for (;;) {
        if (general_hint_index < 0) {
            general_hint_index = 3;
        }
        while (general_hint_index > 0 && !towerAllPlayersMetLevelReq(general_hint_index - 1)) {
            general_hint_num = -1;
            general_hint_index--;
        }
        count = GetScrollListMsg(1, 3, general_hint_index, general_hint_num++);
        if (general_hint_num < count) {
            return;
        }
        general_hint_num = -1;
        general_hint_index--;
    }
}
#pragma pop

/* ===== auto/text_80074548.c ===== */
#pragma push
void OptionsSetup(void) {
    AudioSetVolMusic(OPTG.music_vol);
    AudioSetVolSfx(OPTG.sfx_vol);
    AudioSetEnabled(OPTG.sound_mode);
    pbScreenSetAdjust(OPTG.screen_dx, OPTG.screen_dy);
}
#pragma pop
