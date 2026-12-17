/* game/ui/screensaver.c: .text 0x8006B210-0x8006DC2C.
 *
 * Xbox MESSAGE.OBJ: the modal message boxes, the idle-timer screen saver
 * (four weapons bouncing around), the inventory panel and the fire scroll
 * (an animated green-circle reveal of a scroll image or box, 21 frames). */
#include "types.h"
#include "game/ui/screensaver.h"
#include "game/gamemode.h"
#include "game/game/player.h"
#include "game/atree.h"
#include "game/game/controls.h"
#include "game/ps2/ml_fmath.h"
#include "game/sys/psx2.h"
#include "game/sys/sysservice.h"
#include "game/sys/main.h"
#include "game/mb/mb_struct.h"
#include "game/mb/mb_camera.h"
#include "game/mb/mb_main.h"
#include "game/mb/mb_window.h"
#include "game/mb/mb_model.h"
#include "game/mb/mb_tree.h"
#include "game/mb/mb_font.h"
#include "game/mb/mb_blit.h"
#include "game/anim/atree.h"
#include "game/audio/soundmgr.h"
#include "game/audio/sndfx.h"
#include "game/sound/sounds.h"
#include "game/world/tower.h"
#include "game/world/gauntworld.h"
#include "game/world/items.h"
#include "game/sfx/sfx.h"
#include "game/game/clock.h"
#include "game/ui/btext.h"
#include "game/ui/message.h"
#include "game/ui/options.h"
#include "game/game/gamemain.h"
#include "game/crt/vsprintf.h"
#include "game/pbwindow.h"

typedef struct Vec3f {
    f32 x, y, z;
} Vec3f;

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
    /* 0x3C */ mbnode *node;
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



/* MSL */
int strcmp(const char *a, const char *b);
char *strcpy(char *dst, const char *src);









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
char *gCtrlMsgScrollImg = "Scroll_A";                /* ControllerMessageBox's box texture */
void *gFireScrollMaskBlits[2] = { 0, 0 };
void *gFireScrollCircleBlits[2] = { 0, 0 };    /* [0] != NULL: fire scroll active */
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
mbnode *gScreenSaverNode;   /* parent node of the saver weapons */
s32 gSaverOptionsState;       /* saved options state */
u8 gMsgBoxShown;
u8 gDiskErrorShown;
f32 gMemCardMsgScale;       /* memcard message font scale */
s32 gMemCardMsgFont;       /* memcard message font */
f32 gScrollMsgScale;       /* EmergencyMessageBox font scale */
s32 gScrollMsgFont;       /* EmergencyMessageBox font */
u32 gScreenSaverIdleTicks;       /* idle ticks; the saver starts at 36000 */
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
/* 0x60 zero bytes of .rodata between the saver weapon name strings and
 * "Continue" (unreferenced; the original const object is unknown). */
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

static inline void DrawPrompt(void *win) {
    s32 y = gDrawTextY;

    mbBlitInit3414(win, 0);
    mbBlitCalcWidth(win, 0xBE, y + 8, -1.0f);
    DrawGlowText(gDoneMsgScale, -0x100, y + 8, donemsg);
}

