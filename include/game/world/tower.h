#ifndef GAME_WORLD_TOWER_H
#define GAME_WORLD_TOWER_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 tower_boss_req[9];
extern char crystal_names[9][8];
extern s32 garg_item_totals[3];
extern char garg_item_names[3][14];
extern s32 crystal_order[14];
extern s32 world_open_req[14];
extern s32 gem_color[4];
extern s32 max_garg_items[3];
extern s32 level_rune_ids[9];
extern s32 tower_start_pos;
extern s32 sumner_pidx;
extern s32 sumner_plyr_fxidx;
extern s32 sumner_plyr_fxidx2;
extern s32 sumner_plyr_sidx;
extern s32 sumner_anim_idx;
extern s32 sumner_wiz_anim;
extern u8 * sumner_event_showitem;
extern s32 sumner_event_shownode;
extern s32 sumner_event_timer;
extern s32 sumner_event_flag;
extern s32 sumner_delay;
extern s32 sumner_cam_active;
extern s32 sumner_speech_frame;
extern s32 sumner_speech_idx;
extern f32 sumner_speech_time;
extern u32 sumner_wiz_node;
extern s32 gSumnerReady;
extern f32 sumner_appear_time;
extern f32 sumner_hint_time;
extern s32 sumner_anim_oneshot;
extern u32 sSumnerObj;
extern s32 tower_enter_count;
extern f32 tower_haveall_mtime;

s32 sumnerCheckLevelUp(void);
void SumnerDoSpeech(void);
void SumnerSpeechEnd(void);
void TowerInit(void);
void towerUpdateCurWorldObj(void);
void DoWaveEndAudio(void);
s32 WorldOpen(s32 world);
s32 towerAwardWorldRunes(void);
s32 towerGetLevelFlag(Player *p, s32 world);
void towerRecordLevelBeaten(s32 world, s32 level);
void playerGiveGargItem(s32 player, s32 world, s32 level);
s32 towerAllPlayersMetLevelReq(s32 garg);
s32 towerGetLevelRecord(s32 player, s32 garg);
void towerAdvanceLevelRecord(s32 player, s32 garg);
s32 towerAllPlayersMetBossReq(s32 crystal);
s32 towerLevelStatus(s32 player, s32 crystal);
s32 towerBossStatus(s32 player, s32 crystal);
void towerAdvanceBossRecord(s32 player, s32 crystal);
void towerClearRuneNear(s32 player, s32 rune);
void towerSetRuneNear(s32 player, s32 rune);
s32 towerGetRuneNearStat(s32 player, s32 rune);
void PlayerGiveRune(s32 player, s32 rune);
s32 PlayerHasRune(s32 player, s32 rune);
void PlayerGiveShard(s32 player, s32 shard);
s32 PlayerHasShard(s32 player, s32 shard);
void TowerNeedGargItemsMsg(s32 mask, s32 garg);
void TowerNeedCrystalsMsg(s32 mask, s32 crystal);
void TowerCheckMessages(s32 entering);
void EnterTower(void);
void sumnerUpdatePresence(void);
s32 GetWorldOrder(s32 world);
s32 sumnerSpeechActive(void);
void SumnerHintsActivate(s32 player);
s32 SumnerAnimate(s32 wobj);
void SumnerEnd(void);
void SumnerInit(void);

#ifdef __cplusplus
}
#endif

#endif
