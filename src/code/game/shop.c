/* code/game/shop.c: the between-levels shop (Xbox SHOP.OBJ), .text
 * 0x800988A4..0x8009C32C. GC lays its functions out in about the reverse of
 * the Xbox order; the three small helpers at the end correspond to the first
 * Xbox SHOP.OBJ functions. Players are typed through code/game/player.h. */
#include "common.h"
#ifdef PLATFORM_PC
#include "../../../port/host/menu_pc.h"
#include "../../../port/host/cols.h"
#include "../../../port/host/net_game.h"
/* a left click over this player's quarter of the screen, for the shop's "press A to continue" pages */
static s32 pc_shop_click(s32 player) {
    const PcMouse* m;
    pc_menu_owns_mouse();
    m = pc_mouse();
    return m->lclick && m->inside && m->x >= player * 128 && m->x < player * 128 + 128;
}
#endif
#include "code/game/shop.h"
#include "code/game/controls.h"
#include "code/game/player.h"
#include "game/leveldata.h"
#include "code/mb/ml_error.h"
#include "code/mb/ml_fmath.h"
#include "code/mb/ml_mem.h"
#include "code/mb/mb_model.h"
#include "code/mb/mb_font.h"
#include "code/mb/mb_blit.h"
#include "code/game/audio.h"
#include "code/game/sounds.h"
#include "code/game/tower.h"
#include "code/game/gauntworld.h"
#include "code/game/psfx.h"
#include "code/game/clock.h"
#include "code/game/btext.h"
#include "code/game/message.h"
#include "code/game/menu.h"
#include "code/game/select.h"
#include "code/game/gamemain.h"
#include "code/game/gamedefs.h"
#include "code/mb/vsprintf.h"


/* Defined at the end of this file. */
s32 item_is_powerup(void *item);
s32 player_owns_item(s32 player, void *item);
/* This file. */
s32 do_shop(void);
s32 shop_show_final_stats(Player *pp);
s32 shop_show_lv(Player *pp, s32 arg);
s32 show_gold(s32 player);
s32 show_piles(s32 player);
void init_piles(s32 player);
void shop_setup(void);
void init_shop(s32 frommenu);
s32 do_shopping(s32 player);
s32 write_shop_menu(s32 player, s32 speed);
void calc_shop_ypos(s32 player);
void ShopLoadData(void);
s32 player_can_buy_item(s32 player, ShopItem *item);

/* .sdata 0x80343E00-0x80343E18 */
s32 shop_dim_dy = 0x40;
s32 shop_topy = 0x48;
#ifdef PLATFORM_PC
s32 shop_boty = 0xBC;   /* the list stands higher than on the GameCube: the button prompts are under it */
#define SHOP_FADE_Y (shop_boty + 0x10)   /* items below this fade out */
#else
s32 shop_boty = 0xE0;
#define SHOP_FADE_Y shop_boty
#endif
s32 PILE_TOPY = 0x70;
s32 PILE_BOTY = 0x140;
s32 PILE_MINY = 0x14;

/* .sbss 0x80344C00-0x80344C20 */
/* (MWCC lays uninitialised globals out in reverse definition order.) */
s32 skip_shop;
ShopItem *shop_itemtab;  /* shop item table */
s32 ITEMTAB_NUM;
s32 shop_from_menu;
s32 shop_did_setup;
s32 shop_minprice;
s32 buyvoice;

/* .bss 0x802897D0-0x8028B5D0. Functions reach these per-player arrays from
 * cursor_y's address plus an offset; tbuf (PS2 shop.c name, same position) is never used, but its
 * 0x40 bytes keep the later arrays at their offsets. */
static s32 cursor_y[MAX_PLAYERS];
static s32 top_y[MAX_PLAYERS];
static s32 curfreeze[MAX_PLAYERS];
static s32 scroll_flag[MAX_PLAYERS];
static s32 last_available[MAX_PLAYERS];
static s32 pile_maxy[MAX_PLAYERS][3];
static s32 pile_cury[MAX_PLAYERS][3];
static s32 pile_val[MAX_PLAYERS][3];
static s32 pile_type[MAX_PLAYERS][3];
static u8 tbuf[0x40];
static s32 player_shop_state[MAX_PLAYERS][0xC0];
static s32 shopitem_ypos[MAX_PLAYERS][0x40];
static s32 skipitem_flag[MAX_PLAYERS][0x40];
static s32 highlight_timer[MAX_PLAYERS][0x40];
static void *shop_item_blits[MAX_PLAYERS][0x40];
static sptr shop_misc_blits[MAX_PLAYERS][6];
static sptr shop_bg[MAX_PLAYERS][5];


/* The first part name doubles as the .rodata base the functions index. */
const char sShpGold[12] = "SHP_GOLD";
#ifdef PLATFORM_PC
extern const char sShopText[0x98];
#endif
ShopMisc shop_misctab[6] = {
    { (char *)sShpGold, 0, 0x140, -10 },
    { "SHP_BONES", 0, 0x140, -10 },
    { "SHP_EXP", 0, 0x140, -10 },
    { "SHOP_SCROLL_1", 0, 0, -20 },
    { "SHOP_SCROLL_2", 0, 0x100, -20 },
    { "S2_BORDER", 0, 0x100, -40 },
};
#ifdef PLATFORM_PC
s32 shop_lx[MAX_PLAYERS] = { 0, 0x80, 0x100, 0x180, 0x200, 0x280, 0x300, 0x380 };
s32 shop_cx[MAX_PLAYERS] = { 0x40, 0xC0, 0x140, 0x1C0, 0x240, 0x2C0, 0x340, 0x3C0 };
s32 shop_rx[MAX_PLAYERS] = { 0x7A, 0xFA, 0x17A, 0x1FA, 0x27A, 0x2FA, 0x37A, 0x3FA };
char *pcol[7] = { "YEL", "BLU", "RED", "GRE", "Gold", "Kills", "Exp." };
#else
s32 shop_lx[4] = { 0, 0x80, 0x100, 0x180 };
s32 shop_cx[4] = { 0x40, 0xC0, 0x140, 0x1C0 };
s32 shop_rx[4] = { 0x7A, 0xFA, 0x17A, 0x1FA };
char *pcol[7] = { "YEL", "BLU", "RED", "GRE", "Gold", "Kills", "Exp." };
#endif
s32 pile_ypos[4] = { 0x20, 0x34, 0x48, 0x5C };
ShopPair shop_powerup_map[64] = { {0,0}, {0,0}, {0x5,0x200000}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0x6,0x20000}, {0x9,0x80}, {0x5,0x20000000}, {0x5,0x80000}, {0x5,0x10000000}, {0x6,0x400000}, {0x6,0x200000}, {0,0}, {0,0}, {0x9,0x1}, {0,0}, {0x5,0x1}, {0x5,0x2}, {0x5,0x3}, {0x5,0x4}, {0x5,0x100000}, {0x9,0x10}, {0x9,0x40}, {0x9,0x20}, {0x9,0x10000}, {0,0}, {0x9,0x4}, {0x6,0x10000}, {0x9,0x2}, {0x6,0x2008}, {0x5,0x400000}, {0x6,0x80000}, {0x9,0x200000}, {0x9,0x400000}, {0x9,0x100000}, {0x9,0x8} };


#define shop_misc_blits ((void *(*)[6])shop_misc_blits)

static inline void hide_piles(s32 i) {
    void **spr = shop_misc_blits[i];
    if (spr[0] != NULL) {
        MBBlitSetHide(spr[0], 1);
    }
    if (spr[1] != NULL) {
        MBBlitSetHide(spr[1], 1);
    }
    if (spr[2] != NULL) {
        MBBlitSetHide(spr[2], 1);
    }
}

static inline void init_show_gold(s32 i) {
    Player *pl = &players[i];
    s32 k;
    for (k = 0; k < 3; k++) {
        if (pile_type[i][k] == 0) {
            break;
        }
    }
    pile_cury[i][k] = pile_maxy[i][k];
    pile_maxy[i][k] = pl->gold;
}

/* Xbox/PS2 SHOP.OBJ draw_shop_screen (no GC symbol; PS2 do_shop calls it in state 6); inlined. */
static inline void draw_shop_screen(Player *pp) {
    if (pp->state == 1 || pp->state == 5) {
        s32 k;
        MBBlitSetHide(shop_misc_blits[pp->index][3], 0);
        MBBlitSetHide(shop_misc_blits[pp->index][4], 0);
        for (k = 0; k < ITEMTAB_NUM; k++) {
            if (shop_item_blits[pp->index][k] != NULL) {
                MBBlitSetHide(shop_item_blits[pp->index][k], 1);
            }
        }
    }
}

static inline void remove_shop_player_blits(s32 i) {
    u32 j;
    s32 k;
    void **spr = shop_misc_blits[i];
    void **objs;
    for (j = 0; j < 6; j++) {
        if (spr[j] != NULL) {
            MBRemoveBlit(spr[j]);
            spr[j] = NULL;
        }
    }
    objs = shop_item_blits[i];
    for (k = 0; k < ITEMTAB_NUM; k++) {
        if (objs[k] != NULL) {
            MBRemoveBlit(objs[k]);
            objs[k] = NULL;
        }
    }
}


