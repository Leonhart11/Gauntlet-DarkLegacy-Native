#ifndef GAME_ANIM_ACTION_H
#define GAME_ANIM_ACTION_H

#include "types.h"
#include "game/enemy/enemy.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern char* PActionDesc[150];
extern char* EActionDesc[34];
extern s32 e_actpri[33];

enemy_action_type DoEnemyAction(Enemy *obj);
void DoPlayerAction(Player* pl);
s32 PlayerAttackType(s32 action);
void InitActions(atree *tree, ACTIONANIM *out, char **names);
void RequestEnemyAction(Enemy *e, s32 action);

#ifdef __cplusplus
}
#endif

#endif
