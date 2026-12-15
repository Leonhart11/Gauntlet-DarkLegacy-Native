/* game/shop/shop.c: the shop (Xbox SHOP.OBJ), 0x800988A4-0x8009C32C.
 * Merged from the 13 single-function auto/ units it was split into, plus
 * shopquery.c and AudioFindPlayerSlot (they share its .data/.sdata2). The shop's
 * own .data and .bss are defined once here; each function section keeps the
 * pragmas it was matched with. Players are typed through game/player.h. */
#include "common.h"
#include "game/controls.h"
#include "game/player.h"
#include "game/leveldata.h"

/* Xbox shop_item (0x50). */
typedef struct ShopItem {
    /* 0x00 */ char blit[0x20];
    /* 0x20 */ char desc[0x20];
    /* 0x40 */ f32 scale;
    /* 0x44 */ s32 type;
    /* 0x48 */ s32 price;
    /* 0x4C */ s32 amount;
} ShopItem;

typedef struct {
    char *blit;
    s32 xoff;
    s32 yoff;
    s32 zoff;
} ShopMisc;

typedef struct {
    s32 kind;   /* powerup class (PlayerAddPowerup type) */
    s32 mask;   /* powerup specialflags mask */
} ShopPair;

/* Other files' functions. */
void TransitionBlitShow(s32);
void WritePlayerInfo(s32);
void setup_player_display(s32);
f32 player_max_health(Player *player);
void DrawGlowText(s32 x, s32 y, const char *str, f32 scale);
s32 DrawTextKeepScale(s32 x, s32 y, s32 font, s32 color, const char *str, f32 scale);
void mbBlitSetupVerts(s32 obj, f32, f32, f32, f32);
void mbBlitCalcY(s32 obj, s32 y);
void mbBlitProject(s32 obj, s32, s32);
void mbBlitInit3414(s32 obj, s32 hide);
void MBNewTempBlit(s32 obj, s32 x, s32 y, s32 w, s32 h);
int sprintf(char *buf, const char *fmt, ...);
/* Defined at the end of this file. */
s32 ItemDefValid(void *item);
s32 PlayerItemState(s32 player, void *item);
/* This file. */
s32 do_shop(void);
s32 shop_show_final_stats(Player *p);
s32 shop_show_lv(Player *pl, s32 final);
s32 show_piles(s32 arg0);
s32 show_gold(s32 arg0);
void init_piles(s32 player);
void shop_setup(void);
void init_shop(s32 arg0);
s32 do_shopping_8009AA48(s32 player);
s32 write_shop_menu(s32 player, s32 speed);
void calc_shop_ypos(s32 player);
void ShopLoadData(void);
s32 calculate_player_shopping_parameters_8009C0F0(s32 player, ShopItem *item);

/* Other files' data. */
extern Player gPlayers[4];
extern u32 gFrameTicks;
extern s32 button_x_tex;

/* .rodata views (sShopText, .rodata+0x44, is defined with the .data below). */
extern const char sShopText[0x98];
extern const char sShopContinue[12];
extern const char sShpGold[12];

/* .sdata 0x80343E00-0x80343E18 */
s32 shop_dim_dy = 0x40;
s32 shop_topy = 0x48;
s32 shop_boty = 0xE0;
s32 PILE_TOPY = 0x70;
s32 PILE_BOTY = 0x140;
s32 PILE_MINY = 0x14;

/* .sbss 0x80344C00-0x80344C20 */
/* (MWCC lays uninitialised globals out in reverse definition order.) */
s32 shop_skip_players;
ShopItem *shop_items;  /* shop item table */
s32 shop_nitems;
s32 shop_from_menu;
s32 shop_did_setup;
s32 shop_minprice;
s32 timer;

extern ShopMisc shop_parts[6];
extern s32 shop_lx[4];
extern s32 shop_cx[4];
extern s32 shop_rx[4];
extern char *pcol[7];
extern s32 pile_ypos[4];
extern ShopPair shop_powerup_map[64];

/* .bss 0x802897D0-0x8028B5D0 */
static s32 cursor_y[4];
static s32 top_y[4];
static s32 curfreeze[4];
static s32 scroll_flag[4];
static s32 last_available[4];
static s32 pile_maxy[4][3];
static s32 pile_cury[4][3];
static s32 pile_val[4][3];
static s32 pile_type[4][3];
static u8 shop_unused_buf[0x40];
static s32 player_shop_state[4][0xC0];  /* player_shop_state[4] */
static s32 shop_item_ypos[4][0x40];
static s32 shop_skiplist[4][0x40];
static s32 shop_deny_timer[4][0x40];
static void *shop_item_blits[4][0x40];
static s32 shop_player_blits[4][6];
static s32 shop_top_blits[4][5];


/* ===== the shop's .data ===== */
#pragma push
#pragma readonly_strings on
/* The first part name doubles as the .rodata base the functions index. */
const char sShpGold[12] = "SHP_GOLD";
ShopMisc shop_parts[6] = {
    { (char *)sShpGold, 0, 0x140, -10 },
    { "SHP_BONES", 0, 0x140, -10 },
    { "SHP_EXP", 0, 0x140, -10 },
    { "SHOP_SCROLL_1", 0, 0, -20 },
    { "SHOP_SCROLL_2", 0, 0x100, -20 },
    { "S2_BORDER", 0, 0x100, -40 },
};
s32 shop_lx[4] = { 0, 0x80, 0x100, 0x180 };
s32 shop_cx[4] = { 0x40, 0xC0, 0x140, 0x1C0 };
s32 shop_rx[4] = { 0x7A, 0xFA, 0x17A, 0x1FA };
char *pcol[7] = { "YEL", "BLU", "RED", "GRE", "Gold", "Kills", "Exp." };
s32 pile_ypos[4] = { 0x20, 0x34, 0x48, 0x5C };
ShopPair shop_powerup_map[64] = { {0,0}, {0,0}, {0x5,0x200000}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0x6,0x20000}, {0x9,0x80}, {0x5,0x20000000}, {0x5,0x80000}, {0x5,0x10000000}, {0x6,0x400000}, {0x6,0x200000}, {0,0}, {0,0}, {0x9,0x1}, {0,0}, {0x5,0x1}, {0x5,0x2}, {0x5,0x3}, {0x5,0x4}, {0x5,0x100000}, {0x9,0x10}, {0x9,0x40}, {0x9,0x20}, {0x9,0x10000}, {0,0}, {0x9,0x4}, {0x6,0x10000}, {0x9,0x2}, {0x6,0x2008}, {0x5,0x400000}, {0x6,0x80000}, {0x9,0x200000}, {0x9,0x400000}, {0x9,0x100000}, {0x9,0x8} };
#pragma pop


/* ===== do_shop (was auto/text_800988A4.c) ===== */
#pragma push
#define shop_player_blits ((void *(*)[6])shop_player_blits)

extern s32 gGameBusy;
extern s32 gLastRealmLevel;
extern s32 gLastRealmWorld;
extern s32 lbl_80344A28;
extern s32 shop_did_setup;
extern s32 shop_from_menu;
extern s32 shop_nitems;
extern s32 shop_skip_players;

