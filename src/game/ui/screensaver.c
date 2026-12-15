/* game/ui/screensaver.c: 0x8006b540-0x8006dc2c, merged from 19 single-function units.
 *
 * MESSAGE.OBJ of the shell3D build: the modal message boxes, the idle-timer
 * screen saver (four weapons bouncing around), the between-level inventory panel
 * and the green-circle screen wipe ("FireScroll"). */
#include "types.h"
#include "game/gamemode.h"
#include "game/player.h"
#include "game/atree.h"
#include "game/controls.h"

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

/* Scene-node record (MBTreeNode): only the fields this file reads. */
typedef struct MBNodeView {
    /* 0x00 */ u8 _pad00[0x30];
    /* 0x30 */ f32 mat_pos[3];
    /* 0x3C */ u8 pad3C[0x16];
    /* 0x52 */ s8 type;
    /* 0x53 */ u8 pad53[0x29];
    /* 0x7C */ struct MBNodeView *next;
} MBNodeView;

/* One bouncing weapon of the screen saver; 4 of them in sWeapons[]. */
typedef struct SaverWeapon {
    /* 0x00 */ Vec3f pos;
    /* 0x0C */ f32 pos_w;
    /* 0x10 */ Vec3f vel;
    /* 0x1C */ f32 dir_w;
    /* 0x20 */ f32 angle;
    /* 0x24 */ s32 onscreen;
    /* 0x28 */ s32 timer;
    /* 0x2C */ s32 period;
    /* 0x30 */ s32 endtime;
    /* 0x34 */ f32 speed;
    /* 0x38 */ f32 dpitch;
    /* 0x3C */ MBNodeView *node;
    /* 0x40 */ atree anim;
} SaverWeapon;                       /* size 0x88 */

/* One image of the inventory panel (and the fixed stat-text slots). */
typedef struct PanelPiece {
    /* 0x00 */ char *name;
    /* 0x04 */ s32 x;
    /* 0x08 */ s32 y;
    /* 0x0C */ s32 maxdigits;
    /* 0x10 */ f32 scale;
    /* 0x14 */ s32 x2;
    /* 0x18 */ s32 y2;
    /* 0x1C */ s32 w;
    /* 0x20 */ s32 h;
} PanelPiece;                        /* size 0x24 */

typedef struct NamePair {
    char *a;
    char *b;
} NamePair;

typedef struct TexInfo {
    u16 pad0[5];
    u16 w;
    u16 h;
} TexInfo;


/* ---- other TUs ---- */
void sysResetService(void);
void sndTestStopAll(void);
void vibrators_off(void);
void msgUpdate();
void MBHideMarkedMessages(void);
void MBLockMessages(int depth);
void MBUnlockMessages(int depth);
void MBEndFrame(void);
int strcmp(const char *a, const char *b);
char *strcpy(char *dst, const char *src);
int sprintf(char *buf, const char *fmt, ...);

void *MBNewBlit(char *name, s32 x, s32 y);
void *MBNewTempQuad(void);
void *MBNewTempBlit(s32 tex, s32 x, s32 y, s32 w, s32 h);
void *MBCreateBlit(void *owner, s32 tex, s32 x, s32 y, s32 w, s32 h);
void *MBRemoveBlit(void *blit);
void mbBlitProject(void *blit, s32 w, s32 h);
void mbBlitCalcWidth(void *blit, s32 x, s32 y, f32 depth);
void mbBlitCvtCoord(void *blit, f32 depth);
void mbBlitUpdateEntry(void *blit, s32 keepMask, s32 setBits);
void mbInitBlitEntry(void *blit, s32 frame, s32 arg);
void mbBlitInit3414(void *blit, s32 arg);
void MBBlitOrder(void *blit, void *other);
void MBBlitSetColor(void *blit, u32 color);
void MBBlitSetAlpha(void *blit, u32 alpha);
s32 MBOX_FindTexture(char *name, s32 *out);
s32 MBOX_FindTexture_Err(char *name, s32 *out, s32 err);
TexInfo *MBRomTexPtr(s32 texidx);

int FixMLineText(char *src, char *dst, void *lines);
int DrawNormalText(char *text, int font, f32 scale);
int FontHeight(int font, f32 scale);
int TextMLines(char *text);
void DrawTextSub(s32 x, s32 y, s32 font, f32 scale, s32 color, f32 shScale, char *text);
void DrawGlowText(f32 scale, s32 x, s32 y, char *str);
void *DrawTextKeepScale(f32 scale, s32 x, s32 y, u32 font, u32 color, char *str);
s32 MBFontMsgSetAlpha(void *msg, u32 alpha);
s32 ScrollTextNum(s32, s32);
s32 ScrollTextHeight(f32 scale, s32 list, s32 msg, s32 idx, s32 spacing);
s32 ScrollTextWidth(f32 scale, s32 list, s32 msg, s32 idx);
void DrawScrollText(s32, s32, s32, s32, s32, s32, s32, s32);

MBNodeView *MBNewNode(MBNodeView *parent, void *name, s32 arg);
MBNodeView *MBRemoveNode(MBNodeView *node, s32 freeChildren);
void MBTreeClearFlags(MBNodeView *node, s32 mask, s32 val);
void MBTreeSetFlags(MBNodeView *node, s32 mask, s32 val);
void MBNodeOrder(MBNodeView *node, MBNodeView *sibling);
void MBNodeSetParent(void *node, MBNodeView *parent);
s32 MBWorldSphereClip(f32 *sphere, f32 radius);

void *AtreeMatch(void *, char *, s32);
anode *AtreeInit(void *, atree *, s32, u32);
void AtreeDelete(void *);
void AnimateATree(void *, s32, s32);

f32 Random(f32 range);
s32 RandInt(s32 range);
void NormalVector(Vec3f *v);
void CreateDirMatrix(f32 (*mtx)[4], Vec3f *dir, s32 up);
void PitchMat3(f32 (*mtx)[4], f32 angle);
void MulMat3(f32 (*mtx)[4], void *src, MBNodeView *out);
void MulVec4Mat4(Vec3f *v, f32 *out, void *mtx);

void ClearAllPlayerControls(s32);
void EnablePlayerControls(void);
void WritePlayerInfo(s32);
void PlayerControls(void);
void ClockOncePerFrame(void);
void serve_busy(s32);
s32 sndFxQueUpdate(void);
void AudioSysSync(s32);
void AudioMusicVolUpdate(void);
void AudioKillBySound(s32);
void AudioSelectReset(void);
void AudioStreamStop(void);
void AudioSelect(s32);
void ShopMusicStart(void);
void LoadVU1GameLogic(void);
void DoTexMods();
void AudioMenuBurn(void);
s32 CheckSoftReset(void);
s32 LoadGauntWorldDone(s32, s32);
s32 towerGetRuneNearStat(s32, s32);
s32 PlayerHasRune(s32, s32);