s32 ControllerMessageBox(s32 mask, s32 msg, s32 page, s32 sound) {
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
        end = ScrollTextNum(0, msg) - 1;
    } else {
        timer = page;
        end = page;
    }
    EnablePlayerControls();
    for (i = 0; i < 4; i++) {
        WritePlayerInfo(i);
    }
    gGameBusy = 1;
    gModalRenderDepth++;
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    tempBlitHold = 1;
    minW = DrawNormalText(donemsg, 6, gDoneMsgScale) + 0x20;
    win = MBNewBlit(gCtrlMsgScrollImg, 0, 0);
    win2 = MBCreateBlit(0, button_tri_tex, 0xBE, 8, 0x14, 0x14);
    for (page = timer; page <= end; page++) {
        w = ScrollTextWidth(1.0f, 0, msg, page) + 0x60;
        h = ScrollTextHeight(1.0f, 0, msg, page, 4) + 0x60;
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
            skip = AudioQueUpdate() ? 0 : 1;
            AudioSysSync(1);
            if (sound < 0) {
                skip = 1;
            }
            ClockOncePerFrame();
            AudioQueUpdate();
            PlayerControls();
            if (pad_lost_mask != 0) {
                ticks_for_firescroll();
            }
            ScreenSaver();
            AudioMusicVolUpdate();
            DrawScrollText(0, -0x100, ty, 4, -1, color, msg, page);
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
                    if (sound >= 0 && skip == 0) {
                        AudioKillBySound(sound);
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
        AudioQueUpdate();
        DrawScrollText(0, -0x100, ty, 4, -1, color, msg, page - 1);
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

/* needs dont_inline on: without it ControllerMessageBox inlines the empty ticks_for_firescroll
 * (-inline auto,deferred) ; no pragma-free source found */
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

/* GUESS: an inlined helper with one local (its slot is ServeFireScroll's 8
 * bytes of frame padding); no Xbox symbol. */
static inline s32 FireScrollFrame(void) {
    s32 f = gFireScrollTicks >> 1;
    return f;
}

s32 ServeFireScroll(void) {
    s32 frame;
    s32 n;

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
    frame = FireScrollFrame();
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

static inline void *DrawTextAtScale(f32 scale, s32 x, s32 y, s32 font, u32 color, char *str) {
    return DrawTextKeepScale(x, y, font, color, scale, str);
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
    MBFontMsgSetAlpha(DrawTextAtScale(scale, x - w, y, gNofMFont, 0xFFFFFF, buf), alpha);
    sprintf(buf, "/%d", max);
    MBFontMsgSetAlpha(DrawTextAtScale(scale, x, y, gNofMFont, 0xFFFFFF, buf), alpha);
}

static void *disp_piece(PanelPiece *piece, s32 xoff, char *suffix) {
    char buf[32];
    s32 tex;
    void *obj;
    MBRomTexture *info;

    if (piece->name == NULL) {
        return 0;
    }
    if (suffix != NULL) {
        sprintf(buf, "%s%s", piece->name, suffix);
    } else {
        strcpy(buf, piece->name);
    }
    tex = MBOX_FindTexture_Err(buf, 0, 1);
    obj = MBNewBlit(buf, 0, 0);
    info = MBRomTexPtr(tex);
    mbBlitCalcWidth(obj, piece->x + xoff, piece->y, 3.0f);
    if (info != NULL) {
        mbBlitProject(obj, info->width, info->height);
        piece->w = info->width;
        piece->h = info->height;
    }
    return obj;
}

static void animate_panel_piece(PanelPiece *piece, void *blit, s32 xoff, s32 state, f32 t) {
    f32 t2;
    f32 s;
    f32 d[2];
    s32 x;
    s32 y;
    s32 idx;

    if ((unsigned)blit != 0) {
        switch (state) {
        case 0:
            t2 = t * t;
            idx = (piece->x + piece->y + (s32)(60.0f * (3.0f * (t2 * t)))) % 60;
            s = 1.0f - t;
            mbBlitCalcWidth(blit,
                        (s32)(s * ((f32)gPanelPieceRadius * sCosTable[idx]) + (f32)(piece->x + xoff)),
                        (s32)(s * ((f32)gPanelPieceRadius * sSinTable[idx]) + (f32)piece->y),
                        3.0f);
            s = 1.0f - t2;
            mbBlitProject(blit, (s32)((f32)piece->w * s + (f32)piece->w),
                        (s32)((f32)piece->h * s + (f32)piece->h));
            MBBlitSetAlpha(blit, (s32)(255.0f * s));
            break;
        case 1:
            mbBlitCalcWidth(blit, piece->x + xoff, piece->y, 3.0f);
            mbBlitProject(blit, piece->w, piece->h);
            break;
        case 2:
            x = piece->x;
            if (x > 64) {
                d[0] = x - 64;
            } else {
                d[0] = -(64 - x);
            }
            y = piece->y;
            if (180 < y) {
                d[1] = y - 180;
            } else {
                d[1] = -(180 - y);
            }
            mbBlitCalcWidth(blit, (s32)(10.0f * (d[0] * t) + (f32)(x + xoff)),
                        (s32)(10.0f * (d[1] * t) + (f32)y), 3.0f);
            mbBlitProject(blit, (s32)(5.0f * ((f32)piece->w * t) + (f32)piece->w),
                        (s32)(5.0f * ((f32)piece->h * t) + (f32)piece->h));
            MBBlitSetAlpha(blit, (s32)(255.0f * t));
            break;
        }
    }
}

s32 draw_inventory_panel(s32 player) {
    Player *p = &gPlayers[player];
    s32 ret = 0;
    s32 xoff = player << 7;
    s32 alpha = 0;
    s32 state = sState[player];
    f32 t;
    s32 i;
    u32 j;

    if (state == 0) {
        t = (f32)sTimer[player] / 120.0f;
    } else {
        t = (f32)sTimer[player] / 15.0f;
    }
    if (p->state == 0) {
        return 1;
    }
    if (sPieceBlits[player][0] == 0) {
        for (i = 0; i < 12; i++) {
            sPieceBlits[player][i] = disp_piece(&sStatPieces[i], xoff, NULL);
        }
        for (j = 0; j < 12; j++) {
            s32 has = towerGetRuneNearStat(player, j);
            sStatBlits[player][j] = disp_piece(&sItemPieces[j], xoff, has ? NULL : "_empty");
        }
        for (j = 0; j < 9; j++) {
            if (PlayerHasRune(player, j)) {
                sRuneBlits[player][j] = disp_piece(&sRunePieces[j], xoff, NULL);
            } else {
                sRuneBlits[player][j] = 0;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        animate_panel_piece(&sStatPieces[i], sPieceBlits[player][i], xoff, state, t);
    }
    for (j = 0; j < 12; j++) {
        animate_panel_piece(&sItemPieces[j], sStatBlits[player][j], xoff, state, t);
    }
    for (j = 0; j < 9; j++) {
        animate_panel_piece(&sRunePieces[j], sRuneBlits[player][j], xoff, state, t);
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
    switch (sState[player]) {
    case 0:
        sTimer[player] += gPanelTimerStep * (u32)gClockStepTicks;
        if (sTimer[player] >= 120) {
            sState[player] = 1;
        }
        break;
    case 1:
        break;
    case 2:
        sTimer[player] += gPanelTimerStep * (u32)gClockStepTicks;
        if (sTimer[player] >= 15) {
            ret = 1;
        }
        break;
    }
    if (sState[player] != 2) {
        MBNewTempBlit(button_x_tex, xoff + 0x10, 0x118, 0x10, 0x10);
        DrawGlowText(0.5f, xoff + 0x28, 0x118, "Continue");
    }
    DrawTextKeepScale(-(xoff + 0x40), 8, 6, 0, 0.45f, "Inv");
    return ret;
}

void init_panel_blits(s32 player) {
    sState[player] = 0;
    sTimer[player] = 0;
    sTexBlits[player][0] = NULL;
    sPieceBlits[player][0] = NULL;
}

void init_inventory_panel(s32 player) {
    sState[player] = 2;
    sTimer[player] = 0;
}

/* Removes and clears the blits of one channel's row. */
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
        AudioQueUpdate();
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

/* needs dont_inline on: stops ScreenSaverUpdateWeap and ScreenSaverStart from inlining ScreenSaverStartWeap ; no pragma-free source found */
#pragma dont_inline on
static void ScreenSaverStartWeap(s32 idx) {
    sWeapons[idx].node = (void *)MBNewNode(gScreenSaverNode, 0, 0);
    sWeapons[idx].anim.root = AtreeInit(AtreeMatch((atreelist *)sPowerupsBuf, sSaverNames[idx], 0), &sWeapons[idx].anim, 0, 0);
    if (sWeapons[idx].anim.root != NULL && sWeapons[idx].anim.root->obj != NULL) {
        MBNodeSetParent((mbnode *)sWeapons[idx].anim.root->obj, (mbnode *)sWeapons[idx].node);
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

static inline void wrapAngle(f32 *a) {
    *a = *a > 3.141592654 ? *a - 6.283185308 : *a <= -3.141592654 ? 6.283185308 + *a : *a;
}

static inline f32 getAngle(s32 idx) {
    return sWeapons[idx].angle;
}

static void ScreenSaverUpdateWeap(s32 idx) {
    f32 mtx[4][4];
    f32 v[8];
    f32 unused[2];
    f32 dt;
    f32 speed;
    f32 s;
    s32 side;
    s32 period;

    dt = (f32)(u32)gClockStepTicks / 30.0;
    speed = dt * ssave_speed;
    sWeapons[idx].timer += gClockStepTicks;
    if (sWeapons[idx].timer < (period = sWeapons[idx].period)) {
        return;
    }
    if (period > 0) {
        if (sWeapons[idx].node == NULL) {
            ScreenSaverStartWeap(idx);
        }
        sWeapons[idx].pos.x = sStartPos[idx].x;
        sWeapons[idx].pos.y = sStartPos[idx].y;
        sWeapons[idx].pos.z = sStartPos[idx].z;
        sWeapons[idx].vel.x = sStartVel[idx].x;
        sWeapons[idx].vel.y = sStartVel[idx].y;
        sWeapons[idx].vel.z = sStartVel[idx].z;
        NormalVector((f32 *)&sWeapons[idx].vel);
        sWeapons[idx].angle = 0.0f;
        sWeapons[idx].onscreen = 0;
        sWeapons[idx].speed = ssave_speed * (0.9 + Random(0.2f));
        sWeapons[idx].dpitch = ssave_dpitch * (0.9 + Random(0.2f));
        sWeapons[idx].period = 0;
        MBTreeClearFlags((mbnode *)sWeapons[idx].node, 2, 0);
    }
    sWeapons[idx].pos.x = sWeapons[idx].pos.x + speed * sWeapons[idx].vel.x;
    sWeapons[idx].pos.y = sWeapons[idx].pos.y + speed * sWeapons[idx].vel.y;
    sWeapons[idx].pos.z = sWeapons[idx].pos.z + speed * sWeapons[idx].vel.z;
    sWeapons[idx].angle += -ssave_dpitch * dt;
    wrapAngle(&sWeapons[idx].angle);
    CreateDirMatrix((f32 *)mtx, (f32 *)&sWeapons[idx].vel, 0);
    PitchMat3((f32 *)mtx, getAngle(idx));
    MulMat3((f32 *)mtx, gMBCurWindow->worldcammat.mat, (f32 *)sWeapons[idx].node);
    MulVec4Mat4((f32 *)&sWeapons[idx].pos, v, gMBCurWindow->worldcammat.mat);
    if (sWeapons[idx].pos.z > ssave_max_z) {
        side = 5;
    } else if (sWeapons[idx].pos.z < ssave_min_z) {
        side = 6;
    } else {
        side = MBWorldSphereClip(v, -1.0f);
    }
    if (sWeapons[idx].onscreen > 0) {
        switch (side) {
        case 1:
            sWeapons[idx].vel.x = 0.5 + Random(0.5f);
            s = ssave_rand;
            sWeapons[idx].vel.y += s * Random(2.0f) + -s;
            break;
        case 2:
            sWeapons[idx].vel.x = -(0.5 + Random(0.5f));
            s = ssave_rand;
            sWeapons[idx].vel.y += s * Random(2.0f) + -s;
            break;
        case 3:
            sWeapons[idx].vel.y = -(0.5 + Random(0.5f));
            s = ssave_rand;
            sWeapons[idx].vel.x += s * Random(2.0f) + -s;
            break;
        case 4:
            sWeapons[idx].vel.y = 0.5 + Random(0.5f);
            s = ssave_rand;
            sWeapons[idx].vel.x += s * Random(2.0f) + -s;
            break;
        case 5:
            sWeapons[idx].vel.z = -(0.5 + Random(0.5f));
            if (sWeapons[idx].timer > sWeapons[idx].endtime) {
                sWeapons[idx].pos.x = sStartPos[idx].x;
                sWeapons[idx].pos.y = sStartPos[idx].y;
                sWeapons[idx].pos.z = sStartPos[idx].z;
                sWeapons[idx].timer = 0;
                sWeapons[idx].period = (s32)(60.0 * (ssave_delay * (0.5 + Random(1.0f)))) + 1;
                sWeapons[idx].endtime = (s32)(60.0 * (ssave_endtime * (0.5 + Random(1.0f))));
                AtreeDelete(&sWeapons[idx].anim);
                sWeapons[idx].node = (void *)MBRemoveNode((mbnode *)sWeapons[idx].node, 1);
                return;
            }
            break;
        case 6:
            sWeapons[idx].vel.z = 0.5 + Random(0.5f);
            break;
        }
        if (side != 0) {
            NormalVector((f32 *)&sWeapons[idx].vel);
            sWeapons[idx].onscreen = -10;
        }
    } else if (sWeapons[idx].onscreen < 0) {
        sWeapons[idx].onscreen = gClockStepTicks;
    } else if (side == 0) {
        sWeapons[idx].onscreen = 1;
    }
    sWeapons[idx].node->mat[3][0] = v[0];
    sWeapons[idx].node->mat[3][1] = v[1];
    sWeapons[idx].node->mat[3][2] = v[2];
    AnimateATree(&sWeapons[idx].anim, 0, 0);
}

static void ScreenSaverStart(void) {
    mbnode *p;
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
    MBNodeOrder((mbnode *)gMBTreeRoot, gScreenSaverNode);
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
        sWeapons[i].node = (void *)MBRemoveNode((mbnode *)sWeapons[i].node, 1);
        r = i * 30 + RandInt(15);
        sWeapons[i].period = r + 1;
    }
}

static void ScreenSaverEnd(void) {
    mbnode *p;
    s32 i;

    for (i = 0; i < 4; i++) {
        AtreeDelete(&sWeapons[i].anim);
        sWeapons[i].node = (void *)MBRemoveNode((mbnode *)sWeapons[i].node, 1);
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

/* Xbox MESSAGE.OBJ EmergencyMessageBox (0x306) and EmergencyDialogBox (0x336) follow
 * ScreenSaver; this unit is emitted reversed, and these two (0x31C, 0x330) follow it the same
 * way. This one shows the disc-error text (fakelib.c); the next takes option lines and the
 * selected index (memcard.c prompts). Xbox ScrollMessageBox (0x423, last) has no GC body. */
void EmergencyMessageBox(char *msg) {
    char *lines[17];
    u8 pad44[48];
    PBGLOBAL *g;
    s32 busy;
    void *blit;
    PBMODELINFO *hdr;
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
    g = (PBGLOBAL *)((u8 *)gWinGlobals);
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
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);
    tempBlitHold = 0;
    if (gWinGlobals != 0) {
        if (g->model_p != 0) {
            hdr = g->model_p->info;
        }
    }
    {
        void *quad;

        if (hdr != 0 && hdr->unready == 0 && strcmp(mbox_model_names[0], "static") == 0) {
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

void EmergencyDialogBox(char *msg, char **options, s32 count1, s32 count2) {
    s32 boxW;
    s32 savedBusy;
    s32 boxH;
    PBGLOBAL *win;
    s32 i;
    void *blit = 0;
    char *lines[16];
    s32 y;
    s32 widest;
    PBMODELINFO *extra = 0;
    u8 pad[48];
    void *quad;
    s32 x;
    s32 lineH;
    s32 nLines;

    win = (PBGLOBAL *)((u8 *)gWinGlobals);
    gDiskErrorShown = 1;
    savedBusy = gGameBusy;
    gMsgBoxShown = 1;
    sysResetService();
    vibrators_off();
    gGameBusy = 1;
    gModalRenderDepth++;
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(gModalRenderDepth - 1);

    if (gWinGlobals != 0 && win->model_p != 0) {
        extra = win->model_p->info;
    }
    if (extra != 0 && extra->unready == 0 && strcmp(mbox_model_names[0], "static") == 0) {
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

