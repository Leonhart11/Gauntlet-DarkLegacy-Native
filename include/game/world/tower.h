#ifndef GAME_WORLD_TOWER_H
#define GAME_WORLD_TOWER_H

#include "types.h"
#include "game/game/player.h"

#ifdef __cplusplus
extern "C" {
#endif

extern s32 MAX_CRYSTALS[9];
extern char CrystalDesc[9][8];
extern s32 MAX_GARG_ITEMS[3];
extern char GargItemDesc[3][14];
extern s32 WorldOrder[14];
extern s32 WorldCrystal[14];
extern s32 gem_color[4];
extern s32 max_garg_items[3];
extern s32 secret_char[9];
extern s32 TowerStartPos;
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
extern u32 SumnerGhostNode;
extern s32 TowerNewPlayer;
extern f32 CrystalActiveTime;
extern f32 SumnerHintTime;
extern s32 SumnerAnimNow;
extern u32 SumnerNode;
extern s32 TowerCounter;
extern f32 tower_haveall_mtime;

s32 SumnerLevelSpeechStart(void);
void SumnerDoSpeech(void);
void SumnerSpeechEnd(void);
void TowerInit(void);
void TowerSetStartPos(void);
void DoWaveEndAudio(void);
s32 WorldOpen(s32 world);
s32 PlayersGiveSecretCoin(void);
s32 PlayerWaves(Player *p, s32 world);
void PlayersSetWaveFinished(s32 world, s32 level);
void PlayersSetWaveDied(s32 player, s32 world, s32 level);
s32 AnyPlayerHasAllGargItems(s32 garg);
s32 PlayerNumGargItems(s32 player, s32 garg);
void PlayerGiveGargItem(s32 player, s32 garg);
s32 AnyPlayerHasAllCrystals(s32 crystal);
s32 PlayerHasAllCrystals(s32 player, s32 crystal);
s32 PlayerNumCrystals(s32 player, s32 crystal);
void PlayerGiveCrystal(s32 player, s32 crystal);
void PlayerUseLegendItem(s32 player, s32 rune);
void PlayerGiveLegendItem(s32 player, s32 rune);
s32 PlayerHasLegendItem(s32 player, s32 rune);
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
s32 SumnerActive(void);
void SumnerHintsDeActivate(s32 pidx);
s32 SumnerAnimate(s32 wobj);
void SumnerEnd(void);
void SumnerInit(void);

#ifdef __cplusplus
}
#endif

#endif