extern void *gWinGlobals;
extern int gGameBusy;
extern int tempBlitHold;
extern struct MBFont *mbfonts[35];
extern char mbox_model_names[];
extern s32 gWhiteTex;
extern s32 button_tri_tex;
extern s32 button_x_tex;
extern s32 pad_lost_mask;
extern s32 gDrawTextY;
extern int gGameMode;
extern u32 gClockStepTicks;
extern u64 gControllerButtons;
extern void *sPowerupsBuf;
extern s32 options_state;
extern MBNodeView *gMBTreeRoot;
extern MBNodeView *gMBPsysRoot;
extern u8 *gMBCurWindow;
extern s32 tower_boss_req[];
extern u32 pad_edges[];
extern u32 pad_levels[];
extern Player gPlayers[4];
extern char gTextWorkBuf[];
extern char gTextFormatBuf[];
extern void *gDiag_DE8;


void ScreenSaver(void);
static void ScreenSaverStart(void);
static void ScreenSaverEnd(void);
static void ScreenSaverUpdateWeap(s32 idx);
static void ScreenSaverStartWeap(s32 idx);
static void *disp_piece(PanelPiece *piece, s32 xoff, char *suffix);
s32 draw_inventory_panel(s32 chan);
static void animate_panel_piece(PanelPiece *piece, void *blit, s32 xoff, s32 state, f32 t);
void print_n_of_m(s32 idx, s32 val, s32 max, s32 xoff, u32 alpha);
void *StartFireScroll(char *text, s32 index, s32 x, s32 y, s32 w, s32 h, s32 mode, f32 depth);
s32 ServeFireScroll(void);
s32 ticks_for_firescroll(void);

/* ---- .sdata ---- */
f32 gDoneMsgScale = 0.5f;                       /* prompt font scale */
char *donemsg = "Press     Button when done.";
char *gCtrlMsgScrollImg = "Scroll_A";                /* message-box texture */
void *gFireScrollMaskBlits[2] = { 0, 0 };
void *gFireScrollCircleBlits[2] = { 0, 0 };    /* first handle is the active flag */
s32 gFireScrollVariant = -1;
s32 gNofMFont = 6;
s32 gPanelTimerStep = 1;
s32 gPanelPieceRadius = 60;
f32 ssave_max_z = 40.0f;
f32 ssave_min_z = 5.0f;
f32 ssave_dpitch = 6.2831855f;
f32 ssave_speed = 10.0f;
f32 ssave_rand = 0.1f;
f32 ssave_delay = 3.0f;
f32 ssave_endtime = 10.0f;
char *gScrollMsgScrollImg = "Scroll_A";
char *gMemCardMsgScrollImg = "Scroll_A";

/* ---- .sbss ---- */
MBNodeView *gScreenSaverNode;   /* backdrop node */
s32 gSaverOptionsState;       /* saved options state */
u8 gMsgBoxShown;
u8 gDiskErrorShown;
f32 gMemCardMsgScale;       /* memcard message font scale */
s32 gMemCardMsgFont;       /* memcard message font */
f32 gScrollMsgScale;       /* message font scale */
s32 gScrollMsgFont;       /* message font */
u32 gScreenSaverIdleTicks;       /* idle timer */
s32 gInventoryPanelsShown;       /* inventory panels built */
s32 gFireScrollTicks;
s32 gFireScrollMaskFrame;
s32 gFireScrollCircleFrame;
void *gFireScrollImageBlit;
int gModalRenderDepth;
s32 gSoftResetPending;       /* referenced only outside this file (gamemain/attract) */
s32 lbl_80344A28;       /* referenced only outside this file (camera/items/tower/player/shop) */

/* ---- .bss ---- */
static s32 sState[4];
static s32 sTimer[4];
static SaverWeapon sWeapons[4];
static u32 sPrevInput[4];
static void *sRuneBlits[4][9];
static void *sStatBlits[4][12];
static void *sTexBlits[4][4];
static void *sPieceBlits[4][12];

/* ---- .data ---- */
static f32 sCosTable[60] = {
    1.0f, 0.9945f, 0.9781f, 0.9511f, 0.9135f, 0.866f,
    0.809f, 0.7431f, 0.6691f, 0.5878f, 0.5f, 0.4067f,
    0.309f, 0.2079f, 0.1045f, -0.0f, -0.1045f, -0.2079f,
    -0.309f, -0.4067f, -0.5f, -0.5878f, -0.6691f, -0.7431f,
    -0.809f, -0.866f, -0.9135f, -0.9511f, -0.9781f, -0.9945f,
    -1.0f, -0.9945f, -0.9781f, -0.9511f, -0.9135f, -0.866f,
    -0.809f, -0.7431f, -0.6691f, -0.5878f, -0.5f, -0.4067f,
    -0.309f, -0.2079f, -0.1045f, 0.0f, 0.1045f, 0.2079f,
    0.309f, 0.4067f, 0.5f, 0.5878f, 0.6691f, 0.7431f,
    0.809f, 0.866f, 0.9135f, 0.9511f, 0.9781f, 0.9945f,
};
static f32 sSinTable[60] = {
    0.0f, 0.1045f, 0.2079f, 0.309f, 0.4067f, 0.5f,
    0.5878f, 0.6691f, 0.7431f, 0.809f, 0.866f, 0.9135f,
    0.9511f, 0.9781f, 0.9945f, 1.0f, 0.9945f, 0.9781f,
    0.9511f, 0.9135f, 0.866f, 0.809f, 0.7431f, 0.6691f,
    0.5878f, 0.5f, 0.4067f, 0.309f, 0.2079f, 0.1045f,
    -0.0f, -0.1045f, -0.2079f, -0.309f, -0.4067f, -0.5f,
    -0.5878f, -0.6691f, -0.7431f, -0.809f, -0.866f, -0.9135f,
    -0.9511f, -0.9781f, -0.9945f, -1.0f, -0.9945f, -0.9781f,
    -0.9511f, -0.9135f, -0.866f, -0.809f, -0.7431f, -0.6691f,
    -0.5878f, -0.5f, -0.4067f, -0.309f, -0.2079f, -0.1045f,
};
static NamePair sFireScrollNames[4] = {
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
};
static char *sPlayerColors[4] = { "yel", "blu", "red", "gre" };
static PanelPiece sStatPieces[12] = {
    { "window_empty", 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "fangs", 56, 116, 1, 0.5f, 30, 2, 0, 0 },
    { "feather", 56, 140, 1, 0.5f, 30, 2, 0, 0 },
    { "claw", 56, 164, 1, 0.5f, 30, 2, 0, 0 },
    { "orange_crystle", 6, 200, 2, 0.35f, 28, 2, 0, 0 },
    { "red_crystle", 6, 216, 2, 0.35f, 28, 2, 0, 0 },
    { "purple_crystle", 6, 232, 2, 0.35f, 28, 2, 0, 0 },
    { "cyan_crystle", 6, 248, 2, 0.35f, 28, 2, 0, 0 },
    { "green_crystle", 64, 200, 2, 0.35f, 28, 2, 0, 0 },
    { "yellow_crystle", 64, 216, 2, 0.35f, 28, 2, 0, 0 },
    { "white_crystle", 64, 232, 2, 0.35f, 28, 2, 0, 0 },
    { "black_crystle", 64, 248, 2, 0.35f, 28, 2, 0, 0 },
};
static PanelPiece sRunePieces[9] = {
    { NULL, 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "litch_piece", 0, 86, 0, 0.0f, 0, 0, 0, 0 },
    { "dragon_piece", 0, 124, 0, 0.0f, 0, 0, 0, 0 },
    { "chimera_piece", 0, 167, 0, 0.0f, 0, 0, 0, 0 },
    { "plague_piece", 22, 131, 0, 0.0f, 0, 0, 0, 0 },
    { "dryder_piece", 0, 106, 0, 0.0f, 0, 0, 0, 0 },
    { "genie_piece", 25, 72, 0, 0.0f, 0, 0, 0, 0 },
    { "yetti_piece", 0, 148, 0, 0.0f, 0, 0, 0, 0 },
    { "wraith_piece", 0, 63, 0, 0.0f, 0, 0, 0, 0 },
};
static PanelPiece sFramePieces[4] = {
    { "s1_plyr", 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "s2_plyr", 0, 256, 0, 0.0f, 0, 0, 0, 0 },
    { "S1_border", 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "S2_border", 0, 256, 0, 0.0f, 0, 0, 0, 0 },
};
static PanelPiece sItemPieces[12] = {
    { NULL, 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "scimitar", 96, 32, 0, 0.0f, 0, 0, 0, 0 },
    { "ice_ax", 76, 32, 0, 0.0f, 0, 0, 0, 0 },
    { "lamp", 94, 58, 0, 0.0f, 0, 0, 0, 0 },
    { "billows", 77, 56, 0, 0.0f, 0, 0, 0, 0 },
    { "soul_savior", 98, 82, 0, 0.0f, 0, 0, 0, 0 },
    { NULL, 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "book", 54, 32, 0, 0.0f, 0, 0, 0, 0 },
    { NULL, 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "fire_scroll", 56, 80, 0, 0.0f, 0, 0, 0, 0 },
    { "lantern", 77, 81, 0, 0.0f, 0, 0, 0, 0 },
    { "javilin", 54, 56, 0, 0.0f, 0, 0, 0, 0 },
};
static char *sSaverNames[4] = { "SAVER_AXE", "SAVER_HAM", "SAVER_SWD", "SAVER_WND" };
/* 0x60 zero bytes of .rodata between the saver weapon names and the function strings
 * (unreferenced; the original const object is unknown). */