#ifdef PLATFORM_PC
/* the column of a hero of another PC: it shows the page their owner is on; what they buy stays between them and the shop */
static void pc_shop_follow(s32 i, Player *p) {
    s32 page = net_shop_page(i);
    char *what = NULL;
    if (page > p->shop_x) {
        if (p->shop_x == 0) {
            init_piles(i);
        }
        if (page >= 4) {
            hide_piles(i);
        }
        if (p->shop_x == 0 || page >= 4) {
            p->shop_sub = 0;
        }
        p->shop_x = page;
    }
    page = p->shop_x;
    if (page == 0) {
        what = "is on the way";
    } else if (page < 4) {
        show_piles(i);
    } else if (page == 4) {
        shop_show_lv(p, 0);
    } else if (page < 8) {
        what = "is shopping";
    } else if (page == 8) {
        shop_show_lv(p, 1);
    } else if (page < 13) {
        what = "checks items";
    } else if (page == 0x14) {
        shop_show_final_stats(p);
    } else {
        what = "is ready";
        p->state = 5;
    }
    if (what != NULL) {
        DrawGlowText(0.6f, -shop_cx[i], 0x90, (char *)net_hero_name(i));
        DrawGlowText(0.45f, -shop_cx[i], 0xA8, what);
    }
}

static void pc_shop_column_gone(s32 i) {
    if (shop_misc_blits[i][0] != NULL) {
        remove_shop_player_blits(i);
        if (shop_bg[i][4] != 0) {
            MBBlitSetHide((MBBlit *)shop_bg[i][4], 1);
        }
    }
}
#endif

