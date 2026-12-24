#ifndef CODE_GAME_SHOP_H
#define CODE_GAME_SHOP_H

#include "types.h"
#include "code/game/player.h"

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
extern ShopItem *shop_itemtab;
extern s32 ITEMTAB_NUM;
extern s32 shop_minprice;
extern ShopMisc shop_misctab[6];
extern ShopPair shop_powerup_map[64];
extern s32 shop_lx[MAX_PLAYERS];
extern s32 shop_cx[MAX_PLAYERS];
extern s32 shop_rx[MAX_PLAYERS];
extern char *pcol[7];
extern s32 pile_ypos[4];
extern const char sShpGold[12];
extern const char sShopText[0x98];
extern const char sShopContinue[12];
extern s32 buyvoice;
extern s32 shop_did_setup;
extern s32 shop_from_menu;
extern s32 skip_shop;
extern s32 shop_dim_dy;
extern s32 shop_topy;
extern s32 shop_boty;
extern s32 PILE_TOPY;
extern s32 PILE_BOTY;
extern s32 PILE_MINY;

void ShopLoadData(void);
void init_shop(s32 frommenu);
void shop_setup(void);
s32 do_shop(void);
s32 do_shopping(s32 player);
s32 write_shop_menu(s32 player, s32 speed);
void calc_shop_ypos(s32 player);
s32 player_can_buy_item(s32 player, ShopItem *item);
s32 item_is_powerup(void *item);
s32 player_owns_item(s32 player, void *item);
s32 player_has_powerup(s32 player, s32 pup_type, s32 pup_flags);
void init_piles(s32 player);
s32 show_gold(s32 player);
s32 show_piles(s32 player);
s32 shop_show_lv(Player *pp, s32 arg);
s32 shop_show_final_stats(Player *pp);

#ifdef __cplusplus
}
#endif

#endif