static const char sUnknownZeros[0x60] = { 0 };
static Vec3f sStartPos[4] = {
    { 20.0f, 0.0f, 1.0f },
    { -20.0f, 0.0f, 1.0f },
    { 0.0f, 20.0f, 1.0f },
    { 0.0f, -20.0f, 1.0f },
};
static Vec3f sStartVel[4] = {
    { -1.0f, 0.0f, 1.0f },
    { 1.0f, 0.0f, 1.0f },
    { 0.0f, -1.0f, 1.0f },
    { 0.0f, 1.0f, 1.0f },
};

/* ===== 0x8006D7EC ===== */
static inline void DrawPrompt(void *win) {
    s32 y = gDrawTextY;

    mbBlitInit3414(win, 0);
    mbBlitCalcWidth(win, 0xBE, y + 8, -1.0f);
    DrawGlowText(gDoneMsgScale, -0x100, y + 8, donemsg);
}

#pragma optimize_for_size on
s32 ControllerMessageBox(s32 mask, s32 arg1, s32 page, s32 arg3) {
    s32 saved;
    s32 end;
    s32 i;
    s32 minW;
    void *win;
    void *win2;
    s32 w;
    s32 y;
    s32 h;
    s32 x;
    s32 ty;
    s32 color;
    s32 skip;
    s32 timer;
    u32 flags;

    saved = gGameBusy;
    if (page < 0) {
        timer = 0;
        end = ScrollTextNum(0, arg1) - 1;
    } else {
        timer = page;
        end = page;
    }
    EnablePlayerControls();
    for (i = 0; i < 4; i++) {
        WritePlayerInfo(i);
    }
    gGameBusy = 1;
    msgUpdate(gModalRenderDepth++);
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    tempBlitHold = 1;
    minW = DrawNormalText(donemsg, 6, gDoneMsgScale) + 0x20;
    win = MBNewBlit(gCtrlMsgScrollImg, 0, 0);
    win2 = MBCreateBlit(0, button_tri_tex, 0xBE, 8, 0x14, 0x14);
    for (page = timer; page <= end; page++) {
        w = ScrollTextWidth(1.0f, 0, arg1, page) + 0x60;
        h = ScrollTextHeight(1.0f, 0, arg1, page, 4) + 0x60;
        w = w < minW ? minW : w > 0x200 ? 0x200 : w;
        x = 0x100 - w / 2;
        y = 0xA0 - h / 2;
        ty = y + 0x20;
        color = 0x160C03;
        timer = 0xF;
        mbBlitProject(win, w, h);
        mbBlitCalcWidth(win, x, y, -1.0f);
        for (;;) {
            serve_busy(-5);
            skip = sndFxQueUpdate() ? 0 : 1;
            AudioSysSync(1);
            if (arg3 < 0) {
                skip = 1;
            }
            ClockOncePerFrame();
            sndFxQueUpdate();
            PlayerControls();
            if (pad_lost_mask != 0) {
                ticks_for_firescroll();
            }
            ScreenSaver();
            AudioMusicVolUpdate();
            DrawScrollText(0, -0x100, ty, 4, -1, color, arg1, page);
            DrawPrompt(win2);
            MBEndFrame();
            if (timer <= 0) {
                s32 n;

                flags = 0;
                n = 0;
                for (i = 0; i < 4; i++) {
                    if ((mask & (1 << i)) && gPlayers[i].state != 0) {
                        n++;
                        flags |= PlayerControl[i].edges;
                    }
                }
                if ((flags & 0x08000000) || n == 0) {
                    if (arg3 >= 0 && skip == 0) {
                        AudioKillBySound(arg3);
                    }
                    break;
                }
            } else if (timer > 0) {
                timer -= gClockStepTicks;
            }
            if (CheckSoftReset() == 0) {
                if (gModalRenderDepth) {
                    continue;
                } else {
                    continue;
                }
            }
            break;
        }
        if ((gControllerButtons & 8) == 0) {
            ClearAllPlayerControls(2);
        }
    }
    MBRemoveBlit(win2);
    MBBlitOrder(StartFireScroll(gCtrlMsgScrollImg, -1, x, y, w, h, 0, 0.0f), win);
    for (;;) {
        serve_busy(-1);
        ClockOncePerFrame();
        sndFxQueUpdate();
        DrawScrollText(0, -0x100, ty, 4, -1, color, arg1, page - 1);
        if (ServeFireScroll() == 0) {
            break;
        }
        MBEndFrame();
    }
    MBRemoveBlit(win);
    MBUnlockMessages(gModalRenderDepth - 1);
    gModalRenderDepth--;
    tempBlitHold = 0;
    gGameBusy = saved;
    for (i = 0; i < 4; i++) {
        gPlayers[i].hud_flags2 = 0;
    }
    ClearAllPlayerControls(4);
    LoadVU1GameLogic();
    return 0;
}