s32 do_shop(void) {
    s32 done;
    s32 unused; // keeps done at 0xC(r1)
    Player *p;
    s32 i;
    s32 ret = 1;
    s32 aud = 0;
    s32 ok = SelectLoadDone();
#ifdef PLATFORM_PC
    PC_COLS(PC_COLS_SCREEN);
    pc_menu_owns_mouse();   /* also while it loads: the click that chose Inventory in the menu, still held, was the bound
                               attack button then, and closed the page as soon as it opened */
#endif

    if (ok != 0 && shop_did_setup == 0) {
        shop_setup();
    }
    WritePlayerInfo(-1);
    if (ok == 0) {
        TransitionBlitShow(0);
        {
#ifdef PLATFORM_PC
    PC_COLS(0);
#endif
        DrawGlowText(1.0f, 0x154, 0x104, sShopText);
        }
        return 0;
    }
    if (skip_shop == 0) {
        TransitionBlitHide();
        if (paused != 0 || menu_on != 0) {
            ret = 0;
        } else {
            for (i = 0, p = players; i < MAX_PLAYERS; i++, p++) {
#ifdef PLATFORM_PC
                if (net_remote(i)) {
                    if (p->state == 1 || p->state == 5) {
                        pc_shop_follow(i, p);
                    } else {
                        pc_shop_column_gone(i);
                    }
                    continue;
                }
                if (p->state == 0) {
                    int pc_join_waiting(int port);
                    pc_shop_column_gone(i);
                    if (pc_join_waiting(i)) {
                        static char who[MAX_PLAYERS][12];
                        sprintf(who[i], "Player %d", (int)i + 1);
                        DrawGlowText(0.6f, -shop_cx[i], 0x90, who[i]);
                        DrawGlowText(0.45f, -shop_cx[i], 0xA8, "joins after");
                        DrawGlowText(0.45f, -shop_cx[i], 0xB8, shop_from_menu == 2 ? "this page" : "the shop");
                    }
                }
#endif
                if (p->state == 1 || p->state == 5) {
                    done = FALSE;
                    LoadPlyrData(i, p->character, 0);
                    switch (p->shop_x) {
                    case 0:
                        top_y[i] = 0;
                        cursor_y[i] = 0;
                        curfreeze[i] = 0;
                        init_piles(i);
                        p->shop_sub = 0;
                        p->shop_dfight = 0.0f;
                        p->shop_darmor = 0.0f;
                        p->shop_dmagic = 0.0f;
                        p->shop_dspeed = 0.0f;
                        if (shop_from_menu != 0) {
                            hide_piles(i);
                            init_show_gold(i);
                            p->shop_x = 6;
                        } else {
                            p->shop_x++;
                        }
                        break;
                    case 1:
                    case 2:
                    case 3:
                        if (show_piles(i) == 0) {
#ifdef PLATFORM_PC
                            if (PlayerControl[p->index].edges & 0x2000000 || pc_shop_click(p->index)) {
#else
                            if (PlayerControl[p->index].edges & 0x2000000) {
#endif
                                AudioCursorSelect();
                                hide_piles(i);
                                p->shop_x = 4;
                                p->shop_sub = 0;
                            }
                        } else {
                            aud = TRUE;
                        }
                        break;
                    case 4:
                        if (shop_show_lv(p, 0) != 0) {
                            if (LastWorldPlayed == 8 && LastLevelPlayed == 3) {
                                p->shop_x = 0x14;
                            } else {
                                p->shop_x++;
                            }
                        }
                        break;
                    case 5:
                        init_show_gold(i);
                        p->shop_x++;
                        break;
                    case 6:
                        if (shop_from_menu == 2) {
                            remove_shop_player_blits(i);
                            p->shop_x = 9;
                            break;
                        }
                        draw_shop_screen(p);
                        p->shop_x++;
                        /* fallthrough */
                    case 7:
                        show_gold(i);
                        if (do_shopping(i) != 0) {
                            remove_shop_player_blits(i);
                            p->shop_x++;
                        }
                        break;
                    case 8:
                        if (shop_show_lv(p, 1) != 0) {
                            p->shop_x++;
                        }
                        break;
                    case 9:
                        if (shop_from_menu == 1) {
                            p->shop_x = 0x64;
                        } else {
                            init_inventory_panel(i);
                            AudioTowerFX(2);
                            p->shop_x++;
                        }
                        break;
                    case 10:
                        draw_inventory_panel(i);
#ifdef PLATFORM_PC
                        if (PlayerControl[i].edges & 0x2000000 || pc_shop_click(i)) {
#else
                        if (PlayerControl[i].edges & 0x2000000) {
#endif
                            AudioCursorSelect();
                            end_inventory_panel(i);
                            p->shop_x++;
                        }
                        break;
                    case 11:
                        if (draw_inventory_panel(i) != 0) {
                            remove_inventory_panel(i);
                            p->shop_x++;
                        }
                        break;
                    case 12:
                        p->shop_x = 0x64;
                        break;
                    case 0x14:
                        if (shop_show_final_stats(p) != 0) {
                            p->shop_x++;
                        }
                        break;
                    default:
                        p->shop_x = 0x64;
                    case 0x64:
                        done = TRUE;
                        break;
                    }
                    if (done) {
                        p->state = 5;
                    } else {
                        ret = 0;
                    }
                }
            }
            DoAudioTallySFX(aud);
        }
    }
    if (LoadTowerDone() == 0) {
        if (ret != 0) {
#ifdef PLATFORM_PC
    PC_COLS(0);
#endif
            DrawGlowText(1.0f, 0x154, 0x104, sShopText);
        }
        ret = 0;
    }
    if (AudioStillPlaying(1) != 0) {
        ret = 0;
    }
    if (ret != 0) {
#ifdef PLATFORM_PC
        for (i = 0; i < (s32)(sizeof shop_bg / sizeof shop_bg[0]); i++) {
            if (skip_shop == 0 && net_remote(i)) {
                pc_shop_column_gone(i);
            }
        }
#endif
        ShopMusicEnd();
        if (shop_from_menu == 0) {
            ret = 2;
        }
    }
    return ret;
}
#undef shop_misc_blits




s32 shop_show_final_stats(Player *pp)
{
#ifdef PLATFORM_PC /* the strings are reached as offsets from the start of .rodata (sShpGold); sShopText starts at +0x44 */
    char *str = (char *)sShopText - 0x44;
#else
    char *str = (char *)sShpGold;
#endif
    s32 t;
    s32 left;
    s32 lx = shop_lx[pp->index] + 8;
    s32 done = 0;
    s32 center = shop_cx[pp->index];
    PlayerCharStats *stats;
    f32 scale = 0.48f;
    s32 y;
    char tbuf[0x30];
    f32 ttime;
    s32 days;
    s32 hours;
    s32 mins;

    t = pp->shop_sub & 0xFFFF;
    stats = &pp->save.stats[pp->character];
    if (t < 0xF000) {
        pp->shop_sub += vb_elapsed;
    }
    left = -center;

    y = 0x20;
    DrawGlowText(0.56f, left, y, str + 0x50);
    y += 0x1C;
    if (t > 0x5A && t < 0x96) {
        DrawGlowText(scale, left, y, str + 0x5C);
    } else {
        DrawTextScaled(left, y, 6, 0xFFFFFF, scale, str + 0x5C);
    }
    y += 0x12;
    if (t > 0x5A) {
        sprintf(tbuf, "%d", stats->enemies_killed);
        DrawGlowText(scale, left, y, tbuf);
    }
    y += 0x14;
    if (t > 0x96 && t < 0xD2) {
        DrawGlowText(scale, left, y, str + 0x6C);
        y += 0x12;
        DrawGlowText(scale, left, y, str + 0x78);
    } else {
        DrawTextScaled(left, y, 6, 0xFFFFFF, scale, str + 0x6C);
        y += 0x12;
        DrawTextScaled(left, y, 6, 0xFFFFFF, scale, str + 0x78);
    }
    y += 0x12;
    if (t > 0x96) {
        sprintf(tbuf, "%d", stats->generators_destroyed);
        DrawGlowText(scale, left, y, tbuf);
    }
    y += 0x14;
    if (t > 0xD2 && t < 0x10E) {
        DrawGlowText(scale, left, y, str + 0x84);
    } else {
        DrawTextScaled(left, y, 6, 0xFFFFFF, scale, str + 0x84);
    }
    y += 0x12;
    if (t > 0xD2) {
        sprintf(tbuf, "%d", stats->gold_found);
        DrawGlowText(scale, left, y, tbuf);
    }
    y += 0x14;
    if (t > 0x10E && t < 0x14A) {
        DrawGlowText(scale, left, y, str + 0x90);
    } else {
        DrawTextScaled(left, y, 6, 0xFFFFFF, scale, str + 0x90);
    }
    ttime = stats->total_playtime;
    days = ttime / 5184000.0;
    ttime -= 5184000.0 * (f32)days;
    hours = ttime / 216000.0;
    ttime -= 216000.0 * (f32)hours;
    mins = ttime / 3600.0;
    y += 0x12;
    if (t > 0x10E) {
        sprintf(tbuf, "%d Days", days);
        DrawGlowText(scale, left, y, tbuf);
        y += 0x12;
        sprintf(tbuf, str + 0xA0, hours);
        DrawGlowText(scale, left, y, tbuf);
        y += 0x12;
        sprintf(tbuf, str + 0xAC, mins);
        DrawGlowText(scale, left, y, tbuf);
    }
    if (t >= 0x14A) {
        done = 1;
    }
#ifdef PLATFORM_PC
    if (net_remote(pp->index)) {
        done = 0;   /* only their owner goes on */
    }
#endif
    if (done) {
#ifdef PLATFORM_PC
        if (PlayerControl[pp->index].edges & 0x02000000 || pc_shop_click(pp->index)) {
#else
        if (PlayerControl[pp->index].edges & 0x02000000) {
#endif
            AudioCursorSelect();
            pp->shop_sub = 0;
            return 1;
        }
        MBNewTempBlit(button_x_tex, lx + 8, 0x118, 0x10, 0x10);
        DrawGlowText(0.5f, lx + 0x20, 0x118, str + 0xB8);
    }
    {
        f32 tscale = 0.45f;
        DrawTextScaled(left, 8, 6, 0, tscale, "Stats");
    }
    return 0;
}




s32 shop_show_lv(Player *pp, s32 arg)
{
    char* fmts;
    PlayerSaveAttributes *exps;
    s32 xcol;
    s32 anim;
    s32 lx;
    s32 rx;
    s32 t1;
    s32 done;
    s32 lvl;
    s32 shop_sub;
    s32 chg;
    f32 kScale;
    f32 d[4];
    char tbuf[32];

    kScale = 0.48f;
    exps = &pp->save_backup.atts[pp->character];
#ifdef PLATFORM_PC
    fmts = (char *)sShopText - 0x44;
#else
    fmts = (char *)sShpGold;
#endif
    lx = shop_lx[pp->index] + 8;
    rx = shop_lx[pp->index] + 88;
    xcol = shop_cx[pp->index];
    shop_sub = pp->shop_sub & 0xFFFF;
    done = 0;
    lvl = ExpToLevel(exps->exp);
    if (arg == 0) {
        if (lvl == pp->level) {
            return 1;
        }
        anim = 1;
        t1 = 90;
    } else {
        lvl = pp->level;
        anim = 0;
        t1 = 30;
    }
    if (pp->shop_sub == 0) {
        if (arg == 0) {
            AudioGainedLevel(pp->index, 1);
        }
        pp->shop_sub += 1;
    }
    if (shop_sub < 0xF000) {
        pp->shop_sub += vb_elapsed;
    }
    sprintf(tbuf, fmts + 196, pp->level);
    if (anim != 0) {
        DrawGlowText(0.75f, -xcol, 32, tbuf);
    } else {
        DrawTextScaled(-xcol, 32, 6, 0xFFFFFF, 0.75f, tbuf);
    }
    {
        s32 lv = pp->level;
        s32 tens = lv / 10;
        char* name;
        if (lv == 99) {
            name = GetStringText(21, 0, 0);
        } else if (lv < 10) {
            name = GetStringText(23, pp->character, 0);
        } else {
            name = GetStringListText(0, pp->character, tens >> 1, 0);
        }
        xcol = -xcol;
        DrawTextScaled(xcol, 64, 6, 0xFFFFFF, 0.6f, name);
    }
    {
        s32 oldlv = pp->level;
        pp->level = lvl;
        PlayerUpdateAtts(pp, pp->character, exps);
        d[0] = pp->att_fight - pp->shop_dfight;
        d[1] = pp->att_armor - pp->shop_darmor;
        d[2] = pp->att_magic - pp->shop_dmagic;
        d[3] = pp->att_speed - pp->shop_dspeed;
        pp->level = oldlv;
        PlayerUpdateAtts(pp, pp->character, 0);
    }
    chg = (d[0] != pp->att_fight);
    if (d[0] != pp->att_fight && shop_sub > t1 && shop_sub < t1 + 60) {
        DrawGlowText(kScale, lx, 96, fmts + 208);
    } else {
        DrawTextScaled(lx, 96, 6, 0xFFFFFF, kScale, fmts + 208);
    }
    if (chg != 0 && shop_sub > t1) {
        sprintf(tbuf, "%d", (s32)pp->att_fight);
        DrawGlowText(kScale, rx, 96, tbuf);
    } else {
        sprintf(tbuf, "%d", (s32)d[0]);
        DrawTextScaled(rx, 96, 6, 0xFFFFFF, kScale, tbuf);
    }
    if (chg != 0) {
        t1 += 60;
    }
    chg = (d[1] != pp->att_armor);
    if (d[1] != pp->att_armor && shop_sub > t1 && shop_sub < t1 + 60) {
        DrawGlowText(kScale, lx, 116, "Armor");
    } else {
        DrawTextScaled(lx, 116, 6, 0xFFFFFF, kScale, "Armor");
    }
    if (chg != 0 && shop_sub > t1) {
        sprintf(tbuf, "%d", (s32)pp->att_armor);
        DrawGlowText(kScale, rx, 116, tbuf);
    } else {
        sprintf(tbuf, "%d", (s32)d[1]);
        DrawTextScaled(rx, 116, 6, 0xFFFFFF, kScale, tbuf);
    }
    if (chg != 0) {
        t1 += 60;
    }
    chg = (d[2] != pp->att_magic);
    if (d[2] != pp->att_magic && shop_sub > t1 && shop_sub < t1 + 60) {
        DrawGlowText(kScale, lx, 136, "Magic");
    } else {
        DrawTextScaled(lx, 136, 6, 0xFFFFFF, kScale, "Magic");
    }
    if (chg != 0 && shop_sub > t1) {
        sprintf(tbuf, "%d", (s32)pp->att_magic);
        DrawGlowText(kScale, rx, 136, tbuf);
    } else {
        sprintf(tbuf, "%d", (s32)d[2]);
        DrawTextScaled(rx, 136, 6, 0xFFFFFF, kScale, tbuf);
    }
    if (chg != 0) {
        t1 += 60;
    }
    chg = (d[3] != pp->att_speed);
    if (d[3] != pp->att_speed && shop_sub > t1 && shop_sub < t1 + 60) {
        DrawGlowText(kScale, lx, 156, "Speed");
    } else {
        DrawTextScaled(lx, 156, 6, 0xFFFFFF, kScale, "Speed");
    }
    if (chg != 0 && shop_sub > t1) {
        sprintf(tbuf, "%d", (s32)pp->att_speed);
        DrawGlowText(kScale, rx, 156, tbuf);
    } else {
        sprintf(tbuf, "%d", (s32)d[3]);
        DrawTextScaled(rx, 156, 6, 0xFFFFFF, kScale, tbuf);
    }
    if (chg != 0) {
        t1 += 60;
    }
    if (arg != 0) {
        exps = (PlayerSaveAttributes *)0;
    } else {
        exps = (PlayerSaveAttributes *)1;
    }
    if ((sptr)exps != 0 && shop_sub > t1 && shop_sub < t1 + 60) {
        DrawGlowText(kScale, lx, 188, "Max");
        DrawGlowText(kScale, lx, 204, "Health");
    } else {
        DrawTextScaled(lx, 188, 6, 0xFFFFFF, kScale, "Max");
        DrawTextScaled(lx, 204, 6, 0xFFFFFF, kScale, "Health");
    }
    if ((sptr)exps != 0 && shop_sub > t1) {
        sprintf(tbuf, "%d", (s32)player_max_health(pp));
        DrawGlowText(kScale, rx, 196, tbuf);
        pp->shop_sub |= 0x10000;
    } else {
        s32 health = (s32)player_max_health(pp);
        if (arg == 0) {
            health = (s32)(health - 100.0 * (pp->level - lvl));
        }
        sprintf(tbuf, "%d", health);
        DrawTextScaled(rx, 196, 6, 0xFFFFFF, kScale, tbuf);
    }
    if ((sptr)exps != 0) {
        t1 += 60;
    }
    if (arg == 0) {
        if (pp->level == 25) {
            DrawStringText(xcol, 224, 6, 0xFF80C0, 184, pp->char_type);
        }
        if (pp->level == 50) {
            DrawStringText(xcol, 224, 6, 0xFF80C0, 185, pp->char_type);
        }
    }
    if (shop_sub >= t1) {
        done = 1;
    }
#ifdef PLATFORM_PC
    if (net_remote(pp->index)) {
        done = 0;   /* only their owner goes on */
    }
#endif
    if (done != 0) {
#ifdef PLATFORM_PC
        if (PlayerControl[pp->index].edges & 0x2000000 || pc_shop_click(pp->index)) {
#else
        if (PlayerControl[pp->index].edges & 0x2000000) {
#endif
            AudioCursorSelect();
            pp->shop_sub = 0;
            return 1;
        }
        MBNewTempBlit(button_x_tex, lx + 8, 280, 16, 16);
        DrawGlowText(0.5f, lx + 32, 280, fmts + 184);
    }
    DrawTextScaled(xcol, 8, 6, 0, 0.45f, "Stats");
    return 0;
}

s32 show_gold(s32 player) {
    Player *pp;
    s32 val;
    s32 i;
    s32 (*row)[3];
    s32 range;
    s32 cury;
    s32 target;
    f32 f;
    uptr blit;
    s32 step;
    s32 res;

    row = pile_type;
    pp = &players[player];
    step = vb_elapsed + (vb_elapsed >> 1);
    res = 1;
    range = PILE_BOTY - PILE_TOPY - PILE_MINY;
    for (i = 0; i < 3; i++) {
        if (row[player][i] == 0) {
            break;
        }
    }
    blit = (uptr)shop_misc_blits[player][0];
    if (blit == 0) {
        return 1;
    }
    val = pp->gold;
    target = PILE_MINY + val * range / (pile_maxy[player][i] + 1);
    cury = pile_cury[player][i];
    if (val == 0) {
        MBBlitSetHide((MBBlit *)blit, 1);
    } else {
        MBBlitSetHide((MBBlit *)blit, 0);
        if (target < cury) {
            cury -= step;
            res = 0;
            if (cury < target) {
                cury = target;
            }
        } else {
            cury = target;
        }
        f = (f32)cury / 256.0;
        MBBlitSetY((MBBlit *)blit, PILE_BOTY - cury);
        MBBlitSetSize((MBBlit *)blit, 0, cury);
        MBBlitSetCrop((MBBlit *)blit, 0.0f, 1.0f, 0.0f, f);
        pile_cury[player][i] = cury;
    }
    return res;
}


/* The .data tables are addressed from one base (shop_misctab); the view
   below names that layout. */
#define shop_misctab (*(ShopTables *)shop_misctab)
typedef struct {
    ShopMisc parts[6];  /* shop_misctab */
    s32 left_x[MAX_PLAYERS];      /* shop_lx */
    s32 center_x[MAX_PLAYERS];    /* shop_cx */
    s32 right_x[MAX_PLAYERS];     /* shop_rx */
    char *labels[7];    /* pcol: colors, then Gold/Kills/Exp. */
    s32 label_y[4];     /* pile_ypos */
} ShopTables;

s32 show_piles(s32 player) {
    char tbuf[32];
    s32 cx;
    u32 step;
    s32 hilite;
    s32 *pCur;
    s32 *pIdx;
    ShopTables *t = &shop_misctab;
    s32 i;
    s32 hide;
    s32 max;
    s32 lx;
    sptr obj;
    s32 cury;

    step = vb_elapsed;
    step += step >> 1;
    cx = t->center_x[player];
    hide = 0;
    lx = t->left_x[player];
    for (i = 0; i < 3; i++) {
        s32 n;

        obj = shop_misc_blits[player][*(pIdx = &pile_type[player][i])];
        pCur = &pile_cury[player][i];
        max = pile_maxy[player][i];
        cury = *pCur;
        hilite = 0;

        if (hide != 0) {
            MBBlitSetHide((MBBlit *)obj, 1);
        } else {
            f32 scale;

            MBBlitSetHide((MBBlit *)obj, 0);
            if (cury < max) {
                cury += step;
                if (cury > max) {
                    cury = max;
                }
                hide = i + 1;
                hilite = 1;
            } else {
                cury = max;
            }
            scale = (f32)cury / 256.0;
            MBBlitSetY((MBBlit *)obj, PILE_BOTY - cury);
            MBBlitSetSize((MBBlit *)obj, 0, cury);
            MBBlitSetCrop((MBBlit *)obj, 0.0f, 1.0f, 0.0f, scale);
            *pCur = cury;
        }
        n = t->label_y[*pIdx];
        sprintf(tbuf, "%s: %d", t->labels[*pIdx + 4], pile_val[player][i]);
        if (hilite) {
            DrawGlowText(0.5f, lx + 0x10, n, tbuf);
        } else {
            DrawTextScaled(lx + 0x10, n, 6, 0xFFFFFF, 0.5f, tbuf);
        }
    }
    {
        s32 n = t->label_y[3];
#ifdef PLATFORM_PC
        if (hide == 0 && !net_remote(player)) {
#else
        if (hide == 0) {
#endif
            DrawGlowText(0.5f, lx + 0x20, n, sShopContinue);
            MBNewTempBlit(button_x_tex, lx + 0x10, n - 3, 0x14, 0x14);
        }
    }
    DrawTextScaled(-cx, 8, 6, 0, 0.45f, "Stats");
    return hide;
}
#undef shop_misctab


static inline s32 clamp_pile(s32 v, s32 lo, s32 hi) {
    return (v < lo) ? lo : (v > hi) ? hi : v;
}


void init_piles(s32 player) {
    Player *p;
    s32 range;
    s32 gold_delta, exp_delta, kill_delta;
    s32 gold_maxy, exp_maxy, kill_maxy;
    s32 gold_pile, exp_pile, kill_pile;
    s32 k;

    p = &players[player];
    range = PILE_BOTY - PILE_TOPY;
    LoadWorldData((LastWorldPlayed << 8) | (u8)LastLevelPlayed);
    gold_delta = p->gold - p->save_backup.stuff[p->character].gold;
    kill_delta = (p->save.stats[p->character].enemies_killed + p->save.stats[p->character].generators_destroyed)
       - (p->save_backup.stats[p->character].enemies_killed + p->save_backup.stats[p->character].generators_destroyed);
    exp_delta = p->exp - p->save_backup.atts[p->character].exp;
    gold_maxy = gold_delta * range / (level_data->shop_maxgold + 1);
    gold_maxy = clamp_pile(gold_maxy, 0x40, range);
    kill_maxy = kill_delta * range / (level_data->shop_maxkills + 1);
    kill_maxy = (kill_maxy < 0x40) ? 0x40 : (kill_maxy > range) ? range : kill_maxy;
    exp_maxy = exp_delta * range / (level_data->shop_maxexp + 1);
    exp_maxy = (exp_maxy < 0x40) ? 0x40 : (exp_maxy > range) ? range : exp_maxy;
    if (gold_maxy >= exp_maxy && gold_maxy >= kill_maxy) {
        if (exp_maxy >= kill_maxy) {
            gold_pile = 0;
            exp_pile = 1;
            kill_pile = 2;
        } else {
            gold_pile = 0;
            kill_pile = 1;
            exp_pile = 2;
        }
    } else if (exp_maxy >= gold_maxy && exp_maxy >= kill_maxy) {
        if (gold_maxy >= kill_maxy) {
            exp_pile = 0;
            gold_pile = 1;
            kill_pile = 2;
        } else {
            exp_pile = 0;
            kill_pile = 1;
            gold_pile = 2;
        }
    } else if (gold_maxy >= exp_maxy) {
        kill_pile = 0;
        gold_pile = 1;
        exp_pile = 2;
    } else {
        kill_pile = 0;
        exp_pile = 1;
        gold_pile = 2;
    }
    pile_type[player][gold_pile] = 0;
    pile_type[player][exp_pile] = 2;
    pile_type[player][kill_pile] = 1;
    for (k = 0; k < 3; k++) {
        pile_cury[player][k] = PILE_MINY;
    }
    pile_maxy[player][gold_pile] = gold_maxy;
    pile_maxy[player][exp_pile] = exp_maxy;
    pile_maxy[player][kill_pile] = kill_maxy;
    pile_val[player][gold_pile] = gold_delta;
    pile_val[player][exp_pile] = exp_delta;
    pile_val[player][kill_pile] = kill_delta;
    LoadWorldData(TowerWave);
}




/* Strings of the shop's functions (.rodata+0x44..0xE8, 0x8011495C), defined
   after the functions that address them (sShopText / sShopContinue views;
   they also index from the .rodata base sShpGold). Placed here, after the
   .data part names' literals and before shop_setup's literals. */

const char sShopText[0x98] =
    "Loading...\0\0"
    "Final Stats\0"
    "Enemies Killed\0\0"
    "Generators\0\0"
    "Destroyed\0\0\0"
    "Gold Found\0\0"
    "Total Playtime\0\0"
    "%d Hours\0\0\0\0"
    "%d Minutes\0\0"
    "Continue\0\0\0\0"
    "Level %d\0\0\0\0"
    "Strength\0\0\0\0";
const char sShopContinue[12] = " Continue";












static inline s32 player_owns_powerup(s32 player, ShopItem *item) {
    if (item_is_powerup(item)) {
        return player_has_powerup(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline s32 player_can_sell_item(s32 player, ShopItem *item) {
    if (player_owns_powerup(player, item) >= 0) {
        return 1;
    }
    if (player_owns_item(player, item) >= 0) {
        return 1;
    }
    return 0;
}

static inline void calculate_player_shopping_parameters(s32 player) {
    ShopItem *item;
    s32 *flags;
    s32 j;

    item = &shop_itemtab[1];
    flags = player_shop_state[player];
    for (j = 1; j < ITEMTAB_NUM; j++) {
        flags[j] = 0;
        if (player_can_sell_item(player, item)) {
            flags[j] |= 4;
        }
        if (player_can_buy_item(player, item)) {
            flags[j] |= 2;
        }
        item++;
    }
}

static inline void make_skiplist(s32 player) {
    s32 j;

    for (j = 1; j < ITEMTAB_NUM; j++) {
        if (player_can_buy_item(player, &shop_itemtab[j]) || player_can_sell_item(player, &shop_itemtab[j])) {
            skipitem_flag[player][j] = 0;
        } else {
            skipitem_flag[player][j] = 1;
        }
    }
}

void shop_setup(void)
{
  s32 i;
  s32 j;
  u32 k;
  Player *p;
  ShopMisc *part;
  char buf[0x14];
  u8 unused[0x1C];
  LoadTowerAndSelect();
  if (skip_shop != 0)
  {
    TransitionBlitShow(0);
  }
  if (skip_shop == 0)
  {
    for (i = 0; i < MAX_PLAYERS; i++)
    {
      s32 pclr = players[i].class_id;
      sprintf(buf, "S1_PLYR%d", PLAYER_PIC(i));
      shop_bg[i][0] = (sptr)MBOX_NewBlitSized(buf, shop_lx[i], 0, 0x80, -1);
      sprintf(buf, "S2_PLYR%d", PLAYER_PIC(i));
      shop_bg[i][1] = (sptr)MBOX_NewBlitSized(buf, shop_lx[i], 0x100, 0x80, -1);
      sprintf(buf, "S1_BORDER");
      shop_bg[i][2] = (sptr)MBOX_NewBlitSized(buf, shop_lx[i], 0, 0x80, -1);
      sprintf(buf, "S2_BORDER");
      shop_bg[i][3] = (sptr)MBOX_NewBlitSized(buf, shop_lx[i], 0x100, 0x80, -1);
      sprintf(buf, "SHOP_TOP_%s", pcol[BASE_COLOR(pclr)]);
      shop_bg[i][4] = (sptr)MBOX_NewBlit(buf, shop_lx[i] + 0x20, 0);
#ifdef PLATFORM_PC
      ((MBBlit *)shop_bg[i][4])->recolor = pclr;
#endif
      if (players[i].state == 0)
      {
        MBBlitSetHide((MBBlit *)shop_bg[i][4], 1);
      }
      MBBlitSetZ((MBBlit *)shop_bg[i][0], 64000.0f);
      MBBlitSetZ((MBBlit *)shop_bg[i][1], 64000.0f);
      MBBlitSetZ((MBBlit *)shop_bg[i][2], 63900.0f);
      MBBlitSetZ((MBBlit *)shop_bg[i][3], 63900.0f);
      MBBlitSetZ((MBBlit *)shop_bg[i][4], 63800.0f);
      MBBlitSetFlags((MBBlit *)shop_bg[i][2], -1, 0x4000);
      MBBlitSetColor4((MBBlit *)shop_bg[i][2], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
      MBBlitSetFlags((MBBlit *)shop_bg[i][3], -1, 0x4000);
      MBBlitSetColor4((MBBlit *)shop_bg[i][3], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
    }
  }
  for (i = 0, p = players; i < MAX_PLAYERS; i++, p++)
  {
    p->shop_sub = (p->shop_x = (p->shop_y = 0));
    setup_player_display(i);
    if (skip_shop == 0)
    {
      for (j = 0; j < 6; j++)
      {
        shop_misc_blits[i][j] = 0;
      }

      for (j = 0; j < ITEMTAB_NUM; j++)
      {
        shop_item_blits[i][j] = 0;
        skipitem_flag[i][j] = 0;
        highlight_timer[i][j] = 0;
      }

      if ((p->state == 1) || (p->state == 5))
      {
        s32 x = shop_lx[i] + 0x14;
        ShopItem *item;
        for (k = 0, part = shop_misctab; k < 6; k++, part++)
        {
          shop_misc_blits[i][k] = (sptr)MBOX_NewBlitSized(part->blit, shop_lx[i], part->yoff, -1, -1);
          MBBlitSetPos((MBBlit *)shop_misc_blits[i][k], part->xoff + shop_lx[i], part->yoff, part->zoff + 0xFA00);
          MBBlitSetHide((MBBlit *)shop_misc_blits[i][k], 1);
        }

        last_available[i] = 0;
        for (j = 0, item = shop_itemtab; j < ITEMTAB_NUM; j++, item++)
        {
          if (p->gold >= item->price)
          {
            last_available[i]++;
          }
          shop_item_blits[i][j] = (void *)MBOX_NewBlit(item->blit, x, 0);
          MBBlitSetHide(shop_item_blits[i][j], 1);
        }

        shopitem_ypos[i][0] = -1;
        calculate_player_shopping_parameters(i);
        make_skiplist(i);
      }
    }
  }
  WritePlayerInfo(-1);
  buyvoice = 0;
  shop_did_setup = 1;
}

void init_shop(s32 frommenu) {
    s32 i;
    Player *p;
    s32 n;
    shop_from_menu = frommenu;
    game_mode = 0x4012;
    paused = 0;
    auto_exit_timer = 0;
    auto_exit_flag = 0;
    skip_shop = 0;
    shop_did_setup = 0;
    if (frommenu != 0) {
#ifdef PLATFORM_PC
        net_menu_screen();
#endif
        TowerSetStartPos();
        PlayersRestoreHealth();
    }
    if (skip_wave >= 2 && skip_wave != 0xC) {
        skip_shop = 1;
        return;
    }
    p = players;
    for (n = 0; n < MAX_PLAYERS; n++, p++) {
        if (p->state == 5 || p->state == 1) break;
    }
    if (n == MAX_PLAYERS) skip_shop = 1;
    skip_wave = 0;
    BGMusicStop();
    AudioStopAll();
    AudioReset(0);
    AudioGameVolume();
    if (skip_shop == 0) ShopMusicStart();
    InitErrors(2, -1);
    ResetModels(-1, 0, -1);
    TransitionBlitShow(0);
#ifdef PLATFORM_PC
    if (frommenu == 0 && skip_shop == 0) {
        net_shop_open();
    }
#endif
    for (i = 0; i < MAX_PLAYERS; i++) setup_player_display(i);
    SelectLoadStart();
    if (skip_shop != 0) TransitionBlitShow(0);
    AllocMBMem();
}












static inline s32 player_owns_powerupCopy(s32 player, ShopItem *item) {
    if (item_is_powerup(item)) {
        return player_has_powerup(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline s32 player_can_sell_itemCopy(s32 player, ShopItem *item) {
    if (player_owns_powerupCopy(player, item) >= 0) {
        return 1;
    }
    if (player_owns_item(player, item) >= 0) {
        return 1;
    }
    return 0;
}

static inline s32 item_is_powerupCopy(ShopItem *item) {
    if (shop_powerup_map[item->type].kind != 0 && shop_powerup_map[item->type].mask != 0) {
        return 1;
    }
    return 0;
}

static inline s32 player_owns_powerupCopy2(s32 player, ShopItem *item) {
    if (item_is_powerupCopy(item)) {
        return player_has_powerup(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline void clear_player_powerup_slot(Player *p, s32 slot) {
    p->powerup[slot].timeleft = 0.0f;
    p->powerup[slot].attributeadd = (s32)(p->powerup[slot].specialflags = p->powerup[slot].type = 0);
}


static inline void recalc_last_available_idx(s32 player, Player *p, s32 *count) {
    s32 i;
    ShopItem *item;

    *count = 0;
    for (i = 0, item = shop_itemtab; i < ITEMTAB_NUM; i++, item++) {
        if (p->gold >= item->price || player_can_sell_itemCopy(player, item)) {
            *count = i;
        }
    }
    (*count)++;
}

static inline void calculate_player_shopping_parametersCopy(s32 player) {
    s32 i;
    ShopItem *item;

    for (item = &shop_itemtab[1], i = 1; i < ITEMTAB_NUM; item++, i++) {
        player_shop_state[player][i] = 0;
        if (player_can_sell_itemCopy(player, item)) {
            player_shop_state[player][i] |= 4;
        }
        if (player_can_buy_item(player, item)) {
            player_shop_state[player][i] |= 2;
        }
    }
}

#ifdef PLATFORM_PC
/* The shop on PC, over this player's quarter of the screen: a click on an item chooses it (the list then slides
   to centre it), a left click on the chosen item buys it (as A), a right click sells it, the wheel moves the
   cursor. pc_shop_row holds where write_shop_menu drew each row this frame. */
static s32 pc_shop_row[MAX_PLAYERS][0x40];
static s32 pc_shop_rows_ok[MAX_PLAYERS];
static s32 pc_shop_up, pc_shop_dn, pc_shop_buy, pc_shop_sell;
static s32 pc_shop_anchor_item[MAX_PLAYERS] = { -1, -1, -1, -1, -1, -1, -1, -1 }, pc_shop_anchor_x[MAX_PLAYERS], pc_shop_anchor_y[MAX_PLAYERS];
#define PC_SHOP_PROMPT_Y 0x108
#define PC_SHOP_BUTTON 16
#define PC_SHOP_LETTERS 0.42f
#define PC_SHOP_GAP 5
static s32 pc_shop_hint[MAX_PLAYERS][2][2];   /* where the Buy and the Sell prompt were drawn: left and right */
static void pc_shop_mouse(s32 player, Player* p) {
    const PcMouse* m;
    s32 i, hit = -1;
    pc_menu_owns_mouse();
    m = pc_mouse();
    pc_shop_up = pc_shop_dn = pc_shop_buy = pc_shop_sell = 0;
    if (!m->inside || m->x < player * 128 || m->x >= player * 128 + 128) {
        return;
    }
    if (m->lclick && m->y >= PC_SHOP_PROMPT_Y && m->y < PC_SHOP_PROMPT_Y + PC_SHOP_BUTTON) {   /* the prompts can be clicked, as in the menus */
        pc_shop_buy = m->x >= pc_shop_hint[player][0][0] && m->x < pc_shop_hint[player][0][1];
        pc_shop_sell = m->x >= pc_shop_hint[player][1][0] && m->x < pc_shop_hint[player][1][1];
        return;
    }
    if (pc_shop_rows_ok[player] && m->y >= shop_topy - 0x18 && m->y < PC_SHOP_PROMPT_Y) {
        for (i = 0; i < ITEMTAB_NUM && i < 0x40; i++) {
            s32 top = pc_shop_row[player][i];
            s32 bot = i + 1 < ITEMTAB_NUM && i + 1 < 0x40 ? pc_shop_row[player][i + 1] : top + 0x28;
            if (m->y >= top && m->y < bot) {
                hit = skipitem_flag[player][i] ? -1 : i;
                break;
            }
        }
    }
    pc_shop_up = m->wheel > 0;
    pc_shop_dn = m->wheel < 0;
    /* after a click chose an item the list slides it away from the pointer; until the pointer moves, clicks
       still mean that item (so a second click buys it) */
    if (pc_shop_anchor_item[player] == p->shop_y && abs(m->x - pc_shop_anchor_x[player]) <= 4 &&
        abs(m->y - pc_shop_anchor_y[player]) <= 4) {
        hit = p->shop_y;
    } else {
        pc_shop_anchor_item[player] = -1;
    }
    if (scroll_flag[player] || hit < 0 || !(m->lclick || m->rclick)) {
        return; /* no clicks while the list is still sliding */
    }
    if (hit != p->shop_y) { /* the list centres the chosen item, so the first click only chooses it */
        p->shop_y = hit;
        AudioClick2(player, 0);
        pc_shop_anchor_item[player] = hit;
        pc_shop_anchor_x[player] = m->x;
        pc_shop_anchor_y[player] = m->y;
        return;
    }
    pc_shop_buy = m->lclick;
    pc_shop_sell = m->rclick;
}
#endif

#ifdef PLATFORM_PC
/* what A and X do with the chosen item, along the foot of the scroll: only what would work. The pictures are those of
   the player's own device (MBNewTempBlit) */
static void pc_shop_prompts(s32 player) {
    extern s32 button_x_tex, button_o_tex;
    s32 chosen = players[player].shop_y, n = 0, i, x, w[2], wide = 0;
    const char *text[2];
    s32 tex[2];
    s32 (*hint)[2] = pc_shop_hint[player];
    hint[0][0] = hint[0][1] = hint[1][0] = hint[1][1] = 0;
    if (chosen == 0 || player_can_buy_item(player, &shop_itemtab[chosen])) {
        text[n] = chosen == 0 ? "Exit" : "Buy";
        tex[n++] = button_x_tex;
    }
    if (chosen != 0 && (player_shop_state[player][chosen] & 4)) {
        text[n] = "Sell";
        tex[n++] = button_o_tex;
    }
    for (i = 0; i < n; i++) {
        w[i] = PC_SHOP_BUTTON + 1 + FontStringWidth((char *)text[i], 6, PC_SHOP_LETTERS);
        wide += w[i] + (i > 0 ? PC_SHOP_GAP : 0);
    }
    x = shop_cx[player] - wide / 2;
    for (i = 0; i < n; i++) {
        MBNewTempBlit(tex[i], x, PC_SHOP_PROMPT_Y, PC_SHOP_BUTTON, PC_SHOP_BUTTON);
        DrawGlowText(PC_SHOP_LETTERS, x + PC_SHOP_BUTTON + 1, PC_SHOP_PROMPT_Y + 1, (char *)text[i]);
        hint[tex[i] == button_o_tex][0] = x;
        hint[tex[i] == button_o_tex][1] = x + w[i];
        x += w[i] + PC_SHOP_GAP;
    }
}
#endif

s32 do_shopping(s32 player) {
    s32 done = 0;
    s32 speed;
    u8 unused[0x44];
    Player *p = &players[player];
    s32 price;
    s32 i;
    s32 played;
    s32 buy;
    s32 sold;
    s32 bought;
    s32 wrapped;
    s32 sell;
    s32 d;

    bought = 0;
    wrapped = 0;
    played = 0;
    sold = 0;
    speed = 1;
    if (curfreeze[player] != 0) {
        speed = curfreeze[player];
    }
#ifdef PLATFORM_PC
    pc_shop_mouse(player, p);
#endif
    cursor_y[player] = p->shop_y - top_y[player];

    do {
#ifdef PLATFORM_PC
        if (new_down(player) || pc_shop_dn) {
#else
        if (new_down(player)) {
#endif
            if (!played) {
                AudioClick2(player, 0);
                played = 1;
            }
            if (curfreeze[player]) {
                speed = curfreeze[player] + 1;
            }
            if (++p->shop_y >= last_available[player]) {
                p->shop_y = 0;
                wrapped = 1;
                cursor_y[player] = 0;
                top_y[player] = 0;
            }
        }
#ifdef PLATFORM_PC
        if (new_up(player) || pc_shop_up) {
#else
        if (new_up(player)) {
#endif
            if (!played) {
                AudioClick2(player, 1);
                played = 1;
            }
            if (curfreeze[player]) {
                speed = curfreeze[player] + 1;
            }
            if (--p->shop_y < 0) {
                recalc_last_available_idx(player, p, &last_available[player]);
                p->shop_y = last_available[player] - 1;
                cursor_y[player] = p->shop_y;
                top_y[player] = cursor_y[player] - 6;
                if (top_y[player] < 0) {
                    cursor_y[player] -= top_y[player];
                    top_y[player] = 0;
                }
                wrapped = 1;
            }
        }
        price = shop_itemtab[p->shop_y].price;
    } while (skipitem_flag[player][p->shop_y] != 0);

    if (curfreeze[player] == 0) {
        buy = new_ctrl(0x02000000, player);
        sell = new_ctrl(0x01000000, player);
#ifdef PLATFORM_PC
        buy = buy || pc_shop_buy;
        sell = sell || pc_shop_sell;
#endif
    } else {
        buy = 0;
        sell = 0;
    }

    if (sell && (player_shop_state[player][p->shop_y] & 4)) {
        switch (shop_itemtab[p->shop_y].type) {
        case 1:
            if (p->keys > 0) {
                p->keys--;
                sold = 1;
            }
            break;
        case 3:
            if (p->numpotions > 0) {
                p->numpotions--;
                sold = 1;
            }
            break;
        case 2:
        default:
            if (item_is_powerupCopy(&shop_itemtab[p->shop_y])) {
                clear_player_powerup_slot(p, player_owns_powerupCopy2(player, &shop_itemtab[p->shop_y]));
                sold = 1;
            }
            break;
        }
        if (sold) {
            p->gold += shop_itemtab[p->shop_y].price * 3 / 4;
            AudioPickup(player);
            PlayerProcessPowerups(p);
        } else {
            AudioBuzzer();
        }
    }

    if (buy) {
        if (p->gold >= shop_itemtab[p->shop_y].price) {
            bought = 1;
            switch (shop_itemtab[p->shop_y].type) {
            case 0:
            default:
                done = 1;
                break;
            case 1:
                if (p->keys < MaxKeysPerPlayer) {
                    p->keys++;
                } else {
                    bought = 0;
                }
                break;
            case 2:
                PlayerAddPowerup(p, 5, 0x200000, 0.0f, 90.0f);
                break;
            case 3:
                if (p->numpotions < MaxPotionsPerPlayer) {
                    p->potion_type[p->numpotions++] = RandInt(4) + 1;
                } else {
                    bought = 0;
                }
                break;
            case 4:
                PlayerAddPowerup(p, 9, 0x100, 0.0f, 30.0f);
                break;
            case 5:
                PlayerIncFight(p, 10);
                p->shop_dfight += 10.0;
                break;
            case 6:
                PlayerIncSpeed(p, 10);
                p->shop_dspeed += 10.0;
                break;
            case 7:
                PlayerIncArmor(p, 10);
                p->shop_darmor += 10.0;
                break;
            case 8:
                PlayerIncMagic(p, 10);
                p->shop_dmagic += 10.0;
                break;
            case 9:
                PlayerAddPowerup(p, 6, 0x20000, 0.0f, 30.0f);
                break;
            case 10:
                PlayerAddPowerup(p, 9, 0x80, 0.0f, 45.0f);
                break;
            case 11:
                PlayerAddPowerup(p, 5, 0x20000000, 0.0f, 30.0f);
                break;
            case 12:
                PlayerAddPowerup(p, 5, 0x80000, 0.0f, 45.0f);
                break;
            case 13:
                PlayerAddPowerup(p, 5, 0x10000000, 3.0f, -1.0f);
                break;
            case 14:
                PlayerAddPowerup(p, 6, 0x400000, 0.0f, 15.0f);
                break;
            case 15:
                PlayerAddPowerup(p, 6, 0x200000, 0.0f, 15.0f);
                break;
            case 16:
                PlayerAddPowerup(p, 6, 0x110000, 0.0f, 20.0f);
                break;
            case 17:
                heal_player(p, shop_itemtab[p->shop_y].amount);
                break;
            case 18:
                PlayerAddPowerup(p, 9, 1, 0.0f, 60.0f);
                break;
            case 19:
                PlayerAddPowerup(p, 9, 0x100, 0.0f, 30.0f);
                break;
            case 20:
                PlayerAddPowerup(p, 5, 1, 0.0f, 90.0f);
                break;
            case 21:
                PlayerAddPowerup(p, 5, 2, 0.0f, 90.0f);
                break;
            case 22:
                PlayerAddPowerup(p, 5, 3, 0.0f, 90.0f);
                break;
            case 23:
                PlayerAddPowerup(p, 5, 4, 0.0f, 90.0f);
                break;
            case 24:
                PlayerAddPowerup(p, 5, 0x100000, 5.0f, -1.0f);
                break;
            case 25:
                PlayerAddPowerup(p, 9, 0x10, 5.0f, -1.0f);
                break;
            case 26:
                PlayerAddPowerup(p, 9, 0x40, 5.0f, -1.0f);
                break;
            case 27:
                PlayerAddPowerup(p, 9, 0x20, 5.0f, -1.0f);
                break;
            case 28:
                PlayerAddPowerup(p, 9, 0x10000, 4.0f, 40.0f);
                break;
            case 29:
                PlayerAddPowerup(p, 9, 0x200, 0.0f, 15.0f);
                break;
            case 30:
                PlayerAddPowerup(p, 9, 4, 0.0f, 15.0f);
                break;
            case 31:
                PlayerAddPowerup(p, 6, 0x10000, 0.0f, 30.0f);
                break;
            case 32:
                PlayerAddPowerup(p, 9, 2, 0.0f, 120.0f);
                break;
            case 33:
                PlayerAddPowerup(p, 6, 0x2008, 0.0f, 15.0f);
                break;
            case 34:
                PlayerAddPowerup(p, 5, 0x400000, 0.0f, 45.0f);
                break;
            case 35:
                PlayerAddPowerup(p, 6, 0x80000, 0.0f, 120.0f);
                break;
            case 36:
                PlayerAddPowerup(p, 9, 0x200000, 0.0f, 120.0f);
                break;
            case 37:
                PlayerAddPowerup(p, 9, 0x400000, 0.0f, 120.0f);
                break;
            case 38:
                PlayerAddPowerup(p, 9, 0x100000, 0.0f, 120.0f);
                break;
            case 39:
                PlayerAddPowerup(p, 9, 8, 0.0f, 25.0f);
                break;
            }
            if (bought) {
                p->gold -= price;
                if (p->shop_y != 0) {
                    AudioPickup(player);
                    PlayerProcessPowerups(p);
                }
            } else {
                AudioBuzzer();
            }
        } else {
            AudioBuzzer();
        }
    } else {
        if (new_menu_back(player) && p->shop_y != 0) {
            p->shop_y = 0;
            wrapped = 1;
        }
    }

    if (bought || sold) {
        calculate_player_shopping_parametersCopy(player);
        for (i = 1; i < ITEMTAB_NUM; i++) {
            if (player_can_buy_item(player, &shop_itemtab[i]) || player_can_sell_itemCopy(player, &shop_itemtab[i])) {
                skipitem_flag[player][i] = 0;
            } else {
                skipitem_flag[player][i] = 1;
            }
        }
        highlight_timer[player][p->shop_y] = 30;
        while (p->gold < shop_itemtab[p->shop_y].price || skipitem_flag[player][p->shop_y] != 0) {
            p->shop_y--;
        }
        if (p->shop_y < top_y[player]) {
            top_y[player] = p->shop_y;
            recalc_last_available_idx(player, p, &last_available[player]);
            wrapped = 1;
        }
        for (i = p->shop_y + 1; i < ITEMTAB_NUM; i++) {
            if (shop_item_blits[player][i] == NULL) {
                break;
            }
        }
    }

    if (!wrapped) {
        d = p->shop_y - top_y[player];
        if (d > 6) {
            top_y[player] += d - 6;
        } else if (d < 0) {
            top_y[player] += d;
        } else if (cursor_y[player] < d) {
            if (cursor_y[player] >= 3 && last_available[player] - 1 - (top_y[player] + 6) > 0) {
                top_y[player]++;
            }
        } else if (cursor_y[player] > d) {
            if (cursor_y[player] <= 3 && top_y[player] > 0) {
                top_y[player]--;
            }
        }
    }
    if (wrapped) {
        speed = -1;
    }
    curfreeze[player] = write_shop_menu(player, speed);
#ifdef PLATFORM_PC
    if (!done) {
        pc_shop_prompts(player);
    }
#endif
    DrawTextScaled(-shop_cx[player], 8, 6, 0, 0.45f, "Shop");
    return done;
}





static inline void SetTextAlpha(sptr text, u32 alpha) {
    if ((uptr)text != 0) {
        MBFontMsgSetAlpha((MBTextMsg *)text, alpha);
    }
}

static inline void draw_item_price(s32 selected, s32 x, s32 y, s32 color, char *str, u32 alpha) {
    if (selected) {
        DrawGlowText(0.5f, x, y, str);
    } else {
        SetTextAlpha((sptr)DrawTextScaled(x, y, 6, color, 0.5f, str), alpha);
    }
}

static inline s32 draw_item_desc(s32 selected, s32 x, s32 y, s32 color, ShopItem *item, u32 alpha) {
    u32 old;
    s32 h;

    if (selected) {
        h = DrawGlowTextMLines(0.5 * item->scale, x, y, item->desc);
    } else {
        old = MBSetFontAlpha(alpha);
        h = DrawTextMLines(0.5 * item->scale, x, y, 6, color, item->desc);
        MBSetFontAlpha(old);
    }
    return h;
}

static inline s32 is_selected_item(s32 i, Player *p) {
    if (i == p->shop_y) {
        return 1;
    }
    return 0;
}

s32 write_shop_menu(s32 player, s32 speed) {
    Player *pp = &players[player];
    s32 scrolling = 0;
    s32 show_up = 0;
    s32 show_down = 0;
    s32 midy;
    s32 i;
    char tbuf[0x20];
    s32 y;

    if (speed > 0 && speed < 2) {
        speed = 2;
    }
    if (shopitem_ypos[player][0] == -1) {
        speed = -1;
    }
    calc_shop_ypos(player);
    scroll_flag[player] = 0;

    midy = shop_topy + (shop_boty - shop_topy) / 2;
    if (midy + shopitem_ypos[player][0] > shop_topy) {
        midy = shop_topy - shopitem_ypos[player][0];
    }
    if (midy + shopitem_ypos[player][ITEMTAB_NUM - 1] < shop_boty) {
        midy = shop_boty - shopitem_ypos[player][ITEMTAB_NUM - 1];
    }

    for (i = 0; i < ITEMTAB_NUM; i++) {
        s32 target = shopitem_ypos[player][i];
        sptr obj = (sptr)shop_item_blits[player][i];
        ShopItem *sp = &shop_itemtab[i];
        s32 color;
        s32 glow;
        s32 alpha;
        s32 price;

        target = midy + target;
        if (highlight_timer[player][i] > 0) {
            if ((highlight_timer[player][i] -= vb_elapsed) < 0) {
                highlight_timer[player][i] = 0;
            }
            color = 0xFF0000;
        } else {
            color = 0;
        }
        glow = is_selected_item(i, pp);
        MBBlitGetPos((MBBlit *)obj, 0, &y, 0);
        if (y - target < -1 || y - target > 1) {
            if (speed < 0) {
                y = target;
            } else {
                scroll_flag[player] = 1;
                if (y > target) {
                    y -= vb_elapsed * speed;
                    if (y < target) {
                        y = target;
                    }
                    scrolling = 1;
                } else if (y < target) {
                    y += vb_elapsed * speed;
                    if (y > target) {
                        y = target;
                    }
                    scrolling = 1;
                }
            }
            MBBlitSetY((MBBlit *)obj, y);
        }
#ifdef PLATFORM_PC
        if (i < 0x40) {
            pc_shop_row[player][i] = y;
            pc_shop_rows_ok[player] = 1;
        }
#endif

        if (y < shop_topy - shop_dim_dy) {
            alpha = 0x100;
            if (skipitem_flag[player][i] == 0) {
                show_up = 1;
            }
        } else if (y < shop_topy) {
            s32 a = (shop_topy - y) * 0x1FE / shop_dim_dy;
            alpha = a;
            if (a > 0xFF) {
                alpha = 0xFF;
            }
            if (skipitem_flag[player][i] == 0) {
                show_up = 1;
            }
        } else if (y > SHOP_FADE_Y + shop_dim_dy) {
            alpha = 0x100;
            if (skipitem_flag[player][i] == 0) {
                show_down = 1;
            }
        } else if (y > SHOP_FADE_Y) {
            s32 a = (y - SHOP_FADE_Y) * 0x1FE / shop_dim_dy;
            alpha = a;
            if (a > 0xFF) {
                alpha = 0xFF;
            }
            if (skipitem_flag[player][i] == 0) {
                show_down = 1;
            }
        } else {
            alpha = 0;
        }

        if (alpha >= 0x100) {
            MBBlitSetHide((MBBlit *)obj, 1);
        } else {
            s32 texidx;
            s32 n;

            if (alpha == 0 && skipitem_flag[player][i] != 0) {
                alpha = 0xA0;
            }
            texidx = MBBlitGetTex((MBBlit *)obj);
            if (texidx == 0) {
                MBBlitSetHide((MBBlit *)obj, 1);
            } else {
                MBBlitSetHide((MBBlit *)obj, 0);
                MBBlitSetAlpha((MBBlit *)obj, alpha);
            }
            n = sp->price;
            price = n;
            if (n > 0) {
                s32 px = shop_rx[player] - 0x40;
                s32 *flags = &player_shop_state[player][i];
                s32 ty;

                if (*flags & 4) {
                    ty = y - 6;
                } else {
                    ty = y + 0xC;
                }
                sprintf(tbuf, "B:%d", price);
                draw_item_price(glow, px, ty, color, tbuf, alpha);
                if (*flags & 4) {
                    ty = y + 0xC;
                    sprintf(tbuf, "S:%d", price * 3 / 4);
                    draw_item_price(glow, px, ty, color, tbuf, alpha);
                }
            }
            if (texidx > 0) {
                y += 0x20;
            } else {
                y += 0xC;
            }
            if (sp->desc[0] != 0) {
                y += draw_item_desc(glow, -shop_cx[player], y, color, sp, alpha);
            }
        }
    }

    if (show_up) {
        MBNewTempBlit(MBOX_FindTexture("MORE_UP", 0), shop_cx[player] - 0x20, shop_topy - 0x28, -1, -1);
    }
    if (show_down) {
#ifdef PLATFORM_PC
        MBNewTempBlit(MBOX_FindTexture("MORE_DOWN", 0), shop_cx[player] - 0x20, 0x118, -1, -1);
#else
        MBNewTempBlit(MBOX_FindTexture("MORE_DOWN", 0), shop_cx[player] - 0x20, shop_boty + 0x38, -1, -1);
#endif
    }
    if (speed > 0 && scrolling) {
        return speed;
    }
    return 0;
}




void calc_shop_ypos(s32 player) {
    Player *pp = &players[player];
    s32 *pos = shopitem_ypos[player];
    ShopItem *item;
    s32 i;
    s32 y;
    s32 base;
    s32 count;

    y = 0;
    for (i = 0; i < ITEMTAB_NUM; i++) {
        pos[i] = y;
        item = &shop_itemtab[i];
        if (MBBlitGetTex(shop_item_blits[player][i]) > 0) {
            y += 0x18;
        }
        if (item->desc[0] != 0) {
            y += TextHeightMLines(6, item->desc, 0.5 * item->scale);
            y += 0x10;
        }
    }
    base = pos[pp->shop_y];
    count = ITEMTAB_NUM;
    for (i = 0; i < count; i++) {
        pos[i] -= base;
        if (pos[i] > 0x400) {
            pos[i] = 0x400;
        }
        if (pos[i] < -0x400) {
            pos[i] = -0x400;
        }
    }
}


typedef struct WAD {
    sptr base;
    u32 TOCentries;
    void *TOC;
} WAD;

typedef union ShopSwap32 {
    u32 w;
    f32 f;
    u8 b[4];
} ShopSwap32;

static inline u32 swap32(u32 v) {
#ifdef PLATFORM_PC /* the files are little-endian (PS2 tools), as the PC is: nothing to swap */
    return v;
#endif
    u32 out;
    u8 *src = (u8 *)&v;
    u8 *dst = (u8 *)&out;
    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return out;
}

#define TAG(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

static inline f32 swapf(f32 v) {
    u32 w = swap32(*(u32 *)&v);
    return *(f32 *)&w;
}

static inline void swap_shop_item(ShopItem *e) {
    e->scale = swapf(e->scale);
    e->type = swap32(e->type);
    e->price = swap32(e->price);
    e->amount = swap32(e->amount);
}

void ShopLoadData(void) {
    WAD wad;
    u8 ok;
    s32 i;

    ok = MBSetupWad(&wad, AllocFile("shpdata", "shop.wad"));
    shop_itemtab = MBGetFromWad(&wad, TAG("ITEM"), &ITEMTAB_NUM);
    if (ok) {
        for (i = 0; i < ITEMTAB_NUM; i++) {
            swap_shop_item(&shop_itemtab[i]);
        }
    }
    shop_minprice = shop_itemtab[1].price;
}



s32 player_can_buy_item(s32 player, ShopItem *item) {
    Player *p = players + player;

    if (p->gold < item->price) {
        return 0;
    }
    switch ((u32)item->type) {
    case 1:
        if (p->keys >= MaxKeysPerPlayer) {
            return 0;
        }
        break;
    case 3:
        if (p->numpotions >= MaxPotionsPerPlayer) {
            return 0;
        }
        break;
    case 5:
        if (p->att_fight >= 999.0) {
            return 0;
        }
        break;
    case 6:
        if (p->att_speed >= 999.0) {
            return 0;
        }
        break;
    case 7:
        if (p->att_armor >= 999.0) {
            return 0;
        }
        break;
    case 8:
        if (p->att_magic >= 999.0) {
            return 0;
        }
        break;
    case 17:
        if (p->health >= player_max_health(p)) {
            return 0;
        }
        break;
    case 0:
    case 38:
        break;
    }
    return 1;
}


/* Item-query helpers: Xbox SHOP.OBJ's item_is_powerup, player_owns_item and
 * player_has_powerup. The file is in reverse Xbox order throughout (do_shop
 * first ... ShopLoadData, player_can_buy_item); after it the Xbox list's
 * inlined statics (player_can_sell_item, player_owns_powerup,
 * player_find_shop_item_from_powerup, player_get_shop_item_name) drop out and
 * these three remain in that order, and item_is_powerup's body is the same as
 * its inlined copy (item_is_powerupCopy). */
s32 item_is_powerup(void *item)
{
    ShopItem *sitem = item;
    s32 idx = sitem->type;

    if (shop_powerup_map[idx].kind != 0 && shop_powerup_map[idx].mask != 0) {
        return 1;
    }
    return 0;
}

s32 player_owns_item(s32 player, void *item)
{
    Player* pl = &players[player];
    ShopItem *sitem = item;

    switch (sitem->type) {
    case 1:
        if (pl->keys != 0) {
            return sitem->type;
        }
        break;
    case 3:
        if (pl->numpotions != 0) {
            return sitem->type;
        }
        break;
    }
    return -1;
}


/* Index of the player's active powerup slot holding (class, flags), or -1.
 * Its 0.0f is this TU's pooled .sdata2 constant (0x8034832C), which places it
 * in the shop's object. Like retail, the slot cursor stays put on an inactive
 * slot. */
s32 player_has_powerup(s32 player, s32 pup_type, s32 pup_flags)
{
    PlayerPowerup *slot = players[player].powerup;
    s32 i;

    for (i = 0; i < 11; i++) {
        if (!(slot->timeleft <= 0.0f)) {
            if ((s32)slot->specialflags == pup_flags && slot->type == pup_type) {
                return i;
            }
            slot++;
        }
    }
    return -1;
}
