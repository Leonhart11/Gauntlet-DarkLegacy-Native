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
extern f32 last_floor_y;
extern WorldObj *last_floor_obj;

void PlayerMotion(Player *p);
void PlayerMotion_SetAnimState(Player *obj);
void get_player_pos(s32 playerIdx, s32 mode);
s32 try_location(struct Player *a, Player *b, f32 *pos, f32 *out, s32 *outRes, s32 flag);
s32 GetPlayerDMotion(Player *obj, f32 dir);
f32 ModifyPlayerDpos(Player *arg0, f32 *a, f32 *b, f32 farg0, f32 farg1, u32 flags, s32 arg4, u32 arg5);
int PlayerMotion_ClipDpos(Player *self, s32 unused, f32 *vel, f32 *a, f32 *b);
void PlayerMotion_FloorFX(Player *arg0, WorldObj *arg1, f32 *arg2, f32 *arg3);
s32 PlayerKnockback(Player *obj, f32 *out, f32 facing);
void DoExit(Player *arg0);
s32 DoTransporter(Player *arg0, f32 *arg1, f32 *arg2, f32 farg0);
s32 combo_player(Player *p, f32 maxDist, f32 minDot);

/* targets */
void PlayerMotion_FindClosestPlayer(Player *self, f32 *dir, s32 arg2, f32 farg0);
void PlayerMotion_HitTarget(Player *arg0, struct Item *arg1, f32 range, s32 arg2);
s32 PlayerMotion_DamageTarget(Player *arg0, s32 arg1, s32 arg2, f32 *arg3, s32 arg4, f32 speed, f32 delay);
f32 PlayerGetTarget(Player *self, f32 *pos, f32 *dir, f32 *out, int *hitp, struct Item **itemp);

/* collision */
s32 PlayerCollideEnemies(Player *arg0, f32 *arg1, f32 *arg2, f32 *arg3, s32 arg4, struct Item **arg5, f32 farg0, f32 farg1);
s32 PlayerCollidePlayers(Player *self, f32 *a, f32 *b, f32 *out, s32 first, f32 radius, f32 height);
s32 PlayerCollideItems(Player *arg0, f32 *arg1, f32 *arg2, f32 *arg3, f32 radius, f32 height);
s32 PlayerCollideWalls(f32 range, Player *p, f32 *pos, f32 *dpos);
s32 PlayerCollideFloor(Player *arg0, f32 *arg1, f32 *arg2, s32 arg3, f32 farg0, f32 farg1);
int PlayerNewFloor(FloorCollisionResult *a, Player *b, f32 *out);
s32 PlayerCheckFloor(Player *arg0, WorldObj *arg1, f32 *arg2);
s32 PlayerCheckMovingFloor_80088688(Player *arg0);

#ifdef __cplusplus
}
#endif

#endif