/* ===== 0x8006D7BC ===== */
#pragma dont_inline on
s32 ticks_for_firescroll(void) {
    return 0;
}
#pragma dont_inline reset

void FireScrollReset(void) {
    gFireScrollCircleBlits[0] = 0;
}

s32 FireScrollActive(void) {
    if (gFireScrollCircleBlits[0] != 0) {
        return 1;
    }
    return 0;
}

/* ===== 0x8006D4E8 ===== */
void *StartFireScroll(char *text, s32 index, s32 x, s32 y, s32 w, s32 h, s32 mode, f32 depth) {
    f32 depth2;
    f32 depth1;
    f32 depth0;
    s32 y2;
    s32 off;
    s32 h2;
    s32 w2;
    void *owner;
    s32 n;

    AudioMenuBurn();
    if (gFireScrollMaskBlits[0] != NULL) {
        if (mode == 1) {
            return gFireScrollMaskBlits[1];
        }
        return gFireScrollMaskBlits[0];
    }
    if (index < 0) {
        if (++gFireScrollVariant >= 4) {
            gFireScrollVariant = 0;
        }
        index = gFireScrollVariant;
    }
    if (depth < 1.0) {
        depth = 1.0f;
    }
    y2 = y;
    off = 0;
    depth0 = 0.1875 + (depth - 1.0);
    depth1 = 0.125 + (depth - 1.0);
    depth2 = 0.0625 + (depth - 1.0);
    if (y < 0) {
        off = y + 0x20;
        y2 = 0;
    }
    h2 = h + off;
    if (mode == 1) {
        w2 = w / 2;
    } else {
        w2 = w;
    }
    n = MBOX_FindTexture(sFireScrollNames[index].b, 0);
    gFireScrollMaskBlits[0] = MBCreateBlit(0, n + 1, x, y2, w2, h2);
    mbBlitCvtCoord(gFireScrollMaskBlits[0], depth0);
    mbBlitUpdateEntry(gFireScrollMaskBlits[0], -1, 0x10000);
    if (mode == 1) {
        gFireScrollMaskBlits[1] = MBCreateBlit(0, n + 1, x + w2, y2, w2, h2);
        mbBlitCvtCoord(gFireScrollMaskBlits[1], depth0);
        mbBlitUpdateEntry(gFireScrollMaskBlits[1], -1, 0x10020);
    }
    owner = gDiag_DE8;
    gFireScrollMaskFrame = n + 1;
    if (*text != 0) {
        gFireScrollImageBlit = MBCreateBlit(owner, MBOX_FindTexture(text, 0), x, y, w, h);
        mbBlitCvtCoord(gFireScrollImageBlit, depth2);
        mbBlitUpdateEntry(gFireScrollImageBlit, -1, 0x10000);
    }
    n = MBOX_FindTexture(sFireScrollNames[index].a, 0);
    gFireScrollCircleBlits[0] = MBCreateBlit(owner, n + 1, x, y2, w2, h2);
    mbBlitCvtCoord(gFireScrollCircleBlits[0], depth1);
    if (mode == 1) {
        gFireScrollCircleBlits[1] = MBCreateBlit(owner, n + 1, x + w2, y2, w2, h2);
        mbBlitCvtCoord(gFireScrollCircleBlits[1], depth1);
        mbBlitUpdateEntry(gFireScrollCircleBlits[1], -1, 0x20);
    }
    gFireScrollCircleFrame = n + 1;
    gFireScrollTicks = 0;
    if (mode == 1) {
        return gFireScrollMaskBlits[1];
    }
    return gFireScrollMaskBlits[0];
}

/* ===== 0x8006D458 ===== */
void EndFireScroll(void) {
    if (gFireScrollImageBlit != NULL) {
        gFireScrollImageBlit = MBRemoveBlit(gFireScrollImageBlit);
    }
    if (gFireScrollMaskBlits[0] != NULL) {
        gFireScrollMaskBlits[0] = MBRemoveBlit(gFireScrollMaskBlits[0]);
    }
    if (gFireScrollMaskBlits[1] != NULL) {
        gFireScrollMaskBlits[1] = MBRemoveBlit(gFireScrollMaskBlits[1]);
    }
    if (gFireScrollCircleBlits[0] != NULL) {
        gFireScrollCircleBlits[0] = MBRemoveBlit(gFireScrollCircleBlits[0]);
    }
    if (gFireScrollCircleBlits[1] != NULL) {
        gFireScrollCircleBlits[1] = MBRemoveBlit(gFireScrollCircleBlits[1]);
    }
}

/* ===== 0x8006D29C ===== */
s32 ServeFireScroll(void) {
    s32 frame;
    s32 n;
    char unused[8];

    if (gFireScrollCircleBlits[0] == NULL) {
        return 0;
    }
    if (gControllerButtons & 8) {
        if ((pad_edges[0] & 0x02000000) || (pad_levels[0] & 0x01000000)) {
            gFireScrollTicks += 2;
        }
    } else {
        gFireScrollTicks += gClockStepTicks;
    }
    frame = gFireScrollTicks >> 1;
    if (frame >= 21) {
        if (gFireScrollImageBlit != NULL) {
            gFireScrollImageBlit = MBRemoveBlit(gFireScrollImageBlit);
        }
        if (gFireScrollMaskBlits[0] != NULL) {
            gFireScrollMaskBlits[0] = MBRemoveBlit(gFireScrollMaskBlits[0]);
        }
        if (gFireScrollMaskBlits[1] != NULL) {
            gFireScrollMaskBlits[1] = MBRemoveBlit(gFireScrollMaskBlits[1]);
        }
        if (gFireScrollCircleBlits[0] != NULL) {
            gFireScrollCircleBlits[0] = MBRemoveBlit(gFireScrollCircleBlits[0]);
        }
        if (gFireScrollCircleBlits[1] != NULL) {
            gFireScrollCircleBlits[1] = MBRemoveBlit(gFireScrollCircleBlits[1]);
        }
        return 0;
    }
    n = gFireScrollCircleFrame + frame;
    mbInitBlitEntry(gFireScrollCircleBlits[0], n, 0);
    if (gFireScrollCircleBlits[1] != NULL) {
        mbInitBlitEntry(gFireScrollCircleBlits[1], n, 0);
    }
    n = gFireScrollMaskFrame + frame;
    mbInitBlitEntry(gFireScrollMaskBlits[0], n, 0);
    if (gFireScrollMaskBlits[1] != NULL) {
        mbInitBlitEntry(gFireScrollMaskBlits[1], n, 0);
    }
    if (!(gControllerButtons & 8)) {
        ClearAllPlayerControls(2);
    }
    return 1;
}