s32 SelectLoadDone(void);
void TransitionBlitHide(void);
void LoadPlyrData(s32, s32, s32);
void MBRemoveBlit(void *);
void AudioCursorSelect(void);
void init_panel_blits(s32);
void AudioTowerFX(s32);
s32 draw_inventory_panel(s32);
void init_inventory_panel(s32);
void end_inventory_panel(s32);
void AudioCountDown(s32);
s32 ShowLoading(void);
s32 sndFxUpdate(s32);
void AudioStopMusicA(void);

#pragma optimize_for_size on

// Per-player work arrays. They are addressed from one base, so they are
// separate statics; the unused ones only keep the offsets.

static inline void HideSprites_800988A4(s32 i) {
    void **spr = shop_player_blits[i];
    if (spr[0] != NULL) {
        mbBlitInit3414((s32)spr[0], 1);
    }
    if (spr[1] != NULL) {
        mbBlitInit3414((s32)spr[1], 1);
    }
    if (spr[2] != NULL) {
        mbBlitInit3414((s32)spr[2], 1);
    }
}

static inline void PushItem_800988A4(s32 i) {
    Player *pl = &gPlayers[i];
    s32 k;
    for (k = 0; k < 3; k++) {
        if (pile_type[i][k] == 0) {
            break;
        }
    }
    pile_cury[i][k] = pile_maxy[i][k];
    pile_maxy[i][k] = pl->gold;
}

static inline void FreeAll_800988A4(s32 i) {
    u32 j;
    s32 k;
    void **spr = shop_player_blits[i];
    void **objs;
    for (j = 0; j < 6; j++) {
        if (spr[j] != NULL) {
            MBRemoveBlit(spr[j]);
            spr[j] = NULL;
        }
    }
    objs = shop_item_blits[i];
    for (k = 0; k < shop_nitems; k++) {
        if (objs[k] != NULL) {
            MBRemoveBlit(objs[k]);
            objs[k] = NULL;
        }
    }
}


