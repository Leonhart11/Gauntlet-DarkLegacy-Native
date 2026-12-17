#ifndef GAME_SHOP_SHOP_H
#define GAME_SHOP_SHOP_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox shop_item (0x50). */
typedef struct ShopItem {
    /* 0x00 */ char blit[0x20];
    /* 0x20 */ char desc[0x20];
    /* 0x40 */ f32 scale;
    /* 0x44 */ s32 type;
    /* 0x48 */ s32 price;
    /* 0x4C */ s32 amount;
} ShopItem;

typedef struct ShopMisc {
    char *blit;
    s32 xoff;
    s32 yoff;
    s32 zoff;
} ShopMisc;

typedef struct ShopPair {
    s32 kind;   /* powerup class (PlayerAddPowerup type) */
    s32 mask;   /* powerup specialflags mask */
} ShopPair;

/* The between-levels shop (SHOP.OBJ). */
extern ShopItem *shop_items;
extern s32 shop_nitems;
extern s32 shop_minprice;
extern ShopMisc shop_parts[6];
extern ShopPair shop_powerup_map[64];
extern s32 shop_lx[4];
extern s32 shop_cx[4];
extern s32 shop_rx[4];
extern char *pcol[7];
extern s32 pile_ypos[4];
extern const char sShpGold[12];
extern const char sShopText[0x98];
extern const char sShopContinue[12];
extern s32 timer;
extern s32 shop_did_setup;
extern s32 shop_from_menu;
extern s32 shop_skip_players;
extern s32 shop_dim_dy;
extern s32 shop_topy;
extern s32 shop_boty;
extern s32 PILE_TOPY;
extern s32 PILE_BOTY;
extern s32 PILE_MINY;

void ShopLoadData(void);
void init_shop(s32 from_menu);
void shop_setup(void);
s32 do_shop(void);
s32 do_shopping(s32 player);
s32 write_shop_menu(s32 player, s32 speed);
void calc_shop_ypos(s32 player);
s32 calculate_player_shopping_parameters(s32 player, ShopItem *item);
s32 item_is_powerup(void *arg);
s32 player_owns_item(s32 pidx, void *arg);
s32 player_has_powerup(s32 pidx, s32 class_, s32 type);
void init_piles(s32 player);
s32 show_gold(s32 pidx);
s32 show_piles(s32 player);
s32 shop_show_lv(Player *pl, s32 final);
s32 shop_show_final_stats(Player *p);

#ifdef __cplusplus
}
#endif

#endif