/* ===== 0x8006D18C ===== */
static inline void *draw_8006D18C(f32 scale, s32 x, s32 y, s32 font, u32 color, char *str) {
    return DrawTextKeepScale(scale, x, y, font, color, str);
}

void print_n_of_m(s32 idx, s32 val, s32 max, s32 xoff, u32 alpha) {
    char buf[0x48];
    s32 x2;
    s32 y;
    s32 x;
    s32 y2;
    s32 w;
    f32 scale;

    if (val < 0 || val > max) {
        val = max;
    }
    x = xoff + sStatPieces[idx].x;
    y = sStatPieces[idx].y;
    scale = sStatPieces[idx].scale;
    x2 = sStatPieces[idx].x2;
    y2 = sStatPieces[idx].y2;
    if (scale <= 0.0) {
        return;
    }
    sprintf(buf, "%d", val);
    w = DrawNormalText(buf, gNofMFont, scale);
    x += x2;
    y += y2;
    MBFontMsgSetAlpha(draw_8006D18C(scale, x - w, y, gNofMFont, 0xFFFFFF, buf), alpha);
    sprintf(buf, "/%d", max);
    MBFontMsgSetAlpha(draw_8006D18C(scale, x, y, gNofMFont, 0xFFFFFF, buf), alpha);
}

static void *disp_piece(PanelPiece *arg0, s32 arg1, char *arg2) {
    char buf[32];
    s32 tex;
    void *obj;
    TexInfo *info;

    if (arg0->name == NULL) {
        return 0;
    }
    if (arg2 != NULL) {
        sprintf(buf, "%s%s", arg0->name, arg2);
    } else {
        strcpy(buf, arg0->name);
    }
    tex = MBOX_FindTexture_Err(buf, 0, 1);
    obj = MBNewBlit(buf, 0, 0);
    info = MBRomTexPtr(tex);
    mbBlitCalcWidth(obj, arg0->x + arg1, arg0->y, 3.0f);
    if (info != NULL) {
        mbBlitProject(obj, info->w, info->h);
        arg0->w = info->w;
        arg0->h = info->h;
    }
    return obj;
}

/* ===== 0x8006CCB8 ===== */
static void animate_panel_piece(PanelPiece *arg0, void *arg1, s32 arg2, s32 arg3, f32 t) {
    f32 t2;
    f32 s;
    f32 d[2];
    s32 x;
    s32 y;
    s32 idx;

    if ((unsigned)arg1 != 0) {
        switch (arg3) {
        case 0:
            t2 = t * t;
            idx = (arg0->x + arg0->y + (s32)(60.0f * (3.0f * (t2 * t)))) % 60;
            s = 1.0f - t;
            mbBlitCalcWidth(arg1,
                        (s32)(s * ((f32)gPanelPieceRadius * sCosTable[idx]) + (f32)(arg0->x + arg2)),
                        (s32)(s * ((f32)gPanelPieceRadius * sSinTable[idx]) + (f32)arg0->y),
                        3.0f);
            s = 1.0f - t2;
            mbBlitProject(arg1, (s32)((f32)arg0->w * s + (f32)arg0->w),
                        (s32)((f32)arg0->h * s + (f32)arg0->h));
            MBBlitSetAlpha(arg1, (s32)(255.0f * s));
            break;
        case 1:
            mbBlitCalcWidth(arg1, arg0->x + arg2, arg0->y, 3.0f);
            mbBlitProject(arg1, arg0->w, arg0->h);
            break;
        case 2:
            x = arg0->x;
            if (x > 64) {
                d[0] = x - 64;
            } else {
                d[0] = -(64 - x);
            }
            y = arg0->y;
            if (180 < y) {
                d[1] = y - 180;
            } else {
                d[1] = -(180 - y);
            }
            mbBlitCalcWidth(arg1, (s32)(10.0f * (d[0] * t) + (f32)(x + arg2)),
                        (s32)(10.0f * (d[1] * t) + (f32)y), 3.0f);
            mbBlitProject(arg1, (s32)(5.0f * ((f32)arg0->w * t) + (f32)arg0->w),
                        (s32)(5.0f * ((f32)arg0->h * t) + (f32)arg0->h));
            MBBlitSetAlpha(arg1, (s32)(255.0f * t));
            break;
        }
    }
}

