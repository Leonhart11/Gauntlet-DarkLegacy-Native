/* code/game/message.c: .text 0x8006B210-0x8006DC2C.
 *
 * Xbox MESSAGE.OBJ: the modal message boxes, the idle-timer screen saver
 * (four weapons bouncing around), the inventory panel and the fire scroll
 * (an animated green-circle reveal of a scroll image or box, 21 frames). */
#include "types.h"
#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
#include "../../../port/host/cols.h"
#endif
#include "code/game/message.h"
#include "game/gamemode.h"
#include "code/game/player.h"
#include "game/atree.h"
#include "code/game/controls.h"
#include "code/mb/ml_fmath.h"
#include "code/game/psx2.h"
#include "gc/sysservice.h"
#include "code/game/main.h"
#include "code/mb/mb_struct.h"
#include "code/mb/mb_camera.h"
#include "code/mb/mb_main.h"
#include "code/mb/mb_window.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_tree.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/game/atree.h"
#include "code/game/dcs_ps2.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/tower.h"
#include "code/game/gauntworld.h"
#include "code/game/items.h"
#include "code/game/sfx.h"
#include "code/game/clock.h"
#include "code/game/btext.h"
#include "code/game/tutorial.h"
#include "code/game/options.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"
#include "game/pbwindow.h"
#include "game/libc.h"
#include "game/vec3f.h"


/* One bouncing weapon of the screen saver; 4 of them in ssave_weap[]. */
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
typedef struct _inv_pieces {
    /* 0x00 */ char *name;
    /* 0x04 */ s32 xp;
    /* 0x08 */ s32 yp;
    /* 0x0C */ s32 maxdigits;
    /* 0x10 */ f32 scale;
    /* 0x14 */ s32 dx;
    /* 0x18 */ s32 dy;
    /* 0x1C */ s32 wd;
    /* 0x20 */ s32 ht;
} PanelPiece;                        /* size 0x24 */

typedef struct NamePair {
    char *a;
    char *b;
} NamePair;












void ScreenSaver(void);
static void ScreenSaverStart(void);
static void ScreenSaverEnd(void);
static void ScreenSaverUpdateWeap(s32 idx);
static void ScreenSaverStartWeap(s32 idx);
static void *disp_piece(PanelPiece *piece, s32 xp, char *suffix);
s32 draw_inventory_panel(s32 plr);
static void animate_panel_piece(PanelPiece *piece, void *blit, s32 xp, s32 fx, f32 vec);
void print_n_of_m(s32 idx, s32 cnt, s32 max, s32 panel_xp, u32 fade);
#ifdef PLATFORM_PC
/* these loops draw their own frames over the play screen, without gamemain's mark (gfx_gl.c UI Scale) */
void gfx_hud_frame(void);
#define PC_KEEP_HUD() do { if (game_mode & MODE_GROUP_GAME) gfx_hud_frame(); } while (0)
#endif

void *StartFireScroll(char *scrollblit, s32 firetype, s32 x, s32 y, s32 w, s32 h, s32 mirror, f32 zz);
s32 ServeFireScroll(void);
s32 ticks_for_firescroll(void);

/* ---- .sdata ---- */
f32 done_scale = 0.5f;                       /* prompt font scale */
char *donemsg = "Press     Button when done.";
char *gCtrlMsgScrollImg = "Scroll_A";                /* ScrollMessageBox's box texture (Xbox static scrollimg) */
void *fire_zmask[2] = { 0, 0 };
void *fire_image[2] = { 0, 0 };    /* [0] != NULL: fire scroll active */
s32 last_fscroll_type = -1;
s32 IFONT_FONT = 6;
s32 SWIRL_RATE = 1;
s32 swirl_mult = 60;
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
mbnode *saverroot;   /* parent node of the saver weapons */
s32 old_optmenu_active;       /* saved options state */
u8 gMsgBoxShown;
u8 gDiskErrorShown;
f32 gMemCardMsgScale;       /* memcard message font scale */
s32 gMemCardMsgFont;       /* memcard message font */
f32 gScrollMsgScale;       /* EmergencyMessageBox font scale */
s32 gScrollMsgFont;       /* EmergencyMessageBox font */
u32 saver_timer;       /* idle ticks; the saver starts at 36000 */
s32 full_screen_inventory_up;       /* inventory panels built */
s32 fscroll_vb;
s32 fscrollmask_base;
s32 fscroll_base;
void *scroll_zmask;
int messagebox_state;

/* ---- .bss ---- */
static s32 panel_fx[MAX_PLAYERS];
static s32 panel_fx_timer[MAX_PLAYERS];
static SaverWeapon ssave_weap[4];
static u32 saver_levels[MAX_PLAYERS];
static void *shard_blits[MAX_PLAYERS][9];
static void *quest_blits[MAX_PLAYERS][12];
static void *panel_blits[MAX_PLAYERS][4];
static void *inv_blits[MAX_PLAYERS][12];

