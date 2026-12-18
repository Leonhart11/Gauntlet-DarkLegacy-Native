#ifndef CODE_GAME_ACTION_H
#define CODE_GAME_ACTION_H

#include "types.h"
#include "code/game/enemy.h"
#include "code/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern char* PActionDesc[150];
extern char* EActionDesc[34];
extern s32 e_actpri[33];

enemy_action_type DoEnemyAction(Enemy *ep);
void DoPlayerAction(Player* pp);
s32 PlayerAttackType(s32 action);
void InitActions(struct atree *atree, ACTIONANIM *actions, char **actiondesc);
void RequestEnemyAction(Enemy *ep, s32 act);

#ifdef __cplusplus
}
#endif

#endif