/* ===== 0x8006C644 ===== */
s32 draw_inventory_panel(s32 arg0) {
    Player *p = &gPlayers[arg0];
    s32 ret = 0;
    s32 xoff = arg0 << 7;
    s32 alpha = 0;
    s32 state = sState[arg0];
    f32 t;
    s32 i;
    u32 j;

    if (state == 0) {
        t = (f32)sTimer[arg0] / 120.0f;
    } else {
        t = (f32)sTimer[arg0] / 15.0f;
    }
    if (p->state == 0) {
        return 1;
    }
    if (sPieceBlits[arg0][0] == 0) {
        for (i = 0; i < 12; i++) {
            sPieceBlits[arg0][i] = disp_piece(&sStatPieces[i], xoff, NULL);
        }
        for (j = 0; j < 12; j++) {
            s32 has = towerGetRuneNearStat(arg0, j);
            sStatBlits[arg0][j] = disp_piece(&sItemPieces[j], xoff, has ? NULL : "_empty");
        }
        for (j = 0; j < 9; j++) {
            if (PlayerHasRune(arg0, j)) {
                sRuneBlits[arg0][j] = disp_piece(&sRunePieces[j], xoff, NULL);
            } else {
                sRuneBlits[arg0][j] = 0;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        animate_panel_piece(&sStatPieces[i], sPieceBlits[arg0][i], xoff, state, t);
    }
    for (j = 0; j < 12; j++) {
        animate_panel_piece(&sItemPieces[j], sStatBlits[arg0][j], xoff, state, t);
    }
    for (j = 0; j < 9; j++) {
        animate_panel_piece(&sRunePieces[j], sRuneBlits[arg0][j], xoff, state, t);
    }
    switch (state) {
    case 0:
        alpha = (s32)(255.0f * (1.0f - t));
        break;
    case 1:
        alpha = 0;
        break;
    case 2:
        alpha = (s32)(255.0f * t);
        break;
    }
    print_n_of_m(1, p->save.stuff[p->character].completion1[0], 0xC, xoff, alpha);
    print_n_of_m(2, p->save.stuff[p->character].completion1[1], 0x14, xoff, alpha);
    print_n_of_m(3, p->save.stuff[p->character].completion1[2], 0x1C, xoff, alpha);
    for (i = 0; i < 8; i++) {
        print_n_of_m(i + 4, p->save.stuff[p->character].completion2[i + 1], tower_boss_req[i + 1], xoff, alpha);
    }
    switch (sState[arg0]) {
    case 0:
        sTimer[arg0] += gPanelTimerStep * gClockStepTicks;
        if (sTimer[arg0] >= 120) {
            sState[arg0] = 1;
        }
        break;
    case 1:
        break;
    case 2:
        sTimer[arg0] += gPanelTimerStep * gClockStepTicks;
        if (sTimer[arg0] >= 15) {
            ret = 1;
        }
        break;
    }
    if (sState[arg0] != 2) {
        MBNewTempBlit(button_x_tex, xoff + 0x10, 0x118, 0x10, 0x10);
        DrawGlowText(0.5f, xoff + 0x28, 0x118, "Continue");
    }
    DrawTextKeepScale(0.45f, -(xoff + 0x40), 8, 6, 0, "Inv");
    return ret;
}

/* ===== 0x8006C5DC ===== */
void init_panel_blits(s32 arg0) {
    sState[arg0] = 0;
    sTimer[arg0] = 0;
    sTexBlits[arg0][0] = NULL;
    sPieceBlits[arg0][0] = NULL;
}

void init_inventory_panel(s32 arg0) {
    sState[arg0] = 2;
    sTimer[arg0] = 0;
}

/* ===== 0x8006C4D0 ===== */
/* Frees the handles of one channel's row. */
static inline void FreeRow(void **p, s32 count) {
    s32 i;

    for (i = 0; i < count; i++, p++) {
        if (*p != NULL) {
            MBRemoveBlit(*p);
        }
        *p = NULL;
    }
}

void end_inventory_panel(s32 chan) {
    FreeRow(sTexBlits[chan], 4);
    FreeRow(sPieceBlits[chan], 12);
    FreeRow(sStatBlits[chan], 12);
    FreeRow(sRuneBlits[chan], 9);
}

/* ===== 0x8006C3A0 ===== */
static inline BOOL IsBusy(void) {
    if (gFireScrollCircleBlits[0] != 0) {
        return TRUE;
    }
    return FALSE;
}

static inline void ResetPlayer(s32 i) {
    void *(*tex)[4] = sTexBlits;
    void *(*icon)[12] = sPieceBlits;

    sState[i] = 0;
    sTimer[i] = 0;
    tex[i][0] = NULL;
    icon[i][0] = NULL;
}

static void InitPlayer(s32 i) {
    s32 j;
    char name[2];

    ResetPlayer(i);
    if (sTexBlits[i][0] == NULL) {
        for (j = 0; j < 4; j++) {
            if (j == 2 || j == 3) {
                name[0] = 0;
            } else {
                name[0] = i + '1';
                name[1] = 0;
            }
            sTexBlits[i][j] = disp_piece(&sFramePieces[j], i * 0x80, name);
        }
    }
}

void draw_panels(void) {
    s32 i;

    if (!IsBusy()) {
        if (gInventoryPanelsShown == 0) {
            for (i = 0; i < 4; i++) {
                InitPlayer(i);
            }
        }
        for (i = 0; i < 4; i++) {
            draw_inventory_panel(i);
        }
        gInventoryPanelsShown = 1;
    }
}

/* ===== 0x8006C2C8 ===== */
static inline s32 allDone(void) {
    s32 i;
    s32 ok = 1;

    for (i = 0; i < 4; i++) {
        if (draw_inventory_panel(i) == 0) {
            ok = 0;
        }
    }
    return ok;
}

void draw_fullscreen_inventory(void) {
    s32 i;
    s32 done = 0;

    for (i = 0; i < 4; i++) {
        sState[i] = 2;
        sTimer[i] = 0;
    }
    while (!done) {
        serve_busy(-1);
        ClockOncePerFrame();
        sndFxQueUpdate();
        done = allDone();
        MBEndFrame();
    }
    for (i = 0; i < 4; i++) {
        sState[i] = 2;
        sTimer[i] = 0;
    }
    gInventoryPanelsShown = 0;
    LoadVU1GameLogic();
}

/* ===== 0x8006C1D4 ===== */
#pragma dont_inline on
static void ScreenSaverStartWeap(s32 idx) {
    sWeapons[idx].node = MBNewNode(gScreenSaverNode, 0, 0);
    sWeapons[idx].anim.root = AtreeInit(AtreeMatch(sPowerupsBuf, sSaverNames[idx], 0), &sWeapons[idx].anim, 0, 0);
    if (sWeapons[idx].anim.root != NULL && sWeapons[idx].anim.root->obj != NULL) {
        MBNodeSetParent(sWeapons[idx].anim.root->obj, sWeapons[idx].node);
    }
    sWeapons[idx].pos.x = sStartPos[idx].x;
    sWeapons[idx].pos.y = sStartPos[idx].y;
    sWeapons[idx].pos.z = sStartPos[idx].z;
    sWeapons[idx].vel.x = sStartVel[idx].x;
    sWeapons[idx].vel.y = sStartVel[idx].y;
    sWeapons[idx].vel.z = sStartVel[idx].z;
    sWeapons[idx].pos_w = 0.0f;
    sWeapons[idx].dir_w = 0.0f;
}
#pragma dont_inline reset

/* ===== 0x8006BCA0 ===== */
static inline void wrapAngle(f32 *a) {
    *a = *a > 3.141592654 ? *a - 6.283185308 : *a <= -3.141592654 ? 6.283185308 + *a : *a;
}

static inline f32 getAngle(s32 idx) {
    return sWeapons[idx].angle;
}

static void ScreenSaverUpdateWeap(s32 arg0) {
    f32 mtx[4][4];
    f32 v[8];
    f32 unused[2];
    f32 dt;
    f32 speed;
    f32 s;
    s32 side;
    s32 period;

    dt = (f32)gClockStepTicks / 30.0;
    speed = dt * ssave_speed;
    sWeapons[arg0].timer += gClockStepTicks;
    if (sWeapons[arg0].timer < (period = sWeapons[arg0].period)) {
        return;
    }
    if (period > 0) {
        if (sWeapons[arg0].node == NULL) {
            ScreenSaverStartWeap(arg0);
        }
        sWeapons[arg0].pos.x = sStartPos[arg0].x;
        sWeapons[arg0].pos.y = sStartPos[arg0].y;
        sWeapons[arg0].pos.z = sStartPos[arg0].z;
        sWeapons[arg0].vel.x = sStartVel[arg0].x;
        sWeapons[arg0].vel.y = sStartVel[arg0].y;
        sWeapons[arg0].vel.z = sStartVel[arg0].z;
        NormalVector(&sWeapons[arg0].vel);
        sWeapons[arg0].angle = 0.0f;
        sWeapons[arg0].onscreen = 0;
        sWeapons[arg0].speed = ssave_speed * (0.9 + Random(0.2f));
        sWeapons[arg0].dpitch = ssave_dpitch * (0.9 + Random(0.2f));
        sWeapons[arg0].period = 0;
        MBTreeClearFlags(sWeapons[arg0].node, 2, 0);
    }
    sWeapons[arg0].pos.x = sWeapons[arg0].pos.x + speed * sWeapons[arg0].vel.x;
    sWeapons[arg0].pos.y = sWeapons[arg0].pos.y + speed * sWeapons[arg0].vel.y;
    sWeapons[arg0].pos.z = sWeapons[arg0].pos.z + speed * sWeapons[arg0].vel.z;
    sWeapons[arg0].angle += -ssave_dpitch * dt;
    wrapAngle(&sWeapons[arg0].angle);
    CreateDirMatrix(mtx, &sWeapons[arg0].vel, 0);
    PitchMat3(mtx, getAngle(arg0));
    MulMat3(mtx, gMBCurWindow + 0x64, sWeapons[arg0].node);
    MulVec4Mat4(&sWeapons[arg0].pos, v, gMBCurWindow + 0x64);
    if (sWeapons[arg0].pos.z > ssave_max_z) {
        side = 5;
    } else if (sWeapons[arg0].pos.z < ssave_min_z) {
        side = 6;
    } else {
        side = MBWorldSphereClip(v, -1.0f);
    }
    if (sWeapons[arg0].onscreen > 0) {
        switch (side) {
        case 1:
            sWeapons[arg0].vel.x = 0.5 + Random(0.5f);
            s = ssave_rand;
            sWeapons[arg0].vel.y += s * Random(2.0f) + -s;
            break;
        case 2:
            sWeapons[arg0].vel.x = -(0.5 + Random(0.5f));
            s = ssave_rand;
            sWeapons[arg0].vel.y += s * Random(2.0f) + -s;
            break;
        case 3:
            sWeapons[arg0].vel.y = -(0.5 + Random(0.5f));
            s = ssave_rand;
            sWeapons[arg0].vel.x += s * Random(2.0f) + -s;
            break;
        case 4:
            sWeapons[arg0].vel.y = 0.5 + Random(0.5f);
            s = ssave_rand;
            sWeapons[arg0].vel.x += s * Random(2.0f) + -s;
            break;
        case 5:
            sWeapons[arg0].vel.z = -(0.5 + Random(0.5f));
            if (sWeapons[arg0].timer > sWeapons[arg0].endtime) {
                sWeapons[arg0].pos.x = sStartPos[arg0].x;
                sWeapons[arg0].pos.y = sStartPos[arg0].y;
                sWeapons[arg0].pos.z = sStartPos[arg0].z;
                sWeapons[arg0].timer = 0;
                sWeapons[arg0].period = (s32)(60.0 * (ssave_delay * (0.5 + Random(1.0f)))) + 1;
                sWeapons[arg0].endtime = (s32)(60.0 * (ssave_endtime * (0.5 + Random(1.0f))));
                AtreeDelete(&sWeapons[arg0].anim);
                sWeapons[arg0].node = MBRemoveNode(sWeapons[arg0].node, 1);
                return;
            }
            break;
        case 6:
            sWeapons[arg0].vel.z = 0.5 + Random(0.5f);
            break;
        }
        if (side != 0) {
            NormalVector(&sWeapons[arg0].vel);
            sWeapons[arg0].onscreen = -10;
        }
    } else if (sWeapons[arg0].onscreen < 0) {
        sWeapons[arg0].onscreen = gClockStepTicks;
    } else if (side == 0) {
        sWeapons[arg0].onscreen = 1;
    }
    sWeapons[arg0].node->mat_pos[0] = v[0];
    sWeapons[arg0].node->mat_pos[1] = v[1];
    sWeapons[arg0].node->mat_pos[2] = v[2];
    AnimateATree(&sWeapons[arg0].anim, 0, 0);
}

/* ===== 0x8006BAF8 ===== */
static void ScreenSaverStart(void) {
    MBNodeView *p;
    s32 i;
    f64 b;
    f64 a;

    AudioSelectReset();
    AudioStreamStop();
    gSaverOptionsState = options_state;
    options_state = 100;
    for (p = gMBTreeRoot; p != NULL; p = p->next) {
        if (p->type != 7 && p->type != 9 && p != gMBPsysRoot) {
            MBTreeSetFlags(p, 2, 0);
        }
    }
    gScreenSaverNode = MBNewNode(0, 0, 0);
    MBNodeOrder(gMBTreeRoot, gScreenSaverNode);
    a = 0.5;
    b = 60.0;
    for (i = 0; i < 4; i++) {
        s32 r;
        ScreenSaverStartWeap(i);
        sWeapons[i].pos.x = sStartPos[i].x;
        sWeapons[i].pos.y = sStartPos[i].y;
        sWeapons[i].pos.z = sStartPos[i].z;
        sWeapons[i].timer = 0;
        sWeapons[i].period = (s32)(b * (ssave_delay * (a + Random(1.0f)))) + 1;
        sWeapons[i].endtime = (s32)(b * (ssave_endtime * (a + Random(1.0f))));
        AtreeDelete(&sWeapons[i].anim);
        sWeapons[i].node = MBRemoveNode(sWeapons[i].node, 1);
        r = i * 30 + RandInt(15);
        sWeapons[i].period = r + 1;
    }
}

/* ===== 0x8006BA2C ===== */
static void ScreenSaverEnd(void) {
    MBNodeView *p;
    s32 i;

    for (i = 0; i < 4; i++) {
        AtreeDelete(&sWeapons[i].anim);
        sWeapons[i].node = MBRemoveNode(sWeapons[i].node, 1);
    }
    MBRemoveNode(gScreenSaverNode, 1);
    for (p = gMBTreeRoot; p != NULL; p = p->next) {
        MBTreeClearFlags(p, 2, 0);
    }
    ClearAllPlayerControls(-2);
    options_state = gSaverOptionsState;
    switch (gGameMode) {
    case MG_SHOP:
        ShopMusicStart();
        break;
    case MG_PLAYER_SELECT:
        AudioSelect(1);
        break;
    }
}

/* ===== 0x8006B85C ===== */
void ScreenSaver(void) {
    s32 mode = gGameMode;
    s32 changed = 0;
    s32 i;

    if ((mode & 0x8000) || mode == MG_GAMEMOVIE || mode == MG_ENDING || LoadGauntWorldDone(0, 0) == 0) {
        gScreenSaverIdleTicks = 0;
        return;
    }
    gScreenSaverIdleTicks += gClockStepTicks;
    for (i = 0; i < 4; i++) {
        if (sPrevInput[i] != PlayerControl[i].levels) {
            gScreenSaverIdleTicks = 0;
        }
    }
    if (gControllerButtons & 0x100000000ULL) {
        gScreenSaverIdleTicks = 36000;
    }
    if (gScreenSaverIdleTicks < 36000) {
        for (i = 0; i < 4; i++) {
            sPrevInput[i] = PlayerControl[i].levels;
        }
        return;
    }
    ScreenSaverStart();
    while (changed == 0) {
        serve_busy(-1);
        ClockOncePerFrame();
        if (sPowerupsBuf != NULL) {
            DoTexMods(sPowerupsBuf);
        }
        for (i = 0; i < 4; i++) {
            ScreenSaverUpdateWeap(i);
        }
        PlayerControls();
        for (i = 0; i < 4; i++) {
            if (PlayerControl[i].levels != sPrevInput[i]) {
                changed = 1;
            }
        }
        MBEndFrame();
    }
    ScreenSaverEnd();
    gScreenSaverIdleTicks = 0;
}

/* ===== 0x8006B540 ===== */
void ScrollMessageBox(char *msg) {
    char *lines[17];
    u8 pad44[48];
    u8 *g;
    s32 busy;
    void *blit;
    u8 *hdr;
    s32 nlines;
    s32 i;
    s32 wmax;
    s32 e04;
    s32 boxw;
    s32 boxh;
    s32 x;
    s32 y;
    s32 w;
    f32 sA;
    f32 sB;

    gDiskErrorShown = 1;
    g = (u8 *)gWinGlobals;
    busy = gGameBusy;
    blit = 0;
    gMsgBoxShown = 1;
    e04 = tempBlitHold;
    hdr = 0;
    sA = 0.9f;
    sB = 1.0f;
    sysResetService();
    sndTestStopAll();
    vibrators_off();
    gGameBusy = 1;
    gModalRenderDepth++;
    msgUpdate();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    tempBlitHold = 0;
    if (gWinGlobals != 0) {
        if (*(u8 **)(g + 0x30) != 0) {
            hdr = *(u8 **)(g + 0x30) + 4;
        }
    }
    {
        void *quad;

        if (hdr != 0 && *(s32 *)(hdr + 12) == 0 && strcmp(mbox_model_names, "static") == 0) {
            blit = MBNewBlit(gScrollMsgScrollImg, 0, 0);
        } else {
            quad = MBNewTempQuad();
        }
        if (mbfonts[6] != NULL) {
            gScrollMsgFont = 6;
            gScrollMsgScale = 0.5f;
        } else {
            gScrollMsgFont = 0;
            gScrollMsgScale = 1.3f;
        }
        nlines = FixMLineText(msg, gTextWorkBuf, lines);
        wmax = 0;
        for (i = 0; i < nlines; i++) {
            char *line = lines[i];
            s32 font = gScrollMsgFont;

            w = DrawNormalText(line, font, gScrollMsgScale);
            if (w > wmax) {
                wmax = w;
            }
        }
        wmax = FontHeight(gScrollMsgFont, (boxw = wmax + 96, gScrollMsgScale));
        boxh = (wmax + 4) * TextMLines(msg) + 60;
        if (boxw < 256) {
            boxw = 256;
        } else if (boxw > 512) {
            boxw = 512;
        }
        x = 256 - boxw / 2;
        y = 160 - boxh / 2;
        if (blit != 0) {
            mbBlitProject(blit, boxw, boxh);
            mbBlitCalcWidth(blit, x, y, sA);
        } else {
            mbBlitProject(quad, boxw, boxh);
            mbBlitCalcWidth(quad, x, y, sA);
            MBBlitSetColor(quad, -1);
        }
    }
    y += 32;
    strcpy(gTextFormatBuf, msg);
    for (i = 0; i < nlines; i++) {
        s32 font = gScrollMsgFont;

        DrawTextSub(-256, y, font, gScrollMsgScale, 0x160C03, sA, lines[i]);
        y += wmax;
    }
    {
        void *fade = MBNewTempBlit(gWhiteTex, 0, 0, 640, 480);

        mbBlitProject(fade, 640, 480);
        mbBlitCalcWidth(fade, 0, 0, sB);
        MBBlitSetColor(fade, 0xFF000000);
    }
    MBEndFrame();
    if (blit != 0) {
        MBRemoveBlit(blit);
    }
    MBUnlockMessages(gModalRenderDepth - 1);
    gGameBusy = busy;
    gModalRenderDepth--;
    tempBlitHold = e04;
}

/* ===== 0x8006B210 ===== */
void drawMemCardMessage(char *msg, char **options, s32 count1, s32 count2) {
    s32 boxW;
    s32 savedBusy;
    s32 boxH;
    u8 *win;
    s32 i;
    void *blit = 0;
    char *lines[16];
    s32 y;
    s32 widest;
    u8 *extra = 0;
    u8 pad[48];
    void *quad;
    s32 x;
    s32 lineH;
    s32 nLines;

    win = (u8 *)gWinGlobals;
    gDiskErrorShown = 1;
    savedBusy = gGameBusy;
    gMsgBoxShown = 1;
    sysResetService();
    vibrators_off();
    gGameBusy = 1;
    gModalRenderDepth++;
    msgUpdate();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);

    if (gWinGlobals != 0 && *(u8 **)(win + 0x30) != 0) {
        extra = *(u8 **)(win + 0x30) + 4;
    }
    if (extra != 0 && *(s32 *)(extra + 12) == 0 && strcmp(mbox_model_names, "static") == 0) {
        blit = MBNewBlit(gMemCardMsgScrollImg, 0, 0);
    } else {
        quad = MBNewTempQuad();
    }

    if (mbfonts[6] != NULL) {
        gMemCardMsgFont = 6;
        gMemCardMsgScale = 0.5f;
    } else {
        gMemCardMsgFont = 0;
        gMemCardMsgScale = 1.3f;
    }

    nLines = FixMLineText(msg, gTextWorkBuf, lines);
    widest = 0;
    for (i = 0; i < nLines; i++) {
        char *line = lines[i];
        s32 font = gMemCardMsgFont;
        s32 w = DrawNormalText(line, font, gMemCardMsgScale);
        if (w > widest) {
            widest = w;
        }
    }
    boxW = widest + 96;
    {
        s32 font = gMemCardMsgFont;
        lineH = FontHeight(font, gMemCardMsgScale) + 3;
    }
    {
        s32 n = count1 + TextMLines(msg);
        boxH = (lineH + 6) * n + 60;
    }
    if (boxW < 256) {
        boxW = 256;
    } else if (boxW > 512) {
        boxW = 512;
    }
    x = 256 - (boxW / 2);
    y = 160 - (boxH / 2);

    if (blit != 0) {
        mbBlitProject(blit, boxW, boxH);
        mbBlitCalcWidth(blit, x, y, 1.0f);
    } else {
        mbBlitProject(quad, boxW, boxH);
        mbBlitCalcWidth(quad, x, y, 1.0f);
        MBBlitSetColor(quad, -1);
    }

    y += 32;
    strcpy(gTextFormatBuf, msg);
    for (i = 0; i < nLines; i++) {
        DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0x160C03, 1.0f, lines[i]);
        y += lineH;
    }
    y += 3;
    for (i = 0; i < count1; i++) {
        if (i == count2) {
            DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0xFFFFFF, 1.0f, options[i]);
        } else {
            DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0x160C03, 1.0f, options[i]);
        }
        y += lineH;
    }

    MBEndFrame();
    if (blit != 0) {
        MBRemoveBlit(blit);
    }
    MBUnlockMessages(gModalRenderDepth - 1);
    gGameBusy = savedBusy;
    gModalRenderDepth--;
}

