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
f32 ModifyPlayerDpos(Player *player, f32 *targetDir, f32 *dir, f32 unused, f32 scale, u32 flags, s32 item, u32 target);
int PlayerMotion_ClipDpos(Player *self, s32 unused, f32 *vel, f32 *a, f32 *b);
void PlayerMotion_FloorFX(Player *player, WorldObj *wobj, f32 *pos, f32 *hitPos);
s32 PlayerKnockback(Player *obj, f32 *out, f32 facing);
void DoExit(Player *player);
s32 DoTransporter(Player *player, f32 *from, f32 *dpos, f32 radius);
s32 combo_player(Player *p, f32 maxDist, f32 minDot);

/* targets */
void PlayerMotion_FindClosestPlayer(Player *self, f32 *dir, s32 flags, f32 damage);
void PlayerMotion_HitTarget(Player *player, struct Item *item, f32 damage, s32 flags);
s32 PlayerMotion_DamageTarget(Player *player, s32 target, s32 flags, f32 *effectPos, s32 altExp, f32 damage, f32 delay);
f32 PlayerGetTarget(Player *self, f32 *pos, f32 *dir, f32 *out, int *hitp, struct Item **itemp);

/* collision */
s32 PlayerCollideItems(Player *player, f32 *from, f32 *to, f32 *out, s32 first, struct Item **hitItem, f32 radius, f32 height);
s32 PlayerCollidePlayers(Player *self, f32 *a, f32 *b, f32 *out, s32 first, f32 radius, f32 height);
s32 PlayerCollideEnemies(Player *player, f32 *from, f32 *to, f32 *out, f32 radius, f32 height);
s32 PlayerCollideWalls(f32 range, Player *p, f32 *pos, f32 *dpos);
s32 PlayerCollideFloor(Player *player, f32 *pos, f32 *dpos, s32 wallHit, f32 radius, f32 height);
int PlayerNewFloor(FloorCollisionResult *a, Player *b, f32 *out);
s32 PlayerCheckFloor(Player *player, WorldObj *wobj, f32 *dpos);
s32 PlayerCheckMovingFloor(Player *player);

#ifdef __cplusplus
}
#endif

#endif
