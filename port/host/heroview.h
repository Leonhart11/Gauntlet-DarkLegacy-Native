/* The hero in the small window of the bind screen, to try the controls (heroview.c). */
#ifndef PORT_HEROVIEW_H
#define PORT_HEROVIEW_H
#ifdef __cplusplus
extern "C" {
#endif

/* what the player holds; the bits are the hero's actions */
enum { HERO_ATTACK = 1, HERO_HEAVY = 2, HERO_MAGIC = 4, HERO_TURBO = 8, HERO_CHARGE = 0x10, HERO_COMBO = 0x20, HERO_STRAFE = 0x40, HERO_ITEM = 0x80,
       HERO_ITEM_CLOSE = 0x100, HERO_ITEM_PREV = 0x200, HERO_ITEM_NEXT = 0x400 };
typedef struct { float move_x, move_y, aim_x, aim_y; unsigned held; } HeroInput;   /* -1..1, up is away from the camera */

void hero_view_frame(int num, const HeroInput* in);   /* every frame the window is on the screen */
int hero_view_picture(void);      /* its picture (items_pc.h ICON_...), 0: there is none */
int hero_view_doing(void);        /* the action (a bit) that plays now, 0 none */
void hero_view_where(float* x, float* y);   /* the hero in the picture, 0..1 */

void bind_view_read(int pidx, int who, int pad, unsigned not, HeroInput* in);   /* bindview.c: adds what the player holds, by the binds */

/* player.c: the model of this player's hero, by itself, with the nodes in it that are needed; NULL where the model has none */
struct mbnode;
struct atree;
typedef struct {
    struct mbnode *weapon, *glow, *hand;   /* hand: the left one, without the weapon */
} HeroParts;
struct mbnode* pc_hero_copy(int num, struct atree* tree, HeroParts* parts);
struct mbnode* pc_hero_node(int num, struct atree* tree, const char* part);


#ifdef __cplusplus
}
#endif
#endif
