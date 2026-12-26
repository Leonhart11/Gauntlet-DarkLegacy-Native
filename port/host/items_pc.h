/* The PC's own ways to pick special items ([Player1] to [Player8] ItemsKeyboard and ItemsController in game.ini): a bar above the hero's panel, or a grid
 * for the D-pad. 0 is the GameCube's (player.c mini_inventory_update). */
#ifndef PORT_ITEMS_PC_H
#define PORT_ITEMS_PC_H
#include "types.h"
#ifdef __cplusplus
extern "C" {
#endif
struct Player;

/* itemicon.c: small pictures of the game's own item models, made while playing */
#define ICON_BASE 100   /* MBBlit.prompt_player from here on: one of these pictures instead of the blit's own */
enum { ICON_BOX, ICON_BOX_ON, ICON_PICK, ICON_DISC, ICON_WHITE, ICON_FIRST };
/* the bind screen's own (bindview.c): the drawn device, the window with the hero, a disc, the signs on buttons (padart.h) */
enum { ICON_DEVICE = 64, ICON_ROOM, ICON_HERO, ICON_ROUND, ICON_SIGN };
#define ICON_MAX 80
int item_icon(int type, u32 flags);              /* its picture's number, 0: none (yet) */
const char* item_name(int type, u32 flags);      /* NULL: not in the list */
int item_id(int type, u32 flags);                /* its number in the list, from 1; 0: not in it */
const char* item_id_name(int id);
int item_id_icon(int id);
int item_ids(const unsigned char** ids);         /* all numbers by name; how many */
void item_icons_render(void);                    /* mb_main.cpp: at the end of a frame, makes one that was asked for */
void pc_tree_draw_alone(void* node);             /* pb_tree.cpp */

/* itembar.c */
#define ITEM_BOXES 12
void pc_items_frame(int num, int style);         /* player.c: every frame the panels are drawn */
void pc_items_input(int num);                    /* controls.c: takes the buttons an open grid uses */
float pc_items_lift(void);
void pc_items_preview(const int* slots, int chosen, float cx, float cy, float size, float alpha);   /* the grid on the slots page */
void pc_items_preview_bar(const int* slots, int mid, int chosen, float cx, float cy, float size, float alpha);   /* the same for the bar: slot mid and two on each side */
int pc_items_preview_bar_at(int mid, float x, float y, float cx, float cy, float size);
int pc_items_preview_at(float x, float y, float cx, float cy, float size);   /* the box there, -1 none */
const int* pc_items_slots(int num);              /* options.c: the item kept in each box, 0 any */
int pc_items_style(int num);                     /* options.c: 0 original, 1 bar, 2 grid */
int pc_items_style_on(int num, int pad);         /* ... with a controller, or with the keyboard */
/* Try It Out: the boxes with the player's items, any other item where a box takes any. Nothing the hero in the level has changes */
void pc_items_try(int num, int pad, unsigned* held);   /* every frame: takes the item actions out of the HERO_ bits that are held */
unsigned pc_items_try_keep(int num);             /* the controller buttons an open grid keeps from the hero */
void pc_items_try_draw(float right, float top, float k);   /* k: its size, 1 for the 512 x 384 screen */
int pc_items_try_on(int id);                     /* this item is on there */
int pc_items_trying(void);                       /* the page is open */
int pc_exit_offered(int num);                    /* exitjump.c: Close Items takes this hero to the exit now */

/* gfx_gl.c */
#define ICON_PX 512                              /* a model is drawn this large, then made smaller */
#define ICON_SIZE 128
int gfx_icon_begin(int white);                   /* what is drawn until gfx_icon_end goes into a picture of its own */
void gfx_icon_end(unsigned char* rgba);          /* ICON_PX square, the bottom line first */
void gfx_icon_picture(int which, const unsigned char* rgba);   /* ICON_SIZE square */
void gfx_icon_picture_size(int which, int w, int h, const unsigned char* rgba);
extern int g_view_w, g_view_h;                   /* the hero's window (heroview.c), as large as it is drawn; a page may set another size */
int gfx_view_begin(int back);                    /* what is drawn until gfx_view_end goes there, on the picture `back` */
void gfx_view_end(int which);                    /* ... and is the picture `which` */
#ifdef __cplusplus
}
#endif
#endif
