#ifndef GAME_ANIM_ACTION_H
#define GAME_ANIM_ACTION_H

#include "types.h"
#include "game/enemy/enemy.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern char* p_actnames[150];
extern char* e_actnames[34];
extern s32 e_actpri[33];

enemy_action_type DoEnemyAction(Enemy *obj);
void DoPlayerAction(Player* pl);
s32 PlayerAttackType(s32 arg0);
void InitActions(atree *arg0, ACTIONANIM *out, char **names);
void RequestEnemyAction(Enemy *arg0, s32 arg1);

#ifdef __cplusplus
}
#endif

#endif