/* ---- .data ---- */
static f32 cos_table[60] = {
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
static f32 sin_table[60] = {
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
static NamePair fscroll_descs[4] = {
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
    { "greenCircTrans", "greenCircTransM" },
};
static char *color_names[4] = { "yel", "blu", "red", "gre" };
static PanelPiece I_Pieces[12] = {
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
static PanelPiece Shard_Pieces[9] = {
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
static PanelPiece Panel_Pieces[4] = {
    { "s1_plyr", 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "s2_plyr", 0, 256, 0, 0.0f, 0, 0, 0, 0 },
    { "S1_border", 0, 0, 0, 0.0f, 0, 0, 0, 0 },
    { "S2_border", 0, 256, 0, 0.0f, 0, 0, 0, 0 },
};
static PanelPiece Quest_Pieces[12] = {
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
static char *ssave_desc[4] = { "SAVER_AXE", "SAVER_HAM", "SAVER_SWD", "SAVER_WND" };
/* 0x60 zero bytes of .rodata between the saver weapon name strings and
 * "Continue" (unreferenced; the original const object is unknown). */
static const char sUnknownZeros[0x60] = { 0 };
static Vec3f ssave_initpos[4] = {
    { 20.0f, 0.0f, 1.0f },
    { -20.0f, 0.0f, 1.0f },
    { 0.0f, 20.0f, 1.0f },
    { 0.0f, -20.0f, 1.0f },
};
static Vec3f ssave_initdir[4] = {
    { -1.0f, 0.0f, 1.0f },
    { 1.0f, 0.0f, 1.0f },
    { 0.0f, -1.0f, 1.0f },
    { 0.0f, 1.0f, 1.0f },
};

static inline void DrawPrompt(void *win) {
    s32 y = stringtext_y;

    MBBlitSetHide(win, 0);
    MBBlitSetPos(win, 0xBE, y + 8, -1.0f);
    DrawGlowText(done_scale, -0x100, y + 8, donemsg);
}

#ifdef PLATFORM_PC
/* Online a scroll can't stop the game, which goes on for the others: it shows over play on the PC of the hero who found it,
 * smaller and higher up, for as long as it takes to read. Another one takes its place. */
#define PC_SCROLL_SCALE 0.75f
static struct { s32 msg, idx; f32 left; } pc_scroll;
int net_remote(int num);   /* port/host/net_game.c */
void host_log(const char *fmt, ...);

static void pc_scroll_show(s32 pmask, s32 msg, s32 idx) {
    char *text;
    s32 i, font;

    if (msg < 0) {
        msg = scroll_level_msg;
    }
    if (pmask == -1 || msg < 0 || idx < 0 || idx >= ScrollTextNum(0, msg)) {
        return;   /* what is said to everybody belongs to the start of a level */
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        if ((pmask & (1 << i)) && players[i].state != 0 && !net_remote(i)) {
            break;
        }
    }
    if (i == MAX_PLAYERS || (text = GetScrollText(0, msg, idx, &font)) == NULL) {
        return;
    }
    pc_scroll.msg = msg;
    pc_scroll.idx = idx;
    pc_scroll.left = 3.0f + 0.07f * strlen(text);
    if (pc_scroll.left > 15.0f) {
        pc_scroll.left = 15.0f;
    }
    host_log("scroll: message %d line %d for player %d, %.1f seconds\n", (int)msg, (int)idx, (int)i + 1, pc_scroll.left);
}

/* once a frame. covered: a menu or a scene is over the game, and the scroll waits */
void pc_scroll_draw(int playing, int covered) {
    MBBlit *blit;
    f32 old;
    s32 w;
    s32 h;
    s32 y;

    if (!playing) {
        pc_scroll.left = 0.0f;
    }
    if (pc_scroll.left <= 0.0f || covered) {
        return;
    }
    pc_scroll.left -= SPF;
    w = ScrollTextWidth(PC_SCROLL_SCALE, 0, pc_scroll.msg, pc_scroll.idx) + (s32)(0x60 * PC_SCROLL_SCALE);
    h = ScrollTextHeight(PC_SCROLL_SCALE, 0, pc_scroll.msg, pc_scroll.idx, 3) + (s32)(0x60 * PC_SCROLL_SCALE);
    if (w > 0x200) {
        w = 0x200;
    }
    y = 0x60 - h / 2;
    if (y < 0x14) {
        y = 0x14;
    }
    blit = MBNewTempBlit(MBOX_FindTexture(gCtrlMsgScrollImg, 0), 0x100 - w / 2, y, w, h);
    blit->prompt_player = PC_BLIT_UNDER_TEXT;
    old = DrawStringScale;
    DrawStringScale = PC_SCROLL_SCALE;
    DrawScrollText(0, -0x100, y + (s32)(0x20 * PC_SCROLL_SCALE), 3, -1, 0x160C03, pc_scroll.msg, pc_scroll.idx);
    DrawStringScale = old;
}
#endif

s32 ScrollMessageBox(s32 pmask, s32 msg, s32 idx, s32 sound) {
    s32 oldpaused;
    s32 last;
    s32 i;
    s32 donew;
    void *scrollblit;
    void *xblit;
    s32 w;
    s32 y;
    s32 h;
    s32 x;
    s32 inity;
    s32 color;
    s32 skip;
    s32 delay;
    u32 flags;

#ifdef PLATFORM_PC
    {
        int net_no_help(void);
        if (net_no_help()) {
            pc_scroll_show(pmask, msg, idx);   /* online: it would hold everybody up */
            return 0;
        }
    }
#endif
    oldpaused = paused;
    if (idx < 0) {
        delay = 0;
        last = ScrollTextNum(0, msg) - 1;
    } else {
        delay = idx;
        last = idx;
    }
    EnablePlayerControls();
    for (i = 0; i < MAX_PLAYERS; i++) {
        WritePlayerInfo(i);
    }
    paused = 1;
    messagebox_state++;
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(messagebox_state - 1);
    MBKeepTempBlits = 1;
    donew = FontStringWidth(donemsg, 6, done_scale) + 0x20;
    scrollblit = MBOX_NewBlit(gCtrlMsgScrollImg, 0, 0);
    xblit = MBNewBlit(0, button_tri_tex, 0xBE, 8, 0x14, 0x14);
    for (idx = delay; idx <= last; idx++) {
        w = ScrollTextWidth(1.0f, 0, msg, idx) + 0x60;
        h = ScrollTextHeight(1.0f, 0, msg, idx, 4) + 0x60;
        w = w < donew ? donew : w > 0x200 ? 0x200 : w;
        x = 0x100 - w / 2;
        y = 0xA0 - h / 2;
        inity = y + 0x20;
        color = 0x160C03;
        delay = 0xF;
        MBBlitSetSize(scrollblit, w, h);
        MBBlitSetPos(scrollblit, x, y, -1.0f);
        for (;;) {
            serve_busy(-5);
            skip = AudioQueUpdate() ? 0 : 1;
            AudioPoll(1);
            if (sound < 0) {
                skip = 1;
            }
            ClockOncePerFrame();
            AudioQueUpdate();
            PlayerControls();
            if (controller_lost != 0) {
                ticks_for_firescroll();
            }
            ScreenSaver();
            BGMusicUpdate();
            DrawScrollText(0, -0x100, inity, 4, -1, color, msg, idx);
            DrawPrompt(xblit);
#ifdef PLATFORM_PC
            PC_KEEP_HUD();   /* a scroll or the inventory over play: the panels keep their UI Scale */
            pc_menu_owns_mouse(); /* from the first frame, so the prompt shows Esc at once */
#endif
            MBEndFrame();
            if (delay <= 0) {
                s32 n;

                flags = 0;
                n = 0;
                for (i = 0; i < MAX_PLAYERS; i++) {
                    if ((pmask & (1 << i)) && players[i].state != 0) {
                        n++;
                        flags |= PlayerControl[i].edges;
                    }
                }
#ifdef PLATFORM_PC
                /* a click closes the scroll, as the button does */
                if (pc_mouse()->lclick || pc_mouse()->rclick) {
                    flags |= 0x08000000;
                }
#endif
                if ((flags & 0x08000000) || n == 0) {
                    if (sound >= 0 && skip == 0) {
                        AudioSoundKill(sound);
                    }
                    break;
                }
            } else if (delay > 0) {
                delay -= vb_elapsed_ctl;
            }
            if (CheckSoftReset() == 0) {
                if (messagebox_state) {
                    continue;
                } else {
                    continue;
                }
            }
            break;
        }
        if ((AuxLevels & 8) == 0) {
            ClearAllPlayerControls(2);
        }
    }
    MBRemoveBlit(xblit);
    MBBlitOrder(StartFireScroll(gCtrlMsgScrollImg, -1, x, y, w, h, 0, 0.0f), scrollblit);
    for (;;) {
        serve_busy(-1);
        ClockOncePerFrame();
        AudioQueUpdate();
        DrawScrollText(0, -0x100, inity, 4, -1, color, msg, idx - 1);
        if (ServeFireScroll() == 0) {
            break;
        }
#ifdef PLATFORM_PC
        PC_KEEP_HUD();   /* a scroll or the inventory over play: the panels keep their UI Scale */
#endif
        MBEndFrame();
    }
    MBRemoveBlit(scrollblit);
    MBUnlockMessages(messagebox_state - 1);
    messagebox_state--;
    MBKeepTempBlits = 0;
    paused = oldpaused;
    for (i = 0; i < MAX_PLAYERS; i++) {
        players[i].hud_flags2 = 0;
    }
    ClearAllPlayerControls(4);
    LoadVU1GameLogic();
    return 0;
}

/* needs dont_inline on: without it ScrollMessageBox inlines the empty ticks_for_firescroll
 * (-inline auto,deferred) ; no pragma-free source found */
#pragma dont_inline on
s32 ticks_for_firescroll(void) {
    return 0;
}
#pragma dont_inline reset

void FireScrollReset(void) {
    fire_image[0] = 0;
}

s32 FireScrollActive(void) {
    if (fire_image[0] != 0) {
        return 1;
    }
    return 0;
}

void *StartFireScroll(char *scrollblit, s32 firetype, s32 x, s32 y, s32 w, s32 h, s32 mirror, f32 zz) {
    f32 zscrollmask;
    f32 zfire;
    f32 zfiremask;
    s32 y2;
    s32 off;
    s32 fh;
    s32 w2;
    void *parent;
    s32 n;

    AudioMenuBurn();
    if (fire_zmask[0] != NULL) {
        if (mirror == 1) {
            return fire_zmask[1];
        }
        return fire_zmask[0];
    }
    if (firetype < 0) {
        if (++last_fscroll_type >= 4) {
            last_fscroll_type = 0;
        }
        firetype = last_fscroll_type;
    }
    if (zz < 1.0) {
        zz = 1.0f;
    }
    y2 = y;
    off = 0;
    zfiremask = 0.1875 + (zz - 1.0);
    zfire = 0.125 + (zz - 1.0);
    zscrollmask = 0.0625 + (zz - 1.0);
    if (y < 0) {
        off = y + 0x20;
        y2 = 0;
    }
    fh = h + off;
    if (mirror == 1) {
        w2 = w / 2;
    } else {
        w2 = w;
    }
    n = MBOX_FindTexture(fscroll_descs[firetype].b, 0);
    fire_zmask[0] = MBNewBlit(0, n + 1, x, y2, w2, fh);
    MBBlitSetZ(fire_zmask[0], zfiremask);
    MBBlitSetFlags(fire_zmask[0], -1, 0x10000);
    if (mirror == 1) {
        fire_zmask[1] = MBNewBlit(0, n + 1, x + w2, y2, w2, fh);
        MBBlitSetZ(fire_zmask[1], zfiremask);
        MBBlitSetFlags(fire_zmask[1], -1, 0x10020);
    }
    parent = MBBlitLastNode;
    fscrollmask_base = n + 1;
    if (*scrollblit != 0) {
        scroll_zmask = MBNewBlit(parent, MBOX_FindTexture(scrollblit, 0), x, y, w, h);
        MBBlitSetZ(scroll_zmask, zscrollmask);
        MBBlitSetFlags(scroll_zmask, -1, 0x10000);
    }
    n = MBOX_FindTexture(fscroll_descs[firetype].a, 0);
    fire_image[0] = MBNewBlit(parent, n + 1, x, y2, w2, fh);
    MBBlitSetZ(fire_image[0], zfire);
    if (mirror == 1) {
        fire_image[1] = MBNewBlit(parent, n + 1, x + w2, y2, w2, fh);
        MBBlitSetZ(fire_image[1], zfire);
        MBBlitSetFlags(fire_image[1], -1, 0x20);
    }
    fscroll_base = n + 1;
    fscroll_vb = 0;
    if (mirror == 1) {
        return fire_zmask[1];
    }
    return fire_zmask[0];
}

void EndFireScroll(void) {
    if (scroll_zmask != NULL) {
        scroll_zmask = MBRemoveBlit(scroll_zmask);
    }
    if (fire_zmask[0] != NULL) {
        fire_zmask[0] = MBRemoveBlit(fire_zmask[0]);
    }
    if (fire_zmask[1] != NULL) {
        fire_zmask[1] = MBRemoveBlit(fire_zmask[1]);
    }
    if (fire_image[0] != NULL) {
        fire_image[0] = MBRemoveBlit(fire_image[0]);
    }
    if (fire_image[1] != NULL) {
        fire_image[1] = MBRemoveBlit(fire_image[1]);
    }
}

/* Frame space: the original reserves 24 bytes, 8 more than the body needs.
 * Retail Xbox ServeFireScroll has no helper call to explain it (frame is
 * ticks >> 1 inline). Any unused local here reproduces it. */
s32 ServeFireScroll(void) {
    s32 frame;
    s32 n;
    s32 pad;

    if (fire_image[0] == NULL) {
        return 0;
    }
    if (AuxLevels & 8) {
        if ((JoyEdges[0] & 0x02000000) || (JoyLevels[0] & 0x01000000)) {
            fscroll_vb += 2;
        }
    } else {
        fscroll_vb += vb_elapsed_ctl;
    }
    frame = fscroll_vb >> 1;
    if (frame >= 21) {
        if (scroll_zmask != NULL) {
            scroll_zmask = MBRemoveBlit(scroll_zmask);
        }
        if (fire_zmask[0] != NULL) {
            fire_zmask[0] = MBRemoveBlit(fire_zmask[0]);
        }
        if (fire_zmask[1] != NULL) {
            fire_zmask[1] = MBRemoveBlit(fire_zmask[1]);
        }
        if (fire_image[0] != NULL) {
            fire_image[0] = MBRemoveBlit(fire_image[0]);
        }
        if (fire_image[1] != NULL) {
            fire_image[1] = MBRemoveBlit(fire_image[1]);
        }
        return 0;
    }
    n = fscroll_base + frame;
    MBBlitSetTex(fire_image[0], n, 0);
    if (fire_image[1] != NULL) {
        MBBlitSetTex(fire_image[1], n, 0);
    }
    n = fscrollmask_base + frame;
    MBBlitSetTex(fire_zmask[0], n, 0);
    if (fire_zmask[1] != NULL) {
        MBBlitSetTex(fire_zmask[1], n, 0);
    }
    if (!(AuxLevels & 8)) {
        ClearAllPlayerControls(2);
    }
    return 1;
}

static inline void *DrawTextAtScale(f32 scale, s32 x, s32 y, s32 font, u32 color, char *str) {
    return DrawTextScaled(x, y, font, color, scale, str);
}

void print_n_of_m(s32 idx, s32 cnt, s32 max, s32 panel_xp, u32 fade) {
    char tmp[0x48];
    s32 x2;
    s32 y;
    s32 x;
    s32 y2;
    s32 w;
    f32 scale;

    if (cnt < 0 || cnt > max) {
        cnt = max;
    }
    x = panel_xp + I_Pieces[idx].xp;
    y = I_Pieces[idx].yp;
    scale = I_Pieces[idx].scale;
    x2 = I_Pieces[idx].dx;
    y2 = I_Pieces[idx].dy;
    if (scale <= 0.0) {
        return;
    }
    sprintf(tmp, "%d", cnt);
    w = FontStringWidth(tmp, IFONT_FONT, scale);
    x += x2;
    y += y2;
    MBFontMsgSetAlpha(DrawTextAtScale(scale, x - w, y, IFONT_FONT, 0xFFFFFF, tmp), fade);
    sprintf(tmp, "/%d", max);
    MBFontMsgSetAlpha(DrawTextAtScale(scale, x, y, IFONT_FONT, 0xFFFFFF, tmp), fade);
}

static void *disp_piece(PanelPiece *piece, s32 xp, char *suffix) {
    char tmp[32];
    s32 tex;
    void *obj;
    MBRomTexture *info;

    if (piece->name == NULL) {
        return 0;
    }
    if (suffix != NULL) {
        sprintf(tmp, "%s%s", piece->name, suffix);
    } else {
        strcpy(tmp, piece->name);
    }
    tex = MBOX_FindTexture_Err(tmp, 0, 1);
    obj = MBOX_NewBlit(tmp, 0, 0);
    info = MBRomTexPtr(tex);
    MBBlitSetPos(obj, piece->xp + xp, piece->yp, 3.0f);
    if (info != NULL) {
        MBBlitSetSize(obj, info->width, info->height);
        piece->wd = info->width;
        piece->ht = info->height;
    }
    return obj;
}

static void animate_panel_piece(PanelPiece *piece, void *blit, s32 xp, s32 fx, f32 vec) {
    f32 sq;
    f32 s;
    f32 d[2];
    s32 x;
    s32 y;
    s32 idx;

    if ((uptr)blit != 0) {
        switch (fx) {
        case 0:
            sq = vec * vec;
            idx = (piece->xp + piece->yp + (s32)(60.0f * (3.0f * (sq * vec)))) % 60;
            s = 1.0f - vec;
            MBBlitSetPos(blit,
                        (s32)(s * ((f32)swirl_mult * cos_table[idx]) + (f32)(piece->xp + xp)),
                        (s32)(s * ((f32)swirl_mult * sin_table[idx]) + (f32)piece->yp),
                        3.0f);
            s = 1.0f - sq;
            MBBlitSetSize(blit, (s32)((f32)piece->wd * s + (f32)piece->wd),
                        (s32)((f32)piece->ht * s + (f32)piece->ht));
            MBBlitSetAlpha(blit, (s32)(255.0f * s));
            break;
        case 1:
            MBBlitSetPos(blit, piece->xp + xp, piece->yp, 3.0f);
            MBBlitSetSize(blit, piece->wd, piece->ht);
            break;
        case 2:
            x = piece->xp;
            if (x > 64) {
                d[0] = x - 64;
            } else {
                d[0] = -(64 - x);
            }
            y = piece->yp;
            if (180 < y) {
                d[1] = y - 180;
            } else {
                d[1] = -(180 - y);
            }
            MBBlitSetPos(blit, (s32)(10.0f * (d[0] * vec) + (f32)(x + xp)),
                        (s32)(10.0f * (d[1] * vec) + (f32)y), 3.0f);
            MBBlitSetSize(blit, (s32)(5.0f * ((f32)piece->wd * vec) + (f32)piece->wd),
                        (s32)(5.0f * ((f32)piece->ht * vec) + (f32)piece->ht));
            MBBlitSetAlpha(blit, (s32)(255.0f * vec));
            break;
        }
    }
}

s32 draw_inventory_panel(s32 plr) {
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
#endif
    Player *p_ptr = &players[plr];
    s32 done = 0;
    s32 xoff = plr << 7;
    s32 fade = 0;
    s32 fx = panel_fx[plr];
    f32 vec;
    s32 i;
    u32 j;

    if (fx == 0) {
        vec = (f32)panel_fx_timer[plr] / 120.0f;
    } else {
        vec = (f32)panel_fx_timer[plr] / 15.0f;
    }
    if (p_ptr->state == 0) {
        return 1;
    }
    if (inv_blits[plr][0] == 0) {
        for (i = 0; i < 12; i++) {
            inv_blits[plr][i] = disp_piece(&I_Pieces[i], xoff, NULL);
        }
        for (j = 0; j < 12; j++) {
            s32 has = PlayerHasLegendItem(plr, j);
            quest_blits[plr][j] = disp_piece(&Quest_Pieces[j], xoff, has ? NULL : "_empty");
        }
        for (j = 0; j < 9; j++) {
            if (PlayerHasShard(plr, j)) {
                shard_blits[plr][j] = disp_piece(&Shard_Pieces[j], xoff, NULL);
            } else {
                shard_blits[plr][j] = 0;
            }
        }
    }
    for (i = 0; i < 12; i++) {
        animate_panel_piece(&I_Pieces[i], inv_blits[plr][i], xoff, fx, vec);
    }
    for (j = 0; j < 12; j++) {
        animate_panel_piece(&Quest_Pieces[j], quest_blits[plr][j], xoff, fx, vec);
    }
    for (j = 0; j < 9; j++) {
        animate_panel_piece(&Shard_Pieces[j], shard_blits[plr][j], xoff, fx, vec);
    }
    switch (fx) {
    case 0:
        fade = (s32)(255.0f * (1.0f - vec));
        break;
    case 1:
        fade = 0;
        break;
    case 2:
        fade = (s32)(255.0f * vec);
        break;
    }
    print_n_of_m(1, p_ptr->save.stuff[p_ptr->character].garg_items[0], 0xC, xoff, fade);
    print_n_of_m(2, p_ptr->save.stuff[p_ptr->character].garg_items[1], 0x14, xoff, fade);
    print_n_of_m(3, p_ptr->save.stuff[p_ptr->character].garg_items[2], 0x1C, xoff, fade);
    for (i = 0; i < 8; i++) {
        print_n_of_m(i + 4, p_ptr->save.stuff[p_ptr->character].crystals[i + 1], MAX_CRYSTALS[i + 1], xoff, fade);
    }
    switch (panel_fx[plr]) {
    case 0:
        panel_fx_timer[plr] += SWIRL_RATE * (u32)vb_elapsed_ctl;
        if (panel_fx_timer[plr] >= 120) {
            panel_fx[plr] = 1;
        }
        break;
    case 1:
        break;
    case 2:
        panel_fx_timer[plr] += SWIRL_RATE * (u32)vb_elapsed_ctl;
        if (panel_fx_timer[plr] >= 15) {
            done = 1;
        }
        break;
    }
    if (panel_fx[plr] != 2) {
        MBNewTempBlit(button_x_tex, xoff + 0x10, 0x118, 0x10, 0x10);
        DrawGlowText(0.5f, xoff + 0x28, 0x118, "Continue");
    }
    DrawTextScaled(-(xoff + 0x40), 8, 6, 0, 0.45f, "Inv");
    return done;
}

void init_inventory_panel(s32 i) {
    panel_fx[i] = 0;
    panel_fx_timer[i] = 0;
    panel_blits[i][0] = NULL;
    inv_blits[i][0] = NULL;
}

void end_inventory_panel(s32 i) {
    panel_fx[i] = 2;
    panel_fx_timer[i] = 0;
}

/* Removes and clears the blits of one channel's row. */
static inline void nuke_blits(void **blits, s32 cnt) {
    s32 i;

    for (i = 0; i < cnt; i++, blits++) {
        if (*blits != NULL) {
            MBRemoveBlit(*blits);
        }
        *blits = NULL;
    }
}

void remove_inventory_panel(s32 i) {
    nuke_blits(panel_blits[i], 4);
    nuke_blits(inv_blits[i], 12);
    nuke_blits(quest_blits[i], 12);
    nuke_blits(shard_blits[i], 9);
}

static inline BOOL FireScrollActiveCopy(void) {
    if (fire_image[0] != 0) {
        return TRUE;
    }
    return FALSE;
}

static inline void init_inventory_panelCopy(s32 i) {
    void *(*tex)[4] = panel_blits;
    void *(*icon)[12] = inv_blits;

    panel_fx[i] = 0;
    panel_fx_timer[i] = 0;
    tex[i][0] = NULL;
    icon[i][0] = NULL;
}

static void init_panel_blits(s32 plr) {
    s32 j;
    char name[2];
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
#endif

    init_inventory_panelCopy(plr);
    if (panel_blits[plr][0] == NULL) {
        for (j = 0; j < 4; j++) {
            if (j == 2 || j == 3) {
                name[0] = 0;
            } else {
#ifdef PLATFORM_PC
                name[0] = (plr & 3) + '1'; /* the disc has four sets of panels */
#else
                name[0] = plr + '1';
#endif
                name[1] = 0;
            }
            panel_blits[plr][j] = disp_piece(&Panel_Pieces[j], plr * 0x80, name);
        }
    }
}

void draw_fullscreen_inventory(void) {
    s32 i;

    if (!FireScrollActiveCopy()) {
        if (full_screen_inventory_up == 0) {
            for (i = 0; i < MAX_PLAYERS; i++) {
                init_panel_blits(i);
            }
        }
        for (i = 0; i < MAX_PLAYERS; i++) {
            draw_inventory_panel(i);
        }
        full_screen_inventory_up = 1;
    }
}

static inline s32 draw_panels(void) {
    s32 i;
    s32 ok = 1;

    for (i = 0; i < MAX_PLAYERS; i++) {
        if (draw_inventory_panel(i) == 0) {
            ok = 0;
        }
    }
    return ok;
}

void end_fullscreen_inventory(void) {
    s32 i;
    s32 done = 0;

    for (i = 0; i < MAX_PLAYERS; i++) {
        panel_fx[i] = 2;
        panel_fx_timer[i] = 0;
    }
    while (!done) {
        serve_busy(-1);
        ClockOncePerFrame();
        AudioQueUpdate();
        done = draw_panels();
#ifdef PLATFORM_PC
        PC_KEEP_HUD();   /* a scroll or the inventory over play: the panels keep their UI Scale */
#endif
        MBEndFrame();
    }
    for (i = 0; i < MAX_PLAYERS; i++) {
        panel_fx[i] = 2;
        panel_fx_timer[i] = 0;
    }
    full_screen_inventory_up = 0;
    LoadVU1GameLogic();
}

/* needs dont_inline on: stops ScreenSaverUpdateWeap and ScreenSaverStart from inlining ScreenSaverStartWeap ; no pragma-free source found */
#pragma dont_inline on
static void ScreenSaverStartWeap(s32 idx) {
    ssave_weap[idx].node = (void *)MBNewNode(saverroot, 0, 0);
    ssave_weap[idx].anim.root = AtreeInit(AtreeMatch(powerup_anim, ssave_desc[idx], 0), &ssave_weap[idx].anim, 0, 0);
    if (ssave_weap[idx].anim.root != NULL && ssave_weap[idx].anim.root->node != NULL) {
        MBNodeSetParent(ssave_weap[idx].anim.root->node, ssave_weap[idx].node);
    }
    ssave_weap[idx].pos.x = ssave_initpos[idx].x;
    ssave_weap[idx].pos.y = ssave_initpos[idx].y;
    ssave_weap[idx].pos.z = ssave_initpos[idx].z;
    ssave_weap[idx].vel.x = ssave_initdir[idx].x;
    ssave_weap[idx].vel.y = ssave_initdir[idx].y;
    ssave_weap[idx].vel.z = ssave_initdir[idx].z;
    ssave_weap[idx].pos_w = 0.0f;
    ssave_weap[idx].dir_w = 0.0f;
}
#pragma dont_inline reset

/* Xbox MESSAGE.OBJ ScreenSaverEndWeap(idx): frees a weapon's animation and
 * node. */
static inline void ScreenSaverEndWeap(s32 idx) {
    AtreeDelete(&ssave_weap[idx].anim);
    ssave_weap[idx].node = (void *)MBRemoveNode(ssave_weap[idx].node, 1);
}

/* Xbox MESSAGE.OBJ ScreenSaverResetWeap(idx): back to the start position,
 * a random delay and lifetime, weapon freed. */
static inline void ScreenSaverResetWeap(s32 idx) {
    ssave_weap[idx].pos.x = ssave_initpos[idx].x;
    ssave_weap[idx].pos.y = ssave_initpos[idx].y;
    ssave_weap[idx].pos.z = ssave_initpos[idx].z;
    ssave_weap[idx].timer = 0;
    ssave_weap[idx].period = (s32)(60.0 * (ssave_delay * (0.5 + Random(1.0f)))) + 1;
    ssave_weap[idx].endtime = (s32)(60.0 * (ssave_endtime * (0.5 + Random(1.0f))));
    ScreenSaverEndWeap(idx);
}

static inline void wrapAngle(f32 *a) {
    *a = *a > 3.141592654 ? *a - 6.283185308 : *a <= -3.141592654 ? 6.283185308 + *a : *a;
}

static inline f32 getAngle(s32 idx) {
    return ssave_weap[idx].angle;
}

static void ScreenSaverUpdateWeap(s32 idx) {
    f32 tmat[4][4];
    f32 v[8];
    f32 unused[2];
    f32 spf;
    f32 speed;
    f32 s;
    s32 side;
    s32 period;

    spf = (f32)(u32)vb_elapsed_ctl / 30.0;
    speed = spf * ssave_speed;
    ssave_weap[idx].timer += vb_elapsed_ctl;
    if (ssave_weap[idx].timer < (period = ssave_weap[idx].period)) {
        return;
    }
    if (period > 0) {
        if (ssave_weap[idx].node == NULL) {
            ScreenSaverStartWeap(idx);
        }
        ssave_weap[idx].pos.x = ssave_initpos[idx].x;
        ssave_weap[idx].pos.y = ssave_initpos[idx].y;
        ssave_weap[idx].pos.z = ssave_initpos[idx].z;
        ssave_weap[idx].vel.x = ssave_initdir[idx].x;
        ssave_weap[idx].vel.y = ssave_initdir[idx].y;
        ssave_weap[idx].vel.z = ssave_initdir[idx].z;
        NormalVector((f32 *)&ssave_weap[idx].vel);
        ssave_weap[idx].angle = 0.0f;
        ssave_weap[idx].onscreen = 0;
        ssave_weap[idx].speed = ssave_speed * (0.9 + Random(0.2f));
        ssave_weap[idx].dpitch = ssave_dpitch * (0.9 + Random(0.2f));
        ssave_weap[idx].period = 0;
        MBTreeClearFlags(ssave_weap[idx].node, 2, 0);
    }
    ssave_weap[idx].pos.x = ssave_weap[idx].pos.x + speed * ssave_weap[idx].vel.x;
    ssave_weap[idx].pos.y = ssave_weap[idx].pos.y + speed * ssave_weap[idx].vel.y;
    ssave_weap[idx].pos.z = ssave_weap[idx].pos.z + speed * ssave_weap[idx].vel.z;
    ssave_weap[idx].angle += -ssave_dpitch * spf;
    wrapAngle(&ssave_weap[idx].angle);
    CreateDirMatrix((f32 *)tmat, (f32 *)&ssave_weap[idx].vel, 0);
    PitchMat3((f32 *)tmat, getAngle(idx));
    MulMat3((f32 *)tmat, MboxWinPtr->worldcammat.mat, (f32 *)ssave_weap[idx].node);
    MulVec4Mat4((f32 *)&ssave_weap[idx].pos, v, MboxWinPtr->worldcammat.mat);
    if (ssave_weap[idx].pos.z > ssave_max_z) {
        side = 5;
    } else if (ssave_weap[idx].pos.z < ssave_min_z) {
        side = 6;
    } else {
        side = MBWorldSphereClip(v, -1.0f);
    }
    if (ssave_weap[idx].onscreen > 0) {
        switch (side) {
        case 1:
            ssave_weap[idx].vel.x = 0.5 + Random(0.5f);
            s = ssave_rand;
            ssave_weap[idx].vel.y += s * Random(2.0f) + -s;
            break;
        case 2:
            ssave_weap[idx].vel.x = -(0.5 + Random(0.5f));
            s = ssave_rand;
            ssave_weap[idx].vel.y += s * Random(2.0f) + -s;
            break;
        case 3:
            ssave_weap[idx].vel.y = -(0.5 + Random(0.5f));
            s = ssave_rand;
            ssave_weap[idx].vel.x += s * Random(2.0f) + -s;
            break;
        case 4:
            ssave_weap[idx].vel.y = 0.5 + Random(0.5f);
            s = ssave_rand;
            ssave_weap[idx].vel.x += s * Random(2.0f) + -s;
            break;
        case 5:
            ssave_weap[idx].vel.z = -(0.5 + Random(0.5f));
            if (ssave_weap[idx].timer > ssave_weap[idx].endtime) {
                ScreenSaverResetWeap(idx);
                return;
            }
            break;
        case 6:
            ssave_weap[idx].vel.z = 0.5 + Random(0.5f);
            break;
        }
        if (side != 0) {
            NormalVector((f32 *)&ssave_weap[idx].vel);
            ssave_weap[idx].onscreen = -10;
        }
    } else if (ssave_weap[idx].onscreen < 0) {
        ssave_weap[idx].onscreen = vb_elapsed_ctl;
    } else if (side == 0) {
        ssave_weap[idx].onscreen = 1;
    }
    ssave_weap[idx].node->mat[3][0] = v[0];
    ssave_weap[idx].node->mat[3][1] = v[1];
    ssave_weap[idx].node->mat[3][2] = v[2];
    AnimateATree(&ssave_weap[idx].anim, 0, 0);
}

static void ScreenSaverStart(void) {
    mbnode *p;
    s32 i;
    f64 b;
    f64 a;

    AudioStopAll();
    AudioStreamStop();
    old_optmenu_active = optmenu_active;
    optmenu_active = 100;
    for (p = MBNodeHead; p != NULL; p = p->next) {
        if (p->type != 7 && p->type != 9 && p != MBPsysDeletedNodes) {
            MBTreeSetFlags(p, 2, 0);
        }
    }
    saverroot = MBNewNode(0, 0, 0);
    MBNodeOrder(MBNodeHead, saverroot);
    a = 0.5;
    b = 60.0;
    for (i = 0; i < 4; i++) {
        s32 r;
        ScreenSaverStartWeap(i);
        /* ScreenSaverResetWeap(i) written out with the constants in a and b:
         * the call changes the code. */
        ssave_weap[i].pos.x = ssave_initpos[i].x;
        ssave_weap[i].pos.y = ssave_initpos[i].y;
        ssave_weap[i].pos.z = ssave_initpos[i].z;
        ssave_weap[i].timer = 0;
        ssave_weap[i].period = (s32)(b * (ssave_delay * (a + Random(1.0f)))) + 1;
        ssave_weap[i].endtime = (s32)(b * (ssave_endtime * (a + Random(1.0f))));
        ScreenSaverEndWeap(i);
        r = i * 30 + RandInt(15);
        ssave_weap[i].period = r + 1;
    }
}

static void ScreenSaverEnd(void) {
    mbnode *p;
    s32 i;

    for (i = 0; i < 4; i++) {
        ScreenSaverEndWeap(i);
    }
    MBRemoveNode(saverroot, 1);
    for (p = MBNodeHead; p != NULL; p = p->next) {
        MBTreeClearFlags(p, 2, 0);
    }
    ClearAllPlayerControls(-2);
    optmenu_active = old_optmenu_active;
    switch (game_mode) {
    case MG_SHOP:
        ShopMusicStart();
        break;
    case MG_PLAYER_SELECT:
        AudioSelect(1);
        break;
    }
}

/* Xbox MESSAGE.OBJ ScreenSaverUpdate(): texture animation, then moves the
 * four weapons. */
static inline void ScreenSaverUpdate(void) {
    s32 i;

    if (powerup_anim != NULL) {
        DoTexMods(powerup_anim);
    }
    for (i = 0; i < 4; i++) {
        ScreenSaverUpdateWeap(i);
    }
}

void ScreenSaver(void) {
    s32 mode = game_mode;
    s32 changed = 0;
    s32 i;

    if ((mode & 0x8000) || mode == MG_GAMEMOVIE || mode == MG_ENDING || LoadGauntWorldDone(0, 0) == 0) {
        saver_timer = 0;
        return;
    }
    saver_timer += vb_elapsed_ctl;
    for (i = 0; i < MAX_PLAYERS; i++) {
        if (saver_levels[i] != PlayerControl[i].levels) {
            saver_timer = 0;
        }
    }
    if (AuxLevels & 0x100000000ULL) {
        saver_timer = 36000;
    }
    if (saver_timer < 36000) {
        for (i = 0; i < MAX_PLAYERS; i++) {
            saver_levels[i] = PlayerControl[i].levels;
        }
        return;
    }
    ScreenSaverStart();
    while (changed == 0) {
        serve_busy(-1);
        ClockOncePerFrame();
        ScreenSaverUpdate();
        PlayerControls();
        for (i = 0; i < MAX_PLAYERS; i++) {
            if (PlayerControl[i].levels != saver_levels[i]) {
                changed = 1;
            }
        }
        MBEndFrame();
    }
    ScreenSaverEnd();
    saver_timer = 0;
}

/* Xbox MESSAGE.OBJ EmergencyMessageBox (0x306) and EmergencyDialogBox (0x336) follow
 * ScreenSaver; this unit is emitted reversed, and these two (0x31C, 0x330) follow it the same
 * way. This one shows the disc-error text (fakelib.c); the next takes option lines and the
 * selected index (memcard.c prompts). */
void EmergencyMessageBox(char *msg) {
    char *mstrp[17];
    u8 pad44[48];
    PBGLOBAL *g;
    s32 oldpaused;
    void *scrollblit;
    PBMODELINFO *hdr;
    s32 max;
    s32 i;
    s32 wmax;
    s32 last_saveblit_state;
    s32 boxw;
    s32 boxh;
    s32 x;
    s32 y;
    s32 w;
    f32 sA;
    f32 sB;

    gDiskErrorShown = 1;
    g = (PBGLOBAL *)((u8 *)pbg);
    oldpaused = paused;
    scrollblit = 0;
    gMsgBoxShown = 1;
    last_saveblit_state = MBKeepTempBlits;
    hdr = 0;
    sA = 0.9f;
    sB = 1.0f;
    sysResetService();
    sndTestStopAll();
    vibrators_off();
    paused = 1;
    messagebox_state++;
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(messagebox_state - 1);
    MBKeepTempBlits = 0;
    if (pbg != 0) {
        if (g->model_p != 0) {
            hdr = g->model_p->info;
        }
    }
    {
        void *BackDrop;

        if (hdr != 0 && hdr->unready == 0 && strcmp(model_name[0], "static") == 0) {
            scrollblit = MBOX_NewBlit(gScrollMsgScrollImg, 0, 0);
        } else {
            BackDrop = MBNewTempQuad();
        }
        if (fonts[6] != NULL) {
            gScrollMsgFont = 6;
            gScrollMsgScale = 0.5f;
        } else {
            gScrollMsgFont = 0;
            gScrollMsgScale = 1.3f;
        }
        max = FixMLineText(msg, gTextWorkBuf, mstrp);
        wmax = 0;
        for (i = 0; i < max; i++) {
            char *line = mstrp[i];
            s32 font = gScrollMsgFont;

            w = FontStringWidth(line, font, gScrollMsgScale);
            if (w > wmax) {
                wmax = w;
            }
        }
        boxw = wmax + 96;
        wmax = FontHeight(gScrollMsgFont, gScrollMsgScale);
        boxh = (wmax + 4) * TextMLines(msg) + 60;
        if (boxw < 256) {
            boxw = 256;
        } else if (boxw > 512) {
            boxw = 512;
        }
        x = 256 - boxw / 2;
        y = 160 - boxh / 2;
        if (scrollblit != 0) {
            MBBlitSetSize(scrollblit, boxw, boxh);
            MBBlitSetPos(scrollblit, x, y, sA);
        } else {
            MBBlitSetSize(BackDrop, boxw, boxh);
            MBBlitSetPos(BackDrop, x, y, sA);
            MBBlitSetColor(BackDrop, -1);
        }
    }
    y += 32;
    strcpy(gTextFormatBuf, msg);
    for (i = 0; i < max; i++) {
        s32 font = gScrollMsgFont;

        DrawTextSub(-256, y, font, gScrollMsgScale, 0x160C03, sA, mstrp[i]);
        y += wmax;
    }
    {
        void *fade = MBNewTempBlit(TextureWhite, 0, 0, 640, 480);

        MBBlitSetSize(fade, 640, 480);
        MBBlitSetPos(fade, 0, 0, sB);
        MBBlitSetColor(fade, 0xFF000000);
    }
    MBEndFrame();
    if (scrollblit != 0) {
        MBRemoveBlit(scrollblit);
    }
    MBUnlockMessages(messagebox_state - 1);
    paused = oldpaused;
    messagebox_state--;
    MBKeepTempBlits = last_saveblit_state;
}

void EmergencyDialogBox(char *pMsg, char **pChoices, s32 nChoices, s32 iCurChoice) {
    s32 boxW;
    s32 oldpaused;
    s32 boxH;
    PBGLOBAL *win;
    s32 i;
    void *scrollblit = 0;
    char *mstrp[16];
    s32 y;
    s32 widest;
    PBMODELINFO *extra = 0;
    u8 pad[48];
    void *BackDrop;
    s32 x;
    s32 lineH;
    s32 max;
#ifdef PLATFORM_PC
    extern s32 pc_autosaving; /* player.c */
    if (pc_autosaving && pChoices == NULL) {
        return;   /* an autosave shows no notice; a question (a card error) still comes up */
    }
#endif

    win = (PBGLOBAL *)((u8 *)pbg);
    gDiskErrorShown = 1;
    oldpaused = paused;
    gMsgBoxShown = 1;
    sysResetService();
    vibrators_off();
    paused = 1;
    messagebox_state++;
    DoHelp();
    MBHideMarkedMessages();
    MBLockMessages(messagebox_state - 1);

    if (pbg != 0 && win->model_p != 0) {
        extra = win->model_p->info;
    }
    if (extra != 0 && extra->unready == 0 && strcmp(model_name[0], "static") == 0) {
        scrollblit = MBOX_NewBlit(gMemCardMsgScrollImg, 0, 0);
    } else {
        BackDrop = MBNewTempQuad();
    }

    if (fonts[6] != NULL) {
        gMemCardMsgFont = 6;
        gMemCardMsgScale = 0.5f;
    } else {
        gMemCardMsgFont = 0;
        gMemCardMsgScale = 1.3f;
    }

    max = FixMLineText(pMsg, gTextWorkBuf, mstrp);
    widest = 0;
    for (i = 0; i < max; i++) {
        char *line = mstrp[i];
        s32 font = gMemCardMsgFont;
        s32 w = FontStringWidth(line, font, gMemCardMsgScale);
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
        s32 n = nChoices + TextMLines(pMsg);
        boxH = (lineH + 6) * n + 60;
    }
    if (boxW < 256) {
        boxW = 256;
    } else if (boxW > 512) {
        boxW = 512;
    }
    x = 256 - (boxW / 2);
    y = 160 - (boxH / 2);

    if (scrollblit != 0) {
        MBBlitSetSize(scrollblit, boxW, boxH);
        MBBlitSetPos(scrollblit, x, y, 1.0f);
    } else {
        MBBlitSetSize(BackDrop, boxW, boxH);
        MBBlitSetPos(BackDrop, x, y, 1.0f);
        MBBlitSetColor(BackDrop, -1);
    }

    y += 32;
    strcpy(gTextFormatBuf, pMsg);
    for (i = 0; i < max; i++) {
        DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0x160C03, 1.0f, mstrp[i]);
        y += lineH;
    }
    y += 3;
    for (i = 0; i < nChoices; i++) {
        if (i == iCurChoice) {
            DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0xFFFFFF, 1.0f, pChoices[i]);
        } else {
            DrawTextSub(-256, y, gMemCardMsgFont, gMemCardMsgScale, 0x160C03, 1.0f, pChoices[i]);
        }
        y += lineH;
    }

    MBEndFrame();
    if (scrollblit != 0) {
        MBRemoveBlit(scrollblit);
    }
    MBUnlockMessages(messagebox_state - 1);
    paused = oldpaused;
    messagebox_state--;
}