s32 do_shop(void) {
    s32 done;
    s32 unused; // keeps done at 0xC(r1)
    Player *p;
    s32 i;
    s32 ret = 1;
    s32 flag = 0;
    s32 ok = SelectLoadDone();

    if (ok != 0 && shop_did_setup == 0) {
        shop_setup();
    }
    WritePlayerInfo(-1);
    if (ok == 0) {
        TransitionBlitShow(0);
        DrawGlowText(0x154, 0x104, sShopText, 1.0f);
        return 0;
    }
    if (shop_skip_players == 0) {
        TransitionBlitHide();
        if (gGameBusy != 0 || lbl_80344A28 != 0) {
            ret = 0;
        } else {
            for (i = 0, p = gPlayers; i < 4; i++, p++) {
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
                            HideSprites_800988A4(i);
                            PushItem_800988A4(i);
                            p->shop_x = 6;
                        } else {
                            p->shop_x++;
                        }
                        break;
                    case 1:
                    case 2:
                    case 3:
                        if (show_gold(i) == 0) {
                            if (PlayerControl[p->index].edges & 0x2000000) {
                                AudioCursorSelect();
                                HideSprites_800988A4(i);
                                p->shop_x = 4;
                                p->shop_sub = 0;
                            }
                        } else {
                            flag = TRUE;
                        }
                        break;
                    case 4:
                        if (shop_show_lv(p, 0) != 0) {
                            if (gLastRealmWorld == 8 && gLastRealmLevel == 3) {
                                p->shop_x = 0x14;
                            } else {
                                p->shop_x++;
                            }
                        }
                        break;
                    case 5:
                        PushItem_800988A4(i);
                        p->shop_x++;
                        break;
                    case 6:
                        if (shop_from_menu == 2) {
                            FreeAll_800988A4(i);
                            p->shop_x = 9;
                            break;
                        }
                        if (p->state == 1 || p->state == 5) {
                            s32 k;
                            mbBlitInit3414((s32)shop_player_blits[p->index][3], 0);
                            mbBlitInit3414((s32)shop_player_blits[p->index][4], 0);
                            for (k = 0; k < shop_nitems; k++) {
                                if (shop_item_blits[p->index][k] != NULL) {
                                    mbBlitInit3414((s32)shop_item_blits[p->index][k], 1);
                                }
                            }
                        }
                        p->shop_x++;
                        /* fallthrough */
                    case 7:
                        show_piles(i);
                        if (do_shopping_8009AA48(i) != 0) {
                            FreeAll_800988A4(i);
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
                            init_panel_blits(i);
                            AudioTowerFX(2);
                            p->shop_x++;
                        }
                        break;
                    case 10:
                        draw_inventory_panel(i);
                        if (PlayerControl[i].edges & 0x2000000) {
                            AudioCursorSelect();
                            init_inventory_panel(i);
                            p->shop_x++;
                        }
                        break;
                    case 11:
                        if (draw_inventory_panel(i) != 0) {
                            end_inventory_panel(i);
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
            AudioCountDown(flag);
        }
    }
    if (ShowLoading() == 0) {
        if (ret != 0) {
            DrawGlowText(0x154, 0x104, sShopText, 1.0f);
        }
        ret = 0;
    }
    if (sndFxUpdate(1) != 0) {
        ret = 0;
    }
    if (ret != 0) {
        AudioStopMusicA();
        if (shop_from_menu == 0) {
            ret = 2;
        }
    }
    return ret;
}
#undef shop_player_blits
#pragma pop


/* ===== shop_show_final_stats (was auto/text_80098FD0.c) ===== */
#pragma push
void AudioCursorSelect(void);

#pragma exceptions on

s32 shop_show_final_stats(Player *p)
{
    char *str = (char *)sShpGold;
    s32 t;
    s32 left;
    s32 x = shop_lx[p->index] + 8;
    s32 done = 0;
    s32 center = shop_cx[p->index];
    PlayerCharStats *stats;
    f32 scale = 0.48f;
    s32 y;
    char buf[0x30];
    f32 time;
    s32 days;
    s32 hours;
    s32 mins;

    t = p->shop_sub & 0xFFFF;
    stats = &p->save.stats[p->character];
    if (t < 0xF000) {
        p->shop_sub += gFrameTicks;
    }
    left = -center;

    y = 0x20;
    DrawGlowText(left, y, str + 0x50, 0.56f);
    y += 0x1C;
    if (t > 0x5A && t < 0x96) {
        DrawGlowText(left, y, str + 0x5C, scale);
    } else {
        DrawTextKeepScale(left, y, 6, 0xFFFFFF, str + 0x5C, scale);
    }
    y += 0x12;
    if (t > 0x5A) {
        sprintf(buf, "%d", stats->enemies_killed);
        DrawGlowText(left, y, buf, scale);
    }
    y += 0x14;
    if (t > 0x96 && t < 0xD2) {
        DrawGlowText(left, y, str + 0x6C, scale);
        y += 0x12;
        DrawGlowText(left, y, str + 0x78, scale);
    } else {
        DrawTextKeepScale(left, y, 6, 0xFFFFFF, str + 0x6C, scale);
        y += 0x12;
        DrawTextKeepScale(left, y, 6, 0xFFFFFF, str + 0x78, scale);
    }
    y += 0x12;
    if (t > 0x96) {
        sprintf(buf, "%d", stats->generators_destroyed);
        DrawGlowText(left, y, buf, scale);
    }
    y += 0x14;
    if (t > 0xD2 && t < 0x10E) {
        DrawGlowText(left, y, str + 0x84, scale);
    } else {
        DrawTextKeepScale(left, y, 6, 0xFFFFFF, str + 0x84, scale);
    }
    y += 0x12;
    if (t > 0xD2) {
        sprintf(buf, "%d", stats->gold_found);
        DrawGlowText(left, y, buf, scale);
    }
    y += 0x14;
    if (t > 0x10E && t < 0x14A) {
        DrawGlowText(left, y, str + 0x90, scale);
    } else {
        DrawTextKeepScale(left, y, 6, 0xFFFFFF, str + 0x90, scale);
    }
    time = stats->total_playtime;
    days = time / 5184000.0;
    time -= 5184000.0 * (f32)days;
    hours = time / 216000.0;
    time -= 216000.0 * (f32)hours;
    mins = time / 3600.0;
    y += 0x12;
    if (t > 0x10E) {
        sprintf(buf, "%d Days", days);
        DrawGlowText(left, y, buf, scale);
        y += 0x12;
        sprintf(buf, str + 0xA0, hours);
        DrawGlowText(left, y, buf, scale);
        y += 0x12;
        sprintf(buf, str + 0xAC, mins);
        DrawGlowText(left, y, buf, scale);
    }
    if (t >= 0x14A) {
        done = 1;
    }
    if (done) {
        if (PlayerControl[p->index].edges & 0x02000000) {
            AudioCursorSelect();
            p->shop_sub = 0;
            return 1;
        }
        MBNewTempBlit(button_x_tex, x + 8, 0x118, 0x10, 0x10);
        DrawGlowText(x + 0x20, 0x118, str + 0xB8, 0.5f);
    }
    {
        f32 tscale = 0.45f;
        DrawTextKeepScale(left, 8, 6, 0, "Stats", tscale);
    }
    return 0;
}
#pragma pop


/* ===== shop_show_lv (was auto/text_80099410.c) ===== */
#pragma push
extern void AudioCursorSelect(void);
extern s32 ExpToLevel(s32 exp);
extern void AudioExp(s32 pad, s32 mode);
extern void PlayerUpdateAtts(Player *pl, s32 cls, PlayerSaveAttributes *expslot);
extern char *GetStringText(s32 id, s32 sub, s32 mode);
extern char *GetStringListText(s32 id, s32 sub, s32 line, s32 mode);
extern void DrawStringText(s32 x, s32 y, s32 font, u32 rgb, s32 msg, ...);

#pragma optimize_for_size on
#pragma exceptions on

s32 shop_show_lv(Player *pl, s32 final)
{
    char* fmts;
    PlayerSaveAttributes *exps;
    s32 xcol;
    s32 anim;
    s32 x1;
    s32 x2;
    s32 rowgate;
    s32 done;
    s32 lvl;
    s32 tick;
    s32 hl;
    s32 chg;
    f32 kScale;
    u8 _spare[24];
    f32 d1;
    f32 d2;
    f32 d3;
    f32 d4;
    char buf[20];

    kScale = 0.48f;
    exps = &pl->save_backup.atts[pl->character];
    fmts = (char *)sShpGold;
    x1 = shop_lx[pl->index] + 8;
    x2 = shop_lx[pl->index] + 88;
    xcol = shop_cx[pl->index];
    tick = pl->shop_sub & 0xFFFF;
    done = 0;
    lvl = ExpToLevel(exps->exp);
    if (final == 0) {
        if (lvl == pl->level) {
            return 1;
        }
        anim = 1;
        rowgate = 90;
    } else {
        lvl = pl->level;
        anim = 0;
        rowgate = 30;
    }
    if (pl->shop_sub == 0) {
        if (final == 0) {
            AudioExp(pl->index, 1);
        }
        pl->shop_sub += 1;
    }
    if (tick < 0xF000) {
        pl->shop_sub += gFrameTicks;
    }
    sprintf(buf, fmts + 196, pl->level);
    if (anim != 0) {
        DrawGlowText(-xcol, 32, buf, 0.75f);
    } else {
        DrawTextKeepScale(-xcol, 32, 6, 0xFFFFFF, buf, 0.75f);
    }
    {
        s32 lv = pl->level;
        s32 tens = lv / 10;
        char* name;
        if (lv == 99) {
            name = GetStringText(21, 0, 0);
        } else if (lv < 10) {
            name = GetStringText(23, pl->character, 0);
        } else {
            name = GetStringListText(0, pl->character, tens >> 1, 0);
        }
        xcol = -xcol;
        DrawTextKeepScale(xcol, 64, 6, 0xFFFFFF, name, 0.6f);
    }
    {
        s32 old = pl->level;
        pl->level = lvl;
        PlayerUpdateAtts(pl, pl->character, exps);
        d1 = pl->att_fight - pl->shop_dfight;
        d2 = pl->att_armor - pl->shop_darmor;
        d3 = pl->att_magic - pl->shop_dmagic;
        d4 = pl->att_speed - pl->shop_dspeed;
        pl->level = old;
        PlayerUpdateAtts(pl, pl->character, 0);
    }
    chg = (d1 != pl->att_fight);
    if (d1 != pl->att_fight && tick > rowgate && tick < rowgate + 60) {
        DrawGlowText(x1, 96, fmts + 208, kScale);
    } else {
        DrawTextKeepScale(x1, 96, 6, 0xFFFFFF, fmts + 208, kScale);
    }
    if (chg != 0 && tick > rowgate) {
        sprintf(buf, "%d", (s32)pl->att_fight);
        DrawGlowText(x2, 96, buf, kScale);
    } else {
        sprintf(buf, "%d", (s32)d1);
        DrawTextKeepScale(x2, 96, 6, 0xFFFFFF, buf, kScale);
    }
    if (chg != 0) {
        rowgate += 60;
    }
    chg = (d2 != pl->att_armor);
    if (d2 != pl->att_armor && tick > rowgate && tick < rowgate + 60) {
        DrawGlowText(x1, 116, "Armor", kScale);
    } else {
        DrawTextKeepScale(x1, 116, 6, 0xFFFFFF, "Armor", kScale);
    }
    if (chg != 0 && tick > rowgate) {
        sprintf(buf, "%d", (s32)pl->att_armor);
        DrawGlowText(x2, 116, buf, kScale);
    } else {
        sprintf(buf, "%d", (s32)d2);
        DrawTextKeepScale(x2, 116, 6, 0xFFFFFF, buf, kScale);
    }
    if (chg != 0) {
        rowgate += 60;
    }
    chg = (d3 != pl->att_magic);
    if (d3 != pl->att_magic && tick > rowgate && tick < rowgate + 60) {
        DrawGlowText(x1, 136, "Magic", kScale);
    } else {
        DrawTextKeepScale(x1, 136, 6, 0xFFFFFF, "Magic", kScale);
    }
    if (chg != 0 && tick > rowgate) {
        sprintf(buf, "%d", (s32)pl->att_magic);
        DrawGlowText(x2, 136, buf, kScale);
    } else {
        sprintf(buf, "%d", (s32)d3);
        DrawTextKeepScale(x2, 136, 6, 0xFFFFFF, buf, kScale);
    }
    if (chg != 0) {
        rowgate += 60;
    }
    chg = (d4 != pl->att_speed);
    if (d4 != pl->att_speed && tick > rowgate && tick < rowgate + 60) {
        DrawGlowText(x1, 156, "Speed", kScale);
    } else {
        DrawTextKeepScale(x1, 156, 6, 0xFFFFFF, "Speed", kScale);
    }
    if (chg != 0 && tick > rowgate) {
        sprintf(buf, "%d", (s32)pl->att_speed);
        DrawGlowText(x2, 156, buf, kScale);
    } else {
        sprintf(buf, "%d", (s32)d4);
        DrawTextKeepScale(x2, 156, 6, 0xFFFFFF, buf, kScale);
    }
    if (chg != 0) {
        rowgate += 60;
    }
    if (final != 0) {
        exps = (PlayerSaveAttributes *)0;
    } else {
        exps = (PlayerSaveAttributes *)1;
    }
    if ((s32)exps != 0 && tick > rowgate && tick < rowgate + 60) {
        DrawGlowText(x1, 188, "Max", kScale);
        DrawGlowText(x1, 204, "Health", kScale);
    } else {
        DrawTextKeepScale(x1, 188, 6, 0xFFFFFF, "Max", kScale);
        DrawTextKeepScale(x1, 204, 6, 0xFFFFFF, "Health", kScale);
    }
    if ((s32)exps != 0 && tick > rowgate) {
        sprintf(buf, "%d", (s32)player_max_health(pl));
        DrawGlowText(x2, 196, buf, kScale);
        pl->shop_sub |= 0x10000;
    } else {
        s32 v = (s32)player_max_health(pl);
        if (final == 0) {
            v = (s32)(v - 100.0 * (pl->level - lvl));
        }
        sprintf(buf, "%d", v);
        DrawTextKeepScale(x2, 196, 6, 0xFFFFFF, buf, kScale);
    }
    if ((s32)exps != 0) {
        rowgate += 60;
    }
    if (final == 0) {
        if (pl->level == 25) {
            DrawStringText(xcol, 224, 6, 0xFF80C0, 184, pl->char_type);
        }
        if (pl->level == 50) {
            DrawStringText(xcol, 224, 6, 0xFF80C0, 185, pl->char_type);
        }
    }
    if (tick >= rowgate) {
        done = 1;
    }
    if (done != 0) {
        if (PlayerControl[pl->index].edges & 0x2000000) {
            AudioCursorSelect();
            pl->shop_sub = 0;
            return 1;
        }
        MBNewTempBlit(button_x_tex, x1 + 8, 280, 16, 16);
        DrawGlowText(x1 + 32, 280, fmts + 184, 0.5f);
    }
    DrawTextKeepScale(xcol, 8, 6, 0, "Stats", 0.45f);
    return 0;
}
#pragma pop


/* ===== show_piles (was auto/text_80099CC4.c) ===== */
#pragma push
extern s32 PILE_TOPY;
extern s32 PILE_BOTY;
extern s32 PILE_MINY;
#pragma optimize_for_size on
s32 show_piles(s32 arg0) {
    Player *player;
    s32 val;
    s32 i;
    s32 (*row)[3];
    s32 range;
    s32 cur;
    s32 target;
    f32 f;
    u32 obj;
    s32 step;
    s32 ret;

    row = pile_type;
    player = &gPlayers[arg0];
    step = gFrameTicks + (gFrameTicks >> 1);
    ret = 1;
    range = PILE_BOTY - PILE_TOPY - PILE_MINY;
    for (i = 0; i < 3; i++) {
        if (row[arg0][i] == 0) {
            break;
        }
    }
    obj = (u32)shop_player_blits[arg0][0];
    if (obj == 0) {
        return 1;
    }
    val = player->gold;
    target = PILE_MINY + val * range / (pile_maxy[arg0][i] + 1);
    cur = pile_cury[arg0][i];
    if (val == 0) {
        mbBlitInit3414(obj, 1);
    } else {
        mbBlitInit3414(obj, 0);
        if (target < cur) {
            cur -= step;
            ret = 0;
            if (cur < target) {
                cur = target;
            }
        } else {
            cur = target;
        }
        f = (f32)cur / 256.0;
        mbBlitCalcY(obj, PILE_BOTY - cur);
        mbBlitProject(obj, 0, cur);
        mbBlitSetupVerts(obj, 0.0f, 1.0f, 0.0f, f);
        pile_cury[arg0][i] = cur;
    }
    return ret;
}
#pragma optimize_for_size reset
#pragma pop


/* ===== show_gold (was auto/text_80099E5C.c) ===== */
#pragma push
/* The .data tables are addressed from one base (shop_parts); the view
   below names that layout. */
#define shop_parts (*(ShopTables *)shop_parts)
typedef struct {
    ShopMisc parts[6];  /* shop_parts */
    s32 left_x[4];      /* shop_lx */
    s32 center_x[4];    /* shop_cx */
    u8 pad80[0x10];     /* shop_rx */
    char *labels[7];    /* pcol: colors, then Gold/Kills/Exp. */
    s32 label_y[4];     /* pile_ypos */
} ShopTables;

#pragma exceptions on
#pragma optimize_for_size on
s32 show_gold(s32 arg0) {
    char buf[32];
    s32 y;
    u32 step;
    s32 flag;
    s32 *pCur;
    s32 *pIdx;
    ShopTables *t = &shop_parts;
    s32 i;
    s32 done;
    s32 max;
    s32 x;
    s32 obj;
    s32 cur;

    step = gFrameTicks;
    step += step >> 1;
    y = t->center_x[arg0];
    done = 0;
    x = t->left_x[arg0];
    for (i = 0; i < 3; i++) {
        s32 n;

        obj = shop_player_blits[arg0][*(pIdx = &pile_type[arg0][i])];
        pCur = &pile_cury[arg0][i];
        max = pile_maxy[arg0][i];
        cur = *pCur;
        flag = 0;

        if (done != 0) {
            mbBlitInit3414(obj, 1);
        } else {
            f32 scale;

            mbBlitInit3414(obj, 0);
            if (cur < max) {
                cur += step;
                if (cur > max) {
                    cur = max;
                }
                done = i + 1;
                flag = 1;
            } else {
                cur = max;
            }
            scale = (f32)cur / 256.0;
            mbBlitCalcY(obj, PILE_BOTY - cur);
            mbBlitProject(obj, 0, cur);
            mbBlitSetupVerts(obj, 0.0f, 1.0f, 0.0f, scale);
            *pCur = cur;
        }
        n = t->label_y[*pIdx];
        sprintf(buf, "%s: %d", t->labels[*pIdx + 4], pile_val[arg0][i]);
        if (flag) {
            DrawGlowText(x + 0x10, n, buf, 0.5f);
        } else {
            DrawTextKeepScale(x + 0x10, n, 6, 0xFFFFFF, buf, 0.5f);
        }
    }
    {
        s32 n = t->label_y[3];
        if (done == 0) {
            DrawGlowText(x + 0x20, n, sShopContinue, 0.5f);
            MBNewTempBlit(button_x_tex, x + 0x10, n - 3, 0x14, 0x14);
        }
    }
    DrawTextKeepScale(-y, 8, 6, 0, "Stats", 0.45f);
    return done;
}
#undef shop_parts
#pragma pop


/* ===== init_piles (was auto/text_8009A0AC.c) ===== */
#pragma push
static inline s32 Clamp9A0AC(s32 v, s32 lo, s32 hi) {
    return (v < lo) ? lo : (v > hi) ? hi : v;
}


extern level_data *gCurLevel;
extern s32 sWorldDataConst;
void ResolveWorldData(s32);
#pragma optimize_for_size on
void init_piles(s32 player) {
    Player *p;
    s32 range;
    s32 dA, dC, dB;
    s32 cA, cC, cB;
    s32 iA, iC, iB;
    s32 k;

    p = &gPlayers[player];
    range = PILE_BOTY - PILE_TOPY;
    ResolveWorldData((gLastRealmWorld << 8) | (u8)gLastRealmLevel);
    dA = p->gold - p->save_backup.stuff[p->character].gold;
    dB = (p->save.stats[p->character].enemies_killed + p->save.stats[p->character].generators_destroyed)
       - (p->save_backup.stats[p->character].enemies_killed + p->save_backup.stats[p->character].generators_destroyed);
    dC = p->exp - p->save_backup.atts[p->character].exp;
    cA = dA * range / (gCurLevel->shop_maxgold + 1);
    cA = Clamp9A0AC(cA, 0x40, range);
    cB = dB * range / (gCurLevel->shop_maxkills + 1);
    cB = (cB < 0x40) ? 0x40 : (cB > range) ? range : cB;
    cC = dC * range / (gCurLevel->shop_maxexp + 1);
    cC = (cC < 0x40) ? 0x40 : (cC > range) ? range : cC;
    if (cA >= cC && cA >= cB) {
        if (cC >= cB) {
            iA = 0;
            iC = 1;
            iB = 2;
        } else {
            iA = 0;
            iB = 1;
            iC = 2;
        }
    } else if (cC >= cA && cC >= cB) {
        if (cA >= cB) {
            iC = 0;
            iA = 1;
            iB = 2;
        } else {
            iC = 0;
            iB = 1;
            iA = 2;
        }
    } else if (cA >= cC) {
        iB = 0;
        iA = 1;
        iC = 2;
    } else {
        iB = 0;
        iC = 1;
        iA = 2;
    }
    pile_type[player][iA] = 0;
    pile_type[player][iC] = 2;
    pile_type[player][iB] = 1;
    for (k = 0; k < 3; k++) {
        pile_cury[player][k] = PILE_MINY;
    }
    pile_maxy[player][iA] = cA;
    pile_maxy[player][iC] = cC;
    pile_maxy[player][iB] = cB;
    pile_val[player][iA] = dA;
    pile_val[player][iC] = dC;
    pile_val[player][iB] = dB;
    ResolveWorldData(sWorldDataConst);
}
#pragma pop




/* Strings of the shop's functions (.rodata+0x44..0xE8, 0x8011495C), defined
   after the functions that address them (sShopText / sShopContinue views;
   they also index from the .rodata base sShpGold). Placed here, after the
   .data part names' literals and before shop_setup's literals. */
#pragma push
#pragma readonly_strings on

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
#pragma pop

/* ===== shop_setup (was auto/text_8009A314.c) ===== */
#pragma push
#pragma exceptions on





void LoadTowerAndSelect(void);
s32 AudioFindPlayerSlot(s32 player, s32 a, s32 b);
void MBBlitSetColor4(s32 obj, u32 c0, u32 c1, u32 c2, u32 c3);
void mbBlitCalcWidth(s32 obj, s32 x, s32 y, f32 z);
void mbBlitCvtCoord(s32 obj, f32 z);
void mbBlitUpdateEntry(s32 obj, s32 a, s32 flags);
s32 mbNewBlitSized(char *name, s32 x, s32 y, s32 w, s32 h);
s32 MBNewBlit(char *name, s32 x, s32 y);

#pragma readonly_strings on




extern s32 timer;

static inline s32 fn_8009A314_find(s32 player, ShopItem *item) {
    if (ItemDefValid(item)) {
        return AudioFindPlayerSlot(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline s32 fn_8009A314_owns(s32 player, ShopItem *item) {
    if (fn_8009A314_find(player, item) >= 0) {
        return 1;
    }
    if (PlayerItemState(player, item) >= 0) {
        return 1;
    }
    return 0;
}

static inline void fn_8009A314_setFlags(s32 player) {
    ShopItem *item;
    s32 *flags;
    s32 j;

    item = &shop_items[1];
    flags = player_shop_state[player];
    for (j = 1; j < shop_nitems; j++) {
        flags[j] = 0;
        if (fn_8009A314_owns(player, item)) {
            flags[j] |= 4;
        }
        if (calculate_player_shopping_parameters_8009C0F0(player, item)) {
            flags[j] |= 2;
        }
        item++;
    }
}

static inline void fn_8009A314_setLocked(s32 player) {
    s32 j;

    for (j = 1; j < shop_nitems; j++) {
        if (calculate_player_shopping_parameters_8009C0F0(player, &shop_items[j]) || fn_8009A314_owns(player, &shop_items[j])) {
            shop_skiplist[player][j] = 0;
        } else {
            shop_skiplist[player][j] = 1;
        }
    }
}

#pragma optimize_for_size on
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
  if (shop_skip_players != 0)
  {
    TransitionBlitShow(0);
  }
  if (shop_skip_players == 0)
  {
    for (i = 0; i < 4; i++)
    {
      s32 cls = gPlayers[i].class_id;
      sprintf(buf, "S1_PLYR%d", i + 1);
      shop_top_blits[i][0] = mbNewBlitSized(buf, shop_lx[i], 0, 0x80, -1);
      sprintf(buf, "S2_PLYR%d", i + 1);
      shop_top_blits[i][1] = mbNewBlitSized(buf, shop_lx[i], 0x100, 0x80, -1);
      sprintf(buf, "S1_BORDER");
      shop_top_blits[i][2] = mbNewBlitSized(buf, shop_lx[i], 0, 0x80, -1);
      sprintf(buf, "S2_BORDER");
      shop_top_blits[i][3] = mbNewBlitSized(buf, shop_lx[i], 0x100, 0x80, -1);
      sprintf(buf, "SHOP_TOP_%s", pcol[cls]);
      shop_top_blits[i][4] = MBNewBlit(buf, shop_lx[i] + 0x20, 0);
      if (gPlayers[i].state == 0)
      {
        mbBlitInit3414(shop_top_blits[i][4], 1);
      }
      mbBlitCvtCoord(shop_top_blits[i][0], 64000.0f);
      mbBlitCvtCoord(shop_top_blits[i][1], 64000.0f);
      mbBlitCvtCoord(shop_top_blits[i][2], 63900.0f);
      mbBlitCvtCoord(shop_top_blits[i][3], 63900.0f);
      mbBlitCvtCoord(shop_top_blits[i][4], 63800.0f);
      mbBlitUpdateEntry(shop_top_blits[i][2], -1, 0x4000);
      MBBlitSetColor4(shop_top_blits[i][2], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
      mbBlitUpdateEntry(shop_top_blits[i][3], -1, 0x4000);
      MBBlitSetColor4(shop_top_blits[i][3], 0x80808080, 0x80808080, 0x80808080, 0x80808080);
    }
  }
  for (i = 0, p = gPlayers; i < 4; i++, p++)
  {
    p->shop_sub = (p->shop_x = (p->shop_y = 0));
    setup_player_display(i);
    if (shop_skip_players == 0)
    {
      for (j = 0; j < 6; j++)
      {
        shop_player_blits[i][j] = 0;
      }

      for (j = 0; j < shop_nitems; j++)
      {
        shop_item_blits[i][j] = 0;
        shop_skiplist[i][j] = 0;
        shop_deny_timer[i][j] = 0;
      }

      if ((p->state == 1) || (p->state == 5))
      {
        s32 x = shop_lx[i] + 0x14;
        ShopItem *item;
        for (k = 0, part = shop_parts; k < 6; k++, part++)
        {
          shop_player_blits[i][k] = mbNewBlitSized(part->blit, shop_lx[i], part->yoff, -1, -1);
          mbBlitCalcWidth(shop_player_blits[i][k], part->xoff + shop_lx[i], part->yoff, part->zoff + 0xFA00);
          mbBlitInit3414(shop_player_blits[i][k], 1);
        }

        last_available[i] = 0;
        for (j = 0, item = shop_items; j < shop_nitems; j++, item++)
        {
          if (p->gold >= item->price)
          {
            last_available[i]++;
          }
          shop_item_blits[i][j] = (void *)MBNewBlit(item->blit, x, 0);
          mbBlitInit3414((s32)shop_item_blits[i][j], 1);
        }

        shop_item_ypos[i][0] = -1;
        fn_8009A314_setFlags(i);
        fn_8009A314_setLocked(i);
      }
    }
  }
  WritePlayerInfo(-1);
  timer = 0;
  shop_did_setup = 1;
}
#pragma pop


/* ===== init_shop (was auto/text_8009A908.c) ===== */
#pragma push
#pragma exceptions on

extern s32 gGameBusy, gGameMode, good_wiz_exit_now, good_wiz_exit_timer, level_exit_code, shop_did_setup, shop_from_menu, shop_skip_players;
void AudioReset(s32);
void AudioEmptyCb2(void);
void AllocMBMem(void);
void GameDataInit(s32, s32, s32);
void PlayersRestoreHealth(void);
void SelectLoadStart(void);
void ShopMusicStart(void);
void AudioStopSelect(void);
void AudioSelectReset(void);
void towerUpdateCurWorldObj(void);
void InitErrors(s32, s32);
#pragma optimize_for_size on
void init_shop(s32 arg0) {
    s32 i;
    Player *p;
    s32 n;
    shop_from_menu = arg0;
    gGameMode = 0x4012;
    gGameBusy = 0;
    good_wiz_exit_timer = 0;
    good_wiz_exit_now = 0;
    shop_skip_players = 0;
    shop_did_setup = 0;
    if (arg0 != 0) {
        towerUpdateCurWorldObj();
        PlayersRestoreHealth();
    }
    if (level_exit_code >= 2 && level_exit_code != 0xC) {
        shop_skip_players = 1;
        return;
    }
    p = gPlayers;
    for (n = 0; n < 4; n++, p++) {
        if (p->state == 5 || p->state == 1) break;
    }
    if (n == 4) shop_skip_players = 1;
    level_exit_code = 0;
    AudioStopSelect();
    AudioSelectReset();
    AudioReset(0);
    AudioEmptyCb2();
    if (shop_skip_players == 0) ShopMusicStart();
    InitErrors(2, -1);
    GameDataInit(-1, 0, -1);
    TransitionBlitShow(0);
    for (i = 0; i < 4; i++) setup_player_display(i);
    SelectLoadStart();
    if (shop_skip_players != 0) TransitionBlitShow(0);
    AllocMBMem();
}
#pragma optimize_for_size reset
#pragma pop


/* ===== do_shopping_8009AA48 (was auto/text_8009AA48.c) ===== */
#pragma push
#pragma exceptions on




#pragma readonly_strings on




extern s32 gItemBodyHiMax;
extern s32 gItemBodyLoMax;

s32 new_left(s32 player);
s32 new_right(s32 player);
s32 new_menu_back(s32 player);
s32 new_ctrl(u32 mask, s32 player);
void AudioClick(s32 player, s32 snd);
s32 AudioFindPlayerSlot(s32 player, s32 a, s32 b);
void AudioPickup(s32 player);
void AudioBuzzer(void);
void PlayerProcessPowerups(Player *p);
void PlayerAddPowerup(Player *p, s32 type, s32 mask, f32 amount, f32 scale);
void PlayerIncSpeed(Player *p, s32 n);
void PlayerIncMagic(Player *p, s32 n);
void PlayerIncArmor(Player *p, s32 n);
void PlayerIncFight(Player *p, s32 n);
s32 heal_player(Player *p, f32 amount);
s32 RandInt(s32 n);

static inline s32 fn_8009AA48_find(s32 player, ShopItem *item) {
    if (ItemDefValid(item)) {
        return AudioFindPlayerSlot(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline s32 fn_8009AA48_owns(s32 player, ShopItem *item) {
    if (fn_8009AA48_find(player, item) >= 0) {
        return 1;
    }
    if (PlayerItemState(player, item) >= 0) {
        return 1;
    }
    return 0;
}

static inline s32 fn_8009AA48_hasPair(ShopItem *item) {
    if (shop_powerup_map[item->type].kind != 0 && shop_powerup_map[item->type].mask != 0) {
        return 1;
    }
    return 0;
}

static inline s32 fn_8009AA48_findPair(s32 player, ShopItem *item) {
    if (fn_8009AA48_hasPair(item)) {
        return AudioFindPlayerSlot(player, shop_powerup_map[item->type].kind, shop_powerup_map[item->type].mask);
    }
    return -1;
}

static inline void fn_8009AA48_removePower(Player *p, s32 slot) {
    p->powerup[slot].timeleft = 0.0f;
    p->powerup[slot].attributeadd = (s32)(p->powerup[slot].specialflags = p->powerup[slot].type = 0);
}


static inline void fn_8009AA48_count(s32 player, Player *p, s32 *count) {
    s32 i;
    ShopItem *item;

    *count = 0;
    for (i = 0, item = shop_items; i < shop_nitems; i++, item++) {
        if (p->gold >= item->price || fn_8009AA48_owns(player, item)) {
            *count = i;
        }
    }
    (*count)++;
}

static inline void fn_8009AA48_setFlags(s32 player) {
    s32 i;
    ShopItem *item;

    for (item = &shop_items[1], i = 1; i < shop_nitems; item++, i++) {
        player_shop_state[player][i] = 0;
        if (fn_8009AA48_owns(player, item)) {
            player_shop_state[player][i] |= 4;
        }
        if (calculate_player_shopping_parameters_8009C0F0(player, item)) {
            player_shop_state[player][i] |= 2;
        }
    }
}

#pragma readonly_strings on
#pragma optimize_for_size on
s32 do_shopping_8009AA48(s32 player) {
    s32 result = 0;
    s32 speed;
    u8 unused[0x44];
    Player *p = &gPlayers[player];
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
    cursor_y[player] = p->shop_y - top_y[player];

    do {
        if (new_left(player)) {
            if (!played) {
                AudioClick(player, 0);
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
        if (new_right(player)) {
            if (!played) {
                AudioClick(player, 1);
                played = 1;
            }
            if (curfreeze[player]) {
                speed = curfreeze[player] + 1;
            }
            if (--p->shop_y < 0) {
                fn_8009AA48_count(player, p, &last_available[player]);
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
        price = shop_items[p->shop_y].price;
    } while (shop_skiplist[player][p->shop_y] != 0);

    if (curfreeze[player] == 0) {
        buy = new_ctrl(0x02000000, player);
        sell = new_ctrl(0x01000000, player);
    } else {
        buy = 0;
        sell = 0;
    }

    if (sell && (player_shop_state[player][p->shop_y] & 4)) {
        switch (shop_items[p->shop_y].type) {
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
            if (fn_8009AA48_hasPair(&shop_items[p->shop_y])) {
                fn_8009AA48_removePower(p, fn_8009AA48_findPair(player, &shop_items[p->shop_y]));
                sold = 1;
            }
            break;
        }
        if (sold) {
            p->gold += shop_items[p->shop_y].price * 3 / 4;
            AudioPickup(player);
            PlayerProcessPowerups(p);
        } else {
            AudioBuzzer();
        }
    }

    if (buy) {
        if (p->gold >= shop_items[p->shop_y].price) {
            bought = 1;
            switch (shop_items[p->shop_y].type) {
            case 0:
            default:
                result = 1;
                break;
            case 1:
                if (p->keys < gItemBodyLoMax) {
                    p->keys++;
                } else {
                    bought = 0;
                }
                break;
            case 2:
                PlayerAddPowerup(p, 5, 0x200000, 0.0f, 90.0f);
                break;
            case 3:
                if (p->numpotions < gItemBodyHiMax) {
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
                heal_player(p, shop_items[p->shop_y].amount);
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
        fn_8009AA48_setFlags(player);
        for (i = 1; i < shop_nitems; i++) {
            if (calculate_player_shopping_parameters_8009C0F0(player, &shop_items[i]) || fn_8009AA48_owns(player, &shop_items[i])) {
                shop_skiplist[player][i] = 0;
            } else {
                shop_skiplist[player][i] = 1;
            }
        }
        shop_deny_timer[player][p->shop_y] = 30;
        while (p->gold < shop_items[p->shop_y].price || shop_skiplist[player][p->shop_y] != 0) {
            p->shop_y--;
        }
        if (p->shop_y < top_y[player]) {
            top_y[player] = p->shop_y;
            fn_8009AA48_count(player, p, &last_available[player]);
            wrapped = 1;
        }
        for (i = p->shop_y + 1; i < shop_nitems; i++) {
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
    DrawTextKeepScale(-shop_cx[player], 8, 6, 0, "Shop", 0.45f);
    return result;
}
#pragma pop


/* ===== write_shop_menu (was auto/text_8009B7E0.c) ===== */
#pragma push


void MBFontMsgSetAlpha(s32 obj, u32 alpha);
s32 DrawGlowTextMLines(s32 x, s32 y, char *str, f32 scale);
u32 MBSetFontAlpha(u32 alpha);
s32 DrawTextMLines(s32 x, s32 y, s32 font, s32 color, char *str, f32 scale);

static inline void SetAlpha_8009B7E0(s32 text, u32 alpha) {
    if ((u32)text != 0) {
        MBFontMsgSetAlpha(text, alpha);
    }
}

static inline void DrawPrice_8009B7E0(s32 selected, s32 x, s32 y, s32 color, char *str, u32 alpha) {
    if (selected) {
        DrawGlowText(x, y, str, 0.5f);
    } else {
        SetAlpha_8009B7E0(DrawTextKeepScale(x, y, 6, color, str, 0.5f), alpha);
    }
}

static inline s32 DrawDesc_8009B7E0(s32 selected, s32 x, s32 y, s32 color, ShopItem *item, u32 alpha) {
    u32 old;
    s32 h;

    if (selected) {
        h = DrawGlowTextMLines(x, y, item->desc, 0.5 * item->scale);
    } else {
        old = MBSetFontAlpha(alpha);
        h = DrawTextMLines(x, y, 6, color, item->desc, 0.5 * item->scale);
        MBSetFontAlpha(old);
    }
    return h;
}

static inline s32 IsSelected_8009B7E0(s32 i, Player *p) {
    if (i == p->shop_y) {
        return 1;
    }
    return 0;
}

#pragma exceptions on
#pragma optimize_for_size on
extern s32 shop_dim_dy;
extern s32 shop_topy;
extern s32 shop_boty;



void mbBlitCalcRect(s32 obj, s32 *x, s32 *y, f32 *z);
s32 MBBlitGetTex(s32 obj);
void MBBlitSetAlpha(s32 obj, u32 alpha);
void MBFontMsgSetAlpha(s32 obj, u32 alpha);
s32 DrawGlowTextMLines(s32 x, s32 y, char *str, f32 scale);
u32 MBSetFontAlpha(u32 alpha);
s32 DrawTextMLines(s32 x, s32 y, s32 font, s32 color, char *str, f32 scale);
s32 MBOX_FindTexture(char *name, s32 arg1);
#pragma exceptions on
#pragma optimize_for_size on
#pragma exceptions on
#pragma optimize_for_size on
s32 write_shop_menu(s32 player, s32 speed) {
    Player *p = &gPlayers[player];
    s32 moved = 0;
    s32 moreUp = 0;
    s32 moreDown = 0;
    s32 top;
    s32 i;
    char buf[0x20];
    s32 y;

    if (speed > 0 && speed < 2) {
        speed = 2;
    }
    if (shop_item_ypos[player][0] == -1) {
        speed = -1;
    }
    calc_shop_ypos(player);
    scroll_flag[player] = 0;

    top = shop_topy + (shop_boty - shop_topy) / 2;
    if (top + shop_item_ypos[player][0] > shop_topy) {
        top = shop_topy - shop_item_ypos[player][0];
    }
    if (top + shop_item_ypos[player][shop_nitems - 1] < shop_boty) {
        top = shop_boty - shop_item_ypos[player][shop_nitems - 1];
    }

    for (i = 0; i < shop_nitems; i++) {
        s32 target = shop_item_ypos[player][i];
        s32 obj = (s32)shop_item_blits[player][i];
        ShopItem *item = &shop_items[i];
        s32 color;
        s32 selected;
        s32 alpha;
        s32 price;

        target = top + target;
        if (shop_deny_timer[player][i] > 0) {
            if ((shop_deny_timer[player][i] -= gFrameTicks) < 0) {
                shop_deny_timer[player][i] = 0;
            }
            color = 0xFF0000;
        } else {
            color = 0;
        }
        selected = IsSelected_8009B7E0(i, p);
        mbBlitCalcRect(obj, 0, &y, 0);
        if (y - target < -1 || y - target > 1) {
            if (speed < 0) {
                y = target;
            } else {
                scroll_flag[player] = 1;
                if (y > target) {
                    y -= gFrameTicks * speed;
                    if (y < target) {
                        y = target;
                    }
                    moved = 1;
                } else if (y < target) {
                    y += gFrameTicks * speed;
                    if (y > target) {
                        y = target;
                    }
                    moved = 1;
                }
            }
            mbBlitCalcY(obj, y);
        }

        if (y < shop_topy - shop_dim_dy) {
            alpha = 0x100;
            if (shop_skiplist[player][i] == 0) {
                moreUp = 1;
            }
        } else if (y < shop_topy) {
            s32 a = (shop_topy - y) * 0x1FE / shop_dim_dy;
            alpha = a;
            if (a > 0xFF) {
                alpha = 0xFF;
            }
            if (shop_skiplist[player][i] == 0) {
                moreUp = 1;
            }
        } else if (y > shop_boty + shop_dim_dy) {
            alpha = 0x100;
            if (shop_skiplist[player][i] == 0) {
                moreDown = 1;
            }
        } else if (y > shop_boty) {
            s32 a = (y - shop_boty) * 0x1FE / shop_dim_dy;
            alpha = a;
            if (a > 0xFF) {
                alpha = 0xFF;
            }
            if (shop_skiplist[player][i] == 0) {
                moreDown = 1;
            }
        } else {
            alpha = 0;
        }

        if (alpha >= 0x100) {
            mbBlitInit3414(obj, 1);
        } else {
            s32 visible;
            s32 n;

            if (alpha == 0 && shop_skiplist[player][i] != 0) {
                alpha = 0xA0;
            }
            visible = MBBlitGetTex(obj);
            if (visible == 0) {
                mbBlitInit3414(obj, 1);
            } else {
                mbBlitInit3414(obj, 0);
                MBBlitSetAlpha(obj, alpha);
            }
            n = item->price;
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
                sprintf(buf, "B:%d", price);
                DrawPrice_8009B7E0(selected, px, ty, color, buf, alpha);
                if (*flags & 4) {
                    ty = y + 0xC;
                    sprintf(buf, "S:%d", price * 3 / 4);
                    DrawPrice_8009B7E0(selected, px, ty, color, buf, alpha);
                }
            }
            if (visible > 0) {
                y += 0x20;
            } else {
                y += 0xC;
            }
            if (item->desc[0] != 0) {
                y += DrawDesc_8009B7E0(selected, -shop_cx[player], y, color, item, alpha);
            }
        }
    }

    if (moreUp) {
        MBNewTempBlit(MBOX_FindTexture("MORE_UP", 0), shop_cx[player] - 0x20, shop_topy - 0x28, -1, -1);
    }
    if (moreDown) {
        MBNewTempBlit(MBOX_FindTexture("MORE_DOWN", 0), shop_cx[player] - 0x20, shop_boty + 0x38, -1, -1);
    }
    if (speed > 0 && moved) {
        return speed;
    }
    return 0;
}
#pragma pop


/* ===== calc_shop_ypos (was auto/text_8009BE24.c) ===== */
#pragma push

s32 MBBlitGetTex(s32 obj);
s32 TextHeightMLines(s32 font, char *str, f32 scale);

#pragma exceptions on
#pragma optimize_for_size on
void calc_shop_ypos(s32 player) {
    Player *p = &gPlayers[player];
    s32 *pos = shop_item_ypos[player];
    ShopItem *item;
    s32 i;
    s32 y;
    s32 base;
    s32 count;

    y = 0;
    for (i = 0; i < shop_nitems; i++) {
        pos[i] = y;
        item = &shop_items[i];
        if (MBBlitGetTex((s32)shop_item_blits[player][i]) > 0) {
            y += 0x18;
        }
        if (item->desc[0] != 0) {
            y += TextHeightMLines(6, item->desc, 0.5 * item->scale);
            y += 0x10;
        }
    }
    base = pos[p->shop_y];
    count = shop_nitems;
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
#pragma optimize_for_size reset
#pragma pop


/* ===== ShopLoadData (was auto/text_8009BF54.c) ===== */
#pragma push
typedef struct WAD {
    s32 base;
    u32 TOCentries;
    void *TOC;
} WAD;

typedef union Swap32_8009BF54 {
    u32 w;
    f32 f;
    u8 b[4];
} Swap32_8009BF54;

static inline u32 swap32_8009BF54(u32 v) {
    u32 out;
    u8 *src = (u8 *)&v;
    u8 *dst = (u8 *)&out;
    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
    return out;
}

#define TAG_8009BF54(s) (((s)[0] << 24) | ((s)[1] << 16) | ((s)[2] << 8) | (s)[3])

static inline f32 swapf_8009BF54(f32 v) {
    u32 w = swap32_8009BF54(*(u32 *)&v);
    return *(f32 *)&w;
}

static inline void swapEntry_8009BF54(ShopItem *e) {
    e->scale = swapf_8009BF54(e->scale);
    e->type = swap32_8009BF54(e->type);
    e->price = swap32_8009BF54(e->price);
    e->amount = swap32_8009BF54(e->amount);
}

extern s32 shop_minprice;
char *AllocFile(char *, char *);
u8 MBSetupWad(WAD *, char *);
void *MBGetFromWad(WAD *, u32, s32 *);
void ShopLoadData(void) {
    WAD table;
    u8 ok;
    s32 i;

    ok = MBSetupWad(&table, AllocFile("shpdata", "shop.wad"));
    shop_items = MBGetFromWad(&table, TAG_8009BF54("ITEM"), &shop_nitems);
    if (ok) {
        for (i = 0; i < shop_nitems; i++) {
            swapEntry_8009BF54(&shop_items[i]);
        }
    }
    shop_minprice = shop_items[1].price;
}
#pragma pop


/* ===== calculate_player_shopping_parameters_8009C0F0 (was auto/text_8009C0F0.c) ===== */
#pragma push
#pragma exceptions on

s32 calculate_player_shopping_parameters_8009C0F0(s32 arg0, ShopItem *item) {
    Player *p = gPlayers + arg0;

    if (p->gold < item->price) {
        return 0;
    }
    switch ((u32)item->type) {
    case 1:
        if (p->keys >= gItemBodyLoMax) {
            return 0;
        }
        break;
    case 3:
        if (p->numpotions >= gItemBodyHiMax) {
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
#pragma pop


/* ===== ItemDefValid / PlayerItemState (were game/shop/shopquery.c) ===== */
#pragma push
/* Small shop/player item-query helpers. Names describe observed behaviour;
 * exact Midway identifiers are unconfirmed. */
s32 ItemDefValid(void *arg)
{
    ShopItem *item = arg;
    s32 idx = item->type;

    if (shop_powerup_map[idx].kind != 0 && shop_powerup_map[idx].mask != 0) {
        return 1;
    }
    return 0;
}

s32 PlayerItemState(s32 pidx, void *arg)
{
    ShopItem *item = arg;
    s32 st = item->type;
    Player* pl = &gPlayers[pidx];

    if (st == 2) {
        goto ret;
    }
    if (st >= 2) {
        goto arm_hi;
    }
    if (st >= 1) {
        goto body_lo;
    }
    goto ret;

arm_hi:
    if (st >= 4) {
        goto ret;
    }
    goto body_hi;

body_lo:
    if (pl->keys != 0) {
        return st;
    }
    goto ret;

body_hi:
    if (pl->numpotions != 0) {
        return st;
    }

ret:
    return -1;
}
#pragma pop


/* ===== AudioFindPlayerSlot (was auto/text_8009C2CC.c) ===== */
#pragma push
/* Index of the player's active powerup slot holding (class, flags), or -1.
 * Its 0.0f is this TU's pooled .sdata2 constant (0x8034832C), which places it
 * in the shop's object. Like retail, the slot cursor stays put on an inactive
 * slot. */
s32 AudioFindPlayerSlot(s32 pidx, s32 class_, s32 type)
{
    PlayerPowerup *slot = gPlayers[pidx].powerup;
    s32 i;

    for (i = 0; i < 11; i++) {
        if (!(slot->timeleft <= 0.0f)) {
            if ((s32)slot->specialflags == type && slot->type == class_) {
                return i;
            }
            slot++;
        }
    }
    return -1;
}
#pragma pop
