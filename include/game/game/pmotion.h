#ifndef GAME_GAME_PMOTION_H
#define GAME_GAME_PMOTION_H

#include "types.h"
#include "game/game/player.h"
#include "game/worldobj.h"
#include "game/world/worldcol.h"

struct Item;

struct Player;

#ifdef __cplusplus
extern "C" {
#endif

/* Player motion and collision (PMOTION.OBJ). */
extern f32 player_water_y;
extern WorldObj *player_water_wobj;

void PlayerMotion(Player *pp);
void DoPlayerStart(Player *pp);
void get_player_pos(s32 num, s32 start_mode);
s32 try_location(struct Player *pp, Player *new_plyr, f32 *tpos, f32 *altpos, s32 *foundalt, s32 floor);
s32 GetPlayerDMotion(Player *pp, f32 camyaw);
f32 ModifyPlayerDpos(Player *pp, f32 *targetDir, f32 *dir, f32 unused, f32 scale, u32 flags, s32 item, u32 target);
int PlayerMotion_ClipDpos(Player *self, s32 unused, f32 *vel, f32 *a, f32 *b);
void PlayerWorldDamage(Player *pp, WorldObj *wobj, f32 *ppos, f32 *colpos);
s32 PlayerKnockback(Player *pp, f32 *kbyaw, f32 pyaw);
void DoExit(Player *pp);
s32 DoTransporter(Player *pp, f32 *ppos, f32 *dpos, f32 prad);
s32 combo_player(Player *pp, f32 maxdist, f32 mindp);

/* targets */
void PlayerDamagePlayer(Player *pp, f32 *facedir, s32 dmgtype, f32 amt);
void PlayerDamageItem(Player *pp, struct Item *item, f32 amt, s32 type);
s32 PlayerDamageEnemy(Player *pp, s32 enemyidx, s32 type, f32 *hitpos, s32 close, f32 amt, f32 dtime);
f32 PlayerGetTarget(Player *pp, f32 *ppos, f32 *facedir, f32 *attdir, int *enemyidx, struct Item **tgtitem);

/* collision */
s32 PlayerCollideItems(Player *pp, f32 *ppos, f32 *npos, f32 *colp, s32 any, struct Item **res, f32 rad, f32 hht);
s32 PlayerCollidePlayers(Player *pp, f32 *ppos, f32 *npos, f32 *colp, s32 any, f32 prad, f32 phheight);
s32 PlayerCollideEnemies(Player *pp, f32 *ppos, f32 *npos, f32 *colp, f32 prad, f32 phheight);
s32 PlayerCollideWalls(f32 prad, Player *pp, f32 *ppos, f32 *dpos);
s32 PlayerCollideFloor(Player *pp, f32 *ppos, f32 *dpos, s32 hitwall, f32 prad, f32 phheight);
int PlayerNewFloor(FloorCollisionResult *floor, Player *pp, f32 *dpos);
s32 PlayerCheckMovingFloor(Player *pp, WorldObj *wobj, f32 *dpos);
s32 PlayerCheckFloor(Player *pp);

#ifdef __cplusplus
}
#endif

#endif
